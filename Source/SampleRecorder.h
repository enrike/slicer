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


// Sample recorder (SAMPLING card, same as Lauki's): records an audio input, Slicer's own output or both
// into a WAV file that becomes a sample of the library. The audio thread only copies into preallocated
// buffers and hands the frames to a ThreadedWriter (no allocation, no locks it waits for).
#pragma once

#include <JuceHeader.h>
#include <atomic>

namespace slicer
{

enum class RecSource { Input1, Input2, Input12, Output, InputPlusOutput };
constexpr int kNumRecSources = 5;
inline const char* const kRecSourceNames[kNumRecSources] = {
    "Input 1", "Input 2", "Input 1+2 (stereo)", "Slicer output", "Input + Slicer output" };
inline const char* const kRecSourceIds[kNumRecSources] = { "in1", "in2", "in12", "out", "inout" };

constexpr float kRecThresholdOff = -61.0f;   // "Start at" slider minimum = off (record at once)
constexpr double kRecMaxSeconds = 60.0;       // a recording stops by itself after 1 minute (owner decision)

class SampleRecorder
{
public:
    enum class State { Idle, Waiting, Recording };

    SampleRecorder();
    ~SampleRecorder();

    // ---- audio thread ----
    void prepare (double sampleRate, int maxBlock);
    /** Before the output is written into the same buffer: keeps the input channels. */
    void captureInput (const juce::AudioBuffer<float>& buffer, int numInputChannels, int numSamples);
    /** After the DSP: builds the chosen source, meters it and writes it when recording. */
    void process (const float* outL, const float* outR, int numSamples);

    // ---- message thread ----
    bool start (const juce::File& file, juce::String& error);   // Waiting if a threshold is set, else Recording
    juce::File stop();                  // the file, or {} if nothing was recorded (the empty file is deleted)
    State getState() const { return (State) state.load(); }
    double recordedSeconds() const { return (double) framesWritten.load() / sampleRate.load(); }
    bool reachedLimit() const { return full.load(); }
    void takePeaks (float& l, float& r);          // max since the last call
    bool sourceIsStereo (RecSource s) const;
    int numInputs() const { return inputsAvailable.load(); }

    std::atomic<int> source { (int) RecSource::Input12 };
    std::atomic<float> thresholdDb { kRecThresholdOff };

private:
    void write (const float* const* chans, int numSamples);

    juce::AudioBuffer<float> inScratch, srcScratch, preRoll;
    int preRollPos = 0, preRollLen = 0;
    std::atomic<double> sampleRate { 44100.0 };
    std::atomic<int> inputsAvailable { 0 }, state { (int) State::Idle }, recChannels { 2 }, recSource { 0 };
    int inputFrames = 0;
    std::atomic<float> peakL { 0 }, peakR { 0 };
    std::atomic<juce::int64> framesWritten { 0 };
    std::atomic<bool> full { false };

    juce::TimeSliceThread writerThread { "Slicer sample recorder" };
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
    juce::SpinLock writerLock;
    juce::File currentFile;

    JUCE_DECLARE_NON_COPYABLE (SampleRecorder)
};

} // namespace slicer
