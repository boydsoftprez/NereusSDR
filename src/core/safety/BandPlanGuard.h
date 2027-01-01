// 2026-09-27: shared TX filter geometry and validated band-edge admission.
// J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// =================================================================
// src/core/safety/BandPlanGuard.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis [v2.10.3.13 @501e3f5]:
//   Project Files/Source/Console/console.cs
//   Project Files/Source/Console/clsBandStackManager.cs
//   Project Files/Source/Console/setup.designer.cs
//
// Original licences from each Thetis source file are included below,
// verbatim, separated by // --- From [filename] --- markers per
// CLAUDE.md "Byte-for-byte headers and multi-file attribution".
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27: checkBandEdges, the band edge half of checkMoxAllowed, for a
//                change on the air. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-04-25 — Ported to C++20/Qt6 for NereusSDR by J.J. Boyd
//                (KG4VCF), with AI-assisted transformation via
//                Anthropic Claude Code.
//   2026-09-24: Receiver and transmit gaps plan, Task 7 follow-up, by
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                Code: MoxCheckResult::notQueued (R-R3-36).
//                NereusSDR-original.
//   2026-09-25: iPhone app plan Task 34 (R-IOS-13), by J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code:
//                MoxCheckResult::refusalCode. NereusSDR-original.
//   2026-09-27: Updated the TX gate range documentation and region
//                selection for Thetis v2.10.3.15 @3759d096 with AI
//                assistance via OpenAI Codex.
//   2026-10-26: CW transmit, CWL and CWU allowed for TX. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): checkMoxAllowed takes the
//                transmit slice's transverter range. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-12-22: checkBandEdges, the band edge half of checkMoxAllowed, for a
//                change on the air. J.J. Boyd (KG4VCF), AI-assisted via
//                Claude Code.
//   2026-12-22: checkMoxAllowed never allows a carrier above 61.44 MHz off
//                a transverter. J.J. Boyd (KG4VCF), AI-assisted via Claude
//                Code.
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

// --- From clsBandStackManager.cs ---
/*  clsBandStackManager.cs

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

// --- From setup.designer.cs ---
// (Auto-generated Visual Studio designer file; no upstream copyright header present.
//  Cite stamp v2.10.3.13 @501e3f5 traces back to that designer file in the Thetis repo.
//  The comboFRSRegion 24-region list (Region enum below) is sourced from
//  setup.designer.cs:8084-8108 [v2.10.3.13].)

#pragma once

#include <cstdint>
#include <optional>
#include <utility>
#include <QByteArray>
#include <QString>
#include "models/Band.h"
#include "core/WdspTypes.h"

namespace NereusSDR::safety {

/// IARU + per-country region selector.
/// 24 entries match Thetis comboFRSRegion
/// (setup.designer.cs:8084-8108 [v2.10.3.13]).
enum class Region : std::uint8_t {
    Australia,
    Europe,
    India,
    Italy,
    Israel,
    Japan,
    Spain,
    UnitedKingdom,
    UnitedStates,
    Norway,
    Denmark,
    Sweden,
    Latvia,
    Slovakia,
    Bulgaria,
    Greece,
    Hungary,
    Netherlands,
    France,
    Russia,
    Region1,
    Region2,
    Region3,
    Germany,
};

/// TX band-plan guard. Compiled C++ constexpr tables. Ports:
///   clsBandStackManager.cs:1063-1083 (IsOKToTX)
///   console.cs:6770-6816 (CheckValidTXFreq + checkValidTXFreq_local)
///   console.cs:2643-2669 (Init60mChannels)
///   console.cs:29401-29432 (_preventTXonDifferentBandToRXband + US 60m mode restriction)
/// All from Thetis [v2.10.3.13].
///
/// Pure data + pure functions. No Qt parent or signals. RadioModel calls
/// these predicates before setting TX.
class BandPlanGuard
{
public:
    /// Returns true iff transmitting at \p freqHz in \p mode is allowed
    /// for \p region. Honors 60m channelization, US 60m mode restriction,
    /// and per-region band edges. \p extended=true bypasses all guards
    /// (matches chkExtended — console.cs:6772 [v2.10.3.13]).
    bool isValidTxFreq(Region region, std::int64_t freqHz,
                       DSPMode mode, bool extended) const noexcept;

    /// Thetis CheckValidTXFreq: signed filter offsets must both be in range;
    /// TUNE ignores the filter and CW checks the carrier alone.
    bool isValidTxPassband(Region region, std::int64_t freqHz, DSPMode mode,
                           int filterLowHz, int filterHighHz, bool extended,
                           bool ignoreFilter = false) const noexcept;

    /// Returns true iff TX-band == RX-band, OR \p preventDifferentBand
    /// is false. Mirrors the _preventTXonDifferentBandToRXband check at
    /// Thetis console.cs:29451-29465 [v2.10.3.15] //MW0LGE [2.9.0.7].
    /// Thetis compares the split TX band with the RX band; NereusSDR passes
    /// the band of the device's active slice as \p rxBand when the
    /// transmitting slice is not it, else the TX band.
    bool isValidTxBand(Band rxBand, Band txBand,
                       bool preventDifferentBand) const noexcept;

    // -----------------------------------------------------------------------
    // 3M-1b SSB-mode allow-list (NereusSDR-native, no Thetis port cite needed)
    // -----------------------------------------------------------------------

    /// Returns true if \p mode is allowed to TX in the current 3M-1b scope.
    /// Allowed:  LSB, USB, DIGL, DIGU (SSB voice family), RADE_U/RADE_L,
    ///           AM, SAM, DSB (WDSP ammod stage), CWL, CWU (CW transmit,
    ///           R-CW-05; the carrier alone is checked).
    /// Rejected: FM/DRM (→ Phase 3M-3b pre-emphasis), SPEC (never a TX mode).
    bool isModeAllowedForTx(DSPMode mode) const noexcept;

    /// Composite MOX-allowed check: mode check (above) + existing
    /// isValidTxFreq + isValidTxBand checks.
    /// Returns a {ok, reason} struct suitable for tooltip / status-bar display.
    /// Mode check runs first (cheaper and more user-facing), then the
    /// different-band check, then the US 60 m mode check and the band edges,
    /// in Thetis's order.
    /// A carrier above 61.44 MHz (2 m) is refused whatever \p extended says.
    /// With \p transverterRangeMhz (its begin and end, both inside) the
    /// frequency is the one on the air through a transverter: that range
    /// replaces the region's bands, and \p extended does not widen it.
    /// \p transverterName is the operator's name for it.
    /// Without one, a carrier above 61.44 MHz (2 m) is refused whatever
    /// \p extended says.
    struct MoxCheckResult {
        bool    ok;
        QString reason; ///< empty when ok==true
        /// R-R3-36: a refusal that is never queued. A source still held
        /// after it is not tried again until its level drops and it is
        /// pressed again. Set only by the microphone-ready refusal; the
        /// band-plan and interlock refusals keep Thetis's retry on every
        /// PollPTT pass. NereusSDR-native.
        bool    notQueued{false};
        /// iPhone app plan Task 34 (R-IOS-13): the TxRefusal code this
        /// refusal carries (TxRefusal.h). Empty means a band-plan refusal;
        /// RadioModel's check names micNotReady and stationReceiveOnly.
        QByteArray refusalCode{};
    };

    MoxCheckResult checkMoxAllowed(Region region, std::int64_t freqHz,
                                   DSPMode mode, Band rxBand, Band txBand,
                                   bool preventDifferentBand,
                                   bool extended, int filterLowHz = 0,
                                   int filterHighHz = 0, bool ignoreFilter = false,
                                   std::optional<std::pair<double, double>> transverterRangeMhz
                                       = std::nullopt,
                                   const QString& transverterName = {}) const noexcept;

    /// checkMoxAllowed's transverter range alone, for a change on the air.
    MoxCheckResult checkTransverterRange(std::int64_t freqHz, DSPMode mode, int filterLowHz,
                                         int filterHighHz, bool ignoreFilter,
                                         std::pair<double, double> rangeMhz,
                                         const QString& transverterName) const noexcept;

    /// checkMoxAllowed's band plan off a transverter alone (the 61.44 MHz
    /// limit, the US 60 m rules and the band edges), for a change on the air.
    MoxCheckResult checkBandEdges(Region region, std::int64_t freqHz, DSPMode mode, Band txBand,
                                  bool extended, int filterLowHz, int filterHighHz,
                                  bool ignoreFilter) const noexcept;
};

} // namespace NereusSDR::safety
