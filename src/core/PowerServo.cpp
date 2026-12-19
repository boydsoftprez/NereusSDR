// no-port-check: NereusSDR-original. See PowerServo.h.
#include "core/PowerServo.h"

#include <algorithm>
#include <cmath>

namespace NereusSDR {

bool PowerServo::step(double measuredWatts, double targetWatts, bool keyed,
                      bool sensorFresh, qint64 nowMs)
{
    if (!keyed) {
        const bool changed = m_trimDb != 0.0;
        reset();
        return changed;
    }

    if (targetWatts <= 0.0) {
        const bool changed = m_trimDb != 0.0;
        reset();
        return changed;
    }
    if (!sensorFresh) {
        m_state = State::NoSensor;
        return false;
    }

    // A target change (band change, RF Power slider) starts from neutral.
    if (!qFuzzyCompare(targetWatts + 1.0, m_targetWatts + 1.0)) {
        m_targetWatts = targetWatts;
        m_trimDb = 0.0;
        m_primed = false;
        m_lowPolls = 0;
        m_highPolls = 0;
        m_state = State::Waiting;
    }

    // A zero reading while keyed is either no RF or a dead sensor. Do not run
    // the gain up against it; wait for a real reading.
    if (!std::isfinite(measuredWatts) || measuredWatts <= 0.01) {
        m_state = State::NoSensor;
        return false;
    }

    const double alpha = std::clamp(m_config.smoothing, 0.01, 1.0);
    if (!m_primed) {
        m_filteredWatts = measuredWatts;
        m_primed = true;
        m_state = State::Waiting;
        return false;
    }
    m_filteredWatts = m_filteredWatts * (1.0 - alpha) + measuredWatts * alpha;

    const double deadband = std::max(0.0, m_config.deadbandWatts);
    const double error = targetWatts - m_filteredWatts;
    if (std::fabs(error) <= deadband) {
        m_lowPolls = 0;
        m_highPolls = 0;
        m_state = State::Holding;
        return false;
    }

    if (error > 0.0) {
        ++m_lowPolls;
        m_highPolls = 0;
    } else {
        ++m_highPolls;
        m_lowPolls = 0;
    }

    if (m_lowPolls < std::max(1, m_config.confirmPolls)
        && m_highPolls < std::max(1, m_config.confirmPolls)) {
        m_state = State::Waiting;
        return false;
    }
    if (nowMs - m_lastStepMs < std::max<qint64>(1, m_config.stepMs)) {
        m_state = State::Waiting;
        return false;
    }

    const double stepDb = std::max(0.01, m_config.stepDb);
    const double maxTrim = std::max(0.0, m_config.maxTrimDb);
    const double oldTrim = m_trimDb;

    if (error > 0.0) {
        if (m_trimDb >= maxTrim) {
            m_state = State::AtLimit;
            return false;
        }
        m_trimDb = std::min(maxTrim, m_trimDb + stepDb);
    } else {
        if (m_trimDb <= -maxTrim) {
            m_state = State::AtLimit;
            return false;
        }
        m_trimDb = std::max(-maxTrim, m_trimDb - stepDb);
    }

    m_lastStepMs = nowMs;
    m_lowPolls = 0;
    m_highPolls = 0;
    m_state = State::Correcting;
    return m_trimDb != oldTrim;
}

void PowerServo::reset()
{
    m_trimDb = 0.0;
    m_filteredWatts = 0.0;
    m_targetWatts = 0.0;
    m_primed = false;
    m_lowPolls = 0;
    m_highPolls = 0;
    m_lastStepMs = 0;
    m_state = State::Idle;
}

} // namespace NereusSDR
