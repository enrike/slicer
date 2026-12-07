/*
    Slicer - 8-layer sample slicer with a 2D control field
    Copyright (C) 2026 ixi audio (www.ixi-audio.net)
    SPDX-License-Identifier: GPL-3.0-or-later
*/
// Same as ixi-juce-guide templates/ui/Toast.h (identical in Lauki), on Slicer's UiKit.
// ixi template (from Lauki; palette and fonts from look/IxiUiKit.h) — toast: dark rounded box at the bottom right of its parent,
// shown 2400 ms then faded out in 180 ms (same timings as the web version). Never takes clicks.
// Usage: parent.addChildComponent (toast); toast.relayout = [&] { toast.placeIn (parent.getLocalBounds()); };
//        toast.show ("Session loaded: 8 pads."); toast.toFront (false);
#pragma once

#include "UiKit.h"

namespace ui
{

class Toast : public juce::Component, private juce::Timer
{
public:
    static constexpr double showMs = 2400, fadeMs = 180;

    Toast() { setInterceptsMouseClicks (false, false); }

    std::function<void()> relayout;   // call placeIn() from here (also from the parent's resized())
    juce::String text;
    juce::Font font = sans (12.0f, true);
    juce::Colour background = slate800, border = slate700;   // same as Lauki and the web version

    void show (const juce::String& msg)
    {
        text = msg;
        shownAt = juce::Time::getMillisecondCounterHiRes();
        alpha = 1;
        if (relayout) relayout();
        setVisible (true);
        repaint();
        startTimerHz (30);
    }

    // bottom-right of the area, as wide as the text (two lines when it doesn't fit)
    void placeIn (juce::Rectangle<int> area, int margin = 16)
    {
        const int maxW = std::max (120, area.getWidth() - 2 * margin);
        const int w = juce::jlimit (120, maxW, (int) juce::GlyphArrangement::getStringWidth (font, text) + 30);
        const int h = 18 + 16 * (w >= maxW ? 2 : 1);
        setBounds (area.getRight() - margin - w, area.getBottom() - margin - h, w, h);
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (background.withMultipliedAlpha (alpha)); g.fillRoundedRectangle (r, 6.0f);
        g.setColour (border.withMultipliedAlpha (alpha));     g.drawRoundedRectangle (r, 6.0f, 1.0f);
        g.setColour (juce::Colours::white.withMultipliedAlpha (alpha));
        g.setFont (font);
        g.drawFittedText (text, getLocalBounds().reduced (14, 4), juce::Justification::centredLeft, 3);
    }

private:
    void timerCallback() override
    {
        const double t = juce::Time::getMillisecondCounterHiRes() - shownAt;
        if (t < showMs) { if (getTimerInterval() != 100) startTimer (100); return; }
        if (getTimerInterval() != 33) startTimer (33);
        alpha = (float) juce::jlimit (0.0, 1.0, 1.0 - (t - showMs) / fadeMs);
        repaint();
        if (alpha <= 0) { stopTimer(); setVisible (false); }
    }

    double shownAt = 0;
    float alpha = 1;
};

} // namespace ui
