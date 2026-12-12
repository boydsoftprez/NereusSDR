// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
#include "models/AudioTools.h"
#include "models/RadioModel.h"
#include <QJsonDocument>
#include "models/TransmitModel.h"
#include "core/AppSettings.h"
#include <QtTest>

using namespace NereusSDR;
class AudioToolsTest : public QObject {
    Q_OBJECT
private slots:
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
