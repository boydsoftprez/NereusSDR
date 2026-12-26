// =================================================================
// src/gui/setup/TransmitSetupPages.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/setup.cs, original licence from Thetis source is included below
//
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

// Modification history (NereusSDR):
//   2026-12-26 - Power page: Power Limits says in the page why they cannot
//                 be set. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-25 - Power page: the power limit and Pulsed tune boxes ignore the
//                 wheel until clicked and keep a number being typed. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - Power page: Pulsed tune (Thetis chkPulsedTune,
//                 grpPulsedTune and updateTunePulseInfo).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - Power page: Power Limits, each band's RF Power and Tune limit.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-04-26 — Phase 3M-1a H.4: Power & PA page activation: Max Power
//                 [page renamed to "Power" 2026-05-02 in IA reshape Phase 6;
//                  PA-specific groups now live under the top-level PA category]
//                 slider wired to TransmitModel::setPower; per-band tune-
//                 power spinboxes wired to TransmitModel::setTunePowerForBand;
//                 ATTOnTX checkbox wired to StepAttenuatorController::setAttOnTxEnabled;
//                 ForceATTwhenPSAoff wired to StepAttenuatorController::setForceAttWhenPsOff.
//   2026-04-29 — Phase 3M-3a-i Batch 5 (Task E): SpeechProcessorPage rewrite
//                 as a NereusSDR-spin TX dashboard — strips the Compressor /
//                 Phase Rotator / CFC NYI stubs (those controls live on
//                 Setup → DSP → CFC and Setup → DSP → AGC/ALC per the
//                 IA decision) and replaces them with an Active Profile
//                 row (read-only label + Manage… button), a Stage Status
//                 grid (one row per WDSP TXA stage with a coloured dot
//                 + state caption + cross-link button) and a Quick Notes
//                 block.  TX EQ + Leveler labels update live from
//                 TransmitModel signals; the active-profile label tracks
//                 MicProfileManager::activeProfileChanged.  Cross-links
//                 emit openSetupRequested(category, page) which MainWindow
//                 routes via SetupDialog::selectPage() (see
//                 MainWindow.cpp:openSetupRequested handler).
//   2026-04-30 — Phase 3M-3a-ii Batch 5: SpeechProcessorPage Phrot / CFC /
//                 CESSB status rows promoted from "future phase"
//                 placeholders to live bindings on the new TransmitModel
//                 signals (phaseRotatorEnabledChanged, phaseRotatorFreqHzChanged,
//                 phaseRotatorStagesChanged, cfcEnabledChanged, cessbOnChanged,
//                 cpdrOnChanged).  Cross-link buttons re-pointed to "Open
//                 Phase Rotator…", "Open CFC…", "Open CESSB…" — all three
//                 land on the co-located CFC Setup page (matches Thetis
//                 tpDSPCFC tab IA).  TxProfilesPage::Compression section
//                 removed (orphan placeholder, master-design meta rule
//                 §2.2.1 violation).
//   2026-05-03 — Phase 3M-3a-iii Task 14: new DexpVoxPage that mirrors
//                 Thetis tpDSPVOXDE 1:1 (setup.designer.cs:44763-45260
//                 [v2.10.3.13]).  Three QGroupBox containers with 14
//                 controls bidirectionally bound to TransmitModel via
//                 QSignalBlocker guards (no feedback loops).  Group titles
//                 + label captions copied verbatim from the Thetis
//                 Designer.  Registered as the "DEXP/VOX" leaf under the
//                 "Transmit" SetupDialog category.  PhoneCwApplet
//                 right-click in Task 15 will route here via
//                 SetupDialog::selectPage("DEXP/VOX").
//   2026-05-03 — Bench polish: DexpVoxPage outer layout switched from
//                 a single QHBoxLayout (three boxes side-by-side) to a
//                 2x2 QGridLayout (VOX/DEXP big box spanning column 0
//                 rows 0+1; Audio LookAhead top-right; Side-Channel
//                 Trigger Filter bottom-right).  The horizontal layout
//                 exceeded standard Setup-dialog width and forced
//                 horizontal scroll; the grid keeps everything inside
//                 the dialog without panning.  Bidirectional bindings
//                 unchanged.
//   2026-05-04 — Bench polish: DexpVoxPage QGridLayout now inserts BEFORE
//                 the auto-trailing stretch in SetupPage::init() rather
//                 than appending after it.  The previous code sandwiched
//                 the grid between the auto-stretch and an explicit
//                 trailing addStretch(), centring the boxes vertically
//                 when the dialog page area was taller than the grid.
//                 The fix mirrors SetupPage::addSection's
//                 insertWidget(stretchIndex, group) pattern so the boxes
//                 cluster at the top of the page like every other
//                 Setup-page family.
//   2026-05-04 — Issue #175 Task 9: per-band Tune Power grid SKU-aware.
//                 m_tunePwrSpins[14] flips QSpinBox* -> QDoubleSpinBox* so
//                 the per-SKU display semantics can vary the decimal count.
//                 On HL2: range -16.5..0 dB / 0.5 step / 1 dp / " dB"
//                 suffix; displayed = (stored / 3.0 - 33.0) / 2.0; on user
//                 edit, stored = round((33 + dB*2) * 3).  On other SKUs the
//                 grid behaves exactly as before (decimals=0, " W" suffix,
//                 display == stored).  Storage stays as int under the
//                 existing tunePower_by_band/<band> AppSettings key — same
//                 key, polymorphic semantic by SKU (mi0bot pattern, no
//                 migration step).  applyHpsdrModel() extends to refresh
//                 the per-band grid bounds + displayed values on
//                 RadioModel::currentRadioChanged.
//   2026-05-04 — Issue #175 Wave 1: TxProfilesPage placeholder body
//                 dropped (5 disabled-stub controls with no Thetis
//                 upstream).  Live TX-profile editor lives at Setup →
//                 Audio → TX Profile.
//   2026-05-04 — Issue #175 PR #194 review fix: udTXTunePower spinbox
//                 wired bidirectionally to TransmitModel::tunePower /
//                 setTunePower with SKU-aware unit conversion
//                 (tunePowerDisplayFromStored / tunePowerStoredFromDisplay).
//                 Codex review found the spinbox had bounds + enabled-state
//                 wiring but no model read/write, so edits were ignored
//                 and "Use Fixed Drive" left the actual tune-power value at
//                 default.  Conversion formulae from mi0bot setup.cs:
//                 5305-5311 (stored→display) + 9395-9398 (display→stored)
//                 [v2.10.3.13-beta2] HERMESLITE branch; non-HL2 SKUs use
//                 identity (display == stored, watts).  applyHpsdrModel()
//                 now also re-renders the cached value in the new SKU's
//                 display units on RadioModel::currentRadioChanged.
//   2026-05-04 — Issue #175 Wave 1 (cont): PowerPage source-first
//                 strip-out — dropped dead "SWR Protection" slider stub,
//                 per-band Tune Power 14-spinbox grid + helpers, Reset
//                 Tune Power Defaults button + slot, and Block-TX-on-RX
//                 antennas group (was writing dead AppSettings keys; live
//                 editor lives at Hardware → Antenna/ALEX → Antenna
//                 Control).  TX TUN Meter combo items now mi0bot-verbatim
//                 (Fwd Pwr / Ref Pwr / Fwd SWR / SWR / Off).
//   2026-09-23 - R-R3-46: PowerPage::applyHpsdrModel blocks the tune-
//                 power spinbox before its range changes. J.J. Boyd (KG4VCF), AI-
//                 assisted via Anthropic Claude Code.
//   2026-09-23 - R-R3-21: Speech Processor's AM-SQ / DEXP button opens
//                 Transmit > DEXP/VOX (it asked for a "VOX/DEXP" page that
//                 does not exist). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-25 - R-R3-49 (parity Task 5): Setup > Transmit > Power and
//                 DEXP/VOX work from a remote window while the radio is
//                 off the air: every Core setting follows the transmit
//                 settings gate at version 5, ATT on TX and Force ATT go
//                 through the Core's mirrored step attenuator, the SWR
//                 Protection and External TX Inhibit boxes show the Core's
//                 values; Enable VOX keeps the transmit permission. A local
//                 window's SWR Protection change applies at once, as Thetis
//                 does. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-25 - R-R3-49 (group A fix wave, M8): the TX inhibit tooltip in
//                 plain words naming NereusSDR, and Manage... points to
//                 Setup > Audio > TX Profile for saving profiles. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-25 - R-R3-49 (group A fix wave): the ATT on TX box takes the
//                 radio's own range (-28 to 31 dB on the HL2 per mi0bot-Thetis,
//                 0 to 31 dB elsewhere), the Core's radio's in a remote
//                 window. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-25 - Receiver and transmit gaps plan, Task 13: the External
//                 TX Inhibit boxes apply to the gate at once, as
//                 setup.cs:16660-16667 [v2.10.3.15] does. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-26: Transmit group fix wave 2 (M8): VOX shows disabled with the
//               plain reason while this computer has no microphone line to
//               the Core; the Core's refusal stays the backstop. J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-27 - PowerPage's tune power conversions call HpsdrModel.h's
//               tunePowerShownFor / tunePowerStoredFromShown (moved there
//               with their mi0bot cites), which the Core's catalogue reads
//               too (R-IOS-06, R-IOS-27). J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Anthropic Claude Code.
//               The HL2 display now takes mi0bot's integer division, so
//               a stored value between steps shows as mi0bot shows it.
//   2026-09-28 - R-R3-49 / R-R3-46: Setup > Transmit > Power's Disable HF PA
//                applied (Thetis DisablePA and hf_tr_relay,
//                transmitSettingsVersion 11). J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-09-29 - R-R3-49 / R-IOS-18: Disable HF PA carries its Setup
//                description id (version 13). J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-09-29 - R-R3-49 / R-IOS-18: Setup description version 15 ids on
//                Power, Speech Processor and Enable VOX; the Speech
//                Processor's AM-SQ / DEXP row shows DEXP's state (it read
//                "off" whatever DEXP was). J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-10-09 - D25: the DEXP/VOX groups stack in reading order when the
//                window is too narrow for the two columns
//                (SetupFit::FitGrid). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-10-10 - Workspace look only: a speech chain stage that is off
//                shows its dot in the inactive text colour (status lights
//                by meaning, D21). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-10-18 - The Tune group's drive source radios are the only place
//                the tune drive source changes (Thetis parity); comment
//                on the reverse path updated. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// =================================================================
#include "TransmitSetupPages.h"
#include "gui/setup/SetupFit.h"
#include "gui/StyleConstants.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/NumberBoxGuard.h"
#include "core/AppSettings.h"
#include "core/MicProfileManager.h"
#include "models/RadioModel.h"
#include "models/TransmitModel.h"
#include "core/StepAttenuatorController.h"
#include "core/StepAttenuatorFacade.h"
#include "core/session/IStationLink.h"
#include "core/settings/SettingsProxy.h"
#include "gui/applets/TxEqDialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QSlider>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QPushButton>
#include <QRadioButton>
#include <QButtonGroup>
#include <QAbstractButton>
#include <QSignalBlocker>

#include <cmath>
#include <optional>

namespace NereusSDR {

// ---------------------------------------------------------------------------
// PowerPage
// ---------------------------------------------------------------------------

PowerPage::PowerPage(RadioModel* model, QWidget* parent)
    : SetupPage(QStringLiteral("Power"), model, parent)
{
    buildUI();
}

void PowerPage::buildUI()
{
    NereusSDR::Style::applyDarkPageStyle(this);

    buildPowerGroup();
    buildTuneGroup();           // Issue #175 Task 8 — grpPATune
    buildPowerLimitsGroup();
    buildSwrProtectionGroup();
    buildExternalTxInhibitGroup();
    buildHfPaGroup();

    // Issue #175 Task 8 — reapply SKU-specific spinbox bounds whenever the
    // active radio changes.  The initial apply runs at construction time
    // inside buildTuneGroup() so cold-launch lands the right bounds before
    // the first connection.
    if (model()) {
        connect(model(), &RadioModel::currentRadioChanged, this,
                [this](const NereusSDR::RadioInfo&) {
            applyHpsdrModel(model()->hardwareProfile().model);
            refreshPowerLimits();
            applyHfPaGate();
        });
        applyHpsdrModel(model()->hardwareProfile().model);
    }

    // R-R3-49 (parity Task 5): in a remote window the SWR Protection and
    // External TX Inhibit boxes show the Core's keys: another window's (or
    // the Core's) change and a refused change both bring them back to it.
    // Every Core setting starts closed until SetupDialog pushes the
    // version 5 gate.
    if (model() && !model()->ownsLocalDsp()) {
        connect(model(), &RadioModel::stationSettingChanged,
                this, &PowerPage::refreshStationKeys);
        if (auto* proxy = dynamic_cast<SettingsProxy*>(AppSettings::instance().remoteBackend())) {
            connect(proxy, &SettingsProxy::valueRejected, this,
                    [this](const QString& key, const QVariant&) { refreshStationKeys(key); });
        }
        setTransmitSettingsPermittedAt(5, false, QString());
        setTransmitSettingsPermittedAt(11, false, QString());
    }
    applyHfPaGate();

    // TODO(future): Thetis Transmit tab also has these groups not yet
    // covered by NereusSDR. Tracked separately from this PR; pre-existing
    // gaps, not introduced by the IA reshape.
    //   - chkRecoverPAProfileFromTXProfile (TX↔PA profile linkage)
    //   - chkLimitExtAmpOnOverload (external amp overload limiter)
    //   - udTXFilterLowSave / udTXFilterHighSave (saved TX filter values)
    //   - grpTXAM (AM carrier level — udTXAMCarrierLevel)
    //   - grpTXMonitor (TX audio monitor level — udTXAF)
    //   - grpTXFilter (TX filter cutoff)
    //   - chkTXExpert (Expert mode unlock)
    // Source: Thetis setup.designer.cs:46313-46339 tpTransmit [v2.10.3.13]
}

// ---------------------------------------------------------------------------
// PowerPage::buildPowerGroup — H.4
// ---------------------------------------------------------------------------
//
// Wires:
//  1. Max Power slider → TransmitModel::setPower(int)
//     From Thetis console.cs:4822 [v2.10.3.13] TXF power setter.
//  2. chkATTOnTX → StepAttenuatorController::setAttOnTxEnabled(bool)
//     From Thetis setup.designer.cs:5926-5939 [v2.10.3.13] + setup.cs:15452-15455.
//     NereusSDR places this on the Power page (tpAlexAntCtrl in Thetis).
//  3. chkForceATTwhenPSAoff → StepAttenuatorController::setForceAttWhenPsOff(bool)
//     From Thetis setup.designer.cs:5660-5671 [v2.10.3.13] + setup.cs:24264-24268.
//     //MW0LGE [2.9.0.7] added  [original inline comment from console.cs:29285]
void PowerPage::buildPowerGroup()
{
    auto* pwrGroup = new QGroupBox(QStringLiteral("Power"), this);
    auto* pwrForm  = new QFormLayout(pwrGroup);
    pwrForm->setSpacing(6);

    // Max Power slider — wired to TransmitModel::setPower (H.4).
    // From Thetis console.cs:4822 [v2.10.3.13]:
    //   public int PWR { set { ... } }  — overall TX drive/power level.
    m_maxPowerSlider = new QSlider(Qt::Horizontal, pwrGroup);
    m_maxPowerSlider->setRange(0, 100);
    m_maxPowerSlider->setValue(100);
    m_maxPowerSlider->setEnabled(true);   // Phase 3M-1a H.4: wired
    m_maxPowerSlider->setObjectName(QStringLiteral("maxPowerSlider"));
    m_maxPowerSlider->setProperty("nereusSetupId", "transmit.power.power");
    m_maxPowerSlider->setToolTip(QStringLiteral("RF output power (0–100 W)"));

    if (model()) {
        TransmitModel& tx = model()->transmitModel();

        // Initialise from model
        {
            QSignalBlocker b(m_maxPowerSlider);
            m_maxPowerSlider->setValue(tx.power());
        }

        // Slider → model
        connect(m_maxPowerSlider, &QSlider::valueChanged,
                &tx, &TransmitModel::setPower);

        // Model → slider (reverse)
        connect(&tx, &TransmitModel::powerChanged, m_maxPowerSlider,
                [this](int val) {
                    QSignalBlocker b(m_maxPowerSlider);
                    m_maxPowerSlider->setValue(val);
                });
    }
    pwrForm->addRow(QStringLiteral("Max Power (W):"), m_maxPowerSlider);

    // Issue #175 Wave 1: dropped dead "SWR Protection" slider stub (NYI,
    // disabled).  The real udSwrProtectionLimit + 4 other SWR controls
    // live in buildSwrProtectionGroup() below; that group is the verified
    // port from Thetis grpSWRProtectionControl
    // (setup.designer.cs:5847-5853 [v2.10.3.13]).

    // chkATTOnTX — "Enables Attenuator on Mercury during Transmit."
    // From Thetis setup.designer.cs:5935 [v2.10.3.13]:
    //   toolTip1.SetToolTip(chkATTOnTX, "Enables Attenuator on Mercury during Transmit.")
    m_chkAttOnTx = new QCheckBox(QStringLiteral("ATT on TX"), pwrGroup);
    m_chkAttOnTx->setObjectName(QStringLiteral("chkATTOnTX"));
    m_chkAttOnTx->setProperty("nereusSetupId", "transmit.power.attOnTx");
    m_chkAttOnTx->setToolTip(QStringLiteral("Enables Attenuator on Mercury during Transmit."));

    // R-R3-49 (parity Task 5): a remote window changes the Core's value
    // through the mirrored step attenuator (`stepAtt`) and shows it.
    StepAttenuatorFacade* remoteAtt =
        (model() && !model()->ownsLocalDsp()) ? model()->stepAttFacade() : nullptr;
    if (remoteAtt) {
        m_chkAttOnTx->setChecked(remoteAtt->attOnTxEnabled());
        connect(m_chkAttOnTx, &QCheckBox::toggled,
                remoteAtt, &StepAttenuatorFacade::setAttOnTxEnabled);
        connect(remoteAtt, &StepAttenuatorFacade::attOnTxEnabledChanged, m_chkAttOnTx,
                [this](bool on) {
            QSignalBlocker b(m_chkAttOnTx);
            m_chkAttOnTx->setChecked(on);
        });
    } else if (model()) {
        if (StepAttenuatorController* att = model()->stepAttController()) {
            m_chkAttOnTx->setChecked(att->attOnTxEnabled());
            connect(m_chkAttOnTx, &QCheckBox::toggled,
                    att, &StepAttenuatorController::setAttOnTxEnabled);
        }
    }
    pwrForm->addRow(QString(), m_chkAttOnTx);

    // udATTOnTX — "ATT on TX (dB)" 0..31 spinbox.  From Thetis setup.cs:3990-4015
    // [v2.10.3.13] ATTOnTX property + udATTOnTX NumericUpDown.  ANAN-G2E
    // bench-fix 2026-05-23 (JJ Boyd): the value spinbox was missing in the
    // 3M-1c port — only the enable checkbox was wired.  Without this control
    // the user has no way to pre-set a non-zero ATT before arming PS-A,
    // forcing AutoAtt to start from ATT=0 every time.  On boards where the
    // coupler+PA combination at full TX drive sends FB level > 256 to calcc
    // (G2E observed bench fbLevel=295), the >256 path triggers the 31.1 dB
    // AutoAtt fallback (PSForm.cs:751 [v2.10.3.13]) and slams ATT to 31,
    // starting the divergent oscillation cascade.  Pre-setting ATT to ~10 dB
    // brings the first reading into [0,256] so AutoAtt converges via the
    // logarithmic formula instead of the constant fallback.
    m_spinAttOnTxValue = new QSpinBox(pwrGroup);
    m_spinAttOnTxValue->setObjectName(QStringLiteral("udATTOnTX"));
    m_spinAttOnTxValue->setProperty("nereusSetupId", "transmit.power.attOnTxValue");
    m_spinAttOnTxValue->setSingleStep(1);
    m_spinAttOnTxValue->setSuffix(QStringLiteral(" dB"));

    // R-R3-49 (group A fix wave): the box takes the radio's own ATT on TX
    // range, the Core's radio's in a remote window. mi0bot-Thetis widens
    // the bottom to -28 on the HL2:
    // From mi0bot-Thetis setup.cs:1080-1084 [v2.10.3.13-beta2]
    //   if (HPSDRHW.HermesLite == Audio.LastRadioHardware ||
    //       HPSDRModel.HERMESLITE == HardwareSpecific.Model)     // MI0BOT: Changes for HL2 only having a 16 step output attenuator 
    //   {
    //       udATTOnTX.Minimum = -28;
    // and keeps the designer's 0 to 31 elsewhere (setup.designer.cs:5810-5819).
    // The bottom is the step attenuator's minimum (-28 on the HL2, 0
    // otherwise), which setAttOnTxValue clamps to as well; the top is
    // StepAttenuatorFacade::kMaxAttOnTxDb (31). A range change never writes
    // a value: the box shows the source's value again under a blocker.
    const auto applyAttOnTxRange = [this](int minDb, int value) {
        if (!m_spinAttOnTxValue) { return; }
        QSignalBlocker b(m_spinAttOnTxValue);
        m_spinAttOnTxValue->setRange(minDb, StepAttenuatorFacade::kMaxAttOnTxDb);
        m_spinAttOnTxValue->setValue(value);
        m_spinAttOnTxValue->setToolTip(QStringLiteral(
            "ATT on TX value in dB (%1..%2).  Active when the ATT on TX checkbox "
            "is enabled.  AutoAtt (PS-A) will adjust this automatically during "
            "PureSignal cycles; setting a sane starting value (e.g. 10 dB) before "
            "arming PS-A avoids the 31.1 dB initial-overload slam on radios where "
            "the coupler+PA delivers calcc FB level > 256 at ATT=0.")
            .arg(minDb).arg(StepAttenuatorFacade::kMaxAttOnTxDb));
    };
    applyAttOnTxRange(0, 0);

    if (remoteAtt) {
        applyAttOnTxRange(remoteAtt->minDb(), remoteAtt->attOnTxValue());
        connect(remoteAtt, &StepAttenuatorFacade::minDbChanged, m_spinAttOnTxValue,
                [remoteAtt, applyAttOnTxRange](int minDb) {
            applyAttOnTxRange(minDb, remoteAtt->attOnTxValue());
        });
        connect(m_spinAttOnTxValue, QOverload<int>::of(&QSpinBox::valueChanged),
                remoteAtt, &StepAttenuatorFacade::setAttOnTxValue);
        connect(remoteAtt, &StepAttenuatorFacade::attOnTxValueChanged, m_spinAttOnTxValue,
                [this](int dB) {
            QSignalBlocker b(m_spinAttOnTxValue);
            m_spinAttOnTxValue->setValue(dB);
        });
    } else if (model()) {
        if (StepAttenuatorController* att = model()->stepAttController()) {
            // Initialize from current value
            applyAttOnTxRange(att->minAttenuation(), att->attOnTxValue());
            connect(att, &StepAttenuatorController::attenuationRangeChanged,
                    m_spinAttOnTxValue, [att, applyAttOnTxRange](int minDb, int /*maxDb*/) {
                applyAttOnTxRange(minDb, att->attOnTxValue());
            });
            // Spinbox → controller
            connect(m_spinAttOnTxValue,
                    QOverload<int>::of(&QSpinBox::valueChanged),
                    att, &StepAttenuatorController::setAttOnTxValue);
            // Controller → spinbox (mirrors AutoAtt updates from
            // PureSignal::autoAttentionTick).  Matches Thetis udATTOnTX_Value-
            // Changed which fires when console.TxAttenData is set.
            connect(att, &StepAttenuatorController::attOnTxValueChanged,
                    m_spinAttOnTxValue,
                    [this](int dB) {
                        if (!m_spinAttOnTxValue) { return; }
                        QSignalBlocker b(m_spinAttOnTxValue);
                        m_spinAttOnTxValue->setValue(dB);
                    });
        }
    }
    pwrForm->addRow(QStringLiteral("ATT on TX (dB):"), m_spinAttOnTxValue);

    // chkForceATTwhenPSAoff — "Force ATT on Tx to 31 when PS-A is off"
    // From Thetis setup.designer.cs:5668 [v2.10.3.13]:
    //   chkForceATTwhenPSAoff.Text = "Force ATT on Tx to 31 when PS-A is off"
    //   toolTip1.SetToolTip(chkForceATTwhenPSAoff, "Forces ATT on Tx to 31 when PS-A is off. CW will do this anyway")
    // //MW0LGE [2.9.0.7] added  [original inline comment from console.cs:29285]
    m_chkForceAttWhenPsOff = new QCheckBox(
        QStringLiteral("Force ATT on Tx to 31 when PS-A is off"), pwrGroup);
    m_chkForceAttWhenPsOff->setObjectName(QStringLiteral("chkForceATTwhenPSAoff"));
    m_chkForceAttWhenPsOff->setProperty("nereusSetupId", "transmit.power.forceAttWhenPsOff");
    m_chkForceAttWhenPsOff->setToolTip(
        QStringLiteral("Forces ATT on Tx to 31 when PS-A is off. CW will do this anyway"));

    if (remoteAtt) {
        m_chkForceAttWhenPsOff->setChecked(remoteAtt->forceAttWhenPsOff());
        connect(m_chkForceAttWhenPsOff, &QCheckBox::toggled,
                remoteAtt, &StepAttenuatorFacade::setForceAttWhenPsOff);
        connect(remoteAtt, &StepAttenuatorFacade::forceAttWhenPsOffChanged,
                m_chkForceAttWhenPsOff, [this](bool on) {
            QSignalBlocker b(m_chkForceAttWhenPsOff);
            m_chkForceAttWhenPsOff->setChecked(on);
        });
        // An edit the window could not send settles all three back on the
        // Core's values.
        connect(remoteAtt, &StepAttenuatorFacade::editRejected, this, [this, remoteAtt]() {
            const QSignalBlocker b1(m_chkAttOnTx);
            const QSignalBlocker b2(m_spinAttOnTxValue);
            const QSignalBlocker b3(m_chkForceAttWhenPsOff);
            m_chkAttOnTx->setChecked(remoteAtt->attOnTxEnabled());
            m_spinAttOnTxValue->setValue(remoteAtt->attOnTxValue());
            m_chkForceAttWhenPsOff->setChecked(remoteAtt->forceAttWhenPsOff());
        });
    } else if (model()) {
        if (StepAttenuatorController* att = model()->stepAttController()) {
            m_chkForceAttWhenPsOff->setChecked(att->forceAttWhenPsOff());
            connect(m_chkForceAttWhenPsOff, &QCheckBox::toggled,
                    att, &StepAttenuatorController::setForceAttWhenPsOff);
        }
    }
    pwrForm->addRow(QString(), m_chkForceAttWhenPsOff);

    addContent(pwrGroup);
}

// ---------------------------------------------------------------------------
// PowerPage::buildTuneGroup — Issue #175 Task 8
// ---------------------------------------------------------------------------
//
// "Tune" group box on Setup → Transmit → Power.  Mirrors mi0bot-Thetis
// grpPATune layout from setup.designer.cs:47874-47930 [v2.10.3.13-beta2]:
//   3 drive-source radios (radUseFixedDriveTune / radUseTuneSliderTune /
//   radUseDriveSliderTune) + comboTXTUNMeter (Fwd/Ref/SWR/Mic/ALC) +
//   udTXTunePower spinbox (Fixed-mode tune drive).
//
// The Fixed-mode spinbox is enabled only when "Use Fixed Drive" is the
// selected radio (mi0bot setup.cs udTXTunePower wiring).  Spinbox bounds
// polymorph by SKU via applyHpsdrModel() — HL2 swings to the dB attenuation
// range per setup.cs:20328-20331 [v2.10.3.13-beta2].
//
// The default radio is "Use Tune Slider" matching the mi0bot designer
// initial state (radUseTuneSliderTune.TabIndex = 10 — first selectable).
void PowerPage::buildTuneGroup()
{
    m_grpPATune = new QGroupBox(QStringLiteral("Tune"), this);
    m_grpPATune->setObjectName(QStringLiteral("grpPATune"));

    auto* form = new QFormLayout(m_grpPATune);
    form->setSpacing(4);

    // ── Drive-source radios ────────────────────────────────────────────────
    // Captions match mi0bot setup.designer.cs Text properties verbatim:
    //   radUseFixedDriveTune.Text   = "Use Fixed Drive"   (line 47898)
    //   radUseDriveSliderTune.Text  = "Use Drive Slider"  (line 47912)
    //   radUseTuneSliderTune.Text   = "Use Tune Slider"   (line 47925)
    m_radFixedDrive  = new QRadioButton(QStringLiteral("Use Fixed Drive"),  m_grpPATune);
    m_radFixedDrive->setObjectName(QStringLiteral("radUseFixedDriveTune"));
    m_radDriveSlider = new QRadioButton(QStringLiteral("Use Drive Slider"), m_grpPATune);
    m_radDriveSlider->setObjectName(QStringLiteral("radUseDriveSliderTune"));
    m_radTuneSlider  = new QRadioButton(QStringLiteral("Use Tune Slider"),  m_grpPATune);
    m_radTuneSlider->setObjectName(QStringLiteral("radUseTuneSliderTune"));

    m_tuneDriveButtons = new QButtonGroup(m_grpPATune);
    m_tuneDriveButtons->setProperty("nereusSetupId", "transmit.power.tuneDriveSource");
    m_tuneDriveButtons->addButton(m_radFixedDrive,  static_cast<int>(DrivePowerSource::Fixed));
    m_tuneDriveButtons->addButton(m_radDriveSlider, static_cast<int>(DrivePowerSource::DriveSlider));
    m_tuneDriveButtons->addButton(m_radTuneSlider,  static_cast<int>(DrivePowerSource::TuneSlider));

    // mi0bot designer order: radUseDriveSliderTune (top, y=50) →
    // radUseTuneSliderTune (middle, y=73) → radUseFixedDriveTune (bottom, y=96).
    auto* radioBox = new QVBoxLayout;
    radioBox->setSpacing(2);
    radioBox->addWidget(m_radDriveSlider);
    radioBox->addWidget(m_radTuneSlider);
    radioBox->addWidget(m_radFixedDrive);
    form->addRow(QStringLiteral("Drive Source:"), radioBox);

    // ── TX TUN Meter combo ─────────────────────────────────────────────────
    // Items list mi0bot-verbatim: TUNE injects a constant carrier and
    // disables ALC, so Mic and ALC cannot logically source the TUN meter
    // — the prior items were fabrications.  Full meter routing wiring
    // is a follow-up task; this surface lands the combo so the page
    // matches mi0bot 1:1.
    m_comboTxTunMeter = new QComboBox(m_grpPATune);
    m_comboTxTunMeter->setObjectName(QStringLiteral("comboTXTUNMeter"));
    // From mi0bot-Thetis setup.designer.cs:47933-47938 [v2.10.3.13-beta2]
    m_comboTxTunMeter->addItem(QStringLiteral("Fwd Pwr"));
    m_comboTxTunMeter->addItem(QStringLiteral("Ref Pwr"));
    m_comboTxTunMeter->addItem(QStringLiteral("Fwd SWR"));
    m_comboTxTunMeter->addItem(QStringLiteral("SWR"));
    m_comboTxTunMeter->addItem(QStringLiteral("Off"));
    // DONE_WITH_CONCERNS [anan-g2e F6]: Thetis console.cs:14868-14882 [v2.10.3.15]
    // conditionally inserts "Ref Pwr" for ANAN_G2E and OrionMKII family
    // (//N1GP G2E added at console.cs:14873, //DH1KLM at console.cs:14876).
    // NereusSDR instead includes "Ref Pwr" statically for all boards above
    // (matched from mi0bot-Thetis setup.designer.cs:47933-47938). When a full
    // comboMeterTXMode port arrives, this combo should gain per-board gating so
    // low-power boards (no on-board PA directional coupler) hide "Ref Pwr".
    form->addRow(QStringLiteral("TX TUN Meter:"), m_comboTxTunMeter);

    // ── Fixed-mode tune-power spinbox ──────────────────────────────────────
    // Bounds / step / decimals / suffix are set in applyHpsdrModel() and
    // re-applied on every RadioModel::currentRadioChanged.  The default
    // (FIRST = ANAN100) keeps a sane Watts range until the first connect.
    m_fixedTunePwrSpin = new QDoubleSpinBox(m_grpPATune);
    m_fixedTunePwrSpin->setObjectName(QStringLiteral("udTXTunePower"));
    m_fixedTunePwrSpin->setProperty("nereusSetupId", "transmit.power.fixedTunePower");
    form->addRow(QStringLiteral("Fixed Tune Power:"), m_fixedTunePwrSpin);
    buildPulsedTuneRows(form);

    // Apply default-SKU bounds so a no-model test still gets a sensible
    // initial range; the constructor's applyHpsdrModel() call after
    // buildUI() overwrites this once the model knows its hardware.
    applyHpsdrModel(HPSDRModel::FIRST);

    // Issue #175 PR #194 review fix — bidirectional binding to
    // TransmitModel::tunePower.  Codex review found the spinbox was
    // constructed with bounds + enabled-state but no read/write to the
    // model: edits did nothing and "Use Fixed Drive" left the actual
    // tune-power value at default.
    //
    // SKU-aware unit conversion via tunePowerDisplayFromStored /
    // tunePowerStoredFromDisplay (mi0bot setup.cs:5305-5311 + 9395-9398
    // [v2.10.3.13-beta2]).  Forward and reverse paths are blocked through
    // QSignalBlocker on the reverse path to prevent feedback loops.
    if (model()) {
        TransmitModel& tx = model()->transmitModel();

        // Initial value from model (non-blocking — no slot connected yet).
        m_fixedTunePwrSpin->setValue(tunePowerDisplayFromStored(tx.tunePower()));

        // Spinbox → model.
        connect(m_fixedTunePwrSpin,
                qOverload<double>(&QDoubleSpinBox::valueChanged),
                this, [this](double display) {
            if (!model()) { return; }
            model()->transmitModel().setTunePower(
                tunePowerStoredFromDisplay(display));
        });

        // Model → spinbox (reverse, e.g. settings load or another editor).
        connect(&tx, &TransmitModel::tunePowerChanged, m_fixedTunePwrSpin,
                [this](int stored) {
            QSignalBlocker b(m_fixedTunePwrSpin);
            m_fixedTunePwrSpin->setValue(tunePowerDisplayFromStored(stored));
        });
    }

    // ── Wire model ↔ radios ────────────────────────────────────────────────
    if (model()) {
        TransmitModel& tx = model()->transmitModel();

        // Initial state from model.  Selects the matching radio without
        // emitting buttonClicked (setChecked-driven idToggled is suppressed
        // by the QSignalBlocker on the button group below).
        const DrivePowerSource initial = tx.tuneDrivePowerSource();
        QRadioButton* initialBtn = m_radTuneSlider;
        switch (initial) {
            case DrivePowerSource::Fixed:       initialBtn = m_radFixedDrive;  break;
            case DrivePowerSource::DriveSlider: initialBtn = m_radDriveSlider; break;
            case DrivePowerSource::TuneSlider:  initialBtn = m_radTuneSlider;  break;
        }
        {
            QSignalBlocker b(m_tuneDriveButtons);
            initialBtn->setChecked(true);
        }
        onTuneDriveSourceChanged(initial);

        // Radio → model.  Use idToggled (not buttonClicked) so the slot
        // fires both on user clicks and on programmatic setChecked() — the
        // latter matters for tests and for sync with the model-→-radio
        // reverse path.  Filter on `checked` so we react only to the
        // positive edge of the newly-selected button (the deselect of the
        // previous button fires checked=false which we ignore).
        connect(m_tuneDriveButtons, &QButtonGroup::idToggled,
                this, [this](int id, bool checked) {
            if (!checked) { return; }
            if (!model()) { return; }
            const auto src = static_cast<DrivePowerSource>(id);
            model()->transmitModel().setTuneDrivePowerSource(src);
            onTuneDriveSourceChanged(src);
        });

        // Model → radio (reverse).  When the source changes elsewhere
        // (settings load, or a remote window's Core reporting it), reflect
        // the change on the page.  The TX applet's sliders never change it.
        connect(&tx, &TransmitModel::tuneDrivePowerSourceChanged,
                this, [this](DrivePowerSource src) {
            QRadioButton* target = m_radTuneSlider;
            switch (src) {
                case DrivePowerSource::Fixed:       target = m_radFixedDrive;  break;
                case DrivePowerSource::DriveSlider: target = m_radDriveSlider; break;
                case DrivePowerSource::TuneSlider:  target = m_radTuneSlider;  break;
            }
            QSignalBlocker b(m_tuneDriveButtons);
            target->setChecked(true);
            onTuneDriveSourceChanged(src);
        });
    } else {
        // No-model path (test fixture).  Default to "Use Tune Slider" per
        // mi0bot designer initial state and keep the spinbox disabled.
        m_radTuneSlider->setChecked(true);
        onTuneDriveSourceChanged(DrivePowerSource::TuneSlider);
        // Even without a RadioModel the radio toggle must still update the
        // spinbox enabled state so users get visual feedback on the page.
        // Use idToggled (not buttonClicked) so programmatic setChecked()
        // also updates the spinbox state.
        connect(m_tuneDriveButtons, &QButtonGroup::idToggled,
                this, [this](int id, bool checked) {
            if (!checked) { return; }
            onTuneDriveSourceChanged(static_cast<DrivePowerSource>(id));
        });
    }

    addContent(m_grpPATune);
}

// Issue #175 Task 8 — flip the udTXTunePower enabled state so it tracks
// whether "Use Fixed Drive" is the active radio.  Mirrors the mi0bot
// designer wiring where the spinbox is meaningful only in Fixed mode.
void PowerPage::onTuneDriveSourceChanged(DrivePowerSource src)
{
    m_tuneSource = src;
    applyFixedTuneSpinGate();
}

// R-R3-49 (parity Task 5): "Use Fixed Drive" and, in a remote window, the
// version 5 gate. The spin box has no tooltip of its own; a closed gate
// shows its reason.
void PowerPage::applyFixedTuneSpinGate()
{
    if (!m_fixedTunePwrSpin) {
        return;
    }
    m_fixedTunePwrSpin->setEnabled(m_settingsPermitted
                                   && m_tuneSource == DrivePowerSource::Fixed);
    m_fixedTunePwrSpin->setToolTip(m_settingsPermitted ? QString() : m_settingsReason);
    m_fixedTunePwrSpin->setAccessibleDescription(
        m_settingsPermitted ? QString() : m_settingsReason);
}

void PowerPage::setTransmitSettingsPermittedAt(int version, bool permitted,
                                               const QString& reason)
{
    if (version == 11) {
        m_hfPaPermitted = permitted;
        m_hfPaReason = reason.isEmpty() ? IStationLink::transmitSettingsUnavailableReason()
                                        : reason;
        applyHfPaGate();
        return;
    }
    if (version != 5) {
        return;
    }
    m_settingsPermitted = permitted;
    m_settingsReason = reason.isEmpty() ? IStationLink::transmitSettingsUnavailableReason()
                                        : reason;
    gateTransmitControls({m_maxPowerSlider, m_chkAttOnTx, m_spinAttOnTxValue,
                          m_chkForceAttWhenPsOff, m_radDriveSlider, m_radTuneSlider,
                          m_radFixedDrive, m_chkSWRProtection, m_udSwrProtectionLimit,
                          m_chkSWRTuneProtection, m_udTunePowerSwrIgnore,
                          m_chkWindBackPowerSWR, m_chkTXInhibit, m_chkTXInhibitReverse},
                         permitted, m_settingsReason);
    applyFixedTuneSpinGate();
    applyPowerLimitsGate();
    applyPulsedTuneGate();
}

// ---------------------------------------------------------------------------
// Pulsed TUNE. From Thetis setup.designer.cs:46457-46646 and
// setup.cs:34403-34465 [v2.10.3.15] (chkPulsedTune, grpPulsedTune,
// updateTunePulseInfo). When the pulse does not fit, NereusSDR's TUNE sends a
// steady carrier, and the line says so.
// ---------------------------------------------------------------------------
void PowerPage::buildPulsedTuneRows(QFormLayout* form)
{
    m_chkPulsedTune = new QCheckBox(tr("Pulsed tune"), m_grpPATune);
    m_chkPulsedTune->setObjectName(QStringLiteral("chkPulsedTune"));
    form->addRow(m_chkPulsedTune);

    const auto spin = [this, form](const char* name, const QString& label, int lo, int hi,
                                   const QString& suffix) {
        auto* box = new QSpinBox(m_grpPATune);
        box->setObjectName(QLatin1String(name));
        box->setRange(lo, hi);
        box->setSuffix(suffix);
        box->setKeyboardTracking(false);
        NumberBoxGuard::attach(box);
        // A number typed and left as it was: any refresh it held back.
        connect(box, &QSpinBox::editingFinished, this, &PowerPage::refreshPulsedTune);
        form->addRow(label, box);
        return box;
    };
    using Tx = TransmitModel;
    m_pulsedTuneRate = spin("nudPulsedTune_window", tr("Pulses per second:"),
                            Tx::kPulsedTuneRateMin, Tx::kPulsedTuneRateMax, QString());
    m_pulsedTuneOnPercent = spin("nudPulsedTune_percent", tr("On time:"),
                                 Tx::kPulsedTuneOnPercentMin, Tx::kPulsedTuneOnPercentMax,
                                 QStringLiteral(" %"));
    m_pulsedTuneRampMs = spin("nudPulsedTune_ramp", tr("Ramp:"),
                              Tx::kPulsedTuneRampMsMin, Tx::kPulsedTuneRampMsMax,
                              QStringLiteral(" ms"));
    m_pulsedTuneInfo = new QLabel(m_grpPATune);
    m_pulsedTuneInfo->setObjectName(QStringLiteral("lblTunedPulse_info"));
    m_pulsedTuneInfo->setWordWrap(true);
    form->addRow(m_pulsedTuneInfo);

    if (model()) {
        Tx& tx = model()->transmitModel();
        connect(m_chkPulsedTune, &QCheckBox::toggled, &tx, &Tx::setPulsedTune);
        connect(m_pulsedTuneRate, &QSpinBox::valueChanged, &tx, &Tx::setPulsedTuneRate);
        connect(m_pulsedTuneOnPercent, &QSpinBox::valueChanged, &tx, &Tx::setPulsedTuneOnPercent);
        connect(m_pulsedTuneRampMs, &QSpinBox::valueChanged, &tx, &Tx::setPulsedTuneRampMs);
        connect(&tx, &Tx::pulsedTuneChanged, this, &PowerPage::refreshPulsedTune);
        connect(&tx, &Tx::pulsedTuneRateChanged, this, &PowerPage::refreshPulsedTune);
        connect(&tx, &Tx::pulsedTuneOnPercentChanged, this, &PowerPage::refreshPulsedTune);
        connect(&tx, &Tx::pulsedTuneRampMsChanged, this, &PowerPage::refreshPulsedTune);
        connect(&tx, &Tx::pulsedTuneMinOnMsChanged, this, &PowerPage::refreshPulsedTune);
        connect(model(), &RadioModel::pulsedTuneAvailabilityChanged,
                this, &PowerPage::applyPulsedTuneGate);
    }
    refreshPulsedTune();
}

void PowerPage::refreshPulsedTune()
{
    if (model()) {
        const TransmitModel& tx = model()->transmitModel();
        const QSignalBlocker b1(m_chkPulsedTune);
        const QSignalBlocker b2(m_pulsedTuneRate);
        const QSignalBlocker b3(m_pulsedTuneOnPercent);
        const QSignalBlocker b4(m_pulsedTuneRampMs);
        m_chkPulsedTune->setChecked(tx.pulsedTune());
        const auto show = [](QSpinBox* box, int value) {
            if (!NumberBoxGuard::isBeingTyped(box)) { box->setValue(value); }
        };
        show(m_pulsedTuneRate, tx.pulsedTuneRate());
        show(m_pulsedTuneOnPercent, tx.pulsedTuneOnPercent());
        show(m_pulsedTuneRampMs, tx.pulsedTuneRampMs());

        // Thetis's four figures and its verdict, in words.
        const TransmitModel::PulsedTuneTiming t = tx.pulsedTuneTiming();
        const QString figures = tr("One pulse takes %1 ms (%2 ms on, %3 ms of ramps) of the %4 ms it has.")
                                    .arg(double(t.total), 0, 'f', 2)
                                    .arg(double(t.duty), 0, 'f', 2)
                                    .arg(double(t.totalRamp), 0, 'f', 0)
                                    .arg(double(t.window), 0, 'f', 2);
        m_pulsedTuneInfo->setText(figures + QLatin1Char('\n')
            + (!t.fits() ? tr("It does not fit, so TUNE sends a steady carrier.")
               : !t.longEnough()
                   ? tr("The on time is too short. This radio needs %1 ms to read the SWR, "
                        "so TUNE sends a steady carrier.").arg(tx.pulsedTuneMinOnMs())
                   : tr("It fits.")));
        m_pulsedTuneInfo->setStyleSheet(
            QStringLiteral("QLabel:enabled { color: %1; }")
                .arg(QLatin1String(t.pulses() ? Style::kGreenText : Style::kRedBorder)));
    }
    applyPulsedTuneGate();
}

void PowerPage::applyPulsedTuneGate()
{
    if (!m_pulsedTuneInfo) {
        return;
    }
    const QString reason = !m_settingsPermitted ? m_settingsReason
        : model() ? model()->pulsedTuneUnavailableReason() : QString();
    const bool on = m_chkPulsedTune->isChecked();
    const auto gate = [](QWidget* w, const QString& why, const QString& what) {
        w->setEnabled(why.isEmpty());
        w->setToolTip(why.isEmpty() ? what : why);
        w->setAccessibleDescription(why);
    };
    const QString off = !reason.isEmpty() ? reason
        : on ? QString() : tr("Turn on Pulsed tune to use this.");
    gate(m_chkPulsedTune, reason,
         tr("TUNE sends short pulses instead of a steady carrier, at the same tune power. "
            "A change takes effect the next time you press TUNE."));
    gate(m_pulsedTuneRate, off, tr("How many pulses TUNE sends each second."));
    gate(m_pulsedTuneOnPercent, off,
         tr("How much of each pulse's time is at full tune power, not counting the ramps."));
    gate(m_pulsedTuneRampMs, off,
         tr("How long the power takes to rise at the start of a pulse, and to fall at the end."));
    gate(m_pulsedTuneInfo, off, QString());
}

// ---------------------------------------------------------------------------
// Power Limits: the most each band's RF Power and Tune slider can send.
// Thetis keeps the same two limits per band (console.cs limitPower_by_band,
// limitTunePower_by_band [v2.10.3.15]) and sets them only by dragging the
// slider with the right button; NereusSDR shows them here and in the
// sliders' right-click menu (JJ, 2026-12-25).
// ---------------------------------------------------------------------------
namespace {

// A limit in slider steps, shown as the slider's own number is: 0 to 99 (dB
// on the Hermes Lite 2), and Off at the slider's top.
class PowerLimitSpin : public QSpinBox {
public:
    PowerLimitSpin(bool tune, QWidget* parent)
        : QSpinBox(parent)
        , m_tune(tune)
    {
        setKeyboardTracking(false);
        applyRadio(HPSDRModel::FIRST);
    }

    void applyRadio(HPSDRModel radio)
    {
        m_radio = radio;
        setRange(0, m_tune ? tuneSliderMaxFor(radio) : rfPowerSliderMaxFor(radio));
        setSingleStep(m_tune ? tuneSliderStepFor(radio) : rfPowerSliderStepFor(radio));
        updateGeometry();
    }

    HPSDRModel radio() const { return m_radio; }

    // What TransmitModel stores: the slider's top is no limit.
    int storedLimit() const { return value() >= maximum() ? TransmitModel::kPowerLimitOff : value(); }

protected:
    QString textFromValue(int value) const override
    {
        if (value >= maximum()) {
            return PowerPage::tr("Off");
        }
        const QString unit = QString::fromLatin1(powerSliderShownUnitFor(m_radio));
        const QString number = QString::number(shown(value), 'f', powerSliderShownDecimalsFor(m_radio));
        return unit.isEmpty() ? number : number + QLatin1Char(' ') + unit;
    }

    int valueFromText(const QString& text) const override
    {
        const std::optional<double> number = numberIn(text);
        if (!number) {
            return maximum();   // "Off"
        }
        int best = maximum();
        for (int value = 0; value <= maximum(); value += singleStep()) {
            if (std::abs(shown(value) - *number) < std::abs(shown(best) - *number)) {
                best = value;
            }
        }
        return best;
    }

    QValidator::State validate(QString& text, int&) const override
    {
        const QString typed = text.trimmed();
        const QString off = PowerPage::tr("Off");
        if (typed.compare(off, Qt::CaseInsensitive) == 0) {
            return QValidator::Acceptable;
        }
        if (typed.isEmpty() || typed == QLatin1String("-")
            || off.startsWith(typed, Qt::CaseInsensitive)) {
            return QValidator::Intermediate;
        }
        const std::optional<double> number = numberIn(typed);
        if (!number || *number > shown(maximum())) {
            return QValidator::Invalid;
        }
        return *number >= shown(0) ? QValidator::Acceptable : QValidator::Invalid;
    }

private:
    double shown(int value) const
    {
        return m_tune ? tuneSliderShownFor(m_radio, value) : rfPowerShownFor(m_radio, value);
    }

    std::optional<double> numberIn(const QString& text) const
    {
        QString digits = text.trimmed();
        const QString unit = QString::fromLatin1(powerSliderShownUnitFor(m_radio));
        if (!unit.isEmpty() && digits.endsWith(unit, Qt::CaseInsensitive)) {
            digits.chop(unit.size());
        }
        bool ok = false;
        const double number = digits.trimmed().toDouble(&ok);
        return ok ? std::optional<double>(number) : std::nullopt;
    }

    bool m_tune;
    HPSDRModel m_radio{HPSDRModel::FIRST};
};

} // namespace

void PowerPage::buildPowerLimitsGroup()
{
    auto* group = new QGroupBox(tr("Power Limits"), this);
    group->setObjectName(QStringLiteral("grpPowerLimits"));
    auto* layout = new QVBoxLayout(group);
    layout->setSpacing(6);

    auto* note = new QLabel(tr("The most the RF Power and Tune sliders can send on each band. "
                               "A red mark on the slider shows the limit."), group);
    note->setWordWrap(true);
    layout->addWidget(note);

    m_powerLimitsReason = new QLabel(group);
    m_powerLimitsReason->setObjectName(QStringLiteral("powerLimitsUnavailableNote"));
    m_powerLimitsReason->setWordWrap(true);
    m_powerLimitsReason->hide();
    layout->addWidget(m_powerLimitsReason);

    // The bands in two blocks side by side, so the page stays short.
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(4);
    layout->addLayout(grid);
    constexpr int kBlockColumns = 4;   // band, RF Power, Tune, gap
    constexpr int kRowsPerBlock = (kPerBandStateCount + 1) / 2;
    for (int block = 0; block < 2; ++block) {
        const int column = block * kBlockColumns;
        grid->addWidget(new QLabel(tr("Band"), group), 0, column);
        grid->addWidget(new QLabel(tr("RF Power"), group), 0, column + 1);
        grid->addWidget(new QLabel(tr("Tune"), group), 0, column + 2);
        grid->setColumnMinimumWidth(column + 3, 16);
    }
    grid->setColumnStretch(2 * kBlockColumns, 1);

    for (int slot = 0; slot < kPerBandStateCount; ++slot) {
        const Band band = bandFromPerBandStateSlot(slot);
        const int row = 1 + slot % kRowsPerBlock;
        const int column = (slot / kRowsPerBlock) * kBlockColumns;
        grid->addWidget(new QLabel(bandLabel(band), group), row, column);
        for (const bool tune : {false, true}) {
            auto* spin = new PowerLimitSpin(tune, group);
            NumberBoxGuard::attach(spin);
            spin->setObjectName((tune ? QStringLiteral("tuneLimit_%1") : QStringLiteral("rfPowerLimit_%1"))
                                    .arg(bandKeyName(band)));
            const QString what = (tune ? tr("The most the Tune slider can send on %1.")
                                       : tr("The most the RF Power slider can send on %1."))
                                     .arg(bandLabel(band));
            spin->setToolTip(what);
            spin->setAccessibleName((tune ? tr("Tune limit, %1") : tr("RF Power limit, %1"))
                                        .arg(bandLabel(band)));
            grid->addWidget(spin, row, column + (tune ? 2 : 1));
            (tune ? m_tuneLimitSpins : m_rfPowerLimitSpins).append(spin);
            connect(spin, &QSpinBox::valueChanged, this, [this, spin, tune, band] {
                if (model() && !model()->requestPowerLimit(tune, band, spin->storedLimit()).isEmpty()) {
                    // Refused: back to the limit in force, and why not.
                    refreshPowerLimits();
                    applyPowerLimitsGate();
                }
            });
            // A number typed and left as it was: any refresh it held back.
            connect(spin, &QSpinBox::editingFinished, this, &PowerPage::refreshPowerLimits);
        }
    }
    addContent(group);

    if (model()) {
        const TransmitModel& tx = model()->transmitModel();
        connect(&tx, &TransmitModel::limitPowerByBandJsonChanged, this, &PowerPage::refreshPowerLimits);
        connect(&tx, &TransmitModel::limitTunePowerByBandJsonChanged,
                this, &PowerPage::refreshPowerLimits);
        connect(model(), &RadioModel::powerLimitRequestsAnswered, this, &PowerPage::refreshPowerLimits);
        connect(model(), &RadioModel::powerLimitAvailabilityChanged,
                this, &PowerPage::applyPowerLimitsGate);
        connect(model(), &RadioModel::paGainCalStateChanged, this, &PowerPage::applyPowerLimitsGate);
    }
    refreshPowerLimits();
    applyPowerLimitsGate();
}

void PowerPage::refreshPowerLimits()
{
    // While the Core has yet to answer, the boxes keep what was typed; an
    // earlier step's value does not come back over it.
    if (!model() || model()->powerLimitRequestPending()) {
        return;
    }
    const TransmitModel& tx = model()->transmitModel();
    const HPSDRModel radio = model()->hardwareProfile().model;
    for (int slot = 0; slot < m_tuneLimitSpins.size(); ++slot) {
        const Band band = bandFromPerBandStateSlot(slot);
        for (const bool tune : {false, true}) {
            auto* spin = static_cast<PowerLimitSpin*>((tune ? m_tuneLimitSpins
                                                            : m_rfPowerLimitSpins).at(slot));
            if (NumberBoxGuard::isBeingTyped(spin) && spin->radio() == radio) {
                continue;
            }
            const QSignalBlocker blocker(spin);
            spin->applyRadio(radio);
            spin->setValue(tune ? tx.limitTunePowerForBand(band) : tx.limitPowerForBand(band));
        }
    }
}

void PowerPage::applyPowerLimitsGate()
{
    // The window's own reason is said once for the whole page (SetupDialog).
    const QString shown = m_settingsPermitted && model() ? model()->powerLimitUnavailableReason(true)
                                                         : QString();
    m_powerLimitsReason->setText(shown);
    m_powerLimitsReason->setVisible(!shown.isEmpty());
    for (const bool tune : {false, true}) {
        const QString reason = !m_settingsPermitted ? m_settingsReason
            : model() ? model()->powerLimitUnavailableReason(tune) : QString();
        const QVector<QSpinBox*>& spins = tune ? m_tuneLimitSpins : m_rfPowerLimitSpins;
        gateTransmitControls(QList<QWidget*>(spins.cbegin(), spins.cend()), reason.isEmpty(), reason);
    }
}

void PowerPage::refreshStationKeys(const QString& key)
{
    auto& s = AppSettings::instance();
    const auto box = [&s, &key](QCheckBox* check, const char* name) {
        if (!check || (!key.isEmpty() && key != QLatin1String(name))) {
            return;
        }
        const QSignalBlocker b(check);
        check->setChecked(s.value(QLatin1String(name), QStringLiteral("False")).toString()
                          == QStringLiteral("True"));
    };
    box(m_chkSWRProtection, "SwrProtectionEnabled");
    box(m_chkSWRTuneProtection, "SwrTuneProtectionEnabled");
    box(m_chkWindBackPowerSWR, "WindBackPowerSwr");
    box(m_chkTXInhibit, "TxInhibitMonitorEnabled");
    box(m_chkTXInhibitReverse, "TxInhibitMonitorReversed");
    box(m_chkHFTRRelay, RadioModel::kDisableHfPaKey);
    if (m_udSwrProtectionLimit
        && (key.isEmpty() || key == QLatin1String("SwrProtectionLimit"))) {
        const QSignalBlocker b(m_udSwrProtectionLimit);
        m_udSwrProtectionLimit->setValue(
            s.value(QStringLiteral("SwrProtectionLimit"), QStringLiteral("2.0")).toDouble());
    }
    if (m_udTunePowerSwrIgnore
        && (key.isEmpty() || key == QLatin1String("TunePowerSwrIgnore"))) {
        const QSignalBlocker b(m_udTunePowerSwrIgnore);
        m_udTunePowerSwrIgnore->setValue(
            s.value(QStringLiteral("TunePowerSwrIgnore"), QStringLiteral("35")).toInt());
    }
}

// Issue #175 Task 8 — per-SKU bounds on the Fixed-mode spinbox.
// From mi0bot-Thetis setup.cs:20328-20331 [v2.10.3.13-beta2] HERMESLITE
// branch; ANAN/Saturn/Orion paths keep the canonical 0..100 W range.
//
// Issue #175 PR #194 review fix: also refresh the displayed value via the
// SKU-aware conversion so a runtime SKU swap (RadioModel::currentRadioChanged)
// re-renders the cached TransmitModel::tunePower() in the new units.
void PowerPage::applyHpsdrModel(HPSDRModel m)
{
    // Fixed-mode spinbox (Task 8).
    if (m_fixedTunePwrSpin) {
        // R-R3-46 (carried): blocked before the range changes, not only
        // around setValue(): a narrower range clamps the value, and the
        // clamp's valueChanged would write that clamped tune power to the
        // model (locally, and in a remote window when the Core's radio
        // changes while the page is open).
        QSignalBlocker rangeBlock(m_fixedTunePwrSpin);
        m_fixedTunePwrSpin->setRange(static_cast<double>(fixedTuneSpinboxMinFor(m)),
                                     static_cast<double>(fixedTuneSpinboxMaxFor(m)));
        m_fixedTunePwrSpin->setSingleStep(static_cast<double>(fixedTuneSpinboxStepFor(m)));
        m_fixedTunePwrSpin->setDecimals(fixedTuneSpinboxDecimalsFor(m));
        m_fixedTunePwrSpin->setSuffix(QString::fromLatin1(fixedTuneSpinboxSuffixFor(m)));

        // Re-render the stored tunePower() in the new SKU's display units.
        // Use the model's hpsdrModel() rather than the parameter `m` so the
        // conversion matches the live SKU (caller invariant: applyHpsdrModel
        // is called after RadioModel::currentRadioChanged commits the
        // hardware profile).  Block to suppress the forward connect.
        if (model()) {
            m_fixedTunePwrSpin->setValue(
                tunePowerDisplayFromStored(model()->transmitModel().tunePower()));
        }
    }
}

// Issue #175 PR #194 review fix — SKU-aware unit conversion for the
// Fixed-mode tune-power spinbox.  See declarations in TransmitSetupPages.h
// for the formulae.  Conversions read TransmitModel::hpsdrModel() so they
// always match the live SKU and stay correct across runtime swaps.
double PowerPage::tunePowerDisplayFromStored(int stored)
{
    // HpsdrModel.h's tunePowerShownFor (mi0bot setup.cs:5307
    // [v2.10.3.13-beta2], with C#'s integer division), which the Core's
    // catalogue reads too.
    const HPSDRModel sku = model() ? model()->transmitModel().hpsdrModel() : HPSDRModel::FIRST;
    return tunePowerShownFor(sku, stored);
}

int PowerPage::tunePowerStoredFromDisplay(double display)
{
    // HpsdrModel.h's tunePowerStoredFromShown (mi0bot setup.cs:9396-9397
    // [v2.10.3.13-beta2]; rounded to the nearest legal sub-step).
    const HPSDRModel sku = model() ? model()->transmitModel().hpsdrModel() : HPSDRModel::FIRST;
    return tunePowerStoredFromShown(sku, display);
}

// ---------------------------------------------------------------------------
// PowerPage helpers (Tasks 9-11)
// ---------------------------------------------------------------------------

// Task 9 — SWR Protection
// From Thetis setup.designer.cs:5793-5924 [v2.10.3.13]
void PowerPage::buildSwrProtectionGroup()
{
    auto& s = AppSettings::instance();

    auto* group = new QGroupBox(tr("SWR Protection"), this);
    group->setObjectName(QStringLiteral("grpSWRProtectionControl"));
    auto* layout = new QFormLayout(group);
    layout->setSpacing(6);

    // chkSWRProtection — From Thetis setup.designer.cs:5913-5924 [v2.10.3.13]
    m_chkSWRProtection = new QCheckBox(tr("Enable Protection SWR >"), group);
    m_chkSWRProtection->setObjectName(QStringLiteral("chkSWRProtection"));
    m_chkSWRProtection->setProperty("nereusSetupId", "transmit.power.SwrProtectionEnabled");
    // From Thetis setup.designer.cs:5922 [v2.10.3.13]
    m_chkSWRProtection->setToolTip(tr("Show a visual SWR warning in the spectral area"));
    m_chkSWRProtection->setChecked(
        s.value(QStringLiteral("SwrProtectionEnabled"), QStringLiteral("False")).toString() == QStringLiteral("True"));
    connect(m_chkSWRProtection, &QCheckBox::toggled, this, [this](bool on) {
        const QString value = on ? QStringLiteral("True") : QStringLiteral("False");
        AppSettings::instance().setValue(QStringLiteral("SwrProtectionEnabled"), value);
        // R-R3-49 (parity Task 5): applied at once, as Thetis does; a
        // remote window's save goes to the Core, which applies it there.
        if (model() && model()->ownsLocalDsp()) {
            model()->applySwrProtectionSetting(QStringLiteral("SwrProtectionEnabled"), value);
        }
    });
    layout->addRow(QString(), m_chkSWRProtection);

    // udSwrProtectionLimit — From Thetis setup.designer.cs:5832-5860 [v2.10.3.13]
    // Min=1.0, Max=5.0, Increment=0.1, DecimalPlaces=1, Default=2.0 (Value=20, 65536→one decimal)
    m_udSwrProtectionLimit = new QDoubleSpinBox(group);
    m_udSwrProtectionLimit->setObjectName(QStringLiteral("udSwrProtectionLimit"));
    m_udSwrProtectionLimit->setProperty("nereusSetupId", "transmit.power.SwrProtectionLimit");
    m_udSwrProtectionLimit->setRange(1.0, 5.0);
    m_udSwrProtectionLimit->setSingleStep(0.1);
    m_udSwrProtectionLimit->setDecimals(1);
    m_udSwrProtectionLimit->setValue(
        s.value(QStringLiteral("SwrProtectionLimit"), QStringLiteral("2.0")).toDouble());
    connect(m_udSwrProtectionLimit, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        const QString value = QString::number(v, 'f', 1);
        AppSettings::instance().setValue(QStringLiteral("SwrProtectionLimit"), value);
        // R-R3-49 (parity Task 5): applied at once (see the box above).
        if (model() && model()->ownsLocalDsp()) {
            model()->applySwrProtectionSetting(QStringLiteral("SwrProtectionLimit"), value);
        }
    });
    layout->addRow(tr("SWR Limit:"), m_udSwrProtectionLimit);

    // chkSWRTuneProtection — From Thetis setup.designer.cs:5901-5911 [v2.10.3.13]
    m_chkSWRTuneProtection = new QCheckBox(tr("Ignore when Tune Pwr <"), group);
    m_chkSWRTuneProtection->setObjectName(QStringLiteral("chkSWRTuneProtection"));
    m_chkSWRTuneProtection->setProperty("nereusSetupId", "transmit.power.SwrTuneProtectionEnabled");
    // From Thetis setup.designer.cs:5909 [v2.10.3.13]
    m_chkSWRTuneProtection->setToolTip(tr("Disables SWR Protection during Tune."));
    m_chkSWRTuneProtection->setChecked(
        s.value(QStringLiteral("SwrTuneProtectionEnabled"), QStringLiteral("False")).toString() == QStringLiteral("True"));
    connect(m_chkSWRTuneProtection, &QCheckBox::toggled, this, [this](bool on) {
        const QString value = on ? QStringLiteral("True") : QStringLiteral("False");
        AppSettings::instance().setValue(QStringLiteral("SwrTuneProtectionEnabled"), value);
        // R-R3-49 (parity Task 5): applied at once, as Thetis does; a
        // remote window's save goes to the Core, which applies it there.
        if (model() && model()->ownsLocalDsp()) {
            model()->applySwrProtectionSetting(QStringLiteral("SwrTuneProtectionEnabled"), value);
        }
    });
    layout->addRow(QString(), m_chkSWRTuneProtection);

    // udTunePowerSwrIgnore — From Thetis setup.designer.cs:5872-5899 [v2.10.3.13]
    // Min=5, Max=50, Increment=1, Default=35
    m_udTunePowerSwrIgnore = new QSpinBox(group);
    m_udTunePowerSwrIgnore->setObjectName(QStringLiteral("udTunePowerSwrIgnore"));
    m_udTunePowerSwrIgnore->setProperty("nereusSetupId", "transmit.power.TunePowerSwrIgnore");
    m_udTunePowerSwrIgnore->setRange(5, 50);
    m_udTunePowerSwrIgnore->setSingleStep(1);
    m_udTunePowerSwrIgnore->setValue(
        s.value(QStringLiteral("TunePowerSwrIgnore"), QStringLiteral("35")).toInt());
    connect(m_udTunePowerSwrIgnore, &QSpinBox::valueChanged, this, [this](int v) {
        const QString value = QString::number(v);
        AppSettings::instance().setValue(QStringLiteral("TunePowerSwrIgnore"), value);
        // R-R3-49 (parity Task 5): applied at once (see the box above).
        if (model() && model()->ownsLocalDsp()) {
            model()->applySwrProtectionSetting(QStringLiteral("TunePowerSwrIgnore"), value);
        }
    });
    layout->addRow(tr("Tune Pwr (W):"), m_udTunePowerSwrIgnore);

    // chkWindBackPowerSWR — From Thetis setup.designer.cs:5809-5820 [v2.10.3.13]
    m_chkWindBackPowerSWR = new QCheckBox(tr("Reduce Pwr if protected"), group);
    m_chkWindBackPowerSWR->setObjectName(QStringLiteral("chkWindBackPowerSWR"));
    m_chkWindBackPowerSWR->setProperty("nereusSetupId", "transmit.power.WindBackPowerSwr");
    // From Thetis setup.designer.cs:5818 [v2.10.3.13]
    m_chkWindBackPowerSWR->setToolTip(tr("Winds back the power if high swr protection kicks in"));
    m_chkWindBackPowerSWR->setChecked(
        s.value(QStringLiteral("WindBackPowerSwr"), QStringLiteral("False")).toString() == QStringLiteral("True"));
    connect(m_chkWindBackPowerSWR, &QCheckBox::toggled, this, [this](bool on) {
        const QString value = on ? QStringLiteral("True") : QStringLiteral("False");
        AppSettings::instance().setValue(QStringLiteral("WindBackPowerSwr"), value);
        // R-R3-49 (parity Task 5): applied at once, as Thetis does; a
        // remote window's save goes to the Core, which applies it there.
        if (model() && model()->ownsLocalDsp()) {
            model()->applySwrProtectionSetting(QStringLiteral("WindBackPowerSwr"), value);
        }
    });
    layout->addRow(QString(), m_chkWindBackPowerSWR);

    addContent(group);
}

// Task 10 — External TX Inhibit
// From Thetis setup.designer.cs:46626-46657 [v2.10.3.13]
void PowerPage::buildExternalTxInhibitGroup()
{
    auto& s = AppSettings::instance();

    auto* group = new QGroupBox(tr("External TX Inhibit"), this);
    group->setObjectName(QStringLiteral("grpExtTXInhibit"));
    auto* layout = new QVBoxLayout(group);
    layout->setSpacing(6);

    // chkTXInhibit — From Thetis setup.designer.cs:46637-46646 [v2.10.3.13]
    m_chkTXInhibit = new QCheckBox(tr("Update with TX Inhibit state"), group);
    m_chkTXInhibit->setObjectName(QStringLiteral("chkTXInhibit"));
    m_chkTXInhibit->setProperty("nereusSetupId", "transmit.power.TxInhibitMonitorEnabled");
    // From Thetis setup.designer.cs:46645 [v2.10.3.13] (reworded, R-R3-49
    // group A fix wave M8: the original names Thetis, "Thetis will update
    // on TX inhibit state change").
    m_chkTXInhibit->setToolTip(tr("NereusSDR follows the radio's TX inhibit input when it changes."));
    m_chkTXInhibit->setChecked(
        s.value(QStringLiteral("TxInhibitMonitorEnabled"), QStringLiteral("False")).toString() == QStringLiteral("True"));
    // Task 13: the box applies at once, as Thetis
    // chkTXInhibit_CheckedChanged does (setup.cs:16660-16663 [v2.10.3.15]):
    //   console.UseTxInhibit = chkTXInhibit.Checked;
    // RadioModel saves it; a remote window's save reaches the Core, which
    // applies it to its own gate (StationServer).
    connect(m_chkTXInhibit, &QCheckBox::toggled, this, [this](bool on) {
        if (model() != nullptr) {
            model()->setUseTxInhibit(on);
            return;
        }
        AppSettings::instance().setValue(QStringLiteral("TxInhibitMonitorEnabled"), on ? QStringLiteral("True") : QStringLiteral("False"));
    });
    layout->addWidget(m_chkTXInhibit);

    // chkTXInhibitReverse — From Thetis setup.designer.cs:46648-46657 [v2.10.3.13]
    m_chkTXInhibitReverse = new QCheckBox(tr("Reversed logic"), group);
    m_chkTXInhibitReverse->setObjectName(QStringLiteral("chkTXInhibitReverse"));
    m_chkTXInhibitReverse->setProperty("nereusSetupId", "transmit.power.TxInhibitMonitorReversed");
    // From Thetis setup.designer.cs:46656 [v2.10.3.13]
    m_chkTXInhibitReverse->setToolTip(tr("Reverse the input state logic"));
    m_chkTXInhibitReverse->setChecked(
        s.value(QStringLiteral("TxInhibitMonitorReversed"), QStringLiteral("False")).toString() == QStringLiteral("True"));
    // Task 13: from Thetis setup.cs:16664-16667 [v2.10.3.15]:
    //   console.ReverseTxInhibit = chkTXInhibitReverse.Checked;
    connect(m_chkTXInhibitReverse, &QCheckBox::toggled, this, [this](bool on) {
        if (model() != nullptr) {
            model()->setReverseTxInhibit(on);
            return;
        }
        AppSettings::instance().setValue(QStringLiteral("TxInhibitMonitorReversed"), on ? QStringLiteral("True") : QStringLiteral("False"));
    });
    layout->addWidget(m_chkTXInhibitReverse);

    addContent(group);
}

// Issue #175 Wave 1: dropped Block TX on RX antennas group from PowerPage.
// The checkboxes were writing dead AppSettings keys (AlexAnt2RxOnly /
// AlexAnt3RxOnly) that nothing ever read.  The live editor for the same
// setting lives at Hardware → Antenna/ALEX → Antenna Control
// (AntennaAlexAntennaControlTab via AlexController, persisted per-MAC at
// hardware/<mac>/alex/antenna/blockTxAnt2).  Thetis hosts the checkboxes
// once on panelAlexRXAntControl (setup.designer.cs:6720-6721
// [v2.10.3.13-beta2]).

// Task 11b — PA Control (Disable HF PA)
// From Thetis setup.designer.cs:5780-5791 [v2.10.3.13]
void PowerPage::buildHfPaGroup()
{
    auto& s = AppSettings::instance();

    auto* group = new QGroupBox(tr("PA Control"), this);
    group->setObjectName(QStringLiteral("grpHfPaControl"));
    auto* layout = new QVBoxLayout(group);
    layout->setSpacing(6);

    // chkHFTRRelay — From Thetis setup.designer.cs:5780-5791 [v2.10.3.13]
    m_chkHFTRRelay = new QCheckBox(tr("Disable HF PA"), group);
    m_chkHFTRRelay->setObjectName(QStringLiteral("chkHFTRRelay"));
    m_chkHFTRRelay->setProperty("nereusSetupId", "transmit.power.DisableHfPa");
    // From Thetis setup.designer.cs:5789 [v2.10.3.13]
    m_chkHFTRRelay->setToolTip(tr("Disables HF PA."));
    m_chkHFTRRelay->setChecked(
        s.value(QLatin1String(RadioModel::kDisableHfPaKey), QStringLiteral("False")).toString()
        == QStringLiteral("True"));
    // Applied at once, as Thetis does (setup.cs:16750-16754 [v2.10.3.15]:
    // console.HFTRRelay = chkHFTRRelay.Checked); a remote window's save goes
    // to the Core, which applies it there (StationServer).
    connect(m_chkHFTRRelay, &QCheckBox::toggled, this, [this](bool on) {
        AppSettings::instance().setValue(QLatin1String(RadioModel::kDisableHfPaKey),
                                         on ? QStringLiteral("True") : QStringLiteral("False"));
        if (model() && model()->ownsLocalDsp()) {
            model()->applyDisableHfPaSetting();
        }
    });
    layout->addWidget(m_chkHFTRRelay);

    addContent(group);
}

// "Disable HF PA" is disabled with its reason, never hidden: in a remote
// window until the Core takes it (transmitSettingsVersion 11), and on a
// radio that has no such switch, where Thetis hides the box
// (setup.cs:6321-6327 [v2.10.3.15]; RadioModel::hfPaSwitchAvailable).
void PowerPage::applyHfPaGate()
{
    if (!m_chkHFTRRelay) {
        return;
    }
    const bool available = !model()
        || RadioModel::hfPaSwitchAvailable(model()->hardwareProfile().model);
    const bool open = m_hfPaPermitted && available;
    m_chkHFTRRelay->setEnabled(open);
    const QString reason = !m_hfPaPermitted ? m_hfPaReason
        : !available                        ? RadioModel::hfPaSwitchUnavailableReason()
                                            : QString();
    m_chkHFTRRelay->setToolTip(open ? tr("Disables HF PA.") : reason);
    m_chkHFTRRelay->setAccessibleDescription(reason);
}

// ---------------------------------------------------------------------------
// TxProfilesPage
// ---------------------------------------------------------------------------

TxProfilesPage::TxProfilesPage(RadioModel* model, QWidget* parent)
    : SetupPage(QStringLiteral("TX Profiles"), model, parent)
{
    buildUI();
}

void TxProfilesPage::buildUI()
{
    NereusSDR::Style::applyDarkPageStyle(this);

    // Issue #175 Wave 1 follow-up — page body was a fully disabled
    // placeholder (5 controls all setEnabled(false), zero connect()).
    // The live TX-profile editor lives at Setup → Audio → TX Profile
    // (TxProfileSetupPage, fully wired to MicProfileManager).  Thetis
    // ships grpTXProfile (combo + Save/Delete) directly on tpTransmit
    // at mi0bot setup.designer.cs:47829-47836 [v2.10.3.13-beta2];
    // no dedicated "TX Profiles" tab page exists upstream.  Leaf
    // retained in SetupDialog tree per JJ's direction (IA reshape
    // decisions deferred to a separate audit).
    auto* info = new QLabel(
        QStringLiteral("TX Profile editing has moved to Setup → Audio "
                       "→ TX Profile."),
        this);
    info->setAlignment(Qt::AlignCenter);
    info->setWordWrap(true);
    info->setStyleSheet(QStringLiteral(
        "QLabel { color: #b0c0d0; font-style: italic; "
        " background: #1a2a3a; border: 1px solid #203040; "
        " border-radius: 3px; padding: 12px; }"));
    addContent(info);
}

// ---------------------------------------------------------------------------
// SpeechProcessorPage — TX dashboard (NereusSDR-spin)
//
// No direct Thetis equivalent.  This page summarises every WDSP TXA speech-
// chain stage (txa[ch] members in `wdsp/TXA.c:create_txa` [v2.10.3.13]:
// eqp / leveler / cfcomp+cfir / compressor / phrot / amsq / alc) and offers
// fast jumps to the per-stage Setup pages where each is configured.
// ---------------------------------------------------------------------------

namespace {

// Filled / hollow circle Unicode characters used for the stage status dot.
constexpr QChar kFilledCircle = QChar(0x25CF);  // ●
constexpr QChar kHollowCircle = QChar(0x25CB);  // ○

// Coloured stylesheet applied to the dot QLabel based on its state.
//   on   → bright green (#20e070)
//   off  → muted grey  (#607080)
//   alc  → cyan         (#00b4d8)  for the "always-on" callout
QString dotStyleFor(bool on)
{
    // Workspace look (status lights by meaning, D21, settled 2026-10-10):
    // on is the decided ok through the colour table's row; off is the
    // inactive text colour, which the scale grey #607080 does not name.
    const QString colour = on ? QStringLiteral("#20e070")
                              : WorkspacePreview::roleColourName("#607080", "text-inactive");
    return QStringLiteral("QLabel { color: %1; font-size: 14px; font-weight: bold; }").arg(colour);
}

}  // namespace

SpeechProcessorPage::SpeechProcessorPage(RadioModel* model, QWidget* parent)
    : SetupPage(QStringLiteral("Speech Processor"), model, parent)
{
    buildUI();
}

void SpeechProcessorPage::buildUI()
{
    NereusSDR::Style::applyDarkPageStyle(this);

    buildActiveProfileSection();
    buildStageStatusSection();
    buildQuickNotesSection();
}

// ---------------------------------------------------------------------------
// SpeechProcessorPage::buildActiveProfileSection
//
// Single read-only label showing MicProfileManager::activeProfileName(), with
// a "Manage…" button that opens TxEqDialog (profiles are saved and deleted
// in Setup > Audio > TX Profile).  Without a
// connected radio MicProfileManager is unscoped and returns "Default" — the
// label still reads meaningfully.
// ---------------------------------------------------------------------------
void SpeechProcessorPage::buildActiveProfileSection()
{
    auto* group = addSection(QStringLiteral("Active Profile"));
    group->setObjectName(QStringLiteral("grpSpeechActiveProfile"));

    auto* row = new QHBoxLayout;
    row->setSpacing(8);

    auto* nameLabel = new QLabel(QStringLiteral("Profile:"));
    nameLabel->setStyleSheet(QStringLiteral(
        "QLabel { color: #c8d8e8; font-size: 12px; }"));
    nameLabel->setFixedWidth(150);

    m_activeProfileLabel = new QLabel(QStringLiteral("Default"));
    m_activeProfileLabel->setObjectName(QStringLiteral("lblActiveProfile"));
    m_activeProfileLabel->setProperty("nereusSetupId", "transmit.speechProcessor.activeProfile");
    m_activeProfileLabel->setStyleSheet(QStringLiteral(
        "QLabel { color: #00c8ff; font-size: 12px; font-weight: bold; }"));

    m_manageProfileBtn = new QPushButton(QStringLiteral("Manage..."));
    m_manageProfileBtn->setObjectName(QStringLiteral("btnManageProfile"));
    m_manageProfileBtn->setProperty("nereusSetupId", "transmit.speechProcessor.manage");
    m_manageProfileBtn->setAutoDefault(false);
    // R-R3-49 (group A fix wave, M8): profiles are saved and deleted in
    // Setup > Audio > TX Profile, not in the TX EQ editor.
    m_manageProfileBtn->setToolTip(QStringLiteral(
        "Open the TX equalizer. To save or delete a TX profile, use "
        "Setup > Audio > TX Profile."));
    m_manageProfileBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #1a2a3a; border: 1px solid #304050;"
        "  border-radius: 3px; color: #c8d8e8; font-size: 12px; padding: 3px 10px; }"
        "QPushButton:hover { background: #203040; }"
        "QPushButton:pressed { background: #00b4d8; color: #0f0f1a; }"));

    row->addWidget(nameLabel);
    row->addWidget(m_activeProfileLabel, 1);
    row->addWidget(m_manageProfileBtn);

    auto* groupLayout = qobject_cast<QVBoxLayout*>(group->layout());
    if (groupLayout) {
        groupLayout->addLayout(row);
    }

    // ── Initial state from MicProfileManager ────────────────────────────────
    if (model() != nullptr) {
        if (auto* mgr = model()->micProfileManager()) {
            m_activeProfileLabel->setText(mgr->activeProfileName());

            // Live-update on profile change.
            connect(mgr, &MicProfileManager::activeProfileChanged,
                    this, [this](const QString& name) {
                if (m_activeProfileLabel) {
                    m_activeProfileLabel->setText(name);
                }
            });
        }
    }

    // ── Manage… → TxEqDialog (modeless singleton) ───────────────────────────
    // Same launch pattern as TxApplet::onEqRightClick (TxApplet.cpp:920) and
    // the Tools → TX Equalizer menu hook (MainWindow.cpp:2043).
    connect(m_manageProfileBtn, &QPushButton::clicked, this, [this]() {
        if (model() == nullptr) { return; }
        TxEqDialog* dlg = TxEqDialog::instance(model(), this);
        if (dlg != nullptr) {
            dlg->show();
            dlg->raise();
            dlg->activateWindow();
        }
    });
}

// ---------------------------------------------------------------------------
// SpeechProcessorPage::addStageRow
//
// Builds one "Stage  ●  state    [button]   (future-phase tag)" row inside
// the Stage Status grid.  Returns the state QLabel so callers can wire it
// to a TransmitModel signal for live updates.
//
// linkPage:  empty → button is a visible-but-disabled placeholder
//            non-empty → button click emits openSetupRequested("DSP", linkPage)
// futurePhaseTag: empty → no suffix label appended
// ---------------------------------------------------------------------------
QLabel* SpeechProcessorPage::addStageRow(QGridLayout* grid, int row,
                                          const QString& stageName,
                                          const QString& initialState,
                                          bool initiallyOn,
                                          const QString& buttonText,
                                          const QString& buttonTooltip,
                                          const QString& linkPage,
                                          const QString& futurePhaseTag,
                                          const QString& linkCategory)
{
    auto* nameLbl = new QLabel(stageName);
    nameLbl->setStyleSheet(QStringLiteral(
        "QLabel { color: #c8d8e8; font-size: 12px; font-weight: bold; }"));
    nameLbl->setMinimumWidth(110);

    auto* dotLbl = new QLabel(initiallyOn ? QString(kFilledCircle)
                                          : QString(kHollowCircle));
    dotLbl->setObjectName(QStringLiteral("dot_") + stageName);
    dotLbl->setStyleSheet(dotStyleFor(initiallyOn));
    dotLbl->setFixedWidth(20);
    dotLbl->setAlignment(Qt::AlignCenter);

    auto* stateLbl = new QLabel(initialState);
    stateLbl->setObjectName(QStringLiteral("state_") + stageName);
    stateLbl->setStyleSheet(QStringLiteral(
        "QLabel { color: #00c8ff; font-size: 12px; }"));
    stateLbl->setMinimumWidth(90);
    // Stash the dot sibling on the state label so live-update lambdas can
    // reach it without having to re-find it from the page root.
    stateLbl->setProperty("dotSibling", QVariant::fromValue<QObject*>(dotLbl));

    auto* btn = new QPushButton(buttonText);
    btn->setObjectName(QStringLiteral("btn_") + stageName);
    btn->setAutoDefault(false);
    btn->setToolTip(buttonTooltip);
    btn->setStyleSheet(QStringLiteral(
        "QPushButton { background: #1a2a3a; border: 1px solid #304050;"
        "  border-radius: 3px; color: #c8d8e8; font-size: 11px; padding: 2px 8px; }"
        "QPushButton:hover:enabled { background: #203040; }"
        "QPushButton:pressed:enabled { background: #00b4d8; color: #0f0f1a; }"
        "QPushButton:disabled { color: #607080; border: 1px solid #203040; }"));

    if (linkPage.isEmpty()) {
        // Future-phase placeholder — visible-but-disabled.
        btn->setEnabled(false);
    } else {
        connect(btn, &QPushButton::clicked, this, [this, linkCategory, linkPage]() {
            emit openSetupRequested(linkCategory, linkPage);
        });
    }

    grid->addWidget(nameLbl, row, 0);
    grid->addWidget(dotLbl,  row, 1);
    grid->addWidget(stateLbl, row, 2);
    grid->addWidget(btn,     row, 3);

    if (!futurePhaseTag.isEmpty()) {
        auto* tagLbl = new QLabel(QStringLiteral("(") + futurePhaseTag + QStringLiteral(")"));
        tagLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: #607080; font-size: 10px; font-style: italic; }"));
        grid->addWidget(tagLbl, row, 4);
    }

    return stateLbl;
}

// ---------------------------------------------------------------------------
// SpeechProcessorPage::buildStageStatusSection
//
// Grid of TXA stage rows.  TX EQ + Leveler + Phrot + CFC + CESSB are wired
// to live model signals; ALC is hard-labelled "always-on" (no toggle in
// Thetis schema either — `txa[ch].alc` is always created with run=1 in
// `TXA.c:create_txa` [v2.10.3.13]).  AM-SQ/DEXP lands in 3M-3a-iii — that
// row remains a placeholder showing "off".
//
// 3M-3a-ii Batch 5 (Task E):
//   * Phrot label format: "ON · <freq> Hz · <stages> stages" / "OFF"
//     wired to phaseRotatorEnabledChanged + phaseRotatorFreqHzChanged +
//     phaseRotatorStagesChanged.
//   * CFC label format: "ON · 10 bands" / "OFF" wired to cfcEnabledChanged.
//   * CESSB label format: "ON" / "OFF (gated on CPDR)" — derived from
//     (cessbOn, cpdrOn) so the off-text reflects whether CPDR is the
//     blocker (per WDSP TXA.c:843-851 [v2.10.3.13]) or just a clean off.
// ---------------------------------------------------------------------------

namespace {

// Compose Phase Rotator label text — "ON · 338 Hz · 8 stages" / "OFF".
QString phRotLabelText(bool on, int freqHz, int stages)
{
    if (!on) {
        return QStringLiteral("OFF");
    }
    return QStringLiteral("ON · %1 Hz · %2 stages").arg(freqHz).arg(stages);
}

// Compose CFC label text — "ON · 10 bands" / "OFF".  10-band CFC is a
// fixed Thetis schema constant (cfcomp.c CFC_NFREQS [v2.10.3.13]).
QString cfcLabelText(bool on)
{
    return on ? QStringLiteral("ON · 10 bands") : QStringLiteral("OFF");
}

// Compose CESSB label text — "ON" / "OFF" / "OFF (gated on CPDR)".
// Per WDSP TXA.c:843-851 [v2.10.3.13], CESSB's bp2 stage only activates
// when CPDR (compressor) run-flag is set.  Surfacing the gating in the
// off-text helps users see why flipping CESSB without CPDR is a no-op.
QString cessbLabelText(bool cessbOn, bool cpdrOn)
{
    if (cessbOn) { return QStringLiteral("ON"); }
    return cpdrOn ? QStringLiteral("OFF") : QStringLiteral("OFF (gated on CPDR)");
}

}  // namespace

void SpeechProcessorPage::buildStageStatusSection()
{
    auto* group = addSection(QStringLiteral("Stage Status"));
    group->setObjectName(QStringLiteral("grpSpeechStageStatus"));

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(4);

    const bool txEqOn  = (model() != nullptr) && model()->transmitModel().txEqEnabled();
    const bool levelOn = (model() != nullptr) && model()->transmitModel().txLevelerOn();
    const bool phRotOn = (model() != nullptr) && model()->transmitModel().phaseRotatorEnabled();
    const bool cfcOn   = (model() != nullptr) && model()->transmitModel().cfcEnabled();
    const bool cessbOn = (model() != nullptr) && model()->transmitModel().cessbOn();
    const bool cpdrOn  = (model() != nullptr) && model()->transmitModel().cpdrOn();

    const int phRotFreq   = (model() != nullptr) ? model()->transmitModel().phaseRotatorFreqHz() : 338;
    const int phRotStages = (model() != nullptr) ? model()->transmitModel().phaseRotatorStages() : 8;

    int row = 0;

    // TX EQ — wired to TransmitModel::txEqEnabledChanged.
    m_txEqStatusLabel = addStageRow(grid, row++,
        QStringLiteral("TX EQ"),
        txEqOn ? QStringLiteral("enabled") : QStringLiteral("off"),
        txEqOn,
        QStringLiteral("Open TX EQ Editor..."),
        QStringLiteral("Open the TX Equalizer (10-band sliders)"),
        QString(),                                         // not a setup-page jump
        QString());

    // The TX EQ row's button doesn't cross-link to a setup page — it opens
    // the modeless TxEqDialog directly (same launch pattern as
    // TxApplet::onEqRightClick / Tools → TX Equalizer).  addStageRow()
    // initially leaves the button disabled because we passed an empty
    // linkPage; here we re-enable it and wire the dialog launch.
    if (auto* btn = group->findChild<QPushButton*>(QStringLiteral("btn_TX EQ"))) {
        m_openTxEqBtn = btn;
        m_openTxEqBtn->setEnabled(true);
        connect(m_openTxEqBtn, &QPushButton::clicked, this, [this]() {
            if (model() == nullptr) { return; }
            TxEqDialog* dlg = TxEqDialog::instance(model(), this);
            if (dlg != nullptr) {
                dlg->show();
                dlg->raise();
                dlg->activateWindow();
            }
        });
    }

    // Leveler — wired to TransmitModel::txLevelerOnChanged.  Cross-links to
    // Setup → DSP → AGC/ALC.
    m_levelerStatusLabel = addStageRow(grid, row++,
        QStringLiteral("Leveler"),
        levelOn ? QStringLiteral("enabled") : QStringLiteral("off"),
        levelOn,
        QStringLiteral("Open AGC/ALC Setup"),
        QStringLiteral("Open Setup → DSP → AGC/ALC (Leveler controls live there)"),
        QStringLiteral("AGC/ALC"),
        QString());

    // ALC — always-on; static row.  Dot is cyan (always-on callout).
    m_alcStatusLabel = addStageRow(grid, row++,
        QStringLiteral("ALC"),
        QStringLiteral("always-on"),
        true,
        QStringLiteral("Open AGC/ALC Setup"),
        QStringLiteral("Open Setup → DSP → AGC/ALC (ALC max-gain + decay live there)"),
        QStringLiteral("AGC/ALC"),
        QString());
    // Override the dot colour to the cyan callout (rather than the default
    // green-for-on) so users can tell at a glance that ALC isn't a toggle.
    if (auto* dot = group->findChild<QLabel*>(QStringLiteral("dot_ALC"))) {
        dot->setStyleSheet(QStringLiteral(
            "QLabel { color: #00b4d8; font-size: 14px; font-weight: bold; }"));
    }

    // Phase Rotator — wired live (3M-3a-ii Batch 5).  Cross-links to CFC
    // page (PhRot lives there per the IA decision).
    m_phrotStatusLabel = addStageRow(grid, row++,
        QStringLiteral("Phase Rot."),
        phRotLabelText(phRotOn, phRotFreq, phRotStages),
        phRotOn,
        QStringLiteral("Open Phase Rotator..."),
        QStringLiteral("Open Setup → DSP → CFC (Phase Rotator group is at the top)"),
        QStringLiteral("CFC"),
        QString());

    // CFC — wired live (3M-3a-ii Batch 5).
    m_cfcStatusLabel = addStageRow(grid, row++,
        QStringLiteral("CFC"),
        cfcLabelText(cfcOn),
        cfcOn,
        QStringLiteral("Open CFC..."),
        QStringLiteral("Open Setup → DSP → CFC (Continuous Frequency Compressor)"),
        QStringLiteral("CFC"),
        QString());

    // CESSB — wired live (3M-3a-ii Batch 5).
    m_cessbStatusLabel = addStageRow(grid, row++,
        QStringLiteral("CESSB"),
        cessbLabelText(cessbOn, cpdrOn),
        cessbOn,
        QStringLiteral("Open CESSB..."),
        QStringLiteral("Open Setup → DSP → CFC (CESSB group is at the bottom)"),
        QStringLiteral("CFC"),
        QString());

    // AM-SQ / DEXP: placeholder (3M-3a-iii target; cross-links to DEXP/VOX).
    // R-R3-21: the page is registered as Transmit > "DEXP/VOX"
    // (SetupDialog.cpp); asking for "VOX/DEXP" found nothing, so the click
    // did nothing.
    // R-R3-49 / R-IOS-18: it shows the downward expander's state (the TX
    // AM squelch is not built); it read "off" whatever DEXP was.
    const bool dexpOn = (model() != nullptr) && model()->transmitModel().dexpEnabled();
    m_amSqDexpStatusLabel = addStageRow(grid, row++,
        QStringLiteral("AM-SQ / DEXP"),
        dexpOn ? QStringLiteral("enabled") : QStringLiteral("off"),
        dexpOn,
        QStringLiteral("Open DEXP/VOX Setup"),
        QStringLiteral("Open Setup → Transmit → DEXP/VOX (AM-Squelch + Downward Expander)"),
        QStringLiteral("DEXP/VOX"),
        QString(),  // R-R3-17: no "(3M-3a-iii)" tag; DEXP/VOX shipped.
        QStringLiteral("Transmit"));

    auto* groupLayout = qobject_cast<QVBoxLayout*>(group->layout());
    if (groupLayout) {
        groupLayout->addLayout(grid);
    }

    // ── Live wiring: TransmitModel → status labels ──────────────────────────
    if (model() != nullptr) {
        auto& tx = model()->transmitModel();

        connect(&tx, &TransmitModel::txEqEnabledChanged,
                this, [this](bool on) {
            if (!m_txEqStatusLabel) { return; }
            m_txEqStatusLabel->setText(on ? QStringLiteral("enabled")
                                          : QStringLiteral("off"));
            // Update sibling dot (looked up via the property we stashed).
            if (auto* dot = qobject_cast<QLabel*>(
                    m_txEqStatusLabel->property("dotSibling").value<QObject*>())) {
                dot->setText(on ? QString(kFilledCircle) : QString(kHollowCircle));
                dot->setStyleSheet(dotStyleFor(on));
            }
        });

        connect(&tx, &TransmitModel::txLevelerOnChanged,
                this, [this](bool on) {
            if (!m_levelerStatusLabel) { return; }
            m_levelerStatusLabel->setText(on ? QStringLiteral("enabled")
                                              : QStringLiteral("off"));
            if (auto* dot = qobject_cast<QLabel*>(
                    m_levelerStatusLabel->property("dotSibling").value<QObject*>())) {
                dot->setText(on ? QString(kFilledCircle) : QString(kHollowCircle));
                dot->setStyleSheet(dotStyleFor(on));
            }
        });

        // ── Phase Rotator: re-render on enable / freq / stages change ───────
        auto refreshPhRot = [this]() {
            if (!m_phrotStatusLabel || model() == nullptr) { return; }
            const auto& tx = model()->transmitModel();
            const bool on = tx.phaseRotatorEnabled();
            m_phrotStatusLabel->setText(phRotLabelText(
                on, tx.phaseRotatorFreqHz(), tx.phaseRotatorStages()));
            if (auto* dot = qobject_cast<QLabel*>(
                    m_phrotStatusLabel->property("dotSibling").value<QObject*>())) {
                dot->setText(on ? QString(kFilledCircle) : QString(kHollowCircle));
                dot->setStyleSheet(dotStyleFor(on));
            }
        };
        connect(&tx, &TransmitModel::phaseRotatorEnabledChanged, this, refreshPhRot);
        connect(&tx, &TransmitModel::phaseRotatorFreqHzChanged,  this, refreshPhRot);
        connect(&tx, &TransmitModel::phaseRotatorStagesChanged,  this, refreshPhRot);

        // ── CFC: re-render on enable change ─────────────────────────────────
        connect(&tx, &TransmitModel::cfcEnabledChanged,
                this, [this](bool on) {
            if (!m_cfcStatusLabel) { return; }
            m_cfcStatusLabel->setText(cfcLabelText(on));
            if (auto* dot = qobject_cast<QLabel*>(
                    m_cfcStatusLabel->property("dotSibling").value<QObject*>())) {
                dot->setText(on ? QString(kFilledCircle) : QString(kHollowCircle));
                dot->setStyleSheet(dotStyleFor(on));
            }
        });

        // ── CESSB: re-render on cessbOn / cpdrOn change ─────────────────────
        auto refreshCessb = [this]() {
            if (!m_cessbStatusLabel || model() == nullptr) { return; }
            const auto& tx = model()->transmitModel();
            const bool on = tx.cessbOn();
            m_cessbStatusLabel->setText(cessbLabelText(on, tx.cpdrOn()));
            if (auto* dot = qobject_cast<QLabel*>(
                    m_cessbStatusLabel->property("dotSibling").value<QObject*>())) {
                dot->setText(on ? QString(kFilledCircle) : QString(kHollowCircle));
                dot->setStyleSheet(dotStyleFor(on));
            }
        };
        connect(&tx, &TransmitModel::cessbOnChanged, this, refreshCessb);
        connect(&tx, &TransmitModel::cpdrOnChanged,  this, refreshCessb);

        connect(&tx, &TransmitModel::dexpEnabledChanged,
                this, [this](bool on) {
            if (!m_amSqDexpStatusLabel) { return; }
            m_amSqDexpStatusLabel->setText(on ? QStringLiteral("enabled")
                                              : QStringLiteral("off"));
            if (auto* dot = qobject_cast<QLabel*>(
                    m_amSqDexpStatusLabel->property("dotSibling").value<QObject*>())) {
                dot->setText(on ? QString(kFilledCircle) : QString(kHollowCircle));
                dot->setStyleSheet(dotStyleFor(on));
            }
        });
    }

    // Setup description version 15: the stage rows' ids.
    const std::pair<const char*, const char*> stageIds[] = {
        {"state_TX EQ", "txEq"}, {"btn_TX EQ", "openTxEq"},
        {"state_Leveler", "leveler"}, {"btn_Leveler", "openLeveler"},
        {"btn_ALC", "openAlc"},
        {"state_Phase Rot.", "phaseRotator"}, {"btn_Phase Rot.", "openPhaseRotator"},
        {"state_CFC", "cfc"}, {"btn_CFC", "openCfc"},
        {"state_CESSB", "cessb"}, {"btn_CESSB", "openCessb"},
        {"state_AM-SQ / DEXP", "dexp"}, {"btn_AM-SQ / DEXP", "openDexp"}};
    for (const auto& [objectName, id] : stageIds) {
        if (auto* widget = group->findChild<QWidget*>(QLatin1String(objectName))) {
            widget->setProperty("nereusSetupId",
                                QStringLiteral("transmit.speechProcessor.") + QLatin1String(id));
        }
    }
}

// ---------------------------------------------------------------------------
// SpeechProcessorPage::buildQuickNotesSection
//
// Static informational block.  Documents the WDSP TXA speech-chain order
// (matches `wdsp/TXA.c:create_txa` execution order [v2.10.3.13]: eqp →
// leveler → cfcomp/cfir → compressor → phrot → amsq → alc → output) and
// reminds users where each stage is configured.
// ---------------------------------------------------------------------------
void SpeechProcessorPage::buildQuickNotesSection()
{
    auto* group = addSection(QStringLiteral("Quick Notes"));
    group->setObjectName(QStringLiteral("grpSpeechQuickNotes"));

    auto* note = new QLabel(QStringLiteral(
        "Speech chain order: EQ → Leveler → CFC → CPDR → CESSB → AM-SQ → ALC → Output\n"
        "Configure each stage on its dedicated DSP setup tab.\n"
        "TX EQ has its own modeless editor (Tools → TX Equalizer)."));
    note->setObjectName(QStringLiteral("lblQuickNotes"));
    note->setWordWrap(true);
    note->setStyleSheet(QStringLiteral(
        "QLabel { color: #8aa8c0; font-size: 11px; }"));

    auto* groupLayout = qobject_cast<QVBoxLayout*>(group->layout());
    if (groupLayout) {
        groupLayout->addWidget(note);
    }
}

// Note: Setup → Transmit → PureSignal page (PureSignalPage) retired in
// Phase 3M-4 Task 14.  No Thetis equivalent — PsForm at Tools > PureSignal
// is the entire PureSignal control surface (design §4.2).  Capability
// gating moved to Tools menu visibility, PureSignalApplet, TxApplet [PS-A],
// and PsaIndicatorWidget.

// ══════════════════════════════════════════════════════════════════════════════
// DexpVoxPage  (Phase 3M-3a-iii Task 14)
// ══════════════════════════════════════════════════════════════════════════════
//
// Mirrors Thetis tpDSPVOXDE 1:1 (setup.designer.cs:44763-45260 [v2.10.3.13]).
// Three QGroupBox containers laid out left-to-right inside a QHBoxLayout:
//   1. grpDEXPVOX           ("VOX / DEXP")               — line 44843
//   2. grpDEXPLookAhead     ("Audio LookAhead")          — line 44763
//   3. grpScf               ("Side-Channel Trigger Filter") — line 45165
//
// 14 controls total: 9 in the DEXP/VOX group, 2 in Audio LookAhead, 3 in SCF.
// Object names + label captions copied verbatim from the Thetis Designer file
// so that future cross-tooling (or PhoneCwApplet right-click target traversal)
// can rely on stable identifiers.
//
// Bidirectional binding to TransmitModel uses the established CfcSetupPage
// pattern: spinbox/checkbox -> tx.setX(); tx.xChanged -> QSignalBlocker-guarded
// widget setter.  No feedback loops.
//
// Special property mappings (some are 3M-1b VOX properties shared with DEXP
// per the Thetis surface design — udDEXPThreshold and udDEXPHold have no
// dedicated DEXP-only TM properties; they re-use the VOX values, matching
// audio.cs:1015-1110 [v2.10.3.13] where vox_threshold + vox_hang_time drive
// both VOX gating and DEXP detection):
//   chkVOXEnable          <-> voxEnabled
//   chkDEXPEnable         <-> dexpEnabled
//   udDEXPThreshold       <-> voxThresholdDb              (shared)
//   udDEXPHysteresisRatio <-> dexpHysteresisRatioDb
//   udDEXPExpansionRatio  <-> dexpExpansionRatioDb
//   udDEXPAttack          <-> dexpAttackTimeMs
//   udDEXPHold            <-> voxHangTimeMs               (shared)
//   udDEXPRelease         <-> dexpReleaseTimeMs
//   udDEXPDetTau          <-> dexpDetectorTauMs
//   chkDEXPLookAheadEnable<-> dexpLookAheadEnabled
//   udDEXPLookAhead       <-> dexpLookAheadMs
//   chkSCFEnable          <-> dexpSideChannelFilterEnabled
//   udSCFLowCut           <-> dexpLowCutHz
//   udSCFHighCut          <-> dexpHighCutHz

namespace {

// Helper: build a labelled row "[label]    [control]" inside a QGridLayout.
// Mirrors the Thetis label-on-left / spinbox-on-right designer layout that
// every grp* container uses on tpDSPVOXDE.
void addLabelledRow(QGridLayout* grid, int row, const QString& labelText, QWidget* control)
{
    auto* lbl = new QLabel(labelText);
    grid->addWidget(lbl,     row, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(control, row, 1, Qt::AlignLeft | Qt::AlignVCenter);
}

} // namespace

DexpVoxPage::DexpVoxPage(RadioModel* model, QWidget* parent)
    : SetupPage(QStringLiteral("DEXP/VOX"), model, parent)
{
    // 2026-05-04 bench polish: align with the Setup-page family by
    // applying the canonical dark page stylesheet.  Without this the
    // QSpinBox / QDoubleSpinBox / QGroupBox widgets ship with Qt-default
    // borders that look mismatched against CfcSetupPage / AgcAlcSetupPage
    // and the rest of the Setup pages.  Same one-line call PowerPage,
    // TxProfilesPage, SpeechProcessorPage, and other Transmit Setup pages
    // all use.
    NereusSDR::Style::applyDarkPageStyle(this);

    if (!model) {
        // No model — show empty placeholder (matches CfcSetupPage no-model path).
        return;
    }

    TransmitModel& tx = model->transmitModel();

    // ── 2x2 grid: VOX/DEXP big box spans col-0 rows; small boxes stacked col-1 ─
    //
    // 2026-05-03 bench polish: switched from a single horizontal QHBoxLayout
    // (three boxes side-by-side) to a 2x2 QGridLayout because the original
    // arrangement exceeded the standard Setup-dialog width and forced
    // horizontal scroll.  New shape:
    //   col 0 (rows 0+1, spanned)  : VOX / DEXP big box
    //   col 1 row 0                : Audio LookAhead small box
    //   col 1 row 1                : Side-Channel Trigger Filter small box
    // Top-justified by inserting the QGridLayout BEFORE the auto-trailing
    // stretch added in SetupPage::init() (SetupPage.cpp:90).  See the
    // insertLayout block at the bottom of the buildUI for the mechanism.
    //
    // D25: and stacked, big box first, when the window is too narrow for the
    // two columns (SetupFit::FitGrid).
    auto* row = new SetupFit::FitGrid;
    row->setObjectName(QStringLiteral("dexpVoxGrid"));
    row->setSpacing(12);

    // ══════════════════════════════════════════════════════════════════════════
    // ── Group 1: VOX / DEXP ──────────────────────────────────────────────────
    // ══════════════════════════════════════════════════════════════════════════
    //
    // From Thetis setup.designer.cs:44820-45151 [v2.10.3.13] — grpDEXPVOX.
    // Title "VOX / DEXP" verbatim from line 44843.

    auto* dexpVoxGrp = new QGroupBox(QStringLiteral("VOX / DEXP"));
    dexpVoxGrp->setObjectName(QStringLiteral("grpDEXPVOX"));
    auto* dexpVoxLay = new QVBoxLayout(dexpVoxGrp);

    // chkVOXEnable — "Enable VOX" — line 45065
    m_chkVOXEnable = new QCheckBox(QStringLiteral("Enable VOX"));
    m_chkVOXEnable->setObjectName(QStringLiteral("chkVOXEnable"));
    m_chkVOXEnable->setProperty("nereusSetupId", "transmit.dexpVox.voxEnabled");
    m_chkVOXEnable->setChecked(tx.voxEnabled());
    // From Thetis setup.designer.cs:45066 [v2.10.3.13] — chkVOXEnable tooltip.
    m_chkVOXEnable->setToolTip(QStringLiteral("Enable voice activated transmit"));
    dexpVoxLay->addWidget(m_chkVOXEnable);

    // chkDEXPEnable — "Enable DEXP" — line 45148
    m_chkDEXPEnable = new QCheckBox(QStringLiteral("Enable DEXP"));
    m_chkDEXPEnable->setObjectName(QStringLiteral("chkDEXPEnable"));
    m_chkDEXPEnable->setProperty("nereusSetupId", "transmit.dexpVox.dexpEnabled");
    m_chkDEXPEnable->setChecked(tx.dexpEnabled());
    // From Thetis setup.designer.cs:45149 [v2.10.3.13] — chkDEXPEnable tooltip.
    m_chkDEXPEnable->setToolTip(QStringLiteral("Enable Downward Expander"));
    dexpVoxLay->addWidget(m_chkDEXPEnable);

    // 7 numeric spinboxes laid out in a 4-row × 4-col grid (label / control /
    // label / control), matching the Thetis Designer two-column spinbox grid.
    auto* dexpVoxGrid = new QGridLayout;
    dexpVoxGrid->setHorizontalSpacing(10);
    dexpVoxGrid->setVerticalSpacing(6);

    // Left column: Attack, Hold, Release  (lines 45120-45128 / 45110-45118 / 45100-45108)
    // Right column: Threshold, ExpRatio, HystRatio, DetTau (lines 44937-44945 / 44957-44965 /
    //               44947-44955 / 45130-45138)

    // udDEXPAttack — range 2..100 default 2 — line 45027-45055
    m_udDEXPAttack = new QSpinBox;
    m_udDEXPAttack->setObjectName(QStringLiteral("udDEXPAttack"));
    m_udDEXPAttack->setProperty("nereusSetupId", "transmit.dexpVox.dexpAttackTimeMs");
    m_udDEXPAttack->setRange(2, 100);
    m_udDEXPAttack->setSingleStep(1);
    m_udDEXPAttack->setValue(static_cast<int>(tx.dexpAttackTimeMs()));
    // From Thetis setup.designer.cs:45049 [v2.10.3.13] — udDEXPAttack tooltip.
    m_udDEXPAttack->setToolTip(QStringLiteral(
        "Time from low to high gain of downward expander"));

    // udDEXPHold — range 1..2000 default 500 step 10 — line 44997-45025
    m_udDEXPHold = new QSpinBox;
    m_udDEXPHold->setObjectName(QStringLiteral("udDEXPHold"));
    m_udDEXPHold->setProperty("nereusSetupId", "transmit.dexpVox.voxHangTimeMs");
    m_udDEXPHold->setRange(1, 2000);
    m_udDEXPHold->setSingleStep(10);
    m_udDEXPHold->setValue(tx.voxHangTimeMs());
    // From Thetis setup.designer.cs:45019 [v2.10.3.13] — udDEXPHold tooltip.
    m_udDEXPHold->setToolTip(QStringLiteral(
        "Time from signal drop to initiation of gain increase"));

    // udDEXPRelease — range 2..1000 default 100 — line 44967-44995
    m_udDEXPRelease = new QSpinBox;
    m_udDEXPRelease->setObjectName(QStringLiteral("udDEXPRelease"));
    m_udDEXPRelease->setProperty("nereusSetupId", "transmit.dexpVox.dexpReleaseTimeMs");
    m_udDEXPRelease->setRange(2, 1000);
    m_udDEXPRelease->setSingleStep(1);
    m_udDEXPRelease->setValue(static_cast<int>(tx.dexpReleaseTimeMs()));
    // From Thetis setup.designer.cs:44989 [v2.10.3.13] — udDEXPRelease tooltip.
    m_udDEXPRelease->setToolTip(QStringLiteral(
        "Time from high to low gain of downward expander"));

    // udDEXPThreshold — range -80..0 default -20 — line 44907-44935
    // (NereusSDR ships voxThresholdDb default -40 per TM.h:1576; the runtime
    // value is what reaches the spinbox, range matches Thetis verbatim.)
    m_udDEXPThreshold = new QSpinBox;
    m_udDEXPThreshold->setObjectName(QStringLiteral("udDEXPThreshold"));
    m_udDEXPThreshold->setProperty("nereusSetupId", "transmit.dexpVox.voxThresholdDb");
    m_udDEXPThreshold->setRange(-80, 0);
    m_udDEXPThreshold->setSingleStep(1);
    m_udDEXPThreshold->setValue(tx.voxThresholdDb());
    // From Thetis setup.designer.cs:44929 [v2.10.3.13] — udDEXPThreshold tooltip.
    m_udDEXPThreshold->setToolTip(QStringLiteral("Activation threshold"));

    // udDEXPExpansionRatio — range 0..30 default 10.0 step 0.1 dp 1 — line 44876-44905
    m_udDEXPExpansionRatio = new QDoubleSpinBox;
    m_udDEXPExpansionRatio->setObjectName(QStringLiteral("udDEXPExpansionRatio"));
    m_udDEXPExpansionRatio->setProperty("nereusSetupId", "transmit.dexpVox.dexpExpansionRatioDb");
    m_udDEXPExpansionRatio->setDecimals(1);
    m_udDEXPExpansionRatio->setRange(0.0, 30.0);
    m_udDEXPExpansionRatio->setSingleStep(0.1);
    m_udDEXPExpansionRatio->setValue(tx.dexpExpansionRatioDb());
    // From Thetis setup.designer.cs:44899 [v2.10.3.13] — udDEXPExpansionRatio tooltip.
    m_udDEXPExpansionRatio->setToolTip(QStringLiteral(
        "Ratio between full gain and reduced gain of expander"));

    // udDEXPHysteresisRatio — range 0..10 default 2.0 step 0.1 dp 1 — line 44845-44874
    m_udDEXPHysteresisRatio = new QDoubleSpinBox;
    m_udDEXPHysteresisRatio->setObjectName(QStringLiteral("udDEXPHysteresisRatio"));
    m_udDEXPHysteresisRatio->setProperty("nereusSetupId", "transmit.dexpVox.dexpHysteresisRatioDb");
    m_udDEXPHysteresisRatio->setDecimals(1);
    m_udDEXPHysteresisRatio->setRange(0.0, 10.0);
    m_udDEXPHysteresisRatio->setSingleStep(0.1);
    m_udDEXPHysteresisRatio->setValue(tx.dexpHysteresisRatioDb());
    // From Thetis setup.designer.cs:44868 [v2.10.3.13] — udDEXPHysteresisRatio tooltip.
    m_udDEXPHysteresisRatio->setToolTip(QStringLiteral(
        "Ratio of activation level and hold level"));

    // udDEXPDetTau — range 1..100 default 20 — line 45070-45098
    m_udDEXPDetTau = new QSpinBox;
    m_udDEXPDetTau->setObjectName(QStringLiteral("udDEXPDetTau"));
    m_udDEXPDetTau->setProperty("nereusSetupId", "transmit.dexpVox.dexpDetectorTauMs");
    m_udDEXPDetTau->setRange(1, 100);
    m_udDEXPDetTau->setSingleStep(1);
    m_udDEXPDetTau->setValue(static_cast<int>(tx.dexpDetectorTauMs()));
    // From Thetis setup.designer.cs:45092 [v2.10.3.13] — udDEXPDetTau tooltip.
    m_udDEXPDetTau->setToolTip(QStringLiteral(
        "Time-constant for low-pass filtering of input"));

    // Layout: left column = time controls, right column = level/ratio controls.
    // Row labels copied verbatim from the Thetis Designer (see comments).
    int r = 0;
    // Row 0:  "Attack (ms)"      / "Threshold (dBV)"
    //         (lblDEXPAttack:45128 / lblDEXPThreshold:44945)
    addLabelledRow(dexpVoxGrid, r, QStringLiteral("Attack (ms)"),     m_udDEXPAttack);
    {
        auto* lbl = new QLabel(QStringLiteral("Threshold (dBV)"));
        dexpVoxGrid->addWidget(lbl,                r, 2, Qt::AlignLeft | Qt::AlignVCenter);
        dexpVoxGrid->addWidget(m_udDEXPThreshold,  r, 3, Qt::AlignLeft | Qt::AlignVCenter);
    }
    ++r;

    // Row 1:  "Hold (ms)"        / "Exp. Ratio (dB)"
    //         (lblDEXPHold:45118  / lblDEXPExpRatio:44965)
    addLabelledRow(dexpVoxGrid, r, QStringLiteral("Hold (ms)"),       m_udDEXPHold);
    {
        auto* lbl = new QLabel(QStringLiteral("Exp. Ratio (dB)"));
        dexpVoxGrid->addWidget(lbl,                       r, 2, Qt::AlignLeft | Qt::AlignVCenter);
        dexpVoxGrid->addWidget(m_udDEXPExpansionRatio,    r, 3, Qt::AlignLeft | Qt::AlignVCenter);
    }
    ++r;

    // Row 2:  "Release (ms)"     / "Hyst.Ratio (dB)"
    //         (lblDEXPRelease:45108 / lblDEXPHystRatio:44955)
    addLabelledRow(dexpVoxGrid, r, QStringLiteral("Release (ms)"),    m_udDEXPRelease);
    {
        auto* lbl = new QLabel(QStringLiteral("Hyst.Ratio (dB)"));
        dexpVoxGrid->addWidget(lbl,                       r, 2, Qt::AlignLeft | Qt::AlignVCenter);
        dexpVoxGrid->addWidget(m_udDEXPHysteresisRatio,   r, 3, Qt::AlignLeft | Qt::AlignVCenter);
    }
    ++r;

    // Row 3:  (spacer)           / "Det.Tau (ms)"
    //                              (lblDetTau:45138 — verbatim "Det.Tau (ms)" with the dot)
    {
        auto* lbl = new QLabel(QStringLiteral("Det.Tau (ms)"));
        dexpVoxGrid->addWidget(lbl,             r, 2, Qt::AlignLeft | Qt::AlignVCenter);
        dexpVoxGrid->addWidget(m_udDEXPDetTau,  r, 3, Qt::AlignLeft | Qt::AlignVCenter);
    }
    ++r;

    dexpVoxLay->addLayout(dexpVoxGrid);
    dexpVoxLay->addStretch();

    // VOX/DEXP big box — column 0, spans both rows (row=0, col=0, rowSpan=2, colSpan=1).
    row->addFitWidget(dexpVoxGrp, 0, 0, 2, 1, 0);

    // ══════════════════════════════════════════════════════════════════════════
    // ── Group 2: Audio LookAhead ─────────────────────────────────────────────
    // ══════════════════════════════════════════════════════════════════════════
    //
    // From Thetis setup.designer.cs:44758-44818 [v2.10.3.13] — grpDEXPLookAhead.
    // Title "Audio LookAhead" verbatim from line 44763.

    auto* lookAheadGrp = new QGroupBox(QStringLiteral("Audio LookAhead"));
    lookAheadGrp->setObjectName(QStringLiteral("grpDEXPLookAhead"));
    auto* lookAheadLay = new QVBoxLayout(lookAheadGrp);

    // chkDEXPLookAheadEnable — "Enable" — line 44815, default checked
    m_chkDEXPLookAheadEnable = new QCheckBox(QStringLiteral("Enable"));
    m_chkDEXPLookAheadEnable->setObjectName(QStringLiteral("chkDEXPLookAheadEnable"));
    m_chkDEXPLookAheadEnable->setProperty("nereusSetupId", "transmit.dexpVox.dexpLookAheadEnabled");
    m_chkDEXPLookAheadEnable->setChecked(tx.dexpLookAheadEnabled());
    // From Thetis setup.designer.cs:44816 [v2.10.3.13] — chkDEXPLookAheadEnable tooltip.
    m_chkDEXPLookAheadEnable->setToolTip(QStringLiteral(
        "Trigger VOX ahead of transmit audio"));
    lookAheadLay->addWidget(m_chkDEXPLookAheadEnable);

    // udDEXPLookAhead — range 10..999 default 60 — line 44765-44793
    m_udDEXPLookAhead = new QSpinBox;
    m_udDEXPLookAhead->setObjectName(QStringLiteral("udDEXPLookAhead"));
    m_udDEXPLookAhead->setProperty("nereusSetupId", "transmit.dexpVox.dexpLookAheadMs");
    m_udDEXPLookAhead->setRange(10, 999);
    m_udDEXPLookAhead->setSingleStep(1);
    m_udDEXPLookAhead->setValue(static_cast<int>(tx.dexpLookAheadMs()));
    // From Thetis setup.designer.cs:44787 [v2.10.3.13] — udDEXPLookAhead tooltip.
    m_udDEXPLookAhead->setToolTip(QStringLiteral("Time for VOX audio lookahead"));

    auto* lookAheadGrid = new QGridLayout;
    lookAheadGrid->setHorizontalSpacing(10);
    lookAheadGrid->setVerticalSpacing(6);
    // "Look Ahead (ms)" — verbatim from lblDEXPAudioLookAhead.Text:44803
    addLabelledRow(lookAheadGrid, 0,
                   QStringLiteral("Look Ahead (ms)"), m_udDEXPLookAhead);
    lookAheadLay->addLayout(lookAheadGrid);
    lookAheadLay->addStretch();

    // Audio LookAhead small box — column 1, row 0 (top-right cell).
    // AlignTop keeps the box from stretching vertically inside its grid cell.
    row->addFitWidget(lookAheadGrp, 0, 1, 1, 1, 1, Qt::AlignTop);

    // ══════════════════════════════════════════════════════════════════════════
    // ── Group 3: Side-Channel Trigger Filter ─────────────────────────────────
    // ══════════════════════════════════════════════════════════════════════════
    //
    // From Thetis setup.designer.cs:45153-45260 [v2.10.3.13] — grpSCF.
    // Title "Side-Channel Trigger Filter" verbatim from line 45165.

    auto* scfGrp = new QGroupBox(QStringLiteral("Side-Channel Trigger Filter"));
    scfGrp->setObjectName(QStringLiteral("grpSCF"));
    auto* scfLay = new QVBoxLayout(scfGrp);

    // chkSCFEnable — "Enable" — line 45257, default checked
    m_chkSCFEnable = new QCheckBox(QStringLiteral("Enable"));
    m_chkSCFEnable->setObjectName(QStringLiteral("chkSCFEnable"));
    m_chkSCFEnable->setProperty("nereusSetupId", "transmit.dexpVox.dexpSideChannelFilterEnabled");
    m_chkSCFEnable->setChecked(tx.dexpSideChannelFilterEnabled());
    // From Thetis setup.designer.cs:45258 [v2.10.3.13] — chkSCFEnable tooltip.
    m_chkSCFEnable->setToolTip(QStringLiteral("Filter audio that triggers VOX"));
    scfLay->addWidget(m_chkSCFEnable);

    // udSCFLowCut — range 100..10000 default 500 step 10 — line 45217-45245
    m_udSCFLowCut = new QSpinBox;
    m_udSCFLowCut->setObjectName(QStringLiteral("udSCFLowCut"));
    m_udSCFLowCut->setProperty("nereusSetupId", "transmit.dexpVox.dexpLowCutHz");
    m_udSCFLowCut->setRange(100, 10000);
    m_udSCFLowCut->setSingleStep(10);
    m_udSCFLowCut->setValue(static_cast<int>(tx.dexpLowCutHz()));
    // From Thetis setup.designer.cs:45239 [v2.10.3.13] — udSCFLowCut tooltip.
    m_udSCFLowCut->setToolTip(QStringLiteral(
        "Low frequency cut-off for VOX trigger filter"));

    // udSCFHighCut — range 100..10000 default 1500 step 10 — line 45187-45215
    m_udSCFHighCut = new QSpinBox;
    m_udSCFHighCut->setObjectName(QStringLiteral("udSCFHighCut"));
    m_udSCFHighCut->setProperty("nereusSetupId", "transmit.dexpVox.dexpHighCutHz");
    m_udSCFHighCut->setRange(100, 10000);
    m_udSCFHighCut->setSingleStep(10);
    m_udSCFHighCut->setValue(static_cast<int>(tx.dexpHighCutHz()));
    // From Thetis setup.designer.cs:45209 [v2.10.3.13] — udSCFHighCut tooltip.
    m_udSCFHighCut->setToolTip(QStringLiteral(
        "High frequency cut-off for VOX trigger filter"));

    auto* scfGrid = new QGridLayout;
    scfGrid->setHorizontalSpacing(10);
    scfGrid->setVerticalSpacing(6);
    // "Low  Cut (Hz)"  — verbatim from lblSCFLowCut.Text:45185 (note: the
    //                    Thetis Designer ships TWO spaces between "Low" and
    //                    "Cut"; we preserve that spacing rather than collapse).
    // "High Cut (Hz)"  — verbatim from lblSCFHighCut.Text:45175
    addLabelledRow(scfGrid, 0, QStringLiteral("Low  Cut (Hz)"),  m_udSCFLowCut);
    addLabelledRow(scfGrid, 1, QStringLiteral("High Cut (Hz)"),  m_udSCFHighCut);
    scfLay->addLayout(scfGrid);
    scfLay->addStretch();

    // Side-Channel Trigger Filter small box — column 1, row 1 (bottom-right cell).
    // AlignTop keeps the box from stretching vertically inside its grid cell.
    row->addFitWidget(scfGrp, 1, 1, 1, 1, 2, Qt::AlignTop);

    // Top-justify the grid: insert the QGridLayout BEFORE the auto-trailing
    // stretch added by SetupPage::init() (SetupPage.cpp:90 [m_contentLayout
    // ->addStretch(1)]).  The previous code called contentLayout()->addLayout
    // followed by addStretch(), which left the grid sandwiched between the
    // auto-stretch (above) and the new explicit stretch (below) — vertically
    // centring the boxes when the dialog page area was taller than the grid.
    // Mirrors the pattern in SetupPage::addSection (SetupPage.cpp:126-127)
    // which uses insertWidget(stretchIndex, group) for the same reason.
    // Bench feedback 2026-05-04.
    {
        const int stretchIndex = contentLayout()->count() - 1;
        contentLayout()->insertLayout(stretchIndex, row);
    }

    // ══════════════════════════════════════════════════════════════════════════
    // ── Group 4: Anti-VOX (Phase 3M-3a-iv Task 10 + scope-expansion) ─────────
    // ══════════════════════════════════════════════════════════════════════════
    //
    // From Thetis setup.designer.cs:44631-44760 [v2.10.3.13] — grpAntiVOX.
    // Title "Anti-VOX" verbatim from line 44644.
    //
    // Layout order matches Thetis Y-coordinates:
    //   Y=19  chkAntiVoxEnable  ("Anti-VOX Enable")    line 44740-44751
    //   Y=41  chkAntiVoxSource  ("Use VAC Audio")      line 44646-44657
    //   Y=71  udAntiVoxGain     ("Gain (dB)")          line 44699-44728
    //   Y=96  udAntiVoxTau      ("Tau (ms)")           line 44660-44688
    //
    // Phase 3M-3a-iv Task 10 landed Tau (ms) only; the scope-expansion adds
    // Enable / Source / Gain so the bench-verification matrix is runnable
    // from a fresh install (closes M2 finding from end-of-epic review).

    auto* antiVoxGrp = new QGroupBox(QStringLiteral("Anti-VOX"));
    antiVoxGrp->setObjectName(QStringLiteral("grpAntiVOX"));
    auto* antiVoxLay = new QVBoxLayout(antiVoxGrp);

    // chkAntiVoxEnable — Y=19 in Thetis Designer.  Default unchecked
    // (no .Checked= setter at setup.designer.cs:44740-44751 [v2.10.3.13]).
    m_chkAntiVoxEnable = new QCheckBox(QStringLiteral("Anti-VOX Enable"));
    m_chkAntiVoxEnable->setObjectName(QStringLiteral("chkAntiVoxEnable"));
    m_chkAntiVoxEnable->setProperty("nereusSetupId", "transmit.dexpVox.antiVoxRun");
    // Tooltip from Thetis setup.designer.cs:44749 [v2.10.3.13].
    m_chkAntiVoxEnable->setToolTip(QStringLiteral(
        "Enable prevention measures for RX audio tripping VOX"));
    m_chkAntiVoxEnable->setChecked(tx.antiVoxRun());

    // NereusSDR-original info row replacing Thetis chkAntiVoxSource
    // (setup.designer.cs:44646-44657 [v2.10.3.13]).  See commit message for
    // architectural rationale: Thetis chkAntiVoxSource selects between RX
    // and VAC as the anti-VOX cancellation reference; that choice does not
    // map to NereusSDR's architecture, where VAX is a digital-mode app bus
    // with no mic-feedback path and the audio output device is the only
    // valid source.
    auto* antiVoxSourceInfo = new QLabel(
        QStringLiteral("Source: Audio Output Device(s)"));
    antiVoxSourceInfo->setObjectName(QStringLiteral("lblAntiVoxSourceInfo"));
    antiVoxSourceInfo->setToolTip(QStringLiteral(
        "Anti-VOX always references audio about to play through the configured\n"
        "audio output device(s).  This prevents speaker bleed from triggering\n"
        "VOX through the local mic.  VAX is intentionally not subject to anti-VOX\n"
        "treatment because VAX feeds digital-mode apps (no mic-feedback path).\n"
        "\n"
        "The audio output device is the only valid cancellation reference."));

    // udAntiVoxGain — Y=71 in Thetis Designer.  Range -60..60 from
    // setup.designer.cs:44708-44717 [v2.10.3.13].
    //
    // NereusSDR-original divergence (already shipped in 3M-1b H.3): TM uses
    // int dB rather than Thetis decimal-with-0.1-step (Increment={1,0,0,65536}
    // = 0.1, DecimalPlaces=1).  Default 0 dB rather than Thetis Value=10
    // (setup.designer.cs:44723-44727 [v2.10.3.13]: Value={10,0,0,0}).  Both
    // kept for consistency with shipped behavior; full Thetis parity
    // (decimal + default 10) is a follow-up.
    m_udAntiVoxGain = new QSpinBox;
    m_udAntiVoxGain->setObjectName(QStringLiteral("udAntiVoxGain"));
    m_udAntiVoxGain->setProperty("nereusSetupId", "transmit.dexpVox.antiVoxGainDb");
    m_udAntiVoxGain->setRange(TransmitModel::kAntiVoxGainDbMin,
                              TransmitModel::kAntiVoxGainDbMax);
    m_udAntiVoxGain->setSingleStep(1);
    m_udAntiVoxGain->setValue(tx.antiVoxGainDb());
    // Tooltip from Thetis setup.designer.cs:44722 [v2.10.3.13].
    m_udAntiVoxGain->setToolTip(QStringLiteral(
        "Gain applied to Anti-VOX audio (Anti-VOX sensitivity)"));

    // udAntiVoxTau — Y=96 in Thetis Designer.  Range 1..500 default 20
    // from setup.designer.cs:44660-44688 [v2.10.3.13].
    m_udAntiVoxTau = new QSpinBox;
    m_udAntiVoxTau->setObjectName(QStringLiteral("udAntiVoxTau"));
    m_udAntiVoxTau->setProperty("nereusSetupId", "transmit.dexpVox.antiVoxTauMs");
    m_udAntiVoxTau->setRange(TransmitModel::kAntiVoxTauMsMin,
                             TransmitModel::kAntiVoxTauMsMax);
    m_udAntiVoxTau->setSingleStep(1);
    m_udAntiVoxTau->setValue(tx.antiVoxTauMs());
    // Tooltip from Thetis setup.designer.cs:44681 [v2.10.3.13].
    m_udAntiVoxTau->setToolTip(QStringLiteral(
        "Time-constant used in smoothing Anti-VOX data"));

    // Stack: Enable checkbox, info row (NereusSDR-spin replacing
    // Thetis chkAntiVoxSource — see info row block above), then 2 labelled
    // spinbox rows.
    antiVoxLay->addWidget(m_chkAntiVoxEnable);
    antiVoxLay->addWidget(antiVoxSourceInfo);

    auto* antiVoxGrid = new QGridLayout;
    antiVoxGrid->setHorizontalSpacing(10);
    antiVoxGrid->setVerticalSpacing(6);
    // "Gain (dB)" — verbatim from lblAntiVoxGain.Text:44760
    addLabelledRow(antiVoxGrid, 0, QStringLiteral("Gain (dB)"), m_udAntiVoxGain);
    // "Tau (ms)" — verbatim from lblAntiVoxTau.Text:44697
    addLabelledRow(antiVoxGrid, 1, QStringLiteral("Tau (ms)"), m_udAntiVoxTau);
    antiVoxLay->addLayout(antiVoxGrid);
    antiVoxLay->addStretch();

    // Insert grpAntiVOX BEFORE the trailing stretch (same pattern as the 2x2
    // grid above).
    {
        const int stretchIndex = contentLayout()->count() - 1;
        contentLayout()->insertWidget(stretchIndex, antiVoxGrp);
    }

    // ══════════════════════════════════════════════════════════════════════════
    // ── Bidirectional bindings ───────────────────────────────────────────────
    // ══════════════════════════════════════════════════════════════════════════

    // chkVOXEnable <-> voxEnabled
    connect(m_chkVOXEnable, &QCheckBox::toggled,
            &tx, &TransmitModel::setVoxEnabled);
    connect(&tx, &TransmitModel::voxEnabledChanged,
            m_chkVOXEnable, [this](bool on) {
        QSignalBlocker b(m_chkVOXEnable);
        m_chkVOXEnable->setChecked(on);
    });

    // chkDEXPEnable <-> dexpEnabled
    connect(m_chkDEXPEnable, &QCheckBox::toggled,
            &tx, &TransmitModel::setDexpEnabled);
    connect(&tx, &TransmitModel::dexpEnabledChanged,
            m_chkDEXPEnable, [this](bool on) {
        QSignalBlocker b(m_chkDEXPEnable);
        m_chkDEXPEnable->setChecked(on);
    });

    // udDEXPThreshold <-> voxThresholdDb (shared param)
    connect(m_udDEXPThreshold, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, &TransmitModel::setVoxThresholdDb);
    connect(&tx, &TransmitModel::voxThresholdDbChanged,
            m_udDEXPThreshold, [this](int dB) {
        QSignalBlocker b(m_udDEXPThreshold);
        m_udDEXPThreshold->setValue(dB);
    });

    // udDEXPHysteresisRatio <-> dexpHysteresisRatioDb
    connect(m_udDEXPHysteresisRatio, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            &tx, &TransmitModel::setDexpHysteresisRatioDb);
    connect(&tx, &TransmitModel::dexpHysteresisRatioDbChanged,
            m_udDEXPHysteresisRatio, [this](double dB) {
        QSignalBlocker b(m_udDEXPHysteresisRatio);
        m_udDEXPHysteresisRatio->setValue(dB);
    });

    // udDEXPExpansionRatio <-> dexpExpansionRatioDb
    connect(m_udDEXPExpansionRatio, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            &tx, &TransmitModel::setDexpExpansionRatioDb);
    connect(&tx, &TransmitModel::dexpExpansionRatioDbChanged,
            m_udDEXPExpansionRatio, [this](double dB) {
        QSignalBlocker b(m_udDEXPExpansionRatio);
        m_udDEXPExpansionRatio->setValue(dB);
    });

    // udDEXPAttack <-> dexpAttackTimeMs (TM stores double; spinbox int — exact
    // round-trip up to integer ms, which is what the Thetis Designer ships)
    connect(m_udDEXPAttack, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, [&tx](int ms) { tx.setDexpAttackTimeMs(static_cast<double>(ms)); });
    connect(&tx, &TransmitModel::dexpAttackTimeMsChanged,
            m_udDEXPAttack, [this](double ms) {
        QSignalBlocker b(m_udDEXPAttack);
        m_udDEXPAttack->setValue(static_cast<int>(ms));
    });

    // udDEXPHold <-> voxHangTimeMs (shared param, both int ms)
    connect(m_udDEXPHold, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, &TransmitModel::setVoxHangTimeMs);
    connect(&tx, &TransmitModel::voxHangTimeMsChanged,
            m_udDEXPHold, [this](int ms) {
        QSignalBlocker b(m_udDEXPHold);
        m_udDEXPHold->setValue(ms);
    });

    // udDEXPRelease <-> dexpReleaseTimeMs
    connect(m_udDEXPRelease, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, [&tx](int ms) { tx.setDexpReleaseTimeMs(static_cast<double>(ms)); });
    connect(&tx, &TransmitModel::dexpReleaseTimeMsChanged,
            m_udDEXPRelease, [this](double ms) {
        QSignalBlocker b(m_udDEXPRelease);
        m_udDEXPRelease->setValue(static_cast<int>(ms));
    });

    // udDEXPDetTau <-> dexpDetectorTauMs
    connect(m_udDEXPDetTau, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, [&tx](int ms) { tx.setDexpDetectorTauMs(static_cast<double>(ms)); });
    connect(&tx, &TransmitModel::dexpDetectorTauMsChanged,
            m_udDEXPDetTau, [this](double ms) {
        QSignalBlocker b(m_udDEXPDetTau);
        m_udDEXPDetTau->setValue(static_cast<int>(ms));
    });

    // chkDEXPLookAheadEnable <-> dexpLookAheadEnabled
    connect(m_chkDEXPLookAheadEnable, &QCheckBox::toggled,
            &tx, &TransmitModel::setDexpLookAheadEnabled);
    connect(&tx, &TransmitModel::dexpLookAheadEnabledChanged,
            m_chkDEXPLookAheadEnable, [this](bool on) {
        QSignalBlocker b(m_chkDEXPLookAheadEnable);
        m_chkDEXPLookAheadEnable->setChecked(on);
    });

    // udDEXPLookAhead <-> dexpLookAheadMs
    connect(m_udDEXPLookAhead, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, [&tx](int ms) { tx.setDexpLookAheadMs(static_cast<double>(ms)); });
    connect(&tx, &TransmitModel::dexpLookAheadMsChanged,
            m_udDEXPLookAhead, [this](double ms) {
        QSignalBlocker b(m_udDEXPLookAhead);
        m_udDEXPLookAhead->setValue(static_cast<int>(ms));
    });

    // chkSCFEnable <-> dexpSideChannelFilterEnabled
    connect(m_chkSCFEnable, &QCheckBox::toggled,
            &tx, &TransmitModel::setDexpSideChannelFilterEnabled);
    connect(&tx, &TransmitModel::dexpSideChannelFilterEnabledChanged,
            m_chkSCFEnable, [this](bool on) {
        QSignalBlocker b(m_chkSCFEnable);
        m_chkSCFEnable->setChecked(on);
    });

    // udSCFLowCut <-> dexpLowCutHz
    connect(m_udSCFLowCut, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, [&tx](int hz) { tx.setDexpLowCutHz(static_cast<double>(hz)); });
    connect(&tx, &TransmitModel::dexpLowCutHzChanged,
            m_udSCFLowCut, [this](double hz) {
        QSignalBlocker b(m_udSCFLowCut);
        m_udSCFLowCut->setValue(static_cast<int>(hz));
    });

    // udSCFHighCut <-> dexpHighCutHz
    connect(m_udSCFHighCut, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, [&tx](int hz) { tx.setDexpHighCutHz(static_cast<double>(hz)); });
    connect(&tx, &TransmitModel::dexpHighCutHzChanged,
            m_udSCFHighCut, [this](double hz) {
        QSignalBlocker b(m_udSCFHighCut);
        m_udSCFHighCut->setValue(static_cast<int>(hz));
    });

    // udAntiVoxTau <-> antiVoxTauMs (Phase 3M-3a-iv Task 10).  Bidirectional
    // round-trip with QSignalBlocker guard, matching the pattern used by the
    // other anti-VOX-adjacent spinboxes above.
    connect(m_udAntiVoxTau, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, &TransmitModel::setAntiVoxTauMs);
    connect(&tx, &TransmitModel::antiVoxTauMsChanged,
            m_udAntiVoxTau, [this](int ms) {
        QSignalBlocker b(m_udAntiVoxTau);
        m_udAntiVoxTau->setValue(ms);
    });

    // ── 3M-3a-iv scope-expansion bindings ────────────────────────────────────

    // chkAntiVoxEnable <-> antiVoxRun (the master enable).
    // From Thetis setup.cs:18980-18984 [v2.10.3.13].
    connect(m_chkAntiVoxEnable, &QCheckBox::toggled,
            &tx, &TransmitModel::setAntiVoxRun);
    connect(&tx, &TransmitModel::antiVoxRunChanged,
            m_chkAntiVoxEnable, [this](bool run) {
        QSignalBlocker b(m_chkAntiVoxEnable);
        m_chkAntiVoxEnable->setChecked(run);
    });

    // 3M-3a-iv post-bench refactor (Option A): chkAntiVoxSource <-> antiVoxSourceVax
    // bidirectional bindings removed.  Thetis source-toggle does not map to
    // NereusSDR's architecture (see info-row block earlier in this method
    // and commit message for rationale).

    // udAntiVoxGain <-> antiVoxGainDb (Anti-VOX sensitivity in dB).
    // From Thetis setup.cs:18986-18990 [v2.10.3.13].
    connect(m_udAntiVoxGain, QOverload<int>::of(&QSpinBox::valueChanged),
            &tx, &TransmitModel::setAntiVoxGainDb);
    connect(&tx, &TransmitModel::antiVoxGainDbChanged,
            m_udAntiVoxGain, [this](int dB) {
        QSignalBlocker b(m_udAntiVoxGain);
        m_udAntiVoxGain->setValue(dB);
    });

    // R-R3-49 (parity Task 5): in a remote window both gates start closed
    // until SetupDialog pushes them. Every control but Enable VOX is a
    // setting on the Core's `transmit` (version 5 and earlier); Enable VOX
    // arms the radio to key and waits for remote transmit.
    if (!model->ownsLocalDsp()) {
        setTransmitPermitted(false, QString());
        setTransmitSettingsPermittedAt(5, false, QString());
    }
}

void DexpVoxPage::setTransmitPermitted(bool permitted, const QString& reason)
{
    m_transmitOk = permitted;
    m_transmitWhy = reason.isEmpty()
        ? tr("Remote transmit controls are not available from this Core.")
        : reason;
    gateVoxEnable();
}

void DexpVoxPage::setVoxPermitted(bool permitted, const QString& reason)
{
    m_voxLineOk = permitted;
    m_voxLineWhy = reason;
    gateVoxEnable();
}

void DexpVoxPage::gateVoxEnable()
{
    // One call, both conditions (gateTransmitControls keeps one saved
    // state per control).
    gateTransmitControls({m_chkVOXEnable}, m_transmitOk && m_voxLineOk,
                         !m_transmitOk ? m_transmitWhy : m_voxLineWhy);
}

void DexpVoxPage::setTransmitSettingsPermittedAt(int version, bool permitted,
                                                 const QString& reason)
{
    if (version != 5) {
        return;
    }
    gateTransmitControls({m_chkDEXPEnable, m_udDEXPThreshold, m_udDEXPHysteresisRatio,
                          m_udDEXPExpansionRatio, m_udDEXPAttack, m_udDEXPHold,
                          m_udDEXPRelease, m_udDEXPDetTau, m_chkDEXPLookAheadEnable,
                          m_udDEXPLookAhead, m_chkSCFEnable, m_udSCFLowCut, m_udSCFHighCut,
                          m_chkAntiVoxEnable, m_udAntiVoxGain, m_udAntiVoxTau},
                         permitted,
                         reason.isEmpty() ? IStationLink::transmitSettingsUnavailableReason()
                                          : reason);
}


} // namespace NereusSDR
