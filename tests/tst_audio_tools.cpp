// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
#include "models/AudioTools.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include <QJsonDocument>
#include "models/TransmitModel.h"
#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/TxChannel.h"
#include "core/TxAnalyzer.h"
#include "core/WdspEngine.h"
#include <algorithm>
#include "fakes/ConnectableRadioModel.h"
#include "core/wdsp_api.h"
#include <QScopeGuard>
#include <QtTest>
#include <array>
#include <cmath>
#include <numbers>
#include <limits>

using namespace NereusSDR;
class AudioToolsTest : public QObject {
    Q_OBJECT
private slots:
#ifdef HAVE_WDSP
    void rxMeterDistinguishesSilenceFromInvalidSamples()
    {
        constexpr int kChannel = 12;
        constexpr int kSize = 1024;
        constexpr int kRate = 48000;
        OpenChannel(kChannel, kSize, kSize, kRate, kRate, kRate,
                    0, 1, 0.010, 0.025, 0.000, 0.010, 1);
        const auto closeChannel = qScopeGuard([] { CloseChannel(kChannel); });
        std::array<float, kSize> inI{}, inQ{}, left{}, right{};
        double peaks[5]{};
        // The on-demand read returns the last block and requests the next.
        // Check the pre-EQ probe, before any downstream gain processing.
        unsigned stamp = NereusRequestRxPeaks(kChannel, peaks);
        for (bool invalid : {false, true}) {
            if (invalid) { inQ[kSize / 2] = std::numeric_limits<float>::quiet_NaN(); }
            const unsigned start = stamp;
            for (int block = 0; block < 16; ++block) {
                int error = 0;
                fexchange2(kChannel, inI.data(), inQ.data(), left.data(), right.data(), &error);
                QCOMPARE(error, 0);
                stamp = NereusRequestRxPeaks(kChannel, peaks);
            }
            QVERIFY(stamp != start);
            if (invalid) {
                QVERIFY(!std::isfinite(peaks[0]));
            } else {
                QCOMPARE(peaks[0], 0.0);
            }
        }
    }

    void rxEqMeterPlacementDoesNotChangeAudio()
    {
        // As in tst_wdsp_nnr, use a channel outside WdspEngine's reserved
        // IDs. Exercise the short output buffer (RXA.c, xrxa) too.
        constexpr int kChannel = 12;
        constexpr int kSize = 1024;
        constexpr int kRate = 48000;
        constexpr int kOutput = kSize / 2;
        std::array<float, kSize> inI{}, inQ{};
        for (int i = 0; i < kSize; ++i) {
            const double phase = 2.0 * std::numbers::pi * 32.0 * i / kSize;
            inI[i] = float(0.01 * std::cos(phase));
            inQ[i] = float(0.01 * std::sin(phase));
        }
        for (bool late : {false, true}) {
            std::array<float, kOutput> expectedLeft{}, expectedRight{};
            for (bool demand : {false, true}) {
                // Blocking output, as defined in wdsp/src/iobuffs.c:fexchange2.
                OpenChannel(kChannel, kSize, kSize, kRate, kRate, kRate / 2,
                            0, 1, 0.010, 0.025, 0.000, 0.010, 1);
                const auto closeChannel = qScopeGuard([] { CloseChannel(kChannel); });
                double frequencies[]{0, 50, 100, 200, 300, 500, 900, 1400, 1800, 2400, 3000};
                double gains[11]{-6.0}; // preamp only (wdsp/src/eq.c:NereusRxEqProfile)
                NereusRxEqProfile(kChannel, 10, frequencies, gains, nullptr);
                NereusSetRxEqPosition(kChannel, late);
                SetRXAEQRun(kChannel, 1);
                std::array<float, kOutput> left{}, right{};
                double peaks[5]{};
                for (int block = 0; block < 128; ++block) {
                    if (demand) { NereusRequestRxPeaks(kChannel, peaks); }
                    int error = 0;
                    fexchange2(kChannel, inI.data(), inQ.data(), left.data(), right.data(), &error);
                    QCOMPARE(error, 0);
                }
                if (!demand) {
                    expectedLeft = left;
                    expectedRight = right;
                    continue;
                }
                for (int i = 0; i < kOutput; ++i) {
                    QVERIFY(std::abs(left[i] - expectedLeft[i]) < 1e-5f);
                    QVERIFY(std::abs(right[i] - expectedRight[i]) < 1e-5f);
                }
                // RXA.c:xrxa reports input, EQ, AGC, NR and output. With
                // NR off its tap must still precede the optional late EQ.
                const double beforeEq = late ? peaks[3] : peaks[0];
                QVERIFY(beforeEq > 0.0);
                QVERIFY(peaks[1] > 0.3 * beforeEq && peaks[1] < 0.7 * beforeEq);
                QVERIFY(std::abs(peaks[3] - peaks[2]) < 1e-5);
                QVERIFY(peaks[4] > 0.0);
            }
        }
    }

    void transmitSpectrumReadsTheAnalyzerTap()
    {
        // Match WdspEngine::createTxChannel and tst_tx_analyzer_skirt.
        // This isolated channel has no connection, worker or radio output.
        constexpr int kChannel = WdspEngine::kTxChannelId;
        constexpr int kSize = WdspEngine::kTxDspBufferSize;
        constexpr int kRate = WdspEngine::kTxDspSampleRate;
        constexpr int kFrame = 1024;
        constexpr int kToneBin = 16; // 1500 Hz at 96 kHz
        TxAnalyzer analyzer(TxAnalyzer::kTxDispId);
        analyzer.applyStationRates();
        analyzer.setBlockSize(kSize);
        analyzer.setSpectrumWindow(-4000, 4000);
        analyzer.setNumPixels(1200);
        analyzer.start();
        analyzer.stop();
        OpenChannel(kChannel, kSize, kSize, kRate, kRate, kRate,
                    1, 1, 0.010, 0.025, 0.000, 0.010, 1);
        const auto closeChannel = qScopeGuard([] { CloseChannel(kChannel); });
        TXASetSipMode(kChannel, 1);
        TXASetSipDisplay(kChannel, TxAnalyzer::kTxDispId);
        std::array<float, kSize> input{}, zero{}, left{}, right{};
        for (int i = 0; i < kSize; ++i) {
            input[i] = float(0.1 * std::cos(2.0 * std::numbers::pi * kToneBin * i / kFrame));
        }
        unsigned submitted = 0;
        const auto feed = [&] {
            int error = 0;
            fexchange2(kChannel, input.data(), zero.data(), left.data(), right.data(), &error);
            QCOMPARE(error, 0);
            ++submitted;
        };
        for (int i = 0; i < 80; ++i) { feed(); }
        int rate = 0;
        std::vector<float> view(kFrame);
        // WDSP primes Sem_OutReady before the first exchange (iobuffs.c,
        // create_iobuffs). A returned output can leave input blocks queued.
        // At equal rates each exchange advances xsiphon once. Observe that
        // counter without requesting a capture before checking block counts.
        const auto processed = [&] { return NereusAudioFrame(kChannel, 1, nullptr, 0, &rate); };
        QTRY_COMPARE_WITH_TIMEOUT(processed(), submitted, 2000);
        // The meter-only path reports the running analyzer without arming
        // a copy. The first actual sample request starts a fresh capture.
        QCOMPARE(NereusAudioFrame(kChannel, 1, nullptr, kFrame, &rate), 0u);
        QCOMPARE(NereusAudioFrame(kChannel, 1, view.data(), kFrame, nullptr), 0u);
        QCOMPARE(NereusAudioFrame(kChannel, 1, view.data(), -1, &rate), 0u);
        feed();
        QTRY_COMPARE_WITH_TIMEOUT(processed(), submitted, 2000);
        QCOMPARE(NereusAudioFrame(kChannel, 1, view.data(), kFrame, &rate), 0u);
        for (int i = 0; i < 4; ++i) { feed(); }
        QTRY_COMPARE_WITH_TIMEOUT(processed(), submitted, 2000);
        const auto sequence = NereusAudioFrame(kChannel, 1, view.data(), kFrame, &rate);
        QVERIFY(sequence);
        QCOMPARE(rate, kRate);
        const auto bins = AudioTools::spectrum(view);
        QCOMPARE(bins.size(), kFrame / 2);
        const auto peak = std::max_element(bins.cbegin(), bins.cend());
        QCOMPARE(int(peak - bins.cbegin()), kToneBin);
        // Cross-check the calibrated graph against the measured sine RMS.
        double sumSquares = 0;
        for (const double sample : view) { sumSquares += sample * sample; }
        const double peakDb = 10.0 * std::log10(2.0 * sumSquares / kFrame);
        QVERIFY(std::abs(*peak - peakDb) < 0.1);
        // Requests spanning several DSP blocks must not publish a partial
        // frame, even when a second reader polls between the blocks.
        constexpr int kLongFrame = 3 * kSize;
        std::vector<float> longer(kLongFrame);
        QCOMPARE(NereusAudioFrame(kChannel, 1, longer.data(), kLongFrame, &rate), 0u);
        for (int block = 1; block < 3; ++block) {
            feed();
            QTRY_COMPARE_WITH_TIMEOUT(processed(), submitted, 2000);
            QCOMPARE(NereusAudioFrame(kChannel, 1, longer.data(), kLongFrame, &rate), 0u);
        }
        feed();
        QTRY_COMPARE_WITH_TIMEOUT(processed(), submitted, 2000);
        QCOMPARE(NereusAudioFrame(kChannel, 1, longer.data(), kLongFrame, &rate), submitted);
        const auto longBins = AudioTools::spectrum(longer);
        QCOMPARE(int(std::max_element(longBins.cbegin(), longBins.cend()) - longBins.cbegin()), kToneBin);
    }

    void audioCheckStaysInReceiveAndYieldsToVox()
    {
        // Loopback P1 radio, fake speakers and capture, no physical device.
        auto& settings = AppSettings::instance();
        settings.clear();
        const auto clear = qScopeGuard([&] { settings.clear(); });
        auto harness = Test::ConnectableRadioModel::create();
        QVERIFY(harness);
        auto& model = harness->model();
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);
        QTRY_VERIFY_WITH_TIMEOUT(model.txChannel() && model.txChannel()->isWdspReady(), 10000);
        auto* tx = model.txChannel();
        auto* mox = model.moxController();
        QVERIFY(mox);
        auto& profile = model.transmitModel();
        profile.setTxAlcMaxGain(120);
        const auto saved = AudioTools::encode(profile);
        tools->reload();
        for (int stage = 0; stage < 4; ++stage) {
            QVERIFY(settings.value(AudioTools::guardKey(stage)).toString() != QStringLiteral("True"));
            QCOMPARE(tools->trim(stage), 0.0);
        }
        QVERIFY(!profile.voxEnabled());
        QVERIFY(!mox->isMox());
        model.setOtherDeviceHoldsRefusal([] { return QStringLiteral("Phone holds transmit"); });
        model.reportTransmitHolderChanged();
        QVERIFY(!tools->setCheck(true));
        QVERIFY(!tools->checking());
        QVERIFY(!mox->transmitBlockReason().contains("Audio Check"));
        model.setOtherDeviceHoldsRefusal({});
        model.reportTransmitHolderChanged();
        QVERIFY(tools->setCheck(true));
        QVERIFY(tools->checking());
        QVERIFY(mox->transmitBlockReason().contains("Audio Check"));
        QTRY_VERIFY(tx->voxListeningForTest());
        QVERIFY(!tx->isRunning());
        QVERIFY(!model.isTransmitting());
        // Wait for real WDSP RX frames, with the TX check active. Check
        // the station request path as well as the local display signal.
        auto* rx = model.activeSlice();
        QVERIFY(rx);
        const int id = rx->sliceIndex();
        QSignalSpy frames(tools, &AudioTools::audioFrame);
        const auto frameReady = [&] {
            const auto data = tools->snapshot(id, 3);
            const auto report = QJsonDocument::fromJson(data.toUtf8()).object();
            return report.value("peaks").toArray().size() == 5 && report.value("bins").toArray().size() == 512;
        };
        QTRY_VERIFY_WITH_TIMEOUT(frameReady(), 5000);
        QVERIFY(!frames.isEmpty());
        // A local Audio Check never feeds a paired device's TX meters.
        QVERIFY(QJsonDocument::fromJson(tools->snapshot(-1, 3, 1, 1).toUtf8()).object().isEmpty());
        QVERIFY(!mox->isMox());
        QVERIFY(!tx->isRunning());
        profile.setVoxEnabled(true);
        QVERIFY(!tools->checking());
        QVERIFY(!tools->setCheck(true));
        profile.setVoxEnabled(false);
        QTRY_VERIFY(!tx->voxListeningForTest());
        QVERIFY(tools->setCheck(true));
        QTRY_VERIFY(tx->voxListeningForTest());
        model.setOtherDeviceHoldsRefusal([] { return QStringLiteral("Phone holds transmit"); });
        model.reportTransmitHolderChanged();
        QVERIFY(!tools->checking());
        QVERIFY(!mox->transmitBlockReason().contains("Audio Check"));
        QTRY_VERIFY(!tx->voxListeningForTest());
        QVERIFY(!tools->setCheck(true));
        const auto report = QJsonDocument::fromJson(tools->snapshot(-1, 3, 1, 1).toUtf8()).object();
        QVERIFY(!report.contains("peaks"));
        QVERIFY(!report.contains("bins"));
        QVERIFY(!report.contains("resetToken"));
        model.setOtherDeviceHoldsRefusal({});
        model.reportTransmitHolderChanged();
        QVERIFY(!tools->checking());
        QVERIFY(tools->setCheck(true));
        QVERIFY(tools->setCheck(false));
        QTRY_VERIFY(!tx->voxListeningForTest());
        QVERIFY(!tx->isRunning());
        QVERIFY(!model.isTransmitting());
        QVERIFY(!mox->transmitBlockReason().contains("Audio Check"));
        QCOMPARE(profile.txAlcMaxGain(), 120);
        QCOMPARE(tx->lastTxAlcMaxGainDbForTest(), 120.0);
        QCOMPARE(AudioTools::encode(profile), saved);
        // P1FakeRadio.h:85-89 stores both C0..C4 sets as ten bytes.
        // C0 bit 0 is MOX, per dsopenhpsdr1.v:297 and tst_p1_mox_wire.
        constexpr int kMoxMask = 0x01;
        const auto sent = harness->fake().ep2CcReceived();
        QVERIFY(!sent.isEmpty());
        for (const auto& frame : sent) {
            QCOMPARE(frame.size(), 10);
            QVERIFY(!(frame[0] & kMoxMask));
            QVERIFY(!(frame[5] & kMoxMask));
        }
        QVERIFY(tools->setCheck(true));
        model.disconnectFromRadio();
        QVERIFY(!tools->checking());
        QVERIFY(!tools->setCheck(true));
    }
#endif
    void remoteFramesAreBoundAndNotReplayed()
    {
        RadioModel model(RadioModel::Role::Remote);
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);
        QVERIFY(!tools->setCheck(true));
        QSignalSpy frames(tools, &AudioTools::audioFrame);
        const QString data = QStringLiteral(R"({"m":10,"peaks":[-32,-30,-28,-29,-24]})");
        QVERIFY(tools->beginRead(1, 3, 2));
        QVERIFY(!tools->beginRead(2, 3, 2));
        tools->acceptRead(2, data);
        QCOMPARE(frames.size(), 0);
        tools->acceptRead(1, data);
        QCOMPARE(frames.size(), 1);
        QCOMPARE(frames.at(0).at(0).toInt(), 3);
        QCOMPARE(frames.at(0).at(3).value<QVector<double>>().last(), -24.0);
        QVERIFY(tools->beginRead(3, 3, 2));
        tools->acceptRead(3, data);
        QCOMPARE(frames.size(), 1);
        tools->clearRemote();
        QVERIFY(tools->beginRead(4, 3, 2));
        tools->acceptRead(4, data);
        QCOMPARE(frames.size(), 2);
    }

    void remoteBadDataDoesNotAdvanceTheClockOrProduceTrims()
    {
        RadioModel model(RadioModel::Role::Remote);
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);
        QSignalSpy frames(tools, &AudioTools::audioFrame);
        QVERIFY(!tools->guardReportFresh());
        QVERIFY(tools->beginRead(10, -1, 2));
        tools->acceptRead(10, QStringLiteral(R"({"m":3,"peaks":[-9,-8,null,-6,-5,-4],"trims":[null,-2,0,0]})"));
        QCOMPARE(frames.size(), 0);
        QVERIFY(!tools->guardReportFresh());
        QCOMPARE(tools->trim(1), 0.0);
        QVERIFY(tools->beginRead(11, -1, 2));
        tools->acceptRead(11, QStringLiteral(R"({"m":3,"peaks":[-9,-8,-7,-6,-5,-4],"trims":[0,-2,0,0]})"));
        QCOMPARE(frames.size(), 1);
        QVERIFY(tools->guardReportFresh());
        QCOMPARE(tools->trim(1), -2.0);
        QTRY_VERIFY(!tools->guardReportFresh());
        QVERIFY(tools->beginRead(12, -1, 1));
        tools->acceptRead(12, QStringLiteral(R"({"trims":[0,-4,0,0]})"));
        QVERIFY(!tools->guardReportFresh());
        QCOMPARE(tools->trim(1), -2.0);
        QVERIFY(tools->beginRead(13, -1, 2));
        tools->clearRemote();
        tools->acceptRead(13, QStringLiteral(R"({"trims":[0,-6,0,0]})"));
        QCOMPARE(tools->trim(1), 0.0);
        QVERIFY(!tools->guardReportFresh());
    }

    void spectrumRejectsBadSamplesAndUnsolicitedBins()
    {
        std::vector<float> samples(1024, 0.1f);
        QVERIFY(!AudioTools::spectrum(samples).isEmpty());
        samples.back() = std::numeric_limits<float>::quiet_NaN();
        QVERIFY(AudioTools::spectrum(samples).isEmpty());
        RadioModel model(RadioModel::Role::Remote);
        auto* tools = model.findChild<AudioTools*>();
        QSignalSpy frames(tools, &AudioTools::audioFrame);
        QJsonArray bins;
        for (int i = 0; i < 512; ++i) { bins.append(-60.0); }
        const auto payload = [&] {
            const QJsonObject packet{{"bins", bins}, {"s", 100}, {"rate", 48000}};
            return QString::fromUtf8(QJsonDocument(packet).toJson(QJsonDocument::Compact));
        };
        QVERIFY(tools->beginRead(20, 1, 2));
        tools->acceptRead(20, payload());
        QCOMPARE(frames.size(), 0);
        bins[42] = QJsonValue::Null;
        QVERIFY(tools->beginRead(21, 1, 1));
        tools->acceptRead(21, payload());
        QCOMPARE(frames.size(), 0);
        bins[42] = -6.0;
        QVERIFY(tools->beginRead(22, 1, 1));
        tools->acceptRead(22, payload());
        QCOMPARE(frames.size(), 1);
        QCOMPARE(frames.at(0).at(1).value<QVector<float>>().at(42), -6.0f);
        QCOMPARE(frames.at(0).at(2).toInt(), 48000);
    }

    void receiveEqBypassTracksModeAndSlice()
    {
        auto& settings = AppSettings::instance();
        settings.clear();
        const auto clear = qScopeGuard([&] { settings.clear(); });
        SliceModel slice(2);
        slice.setDspMode(DSPMode::USB);
        QVERIFY(!AudioTools::receiveEqActive(slice));
        TransmitModel eq;
        eq.setTxEqEnabled(true);
        settings.setValue(AudioTools::profileKey(-1), AudioTools::encode(eq));
        QVERIFY(AudioTools::receiveEqActive(slice));
        for (auto mode : {DSPMode::DIGU, DSPMode::DIGL, DSPMode::DRM, DSPMode::SPEC}) {
            slice.setDspMode(mode);
            QVERIFY(!AudioTools::receiveEqActive(slice));
        }
        slice.setDspMode(DSPMode::CWL);
        QVERIFY(AudioTools::receiveEqActive(slice));
        settings.setValue(AudioTools::profileKey(2) + QStringLiteral("/Bypass"), QStringLiteral("True"));
        QVERIFY(!AudioTools::receiveEqActive(slice));
        SliceModel sibling(3);
        sibling.setDspMode(DSPMode::USB);
        QVERIFY(AudioTools::receiveEqActive(sibling));
        settings.setValue(AudioTools::profileKey(3) + QStringLiteral("/Override"), QStringLiteral("True"));
        QVERIFY(!AudioTools::receiveEqActive(sibling));
        settings.setValue(AudioTools::profileKey(3), AudioTools::encode(eq));
        QVERIFY(AudioTools::receiveEqActive(sibling));
    }

    void remoteProviderIsScopedBySensor()
    {
        RadioModel model(RadioModel::Role::Remote);
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);
        QVERIFY(tools->beginRead(7, -2, 2));
        tools->acceptRead(7, QStringLiteral(R"({"test":{"name":"Simulated","fwdpwr":12.5,"refpwr":0.4,"swr":1.4}})"));
        QVERIFY(tools->waveNode(1).isEmpty());
        QCOMPARE(tools->waveNode(2).value("test").toObject().value("fwdpwr").toDouble(), 12.5);
        tools->clearRemote();
        QVERIFY(tools->waveNode(2).isEmpty());
    }

    void waveNodeLimitsAgeAndSharesReads()
    {
        RadioModel model(RadioModel::Role::Remote);
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);
        QSignalSpy requests(tools, &AudioTools::remoteRead);
        tools->waveNode(0);
        tools->waveNode(5);
        tools->waveNode(1, false);
        QCOMPARE(requests.size(), 0);
        tools->waveNode(1);
        tools->waveNode(1);
        QCOMPARE(requests.size(), 1);
        QCOMPARE(requests.at(0).at(0).toInt(), -2);
        QCOMPARE(requests.at(0).at(1).toInt(), 1);
        QCOMPARE(AudioTools::waveNodeSensor(QStringLiteral("swr1")), 1);
        QCOMPARE(AudioTools::waveNodeSensor(QStringLiteral("refpwr4")), 4);
        QCOMPARE(AudioTools::waveNodeSensor(QStringLiteral("fwdpwr12")), 0);
        QCOMPARE(AudioTools::waveNodeSensor(QStringLiteral("swr0")), 0);
        QCOMPARE(AudioTools::waveNodeSensor(QStringLiteral("myfwdpwr1")), 0);
        QVERIFY(tools->beginRead(20, -2, 1));
        tools->acceptRead(20, QStringLiteral(R"({"bridge":{"name":"Bridge","fwdpwr":0,"refpwr":3.6,"swr":0.5,"ageMs":{"fwdpwr":0,"refpwr":3000,"swr":0}}})"));
        const auto data = tools->waveNode(1, false).value("bridge").toObject();
        QCOMPARE(data.value("fwdpwr").toDouble(-1), 0.0);
        QCOMPARE(data.value("refpwr").toDouble(), -1.0);
        QCOMPARE(data.value("swr").toDouble(), -1.0);
        tools->clearRemote();
        QVERIFY(tools->waveNode(1).isEmpty());
        QCOMPARE(requests.size(), 2);
    }

    void independentProfiles()
    {
        TransmitModel tx;
        const QString original = AudioTools::encode(tx);
        TransmitModel rx;
        rx.setTxEqEnabled(true);
        rx.setTxEqBand(3, 5);
        rx.setTxEqPreamp(-4);
        const QString saved = AudioTools::encode(rx);
        TransmitModel reopened;
        AudioTools::decode(reopened, saved);
        QCOMPARE(reopened.txEqBand(3), 5);
        QCOMPARE(reopened.txEqPreamp(), -4);
        QVERIFY(reopened.txEqEnabled());
        QCOMPARE(AudioTools::encode(tx), original);
        AudioTools::decode(reopened, QStringLiteral("bad"));
        QVERIFY(!reopened.txEqEnabled());
    }
    void sliceOverride()
    {
        AppSettings::instance().clear();
        QCOMPARE(AudioTools::selectedProfile(3), AudioTools::profileKey(-1));
        AppSettings::instance().setValue(AudioTools::profileKey(3) + QStringLiteral("/Override"), QStringLiteral("True"));
        QCOMPARE(AudioTools::selectedProfile(3), AudioTools::profileKey(3));
        QCOMPARE(AudioTools::selectedProfile(2), AudioTools::profileKey(-1));
        AppSettings::instance().clear();
    }
};
QTEST_GUILESS_MAIN(AudioToolsTest)
#include "tst_audio_tools.moc"
