// no-port-check: NereusSDR-original unit-test file. Thetis and WDSP cite
// comments document upstream sources; no Thetis logic ported in this file.
// =================================================================
// tests/tst_rx_channel_agc_fixed_seed.cpp  (NereusSDR)
// =================================================================
//
// The AGC Fixed Gain a new or rebuilt RX channel runs in WDSP.
//
// WDSP opens every receiver with create_wcpagc's fixed_gain = 1000.0
// (linear, 60 dB; third_party/wdsp/src/RXA.c:385). RxChannel caches 20 dB
// (Thetis setup.Designer.cs:39565-39569 [v2.10.3.15], udDSPAGCFixedGaindB
// Value = 20) and its setter returns early when asked for the cached value.
// Without a seed at channel open, the slice's default 20 dB never reached
// WDSP and AGC Off ran at 60 dB, after every connect and every rebuild.
//
// The same holds for AGC Max Gain: WDSP opens at max_gain 10000.0 (80 dB,
// RXA.c:383), RxChannel caches 90 dB (setup.Designer.cs:39443-39447
// [v2.10.3.15]).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-12 - Cover band recall before the opening AGC-T reply.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Exercise competing gain writes and early saves.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Cover direct, queued and early Max Gain saves.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Check AGC-T returns before and after RF gain readback.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-14 - New test file: AGC Fixed Gain seed at RX channel open.
//                 J.J. Boyd (KG4VCF), with AI-assisted implementation via
//                 Anthropic Claude Code.
//   2026-10-15 - Slices B to D open with their saved AGC gains.
//                 J.J. Boyd (KG4VCF), with AI-assisted implementation via
//                 Anthropic Claude Code.
//   2026-10-15 - AGC Max Gain seed at RX channel open. J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via Anthropic
//                 Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "fakes/QuietRadioConnection.h"
#include "core/DspControlThread.h"
#include "core/RxChannel.h"
#include "core/SampleRateCatalog.h"
#include "core/WdspEngine.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <cmath>

#ifdef HAVE_WDSP
// Read the applied fixed gain off the WDSP receiver itself.
extern "C" {
#include "../third_party/wdsp/src/comm.h"
#ifdef Q_OS_WIN
// As in tst_wdsp_engine_dexp_init, the executable also links static WDSP.
// Inspect the table WdspEngine populated in the Core DLL (RXA.h:211).
extern __declspec(dllimport) struct _rxa rxa[];
#endif
}
#undef min
#undef max
#endif

using namespace NereusSDR;

namespace {

constexpr int kChannelId = 0;

enum class Edits { Setup, SetupThenRf, RfThenSetup, ThresholdThenRf, ReselectRf, NoDestinationThreshold };

enum class GainChange { None, RfBeforeReply, RfAfterReply, MaxGain };

#ifdef HAVE_WDSP
// The fixed gain WDSP applies, in dB (SetRXAAGCFixed stores
// pow(10, dB / 20), third_party/wdsp/src/wcpAGC.c:546-549).
double appliedFixedGainDb(int channelId)
{
    return 20.0 * std::log10(rxa[channelId].agc.p->fixed_gain);
}

// The max gain WDSP applies, in dB (SetRXAAGCTop stores pow(10, dB / 20),
// third_party/wdsp/src/wcpAGC.c:527-531).
double appliedMaxGainDb(int channelId)
{
    return 20.0 * std::log10(rxa[channelId].agc.p->max_gain);
}
#endif

} // namespace

class TestRxChannelAgcFixedSeed : public QObject {
    Q_OBJECT

private slots:
    // A freshly opened channel runs the fixed gain RxChannel reports.
    void openedChannelRunsTheCachedFixedGain()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        WdspEngine engine;
        engine.m_initialized = true;   // friend access (NEREUS_BUILD_TESTS)
        RxChannel* rx = engine.createRxChannel(kChannelId);
        QVERIFY(rx != nullptr);

        QCOMPARE(rx->agcFixedGain(), 20);
        QCOMPARE(qRound(appliedFixedGainDb(kChannelId)), 20);

        // The slice's default push (RadioModel's channel seed) is 20 dB.
        rx->setAgcFixedGain(20);
        QCOMPARE(qRound(appliedFixedGainDb(kChannelId)), 20);

        rx->setAgcFixedGain(35);
        QCOMPARE(qRound(appliedFixedGainDb(kChannelId)), 35);

        engine.destroyRxChannel(kChannelId);
#endif
    }

    // A rebuilt channel keeps the slice's fixed gain, including the
    // default the new wrapper already caches.
    void rebuiltChannelKeepsTheFixedGain()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        for (const int dB : {20, 45}) {
            WdspEngine engine;
            engine.m_initialized = true;
            RxChannel* rx = engine.createRxChannel(kChannelId);
            QVERIFY(rx != nullptr);
            rx->setAgcFixedGain(dB);

            ChannelConfig cfg;
            QVERIFY(engine.rebuildRxChannel(kChannelId, cfg) >= 0);
            RxChannel* rebuilt = engine.rxChannel(kChannelId);
            QVERIFY(rebuilt != nullptr);

            QCOMPARE(rebuilt->agcFixedGain(), dB);
            QCOMPARE(qRound(appliedFixedGainDb(kChannelId)), dB);

            engine.destroyRxChannel(kChannelId);
        }
#endif
    }

    // A freshly opened channel runs the max gain RxChannel reports (90 dB,
    // Thetis's default), so a later push of 90 is not lost to the
    // setter's equality guard.
    void openedChannelRunsTheCachedMaxGain()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        WdspEngine engine;
        engine.m_initialized = true;
        RxChannel* rx = engine.createRxChannel(kChannelId);
        QVERIFY(rx != nullptr);

        QCOMPARE(rx->agcMaxGain(), 90);
        QCOMPARE(qRound(appliedMaxGainDb(kChannelId)), 90);

        rx->setAgcMaxGain(90);
        QCOMPARE(qRound(appliedMaxGainDb(kChannelId)), 90);

        rx->setAgcMaxGain(70);
        QCOMPARE(qRound(appliedMaxGainDb(kChannelId)), 70);

        engine.destroyRxChannel(kChannelId);
#endif
    }

    void freshThresholdAndFirstMove_data()
    {
        QTest::addColumn<GainChange>("change");
        QTest::newRow("direct") << GainChange::None;
        QTest::newRow("after-readback") << GainChange::RfAfterReply;
        QTest::newRow("before-readback") << GainChange::RfBeforeReply;
        QTest::newRow("max-gain") << GainChange::MaxGain;
    }

    // #873: a fresh slider must describe WDSP, including on the first
    // manual change. Saving before channel open must not turn the display
    // placeholder into a preference. An operator can still choose -20.
    void freshThresholdAndFirstMove()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        constexpr int kRateHz = 48000;
        AppSettings::instance().clear();
        Test::QuietRadioConnection radio;
        RadioModel model;
        model.injectConnectionForTest(&radio);
        const auto detach = qScopeGuard([&model] { model.injectConnectionForTest(nullptr); });
        WdspEngine* engine = model.wdspEngine();
        engine->m_initialized = true;
        model.configureStreamPool(2, 2, kRateHz);
        const int a = model.addSlice();
        SliceModel* slice = model.sliceById(a);
        QVERIFY(slice);
        model.loadSliceStateForTest(slice);
        QVERIFY(!slice->hasAgcThreshold());
        slice->saveToSettings(Band::Band20m);
        QVERIFY(!slice->storedAgcThreshold(Band::Band20m));
        const int gain = slice->rfGain();
        model.openRxChannelPool(2, bufferSizeForRate(kRateHz), kRateHz);
        const auto settled = [&model] {
            return !model.receiveLane() || model.receiveLane()->waitIdleForTest(10000);
        };
        QVERIFY(settled());
        RxChannel* channel = engine->rxChannel(a);
        QVERIFY(channel);
        QTRY_VERIFY(slice->hasAgcThreshold());
        QCOMPARE(qRound(appliedMaxGainDb(a)), gain);
        const int initial = slice->agcThreshold();
        QCOMPARE(initial, qRound(channel->readBackAgcThresh()));
        QCOMPARE(channel->agcThreshold(), initial);
        QFETCH(GainChange, change);
        if (change != GainChange::None) {
            if (change == GainChange::MaxGain) {
                slice->setAgcMaxGain(gain - 10);
            } else {
                model.setAgcGain(a, gain - 10);
            }
            QVERIFY(settled());
            const int changed = qRound(channel->readBackAgcThresh());
            QVERIFY(changed != initial);
            if (change == GainChange::RfAfterReply) {
                QTRY_COMPARE(slice->agcThreshold(), changed);
                QCOMPARE(channel->agcThreshold(), changed);
            } else {
                // waitIdleForTest drains WDSP without delivering the queued Qt reply.
                QCOMPARE(slice->agcThreshold(), initial);
            }
            slice->setAgcThreshold(initial);
            QVERIFY(settled());
            QCOMPARE(qRound(channel->readBackAgcThresh()), initial);
            QVERIFY(model.waitForReceiveLaneForTest(10000));
            QCOMPARE(slice->agcThreshold(), initial);
            QCOMPARE(channel->agcThreshold(), initial);
        }
        slice->setAgcThreshold(initial - 4);
        QVERIFY(settled());
        QCOMPARE(qRound(channel->readBackAgcThresh()), initial - 4);
        QVERIFY(std::abs(appliedMaxGainDb(a) - gain) < 5.0);
        slice->setAgcThreshold(-20);
        QVERIFY(settled());
        QCOMPARE(qRound(channel->readBackAgcThresh()), -20);
#endif
    }

    void gainWriteInvalidatesThresholdCache()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        WdspEngine engine;
        engine.m_initialized = true;
        RxChannel* channel = engine.createRxChannel(kChannelId);
        QVERIFY(channel);
        const int initial = qRound(channel->readBackAgcThresh());
        channel->cacheAgcThresholdReadback(initial);
        channel->setAgcMaxGain(channel->agcMaxGain() - 10);
        QVERIFY(qRound(channel->readBackAgcThresh()) != initial);
        channel->setAgcThreshold(initial);
        QCOMPARE(qRound(channel->readBackAgcThresh()), initial);
        engine.destroyRxChannel(kChannelId);
#endif
    }

    void recallBeforeOpeningThresholdReply()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        constexpr int kRateHz = 48000;
        AppSettings::instance().clear();
        Test::QuietRadioConnection radio;
        RadioModel model;
        model.injectConnectionForTest(&radio);
        const auto detach = qScopeGuard([&model] { model.injectConnectionForTest(nullptr); });
        WdspEngine* engine = model.wdspEngine();
        engine->m_initialized = true;
        model.configureStreamPool(2, 2, kRateHz);
        const int a = model.addSlice();
        SliceModel* slice = model.sliceById(a);
        QVERIFY(slice);
        model.loadSliceStateForTest(slice);
        SliceModel other;
        other.setSliceIndex(a);
        other.setFrequency(7100000.0);
        other.setFilter(300, 900);
        other.saveToSettings(Band::Band40m);
        QCOMPARE(other.agcMaxGain(), slice->agcMaxGain());
        QCOMPARE(other.rfGain(), slice->rfGain());
        QVERIFY(!other.storedAgcThreshold(Band::Band40m));

        model.openRxChannelPool(2, bufferSizeForRate(kRateHz), kRateHz);
        QVERIFY(model.receiveLane());
        QVERIFY(model.receiveLane()->waitIdleForTest(10000));
        RxChannel* channel = engine->rxChannel(a);
        QVERIFY(channel);
        QVERIFY(!slice->hasAgcThreshold());
        const int initial = qRound(channel->readBackAgcThresh());
        const double top = appliedMaxGainDb(a);
        QSignalSpy slider(slice, &SliceModel::agcThresholdChanged);
        QSignalSpy gain(slice, &SliceModel::rfGainChanged);
        model.onBandButtonClicked(slice, Band::Band40m);
        QVERIFY(model.waitForReceiveLaneForTest(10000));
        QCOMPARE(slice->filterHigh(), other.filterHigh());
        const int destination = qRound(channel->readBackAgcThresh());
        QVERIFY(destination != initial);
        QCOMPARE(slice->agcThreshold(), destination);
        QCOMPARE(channel->agcThreshold(), destination);
        QVERIFY(model.waitForReceiveLaneForTest(10000));
        QCOMPARE(slider.count(), 1);
        QCOMPARE(gain.count(), 0);
        QCOMPARE(appliedMaxGainDb(a), top);
        model.flushPendingSettingsSave();
        QVERIFY(!slice->storedAgcThreshold(Band::Band20m));
        // The ordinary band-click save must capture only the new reading.
        QCOMPARE(slice->storedAgcThreshold(Band::Band40m), std::optional<int>(destination));
        AppSettings disk(AppSettings::instance().filePath());
        disk.load();
        const QString key = QStringLiteral("Slice%1/Band40m/AgcThreshold").arg(a);
        QCOMPARE(disk.value(key).toInt(), destination);
#endif
    }

    void setupMaxGainSurvivesBandRecall_data()
    {
        QTest::addColumn<bool>("direct");
        QTest::addColumn<bool>("immediate");
        QTest::addColumn<Edits>("edits");
        QTest::newRow("direct") << true << false << Edits::Setup;
        QTest::newRow("lane-settled") << false << false << Edits::Setup;
        QTest::newRow("lane-save-before-reply") << false << true << Edits::Setup;
        QTest::newRow("setup-then-rf") << false << true << Edits::SetupThenRf;
        QTest::newRow("rf-then-setup") << false << true << Edits::RfThenSetup;
        QTest::newRow("saved-threshold-then-rf") << false << true << Edits::ThresholdThenRf;
        QTest::newRow("reselect-rf") << false << true << Edits::ReselectRf;
        QTest::newRow("no-destination-threshold") << false << true << Edits::NoDestinationThreshold;
    }

    void setupMaxGainSurvivesBandRecall()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        QFETCH(bool, direct);
        QFETCH(bool, immediate);
        QFETCH(Edits, edits);
        constexpr int kRateHz = 48000;
        AppSettings::instance().clear();
        Test::QuietRadioConnection radio;
        RadioModel model;
        model.injectConnectionForTest(&radio);
        const auto detach = qScopeGuard([&model] { model.injectConnectionForTest(nullptr); });
        WdspEngine* engine = model.wdspEngine();
        engine->m_initialized = true;
        if (direct) {
            engine->setReceiveLane(nullptr);
        }
        model.configureStreamPool(2, 2, kRateHz);
        const int a = model.addSlice();
        SliceModel* slice = model.sliceById(a);
        QVERIFY(slice);
        model.loadSliceStateForTest(slice);
        model.openRxChannelPool(2, bufferSizeForRate(kRateHz), kRateHz);
        QVERIFY(model.waitForReceiveLaneForTest(10000));
        RxChannel* channel = engine->rxChannel(a);
        QVERIFY(channel);
        const int initial = qRound(channel->readBackAgcThresh());
        QCOMPARE(slice->agcThreshold(), initial);
        model.saveBandMemory(slice, Band::Band20m);

        // A different saved threshold must still win on the other band.
        SliceModel other;
        other.setSliceIndex(a);
        other.setFrequency(7100000.0);
        if (edits != Edits::NoDestinationThreshold) {
            other.setAgcThreshold(-20);
        }
        other.saveToSettings(Band::Band40m);

        const int original = slice->rfGain();
        const int setupGain = original - 10;
        const int rfGain = original - 20;
        int gain = setupGain;
        // Post both edits before draining the lane or delivering any replies.
        if (edits == Edits::ThresholdThenRf) {
            slice->setAgcThreshold(-20);
            model.flushPendingSettingsSave();
            QCOMPARE(slice->storedAgcThreshold(Band::Band20m), std::optional<int>(-20));
            gain = rfGain;
            model.setAgcGain(a, gain);
        } else {
            if (edits == Edits::RfThenSetup) {
                model.setAgcGain(a, rfGain);
            }
            slice->setAgcMaxGain(setupGain);
            if (edits == Edits::SetupThenRf || edits == Edits::ReselectRf) {
                gain = edits == Edits::ReselectRf ? original : rfGain;
                model.setAgcGain(a, gain);
            }
        }
        const int savedSetup = slice->agcMaxGain();
        if (immediate) {
            QVERIFY(model.receiveLane()->waitIdleForTest(10000));
        } else {
            QVERIFY(model.waitForReceiveLaneForTest(10000));
        }
        const int changed = qRound(channel->readBackAgcThresh());
        QCOMPARE(changed == initial, edits == Edits::ReselectRf);
        QCOMPARE(qRound(appliedMaxGainDb(a)), gain);
        model.flushPendingSettingsSave();
        AppSettings disk(AppSettings::instance().filePath());
        disk.load();
        const QString prefix = QStringLiteral("Slice%1/Band20m/").arg(a);
        const QString thresholdKey = prefix + QStringLiteral("AgcThreshold");
        const QString pendingKey = prefix + QStringLiteral("AgcPendingMaxGain");
        if (immediate) {
            QVERIFY(!disk.contains(thresholdKey));
            QCOMPARE(disk.value(pendingKey).toInt(), gain);
            SliceModel reopened;
            reopened.setSliceIndex(a);
            reopened.restoreFromSettings(Band::Band20m);
            QVERIFY(!reopened.hasAgcThreshold());
            QCOMPARE(reopened.rfGain(), gain);
        } else {
            QCOMPARE(disk.value(thresholdKey).toInt(), changed);
            QVERIFY(!disk.contains(pendingKey));
            QCOMPARE(slice->agcThreshold(), changed);
        }
        model.onBandButtonClicked(slice, Band::Band40m);
        QVERIFY(model.waitForReceiveLaneForTest(10000));
        const int destination = qRound(channel->readBackAgcThresh());
        if (edits == Edits::NoDestinationThreshold) {
            QCOMPARE(qRound(appliedMaxGainDb(a)), other.agcMaxGain());
            QCOMPARE(slice->rfGain(), other.agcMaxGain());
        } else {
            QCOMPARE(destination, -20);
        }
        QCOMPARE(slice->agcThreshold(), destination);
        QCOMPARE(channel->agcThreshold(), destination);
        model.flushPendingSettingsSave();
        QCOMPARE(slice->storedAgcThreshold(Band::Band40m), std::optional<int>(destination));
        model.onBandButtonClicked(slice, Band::Band20m);
        QVERIFY(model.waitForReceiveLaneForTest(10000));
        QCOMPARE(qRound(channel->readBackAgcThresh()), changed);
        QCOMPARE(slice->agcThreshold(), changed);
        QCOMPARE(channel->agcThreshold(), changed);
        QCOMPARE(slice->agcMaxGain(), savedSetup);
        QCOMPARE(qRound(appliedMaxGainDb(a)), gain);
        model.flushPendingSettingsSave();
        QCOMPARE(slice->storedAgcThreshold(Band::Band20m), std::optional<int>(changed));
        QCOMPARE(slice->storedAgcThreshold(Band::Band40m), std::optional<int>(destination));
        AppSettings settled(AppSettings::instance().filePath());
        settled.load();
        const QString otherPrefix = QStringLiteral("Slice%1/Band40m/").arg(a);
        QCOMPARE(settled.value(otherPrefix + QStringLiteral("AgcThreshold")).toInt(), destination);
        QVERIFY(!settled.contains(otherPrefix + QStringLiteral("AgcPendingMaxGain")));
        QCOMPARE(settled.value(thresholdKey).toInt(), changed);
        QVERIFY(!settled.contains(pendingKey));
        QVERIFY(!AppSettings::instance().contains(pendingKey));
#endif
    }

    void pendingRfGainOverridesSetupOnOpen()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        constexpr int kRateHz = 48000;
        AppSettings::instance().clear();
        SliceModel writer;
        writer.setSliceIndex(0);
        writer.setAgcMaxGain(70);
        writer.saveToSettings(Band::Band20m);
        AppSettings::instance().setValue(QStringLiteral("Slice0/Band20m/AgcPendingMaxGain"), 60);
        RadioModel model;
        WdspEngine* engine = model.wdspEngine();
        engine->m_initialized = true;
        model.configureStreamPool(1, 1, kRateHz);
        const int a = model.addSlice();
        SliceModel* slice = model.sliceById(a);
        QVERIFY(slice);
        model.loadSliceStateForTest(slice);
        QCOMPARE(slice->rfGain(), 60);
        QCOMPARE(slice->agcMaxGain(), 70);
        model.openRxChannelPool(1, bufferSizeForRate(kRateHz), kRateHz);
        QVERIFY(model.waitForReceiveLaneForTest(10000));
        QCOMPARE(qRound(appliedMaxGainDb(a)), 60);
        QCOMPARE(slice->agcThreshold(), qRound(engine->rxChannel(a)->readBackAgcThresh()));
#endif
    }

    void explicitlySavedThresholdOverridesGain_data()
    {
        QTest::addColumn<int>("saved");
        QTest::newRow("same-as-placeholder") << -20;
        QTest::newRow("manual") << -118;
    }

    void explicitlySavedThresholdOverridesGain()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        QFETCH(int, saved);
        constexpr int kRateHz = 48000;
        AppSettings::instance().clear();
        {
            SliceModel writer;
            writer.setSliceIndex(0);
            writer.setAgcThreshold(saved);
            writer.saveToSettings(Band::Band20m);
        }
        RadioModel model;
        WdspEngine* engine = model.wdspEngine();
        engine->m_initialized = true;
        model.configureStreamPool(1, 1, kRateHz);
        const int a = model.addSlice();
        SliceModel* slice = model.sliceById(a);
        QVERIFY(slice);
        model.loadSliceStateForTest(slice);
        QVERIFY(slice->hasAgcThreshold());
        model.openRxChannelPool(1, bufferSizeForRate(kRateHz), kRateHz);
        QVERIFY(!model.receiveLane() || model.receiveLane()->waitIdleForTest(10000));
        RxChannel* channel = engine->rxChannel(a);
        QVERIFY(channel);
        QCOMPARE(qRound(channel->readBackAgcThresh()), saved);
        QCOMPARE(slice->agcThreshold(), saved);
#endif
    }

    // A second slice's channel opens with that slice's saved Fixed Gain and
    // Max Gain, as Slice A's does, not with the open-time seeds.
    void secondSliceOpensWithItsSavedGains()
    {
#ifndef HAVE_WDSP
        QSKIP("needs WDSP");
#else
        constexpr int kRateHz = 48000;
        AppSettings::instance().clear();
        RadioModel model;
        WdspEngine* engine = model.wdspEngine();
        engine->m_initialized = true;   // friend access (NEREUS_BUILD_TESTS)

        model.configureStreamPool(/*userDdcCount*/ 2, /*maxSlices*/ 2, kRateHz);
        model.addSlice();
        const int b = model.addSlice();
        SliceModel* sliceB = model.sliceById(b);
        QVERIFY(sliceB != nullptr);
        QVERIFY(sliceB->streamIndex() >= 0);
        // Saved before any channel exists, as a restore at connect is.
        sliceB->setAgcFixedGain(37);
        sliceB->setAgcMaxGain(75);

        model.openRxChannelPool(2, bufferSizeForRate(kRateHz), kRateHz);
        // The channel jobs run on the receive lane; let them land.
        QVERIFY(model.receiveLane() == nullptr
                || model.receiveLane()->waitIdleForTest(600000));
        RxChannel* ch = engine->rxChannel(b);
        QVERIFY(ch != nullptr);
        QVERIFY(ch->isActive());

        QCOMPARE(qRound(appliedFixedGainDb(b)), 37);
        QCOMPARE(qRound(appliedMaxGainDb(b)), 75);
#endif
    }
};

QTEST_MAIN(TestRxChannelAgcFixedSeed)
#include "tst_rx_channel_agc_fixed_seed.moc"
