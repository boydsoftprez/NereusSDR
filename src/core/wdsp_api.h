// =================================================================
// src/core/wdsp_api.h  (NereusSDR)
// =================================================================
//
// This file aggregates C API declarations ported from four Thetis
// source files.  The verbatim upstream Copyright (C) lines and the
// full GNU General Public License v2-or-later permission block from
// each source (plus the Richard Samphire MW0LGE dual licensing
// statement where applicable) are preserved below the modification
// history block.  See docs/attribution/HOW-TO-PORT.md for the
// multi-source header convention.
//
// Ported from Thetis sources:
//   Project Files/Source/Console/dsp.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/radio.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/HPSDR/specHPSDR.cs, original licence from Thetis source is included below
//   Project Files/Source/wdsp/gen.c, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - create_eqp, destroy_eqp, flush_eqp, xeqp and
//                 NereusSetProfile_eqp for VoiceTxChain. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-25 - SetTXAPostGenPulse* declarations (6 functions) for pulsed
//                 TUNE. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-04-26 — SetTXAPostGen* declarations (4 functions: Mode, ToneMag,
//                 ToneFreq, Run) added by J.J. Boyd (KG4VCF) during 3M-1a
//                 Task C.3 — TxChannel::setTuneTone WDSP wiring. Signatures
//                 match wdsp/gen.c:784-813 [v2.10.3.13]. AI-assisted
//                 transformation via Anthropic Claude Code.
//   2026-04-26 — SetTXACFIRRun + per-stage TXA Run setters (SetTXAPreGenRun,
//                 SetTXAPanelRun, SetTXAPHROTRun, SetTXAAMSQRun, SetTXAEQRun,
//                 SetTXACompressorRun, SetTXAosctrlRun, SetTXACFCOMPRun)
//                 added by J.J. Boyd (KG4VCF) during 3M-1a Task C.4 —
//                 TxChannel::setRunning / setStageRunning WDSP wiring.
//                 Signatures match wdsp/ source files [v2.10.3.13].
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-04-27 — SetDEXPRunVox, SetDEXPAttackThreshold, SetDEXPHoldTime,
//                 SetAntiVOXRun, SetAntiVOXGain added by J.J. Boyd (KG4VCF)
//                 during 3M-1b Task D.3 — TxChannel VOX/anti-VOX WDSP wrappers.
//                 Signatures match wdsp/dexp.c [v2.10.3.13]. AI-assisted
//                 transformation via Anthropic Claude Code.
//   2026-04-27 — SetTXAPanelGain1 added by J.J. Boyd (KG4VCF) during 3M-1b
//                 Task D.6 — TxChannel mic-mute path via setMicPreamp.
//                 Signature matches wdsp/patchpanel.c:209 [v2.10.3.13].
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-04-27 — TXA meter type integer constants (TXA_MIC_PK, TXA_ALC_PK, and
//                 the deferred TXA_EQ_PK / TXA_LVLR_PK / TXA_CFC_PK / TXA_COMP_PK)
//                 added by J.J. Boyd (KG4VCF) during 3M-1b Task D.7 — TX meter
//                 readouts. Values sourced from Thetis wdsp/TXA.h:49-69
//                 [v2.10.3.13] txaMeterType enum. AI-assisted transformation
//                 via Anthropic Claude Code.
//   2026-04-29 — SetTXAPostGenTTMag, SetTXAPostGenTTFreq,
//                 SetTXAPostGenTTPulseMag, SetTXAPostGenTTPulseFreq,
//                 SetTXAPostGenTTPulseDutyCycle,
//                 SetTXAPostGenTTPulseToneFreq,
//                 SetTXAPostGenTTPulseTransition declarations added by
//                 J.J. Boyd (KG4VCF) during 3M-1c Tasks E.2-E.6 — TXA
//                 PostGen two-tone IMD test wrapper setters. Signatures
//                 match wdsp/gen.c:817-962 [v2.10.3.13]. AI-assisted
//                 transformation via Anthropic Claude Code.
//   2026-04-30 — SetTXACompressorGain, SetTXACFCOMPPosition,
//                 SetTXACFCOMPprofile, SetTXACFCOMPPrecomp,
//                 SetTXACFCOMPPeqRun, SetTXACFCOMPPrePeq declarations
//                 added by J.J. Boyd (KG4VCF) during 3M-3a-ii Batch 1 —
//                 TxChannel CFC + CPDR + CESSB wrappers.  Signatures
//                 match wdsp/cfcomp.c:632-737 and wdsp/compress.c:99-117
//                 [v2.10.3.13], with cfcomp profile arity reduced to the
//                 5-arg variant exported by the bundled third_party/wdsp
//                 (TAPR v1.29) — the 7-arg variant (Qg/Qe) becomes
//                 available when third_party/wdsp is upgraded.
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-04-30 — SetTXACFCOMPprofile widened from 5-arg to 7-arg
//                 (per-band Qg / Qe pointers added) by J.J. Boyd (KG4VCF)
//                 during 3M-3a-ii Batch 1.5 — partial WDSP upstream-sync
//                 of cfcomp.{c,h} from TAPR v1.29 to Thetis v2.10.3.13
//                 (bundled at third_party/wdsp/src/cfcomp.{c,h}).  The
//                 NereusSDR C++ wrapper now forwards Qg/Qe (or nullptr per
//                 the cfcomp.c:669-682 NULL-skirt semantics) instead of
//                 dropping them at the linker.  AI-assisted transformation
//                 via Anthropic Claude Code.
//   2026-04-30 — SetTXAPHROTCorner, SetTXAPHROTNstages, SetTXAPHROTReverse
//                 declarations added by J.J. Boyd (KG4VCF) during
//                 3M-3a-ii Batch 1.6 — TxChannel TXA phase-rotator parameter
//                 setters that 3M-3a-i deferred (the Run flag was wired via
//                 Stage::PhRot in 3M-1; the parameter setters belong with
//                 the CFC tab schema work in 3M-3a-ii).  Signatures match
//                 wdsp/iir.c:675-703 [v2.10.3.13].  AI-assisted
//                 transformation via Anthropic Claude Code.
//   2026-05-04 — SendCBPushDexpVox declaration added by J.J. Boyd (KG4VCF)
//                 during Phase 3M-3a-iii Task 17 (bench-surfaced VOX wire-up
//                 bug fix).  Registers the WDSP DEXP threshold-crossing
//                 callback that drives MOX engagement on mic envelope
//                 attack/release.  Signature matches wdsp/dexp.c:399-403
//                 [v2.10.3.13] with a NEREUS_STDCALL macro that maps to
//                 __stdcall on Windows and to nothing on Linux/macOS, mirroring
//                 WDSP's own linux_port.h:65 shim.  AI-assisted transformation
//                 via Anthropic Claude Code.
//   2026-05-03 — Task 20 (KG4VCF/Claude): create_dexp, destroy_dexp, xdexp,
//                 SetDEXPIOBuffers added; wdsp/dexp.c:187,230,266,436 [v2.10.3.13].
//   2026-05-03 — Phase 3M-3a-iii Tasks 1-6 by J.J. Boyd (KG4VCF):
//                 SetDEXPRun, SetDEXPDetectorTau, SetDEXPAttackTime,
//                 SetDEXPReleaseTime (Tasks 1-2: envelope/timing,
//                 wdsp/dexp.c:407, 466, 479, 492 [v2.10.3.13]),
//                 SetDEXPExpansionRatio, SetDEXPHysteresisRatio (Task 3:
//                 dB→linear via Math.Pow(10, ±dB/20.0) — POSITIVE sign
//                 for Expansion, NEGATIVE for Hysteresis per setup.cs:
//                 18918, 18924 [v2.10.3.13]; wdsp/dexp.c:518, 531),
//                 SetDEXPLowCut, SetDEXPHighCut, SetDEXPRunSideChannelFilter
//                 (Task 4: side-channel band-pass for the detector input,
//                 Hz on both sides; wdsp/dexp.c:582, 594, 606),
//                 SetDEXPRunAudioDelay, SetDEXPAudioDelay (Task 5: audio
//                 look-ahead so VOX/expander can fire BEFORE the first
//                 syllable; ms→s /1000.0 conv at WDSP boundary per
//                 setup.cs:18961; wdsp/dexp.c:626, 636),
//                 GetDEXPPeakSignal (Task 6: DEXP peak readback for the
//                 picVOX live meter; linear amplitude OUT, log conv at
//                 caller per console.cs:28952-28954; wdsp/dexp.c:647-654;
//                 cmaster.cs:163-164).  All signatures [v2.10.3.13].
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-05-06 — 3M-4 T3 (KG4VCF): PS decls.
//   2026-05-07 — SetRXAPanelGain1 declaration added by J.J. Boyd (KG4VCF)
//                 to route the per-slice AF Gain slider through the WDSP
//                 RX audio panel instead of an external post-DSP scalar.
//                 wdsp/rxa.c:538 [v2.10.3.14] initializes panel.gain1 = 4.0
//                 (+12 dB), so a host that never calls SetRXAPanelGain1
//                 ships hot -- that's the distortion-at-high-volume bug
//                 surfaced 2026-05-07.  Thetis radio.cs:1089 [v2.10.3.14]
//                 RXOutputGain setter is the canonical call site; signature
//                 matches dsp.cs:399-400 P/Invoke decl and wdsp/patchpanel.c:142.
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-05-19  SetupDetectMaxBin + GetDetectMaxBin declarations added by
//                 J.J. Boyd (KG4VCF) during Phase 3P-II Phase 2 Task 31/32
//                 (Analog S-Meter port, MaxBin peak-bin detector wrappers).
//                 Signatures match Thetis Console/dsp.cs:846-850 [@501e3f5]
//                 P/Invoke decls and wdsp/analyzer.c:775+830 [@501e3f5].
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-08-01  RXANBPSetTuneFrequency declaration added by J.J. Boyd
//                 (KG4VCF) during the Tunable Notch Filter epic, Task 1
//                 (docs/architecture/2026-07-28-tunable-notch-filter-
//                 design.md section 4). Nothing in this tree had ever
//                 called it, so every RXA channel's notchdb.tunefreq sat at
//                 its construction default and calc_nbp_lightweight mapped
//                 notch centres from the wrong RF origin
//                 (offset = b->tunefreq + b->shift, wdsp/nbp.c:192).
//                 Signature matches Thetis Console/dsp.cs:718-719
//                 [v2.10.3.15] P/Invoke decl and wdsp/nbp.c:475.
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-08-01  RXANBPAddNotch, RXANBPGetNotch, RXANBPEditNotch,
//                 RXANBPDeleteNotch, RXANBPGetNumNotches,
//                 RXANBPSetNotchesRun, RXANBPGetMinNotchWidth,
//                 RXANBPSetAutoIncrease declarations added by J.J. Boyd
//                 (KG4VCF) during the Tunable Notch Filter epic, Task 2,
//                 the RxChannel manual-notch wrappers. Signatures match
//                 wdsp/nbp.c:362, 393, 444, 418, 465, 499, 594, 604
//                 [v2.10.3.15]; managed-side P/Invoke decls are
//                 Console/dsp.cs:703-737 [v2.10.3.15]. None of the eight
//                 are declared in the vendored third_party/wdsp/src/nbp.h,
//                 which exports only RXANBPSetFreqs / SetNC / SetMP
//                 (nbp.h:96-100), the same situation as the existing
//                 RXANBPSetShiftFrequency declaration.
//                 AI-assisted transformation via Anthropic Claude Code.
//   2026-09-23  WDSPSetTestBlockDelayUs declaration added by J.J. Boyd
//                 (KG4VCF) for the R3 DSP lock turn-taking test (R-R3-39).
//                 NereusSDR-original test seam exported from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-23  WDSPGetTestWorkerExitCount declaration added by J.J. Boyd
//                 (KG4VCF) for the R3 channel shutdown test (R-R3-39).
//                 NereusSDR-original test seam exported from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-23  WdspChannelLoad and GetChannelDspLoad declarations added
//                 by J.J. Boyd (KG4VCF) for per-receiver DSP load
//                 measurement (R-R3-40). NereusSDR-original reader exported
//                 from third_party/wdsp/src/dsplock.c; no Thetis
//                 counterpart. AI-assisted implementation via Anthropic
//                 Claude Code.
//   2026-09-23  WdspChannelLoad::currentBlockNs and
//                 TakeChannelDspIntervalMaxBlockUs declarations added by
//                 J.J. Boyd (KG4VCF) for the per-receiver load sampler
//                 (R-R3-40). NereusSDR-original reader exported from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-23  WDSPGetTestLastWorkerExitWaitUs declaration added by J.J.
//                 Boyd (KG4VCF) for the R3 channel shutdown test (R-R3-39).
//                 NereusSDR-original test seam exported from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-23  WDSPSetTestProcessDelayUs declaration added by J.J. Boyd
//                 (KG4VCF) for the R3 channel shutdown test (R-R3-39).
//                 NereusSDR-original test seam exported from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-23  RequestRXANNRLimit declaration added by J.J. Boyd
//                 (KG4VCF) for the NNR step-back under load (R-R3-40).
//                 NereusSDR-original export from the NereusSDR-modified
//                 third_party/wdsp/src/nnr.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-23  WDSPSetThreadStartHook declaration and the thread kinds it
//                 reports added by J.J. Boyd (KG4VCF) for placing DSP
//                 threads on the fastest cores (R-R3-41). NereusSDR-original
//                 export from third_party/wdsp/src/linux_port.c (not built
//                 on Windows); no Thetis counterpart. AI-assisted
//                 implementation via Anthropic Claude Code.
//                 Later the same day: kWdspThreadWorkerExit, the hook's
//                 report of a worker about to end, so a finished worker is
//                 forgotten before its thread ID can be reused.
//   2026-09-23  WdspChannelLoad::readNs and the WDSPSetTestPeriodicDelayUs
//                 declaration added by J.J. Boyd (KG4VCF) so a receiver's
//                 load reads busy time over wall time (R-R3-40, R-R3-37).
//                 NereusSDR-original reader field and test seam exported
//                 from third_party/wdsp/src/dsplock.c; no Thetis
//                 counterpart. AI-assisted implementation via Anthropic
//                 Claude Code.
//   2026-09-23  GetChannelDspLoad's return 1 (a read that may be torn) and
//                 the WDSPSetTestHoldLoadPair declaration added by J.J. Boyd
//                 (KG4VCF) (R-R3-40). NereusSDR-original, exported from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-24  WDSPSetCallerCheckHook declaration and the kWdspCaller*
//                 kinds it reports added by J.J. Boyd (KG4VCF) for the
//                 check that counts WDSP calls made from the event loop
//                 (R-R3-39). NereusSDR-original export from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-25  kWdspCallerResampleFv: the float resampler calls report to
//                 the same check (R-R3-39), by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-25  WDSPSetTestBlockHook declaration added by J.J. Boyd
//                 (KG4VCF) so a load test measures the worker's busy share
//                 the way the load counters do, without them (R-R3-40).
//                 NereusSDR-original test seam exported from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-29  WDSPGetTestWorkerPauseNs declaration added by J.J. Boyd
//                 (KG4VCF) so the turn-taking test times the worker's own
//                 pause (R-R3-39). NereusSDR-original test seam exported
//                 from third_party/wdsp/src/dsplock.c; no Thetis
//                 counterpart. AI-assisted implementation via Anthropic
//                 Claude Code.
//   2026-10-01  WDSPSetTestExchangeHook declaration added by J.J. Boyd
//                 (KG4VCF) so a test holds dexchange's worker after its
//                 Sem_OutReady release while the caller runs ahead.
//                 NereusSDR-original test seam exported from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-10-22  WdspNoteNrCall, TakeChannelSlowNrCalls, the NR stage bits
//                 and the test-only WDSPSetTestNrCallDelayUs declarations
//                 added by J.J. Boyd (KG4VCF) for the slow noise-reduction
//                 call log. NereusSDR-original, exported from
//                 third_party/wdsp/src/dsplock.c; no Thetis counterpart.
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-27  WDSPSetTestDrainHook declaration added by J.J. Boyd
//                 (KG4VCF) so a test holds SetChannelState's drain between
//                 its down-slew and flushflag. NereusSDR-original test seam
//                 exported from third_party/wdsp/src/dsplock.c; no Thetis
//                 counterpart. AI-assisted implementation via Anthropic
//                 Claude Code.
//   2026-12-19 - WDSP_NR_STAGE_FX, the receive plugin slot's stage (receive
//                 plugins plan Task 2). Brian Sutton (W4KZO), AI-assisted
//                 via Anthropic Claude Code.
// =================================================================

/*  wdsp.cs

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2013-2017 Warren Pratt, NR0V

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

warren@wpratt.com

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

//=================================================================
// radio.cs
//=================================================================
// PowerSDR is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley
// Copyright (C) 2019-2026  Richard Samphire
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

#pragma once

#include "../../third_party/wdsp/src/ps3_abi.h"

// NEREUS_STDCALL — calling-convention shim for WDSP function-pointer
// callbacks.  Defined OUTSIDE the HAVE_WDSP guard so consumers (TxChannel's
// pushvox bridge) can declare a portable callback signature in test builds
// that don't link WDSP.  On Windows the underlying WDSP function pointer
// types use __stdcall (see e.g. wdsp/dexp.c:399 [v2.10.3.13]); on
// Linux/macOS WDSP's third_party/wdsp/src/linux_port.h:65 maps __stdcall
// to nothing, so on those platforms the shim is a no-op and the
// signature collapses to a plain C function pointer.
#if defined(_WIN32) || defined(Q_OS_WIN)
#  define NEREUS_STDCALL __stdcall
#else
#  define NEREUS_STDCALL
#endif

// Thread kinds WDSPSetThreadStartHook reports; the same values as the
// WDSP_THREAD_* enum in third_party/wdsp/src/linux_port.h. Defined outside
// the HAVE_WDSP guard so code that only receives them builds without WDSP.
constexpr int kWdspThreadRxMain = 1;  // a receive channel's DSP worker
constexpr int kWdspThreadTxMain = 2;  // a transmit channel's DSP worker
constexpr int kWdspThreadFlush  = 3;  // a channel's flush thread
constexpr int kWdspThreadWorkerExit = 4;  // a channel's worker, about to end

// Kinds WDSPSetCallerCheckHook reports; the same values as the
// WDSP_CALLER_* enum in third_party/wdsp/src/dsplock.h.
constexpr int kWdspCallerEnterCs = 1;         // any WDSP lock entry (WdspEnterCS)
constexpr int kWdspCallerWaitWorkerExit = 2;  // channel teardown waits for its worker
constexpr int kWdspCallerOpenChannel = 3;     // OpenChannel
constexpr int kWdspCallerSetChannelState = 4; // SetChannelState
constexpr int kWdspCallerResampleFv = 5;      // create_resampleFV / xresampleFV / destroy_resampleFV

#ifdef HAVE_WDSP

extern "C" {

// ---------------------------------------------------------------------------
// Channel lifecycle (channel.h)
// ---------------------------------------------------------------------------

int OpenChannel(int channel, int in_size, int dsp_size,
                 int input_samplerate, int dsp_rate, int output_samplerate,
                 int type, int state,
                 double tdelayup, double tslewup,
                 double tdelaydown, double tslewdown, int bfo);

int CloseChannel(int channel);

int  SetChannelState(int channel, int state, int dmode);

// TAPR WDSP 2.2.0 channel.h [@92e842f]. Zero means success.
int SetChannelSizesAndRates(int channel, int inSize, int dspSize, int inputRate,
                            int dspRate, int outputRate);
int SetAllRates(int channel, int in_rate, int dsp_rate, int out_rate);

// NereusSDR adapters to TAPR 2.2.0 channel.c check_config and SetChannelSizesAndRates.
int WdspCheckChannelConfig(int channel, int inSize, int dspSize, int inRate, int dspRate, int outRate);
int WdspSetInputSizeAndRate(int channel, int inSize, int inRate);
int SetInputBuffsize(int channel, int in_size);

int SetDSPBuffsize(int channel, int dsp_size);

int SetInputSamplerate(int channel, int samplerate);

int SetDSPSamplerate(int channel, int samplerate);

int SetOutputSamplerate(int channel, int samplerate);

// Test-only (NereusSDR dsplock.c): busy-wait this many microseconds inside
// the channel worker's csDSP section on every block, simulating an
// overloaded DSP chain. 0 (the default) turns it off. Never call it in
// production code.
void WDSPSetTestBlockDelayUs(int channel, int microseconds);

// Test-only (NereusSDR dsplock.c): like WDSPSetTestBlockDelayUs, but the
// busy-wait runs inside a block the worker processes (after its bypass check,
// before its buffer exchange), so a teardown during the delay meets real DSP
// work. 0 (the default) turns it off. Never call it in production code.
void WDSPSetTestProcessDelayUs(int channel, int microseconds);

// Test-only (NereusSDR dsplock.c): like WDSPSetTestProcessDelayUs, but the
// busy-wait runs only in every everyBlocks-th processed block, like a stage
// that works in frames longer than one block. 0 for either value turns it
// off. Never call it in production code.
void WDSPSetTestPeriodicDelayUs(int channel, int microseconds, int everyBlocks);

// Test-only (NereusSDR dsplock.c): while hold is nonzero, every
// GetChannelDspLoad read of the channel finds its load pair changing and
// returns 1; hold 0 releases it. Never call it in production code.
void WDSPSetTestHoldLoadPair(int channel, int hold);

// Test-only (NereusSDR dsplock.c): install (or, with nullptr, remove) a
// function every channel worker calls on itself at each block's start (endNs
// 0) and end, with the block's start and end on the monotonic clock
// GetChannelDspLoad's readNs uses. Never call it in production code.
void WDSPSetTestBlockHook(void (*hook)(int channel, long long startNs, long long endNs));

// Test-only (NereusSDR dsplock.c): install (or, with nullptr, remove) a
// function iobuffs.c's dexchange calls on the channel worker right after it
// releases Sem_OutReady. The hook must not call into WDSP. Never call it in
// production code.
void WDSPSetTestExchangeHook(void (*hook)(int channel));

// Test-only (NereusSDR dsplock.c): install (or, with nullptr, remove) a
// function SetChannelState calls as it starts a drain (state 0), after it
// raises the down-slew and before it raises flushflag, holding csEXCH. The
// hook must not call into WDSP. Never call it in production code.
void WDSPSetTestDrainHook(void (*hook)(int channel));

// Test-only (NereusSDR dsplock.c): how long, in microseconds, the channel's
// latest teardown waited for its worker to leave its loop (that wait alone,
// not the rest of the teardown); -1 for an invalid channel. Never call it in
// production code.
long long WDSPGetTestLastWorkerExitWaitUs(int channel);

// Test-only (NereusSDR dsplock.c): how many times this channel's DSP worker
// has left its loop in this process. Never call it in production code.
int WDSPGetTestWorkerExitCount(int channel);

// Test-only (NereusSDR dsplock.c): the pause, in nanoseconds, between the
// DSP worker's waiter checks while it holds off. Never call it in
// production code.
long WDSPGetTestWorkerPauseNs();

// NereusSDR dsplock.c: one channel's worker load since the process started,
// read without the channel's DSP lock (it never waits for the worker). Same
// layout as WdspChannelLoad in third_party/wdsp/src/dsplock.h. Every field
// only grows except blockPeriodUs, the block period (dsp_size / dsp_rate) of
// the worker's latest or current block, 0 before its first block, and
// currentBlockNs, how long the block in progress has run (0 between blocks),
// and readNs, when the read was taken (the clock read that gave
// currentBlockNs). busyNs + currentBlockNs is the worker's time inside blocks
// up to readNs, one instant's value. Returns 0 on success, -1 for an invalid
// channel or a null out, and 1 when the worker kept that pair changing
// through every attempt (the read may be torn; skip it). The guard lets a
// file include both this header and dsplock.h.
#ifndef NEREUS_WDSP_CHANNEL_LOAD_DEFINED
#define NEREUS_WDSP_CHANNEL_LOAD_DEFINED
typedef struct {
    long long blocks;       // worker blocks completed
    long long busyNs;       // total time the worker held the lock for them
    long long lateBlocks;   // blocks longer than their block period
    long long maxBlockUs;   // longest single block
    int       blockPeriodUs;
    long long currentBlockNs; // block in progress so far; 0 between blocks
    long long readNs;         // when this read was taken (monotonic clock)
} WdspChannelLoad;
#endif

int GetChannelDspLoad(int channel, WdspChannelLoad* out);

// NereusSDR dsplock.c: the longest block (microseconds) the channel's worker
// completed since the previous call, which starts the next interval (0 if
// none completed; -1 for an invalid channel). One periodic reader owns it:
// RadioModel's load sampler. Never waits for the worker.
long long TakeChannelDspIntervalMaxBlockUs(int channel);

// NereusSDR dsplock.c: the stages of one noise-reduction call, as bits (the
// same values as dsplock.h; the guard lets a file include both headers). The
// NNR model bits are the model that ran at the call's start. When WDSP's
// worker applied an NNR limit inside the call, WDSP_NR_NNR_LIMIT_APPLIED is
// set with the model before (FROM) and after (TO); neither bit of a pair
// means NNR off. DFNR, MNR and FX (the receive plugin slot) are NereusSDR's
// stages after fexchange2.
#ifndef NEREUS_WDSP_NR_STAGES_DEFINED
#define NEREUS_WDSP_NR_STAGES_DEFINED
enum {
    WDSP_NR_STAGE_ANR = 0x0001,            // NR1
    WDSP_NR_STAGE_EMNR = 0x0002,           // NR2
    WDSP_NR_STAGE_RNNR = 0x0004,           // NR3
    WDSP_NR_STAGE_SBNR = 0x0008,           // NR4
    WDSP_NR_STAGE_NNR_STANDARD = 0x0010,   // NNR, model slot 0
    WDSP_NR_STAGE_NNR_PREMIUM = 0x0020,    // NNR, model slot 1
    WDSP_NR_NNR_LIMIT_APPLIED = 0x0040,
    WDSP_NR_NNR_FROM_STANDARD = 0x0080,
    WDSP_NR_NNR_FROM_PREMIUM = 0x0100,
    WDSP_NR_NNR_TO_STANDARD = 0x0200,
    WDSP_NR_NNR_TO_PREMIUM = 0x0400,
    WDSP_NR_STAGE_FX = 0x0800,             // the receive plugin slot
    WDSP_NR_STAGE_DFNR = 0x1000,
    WDSP_NR_STAGE_MNR = 0x2000,
    WDSP_NR_STAGE_NNR_MODEL2 = 0x4000,
    WDSP_NR_STAGE_NNR_MODEL3 = 0x8000,
    WDSP_NR_NNR_FROM_MODEL2 = 0x10000,
    WDSP_NR_NNR_FROM_MODEL3 = 0x20000,
    WDSP_NR_NNR_TO_MODEL2 = 0x40000,
    WDSP_NR_NNR_TO_MODEL3 = 0x80000,
    WDSP_NR_STAGE_MASK = 0xFFFFF
};
#endif

// NereusSDR dsplock.c: records one noise-reduction call of elapsedNs that ran
// these stages on the channel; a call over 50 ms that ran a stage is counted.
// xrxa records WDSP's own NR stage groups; RxChannel::processIq records DFNR
// and MNR with it on the DSP thread (production). Lock-free.
void WdspNoteNrCall(int channel, long long elapsedNs, int stages);

// NereusSDR dsplock.c: the channel's slow NR calls since the previous take
// (same layout as dsplock.h; the guard lets a file include both headers).
// longestUs is 0, with longestStages, when the longest call's record went to
// the previous take (a call landing between that take's reads).
#ifndef NEREUS_WDSP_SLOW_NR_CALLS_DEFINED
#define NEREUS_WDSP_SLOW_NR_CALLS_DEFINED
typedef struct {
    long long count;      // calls over 50 ms
    long long longestUs;  // the longest of them
    int       longestStages; // the stages that longest call ran
    int       stages;     // every stage the slow calls ran
} WdspSlowNrCalls;
#endif

// NereusSDR dsplock.c: takes the channel's slow NR calls since the previous
// take into *out and starts the next interval. Returns 0, or -1 for an
// invalid channel or a null out. One periodic reader owns it: RadioModel's
// load sampler.
int TakeChannelSlowNrCalls(int channel, WdspSlowNrCalls* out);

// Test-only (NereusSDR dsplock.c): busy-wait this many microseconds inside
// each WDSP NR stage group call that ran a stage, before its end is timed. 0
// (the default) turns it off. Never call it in production code.
void WDSPSetTestNrCallDelayUs(int channel, int microseconds);

// NereusSDR dsplock.c: install (or, with nullptr, remove) a function every
// WDSP lock entry, channel teardown wait, OpenChannel and SetChannelState
// call first, on the calling thread, with the channel (-1 for a lock that is
// not a channel's DSP lock) and a kWdspCaller* kind. The hook must not
// block or call into WDSP. With none installed each call pays one pointer
// test. Used by WdspThreadCheck (R-R3-39) in debug and test builds only.
void WDSPSetCallerCheckHook(void (*hook)(int channel, int kind));

#if !defined(_WIN32) && !defined(Q_OS_WIN)
// NereusSDR linux_port.c: install (or, with nullptr, remove) a function each
// channel worker and flush thread calls once on itself as it starts, before
// its start routine, with its kind (kWdspThread* above) and channel. Not
// built on Windows, where WDSP starts threads with the platform _beginthread.
void WDSPSetThreadStartHook(void (*hook)(int kind, int channel));
#endif

// ---------------------------------------------------------------------------
// In-place filter-size / filter-type reconfigure (RXA.c / TXA.c)
//
// "NC" = number of coefficients (FIR filter taps); "MP" = minimum-phase
// (Linear vs Low-Latency).  Each entry point internally calls
// SetChannelState(channel, 0, 1) to quiesce the channel via cm_main's
// flushflag handshake, reconfigures every subsystem that depends on the
// new value, then SetChannelState(channel, oldstate, 0) to restore the
// prior run state.  Safe to call from the main thread while the WDSP
// worker is alive — that's how Thetis radio.cs:519-574 / 2604-2662
// [v2.10.3.13] uses them.
// From third_party/wdsp/src/RXA.c:1040-1056 [v2.10.3.13]
//      third_party/wdsp/src/TXA.c:909-928 [v2.10.3.13]
// ---------------------------------------------------------------------------

int RXASetNC(int channel, int nc);
void RXASetMP(int channel, int mp);
int TXASetNC(int channel, int nc);
void TXASetMP(int channel, int mp);

// ---------------------------------------------------------------------------
// I/Q exchange (iobuffs.h) — INREAL=float, OUTREAL=float
// ---------------------------------------------------------------------------

void fexchange2(int channel, float* Iin, float* Qin,
                float* Iout, float* Qout, int* error);

// Phase 3M-1c TX pump v3 — fexchange0 (interleaved double I/Q).
// Used by TxChannel since v3 to mirror Thetis cmaster.c:389 [v2.10.3.13]
// callsite exactly.  The `in` buffer is 2 * in_size doubles (I0,Q0,I1,…),
// and `out` is 2 * out_size doubles in the same layout.
//
// From Thetis wdsp/iobuffs.c:465 [v2.10.3.13] — declaration also in
// third_party/wdsp/src/iobuffs.h:90.
void fexchange0(int channel, double* in, double* out, int* error);

// ---------------------------------------------------------------------------
// RX mode (RXA.h)
// ---------------------------------------------------------------------------

void SetRXAMode(int channel, int mode);

// ---------------------------------------------------------------------------
// Bandpass filter (bandpass.h / bandpass.c)
// ---------------------------------------------------------------------------

void SetRXABandpassFreqs(int channel, double f_low, double f_high);

// CRITICAL: SetRXABandpassFreqs only updates bp1, which only runs when
// AMD/SNBA/EMNR/ANF/ANR is enabled. For plain SSB the active filter is
// nbp0, controlled by RXANBPSetFreqs. Thetis always calls BOTH together
// (rxa.cs:110-111, radio.cs:603-604). Call both in setFilterFreqs.
void RXANBPSetFreqs(int channel, double flow, double fhigh);

int SetRXABandpassNC(int channel, int nc);

void SetRXABandpassMP(int channel, int mp);

void SetRXABandpassWindow(int channel, int wintype);

// ---------------------------------------------------------------------------
// Frequency shift (shift.h)
// ---------------------------------------------------------------------------

void SetRXAShiftRun(int channel, int run);

void SetRXAShiftFreq(int channel, double fshift);
void SetRXAShiftFreqSmooth(int channel, double fshift);

// ---------------------------------------------------------------------------
// Notch bandpass shift (nbp.h). From Thetis radio.cs:1420 [v2.10.3.15]
// ---------------------------------------------------------------------------

void RXANBPSetShiftFrequency(int channel, double shift);

// ---------------------------------------------------------------------------
// Notch bandpass tune frequency (nbp.h): the RF origin the per-channel notch
// database maps its absolute-Hz notch centres from.
// calc_nbp_lightweight computes offset = tunefreq + shift
// (third_party/wdsp/src/nbp.c:192), so this is the hosting DDC stream's
// CENTRE, NOT the slice frequency: RXANBPSetShiftFrequency above already
// carries the slice's displacement from that centre.
// From Thetis console.cs:31940-31941 [v2.10.3.15] (RX1 pushes the same
// tunefreq to both subrx ids, RX1DDSFreq being CentreFrequency at
// console.cs:31932) and console.cs:32926 [v2.10.3.15] (RX2).
// Internally idempotent: nbp.c:479 guards on if (tunefreq != a->tunefreq).
// ---------------------------------------------------------------------------

void RXANBPSetTuneFrequency(int channel, double tunefreq);

// ---------------------------------------------------------------------------
// Manual notch filter: the per-channel notch database (WDSP nbp.c)
// From Thetis Project Files/Source/Console/dsp.cs:703-737 [v2.10.3.15],
// P/Invoke declarations. Thetis marshals `active` / `run` / `autoincr` as C#
// bool, which DllImport marshals as a 4-byte Win32 BOOL; the C signatures
// below take int, which is the same wire value.
//
// The vendored third_party/wdsp/src/nbp.h declares only RXANBPSetFreqs (:96),
// RXANBPSetNC (:98) and RXANBPSetMP (:100). Every entry point below is
// PORT-exported from nbp.c but absent from that header, which is why it has to
// be declared here. RXANBPSetNC is deliberately NOT declared: the route to it
// already exists transitively through RXASetNC (RXA.c:1043).
// ---------------------------------------------------------------------------

// nbp.c:362, an INSERT at position `notch`. Returns -1 and mutates nothing
// when notch > nn or the database is already full (RXA.c:88 sizes it at 1024).
// Callers must surface the -1; the recovery is a full resync.
int RXANBPAddNotch(int channel, int notch, double fcenter, double fwidth,
                   int active);

// nbp.c:393, readback. Returns -1 and writes fcenter = -1.0, fwidth = 0.0,
// active = -1 when notch >= nn.
int RXANBPGetNotch(int channel, int notch, double* fcenter, double* fwidth,
                   int* active);

// nbp.c:444, overwrite in place. Returns -1 when notch >= nn.
int RXANBPEditNotch(int channel, int notch, double fcenter, double fwidth,
                    int active);

// nbp.c:418, erase and shift the remaining entries down one slot. Returns -1
// when notch >= nn.
int RXANBPDeleteNotch(int channel, int notch);

// nbp.c:465
void RXANBPGetNumNotches(int channel, int* nnotches);

// nbp.c:499, the ONLY writer of notchdb.master_run. RXA.c:86-88 builds every
// database with master_run = 0 and nbp0 with its notch-run flag 0, and both
// calc_nbp_lightweight (nbp.c:190) and calc_nbp_impulse (nbp.c:223) bypass the
// database entirely when fnfrun is 0. A channel that never gets this call is
// notch-inert, not merely notch-empty.
void RXANBPSetNotchesRun(int channel, int run);

// nbp.c:594, narrowest notch the current filter can realise. Varies with the
// filter's coefficient count and sample rate (min_notch_width, nbp.c:82-95),
// so it is not a constant.
void RXANBPGetMinNotchWidth(int channel, double* minwidth);

// nbp.c:604
void RXANBPSetAutoIncrease(int channel, int autoincr);

// ---------------------------------------------------------------------------
// Patch panel (patchpanel.h) — final mix stage in RXA pipeline
// ---------------------------------------------------------------------------

// Enable/disable the audio panel (mute when run=0, unmute when run=1).
// From Thetis Project Files/Source/Console/dsp.cs:393-394 — P/Invoke decl
// WDSP: third_party/wdsp/src/patchpanel.c:126
void SetRXAPanelRun(int channel, int run);

// AF Gain — final scalar applied to the RXA audio panel output. WDSP rxa.c:538
// initializes gain1 = 4.0 (+12 dB), so the host MUST call this to bring the
// audio panel to a sane unity level. Thetis's RXOutputGain setter passes
// slider/Maximum (0.0..1.0) here directly; see radio.cs:1089 [v2.10.3.14].
// From Thetis Project Files/Source/Console/dsp.cs:399-400 [v2.10.3.14] — P/Invoke decl
// WDSP: third_party/wdsp/src/patchpanel.c:142
void SetRXAPanelGain1(int channel, double gain);

// Set stereo pan position. pan=0.0 → full left, pan=0.5 → center, pan=1.0 → full right.
// WDSP applies sin-law panning: adjusts gain2I/gain2Q via sin(pan*PI).
// NereusSDR uses -1..+1 range; convert with wdsp_pan = (nereus_pan + 1.0) / 2.0.
// From Thetis Project Files/Source/Console/radio.cs:1386-1403
//   pan default = 0.5f (center), dsp.cs:402-403 P/Invoke decl
// WDSP: third_party/wdsp/src/patchpanel.c:159
void SetRXAPanelPan(int channel, double pan);

// bin=0 → copy=1 → dual mono (Q := I, same audio on both channels)
// bin=1 → copy=0 → binaural (I and Q separate, for headphone stereo image)
// From Thetis radio.cs:1157 — Thetis default BinOn=false → dual mono
// WDSP: third_party/wdsp/src/patchpanel.c:187
void SetRXAPanelBinaural(int channel, int bin);

// ---------------------------------------------------------------------------
// AGC (wcpAGC.h)
// ---------------------------------------------------------------------------

void SetRXAAGCMode(int channel, int mode);

void SetRXAAGCFixed(int channel, double fixed_agc);

void SetRXAAGCAttack(int channel, int attack);

void SetRXAAGCDecay(int channel, int decay);

void SetRXAAGCHang(int channel, int hang);

void SetRXAAGCTop(int channel, double max_agc);

void GetRXAAGCTop(int channel, double* max_agc);

void SetRXAAGCSlope(int channel, int slope);

void SetRXAAGCThresh(int channel, double thresh, double size, double rate);

void GetRXAAGCThresh(int channel, double* thresh, double size, double rate);

void SetRXAAGCHangLevel(int channel, double hangLevel);

void SetRXAAGCHangThreshold(int channel, int hangthreshold);

// =====================================================================
// NR1 — Adaptive Noise Reduction (WDSP anr.c, Warren Pratt NR0V)
// From Thetis wdsp/anr.h:47-52 [v2.10.3.13]. Channel = WDSP channel id.
// =====================================================================

void SetRXAANRRun(int channel, int setit);

void SetRXAANRVals(int channel, int taps, int delay, double gain, double leakage);

void SetRXAANRTaps(int channel, int taps);

void SetRXAANRDelay(int channel, int delay);

void SetRXAANRGain(int channel, double gain);

void SetRXAANRLeakage(int channel, double leakage);

void SetRXAANRPosition(int channel, int position);  // 0=pre-AGC, 1=post-AGC

// =====================================================================
// ANF — Automatic Notch Filter (WDSP anf.c)
// From Thetis wdsp/anf.h [v2.10.3.13].
// =====================================================================

void SetRXAANFRun(int channel, int setit);

// Tuning, third_party/wdsp/src/anf.c.
void SetRXAANFVals(int channel, int taps, int delay, double gain, double leakage);

void SetRXAANFTaps(int channel, int taps);

void SetRXAANFDelay(int channel, int delay);

void SetRXAANFGain(int channel, double gain);

void SetRXAANFLeakage(int channel, double leakage);

void SetRXAANFPosition(int channel, int position);  // 0=pre-AGC, 1=post-AGC

// =====================================================================
// NR2 — EMNR (WDSP emnr.c, Warren Pratt NR0V).
// From Thetis wdsp/emnr.h + setup.cs [v2.10.3.13].
// =====================================================================

void SetRXAEMNRRun(int channel, int run);

void SetRXAEMNRPosition(int channel, int position);

void SetRXAEMNRgainMethod(int channel, int method);

void SetRXAEMNRnpeMethod(int channel, int method);

void SetRXAEMNRaeRun(int channel, int run);

void SetRXAEMNRaeZetaThresh(int channel, double zetathresh);

void SetRXAEMNRaePsi(int channel, double psi);

void SetRXAEMNRtrainZetaThresh(int channel, double thresh);

void SetRXAEMNRtrainT2(int channel, double t2);

// Post-processing cascade — the "Noise post proc" group in Thetis screenshot.
// From Thetis wdsp/emnr.c:951-995 [v2.10.3.13]. Internal scaling: Thetis
// setup.cs divides the UI int value by 100 before passing (e.g. UI 15 → 0.15).
void SetRXAEMNRpost2Run(int channel, int run);

void SetRXAEMNRpost2Nlevel(int channel, double nlevel);

void SetRXAEMNRpost2Factor(int channel, double factor);

void SetRXAEMNRpost2Rate(int channel, double tc);

void SetRXAEMNRpost2Taper(int channel, int taper);

// =====================================================================
// NR3 — RNNR (WDSP rnnr.c, Samphire MW0LGE, rnnoise backend).
// From Thetis wdsp/rnnr.c:161-176, 348-401 [v2.10.3.13].
// =====================================================================

void SetRXARNNRRun(int channel, int run);

void SetRXARNNRPosition(int channel, int position);

void SetRXARNNRUseDefaultGain(int channel, int use_default_gain);

// Global (not per-channel): loads an rnnoise .bin model. Empty path ("")
// reverts to the baked-in default model.
void RNNRloadModel(const char* file_path);

// =====================================================================
// NR4 — SBNR (WDSP sbnr.c, Samphire MW0LGE, libspecbleach backend).
// From Thetis wdsp/sbnr.c:144-241 [v2.10.3.13].
// =====================================================================

void SetRXASBNRRun(int channel, int run);

void SetRXASBNRreductionAmount(int channel, float amount);

void SetRXASBNRsmoothingFactor(int channel, float factor);

void SetRXASBNRwhiteningFactor(int channel, float factor);

void SetRXASBNRnoiseRescale(int channel, float factor);

void SetRXASBNRpostFilterThreshold(int channel, float threshold);

void SetRXASBNRnoiseScalingType(int channel, int noise_scaling_type);

// NNR, pinned TAPR WDSP 2.2.0 nnr.c/nnet.c [92e842f]. Model paths are
// process-wide and are set before channel creation. Application code uses
// NnrAdapter's accepted configuration/status boundary for live tuning.
void SetNNRModelPathSlot(int slot, const char* path);
void SetNNRModelPath(const char* path);
void SetRXANNRRun(int channel, int run);
void SetRXANNRPosition(int channel, int position);
void SetRXANNRMaskFloor(int channel, double floorDb);
int SetRXANNRModel(int channel, int slot);
int GetRXANNRModel(int channel);
void SetRXANNRTestMode(int channel, int mode);
void SetRXANNRcmode(int channel, int mode);
void SetRXANNRAlpha(int channel, double alpha);
void SetRXANNRAlphaKnee(int channel, double kneeDb);
void SetRXANNRTau(int channel, double seconds);
void SetRXANNRMaxGain(int channel, double gainDb);
void SetRXANNRSmooth(int channel, double attackMs, double releaseMs);
// NereusSDR nnr.c (R-R3-40): runtime NNR limit. limit: 0 none, 1 standard
// model only, 2 off. Never takes the channel DSP lock; the channel's worker
// applies it at its next block. Same declaration as nnr_compat.h.
void RequestRXANNRLimit(int channel, int limit);

// ---------------------------------------------------------------------------
// Spectral noise blanker (snb.h) — From Thetis dsp.cs P/Invoke declarations
// ---------------------------------------------------------------------------

// WDSP: third_party/wdsp/src/snb.c:579
void SetRXASNBARun(int channel, int run);

// SNB tuning — channel-id based setters callable post-create.
// All declared in WDSP third_party/wdsp/src/snb.c:595-663 [v2.10.3.13].
// Thetis wires these from setup.cs SNB controls (udSNBK1/K2/OutputBW);
// NereusSDR wires them from Setup → DSP → NB/SNB → SNB group.
void SetRXASNBAovrlp           (int channel, int ovrlp);
void SetRXASNBAasize           (int channel, int size);
void SetRXASNBAnpasses         (int channel, int npasses);
void SetRXASNBAk1              (int channel, double k1);
void SetRXASNBAk2              (int channel, double k2);
void SetRXASNBAbridge          (int channel, int bridge);
void SetRXASNBApresamps        (int channel, int presamps);
void SetRXASNBApostsamps       (int channel, int postsamps);
void SetRXASNBApmultmin        (int channel, double pmultmin);
void SetRXASNBAOutputBandwidth (int channel, double flow, double fhigh);

// ---------------------------------------------------------------------------
// Noise blanker — external (nob.h, nob.c)
// ---------------------------------------------------------------------------

void create_anbEXT(int id, int run, int buffsize, double samplerate,
                   double tau, double hangtime, double advtime,
                   double backtau, double threshold);

void destroy_anbEXT(int id);

void flush_anbEXT(int id);

void xanbEXT(int id, double* in, double* out);

// NB1 post-create setters — called after create_anbEXT to override defaults.
// Declared in Thetis Project Files/Source/Console/HPSDR/specHPSDR.cs:965-977
// WDSP: third_party/wdsp/src/nob.c
// Thetis cmaster.c:43-53 [v2.10.3.13] create-time defaults:
//   tau=0.0001, hangtime=0.0001, advtime=0.0001, backtau=0.05, threshold=30.0

void SetEXTANBTau(int id, double tau);
void SetEXTANBHangtime(int id, double time);
void SetEXTANBAdvtime(int id, double time);
void SetEXTANBBacktau(int id, double tau);
void SetEXTANBThreshold(int id, double thresh);

// Live buffer/rate setters — called from the SetXcmInrate-equivalent path
// (NbFamily::setSampleRate) when the channel input rate or buffer size
// changes without re-create. Each updates the internal field then calls
// initBlanker() to recompute time-domain constants.
// From Thetis specHPSDR.cs (declared) + WDSP nob.c:354-373.
void SetEXTANBBuffsize(int id, int size);
void SetEXTANBSamplerate(int id, int rate);

// ---------------------------------------------------------------------------
// Noise blanker II — external (nobII.h, nobII.c)
// ---------------------------------------------------------------------------

void create_nobEXT(int id, int run, int mode, int buffsize, double samplerate,
                   double slewtime, double hangtime, double advtime,
                   double backtau, double threshold);

void destroy_nobEXT(int id);

void flush_nobEXT(int id);

void xnobEXT(int id, double* in, double* out);

// NB2 advanced sub-parameters — called after create_nobEXT to override defaults.
// Declared in Thetis Project Files/Source/Console/HPSDR/specHPSDR.cs:922-937
// WDSP: third_party/wdsp/src/nobII.c:658,686,697,707,727

// mode: 0=zero, 1=sample-hold, 2=mean-hold, 3=hold-sample, 4=interpolate
// From Thetis specHPSDR.cs:937 — SetEXTNOBMode(int id, int mode)
// WDSP: third_party/wdsp/src/nobII.c:658
void SetEXTNOBMode(int id, int mode);

// tau: slew time constant in seconds (sets both advslewtime and hangslewtime)
// From Thetis specHPSDR.cs:922 — SetEXTNOBTau(int id, double tau)
// WDSP: third_party/wdsp/src/nobII.c:686
void SetEXTNOBTau(int id, double tau);

// hangtime: hang time in seconds after blanked impulse
// From Thetis specHPSDR.cs:925 — SetEXTNOBHangtime(int id, double time)
// WDSP: third_party/wdsp/src/nobII.c:697
void SetEXTNOBHangtime(int id, double time);

// advtime: advance/lead time in seconds before detected impulse
// From Thetis specHPSDR.cs:928 — SetEXTNOBAdvtime(int id, double time)
// WDSP: third_party/wdsp/src/nobII.c:707
void SetEXTNOBAdvtime(int id, double time);

// threshold: detection threshold (dimensionless ratio; create default 30.0)
// From Thetis specHPSDR.cs:934 — SetEXTNOBThreshold(int id, double thresh)
// WDSP: third_party/wdsp/src/nobII.c:727
void SetEXTNOBThreshold(int id, double thresh);

// backtau: averaging time constant for signal magnitude (seconds)
// From Thetis specHPSDR.cs:931 — SetEXTNOBBacktau(int id, double tau)
// WDSP: third_party/wdsp/src/nobII.c
void SetEXTNOBBacktau(int id, double tau);

// Live buffer/rate setters — companion to the NB1 pair above.
// From Thetis specHPSDR.cs (declared) + WDSP nobII.c:666-683. Each updates
// the internal field then calls init_nob() to recompute time-domain constants.
void SetEXTNOBBuffsize(int id, int size);
void SetEXTNOBSamplerate(int id, int rate);

// ---------------------------------------------------------------------------
// APF — Audio Peak Filter (apfshadow.c / apfshadow.h)
//
// The APF shadow coordinates 4 underlying filter types via a single facade.
// From Thetis Project Files/Source/Console/radio.cs:1910-2008
// WDSP: third_party/wdsp/src/apfshadow.c:45,93,117,141,165
// ---------------------------------------------------------------------------

// Select filter type: 0=double-pole, 1=matched, 2=gaussian, 3=bi-quad
// From Thetis radio.cs:1986 — _rx_apf_type = 3 (bi-quad)
void SetRXASPCWSelection(int channel, int selection);

// Enable/disable APF processing
// From Thetis radio.cs:1910 — rx_apf_run default = false
void SetRXASPCWRun(int channel, int run);

// Set center frequency in Hz
// From Thetis radio.cs:1929 — rx_apf_freq default = 600.0 Hz
void SetRXASPCWFreq(int channel, double f_center);

// Set bandwidth in Hz
// From Thetis radio.cs:1948 — rx_apf_bw default = 600.0 Hz
void SetRXASPCWBandwidth(int channel, double bandwidth);

// Set gain (linear scale)
// From Thetis radio.cs:1967 — rx_apf_gain default = 1.0
void SetRXASPCWGain(int channel, double gain);

// ---------------------------------------------------------------------------
// Squelch — SSB (ssql.c / ssql.h)
//
// From Thetis Project Files/Source/Console/radio.cs:1185-1229
// WDSP: third_party/wdsp/src/ssql.c:331,339
// threshold: 0.0..1.0 linear (Thetis default _fSSqlThreshold = 0.16f)
// ---------------------------------------------------------------------------

void SetRXASSQLRun(int channel, int run);

void SetRXASSQLThreshold(int channel, double threshold);

// ---------------------------------------------------------------------------
// Squelch — AM (amsq.h)
//
// From Thetis Project Files/Source/Console/radio.cs:1164-1178, 1293-1310
// WDSP: third_party/wdsp/src/amsq.c — threshold in dB (pow(10,t/20) applied internally)
// threshold: rx_squelch_threshold default = -150.0 dB
// ---------------------------------------------------------------------------

void SetRXAAMSQRun(int channel, int run);

void SetRXAAMSQThreshold(int channel, double threshold);

void SetRXAAMSQMaxTail(int channel, double tail);

// ---------------------------------------------------------------------------
// Squelch — FM (fmsq.c / fmsq.h)
//
// From Thetis Project Files/Source/Console/radio.cs:1274-1329
// WDSP: third_party/wdsp/src/fmsq.c:239,247
// SetRXAFMSQRun is NOT declared in fmsq.h but is exported from fmsq.c.
// threshold: linear 0..1 scale (Thetis fm_squelch_threshold = 1.0f, not dB)
// ---------------------------------------------------------------------------

void SetRXAFMSQRun(int channel, int run);

void SetRXAFMSQThreshold(int channel, double threshold);

// ---------------------------------------------------------------------------
// Metering (meter.h)
// ---------------------------------------------------------------------------

double GetRXAMeter(int channel, int mt);

double GetTXAMeter(int channel, int mt);

// ---------------------------------------------------------------------------
// Peak-bin detector (analyzer.c)
//
// These two functions configure and read the "strongest bin in passband"
// detector that Thetis drives from setupDisplayMaxBinDetect().
//
// From Thetis Console/dsp.cs:846-847 [@501e3f5] (P/Invoke declarations):
//   void SetupDetectMaxBin(int run, int disp, int ss, int LO, double rate,
//                          double fLow, double fHigh, double tau, int frame_rate)
//   double GetDetectMaxBin(int disp)
// From Thetis wdsp/analyzer.c:775 and 830 [@501e3f5] (C implementation).
// Call site: Thetis Console/console.cs:51150 [@501e3f5]
// ---------------------------------------------------------------------------

void SetupDetectMaxBin(int run, int disp, int ss, int LO, double rate,
                       double fLow, double fHigh, double tau, int frame_rate);

double GetDetectMaxBin(int disp);

// ---------------------------------------------------------------------------
// Wisdom + impulse cache (wisdom.c, impulse_cache.h)
// ---------------------------------------------------------------------------

int  WDSPwisdom(char* directory);

char* wisdom_get_status(void);

void init_impulse_cache(int use);

void destroy_impulse_cache(void);

int  save_impulse_cache(const char* path);

int  read_impulse_cache(const char* path);

void use_impulse_cache(int use);

// ---------------------------------------------------------------------------
// Version (version.c)
// ---------------------------------------------------------------------------

int GetWDSPVersion(void);
int GetWDSPBuildInfo(char* info, int size);

// ---------------------------------------------------------------------------
// TX PostGen (gen1) — TUNE-tone carrier (gen.c)
//
// gen1 is the last DSP stage before up-slew ramp and output metering.
// Mode 0 = sine tone (used for TUNE carrier).
// Mode 1 = two-tone (used for 2-TONE IMD test — 3M-3a scope).
//
// From Thetis wdsp/gen.c:783-813 [v2.10.3.13].
// Call-site: console.cs:30031-30040 [v2.10.3.13] — chkTUN_CheckedChanged.
// Ported by NereusSDR Task C.3 (3M-1a).
// ---------------------------------------------------------------------------

// From Thetis wdsp/gen.c:784-789 [v2.10.3.13] — txa[ch].gen1.p->run
void SetTXAPostGenRun(int channel, int run);

// From Thetis wdsp/gen.c:792-797 [v2.10.3.13] — txa[ch].gen1.p->mode
// mode: 0=sine tone, 1=two-tone, 2=noise, 3=sweep, 4=sawtooth, 5=triangle, 6=pulse
void SetTXAPostGenMode(int channel, int mode);

// From Thetis wdsp/gen.c:800-805 [v2.10.3.13] — txa[ch].gen1.p->tone.mag
void SetTXAPostGenToneMag(int channel, double mag);

// From Thetis wdsp/gen.c:808-813 [v2.10.3.13] — txa[ch].gen1.p->tone.freq + calc_tone()
// Signed Hz; caller provides sign per DSP mode (LSB/CWL/DIGL → negative).
void SetTXAPostGenToneFreq(int channel, double freq);

// ---------------------------------------------------------------------------
// TX PostGen (gen1): pulsed tone, mode 6, for pulsed TUNE (gen.c)
// Callsite: Thetis console.cs:30210-30235 [v2.10.3.15] SetupTunePulse.
// ---------------------------------------------------------------------------

// Amplitude (linear) while the pulse is on. third_party/wdsp/src/gen.c:930
void SetTXAPostGenPulseMag(int channel, double mag);
// Pulses per second. third_party/wdsp/src/gen.c:941
void SetTXAPostGenPulseFreq(int channel, double freq);
// Full-on part of each period (0..1), ramps not included. gen.c:953
void SetTXAPostGenPulseDutyCycle(int channel, double dc);
// Tone frequency (Hz, signed). third_party/wdsp/src/gen.c:965
void SetTXAPostGenPulseToneFreq(int channel, double freq);
// Ramp length (seconds), each of the two. third_party/wdsp/src/gen.c:976
void SetTXAPostGenPulseTransition(int channel, double transtime);
// 0 = I only, 1 = I and Q. third_party/wdsp/src/gen.c:988
void SetTXAPostGenPulseIQout(int channel, int IQout);
// The pulse that is on, or else the next one, stays on; phase and ramp kept.
// A NereusSDR addition in third_party/wdsp/src/gen.c.
void SetTXAPostGenPulseHold(int channel);

// ---------------------------------------------------------------------------
// TX PostGen (gen1) — Two-tone IMD test (gen.c)
//
// gen1 mode 1 = continuous two-tone, mode 7 = pulsed two-tone.
// These setters drive the SetupForm TXA PostGen test source, ported by
// Phase 3M-1c E.2-E.6.
//
// From Thetis wdsp/gen.c:817-962 [v2.10.3.13].
// Call-sites: setup.cs:11084-11107 (continuous + pulsed common config),
//             setup.cs:34409-34418 (setupTwoTonePulse — pulse-profile knobs),
//             setup.cs:11166 (TX-off run=0).
// Ported by NereusSDR Tasks E.2-E.6 (3M-1c).
// ---------------------------------------------------------------------------

// Continuous-mode two-tone amplitudes (linear).
// From Thetis wdsp/gen.c:817-823 [v2.10.3.13] — txa[ch].gen1.p->tt.mag1/mag2
void SetTXAPostGenTTMag(int channel, double mag1, double mag2);

// Continuous-mode two-tone frequencies (Hz).
// From Thetis wdsp/gen.c:826-833 [v2.10.3.13] — txa[ch].gen1.p->tt.f1/f2
void SetTXAPostGenTTFreq(int channel, double freq1, double freq2);

// Pulsed-mode two-tone amplitudes (linear).
// From Thetis wdsp/gen.c:915-923 [v2.10.3.13] — txa[ch].gen1.p->ttpulse.mag1/mag2
void SetTXAPostGenTTPulseMag(int channel, double mag1, double mag2);

// Pulsed-mode window pulse rate (Hz, single-parameter — distinct from
// PulseToneFreq below which takes a pair).
// From Thetis wdsp/gen.c:926-933 [v2.10.3.13] — txa[ch].gen1.p->ttpulse.pulse_freq
void SetTXAPostGenTTPulseFreq(int channel, double freq);

// Pulsed-mode duty cycle (fraction 0..1).
// From Thetis wdsp/gen.c:935-942 [v2.10.3.13] — txa[ch].gen1.p->ttpulse.duty_cycle
void SetTXAPostGenTTPulseDutyCycle(int channel, double dc);

// Pulsed-mode tone frequencies (Hz).
// From Thetis wdsp/gen.c:944-952 [v2.10.3.13] — txa[ch].gen1.p->ttpulse.f1/f2
void SetTXAPostGenTTPulseToneFreq(int channel, double freq1, double freq2);

// Pulsed-mode ramp transition time (seconds).
// From Thetis wdsp/gen.c:955-962 [v2.10.3.13] — txa[ch].gen1.p->ttpulse.transtime
void SetTXAPostGenTTPulseTransition(int channel, double transtime);

// Pulsed-mode I/Q-out enable flag (0 = real out only, 1 = I and Q both).
// Required by setupTwoTonePulse() at setup.cs:34414 [v2.10.3.13]:
//   console.radio.GetDSPTX(0).TXPostGenTTPulseIQOut = true;
// From Thetis wdsp/gen.c:963-969 [v2.10.3.13] — txa[ch].gen1.p->ttpulse.IQout
void SetTXAPostGenTTPulseIQout(int channel, int IQout);

// ---------------------------------------------------------------------------
// TX stage Run setters — TxChannel::setRunning() + setStageRunning()
//
// These are called from TxChannel::setRunning() (cfir only) and from
// TxChannel::setStageRunning() to enable/disable individual TXA pipeline
// stages.  Each corresponds to a PORT-exported WDSP function.
//
// NOTE: rsmpin and rsmpout have NO exported Set*Run API. Their run flags are
// managed internally by WDSP's TXAResCheck() (wdsp/TXA.c:809-817
// [v2.10.3.13]), which sets run=1 iff the relevant rates differ.  They are
// therefore absent from this list.
//
// Ported by NereusSDR Task C.4 (3M-1a).
// ---------------------------------------------------------------------------

// cfir (stage 28): custom CIC FIR filter, used for Protocol 2 output path.
// Thetis cmaster.cs:522-527 [v2.10.3.13]: false for P1 (USB), true for P2.
// From Thetis wdsp/cfir.c:233-238 [v2.10.3.13] and wdsp/cfir.h:71.
void SetTXACFIRRun(int channel, int run);

// gen0 (stage 1): TX PreGen, mode=2 noise. Used for 2-TONE (3M-3a).
// From Thetis wdsp/gen.c:636-641 [v2.10.3.13].
void SetTXAPreGenRun(int channel, int run);

// panel (stage 2): audio panel / mic gain.
// From Thetis wdsp/patchpanel.c:201-206 [v2.10.3.13] and patchpanel.h:74.
void SetTXAPanelRun(int channel, int run);

// phrot (stage 3): phase rotator for SSB carrier-phase correction.
// From Thetis wdsp/iir.c:665-670 [v2.10.3.13].
void SetTXAPHROTRun(int channel, int run);

// phrot corner frequency in Hz.  WDSP rebuilds the all-pass coefficients on
// every set (decalc_phrot + calc_phrot) — non-trivial cost; avoid spamming.
// csDSP-protected (cs_update).
// From Thetis wdsp/iir.c:675-683 [v2.10.3.13].
void SetTXAPHROTCorner(int channel, double corner);

// phrot number of all-pass stages.  WDSP rebuilds the coefficient bank on
// every set (decalc_phrot + calc_phrot) — non-trivial cost; avoid spamming.
// csDSP-protected (cs_update).
// From Thetis wdsp/iir.c:686-694 [v2.10.3.13].
void SetTXAPHROTNstages(int channel, int nstages);

// phrot reverse-rotation flag (cheap — just flips the sign).
// csDSP-protected (cs_update).
// From Thetis wdsp/iir.c:697-703 [v2.10.3.13].
void SetTXAPHROTReverse(int channel, int reverse);

// amsq (stage 5): TX AM squelch / downward expander.
// From Thetis wdsp/amsq.c:246-252 [v2.10.3.13] and amsq.h:83.
// TAPR 2.2.0 ammod.c, SetTXAAMCarrierLevel [@92e842f]
void SetTXAAMCarrierLevel(int channel, double c_level);
void SetTXAAMSQRun(int channel, int run);

// eqp (stage 6): TX parametric EQ.
// From Thetis wdsp/eq.c:742-747 [v2.10.3.13].
void SetTXAEQRun(int channel, int run);
// Local WDSP extensions in RXA.c, eq.c and siphon.c.
void NereusSetRxEqPosition(int channel, int late);
unsigned int NereusRequestRxPeaks(int channel, double* peaks);
unsigned int NereusAudioFrame(int channel, int tx, float* samples, int size, int* rate);
// iobuffs.c: the monitor audio of the block fexchange0 just returned, at the
// channel's dsp_rate. 1, or 0 with `out` untouched when there is none.
int NereusTxMonitorBlock(int channel, float* out, int frames);
void NereusRxEqProfile(int channel, int nfreqs, double* f, double* g, double* q);
// third_party/wdsp/src/eq.c:656
void SetRXAEQRun(int channel, int run);

// TX EQ DSP-tier setters — Phase 3M-3a-i Task B-1.
// These reallocate the EQ impulse response and (eq.c:750-828 [v2.10.3.13])
// are NOT csDSP-protected; call only from the main thread.  See TxChannel.h
// wrapper docs for the threading rationale.
//
// From Thetis wdsp/eq.c:750-764 [v2.10.3.13] — SetTXAEQNC (filter coefficients).
void SetTXAEQNC(int channel, int nc);
// From Thetis wdsp/eq.c:767-776 [v2.10.3.13] — SetTXAEQMP (minimum-phase flag).
void SetTXAEQMP(int channel, int mp);
// From Thetis wdsp/eq.c:780-806 [v2.10.3.15] and dsp.cs:787-788: SetTXAEQProfile.
//   F[0..nfreqs] freqs Hz (F[0] unused / preamp pad)
//   G[0..nfreqs] gains dB (G[0] = preamp)
//   Q[0..nfreqs] Q factors (Q[0] unused), or nullptr: the legacy EQ and the
//   parametric panel with Q factors off pass nullptr (eqform.cs:3041-3072).
// R-R3-49 (group A fix wave): the vendored eq.c takes Q as Thetis's does.
void SetTXAEQProfile(int channel, int nfreqs, double* F, double* G, double* Q);
// From Thetis wdsp/eq.c:807-816 [v2.10.3.13] — SetTXAEQCtfmode.
void SetTXAEQCtfmode(int channel, int mode);
// From Thetis wdsp/eq.c:819-828 [v2.10.3.13] — SetTXAEQWintype.
void SetTXAEQWintype(int channel, int wintype);

// An EQ of our own, outside any channel (third_party/wdsp/src/eq.h
// [@92e842f]), for VoiceTxChain. `in` holds `size` complex samples and
// `out` twice that (the filter's inverse FFT writes them all; the first
// `size` are the result); both must outlive it. NereusSetProfile_eqp is
// SetTXAEQProfile for it.
struct _eqp;
_eqp* create_eqp(int run, int size, int nc, int mp, double* in, double* out,
                 int nfreqs, double* F, double* G, int ctfmode, int wintype, int samplerate);
void destroy_eqp(_eqp* a);
void flush_eqp(_eqp* a);
void xeqp(_eqp* a);
void NereusSetProfile_eqp(_eqp* a, int nfreqs, double* F, double* G, double* Q);
// Builds nothing: NereusSetProfile_eqp follows.
void NereusSetShape_eqp(_eqp* a, int ctfmode, int wintype);
// From Thetis wdsp/eq.c:859-883 [v2.10.3.13] — SetTXAGrphEQ10
//   (10-band graphic EQ; txeq[0]=preamp dB, txeq[1..10]=band gains dB
//    at fixed centers 32/63/125/250/500/1k/2k/4k/8k/16k Hz).
void SetTXAGrphEQ10(int channel, int* txeq);

// compressor (stage 14): TX speech compressor (COMP).
// Also adjusts bp1/bp2 bandpass routing via TXASetupBPFilters().
// From Thetis wdsp/compress.c:99-109 [v2.10.3.13] and compress.h:60.
void SetTXACompressorRun(int channel, int run);

// CPDR gain (dB).  Internally WDSP stores pow(10, gain/20.0).
// From Thetis wdsp/compress.c:111-117 [v2.10.3.13].
void SetTXACompressorGain(int channel, double gain);

// osctrl (stage 16): CESSB overshoot control.
// From Thetis wdsp/osctrl.c:142-147 [v2.10.3.13].
void SetTXAosctrlRun(int channel, int run);

// cfcomp (stage 11): continuous frequency compander.
// From Thetis wdsp/cfcomp.c:632-737 [v2.10.3.13].
void SetTXACFCOMPRun(int channel, int run);

// CFC pre/post position. 0 = pre-EQ, 1 = post-EQ (Thetis usage).
// From Thetis wdsp/cfcomp.c:643-653 [v2.10.3.13].
void SetTXACFCOMPPosition(int channel, int pos);

// CFC profile arrays.  Five required vectors plus two optional Q skirts:
//   F  - centre frequencies (Hz)               [length nfreqs]
//   G  - gain at each F (dB)                   [length nfreqs]
//   E  - max-gain ceiling at each F (dB)       [length nfreqs]
//   Qg - Q for the gain skirt    (length nfreqs, or NULL to disable)
//   Qe - Q for the ceiling skirt (length nfreqs, or NULL to disable)
//
// NULL-Qg / NULL-Qe semantics — from cfcomp.c:669-682 [v2.10.3.13]: when
// either pointer is NULL, WDSP does not allocate the corresponding `a->Qg`
// or `a->Qe` array and `calc_comp` falls back to the linear interpolation
// path for that skirt (cfcomp.c:171-183).  When both are non-NULL, WDSP
// runs the Gaussian-tail Q-shaped interpolation (cfcomp.c:184-296).
// Either Qg or Qe may be NULL independently — they don't have to agree.
//
// As of Phase 3M-3a-ii Batch 1.5 (2026-04-30) the bundled
// `third_party/wdsp/src/cfcomp.{c,h}` is the Thetis v2.10.3.13 version, so
// this declaration matches the bundled symbol exactly — TxChannel::
// setTxCfcProfile forwards Qg/Qe through to WDSP without the linker drop
// that the TAPR v1.29 vintage required.
//
// From Thetis wdsp/cfcomp.c:656 [v2.10.3.13] — 7-arg with per-band Qg
// (gain skirt Q) and Qe (ceiling skirt Q).  Either Qg or Qe may be NULL
// to opt out per-skirt.
void SetTXACFCOMPprofile(int channel, int nfreqs, double* F, double* G, double* E,
                         double* Qg, double* Qe);

// CFC pre-compression in dB.  WDSP stores pow(10, 0.05 * dB) internally and
// pre-applies the linear gain to cfc_gain[].
// From Thetis wdsp/cfcomp.c:700-715 [v2.10.3.13].
void SetTXACFCOMPPrecomp(int channel, double precomp);

// CFC post-EQ run gate.  Independent from the main CFC run flag — when on,
// WDSP applies the peq filter after the comp curve.
// From Thetis wdsp/cfcomp.c:717-727 [v2.10.3.13].
void SetTXACFCOMPPeqRun(int channel, int run);

// CFC pre-PEQ gain (dB).  WDSP stores pow(10, 0.05 * dB) as prepeqlin.
// From Thetis wdsp/cfcomp.c:729-737 [v2.10.3.13].
void SetTXACFCOMPPrePeq(int channel, double prepeq);

// ── TX channel default config — from deskhpsdr/src/transmitter.c:1459-1473 [@120188f]
// These calls are invoked AFTER OpenChannel(... type=1 ...) to put the WDSP TX
// channel into a sane state.  Without them ALC's max gain integrator runs to
// infinity on silent input (NullMicSource) and produces inf samples on output.
//
// alc (stage 14, wcpAGC): TX ALC.
// From Thetis wdsp/wcpAGC.c:570-610 [v2.10.3.13].
void SetTXAALCSt(int channel, int state);          // wcpAGC.c:570 — ALC on/off (1 = on)
void SetTXAALCAttack(int channel, int attack);     // wcpAGC.c:578 — attack ms (1 = 1 ms)
void SetTXAALCDecay(int channel, int decay);       // wcpAGC.c:586 — decay ms (10 = 10 ms)
void SetTXAALCMaxGain(int channel, double maxgain); // wcpAGC.c:604 — max gain dB (0 = unity, no amplification)

// leveler (stage 13, wcpAGC): slow speech-leveling AGC. Sits between
// the mic preamp / bandpass and the ALC. Provides intelligibility
// compression so ALC only handles fast clip protection.
// From Thetis wdsp/wcpAGC.c:613-650 [v2.10.3.13].
void SetTXALevelerSt(int channel, int state);          // wcpAGC.c:613 — leveler on/off
void SetTXALevelerAttack(int channel, int attack);     // wcpAGC.c:621 — attack ms
void SetTXALevelerDecay(int channel, int decay);       // wcpAGC.c:630 — decay ms
void SetTXALevelerTop(int channel, double maxgain);    // wcpAGC.c:648 — max gain dB (Top)

// bp0 (stage 8): mandatory TX bandpass filter.
// From Thetis wdsp/bandpass.c — SetTXABandpass{Window,Run}.
void SetTXABandpassWindow(int channel, int window); // 1 = 7-term Blackman-Harris
void SetTXABandpassRun(int channel, int run);

// SetTXAMode: configure TXA pipeline for an operating mode (LSB/USB/AM/FM/...).
// Activates ammod/fmmod/preemph stages per mode and triggers TXASetupBPFilters.
// Mode integer matches NereusSDR DSPMode enum (LSB=0, USB=1, ..., DRM=11).
// From Thetis wdsp/TXA.c:753-789 [v2.10.3.13].
void SetTXAMode(int channel, int mode);

// SetTXABandpassFreqs: configure bp0 / bp1 / bp2 bandpass cutoffs in IQ space.
// LSB: low=-high_audio, high=-low_audio (e.g. -2850, -150).
// USB: low=+low_audio, high=+high_audio (e.g. +150, +2850).
// AM/DSB/SAM: symmetric (-high, +high).
// From Thetis wdsp/TXA.c:792-799 [v2.10.3.13].
// Cite: deskhpsdr/src/transmitter.c:2091-2191 [@120188f] — tx_set_filter
//   per-mode mapping from audio bandpass to IQ-space bandpass.
void SetTXABandpassFreqs(int channel, double f_low, double f_high);

// gen0 (stage 1): PreGen — pure tone generator (used for 2-TONE; off in 3M-1a).
// From Thetis wdsp/gen.c.
void SetTXAPreGenMode(int channel, int mode);       // 0 = sine
void SetTXAPreGenToneMag(int channel, double mag);
void SetTXAPreGenToneFreq(int channel, double freq);

// panel (stage 2): audio patch panel — selects which input source feeds the chain.
// From Thetis wdsp/patchpanel.c.
void SetTXAPanelSelect(int channel, int select);    // 2 = use Mic I sample (mono mic)

// panel (stage 2): mic gain scalar (linear, not dB).
//
// Sets txa[channel].panel.p->gain1 directly (patchpanel.c:209-216 [v2.10.3.13]).
// This is the WDSP-side knob for Audio.MicPreamp in Thetis.
//
// Called with 0.0 to silence the mic (mute=true path in setAudioMicGain).
// Called with Math.Pow(10.0, gain_db / 20.0) to restore gain (mute=false).
//
// From Thetis dsp.cs:411-412 [v2.10.3.13] — DLL import:
//   [DllImport("wdsp.dll", EntryPoint = "SetTXAPanelGain1", ...)]
//   public static extern void SetTXAPanelGain1(int channel, double gain);
// From Thetis wdsp/patchpanel.c:209-216 [v2.10.3.13] — implementation:
//   void SetTXAPanelGain1(int channel, double gain) { txa[ch].panel.p->gain1 = gain; }
void SetTXAPanelGain1(int channel, double gain);

// DEXP (downward expander / VOX) — wires SetDEXPRunVox, SetDEXPAttackThreshold,
// SetDEXPHoldTime (= VOX hang/hold time).
// WDSP takes int for bool parameters (0=false, 1=true).
// From Thetis wdsp/dexp.c [v2.10.3.13]:
//   SetDEXPRunVox:          dexp.c:616  — enable/disable VOX gating inside DEXP
//   SetDEXPAttackThreshold: dexp.c:544  — VOX trigger threshold (linear amplitude)
//   SetDEXPHoldTime:        dexp.c:505  — hold/hang time after audio drops (seconds)
// Cited from Thetis cmaster.cs [v2.10.3.13]:
//   SetDEXPRunVox:          cmaster.cs:199-200
//   SetDEXPAttackThreshold: cmaster.cs:187-188
//   SetDEXPHoldTime:        cmaster.cs:178-179
void SetDEXPRunVox(int id, int run);
void SetDEXPAttackThreshold(int id, double thresh);
void SetDEXPHoldTime(int id, double time);

// DEXP envelope / timing setters (Phase 3M-3a-iii Tasks 1-2).
// SetDEXPRun is the audio-domain master enable (separate from SetDEXPRunVox,
// which only gates VOX-keying).  SetDEXPDetectorTau / SetDEXPAttackTime /
// SetDEXPReleaseTime all take seconds (Thetis converts ms→s at the call-site;
// see setup.cs:18890-18931 [v2.10.3.13]).
// WDSP takes int for bool parameters (0=false, 1=true).
// From Thetis wdsp/dexp.c [v2.10.3.13]:
//   SetDEXPRun:           dexp.c:407 — audio-path expansion master enable
//   SetDEXPDetectorTau:   dexp.c:466 — input-envelope smoothing tau (seconds)
//   SetDEXPAttackTime:    dexp.c:479 — low→high gain ramp time (seconds)
//   SetDEXPReleaseTime:   dexp.c:492 — high→low gain ramp time (seconds)
// Cited from Thetis cmaster.cs [v2.10.3.13]:
//   SetDEXPRun:           cmaster.cs:166-167
//   SetDEXPDetectorTau:   cmaster.cs:169-170
//   SetDEXPAttackTime:    cmaster.cs:172-173
//   SetDEXPReleaseTime:   cmaster.cs:175-176
void SetDEXPRun(int id, int run);
void SetDEXPDetectorTau(int id, double tau);
void SetDEXPAttackTime(int id, double time);
void SetDEXPReleaseTime(int id, double time);

// DEXP gate / ratio setters (Phase 3M-3a-iii Task 3).
// Both take a LINEAR ratio at the WDSP boundary; Thetis converts at the
// call-site via Math.Pow(10, ±dB/20.0) — POSITIVE sign for ExpansionRatio
// (setup.cs:18918 [v2.10.3.13]), NEGATIVE sign for HysteresisRatio
// (setup.cs:18924 [v2.10.3.13]).  Hysteresis ratio = release / attack
// threshold: more dB → smaller linear ratio → wider gap.
// From Thetis wdsp/dexp.c [v2.10.3.13]:
//   SetDEXPExpansionRatio:  dexp.c:518 — exp_ratio (Hi_gain / Lo_gain)
//   SetDEXPHysteresisRatio: dexp.c:531 — hysteresis_ratio (Hold / Attack)
// Cited from Thetis cmaster.cs [v2.10.3.13]:
//   SetDEXPExpansionRatio:  cmaster.cs:181-182
//   SetDEXPHysteresisRatio: cmaster.cs:184-185
void SetDEXPExpansionRatio(int id, double ratio);
void SetDEXPHysteresisRatio(int id, double ratio);

// DEXP side-channel filter setters (Phase 3M-3a-iii Task 4).
// LowCut / HighCut are Hz on both sides (no conversion).  RunSideChannelFilter
// is the master enable for the band-pass that shapes the detector input
// (NOT the audio that gets gated).  WDSP takes int for bool parameters
// (0=false, 1=true).
// From Thetis wdsp/dexp.c [v2.10.3.13]:
//   SetDEXPLowCut:                dexp.c:582 — side-channel filter low cut (Hz)
//   SetDEXPHighCut:               dexp.c:594 — side-channel filter high cut (Hz)
//   SetDEXPRunSideChannelFilter:  dexp.c:606 — filter master enable
// Cited from Thetis cmaster.cs [v2.10.3.13]:
//   SetDEXPLowCut:                cmaster.cs:190-191
//   SetDEXPHighCut:               cmaster.cs:193-194
//   SetDEXPRunSideChannelFilter:  cmaster.cs:196-197
void SetDEXPLowCut(int id, double lowcut);
void SetDEXPHighCut(int id, double highcut);
void SetDEXPRunSideChannelFilter(int id, int run);

// DEXP audio look-ahead setters (Phase 3M-3a-iii Task 5).
// SetDEXPAudioDelay takes seconds (Thetis converts ms→s at the call-site
// via /1000.0 — setup.cs:18961 [v2.10.3.13]).  RunAudioDelay is the
// look-ahead master enable; Thetis ships chkDEXPLookAheadEnable as
// DEFAULT CHECKED (setup.Designer.cs:44808-44809 [v2.10.3.13]) so VOX/
// expander can fire JUST BEFORE the first syllable instead of clipping
// it.  WDSP takes int for bool parameters (0=false, 1=true).
// From Thetis wdsp/dexp.c [v2.10.3.13]:
//   SetDEXPRunAudioDelay:  dexp.c:626 — audio delay-line master enable
//   SetDEXPAudioDelay:     dexp.c:636 — audio delay (seconds)
// Cited from Thetis cmaster.cs [v2.10.3.13]:
//   SetDEXPRunAudioDelay:  cmaster.cs:202-203
//   SetDEXPAudioDelay:     cmaster.cs:205-206
void SetDEXPRunAudioDelay(int id, int run);
void SetDEXPAudioDelay(int id, double delay);

// Anti-VOX — wires SetAntiVOXRun and SetAntiVOXGain.
// WDSP takes int for bool parameters (0=false, 1=true).
// From Thetis wdsp/dexp.c [v2.10.3.13]:
//   SetAntiVOXRun:  dexp.c:657  — enable/disable anti-VOX side-chain cancellation
//   SetAntiVOXGain: dexp.c:688  — anti-VOX side-chain coupling gain
// Cited from Thetis cmaster.cs [v2.10.3.13]:
//   SetAntiVOXRun:  cmaster.cs:208-209
//   SetAntiVOXGain: cmaster.cs:211-212
void SetAntiVOXRun(int id, int run);
void SetAntiVOXGain(int id, double gain);

// Anti-VOX detector dimensions, smoothing tau, and audio feed.
// From Thetis dexp.c:666 [v2.10.3.13]. antivox_size: complex-sample buffer
//   size; setting it forces realloc of antivox_data + recompute of antivox_mult.
void SetAntiVOXSize(int id, int size);

// From Thetis dexp.c:677 [v2.10.3.13]. antivox_rate: sample rate of incoming
//   anti-vox data, used to recompute antivox_mult = exp(-1/(rate*tau)).
void SetAntiVOXRate(int id, double rate);

// From Thetis dexp.c:697 [v2.10.3.13]. antivox_tau: smoothing time-constant
//   in seconds.  Setup page passes ms/1000.0 (setup.cs:18995).
void SetAntiVOXDetectorTau(int id, double tau);

// From Thetis dexp.c:708 [v2.10.3.13]. Push one block of L/R audio (as
//   complex pairs) into DEXP's anti-VOX detector.  nsamples is ignored;
//   buffer MUST be exactly antivox_size complex samples wide.
void SendAntiVOXData(int id, int nsamples, double* data);

// DEXP lifecycle + per-block driver (Phase 3M-3a-iii Task 20 — bench fix).
//
// The DEXP DSP module instantiation that was missing from NereusSDR's
// TX-init path until 2026-05-03.  Without these the entire DEXP feature
// (every SetDEXP* setter, the pushvox callback registration, the
// audio-domain expansion, AND the VOX-keying state machine) was a no-op
// shell — pdexp[id] stayed permanently nullptr and every wrapper bailed
// out via its null-guard.  Bench-confirmed VOX-keying failure:
// `[VOXDIAG] registerVoxCallback ch= 1 SKIPPED: pdexp NULL`.
//
// WdspEngine::createTxChannel now invokes create_dexp() right after
// OpenChannel(type=1), mirroring Thetis ChannelMaster create_xmtr at
// cmaster.c:130-157 [v2.10.3.13] (which calls create_dexp before any
// downstream wrapper construction).  After this commit pdexp[1] is
// non-null when the TxChannel C++ wrapper's constructor runs and
// registerVoxCallback() succeeds.
//
// xdexp() runs once per audio block from TxWorkerThread::dispatchOneBlock,
// mirroring Thetis cmaster.c:388 [v2.10.3.13] (xdexp BEFORE fexchange0).
// destroy_dexp() runs from WdspEngine::destroyTxChannel after
// CloseChannel, matching destroy_xmtr at cmaster.c:265-267 [v2.10.3.15].
// SetDEXPIOBuffers re-points the in/out
// buffer pair while the DEXP is live; NereusSDR gives DEXP one buffer of
// its own for its lifetime (see WdspEngine.cpp at the create_dexp
// callsite) and does not call it.
//
// pushvox parameter on create_dexp: NereusSDR passes nullptr at create
// time; TxChannel::registerVoxCallback (3M-3a-iii Task 17) registers the
// real callback later via SendCBPushDexpVox.  This avoids ordering
// problems — registerVoxCallback runs from the TxChannel constructor
// AFTER createTxChannel returns, so pdexp[id] is already non-null when
// the registration happens.
//
// From Thetis wdsp/dexp.c [v2.10.3.13]:
//   create_dexp:       dexp.c:187-227 — allocates DEXP struct, stores in pdexp[id]
//   destroy_dexp:      dexp.c:230-239 — deallocates struct; owner must clear pdexp[id]
//   xdexp:             dexp.c:266-396 — per-block driver (envelope + state machine)
//   SetDEXPIOBuffers:  dexp.c:436-448 — re-point in/out buffers (heavy: rebuilds filter)
// Cited from Thetis cmaster.c [v2.10.3.13]:
//   create_dexp call:  cmaster.c:130-157 (default args verbatim from this site)
//   xdexp call:        cmaster.c:388     (BEFORE fexchange0 at cmaster.c:389)
//   destroy_dexp call: cmaster.c:267     (AFTER CloseChannel at cmaster.c:265)
void create_dexp(int id, int run_dexp, int size, double* in, double* out, int rate,
                 double dettau, double tattack, double tdecay, double thold,
                 double exp_ratio, double hyst_ratio, double attack_thresh,
                 int nc, int wtype, double lowcut, double highcut,
                 int run_filt, int run_vox, int run_audelay, double audelay,
                 void (NEREUS_STDCALL *pushvox)(int id, int active),
                 int antivox_run, int antivox_size, int antivox_rate,
                 double antivox_gain, double antivox_tau);
void destroy_dexp(int id);
void xdexp(int id);
void SetDEXPIOBuffers(int id, double* in, double* out);

// DEXP pushvox callback registration (Phase 3M-3a-iii Task 17 — bench fix).
//
// Register a callback that WDSP fires from the audio worker thread when the
// DEXP detector's state machine transitions LOW→ATTACK (mic envelope crossed
// the attack threshold, active=1) or when the HOLD timer expires after audio
// drops below threshold (active=0).  The callback drives MOX engagement —
// without it, SetDEXPRunVox(id, 1) sets WDSP's a->run_vox = 1 but threshold-
// crossings have nowhere to go (a->pushvox is NULL).
//
// On Windows the underlying WDSP function pointer carries __stdcall; on
// Linux/macOS WDSP's linux_port.h:65 shims `#define __stdcall` to nothing,
// so the callback ABI matches a plain C function pointer there.  The
// NEREUS_STDCALL macro (defined OUTSIDE the HAVE_WDSP guard, at the
// bottom of this header) keeps the consumer-side function-pointer
// signature byte-compatible with the WDSP-side typedef on every
// platform — and stays available in test builds that don't define
// HAVE_WDSP, so TxChannel's static callback declaration always
// resolves regardless of whether WDSP is linked.
//
// From Thetis wdsp/dexp.c:399-403 [v2.10.3.13]:
//   PORT void SendCBPushDexpVox (int id, void (__stdcall *pushvox)(int id, int active))
//   { DEXP a = pdexp[id]; ... a->pushvox = pushvox; ... }
//
// The Thetis Console-side analogue lives in cmaster.cs:1903-1906 [v2.10.3.13]
// as `VOX.PushVox(int id, int active) { Audio.VOXActive = (active == 1); }`,
// registered via cmaster.cs:1125 `SendCBPushVox(0, PushVoxDel)` against the
// ChannelMaster wrapper VOX (cmaster/vox.c:99-101 — same pushvox semantics
// at a different point in the pipeline).  NereusSDR has no ChannelMaster
// shim layer; we register against WDSP's DEXP pushvox directly and route
// the callback into MoxController::onVoxActive via a Qt signal — direct
// signal-driven MOX engagement instead of Thetis's Audio.VOXActive +
// PollPTT polling loop.
void SendCBPushDexpVox(int id, void (NEREUS_STDCALL *pushvox)(int id, int active));

// DEXP peak signal readback (Phase 3M-3a-iii Task 6).
// Returns the live audio peak observed by the DEXP detector.  Output is
// LINEAR amplitude (typical 0.0..1.0); Thetis converts to dB at the
// callsite via 20*Math.Log10(audio_peak) — see picVOX_Paint at
// console.cs:28952-28954 [v2.10.3.13].  `peak` is an OUT pointer (WDSP
// writes through it under cs_update); pass a non-null double.
// From Thetis wdsp/dexp.c:647-654 [v2.10.3.13]:
//   PORT void GetDEXPPeakSignal (int id, double* peak)
//   { DEXP a = pdexp[id]; ... *peak = a->peak; ... }
// Cited from Thetis cmaster.cs:163-164 [v2.10.3.13]:
//   [DllImport("wdsp.dll", EntryPoint = "GetDEXPPeakSignal", ...)]
//   public static extern void GetDEXPPeakSignal(int id, double* peak);
void GetDEXPPeakSignal(int id, double* peak);

// ---------------------------------------------------------------------------
// PureSignal API (calcc.c + cmaster.cs routing)
//
// Adaptive-predistortion calibration engine from pinned TAPR WDSP 2.10.
// CALCC is opaque.  GetPSRunCal is the narrow compatibility readback used
// for availability/run-state checks; callers never dereference CALCC.
//
// The routing functions take a "txid" (0 for primary
// transmitter) and a stream index; per cmaster.cs:533-534 [v2.10.3.13]
// "all current models use Stream0 for RX feedback / Stream1 for TX
// feedback" — the values do not change across boards.
//
// SetPSTXDelay returns the actual delay applied (calcc.c:1001-1021
// [v2.10.3.13] — the engine snaps to a fractional 20 ns delay step
// derived from the feedback sample rate).  GetPSDisp takes four sample
// arrays and four correction-curve arrays, then returns both counts and the
// phase reference.  App code must allocate the pinned maxima before calling.
//
// From TAPR WDSP 2.10 calcc.c [@b02d5bac]
// + Thetis cmaster.cs:143-147 [v2.10.3.13] (channel routing).
// ---------------------------------------------------------------------------

void SetPSRunCal(int channel, int run);
void SetPSMox(int channel, int mox);
void GetPSInfo(int channel, int* info);
void SetPSReset(int channel, int reset);
void SetPSMancal(int channel, int mancal);
void SetPSAutomode(int channel, int automode);
void SetPSTurnon(int channel, int turnon);
void SetPSControl(int channel, int reset, int mancal, int automode, int turnon);
void SetPSLoopDelay(int channel, double delay);
void SetPSMoxDelay(int channel, double delay);
double SetPSTXDelay(int channel, double delay);
void SetPSHWPeak(int channel, double peak);
void GetPSHWPeak(int channel, double* peak);
void GetPSMaxTX(int channel, double* maxtx);
void GetPSDisp(int channel, double* x, double* ym, double* yc, double* ys,
               double* xmCorrection, double* ymCorrection,
               double* xaCorrection, double* yaCorrection,
               int* sampleCount, int* correctionCount,
               double* phaseReferenceDegrees);
void SetPSFeedbackRate(int channel, int rate);

// WDSP 2.10 supersedes the historical PS2 implementation described below:
// these entry points queue work on CALCC's owned worker and use the version-2
// text correction format. Completion is read through ps3_abi.h generations.
// Historical wiring/attribution context retained:
// Save / restore the calcc correction tables to / from disk.  Both spawn a
// detached thread inside calcc.c (PSSaveCorrection / PSRestoreCorrection at
// calcc.c:567/600 [v2.10.3.13]) that writes / reads the binary `correctionsX`
// blob.  PSForm.cs btnPSSave_Click / btnPSRestore_Click wire `_txachannel`
// + the user-chosen filename through these.
//
// From Thetis wdsp/calcc.c:888 / 900 [v2.10.3.13].
void PSSaveCorr(int channel, char* filename);
void PSRestoreCorr(int channel, char* filename);

// Channel routing.  From Thetis cmaster.cs:143-147 [v2.10.3.13].  Comment in
// cmaster.cs:533-534: "txid = 0, all current models use Stream0 for RX
// feedback / Stream1 for TX feedback" — mi0bot HL2 fork unchanged.
void SetPSRxIdx(int id, int idx);
void SetPSTxIdx(int id, int idx);

// ---------------------------------------------------------------------------
// Analyzer + siphon API — WDSP spectrum/waterfall infrastructure
//
// Used by TxAnalyzer (NereusSDR src/core/TxAnalyzer.cpp) to drive the TX
// panadapter display from the pre-IQC siphon tap during MOX.  Mirrors
// Thetis's panadapter source-switch (console.cs:24399-24462 [v2.10.3.13]):
// MOX-on swaps the GetPixels source from RX disp → TX disp.
//
// From Thetis ChannelMaster/cmaster.cs:538-540 [v2.10.3.13]:
//   WDSP.TXASetSipMode(txch, 1);            // 1=>call the appropriate analyzer
//   WDSP.TXASetSipDisplay(txch, txinid);    // disp = txinid = tx stream
//
// Vendored sources: third_party/wdsp/src/analyzer.c, siphon.c, TXA.c [v2.10.3.13].
// ---------------------------------------------------------------------------

// analyzer.h:168 — XCreateAnalyzer (allocate analyzer instance for disp ID)
//   m_LO = max number of LO positions per subspan
//   m_stitch = max number of subspans
//   app_data_path = char* (not const) per WDSP signature
void XCreateAnalyzer(int disp, int* success, int m_size,
                     int m_LO, int m_stitch, char* app_data_path);

// analyzer.c:1425 — DestroyAnalyzer (free analyzer instance)
void DestroyAnalyzer(int disp);

// analyzer.c:1173 — SetAnalyzer (configure analyzer parameters)
//   typ=1: complex I/Q input; typ=0: real input
//   win_type=0..7: 0=rectangular, 1=Blackman-Harris 4-term, 4=Kaiser, etc.
int SetAnalyzer(int disp, int n_pixout, int n_fft, int typ,
                 int* flp, int sz, int bf_sz, int win_type, double pi,
                 int ovrlp, int clp, double fscLin, double fscHin,
                 int n_pix, int n_stch, int calset,
                 double fmin, double fmax, int max_w);

// analyzer.c:1505 — GetPixels (drain the next ready pixel frame)
//   pix: float[n_pix] output buffer (dOUTREAL is float per comm.h:126)
//   flag: out — 1 if frame written, 0 if no new frame ready
void GetPixels(int disp, int pixout, float* pix, int* flag);
// siphon.c:322, extra TX spectrum dispatch. Called on the transmit lane,
// after the extra analyzer exists and before it is destroyed.
void TXASetSipAllocDisps(int channel, int nAllocDisps, int* allocRun,
                         int* allocDisp);

// analyzer.c:1726 — Spectrum0 (push input samples; called from xsiphon mode 1)
//   Not invoked directly by TxAnalyzer — the siphon dispatcher calls it
//   from within fexchange0 when TXASetSipMode(ch, 1) has been set.
void Spectrum0(int run, int disp, int ss, int LO, double* pbuff);

// analyzer.c:1772 — SetDisplayDetectorMode (peak/avg/sample/min etc.)
void SetDisplayDetectorMode(int disp, int pixout, int mode);

// analyzer.c:1784 — SetDisplayAverageMode (avg type: TimeAvg / Log / Linear etc.)
void SetDisplayAverageMode(int disp, int pixout, int mode);

// analyzer.c:1816 — SetDisplayNumAverage (averaging window size)
void SetDisplayNumAverage(int disp, int pixout, int num);

// analyzer.c:1831 — SetDisplayAvBackmult (average back-multiplier)
void SetDisplayAvBackmult(int disp, int pixout, double mult);

// analyzer.c:1843 — SetDisplaySampleRate (input sample rate change)
void SetDisplaySampleRate(int disp, int rate);

// analyzer.c:1856 — SetDisplayNormOneHz (normalize trace to 1 Hz reference)
// Thetis specHPSDR.cs:288-294 [v2.10.3.13] gates this on DetTypePan in
// {2,3,4} via updateNormalizePan(); the WDSP call itself is unconditional.
void SetDisplayNormOneHz(int disp, int pixout, int norm);

// analyzer.c:1101 — ResetPixelBuffers (clear analyzer pixel buffers)
void ResetPixelBuffers(int disp);

// siphon.c:236 — TXASetSipMode (0 = buffer only, 1 = call analyzer/Spectrum0)
void TXASetSipMode(int channel, int mode);

// siphon.c:245 — TXASetSipDisplay (which analyzer disp ID to push to)
void TXASetSipDisplay(int channel, int disp);

// siphon.c:227 — TXASetSipPosition (where in TXA chain the siphon taps;
// default is the existing TXA.c:586 position, BEFORE xiqc — pre-PS
// correction = the clean intended signal Thetis displays)
void TXASetSipPosition(int channel, int pos);
// =====================================================================
// External Diversity (WDSP div.c, Warren Pratt NR0V).
// From Thetis Project Files/Source/Console/dsp.cs:609-619 [v2.10.3.15]
// P/Invoke declarations + wdsp/src/div.c:138-187 [v2.10.3.15] definitions.
//
// Keyed off pdiv[id] (MAX_EXT_DIVS=2) — create_divEXT() must run first.
// id here is the External Diversity id, NOT the RXA channel id used
// elsewhere in this header.  Caller is responsible for the lifetime.
// =====================================================================

// Allocate one of WDSP's two process-wide external-diversity slots.
// From Thetis ChannelMaster/sync.c:32-35 and wdsp/div.c:108 [v2.10.3.15] [@501e3f5].
void create_divEXT(int id, int run, int nr, int size);

// Release a slot allocated by create_divEXT.
// From Thetis ChannelMaster/sync.c:38-41 and wdsp/div.c:114 [v2.10.3.15] [@501e3f5].
void destroy_divEXT(int id);

// Combine nsamples complex samples from the configured inputs.
// From Thetis ChannelMaster/sync.c:45-51 and wdsp/div.c:126 [v2.10.3.15] [@501e3f5].
void xdivEXT(int id, int nsamples, double** in, double* out);

// 0 - does nothing; 1 - operates
// From Thetis wdsp/div.c:138 [v2.10.3.15].
void SetEXTDIVRun(int id, int run);

// Number of receivers being used for diversity.
// From Thetis wdsp/div.c:158 [v2.10.3.15].
void SetEXTDIVNr(int id, int nr);

// Number of which receiver to output. If output == nr, mixing occurs.
// From Thetis wdsp/div.c:169 [v2.10.3.15].
void SetEXTDIVOutput(int id, int output);

// I and Q "rotate" multipliers for each receiver. Can be set to
// 1.0 / 0.0 for the "reference receiver".
// From Thetis wdsp/div.c:180 [v2.10.3.15].
void SetEXTDIVRotate(int id, int nr, double* Irotate, double* Qrotate);

// TAPR WDSP 2.2.0 div.c:283 and anull.h:91-108 [@92e842f].
void SetEXTDIVAutoNull(int id, int anull_id);
void create_anullEXT(int id, int run, int nr, int ref, int rate);
void destroy_anullEXT(int id);
void flush_anullEXT(int id);
void SetEXTANULLRun(int id, int run);
void SetEXTANULLPassband(int id, double f_low, double f_high);
void SetEXTANULLShift(int id, double fshift);
void GetEXTANULLInfo(int id, double* info);

} // extern "C"

#endif // HAVE_WDSP

// ---------------------------------------------------------------------------
// TXA meter type integer constants
//
// These mirror the txaMeterType enum from Thetis wdsp/TXA.h:49-69 [v2.10.3.13].
// Only defined when HAVE_WDSP is NOT set (i.e. in stub/test builds that do not
// include the full WDSP headers). When HAVE_WDSP is defined, TxChannel.cpp
// includes third_party/wdsp/src/TXA.h directly, which provides the real
// txaMeterType C enum — these constexpr ints would conflict with those names.
//
// Sourced from Thetis wdsp/TXA.h:49-69 [v2.10.3.13] — txaMeterType enum:
//   TXA_MIC_PK  = 0,  TXA_MIC_AV  = 1,  TXA_EQ_PK   = 2,  TXA_EQ_AV   = 3,
//   TXA_LVLR_PK = 4,  TXA_LVLR_AV = 5,  TXA_LVLR_GAIN = 6,
//   TXA_CFC_PK  = 7,  TXA_CFC_AV  = 8,  TXA_CFC_GAIN = 9,
//   TXA_COMP_PK = 10, TXA_COMP_AV = 11,
//   TXA_ALC_PK  = 12, TXA_ALC_AV  = 13, TXA_ALC_GAIN = 14,
//   TXA_OUT_PK  = 15, TXA_OUT_AV  = 16, TXA_METERTYPE_LAST = 17
//
// Active in 3M-1b (getTxMicMeter / getAlcMeter in TxChannel.cpp):
//   TXA_MIC_PK, TXA_ALC_PK
// Deferred to 3M-3a (stub getters returning 0.0f):
//   TXA_EQ_PK, TXA_LVLR_PK, TXA_CFC_PK, TXA_COMP_PK
// ---------------------------------------------------------------------------

#ifndef HAVE_WDSP

// From Thetis wdsp/TXA.h:51 [v2.10.3.13] — txaMeterType::TXA_MIC_PK
static constexpr int TXA_MIC_PK   =  0;
// From Thetis wdsp/TXA.h:52 [v2.10.3.13] — txaMeterType::TXA_MIC_AV
static constexpr int TXA_MIC_AV   =  1;
// From Thetis wdsp/TXA.h:53 [v2.10.3.13] — txaMeterType::TXA_EQ_PK  (deferred 3M-3a)
static constexpr int TXA_EQ_PK    =  2;
// From Thetis wdsp/TXA.h:54 [v2.10.3.13] — txaMeterType::TXA_EQ_AV
static constexpr int TXA_EQ_AV    =  3;
// From Thetis wdsp/TXA.h:55 [v2.10.3.13] — txaMeterType::TXA_LVLR_PK  (deferred 3M-3a)
static constexpr int TXA_LVLR_PK  =  4;
// From Thetis wdsp/TXA.h:56 [v2.10.3.13] — txaMeterType::TXA_LVLR_AV
static constexpr int TXA_LVLR_AV  =  5;
// From Thetis wdsp/TXA.h:57 [v2.10.3.13] — txaMeterType::TXA_LVLR_GAIN
static constexpr int TXA_LVLR_GAIN =  6;
// From Thetis wdsp/TXA.h:58 [v2.10.3.13] — txaMeterType::TXA_CFC_PK  (deferred 3M-3a)
static constexpr int TXA_CFC_PK   =  7;
// From Thetis wdsp/TXA.h:59 [v2.10.3.13] — txaMeterType::TXA_CFC_AV
static constexpr int TXA_CFC_AV   =  8;
// From Thetis wdsp/TXA.h:60 [v2.10.3.13] — txaMeterType::TXA_CFC_GAIN
static constexpr int TXA_CFC_GAIN  =  9;
// From Thetis wdsp/TXA.h:61 [v2.10.3.13] — txaMeterType::TXA_COMP_PK  (deferred 3M-3a)
static constexpr int TXA_COMP_PK  = 10;
// From Thetis wdsp/TXA.h:62 [v2.10.3.13] — txaMeterType::TXA_COMP_AV
static constexpr int TXA_COMP_AV  = 11;
// From Thetis wdsp/TXA.h:63 [v2.10.3.13] — txaMeterType::TXA_ALC_PK
static constexpr int TXA_ALC_PK   = 12;
// From Thetis wdsp/TXA.h:64 [v2.10.3.13] — txaMeterType::TXA_ALC_AV
static constexpr int TXA_ALC_AV   = 13;
// From Thetis wdsp/TXA.h:65 [v2.10.3.13] — txaMeterType::TXA_ALC_GAIN
static constexpr int TXA_ALC_GAIN  = 14;
// From Thetis wdsp/TXA.h:66 [v2.10.3.13] — txaMeterType::TXA_OUT_PK
static constexpr int TXA_OUT_PK   = 15;
// From Thetis wdsp/TXA.h:67 [v2.10.3.13] — txaMeterType::TXA_OUT_AV
static constexpr int TXA_OUT_AV   = 16;

#endif // !HAVE_WDSP
