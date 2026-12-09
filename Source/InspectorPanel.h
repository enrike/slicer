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

#include "UiKit.h"
#include "Widgets.h"

/** Right-hand inspector panel (the <aside> of the web version). */
class InspectorPanel : public juce::Component
{
public:
    struct Actions
    {
        std::function<void()> loadSamples, saveSession, importSession, resetToDefault, newSession;
        std::function<void (juce::Component& anchor)> chooseBackground;
        std::function<void (int index)> selectSession, removeSession;
        std::function<void (const juce::String&)> status;
    };

    InspectorPanel (SlicerAudioProcessor&, Actions);
    ~InspectorPanel() override;

    /** Pulls the current processor state into the widgets (call periodically). */
    void refresh();
    void setSessions (const juce::StringArray& names, int selectedIndex);
    /** SAMPLING card meter, state badge and button (call at the meter rate). */
    void tickSampler();
    /** True when every card fits in the panel's height (no scroll bar). */
    bool fitsWithoutScrolling() const;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Content;
    std::unique_ptr<Content> content;
    juce::Viewport viewport;
};
