// tests/tst_pa_gain_by_band_page_editor.cpp  (NereusSDR)
//
// Phase 6 of issue #167 PA-cal safety hotfix.
// no-port-check: test fixture — no Thetis attribution required.
//
// Verifies the live PaGainByBandPage editor (replaces the Phase 2 placeholder
// body in PaSetupPages.cpp:117-145).  The editor surface mirrors Thetis
// tpGainByBand (setup.designer.cs:47386-47525 [v2.10.3.13]) plus
// chkAutoPACalibrate (setup.designer.cs:49084 [v2.10.3.13]):
//
//   - profile combo (comboPAProfile)
//   - 4 lifecycle buttons (New / Copy / Delete / Reset Defaults)
//   - per-band gain spinbox grid (nud160M..nudVHF13)
//   - 14x9 drive-step adjust spinbox matrix (panelAdjustGain — NereusSDR
//     densification: Thetis ships only the row for the selected band)
//   - per-band max-power column (nudMaxPowerForBandPA + chkUsePowerOnDrvTunPA)
//   - warning icon + label (pbPAProfileWarning + lblPAProfileWarning)
//   - chkPANewCal "New Cal" mode toggle
//   - chkAutoPACalibrate auto-cal toggle (Phase 7 wires the sweep flow)
//
// Test seams (always-on, gated by NEREUS_BUILD_TESTS to keep the QObject
// surface identical between builds):
//   - profileComboForTest()       — return the QComboBox*
//   - gainSpinForTest(Band)       — return the per-band gain QDoubleSpinBox*
//   - adjustSpinForTest(Band,int) — return the [band, step] adjust spinbox
//   - maxPowerSpinForTest(Band)   — return the per-band max-power spinbox
//   - useMaxPowerCheckForTest(Band) — return the per-band use-max checkbox
//   - newCalCheckForTest()        — return chkPAValues "New Cal" checkbox
//   - newButtonForTest() / copyButtonForTest() / deleteButtonForTest()
//   - resetButtonForTest()
//   - warningIconForTest() / warningLabelForTest()
//   - setNextProfileNameForTest(QString) — bypass QInputDialog::getText
//   - setDeleteConfirmedForTest(bool)    — bypass QMessageBox confirm
//   - setResetConfirmedForTest(bool)     — bypass QMessageBox confirm
//
// 2026-12-22: Transverters (VHF0-VHF13): an edit in the Transverters tab shows.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Transverters (VHF0-VHF13): the rows follow the radio's table.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Transverters (VHF0-VHF13): a row for each one in use, and no
// XVTR row. J.J. Boyd (KG4VCF),
// AI-assisted via Claude Code.

#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalSpy>
#include <QTimer>

#include "core/AppSettings.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/UnbuiltFeatureList.h"
#include "gui/setup/PaSetupPages.h"
#include "models/Band.h"
#include "core/MoxController.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

inline QString testMac() { return QStringLiteral("AA:BB:CC:DD:EE:6A"); }

// Helper: prime a model + PaProfileManager so the page has live data to
// render on construction.
//
// RadioModel constructs a PaProfileManager in its ctor (Phase 4A wiring).
// Tests scope it directly via setMacAddress + load() since RadioModel itself
// is not yet a connect-driver in this fixture (no live UDP / discovery).
void primeModelWithProfiles(RadioModel& model)
{
    auto* mgr = model.paProfileManager();
    Q_ASSERT(mgr != nullptr);  // RadioModel must construct PaProfileManager
    mgr->setMacAddress(testMac());
    mgr->load(HPSDRModel::ANAN8000D);
    // #202 deep-fix: PaGainByBandPage's combo filter (userVisibleProfileNames)
    // reads RadioModel::hardwareProfile().model to decide which factory
    // default is visible.  Sync the test seam so the page sees ANAN8000D
    // as the connected model (matching PaProfileManager::load(ANAN8000D)
    // above).
    model.setHpsdrModelForTest(HPSDRModel::ANAN8000D);
}

}  // namespace

class TstPaGainByBandPageEditor : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        if (!qApp) {
            static int argc = 0;
            new QApplication(argc, nullptr);
        }
    }

    void init()
    {
        // Each test starts with a clean AppSettings so per-MAC state from the
        // previous test does not leak.
        AppSettings::instance().clear();
    }

    void cleanup()
    {
        AppSettings::instance().clear();
        UnbuiltFeatures::resetForTest();
    }

    void combo_populates_from_profile_manager();
    void selecting_profile_loads_gain_spinbox_values();
    void editing_gain_spinbox_saves_into_profile_manager();
    void a_profile_saved_elsewhere_shows_and_leaves_a_typed_number();
    void the_page_may_outlive_the_radio();
    void editing_adjust_spinbox_saves_into_profile_manager();
    void editing_max_power_spinbox_saves_into_profile_manager();
    void toggling_use_max_power_checkbox_saves_into_profile_manager();
    void new_button_creates_profile_and_sets_active();
    void copy_button_copies_active_profile_with_custom_values();
    void delete_button_refuses_last_remaining_profile();
    void delete_button_removes_other_profile();
    void reset_defaults_regenerates_canonical_values();
    void warning_label_visible_when_profile_diverges();
    void gain_spinbox_bounds_match_thetis_minimum_38_8();  // issue #199
    void on_air_locks_profiles_and_other_bands_like_thetis();
    void on_air_adjust_moves_the_drive_to_the_step_like_thetis();
    void on_air_locks_the_transmitting_band_while_another_device_holds();
    void on_air_follows_the_transmitting_band_through_a_band_change();
    void copy_bands_merges_two_calibration_profiles();
    void copy_bands_cancel_and_self_change_nothing();
    void copy_bands_copies_nothing_once_the_profile_changed();
    void transverters_have_rows_after_wwv_and_xvtr_has_none();
    void transverter_rows_follow_the_radios_table();
    void transverter_row_edits_its_own_band_and_keeps_xvtr();
    void on_air_opens_the_transmitting_transverters_row();
    void an_edit_from_the_transverters_tab_shows();
};

// ---------------------------------------------------------------------------
// 1. Combo populates from PaProfileManager filtered profile names.
//
//    Issue #202 deep-fix: combo is filtered via
//    PaProfileManager::userVisibleProfileNames so the user sees:
//      - exactly one factory-default entry: `Default - <connectedModel>`
//      - all user-customised (non-default) profiles
//    Other `Default - *` entries are hidden — mirrors Thetis's filter at
//    setup.cs:23341-23344 [v2.10.3.13].  PaProfileManager seeds 16 factory
//    rows + Bypass, but only 1 (`Default - ANAN8000D` for the test radio)
//    is visible to the user.  Bypass is also a factory-default and gets
//    hidden when the connected model isn't FIRST — matches Thetis where
//    Bypass appears only when explicitly selected (setup.cs:23335-23339).
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::combo_populates_from_profile_manager()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* combo = page.profileComboForTest();
    QVERIFY2(combo != nullptr, "PaGainByBandPage must own a QComboBox profile selector");

    // Only `Default - ANAN8000D` is visible (Bypass is HPSDRModel::FIRST,
    // not the connected model, so it's filtered out unless currently
    // selected per the Thetis-faithful Bypass-mode special case).
    QCOMPARE(combo->count(), 1);
    QVERIFY(combo->findText(QStringLiteral("Default - ANAN8000D")) >= 0);

    // Active profile (set by load(ANAN8000D)) must be the current selection.
    QCOMPARE(combo->currentText(), QStringLiteral("Default - ANAN8000D"));
}

// ---------------------------------------------------------------------------
// 2. Selecting Bypass via the combo loads the Hermes 41.x dB row.
//
//    Issue #202 deep-fix: Bypass profile no longer uses the all-100.0f
//    sentinel.  Per Thetis setup.cs:23314 [v2.10.3.13] Bypass is constructed
//    with HPSDRModel.FIRST, which falls through to the FIRST/HERMES/HPSDR/
//    ORIONMKII shared 41.x dB row at clsHardwareSpecific.cs:471-486
//    [v2.10.3.13].  Switching to Bypass must show those values on the
//    HF spinboxes.
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::selecting_profile_loads_gain_spinbox_values()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* combo = page.profileComboForTest();
    QVERIFY(combo != nullptr);

    // Selecting "Bypass" via setCurrentText only works when it's in the
    // combo's items.  Push it through the manager: setActiveProfile fires
    // activeProfileChanged which rebuilds the combo with the Bypass-mode
    // special case (only Bypass visible — Thetis setup.cs:23335-23339
    // [v2.10.3.13]).
    auto* mgr = model.paProfileManager();
    QVERIFY(mgr != nullptr);
    mgr->setActiveProfile(QStringLiteral("Bypass"));

    // Hermes 41.x dB row from clsHardwareSpecific.cs:475-485 [v2.10.3.13]:
    //   B160M=41.0, B80M=41.2, B60M=41.3, B40M=41.3, B30M=41.0,
    //   B20M=40.5,  B17M=39.9, B15M=38.8, B12M=38.8, B10M=38.8, B6M=38.8
    QCOMPARE(page.gainSpinForTest(Band::Band160m)->value(), 41.0);
    QCOMPARE(page.gainSpinForTest(Band::Band80m)->value(),  41.2);
    QCOMPARE(page.gainSpinForTest(Band::Band20m)->value(),  40.5);
    QCOMPARE(page.gainSpinForTest(Band::Band6m)->value(),   38.8);
    // GEN/WWV retain the kPaGainSentinel = 100.0f (no Thetis
    // equivalent in the gain table; lookupHfBand fall-through).
    QCOMPARE(page.gainSpinForTest(Band::GEN)->value(),  100.0);
    QCOMPARE(page.gainSpinForTest(Band::WWV)->value(),  100.0);
}

// ---------------------------------------------------------------------------
// 3. Editing a per-band gain spinbox saves into PaProfileManager. Verifies
//    the round-trip: spinbox edit -> active profile mutated -> profile
//    manager picks up the new value via profileByName().
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::editing_gain_spinbox_saves_into_profile_manager()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* spin = page.gainSpinForTest(Band::Band80m);
    QVERIFY(spin != nullptr);

    spin->setValue(49.0);

    auto* mgr = model.paProfileManager();
    QVERIFY(mgr != nullptr);

    const PaProfile* active = mgr->activeProfile();
    QVERIFY2(active != nullptr, "Active profile must be set after load()");
    QCOMPARE(active->getGainForBand(Band::Band80m, /*driveValue=*/-1),
             49.0f);
}

// A finished calibration saves the active profile without going through the
// page: the table shows what is in use. A number being typed stays until it
// is entered, and saves over nothing else.
void TstPaGainByBandPageEditor::a_profile_saved_elsewhere_shows_and_leaves_a_typed_number()
{
    RadioModel model;
    primeModelWithProfiles(model);
    PaGainByBandPage page(&model);
    PaProfileManager* const bank = model.paProfileManager();
    const QString name = bank->activeProfileName();
    QDoubleSpinBox* const gain80 = page.gainSpinForTest(Band::Band80m);
    QDoubleSpinBox* const gain20 = page.gainSpinForTest(Band::Band20m);
    QDoubleSpinBox* const adjust20 = page.adjustSpinForTest(Band::Band20m, 4);

    PaProfile calibrated = *bank->activeProfile();
    calibrated.setGainForBand(Band::Band20m, 47.3f);
    calibrated.setAdjust(Band::Band20m, 4, 1.2f);
    QSignalSpy saved(bank, &PaProfileManager::profileSaved);
    QVERIFY(bank->saveProfile(name, calibrated));
    QCOMPARE(gain20->value(), 47.3);
    QCOMPARE(adjust20->value(), 1.2);
    QCOMPARE(saved.size(), 1);   // showing it saves nothing

    page.show();
    page.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&page));
    gain80->setFocus();
    gain80->selectAll();
    QTest::keyClicks(gain80, QStringLiteral("45"));
    calibrated.setGainForBand(Band::Band80m, 46.6f);
    calibrated.setGainForBand(Band::Band20m, 48.4f);
    QVERIFY(bank->saveProfile(name, calibrated));
    QCOMPARE(gain20->value(), 48.4);
    QCOMPARE(gain80->text(), QStringLiteral("45"));

    QTest::keyClick(gain80, Qt::Key_Return);
    QCOMPARE(gain80->value(), 45.0);
    QCOMPARE(bank->activeProfile()->getGainForBand(Band::Band80m, -1), 45.0f);
    QCOMPARE(bank->activeProfile()->getGainForBand(Band::Band20m, -1), 48.4f);
    QCOMPARE(saved.size(), 3);

    // Entered, though the box still has the focus: it follows again.
    calibrated.setGainForBand(Band::Band80m, 46.6f);
    QVERIFY(bank->saveProfile(name, calibrated));
    QCOMPARE(gain80->value(), 46.6);
}

// Closing the program with this page open hides it after the radio is gone.
void TstPaGainByBandPageEditor::the_page_may_outlive_the_radio()
{
    auto model = std::make_unique<RadioModel>();
    primeModelWithProfiles(*model);
    PaGainByBandPage page(model.get());
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));
    model.reset();
    page.hide();
    QVERIFY(!page.isVisible());
}

// ---------------------------------------------------------------------------
// 4. Editing a drive-step adjust spinbox saves into PaProfileManager. Tests
//    the 14x9 grid surface: pick band 80m at step 5 (drive % 60), set 0.5,
//    verify the active profile reflects.
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::editing_adjust_spinbox_saves_into_profile_manager()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* spin = page.adjustSpinForTest(Band::Band80m, /*step=*/5);
    QVERIFY2(spin != nullptr, "Adjust spinbox at [80m, step 5] must exist");

    spin->setValue(0.5);

    auto* mgr = model.paProfileManager();
    QVERIFY(mgr != nullptr);

    const PaProfile* active = mgr->activeProfile();
    QVERIFY(active != nullptr);
    QCOMPARE(active->getAdjust(Band::Band80m, 5), 0.5f);
}

// ---------------------------------------------------------------------------
// 5. Editing per-band max-power spinbox saves into PaProfileManager.
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::editing_max_power_spinbox_saves_into_profile_manager()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* spin = page.maxPowerSpinForTest(Band::Band80m);
    QVERIFY(spin != nullptr);

    spin->setValue(150.0);

    auto* mgr = model.paProfileManager();
    QVERIFY(mgr != nullptr);

    const PaProfile* active = mgr->activeProfile();
    QVERIFY(active != nullptr);
    QCOMPARE(active->getMaxPower(Band::Band80m), 150.0f);
}

// ---------------------------------------------------------------------------
// 6. Toggling the per-band Use Max checkbox saves into PaProfileManager.
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::toggling_use_max_power_checkbox_saves_into_profile_manager()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* check = page.useMaxPowerCheckForTest(Band::Band80m);
    QVERIFY(check != nullptr);

    check->setChecked(true);

    auto* mgr = model.paProfileManager();
    QVERIFY(mgr != nullptr);

    const PaProfile* active = mgr->activeProfile();
    QVERIFY(active != nullptr);
    QVERIFY(active->getMaxPowerUse(Band::Band80m));
}

// ---------------------------------------------------------------------------
// 7. New button creates a profile via the test-seam-injected name. Combo
//    grows by one, the new profile becomes active.
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::new_button_creates_profile_and_sets_active()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* combo = page.profileComboForTest();
    auto* btnNew = page.newButtonForTest();
    QVERIFY(combo != nullptr);
    QVERIFY(btnNew != nullptr);

    const int initialCount = combo->count();

    page.setNextProfileNameForTest(QStringLiteral("TestProfile"));
    btnNew->click();

    QCOMPARE(combo->count(), initialCount + 1);
    QVERIFY(combo->findText(QStringLiteral("TestProfile")) >= 0);

    auto* mgr = model.paProfileManager();
    QCOMPARE(mgr->activeProfileName(), QStringLiteral("TestProfile"));
}

// ---------------------------------------------------------------------------
// 8. Copy button copies the active profile. Pre-edit the active profile to
//    a custom value, then copy via test-seam name "MyCopy"; the new profile
//    must contain the same custom value.
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::copy_button_copies_active_profile_with_custom_values()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    // Edit the gain spinbox on the currently-active profile.
    auto* spin = page.gainSpinForTest(Band::Band20m);
    QVERIFY(spin != nullptr);
    spin->setValue(42.5);

    auto* btnCopy = page.copyButtonForTest();
    QVERIFY(btnCopy != nullptr);

    page.setNextProfileNameForTest(QStringLiteral("MyCopy"));
    btnCopy->click();

    auto* mgr = model.paProfileManager();
    QVERIFY(mgr != nullptr);
    const PaProfile* copied = mgr->profileByName(QStringLiteral("MyCopy"));
    QVERIFY2(copied != nullptr, "Copy must create a new profile by name");
    QCOMPARE(copied->getGainForBand(Band::Band20m, /*driveValue=*/-1), 42.5f);

    // The copy becomes the active profile.
    QCOMPARE(mgr->activeProfileName(), QStringLiteral("MyCopy"));
}

// ---------------------------------------------------------------------------
// 9. Delete button refuses to delete the last remaining profile (Thetis
//    precedent / PaProfileManager last-profile guard).
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::delete_button_refuses_last_remaining_profile()
{
    // Build a fresh model whose PaProfileManager holds only one profile.
    // We bypass the standard 17-entry factory load() and instead hand-seed
    // a single profile, so the page sees exactly one entry on construction.
    AppSettings::instance().clear();

    RadioModel model;
    auto* mgr = model.paProfileManager();
    QVERIFY(mgr != nullptr);

    mgr->setMacAddress(testMac());
    PaProfile only(QStringLiteral("LastOne"), HPSDRModel::ANAN_G2,
                   /*isFactoryDefault=*/true);
    mgr->saveProfile(QStringLiteral("LastOne"), only);
    mgr->setActiveProfile(QStringLiteral("LastOne"));
    QCOMPARE(mgr->profileNames().size(), 1);

    PaGainByBandPage page(&model);

    auto* btnDelete = page.deleteButtonForTest();
    QVERIFY(btnDelete != nullptr);

    // Bypass QMessageBox::question — confirm the delete intent.
    page.setDeleteConfirmedForTest(true);
    // Suppress the "Cannot delete the last remaining PA profile"
    // QMessageBox::information modal so this headless test does not
    // block waiting for a user OK click.
    page.setSuppressLastProfileWarningForTest(true);
    btnDelete->click();

    // Manager refused; the lone profile remains.
    QCOMPARE(mgr->profileNames().size(), 1);
    QCOMPARE(mgr->activeProfileName(), QStringLiteral("LastOne"));
}

// ---------------------------------------------------------------------------
// 10. Delete button deletes a non-last profile.  Manager has 17 entries
//     after load(); deleting the active one drops us to 16, with a new
//     active set to the lexicographically-first remaining profile.
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::delete_button_removes_other_profile()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* combo = page.profileComboForTest();
    auto* btnDelete = page.deleteButtonForTest();
    QVERIFY(combo != nullptr);
    QVERIFY(btnDelete != nullptr);

    // Active profile is "Default - ANAN8000D" after load(ANAN8000D).
    QCOMPARE(combo->currentText(), QStringLiteral("Default - ANAN8000D"));

    page.setDeleteConfirmedForTest(true);
    btnDelete->click();

    auto* mgr = model.paProfileManager();
    QVERIFY(mgr != nullptr);

    // Manager-level manifest is unchanged-by-filter (profileNames returns
    // the full manifest; the page combo uses userVisibleProfileNames for
    // filtering — Issue #202 deep-fix).  Manifest dropped 18 -> 17 after
    // the delete (bumped from 17 -> 18 baseline when commit e82fa68e added
    // ANAN_G2E to factoryProfileNames; Bypass + 16 SKU factory defaults
    // = 17 pre-delete, 16 after Default-ANAN8000D is removed).
    //
    // 2026-05-23 bench tail: ANAN_G2E added a new factory profile, so
    // baseline grew by 1.  Test expectation updated to match.
    QCOMPARE(mgr->profileNames().size(), 17);
    QVERIFY(!mgr->profileNames().contains(QStringLiteral("Default - ANAN8000D")));
    QVERIFY(!mgr->activeProfileName().isEmpty());
    QVERIFY(mgr->activeProfileName() != QStringLiteral("Default - ANAN8000D"));
}

// ---------------------------------------------------------------------------
// 11. Reset Defaults regenerates canonical factory values. Modify the
//     active profile, click Reset Defaults with confirmation, verify the
//     gain values match defaultPaGainsForBand for the model.
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::reset_defaults_regenerates_canonical_values()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* spin = page.gainSpinForTest(Band::Band80m);
    QVERIFY(spin != nullptr);

    // Pre-edit to a non-canonical value.
    spin->setValue(10.0);

    auto* btnReset = page.resetButtonForTest();
    QVERIFY(btnReset != nullptr);

    page.setResetConfirmedForTest(true);
    btnReset->click();

    // After reset, the spinbox should reflect the canonical default for
    // ANAN8000D 80m (50.5 dB per Thetis clsHardwareSpecific.cs).
    QCOMPARE(spin->value(), 50.5);
}

// ---------------------------------------------------------------------------
// 13. Warning label appears when active profile diverges from canonical
//     factory values; hides when reset.
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::warning_label_visible_when_profile_diverges()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    auto* warningLabel = page.warningLabelForTest();
    QVERIFY(warningLabel != nullptr);

    // Default factory profile straight off load() — no divergence yet.
    QVERIFY2(!warningLabel->isVisible() || warningLabel->text().isEmpty()
                 || !warningLabel->isVisibleTo(&page),
             "Warning label should be hidden for canonical factory profile");

    // Mutate a gain value so the active profile no longer matches canonical
    // (ANAN8000D 80m default = 50.5; 45.0 is in-range per #199 spinbox
    // bounds [38.8, 100.0] and still divergent).
    auto* spin = page.gainSpinForTest(Band::Band80m);
    QVERIFY(spin != nullptr);
    spin->setValue(45.0);

    // The warning should now be visible (page recomputes on every spinbox edit).
    QVERIFY2(warningLabel->isVisibleTo(&page),
             "Warning label must be visible after gain divergence");

    // Reset Defaults via the button restores canonical -> warning hides.
    auto* btnReset = page.resetButtonForTest();
    QVERIFY(btnReset != nullptr);
    page.setResetConfirmedForTest(true);
    btnReset->click();

    QVERIFY2(!warningLabel->isVisibleTo(&page),
             "Warning label must be hidden after Reset Defaults");
}

// ---------------------------------------------------------------------------
// 14. Per-band gain spinbox bounds match Thetis (issue #199). Thetis
//     hard-clamps every nud<Band>M / nudVHF<n> spinbox at minimum 38.8 dB
//     and maximum 100.0 dB (setup.designer.cs:48537-48546 [v2.10.3.13] for
//     nudVHF1, with 24 sibling sites configured identically). The
//     pre-#199 NereusSDR port used minimum 0.0, which let users enter
//     values where computeAudioVolume saturates the drive byte at 1.0 with
//     no further effect on RF power output (funsutton field report:
//     ANAN-10E 80m, value 30.8 produced same RF as 38.8).
// ---------------------------------------------------------------------------
void TstPaGainByBandPageEditor::gain_spinbox_bounds_match_thetis_minimum_38_8()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);

    for (int n = 0; n < PaGainByBandPage::kPaBandCount; ++n) {
        const Band band = PaProfile::bandForRow(n);
        if (band == Band::XVTR || isTransverterBand(band)) {
            QVERIFY(page.gainSpinForTest(band) == nullptr);
            continue;
        }
        auto* spin = page.gainSpinForTest(band);
        QVERIFY2(spin != nullptr,
                 qPrintable(QStringLiteral("Missing gain spinbox for band %1")
                                .arg(bandLabel(band))));
        QCOMPARE(spin->minimum(), 38.8);
        QCOMPARE(spin->maximum(), 100.0);
    }
}

// R-R3-49: while the radio is on the air Thetis refuses a profile switch and
// every band's values but the transmitting band's (setup.cs:23826-23834
// [v2.10.3.15] OnMoxChangeHandler: PAProfileEnableControls(newMox) and
// enabledAllPAnuds(false), which leaves _adjustingBand, the TX band). A
// profile switch reaches the drive at its next recompute, so it could
// raise the output mid-transmission.
void TstPaGainByBandPageEditor::on_air_locks_profiles_and_other_bands_like_thetis()
{
    RadioModel model;
    primeModelWithProfiles(model);

    PaGainByBandPage page(&model);
    page.applyCapabilityVisibility(model.boardCapabilities());

    QList<QWidget*> profileControls{page.profileComboForTest(), page.newButtonForTest(),
                                    page.copyButtonForTest(), page.deleteButtonForTest(),
                                    page.resetButtonForTest(), page.copyBandsButtonForTest()};
    QHash<QWidget*, bool> before;
    for (QWidget* w : profileControls) {
        QVERIFY(w != nullptr);
        before.insert(w, w->isEnabled());
    }
    QVERIFY(page.profileComboForTest()->isEnabled());
    QVERIFY(page.gainSpinForTest(Band::Band40m)->isEnabled());
    const QString gainTip = page.gainSpinForTest(Band::Band40m)->toolTip();

    MoxController* mox = model.moxController();
    QVERIFY(mox != nullptr);
    mox->setMoxCheck({});
    mox->setMox(true);  // logical test state, no radio transport
    QTRY_VERIFY(model.isCoreOnAir());

    // No slice is bound, so the Core transmits on its last band.
    const Band txBand = model.lastBand();
    QCOMPARE(txBand, Band::Band20m);
    for (QWidget* w : profileControls) {
        QVERIFY2(!w->isEnabled(), qPrintable(w->metaObject()->className()));
        QCOMPARE(w->toolTip(), RadioModel::paOnAirLockedReason());
    }
    QCOMPARE(page.gainSpinForTest(Band::Band40m)->toolTip(), RadioModel::paOnAirLockedReason());
    for (int n = 0; n < PaGainByBandPage::kPaBandCount; ++n) {
        const Band band = PaProfile::bandForRow(n);
        if (band == Band::XVTR || isTransverterBand(band)) {
            continue;  // no row here
        }
        const bool open = (band == txBand);
        QCOMPARE(page.gainSpinForTest(band)->isEnabled(), open);
        QVERIFY(!page.maxPowerSpinForTest(band)->isEnabled());
        QVERIFY(!page.useMaxPowerCheckForTest(band)->isEnabled());
        for (int step = 0; step < PaGainByBandPage::kDriveSteps; ++step) {
            QCOMPARE(page.adjustSpinForTest(band, step)->isEnabled(), open);
        }
    }
    // Thetis leaves New Cal unlocked under MOX.
    QVERIFY(page.newCalCheckForTest()->isEnabled());

    // A capability pass while keyed keeps the lock.
    page.applyCapabilityVisibility(model.boardCapabilities());
    QVERIFY(!page.profileComboForTest()->isEnabled());
    QVERIFY(!page.gainSpinForTest(Band::Band40m)->isEnabled());
    QVERIFY(page.gainSpinForTest(txBand)->isEnabled());

    mox->setMox(false);
    QTRY_VERIFY(!model.isCoreOnAir());
    for (QWidget* w : profileControls) {
        QCOMPARE(w->isEnabled(), before.value(w));
    }
    QVERIFY(page.gainSpinForTest(Band::Band40m)->isEnabled());
    QCOMPARE(page.gainSpinForTest(Band::Band40m)->toolTip(), gainTip);
    QVERIFY(page.adjustSpinForTest(Band::Band40m, 4)->isEnabled());
}

// R-R3-49 / R-IOS-27: under MOX an adjust moves the drive to the step being
// adjusted (Thetis setup.cs:24210-24222 [v2.10.3.15]
// nudAdjustGain_ValueChanged: console.PWR = nNumber + 10).
void TstPaGainByBandPageEditor::on_air_adjust_moves_the_drive_to_the_step_like_thetis()
{
    RadioModel model;
    primeModelWithProfiles(model);
    PaGainByBandPage page(&model);
    page.applyCapabilityVisibility(model.boardCapabilities());
    model.transmitModel().setPower(100);

    // Off the air an adjust leaves the drive alone.
    page.adjustSpinForTest(Band::Band20m, 2)->setValue(-0.5);
    QCOMPARE(model.transmitModel().power(), 100);

    MoxController* mox = model.moxController();
    mox->setMoxCheck({});
    mox->setMox(true);  // logical test state, no radio transport
    QTRY_VERIFY(model.isCoreOnAir());
    page.adjustSpinForTest(Band::Band20m, 5)->setValue(-1.0);
    QCOMPARE(model.paProfileManager()->activeProfile()->getAdjust(Band::Band20m, 5), -1.0f);
    QCOMPARE(model.transmitModel().power(), 60);
    mox->setMox(false);
    QTRY_VERIFY(!model.isCoreOnAir());
}

// JJ's ruling (holder only, both ways): while another device holds
// transmit, this window's transmitting band is refused too, with the
// holder reason; profiles and other bands keep Thetis's lock.
void TstPaGainByBandPageEditor::on_air_locks_the_transmitting_band_while_another_device_holds()
{
    RadioModel model;
    primeModelWithProfiles(model);
    QString holder = QStringLiteral("Pocket has the transmitter.");
    model.setOtherDeviceHoldsRefusal([&holder]() { return holder; });
    PaGainByBandPage page(&model);
    page.applyCapabilityVisibility(model.boardCapabilities());

    MoxController* mox = model.moxController();
    mox->setMoxCheck({});
    mox->setMox(true);  // logical test state, no radio transport
    QTRY_VERIFY(model.isCoreOnAir());

    const Band txBand = model.lastBand();
    QVERIFY(!page.gainSpinForTest(txBand)->isEnabled());
    QCOMPARE(page.gainSpinForTest(txBand)->toolTip(), RadioModel::paHolderOnlyReason());
    QVERIFY(!page.adjustSpinForTest(txBand, 3)->isEnabled());
    QVERIFY(!page.maxPowerSpinForTest(txBand)->isEnabled());
    QVERIFY(!page.useMaxPowerCheckForTest(txBand)->isEnabled());
    QCOMPARE(page.profileComboForTest()->toolTip(), RadioModel::paOnAirLockedReason());
    QCOMPARE(page.gainSpinForTest(Band::Band40m)->toolTip(), RadioModel::paOnAirLockedReason());

    // The holder lets go: this window's transmitting band opens.
    holder.clear();
    model.reportTransmitHolderChanged();
    QVERIFY(page.gainSpinForTest(txBand)->isEnabled());
    QVERIFY(page.adjustSpinForTest(txBand, 3)->isEnabled());
    QVERIFY(!page.gainSpinForTest(Band::Band40m)->isEnabled());

    // And takes it again while keyed.
    holder = QStringLiteral("Pocket has the transmitter.");
    model.reportTransmitHolderChanged();
    QVERIFY(!page.gainSpinForTest(txBand)->isEnabled());

    mox->setMox(false);
    QTRY_VERIFY(!model.isCoreOnAir());
    QVERIFY(page.gainSpinForTest(txBand)->isEnabled());
    model.setOtherDeviceHoldsRefusal({});
}

// Job B item 2, corrected by the fix round: the page's open row is the band
// the Core transmits on, which holds while keyed. Setup's _adjustingBand
// moves only in OnTXBandChanged (setup.cs:23836-23840 [v2.10.3.15]), raised
// by the TXBand setter, and that setter returns while MOX
// (//[2.10.3.6]MW0LGE no band change on TX fix). So a retune while keyed
// leaves the keyed band's row open (it is the row driving the PA), and the
// row moves with the next band change after unkey.
void TstPaGainByBandPageEditor::on_air_follows_the_transmitting_band_through_a_band_change()
{
    RadioModel model;
    primeModelWithProfiles(model);
    model.addSlice(QStringLiteral("pan-0"));
    SliceModel* slice = model.txBoundSlice();
    QVERIFY(slice != nullptr);
    slice->setFrequency(14200000.0);
    PaGainByBandPage page(&model);
    page.applyCapabilityVisibility(model.boardCapabilities());
    model.transmitModel().setPower(100);

    MoxController* mox = model.moxController();
    mox->setMoxCheck({});
    mox->setMox(true);  // logical test state, no radio transport
    QTRY_VERIFY(model.isCoreOnAir());
    QVERIFY(page.gainSpinForTest(Band::Band20m)->isEnabled());
    QVERIFY(!page.gainSpinForTest(Band::Band17m)->isEnabled());

    slice->setFrequency(18100000.0);
    QCOMPARE(model.paOnAirBandIndex(), static_cast<int>(Band::Band20m));
    QVERIFY(page.gainSpinForTest(Band::Band20m)->isEnabled());
    QVERIFY(page.adjustSpinForTest(Band::Band20m, 2)->isEnabled());
    QVERIFY(!page.gainSpinForTest(Band::Band17m)->isEnabled());
    QCOMPARE(page.gainSpinForTest(Band::Band17m)->toolTip(), RadioModel::paOnAirLockedReason());

    // An edit to the retuned band (the spin box reached programmatically)
    // is saved against that band and leaves the drive alone.
    page.adjustSpinForTest(Band::Band17m, 5)->setValue(-1.0);
    QCOMPARE(model.paProfileManager()->activeProfile()->getAdjust(Band::Band17m, 5), -1.0f);
    QCOMPARE(model.transmitModel().power(), 100);

    // An edit to the band still transmitting moves the drive to its step.
    page.adjustSpinForTest(Band::Band20m, 2)->setValue(-0.5);
    QCOMPARE(model.paProfileManager()->activeProfile()->getAdjust(Band::Band20m, 2), -0.5f);
    QCOMPARE(model.transmitModel().power(), 30);

    mox->setMox(false);
    QTRY_VERIFY(!model.isCoreOnAir());
    QVERIFY(page.gainSpinForTest(Band::Band20m)->isEnabled());
    QVERIFY(page.gainSpinForTest(Band::Band17m)->isEnabled());

    // Off the air the next band change moves the transmit band; key again
    // and the 17 m row is the open one.
    slice->setFrequency(18110000.0);
    QCOMPARE(model.paOnAirBandIndex(), static_cast<int>(Band::Band17m));
    mox->setMox(true);
    QTRY_VERIFY(model.isCoreOnAir());
    QVERIFY(page.gainSpinForTest(Band::Band17m)->isEnabled());
    QVERIFY(!page.gainSpinForTest(Band::Band20m)->isEnabled());
    mox->setMox(false);
    QTRY_VERIFY(!model.isCoreOnAir());
}

// ---------------------------------------------------------------------------
// Copy Bands (NereusSDR-original): two calibration profiles, one with 17 m
// and one with 40 m, merge into the active profile. Only the ticked rows
// change; differingBands names the rows each one changed.
// ---------------------------------------------------------------------------
namespace {

// Saves a copy of the active profile under `name` with `band`'s row set to
// `gain` and step 0's adjust to `adjust0`; the active profile stays.
void saveCalibrationCopy(PaProfileManager* mgr, const QString& name, Band band,
                         float gain, float adjust0)
{
    PaProfile p(name, HPSDRModel::FIRST, /*isFactoryDefault=*/false);
    p.copySettings(*mgr->activeProfile());
    p.setGainForBand(band, gain);
    p.setAdjust(band, 0, adjust0);
    p.setMaxPower(band, 95.0f);
    QVERIFY(mgr->saveProfile(name, p));
}

void makeBaseActive(PaProfileManager* mgr)
{
    PaProfile base(QStringLiteral("Base"), HPSDRModel::FIRST, /*isFactoryDefault=*/false);
    base.copySettings(*mgr->activeProfile());
    QVERIFY(mgr->saveProfile(QStringLiteral("Base"), base));
    QVERIFY(mgr->setActiveProfile(QStringLiteral("Base")));
}

}  // namespace

void TstPaGainByBandPageEditor::copy_bands_merges_two_calibration_profiles()
{
    RadioModel model;
    primeModelWithProfiles(model);
    PaProfileManager* mgr = model.paProfileManager();
    makeBaseActive(mgr);
    saveCalibrationCopy(mgr, QStringLiteral("Cal17"), Band::Band17m, 47.1f, -0.4f);
    saveCalibrationCopy(mgr, QStringLiteral("Cal40"), Band::Band40m, 46.2f, 0.6f);

    PaGainByBandPage page(&model);
    QVERIFY(page.copyBandsButtonForTest() != nullptr);
    const PaProfile before = *mgr->activeProfile();

    const QList<Band> diff17 = PaGainByBandPage::differingBands(
        *mgr->profileByName(QStringLiteral("Cal17")), before);
    QCOMPARE(diff17, QList<Band>{Band::Band17m});

    page.setCopyBandsAnswerForTest(QStringLiteral("Cal17"), diff17);
    page.copyBandsButtonForTest()->click();
    page.setCopyBandsAnswerForTest(QStringLiteral("Cal40"), {Band::Band40m});
    page.copyBandsButtonForTest()->click();

    QCOMPARE(mgr->activeProfileName(), QStringLiteral("Base"));
    const PaProfile* merged = mgr->activeProfile();
    QCOMPARE(merged->getGainForBand(Band::Band17m), 47.1f);
    QCOMPARE(merged->getAdjust(Band::Band17m, 0), -0.4f);
    QCOMPARE(merged->getMaxPower(Band::Band17m), 95.0f);
    QCOMPARE(merged->getGainForBand(Band::Band40m), 46.2f);
    QCOMPARE(merged->getAdjust(Band::Band40m, 0), 0.6f);
    for (int n = 0; n < PaGainByBandPage::kPaBandCount; ++n) {
        const Band b = static_cast<Band>(n);
        if (b != Band::Band17m && b != Band::Band40m) {
            QVERIFY(merged->bandRowEquals(before, b));
        }
    }
    // The page shows the merged rows.
    QCOMPARE(page.gainSpinForTest(Band::Band17m)->value(), 47.1);
    QCOMPARE(page.adjustSpinForTest(Band::Band40m, 0)->value(), 0.6);
    // The sources are unchanged.
    QCOMPARE(mgr->profileByName(QStringLiteral("Cal17"))->getGainForBand(Band::Band40m),
             before.getGainForBand(Band::Band40m));
}

void TstPaGainByBandPageEditor::copy_bands_cancel_and_self_change_nothing()
{
    RadioModel model;
    primeModelWithProfiles(model);
    PaProfileManager* mgr = model.paProfileManager();
    makeBaseActive(mgr);
    saveCalibrationCopy(mgr, QStringLiteral("Cal17"), Band::Band17m, 47.1f, -0.4f);

    PaGainByBandPage page(&model);
    const PaProfile before = *mgr->activeProfile();

    page.setCopyBandsAnswerForTest(QString(), {Band::Band17m});  // Cancel
    page.copyBandsButtonForTest()->click();
    page.setCopyBandsAnswerForTest(QStringLiteral("Base"), {Band::Band17m});
    page.copyBandsButtonForTest()->click();
    page.setCopyBandsAnswerForTest(QStringLiteral("Cal17"), {});
    page.copyBandsButtonForTest()->click();

    QVERIFY(PaGainByBandPage::differingBands(*mgr->activeProfile(), before).isEmpty());
}

// The manager loads its whole table again while the dialog is open (a
// connect does), and another profile becomes active. The dialog still works,
// and its Copy changes nothing and says why.
void TstPaGainByBandPageEditor::copy_bands_copies_nothing_once_the_profile_changed()
{
    RadioModel model;
    primeModelWithProfiles(model);
    PaProfileManager* mgr = model.paProfileManager();
    makeBaseActive(mgr);
    saveCalibrationCopy(mgr, QStringLiteral("Cal17"), Band::Band17m, 47.1f, -0.4f);
    saveCalibrationCopy(mgr, QStringLiteral("Cal40"), Band::Band40m, 46.2f, 0.6f);
    PaGainByBandPage page(&model);
    const PaProfile base = *mgr->profileByName(QStringLiteral("Base"));
    const PaProfile cal40 = *mgr->profileByName(QStringLiteral("Cal40"));

    bool copied = false;
    QTimer::singleShot(0, &page, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        mgr->load(HPSDRModel::ANAN8000D);
        QVERIFY(mgr->setActiveProfile(QStringLiteral("Cal40")));
        auto* source = dialog->findChild<QComboBox*>();
        QVERIFY(source);
        source->setCurrentText(QStringLiteral("Cal40"));
        source->setCurrentText(QStringLiteral("Cal17"));
        copied = true;
        dialog->accept();
    });
    QString told;
    QTimer answer;
    connect(&answer, &QTimer::timeout, &page, [&] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            told = box->text();
            box->accept();
        }
    });
    answer.start(5);
    page.copyBandsButtonForTest()->click();
    QVERIFY(copied);
    QCOMPARE(told, QStringLiteral("The active profile changed while Copy Bands was open. "
                                  "Nothing was copied."));
    QVERIFY(PaGainByBandPage::differingBands(*mgr->profileByName(QStringLiteral("Base")), base)
                .isEmpty());
    QVERIFY(PaGainByBandPage::differingBands(*mgr->profileByName(QStringLiteral("Cal40")), cal40)
                .isEmpty());
}

// The transverters in use follow WWV in slot order, by the operator's names;
// one that only receives says so in place of its values.
void TstPaGainByBandPageEditor::transverters_have_rows_after_wwv_and_xvtr_has_none()
{
    using Row = PaGainByBandPage::TransverterRow;
    RadioModel model;
    primeModelWithProfiles(model);
    PaGainByBandPage page(&model);
    page.applyCapabilityVisibility(model.boardCapabilities());
    QVERIFY(page.bandLabelForTest(Band::WWV) != nullptr);
    QVERIFY(page.bandLabelForTest(Band::XVTR) == nullptr);
    QVERIFY(page.bandLabelForTest(Band::VHF0) == nullptr);

    // Not built yet: told of transverters, the page shows none.
    const QList<Row> rows{{2, QStringLiteral("1296"), false},
                          {0, QStringLiteral("144H"), false},
                          {1, QStringLiteral("144V"), true}};
    page.setTransverterRows(rows);
    QVERIFY(page.bandLabelForTest(Band::VHF0) == nullptr);

    UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    // 1296 alone first, so the rows are not built in slot order.
    page.setTransverterRows({rows.first()});
    page.setTransverterRows(rows);
    page.resize(1100, 1400);
    page.show();
    QVERIFY(QTest::qWaitForWindowExposed(&page));

    QCOMPARE(page.bandLabelForTest(Band::VHF0)->text(), QStringLiteral("144H"));
    QCOMPARE(page.bandLabelForTest(Band::VHF1)->text(), QStringLiteral("144V"));
    QCOMPARE(page.bandLabelForTest(Band::VHF2)->text(), QStringLiteral("1296"));
    QVERIFY(page.bandLabelForTest(Band::VHF3) == nullptr);
    int above = page.bandLabelForTest(Band::WWV)->y();
    for (Band band : {Band::VHF0, Band::VHF1, Band::VHF2}) {
        const int y = page.bandLabelForTest(band)->y();
        QVERIFY(y > above);
        above = y;
    }
    // Every row the same height apart, the receive-only one included.
    const int pitch = page.bandLabelForTest(Band::WWV)->y() - page.bandLabelForTest(Band::GEN)->y();
    QCOMPARE(page.bandLabelForTest(Band::VHF2)->y() - page.bandLabelForTest(Band::WWV)->y(), 3 * pitch);

    // This radio's transverter gain (ANAN-8000D).
    QCOMPARE(page.gainSpinForTest(Band::VHF0)->value(), 56.2);
    QVERIFY(page.gainSpinForTest(Band::VHF0)->isVisible());
    QVERIFY(page.gainSpinForTest(Band::VHF0)->toolTip().contains(QStringLiteral("144H")));
    QVERIFY(!page.receiveOnlyLabelForTest(Band::VHF0)->isVisible());
    QCOMPARE(page.receiveOnlyLabelForTest(Band::VHF1)->text(), QStringLiteral("receive only"));
    QVERIFY(page.receiveOnlyLabelForTest(Band::VHF1)->isVisible());
    QVERIFY(!page.gainSpinForTest(Band::VHF1)->isVisible());
    QVERIFY(!page.adjustSpinForTest(Band::VHF1, 0)->isVisible());
    QVERIFY(!page.maxPowerSpinForTest(Band::VHF1)->isVisible());
    QVERIFY(!page.useMaxPowerCheckForTest(Band::VHF1)->isVisible());

    // Tab goes from WWV down the rows that take values.
    QCOMPARE(page.useMaxPowerCheckForTest(Band::WWV)->nextInFocusChain(),
             page.gainSpinForTest(Band::VHF0));

    // Renamed, now transmitting, and one removed.
    page.setTransverterRows({{1, QStringLiteral("2MV"), false}, {2, QString(), false}});
    QVERIFY(!page.bandLabelForTest(Band::VHF0)->isVisible());
    QVERIFY(!page.gainSpinForTest(Band::VHF0)->isVisible());
    QCOMPARE(page.bandLabelForTest(Band::VHF1)->text(), QStringLiteral("2MV"));
    QVERIFY(page.gainSpinForTest(Band::VHF1)->isVisible());
    QVERIFY(page.gainSpinForTest(Band::VHF1)->toolTip().contains(QStringLiteral("2MV")));
    QVERIFY(!page.receiveOnlyLabelForTest(Band::VHF1)->isVisible());
    QCOMPARE(page.bandLabelForTest(Band::VHF2)->text(), QStringLiteral("VHF2"));
}

// Without anyone telling the page: what is in the radio's table shows, when
// the page opens and after each edit.
void TstPaGainByBandPageEditor::transverter_rows_follow_the_radios_table()
{
    UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    RadioModel model;
    primeModelWithProfiles(model);
    TransverterTable& table = model.transverterTable();
    Transverter one;
    one.used = true;
    one.name = QStringLiteral("144H");
    one.beginMhz = 144.0;
    one.endMhz = 146.0;
    one.loMhz = 116.0;
    QVERIFY(table.setSlot(0, one));

    PaGainByBandPage page(&model);
    QVERIFY(page.bandLabelForTest(Band::VHF0) != nullptr);
    QCOMPARE(page.bandLabelForTest(Band::VHF0)->text(), QStringLiteral("144H"));
    QVERIFY(page.gainSpinForTest(Band::VHF0)->isVisibleTo(&page));
    QVERIFY(page.bandLabelForTest(Band::VHF1) == nullptr);

    one.name = QStringLiteral("144V");
    one.txThrough = TransmitThrough::ReceiveOnly;
    QVERIFY(table.setSlot(1, one));
    QCOMPARE(page.bandLabelForTest(Band::VHF1)->text(), QStringLiteral("144V"));
    QVERIFY(page.receiveOnlyLabelForTest(Band::VHF1)->isVisibleTo(&page));
    QVERIFY(!page.gainSpinForTest(Band::VHF1)->isVisibleTo(&page));

    table.removeSlot(0);
    QVERIFY(!page.bandLabelForTest(Band::VHF0)->isVisibleTo(&page));
    QVERIFY(page.bandLabelForTest(Band::VHF1)->isVisibleTo(&page));
}

void TstPaGainByBandPageEditor::transverter_row_edits_its_own_band_and_keeps_xvtr()
{
    RadioModel model;
    primeModelWithProfiles(model);
    auto* mgr = model.paProfileManager();
    PaProfile stored = *mgr->activeProfile();
    stored.setGainForBand(Band::XVTR, 45.5f);
    mgr->saveProfile(mgr->activeProfileName(), stored);

    UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    PaGainByBandPage page(&model);
    page.setTransverterRows({{0, QStringLiteral("144H"), false}});
    QCOMPARE(page.gainSpinForTest(Band::VHF0)->value(), 56.2);
    // XVTR's old value is not on the page, so it is no reason to warn.
    QVERIFY(!page.warningLabelForTest()->isVisibleTo(&page));

    page.gainSpinForTest(Band::VHF0)->setValue(59.0);
    page.adjustSpinForTest(Band::VHF0, 3)->setValue(0.4);
    page.maxPowerSpinForTest(Band::VHF0)->setValue(25.0);
    page.useMaxPowerCheckForTest(Band::VHF0)->setChecked(true);
    QVERIFY(page.warningLabelForTest()->isVisibleTo(&page));

    PaProfileManager reread;
    reread.setMacAddress(testMac());
    reread.load(HPSDRModel::ANAN8000D);
    const PaProfile* saved = reread.activeProfile();
    QVERIFY(saved != nullptr);
    QCOMPARE(saved->getGainForBand(Band::VHF0), 59.0f);
    QCOMPARE(saved->getAdjust(Band::VHF0, 3), 0.4f);
    QCOMPARE(saved->getMaxPower(Band::VHF0), 25.0f);
    QCOMPARE(saved->getMaxPowerUse(Band::VHF0), true);
    QCOMPARE(saved->getGainForBand(Band::VHF1), 56.2f);
    QCOMPARE(saved->getGainForBand(Band::XVTR), 45.5f);
}

void TstPaGainByBandPageEditor::on_air_opens_the_transmitting_transverters_row()
{
    RadioModel model;
    primeModelWithProfiles(model);
    UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    PaGainByBandPage page(&model);
    page.applyCapabilityVisibility(model.boardCapabilities());
    page.setTransverterRows({{0, QStringLiteral("144H"), false}});
    model.setLastBandForTest(Band::VHF0);
    QCOMPARE(model.paOnAirBandIndex(), PaProfile::rowForBand(Band::VHF0));

    MoxController* mox = model.moxController();
    mox->setMoxCheck({});
    mox->setMox(true);  // logical test state, no radio transport
    QTRY_VERIFY(model.isCoreOnAir());
    QVERIFY(page.gainSpinForTest(Band::VHF0)->isEnabled());
    QVERIFY(!page.gainSpinForTest(Band::Band10m)->isEnabled());

    // A transverter first shown while keyed is locked like the rest.
    page.setTransverterRows({{0, QStringLiteral("144H"), false},
                             {2, QStringLiteral("1296"), false}});
    QVERIFY(!page.gainSpinForTest(Band::VHF2)->isEnabled());
    QCOMPARE(page.gainSpinForTest(Band::VHF2)->toolTip(), RadioModel::paOnAirLockedReason());

    mox->setMox(false);
    QTRY_VERIFY(!model.isCoreOnAir());
    QVERIFY(page.gainSpinForTest(Band::VHF2)->isEnabled());
    QVERIFY(page.gainSpinForTest(Band::VHF2)->toolTip().contains(QStringLiteral("1296")));
}

// The Transverters tab edits the same profile and saves it itself.
void TstPaGainByBandPageEditor::an_edit_from_the_transverters_tab_shows()
{
    UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    RadioModel model;
    primeModelWithProfiles(model);
    PaGainByBandPage page(&model);
    page.setTransverterRows({{0, QStringLiteral("144H"), false}});
    PaProfileManager* const profiles = model.paProfileManager();
    PaProfile edited = *profiles->activeProfile();
    edited.setGainForBand(Band::VHF0, 51.7f);
    profiles->saveProfile(edited.name(), edited);
    QCOMPARE(page.gainSpinForTest(Band::VHF0)->value(), 51.7);
}

QTEST_MAIN(TstPaGainByBandPageEditor)
#include "tst_pa_gain_by_band_page_editor.moc"
