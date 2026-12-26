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
// within about one pulse.
//
// Protocol 2 reports both powers in one packet. Protocol 1 sends them in
// turn, so one of a pair can be up to about 7 ms older than the other:
// `paired` false waits for the pair to belong together.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
// =================================================================

#include "core/NereusCoreExport.h"

#include <QtGlobal>

namespace NereusSDR::safety {

class NEREUS_CORE_EXPORT PulsedTuneSampleGate {
public:
    // TUNE starts pulsing. `paired`: both powers of a reading were measured
    // together.
    void start(int pulsesPerSecond, bool paired);
    void stop();
    bool active() const { return m_active; }

    // One reading, watts, in the order taken. True when the pulse was on, and
    // always true while not active.
    bool accept(double forwardW, double reflectedW, qint64 nowNs);

private:
    bool holdsSteady(double forwardW, double reflectedW, qint64 nowNs);
    bool take(double forwardW, double reflectedW, qint64 nowNs);

    bool m_active = false;
    bool m_paired = true;
    qint64 m_periodNs = 0;

    double m_reference = 0.0;        // forward power with the pulse on
    double m_lastReflected = 0.0;    // of the last reading that counted
    qint64 m_lastTakenNs = -1;
    int m_sinceTaken = 0;            // readings since then
    double m_peakSinceTaken = 0.0;

    double m_steadyForward = 0.0;
    double m_steadyReflected = 0.0;
    qint64 m_steadySinceNs = -1;
    int m_steadyCount = 0;

    qint64 m_reflectedLowSinceNs = -1;
};

} // namespace NereusSDR::safety
