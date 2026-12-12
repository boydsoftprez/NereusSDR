// no-port-check: NereusSDR-original. See StageGuard.h.
#include "core/StageGuard.h"

#include <algorithm>
#include <cmath>

namespace NereusSDR {

bool StageGuard::step(double peakDb, qint64 nowMs)
{
    if (!std::isfinite(peakDb)) {
        const bool changed = m_trimDb != 0.0;
        reset();
        return changed;
    }
    if (peakDb >= m_policy.ceilingDb) {
        m_lowSinceMs = -1;
        m_hot = true;
        ++m_hotPolls;
        if (m_hotPolls >= m_policy.attackConfirmPolls
            && m_trimDb > m_policy.maxTrimDb
            && nowMs - m_lastChangeMs >= m_policy.attackStepMs) {
            m_trimDb = std::max(m_policy.maxTrimDb,
                                m_trimDb - m_policy.attackStepDb);
            m_hotPolls = 0;
            m_lastChangeMs = nowMs;
            return true;
        }
        return false;
    }

    m_hotPolls = 0;
    m_hot = false;

    // The meter is after the stage's gain: add the trim back to estimate the
    // level the stage would have without the guard.
    const double rawDb = peakDb - m_trimDb;
    if (m_trimDb < 0.0
        && rawDb < m_policy.ceilingDb - m_policy.releaseHysteresisDb) {
        if (m_lowSinceMs < 0) {
            m_lowSinceMs = nowMs;
        }
    } else {
        m_lowSinceMs = -1;
    }

    if (m_trimDb < 0.0
        && m_lowSinceMs >= 0
        && nowMs - m_lowSinceMs >= m_policy.releaseHoldMs
        && nowMs - m_lastChangeMs >= m_policy.releaseStepMs) {
        m_trimDb = std::min(0.0, m_trimDb + m_policy.releaseStepDb);
        m_lastChangeMs = nowMs;
        if (m_trimDb == 0.0) {
            m_lowSinceMs = -1;
        }
        return true;
    }
    return false;
}

void StageGuard::adoptTrimDb(double trimDb, qint64 nowMs)
{
    m_trimDb = std::isfinite(trimDb) ? std::clamp(trimDb, m_policy.maxTrimDb, 0.0) : 0.0;
    m_hotPolls = 0;
    m_hot = false;
    m_lastChangeMs = nowMs;
    m_lowSinceMs = -1;
}

void StageGuard::reset()
{
    m_trimDb = 0.0;
    m_hotPolls = 0;
    m_hot = false;
    m_lastChangeMs = 0;
    m_lowSinceMs = -1;
}

} // namespace NereusSDR
