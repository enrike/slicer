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

#include "InspectorPanel.h"
#include "Readouts.h"

using namespace ui;

namespace
{
juce::Font h2Font()  { return sans (10.0f); }
juce::Font lblFont() { return sans (11.0f); }

/** Uppercase small section heading with letter spacing (.h2). */
class Heading : public juce::Component
{
public:
    explicit Heading (juce::String t) : text (t.toUpperCase()) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (muted);
        g.setFont (h2Font().withExtraKerningFactor (0.06f));
        g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
    }
    int getIdealWidth() const { return (int) textWidth (h2Font().withExtraKerningFactor (0.06f), text) + 4; }
private:
    juce::String text;
};

/** Background colour swatch (input[type=color]). */
class ColourSwatch : public juce::Component
{
public:
    std::function<void()> onClick;
    juce::Colour colour;
    ColourSwatch() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (juce::Colours::white); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (colour);               g.fillRoundedRectangle (r.reduced (3.0f), 1.5f);
        g.setColour (line);                 g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (onClick && contains (e.getPosition())) onClick(); }
};

void uploadIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    juce::Path p;
    const float s = r.getWidth() / 24.0f;
    auto P = [&] (float x, float y) { return juce::Point<float> (r.getX() + x * s, r.getY() + y * s); };
    p.startNewSubPath (P (4, 16)); p.lineTo (P (4, 17)); p.quadraticTo (P (4, 20), P (7, 20));
    p.lineTo (P (17, 20)); p.quadraticTo (P (20, 20), P (20, 17)); p.lineTo (P (20, 16));
    p.startNewSubPath (P (16, 8)); p.lineTo (P (12, 4)); p.lineTo (P (8, 8));
    p.startNewSubPath (P (12, 4)); p.lineTo (P (12, 16));
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (2.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
} // namespace

//==============================================================================
class InspectorPanel::Content : public juce::Component
{
public:
    Content (SlicerAudioProcessor& p, Actions a)
        : proc (p), actions (std::move (a)), region (p), pitchRange (p),
          boxSpeedAttachment (p.apvts, "boxSpeed", boxSpeed)
    {
        for (auto* c : std::initializer_list<juce::Component*> {
                 &hSamples, &rateBadge, &libraryCount, &durBadge, &sampleCombo, &loadBtn, &deleteAllBtn,
                 &regionLbl, &region, &inLbl, &lenLbl, &outLbl,
                 &revLbl, &revBadge, &revSeg, &invLbl, &invBadge, &invSeg,
                 &hLayers, &layersLbl, &layersCombo, &bounceBadge, &bounceSeg,
                 &hRandom, &rndWhite, &rndBlack, &rndGrey, &rndWhiteGrey, &rndBox, &rndAll,
                 &hNodes, &boxSpeedLbl, &boxSpeed, &boxSpeedVal,
                 &hSettings, &sessionLbl, &sessionCombo, &removeBtn, &saveBtn, &importBtn, &newBtn, &resetBtn,
                 &pitchLbl, &pitchVal, &pitchRange, &pitchScaleL, &pitchScaleC, &pitchScaleR,
                 &gridLbl, &gridCombo, &scaleCombo, &bgLbl, &bgSwatch, &bgHex, &guidesBtn })
            addAndMakeVisible (c);

        auto status = [this] (const juce::String& s) { if (actions.status) actions.status (s); };
        region.onStatus = status;
        pitchRange.onStatus = status;

        // ---- samples ----
        libraryCount.setFont (mono (9.0f));
        libraryCount.setColour (slate400);
        sampleCombo.setTextWhenNoChoicesAvailable (u8 (SLICER_EMDASH " No samples loaded " SLICER_EMDASH));
        sampleCombo.setTextWhenNothingSelected (u8 (SLICER_EMDASH " No samples loaded " SLICER_EMDASH));
        sampleCombo.onChange = [this]
        {
            const int idx = sampleCombo.getSelectedItemIndex();
            if (! updating && idx >= 0 && idx != proc.getActiveIndex()) proc.activateSample (idx);
        };
        loadBtn.setIcon (uploadIcon);
        loadBtn.onClick = [this] { if (actions.loadSamples) actions.loadSamples(); };
        loadBtn.setTooltip ("Load one audio file, or select several to add them all");
        deleteAllBtn.setTooltip ("Delete all samples loaded in the library");
        deleteAllBtn.onClick = [this, status]
        {
            const int count = proc.getLibrary().size();
            if (count == 0) return;
            if (! clearArmed)
            {
                clearArmed = true;
                const int gen = ++armGeneration;
                deleteAllBtn.setButtonText ("Sure?");
                deleteAllBtn.setStyle (StyledButton::armed());
                juce::Component::SafePointer<Content> safe (this);
                juce::Timer::callAfterDelay (3000, [safe, gen] { if (safe != nullptr && safe->armGeneration == gen) safe->disarm(); });
                return;
            }
            disarm();
            proc.clearLibrary();
            status ("Deleted " + juce::String (count) + " sample" + (count == 1 ? "." : "s."));
        };

        regionLbl.setText ("Region (Start / Len)");
        region.setTooltip ("Drag the handles to set start / end; drag between handles to shift both; double-click between handles to reset");
        inLbl.setFont (mono (9.0f)); outLbl.setFont (mono (9.0f));
        lenLbl.setFont (mono (9.0f)); lenLbl.setColour (juce::Colour (0xff1d4ed8));

        revLbl.setText ("Reverse");
        revSeg.onChange = [this, status] (bool on)
        {
            proc.setParam ("reverse", on ? 1.0f : 0.0f);
            status (on ? "Playing in reverse." : "Playing forward.");
        };
        invLbl.setText ("Invert Pan");
        invSeg.onChange = [this, status] (bool on)
        {
            proc.setParam ("invertPan", on ? 1.0f : 0.0f);
            status (on ? u8 ("Panning inverted (L \xe2\x86\x94 R).") : juce::String ("Panning normal."));
        };

        // ---- layers & movement ----
        layersLbl.setText ("Layers");
        for (int i = 1; i <= slicer::kMaxLayers; ++i) layersCombo.addItem (juce::String (i), i);
        layersCombo.onChange = [this, status]
        {
            const int n = layersCombo.getSelectedId();
            if (updating || n <= 0 || n == proc.getLayerCount()) return;
            proc.setParam ("layers", (float) n);
            status (n == 1 ? juce::String ("1 layer (full height).")
                           : juce::String (n) + " layers.");
        };
        bounceSeg.onChange = [this, status] (bool on)
        {
            proc.setParam ("bounce", on ? 1.0f : 0.0f);
            status (on ? "Boxes bounce at the edges." : "Boxes wrap around at the edges.");
        };

        auto rndNodes = [this, status] (std::vector<int> nodes, juce::String label)
        {
            bool any = false;
            for (int n : nodes) any = proc.randomizeControlNode (n) || any;
            status (any ? label + " scrambled." : label + " not moved: axes locked.");
        };
        rndWhite.onClick     = [rndNodes] { rndNodes ({ 0 }, "White node"); };
        rndBlack.onClick     = [rndNodes] { rndNodes ({ 1 }, "Black node"); };
        rndGrey.onClick      = [rndNodes] { rndNodes ({ 2 }, "Grey node"); };
        rndWhiteGrey.onClick = [rndNodes] { rndNodes ({ 0, 2 }, "White + Grey nodes"); };
        rndBox.onClick       = [this, status] { proc.randomizeBoxes(); status ("Layers scrambled."); };
        rndAll.onClick       = [this, status]
        {
            proc.randomizeBoxes();
            for (int n = 0; n < 3; ++n) proc.randomizeControlNode (n);
            status ("Layers and control nodes scrambled.");
        };
        rndWhite.setTooltip ("Scramble the White node (Start)");
        rndBlack.setTooltip ("Scramble the Black node (Len)");
        rndGrey.setTooltip ("Scramble the Grey node (Rate)");
        rndWhiteGrey.setTooltip ("Scramble the White and Grey nodes together");
        rndBox.setTooltip ("Scramble the layer boxes (R)");
        rndAll.setTooltip ("Scramble the layer boxes and all control nodes together");

        const char* names[3] = { "White", "Black", "Grey" };
        for (int n = 0; n < 3; ++n)
        {
            nodeText[n].setFont (mono (9.5f));
            nodeText[n].setColour (juce::Colour (0xff475569));
            addAndMakeVisible (nodeText[n]);
            for (int ax = 0; ax < 2; ++ax)
            {
                auto& b = axisBtn[n][ax];
                b.setButtonText (ax == 0 ? "X" : "Y");
                b.setRadius (3.0f);
                addAndMakeVisible (b);
                b.onClick = [this, n, ax, status, name = juce::String (names[n])]
                {
                    proc.ui.locks[n][ax] = ! proc.ui.locks[n][ax];
                    status (name + " " + (ax == 0 ? "X" : "Y") + ": " + (proc.ui.locks[n][ax] ? "locked" : "unlocked"));
                    refresh();
                };
            }
        }

        boxSpeedLbl.setText ("Box speed");
        boxSpeed.setSliderStyle (juce::Slider::LinearHorizontal);
        boxSpeed.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        boxSpeed.setWantsKeyboardFocus (false);
        boxSpeedVal.setFont (mono (10.0f));

        // ---- settings ----
        sessionLbl.setText ("Session");
        sessionCombo.setTextWhenNoChoicesAvailable ("No sessions");
        sessionCombo.setTextWhenNothingSelected ("No sessions");
        sessionCombo.onChange = [this]
        {
            removeBtn.setEnabled (sessionCombo.getSelectedItemIndex() >= 0);
            if (! updating && actions.selectSession) actions.selectSession (sessionCombo.getSelectedItemIndex());
        };
        sessionCombo.onReselect = sessionCombo.onChange;   // picking the current session again reloads it
        saveBtn.onClick   = [this] { if (actions.saveSession) actions.saveSession(); };
        importBtn.onClick = [this] { if (actions.importSession) actions.importSession(); };
        resetBtn.setTooltip ("Back to the default settings (keeps the samples and the session list)");
        resetBtn.onConfirm = [this] { if (actions.resetToDefault) actions.resetToDefault(); };
        newBtn.setTooltip ("Start from scratch: removes the loaded samples and goes back to the default settings "
                           "(saved sessions and the list are kept)");
        newBtn.onConfirm = [this] { if (actions.newSession) actions.newSession(); };
        removeBtn.setTooltip ("Remove the selected session from the list (its file is not deleted)");
        removeBtn.onClick = [this]
        {
            if (actions.removeSession && sessionCombo.getSelectedItemIndex() >= 0)
                actions.removeSession (sessionCombo.getSelectedItemIndex());
        };
        saveBtn.setTooltip ("Save the session (settings and loaded samples) to a JSON file");
        importBtn.setTooltip ("Import Slicer JSON session(s): select one or several files");

        pitchLbl.setText ("Vertical Pitch Range");
        pitchVal.setFont (mono (10.0f));
        pitchRange.setTooltip (u8 ("Bottom = minimum \xc2\xb7 Top = maximum \xc2\xb7 Double-click: reset \xc2\xb1" "12 st"));
        for (auto* l : { &pitchScaleL, &pitchScaleC, &pitchScaleR }) l->setFont (mono (9.0f));
        pitchScaleL.setText ("-36"); pitchScaleC.setText ("0 st"); pitchScaleR.setText ("+36");

        gridLbl.setText ("Grid");
        gridCombo.addItemList ({ "Off", "Cents", "Scale", "Harmonic" }, 1);
        gridCombo.setTooltip ("What the Grey node sticks to. Scale and Harmonic also keep every layer's pitch on the grid.");
        gridCombo.onChange = [this, status]
        {
            const int g = gridCombo.getSelectedId() - 1;
            if (updating || g < 0) return;
            proc.setParam ("pitchGrid", (float) g);
            proc.applySnapToMovablePoints();
            static const char* msg[] = { "Pitch grid off: the Grey node moves freely.",
                                         "Grey node snaps to the cent marks.",
                                         "Every layer plays in the scale (root = the sample's own pitch).",
                                         "Every layer plays on the harmonic series of the lowest pitch of the range." };
            status (msg[g]);
        };
        for (int i = 0; i < slicer::kNumScales; ++i) scaleCombo.addItem (slicer::kScales[i].name, i + 1);
        scaleCombo.setTooltip ("Scale for the Scale grid. Its root is the sample's own pitch (0 st).");
        scaleCombo.onChange = [this, status]
        {
            const int sc = scaleCombo.getSelectedId() - 1;
            if (updating || sc < 0) return;
            proc.setParam ("scale", (float) sc);
            proc.applySnapToMovablePoints();
            status (juce::String ("Scale: ") + slicer::kScales[sc].name + ".");
        };
        bgLbl.setText ("Background");
        bgHex.setFont (mono (9.0f)); bgHex.setColour (slate400);
        bgSwatch.onClick = [this] { if (actions.chooseBackground) actions.chooseBackground (bgSwatch); };

        guidesBtn.setTooltip ("Show or hide the pitch & cent reference marks on the right (G)");
        guidesBtn.onClick = [this, status]
        {
            proc.ui.guides = ! proc.ui.guides;
            status (proc.ui.guides ? "Pitch & cent reference marks shown" : "Pitch & cent reference marks hidden");
            refresh();
        };

        refresh();
    }

    void disarm()
    {
        clearArmed = false;
        ++armGeneration;
        deleteAllBtn.setButtonText ("delete all samples");
        deleteAllBtn.setStyle (StyledButton::danger());
    }

    void setSessions (const juce::StringArray& names, int selectedIndex)
    {
        const juce::ScopedValueSetter<bool> svs (updating, true);
        sessionCombo.clear (juce::dontSendNotification);
        for (int i = 0; i < names.size(); ++i) sessionCombo.addItem (names[i], i + 1);
        sessionCombo.setTextWhenNothingSelected (u8 (names.isEmpty() ? "No sessions"
                                                                     : "None selected"));
        if (selectedIndex >= 0) sessionCombo.setSelectedItemIndex (selectedIndex, juce::dontSendNotification);
        removeBtn.setEnabled (selectedIndex >= 0);
    }

    //==============================================================================
    void refresh()
    {
        const juce::ScopedValueSetter<bool> svs (updating, true);
        const auto mp = proc.getModelParams();
        const bool reverse = proc.getParam ("reverse") > 0.5f;

        // library
        const int libVersion = proc.libraryVersion.load();
        if (libVersion != lastLibraryVersion)
        {
            lastLibraryVersion = libVersion;
            const auto lib = proc.getLibrary();
            sampleCombo.clear (juce::dontSendNotification);
            for (int i = 0; i < lib.size(); ++i) sampleCombo.addItem (lib[i]->name, i + 1);
            const int active = proc.getActiveIndex();
            if (active >= 0) sampleCombo.setSelectedItemIndex (active, juce::dontSendNotification);
            libraryCount.setText (juce::String (lib.size()) + " loaded");
            deleteAllBtn.setEnabled (lib.size() > 0);
            if (lib.isEmpty() && clearArmed) disarm();
        }
        const auto smp = proc.getActiveSample();
        if (smp != nullptr) durBadge.set (juce::String (smp->getDurationSeconds(), 2) + "s", Badge::Tone::info, false);
        else                durBadge.set ("No sample", Badge::Tone::warn, false);

        const double rate = slicer::getRate (mp, 0) * (reverse ? -1.0 : 1.0);
        rateBadge.set (juce::String (rate, 2) + "x", reverse ? Badge::Tone::warn : Badge::Tone::info);

        // region labels
        double c0, c1; slicer::clipBounds (mp, c0, c1);
        const double dur = smp != nullptr ? smp->getDurationSeconds() : 0.0;
        inLbl.setText ("In " + juce::String (c0 * dur, 2) + "s (" + juce::String (juce::roundToInt (c0 * 100)) + "%)");
        lenLbl.setText ("Len: " + juce::String ((c1 - c0) * dur, 2) + "s (" + juce::String (juce::roundToInt ((c1 - c0) * 100)) + "%)");
        outLbl.setText ("Out " + juce::String (c1 * dur, 2) + "s (" + juce::String (juce::roundToInt (c1 * 100)) + "%)");
        const auto regionSig = std::make_tuple (c0, c1, smp.get());
        if (regionSig != lastRegionSig) { lastRegionSig = regionSig; region.repaint(); }

        revSeg.setState (reverse);
        revBadge.set (reverse ? "REVERSE" : "FORWARD", reverse ? Badge::Tone::warn : Badge::Tone::neutral, false);
        const bool inv = proc.getParam ("invertPan") > 0.5f;
        invSeg.setState (inv);
        invBadge.set (inv ? "INVERTED" : "NORMAL", inv ? Badge::Tone::info : Badge::Tone::neutral, false);
        const bool bounce = proc.getParam ("bounce") > 0.5f;
        bounceSeg.setState (bounce);
        bounceBadge.set (bounce ? "BOUNCE" : "WARP", bounce ? Badge::Tone::ok : Badge::Tone::neutral, false);

        if (layersCombo.getSelectedId() != proc.getLayerCount())
            layersCombo.setSelectedId (proc.getLayerCount(), juce::dontSendNotification);

        const auto items = readouts::nodes (mp, reverse);
        for (int n = 0; n < 3; ++n)
        {
            nodeText[n].setText (items[(size_t) n].full());
            for (int ax = 0; ax < 2; ++ax)
            {
                const bool locked = proc.ui.locks[n][ax];
                if (axisBtn[n][ax].getToggleState() != locked)
                {
                    axisBtn[n][ax].setToggleState (locked, juce::dontSendNotification);
                    axisBtn[n][ax].setStyle (locked ? StyledButton::locked() : StyledButton::axis());
                }
            }
        }
        boxSpeedVal.setText (juce::String (proc.getParam ("boxSpeed"), 2));

        const int b = juce::roundToInt (proc.getParam ("pitchMin")), t = juce::roundToInt (proc.getParam ("pitchMax"));
        pitchVal.setText ((b > 0 ? "+" : "") + juce::String (b) + u8 (" " SLICER_ARROW " ") + (t > 0 ? "+" : "") + juce::String (t) + " st");
        if (std::make_pair (b, t) != lastPitchSig) { lastPitchSig = { b, t }; pitchRange.repaint(); }

        {
            if (gridCombo.getSelectedId() != (int) mp.grid + 1) gridCombo.setSelectedId ((int) mp.grid + 1, juce::dontSendNotification);
            if (scaleCombo.getSelectedId() != mp.scale + 1)     scaleCombo.setSelectedId (mp.scale + 1, juce::dontSendNotification);
            scaleCombo.setEnabled (mp.grid == slicer::PitchGrid::Scale);
        }
        if (bgSwatch.colour != proc.ui.background) { bgSwatch.colour = proc.ui.background; bgSwatch.repaint(); }
        bgHex.setText ("#" + proc.ui.background.toDisplayString (false).toLowerCase());
        guidesBtn.setButtonText (proc.ui.guides ? "Hide Guides (G)" : "Show Guides (G)");
        guidesBtn.setStyle (proc.ui.guides ? StyledButton::normal() : StyledButton::active());
    }

    //==============================================================================
    int layout (int width, bool compact, bool apply)
    {
        const int pad = compact ? 6 : 8;
        const int cardPadX = compact ? 8 : 10, cardPadY = compact ? 6 : 9;
        const int mt = compact ? 4 : 7, sec = compact ? 8 : 13, gapCards = compact ? 5 : 8;
        const int rowH = 22, smallH = 20, btnH = compact ? 20 : 22;
        const int waveH = compact ? 26 : 34;

        cards.clear(); seps.clear(); swatches.clear();
        int y = pad;
        const int x0 = pad + cardPadX, w = width - 2 * (pad + cardPadX);
        auto place = [apply] (juce::Component& c, juce::Rectangle<int> r) { if (apply) c.setBounds (r); };
        auto beginCard = [&] { cards.push_back ({ pad, y, width - 2 * pad, 0 }); y += cardPadY; };
        auto endCard = [&] { y += cardPadY; cards.back().setBottom (y); y += gapCards; };
        auto separator = [&] { y += mt; seps.push_back (y); y += sec - mt; };

        // right-aligned row helper
        auto rightAlign = [&] (juce::Rectangle<int>& row, juce::Component& c, int cw, int gap = 6)
        {
            place (c, row.removeFromRight (cw).withSizeKeepingCentre (cw, row.getHeight()));
            row.removeFromRight (gap);
        };

        // ===== SAMPLES =====
        beginCard();
        {
            auto row = juce::Rectangle<int> (x0, y, w, 16);
            rightAlign (row, durBadge, durBadge.getIdealWidth());
            rightAlign (row, libraryCount, libraryCount.getIdealWidth() + 4);
            place (hSamples, row.removeFromLeft (hSamples.getIdealWidth()));
            row.removeFromLeft (6);
            place (rateBadge, row.removeFromLeft (rateBadge.getIdealWidth()).withSizeKeepingCentre (rateBadge.getIdealWidth(), 16));
            y += 16 + mt;
            place (sampleCombo, { x0, y, w, rowH }); y += rowH + mt;
            row = { x0, y, w, smallH };
            rightAlign (row, deleteAllBtn, 118, 8);
            place (loadBtn, row);
            y += smallH;
        }
        separator();
        place (regionLbl, { x0, y, w, 15 }); y += 17;
        place (region, { x0, y, w, waveH }); y += waveH + 2;
        {
            auto row = juce::Rectangle<int> (x0, y, w, 13);
            place (inLbl, row.removeFromLeft (w / 3));
            place (outLbl, row.removeFromRight (w / 3));
            place (lenLbl, row);
            y += 13;
        }
        separator();
        auto toggleRow = [&] (TextItem& lbl, Badge& badge, SegmentedToggle& seg)
        {
            auto row = juce::Rectangle<int> (x0, y, w, rowH);
            rightAlign (row, seg, seg.getIdealWidth(), 0);
            place (lbl, row.removeFromLeft (lbl.getIdealWidth()));
            row.removeFromLeft (6);
            place (badge, row.removeFromLeft (badge.getIdealWidth()).withSizeKeepingCentre (badge.getIdealWidth(), 16));
            y += rowH + (compact ? 3 : 6);
        };
        toggleRow (revLbl, revBadge, revSeg);
        toggleRow (invLbl, invBadge, invSeg);
        y -= compact ? 3 : 6;
        endCard();

        // ===== LAYERS & MOVEMENT =====
        beginCard();
        place (hLayers, { x0, y, w, 16 }); y += 16 + mt;
        {
            auto row = juce::Rectangle<int> (x0, y, w, rowH);
            place (layersLbl, row.removeFromLeft (layersLbl.getIdealWidth()));
            row.removeFromLeft (6);
            place (layersCombo, row.removeFromLeft (52));
            y += rowH;
        }
        separator();
        place (hRandom, { x0, y, w, 14 }); y += 17;
        {
            const int g3 = 5, cw = (w - 2 * g3) / 3;
            place (rndWhite, { x0, y, cw, btnH });
            place (rndBlack, { x0 + cw + g3, y, cw, btnH });
            place (rndGrey,  { x0 + 2 * (cw + g3), y, w - 2 * (cw + g3), btnH });
            y += btnH + mt;
            const int cw2 = (w - 6) / 2;
            place (rndWhiteGrey, { x0, y, cw2, btnH });
            place (rndBox, { x0 + cw2 + 6, y, w - cw2 - 6, btnH });
            y += btnH + mt;
            place (rndAll, { x0, y, w, btnH });
            y += btnH;
        }
        separator();
        place (hNodes, { x0, y, w, 14 }); y += 16;
        for (int n = 0; n < 3; ++n)
        {
            auto row = juce::Rectangle<int> (x0, y, w, compact ? 19 : 22);
            rightAlign (row, axisBtn[n][1], 20, 0);
            row.removeFromRight (4);
            rightAlign (row, axisBtn[n][0], 20);
            swatches.push_back ({ row.getX(), row.getCentreY() - 5, 10, 10 });
            row.removeFromLeft (16);
            place (nodeText[n], row);
            y += row.getHeight();
        }
        separator();
        {
            auto row = juce::Rectangle<int> (x0, y, w, rowH);
            place (boxSpeedLbl, row.removeFromLeft (boxSpeedLbl.getIdealWidth() + 4));
            place (boxSpeedVal, row.removeFromRight (30));
            place (boxSpeed, row.reduced (4, 0));
            y += rowH + mt;
            // edge behaviour of the moving boxes, right under the speed that drives them
            row = juce::Rectangle<int> (x0, y, w, rowH);
            rightAlign (row, bounceSeg, bounceSeg.getIdealWidth(), 0);
            place (bounceBadge, row.removeFromLeft (bounceBadge.getIdealWidth()).withSizeKeepingCentre (bounceBadge.getIdealWidth(), 16));
            y += rowH;
        }
        endCard();

        // ===== SETTINGS =====
        beginCard();
        place (hSettings, { x0, y, w, 16 }); y += 16 + mt;
        {
            auto row = juce::Rectangle<int> (x0, y, w, rowH);
            place (sessionLbl, row.removeFromLeft (sessionLbl.getIdealWidth()));
            row.removeFromLeft (6);
            rightAlign (row, importBtn, 50);
            rightAlign (row, saveBtn, 40);
            rightAlign (row, removeBtn, 22);
            place (sessionCombo, row);
            y += rowH + 4;
            auto resetRow = juce::Rectangle<int> (x0, y, w, 20);
            rightAlign (resetRow, resetBtn, 104, 0);
            place (newBtn, resetRow.removeFromLeft (84));
            y += 20;
        }
        separator();
        {
            auto row = juce::Rectangle<int> (x0, y, w, 15);
            place (pitchVal, row.removeFromRight (110));
            place (pitchLbl, row);
            y += 17;
            place (pitchRange, { x0, y, w, 18 }); y += 20;
            row = { x0, y, w, 13 };
            place (pitchScaleL, row.removeFromLeft (w / 3));
            place (pitchScaleR, row.removeFromRight (w / 3));
            place (pitchScaleC, row);
            y += 13 + 6;
            row = { x0, y, w, rowH };
            place (gridLbl, row.removeFromLeft (gridLbl.getIdealWidth()));
            row.removeFromLeft (6);
            place (gridCombo, row.removeFromLeft (92));
            row.removeFromLeft (6);
            place (scaleCombo, row);
            y += rowH;
        }
        separator();
        {
            auto row = juce::Rectangle<int> (x0, y, w, rowH);
            rightAlign (row, bgHex, bgHex.getIdealWidth() + 2);
            rightAlign (row, bgSwatch, 28);
            place (bgLbl, row.removeFromLeft (bgLbl.getIdealWidth()));
            y += rowH;
        }
        separator();
        place (guidesBtn, { x0, y, w, btnH }); y += btnH;
        endCard();

        return y - gapCards + pad;
    }

    void paint (juce::Graphics& g) override
    {
        for (auto& c : cards)
        {
            g.setColour (juce::Colours::white);
            g.fillRoundedRectangle (c.toFloat(), 4.0f);
            g.setColour (line);
            g.drawRoundedRectangle (c.toFloat().reduced (0.5f), 4.0f, 1.0f);
        }
        const int x0 = cards.empty() ? 0 : cards.front().getX() + (cards.front().getWidth() > 0 ? 10 : 0);
        const int x1 = cards.empty() ? getWidth() : cards.front().getRight() - 10;
        g.setColour (lineSoft);
        for (int y : seps) g.fillRect (x0, y, x1 - x0, 1);
        for (size_t i = 0; i < swatches.size() && i < 3; ++i)
        {
            g.setColour (readouts::nodeColours[i]);
            g.fillRoundedRectangle (swatches[i].toFloat(), 2.0f);
            g.setColour (juce::Colour (15, 23, 42).withAlpha (0.35f));
            g.drawRoundedRectangle (swatches[i].toFloat(), 2.0f, 1.0f);
        }
    }

    bool compactMode = false;
    void resized() override { layout (getWidth(), compactMode, true); }

private:
    SlicerAudioProcessor& proc;
    Actions actions;
    bool updating = false, clearArmed = false;
    int armGeneration = 0, lastLibraryVersion = -1;
    std::tuple<double, double, SampleData*> lastRegionSig { -1.0, -1.0, nullptr };
    std::pair<int, int> lastPitchSig { 999, 999 };
    std::vector<juce::Rectangle<int>> cards, swatches;
    std::vector<int> seps;

    Heading hSamples { "Samples" }, hLayers { "Layers & Movement" }, hRandom { "Scramble" },
            hNodes { "Control Nodes & Axis Lock" }, hSettings { "Settings" };
    Badge rateBadge, durBadge, revBadge, invBadge, bounceBadge;
    TextItem libraryCount, regionLbl { lblFont() }, inLbl { mono (9.0f), muted }, lenLbl { mono (9.0f), muted, juce::Justification::centred },
             outLbl { mono (9.0f), muted, juce::Justification::centredRight }, revLbl { lblFont() }, invLbl { lblFont() },
             layersLbl { lblFont() }, boxSpeedLbl { lblFont() }, boxSpeedVal { mono (10.0f), slate700, juce::Justification::centredRight },
             sessionLbl { lblFont() }, pitchLbl { lblFont() }, pitchVal { mono (10.0f), slate700, juce::Justification::centredRight },
             pitchScaleL { mono (9.0f), muted }, pitchScaleC { mono (9.0f), muted, juce::Justification::centred },
             pitchScaleR { mono (9.0f), muted, juce::Justification::centredRight }, bgLbl { lblFont() }, bgHex,
             gridLbl { lblFont() };
    TextItem nodeText[3];
    juce::ComboBox sampleCombo, layersCombo, gridCombo, scaleCombo;
    ReselectComboBox sessionCombo;
    StyledButton loadBtn { "Load Sample(s)", StyledButton::dark(), 10.0f },
                 deleteAllBtn { "delete all samples", StyledButton::danger(), 10.0f },
                 rndWhite { "White", StyledButton::normal(), 10.0f, true },
                 rndBlack { "Black", StyledButton::normal(), 10.0f, true },
                 rndGrey { "Grey", StyledButton::normal(), 10.0f, true },
                 rndWhiteGrey { "White+Grey", StyledButton::normal(), 10.0f, true },
                 rndBox { "Layers (R)", StyledButton::normal(), 10.0f, true },
                 rndAll { "All (Layers + Control)", StyledButton::dark(), 10.0f, true },
                 saveBtn { "Save", StyledButton::dark(), 10.0f }, importBtn { "Import", StyledButton::normal(), 10.0f },
                 guidesBtn { "Hide Guides (G)", StyledButton::normal(), 10.0f };
    ConfirmButton resetBtn { "reset to default", StyledButton::danger(), 10.0f },
                  newBtn { "new session", StyledButton::normal(), 10.0f };
    StyledButton removeBtn { u8 (SLICER_TIMES), StyledButton::danger(), 12.0f };   // no confirmation: the file is kept
    StyledButton axisBtn[3][2] { { { "X", StyledButton::axis(), 9.0f, true }, { "Y", StyledButton::axis(), 9.0f, true } },
                                 { { "X", StyledButton::axis(), 9.0f, true }, { "Y", StyledButton::axis(), 9.0f, true } },
                                 { { "X", StyledButton::axis(), 9.0f, true }, { "Y", StyledButton::axis(), 9.0f, true } } };
    SegmentedToggle revSeg { "OFF", "ON", amber }, invSeg { "OFF", "ON", blue }, bounceSeg { "WARP", "BOUNCE", green };
    RegionComponent region;
    PitchRangeComponent pitchRange;
    juce::Slider boxSpeed;
    juce::AudioProcessorValueTreeState::SliderAttachment boxSpeedAttachment;
    ColourSwatch bgSwatch;
};

//==============================================================================
InspectorPanel::InspectorPanel (SlicerAudioProcessor& p, Actions a)
{
    content = std::make_unique<Content> (p, std::move (a));
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);
}

InspectorPanel::~InspectorPanel() = default;

void InspectorPanel::refresh()                                                  { content->refresh(); }
void InspectorPanel::setSessions (const juce::StringArray& n, int sel)          { content->setSessions (n, sel); }

void InspectorPanel::paint (juce::Graphics& g)
{
    g.fillAll (panel);
    g.setColour (line);
    g.fillRect (0, 0, 1, getHeight());
}

void InspectorPanel::resized()
{
    viewport.setBounds (getLocalBounds().withTrimmedLeft (1));
    content->compactMode = getHeight() < 760;
    int w = viewport.getWidth();
    int h = content->layout (w, content->compactMode, false);
    if (h > viewport.getHeight())
    {
        w -= viewport.getScrollBarThickness();
        h = content->layout (w, content->compactMode, false);
    }
    content->setSize (w, h);
    content->resized();
}
