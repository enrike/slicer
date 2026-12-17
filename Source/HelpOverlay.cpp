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

#include "HelpOverlay.h"

using namespace ui;

namespace
{
enum class Kind { h3, p, li, kv, about };
struct Block
{
    Block (Kind k, juce::String t, juce::String v = {}) : kind (k), text (std::move (t)), value (std::move (v)) {}
    Kind kind; juce::String text, value;
};

/** Very small markup: **bold**, *italic*. */
juce::AttributedString markup (const juce::String& src, float cssPx, juce::Colour colour)
{
    juce::AttributedString as;
    as.setWordWrap (juce::AttributedString::byWord);
    bool bold = false, italic = false;
    juce::String run;
    auto flush = [&]
    {
        if (run.isEmpty()) return;
        auto f = sans (cssPx, bold);
        if (italic) f = f.italicised();
        as.append (run, f, bold ? slate900 : colour);
        run.clear();
    };
    for (int i = 0; i < src.length(); ++i)
    {
        if (src[i] == '*' && i + 1 < src.length() && src[i + 1] == '*') { flush(); bold = ! bold; ++i; continue; }
        if (src[i] == '*') { flush(); italic = ! italic; continue; }
        run += src[i];
    }
    flush();
    return as;
}

std::vector<Block> helpBlocks()
{
    auto U = [] (const char* s) { return u8 (s); };
    return {
        { Kind::h3, "The idea" },
        { Kind::p, U ("**Slicer** slices an audio sample across **1 to 8 horizontal layers** on a 2D control field. Each layer has a coloured **box**: **left \xe2\x86\x94 right** sets its stereo pan and **up \xe2\x86\x95 down** its volume (louder at the top). Three **control nodes** shape the slices of all layers: **White** = start, **Black** = length, **Grey** = pitch (vertical) and pitch spread between layers (horizontal), with 0 st / 1.00x at the centre.") },
        { Kind::h3, "Get started" },
        { Kind::li, "**Load Sample(s)** (wav, aiff, flac, ogg, mp3) or drag and drop audio files onto the window, then click **Play** (or press Space)." },
        { Kind::li, "Drag the coloured **layer boxes**. **Shift**-click adds/removes boxes from the selection; drag on empty space to box-select (with Shift to add) and move several layers together." },
        { Kind::li, "Drag the **White**, **Black** and **Grey** control nodes to change how the slices scan and play back. The dotted lines show which node drives which box." },
        { Kind::h3, "Layers & movement" },
        { Kind::li, U ("**Right-click** or **double-click** a layer (or press 1\xe2\x80\x93" "8) to mute/unmute it; **Ctrl** (Cmd on macOS) + click a layer box gives it a new random direction.") },
        { Kind::li, "**Layers** sets the number of layers (changing it resets the boxes to their default layout)." },
        { Kind::li, "**Box speed** moves the boxes automatically; the switch below it chooses what happens at the edges: **BOUNCE** reflects them, **WARP** wraps them around to the other side." },
        { Kind::li, "**Scramble** shuffles the White, Black or Grey node, the layer boxes, or everything. The **X / Y** buttons lock a control node's axis so dragging and randomising leave it alone." },
        { Kind::h3, "Samples" },
        { Kind::li, "Pick the active sample from the list. **delete** removes the sample shown in the list from the library (the next one starts playing in its place) and **delete all** empties the library; both ask for a second click (\"Sure?\") and leave the files on disk." },
        { Kind::li, "**Region (Start / End)**: drag the dark handles to set start and end, or click outside the band to move the nearest edge there; drag the band to move the whole region; double-click it (or press **Full**) to go back to the whole sample." },
        { Kind::li, "**Reverse** plays every slice backwards; **Invert Pan** swaps left and right." },
        { Kind::h3, "Sampling" },
        { Kind::li, "Records a sound into the sample library. **Source**: Input 1, Input 2, Input 1+2 (stereo), Slicer output (what Slicer is playing, after the master Vol) or Input + Slicer output. Inputs 1 and 2 make mono samples, the rest stereo." },
        { Kind::li, "The inputs are the ones chosen in Options > Audio/MIDI Settings. In a plugin, the host has to give Slicer an audio input (not every host does it for an instrument); Slicer output can always be sampled. The input is never heard through Slicer." },
        { Kind::li, "The meter next to the title shows the source's level. **Start at** (off when all the way left) makes Sample wait until the sound reaches that level (the amber mark on the meter), so the sample starts with the sound; a few milliseconds before it are kept." },
        { Kind::li, "**Sample** (or R) starts, and again stops. Each recording is saved at once as Music/Slicer/recordings/rec-001.wav, rec-002.wav... (32-bit float, so nothing clips), added to the library and, with **Make it the active sample** on, made the active sample (off: only added to the list): sessions and the DAW find it like any other file. Sampling stops by itself after 1 minute." },
        { Kind::h3, "Settings & top bar" },
        { Kind::li, "**Session** saves the current state as .json, including the loaded samples, or imports sessions (select one or several .json files). Pick a session in the list to switch to it (picking the current one again reloads it); switching keeps playing, or stays stopped; the list is kept when you close the app. Sessions saved by other apps (e.g. Lauki) are not listed. The x next to the list removes the selected session from it (the file is kept); **new session** (click twice to confirm) starts from scratch: no samples, default settings. If a sample has moved, it is looked for next to the session file. Sessions are compatible with the web version." },
        { Kind::li, "**reset to default** (click twice to confirm) puts every setting back to its default; the samples and the session list are kept." },
        { Kind::li, U ("**Pitch Range** sets the semitones at the bottom and top edges (double-click to reset \xc2\xb1" "12 st). **Grid** sets what the Grey node sticks to: **Cents** (the cent marks), **Scale** (every layer plays in the chosen scale, rooted on the sample's own pitch) or **Harmonic** (every layer plays on the harmonic series h1, h2, h3... of the lowest pitch of the range). **Background** changes the field colour; **Hide/Show Guides** (G) toggles the reference marks.") },
        { Kind::li, "**Rec WAV** records the master output to a WAV file (you choose where to save it when you stop). **Vol** is the master level; click the **L / R** readouts to reset the peak hold. In the standalone app, click the engine badge (running / suspended) to open the audio device settings." },
        { Kind::li, "As a plugin, the control nodes, region, pitch range, mutes, layer count, switches, box speed, volume and play are automatable host parameters. The whole state, including the list of loaded samples, is saved with your project." },
        { Kind::h3, "Shortcuts" },
        { Kind::kv, "Space", "Play / Stop playback" },
        { Kind::kv, U ("1\xe2\x80\x93" "8"), "Mute / unmute layer 1-8" },
        { Kind::kv, "L", "Shuffle layer boxes" },
        { Kind::kv, "N", "Shuffle control nodes" },
        { Kind::kv, "A", "Toggle automatic box motion (Box speed 0 / 0.5)" },
        { Kind::kv, "G", "Show / hide guides" },
        { Kind::kv, "R", "Sampling on / off (SAMPLING card)" },
        { Kind::kv, "C", "Show / hide right panel" },
        { Kind::kv, "H / ?", "This help" },
        { Kind::kv, "Esc", "Close help" },
        { Kind::about, "Slicer is free software released under the **GNU GPL** license (version 3 or later)." },
        { Kind::about, "Made by **www.ixi-audio.net** for its **25th anniversary**." },
        { Kind::about, "*This program is dedicated to the memory of Gordon Davies.*" },
    };
}
} // namespace

//==============================================================================
class HelpOverlay::Body : public juce::Component
{
public:
    Body() : blocks (helpBlocks()) {}

    int layoutFor (int width)
    {
        items.clear();
        const float w = (float) width - 32.0f;
        float y = 8.0f;
        bool inAbout = false;
        float aboutTop = 0;
        for (auto& b : blocks)
        {
            Item it;
            it.kind = b.kind;
            if (b.kind == Kind::about && ! inAbout) { inAbout = true; y += 14.0f; aboutTop = y; y += 10.0f; }
            switch (b.kind)
            {
                case Kind::h3:
                {
                    y += 12.0f;
                    auto as = juce::AttributedString();
                    as.append (b.text.toUpperCase(), sans (11.0f, true).withExtraKerningFactor (0.06f), slate800);
                    it.layout.createLayout (as, w);
                    it.bounds = { 16.0f, y, w, it.layout.getHeight() };
                    y += it.layout.getHeight() + 4.0f;
                    break;
                }
                case Kind::p:
                case Kind::about:
                {
                    const float inset = b.kind == Kind::about ? 12.0f : 0.0f;
                    it.layout.createLayout (markup (b.text, b.kind == Kind::about ? 11.5f : 12.0f, slate700), w - 2 * inset);
                    it.bounds = { 16.0f + inset, y, w - 2 * inset, it.layout.getHeight() };
                    y += it.layout.getHeight() + 4.0f;
                    break;
                }
                case Kind::li:
                {
                    it.layout.createLayout (markup (b.text, 12.0f, slate700), w - 16.0f);
                    it.bounds = { 32.0f, y, w - 16.0f, it.layout.getHeight() };
                    y += it.layout.getHeight() + 3.0f;
                    break;
                }
                case Kind::kv:
                {
                    juce::AttributedString as;
                    as.append (b.value, sans (12.0f), slate700);
                    it.layout.createLayout (as, w - 70.0f);
                    it.key = b.text;
                    it.bounds = { 16.0f + 70.0f, y, w - 70.0f, it.layout.getHeight() };
                    y += it.layout.getHeight() + 3.0f;
                    break;
                }
            }
            items.push_back (std::move (it));
        }
        if (inAbout) aboutBox = { 16.0f, aboutTop, w, y - aboutTop + 6.0f };
        return (int) (y + 20.0f);
    }

    void paint (juce::Graphics& g) override
    {
        if (! aboutBox.isEmpty())
        {
            g.setColour (slate50);  g.fillRoundedRectangle (aboutBox, 6.0f);
            g.setColour (slate200); g.drawRoundedRectangle (aboutBox, 6.0f, 1.0f);
        }
        for (auto& it : items)
        {
            if (it.kind == Kind::li)
            {
                g.setColour (slate700);
                g.fillEllipse (it.bounds.getX() - 11.0f, it.bounds.getY() + 7.0f, 4.0f, 4.0f);
            }
            if (it.kind == Kind::kv)
            {
                auto f = mono (10.0f);
                const float kw = textWidth (f, it.key) + 10.0f;
                auto kr = juce::Rectangle<float> (16.0f, it.bounds.getY() + 1.0f, kw, 16.0f);
                g.setColour (juce::Colours::white); g.fillRoundedRectangle (kr, 3.0f);
                g.setColour (slate300);             g.drawRoundedRectangle (kr, 3.0f, 1.0f);
                g.setColour (slate700); g.setFont (f);
                g.drawText (it.key, kr, juce::Justification::centred);
            }
            it.layout.draw (g, it.bounds);
        }
    }

private:
    struct Item { Kind kind; juce::TextLayout layout; juce::Rectangle<float> bounds; juce::String key; };
    std::vector<Block> blocks;
    std::vector<Item> items;
    juce::Rectangle<float> aboutBox;
};

//==============================================================================
HelpOverlay::HelpOverlay() : body (std::make_unique<Body>())
{
    viewport.setViewedComponent (body.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);
    addAndMakeVisible (closeBtn);
    closeBtn.onClick = [this] { if (onClose) onClose(); };
}

HelpOverlay::~HelpOverlay() = default;

void HelpOverlay::resized()
{
    const int w = std::min (640, getWidth() - 32);
    const int h = std::min ({ 720, (int) (getHeight() * 0.86f), getHeight() - 32 });
    panelBounds = juce::Rectangle<int> (w, h).withCentre (getLocalBounds().getCentre());

    auto inner = panelBounds.reduced (1);
    inner.removeFromTop (42);
    auto footer = inner.removeFromBottom (48);
    closeBtn.setBounds (footer.removeFromRight (80).reduced (0, 10).translated (-16, 0));
    viewport.setBounds (inner);
    const int bw = viewport.getWidth() - viewport.getScrollBarThickness();
    body->setSize (bw, body->layoutFor (bw));
}

void HelpOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (15, 23, 42).withAlpha (0.45f));
    const auto p = panelBounds.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.fillRoundedRectangle (p.translated (0, 8).expanded (4), 10.0f);
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (p, 8.0f);
    g.setColour (slate800);
    g.drawRoundedRectangle (p.reduced (0.5f), 8.0f, 1.0f);

    auto header = panelBounds.withHeight (42).reduced (16, 0);
    g.setColour (slate900);
    g.setFont (sans (15.0f, true));
    g.drawText ("Slicer", header, juce::Justification::centredLeft);
    const float tw = textWidth (sans (15.0f, true), "Slicer");
    g.setColour (muted);
    g.setFont (sans (11.0f));
    g.drawText ("quick help", header.withTrimmedLeft ((int) tw + 6), juce::Justification::centredLeft);
    g.setFont (mono (9.0f));
    g.setColour (slate400);
    g.drawText ("Esc to close", header, juce::Justification::centredRight);

    g.setColour (slate200);
    g.fillRect (panelBounds.getX() + 1, panelBounds.getY() + 42, panelBounds.getWidth() - 2, 1);
    g.fillRect (panelBounds.getX() + 1, panelBounds.getBottom() - 49, panelBounds.getWidth() - 2, 1);
}

void HelpOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (! panelBounds.contains (e.getPosition()) && onClose)
        onClose();
}
