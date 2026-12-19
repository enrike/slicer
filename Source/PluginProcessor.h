/*
    Slicer - 8-layer sample slicer with a 2D control field
    Copyright (C) 2026 ixi audio (www.ixi-audio.net)

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.

    SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include <JuceHeader.h>
#include "SlicerModel.h"
#include "SampleRecorder.h"
#include <map>
#include <condition_variable>
#include <thread>
#include <mutex>

//==============================================================================
/** Locks the message thread from another thread, but gives up after timeoutMs: some hosts
    (JUCE-based ones, for example) block their message thread while they ask a plugin for its
    state from another thread, and waiting for it would hang both. */
class TimedMessageLock
{
public:
    explicit TimedMessageLock (int timeoutMs);
    ~TimedMessageLock();
    bool isLocked() const noexcept                      { return locked; }

private:
    juce::MessageManager::Lock lock;
    bool locked = false;
    JUCE_DECLARE_NON_COPYABLE (TimedMessageLock)
};

//==============================================================================
/** An audio file decoded into memory, plus the overview peaks used for drawing. */
struct SampleData : public juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<SampleData>;

    juce::AudioBuffer<float> buffer;   // 1 or 2 channels
    double sampleRate = 44100.0;
    juce::String name;
    juce::File file;
    std::vector<float> peaks;          // 900 normalised peaks of channel 0

    double getDurationSeconds() const  { return buffer.getNumSamples() / sampleRate; }
};

//==============================================================================
class SlicerAudioProcessor : public juce::AudioProcessor,
                             private juce::AudioProcessorValueTreeState::Listener,
                             private juce::Timer,
                             private juce::AsyncUpdater
{
public:
    SlicerAudioProcessor();
    static BusesProperties makeBuses();                 // stereo out + the SAMPLING card's input
    ~SlicerAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    // Bypassed by the host: silence. JUCE's default would pass the input (open for the SAMPLING
    // card) straight to the output, and the input must never reach the output.
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override { buffer.clear(); midi.clear(); }
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                       { return true; }

    const juce::String getName() const override           { return JucePlugin_Name; }
    bool acceptsMidi() const override                     { return true; }
    bool producesMidi() const override                    { return false; }
    bool isMidiEffect() const override                    { return false; }
    double getTailLengthSeconds() const override          { return 0.0; }

    int getNumPrograms() override                         { return 1; }
    int getCurrentProgram() override                      { return 0; }
    void setCurrentProgram (int) override                 {}
    const juce::String getProgramName (int) override      { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Hosts may call the state functions and the destructor from their own thread (the LV2
    // wrapper on Linux runs its own message thread), while our message thread keeps running
    // timers and the editor on the same data. Those calls lock the message thread; if it does
    // not answer in time, getState returns the last state built on the message thread and
    // setState is applied there right after. Declared first, so the destructor's lock is
    // released after every other member is gone.
    std::unique_ptr<TimedMessageLock> destructionLock;
    static std::unique_ptr<TimedMessageLock> lockMessageThreadIfNeeded();

    //==============================================================================
    // Parameters
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    float getParam (const juce::String& id) const;
    void  setParam (const juce::String& id, float plainValue);          // single complete gesture
    void  beginGesture (const juce::String& id);
    void  setParamInGesture (const juce::String& id, float plainValue);
    void  endGesture (const juce::String& id);

    static juce::String nodeXId (int node)  { return "node" + juce::String (node) + "x"; }
    static juce::String nodeYId (int node)  { return "node" + juce::String (node) + "y"; }
    static juce::String muteId (int layer)  { return "mute" + juce::String (layer + 1); }

    slicer::ModelParams getModelParams() const;
    int  getLayerCount() const;
    bool isMuted (int layer) const;
    bool isPlaying() const                  { return raw.play->load() > 0.5f; }

    //==============================================================================
    // Layer boxes (non-automatable state, also moved by the audio thread when Box speed > 0)
    struct Box
    {
        std::atomic<float> x { 0.5f }, y { 0.5f }, vx { 0.0f }, vy { 0.0f };
    };
    std::array<Box, slicer::kMaxLayers> boxes;

    /** Incremented every time the set of boxes is rebuilt (layer count / session change). */
    std::atomic<int> layoutVersion { 0 };

    void toggleMute (int layer);
    void randomizeBoxes();
    bool randomizeControlNode (int node);              // respects axis locks; false if both axes locked
    void randomizeBoxVelocity (int layer);
    void applySnapToMovablePoints();                   // used when the pitch grid / range changes

    /** Voices whose playhead is outside their (new) loop jump into it with a short crossfade.
        Called when the user finishes editing the Region. */
    void relocateVoicesIntoLoop()                      { relocateRequested.store (true); }

    /** Height of the field component in px (needed by snap-to-cents, like the HTML version). */
    std::atomic<float> canvasHeight { 400.0f };

    //==============================================================================
    // Message-thread UI state that is saved with the plugin / session.
    struct UiState
    {
        bool locks[3][2] = { { false, false }, { false, false }, { false, false } };
        juce::Colour background { 0xffe5e7eb };
        bool guides = true;
        int animationFps = 15;            // redraw rate of moving boxes / playheads (interaction stays at 60); fixed, not in the UI
        std::vector<juce::Colour> layerColours;
    } ui;

    void regenerateLayerColours();
    float nodeVel[3][2] {};                             // kept only for session compatibility

    //==============================================================================
    // Sample library
    /** Loads files on a background thread. replaceLibrary: once they are loaded they replace the
        whole library in one go (sessions); otherwise they are added to it. */
    void loadSampleFiles (const juce::Array<juce::File>& files, int activateIndexAfterLoad = -1, bool replaceLibrary = false);
    static constexpr int kMaxSampleMinutes = 30;        // longer files are refused (see loadSampleFiles)
    static constexpr int kKeepActiveSample = -2;        // activateIndexAfterLoad: add only (unless nothing is active)
    void activateSample (int libraryIndex);
    void clearLibrary();
    /** Removes one sample from the library (its file stays on disk). If it was the active one, the
        next one (or the previous, if it was the last) becomes active and playback goes on; with
        no sample left it stops, like clearLibrary(). */
    void removeSample (int libraryIndex);
    juce::ReferenceCountedArray<SampleData> getLibrary() const;
    int getActiveIndex() const;
    SampleData::Ptr getActiveSample() const;
    std::atomic<int> libraryVersion { 0 };
    bool isLoadingSamples() const          { return pendingLoads.load() > 0; }

    //==============================================================================
    // Status line (shown in the top bar)
    void postStatus (const juce::String& text);
    juce::String getStatus() const;
    std::atomic<int> statusSerial { 0 };

    //==============================================================================
    // Sessions (JSON, compatible with the web version's schema v2)
    // A session also lists the loaded samples ("samples" / "activeSample", ignored by the web
    // version). Applying one reloads them, unless the same files are already loaded; missing
    // files are looked for by name next to sessionFile and reported in lastMissingSamples.
    juce::var snapshotSession() const;
    bool applySession (const juce::var& session, const juce::File& sessionFile = {});
    static bool isSessionObject (const juce::var& v);
    juce::StringArray lastMissingSamples;

    /** Back to the default state (parameters, boxes, locks, colours, view settings).
        Keeps the loaded samples, the session list and the play state. */
    void resetToDefaults();

    // Session list shown in the panel; saved with the plugin / standalone state.
    // Message thread only (getStateInformation reads it under sessionsLock).
    struct StoredSession { juce::File file; juce::var data; };
    std::map<juce::String, StoredSession> sessions;     // key = file name (sorted)
    juce::String selectedSession;
    std::atomic<int> sessionsVersion { 0 };             // bumped when the list is replaced from a saved state
    juce::CriticalSection sessionsLock;

    //==============================================================================
    // Recording of the master output to WAV
    bool startRecording();
    juce::File stopRecording();                         // returns the temp file that was written
    bool isRecording() const                            { return recording.load(); }
    juce::int64 getRecordedFrames() const               { return recordedFrames.load(); }   // 0: nothing reached the file
    juce::Time getRecordingStartTime() const            { return recordingStart; }
    static juce::String makeWavFileName (juce::Time t);

    //==============================================================================
    // SAMPLING card (same as Lauki's): records an input, Slicer's output or both into
    // ~/Music/Slicer/recordings/rec-NNN.wav; on stop the file is added to the library like a
    // loaded file and becomes the active sample. Message thread, except the recorder's audio side.
    slicer::SampleRecorder recorder;
    slicer::RecSource recSource() const                 { return (slicer::RecSource) recorder.source.load(); }
    void setRecSource (slicer::RecSource s);            // ignored while sampling (the file's channels depend on it)
    float recThresholdDb() const                        { return recorder.thresholdDb.load(); }
    void setRecThresholdDb (float db);                  // slicer::kRecThresholdOff = start at once
    bool isSamplerActive() const                        { return recorder.getState() != slicer::SampleRecorder::State::Idle; }
    void toggleSampler();
    void startSampler();
    void stopSampler();
    void checkSamplerLimit();                           // stops at kRecMaxSeconds (called by the timers)
    juce::File recordingsFolder() const;
    juce::File nextRecordingFile() const;
    juce::File recordingsDir;                           // tests: overrides ~/Music/Slicer/recordings
    bool recMakeActive = true;                          // "Make it the active sample"; off = only added to the list
    std::atomic<int> samplerVersion { 0 };              // bumped when the source / threshold / state change

    //==============================================================================
    // Real-time feedback for the UI
    std::array<std::atomic<float>, slicer::kMaxLayers> playheadFile {};   // playhead in file fraction
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f };                  // max |x| since last read
    std::atomic<double> lastProcessMs { 0.0 };
    std::atomic<bool> voicesActive { false };
    double getHostSampleRate() const                    { return hostSampleRate; }

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void timerCallback() override;
    void handleAsyncUpdate() override;                  // applies a deferred setState

    void writeState (juce::MemoryBlock& destData);      // message thread (or locked)
    void readState (const void* data, int sizeInBytes); // message thread (or locked)
    void refreshStateCache();
    juce::CriticalSection stateCacheLock;
    juce::MemoryBlock stateCache, pendingState;         // under stateCacheLock
    bool hasPendingState = false;                       // under stateCacheLock

    void rebuildBoxes (int count, const juce::Array<juce::var>* custom);
    void applySessionSamples (const juce::var& session, const juce::File& sessionFile);
    void requestRestart()                               { restartRequested.store (true); }

    // Direct pointers to the parameter values (no string look-ups on hot paths).
    struct RawParams
    {
        std::atomic<float>* nodeX[3] {}; std::atomic<float>* nodeY[3] {};
        std::atomic<float>* mute[slicer::kMaxLayers] {};
        std::atomic<float> *clipStart {}, *clipEnd {}, *pitchMin {}, *pitchMax {}, *layers {}, *play {},
                           *reverse {}, *bounce {}, *pitchGrid {}, *scale {}, *boxSpeed {}, *masterDb {}, *invertPan {};
    } raw;
    void renderVoices (juce::AudioBuffer<float>&, const SampleData&, const slicer::ModelParams&,
                       int layers, bool reverse, bool restart, bool fadingOut, bool relocate);

    struct Voice
    {
        double pos = 0.0;
        double rate = 1.0, gain = 0.0, pan = 0.0;
        int jump = 0;                                  // relocation fade counter (2*F .. 0), 0 = idle
        int outside = 0;                               // samples spent outside its loop
    };
    std::array<Voice, slicer::kMaxLayers> voices;
    int outputChannels (const juce::AudioBuffer<float>&) const;   // 1 or 2: the channels the host hears

    double hostSampleRate = 44100.0;
    double masterGainSmoothed = 0.0;
    bool wasPlaying = false, lastReverse = false;
    int fadeSamplesLeft = 0;
    std::atomic<bool> restartRequested { true };
    std::atomic<bool> relocateRequested { false };
    std::atomic<int>  builtLayerCount { 0 };
    std::atomic<bool> micro { true };
    juce::Random audioRandom;

    // library ------------------------------------------------------------------
    mutable juce::CriticalSection libraryLock;
    juce::ReferenceCountedArray<SampleData> library;
    juce::ReferenceCountedArray<SampleData> graveyard;    // under libraryLock; freed on the message thread
    SampleData::Ptr activeSample;
    int activeIndex = -1;

    juce::SpinLock sampleSwapLock;
    SampleData::Ptr pendingSample;
    bool pendingSampleChanged = false;
    SampleData::Ptr audioSample;                          // owned by the audio thread

    juce::AudioFormatManager formatManager;
    juce::ThreadPool loaderPool { 1 };
    std::atomic<int> pendingLoads { 0 };

    // status --------------------------------------------------------------------
    mutable juce::CriticalSection statusLock;
    juce::String statusText { "No sample loaded" };

    // recording -----------------------------------------------------------------
    juce::TimeSliceThread writerThread { "Slicer WAV writer" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> threadedWriter;   // under writerLock
    juce::SpinLock writerLock;                            // the audio thread only try-locks it (same as Lauki)
    std::atomic<bool> recording { false };
    std::atomic<juce::int64> recordedFrames { 0 };
    juce::File recordingFile;
    juce::Time recordingStart;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlicerAudioProcessor)
};
