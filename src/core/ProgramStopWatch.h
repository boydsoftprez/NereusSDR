// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-12-26 - Created: whether the whole program was stopped just now.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// no-port-check: NereusSDR-original.
// The system can stop the whole program for a while: a computer that sleeps,
// one so short of memory that nothing runs, a debugger. Every thread stops,
// also those that note when a key was pressed. When the program goes on, a
// press made meanwhile comes out of a socket or a driver and looks new.
//
// So a thread of its own beats every kBeat, whatever the rest of the program
// does. It only misses beats when the whole program is stopped. A busy main
// thread is not its business: HeldLoopWatch and LevelBacklog see that.
#pragma once

#include "core/NereusCoreExport.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace NereusSDR {

class NEREUS_CORE_EXPORT ProgramStopWatch final {
public:
    using Time = std::chrono::steady_clock::time_point;
    using Clock = Time (*)();

    static constexpr std::chrono::milliseconds kBeat{50};
    // After a stop, how long presses from it may still come out of sockets,
    // drivers and event lists.
    static constexpr std::chrono::milliseconds kCatchUp{250};

    // Counts the time the computer sleeps, on every platform.
    static Time timeWithSleep();

    explicit ProgramStopWatch(Clock clock = &timeWithSleep);
    ~ProgramStopWatch();
    ProgramStopWatch(const ProgramStopWatch&) = delete;
    ProgramStopWatch& operator=(const ProgramStopWatch&) = delete;

    // Beats on its own thread, and is the program's (below) until it goes.
    void start();

    // The program was stopped, and may still be reading what waited. A press
    // read now may be one made then.
    bool catchingUp() const;
    // The program was stopped at some time after `since`.
    bool stoppedSince(Time since) const;

    // The one the application or the Core started, on the main thread. None in
    // a test, but for one that makes its own.
    static const ProgramStopWatch* program();
    static bool programCatchingUp();

    // Public for tests, which beat by hand.
    void beat();
    void becomeThePrograms();

private:
    void run();

    const Clock m_clock;
    // Ticks of Time. A stop is written before the beat that found it, and read
    // after it, so a reader that sees that beat sees the stop too.
    static constexpr Time::rep kNever = Time::min().time_since_epoch().count();
    std::atomic<Time::rep> m_lastBeat{kNever};
    std::atomic<Time::rep> m_wentOnAt{kNever};

    std::mutex m_mutex;
    std::condition_variable m_wake;
    bool m_quit{false};             // under m_mutex
    std::thread m_thread;
};

} // namespace NereusSDR
