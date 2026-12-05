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
#include "PluginProcessor.h"

//==============================================================================
/** A ComboBox that also reports picking the item that is already selected (a plain
    ComboBox stays silent then). Used for the session list: choosing the current session
    again reloads it, so you can go back to it after changing things. */
class ReselectComboBox : public juce::ComboBox
{
public:
    std::function<void()> onReselect;

    void showPopup() override
    {
        if (! isEnabled()) return;

        auto menu = *getRootMenu();
        if (menu.getNumItems() == 0)
            menu.addItem (1, getTextWhenNoChoicesAvailable(), false, false);
        for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
            if (auto& item = it.getItem(); item.itemID != 0)
                item.isTicked = (item.itemID == getSelectedId());

        juce::Label* textLabel = nullptr;
        for (auto* c : getChildren())
            if ((textLabel = dynamic_cast<juce::Label*> (c)) != nullptr) break;

        auto& lf = getLookAndFeel();
        menu.setLookAndFeel (&lf);
        auto options = textLabel != nullptr ? lf.getOptionsForComboBoxPopupMenu (*this, *textLabel)
                                            : juce::PopupMenu::Options().withTargetComponent (this);
        menu.showMenuAsync (options, [safe = juce::Component::SafePointer<ReselectComboBox> (this)] (int result)
        {
            if (safe != nullptr) safe->itemChosen (result);
        });
    }

    /** What happens when the popup closes with item id `result` (0 = dismissed). */
    void itemChosen (int result)
    {
        hidePopup();
        if (result == 0 || getNumItems() == 0) return;
        if (result == getSelectedId()) { if (onReselect) onReselect(); }
        else                            setSelectedId (result, juce::sendNotificationSync);
    }
};

//==============================================================================
/** Stereo dBFS bar meter with peak hold (port of drawVuMeter / updateVuMeter). */
class VuMeter : public juce::Component
{
public:
    static constexpr float kMin = -48.0f, kMax = 6.0f, kFloor = -90.0f;

    VuMeter() { setInterceptsMouseClicks (false, false); }

    /** levels in dBFS (-inf allowed). Returns true if the peak readouts changed. */
    void update (double nowMs, double dt, float dbL, float dbR);
    void resetPeaks();
    float getMax (int ch) const { return ch == 0 ? chans[0].max : chans[1].max; }

    void paint (juce::Graphics&) override;

private:
    struct Chan { float disp = kFloor, hold = kFloor; double holdUntil = 0; float max = -std::numeric_limits<float>::infinity(); };
    Chan chans[2];
    int lastSig[4] { -2, -2, -2, -2 };
    float xFor (float db, float left, float right) const;
    void renderStatic (juce::Image&, bool lit) const;
    juce::Image unlitImage, litImage;
};

//==============================================================================
/** "L -3.2" peak readout; click resets both peaks. */
class PeakReadout : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PeakReadout (juce::String channel) : ch (std::move (channel)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void setValue (float maxDb);
    std::function<void()> onClick;
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override  { if (onClick && contains (e.getPosition())) onClick(); }

private:
    juce::String ch, text { ui::u8 ("-" SLICER_INF) };
    bool red = false, hover = false;
};

//==============================================================================
/** Waveform overview with the active region (dual handle slider + draggable band). */
class RegionComponent : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RegionComponent (SlicerAudioProcessor& p) : proc (p) {}
    std::function<void (const juce::String&)> onStatus;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override  { hoverBand = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    enum class Drag { none, start, end, band };
    static constexpr float kThumbW = 13.0f;
    float valueToX (float v) const   { return v * ((float) getWidth() - kThumbW) + kThumbW * 0.5f; }
    float xToValue (float x) const   { return (x - kThumbW * 0.5f) / std::max (1.0f, (float) getWidth() - kThumbW); }
    void bounds (float& c0, float& c1) const;
    Drag hitTestDrag (juce::Point<float>) const;

    SlicerAudioProcessor& proc;
    Drag drag = Drag::none;
    float dragStartX = 0, origStart = 0, span = 1;
    bool hoverBand = false;
};

//==============================================================================
/** Two-thumb semitone range slider (-36..+36) for the vertical pitch mapping. */
class PitchRangeComponent : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PitchRangeComponent (SlicerAudioProcessor& p) : proc (p) {}
    std::function<void (const juce::String&)> onStatus;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    static constexpr float kThumbW = 12.0f;
    float valueToX (float v) const;
    int xToValue (float x) const;

    SlicerAudioProcessor& proc;
    int dragging = -1;   // 0 = bottom (pitchMin), 1 = top (pitchMax)
};
