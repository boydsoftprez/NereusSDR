// =================================================================
// src/core/BoardCapabilities.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/clsHardwareSpecific.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/setup.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/console.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/HPSDR/specHPSDR.cs, original licence from Thetis source is included below
//   Project Files/Source/ChannelMaster/network.h, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22 - Transverters (VHF0-VHF13): receives2m. J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-11-06 - ddcIndexLimit: the reported count limits which DDCs a
//                 gateware 2-ADC board has. J.J. Boyd (KG4VCF), with
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-11-02 - Issue #734: declare active-protocol PureSignal peak selection.
//                 J.J. Boyd (KG4VCF), with OpenAI Codex assistance.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-09-25 - Receiver and transmit gaps plan, Task 5: sampleRatesFor,
//                 maxSampleRateFor and widebandAdcsFor, per board row and
//                 protocol, by J.J. Boyd (KG4VCF), with AI-assisted
//                 transformation via Anthropic Claude Code.
//   2026-09-29 - Level Cal: the Alex receive attenuator (Thetis SetAlexAtten,
//                netInterface.c:421-432 [v2.10.3.15]) on the wire, and the step
//                attenuator range above 31 dB on Alex boards (value + 2,
//                console.cs:11044-11056 [v2.10.3.15]). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-09-30 — Radio codec lane: radioMicNeedsAddOn (HL2) and
//                 radioMicSelectable(). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================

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

//
// WORK IN PROGRESS
//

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

/*
*
* Copyright (C) 2010-2018  Doug Wigley 
* 
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation; either version 2 of the License, or
* (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software
* Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
*/

/*  network.h

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2015-2020 Doug Wigley, W5WC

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

*/

// --- From clsHardwareSpecific.cs [v2.10.3.15] ---
/*  clsHardwareSpecific.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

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

#pragma once

#include "HpsdrModel.h"
#include "RadioDiscovery.h"  // for ProtocolVersion
#include <QList>
#include <QString>
#include <array>
#include <span>
#include <vector>

namespace NereusSDR {

// Saturn BPF1 band edges — per-band start/end frequency in MHz.
// When populated by user via Phase B Task 8 Alex-1 Filters page, the
// per-MAC AppSettings copy is the source of truth; BoardCapsTable::forBoard
// returns an empty list as the default. P2RadioConnection populates
// CodecContext.p2SaturnBpfHpfBits from this list when computing freq→bits
// for ANAN-G2 / G2-1K boards.
struct SaturnBpf1Edge {
    double startMhz{0.0};
    double endMhz{0.0};
};

struct BoardCapabilities {
    // Default-init to Unknown so PureSignal::m_caps (default-constructed
    // BoardCapabilities) doesn't read uninitialized memory in the HL2
    // clamp branch added by PR #212 codex-fix B.  Production code always
    // overwrites this via applyBoardCapabilities() before the auto-att
    // path runs; the default protects against test fixtures that skip
    // the apply-caps call.
    HPSDRHW         board{HPSDRHW::Unknown};
    ProtocolVersion protocol;

    int  adcCount;

    // Phase 3F: how many RX preselector filter chains this board actually
    // drives. A chain is one independently addressable RX filter bank plus
    // the ADC behind it, and it is the unit the two Alex words address
    // (Alex0 / prbpfilter for chain 0, Alex1 / prbpfilter2 for chain 1).
    // Design doc 2026-05-26-phase3f-multi-pan-multi-slice-design.md §16.1.1-2.
    //
    // THIS IS NOT adcCount, and it is not hasAlex2. Thetis drives a second
    // chain for exactly one model list:
    //   From Thetis console.cs:15435-15443 [v2.10.3.15] UpdateRX2DDSFreq:
    //[2.10.3.13]MW0LGE
    //     if (HardwareSpecific.Model == HPSDRModel.ORIONMKII ||
    //         HardwareSpecific.Model == HPSDRModel.ANAN7000D ||
    //         HardwareSpecific.Model == HPSDRModel.ANAN8000D ||
    //         HardwareSpecific.Model == HPSDRModel.ANAN_G2 ||
    //         HardwareSpecific.Model == HPSDRModel.ANAN_G2_1K ||
    //         HardwareSpecific.Model == HPSDRModel.ANVELINAPRO3 ||
    //         HardwareSpecific.Model == HPSDRModel.REDPITAYA) //DH1KLM
    //     {
    //         setAlex2HPF(rx2_dds_freq_mhz);
    //     }
    // Resolving those seven models through clsHardwareSpecific.cs:86-190
    // [v2.10.3.15] gives exactly HPSDRHW.OrionMKII and HPSDRHW.Saturn, and
    // every model under those two HW values is in the list, so the count is
    // expressible per board row.
    //
    // adcCount does NOT predict it. ANAN-100D (Angelia) and ANAN-200D (Orion)
    // are both NetworkIO.SetRxADC(2) at clsHardwareSpecific.cs:123 and :137
    // [v2.10.3.15] yet neither is in the setAlex2HPF list: two ADCs, one
    // driven filter chain. hasAlex2 does not predict it either, being true on
    // our HermesC10 row (SetMKIIBPF(1), a different upstream concept) for a
    // 1-ADC board that upstream never hands a second filter word.
    //
    // Load-bearing since the antenna-driven ADC routing started reaching the
    // wire: without this gate a slice on an RX-only antenna would have a
    // chain-1 filter word composed for a chain the board does not have.
    int  rxFilterChainCount {1};

    // Does RX2 have its own front end, so that it never shares the Alex
    // low-pass with RX1?
    //
    // Only one thing reads it, and it is the receive-side low-pass selection:
    //   From Thetis console.cs:15487-15498 UpdateAlexTXFilter [v2.10.3.15]
    //     if (!_rx2_preamp_present && chkRX2.Checked)
    //     {
    //         if (rx1_dds_freq_mhz > rx2_dds_freq_mhz) setAlexLPF(rx1_dds_freq_mhz, false);
    //         else setAlexLPF(rx2_dds_freq_mhz, false);
    //     }
    //     else setAlexLPF(rx1_dds_freq_mhz, false);
    // false -> the two receivers share the filter, so the HIGHER frequency
    // picks it. true -> RX1 decides alone, however RX2 is tuned.
    //
    // Per-model, verbatim from the upstream switch:
    //   From Thetis console.cs:14783-14857 SetupForHPSDRModel [v2.10.3.15]
    // Upstream inline attribution preserved verbatim, every tag in that
    // range:
    //   case HPSDRModel.ANAN_G2E: //N1GP G2E added
    //   case HPSDRModel.ANAN_G2_1K:                          // G8NJJ: likely to need further changes for PA
    //   case HPSDRModel.REDPITAYA: //DH1KLM
    //   RX2PreampPresent = _rx2_preamp_present; //[2.10.3.11]MW0LGE we were setting the member var above, but this was not actually having any effect/update
    //     HERMES, ANAN10, ANAN10E, ANAN100, ANAN100B, ANAN_G2E  -> false
    //     ANAN100D, ANAN200D, ORIONMKII, ANAN7000D, ANAN8000D,
    //     ANAN_G2, ANAN_G2_1K, ANVELINAPRO3, REDPITAYA          -> true
    //
    // HERMESLITE is absent from that switch, so it keeps the field
    // initializer and is false:
    //   From Thetis console.cs:15068 [v2.10.3.15]
    //     private bool _rx2_preamp_present = false;
    //
    // adcCount does NOT predict it, and neither does rxFilterChainCount:
    // ANAN-100D and ANAN-200D are true here while carrying one driven filter
    // chain, and the ANAN-G2E is false while being a 1-ADC board.
    bool rx2PreampPresent {false};

    int  maxReceivers;

    // Phase 3F: user-facing slice cap, distinct from maxReceivers (= total DDC count).
    // For 2-ADC boards this is typically maxReceivers - 2 (DDC0/1 reserved for PS + diversity).
    // For 1-ADC boards this often equals maxReceivers, except HL2 and the ANAN-G2E,
    // where maxSlices (5) exceeds maxReceivers (4): slices sharing a DDC cost
    // nothing, so both are capped by the project ceiling instead.
    // See docs/architecture/2026-05-26-phase3f-multi-pan-multi-slice-design.md §2.
    //
    // ── This is a POLICY ceiling, not a hardware limit ──────────────────────
    //
    // "How many receivers does this board have" has five different answers, and
    // every one of them is real. From the FPGA gateware for an Orion-class board
    // (../n1gp-Anvelina_PROIII/Orion.v [@8e86a61], GPLv3 — cited for facts only,
    // see CLAUDE.md "Gateware citations"):
    //
    //   14  fabric capacity            Orion.v:956  "can fit up to 14 RXs"
    //   10  bootloader 2 MB file cap   Orion.v:957  ".rbf is over that when > 10"
    //    8  what this build ships      Orion.v:958  "localparam NR = 8"
    //    8 @ 192k / 2 @ 1536k          Orion.v:632  link-budget limit, N1GP's notes
    //    5  what Thetis asks for       console.cs UpdateDDCs nddc
    //
    // The values in this table are currently the last row — Thetis's client
    // policy — inherited wholesale because until 2026-07-25 every citation here
    // pointed at Thetis client code and none at hardware.
    //
    // Two consequences worth keeping in mind before trusting these numbers:
    //
    //   1. NR is a compile-time Verilog constant that CHANGES BETWEEN FIRMWARE
    //      RELEASES — shipped as 2, 4, 7 and 8 at different times on the same
    //      board. So no static per-board integer can be correct for every
    //      firmware a user might be running. The durable fix is to cap by what
    //      the radio actually answers (a DDC that never delivers packets is
    //      absent) rather than by a compiled-in table.
    //   2. The usable count is RATE-DEPENDENT, because aggregate I/Q throughput
    //      is link-bound (P2 I/Q is 24-bit I+Q = 6 bytes/sample). Eight
    //      receivers at 192 kHz and two at 1536 kHz are the same hardware.
    //      A single integer cannot express that.
    //
    // Deliberate decision 2026-07-25: hold the ceiling at 5 and get Phase 3F
    // working there first, then revisit raising it toward NR once multi-slice is
    // proven on a bench. Do NOT raise these values without either gateware
    // evidence for the specific SKU or a probe against real hardware.
    int  maxSlices {0};

    // Phase 3F Sub-Epic I: DDCs available for operator slices, after the
    // per-SKU PureSignal / diversity reservations. On 2-ADC P2 boards
    // DDC0+DDC1 are reserved as a synced pair, so user DDCs are DDC2-6.
    // The per-board codec's stream-to-DDC table must agree (for example
    // P2CodecSaturn::kStreamToDdc = {2,3,4,5,6}, and P2CodecHermes putting
    // stream 0 on DDC0 for the 1-ADC family).
    //
    // Design doc §2 "Resolved values per SKU" has been treated as the authority
    // here, but note that the design doc is itself derived from Thetis, so it
    // carries Thetis's client policy rather than hardware truth — the same
    // caveat as maxSlices above. Where a SKU's value is contested, gateware or a
    // hardware probe outranks both the design doc and Thetis.
    //
    // This is a distinct axis from maxSlices: several slices can share one
    // DDC when their frequencies fall inside its window, so maxSlices can
    // legitimately exceed userDdcCount.
    int  userDdcCount {0};

    // Phase 3F: number of ADCs that support the wideband (real-sample) stream
    // when the board runs Protocol 2. Read it through
    // BoardCapsTable::widebandAdcsFor, which gives 0 on Protocol 1 for every
    // row (plan Task 5). P1-only rows keep 0 here as well.
    int  widebandAdcs {0};

    // Every rate the board reaches on any protocol it runs (zero-padded).
    // What it offers on the protocol in use is BoardCapsTable::sampleRatesFor
    // and maxSampleRateFor (plan Task 5); maxSampleRate is the row's top.
    std::array<int, 6> sampleRates;  // zero-pad unused slots; up to 6 for P2 boards
    int  maxSampleRate;

    struct Atten {
        int minDb;
        int maxDb;
        int stepDb;
        bool present;
        // Phase 3P-A Task 11: per-board wire-byte encoding parameters.
        // From spec §6.3.2 (HL2 vs Standard) and §6.3.3 (RedPitaya gate).
        // Standard (ramdor [@501e3f5]): 5-bit mask 0x1F, enable bit 0x20.
        // HL2 (mi0bot [@c26a8a4]):      6-bit mask 0x3F, enable bit 0x40, MOX branch.
        quint8 mask;           // 0x1F (5-bit std) or 0x3F (6-bit HL2)
        quint8 enableBit;      // 0x20 (std) or 0x40 (HL2)
        bool   moxBranchesAtt; // true → send txStepAttn under MOX (HL2 only)
    } attenuator;

    struct Preamp {
        bool present;
        bool hasBypassAndPreamp;
    } preamp;

    int  ocOutputCount;
    bool hasAlexFilters;
    bool hasAlexTxRouting;
    int  xvtrJackCount;
    int  antennaInputCount;

    // The radio receives 144 to 148 MHz itself, so a transverter's IF may be
    // on 2 m. True only for a board with a source that says so. None has one
    // yet, so every row is false. Checked 2026-12-22:
    //   - Thetis and mi0bot-Thetis allow 2 m on any model by an operator's
    //     setting, never by board: MaxFreq is 61.44 MHz unless changed.
    //     From Thetis console.cs:15552, setup.cs:14070-14072 [v2.10.3.15]
    //   - No text or source in n1gp-Anvelina_PROIII [@8e86a61] or
    //     TAPR-OpenHPSDR-Firmware [@e7c6584] was found to name a board that
    //     receives 2 m, and the ANAN-7000DLE guides Thetis carries
    //     (Documentation/Radio) give 9 kHz to 60 MHz.
    // The transverter bench check on a 7000DLE decides that board's row.
    bool receives2m {false};

    // Antenna extensions (Phase 3P-I-a)
    // hasAlex2:           P2 second BPF bank (OrionMKII + Saturn family).
    //                     Gates Setup → Antenna → Alex-2 Filters sub-tab.
    //                     Source: setup.cs:6228 [v2.10.3.13 @501e3f5]
    //                     Upstream inline attribution preserved verbatim:
    //                       setup.cs:6223  HardwareSpecific.Model == HPSDRModel.REDPITAYA)//DH1KLM
    //                       setup.cs:6228  HardwareSpecific.Model == HPSDRModel.REDPITAYA))//DH1KLM
    // hasRxBypassRelay:   Physical RxOut relay present on the Alex board.
    //                     Source: HPSDR/Alex.cs:377 UpdateAlexAntSelection,
    //                     "rx_out" param. False on HL2/Atlas (no Alex).
    //                     Upstream inline attribution preserved verbatim:
    //                       HPSDR/Alex.cs:377  // G8NJJ support for external Aries ATU on antenna port 1
    // rxOnlyAntennaCount: Number of RX-only inputs (RX1/RX2/XVTR). 0 on
    //                     HL2/Atlas; 3 on Alex boards.
    //                     Source: HPSDR/Alex.cs:59 RxOnlyAnt[12] enum (1=rx1,2=rx2,3=xv).
    bool hasAlex2            {false};
    bool hasRxBypassRelay    {false};
    int  rxOnlyAntennaCount  {0};

    // Phase 3M-0 Task 1: SKU-level safety flags (NereusSDR-original).
    //
    // isRxOnlySku: True iff this SKU ships without TX hardware (Hermes Lite 2
    //   RX-only kits, etc.). Thetis treats RX-only purely as a user toggle
    //   (chkGeneralRXOnly, console.cs:15283-15307 [v2.10.3.13]); we add this
    //   so SKUs without TX drivers are hard-blocked regardless of user settings.
    bool isRxOnlySku     {false};

    // canDriveGanymede: True iff this SKU is the Andromeda-console family that
    //   connects to a Ganymede 500W PA (Andromeda.cs:914-920 [v2.10.3.13]).
    bool canDriveGanymede {false};

    bool hasPureSignal;

    // Phase 3M-4 Task 1: PureSignal hardware-default peak (per-protocol).
    //
    // From Thetis clsHardwareSpecific.cs:285-310 PSDefaultPeak [v2.10.3.13]:
    //   P1 (USB protocol, all boards):  return 0.4072
    //   P2 (UDP protocol, default):     return 0.2899
    //   P2 HPSDRHW.Saturn:              return 0.6121
    // Plus mi0bot HL2 override at clsHardwareSpecific.cs:300-330
    // [v2.10.3.13-beta2]:
    //   P1 HPSDRHW.HermesLite:          return 0.233
    //   P2 HPSDRHW.HermesLite:          return 0.233
    //
    // Type is double in Thetis (public static double PSDefaultPeak); preserved.
    // Used by PsForm to flag drift via pbWarningSetPk (PSForm.cs:802).
    // Boards without PureSignal keep the 0.0 default (irrelevant; gated by
    // hasPureSignal).
    double psDefaultPeak {0.0};

    // Phase 3M-4 Task 1: PureSignal feedback channel sample rate during MOX.
    //
    // 192000 for G2-class boards (cmaster.cs:424 ps_rate=192000 [v2.10.3.13]).
    // 0 sentinel = "use current rx1_rate" for HL2.  When MOX is asserted with
    // PS on, mi0bot console.cs:8472-8488 [v2.10.3.13-beta2] overrides the
    // default ps_rate path:
    //   if (hpsdr_model == HPSDRModel.HERMESLITE) // MI0BOT: HL2 can work at a high sample rate
    //   {
    //       Rate[0] = rx1_rate;
    //       Rate[1] = rx1_rate;
    //   }
    // Consumed by per-board codec applyPureSignalDdcConfig() and the
    // PureSignal coordinator.
    int psSampleRate {192000};

    bool hasDiversityReceiver;
    bool hasStepAttenuatorCal;
    bool hasPaProfile;

    bool hasBandwidthMonitor;
    bool hasIoBoardHl2;
    bool hasSidetoneGenerator;

    // Radio-side microphone input present.
    //
    // True for Hermes / Atlas / Orion / ANAN family + Saturn G2.
    // False for HermesLite 2 (no radio-side mic input).
    //
    // Source: NereusSDR-original; derived from Thetis Setup->Audio->Primary
    // per-board panel visibility:
    //   panelSaturnMicInput  (setup.designer.cs:8613 [v2.10.3.13])
    //   panelOrionMic        (setup.designer.cs:8661 [v2.10.3.13])
    //   panelOrionPTT        (setup.designer.cs:8709 [v2.10.3.13])
    //   panelOrionBias       (setup.designer.cs:8755 [v2.10.3.13])
    //   grpBoxMic            (setup.designer.cs:5154 [v2.10.3.13])
    // All hidden when CurrentModel == HermesLite2 per setup.cs:19834-20310
    // RadioModelChanged() per-model if-ladder [@501e3f5].
    //
    // Drives Setup -> Audio -> TX Input page Radio-Mic radio button visibility.
    // 3M-1b.
    bool hasMicJack {true};

    // Radio codec lane (2026-09-30): the radio has a mic input only with an
    // audio add-on board it cannot report. The HL2 gets its codec from the
    // AK4951 add-on (Hermes-Lite2 gateware variants hl2b5up_ak4951v3/v4,
    // BOARD 5 @7472bd1), and its discovery reply carries no field for it
    // (usopenhpsdr1.v:254-314 @7472bd1). mi0bot has no HL2 mic lock: its
    // Mic In / Line In / boost / line gain controls (setup.cs:14566-14589
    // [@c26a8a4] radMicIn/radLineIn_CheckedChanged) work on every model, and
    // the HL2 codec sends them (networkproto1.c bank 10 C2, bank 11 C2).
    // hasMicJack stays false for such a board; the Radio Mic choice is
    // offered with a note (radioMicSelectable).
    bool radioMicNeedsAddOn {false};

    // Whether the operator may pick the radio's own mic input.
    bool radioMicSelectable() const noexcept { return hasMicJack || radioMicNeedsAddOn; }

    // Per-board mic gain slider range (Phase 3M-1b Task I.4).
    //
    // Porting from Thetis console.cs:19151-19171 [v2.10.3.13]:
    //   private int mic_gain_min = -40;
    //   private int mic_gain_max = 10;
    //
    // These are the runtime defaults for all known boards.  In Thetis they
    // are user-adjustable at runtime via udMicGainMin / udMicGainMax spinboxes
    // in the grpBoxMic settings group (setup.designer.cs:46808-46866
    // [v2.10.3.13]; spinbox widget range: Min -96..0, Max 1..70).
    //
    // NereusSDR uses the Thetis runtime defaults (-40/+10) for all known
    // boards, and the TransmitModel fallback (-50/+70) for Unknown.
    // The slider default is coded in TransmitModel::kMicGainDbMin/Max.
    //
    // Unknown board (kUnknown) defaults to -50/+70 (matches the global
    // TransmitModel::kMicGainDbMin/Max fallback).
    // All known boards default to -40/+10 per Thetis runtime defaults.
    //
    // TODO [3M-1b L.x]: persist user-overridden mic gain range per-MAC
    // in AppSettings (mirrors Thetis udMicGainMin/Max persistence in
    // setup.cs DB.SaveVarsDictionary).
    int micGainMinDb {-40};
    int micGainMaxDb {+10};

    // Phase 3P-F Task 2: accessory board enable rules.
    // Source: setup.cs:19834-20310 RadioModelChanged() per-model if-ladder [@501e3f5]
    //         setup.cs:6338 AddHPSDRPages() for tpPennyCtrl / tpAlexControl visibility.
    // Upstream inline attribution preserved verbatim:
    //   setup.cs:19855  if (initializing) return; // forceallevents will call this  // [2.10.1.0] MW0LGE renabled
    //   setup.cs:19904  case HPSDRModel.ANAN_G1: //N1GP G1 added
    //   setup.cs:20202  case HPSDRModel.ANAN_G2:                 // added G8NJJ
    //   setup.cs:20253  case HPSDRModel.ANAN_G2_1K:              // added G8NJJ
    //
    // hasApollo:    chkApolloPresent.Enabled = true only for HPSDRModel.HERMES (bare HPSDR kit).
    //               All ANAN family boards set chkApolloPresent.Enabled=false + Checked=false.
    // hasAlex:      chkAlexPresent shown for all HPSDR family; absent on HermesLite (no Alex port).
    // hasPennyLane: tpPennyCtrl inserted by AddHPSDRPages() for all HPSDR boards; absent on HL2
    //               (ocOutputCount=0, no Penny/OC ext-ctrl). For HERMES, tab is labeled "Hermes Ctrl";
    //               for all other boards it is labeled "OC Control".
    bool hasApollo{false};
    bool hasAlex{false};
    bool hasPennyLane{false};

    // From Thetis HasVolts (clsHardwareSpecific.cs:245-254 [v2.10.3.15]).
    // True for boards with on-board PA voltage telemetry sensor.
    // SKU set: ANAN7000D, ANAN8000D, ANVELINAPRO3, ANAN_G2, ANAN_G2_1K, REDPITAYA, ANAN_G2E. //N1GP G2E added
    bool hasPaVoltsTelemetry{false};

    // From Thetis HasAmps (clsHardwareSpecific.cs:255-264 [v2.10.3.15]).
    // True for boards with on-board PA current telemetry sensor.
    // SKU set: same as HasVolts. //N1GP G2E added
    bool hasPaAmpsTelemetry{false};

    // From Thetis setup.cs:19918 [v2.10.3.15] //N1GP G2E added —
    // chkAutoPACalibrate.Visible=false for G2E (auto-cal UI hidden).
    // Defaults true so existing boards retain auto-cal visibility.
    bool allowsAutoPaCalibrate{true};

    // From Thetis setup.cs:19920 [v2.10.3.15] //N1GP G2E added —
    // chkBypassANANPASettings.Visible=true for G2E ("Bypass ANAN PA Settings"
    // checkbox visible). Defaults false; G2E opts in.
    bool showsBypassPaSettingsUi{false};

    int  minFirmwareVersion;
    int  knownGoodFirmware;

    // Phase 3P-B Task 6: P2-specific capability fields.
    // Source: spec §7 / plan Task 6.
    //
    // p2SaturnBpf1Edges: empty → use Alex HPF/LPF defaults.  User populates
    // via Phase B Task 8's Alex-1 Filters page; persisted per-MAC in AppSettings
    // under hardware/<mac>/alex/bpf1/<band>/{start,end}.
    // Non-constexpr field — see BoardCapabilities.cpp for initialisation note.
    QList<SaturnBpf1Edge> p2SaturnBpf1Edges;

    // p2PreampPerAdc: true for the boards whose RX applet shows the second
    // ADC badge and the "RX1 preamp" check box (OrionMKII family:
    // ANAN-7000DLE / 8000DLE / AnvelinaPro3). It says the control is shown,
    // not that the radio acts on it: see rx1PreampSwitchable.
    // Saturn is single-ADC at the wire layer; set false.
    bool p2PreampPerAdc{false};

    // Whether the radio acts on an RX1 preamp bit (byte 1403 bit 0). False
    // on every board that shows the check box: Thetis sends the preamp bits
    // to HPSDRModel.HPSDR alone (console.cs:19304, 19503 [v2.10.3.15]); the
    // Anvelina gateware latches the byte (High_Priority_CC.v:253) and leaves
    // the output unconnected (Orion.v:2320, n1gp/Anvelina_PROIII [@8e86a61]).
    // The check box is then disabled with rx1PreampUnavailableReason().
    bool rx1PreampSwitchable{false};

    // Why the RX1 preamp cannot be switched, in operator words; empty when
    // it can.
    QString rx1PreampUnavailableReason() const
    {
        return rx1PreampSwitchable
            ? QString()
            : QStringLiteral("This radio has no switchable RX1 preamp. "
                             "Use the step attenuator instead.");
    }

    // ditherByDefault / randomByDefault: ADC dither and randomiser enable
    // per ADC index (0..2).  All boards default true (Thetis protocol2.cs).
    bool ditherByDefault[3]{true, true, true};
    bool randomByDefault[3]{true, true, true};

    const char* displayName;
    const char* sourceCitation;
};

namespace BoardCapsTable {
    const BoardCapabilities& forBoard(HPSDRHW hw) noexcept;
    const BoardCapabilities& forModel(HPSDRModel m) noexcept;
    std::span<const BoardCapabilities> all() noexcept;

    // Resolve PS normalization for the connection's actual protocol. The row's
    // psDefaultPeak describes its usual protocol; several boards support both.
    // Returns zero for a board without PS or an unsupported protocol value.
    double pureSignalDefaultPeakFor(const BoardCapabilities& caps,
                                   ProtocolVersion protocol) noexcept;

    // How many receive streams (independent DDCs) the board gives slices
    // over the protocol it is running. This is the one stream count: the
    // stream pool (and so the slice cap in SliceStreamAllocator), the pan
    // layout ceiling and the count a Core advertises all read it, through
    // RadioModel::userStreamCount(). maxSlices is a separate axis and is not
    // touched here.
    //
    // Protocol 2 gives the row's userDdcCount. Protocol 1 gives at most four
    // (plan Task 11, the operator's ruling of 2026-09-24): the frame carries
    // RX1 and RX2 on the slots Thetis's GetDDC names, plus slices C and D on
    // the PureSignal pair's slots in plain receive (slots 2 + 3 on the Hermes
    // class, 3 + 4 on the Orion class; slot 1 is tied to RX1's frequency on
    // the Orion class). The rows that serve both protocols (Angelia, Orion,
    // OrionMKII, Saturn) carry their Protocol 2 count of five.
    int userDdcCountFor(const BoardCapabilities& caps, ProtocolVersion protocol) noexcept;

    // The same count, capped by the receiver count the radio reported in
    // discovery (RadioInfo::reportedReceivers). On Protocol 2 a non-zero
    // report caps the row's count: the radio is the authority, since the
    // gateware's receiver count is a compile-time constant that changes
    // between firmware releases (ANAN-G2 reports 4 against the row's five
    // user streams). 0 means no report and keeps the row's count. Protocol 1
    // is unchanged: its frame slot plan sets the count. Where ddcIndexLimit
    // applies, the reserved DDC0 and DDC1 come off the report as well (an
    // Anvelina Pro 3 reporting 5 has three streams, DDC2 to DDC4).
    int userDdcCountFor(const BoardCapabilities& caps, ProtocolVersion protocol,
                        int reportedReceivers) noexcept;

    // The first DDC index the radio does not have, or 0 for no limit. No
    // stream goes on a DDC at or above it, and the stream count above follows.
    //
    // NereusSDR's own policy, not a Thetis port. Thetis keeps the report for
    // its radio list and sizes DDCs from the model, which suits it because it
    // never enables DDC4 to DDC6 on this family; NereusSDR does enable them,
    // so it has to know they exist.
    //
    // Applies on Protocol 2 to the 2-ADC boards whose gateware sends its
    // receiver count, the boards with DDC0 to NR-1 and no others:
    //   From n1gp Anvelina_PROIII Ethernet/sdr_send.v:133 [@8e86a61]
    //     wire [7:0] number_Rx = NR[7:0]; //eu2av
    //   sent in the discovery reply at sdr_send.v:172 [@8e86a61].
    // Bench, 2026-11-06 (KG4VCF's Anvelina Pro 3, gateware 22.15, reporting
    // 5): DDC2 to DDC4 deliver, DDC5 and DDC6 send nothing.
    //
    // The Saturn boards and every board with a different shape (1 ADC) get 0;
    // see the definition. So does a report of 0. A report of 1 or 2 gives 3:
    // receiver 0 on DDC2 is where connecting starts, on any radio.
    int ddcIndexLimit(const BoardCapabilities& caps, ProtocolVersion protocol,
                      int reportedReceivers) noexcept;

    // The radio's effective receiver count: the one number every reader of
    // "how many receivers does this radio have" uses (Max RX on the radio
    // information tab, the live receiver count clamp, and, through
    // userDdcCountFor, the stream pool). On Protocol 2 a non-zero report
    // (RadioInfo::reportedReceivers) caps the row's maxReceivers; 0 means no
    // report and keeps the row. Protocol 1 keeps the row, as the stream pool
    // does. The Protocol 2 wire enable seed does not read this: Thetis keeps
    // the reported count for its radio list only (see
    // P2RadioConnection::setActiveReceiverCount).
    int effectiveReceiverCount(const BoardCapabilities& caps, ProtocolVersion protocol,
                               int reportedReceivers) noexcept;

    // The sample rates the board offers over the protocol it is running
    // (plan Task 5, the operator's ruling of 2026-09-24, "follow thetis").
    // Thetis picks the list by protocol, not by board, and adds 384 kHz on
    // Protocol 1 for one model:
    //   From Thetis setup.cs:847-851 [v2.10.3.15] InitAudioTab
    //     bool include_extra_p1_rate = HardwareSpecific.Model == HPSDRModel.REDPITAYA; //DH1KLM
    //     int[] p1_rates = include_extra_p1_rate ? { 48000, 96000, 192000, 384000 } : { 48000, 96000, 192000 };
    //     int[] p2_rates = { 48000, 96000, 192000, 384000, 768000, 1536000 };
    //     int[] rates = NetworkIO.CurrentRadioProtocol == RadioProtocol.ETH ? p2_rates : p1_rates;
    // and mi0bot adds the HL2 (HL2-authoritative):
    //   From mi0bot-Thetis setup.cs:849-851 [v2.10.3.13-beta2]
    //     // The HL supports 384K
    //     if (HardwareSpecific.Model == HPSDRModel.HERMESLITE)
    //         include_extra_p1_rate = true;
    // The result is that list intersected with the row's sampleRates, so a
    // row carries every rate the board reaches on any protocol it runs and
    // this function trims it to the one in use. The model is a parameter
    // because the RedPitaya shares the OrionMKII row and only the model
    // tells them apart.
    std::vector<int> sampleRatesFor(const BoardCapabilities& caps,
                                    ProtocolVersion protocol,
                                    HPSDRModel model);

    // The top of sampleRatesFor, or 0 if the board offers nothing on that
    // protocol. What the Radio Info tab shows and what a discovery reply
    // carries.
    int maxSampleRateFor(const BoardCapabilities& caps,
                         ProtocolVersion protocol,
                         HPSDRModel model);

    // How many ADCs can carry a wideband stream over the protocol the board
    // is running. Protocol 1 gives none on every board: Thetis's Protocol 1
    // receive loop takes only EP6 and drops every other endpoint, the EP4
    // wideband stream included:
    //   From Thetis ChannelMaster/networkproto1.c:181-201 [v2.10.3.15]
    //     if (endpoint == 6) { ... return 1024; }
    //     else { printf("MRD: ignoring data for ep %d\n", endpoint); }
    // Protocol 2 gives the row's widebandAdcs.
    int widebandAdcsFor(const BoardCapabilities& caps, ProtocolVersion protocol) noexcept;

    // --- Per-model preamp/attenuator helpers ---
    // Porting from Thetis console.cs:40755-40825 SetComboPreampForHPSDR().

    // Preamp combo item: display text + underlying PreampMode-like index.
    struct PreampItem {
        const char* label;   // e.g. "0dB", "-10dB", "-20db" (case from Thetis)
        int         modeInt; // NereusSDR PreampMode value, numbered as Thetis
                             // PreampMode (0=HPSDR_OFF .. 9=SA_MINUS30)
    };

    // The PreampMode Thetis picks when the operator selects this label, or
    // -1 for a label it does not know. hpsdrModel is Model == HPSDR, which
    // NereusSDR reaches as the Atlas board.
    // From Thetis console.cs:28401-28466 comboPreamp_SelectedIndexChanged [v2.10.3.15].
    int preampModeForLabel(const char* label, bool hpsdrModel) noexcept;

    // Moves a preamp mode stored before the SA modes existed (numbered
    // 0=Off..6=Minus50 on every board) to the mode the same combo label
    // now carries. Off becomes SA_MINUS20 away from Atlas, the 20 dB
    // attenuation it stood for. Unknown values come back unchanged.
    int preampModeFromV1(HPSDRHW hw, bool alexPresent, int stored) noexcept;

    // Returns the RX1 preamp combo items for a given board + ALEX presence.
    // From Thetis console.cs:40755 SetComboPreampForHPSDR.
    std::span<const PreampItem> preampItemsForBoard(HPSDRHW hw, bool alexPresent) noexcept;

    // Returns the RX2 preamp combo items for a given board.
    // From Thetis console.cs:40815 comboRX2Preamp population.
    // Upstream inline attribution preserved verbatim (console.cs:40813):
    //   ... HardwareSpecific.Model == HPSDRModel.REDPITAYA) //DH1KLM
    std::span<const PreampItem> rx2PreampItemsForBoard(HPSDRHW hw) noexcept;

    // Returns the step attenuator maximum dB for a given board + ALEX presence.
    // Delegates to BoardCapabilities::attenuator.maxDb (single source of truth).
    // From Thetis setup.cs:15765 [v2.10.3.13]: 31 for most boards, 61 for
    // ALEX-equipped boards not in the exclusion list (OrionMKII/Saturn/HL2).
    // Exception: HL2 returns 63 (6-bit LNA range, mi0bot [@c26a8a4]).
    int stepAttMaxDb(HPSDRHW hw, bool alexPresent) noexcept;

    // Level Cal: the highest step attenuator value a connection sends.
    // Above 31 dB an Alex board's step attenuator carries the value + 2
    // (the Alex attenuator taking 30 dB), so a board with the 61 dB range
    // accepts up to 63; every other board keeps its own attenuator.maxDb.
    // From Thetis console.cs:11044-11056 [v2.10.3.15] (the Alex list just
    // above it ends //DH1KLM):
    //   NetworkIO.SetAlexAtten(3); // -30dB Alex Attenuator
    //   if (nRX1ADCinUse == 0) NetworkIO.SetADC1StepAttenData(_rx1_attenuator_data + 2);
    int stepAttWireMaxDb(const BoardCapabilities& caps) noexcept;
}

} // namespace NereusSDR
