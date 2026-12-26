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
//   2026-12-25 - Going steady, Protocol 1's powers as they come, lost
//                readings. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-12-25 - The latest verdict, mostPulseWatts, no power by a count of
//                readings, breaks in them. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include "core/safety/PulsedTuneSampleGate.h"

#include <algorithm>
#include <cmath>

namespace NereusSDR::safety {

namespace {

constexpr qint64 kMs = 1000 * 1000;

// The pulse is on at this part of the reference, and above; that is this part
// of a raised cosine ramp too.
constexpr double kOnFraction = 0.9;
constexpr double kOnRampPart = 0.145;

// A level is steady when it stays within this part of itself for
// kSteadyReadings and the time below. No ramp the setting allows (100 ms at
// most) is that flat for that long between 5% and 90% of full power.
constexpr double kSteadyTolerance = 0.05;
constexpr int kSteadyReadings = 5;
constexpr qint64 kSteadyNs = 4 * kMs;
// Below this a steady level is a gap: 5% of the reference, or 2 W, under which
// SwrProtectionController takes any SWR as 1.0.
constexpr double kGapFraction = 0.05;
constexpr double kGapWatts = 2.0;

// With no reading taken for this many pulses the reference was too high.
constexpr double kStalePulses = 1.5;
constexpr int kStaleReadingsPaired = 10;
constexpr int kStaleReadingsUnpaired = 2;

// Protocol 1: a reflected power under this part of the last may be from the
// ramp after the pulse. With none to compare, one that reads as under 1.1:1.
constexpr double kReflectedDrop = 0.8;
constexpr double kReflectedNone = 0.002;

// The window judged: this many pulses, and as many more as it takes to last
// this long, so that fast pulses do not line up with the readings for all of
// it.
constexpr int kJudgedPulses = 3;
constexpr qint64 kJudgedMinNs = 300 * kMs;
// SWR protection trips on four high readings in a row. Protocol 1's readings
// repeat each pair of powers at least once.
constexpr int kLeastTakenPaired = 4;
constexpr int kLeastTakenUnpaired = 2;
// No power: under this part of full power, which this part of each ramp is
// too, or under kNoPowerWatts.
constexpr double kNoPowerFraction = 0.02;
constexpr double kNoPowerRampPart = 0.245;
constexpr double kNoPowerWatts = 0.1;
// Less than this at the peak is almost no power.
constexpr double kPowerWatts = 0.5;
// The gap may read shorter than it is by two thirds of the full power time
// (an average that long still reaches full power), or by the readings at its
// two ends. Whatever those are, a third of it must show. The last part is for
// a slow first ramp, whose top is not known yet.
constexpr double kGapLostToAverage = 2.0 / 3.0;
constexpr double kReadingsLostPerGap = 2.0;
constexpr double kLeastOfTheGap = 1.0 / 3.0;
constexpr double kRampTolerance = 0.05;
// No power is this many readings without any, each this long and this many
// pulses after the one counted before it. The gap between two pulses, at less
// than a pulse long, holds two of them at the most. So a break in the readings
// that hides one pulse, or two, does not add up to no power.
constexpr int kNoPowerReadings = 6;
constexpr qint64 kNoPowerEveryNs = 90 * kMs;
constexpr double kNoPowerEveryPulses = 0.5;
// A window that fails with a break in its readings is given up, not judged. A
// break could hide the top of a pulse and is this many times as long as the
// others between two readings are; a slow radio's are all as long.
constexpr double kBreakTimes = 3.0;
// Windows given up to missing readings before that counts as a no.
constexpr int kMostWindowsLost = 3;
// The next pulse stays on. This long after it for that to be on the air and in
// a reading.
constexpr qint64 kSteadyOnAirNs = 250 * kMs;

} // namespace

void PulsedTuneSampleGate::start(const Pulse& pulse, bool paired, qint64 nowNs)
{
    *this = PulsedTuneSampleGate();
    m_active = true;
    m_paired = paired;
    m_periodNs = 1000 * kMs / std::max(1, pulse.perSecond);
    m_startNs = nowNs;
    const double period = double(m_periodNs);
    m_rampPart = pulse.rampMs * double(kMs) / period;
    m_fullPowerNs = qint64(pulse.onFraction * period);
    m_offNs = qint64((1.0 - pulse.onFraction - 2.0 * kOnRampPart * m_rampPart) * period);
    // A raised cosine ramp is half on, on average.
    m_averageLevel = std::clamp(pulse.onFraction + m_rampPart, 0.01, 1.0);
    m_gapPart = 1.0 - pulse.onFraction - 2.0 * (1.0 - kNoPowerRampPart) * m_rampPart;
    m_windowPulses = std::max(kJudgedPulses, int((kJudgedMinNs + m_periodNs - 1) / m_periodNs));
}

void PulsedTuneSampleGate::stop()
{
    *this = PulsedTuneSampleGate();
}

// What the missing readings were is not known, so none of the time without
// them counts. The reference stays.
void PulsedTuneSampleGate::restartClocks()
{
    m_lastTakenNs = -1;
    m_sinceTaken = 0;
    m_peakSinceTaken = 0.0;
    m_steadySinceNs = -1;
    m_reflectedLowSinceNs = -1;
}

void PulsedTuneSampleGate::windowLost()
{
    m_windowStartNs = -1;
    if (++m_windowsLost >= kMostWindowsLost) {
        m_goSteady = true;
        m_tooFewReadings = true;
    }
}

void PulsedTuneSampleGate::readingsLost()
{
    if (!m_active) {
        return;
    }
    restartClocks();
    m_noPowerReadings = 0;
    if (m_steadyCarrierNs < 0) {
        windowLost();
    }
}

bool PulsedTuneSampleGate::shouldGoSteady() const
{
    return m_goSteady || m_noPowerReadings >= kNoPowerReadings;
}

double PulsedTuneSampleGate::mostPulseWatts() const
{
    return m_goSteady && m_tooFewReadings ? m_mostForward
                                          : m_mostForward / (m_averageLevel * m_averageLevel);
}

void PulsedTuneSampleGate::carrierGoesSteady(qint64 nowNs)
{
    m_goSteady = false;
    m_noPowerReadings = 0;
    m_steadyCarrierNs = nowNs + m_periodNs + kSteadyOnAirNs;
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
    return m_steadyCount >= kSteadyReadings && nowNs - m_steadySinceNs >= kSteadyNs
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
    m_believeLowReflected = false;
    return true;
}

// The pulse may have ended between the forward and the reflected power.
bool PulsedTuneSampleGate::reflectedMayBeFromTheRamp(double forwardW, double reflectedW,
                                                     qint64 nowNs)
{
    const double expected = m_lastReflected < 0.0 ? kReflectedNone * forwardW
                                                  : kReflectedDrop * m_lastReflected;
    if (reflectedW >= expected || m_believeLowReflected) {
        return false;
    }
    // Seen before in this same pulse, so that one was no ramp.
    if (m_reflectedLowSinceNs >= 0 && nowNs - m_reflectedLowSinceNs < m_offNs) {
        return false;
    }
    m_reflectedLowSinceNs = nowNs;
    return true;
}

bool PulsedTuneSampleGate::pick(double forwardW, double reflectedW, qint64 nowNs)
{
    if (m_lastTakenNs < 0) {
        m_lastTakenNs = nowNs;
    }
    ++m_sinceTaken;
    m_peakSinceTaken = std::max(m_peakSinceTaken, forwardW);

    if (holdsSteady(forwardW, reflectedW, nowNs)) {
        m_reference = forwardW;
        if (m_paired) {
            return take(forwardW, reflectedW, nowNs);
        }
    }

    if (m_sinceTaken >= (m_paired ? kStaleReadingsPaired : kStaleReadingsUnpaired)
        && double(nowNs - m_lastTakenNs) >= kStalePulses * double(m_periodNs)) {
        if (m_peakSinceTaken < kOnFraction * m_reference) {
            // Again after as long if that was still too high, down to no power.
            m_reference = m_peakSinceTaken;
        } else {
            // Full power was there, so the reflected power is what it reads.
            m_believeLowReflected = true;
        }
        m_peakSinceTaken = 0.0;
        m_sinceTaken = 0;
        m_lastTakenNs = nowNs;
    }
    if (!m_paired && forwardW > m_reference / kOnFraction) {
        // Rising. The reflected power is from a higher point of the ramp, so
        // the next pair says.
        m_reference = forwardW;
        return false;
    }
    if (m_reference <= 0.0) {
        // The first readings are right too, as in a steady TUNE.
        return take(forwardW, reflectedW, nowNs);
    }
    if (forwardW < kOnFraction * m_reference) {
        m_reflectedLowSinceNs = -1;
        return false;
    }
    if (!m_paired && reflectedMayBeFromTheRamp(forwardW, reflectedW, nowNs)) {
        return false;
    }
    return take(forwardW, reflectedW, nowNs);
}

void PulsedTuneSampleGate::startWindow(qint64 nowNs)
{
    m_windowStartNs = nowNs;
    m_windowReadings = 0;
    m_windowTaken = 0;
    m_windowLow = 0;
    m_longestBreakNs = 0;
}

void PulsedTuneSampleGate::judge(double forwardW, bool taken, qint64 breakNs, qint64 nowNs)
{
    const bool power = forwardW > kPowerWatts;
    if (power) {
        m_noPowerReadings = 0;
    } else if (m_noPowerReadings == 0
               || nowNs - m_noPowerCountedNs
                   >= std::max(kNoPowerEveryNs, qint64(kNoPowerEveryPulses * double(m_periodNs)))) {
        ++m_noPowerReadings;
        m_noPowerCountedNs = nowNs;
    }
    if (m_noPowerReadings >= kNoPowerReadings) {
        // Says nothing about the readings; the next power starts a window.
        m_noPowerReadings = kNoPowerReadings;
        m_goSteady = false;
        m_windowStartNs = -1;
        return;
    }
    if (m_windowStartNs < 0) {
        if (!power) {
            return;
        }
        startWindow(nowNs);
    } else {
        m_longestBreakNs = std::max(m_longestBreakNs, breakNs);
    }
    ++m_windowReadings;
    m_windowTaken += taken && power ? 1 : 0;
    m_windowLow += forwardW <= std::max(kNoPowerWatts, kNoPowerFraction * m_reference) ? 1 : 0;
    if (nowNs - m_windowStartNs < m_windowPulses * m_periodNs) {
        return;
    }
    const double readings = double(m_windowReadings);
    const double lost = std::max(kGapLostToAverage * double(m_fullPowerNs) / double(m_periodNs),
                                 kReadingsLostPerGap * double(m_windowPulses) / readings);
    const double leastLow = std::max(m_gapPart - lost, kLeastOfTheGap * m_gapPart)
        - kRampTolerance * m_rampPart;
    const bool tooFew = m_windowReadings * m_fullPowerNs < m_windowPulses * m_periodNs;
    const bool failed = tooFew || double(m_windowLow) < leastLow * readings
        || m_windowTaken < (m_paired ? kLeastTakenPaired : kLeastTakenUnpaired);
    const double others = double(nowNs - m_windowStartNs - m_longestBreakNs)
        / std::max(1, m_windowReadings - 2);
    if (failed && m_longestBreakNs > m_fullPowerNs
        && double(m_longestBreakNs) > kBreakTimes * others) {
        windowLost();
        return;
    }
    m_goSteady = failed;
    m_tooFewReadings = tooFew;
    m_windowsLost = 0;
    startWindow(nowNs);
}

bool PulsedTuneSampleGate::accept(double forwardW, double reflectedW, bool newPair, qint64 takenNs)
{
    if (!m_active) {
        return true;
    }
    if (takenNs < m_startNs) {
        return false;
    }
    if (m_steadyCarrierNs >= 0 && takenNs >= m_steadyCarrierNs) {
        stop();
        return true;
    }
    if (!m_paired && !newPair) {
        // The last pair again, or one power newer than the other.
        return m_pairTaken && forwardW == m_pairForward && reflectedW == m_pairReflected;
    }
    m_mostForward = std::max(m_mostForward, forwardW);
    const qint64 breakNs = m_lastReadingNs < 0 ? 0 : takenNs - m_lastReadingNs;
    m_lastReadingNs = takenNs;
    if (breakNs > m_periodNs) {
        // It may hide a whole pulse.
        restartClocks();
    }
    const bool taken = pick(forwardW, reflectedW, takenNs);
    m_pairForward = forwardW;
    m_pairReflected = reflectedW;
    m_pairTaken = taken;
    if (m_steadyCarrierNs < 0) {
        judge(forwardW, taken, breakNs, takenNs);
    }
    return taken;
}

} // namespace NereusSDR::safety
