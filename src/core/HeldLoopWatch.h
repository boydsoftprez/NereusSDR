// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-12-26 - Created: whether a key or button press now being handled
//                waited while the program was held up. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-26 - A stop of the whole program counts too, also one that began
//                while the loop slept. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-26 - Moved from gui/hotkeys, for the Core too. Sleep counts only
//                where Qt runs nothing in it. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// no-port-check: NereusSDR-original.
// A key, a controller button, a deck key or a remote device's press comes
// through this thread's event loop. While the loop is held up they wait, and
// none of them says for how long. This says when the loop was held up for
// longer than kOldPressLimit (core/EventBacklog.h), so that what waited in it
// can be told from a press made now.
//
// A timer beats every kBeatMs. The time from one beat to the next, less the
// time the loop slept with nothing to do, is how long the loop was busy. A
// computer that is only slow keeps beating; a held loop does not.
//
// Sleep is only taken off on Windows, for a timer the system runs late for a
// hidden program. Between aboutToBlock and awake its dispatcher does nothing
// but wait. The others also work there, and that work would pass for sleep
// (Qt 6.11.0): GLib runs every handler (qeventdispatcher_glib.cpp:385-406),
// Unix the sockets and timers (qeventdispatcher_unix.cpp:451-498), and Cocoa
// says aboutToBlock from a run loop observer (qcocoaeventdispatcher.mm:803-821),
// where Core Animation has windows painted (qnsview_drawing.mm:251-333).
//
// The whole program can also be stopped while the loop sleeps, and then this
// loop cannot tell the stop from sleep. ProgramStopWatch can, and that sleep
// counts as held up.
#pragma once

#include "core/EventBacklog.h"
#include "core/NereusCoreExport.h"
#include "core/ProgramStopWatch.h"

#include <QObject>
#include <QTimer>

#include <chrono>
#include <optional>

namespace NereusSDR {

class NEREUS_CORE_EXPORT HeldLoopWatch : public QObject {
    Q_OBJECT

public:
    static constexpr std::chrono::milliseconds kBeat{50};
    // After a hold the loop may never catch up. Presses count again after this.
    static constexpr std::chrono::milliseconds kCatchUpAtMost{1000};

    explicit HeldLoopWatch(QObject* parent = nullptr,
                           LevelBacklog::Clock clock = &ProgramStopWatch::timeWithSleep);
    ~HeldLoopWatch() override;

    // Watches the event loop of this thread from now on. On the main thread it
    // is the program's (below) until it goes.
    void start();

    // The program's main loop was held up or the program was stopped, and a
    // press handled now may be from then. For the main thread.
    static bool programPressMayBeOld();

    // The loop was held up and has not caught up yet, so a press handled now
    // may be an old one. False until start().
    bool pressMayBeOld() const;

public slots:
    // The timer's and the event loop's own; public for tests.
    void onBeat();
    void onLoopSleeps();
    void onLoopWakes();

private:
    using Time = std::chrono::steady_clock::time_point;

    std::chrono::steady_clock::duration busySinceBeat(Time now) const;
    // How long the loop slept since m_sleepsSince, with nothing to do.
    std::chrono::steady_clock::duration sleptUntil(Time now) const;

    const LevelBacklog::Clock m_clock;
    QTimer m_timer;
    std::optional<Time> m_lastBeat;
    std::optional<Time> m_sleepsSince;
    std::chrono::steady_clock::duration m_slept{};  // since the last beat
    std::optional<Time> m_heldUntil;                // until it has caught up
};

} // namespace NereusSDR
