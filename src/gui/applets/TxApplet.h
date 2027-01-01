#pragma once

// =================================================================
// src/gui/applets/TxApplet.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/console.cs — chkMOX_CheckedChanged2
//   (29311-29678 [v2.10.3.13]) and chkTUN_CheckedChanged (29978-30157
//   [v2.10.3.13]); original licence from Thetis source is included below.
//
// Layout from AetherSDR TxApplet.{h,cpp} (GPLv3, see AetherSDR attribution
// block below).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-28 - takeTransmitSliceBand: the unkey carries the band. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - AMP, beside TUNE: the output pins ticked for an amplifier
//                 (RadioModel::requestOutputAmp). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-25 - The audio stage lights row and its panel menu switch
//                (setStageLightsAvailable, audioChainRequested), off by
//                default. Idea by Joe Torrey (WD5Y). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-22 - applyVoiceLock: VOICE is locked with TUNE and MOX. J.J.
//                 Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-13 - Reversible compact dock layout by J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-11-16 - VOICE in each keying row (recording plan Task 12): a
//                VoiceButton per row, gated as TUNE and MOX are, and
//                voiceButton(), voiceKeyerPanelRequested and voiceRefused.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-21 - A copy of a row made after the gates starts as gated as the
//                applet's own; a preview of a row is inert. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-20 - connectRow: a row's connection ends with the row or the
//                applet, whichever goes first. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-10-20 - The rows as independent container content: per-row
//                wireXSect() methods, the list of copies (QPointers) and the
//                margins a copy gives itself. Brian Sutton, AI-assisted via
//                OpenCode.
//   2026-10-18 - applyDriveSourceGate; setPowerByBandPermitted removed (the
//                 sliders no longer write the tune drive source). J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-12 - Shared accessory display readings and independent legal
//                 marker / display scale by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-09 - PC mic status for the transmit badge (native audio plan
//                Task 20; R-AUD-24, R-AUD-09, R-AUD-13). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-10-02  J.J. Boyd / KG4VCF. TX letters share the guarded flag
//                Take and select action, with current access and target
//                lifetime checks. AI-assisted via OpenAI Codex.
//   2026-04-16 — Ported/adapted in C++20/Qt6 for NereusSDR by
//                 J.J. Boyd (KG4VCF), with AI-assisted transformation
//                 via Anthropic Claude Code.
//                 Layout pattern from AetherSDR `src/gui/TxApplet.{h,cpp}`.
//                 Wiring deferred to Phase 3M.
//   2026-04-26 — Phase 3M-1a H.3: TUNE/MOX/Tune-Power/RF-Power deep-wired.
//                 Out-of-phase controls hidden with TODO comments.
//                 syncFromModel() activates. setCurrentBand(Band) added for
//                 tune-power slider sync on band change.
//   2026-04-28 — Phase 3M-1b J.2: VOX toggle button added below Tune Power.
//                 Checkable, green border when active. Bidirectional with
//                 TransmitModel::voxEnabled (default false; does NOT persist).
//                 Right-click opens VoxSettingsPopup with 3 sliders for
//                 threshold/gain/hang-time.
//                 (REMOVED 2026-05-03 — see 3M-3a-iii Task 16 entry below.)
//   2026-04-28 — Phase 3M-1b J.3: MON toggle button + monitor volume slider
//                 added below VOX. Bidirectional with TransmitModel::monEnabled
//                 and TransmitModel::monitorVolume (default 0.5f). Mic-source
//                 badge added above the gauges (read-only, "PC mic"/"Radio mic").
//   2026-04-28 — Phase 3M-1b K.2: MOX button tooltip override on DSP mode change.
//                 tooltipForMode(DSPMode) returns a static tooltip string that
//                 reflects the deferred-phase reason for CW and AM/FM/SAM/DSB/DRM,
//                 or the normal "Manual transmit (MOX)" for allowed modes.
//                 onMoxModeChanged(DSPMode) slot wired to SliceModel::dspModeChanged
//                 via RadioModel in wireControls(). Closes Phase K.
//   2026-04-28 — Phase 3M-1b (relocation): Mic Gain slider row (J.1) removed.
//                 Relocated to PhoneCwApplet (#5 slot) per JJ feedback.
//                 PhoneCwApplet now owns micGainDb wiring and mic level gauge.
//   2026-04-29 — Phase 3M-1c J.1+J.2: TX Profile combo wired to MicProfileManager
//                 (left-click selects, right-click → Setup → TX Profile via
//                 txProfileMenuRequested signal); 2-TONE button wired to
//                 TwoToneController (mirrors Thetis chk2TONE_CheckedChanged at
//                 console.cs:44728-44760 [v2.10.3.13]).  Both bind via raw-
//                 pointer setters that Phase L's MainWindow wiring populates.
//   2026-04-30 — Phase 3M-3a-ii Batch 6 (Task F + A): PROC button enabled and
//                 bidirectionally wired to TransmitModel::cpdrOn (mirrors WDSP
//                 SetTXACompressorRun via TxChannel; see Thetis frmCFCConfig
//                 dynamics + console.cs:36430 cpdrOn global state).  CFC button
//                 added next to PROC: bidirectional with TransmitModel::cfcEnabled,
//                 right-click opens TxCfcDialog (modeless, mirrors TxEqDialog
//                 launch pattern).  requestOpenCfcDialog() public slot exposed so
//                 CfcSetupPage's [Configure CFC bands…] button can route through
//                 the same dialog instance.
//   2026-04-30 — Phase 3M-3a-ii post-bench cleanup (Batch 6 H): PROC button
//                 removed from TxApplet (was a duplicate — PhoneCwApplet had an
//                 un-wired PROC button + slider since 3I-3 NyiOverlay-marked).
//                 PROC wiring moved to PhoneCwApplet; row drops to [LEV][EQ][CFC].
//   2026-05-02 — Plan 4 Cluster C (Task 4 / D2+D3+D9-status): TX BW spinbox
//                 row + status label added.  See TxApplet.cpp for details.
//   2026-05-03 — Phase 3M-3a-iii Task 16: VOX toggle button removed from TxApplet
//                 (was a duplicate — PhoneCwApplet now owns the canonical VOX
//                 surface as part of the 3M-3a-iii Phone-tab DEXP/VOX wiring).
//                 Same dedup pattern as 3M-3a-ii PROC cleanup.  VoxSettingsPopup
//                 widget retired alongside (no remaining callers).
//   2026-05-04 — Phase 3M-3a-iii bench polish: VOX row relocated from
//                 PhoneCwApplet (Phone tab Control #10) back to TxApplet as
//                 a full row directly under TUNE/MOX (Option B).  Operators
//                 want the VOX engage surface next to MOX/TUNE on the right
//                 pane where they engage TX, not buried on the Phone tab.
//                 The full row moves as a unit: [VOX btn][threshold slider
//                 + DexpPeakMeter strip][threshold value label][Hold slider]
//                 [Hold value label].  Right-click on VOX still opens
//                 Setup → Transmit → DEXP/VOX (mirrors PhoneCwApplet's DEXP
//                 button pattern).  100 ms VOX peak-meter poller moves with
//                 the row.  DEXP row stays on PhoneCwApplet — only VOX moves.
//   2026-09-22 — Routed the PS-A toggle through RadioModel's shared
//                 PureSignalSessionFacade for local and remote sessions.
//   2026-09-24 : R-R3-45: Speakers / Headphones choice for MON on the MON
//                 row, with a plain notice when the headphones are chosen
//                 and not open. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-24 : R-R3-49 (parity Task 1): setTransmitSettingsPermitted.
//                 RF Power and the TX filter low and high follow the
//                 transmit settings gate in a remote window; the keying
//                 controls keep setTransmitPermitted. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-24 : R-R3-49 (parity Task 2): setTransmitChainSettingsPermitted
//                 for Tune Power, the VOX level and delay, MON, its level
//                 and output, LEV, EQ and CFC. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-25 : R-R3-49 (parity Task 3): setTxProfilePermitted for the
//                 profile combo, which picks the Core's profiles in a
//                 remote window. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-25 : R-R3-49 (parity Task 4): setTxProcessingPermitted for the
//                 CFC dialog; the EQ and CFC right-clicks open their
//                 dialogs in a remote window. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-25 : R-R3-49 (parity Task 7): setPureSignalArmingPermitted for
//                 PS-A, which arms PureSignal on the Core from a remote
//                 window off the air. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-25 : Task 16 fix wave: followActiveSliceMode (M3) and the
//                 transmit permission's reason kept for the receive-only
//                 lock (M6). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-26: Transmit group fix wave: I4 the line saying who holds
//               transmit. J.J. Boyd (KG4VCF), with AI-assisted
//               implementation via Anthropic Claude Code.
//   2026-09-26: Transmit group fix wave 2 (M8): VOX shows disabled with the
//               plain reason while this computer has no microphone line to
//               the Core; the Core's refusal stays the backstop. J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-26  J.J. Boyd / KG4VCF  iPhone app plan Task 78 (R-IOS-02,
//                R-IOS-30): a Take transmit button under the holder line.
//                AI-assisted via Anthropic Claude Code.
//   2026-09-27  J.J. Boyd / KG4VCF  Remote-window parity Task 32 (R-IOS-13,
//                R-R3-49): setMonitorOutputPermitted, the MON output pair
//                in a remote window on a Core that does not send the
//                transmit monitor. AI-assisted via Anthropic Claude Code.
//   2026-09-27  J.J. Boyd / KG4VCF  Remote-window parity Task 33 (R-R3-49,
//                R-IOS-13): the CFC dialog's bar chart from the Core's
//                stream (setStationCfcBarChart); in a remote window the RF
//                Pwr and SWR bars fall at the Core's unkey as a local
//                window's do at its own. AI-assisted via Anthropic Claude
//                Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Slice control plan Task 11 (Q15, U8):
//                setTransmitSliceResolver (the TX band, per-band power and
//                the MOX mode follow the transmit slice, never a listened
//                one) and the transmit-slice letter row
//                (setTransmitSliceChoices). AI-assisted via Anthropic Claude
//                Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Slice control plan Task 11 fix: holds
//                the transmit slice's band while transmitting (m_txBand).
//                AI-assisted via Anthropic Claude Code.
//   2026-09-30  J.J. Boyd / KG4VCF  Fix round 1 (minor 5): m_psBoardUnknown,
//                PS-A shown disabled while the board is not known.
//                AI-assisted via Anthropic Claude Code.
//   2026-10-13 - Expose the window-owned DUP presentation and click signal.
//                 J.J. Boyd (KG4VCF), with AI-assisted implementation
//                 via OpenAI Codex.
//   2026-10-26: CW transmit, the CW layer (R-CW-42): in CW, MON and its
//               level show and set cwSidetone and monitorVolume, and VOX,
//               LEV, EQ, CFC and TX BW are disabled with their reason
//               through a fourth gate layer with its own saved keys.
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-26: CW transmit, remote CW (R-CW-48): setCwSettingsPermitted,
//               so in CW a remote window's MON (cwSidetone) waits for a
//               Core with the CW settings. J.J. Boyd (KG4VCF), AI-assisted
//               via Claude Code.
// =================================================================

//=================================================================
// console.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley
// Credit is given to Sizenko Alexander of Style-7 (http://www.styleseven.com/) for the Digital-7 font.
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
// Modifications to support the Behringer Midi controllers
// by Chris Codella, W2PA, May 2017.  Indicated by //-W2PA comment lines.
// Modifications for using the new database import function.  W2PA, 29 May 2017
// Support QSK, possible with Protocol-2 firmware v1.7 (Orion-MkI and Orion-MkII), and later.  W2PA, 5 April 2019
// Modfied heavily - Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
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

// Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12

// =================================================================
// Source attribution (AetherSDR — GPLv3):
//
//   Copyright (C) 2024-2026  Jeremy (KK7GWY) / AetherSDR contributors
//       — per https://github.com/ten9876/AetherSDR (GPLv3; see LICENSE
//       and About dialog for the live contributor list)
//
//   Layout pattern from AetherSDR `src/gui/TxApplet.{h,cpp}`.
//   AetherSDR is licensed under the GNU General Public License v3.
//   NereusSDR is also GPLv3. Attribution follows GPLv3 §5 requirements.
// =================================================================

#include "AppletWidget.h"
#include "gui/NereusGuiExport.h"
#include <QMargins>
#include <QPointer>
#include <QList>
#include <functional>
#include <utility>
#include <QString>
#include "models/Band.h"
#include "core/BoardCapabilities.h"  // setBoardCapabilities slot
#include "core/HpsdrModel.h"   // HPSDRModel for rescaleFwdGaugeForModel
#include "core/WdspTypes.h"

class QHBoxLayout;
class QMenu;
class QPushButton;
class QSlider;
class QComboBox;
class QLabel;
class QSpinBox;
class QTimer;

namespace NereusSDR {

class HGauge;
class TransmitState;
class BarInstrument;
class MicProfileManager;
class PureSignal;
class PureSignalSessionFacade;
class TwoToneController;
class TxCfcDialog;
class DexpPeakMeter;
class SliceModel;
class TxChainSection;
class TxStageLights;
class TxFilterSection;
class TxKeyingSection;
class VoiceButton;
class TxProcessingSection;
class TxMonitorSection;
class TxPowerSection;
class TxVoxSection;

// TxApplet — transmit controls panel.
//
// Layout (AetherSDR TxApplet.cpp pattern):
//  0.  Mic-source badge     — read-only label "PC mic"/"Radio mic" [J.3 Phase 3M-1b]
//  1.  Forward Power gauge  — HGauge 0–120 W, red > 100 W
//  2.  SWR gauge            — HGauge 1.0–3.0, red > 2.5
//  3.  RF Power slider row  — label(62) + slider + value(22)
//  4a. Tune Power slider row
//  4a. TUNE + MOX button row (50% each)
//  4b. VOX row [3M-3a-iii bench polish 2026-05-04]
//      [VOX btn 48px] [Threshold slider + DexpPeakMeter stack][-N dB inset]
//      [Hold slider 1..2000 ms][N ms inset]
//      Bidirectional with TransmitModel::voxEnabled / voxThresholdDb /
//      voxHangTimeMs.  Right-click on VOX → openSetupRequested("Transmit",
//      "DEXP/VOX").  Relocated from PhoneCwApplet Phone tab Control #10.
//  4c. MON toggle button    — checkable, blue border on active [J.3 Phase 3M-1b]
//      Bidirectional with TransmitModel::monEnabled (default false).
//  4d. Monitor volume slider — 0..100 → monitorVolume 0.0..1.0 [J.3 Phase 3M-1b]
//      Default 50 (matches model default 0.5f from Thetis audio.cs:417).
//  5.  MOX button           — checkable, red when active
//  6.  TUNE button          — checkable, red + "TUNING..." when active
//  7.  ATU button           — checkable
//  8.  MEM button           — checkable
//  9.  TX Profile combo     — "Default" item
// 10.  Tune mode combo
// 11.  2-Tone test button   — hidden until Phase 3M-3 (out-of-phase)
// 12.  PS-A toggle          — hidden until Phase 3M-4 (out-of-phase)
// 13.  DUP (full duplex)    — checkable
// 14.  xPA indicator button — checkable
// 15.  SWR protection LED   — QLabel indicator
//
// NOTE: Mic Gain slider was here (Row 3b, J.1) but was relocated to
//       PhoneCwApplet (#5 slot) per JJ feedback (2026-04-28 relocation).
//
// Phase 3M-1a H.3: TUNE/MOX/Tune-Power/RF-Power are deep-wired.
// Phase 3M-1b J.3: MON toggle + volume slider + mic-source badge wired.
// Phase 3M-3a-iii bench polish (2026-05-04): VOX row relocated from
//   PhoneCwApplet (Phone tab #10) back to TxApplet — operators wanted the
//   VOX engage surface next to MOX/TUNE on the right pane.  Full row moves
//   as a unit including the live DexpPeakMeter strip + 100 ms poller.
// Out-of-phase controls (2-Tone, PS-A) are hidden.
class NEREUS_GUI_EXPORT TxApplet : public AppletWidget {
    Q_OBJECT
public:
    explicit TxApplet(RadioModel* model, QWidget* parent = nullptr);

    QString appletId() const override { return QStringLiteral("TX"); }
    QString appletTitle() const override { return QStringLiteral("TX"); }
    void setCompactDock(bool compact);

    // "Show audio stage lights" in this panel's menu (2026-12-25): five small
    // lights under LEV, EQ and CFC. This window's setting, off by default. An
    // older Core sends no readings: the switch is disabled with the reason.
    static constexpr const char* kStageLightsKey = "StageLightsShown";
    void setStageLightsAvailable(bool available, const QString& reason = QString());
    static QString stageLightsNeedNewerCoreText();
    QAction* stageLightsAction() const { return m_stageLightsAction; }
    TxStageLights* stageLights() const { return m_stageLights; }
    void syncFromModel() override;

    // Called by MainWindow when band changes so the Tune Power slider
    // can reflect the stored per-band tune power.
    // Phase 3M-1a H.3.
    void setCurrentBand(Band band);

    // Rescale the RF Pwr HGauge ticks + redzone for the connected SKU's
    // PA ceiling.  Called from currentRadioChanged subscriber wired in
    // wireControls().  HPSDRModel::FIRST is a safe sentinel default
    // (yields 100 W ceiling).  Bench-reported #167 follow-up.
    void rescaleFwdGaugeForModel(HPSDRModel model);
    void refreshPowerReadouts();

    // K.2: MOX button tooltip override based on current DSP mode.
    // Public static so tests can call it directly without constructing a full
    // TxApplet instance. Returns the rejection reason for deferred modes
    // (CW → 3M-2, AM/FM/SAM/DSB/DRM → 3M-3) or the normal tooltip otherwise.
    static QString tooltipForMode(DSPMode mode);

    // ── Phase 3M-1c J.1: TX Profile combo wiring ────────────────────────────
    // MainWindow (Phase L) injects MicProfileManager via this setter so the
    // combo populates from manager.profileNames() and round-trips selection
    // via setActiveProfile.  Pass nullptr to clear (e.g. on radio
    // disconnect).  TxApplet does NOT take ownership.
    void setMicProfileManager(MicProfileManager* mgr);

    // ── Phase 3M-1c J.2: 2-TONE button wiring ───────────────────────────────
    // MainWindow (Phase L) injects TwoToneController via this setter.  The
    // button's clicked-state drives controller.setActive(checked); the
    // controller's twoToneActiveChanged signal mirrors back into the button.
    void setTwoToneController(TwoToneController* controller);

    // The window owns this display preference; the applet only presents it.
    void setDisplayDuplexState(bool checked, bool available, const QString& tooltip);

    // ── Phase 3M-3a-ii Batch 6 (Task A): TxCfcDialog launch ─────────────────
    // Public slot so external surfaces (CfcSetupPage's [Configure CFC bands…]
    // button, Tools menu, etc.) can route to the same modeless dialog
    // instance owned by this applet.  Lazy-creates m_cfcDialog on first call,
    // then show()+raise()+activateWindow().  Safe to call when m_model is
    // null (no-op).
public slots:
    void requestOpenCfcDialog();

    // ── Phase 3M-4 Task 13: capability-gated PS-A button visibility ────────
    // Called by MainWindow on RadioModel::currentRadioChanged (and once at
    // startup) so the [PS-A] toggle hides on boards without PureSignal
    // support (HL2 / Atlas) and shows on PS-capable boards (G2-class /
    // Hermes II / Angelia / Orion / Saturn).  Mirrors the existing
    // RxApplet::setBoardCapabilities pattern.
    void setBoardCapabilities(const NereusSDR::BoardCapabilities& caps);

    // ── Phase 3M-4 Task 13: late-bound PureSignal coordinator wiring ───────
    // PureSignal is constructed by RadioModel inside the WDSP-init lambda
    // AFTER the TxApplet exists.  TxApplet listens to
    // RadioModel::pureSignalCoordinatorReady to wire the [PS-A] toggle
    // when the coordinator becomes available.  Tests call this slot
    // directly with their own coordinator instance.
    void setPureSignal(NereusSDR::PureSignal* coordinator);

    // Remote-station presentation gate. MainWindow supplies true only after
    // the station handshake completes and its negotiated capabilities permit
    // transmit. This changes widget availability only: it deliberately does
    // not alter TransmitModel, station settings, or the displayed state of an
    // already-authoritative control.
    void setTransmitPermitted(bool permitted, const QString& unavailableReason = QString());
    // AMP in the applet's own keying row.
    QPushButton* ampButton() const;
    // Fix wave 2 (M8): VOX listens to this computer's microphone line to
    // the Core. While the window has none, the VOX button is shown disabled
    // with `reason` (on top of setTransmitPermitted); the Core's refusal
    // stays the backstop. Always true in a local window.
    void setVoxPermitted(bool permitted, const QString& reason = QString());
    // R-R3-49 (parity Task 1): the transmit settings that key nothing (RF
    // Power, TX filter low and high). In a remote window MainWindow
    // supplies true while the Core takes them (transmitSettingsVersion)
    // and its radio is off the air, and the reason otherwise. Widget
    // availability only, as setTransmitPermitted.
    void setTransmitSettingsPermitted(bool permitted,
                                      const QString& unavailableReason = QString());
    // R-R3-49 (parity Task 2): the rest of this applet's transmit settings
    // (Tune Power, the VOX level and delay, MON and its level, the MON
    // output pair, LEV, EQ, CFC), live while the Core takes them
    // (transmitSettingsVersion 2) and its radio is off the air. The VOX
    // button, TUNE, MOX, 2-Tone, PS-A and the profile stay on
    // setTransmitPermitted.
    void setTransmitChainSettingsPermitted(bool permitted,
                                           const QString& unavailableReason = QString());
    // CW transmit (R-CW-48): in CW, MON shows and sets cwSidetone, one of
    // the CW settings (transmitSettingsVersion 16). A remote window gives
    // false with the reason on a Core without them; MON is then disabled
    // with it in CW, on top of the chain gate. Outside CW MON stays on the
    // chain gate alone, and its level always does.
    void setCwSettingsPermitted(bool permitted, const QString& unavailableReason = QString());
    // R-R3-49 (parity Task 3): the profile combo. In a remote window it
    // lists the Core's profiles and selects through the Core
    // (transmitSettingsVersion 3), live while its radio is off the air.
    void setTxProfilePermitted(bool permitted,
                               const QString& unavailableReason = QString());
    // Remote-window parity Task 32 (R-IOS-13, R-R3-49): the MON output pair
    // (SPEAKERS / PHONES) in a remote window. MainWindow supplies false with
    // monitorOutputUnavailableReason() on a Core below txMonitorAudioVersion
    // 1, where this computer's choice would reach nothing; on top of
    // setTransmitChainSettingsPermitted. MON itself stays on that gate.
    void setMonitorOutputPermitted(bool permitted,
                                   const QString& unavailableReason = QString());
    static QString monitorOutputUnavailableReason();
    // A second, independent copy of the MON row, for a container that holds
    // the monitor controls on their own. The applet wires it exactly as it
    // wires its own, so both show and set the same state.
    //
    // With `preview` (a container's ContentRenderMode::Preview) the copy is
    // inert: built as the row is, but not wired, not one of the applet's
    // rows, disabled and taking no focus, so it can change nothing.
    TxMonitorSection* createMonitorSection(QWidget* parent, bool preview = false);
    TxPowerSection* createPowerSection(QWidget* parent, bool preview = false);
    TxFilterSection* createFilterSection(QWidget* parent, bool preview = false);
    TxChainSection* createChainSection(QWidget* parent, bool preview = false);
    TxVoxSection* createVoxSection(QWidget* parent, bool preview = false);
    TxProcessingSection* createProcessingSection(QWidget* parent, bool preview = false);
    TxKeyingSection* createKeyingSection(QWidget* parent, bool preview = false);
    // R-R3-49 (parity Task 4): the CFC dialog (transmitSettingsVersion 4).
    // The EQ and CFC right-clicks open their dialogs in any window; this
    // greys the CFC dialog with the reason while a remote window cannot
    // change it (the TX EQ dialog takes TxEqDialog::setSettingsPermitted).
    void setTxProcessingPermitted(bool permitted,
                                  const QString& unavailableReason = QString());
    // The CFC dialog, once a right-click or Setup has built it.
    TxCfcDialog* cfcDialog() const;
    // R-R3-49 (parity Task 33): a remote window's CFC bar chart comes from
    // the Core. `setWanted` asks for (true) or lets go of (false) the Core's
    // CFC display while the dialog is shown; applyStationCfcCompression
    // hands the dialog each reading; setStationCfcBarChartUnavailable says
    // why there is none (empty when there is).
    void setStationCfcBarChart(std::function<void(bool)> setWanted);
    void applyStationCfcCompression(const QList<double>& binsDb);
    void setStationCfcBarChartUnavailable(const QString& reason);
    /// A remote window's "SWR Prot" lights follow the Core's protection, as
    /// its HIGH SWR banner does. A Core that does not send it changes nothing.
    void followStationSwr(TransmitState* state);
    // Parity Task 33: the RF Pwr and SWR bars, for a test.
    BarInstrument* fwdPowerGauge() const;
    BarInstrument* swrGauge() const;
    // R-R3-49 (parity Task 7): PS-A arms PureSignal and keys nothing. It
    // follows this gate (not setTransmitPermitted): a remote window whose
    // Core offers arming (transmitSettingsVersion 7) uses it while the
    // Core's radio is off the air; otherwise it is greyed with the reason.
    // Always true locally.
    void setPureSignalArmingPermitted(bool permitted,
                                      const QString& unavailableReason = QString());
public:

    // ── Test accessors ──────────────────────────────────────────────────────
    // Always-on (no NEREUS_BUILD_TESTS guard) — same convention as
    // TestTwoTonePage (matches AudioTxInputPage / RxApplet patterns).
    QComboBox*   profileCombo()      const;
    QPushButton* twoToneButton()     const;
    // Task 16: the keying buttons receive only disables.
    QPushButton* moxButton()         const;
    QPushButton* tuneButton()        const;
    // Borrowed desktop host routes key requests through its holder gate.
    // Empty handlers restore direct-local behavior.
    void setDesktopKeyHandlers(std::function<void(bool)> mox,
                               std::function<void(bool)> tune,
                               std::function<bool()> moxOn,
                               std::function<bool()> tuneOn);
    void syncDesktopKeyState();
    // Fix wave (hosting 2-TONE parity): a hosting window's 2-TONE press
    // goes through the holder gate's take question. Empty: direct-local.
    void setDesktopTwoToneHandler(std::function<void(bool)> request);
    /// Slice control plan Task 11 (Q15): the slice this window transmits
    /// on. The TX band, the per-band RF power, the MOX mode tooltip and the
    /// TX filter status follow it, never a slice this window only listens
    /// to (Thetis TXBand follows the transmit VFO, console.cs:35753
    /// [v2.10.3.15]). Empty: the radio's TX-bound slice, else the slice
    /// flagged for transmit, else the active slice.
    void setTransmitSliceResolver(std::function<SliceModel*()> resolver);
    SliceModel* transmitSlice() const;
    /// The band the TX applet's per-band controls read and write now.
    Band currentBand() const { return m_currentBand; }
    /// Fills a power slider's right-click menu: the transmit band's limit.
    void fillPowerLimitMenu(QMenu& menu, bool tune);
    /// Slice control plan Task 11 (U8): one letter button per slice this
    /// window controls (`controlled`); the checked one transmits. A press
    /// calls `choose` with the slice id (a move while keyed unkeys first,
    /// ruling 8.10). `unavailableReason` non-empty shows the row disabled
    /// with that reason. Empty functions: every slice, the radio's own
    /// handoff (RadioModel::requestTxHandoffToSlice), always available.
    /// Optional per-slice availability replaces the row-wide reason and
    /// supplies the words for a guarded Take or current refusal.
    struct TransmitSliceChoice {
        bool enabled{true};
        QString toolTip;
    };
    void setTransmitSliceChoices(std::function<bool(int)> controlled,
                                 std::function<void(int)> choose,
                                 std::function<QString()> unavailableReason = {},
                                 std::function<TransmitSliceChoice(int)> availability = {});
    /// Rebuilds the letter row (a slice came or went, control changed).
    void refreshTransmitSliceChoices();
    QList<QPushButton*> transmitSliceButtons() const;
    QPushButton* voxButton()         const;
    // Issue #175 Task 7: HL2 slider rescale + dB label test access.
    QSlider*     rfPowerSlider()    const noexcept;
    /// Fix wave I4: a remote window's line under MOX and TUNE saying who
    /// holds transmit on the Core ("Grant's iPhone holds transmit.",
    /// "... holds transmit and is away.", "Transmit is changing hands.").
    /// Empty hides it.
    void setTransmitHolderText(const QString& text);
    /// iPhone app plan Task 78: the Take transmit button under the holder
    /// line, while another device (or the radio) holds transmit and this
    /// window can take it. Outlined red while the holder is on the air.
    void setTakeTransmitOffered(bool offered, bool holderOnAir);
    bool takeTransmitOffered() const;
    QPushButton* takeTransmitButton() const;
    /// Recording plan Task 12: VOICE in the applet's own keying row.
    VoiceButton* voiceButton() const;
    QString transmitHolderText() const;
    QSlider*     tunePowerSlider()  const noexcept;
    QLabel*      rfPowerLabel()     const noexcept;
    QLabel*      tunePowerLabel()   const noexcept;

    // ── Issue #175 Task 7: per-SKU power-slider rescale + dB labels ─────────
    // mi0bot-Thetis HL2 parity helpers.
    //
    // rescalePowerSlidersForModel(): adjusts RF Power and Tune Power slider
    // ranges/steps for the given SKU (HL2 → 0..90/6 and 0..99/3, all others
    // → canonical Thetis 0..100/1) and rewrites both slider tooltips with
    // Thetis-faithful "Transmit Drive - relative value" wording.  Wired to
    // RadioModel::currentRadioChanged in wireControls() alongside the
    // existing rescaleFwdGaugeForModel() call.
    //
    // updatePowerSliderLabels(): rewrites the inset value labels using the
    // mi0bot HL2 dB formula on HL2 (RF: (round(drv/6.0)/2)-7.5; Tune:
    // (slider/3.0-33.0)/2.0) or the bare integer slider value on every
    // other SKU.  Called from rescalePowerSlidersForModel() and from each
    // slider's valueChanged signal.
    //
    // From mi0bot-Thetis console.cs:2098-2108 (slider Max/step) +
    // console.cs:29245-29274 (label formula) [v2.10.3.13-beta2].
    void rescalePowerSlidersForModel(HPSDRModel m);
    void updatePowerSliderLabels();

signals:
    /// The Core's high-SWR protection tripped or cleared (followStationSwr).
    void stationHighSwrChanged(bool high);
    /// Task 78: the Take transmit button was clicked.
    void takeTransmitRequested();
    /// A stage light was clicked: open the Audio Chain window.
    void audioChainRequested();
    /// Recording plan Task 12: VOICE asked for the voice keyer panel, with
    /// the message to record (0 for none).
    void voiceKeyerPanelRequested(int n);
    /// Recording plan Task 12: the Core refused what VOICE asked.
    void voiceRefused(const QString& reason);
    /// AMP was not switched, and why.
    void ampRefused(const QString& reason);
    /// Right-click on AMP: Setup's OC Outputs, where its pins are ticked.
    void outputPinsSetupRequested();
    // ── Phase 3M-1c J.1: right-click on TX Profile combo ────────────────────
    // Mirrors Thetis comboTXProfile_MouseDown (console.cs:44519-44522
    // [v2.10.3.13]):
    //     if (e.Button == MouseButtons.Right) {
    //         SetupForm.Show();
    //         SetupForm.ActivateTXProfileTab();
    //     }
    //
    // MainWindow (Phase L) connects this to a slot opening SetupDialog at
    // the "TX Profile" page.  The signal carries no payload.
    void txProfileMenuRequested();

    // ── Phase 3M-3a-iii bench polish (2026-05-04) ──────────────────────────
    /// Right-click on the VOX button opens Setup → Transmit → DEXP/VOX.
    /// Mirrors PhoneCwApplet::openSetupRequested (kept on PhoneCwApplet for
    /// the DEXP row).  MainWindow listens and jumps the SetupDialog to the
    /// requested leaf page.  `category` is informational (currently always
    /// "Transmit"); `page` is the SetupDialog leaf-item label (currently
    /// always "DEXP/VOX").
    void openSetupRequested(const QString& category, const QString& page);

    // ── Phase 3M-4 Task 13: PS-A right-click → open PsForm ─────────────────
    // Mirrors Thetis chkFWCATUBypass_MouseDown (console.cs:46149-46152
    // [v2.10.3.13]):
    //   if (IsRightButton(e)) linearityToolStripMenuItem_Click(null, EventArgs.Empty);
    // MainWindow connects this signal to openPureSignalDialog (Tools →
    // PureSignal…); the same singleton dialog instance is opened by the
    // [PS-A] button right-click and the matching control on PureSignalApplet.
    void openPureSignalDialogRequested();
    void displayDuplexRequested(bool on);

private slots:
    /// Phase 3M-3a-iii bench polish (2026-05-04): 100 ms timer slot — pulls
    /// live VOX peak from TxChannel::getDexpPeakSignal(), maps it to 0..1
    /// and pushes to m_voxPeakMeter; pulls voxThresholdDb from TM and pushes
    /// the threshold marker line.  Continuous (NOT MOX-gated) since
    /// GetDEXPPeakSignal is the live DEXP detector envelope, not the
    /// TX-pipeline meter.  Cadence matches Thetis UpdateNoiseGate
    /// Task.Delay(100) at console.cs:25347 [v2.10.3.13].
    void pollVoxMeter();

private:
    void buildUI();
    void refreshMicSourceBadge();
    static QString micSourceBadgeStyle(bool amber);
    void wireControls();  // called after buildUI() — attaches signals/slots
    void syncPsaFromFacade();
    void syncRemoteIndicators();
    QString tuneButtonText(bool tuning) const;
    // Fix wave GUI-I7: put back PS-A's tooltip under the facade's reason.
    void removePsaFacadeReason();
    // K.2: slot called when SliceModel::dspModeChanged fires (via RadioModel).
    // Updates m_moxBtn->setToolTip(tooltipForMode(mode)).
    void onMoxModeChanged(DSPMode mode);

    // Task 16: receive only disables MOX (in every mode, fix wave I3), TUNE,
    // 2-Tone and VOX with its reason, as Thetis console.RXOnly does
    // (console.cs:15318-15324 [v2.10.3.15]). It sits on top of the remote
    // transmit-permission gate: remove it, change the layer below, put it
    // back.
    void removeReceiveOnlyLock();
    void applyReceiveOnlyLock();
    void applyVoiceLock();
    // CW transmit (R-CW-42): the CW layer. In CW the radio's keyer makes
    // the signal, so the microphone-chain controls (VOX, LEV, EQ, CFC and
    // TX BW) are disabled with cwNotUsedReason(). It sits between the
    // remote layers below and the receive-only lock above: a change to a
    // layer below takes the receive-only lock and this layer off, changes
    // the layer, and puts them back in that order.
    void removeCwLock();
    void applyCwLock();
    QList<QWidget*> cwLockedControls() const;
    // MON's button shows cwSidetone in CW and monEnabled otherwise.
    void showMonitorForMode();
    bool m_cwMode{false};
public:
    static QString cwNotUsedReason();
    bool cwLayerActiveForTest() const { return m_cwMode; }
private:
    // Task 16 fix wave (M3), slice control plan Task 11: follow the
    // transmit slice's mode for the MOX tooltip and the TX filter status,
    // and its frequency for the TX band; the connections are the current
    // slice's.
    void followTransmitSlice();
    // The band the followed slice is on now, with its limits and tune power.
    void takeTransmitSliceBand();
    void refreshTxFilterStatus();
    // Connects each slice's txSliceChanged once (Qt::UniqueConnection).
    void watchTransmitFlags();
    void onSliceTransmitFlagChanged(bool isTx);
    QMetaObject::Connection m_moxModeConnection;
    QMetaObject::Connection m_txFreqConnection;
    QPointer<SliceModel> m_followedTxSlice;
    // Slice control plan Task 11 fix: the followed transmit slice's band,
    // held while transmitting (Thetis's _tx_band under its MOX gate).
    Band m_txBand{Band::Band20m};
    bool m_txBandKnown{false};

    // Canonical TX band derived from the transmit slice's frequency.  This
    // is the band the radio actually transmits on (RadioModel.cpp:903-905
    // uses the same expression for the TX wire path).  Distinct from
    // m_currentBand, which tracks UI state (since slice control plan Task
    // 11 it follows the transmit slice's band through followTransmitSlice,
    // and setCurrentBand can still set it directly), so it is not the
    // storage key for per-band TX state.  Falls back to
    // m_currentBand when the transmit slice is unavailable (early bootstrap
    // or after disconnection).
    Band txBand() const;

    // ── J.1: combo refresh helpers ──────────────────────────────────────────
    // Rebuild combo entries from m_micProfileMgr->profileNames(), preserving
    // the currently-active profile selection where possible.  Does nothing
    // when the manager is null.  Uses QSignalBlocker to suppress the
    // currentTextChanged echo that would otherwise call back into the model.
    void rebuildProfileCombo();

    // ── J.1/J.2: non-owning controller pointers ─────────────────────────────
    MicProfileManager* m_micProfileMgr{nullptr};
    TwoToneController* m_twoToneCtrl{nullptr};

    // 0. Mic-source badge (J.3 Phase 3M-1b) — read-only label above the gauges.
    QLabel*  m_micSourceBadge = nullptr;
    bool     m_micSourceBadgeAmber = false;   // native audio plan Task 20
    // 1. Forward Power gauge
    // 2. SWR gauge
    // EMA smoothing state for fwd-power gauge (Thetis-style envelope detector
    // not yet ported; this is a simple alpha=0.25 exponential-moving-average
    // to keep the displayed value calm — RadioStatus::powerChanged fires
    // ~twice per hardware sample, which makes raw values visibly jittery).
    // 3. RF Power
    // 4. Tune Power
    // ── 4b. VOX row (3M-3a-iii bench polish 2026-05-04) ───────────────────
    // Relocated from PhoneCwApplet (Phone tab Control #10).  Layout:
    //   [VOX btn 48px] [Threshold slider + DexpPeakMeter stack][-N dB inset]
    //   [Hold slider 1..2000 ms][N ms inset]
    // Threshold range -80..0 dB matches Thetis ptbVOX
    // (console.Designer.cs:6018-6019 [v2.10.3.13]).
    // Hold range 1..2000 ms matches Thetis udDEXPHold
    // (setup.designer.cs:45005-45013 [v2.10.3.13]).
    // Bidirectional with TransmitModel::voxEnabled / voxThresholdDb /
    // voxHangTimeMs.  Right-click on the VOX button → openSetupRequested.
    // 4b. VOX row — the VOX toggle, the threshold slider with the live
    //     DexpPeakMeter strip, the hold-time slider and their inset
    //     readouts — now in TxVoxSection (3M-3a-iii bench polish 2026-05-04).
    //     The applet keeps the model wiring, the 100 ms peak poller and the
    //     transmit-permission gates; the section owns the widgets.
    // 1-4. The forward-power and SWR gauges and the RF Power and Tune Power
    //      slider rows — now in TxPowerSection. The applet keeps the model
    //      wiring and the smoothed forward-power reading it feeds the gauge;
    //      the section owns the widgets and the per-SKU scaling.
    // 4a/4b. The TUNE and MOX buttons, the transmit-slice letter row, the
    //      label that says who holds transmit, and the Take transmit button —
    //      now in TxKeyingSection. The applet keeps which slice transmits and
    //      the model's answers; the section owns the widgets and the row.
    // 4e. The LEV, EQ and CFC buttons and the TX Profile combo — now in
    //      TxChainSection. The applet keeps the model wiring and the dialogs
    //      the right-click opens; the section owns the widgets.
    TxChainSection* m_chainSection = nullptr;
    void addStageLights();
    TxStageLights* m_stageLights = nullptr;
    QAction* m_stageLightsAction = nullptr;
    // 4g. The 2-Tone, PS-A and DUP buttons and the SWR protection LED —
    //      now in TxProcessingSection. The applet keeps the model wiring and
    //      the signals the buttons raise; the section owns the widgets.
    TxProcessingSection* m_processingSection = nullptr;
    // 4f. The TX bandpass filter cutoffs and the filter status label — now in
    //      TxFilterSection. The applet keeps the model wiring; the section owns
    //      the widgets.
    TxFilterSection* m_filterSection = nullptr;
    TxKeyingSection* m_keyingSection = nullptr;
    TxPowerSection* m_powerSection = nullptr;
    TxVoxSection* m_voxSection = nullptr;
    // 100 ms QTimer driving the VOX peak meter.  Cadence matches Thetis
    // UpdateNoiseGate Task.Delay(100) at console.cs:25347 [v2.10.3.13].
    QTimer*         m_voxMeterTimer{nullptr};
    // 4c/4d. MON toggle, the SPEAKERS / PHONES output pair, the notice that
    //      says why MON is silent, and the monitor volume slider — all of it
    //      now in TxMonitorSection (J.3 Phase 3M-1b, R-R3-45). The applet
    //      keeps the wiring to the model, the audio engine and the gates;
    //      the section owns the widgets and their presentation.
    TxMonitorSection* m_monitorSection = nullptr;
    // Independent copies of the MON row made for containers (see
    // createMonitorSection). The applet wires each of them, and the
    // transmit-permission gates reach all of them.
    QList<QPointer<TxMonitorSection>> m_extraMonitorSections;
    QList<QPointer<TxPowerSection>> m_extraPowerSections;
    QList<QPointer<TxFilterSection>> m_extraFilterSections;
    QList<QPointer<TxChainSection>> m_extraChainSections;
    QList<QPointer<TxVoxSection>> m_extraVoxSections;
    QList<QPointer<TxProcessingSection>> m_extraProcessingSections;
    QList<QPointer<TxKeyingSection>> m_extraKeyingSections;
    // Recording plan Task 12: each keying row's VOICE (owned by the row).
    QList<QPointer<VoiceButton>> m_voiceButtons;
    void addVoiceButton(TxKeyingSection* section);
    // The controls each transmit-permission gate covers, in the applet's own
    // rows and in every independent copy of them.
    QList<TxMonitorSection*> allMonitorSections() const;
    QList<TxPowerSection*> allPowerSections() const;
    QList<TxFilterSection*> allFilterSections() const;
    QList<TxChainSection*> allChainSections() const;
    QList<TxVoxSection*> allVoxSections() const;
    QList<TxProcessingSection*> allProcessingSections() const;
    QList<TxKeyingSection*> allKeyingSections() const;
    QList<QWidget*> rxOnlyLockedControls() const;
    void syncSectionInstances();
    // Applies every gate again from the state the setters kept, so a copy
    // made after the gates starts as gated as the applet's own row.
    void reapplyGates();
    void syncPsaFromFacadeIn(TxProcessingSection* s);
    void refreshTransmitSliceChoicesIn(TxKeyingSection* s);
    // AMP in every keying row: the Core's state, or why it is closed.
    void syncAmpButtons();
    void removePsaFacadeReasonIn(TxProcessingSection* s);
    QList<QWidget*> transmitSettingsGatedControls() const;
    QList<QWidget*> chainSettingsGatedControls() const;
    QList<QWidget*> profileGatedControls() const;
    void wireMonitorSection(TxMonitorSection* section);
    void wirePowerSection(TxPowerSection* section);
    void wireFilterSection(TxFilterSection* section);
    void wireChainSection(TxChainSection* section);
    void wireVoxSection(TxVoxSection* section);
    void wireProcessingSection(TxProcessingSection* section);
    void wireKeyingSection(TxKeyingSection* section);
    // Connects a signal to a handler for one row.  The connection ends with
    // whichever goes first: the row, which a container may close while the
    // applet lives, or the applet, which a copy in a container may outlive.
    // The handlers use both, so neither one alone can be the context.
    template <typename Sender, typename Signal, typename Handler>
    void connectRow(QObject* row, const Sender* sender, Signal signal, Handler&& handler)
    {
        const QMetaObject::Connection c =
            connect(sender, signal, row, std::forward<Handler>(handler));
        connect(this, &QObject::destroyed, row, [c] { QObject::disconnect(c); });
    }
    int txRowSpacing() const;
    QMargins txRowMargins() const;
    QMargins txCopyMargins() const;
    QList<QWidget*> monitorChainControls() const;
    // The chain gate on MON and its level, and in CW the CW settings gate
    // on MON (setCwSettingsPermitted).
    void applyMonitorChainGate();
    QList<QWidget*> monitorOutputControls() const;
    // 4e. TX-processing quick toggles — row of 3 (3M-3a-ii post-bench cleanup
    //     drops the duplicate PROC button; PROC lives on PhoneCwApplet which
    //     already had a wired button + slider sitting un-wired since 3I-3):
    //     LEV: bidirectional ↔ TransmitModel.txLevelerOn (green-checked style)
    //     EQ:  bidirectional ↔ TransmitModel.txEqEnabled (green-checked style)
    //          right-click → TxEqDialog (3M-3a-i Batch 3)
    //     CFC: bidirectional ↔ TransmitModel.cfcEnabled (3M-3a-ii Batch 6 Task A)
    //          right-click → TxCfcDialog (modeless, mirrors EQ launch pattern)
    // ── 3M-3a-ii Batch 6 (Task A): modeless CFC dialog instance ─────────────
    // Lazy-created on first right-click of [CFC] or first call to
    // requestOpenCfcDialog(). Owned by the retained applet across container
    // moves; explicit dialog destruction clears the cache for the next open.
    QPointer<TxCfcDialog> m_cfcDialog;
    QString m_liveSpectrumReason;   // why the CFC window's spectrum is off; empty when it works
    // Parity Task 33: a remote window's CFC chart source and its note.
    std::function<void(bool)> m_stationCfcBarChart;
    bool m_stationHighSwr{false};
    QString m_stationCfcBarChartReason;
    // 5. MOX
    // 6. TUNE
    // 7. TX Profile combo
    // 8. 2-Tone test
    // 9. PS-A (Phase 3M-4 Task 13)
    // Shared session facade owned by RadioModel. setPureSignal() changes its
    // local coordinator only for the established standalone test seam.
    QPointer<NereusSDR::PureSignalSessionFacade> m_psFacade;
    // ── Plan 4 Cluster C (Task 4 / D2+D3+D9-status): TX BW spinbox row ─────────
    // Low/High cutoff spinboxes (Hz) — bidirectional with TransmitModel::filterLow
    // and filterHigh via the filterChanged(int,int) signal.
    // Status label below the spinbox row — shows "100-2900 Hz · 2.8k BW" or
    // "±2900 Hz · 5.8k BW" depending on whether the active slice mode is
    // symmetric.  Orange tint (#ffaa70) matches the future Style::kTxFilterOverlayLabel
    // constant (Cluster E will add it to StyleConstants.h).

    // 10. SWR protection LED (wired to SwrProtectionController::highSwrChanged)
    // Removed NYI members (re-add when their phases ship):
    //   m_atuBtn      — ATU phase (no plan yet)
    //   m_memBtn      — channel-memory phase
    //   m_tuneModeCombo — ATU phase (no plan yet)
    //   m_dupBtn      — full-duplex audio routing phase
    //   m_xpaBtn      — external-PA hardware-specific phase

    // Current band — used to resolve per-band tune power.
    // Updated by setCurrentBand() when PanadapterModel::bandChanged fires.
    Band m_currentBand{Band::Band20m};

    // Issue #175 Task 7: cached SKU for the slider/label formatter.  Set by
    // rescalePowerSlidersForModel() so updatePowerSliderLabels() formats in
    // the SKU that the slider was last rescaled for, not whatever the live
    // RadioModel happens to report (the two diverge during unit tests where
    // the test calls rescalePowerSlidersForModel directly without rebuilding
    // the radio profile).  Default HPSDRModel::FIRST is the same sentinel
    // used by rescaleFwdGaugeForModel(HPSDRModel::FIRST) at construction.

    // Flag preventing echo loops between the model and the UI.
    bool m_updatingFromModel{false};
    // The state the applet has pushed into its own rows, so a copy made
    // later starts where the applet's own row is.
    bool m_takeTransmitOffered{false};
    bool m_holderOnAir{false};
    QString m_transmitHolderText;
    bool m_dupChecked{false};
    bool m_dupAvailable{false};
    QString m_dupTooltip;
    std::function<void(bool)> m_desktopMoxRequest;
    std::function<void(bool)> m_desktopTuneRequest;
    std::function<bool()> m_desktopMoxOn;
    std::function<bool()> m_desktopTuneOn;
    std::function<void(bool)> m_desktopTwoToneRequest;
    std::function<SliceModel*()> m_transmitSliceResolver;
    // Slice control plan Task 11 (U8): the transmit-slice letter row.
    std::function<bool(int)> m_txSliceControlled;
    std::function<void(int)> m_txSliceChoose;
    std::function<QString()> m_txSliceUnavailable;
    std::function<TransmitSliceChoice(int)> m_txSliceAvailability;

    // Defaults to local-direct behaviour. Remote MainWindow wiring replaces it
    // after handshake/capability evaluation.
    bool m_transmitPermitted{true};
    bool m_transmitSettingsPermitted{true};
    QString m_transmitSettingsReason;
    bool m_transmitChainSettingsPermitted{true};
    QString m_transmitChainSettingsReason;
    bool m_cwSettingsPermitted{true};  // CW transmit (R-CW-48)
    QString m_cwSettingsReason;
    bool m_monitorOutputPermitted{true};  // R-R3-49 (parity Task 32)
    QString m_monitorOutputReason;
    void applyMonitorOutputGate();
    // Grays the power slider TUNE or the two-tone test is not using, with
    // the reason (Thetis setupTuneDriveSlider, grayed where Thetis hides).
    void applyDriveSourceGate();
    // The VOX row's widgets, now owned by TxVoxSection. The applet keeps the
    // model wiring, the 100 ms peak poller and the permission gates; these
    // reach the section's widgets for it.
    QSlider* voxThresholdSlider() const;
    QLabel*  voxThresholdLabel()  const;
    QSlider* voxHoldSlider()       const;
    QLabel*  voxHoldLabel()        const;
    bool m_txProfilePermitted{true};
    QString m_txProfileReason;
    bool m_txProcessingPermitted{true};   // R-R3-49 (parity Task 4)
    bool m_psArmingPermitted{true};       // R-R3-49 (parity Task 7)
    QString m_psArmingReason;
    // Fix round 1 (minor 5): the board is not known (no radio, so the caps
    // fall back to Unknown) and does not say it has PureSignal: PS-A shows,
    // disabled, with PureSignalSessionFacade::needsRadioReason().
    bool m_psBoardUnknown{false};
    QString m_txProcessingReason;
    // R-R3-49 (parity Task 2): a remote window's Tune Power slider asks the
    // Core (setTunePowerForTxBand) and shows the Core's tunePowerForTxBand.
    bool remoteTunePower() const;
    int  shownTunePower(Band band) const;
    // Power limits: the marks, numbers and tooltips of every power row.
    void refreshPowerLimits();
    // A PA gain calibration sets the tune power, past the band's limit.
    bool m_calibrationSetsTunePower{false};
    QString powerLimitText(bool tune, int limit) const;
    QString powerLimitTooltip(bool tune) const;
    void showPowerLimitMenu(bool tune, const QPoint& globalPos);
    void requestRemoteTunePower(int watts);
    // The words the transmit-permission gate shows while it holds; the
    // receive-only lock names them beside its own (Task 16 fix wave, M6).
    QString m_transmitPermissionReason;
    bool m_voxPermitted{true};      // fix wave 2 (M8)
    QString m_voxReason;
};

} // namespace NereusSDR
