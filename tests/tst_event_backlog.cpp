// no-port-check: NereusSDR-original test of EventBacklog: one wake-up at a
// time, the oldest dropped and counted, order kept.
#include <QtTest/QtTest>

#include <atomic>
#include <memory>
#include <thread>
#include <vector>

#include "core/EventBacklog.h"
#include "core/ProgramStopWatch.h"

using namespace NereusSDR;

namespace {

struct ValueWeight {
    quint64 operator()(int value) const { return quint64(value); }
};

std::chrono::steady_clock::time_point g_now{std::chrono::hours(1)};
std::chrono::steady_clock::time_point testNow() { return g_now; }
void pass(int ms) { g_now += std::chrono::milliseconds(ms); }

struct MetaCallCounter : QObject {
    int count{0};
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::MetaCall) { ++count; }
        return false;
    }
};

} // namespace

class TestEventBacklog : public QObject {
    Q_OBJECT
private slots:
    // The whole program was stopped, so the levels made then are stamped with
    // the time it went on. An off passes at once; an on waits, and counts only
    // if it is the newest level once the program has caught up.
    void aPressFromAStopOfTheProgram_data()
    {
        QTest::addColumn<bool>("onBefore");
        QTest::addColumn<QList<bool>>("levels");
        QTest::addColumn<QList<bool>>("atOnce");
        QTest::addColumn<QList<bool>>("later");
        using L = QList<bool>;
        QTest::newRow("a tap") << false << L{true, false} << L{false} << L{};
        QTest::newRow("two taps") << false << L{true, false, true, false} << L{false, false} << L{};
        QTest::newRow("still held") << false << L{true} << L{} << L{true};
        QTest::newRow("a tap, then held") << false << L{true, false, true} << L{false} << L{true};
        QTest::newRow("a release") << true << L{false} << L{false} << L{};
        QTest::newRow("let go and pressed again") << true << L{false, true} << L{false} << L{true};
    }
    void aPressFromAStopOfTheProgram()
    {
        QFETCH(bool, onBefore);
        QFETCH(QList<bool>, levels);
        QFETCH(QList<bool>, atOnce);
        QFETCH(QList<bool>, later);
        ProgramStopWatch program(&testNow);
        program.becomeThePrograms();
        program.beat();
        QObject context;
        QList<bool> seen;
        QList<bool> old;
        const auto line = makeLevelBacklog(&context, 16, kOldPressLimit, [&](bool on, bool isOld) {
            seen.append(on);
            old.append(isOld);
        }, Qt::QueuedConnection, &testNow);
        line->push(onBefore);
        QCoreApplication::processEvents();
        QCOMPARE(seen, QList<bool>{onBefore});
        seen.clear();
        old.clear();

        pass(1500);
        for (const bool level : levels) { line->push(level); }
        QCoreApplication::processEvents();
        QCOMPARE(seen, atOnce);
        // Its thread beats now, and the program catches up.
        program.beat();
        pass(200);
        program.beat();
        QTest::qWait(60);
        QCOMPARE(seen, atOnce);
        pass(100);
        program.beat();
        QTest::qWait(60);
        QCOMPARE(seen, atOnce + later);
        if (!later.isEmpty()) { QVERIFY(old.last()); }

        // A press made now counts at once.
        seen.clear();
        line->push(true);
        line->push(false);
        QCoreApplication::processEvents();
        QCOMPARE(seen, (QList<bool>{true, false}));
    }

    // A press made and let go in a hold-up is told apart from none.
    void aPressAlreadyOverIsTold_data()
    {
        QTest::addColumn<bool>("onBefore");
        QTest::addColumn<QList<bool>>("levels");
        QTest::addColumn<bool>("told");
        QTest::newRow("a tap") << false << QList<bool>{true, false} << true;
        QTest::newRow("no press") << false << QList<bool>{false, false} << false;
        QTest::newRow("still held") << false << QList<bool>{true, false, true} << false;
        QTest::newRow("let go") << true << QList<bool>{true, false} << false;
    }
    void aPressAlreadyOverIsTold()
    {
        QFETCH(bool, onBefore);
        QFETCH(QList<bool>, levels);
        QFETCH(bool, told);
        QObject context;
        QList<bool> seen;
        const auto line = makeLevelBacklog(&context, 16, kOldPressLimit,
                                           [&](bool, bool, bool over) { seen.append(over); },
                                           Qt::QueuedConnection, &testNow);
        line->push(onBefore);
        QCoreApplication::processEvents();
        for (const bool level : levels) { line->push(level); }
        pass(300);
        QCoreApplication::processEvents();
        QCOMPARE(seen, (QList<bool>{false, told}));
        // Handed over in time, a tap is a tap.
        line->push(false);
        line->push(true);
        line->push(false);
        QCoreApplication::processEvents();
        QCOMPARE(seen.count(true), told ? 1 : 0);
    }

    // A release that comes while the press is held back: nothing keys.
    void aReleaseEndsAPressHeldBack()
    {
        ProgramStopWatch program(&testNow);
        program.becomeThePrograms();
        program.beat();
        QObject context;
        QList<bool> seen;
        const auto line = makeLevelBacklog(&context, 16, kOldPressLimit,
                                           [&](bool on) { seen.append(on); }, Qt::QueuedConnection,
                                           &testNow);
        pass(1500);
        program.beat();
        line->push(true);
        QTest::qWait(40);
        line->push(false);
        pass(300);
        program.beat();
        QTest::qWait(60);
        QCOMPARE(seen, QList<bool>{false});
    }

    // On its own thread. A busy test program may miss a beat, so only what
    // must come in the end is asked.
    void theProgramsWatchBeats()
    {
        QVERIFY(!ProgramStopWatch::programCatchingUp());
        {
            ProgramStopWatch program;
            program.start();
            QCOMPARE(ProgramStopWatch::program(), &program);
            QTest::qWait(400);
            QTRY_VERIFY(!program.catchingUp());
        }
        QVERIFY(ProgramStopWatch::program() == nullptr);
    }

    void theReadersOwnThreadIsServedAtOnce()
    {
        QObject context;
        std::vector<int> seen;
        const auto backlog = makeEventBacklog<int>(&context, 4, [&](int v) { seen.push_back(v); });
        backlog->push(1);
        QCOMPARE(seen, (std::vector<int>{1}));
        backlog->push(2);
        QCOMPARE(seen, (std::vector<int>{1, 2}));
        QCOMPARE(backlog->dropped(), quint64(0));
    }

    void aHeldReaderGetsTheNewestInOrderFromOneWake()
    {
        QObject context;
        MetaCallCounter counter;
        context.installEventFilter(&counter);
        std::vector<int> seen;
        const auto backlog = makeEventBacklog<int, ValueWeight>(
            &context, 8, [&](int v) { seen.push_back(v); });
        QCOMPARE(backlog->capacity(), std::size_t(8));
        std::thread([&] { for (int i = 1; i <= 20; ++i) { backlog->push(i); } }).join();
        QCoreApplication::processEvents();
        QCOMPARE(counter.count, 1);
        QCOMPARE(seen, (std::vector<int>{13, 14, 15, 16, 17, 18, 19, 20}));
        QCOMPARE(backlog->dropped(), quint64(12 * 13 / 2));

        std::thread([&] { backlog->push(21); }).join();
        QCoreApplication::processEvents();
        QCOMPARE(counter.count, 2);
        QCOMPARE(seen.back(), 21);
    }

    void everyItemIsReadOrCountedWhileBothThreadsRun()
    {
        QObject context;
        constexpr int kItems = 200000;
        int read = 0;
        int last = 0;
        bool ordered = true;
        const auto backlog = makeEventBacklog<int>(&context, 64, [&](int v) {
            ordered = ordered && v > last;
            last = v;
            ++read;
        });
        std::thread writer([&] { for (int i = 1; i <= kItems; ++i) { backlog->push(i); } });
        while (last != kItems && ordered) { QCoreApplication::processEvents(); }
        writer.join();
        QVERIFY(ordered);
        QCOMPARE(quint64(read) + backlog->dropped(), quint64(kItems));
    }

    // A full store all the time, and a reader often inside the cell the next
    // item needs: the last item still arrives, last and once.
    void theNewestIsNeverLost()
    {
        for (int round = 0; round < 20; ++round) {
            QObject context;
            constexpr int kItems = 20000;
            int read = 0;
            int last = 0;
            bool ordered = true;
            const auto backlog = makeEventBacklog<int>(&context, 2, [&](int v) {
                ordered = ordered && v > last;
                last = v;
                ++read;
            });
            std::atomic<bool> done{false};
            std::thread writer([&] {
                for (int i = 1; i <= kItems; ++i) { backlog->push(i); }
                done = true;
            });
            while (!done) { QCoreApplication::processEvents(); }
            writer.join();
            QCoreApplication::processEvents();
            QCoreApplication::processEvents();
            QVERIFY(ordered);
            QCOMPARE(last, kItems);
            QCOMPARE(quint64(read) + backlog->dropped(), quint64(kItems));
        }
    }

    void onlyTheNewestValueWaits()
    {
        QObject context;
        MetaCallCounter counter;
        context.installEventFilter(&counter);
        std::vector<float> seen;
        const auto value = makeLatestValue<float>(&context, [&](float v) { seen.push_back(v); });
        value->push(1.0f);
        QCOMPARE(seen, (std::vector<float>{1.0f}));
        std::thread([&] { for (int i = 2; i <= 50; ++i) { value->push(float(i)); } }).join();
        QCoreApplication::processEvents();
        QCOMPARE(counter.count, 1);
        QCOMPARE(seen, (std::vector<float>{1.0f, 50.0f}));
    }

    // Frames and rows of one pan: under the limit each keeps its place.
    void framesKeepTheirPlacesBetweenEachOther()
    {
        QObject context;
        QStringList seen;
        const auto frames = makeFrameBacklog<int>(&context, 8, [&](int v) {
            seen << QStringLiteral("f%1").arg(v);
        });
        const auto rows = makeFrameBacklog<int>(&context, 8, [&](int v) {
            seen << QStringLiteral("r%1").arg(v);
        });
        QStringList sent;
        std::thread([&] {
            for (int i = 0; i < 8; ++i) {
                frames->push(i, 8);
                rows->push(i, 8);
                sent << QStringLiteral("f%1").arg(i) << QStringLiteral("r%1").arg(i);
            }
        }).join();
        QCoreApplication::processEvents();
        QCOMPARE(seen, sent);
        QCOMPARE(frames->dropped(), quint64(0));
        QCOMPARE(rows->dropped(), quint64(0));
    }

    void framesStopAtTheLimitAndTheNewestStay()
    {
        QObject context;
        MetaCallCounter counter;
        context.installEventFilter(&counter);
        std::vector<int> seen;
        const auto frames = makeFrameBacklog<int>(&context, 120, [&](int v) { seen.push_back(v); });
        const auto send = [&](int first, int last, std::size_t limit) {
            std::thread([&, first, last, limit] {
                for (int i = first; i <= last; ++i) { frames->push(i, limit); }
            }).join();
            QCoreApplication::processEvents();
        };
        send(1, 5000, 60);
        QCOMPARE(counter.count, 60);
        QCOMPARE(int(seen.size()), 60);
        QCOMPARE(seen.front(), 4941);
        QCOMPARE(seen.back(), 5000);
        QCOMPARE(frames->dropped(), quint64(4940));
        // Then as before, at another frame rate too.
        send(5001, 5100, 120);
        QCOMPARE(int(seen.size()), 160);
        QCOMPARE(seen.back(), 5100);
        QCOMPARE(frames->dropped(), quint64(4940));
    }

    void aReaderThatGoesInsideItsHandlerIsLeftAlone()
    {
        auto context = std::make_unique<QObject>();
        int read = 0;
        const auto backlog = makeEventBacklog<int>(context.get(), 8, [&](int) {
            ++read;
            context.reset();
        });
        std::thread([&] { backlog->push(1); backlog->push(2); }).join();
        QCoreApplication::processEvents();
        QCOMPARE(read, 1);
        backlog->push(3);
        QCoreApplication::processEvents();
        QCOMPARE(read, 1);
    }

    void whatWaitsGoesWithTheBacklog()
    {
        QObject context;
        int read = 0;
        auto backlog = makeEventBacklog<int>(&context, 8, [&](int) { ++read; });
        std::thread([&] { backlog->push(1); }).join();
        backlog.reset();
        QCoreApplication::processEvents();
        QCOMPARE(read, 0);
    }
};

QTEST_GUILESS_MAIN(TestEventBacklog)
#include "tst_event_backlog.moc"
