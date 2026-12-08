// SPDX-License-Identifier: GPL-3.0-or-later
//
// ProfileSwitchTrace: measures where a workspace profile switch spends its
// time, from the click through the meters' first GPU frames.
//
// Logged under nereus.container.timing, so turn it on with
//   QT_LOGGING_RULES="nereus.container.timing.debug=true"
//
// switchTo() times its own steps. The meters report their QRhi
// initialize(), releaseResources() and first render() after the switch,
// and a 5 ms watchdog timer records the longest time the GUI thread did
// not return to the event loop. A summary is logged 4 s after the switch.
//
// Modification history (NereusSDR):
//   2026-12-07 - The generation counter survives the state reset, so a
//                 second switch within 4 s is no longer cut short by the
//                 first switch's summary timer; the watchdog timer has the
//                 application as its Qt parent. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-04 - New: times a workspace profile switch. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.

#pragma once

#include "core/LogCategories.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>

#include <algorithm>

namespace NereusSDR::ProfileSwitchTrace {

struct State {
    QElapsedTimer clock;
    QString name;
    bool active = false;
    int generation = 0;
    int meterInits = 0;
    double meterInitMs = 0.0;
    double meterInitMaxMs = 0.0;
    int meterReleases = 0;
    int meterFirstRenders = 0;
    double lastMeterInitAt = 0.0;
    double lastFirstRenderAt = 0.0;
    double lastTick = 0.0;
    double maxStall = 0.0;
    double maxStallAt = 0.0;
    double secondStall = 0.0;
    QTimer* watchdog = nullptr;
    // After switchTo returns: every event delivery the GUI thread makes,
    // timed by GuiApplication::notify, so layout and paint can be split
    // by event type and receiver class.
    bool switchReturned = false;
    double returnedAt = 0.0;
    struct Tally {
        int count = 0;
        double ms = 0.0;
        double maxMs = 0.0;
    };
    QHash<QString, Tally> afterByKind;   // "d<depth> <type> <class>"
    QStringList afterTimeline;           // depth-1 deliveries of 8 ms or more
    double afterDepth1Ms = 0.0;
};

inline State& state()
{
    static State s;
    return s;
}

inline bool active() { return state().active; }

inline double elapsedMs()
{
    return state().active ? state().clock.nsecsElapsed() / 1.0e6 : -1.0;
}

inline int generation() { return state().generation; }

inline QString fmt(double ms) { return QString::number(ms, 'f', 1); }

inline void step(const QString& what, double ms)
{
    if (!state().active) {
        return;
    }
    qCDebug(lcContainerTiming).noquote()
        << QStringLiteral("profile switch [%1]: %2 took %3 ms (at %4 ms)")
               .arg(state().name, what, fmt(ms), fmt(elapsedMs()));
}

// switchTo has returned: what follows is layout and paint.
inline void markReturned()
{
    State& s = state();
    if (!s.active) {
        return;
    }
    s.switchReturned = true;
    s.returnedAt = elapsedMs();
}

inline bool timingEvents()
{
    return state().active && state().switchReturned;
}

// One event delivery after the switch returned. depth 1 is a delivery
// straight from the event loop; deeper ones are nested inside it.
inline void eventDelivered(int depth, const char* type, const char* className,
                           const QString& objectName, double startAt, double ms)
{
    State& s = state();
    if (!s.active || !s.switchReturned) {
        return;
    }
    if (depth <= 3) {
        const QString key = QStringLiteral("d%1 %2 %3")
            .arg(depth).arg(QLatin1String(type), QLatin1String(className));
        State::Tally& t = s.afterByKind[key];
        ++t.count;
        t.ms += ms;
        t.maxMs = std::max(t.maxMs, ms);
    }
    if (depth == 1) {
        s.afterDepth1Ms += ms;
        if (ms >= 8.0 && s.afterTimeline.size() < 60) {
            s.afterTimeline.append(QStringLiteral("at %1 ms: %2 ms %3 -> %4%5")
                .arg(fmt(startAt), fmt(ms), QLatin1String(type), QLatin1String(className),
                     objectName.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(objectName)));
        }
    }
}

inline void meterInitialized(double ms)
{
    State& s = state();
    if (!s.active) {
        return;
    }
    ++s.meterInits;
    s.meterInitMs += ms;
    s.meterInitMaxMs = std::max(s.meterInitMaxMs, ms);
    s.lastMeterInitAt = elapsedMs();
}

inline void meterReleased()
{
    if (state().active) {
        ++state().meterReleases;
    }
}

inline void meterFirstRender()
{
    State& s = state();
    if (!s.active) {
        return;
    }
    ++s.meterFirstRenders;
    s.lastFirstRenderAt = elapsedMs();
}

inline void finish()
{
    State& s = state();
    if (!s.active) {
        return;
    }
    if (s.watchdog) {
        s.watchdog->stop();
        s.watchdog->deleteLater();
        s.watchdog = nullptr;
    }
    qCDebug(lcContainerTiming).noquote()
        << QStringLiteral("profile switch [%1] summary: meter GPU init %2 x, %3 ms total, "
                          "slowest %4 ms, last at %5 ms; meter GPU releases %6; first meter "
                          "frames %7, last at %8 ms; longest GUI stall %9 ms ending at %10 ms, "
                          "next longest %11 ms")
               .arg(s.name)
               .arg(s.meterInits)
               .arg(fmt(s.meterInitMs), fmt(s.meterInitMaxMs), fmt(s.lastMeterInitAt))
               .arg(s.meterReleases)
               .arg(s.meterFirstRenders)
               .arg(fmt(s.lastFirstRenderAt), fmt(s.maxStall), fmt(s.maxStallAt), fmt(s.secondStall));
    qCDebug(lcContainerTiming).noquote()
        << QStringLiteral("profile switch [%1] after switchTo returned at %2 ms: %3 ms in "
                          "event-loop deliveries; slow ones:")
               .arg(s.name, fmt(s.returnedAt), fmt(s.afterDepth1Ms));
    for (const QString& line : std::as_const(s.afterTimeline)) {
        qCDebug(lcContainerTiming).noquote() << QStringLiteral("  ") + line;
    }
    QVector<QPair<QString, State::Tally>> kinds;
    for (auto it = s.afterByKind.cbegin(); it != s.afterByKind.cend(); ++it) {
        if (it.value().ms >= 2.0) {
            kinds.append({it.key(), it.value()});
        }
    }
    std::sort(kinds.begin(), kinds.end(), [](const auto& a, const auto& b) {
        return a.first.left(2) != b.first.left(2) ? a.first < b.first : a.second.ms > b.second.ms;
    });
    qCDebug(lcContainerTiming).noquote()
        << QStringLiteral("profile switch [%1] after return, by depth, event type and receiver "
                          "(2 ms or more):").arg(s.name);
    int perDepth = 0;
    QString lastDepth;
    for (const auto& [key, t] : std::as_const(kinds)) {
        if (key.left(2) != lastDepth) {
            lastDepth = key.left(2);
            perDepth = 0;
        }
        if (++perDepth > 20) {
            continue;
        }
        qCDebug(lcContainerTiming).noquote()
            << QStringLiteral("  %1: %2 ms over %3, longest %4 ms")
                   .arg(key, fmt(t.ms)).arg(t.count).arg(fmt(t.maxMs));
    }
    s.active = false;
}

inline void begin(const QString& name)
{
    finish();
    // Off unless nereus.container.timing debug output is on: no timers,
    // no bookkeeping, on an operator's switch.
    if (!lcContainerTiming().isDebugEnabled()) {
        return;
    }
    State& s = state();
    // Each switch gets the next generation: the reset below must not put it
    // back to zero, or an earlier switch's summary timer would match it.
    const int generation = s.generation + 1;
    s = State{};
    s.generation = generation;
    s.name = name;
    s.active = true;
    s.clock.start();
    // The watchdog only runs when the GUI thread is back in the event loop,
    // so the gap between two ticks is how long the thread was busy.
    s.watchdog = new QTimer(QCoreApplication::instance());
    s.watchdog->setTimerType(Qt::PreciseTimer);
    s.watchdog->setInterval(5);
    QObject::connect(s.watchdog, &QTimer::timeout, [] {
        State& st = state();
        const double now = elapsedMs();
        const double gap = now - st.lastTick;
        if (gap > st.maxStall) {
            st.secondStall = st.maxStall;
            st.maxStall = gap;
            st.maxStallAt = now;
        } else if (gap > st.secondStall) {
            st.secondStall = gap;
        }
        st.lastTick = now;
    });
    s.watchdog->start();
    const int gen = s.generation;
    QTimer::singleShot(4000, QCoreApplication::instance(), [gen] {
        if (state().active && state().generation == gen) {
            finish();
        }
    });
}

} // namespace NereusSDR::ProfileSwitchTrace
