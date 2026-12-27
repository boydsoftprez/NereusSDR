// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// no-port-check: NereusSDR-original recording peak limiter.
// Modification history (NereusSDR):
// 2026-12-22  J.J. Boyd / KG4VCF; the peak limiter in front of a recording's
//             file. AI tooling: Anthropic Claude Code.

#include "RecordingLimiter.h"

#include <algorithm>
#include <cmath>

namespace NereusSDR {

void RecordingLimiter::reset(int channels)
{
    Channel fresh;
    fresh.need.fill(1.0f);
    fresh.eased.fill(1.0f);
    m_channels.assign(static_cast<size_t>(std::max(1, channels)), fresh);
    m_at = 0;
    m_withheld = kLatencyFrames;
}

float RecordingLimiter::step(Channel& c, float sample) const
{
    const float x = std::isfinite(sample) ? sample : 0.0f;
    const auto at = static_cast<size_t>(m_at);
    const float peak = std::fabs(x);
    c.need[at] = peak > kCeiling ? kCeiling / peak : 1.0f;

    // The lowest gain anything in the window needs, taken at once and let
    // go slowly. Averaged over one window it becomes a ramp that is down
    // by the time the peak leaves the delay line, and since every gain
    // averaged there covered that peak, never short of what it needs.
    const float lowest = *std::min_element(c.need.cbegin(), c.need.cend());
    c.held = std::min(lowest, c.held + (1.0f - c.held) / kReleaseFrames);
    c.easedSum += static_cast<double>(c.held) - static_cast<double>(c.eased[at]);
    c.eased[at] = c.held;

    c.delay[at] = x;
    const float delayed = c.delay[static_cast<size_t>((m_at + 1) % kWindowFrames)];
    const auto gain = static_cast<float>(c.easedSum / kWindowFrames);
    return std::clamp(delayed * std::min(gain, 1.0f), -kCeiling, kCeiling);
}

int RecordingLimiter::process(float* audio, int frames)
{
    const int channels = static_cast<int>(m_channels.size());
    for (int i = 0; i < frames; ++i) {
        for (int c = 0; c < channels; ++c) {
            float& sample = audio[static_cast<size_t>(i) * channels + c];
            sample = step(m_channels[static_cast<size_t>(c)], sample);
        }
        m_at = (m_at + 1) % kWindowFrames;
    }
    const int skip = std::min(m_withheld, std::max(0, frames));
    m_withheld -= skip;
    if (skip > 0) {
        std::copy(audio + static_cast<size_t>(skip) * channels, audio + static_cast<size_t>(frames) * channels, audio);
    }
    return std::max(0, frames) - skip;
}

int RecordingLimiter::flush(float* audio)
{
    std::fill_n(audio, static_cast<size_t>(kLatencyFrames) * m_channels.size(), 0.0f);
    return process(audio, kLatencyFrames);
}

}  // namespace NereusSDR
