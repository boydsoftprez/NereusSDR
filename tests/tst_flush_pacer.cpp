// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-11-26 - One window flush per spectrum frame: the pacer's decisions
//                on an injected clock, and an offscreen window's flushes
//                through GuiApplication. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
#include <QtTest>
#include <QEvent>
#include <QEventLoop>
#include <QList>
#include <QPainter>
#include <QTimer>
#include <QWidget>

#include <algorithm>

#include "gui/FlushPacer.h"
#include "gui/GuiApplication.h"

using namespace NereusSDR;

namespace {

// The pacer on a fake clock, with Qt's one-request-out rule modeled: a
// widget's update() posts an UpdateRequest only when none is out, and a
// held one stays out until it is delivered.
class PacerSim
{
public:
    PacerSim()
        : pacer(makeHooks())
    {
    }

    // A raster widget calls update() at t.
    void rasterUpdate(qint64 t)
    {
        advanceTo(t);
        post();
    }

    // The spectrum asks for a frame at t, as SpectrumWidget does: tell the
    // pacer, then update(). A redelivery is posted, so it goes out after.
    void frame(qint64 t)
    {
        advanceTo(t);
        pacer.notePacerFrame(kWindow);
        post();
        drainRedeliveries();
    }

    void input(qint64 t)
    {
        advanceTo(t);
        pacer.noteInput(kWindow);
        drainRedeliveries();
    }

    // Runs the clock to t, firing the hold timer on the way.
    void advanceTo(qint64 t)
    {
        while (holdDeadline >= 0 && holdDeadline <= t) {
            now = holdDeadline;
            holdDeadline = -1;
            pacer.onHoldTimeout(kWindow);
            drainRedeliveries();
        }
        now = t;
    }

    static inline const int kWindowObject = 0;
    static constexpr FlushPacer::WindowKey kWindow = &kWindowObject;

    qint64 now = 0;
    qint64 holdDeadline = -1;
    int timerArms = 0;
    bool requestOut = false;
    QList<qint64> deliveries;
    QList<FlushPacer::WindowKey> redeliveries;
    FlushPacer pacer;

private:
    FlushPacer::Hooks makeHooks()
    {
        FlushPacer::Hooks hooks;
        hooks.nowMs = [this] { return now; };
        hooks.redeliver = [this](FlushPacer::WindowKey key) { redeliveries.append(key); };
        hooks.armHoldTimer = [this](FlushPacer::WindowKey, int delayMs) {
            // One timer per window: arming again restarts it.
            holdDeadline = now + delayMs;
            ++timerArms;
        };
        return hooks;
    }

    void post()
    {
        if (requestOut) {
            return;
        }
        requestOut = true;
        deliver();
    }

    void deliver()
    {
        if (pacer.admit(kWindow)) {
            deliveries.append(now);
            requestOut = false;
        }
    }

    void drainRedeliveries()
    {
        while (!redeliveries.isEmpty()) {
            redeliveries.takeFirst();
            deliver();
        }
    }
};

// A child that counts its paints.
class CountingWidget : public QWidget
{
public:
    using QWidget::QWidget;
    int paints = 0;

protected:
    void paintEvent(QPaintEvent*) override
    {
        ++paints;
        QPainter painter(this);
        painter.fillRect(rect(), QColor(40, 90, 160));
    }
};

// Counts the UpdateRequests that reach the top-level (an event filter runs
// inside QApplication::notify, after the pacer has let one through).
class UpdateRequestCounter : public QObject
{
public:
    int count = 0;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::UpdateRequest) {
            ++count;
        }
        return QObject::eventFilter(watched, event);
    }
};

struct FlushRun {
    int flushes = 0;
    int frames = 0;
    int updatesA = 0;
    int updatesB = 0;
    int paintsA = 0;
    int paintsB = 0;
    int paintsSpectrum = 0;
};

// An offscreen top-level with a stand-in spectrum asking for a frame every
// 20 ms and two children updated every 23 ms and 31 ms, for 1 s.
FlushRun runWindow(const char* pacingValue)
{
    if (pacingValue != nullptr) {
        qputenv("NEREUS_FLUSH_PACING", pacingValue);
    } else {
        qunsetenv("NEREUS_FLUSH_PACING");
    }
    int argc = 1;
    char arg0[] = "tst_flush_pacer";
    char* argv[] = {arg0, nullptr};
    FlushRun run;
    {
        GuiApplication app(argc, argv);
        QWidget top;
        top.setObjectName(QStringLiteral("pacedTop"));
        top.resize(320, 120);
        CountingWidget spectrum(&top);
        spectrum.setGeometry(0, 0, 320, 40);
        CountingWidget childA(&top);
        childA.setGeometry(0, 40, 160, 80);
        CountingWidget childB(&top);
        childB.setGeometry(160, 40, 160, 80);
        top.show();
        if (!QTest::qWaitForWindowExposed(&top)) {
            qunsetenv("NEREUS_FLUSH_PACING");
            return run;
        }
        QTest::qWait(50);

        UpdateRequestCounter counter;
        top.installEventFilter(&counter);
        spectrum.paints = 0;
        childA.paints = 0;
        childB.paints = 0;

        QTimer frameTimer;
        frameTimer.setTimerType(Qt::PreciseTimer);
        frameTimer.setInterval(20);
        QObject::connect(&frameTimer, &QTimer::timeout, &top, [&] {
            ++run.frames;
            GuiApplication::notePacerFrame(&top);
            spectrum.update();
        });
        QTimer timerA;
        timerA.setTimerType(Qt::PreciseTimer);
        timerA.setInterval(23);
        QObject::connect(&timerA, &QTimer::timeout, &top, [&] {
            ++run.updatesA;
            childA.update();
        });
        QTimer timerB;
        timerB.setTimerType(Qt::PreciseTimer);
        timerB.setInterval(31);
        QObject::connect(&timerB, &QTimer::timeout, &top, [&] {
            ++run.updatesB;
            childB.update();
        });
        frameTimer.start();
        timerA.start();
        timerB.start();
        QEventLoop loop;
        QTimer::singleShot(1000, &loop, &QEventLoop::quit);
        loop.exec();
        frameTimer.stop();
        timerA.stop();
        timerB.stop();
        // Let what is held go out, then count.
        QTest::qWait(FlushPacer::kMaxHoldMs * 2);
        top.removeEventFilter(&counter);
        run.flushes = counter.count;
        run.paintsA = childA.paints;
        run.paintsB = childB.paints;
        run.paintsSpectrum = spectrum.paints;
    }
    qunsetenv("NEREUS_FLUSH_PACING");
    return run;
}

QString describe(const FlushRun& run)
{
    return QStringLiteral("flushes=%1 frames=%2 updatesA=%3 paintsA=%4 updatesB=%5 paintsB=%6 paintsSpectrum=%7")
        .arg(run.flushes).arg(run.frames).arg(run.updatesA).arg(run.paintsA)
        .arg(run.updatesB).arg(run.paintsB).arg(run.paintsSpectrum);
}

// A child capped by the frames paints at least 90% of what it could
// (its own updates or the frames, whichever is fewer) and no more than the
// frames plus 10%.
bool childKeepsPainting(int paints, int updates, int frames)
{
    const int capped = std::min(updates, frames);
    return paints * 10 >= capped * 9 && paints * 10 <= frames * 11;
}

} // namespace

class TestFlushPacer : public QObject
{
    Q_OBJECT

private slots:
    void deliversOnlyAtFrameTimes()
    {
        PacerSim sim;
        sim.frame(0);
        sim.rasterUpdate(7);
        sim.rasterUpdate(13);
        sim.frame(20);
        sim.rasterUpdate(23);
        sim.rasterUpdate(31);
        sim.frame(40);
        sim.rasterUpdate(47);
        sim.frame(60);
        // A timer armed for an earlier hold finds nothing held.
        sim.advanceTo(200);
        QCOMPARE(sim.deliveries, (QList<qint64>{0, 20, 40, 60}));
        QCOMPARE(sim.timerArms, 3);
        QVERIFY(!sim.pacer.isHolding(PacerSim::kWindow));
        QVERIFY(!sim.requestOut);
    }

    void lastRequestGoesOutAtTheHoldLimitWithoutAFrame()
    {
        PacerSim sim;
        sim.frame(0);
        sim.rasterUpdate(7);
        sim.frame(20);
        sim.rasterUpdate(23);
        sim.frame(40);
        sim.rasterUpdate(47);
        sim.advanceTo(200);
        QCOMPARE(sim.deliveries, (QList<qint64>{0, 20, 40, 72}));
    }

    void heldRequestGoesOutAtFirstHoldPlus25()
    {
        PacerSim sim;
        sim.frame(0);
        sim.rasterUpdate(7);
        QVERIFY(sim.pacer.isHolding(PacerSim::kWindow));
        sim.advanceTo(31);
        QCOMPARE(sim.deliveries, (QList<qint64>{0}));
        sim.advanceTo(100);
        QCOMPARE(sim.deliveries, (QList<qint64>{0, 7 + FlushPacer::kMaxHoldMs}));
    }

    void windowWithoutFramesFor300MsIsNotPaced()
    {
        PacerSim sim;
        sim.frame(0);
        sim.advanceTo(300);
        QVERIFY(!sim.pacer.isPaced(PacerSim::kWindow));
        sim.rasterUpdate(300);
        sim.rasterUpdate(307);
        sim.rasterUpdate(313);
        QCOMPARE(sim.deliveries, (QList<qint64>{0, 300, 307, 313}));
        QCOMPARE(sim.timerArms, 0);
    }

    void inputKeepsRedrawsImmediateFor100Ms()
    {
        PacerSim sim;
        sim.frame(0);
        sim.frame(20);
        sim.frame(40);
        sim.input(50);
        sim.rasterUpdate(60);
        QCOMPARE(sim.deliveries, (QList<qint64>{0, 20, 40, 60}));
        sim.rasterUpdate(160);
        QVERIFY(sim.pacer.isPaced(PacerSim::kWindow));
        QVERIFY(sim.pacer.isHolding(PacerSim::kWindow));
        sim.advanceTo(300);
        QCOMPARE(sim.deliveries, (QList<qint64>{0, 20, 40, 60, 160 + FlushPacer::kMaxHoldMs}));
    }

    void inputReleasesWhatIsHeld()
    {
        PacerSim sim;
        sim.frame(0);
        sim.rasterUpdate(7);
        sim.input(10);
        QCOMPARE(sim.deliveries, (QList<qint64>{0, 10}));
    }

    void disabledDeliversEverythingAtOnce()
    {
        PacerSim sim;
        sim.pacer.setEnabled(false);
        sim.frame(0);
        sim.rasterUpdate(7);
        sim.rasterUpdate(13);
        QCOMPARE(sim.deliveries, (QList<qint64>{0, 7, 13}));
        const auto counts = sim.pacer.takeCounts();
        QCOMPARE(counts.value(PacerSim::kWindow).flushes, 3);
        QCOMPARE(counts.value(PacerSim::kWindow).held, 0);
    }

    void unknownWindowIsNeverHeld()
    {
        PacerSim sim;
        sim.rasterUpdate(7);
        sim.rasterUpdate(13);
        QCOMPARE(sim.deliveries, (QList<qint64>{7, 13}));
        QVERIFY(!sim.pacer.knowsWindow(PacerSim::kWindow));
    }

    void forgettingAWindowReleasesWhatIsHeld()
    {
        PacerSim sim;
        sim.frame(0);
        sim.rasterUpdate(7);
        sim.pacer.forgetWindow(PacerSim::kWindow);
        QVERIFY(!sim.pacer.knowsWindow(PacerSim::kWindow));
        QCOMPARE(sim.redeliveries.size(), 1);
        sim.advanceTo(8);
        // The redelivery reaches admit() as an unknown window: delivered.
        QVERIFY(sim.pacer.admit(PacerSim::kWindow));
    }

    void countsFlushesAndHolds()
    {
        PacerSim sim;
        sim.frame(0);
        sim.rasterUpdate(7);
        sim.frame(20);
        const auto counts = sim.pacer.takeCounts();
        QCOMPARE(counts.value(PacerSim::kWindow).flushes, 2);
        QCOMPARE(counts.value(PacerSim::kWindow).held, 1);
        QCOMPARE(sim.pacer.takeCounts().value(PacerSim::kWindow).flushes, 0);
    }

    void windowFlushesOncePerFrameAndChildrenKeepPainting()
    {
        const FlushRun paced = runWindow(nullptr);
        QVERIFY2(paced.frames > 30, qPrintable(describe(paced)));
        QVERIFY2(paced.flushes * 10 <= paced.frames * 11, qPrintable(describe(paced)));
        QVERIFY2(childKeepsPainting(paced.paintsA, paced.updatesA, paced.frames),
                 qPrintable(describe(paced)));
        QVERIFY2(childKeepsPainting(paced.paintsB, paced.updatesB, paced.frames),
                 qPrintable(describe(paced)));
        QVERIFY2(childKeepsPainting(paced.paintsSpectrum, paced.frames, paced.frames),
                 qPrintable(describe(paced)));

        const FlushRun unpaced = runWindow("0");
        QVERIFY2(unpaced.flushes >= paced.flushes + 1,
                 qPrintable(QStringLiteral("paced: %1; unpaced: %2")
                     .arg(describe(paced), describe(unpaced))));
        qInfo().noquote() << "paced:" << describe(paced);
        qInfo().noquote() << "unpaced:" << describe(unpaced);
    }
};

int main(int argc, char** argv)
{
    TestFlushPacer test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_flush_pacer.moc"
