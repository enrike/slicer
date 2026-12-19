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

#include "PluginProcessor.h"
#include "UiKit.h"
#include "Toast.h"
#include "Widgets.h"
#include "FieldComponent.h"
#include "InspectorPanel.h"
#include "HelpOverlay.h"
#include <map>

class SlicerAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   public juce::FileDragAndDropTarget,
                                   private juce::Timer
{
public:
    explicit SlicerAudioProcessorEditor (SlicerAudioProcessor&);
    ~SlicerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override  { return true; }
    void fileDragEnter (const juce::StringArray&, int, int) override  { setDropOverlay (true); }
    void fileDragExit (const juce::StringArray&) override             { setDropOverlay (false); }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void timerCallback() override;
    void status (const juce::String& s)    { proc.postStatus (s); }
    void setDropOverlay (bool);

    void togglePlay();
    void toggleRecording();
    void showPanel (bool);
    void openHelp();
    void closeHelp();
    void toggleGuides();

    void chooseSampleFiles();
    void saveSession();
    void importSession();
    void selectSession (int index);
    void resetToDefault();
    void newSession();
    void removeSession (int index);
    void rebuildSessionList (const juce::String& selectKey);
    void chooseBackground (juce::Component& anchor);
    void onEngineBadgeClicked();

    SlicerAudioProcessor& proc;
    ui::SlicerLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    // top bar
    std::unique_ptr<ui::LogoLink> logoLink;   // the ixi logo is the link to the site (ixi-juce-guide §3)
    ui::Toast toast;   // messages (bottom right of the field), as in Lauki
    ui::StyledButton playBtn { "Play", ui::StyledButton::play() };
    ui::Badge engineBadge;
    VuMeter vu;
    PeakReadout peakL { "L" }, peakR { "R" };
    ui::TextItem volLbl { ui::sans (10.0f), ui::slate700 };
    juce::Slider masterSlider;
    juce::AudioProcessorValueTreeState::SliderAttachment masterAttachment;
    ui::TextItem masterDbLbl { ui::mono (10.0f), ui::slate700, juce::Justification::centredRight };
    ui::StyledButton recBtn { "Rec WAV", ui::StyledButton::normal() };
    ui::StyledButton helpBtn { "Help", ui::StyledButton::normal() };
    ui::StyledButton panelBtn { "Hide Panel", ui::StyledButton::normal() };
    juce::Rectangle<int> masterGroupBounds, titleArea, hintsArea;

    FieldComponent field;
    InspectorPanel sidePanel;
    HelpOverlay help;
    bool panelVisible = true;
    bool maximiseButtonRequested = false;
    bool windowMaximised = false;                 // our own record: the window manager may lose JUCE's
    juce::Rectangle<int> windowRestoreBounds;     // size to go back to when un-maximising

    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastDirectory;

    double lastTickMs = 0, lastVuMs = 0, lastLabelsMs = 0;
    int frame = 0, lastStatusSerial = -1, lastLayoutVersion = -1, lastSessionsVersion = -1;
    int playShown = -1;                                  // play state the Play button shows (-1: not set yet)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlicerAudioProcessorEditor)
};
