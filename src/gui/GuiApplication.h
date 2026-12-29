#pragma once
// no-port-check: NereusSDR-original application shutdown boundary.
// Modification history (NereusSDR):
//   2026-12-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 installs ChildWindowDpiFilter on Windows.
//   2026-10-04 — J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-22 - J.J. Boyd (KG4VCF), AI-assisted via Claude Code: a
//                 main-thread stall trace (slow event deliveries and a
//                 lateness heartbeat) under NEREUS_TRACE_MAIN_STALLS=1;
//                 diagnostics only, capped at 40 lines a 10 s window.
//   2026-11-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 a paint-rate trace under NEREUS_TRACE_PAINT_RATES=1 that
//                 logs each widget class's paints and paint time a second,
//                 top 15 by time, every 10 s; diagnostics only.

#include <QApplication>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <memory>

class QTimer;

namespace NereusSDR {

#ifdef Q_OS_WIN
class ChildWindowDpiFilter;
#endif

class GuiApplication : public QApplication
{
    Q_OBJECT

public:
    GuiApplication(int& argc, char** argv);
    ~GuiApplication() override;
    static bool applicationQuitInProgress();

    // With NEREUS_TRACE_MAIN_STALLS=1 (read once at construction), times
    // each event delivery on the GUI thread and logs a MAIN_STALL line for
    // one of 12 ms or more. With this trace and the paint-rate trace below
    // both off, it is a straight call to QApplication.
    bool notify(QObject* receiver, QEvent* event) override;

    // MAIN_STALL and MAIN_LATE share one budget: at most this many lines a
    // window, then a MAIN_STALL_SUPPRESSED count=<n> line as the window rolls.
    static constexpr int kStallTraceLineCap = 40;
    static constexpr qint64 kStallTraceWindowNs = 10'000'000'000LL;
    // Tests shorten the window to see it roll.
    void setStallTraceWindowNsForTest(qint64 windowNs) { m_stallTraceWindowNs = windowNs; }

    // With NEREUS_TRACE_PAINT_RATES=1 (read once at construction), times
    // each QEvent::Paint delivered to a widget on the GUI thread, by the
    // receiver's class name (a QRhiWidget subclass shows under its own
    // name), and logs a PAINT_RATE summary every window.
    static constexpr int kPaintRateWindowMs = 10'000;
    static constexpr int kPaintRateTopClasses = 15;
    // With NEREUS_TRACE_PAINT_RATES=2, also one "PAINT_WIDGET" line per
    // widget for the busiest widgets by paint count: its ancestor path and
    // its rectangle in window coordinates, to find which one redraws.
    static constexpr int kPaintRateTopWidgets = 25;

    struct PaintRateTally {
        QString className;
        qint64 paints = 0;
        // Time inside the class's own paint deliveries, less any paint
        // nested inside them.
        qint64 paintNs = 0;
    };

    // One "PAINT_RATE class=<name> paints_per_s=<n.n> ms_per_s=<n.nn>" line
    // per class, the topClasses classes with the most paint time first
    // (ties by name), rates over windowNs. Empty for no tallies or a
    // non-positive window.
    static QStringList formatPaintRateSummary(QList<PaintRateTally> tallies,
                                              qint64 windowNs,
                                              int topClasses);

protected:
    bool event(QEvent* event) override;

private:
    bool notifyTraced(QObject* receiver, QEvent* event);
    void onStallHeartbeat();
    void rollStallTraceWindow();
    void logStallTraceLine(const QString& line);
    void logPaintRateSummary();

#ifdef Q_OS_WIN
    std::unique_ptr<ChildWindowDpiFilter> m_childWindowDpiFilter;
#endif

    // Either trace on: notify takes the traced path.
    bool m_traceNotify = false;
    bool m_traceMainStalls = false;
    bool m_traceQueue = false;
    qint64 m_nestedDeliveryNs = 0;
    bool m_tracePaintRates = false;
    // Keyed by the metaobject's static class name.
    QHash<const char*, PaintRateTally> m_paintTallies;
    bool m_tracePaintWidgets = false;
    // Keyed by widget address; the tally's className holds the description
    // taken at its first paint in the window.
    QHash<const QObject*, PaintRateTally> m_paintWidgetTallies;
    qint64 m_paintNestedNs = 0;
    QTimer* m_paintRateTimer = nullptr;
    QElapsedTimer m_paintRateWindow;
    int m_stallDepth = 0;
    QTimer* m_stallHeartbeat = nullptr;
    QElapsedTimer m_stallHeartbeatClock;
    QElapsedTimer m_stallTraceWindow;
    qint64 m_stallTraceWindowNs = kStallTraceWindowNs;
    int m_stallTraceLines = 0;
    int m_stallTraceSuppressed = 0;
    bool m_quitEventInProgress = false;
    bool m_terminalShutdown = false;
};

} // namespace NereusSDR
