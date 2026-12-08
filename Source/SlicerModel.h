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

// Pure, allocation-free model maths shared by the audio thread and the UI.
// 1:1 port of the JavaScript helpers in slicer.html (sl, getRate, normYToSemitones, ...).

#include <algorithm>
#include <climits>
#include <cmath>

namespace slicer
{
constexpr int    kMinLayers  = 1;
constexpr int    kMaxLayers  = 8;
constexpr double kMinClipSpan = 0.01;

template <typename T> inline T clampv (T v, T lo, T hi) { return std::min (hi, std::max (lo, v)); }
inline double wrap01 (double v)                          { return std::fmod (std::fmod (v, 1.0) + 1.0, 1.0); }

struct NodePos { float x = 0.5f, y = 0.5f; };

/** What the Grey node (and every layer's pitch) sticks to. */
enum class PitchGrid { Off = 0, Cents = 1, Scale = 2, Harmonic = 3 };

/** Same scales (ids, names, steps) as SonicPen, without its "Free" entry (that is PitchGrid::Off). */
struct ScaleDef { const char* id; const char* name; int steps[12]; int count; };
inline constexpr ScaleDef kScales[] = {
    { "chromatic", "Chromatic",        { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, 12 },
    { "major",     "Major",            { 0, 2, 4, 5, 7, 9, 11 }, 7 },
    { "minor",     "Minor",            { 0, 2, 3, 5, 7, 8, 10 }, 7 },
    { "dorian",    "Dorian",           { 0, 2, 3, 5, 7, 9, 10 }, 7 },
    { "lydian",    "Lydian",           { 0, 2, 4, 6, 7, 9, 11 }, 7 },
    { "penta",     "Pentatonic",       { 0, 2, 4, 7, 9 }, 5 },
    { "minpenta",  "Minor pentatonic", { 0, 3, 5, 7, 10 }, 5 },
    { "hirajoshi", "Hirajoshi",        { 0, 2, 3, 7, 8 }, 5 },
    { "whole",     "Whole tone",       { 0, 2, 4, 6, 8, 10 }, 6 },
};
constexpr int kNumScales   = (int) (sizeof (kScales) / sizeof (kScales[0]));
constexpr int kDefaultScale = 6;    // Minor pentatonic, as in SonicPen
constexpr int kMaxHarmonic  = 64;   // 6 octaves above the lowest pitch: the widest range (-36..+36)

/** Snapshot of everything the slice/pitch maths depends on. */
struct ModelParams
{
    NodePos nodes[3];          // 0 = White (start), 1 = Black (length), 2 = Grey (rate / spread)
    double clipStart = 0.0, clipEnd = 1.0;
    double pitchB = -12.0;     // semitones at the bottom edge
    double pitchT =  12.0;     // semitones at the top edge
    bool   micro  = true;      // false -> rates are quantised to whole semitones
    PitchGrid grid = PitchGrid::Off;
    int    scale  = kDefaultScale;   // index in kScales
};

struct Slice { double st, L, uStart, uLen; };

inline void clipBounds (const ModelParams& p, double& c0, double& c1)
{
    c0 = clampv (p.clipStart, 0.0, 1.0 - kMinClipSpan);
    c1 = clampv (p.clipEnd, c0 + kMinClipSpan, 1.0);
}

inline double clipFracToFileFrac (const ModelParams& p, double u)
{
    double c0, c1; clipBounds (p, c0, c1);
    return c0 + (c1 - c0) * clampv (u, 0.0, 1.0);
}

/** Slice of layer i: start/length in file fraction (st, L) and in canvas fraction (uStart, uLen). */
inline Slice computeSlice (const ModelParams& p, int i)
{
    const auto& nStart = p.nodes[0];
    const auto& nLen   = p.nodes[1];
    const double startShift = (nStart.y - 0.5) * 0.5;
    const double uStart     = std::min (wrap01 (nStart.x + i * startShift), 0.98);
    const double lenShift   = (nLen.y - 0.5) * 0.5;
    const double baseLen    = 0.01 + nLen.x * 0.99;
    const double uLen       = std::min (clampv (baseLen + i * lenShift, 0.01, 1.0), 1.0 - uStart);
    const double st         = clipFracToFileFrac (p, uStart);
    const double endFile    = clipFracToFileFrac (p, uStart + uLen);
    return { st, std::max (1e-4, endFile - st), uStart, uLen };
}

inline void semitoneBounds (const ModelParams& p, double& minSt, double& maxSt, double& span)
{
    minSt = std::min (p.pitchB, p.pitchT);
    maxSt = std::max (p.pitchB, p.pitchT);
    span  = std::max (1e-6, maxSt - minSt);
}

/** Centre (y = 0.5) is 0 st; top edge = pitchT, bottom edge = pitchB. */
inline double normYToSemitones (const ModelParams& p, double ny)
{
    if (ny <= 0.5) return ((0.5 - ny) / 0.5) * p.pitchT;
    return ((ny - 0.5) / 0.5) * p.pitchB;
}

inline double semitonesToNormY (const ModelParams& p, double st)
{
    if (std::abs (st) < 1e-6) return 0.5;
    if (st > 0)
    {
        if (p.pitchT <= 0) return 0.5;
        return clampv (0.5 - 0.5 * (st / p.pitchT), 0.0, 0.5);
    }
    if (p.pitchB >= 0) return 0.5;
    return clampv (0.5 + 0.5 * (st / p.pitchB), 0.5, 1.0);
}

inline bool inScale (int st, int scale)
{
    const auto& sc = kScales[clampv (scale, 0, kNumScales - 1)];
    const int pc = ((st % 12) + 12) % 12;              // the root is the sample's own pitch (0 st)
    for (int k = 0; k < sc.count; ++k)
        if (sc.steps[k] == pc) return true;
    return false;
}

/** Nearest scale note (as SonicPen's snap): on a tie, the one closer to the real value. */
inline int snapToScale (double st, int scale)
{
    const int r = (int) std::round (st);
    for (int k = 0; k < 12; ++k)
    {
        int best = INT_MIN;
        for (int c : { r + k, r - k })
            if (inScale (c, scale) && (best == INT_MIN || std::abs (c - st) < std::abs (best - st))) best = c;
        if (best != INT_MIN) return best;
    }
    return r;
}

/** Semitones of harmonic h (1, 2, 3...) of the lowest pitch of the range, as SonicPen's
    "Harmonic series of the lowest note". */
inline double harmonicSemitones (const ModelParams& p, int h) { return std::min (p.pitchB, p.pitchT) + 12.0 * std::log2 ((double) h); }

/** Highest harmonic that fits in the pitch range (72 st -> 64). */
inline int harmonicCount (const ModelParams& p)
{
    int h = 1;
    while (h < kMaxHarmonic && harmonicSemitones (p, h + 1) <= std::max (p.pitchB, p.pitchT) + 1e-6) ++h;
    return h;
}

inline double snapToHarmonic (const ModelParams& p, double st)
{
    double best = harmonicSemitones (p, 1);
    for (int h = 2, n = harmonicCount (p); h <= n; ++h)
        if (std::abs (harmonicSemitones (p, h) - st) < std::abs (best - st)) best = harmonicSemitones (p, h);
    return best;
}

/** Scale / Harmonic grids quantise every pitch that sounds; Off and Cents leave it as it is. */
inline double quantisePitch (const ModelParams& p, double st)
{
    if (p.grid == PitchGrid::Scale)    return snapToScale (st, p.scale);
    if (p.grid == PitchGrid::Harmonic) return snapToHarmonic (p, st);
    return p.micro ? st : std::round (st);
}

inline double layerSemitones (const ModelParams& p, int i)
{
    return quantisePitch (p, normYToSemitones (p, p.nodes[2].y) + i * ((p.nodes[2].x - 0.5) * 12.0));
}

inline double baseSemitones (const ModelParams& p) { return layerSemitones (p, 0); }

inline double spreadStepSemitones (const ModelParams& p) { return (p.nodes[2].x - 0.5) * 12.0; }

inline double getRate (const ModelParams& p, int i = 0) { return std::pow (2.0, layerSemitones (p, i) / 12.0); }

inline double centStepSemitones (const ModelParams& p, double canvasHeight)
{
    double mn, mx, span; semitoneBounds (p, mn, mx, span);
    const double pxPerSemitone = (canvasHeight > 0 ? canvasHeight : 400.0) / span;
    return pxPerSemitone >= 70.0 ? 0.1 : 0.25;
}

/** Where the Grey node sticks vertically for the current grid (Off: where it is dropped). */
inline double snapGreyNodeY (const ModelParams& p, double ny, double canvasHeight)
{
    const double st = normYToSemitones (p, ny);
    switch (p.grid)
    {
        case PitchGrid::Cents:    { const double step = centStepSemitones (p, canvasHeight);
                                    return semitonesToNormY (p, std::round (st / step) * step); }
        case PitchGrid::Scale:    return semitonesToNormY (p, snapToScale (st, p.scale));
        case PitchGrid::Harmonic: return semitonesToNormY (p, snapToHarmonic (p, st));
        case PitchGrid::Off:      break;
    }
    return ny;
}

/** Layer volume from the vertical position of its box (top = loud). */
inline double layerGain (double boxY, bool muted) { return muted ? 0.0 : std::pow (1.0 - boxY, 1.5) * 0.45; }

/** One axis of automatic box motion: BOUNCE reflects at the edges, WARP wraps around. */
inline void stepAxis (float& pos, float& vel, double delta, bool bounce)
{
    const double next = pos + delta;
    if (bounce)
    {
        if (next < 0.0) { pos = (float) clampv (-next, 0.0, 1.0);      vel =  std::abs (vel); return; }
        if (next > 1.0) { pos = (float) clampv (2.0 - next, 0.0, 1.0); vel = -std::abs (vel); return; }
        pos = (float) next; return;
    }
    pos = (float) wrap01 (next);
}

inline float dbToGain (float db) { return db <= -60.0f ? 0.0f : std::pow (10.0f, db / 20.0f); }
inline float gainToDb (float g)  { return g <= 1e-4f ? -60.0f : clampv (20.0f * std::log10 (g), -60.0f, 6.0f); }
} // namespace slicer
