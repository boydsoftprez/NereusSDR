// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// Independently implemented from the NereusSDR 48 kHz worker interface.
// no-port-check: original fixed-storage streaming interface.
// Modification history (NereusSDR):
//   2026-12-17 — J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#pragma once

#include <array>
#include <cstdint>

namespace NereusSDR {

// One instance per mic stream, confined to its worker. No saved state.
// Call reset at mic or over boundaries. Pass zeroes to drain the limiter
// before ending an over when the source does not already supply a tail.
class RadeTxConditioner {
public:
    static constexpr int kSampleRate = 48000;
    static constexpr int kLookaheadSamples = kSampleRate * 4 / 1000 - 1;

    RadeTxConditioner() noexcept;
    void reset() noexcept;
    void process(float* mono48k, int count, bool leveler, bool limiter) noexcept;
    float gainDb() const noexcept { return m_gainDb; }
    float loudnessLufs() const noexcept { return m_loudness; }

private:
    static constexpr int kWindow = kLookaheadSamples + 1;
    struct Peak {
        float gain;
        std::int64_t index;
    };
    struct Biquad {
        double z1 = 0;
        double z2 = 0;
    };

    void measure(float sample) noexcept;
    void updateGain() noexcept;
    float holdGain(float value) noexcept;
    float limit(float sample) noexcept;

    // 400 ms momentary measurement in eight 50 ms intervals.
    Biquad m_shelf;
    Biquad m_highPass;
    std::array<double, 8> m_energy{};
    int m_interval = 0;
    int m_samples = 0;
    float m_loudness = 0;
    float m_gainDb = 0;
    float m_scale = 1;
    float m_averageError = 0;
    float m_integral = 0;

    std::array<Peak, kWindow> m_peaks{};
    std::array<float, kWindow> m_envelope{};
    std::array<float, kLookaheadSamples> m_delay{};
    double m_sum = 0;
    float m_released = 1;
    float m_releaseAlpha = 0;
    float m_kneeStart = 0;
    std::int64_t m_index = 0;
    int m_head = 0;
    int m_count = 0;
    int m_averagePos = 0;
    int m_delayPos = 0;
    bool m_leveler = false;
    bool m_limiter = false;
};

} // namespace NereusSDR
