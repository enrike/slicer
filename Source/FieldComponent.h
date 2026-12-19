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
#include <optional>
#include <set>

/** The 2D control field: layer bands, slice regions, layer boxes, control nodes and guides. */
class FieldComponent : public juce::Component
{
public:
    explicit FieldComponent (SlicerAudioProcessor&);

    std::function<void (const juce::String&)> onStatus;
    bool showDropOverlay = false;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    /** Call once per UI frame: repaints only what changed. */
    void tick();
    void cancelInteraction();
    bool isInteracting() const { return drag.has_value() || marquee.has_value(); }
    void pruneSelection (int layerCount);

private:
    struct Hit { char kind = 0; int index = -1; };   // kind: 'n' node, 'b' box, 0 none
    Hit hitAt (juce::Point<float>) const;
    void muteAt (juce::Point<float>);
    void updateMarqueeSelection();
    juce::Colour layerColour (int i, float alpha = 1.0f) const;
    void drawPitchGrid (juce::Graphics&, const slicer::ModelParams&, float W, float H);
    void drawReferenceMarks (juce::Graphics&, const slicer::ModelParams&, float W, float H);
    void drawHud (juce::Graphics&, const slicer::ModelParams&);
    void paintBackground (juce::Graphics&);
    void paintForeground (juce::Graphics&);
    void buildSignatures (std::vector<double>& background, std::vector<double>& foreground) const;
    void updatePlayheads (bool invalidate);

    juce::Image cache, background;
    bool cacheDirty = true, backgroundDirty = true;
    double lastFrameMs = 0;
    std::vector<double> lastBgSignature, lastFgSignature;
    std::vector<double> bgScratch, fgScratch;           // reused every frame (no allocations)
    struct Playhead { float x = -1.0f, alpha = 1.0f; };
    std::array<Playhead, slicer::kMaxLayers> playheads {};

    SlicerAudioProcessor& proc;
    std::set<int> selected;

    struct Marquee { juce::Point<float> a, b; bool additive = false, moved = false; std::set<int> base; };
    std::optional<Marquee> marquee;

    struct Drag
    {
        char kind = 0; int index = -1; bool moved = false;
        juce::Point<float> start;
        std::vector<std::tuple<int, float, float>> orig;   // idx, x, y
    };
    std::optional<Drag> drag;
};
