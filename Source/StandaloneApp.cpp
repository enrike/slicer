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

// The standalone application. It is JUCE's StandaloneFilterApp with one change: the
// window's "Options" menu only offers the audio/MIDI settings. Saving, loading and
// resetting the state is done with the Session section of the panel instead. On Linux it
// switches once to JACK if a server answers (flag jackChecked; see the ixi-juce-guide, §4).
// (Enabled by JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 in CMakeLists.txt.)

#include <JuceHeader.h>

#if JucePlugin_Build_Standalone && JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{
class SlicerStandaloneWindow final : public juce::StandaloneFilterWindow
{
public:
    using StandaloneFilterWindow::StandaloneFilterWindow;

private:
    // Replaces JUCE's menu (Audio/MIDI settings, save / load / reset state).
    void buttonClicked (juce::Button* button) override
    {
        juce::PopupMenu menu;
        menu.addItem (1, TRANS ("Audio/MIDI Settings..."));
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (button),
                            [safe = juce::Component::SafePointer<SlicerStandaloneWindow> (this)] (int result)
                            {
                                if (safe != nullptr && result == 1)
                                    safe->pluginHolder->showAudioSettingsDialog();
                            });
    }
};

class SlicerStandaloneApp final : public juce::JUCEApplication
{
public:
    SlicerStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = juce::CharPointer_UTF8 (JucePlugin_Name);
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
       #else
        options.folderName          = "";
       #endif
        appProperties.setStorageParameters (options);
    }

    const juce::String getApplicationName() override           { return juce::CharPointer_UTF8 (JucePlugin_Name); }
    const juce::String getApplicationVersion() override        { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override                 { return true; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String&) override
    {
        if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
        {
            pluginHolder = createPluginHolder();   // no display: run without a window
            return;
        }
        mainWindow = std::make_unique<SlicerStandaloneWindow> (
            getApplicationName(),
            juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
            createPluginHolder());
        mainWindow->setVisible (true);
    }

    void shutdown() override
    {
        pluginHolder = nullptr;
        mainWindow = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (pluginHolder != nullptr)
            pluginHolder->savePluginState();
        if (mainWindow != nullptr)
            mainWindow->pluginHolder->savePluginState();

        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            juce::Timer::callAfterDelay (100, []
            {
                if (auto* app = juce::JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
        }
        else
        {
            quit();
        }
    }

private:
    std::unique_ptr<juce::StandalonePluginHolder> createPluginHolder()
    {
       #ifdef JucePlugin_PreferredChannelConfigurations
        constexpr juce::StandalonePluginHolder::PluginInOuts channels[] { JucePlugin_PreferredChannelConfigurations };
        const juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfig (channels, juce::numElementsInArray (channels));
       #else
        const juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfig;
       #endif
        auto* settings = appProperties.getUserSettings();
        const bool jackChecked = settings->getBoolValue ("jackChecked", false);
        auto holder = std::make_unique<juce::StandalonePluginHolder> (settings, false, juce::String{},
                                                                      nullptr, channelConfig, false);
       #if JUCE_LINUX && JUCE_JACK
        // Once on Linux (also over a setup saved by an older version): if a JACK server answers (jackd, or
        // PipeWire's pipewire-jack), use it, so the app is one client in qpwgraph / Helvum / Carla. Otherwise
        // ALSA as before; a device chosen later in Audio/MIDI Settings is saved and always wins.
        if (! jackChecked)
        {
            preferJack (holder->deviceManager);
            holder->saveAudioDeviceState();   // keep the switch even if this run does not quit cleanly
            settings->setValue ("jackChecked", true);
            settings->saveIfNeeded();
        }
       #else
        juce::ignoreUnused (jackChecked);
       #endif
        // The input only feeds the Sampling recorder and never reaches the output (no feedback loop),
        // so it stays open (JUCE mutes it by default).
        holder->getMuteInputValue().setValue (false);
        return holder;
    }

   #if JUCE_LINUX && JUCE_JACK
    static void preferJack (juce::AudioDeviceManager& dm)
    {
        for (auto* type : dm.getAvailableDeviceTypes())
        {
            if (type->getTypeName() != "JACK") continue;
            type->scanForDevices();   // never starts a server
            if (type->getDeviceNames (false).isEmpty()) return;
            dm.setCurrentAudioDeviceType ("JACK", true);
            auto setup = dm.getAudioDeviceSetup();
            setup.useDefaultInputChannels = setup.useDefaultOutputChannels = true;
            dm.setAudioDeviceSetup (setup, true);
            return;
        }
    }
   #endif

    juce::ApplicationProperties appProperties;
    std::unique_ptr<SlicerStandaloneWindow> mainWindow;
    std::unique_ptr<juce::StandalonePluginHolder> pluginHolder;
};
} // namespace

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication() { return new SlicerStandaloneApp(); }

#endif
