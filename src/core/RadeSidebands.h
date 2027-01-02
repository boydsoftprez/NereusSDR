// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-12-17 - Automatic RADE receive sideband pair by J.J. Boyd
//                (KG4VCF), AI-assisted via OpenAI Codex.
//   2027-01-01 - A passband choice, for the digital voice mode detector.
//                RADE's is the default and unchanged. setShift, used by the
//                detector only. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace NereusSDR {

// One persistent instance per slice. Input is DDC IQ. The two outputs
// are *independent real SSB audio* at the same dial, never complex modem IQ.
class RadeSidebands {
    using IQ = std::complex<double>;
    static constexpr int kOutputRate = 24000;  // RadeChannel::decodeRxBlock
    static constexpr int kStages = 6;  // SampleRateCatalog.h:98-101, 48..1536 kHz
    static constexpr double kTau = 2.0 * std::numbers::pi;
    static constexpr int kHalf = 96;
    static constexpr int kLength = 2 * kHalf + 1;

    // Cascaded 2:1 binomial filters. At each stage five zeros at Nyquist
    // suppress the images that could fold into the narrow modem passbands.
    // No recursive integrators, even for long runs at the highest DDC rate.
    struct HalfRate {
        IQ a{}, b{}, c{}, d{}, e{};
        bool pending{false};

        bool push(IQ& x)
        {
            const IQ newest = x;
            if (pending) {
                x = ((newest + e) + 5.0 * (a + d) + 10.0 * (b + c)) / 32.0;
            }
            e = d;
            d = c;
            c = b;
            b = a;
            a = newest;
            pending = !pending;
            return !pending;
        }
    };

public:
    // Audio passband: its middle, and how far from it the response is half.
    struct Passband {
        double center;
        double cutoff;
    };
    // The wider RADE passband, V1's, is 650..2350 Hz (WdspTypes.h).
    // Leave transition room outside those edges. 193 taps give 4 ms delay.
    static constexpr Passband kRadePassband{1500.0, 1100.0};
    // Within half a dB over the 350..2650 Hz that MONDRIAN needs, and 75 dB
    // down from 3.3 kHz up. So every third sample of it, 8 kHz, has no aliases.
    static constexpr Passband kDetectorPassband{1500.0, 1450.0};

    explicit RadeSidebands(Passband passband = kRadePassband)
    {
        // Real and imaginary parts of one Blackman-windowed bandpass.
        // Even/odd symmetry lets both sidebands share one dot product.
        for (int d = 0; d <= kHalf; ++d) {
            const double angle = std::numbers::pi * d / kHalf;
            const double window = 0.42 + 0.5 * std::cos(angle) + 0.08 * std::cos(2 * angle);
            const double lowpass = d == 0 ? 2.0 * passband.cutoff / kOutputRate
                : std::sin(kTau * passband.cutoff * d / kOutputRate) / (std::numbers::pi * d);
            m_kernel[d] = lowpass * window * std::polar(1.0, kTau * passband.center * d / kOutputRate);
        }
    }

    void reset(int inputRate, double shiftHz)
    {
        m_stages = {};
        m_history = {};
        m_head = 0;
        m_phase = 1.0;
        m_peak = kFloor;
        m_count = 0;
        m_ratio = 1;
        while (m_ratio * kOutputRate < inputRate && m_count < kStages) {
            m_ratio *= 2;
            ++m_count;
        }
        if (m_ratio * kOutputRate != inputRate || !std::isfinite(shiftHz)) {
            m_ratio = 0;
            return;
        }
        // RxChannel.cpp:2524-2561, wdsp/src/shift.c:33-36,66-111.
        // Positive RF displacement rotates clockwise in the DDC, so mix
        // with the *positive* applied shift to put the tuned dial at DC.
        m_step = std::polar(1.0, kTau * shiftHz / inputRate);
    }

    // The receiver moved under the same dial: another shift, the same audio.
    // Call it after a reset() with a finite shift.
    void setShift(int inputRate, double shiftHz)
    {
        m_step = std::polar(1.0, kTau * shiftHz / inputRate);
    }

    // Capacity is in pairs. If the caller cannot take the whole block,
    // consume nothing. A partial decimation period carries across calls.
    int process(const float* i, const float* q, int samples, float* stereo, int frameCapacity)
    {
        if (!m_ratio || samples <= 0 || frameCapacity < 1 + (samples - 1) / m_ratio) {
            return 0;
        }
        int frames = 0;
        for (int n = 0; n < samples; ++n) {
            IQ x = std::isfinite(i[n]) && std::isfinite(q[n]) ? IQ(i[n], q[n]) * m_phase : IQ{};
            m_phase *= m_step;
            int s = 0;
            while (s < m_count && m_stages[s].push(x)) {
                ++s;
            }
            if (s == m_count) {
                separate(x, stereo + 2 * frames);
                ++frames;
            }
        }
        m_phase /= std::abs(m_phase);
        return frames;
    }

private:
    void separate(IQ x, float* pair)
    {
        // Duplicate the circular buffer to avoid wrapping in the FIR loop.
        m_history[m_head] = m_history[m_head + kLength] = x;
        if (++m_head == kLength) {
            m_head = 0;
        }
        const IQ* mid = m_history.data() + m_head + kHalf;
        double inPhase = mid->real() * m_kernel[0].real();
        double quadrature = 0.0;
        for (int d = 1; d <= kHalf; ++d) {
            inPhase += (mid[-d].real() + mid[d].real()) * m_kernel[d].real();
            quadrature += (mid[-d].imag() - mid[d].imag()) * m_kernel[d].imag();
        }
        const double upper = inPhase + quadrature;
        const double lower = inPhase - quadrature;
        // A common peak follower preserves the rejection of the other
        // sideband. Independent gain would promote leakage into a candidate.
        m_peak = std::max({kFloor, m_peak * m_release, std::abs(upper), std::abs(lower)});
        const double gain = 0.5 / m_peak;
        pair[0] = float(upper * gain);
        pair[1] = float(lower * gain);
    }

    static constexpr double kFloor = 1e-9;
    const double m_release = std::exp(-1.0 / (0.3 * kOutputRate));
    double m_peak{kFloor};
    int m_count{0};
    int m_ratio{0};
    int m_head{0};
    IQ m_phase{1.0};
    IQ m_step{1.0};
    std::array<HalfRate, kStages> m_stages{};
    std::array<IQ, kHalf + 1> m_kernel{};
    std::array<IQ, 2 * kLength> m_history{};
};

} // namespace NereusSDR
