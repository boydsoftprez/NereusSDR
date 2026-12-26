// =================================================================
// src/core/safety/PulsedTuneSampleGate.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See PulsedTuneSampleGate.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
// =================================================================

#include "core/safety/PulsedTuneSampleGate.h"

#include <algorithm>
#include <cmath>

namespace NereusSDR::safety {

namespace {

constexpr qint64 kMs = 1000 * 1000;

// The pulse is on at this part of the reference, and above.
constexpr double kOnFraction = 0.9;

// A level is steady when it stays within this part of itself for
// kSteadyReadings and the time below. No ramp the setting allows (100 ms at
// most) is that flat for that long between 5% and 90% of full power. The time
// for unpaired readings is longer than one of them can repeat.
constexpr double kSteadyTolerance = 0.05;
constexpr int kSteadyReadings = 5;
constexpr qint64 kSteadyPairedNs = 4 * kMs;
constexpr qint64 kSteadyUnpairedNs = 10 * kMs;
// Below this a steady level is a gap: 5% of the reference, or 2 W, under which
// SwrProtectionController takes any SWR as 1.0.
constexpr double kGapFraction = 0.05;
constexpr double kGapWatts = 2.0;

// With no reading taken for this many pulses the reference was too high.
constexpr double kStalePulsesPaired = 1.5;
constexpr double kStalePulsesUnpaired = 3.0;
constexpr qint64 kStaleMinUnpairedNs = 100 * kMs;
constexpr int kStaleReadings = 10;

// Unpaired: a reflected power under half the last may be one from before the
// pulse. It is believed once it has held this long into the pulse.
constexpr double kReflectedDrop = 0.5;
constexpr qint64 kReflectedOldNs = 8 * kMs;

} // namespace

void PulsedTuneSampleGate::start(int pulsesPerSecond, bool paired)
{
    *this = PulsedTuneSampleGate();
    m_active = true;
    m_paired = paired;
    m_periodNs = 1000 * kMs / std::max(1, pulsesPerSecond);
}

void PulsedTuneSampleGate::stop()
{
    *this = PulsedTuneSampleGate();
}

bool PulsedTuneSampleGate::holdsSteady(double forwardW, double reflectedW, qint64 nowNs)
{
    const double tolerance = kSteadyTolerance * m_steadyForward;
    if (m_steadySinceNs < 0 || std::abs(forwardW - m_steadyForward) > tolerance
        || std::abs(reflectedW - m_steadyReflected) > tolerance) {
        m_steadyForward = forwardW;
        m_steadyReflected = reflectedW;
        m_steadySinceNs = nowNs;
        m_steadyCount = 1;
        return false;
    }
    ++m_steadyCount;
    return m_steadyCount >= kSteadyReadings
        && nowNs - m_steadySinceNs >= (m_paired ? kSteadyPairedNs : kSteadyUnpairedNs)
        && forwardW > kGapWatts && forwardW > kGapFraction * m_reference;
}

bool PulsedTuneSampleGate::take(double forwardW, double reflectedW, qint64 nowNs)
{
    m_reference = std::max(m_reference, forwardW);
    m_lastReflected = reflectedW;
    m_lastTakenNs = nowNs;
    m_sinceTaken = 0;
    m_peakSinceTaken = 0.0;
    m_reflectedLowSinceNs = -1;
    return true;
}

bool PulsedTuneSampleGate::accept(double forwardW, double reflectedW, qint64 nowNs)
{
    if (!m_active) {
        return true;
    }
    if (m_lastTakenNs < 0) {
        m_lastTakenNs = nowNs;
    }
    ++m_sinceTaken;
    m_peakSinceTaken = std::max(m_peakSinceTaken, forwardW);

    if (holdsSteady(forwardW, reflectedW, nowNs)) {
        m_reference = forwardW;
        return take(forwardW, reflectedW, nowNs);
    }

    const double stalePulses = m_paired ? kStalePulsesPaired : kStalePulsesUnpaired;
    const qint64 staleNs = std::max(static_cast<qint64>(stalePulses * double(m_periodNs)),
                                    m_paired ? qint64(0) : kStaleMinUnpairedNs);
    const bool stale = m_sinceTaken >= kStaleReadings && nowNs - m_lastTakenNs >= staleNs;
    if (stale && (m_reference <= 0.0 || m_peakSinceTaken < kOnFraction * m_reference)) {
        // Again after as long if that was still too high, down to no power.
        m_reference = m_peakSinceTaken;
        m_peakSinceTaken = 0.0;
        m_sinceTaken = 0;
        m_lastTakenNs = nowNs;
        if (m_reference <= 0.0) {
            return take(forwardW, reflectedW, nowNs);
        }
    }
    if (m_reference <= 0.0) {
        // Paired readings are right from the first one, as in a steady TUNE.
        return m_paired && take(forwardW, reflectedW, nowNs);
    }
    if (forwardW < kOnFraction * m_reference) {
        m_reflectedLowSinceNs = -1;
        return false;
    }
    if (!m_paired && !stale && reflectedW < kReflectedDrop * m_lastReflected) {
        if (m_reflectedLowSinceNs < 0) {
            m_reflectedLowSinceNs = nowNs;
        }
        if (nowNs - m_reflectedLowSinceNs < kReflectedOldNs) {
            return false;
        }
    }
    return take(forwardW, reflectedW, nowNs);
}

} // namespace NereusSDR::safety
