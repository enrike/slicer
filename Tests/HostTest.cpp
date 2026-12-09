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

// Loads the built plugin binaries (LV2 and VST3) the way a DAW does and calls them from a host
// thread while the message thread runs: sample-rate changes, set/get state, audio blocks,
// destruction. Checks the binaries load and that nothing hangs or crashes (a host that blocks
// its message thread during getState must not deadlock the plugin). No editor: embedding a
// plugin window does not work under Xvfb. The editor + host thread race is covered in
// SlicerTest ("Host thread"), best run under ThreadSanitizer.
// Run: SlicerHostTest <artefacts dir (…/Slicer_artefacts/Release)> <output dir>

#include <JuceHeader.h>
#include <atomic>
#include <iostream>
#include <thread>

namespace
{
int failures = 0;
void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  [ok]   " : "  [FAIL] ") << what << std::endl;
    if (! ok) ++failures;
}

juce::File writeTone (const juce::File& dir)
{
    const double sr = 44100.0;
    juce::AudioBuffer<float> b (2, (int) sr);
    for (int i = 0; i < b.getNumSamples(); ++i)
        for (int c = 0; c < 2; ++c)
            b.setSample (c, i, (float) (0.5 * std::sin (2 * juce::MathConstants<double>::pi * (220 + 110 * c) * i / sr)));
    auto f = dir.getChildFile ("host_tone.wav");
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (f);
    juce::WavAudioFormat wav;
    auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions{}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (16));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

/** A plugin state as Slicer writes it: a session with one sample, and a session list. */
juce::MemoryBlock makeState (const juce::File& wav)
{
    auto sample = new juce::DynamicObject();
    sample->setProperty ("path", wav.getFullPathName());
    sample->setProperty ("name", wav.getFileName());
    auto session = new juce::DynamicObject();
    session->setProperty ("app", "Slicer");
    session->setProperty ("version", 2);
    session->setProperty ("layerCount", 4);
    session->setProperty ("boxes", juce::Array<juce::var>());
    session->setProperty ("nodes", juce::Array<juce::var>());
    session->setProperty ("samples", juce::Array<juce::var> { juce::var (sample) });
    session->setProperty ("activeSample", 0);
    const juce::var sessionVar (session);

    auto entry = new juce::DynamicObject();
    entry->setProperty ("key", "a.json");
    entry->setProperty ("file", wav.getSiblingFile ("a.json").getFullPathName());
    entry->setProperty ("data", sessionVar);

    juce::ValueTree state ("SlicerState");
    state.setProperty ("version", 2, nullptr);
    state.setProperty ("session", juce::JSON::toString (sessionVar), nullptr);
    state.setProperty ("sessions", juce::JSON::toString (juce::var (juce::Array<juce::var> { juce::var (entry) })), nullptr);
    state.setProperty ("selectedSession", "a.json", nullptr);
    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary (*state.createXml(), mb);
    return mb;
}

void runFormat (juce::AudioPluginFormat& format, const juce::File& bundle, const juce::File& wav, int rounds)
{
    std::cout << format.getName() << ": " << bundle.getFullPathName() << std::endl;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile (types, bundle.getFullPathName());
    check (! types.isEmpty(), format.getName() + " plugin found");
    if (types.isEmpty()) return;

    juce::String error;
    auto plugin = format.createInstanceFromDescription (*types[0], 44100.0, 512, error);
    check (plugin != nullptr, format.getName() + " instance created " + error);
    if (plugin == nullptr) return;
    {
        // SAMPLING card: an optional stereo input that the host can enable; it is never heard
        const auto layout = plugin->getBusesLayout();
        const bool hasIn = plugin->getBusCount (true) == 1 && layout.getMainInputChannelSet().isDisabled();
        check (hasIn, format.getName() + ": optional audio input, disabled by default");
        auto withIn = layout;
        if (plugin->getBusCount (true) == 1) withIn.inputBuses.getReference (0) = juce::AudioChannelSet::stereo();
        const bool enabled = plugin->getBusCount (true) == 1 && plugin->setBusesLayout (withIn)
                             && plugin->getTotalNumInputChannels() == 2;
        check (enabled, format.getName() + ": the host can enable the stereo input");
        if (enabled)
        {
            plugin->prepareToPlay (44100.0, 512);
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer mb;
            float leak = 0;
            for (int k = 0; k < 8; ++k)
            {
                for (int ch = 0; ch < 2; ++ch) juce::FloatVectorOperations::fill (b.getWritePointer (ch), 0.5f, 512);
                plugin->processBlock (b, mb);
                leak = std::max (leak, b.getMagnitude (0, 512));
            }
            check (leak < 1.0e-6f, format.getName() + ": the input does not reach the output");
            plugin->releaseResources();
        }
    }
    plugin->enableAllBuses();
    plugin->prepareToPlay (44100.0, 512);

    const auto state = makeState (wav);
    std::atomic<bool> stateOk { true }, done { false };
    std::atomic<int> roundsDone { 0 };

    // The "host thread": not the message thread of the host, nor the plugin's.
    std::thread host ([&]
    {
        const double rates[] { 48000.0, 96000.0, 44100.0 };
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        for (int r = 0; r < rounds; ++r)
        {
            for (double sr : rates)
            {
                plugin->releaseResources();
                const int blockSize = r % 2 == 0 ? 512 : 256;
                plugin->prepareToPlay (sr, blockSize);
                buffer.setSize (2, blockSize);   // never more than prepared for
                plugin->setStateInformation (state.getData(), (int) state.getSize());
                for (int b = 0; b < 8; ++b)
                {
                    buffer.clear();
                    plugin->processBlock (buffer, midi);
                }
                juce::MemoryBlock out;
                plugin->getStateInformation (out);
                if (out.getSize() < 100)
                {
                    std::cout << "    short state: " << out.getSize() << " bytes" << std::endl;
                    stateOk = false;
                }
            }
            ++roundsDone;
        }
        done = true;
    });

    // The message thread keeps running (the plugin's UI/timers and the host's own locks need it).
    const auto deadline = juce::Time::getMillisecondCounter() + 120000;
    while (! done && juce::Time::getMillisecondCounter() < deadline)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    host.join();

    check (done && roundsDone == rounds, format.getName() + ": " + juce::String (rounds)
                                             + " rounds of sample-rate changes + set/get state from a host thread");
    check (stateOk, format.getName() + ": state comes back after every round");

    juce::MemoryBlock finalState;
    plugin->getStateInformation (finalState);
    check (finalState.getSize() > 100, format.getName() + ": final state is not empty");

    plugin->releaseResources();
    plugin = nullptr;
    check (true, format.getName() + ": plugin destroyed");
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 3)
    {
        std::cerr << "usage: SlicerHostTest <artefacts dir> <output dir> [rounds]" << std::endl;
        return 2;
    }
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File artefacts (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const juce::File outDir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    outDir.createDirectory();
    const int rounds = argc > 3 ? juce::jmax (1, juce::String (argv[3]).getIntValue()) : 25;
    const auto wav = writeTone (outDir);

   #if JUCE_PLUGINHOST_LV2
    {
        juce::LV2PluginFormat lv2;
        const auto bundle = artefacts.getChildFile ("LV2/Slicer.lv2");
        if (bundle.isDirectory()) runFormat (lv2, bundle, wav, rounds);
    }
   #endif
   #if JUCE_PLUGINHOST_VST3
    {
        juce::VST3PluginFormat vst3;
        const auto bundle = artefacts.getChildFile ("VST3/Slicer.vst3");
        if (bundle.exists()) runFormat (vst3, bundle, wav, rounds);
    }
   #endif

    std::cout << (failures == 0 ? "ALL HOST TESTS PASSED" : "HOST TESTS FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
