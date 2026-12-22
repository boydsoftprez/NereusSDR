// =================================================================
// src/core/spectrum/SpectrumAvenger.cpp  (NereusSDR)
// =================================================================
//
// Ported from WDSP source:
//   third_party/wdsp/src/analyzer.c:464-554 [v2.10.3.13] —
//   verbatim port of the avenger() function.
//
// All inline comments preserved per CLAUDE.md "Inline comment
// preservation" rule.  Algorithm, switch ordering, and 10·log₁₀
// placement are byte-for-byte equivalent — translation is C++
// idiom (std::log10, namespace) and class-owned state replacing
// the upstream pointer-array parameter pattern.
//
// Original WDSP source license preserved verbatim in
// SpectrumAvenger.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-05-05 — Created in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via
//                 Anthropic Claude Code.
//   2026-08-02  J.J. Boyd / KG4VCF  Relocated from src/gui/spectrum/ to
//                                    src/core/spectrum/ for the headless
//                                    daemon build split (R1).  No logic
//                                    change.  AI-assisted transformation via
//                                    Anthropic Claude Code.
//   2026-09-21  J.J. Boyd / KG4VCF  Restore WDSP's mode-dependent
//                                    accumulator initialization after reset.
//                                    AI-assisted transformation via OpenAI Codex.
//   2026-10-12  J.J. Boyd / KG4VCF  Accepted Display call 51: derived
//                                    window depth, idempotent configuration
//                                    and changed-depth accumulator reset.
//                                    AI-assisted via OpenAI Codex.
//   2026-10-23  J.J. Boyd / KG4VCF  Track the share of the recursive
//                                    average its starting value still
//                                    holds (warmingUp), the average with
//                                    it taken out (unseededDb), and
//                                    warmAfterFrames().
//                                    AI-assisted via Anthropic Claude Code.
//   2026-11-30  J.J. Boyd / KG4VCF  startFrom(): start the average from a
//                                    frame (the rewound spectrum).
//                                    AI-assisted via Anthropic Claude Code.
// =================================================================

//=================================================================
// analyzer.c
//=================================================================
//  This file is part of a program that implements a Spectrum Analyzer
//  used in conjunction with software-defined-radio hardware.
//
//  Copyright (C) 2012, 2013, 2014, 2016, 2023, 2025 Warren Pratt, NR0V
//  Copyright (C) 2012 David McQuate, WA8YWQ - Kaiser window & Bessel function added.
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 2
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
//
//  The author can be reached by email at
//
//  warren@wpratt.com
//=================================================================

#include "SpectrumAvenger.h"

#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

// Tiny epsilon added inside log10 to avoid log(0).  Matches Thetis
// avenger() at analyzer.c:491 / 499 / 508 / 521 / 531 / 545
// [v2.10.3.13] — the upstream uses 1.0e-60 for log-domain floors.
constexpr double kLogEpsilon = 1.0e-60;

// Helper: 10·log₁₀(x + eps).  Mirrors mlog10 wrapper in WDSP comm.h.
inline double tenLog10(double x)
{
    return 10.0 * std::log10(x + kLogEpsilon);
}

// Helper: returns correction[i] if the array is non-empty, else 1.0.
// Matches Thetis cd[i] argument when no per-pixel compensation is
// desired (NereusSDR call shape — we don't implement Thetis
// sub-band-segment gain compensation).
inline double cd(const QVector<double>& correction, int i)
{
    return correction.isEmpty() ? 1.0 : correction[i];
}

}  // namespace

void SpectrumAvenger::resize(int numPixels)
{
    m_needsInitialization = true;
    if (numPixels <= 0) {
        m_avSum.clear();
        m_avBuff.clear();
        m_availFrames = 0;
        m_avInIdx = 0;
        m_avOutIdx = 0;
        m_seedShare = 1.0;
        return;
    }
    // resize() + fill() instead of assign() — QVector::assign was added in
    // Qt 6.6 but Linux CI runs on Qt 6.4 (deb12 default).  Same effect,
    // wider compatibility.
    m_avSum.resize(numPixels);
    m_avSum.fill(0.0);
    m_avBuff.resize(kMaxAverage);
    for (int j = 0; j < kMaxAverage; ++j) {
        m_avBuff[j].resize(numPixels);
        m_avBuff[j].fill(0.0);
    }
    m_availFrames = 0;
    m_avInIdx = 0;
    m_avOutIdx = 0;
    m_seedShare = 1.0;
}

void SpectrumAvenger::setNumAverage(int numFrames)
{
    const int clamped = std::max(1, std::min(numFrames, kMaxAverage));
    if (m_numAverage == clamped) {
        return;
    }
    m_numAverage = clamped;
    // NereusSDR: callers configure each incoming display row. An unchanged
    // depth must retain its ring, and a changed depth must clear the sum as
    // well as the indices so the first new row is not added to stale power.
    clear();
}

// NereusSDR display glue: accepted live HTML:1406 / call 51. The studied
// Thetis specHPSDR.cs:351–378 [v2.10.3.15] sets per-plane depth alongside
// alpha but truncates; the approved reference explicitly rounds instead.
int SpectrumAvenger::windowFramesForTimeMs(int timeMs, int fps)
{
    constexpr double kMillisecondsPerSecond = 1000.0;
    constexpr int kMinDisplayFps = 1;
    constexpr int kMinAverageTimeMs = 1; // live HTML avgFrames / avgBack input floor
    const double frames = std::round(static_cast<double>(std::max(fps, kMinDisplayFps))
        * static_cast<double>(std::max(timeMs, kMinAverageTimeMs)) / kMillisecondsPerSecond);
    return static_cast<int>(std::clamp(frames,
        static_cast<double>(kMinWindowFrames), static_cast<double>(kMaxAverage)));
}

void SpectrumAvenger::clear()
{
    // From Thetis SetDisplayAverageMode at analyzer.c:1854-1872 [v2.10.3.13]:
    // re-initialise av_sum based on the (new) av_mode.  Without knowing the
    // mode here we conservatively zero everything; SpectrumWidget calls
    // clear() right before flipping av_mode, then the next apply() seeds
    // the appropriate initial values per-mode (recursive linear starts at
    // 1.0e-12, recursive log at -160.0 dB, window mode resets indices).
    std::fill(m_avSum.begin(), m_avSum.end(), 0.0);
    m_needsInitialization = true;
    m_availFrames = 0;
    m_avInIdx = 0;
    m_avOutIdx = 0;
    m_seedShare = 1.0;
}

void SpectrumAvenger::unseededDb(double scale, QVector<float>& pixelsOut) const
{
    pixelsOut.clear();
    if (!warmingUp() || m_seedShare >= 1.0 || m_needsInitialization
        || (m_lastMode != 1 && m_lastMode != 3)) {
        return;
    }
    const double share = m_seedShare;
    const double weight = 1.0 - share;
    pixelsOut.resize(m_avSum.size());
    for (int i = 0; i < m_avSum.size(); ++i) {
        if (m_lastMode == 3) {
            pixelsOut[i] = static_cast<float>((m_avSum[i] - share * kLogRecursiveStartDb) / weight);
        } else {
            // Each term of the linear average is a power, so what is left
            // is never below zero but for round-off.
            const double power = std::max(
                (m_avSum[i] - share * kLinearRecursiveStart) / weight, 0.0);
            pixelsOut[i] = static_cast<float>(tenLog10(scale * power));
        }
    }
}

void SpectrumAvenger::startFrom(const QVector<float>& tPixels, int avMode, double scale)
{
    const int numPixels = m_avSum.size();
    if (numPixels == 0 || tPixels.size() != numPixels) {
        return;
    }
    switch (avMode) {
    case -1:
    case 1:
        for (int i = 0; i < numPixels; ++i) {
            m_avSum[i] = tPixels[i];
        }
        break;
    case 3:
        for (int i = 0; i < numPixels; ++i) {
            m_avSum[i] = tenLog10(scale * tPixels[i]);
        }
        break;
    default:
        return;   // window and none start from their first frame
    }
    m_needsInitialization = false;
    m_seedShare = 0.0;
}

bool SpectrumAvenger::warmAfterFrames(int frames, int avMode, double avBackmult, int numAverage)
{
    if (frames <= 0) {
        return false;
    }
    if (avMode == 1 || avMode == 3) {
        return std::pow(std::clamp(avBackmult, 0.0, 1.0), frames) <= kWarmSeedShare;
    }
    if (avMode == kTimeWindowMode) {
        return frames >= std::max(1, std::min(numAverage, kMaxAverage));
    }
    return true;
}

// From Thetis WDSP analyzer.c:464-554 [v2.10.3.13] — avenger() verbatim port.
// Class wraps state pointers (av_sum, av_buff, in/out indices) that the
// upstream function received as parameters.
void SpectrumAvenger::apply(const QVector<float>& tPixels,
                            int avMode,
                            double avBackmult,
                            double scale,
                            const QVector<double>& correction,
                            bool normalize,
                            double normOneHzDb,
                            QVector<float>& pixelsOut)
{
    const int num_pixels = m_avSum.size();
    if (num_pixels == 0 || tPixels.size() != num_pixels) {
        pixelsOut.clear();
        return;
    }
    if (pixelsOut.size() != num_pixels) {
        pixelsOut.resize(num_pixels);
    }

    if (m_needsInitialization) {
        // From Thetis wdsp/analyzer.c:1854-1872 [@3759d096] (v2.10.3.15).
        // SetDisplayAverageMode seeds each accumulator in its own domain.
        // The wrapper receives the mode only at apply(), after resize/clear.
        // Zero in log mode is 0 dB, which made each remote context restart
        // descend from the top of the spectrum instead of the noise floor.
        switch (avMode) {
        case 1:
            std::fill(m_avSum.begin(), m_avSum.end(), 1.0e-12);
            break;
        case 3:
            std::fill(m_avSum.begin(), m_avSum.end(), -160.0);
            break;
        default:
            break; // Other accumulators/indices were zeroed by resize/clear.
        }
        m_needsInitialization = false;
    }

    m_lastMode = avMode;
    int i;
    double factor;
    switch (avMode)
    {
    case -1:    // peak-hold
        {
            for (i = 0; i < num_pixels; i++)
            {
                if (static_cast<double>(tPixels[i]) > m_avSum[i])
                    m_avSum[i] = tPixels[i];
                pixelsOut[i] = static_cast<float>(tenLog10(scale * cd(correction, i) * m_avSum[i]));
            }
            break;
        }
    case 0:     // no averaging
    default:
        {
            for (i = 0; i < num_pixels; i++)
                pixelsOut[i] = static_cast<float>(tenLog10(scale * cd(correction, i) * tPixels[i]));
            break;
        }
    case 1:     // weighted averaging of linear data
        {
            double onem_avb = 1.0 - avBackmult;
            for (i = 0; i < num_pixels; i++)
            {
                m_avSum[i] = avBackmult * m_avSum[i] + onem_avb * tPixels[i];
                pixelsOut[i] = static_cast<float>(tenLog10(scale * cd(correction, i) * m_avSum[i]));
            }
            break;
        }
    case 2:     // window averaging of linear data
        {
            if (m_availFrames < m_numAverage)
            {
                factor = scale / static_cast<double>(++m_availFrames);
                for (i = 0; i < num_pixels; i++)
                {
                    m_avSum[i] += tPixels[i];
                    m_avBuff[m_avInIdx][i] = tPixels[i];
                    pixelsOut[i] = static_cast<float>(tenLog10(cd(correction, i) * m_avSum[i] * factor));
                }
            }
            else
            {
                factor = scale / static_cast<double>(m_availFrames);
                for (i = 0; i < num_pixels; i++)
                {
                    m_avSum[i] += tPixels[i] - m_avBuff[m_avOutIdx][i];
                    m_avBuff[m_avInIdx][i] = tPixels[i];
                    pixelsOut[i] = static_cast<float>(tenLog10(cd(correction, i) * m_avSum[i] * factor));
                }
                if (++m_avOutIdx == kMaxAverage)
                    m_avOutIdx = 0;
            }
            if (++m_avInIdx == kMaxAverage)
                m_avInIdx = 0;
            break;
        }
    case 3:     // weighted averaging of log data - looks nice, not accurate for time-varying signals
        {
            double onem_avb = 1.0 - avBackmult;
            for (i = 0; i < num_pixels; i++)
            {
                m_avSum[i] = avBackmult * m_avSum[i]
                           + onem_avb * tenLog10(scale * cd(correction, i) * tPixels[i]);
                pixelsOut[i] = static_cast<float>(m_avSum[i]);
            }
            break;
        }
    }
    if (normalize) {
        for (i = 0; i < num_pixels; i++)
            pixelsOut[i] += static_cast<float>(normOneHzDb);
    }
    // NereusSDR, not in WDSP: the recursive modes keep avBackmult of the
    // starting value each frame; the others hold none of it after a frame.
    if (avMode == 1 || avMode == 3) {
        m_seedShare *= std::clamp(avBackmult, 0.0, 1.0);
    } else {
        m_seedShare = 0.0;
    }
}

}  // namespace NereusSDR
