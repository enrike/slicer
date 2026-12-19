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

// Headless checks for the Slicer engine. Run: SlicerTest <output-dir>
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Widgets.h"
#include "InspectorPanel.h"
#include "Toast.h"
#include "FieldComponent.h"
#include <sys/resource.h>
#include <thread>

namespace
{
int failures = 0;
void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  [ok]   " : "  [FAIL] ") << what << std::endl;
    if (! ok) ++failures;
}

juce::File writeTestWav (const juce::File& dir)
{
    // 2 s stereo: 220 Hz sine on L, 330 Hz on R, with a decaying envelope every 0.25 s.
    const double sr = 44100.0;
    juce::AudioBuffer<float> b (2, (int) (sr * 2));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / sr, env = std::exp (-std::fmod (t, 0.25) * 12.0);
        b.setSample (0, i, (float) (0.8 * env * std::sin (2 * juce::MathConstants<double>::pi * 220 * t)));
        b.setSample (1, i, (float) (0.8 * env * std::sin (2 * juce::MathConstants<double>::pi * 330 * t)));
    }
    auto f = dir.getChildFile ("test_tone.wav");
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (f);
    juce::WavAudioFormat wav;
    auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (16));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

void waitFor (std::function<bool()> cond, int ms = 5000)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
    while (! cond() && juce::Time::getMillisecondCounter() < end)
        juce::Thread::sleep (10);
}

float render (SlicerAudioProcessor& p, juce::AudioBuffer<float>& out, int blocks, int bs = 512)
{
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block (2, bs);
    out.setSize (2, blocks * bs);
    float peak = 0;
    for (int i = 0; i < blocks; ++i)
    {
        p.processBlock (block, midi);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, i * bs, block, ch, 0, bs);
        peak = std::max (peak, block.getMagnitude (0, bs));
    }
    return peak;
}
} // namespace

static int runBenchmark (const juce::File& outDir, float realSpeed, int fps)
{
    auto proc = std::make_unique<SlicerAudioProcessor>();
    proc->prepareToPlay (48000.0, 256);
    proc->loadSampleFiles ({ writeTestWav (outDir) });
    waitFor ([&] { return proc->getActiveSample() != nullptr && ! proc->isLoadingSamples(); });
    proc->setParam ("play", 1.0f);
    juce::AudioBuffer<float> out;
    render (*proc, out, 50, 256);

    // audio: 10 s of audio in 256-sample blocks
    const int blocks = (int) (10.0 * 48000 / 256);
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    render (*proc, out, blocks, 256);
    const double audioMs = juce::Time::getMillisecondCounterHiRes() - t0;
    std::cout << "audio: " << audioMs << " ms for 10 s of audio  (" << (audioMs / 100.0) << " % of one core)" << std::endl;

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
    ed->setSize (1360, 800);
    juce::Image img (juce::Image::ARGB, 1360, 800, true);
    for (float speed : { 0.0f, 0.5f })
    {
        proc->setParam ("boxSpeed", speed);
        const int frames = 120;
        t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < frames; ++i)
        {
            render (*proc, out, 8, 256);    // ~1 frame worth of audio
            juce::Graphics g (img);
            ed->paintEntireComponent (g, true);
        }
        const double ms = (juce::Time::getMillisecondCounterHiRes() - t0) / frames;
        std::cout << "full editor paint (box speed " << speed << "): " << ms << " ms/frame  -> at 60 fps = "
                  << ms * 60.0 / 10.0 << " % of one core" << std::endl;
    }

    // Realistic run: editor in an on-screen window, message loop running, audio thread in real time.
    ed.reset();
    auto cpuSeconds = []
    {
        rusage ru {};
        getrusage (RUSAGE_SELF, &ru);
        return ru.ru_utime.tv_sec + ru.ru_stime.tv_sec + (ru.ru_utime.tv_usec + ru.ru_stime.tv_usec) / 1e6;
    };
    // (the message loop can only be run once per process, so one speed per run)
    proc->ui.animationFps = fps;
    for (float speed : { realSpeed })
    {
        proc->setParam ("boxSpeed", speed);
        std::unique_ptr<juce::AudioProcessorEditor> win (proc->createEditor());
        win->setSize (1360, 800);
        win->addToDesktop (0);
        win->setVisible (true);

        std::atomic<bool> run { true };
        std::thread audio ([&]
        {
            juce::AudioBuffer<float> b (2, 256);
            juce::MidiBuffer m;
            auto next = juce::Time::getMillisecondCounterHiRes();
            while (run)
            {
                proc->processBlock (b, m);
                next += 256.0 / 48.0;
                const auto wait = next - juce::Time::getMillisecondCounterHiRes();
                if (wait > 0) juce::Thread::sleep ((int) wait);
            }
        });

        const double c0 = cpuSeconds(), w0 = juce::Time::getMillisecondCounterHiRes();
        juce::Timer::callAfterDelay (8000, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
        juce::MessageManager::getInstance()->runDispatchLoop();
        const double cpu = cpuSeconds() - c0, wall = (juce::Time::getMillisecondCounterHiRes() - w0) / 1000.0;
        run = false;
        audio.join();
        std::cout << "REAL window + audio (box speed " << speed << "): " << juce::String (100.0 * cpu / wall, 1)
                  << " % of one core  (animation " << fps << " fps)" << std::endl;
        win.reset();
    }
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String (argv[2]) == "--bench")
        return runBenchmark (juce::File (argv[1]), argc > 3 ? juce::String (argv[3]).getFloatValue() : 0.0f,
                             argc > 4 ? juce::String (argv[4]).getIntValue() : 30);
    const juce::File outDir = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    auto proc = std::make_unique<SlicerAudioProcessor>();
    proc->prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> out;

    std::cout << "Engine" << std::endl;
    check (render (*proc, out, 20) <= 0.0f, "silent with no sample");

    const auto wavFile = writeTestWav (outDir);
    proc->loadSampleFiles ({ wavFile });
    waitFor ([&] { return proc->getActiveSample() != nullptr && ! proc->isLoadingSamples(); });
    check (proc->getActiveSample() != nullptr, "sample loaded and activated");
    check (proc->getActiveSample() != nullptr && proc->getActiveSample()->peaks.size() == 900, "900 overview peaks");

    proc->setParam ("play", 1.0f);
    const float peak = render (*proc, out, 400);    // ~4.3 s
    check (peak > 0.01f && peak < 1.5f, "audible output when playing (peak " + juce::String (peak, 3) + ")");
    check (out.getMagnitude (1, 0, out.getNumSamples()) > 0.01f, "right channel has signal");
    check (! out.hasBeenCleared(), "buffer not cleared");
    bool finite = true;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < out.getNumSamples(); ++i)
            finite = finite && std::isfinite (out.getSample (ch, i));
    check (finite, "no NaN/Inf in output");

    {   // save what the engine plays so it can be auditioned
        auto f = outDir.getChildFile ("slicer_render.wav");
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (f);
        juce::WavAudioFormat wav;
        auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (48000).withNumChannels (2).withBitsPerSample (16));
        w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    }

    for (int i = 0; i < 8; ++i) proc->setParam (SlicerAudioProcessor::muteId (i), 1.0f);
    render (*proc, out, 40);
    check (render (*proc, out, 20) < 1e-4f, "all layers muted -> silence");
    for (int i = 0; i < 8; ++i) proc->setParam (SlicerAudioProcessor::muteId (i), 0.0f);

    proc->setParam ("reverse", 1.0f);
    check (render (*proc, out, 100) > 0.01f, "reverse playback produces audio");
    proc->setParam ("reverse", 0.0f);

    proc->setParam ("layers", 3.0f);
    check (proc->getLayerCount() == 3, "layer count param");
    check (std::abs (proc->boxes[0].x.load() - 0.16f) < 1e-6f, "boxes reset to initial layout on layer change");
    check (render (*proc, out, 50) > 0.01f, "3 layers still play");

    {   // Region moved away from the playheads: they jump into the new loop on mouse-up
        proc->setParam ("clipStart", 0.0f);  proc->setParam ("clipEnd", 0.2f);
        render (*proc, out, 50);
        proc->setParam ("clipEnd", 1.0f);    proc->setParam ("clipStart", 0.8f);
        render (*proc, out, 1);
        bool before = false;
        for (int i = 0; i < 3; ++i) before = before || proc->playheadFile[(size_t) i].load() < 0.75f;
        proc->relocateVoicesIntoLoop();
        render (*proc, out, 4);
        bool inside = true;
        for (int i = 0; i < 3; ++i) inside = inside && proc->playheadFile[(size_t) i].load() >= 0.79f;
        check (before && inside, "relocate moves playheads into the new region");
        proc->setParam ("clipStart", 0.0f);  proc->setParam ("clipEnd", 1.0f);
    }

    {   // White node moved away from the playheads: they follow on their own, without a mouse-up
        render (*proc, out, 50);
        const float oldX = proc->getParam ("node0x");
        proc->setParam ("node0x", 0.0f);
        render (*proc, out, 20);
        proc->setParam ("node0x", 0.9f);
        render (*proc, out, 1);
        bool before = false;
        for (int i = 0; i < 3; ++i) before = before || proc->playheadFile[(size_t) i].load() < 0.6f;
        render (*proc, out, 12);   // > 40 ms
        bool inside = true;
        for (int i = 0; i < 3; ++i)
        {
            const auto s = slicer::computeSlice (proc->getModelParams(), i);
            const float ph = proc->playheadFile[(size_t) i].load();
            inside = inside && ph >= (float) s.st - 1e-3f && ph <= (float) (s.st + s.L) + 1e-3f;
        }
        check (before && inside, "playheads follow the slice when a control node moves");
        proc->setParam ("node0x", oldX);
    }

    proc->setParam ("boxSpeed", 1.0f);
    const float x0 = proc->boxes[1].x.load();
    render (*proc, out, 200);
    check (std::abs (proc->boxes[1].x.load() - x0) > 1e-4f, "box motion moves boxes");
    proc->setParam ("boxSpeed", 0.0f);

    proc->setParam ("play", 0.0f);
    render (*proc, out, 10);
    check (render (*proc, out, 10) < 1e-5f, "stop fades to silence");

    std::cout << "Model" << std::endl;
    {
        auto mp = proc->getModelParams();
        mp.nodes[2] = { 0.5f, 0.5f };
        check (std::abs (slicer::getRate (mp, 0) - 1.0) < 1e-9, "grey node at centre = 1.00x");
        mp.nodes[2].y = 0.0f;
        check (std::abs (slicer::getRate (mp, 0) - std::pow (2.0, mp.pitchT / 12.0)) < 1e-9, "grey node at top = pitchMax");
        check (std::abs (slicer::semitonesToNormY (mp, slicer::normYToSemitones (mp, 0.8)) - 0.8) < 1e-9, "pitch mapping round-trips");

        // Pitch grids
        mp.pitchB = -12; mp.pitchT = 12;
        mp.nodes[2] = { 0.5f + 1.5f / 12.0f, (float) slicer::semitonesToNormY (mp, 2.0) };   // base +2 st, spread +1.5 st
        mp.grid = slicer::PitchGrid::Off;
        check (std::abs (slicer::layerSemitones (mp, 1) - 3.5) < 1e-6, "grid off: layer 1 = base + spread (3.5 st)");
        mp.grid = slicer::PitchGrid::Scale; mp.scale = 1;   // Major
        bool allInScale = true;
        for (int i = 0; i < slicer::kMaxLayers; ++i)
        {
            const double st = slicer::layerSemitones (mp, i);
            allInScale = allInScale && std::abs (st - std::round (st)) < 1e-9 && slicer::inScale ((int) st, 1);
        }
        check (allInScale, "scale grid: every layer plays a note of the scale");
        check (std::abs (slicer::layerSemitones (mp, 0) - 2.0) < 1e-9 && std::abs (slicer::layerSemitones (mp, 2) - 5.0) < 1e-9,
               "scale grid: Major from +2 st by +1.5 st gives 2, ..., 5");
        check (slicer::snapToScale (1.4, 6) == 0 && slicer::snapToScale (1.6, 6) == 3, "minor pentatonic snaps to the nearest note");
        check (std::abs (slicer::snapToScale (-1.0, 1) + 1.0) < 1e-9, "scale grid works below the sample's pitch");
        mp.grid = slicer::PitchGrid::Harmonic;
        // -12..+12: harmonics of -12 st are -12, 0, +7.02, +12 (h1..h4)
        check (slicer::harmonicCount (mp) == 4, "harmonic grid: 4 harmonics fit in -12..+12");
        check (std::abs (slicer::layerSemitones (mp, 2) - 12.0 * std::log2 (1.5)) < 1e-9, "harmonic grid: 5 st snaps to h3 (+7.02 st)");
        mp.pitchB = -36; mp.pitchT = 36;
        check (slicer::harmonicCount (mp) == 64, "harmonic grid: 64 harmonics fit in -36..+36");
    }

    std::cout << "Sessions & state" << std::endl;
    proc->setParam ("node0x", 0.123f);
    proc->setParam ("pitchMax", 7.0f);
    proc->setParam (SlicerAudioProcessor::muteId (1), 1.0f);
    proc->ui.locks[1][0] = true;
    proc->ui.background = juce::Colour (0xff112233);
    proc->setParam ("pitchGrid", 2.0f);
    proc->setParam ("scale", 3.0f);
    const auto json = juce::JSON::toString (proc->snapshotSession());
    outDir.getChildFile ("session.json").replaceWithText (json);

    auto proc2 = std::make_unique<SlicerAudioProcessor>();
    check (proc2->applySession (juce::JSON::parse (json)), "session JSON applies");
    check (proc2->getLayerCount() == 3, "layerCount restored");
    check (std::abs (proc2->getParam ("node0x") - 0.123f) < 1e-4f, "node restored");
    check (juce::roundToInt (proc2->getParam ("pitchMax")) == 7, "pitch range restored");
    check (proc2->isMuted (1) && ! proc2->isMuted (0), "mutes restored from boxes[].m");
    check (proc2->ui.locks[1][0], "axis locks restored");
    check (proc2->ui.background == juce::Colour (0xff112233), "background restored");
    check (proc2->getModelParams().grid == slicer::PitchGrid::Scale && proc2->getModelParams().scale == 3, "pitch grid and scale restored");
    {
        auto old = juce::JSON::parse (json);
        old.getDynamicObject()->removeProperty ("pitchGrid");
        old.getDynamicObject()->setProperty ("snapGrid", true);
        auto proc3 = std::make_unique<SlicerAudioProcessor>();
        proc3->applySession (old);
        check (proc3->getModelParams().grid == slicer::PitchGrid::Cents, "older sessions: snapGrid true -> Cents grid");
    }
    proc->setParam ("pitchGrid", 0.0f);
    check (std::abs (proc2->boxes[2].y.load() - proc->boxes[2].y.load()) < 1e-6f, "box positions restored");

    // A session written by the web version (subset of fields, 3-digit colour)
    const char* webSession = R"({"app":"Slicer","version":2,"layerCount":2,
        "boxes":[{"x":0.1,"y":0.2,"m":false,"vx":0.3,"vy":-0.2},{"x":0.9,"y":0.7,"m":true,"vx":0.1,"vy":0.4}],
        "nodes":[{"x":0.5,"y":0.5},{"x":0.3,"y":0.6},{"x":0.5,"y":0.25}],
        "clip":{"start":0.2,"end":0.6},"pitch":{"b":-24,"c":0,"t":24,"micro":true},
        "reverse":true,"bounce":false,"auto":{"box":0.4},"master":0.5,"bgColor":"#abc","guides":false})";
    check (proc2->applySession (juce::JSON::parse (webSession)), "web-version session applies");
    check (proc2->getLayerCount() == 2 && proc2->isMuted (1), "web session layers + mute");
    check (proc2->getParam ("reverse") > 0.5f && proc2->getParam ("bounce") < 0.5f, "web session switches");
    check (std::abs (proc2->getParam ("masterDb") - slicer::gainToDb (0.5f)) < 0.06f, "master gain -> dB");
    check (proc2->ui.background == juce::Colour (0xffaabbcc) && ! proc2->ui.guides, "short hex colour + guides");
    check (! proc2->applySession (juce::JSON::parse ("{\"foo\":1}")), "invalid session rejected");

    juce::MemoryBlock state;
    proc->getStateInformation (state);
    auto proc3 = std::make_unique<SlicerAudioProcessor>();
    proc3->setStateInformation (state.getData(), (int) state.getSize());
    waitFor ([&] { return proc3->getActiveSample() != nullptr && ! proc3->isLoadingSamples(); });
    check (proc3->getActiveSample() != nullptr && proc3->getActiveSample()->file == wavFile, "plugin state reloads the sample library");
    check (std::abs (proc3->getParam ("node0x") - 0.123f) < 1e-4f, "plugin state restores parameters");

    {   // Sessions carry the loaded samples
        const auto snap = proc->snapshotSession();
        const auto* smp = snap["samples"].getArray();
        check (smp != nullptr && smp->size() == 1 && (*smp)[0]["path"].toString() == wavFile.getFullPathName()
                   && (int) snap["activeSample"] == 0, "session lists the loaded samples");

        auto fresh = std::make_unique<SlicerAudioProcessor>();
        check (fresh->applySession (snap), "session with samples applies");
        waitFor ([&] { return fresh->getActiveSample() != nullptr && ! fresh->isLoadingSamples(); });
        check (fresh->getActiveSample() != nullptr && fresh->getActiveSample()->file == wavFile, "session reloads its samples");

        const int libVersion = fresh->libraryVersion.load();
        fresh->applySession (snap);
        check (fresh->libraryVersion.load() == libVersion && ! fresh->isLoadingSamples(),
               "same samples already loaded -> no reload (instant switching)");

        // Session moved to another folder together with its sample: found by name
        auto moved = outDir.getChildFile ("moved");
        moved.createDirectory();
        wavFile.copyFileTo (moved.getChildFile (wavFile.getFileName()));
        auto relocated = juce::JSON::parse (juce::JSON::toString (snap));
        (*relocated["samples"].getArray())[0].getDynamicObject()->setProperty ("path", "/no/such/dir/" + wavFile.getFileName());
        auto other = std::make_unique<SlicerAudioProcessor>();
        other->applySession (relocated, moved.getChildFile ("s.json"));
        waitFor ([&] { return other->getActiveSample() != nullptr && ! other->isLoadingSamples(); });
        check (other->getActiveSample() != nullptr && other->getActiveSample()->file == moved.getChildFile (wavFile.getFileName())
                   && other->lastMissingSamples.isEmpty(), "missing sample found next to the session file");

        // Switching to a session with other samples keeps playing (or stopped): the old sample
        // plays on while the new ones load, then the library is swapped in one go.
        {
            auto movedSnap = juce::JSON::parse (juce::JSON::toString (snap));
            (*movedSnap["samples"].getArray())[0].getDynamicObject()->setProperty (
                "path", moved.getChildFile (wavFile.getFileName()).getFullPathName());
            fresh->setParam ("play", 1.0f);
            fresh->applySession (movedSnap);
            const bool oldStillActive = fresh->getActiveSample() != nullptr && fresh->getActiveSample()->file == wavFile;
            waitFor ([&] { return ! fresh->isLoadingSamples(); });
            check (fresh->isPlaying() && oldStillActive && fresh->getLibrary().size() == 1
                       && fresh->getActiveSample() != nullptr
                       && fresh->getActiveSample()->file == moved.getChildFile (wavFile.getFileName()),
                   "switching session while playing keeps playing");
            fresh->setParam ("play", 0.0f);
            fresh->applySession (snap);
            waitFor ([&] { return ! fresh->isLoadingSamples(); });
            check (! fresh->isPlaying() && fresh->getActiveSample() != nullptr && fresh->getActiveSample()->file == wavFile,
                   "switching session while stopped stays stopped");
        }

        (*relocated["samples"].getArray())[0].getDynamicObject()->setProperty ("name", "gone.wav");
        auto none = std::make_unique<SlicerAudioProcessor>();
        none->applySession (relocated, outDir.getChildFile ("elsewhere/s.json"));
        check (none->lastMissingSamples.size() == 1 && none->lastMissingSamples[0] == "gone.wav" && none->getLibrary().isEmpty(),
               "missing samples are reported, nothing loaded");

        // The session list is saved with the plugin / app state
        {
            const juce::ScopedLock sl (proc->sessionsLock);
            proc->sessions["a.json"] = { outDir.getChildFile ("a.json"), snap };
            proc->sessions["b.json"] = { outDir.getChildFile ("b.json"), juce::JSON::parse (webSession) };
            proc->selectedSession = "b.json";
        }
        juce::MemoryBlock st;
        proc->getStateInformation (st);
        auto restored = std::make_unique<SlicerAudioProcessor>();
        const int sv = restored->sessionsVersion.load();
        restored->setStateInformation (st.getData(), (int) st.getSize());
        check (restored->sessions.size() == 2 && restored->selectedSession == "b.json"
                   && restored->sessions["a.json"].file == outDir.getChildFile ("a.json")
                   && SlicerAudioProcessor::isSessionObject (restored->sessions["b.json"].data)
                   && restored->sessionsVersion.load() != sv, "session list survives save / restore of the state");
        waitFor ([&] { return ! restored->isLoadingSamples(); });
        {
            auto otherApp = juce::JSON::parse (webSession);
            otherApp.getDynamicObject()->setProperty ("app", "Lauki");
            check (! SlicerAudioProcessor::isSessionObject (otherApp) && ! restored->applySession (otherApp),
                   "sessions of another app are refused");
        }
        {
            // The session list: picking the current session again must reload it too.
            ReselectComboBox combo;
            combo.addItem ("a", 1); combo.addItem ("b", 2);
            combo.setSelectedId (1, juce::dontSendNotification);
            int changes = 0, reselects = 0;
            combo.onChange   = [&] { ++changes; };
            combo.onReselect = [&] { ++reselects; };
            combo.itemChosen (1);   // same item
            combo.itemChosen (0);   // dismissed
            combo.itemChosen (2);   // another item
            check (reselects == 1 && changes == 1 && combo.getSelectedId() == 2,
                   "session list: choosing the current item again fires");
        }

        // Reset to default: parameters and view back to defaults, samples and session list kept
        proc->resetToDefaults();
        check (std::abs (proc->getParam ("node0x") - 0.5f) < 0.2f && proc->getParam ("node0x") != 0.123f
                   && juce::roundToInt (proc->getParam ("pitchMax")) == 12 && ! proc->isMuted (1)
                   && ! proc->ui.locks[1][0] && proc->ui.background == juce::Colour (0xffe5e7eb)
                   && proc->getLayerCount() == 8, "reset to default restores parameters and view");
        check (proc->getActiveSample() != nullptr && proc->sessions.size() == 2 && proc->isPlaying() == (proc->getParam ("play") > 0.5f),
               "reset keeps samples and the session list");
    }

    std::cout << "Sampling" << std::endl;
    {
        // SAMPLING card (same as Lauki's). Outside the Standalone the input bus starts disabled.
        auto sp = std::make_unique<SlicerAudioProcessor>();
        const auto recDir = outDir.getChildFile ("recordings");
        recDir.deleteRecursively();
        sp->recordingsDir = recDir;
        sp->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> blk (2, 512);
        juce::MidiBuffer midi;
        juce::int64 phase = 0;
        auto renderInput = [&] (int blocks, float amp)
        {
            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < blk.getNumSamples(); ++i, ++phase)
                {
                    const float v = amp * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * (float) phase / 48000.0f);
                    blk.setSample (0, i, v); blk.setSample (1, i, v);
                }
                sp->processBlock (blk, midi);
            }
        };
        auto libSize = [&] { return sp->getLibrary().size(); };
        auto waitLoaded = [&] (int n) { waitFor ([&] { return libSize() == n && ! sp->isLoadingSamples() && sp->getActiveSample() != nullptr; }); };

        auto* inBus = sp->getBus (true, 0);
        check (inBus != nullptr && ! inBus->isEnabled() && sp->getTotalNumInputChannels() == 0,
               "plugin: the input bus exists and starts disabled");
        renderInput (1, 0.5f);
        sp->setRecSource (slicer::RecSource::Input1);
        sp->startSampler();
        check (! sp->isSamplerActive() && sp->getStatus().startsWith ("No audio input"),
               "no input: an input source refuses to start (" + sp->getStatus() + ")");

        sp->releaseResources();
        check (inBus != nullptr && inBus->enable (true) && sp->getTotalNumInputChannels() == 2, "the host can enable a stereo input");
        sp->prepareToPlay (48000.0, 512);
        renderInput (1, 0.0f);   // the recorder learns how many inputs there are
        sp->setRecSource (slicer::RecSource::Input12);
        sp->setRecThresholdDb (-30.0f);
        sp->startSampler();
        check (sp->recorder.getState() == slicer::SampleRecorder::State::Waiting, "with Start at: Sample waits for the signal");
        renderInput (10, 0.001f);   // -60 dB: below Start at
        check (sp->recorder.getState() == slicer::SampleRecorder::State::Waiting && sp->recorder.recordedSeconds() < 1.0e-9,
               "quiet input: still waiting, nothing written");
        renderInput (47, 0.5f);     // ~0.5 s of sound
        check (sp->recorder.getState() == slicer::SampleRecorder::State::Recording, "the signal crosses Start at: recording");
        {
            float l = 0, r = 0; sp->recorder.takePeaks (l, r);
            check (l > 0.4f && l < 0.6f, "the meter reads the input (" + juce::String (l, 2) + ")");
        }
        check (blk.getMagnitude (0, 512) < 1.0e-6f, "the input does not reach the output");
        sp->stopSampler();
        check (! sp->isSamplerActive(), "stopped");
        waitLoaded (1);
        if (auto s = sp->getActiveSample())
        {
            check (s->file == recDir.getChildFile ("rec-001.wav") && s->name == "rec-001.wav",
                   "saved as recordings/rec-001.wav and made the active sample: " + s->file.getFullPathName());
            check (s->buffer.getNumChannels() == 2 && std::abs (s->getDurationSeconds() - 47 * 512 / 48000.0) < 0.02,
                   "stereo, starts at the crossing (+pre-roll): " + juce::String (s->getDurationSeconds(), 3) + " s");
            std::unique_ptr<juce::AudioFormatReader> rd (juce::WavAudioFormat().createReaderFor (new juce::FileInputStream (s->file), true));
            check (rd != nullptr && rd->usesFloatingPointData && rd->bitsPerSample == 32, "32-bit float WAV");
        }
        else check (false, "the recording is loaded");

        sp->setRecThresholdDb (slicer::kRecThresholdOff);
        sp->setRecSource (slicer::RecSource::Input2);
        sp->startSampler();
        check (sp->recorder.getState() == slicer::SampleRecorder::State::Recording, "Start at off: samples at once");
        sp->setRecSource (slicer::RecSource::Output);
        check (sp->recSource() == slicer::RecSource::Input2, "the source is fixed while sampling");
        renderInput (20, 0.25f);
        sp->stopSampler();
        waitLoaded (2);
        check (sp->getActiveSample() != nullptr && sp->getActiveSample()->name == "rec-002.wav"
                   && sp->getActiveSample()->buffer.getNumChannels() == 1, "Input 2 gives a mono rec-002");

        // Slicer's own output (rec-002 playing)
        sp->setParam ("play", 1.0f);
        renderInput (20, 0.0f);
        sp->setRecSource (slicer::RecSource::Output);
        sp->startSampler();
        renderInput (60, 0.0f);
        sp->stopSampler();
        sp->setParam ("play", 0.0f);
        renderInput (10, 0.0f);
        waitLoaded (3);
        if (auto s = sp->getActiveSample())
            check (s->name == "rec-003.wav" && s->buffer.getNumChannels() == 2 && s->buffer.getMagnitude (0, 0, s->buffer.getNumSamples()) > 0.05f,
                   "Slicer output sampled in stereo, with the sound that was playing");

        // "Make it the active sample" off: only added to the list
        sp->recMakeActive = false;
        sp->setRecThresholdDb (slicer::kRecThresholdOff);
        sp->setRecSource (slicer::RecSource::Input1);
        sp->startSampler();
        renderInput (10, 0.3f);
        sp->stopSampler();
        waitFor ([&] { return libSize() == 4 && ! sp->isLoadingSamples(); });
        check (libSize() == 4 && sp->getActiveSample() != nullptr && sp->getActiveSample()->name == "rec-003.wav"
                   && sp->getLibrary()[3]->name == "rec-004.wav" && sp->getStatus() == "\"rec-004.wav\" added to the samples.",
               "Make it the active sample off: only added to the list (" + sp->getStatus() + ")");
        sp->removeSample (3);
        recDir.getChildFile ("rec-004.wav").deleteFile();
        sp->recMakeActive = true;

        // Start at never reached
        sp->setRecSource (slicer::RecSource::Input12);
        sp->setRecThresholdDb (-30.0f);
        sp->startSampler();
        renderInput (10, 0.0f);
        sp->stopSampler();
        check (! sp->isLoadingSamples() && libSize() == 3 && sp->getStatus().startsWith ("Nothing recorded")
                   && ! recDir.getChildFile ("rec-004.wav").exists(), "nothing recorded: told, no file, nothing loaded");

        // the 1 minute limit: writing stops at 60 s, then the timer stops it and loads it
        sp->setRecThresholdDb (slicer::kRecThresholdOff);
        sp->startSampler();
        for (int i = 0; i < 120 && ! sp->recorder.reachedLimit(); ++i)
        {
            renderInput (60, 0.1f);          // ~0.64 s per round, so the writer thread keeps up
            juce::Thread::sleep (15);
        }
        check (std::abs (sp->recorder.recordedSeconds() - slicer::kRecMaxSeconds) < 0.001,
               "sampling stops writing at the limit (" + juce::String (sp->recorder.recordedSeconds(), 3) + " s)");
        sp->checkSamplerLimit();
        waitLoaded (4);
        check (! sp->isSamplerActive() && sp->getActiveSample() != nullptr
                   && std::abs (sp->getActiveSample()->getDurationSeconds() - slicer::kRecMaxSeconds) < 0.001,
               "at the limit it stops by itself and loads the sample");

        // the card's settings are in the plugin state, not in sessions
        sp->setRecSource (slicer::RecSource::Input2);
        sp->setRecThresholdDb (-20.0f);
        sp->recMakeActive = false;
        juce::MemoryBlock st;
        sp->getStateInformation (st);
        auto back = std::make_unique<SlicerAudioProcessor>();
        back->setStateInformation (st.getData(), (int) st.getSize());
        check (back->recSource() == slicer::RecSource::Input2 && std::abs (back->recThresholdDb() + 20.0f) < 1e-4f
                   && ! back->recMakeActive, "source, Start at and Make it the active sample survive save / restore of the state");
        check (! sp->snapshotSession().hasProperty ("recSource"), "sessions do not carry the sampling settings");
        waitFor ([&] { return ! back->isLoadingSamples(); });

        // the card while sampling, at the default window size
        sp->recMakeActive = true;
        sp->setRecSource (slicer::RecSource::Output);
        sp->setRecThresholdDb (-24.0f);
        sp->setParam ("play", 1.0f);
        sp->startSampler();
        renderInput (40, 0.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed (sp->createEditor());
        ed->setSize (1280, 780);
        InspectorPanel* panel = nullptr;
        for (auto* c : ed->getChildren())
            if ((panel = dynamic_cast<InspectorPanel*> (c)) != nullptr) break;
        check (panel != nullptr && panel->fitsWithoutScrolling(), "the right panel fits at the default size (1280 x 780) without scrolling");
        if (panel != nullptr) { renderInput (4, 0.0f); panel->tickSampler(); }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto shot = outDir.getChildFile ("sampling.png");
        shot.deleteFile();
        juce::FileOutputStream fos (shot);
        juce::PNGImageFormat().writeImageToStream (img, fos);
        ed.reset();
        sp->stopSampler();
        waitFor ([&] { return ! sp->isLoadingSamples() && libSize() == 5; });

        // delete (one sample) next to delete all
        {
            sp->activateSample (4);
            sp->setParam ("play", 1.0f);
            const auto active = sp->getActiveSample();
            sp->removeSample (0);
            check (libSize() == 4 && sp->getActiveSample() == active && sp->getActiveIndex() == 3
                       && sp->getStatus() == "Deleted \"rec-001.wav\" from the library.",
                   "delete: another sample goes, the active one stays (" + sp->getStatus() + ")");
            sp->removeSample (3);
            check (libSize() == 3 && sp->getActiveIndex() == 2 && sp->getActiveSample() != active && sp->isPlaying(),
                   "delete the active sample: the previous one takes over and keeps playing");
            check (recDir.getChildFile ("rec-001.wav").existsAsFile(), "delete keeps the file on disk");
            for (int i = 0; i < 3; ++i) sp->removeSample (0);
            renderInput (4, 0.0f);
            check (libSize() == 0 && sp->getActiveSample() == nullptr && ! sp->isPlaying(), "delete the last one: empty, stopped");
        }
    }

    std::cout << "Robustness" << std::endl;
    {
        auto rp = std::make_unique<SlicerAudioProcessor>();
        rp->prepareToPlay (48000.0, 512);
        rp->loadSampleFiles ({ wavFile });
        waitFor ([&] { return rp->getActiveSample() != nullptr && ! rp->isLoadingSamples(); });
        juce::AudioBuffer<float> rout;

        // Rec WAV: 24-bit stereo (ixi-juce-guide §3, same as Lauki); nothing written = nothing to save
        check (rp->startRecording() && rp->isRecording(), "Rec WAV starts");
        const auto emptyTmp = rp->stopRecording();
        check (! rp->isRecording() && rp->getRecordedFrames() == 0,
               "Rec WAV stopped with no audio processed: 0 frames (the editor says \"Nothing was recorded\")");
        emptyTmp.deleteFile();
        rp->setParam ("play", 1.0f);
        rp->startRecording();
        render (*rp, rout, 20);
        const auto recTmp = rp->stopRecording();
        check (rp->getRecordedFrames() == 20 * 512, "Rec WAV counts the frames it wrote (" + juce::String (rp->getRecordedFrames()) + ")");
        {
            std::unique_ptr<juce::AudioFormatReader> rd (juce::WavAudioFormat().createReaderFor (new juce::FileInputStream (recTmp), true));
            check (rd != nullptr && rd->bitsPerSample == 24 && ! rd->usesFloatingPointData && rd->numChannels == 2
                       && rd->lengthInSamples == 20 * 512, "Rec WAV file: 24-bit stereo with every frame");
        }
        recTmp.deleteFile();

        // a host bypass gives silence: the input (open for the SAMPLING card) never reaches the output
        {
            auto bp = std::make_unique<SlicerAudioProcessor>();
            bp->getBus (true, 0)->enable (true);
            bp->prepareToPlay (48000.0, 512);
            juce::AudioBuffer<float> b (2, 512);
            for (int ch = 0; ch < 2; ++ch) juce::FloatVectorOperations::fill (b.getWritePointer (ch), 0.5f, 512);
            juce::MidiBuffer m;
            bp->processBlockBypassed (b, m);
            check (b.getMagnitude (0, 512) < 1.0e-9f, "bypassed by the host: silence, the input does not pass through");
        }

        // mono output with a stereo input: the buffer has two channels but the host hears the first one only,
        // so Slicer must render the mono downmix there. One layer panned hard right: in stereo its left is silent.
        {
            auto mp = std::make_unique<SlicerAudioProcessor>();
            juce::AudioProcessor::BusesLayout layout;
            layout.inputBuses.add (juce::AudioChannelSet::stereo());
            layout.outputBuses.add (juce::AudioChannelSet::mono());
            const bool laidOut = mp->setBusesLayout (layout);
            mp->prepareToPlay (48000.0, 512);
            mp->loadSampleFiles ({ wavFile });
            waitFor ([&] { return mp->getActiveSample() != nullptr && ! mp->isLoadingSamples(); });
            mp->setParam ("layers", 1.0f);
            mp->boxes[0].x.store (1.0f);
            mp->boxes[0].y.store (0.5f);
            mp->setParam ("play", 1.0f);
            juce::AudioBuffer<float> mout;
            render (*mp, mout, 20);
            const float monoPeak = mout.getMagnitude (0, 0, mout.getNumSamples());   // render() measures both channels
            check (laidOut && mp->getTotalNumOutputChannels() == 1 && monoPeak > 0.01f,
                   "mono output + stereo input: the mono downmix is on the channel the host hears (peak "
                       + juce::String (monoPeak, 3) + ")");
        }

        // a file whose header claims hours (here a FLAC saying 9 h) is refused, not allocated
        {
            auto broken = outDir.getChildFile ("broken_header.flac");
            broken.deleteFile();
            {
                juce::AudioBuffer<float> b (1, 4410);
                b.clear();
                std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (broken);
                auto w = juce::FlacAudioFormat().createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (44100)
                                                                                                    .withNumChannels (1)
                                                                                                    .withBitsPerSample (16));
                if (w != nullptr) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
            }
            juce::MemoryBlock bytes;
            broken.loadFileAsData (bytes);
            auto* d = static_cast<juce::uint8*> (bytes.getData());
            const bool isFlac = bytes.getSize() > 26 && std::memcmp (d, "fLaC", 4) == 0 && (d[4] & 0x7f) == 0;   // STREAMINFO first
            if (isFlac)
            {
                // STREAMINFO total samples: the low 4 bits of byte 21 and bytes 22-25 (big-endian)
                const juce::uint32 total = 1500000000u;
                d[21] = (juce::uint8) (d[21] & 0xf0);
                for (int i = 0; i < 4; ++i) d[22 + i] = (juce::uint8) (total >> (24 - 8 * i));
                broken.replaceWithData (bytes.getData(), bytes.getSize());
            }
            const int before = rp->getLibrary().size();
            rp->loadSampleFiles ({ broken });
            waitFor ([&] { return ! rp->isLoadingSamples(); });
            check (isFlac && rp->getLibrary().size() == before && rp->getStatus().contains ("too long"),
                   "a header claiming hours is refused (" + rp->getStatus() + ")");
            broken.deleteFile();
        }

        // opening Help (H) in the middle of a node drag closes the host gesture the drag opened
        {
            struct Gestures : juce::AudioProcessorListener
            {
                int begins = 0, ends = 0;
                void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
                void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
                void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { ++begins; }
                void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override   { ++ends; }
            } gestures;
            rp->setParam ("node0x", 0.2f); rp->setParam ("node0y", 0.2f);
            rp->setParam ("node1x", 0.8f); rp->setParam ("node1y", 0.8f);
            rp->setParam ("node2x", 0.5f); rp->setParam ("node2y", 0.5f);
            std::unique_ptr<juce::AudioProcessorEditor> ed (rp->createEditor());
            ed->setSize (1280, 780);
            FieldComponent* field = nullptr;
            for (auto* c : ed->getChildren())
                if ((field = dynamic_cast<FieldComponent*> (c)) != nullptr) break;
            if (field != nullptr)
            {
                rp->addListener (&gestures);
                const juce::Point<float> at (0.2f * (float) field->getWidth(), 0.2f * (float) field->getHeight());
                const auto now = juce::Time::getCurrentTime();
                const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), at, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          field, field, now, at, now, 1, false);
                field->mouseDown (e);
                const int begun = gestures.begins;
                ed->keyPressed (juce::KeyPress ('h', {}, 'h'));
                field->mouseUp (e);
                rp->removeListener (&gestures);
                check (begun == 2 && gestures.ends == 2, "Help opened mid-drag ends the node's host gestures ("
                           + juce::String (gestures.begins) + " begun, " + juce::String (gestures.ends) + " ended)");
            }
            else check (false, "the editor has a field");
        }
    }

    std::cout << "Editor" << std::endl;
    {
        proc->setParam ("layers", 8.0f);
        proc->setParam ("clipStart", 0.1f);
        proc->setParam ("clipEnd", 0.85f);
        proc->setParam ("play", 1.0f);
        render (*proc, out, 30);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        ed->setSize (1360, 800);
        ui::Toast* toast = nullptr;
        for (auto* c : ed->getChildren())
            if ((toast = dynamic_cast<ui::Toast*> (c)) != nullptr) break;
        waitFor ([] { return false; }, 300);
        check (toast != nullptr && ! toast->isVisible(), "no toast when the editor opens");
        check (toast != nullptr && toast->getRight() <= 1360 - 290 - 16 + 1 && toast->getBottom() <= 800 - 16,
               "toast placed at the bottom right of the field (" + (toast ? toast->getBounds().toString() : juce::String()) + ")");
        render (*proc, out, 5);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto shot = outDir.getChildFile ("editor.png");
        shot.deleteFile();
        juce::FileOutputStream fos (shot);
        juce::PNGImageFormat().writeImageToStream (img, fos);
        check (img.isValid(), "editor renders (" + shot.getFullPathName() + ")");

        for (auto [grid, name] : { std::pair { 2.0f, "grid-scale.png" }, std::pair { 3.0f, "grid-harmonic.png" } })
        {
            proc->setParam ("pitchGrid", grid);
            std::unique_ptr<juce::AudioProcessorEditor> ged (proc->createEditor());   // refreshes in its constructor
            ged->setSize (1360, 800);
            auto gimg = ged->createComponentSnapshot (ged->getLocalBounds(), true, 2.0f);
            auto gshot = outDir.getChildFile (name);
            gshot.deleteFile();
            juce::FileOutputStream gos (gshot);
            juce::PNGImageFormat().writeImageToStream (gimg, gos);
        }
        proc->setParam ("pitchGrid", 0.0f);

        {
            // no samples: the Sample menu reads "— Choose or import audio —" (ixi-juce-guide §3)
            auto ep = std::make_unique<SlicerAudioProcessor>();
            std::unique_ptr<juce::AudioProcessorEditor> eed (ep->createEditor());
            eed->setSize (1280, 780);
            bool emptyText = false;
            std::function<void (juce::Component&)> find = [&] (juce::Component& c)
            {
                if (auto* cb = dynamic_cast<juce::ComboBox*> (&c))
                    if (cb->getTextWhenNoChoicesAvailable() == juce::String::fromUTF8 ("\xe2\x80\x94 Choose or import audio \xe2\x80\x94"))
                        emptyText = true;
                for (auto* ch : c.getChildren()) find (*ch);
            };
            find (*eed);
            check (emptyText, "empty Sample menu: \"Choose or import audio\"");
            auto eimg = eed->createComponentSnapshot (eed->getLocalBounds(), true, 2.0f);
            auto eshot = outDir.getChildFile ("empty.png");
            eshot.deleteFile();
            juce::FileOutputStream eos (eshot);
            juce::PNGImageFormat().writeImageToStream (eimg, eos);
        }

        ed->keyPressed (juce::KeyPress ('h', juce::ModifierKeys(), 'h'));
        auto helpImg = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto helpShot = outDir.getChildFile ("help.png");
        helpShot.deleteFile();
        juce::FileOutputStream hos (helpShot);
        juce::PNGImageFormat().writeImageToStream (helpImg, hos);
        check (helpImg.isValid(), "help overlay renders");
        ed.reset();
    }

    // Last: it runs the message loop, which can only be done once per process.
    std::cout << "Host thread" << std::endl;
    {
        // A host (the LV2 wrapper on Linux, many DAWs) calls setState / getState from its own
        // thread while our message thread runs the editor and the timers on the same data.
        juce::MemoryBlock stateA, stateB;
        proc->setParam ("layers", 8.0f);
        proc->getStateInformation (stateA);
        proc->setParam ("layers", 3.0f);
        proc->setParam ("play", 1.0f);
        proc->getStateInformation (stateB);

        std::unique_ptr<juce::AudioProcessorEditor> win (proc->createEditor());
        win->setSize (1360, 800);
        win->addToDesktop (0);
        win->setVisible (true);

        std::atomic<bool> done { false };
        std::atomic<int> badStates { 0 };
        std::thread host ([&]
        {
            juce::AudioBuffer<float> b (2, 256);
            juce::MidiBuffer m;
            for (int i = 0; i < 300; ++i)
            {
                const auto& st = (i % 2 == 0) ? stateA : stateB;
                proc->setStateInformation (st.getData(), (int) st.getSize());
                for (int k = 0; k < 4; ++k) proc->processBlock (b, m);
                juce::MemoryBlock back;
                proc->getStateInformation (back);
                if (back.getSize() < 100) ++badStates;
                juce::Thread::sleep (1);
            }
            proc->postStatus ("Session \"drums\" loaded. Missing: kick.wav.");
            juce::Thread::sleep (400);   // the editor picks it up at its next tick
            done = true;
            juce::MessageManager::callAsync ([] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
        });
        juce::Timer::callAfterDelay (120000, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
        juce::MessageManager::getInstance()->runDispatchLoop();
        host.join();
        check (done.load(), "300 set/get state calls from a host thread while the editor runs");
        check (badStates == 0, "the state always comes back");
        check ((int) proc->getParam ("layers") == 3, "the last state set wins");
        ui::Toast* toast = nullptr;
        for (auto* c : win->getChildren())
            if ((toast = dynamic_cast<ui::Toast*> (c)) != nullptr) break;
        check (toast != nullptr && toast->isVisible() && toast->text == "Session \"drums\" loaded. Missing: kick.wav.",
               "messages show as a toast (" + (toast ? toast->text : juce::String()) + ")");
        if (toast != nullptr)
        {
            const auto shot = win->createComponentSnapshot (win->getLocalBounds(), true, 2.0f);
            juce::File png = outDir.getChildFile ("toast.png");
            png.deleteFile();
            juce::FileOutputStream os (png);
            juce::PNGImageFormat().writeImageToStream (shot, os);
        }
        win.reset();
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " FAILURE(S)") << std::endl;
    return failures == 0 ? 0 : 1;
}
