// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
#include "models/AudioTools.h"
#include "models/RadioModel.h"
#include <QJsonDocument>
#include "models/TransmitModel.h"
#include "core/AppSettings.h"
#include "core/wdsp_api.h"
#include <QScopeGuard>
#include <QtTest>
#include <array>
#include <cmath>
#include <numbers>

using namespace NereusSDR;
class AudioToolsTest : public QObject {
    Q_OBJECT
private slots:
#ifdef HAVE_WDSP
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
