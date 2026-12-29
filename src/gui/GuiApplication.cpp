// no-port-check: NereusSDR-original application shutdown boundary.
// Modification history (NereusSDR):
//   2026-12-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 installs ChildWindowDpiFilter on Windows, and gives a window whose
//                 graphics device was lost a new one before it paints.
//   2026-12-14 - Attribute long GUI events to CPU, nested work and waits.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-10-04 — J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-22 - J.J. Boyd (KG4VCF), AI-assisted via Claude Code: a
//                 main-thread stall trace (slow event deliveries and a
//                 lateness heartbeat) under NEREUS_TRACE_MAIN_STALLS=1;
//                 diagnostics only, capped at 40 lines a 10 s window.
//   2026-11-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 a paint-rate trace under NEREUS_TRACE_PAINT_RATES=1 that
//                 logs each widget class's paints and paint time a second,
//                 top 15 by time, every 10 s; diagnostics only.
//   2026-12-04 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 during a timed workspace profile switch (ProfileSwitchTrace,
//                 nereus.container.timing), notify times each delivery after
//                 switchTo returns; diagnostics only.

#include "GuiApplication.h"
#include "ChildWindowDpiFilter.h"
#include "GraphicsDeviceLoss.h"

#include "core/LogCategories.h"
#include "gui/containers/ProfileSwitchTrace.h"

#include <QAbstractButton>
#include <QEvent>
#include <QLabel>
#include <QMetaEnum>
#include <QPointer>
#include <QScopedValueRollback>
#include <QThread>
#include <algorithm>
#include <QTime>
#ifdef Q_OS_MAC
#include <time.h>
#endif
#include <QTimer>

namespace NereusSDR {

namespace {

// A delivery this long or longer logs a MAIN_STALL line.
constexpr qint64 kMainStallLogNs = 12'000'000;
// The lateness heartbeat's period, and how late past it logs MAIN_LATE.
constexpr int kStallHeartbeatMs = 5;
constexpr qint64 kStallHeartbeatLateNs = 15'000'000;

QString stallWallTime()
{
    return QTime::currentTime().toString(QStringLiteral("hh:mm:ss.zzz"));
}

QString eventTypeName(QEvent::Type type)
{
    const char* key = QMetaEnum::fromType<QEvent::Type>().valueToKey(int(type));
    return key ? QString::fromLatin1(key) : QString::number(int(type));
}

// Counts a delivery's nesting for as long as it runs.
struct StallDepthGuard {
    explicit StallDepthGuard(int& depth)
        : m_depth(depth)
    {
        ++m_depth;
    }
    ~StallDepthGuard() { --m_depth; }
    StallDepthGuard(const StallDepthGuard&) = delete;
    StallDepthGuard& operator=(const StallDepthGuard&) = delete;

    int& m_depth;
};

} // namespace

GuiApplication::GuiApplication(int& argc, char** argv)
    : QApplication(argc, argv)
{
#ifdef Q_OS_WIN
    m_childWindowDpiFilter = std::make_unique<ChildWindowDpiFilter>();
    installNativeEventFilter(m_childWindowDpiFilter.get());
#endif

    // Register before window shutdown-save handlers. Qt 6.4 emits this
    // from execCleanup after the Quit event returns; Qt 6.11 emits in exit.
    // https://github.com/qt/qtbase/blob/v6.4.0/src/corelib/kernel/qcoreapplication.cpp#L1362
    // https://github.com/qt/qtbase/blob/v6.11.0/src/corelib/kernel/qcoreapplication.cpp#L1505
    connect(this, &QCoreApplication::aboutToQuit, this, [this] {
        m_terminalShutdown = true;
    });

    // Read once: the main-thread stall trace (diagnostics only).
    m_traceMainStalls = qEnvironmentVariableIntValue("NEREUS_TRACE_MAIN_STALLS") == 1;
    m_traceQueue = m_traceMainStalls && !qEnvironmentVariableIsEmpty("NEREUS_CAPTURE_QUEUE");
    if (m_traceMainStalls) {
        // Catches stalls that never pass through notify (macOS run-loop
        // observers, Core Animation commits): the timer fires late.
        m_stallHeartbeat = new QTimer(this);
        m_stallHeartbeat->setTimerType(Qt::PreciseTimer);
        m_stallHeartbeat->setInterval(kStallHeartbeatMs);
        connect(m_stallHeartbeat, &QTimer::timeout, this, [this] { onStallHeartbeat(); });
        m_stallHeartbeatClock.start();
        m_stallTraceWindow.start();
        m_stallHeartbeat->start();
    }

    // Read once: the paint-rate trace (diagnostics only).
    const int paintTraceLevel = qEnvironmentVariableIntValue("NEREUS_TRACE_PAINT_RATES");
    m_tracePaintRates = paintTraceLevel == 1 || paintTraceLevel == 2;
    m_tracePaintWidgets = paintTraceLevel == 2;
    if (m_tracePaintRates) {
        m_paintRateTimer = new QTimer(this);
        m_paintRateTimer->setInterval(kPaintRateWindowMs);
        connect(m_paintRateTimer, &QTimer::timeout, this, [this] { logPaintRateSummary(); });
        m_paintRateWindow.start();
        m_paintRateTimer->start();
    }
    m_traceNotify = m_traceMainStalls || m_tracePaintRates;
}

GuiApplication::~GuiApplication() = default;

bool GuiApplication::notify(QObject* receiver, QEvent* event)
{
#ifdef Q_OS_WIN
    if (receiver != nullptr && event != nullptr) {
        renewLostGraphicsDevice(receiver, event);
    }
#endif
    // A timed workspace profile switch (nereus.container.timing): every
    // delivery after switchTo returns, so its layout and paint can be split.
    if (ProfileSwitchTrace::timingEvents() && receiver != nullptr && event != nullptr
        && QThread::currentThread() == thread()) {
        static int depth = 0;
        const char* type = QMetaEnum::fromType<QEvent::Type>().valueToKey(event->type());
        const char* className = receiver->metaObject()->className();
        const QString objectName = receiver->objectName();
        const double startAt = ProfileSwitchTrace::elapsedMs();
        QElapsedTimer clock;
        clock.start();
        ++depth;
        const int myDepth = depth;
        const bool result = m_traceNotify ? notifyTraced(receiver, event)
                                          : QApplication::notify(receiver, event);
        --depth;
        ProfileSwitchTrace::eventDelivered(myDepth, type ? type : "?", className, objectName,
                                           startAt, clock.nsecsElapsed() / 1.0e6);
        return result;
    }
    if (!m_traceNotify) {
        return QApplication::notify(receiver, event);
    }
    return notifyTraced(receiver, event);
}

bool GuiApplication::notifyTraced(QObject* receiver, QEvent* event)
{
    if (receiver == nullptr || event == nullptr
        || QThread::currentThread() != thread()
        || (receiver == m_stallHeartbeat && event->type() == QEvent::Timer)) {
        return QApplication::notify(receiver, event);
    }

    // Read what may not survive the delivery (the receiver can be deleted
    // inside it, and a posted event is freed after it).
    const QEvent::Type type = event->type();
    const bool timePaint = m_tracePaintRates && type == QEvent::Paint
        && receiver->isWidgetType();
    if (!m_traceMainStalls && !timePaint) {
        return QApplication::notify(receiver, event);
    }
    const char* className = receiver->metaObject()->className();
    int timerId = -1;
    if (type == QEvent::Timer) {
        timerId = static_cast<QTimerEvent*>(event)->timerId();
    }
    int timerInterval = -1;
    if (const auto* timer = qobject_cast<const QTimer*>(receiver)) {
        timerInterval = timer->interval();
    }
    const QPointer<QObject> guard(receiver);

    // A paint nested inside this one counts to its own class, not to ours.
    qint64 outerNestedPaintNs = 0;
    if (timePaint) {
        outerNestedPaintNs = m_paintNestedNs;
        m_paintNestedNs = 0;
    }

    // Keep a running sum of directly nested deliveries. A slow outer
    // UpdateRequest may include hundreds of fast child paints.
    const qint64 outerNs = m_nestedDeliveryNs;
    m_nestedDeliveryNs = 0;
#ifdef Q_OS_MAC
    const bool measureCpu = m_traceQueue && (m_stallDepth == 0 || type == QEvent::UpdateRequest);
    const auto cpuStart = measureCpu ? clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID) : 0;
#endif
    int depth = 0;
    bool result = false;
    qint64 elapsedNs = 0;
    {
        const StallDepthGuard depthGuard(m_stallDepth);
        depth = m_stallDepth;
        QElapsedTimer clock;
        clock.start();
        result = QApplication::notify(receiver, event);
        elapsedNs = clock.nsecsElapsed();
    }

    const qint64 nestedNs = m_nestedDeliveryNs;
    m_nestedDeliveryNs = depth > 1 ? outerNs + elapsedNs : 0;
    if (timePaint) {
        PaintRateTally& tally = m_paintTallies[className];
        ++tally.paints;
        tally.paintNs += std::max<qint64>(0, elapsedNs - m_paintNestedNs);
        m_paintNestedNs = outerNestedPaintNs + elapsedNs;
        if (m_tracePaintWidgets && guard) {
            PaintRateTally& widgetTally = m_paintWidgetTallies[guard.data()];
            if (widgetTally.paints == 0) {
                const auto* widget = static_cast<const QWidget*>(guard.data());
                QStringList path;
                for (const QWidget* w = widget; w != nullptr && path.size() < 6;
                     w = w->parentWidget()) {
                    QString part = QString::fromLatin1(w->metaObject()->className())
                        .remove(QStringLiteral("NereusSDR::"));
                    if (!w->objectName().isEmpty()) {
                        part += QLatin1Char('(') + w->objectName() + QLatin1Char(')');
                    }
                    if (const auto* button = qobject_cast<const QAbstractButton*>(w)) {
                        part += QStringLiteral(" \"%1\"").arg(button->text().left(16));
                    } else if (const auto* label = qobject_cast<const QLabel*>(w)) {
                        part += QStringLiteral(" \"%1\"").arg(label->text().left(16));
                    }
                    path.append(part);
                }
                const QPoint topLeft = widget->mapTo(widget->window(), QPoint(0, 0));
                widgetTally.className = QStringLiteral("rect=%1,%2 %3x%4 path=%5")
                    .arg(topLeft.x()).arg(topLeft.y())
                    .arg(widget->width()).arg(widget->height())
                    .arg(path.join(QStringLiteral(" < ")));
            }
            ++widgetTally.paints;
        }
    }

    constexpr qint64 kQueueStallNs = 35'000'000;
    if (!m_traceMainStalls || elapsedNs < (m_traceQueue ? kQueueStallNs : kMainStallLogNs)) {
        return result;
    }

    QString name = QStringLiteral("-");
    QString parent = QStringLiteral("-");
    if (guard) {
        if (!guard->objectName().isEmpty()) {
            name = guard->objectName();
        }
        if (const QObject* owner = guard->parent()) {
            parent = QString::fromLatin1(owner->metaObject()->className());
        }
    }
    QString line = QStringLiteral("MAIN_STALL ms=%1 depth=%2 type=%3 receiver=%4 name=%5 parent=%6 wall=%7")
        .arg(elapsedNs / 1e6, 0, 'f', 1)
        .arg(depth)
        .arg(eventTypeName(type), QString::fromLatin1(className), name, parent, stallWallTime());
    if (timerId >= 0) {
        line += QStringLiteral(" timerId=%1").arg(timerId);
    }
    if (timerInterval >= 0) {
        line += QStringLiteral(" interval=%1").arg(timerInterval);
    }
    if (m_traceQueue) {
        line += QStringLiteral(" nestedMs=%1").arg(nestedNs / 1e6, 0, 'f', 1);
    }
#ifdef Q_OS_MAC
    if (measureCpu) {
        line += QStringLiteral(" cpuMs=%1")
            .arg((clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID) - cpuStart) / 1e6, 0, 'f', 1);
    }
#endif
    logStallTraceLine(line);
    return result;
}

void GuiApplication::onStallHeartbeat()
{
    const qint64 sinceLastNs = m_stallHeartbeatClock.nsecsElapsed();
    m_stallHeartbeatClock.restart();
    const qint64 lateNs = sinceLastNs - qint64(kStallHeartbeatMs) * 1'000'000;
    constexpr qint64 kQueueLateNs = 40'000'000;
    if (lateNs >= (m_traceQueue ? kQueueLateNs : kStallHeartbeatLateNs)) {
        logStallTraceLine(QStringLiteral("MAIN_LATE late=%1 wall=%2")
            .arg(lateNs / 1e6, 0, 'f', 1)
            .arg(stallWallTime()));
    } else {
        // The heartbeat rolls a quiet window too, so its count is not held
        // back until the next slow delivery.
        rollStallTraceWindow();
    }
}

void GuiApplication::rollStallTraceWindow()
{
    if (m_stallTraceWindow.nsecsElapsed() < m_stallTraceWindowNs) {
        return;
    }
    if (m_stallTraceSuppressed > 0) {
        qCInfo(lcApp).noquote() << QStringLiteral("MAIN_STALL_SUPPRESSED count=%1")
            .arg(m_stallTraceSuppressed);
    }
    m_stallTraceLines = 0;
    m_stallTraceSuppressed = 0;
    m_stallTraceWindow.restart();
}

void GuiApplication::logStallTraceLine(const QString& line)
{
    // As the remote row trace caps its events: a slow frame repeating every
    // 16 ms would otherwise log a line a frame and disturb what it measures.
    rollStallTraceWindow();
    if (m_stallTraceLines >= kStallTraceLineCap) {
        ++m_stallTraceSuppressed;
        return;
    }
    ++m_stallTraceLines;
    qCInfo(lcApp).noquote() << line;
}

QStringList GuiApplication::formatPaintRateSummary(QList<PaintRateTally> tallies,
                                                   qint64 windowNs,
                                                   int topClasses)
{
    QStringList lines;
    if (windowNs <= 0 || topClasses <= 0) {
        return lines;
    }
    std::sort(tallies.begin(), tallies.end(),
              [](const PaintRateTally& a, const PaintRateTally& b) {
                  if (a.paintNs != b.paintNs) {
                      return a.paintNs > b.paintNs;
                  }
                  return a.className < b.className;
              });
    const double windowS = double(windowNs) / 1e9;
    const qsizetype count = std::min<qsizetype>(tallies.size(), topClasses);
    for (qsizetype index = 0; index < count; ++index) {
        const PaintRateTally& tally = tallies.at(index);
        lines.append(QStringLiteral("PAINT_RATE class=%1 paints_per_s=%2 ms_per_s=%3")
            .arg(tally.className)
            .arg(double(tally.paints) / windowS, 0, 'f', 1)
            .arg(double(tally.paintNs) / 1e6 / windowS, 0, 'f', 2));
    }
    return lines;
}

void GuiApplication::logPaintRateSummary()
{
    const qint64 windowNs = m_paintRateWindow.nsecsElapsed();
    m_paintRateWindow.restart();
    QList<PaintRateTally> tallies;
    tallies.reserve(m_paintTallies.size());
    for (auto it = m_paintTallies.cbegin(); it != m_paintTallies.cend(); ++it) {
        PaintRateTally tally = it.value();
        tally.className = QString::fromLatin1(it.key());
        tallies.append(tally);
    }
    m_paintTallies.clear();
    const QStringList lines = formatPaintRateSummary(tallies, windowNs, kPaintRateTopClasses);
    for (const QString& line : lines) {
        qCInfo(lcApp).noquote() << line;
    }
    if (!m_tracePaintWidgets || windowNs <= 0) {
        return;
    }
    QList<PaintRateTally> widgets = m_paintWidgetTallies.values();
    m_paintWidgetTallies.clear();
    std::sort(widgets.begin(), widgets.end(),
              [](const PaintRateTally& a, const PaintRateTally& b) {
                  return a.paints > b.paints;
              });
    const double windowS = double(windowNs) / 1e9;
    const qsizetype count = std::min<qsizetype>(widgets.size(), kPaintRateTopWidgets);
    for (qsizetype index = 0; index < count; ++index) {
        const PaintRateTally& tally = widgets.at(index);
        qCInfo(lcApp).noquote() << QStringLiteral("PAINT_WIDGET paints_per_s=%1 %2")
            .arg(double(tally.paints) / windowS, 0, 'f', 1)
            .arg(tally.className);
    }
}

bool GuiApplication::applicationQuitInProgress()
{
    const auto* application = qobject_cast<GuiApplication*>(QCoreApplication::instance());
    return application
        && (application->m_quitEventInProgress || application->m_terminalShutdown);
}

bool GuiApplication::event(QEvent* event)
{
    if (event->type() == QEvent::Quit) {
        // QApplication closes top-level widgets before deciding whether Quit
        // succeeds. Installed event filters run before this handler, so station
        // preflight retains its veto. Roll back even for rejected/nested Quit.
        // https://github.com/qt/qtbase/blob/v6.4.0/src/widgets/kernel/qapplication.cpp#L1631
        // https://github.com/qt/qtbase/blob/v6.11.0/src/widgets/kernel/qapplication.cpp#L1678
        QScopedValueRollback<bool> guard(m_quitEventInProgress, true);
        return QApplication::event(event);
    }
    return QApplication::event(event);
}

} // namespace NereusSDR
