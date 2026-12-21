// no-port-check: NereusSDR-original. A slow forward-power servo.
// Modification history (NereusSDR):
//   2026-11-29 - Written for the 2026.11.29 Power Hold control. It holds the
//                 operator's RF Power setting by trimming the post-chain TX
//                 gain from a measured forward-power reading. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
#pragma once

#include "core/NereusCoreExport.h"

#include <QtGlobal>

namespace NereusSDR {

/// A slow outer power loop.
///
/// The stage guards protect individual DSP stages; this servo is the opposite:
/// it compares the measured forward power with the operator's power setting and
/// trims the post-chain TX gain so the wattage returns to the set point. It is
/// deliberately slow (hundreds of milliseconds per step) and only moves a
/// small amount, so speech syllables and meter lag cannot make it pump.
class NEREUS_CORE_EXPORT PowerServo {
public:
    struct Config {
        /// Do not move while the measured power is this close to target.
        double deadbandWatts{0.2};
        /// One correction step, in dB of post-chain gain.
        double stepDb{0.3};
        /// Minimum time between two correction steps.
        qint64 stepMs{500};
        /// Consecutive polls on the same side before a step.
        int confirmPolls{2};
        /// Largest correction either way, in dB.
        double maxTrimDb{6.0};
        /// Exponential average weight for a new meter sample (0..1).
        double smoothing{0.2};
    };

    enum class State {
        Idle,        // not keyed, disabled, or no target
        Waiting,     // keyed, waiting for a stable meter
        Holding,     // within the deadband
        Correcting,  // moving toward the target
        AtLimit,     // at max correction and still outside the deadband
        NoSensor     // keyed, but the forward-power reading is stale/missing
    };

    void setConfig(const Config& config) { m_config = config; }
    const Config& config() const noexcept { return m_config; }

    /// Feed one averaged meter reading. `keyed` false releases the trim and
    /// resets timing. `sensorFresh` false holds the trim but reports NoSensor.
    /// Returns true when the trim changed.
    bool step(double measuredWatts, double targetWatts, bool keyed,
              bool sensorFresh, qint64 nowMs);

    /// Release the trim and all timing state.
    void reset();

    double trimDb() const noexcept { return m_trimDb; }
    double filteredWatts() const noexcept { return m_filteredWatts; }
    State state() const noexcept { return m_state; }

private:
    Config m_config;
    double m_trimDb{0.0};
    double m_filteredWatts{0.0};
    double m_targetWatts{0.0};
    bool   m_primed{false};
    int    m_lowPolls{0};
    int    m_highPolls{0};
    qint64 m_lastStepMs{0};
    State  m_state{State::Idle};
};

} // namespace NereusSDR
