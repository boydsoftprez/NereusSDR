#pragma once

// From Joe Torrey (WD5Y), NereusSDR #915, dc94e4a3a, src/core/PaReadingSmoother.h.
// Modification history (NereusSDR):
//   2026-12-21 - J.J. Boyd (KG4VCF), assisted by OpenAI Codex. Scoped the
//                original filter to the GUI so telemetry stays instantaneous.

// =================================================================
// src/core/PaReadingSmoother.h  (NereusSDR)
// =================================================================
//
// Time-weighted exponential smoother for the PA drain voltage and current
// readings. Matches the slow analogue-meter damping Thetis applies through
// its averaged PA volt/amp readings while staying independent of the status
// frame rate (200 ms in receive, 1 ms keyed).
//
// no-port-check: NereusSDR-original utility. Thetis's readMKIIPAVoltsAmps
// / computeMKIIPAVoltsAmps average a queue of samples; this is a local
// time-constant filter with the same purpose and no ported upstream code.
//
// Modification history (NereusSDR):
//   2026-12-18 - Created for the PA reading smoothing request: voltage and
//                current follow fast jitter smoothly while steady and slow
//                inputs read true, and sparse (>50 ms) status frames snap
//                directly so RX/TX transitions never lag. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtGlobal>

#include <cmath>

namespace NereusSDR {

class PaReadingSmoother {
public:
    // 250 ms time constant: one e-fold in 250 ms, 95% settled in ~750 ms
    // of 1 ms keyed frames; steady input is passed without offset.
    static constexpr double kDefaultTimeConstantNs = 250.0 * 1000.0 * 1000.0;

    // Status frames in receive arrive ~200 ms apart, P1 about 100 ms apart;
    // a gap this long means there is no dense stream to average, so snap to
    // the new reading instead of carrying an old keyed reading into receive.
    static constexpr qint64 kDefaultMaxGapNs = 50LL * 1000 * 1000;

    void reset() noexcept
    {
        m_initialized = false;
        m_value = 0.0;
        m_lastNowNs = 0;
    }

    double smooth(double sample, qint64 nowNs,
                  double tauNs = kDefaultTimeConstantNs,
                  qint64 maxGapNs = kDefaultMaxGapNs) noexcept
    {
        if (!m_initialized || nowNs <= m_lastNowNs
            || (maxGapNs > 0 && nowNs - m_lastNowNs > maxGapNs)
            || tauNs <= 0.0) {
            m_initialized = true;
            m_value = sample;
            m_lastNowNs = nowNs;
            return m_value;
        }
        const double dt = static_cast<double>(nowNs - m_lastNowNs);
        m_lastNowNs = nowNs;
        const double alpha = 1.0 - std::exp(-dt / tauNs);
        m_value += alpha * (sample - m_value);
        return m_value;
    }

private:
    bool   m_initialized{false};
    double m_value{0.0};
    qint64 m_lastNowNs{0};
};

}  // namespace NereusSDR
