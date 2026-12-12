// =================================================================
// src/core/ZeroBeat.cpp  (NereusSDR)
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
//   2026-12-12 - J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//                Require finite positive power before reporting a peak.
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


#include "core/ZeroBeat.h"

#include <cmath>

namespace NereusSDR::ZeroBeat {

// From Thetis console.cs:36193-36202 [v2.10.3.15]
//   double hz_per_bucket = sample_rate_rx1 / (double)specRX.GetSpecRX(0).FFTSize;
//   int zero_hz_bucket = specRX.GetSpecRX(0).FFTSize / 2;
//   if (_click_tune_display) //MW0LGE_21d
//   {
//       // need to calc zero hz bucket point for freq as it wont be in the middle of FFT as above
//       double dBucketOffset = ((VFOAFreq - CentreFrequency) * 1e6) / hz_per_bucket;
//       zero_hz_bucket += (int)dBucketOffset;
//   }
// NereusSDR always takes the click-tune branch, with the filter origin in
// place of VFOAFreq: see the header.
int zeroBucket(int fftSize, double originHz, double centreHz, double hzPerBucket)
{
    int zeroHzBucket = fftSize / 2;
    // need to calc zero hz bucket point for freq as it wont be in the middle of FFT as above  [original inline comment from console.cs:36199]
    const double dBucketOffset = (originHz - centreHz) / hzPerBucket;
    zeroHzBucket += int(dBucketOffset);
    return zeroHzBucket;
}

// From Thetis console.cs:36184-36258 [v2.10.3.15]: FindPeakFreqInPassband.
// The snapshot (36213-36234) is the caller's frame:
// //[2.10.2.3]MW0LGE timeout version used, with 10 times frame rate to give some additional time  [original inline comment from console.cs:36231]
// Thetis's dbm[] and
// min_val (36215, 36239, 36249-36254) are computed and never read, so they
// are not ported.
std::optional<int> findPeakHz(const QVector<float>& binsLinear, double hzPerBucket,
                              int zeroHzBucket, int filterLowHz, int filterHighHz)
{
    const int fftSize = int(binsLinear.size());
    if (fftSize == 0 || hzPerBucket <= 0.0) {
        return std::nullopt;  // if (flag == 0) return -1;
    }

    // convert hz to buckets in the averaging data  [original inline comment from console.cs:36189]
    const int loBucket = int(filterLowHz / hzPerBucket) + zeroHzBucket;
    const int hiBucket = int(filterHighHz / hzPerBucket) + zeroHzBucket;

    //MW0LGE_21d belts and braces
    if (loBucket < 0 || hiBucket > fftSize - 1) {
        return std::nullopt;
    }

    //~~~~
    // A silent or invalid passband has no carrier to tune to. Defaulting
    // to its first bin (or FFT bin zero for all NaNs) would move the dial.
    double maxVal = 0.0;
    int maxBucket = -1;
    for (int i = loBucket; i <= hiBucket; ++i) {
        const double magSqr = binsLinear[i];
        if (std::isfinite(magSqr) && magSqr > maxVal) {
            maxBucket = i;
            maxVal = magSqr;
        }
    }

    if (maxBucket < 0) {
        return std::nullopt;
    }

    // From Thetis console.cs:36257 [v2.10.3.15]
    //   int peak_hz = (int)((max_bucket - zero_hz_bucket) * hz_per_bucket);
    return int((maxBucket - zeroHzBucket) * hzPerBucket);
}

// From Thetis console.cs:36095-36172 [v2.10.3.15]: btnZeroBeat_Click up to
// the switch's end. The PowerOn check, the search and the VFO/RIT write
// (36097-36103, 36174-36182) belong to the caller.
// The comment just above btnZeroBeat_Click in Thetis belongs to the XIT
// MIDI handler, kept for attribution: //-W2PA Prevent the lowest LED from
// going out completely.  [original inline comment from console.cs:36090]
// return; // find peak croaked - bail  [original inline comment from console.cs:36102]
// // Debug.WriteLine("peak: " + peak_hz);  [original inline comment from console.cs:36104]
int deltaHz(DSPMode mode, int peakHz, int cwPitchHz, int filterLowHz, int filterHighHz)
{
    int delta = 0;

    // if we're in CW mode, zero beat to CWPitch, provided it is in the passband
    switch (mode) {
    case DSPMode::CWL:
    case DSPMode::CWU:
    case DSPMode::USB:
    case DSPMode::LSB: {
        int localPitch = cwPitchHz;
        if (mode == DSPMode::CWL || mode == DSPMode::LSB) {
            localPitch = -localPitch;
        }
        // is cwoffset in passband?
        if (localPitch >= filterLowHz &&
            localPitch <= filterHighHz) {
            delta = peakHz - localPitch;
            // Debug.WriteLine("delta(cw): " + delta_hz);
        } else {
            // if we get here and delta_hz is still 0, the current
            // CW pitch is not within the passband.
            // Put strongest peak @ center of passband
            const int centerHz = (filterHighHz + filterLowHz) / 2;
            delta = peakHz - centerHz;
        }
        break;
    }
    // From Thetis console.cs:36135-36150 [v2.10.3.15]
    case DSPMode::DIGL: {
        const int localPitch = -kDiglClickTuneOffsetHz;
        if (localPitch >= filterLowHz &&
            localPitch <= filterHighHz) {
            delta = peakHz - localPitch;
        } else {
            // if we get here and delta_hz is still 0, the current
            // pitch is not within the passband.
            // Put strongest peak @ center of passband
            const int centerHz = (filterHighHz + filterLowHz) / 2;
            delta = peakHz - centerHz;
        }
        break;
    }
    // From Thetis console.cs:36151-36166 [v2.10.3.15]
    case DSPMode::DIGU: {
        const int localPitch = kDiguClickTuneOffsetHz;
        if (localPitch >= filterLowHz &&
            localPitch <= filterHighHz) {
            delta = peakHz - localPitch;
        } else {
            // if we get here and delta_hz is still 0, the current
            // pitch is not within the passband.
            // Put strongest peak @ center of passband
            const int centerHz = (filterHighHz + filterLowHz) / 2;
            delta = peakHz - centerHz;
        }
        break;
    }
    // From Thetis console.cs:36167-36171 [v2.10.3.15]
    case DSPMode::AM:
    case DSPMode::SAM:
    case DSPMode::FM:
        delta = peakHz;
        break;
    default:
        break;
    }
    return delta;
}

} // namespace NereusSDR::ZeroBeat
