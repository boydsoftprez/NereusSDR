// no-port-check: NereusSDR-original unit test. It drives RxDspWorker on its
// own thread with stamped I/Q batches to prove the receive input delay stays
// bounded when processing is slower than real time (R-R3-40).
//
// tests/tst_rx_dsp_worker_input_delay.cpp
//
// Each batch carries the ReceiverManager::enqueueClockNs() time it was
// queued, exactly as ReceiverManager::iqDataForReceiverStamped delivers it
// in production through a queued connection. The worker's test-only
// processing delay makes every processed batch take twice its own span, so
// without the bound the wait before processing grows by one second per
// second of input.
//
// 2026-11-30: the same bound on the DSP feed. Each batch is written into
// the stream's IqFeed ring with its stamp, as ReceiverManager::feedIqData
// does, and the worker is woken once per input block (drainIqFeedStream);
// the processing delay is then per block. J.J. Boyd (KG4VCF), AI-assisted
// via Anthropic Claude Code.

#include <QtTest/QtTest>
#include "RealtimeTestLoad.h"
#include <QObject>
#include <QRegularExpression>
#include <QThread>
#include <QVector>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

#include "core/IqFeedRing.h"
#include "core/ReceiverManager.h"
#include "models/RxDspWorker.h"

using namespace NereusSDR;

namespace {

using Clock = std::chrono::steady_clock;

// 48 kHz stream: drain size 64 (64 * 48000 / 48000), so a 480-sample batch
// spans 10 ms of input.
constexpr int kInSize = 64;
constexpr int kBatchSamples = 480;
constexpr std::chrono::milliseconds kBatchSpan{10};
constexpr int kStream = 0;

// Processing that takes twice the input span: the chain cannot keep up.
constexpr int kOverloadDelayUs = 20000;
// Processing well inside the input span: normal load.
constexpr int kNormalDelayUs = 2000;

// The batch that starts an episode has waited just over the limit; allow
// one processing time and scheduling on a loaded machine on top.
constexpr qint64 kBoundMs = RxDspWorker::kDspInputDelayLimitMs + 300;

const QRegularExpression kEpisodeLine(
    QStringLiteral("^Receive processing fell behind; skipped (\\d+) ms of input to catch up\\.$"));

std::mutex g_logMutex;
QStringList g_episodeLines;
QtMessageHandler g_previousHandler = nullptr;

void captureEpisodeLines(QtMsgType type, const QMessageLogContext& context,
                         const QString& message)
{
    if (message.startsWith(QStringLiteral("Receive processing fell behind"))) {
        std::lock_guard<std::mutex> lock(g_logMutex);
        g_episodeLines.append(message);
        return;  // expected; the test reports them itself
    }
    if (g_previousHandler) {
        g_previousHandler(type, context, message);
    }
}

int episodeLineCount()
{
    std::lock_guard<std::mutex> lock(g_logMutex);
    return g_episodeLines.size();
}

QStringList episodeLines()
{
    std::lock_guard<std::mutex> lock(g_logMutex);
    return g_episodeLines;
}

class StampedFeeder : public QObject {
    Q_OBJECT
signals:
    void iq(int receiverIndex, const QVector<float>& samples, qint64 enqueuedNs);
};

struct Harness {
    QThread thread;
    RxDspWorker* worker{new RxDspWorker};
    StampedFeeder feeder;
    std::atomic<int> handled{0};

    Harness()
    {
        worker->setBufferSizes(kInSize, 64);
        worker->moveToThread(&thread);
        QObject::connect(&thread, &QThread::finished, worker, &QObject::deleteLater);
        // Same connection type production uses for the stamped signal.
        QObject::connect(&feeder, &StampedFeeder::iq,
                         worker, &RxDspWorker::processStampedIqBatch,
                         Qt::QueuedConnection);
        QObject::connect(worker, &RxDspWorker::batchProcessed, worker,
                         [this] { handled.fetch_add(1); }, Qt::DirectConnection);
        thread.start();
    }

    ~Harness()
    {
        worker->setProcessingDelayUsForTest(0);
        thread.quit();
        thread.wait();
    }
};

// The DSP feed's harness: the batch goes into the stream's ring, and the
// wake is posted the way ReceiverManager posts it.
class WakeFeeder : public QObject {
    Q_OBJECT
signals:
    void wake(int streamIndex);
};

struct RingHarness {
    QThread thread;
    std::shared_ptr<IqFeed> feed{std::make_shared<IqFeed>()};
    RxDspWorker* worker{new RxDspWorker};
    WakeFeeder feeder;

    RingHarness()
    {
        feed->ensureStream(kStream);
        worker->setIqFeed(feed);
        worker->setBufferSizes(kInSize, 64);
        worker->moveToThread(&thread);
        QObject::connect(&thread, &QThread::finished, worker, &QObject::deleteLater);
        // Same connection type production uses for the wake.
        QObject::connect(&feeder, &WakeFeeder::wake,
                         worker, &RxDspWorker::drainIqFeedStream,
                         Qt::QueuedConnection);
        thread.start();
    }

    ~RingHarness()
    {
        worker->setProcessingDelayUsForTest(0);
        thread.quit();
        thread.wait();
    }

    void send(const QVector<float>& batch)
    {
        if (feed->writeStream(kStream, batch.constData(), int(batch.size() / 2),
                              ReceiverManager::enqueueClockNs())) {
            emit feeder.wake(kStream);
        }
    }

    // Whole blocks still held.
    bool idle() const { return feed->streamRing(kStream)->heldPairs() < kInSize; }
};

struct FeedResult {
    int sent{0};
    qint64 maxDelayMs{0};
};

// Feeds real-time batches for `duration`, sampling the worker's latest
// delay after each one. `onBatch` runs after each send.
template <typename OnBatch>
FeedResult feed(Harness& h, std::chrono::milliseconds duration, OnBatch onBatch)
{
    const QVector<float> batch(2 * kBatchSamples, 0.0f);
    FeedResult result;
    const auto start = Clock::now();
    auto next = start;
    while (Clock::now() - start < duration) {
        emit h.feeder.iq(kStream, batch, ReceiverManager::enqueueClockNs());
        ++result.sent;
        result.maxDelayMs = std::max(result.maxDelayMs,
                                     h.worker->inputDelayStats(kStream).inputDelayMs);
        onBatch();
        next += kBatchSpan;
        std::this_thread::sleep_until(next);
    }
    return result;
}

// Waits until the worker has handled every sent batch, sampling the delay.
qint64 drain(Harness& h, int sent, std::chrono::seconds limit)
{
    qint64 maxDelayMs = 0;
    const auto start = Clock::now();
    while (h.handled.load() < sent && Clock::now() - start < limit) {
        maxDelayMs = std::max(maxDelayMs, h.worker->inputDelayStats(kStream).inputDelayMs);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return std::max(maxDelayMs, h.worker->inputDelayStats(kStream).inputDelayMs);
}

// Feeds real-time batches through the ring for `duration`, sampling the
// worker's latest delay after each one, then waits for the ring to drain.
FeedResult feedRing(RingHarness& h, std::chrono::milliseconds duration,
                    std::chrono::seconds drainLimit)
{
    const QVector<float> batch(2 * kBatchSamples, 0.0f);
    FeedResult result;
    const auto start = Clock::now();
    auto next = start;
    while (Clock::now() - start < duration) {
        h.send(batch);
        ++result.sent;
        result.maxDelayMs = std::max(result.maxDelayMs,
                                     h.worker->inputDelayStats(kStream).inputDelayMs);
        next += kBatchSpan;
        std::this_thread::sleep_until(next);
    }
    const auto drainStart = Clock::now();
    while (!h.idle() && Clock::now() - drainStart < drainLimit) {
        result.maxDelayMs = std::max(result.maxDelayMs,
                                     h.worker->inputDelayStats(kStream).inputDelayMs);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    // The last drain's blocks are taken; let its last one finish.
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    result.maxDelayMs = std::max(result.maxDelayMs,
                                 h.worker->inputDelayStats(kStream).inputDelayMs);
    return result;
}

} // namespace

class TestRxDspWorkerInputDelay : public QObject {
    Q_OBJECT

private slots:
    // The load when a real-time case failed (R-R3-21, R-R3-40).
    void cleanup() { NereusSDR::RealtimeTestLoad::printLoadAverageIfFailed(); }

    void initTestCase()
    {
        g_previousHandler = qInstallMessageHandler(captureEpisodeLines);
    }

    void cleanupTestCase()
    {
        qInstallMessageHandler(g_previousHandler);
    }

    void init()
    {
        std::lock_guard<std::mutex> lock(g_logMutex);
        g_episodeLines.clear();
    }

    void observationsOnlyAdvanceForStampedInputAndResetWithContext()
    {
        RxDspWorker worker;
        worker.setBufferSizes(kInSize, 64);
        worker.setStreamSlices(0, {0});
        const QVector<float> batch(kInSize * 2, 0.0f);
        QVERIFY(!worker.inputDelayStats(0).consistent);
        worker.processStampedIqBatch(0, batch, ReceiverManager::enqueueClockNs());
        const auto first = worker.inputDelayStats(0);
        QVERIFY(first.consistent);
        QVERIFY(first.observationNs > 0);
        QVERIFY(first.sequence > 0);
        QCOMPARE(worker.inputDelayStats(0).sequence, first.sequence);
        worker.processStampedIqBatch(0, batch, ReceiverManager::enqueueClockNs() - 600000000);
        const auto skipped = worker.inputDelayStats(0);
        QVERIFY(skipped.consistent);
        QVERIFY(skipped.sequence > first.sequence);
        QVERIFY(skipped.droppedInputMs > first.droppedInputMs);
        QCOMPARE(skipped.context, first.context);
        worker.setStreamSlices(0, {1});
        const auto rebound = worker.inputDelayStats(0);
        QVERIFY(!rebound.consistent);
        QVERIFY(rebound.context != skipped.context);
        worker.processStampedIqBatch(0, batch, ReceiverManager::enqueueClockNs());
        QVERIFY(worker.inputDelayStats(0).consistent);
        worker.resetAccumulator();
        QVERIFY(!worker.inputDelayStats(0).consistent);
    }

    void delayStaysBoundedWhenProcessingCannotKeepUp()
    {
        Harness h;
        h.worker->setProcessingDelayUsForTest(kOverloadDelayUs);
        const FeedResult fed = feed(h, std::chrono::milliseconds(3000), [] {});
        const qint64 drainMaxMs = drain(h, fed.sent, std::chrono::seconds(10));
        const qint64 maxDelayMs = std::max(fed.maxDelayMs, drainMaxMs);
        const RxDspWorker::InputDelayStats stats = h.worker->inputDelayStats(kStream);

        qInfo("sent %d batches (%d ms of input); handled %d; worst delay %lld ms "
              "(bound %lld); skipped %lld ms; %d episode line(s)",
              fed.sent, fed.sent * int(kBatchSpan.count()), h.handled.load(),
              maxDelayMs, kBoundMs, stats.droppedInputMs, episodeLineCount());

        QCOMPARE(h.handled.load(), fed.sent);
        QVERIFY2(maxDelayMs <= kBoundMs, "the receive input delay grew past its bound");
        QVERIFY2(stats.droppedInputMs > 0, "no input was skipped while overloaded");
        QVERIFY(episodeLineCount() >= 1);
    }

    void oneLogLinePerEpisode()
    {
        Harness h;
        h.worker->setProcessingDelayUsForTest(kOverloadDelayUs);
        bool recovered = false;
        // Overload until the first episode ends, then process at normal
        // speed: exactly one episode, and it is logged exactly once.
        FeedResult fed = feed(h, std::chrono::milliseconds(2500), [&] {
            if (!recovered && episodeLineCount() > 0) {
                h.worker->setProcessingDelayUsForTest(0);
                recovered = true;
            }
        });
        drain(h, fed.sent, std::chrono::seconds(10));
        const RxDspWorker::InputDelayStats stats = h.worker->inputDelayStats(kStream);
        const QStringList lines = episodeLines();

        qInfo("skipped %lld ms; lines: %s", stats.droppedInputMs,
              qPrintable(lines.join(QStringLiteral(" | "))));

        QVERIFY(recovered);
        QCOMPARE(lines.size(), 1);
        const QRegularExpressionMatch match = kEpisodeLine.match(lines.first());
        QVERIFY2(match.hasMatch(), qPrintable(lines.first()));
        // The logged amount is the episode's skipped input, which is all of
        // the input skipped in this run.
        QCOMPARE(match.captured(1).toLongLong(), stats.droppedInputMs);
        QVERIFY(stats.droppedInputMs > 0);
        QVERIFY(stats.inputDelayMs < RxDspWorker::kDspInputDelayResumeMs);
    }

    void normalLoadSkipsNothing()
    {
        Harness h;
        h.worker->setProcessingDelayUsForTest(kNormalDelayUs);
        const FeedResult fed = feed(h, std::chrono::milliseconds(1500), [] {});
        const qint64 drainMaxMs = drain(h, fed.sent, std::chrono::seconds(10));
        const RxDspWorker::InputDelayStats stats = h.worker->inputDelayStats(kStream);

        qInfo("sent %d; worst delay %lld ms; skipped %lld ms",
              fed.sent, std::max(fed.maxDelayMs, drainMaxMs), stats.droppedInputMs);

        QCOMPARE(h.handled.load(), fed.sent);
        QCOMPARE(stats.droppedInputMs, 0LL);
        QCOMPARE(episodeLineCount(), 0);
    }

    // The DSP feed: a chain slower than real time per block still keeps the
    // wait bounded, skipping input in episodes, with one line each.
    void ringFeedDelayStaysBoundedWhenProcessingCannotKeepUp()
    {
        RingHarness h;
        h.worker->setProcessingDelayUsForTest(kOverloadDelayUs);
        const FeedResult fed = feedRing(h, std::chrono::milliseconds(3000),
                                        std::chrono::seconds(10));
        const RxDspWorker::InputDelayStats stats = h.worker->inputDelayStats(kStream);

        qInfo("ring: sent %d batches (%d ms of input); worst delay %lld ms "
              "(bound %lld); skipped %lld ms; %d episode line(s)",
              fed.sent, fed.sent * int(kBatchSpan.count()), fed.maxDelayMs, kBoundMs,
              stats.droppedInputMs, episodeLineCount());

        QVERIFY2(h.idle(), "the ring was not drained");
        QVERIFY2(fed.maxDelayMs <= kBoundMs, "the receive input delay grew past its bound");
        QVERIFY2(stats.droppedInputMs > 0, "no input was skipped while overloaded");
        QVERIFY(episodeLineCount() >= 1);
        QCOMPARE(h.worker->iqFeedOverrunPairs(), 0LL);
    }

    // The DSP feed at normal load: nothing skipped, nothing overrun.
    void ringFeedNormalLoadSkipsNothing()
    {
        RingHarness h;
        const FeedResult fed = feedRing(h, std::chrono::milliseconds(1500),
                                        std::chrono::seconds(10));
        const RxDspWorker::InputDelayStats stats = h.worker->inputDelayStats(kStream);

        qInfo("ring: sent %d; worst delay %lld ms; skipped %lld ms",
              fed.sent, fed.maxDelayMs, stats.droppedInputMs);

        QVERIFY(h.idle());
        QVERIFY(stats.consistent);
        QCOMPARE(stats.droppedInputMs, 0LL);
        QCOMPARE(episodeLineCount(), 0);
        QCOMPARE(h.worker->iqFeedOverrunPairs(), 0LL);
    }

    void untrackedReceiverReportsZero()
    {
        Harness h;
        const RxDspWorker::InputDelayStats stats =
            h.worker->inputDelayStats(RxDspWorker::kMaxInputDelayReceivers);
        QCOMPARE(stats.inputDelayMs, 0LL);
        QCOMPARE(stats.droppedInputMs, 0LL);
    }
};

QTEST_GUILESS_MAIN(TestRxDspWorkerInputDelay)
#include "tst_rx_dsp_worker_input_delay.moc"
