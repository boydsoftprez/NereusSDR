// =================================================================
// src/core/PaTelemetryScaling.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis [v2.10.3.13+501e3f51]:
//   Project Files/Source/Console/console.cs
//
// Original licence from the Thetis source file is included below,
// verbatim, with // --- From [filename] --- marker per
// CLAUDE.md "Byte-for-byte headers and multi-file attribution".
//
// =================================================================
// Modification history (NereusSDR):
//   2026-05-03 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//                 Phase 1 Agent 1B of issue #167 PA calibration safety
//                 hotfix.  Lifts scaleFwdPowerWatts out of
//                 src/models/RadioModel.cpp (private file-scope helper) into
//                 a public free-function API, plus adds the new
//                 scaleFwdRevVoltage companion needed to drive the
//                 PaValuesPage FWD voltage / REV voltage / Raw FWD power
//                 readout labels.
//   2026-09-28 — convertToAmps() ported from mi0bot-Thetis console.cs
//                 convertToAmps (25114-25141 [v2.10.3.13-beta2]) with its
//                 HL2 current branch, for the PA current reading and its
//                 volt calibration. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//                 Callsite migration deferred to Phase 4 Agent 4A; the
//                 RadioModel.cpp private copy is intentionally retained
//                 here so this commit is a non-breaking ADD (not a
//                 refactor).
//   2026-12-06 — convertToVolts() and the ADC reference / divider
//                 defaults (Thetis console.cs:24930-24936, 24960-24970
//                 [v2.10.3.14]) as named constants; convertToAmps() takes
//                 the ADC reference so home-built (DIY) sensors can use
//                 the operator's. Rework of PR 840 by DH1KLM. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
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

#include <QtGlobal>

#include "core/HpsdrModel.h"

namespace NereusSDR {

/// Scale raw PA forward-power ADC counts (typically 0..4095, 12-bit) to
/// calibrated forward power in watts using the per-board curve from
/// Thetis console.cs computeAlexFwdPower (`bridge_volt`, `refvoltage`,
/// `adc_cal_offset` triplet selected by HPSDRModel).
///
/// Formula:
///   volts = (raw - adc_cal_offset) / 4095.0 * refvoltage   clamp >= 0
///   watts = volts^2 / bridge_volt                          clamp >= 0
///
/// Boards without an explicit case (HERMES, HERMESLITE, ANAN10/10E,
/// HPSDR, FIRST sentinel, etc.) fall through to the default triplet
/// `{bridge_volt=0.09, refvoltage=3.3, adc_cal_offset=6}` per Thetis
/// console.cs:25049-25053. Caller may treat the default-branch value
/// as "best-effort uncalibrated" — accurate calibration belongs in
/// PaCalProfile (per-board cal table).
///
/// From Thetis console.cs:25008 [v2.10.3.13] — computeAlexFwdPower entry
// Upstream tags preserved: //N1GP (from cited console.cs:25007) [v2.10.3.15]
/// point.  The full per-board switch + post-switch math (with `//DH1KLM`
/// tag preserved on REDPITAYA) lives in PaTelemetryScaling.cpp.
double scaleFwdPowerWatts(HPSDRModel model, quint16 raw) noexcept;

/// Scale raw forward-power or reverse-power ADC counts to volts at
/// the PA output directional coupler. Used to drive the FWD / REV
/// voltage labels in PaValuesPage (Thetis SetupForm.textFwdVoltage /
/// textRevVoltage).
///
/// Formula (FWD-side per-board curve):
///   volts = (raw - adc_cal_offset) / 4095.0 * refvoltage   clamp >= 0
///
/// Uses the FWD-side `adc_cal_offset` table (same as scaleFwdPowerWatts).
/// Thetis's REV-side computeRefPower uses a slightly different per-board
/// `adc_cal_offset` (~3 ADC counts smaller than FWD on most boards),
/// which produces a ~2.4 mV difference at the UI label. That is below
/// the 0.01 V (`f2` formatting) display resolution Thetis uses for
/// these readouts (console.cs:25068 / :25002), so a single FWD-side
/// curve is the chosen NereusSDR API surface.
///
/// From Thetis console.cs:25060 [v2.10.3.13] — `volts` value computed
/// inside computeAlexFwdPower (the same value Thetis writes to
/// SetupForm.textFwdVoltage at console.cs:25068).
double scaleFwdRevVoltage(HPSDRModel model, quint16 raw) noexcept;

/// Scale a raw exciter_power AIN5 ADC reading (0..4095) to drive power in
/// milliwatts, using the per-board-family piecewise-linear formula from Thetis.
///
/// Thetis has two piecewise curves:
///   computeOrionMkIIExciterPower — OrionMKII / ANAN7000D / ANAN8000D /
///     ANAN_G2E / ANAN_G2 / ANAN_G2_1K / ANVELINAPRO3 / REDPITAYA
///   computeExciterPower          — all other boards (low-power default)
///
/// HL2 is explicitly excluded from this function: the HL2 firmware reuses
/// the exciter_power bytes to carry FPGA temperature, so calling this
/// function with HERMESLITE would produce a nonsensical milliwatt value.
/// RadioModel::handlePaTelemetry gates on HPSDRModel::HERMESLITE before
/// calling here.
///
/// From Thetis console.cs:25120-25178 (computeExciterPower) and
/// console.cs:25179-25237 (computeOrionMkIIExciterPower) and the dispatch
/// switch at console.cs:26001-26013 [v2.10.3.15].
/// Inline tags preserved: //N1GP G2E added (console.cs:26004) //DH1KLM (console.cs:26007)
/// //MW0LGE_[2.9.0.7] (console.cs:25126 and :25183)
float scaleExciterPowerMw(HPSDRModel model, quint16 raw) noexcept;

/// Scale a raw HL2 temperature ADC reading (0..4095) to degrees Celsius.
///
/// HL2 firmware overloads the C&C status frame's exciter_power AIN5
/// field to carry the FPGA on-die temperature ADC reading.  Other
/// boards do not surface PA temperature through this path; the caller
/// (RadioModel::handlePaTelemetry HL2 branch) is responsible for
/// gating on HPSDRModel::HERMESLITE before calling this function.
///
/// Formula (LM35-style 10 mV/°C diode with 0.5 V bias at 0 °C, against
/// a 3.26 V ADC reference and a 12-bit code-space normalised by 4096):
///   T(°C) = (3.26 * (raw / 4096.0) - 0.5) / 0.01
///
/// Sanity points:
///   raw=628  → ~0 °C
///   raw=942  → ~25 °C   (typical HL2 idle)
///   raw=2048 → 113 °C   (mid-scale)
///   raw=0    → -50 °C   (full-scale low)
///   raw=4095 → ~275.9 °C (full-scale high)
///
/// No clamping — matches mi0bot computeMKIIPAVoltsAmps verbatim.  The
/// display layer is expected to format unconditionally; absurd values
/// during transient ADC noise correct themselves on the next averaging
/// window.
///
/// From mi0bot console.cs:25079 [v2.10.3.13-beta2 @c26a8a4]:
///   _MKIIHL2Temp = (3.26f * (tempAverage / 4096.0f) - 0.5f) / 0.01f;
///   // MI0BOT: temp for HL2
double scaleHermesLiteTempCelsius(quint16 raw) noexcept;

// The PA volts and amps conversions' ADC reference and voltage divider.
// From Thetis console.cs:24930-24936 [v2.10.3.15] convertToVolts:
//   float volt_div = (22.0f + 1.0f) / 1.1f; // Voltage divider (R1 + R2) / R2
//   float volts = (IOreading / 4095.0f) * 5.0f;
inline constexpr double kPaVoltsAdcReferenceVolts = 5.0;
inline constexpr double kPaVoltsDivider = (22.0 + 1.0) / 1.1; // Voltage divider (R1 + R2) / R2
// From Thetis console.cs:24960-24970 [v2.10.3.15] convertToAmps:
//   float fwdvolts = (IOreading * 5000.0f) / 4095.0f;
inline constexpr double kPaAmpsAdcReferenceMillivolts = 5000.0;

/// Convert a raw PA current ADC reading to amps.
///
/// Non-HL2 boards: the reading is sensor millivolts (5000 mV over 4095
/// counts), less the calibration offset `ampVoff` (mV), over the
/// sensitivity `ampSens` (mV per amp), clamped at 0 (Thetis AmpVoff /
/// AmpSens, set from Setup > Calibration > Volts/Amps Calibration).
///
/// HL2 (HPSDRModel::HERMESLITE): a fixed sense chain that takes no
/// calibration: 3.26 V reference, 4096 steps, x50 sense amplifier, a
/// 0.04 ohm sense resistor and a 1000/(1000+270) divider at the slow ADC.
/// The HL2's current arrives on user ADC0; other boards' on user ADC1.
///
/// From mi0bot console.cs:25114-25141 [v2.10.3.13-beta2] convertToAmps:
///   if (HardwareSpecific.Model == HPSDRModel.HERMESLITE)       // MI0BOT: HL2 current
///   { amps = ((3.26f * (IOreading / 4096.0f)) / 50.0f) / 0.04f;
///     amps = amps / (1000.0f / 1270.0f); }
///   else { if (fwdvolts < 0) fwdvolts = 0.0f;
///          amps = ((fwdvolts - voff) / sens); if (amps < 0) amps = 0.0f; }
///
/// `adcReferenceMillivolts` is the ADC's full-scale reference; Thetis's
/// 5000 mV unless a home-built sensor's own reference is given (Setup >
/// Calibration, DIY voltage and current calibration). The HL2 branch
/// ignores it.
double convertToAmps(HPSDRModel model, double ioReading,
                     double ampVoff, double ampSens,
                     double adcReferenceMillivolts = kPaAmpsAdcReferenceMillivolts) noexcept;

/// Convert a raw PA volts ADC reading (user ADC0) to volts: the reading
/// over 4095 counts, times the ADC reference, times the voltage divider.
/// The defaults are Thetis's; a home-built sensor passes its own.
///
/// From Thetis console.cs:24930-24936 [v2.10.3.15] convertToVolts:
///   float volt_div = (22.0f + 1.0f) / 1.1f; // Voltage divider (R1 + R2) / R2
///   float volts = (IOreading / 4095.0f) * 5.0f;
///   volts = volts * volt_div;
/// Double arithmetic, as RadioModel's scalePaVolts port has always used.
double convertToVolts(double ioReading,
                      double adcReferenceVolts = kPaVoltsAdcReferenceVolts,
                      double voltDivider = kPaVoltsDivider) noexcept;

}  // namespace NereusSDR
