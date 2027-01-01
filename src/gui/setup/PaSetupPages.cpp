// =================================================================
// src/gui/setup/PaSetupPages.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/setup.cs, original licence from Thetis source is included below
//
// Setup IA reshape Phase 2 — top-level "PA" category placeholder pages.
// See PaSetupPages.h for category-level scope notes and the Thetis-source
// citations for each child page.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01 - Integrate transverter routing with the digital voice bench.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-26 - A click made while the window was held up does not key
//                 (TransmitButtonGuard). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-26 - PA Gain: the table follows a profile saved elsewhere, such
//                 as by a finished calibration, and leaves a number being
//                 typed alone. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-26 - Watt Meter: Watt Meter Correction by Band says in the page
//                 why it cannot be changed. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-12-26 - Watt Meter: no empty calibration box before the radio's
//                 table arrives. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-25 - PA gain calibration: the window at the radio can answer
//                 "Keep or Revert?" for a remote starter, and opening the
//                 page scrolls to a waiting question. Copy Bands copies
//                 nothing when the active profile changed or a calibration
//                 started meanwhile. The watt meter correction boxes ignore
//                 the wheel until clicked and keep a number being typed.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - PA gain calibration: one Esc stops the run with a profile
//                 rail open too. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-25 - PA Values takes the radio's readings through an EventBacklog,
//                 not one posted event per status packet. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-25 - PA gain calibration: Esc stops the run from any window.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - Max W and Use Max say where the power limits are.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25: PA gain calibration from a remote window. See the header.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - Watt Meter: the correction for each band and "Reset to
//                 defaults"; PA Values' raw forward watts take it. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): PA Gain follows an edit made
//                 in the Transverters tab. J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-05-02 — Original implementation.  PA top-level category for
//                 Setup IA reshape Phase 2.  AI-assisted transformation
//                 via Anthropic Claude Code.
//   2026-05-02 — Phase 4: live PA Values page wired to RadioStatus +
//                 RadioConnection signals (FWD calibrated / REV / SWR /
//                 PA current / PA temperature / supply volts / FWD-REV
//                 ADC raw / ADC overload). Skipped for MVP: per-stage
//                 RF voltage readouts (need public scaleFwdPowerWatts
//                 utility) and the Reset peak/min button.
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-05-03 — Phase 5 Agent 5A of #167: PaWattMeterPage gains the
//                 missing Thetis controls — chkPAValues "Show PA Values
//                 page" checkbox (persists visibility hint to
//                 AppSettings under "display/showPaValuesPage") and
//                 btnResetPAValues "Reset PA Values" button (emits
//                 resetPaValuesRequested for PaValuesPage / Phase 5B
//                 peak-min reset).  AI-assisted transformation via
//                 Anthropic Claude Code.
//   2026-05-03 — Phase 5 Agent 5B of issue #167 PA calibration safety
//                 hotfix.  PaValuesPage closes the panelPAValues 4-label
//                 gap (Raw FWD power, Drive, FWD voltage, REV voltage)
//                 via PaTelemetryScaling (Phase 1B), adds running
//                 peak/min tracking on six telemetry values, and
//                 surfaces a Reset button + resetPaValues() public slot
//                 for cross-page wiring to Phase 5A's PaWattMeterPage::
//                 resetPaValuesRequested signal.
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-05-03 — Phase 6 of issue #167 PA-cal hotfix: PaGainByBandPage
//                 promoted from Phase 2 placeholder to full live editor.
//                 Surface mirrors Thetis tpGainByBand
//                 (setup.designer.cs:47386-47525 [v2.10.3.13]) plus the
//                 chkAutoPACalibrate placeholder for Phase 7's sweep
//                 state machine. All edit flows route through
//                 PaProfileManager (Phase 2B) — auto-persist on every
//                 spinbox edit; profile lifecycle (New / Copy / Delete /
//                 Reset Defaults) driven by the manager. Test seams
//                 exposed via NEREUS_BUILD_TESTS so the dialog flows
//                 (QInputDialog / QMessageBox) can be bypassed in
//                 ctest. Authored by J.J. Boyd (KG4VCF) with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-05-03 — Phase 7 of issue #167 PA-cal hotfix: PaGainByBandPage
//                 gains the auto-cal sweep state machine.  Sub-panel
//                 (status label, progress bar, cancel button, target
//                 watts spinbox) wired to chkAutoPACalibrate.  Mirrors
//                 Thetis CalibratePAGain at console.cs:10228-10387
//                 [v2.10.3.13]: HF-only band loop, engage TUNE,
//                 settle, read alex_fwd, compute diff_dBm, write delta
//                 into active PaProfile via setAdjust.  Halts on user
//                 cancel or safety abort (observed > band_max * 1.1).
//                 Authored by J.J. Boyd (KG4VCF) with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-05-03 — Phase 8 of issue #167 PA-cal hotfix: per-SKU visibility
//                 wiring.  Adds applyCapabilityVisibility(BoardCapabilities)
//                 to all three PA pages, plus four informational warning
//                 labels on PaGainByBandPage (no-PA-support banner,
//                 Ganymede 500W follow-up, PA/TX-Profile recovery
//                 linkage, ATT-on-TX gate).  When caps.hasPaProfile is
//                 false, the live editor controls (Phase 6+7) — combo,
//                 buttons, spinbox grid, adjust matrix, max-power column,
//                 auto-cal checkbox + sub-panel — are all disabled.
//                 Visibility logic mirrors Thetis
//                 comboRadioModel_SelectedIndexChanged
//                 (setup.cs:19812-20310 [v2.10.3.13]).
//                 Authored by J.J. Boyd (KG4VCF) with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-05-03 — v0.3.2 pre-tag cleanup pass (issue #167):
//                 Stream A — m_attOnTxWarning informational label dropped.
//                 The ATT-on-TX safety subsystem is scaffolded for Phase
//                 3M-4 PureSignal but has no observable behaviour in
//                 v0.3.2 (pureSignalActive() returns false unconditionally;
//                 the gate never fires). The user-facing UI surface
//                 lands with PureSignal in 3M-4.
//                 Stream B — E1-E10 source-first remediations from the
//                 parity audit: panelAutoPACalibrate disclaimer (E1),
//                 validateProfileName helper (E3), max-power 0.1
//                 step / 1 decimal precision (E4), repurposing comment
//                 on m_warningLabel (E5), chkPANewCal hidden by default
//                 (E6), block-header on warning row group (E7), Default-
//                 fallback after delete (E8), dynamic group title on
//                 loadProfileIntoUi (E9). Authored by J.J. Boyd (KG4VCF)
//                 with AI-assisted implementation via Anthropic Claude
//                 Code.
//   2026-05-03 — Phase 8.5 of issue #167 PA-cal hotfix: pre-tag styling
//                 alignment pass. Applies Style::applyDarkPageStyle(this)
//                 to all three PA page constructors so they inherit the
//                 canonical dark palette + QGroupBox / QPushButton /
//                 QCheckBox / QSpinBox / QDoubleSpinBox / QComboBox /
//                 QSlider / QLineEdit / QLabel rules already used by
//                 every other Setup page. Replaces inline color literals
//                 with named StyleConstants on the divergence warning
//                 label (kAmberWarn), abort error label (kRedBorder),
//                 auto-cal status label (kTextScale), placeholder labels
//                 (kTextScale via helper), and the 3 informational banner
//                 labels (warning/info banner helpers). Standardises
//                 spinbox column widths in the 14x9 adjust grid + matches
//                 the 4 profile-lifecycle button widths so columns / rows
//                 line up. Centers grid header labels. Per STYLEGUIDE.md.
//                 Behaviour unchanged; pure visual. Authored by J.J. Boyd
//                 (KG4VCF) with AI-assisted implementation via Anthropic
//                 Claude Code.
//   2026-09-25 - R-R3-46 / R-R3-49 / R-R3-32 (remote-window parity
//                 Task 6): PA Gain's editor and the Watt Meter's PA table
//                 follow transmitSettingsVersion 6 in a remote window (the
//                 auto-calibrate sweep keeps the transmit permission); PA
//                 Values' PA current, temperature and supply volts come from
//                 RadioModel::paReadings() (the Core's in a remote window),
//                 unavailable when absent. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-09-27 - R-R3-49 / R-R3-32 (remote-window parity Task 33): PA
//                 Values in a remote window shows the Core's forward,
//                 reflected and SWR readings and its raw forward and
//                 reflected readings (scaled here with the Core's radio
//                 model, as the local page scales its own), with the same
//                 peak and minimum tracking, and ADC overload from the
//                 mirrored step attenuator; each says it is the Core's, and
//                 a Core below txReadingsVersion 1 shows each unavailable
//                 with the reason. The local page's two handlers became
//                 applyPowerReadings and applyRawAdc, unchanged. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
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
//   2026-09-29 - R-R3-49: PA Gain follows Thetis's on-the-air lock (found
//                 bug: a local window could switch, create, copy, delete or
//                 reset a profile, or change another band's values, while
//                 the radio transmitted, and a profile switch reaches the
//                 drive at its next recompute). While the Core is on the
//                 air the profile controls and every band's row but the
//                 transmitting band's are disabled, in a local and a remote
//                 window. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-29 - R-R3-49 / R-IOS-27 (JJ's ruling): the transmitting band's
//                 row opens on the air only while this window's device holds
//                 transmit, with plain-words reasons; an adjust taken on the
//                 air moves the drive to that step, as Thetis's
//                 nudAdjustGain_ValueChanged does. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-29 - PA on-air gate review: the open row follows the Core's
//                 transmit band change, which holds while keyed, not the
//                 slice's band. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-08  J.J. Boyd (KG4VCF): Qt 6.11.0 Cocoa accessibility cache
//               repair on a live item view (QtCocoaAccessibleTableCache).
//               AI-assisted via Anthropic Claude Code.
//   2026-10-09 - PA Values' first temperature text spells the degree sign
//                 as U+00B0: its UTF-8 bytes in a UTF-16 literal read as
//                 two characters. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-09 - D25: the gain toolbar stacks its profile combo over its
//                 buttons when narrow (SetupFit::FitRow), and the gain table,
//                 too wide for the window, scrolls sideways inside its own
//                 frame (SetupFit::SidewaysFrame). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-15  J.J. Boyd (KG4VCF): rows change after a real model reset
//               (resetItemsBeforeRowChange), so accessibility cannot read a
//               deleted cell. AI-assisted via Anthropic Claude Code.
//   2026-12-08 - PA gain calibration: the passive Auto-Calibrate sweep
//                 (onAutoCalibrateToggled .. completeAutoCalForTest, the
//                 RadioStatus sample path that wrote the adjust with the
//                 wrong sign) is removed. buildCalibrationPanel and
//                 refreshCalUi drive the Core's PaGainCalibrationService
//                 through RadioModel; a running calibration locks the
//                 profile editor, and hiding the page stops it. Simo
//                 (IU3QEZ), AI-assisted via Anthropic Claude Code.
//   2026-12-09 - Copy Bands (NereusSDR-original): onCopyBands copies the
//                 ticked bands' rows from another profile into the active
//                 one, to merge calibration profiles. Simo (IU3QEZ),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-25 - PA Gain: Auto-Calibrate is disabled and its sweep removed.
//                 It took any forward power reading as the next table cell's,
//                 with the sign reversed, and saved it. Max W and Use Max are
//                 disabled (nothing reads them for power), and the trim cells
//                 say which drive and band they trim. The calibration fault was
//                 found by Joe Torrey (WD5Y). J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): PA Gain's transverter rows
//                 follow the radio's table of transverters. J.J. Boyd
//                 (KG4VCF), AI-assisted via Claude Code.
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

#include "PaSetupPages.h"
#include "gui/setup/SetupFit.h"
#include "gui/QtCocoaAccessibleTableCache.h"

#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/CalibrationController.h"
#include "core/EventBacklog.h"
#include "core/HardwareProfile.h"
#include "core/HpsdrModel.h"
#include "core/PaCalProfile.h"
#include "core/PaGainProfile.h"
#include "core/PaGainCalibrationRun.h"
#include "core/PaGainCalibrationService.h"
#include "core/PaGainCalibrationStatus.h"
#include "core/AntennaLabels.h"
#include "core/accessories/AlexAntennaFacade.h"
#include "core/PaProfile.h"
#include "core/PaTempUnit.h"
#include "core/PaProfileManager.h"
#include "core/PaTelemetryScaling.h"
#include "core/RadioConnection.h"
#include "core/RadioStatus.h"
#include "core/StepAttenuatorFacade.h"
#include "core/UnbuiltFeatureList.h"
#include "core/session/IStationLink.h"
#include "core/session/TransmitStateFacade.h"
#include "gui/StyleConstants.h"
#include "gui/hotkeys/HotKeyDispatcher.h"
#include "gui/hotkeys/TransmitButtonGuard.h"
#include "gui/setup/hardware/PaCalibrationGroup.h"
#include "gui/widgets/MetricLabel.h"
#include "gui/widgets/NumberBoxGuard.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "models/TransverterTable.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHideEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QString>
#include <QStringList>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

// Per STYLEGUIDE.md and StyleConstants.h conventions.
// Shared muted-italic style for placeholder labels — matches the
// "coming in Phase X" tone used by the existing Power & PA fake-PA-group
// placeholder this category eventually replaces. Color matches
// Style::kTextScale (#607080) — the canonical muted-text shade.
QString placeholderStyle()
{
    return QStringLiteral(
        "QLabel { color: %1; font-style: italic; padding: 8px; }")
        .arg(Style::kTextScale);
}

// Build a placeholder label, install the muted style, disable focus.
QLabel* buildPlaceholderLabel(const QString& body)
{
    auto* lbl = new QLabel(body);
    lbl->setStyleSheet(placeholderStyle());
    lbl->setWordWrap(true);
    lbl->setEnabled(false);                  // visual-only; never accepts focus
    lbl->setTextInteractionFlags(Qt::NoTextInteraction);
    return lbl;
}

// Per STYLEGUIDE.md / StyleConstants.h: information banners use a calmer
// blue-cyan; warning banners use amber-orange. These are the two banner
// roles called out in the styling brief — extracted into helpers so the
// per-SKU informational rows on PaGainByBandPage stay visually consistent
// and so the duplicated "model-less path" / "live editor path" build
// blocks don't drift.
constexpr auto kBannerWarningColor = "#d09060";  // amber, fits NereusSDR amber palette
constexpr auto kBannerInfoColor    = "#80b0d0";  // cyan-blue, fits accent palette

QString bannerWarningStyle()
{
    return QStringLiteral(
        "QLabel { color: %1; padding: 8px; font-style: italic; }")
        .arg(kBannerWarningColor);
}

QString bannerInfoStyle()
{
    return QStringLiteral(
        "QLabel { color: %1; padding: 8px; }")
        .arg(kBannerInfoColor);
}

// Per STYLEGUIDE.md: column / per-band spinbox widths are picked here so the
// 14-row × 9-column adjust matrix lines up cleanly. Without these, native
// QDoubleSpinBox sizing varies per-platform and column edges drift.
constexpr int kGainSpinWidth      = 64;   // 0..100 dB, 1 decimal
constexpr int kAdjustSpinWidth    = 56;   // -10..+10 dB, 1 decimal — narrower
constexpr int kMaxPowerSpinWidth  = 72;   // 0..1500 W, 1 decimal — wider for "1500.0"
constexpr int kBandLabelWidth     = 56;   // "160m" .. "WWV", a transverter's name (5 letters at most)

} // namespace

// ── PaGainByBandPage ─────────────────────────────────────────────────────────
//
// Mirrors Thetis tpGainByBand (setup.designer.cs:47386-47525 [v2.10.3.13])
// + chkAutoPACalibrate (setup.designer.cs:49084 [v2.10.3.13]).
//
// Phase 6 of issue #167 promotes this from placeholder to full live editor.
// All 14 controls in the parity matrix are wired through PaProfileManager
// (Phase 2B). Layout is a top-row toolbar (combo + lifecycle buttons +
// warning + chkPANewCal) over a 14-row gain grid (gain + 9 adjusts +
// max-power + use-max), with the PA gain calibration panel at the bottom.
namespace {

// Per-row column ordering.  `kAdjustColumnFirst` is the column index of the
// first adjust spinbox (drive 10%); `kColAdjustCount` is how many follow
// before the per-band max-power column starts.
constexpr int kColBand          = 0;
constexpr int kColGain          = 1;
constexpr int kAdjustColumnFirst = 2;
constexpr int kColAdjustCount   = 9;
constexpr int kColMaxPower      = kAdjustColumnFirst + kColAdjustCount;     // 11
constexpr int kColUseMaxPower   = kColMaxPower + 1;                         // 12

// Build a styled QDoubleSpinBox configured for PA gain or adjust input
// (range 0..100 dB or -10..+10 dB).  `step` is the single-step increment.
QDoubleSpinBox* buildSpin(double minimum, double maximum, double step,
                          int decimals, QWidget* parent)
{
    auto* spin = new QDoubleSpinBox(parent);
    spin->setRange(minimum, maximum);
    spin->setSingleStep(step);
    spin->setDecimals(decimals);
    spin->setKeyboardTracking(false);  // emit valueChanged on commit, not on every keystroke
    return spin;
}

// The operator has typed in `spin` and not entered it yet.
bool isBeingTyped(const QDoubleSpinBox* spin)
{
    const auto* edit = spin->findChild<QLineEdit*>();
    return spin->hasFocus() && edit != nullptr && edit->isModified();
}

// Max W and Use Max are kept in the profile, but nothing reads them when the
// drive is worked out, so both columns stay disabled and say so.
void disableUnusedPowerCell(QWidget* cell, const QString& reason)
{
    cell->setEnabled(false);
    cell->setToolTip(reason);
    cell->setAccessibleDescription(reason);
}

// True if the given Band has a row in the PA editor. Bands with no PA
// profile row (SWL, 2 m) have none, and XVTR's values stay in the profile
// without one: each transverter has its own row instead.
bool isPaEditableBand(Band b) noexcept {
    return b != Band::XVTR && PaProfile::rowForBand(b) >= 0;
}

// Where PA profile row `row` sits in the table: under the header, with the
// transverters straight after WWV (XVTR's row between them is not shown).
constexpr int tableRowFor(int row) noexcept {
    return row < PaProfile::kFirstTransverterRow ? row + 1 : row;
}

}  // namespace

// ── Phase 8 (#167) helper: build the informational warning rows ──────────────
//
// Extracted out of PaGainByBandPage's constructor so it can run in both the
// model-less (test fixture / headless preview) and live editor paths. The
// labels are always created; applyCapabilityVisibility() toggles them per
// the BoardCapabilities flags.
//
// v0.3.2 cleanup: m_attOnTxWarning was dropped here. The ATT-on-TX safety
// subsystem is scaffolded for Phase 3M-4 PureSignal but has no observable
// behaviour in v0.3.2 (pureSignalActive() returns false unconditionally; the
// gate never fires). The user-facing UI surface lands with PureSignal in 3M-4.
namespace {
void buildPhase8WarningRows(
    QLabel*& noPaSupportBanner,
    QLabel*& ganymedeWarning,
    QWidget* parent,
    QBoxLayout* contentLayout)
{
    // Per STYLEGUIDE.md and StyleConstants.h conventions.
    // Banner colors: warning (amber) / info (cyan-blue) — see helpers above.
    noPaSupportBanner = new QLabel(QStringLiteral(
        "This radio does not support per-band PA gain calibration.\n"
        "PA gain by band is unavailable for the connected board class."), parent);
    noPaSupportBanner->setStyleSheet(bannerWarningStyle());
    noPaSupportBanner->setWordWrap(true);
    noPaSupportBanner->setVisible(true);
    contentLayout->insertWidget(contentLayout->count() - 1, noPaSupportBanner);

    ganymedeWarning = new QLabel(QStringLiteral(
        "NereusSDR has no settings for the ANAN Ganymede 500 W amplifier. "
        "The PA Gain table below applies to the radio's internal PA."), parent);
    ganymedeWarning->setStyleSheet(bannerInfoStyle());
    ganymedeWarning->setWordWrap(true);
    ganymedeWarning->setVisible(false);
    contentLayout->insertWidget(contentLayout->count() - 1, ganymedeWarning);
}
} // namespace

PaGainByBandPage::PaGainByBandPage(RadioModel* model, QWidget* parent)
    : SetupPage(QStringLiteral("PA Gain"), model, parent)
{
    // Per STYLEGUIDE.md and StyleConstants.h conventions.
    // Apply the canonical dark page palette (background, group-box title,
    // QPushButton / QComboBox / QSpinBox / QDoubleSpinBox / QCheckBox /
    // QSlider / QLineEdit / QLabel rules). Mirrors the pattern used by every
    // other Setup page (Power, Display, Appearance, GeneralOptions, ...);
    // without it the page renders against the system theme.
    Style::applyDarkPageStyle(this);

    // Resolve PaProfileManager from the model. Without it (model-less preview /
    // headless test fixture) we render an inert placeholder for the editor
    // surface but still build the Phase 8 informational warning labels so
    // applyCapabilityVisibility() has something to toggle.
    if (!model || !model->paProfileManager()) {
        // Needs a RadioModel with a PaProfileManager.
        // Source: Thetis setup.designer.cs:47386-47525 [v2.10.3.13]
        auto* lbl = buildPlaceholderLabel(QStringLiteral(
            "PA Gain -- requires a connected radio."));
        contentLayout()->insertWidget(contentLayout()->count() - 1, lbl);
        // Phase 8 (#167): Track the placeholder so test seams have a proxy
        // for editor-enabled state. Tests construct PaGainByBandPage(nullptr)
        // and invoke applyCapabilityVisibility() without a live editor; the
        // placeholder's enabled flag rides the same editorEnabled boolean.
        m_placeholderLabel = lbl;
        // Build the Phase 8 informational warning rows so the test seams
        // have non-null targets to toggle visibility on. (m_attOnTxWarning
        // dropped in v0.3.2 cleanup; ATT-on-TX UI lands with PureSignal in
        // Phase 3M-4 — see CHANGELOG ATT-on-TX entry.)
        buildPhase8WarningRows(m_noPaSupportBanner, m_ganymedeWarning,
                               this, contentLayout());
        // The calibration panel, so applyCapabilityVisibility() and
        // calibrationPanelForTest() have a target in the model-less path.
        buildCalibrationPanel();
        // D4 test seam: create m_bypassPaSettingsCheck so
        // applyCapabilityVisibility() / bypassPaSettingsCheckForTest() have a
        // non-null target in the model-less path.  Defaults hidden (standard board).
        m_bypassPaSettingsCheck = new QCheckBox(
            QStringLiteral("Bypass ANAN PA Settings"), this);
        m_bypassPaSettingsCheck->setProperty("nereusSetupId", "pa.gain.bypassPaSettings");
        m_bypassPaSettingsCheck->setVisible(false);
        return;
    }
    m_paProfileManager = model->paProfileManager();
    m_connectedModel = model->hardwareProfile().model;

    // ── Top toolbar row: combo + lifecycle buttons ───────────────────────
    // From Thetis comboPAProfile + btnNewPAProfile / btnCopyPAProfile /
    // btnDeletePAProfile / btnResetPAProfile [v2.10.3.13].
    //
    // Per STYLEGUIDE.md layout polish: the combo stretches (factor 1) so it
    // fills the page width; the 4 lifecycle buttons get matched fixed widths
    // (90 px) so they line up cleanly regardless of label length.
    //
    // D25: the buttons go under the combo when the window is too narrow for
    // the row.
    auto* toolbar = new SetupFit::FitRow;
    toolbar->setObjectName(QStringLiteral("paGainToolbar"));
    toolbar->setSpacing(6);
    auto* lifecycleButtons = new QHBoxLayout;
    lifecycleButtons->setSpacing(6);

    m_profileCombo = new QComboBox(this);
    m_profileCombo->setMinimumWidth(220);
    // R-R3-49: plain words (it named the audio-volume scalar).
    m_profileCombo->setToolTip(QStringLiteral(
        "Active PA gain profile. Its per-band PA gain keeps the drive right for "
        "this radio's power amplifier, so a high-gain amplifier is not overdriven."));
    m_profileCombo->setAccessibleName(QStringLiteral("PA profile"));
    // R-IOS-18: the Setup description's ids for the profile row.
    m_profileCombo->setProperty("nereusSetupId", "pa.gain.profile");
    toolbar->addWidget(m_profileCombo, 1);

    constexpr int kLifecycleButtonWidth = 110;  // wide enough for "Reset Defaults"
    // New, Copy and Delete are narrower, so that the five buttons fit the page
    // in an 820 px Setup window.
    constexpr int kShortLifecycleButtonWidth = 80;

    m_btnNew = new QPushButton(QStringLiteral("New"), this);
    m_btnNew->setMinimumWidth(kShortLifecycleButtonWidth);
    m_btnNew->setProperty("nereusSetupId", "pa.gain.new");
    m_btnNew->setToolTip(QStringLiteral(
        "Create a new empty profile seeded from the connected radio's "
        "factory PA gain row."));
    lifecycleButtons->addWidget(m_btnNew);

    m_btnCopy = new QPushButton(QStringLiteral("Copy"), this);
    m_btnCopy->setMinimumWidth(kShortLifecycleButtonWidth);
    m_btnCopy->setProperty("nereusSetupId", "pa.gain.copy");
    m_btnCopy->setToolTip(QStringLiteral(
        "Duplicate the active profile under a new name."));
    lifecycleButtons->addWidget(m_btnCopy);

    m_btnCopyBands = new QPushButton(tr("Copy Bands…"), this);
    m_btnCopyBands->setMinimumWidth(kLifecycleButtonWidth);
    m_btnCopyBands->setToolTip(tr(
        "Copy chosen bands' rows (gain, drive-step adjusts, max power) from "
        "another profile into the active profile, for example to merge "
        "calibration profiles."));
    lifecycleButtons->addWidget(m_btnCopyBands);

    m_btnDelete = new QPushButton(QStringLiteral("Delete"), this);
    m_btnDelete->setMinimumWidth(kShortLifecycleButtonWidth);
    m_btnDelete->setProperty("nereusSetupId", "pa.gain.delete");
    m_btnDelete->setToolTip(QStringLiteral(
        "Delete the active profile.  The last remaining profile cannot be "
        "deleted."));
    lifecycleButtons->addWidget(m_btnDelete);

    m_btnReset = new QPushButton(QStringLiteral("Reset Defaults"), this);
    m_btnReset->setMinimumWidth(kLifecycleButtonWidth);
    m_btnReset->setProperty("nereusSetupId", "pa.gain.reset");
    m_btnReset->setToolTip(QStringLiteral(
        "Re-seed the active profile from the canonical factory PA gain row "
        "for its model.  Drive-step adjusts and max-power columns are "
        "cleared."));
    lifecycleButtons->addWidget(m_btnReset);
    toolbar->addLayout(lifecycleButtons);

    contentLayout()->insertLayout(contentLayout()->count() - 1, toolbar);

    // ── Warning row: icon + label + chkPANewCal ──────────────────────────
    // From Thetis pbPAProfileWarning + lblPAProfileWarning + chkPANewCal
    // [v2.10.3.13].  Visible only when the active profile diverges from
    // canonical factory values.
    auto* warningRow = new QHBoxLayout;
    warningRow->setSpacing(6);

    m_warningIcon = new QLabel(this);
    m_warningIcon->setObjectName(QStringLiteral("paProfileWarningIcon"));
    m_warningIcon->setPixmap(style()->standardIcon(QStyle::SP_MessageBoxWarning)
                                 .pixmap(20, 20));
    m_warningIcon->setVisible(false);
    warningRow->addWidget(m_warningIcon);

    // NereusSDR-spin: m_warningLabel is repurposed as a per-band gain divergence
    // indicator. Thetis lblPAProfileWarning ships verbatim 5-line red text
    // describing TX-Profile / PA-Profile recovery linkage
    // (setup.designer.cs:47487-47499 [v2.10.3.13]) which is a 3M-4 PureSignal
    // follow-up.
    m_warningLabel = new QLabel(QStringLiteral(
        "PA profile has been modified from factory defaults."), this);
    // Per STYLEGUIDE.md: divergence indicator uses the amber-warning palette
    // shade. Style::kAmberWarn is the canonical "approaching limit" color
    // already used by gauges (gauge yellow zone) and the AGC/SWR warning UI.
    m_warningLabel->setStyleSheet(QStringLiteral(
        "QLabel { color: %1; font-style: italic; }").arg(Style::kAmberWarn));
    m_warningLabel->setVisible(false);
    warningRow->addWidget(m_warningLabel, 1);

    m_newCalCheck = new QCheckBox(QStringLiteral("New Cal"), this);
    // From Thetis chkPANewCal at setup.designer.cs:47417 [v2.10.3.13] —
    // a "new calibration" mode marker. Per feedback_no_cites_in_user_strings,
    // the user-visible tooltip stays plain English; the upstream cite is
    // kept in this source comment.
    m_newCalCheck->setToolTip(QStringLiteral(
        "New-calibration mode marker. Nothing in this app acts on it; "
        "it is kept for parity only."));
    // From Thetis chkPANewCal Visible=false default at setup.designer.cs:47417
    // [v2.10.3.13]; Thetis Ctrl+Alt+A keyhandler (setup.cs:12490-12498) unhides
    // it. NereusSDR has no live behaviour wired to NewCal mode (deferred to
    // 3M-4 PureSignal calibration overhaul); hide by default to avoid shipping
    // an inert toggle.
    m_newCalCheck->setVisible(false);
    warningRow->addWidget(m_newCalCheck);

    contentLayout()->insertLayout(contentLayout()->count() - 1, warningRow);

    // ── Main grid: PA Gain by Band (dB) ──────────────────────────────────
    // One row per band x (band label + gain + 9 adjusts + max-power + use-max)
    m_gainByBandGroup = new QGroupBox(QStringLiteral("PA Gain by Band (dB)"), this);
    m_gainByBandGroup->setProperty("nereusSetupId", "pa.gain.table");
    auto* gainGroup = m_gainByBandGroup;
    auto* grid = new QGridLayout(gainGroup);
    grid->setHorizontalSpacing(4);
    grid->setVerticalSpacing(2);

    // Header row.  From Thetis grpGainByBandPA layout (setup.designer.cs:
    // 47420-47525 [v2.10.3.13]) — labels are NereusSDR-original (Thetis
    // pre-renders headers via lblDriveHeader + per-step lblPAAdjustNN labels;
    // we use a plain QGridLayout header row).
    //
    // Per STYLEGUIDE.md layout polish: header labels are center-aligned so
    // they line up with the spinboxes below (which render numeric content
    // right-aligned by default but are visually centered within their fixed
    // column width).
    constexpr int row = 0;
    auto* hdrBand = new QLabel(QStringLiteral("Band"), gainGroup);
    auto* hdrGain = new QLabel(QStringLiteral("Gain (dB)"), gainGroup);
    hdrGain->setAlignment(Qt::AlignCenter);
    grid->addWidget(hdrBand, row, kColBand);
    grid->addWidget(hdrGain, row, kColGain);
    for (int step = 0; step < kColAdjustCount; ++step) {
        const int drivePct = (step + 1) * 10;
        auto* lbl = new QLabel(QStringLiteral("%1%").arg(drivePct), gainGroup);
        lbl->setAlignment(Qt::AlignCenter);
        grid->addWidget(lbl, row, kAdjustColumnFirst + step);
    }
    auto* hdrMax = new QLabel(QStringLiteral("Max W"), gainGroup);
    hdrMax->setAlignment(Qt::AlignCenter);
    auto* hdrUse = new QLabel(QStringLiteral("Use Max"), gainGroup);
    hdrUse->setAlignment(Qt::AlignCenter);
    grid->addWidget(hdrMax, row, kColMaxPower);
    grid->addWidget(hdrUse, row, kColUseMaxPower);

    // NereusSDR-spin: the per-band columns expand chkUsePowerOnDrvTunPA +
    // nudMaxPowerForBandPA which Thetis renders as a single shared row pivoting
    // on _adjustingBand (setup.cs:24142-24173 + setup.designer.cs:47515-47568
    // [v2.10.3.13]). Step + decimals matched to Thetis precision.
    //
    // Per-band rows: 160 m to 6 m, GEN and WWV. A transverter's row is built
    // when it is first shown (setTransverterRows).
    // From Thetis nud160M..nudVHF13 setup.designer.cs:47386-47525 [v2.10.3.13].
    m_gainGrid = grid;
    for (int n = 0; n < PaProfile::kFirstTransverterRow; ++n) {
        const Band band = PaProfile::bandForRow(n);
        if (isPaEditableBand(band)) {
            buildBandRow(n, bandLabel(band));
        }
    }

    // D25: the bands by thirteen columns of fixed-width boxes cannot
    // fit the Settings window, so the table scrolls sideways inside its own
    // frame (the page itself never does).
    auto* gainFrame = new SetupFit::SidewaysFrame(this);
    gainFrame->setObjectName(QStringLiteral("paGainTableFrame"));
    gainFrame->setWidget(gainGroup);
    m_gainFrame = gainFrame;
    contentLayout()->insertWidget(contentLayout()->count() - 1, gainFrame);

    // ── Bottom: PA gain calibration panel ─────────────────────────────────
    // Replaces Thetis's chkAutoPACalibrate panel (setup.designer.cs:
    // 49084-49299 [v2.10.3.15]); the run itself is the Core's
    // PaGainCalibrationService.
    buildCalibrationPanel();
    connect(model, &RadioModel::paGainCalStateChanged,
            this, &PaGainByBandPage::refreshCalUi);
    connect(model, &RadioModel::paGainCalibrationAvailabilityChanged,
            this, &PaGainByBandPage::refreshCalUi);
    connect(model, &RadioModel::connectionStateChanged,
            this, &PaGainByBandPage::refreshCalUi);
    connect(model, &RadioModel::paGainCalibrationRefused, this,
            [this](const QString& reason) {
                m_calMessage = reason;
                refreshCalUi();
            });

    // ── chkBypassANANPASettings (D4: ANAN-G2E port) ──────────────────────
    // From Thetis setup.cs:19921 [v2.10.3.15] //N1GP G2E added:
    //   chkBypassANANPASettings.Visible = true;  (in ANAN_G2E case)
    // Thetis tooltip: "BP PA" (setup.designer.cs:49245 [v2.10.3.15]).
    // Shown only when BoardCapabilities::showsBypassPaSettingsUi is true;
    // defaults hidden (false) here, shown by applyCapabilityVisibility().
    m_bypassPaSettingsCheck = new QCheckBox(
        QStringLiteral("Bypass ANAN PA Settings"), this);
    m_bypassPaSettingsCheck->setProperty("nereusSetupId", "pa.gain.bypassPaSettings");
    m_bypassPaSettingsCheck->setToolTip(QStringLiteral(
        "Bypass the board-specific PA calibration table (BP PA). "
        "When checked, the generic Hermes gain row is used instead "
        "of the ANAN-G2E factory row. Useful when PA gain for this "
        "radio is not calibrated."));
    m_bypassPaSettingsCheck->setVisible(false);  // hidden until applyCapabilityVisibility
    contentLayout()->insertWidget(contentLayout()->count() - 1,
                                   m_bypassPaSettingsCheck);

    // ── Wire profile-management buttons + combo ──────────────────────────
    connect(m_profileCombo, &QComboBox::currentTextChanged,
            this, &PaGainByBandPage::onProfileSelected);
    connect(m_btnNew,    &QPushButton::clicked, this, &PaGainByBandPage::onNewProfile);
    connect(m_btnCopy,   &QPushButton::clicked, this, &PaGainByBandPage::onCopyProfile);
    connect(m_btnDelete, &QPushButton::clicked, this, &PaGainByBandPage::onDeleteProfile);
    connect(m_btnReset,  &QPushButton::clicked, this, &PaGainByBandPage::onResetDefaults);
    connect(m_btnCopyBands, &QPushButton::clicked, this, &PaGainByBandPage::onCopyBands);

    // Subscribe to PaProfileManager publishes so external mutations
    // refresh the combo.
    connect(m_paProfileManager, &PaProfileManager::profileListChanged,
            this, &PaGainByBandPage::rebuildProfileCombo);
    connect(m_paProfileManager, &PaProfileManager::activeProfileChanged,
            this, [this](const QString& name) {
                // #202 deep-fix: rebuild the combo whenever the active
                // profile changes so the Bypass-mode special case can take
                // effect (when active == "Bypass", combo shows only
                // Bypass per Thetis setup.cs:23335-23339 [v2.10.3.13]).
                rebuildProfileCombo();
                if (m_profileCombo && m_profileCombo->currentText() != name) {
                    QSignalBlocker blocker(m_profileCombo);
                    m_profileCombo->setCurrentText(name);
                }
                if (const PaProfile* p = m_paProfileManager->profileByName(name)) {
                    loadProfileIntoUi(*p);
                }
            });

    // ── chkBypassANANPASettings ↔ TransmitModel::paSettingsBypass (D4) ───
    // From Thetis setup.cs:19921 [v2.10.3.15] //N1GP G2E added.
    // Thetis has no CheckedChanged handler; NereusSDR wires the checkbox
    // state to TransmitModel::paSettingsBypass for persistence.
    TransmitModel& tx = model->transmitModel();
    if (m_bypassPaSettingsCheck) {
        m_bypassPaSettingsCheck->setChecked(tx.paSettingsBypass());
        connect(m_bypassPaSettingsCheck, &QCheckBox::toggled,
                &tx, &TransmitModel::setPaSettingsBypass);
        connect(&tx, &TransmitModel::paSettingsBypassChanged,
                m_bypassPaSettingsCheck, [this](bool bypass) {
                    QSignalBlocker b(m_bypassPaSettingsCheck);
                    m_bypassPaSettingsCheck->setChecked(bypass);
                });
    }

    // ── NereusSDR-original: per-SKU informational warning labels ─────────────
    //
    // 3 labels with no Thetis equivalent. Driven by BoardCapabilities
    // (NereusSDR-spin collapse of comboRadioModel_SelectedIndexChanged
    // setup.cs:19812-20310 [v2.10.3.13]). Visibility toggled by
    // applyCapabilityVisibility(...).
    //
    // - m_noPaSupportBanner   shown when !caps.hasPaProfile
    // - m_ganymedeWarning     shown when caps.canDriveGanymede
    //
    // (m_attOnTxWarning was originally part of this block but was dropped in
    //  v0.3.2 cleanup — see CHANGELOG ATT-on-TX entry. The ATT-on-TX UI lands
    //  with PureSignal in Phase 3M-4.)
    //
    // All labels are constructed visible by default for the safest first-paint;
    // applyCapabilityVisibility() resolves the actual state once a radio
    // connects. Plain QLabel (not buildPlaceholderLabel) so the warning copy
    // renders in the normal-state font, distinct from the disabled-italic
    // placeholder bodies elsewhere.

    // Per STYLEGUIDE.md and StyleConstants.h conventions.
    // Banner colors: warning (amber) / info (cyan-blue) — see helpers above.
    m_noPaSupportBanner = new QLabel(QStringLiteral(
        "This radio does not support per-band PA gain calibration.\n"
        "PA gain by band is unavailable for the connected board class."), this);
    m_noPaSupportBanner->setStyleSheet(bannerWarningStyle());
    m_noPaSupportBanner->setWordWrap(true);
    m_noPaSupportBanner->setVisible(true);  // safest default: shown until caps prove PA support
    contentLayout()->insertWidget(contentLayout()->count() - 1, m_noPaSupportBanner);

    m_ganymedeWarning = new QLabel(QStringLiteral(
        "NereusSDR has no settings for the ANAN Ganymede 500 W amplifier. "
        "The PA Gain table below applies to the radio's internal PA."), this);
    m_ganymedeWarning->setStyleSheet(bannerInfoStyle());
    m_ganymedeWarning->setWordWrap(true);
    m_ganymedeWarning->setVisible(false);
    contentLayout()->insertWidget(contentLayout()->count() - 1, m_ganymedeWarning);

    // Initial population.
    rebuildProfileCombo();
    if (const PaProfile* active = m_paProfileManager->activeProfile()) {
        loadProfileIntoUi(*active);
    }

    // The transverter rows follow the radio's table.
    TransverterTable* const table = &model->transverterTable();
    const auto showTransverters = [this, table]() { showTransvertersInUse(*table); };
    connect(table, &TransverterTable::slotChanged, this, showTransverters);
    connect(table, &TransverterTable::slotRemoved, this, showTransverters);
    showTransverters();

    // R-R3-46 / R-R3-49 (remote-window parity Task 6): a profile's values
    // saved elsewhere (another window, the Core, or the Core handing back
    // its own after a refused change) reach the editor.
    m_liveRadio = model;
    connect(m_paProfileManager, &PaProfileManager::profileDataChanged,
            this, &PaGainByBandPage::showSavedProfile);
    // Saved in this process by something other than this page: a calibration,
    // or another device's edit this Core took.
    connect(m_paProfileManager, &PaProfileManager::profileSaved, this,
            [this](const QString& name) {
                if (!m_savingOwnEdit && name == m_paProfileManager->activeProfileName()) {
                    showSavedProfile();
                }
            });
    // In a remote window the editor starts closed until SetupDialog pushes
    // the version 6 gate.
    if (!model->ownsLocalDsp()) {
        setTransmitSettingsPermittedAt(6, false, QString());
    }

    // R-R3-49: Thetis's on-the-air lock. isCoreOnAir follows the Core's MOX,
    // TUNE and two-tone in a local and a remote window alike.
    connect(model, &RadioModel::coreOnAirChanged, this,
            [this](bool onAir) { applyOnAirState(onAir); });
    // JJ's ruling (holder only, both ways): the transmitting band opens
    // only while this window's device holds transmit, so the lock follows
    // the holder too.
    connect(model, &RadioModel::transmitHolderChanged, this,
            [this]() { applyPaSettingsGate(); });
    // The open row is the Core's transmit band (paOnAirBandIndex), which
    // holds while keyed: Thetis OnTXBandChanged (setup.cs:23835-23839
    // [v2.10.3.15]) moves _adjustingBand only from the TXBand setter, and
    // that returns while MOX.
    //   lblTXattBand.Text = newBand.ToString(); //[2.3.10.6]MW0LGE added (also in ATTOnTX)
    // A local window follows its own transmit band. A remote window takes
    // the Core's held band from the paTransmitBand property, which also
    // raises transmitBandChanged. The slice followers below serve only a
    // remote window on an older Core that does not send paTransmitBand; its
    // row then follows the window's own transmit slice as before.
    connect(model, &RadioModel::transmitBandChanged, this,
            [this]() { refreshOnAirBand(); });
    const auto followSlice = [this](SliceModel* slice) {
        if (!slice) {
            return;
        }
        connect(slice, &SliceModel::bandChanged, this, [this](Band) { refreshOnAirBand(); });
        connect(slice, &SliceModel::txSliceChanged, this,
                [this](bool) { refreshOnAirBand(); });
    };
    for (SliceModel* slice : model->slices()) {
        followSlice(slice);
    }
    connect(model, &RadioModel::sliceAdded, this, [this, followSlice](int index) {
        if (RadioModel* const radio = this->model()) {
            followSlice(radio->slices().value(index, nullptr));
        }
        refreshOnAirBand();
    });
    if (model->isCoreOnAir()) {
        applyOnAirState(true);
    }
}

// Max W and Use Max are in neither list below: no gate may enable them.
void PaGainByBandPage::buildBandRow(int row, const QString& name)
{
    const Band band = PaProfile::bandForRow(row);
    const int gridRow = tableRowFor(row);
    QGridLayout* const grid = m_gainGrid;
    QGroupBox* const gainGroup = m_gainByBandGroup;

    // Band label. Fixed width so the column edge is consistent across
    // all the rows (per STYLEGUIDE.md layout polish).
    auto* bandLbl = new QLabel(name, gainGroup);
    bandLbl->setFixedWidth(kBandLabelWidth);
    grid->addWidget(bandLbl, gridRow, kColBand);
    m_bandLabels[row] = bandLbl;

    // Per-band gain spinbox (38.8..100 dB, 0.1 step, 1 decimal).
    // Issue #199: Thetis hard-clamps the minimum at 38.8 across all 25
    // PA-gain spinboxes (11 HF nud<Band>M + 14 nudVHF<n>) — values below
    // 38.8 saturate computeAudioVolume's drive byte at 1.0 with no
    // further effect on RF output (funsutton field report on ANAN-10E:
    // 30.8 produced same RF as 38.8 on 80m).
    // From Thetis setup.designer.cs:48537-48546 [v2.10.3.13] — nudVHF1
    // (`Maximum = 100`, `Minimum = 38.8`) and 24 sibling sites match.
    m_gainSpins[row] = buildSpin(38.8, 100.0, 0.1, 1, gainGroup);
    m_gainSpins[row]->setFixedWidth(kGainSpinWidth);
    grid->addWidget(m_gainSpins[row], gridRow, kColGain);
    wireGainSpin(m_gainSpins[row], band);

    // Per-band drive-step adjust matrix — NereusSDR-spin densification.
    // From Thetis panelAdjustGain [v2.10.3.13] (Thetis ships only the
    // row for the currently-selected band; NereusSDR exposes every row's
    // cells so the user does not have to scrub through bands to see
    // their full per-step compensation table).
    for (int step = 0; step < kColAdjustCount; ++step) {
        auto* spin = buildSpin(-10.0, 10.0, 0.1, 1, gainGroup);
        spin->setFixedWidth(kAdjustSpinWidth);
        m_adjustSpins[row][step] = spin;
        grid->addWidget(spin, gridRow, kAdjustColumnFirst + step);
        wireAdjustSpin(spin, band, step);
    }

    // Per-band max-power column.
    // From Thetis nudMaxPowerForBandPA + chkUsePowerOnDrvTunPA [v2.10.3.13].
    // 0..1500 W range, 0.1 W single-step (Thetis nudMaxPowerForBandPA.TinyStep=true),
    // 1 decimal (Thetis DecimalPlaces=1, setup.designer.cs:47541 [v2.10.3.13]).
    m_maxPowerSpins[row] = buildSpin(0.0, 1500.0, 0.1, 1, gainGroup);
    m_maxPowerSpins[row]->setFixedWidth(kMaxPowerSpinWidth);
    grid->addWidget(m_maxPowerSpins[row], gridRow, kColMaxPower);
    wireMaxPowerSpin(m_maxPowerSpins[row], band);

    m_useMaxPowerChecks[row] = new QCheckBox(gainGroup);
    grid->addWidget(m_useMaxPowerChecks[row], gridRow, kColUseMaxPower);
    wireUseMaxCheck(m_useMaxPowerChecks[row], band);

    setBandRowToolTips(row, name);
}

void PaGainByBandPage::setBandRowToolTips(int row, const QString& name)
{
    // R-R3-49: plain words (it named the audio-volume scalar and the
    // TX FIFO the scalar drives).
    m_gainSpins[row]->setToolTip(QStringLiteral(
        "PA gain for %1 in dB. The Core subtracts it from the power you "
        "ask for to set the drive.").arg(name));
    for (int step = 0; step < kColAdjustCount; ++step) {
        m_adjustSpins[row][step]->setToolTip(QStringLiteral(
            "Per-step adjust at %1% drive for %2.")  // R-R3-49: showed "10%%"
            .arg((step + 1) * 10).arg(name));
    }
    disableUnusedPowerCell(m_maxPowerSpins[row], QStringLiteral(
        "Max W does not limit power on %1. To set a limit, use the menu of the RF Power or "
        "Tune slider, or Setup > Transmit > Power.").arg(name));
    disableUnusedPowerCell(m_useMaxPowerChecks[row], QStringLiteral(
        "Use Max does not limit power on %1. To set a limit, use the menu of the RF Power or "
        "Tune slider, or Setup > Transmit > Power.").arg(name));
}

bool PaGainByBandPage::rowShowsValues(int row) const
{
    if (!m_gainSpins[row]) {
        return false;
    }
    const int slot = row - PaProfile::kFirstTransverterRow;
    return slot < 0 || m_transverterShowsValues[slot];
}

void PaGainByBandPage::showTransvertersInUse(const TransverterTable& table)
{
    QList<TransverterRow> rows;
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        const Transverter& transverter = table.slot(slot);
        if (transverter.used) {
            rows.append({slot, transverter.name,
                         transverter.txThrough == TransmitThrough::ReceiveOnly});
        }
    }
    setTransverterRows(rows);
}

void PaGainByBandPage::setTransverterRows(const QList<TransverterRow>& rows)
{
    if (!m_gainGrid) {
        return;  // no radio model: the page is a placeholder
    }
    const bool built = UnbuiltFeatures::isBuilt(UnbuiltFeature::Transverters);
    std::array<const TransverterRow*, kTransverterCount> bySlot{};
    for (const TransverterRow& entry : rows) {
        if (built && entry.slot >= 0 && entry.slot < kTransverterCount) {
            bySlot[entry.slot] = &entry;
        }
    }

    // Tab moves down the table in slot order, whichever row was built first.
    QWidget* tabAfter = m_useMaxPowerChecks[PaProfile::rowForBand(Band::WWV)];
    const int rowHeight = m_gainSpins[PaProfile::rowForBand(Band::WWV)]->sizeHint().height();
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        const int row = PaProfile::kFirstTransverterRow + slot;
        const TransverterRow* const entry = bySlot[slot];
        const bool showValues = entry && !entry->receiveOnly;
        m_transverterShowsValues[slot] = showValues;
        if (!entry && !m_bandLabels[row]) {
            continue;
        }
        const QString name = (entry && !entry->name.isEmpty())
            ? entry->name : bandLabel(PaProfile::bandForRow(row));
        if (!m_bandLabels[row]) {
            buildBandRow(row, name);
            for (QWidget* control : paBandControls(row)) {
                control->setEnabled(m_editorEnabled);
            }
            m_receiveOnlyLabels[row] = new QLabel(tr("receive only"), m_gainByBandGroup);
            m_receiveOnlyLabels[row]->setStyleSheet(
                QStringLiteral("QLabel { color: %1; }").arg(Style::kTextSecondary));
            // A receive-only row has no boxes to hold it to the others' height.
            m_bandLabels[row]->setFixedHeight(rowHeight);
            m_receiveOnlyLabels[row]->setFixedHeight(rowHeight);
            m_gainGrid->addWidget(m_receiveOnlyLabels[row], tableRowFor(row), kColGain,
                                  1, kColUseMaxPower - kColGain + 1);
        } else if (m_bandLabels[row]->text() != name) {
            m_bandLabels[row]->setText(name);
            // A lock holds the tooltips it covered: lift it, then
            // applyPaSettingsGate below lays it back.
            gateTransmitControls(paBandControls(row), true, QString());
            setBandRowToolTips(row, name);
        }
        m_bandLabels[row]->setVisible(entry != nullptr);
        m_receiveOnlyLabels[row]->setVisible(entry && entry->receiveOnly);
        // The unused power columns stay disabled and are outside the editor gate.
        m_maxPowerSpins[row]->setVisible(showValues);
        m_useMaxPowerChecks[row]->setVisible(showValues);
        for (QWidget* control : paBandControls(row)) {
            control->setVisible(showValues);
        }
        if (showValues) {
            QList<QWidget*> order{m_gainSpins[row]};
            for (QDoubleSpinBox* spin : m_adjustSpins[row]) {
                order << spin;
            }
            order << m_maxPowerSpins[row] << m_useMaxPowerChecks[row];
            for (QWidget* control : order) {
                QWidget::setTabOrder(tabAfter, control);
                tabAfter = control;
            }
        }
    }

    const PaProfile* const active = m_paProfileManager->activeProfile();
    if (active) {
        loadProfileIntoUi(*active);
    }
    applyPaSettingsGate();
    // The frame is as tall as the table, and does not follow it by itself.
    m_gainGrid->activate();
    m_gainFrame->updateGeometry();
}

QList<QWidget*> PaGainByBandPage::paSettingsControls() const
{
    QList<QWidget*> controls{m_profileCombo, m_btnNew, m_btnCopy, m_btnDelete, m_btnReset,
                             m_btnCopyBands, m_newCalCheck, m_bypassPaSettingsCheck};
    for (int n = 0; n < kPaBandCount; ++n) {
        controls << m_gainSpins[n];
        for (int step = 0; step < kDriveSteps; ++step) {
            controls << m_adjustSpins[n][step];
        }
    }
    return controls;
}

QList<QWidget*> PaGainByBandPage::paBandControls(int bandIndex) const
{
    QList<QWidget*> controls{m_gainSpins[bandIndex]};
    for (int step = 0; step < kDriveSteps; ++step) {
        controls << m_adjustSpins[bandIndex][step];
    }
    return controls;
}

// R-R3-49: what Thetis locks while the radio is on the air.
// From Thetis setup.cs:23826-23834 [v2.10.3.15] OnMoxChangeHandler:
//   PAProfileEnableControls(newMox);
//   if (newMox) enabledAllPAnuds(false); else enabledAllPAnuds(true);
//   //[2.3.10.6]MW0LGE added (also in ATTOnTX)  [original inline comment from
//   setup.cs:23838, OnTXBandChanged's TX attenuator label line, not ported]
// From Thetis setup.cs:23479-23496 [v2.10.3.15] PAProfileEnableControls:
//   //prevent profile switch during a tx
//   //user can only tweak the NUD's
//   comboPAProfile.Enabled = !tx; btnNewPAProfile.Enabled = !tx;
//   if (tx) { btnDeletePAProfile, btnResetPAProfile, btnCopyPAProfile
//             .Enabled = false; }
// From Thetis setup.cs:24169-24192 [v2.10.3.15] enabledAllPAnuds(false):
//   // ignore current band
//   if (b != _adjustingBand) c.Enabled = false;
// Thetis shows the adjust matrix, max power and use-max for _adjustingBand
// alone (panelAdjustGain, enabledPAAdjust), so under MOX only that band's
// values can change; NereusSDR shows every band's row and locks the others.
// New Cal and the G2E's bypass box are not in Thetis's lock.
QList<QWidget*> PaGainByBandPage::onAirLockedControls() const
{
    if (!m_onAir) {
        return {};
    }
    // Copy Bands writes rows of other bands, as Reset does.
    QList<QWidget*> controls{m_profileCombo, m_btnNew, m_btnCopy, m_btnDelete, m_btnReset,
                             m_btnCopyBands};
    for (int n = 0; n < kPaBandCount; ++n) {
        if (n != m_onAirBandIndex) {
            controls << paBandControls(n);
        }
    }
    return controls;
}

void PaGainByBandPage::applyOnAirState(bool onAir)
{
    if (onAir == m_onAir) {
        return;
    }
    m_onAir = onAir;
    m_onAirBandIndex = currentOnAirBandIndex();
    applyPaSettingsGate();
}

int PaGainByBandPage::currentOnAirBandIndex()
{
    // Thetis _adjustingBand, read where the Core's own refusals read it.
    // From Thetis setup.cs:23836-23852 [v2.10.3.15] OnTXBandChanged / setAdjustingBand:
    //   lblTXattBand.Text = newBand.ToString(); //[2.3.10.6]MW0LGE added (also in ATTOnTX)
    //   _adjustingBand = Band.FIRST; // MW0LGE_[2.9.0.7] reset
    RadioModel* const radio = model();
    return (m_onAir && radio) ? radio->paOnAirBandIndex() : -1;
}

void PaGainByBandPage::refreshOnAirBand()
{
    const int band = currentOnAirBandIndex();
    if (band == m_onAirBandIndex) {
        return;
    }
    m_onAirBandIndex = band;
    applyPaSettingsGate();
}

void PaGainByBandPage::applyPaSettingsGate()
{
    const QList<QWidget*> all = paSettingsControls();
    if (!m_paSettingsPermitted) {
        gateTransmitControls(all, false, m_paSettingsReason);
        return;
    }
    // A running calibration writes its own profile copy.
    if (m_calRunActive) {
        gateTransmitControls(all, false,
                             tr("Locked while the PA gain calibration runs."));
        return;
    }
    const QList<QWidget*> locked = onAirLockedControls();
    // JJ's ruling: on the air only the device that holds transmit changes
    // the transmitting band's values; this window too, when another device
    // holds it (RadioModel::paOnAirEditRefusal gives the Core's refusal).
    QList<QWidget*> holderOnly;
    if (m_onAir && m_onAirBandIndex >= 0 && !holdsTransmitHere()) {
        holderOnly = paBandControls(m_onAirBandIndex);
    }
    QList<QWidget*> open;
    for (QWidget* control : all) {
        if (!locked.contains(control) && !holderOnly.contains(control)) {
            open << control;
        }
    }
    gateTransmitControls(open, true, QString());
    gateTransmitControls(locked, false, RadioModel::paOnAirLockedReason());
    gateTransmitControls(holderOnly, false, RadioModel::paHolderOnlyReason());
}

bool PaGainByBandPage::holdsTransmitHere()
{
    const RadioModel* const radio = model();
    return radio != nullptr && radio->holdsTransmitHere();
}

void PaGainByBandPage::setTransmitSettingsPermittedAt(int version, bool permitted,
                                                      const QString& reason)
{
    if (version != 6) {
        return;
    }
    m_paSettingsPermitted = permitted;
    m_paSettingsReason = reason.isEmpty() ? IStationLink::transmitSettingsUnavailableReason()
                                          : reason;
    applyPaSettingsGate();
}

// ── Phase 8 of #167: per-SKU visibility wiring ────────────────────────────────
//
// applyCapabilityVisibility — collapses the per-SKU visibility decisions for
// the live editor surface (Phase 6+7) and the four informational warning
// rows. When caps.hasPaProfile=false, the entire editor is disabled (combo,
// buttons, spinbox grid, adjust matrix) and the no-PA-support banner is
// shown. Other warnings layer independently on top. The max-power columns
// are disabled on every radio.
//
// From Thetis comboRadioModel_SelectedIndexChanged (setup.cs:19812-20310
// [v2.10.3.13+501e3f51]) — per-SKU PA tab visibility. Thetis swaps dozens
// of controls (chkApolloPresent / chkAlexPresent / labelATTOnTX /
// chkAutoPACalibrate / etc.) per HPSDRModel; NereusSDR collapses those
// decisions into BoardCapabilities flags and surfaces the equivalent
// per-page visibility decisions here.
void PaGainByBandPage::applyCapabilityVisibility(const BoardCapabilities& caps)
{
    // ── Editor surface enable gate ──────────────────────────────────────
    // Phase 6+7 ships the live editor (combo + 4 lifecycle buttons + 14
    // gain spinboxes + 14×9 adjust matrix). When
    // !caps.hasPaProfile, every editor control is disabled to prevent
    // editing a profile that has no underlying PA hardware. In the
    // model-less path (test fixture / headless preview) the live editor
    // isn't built; m_placeholderLabel rides the same editorEnabled flag
    // so test seams can verify the toggle behavior.
    const bool editorEnabled = caps.hasPaProfile;
    m_editorEnabled = editorEnabled;

    // R-R3-46 (parity Task 6): the capability decides each control's own
    // enabled state; the transmit gates are laid over it again below.
    gateTransmitControls(paSettingsControls(), true, QString());

    if (m_profileCombo)        { m_profileCombo->setEnabled(editorEnabled); }
    if (m_btnNew)              { m_btnNew->setEnabled(editorEnabled); }
    if (m_btnCopy)             { m_btnCopy->setEnabled(editorEnabled); }
    if (m_btnDelete)           { m_btnDelete->setEnabled(editorEnabled); }
    if (m_btnReset)            { m_btnReset->setEnabled(editorEnabled); }
    if (m_btnCopyBands)        { m_btnCopyBands->setEnabled(editorEnabled); }
    if (m_newCalCheck)         { m_newCalCheck->setEnabled(editorEnabled); }
    // Model-less proxy: placeholder rides the same gate as the live editor.
    if (m_placeholderLabel)    { m_placeholderLabel->setEnabled(editorEnabled); }

    for (int n = 0; n < kPaBandCount; ++n) {
        if (m_gainSpins[n])        { m_gainSpins[n]->setEnabled(editorEnabled); }
        for (int step = 0; step < kDriveSteps; ++step) {
            if (m_adjustSpins[n][step]) {
                m_adjustSpins[n][step]->setEnabled(editorEnabled);
            }
        }
    }

    // ── No-PA-support banner ────────────────────────────────────────────
    // Shown when caps.hasPaProfile=false. Atlas / RX-only kits / RedPitaya
    // hit this branch.
    if (m_noPaSupportBanner) {
        m_noPaSupportBanner->setVisible(!caps.hasPaProfile);
    }

    // ── Ganymede 500W PA follow-up ──────────────────────────────────────
    // Andromeda console only. From Thetis Andromeda/Andromeda.cs:914-920
    // [v2.10.3.13] — the Ganymede-specific PA tab is a separate UI surface
    // queued as a follow-up to this hotfix.
    if (m_ganymedeWarning) {
        m_ganymedeWarning->setVisible(caps.canDriveGanymede);
    }

    // From Thetis setup.cs:19920 [v2.10.3.15] //N1GP G2E added:
    //   chkAutoPACalibrate.Visible = false;  (in ANAN_G2E case)
    // G2E sets allowsAutoPaCalibrate=false; all other boards default true.
    // NereusSDR disables the panel with the reason instead of hiding it.
    m_calBoardAllows = caps.allowsAutoPaCalibrate && caps.hasPaProfile;
    refreshCalUi();

    // ── Bypass ANAN PA Settings checkbox visibility (D4) ────────────────
    // From Thetis setup.cs:19921 [v2.10.3.15] //N1GP G2E added:
    //   chkBypassANANPASettings.Visible = true;  (in ANAN_G2E case)
    // G2E sets showsBypassPaSettingsUi=true; all other boards default false.
    if (m_bypassPaSettingsCheck) {
        m_bypassPaSettingsCheck->setVisible(caps.showsBypassPaSettingsUi);
    }

    // ── ATT-on-TX informational row ─────────────────────────────────────
    // Dropped in v0.3.2 cleanup. The ATT-on-TX safety subsystem is scaffolded
    // for Phase 3M-4 PureSignal but has no observable behaviour in v0.3.2;
    // the user-facing UI surface lands with PureSignal in 3M-4.
    // (Field caps.hasStepAttenuatorCal is still consulted by other components.)

    applyPaSettingsGate();
}

#ifdef NEREUS_BUILD_TESTS
// Phase 8 (#167) test seams.
//
// isPaEditorEnabledForTest: returns whether the editor surface is enabled.
// Live editor mode: m_profileCombo is the canonical proxy (toggled in
// lockstep with every other editor control via the editorEnabled boolean).
// Model-less mode (test fixture / headless preview): m_placeholderLabel
// rides the same gate. Tests that construct PaGainByBandPage(nullptr) hit
// the model-less path so this fallback ensures isPaEditorEnabledForTest()
// reports the correct enable state regardless of construction mode.
bool PaGainByBandPage::isPaEditorEnabledForTest() const
{
    if (m_profileCombo) {
        return m_profileCombo->isEnabled();
    }
    if (m_placeholderLabel) {
        return m_placeholderLabel->isEnabled();
    }
    return false;
}

bool PaGainByBandPage::isNoPaSupportBannerVisibleForTest() const
{
    // isVisibleTo(this) checks the visibility relative to the ancestor
    // chain rooted at `this` so we don't false-negative when the page
    // is itself hidden (which happens during construction before Setup
    // is shown).
    return m_noPaSupportBanner && m_noPaSupportBanner->isVisibleTo(this);
}

bool PaGainByBandPage::isGanymedeWarningVisibleForTest() const
{
    return m_ganymedeWarning && m_ganymedeWarning->isVisibleTo(this);
}
#endif

// ── Combo + profile-load plumbing ────────────────────────────────────────────

void PaGainByBandPage::rebuildProfileCombo()
{
    if (!m_profileCombo || !m_paProfileManager) { return; }

    QSignalBlocker blocker(m_profileCombo);

    const QString prevActive = m_paProfileManager->activeProfileName();
    resetItemsBeforeRowChange(m_profileCombo);
    m_profileCombo->clear();
    // #202 deep-fix: filter to `Default - <connectedModel>` + every
    // user-customised profile (hide all other `Default - *`).  Mirrors
    // Thetis setup.cs:23341-23344 [v2.10.3.13].  Bypass-mode special case
    // (when prevActive == "Bypass", show only "Bypass") is handled inside
    // userVisibleProfileNames per setup.cs:23335-23339 [v2.10.3.13].
    const QStringList names =
        m_paProfileManager->userVisibleProfileNames(m_connectedModel,
                                                     prevActive);
    for (const QString& n : names) {
        m_profileCombo->addItem(n);
    }
    if (!prevActive.isEmpty() && names.contains(prevActive)) {
        m_profileCombo->setCurrentText(prevActive);
    }
}

void PaGainByBandPage::showSavedProfile()
{
    if (const PaProfile* active = m_paProfileManager->activeProfile()) {
        loadProfileIntoUi(*active, /*keepTyped=*/true);
    }
}

void PaGainByBandPage::saveOwnEdit(const QString& name, const PaProfile& profile)
{
    const QScopedValueRollback<bool> own(m_savingOwnEdit, true);
    m_paProfileManager->saveProfile(name, profile);
}

void PaGainByBandPage::loadProfileIntoUi(const PaProfile& profile, bool keepTyped)
{
    m_updatingFromProfile = true;
    m_typedCellBehind = false;
    const auto show = [this, keepTyped](QDoubleSpinBox* spin, double value) {
        if (keepTyped && isBeingTyped(spin)) {
            m_typedCellBehind = true;
            return;
        }
        if (std::abs(spin->value() - value) >= 0.05) {  // one decimal shown
            spin->setValue(value);
        }
    };

    for (int n = 0; n < kPaBandCount; ++n) {
        const Band band = PaProfile::bandForRow(n);
        if (m_gainSpins[n]) {
            show(m_gainSpins[n], profile.getGainForBand(band, /*driveValue=*/-1));
        }
        for (int step = 0; step < kColAdjustCount; ++step) {
            if (m_adjustSpins[n][step]) {
                show(m_adjustSpins[n][step], profile.getAdjust(band, step));
            }
        }
        if (m_maxPowerSpins[n]) {
            show(m_maxPowerSpins[n], profile.getMaxPower(band));
        }
        if (m_useMaxPowerChecks[n]) {
            m_useMaxPowerChecks[n]->setChecked(profile.getMaxPowerUse(band));
        }
    }

    m_updatingFromProfile = false;

    // Mirrors Thetis updatePAControls at setup.cs:22884-22905 [v2.10.3.13]:
    // group title rewrites to "<profile> - PA Gain By Band (dB)" so the user
    // sees which profile's values they're editing.
    if (m_gainByBandGroup) {
        m_gainByBandGroup->setTitle(
            tr("%1: PA Gain By Band (dB)").arg(profile.name()));
    }

    warnIfProfileDiverged();
}

void PaGainByBandPage::warnIfProfileDiverged()
{
    if (!m_warningIcon || !m_warningLabel || !m_paProfileManager) { return; }

    const PaProfile* active = m_paProfileManager->activeProfile();
    if (!active) {
        m_warningIcon->setVisible(false);
        m_warningLabel->setVisible(false);
        return;
    }

    // Compare against the canonical factory row for the active profile's
    // OWN model.  This is the "factory default for this profile" — not the
    // canonical for the connected radio.  A user-renamed profile that
    // started life as Default-ANAN8000D is always compared against the
    // 8000DLE row, regardless of what radio is connected now.
    bool diverged = false;
    for (int n = 0; n < kPaBandCount; ++n) {
        // Only what the table shows: a warning must have a row to look at.
        if (!rowShowsValues(n)) {
            continue;
        }
        const Band band = PaProfile::bandForRow(n);
        const float actual    = active->getGainForBand(band, /*driveValue=*/-1);
        const float canonical = defaultPaGainsForBand(active->model(), band);
        if (std::fabs(actual - canonical) > 0.001f) {
            diverged = true;
            break;
        }
    }

    m_warningIcon->setVisible(diverged);
    m_warningLabel->setVisible(diverged);
}

// ── User-edit handlers ───────────────────────────────────────────────────────

bool PaGainByBandPage::validateProfileName(const QString& name) const
{
    // Mirrors Thetis validatePAProfileName at setup.cs:22944-22966
    // [v2.10.3.13]: reject reserved "Default" prefix and collisions with
    // existing profile names.
    if (name.startsWith(QStringLiteral("Default"), Qt::CaseInsensitive)) {
        QMessageBox::warning(const_cast<PaGainByBandPage*>(this),
            tr("Invalid profile name"),
            tr("Profile names starting with \"Default\" are reserved for "
               "factory entries. Choose a different name."));
        return false;
    }
    if (m_paProfileManager
        && m_paProfileManager->profileNames().contains(name, Qt::CaseInsensitive)) {
        QMessageBox::warning(const_cast<PaGainByBandPage*>(this),
            tr("Duplicate profile name"),
            tr("A profile named \"%1\" already exists. Choose a different name.")
                .arg(name));
        return false;
    }
    return true;
}

void PaGainByBandPage::onProfileSelected(const QString& name)
{
    if (!m_paProfileManager || name.isEmpty()) { return; }

    // Programmatic selection (rebuildProfileCombo etc.) is suppressed via
    // QSignalBlocker; this slot only fires for genuine user combo changes.
    m_paProfileManager->setActiveProfile(name);
    if (const PaProfile* p = m_paProfileManager->profileByName(name)) {
        loadProfileIntoUi(*p);
    }
}

void PaGainByBandPage::onNewProfile()
{
    if (!m_paProfileManager) { return; }

    // Mirrors Thetis btnNewPAProfile_Click (setup.cs:22984-22996 [v2.10.3.13]).
    QString name;
    bool accepted = false;

#ifdef NEREUS_BUILD_TESTS
    if (m_hasPendingProfileNameForTest) {
        name = m_pendingProfileNameForTest;
        accepted = !name.isEmpty();
        m_hasPendingProfileNameForTest = false;
    } else
#endif
    {
        name = QInputDialog::getText(this,
                                     tr("New PA Profile"),
                                     tr("Profile name:"),
                                     QLineEdit::Normal,
                                     QString(),
                                     &accepted);
    }
    if (!accepted) { return; }
    name = name.trimmed();
    if (name.isEmpty()) { return; }
    if (!validateProfileName(name)) {
        return;  // user shown a message box; abort the op
    }

    // Seed from the connected HPSDRModel — same Thetis precedent
    // (HardwareSpecific.Model is the connected model in setup.cs:22991).
    PaProfile p(name, m_connectedModel, /*isFactoryDefault=*/false);
    saveOwnEdit(name, p);
    m_paProfileManager->setActiveProfile(name);
}

void PaGainByBandPage::onCopyProfile()
{
    if (!m_paProfileManager) { return; }

    const PaProfile* active = m_paProfileManager->activeProfile();
    if (!active) { return; }

    // Mirrors Thetis btnCopyPAProfile_Click (setup.cs:22967-22983 [v2.10.3.13]).
    QString name;
    bool accepted = false;

#ifdef NEREUS_BUILD_TESTS
    if (m_hasPendingProfileNameForTest) {
        name = m_pendingProfileNameForTest;
        accepted = !name.isEmpty();
        m_hasPendingProfileNameForTest = false;
    } else
#endif
    {
        name = QInputDialog::getText(this,
                                     tr("Copy PA Profile"),
                                     tr("New profile name:"),
                                     QLineEdit::Normal,
                                     active->name() + tr(" (copy)"),
                                     &accepted);
    }
    if (!accepted) { return; }
    name = name.trimmed();
    if (name.isEmpty()) { return; }
    if (!validateProfileName(name)) {
        return;  // user shown a message box; abort the op
    }

    // Same Thetis pattern: build a new profile not associated with a model
    // (HPSDRModel::FIRST sentinel) then deep-copy the source data over.
    PaProfile copy(name, HPSDRModel::FIRST, /*isFactoryDefault=*/false);
    copy.copySettings(*active);
    saveOwnEdit(name, copy);
    m_paProfileManager->setActiveProfile(name);
}

void PaGainByBandPage::onDeleteProfile()
{
    if (!m_paProfileManager || !m_profileCombo) { return; }

    const QString target = m_profileCombo->currentText();
    if (target.isEmpty()) { return; }

    // Mirrors Thetis btnDeletePAProfile_Click (setup.cs:22998-23025 [v2.10.3.13]).
    bool confirmed = false;

#ifdef NEREUS_BUILD_TESTS
    if (m_hasDeleteConfirmForTest) {
        confirmed = m_deleteConfirmForTest;
        m_hasDeleteConfirmForTest = false;
    } else
#endif
    {
        const auto answer = QMessageBox::question(
            this,
            tr("Delete PA Profile"),
            tr("Delete profile \"%1\"?").arg(target),
            QMessageBox::Yes | QMessageBox::No);
        confirmed = (answer == QMessageBox::Yes);
    }

    if (!confirmed) { return; }

    const bool ok = m_paProfileManager->deleteProfile(target);
    if (!ok) {
        // Manager refused (last-remaining-profile guard).  Surface the
        // verbatim Thetis precedent string used by MicProfileManager.
        // Test seam: skip the modal so headless tests don't block on
        // a dialog that requires a user click.
#ifdef NEREUS_BUILD_TESTS
        if (m_suppressLastProfileWarningForTest) { return; }
#endif
        QMessageBox::information(
            this, tr("Cannot Delete Profile"),
            tr("It is not possible to delete the last remaining PA profile."));
        return;
    }

    // Mirrors Thetis btnDeletePAProfile_Click at setup.cs:23015-23024 [v2.10.3.13]:
    // after delete, select Default - <connectedModel> if available, else first
    // remaining profile.
    // R-R3-49 (found bug): the factory profile is named after the model's
    // enum name ("Default - ANAN_G2"), not its display name, so this never
    // found it and fell back to the first profile.
    const QString defaultName = PaProfileManager::defaultProfileName(m_connectedModel);
    QString nextActive;
    if (m_paProfileManager->profileNames().contains(defaultName)) {
        nextActive = defaultName;
    } else if (!m_paProfileManager->profileNames().isEmpty()) {
        nextActive = m_paProfileManager->profileNames().first();
    }
    if (!nextActive.isEmpty()) {
        m_paProfileManager->setActiveProfile(nextActive);
        if (m_profileCombo) {
            m_profileCombo->setCurrentText(nextActive);
        }
        if (const PaProfile* p = m_paProfileManager->profileByName(nextActive)) {
            loadProfileIntoUi(*p);
        }
    }
}

void PaGainByBandPage::onResetDefaults()
{
    if (!m_paProfileManager) { return; }

    // Mirrors Thetis btnResetPAProfile_Click (setup.cs:23161+ [v2.10.3.13]).
    bool confirmed = false;

#ifdef NEREUS_BUILD_TESTS
    if (m_hasResetConfirmForTest) {
        confirmed = m_resetConfirmForTest;
        m_hasResetConfirmForTest = false;
    } else
#endif
    {
        const auto answer = QMessageBox::question(
            this,
            tr("Reset PA Profile"),
            tr("Reset the active profile to factory defaults?"),
            QMessageBox::Yes | QMessageBox::No);
        confirmed = (answer == QMessageBox::Yes);
    }

    if (!confirmed) { return; }

    const PaProfile* active = m_paProfileManager->activeProfile();
    if (!active) { return; }

    // Reset the active profile in place (matches Thetis ResetGainDefaultsForModel
    // setup.cs:24027-24046 [v2.10.3.13]) then save back through the manager.
    PaProfile reset = *active;
    reset.resetGainDefaultsForModel(active->model());
    saveOwnEdit(active->name(), reset);
    loadProfileIntoUi(reset);
}

QList<Band> PaGainByBandPage::differingBands(const PaProfile& source, const PaProfile& target)
{
    QList<Band> bands;
    for (int n = 0; n < kPaBandCount; ++n) {
        const Band b = static_cast<Band>(n);
        if (!source.bandRowEquals(target, b)) {
            bands.append(b);
        }
    }
    return bands;
}

void PaGainByBandPage::onCopyBands()
{
    if (!m_paProfileManager || !m_profileCombo) { return; }
    if (!m_paProfileManager->activeProfile()) { return; }
    const QString activeName = m_paProfileManager->activeProfileName();

    // The sources are the profiles the list shows, less the active one.
    QStringList sources;
    for (int i = 0; i < m_profileCombo->count(); ++i) {
        const QString name = m_profileCombo->itemText(i);
        if (name != activeName && m_paProfileManager->profileByName(name)) {
            sources << name;
        }
    }

    QString sourceName;
    QList<Band> bands;
#ifdef NEREUS_BUILD_TESTS
    if (m_hasCopyBandsAnswerForTest) {
        m_hasCopyBandsAnswerForTest = false;
        sourceName = m_copyBandsSourceForTest;
        bands = m_copyBandsForTest;
    } else
#endif
    {
        if (sources.isEmpty()) {
            QMessageBox::information(this, tr("Copy Bands"),
                                     tr("There is no other profile to copy from."));
            return;
        }

        QDialog dialog(this);
        dialog.setWindowTitle(tr("Copy Bands"));
        auto* layout = new QVBoxLayout(&dialog);
        auto* intro = new QLabel(
            tr("Copy each ticked band's row (gain, drive-step adjusts, max power) "
               "from the chosen profile into %1. Bands whose row differs start "
               "ticked.").arg(activeName),
            &dialog);
        intro->setWordWrap(true);
        layout->addWidget(intro);

        auto* form = new QFormLayout;
        auto* sourceCombo = new QComboBox(&dialog);
        sourceCombo->addItems(sources);
        form->addRow(tr("From profile:"), sourceCombo);
        layout->addLayout(form);

        constexpr int kColumns = 7;
        auto* grid = new QGridLayout;
        std::array<QCheckBox*, kPaBandCount> checks{};
        for (int n = 0; n < kPaBandCount; ++n) {
            checks[n] = new QCheckBox(bandLabel(static_cast<Band>(n)), &dialog);
            grid->addWidget(checks[n], n / kColumns, n % kColumns);
        }
        layout->addLayout(grid);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                             &dialog);
        QPushButton* okButton = buttons->button(QDialogButtonBox::Ok);
        okButton->setText(tr("Copy"));
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

        auto updateOk = [&checks, okButton]() {
            bool any = false;
            for (QCheckBox* check : checks) {
                any = any || check->isChecked();
            }
            okButton->setEnabled(any);
        };
        // Both profiles looked up each time: the manager may replace its
        // whole table while the dialog is open.
        auto tickDiffering = [this, &checks, sourceCombo, activeName, updateOk]() {
            const PaProfile* source =
                m_paProfileManager->profileByName(sourceCombo->currentText());
            const PaProfile* target = m_paProfileManager->profileByName(activeName);
            const QList<Band> differing =
                source && target ? differingBands(*source, *target) : QList<Band>{};
            for (int n = 0; n < kPaBandCount; ++n) {
                checks[n]->setChecked(differing.contains(static_cast<Band>(n)));
            }
            updateOk();
        };
        for (QCheckBox* check : checks) {
            connect(check, &QCheckBox::toggled, &dialog, updateOk);
        }
        connect(sourceCombo, &QComboBox::currentTextChanged, &dialog, tickDiffering);
        tickDiffering();

        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        sourceName = sourceCombo->currentText();
        for (int n = 0; n < kPaBandCount; ++n) {
            if (checks[n]->isChecked()) {
                bands.append(static_cast<Band>(n));
            }
        }
    }

    // The dialog was modal: a calibration may have started, the radio gone
    // on the air, or another profile become active, meanwhile.
    QString refused;
    if (model() && model()->paGainCalibrationStatus().isActive()) {
        refused = tr("A PA gain calibration started while Copy Bands was open. "
                     "Nothing was copied.");
    } else if (m_onAir) {
        refused = tr("The radio went on the air while Copy Bands was open. "
                     "Nothing was copied.");
    } else if (m_paProfileManager->activeProfileName() != activeName) {
        refused = tr("The active profile changed while Copy Bands was open. "
                     "Nothing was copied.");
    }
    if (!refused.isEmpty()) {
        QMessageBox::information(this, tr("Copy Bands"), refused);
        return;
    }
    const PaProfile* active = m_paProfileManager->activeProfile();
    const PaProfile* source = m_paProfileManager->profileByName(sourceName);
    if (!active || !source || sourceName == activeName || bands.isEmpty()) {
        return;
    }
    PaProfile merged = *active;
    for (Band b : bands) {
        if (isPaEditableBand(b)) {
            merged.copyBandFrom(*source, b);
        }
    }
    saveOwnEdit(activeName, merged);
    loadProfileIntoUi(merged);
    warnIfProfileDiverged();
}

void PaGainByBandPage::onGainChanged(Band band, double value)
{
    if (m_updatingFromProfile || !m_paProfileManager) { return; }

    const PaProfile* active = m_paProfileManager->activeProfile();
    if (!active) { return; }

    PaProfile mutated = *active;
    mutated.setGainForBand(band, static_cast<float>(value));
    saveOwnEdit(active->name(), mutated);
    warnIfProfileDiverged();
    applyEditOnAir(band, /*adjust=*/false, -1);
}

void PaGainByBandPage::onAdjustChanged(Band band, int step, double value)
{
    if (m_updatingFromProfile || !m_paProfileManager) { return; }

    const PaProfile* active = m_paProfileManager->activeProfile();
    if (!active) { return; }

    PaProfile mutated = *active;
    mutated.setAdjust(band, step, static_cast<float>(value));
    saveOwnEdit(active->name(), mutated);
    // From Thetis setup.cs:24210-24222 [v2.10.3.15] nudAdjustGain_ValueChanged:
    //   if (console.MOX) ... console.PWR = nNumber + 10; // set drive to the value we are adjusting
    applyEditOnAir(band, /*adjust=*/true, step);
}

void PaGainByBandPage::applyEditOnAir(Band band, bool adjust, int step)
{
    // The Core's own window drives the radio: an edit taken on the air
    // reaches the drive as Thetis's does. A remote window's edit reaches
    // it at the Core (RadioModel::applyPaSettingOnAir). Only an edit to
    // the band transmitting now moves the drive (Thetis _adjustingBand);
    // the band is read at the edit, never latched at key.
    RadioModel* const radio = model();
    if (radio && radio->ownsLocalDsp() && radio->paOnAirNow()
        && PaProfile::rowForBand(band) == radio->paOnAirBandIndex()) {
        radio->applyPaEditOnAir(adjust ? RadioModel::PaProfileAction::SetAdjust
                                       : RadioModel::PaProfileAction::SetGain,
                                step);
    }
}

void PaGainByBandPage::onMaxPowerChanged(Band band, double watts)
{
    if (m_updatingFromProfile || !m_paProfileManager) { return; }

    const PaProfile* active = m_paProfileManager->activeProfile();
    if (!active) { return; }

    PaProfile mutated = *active;
    mutated.setMaxPower(band, static_cast<float>(watts));
    saveOwnEdit(active->name(), mutated);
}

void PaGainByBandPage::onUseMaxPowerToggled(Band band, bool use)
{
    if (m_updatingFromProfile || !m_paProfileManager) { return; }

    const PaProfile* active = m_paProfileManager->activeProfile();
    if (!active) { return; }

    PaProfile mutated = *active;
    mutated.setMaxPowerUse(band, use);
    saveOwnEdit(active->name(), mutated);
}

// ---------------------------------------------------------------------------
// PA gain calibration panel. The Core's PaGainCalibrationService runs the
// calibration; this panel ticks bands, confirms the load, answers Go, Skip
// and Stop, and shows progress and per-band results. The band ticks stand
// for Thetis's chkPA160..chkPA6 (setup.designer.cs:49094-49299
// [v2.10.3.15]).
namespace {

using CalState = PaGainCalibrationRun::State;
using CalStatus = PaGainCalibrationRun::BandStatus;

constexpr std::array<Band, PaGainByBandPage::kCalBandCount> kCalBands = {
    Band::Band160m, Band::Band80m, Band::Band60m, Band::Band40m,
    Band::Band30m,  Band::Band20m, Band::Band17m, Band::Band15m,
    Band::Band12m,  Band::Band10m, Band::Band6m,
};

enum CalColumn { kCalColBand, kCalColStatus, kCalColGainBefore, kCalColGainAfter, kCalColWatts, kCalColCount };

QString calStatusText(const PaGainCalibrationRun::BandResult& r)
{
    switch (r.status) {
        case CalStatus::Pending:         return QObject::tr("Pending");
        case CalStatus::Complete:        return QObject::tr("Complete");
        case CalStatus::OutsideTolerance: return QObject::tr("Outside tolerance");
        case CalStatus::HeadroomReached: return QObject::tr("Headroom reached");
        case CalStatus::Skipped:         return QObject::tr("Skipped");
        case CalStatus::Stopped:         return r.stopReason;
        case CalStatus::NotReached:      return QObject::tr("Not reached");
    }
    return {};
}

} // namespace

void PaGainByBandPage::buildCalibrationPanel()
{
    m_calPanel = new QGroupBox(tr("PA Gain Calibration"), this);
    m_calPanel->setObjectName(QStringLiteral("paGainCalibrationPanel"));
    auto* column = new QVBoxLayout(m_calPanel);

    auto* intro = new QLabel(tr(
        "Keys TUNE on each ticked band into a dummy load, from low to high power: "
        "each 10 W drive step first, then the radio's rated power, 100 W at most, after "
        "a second Go. Each step is "
        "keyed again until it reads right. Results go into a new copy of the active "
        "PA profile."), m_calPanel);
    intro->setWordWrap(true);
    column->addWidget(intro);

    // Two rows: the eleven bands in one row are wider than the page in an
    // 820 px Setup window.
    constexpr int kBandsPerRow = 6;
    auto* bandGrid = new QGridLayout();
    for (size_t i = 0; i < kCalBands.size(); ++i) {
        auto* check = new QCheckBox(bandLabel(kCalBands[i]), m_calPanel);
        // 6 m is left out until its Max Power is known on the bench.
        check->setChecked(kCalBands[i] != Band::Band6m);
        m_calBandChecks[i] = check;
        bandGrid->addWidget(check, int(i) / kBandsPerRow, int(i) % kBandsPerRow);
    }
    bandGrid->setColumnStretch(kBandsPerRow, 1);
    column->addLayout(bandGrid);

    auto* buttonRow = new QHBoxLayout();
    m_calStartButton = new QPushButton(tr("Start"), m_calPanel);
    m_calGoButton = new QPushButton(tr("Go"), m_calPanel);
    TransmitButtonGuard::mark(m_calGoButton, QString::fromLatin1(HotKeyDispatcher::kGoesOn));
    m_calSkipButton = new QPushButton(tr("Skip band"), m_calPanel);
    m_calStopButton = new QPushButton(tr("Stop"), m_calPanel);
    m_calStopButton->setShortcut(QKeySequence(Qt::Key_Escape));
    m_calStopButton->setToolTip(tr("Unkey and stop the calibration (Esc)."));
    for (QPushButton* b : {m_calStartButton, m_calGoButton, m_calSkipButton, m_calStopButton}) {
        buttonRow->addWidget(b);
    }
    buttonRow->addStretch(1);
    column->addLayout(buttonRow);

    m_calPromptLabel = new QLabel(m_calPanel);
    m_calPromptLabel->setWordWrap(true);
    column->addWidget(m_calPromptLabel);

    m_calProgressLabel = new QLabel(m_calPanel);
    m_calProgressLabel->setStyleSheet(QStringLiteral(
        "QLabel { color: %1; }").arg(Style::kTextScale));
    column->addWidget(m_calProgressLabel);

    auto* keepRow = new QHBoxLayout();
    m_calKeepButton = new QPushButton(tr("Keep calibration profile"), m_calPanel);
    m_calRevertButton = new QPushButton(tr("Revert to previous profile"), m_calPanel);
    keepRow->addWidget(m_calKeepButton);
    keepRow->addWidget(m_calRevertButton);
    keepRow->addStretch(1);
    column->addLayout(keepRow);

    m_calResultTable = new QTableWidget(0, kCalColCount, m_calPanel);
    m_calResultTable->setHorizontalHeaderLabels({tr("Band"), tr("Status"), tr("Gain before (dB)"),
                                                 tr("Gain after (dB)"), tr("Full drive (W)")});
    m_calResultTable->verticalHeader()->setVisible(false);
    // Status holds the sentence a band ended with, so it gets the spare width.
    m_calResultTable->horizontalHeader()->setSectionResizeMode(kCalColStatus,
                                                               QHeaderView::Stretch);
    m_calResultTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    column->addWidget(m_calResultTable);

    contentLayout()->insertWidget(contentLayout()->count() - 1, m_calPanel);

    connect(m_calStartButton, &QPushButton::clicked, this, &PaGainByBandPage::onCalStart);
    connect(m_calGoButton, &QPushButton::clicked, this, [this]() {
        // Disabled until the call returns, so a second press cannot key twice.
        m_calGoButton->setEnabled(false);
        requestCalibration(&RadioModel::requestPaGainCalibrationGo);
    });
    connect(m_calSkipButton, &QPushButton::clicked, this, [this]() {
        requestCalibration(&RadioModel::requestPaGainCalibrationSkip);
    });
    connect(m_calStopButton, &QPushButton::clicked, this, [this]() {
        requestCalibration(&RadioModel::requestPaGainCalibrationStop);
    });
    connect(m_calKeepButton, &QPushButton::clicked, this, [this]() {
        requestCalibration([](RadioModel& radio) { radio.answerPaGainCalibrationKeep(true); });
    });
    connect(m_calRevertButton, &QPushButton::clicked, this, [this]() {
        requestCalibration([](RadioModel& radio) { radio.answerPaGainCalibrationKeep(false); });
    });

    refreshCalUi();
}

QString PaGainByBandPage::calibrationBlockedReason()
{
    if (const RadioModel* const radio = model()) {
        if (const QString reason = radio->paGainCalibrationUnavailableReason();
            !reason.isEmpty()) {
            return reason;
        }
    }
    if (!m_calBoardAllows) {
        return tr("PA gain calibration is not available on this radio.");
    }
    return m_calTransmitPermitted ? QString() : m_calTransmitReason;
}

void PaGainByBandPage::setTransmitPermitted(bool permitted, const QString& reason)
{
    m_calTransmitPermitted = permitted;
    m_calTransmitReason = reason;
    refreshCalUi();
}

void PaGainByBandPage::requestCalibration(const std::function<void(RadioModel&)>& request)
{
    m_calMessage.clear();
    if (RadioModel* radio = model()) {
        request(*radio);
    }
    refreshCalUi();
}

QVector<Band> PaGainByBandPage::tickedCalBands() const
{
    QVector<Band> bands;
    for (size_t i = 0; i < kCalBands.size(); ++i) {
        if (m_calBandChecks[i] && m_calBandChecks[i]->isChecked()) {
            bands.append(kCalBands[i]);
        }
    }
    return bands;
}

QString PaGainByBandPage::calibrationLoadQuestion(const QVector<Band>& bands)
{
    const RadioModel* const radio = model();
    const QStringList labels =
        radio ? antennaLabels(radio->boardCapabilities()) : QStringList();
    const AlexAntennaFacade* const antennas = radio ? radio->alexAntennaFacade() : nullptr;
    // The bands on each port, in port order.
    QVector<QStringList> bandsOn(labels.size());
    int portsUsed = 0;
    if (antennas != nullptr) {
        for (const Band band : bands) {
            const int port = antennas->txAnt(band) - 1;
            if (port >= 0 && port < labels.size()) {
                portsUsed += bandsOn[port].isEmpty() ? 1 : 0;
                bandsOn[port].append(bandLabel(band));
            }
        }
    }
    QStringList ports;
    for (int i = 0; i < labels.size(); ++i) {
        if (!bandsOn[i].isEmpty()) {
            ports.append(portsUsed == 1
                             ? labels[i]
                             : tr("%1 for %2").arg(labels[i],
                                                   bandsOn[i].join(QStringLiteral(", "))));
        }
    }
    // From Thetis setup.cs:9782 [v2.10.3.15] btnPAGainCalibration_Click asks
    // the same before its run, naming no port.
    const QString port = ports.isEmpty() ? QString()
                                         : tr(" (%1)").arg(ports.join(QStringLiteral("; ")));
    double watts = 0.0;
    for (const Band band : bands) {
        watts = std::max(watts, PaGainCalibrationService::fullStepWatts(
                                    radio ? radio->hardwareProfile().model : HPSDRModel::HERMES,
                                    band));
    }
    return tr("Is a 50 ohm dummy load connected to the correct antenna port%1?\n\n"
              "The radio will transmit at up to %2 W on each ticked band. Without a "
              "dummy load rated for that power the radio could be damaged.").arg(port).arg(watts);
}

bool PaGainByBandPage::confirmCalibrationLoad(const QVector<Band>& bands)
{
#ifdef NEREUS_BUILD_TESTS
    if (m_loadConfirmForTest.has_value()) {
        const bool confirmed = *m_loadConfirmForTest;
        m_loadConfirmForTest.reset();
        return confirmed;
    }
#endif
    QMessageBox box(QMessageBox::Warning, tr("PA Gain Calibration"),
                    calibrationLoadQuestion(bands),
                    QMessageBox::Yes | QMessageBox::Cancel, this);
    box.setObjectName(QStringLiteral("paGainCalibrationQuestion"));
    box.setDefaultButton(QMessageBox::Cancel);
    return box.exec() == QMessageBox::Yes;
}

void PaGainByBandPage::onCalStart()
{
    RadioModel* radio = model();
    if (radio == nullptr) {
        return;
    }
    const QVector<Band> bands = tickedCalBands();
    if (bands.isEmpty()) {
        m_calMessage = tr("Tick at least one band to calibrate.");
        refreshCalUi();
        return;
    }
    if (!confirmCalibrationLoad(bands)) {
        return;
    }
    m_calMessage = radio->requestStartPaGainCalibration(bands);
    refreshCalUi();
}

void PaGainByBandPage::refreshCalUi()
{
    if (m_calPanel == nullptr) {
        return;
    }
    RadioModel* radio = model();
    const PaGainCalibrationStatus run =
        radio ? radio->paGainCalibrationStatus() : PaGainCalibrationStatus{};
    const CalState state = run.state;
    const bool active = run.isActive();
    const bool mine = radio != nullptr && radio->paGainCalibrationMine();
    // This window at the radio may stop anyone's run.
    const bool mayStop = mine || (active && radio != nullptr && radio->ownsLocalDsp());
    // And answer it too: the question waits for whoever is here.
    const bool mayAnswer = mayStop;
    const QString blocked = active ? QString() : calibrationBlockedReason();
    const QString others = tr("Another device is running the PA gain calibration.");
    const bool prompt = state == CalState::AwaitSteps || state == CalState::AwaitFull;
    const bool keying = state == CalState::StepsKeying || state == CalState::FullKeying;
    const bool askKeep = state == CalState::AskKeep;

    for (QCheckBox* check : m_calBandChecks) {
        if (check) {
            check->setEnabled(!active && blocked.isEmpty());
            check->setToolTip(blocked);
        }
    }
    m_calStartButton->setEnabled(radio != nullptr && !active && blocked.isEmpty());
    m_calStartButton->setToolTip(active ? (mine ? tr("The calibration is running.") : others)
                                        : blocked);
    m_calStartButton->setAccessibleDescription(m_calStartButton->toolTip());
    m_calGoButton->setEnabled(prompt && mine);
    m_calSkipButton->setEnabled(prompt && mine);
    m_calStopButton->setEnabled((prompt || keying) && mayStop);
    // The filter installed last is asked first. One installed since, such as
    // the open transmit profile rail's, would take the first Esc, so this one
    // goes back in front at each change to keying.
    const bool watchEscape = (prompt || keying) && mine;
    const bool keyingBegan = keying && !m_calWasKeying;
    m_calWasKeying = keying;
    if (watchEscape && (!m_calWatchesEscape || keyingBegan)) {
        qApp->installEventFilter(this);
    } else if (!watchEscape && m_calWatchesEscape) {
        qApp->removeEventFilter(this);
    }
    m_calWatchesEscape = watchEscape;
    m_calKeepButton->setVisible(askKeep);
    m_calRevertButton->setVisible(askKeep);
    m_calKeepButton->setEnabled(mayAnswer);
    m_calRevertButton->setEnabled(mayAnswer);
    const QString idleTip = tr("Press Start first.");
    for (QPushButton* button : {m_calGoButton, m_calSkipButton}) {
        button->setToolTip(prompt && mine ? QString()
                           : active && !mine ? others
                           : keying ? tr("Wait for this band's readings to finish.")
                           : !blocked.isEmpty() ? blocked
                                                : idleTip);
    }
    for (QPushButton* button : {m_calKeepButton, m_calRevertButton}) {
        button->setToolTip(mayAnswer ? QString() : others);
    }
    m_calStopButton->setToolTip(
        m_calStopButton->isEnabled() ? tr("Unkey and stop the calibration (Esc).")
        : active && !mayStop         ? others
        : !blocked.isEmpty()         ? blocked
                                     : idleTip);

    const QString band = bandLabel(run.band);
    const QString reason = run.message;
    QString text;
    switch (state) {
        case CalState::Idle:
            text = m_calMessage.isEmpty() ? blocked : m_calMessage;
            break;
        case CalState::AwaitSteps:
            text = tr("%1: drive steps. Press Go to key TUNE from 10 W up to the last step "
                      "below %2 W, or Skip band to leave this band out.")
                       .arg(band)
                       .arg(PaGainCalibrationService::fullStepWatts(
                           radio->hardwareProfile().model, run.band));
            break;
        case CalState::AwaitFull:
            text = tr("%1: last step. Press Go to key TUNE at %2 W, or Skip band to leave "
                      "this band out; its PA gain values are written only after this step.")
                       .arg(band).arg(run.targetWatts);
            break;
        case CalState::StepsKeying:
        case CalState::FullKeying:
            text = tr("%1: keyed. Press Stop or Esc to unkey.").arg(band);
            break;
        case CalState::AskKeep:
            text = tr("%1\nKeep the calibration profile active, or go back to the previous "
                      "profile? The calibration profile stays in the list either way.")
                       .arg(reason);
            break;
        case CalState::Done:
            text = reason.isEmpty() ? tr("Calibration finished.") : reason;
            if (!m_calMessage.isEmpty()) {
                text = m_calMessage;
            } else if (!blocked.isEmpty()) {
                text += QLatin1Char('\n') + blocked;
            }
            break;
    }
    if (prompt && !reason.isEmpty()) {
        text = reason + QLatin1Char('\n') + text;
    }
    if (active && !mine && !(askKeep && mayAnswer)) {
        // Its prompts are for the one who started it.
        text = askKeep && !reason.isEmpty() ? others + QLatin1Char('\n') + reason : others;
    } else if (active && !m_calMessage.isEmpty()) {
        text = m_calMessage + QLatin1Char('\n') + text;
    }
    m_calPromptLabel->setText(text);

    if (keying) {
        const QString phase = state == CalState::FullKeying ? tr("last step") : tr("drive steps");
        m_calProgressLabel->setText(
            tr("%1 | %2 | target %3 W | forward %4 W | SWR %5 | reading %6")
                .arg(band, phase)
                .arg(run.targetWatts)
                .arg(run.forwardWatts, 0, 'f', 1)
                .arg(run.swr, 0, 'f', 2)
                .arg(run.readingCount + 1));
    } else {
        m_calProgressLabel->clear();
    }

    QList<QStringList> rows;
    if (state != CalState::Idle) {
        for (const auto& r : run.results) {
            QString status = calStatusText(r);
            if (r.status == CalStatus::HeadroomReached) {
                status += QStringLiteral(" (%1 W)").arg(r.fullDriveWatts, 0, 'f', 1);
            }
            rows.append(QStringList{
                bandLabel(r.band), status,
                QString::number(double(r.gainBefore), 'f', 2),
                QString::number(double(r.gainAfter), 'f', 2),
                r.fullDriveWatts > 0.0 ? QString::number(r.fullDriveWatts, 'f', 1) : QString()});
        }
    }
    // The run refreshes on every meter sample while keyed; rebuild the table
    // only when a result changed.
    if (rows != m_calResultCells) {
        m_calResultCells = rows;
        m_calResultTable->setRowCount(int(rows.size()));
        for (int row = 0; row < rows.size(); ++row) {
            for (int col = 0; col < kCalColCount; ++col) {
                m_calResultTable->setItem(row, col, new QTableWidgetItem(rows[row][col]));
            }
        }
    }
    m_calResultTable->setVisible(!rows.isEmpty());

    if (active != m_calRunActive) {
        m_calRunActive = active;
        applyPaSettingsGate();
    }
}

bool PaGainByBandPage::eventFilter(QObject* watched, QEvent* event)
{
    if (m_calWatchesEscape
        && (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Escape
            && (key->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier) {
            event->accept();
            // An accepted ShortcutOverride comes back as the key press, ahead
            // of any shortcut that uses Esc. Back in front for that press: a
            // rail opened while the run was keyed is ahead by now.
            if (event->type() == QEvent::ShortcutOverride) {
                qApp->installEventFilter(this);
            }
            if (event->type() == QEvent::KeyPress) {
                if (RadioModel* radio = model()) {
                    radio->requestPaGainCalibrationStop();
                }
            }
            return true;
        }
    }
    return SetupPage::eventFilter(watched, event);
}

void PaGainByBandPage::showEvent(QShowEvent* event)
{
    SetupPage::showEvent(event);
    // A calibration waiting for its answer: the question is at the bottom of
    // the page, below the table, so bring it into view once it is laid out.
    QTimer::singleShot(0, this, [this] {
        if (!m_calKeepButton || !m_calKeepButton->isVisible()) { return; }
        for (QWidget* up = m_calPanel; up != nullptr; up = up->parentWidget()) {
            if (auto* area = qobject_cast<QScrollArea*>(up)) {
                area->ensureWidgetVisible(m_calPromptLabel);
                area->ensureWidgetVisible(m_calKeepButton);
                return;
            }
        }
    });
}

void PaGainByBandPage::hideEvent(QHideEvent* event)
{
    SetupPage::hideEvent(event);
    RadioModel* radio = m_liveRadio;
    // Only the run this window started: another device's goes on.
    if (radio && radio->paGainCalibrationMine()
        && radio->paGainCalibrationStatus().state != CalState::AskKeep) {
        radio->requestPaGainCalibrationStop();
    }
}

#ifdef NEREUS_BUILD_TESTS
QCheckBox* PaGainByBandPage::calibrationBandCheckForTest(Band b) const
{
    for (size_t i = 0; i < kCalBands.size(); ++i) {
        if (kCalBands[i] == b) {
            return m_calBandChecks[i];
        }
    }
    return nullptr;
}
#endif  // NEREUS_BUILD_TESTS

// ── Wiring helpers ───────────────────────────────────────────────────────────

void PaGainByBandPage::followTypingEnd(QDoubleSpinBox* spin)
{
    // After valueChanged, so an entered number is saved before the table is
    // read again.
    connect(spin, &QDoubleSpinBox::editingFinished, this, [this, spin] {
        if (auto* edit = spin->findChild<QLineEdit*>()) { edit->setModified(false); }
        if (m_typedCellBehind) { showSavedProfile(); }
    });
}

void PaGainByBandPage::wireGainSpin(QDoubleSpinBox* spin, Band band)
{
    if (!spin) { return; }
    connect(spin,
            QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, [this, band](double v) { onGainChanged(band, v); });
    followTypingEnd(spin);
}

void PaGainByBandPage::wireAdjustSpin(QDoubleSpinBox* spin, Band band, int step)
{
    if (!spin) { return; }
    connect(spin,
            QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, [this, band, step](double v) { onAdjustChanged(band, step, v); });
    followTypingEnd(spin);
}

void PaGainByBandPage::wireMaxPowerSpin(QDoubleSpinBox* spin, Band band)
{
    if (!spin) { return; }
    connect(spin,
            QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, [this, band](double v) { onMaxPowerChanged(band, v); });
}

void PaGainByBandPage::wireUseMaxCheck(QCheckBox* check, Band band)
{
    if (!check) { return; }
    connect(check, &QCheckBox::toggled,
            this, [this, band](bool checked) {
                onUseMaxPowerToggled(band, checked);
            });
}

#ifdef NEREUS_BUILD_TESTS
QDoubleSpinBox* PaGainByBandPage::gainSpinForTest(Band b) const
{
    const int idx = PaProfile::rowForBand(b);
    if (idx < 0) { return nullptr; }
    return m_gainSpins[idx];
}

QDoubleSpinBox* PaGainByBandPage::adjustSpinForTest(Band b, int step) const
{
    const int idx = PaProfile::rowForBand(b);
    if (idx < 0) { return nullptr; }
    if (step < 0 || step >= 9) { return nullptr; }
    return m_adjustSpins[idx][step];
}

QDoubleSpinBox* PaGainByBandPage::maxPowerSpinForTest(Band b) const
{
    const int idx = PaProfile::rowForBand(b);
    if (idx < 0) { return nullptr; }
    return m_maxPowerSpins[idx];
}

QCheckBox* PaGainByBandPage::useMaxPowerCheckForTest(Band b) const
{
    const int idx = PaProfile::rowForBand(b);
    if (idx < 0) { return nullptr; }
    return m_useMaxPowerChecks[idx];
}

QLabel* PaGainByBandPage::bandLabelForTest(Band b) const
{
    const int idx = PaProfile::rowForBand(b);
    return idx < 0 ? nullptr : m_bandLabels[idx];
}

QLabel* PaGainByBandPage::receiveOnlyLabelForTest(Band b) const
{
    const int idx = PaProfile::rowForBand(b);
    return idx < 0 ? nullptr : m_receiveOnlyLabels[idx];
}
#endif

// ── PaWattMeterPage ──────────────────────────────────────────────────────────
//
// Mirrors Thetis tpWattMeter (setup.designer.cs:49304-49309 [v2.10.3.13]).
// Phase 3A hosts the per-board PA forward-power cal-point spinbox group
// (PaCalibrationGroup).
//
// Phase 5 Agent 5A of #167 closes the gap to full Thetis parity by adding:
//   * chkPAValues        — "Show PA Values page" checkbox; toggles
//                           AppSettings "display/showPaValuesPage" so the
//                           SetupDialog navigation (or PaValuesPage itself)
//                           can hide the dedicated PA Values page when the
//                           user prefers a leaner Setup tree.  Maps to
//                           Thetis chkPAValues_CheckedChanged
//                           (setup.cs:16340-16343 [v2.10.3.13]) which
//                           toggles panelPAValues.Visible inline; NereusSDR
//                           replaces the inline panel with a separate page
//                           plus a settings hint.
//   * btnResetPAValues   — "Reset PA Values" button; emits
//                           resetPaValuesRequested() so PaValuesPage owns
//                           the peak/min reset slot.  Maps to Thetis
//                           btnResetPAValues_Click (setup.cs:16346-16357
//                           [v2.10.3.13]) which blanks readout text fields
//                           directly; NereusSDR splits controller (this
//                           page) from state owner (PaValuesPage) via a
//                           Qt signal.
//
// Wiring mirrors what previously lived in CalibrationTab.cpp:
//   * Construct PaCalibrationGroup parented to this page.
//   * Initial populate() from the controller's current PaCalProfile board class
//     (None on a fresh model — group will hide).
//   * Subscribe to paCalProfileChanged so the spinbox set rebuilds whenever the
//     bound radio's board class changes (radio swap or first connect).
//
// Source: Thetis console.cs:6691-6724 CalibratedPAPower [v2.10.3.13] — per-
// board cal-table family selection.
PaWattMeterPage::PaWattMeterPage(RadioModel* model, QWidget* parent)
    : SetupPage(QStringLiteral("Watt Meter"), model, parent)
{
    // Per STYLEGUIDE.md and StyleConstants.h conventions.
    // Apply the canonical dark page palette so QGroupBox / QPushButton /
    // QCheckBox / QLabel inherit the project look (matches every other
    // Setup page).
    Style::applyDarkPageStyle(this);

    if (!model) {
        // Without a model we have nothing to populate the cal group from.
        // Fall back to a brief placeholder so tests / model-less previews still
        // render something coherent.
        // ASCII em-dash (--) for the disabled-italic placeholder; see
        // PaGainByBandPage above for the rationale.
        // Source: Thetis setup.designer.cs:49304-49309 [v2.10.3.13]
        auto* lbl = buildPlaceholderLabel(QStringLiteral(
            "Watt Meter -- requires a connected radio."));
        contentLayout()->insertWidget(contentLayout()->count() - 1, lbl);
        // Note: the chkPAValues toggle and btnResetPAValues button are
        // model-independent (settings + signal only), so we fall through to
        // the shared block below to wire them in even in the model-less
        // fallback path.  This keeps the page's surface area consistent
        // across construction modes for tests and model-less previews.
    } else {
        auto* calCtrl = &model->calibrationControllerMutable();
        m_paCalGroup = new PaCalibrationGroup(this);

        // Insert before the trailing stretch SetupPage::init() appended so
        // the group renders flush with the page top — matches
        // PaGainByBandPage above.
        contentLayout()->insertWidget(contentLayout()->count() - 1, m_paCalGroup);

        // Initial populate from the controller's current profile (None hides
        // the group; live profile change rebuilds via the lambda below).
        m_paCalGroup->populate(calCtrl, calCtrl->paCalProfile().boardClass);

        // Repopulate on radio swap / first connect — board class can flip
        // from None → Anan10/100/8000 once RadioModel seeds m_paCalProfile
        // from the hardware profile.  Mirrors the connect block previously
        // living in CalibrationTab::CalibrationTab (Section 3.3 of the P1
        // full-parity epic).
        connect(calCtrl, &CalibrationController::paCalProfileChanged,
                this, [this, calCtrl]() {
            if (m_paCalGroup) {
                m_paCalGroup->populate(calCtrl, calCtrl->paCalProfile().boardClass);
            }
        });
        // R-R3-46 (parity Task 6): in a remote window the table starts
        // closed until SetupDialog pushes the version 6 gate.
        if (!model->ownsLocalDsp()) {
            setTransmitSettingsPermittedAt(6, false, QString());
        }
        buildBandCorrection(model);
    }

    // ── chkPAValues "Show PA Values page" toggle ────────────────────────────
    // From Thetis chkPAValues setup.designer.cs:51155-51177 [v2.10.3.13]
    // + setup.cs:16340-16343 toggle.  Thetis flips panelPAValues.Visible
    // inline; NereusSDR persists the visibility hint to AppSettings under
    // "display/showPaValuesPage" (default "True") so the dedicated
    // PaValuesPage / SetupDialog navigation can honor it.
    m_showPaValuesCheck = new QCheckBox(tr("Show PA Values page"), this);
    m_showPaValuesCheck->setObjectName(QStringLiteral("chkPAValues"));
    m_showPaValuesCheck->setProperty("nereusSetupId", "pa.wattMeter.showPaValues");
    // Tooltip is user-visible plain English; Thetis cite kept in the
    // surrounding header comment (and the From Thetis cite block above)
    // per CLAUDE.md "No source cites in user-visible strings".
    m_showPaValuesCheck->setToolTip(tr(
        "Toggle visibility of the PA Values page in Setup navigation."));
    const bool showPaValues = AppSettings::instance().value(
        QStringLiteral("display/showPaValuesPage"),
        QStringLiteral("True")).toString() == QStringLiteral("True");
    m_showPaValuesCheck->setChecked(showPaValues);
    connect(m_showPaValuesCheck, &QCheckBox::toggled, this,
            [this](bool checked) {
        AppSettings::instance().setValue(
            QStringLiteral("display/showPaValuesPage"),
            checked ? QStringLiteral("True") : QStringLiteral("False"));
        // R-R3-49 (found bug): nothing read the setting, so the PA Values
        // page stayed whatever the box said. Thetis shows or hides the
        // panel at once:
        // From Thetis setup.cs:16381-16385 [v2.10.3.15] chkPAValues_CheckedChanged
        //   panelPAValues.Visible = chkPAValues.Checked;
        // SetupDialog shows or hides the PA Values page.
        emit showPaValuesPageChanged(checked);
    });
    contentLayout()->insertWidget(contentLayout()->count() - 1, m_showPaValuesCheck);

    // ── btnResetPAValues "Reset PA Values" button ───────────────────────────
    // From Thetis btnResetPAValues setup.designer.cs:51155-51177 [v2.10.3.13]
    // + setup.cs:16346-16357 click handler.  Thetis blanks readout text
    // directly on click; NereusSDR emits resetPaValuesRequested so the
    // separate PaValuesPage (Phase 5B) can subscribe and clear its
    // peak/min tracking.
    m_resetPaValuesButton = new QPushButton(tr("Reset PA Values"), this);
    m_resetPaValuesButton->setObjectName(QStringLiteral("btnResetPAValues"));
    m_resetPaValuesButton->setProperty("nereusSetupId", "pa.wattMeter.resetPaValues");
    // Tooltip is user-visible plain English; Thetis cite kept in the
    // surrounding header comment per CLAUDE.md "No source cites in
    // user-visible strings".
    m_resetPaValuesButton->setToolTip(tr(
        "Reset peak/min tracking on the PA Values page."));
    connect(m_resetPaValuesButton, &QPushButton::clicked, this,
            &PaWattMeterPage::resetPaValuesRequested);
    contentLayout()->insertWidget(contentLayout()->count() - 1, m_resetPaValuesButton);
}

void PaWattMeterPage::buildBandCorrection(RadioModel* radio)
{
    auto* ctrl = &radio->calibrationControllerMutable();
    m_correctionGroup = new QGroupBox(tr("Watt Meter Correction by Band"), this);
    m_correctionGroup->setObjectName(QStringLiteral("wattMeterCorrectionGroup"));
    auto* layout = new QVBoxLayout(m_correctionGroup);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    auto* note = new QLabel(tr(
        "The watts shown on a band are multiplied by its number, so they can match a "
        "wattmeter you trust. Below 1.00 lowers the reading. Forward and reflected power "
        "change together, so SWR stays the same, and so does the power you transmit.\n"
        "To set a band, put 1.00 in its box and transmit into a dummy load. Divide your "
        "wattmeter's watts by the watts shown in NereusSDR and enter the result."),
        m_correctionGroup);
    note->setWordWrap(true);
    layout->addWidget(note);

    m_correctionReason = new QLabel(m_correctionGroup);
    m_correctionReason->setObjectName(QStringLiteral("wattMeterCorrectionUnavailableNote"));
    m_correctionReason->setWordWrap(true);
    m_correctionReason->hide();
    layout->addWidget(m_correctionReason);

    // Three bands to a row, so the smallest Setup window shows them all
    // without scrolling sideways.
    constexpr int kBandsPerRow = 3;
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(6);
    for (int i = 0; i < PaBandCorrection::kBandCount; ++i) {
        const Band band = static_cast<Band>(i);
        auto* spin = new QDoubleSpinBox(m_correctionGroup);
        spin->setObjectName(QStringLiteral("wattMeterCorrection%1").arg(bandKeyName(band)));
        spin->setRange(PaBandCorrection::kMinimum, PaBandCorrection::kMaximum);
        spin->setSingleStep(PaBandCorrection::kStep);
        spin->setDecimals(PaBandCorrection::kDecimals);
        spin->setKeyboardTracking(false);
        NumberBoxGuard::attach(spin);
        spin->setAccessibleName(tr("Watt meter correction, %1").arg(bandLabel(band)));
        const int row = i / kBandsPerRow;
        const int column = (i % kBandsPerRow) * 2;
        auto* label = new QLabel(bandLabel(band), m_correctionGroup);
        label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        label->setBuddy(spin);
        grid->addWidget(label, row, column);
        grid->addWidget(spin, row, column + 1);
        m_correctionSpins[static_cast<std::size_t>(i)] = spin;
        m_correctionLabels[static_cast<std::size_t>(i)] = label;
        connect(spin, &QDoubleSpinBox::valueChanged, this, [ctrl, band](double k) {
            ctrl->setWattMeterCorrection(band, k);
            ctrl->save();
        });
        // A number typed and left as it was: any refresh it held back.
        connect(spin, &QDoubleSpinBox::editingFinished, this,
                &PaWattMeterPage::refreshBandCorrection);
    }
    grid->setColumnStretch(kBandsPerRow * 2, 1);
    layout->addLayout(grid);

    m_correctionResetButton = new QPushButton(tr("Reset to defaults"), m_correctionGroup);
    m_correctionResetButton->setObjectName(QStringLiteral("wattMeterCorrectionReset"));
    m_correctionResetButton->setAutoDefault(false);
    connect(m_correctionResetButton, &QPushButton::clicked, this, [ctrl]() {
        ctrl->resetWattMeterCorrections();
        ctrl->save();
    });
    layout->addWidget(m_correctionResetButton, 0, Qt::AlignLeft);
    contentLayout()->insertWidget(contentLayout()->count() - 1, m_correctionGroup);

    connect(ctrl, &CalibrationController::wattMeterCorrectionsChanged,
            this, &PaWattMeterPage::refreshBandCorrection);
    connect(radio, &RadioModel::wattMeterCorrectionAvailabilityChanged,
            this, &PaWattMeterPage::refreshBandCorrection);
    refreshBandCorrection();
}

void PaWattMeterPage::refreshBandCorrection()
{
    RadioModel* const radio = model();
    if (radio == nullptr || m_correctionGroup == nullptr) {
        return;
    }
    const CalibrationController& ctrl = radio->calibrationController();
    QString reason = radio->wattMeterCorrectionUnavailableReason();
    const bool coreHasIt = reason.isEmpty();
    if (coreHasIt && !m_paTablePermitted) {
        reason = m_paTableReason;
    } else if (coreHasIt && !ctrl.hasRadio()) {
        reason = tr("Connect to a radio to change this.");
    }
    // The window's own reason is said once for the whole page (SetupDialog).
    const QString shown = m_paTablePermitted ? reason : QString();
    m_correctionReason->setText(shown);
    m_correctionReason->setVisible(!shown.isEmpty());
    for (int i = 0; i < PaBandCorrection::kBandCount; ++i) {
        QDoubleSpinBox* spin = m_correctionSpins[static_cast<std::size_t>(i)];
        const Band band = static_cast<Band>(i);
        const QSignalBlocker blocker(spin);
        // An older Core corrects nothing. A number being typed stays.
        if (!reason.isEmpty() || !NumberBoxGuard::isBeingTyped(spin)) {
            spin->setValue(coreHasIt ? ctrl.wattMeterCorrection(band) : PaBandCorrection::kNone);
        }
        spin->setEnabled(reason.isEmpty());
        // The band's name dims with its box, as the rows above do.
        m_correctionLabels[static_cast<std::size_t>(i)]->setEnabled(reason.isEmpty());
        spin->setToolTip(reason.isEmpty()
            ? tr("The watts shown on %1 are multiplied by this number.").arg(bandLabel(band))
            : reason);
    }
    m_correctionResetButton->setEnabled(reason.isEmpty());
    m_correctionResetButton->setToolTip(reason.isEmpty()
        ? tr("Puts back the numbers this radio starts with. An Anvelina PRO III starts "
             "with 0.91 on 160 m, 0.92 on 80 m and 0.96 on 40 m. Everything else is 1.00.")
        : reason);
}

// Phase 8 (#167) — PaWattMeterPage capability gate.
//
// From Thetis comboRadioModel_SelectedIndexChanged (setup.cs:19812-20310
// [v2.10.3.13+501e3f51]) — per-SKU PA tab visibility. The Thetis Watt Meter
// tab visibility is page-level: hidden when the connected board lacks PA
// hardware. Implemented here by toggling the PaCalibrationGroup + the
// chkPAValues toggle + Reset PA Values button; the page itself is hidden by
// SetupDialog when the parent PA category goes hidden (caps.isRxOnlySku
// or !caps.hasPaProfile).
void PaWattMeterPage::setTransmitSettingsPermittedAt(int version, bool permitted,
                                                     const QString& reason)
{
    // R-R3-46 / R-R3-49 (parity Task 6): the PA forward-power table
    // (hardware/<mac>/paCalibration/...) is taken by the Core on or off the
    // air, as Thetis has no transmit rule for it; a point changed while the
    // radio transmits reaches the meter once it is back on receive. Show PA
    // Values and Reset PA Values are this window's own.
    if (version != 6 || !m_paCalGroup) {
        return;
    }
    m_paTablePermitted = permitted;
    m_paTableReason = reason.isEmpty() ? IStationLink::transmitSettingsUnavailableReason()
                                       : reason;
    gateTransmitControls({m_paCalGroup}, permitted, m_paTableReason);
    refreshBandCorrection();
}

void PaWattMeterPage::applyCapabilityVisibility(const BoardCapabilities& caps)
{
    // The PaCalibrationGroup auto-rebuilds via paCalProfileChanged when the
    // controller swaps board classes. We additionally hide it when the
    // connected board reports no PA support — this is the live cal-spinbox
    // editor and there is nothing to calibrate without an integrated PA.
    // Without a table yet the group has no rows; populate() shows it when
    // the table arrives.
    if (m_paCalGroup) {
        const bool hasTable = model() && model()->calibrationControllerMutable().paCalProfile().boardClass
            != PaCalBoardClass::None;
        m_paCalGroup->setVisible(caps.hasPaProfile && hasTable);
    }
    if (m_correctionGroup) {
        m_correctionGroup->setVisible(caps.hasPaProfile);
    }
    if (m_showPaValuesCheck) {
        m_showPaValuesCheck->setVisible(caps.hasPaProfile);
    }
    if (m_resetPaValuesButton) {
        m_resetPaValuesButton->setVisible(caps.hasPaProfile);
    }
}

#ifdef NEREUS_BUILD_TESTS
bool PaWattMeterPage::showPaValuesCheckedForTest() const
{
    return m_showPaValuesCheck && m_showPaValuesCheck->isChecked();
}

void PaWattMeterPage::clickResetPaValuesForTest()
{
    if (m_resetPaValuesButton) {
        m_resetPaValuesButton->click();
    }
}
#endif

// ── PaValuesPage ─────────────────────────────────────────────────────────────
//
// NereusSDR-spin: Thetis embeds panelPAValues (setup.designer.cs:51155-51177
// [v2.10.3.13]) inside its Watt Meter tab — a 11-field readout block (calibrated
// FWD power, raw FWD power, REV power, SWR, DC volts, drive power, drive-FWD
// ADC, FWD ADC, REV ADC, FWD voltage, REV voltage) plus a Reset button gated
// on chkPAValues.  We promote it to a dedicated page so live telemetry can be
// enriched without crowding the cal-point editor.
//
// Phase 4 binds the page to two upstream signal sources:
//
//   * RadioStatus  — calibrated FWD power, REV power, SWR, PA current,
//                    PA temperature.  RadioStatus aggregates the fwd/rev/swr
//                    triple into a single powerChanged(fwd, rev, swr) signal,
//                    so the FWD-calibrated, REV-power, and SWR labels all
//                    subscribe to the same signal.
//   * RadioConnection — supply volts, raw FWD/REV ADC counts (via the unified
//                    paTelemetryUpdated signal), and ADC overflow events.
//
// Phase 5B (#167) closes the four panelPAValues label gaps:
//
//   * Raw FWD power (W)  — scaled via PaTelemetryScaling::scaleFwdPowerWatts
//     (Phase 1 Agent 1B; Thetis textPAFwdPower).
//   * Drive (W)          — slider position from TransmitModel::power().
//                          Thetis textDrivePower shows averaged exciter
//                          drive (mW) — NereusSDR uses the slider in W
//                          since it's already what the user just set.
//   * FWD voltage (V)    — PaTelemetryScaling::scaleFwdRevVoltage
//                          (Thetis textFwdVoltage).
//   * REV voltage (V)    — same scaler reused per Phase 1B's combined-API
//                          design note (Thetis textRevVoltage).
//
// Plus running peak/min tracking on six telemetry values (FWD calibrated /
// REV / SWR / PA current / PA temperature / supply volts) and a Reset
// button.  Reset clears peak/min back to the current value, mirroring the
// semantic (not the literal text-clear) of Thetis btnResetPAValues_Click
// at setup.cs:16346-16357 [v2.10.3.13].  The public resetPaValues() slot
// is intended to be cross-wired to Phase 5A's PaWattMeterPage::
// resetPaValuesRequested signal at SetupDialog construction time.
//
// All connect() calls capture `this` and Qt auto-disconnects on destruction.
PaValuesPage::PaValuesPage(RadioModel* model, QWidget* parent)
    : SetupPage(QStringLiteral("PA Values"), model, parent)
{
    // Per STYLEGUIDE.md and StyleConstants.h conventions.
    // Apply the canonical dark page palette. QGroupBox titles + the embedded
    // MetricLabel widgets inherit consistent typography from this rule.
    Style::applyDarkPageStyle(this);

    if (!model) {
        // Model-less preview path: render a brief hint label so the page
        // doesn't ship as an empty widget when Setup is opened before a
        // RadioModel is wired (mirrors the PaWattMeterPage fallback).
        // Source: Thetis panelPAValues setup.designer.cs:51155-51177 [v2.10.3.13]
        auto* lbl = buildPlaceholderLabel(QStringLiteral(
            "PA Values -- requires a connected radio."));
        contentLayout()->insertWidget(contentLayout()->count() - 1, lbl);
        return;
    }

    // ── Group: Power ──────────────────────────────────────────────────────
    // Calibrated FWD (post-CalibratedPAPower) + raw FWD + REV + SWR + drive.
    // From Thetis panelPAValues setup.designer.cs:51155-51177 [v2.10.3.13]:
    //   textCaldFwdPower / textPAFwdPower / textPARevPower / textSWR /
    //   textDrivePower.
    auto* powerGroup  = new QGroupBox(QStringLiteral("Power"), this);
    auto* powerForm   = new QFormLayout(powerGroup);
    m_fwdCalibratedLabel = new MetricLabel(QStringLiteral("FWD (cal)"),
                                           QStringLiteral("0.00 W"), powerGroup);
    m_fwdCalibratedLabel->setProperty("nereusSetupId", "pa.values.forwardCalibrated");
    // Phase 5B (#167) — Raw FWD power label, scaled from raw ADC counts via
    // PaTelemetryScaling helpers (Phase 1B).
    // From Thetis panelPAValues textPAFwdPower setup.designer.cs:51155-51177
    // [v2.10.3.13] — `alex_fwd.ToString("f1") + " W"` at console.cs:24670.
    m_fwdRawLabel        = new MetricLabel(QStringLiteral("FWD (raw)"),
                                           QStringLiteral("0.00 W"), powerGroup);
    m_fwdRawLabel->setProperty("nereusSetupId", "pa.values.forwardRawPower");
    m_revPowerLabel      = new MetricLabel(QStringLiteral("REV"),
                                           QStringLiteral("0.00 W"), powerGroup);
    m_revPowerLabel->setProperty("nereusSetupId", "pa.values.reflectedPower");
    m_swrLabel           = new MetricLabel(QStringLiteral("SWR"),
                                           QStringLiteral("1.00"), powerGroup);
    m_swrLabel->setProperty("nereusSetupId", "pa.values.swr");
    // Phase 5B (#167) — Drive label, populated from TransmitModel::power().
    // From Thetis panelPAValues textDrivePower setup.designer.cs:51155-51177
    // [v2.10.3.13] — Thetis renders averaged exciter drive in mW; NereusSDR
    // uses the slider position in W (it's already what the user just set
    // and the slider 0..100 maps directly to watts on most boards).
    m_driveLabel         = new MetricLabel(QStringLiteral("Drive"),
                                           QStringLiteral("0 W"), powerGroup);
    m_driveLabel->setProperty("nereusSetupId", "pa.values.drive");
    powerForm->addRow(QStringLiteral("Forward (calibrated):"), m_fwdCalibratedLabel);
    powerForm->addRow(QStringLiteral("Forward (raw):"),        m_fwdRawLabel);
    powerForm->addRow(QStringLiteral("Reflected:"),            m_revPowerLabel);
    powerForm->addRow(QStringLiteral("SWR:"),                  m_swrLabel);
    powerForm->addRow(QStringLiteral("Drive:"),                m_driveLabel);
    contentLayout()->insertWidget(contentLayout()->count() - 1, powerGroup);

    // ── Group: PA Telemetry ───────────────────────────────────────────────
    auto* paGroup = new QGroupBox(QStringLiteral("PA Telemetry"), this);
    auto* paForm  = new QFormLayout(paGroup);
    m_paCurrentLabel   = new MetricLabel(QStringLiteral("PA I"),
                                         QStringLiteral("0.00 A"), paGroup);
    m_paCurrentLabel->setProperty("nereusSetupId", "pa.values.paCurrent");
    m_paTempLabel      = new MetricLabel(QStringLiteral("PA T"),
                                         QStringLiteral("0.0 \u00B0C"), paGroup);
    // R-IOS-18: the Setup description's id for the temperature readout.
    m_paTempLabel->setProperty("nereusSetupId", "pa.values.paTemperature");
    m_supplyVoltsLabel = new MetricLabel(QStringLiteral("V"),
                                         QStringLiteral("0.0 V"), paGroup);
    m_supplyVoltsLabel->setProperty("nereusSetupId", "pa.values.dcVoltage");
    // Phase 5B (#167) — FWD/REV RF voltage labels, derived from raw ADC
    // via PaTelemetryScaling::scaleFwdRevVoltage (Phase 1B).
    // From Thetis panelPAValues textFwdVoltage / textRevVoltage at
    // setup.designer.cs:51155-51177 [v2.10.3.13] — `volts.ToString("f2") + " V"`
    // at console.cs:25068 / :25002.
    m_fwdVoltageLabel  = new MetricLabel(QStringLiteral("FWD V"),
                                         QStringLiteral("0.00 V"), paGroup);
    m_fwdVoltageLabel->setProperty("nereusSetupId", "pa.values.forwardVoltage");
    m_revVoltageLabel  = new MetricLabel(QStringLiteral("REV V"),
                                         QStringLiteral("0.00 V"), paGroup);
    m_revVoltageLabel->setProperty("nereusSetupId", "pa.values.reflectedVoltage");
    m_adcOverloadLabel = new MetricLabel(QStringLiteral("ADC OVF"),
                                         QStringLiteral("No"), paGroup);
    m_adcOverloadLabel->setProperty("nereusSetupId", "pa.values.adcOverload");
    paForm->addRow(QStringLiteral("PA Current:"),     m_paCurrentLabel);
    paForm->addRow(QStringLiteral("PA Temperature:"), m_paTempLabel);
    // Group A follow-up (group B fix wave): the AIN6 reading carries
    // Thetis's name for it. On MkII-class boards (the G2) it is not the
    // 13.8 V supply (RadioConnection::handleSupplyRaw).
    // From Thetis setup.designer.cs:51365 [v2.10.3.15]
    //   this.labelTS254.Text = "DC Voltage";
    // That label ships hidden; the reading itself carries the name in
    // Thetis's own computation of it (parity mini-round):
    // From Thetis console.cs:24782 [v2.10.3.15]
    //   public float computeHermesDCVoltage()
    //   ... int adc = NetworkIO.getHermesDCVoltage();
    paForm->addRow(QStringLiteral("DC Voltage:"), m_supplyVoltsLabel);
    paForm->addRow(QStringLiteral("FWD Voltage:"),    m_fwdVoltageLabel);
    paForm->addRow(QStringLiteral("REV Voltage:"),    m_revVoltageLabel);
    paForm->addRow(QStringLiteral("ADC Overload:"),   m_adcOverloadLabel);
    contentLayout()->insertWidget(contentLayout()->count() - 1, paGroup);

    // ── Group: Raw ADC Values ─────────────────────────────────────────────
    auto* adcGroup = new QGroupBox(QStringLiteral("Raw ADC Values"), this);
    auto* adcForm  = new QFormLayout(adcGroup);
    m_fwdAdcLabel = new MetricLabel(QStringLiteral("FWD"),
                                    QStringLiteral("0"), adcGroup);
    m_fwdAdcLabel->setProperty("nereusSetupId", "pa.values.forwardAdc");
    m_revAdcLabel = new MetricLabel(QStringLiteral("REV"),
                                    QStringLiteral("0"), adcGroup);
    m_revAdcLabel->setProperty("nereusSetupId", "pa.values.reflectedAdc");
    adcForm->addRow(QStringLiteral("FWD ADC:"), m_fwdAdcLabel);
    adcForm->addRow(QStringLiteral("REV ADC:"), m_revAdcLabel);
    contentLayout()->insertWidget(contentLayout()->count() - 1, adcGroup);

    // ── Reset Peak/Min button ────────────────────────────────────────────
    // Mirrors Thetis btnResetPAValues setup.cs:16346-16357 [v2.10.3.13].
    // Thetis clears the textbox text strings; NereusSDR's spin tracks
    // running peak/min and resets those to the current value (more useful
    // than blanking the display since the live value is still meaningful).
    auto* resetRow    = new QWidget(this);
    auto* resetLayout = new QHBoxLayout(resetRow);
    resetLayout->setContentsMargins(0, 0, 0, 0);
    resetLayout->addStretch(1);
    m_resetButton = new QPushButton(tr("Reset Peak/Min"), resetRow);
    m_resetButton->setToolTip(tr("Reset running peak/min trackers to current values."));
    m_resetButton->setProperty("nereusSetupId", "pa.values.resetPeakMin");
    resetLayout->addWidget(m_resetButton);
    contentLayout()->insertWidget(contentLayout()->count() - 1, resetRow);

    connect(m_resetButton, &QPushButton::clicked,
            this, &PaValuesPage::resetPaValues);

    // ── RadioStatus subscriptions ─────────────────────────────────────────
    // RadioStatus aggregates fwd/rev/swr into a single powerChanged signal,
    // so we subscribe once and update all three labels in the slot.
    // Phase 5B (#167) — also feeds peak/min tracking and re-renders with
    // the (P / M) annotation.
    RadioStatus& rs = model->radioStatus();

    connect(&rs, &RadioStatus::powerChanged, this,
            [this, model](double fwdW, double revW, double swr) {
                if (model->paReadingsFromCore()) { return; }  // see the ctor's end
                applyPowerReadings(fwdW, revW, swr);
            });

    // R-R3-32 / R-R3-46 (parity Task 6): PA current, PA temperature and
    // supply volts come from the one PA reading source,
    // RadioModel::paReadings() (the Core's in a remote window), an absent
    // reading shown as unavailable.
    connect(model, &RadioModel::paReadingsChanged,
            this, &PaValuesPage::refreshPaReadings);

    // Live re-format on °C / °F toggle without waiting for the next
    // telemetry sample — the peak/min trackers stay in their canonical
    // °C representation; formatPaTempWithPeakMin converts at format time.
    connect(&PaTempUnitNotifier::instance(),
            &PaTempUnitNotifier::unitChanged, this,
            [this](PaTempUnit /*unit*/) {
        if (m_paTempLabel && m_paTempPresent) {
            m_paTempLabel->setValue(
                formatPaTempWithPeakMin(m_paTempCurrent, m_paTempPeakMin));
        }
    });

    // Populate from current state so the page renders meaningful values
    // even when no signal has fired yet (e.g. opened mid-session after
    // telemetry has already settled).  Peak/min trackers stay at ±inf
    // sentinel values until a real signal lands; formatWithPeakMin omits
    // the (P/M) annotation in that case for a clean first-render.
    m_fwdCurrent       = rs.forwardPowerWatts();
    m_revCurrent       = rs.reflectedPowerWatts();
    m_swrCurrent       = rs.swrRatio();
    m_fwdCalibratedLabel->setValue(formatWithPeakMin(
        m_fwdCurrent, m_fwdPeakMin, QStringLiteral(" W"), 2));
    m_revPowerLabel->setValue(formatWithPeakMin(
        m_revCurrent, m_revPeakMin, QStringLiteral(" W"), 2));
    m_swrLabel->setValue(formatWithPeakMin(
        m_swrCurrent, m_swrPeakMin, QString(), 2));
    refreshPaReadings();

    // ── TransmitModel drive subscription (Phase 5B #167) ─────────────────
    // The Drive label tracks the user's TX power slider position via
    // TransmitModel::powerChanged.  Render the current value at
    // construction time too so the label isn't empty for new pages.
    TransmitModel& tx = model->transmitModel();
    auto renderDrive = [this](int watts) {
        if (m_driveLabel) {
            m_driveLabel->setValue(QString::number(watts) + QStringLiteral(" W"));
        }
    };
    connect(&tx, &TransmitModel::powerChanged, this, renderDrive);
    renderDrive(tx.power());

    // ── RadioConnection subscriptions ─────────────────────────────────────
    // Connection may be null at construction time (no active radio); the
    // capture-by-this lambdas + Qt auto-disconnect will keep us safe even if
    // the connection gets replaced later (PaSetupPages reconstructs each
    // time SetupDialog opens, so a stale page will be destroyed first).
    auto* conn = model->connection();
    if (conn) {
        // Capture HPSDRModel by value so the lambda survives any later
        // hardware-profile swap (PaValuesPage reconstructs on Setup-open
        // anyway; this is just defensive against mid-page-life swaps).
        const HPSDRModel hpsdrModel = model->hardwareProfile().model;

        // About 1 s of the status frames a keyed radio sends, one per ms.
        constexpr std::size_t kStatusFramesHeld = 1024;
        struct RawPower { quint16 fwdRaw{0}, revRaw{0}; };
        const auto readings = makeEventBacklog<RawPower>(
                this, kStatusFramesHeld, [this, hpsdrModel](const RawPower& raw) {
                    applyRawAdc(hpsdrModel, raw.fwdRaw, raw.revRaw,
                                this->model()->rawForwardPowerWatts(raw.fwdRaw));
                });
        connect(conn, &RadioConnection::paTelemetryUpdated, this,
                [readings](quint16 fwdRaw, quint16 revRaw,
                           quint16 /*exciterRaw*/, quint16 /*userAdc0*/,
                           quint16 /*userAdc1*/,   quint16 /*supply*/) {
                    // Connection thread: takes no lock.
                    readings->push({fwdRaw, revRaw});
                }, Qt::DirectConnection);

        constexpr std::size_t kOverflowsHeld = 256;
        const auto overflows = makeEventBacklog<int>(
                this, kOverflowsHeld, [this](int adc) {
                    if (m_adcOverloadLabel) {
                        m_adcOverloadLabel->setValue(
                            QStringLiteral("Yes (ADC %1)").arg(adc));
                    }
                    // Auto-clear after 2 s.  A real overload re-fires
                    // continuously while present, so the "No" state will
                    // only stick once the radio has settled.
                    QTimer::singleShot(2000, this, [this]() {
                        if (m_adcOverloadLabel) {
                            m_adcOverloadLabel->setValue(QStringLiteral("No"));
                        }
                    });
                });
        connect(conn, &RadioConnection::adcOverflow, this,
                [overflows](int adc) {
                    // Connection thread: takes no lock.
                    overflows->push(adc);
                }, Qt::DirectConnection);
    }

    // R-R3-32 / R-R3-46 (parity Task 6): in a remote window the power,
    // raw ADC and RF voltage readings are the Core's transmit readings.
    // R-R3-49 / R-R3-32 (parity Task 33): a Core at txReadingsVersion 1
    // sends them in `txState`; below it each says unavailable with the
    // reason rather than showing a 0 nothing measured.
    if (model->paReadingsFromCore()) {
        if (TransmitState* coreTx = model->stationTransmitState()) {
            // As the local page: power on each power reading, the raw
            // readings on each raw sample.
            connect(coreTx, &TransmitState::metersChanged, this, [this, coreTx]() {
                if (coreSendsTransmitReadings() && m_coreReadingsShown) {
                    applyPowerReadings(coreTx->forwardPowerWatts(),
                                       coreTx->reflectedPowerWatts(), coreTx->swr());
                }
            });
            connect(coreTx, &TransmitState::adcRawChanged, this, [this, model, coreTx]() {
                if (coreSendsTransmitReadings() && m_coreReadingsShown) {
                    applyRawAdc(model->hardwareProfile().model,
                                static_cast<quint16>(std::clamp<qint64>(coreTx->forwardAdcRaw(), 0, 65535)),
                                static_cast<quint16>(std::clamp<qint64>(coreTx->reflectedAdcRaw(), 0, 65535)),
                                coreRawForwardWatts());
                }
            });
        }
        connect(model, &RadioModel::stationTxReadingsVersionChanged, this,
                &PaValuesPage::refreshCoreTransmitReadings);
        // The Core's ADC overload, as its step attenuator reports it.
        if (StepAttenuatorFacade* stepAtt = model->stepAttFacade()) {
            connect(stepAtt, &StepAttenuatorFacade::overloadAdc0Changed, this,
                    [this](int) { refreshCoreAdcOverload(); });
            connect(stepAtt, &StepAttenuatorFacade::overloadAdc1Changed, this,
                    [this](int) { refreshCoreAdcOverload(); });
        }
        refreshCoreTransmitReadings();
    }
}

void PaValuesPage::applyPowerReadings(double fwdW, double revW, double swr)
{
    m_fwdCurrent = fwdW;
    m_revCurrent = revW;
    m_swrCurrent = swr;
    m_fwdPeakMin.update(fwdW);
    m_revPeakMin.update(revW);
    m_swrPeakMin.update(swr);
    if (m_fwdCalibratedLabel) {
        m_fwdCalibratedLabel->setValue(formatWithPeakMin(
            fwdW, m_fwdPeakMin, QStringLiteral(" W"), 2));
    }
    if (m_revPowerLabel) {
        m_revPowerLabel->setValue(formatWithPeakMin(
            revW, m_revPeakMin, QStringLiteral(" W"), 2));
    }
    if (m_swrLabel) {
        m_swrLabel->setValue(formatWithPeakMin(
            swr, m_swrPeakMin, QString(), 2));
    }
}

double PaValuesPage::coreRawForwardWatts()
{
    RadioModel* const radio = model();
    const TransmitState* tx = radio->stationTransmitState();
    // A Core at txReadingsVersion 2 sends the watts, corrected as its other
    // readings are; an older one corrects nothing.
    if (radio->stationTxReadingsVersion() >= 2) {
        return tx->forwardRawPowerWatts();
    }
    return scaleFwdPowerWatts(radio->hardwareProfile().model,
                              static_cast<quint16>(std::clamp<qint64>(tx->forwardAdcRaw(), 0, 65535)));
}

void PaValuesPage::applyRawAdc(HPSDRModel hpsdrModel, quint16 fwdRaw, quint16 revRaw,
                               double rawWatts)
{
    if (m_fwdAdcLabel) {
        m_fwdAdcLabel->setValue(QString::number(fwdRaw));
    }
    if (m_revAdcLabel) {
        m_revAdcLabel->setValue(QString::number(revRaw));
    }
    // Phase 5B (#167) — Raw FWD power label, scaled via
    // PaTelemetryScaling::scaleFwdPowerWatts (Phase 1B).
    // From Thetis console.cs computeAlexFwdPower
    // [v2.10.3.13] — the raw alex_fwd shown on
    // textPAFwdPower at console.cs:24670. The band's watt meter correction
    // is in it (RadioModel::rawForwardPowerWatts).
    if (m_fwdRawLabel) {
        m_fwdRawLabel->setValue(
            QString::number(rawWatts, 'f', 2)
            + QStringLiteral(" W"));
    }
    // Phase 5B (#167) — FWD/REV voltage labels.  Both use
    // the FWD-side scaler curve per Phase 1B's combined-API
    // design (REV-side per-board offset difference is below
    // the f2 UI display resolution).
    // From Thetis console.cs:25068 / :25002 [v2.10.3.13].
    if (m_fwdVoltageLabel) {
        const double v = scaleFwdRevVoltage(hpsdrModel, fwdRaw);
        m_fwdVoltageLabel->setValue(
            QString::number(v, 'f', 2)
            + QStringLiteral(" V"));
    }
    if (m_revVoltageLabel) {
        const double v = scaleFwdRevVoltage(hpsdrModel, revRaw);
        m_revVoltageLabel->setValue(
            QString::number(v, 'f', 2)
            + QStringLiteral(" V"));
    }
}

bool PaValuesPage::coreSendsTransmitReadings()
{
    RadioModel* const radio = model();
    return radio != nullptr && radio->paReadingsFromCore()
        && radio->stationTransmitState() != nullptr && radio->stationTxReadingsVersion() >= 1;
}

void PaValuesPage::refreshCoreTransmitReadings()
{
    RadioModel* const radio = model();
    if (radio == nullptr || !radio->paReadingsFromCore()) {
        return;
    }
    const QList<MetricLabel*> labels{m_fwdCalibratedLabel, m_fwdRawLabel, m_revPowerLabel,
                                     m_swrLabel, m_fwdVoltageLabel, m_revVoltageLabel,
                                     m_adcOverloadLabel, m_fwdAdcLabel, m_revAdcLabel};
    if (!coreSendsTransmitReadings()) {
        m_coreReadingsShown = false;
        const QString reason = TransmitState::txReadingNotSentText();
        for (MetricLabel* label : labels) {
            if (label) {
                label->setValue(tr("Unavailable"));
                label->setToolTip(reason);
            }
        }
        return;
    }
    const TransmitState* tx = radio->stationTransmitState();
    // As the local page does at construction, the readings the page opens
    // on are shown without starting the peak and minimum tracking; each
    // change after that is tracked (the handlers in the constructor).
    m_coreReadingsShown = true;
    m_fwdCurrent = tx->forwardPowerWatts();
    m_revCurrent = tx->reflectedPowerWatts();
    m_swrCurrent = tx->swr();
    m_fwdCalibratedLabel->setValue(formatWithPeakMin(
        m_fwdCurrent, m_fwdPeakMin, QStringLiteral(" W"), 2));
    m_revPowerLabel->setValue(formatWithPeakMin(
        m_revCurrent, m_revPeakMin, QStringLiteral(" W"), 2));
    m_swrLabel->setValue(formatWithPeakMin(
        m_swrCurrent, m_swrPeakMin, QString(), 2));
    const auto rawOf = [](qint64 v) {
        return static_cast<quint16>(std::clamp<qint64>(v, 0, 65535));
    };
    applyRawAdc(radio->hardwareProfile().model, rawOf(tx->forwardAdcRaw()),
                rawOf(tx->reflectedAdcRaw()), coreRawForwardWatts());
    refreshCoreAdcOverload();
    // R-R3-32: each says it is the Core's.
    for (MetricLabel* label : labels) {
        if (label) {
            label->setToolTip(tr("From the Core"));
        }
    }
}

void PaValuesPage::refreshCoreAdcOverload()
{
    RadioModel* const radio = model();
    if (!m_adcOverloadLabel || !coreSendsTransmitReadings()) {
        return;
    }
    // The Core's step attenuator reports each ADC's overload (0 none,
    // 1 yellow, 2 red); either one overloaded reads as the local page's
    // "Yes (ADC n)" does, until it clears.
    const StepAttenuatorFacade* stepAtt = radio->stepAttFacade();
    if (stepAtt == nullptr) {
        m_adcOverloadLabel->setValue(tr("Unavailable"));
        return;
    }
    if (stepAtt->overloadAdc0() > 0) {
        m_adcOverloadLabel->setValue(QStringLiteral("Yes (ADC %1)").arg(0));
    } else if (stepAtt->overloadAdc1() > 0) {
        m_adcOverloadLabel->setValue(QStringLiteral("Yes (ADC %1)").arg(1));
    } else {
        m_adcOverloadLabel->setValue(QStringLiteral("No"));
    }
}

// ---------------------------------------------------------------------------
// resetPaValues — public slot (Phase 5B #167).
// Phase 8 (#167) — PaValuesPage capability gate.
//
// From Thetis comboRadioModel_SelectedIndexChanged (setup.cs:19812-20310
// [v2.10.3.13+501e3f51]) — per-SKU PA tab visibility. Thetis embeds
// panelPAValues inside the Watt Meter tab and gates it on chkPAValues
// (setup.cs:16342 [v2.10.3.13]). NereusSDR promotes the readout to a
// dedicated page; per-SKU visibility hides every MetricLabel + every
// QGroupBox child when caps.hasPaProfile=false. SetupDialog also hides
// the parent PA category when caps.isRxOnlySku, so this method only
// has to toggle the page's own children.
void PaValuesPage::applyCapabilityVisibility(const BoardCapabilities& caps)
{
    // Toggle every MetricLabel child in one pass — no PA telemetry to
    // display when the board has no integrated PA. findChildren walks
    // the entire descendant tree so child labels nested inside QGroupBoxes
    // are caught.
    const QList<MetricLabel*> rows = findChildren<MetricLabel*>();
    for (MetricLabel* row : rows) {
        if (row) {
            row->setVisible(caps.hasPaProfile);
        }
    }
    // Also hide the parent QGroupBox containers so the page is visually
    // quiet on PA-less boards (no empty group headings).
    const QList<QGroupBox*> groups = findChildren<QGroupBox*>();
    for (QGroupBox* g : groups) {
        if (g) {
            g->setVisible(caps.hasPaProfile);
        }
    }
    // Reset button is meaningless without telemetry; gate it too.
    if (m_resetButton) {
        m_resetButton->setVisible(caps.hasPaProfile);
    }

    // ── Per-label gating for volts/amps telemetry rows (D5) ──────────────
    // From Thetis clsHardwareSpecific.cs:245-264 [v2.10.3.15]:
    //   HasVolts: ANAN7000D / ANAN8000D / ANVELINAPRO3 / ANAN_G2E //N1GP G2E added
    //             / ANAN_G2 / ANAN_G2_1K / REDPITAYA
    //   HasAmps:  same set
    // Boards without on-board PA current/voltage sensors (e.g. ANAN100,
    // ORIONMKII) hide these specific rows even when hasPaProfile=true.
    // Applied after the hasPaProfile pass so the per-label gate narrows
    // further for boards that have a PA but no volts/amps sensors.
    if (caps.hasPaProfile) {
        if (m_paCurrentLabel) {
            // From Thetis clsHardwareSpecific.cs:255-264 [v2.10.3.15] HasAmps.
            // //N1GP G2E added (line 260)
            m_paCurrentLabel->setVisible(caps.hasPaAmpsTelemetry
                || (model() && model()->diySensorSectionVisible()) || m_paCurrentPresent);
        }
        if (m_supplyVoltsLabel) {
            // From Thetis clsHardwareSpecific.cs:245-254 [v2.10.3.15] HasVolts.
            // //N1GP G2E added (line 250)
            m_supplyVoltsLabel->setVisible(caps.hasPaVoltsTelemetry
                || (model() && model()->diySensorSectionVisible()) || m_supplyPresent);
        }
    }
}

// Mirrors Thetis btnResetPAValues_Click semantic at setup.cs:16346-16357
// [v2.10.3.13].  Thetis simply blanks the textbox text strings; NereusSDR's
// spin tracks running peak/min and resets each tracker to its current value
// (so the live readout stays meaningful while history clears).
// ---------------------------------------------------------------------------
void PaValuesPage::resetPaValues()
{
    // R-R3-32 (parity Task 6): take the latest PA readings first, so each
    // tracker restarts at the live value rather than a stale one.
    refreshPaReadings();
    m_fwdPeakMin.reset(m_fwdCurrent);
    m_revPeakMin.reset(m_revCurrent);
    m_swrPeakMin.reset(m_swrCurrent);
    m_paCurrentPeakMin.reset(m_paCurrentCurrent);
    m_paTempPeakMin.reset(m_paTempCurrent);
    m_supplyPeakMin.reset(m_supplyCurrent);

    // Re-render every tracked label so the (P/M) annotation collapses to
    // P==M==current — the reset is visible to the user immediately even
    // when telemetry is paused (e.g. radio disconnected).
    // R-R3-32 (parity Task 6): a remote window's power readings stay
    // unavailable (see the ctor's end).
    const bool powerFromCore = model() && model()->paReadingsFromCore()
        && !coreSendsTransmitReadings();
    if (m_fwdCalibratedLabel && !powerFromCore) {
        m_fwdCalibratedLabel->setValue(formatWithPeakMin(
            m_fwdCurrent, m_fwdPeakMin, QStringLiteral(" W"), 2));
    }
    if (m_revPowerLabel && !powerFromCore) {
        m_revPowerLabel->setValue(formatWithPeakMin(
            m_revCurrent, m_revPeakMin, QStringLiteral(" W"), 2));
    }
    if (m_swrLabel && !powerFromCore) {
        m_swrLabel->setValue(formatWithPeakMin(
            m_swrCurrent, m_swrPeakMin, QString(), 2));
    }
    // R-R3-32 (parity Task 6): an absent PA reading stays unavailable.
    refreshPaReadings();
}

void PaValuesPage::refreshPaReadings()
{
    RadioModel* const radio = model();
    if (!radio) { return; }
    const RadioModel::PaReadings readings = radio->paReadings();
    const QString unavailable = tr("Unavailable");
    m_paCurrentPresent = readings.paCurrentAmps.has_value();
    m_paTempPresent = readings.paTemperatureCelsius.has_value();
    const auto row = radio->paRowVolts();
    const auto dcVolts = row.volts ? row.volts : readings.supplyVolts;
    const bool isDrain = row.volts.has_value() && !row.supply;
    // Supply and PA drain have independent ranges. Never compare them
    // in the same peak/min history after a fallback or reconnection.
    if (dcVolts && (!m_supplyPresent || m_voltageIsDrain != isDrain)) {
        m_supplyPeakMin.reset(*dcVolts);
    }
    m_voltageIsDrain = isDrain;
    m_supplyPresent = dcVolts.has_value();
    if (m_paCurrentPresent) {
        m_paCurrentCurrent = *readings.paCurrentAmps;
        m_paCurrentPeakMin.update(m_paCurrentCurrent);
    }
    if (m_paTempPresent) {
        m_paTempCurrent = *readings.paTemperatureCelsius;
        m_paTempPeakMin.update(m_paTempCurrent);
    }
    if (m_supplyPresent) {
        m_supplyCurrent = *dcVolts;
        m_supplyPeakMin.update(m_supplyCurrent);
    }
    if (m_paCurrentLabel) {
        m_paCurrentLabel->setValue(m_paCurrentPresent
            ? formatWithPeakMin(m_paCurrentCurrent, m_paCurrentPeakMin, QStringLiteral(" A"), 2)
            : unavailable);
    }
    if (m_paTempLabel) {
        m_paTempLabel->setValue(m_paTempPresent
            ? formatPaTempWithPeakMin(m_paTempCurrent, m_paTempPeakMin)
            : unavailable);
    }
    if (m_supplyVoltsLabel) {
        m_supplyVoltsLabel->setValue(m_supplyPresent
            ? formatWithPeakMin(m_supplyCurrent, m_supplyPeakMin, QStringLiteral(" V"), 1)
            : unavailable);
    }
    // R-R3-32: a remote window's readings are the Core's, and say so.
    const QString source = radio->paReadingsFromCore() ? tr("From the Core") : QString();
    for (MetricLabel* label : {m_paCurrentLabel, m_paTempLabel, m_supplyVoltsLabel}) {
        if (label) { label->setToolTip(source); }
    }
}

// ---------------------------------------------------------------------------
// formatWithPeakMin — render "current unit  (P peak / M min)".
// Annotation is omitted (just "current unit") when:
//   * peak/min are still at sentinel ±infinity values (no signal yet), OR
//   * peak == min == current (single sample, range hasn't opened up yet).
// This keeps fresh / single-sample readings clean and only surfaces the
// (P/M) annotation once the value has actually moved.
// ---------------------------------------------------------------------------
QString PaValuesPage::formatWithPeakMin(double current,
                                        const PeakMin& pm,
                                        const QString& unit,
                                        int precision)
{
    QString base = QString::number(current, 'f', precision) + unit;
    if (!pm.valid()) {
        return base;
    }
    // Compare formatted strings so we collapse "0.001 vs 0.002 at f0
    // precision" into a single annotation-free reading — the user can't
    // see the difference anyway.
    const QString peakStr = QString::number(pm.peak, 'f', precision);
    const QString minStr  = QString::number(pm.min,  'f', precision);
    if (peakStr == minStr) {
        return base;
    }
    return base
        + QStringLiteral("  (P ") + peakStr
        + QStringLiteral(" / M ") + minStr
        + QStringLiteral(")");
}

QString PaValuesPage::formatPaTempWithPeakMin(double currentC,
                                              const PeakMin& pmCelsius)
{
    const PaTempUnit unit = PaTempUnitNotifier::currentUnit();
    auto convert = [unit](double c) -> double {
        return (unit == PaTempUnit::Fahrenheit)
                   ? PaTempUnitNotifier::celsiusToFahrenheit(c)
                   : c;
    };
    const QString unitSuffix = (unit == PaTempUnit::Fahrenheit)
                                   ? QString::fromUtf8(" \xC2\xB0""F")
                                   : QString::fromUtf8(" \xC2\xB0""C");
    PeakMin convertedPm;
    if (pmCelsius.valid()) {
        // PeakMin's update() seeds the trackers; we set the converted
        // values directly so we don't have to clone the class. valid()
        // returns true once both peak and min have been set to non-
        // sentinel values, so once-valid stays valid through conversion.
        convertedPm.peak = convert(pmCelsius.peak);
        convertedPm.min  = convert(pmCelsius.min);
    }
    return formatWithPeakMin(convert(currentC), convertedPm, unitSuffix, 1);
}

#ifdef NEREUS_BUILD_TESTS
QString PaValuesPage::fwdCalibratedTextForTest() const
{
    return m_fwdCalibratedLabel ? m_fwdCalibratedLabel->value() : QString();
}

QString PaValuesPage::revPowerTextForTest() const
{
    return m_revPowerLabel ? m_revPowerLabel->value() : QString();
}

QString PaValuesPage::swrTextForTest() const
{
    return m_swrLabel ? m_swrLabel->value() : QString();
}

QString PaValuesPage::paCurrentTextForTest() const
{
    return m_paCurrentLabel ? m_paCurrentLabel->value() : QString();
}

QString PaValuesPage::paTempTextForTest() const
{
    return m_paTempLabel ? m_paTempLabel->value() : QString();
}

QString PaValuesPage::supplyVoltsTextForTest() const
{
    return m_supplyVoltsLabel ? m_supplyVoltsLabel->value() : QString();
}

QString PaValuesPage::fwdAdcTextForTest() const
{
    return m_fwdAdcLabel ? m_fwdAdcLabel->value() : QString();
}

QString PaValuesPage::revAdcTextForTest() const
{
    return m_revAdcLabel ? m_revAdcLabel->value() : QString();
}

QString PaValuesPage::adcOverloadTextForTest() const
{
    return m_adcOverloadLabel ? m_adcOverloadLabel->value() : QString();
}

// ── Phase 5B (#167) gap-fill test accessors ─────────────────────────────────
QString PaValuesPage::fwdRawTextForTest() const
{
    return m_fwdRawLabel ? m_fwdRawLabel->value() : QString();
}

QString PaValuesPage::driveTextForTest() const
{
    return m_driveLabel ? m_driveLabel->value() : QString();
}

QString PaValuesPage::fwdVoltageTextForTest() const
{
    return m_fwdVoltageLabel ? m_fwdVoltageLabel->value() : QString();
}

QString PaValuesPage::revVoltageTextForTest() const
{
    return m_revVoltageLabel ? m_revVoltageLabel->value() : QString();
}

QString PaValuesPage::fwdCalibratedPeakForTest() const
{
    if (!m_fwdPeakMin.valid()) {
        return QString();
    }
    return QString::number(m_fwdPeakMin.peak, 'f', 2) + QStringLiteral(" W");
}

QString PaValuesPage::fwdCalibratedMinForTest() const
{
    if (!m_fwdPeakMin.valid()) {
        return QString();
    }
    return QString::number(m_fwdPeakMin.min, 'f', 2) + QStringLiteral(" W");
}

void PaValuesPage::clickResetForTest()
{
    if (m_resetButton) {
        m_resetButton->click();
    } else {
        // Fall back to the slot directly — useful when the button-row
        // didn't construct (model-less preview path).
        resetPaValues();
    }
}

// D5 (ANAN-G2E port): visibility seams for amps/volts rows.
// From Thetis clsHardwareSpecific.cs:255-264 [v2.10.3.15] HasAmps.
// //N1GP G2E added (line 260 [v2.10.3.15])
bool PaValuesPage::isPaCurrentRowVisibleForTest() const
{
    return m_paCurrentLabel && m_paCurrentLabel->isVisibleTo(
               const_cast<PaValuesPage*>(this));
}
// From Thetis clsHardwareSpecific.cs:245-254 [v2.10.3.15] HasVolts.
// //N1GP G2E added (line 250 [v2.10.3.15])
bool PaValuesPage::isSupplyVoltsRowVisibleForTest() const
{
    return m_supplyVoltsLabel && m_supplyVoltsLabel->isVisibleTo(
               const_cast<PaValuesPage*>(this));
}
#endif

} // namespace NereusSDR
