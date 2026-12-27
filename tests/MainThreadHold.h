// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test help.
#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <algorithm>

namespace NereusSDR::Test {

// The longest time that this thread did not get back to its event loop.
class MainThreadHold {
public:
    MainThreadHold()
    {
        QObject::connect(&m_timer, &QTimer::timeout, &m_timer, [this] { note(); });
        m_since.start();
        m_timer.start(0);
    }
    double worstMs()
    {
        note();
        return m_worst;
    }
    // How long `work` takes on this thread now, to compare with.
    template <class Work> static double msOf(Work work)
    {
        QElapsedTimer clock;
        clock.start();
        work();
        return clock.nsecsElapsed() / 1e6;
    }

private:
    void note()
    {
        m_worst = std::max(m_worst, m_since.nsecsElapsed() / 1e6);
        m_since.restart();
    }
    QTimer m_timer;
    QElapsedTimer m_since;
    double m_worst{0};
};

} // namespace NereusSDR::Test
