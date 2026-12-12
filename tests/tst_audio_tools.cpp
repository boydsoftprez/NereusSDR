// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
#include "models/AudioTools.h"
#include "models/TransmitModel.h"
#include "core/AppSettings.h"
#include <QtTest>

using namespace NereusSDR;
class AudioToolsTest : public QObject {
    Q_OBJECT
private slots:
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
