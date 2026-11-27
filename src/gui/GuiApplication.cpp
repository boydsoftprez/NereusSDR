// no-port-check: NereusSDR-original application shutdown boundary.
// Modification history (NereusSDR):
//   2026-10-04 — J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-22 - J.J. Boyd (KG4VCF), AI-assisted via Claude Code: a
//                 main-thread stall trace (slow event deliveries and a
//                 lateness heartbeat) under NEREUS_TRACE_MAIN_STALLS=1;
//                 diagnostics only, capped at 40 lines a 10 s window.
//   2026-11-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 a paint-rate trace under NEREUS_TRACE_PAINT_RATES=1 that
//                 logs each widget class's paints and paint time a second,
//                 top 15 by time, every 10 s; diagnostics only.
//   2026-11-26 - One window flush per spectrum frame: top-level
//                 UpdateRequests go through a FlushPacer (off with
//                 NEREUS_FLUSH_PACING=0), and the paint-rate trace adds
//                 FLUSH_RATE lines. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.

#include "GuiApplication.h"

#include "core/LogCategories.h"

#include <QEvent>
#include <QMetaEnum>
#include <QPointer>
#include <QScopedValueRollback>
#include <QThread>
#include <QWidget>
#include <algorithm>
#include <QTime>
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

// The events that keep a paced window's redraws immediate: a mouse, key,
// wheel or touch event (hover is the mouse moving over a widget).
bool isPacerInputEvent(QEvent::Type type)
{
    switch (type) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseMove:
    case QEvent::HoverEnter:
    case QEvent::HoverLeave:
    case QEvent::HoverMove:
    case QEvent::Enter:
    case QEvent::Leave:
    case QEvent::Wheel:
    case QEvent::KeyPress:
    case QEvent::KeyRelease:
    case QEvent::ShortcutOverride:
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
    case QEvent::TouchCancel:
    case QEvent::TabletPress:
    case QEvent::TabletMove:
    case QEvent::TabletRelease:
        return true;
    default:
        return false;
    }
}

// A top-level the pacer may hold: not a popup, tooltip or menu.
QWidget* pacerTopLevel(QObject* receiver)
{
    if (!receiver->isWidgetType()) {
        return nullptr;
    }
    auto* widget = static_cast<QWidget*>(receiver);
    if (!widget->isWindow()) {
        return nullptr;
    }
    const Qt::WindowType type = widget->windowType();
    if (type == Qt::Popup || type == Qt::ToolTip) {
        return nullptr;
    }
    return widget;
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
    // Register before window shutdown-save handlers. Qt 6.4 emits this
    // from execCleanup after the Quit event returns; Qt 6.11 emits in exit.
    // https://github.com/qt/qtbase/blob/v6.4.0/src/corelib/kernel/qcoreapplication.cpp#L1362
    // https://github.com/qt/qtbase/blob/v6.11.0/src/corelib/kernel/qcoreapplication.cpp#L1505
    connect(this, &QCoreApplication::aboutToQuit, this, [this] {
        m_terminalShutdown = true;
    });

    // Read once: the main-thread stall trace (diagnostics only).
    m_traceMainStalls = qEnvironmentVariableIntValue("NEREUS_TRACE_MAIN_STALLS") == 1;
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
    m_tracePaintRates = qEnvironmentVariableIntValue("NEREUS_TRACE_PAINT_RATES") == 1;
    if (m_tracePaintRates) {
        m_paintRateTimer = new QTimer(this);
        m_paintRateTimer->setInterval(kPaintRateWindowMs);
        connect(m_paintRateTimer, &QTimer::timeout, this, [this] { logPaintRateSummary(); });
        m_paintRateWindow.start();
        m_paintRateTimer->start();
    }
    m_traceNotify = m_traceMainStalls || m_tracePaintRates;

    // One window flush per spectrum frame (FlushPacer.h). On by default on
    // every platform; NEREUS_FLUSH_PACING=0 turns it off for diagnosis.
    m_flushPacerClock.start();
    FlushPacer::Hooks hooks;
    hooks.nowMs = [this] { return m_flushPacerClock.elapsed(); };
    hooks.redeliver = [this](FlushPacer::WindowKey key) { redeliverUpdateRequest(key); };
    hooks.armHoldTimer = [this](FlushPacer::WindowKey key, int delayMs) {
        armPacerHoldTimer(key, delayMs);
    };
    m_flushPacer = std::make_unique<FlushPacer>(std::move(hooks));
    m_flushPacer->setEnabled(qEnvironmentVariable("NEREUS_FLUSH_PACING") != QLatin1String("0"));
}

bool GuiApplication::notify(QObject* receiver, QEvent* event)
{
    // Only windows whose spectrum asked for a frame are paced; with none
    // this is one empty-hash test.
    if (receiver != nullptr && event != nullptr && !m_pacedWindows.isEmpty()) {
        const QEvent::Type type = event->type();
        if (type == QEvent::UpdateRequest) {
            if (!admitUpdateRequest(receiver)) {
                // Held: the pacer redelivers it with the next frame or
                // within kMaxHoldMs.
                return true;
            }
        } else if (isPacerInputEvent(type)) {
            notePacerInput(receiver);
        } else if (type == QEvent::Hide) {
            notePacerHide(receiver);
        }
    }
    if (!m_traceNotify) {
        return QApplication::notify(receiver, event);
    }
    return notifyTraced(receiver, event);
}

void GuiApplication::notePacerFrame(QWidget* window)
{
    auto* application = qobject_cast<GuiApplication*>(QCoreApplication::instance());
    if (application == nullptr || window == nullptr || !application->m_flushPacer) {
        return;
    }
    if (pacerTopLevel(window) == nullptr) {
        return;
    }
    application->registerPacedWindow(window);
    application->m_flushPacer->notePacerFrame(window);
}

void GuiApplication::registerPacedWindow(QWidget* window)
{
    if (m_pacedWindows.contains(window)) {
        return;
    }
    const FlushPacer::WindowKey key = window;
    PacedWindow& paced = m_pacedWindows[key];
    paced.window = window;
    paced.destroyedConnection = connect(window, &QObject::destroyed, this, [this, key] {
        // The window is gone: nothing to redeliver to.
        m_pacedWindows.remove(key);
        m_flushPacer->forgetWindow(key);
    });
}

bool GuiApplication::admitUpdateRequest(QObject* receiver)
{
    QWidget* window = pacerTopLevel(receiver);
    if (window == nullptr) {
        return true;
    }
    return m_flushPacer->admit(window);
}

void GuiApplication::notePacerInput(QObject* receiver)
{
    if (!receiver->isWidgetType()) {
        return;
    }
    QWidget* window = static_cast<QWidget*>(receiver)->window();
    if (window != nullptr && m_pacedWindows.contains(window)) {
        m_flushPacer->noteInput(window);
    }
}

void GuiApplication::notePacerHide(QObject* receiver)
{
    QWidget* window = pacerTopLevel(receiver);
    if (window == nullptr || !m_pacedWindows.contains(window)) {
        return;
    }
    // Hidden or closed: release what is held (the redelivery goes out
    // while the window is still known) and start over when its spectrum
    // next asks for a frame.
    m_flushPacer->forgetWindow(window);
    const PacedWindow paced = m_pacedWindows.take(window);
    disconnect(paced.destroyedConnection);
    if (paced.holdTimer) {
        paced.holdTimer->stop();
        paced.holdTimer->deleteLater();
    }
}

void GuiApplication::redeliverUpdateRequest(FlushPacer::WindowKey key)
{
    const auto it = m_pacedWindows.constFind(key);
    if (it == m_pacedWindows.cend() || !it->window) {
        return;
    }
    // Posted at the priority Qt posts its own with
    // (QWidgetRepaintManager::sendUpdateRequest), so it goes out after the
    // frame's update() in this pass. Qt still counts its request as out
    // (the held one), so this one delivery is the flush and clears that.
    QCoreApplication::postEvent(it->window.data(),
                                std::make_unique<QEvent>(QEvent::UpdateRequest).release(),
                                Qt::LowEventPriority);
}

void GuiApplication::armPacerHoldTimer(FlushPacer::WindowKey key, int delayMs)
{
    const auto it = m_pacedWindows.find(key);
    if (it == m_pacedWindows.end() || !it->window) {
        return;
    }
    if (!it->holdTimer) {
        // One single-shot timer per window, owned by the window.
        auto* timer = new QTimer(it->window.data());
        timer->setSingleShot(true);
        timer->setTimerType(Qt::PreciseTimer);
        connect(timer, &QTimer::timeout, this, [this, key] { m_flushPacer->onHoldTimeout(key); });
        it->holdTimer = timer;
    }
    it->holdTimer->start(delayMs);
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

    if (timePaint) {
        PaintRateTally& tally = m_paintTallies[className];
        ++tally.paints;
        tally.paintNs += std::max<qint64>(0, elapsedNs - m_paintNestedNs);
        m_paintNestedNs = outerNestedPaintNs + elapsedNs;
    }

    if (!m_traceMainStalls || elapsedNs < kMainStallLogNs) {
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
    logStallTraceLine(line);
    return result;
}

void GuiApplication::onStallHeartbeat()
{
    const qint64 sinceLastNs = m_stallHeartbeatClock.nsecsElapsed();
    m_stallHeartbeatClock.restart();
    const qint64 lateNs = sinceLastNs - qint64(kStallHeartbeatMs) * 1'000'000;
    if (lateNs >= kStallHeartbeatLateNs) {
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
    logFlushRateSummary(windowNs);
}

void GuiApplication::logFlushRateSummary(qint64 windowNs)
{
    if (!m_flushPacer || windowNs <= 0) {
        return;
    }
    const double windowS = double(windowNs) / 1e9;
    const QHash<FlushPacer::WindowKey, FlushPacer::WindowCounts> counts = m_flushPacer->takeCounts();
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        const auto paced = m_pacedWindows.constFind(it.key());
        if (paced == m_pacedWindows.cend() || !paced->window) {
            continue;
        }
        QString name = paced->window->objectName();
        if (name.isEmpty()) {
            name = QString::fromLatin1(paced->window->metaObject()->className());
        }
        qCInfo(lcApp).noquote() << QStringLiteral("FLUSH_RATE window=%1 flushes_per_s=%2 held_per_s=%3")
            .arg(name)
            .arg(double(it->flushes) / windowS, 0, 'f', 1)
            .arg(double(it->held) / windowS, 0, 'f', 1);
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
