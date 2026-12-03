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
#include "SlicerModel.h"

// Text of the White / Black / Grey node readouts (HUD pills + inspector rows).
namespace readouts
{
inline juce::String formatSigned (double v, int decimals, const juce::String& suffix = {})
{
    const double p = std::pow (10.0, decimals);
    double r = std::round (v * p) / p;
    if (std::abs (r) < 1e-12) r = 0.0;   // avoid "-0.0"
    return juce::String (r > 0 ? "+" : "") + juce::String (r, decimals) + suffix;
}

struct Node { juce::String name, value; juce::String full() const { return name + " - " + value; } };

inline std::array<Node, 3> nodes (const slicer::ModelParams& mp, bool reverse)
{
    const auto& n0 = mp.nodes[0];
    const auto& n1 = mp.nodes[1];
    const double startPct = std::min ((double) n0.x, 0.98) * 100.0;
    const double startShift = (n0.y - 0.5) * 50.0;
    const double lenPct = (0.01 + n1.x * 0.99) * 100.0;
    const double lenShift = (n1.y - 0.5) * 50.0;
    const double baseSt = slicer::baseSemitones (mp);
    const double rate = std::pow (2.0, baseSt / 12.0) * (reverse ? -1.0 : 1.0);
    const double spread = slicer::spreadStepSemitones (mp);

    return { Node { "Start",  juce::String (juce::roundToInt (startPct)) + "% (" + ui::u8 (SLICER_DELTA " ") + formatSigned (startShift, 1, "%") + ")" },
             Node { "Length", juce::String (juce::roundToInt (lenPct)) + "% (" + ui::u8 (SLICER_DELTA " ") + formatSigned (lenShift, 1, "%") + ")" },
             Node { "Pitch",  formatSigned (baseSt, 1, " st") + " (" + juce::String (rate, 2) + ui::u8 ("x " SLICER_MIDDOT " " SLICER_DELTA " ")
                                  + formatSigned (spread, 1, " st") + ")" } };
}

inline const juce::Colour nodeColours[3] = { juce::Colours::white, juce::Colours::black, juce::Colour (0xff787b86) };
} // namespace readouts
