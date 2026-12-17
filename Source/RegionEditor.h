/*
    ixi audio - the Region (Start / End) of a sample, as every ixi app shows it (from Lauki).
    SPDX-License-Identifier: GPL-3.0-or-later

    RegionEditor: the sample's waveform (120 violet -> pink -> orange bars on slate 100), the parts
    outside the region darkened, the band tinted blue, two 12 px dark handles with a white border.
      - drag a handle: move that edge; click outside the band: the nearest edge jumps there;
      - drag the band: move the whole region (its length stays);
      - double-click anywhere: back to 0 - 100 %.
    RegionSection: the whole part of the card. "Region (Start / End)" with a small "Full" button on
    the right, the RegionEditor (26 px) and a row "In 0.00s (0%)" | "Dur: 0.00s" (blue) | "Out 0.00s (100%)".

    The app owns the values: push them with setValues() whenever they may have changed (cheap:
    it repaints only on a change) and apply onChange (start, end). onGestureStart / onGestureEnd
    wrap a drag, a double-click and Full (for host parameters' begin / endChangeGesture);
    onReset runs after a double-click or Full (for the toast). Needs IxiUiKit.h.
*/
#pragma once

#include <JuceHeader.h>
#include "UiKit.h"

namespace ui
{

class RegionEditor : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int kBars = 120;
    static constexpr float kMinGap = 0.01f;    // smallest region, as a fraction of the sample

    RegionEditor()
    {
        setTooltip ("Drag the handles to set Start/End, drag the band to move the region. Double-click: reset 0-100%");
    }

    /** The waveform: any number of 0..1 peaks (taken by maximum into kBars bars). key: anything that
        changes when the sample does (its id), so the bars are drawn again. Empty peaks: no sample. */
    void setPeaks (int key, const std::vector<float>& peaks)
    {
        if (key == peaksKey && cacheValid) return;
        peaksKey = key;
        bars.assign (kBars, 0.0f);
        hasPeaks = ! peaks.empty();
        for (size_t i = 0; hasPeaks && i < (size_t) kBars; ++i)
        {
            const size_t a = i * peaks.size() / kBars, e = std::max (a + 1, (i + 1) * peaks.size() / kBars);
            for (size_t j = a; j < e && j < peaks.size(); ++j) bars[i] = std::max (bars[i], peaks[j]);
        }
        cacheValid = false;
        repaint();
    }

    void setRegion (float start, float end)
    {
        if (mode != None) return;                       // the drag owns the values
        if (! juce::approximatelyEqual (start, ts) || ! juce::approximatelyEqual (end, te)) { ts = start; te = end; repaint(); }
    }
    float start() const { return ts; }
    float end() const   { return te; }

    std::function<void (float, float)> onChange;
    std::function<void()> onGestureStart, onGestureEnd, onReset;

    /** Back to 0 - 100 % (double-click, or the section's Full button). */
    void reset()
    {
        if (onGestureStart) onGestureStart();
        ts = 0; te = 1; repaint();
        if (onChange) onChange (0, 1);
        if (onGestureEnd) onGestureEnd();
        if (onReset) onReset();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const int w = getWidth(), h = getHeight();
        const float sc = (float) Component::getApproximateScaleFactorForComponent (this);
        if (! cacheValid || cache.getWidth() != std::max (1, roundToInt ((float) w * sc))
                         || cache.getHeight() != std::max (1, roundToInt ((float) h * sc)))
        {
            cacheValid = true;
            cache = Image (Image::ARGB, std::max (1, roundToInt ((float) w * sc)), std::max (1, roundToInt ((float) h * sc)), true);
            Graphics cg (cache);
            cg.addTransform (AffineTransform::scale (sc));
            cg.fillAll (slate100);
            if (! hasPeaks)
            {
                cg.setColour (slate300);
                cg.drawHorizontalLine (h / 2, 0.0f, (float) w);
            }
            else
            {
                ColourGradient grad (Colour (0xff7c3aed), 0, 0, Colour (0xfff97316), (float) w, 0, false);
                grad.addColour (0.5, Colour (0xffec4899));
                cg.setGradientFill (grad);
                const float bw = (float) w / kBars, cy = (float) h * 0.5f;
                for (int i = 0; i < kBars; ++i)
                {
                    const float amp = std::max (0.06f, bars[(size_t) i]) * ((float) h * 0.82f);
                    cg.fillRect ((float) i * bw, cy - amp / 2, std::max (1.0f, bw - 0.5f), amp);
                }
            }
        }
        g.drawImage (cache, getLocalBounds().toFloat());
        const float xs = ts * (float) w, xe = te * (float) w;
        g.setColour (slate900.withAlpha (0.35f));
        g.fillRect (0.0f, 0.0f, xs, (float) h);
        g.fillRect (xe, 0.0f, (float) w - xe, (float) h);
        g.setColour (blue500.withAlpha (mode == Band ? 0.16f : 0.1f));
        g.fillRect (xs, 0.0f, xe - xs, (float) h);
        for (float x : { xs, xe })
        {
            auto r = Rectangle<float> (12.0f, (float) h).withCentre ({ jlimit (6.0f, (float) w - 6.0f, x), (float) h * 0.5f });
            g.setColour (slate900); g.fillRect (r);
            g.setColour (Colours::white); g.drawRect (r, 1.0f);
        }
        g.setColour (slate300);
        g.drawRect (getLocalBounds(), 1);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (modeAt (e.position.x) == Band ? juce::MouseCursor::DraggingHandCursor
                                                       : juce::MouseCursor::LeftRightResizeCursor);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.getNumberOfClicks() > 1) return;          // the double-click resets
        mode = modeAt (e.position.x);
        startTs = ts; startTe = te;
        if (onGestureStart) onGestureStart();
        if (mode != Band) mouseDrag (e); else repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float w = (float) std::max (1, getWidth());
        float s = ts, en = te;
        if (mode == Start) s = juce::jlimit (0.0f, en - kMinGap, e.position.x / w);
        else if (mode == End) en = juce::jlimit (s + kMinGap, 1.0f, e.position.x / w);
        else if (mode == Band)
        {
            const float span = startTe - startTs, d = (float) e.getDistanceFromDragStartX() / w;
            s = startTs + d; en = startTe + d;
            if (s < 0) { s = 0; en = span; }
            if (en > 1) { en = 1; s = 1 - span; }
        }
        else return;
        if (! juce::approximatelyEqual (s, ts) || ! juce::approximatelyEqual (en, te))
        {
            ts = s; te = en; repaint();
            if (onChange) onChange (ts, te);
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (mode == None) return;
        mode = None;
        repaint();
        if (onGestureEnd) onGestureEnd();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override { reset(); }

private:
    enum Mode { None, Start, End, Band } mode = None;

    Mode modeAt (float x) const
    {
        const float w = (float) getWidth(), xs = ts * w, xe = te * w;
        if (std::abs (x - xs) <= 7 && x <= xe - 2) return Start;
        if (std::abs (x - xe) <= 7) return End;
        if (std::abs (x - xs) <= 7) return Start;
        if (x > xs && x < xe) return Band;
        return x < xs ? Start : End;
    }

    std::vector<float> bars;
    bool hasPeaks = false, cacheValid = false;
    int peaksKey = -1;
    float ts = 0, te = 1, startTs = 0, startTe = 1;
    juce::Image cache;
};

class RegionSection : public juce::Component
{
public:
    static constexpr int kHeight = 18 + 3 + 26 + 3 + 12;   // title row, editor, In / Dur / Out

    RegionEditor editor;

    RegionSection()
    {
        title.setText ("Region (Start / End)");
        title.setTooltip ("Double-click the region to reset to 0-100%");
        fullBtn.setTooltip ("Reset to full region (0% - 100%). Also: double-click the region");
        fullBtn.onClick = [this] { editor.reset(); };
        durLbl.setColour (juce::Colour (0xff1d4ed8));
        for (juce::Component* c : { (juce::Component*) &title, (juce::Component*) &fullBtn, (juce::Component*) &editor,
                                    (juce::Component*) &inLbl, (juce::Component*) &durLbl, (juce::Component*) &outLbl })
            addAndMakeVisible (c);
        setValues (0, 1, 0);
    }

    /** Region as fractions of the sample and the sample's length in seconds (0: no sample). */
    void setValues (float start, float end, double seconds)
    {
        editor.setRegion (start, end);
        const float s = editor.start(), e = editor.end();
        inLbl.setText ("In " + juce::String (s * seconds, 2) + "s (" + juce::String (juce::roundToInt (s * 100)) + "%)");
        durLbl.setText ("Dur: " + juce::String ((e - s) * seconds, 2) + "s");
        outLbl.setText ("Out " + juce::String (e * seconds, 2) + "s (" + juce::String (juce::roundToInt (e * 100)) + "%)");
    }

    void resized() override
    {
        const int w = getWidth();
        title.setBounds (0, 0, w - 50, 18);
        fullBtn.setBounds (w - 40, 0, 40, 18);
        editor.setBounds (0, 21, w, 26);
        inLbl.setBounds (0, 50, w / 3 + 10, 12);
        durLbl.setBounds (w / 3, 50, w / 3, 12);
        outLbl.setBounds (w - w / 3 - 10, 50, w / 3 + 10, 12);
    }

private:
    TextItem title { sans (11.0f), slate700 },
             inLbl { mono (9.0f), slate700 },
             durLbl { mono (9.0f), slate700, juce::Justification::centred },
             outLbl { mono (9.0f), slate700, juce::Justification::centredRight };
    StyledButton fullBtn { "Full", StyledButton::normal(), 10.0f };
};

} // namespace ui
