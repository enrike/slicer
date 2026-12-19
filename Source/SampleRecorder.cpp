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


#include "SampleRecorder.h"

namespace slicer
{
using namespace juce;

SampleRecorder::SampleRecorder() { writerThread.startThread(); }

SampleRecorder::~SampleRecorder()
{
    stop();
    writerThread.stopThread (2000);
}

void SampleRecorder::prepare (double sr, int maxBlock)
{
    sampleRate = sr > 0 ? sr : 44100.0;
    const int cap = std::max (maxBlock, 8192);
    inScratch.setSize (2, cap, false, true, false);
    srcScratch.setSize (2, cap, false, true, false);
    // ~10 ms kept while waiting for the threshold, so the attack that crosses it is not cut
    preRoll.setSize (2, std::max (64, (int) (sampleRate.load() * 0.01)), false, true, false);
    preRoll.clear();
    preRollPos = preRollLen = 0;
    inputFrames = 0;
}

bool SampleRecorder::sourceIsStereo (RecSource s) const
{
    return s == RecSource::Output || s == RecSource::InputPlusOutput
        || (s == RecSource::Input12 && inputsAvailable.load() != 1);
}

void SampleRecorder::captureInput (const AudioBuffer<float>& buffer, int numIn, int n)
{
    numIn = jlimit (0, 2, std::min (numIn, buffer.getNumChannels()));
    inputsAvailable.store (numIn, std::memory_order_relaxed);
    inputFrames = numIn > 0 ? std::min (n, inScratch.getNumSamples()) : 0;
    for (int ch = 0; ch < numIn; ++ch) inScratch.copyFrom (ch, 0, buffer, ch, 0, inputFrames);
}

void SampleRecorder::process (const float* outL, const float* outR, int n)
{
    if (outR == nullptr) outR = outL;
    const int cap = srcScratch.getNumSamples();
    if (cap <= 0 || n <= 0) return;   // prepare() not called yet
    const int numIn = inputsAvailable.load (std::memory_order_relaxed);
    const int st = state.load (std::memory_order_acquire);
    const auto src = (RecSource) (st == (int) State::Idle ? source.load (std::memory_order_relaxed)
                                                           : recSource.load (std::memory_order_relaxed));
    const bool stereo = st == (int) State::Idle ? sourceIsStereo (src) : recChannels.load() == 2;
    const float* in0 = inScratch.getReadPointer (0);
    const float* in1 = inScratch.getReadPointer (numIn >= 2 ? 1 : 0);

    for (int off = 0; off < n; off += cap)
    {
        const int m = std::min (cap, n - off);
        float* s0 = srcScratch.getWritePointer (0);
        float* s1 = srcScratch.getWritePointer (1);
        float p0 = 0, p1 = 0;
        for (int i = 0; i < m; ++i)
        {
            const int k = off + i;
            const bool hasIn = numIn > 0 && k < inputFrames;
            const float a = hasIn ? in0[k] : 0.0f;
            const float b = hasIn ? in1[k] : 0.0f;
            float l = 0, r = 0;
            switch (src)
            {
                case RecSource::Input1:          l = r = a; break;
                case RecSource::Input2:          l = r = (numIn >= 2 ? b : 0.0f); break;
                case RecSource::Input12:         l = a; r = b; break;
                case RecSource::Output:          l = outL[k]; r = outR[k]; break;
                case RecSource::InputPlusOutput: l = a + outL[k]; r = b + outR[k]; break;
            }
            s0[i] = l; s1[i] = r;
            p0 = std::max (p0, std::abs (l));
            p1 = std::max (p1, std::abs (r));
        }
        if (! stereo) p1 = p0;
        if (p0 > peakL.load (std::memory_order_relaxed)) peakL.store (p0, std::memory_order_relaxed);
        if (p1 > peakR.load (std::memory_order_relaxed)) peakR.store (p1, std::memory_order_relaxed);

        const int now = state.load (std::memory_order_acquire);
        if (now == (int) State::Recording)
        {
            const float* chans[2] = { s0, s1 };
            write (chans, m);
        }
        else if (now == (int) State::Waiting)
        {
            const float thr = Decibels::decibelsToGain (thresholdDb.load (std::memory_order_relaxed));
            const int P = preRoll.getNumSamples();
            int startAt = -1;
            for (int i = 0; i < m; ++i)
            {
                if (std::max (std::abs (s0[i]), stereo ? std::abs (s1[i]) : 0.0f) >= thr) { startAt = i; break; }
                preRoll.setSample (0, preRollPos, s0[i]);
                preRoll.setSample (1, preRollPos, s1[i]);
                preRollPos = (preRollPos + 1) % P;
                preRollLen = std::min (P, preRollLen + 1);
            }
            if (startAt >= 0)
            {
                // the pre-roll in order (oldest first), then the block from the crossing
                const int first = preRollLen < P ? 0 : preRollPos;
                const int len1 = preRollLen < P ? preRollLen : P - preRollPos;
                const float* a1[2] = { preRoll.getReadPointer (0, first), preRoll.getReadPointer (1, first) };
                if (len1 > 0) write (a1, len1);
                if (preRollLen == P && preRollPos > 0)
                {
                    const float* a2[2] = { preRoll.getReadPointer (0), preRoll.getReadPointer (1) };
                    write (a2, preRollPos);
                }
                const float* rest[2] = { s0 + startAt, s1 + startAt };
                write (rest, m - startAt);
                state.store ((int) State::Recording, std::memory_order_release);
            }
        }
    }
}

void SampleRecorder::write (const float* const* chans, int n)
{
    if (n <= 0 || full.load (std::memory_order_relaxed)) return;
    const SpinLock::ScopedTryLockType lock (writerLock);
    if (! lock.isLocked() || writer == nullptr) return;
    // stop exactly at the limit
    const auto maxFrames = (int64) (kRecMaxSeconds * sampleRate.load (std::memory_order_relaxed));
    const int m = (int) std::min<int64> (n, maxFrames - framesWritten.load (std::memory_order_relaxed));
    if (m > 0 && writer->write (chans, m)) framesWritten.fetch_add (m, std::memory_order_relaxed);
    if (framesWritten.load (std::memory_order_relaxed) >= maxFrames) full.store (true, std::memory_order_relaxed);
}

void SampleRecorder::takePeaks (float& l, float& r)
{
    l = peakL.exchange (0.0f);
    r = peakR.exchange (0.0f);
}

bool SampleRecorder::start (const File& file, String& error)
{
    stop();
    if (! file.getParentDirectory().createDirectory()) { error = "Cannot create " + file.getParentDirectory().getFullPathName(); return false; }
    std::unique_ptr<OutputStream> stream = std::make_unique<FileOutputStream> (file);
    if (static_cast<FileOutputStream*> (stream.get())->failedToOpen()) { error = "Cannot write " + file.getFullPathName(); return false; }
    const auto src = (RecSource) jlimit (0, kNumRecSources - 1, source.load());
    const int nch = sourceIsStereo (src) ? 2 : 1;
    // 32-bit float: Slicer's output can go above 0 dBFS (master up to +6 dB), nothing is clipped
    WavAudioFormat wav;
    auto w = wav.createWriterFor (stream, AudioFormatWriterOptions{}
                                              .withSampleRate (sampleRate.load())
                                              .withNumChannels (nch)
                                              .withBitsPerSample (32)
                                              .withSampleFormat (AudioFormatWriterOptions::SampleFormat::floatingPoint));
    if (w == nullptr) { error = "Cannot create the WAV writer"; return false; }
    auto tw = std::make_unique<AudioFormatWriter::ThreadedWriter> (w.release(), writerThread, 65536);
    {
        const SpinLock::ScopedLockType lock (writerLock);
        writer = std::move (tw);
    }
    currentFile = file;
    framesWritten = 0;
    full = false;
    recSource = (int) src;
    recChannels = nch;
    preRollPos = preRollLen = 0;   // the audio thread only touches these while Waiting, which starts below
    const bool waitForSignal = thresholdDb.load() > kRecThresholdOff + 0.5f;
    state.store ((int) (waitForSignal ? State::Waiting : State::Recording), std::memory_order_release);
    return true;
}

File SampleRecorder::stop()
{
    state.store ((int) State::Idle, std::memory_order_release);
    std::unique_ptr<AudioFormatWriter::ThreadedWriter> old;
    {
        const SpinLock::ScopedLockType lock (writerLock);
        old = std::move (writer);
    }
    if (old == nullptr) return {};
    old.reset();   // flushes and closes the file
    auto f = currentFile;
    currentFile = File();
    if (framesWritten.load() < 2) { f.deleteFile(); return {}; }
    return f;
}

} // namespace slicer
