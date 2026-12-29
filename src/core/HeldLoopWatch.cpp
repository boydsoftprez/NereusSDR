// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-12-26 - Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-12-26 - Sleep in which the whole program was stopped is no sleep.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-26 - Moved from gui/hotkeys; sleep only on Windows. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
// no-port-check: NereusSDR-original.
#include "core/HeldLoopWatch.h"

#include "core/LogCategories.h"

#include <QAbstractEventDispatcher>
#include <QCoreApplication>
#include <QThread>

namespace NereusSDR {

namespace {

const HeldLoopWatch* s_program = nullptr;   // the main thread's

} // namespace

HeldLoopWatch::HeldLoopWatch(QObject* parent, LevelBacklog::Clock clock)
    : QObject(parent)
    , m_clock(clock)
    , m_timer(this)
{
    // Precise: a coarse timer on Windows waits for every other event.
    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(kBeat);
    connect(&m_timer, &QTimer::timeout, this, &HeldLoopWatch::onBeat);
}

HeldLoopWatch::~HeldLoopWatch()
{
    if (s_program == this) {
        s_program = nullptr;
    }
}

bool HeldLoopWatch::programPressMayBeOld()
{
    return ProgramStopWatch::programCatchingUp()
        || (s_program != nullptr && s_program->pressMayBeOld());
}

void HeldLoopWatch::start()
{
    QAbstractEventDispatcher* const loop = QAbstractEventDispatcher::instance();
    if (loop == nullptr || m_timer.isActive()) {
        return;
    }
    // By its class: a test on another platform has Qt's Unix dispatcher too.
    if (loop->inherits("QEventDispatcherWin32")) {
        connect(loop, &QAbstractEventDispatcher::aboutToBlock, this, &HeldLoopWatch::onLoopSleeps);
        connect(loop, &QAbstractEventDispatcher::awake, this, &HeldLoopWatch::onLoopWakes);
    }
    const QCoreApplication* const app = QCoreApplication::instance();
    if (app != nullptr && app->thread() == QThread::currentThread()) {
        s_program = this;
    }
    m_timer.start();
}

std::chrono::steady_clock::duration HeldLoopWatch::sleptUntil(Time now) const
{
    if (!m_sleepsSince) {
        return {};
    }
    const ProgramStopWatch* const program = ProgramStopWatch::program();
    if (program != nullptr && program->stoppedSince(*m_sleepsSince)) {
        return {};
    }
    return now - *m_sleepsSince;
}

std::chrono::steady_clock::duration HeldLoopWatch::busySinceBeat(Time now) const
{
    // Before the first beat there is nothing to measure from: the program is
    // still starting.
    if (!m_lastBeat) {
        return {};
    }
    return now - *m_lastBeat - m_slept - sleptUntil(now);
}

bool HeldLoopWatch::pressMayBeOld() const
{
    const Time now = m_clock();
    return ProgramStopWatch::programCatchingUp() || waitedTooLong(busySinceBeat(now))
        || (m_heldUntil && now - *m_heldUntil <= kCatchUpAtMost);
}

void HeldLoopWatch::onBeat()
{
    const Time now = m_clock();
    const auto busy = busySinceBeat(now);
    if (waitedTooLong(busy)) {
        qCInfo(lcHotKeys) << "The window was held up for about"
                          << std::chrono::duration_cast<std::chrono::milliseconds>(busy).count()
                          << "ms; transmit presses from then do not count";
        m_heldUntil = now;
    } else if (ProgramStopWatch::programCatchingUp()) {
        m_heldUntil = now;
    } else if (m_heldUntil && now - *m_heldUntil >= kBeat
               && (busy <= 2 * kBeat || now - *m_heldUntil > kCatchUpAtMost)) {
        // A beat on time: what waited has been handled.
        m_heldUntil.reset();
    }
    m_lastBeat = now;
    m_slept = {};
    m_sleepsSince.reset();
}

void HeldLoopWatch::onLoopSleeps()
{
    if (!m_sleepsSince) {
        m_sleepsSince = m_clock();
    }
}

void HeldLoopWatch::onLoopWakes()
{
    if (m_sleepsSince) {
        m_slept += sleptUntil(m_clock());
        m_sleepsSince.reset();
    }
}

} // namespace NereusSDR
