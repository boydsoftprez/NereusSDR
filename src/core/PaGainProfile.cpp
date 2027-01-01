// =================================================================
// src/core/PaGainProfile.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/clsHardwareSpecific.cs:459-751
//     (DefaultPAGainsForBands(HPSDRModel) — per-model PA gain table
//      indexed by Band; values in dB)
//   original licence from Thetis source is included below
//
// Ported from mi0bot-Thetis sources:
//   Project Files/Source/Console/clsHardwareSpecific.cs:769-797
//     (HERMESLITE case adding HL2 gain row to the same factory table)
//   original licence from mi0bot-Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27 - lookupHfBand comment: what the 2 m 100 means on the HL2.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-05-03 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code. Phase 1 Agent 1A of issue #167 PA-cal
//                 safety hotfix. NereusSDR-specific divergence: the
//                 NereusSDR Band enum has 14 + 13 SWL slots vs Thetis's
//                 11 HF + 14 VHF (B160M..B6M, VHF0..VHF13). Only the 11
//                 HF slots map across; NereusSDR GEN/WWV/XVTR and the SWL
//                 bands return the 100.0f sentinel (Thetis loop init at
//                 clsHardwareSpecific.cs:466 — "100 is no output power").
//                 Downstream `TransmitModel::computeAudioVolume` short-
//                 circuits (gbb >= 99.5) to a linear-fallback path so
//                 these slots don't block transmit.
//   2026-09-28 - 2 m as its own band (R-IOS-26, R-R3-49). J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-18 - ANAN-G2E gets its own row at piHPSDR's 53.0 dB default
//                instead of the Thetis ANAN7000D row it shares upstream.
//                A bench G2E made 111 W at a 50 W target and 166 W at
//                full drive on 20 m with the Thetis row. Deliberate
//                divergence from Thetis at J.J. Boyd's direction; the
//                value is cited from piHPSDR, not ported. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-21 - kAnanG2eRow comment: the 100 W hold is at full drive and
//                the 53.0 dB figure is bench-checked on 20 m only. J.J.
//                Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): each takes the model's own VHF
//                gain from Thetis and mi0bot-Thetis, kept beside the HF
//                table. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - lookupHfBand comment: what the 2 m 100 means on the HL2.
//                J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

// --- From clsHardwareSpecific.cs (Thetis v2.10.3.13) ---

/*  clsHardwareSpecific.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2025 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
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

// --- From mi0bot-Thetis clsHardwareSpecific.cs [v2.10.3.13-beta2] ---

/*  clsHardwareSpecific.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2025 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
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

#include "PaGainProfile.h"

namespace NereusSDR {

namespace {

// Sentinel value used by Thetis when no per-band gain is set.
// From Thetis clsHardwareSpecific.cs:466 [v2.10.3.13] —
//   for (int i = 0; i < (int)Band.LAST; i++) gains[i] = 100f;
//   // max them out, these gains are PA attenuations, so 100 is no output power
constexpr float kPaGainSentinel = 100.0f;

// Per-band HF gain rows. Each row holds 11 floats indexed by NereusSDR
// `Band` ordinal positions Band160m..Band6m (0..10). The corresponding
// Thetis enum slots are B160M, B80M, B60M, B40M, B30M, B20M, B17M, B15M,
// B12M, B10M, B6M.
//
// The upstream switch-statement assigns one value to all of VHF0..VHF13
// within each model row, so those are transverterGain() below, not columns
// here. NereusSDR's own XVTR slot returns the 100.0f sentinel.
struct HfRow {
    float band160m;
    float band80m;
    float band60m;
    float band40m;
    float band30m;
    float band20m;
    float band17m;
    float band15m;
    float band12m;
    float band10m;
    float band6m;
};

// FIRST/HERMES/HPSDR/ORIONMKII shared row.
// From Thetis clsHardwareSpecific.cs:475-485 [v2.10.3.13]:
//   gains[(int)Band.B160M] = 41.0f;
//   gains[(int)Band.B80M]  = 41.2f;
//   gains[(int)Band.B60M]  = 41.3f;
//   gains[(int)Band.B40M]  = 41.3f;
//   gains[(int)Band.B30M]  = 41.0f;
//   gains[(int)Band.B20M]  = 40.5f;
//   gains[(int)Band.B17M]  = 39.9f;
//   gains[(int)Band.B15M]  = 38.8f;
//   gains[(int)Band.B12M]  = 38.8f;
//   gains[(int)Band.B10M]  = 38.8f;
//   gains[(int)Band.B6M]   = 38.8f;
constexpr HfRow kHermesRow = {
    41.0f, 41.2f, 41.3f, 41.3f, 41.0f,
    40.5f, 39.9f, 38.8f, 38.8f, 38.8f, 38.8f
};

// ANAN10/ANAN10E shared row — identical values to kHermesRow but Thetis
// keeps the case statement separate (clsHardwareSpecific.cs:504-516).
// From Thetis clsHardwareSpecific.cs:506-516 [v2.10.3.13].
constexpr HfRow kAnan10Row = {
    41.0f, 41.2f, 41.3f, 41.3f, 41.0f,
    40.5f, 39.9f, 38.8f, 38.8f, 38.8f, 38.8f
};

// ANAN100 row.
// From Thetis clsHardwareSpecific.cs:536-546 [v2.10.3.13].
constexpr HfRow kAnan100Row = {
    50.0f, 50.5f, 50.5f, 50.0f, 49.5f,
    48.5f, 48.0f, 47.5f, 46.5f, 42.0f, 43.0f
};

// ANAN100B row — Thetis keeps it as its own case (values match ANAN100).
// From Thetis clsHardwareSpecific.cs:566-576 [v2.10.3.13].
constexpr HfRow kAnan100bRow = {
    50.0f, 50.5f, 50.5f, 50.0f, 49.5f,
    48.5f, 48.0f, 47.5f, 46.5f, 42.0f, 43.0f
};

// ANAN100D row.
// From Thetis clsHardwareSpecific.cs:596-606 [v2.10.3.13].
constexpr HfRow kAnan100dRow = {
    49.5f, 50.5f, 50.5f, 50.0f, 49.0f,
    48.0f, 47.0f, 46.5f, 46.0f, 43.5f, 43.0f
};

// ANAN200D row — Thetis keeps it as its own case (values match ANAN100D).
// From Thetis clsHardwareSpecific.cs:626-636 [v2.10.3.13].
constexpr HfRow kAnan200dRow = {
    49.5f, 50.5f, 50.5f, 50.0f, 49.0f,
    48.0f, 47.0f, 46.5f, 46.0f, 43.5f, 43.0f
};

// ANAN-8000DLE row (the K2GX flagship).
// From Thetis clsHardwareSpecific.cs:656-666 [v2.10.3.13]:
//   gains[(int)Band.B160M] = 50.0f;
//   gains[(int)Band.B80M]  = 50.5f;   // K2GX reproducer pin
//   gains[(int)Band.B60M]  = 50.5f;
//   gains[(int)Band.B40M]  = 50.0f;
//   gains[(int)Band.B30M]  = 49.5f;
//   gains[(int)Band.B20M]  = 48.5f;
//   gains[(int)Band.B17M]  = 48.0f;
//   gains[(int)Band.B15M]  = 47.5f;
//   gains[(int)Band.B12M]  = 46.5f;
//   gains[(int)Band.B10M]  = 42.0f;
//   gains[(int)Band.B6M]   = 43.0f;
constexpr HfRow kAnan8000dRow = {
    50.0f, 50.5f, 50.5f, 50.0f, 49.5f,
    48.5f, 48.0f, 47.5f, 46.5f, 42.0f, 43.0f
};

// ANAN7000D / ANAN_G2 / ANVELINAPRO3 / REDPITAYA shared row. Thetis also
// lists ANAN_G2E here; NereusSDR gives it kAnanG2eRow below.
// From Thetis clsHardwareSpecific.cs:698-713 [v2.10.3.15].
// Upstream tags preserved: //N1GP G2E added (clsHardwareSpecific.cs:699 [v2.10.3.15])
constexpr HfRow kAnan7000dRow = {
    47.9f, 50.5f, 50.8f, 50.8f, 50.9f,
    50.9f, 50.5f, 47.0f, 47.9f, 46.5f, 44.6f
};

// ANAN_G2E row. NereusSDR-specific divergence: Thetis gives the G2E the
// ANAN7000D row above, which overdrives this radio. A bench G2E (20 m, an
// external wattmeter) made 111 W at a 50 W target and 166 W at full drive
// with that row, which works out to about 54.4 dB of gain at 50 W and
// 53.1 dB at 100 W against the row's 50.9 dB. piHPSDR's default PA
// calibration, the same 53.0 dB on every band for every radio except the
// Hermes Lite 2, keeps the G2E at or under its 100 W rating at full drive
// on 20 m. The 53.0 dB figure is bench-checked on 20 m only; the other
// bands use piHPSDR's band.c default unchecked. It is above every value
// in the Thetis row, so on every band the G2E gets less drive, never more.
// From piHPSDR src/band.c:320-330 [@4aa95c5] (pa_calibration 53.0 for
// 160 m through 6 m; piHPSDR's drive formula in calcLevel at
// src/radio.c:2537-2547 matches Thetis console.cs:46801-46838
// [v2.10.3.15], so the value carries over as is).
constexpr HfRow kAnanG2eRow = {
    53.0f, 53.0f, 53.0f, 53.0f, 53.0f,
    53.0f, 53.0f, 53.0f, 53.0f, 53.0f, 53.0f
};

// ANAN_G2_1K row — Thetis keeps it as its own case (values match
// kAnan7000dRow). From Thetis clsHardwareSpecific.cs:719-729 [v2.10.3.13].
constexpr HfRow kAnanG21kRow = {
    47.9f, 50.5f, 50.8f, 50.8f, 50.9f,
    50.9f, 50.5f, 47.0f, 47.9f, 46.5f, 44.6f
};

// HERMESLITE row from mi0bot fork. HF (160m..10m) all 100.0f sentinel; 6m
// is 38.8f (mi0bot ports the Thetis 6m value through). The downstream
// TransmitModel::computeAudioVolume short-circuit (gbb >= 99.5) gives HF
// users a linear-fallback path until they calibrate.
// From mi0bot clsHardwareSpecific.cs:770-780 [v2.10.3.13-beta2]:
//   gains[(int)Band.B160M] = 100f;
//   gains[(int)Band.B80M]  = 100f;
//   gains[(int)Band.B60M]  = 100f;
//   gains[(int)Band.B40M]  = 100f;
//   gains[(int)Band.B30M]  = 100f;
//   gains[(int)Band.B20M]  = 100f;
//   gains[(int)Band.B17M]  = 100f;
//   gains[(int)Band.B15M]  = 100f;
//   gains[(int)Band.B12M]  = 100f;
//   gains[(int)Band.B10M]  = 100f;
//   gains[(int)Band.B6M]   = 38.8f;
constexpr HfRow kHermesliteRow = {
    100.0f, 100.0f, 100.0f, 100.0f, 100.0f,
    100.0f, 100.0f, 100.0f, 100.0f, 100.0f, 38.8f
};

// VHF0..VHF13, the transverters' bands: one value for all 14 in each model.
// From Thetis clsHardwareSpecific.cs:500-513, 531-544, 561-574, 591-604,
// 621-634, 651-664, 681-694 [v2.10.3.15]:
//   gains[(int)Band.VHF0] = 56.2f;
constexpr float kTransverterGain = 56.2f;
// From Thetis clsHardwareSpecific.cs:715-728, 745-758 [v2.10.3.15]:
//   gains[(int)Band.VHF0] = 63.1f;
constexpr float kAnan7000dTransverterGain = 63.1f;
// From mi0bot clsHardwareSpecific.cs:782-795 [v2.10.3.13-beta2]:
//   gains[(int)Band.VHF0] = 38.8f;
constexpr float kHermesliteTransverterGain = 38.8f;

// Every HPSDRModel is listed, as in defaultPaGainsForBand, so -Wswitch
// warns when a new one has no gain here.
constexpr float transverterGain(HPSDRModel model) noexcept {
    switch (model) {
        // From Thetis clsHardwareSpecific.cs:484-668 [v2.10.3.15] (the case labels).
        case HPSDRModel::FIRST:
        case HPSDRModel::HERMES:
        case HPSDRModel::HPSDR:
        case HPSDRModel::ORIONMKII:
        case HPSDRModel::ANAN10:
        case HPSDRModel::ANAN10E:
        case HPSDRModel::ANAN100:
        case HPSDRModel::ANAN100B:
        case HPSDRModel::ANAN100D:
        case HPSDRModel::ANAN200D:
        case HPSDRModel::ANAN8000D:
            return kTransverterGain;
        // From Thetis clsHardwareSpecific.cs:698-758 [v2.10.3.15]. The G2E
        // keeps Thetis's value here; only its 160 m to 6 m gains are ours.
        case HPSDRModel::ANAN7000D:
        case HPSDRModel::ANAN_G2E: //N1GP G2E added
        case HPSDRModel::ANAN_G2:
        case HPSDRModel::ANVELINAPRO3:
        case HPSDRModel::REDPITAYA:
        case HPSDRModel::ANAN_G2_1K:
            return kAnan7000dTransverterGain;
        // From mi0bot clsHardwareSpecific.cs:769-795 [v2.10.3.13-beta2].
        case HPSDRModel::HERMESLITE:
            return kHermesliteTransverterGain;
        case HPSDRModel::LAST:
            return kPaGainSentinel;
    }
    return kPaGainSentinel;
}

// Look up an HfRow column by NereusSDR Band. Returns the sentinel for any
// non-HF band (NereusSDR-specific GEN/WWV/XVTR/SWL slots — no Thetis
// equivalent in the gain table).
constexpr float lookupHfBand(const HfRow& row, Band band) noexcept {
    switch (band) {
        case Band::Band160m: return row.band160m;
        case Band::Band80m:  return row.band80m;
        case Band::Band60m:  return row.band60m;
        case Band::Band40m:  return row.band40m;
        case Band::Band30m:  return row.band30m;
        case Band::Band20m:  return row.band20m;
        case Band::Band17m:  return row.band17m;
        case Band::Band15m:  return row.band15m;
        case Band::Band12m:  return row.band12m;
        case Band::Band10m:  return row.band10m;
        case Band::Band6m:   return row.band6m;
        // NereusSDR-specific slots — no Thetis equivalent.
        case Band::GEN:
        case Band::WWV:
        case Band::XVTR:
        // SWL bands (mi0bot enums.cs:310-322 [v2.10.3.13-beta2]).
        case Band::Band120m:
        case Band::Band90m:
        case Band::Band61m:
        case Band::Band49m:
        case Band::Band41m:
        case Band::Band31m:
        case Band::Band25m:
        case Band::Band22m:
        case Band::Band19m:
        case Band::Band16m:
        case Band::Band14m:
        case Band::Band13m:
        case Band::Band11m:
        // 2 m: no row in the HF table. Thetis leaves B2M at its 100
        // ("no output") fill (clsHardwareSpecific.cs:477-479 [v2.10.3.15]).
        // This value does not keep 2 m off the air: on the HL2 100 is full
        // output (TransmitModel::computeAudioVolume). BandPlanGuard::
        // checkBandEdges refuses the key, extended transmit or not, and
        // both connections send no drive there.
        // checkMoxAllowed refuses the key, extended transmit or not, and
        // both connections send no drive there off a transverter.
        case Band::Band2m:
        // The transverters' bands: transverterGain() answers for these.
        case Band::VHF0:
        case Band::VHF1:
        case Band::VHF2:
        case Band::VHF3:
        case Band::VHF4:
        case Band::VHF5:
        case Band::VHF6:
        case Band::VHF7:
        case Band::VHF8:
        case Band::VHF9:
        case Band::VHF10:
        case Band::VHF11:
        case Band::VHF12:
        case Band::VHF13:
            return kPaGainSentinel;
        case Band::Count:
            // `Count` is not a real band; NereusSDR-internal sentinel.
            return kPaGainSentinel;
    }
    // Defensive fallback — unreachable because every enumerator above is
    // handled. Kept so a casted-int Band value still returns sane data.
    return kPaGainSentinel;
}

}  // namespace

// --- defaultPaGainsForBand --------------------------------------------------
//
// Faithful port of Thetis `DefaultPAGainsForBands(HPSDRModel)`
// (clsHardwareSpecific.cs:459-751 [v2.10.3.13]) plus the mi0bot HERMESLITE
// arm (clsHardwareSpecific.cs:769-797 [v2.10.3.13-beta2]).
//
// Switch-statement arrangement preserves the upstream case-grouping — e.g.
// FIRST/HERMES/HPSDR/ORIONMKII share kHermesRow because Thetis fall-through
// groups them at clsHardwareSpecific.cs:471-474. ANAN100 / ANAN100B /
// ANAN100D / ANAN200D / ANAN8000D get separate cases despite some pairwise
// matches — Thetis enumerates them all explicitly so a future per-model
// gain edit lands cleanly.
//
// Every HPSDRModel enumerator is listed explicitly so `-Wswitch` warns
// when a new SKU is added to HpsdrModel.h without a gain row here.
float defaultPaGainsForBand(HPSDRModel model, Band band) noexcept {
    if (isTransverterBand(band)) {
        return transverterGain(model);
    }
    switch (model) {
        // FIRST/HERMES/HPSDR/ORIONMKII shared row.
        // From Thetis clsHardwareSpecific.cs:471-502 [v2.10.3.13].
        case HPSDRModel::FIRST:
        case HPSDRModel::HERMES:
        case HPSDRModel::HPSDR:
        case HPSDRModel::ORIONMKII:
            return lookupHfBand(kHermesRow, band);

        // ANAN10/ANAN10E shared row.
        // From Thetis clsHardwareSpecific.cs:504-533 [v2.10.3.13].
        case HPSDRModel::ANAN10:
        case HPSDRModel::ANAN10E:
            return lookupHfBand(kAnan10Row, band);

        // ANAN100 — separate case in Thetis switch.
        // From Thetis clsHardwareSpecific.cs:535-563 [v2.10.3.13].
        case HPSDRModel::ANAN100:
            return lookupHfBand(kAnan100Row, band);

        // ANAN100B — separate case (values match ANAN100).
        // From Thetis clsHardwareSpecific.cs:565-593 [v2.10.3.13].
        case HPSDRModel::ANAN100B:
            return lookupHfBand(kAnan100bRow, band);

        // ANAN100D — separate case.
        // From Thetis clsHardwareSpecific.cs:595-623 [v2.10.3.13].
        case HPSDRModel::ANAN100D:
            return lookupHfBand(kAnan100dRow, band);

        // ANAN200D — separate case (values match ANAN100D).
        // From Thetis clsHardwareSpecific.cs:625-653 [v2.10.3.13].
        case HPSDRModel::ANAN200D:
            return lookupHfBand(kAnan200dRow, band);

        // ANAN-8000DLE — separate case. K2GX-flagship; 80m = 50.5f is the
        // pin for issue #167's regression test.
        // From Thetis clsHardwareSpecific.cs:655-683 [v2.10.3.13].
        case HPSDRModel::ANAN8000D:
            return lookupHfBand(kAnan8000dRow, band);

        // ANAN7000D / ANAN_G2 / ANVELINAPRO3 / REDPITAYA shared row.
        // From Thetis clsHardwareSpecific.cs:698-713 [v2.10.3.15].
        // Thetis lists ANAN_G2E in this group too (//N1GP G2E added);
        // NereusSDR moves it to its own case below (see kAnanG2eRow).
        case HPSDRModel::ANAN7000D:
        case HPSDRModel::ANAN_G2:
        case HPSDRModel::ANVELINAPRO3:
        case HPSDRModel::REDPITAYA:
            return lookupHfBand(kAnan7000dRow, band);

        // ANAN_G2E — own row at piHPSDR's 53.0 dB (NereusSDR divergence).
        // Thetis case label at clsHardwareSpecific.cs:699 [v2.10.3.15].
        // Upstream tags preserved: //N1GP G2E added (clsHardwareSpecific.cs:699 [v2.10.3.15])
        case HPSDRModel::ANAN_G2E: //N1GP G2E added
            return lookupHfBand(kAnanG2eRow, band);

        // ANAN_G2_1K — separate case (values match ANAN7000D group).
        // From Thetis clsHardwareSpecific.cs:718-746 [v2.10.3.13].
        case HPSDRModel::ANAN_G2_1K:
            return lookupHfBand(kAnanG21kRow, band);

        // HERMESLITE — mi0bot fork case; HF all 100.0f sentinel + 6m at
        // 38.8f. Downstream TransmitModel::computeAudioVolume gbb >= 99.5
        // short-circuit gives the HF user a linear fallback until they
        // calibrate (matches v0.3.1 behaviour pre-hotfix).
        // From mi0bot clsHardwareSpecific.cs:769-797 [v2.10.3.13-beta2].
        case HPSDRModel::HERMESLITE:
            return lookupHfBand(kHermesliteRow, band);

        // LAST sentinel — not a real model.
        case HPSDRModel::LAST:
            return kPaGainSentinel;
    }
    // Defensive fallback — unreachable because every enumerator above is
    // handled explicitly.
    return kPaGainSentinel;
}

// --- bypassPaGainsForBand ---------------------------------------------------
//
// Returns the gain row Thetis assigns to the "Bypass" factory entry.
//
// From Thetis setup.cs:23314 [v2.10.3.13] — initPAProfiles seeds Bypass via
//   _PAProfiles.Add(_sPA_PROFILE_BYPASS,
//       new PAProfile(_sPA_PROFILE_BYPASS, HPSDRModel.FIRST, true));
// The PAProfile constructor calls ResetGainDefaultsForModel(HPSDRModel.FIRST)
// which calls DefaultPAGainsForBands(HPSDRModel.FIRST).  The clsHardwareSpecific
// switch at :471-486 [v2.10.3.13] groups
//   case HPSDRModel.FIRST:
//   case HPSDRModel.HERMES:
//   case HPSDRModel.HPSDR:
//   case HPSDRModel.ORIONMKII:
// under the same Hermes 41.x dB HF row.  So Thetis's Bypass profile is NOT
// an "all-100.0f" sentinel — it's the Hermes row.
//
// The init loop at clsHardwareSpecific.cs:463-466 [v2.10.3.13] does fill
// the gain array with 100.0f first ("max them out, these gains are PA
// attenuations, so 100 is no output power"), but the per-model switch
// then overwrites those with the actual gains.  In Thetis a residual
// 100.0f (band not handled by any switch case) means NO output power —
// the dBm kernel's `target_dbm -= 100` produces audio_volume ≈ 0.
//
// NereusSDR previously returned kPaGainSentinel (100.0f) here and combined
// with a NereusSDR-original `gbb >= 99.5 → linear identity sliderWatts/100`
// short-circuit in TransmitModel::computeAudioVolume.  That short-circuit
// inverted the Thetis semantic ("100 = no output") into "100 = full output"
// and made any user picking the Bypass profile emit wire byte 255 at
// slider 100.  That short-circuit is being removed concurrently
// (TransmitModel.cpp), and this function now returns the Thetis-faithful
// Hermes row by delegating to defaultPaGainsForBand(HPSDRModel::FIRST, band).
float bypassPaGainsForBand(Band band) noexcept {
    return defaultPaGainsForBand(HPSDRModel::FIRST, band);
}

}  // namespace NereusSDR
