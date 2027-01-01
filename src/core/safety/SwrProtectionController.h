// =================================================================
// src/core/safety/SwrProtectionController.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis [v2.10.3.13 @501e3f5]:
//   Project Files/Source/Console/console.cs
//
// Original licence from the Thetis source file is included below,
// verbatim, with // --- From [filename] --- marker per
// CLAUDE.md "Byte-for-byte headers and multi-file attribution".
//
// =================================================================
// Modification history (NereusSDR):
//   2026-04-25 — Ported to C++20/Qt6 for NereusSDR by J.J. Boyd
//                (KG4VCF), with AI-assisted transformation via
//                Anthropic Claude Code.
//                Task: Phase 3M-0 Task 3 — SwrProtectionController
//                Ports PollPAPWR (console.cs:25933-26120 [v2.10.3.13])
//                and UIMOXChangedFalse reset (console.cs:29191-29195
//                [v2.10.3.13]).
//   2026-09-25 - R-R3-49 (parity Task 5): read-back accessors for the
//                five settings (limit, windBackEnabled,
//                tunePowerSwrIgnore, disableOnTune beside isEnabled) so
//                the Core's live values can be checked. NereusSDR-original;
//                no new Thetis logic. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-09-28 - R-R3-49 / R-R3-46: Setup > Transmit > Power's Disable HF PA
//                applied (Thetis DisablePA and hf_tr_relay,
//                transmitSettingsVersion 11). J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-10-22 - PR 604 fix wave: the ANAN-8000D open-antenna exclusion
//                (setHpsdrModel), the alexpresent/apollopresent gate
//                (kAlexPresent, kApolloPresent), disabling no longer clears
//                the wind-back latch, and onMoxOff keeps the trip count and
//                the measured SWR, all as PollPAPWR and UIMOXChangedFalse in
//                console.cs [v2.10.3.15], by J.J. Boyd (KG4VCF), with
//                AI-assisted transformation via Claude Code.
//   2026-10-22 - PR 604 second pass: cite lines corrected (26030, 26039),
//                by J.J. Boyd (KG4VCF), with AI-assisted transformation via
//                Claude Code.
//   2026-12-25 - couldTripTune, for pulsed TUNE, by J.J. Boyd (KG4VCF), with
//                AI-assisted transformation via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): setTransverterXvtrOutput. J.J.
//                Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

// --- From console.cs ---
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
//
// Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12

#pragma once

#include "core/HpsdrModel.h"
#include "core/NereusCoreExport.h"
#include <QObject>

namespace NereusSDR::safety {

/// Two-stage SWR foldback controller ported from Thetis PollPAPWR.
///
/// Stage 1 — per-sample foldback: if SWR > limit on any ingest() call,
///   protectFactor = limit / (swr + 1). Cite: console.cs:26073-26075 [v2.10.3.13].
///
/// Stage 2 — windback latch: after 4 consecutive trips with windBackEnabled,
///   protectFactor is latched at 0.01 until onMoxOff() clears it.
///   Cite: console.cs:26070 [v2.10.3.13] (high_swr_count >= 4),
///         console.cs:26083-26090 [v2.10.3.13] (catch-all windback block).
///
/// Open-antenna heuristic: fwd > 10W and (fwd-rev) < 1W, not tuning, not the
///   ANAN-8000D → swr=50, factor=0.01, highSwr=true, openAntennaDetected=true.
///   The caller drops MOX on it, as Thetis does (chkMOX.Checked = false).
///   Cite: console.cs:26030-26057 [v2.10.3.15].
///
/// Tune-time bypass: disableOnTune=true + tuneActive=true + fwd in [1, tunePowerSwrIgnore]
///   + tunePowerSliderValue ≤ 70 → factor=1.0, highSwr cleared.
///   Cite: console.cs:26020-26057 [v2.10.3.13].
///
/// alex_fwd_limit floor: fwd must exceed alexFwdLimit (default 5W; 2× power-slider for
///   ANAN-8000D) for a trip to fire. Suppresses false trips during TX ramp-up.
///   Cite: console.cs:26067 [v2.10.3.13].
///
/// onMoxOff() resets the factor, HighSWR and the wind-back latch and emits
///   changes. The trip count and the measured SWR are left alone.
///   Cite: console.cs:29241-29246 [v2.10.3.15] (UIMOXChangedFalse).
///
/// The controller does no radio I/O itself: RadioModel feeds it each PA
/// telemetry sample while keyed, stores protectFactor in
/// TransmitModel::swrProtectFactor (NetworkIO.SWRProtect), re-pumps the drive
/// as PollPAPWR does, drops MOX on an open antenna and calls onMoxOff on
/// every unkey.
class NEREUS_CORE_EXPORT SwrProtectionController : public QObject
{
    Q_OBJECT
public:
    explicit SwrProtectionController(QObject* parent = nullptr);

    /// Enable or disable SWR protection (Thetis swrprotection).
    /// When disabled, ingest() neither trips nor detects an open antenna and
    /// clears HighSWR, but a wind-back latch already engaged keeps the factor
    /// at 0.01 until onMoxOff(), as in Thetis.
    /// Cite: console.cs:26039, 26116, 26134-26138 [v2.10.3.15].
    void setEnabled(bool on) noexcept;
    bool isEnabled() const noexcept;

    /// Set the SWR trip threshold. Thetis default is 3.0.
    /// Cite: console.cs:26067 [v2.10.3.13] (_swrProtectionLimit).
    void setLimit(float limit) noexcept;

    /// Enable the stage-2 windback latch (4 consecutive trips → lock at 0.01).
    /// Cite: console.cs:26083 [v2.10.3.13] (_swr_wind_back_power).
    void setWindBackEnabled(bool on) noexcept;

    /// Maximum fwd power (watts) that is considered "tune power" for bypass.
    /// Cite: console.cs:26033-26045 [v2.10.3.13] (_tunePowerSwrIgnore).
    void setTunePowerSwrIgnore(float watts) noexcept;

    /// When true and tuneActive is true in ingest(), bypass SWR protection
    /// if fwd power is within the tune-power range.
    /// Cite: console.cs:26020-26057 [v2.10.3.13] (disable_swr_on_tune).
    void setDisableOnTune(bool on) noexcept;

    /// "Disable HF PA" (hf_tr_relay): with the HF PA off, a high SWR does not
    /// trip the protection. The open-antenna check still runs.
    /// Cite: console.cs:26109-26110 [v2.10.3.15]
    ///   if (tx_xvtr_index >= 0 || hf_tr_relay) swr_pass = true;
    void setHfPaDisabled(bool on) noexcept;

    /// The radio transmits through its transverter output: its SWR bridge is
    /// not in that path, so a high reading does not trip the protection. Off
    /// for a transverter on an antenna output, which the bridge does see. The
    /// open-antenna check still runs. NereusSDR differs from Thetis, which
    /// passes every transverter:
    /// Cite: console.cs:26109-26110 [v2.10.3.15]
    ///   if (tx_xvtr_index >= 0 || hf_tr_relay) swr_pass = true;
    void setTransverterXvtrOutput(bool on) noexcept;

    /// Minimum forward power (watts) that can trigger a trip.
    /// Suppresses false trips during TX ramp-up. Default 5.0W.
    /// For ANAN-8000D set to 2.0 × ptbPWR.Value before each ingest call.
    /// The caller computes the watts value (ptbPWR.Value × 2.0); this setter
    /// stores it directly — do NOT pass a raw slider int.
    /// Cite: console.cs:26067 [v2.10.3.13] (alex_fwd_limit).
    void setAlexFwdLimit(float watts) noexcept;

    /// Current value of the active tune-power slider (0–100).
    /// Tune-bypass only fires when this value is ≤ 70.
    /// Cite: console.cs:26020-26057 [v2.10.3.13] (tunePowerSliderValue).
    void setTunePowerSliderValue(int value) noexcept;

    /// The radio model (HardwareSpecific.Model). The open-antenna check does
    /// not run on the ANAN-8000D.
    /// Cite: console.cs:26039 [v2.10.3.15].
    void setHpsdrModel(HPSDRModel model) noexcept;

    /// Feed a new forward/reflected power pair.
    /// @param fwdW   forward power in watts (alex_fwd in Thetis)
    /// @param revW   reflected power in watts (alex_rev in Thetis)
    /// @param tuneActive  true when ATU tuner is running (chkTUN.Checked)
    /// Cadence: caller drives at 1 ms during MOX, 10 ms otherwise.
    /// Cite: console.cs:25933-26120 [v2.10.3.13] (PollPAPWR loop).
    void ingest(float fwdW, float revW, bool tuneActive) noexcept;

    /// Called on every unkey. Resets the factor, HighSWR, the wind-back latch
    /// and the open-antenna flag and emits changes; the trip count
    /// (high_swr_count) and the measured SWR (alex_swr) survive, as in Thetis.
    /// Cite: console.cs:29241-29246 [v2.10.3.15] (UIMOXChangedFalse).
    void onMoxOff() noexcept;

    // ── Accessors ──────────────────────────────────────────────────────────

    /// Power output scale factor [0.01..1.0]. 1.0 = full power, 0.01 = foldback.
    float protectFactor() const noexcept;

    /// Whether ingest() could ever trip a steady TUNE whose forward power is
    /// `forwardW` at the most, with the settings as they are now. False when
    /// protection is off, with the HF PA off, at or under the alex_fwd_limit
    /// floor, and in the range "Ignore when Tune Pwr <" passes.
    bool couldTripTune(double forwardW) const noexcept;

    /// True when SWR exceeded the limit on the most recent ingest().
    bool  highSwr() const noexcept;

    /// True when the stage-2 windback latch has fired (only cleared by onMoxOff()).
    bool  windBackLatched() const noexcept;

    /// True when the open-antenna heuristic triggered on the most recent ingest().
    bool  openAntennaDetected() const noexcept;

    /// Most recently computed SWR value (after floor clamp). 1.0 when clean.
    float measuredSwr() const noexcept;

    /// R-R3-49 (parity Task 5): the settings as last set.
    float limit() const noexcept { return m_limit; }
    bool  windBackEnabled() const noexcept { return m_windBackEnabled; }
    float tunePowerSwrIgnore() const noexcept { return m_tunePowerSwrIgnore; }
    bool  disableOnTune() const noexcept { return m_disableOnTune; }
    bool  hfPaDisabled() const noexcept { return m_hfPaDisabled; }
    bool  transverterXvtrOutput() const noexcept { return m_transverterXvtrOutput; }

signals:
    void protectFactorChanged(float factor);
    void highSwrChanged(bool isHigh);
    void windBackLatchedChanged(bool latched);
    void openAntennaDetectedChanged(bool detected);

private:
    // ── Constants (all from Thetis console.cs PollPAPWR [v2.10.3.13]) ─────

    // console.cs:25978 — both fwd and rev ≤ this → clamp SWR to 1.0
    static constexpr float kLowPowerFloor = 2.0f;

    // console.cs:25989 — open-antenna heuristic: fwd must exceed this
    static constexpr float kOpenAntennaFwdMin = 10.0f;

    // console.cs:25989 — open-antenna heuristic: (fwd-rev) must be below this
    static constexpr float kOpenAntennaDeltaMax = 1.0f;

    // console.cs:25992 — SWR value reported on open-antenna condition //[2.10.3.6]MW0LGE
    static constexpr float kOpenAntennaSwr = 50.0f;

    // console.cs:25993; 26088 — protect factor used for open-antenna and windback
    static constexpr float kWindBackFactor = 0.01f;

    // console.cs:26070 — number of consecutive trips before windback latches
    static constexpr int kTripDebounceCount = 4;

    // Alex / Apollo presence for the PollPAPWR gate,
    // console.cs:26030 [v2.10.3.15]: if (alexpresent || apollopresent).
    // Thetis defaults alexpresent to true (console.cs:19135 [v2.10.3.15]:
    // private bool alexpresent = true; setup.designer.cs:8620 [v2.10.3.15]:
    // this.chkAlexPresent.Checked = true;) and Setup sets it for every ANAN
    // and the Red Pitaya; mi0bot-Thetis runs the same gate
    // (console.cs:26567 [v2.10.3.13-beta2]) with the HL2's Alex box enabled,
    // hidden and checked (setup.cs:20191-20198 [v2.10.3.13-beta2]).
    // apollopresent defaults to false (console.cs:19098 [v2.10.3.15]).
    // NereusSDR has no "Alex present" setting, so the Hermes / HPSDR
    // opt-out (unchecking Alex present) is not modeled: Alex is present on
    // every board and the protection runs everywhere.
    static constexpr bool kAlexPresent = true;
    static constexpr bool kApolloPresent = false;

    // ── State ──────────────────────────────────────────────────────────────

    bool  m_enabled             = true;
    float m_limit               = 3.0f;  // _swrProtectionLimit
    bool  m_windBackEnabled     = false; // _swr_wind_back_power
    float m_tunePowerSwrIgnore  = 0.0f;  // _tunePowerSwrIgnore
    bool  m_disableOnTune       = false; // disable_swr_on_tune
    bool  m_hfPaDisabled        = false; // hf_tr_relay (console.cs:10891 [v2.10.3.15])
    bool  m_transverterXvtrOutput = false; // tx_xvtr_index, XVTR output only
    // console.cs:26067 [v2.10.3.13]: alex_fwd_limit (default 5W; 2×slider for ANAN-8000D)
    float m_alexFwdLimit        = 5.0f;
    // console.cs:26020-26057 [v2.10.3.13]: tunePowerSliderValue (bypass only when ≤ 70)
    int   m_tunePowerSliderValue = 0;
    // console.cs:26039 [v2.10.3.15]: HardwareSpecific.Model
    HPSDRModel m_model          = HPSDRModel::FIRST;

    float m_protectFactor       = 1.0f;  // NetworkIO.SWRProtect
    bool  m_highSwr             = false; // HighSWR
    bool  m_windBackLatched     = false; // _wind_back_engaged
    bool  m_openAntennaDetected = false;
    float m_measuredSwr         = 1.0f;  // alex_swr
    int   m_tripCount           = 0;     // high_swr_count
};

} // namespace NereusSDR::safety
