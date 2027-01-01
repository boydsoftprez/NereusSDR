// no-port-check: NereusSDR-original tests for hermes-filter-debug Bug 2.
//
// Hl2IoBoardTab N2ADR-toggle behavioural tests:
//   * onN2adrToggled emits settingChanged("n2adrFilter", ...) — required so
//     HardwarePage::wire() routes the value to per-MAC AppSettings instead
//     of the previous direct global setValue (which broke restore on next
//     launch).
//   * onN2adrToggled mutates the OcMatrix as before (idempotent path).
//   * restoreSettings({}) leaves the OcMatrix ALONE when the persisted key
//     is absent — the previous behaviour was to call onN2adrToggled(false),
//     wiping a matrix that had been correctly populated at connect time.
//   * restoreSettings({"n2adrFilter":"True"}) re-applies the matrix without
//     re-emitting settingChanged (no echo back through HardwarePage's
//     onTabSettingChanged immediately after a read).
//
// hermes-filter-debug 2026-05-01 — JJ Boyd (KG4VCF), AI-assisted.
// 2026-12-22: Transverters (VHF0-VHF13): the preset sets no pin on their
// bands.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

#include <QtTest/QtTest>
#include <QApplication>
#include <QtTest/QSignalSpy>

#include "models/Band.h"
#include "core/AppSettings.h"
#include "core/HpsdrModel.h"
#include "core/RadioDiscovery.h"
#include "core/OcMatrix.h"
#include "core/accessories/N2adrPreset.h"
#include "gui/setup/HardwarePage.h"
#include "gui/setup/hardware/Hl2IoBoardTab.h"
#include "models/RadioModel.h"
#include "OperatorWording.h"

using namespace NereusSDR;

namespace {

// Returns true ⟺ at least one OC pin in the matrix is set across any band /
// any tx-or-rx column.  Proxy for "applyN2adrPreset actually ran" — the
// N2ADR preset writes 23 bits across 10 ham + 13 SWL bands.
bool ocMatrixHasAnyPinSet(const OcMatrix& oc)
{
    for (int b = 0; b < int(Band::Count); ++b) {
        const Band band = static_cast<Band>(b);
        // The N2ADR preset has no pins for a transverter's band.
        if (isTransverterBand(band)
            && (oc.maskFor(band, /*tx=*/false) != 0 || oc.maskFor(band, /*tx=*/true) != 0)) {
            QTest::qFail("a transverter band has an OC pin set", __FILE__, __LINE__);
        }
        if (oc.maskFor(band, /*tx=*/false) != 0 ||
            oc.maskFor(band, /*tx=*/true)  != 0) {
            return true;
        }
    }
    return false;
}

}  // namespace

class TstHl2IoBoardTabN2adr : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        if (!qApp) {
            static int argc = 0;
            new QApplication(argc, nullptr);
        }
    }

    // ─────────────────────────────────────────────────────────────────────
    // onN2adrToggled emits settingChanged so HardwarePage's wire() can
    // route to per-MAC AppSettings.  Verified by spying on the signal.
    // ─────────────────────────────────────────────────────────────────────
    void toggle_emits_settingChanged_for_per_mac_routing()
    {
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&model);

        QSignalSpy spy(&tab, &Hl2IoBoardTab::settingChanged);
        QVERIFY(spy.isValid());

        // Find the checkbox by object name and toggle programmatically.
        // (We don't expose m_n2adrFilter publicly; the slot is the public
        // surface.)
        tab.triggerN2adrToggleForTest(true);

        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("n2adrFilter"));
        QCOMPARE(spy.at(0).at(1).toString(), QStringLiteral("True"));
    }

    void toggle_off_emits_false()
    {
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&model);
        QSignalSpy spy(&tab, &Hl2IoBoardTab::settingChanged);

        tab.triggerN2adrToggleForTest(false);

        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(1).toString(), QStringLiteral("False"));
    }

    // ─────────────────────────────────────────────────────────────────────
    // onN2adrToggled(true) populates the matrix; (false) wipes it.
    // ─────────────────────────────────────────────────────────────────────
    void toggle_mutates_oc_matrix()
    {
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&model);

        // Before: matrix empty.
        QVERIFY(!ocMatrixHasAnyPinSet(model.ocMatrix()));

        tab.triggerN2adrToggleForTest(true);
        QVERIFY(ocMatrixHasAnyPinSet(model.ocMatrix()));

        tab.triggerN2adrToggleForTest(false);
        QVERIFY(!ocMatrixHasAnyPinSet(model.ocMatrix()));
    }

    // ─────────────────────────────────────────────────────────────────────
    // THE CORE BUG-2 REGRESSION GUARD
    //
    // Pre-fix behaviour: opening Setup → HL2 IO tab on a fresh launch
    // (with the legacy bug — global written, per-MAC absent at restore
    // time) called onN2adrToggled(false) and WIPED the OcMatrix that had
    // been correctly populated at connect by RadioModel::connectToRadio.
    //
    // Post-fix: a missing "n2adrFilter" key in the per-MAC settings dict
    // means "no explicit user intent stored for this radio yet" — leave
    // the matrix alone.
    // ─────────────────────────────────────────────────────────────────────
    void restoreSettings_with_missing_key_does_NOT_wipe_matrix()
    {
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&model);

        // Simulate the connect-time matrix load by populating directly.
        applyN2adrPreset(model.ocMatrixMutable(), /*enabled=*/true);
        QVERIFY(ocMatrixHasAnyPinSet(model.ocMatrix()));

        // Restore with no n2adrFilter key (per-MAC has nothing yet).
        QMap<QString, QVariant> emptySettings;
        tab.restoreSettings(emptySettings);

        // Matrix MUST still be populated.
        QVERIFY2(ocMatrixHasAnyPinSet(model.ocMatrix()),
                 "restoreSettings with missing n2adrFilter key wiped the OcMatrix "
                 "— this is the hermes-filter-debug Bug 2 regression");
    }

    // ─────────────────────────────────────────────────────────────────────
    // restoreSettings with explicit "True" applies the preset to the matrix.
    // (Idempotent if it was already populated; populates if it wasn't.)
    // ─────────────────────────────────────────────────────────────────────
    void restoreSettings_with_true_populates_matrix()
    {
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&model);

        QVERIFY(!ocMatrixHasAnyPinSet(model.ocMatrix()));

        QMap<QString, QVariant> settings;
        settings.insert(QStringLiteral("n2adrFilter"),
                        QVariant(QStringLiteral("True")));
        tab.restoreSettings(settings);

        QVERIFY(ocMatrixHasAnyPinSet(model.ocMatrix()));
    }

    // ─────────────────────────────────────────────────────────────────────
    // restoreSettings with explicit "False": the pins are the operator's
    // own, so opening Setup leaves them alone; turning the switch off still
    // clears them (toggle_mutates_oc_matrix).
    // ─────────────────────────────────────────────────────────────────────
    void restoreSettings_with_false_keeps_the_operators_pins()
    {
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&model);

        model.ocMatrixMutable().setPin(Band::Band20m, 4, /*tx=*/true, true);

        QMap<QString, QVariant> settings;
        settings.insert(QStringLiteral("n2adrFilter"),
                        QVariant(QStringLiteral("False")));
        tab.restoreSettings(settings);

        QVERIFY(!tab.n2adrCheckboxStateForTest());
        QCOMPARE(model.ocMatrix().maskFor(Band::Band20m, /*tx=*/true), quint8(0x10));
    }

    // An ANAN that has a saved N2ADR value (it was once stored as an HL2)
    // keeps its pins when Setup's Hardware Config opens, whatever the value.
    void anan_with_a_saved_n2adr_value_keeps_its_pins_when_setup_opens_data()
    {
        QTest::addColumn<QString>("saved");
        QTest::newRow("off") << QStringLiteral("False");
        QTest::newRow("on") << QStringLiteral("True");
    }
    void anan_with_a_saved_n2adr_value_keeps_its_pins_when_setup_opens()
    {
        QFETCH(QString, saved);
        AppSettings::instance().clear();
        const QString mac = QStringLiteral("aa:bb:cc:11:22:44");
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::Saturn);
#endif
        OcMatrix& oc = model.ocMatrixMutable();
        oc.setMacAddress(mac);
        oc.setPin(Band::Band20m, 4, /*tx=*/true, true);
        oc.setPin(Band::Band40m, 1, /*tx=*/false, true);
        oc.save();
        AppSettings::instance().setHardwareValue(
            mac, QStringLiteral("hl2IoBoard/n2adrFilter"), saved);

        HardwarePage page(&model);
        RadioInfo info;
        info.boardType = HPSDRHW::Saturn;
        info.protocol = ProtocolVersion::Protocol2;
        info.macAddress = mac;
        page.onCurrentRadioChanged(info);

        OcMatrix reloaded;
        reloaded.setMacAddress(mac);
        reloaded.load();
        for (const OcMatrix* m : {&model.ocMatrix(), static_cast<const OcMatrix*>(&reloaded)}) {
            QCOMPARE(m->maskFor(Band::Band20m, /*tx=*/true), quint8(0x10));
            QCOMPARE(m->maskFor(Band::Band40m, /*tx=*/false), quint8(0x02));
            QCOMPARE(m->maskFor(Band::Band40m, /*tx=*/true), quint8(0x00));
        }
        AppSettings::instance().clear();
    }

    // ─────────────────────────────────────────────────────────────────────
    // Codex P2 (PR #160 review) + Issue #174: when the key is absent, the
    // CHECKBOX must be reset to the default state.  The Hl2IoBoardTab
    // instance is reused across currentRadioChanged emissions; without
    // the reset, switching radios would show stale UI from the previously
    // selected radio, decoupled from the connect-time matrix state.
    //
    // Default flipped to TRUE in issue #174 — strict mi0bot port from
    // setup.designer.cs:17466-17467 [v2.10.3.13-beta2] chkHERCULES.Checked.
    // RadioModel::connectToRadio now reconciles the matrix to True on
    // absent key; the checkbox must match.
    // ─────────────────────────────────────────────────────────────────────
    void restoreSettings_with_missing_key_resets_checkbox_to_default_true()
    {
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&model);

        // Simulate a previously-selected HL2 having left the box unchecked.
        tab.setN2adrCheckboxStateForTest(false);
        QVERIFY(!tab.n2adrCheckboxStateForTest());

        // Switch to an HL2 with no persisted N2ADR key.
        QMap<QString, QVariant> emptySettings;
        tab.restoreSettings(emptySettings);

        QVERIFY2(tab.n2adrCheckboxStateForTest(),
                 "Issue #174: restoreSettings with missing key did not "
                 "reset the checkbox to mi0bot default True — checkbox "
                 "would be out of sync with the connect-time matrix");
    }

    // ─────────────────────────────────────────────────────────────────────
    // restoreSettings does NOT echo settingChanged back to HardwarePage —
    // that would create a redundant write through onTabSettingChanged
    // immediately after a read. The signal is for user-driven toggles
    // only; restore goes through applyN2adrMatrix directly.
    // ─────────────────────────────────────────────────────────────────────
    void restoreSettings_does_not_emit_settingChanged()
    {
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&model);
        QSignalSpy spy(&tab, &Hl2IoBoardTab::settingChanged);

        QMap<QString, QVariant> settings;
        settings.insert(QStringLiteral("n2adrFilter"),
                        QVariant(QStringLiteral("True")));
        tab.restoreSettings(settings);

        QCOMPARE(spy.count(), 0);
    }

    // R-R3-46: in a remote window the matrix is the Core's, which the Core
    // reconciled at its own connect; restoring the saved switch sets the
    // checkbox only and leaves the matrix (so nothing is written to the
    // Core just for opening Setup). A toggle still emits the switch for
    // HardwarePage to write through, and the Core applies the preset.
    void remote_restore_sets_the_switch_and_leaves_the_matrix()
    {
        RadioModel remote(RadioModel::Role::Remote);
#ifdef NEREUS_BUILD_TESTS
        remote.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&remote);
        QVERIFY(!ocMatrixHasAnyPinSet(remote.ocMatrix()));
        QSignalSpy spy(&tab, &Hl2IoBoardTab::settingChanged);
        QSignalSpy matrix(&remote.ocMatrixMutable(), &OcMatrix::changed);

        QMap<QString, QVariant> settings;
        settings.insert(QStringLiteral("n2adrFilter"), QVariant(QStringLiteral("True")));
        tab.restoreSettings(settings);
        QCOMPARE(spy.count(), 0);
        QCOMPARE(matrix.count(), 0);
        QVERIFY(!ocMatrixHasAnyPinSet(remote.ocMatrix()));

        // Local direct mode is unchanged: the restore reconciles.
        RadioModel local;
#ifdef NEREUS_BUILD_TESTS
        local.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab localTab(&local);
        localTab.restoreSettings(settings);
        QVERIFY(ocMatrixHasAnyPinSet(local.ocMatrix()));
    }

    // R-R3-46 follow-up item 1: in a remote window whose Core does not let
    // it transmit, the N2ADR switch applies only the preset's receive half,
    // so the window saves no transmit pin (the Core would refuse them) and
    // its transmit pins stay the Core's.
    void remoteWithoutTransmitAppliesOnlyTheReceiveHalf()
    {
        RadioModel model;
#ifdef NEREUS_BUILD_TESTS
        model.setBoardForTest(HPSDRHW::HermesLite);
#endif
        Hl2IoBoardTab tab(&model);
        OcMatrix& oc = model.ocMatrixMutable();
        oc.setPin(Band::Band20m, 0, /*tx=*/true, true);
        tab.setTransmitPermitted(false, QStringLiteral("Transmit is not available here."));
        // The switch says it moves the receive filters only.
        QVERIFY(tab.n2adrToolTipForTest().contains(Hl2IoBoardTab::receiveOnlyN2adrNote()));
        QVERIFY(OperatorWording::isPlain(Hl2IoBoardTab::receiveOnlyN2adrNote()));
        tab.triggerN2adrToggleForTest(true);
        QVERIFY(oc.pinEnabled(Band::Band40m, 2, /*tx=*/false));
        QVERIFY(oc.pinEnabled(Band::Band20m, 0, /*tx=*/true));
        QVERIFY(!oc.pinEnabled(Band::Band40m, 2, /*tx=*/true));

        // Permitted again: the whole preset, as locally.
        tab.setTransmitPermitted(true, {});
        QVERIFY(!tab.n2adrToolTipForTest().contains(Hl2IoBoardTab::receiveOnlyN2adrNote()));
        tab.triggerN2adrToggleForTest(true);
        QVERIFY(oc.pinEnabled(Band::Band40m, 2, /*tx=*/true));
        QVERIFY(!oc.pinEnabled(Band::Band20m, 0, /*tx=*/true));
    }
};

QTEST_APPLESS_MAIN(TstHl2IoBoardTabN2adr)
#include "tst_hl2_io_board_tab_n2adr.moc"
