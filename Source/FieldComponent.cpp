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

#include "FieldComponent.h"
#include "Readouts.h"

using namespace slicer;
using slicer::kMaxLayers;

namespace
{
const juce::Colour kInk { 0xff1b1d26 };
const juce::Colour kGuide { 27, 29, 38 };   // rgba(27,29,38,a)

// Axis-aligned dashes as integer rectangles: no path rasterisation at all.
void dashedV (juce::Graphics& g, float x, float y0, float y1, int on, int off)
{
    const int xi = (int) std::floor (x), end = (int) std::ceil (y1);
    for (int y = (int) std::floor (y0); y < end; y += on + off)
        g.fillRect (xi, y, 1, std::min (on, end - y));
}

void dashedH (juce::Graphics& g, float y, float x0, float x1, int on, int off)
{
    const int yi = (int) std::floor (y), end = (int) std::ceil (x1);
    for (int x = (int) std::floor (x0); x < end; x += on + off)
        g.fillRect (x, yi, std::min (on, end - x), 1);
}

// Dotted diagonal line, collected into a rectangle list so that every link of the
// same colour is filled in a single call.
void addDots (juce::RectangleList<float>& list, juce::Point<float> a, juce::Point<float> b, float on, float off)
{
    const float len = a.getDistanceFrom (b);
    if (len < 1.0f) return;
    const auto dir = (b - a) / len;
    for (float t = on * 0.5f; t < len; t += on + off)
    {
        const auto p = a + dir * t;
        list.addWithoutMerging ({ p.x - 0.5f, p.y - 0.5f, 1.0f, 1.0f });   // 1 px dots
    }
}
} // namespace

FieldComponent::FieldComponent (SlicerAudioProcessor& p) : proc (p)
{
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
    setOpaque (true);
}

void FieldComponent::resized()
{
    proc.canvasHeight.store ((float) std::max (1, getHeight()));
}

juce::Colour FieldComponent::layerColour (int i, float alpha) const
{
    const auto& cols = proc.ui.layerColours;
    const auto c = cols.empty() ? ui::blue : cols[(size_t) i % cols.size()];
    return c.withMultipliedAlpha (alpha);
}

void FieldComponent::pruneSelection (int layerCount)
{
    for (auto it = selected.begin(); it != selected.end();)
        it = (*it >= layerCount) ? selected.erase (it) : std::next (it);
}

void FieldComponent::cancelInteraction()
{
    marquee.reset();
    if (drag && drag->kind == 'n')   // close the host gesture that mouseDown opened
    {
        proc.endGesture (SlicerAudioProcessor::nodeXId (drag->index));
        proc.endGesture (SlicerAudioProcessor::nodeYId (drag->index));
    }
    drag.reset();
}

//==============================================================================
// Rendering strategy (CPU):
//  * Everything except the playheads is rendered into `cache` only when the visible
//    state changes (detected by comparing a numeric signature once per UI frame).
//  * While playing, only thin strips around the old/new playhead of each layer are
//    invalidated, so a frame usually costs a few small image blits.
void FieldComponent::tick()
{
    // Animation (box motion, playheads) is drawn at ui.animationFps; while the user drags
    // something the field keeps the full editor frame rate so it never feels laggy.
    const double now = juce::Time::getMillisecondCounterHiRes();
    const bool interacting = drag.has_value() || marquee.has_value();
    const int fps = juce::jlimit (5, 60, proc.ui.animationFps);
    if (! interacting && fps < 60 && now - lastFrameMs < 1000.0 / fps - 4.0)
        return;
    lastFrameMs = now;

    auto& bg = bgScratch;
    auto& fg = fgScratch;
    bg.clear(); fg.clear();                     // keeps the capacity: no allocation once warmed up
    buildSignatures (bg, fg);
    bool changed = false;
    if (bg != lastBgSignature) { lastBgSignature.swap (bg); backgroundDirty = true; changed = true; }
    if (fg != lastFgSignature) { lastFgSignature.swap (fg); changed = true; }
    if (changed)
    {
        cacheDirty = true;
        updatePlayheads (false);
        repaint();
        return;
    }
    updatePlayheads (true);
}

void FieldComponent::buildSignatures (std::vector<double>& bg, std::vector<double>& fg) const
{
    const auto mp = proc.getModelParams();
    const int n = proc.getLayerCount();
    // background: layer bands, waveforms, guides, pitch marks
    bg.push_back (getWidth()); bg.push_back (getHeight()); bg.push_back (n);
    for (int k = 0; k < 2; ++k) { bg.push_back (mp.nodes[k].x); bg.push_back (mp.nodes[k].y); }
    bg.push_back (mp.clipStart); bg.push_back (mp.clipEnd); bg.push_back (mp.pitchB); bg.push_back (mp.pitchT);
    for (int i = 0; i < n; ++i) bg.push_back (proc.isMuted (i) ? 1 : 0);
    for (auto& c : proc.ui.layerColours) bg.push_back ((double) c.getARGB());
    bg.push_back ((double) proc.ui.background.getARGB());
    bg.push_back (proc.ui.guides ? 1 : 0);
    bg.push_back ((double) mp.grid); bg.push_back (mp.scale);
    bg.push_back ((double) (juce::pointer_sized_uint) proc.getActiveSample().get());

    // foreground: links, boxes, nodes, HUD, marquee, overlay
    for (auto& nd : mp.nodes) { fg.push_back (nd.x); fg.push_back (nd.y); }
    fg.push_back (proc.getParam ("reverse"));
    for (int i = 0; i < n; ++i)
    {
        fg.push_back (proc.boxes[(size_t) i].x.load());
        fg.push_back (proc.boxes[(size_t) i].y.load());
        fg.push_back (selected.count (i) ? 1 : 0);
    }
    for (auto& l : proc.ui.locks) { fg.push_back (l[0]); fg.push_back (l[1]); }
    fg.push_back (proc.isPlaying() && proc.voicesActive.load() ? 1 : 0);
    fg.push_back (showDropOverlay ? 1 : 0);
    if (marquee) { fg.push_back (marquee->a.x); fg.push_back (marquee->a.y); fg.push_back (marquee->b.x); fg.push_back (marquee->b.y); }
}

void FieldComponent::updatePlayheads (bool invalidate)
{
    const auto smp = proc.getActiveSample();
    const bool playing = smp != nullptr && proc.isPlaying() && proc.voicesActive.load();
    const int n = proc.getLayerCount();
    const float W = (float) getWidth(), bh = (float) getHeight() / (float) std::max (1, n);
    const auto mp = proc.getModelParams();
    double c0, c1; clipBounds (mp, c0, c1);

    for (int i = 0; i < kMaxLayers; ++i)
    {
        float x = -1.0f;
        if (playing && i < n)
            x = (float) ((proc.playheadFile[(size_t) i].load() - c0) / (c1 - c0) * W);

        auto& ph = playheads[(size_t) i];
        if (invalidate && std::abs (x - ph.x) > 0.25f)
        {
            const int y0 = (int) std::floor ((float) i * bh), h = (int) std::ceil (bh) + 1;
            if (ph.x >= 0) repaint ((int) std::floor (ph.x) - 2, y0, 5, h);
            if (x >= 0)    repaint ((int) std::floor (x) - 2, y0, 5, h);
        }
        ph.x = x;
        ph.alpha = (i < n && proc.isMuted (i)) ? 0.25f : 1.0f;
    }
}

void FieldComponent::paint (juce::Graphics& g)
{
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int iw = std::max (1, juce::roundToInt ((float) getWidth() * scale));
    const int ih = std::max (1, juce::roundToInt ((float) getHeight() * scale));
    const auto toPhysical = juce::AffineTransform::scale ((float) iw / (float) std::max (1, getWidth()),
                                                          (float) ih / (float) std::max (1, getHeight()));
    const bool resizedCache = ! cache.isValid() || cache.getWidth() != iw || cache.getHeight() != ih;

    if (resizedCache)
    {
        cache = juce::Image (juce::Image::RGB, iw, ih, false);
        background = juce::Image (juce::Image::RGB, iw, ih, false);
        backgroundDirty = true;
    }
    if (backgroundDirty)
    {
        juce::Graphics bg (background);
        bg.addTransform (toPhysical);
        paintBackground (bg);
        backgroundDirty = false;
        cacheDirty = true;
    }
    if (cacheDirty)
    {
        juce::Graphics cg (cache);
        cg.drawImageAt (background, 0, 0);
        cg.addTransform (toPhysical);
        paintForeground (cg);
        cacheDirty = false;
    }

    // physical-pixel blit (identity transform overall -> fast integer copy of the dirty area)
    ui::blit (g, cache, *this);

    const float bh = (float) getHeight() / (float) std::max (1, proc.getLayerCount());
    for (int i = 0; i < kMaxLayers; ++i)
    {
        const auto& ph = playheads[(size_t) i];
        if (ph.x < 0) continue;
        g.setColour (ui::playheadRed.withMultipliedAlpha (ph.alpha));
        g.fillRect (juce::Rectangle<float> (ph.x - 0.5f, (float) i * bh, 1.5f, bh));
    }
}

void FieldComponent::paintBackground (juce::Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    const auto mp = proc.getModelParams();
    const int nLayers = proc.getLayerCount();
    const float bh = H / (float) std::max (1, nLayers);
    const bool guides = proc.ui.guides;
    const auto smp = proc.getActiveSample();

    g.fillAll (proc.ui.background);

    double c0, c1; clipBounds (mp, c0, c1);
    const double cSpan = c1 - c0;
    g.setFont (ui::sans (10.0f));

    for (int i = 0; i < nLayers; ++i)
    {
        const float y0 = (float) i * bh;
        const bool m = proc.isMuted (i);
        const float a = m ? 0.25f : 1.0f;
        const auto s = computeSlice (mp, i);
        const float xStart = (float) (s.uStart * W), xEnd = (float) ((s.uStart + s.uLen) * W);

        if (guides)
        {
            g.setColour (layerColour (i, 0.55f * a));
            dashedV (g, xStart, 0, H, 2, 3);
            dashedV (g, xEnd, 0, H, 2, 3);
        }

        g.setColour (layerColour (i, 0.92f * a));
        g.fillRect (xStart, y0, std::max (2.0f, (float) (s.uLen * W)), bh);

        if (smp != nullptr && ! smp->peaks.empty())
        {
            const auto& pk = smp->peaks;
            g.setColour (juce::Colour (130, 134, 148).withAlpha (0.28f * a));
            const int yc = juce::roundToInt (y0 + bh * 0.5f);
            for (int x = 0; x < (int) W; x += 2)
            {
                const double fileFrac = c0 + ((double) x / W) * cSpan;
                const size_t idx = std::min (pk.size() - 1, (size_t) std::max (0.0, fileFrac * (double) pk.size()));
                const int p = juce::roundToInt (pk[idx] * bh * 0.38f);
                g.fillRect (x, yc - p, 1, std::max (1, 2 * p));
            }
        }
        else
        {
            const float headX = xStart + std::min ((float) (s.uLen * W) * 0.42f, 42.0f);
            g.setColour (ui::playheadRed.withMultipliedAlpha (a));
            g.fillRect (headX, y0, 1.2f, bh);
        }

        g.setColour (kInk.withMultipliedAlpha (a));
        g.drawText (juce::String (i), juce::Rectangle<float> (3, y0 + 2, 30, 14), juce::Justification::topLeft);

        if (guides)
        {
            g.setColour (kGuide.withAlpha (0.45f * a));
            dashedH (g, y0, 0, W, 1, 3);
        }
    }

    if (guides)
    {
        drawPitchGrid (g, mp, W, H);
        drawReferenceMarks (g, mp, W, H);
        g.setColour (kGuide.withAlpha (0.32f));
        dashedH (g, H * 0.5f, 0, W, 12, 10);
        dashedV (g, W * 0.5f, 0, H, 12, 10);
    }

}

void FieldComponent::paintForeground (juce::Graphics& g)
{
    const float W = (float) getWidth(), H = (float) getHeight();
    const auto mp = proc.getModelParams();
    const int nLayers = proc.getLayerCount();

    // links from each control node to every layer box: one fill per (node, muted) pair
    for (int ni = 0; ni < 3; ++ni)
    {
        const juce::Point<float> np (mp.nodes[ni].x * W, mp.nodes[ni].y * H);
        juce::RectangleList<float> live, mutedDots;
        for (int i = 0; i < nLayers; ++i)
        {
            const auto& b = proc.boxes[(size_t) i];
            addDots (proc.isMuted (i) ? mutedDots : live, np, { b.x.load() * W, b.y.load() * H }, 1.5f, 2.5f);
        }
        g.setColour (readouts::nodeColours[ni].withAlpha (0.92f));
        g.fillRectList (live);
        g.setColour (readouts::nodeColours[ni].withAlpha (0.25f));
        g.fillRectList (mutedDots);
    }

    // layer boxes: unselected first, selected on top (ixi-juce-guide §3 selection mark)
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < nLayers; ++i)
        {
            const bool isSel = selected.count (i) > 0;
            if (isSel != (pass == 1))
                continue;
            const auto& b = proc.boxes[(size_t) i];
            const float x = b.x.load() * W, y = b.y.load() * H;
            const float a = proc.isMuted (i) ? 0.35f : 1.0f;
            const juce::Rectangle<float> r (x - 5, y - 5, 10.0f, 10.0f);
            g.setColour (layerColour (i, a));
            g.fillRect (r);
            if (isSel)
            {
                // separate frame: 1 px blue 3 px outside the box, 1 px white just inside it
                g.setColour (juce::Colour (0xff2563eb).withAlpha (a));
                g.drawRect (r.expanded (3.0f), 1.0f);
                g.setColour (juce::Colours::white.withAlpha (a));
                g.drawRect (r.expanded (2.0f), 1.0f);
            }
            g.setColour (kInk.withAlpha (a));
            g.drawText (juce::String (i), juce::Rectangle<float> (x + 7, y + 3, 30, 14), juce::Justification::topLeft);
        }

    // control nodes (+ red axis-lock marks)
    for (int i = 0; i < 3; ++i)
    {
        const float x = mp.nodes[i].x * W, y = mp.nodes[i].y * H;
        g.setColour (readouts::nodeColours[i]);
        g.fillRect (x - 5, y - 5, 10.0f, 10.0f);
        g.setColour (i == 0 ? ui::slate800 : juce::Colours::white);
        g.drawRect (x - 5, y - 5, 10.0f, 10.0f, 1.0f);
        g.setColour (juce::Colour (0xffe11d48));
        if (proc.ui.locks[i][0]) g.drawLine (x, y - 9, x, y + 9, 1.4f);
        if (proc.ui.locks[i][1]) g.drawLine (x - 9, y, x + 9, y, 1.4f);
    }

    if (marquee)
    {
        const auto r = juce::Rectangle<float> (marquee->a, marquee->b);
        g.setColour (juce::Colour (37, 99, 235).withAlpha (0.16f));
        g.fillRect (r);
        g.setColour (juce::Colour (37, 99, 235).withAlpha (0.85f));
        juce::Path p; p.addRectangle (r);
        juce::Path dashed;
        const float dl[] = { 4.0f, 2.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, p, dl, 2);
        g.fillPath (dashed);
    }

    drawHud (g, mp);

    if (showDropOverlay)
    {
        g.setColour (juce::Colour (229, 231, 235).withAlpha (0.9f));
        g.fillAll();
        g.setColour (kInk);
        g.setFont (ui::sans (18.0f));
        g.drawText ("Drop sample file(s)", getLocalBounds(), juce::Justification::centred);
    }
}

/** Lines where the Grey node and the layers' pitches can land (Scale / Harmonic grids). */
void FieldComponent::drawPitchGrid (juce::Graphics& g, const ModelParams& mp, float W, float H)
{
    double minSt, maxSt, span; semitoneBounds (mp, minSt, maxSt, span);
    auto line = [&] (double st, bool strong)
    {
        const float y = (float) (semitonesToNormY (mp, st) * H);
        if (st < minSt - 1e-6 || st > maxSt + 1e-6 || y < 0 || y > H) return -1.0f;
        g.setColour (kGuide.withAlpha (strong ? 0.5f : 0.26f));
        g.fillRect (0.0f, std::round (y), W, 1.0f);
        return y;
    };

    if (mp.grid == PitchGrid::Scale)
    {
        for (int st = (int) std::ceil (minSt); st <= (int) std::floor (maxSt); ++st)
            if (inScale (st, mp.scale)) line (st, st % 12 == 0);
    }
    else if (mp.grid == PitchGrid::Harmonic)
    {
        g.setFont (ui::mono (9.0f));
        float lastLabel = 1e9f;
        for (int h = 1, n = harmonicCount (mp); h <= n; ++h)
        {
            const bool octave = (h & (h - 1)) == 0;                    // 1, 2, 4, 8...
            const float y = line (harmonicSemitones (mp, h), octave);
            if (y < 8 || y > H - 8 || lastLabel - y < 11) continue;    // no overlapping labels up high
            lastLabel = y;
            g.setColour (kGuide.withAlpha (0.6f));
            g.drawText ("h" + juce::String (h), juce::Rectangle<float> (W - 112, y - 12, 40, 12), juce::Justification::bottomRight);
        }
    }
}

void FieldComponent::drawReferenceMarks (juce::Graphics& g, const ModelParams& mp, float W, float H)
{
    double minSt, maxSt, span; semitoneBounds (mp, minSt, maxSt, span);
    const double pxPerSt = H / span;
    const double centStep = centStepSemitones (mp, H);
    const int labelEvery = pxPerSt >= 18 ? 1 : (pxPerSt >= 9 ? 2 : (pxPerSt >= 4.5 ? 6 : 12));

    g.setColour (kGuide.withAlpha (0.28f));
    for (int idx = (int) std::ceil (minSt / centStep); idx <= (int) std::floor (maxSt / centStep); ++idx)
    {
        const double st = idx * centStep;
        if (std::abs (st - std::round (st)) < 1e-4) continue;
        const float y = (float) (semitonesToNormY (mp, st) * H);
        if (y < 0 || y > H) continue;
        g.fillRect ((int) W - 5, (int) y, 5, 1);
    }

    for (int st = (int) std::ceil (minSt); st <= (int) std::floor (maxSt); ++st)
    {
        const float y = (float) (semitonesToNormY (mp, st) * H);
        if (y < 0 || y > H) continue;
        const bool isZero = st == 0;
        const bool isMajor = isZero || (std::abs (st) % 6 == 0);
        const float tick = isZero ? 11.0f : (isMajor ? 9.0f : 7.0f);
        const float lw = isZero ? 1.3f : (isMajor ? 1.15f : 1.0f);
        g.setColour (kGuide.withAlpha (isZero ? 0.65f : 0.42f));
        g.fillRect (W - tick, y - lw * 0.5f, tick, lw);

        if ((isZero || std::abs (st) % labelEvery == 0) && y >= 8 && y <= H - 8)
        {
            g.setColour (kGuide.withAlpha (isZero ? 0.78f : 0.55f));
            g.setFont (ui::mono (9.0f, isZero));
            g.drawText (isZero ? juce::String ("0st") : (st > 0 ? "+" : "") + juce::String (st),
                        juce::Rectangle<float> (W - tick - 3 - 60, y - 7, 60, 14), juce::Justification::centredRight);
        }
    }
}

void FieldComponent::drawHud (juce::Graphics& g, const ModelParams& mp)
{
    const auto items = readouts::nodes (mp, proc.getParam ("reverse") > 0.5f);
    const auto fb = ui::mono (10.5f, true), fr = ui::mono (10.5f);
    const float h = 20.0f, gap = 6.0f, maxRight = (float) getWidth() - 54.0f;

    // wrapping flex row anchored to the bottom-left corner
    std::vector<juce::Rectangle<float>> rects;
    float x = 10.0f, y = 0.0f;
    for (const auto& it : items)
    {
        const float w = 8 + 9 + 5 + ui::textWidth (fb, it.name) + ui::textWidth (fr, " - " + it.value) + 8;
        if (x + w > maxRight && x > 10.0f) { x = 10.0f; y += h + gap; }
        rects.push_back ({ x, y, w, h });
        x += w + gap;
    }
    const float offset = (float) getHeight() - 8.0f - h - rects.back().getY();
    for (size_t i = 0; i < rects.size(); ++i)
    {
        const auto r = rects[i].translated (0, offset);
        g.setColour (juce::Colours::black.withAlpha (0.08f));
        g.fillRoundedRectangle (r.translated (0, 1), 4.0f);
        g.setColour (juce::Colour (245, 246, 248).withAlpha (0.92f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colour (30, 41, 59).withAlpha (0.28f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

        auto sw = juce::Rectangle<float> (r.getX() + 8, r.getCentreY() - 4.5f, 9, 9);
        g.setColour (readouts::nodeColours[i]);
        g.fillRoundedRectangle (sw, 2.0f);
        g.setColour (juce::Colour (15, 23, 42).withAlpha (0.35f));
        g.drawRoundedRectangle (sw, 2.0f, 1.0f);

        float tx = sw.getRight() + 5;
        g.setColour (ui::slate900); g.setFont (fb);
        g.drawText (items[i].name, juce::Rectangle<float> (tx, r.getY(), 200, h), juce::Justification::centredLeft);
        tx += ui::textWidth (fb, items[i].name);
        g.setColour (ui::slate700); g.setFont (fr);
        g.drawText (" - " + items[i].value, juce::Rectangle<float> (tx, r.getY(), 400, h), juce::Justification::centredLeft);
    }
}

//==============================================================================
FieldComponent::Hit FieldComponent::hitAt (juce::Point<float> p) const
{
    const float W = (float) getWidth(), H = (float) getHeight();
    const auto mp = proc.getModelParams();
    for (int i = 2; i >= 0; --i)
        if (std::abs (p.x - mp.nodes[i].x * W) < 12 && std::abs (p.y - mp.nodes[i].y * H) < 12)
            return { 'n', i };

    int best = -1; float bd = 14.0f;
    for (int i = 0; i < proc.getLayerCount(); ++i)
    {
        const float d = p.getDistanceFrom ({ proc.boxes[(size_t) i].x.load() * W, proc.boxes[(size_t) i].y.load() * H });
        if (d < bd) { bd = d; best = i; }
    }
    return best < 0 ? Hit {} : Hit { 'b', best };
}

void FieldComponent::muteAt (juce::Point<float> p)
{
    const int n = std::max (1, proc.getLayerCount());
    const auto h = hitAt (p);
    const int layer = h.kind == 'b' ? h.index : juce::jlimit (0, n - 1, (int) std::floor (p.y / ((float) getHeight() / n)));
    proc.toggleMute (layer);
}

void FieldComponent::updateMarqueeSelection()
{
    if (! marquee) return;
    const auto r = juce::Rectangle<float> (marquee->a, marquee->b).expanded (6.0f);
    std::set<int> next = marquee->additive ? marquee->base : std::set<int>();
    for (int i = 0; i < proc.getLayerCount(); ++i)
        if (r.contains (proc.boxes[(size_t) i].x.load() * (float) getWidth(), proc.boxes[(size_t) i].y.load() * (float) getHeight()))
            next.insert (i);
    selected = std::move (next);
}

void FieldComponent::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (hitAt (e.position).kind != 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
}

void FieldComponent::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.position;
    const auto h = hitAt (p);

    // Ctrl (Cmd on macOS) + click on a layer box: new random velocity.
    if (h.kind == 'b' && e.mods.isCommandDown() && e.mods.isLeftButtonDown())
    {
        proc.randomizeBoxVelocity (h.index);
        return;
    }
    if (e.mods.isPopupMenu()) { muteAt (p); return; }

    if (h.kind == 0)
    {
        marquee = Marquee { p, p, e.mods.isShiftDown(), false, selected };
        updateMarqueeSelection();
        return;
    }

    if (h.kind == 'n')
    {
        drag = Drag { 'n', h.index, false, p, {} };
        proc.beginGesture (SlicerAudioProcessor::nodeXId (h.index));
        proc.beginGesture (SlicerAudioProcessor::nodeYId (h.index));
        return;
    }

    if (e.mods.isShiftDown())
    {
        if (selected.count (h.index)) selected.erase (h.index);
        else                          selected.insert (h.index);
    }
    else if (selected.count (h.index) == 0)
    {
        selected = { h.index };
    }

    Drag d { 'b', h.index, false, p, {} };
    for (int idx : selected)
        if (idx < proc.getLayerCount())
            d.orig.emplace_back (idx, proc.boxes[(size_t) idx].x.load(), proc.boxes[(size_t) idx].y.load());
    drag = std::move (d);
}

void FieldComponent::mouseDrag (const juce::MouseEvent& e)
{
    const auto p = e.position;
    const float W = (float) std::max (1, getWidth()), H = (float) std::max (1, getHeight());

    if (marquee)
    {
        marquee->b = p;
        if (marquee->a.getDistanceFrom (p) > 3.0f) marquee->moved = true;
        updateMarqueeSelection();
        return;
    }
    if (! drag) return;

    const auto mp = proc.getModelParams();

    if (drag->kind == 'n')
    {
        const int i = drag->index;
        if (! proc.ui.locks[i][0])
        {
            float nx = juce::jlimit (0.0f, 1.0f, p.x / W);
            if (i == 2 && std::abs (nx - 0.5f) < 0.012f) nx = 0.5f;
            proc.setParamInGesture (SlicerAudioProcessor::nodeXId (i), nx);
        }
        if (! proc.ui.locks[i][1])
        {
            double ny = juce::jlimit (0.0f, 1.0f, p.y / H);
            if (i == 2 && mp.grid != PitchGrid::Off)       ny = snapGreyNodeY (mp, ny, H);
            else if (i == 2 && std::abs (ny - 0.5) < 0.012) ny = 0.5;
            proc.setParamInGesture (SlicerAudioProcessor::nodeYId (i), (float) ny);
        }
        return;
    }

    const float dx = (p.x - drag->start.x) / W, dy = (p.y - drag->start.y) / H;
    if (p.getDistanceFrom (drag->start) > 2.0f) drag->moved = true;
    const bool bounce = proc.getParam ("bounce") > 0.5f;
    for (auto& [idx, ox, oy] : drag->orig)
    {
        const float nx = bounce ? juce::jlimit (0.0f, 1.0f, ox + dx) : (float) wrap01 (ox + dx);
        double ny = bounce ? juce::jlimit (0.0f, 1.0f, oy + dy) : wrap01 (oy + dy);
        proc.boxes[(size_t) idx].x.store (nx);
        proc.boxes[(size_t) idx].y.store ((float) ny);
    }
}

void FieldComponent::mouseUp (const juce::MouseEvent& e)
{
    if (marquee)
    {
        if (! marquee->moved && ! marquee->additive) selected.clear();
        marquee.reset();
    }
    if (drag)
    {
        if (drag->kind == 'n')
        {
            proc.endGesture (SlicerAudioProcessor::nodeXId (drag->index));
            proc.endGesture (SlicerAudioProcessor::nodeYId (drag->index));
        }
        else if (! drag->moved && ! e.mods.isShiftDown())
        {
            selected = { drag->index };
        }
        drag.reset();
    }
}

void FieldComponent::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        muteAt (e.position);
}
