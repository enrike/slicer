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

// Visual vocabulary of the web version (CSS of slicer.html) translated to JUCE.
namespace ui
{
// ---- Unicode helpers (kept as UTF-8 escapes so every compiler is happy) -----
#define SLICER_DELTA    "\xce\x94"
#define SLICER_ARROW    "\xe2\x86\x92"
#define SLICER_INF      "\xe2\x88\x9e"
#define SLICER_MIDDOT   "\xc2\xb7"
#define SLICER_ELLIPSIS "\xe2\x80\xa6"
#define SLICER_ENDASH   "\xe2\x80\x93"
#define SLICER_EMDASH   "\xe2\x80\x94"
#define SLICER_TIMES    "\xc3\x97"
inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

// ---- palette -----------------------------------------------------------------
inline const juce::Colour panel      { 0xfff5f6f8 };
inline const juce::Colour fg         { 0xff1f242d };
inline const juce::Colour muted      { 0xff64748b };
inline const juce::Colour line       { 0xffcfd4dc };
inline const juce::Colour lineSoft   { 0xffeef0f3 };
inline const juce::Colour slate100   { 0xfff1f5f9 };
inline const juce::Colour slate200   { 0xffe2e8f0 };
inline const juce::Colour slate300   { 0xffcbd5e1 };
inline const juce::Colour slate400   { 0xff94a3b8 };
inline const juce::Colour slate50    { 0xfff8fafc };
inline const juce::Colour slate700   { 0xff334155 };
inline const juce::Colour slate800   { 0xff1e293b };
inline const juce::Colour slate900   { 0xff0f172a };
inline const juce::Colour blue       { 0xff2563eb };
inline const juce::Colour blue500    { 0xff3b82f6 };
inline const juce::Colour green      { 0xff059669 };
inline const juce::Colour amber      { 0xffd97706 };
inline const juce::Colour rose       { 0xffbe123c };
inline const juce::Colour playheadRed{ 0xffe63929 };
inline const juce::Colour ink        { 0xff1b1d26 };

// ---- fonts (CSS px -> JUCE font height) -------------------------------------
inline float cssToHeight (float cssPx) { return cssPx * 1.18f; }
inline juce::Font sans (float cssPx, bool bold = false)
{
    return juce::Font (juce::FontOptions (cssToHeight (cssPx), bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font mono (float cssPx, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), cssToHeight (cssPx),
                                          bold ? juce::Font::bold : juce::Font::plain));
}
inline float textWidth (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

/** Draws an image rendered at physical resolution over the whole component.
    At 1:1 it is a plain integer copy (the fastest path of the software renderer). */
inline void blit (juce::Graphics& g, const juce::Image& img, const juce::Component& c)
{
    if (img.getWidth() == c.getWidth() && img.getHeight() == c.getHeight())
        g.drawImageAt (img, 0, 0);
    else
        g.drawImageTransformed (img, juce::AffineTransform::scale ((float) c.getWidth() / (float) img.getWidth(),
                                                                   (float) c.getHeight() / (float) img.getHeight()));
}

//==============================================================================
/** A flat, bordered button like .btn / .btn-dark / .btn-play / ... */
class StyledButton : public juce::Button
{
public:
    struct Style
    {
        juce::Colour bg, bgHover, border, textColour;
        bool operator== (const Style& o) const { return bg == o.bg && bgHover == o.bgHover && border == o.border && textColour == o.textColour; }
        bool operator!= (const Style& o) const { return ! (*this == o); }
    };

    static Style normal()  { return { juce::Colours::white, slate100, line, slate700 }; }
    static Style dark()    { return { slate800, slate700, slate800, juce::Colours::white }; }
    static Style danger()  { return { juce::Colour (0xfffff1f2), juce::Colour (0xffffe4e6), juce::Colour (0xfffecdd3), rose }; }
    static Style armed()   { return { juce::Colour (0xffe11d48), juce::Colour (0xffe11d48), rose, juce::Colours::white }; }
    static Style play()    { return { blue, blue500, blue, juce::Colours::white }; }
    static Style stop()    { return { green, juce::Colour (0xff10b981), green, juce::Colours::white }; }
    static Style rec()     { return { juce::Colour (0xffdc2626), juce::Colour (0xffef4444), juce::Colour (0xffb91c1c), juce::Colours::white }; }
    static Style active()  { return { juce::Colour (0xfffef3c7), juce::Colour (0xfffde68a), juce::Colour (0xfffbbf24), juce::Colour (0xff78350f) }; }
    static Style axis()    { return { slate50, slate100, line, muted }; }
    static Style locked()  { return { rose, juce::Colour (0xffe11d48), juce::Colour (0xff9f1239), juce::Colours::white }; }

    StyledButton (const juce::String& buttonText = {}, Style s = normal(), float cssFont = 12.0f, bool monoFont = false)
        : juce::Button (buttonText), style (s), fontPx (cssFont), useMono (monoFont)
    {
        setWantsKeyboardFocus (false);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    // Only repaint on a real change: editors refresh their buttons from timers several times a second.
    void setStyle (Style s)              { if (s != style) { style = s; repaint(); } }
    void setFontPx (float px)            { if (! juce::exactlyEqual (px, fontPx)) { fontPx = px; repaint(); } }
    void setIcon (std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> f) { icon = std::move (f); repaint(); }   // always repaints: set it on changes only
    void setRadius (float r)             { if (! juce::exactlyEqual (r, radius)) { radius = r; repaint(); } }
    bool showDot = false;                // blinking record dot
    bool dotVisible = true;

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float alpha = isEnabled() ? 1.0f : 0.4f;
        g.setColour ((over || down ? style.bgHover : style.bg).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, radius);
        g.setColour (style.border.withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r, radius, 1.0f);

        g.setFont (useMono ? mono (fontPx) : sans (fontPx));
        const auto label = getButtonText();
        float contentW = textWidth (g.getCurrentFont(), label);
        const float iconW = (icon || showDot) ? (showDot ? 7.0f : fontPx + 2.0f) : 0.0f;
        const float gap = (iconW > 0 && label.isNotEmpty()) ? 6.0f : 0.0f;
        contentW += iconW + gap;
        float x = r.getCentreX() - contentW * 0.5f;
        const auto textCol = style.textColour.withMultipliedAlpha (alpha);

        if (showDot)
        {
            if (dotVisible)
            {
                g.setColour (textCol);
                g.fillEllipse (x, r.getCentreY() - 3.5f, 7.0f, 7.0f);
            }
            x += iconW + gap;
        }
        else if (icon)
        {
            icon (g, { x, r.getCentreY() - iconW * 0.5f, iconW, iconW }, textCol);
            x += iconW + gap;
        }
        g.setColour (textCol);
        g.drawText (label, juce::Rectangle<float> (x, r.getY(), r.getRight() - x, r.getHeight()), juce::Justification::centredLeft, false);
    }

private:
    Style style;
    float fontPx;
    bool useMono;
    float radius = 4.0f;
    std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> icon;
};

//==============================================================================
/** Top-bar icons for StyledButton::setIcon (the same in every app): Play, Stop and Hide / Show Panel.
    The Panel button keeps its text ("Hide Panel" / "Show Panel") next to the icon. */
inline void playIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    juce::Path p;
    p.addTriangle (r.getX() + 2, r.getY() + 1, r.getX() + 2, r.getBottom() - 1, r.getRight() - 1, r.getCentreY());
    g.setColour (c); g.fillPath (p);
}

inline void stopIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c); g.fillRect (r.reduced (2.0f));
}

inline void panelIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    const float s = r.getWidth() / 24.0f;
    g.setColour (c);
    g.drawRoundedRectangle (r.getX() + 3 * s, r.getY() + 4 * s, 18 * s, 16 * s, 2 * s, 2 * s);
    g.drawLine (r.getX() + 15 * s, r.getY() + 4 * s, r.getX() + 15 * s, r.getY() + 20 * s, 2 * s);
}

//==============================================================================
/** The ixi logo in the top bar, 20 px high: it is the link to the site (no separate text link).
    Pointing-hand cursor, tooltip "www.ixi-audio.net", a click opens https://www.ixi-audio.net. */
class LogoLink : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int kHeight = 20;

    explicit LogoLink (juce::Image logo) : image (std::move (logo))
    {
        setTooltip ("www.ixi-audio.net");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTitle ("ixi audio website");
    }

    /** Width for kHeight, keeping the image's proportions. */
    int idealWidth() const
    {
        return image.isValid() ? juce::roundToInt ((float) kHeight * (float) image.getWidth() / (float) image.getHeight()) : 0;
    }

    void paint (juce::Graphics& g) override
    {
        if (image.isValid())
            g.drawImage (image, getLocalBounds().toFloat(), juce::RectanglePlacement::centred);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition()))
            juce::URL ("https://www.ixi-audio.net").launchInDefaultBrowser();
    }

private:
    juce::Image image;
};

//==============================================================================
/** A button for actions that lose something: the first click turns it into "Sure?"
    for 3 seconds, a second click in that time runs onConfirm. */
class ConfirmButton : public StyledButton, private juce::Timer
{
public:
    ConfirmButton (const juce::String& buttonText, Style s, float cssFont)
        : StyledButton (buttonText, s, cssFont), idleText (buttonText), idleStyle (s)
    {
        StyledButton::onClick = [this]
        {
            if (! armed) { armed = true; setButtonText ("Sure?"); setStyle (StyledButton::armed()); startTimer (3000); return; }
            disarm();
            if (onConfirm) onConfirm();
        };
    }

    std::function<void()> onConfirm;

    void disarm()
    {
        stopTimer();
        armed = false;
        setButtonText (idleText);
        setStyle (idleStyle);
    }

private:
    void timerCallback() override { disarm(); }

    juce::String idleText;
    Style idleStyle;
    bool armed = false;
};

//==============================================================================
/** Small rounded pill (.badge, .badge-blue, ...). Optionally clickable. */
class Badge : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Tone { neutral, info, ok, warn, bad };

    void set (const juce::String& t, Tone tone, bool monoFont = true)
    {
        if (t == text && tone == currentTone && monoFont == useMono) return;
        text = t; currentTone = tone; useMono = monoFont;
        repaint();
    }
    const juce::String& getText() const { return text; }
    std::function<void()> onClick;

    int getIdealWidth() const { return (int) std::ceil (textWidth (font(), text)) + 14; }

    void paint (juce::Graphics& g) override
    {
        juce::Colour fgc = muted, bgc = slate100, bc = slate200;
        switch (currentTone)
        {
            case Tone::info:  fgc = juce::Colour (0xff1e40af); bgc = juce::Colour (0xffdbeafe); bc = juce::Colour (0xff93c5fd); break;
            case Tone::ok: fgc = juce::Colour (0xff065f46); bgc = juce::Colour (0xffd1fae5); bc = juce::Colour (0xff6ee7b7); break;
            case Tone::warn: fgc = juce::Colour (0xff92400e); bgc = juce::Colour (0xfffef3c7); bc = juce::Colour (0xfffcd34d); break;
            case Tone::bad:   fgc = juce::Colour (0xff9f1239); bgc = juce::Colour (0xffffe4e6); bc = juce::Colour (0xfffda4af); break;
            case Tone::neutral: break;
        }
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float rad = std::min (9.0f, r.getHeight() * 0.5f);
        g.setColour (bgc); g.fillRoundedRectangle (r, rad);
        g.setColour (bc);  g.drawRoundedRectangle (r, rad, 1.0f);
        g.setColour (fgc); g.setFont (font());
        g.drawText (text, getLocalBounds(), juce::Justification::centred, false);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (onClick && getLocalBounds().contains (e.getPosition())) onClick();
    }

private:
    juce::Font font() const { return useMono ? mono (9.0f) : sans (9.0f); }
    juce::String text;
    Tone currentTone = Tone::neutral;
    bool useMono = true;
};

//==============================================================================
/** Two-segment switch (.seg) – e.g. OFF/ON, WARP/BOUNCE. */
class SegmentedToggle : public juce::Component
{
public:
    SegmentedToggle (juce::String offText, juce::String onText, juce::Colour onColour)
        : labels { std::move (offText), std::move (onText) }, onCol (onColour)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setState (bool s)                     { if (s != state) { state = s; repaint(); } }
    bool getState() const                      { return state; }
    std::function<void (bool)> onChange;

    int getIdealWidth() const
    {
        const auto f = mono (10.0f);
        return (int) (textWidth (f, labels[0]) + textWidth (f, labels[1])) + 4 * 8 + 6;
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (slate100); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (slate200); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setFont (mono (10.0f));
        for (int i = 0; i < 2; ++i)
        {
            auto seg = segmentBounds (i).toFloat();
            const bool selected = (i == 1) == state;
            juce::Colour txt = muted;
            if (selected)
            {
                if (i == 1) { g.setColour (onCol); txt = juce::Colours::white; }
                else
                {
                    g.setColour (juce::Colours::black.withAlpha (0.12f));
                    g.fillRoundedRectangle (seg.translated (0, 1.0f), 2.0f);
                    g.setColour (juce::Colours::white); txt = slate800;
                }
                g.fillRoundedRectangle (seg, 2.0f);
            }
            g.setColour (txt);
            g.drawText (labels[i], seg, juce::Justification::centred, false);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const bool newState = segmentBounds (1).contains (e.getPosition());
        if (newState != state)
        {
            state = newState;
            repaint();
            if (onChange) onChange (state);
        }
    }

private:
    juce::Rectangle<int> segmentBounds (int i) const
    {
        auto r = getLocalBounds().reduced (2);
        const auto f = mono (10.0f);
        const float w0 = textWidth (f, labels[0]) + 16, w1 = textWidth (f, labels[1]) + 16;
        const int split = r.getX() + juce::roundToInt (r.getWidth() * w0 / (w0 + w1));
        return i == 0 ? r.withRight (split) : r.withLeft (split);
    }

    juce::String labels[2];
    juce::Colour onCol;
    bool state = false;
};

//==============================================================================
/** Text label drawn with a fixed font/colour (cheaper and simpler than juce::Label). */
class TextItem : public juce::Component, public juce::SettableTooltipClient
{
public:
    TextItem (juce::Font f = sans (11.0f), juce::Colour c = slate700, juce::Justification j = juce::Justification::centredLeft)
        : font (f), colour (c), just (j) { setInterceptsMouseClicks (false, false); }

    void setText (const juce::String& t)       { if (t != text) { text = t; repaint(); } }
    void setColour (juce::Colour c)            { if (c != colour) { colour = c; repaint(); } }
    void setFont (juce::Font f)                { font = f; repaint(); }
    const juce::String& getText() const        { return text; }
    int getIdealWidth() const                  { return (int) std::ceil (textWidth (font, text)) + 2; }

    void paint (juce::Graphics& g) override
    {
        g.setColour (colour); g.setFont (font);
        g.drawText (text, getLocalBounds(), just, true);
    }

private:
    juce::String text;
    juce::Font font;
    juce::Colour colour;
    juce::Justification just;
};

//==============================================================================
class SlicerLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SlicerLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, slate50);
        setColour (juce::ComboBox::outlineColourId, line);
        setColour (juce::ComboBox::textColourId, slate800);
        setColour (juce::ComboBox::arrowColourId, muted);
        setColour (juce::ComboBox::focusedOutlineColourId, blue500);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colours::white);
        setColour (juce::PopupMenu::textColourId, slate800);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xffdbeafe));
        setColour (juce::PopupMenu::highlightedTextColourId, slate900);
        setColour (juce::ToggleButton::textColourId, slate700);
        setColour (juce::ToggleButton::tickColourId, fg);
        setColour (juce::ToggleButton::tickDisabledColourId, line);
        setColour (juce::ScrollBar::thumbColourId, slate300);
        setColour (juce::TooltipWindow::backgroundColourId, slate800);
        setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
        setColour (juce::TooltipWindow::outlineColourId, slate800);
        setColour (juce::CaretComponent::caretColourId, fg);
        setColour (juce::ResizableWindow::backgroundColourId, panel);
        setColour (juce::DocumentWindow::backgroundColourId, panel);
        setColour (juce::AlertWindow::backgroundColourId, juce::Colours::white);
        setColour (juce::AlertWindow::textColourId, slate800);
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override              { return sans (12.0f); }
    juce::Font getPopupMenuFont() override                            { return sans (12.0f); }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (box.hasKeyboardFocus (false) ? blue500 : line);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        juce::Path p;
        const float cx = (float) w - 10.0f, cy = (float) h * 0.5f;
        p.addTriangle (cx - 3.5f, cy - 1.5f, cx + 3.5f, cy - 1.5f, cx, cy + 2.5f);
        g.setColour (muted);
        g.fillPath (p);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (4, 1, box.getWidth() - 20, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float, float,
                           const juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const float cy = (float) y + (float) h * 0.5f;
        auto track = juce::Rectangle<float> ((float) x, cy - 2.0f, (float) w, 4.0f);
        g.setColour (slate200);
        g.fillRoundedRectangle (track, 2.0f);
        g.setColour (fg);
        g.fillRoundedRectangle (track.withRight (sliderPos), 2.0f);
        const float r = 6.5f;
        g.setColour (s.isMouseOverOrDragging() ? slate700 : fg);
        g.fillEllipse (sliderPos - r, cy - r, r * 2, r * 2);
        g.setColour (juce::Colours::white);
        g.drawEllipse (sliderPos - r + 0.5f, cy - r + 0.5f, r * 2 - 1, r * 2 - 1, 1.0f);
    }

    int getSliderThumbRadius (juce::Slider&) override { return 7; }

    void drawTickBox (juce::Graphics& g, juce::Component&, float x, float y, float w, float h,
                      bool ticked, bool, bool, bool) override
    {
        auto r = juce::Rectangle<float> (x, y, w, h).reduced (1.0f);
        g.setColour (ticked ? fg : juce::Colours::white);
        g.fillRoundedRectangle (r, 2.5f);
        g.setColour (ticked ? fg : slate400);
        g.drawRoundedRectangle (r, 2.5f, 1.0f);
        if (ticked)
        {
            juce::Path tick;
            tick.startNewSubPath (r.getX() + r.getWidth() * 0.22f, r.getCentreY());
            tick.lineTo (r.getX() + r.getWidth() * 0.43f, r.getBottom() - r.getHeight() * 0.25f);
            tick.lineTo (r.getRight() - r.getWidth() * 0.2f, r.getY() + r.getHeight() * 0.25f);
            g.setColour (juce::Colours::white);
            g.strokePath (tick, juce::PathStrokeType (1.6f));
        }
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool down) override
    {
        const float box = 13.0f;
        drawTickBox (g, b, 0.0f, ((float) b.getHeight() - box) * 0.5f, box, box, b.getToggleState(), b.isEnabled(), over, down);
        g.setColour (slate700);
        g.setFont (sans (11.0f));
        g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft ((int) box + 6), juce::Justification::centredLeft, true);
    }
};
} // namespace ui
