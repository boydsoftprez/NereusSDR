// no-port-check: test fixture asserts OcMatrix model behavior + persistence round-trip
// 2026-12-22: Transverters (VHF0-VHF13): the groups, their actions and the transverters' pins.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Transverters (VHF0-VHF13): the shortwave bands keep the HF pin
// actions. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
#include <QtTest/QtTest>
#include <QScopeGuard>
#include <QSignalSpy>
#include "core/OcMatrix.h"
#include "models/Band.h"
#include "core/AppSettings.h"

using namespace NereusSDR;

class TestOcMatrix : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        // Use a clean isolated AppSettings for each test run.
        AppSettings::instance().clear();
    }

    // Default state — every band × pin × {RX,TX} starts clear (0)
    void default_state_all_clear() {
        OcMatrix m;
        for (int b = int(Band::Band160m); b < int(Band::Count); ++b) {
            for (int pin = 0; pin < 7; ++pin) {
                QVERIFY(!m.pinEnabled(Band(b), pin, false));
                QVERIFY(!m.pinEnabled(Band(b), pin, true));
            }
        }
        QCOMPARE(int(m.maskFor(Band::Band20m, false)), 0);
        QCOMPARE(int(m.maskFor(Band::Band20m, true)),  0);
    }

    // Setting individual pins flips the right bits
    void setPin_flips_bit() {
        OcMatrix m;
        m.setPin(Band::Band20m, /*pin=*/2, /*tx=*/false, true);
        QCOMPARE(int(m.maskFor(Band::Band20m, false)) & 0x04, 0x04);  // pin 2 → bit 2
        QCOMPARE(int(m.maskFor(Band::Band20m, true)),  0);
        QCOMPARE(int(m.maskFor(Band::Band80m, false)), 0);
    }

    // Mask format: bit N = pin N
    void mask_bit_layout() {
        OcMatrix m;
        m.setPin(Band::Band40m, 0, true, true);
        m.setPin(Band::Band40m, 6, true, true);
        const quint8 expected = 0x01 | 0x40;  // pins 0 and 6
        QCOMPARE(int(m.maskFor(Band::Band40m, true)), int(expected));
    }

    // TX pin action mapping — default clear
    void txPinAction_default_clear() {
        OcMatrix m;
        for (int pin = 0; pin < 7; ++pin) {
            for (int act = 0; act < int(OcMatrix::TXPinAction::Count); ++act) {
                QCOMPARE(m.pinAction(OcGroup::Hf, pin), OcMatrix::TXPinAction::MoxTuneTwoTone);
            }
        }
    }

    void txPinAction_set_get() {
        OcMatrix m;
        m.setPinAction(OcGroup::Hf, /*pin=*/2, OcMatrix::TXPinAction::Mox);
        m.setPinAction(OcGroup::Hf, /*pin=*/3, OcMatrix::TXPinAction::Tune);
        QCOMPARE(m.pinAction(OcGroup::Hf, 2), OcMatrix::TXPinAction::Mox);
        QCOMPARE(m.pinAction(OcGroup::Hf, 3), OcMatrix::TXPinAction::Tune);
        // Untouched pins still have default
        QCOMPARE(m.pinAction(OcGroup::Hf, 0), OcMatrix::TXPinAction::MoxTuneTwoTone);
    }

    // Per-MAC persistence round-trip
    void persistence_roundtrip() {
        const QString mac = QStringLiteral("aa:bb:cc:dd:ee:ff");

        OcMatrix m1;
        m1.setMacAddress(mac);
        m1.setPin(Band::Band20m, 2, false, true);
        m1.setPin(Band::Band40m, 5, true, true);
        m1.setPinAction(OcGroup::Hf, 3, OcMatrix::TXPinAction::Tune);
        m1.save();

        // Fresh instance — should hydrate from AppSettings
        OcMatrix m2;
        m2.setMacAddress(mac);
        m2.load();
        QVERIFY(m2.pinEnabled(Band::Band20m, 2, false));
        QVERIFY(!m2.pinEnabled(Band::Band20m, 2, true));
        QVERIFY(m2.pinEnabled(Band::Band40m, 5, true));
        QCOMPARE(m2.pinAction(OcGroup::Hf, 3), OcMatrix::TXPinAction::Tune);
    }

    // resetDefaults() clears every cell back to Thetis init state
    void resetDefaults_restores_init_state() {
        OcMatrix m;
        m.setPin(Band::Band20m, 2, false, true);
        m.setPinAction(OcGroup::Hf, 3, OcMatrix::TXPinAction::Mox);
        m.resetDefaults();
        QCOMPARE(int(m.maskFor(Band::Band20m, false)), 0);
        // After reset, pin actions restore to Thetis init: MOX_TUNE_TWOTONE
        QCOMPARE(m.pinAction(OcGroup::Hf, 3), OcMatrix::TXPinAction::MoxTuneTwoTone);
    }

    // changed() signal fires on setPin / setPinAction
    void changed_signal_fires_on_setPin() {
        OcMatrix m;
        QSignalSpy spy(&m, &OcMatrix::changed);
        m.setPin(Band::Band20m, 2, false, true);
        QCOMPARE(spy.count(), 1);
    }

    void changed_signal_fires_on_setPinAction() {
        OcMatrix m;
        QSignalSpy spy(&m, &OcMatrix::changed);
        m.setPinAction(OcGroup::Hf, 0, OcMatrix::TXPinAction::Mox);
        QCOMPARE(spy.count(), 1);
    }

    // Issue #191 regression: setPin must persist immediately (no explicit
    // save() needed). The HF/SWL OC tab toggle handlers only call
    // setPin(); they don't follow up with save(). Before the fix, user
    // edits never reached AppSettings and were lost on app restart.
    void setPin_persists_without_explicit_save() {
        const QString mac = QStringLiteral("11:22:33:44:55:66");

        OcMatrix m1;
        m1.setMacAddress(mac);
        m1.setPin(Band::Band20m, 3, /*tx=*/false, true);
        m1.setPin(Band::Band40m, 1, /*tx=*/true,  true);
        // No m1.save() — mimics the OcOutputsHfTab / OcOutputsSwlTab
        // checkbox toggle paths.

        OcMatrix m2;
        m2.setMacAddress(mac);
        m2.load();
        QVERIFY(m2.pinEnabled(Band::Band20m, 3, /*tx=*/false));
        QVERIFY(m2.pinEnabled(Band::Band40m, 1, /*tx=*/true));
        QVERIFY(!m2.pinEnabled(Band::Band20m, 3, /*tx=*/true));
    }

    // Issue #191 regression: setPinAction must persist immediately.
    void setPinAction_persists_without_explicit_save() {
        const QString mac = QStringLiteral("22:33:44:55:66:77");

        OcMatrix m1;
        m1.setMacAddress(mac);
        m1.setPinAction(OcGroup::Hf, 2, OcMatrix::TXPinAction::Mox);
        m1.setPinAction(OcGroup::Hf, 5, OcMatrix::TXPinAction::TuneTwoTone);
        // No explicit save() — mimics the HF tab pin-action lambda.

        OcMatrix m2;
        m2.setMacAddress(mac);
        m2.load();
        QCOMPARE(m2.pinAction(OcGroup::Hf, 2), OcMatrix::TXPinAction::Mox);
        QCOMPARE(m2.pinAction(OcGroup::Hf, 5), OcMatrix::TXPinAction::TuneTwoTone);
    }

    // Issue #191 regression: resetDefaults must persist immediately so
    // that the user-visible "Reset OC defaults" button survives restart.
    // Establish a non-default baseline via an explicit save() first, so
    // that the post-reset cleared state is observably different from the
    // pre-reset baseline (otherwise an unpersisted reset looks identical
    // to the baseline-default-everywhere case and the test passes
    // coincidentally).
    void resetDefaults_persists_without_explicit_save() {
        const QString mac = QStringLiteral("33:44:55:66:77:88");

        OcMatrix m1;
        m1.setMacAddress(mac);
        m1.setPin(Band::Band20m, 0, /*tx=*/false, true);
        m1.setPinAction(OcGroup::Hf, 0, OcMatrix::TXPinAction::Mox);
        m1.save();  // explicit save → baseline is durable

        OcMatrix m2;
        m2.setMacAddress(mac);
        m2.load();
        QVERIFY(m2.pinEnabled(Band::Band20m, 0, /*tx=*/false));  // baseline visible
        m2.resetDefaults();
        // No explicit save() — mimics OcOutputsHfTab::onResetClicked().

        OcMatrix m3;
        m3.setMacAddress(mac);
        m3.load();
        QVERIFY(!m3.pinEnabled(Band::Band20m, 0, /*tx=*/false));
        QCOMPARE(m3.pinAction(OcGroup::Hf, 0), OcMatrix::TXPinAction::MoxTuneTwoTone);
    }

    // R-R3-46: save() writes only the keys whose saved value differs, so
    // one pin click in a remote window is one write to the Core (not the
    // whole matrix), and the result reads back the same.
    void save_writes_only_the_keys_that_changed() {
        const QString mac = QStringLiteral("44:55:66:77:88:99");
        OcMatrix m;
        m.setMacAddress(mac);
        m.save();  // all defaults: nothing differs from an empty store
        QStringList written;
        AppSettings::instance().setChangeHook([&written](const QString& key) { written << key; });
        const auto unhook = qScopeGuard([] { AppSettings::instance().setChangeHook(nullptr); });
        m.setPin(Band::Band20m, 3, /*tx=*/false, true);  // setPin saves
        QCOMPARE(written, QStringList{QStringLiteral("hardware/%1/oc/rx/20m/pin4").arg(mac)});
        written.clear();
        m.setPinAction(OcGroup::Hf, 2, OcMatrix::TXPinAction::Tune);
        QCOMPARE(written, QStringList{QStringLiteral("hardware/%1/oc/actions/pin3/action").arg(mac)});
        written.clear();
        m.save();
        QVERIFY(written.isEmpty());

        OcMatrix reread;
        reread.setMacAddress(mac);
        reread.load();
        QVERIFY(reread.pinEnabled(Band::Band20m, 3, false));
        QCOMPARE(reread.pinAction(OcGroup::Hf, 2), OcMatrix::TXPinAction::Tune);
        QCOMPARE(reread.pinAction(OcGroup::Hf, 0), OcMatrix::TXPinAction::MoxTuneTwoTone);
    }

    // The groups of Penny.cs getGroup (202-257 [v2.10.3.15]).
    void groups_are_thetis_groups()
    {
        for (int b = 0; b < int(Band::Count); ++b) {
            const Band band = Band(b);
            const OcGroup expected = isTransverterBand(band) ? OcGroup::Transverter
                : (band >= Band::SwlFirst && band <= Band::SwlLast) ? OcGroup::Swl
                                                                    : OcGroup::Hf;
            QCOMPARE(int(ocGroupForBand(band)), int(expected));
        }
        QCOMPARE(int(ocGroupForBand(Band::Band2m)), int(OcGroup::Hf));
        QCOMPARE(int(ocGroupForBand(Band::VHF13)), int(OcGroup::Transverter));
    }

    // Every action against MOX, TUNE and two-tone, each group by its own
    // action. The columns are the switch at Penny.cs:332-352 [v2.10.3.15].
    void mask_follows_the_groups_action_data()
    {
        QTest::addColumn<int>("action");
        QTest::addColumn<QString>("on");  // tx, tune, twoTone counted as bits 0-2
        using A = OcMatrix::TXPinAction;
        //                                                        01234567
        QTest::newRow("MOX") << int(A::Mox) << QStringLiteral("01000000");
        QTest::newRow("TUNE") << int(A::Tune) << QStringLiteral("00110011");
        QTest::newRow("TWOTONE") << int(A::TwoTone) << QStringLiteral("00001111");
        QTest::newRow("MOX_TUNE") << int(A::MoxTune) << QStringLiteral("01110000");
        QTest::newRow("MOX_TWOTONE") << int(A::MoxTwoTone) << QStringLiteral("01001100");
        QTest::newRow("TUNE_TWOTONE") << int(A::TuneTwoTone) << QStringLiteral("00111111");
        QTest::newRow("MOX_TUNE_TWOTONE") << int(A::MoxTuneTwoTone) << QStringLiteral("01111111");
    }
    void mask_follows_the_groups_action()
    {
        QFETCH(int, action);
        QFETCH(QString, on);
        for (const Band band : {Band::Band20m, Band::VHF0, Band::VHF13, Band::Band49m}) {
            OcMatrix m;
            m.setPin(band, 4, /*tx=*/true, true);
            m.setPin(band, 4, /*tx=*/false, true);
            const OcGroup group = ocGroupForBand(band);
            for (const OcGroup other : {OcGroup::Hf, OcGroup::Transverter, OcGroup::Swl}) {
                // The other groups' actions must not count.
                m.setPinAction(other, 4, OcMatrix::TXPinAction(
                                             other == group ? action : (action + 3) % 7));
            }
            for (int state = 0; state < 8; ++state) {
                const bool tx = (state & 1) != 0;
                const bool tune = (state & 2) != 0;
                const bool twoTone = (state & 4) != 0;
                if (!tx) {
                    // Receiving, the receive pins, whatever the action.
                    QCOMPARE(int(m.maskFor(band, tx, tune, twoTone)), 0x10);
                    continue;
                }
                QVERIFY2((m.maskFor(band, tx, tune, twoTone) == 0x10) == (on.at(state) == u'1'),
                         qPrintable(QStringLiteral("%1 state %2").arg(bandLabel(band)).arg(state)));
            }
        }
    }

    // Thetis has no handlers for VHF12 and VHF13, so its pins there never
    // work; ours do, all seven.
    void every_transverter_has_seven_pins()
    {
        OcMatrix m;
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            const Band band = bandForTransverterSlot(slot);
            for (int pin = 0; pin < 7; ++pin) {
                m.setPin(band, pin, /*tx=*/false, true);
                m.setPin(band, pin, /*tx=*/true, true);
            }
            QCOMPARE(int(m.maskFor(band, false)), 0x7F);
            QCOMPARE(int(m.maskFor(band, true)), 0x7F);
        }
    }

    // From Thetis enums.cs:310-322 [v2.10.3.15], the bands' own numbers.
    void transverter_bands_keep_thetis_numbers()
    {
        QCOMPARE(OcMatrix::extCtrlBandIndex(Band::VHF0), 13);
        QCOMPARE(OcMatrix::extCtrlBandIndex(Band::VHF13), 26);
    }

    // The saved HF actions stay under the key they have always had, so they
    // load, and an older version still reads them. The shortwave broadcast
    // bands used that one set too, so theirs starts as it until it has been
    // written; a transverter's starts at the default.
    void saved_actions_are_the_hf_groups()
    {
        const QString mac = QStringLiteral("55:66:77:88:99:aa");
        const QString key = QStringLiteral("hardware/%1/oc/actions/%2pin2/action").arg(mac);
        AppSettings::instance().setValue(key.arg(QString()), QStringLiteral("mox"));
        OcMatrix m;
        m.setMacAddress(mac);
        m.load();
        QCOMPARE(m.pinAction(OcGroup::Hf, 1), OcMatrix::TXPinAction::Mox);
        QCOMPARE(m.pinAction(OcGroup::Transverter, 1), OcMatrix::TXPinAction::MoxTuneTwoTone);
        QCOMPARE(m.pinAction(OcGroup::Swl, 1), OcMatrix::TXPinAction::Mox);
        QCOMPARE(m.pinAction(OcGroup::Swl, 2), OcMatrix::TXPinAction::MoxTuneTwoTone);

        m.setPinAction(OcGroup::Transverter, 1, OcMatrix::TXPinAction::Tune);
        QCOMPARE(AppSettings::instance().value(key.arg(QString())).toString(), QStringLiteral("mox"));
        QCOMPARE(AppSettings::instance().value(key.arg(QStringLiteral("transverter/"))).toString(),
                 QStringLiteral("tune"));
        OcMatrix reread;
        reread.setMacAddress(mac);
        reread.load();
        QCOMPARE(reread.pinAction(OcGroup::Hf, 1), OcMatrix::TXPinAction::Mox);
        QCOMPARE(reread.pinAction(OcGroup::Transverter, 1), OcMatrix::TXPinAction::Tune);
    }

    // They follow it until they are written, and are their own from then on, a
    // pin set back to the default included.
    void shortwave_actions_leave_the_hf_ones_when_written()
    {
        const QString mac = QStringLiteral("55:66:77:88:99:ab");
        const QString key = QStringLiteral("hardware/%1/oc/actions/pin2/action").arg(mac);
        AppSettings::instance().setValue(key, QStringLiteral("mox"));
        {
            OcMatrix m;
            m.setMacAddress(mac);
            m.load();
            m.setPinAction(OcGroup::Hf, 1, OcMatrix::TXPinAction::Tune);
            QCOMPARE(m.pinAction(OcGroup::Swl, 1), OcMatrix::TXPinAction::Tune);
        }
        {
            OcMatrix m;
            m.setMacAddress(mac);
            m.load();
            QCOMPARE(m.pinAction(OcGroup::Swl, 1), OcMatrix::TXPinAction::Tune);
            m.setPinAction(OcGroup::Swl, 1, OcMatrix::TXPinAction::MoxTuneTwoTone);
        }
        OcMatrix m;
        m.setMacAddress(mac);
        m.load();
        QCOMPARE(m.pinAction(OcGroup::Hf, 1), OcMatrix::TXPinAction::Tune);
        QCOMPARE(m.pinAction(OcGroup::Swl, 1), OcMatrix::TXPinAction::MoxTuneTwoTone);
    }

    void reset_transverters_leaves_the_other_bands()
    {
        OcMatrix m;
        m.setPin(Band::VHF0, 1, true, true);
        m.setPin(Band::VHF13, 2, false, true);
        m.setPin(Band::Band20m, 3, true, true);
        m.setPin(Band::Band49m, 4, false, true);
        m.setPinAction(OcGroup::Transverter, 1, OcMatrix::TXPinAction::Tune);
        m.setPinAction(OcGroup::Hf, 1, OcMatrix::TXPinAction::Tune);
        QSignalSpy spy(&m, &OcMatrix::changed);
        m.resetTransverters();
        QCOMPARE(spy.count(), 1);
        QVERIFY(!m.pinEnabled(Band::VHF0, 1, true));
        QVERIFY(!m.pinEnabled(Band::VHF13, 2, false));
        QCOMPARE(m.pinAction(OcGroup::Transverter, 1), OcMatrix::TXPinAction::MoxTuneTwoTone);
        QVERIFY(m.pinEnabled(Band::Band20m, 3, true));
        QVERIFY(m.pinEnabled(Band::Band49m, 4, false));
        QCOMPARE(m.pinAction(OcGroup::Hf, 1), OcMatrix::TXPinAction::Tune);
    }
};

QTEST_APPLESS_MAIN(TestOcMatrix)
#include "tst_oc_matrix.moc"
