// =================================================================
// tests/tst_legacy_iq_tap_is_stream_zero.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. The two-tap fork is a NereusSDR
// construct (Phase 3F Sub-Epic I Task 8); there is no upstream, because
// Thetis has no multi-stream I/Q publisher to port from.
//
// Codex review round 7, PR #293.
//
// RadioModel publishes each I/Q frame twice: once tagged with its stream
// (rawIqDataForStream, added by Sub-Epic I for MainWindow's per-stream
// FFTEngine pool) and once untagged (rawIqData, which predates all of
// this). The untagged signal has exactly one subscriber, TciServer, and
// that subscriber still labels everything it receives as receiver 0:
//
//     // Phase 18: RadioModel::rawIqData fires only for RX1 (slice 0).
//     constexpr int kReceiver = 0;   // TciServer.cpp onRawIqDataReceived
//
// Sub-Epic I made that comment false. ReceiverManager gained more than
// one stream, the fork forwarded all of them untagged, and a TCI client
// running iq_start:0 received consecutive blocks from different DDCs on
// different bands under a single receiver header. Every frame is
// individually well-formed, so nothing errors; the time series is just
// quietly spliced from unrelated signals.
//
// This is the recurring shape on this branch: a consumer states its
// precondition in a comment, the producer changes, and nothing connects
// the two. The case below asserts the precondition instead of narrating
// it.
//
// 2026-11-30 (I/Q handoff plan Task 3): the desktop spectrum's held feed
// (RadioModel::spectrumFeedHold) is checked here too: the same samples in
// the same order as the per-packet taps, about one post per 4 ms per
// stream, and the per-packet taps themselves unchanged. J.J. Boyd
// (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QSignalSpy>

#include "core/ReceiverManager.h"
#include "core/spectrum/SpectrumFeedHold.h"
#include "models/RadioModel.h"

#include <array>

using namespace NereusSDR;

namespace {

// A Protocol 2 DDC packet: 238 sample pairs. 807 of them a second is
// 192 kHz.
constexpr int kPacketPairs = 238;
constexpr int kPacketsPerSecond = 807;
constexpr int kStreamRateHz = 192000;
constexpr int kStreams = 3;

QVector<float> packet(int stream, int index)
{
    QVector<float> v(kPacketPairs * 2);
    for (int i = 0; i < v.size(); ++i) {
        v[i] = static_cast<float>(stream * 1'000'000 + index * 1'000 + i) * 0.001F;
    }
    return v;
}

QVector<float> joined(const QSignalSpy& spy, int sampleArg)
{
    QVector<float> all;
    for (const QList<QVariant>& call : spy) {
        all += call.at(sampleArg).value<QVector<float>>();
    }
    return all;
}

}  // namespace

class TestLegacyIqTapIsStreamZero : public QObject
{
    Q_OBJECT

private slots:

    // ── 1. Stream zero reaches both taps ─────────────────────────────────
    //
    // The single-stream case has to keep working exactly as it did, or
    // this fix trades a multi-slice defect for a single-slice one. Slice A
    // alone is the path most operators are on.
    void stream_zero_reaches_both_taps()
    {
        RadioModel model;
        QSignalSpy untagged(&model, &RadioModel::rawIqData);
        QSignalSpy tagged(&model, &RadioModel::rawIqDataForStream);

        model.forkIqToTapsForTest(0, QVector<float>{1.0F, 2.0F, 3.0F, 4.0F});

        QCOMPARE(untagged.count(), 1);
        QCOMPARE(tagged.count(), 1);
        QCOMPARE(tagged.at(0).at(0).toInt(), 0);
    }

    // ── 2. Other streams reach only the tagged tap ───────────────────────
    //
    // The finding itself. Before the fix both counts were 1 here, which
    // is what corrupted the TCI series.
    void a_nonzero_stream_does_not_reach_the_untagged_tap()
    {
        RadioModel model;
        QSignalSpy untagged(&model, &RadioModel::rawIqData);
        QSignalSpy tagged(&model, &RadioModel::rawIqDataForStream);

        model.forkIqToTapsForTest(1, QVector<float>{5.0F, 6.0F});

        QVERIFY2(untagged.count() == 0,
                 "stream 1 must not reach the untagged tap: TciServer "
                 "labels everything it receives as receiver 0");
        QCOMPARE(tagged.count(), 1);
        QCOMPARE(tagged.at(0).at(0).toInt(), 1);
    }

    // ── 3. A full five-stream radio publishes one untagged frame ─────────
    //
    // The G2 and G2E both carry five user streams. Driving all of them
    // is the shape the bench will actually produce, and it pins the count
    // rather than just the single off-by-one case above.
    void five_live_streams_yield_one_untagged_frame_each_round()
    {
        RadioModel model;
        QSignalSpy untagged(&model, &RadioModel::rawIqData);
        QSignalSpy tagged(&model, &RadioModel::rawIqDataForStream);

        for (int stream = 0; stream < 5; ++stream) {
            model.forkIqToTapsForTest(stream, QVector<float>{1.0F, 1.0F});
        }

        QVERIFY2(untagged.count() == 1,
                 "one untagged frame per round regardless of stream count");
        QCOMPARE(tagged.count(), 5);
    }

    // ── 4. The payload is not altered on its way through ─────────────────
    //
    // The fix gates which taps fire, nothing else. If it ever starts
    // reshaping samples, that is a different and much worse bug.
    void the_samples_pass_through_unchanged()
    {
        RadioModel model;
        QSignalSpy untagged(&model, &RadioModel::rawIqData);

        const QVector<float> payload{0.25F, -0.5F, 0.75F, -1.0F};
        model.forkIqToTapsForTest(0, payload);

        QCOMPARE(untagged.count(), 1);
        QCOMPARE(untagged.at(0).at(0).value<QVector<float>>(), payload);
    }

    // ── 5. A negative index is not stream zero ───────────────────────────
    //
    // -1 is the "no DDC" sentinel used throughout DdcAssignment. It must
    // not fall through an `index != 0` style test into the untagged tap.
    void a_negative_stream_index_reaches_neither_as_stream_zero()
    {
        RadioModel model;
        QSignalSpy untagged(&model, &RadioModel::rawIqData);

        model.forkIqToTapsForTest(-1, QVector<float>{1.0F, 1.0F});

        QVERIFY2(untagged.count() == 0,
                 "-1 is the no-DDC sentinel, not stream zero");
    }

    // ── 6. The held spectrum feed: same samples, one post per 4 ms ───────
    //
    // Three streams at 192 kHz, 807 packets a second each, interleaved as
    // the connection delivers them. Each stream's feed carries that
    // stream's samples alone, bit for bit and in order, in at most about
    // 250 blocks a second (one per 4 ms), not one post per packet. The
    // per-packet tagged tap still fires for every packet.
    void the_held_feed_is_bit_identical_and_posts_once_per_block()
    {
        RadioModel model;
        SpectrumFeedHold* hold = model.spectrumFeedHold();
        QVERIFY(hold != nullptr);
        QSignalSpy tagged(&model, &RadioModel::rawIqDataForStream);
        std::array<std::unique_ptr<QSignalSpy>, kStreams> feeds;
        for (int stream = 0; stream < kStreams; ++stream) {
            // The rate arrives the way a connect brings it.
            emit model.streamCentreChanged(stream, 7.1e6 + stream * 1e5, kStreamRateHz);
            SpectrumFeedStream* feed = hold->feedForStream(stream);
            QVERIFY(feed != nullptr);
            QCOMPARE(feed->streamIndex(), stream);
            QCOMPARE(hold->blockFloatsForStream(stream),
                     2 * static_cast<int>(qint64(kStreamRateHz) * kSpectrumFeedHoldNs
                                          / 1'000'000'000));
            feeds[static_cast<size_t>(stream)] =
                std::make_unique<QSignalSpy>(feed, &SpectrumFeedStream::iqBlock);
        }

        std::array<QVector<float>, kStreams> sent;
        for (int i = 0; i < kPacketsPerSecond; ++i) {
            for (int stream = 0; stream < kStreams; ++stream) {
                const QVector<float> p = packet(stream, i);
                sent[static_cast<size_t>(stream)] += p;
                model.forkIqToTapsForTest(stream, p);
            }
        }
        QCOMPARE(tagged.count(), kStreams * kPacketsPerSecond);

        // A stream that stops sends what it holds.
        for (int stream = 0; stream < kStreams; ++stream) {
            emit model.receiverManager()->receiverDeactivated(stream);
            QCOMPARE(hold->heldFloatsForTest(stream), 0);
        }
        for (int stream = 0; stream < kStreams; ++stream) {
            const QSignalSpy& spy = *feeds[static_cast<size_t>(stream)];
            QVERIFY2(spy.count() <= 250,
                     qPrintable(QStringLiteral("stream %1 posted %2 blocks in one second")
                                    .arg(stream).arg(spy.count())));
            QVERIFY(spy.count() >= 150);
            QCOMPARE(joined(spy, 0), sent[static_cast<size_t>(stream)]);
        }
    }

    // ── 7. Unknown rate passes through; the connection going sends ───────
    //
    // Before a stream's rate is known each packet goes as it came. Once
    // it is known, a packet is held, and the connection leaving Connected
    // sends it, so nothing is stranded.
    void an_unknown_rate_passes_through_and_a_disconnect_sends_what_is_held()
    {
        RadioModel model;
        SpectrumFeedHold* hold = model.spectrumFeedHold();
        SpectrumFeedStream* feed = hold->feedForStream(0);
        QSignalSpy blocks(feed, &SpectrumFeedStream::iqBlock);

        model.forkIqToTapsForTest(0, packet(0, 0));
        QCOMPARE(blocks.count(), 1);

        model.setConnectionStateForTest(ConnectionState::Connected);
        emit model.streamCentreChanged(0, 7.1e6, kStreamRateHz);
        model.forkIqToTapsForTest(0, packet(0, 1));
        QCOMPARE(blocks.count(), 1);
        QCOMPARE(hold->heldFloatsForTest(0), kPacketPairs * 2);

        model.setConnectionStateForTest(ConnectionState::Disconnected);
        QCOMPARE(blocks.count(), 2);
        QCOMPARE(joined(blocks, 0), packet(0, 0) + packet(0, 1));
    }

    // ── 8. A new rate sends what was held at the old one ─────────────────
    void a_rate_change_sends_what_is_held_first()
    {
        RadioModel model;
        SpectrumFeedHold* hold = model.spectrumFeedHold();
        emit model.streamCentreChanged(1, 7.1e6, kStreamRateHz);
        SpectrumFeedStream* feed = hold->feedForStream(1);
        QSignalSpy blocks(feed, &SpectrumFeedStream::iqBlock);

        model.forkIqToTapsForTest(1, packet(1, 0));
        QCOMPARE(blocks.count(), 0);
        emit model.streamCentreChanged(1, 7.1e6, kStreamRateHz * 2);
        QCOMPARE(blocks.count(), 1);
        QCOMPARE(hold->blockFloatsForStream(1), 2 * 1536);
        // A stream no window listens to is not held.
        model.forkIqToTapsForTest(2, packet(2, 0));
        QCOMPARE(hold->heldFloatsForTest(2), 0);
    }
};

QTEST_MAIN(TestLegacyIqTapIsStreamZero)
#include "tst_legacy_iq_tap_is_stream_zero.moc"
