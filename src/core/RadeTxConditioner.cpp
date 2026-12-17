// SPDX-License-Identifier: GPL-3.0-or-later
// src/core/RadeTxConditioner.cpp (NereusSDR)
// Ported from freedv-gui's audio pipeline, now freedv-backend
// src/pipeline/AgcStep.cpp [@8fbef7e], BSD 2-Clause License.
// Copyright (c) 2026, Mooneer Salem (freedv-backend LICENSE).
// Modification history (NereusSDR):
//   2026-12-17 — J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   Adapt the leveler and limiter to our 48 kHz mono float mic stream.
//   No learned gain from another mic. No RNNoise assumption or startup
//   ramp from a saved gain. Measure K-weighted energy in fixed storage.
//
// --- From AgcStep.cpp ---
//=========================================================================
// Name:            AgcStep.cpp
// Purpose:         Describes a loudness leveler + look-ahead peak limiter
//                  step in the audio pipeline.
//
// Authors:         Claude Code (for Barry Jackson, G4MKT), based on design
//                  suggestions from g4dya (Richard) on PR #1472
// License:
//
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions
// are met:
//
// - Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//
// - Redistributions in binary form must reproduce the above copyright
// notice, this list of conditions and the following disclaimer in the
// documentation and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
// OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
// EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
// PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
// LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
// NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
// SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//
//=========================================================================

#include "core/RadeTxConditioner.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace NereusSDR {
namespace {

// From freedv-backend src/pipeline/AgcStep.cpp:44-89 [@8fbef7e]
// ---- Leveler ----

constexpr float kLevelerGainLimitDb = 12.0f; // symmetric +/-12dB

// Smoothing time constant for current gain moving toward target gain.
// Symmetric (same rise and fall). 4s rather than 2s halves phrase-to-phrase
// gain wander in speech.
constexpr float kLevelerTimeConstantSec = 4.0f;

// PI controller. The measured loudness already includes the gain being
// applied, so a proportional term on its own settles short of the required
// correction; the integral term removes that remaining error so the output
// converges on the target. Kp is below 1 so that each 400ms momentary
// reading moves the gain less; the integral term does the steady work.
constexpr float kLevelerKp = 0.5f;
constexpr float kLevelerIntegralTimeConstantSec = 4.0f;

// "Decisive fader". The settings above move the gain slowly so that
// it doesn't ride every phrase, but that also made a big change (moving
// closer to or further from the microphone, a loud passage) take ~14s to
// correct. While the error, averaged over FAST_ERROR_AVERAGE_SEC, is more
// than FAST_ERROR_DB off target in either direction, the integral term
// accumulates FAST_INTEGRAL_BOOST times faster and the gain smoothing uses
// FAST_TIME_CONSTANT_SEC. A phrase tail is too short to build up that
// average (a stretched 3s tail didn't trigger it offline), and ordinary
// phrase-to-phrase changes stay below the threshold.
constexpr float kFastErrorDb = 4.0f;
constexpr float kFastErrorAverageSec = 2.0f;
constexpr float kFastIntegralBoost = 4.0f;
constexpr float kFastTimeConstantSec = 1.0f;

// An input level at or below this is treated as a pause in speech and gain
// is held. The RNNoise-on/off values are kept separate so they can be tuned
// independently; measured room noise with RNNoise off (~-34 LUFS) keeps the
// off value at -33 for now.
//
// The test is on the INPUT level (the output loudness minus the gain being
// applied), not the output. On the output, a low gain after a loud
// passage made normal speech read below -33 and count as a pause, so the
// gain stayed trapped low. On the input, -33 counted soft speech from a
// quieter microphone as pause and settled ~1dB low; -36 is accurate and
// still well above room noise with RNNoise on (~-40 before RNNoise). With
// RNNoise off the room noise reaches the leveler, so that stays at -33
// until it's measured.
constexpr float kSilenceThresholdLufsRnnoiseOff = -33.0f;

// From freedv-backend src/pipeline/AgcStep.cpp:104-119 [@8fbef7e]
// ---- Limiter ----

// Knee: ceiling just below full scale (similar to the -1 to -2dBFS limiter
// level used previously), high ratio, narrow but still soft knee.
constexpr float kLimiterThresholdDb = -1.5f;
constexpr float kLimiterRatio = 20.0f;
constexpr float kLimiterKneeWidthDb = 2.0f;

// Look-ahead window. Gain reduction ramps in over this time ahead of each
// peak, so the gain is fully down when the peak reaches the output. 4ms
// is just over one period of the lowest voice frequencies (~300Hz =
// 3.3ms): a gain change within a single cycle would amplitude-modulate the
// waveform and generate harmonics, much like clipping. Adds this much
// fixed latency to TX audio, negligible next to RADE's own latency.
constexpr float kLookaheadTimeSec = 0.004f;
constexpr float kReleaseTimeSec = 0.25f;

// From freedv-backend src/pipeline/AgcStep.cpp:129-138 [@8fbef7e]
constexpr float kInvalidLoudnessLufs = -100.0f;

// libebur128's momentary loudness re-sums its whole 400ms window on every
// call, so asking for it on every 10ms chunk costs far more than the chunk
// itself (as found for the previous AgcStep, which asked every 5th block).
// The leveler's time constants are seconds, so a reading every 50ms is
// just as good; the chunks in between use the last one.
constexpr int kLoudnessUpdateIntervalChunks = 5;

constexpr int kTenMsDivider = 100;

// Use the GUI's mic target, which overrides the backend constructor default.
// See freedv-gui src/config/FilterConfiguration.cpp:36 and
// src/pipeline/TxRxThread.cpp:238-245 [@810f8ae].
constexpr float kTargetLufs = -26.0f;
constexpr int kChunk = RadeTxConditioner::kSampleRate / kTenMsDivider;
constexpr int kInterval = kChunk * kLoudnessUpdateIntervalChunks;
static_assert(RadeTxConditioner::kLookaheadSamples + 1 ==
              int(RadeTxConditioner::kSampleRate * kLookaheadTimeSec));

// From freedv-backend src/pipeline/AgcStep.cpp:142-164 [@8fbef7e]
// Standard soft-knee compressor curve (Giannoulis, Massberg & Reiss,
// "Digital Dynamic Range Compressor Design", JAES 2012). Returns the
// output level (dB) for a given input level (dB).
float softKneeGainDb(float levelDb, float thresholdDb, float ratio, float kneeWidthDb)
{
    float overshoot = levelDb - thresholdDb;
    if (2.0f * overshoot < -kneeWidthDb)
    {
        // Below the knee -- no change.
        return levelDb;
    }
    else if (2.0f * std::fabs(overshoot) <= kneeWidthDb)
    {
        // Inside the knee -- quadratic transition.
        float kneeTerm = overshoot + kneeWidthDb / 2.0f;
        return levelDb + (1.0f / ratio - 1.0f) * (kneeTerm * kneeTerm) / (2.0f * kneeWidthDb);
    }
    else
    {
        // Above the knee -- straight-line compression at the given ratio.
        return thresholdDb + overshoot / ratio;
    }
}

} // namespace

RadeTxConditioner::RadeTxConditioner() noexcept
{
    // From freedv-backend src/pipeline/AgcStep.cpp:187-200,247-250 [@8fbef7e]
    // One-pole release coefficient: alpha = 1 - exp(-dt/tau), dt = 1 sample.
    m_releaseAlpha = 1.0f - std::exp(-1.0f / (kSampleRate * kReleaseTimeSec));
    // Below the knee no gain is needed, so the level only has to be worked
    // out in dB (log10f, per sample) for samples above it.
    m_kneeStart = std::pow(10.0f, (kLimiterThresholdDb - kLimiterKneeWidthDb / 2.0f) / 20.0f);
    reset();
}

void RadeTxConditioner::reset() noexcept
{
    m_shelf = {};
    m_highPass = {};
    m_energy.fill(0);
    m_interval = m_samples = 0;
    m_loudness = kInvalidLoudnessLufs;
    m_gainDb = m_integral = m_averageError = 0;
    m_scale = 1;
    m_envelope.fill(1);
    m_delay.fill(0);
    m_sum = kWindow;
    m_released = 1;
    m_index = 0;
    m_head = m_count = m_averagePos = m_delayPos = 0;
}

void RadeTxConditioner::measure(float sample) noexcept
{
    // ITU-R BS.1770-5, Annex 1, Fig. 3, Tables 1-2 and equations 1-2.
    // Two transposed direct-form II sections at 48 kHz. Mono weight 1.
    // https://www.itu.int/rec/R-REC-BS.1770-5-202311-I/en
    const double x = sample;
    const double shelf = 1.53512485958697 * x + m_shelf.z1;
    m_shelf.z1 = -2.69169618940638 * x + 1.69065929318241 * shelf + m_shelf.z2;
    m_shelf.z2 = 1.19839281085285 * x - 0.73248077421585 * shelf;
    const double weighted = shelf + m_highPass.z1;
    m_highPass.z1 = -2.0 * shelf + 1.99004745483398 * weighted + m_highPass.z2;
    m_highPass.z2 = shelf - 0.99007225036621 * weighted;
    m_energy[m_interval] += weighted * weighted;
    if (++m_samples != kInterval) {
        return;
    }

    // From freedv-backend src/pipeline/AgcStep.cpp:406-417 [@8fbef7e]
    // ---- Output loudness, for the next chunk's leveler feedback ----
    // -100 on silence/no reading rather than leaving a stale value in
    // place, so the leveler holds its gain.
    const double sum = std::accumulate(m_energy.begin(), m_energy.end(), 0.0);
    const double meanSquare = sum / (kInterval * m_energy.size());
    m_loudness = meanSquare > 0
            ? std::max(kInvalidLoudnessLufs, float(-0.691 + 10.0 * std::log10(meanSquare)))
            : kInvalidLoudnessLufs;
    m_samples = 0;
    m_interval = (m_interval + 1) % int(m_energy.size());
    m_energy[m_interval] = 0;
}

// From freedv-backend src/pipeline/AgcStep.cpp:266-274,304-329 [@8fbef7e]
void RadeTxConditioner::updateGain() noexcept
{
    // ---- Leveler ----
    // Step 1: output loudness measured at the end of the previous
    // chunk. At or below the silence threshold means a pause in speech
    // (or no reading yet).
    // Input level = output loudness minus the gain (see the thresholds).
    if (m_loudness - m_gainDb <= kSilenceThresholdLufsRnnoiseOff) {
        return;
    }

    // Step 2: PI controller target gain (see LEVELER_KP above).
    constexpr float kSeconds = 1.0f / kTenMsDivider;
    const float error = kTargetLufs - m_loudness;
    // Anti-windup: limit the integral term's contribution to the
    // gain range, so a long loud or quiet stretch can't build up
    // an excess that takes a long time to unwind.
    // Averaged error, for the fast mode (see FAST_ERROR_DB).
    m_averageError += (error - m_averageError) * (kSeconds / kFastErrorAverageSec);
    const bool fast = std::abs(m_averageError) > kFastErrorDb;
    constexpr float kMaxIntegral = kLevelerGainLimitDb * kLevelerIntegralTimeConstantSec;
    m_integral = std::clamp(m_integral + error * kSeconds * (fast ? kFastIntegralBoost : 1.0f),
                            -kMaxIntegral, kMaxIntegral);
    const float target = std::clamp(kLevelerKp * error + m_integral / kLevelerIntegralTimeConstantSec,
                                    -kLevelerGainLimitDb, kLevelerGainLimitDb);

    // Step 3: move current gain a fraction of the way toward target
    // each chunk (first-order smoothing), rather than a fixed dB/sec
    // step. Held during pauses.
    const float smoothing = fast ? kFastTimeConstantSec : kLevelerTimeConstantSec;
    m_gainDb += ((target - m_gainDb) / smoothing) * kSeconds;
    m_scale = std::pow(10.0f, m_gainDb / 20.0f);
}

// From freedv-backend src/pipeline/AgcStep.cpp:220-243 [@8fbef7e]
float RadeTxConditioner::holdGain(float value) noexcept
{
    // Monotonic queue: values increase from front to back, so the front is
    // the minimum of the current window. Each entry is pushed and popped at
    // most once, so this is O(1) amortized per sample.
    if (m_count > 0 && m_peaks[m_head].index <= m_index - kWindow) {
        m_head = (m_head + 1) % kWindow;
        --m_count;
    }
    while (m_count > 0 && m_peaks[(m_head + m_count - 1) % kWindow].gain >= value) {
        --m_count;
    }
    m_peaks[(m_head + m_count) % kWindow] = {value, m_index++};
    ++m_count;
    return m_peaks[m_head].gain;
}

// From freedv-backend src/pipeline/AgcStep.cpp:354-399 [@8fbef7e]
float RadeTxConditioner::limit(float sample) noexcept
{
    // Step 5: gain this sample needs, from the static soft-knee curve.
    float required = 1.0f;
    const float peak = std::abs(sample);
    if (peak > m_kneeStart) {
        const float db = 20.0f * std::log10(peak);
        const float out = softKneeGainDb(db, kLimiterThresholdDb, kLimiterRatio, kLimiterKneeWidthDb);
        required = std::pow(10.0f, (out - db) / 20.0f);
    }
    // Step 6: lowest required gain over the look-ahead window, so a
    // peak is accounted for for the whole time it spends in the
    // delay line.
    const float held = holdGain(required);

    // Step 7: release. Follow reductions immediately (the ramp comes
    // from step 8), recover slowly toward unity.
    m_released = held < m_released ? held : m_released + (held - m_released) * m_releaseAlpha;

    // Step 8: moving average over the same window length, giving a
    // smooth ramp into each reduction. With the delay below being
    // one sample shorter than the window, every value averaged for
    // an output sample includes that sample in its hold window, so
    // the applied gain is never more than the sample requires.
    m_sum += double(m_released) - std::exchange(m_envelope[m_averagePos], m_released);
    m_averagePos = (m_averagePos + 1) % kWindow;
    const float gain = std::clamp(float(m_sum / kWindow), 0.0f, 1.0f);

    // Step 9: delay line (windowLength_ - 1 samples) -- read the
    // oldest sample, then overwrite that slot with the newest.
    const float delayed = std::exchange(m_delay[m_delayPos], sample);
    m_delayPos = (m_delayPos + 1) % kLookaheadSamples;

    // Step 10: apply gain. The int16 saturation in the conversion
    // remains only as a last-resort backstop.
    // The Nereus mic gain stage can exceed the upstream int16 input range.
    // Bound the float result as well, before the downstream resampler.
    return std::clamp(delayed * gain, -1.0f, 1.0f);
}

void RadeTxConditioner::process(float* mono48k, int count, bool leveler, bool limiter) noexcept
{
    if (!mono48k || count <= 0) {
        return;
    }
    if (leveler != m_leveler || limiter != m_limiter) {
        reset();
        m_leveler = leveler;
        m_limiter = limiter;
    }
    if (!leveler && !limiter) {
        return;
    }
    for (int i = 0; i < count; ++i) {
        const float input = mono48k[i] * m_scale;
        const float sample = std::isfinite(input) ? input : 0.0f;
        mono48k[i] = limiter ? limit(sample) : sample;
        measure(mono48k[i]);
        if (leveler && m_samples % kChunk == 0) {
            updateGain();
        }
    }
}

} // namespace NereusSDR
