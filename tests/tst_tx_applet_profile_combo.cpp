// tests/tst_tx_applet_profile_combo.cpp  (NereusSDR)
//
// Phase 3M-1c chunk J (J.1 + J.2) — TxApplet TX-Profile combo + 2-TONE button.
//
// no-port-check: NereusSDR-original test file.  Inline Thetis cites for the
// behaviours we mirror live in TxApplet.cpp / TxApplet.h.
//
// J.1 — TxApplet TX-Profile combo coverage:
//   - Combo populated from MicProfileManager::profileNames() on injection.
//   - User-driven combo change calls MicProfileManager::setActiveProfile.
//   - profileListChanged() refreshes combo entries.
//   - activeProfileChanged() updates combo selection (programmatic; no echo).
//   - Right-click on combo emits TxApplet::txProfileMenuRequested signal
//     (mirrors Thetis comboTXProfile_MouseDown — console.cs:44519-44522
//     [v2.10.3.13]).
//
// J.2 — TxApplet 2-TONE button coverage:
//   - Button is present, checkable, and visible.
//   - Tooltip is set to the documented "Continuous or pulsed two-tone IMD test
//     (configure in Settings > Test > Two-Tone IMD)" string, naming the
//     page as the Settings tree shows it.
//   - Clicking with controller injected calls TwoToneController::setActive.
//   - twoToneActiveChanged(false) signal un-checks the button (covers the
//     BandPlanGuard rejection from Phase I.5 + the dependency-missing path).
//   - Visual state mirrors controller-state via signal.
//
// Tests use QApplication so widget construction works.  TxApplet itself is
// fully exercised; we inject TwoToneController + MicProfileManager via the
// new public setters that Phase L's MainWindow wiring will populate.

#include <QtTest/QtTest>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QPushButton>
#include <QMap>
#include <QMetaProperty>
#include <QSignalSpy>

#include "core/AppSettings.h"
#include "core/MicProfileManager.h"
#include "core/MoxController.h"
#include "core/TwoToneController.h"
#include "core/TxChannel.h"
#include "core/WdspTypes.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/PhoneCwApplet.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

using namespace NereusSDR;

namespace {
const QString kMacA = QStringLiteral("aa:bb:cc:11:22:33");

// Build a TwoToneController with all four dependencies injected so setActive
// can complete without warning out at the dep-check.  Uses zero settle delays
// for synchronous test-equivalent behaviour.
//
// Returned pointers are owned by the test fixture (caller must keep them
// alive for the duration of the test).
struct TwoToneTestRig {
    TransmitModel  tx;
    TxChannel      tc{1};
    MoxController  mox;
    SliceModel     slice;
    TwoToneController ctrl;

    TwoToneTestRig()
    {
        mox.setTimerIntervals(0, 0, 0, 0, 0, 0);
        ctrl.setTransmitModel(&tx);
        ctrl.setTxChannel(&tc);
        ctrl.setMoxController(&mox);
        ctrl.setSliceModel(&slice);
        ctrl.setSettleDelaysMs(0, 0);
        ctrl.setPowerOn(true);
    }
};
} // namespace

class TestTxAppletProfileCombo : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        if (!qApp) {
            static int argc = 0;
            new QApplication(argc, nullptr);
        }
        AppSettings::instance().clear();
    }

    void cleanup()
    {
        AppSettings::instance().clear();
    }

    // ── J.1.1 ─ Combo accessor present after construction ────────────────────
    void txApplet_profileComboExists()
    {
        RadioModel rm;
        TxApplet applet(&rm);
        QVERIFY(applet.profileCombo() != nullptr);
    }

    // ── J.1.2 ─ Combo populated from MicProfileManager on injection ──────────
    void setMicProfileManager_populatesCombo()
    {
        TransmitModel tx;
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();                        // seeds "Default"
        mgr.saveProfile("Custom1", &tx);   // 2 profiles total

        RadioModel rm;
        TxApplet applet(&rm);
        applet.setMicProfileManager(&mgr);
        QApplication::processEvents();

        QComboBox* combo = applet.profileCombo();
        QVERIFY(combo->count() >= 2);
        bool sawDefault = false, sawCustom = false;
        for (int i = 0; i < combo->count(); ++i) {
            if (combo->itemText(i) == "Default") sawDefault = true;
            if (combo->itemText(i) == "Custom1") sawCustom = true;
        }
        QVERIFY(sawDefault);
        QVERIFY(sawCustom);
    }

    void existingBankLoadedAfterAppletInjection_restoresBothCombos()
    {
        // Startup builds the applets before connect assigns a radio's MAC.
        // An existing bank must refresh them without applying its snapshot.
        const QString activeName = QStringLiteral("Saved Custom");
        TransmitModel savedTx;
        savedTx.setTxEqEnabled(true);
        savedTx.setTxEqPreamp(9);
        savedTx.setTxEqBand(0, 7);
        savedTx.setCfcEnabled(true);
        savedTx.setCfcCompression(0, 11);
        MicProfileManager seed;
        seed.setMacAddress(kMacA);
        seed.load();
        QVERIFY(seed.saveProfile(activeName, &savedTx));
        QVERIFY(seed.setActiveProfile(activeName, &savedTx));
        const QStringList expectedNames = seed.profileNames();
        const QString secondMac = QStringLiteral("aa:bb:cc:44:55:66");
        const QString secondActiveName = QStringLiteral("Other Radio Custom");
        MicProfileManager secondSeed;
        secondSeed.setMacAddress(secondMac);
        secondSeed.load();
        QVERIFY(secondSeed.saveProfile(secondActiveName, &savedTx));
        QVERIFY(secondSeed.setActiveProfile(secondActiveName, &savedTx));
        const QStringList secondExpectedNames = secondSeed.profileNames();

        RadioModel radio;
        TxApplet txApplet(&radio);
        txApplet.setMicProfileManager(radio.micProfileManager());
        PhoneCwApplet phoneApplet(&radio);
        QComboBox* phoneCombo = nullptr;
        for (QComboBox* combo : phoneApplet.findChildren<QComboBox*>()) {
            if (combo->accessibleName() == QStringLiteral("Microphone profile")) {
                phoneCombo = combo;
                break;
            }
        }
        QVERIFY(phoneCombo != nullptr);
        QCOMPARE(txApplet.profileCombo()->count(), 0);
        QCOMPARE(phoneCombo->count(), 0);

        // The production sequence restores live fields before scoping the bank.
        TransmitModel& liveTx = radio.transmitModel();
        liveTx.loadFromSettings(kMacA);
        liveTx.setTxEqEnabled(false);
        liveTx.setTxEqPreamp(2);
        liveTx.setTxEqBand(0, -4);
        liveTx.setCfcEnabled(false);
        liveTx.setCfcCompression(0, 3);
        const auto snapshotLive = [&liveTx] {
            QMap<QString, QVariant> values;
            const QMetaObject* meta = liveTx.metaObject();
            for (int index = 0; index < meta->propertyCount(); ++index) {
                const QMetaProperty property = meta->property(index);
                const QString name = QString::fromLatin1(property.name());
                // Publishing the bank legitimately updates only its metadata.
                if (name == QStringLiteral("activeTxProfile")
                    || name == QStringLiteral("txProfilesJson")) { continue; }
                values.insert(name, property.read(&liveTx));
            }
            return values;
        };
        const auto snapshotSettings = [] {
            QMap<QString, QVariant> values;
            AppSettings& settings = AppSettings::instance();
            for (const QString& key : settings.allKeys()) {
                values.insert(key, settings.value(key));
            }
            return values;
        };
        const QMap<QString, QVariant> liveBefore = snapshotLive();
        const QMap<QString, QVariant> settingsBefore = snapshotSettings();
        MicProfileManager* manager = radio.micProfileManager();
        QSignalSpy activeSpy(manager, &MicProfileManager::activeProfileChanged);
        QSignalSpy listSpy(manager, &MicProfileManager::profileListChanged);

        // Switching MACs must replace stale names and selection; a repeated
        // load keeps the same scope without another list notification or echo.
        QString previousMac;
        for (const QString& mac : {kMacA, secondMac, secondMac}) {
            listSpy.clear();
            radio.scopeTxProfiles(mac);

            QCOMPARE(activeSpy.count(), 0);
            QCOMPARE(snapshotLive(), liveBefore);
            QCOMPARE(snapshotSettings(), settingsBefore);
            const QStringList wantedNames = mac == kMacA ? expectedNames : secondExpectedNames;
            const QString wantedActive = mac == kMacA ? activeName : secondActiveName;
            for (QComboBox* combo : {txApplet.profileCombo(), phoneCombo}) {
                QStringList shownNames;
                for (int index = 0; index < combo->count(); ++index) {
                    shownNames.append(combo->itemText(index));
                }
                QCOMPARE(shownNames, wantedNames);
                QCOMPARE(combo->currentText(), wantedActive);
            }
            QCOMPARE(listSpy.count(), mac == previousMac ? 0 : 1);
            previousMac = mac;
        }
    }

    // ── J.1.3 ─ User-driven combo change calls setActiveProfile ──────────────
    void userComboChange_callsSetActiveProfile()
    {
        TransmitModel tx;
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();
        mgr.saveProfile("Custom1", &tx);

        RadioModel rm;
        TxApplet applet(&rm);
        applet.setMicProfileManager(&mgr);
        QApplication::processEvents();

        QSignalSpy activeSpy(&mgr, &MicProfileManager::activeProfileChanged);

        // Simulate a user-driven combo change (currentTextChanged).
        QComboBox* combo = applet.profileCombo();
        combo->setCurrentText("Custom1");
        QApplication::processEvents();

        QCOMPARE(mgr.activeProfileName(), QStringLiteral("Custom1"));
        QVERIFY(activeSpy.count() >= 1);
    }

    // ── J.1.4 ─ profileListChanged refreshes combo entries ───────────────────
    void profileListChanged_refreshesCombo()
    {
        TransmitModel tx;
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();

        RadioModel rm;
        TxApplet applet(&rm);
        applet.setMicProfileManager(&mgr);
        QApplication::processEvents();

        // After 3M-3a-i Batch 4 (A.2): first launch seeds Default + 20
        // factory profiles. Phase 3R K1 added the "RADE" NereusSDR-native
        // preset = 22 combo entries.
        const int initialCount = applet.profileCombo()->count();
        QCOMPARE(initialCount, 22);

        // Add a profile externally.
        mgr.saveProfile("Brand New", &tx);
        QApplication::processEvents();

        // Combo should now have one more entry than before.
        QCOMPARE(applet.profileCombo()->count(), initialCount + 1);
        bool sawNew = false;
        for (int i = 0; i < applet.profileCombo()->count(); ++i) {
            if (applet.profileCombo()->itemText(i) == "Brand New") { sawNew = true; }
        }
        QVERIFY(sawNew);
    }

    // ── J.1.5 ─ activeProfileChanged updates combo selection (no echo) ──────
    void activeProfileChanged_updatesComboNoEcho()
    {
        TransmitModel tx;
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();
        mgr.saveProfile("Other", &tx);

        RadioModel rm;
        TxApplet applet(&rm);
        applet.setMicProfileManager(&mgr);
        QApplication::processEvents();

        // Programmatic change — should NOT trigger another setActiveProfile call.
        // Using a spy on activeProfileChanged we can detect duplicate emissions
        // (which would suggest a feedback loop).
        QSignalSpy activeSpy(&mgr, &MicProfileManager::activeProfileChanged);
        mgr.setActiveProfile("Other", &tx);
        QApplication::processEvents();

        // Exactly one emission, not two (no feedback).
        QCOMPARE(activeSpy.count(), 1);
        QCOMPARE(applet.profileCombo()->currentText(), QStringLiteral("Other"));
    }

    // ── J.1.6 ─ Right-click on combo emits txProfileMenuRequested ───────────
    // Mirrors Thetis comboTXProfile_MouseDown (console.cs:44519-44522
    // [v2.10.3.13]) — right-click opens Setup → TX Profile.
    void rightClick_emitsTxProfileMenuRequested()
    {
        TransmitModel tx;
        MicProfileManager mgr;
        mgr.setMacAddress(kMacA);
        mgr.load();

        RadioModel rm;
        TxApplet applet(&rm);
        applet.setMicProfileManager(&mgr);

        QSignalSpy menuSpy(&applet, &TxApplet::txProfileMenuRequested);

        // Send a context-menu event to the combo (Qt::CustomContextMenu is the
        // policy we install in TxApplet wiring).
        QContextMenuEvent ev(QContextMenuEvent::Mouse,
                             QPoint(10, 10),
                             applet.profileCombo()->mapToGlobal(QPoint(10, 10)));
        QCoreApplication::sendEvent(applet.profileCombo(), &ev);
        QApplication::processEvents();

        QCOMPARE(menuSpy.count(), 1);
    }

    // =========================================================================
    // J.2 — 2-TONE button coverage
    // =========================================================================

    // ── J.2.1 ─ Button accessor present + checkable + visible ────────────────
    void twoToneButton_present()
    {
        RadioModel rm;
        TxApplet applet(&rm);
        QPushButton* btn = applet.twoToneButton();
        QVERIFY(btn != nullptr);
        QVERIFY(btn->isCheckable());
        // Visibility: J.2 makes 2-Tone visible (was previously hidden behind
        // a TODO [3M-3] gate).  Verify the button is visible after J.2 wires.
        QVERIFY(btn->isVisibleTo(&applet));
    }

    // ── J.2.2 ─ Tooltip is the documented string ─────────────────────────────
    void twoToneButton_tooltipText()
    {
        RadioModel rm;
        TxApplet applet(&rm);
        const QString tip = applet.twoToneButton()->toolTip();
        // Mention "two-tone" and the page's real path in the Settings tree
        // (SetupDialog registers "Two-Tone IMD" under "Test") so we know the
        // button explains what it does and where to configure it.
        QVERIFY2(tip.contains("two-tone", Qt::CaseInsensitive),
                 qPrintable("tooltip was: " + tip));
        QVERIFY2(tip.contains(QStringLiteral("Settings > Test > Two-Tone IMD")),
                 qPrintable("tooltip was: " + tip));
    }

    // ── J.2.3 ─ Clicking with controller injected calls setActive(true) ─────
    void clickOn_callsControllerSetActiveTrue()
    {
        TwoToneTestRig rig;
        // Set the slice's mode to USB so BandPlanGuard allows MOX.
        rig.slice.setDspMode(DSPMode::USB);

        RadioModel rm;
        TxApplet applet(&rm);
        applet.setTwoToneController(&rig.ctrl);

        QSignalSpy activeSpy(&rig.ctrl, &TwoToneController::twoToneActiveChanged);

        // Simulate a click — the button is checkable so click() toggles it
        // checked=true, which in turn calls setActive(true).
        applet.twoToneButton()->click();
        QCoreApplication::processEvents();

        // Controller should have transitioned to active=true (synchronous with
        // zero-delay timers).  Either it transitioned cleanly OR it was rejected
        // (BandPlanGuard MoxCheckFn defaults to "allow" when not installed,
        // but that's fine here).
        QVERIFY(rig.ctrl.isActive() || activeSpy.count() >= 1);
    }

    // ── J.2.4 ─ Clicking off calls setActive(false) ──────────────────────────
    void clickOff_callsControllerSetActiveFalse()
    {
        TwoToneTestRig rig;
        rig.slice.setDspMode(DSPMode::USB);

        RadioModel rm;
        TxApplet applet(&rm);
        applet.setTwoToneController(&rig.ctrl);

        // Toggle on first.
        applet.twoToneButton()->click();
        QCoreApplication::processEvents();

        // Now toggle off.
        applet.twoToneButton()->click();
        QCoreApplication::processEvents();

        QVERIFY(!rig.ctrl.isActive());
    }

    // A start that is refused without a word leaves no lit button.
    void twoToneRefusedSilentlyLeavesTheButtonOff()
    {
        TwoToneTestRig rig;
        rig.ctrl.setPowerOn(false);
        RadioModel rm;
        TxApplet applet(&rm);
        applet.twoToneButton()->toggle();
        QVERIFY(!applet.twoToneButton()->isChecked());
        applet.setTwoToneController(&rig.ctrl);
        applet.twoToneButton()->toggle();
        QCoreApplication::processEvents();
        QVERIFY(!rig.ctrl.isActive());
        QVERIFY(!applet.twoToneButton()->isChecked());
    }

    // ── J.2.5 ─ twoToneActiveChanged(false) un-checks the button ─────────────
    // Mirrors the BandPlanGuard rejection clean-up path from Phase I.5.
    void controllerEmitsFalse_unchecksButton()
    {
        TwoToneTestRig rig;

        RadioModel rm;
        TxApplet applet(&rm);
        applet.setTwoToneController(&rig.ctrl);

        // Force-check the button without going through the toggled-handler.
        // (We simulate "optimistic UI" — controller will revert it via the
        // rejection signal.)
        applet.twoToneButton()->setChecked(true);
        QCoreApplication::processEvents();

        // Manually emit the rejection signal.  Tests on the controller path
        // already cover the BandPlanGuard rejection emit; here we verify the
        // applet reacts.
        emit rig.ctrl.twoToneActiveChanged(false);
        QCoreApplication::processEvents();

        QCOMPARE(applet.twoToneButton()->isChecked(), false);
    }

    // ── J.2.6 ─ twoToneActiveChanged(true) checks the button ─────────────────
    void controllerEmitsTrue_checksButton()
    {
        TwoToneTestRig rig;

        RadioModel rm;
        TxApplet applet(&rm);
        applet.setTwoToneController(&rig.ctrl);

        applet.twoToneButton()->setChecked(false);
        QCoreApplication::processEvents();

        emit rig.ctrl.twoToneActiveChanged(true);
        QCoreApplication::processEvents();

        QCOMPARE(applet.twoToneButton()->isChecked(), true);
    }

    // ── J.2.7 ─ Setting controller doesn't crash without injection ──────────
    void setTwoToneController_nullDoesNotCrash()
    {
        RadioModel rm;
        TxApplet applet(&rm);
        applet.setTwoToneController(nullptr);
        // Click should be a no-op (no controller to dispatch to).
        applet.twoToneButton()->click();
        QApplication::processEvents();
        QVERIFY(true); // didn't crash
    }
};

QTEST_MAIN(TestTxAppletProfileCombo)
#include "tst_tx_applet_profile_combo.moc"
