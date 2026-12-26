#pragma once
// =================================================================
// src/core/safety/PulsedTuneSampleGate.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original.
//
// Which PA power readings of a pulsed TUNE were taken while the pulse was on.
//
// The radio reports forward and reflected power all the time; between pulses
// both are near zero, which reads as a perfect match. SWR protection trips on
// four high readings in a row, so readings from the gaps would keep starting
// its count over and a bad load might never trip it. This picks the readings
// it may see. It changes no protection setting and no reading.
//
// A reading counts when its forward power is near the highest seen since the
// pulses began. That reference follows the power down when a lower level holds
// steady, or when a whole pulse goes by below it, so a load, a drive change or
// the protection's own fold-back that lowers the forward power is seen again
// within a few pulses.
//
// Protocol 2 reports both powers in one packet. Protocol 1 sends them in turn,
// the reflected power right after the forward power: `paired` false. Only the
// two that came together make a reading there, and the reflected one can still
// be from the ramp when the pulse ended between them, so one that has dropped
// must be seen twice in one pulse.
//
// It also says when the readings do not show the pulses (shouldGoSteady), so
// that TUNE can go on with a steady carrier, which the protection reads as it
// always has. Each window of a few pulses must have
//   - readings at full power, enough for a trip;
//   - readings no further apart than the pulse is long, so that none misses it;
//   - readings with no power, about as many as the gaps are long. An average
//     longer than the pulse, which lowers its peak, fills the gaps by as much.
// So a load, good or bad, goes on pulsing. Readings averaged over many pulses,
// readings too far apart, and almost no power (no drive, an open relay, or
// every reading in a gap, which look the same) go steady.
//
// The caller decides whether that is worth it: with nothing for the protection
// to do, it goes on pulsing. The judging goes on too, and shouldGoSteady is
// always the latest verdict.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-12-25 - Going steady, the least time at full power, Protocol 1's
//                powers as they come, lost readings. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25 - The verdict is the latest one, for a caller that goes on
//                pulsing; mostPulseWatts; no power goes by a count of
//                readings, and a break in them is no verdict. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/NereusCoreExport.h"

#include <QtGlobal>

namespace NereusSDR::safety {

class NEREUS_CORE_EXPORT PulsedTuneSampleGate {
public:
    // The least time at full power a pulse needs, or a bad load could go by
    // unread.
    //
    // Protocol 2: a keyed radio reports every ms (P1RadioConnection.cpp,
    // "Status rate"), and SWR protection trips on four readings.
    static constexpr int kMinFullPowerPairedMs = 4;
    // Protocol 1: five status words in turn (C0 0x00 to 0x20,
    // P1RadioConnection::parseEp6Frame), one per USB frame. A frame is longest
    // with one receiver at 48 kHz: 504 / (6 * 1 + 2) = 63 samples, 1.3125 ms.
    // So the forward power and the reflected power after it both fall in any
    // 5 + 1 frames, 7.875 ms.
    static constexpr int kMinFullPowerUnpairedMs = 8;

    struct Pulse {
        int perSecond = 1;
        double onFraction = 0.0;    // of the period at full power
        double rampMs = 0.0;        // each of the two
    };

    // TUNE starts pulsing. Times are the steady clock's; a reading taken
    // before `nowNs` is from before this TUNE and never counts.
    void start(const Pulse& pulse, bool paired, qint64 nowNs);
    void stop();
    bool active() const { return m_active; }

    // One reading, watts, in the order taken, with the time it was taken.
    // `newPair`: both powers are new since the last one, the reflected power
    // after the forward power; always true on Protocol 2. True when the pulse
    // was on, and always true while not active.
    bool accept(double forwardW, double reflectedW, bool newPair, qint64 takenNs);
    // Readings are missing before the next one.
    void readingsLost();

    // The last few pulses gave no readings to believe.
    bool shouldGoSteady() const;
    // No power so far may only be a drive that was down: count again.
    void countNoPowerAgain() { m_noPowerReadings = 0; }
    // The most the forward power of a pulse may have been, watts: the highest
    // reading of this TUNE. Readings that may be averages have that undone, as
    // if over many pulses, which is the most an average can hide.
    double mostPulseWatts() const;
    // The carrier goes steady at the next pulse. Picks readings until it has.
    void carrierGoesSteady(qint64 nowNs);

private:
    bool pick(double forwardW, double reflectedW, qint64 nowNs);
    bool holdsSteady(double forwardW, double reflectedW, qint64 nowNs);
    bool reflectedMayBeFromTheRamp(double forwardW, double reflectedW, qint64 nowNs);
    bool take(double forwardW, double reflectedW, qint64 nowNs);
    void judge(double forwardW, bool taken, qint64 breakNs, qint64 nowNs);
    void startWindow(qint64 nowNs);
    void windowLost();
    void restartClocks();

    bool m_active = false;
    bool m_paired = true;
    qint64 m_periodNs = 0;
    qint64 m_fullPowerNs = 0;        // in each period
    qint64 m_offNs = 0;              // from one pulse's readings to the next's
    qint64 m_startNs = 0;
    qint64 m_steadyCarrierNs = -1;   // from here every reading counts

    double m_reference = 0.0;        // forward power with the pulse on
    double m_lastReflected = -1.0;   // of the last reading that counted
    qint64 m_lastTakenNs = -1;
    int m_sinceTaken = 0;            // readings since then
    double m_peakSinceTaken = 0.0;

    double m_steadyForward = 0.0;
    double m_steadyReflected = 0.0;
    qint64 m_steadySinceNs = -1;
    int m_steadyCount = 0;

    // Protocol 1.
    double m_pairForward = -1.0;
    double m_pairReflected = -1.0;
    bool m_pairTaken = false;
    qint64 m_reflectedLowSinceNs = -1;
    bool m_believeLowReflected = false;

    // The window being judged.
    bool m_goSteady = false;
    bool m_tooFewReadings = false;   // that was why
    double m_mostForward = 0.0;
    double m_averageLevel = 1.0;     // of the pulses, in volts, as part of full
    double m_gapPart = 0.0;          // of the period, with no power
    double m_rampPart = 0.0;
    int m_windowPulses = 0;
    qint64 m_windowStartNs = -1;     // -1 until there is power
    int m_noPowerReadings = 0;       // since the last power, spread out in time
    qint64 m_noPowerCountedNs = 0;   // the last of them
    qint64 m_lastReadingNs = -1;
    qint64 m_longestBreakNs = 0;     // between two readings in the window
    int m_windowReadings = 0;
    int m_windowTaken = 0;
    int m_windowLow = 0;
    int m_windowsLost = 0;           // in a row, to missing readings
};

} // namespace NereusSDR::safety
