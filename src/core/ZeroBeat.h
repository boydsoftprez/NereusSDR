// =================================================================
// src/core/ZeroBeat.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis [v2.10.3.15]:
//   Project Files/Source/Console/console.cs
//     btnZeroBeat_Click (36095-36182),
//     FindPeakFreqInPassband (36184-36258)
//
// Original licence from the Thetis source file is included below,
// verbatim, with // --- From [filename] --- marker per
// CLAUDE.md "Byte-for-byte headers and multi-file attribution".
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-07 - Reimplemented in C++20/Qt6 for NereusSDR by Simo
//                (IU3QEZ), with AI-assisted transformation via Anthropic
//                Claude Code. Zero beat's peak search and per-mode target
//                as pure functions, shared by the zero beat action and by
//                LevelCalibrationRun. Differences from Thetis:
//                - The filter origin is the slice's demodulated RF
//                  (dial + RIT + DIG shift + CW shift). Thetis puts RIT and
//                  the CW pitch in the DDC (console.cs:31773-31838), so its
//                  FFT centre is that origin; NereusSDR keeps the DDC fixed
//                  and puts them in the WDSP shift, so the caller passes
//                  the origin and its bin is computed here.
//                - A failed search is std::nullopt. Thetis returns -1,
//                  which is also a valid peak 1 Hz below the origin.
//                - The DIG targets are Thetis's default click-tune offsets
//                  (console.cs:14658, 14693); NereusSDR has no setting for
//                  them and its DIG filter presets use the same values.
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


#pragma once

#include "core/NereusCoreExport.h"
#include "core/WdspTypes.h"

#include <QVector>

#include <optional>

namespace NereusSDR::ZeroBeat {

// From Thetis console.cs:14658 [v2.10.3.15]
//   private int digu_click_tune_offset = 1500;
constexpr int kDiguClickTuneOffsetHz = 1500;
// From Thetis console.cs:14693 [v2.10.3.15]
//   private int digl_click_tune_offset = 2210;
constexpr int kDiglClickTuneOffsetHz = 2210;

// The bin of the filter origin in an FFT-shifted frame whose bin
// fftSize / 2 is centreHz. The origin is the RF frequency at which the
// slice's filter offset 0 sits (SliceModel::demodulatedRxFrequency()).
NEREUS_CORE_EXPORT int zeroBucket(int fftSize, double originHz, double centreHz,
                                  double hzPerBucket);

// FindPeakFreqInPassband: the offset in Hz from the origin of the strongest
// bin between filterLowHz and filterHighHz. binsLinear is |X|^2 per bin,
// FFT-shifted. std::nullopt when the passband falls outside the frame
// or contains no finite positive power.
NEREUS_CORE_EXPORT std::optional<int> findPeakHz(const QVector<float>& binsLinear,
                                                 double hzPerBucket, int zeroBucket,
                                                 int filterLowHz, int filterHighHz);

// btnZeroBeat_Click's mode table: how far to move the dial (or RIT) so the
// peak lands on the mode's target. 0 for modes Thetis has no case for.
NEREUS_CORE_EXPORT int deltaHz(DSPMode mode, int peakHz, int cwPitchHz,
                               int filterLowHz, int filterHighHz);

} // namespace NereusSDR::ZeroBeat
