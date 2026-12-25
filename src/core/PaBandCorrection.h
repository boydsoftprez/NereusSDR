// =================================================================
// src/core/PaBandCorrection.h  (NereusSDR)
// =================================================================
//
// Ported from Yurij EU2AV's OpenHPSDR-Thetis-Enhanced, a fork of Thetis
// (github.com/eu2av/OpenHPSDR-Thetis-Enhanced @567a7ecd8):
//   Project Files/Source/Console/console.cs (PABandCalMult, 25097-25107;
//     its use in the reflected and forward watts, 25084 and 25164)
//   Project Files/Source/Console/setup.cs (GetPABandCalMult and
//     GetPABandCalControl, 23542-23571; the boxes' range in InitDetCalTab,
//     23573 on; ApplyDetCalDefaults, 23680-23697)
// Original licence from both files is included below, verbatim.
//
// The watt meter's correction for each band: watts = volts^2 / bridge_volt
// * k, the same k for forward and reflected power, so SWR does not change.
// CalibrationController holds the operator's values; RadioModel applies k.
//
// What differs from upstream: only the Anvelina PRO III starts with values
// other than 1.00 (upstream gives the ANAN-7000DLE the same ones).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Ported in C++20/Qt6 for NereusSDR by J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code. The method, the
//                 range and the Anvelina PRO III values are Yurij EU2AV's.
// =================================================================

// --- From console.cs ---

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
// ApacheLabs G2E support added throughout Thetis in various files, all changes marked  //N1GP G2E added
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
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Final modifictions by MW0LGE Richard Samphire - 19th April 2026
// Nothing further added by him after this date, and his repo is now in archive https://github.com/ramdor/Thetis
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12

// --- From setup.cs ---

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

// Yurij_eu2av: Q-factor EQ/CFCOMP call site updates

#pragma once

#include "core/HpsdrModel.h"
#include "models/Band.h"

namespace NereusSDR::PaBandCorrection {

// From OpenHPSDR-Thetis-Enhanced setup.cs:23573 [@567a7ecd8] InitDetCalTab:
//   DecimalPlaces 2, Increment 0.01, Minimum 0.50, Maximum 2.00, Value 1.00
inline constexpr double kMinimum = 0.50;
inline constexpr double kMaximum = 2.00;
inline constexpr double kStep = 0.01;
inline constexpr int kDecimals = 2;
inline constexpr double kNone = 1.00;

// 160 m to 6 m, the bands GetPABandCalControl has a box for.
inline constexpr int kBandCount = static_cast<int>(Band::Band6m) + 1;
static_assert(static_cast<int>(Band::Band160m) == 0 && kBandCount == 11);

constexpr bool hasBand(Band band) noexcept
{
    return static_cast<int>(band) >= 0 && static_cast<int>(band) < kBandCount;
}

// From OpenHPSDR-Thetis-Enhanced console.cs:25097-25102 [@567a7ecd8]
// PABandCalMult:
        // Yurij-eu2av - 2026-07-02: Per-band power-detector calibration multiplier.
        // Compensates the frequency-dependent inaccuracy of the tandem-match coupler
        // (FWD/REV read low on low bands because the detector voltage differs).
        // Applied identically to FWD and REV so SWR (= sqrt(Rev/Fwd)) is unaffected.
        // k = 1.0 -> no correction (default, zero behavioural change). k > 1 increases
        // the reading (use when the meter under-reads), k < 1 decreases it.
// NereusSDR note: the detector reads high on the low bands, as the defaults
// below and their own comment say.

// The value a radio starts with.
// From OpenHPSDR-Thetis-Enhanced setup.cs:23680-23697 [@567a7ecd8]
// ApplyDetCalDefaults:
        // Yurij-eu2av - 2026-07-03: Apply per-model detector-calibration defaults.
constexpr double startingValue(HPSDRModel model, Band band) noexcept
{
    if (model == HPSDRModel::ANVELINAPRO3) {
        // Empirically calibrated vs external wattmeter into a dummy load
        // (2026-07-02). The tandem-match coupler reads ~9/8/4% high on
        // 160/80/40m; these multipliers correct it.
        switch (band) {
        case Band::Band160m: return 0.91;
        case Band::Band80m:  return 0.92;
        case Band::Band40m:  return 0.96;
        // 60/30/20/17/15/12/10/6m stay at 1.00 (default, already set)
        default: break;
        }
    }
    return kNone;
}

} // namespace NereusSDR::PaBandCorrection
