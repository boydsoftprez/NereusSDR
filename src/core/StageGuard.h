// no-port-check: NereusSDR-original. A per-stage level guard.
// Modification history (NereusSDR):
//   2026-11-29 - Written for the 2026.11.29 stage guards. One policy for
//                 every stage: trim only the stage that is over its ceiling,
//                 with the same attack, release and range. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
#pragma once

#include "core/NereusCoreExport.h"

#include <QtGlobal>

namespace NereusSDR {

/// A guard for one stage of the RX or TX audio chain.
///
/// The stage's meter is sampled after the stage's gain, so a trim shows up in
/// the meter. The guard reports the temporary trim to apply on top of the
/// operator's saved stage value; it never writes the saved value and never
/// raises a stage.
class NEREUS_CORE_EXPORT StageGuard {
public:
    struct Policy {
        /// The stage is overdriving at or above this level (dBFS).
        double ceilingDb{-3.0};
        /// Trim applied per attack step and released per release step.
        double attackStepDb{1.0};
        double releaseStepDb{1.0};
        /// Polls at or above the ceiling before the first attack step.
        int    attackConfirmPolls{3};
        /// Minimum time between two attack steps and two release steps.
        qint64 attackStepMs{250};
        qint64 releaseStepMs{1000};
        /// How long the untrimmed level must stay below the release
        /// threshold before the trim starts coming back.
        qint64 releaseHoldMs{3000};
        /// The lowest trim this guard may apply (negative dB).
        double maxTrimDb{-12.0};
        /// Release begins only this far below the ceiling.
        double releaseHysteresisDb{3.0};
    };

    void setPolicy(const Policy& policy) { m_policy = policy; }
    const Policy& policy() const noexcept { return m_policy; }

    /// True when the last reading was at or above the ceiling.
    bool hot() const noexcept { return m_hot; }
    /// The temporary trim to apply now (0 to maxTrimDb).
    double trimDb() const noexcept { return m_trimDb; }

    /// Feed one meter reading (dBFS). Returns true when the trim changed.
    bool step(double peakDb, qint64 nowMs);

    /// Adopt a trim applied outside the guard (the Test button or a rebuilt
    /// stage) so the next step starts from the value actually in effect.
    void adoptTrimDb(double trimDb, qint64 nowMs);

    /// Remove the trim and all timing state.
    void reset();

private:
    Policy m_policy;
    double m_trimDb{0.0};
    int    m_hotPolls{0};
    bool   m_hot{false};
    qint64 m_lastChangeMs{0};
    qint64 m_lowSinceMs{-1};
};

} // namespace NereusSDR
