// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-12-26 - Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
// no-port-check: NereusSDR-original.
#include "core/ProgramStopWatch.h"

#include "core/EventBacklog.h"
#include "core/LogCategories.h"

#if defined(Q_OS_LINUX)
#include <time.h>
#endif

namespace NereusSDR {

namespace {

std::atomic<const ProgramStopWatch*> s_program{nullptr};

ProgramStopWatch::Time timeOf(ProgramStopWatch::Time::rep ticks)
{
    return ProgramStopWatch::Time(ProgramStopWatch::Time::duration(ticks));
}

} // namespace

ProgramStopWatch::Time ProgramStopWatch::timeWithSleep()
{
#if defined(Q_OS_LINUX)
    // clock_gettime(2): CLOCK_MONOTONIC, which steady_clock reads, "does not
    // count time that the system is suspended"; CLOCK_BOOTTIME does.
    timespec now{};
    clock_gettime(CLOCK_BOOTTIME, &now);
    return Time(std::chrono::duration_cast<Time::duration>(
        std::chrono::seconds(now.tv_sec) + std::chrono::nanoseconds(now.tv_nsec)));
#else
    // Goes on through sleep on macOS and Windows (see awakeClockMs in
    // gui/hotkeys/HotKeyDispatcher.cpp).
    return std::chrono::steady_clock::now();
#endif
}

ProgramStopWatch::ProgramStopWatch(Clock clock) : m_clock(clock) {}

ProgramStopWatch::~ProgramStopWatch()
{
    const ProgramStopWatch* self = this;
    s_program.compare_exchange_strong(self, nullptr);
    if (m_thread.joinable()) {
        {
            const std::lock_guard lock(m_mutex);
            m_quit = true;
        }
        m_wake.notify_all();
        m_thread.join();
    }
}

void ProgramStopWatch::start()
{
    if (m_thread.joinable()) {
        return;
    }
    beat();
    becomeThePrograms();
    m_thread = std::thread([this] { run(); });
}

void ProgramStopWatch::run()
{
    std::unique_lock lock(m_mutex);
    while (!m_wake.wait_for(lock, kBeat, [this] { return m_quit; })) {
        beat();
    }
}

void ProgramStopWatch::beat()
{
    const Time now = m_clock();
    const Time::rep last = m_lastBeat.load(std::memory_order_relaxed);
    const bool stopped = last != kNever && waitedTooLong(now - timeOf(last));
    if (stopped) {
        m_wentOnAt.store(now.time_since_epoch().count(), std::memory_order_relaxed);
    }
    m_lastBeat.store(now.time_since_epoch().count(), std::memory_order_release);
    if (stopped) {
        qCInfo(lcDsp) << "The whole program was stopped for about"
                      << std::chrono::duration_cast<std::chrono::milliseconds>(now - timeOf(last)).count()
                      << "ms; transmit presses from then do not count";
    }
}

bool ProgramStopWatch::catchingUp() const
{
    const Time::rep last = m_lastBeat.load(std::memory_order_acquire);
    if (last == kNever) {
        return false;
    }
    const Time::rep wentOn = m_wentOnAt.load(std::memory_order_relaxed);
    const Time now = m_clock();
    // No beat yet since the program went on, or not long since.
    return waitedTooLong(now - timeOf(last)) || (wentOn != kNever && now - timeOf(wentOn) <= kCatchUp);
}

bool ProgramStopWatch::stoppedSince(Time since) const
{
    const Time::rep last = m_lastBeat.load(std::memory_order_acquire);
    if (last == kNever) {
        return false;
    }
    const Time::rep wentOn = m_wentOnAt.load(std::memory_order_relaxed);
    return waitedTooLong(m_clock() - timeOf(last)) || (wentOn != kNever && timeOf(wentOn) >= since);
}

const ProgramStopWatch* ProgramStopWatch::program()
{
    return s_program.load(std::memory_order_acquire);
}

bool ProgramStopWatch::programCatchingUp()
{
    const ProgramStopWatch* const watch = program();
    return watch != nullptr && watch->catchingUp();
}

void ProgramStopWatch::becomeThePrograms()
{
    s_program.store(this, std::memory_order_release);
}

} // namespace NereusSDR
