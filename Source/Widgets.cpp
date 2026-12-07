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

#include "Widgets.h"

using namespace ui;

//==============================================================================
// VuMeter
namespace vu
{
constexpr float W = 124, H = 26, LEFT = 14, RIGHT = 118, L_Y = 3, R_Y = 13, BAR_H = 6;
constexpr float FALL_DB_PER_SEC = 22.0f;
constexpr double HOLD_MS = 1500.0;
}

float VuMeter::xFor (float db, float left, float right) const
{
    const float c = juce::jlimit (kMin, kMax, db);
    return left + ((c - kMin) / (kMax - kMin)) * (right - left);
}

void VuMeter::update (double now, double dt, float dbL, float dbR)
{
    const float levels[2] = { dbL, dbR };
    for (int i = 0; i < 2; ++i)
    {
        auto& c = chans[i];
        const float v = levels[i];
        if (v > c.disp) c.disp = v;
        else            c.disp = std::max (kFloor, c.disp - vu::FALL_DB_PER_SEC * (float) dt);

        if (v >= c.hold)            { c.hold = v; c.holdUntil = now + vu::HOLD_MS; }
        else if (now > c.holdUntil) { c.hold = std::max (c.disp, c.hold - vu::FALL_DB_PER_SEC * (float) dt); }

        if (v > c.max) c.max = v;
    }
    // only repaint when something visible moved (silence costs nothing)
    int sig[4];
    for (int i = 0; i < 2; ++i)
    {
        sig[i * 2]     = chans[i].disp > kMin ? juce::roundToInt (xFor (chans[i].disp, 0, 400)) : -1;
        sig[i * 2 + 1] = chans[i].hold > kMin ? juce::roundToInt (xFor (chans[i].hold, 0, 400)) : -1;
    }
    if (! std::equal (std::begin (sig), std::end (sig), std::begin (lastSig)))
    {
        std::copy (std::begin (sig), std::end (sig), std::begin (lastSig));
        repaint();
    }
}

void VuMeter::resetPeaks()
{
    for (auto& c : chans) { c.max = -std::numeric_limits<float>::infinity(); c.hold = kFloor; }
}

// Static parts (labels, scale, dark bars / fully lit gradient bars) are rendered once into two
// images; each repaint just copies them and clips the lit image to the current level.
void VuMeter::renderStatic (juce::Image& img, bool lit) const
{
    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale ((float) img.getWidth() / vu::W, (float) img.getHeight() / vu::H));
    g.setFont (mono (7.0f));
    g.setColour (muted);
    g.drawText ("L", juce::Rectangle<float> (2, vu::L_Y - 2, 10, vu::BAR_H + 4), juce::Justification::centredLeft);
    g.drawText ("R", juce::Rectangle<float> (2, vu::R_Y - 2, 10, vu::BAR_H + 4), juce::Justification::centredLeft);

    juce::ColourGradient grad (juce::Colour (0xff15803d), vu::LEFT, 0, juce::Colour (0xffb91c1c), vu::RIGHT, 0, false);
    const std::pair<float, juce::uint32> stops[] = { { -18.f, 0xff22c55e }, { -9.f, 0xffa3e635 }, { -6.f, 0xfffacc15 },
                                                     { -3.f, 0xfffb923c }, { 0.f, 0xffef4444 } };
    for (auto& [db, c] : stops)
        grad.addColour ((db - kMin) / (kMax - kMin), juce::Colour (c));

    for (float y : { vu::L_Y, vu::R_Y })
    {
        if (lit) g.setGradientFill (grad);
        else     g.setColour (juce::Colour (0xff171b22));
        g.fillRect (vu::LEFT, y, vu::RIGHT - vu::LEFT, vu::BAR_H);
    }
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.fillRect (std::round (xFor (0, vu::LEFT, vu::RIGHT)), vu::L_Y, 1.0f, vu::R_Y + vu::BAR_H - vu::L_Y);

    g.setColour (muted);
    for (int db : { -48, -24, -12, 0, 6 })
    {
        const float x = juce::jlimit (vu::LEFT + 5, vu::RIGHT - 5, xFor ((float) db, vu::LEFT, vu::RIGHT));
        g.drawText (db > 0 ? "+" + juce::String (db) : juce::String (db),
                    juce::Rectangle<float> (x - 12, vu::H - 7, 24, 7), juce::Justification::centred);
    }
}

void VuMeter::paint (juce::Graphics& g)
{
    const float s = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int iw = std::max (1, juce::roundToInt ((float) getWidth() * s)), ih = std::max (1, juce::roundToInt ((float) getHeight() * s));
    if (! unlitImage.isValid() || unlitImage.getWidth() != iw || unlitImage.getHeight() != ih)
    {
        unlitImage = juce::Image (juce::Image::ARGB, iw, ih, true);
        litImage   = juce::Image (juce::Image::ARGB, iw, ih, true);
        renderStatic (unlitImage, false);
        renderStatic (litImage, true);
    }
    ui::blit (g, unlitImage, *this);

    const float sx = (float) getWidth() / vu::W, sy = (float) getHeight() / vu::H;
    const float ys[2] = { vu::L_Y, vu::R_Y };
    for (int i = 0; i < 2; ++i)
    {
        const auto& c = chans[i];
        if (c.disp > kMin)
        {
            const juce::Graphics::ScopedSaveState ss (g);
            const float w = std::max (0.0f, xFor (c.disp, vu::LEFT, vu::RIGHT) - vu::LEFT);
            g.reduceClipRegion (juce::Rectangle<float> (vu::LEFT * sx, ys[i] * sy, w * sx, vu::BAR_H * sy).getSmallestIntegerContainer());
            ui::blit (g, litImage, *this);
        }
        if (c.hold > kMin)
        {
            g.setColour (c.hold > 0 ? juce::Colour (0xfffecaca) : juce::Colour (0xfff8fafc));
            g.fillRect (juce::Rectangle<float> ((xFor (c.hold, vu::LEFT, vu::RIGHT) - 1.0f) * sx, ys[i] * sy, 2.0f * sx, vu::BAR_H * sy));
        }
    }
}

//==============================================================================
// PeakReadout
void PeakReadout::setValue (float maxDb)
{
    const auto t = maxDb <= VuMeter::kFloor ? u8 ("-" SLICER_INF) : juce::String (maxDb, 1);
    const bool r = maxDb > 0.0f;
    if (t != text || r != red) { text = t; red = r; repaint(); }
}

void PeakReadout::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (hover ? slate100 : slate50);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (slate200);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    g.setFont (mono (10.0f));
    g.setColour (slate400);
    g.drawText (ch, r.withTrimmedLeft (6), juce::Justification::centredLeft);
    g.setFont (mono (10.0f, true));
    g.setColour (red ? juce::Colour (0xffdc2626) : slate700);
    g.drawText (text, r.withTrimmedLeft (17).withTrimmedRight (4), juce::Justification::centredLeft);
}

//==============================================================================
// RegionComponent
void RegionComponent::bounds (float& c0, float& c1) const
{
    slicer::ModelParams mp;
    mp.clipStart = proc.getParam ("clipStart");
    mp.clipEnd   = proc.getParam ("clipEnd");
    double a, b; slicer::clipBounds (mp, a, b);
    c0 = (float) a; c1 = (float) b;
}

void RegionComponent::paint (juce::Graphics& g)
{
    const auto W = (float) getWidth(), H = (float) getHeight();
    g.fillAll (slate100);

    // waveform overview (110 bars, violet -> pink -> orange)
    auto smp = proc.getActiveSample();
    if (smp == nullptr || smp->peaks.empty())
    {
        g.setColour (slate300);
        g.drawHorizontalLine ((int) (H * 0.5f), 0.0f, W);
    }
    else
    {
        juce::ColourGradient grad (juce::Colour (0xff7c3aed), 0, 0, juce::Colour (0xfff97316), W, 0, false);
        grad.addColour (0.5, juce::Colour (0xffec4899));
        g.setGradientFill (grad);
        constexpr int bars = 110;
        const float barW = W / bars, cy = H * 0.5f;
        const auto& pk = smp->peaks;
        for (int i = 0; i < bars; ++i)
        {
            const size_t idx = std::min (pk.size() - 1, (size_t) ((float) i / bars * (float) pk.size()));
            const float amp = std::max (0.06f, pk[idx]) * (H * 0.82f);
            g.fillRect (i * barW, cy - amp * 0.5f, std::max (1.0f, barW - 0.6f), amp);
        }
    }

    float c0, c1; bounds (c0, c1);
    const float xs = c0 * W, xe = c1 * W;
    g.setColour (slate900.withAlpha (0.35f));
    g.fillRect (0.0f, 0.0f, xs, H);
    g.fillRect (xe, 0.0f, W - xe, H);

    g.setColour (juce::Colour (drag == Drag::band ? 0x3d2563ebu : hoverBand ? 0x332563ebu : 0x1f3b82f6u));
    g.fillRect (xs, 0.0f, xe - xs, H);
    g.setColour (blue.withAlpha (0.45f));
    g.fillRect (xs, 0.0f, xe - xs, 1.0f);
    g.fillRect (xs, H - 1.0f, xe - xs, 1.0f);

    for (float v : { c0, c1 })
    {
        const float x = valueToX (v);
        auto thumb = juce::Rectangle<float> (x - kThumbW * 0.5f, 0.0f, kThumbW, H);
        g.setColour (slate900);
        g.fillRect (thumb);
        g.setColour (juce::Colours::white);
        g.drawRect (thumb, 1.0f);
    }

    g.setColour (slate300);
    g.drawRect (getLocalBounds(), 1);
}

RegionComponent::Drag RegionComponent::hitTestDrag (juce::Point<float> p) const
{
    float c0, c1; bounds (c0, c1);
    const float xs = valueToX (c0), xe = valueToX (c1);
    const bool onStart = std::abs (p.x - xs) <= kThumbW * 0.5f;
    const bool onEnd   = std::abs (p.x - xe) <= kThumbW * 0.5f;
    if (onStart && onEnd)
    {
        if (std::abs (xe - xs) < 1.0f) return c0 > 0.5f ? Drag::start : Drag::end;
        return p.x < (xs + xe) * 0.5f ? Drag::start : Drag::end;
    }
    if (onStart) return Drag::start;
    if (onEnd)   return Drag::end;
    const float W = (float) getWidth();
    if (p.x >= c0 * W && p.x <= c1 * W) return Drag::band;
    return Drag::none;
}

void RegionComponent::mouseMove (const juce::MouseEvent& e)
{
    const auto d = hitTestDrag (e.position);
    const bool band = d == Drag::band;
    setMouseCursor (d == Drag::start || d == Drag::end ? juce::MouseCursor::LeftRightResizeCursor
                    : band ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    if (band != hoverBand) { hoverBand = band; repaint(); }
}

void RegionComponent::mouseDown (const juce::MouseEvent& e)
{
    drag = hitTestDrag (e.position);
    if (drag == Drag::none) return;
    float c0, c1; bounds (c0, c1);
    dragStartX = e.position.x; origStart = c0; span = c1 - c0;
    proc.beginGesture ("clipStart");
    proc.beginGesture ("clipEnd");
    mouseDrag (e);
}

void RegionComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none) return;
    float c0, c1; bounds (c0, c1);
    auto q = [] (float v) { return std::round (v * 1000.0f) / 1000.0f; };

    if (drag == Drag::start)
        proc.setParamInGesture ("clipStart", juce::jlimit (0.0f, c1 - (float) slicer::kMinClipSpan, q (xToValue (e.position.x))));
    else if (drag == Drag::end)
        proc.setParamInGesture ("clipEnd", juce::jlimit (c0 + (float) slicer::kMinClipSpan, 1.0f, q (xToValue (e.position.x))));
    else
    {
        const float dx = (e.position.x - dragStartX) / std::max (1.0f, (float) getWidth());
        const float ns = juce::jlimit (0.0f, std::max (0.0f, 1.0f - span), origStart + dx);
        proc.setParamInGesture ("clipStart", ns);
        proc.setParamInGesture ("clipEnd", ns + span);
    }
    repaint();
}

void RegionComponent::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::none) return;
    proc.endGesture ("clipStart");
    proc.endGesture ("clipEnd");
    proc.relocateVoicesIntoLoop();    // playheads left outside the new region jump into it
    drag = Drag::none;
    repaint();
}

void RegionComponent::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (hitTestDrag (e.position) != Drag::band) return;
    proc.setParam ("clipStart", 0.0f);
    proc.setParam ("clipEnd", 1.0f);
    if (onStatus) onStatus (u8 ("Region reset to the whole sample (0% " SLICER_ENDASH " 100%)."));
    repaint();
}

//==============================================================================
// PitchRangeComponent
float PitchRangeComponent::valueToX (float v) const
{
    const float p = (v + 36.0f) / 72.0f;
    return p * ((float) getWidth() - kThumbW) + kThumbW * 0.5f;
}

int PitchRangeComponent::xToValue (float x) const
{
    const float p = (x - kThumbW * 0.5f) / std::max (1.0f, (float) getWidth() - kThumbW);
    return juce::jlimit (-36, 36, juce::roundToInt (p * 72.0f - 36.0f));
}

void PitchRangeComponent::paint (juce::Graphics& g)
{
    const float top = ((float) getHeight() - 18.0f) * 0.5f;
    const float b = std::round (proc.getParam ("pitchMin")), t = std::round (proc.getParam ("pitchMax"));
    const float lo = std::min (b, t), hi = std::max (b, t);

    g.setColour (slate200);
    g.fillRoundedRectangle (0.0f, top + 7.0f, (float) getWidth(), 4.0f, 2.0f);
    g.setColour (blue500);
    g.fillRoundedRectangle (valueToX (lo), top + 7.0f, valueToX (hi) - valueToX (lo), 4.0f, 2.0f);
    g.setColour (slate400);
    g.fillRect (valueToX (0.0f), top + 2.0f, 1.0f, 14.0f);

    // draw the thumb that is "on top" last (same rule as the web version's z-index)
    const int order[2] = { b >= 0 ? 1 : 0, b >= 0 ? 0 : 1 };
    for (int k : order)
    {
        const float x = valueToX (k == 0 ? b : t);
        auto r = juce::Rectangle<float> (x - kThumbW * 0.5f, top + 0.5f, kThumbW, 17.0f);
        g.setColour (dragging == k ? slate700 : fg);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colours::white);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }
}

void PitchRangeComponent::mouseDown (const juce::MouseEvent& e)
{
    const float b = std::round (proc.getParam ("pitchMin")), t = std::round (proc.getParam ("pitchMax"));
    const float db = std::abs (e.position.x - valueToX (b)), dt = std::abs (e.position.x - valueToX (t));
    if (std::min (db, dt) > kThumbW) { dragging = -1; return; }
    if (std::abs (db - dt) < 0.5f) dragging = b >= 0 ? 0 : 1;
    else                           dragging = db < dt ? 0 : 1;
    proc.beginGesture (dragging == 0 ? "pitchMin" : "pitchMax");
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    repaint();
}

void PitchRangeComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const auto id = dragging == 0 ? "pitchMin" : "pitchMax";
    const int v = xToValue (e.position.x);
    if (v != (int) std::round (proc.getParam (id)))
    {
        proc.setParamInGesture (id, (float) v);
        proc.applySnapToMovablePoints();
        repaint();
    }
}

void PitchRangeComponent::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0) proc.endGesture (dragging == 0 ? "pitchMin" : "pitchMax");
    dragging = -1;
    setMouseCursor (juce::MouseCursor::NormalCursor);
    repaint();
}

void PitchRangeComponent::mouseDoubleClick (const juce::MouseEvent&)
{
    proc.setParam ("pitchMin", -12.0f);
    proc.setParam ("pitchMax", 12.0f);
    proc.applySnapToMovablePoints();
    if (onStatus) onStatus (u8 ("Pitch range reset: -12 " SLICER_ARROW " +12 st."));
    repaint();
}
