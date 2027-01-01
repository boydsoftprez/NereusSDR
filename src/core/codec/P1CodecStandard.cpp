// =================================================================
// src/core/codec/P1CodecStandard.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources (multi-source) [v2.10.3.15]:
//   Project Files/Source/ChannelMaster/networkproto1.c:419-698 (WriteMainLoop)
//   Project Files/Source/Console/console.cs:8194-8812 (UpdateDDCs, GetDDC:
//     per-model Protocol 1 receiver layout and PureSignal DDC config)
//   Project Files/Source/Console/cmaster.cs:566-760 (CMLoadRouterAll,
//     Protocol 1 half: which frame slot feeds RX1, RX2 and PureSignal)
//   original licences from Thetis source are included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: Transverters (VHF0-VHF13): bank 16 C2 bit 0 carries the
//               transverter relay. J.J. Boyd (KG4VCF), AI-assisted via
//               Claude Code.
//   2026-04-20 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                (KG4VCF), with AI-assisted transformation via Anthropic
//                Claude Code. Lifted from P1RadioConnection::composeCcForBank
//                which previously held the inline ramdor port; now
//                delegates here.
//   2026-11-19 - A Hermes (ANAN-10/100) reporting an early discovery
//                version uses the two-receiver map (DDC0 and DDC1).
//                Bench-tested on Apple silicon with a radio that reports
//                code 15. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-25 - Narrowed to firmware codes 14 to 19: TAPR's release notes
//                give codes 20 to 28 four or five receivers. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-11-26 - Wording only: the rule is about receiver count. TAPR
//                Hermes v1.x has two receivers and no PureSignal feedback
//                (feedback first arrives in the 4 Jun 2014 build). The
//                code-15 bench radio most likely ran ANAN-10E firmware
//                (Hermes10E_v1.5 reports 15). Helper renamed to
//                hermesHasTwoReceivers. J.J. Boyd (KG4VCF), AI-assisted
//                via Claude Code / Opus 5.5.
//   2026-12-22 - ddcAssignmentOrionClass puts the frame slot of a stream on
//                the RX2 jack on the second ADC. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-12-02 - hermesHasTwoReceivers moves here and also covers a Hermes
//                II board byte and code 13: TAPR's ANAN-10E firmware v1.3 to
//                v1.5 reports a Hermes board byte with two receivers and
//                PureSignal. Facts from the TAPR firmware archives and
//                piHPSDR, cited at the function. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code / Opus 5.5.
//   2026-09-24 - Plan Task 11: applyDdcAssignment gives every Protocol 1
//                model Thetis's own receiver layout (Hermes, HermesII and
//                Orion classes, RedPitaya), from console.cs UpdateDDCs and
//                GetDDC and cmaster.cs CMLoadRouterAll [v2.10.3.15], with
//                stream values as Protocol 1 frame slots. The console.cs and
//                cmaster.cs headers below were missing although UpdateDDCs
//                logic already lived here. J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-09-28 - R-R3-49 / R-R3-46: Setup > Transmit > Power's Disable HF PA
//                applied (Thetis DisablePA and hf_tr_relay,
//                transmitSettingsVersion 11). J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-09-29 - Level Cal: the Alex receive attenuator (Thetis SetAlexAtten,
//                netInterface.c:421-432 [v2.10.3.15]) on the wire, and the step
//                attenuator range above 31 dB on Alex boards (value + 2,
//                console.cs:11044-11056 [v2.10.3.15]). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-10-26: CW transmit, banks 12 (C2 bit 6, C3, C4), 13 and 14 carry
//               the radio keyer's settings from CodecContext::cw, sent at
//               all times as Thetis does (networkproto1.c:618-646
//               [v2.10.3.15]). J.J. Boyd (KG4VCF), AI-assisted via Claude
//               Code.
// =================================================================
//
// === Verbatim Thetis ChannelMaster/networkproto1.c header (lines 1-45) ===
// /*
//  * networkprot1.c
//  * Copyright (C) 2020 Doug Wigley (W5WC)
//  *
//  * This library is free software; you can redistribute it and/or
//  * modify it under the terms of the GNU Lesser General Public
//  * License as published by the Free Software Foundation; either
//  * version 2 of the License, or (at your option) any later version.
//  *
//  * This library is distributed in the hope that it will be useful,
//  * but WITHOUT ANY WARRANTY; without even the implied warranty of
//  * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
//  * Lesser General Public License for more details.
//  *
//  * You should have received a copy of the GNU Lesser General Public
//  * License along with this library; if not, write to the Free Software
//  * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
//  *
//  */
//
// --- From console.cs ---
// === Verbatim Thetis Console/console.cs header (lines 1-56) ===
// //=================================================================
// // console.cs
// //=================================================================
// // Thetis is a C# implementation of a Software Defined Radio.
// // Copyright (C) 2004-2009  FlexRadio Systems
// // Copyright (C) 2010-2020  Doug Wigley
// // Credit is given to Sizenko Alexander of Style-7 (http://www.styleseven.com/) for the Digital-7 font.
// //
// // This program is free software; you can redistribute it and/or
// // modify it under the terms of the GNU General Public License
// // as published by the Free Software Foundation; either version 2
// // of the License, or (at your option) any later version.
// //
// // This program is distributed in the hope that it will be useful,
// // but WITHOUT ANY WARRANTY; without even the implied warranty of
// // MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// // GNU General Public License for more details.
// //
// // You should have received a copy of the GNU General Public License
// // along with this program; if not, write to the Free Software
// // Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
// //
// // You may contact us via email at: sales@flex-radio.com.
// // Paper mail may be sent to:
// //    FlexRadio Systems
// //    8900 Marybank Dr.
// //    Austin, TX 78750
// //    USA
// //
// //=================================================================
// // Modifications to support the Behringer Midi controllers
// // by Chris Codella, W2PA, May 2017.  Indicated by //-W2PA comment lines.
// // Modifications for using the new database import function.  W2PA, 29 May 2017
// // Support QSK, possible with Protocol-2 firmware v1.7 (Orion-MkI and Orion-MkII), and later.  W2PA, 5 April 2019
// // Modfied heavily - Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
// // ApacheLabs G2E support added throughout Thetis in various files, all changes marked  //N1GP G2E added
// //
// //============================================================================================//
// // Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// // ------------------------------------------------------------------------------------------ //
// // For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// // made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// // right to use, license, and distribute such code under different terms, including           //
// // closed-source and proprietary licences, in addition to the GNU General Public License      //
// // granted above. Nothing in this statement restricts any rights granted to recipients under  //
// // the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// // its original terms and is not affected by this dual-licensing statement in any way.        //
// // Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
// //============================================================================================//
// //
// //////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// // Final modifictions by MW0LGE Richard Samphire - 19th April 2026
// // Nothing further added by him after this date, and his repo is now in archive https://github.com/ramdor/Thetis
// //////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//
// // Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12
//
// --- From cmaster.cs ---
// === Verbatim Thetis Console/cmaster.cs header (lines 1-40) ===
// /*  cmaster.cs
//
// This file is part of a program that implements a Software-Defined Radio.
//
// This code/file can be found on GitHub : https://github.com/ramdor/Thetis
//
// Copyright (C) 2000-2025 Original authors
// Copyright (C) 2020-2026 Richard Samphire MW0LGE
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
// Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
//
// The author can be reached by email at
//
// mw0lge@grange-lane.co.uk
// */
// //
// //============================================================================================//
// // Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// // ------------------------------------------------------------------------------------------ //
// // For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// // made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// // right to use, license, and distribute such code under different terms, including           //
// // closed-source and proprietary licences, in addition to the GNU General Public License      //
// // granted above. Nothing in this statement restricts any rights granted to recipients under  //
// // the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// // its original terms and is not affected by this dual-licensing statement in any way.        //
// // Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
// //============================================================================================//
// =================================================================

#include "P1CodecStandard.h"

namespace NereusSDR {

void P1CodecStandard::composeCcForBank(int bank, const CodecContext& ctx,
                                       quint8 out[5]) const
{
    // C0 low bit = MOX
    const quint8 C0base = ctx.mox ? 0x01 : 0x00;
    // Zero-init out[1..4] before the per-bank switch fills them.
    for (int i = 1; i < 5; ++i) { out[i] = 0; }

    switch (bank) {
        case 0:  bank0(ctx, out);  return;
        case 10: bank10(ctx, out); return;
        case 11: bank11(ctx, out); return;
        case 12: bank12(ctx, out); return;

        // Bank 1 — TX VFO
        // Source: Thetis ChannelMaster/networkproto1.c:476-481 [v2.10.3.13]
        //   C0 = XmitBit; before the switch (line 447).
        //   case 1: C0 |= 2;  → final C0 = XmitBit | 0x02.
        //
        // Frequency banks DO carry the MOX bit (XmitBit) — Thetis sets it on
        // every bank's C0 base.  Prior NereusSDR comment claimed otherwise; that
        // claim was wrong.  Matches HL2 codec (P1CodecHl2.cpp:85) which already
        // emits C0base | 0x02 here.
        case 1: {
            const quint32 hz = quint32(ctx.txFreqHz);
            out[0] = quint8(C0base | 0x02);
            out[1] = quint8((hz >> 24) & 0xFF);
            out[2] = quint8((hz >> 16) & 0xFF);
            out[3] = quint8((hz >>  8) & 0xFF);
            out[4] = quint8( hz        & 0xFF);
            return;
        }

        // Banks 2-3 — RX1/RX2 VFOs (DDC0/DDC1)
        // Source: Thetis ChannelMaster/networkproto1.c:485,498 [v2.10.3.13]
        //   C0 = XmitBit; before the switch (line 447).
        //   case 2: C0 |= 4;  → final C0 = XmitBit | 0x04.
        //   case 3: C0 |= 6;  → final C0 = XmitBit | 0x06.
        //
        // Frequency banks DO carry the MOX bit (XmitBit) — Thetis sets it on
        // every bank's C0 base.  Prior NereusSDR comment claimed otherwise; that
        // claim was wrong.  Matches HL2 codec (P1CodecHl2.cpp:107,119) which
        // already emits C0base | <addr> here.
        case 2: case 3: {
            // bank 2 → rxIdx 0 (C0 = 0x04), bank 3 → rxIdx 1 (C0 = 0x06)
            static const quint8 kRx01C0[] = { 0x04, 0x06 };
            const int rxIdx = bank - 2;
            out[0] = quint8(C0base | kRx01C0[rxIdx]);

            // Phase 3M-4 Task 17 P1 follow-up: PureSignal DDC0/DDC1 freq override.
            //
            // From mi0bot ChannelMaster/networkproto1.c:982-1009 [v2.10.3.13-beta2]
            // (byte-for-byte identical to ramdor :484-511 [v2.10.3.13]):
            //   case 2: //RX1 VFO (DDC0)
            //       if ((nddc == 2) && (XmitBit == 1) && (prn->puresignal_run))
            //           ddc_freq = prn->tx[0].frequency;
            //       else
            //           ddc_freq = prn->rx[0].frequency;
            //   case 3: //RX2 VFO (DDC1)
            //       if ((nddc == 2) && (XmitBit == 1) && (prn->puresignal_run))
            //           ddc_freq = prn->tx[0].frequency;
            //       else if (nddc == 5)
            //           ddc_freq = prn->rx[0].frequency;
            //       else
            //           ddc_freq = prn->rx[1].frequency; //Hermes RX2 freq
            //
            // Mapping (CodecContext fields populated by P1RadioConnection
            // ::buildCodecContext from m_psNDdc / m_mox / m_puresignalRun):
            //   nddc                  ≡  ctx.p1PsNDdc
            //   XmitBit == 1          ≡  ctx.mox
            //   prn->puresignal_run   ≡  ctx.p1PuresignalRun
            //
            // For nddc==4 boards (HL2 / Hermes / ANAN10 / ANAN100), the
            // override is NOT applied — the firmware handles freq routing
            // internally via cntrl1=4 ADC-to-DDC steering (mi0bot
            // console.cs:8486 [v2.10.3.13-beta2]).
            quint64 freq;
            if (rxIdx >= ctx.activeRxCount) {
                freq = ctx.txFreqHz;  // unused DDCs default to TX freq
            } else if (ctx.p1PsNDdc == 2 && ctx.mox && ctx.p1PuresignalRun) {
                freq = ctx.txFreqHz;  // HermesII PS-MOX override (both DDC0 + DDC1)
            } else if (rxIdx == 1 && ctx.p1PsNDdc == 5) {
                freq = ctx.rxFreqHz[0];  // Orion: DDC1 = RX1 freq (case 3 nddc==5 branch)
            } else {
                freq = ctx.rxFreqHz[rxIdx];  // standard: DDC{rxIdx} = RX{rxIdx} VFO
            }
            const quint32 hz = quint32(freq);
            out[1] = quint8((hz >> 24) & 0xFF);
            out[2] = quint8((hz >> 16) & 0xFF);
            out[3] = quint8((hz >>  8) & 0xFF);
            out[4] = quint8( hz        & 0xFF);
            return;
        }

        // Bank 4 — ADC-to-DDC routing + TX step attenuator
        // Source: networkproto1.c:517-523 [v2.10.3.13]:
        //   case 4: // ADC assignments & ADC Tx ATT
        //       C0 |= 0x1c; //C0 0001 110x
        //       C1 = P1_adc_cntrl & 0xFF;
        //       C2 = (P1_adc_cntrl >> 8) & 0b0011111111;
        //       C3 = prn->adc[0].tx_step_attn & 0b00011111;
        //       C4 = 0;
        //
        // C1/C2 read from `P1_adc_cntrl` (set only by SetADC_cntrl_P1 at
        // netInterface.c:992-996 [v2.10.3.13], which is called only from
        // UpdateRXADCCtrlP1 at console.cs:7325-7328 [v2.10.3.13] when the
        // user touches `radP1DDC*ADC*` radio buttons in Setup). That's a
        // SEPARATE Thetis variable from the `cntrl1` UpdateDDCs computes
        // — see CodecContext.h::p1AdcCntrl block for the conflation
        // history.
        case 4:
            out[0] = C0base | 0x1C;
            out[1] = quint8(ctx.p1AdcCntrl & 0xFF);
            out[2] = quint8((ctx.p1AdcCntrl >> 8) & 0x3F);
            out[3] = quint8(ctx.txStepAttn[0] & 0x1F);
            out[4] = 0;
            return;

        // Banks 5-9 — RX3-RX7 VFOs (DDC2-DDC6)
        // Source: Thetis ChannelMaster/networkproto1.c:526,539,549,560,569 [v2.10.3.13]
        //   C0 = XmitBit; before the switch (line 447).
        //   case 5: C0 |= 8;     → final C0 = XmitBit | 0x08.
        //   case 6: C0 |= 0x0a;  → final C0 = XmitBit | 0x0A.
        //   case 7: C0 |= 0x0c;  → final C0 = XmitBit | 0x0C.
        //   case 8: C0 |= 0x0e;  → final C0 = XmitBit | 0x0E.
        //   case 9: C0 |= 0x10;  → final C0 = XmitBit | 0x10.
        // Unused DDCs get TX freq as a safe default.
        //
        // Frequency banks DO carry the MOX bit (XmitBit) — Thetis sets it on
        // every bank's C0 base.  Prior NereusSDR comment claimed otherwise; that
        // claim was wrong.  Matches HL2 codec (P1CodecHl2.cpp:155) which already
        // emits C0base | kRxC0Addr[bank - 5] here.
        case 5: case 6: case 7: case 8: case 9: {
            // bank 5 → rxIdx 2 (C0 = 0x08), ..., bank 9 → rxIdx 6 (C0 = 0x10)
            // Address table: rxIdx 2=0x08, 3=0x0A, 4=0x0C, 5=0x0E, 6=0x10
            static const quint8 kRxC0Addr[] = { 0x08, 0x0A, 0x0C, 0x0E, 0x10 };
            const int rxIdx = bank - 3;  // bank 5 → rxIdx 2, bank 9 → rxIdx 6
            out[0] = quint8(C0base | kRxC0Addr[bank - 5]);
            quint64 freq = (rxIdx < ctx.activeRxCount)
                            ? ctx.rxFreqHz[rxIdx]
                            : ctx.txFreqHz;
            // Plan Task 11: the PureSignal pair's frame slots carry the TX
            // frequency while PureSignal transmits. The pair rides slots 3 + 4
            // on the nddc == 5 boards (Orion class, AnvelinaPro3, RedPitaya;
            // MetisReadThreadMainLoop case 5, twist(spr, 3, 4, 1)) and slots
            // 2 + 3 on the nddc == 4 Hermes class (case 4, twist(spr, 2, 3, 1)).
            // From Thetis ChannelMaster/networkproto1.c:525-551 [v2.10.3.15]:
            //   case 5: //RX3 VFO (DDC2)
            //       // if Orion, DDC2 is RX2 frequency; else TX frequency for Hermes
            //   case 6: //RX4 VFO (DDC3)
            //       // DDC3 is TX frequency always
            //   case 7: //RX5 VFO (DDC4)
            //       // DDC4 is TX frequency for Orion2 TX with puresignal, otherwise not used, so make TX always
            //       ddc_freq = prn->tx[0].frequency;
            //
            // Deliberate divergence in plain receive: Thetis sends the TX
            // frequency on those slots always; NereusSDR sends slices C and D's
            // frequencies there (rxFreqHz, above) whenever PureSignal is not
            // transmitting. The Hermes class has done this on banks 5 and 6
            // since Phase 3F; the operator's ruling of 2026-09-24 gives the
            // Orion class the same rule on banks 6 and 7, so these radios keep
            // four receive streams on Protocol 1 (Thetis runs two). While
            // PureSignal transmits the codec suspends slices C and D
            // (applyDdcAssignment) and these slots go back to Thetis's value.
            const bool psTransmit = ctx.mox && ctx.p1PuresignalRun;
            const bool pairSlot =
                   (ctx.p1PsNDdc == 5 && (bank == 6 || bank == 7))
                || (ctx.p1PsNDdc == 4 && (bank == 5 || bank == 6));
            if (psTransmit && pairSlot) {
                freq = ctx.txFreqHz;
            }
            const quint32 hz = quint32(freq);
            out[1] = quint8((hz >> 24) & 0xFF);
            out[2] = quint8((hz >> 16) & 0xFF);
            out[3] = quint8((hz >>  8) & 0xFF);
            out[4] = quint8( hz        & 0xFF);
            return;
        }

        // 0x18, 1A are reserved [original inline comment from networkproto1.c:631]

        // Bank 13 — CW enable / sidetone level / RF delay
        // From Thetis networkproto1.c:633-638 [v2.10.3.15]
        //   case 13: // CW
        //       C0 |= 0x1e; //C0 0001 111x
        //       C1 = prn->cw.cw_enable;
        //       C2 = prn->cw.sidetone_level;
        //       C3 = prn->cw.rf_delay;
        //       C4 = 0;
        case 13:
            out[0] = C0base | 0x1E; //C0 0001 111x
            out[1] = ctx.cw.enable ? 0x01 : 0x00;
            out[2] = quint8(ctx.cw.sidetoneLevel);
            out[3] = quint8(ctx.cw.rfDelayMs);
            out[4] = 0;
            return;

        // Bank 14 — CW hang / sidetone freq
        // From Thetis networkproto1.c:641-646 [v2.10.3.15]
        //   case 14: // CW
        //       C0 |= 0x20; //C0 0010 000x
        //       C1 = (prn->cw.hang_delay >> 2) & 0b11111111;
        //       C2 = (prn->cw.hang_delay & 0b00000011);
        //       C3 = (prn->cw.sidetone_freq >> 4) & 0b11111111;
        //       C4 = (prn->cw.sidetone_freq) & 0b00001111;
        case 14:
            out[0] = C0base | 0x20; //C0 0010 000x
            out[1] = quint8((ctx.cw.hangMs >> 2) & 0xFF);
            out[2] = quint8(ctx.cw.hangMs & 0x03);
            out[3] = quint8((ctx.cw.sidetoneFreqHz >> 4) & 0xFF);
            out[4] = quint8(ctx.cw.sidetoneFreqHz & 0x0F);
            return;

        // Bank 15 — EER PWM
        // Source: networkproto1.c:650-654 [@501e3f5]
        case 15: out[0] = C0base | 0x22; return;

        // Bank 16 — BPF2 + xvtr_enable + puresignal_run
        // Source: Thetis ChannelMaster/networkproto1.c:657-666 [v2.10.3.13]:
        //   case 16: // BPF2
        //       C0 |= 0x24;
        //       C1 = (BPF2 HPF/LPF/preamp bits + rx2_gnd<<7);
        //       C2 = (xvtr_enable & 1) | ((prn->puresignal_run & 1) << 6);
        //       C3 = 0;
        //       C4 = 0;
        //
        // v0.4.1-rc2 bench-fix (J.J. KG4VCF, 2026-05-09): pre-fix this was a
        // stub (C0 only, C1-C4 = 0).  Bench evidence from a friend's ANAN-10E
        // running v0.4.1-rc1 showed PsccPump pumping 1361 blocks straight
        // with TX envelope 0.20 (-14 dBFS) but feedback envelope stuck at
        // 0.0003 (-70 dBFS, ADC noise floor); calcc reached LCOLLECT
        // (state=4) but never converged.  Thetis emits ps_run on BOTH bank
        // 11 C2 bit 6 AND bank 16 C2 bit 6 — without the bank-16 bit, the
        // FPGA fires the cmaster.cs bookkeeping but the PA-loopback
        // physical path stays disengaged on Hermes-class boards.  Same fix
        // landed in P1CodecHl2 on 2026-05-07 (PR #212 follow-up bench-fix);
        // this is the parity propagation to P1CodecStandard.
        //
        // BPF2 (HL2's secondary BPF board / Hermes-class HPF2) state isn't
        // tracked in NereusSDR yet — emit C1 = 0 (no BPF2 routing) until
        // BPF2 support lands.  ps_run is what the FPGA needs for PS
        // feedback to engage; xvtr_enable (C2 bit 0) is the transverter
        // relay (ctx.xvtrEnable), 0 unless the transmit slice is on a
        // transverter that uses it.
        case 16:
            out[0] = C0base | 0x24;
            out[1] = 0;     // BPF2 filter bits — not plumbed in NereusSDR yet
            out[2] = quint8((ctx.xvtrEnable ? 0x01 : 0x00)
                          | (ctx.p1PuresignalRun ? 0x40 : 0x00));
            out[3] = 0;
            out[4] = 0;
            return;

        // Bank 17 — AnvelinaPro3 extra OC pins
        // Source: networkproto1.c:668-669 [@501e3f5] — "HPSDRModel_ANVELINAPRO3 only"
        //
        // Bug-parity note: the pre-refactor legacy composeCcForBankLegacy sent
        // C0base | 0x26 here for ALL boards, not just AnvelinaPro3.  The baseline
        // JSON (Task 1) captures that behavior, so the codec must replicate it
        // for byte-identical output.  Phase B can reclaim this to AP3-only.
        case 17: out[0] = C0base | 0x26; return;

        default:
            out[0] = C0base;
            return;
    }
}

// Bank 0 — General settings: sample rate, OC, preamp/dither/random,
// antenna, duplex, NDDC, diversity.
// Source: networkproto1.c:446-471 [@501e3f5/@c26a8a4 — identical]
void P1CodecStandard::bank0(const CodecContext& ctx, quint8 out[5]) const
{
    out[0] = (ctx.mox ? 0x01 : 0x00) | 0x00;
    out[1] = quint8(ctx.sampleRateCode & 0x03);
    out[2] = quint8((ctx.ocByte << 1) & 0xFE);
    // C3: rxPreamp + dither + random + RX-only mux + RX-bypass-out.
    // Source: networkproto1.c:453-468 [v2.10.3.13 @501e3f5]
    // Bits 5-6: RX-only mux — From Thetis netInterface.c:479-481 [v2.10.3.13 @501e3f5]
    //   prbpfilter->_Rx_1_In    = (rx_only_ant & (0x01 | 0x02)) == 0x01;  // 1 → bit5
    //   prbpfilter->_Rx_2_In    = (rx_only_ant & (0x01 | 0x02)) == 0x02;  // 2 → bit6
    //   prbpfilter->_XVTR_Rx_In = (rx_only_ant & (0x01 | 0x02)) == (0x01 | 0x02); // 3 → bits5+6
    // Bit 7: _Rx_1_Out (RX-Bypass-Out relay) — networkproto1.c:455 [v2.10.3.13 @501e3f5]
    quint8 c3 = quint8((ctx.rxPreamp[0] ? 0x04 : 0)
                     | (ctx.dither[0]   ? 0x08 : 0)
                     | (ctx.random[0]   ? 0x10 : 0));
    switch (ctx.rxOnlyAnt) {
        case 1: c3 |= 0b0010'0000; break;  // _Rx_1_In
        case 2: c3 |= 0b0100'0000; break;  // _Rx_2_In
        case 3: c3 |= 0b0110'0000; break;  // _XVTR_Rx_In
        default: break;                     // 0 = no RX-only path selected
    }
    if (ctx.rxOut) {
        c3 |= 0b1000'0000;  // _Rx_1_Out relay
    }
    // Bits 0-1: the Alex attenuator, _10_dB_Atten | _20_dB_Atten << 1.
    // From Thetis networkproto1.c:453 [v2.10.3.15]
    c3 |= quint8(ctx.alexAttenBits & 0x03);
    out[3] = c3;
    // C4: antenna, duplex, NDDC-1, diversity (networkproto1.c:463-471)
    out[4] = quint8((ctx.antennaIdx & 0x03)
                  | (ctx.duplex ? 0x04 : 0)
                  | (((ctx.activeRxCount - 1) & 0x0F) << 3)
                  | (ctx.diversity ? 0x80 : 0));
}

// Bank 10 — TX drive, mic, Alex HPF/LPF, T/R relay
// Source: networkproto1.c:579-590 [@501e3f5]
// T/R relay bit (C3 bit 7) is INVERTED: 0 = relay engaged, 1 = relay disabled.
// Source: deskhpsdr/src/old_protocol.c:2909-2910 [@120188f]
//   if (txband->disablePA || !pa_enabled)
//       output_buffer[C3] |= 0x80; // disable Alex T/R relay
void P1CodecStandard::bank10(const CodecContext& ctx, quint8 out[5]) const
{
    out[0] = (ctx.mox ? 0x01 : 0x00) | 0x12;
    out[1] = quint8(ctx.txDrive & 0xFF);
    // C2: mic_boost → bit 0 (0x01); line_in → bit 1 (0x02); bit 6 always set per upstream default.
    // From Thetis ChannelMaster/networkproto1.c:581 [v2.10.3.13]
    //   C2 = ((prn->mic.mic_boost & 1) | ((prn->mic.line_in & 1) << 1) | ... | 0b01000000) & 0x7f;
    out[2] = quint8((ctx.p1MicBoost ? 0x01 : 0x00) | (ctx.p1LineIn ? 0x02 : 0x00) | 0x40);
    // Bit 7 is also Thetis's DisablePA bit ("Disable HF PA"):
    // From Thetis ChannelMaster/networkproto1.c:583-586 [v2.10.3.15]
    //   C3 = ... | ((prbpfilter->_6M_preamp & 1) << 6) | ((prn->tx[0].pa & 1) << 7);
    const bool bit7 = !ctx.trxRelay || ctx.txPaDisabled;
    out[3] = quint8(ctx.alexHpfBits | (bit7 ? 0x80 : 0x00));  // T/R relay engaged (INVERTED: 1 = disabled)
    out[4] = quint8(ctx.alexLpfBits);
}

// Bank 11 — Preamp + RX step ATT ADC0 (5-bit mask + 0x20 enable)
// Source: networkproto1.c:594-601 [@501e3f5]
void P1CodecStandard::bank11(const CodecContext& ctx, quint8 out[5]) const
{
    out[0] = (ctx.mox ? 0x01 : 0x00) | 0x14;
    // C1: preamp bits 0-3 (bit 3 = rx0 again, Thetis quirk) + mic_trs bit 4
    //     + mic_bias bit 5 + mic_ptt bit 6.
    // mic_trs polarity inversion: wire bit set when tip is BIAS/PTT (!tipHot).
    // mic_bias polarity: 1 = bias on (no inversion).
    // mic_ptt polarity: direct — bit set when PTT is disabled at firmware,
    // matching Thetis console.cs:19764 [v2.10.3.13+501e3f51]:
    //   NetworkIO.SetMicPTT(Convert.ToInt32(mic_ptt_disabled));
    // From Thetis ChannelMaster/networkproto1.c:597-598 [v2.10.3.13+501e3f51]
    //   C1 = ... | ((prn->mic.mic_trs & 1) << 4) | ((prn->mic.mic_bias & 1) << 5)
    //           | ((prn->mic.mic_ptt & 1) << 6);
    out[1] = quint8((ctx.rxPreamp[0] ? 0x01 : 0)
                  | (ctx.rxPreamp[1] ? 0x02 : 0)
                  | (ctx.rxPreamp[2] ? 0x04 : 0)
                  | (ctx.rxPreamp[0] ? 0x08 : 0)             // bit3 = rx0 again (Thetis quirk)
                  | (!ctx.p1MicTipRing      ? 0x10 : 0x00)   // mic_trs (inverted) — 3M-1b G.3
                  | (ctx.p1MicBias          ? 0x20 : 0x00)   // mic_bias (no inversion) — 3M-1b G.4
                  | (ctx.p1MicPTTDisabled   ? 0x40 : 0x00)); // mic_ptt (direct, issue #182)
    // C2: line_in_gain (low 5 bits) | puresignal_run (bit 6).
    // From Thetis ChannelMaster/networkproto1.c:600 [v2.10.3.13]
    //   C2 = (prn->mic.line_in_gain & 0b00011111) | ((prn->puresignal_run & 1) << 6);
    out[2] = quint8((ctx.p1LineInGain & 0x1F)
                  | (ctx.p1PuresignalRun ? 0x40 : 0x00));
    // C3: user digital outputs, low 4 bits.
    // From Thetis ChannelMaster/networkproto1.c:601 [v2.10.3.13]
    //   C3 = prn->user_dig_out & 0b00001111;
    out[3] = quint8(ctx.p1UserDigOut & 0x0F);
    // canonical 5-bit ramdor encoding
    out[4] = quint8((ctx.rxStepAttn[0] & 0x1F) | 0x20);
}

// Bank 12 — Step ATT ADC1/2 + CW keyer
// Source: networkproto1.c:606-628 [@501e3f5]
//
// ADC1 carve-out: during MOX, force 0x1F UNLESS RedPitaya. Standard
// codec is non-RedPitaya; RedPitaya subclass overrides this method.
// Upstream inline attribution (networkproto1.c:612, preserved verbatim):
//   if (HPSDRModel == HPSDRModel_REDPITAYA) //[2.10.3.9]DH1KLM  //model needed as board type (prn->discovery.BoardType) is an OrionII
void P1CodecStandard::bank12(const CodecContext& ctx, quint8 out[5]) const
{
    out[0] = (ctx.mox ? 0x01 : 0x00) | 0x16;
    if (ctx.mox) {
        out[1] = 0x1F | 0x20;  // forced max
    } else {
        out[1] = quint8(ctx.rxStepAttn[1] & 0xFF) | 0x20;
    }
    out[2] = quint8((ctx.rxStepAttn[2] & 0x1F) | 0x20);
    bank12CwKeyer(ctx, out);
}

// Bank 12's CW keyer half: reverse paddles in C2 bit 6, speed and keyer mode
// in C3, weight and strict spacing in C4.
// From Thetis networkproto1.c:618-628 [v2.10.3.15]
//   C2 = (prn->adc[2].rx_step_attn & 0b00011111) | 0b00100000 |
//       ((prn->cw.rev_paddle & 1) << 6);
//
//   if (prn->cw.iambic == 0)
//       CWMode = 0b00000000;
//   else if (prn->cw.mode_b == 0)
//       CWMode = 0b01000000;
//   else
//       CWMode = 0b10000000;
//   C3 = (prn->cw.keyer_speed & 0b00111111) | CWMode;
//   C4 = (prn->cw.keyer_weight & 0b01111111) | ((prn->cw.strict_spacing) << 7);
void P1CodecStandard::bank12CwKeyer(const CodecContext& ctx, quint8 out[5])
{
    if (ctx.cw.reversePaddles) {
        out[2] = quint8(out[2] | 0x40);
    }
    quint8 cwMode = 0x00;
    const auto mode = static_cast<CwKeyerMode>(ctx.cw.keyerMode);
    if (mode == CwKeyerMode::Straight) {
        cwMode = 0x00;
    } else if (mode == CwKeyerMode::IambicA) {
        cwMode = 0x40;
    } else {
        cwMode = 0x80;
    }
    out[3] = quint8((ctx.cw.speedWpm & 0x3F) | cwMode);
    out[4] = quint8((ctx.cw.weight & 0x7F) | (ctx.cw.strictSpacing ? 0x80 : 0x00));
}

// =================================================================
// Phase 3M-4 Task 5: PureSignal DDC config — per-board branches
// =================================================================
//
// Verbatim port of the per-HpsdrModel branches in Thetis console.cs
// UpdateDDCs().  P1CodecStandard handles every model the codec selector
// routes through it (P1RadioConnection.cpp:1626 default branch):
//   - HPSDR (Atlas)                      -> no PS, return zeros
//   - HERMES, ANAN_G2E, ANAN10, ANAN100  -> psDdcConfigHermesClass
//   - ANAN10E, ANAN100B                  -> psDdcConfigHermesIIClass
//   - ANAN100D, ANAN200D, ORIONMKII,
//     ANAN7000D, ANAN8000D, ANAN_G2,
//     ANAN_G2_1K                         -> psDdcConfigG2Class
//
// AnvelinaPro3 overrides this method to delegate to psDdcConfigG2Class
// (Thetis groups it with G2-class at console.cs:8218).  RedPitaya
// overrides this method with its own branch (Thetis console.cs:8296).
//
// Source: Thetis console.cs:8186-8525 [v2.10.3.13]

PsDdcConfig P1CodecStandard::applyPureSignalDdcConfig(
    HPSDRModel model,
    bool psEnabled,
    bool diversityEnabled,
    bool moxState,
    int rx1Rate,
    int rx2Rate,
    bool rx2Enabled,
    quint8 adcCtrl1,
    quint8 adcCtrl2) const
{
    switch (model) {
        // From Thetis console.cs:8211-8218 [v2.10.3.13]
        case HPSDRModel::ANAN100D:
        case HPSDRModel::ANAN200D:
        case HPSDRModel::ORIONMKII:
        case HPSDRModel::ANAN7000D:
        case HPSDRModel::ANAN8000D:
        case HPSDRModel::ANAN_G2:
        case HPSDRModel::ANAN_G2_1K:
        case HPSDRModel::ANVELINAPRO3:  // AnvelinaPro3 also G2-class in Thetis switch
            return psDdcConfigG2Class(psEnabled, diversityEnabled, moxState,
                                      rx1Rate, rx2Rate, rx2Enabled,
                                      adcCtrl1, adcCtrl2);

        // From Thetis console.cs:8386-8389 [v2.10.3.15] //N1GP G2E added:
        //   case HPSDRModel.HERMES:
        //   case HPSDRModel.ANAN_G2E: //N1GP G2E added
        //   case HPSDRModel.ANAN10:
        //   case HPSDRModel.ANAN100:
        //       P1_rxcount = 4; nddc = 4;  (4-DDC Hermes-class branch)
        case HPSDRModel::HERMES:
        case HPSDRModel::ANAN10:
        case HPSDRModel::ANAN100:
            // Receiver counts from the TAPR Hermes release notes,
            // TAPR/OpenHPSDR-Firmware [@e7c6584] "Protocol 1/Hermes/previous
            // Hermes versions/Release notes_v1.3 to v3.1.txt": v1.4 added the
            // second receiver (lines 5-6), v2.0 has four (lines 48-50). v0.4
            // was a temporary predistortion build that already "assigned Tx
            // output to Rx5 input" (line 82). The 4 Jun 2014 build "Moved
            // PureSignal feedback to receivers 3 & 4 on Tx" (lines 95-97).
            // Both came after v1.x, so TAPR Hermes v1.x has no PureSignal
            // feedback. A radio with two receivers (hermesHasTwoReceivers:
            // codes 13 to 19, or a Hermes II board byte) gets the
            // two-receiver map (DDC0 and DDC1) so the frame matches the
            // receivers the radio has; on an ANAN-10E that map also carries
            // PureSignal.
            if (hermesHasTwoReceivers(model)) {
                return psDdcConfigHermesIIClass(psEnabled, diversityEnabled, moxState,
                                                rx1Rate, rx2Rate, rx2Enabled);
            }
            return psDdcConfigHermesClass(psEnabled, diversityEnabled, moxState,
                                          rx1Rate, rx2Rate, rx2Enabled);

        case HPSDRModel::ANAN_G2E:  // ANAN-G2E (HermesC10) //N1GP G2E added
            return psDdcConfigHermesClass(psEnabled, diversityEnabled, moxState,
                                          rx1Rate, rx2Rate, rx2Enabled);

        // From Thetis console.cs:8451-8452 [v2.10.3.13]
        case HPSDRModel::ANAN10E:
        case HPSDRModel::ANAN100B:
            return psDdcConfigHermesIIClass(psEnabled, diversityEnabled, moxState,
                                            rx1Rate, rx2Rate, rx2Enabled);

        // From Thetis console.cs:8523-8524 [v2.10.3.13]
        //   case HPSDRModel.HPSDR:
        //       break;
        // (no DDC config emitted for Atlas — no PS hardware)
        case HPSDRModel::HPSDR:
        // HERMESLITE handled by P1CodecHl2 override, not this codec.
        case HPSDRModel::HERMESLITE:
        // REDPITAYA handled by P1CodecRedPitaya override.
        case HPSDRModel::REDPITAYA:
        case HPSDRModel::FIRST:
        case HPSDRModel::LAST:
        default:
            return PsDdcConfig{};
    }
}

// G2-class branch — from Thetis console.cs:8211-8295 [v2.10.3.13]
//
// case HPSDRModel.ANAN100D:
// case HPSDRModel.ANAN200D:
// case HPSDRModel.ORIONMKII:
// case HPSDRModel.ANAN7000D:
// case HPSDRModel.ANAN8000D:
// case HPSDRModel.ANAN_G2:
// case HPSDRModel.ANAN_G2_1K:
// case HPSDRModel.ANVELINAPRO3:
//     P1_rxcount = 5;                     // RX5 used for puresignal feedback
//     nddc = 5;
//     ...
//
// `ps_rate` from cmaster.cs:424 [v2.10.3.13]: private static int ps_rate = 192000;
PsDdcConfig P1CodecStandard::psDdcConfigG2Class(
    bool psEnabled, bool diversityEnabled, bool moxState,
    int rx1Rate, int rx2Rate, bool rx2Enabled,
    quint8 adcCtrl1, quint8 adcCtrl2) const
{
    PsDdcConfig cfg;
    constexpr uint8_t DDC0 = 1, DDC1 = 2, DDC2 = 4, DDC3 = 8;
    constexpr int ps_rate = 192000;

    // From console.cs:8219-8220 [v2.10.3.13]
    cfg.p1RxCount = 5;
    cfg.nDdc      = 5;

    if (!moxState) {
        if (diversityEnabled) {
            // From Thetis console.cs:8232-8240 [v2.10.3.15]:
            //   P1_DDCConfig =
            //   DDCEnable = DDC0;
            // A chained assignment, so P1_DDCConfig = DDC0 = 1 (plan Task 11;
            // this read 0 before, taking the first line for a bare statement).
            cfg.p1DdcConfig = DDC0;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.rate[1]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = static_cast<uint8_t>(adcCtrl1 & 0xff);
            cfg.cntrl2      = static_cast<uint8_t>(adcCtrl2 & 0x3f);
        } else {
            // From console.cs:8233-8242 [v2.10.3.13]
            cfg.p1DdcConfig = 1;
            cfg.ddcEnable   = DDC2;
            cfg.syncEnable  = 0;
            // From console.cs:8238 [v2.10.3.13]: if (p1) Rate[0] = rx1_rate;  // [2.10.3.13]MW0LGE p1 !
            // P1CodecStandard only runs in Protocol 1 path → p1 == true → set Rate[0]
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.rate[2]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = static_cast<uint8_t>(adcCtrl1 & 0xff);
            cfg.cntrl2      = static_cast<uint8_t>(adcCtrl2 & 0x3f);
        }
    } else {
        if (!diversityEnabled && !psEnabled) {
            // From console.cs:8246-8255 [v2.10.3.13]
            cfg.p1DdcConfig = 1;
            cfg.ddcEnable   = DDC2;
            cfg.syncEnable  = 0;
            // [2.10.3.13]MW0LGE p1 !
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.rate[2]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = static_cast<uint8_t>(adcCtrl1 & 0xff);
            cfg.cntrl2      = static_cast<uint8_t>(adcCtrl2 & 0x3f);
        } else if (!diversityEnabled && psEnabled) {
            // From console.cs:8256-8266 [v2.10.3.13]
            cfg.p1DdcConfig = 3;
            cfg.ddcEnable   = static_cast<uint8_t>(DDC0 + DDC2);
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = ps_rate;
            cfg.rate[1]     = ps_rate;
            cfg.rate[2]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = static_cast<uint8_t>((adcCtrl1 & 0xf3) | 0x08);
            cfg.cntrl2      = static_cast<uint8_t>(adcCtrl2 & 0x3f);

            // Phase 3M-4 mi0bot audit: PS DDC pair indices for nddc=5
            // (G2-class P1 — Orion/MKII/ANAN-7000D/8000D/G2/G2_1K/AnvelinaPro3
            // running in P1 mode, rare).
            //
            // From mi0bot networkproto1.c:388-392 [v2.10.3.13-beta2]
            // MetisReadThreadMainLoop case 5:
            //   case 5:
            //       twist(spr, 0, 1, 0);           // DDC0+DDC1 → source 0 (synchronous, NOT PS)
            //       twist(spr, 3, 4, 1);           // DDC3+DDC4 → source 1 (PS pair!)
            //       xrouter(0, 0, 2, spr, prn->RxBuff[2]);  // DDC2 → source 2 (main RX)
            //
            // Plus mi0bot console.cs:8710-8714 [v2.10.3.13-beta2] GetDDC()
            // Orion-class P1 PS-MOX (tot=5):
            //   rx1 = 0; rx2 = 2; psrx = 3; pstx = 4;
            cfg.psFbDdc  = 3;
            cfg.txMonDdc = 4;
        } else if (diversityEnabled && psEnabled) {
            // From console.cs:8267-8277 [v2.10.3.13]
            cfg.p1DdcConfig = 3;
            cfg.ddcEnable   = static_cast<uint8_t>(DDC0 + DDC2);
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = ps_rate;
            cfg.rate[1]     = ps_rate;
            cfg.rate[2]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = static_cast<uint8_t>((adcCtrl1 & 0xf3) | 0x08);
            cfg.cntrl2      = static_cast<uint8_t>(adcCtrl2 & 0x3f);

            // Same PS DDC layout as the !diversity && PS branch above —
            // diversity affects only the routing of RX1+RX2 audio paths,
            // not the PS feedback DDC indices.
            cfg.psFbDdc  = 3;
            cfg.txMonDdc = 4;
        } else {
            // diversity_enabled && !puresignal_enabled
            // From console.cs:8278-8287 [v2.10.3.13]
            cfg.p1DdcConfig = 2;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.rate[1]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = static_cast<uint8_t>(adcCtrl1 & 0xff);
            cfg.cntrl2      = static_cast<uint8_t>(adcCtrl2 & 0x3f);
        }
    }

    // From console.cs:8290-8294 [v2.10.3.13]
    if (rx2Enabled) {
        cfg.ddcEnable = static_cast<uint8_t>(cfg.ddcEnable + DDC3);
        cfg.rate[3]   = static_cast<uint32_t>(rx2Rate);
    }

    return cfg;
}

// HERMES-class branch — from Thetis console.cs:8378-8449 [v2.10.3.13]
//
// case HPSDRModel.HERMES:
// case HPSDRModel.ANAN10:
// case HPSDRModel.ANAN100:
//     P1_rxcount = 4;                     // RX4 used for puresignal feedback
//     nddc = 4;
//     ...
//
// `ps_rate` from cmaster.cs:424 [v2.10.3.13]: private static int ps_rate = 192000;
PsDdcConfig P1CodecStandard::psDdcConfigHermesClass(
    bool psEnabled, bool diversityEnabled, bool moxState,
    int rx1Rate, int rx2Rate, bool rx2Enabled) const
{
    PsDdcConfig cfg;
    constexpr uint8_t DDC0 = 1, DDC1 = 2;
    constexpr int ps_rate = 192000;

    // From console.cs:8381-8382 [v2.10.3.13]
    cfg.p1RxCount = 4;
    cfg.nDdc      = 4;

    if (!moxState) {
        if (!diversityEnabled) {
            // From console.cs:8385-8398 [v2.10.3.13]
            cfg.p1DdcConfig = 4;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = 0;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = 0;
            cfg.cntrl2      = 0;

            if (rx2Enabled) {
                cfg.ddcEnable = static_cast<uint8_t>(cfg.ddcEnable + DDC1);
                cfg.rate[1]   = static_cast<uint32_t>(rx2Rate);
            }
        } else {
            // From console.cs:8400-8409 [v2.10.3.13]
            cfg.p1DdcConfig = 5;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.rate[1]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = 0;
            cfg.cntrl2      = 0;
        }
    } else {
        if (!diversityEnabled && !psEnabled) {
            // From console.cs:8413-8426 [v2.10.3.13]
            cfg.p1DdcConfig = 4;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = 0;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = 0;
            cfg.cntrl2      = 0;

            if (rx2Enabled) {
                cfg.ddcEnable = static_cast<uint8_t>(cfg.ddcEnable + DDC1);
                cfg.rate[1]   = static_cast<uint32_t>(rx2Rate);
            }
        } else if (diversityEnabled && !psEnabled) {
            // From console.cs:8428-8437 [v2.10.3.13]
            cfg.p1DdcConfig = 5;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.rate[1]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = 0;
            cfg.cntrl2      = 0;
        } else { // transmitting and PS is ON
            // From console.cs:8438-8447 [v2.10.3.13]
            //   else // transmitting and PS is ON
            //   {
            //       P1_DDCConfig = 6;
            //       DDCEnable = DDC0;
            //       SyncEnable = DDC1;
            //       Rate[0] = ps_rate;
            //       Rate[1] = ps_rate;
            //       cntrl1 = 4;
            //       cntrl2 = 0;
            //   }
            cfg.p1DdcConfig = 6;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = ps_rate;
            cfg.rate[1]     = ps_rate;
            cfg.cntrl1      = 4;
            cfg.cntrl2      = 0;

            // Phase 3M-4 mi0bot audit: PS DDC pair indices for HERMES /
            // ANAN-10 / ANAN-100 (nddc=4 family — same as HL2).
            //
            // From mi0bot ChannelMaster/networkproto1.c:383-387
            // [v2.10.3.13-beta2] MetisReadThreadMainLoop case 4 (also
            // appears at 549-553 in the HL2 read loop, byte-identical):
            //   xrouter(0, 0, 0, spr, prn->RxBuff[0]);   // DDC0 → main RX
            //   twist(spr, 2, 3, 1);                      // DDC2+DDC3 → PS pair
            //   xrouter(0, 0, 2, spr, prn->RxBuff[1]);    // DDC1 → secondary RX
            //
            // Plus mi0bot console.cs:8757-8762 [v2.10.3.13-beta2] GetDDC()
            // Hermes P1 PS-MOX (tot=5: MOX=1, Diversity=0, PS=1):
            //   rx1 = 0; rx2 = 1; psrx = 2; pstx = 3;
            //
            // Same DDC layout as HL2 — the cntrl1=4 ADC routing puts the
            // PS feedback on slots 2 (loopback) + 3 (TX monitor).
            cfg.psFbDdc  = 2;
            cfg.txMonDdc = 3;
        }
    }

    return cfg;
}

// HermesII-class branch — from Thetis console.cs:8451-8521 [v2.10.3.13]
//
// case HPSDRModel.ANAN10E:
// case HPSDRModel.ANAN100B:
//     P1_rxcount = 2;                     // RX2 used for puresignal feedback
//     nddc = 2;
//     ...
//
// `ps_rate` from cmaster.cs:424 [v2.10.3.13]: private static int ps_rate = 192000;
PsDdcConfig P1CodecStandard::psDdcConfigHermesIIClass(
    bool psEnabled, bool diversityEnabled, bool moxState,
    int rx1Rate, int rx2Rate, bool rx2Enabled) const
{
    PsDdcConfig cfg;
    constexpr uint8_t DDC0 = 1, DDC1 = 2;
    constexpr int ps_rate = 192000;

    // From console.cs:8453-8454 [v2.10.3.13]
    cfg.p1RxCount = 2;
    cfg.nDdc      = 2;

    if (!moxState) {
        if (!diversityEnabled) {
            // From console.cs:8457-8470 [v2.10.3.13]
            cfg.p1DdcConfig = 4;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = 0;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = 0;
            cfg.cntrl2      = 0;

            if (rx2Enabled) {
                cfg.ddcEnable = static_cast<uint8_t>(cfg.ddcEnable + DDC1);
                cfg.rate[1]   = static_cast<uint32_t>(rx2Rate);
            }
        } else {
            // From console.cs:8472-8481 [v2.10.3.13]
            cfg.p1DdcConfig = 5;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.rate[1]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = 0;
            cfg.cntrl2      = 0;
        }
    } else {
        if (!diversityEnabled && !psEnabled) {
            // From console.cs:8485-8498 [v2.10.3.13]
            cfg.p1DdcConfig = 4;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = 0;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = 0;
            cfg.cntrl2      = 0;

            if (rx2Enabled) {
                cfg.ddcEnable = static_cast<uint8_t>(cfg.ddcEnable + DDC1);
                cfg.rate[1]   = static_cast<uint32_t>(rx2Rate);
            }
        } else if (diversityEnabled && !psEnabled) {
            // From console.cs:8500-8509 [v2.10.3.13]
            cfg.p1DdcConfig = 5;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = static_cast<uint32_t>(rx1Rate);
            cfg.rate[1]     = static_cast<uint32_t>(rx1Rate);
            cfg.cntrl1      = 0;
            cfg.cntrl2      = 0;
        } else { // transmitting and PS is ON
            // From console.cs:8520-8529 [v2.10.3.13]:
            //   else // transmitting and PS is ON
            //   {
            //       P1_DDCConfig = 5;
            //       DDCEnable = DDC0;
            //       SyncEnable = DDC1;
            //       Rate[0] = ps_rate;
            //       Rate[1] = ps_rate;
            //       cntrl1 = 4;
            //       cntrl2 = 0;
            //   }
            //
            // Source-faithful. Note that on P1 this cfg.cntrl1 is a
            // P2-side value that maps to prn->rx[i].rx_adc via Thetis
            // SetADC_cntrl1 (netInterface.c:949-962 [v2.10.3.13]). The
            // P1 wire bank-4 C1/C2 bytes come from the SEPARATE
            // `P1_adc_cntrl` global instead (networkproto1.c:519-520
            // [v2.10.3.13]), which is set only by SetADC_cntrl_P1
            // (netInterface.c:992-996) — independent of UpdateDDCs.
            // NereusSDR carries the P1 wire value via
            // P1RadioConnection::m_p1AdcCntrl → CodecContext::p1AdcCntrl,
            // with a board-aware default (0 for 1-ADC, 4 for 2-ADC) set
            // in applyBoardQuirks(). See CodecContext.h::p1AdcCntrl for
            // the full conflation history.
            //
            // Before 2026-05-17, NereusSDR P1 codecs read this cfg.cntrl1
            // on the wire (a port-fidelity bug). A 2026-05-09 empirical
            // override forced cfg.cntrl1=0 here because observed Thetis
            // wire on a friend's ANAN-10E was 0; the override is no
            // longer required now that the wire byte is correctly
            // sourced from m_p1AdcCntrl (which defaults to 0 for
            // HermesII via applyBoardQuirks()).
            cfg.p1DdcConfig = 5;
            cfg.ddcEnable   = DDC0;
            cfg.syncEnable  = DDC1;
            cfg.rate[0]     = ps_rate;
            cfg.rate[1]     = ps_rate;
            cfg.cntrl1      = 4;   // source-faithful; not on P1 wire
            cfg.cntrl2      = 0;

            // Phase 3M-4 mi0bot audit: PS DDC pair indices for HermesII /
            // ANAN-10E / ANAN-100B (nddc=2 family).
            //
            // From mi0bot ChannelMaster/networkproto1.c:380-381
            // [v2.10.3.13-beta2] MetisReadThreadMainLoop case 2:
            //   case 2:
            //       twist(spr, 0, 1, 0);     // DDC0+DDC1 → PS pair (source 0)
            //       break;
            //
            // Plus mi0bot console.cs:8798-8800 [v2.10.3.13-beta2] GetDDC()
            // HermesII P1 PS-MOX (tot=5: MOX=1, Diversity=0, PS=1):
            //   psrx = 0;  pstx = 1;
            //
            // The bank-2/3 freq override (commit `9bde052`) forces DDC0+DDC1
            // to TX freq during PS-MOX, so DDC0 = PS feedback, DDC1 = TX
            // monitor.  These match the global cmaster.cs:533-534 stream
            // convention, but they are this branch's real values and must be
            // written here: PsDdcConfig defaults the pair to -1 (no PS pair),
            // so an unassigned field would leave PureSignal unrouted on this
            // family rather than falling back to (0, 1).
            cfg.psFbDdc  = 0;
            cfg.txMonDdc = 1;
        }
    }

    return cfg;
}

// =================================================================
// P1CodecStandard::applyDdcAssignment - per-model Protocol 1 layout
// =================================================================
//
// Plan Task 11 (Phase 3F design section 16.3.2): every Protocol 1 model
// gets Thetis's receiver layout for its own model. Before this the codec
// ported only the Hermes-class branch and served it to the HermesII and
// Orion-class models too.
//
// Three Thetis sources decide the layout, and all three are ported here:
//
//   console.cs UpdateDDCs [v2.10.3.15] gives P1_DDCConfig, DDCEnable,
//     SyncEnable, Rate[0..3], cntrl1/cntrl2, P1_diversity, P1_rxcount and
//     nddc per model and per PureSignal / diversity / MOX state.
//   console.cs GetDDC, Protocol 1 half [v2.10.3.15], gives the frame slot
//     each receiver reads and the PureSignal pair.
//   cmaster.cs CMLoadRouterAll, Protocol 1 half [v2.10.3.15], with the
//     slot pairing in networkproto1.c MetisReadThreadMainLoop, is what
//     actually hands slots to RX1, RX2 and PureSignal.
//
// streamDdc, psFwdDdc and psRevDdc are FRAME SLOT numbers: the index of the
// receiver inside the Protocol 1 EP6 frame, which is also the index
// P1RadioConnection emits with iqDataReceived. They are GetDDC's Protocol 1
// numbers, not UpdateDDCs's Protocol 2-style DDC numbers (on the Orion class
// UpdateDDCs enables "DDC2" for RX1, while the frame carries RX1 in slot 0).
// DDCEnable, SyncEnable and Rate[] keep UpdateDDCs's own numbering, as
// Thetis passes them to NetworkIO; on Protocol 1 none of them reaches the
// wire (Protocol1DDCConfig stores P1_DDCConfig and nothing reads it,
// netInterface.c:1249-1255 [v2.10.3.15]).
//
// The PureSignal pair here is the one applyPureSignalDdcConfig emits for
// the same model, which is the pair P1RadioConnection latches for its EP6
// paired emit; tst_p1_ddc_layout_per_model checks both halves together.
//
// Models this class does not otherwise name (FIRST in a bare test context,
// HPSDR) keep the Hermes-class layout, as before. Thetis's UpdateDDCs gives
// HPSDR (Atlas) nothing at all (`case HPSDRModel.HPSDR: break;`,
// console.cs:8533-8534 [v2.10.3.15]); an all-idle layout would suspend
// every Atlas slice, so the Hermes layout stays until the Atlas is benched.
DdcAssignment P1CodecStandard::applyDdcAssignment(
    const CodecContext& ctx,
    const std::array<SliceConfig, 5>& slices) const
{
    switch (ctx.model) {
        // From Thetis console.cs:8220-8227 [v2.10.3.15]:
        //   case HPSDRModel.ANAN100D:
        //   case HPSDRModel.ANAN200D:
        //   case HPSDRModel.ORIONMKII:
        //   case HPSDRModel.ANAN7000D:
        //   case HPSDRModel.ANAN8000D:
        //   case HPSDRModel.ANAN_G2:
        //   case HPSDRModel.ANAN_G2_1K:
        //   case HPSDRModel.ANVELINAPRO3:
        case HPSDRModel::ANAN100D:
        case HPSDRModel::ANAN200D:
        case HPSDRModel::ORIONMKII:
        case HPSDRModel::ANAN7000D:
        case HPSDRModel::ANAN8000D:
        case HPSDRModel::ANAN_G2:
        case HPSDRModel::ANAN_G2_1K:
        case HPSDRModel::ANVELINAPRO3:
            return ddcAssignmentOrionClass(ctx, slices, /*redPitaya=*/false);

        // From Thetis console.cs:8305 [v2.10.3.15]:
        //   case HPSDRModel.REDPITAYA: //DH1KLM
        case HPSDRModel::REDPITAYA:
            return ddcAssignmentOrionClass(ctx, slices, /*redPitaya=*/true);

        // From Thetis console.cs:8461-8464 [v2.10.3.15]:
        //   case HPSDRModel.ANAN10E:
        //   case HPSDRModel.ANAN100B:
        //       P1_rxcount = 2;                     // RX2 used for puresignal feedback
        //       nddc = 2;
        case HPSDRModel::ANAN10E:
        case HPSDRModel::ANAN100B:
            return ddcAssignmentHermesIIClass(ctx, slices);

        // From Thetis console.cs:8387-8392 [v2.10.3.15]:
        //   case HPSDRModel.HERMES:
        //   case HPSDRModel.ANAN_G2E: //N1GP G2E added
        //   case HPSDRModel.ANAN10:
        //   case HPSDRModel.ANAN100:
        //       P1_rxcount = 4;                     // RX4 used for puresignal feedback
        //       nddc = 4;
        // A radio with two receivers (hermesHasTwoReceivers). Same gate as
        // applyPureSignalDdcConfig, so the frame count and the pair agree.
        case HPSDRModel::HERMES:
        case HPSDRModel::ANAN10:
        case HPSDRModel::ANAN100:
            if (hermesHasTwoReceivers(ctx.model)) {
                return ddcAssignmentHermesIIClass(ctx, slices);
            }
            return ddcAssignmentHermesClass(ctx, slices);

        // ANAN_G2E (console.cs:8388 above) keeps the four-receiver map.
        default:
            return ddcAssignmentHermesClass(ctx, slices);
    }
}

// =================================================================
// P1CodecStandard::hermesHasTwoReceivers - Hermes models on two receivers
// =================================================================
//
// NereusSDR-original rule; Thetis has none. Thetis picks the receiver map
// from the model the operator chose (clsHardwareSpecific.cs:87-120
// [v2.10.3.15] sets HardwareSpecific.Hardware from the model), so HERMES,
// ANAN10 and ANAN100 always ask for four receivers (console.cs:8387-8392
// [v2.10.3.15]) and only ANAN10E / ANAN100B ask for two (console.cs:8461-8464
// [v2.10.3.15]). The discovery board byte only drives a mismatch warning
// (NetworkIO.cs:160-185 [v2.10.3.15], //[2.10.3.9]MW0LGE added board check,
// issue icon shown in setup), and that warning accepts a Hermes or a Hermes II
// board for all four ANAN models.
//
// Two-receiver firmware with a HERMES / ANAN10 / ANAN100 model set therefore
// gets a four-receiver request in Thetis, an upstream bug fixed here. The
// radio runs only two receivers, so PureSignal reads slots that hold no DAC.
// Two ways it happens:
//
// 1. A Hermes II board (discovery board byte 2) set as an ANAN-10 or ANAN-100.
//    piHPSDR gives that board byte two receivers with the PureSignal pair on
//    RX1 and RX2:
//      From piHPSDR src/old_discovery.c:342-343 [@4aa95c5]
//        case DEVICE_HERMES2: name "Hermes2 (Anan-10E/100B)"
//      From piHPSDR src/old_protocol.c:825-826, 864-865, 969-970 [@4aa95c5]
//        case DEVICE_HERMES2: ret = 0;   (rx feedback channel)
//        case DEVICE_HERMES2: ret = 1;   (tx feedback channel)
//        case DEVICE_HERMES2:
//          ret = 2; // TX feedback hard-wired to RX2
//
// 2. ANAN-10E firmware from TAPR reports a HERMES board byte (1), not 2, so
//    NereusSDR offers it as a HERMES and the operator may keep that, or pick
//    ANAN-10 / ANAN-100. Each archived 10E build reports its version as the
//    firmware code, sends 0x01 as the board byte, runs two receivers, and
//    feeds RX2 from the transmit DAC during PureSignal:
//      From TAPR OpenHPSDR-Firmware "Protocol 1/ANAN-10E & 100B/
//      Hermes10E_v1.5.qar" [@e7c6584]
//        Hermes.v:260   parameter  Hermes_serialno = 8'd15;
//        Hermes.v:1072  localparam NR = 2; // number of receivers to implement
//        Hermes.v:1135  assign select_input = (FPGA_PTT & PureSignal_enable) ?  temp_DACD : temp_ADC;
//        Tx_MAC.v:1058-1059  send 50 x 0x01s *** tidy code, Hermes ID for PC code.
//      The v1.3 and v1.4 archives in "previous ANAN-10E versions" carry
//      Hermes_serialno 8'd13 and 8'd14 with the same NR = 2 and the same
//      board byte. v1.2 ("ANAN-10E release notes.txt":1-2) has no archive,
//      so its code is not known and it is not covered: an operator with it
//      picks ANAN-10E, as in Thetis.
//    piHPSDR knows this case and gives a Hermes board an "Anan-10E/100B"
//    switch for it:
//      From piHPSDR src/radio.c:158-165 [@4aa95c5]
//        // if anan10E is set, we have a limited-capacity HERMES board
//        // with 2 RX channels max, and the PureSignal TX DAC feedback
//        // is hard-coded to RX2, while for the PureSignal RX feedback
//        // one must use RX1. This is the case for Anan-10E and Anan-100B
//        // radios.
//      From piHPSDR src/old_protocol.c:828-830 [@4aa95c5]
//        case DEVICE_HERMES:
//          // Note Anan-10E and Anan-100B behave like HERMES2
//          ret = anan10E ? 0 : 2;
//    deskHPSDR keeps the same switch (src/old_protocol.c:1351-1353 [@f3d857c]).
//
// NereusSDR needs no switch: codes 13 to 19 on a Hermes board byte are all
// two-receiver firmware or older. TAPR's Hermes notes ("Protocol 1/Hermes/
// previous Hermes versions/Release notes_v1.3 to v3.1.txt" [@e7c6584]) give
// v1.3 one receiver (line 3), add the second at v1.4 (lines 5-6), keep two
// through v1.9 (lines 36-38) and go to four at v2.0 (lines 48-50). No Hermes
// v1.x has a PureSignal feedback path, so on a real Hermes at those codes the
// two-receiver map only makes the receive frame match the radio. Code 13 is
// also Hermes v1.3, which has one receiver; two is no worse for it than the
// four Thetis asks for. The notes also name two Nov 2012 working builds,
// v4.5 (four receivers) and v4.6 (two), renamed v2.0 two days later (lines
// 39-50); no Hermes v4.x archive exists at the pin, so code 46 keeps four. From code 20
// up a Hermes board runs four or more receivers and keeps Thetis's map:
// Hermes v2.9 (Hermes_v2.9.qar, Hermes.v:1240 NR = 4, :1319 the DAC into RX4
// while PureSignal transmits) and the ANAN-10/100 build v3.2b
// (Hermes10_v3.2b.qar, Hermes.v:358 code 32, :1305 NR = 4).
//
// Both kinds of firmware switch the DAC in only while the PureSignal bit is
// set (bank 11 C2 bit 6, which bank11 sends from p1PuresignalRun):
//   From TAPR Hermes10E_v1.5.qar Hermes.v:1779 [@e7c6584]
//     PureSignal_enable <= IF_Rx_ctrl_2[6];		// decode what data to input to Rx2 during Tx; 0 = temp_ADC, 1 = DACD
// and need the host to tune both receivers to the transmit frequency, which
// the nddc == 2 branch of banks 2 and 3 does (networkproto1.c:484-511
// [v2.10.3.15]).
//
// An operator who sets ANAN-10E or ANAN-100B gets the two-receiver map on
// any board, as in Thetis, from those models' own switch cases.
bool P1CodecStandard::hermesHasTwoReceivers(HPSDRModel model) const
{
    switch (model) {
        case HPSDRModel::HERMES:
        case HPSDRModel::ANAN10:
        case HPSDRModel::ANAN100:
            break;
        default:
            return false;
    }
    if (m_discoveredBoard == HPSDRHW::HermesII) {
        return true;
    }
    return m_protocol1FirmwareVersion >= kFirstTwoReceiverHermesCode
        && m_protocol1FirmwareVersion < kFirstFourReceiverHermesCode;
}

// -----------------------------------------------------------------
// Hermes class: HERMES, ANAN10, ANAN100, ANAN_G2E (nddc 4)
// -----------------------------------------------------------------
//
// UpdateDDCs, from Thetis console.cs:8393-8458 [v2.10.3.15]:
//   if (!_mox) {
//       if (!diversity_enabled) {
//           P1_DDCConfig = 4; DDCEnable = DDC0; SyncEnable = 0;
//           Rate[0] = rx1_rate; cntrl1 = 0; cntrl2 = 0;
//           if (rx2_enabled) { DDCEnable += DDC1; Rate[1] = rx2_rate; }
//       } else {
//           P1_DDCConfig = 5; DDCEnable = DDC0; SyncEnable = DDC1;
//           Rate[0] = rx1_rate; Rate[1] = rx1_rate; cntrl1 = 0; cntrl2 = 0;
//       }
//   } else {
//       if (!diversity_enabled && !puresignal_enabled) { ...as !_mox plain... }
//       else if (diversity_enabled && !puresignal_enabled) { ...as !_mox diversity... }
//       else { // transmitting and PS is ON
//           P1_DDCConfig = 6; DDCEnable = DDC0; SyncEnable = DDC1;
//           Rate[0] = ps_rate; Rate[1] = ps_rate; cntrl1 = 4; cntrl2 = 0;
//       }
//   }
//
// Frame slots, from Thetis console.cs:8704-8745 [v2.10.3.15] GetDDC(),
// Protocol 1:
//   case HPSDRHW.Hermes: // ANAN-10 ANAN-100 Heremes (4 adc)
//   case HPSDRHW.HermesC10: // ANAN-G2E //N1GP G2E added (HermesC10)
//   every case: rx1 = 0; rx2 = 1;   cases 5 and 7 also psrx = 2; pstx = 3;
// and the router agrees: slot 0 to RX1 and slot 1 to RX2 in every state,
// slots 2 + 3 to PureSignal at PS + MOX (cmaster.cs:684-706 [v2.10.3.15],
// FOUR_DDC table, `case HPSDRModel.ANAN_G2E: //N1GP G2E added`).
//
// Phase 3F extension (NereusSDR): streams 2 and 3 ride slots 2 and 3 in
// plain receive, where the PureSignal pair is not running. They get nothing
// while PureSignal transmits (the pair) and under diversity, as before.
// Stream 4 has no slot (nddc 4).
DdcAssignment P1CodecStandard::ddcAssignmentHermesClass(
    const CodecContext& ctx,
    const std::array<SliceConfig, 5>& slices) const
{
    // DDC0=1, DDC1=2 from Thetis console.cs:8199 [v2.10.3.15]
    static constexpr int kDDC0 = 1;
    static constexpr int kDDC1 = 2;
    // ps_rate = cmaster.PSrate default from Thetis cmaster.cs:425 [v2.10.3.15]
    static constexpr int kPsRate = 192000;

    DdcAssignment a{};
    // From Thetis console.cs:8391-8392 [v2.10.3.15] //N1GP G2E added (case label 8388)
    a.p1RxCount = 4;
    a.nDdc      = 4;
    // From Thetis console.cs:8216 [v2.10.3.15]:
    //   if (diversity_enabled) P1_diversity = 1;
    a.p1Diversity = ctx.diversity ? 1 : 0;

    const int  rx1Rate = slices[0].live ? slices[0].sampleRateHz : 0;
    const int  rx2Rate = slices[1].live ? slices[1].sampleRateHz : 0;
    const bool rx2Live = slices[1].live;
    const bool psTransmit = ctx.mox && ctx.puresignalRun;



    // GetDDC: rx1 = 0 and rx2 = 1 in every state on this hardware.
    if (slices[0].live) { a.streamDdc[0] = 0; }
    if (rx2Live)        { a.streamDdc[1] = 1; }

    if (psTransmit) {
        // From Thetis console.cs:8449-8457 [v2.10.3.15] (transmitting and PS is ON)
        a.p1DdcConfig = 6;
        a.ddcEnable   = kDDC0;
        a.syncEnable  = kDDC1;
        a.rate[0]     = kPsRate;
        a.rate[1]     = kPsRate;
        a.adcCtrl1    = 4;
        a.adcCtrl2    = 0;
        // From Thetis ChannelMaster/networkproto1.c:380-384 [v2.10.3.15]:
        //   case 4:
        //       xrouter(0, 0, 0, spr, prn->RxBuff[0]);
        //       twist(spr, 2, 3, 1);
        //       xrouter(0, 0, 2, spr, prn->RxBuff[1]);
        // GetDDC cases 5 and 7: psrx = 2; pstx = 3.
        a.psFwdDdc = 2;
        a.psRevDdc = 3;
        return a;
    }

    if (ctx.diversity) {
        // From Thetis console.cs:8411-8419 / 8439-8447 [v2.10.3.15]
        a.p1DdcConfig = 5;
        a.ddcEnable   = kDDC0;
        a.syncEnable  = kDDC1;
        a.rate[0]     = rx1Rate;
        a.rate[1]     = rx1Rate;
        a.adcCtrl1    = 0;
        a.adcCtrl2    = 0;
        return a;
    }

    // From Thetis console.cs:8397-8409 / 8425-8437 [v2.10.3.15] (plain receive)
    a.p1DdcConfig = 4;
    a.ddcEnable   = kDDC0;
    a.syncEnable  = 0;
    a.rate[0]     = rx1Rate;
    a.adcCtrl1    = 0;
    a.adcCtrl2    = 0;
    if (rx2Live) {
        a.ddcEnable += kDDC1;
        a.rate[1]    = rx2Rate;
    }
    for (int st = 2; st <= 3; ++st) {
        if (slices[st].live) {
            a.ddcEnable     |= (1 << st);
            a.rate[st]       = slices[st].sampleRateHz;
            a.streamDdc[st]  = st;
        }
    }
    return a;
}

// -----------------------------------------------------------------
// HermesII class: ANAN10E, ANAN100B (nddc 2)
// -----------------------------------------------------------------
//
// UpdateDDCs, from Thetis console.cs:8465-8531 [v2.10.3.15]: the Hermes
// body except that PureSignal transmit is P1_DDCConfig = 5 (not 6):
//   else // transmitting and PS is ON
//   {
//       P1_DDCConfig = 5; DDCEnable = DDC0; SyncEnable = DDC1;
//       Rate[0] = ps_rate; Rate[1] = ps_rate; cntrl1 = 4; cntrl2 = 0;
//   }
//
// Frame slots, from Thetis console.cs:8746-8779 [v2.10.3.15] GetDDC(),
// Protocol 1:
//   case HPSDRHW.HermesII: // ANAN-10E ANAN-100B HeremesII (2 adc)
//   cases 0-4 and 6: rx1 = 0; rx2 = 1;
//   cases 5 and 7 (PureSignal transmitting): psrx = 0; pstx = 1;
// The frame carries only slots 0 and 1, and while PureSignal transmits both
// are tuned to the TX frequency (networkproto1.c:484-511 [v2.10.3.15]).
//
// Deliberate divergence: under PureSignal transmit NereusSDR gives neither
// user stream a slot, so both slices suspend, as Protocol 2 Hermes does
// (Phase 3F design section 16.3.2). Thetis's router also hands the two
// slots to RX1 and RX2 there for the panadapter, from Thetis
// cmaster.cs:664-682 [v2.10.3.15] (TWO_DDC table, second call):
//   0, 0, 0, 0, 0, 2, 0, 2      // DDC0+DDC1, port 1035, Call 1 Sends TX_freq data to both RX //MW0LGE_21d DUP on top panadaptor (Warren provided info)
//   0, 0, 0, 0, 0, 2, 0, 2      // DDC0+DDC1, port 1035, Call 1 Sends TX_freq data to both RX //MW0LGE_21d DUP on top panadaptor (Warren provided info), // MW0LGE [2.9.0.8] from Warren, change 3's to 2's
//   LoadRouterAll((void*)0, 0, 1, /*1*/2, 8, pstreams, pfunction, pcallid); //MW0LGE_21d DUP on top panadaptor (Warren provided info)
// In NereusSDR that would put the PureSignal feedback through slice A's
// demodulator and onto its speakers (the 2026-07-31 bench report recorded
// in RadioModel::publishDdcAssignment), so it is not followed.
DdcAssignment P1CodecStandard::ddcAssignmentHermesIIClass(
    const CodecContext& ctx,
    const std::array<SliceConfig, 5>& slices) const
{
    // DDC0=1, DDC1=2 from Thetis console.cs:8199 [v2.10.3.15]
    static constexpr int kDDC0 = 1;
    static constexpr int kDDC1 = 2;
    // ps_rate = cmaster.PSrate default from Thetis cmaster.cs:425 [v2.10.3.15]
    static constexpr int kPsRate = 192000;

    DdcAssignment a{};
    // From Thetis console.cs:8463-8464 [v2.10.3.15]
    a.p1RxCount = 2;
    a.nDdc      = 2;
    // From Thetis console.cs:8216 [v2.10.3.15]:
    //   if (diversity_enabled) P1_diversity = 1;
    a.p1Diversity = ctx.diversity ? 1 : 0;

    const int  rx1Rate = slices[0].live ? slices[0].sampleRateHz : 0;
    const int  rx2Rate = slices[1].live ? slices[1].sampleRateHz : 0;
    const bool rx2Live = slices[1].live;

    if (ctx.mox && ctx.puresignalRun) {
        // From Thetis console.cs:8521-8529 [v2.10.3.15] (transmitting and PS is ON)
        a.p1DdcConfig = 5;
        a.ddcEnable   = kDDC0;
        a.syncEnable  = kDDC1;
        a.rate[0]     = kPsRate;
        a.rate[1]     = kPsRate;
        a.adcCtrl1    = 4;
        a.adcCtrl2    = 0;
        // From Thetis ChannelMaster/networkproto1.c:378-379 [v2.10.3.15]:
        //   case 2:
        //       twist(spr, 0, 1, 0);
        // GetDDC cases 5 and 7: psrx = 0; pstx = 1. Same pair
        // psDdcConfigHermesIIClass emits.
        a.psFwdDdc = 0;
        a.psRevDdc = 1;
        // Both user streams stay -1 (the divergence above).
        return a;
    }

    // GetDDC cases 0-4 and 6: rx1 = 0; rx2 = 1.
    if (slices[0].live) { a.streamDdc[0] = 0; }
    if (rx2Live)        { a.streamDdc[1] = 1; }

    if (ctx.diversity) {
        // From Thetis console.cs:8483-8491 / 8511-8519 [v2.10.3.15]
        a.p1DdcConfig = 5;
        a.ddcEnable   = kDDC0;
        a.syncEnable  = kDDC1;
        a.rate[0]     = rx1Rate;
        a.rate[1]     = rx1Rate;
        a.adcCtrl1    = 0;
        a.adcCtrl2    = 0;
        return a;
    }

    // From Thetis console.cs:8469-8481 / 8497-8509 [v2.10.3.15] (plain receive)
    a.p1DdcConfig = 4;
    a.ddcEnable   = kDDC0;
    a.syncEnable  = 0;
    a.rate[0]     = rx1Rate;
    a.adcCtrl1    = 0;
    a.adcCtrl2    = 0;
    if (rx2Live) {
        a.ddcEnable += kDDC1;
        a.rate[1]    = rx2Rate;
    }
    return a;
}

// -----------------------------------------------------------------
// Orion class (nddc 5): ANAN100D, ANAN200D, ORIONMKII, ANAN7000D,
// ANAN8000D, ANAN_G2, ANAN_G2_1K, ANVELINAPRO3; and REDPITAYA
// -----------------------------------------------------------------
//
// UpdateDDCs, from Thetis console.cs:8228-8303 [v2.10.3.15] (with p1 true):
//   P1_rxcount = 5;                     // RX5 used for puresignal feedback
//   nddc = 5;
//   if (!_mox) {
//       if (diversity_enabled) {
//           P1_DDCConfig =
//           DDCEnable = DDC0;                     (so P1_DDCConfig = 1)
//           SyncEnable = DDC1; Rate[0] = rx1_rate; Rate[1] = rx1_rate;
//           cntrl1 = rx_adc_ctrl1 & 0xff; cntrl2 = rx_adc_ctrl2 & 0x3f;
//       } else {
//           P1_DDCConfig = 1; DDCEnable = DDC2; SyncEnable = 0;
//           if (p1) Rate[0] = rx1_rate; // [2.10.3.13]MW0LGE p1 !
//           Rate[2] = rx1_rate; cntrl1/cntrl2 as above;
//       }
//   } else {
//       !diversity && !PS: as the plain branch above
//       PS (either diversity state):
//           P1_DDCConfig = 3; DDCEnable = DDC0 + DDC2; SyncEnable = DDC1;
//           Rate[0] = ps_rate; Rate[1] = ps_rate; Rate[2] = rx1_rate;
//           cntrl1 = (rx_adc_ctrl1 & 0xf3) | 0x08; cntrl2 = rx_adc_ctrl2 & 0x3f;
//       diversity && !PS:
//           P1_DDCConfig = 2; DDCEnable = DDC0; SyncEnable = DDC1;
//           Rate[0] = rx1_rate; Rate[1] = rx1_rate;
//   }
//   if (rx2_enabled) { DDCEnable += DDC3; Rate[3] = rx2_rate; }
//
// REDPITAYA (console.cs:8305-8385 [v2.10.3.15], //DH1KLM) is the same body
// plus its `// REDPITAYA PAVEL` lines: P1_DDCConfig = 2 for diversity
// without MOX, Rate[1] = rx1_rate in plain receive, Rate[2] = rx1_rate
// under diversity.
//
// ANAN_G2 and ANAN_G2_1K (Saturn hardware) are in this UpdateDDCs case and
// follow it (the operator's ruling, 2026-09-24). Thetis itself has no
// Protocol 1 router for them: CMLoadRouterAll's Protocol 1 tables name no
// ANAN_G2 or ANAN_G2_1K, and GetDDC's Protocol 1 half has no Saturn case
// ("note Saturn would only be used with P2, so not added here",
// console.cs:8653-8654 [v2.10.3.15]).
//
// Frame slots, from Thetis console.cs:8651-8702 [v2.10.3.15] GetDDC(),
// Protocol 1 (Angelia / Orion / OrionMKII, which covers ANVELINAPRO3 and
// REDPITAYA): rx1 = 0 (sync1 = 0 under diversity), rx2 = 2, and in cases 5
// and 7 psrx = 3; pstx = 4. The read loop and router agree: slots 0 + 1 go
// to RX1 (alone, or through the diversity combiner), slot 2 to RX2 in every
// state, slots 3 + 4 to PureSignal at PS + MOX (networkproto1.c:380-384
// case 5; cmaster.cs FIVE_DDC table). Slot 1 carries RX1's frequency
// (networkproto1.c:497-511 bank 3, nddc == 5), so no other receiver can use
// it. UpdateDDCs's "DDC2" for RX1 and "DDC3" for RX2 are Protocol 2
// numbers; the frame slots are what this assignment publishes.
//
// cntrl1 / cntrl2 come from CodecContext::p1AdcCntrl, the Protocol 1 ADC
// word indexed by frame slot (P1_adc_cntrl, bank 4 C1 = low byte, C2 = high
// byte, networkproto1.c:517-523 [v2.10.3.15]), so adcForDdc() decodes the
// ADC of the slot each stream reads. Thetis's UpdateDDCs reads
// rx_adc_ctrl1 / rx_adc_ctrl2 there, its Protocol 2 per-DDC word; on
// Protocol 1 neither value reaches the wire.
//
// NereusSDR-original: the slot of a stream on the RX2 jack is put on ADC1,
// the ADC that jack feeds. Every other slot keeps its bits, and a per-MAC
// override word (p1AdcCntrlOverridden) is left as it is. Thetis has no
// per-receiver jack and leaves the word to the Setup buttons. No other jack
// moves a slot: which ADC EXT1 and EXT2 are on is a Protocol 2 rule here.
//
// Phase 3F extension (NereusSDR): streams 2 and 3 ride slots 3 and 4 in
// plain receive, the PureSignal pair's slots while the pair is not running;
// banks 6 and 7 tune them to slices C and D then, and to the TX frequency
// while PureSignal transmits (composeCcForBank). That is the Hermes class's
// rule on banks 5 and 6, given to the Orion class by the operator's ruling of
// 2026-09-24 so these radios keep four receive streams on Protocol 1; Thetis
// runs two and tunes slots 3 and 4 to the TX frequency always. There is no
// stream 4 on Protocol 1 (BoardCapsTable::userDdcCountFor): slot 1 is tied
// to RX1's frequency and the frame carries five slots.
namespace {
// The ADC word (2 bits per frame slot) with `slot` on the second ADC.
int withSlotOnSecondAdc(int word, int slot)
{
    const int shift = 2 * slot;
    return (word & ~(3 << shift)) | (1 << shift);
}
} // namespace

DdcAssignment P1CodecStandard::ddcAssignmentOrionClass(
    const CodecContext& ctx,
    const std::array<SliceConfig, 5>& slices,
    bool redPitaya) const
{
    // DDC bitmask constants from Thetis console.cs:8199 [v2.10.3.15]
    static constexpr int kDDC0 = 1;
    static constexpr int kDDC1 = 2;
    static constexpr int kDDC2 = 4;
    static constexpr int kDDC3 = 8;
    // ps_rate = cmaster.PSrate from Thetis cmaster.cs:425 [v2.10.3.15]
    static constexpr int kPsRate = 192000;

    DdcAssignment a{};
    // From Thetis console.cs:8228-8229 [v2.10.3.15]:
    //   P1_rxcount = 5;                     // RX5 used for puresignal feedback
    //   nddc = 5;
    a.p1RxCount = 5;
    a.nDdc      = 5;
    // From Thetis console.cs:8216 [v2.10.3.15]:
    //   if (diversity_enabled) P1_diversity = 1;
    a.p1Diversity = ctx.diversity ? 1 : 0;

    const int  rx1Rate = slices[0].live ? slices[0].sampleRateHz : 0;
    const int  rx2Rate = slices[1].live ? slices[1].sampleRateHz : 0;
    const bool rx2Live = slices[1].live;
    const int  ctrl1   = ctx.p1AdcCntrl & 0xff;
    const int  ctrl2   = (ctx.p1AdcCntrl >> 8) & 0x3f;
    const bool psTransmit = ctx.mox && ctx.puresignalRun;

    // NereusSDR-original movable-stream allocation. The physical P1 pair
    // stays slots 0/1 (networkproto1.c:377-388 [v2.10.3.15]); PS stays 3/4.
    // Frame count and global sample rate do not change when the owner moves.
    // This is a Nereus slice/stream extension, not a new upstream port.
    if (ctx.diversity && !redPitaya && ctx.diversityStream >= 0
        && ctx.diversityStream < 5 && slices[ctx.diversityStream].live) {
        const int target = ctx.diversityStream;
        for (int& ddc : a.streamDdc) { ddc = -1; }
        a.streamDdc[target] = 0;
        a.p1DdcConfig = psTransmit ? 3 : (ctx.mox ? 2 : 1);
        a.ddcEnable = kDDC0;
        a.syncEnable = kDDC1;
        a.rate[0] = slices[target].sampleRateHz;
        a.rate[1] = slices[target].sampleRateHz;
        a.adcCtrl1 = (ctrl1 & ~0x0f) | 0x04;
        a.adcCtrl2 = ctrl2;
        int slot = 2;
        constexpr std::array<int, 5> kOrdinarySlots{0, 2, 3, 4, -1};
        for (int st = 0; st < 5; ++st) {
            if (st == target || !slices[st].live) { continue; }
            if (slot >= (psTransmit ? 3 : 5)) { continue; }
            a.streamDdc[st] = slot;
            a.ddcEnable |= 1 << slot;
            a.rate[slot] = slices[st].sampleRateHz;
            const int old = kOrdinarySlots[st];
            const int word = old < 0 ? 0 : old < 4 ? (ctrl1 >> (2 * old)) & 3
                                                                  : ctrl2 & 3;
            const int adc = slices[st].onRx2Jack && !ctx.p1AdcCntrlOverridden ? 1 : word;
            if (slot < 4) {
                a.adcCtrl1 = (a.adcCtrl1 & ~(3 << (2 * slot))) | (adc << (2 * slot));
            } else {
                a.adcCtrl2 = (a.adcCtrl2 & ~3) | adc;
            }
            ++slot;
        }
        if (psTransmit) {
            a.psFwdDdc = 3;
            a.psRevDdc = 4;
        }
        return a;
    }

    // GetDDC: rx1 = 0 (or sync1 = 0) and rx2 = 2 in every state.
    if (slices[0].live) { a.streamDdc[0] = 0; }
    if (rx2Live)        { a.streamDdc[1] = 2; }

    a.adcCtrl1 = ctrl1;
    a.adcCtrl2 = ctrl2;

    if (psTransmit) {
        // From Thetis console.cs:8264-8283 [v2.10.3.15] (PS, either diversity state)
        // [2.10.3.13]MW0LGE p1 !  [original inline tag from console.cs:8260]
        a.p1DdcConfig = 3;
        a.ddcEnable   = kDDC0 + kDDC2;
        a.syncEnable  = kDDC1;
        a.rate[0]     = kPsRate;
        a.rate[1]     = kPsRate;
        a.rate[2]     = rx1Rate;
        a.adcCtrl1    = (ctrl1 & 0xf3) | 0x08;
        // From Thetis ChannelMaster/networkproto1.c:380-384 [v2.10.3.15]:
        //   case 5:
        //       twist(spr, 0, 1, 0);
        //       twist(spr, 3, 4, 1);
        //       xrouter(0, 0, 2, spr, prn->RxBuff[2]);
        // GetDDC cases 5 and 7: psrx = 3; pstx = 4.
        a.psFwdDdc = 3;
        a.psRevDdc = 4;
    } else if (ctx.diversity) {
        if (!ctx.mox) {
            if (redPitaya) {
                // From Thetis console.cs:8310-8319 [v2.10.3.15]: //DH1KLM
                //   P1_DDCConfig = 2; // REDPITAYA PAVEL
                //   Rate[2] = rx1_rate; // REDPITAYA PAVEL
                a.p1DdcConfig = 2; // REDPITAYA PAVEL
                a.rate[2]     = rx1Rate; // REDPITAYA PAVEL
            } else {
                // From Thetis console.cs:8232-8240 [v2.10.3.15]:
                //   P1_DDCConfig =
                //   DDCEnable = DDC0;
                a.p1DdcConfig = kDDC0;
            }
        } else {
            // From Thetis console.cs:8286-8295 [v2.10.3.15] (diversity && !PS)
            // REDPITAYA adds Rate[2] = rx1_rate; // REDPITAYA PAVEL (console.cs:8375)
            a.p1DdcConfig = 2;
            if (redPitaya) {
                a.rate[2] = rx1Rate; // REDPITAYA PAVEL
            }
        }
        a.ddcEnable  = kDDC0;
        a.syncEnable = kDDC1;
        a.rate[0]    = rx1Rate;
        a.rate[1]    = rx1Rate;
    } else {
        // From Thetis console.cs:8243-8250 / 8256-8263 [v2.10.3.15]:
        //   P1_DDCConfig = 1; DDCEnable = DDC2; SyncEnable = 0;
        //   if (p1) Rate[0] = rx1_rate; // [2.10.3.13]MW0LGE p1 !
        //   Rate[2] = rx1_rate;
        // REDPITAYA, console.cs:8321-8330 / 8335-8344 [v2.10.3.15] //DH1KLM:
        //   Rate[0] = rx1_rate; // REDPITAYA PAVEL
        //   Rate[1] = rx1_rate; // REDPITAYA PAVEL
        a.p1DdcConfig = 1;
        a.ddcEnable   = kDDC2;
        a.syncEnable  = 0;
        a.rate[0]     = rx1Rate;  // [2.10.3.13]MW0LGE p1 !
        if (redPitaya) {
            a.rate[1] = rx1Rate;  // REDPITAYA PAVEL
        }
        a.rate[2]     = rx1Rate;

        // Phase 3F extension: streams 2 and 3 on slots 3 and 4 (see above).
        static constexpr int kExtraSlot[5] = {-1, -1, 3, 4, -1};
        for (int st = 2; st <= 3; ++st) {
            if (slices[st].live) {
                a.streamDdc[st] = kExtraSlot[st];
            }
        }
    }

    // From Thetis console.cs:8299-8303 [v2.10.3.15] (8381-8385 for REDPITAYA //DH1KLM):
    //   if (rx2_enabled) { DDCEnable += DDC3; Rate[3] = rx2_rate; }
    if (rx2Live) {
        a.ddcEnable += kDDC3;
        a.rate[3]    = rx2Rate;
    }

    if (!ctx.p1AdcCntrlOverridden) {
        int wire      = ctx.p1AdcCntrl;
        int published = a.adcCtrl1 | (a.adcCtrl2 << 8);
        for (int st = 0; st < 5; ++st) {
            const int slot = a.streamDdc[st];
            // A stream with no slot has given it up, to the PureSignal pair
            // for one. A Diversity pair keeps its two ADCs.
            if (!slices[st].live || !slices[st].onRx2Jack || slot < 0
                || (ctx.diversity && slot == 0)) {
                continue;
            }
            wire      = withSlotOnSecondAdc(wire, slot);
            published = withSlotOnSecondAdc(published, slot);
        }
        a.p1AdcWord = wire;
        a.adcCtrl1  = published & 0xff;
        a.adcCtrl2  = (published >> 8) & 0x3f;
    }
    return a;
}

} // namespace NereusSDR
