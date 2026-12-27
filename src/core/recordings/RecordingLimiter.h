// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// no-port-check: NereusSDR-original recording peak limiter.
// Modification history (NereusSDR):
// 2026-12-22  J.J. Boyd / KG4VCF; the peak limiter in front of a recording's
//             file. AI tooling: Anthropic Claude Code.
#pragma once

#include "core/NereusCoreExport.h"

#include <array>
#include <vector>

namespace NereusSDR {

// The recordings worker's last step before the file. Audio whose peaks stay
// under the ceiling passes unchanged; a louder peak is turned down smoothly,
// starting 5 ms before it arrives, instead of being cut flat. Each channel
// has its own gain, so a loud station on the left does not turn you down on
// the right. No sample leaves above kCeiling.
//
// It holds back kLatencyFrames so it can see a peak coming. process() leaves
// those out at the start and flush() hands them over at the end, so a file
// keeps its length and its timing.
class NEREUS_CORE_EXPORT RecordingLimiter {
public:
    static constexpr float kCeiling = 0.89125094f;   // -1 dB
    static constexpr int kWindowFrames = 120;        // 5 ms at 24 kHz
    static constexpr int kLatencyFrames = kWindowFrames - 1;
    static constexpr float kReleaseFrames = 2400.0f; // 100 ms at 24 kHz

    explicit RecordingLimiter(int channels = 1) { reset(channels); }

    void reset(int channels);
    // Limits `frames` interleaved frames in place and returns how many
    // finished frames are now at the front of `audio`.
    int process(float* audio, int frames);
    // The frames still held back, into `audio` (room for kLatencyFrames).
    int flush(float* audio);

private:
    struct Channel {
        std::array<float, kWindowFrames> delay{};   // the audio
        std::array<float, kWindowFrames> need{};    // the gain each sample needs
        std::array<float, kWindowFrames> eased{};   // the averaged gains
        double easedSum = kWindowFrames;
        float held = 1.0f;
    };
    float step(Channel& channel, float sample) const;

    std::vector<Channel> m_channels;
    int m_at = 0;
    int m_withheld = kLatencyFrames;
};

}  // namespace NereusSDR
