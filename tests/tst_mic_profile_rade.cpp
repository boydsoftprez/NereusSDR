// no-port-check: NereusSDR-original unit-test file.
// =================================================================
// tests/tst_mic_profile_rade.cpp  (NereusSDR)
// =================================================================
//
// Unit tests for the "RADE" factory MicProfileManager preset
// (Phase 3R Task K1).
//
// RADE is the NereusSDR-native digital voice mode driven by the
// vendored RADE neural codec (third_party/rade), wired up in Phase
// 3R Tasks I1-J4.  In RADE the profile's mic gain, EQ and leveler act on
// the voice before the encoder, and TxChannel holds the transmitter's own
// processors off whatever the profile says (R-DV-08).  The "RADE" factory
// profile is a sensible start for the voice: no EQ and a gentle leveler.
//
// Test surface:
//   - radeProfileExistsInFactoryList:    "RADE" is seeded on first launch.
//   - radeProfileHasEqDisabled:          TXEQEnabled=False, 10 band gains 0.
//   - radeProfileHasLevelerOn:           Lev_On=True with conservative caps.
//   - radeProfileHasAlcOff:              ALC_MaximumGain=0.
//   - radeProfileHasCfcCessbPhRotOff:    All three TXA-chain stages off.
//   - radeProfileShapesTheVoice:         its values reach the voice ahead of
//                                        the encoder.
//
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-31 — The profile's values reach the voice ahead of the encoder
//                 (R-DV-08); the comments say so. J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-05-11 — Phase 3R Task K1: initial test file. NereusSDR-native;
//                 no Thetis upstream (RADE was not a Thetis mode).
//                 J.J. Boyd (KG4VCF), with AI-assisted implementation
//                 via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "core/MicProfileManager.h"
#include "core/TxChannel.h"
#include "core/dsp/VoiceTxChain.h"
#include "models/RadioModel.h"
#include "models/TransmitModel.h"

#include <array>
#include <cmath>

using namespace NereusSDR;

static const QString kMacA = QStringLiteral("aa:bb:cc:11:22:33");

class TstMicProfileRade : public QObject {
    Q_OBJECT

private slots:

    void initTestCase()
    {
        AppSettings::instance().clear();
    }

    void init()
    {
        AppSettings::instance().clear();
    }

    // The "RADE" preset is one of the factory-seeded profiles.  After
    // first-launch seed, profileNames() must contain it alongside the
    // existing 21 (Default + 20 Thetis factory rows).
    void radeProfileExistsInFactoryList()
    {
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();

        const QStringList names = mgr.profileNames();
        QVERIFY2(names.contains(QStringLiteral("RADE")),
                 "RADE factory profile missing from first-launch seed");
    }

    // The TX EQ shapes the voice ahead of the encoder.  The preset
    // disables it and flattens all 10 bands to 0 dB so users do not get
    // a surprise voicing when they switch a slice into RADE.
    void radeProfileHasEqDisabled()
    {
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();

        TransmitModel tm;
        QVERIFY(mgr.setActiveProfile(QStringLiteral("RADE"), &tm));

        QCOMPARE(tm.txEqEnabled(), false);
        for (int i = 0; i < 10; ++i) {
            QCOMPARE(tm.txEqBand(i), 0);
        }
    }

    // The Leveler stays on because freedv-gui's RADE TX pipeline runs
    // a WebRTC AGC at -9 dBFS target.  NereusSDR's Lev_MaxGain (dB)
    // and Lev_Decay (ms) are the closest equivalent parameters.
    void radeProfileHasLevelerOn()
    {
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();

        TransmitModel tm;
        QVERIFY(mgr.setActiveProfile(QStringLiteral("RADE"), &tm));

        QCOMPARE(tm.txLevelerOn(), true);
        // 2026-05-12: bench feedback dropped Lev_MaxGain 15->6 dB and
        // Lev_Decay 100->300 ms on the RADE preset (see
        // MicProfileManager.cpp:748-755) to stop AGC pumping that was
        // distorting the modem characteristics.  Test updated to match.
        QCOMPARE(tm.txLevelerMaxGain(), 6);
        QCOMPARE(tm.txLevelerDecay(), 300);
    }

    // ALC_MaximumGain=0 leaves the ALC able to limit and never to add
    // gain, which is what TxChannel holds it at in RADE anyway.
    void radeProfileHasAlcOff()
    {
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();

        TransmitModel tm;
        QVERIFY(mgr.setActiveProfile(QStringLiteral("RADE"), &tm));

        QCOMPARE(tm.txAlcMaxGain(), 0);
    }

    // CFC, CESSB, and Phase Rotator are held off in RADE whatever the
    // profile says.  The preset has each off for use in another mode.
    void radeProfileHasCfcCessbPhRotOff()
    {
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();

        TransmitModel tm;
        QVERIFY(mgr.setActiveProfile(QStringLiteral("RADE"), &tm));

        QCOMPARE(tm.cfcEnabled(), false);
        QCOMPARE(tm.cessbOn(), false);
        QCOMPARE(tm.phaseRotatorEnabled(), false);
    }

    // R-DV-08: loading the profile changes the voice ahead of the encoder,
    // through the channel's setters.
    void radeProfileShapesTheVoice()
    {
        TxChannel ch(1);
        RadioModel model;
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();
        TransmitModel& tm = model.transmitModel();
        tm.setMicMute(true);  // Thetis name: true = mic in use
        model.wireTransmitChainForTest(&ch);
        ch.setTxMode(DSPMode::RADE_U);
        tm.setTxLevelerOn(false);
        QVERIFY(mgr.setActiveProfile(QStringLiteral("RADE"), &tm));
        QCoreApplication::processEvents();
        QCOMPARE(ch.lastTxLevelerOnForTest(), true);

        // Quiet speech gets the profile's 6 dB and no more.
        std::array<float, 256> block{};  // the channel's own size
        block.fill(0.001f);
        ch.voiceChain()->process(block.data(), int(block.size()));
        const double gain = ch.voiceChain()->levels().levelerGainDb;
        QVERIFY2(std::abs(gain - 6.0) < 0.01, qPrintable(QString::number(gain)));
        model.injectTxChannelForTest(nullptr);
    }
};

QTEST_MAIN(TstMicProfileRade)
#include "tst_mic_profile_rade.moc"
