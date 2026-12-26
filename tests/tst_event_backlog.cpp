// no-port-check: NereusSDR-original test of EventBacklog: one wake-up at a
// time, the oldest dropped and counted, order kept.
#include <QtTest/QtTest>

#include <memory>
#include <thread>
#include <vector>

#include "core/EventBacklog.h"

using namespace NereusSDR;

namespace {

struct ValueWeight {
    quint64 operator()(int value) const { return quint64(value); }
};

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
