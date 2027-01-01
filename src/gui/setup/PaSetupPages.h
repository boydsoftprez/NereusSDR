#pragma once

// =================================================================
// src/gui/setup/PaSetupPages.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/setup.cs, original licence from Thetis source is included below
//
// Setup IA reshape Phase 2 — top-level "PA" category placeholder pages.
// Mirrors Thetis tpPowerAmplifier (setup.designer.cs:47366-47371
// [v2.10.3.13]) which hosts a tab control with two sub-tabs:
//   - tpGainByBand → PaGainByBandPage (placeholder for Phase 3M-3)
//   - tpWattMeter  → PaWattMeterPage  (placeholder for Phase 3)
// NereusSDR adds a third NereusSDR-spin page (PaValuesPage) for a richer
// always-visible diagnostic readout — Thetis ships its panelPAValues block
// (setup.designer.cs:51155-51177 [v2.10.3.13]) inside the Watt Meter tab.
//
// Phase 2 ships these as placeholders only.  Phase 3+ migrates the live
// PaCalibrationGroup + Show PA Values panel into PaWattMeterPage; Phase
// 3M-3 wires the per-band gain table + auto-cal sweep into PaGainByBandPage;
// Phase 4 binds PaValuesPage to RadioStatus signals.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-05-02 — Original implementation.  PA top-level category for
//                 Setup IA reshape Phase 2.  AI-assisted transformation
//                 via Anthropic Claude Code.
//   2026-05-02 — Phase 4: PaValuesPage gains MetricLabel members + test
//                 accessors guarded by NEREUS_BUILD_TESTS.  AI-assisted
//                 transformation via Anthropic Claude Code.
//   2026-05-03 — Phase 5 Agent 5A of #167: PaWattMeterPage gains the
//                 missing Thetis controls — chkPAValues "Show PA Values
//                 page" checkbox (persists "display/showPaValuesPage"
//                 visibility hint to AppSettings) + btnResetPAValues
//                 "Reset PA Values" button (emits resetPaValuesRequested
//                 for PaValuesPage / Phase 5B peak-min reset).
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-05-03 — Phase 5 Agent 5B of issue #167 PA calibration safety
//                 hotfix.  PaValuesPage closes the panelPAValues 4-label
//                 gap (Raw FWD power, Drive, FWD voltage, REV voltage)
//                 via PaTelemetryScaling (Phase 1B), adds running
//                 peak/min tracking on six telemetry values (FWD
//                 calibrated / REV / SWR / PA current / PA temperature /
//                 supply volts), exposes a Reset button, and a public
//                 resetPaValues() slot intended to be cross-page-wired
//                 to PaWattMeterPage::resetPaValuesRequested (Phase 5A).
//   2026-05-03 — Phase 6 of issue #167 PA-cal hotfix: PaGainByBandPage
//                 gains the full live editor (replaces the Phase 2
//                 placeholder body).  Surface mirrors Thetis tpGainByBand
//                 (setup.designer.cs:47386-47525 [v2.10.3.13]) plus
//                 chkAutoPACalibrate (setup.designer.cs:49084
//                 [v2.10.3.13]): profile combo, 4 lifecycle buttons
//                 (New / Copy / Delete / Reset Defaults), 14-band gain
//                 spinbox grid (nud160M..nudVHF13), 14x9 drive-step
//                 adjust matrix (NereusSDR-spin densification — Thetis
//                 ships only the row for the selected band), per-band
//                 max-power column (nudMaxPowerForBandPA +
//                 chkUsePowerOnDrvTunPA), warning icon + label
//                 (pbPAProfileWarning + lblPAProfileWarning), chkPANewCal
//                 "New Cal" toggle, and the chkAutoPACalibrate checkbox
//                 placeholder for Phase 7's sweep state machine.
//                 Authored by J.J. Boyd (KG4VCF) with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-05-03 — Phase 7 of issue #167 PA-cal hotfix: PaGainByBandPage
//                 gains the auto-cal sweep state machine wired to the
//                 chkAutoPACalibrate checkbox.  Sub-panel (status label,
//                 progress bar, cancel button, target watts spinbox)
//                 expands when the checkbox is ticked.  Sweep iterates
//                 HF bands x drive steps (10/20/.../90), engages TUNE,
//                 reads calibrated FWD power via PaCalProfile::interpolate,
//                 computes diff_dBm = WattsTodBm(observed) -
//                 WattsTodBm(target), and writes the delta into the
//                 active PaProfile via setAdjust(band, step, dB).
//                 Mirrors Thetis CalibratePAGain at console.cs:10228-
//                 10387 [v2.10.3.13] (HF-only band loop) and
//                 chkAutoPACalibrate_CheckedChanged at setup.cs:15683-
//                 15698 [v2.10.3.13] (panel toggle).  Halts on user
//                 cancel (chkAutoPACalibrate unchecked) or safety abort
//                 (observed > band_max * 1.1).  Authored by J.J. Boyd
//                 (KG4VCF) with AI-assisted implementation via Anthropic
//                 Claude Code.
//   2026-05-03 — Phase 8 of issue #167 PA-cal hotfix: per-SKU visibility
//                 wiring.  Adds applyCapabilityVisibility(BoardCapabilities)
//                 to all three PA pages so SetupDialog can drive
//                 visibility from RadioModel::currentRadioChanged.
//                 PaGainByBandPage gains four informational warning
//                 labels: m_noPaSupportBanner (shown when !hasPaProfile),
//                 m_ganymedeWarning (shown when canDriveGanymede),
//                 m_psWarning (shown when hasPureSignal), and
//                 m_attOnTxWarning (shown when hasStepAttenuatorCal).
//                 When !hasPaProfile, the live editor controls (profile
//                 combo, lifecycle buttons, gain spinbox grid, drive-step
//                 adjust matrix, max-power column, autoCal checkbox) are
//                 all disabled — Phase 8 targets the live editor controls
//                 (Phase 6+7), not a stale m_placeholderLabel.  Visibility
//                 logic mirrors Thetis comboRadioModel_SelectedIndexChanged
//                 (setup.cs:19812-20310 [v2.10.3.13]).  Authored by
//                 J.J. Boyd (KG4VCF) with AI-assisted implementation via
//                 Anthropic Claude Code.
//   2026-05-03 — v0.3.2 pre-tag cleanup (issue #167): drop
//                 m_attOnTxWarning (ATT-on-TX UI lands with PureSignal in
//                 Phase 3M-4) + E1-E10 source-first remediations from
//                 parity audit. Authored by J.J. Boyd (KG4VCF) with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-05-03 — Phase 8.5 of #167 styling alignment pass: applies
//                 Style::applyDarkPageStyle on all three pages + named
//                 StyleConstants in place of inline color literals + grid
//                 column-width polish. Per STYLEGUIDE.md. Pure visual,
//                 behaviour unchanged. AI-assisted via Anthropic Claude
//                 Code.
//   2026-09-25 - R-R3-46 / R-R3-49 / R-R3-32 (remote-window parity
//                 Task 6): PA Gain's editor and the Watt Meter's PA table
//                 follow transmitSettingsVersion 6 in a remote window (the
//                 auto-calibrate sweep keeps the transmit permission); PA
//                 Values' PA current, temperature and supply volts come from
//                 RadioModel::paReadings() (the Core's in a remote window),
//                 unavailable when absent. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-09-28 - R-R3-49 / R-IOS-18: PA Values' temperature, ADC overload
//                 and Reset Peak/Min, and the Watt Meter's Show PA Values
//                 page and Reset PA Values carry their Setup description
//                 ids; Show PA Values page now shows or hides the PA Values
//                 page, as Thetis's chkPAValues does (found bug: nothing read
//                 it). J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
//   2026-09-29 - R-R3-49 / R-IOS-18: PA Gain's profiles for a remote client
//                 (paProfileActionForStation; the page's ids, plain tooltips,
//                 the adjust tooltip's stray %, and the Default profile found
//                 by its real name after a delete). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-08 - PA gain calibration: the passive Auto-Calibrate sweep
//                 (AutoCalState, its settle timer, target watts and test
//                 seams) is replaced by a panel that drives the Core's
//                 PaGainCalibrationService: band ticks, Start, Go / Skip /
//                 Stop, progress, keep or revert, and per-band results. The
//                 panel is hidden in a remote window and on the HL2; the
//                 drive-step count is kDriveSteps. Simo (IU3QEZ), AI-assisted
//                 via Anthropic Claude Code.
//   2026-12-09 - Copy Bands (NereusSDR-original): onCopyBands,
//                 differingBands, m_btnCopyBands and its test seams. Simo
//                 (IU3QEZ), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - PA gain calibration from a remote window: the panel is
//                always shown and says why it cannot run, the question
//                before a run names the antenna port, and the PureSignal
//                line under the table is gone. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25 - PA Gain: Auto-Calibrate is disabled and its sweep removed.
//                 It took any forward power reading as the next table cell's,
//                 with the sign reversed, and saved it. Max W and Use Max are
//                 disabled (nothing reads them for power), and the trim cells
//                 say which drive and band they trim. The calibration fault was
//                 found by Joe Torrey (WD5Y). J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): PA Gain's transverter rows
//                 follow the radio's table (showTransvertersInUse). J.J.
//                 Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): PA Gain has a row for each
//                 transverter in use (setTransverterRows) and no XVTR row.
//                 J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

//=================================================================
// setup.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to:
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Continual modifications Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
//=================================================================
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

#include "gui/SetupPage.h"

#include "core/HpsdrModel.h"
#include "core/PaBandCorrection.h"
#include "core/PaProfile.h"
#include "models/Band.h"
#include "gui/NereusGuiExport.h"

#include <QPointer>
#include <QList>
#include <QString>
#include <QVector>
#include <array>
#include <functional>
#include <limits>
#include <optional>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGridLayout;
class QGroupBox;
class QHideEvent;
class QLabel;
class QPushButton;
class QTableWidget;

namespace NereusSDR {

class PaCalibrationGroup;
class PaProfileManager;
class MetricLabel;
class TransverterTable;
struct BoardCapabilities;

// ---------------------------------------------------------------------------
// PA > PA Gain
// Mirrors Thetis tpGainByBand (setup.designer.cs:47386-47525 [v2.10.3.13])
// plus chkAutoPACalibrate (setup.designer.cs:49084 [v2.10.3.13]).
//
// Phase 6 of issue #167 promotes this from the Phase 2 placeholder to the
// full live editor backed by PaProfileManager (Phase 2B).  Layout mirrors
// the Thetis tpGainByBand surface 1:1 control-for-control:
//
//   Top row:    [combo: profile name v]  [New] [Copy] [Delete] [Reset]
//               [warning icon] PA Profile has been modified.
//               [chkPANewCal] "New Cal" mode
//
//   Main grid:  Gain By Band (dB)
//               Band   Gain   10%   20%   ...  90%   MaxW   Use Max
//               160m  [50.5] [0.0] [0.0]  ...  [0.0] [200]  [ ]
//               80m   [50.5] [0.0]        ...
//               ... (13 rows: 160m to 6m + GEN + WWV, then one per
//                    transverter in use)
//
//   Bottom:     PA Gain Calibration panel: band ticks, Start, Go / Skip /
//                 Stop, progress, keep or revert, per-band results.
//
// All editor flows route through PaProfileManager.  Editing a spinbox
// mutates the active profile via PaProfileManager::saveProfile so changes
// land in AppSettings immediately (no separate Save button — matches the
// existing TX-EQ / CFC dialogs which auto-persist on every spinbox edit).
//
// Test seams (always-on, gated by NEREUS_BUILD_TESTS):
//   profileComboForTest()     / gainSpinForTest(Band)
//   adjustSpinForTest(Band,n) / maxPowerSpinForTest(Band)
//   useMaxPowerCheckForTest(Band) / calibrationPanelForTest()
//   newCalCheckForTest()      / warningIconForTest() / warningLabelForTest()
//   newButtonForTest()        / copyButtonForTest()
//   deleteButtonForTest()     / resetButtonForTest()
//   setNextProfileNameForTest(QString) — bypass QInputDialog::getText
//   setDeleteConfirmedForTest(bool)    — bypass delete QMessageBox
//   setResetConfirmedForTest(bool)     — bypass reset QMessageBox
// ---------------------------------------------------------------------------
class PaGainByBandPage : public SetupPage {
    Q_OBJECT
public:
    /// Number of PA profile rows (PaProfile::rowForBand). The XVTR row has
    /// no controls here, and a transverter's row has them once it is shown.
    static constexpr int kPaBandCount = PaProfile::kBandCount;

    /// One transverter in use: its slot (0..13, band VHF0 + slot), the name
    /// the operator gave it, and whether it only receives.
    struct TransverterRow {
        int     slot{-1};
        QString name;               ///< empty shows "VHF<slot>"
        bool    receiveOnly{false};
    };

    /// The PA-editable bands whose row in `source` differs from `target`
    /// (PaProfile::bandRowEquals), in band order. Copy Bands ticks these.
    static QList<Band> differingBands(const PaProfile& source,
                                      const PaProfile& target);

    /// Drive-step trim cells per band (10/20/.../90 percent).
    /// Matches PaProfile::kDriveSteps (Thetis _gainAdjust dimension).
    static constexpr int kDriveSteps = 9;

    /// Bands the PA gain calibration offers (160 m to 6 m).
    static constexpr int kCalBandCount = 11;

    explicit PaGainByBandPage(RadioModel* model, QWidget* parent = nullptr);

    /// Shows one row per entry after WWV, in slot order, and hides every
    /// other transverter row. A receive-only one says so in place of its
    /// values. The page starts with none. Nothing shows while transverters
    /// are still on the unbuilt list.
    void setTransverterRows(const QList<TransverterRow>& rows);

    // Phase 8 (#167) per-SKU visibility wiring. Called by SetupDialog on
    // construct + on RadioModel::currentRadioChanged.
    //   caps.hasPaProfile        = false → live editor disabled + banner shown
    //   caps.canDriveGanymede    = true  → Ganymede 500W follow-up warning
    //   caps.hasPureSignal       = true  → PA/TX-Profile recovery warning
    //   caps.hasStepAttenuatorCal= true  → ATT-on-TX informational row
    // When hasPaProfile is false, Phase 8 disables the live editor surface
    // (profile combo + 4 lifecycle buttons + 14 gain spinboxes + 14×9 adjust
    // matrix). The live editor is the disable target, NOT a stale Phase 2
    // placeholder label.
    // From Thetis comboRadioModel_SelectedIndexChanged setup.cs:19812-20310
    // [v2.10.3.13].
    void applyCapabilityVisibility(const BoardCapabilities& caps);

    // R-R3-46 / R-R3-49 (remote-window parity Task 6): in a remote window
    // the profiles, per-band gains, adjust matrix and the PA bypass follow
    // transmitSettingsVersion 6 (taken by the Core while its radio is off
    // the air).
    void setTransmitSettingsPermittedAt(int version, bool permitted,
                                        const QString& reason) override;

    // The calibration keys the radio, so a remote window needs the transmit
    // permission for it.
    void setTransmitPermitted(bool permitted, const QString& reason) override;

#ifdef NEREUS_BUILD_TESTS
    QComboBox*       profileComboForTest()       const { return m_profileCombo; }
    QDoubleSpinBox*  gainSpinForTest(Band b)     const;
    QDoubleSpinBox*  adjustSpinForTest(Band b, int step) const;
    QDoubleSpinBox*  maxPowerSpinForTest(Band b) const;
    QCheckBox*       useMaxPowerCheckForTest(Band b) const;
    // PA gain calibration panel.
    QGroupBox*       calibrationPanelForTest()        const { return m_calPanel; }
    QCheckBox*       calibrationBandCheckForTest(Band b) const;
    /// The question asked before a run over `bands`.
    QString          calibrationLoadQuestionForTest(const QVector<Band>& bands)
        { return calibrationLoadQuestion(bands); }
    QPushButton*     calStartButtonForTest()          const { return m_calStartButton; }
    QPushButton*     calGoButtonForTest()             const { return m_calGoButton; }
    QPushButton*     calSkipButtonForTest()           const { return m_calSkipButton; }
    QPushButton*     calStopButtonForTest()           const { return m_calStopButton; }
    QPushButton*     calKeepButtonForTest()           const { return m_calKeepButton; }
    QPushButton*     calRevertButtonForTest()         const { return m_calRevertButton; }
    QLabel*          calPromptLabelForTest()          const { return m_calPromptLabel; }
    QLabel*          calProgressLabelForTest()        const { return m_calProgressLabel; }
    QTableWidget*    calResultTableForTest()          const { return m_calResultTable; }
    /// Inject the answer to the next dummy-load confirmation instead of
    /// opening the QMessageBox.
    void setLoadConfirmedForTest(bool confirmed) { m_loadConfirmForTest = confirmed; }
    QLabel*          bandLabelForTest(Band b) const;
    QLabel*          receiveOnlyLabelForTest(Band b) const;
    QCheckBox*       bypassPaSettingsCheckForTest()   const { return m_bypassPaSettingsCheck; }
    QCheckBox*       newCalCheckForTest()             const { return m_newCalCheck; }
    QLabel*          warningIconForTest()        const { return m_warningIcon; }
    QLabel*          warningLabelForTest()       const { return m_warningLabel; }
    QPushButton*     newButtonForTest()          const { return m_btnNew; }
    QPushButton*     copyButtonForTest()         const { return m_btnCopy; }
    QPushButton*     deleteButtonForTest()       const { return m_btnDelete; }
    QPushButton*     resetButtonForTest()        const { return m_btnReset; }
    QPushButton*     copyBandsButtonForTest()    const { return m_btnCopyBands; }

    // Phase 8 (#167) per-SKU visibility test seams.
    bool isPaEditorEnabledForTest()           const;
    bool isNoPaSupportBannerVisibleForTest()  const;
    bool isGanymedeWarningVisibleForTest()    const;

    /// Inject a name string consumed by the next New / Copy click instead of
    /// opening QInputDialog::getText. Cleared after consumption.
    void setNextProfileNameForTest(const QString& name)
        { m_pendingProfileNameForTest = name; m_hasPendingProfileNameForTest = true; }

    /// Inject a confirm answer consumed by the next Delete click instead of
    /// opening QMessageBox::question.
    void setDeleteConfirmedForTest(bool confirmed)
        { m_deleteConfirmForTest = confirmed; m_hasDeleteConfirmForTest = true; }

    /// Inject a confirm answer consumed by the next Reset Defaults click.
    void setResetConfirmedForTest(bool confirmed)
        { m_resetConfirmForTest = confirmed; m_hasResetConfirmForTest = true; }

    /// Inject the answer to the next Copy Bands dialog: the source profile
    /// and the ticked bands. An empty source is Cancel.
    void setCopyBandsAnswerForTest(const QString& source, const QList<Band>& bands)
    {
        m_copyBandsSourceForTest = source;
        m_copyBandsForTest = bands;
        m_hasCopyBandsAnswerForTest = true;
    }

    /// Suppress the "Cannot delete the last remaining PA profile"
    /// QMessageBox::information modal so headless test runs do not
    /// block on a dialog that requires a user click.
    void setSuppressLastProfileWarningForTest(bool suppress)
        { m_suppressLastProfileWarningForTest = suppress; }
#endif

private slots:
    /// User picked a different profile in the combo.  Loads that profile's
    /// values into all spinboxes and (re-)evaluates the warning visibility.
    /// Mirrors Thetis comboPAProfile_SelectedIndexChanged
    /// (setup.cs:22907-22932 [v2.10.3.13]).
    void onProfileSelected(const QString& name);

    /// "New" button — prompt for a name, build a fresh PaProfile seeded from
    /// the connected HPSDRModel's factory row, save it, set active.
    /// Mirrors Thetis btnNewPAProfile_Click (setup.cs:22984-22996 [v2.10.3.13]).
    void onNewProfile();

    /// "Copy" button — prompt for a new name, deep-copy the current active
    /// profile into the new one, save it, set active.
    /// Mirrors Thetis btnCopyPAProfile_Click (setup.cs:22967-22983 [v2.10.3.13]).
    void onCopyProfile();

    /// "Delete" button — confirm, then remove the active profile.
    /// PaProfileManager refuses to delete the last remaining profile.
    /// Mirrors Thetis btnDeletePAProfile_Click (setup.cs:22998-23025 [v2.10.3.13]).
    void onDeleteProfile();

    /// "Reset Defaults" button — confirm, then re-seed the active profile
    /// from defaultPaGainsForBand for its model.
    /// Mirrors Thetis btnResetPAProfile_Click (setup.cs:23161+ [v2.10.3.13]).
    void onResetDefaults();

    /// "Copy Bands" button (NereusSDR-original; Thetis has only the
    /// whole-profile CopySettings, setup.cs:24110 [v2.10.3.15]): choose
    /// another profile and bands, and each ticked band's row is copied into
    /// the active profile (PaProfile::copyBandFrom). Bands whose row
    /// differs start ticked, so calibration profiles merge in one step.
    void onCopyBands();

    /// Per-band gain spinbox edited → mutate active profile + persist.
    void onGainChanged(Band band, double value);

    /// Per-band per-step adjust spinbox edited → mutate active profile + persist.
    void onAdjustChanged(Band band, int step, double value);

    /// Per-band max-power spinbox edited → mutate active profile + persist.
    void onMaxPowerChanged(Band band, double watts);

    /// Per-band Use-Max checkbox toggled → mutate active profile + persist.
    void onUseMaxPowerToggled(Band band, bool use);

    // ── PA gain calibration panel ────────────────────────────────────────
    /// Start: confirm the dummy load, then ask the Core to start a run over
    /// the ticked bands.
    void onCalStart();
    /// Show the run's state, prompt, live reading and results.
    void refreshCalUi();

protected:
    /// Esc in any window of this program stops the run this window started.
    /// Installed on the application only while that run can be stopped.
    bool eventFilter(QObject* watched, QEvent* event) override;
    /// Leaving the page or closing Setup stops a running calibration.
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void buildCalibrationPanel();
    QVector<Band> tickedCalBands() const;
    /// Why this window cannot start a calibration now; empty when it can.
    QString calibrationBlockedReason();
    /// The dummy-load question, naming the transmit antenna port each of
    /// `bands` uses.
    QString calibrationLoadQuestion(const QVector<Band>& bands);
    bool confirmCalibrationLoad(const QVector<Band>& bands);
    /// Pass a panel button's request to the model, then refresh the panel.
    void requestCalibration(const std::function<void(RadioModel&)>& request);

    /// Repopulate the combo from PaProfileManager::profileNames(). Preserves
    /// the active profile selection when the manager publishes a list change.
    void rebuildProfileCombo();

    /// Load a profile's values into every spinbox.  Sets m_updatingFromProfile
    /// across the population so the cell setters do not re-fire onXxxChanged.
    /// With `keepTyped`, a number being typed stays; its cell is read again
    /// when the typing ends.
    void loadProfileIntoUi(const PaProfile& profile, bool keepTyped = false);
    /// The active profile was saved by something else, such as a calibration.
    void showSavedProfile();
    /// The page's own save, which showSavedProfile leaves alone.
    void saveOwnEdit(const QString& name, const PaProfile& profile);

    /// Compute whether the active profile diverges from canonical
    /// defaultPaGainsForBand for its connected model, and show / hide the
    /// warning icon + label accordingly.
    void warnIfProfileDiverged();

    /// Block reserved names ("Default*") and existing profile collisions.
    /// Mirrors Thetis validatePAProfileName at setup.cs:22944-22966
    /// [v2.10.3.13]. Returns true if the name is acceptable; false (and
    /// shows a QMessageBox::warning) if it must be rejected.
    bool validateProfileName(const QString& name) const;

    /// Connect a freshly-built spinbox/checkbox to its handler. Wraps
    /// connect() so we can apply m_updatingFromProfile suppression uniformly.
    void followTypingEnd(QDoubleSpinBox* spin);
    void wireGainSpin(QDoubleSpinBox* spin, Band band);
    void wireAdjustSpin(QDoubleSpinBox* spin, Band band, int step);
    void wireMaxPowerSpin(QDoubleSpinBox* spin, Band band);
    void wireUseMaxCheck(QCheckBox* check, Band band);

    /// Build row `row`'s label and boxes at the table's row for it.
    void buildBandRow(int row, const QString& name);
    /// The band's name in row `row`'s tooltips.
    void setBandRowToolTips(int row, const QString& name);
    /// Whether row `row` shows its values: built, in use, not receive only.
    bool rowShowsValues(int row) const;
    // setTransverterRows for the transverters the radio's table has.
    void showTransvertersInUse(const TransverterTable& table);

    /// Borrowed PaProfileManager from RadioModel (Phase 4A wiring).
    /// Lifetime is RadioModel's lifetime; not owned.
    PaProfileManager* m_paProfileManager{nullptr};

    /// Connected model (read once at construction). Used by the New button
    /// to seed the right factory row, and by the warning evaluation to know
    /// which canonical row to compare against.
    HPSDRModel m_connectedModel{HPSDRModel::FIRST};

    QComboBox*    m_profileCombo{nullptr};
    QPushButton*  m_btnNew{nullptr};
    QPushButton*  m_btnCopy{nullptr};
    QPushButton*  m_btnDelete{nullptr};
    QPushButton*  m_btnReset{nullptr};
    QPushButton*  m_btnCopyBands{nullptr};
    QLabel*       m_warningIcon{nullptr};        // pbPAProfileWarning
    QLabel*       m_warningLabel{nullptr};       // lblPAProfileWarning
    QCheckBox*    m_newCalCheck{nullptr};             // chkPANewCal
    QCheckBox*    m_bypassPaSettingsCheck{nullptr};   // chkBypassANANPASettings (D4)

    /// grpGainByBandPA equivalent. Title rebuilt in loadProfileIntoUi to show
    /// the active profile name (matches Thetis updatePAControls
    /// setup.cs:22884-22905 [v2.10.3.13]).
    QGroupBox*    m_gainByBandGroup{nullptr};

    QGridLayout*  m_gainGrid{nullptr};
    QWidget*      m_gainFrame{nullptr};          // scrolls the table sideways
    /// The table's rows, indexed by PaProfile::rowForBand like the arrays
    /// below. Null in the XVTR row, and in a transverter's row until it is
    /// first shown.
    std::array<QLabel*, kPaBandCount> m_bandLabels{};
    std::array<QLabel*, kPaBandCount> m_receiveOnlyLabels{};
    /// Transverter rows showing their values now, by slot.
    std::array<bool, kTransverterCount> m_transverterShowsValues{};
    /// The last capability pass's answer, for rows built after it.
    bool m_editorEnabled{true};

    /// Per-band PA gain spinboxes (nud160M..nudVHF13 in Thetis terms).
    std::array<QDoubleSpinBox*, kPaBandCount> m_gainSpins{};

    /// Drive-step adjust matrix, 9 steps a row.  m_adjustSpins[band][step] addresses
    /// the spinbox for drive% = (step + 1) * 10  (i.e. step 0 = 10%, step 8 = 90%).
    std::array<std::array<QDoubleSpinBox*, 9>, kPaBandCount> m_adjustSpins{};

    /// Per-band max-power column (nudMaxPowerForBandPA + chkUsePowerOnDrvTunPA
    /// per-band variants).
    std::array<QDoubleSpinBox*, kPaBandCount> m_maxPowerSpins{};
    std::array<QCheckBox*,      kPaBandCount> m_useMaxPowerChecks{};

    /// Re-entry guard set during loadProfileIntoUi so spinbox setValue calls
    /// do not re-fire the user-edit handlers.
    bool m_updatingFromProfile{false};
    bool m_savingOwnEdit{false};
    /// The radio, while it lives: closing the program with this page open
    /// hides the page after the radio is gone.
    QPointer<RadioModel> m_liveRadio;
    /// loadProfileIntoUi passed over a number being typed.
    bool m_typedCellBehind{false};

    // ── Phase 8 of #167: per-SKU informational warning labels ────────────
    // Each is constructed at PaGainByBandPage build time; visibility is
    // toggled by applyCapabilityVisibility() per the BoardCapabilities
    // flags. Defaults (before any radio connects): banner shown, Ganymede
    // and PS warnings hidden.
    //
    // (m_attOnTxWarning was originally part of this group but was dropped in
    //  the v0.3.2 cleanup pass — the ATT-on-TX safety subsystem has no
    //  observable behaviour until PureSignal lands in Phase 3M-4. The UI
    //  surface is added back when PS arrives.)
    QLabel* m_noPaSupportBanner{nullptr};   // shown when !caps.hasPaProfile
    QLabel* m_ganymedeWarning{nullptr};     // shown when caps.canDriveGanymede

    // Phase 8 of #167: model-less placeholder. Set only when the page is
    // constructed without a live RadioModel (test fixture / headless
    // preview). The live editor controls are not built in that path; the
    // placeholder's enabled flag is the test seam's proxy for editor state.
    QLabel* m_placeholderLabel{nullptr};

    // ── PA gain calibration panel ────────────────────────────────────────
    QGroupBox*    m_calPanel{nullptr};
    std::array<QCheckBox*, kCalBandCount> m_calBandChecks{};
    QPushButton*  m_calStartButton{nullptr};
    QPushButton*  m_calGoButton{nullptr};
    QPushButton*  m_calSkipButton{nullptr};
    QPushButton*  m_calStopButton{nullptr};
    QPushButton*  m_calKeepButton{nullptr};
    QPushButton*  m_calRevertButton{nullptr};
    QLabel*       m_calPromptLabel{nullptr};
    QLabel*       m_calProgressLabel{nullptr};
    QTableWidget* m_calResultTable{nullptr};
    /// The last refusal of a button here, shown until the next press.
    QString       m_calMessage;
    /// The board's own flag (applyCapabilityVisibility), and the transmit
    /// permission SetupDialog pushes.
    bool          m_calBoardAllows{true};
    bool          m_calTransmitPermitted{true};
    QString       m_calTransmitReason;
    /// A run is active: the profile editor is locked (applyPaSettingsGate).
    bool          m_calRunActive{false};
    bool          m_calWatchesEscape{false};
    bool          m_calWasKeying{false};
    /// The cells the results table shows, so a refresh with the same
    /// results leaves the table alone.
    QList<QStringList> m_calResultCells;
    std::optional<bool> m_loadConfirmForTest;

    // R-R3-46 / R-R3-49 (parity Task 6): the version 6 gate's controls.
    QList<QWidget*> paSettingsControls() const;
    // R-R3-49: the version 6 gate with Thetis's on-the-air lock laid over
    // it (applyOnAirState): one call, so each control follows one helper.
    void applyPaSettingsGate();
    // R-R3-49: the Core went on or off the air (RadioModel::coreOnAirChanged).
    void applyOnAirState(bool onAir);
    // The PA row transmitting now while on the air (-1 off the air or for
    // a band with no PA values), read afresh from the model each time.
    int currentOnAirBandIndex();
    // A slice changed band or transmit slice: re-gate when the
    // transmitting row moved.
    void refreshOnAirBand();
    QList<QWidget*> paBandControls(int bandIndex) const;
    QList<QWidget*> onAirLockedControls() const;
    // JJ's ruling (holder only, both ways): whether this window's device
    // holds transmit; the transmitting band opens on the air only then.
    bool holdsTransmitHere();
    // After a gain or adjust edit to `band`: on the air, when `band` is
    // the transmitting band, the Core's own window moves the drive as
    // Thetis does (RadioModel::applyPaEditOnAir).
    void applyEditOnAir(Band band, bool adjust, int step);
    bool    m_onAir{false};
    // Thetis _adjustingBand: the band transmitting now while on the air
    // (followed through band changes), or no band (-1).
    int     m_onAirBandIndex{-1};
    bool    m_paSettingsPermitted{true};
    QString m_paSettingsReason;

#ifdef NEREUS_BUILD_TESTS
    /// Test injectors (see setNextProfileNameForTest / setDeleteConfirmedForTest /
    /// setResetConfirmedForTest above).
    bool    m_hasPendingProfileNameForTest{false};
    QString m_pendingProfileNameForTest;
    bool    m_hasDeleteConfirmForTest{false};
    bool    m_deleteConfirmForTest{false};
    bool    m_hasResetConfirmForTest{false};
    bool    m_resetConfirmForTest{false};
    bool        m_hasCopyBandsAnswerForTest{false};
    QString     m_copyBandsSourceForTest;
    QList<Band> m_copyBandsForTest;
    bool    m_suppressLastProfileWarningForTest{false};
#endif
};

// ---------------------------------------------------------------------------
// PA > Watt Meter
// Mirrors Thetis tpWattMeter (setup.designer.cs:49304-49309 [v2.10.3.13]).
// Phase 3A migrates the per-board PA forward-power cal-point spinbox group
// (PaCalibrationGroup) here from the Hardware → Calibration tab; the group
// is rebuilt on `CalibrationController::paCalProfileChanged` (radio swap).
//
// Phase 5 Agent 5A of #167 adds the two missing Thetis controls from
// panelPAValues' surrounding chrome:
//   * chkPAValues  — "Show PA Values page" checkbox.  In Thetis this gates
//                    the embedded panelPAValues block's visibility
//                    (setup.cs:16340-16343 chkPAValues_CheckedChanged
//                    [v2.10.3.13]).  In NereusSDR the readout block is
//                    promoted to a dedicated PaValuesPage, so the toggle
//                    persists a visibility hint to AppSettings under
//                    "display/showPaValuesPage" (default "True").  The
//                    SetupDialog navigation (or PaValuesPage itself) honors
//                    the preference.
//   * btnResetPAValues — "Reset PA Values" button.  Emits
//                    resetPaValuesRequested() so PaValuesPage (Phase 5B)
//                    can subscribe and reset its peak/min tracking state.
//                    Thetis btnResetPAValues_Click at setup.cs:16346-16357
//                    [v2.10.3.13] blanks the readout text fields directly;
//                    NereusSDR splits the controller (this page) from the
//                    state owner (PaValuesPage) via a signal.
// ---------------------------------------------------------------------------
class NEREUS_GUI_EXPORT PaWattMeterPage : public SetupPage {
    Q_OBJECT
public:
    explicit PaWattMeterPage(RadioModel* model, QWidget* parent = nullptr);

    // Phase 8 (#167) per-SKU visibility wiring. The PaCalibrationGroup
    // already auto-rebuilds on paCalProfileChanged; this method hides the
    // live cal group + chkPAValues toggle + Reset button when the connected
    // board reports !caps.hasPaProfile (Atlas, RX-only kits, RedPitaya).
    // From Thetis comboRadioModel_SelectedIndexChanged setup.cs:19812-20310
    // [v2.10.3.13].
    void applyCapabilityVisibility(const BoardCapabilities& caps);

    // R-R3-46 / R-R3-49 (parity Task 6): the PA forward-power table follows
    // transmitSettingsVersion 6 in a remote window.
    void setTransmitSettingsPermittedAt(int version, bool permitted,
                                        const QString& reason) override;

#ifdef NEREUS_BUILD_TESTS
    bool showPaValuesCheckedForTest() const;
    void clickResetPaValuesForTest();
#endif

signals:
    /// Emitted when the user clicks "Reset PA Values".  Phase 5B's
    /// PaValuesPage subscribes and resets its peak/min state.
    /// From Thetis btnResetPAValues_Click handler at setup.cs:16346-16357
    /// [v2.10.3.13].
    void resetPaValuesRequested();

    /// R-R3-49: "Show PA Values page" changed; SetupDialog shows or hides
    /// the PA Values page (Thetis chkPAValues_CheckedChanged).
    void showPaValuesPageChanged(bool shown);

private:
    // The watt meter correction for each band (CalibrationController::
    // wattMeterCorrection), with "Reset to defaults".
    void buildBandCorrection(RadioModel* radio);
    void refreshBandCorrection();

    PaCalibrationGroup* m_paCalGroup{nullptr};
    QGroupBox*          m_correctionGroup{nullptr};
    QLabel*             m_correctionReason{nullptr};
    std::array<QDoubleSpinBox*, PaBandCorrection::kBandCount> m_correctionSpins{};
    std::array<QLabel*, PaBandCorrection::kBandCount> m_correctionLabels{};
    QPushButton*        m_correctionResetButton{nullptr};
    // transmitSettingsVersion 6 in a remote window, and why not.
    bool                m_paTablePermitted{true};
    QString             m_paTableReason;
    QCheckBox*          m_showPaValuesCheck{nullptr};
    QPushButton*        m_resetPaValuesButton{nullptr};
};

// ---------------------------------------------------------------------------
// PA > PA Values  (NereusSDR-spin)
// No direct Thetis page-level equivalent — Thetis ships panelPAValues
// (setup.designer.cs:51155-51177 [v2.10.3.13]) embedded inside the Watt
// Meter tab.  NereusSDR promotes this readout to a dedicated page so the
// live telemetry can be enriched (raw + calibrated FWD/REV, SWR, PA current,
// PA voltage, PA temperature, ADC overload state, drive byte) without
// crowding the cal-point editor.  Phase 4 binds this page to RadioStatus
// (forward / reflected / SWR / PA current / PA temperature) and to
// RadioConnection (supply volts / raw FWD-REV ADC counts / ADC overload).
//
// Phase 5B (#167 PA-cal hotfix) closes the four label-gaps Phase 4 deferred:
//   * m_fwdRawLabel      — raw FWD power, scaleFwdPowerWatts (Phase 1B)
//   * m_driveLabel       — drive power from TransmitModel slider
//   * m_fwdVoltageLabel  — FWD voltage,  scaleFwdRevVoltage  (Phase 1B)
//   * m_revVoltageLabel  — REV voltage,  scaleFwdRevVoltage  (Phase 1B,
//                          uses the FWD-side curve per the API design
//                          note in PaTelemetryScaling.h — REV-side curve
//                          difference is below the f2 UI display
//                          resolution).
// Plus running peak/min tracking on six values (FWD calibrated / REV / SWR /
// PA current / PA temperature / supply volts), an in-page Reset button, and
// a `resetPaValues()` public slot that SetupDialog (or the future Phase 5A
// PaWattMeterPage::resetPaValuesRequested signal) can connect to so the
// reset action is shared between sibling pages.
// ---------------------------------------------------------------------------
class PaValuesPage : public SetupPage {
    Q_OBJECT
public:
    explicit PaValuesPage(RadioModel* model, QWidget* parent = nullptr);

    // Phase 8 (#167) per-SKU visibility wiring. Hides every MetricLabel
    // child + every QGroupBox container when caps.hasPaProfile=false (no
    // PA telemetry to display on RX-only / Atlas / RedPitaya boards).
    // SetupDialog also hides the parent PA category when caps.isRxOnlySku.
    // From Thetis comboRadioModel_SelectedIndexChanged setup.cs:19812-20310
    // [v2.10.3.13].
    void applyCapabilityVisibility(const BoardCapabilities& caps);

public slots:
    /// Reset peak/min tracking on all six tracked telemetry labels back to
    /// their current value.  Connected to the in-page Reset button and
    /// intended to be cross-wired to PaWattMeterPage's
    /// resetPaValuesRequested signal (Phase 5A) by SetupDialog so a single
    /// reset action clears tracked peaks on both sibling pages.
    ///
    /// From Thetis btnResetPAValues_Click setup.cs:16346-16357 [v2.10.3.13]
    /// — Thetis clears the textbox text strings; NereusSDR's spin tracks
    /// running peak/min and resets those to current.
    void resetPaValues();

#ifdef NEREUS_BUILD_TESTS
    QString fwdCalibratedTextForTest() const;
    QString revPowerTextForTest()      const;
    QString swrTextForTest()           const;
    QString paCurrentTextForTest()     const;
    QString paTempTextForTest()        const;
    QString supplyVoltsTextForTest()   const;
    QString fwdAdcTextForTest()        const;
    QString revAdcTextForTest()        const;
    QString adcOverloadTextForTest()   const;

    // Phase 5B (#167) gap-fill accessors.
    QString fwdRawTextForTest()        const;
    QString driveTextForTest()         const;
    QString fwdVoltageTextForTest()    const;
    QString revVoltageTextForTest()    const;
    QString fwdCalibratedPeakForTest() const;
    QString fwdCalibratedMinForTest()  const;
    void    clickResetForTest();

    // D5 (ANAN-G2E port): per-label visibility seams for amps/volts rows.
    // From Thetis clsHardwareSpecific.cs:245-264 [v2.10.3.15] HasVolts/HasAmps.
    // //N1GP G2E added (lines 250/260 [v2.10.3.15])
    bool isPaCurrentRowVisibleForTest()    const;
    bool isSupplyVoltsRowVisibleForTest()  const;
#endif

private:
    // ── Existing labels (Phase 4) ────────────────────────────────────────
    MetricLabel* m_fwdCalibratedLabel{nullptr};
    MetricLabel* m_revPowerLabel{nullptr};
    MetricLabel* m_swrLabel{nullptr};
    MetricLabel* m_paCurrentLabel{nullptr};
    MetricLabel* m_paTempLabel{nullptr};
    MetricLabel* m_supplyVoltsLabel{nullptr};
    MetricLabel* m_adcOverloadLabel{nullptr};
    MetricLabel* m_fwdAdcLabel{nullptr};
    MetricLabel* m_revAdcLabel{nullptr};

    // ── Phase 5B (#167) gap-fill labels + reset button ───────────────────
    MetricLabel* m_fwdRawLabel{nullptr};       // Raw FWD power (W)
    MetricLabel* m_driveLabel{nullptr};        // Drive power slider value
    MetricLabel* m_fwdVoltageLabel{nullptr};   // FWD RF voltage (V)
    MetricLabel* m_revVoltageLabel{nullptr};   // REV RF voltage (V)
    QPushButton* m_resetButton{nullptr};

    // ── Peak/min running tracking state ──────────────────────────────────
    // Six values benefit from peak/min — the calibrated power triplet, PA
    // current, PA temperature, and supply volts.  Raw ADC counts and
    // voltages are skipped (they're noisy and the user wants the live
    // value, not the historical extreme).  Drive is also skipped — it's
    // a slider position, not a measurement.
    struct PeakMin {
        double peak{-std::numeric_limits<double>::infinity()};
        double min { std::numeric_limits<double>::infinity()};

        void update(double v) noexcept {
            if (v > peak) { peak = v; }
            if (v < min)  { min  = v; }
        }
        void reset(double current) noexcept {
            peak = current;
            min  = current;
        }
        bool valid() const noexcept {
            return peak != -std::numeric_limits<double>::infinity()
                && min  !=  std::numeric_limits<double>::infinity();
        }
    };

    PeakMin m_fwdPeakMin;       ///< calibrated FWD watts
    PeakMin m_revPeakMin;       ///< REV watts
    PeakMin m_swrPeakMin;       ///< SWR ratio
    PeakMin m_paCurrentPeakMin; ///< amps
    PeakMin m_paTempPeakMin;    ///< Celsius
    PeakMin m_supplyPeakMin;    ///< volts

    // Last-known current values, retained so `resetPaValues()` can clamp
    // peak/min back to the live reading without needing a fresh telemetry
    // signal to land first.
    double m_fwdCurrent{0.0};
    double m_revCurrent{0.0};
    double m_swrCurrent{1.0};
    double m_paCurrentCurrent{0.0};
    double m_paTempCurrent{0.0};
    double m_supplyCurrent{0.0};
    // R-R3-32 (parity Task 6): whether RadioModel::paReadings() has each.
    bool m_paCurrentPresent{false};
    bool m_paTempPresent{false};
    bool m_supplyPresent{false};
    bool m_voltageIsDrain{false};
    void refreshPaReadings();

    // R-R3-49 / R-R3-32 (parity Task 33): the power, raw ADC and RF voltage
    // readings, shared by the local page (RadioStatus, the connection's PA
    // samples) and a remote window's (the Core's `txState`, scaled here with
    // the Core's radio model exactly as the local page scales its own).
    void applyPowerReadings(double fwdW, double revW, double swr);
    // rawWatts: the forward watts before the calibration points, with the
    // band's correction (RadioModel::rawForwardPowerWatts).
    void applyRawAdc(HPSDRModel hpsdrModel, quint16 fwdRaw, quint16 revRaw, double rawWatts);
    // The same from a remote window's Core.
    double coreRawForwardWatts();
    // A remote window: whether its Core sends these readings
    // (txReadingsVersion 1), and the page's copy of them.
    bool coreSendsTransmitReadings();
    void refreshCoreTransmitReadings();
    void refreshCoreAdcOverload();
    // Whether the Core's readings have been shown once (the first showing
    // starts no peak or minimum tracking, as the local page's opening
    // values do not).
    bool m_coreReadingsShown{false};

    // Helper: format a label with peak/min annotation.  Output shape:
    //   "12.34 W  (P 50.00 / M 5.00)"
    // The annotation is collapsed (just "current unit") when:
    //   * peak/min are still at sentinel ±infinity values (no signal yet), OR
    //   * formatted peak == formatted min (single-sample path; range hasn't
    //     opened up at the requested precision yet).
    // Both cases keep first-impression and steady-state readings clean.
    static QString formatWithPeakMin(double current,
                                     const PeakMin& pm,
                                     const QString& unit,
                                     int precision);

    // PA temperature variant — converts the °C-canonical current/peak/min
    // values to the user-selected unit (°C or °F) via PaTempUnitNotifier
    // before formatting.  Output shape matches formatWithPeakMin:
    //   "42.5°C  (P 47.0°C / M 38.2°C)"
    //   "108.5°F  (P 116.6°F / M 100.8°F)"
    // PeakMin entries are stored in °C internally — the conversion is
    // applied at format time so toggling the unit pref re-renders without
    // losing peak/min history.
    static QString formatPaTempWithPeakMin(double currentC,
                                           const PeakMin& pmCelsius);
};

} // namespace NereusSDR
