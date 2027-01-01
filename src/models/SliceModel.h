#pragma once

// =================================================================
// src/models/SliceModel.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/console.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/radio.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/setup.designer.cs (upstream has no top-of-file header — project-level LICENSE applies)
//   Project Files/Source/Console/console.designer.cs (upstream has no top-of-file header — project-level LICENSE applies)
//   Project Files/Source/Console/TuneStep.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - mondrianLite; lastDigitalVoiceGrid and digitalVoiceNotice
//                go to remote apps (R-DV-10, R-DV-17). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-31 - digitalVoiceNotice (R-DV-10). J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-12-25 - The automatic notch's Taps, Delay, Gain, Leak and Position
//                (issue 785). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-12-23 - apfType, apfBandwidthHz, apfGain, last on the wire. Simo
//                 (IU3QEZ), AI-assisted via Anthropic Claude Code.
//   2026-12-23 - rxPluginStateKey: a plugin's state is no longer saved under
//                 a Slice key. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): transverterSlot and
//               receiveConflictJson go over the link, and a frequency entered
//               in a remote window picks a transverter. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): transverterSlot, the band and
//                the highest frequency of a slice on a transverter. J.J.
//                Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - rxJackSku is public, for the flag's "Not receiving" line.
//                 J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - rxJackNamed, a receive antenna's jack by its name. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): receiveConflict, why a slice
//                does not hear its own jack. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): each slice has its own receive
//                jack (rxJack, setRxJack), remembered per band. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-12 - Track the pending WDSP gain source.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Track a Max Gain edit awaiting its threshold.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Honor a repeated AGC-T request after a gain write.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Keep the receiver memory distinct from the hardware band.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-11-14 - Receive leveler: RX Leveler settings per receiver (Brian
//              Sutton, W4KZO, AI-assisted via xAI Grok); pause hold
//              replaced by maximum cut, Auto preset defaults, and the live
//              rxLevelerGainDb reading. The
//              settings' properties moved to the end of the list so every
//              earlier property keeps its wire ordinal.
//              NereusSDR-original. J.J. Boyd (KG4VCF), AI-assisted via
//              Anthropic Claude Code.
// 2026-11-06 - copyReceiverSettingsFrom, copyFilterMemoryFrom,
//              setDspModeForNewReceiver and loadAudioRoutingFromSettings: a
//              new receiver is a copy of the slice the operator is on, not of
//              what its letter held. NereusSDR-original. J.J. Boyd (KG4VCF),
//              AI-assisted via Anthropic Claude.
// 2026-11-05 - A newly added receiver starts with RIT and XIT off, on a
//              letter used before too; a restored receiver keeps its own.
//              NereusSDR-original. J.J. Boyd (KG4VCF), AI-assisted via
//              Anthropic Claude.
// 2026-10-29 - Allow receiver preferences to restore without replacing a
//              new slice's frequency, mode, filter or DDC sample rate.
//              NereusSDR-original. J.J. Boyd (KG4VCF), AI-assisted via
//              OpenAI Codex.
// 2026-10-28 - copyNoiseReductionFrom: a new slice takes the open
//              slice's noise-reduction setup, including NNR suppression.
//              NereusSDR-original. J.J. Boyd (KG4VCF), AI-assisted via
//              xAI Grok.
// 2026-10-26: CW transmit, recenterCwFilterOnPitch (a CW filter recentered on
//              the new pitch keeping its width) replaces shiftCwFilterForPitch
//              (R-CW-28, D8). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-26: CW transmit, cwShiftHz and passbandOriginHz; the CW term in
//              demodulatedRxFrequency (R-CW-23, R-CW-24); shiftCwFilterForPitch
//              and recenterStoredCwFilters for a pitch change (R-CW-28); the
//              stale Longpath CW pitch entry below is marked (R-CW-52).
//              J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-24 - applyFilterRequest, setFilter's body, so shiftFilter re-sends
//              the stored pair when its constrain changed the request and
//              the stored pair did not move. J.J. Boyd (KG4VCF), with
//              AI-assisted transformation via Claude Code.
// 2026-10-24 - constrainFilter's comment: the RADE modes take the sideband
//              rule when the limit is on, NereusSDR's own extension (Thetis
//              has no RADE). J.J. Boyd (KG4VCF), with AI-assisted
//              transformation via Claude Code.
// 2026-10-22 - m_rfGain comment: -20..120, the AGC-T range. After Longpath
//              f1d0c181 (Martin Fischer, OE5SOS). J.J. Boyd (KG4VCF), with
//              AI-assisted transformation via Claude Code.
// 2026-10-22 - applyMinimumFilterWidth (Thetis console.cs:7544-7567
//              [v2.10.3.15]), filterForRequest for the CAT and Rigctl
//              replies, and a filterChanged resync when a request was
//              constrained; Longpath credited by cite and banner. J.J. Boyd
//              (KG4VCF), with AI-assisted transformation via Claude Code.
// 2026-10-22 - constrainFilter, shiftFilter, kMaxFilterShiftHz,
//              kMaxFilterWidthHz and limitFiltersToSidebands, ported from
//              Thetis console.cs ConstrainFilter [v2.10.3.15] by J.J. Boyd
//              (KG4VCF), with AI-assisted transformation via Claude Code.
// 2026-10-22 - rxAntennaLabelFor, the receive-label rule of
//              refreshAntennasFromAlex on its own. J.J. Boyd (KG4VCF),
//              AI-assisted via Anthropic Claude Code.
// 2026-10-22 - meterReadingNs, when the Core measured the RX meter readings,
//              declared last (rxMeterStampsVersion 1). J.J. Boyd (KG4VCF),
//              AI-assisted via Anthropic Claude Code.
// 2026-10-14 - Capture per-band persistence values before deferred saves.
//              J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-14 - FM squelch threshold default is Thetis's 0 (console.cs:171
//              [v2.10.3.15]). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//              Claude Code.
// 2026-10-04 - Track mode/filter commits for surviving notification continuations.
//              J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-09-30: radeReason, why a RADE slice has no working decoder, in
//               plain words, declared last. J.J. Boyd (KG4VCF), AI-assisted
//               via Anthropic Claude Code.
//   2026-09-30: applyRadeModeChange, the RADE decoder start and stop that
//               setDspMode and restoreFromSettings (a band change, a
//               restored slice) both run. J.J. Boyd (KG4VCF), AI-assisted
//               via Anthropic Claude Code.
//   2026-09-29: radeSynced and radeFreqOffsetHz, the RADE decoder's sync and
//               frequency offset as the VFO flag shows them, declared last.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-28: diversityPattern, the Diversity dialog's sensitivity
//               pattern as the Core sends it (core/DiversityPattern),
//               declared last. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-09-27: Match NR2/NR4 controls and defaults to Thetis v2.10.3.15.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//               (R-IOS-06, R-IOS-27).
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//                 Structural pattern follows AetherSDR (ten9876/AetherSDR,
//                 GPLv3).
//   2026-09-22 — Name the general receive bounds for Core layout validation,
//                 by J.J. Boyd (KG4VCF), with OpenAI Codex assistance.
//   2026-09-23 : R-R3-40 runtime NNR limit (nnrLimit, nnrRetryRequested),
//                 by J.J. Boyd (KG4VCF), with Anthropic Claude Code
//                 assistance.
//   2026-09-23 : R-R3-44 setVaxChannelStore(): in a remote window a
//                 slice's VAX channel is this computer's, never the Core's
//                 Slice<N>/VaxChannel. By J.J. Boyd (KG4VCF), with
//                 Anthropic Claude Code assistance.
//   2026-09-23 : R-R3-45 outputRoute: each receiver plays on the speakers
//                 or the headphones, persisted as Slice<N>/OutputRoute
//                 (VAX design 6.2). By J.J. Boyd (KG4VCF), with Anthropic
//                 Claude Code assistance.
//   2026-09-23 : R-R3-45 Task 2 setOutputRoutePersisted(): a remote
//                 window's slice leaves its route to the Core. By J.J. Boyd
//                 (KG4VCF), with Anthropic Claude Code assistance.
//   2026-09-24 : R-IOS-01 activeWriteReason(): the refusal of a client's
//                 write to `active`, in plain operator words. By J.J. Boyd
//                 (KG4VCF), with Anthropic Claude Code assistance.
//   2026-09-26 : R-R3-13 / R-R3-49 (remote-window parity Task 15): the
//                 Core's ADC and AGC readings (adcPeakDbfs, adcAverageDbfs,
//                 agcGainDb, agcPeakDb, agcAverageDb), outbound under
//                 meterReadingsVersion 1. By J.J. Boyd (KG4VCF), with
//                 Anthropic Claude Code assistance.
//   2026-09-26 : R-R3-49 (remote-window parity Task 16): minNotchWidthHz,
//                 the Core's channel's minimum notch width, outbound under
//                 dspInfoVersion 1. By J.J. Boyd (KG4VCF), with Anthropic
//                 Claude Code assistance.
//   2026-09-26  J.J. Boyd / KG4VCF  iPhone app plan Task 77 (R-IOS-02,
//                                    R-IOS-03, R-IOS-13): txSliceMarked and
//                                    setTxMarkAllowed (ruling 5.4a). AI-
//                                    assisted via Anthropic Claude Code.
//   2026-09-27  J.J. Boyd / KG4VCF  NR1's defaults are Thetis's NR
//                                    spinbox defaults as its Setup applies
//                                    them (gain 100e-6, leak 100e-3), read
//                                    from ControlRanges.h (R-IOS-06,
//                                    R-IOS-27). AI-assisted via Anthropic
//                                    Claude Code. MNR's defaults read from
//                                    there too, and NR2, NR3, NR4 and
//                                    DFNR's (values unchanged).
//   2026-09-27 - R-R3-49: savedSampleRateHz, the rate saved for a band,
//                read at connect. NereusSDR-original. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-11-05 - One sample rate per receiver on every band, so a band
//                change leaves the rate alone (JJ's ruling). A new slice with
//                a receiver of its own opens at the rate of the slice it was
//                seeded from; a device's slice made again and a slice leaving
//                a shared receiver keep theirs; a radio-wide change saves on
//                each slice. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-11-05 - One tune step per slice on every band, saved at
//                Slice<N>/StepHz (JJ's ruling); a band change leaves it alone.
//                Settings from before this supply the step of the band the
//                slice was last on. NereusSDR-original. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-09-28 - Slice control and shared listening plan Task 5: a remote
//                window's read-only listener mark (isReadOnlyListener), set
//                by SliceAccessMirror; a setter that would send a change
//                holds it back with the Core's listener words instead.
//                NereusSDR-original. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-09-23: Replaced the STEP stub ladder with a port of Thetis
//                 tune_step_list (TuneStep pairs) and ChangeTuneStepUp/Down
//                 by J.J. Boyd (KG4VCF), with AI-assisted transformation via
//                 Anthropic Claude Code.
//   2026-11-05 - savedBandSpot, for the band stack.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Receive plugin (FX) state: rxPluginId, rxPluginOn,
//                 rxPluginState (saved as RxPluginId, RxPluginOn,
//                 RxPluginState) and the runtime rxPluginStatus, kept out
//                 of the mirror until phase 2 (receive plugins plan Task 7).
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic Claude
//                 Code.
//   2026-12-20 - rxPluginStatus Loading. Brian Sutton (W4KZO),
//                 AI-assisted via Anthropic Claude Code.
// =================================================================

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

//
// Upstream source 'Project Files/Source/Console/setup.designer.cs' has no top-of-file GPL header —
// project-level Thetis LICENSE applies.

// --- From TuneStep.cs ---
//=================================================================
// TuneStep.cs
//=================================================================
// PowerSDR is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2011  FlexRadio Systems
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
// You may contact us via email at: gpl@flexradio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    4616 W. Howard Lane  Suite 1-150
//    Austin, TX 78728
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

// --- From SliceModel.h (Longpath) ---
// The constrainFilter declaration, kMaxFilterShiftHz, kMaxFilterWidthHz
// and the limitFiltersToSidebands pair follow Longpath
// src/models/SliceModel.h:492-552 [@383f058] (commit 6a5df5f1). Longpath's
// banner for that file, byte for byte:
// =================================================================
// src/models/SliceModel.h  (Longpath)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/console.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/radio.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/setup.designer.cs (upstream has no top-of-file header — project-level LICENSE applies)
//
// =================================================================
// Modification history (Longpath):
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//                 Structural pattern follows AetherSDR (ten9876/AetherSDR,
//                 GPLv3).
//   2026-09-27 -- CW pitch range constants + follow API (Martin Fischer,
//                 OE5SOS, AI-assisted via Anthropic Claude; Thetis
//                 v2.10.3.15-5-g852bf0e setup.designer.cs udDSPCWPitch /
//                 console.cs CWPitch setter).
//                 [Correction 2026-10-26, R-CW-52: NereusSDR trunk never
//                 carried this Longpath code; the entry describes Longpath
//                 only. Trunk's pitch constants are in core/CwTypes.h and
//                 its pitch follow (recenterCwFilterOnPitch,
//                 recenterStoredCwFilters) is its own.]
//   2026-09-28 -- presetNamesForMode (Thetis InitFilterPresets names),
//                 commonPresetsForMode removed (no caller). Martin
//                 Fischer (OE5SOS), AI-assisted via Anthropic Claude.
// =================================================================

#include "core/NereusCoreExport.h"
#include "Band.h"
#include "core/ControlRanges.h"
#include "core/NbFamily.h"
#include "core/RxJack.h"
#include "models/FirstReceiverArbiter.h"
#include "core/SampleRateCatalog.h"
#include "core/WdspTypes.h"
#include "core/dsp/NnrSettings.h"
#include "core/dsp/RxLeveler.h"

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QPair>
#include <QTimer>
#include <QString>
#include <QVariant>

#include <atomic>
#include <functional>
#include <limits>
#include <optional>
#include <utility>

namespace NereusSDR {

// Forward declaration — full type used only in refreshAntennasFromAlex()
// which takes a const-ref. The full header is included in SliceModel.cpp.
class AlexController;
struct SkuUiProfile;  // issue #257 — passed to refreshAntennasFromAlex so the
                      // RX-only label slot (rxOnly != 0) wins over the main
                      // ANT* label on Mk II BPF / EXT* path reads.

// From Thetis TuneStep.cs:44-68 [v2.10.3.15]: class TuneStep pairs a step in
// Hz (StepHz) with its display name (Name). Ported as a plain aggregate.
struct TuneStep {
    int stepHz;
    const char* name;
};

// A list of available tuning steps  [original inline comment from console.cs:11270]
// From Thetis console.cs:1953-1982 [v2.10.3.15]: tune_step_list, 26 entries
// in ascending order. Values, names, order and the index comments are verbatim.
inline constexpr TuneStep kTuneStepList[] = {
    {1, "1Hz"},//0
    {2, "2Hz"},//1
    {10, "10Hz"},//2
    {25, "25Hz"},//3
    {50, "50Hz"},//4
    {100, "100Hz"},//5
    {250, "250Hz"},//6
    {500, "500Hz"},//7
    {1000, "1kHz"},//8
    {2000, "2kHz"},//9
    {2500, "2.5kHz"},//10
    {5000, "5kHz"},//11
    {6250, "6.25kHz"},//12
    {9000, "9kHz"},//13
    {10000, "10kHz"},//14
    {12500, "12.5kHz"},//15
    {15000, "15kHz"},//16
    {20000, "20kHz"},//17
    {25000, "25kHz"},//18
    {30000, "30kHz"},//19
    {50000, "50kHz"},//20
    {100000, "100kHz"},//21
    {250000, "250kHz"},//22
    {500000, "500kHz"},//23
    {1000000, "1MHz"},//24
    {10000000, "10MHz"}//25
};  // initialize wheel tuning list array

inline constexpr int kTuneStepListSize =
    static_cast<int>(sizeof(kTuneStepList) / sizeof(kTuneStepList[0]));

// Index of the kTuneStepList entry whose stepHz equals hz, or -1 when hz is
// not on the list. Mirrors the -1-on-miss contract of Thetis TuneStepLookup
// (console.cs:11303-11312 [v2.10.3.15]), which keys on the Name string; this
// keys on Hz because NereusSDR persists the step in Hz, not as an index.
constexpr int tuneStepIndexForHz(int hz)
{
    for (int i = 0; i < kTuneStepListSize; ++i) {
        if (kTuneStepList[i].stepHz == hz) {
            return i;
        }
    }
    return -1;
}

// Represents a single receiver slice.
// In NereusSDR, slices are a client-side abstraction — the radio has
// no concept of slices. Each slice owns a WDSP channel for independent
// DSP processing.
//
// The slice is the single source of truth for VFO state (frequency,
// mode, filter, AGC, gains, antenna). Changes propagate to WDSP and
// the radio via signals wired in RadioModel.
//
// From AetherSDR SliceModel pattern: Q_PROPERTY + signals for each state.
class NEREUS_CORE_EXPORT SliceModel : public QObject {
    Q_OBJECT

public:
    // R-R3-45 (VAX design 6.2): the output this receiver plays on. A
    // receiver plays on exactly one of them; the VAX tap is separate.
    enum class OutputRoute : int { Speakers = 0, Headphones = 1 };
    Q_ENUM(OutputRoute)

private:
    Q_PROPERTY(NereusSDR::SliceModel::OutputRoute outputRoute READ outputRoute
               WRITE setOutputRoute NOTIFY outputRouteChanged)

    Q_PROPERTY(double     frequency    READ frequency    WRITE setFrequency    NOTIFY frequencyChanged)
    Q_PROPERTY(NereusSDR::DSPMode dspMode READ dspMode   WRITE setDspMode      NOTIFY dspModeChanged)
    Q_PROPERTY(int        filterLow    READ filterLow    WRITE setFilterLow    NOTIFY filterChanged)
    Q_PROPERTY(int        filterHigh   READ filterHigh   WRITE setFilterHigh   NOTIFY filterChanged)
    Q_PROPERTY(NereusSDR::AGCMode agcMode READ agcMode   WRITE setAgcMode      NOTIFY agcModeChanged)
    Q_PROPERTY(int        stepHz       READ stepHz       WRITE setStepHz       NOTIFY stepHzChanged)
    Q_PROPERTY(int        afGain       READ afGain       WRITE setAfGain       NOTIFY afGainChanged)
    Q_PROPERTY(int        rfGain       READ rfGain       WRITE setRfGain       NOTIFY rfGainChanged)
    Q_PROPERTY(QString    rxAntenna    READ rxAntenna    WRITE setRxAntenna    NOTIFY rxAntennaChanged)
    Q_PROPERTY(QString    txAntenna    READ txAntenna    WRITE setTxAntenna    NOTIFY txAntennaChanged)
    Q_PROPERTY(bool       active       READ isActive     NOTIFY activeChanged)
    // iPhone app plan Task 77 (ruling 5.4a): what the link sends as
    // txSlice, the transmit slice only while its owner holds transmit.
    Q_PROPERTY(bool       txSlice      READ txSliceMarked NOTIFY txSliceChanged)

    // ── Remote Daemon R2 Task 6: mirrorable slice identity + band ───────────
    // sliceIndex is the slice's stable id, assigned once by RadioModel::
    // addSlice() and never renumbered by removeSlice() (RadioModel.cpp
    // addSlice() / removeSlice() / sliceById()). It diverges from list
    // position the moment a slice is removed from the middle of the list,
    // which is exactly why StateMirror (Task 7) must key mirrored slices by
    // this id and never by list position.
    //
    // MirrorPolicy requirement for Task 7: register sliceIndex as
    // CONSTANT-snapshot. It carries no NOTIFY signal (the id never changes
    // after construction), so a mirror strategy that only enumerates
    // NOTIFY-bearing properties would silently skip it, and the remote GUI
    // would never learn which slice it is looking at.
    Q_PROPERTY(int sliceIndex READ sliceIndex CONSTANT)

    // Current ham/SWL band, derived from m_currentBand and kept current by
    // setFrequency's Band::bandFromFrequency() boundary check
    // (SliceModel.cpp:211-214). Lets a remote GUI render per-band state
    // without recomputing the band itself from frequency.
    //
    // MirrorPolicy requirement for Task 7: register band as Outbound
    // (daemon to GUI only). The GUI never sets a slice's band directly; it
    // only ever changes as a side effect of tuning frequency.
    Q_PROPERTY(NereusSDR::Band band READ band NOTIFY bandChanged)

    // ── Remote Daemon R2 Task 12: per-slice S-meter readings ────────────────
    // Written by SliceMeterPump (src/core/meters/), a core-side QTimer that
    // replaces the GUI-only MeterPoller::pollSliceSMeters() so a headless
    // nereusd can produce this reading too. No WRITE clause on purpose: the
    // pump is the sole local writer (via the plain setSignalStrengthDbm()
    // method below, the same no-Q_PROPERTY-accessor pattern isActive()/
    // setActive() and isTxSlice()/setTxSlice() already use), matching
    // MeterPoller.cpp's own -140.0 "no reading yet" fallback convention.
    //
    // MirrorPolicy requirement: register as Outbound. The daemon produces
    // the value; a remote client never writes it back. On a Role::Remote
    // model, this property is instead written from the mirror's inbound
    // path via applyMirroredValue() below -- the only one of that method's
    // cases that actually accepts a value rather than refusing it.
    Q_PROPERTY(double signalStrengthDbm READ signalStrengthDbm
               NOTIFY signalStrengthDbmChanged)
    // The selected reading above retains the local analog S-meter's chosen
    // source.  These two station-calibrated source readings are independent
    // of that GUI selection so a remote client can render its own selected
    // S-meter mode without asking its local model to read WDSP.
    Q_PROPERTY(double signalPeakDbm READ signalPeakDbm
               NOTIFY signalPeakDbmChanged)
    Q_PROPERTY(double signalAverageDbm READ signalAverageDbm
               NOTIFY signalAverageDbmChanged)

    // R-R3-15: the station-owned tracker used by Auto AGC-T. This is
    // independent of the display/Clarity floor and is outbound telemetry.
    Q_PROPERTY(double stationAutoAgcNoiseFloorDbm READ stationAutoAgcNoiseFloorDbm
               NOTIFY stationAutoAgcNoiseFloorChanged)
    Q_PROPERTY(bool stationAutoAgcNoiseFloorValid READ stationAutoAgcNoiseFloorValid
               NOTIFY stationAutoAgcNoiseFloorChanged)
    Q_PROPERTY(quint64 stationAutoAgcNoiseFloorGeneration READ stationAutoAgcNoiseFloorGeneration
               NOTIFY stationAutoAgcNoiseFloorChanged)

    // ── Phase 3F Sub-Epic A: multi-panadapter / multi-slice identity ────────────
    // Phase 3F: per-slice letter identifier A-E. Drives badge color via VfoWidget::sliceColor().
    // Read-only: derived from sliceIndex, so there is nothing to write and
    // nothing that can change independently of the slice's identity.
    Q_PROPERTY(QChar sliceLetter READ sliceLetter CONSTANT)
    // Phase 3F: which Alex chain (ADC) hosts this slice's DDC. 0 or 1 on 2-ADC boards, always 0 on 1-ADC.
    Q_PROPERTY(int chainIndex READ chainIndex WRITE setChainIndex NOTIFY chainIndexChanged)
    // Phase 3F: codec-assigned DDC index. -1 = unassigned. Read-only from operator perspective.
    Q_PROPERTY(int ddcIndex READ ddcIndex WRITE setDdcIndex NOTIFY ddcIndexChanged)

    // Phase 3F Sub-Epic I: which DDC stream hosts this slice. Many slices
    // may share one stream when their frequencies fall inside its window
    // (ChannelMaster cmaster.h:75-82 [v2.10.3.15], where one `_rcvr` drives
    // N sub-receiver channels off one I/Q input). -1 = unbound, feeds nothing.
    //
    // Distinct from ddcIndex, which is the hardware DDC number the codec
    // picked for this stream. streamIndex is the logical index shared by
    // ReceiverManager, FFTEngine, and the FFTRouter topology.
    Q_PROPERTY(int streamIndex READ streamIndex WRITE setStreamIndex
               NOTIFY streamIndexChanged)
    Q_PROPERTY(bool streamCtunPinned READ streamCtunPinned
               NOTIFY streamCtunPinnedChanged)
    Q_PROPERTY(quint64 streamEpoch READ streamEpoch NOTIFY streamEpochChanged)

    // Phase 3F Sub-Epic I: this slice's offset from its stream's centre,
    // pushed into WDSP via RxChannel::setShiftFrequency (the Thetis RXOsc
    // port, radio.cs:1409-1420 [v2.10.3.15]). Zero when the slice sits on
    // the DDC centre. Always within +-sampleRate/2 by construction; the
    // allocator never produces an out-of-window offset.
    Q_PROPERTY(double shiftOffsetHz READ shiftOffsetHz WRITE setShiftOffsetHz
               NOTIFY shiftOffsetHzChanged)

    // Phase 3F: owning pan id ("pan-N"). Authoritative slice-to-pan binding.
    Q_PROPERTY(QString panKey READ panKey WRITE setPanKey NOTIFY panKeyChanged)
    // Phase 3F Sub-Epic I closeout, defect G2: the RESOLVED sample rate of the
    // DDC stream currently hosting this slice. NOT a private per-slice width
    // and NOT a request.
    //
    // The rate is a property of the stream (it IS the window width the DDC
    // delivers), and slices bind to streams many-to-one, so co-hosted slices
    // necessarily share it. RadioModel owns the value and mirrors it here from
    // two places: setStreamSampleRate pushes a change to every slice on the
    // stream, and bindSliceToStream re-mirrors a slice that migrates so it
    // stops reporting the width it just left.
    //
    // Read it to display the rate (the VFO flag's rate menu checks against
    // it). To CHANGE it, call RadioModel::requestSliceSampleRate, which routes
    // to the stream. Writing the property directly moves the display only, and
    // the next bind or rate change overwrites it.
    //
    // Default = SampleRateCatalog::kDefaultSampleRate (192 kHz). Persisted once
    // per slice, for every band (savedSampleRateHz); RadioModel puts the saved
    // rate on the slice's stream at connect and when the slice is restored.
    Q_PROPERTY(int sampleRateHz READ sampleRateHz WRITE setSampleRateHz NOTIFY sampleRateHzChanged)
    // Phase 3F: diversity mode flag. Slice-A-only, gated on BoardCapabilities.hasDiversityReceiver.
    // When true, DDC migration to DDC0+DDC1 sync pair handled by codec on next applyDdcAssignment.
    Q_PROPERTY(bool diversityEnabled READ diversityEnabled WRITE setDiversityEnabled NOTIFY diversityEnabledChanged)
    // Phase 3F Sub-Epic G Task 2: per-band diversity controls. Persisted via
    // saveToSettings/restoreFromSettings under Slice<N>/Band<key>/Diversity*.
    //   phaseDeg          0..360 (default 0)
    //   gainDb           -20..+20 (default 0)
    //   fineNullEnabled  bool (default false)
    // The 8-memory slots (T3) + direction-finding fields (T11) land in those
    // tasks. The DSP path publishes these rotations through WdspEngine's
    // process-wide external-diversity slot.
    Q_PROPERTY(double diversityPhaseDeg READ diversityPhaseDeg WRITE setDiversityPhaseDeg NOTIFY diversityPhaseDegChanged)
    Q_PROPERTY(double diversityGainDb READ diversityGainDb WRITE setDiversityGainDb NOTIFY diversityGainDbChanged)
    Q_PROPERTY(bool diversityFineNullEnabled READ diversityFineNullEnabled WRITE setDiversityFineNullEnabled NOTIFY diversityFineNullEnabledChanged)
    // Phase 3F: derived from pan zoom state. When true, this slice's pan is zoomed beyond DDC bandwidth
    // and needs wideband wing data. Triggers Alex BPF bypass on this slice's chain.
    Q_PROPERTY(bool widebandExtensionRequested READ widebandExtensionRequested WRITE setWidebandExtensionRequested NOTIFY widebandExtensionRequestedChanged)
    // Phase 3F: true when this slice's DDC is reclaimed by PureSignal during MOX.
    // Driven by PureSignal coordinator + MoxController. UI greys the pan + shows "PS HOLD" pill.
    Q_PROPERTY(bool psPaused READ psPaused WRITE setPsPaused NOTIFY psPausedChanged)

    // ── Phase 3G-10 Stage 1 stubs (DSP state, Stage 2 wires to RxChannel) ──
    Q_PROPERTY(bool   locked          READ locked          WRITE setLocked          NOTIFY lockedChanged)
    Q_PROPERTY(bool   muted           READ muted           WRITE setMuted           NOTIFY mutedChanged)
    Q_PROPERTY(double audioPan        READ audioPan        WRITE setAudioPan        NOTIFY audioPanChanged)
    Q_PROPERTY(bool   ssqlEnabled     READ ssqlEnabled     WRITE setSsqlEnabled     NOTIFY ssqlEnabledChanged)
    Q_PROPERTY(double ssqlThresh      READ ssqlThresh      WRITE setSsqlThresh      NOTIFY ssqlThreshChanged)
    Q_PROPERTY(bool   amsqEnabled     READ amsqEnabled     WRITE setAmsqEnabled     NOTIFY amsqEnabledChanged)
    Q_PROPERTY(double amsqThresh      READ amsqThresh      WRITE setAmsqThresh      NOTIFY amsqThreshChanged)
    Q_PROPERTY(bool   fmsqEnabled     READ fmsqEnabled     WRITE setFmsqEnabled     NOTIFY fmsqEnabledChanged)
    Q_PROPERTY(double fmsqThresh      READ fmsqThresh      WRITE setFmsqThresh      NOTIFY fmsqThreshChanged)
    Q_PROPERTY(int    agcThreshold    READ agcThreshold    WRITE setAgcThreshold    NOTIFY agcThresholdChanged)
    Q_PROPERTY(int    agcHang         READ agcHang         WRITE setAgcHang         NOTIFY agcHangChanged)
    Q_PROPERTY(int    agcSlope        READ agcSlope        WRITE setAgcSlope        NOTIFY agcSlopeChanged)
    Q_PROPERTY(int    agcAttack       READ agcAttack       WRITE setAgcAttack       NOTIFY agcAttackChanged)
    Q_PROPERTY(int    agcDecay        READ agcDecay        WRITE setAgcDecay        NOTIFY agcDecayChanged)
    Q_PROPERTY(bool   autoAgcEnabled  READ autoAgcEnabled  WRITE setAutoAgcEnabled  NOTIFY autoAgcEnabledChanged)
    Q_PROPERTY(double autoAgcOffset   READ autoAgcOffset   WRITE setAutoAgcOffset   NOTIFY autoAgcOffsetChanged)
    Q_PROPERTY(int    agcFixedGain    READ agcFixedGain    WRITE setAgcFixedGain    NOTIFY agcFixedGainChanged)
    Q_PROPERTY(int    agcHangThreshold READ agcHangThreshold WRITE setAgcHangThreshold NOTIFY agcHangThresholdChanged)
    Q_PROPERTY(int    agcMaxGain      READ agcMaxGain      WRITE setAgcMaxGain      NOTIFY agcMaxGainChanged)
    Q_PROPERTY(bool   ritEnabled      READ ritEnabled      WRITE setRitEnabled      NOTIFY ritEnabledChanged)
    Q_PROPERTY(int    ritHz           READ ritHz           WRITE setRitHz           NOTIFY ritHzChanged)
    Q_PROPERTY(bool   xitEnabled      READ xitEnabled      WRITE setXitEnabled      NOTIFY xitEnabledChanged)
    Q_PROPERTY(int    xitHz           READ xitHz           WRITE setXitHz           NOTIFY xitHzChanged)
    // From phase3g-rx-experience-epic-design.md §sub-epic B — tri-state cycle.
    Q_PROPERTY(NereusSDR::NbMode nbMode READ nbMode WRITE setNbMode NOTIFY nbModeChanged)
    // --- Noise reduction (Sub-epic C-1) ---
    // Single source of truth for active NR slot. Mutual exclusion enforced
    // in setActiveNr. See Thetis console.cs:43297-43450 SelectNR() [v2.10.3.13].
    Q_PROPERTY(NereusSDR::NrSlot activeNr READ activeNr WRITE setActiveNr NOTIFY activeNrChanged)
    // WDSP 2.10 NNR: accepted configuration, separate from runtime diagnostics.
    Q_PROPERTY(int nnrModelSlot READ nnrModelSlot WRITE setNnrModelSlot NOTIFY nnrModelSlotChanged)
    Q_PROPERTY(double nnrMaskFloorDb READ nnrMaskFloorDb WRITE setNnrMaskFloorDb NOTIFY nnrMaskFloorDbChanged)
    Q_PROPERTY(NereusSDR::NrPosition nnrPosition READ nnrPosition WRITE setNnrPosition NOTIFY nnrPositionChanged)
    Q_PROPERTY(double nnrAlpha READ nnrAlpha WRITE setNnrAlpha NOTIFY nnrAlphaChanged)
    Q_PROPERTY(double nnrAlphaKneeDb READ nnrAlphaKneeDb WRITE setNnrAlphaKneeDb NOTIFY nnrAlphaKneeDbChanged)
    Q_PROPERTY(double nnrTauSeconds READ nnrTauSeconds WRITE setNnrTauSeconds NOTIFY nnrTauSecondsChanged)
    Q_PROPERTY(double nnrMaxGainDb READ nnrMaxGainDb WRITE setNnrMaxGainDb NOTIFY nnrMaxGainDbChanged)
    Q_PROPERTY(double nnrAttackMs READ nnrAttackMs WRITE setNnrAttackMs NOTIFY nnrAttackMsChanged)
    Q_PROPERTY(double nnrReleaseMs READ nnrReleaseMs WRITE setNnrReleaseMs NOTIFY nnrReleaseMsChanged)
    Q_PROPERTY(bool nnrAvailable READ nnrAvailable NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(bool nnrReady READ nnrReady NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(bool nnrRunning READ nnrRunning NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(bool nnrStandardAvailable READ nnrStandardAvailable NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(bool nnrPremiumAvailable READ nnrPremiumAvailable NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(bool nnrRateSupported READ nnrRateSupported NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(int nnrActualModelSlot READ nnrActualModelSlot NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(int nnrDspRateHz READ nnrDspRateHz NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(int nnrNetworkRateHz READ nnrNetworkRateHz NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(int nnrDelaySamples READ nnrDelaySamples NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(bool nnrProfilingAvailable READ nnrProfilingAvailable NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(double nnrLatencyMs READ nnrLatencyMs NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(int nnrTestMode READ nnrTestMode NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(int nnrOutputMode READ nnrOutputMode NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(QString nnrModelSource READ nnrModelSource NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(QString nnrStatus READ nnrStatus NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(QString nnrLastError READ nnrLastError NOTIFY nnrLastErrorChanged)
    // R-R3-40: runtime NNR limit (NnrLimit) the Core set because the receiver
    // could not keep up. Outbound only, never persisted.
    Q_PROPERTY(int nnrLimit READ nnrLimit NOTIFY nnrLimitChanged)


    // NR1 (ANR) tuning — 5 knobs.
    // Gain/Leakage stored in WDSP-domain values (not UI-units — UI applies
    // 1e-6/1e-3 scaling before calling). See RxChannel::Nr1Tuning notes.
    Q_PROPERTY(int    nr1Taps     READ nr1Taps     WRITE setNr1Taps     NOTIFY nr1TapsChanged)
    Q_PROPERTY(int    nr1Delay    READ nr1Delay    WRITE setNr1Delay    NOTIFY nr1DelayChanged)
    Q_PROPERTY(double nr1Gain     READ nr1Gain     WRITE setNr1Gain     NOTIFY nr1GainChanged)
    Q_PROPERTY(double nr1Leakage  READ nr1Leakage  WRITE setNr1Leakage  NOTIFY nr1LeakageChanged)
    Q_PROPERTY(NereusSDR::NrPosition nr1Position READ nr1Position WRITE setNr1Position NOTIFY nr1PositionChanged)

    // NR2 (EMNR) tuning — gain-method + npe-method + AE + Position +
    // trainT1/T2 + post2 cascade.
    Q_PROPERTY(NereusSDR::EmnrGainMethod nr2GainMethod READ nr2GainMethod WRITE setNr2GainMethod NOTIFY nr2GainMethodChanged)
    Q_PROPERTY(NereusSDR::EmnrNpeMethod  nr2NpeMethod  READ nr2NpeMethod  WRITE setNr2NpeMethod  NOTIFY nr2NpeMethodChanged)
    Q_PROPERTY(double nr2TrainT1     READ nr2TrainT1     WRITE setNr2TrainT1     NOTIFY nr2TrainT1Changed)
    Q_PROPERTY(double nr2TrainT2     READ nr2TrainT2     WRITE setNr2TrainT2     NOTIFY nr2TrainT2Changed)
    Q_PROPERTY(bool   nr2AeFilter    READ nr2AeFilter    WRITE setNr2AeFilter    NOTIFY nr2AeFilterChanged)
    Q_PROPERTY(NereusSDR::NrPosition nr2Position READ nr2Position WRITE setNr2Position NOTIFY nr2PositionChanged)
    Q_PROPERTY(bool   nr2Post2Run    READ nr2Post2Run    WRITE setNr2Post2Run    NOTIFY nr2Post2RunChanged)
    Q_PROPERTY(double nr2Post2Level  READ nr2Post2Level  WRITE setNr2Post2Level  NOTIFY nr2Post2LevelChanged)
    Q_PROPERTY(double nr2Post2Factor READ nr2Post2Factor WRITE setNr2Post2Factor NOTIFY nr2Post2FactorChanged)
    Q_PROPERTY(double nr2Post2Rate   READ nr2Post2Rate   WRITE setNr2Post2Rate   NOTIFY nr2Post2RateChanged)
    Q_PROPERTY(int    nr2Post2Taper  READ nr2Post2Taper  WRITE setNr2Post2Taper  NOTIFY nr2Post2TaperChanged)

    // NR3 (RNNR) — Position + UseDefaultGain (model path is GLOBAL, not per-slice).
    Q_PROPERTY(NereusSDR::NrPosition nr3Position       READ nr3Position       WRITE setNr3Position       NOTIFY nr3PositionChanged)
    Q_PROPERTY(bool nr3UseDefaultGain READ nr3UseDefaultGain WRITE setNr3UseDefaultGain NOTIFY nr3UseDefaultGainChanged)

    // NR4 (SBNR) — 5 spinboxes + algo radio.
    Q_PROPERTY(double nr4Reduction  READ nr4Reduction  WRITE setNr4Reduction  NOTIFY nr4ReductionChanged)
    Q_PROPERTY(double nr4Smoothing  READ nr4Smoothing  WRITE setNr4Smoothing  NOTIFY nr4SmoothingChanged)
    Q_PROPERTY(double nr4Whitening  READ nr4Whitening  WRITE setNr4Whitening  NOTIFY nr4WhiteningChanged)
    Q_PROPERTY(double nr4Rescale    READ nr4Rescale    WRITE setNr4Rescale    NOTIFY nr4RescaleChanged)
    Q_PROPERTY(double nr4PostThresh READ nr4PostThresh WRITE setNr4PostThresh NOTIFY nr4PostThreshChanged)
    Q_PROPERTY(NereusSDR::SbnrAlgo nr4Algo READ nr4Algo WRITE setNr4Algo NOTIFY nr4AlgoChanged)

    // DFNR — AttenLimit + PostFilterBeta.
    Q_PROPERTY(double dfnrAttenLimit     READ dfnrAttenLimit     WRITE setDfnrAttenLimit     NOTIFY dfnrAttenLimitChanged)
    Q_PROPERTY(double dfnrPostFilterBeta READ dfnrPostFilterBeta WRITE setDfnrPostFilterBeta NOTIFY dfnrPostFilterBetaChanged)

    // BNR — Strength (single knob; filter class deferred to follow-up PR).
    Q_PROPERTY(double bnrStrength READ bnrStrength WRITE setBnrStrength NOTIFY bnrStrengthChanged)

    // MNR — Strength, Oversub (aggressiveness), Floor (min Wiener gain),
    //        Alpha (decision-directed smoothing), Bias (noise-floor bias),
    //        Gsmooth (temporal gain smoothing).
    Q_PROPERTY(double mnrStrength  READ mnrStrength  WRITE setMnrStrength  NOTIFY mnrStrengthChanged)
    Q_PROPERTY(double mnrOversub   READ mnrOversub   WRITE setMnrOversub   NOTIFY mnrOversubChanged)
    Q_PROPERTY(double mnrFloor     READ mnrFloor     WRITE setMnrFloor     NOTIFY mnrFloorChanged)
    Q_PROPERTY(double mnrAlpha     READ mnrAlpha     WRITE setMnrAlpha     NOTIFY mnrAlphaChanged)
    Q_PROPERTY(double mnrBias      READ mnrBias      WRITE setMnrBias      NOTIFY mnrBiasChanged)
    Q_PROPERTY(double mnrGsmooth   READ mnrGsmooth   WRITE setMnrGsmooth   NOTIFY mnrGsmoothChanged)
    Q_PROPERTY(bool   snbEnabled      READ snbEnabled      WRITE setSnbEnabled      NOTIFY snbEnabledChanged)
    Q_PROPERTY(bool   anfEnabled      READ anfEnabled      WRITE setAnfEnabled      NOTIFY anfEnabledChanged)
    // ── NB1 / NB2 / SNB detailed tuning (Setup -> DSP -> NB/SNB) ────────────
    // These eight used to be radio-global AppSettings keys that the setup page
    // pushed straight to WDSP with a hardcoded channel 0, so tuning the
    // blanker always hit receiver A.
    //
    // The NB1 and NB2 five are per-slice PROPERTIES but stream-shared
    // BEHAVIOUR: RadioModel mirrors them across every slice on the same DDC,
    // because SetEXTANB* writes panb[id] and SetEXTNOBMode writes pnob[id]
    // (Thetis wdsp/nob.c:376-423 + wdsp/nobII.c:658-663 [v2.10.3.15]), the
    // single per-receiver blankers of struct _rcvr (cmaster.h:74-82). Same
    // reasoning as nbMode; see the mirror in RadioModel::addSlice.
    //
    // The SNB three are genuinely independent per slice: SetRXASNBA* writes
    // rxa[channel].snba (wdsp/snb.c:621-670 [v2.10.3.15]), one per WDSP
    // channel, and NereusSDR gives every slice its own channel.
    Q_PROPERTY(int    nb1Threshold    READ nb1Threshold    WRITE setNb1Threshold    NOTIFY nb1ThresholdChanged)
    Q_PROPERTY(double nb1TransitionMs READ nb1TransitionMs WRITE setNb1TransitionMs NOTIFY nb1TransitionMsChanged)
    Q_PROPERTY(double nb1LeadMs       READ nb1LeadMs       WRITE setNb1LeadMs       NOTIFY nb1LeadMsChanged)
    Q_PROPERTY(double nb1LagMs        READ nb1LagMs        WRITE setNb1LagMs        NOTIFY nb1LagMsChanged)
    Q_PROPERTY(int    nb2Mode         READ nb2Mode         WRITE setNb2Mode         NOTIFY nb2ModeChanged)
    Q_PROPERTY(double snbK1           READ snbK1           WRITE setSnbK1           NOTIFY snbK1Changed)
    Q_PROPERTY(double snbK2           READ snbK2           WRITE setSnbK2           NOTIFY snbK2Changed)
    Q_PROPERTY(int    snbOutputBandwidthHz READ snbOutputBandwidthHz WRITE setSnbOutputBandwidthHz NOTIFY snbOutputBandwidthHzChanged)
    Q_PROPERTY(bool   apfEnabled      READ apfEnabled      WRITE setApfEnabled      NOTIFY apfEnabledChanged)
    Q_PROPERTY(int    apfTuneHz       READ apfTuneHz       WRITE setApfTuneHz       NOTIFY apfTuneHzChanged)
    Q_PROPERTY(bool   binauralEnabled READ binauralEnabled WRITE setBinauralEnabled NOTIFY binauralEnabledChanged)
    Q_PROPERTY(int    fmCtcssMode     READ fmCtcssMode     WRITE setFmCtcssMode     NOTIFY fmCtcssModeChanged)
    Q_PROPERTY(double fmCtcssValueHz  READ fmCtcssValueHz  WRITE setFmCtcssValueHz  NOTIFY fmCtcssValueHzChanged)
    Q_PROPERTY(int    fmOffsetHz      READ fmOffsetHz      WRITE setFmOffsetHz      NOTIFY fmOffsetHzChanged)
    Q_PROPERTY(NereusSDR::FmTxMode fmTxMode READ fmTxMode WRITE setFmTxMode NOTIFY fmTxModeChanged)
    Q_PROPERTY(bool   fmReverse       READ fmReverse       WRITE setFmReverse       NOTIFY fmReverseChanged)
    Q_PROPERTY(int    diglOffsetHz    READ diglOffsetHz    WRITE setDiglOffsetHz    NOTIFY diglOffsetHzChanged)
    Q_PROPERTY(int    diguOffsetHz    READ diguOffsetHz    WRITE setDiguOffsetHz    NOTIFY diguOffsetHzChanged)
    Q_PROPERTY(int    rttyMarkHz      READ rttyMarkHz      WRITE setRttyMarkHz      NOTIFY rttyMarkHzChanged)
    Q_PROPERTY(int    rttyShiftHz     READ rttyShiftHz     WRITE setRttyShiftHz     NOTIFY rttyShiftHzChanged)

    // ── Phase 3J-2 Task D5: per-slice live SNR (NereusSDR-native) ──
    // NaN means "no SNR available" (mode without SNR estimate, or no
    // decode in flight). RadeChannel populates this when slice mode is
    // RADE; future digital modes wire the same setSnrDb slot. VfoWidget
    // (Phase L1) binds snrDbChanged to paint the SNR row in the flag.
    Q_PROPERTY(double snrDb           READ snrDb           WRITE setSnrDb           NOTIFY snrDbChanged)

    // ── 2026-05-11 bench: last RADE-decoded speaker callsign ────────────────
    // Sourced from RadeChannel::rxTextDecoded (the EOO aux text channel
    // embedded in the RADE modem). Updated by
    // RadioModel::onRadeTextDecoded; cleared by setDspMode when the
    // slice leaves RADE_U/RADE_L (A+D semantics per JJ bench design
    // discussion 2026-05-11: sticky while in RADE, clears on
    // mode-off-RADE). Empty string means "no callsign decoded yet on
    // this slice in the current RADE session." Drives the VFO flag
    // SNR row label.
    Q_PROPERTY(QString lastRadeRxCallsign READ lastRadeRxCallsign
               WRITE setLastRadeRxCallsign NOTIFY lastRadeRxCallsignChanged)

    // R-R3-13 / R-R3-49 (remote-window parity Task 15): the Core's ADC and
    // AGC readings for this slice's receiver, as its container meters bind
    // them (ADC Peak, ADC Average, AGC Gain, AGC Peak, AGC Average).
    // SliceMeterPump writes them at its rate, as it writes signalPeakDbm; a
    // remote window's meters read them (meterReadingsVersion 1) and never
    // its own inactive DSP. Outbound, no WRITE, same shape as the S-meter
    // readings above. -400 (SliceMeterPump::kNoReadingDbm) is no reading.
    Q_PROPERTY(double adcPeakDbfs    READ adcPeakDbfs    NOTIFY adcPeakDbfsChanged)
    Q_PROPERTY(double adcAverageDbfs READ adcAverageDbfs NOTIFY adcAverageDbfsChanged)
    Q_PROPERTY(double agcGainDb      READ agcGainDb      NOTIFY agcGainDbChanged)
    Q_PROPERTY(double agcPeakDb      READ agcPeakDb      NOTIFY agcPeakDbChanged)
    Q_PROPERTY(double agcAverageDb   READ agcAverageDb   NOTIFY agcAverageDbChanged)
    // R-R3-49 (remote-window parity Task 16, dspInfoVersion 1): the narrowest
    // notch this slice's receiver can realise, in Hz, as the local TNF page
    // reads it (RxChannel::minNotchWidthHz); 0 while it has no channel. The
    // Core's RadioModel keeps it (refreshSliceMinNotchWidths); a remote
    // window's notch width presets, trace dent and TNF page read it.
    // Outbound, no WRITE.
    Q_PROPERTY(double minNotchWidthHz READ minNotchWidthHz NOTIFY minNotchWidthHzChanged)
    // The Diversity dialog's sensitivity pattern for this slice, as its
    // radar draws it from the slice's frequency, diversity phase and gain
    // (DiversityPattern::wireJson; the station link document, "The
    // diversity pattern"). Outbound, no WRITE, sent only to a peer that
    // declared diversityPattern (diversityPatternVersion 1). Declared last
    // so every earlier property keeps its wire ordinal.
    Q_PROPERTY(QString diversityPattern READ diversityPattern NOTIFY diversityPatternChanged)
    // The RADE decoder's sync and frequency offset in Hz, the two values the
    // VFO flag's RADE row shows beside snrDb (VfoWidget::setRadeSynced and
    // setRadeFreqOffset); set from the slice's RadeChannel
    // (RadioModel::wireRadeChannel). Outbound, no WRITE, sent only to a peer
    // that declared radeStatus (radeStatusVersion 1; the station link
    // document, "The RADE status"). Declared last so every earlier property
    // keeps its wire ordinal.
    Q_PROPERTY(bool radeSynced READ radeSynced NOTIFY radeSyncedChanged)
    Q_PROPERTY(double radeFreqOffsetHz READ radeFreqOffsetHz NOTIFY radeFreqOffsetHzChanged)
    // Why this slice is in RADE with no working decoder, in plain words for
    // the operator ("RADE could not start on slice B: ..."); empty while it
    // decodes, outside RADE, and before the receiver runs. Set by the Core's
    // RadioModel (refreshRadeReasons); the VFO flag's RADE row shows it.
    // Outbound, no WRITE, sent only to a peer that declared radeReason
    // (radeReasonVersion 1; the station link document, "The RADE status").
    // Declared last so every earlier property keeps its wire ordinal.
    Q_PROPERTY(QString radeReason READ radeReason NOTIFY radeReasonChanged)
    // RX meter stamps: when the Core measured this slice's RX meter readings
    // (signalStrengthDbm, signalPeakDbm, signalAverageDbm and the ADC and AGC
    // readings above), in nanoseconds on its producer clock, the clock of
    // its spectrum frames and audio (displayClockVersion 1). SliceMeterPump
    // writes it with the readings; a remote window holds the readings until
    // their audio plays (StationClient's RX meter hold). 0 until the first
    // reading. Outbound, no WRITE, sent only to a peer that declared
    // rxMeterStamps (rxMeterStampsVersion 1; the station link document,
    // "The RX meter stamps"). Declared last so every earlier property keeps
    // its wire ordinal.
    Q_PROPERTY(qint64 meterReadingNs READ meterReadingNs NOTIFY meterReadingNsChanged)
    // Append-only wire field: measured receive input pressure, never an
    // applied NNR limit and never persisted. Empty means no current warning.
    Q_PROPERTY(QString nnrLoadWarning READ nnrLoadWarning NOTIFY nnrLoadWarningChanged)
    // Receive loudness rider. Per receiver, off until the operator turns
    // it on. Separate from the transmit leveler.
    // Appended after every earlier property so each keeps its wire ordinal
    // (they first sat after agcMode, which moved every later ordinal).
    Q_PROPERTY(NereusSDR::RxLevelerMode rxLevelerMode READ rxLevelerMode
               WRITE setRxLevelerMode NOTIFY rxLevelerModeChanged)
    Q_PROPERTY(int rxLevelerTargetDb READ rxLevelerTargetDb
               WRITE setRxLevelerTargetDb NOTIFY rxLevelerTargetDbChanged)
    Q_PROPERTY(int rxLevelerMaxBoostDb READ rxLevelerMaxBoostDb
               WRITE setRxLevelerMaxBoostDb NOTIFY rxLevelerMaxBoostDbChanged)
    Q_PROPERTY(int rxLevelerAttackMs READ rxLevelerAttackMs
               WRITE setRxLevelerAttackMs NOTIFY rxLevelerAttackMsChanged)
    Q_PROPERTY(int rxLevelerReleaseMs READ rxLevelerReleaseMs
               WRITE setRxLevelerReleaseMs NOTIFY rxLevelerReleaseMsChanged)
    Q_PROPERTY(int rxLevelerMaxCutDb READ rxLevelerMaxCutDb
               WRITE setRxLevelerMaxCutDb NOTIFY rxLevelerMaxCutDbChanged)
    // Receive leveler: the gain it applies now (dB, + lift, - cut; 0 when
    // off). The Core's RadioModel writes it from AudioEngine on each meter
    // tick; the setup page's live reading, here and in a remote window,
    // reads it. Outbound, no WRITE. Declared last so every earlier
    // property keeps its wire ordinal.
    Q_PROPERTY(double rxLevelerGainDb READ rxLevelerGainDb NOTIFY rxLevelerGainDbChanged)
    // Append-only, read-only RADE status 2. Empty while no alternate waveform
    // is detected. The Core publishes mode key|dial Hz|SNR dB as one update.
    Q_PROPERTY(QString radeVersionHint READ radeVersionHint NOTIFY radeVersionHintChanged)
    // RADE status 3. Receive selection is independent of dspMode (the TX mode).
    Q_PROPERTY(int radeReceivePolicy READ radeReceivePolicy WRITE setRadeReceivePolicy NOTIFY radeReceivePolicyChanged)
    Q_PROPERTY(QString radeDetectedMode READ radeDetectedMode NOTIFY radeDetectedModeChanged)
    // Append so existing mirror ordinals stay stable.
    Q_PROPERTY(bool nnrModel2Available READ nnrModel2Available NOTIFY nnrDiagnosticsChanged)
    Q_PROPERTY(bool nnrModel3Available READ nnrModel3Available NOTIFY nnrDiagnosticsChanged)
    // The automatic notch's tuning (issue 785), in WDSP's units like NR1's.
    // Appended so existing mirror ordinals stay stable; they go only to a
    // peer that declared anfTuning (anfTuningVersion 1).
    Q_PROPERTY(int    anfTaps     READ anfTaps     WRITE setAnfTaps     NOTIFY anfTapsChanged)
    Q_PROPERTY(int    anfDelay    READ anfDelay    WRITE setAnfDelay    NOTIFY anfDelayChanged)
    Q_PROPERTY(double anfGain     READ anfGain     WRITE setAnfGain     NOTIFY anfGainChanged)
    Q_PROPERTY(double anfLeakage  READ anfLeakage  WRITE setAnfLeakage  NOTIFY anfLeakageChanged)
    Q_PROPERTY(NereusSDR::NrPosition anfPosition READ anfPosition WRITE setAnfPosition NOTIFY anfPositionChanged)
    // APF filter type (ControlRanges::kApfType*), bandwidth in Hz and gain in
    // tenths of a dB. Appended after every earlier property so each keeps
    // its wire ordinal; apfEnabled and apfTuneHz are above. They go only to a
    // peer that declared apfShape (apfShapeVersion 1).
    Q_PROPERTY(int apfType READ apfType WRITE setApfType NOTIFY apfTypeChanged)
    Q_PROPERTY(int apfBandwidthHz READ apfBandwidthHz WRITE setApfBandwidthHz NOTIFY apfBandwidthHzChanged)
    Q_PROPERTY(int apfGain READ apfGain WRITE setApfGain NOTIFY apfGainChanged)
    // NORA V2, PACE V1 and MONDRIAN: the last station's grid square, what to
    // know about sending, and whether the small MONDRIAN model runs. RADE
    // status 4: outbound, no WRITE, only to a peer that declared radeStatus 4.
    // Appended after every earlier property so each keeps its wire ordinal.
    Q_PROPERTY(QString lastDigitalVoiceGrid READ lastDigitalVoiceGrid
               NOTIFY lastDigitalVoiceGridChanged)
    Q_PROPERTY(QString digitalVoiceNotice READ digitalVoiceNotice NOTIFY digitalVoiceNoticeChanged)
    Q_PROPERTY(bool mondrianLite READ mondrianLite NOTIFY mondrianLiteChanged)
    // Transverters (transvertersVersion 1): the transverter this slice is on,
    // -1 on none, and why it does not hear its own jack (receiveConflict as
    // JSON text, empty while it does). Outbound, no WRITE. Append-only.
    Q_PROPERTY(int transverterSlot READ transverterSlot NOTIFY transverterSlotChanged)
    Q_PROPERTY(QString receiveConflictJson READ receiveConflictJson NOTIFY receiveConflictChanged)

public:
    // Receive-layout admission bounds: general receive defaults, not a
    // per-radio/transverter capability.
    // Manual VFO entry retains its existing narrower 100 kHz floor.
    // From Thetis console.cs:15540 [v2.10.3.15] — min_freq = 0.0 MHz.
    static constexpr double kMinReceiveFrequencyHz = 0.0;
    // From Thetis console.cs:15552 [v2.10.3.15] — max_freq = 61.44 MHz.
    static constexpr double kMaxReceiveFrequencyHz = 61440000.0;

    /// Type alias so RxChannelState/TxChannelState can reference SliceModel::Mode
    /// (matches the design contract; underlying type is the canonical DSPMode enum).
    using Mode = DSPMode;

    explicit SliceModel(QObject* parent = nullptr);
    // Convenience constructor that initialises m_sliceIndex directly.
    explicit SliceModel(int sliceId, QObject* parent = nullptr);
    ~SliceModel() override;

    // ---- Frequency ----

    double frequency() const { return m_frequency; }
    void setFrequency(double freq);
    // Authoritative Core state must update a locked Remote view. Ordinary
    // operator tuning still uses setFrequency and keeps the lock guard.
    bool applyStationFrequency(double freq);
    /// The Core's band for its slice, which alone says it is on a
    /// transverter. Remote only.
    bool applyStationBand(Band band);

    /// The transverter the slice is on, or -1. Its frequency is always the
    /// one on the air; what the radio tunes is RadioModel::ifHzForSlice's.
    int transverterSlot() const;
    /// Puts the slice on a transverter (or, with -1, on none) at the
    /// frequency it has. Tuning selects one by itself.
    void setTransverterSlot(int slot);

    /// The band the slice would be on at `freq`: a transverter's when one
    /// covers it. `named` is the band a band button, a memory or a band
    /// command names, which wins over the frequency.
    Band bandAfterTuning(double freq, std::optional<Band> named = std::nullopt) const;

    /// The top of what this slice can be tuned to where it is now: its
    /// transverter's, 2 m's, or the radio's own.
    double maxReceiveFrequencyHz() const;
    /// Whether the slice can be tuned to `hz`: the radio receives it, or a
    /// transverter covers it.
    bool admitsReceiveFrequency(double hz) const;
    /// `hz` held to what the operator can tune this slice to, for a control
    /// that stops at the ends.
    double limitReceiveFrequencyHz(double hz, double minimumHz) const;

    // ---- Demodulation mode ----

    DSPMode dspMode() const { return m_dspMode; }
    // Sets mode AND applies the default filter for that mode.
    // Emits dspModeChanged + filterChanged.
    void setDspMode(DSPMode mode);
    // setDspMode for a slice being made as a copy: neither reads nor writes
    // the letter's per-mode filter memory. The filter is the mode's default
    // until copyReceiverSettingsFrom sets the seed's.
    void setDspModeForNewReceiver(DSPMode mode);

    // ---- Bandpass filter ----

    int filterLow() const { return m_filterLow; }
    void setFilterLow(int low);

    int filterHigh() const { return m_filterHigh; }
    void setFilterHigh(int high);

    // Set both filter edges atomically. Emits filterChanged once.
    // The edges get the minimum width (applyMinimumFilterWidth), then are
    // constrained (constrainFilter, filterShift false), and a zero-width
    // result is refused, as Thetis's UpdateRX1Filters does
    // (console.cs:7544-7582 [v2.10.3.15]); see filterForRequest. When
    // those steps changed the request but the stored pair did not move
    // (a drag held at the cap, a refused zero width), filterChanged is
    // emitted with the stored pair anyway, so a view that drew the request
    // shows what the receiver runs, as Thetis sets Display.RX1FilterLow/High
    // only from the constrained values (console.cs:7589-7590 [v2.10.3.15]).
    // From Longpath src/models/SliceModel.h:484 [@383f058]: the placement
    // in setFilter.
    void setFilter(int low, int high);

    // The pair setFilter(low, high) leaves on this slice: the minimum
    // width, then constrainFilter for the slice's mode and sideband limit;
    // the current pair when the result has zero width (refused). CAT and
    // Rigctl compare against it to answer a write that was constrained.
    std::pair<int, int> filterForRequest(int low, int high) const;

    // From Thetis console.cs:7544-7567 [v2.10.3.15] (UpdateRX1Filters): a
    // filter narrower than kMinFilterWidthHz is widened by moving the edge
    // the mode's switch names; an inverted pair (low > high) is widened the
    // same way. FM's case (7568-7574: edges from the FM deviation plus the
    // high cut; its halfBw line carries //[2.10.3.4]MW0LGE [original inline
    // comment from console.cs:7569]) and clampFilterMinMax (7577) are not
    // ported, so FM and the modes the switch does not name are left alone.
    static void applyMinimumFilterWidth(int& low, int& high, DSPMode mode);

    // From Thetis console.cs:7549, 7554, 7563, 7565 [v2.10.3.15]: the 10 in
    // `low = high - 10` / `high = low + 10`.
    static constexpr int kMinFilterWidthHz = 10;

    // Move the whole passband to low..high: constrained with filterShift
    // true, so when an edge meets a limit the other edge moves with it
    // and the width is kept, then set through setFilter. Thetis does
    // this before UpdateRX1Filters on its whole-passband moves (filter
    // shift slider, whole-filter drag, MeterManager filter drag):
    // console.cs:35202, 50635 [v2.10.3.15]; MeterManager.cs:19399.
    // When the constraint changed the move and the stored pair did not
    // move (a drag held at the cap), filterChanged is emitted with the
    // stored pair, as setFilter does for its own steps.
    void shiftFilter(int low, int high);

    // From Thetis console.cs:35044-35131 [v2.10.3.15] (ConstrainFilter).
    // Constrains low/high for `mode`; returns true when either changed.
    // The sideband rule applies only with limitToSidebands, and only in
    // the sideband, AM/SAM/DSB and SPEC groups. kMaxFilterShiftHz applies
    // in those same groups; kMaxFilterWidthHz applies in every mode but FM,
    // so DRM and the RADE modes, which the switch does not name, get only
    // the width cap. NereusSDR's own extension (Thetis has no RADE): with
    // limitToSidebands, RADE_U/RADE2_U follow USB's sideband rule and
    // RADE_L/RADE2_L follow LSB's. filterShift keeps the width when an
    // edge is moved.
    // From Longpath src/models/SliceModel.h:524 [@383f058]: the static
    // signature.
    static bool constrainFilter(int& low, int& high, DSPMode mode,
                                bool filterShift = false,
                                bool limitToSidebands = false);

    // From Thetis console.cs:13208 [v2.10.3.15]: _max_filter_shift = 10000
    // (Setup udOptMaxFilterShift default, setup.designer.cs:12672).
    static constexpr int kMaxFilterShiftHz = 10000;
    // From Thetis console.cs:13221 [v2.10.3.15]: _max_filter_width = 10000
    // (Setup udOptMaxFilterWidth default, setup.designer.cs:12737).
    static constexpr int kMaxFilterWidthHz = 10000;

    // From Thetis console.cs:7516-7521 [v2.10.3.15]: LimitFiltersToSideBands,
    // off by default (Setup "Limit filter edges to sidebands"). Setting it
    // only stores the flag, as Thetis's setter does; the next filter
    // change is constrained by it.
    bool limitFiltersToSidebands() const { return m_limitFiltersToSidebands; }
    void setLimitFiltersToSidebands(bool on) { m_limitFiltersToSidebands = on; }

    // ---- AGC ----

    AGCMode agcMode() const { return m_agcMode; }
    void setAgcMode(AGCMode mode);

    RxLevelerMode rxLevelerMode() const { return m_rxLevelerMode; }
    void setRxLevelerMode(RxLevelerMode mode);
    int rxLevelerTargetDb() const { return m_rxLevelerTargetDb; }
    void setRxLevelerTargetDb(int dB);
    int rxLevelerMaxBoostDb() const { return m_rxLevelerMaxBoostDb; }
    void setRxLevelerMaxBoostDb(int dB);
    int rxLevelerAttackMs() const { return m_rxLevelerAttackMs; }
    void setRxLevelerAttackMs(int ms);
    int rxLevelerReleaseMs() const { return m_rxLevelerReleaseMs; }
    void setRxLevelerReleaseMs(int ms);
    int rxLevelerMaxCutDb() const { return m_rxLevelerMaxCutDb; }
    void setRxLevelerMaxCutDb(int dB);
    /// The gain the receive leveler applies now (dB, + lift, - cut; 0 when
    /// off). Station side only: RadioModel writes it from AudioEngine on
    /// each meter tick; a remote window reads the mirrored value.
    double rxLevelerGainDb() const { return m_rxLevelerGainDb; }
    void setRxLevelerGainDb(double dB);

    // ---- Tuning step ----

    int stepHz() const { return m_stepHz; }
    void setStepHz(int hz);

    // Move to the next / previous kTuneStepList entry, wrapping at both
    // ends. Thetis ChangeTuneStepUp / ChangeTuneStepDown (console.cs:6124-6134 [v2.10.3.15]).
    void changeTuneStepUp();
    void changeTuneStepDown();

    // ---- Gains ----

    int afGain() const { return m_afGain; }
    void setAfGain(int gain);

    int rfGain() const { return m_rfGain; }
    void setRfGain(int gain);

    // ---- Antenna selection ----
    // The receive jack is this slice's own. setRxJack is the operator's
    // pick: it changes no other slice and not Setup's Antenna Control, and
    // is remembered for the band (Slice<N>/Band<key>/RxJack). A slice with
    // nothing remembered is on its band's Antenna Control row. rxAntenna is
    // the jack's name on this radio; setRxAntenna is setRxJack by that name.
    // A name the radio has no jack for changes nothing, and
    // rxAntennaChanged gives the control that sent it the real one back.

    RxJack rxJack() const { return m_rxJack; }
    void setRxJack(RxJack jack);
    /// Whether the radio's receive antenna is on another slice's jack, so
    /// this slice does not hear its own. RadioModel sets it.
    ReceiveConflict receiveConflict() const { return m_receiveConflict; }
    QString receiveConflictJson() const;
    /// A remote window's copy, as the Core's receiveConflictJson says it.
    void applyStationReceiveConflict(const QString& json);
    /// The connected radio's names for its jacks (jackLabel).
    SkuUiProfile rxJackSku() const;

    /// The settings key of slice `sliceIndex`'s remembered jack on `band`.
    static QString rxJackSettingsKey(int sliceIndex, NereusSDR::Band band);
    /// The jack remembered for `band`; empty when there is none or the
    /// connected radio does not have it.
    std::optional<RxJack> storedRxJack(NereusSDR::Band band) const;
    /// The jack this slice uses on `band`: the remembered one, otherwise the
    /// band's Antenna Control row.
    RxJack rxJackForBand(NereusSDR::Band band) const;
    /// The jack this radio calls `label`; none when it has no such jack.
    std::optional<RxJack> rxJackNamed(const QString& label) const;
    /// `jack` as a slice shows it: ANT1 to ANT3, the radio's name for a
    /// receive-only input (BYPS, EXT1, XVTR and so on), or RX2.
    static QString rxAntennaLabelFor(RxJack jack, const NereusSDR::SkuUiProfile& sku);

    // Per-slice RX/TX antenna (e.g., "ANT1", "ANT2", "ANT3").
    // Maps to Alex antenna register bits on OpenHPSDR radios.
    // From AetherSDR SliceModel::rxAntenna/txAntenna pattern.

    QString rxAntenna() const { return m_rxAntenna; }
    void setRxAntenna(const QString& ant);

    QString txAntenna() const { return m_txAntenna; }
    void setTxAntenna(const QString& ant);

    // ---- Slice identity ----

    bool isActive() const { return m_active; }
    void setActive(bool active);

    /// True when this slice is the currently-active (foreground) receiver.
    ///
    /// Used by AudioEngine::rxBlockReady (E.4) to gate the per-slice RX-audio
    /// push during MOX: the active TX slice is silenced; non-active slices
    /// keep playing — matching Thetis IVAC mox state-machine in
    /// audio.cs:349-384 [v2.10.3.13].
    ///
    /// This is a thin alias for isActive() to make the audio-gate callsite
    /// self-documenting. The underlying flag is m_active, written by
    /// RadioModel::setActiveSlice() on the main thread and read by the audio
    /// thread in AudioEngine::rxBlockReady. The read is not atomic; the
    /// gate is protected by the cross-thread m_moxActive atomic in AudioEngine
    /// (acquire load) which acts as a barrier before the isActiveSlice() read.
    /// A stale read here is harmless: worst case the active-slice RX leaks for
    /// one block (~10 ms) before the next atomic-acquire sync catches up.
    ///
    /// Plan: 3M-1b E.4.
    bool isActiveSlice() const { return m_active; }

    bool isTxSlice() const { return m_txSlice; }
    void setTxSlice(bool tx);
    /// iPhone app plan Task 77 (ruling 5.4a): the TX mark as the link sends
    /// it: the transmit slice and (setTxMarkAllowed) its owner holds
    /// transmit. isTxSlice() stays the arbiter's binding.
    bool txSliceMarked() const { return m_txSlice && m_txMarkAllowed; }
    /// Set by the Core: whether this slice's owner holds transmit. A change
    /// that changes txSliceMarked() notifies txSliceChanged.
    void setTxMarkAllowed(bool allowed);

    int sliceIndex() const { return m_sliceIndex; }
    void setSliceIndex(int idx) { m_sliceIndex = idx; }

    // Remote Daemon R2 Task 6: plain getter over m_currentBand for the
    // Q_PROPERTY above. Deliberately does not compute or normalise
    // anything. The band goes with the frequency (commitTuning), so ask
    // this rather than bandFromFrequency(frequency()), which never knows a
    // transverter.
    Band band() const { return m_currentBand; }

    // Remote Daemon R2 Task 12: per-slice S-meter reading, in dBm.
    // Read-only telemetry -- see the Q_PROPERTY comment above for who
    // writes it and why there is no WRITE accessor. Default -140.0 matches
    // MeterPoller.cpp's smeterDbm fallback and TciServer.cpp's rx1Dbm
    // fallback (both "no WDSP data yet").
    double signalStrengthDbm() const { return m_signalStrengthDbm; }
    double signalPeakDbm() const { return m_signalPeakDbm; }
    double signalAverageDbm() const { return m_signalAverageDbm; }

    // Plain public setter, deliberately NOT a Q_PROPERTY WRITE accessor --
    // same shape as setActive()/setTxSlice() above. SliceMeterPump calls
    // this directly once per slice per poll tick; on a Role::Remote model
    // it is instead reached through applyMirroredValue() below, the mirror
    // inbound-apply path a property with no WRITE accessor requires (see
    // StateMirror.h's class comment). Emits signalStrengthDbmChanged only
    // on actual change.
    void setSignalStrengthDbm(double dbm);
    void setSignalPeakDbm(double dbm);
    void setSignalAverageDbm(double dbm);

    // Parity Task 15: the ADC and AGC readings (see their Q_PROPERTY
    // comment). Plain setters, called by SliceMeterPump on the Core and
    // reached through applyMirroredValue() in a remote window; each emits
    // only on a change.
    double adcPeakDbfs() const { return m_adcPeakDbfs; }
    double adcAverageDbfs() const { return m_adcAverageDbfs; }
    double agcGainDb() const { return m_agcGainDb; }
    double agcPeakDb() const { return m_agcPeakDb; }
    double agcAverageDb() const { return m_agcAverageDb; }
    // Parity Task 16: see the minNotchWidthHz Q_PROPERTY. Change-only.
    double minNotchWidthHz() const { return m_minNotchWidthHz; }
    /// See the diversityPattern Q_PROPERTY. Computed from the slice's
    /// frequency, diversity phase and gain at each read.
    QString diversityPattern() const;
    /// See the radeSynced / radeFreqOffsetHz Q_PROPERTYs. False and 0
    /// until the slice's RADE decoder reports; radeSynced is false again
    /// when the slice leaves its RADE sideband and when its decoder goes.
    bool radeSynced() const { return m_radeSynced; }
    double radeFreqOffsetHz() const { return m_radeFreqOffsetHz; }
    /// Change-only; the slice's RadeChannel is the writer.
    void setRadeSynced(bool synced);
    void setRadeFreqOffsetHz(double hz);
    QString radeVersionHint() const { return m_radeVersionHint; }
    void setRadeVersionHint(const QString& hint);
    // 0 follows dspMode. 1..9 are rows Auto/V1/V2 and columns Auto/USB/LSB.
    int radeReceivePolicy() const { return m_radeReceivePolicy; }
    void setRadeReceivePolicy(int policy);
    QString radeDetectedMode() const { return m_radeDetectedMode; }
    void setRadeDetectedMode(const QString& mode);
    /// See the radeReason Q_PROPERTY. Change-only; the Core's RadioModel
    /// is the writer (a remote window's, the Core's value as mirrored).
    QString radeReason() const { return m_radeReason; }
    void setRadeReason(const QString& reason);
    /// See the meterReadingNs Q_PROPERTY. Change-only; SliceMeterPump is the
    /// writer on the Core, the mirror in a remote window.
    qint64 meterReadingNs() const { return m_meterReadingNs; }
    void setMeterReadingNs(qint64 ns);
    void setMinNotchWidthHz(double hz);
    void setAdcPeakDbfs(double dbfs);
    void setAdcAverageDbfs(double dbfs);
    void setAgcGainDb(double db);
    void setAgcPeakDb(double db);
    void setAgcAverageDb(double db);

    double stationAutoAgcNoiseFloorDbm() const { return m_stationAutoAgcNoiseFloorDbm; }
    bool stationAutoAgcNoiseFloorValid() const { return m_stationAutoAgcNoiseFloorValid; }
    quint64 stationAutoAgcNoiseFloorGeneration() const { return m_stationAutoAgcNoiseFloorGeneration; }
    void setStationAutoAgcNoiseFloor(double dbm, bool valid, quint64 generation);

    // Remote Daemon R2 Task 8: StateMirror::applyInbound()'s hook for
    // SliceModel's no-WRITE properties -- active, txSlice, band, and (Task
    // 12) signalStrengthDbm, signalPeakDbm and signalAverageDbm (a fifth,
    // sliceIndex, is CONSTANT /
    // ConstantSnapshot and is refused before ever reaching here;
    // sliceLetter is excluded from the mirror entirely). active and
    // txSlice are exclusive across MULTIPLE slices and arbitrated by
    // RadioModel::setActiveSlice() and TxSliceArbiter respectively, not
    // owned by any one SliceModel; band is purely derived from frequency
    // by Band::bandFromFrequency() (see the comment above); all three are
    // refused, naming the owner to use instead. The three S-meter readings
    // accept and apply their values rather than refusing them: they have no
    // other owner to name, because on a Role::Remote model the
    // mirror's inbound apply IS the value's sole legitimate writer (the
    // local writer, SliceMeterPump, is never constructed on that role --
    // see RadioModel's constructor).
    Q_INVOKABLE QString applyMirroredValue(const QByteArray& propertyName,
                                           const QVariant& value);

    // R-IOS-01: why a client's write to `active` is refused, in words an
    // operator reads. The station gives it for a property.write (its
    // outbound gate, StationServer::handlePropertyWrite) and the hook above
    // gives the same text.
    static QString activeWriteReason();

    // Panadapter assignment (-1 = unassigned).
    // Legacy int handle. Retained for any pre-3F callers; the authoritative
    // pan association is panKey() below (a "pan-N" string addressable in
    // PanadapterStack). Phase 3F multi-pan routing uses panKey exclusively.
    int panId() const { return m_panId; }
    void setPanId(int id) { m_panId = id; }

    // Phase 3F multi-pan: the owning pan's string id ("pan-0", "pan-1", ...).
    // This is the real source of truth for which SpectrumWidget hosts this
    // slice's VfoWidget. setPanKey emits panKeyChanged so MainWindow can
    // migrate the flag (remove from the old pan, re-add on the new one),
    // mirroring AetherSDR's SliceModel::panId() string + panIdChanged.
    // (AetherSDR uses the name "panId" for its string; NereusSDR keeps its
    // existing int panId and names the string panKey to avoid the clash.)
    QString panKey() const { return m_panKey; }
    void setPanKey(const QString& key);

    // Which receiver/DDC this slice feeds (-1 = unassigned)

    int wdspChannelId() const { return m_wdspChannelId; }
    void setWdspChannelId(int id) { m_wdspChannelId = id; }

    // ── Phase 3F Sub-Epic A: multi-panadapter / multi-slice identity ────────────
    /// A for slice 0, B for slice 1, and so on -- DERIVED from sliceIndex, not
    /// stored.
    ///
    /// It used to return m_sliceLetter, which defaults to 'A' and had no
    /// production caller for its setter, so every slice reported 'A'. Readers
    /// guarded with `sliceLetter().isNull() ? QChar('A' + sliceIndex()) : ...`
    /// (RxApplet.cpp:1297) never took the fallback, because a defaulted QChar
    /// is 'A' and not null -- so the slice buttons read A, A, A instead of
    /// A, B, C. PanadapterApplet.cpp:141 documented the same trap and worked
    /// around it locally; AntennaPickerMenu.cpp:36 did not and mislabelled
    /// every slice.
    ///
    /// Deriving makes all three correct by construction. Slice ids are stable
    /// for the life of a slice and are never renumbered, so there is nothing
    /// for a stored copy to add.
    QChar sliceLetter() const {
        return QChar(QLatin1Char(static_cast<char>('A' + m_sliceIndex)));
    }

    int chainIndex() const { return m_chainIndex; }
    void setChainIndex(int idx);

    int ddcIndex() const { return m_ddcIndex; }
    void setDdcIndex(int ddc);

    int  streamIndex() const { return m_streamIndex; }
    void setStreamIndex(int idx);
    bool streamCtunPinned() const { return m_streamCtunPinned; }
    void setBandViewTuning(bool active, bool follows = false)
    {
        m_bandViewActive = active;
        m_bandViewFollowsTuning = follows;
    }
    void setStreamCtunPinned(bool pinned);
    quint64 streamEpoch() const { return m_streamEpoch; }
    void setStreamEpoch(quint64 epoch);
    double shiftOffsetHz() const { return m_shiftOffsetHz; }
    void setShiftOffsetHz(double hz);

    int sampleRateHz() const { return m_sampleRateHz; }
    void setSampleRateHz(int hz);

    bool diversityEnabled() const { return m_diversityEnabled; }
    void setDiversityEnabled(bool on);

    // Phase 3F Sub-Epic G Task 2: per-band diversity tuning.
    double diversityPhaseDeg() const { return m_diversityPhaseDeg; }
    void setDiversityPhaseDeg(double deg);

    double diversityGainDb() const { return m_diversityGainDb; }
    void setDiversityGainDb(double db);

    bool diversityFineNullEnabled() const { return m_diversityFineNullEnabled; }
    void setDiversityFineNullEnabled(bool on);

    bool widebandExtensionRequested() const { return m_widebandExtensionRequested; }
    void setWidebandExtensionRequested(bool on);

    bool psPaused() const { return m_psPaused; }
    void setPsPaused(bool paused);

    // ── Phase 3G-10 Stage 1 stubs (DSP state, Stage 2 wires to RxChannel) ──

    bool   locked()          const { return m_locked; }
    void   setLocked(bool v);

    bool   muted()           const { return m_muted; }
    void   setMuted(bool v);

    double audioPan()        const { return m_audioPan; }
    void   setAudioPan(double pan);

    bool   ssqlEnabled()     const { return m_ssqlEnabled; }
    void   setSsqlEnabled(bool v);

    double ssqlThresh()      const { return m_ssqlThresh; }
    void   setSsqlThresh(double dB);

    bool   amsqEnabled()     const { return m_amsqEnabled; }
    void   setAmsqEnabled(bool v);

    double amsqThresh()      const { return m_amsqThresh; }
    void   setAmsqThresh(double dB);

    bool   fmsqEnabled()     const { return m_fmsqEnabled; }
    void   setFmsqEnabled(bool v);

    double fmsqThresh()      const { return m_fmsqThresh; }
    void   setFmsqThresh(double dB);

    int    agcThreshold()    const { return m_agcThreshold; }
    bool   hasAgcThreshold() const { return m_hasAgcThreshold; }
    void   setAgcThreshold(int dBu);

    int    agcHang()         const { return m_agcHang; }
    void   setAgcHang(int ms);

    int    agcSlope()        const { return m_agcSlope; }
    void   setAgcSlope(int dB);

    int    agcAttack()       const { return m_agcAttack; }
    void   setAgcAttack(int ms);

    int    agcDecay()        const { return m_agcDecay; }
    void   setAgcDecay(int ms);

    // From Thetis v2.10.3.13 console.cs:45926 — m_bAutoAGCRX1
    bool   autoAgcEnabled()  const { return m_autoAgcEnabled; }
    void   setAutoAgcEnabled(bool on);

    // From Thetis v2.10.3.13 console.cs:45913 — m_dAutoAGCOffsetRX1
    double autoAgcOffset()   const { return m_autoAgcOffset; }
    void   setAutoAgcOffset(double dB);

    // From Thetis v2.10.3.13 setup.designer.cs:39320 — udDSPAGCFixedGaindB
    int    agcFixedGain()    const { return m_agcFixedGain; }
    void   setAgcFixedGain(int dB);

    // From Thetis v2.10.3.13 setup.designer.cs:39418 — tbDSPAGCHangThreshold
    int    agcHangThreshold() const { return m_agcHangThreshold; }
    void   setAgcHangThreshold(int val);

    // From Thetis v2.10.3.13 setup.designer.cs:39245 — udDSPAGCMaxGaindB
    int    agcMaxGain()      const { return m_agcMaxGain; }
    void   setAgcMaxGain(int dB);

    bool   ritEnabled()      const { return m_ritEnabled; }
    void   setRitEnabled(bool v);

    /// How far RIT and XIT may move, either way: the VFO flag's range. The
    /// setters hold every caller (keys, CAT, remote windows) to it.
    static constexpr int kRitXitLimitHz = 10000;
    int    ritHz()           const { return m_ritHz; }
    void   setRitHz(int hz);

    bool   xitEnabled()      const { return m_xitEnabled; }
    void   setXitEnabled(bool v);

    int    xitHz()           const { return m_xitHz; }
    void   setXitHz(int hz);

    NereusSDR::NbMode nbMode() const { return m_nbMode; }
    void   setNbMode(NereusSDR::NbMode v);

    // Per-slice NB TUNING (threshold / tau / lag / lead) removed 2026-04-22
    // for strict Thetis parity. Thetis has a single global NB tuning set
    // per DSPRX via Setup → DSP → NB; no per-band overrides. All NB tuning
    // now lives globally inside NbFamily (seeded from AppSettings at
    // channel create + live-pushed from the Setup page).

    // --- NR accessors (Sub-epic C-1) ---
    NereusSDR::NrSlot activeNr() const { return m_activeNr; }
    void              setActiveNr(NereusSDR::NrSlot slot);

    using NnrSettingsApplier = std::function<std::optional<NnrSettings>(const NnrSettings&, QString*)>;
    using NrSelectionApplier = std::function<bool(NrSlot, QString*)>;
    void setNnrSettingsApplier(NnrSettingsApplier apply) { m_nnrSettingsApplier = std::move(apply); }
    void setNrSelectionApplier(NrSelectionApplier apply) { m_nrSelectionApplier = std::move(apply); }
    bool hasNrSelectionApplier() const { return static_cast<bool>(m_nrSelectionApplier); }

    // ---- Slice control plan Task 5: a listened slice in a remote window ----
    /// This window listens to the slice and another device (or nobody)
    /// controls it. Set only by the remote window's SliceAccessMirror; not
    /// a Q_PROPERTY and never mirrored. While it is set, a setter whose
    /// change would go to the Core as a write holds it back, changes
    /// nothing here and emits listenerWriteHeld() with the Core's words.
    /// setPanKey is the exception: the pan that shows the slice is this
    /// window's layout, and the window does not send it.
    bool isReadOnlyListener() const { return m_readOnlyListener; }
    /// The words a held change carries (empty while not read-only).
    QString readOnlyListenerReason() const { return m_readOnlyListenerReason; }
    void setReadOnlyListener(bool readOnly, const QString& reason);
    /// True while the Core's own state is being applied to this slice (the
    /// StationClient's inbound guard): that is never held back. Set by the
    /// remote window's StationClient.
    using StationApplyProbe = std::function<bool()>;
    void setStationApplyProbe(StationApplyProbe probe) { m_stationApplyProbe = std::move(probe); }
    /// For a caller outside the setters (RadioModel's slice requests): the
    /// same hold, announced the same way. False when nothing is held.
    bool holdForListener();
    NnrSettings nnrSettings() const { return m_nnrSettings; }
    bool applyNnrSettings(const NnrSettings& requested);
    void resetNnrTuning();
    // Explicit session-only action. The radio/session owner validates and
    // applies it; changing diagnostics never changes persisted preferences.
    void requestNnrDiagnostics(int testMode, int outputMode);
    int nnrModelSlot() const { return m_nnrSettings.modelSlot; }
    void setNnrModelSlot(int value);
    double nnrMaskFloorDb() const { return m_nnrSettings.maskFloorDb; }
    void setNnrMaskFloorDb(double value);
    NereusSDR::NrPosition nnrPosition() const { return m_nnrSettings.position; }
    void setNnrPosition(NereusSDR::NrPosition value);
    double nnrAlpha() const { return m_nnrSettings.alpha; }
    void setNnrAlpha(double value);
    double nnrAlphaKneeDb() const { return m_nnrSettings.alphaKneeDb; }
    void setNnrAlphaKneeDb(double value);
    double nnrTauSeconds() const { return m_nnrSettings.tauSeconds; }
    void setNnrTauSeconds(double value);
    double nnrMaxGainDb() const { return m_nnrSettings.maxGainDb; }
    void setNnrMaxGainDb(double value);
    double nnrAttackMs() const { return m_nnrSettings.attackMs; }
    void setNnrAttackMs(double value);
    double nnrReleaseMs() const { return m_nnrSettings.releaseMs; }
    void setNnrReleaseMs(double value);
    void updateNnrDiagnostics(const NnrDiagnostics& diagnostics);
    NnrDiagnostics nnrDiagnostics() const { return m_nnrDiagnostics; }
    bool nnrAvailable() const { return m_nnrDiagnostics.available; }
    bool nnrReady() const { return m_nnrDiagnostics.ready; }
    bool nnrRunning() const { return m_nnrDiagnostics.running; }
    bool nnrStandardAvailable() const { return m_nnrDiagnostics.modelAvailable[0]; }
    bool nnrModelAvailable(int slot) const
    {
        return NnrSettings::validModelSlot(slot) && m_nnrDiagnostics.modelAvailable[slot];
    }
    bool nnrModel2Available() const { return nnrModelAvailable(2); }
    bool nnrModel3Available() const { return nnrModelAvailable(3); }
    bool nnrPremiumAvailable() const { return m_nnrDiagnostics.modelAvailable[1]; }
    bool nnrRateSupported() const { return m_nnrDiagnostics.rateSupported; }
    int nnrActualModelSlot() const { return m_nnrDiagnostics.actualModelSlot; }
    int nnrDspRateHz() const { return m_nnrDiagnostics.dspRateHz; }
    int nnrNetworkRateHz() const { return m_nnrDiagnostics.networkRateHz; }
    int nnrDelaySamples() const { return m_nnrDiagnostics.delaySamples; }
    bool nnrProfilingAvailable() const { return m_nnrDiagnostics.profilingAvailable; }
    double nnrLatencyMs() const { return m_nnrDiagnostics.latencyMs; }
    int nnrTestMode() const { return m_nnrDiagnostics.testMode; }
    int nnrOutputMode() const { return m_nnrDiagnostics.outputMode; }
    QString nnrModelSource() const;
    // R-R3-40: while a limit is in force the status is its plain reason, so
    // a remote GUI too old to know nnrLimit still reads why its model
    // changed. Otherwise the receiver's own explanation.
    QString nnrStatus() const
    {
        return m_nnrLimit != 0 ? nnrLimitText() : m_nnrDiagnostics.explanation;
    }
    QString nnrLastError() const { return m_nnrLastError; }
    bool applyStationNnrDiagnostic(const QByteArray& name, const QVariant& value);
    void reportNnrEditResult(const QString& reason) { setNnrLastError(reason); }

    // R-R3-40: the runtime NNR limit (NnrLimit: 0 none, 1 Standard only,
    // 2 off). Set by the Core when this receiver cannot keep up, and on a
    // remote GUI by the station mirror. Never saved: the operator's saved
    // choice (nnrModelSlot, activeNr) is untouched while it is in force.
    QString nnrLoadWarning() const { return m_nnrLoadWarning; }
    void setNnrLoadWarning(const QString& warning);
    int nnrLimit() const { return m_nnrLimit; }
    void setNnrLimit(int limit);
    // The plain-English reason for the limit, empty when there is none. A
    // limit that arrived through the station mirror names the Core
    // computer; one set here names this computer.
    QString nnrLimitText() const
    {
        return nnrLimitExplanation(m_nnrLimit, m_nnrLimitFromCore ? NnrLimitSite::CoreComputer
                                                                  : NnrLimitSite::ThisComputer, nnrModelSlot());
    }
    // The operator asks to try the saved choice again ("Try again").
    // Emits nnrRetryRequested; the session owner clears the limit.
    void requestNnrRetry();

    // Set identity before restore; the stable slice id is never a tab index.
    void setSettingsRadioIdentity(const QString& mac);
    QString settingsRadioIdentity() const { return m_settingsRadioMac; }
    QString nnrSettingsPrefix() const;
    void saveNnrSettings() const;
    void restoreNnrSettings();
    /// Copy the noise-reduction setup (which reducer is on, and that
    /// family's knobs, including NNR suppression) from `source`.
    void copyNoiseReductionFrom(const SliceModel& source);
    /// A new receiver's copy of `source` (JJ's ruling, 2026-11-05): filter,
    /// AGC with Auto AGC and its offset, noise blanker, noise reduction,
    /// squelch, tune step and AF gain. Frequency and mode are the caller's,
    /// set first so the filter is taken for the right mode. Lock, mute, RIT
    /// and XIT are not copied. Writes nothing to the store.
    void copyReceiverSettingsFrom(const SliceModel& source);
    /// Makes this slice's per-mode filter memory on `band` what `source` has
    /// there, so the first mode change gives the filter it would on `source`.
    /// A mode `source` has no memory of loses this slice's too, and gets the
    /// mode's default as it would on `source`. Other bands are left alone.
    void copyFilterMemoryFrom(const SliceModel& source, NereusSDR::Band band);


    // NR1
    int    nr1Taps()    const { return m_nr1Taps; }
    void   setNr1Taps(int v);
    int    nr1Delay()   const { return m_nr1Delay; }
    void   setNr1Delay(int v);
    double nr1Gain()    const { return m_nr1Gain; }
    void   setNr1Gain(double v);
    double nr1Leakage() const { return m_nr1Leakage; }
    void   setNr1Leakage(double v);
    NereusSDR::NrPosition nr1Position() const { return m_nr1Position; }
    void                  setNr1Position(NereusSDR::NrPosition p);

    // NR2
    NereusSDR::EmnrGainMethod nr2GainMethod() const { return m_nr2GainMethod; }
    void                      setNr2GainMethod(NereusSDR::EmnrGainMethod v);
    NereusSDR::EmnrNpeMethod  nr2NpeMethod()  const { return m_nr2NpeMethod; }
    void                      setNr2NpeMethod(NereusSDR::EmnrNpeMethod v);
    double nr2TrainT1()     const { return m_nr2TrainT1; }
    void   setNr2TrainT1(double v);
    double nr2TrainT2()     const { return m_nr2TrainT2; }
    void   setNr2TrainT2(double v);
    bool   nr2AeFilter()    const { return m_nr2AeFilter; }
    void   setNr2AeFilter(bool v);
    NereusSDR::NrPosition nr2Position() const { return m_nr2Position; }
    void                  setNr2Position(NereusSDR::NrPosition p);
    bool   nr2Post2Run()    const { return m_nr2Post2Run; }
    void   setNr2Post2Run(bool v);
    double nr2Post2Level()  const { return m_nr2Post2Level; }
    void   setNr2Post2Level(double v);
    double nr2Post2Factor() const { return m_nr2Post2Factor; }
    void   setNr2Post2Factor(double v);
    double nr2Post2Rate()   const { return m_nr2Post2Rate; }
    void   setNr2Post2Rate(double v);
    int    nr2Post2Taper()  const { return m_nr2Post2Taper; }
    void   setNr2Post2Taper(int v);

    // NR3
    NereusSDR::NrPosition nr3Position() const { return m_nr3Position; }
    void                  setNr3Position(NereusSDR::NrPosition p);
    bool   nr3UseDefaultGain() const { return m_nr3UseDefaultGain; }
    void   setNr3UseDefaultGain(bool v);

    // NR4
    double nr4Reduction()  const { return m_nr4Reduction; }
    void   setNr4Reduction(double v);
    double nr4Smoothing()  const { return m_nr4Smoothing; }
    void   setNr4Smoothing(double v);
    double nr4Whitening()  const { return m_nr4Whitening; }
    void   setNr4Whitening(double v);
    double nr4Rescale()    const { return m_nr4Rescale; }
    void   setNr4Rescale(double v);
    double nr4PostThresh() const { return m_nr4PostThresh; }
    void   setNr4PostThresh(double v);
    NereusSDR::SbnrAlgo nr4Algo() const { return m_nr4Algo; }
    void                setNr4Algo(NereusSDR::SbnrAlgo v);

    // DFNR
    double dfnrAttenLimit()     const { return m_dfnrAttenLimit; }
    void   setDfnrAttenLimit(double v);
    double dfnrPostFilterBeta() const { return m_dfnrPostFilterBeta; }
    void   setDfnrPostFilterBeta(double v);

    // ── Receive plugin (FX) — receive plugins plan Task 7 ──────────────────
    // Not Q_PROPERTYs on purpose: the station link mirrors every
    // Q_PROPERTY, and remote plugin control is phase 2 (design 4.6), which
    // adds them with their MirrorPolicy entries. Saved with the slice,
    // band-agnostic: RxPluginId, RxPluginOn ("True"/"False"), and under
    // rxPluginStateKey the state (base64).
    // The plugin's identifier ("vst3:<class id>"); empty for none.
    QString rxPluginId() const { return m_rxPluginId; }
    void setRxPluginId(const QString& id);
    bool rxPluginOn() const { return m_rxPluginOn; }
    void setRxPluginOn(bool on);
    // The plugin's own saved state (AudioPlugin::saveState).
    QByteArray rxPluginState() const { return m_rxPluginState; }
    void setRxPluginState(const QByteArray& state);
    // Where the state is saved. Not a Slice key: the Core sends those to
    // every device, and only the computer running the plugin reads this. By
    // plugin, so a device layout that brings the slice another plugin does
    // not hand it this one's state.
    static QString rxPluginStateKey(int sliceIndex, const QString& pluginId);

    // What the slot is doing, set by RxPluginController (not saved).
    enum class RxPluginStatus {
        None,          // no plugin chosen
        Off,           // chosen and loaded, FX off
        On,            // running
        Bypassed,      // loaded and on, but bypassed; rxPluginStatusText says why
        NotInstalled,  // chosen, not installed on this Core (design V12)
        Unavailable,   // cannot run here; rxPluginStatusText says why
        Loading,       // chosen, its load about to start or running
        Skipped,       // its last start never finished (PluginLoadGuard)
    };
    RxPluginStatus rxPluginStatus() const { return m_rxPluginStatus; }
    QString rxPluginStatusText() const { return m_rxPluginStatusText; }
    // The plugin's display name and maker, when loaded or known.
    QString rxPluginName() const { return m_rxPluginName; }
    QString rxPluginVendor() const { return m_rxPluginVendor; }
    void setRxPluginStatus(RxPluginStatus status, const QString& text,
                           const QString& name, const QString& vendor);

    // BNR + MNR
    double bnrStrength() const { return m_bnrStrength; }
    void   setBnrStrength(double v);
    double mnrStrength() const { return m_mnrStrength; }
    void   setMnrStrength(double v);
    double mnrOversub()  const { return m_mnrOversub; }
    void   setMnrOversub(double v);
    double mnrFloor()    const { return m_mnrFloor; }
    void   setMnrFloor(double v);
    double mnrAlpha()    const { return m_mnrAlpha; }
    void   setMnrAlpha(double v);
    double mnrBias()     const { return m_mnrBias; }
    void   setMnrBias(double v);
    double mnrGsmooth()  const { return m_mnrGsmooth; }
    void   setMnrGsmooth(double v);

    bool   snbEnabled()      const { return m_snbEnabled; }
    void   setSnbEnabled(bool v);

    bool   anfEnabled()      const { return m_anfEnabled; }
    void   setAnfEnabled(bool v);
    // The automatic notch's tuning, per slice. Gain and leakage are raw
    // WDSP values (ControlRanges::kAnfGain and kAnfLeak scale the controls).
    int    anfTaps()    const { return m_anfTaps; }
    void   setAnfTaps(int v);
    int    anfDelay()   const { return m_anfDelay; }
    void   setAnfDelay(int v);
    double anfGain()    const { return m_anfGain; }
    void   setAnfGain(double v);
    double anfLeakage() const { return m_anfLeakage; }
    void   setAnfLeakage(double v);
    NereusSDR::NrPosition anfPosition() const { return m_anfPosition; }
    void   setAnfPosition(NereusSDR::NrPosition p);

    // NB1 / NB2 tuning: per-slice storage, stream-shared behaviour (mirrored
    // by RadioModel across slicesOnStream). SNB tuning: genuinely per slice.
    // See the Q_PROPERTY block for the WDSP residency that settles the split.
    int    nb1Threshold()    const { return m_nb1Threshold; }
    void   setNb1Threshold(int v);
    double nb1TransitionMs() const { return m_nb1TransitionMs; }
    void   setNb1TransitionMs(double v);
    double nb1LeadMs()       const { return m_nb1LeadMs; }
    void   setNb1LeadMs(double v);
    double nb1LagMs()        const { return m_nb1LagMs; }
    void   setNb1LagMs(double v);
    int    nb2Mode()         const { return m_nb2Mode; }
    void   setNb2Mode(int v);
    double snbK1()           const { return m_snbK1; }
    void   setSnbK1(double v);
    double snbK2()           const { return m_snbK2; }
    void   setSnbK2(double v);
    int    snbOutputBandwidthHz() const { return m_snbOutputBandwidthHz; }
    void   setSnbOutputBandwidthHz(int v);

    bool   apfEnabled()      const { return m_apfEnabled; }
    void   setApfEnabled(bool v);

    int    apfTuneHz()       const { return m_apfTuneHz; }
    void   setApfTuneHz(int hz);
    int    apfType()         const { return m_apfType; }
    void   setApfType(int type);
    int    apfBandwidthHz()  const { return m_apfBandwidthHz; }
    void   setApfBandwidthHz(int hz);
    int    apfGain()         const { return m_apfGain; }
    void   setApfGain(int gain);

    bool   binauralEnabled() const { return m_binauralEnabled; }
    void   setBinauralEnabled(bool v);

    int    fmCtcssMode()     const { return m_fmCtcssMode; }
    void   setFmCtcssMode(int mode);

    double fmCtcssValueHz()  const { return m_fmCtcssValueHz; }
    void   setFmCtcssValueHz(double hz);

    int    fmOffsetHz()      const { return m_fmOffsetHz; }
    void   setFmOffsetHz(int hz);

    FmTxMode fmTxMode()        const { return m_fmTxMode; }
    void   setFmTxMode(FmTxMode mode);

    bool   fmReverse()       const { return m_fmReverse; }
    void   setFmReverse(bool v);

    int    diglOffsetHz()    const { return m_diglOffsetHz; }
    void   setDiglOffsetHz(int hz);

    int    diguOffsetHz()    const { return m_diguOffsetHz; }
    void   setDiguOffsetHz(int hz);

    int    rttyMarkHz()      const { return m_rttyMarkHz; }
    void   setRttyMarkHz(int hz);

    int    rttyShiftHz()     const { return m_rttyShiftHz; }
    void   setRttyShiftHz(int hz);

    // ---- RIT helper ----
    // Effective receive frequency = base frequency + RIT offset (when enabled).
    // This is the frequency fed to the WDSP shift path for demodulation.
    // RIT is a demodulation offset, NOT a VFO/hardware frequency change.
    // From Thetis console.cs — RIT applies a receive-side offset without
    // retuning the hardware VFO.
    double effectiveRxFrequency() const {
        return m_frequency + (m_ritEnabled ? static_cast<double>(m_ritHz) : 0.0);
    }

    /// VFO + RIT + the active mode's DIG click-tune offset: the complete
    /// demodulated RF origin, matching what RadioModel::composedShiftHz feeds
    /// WDSP as the notch shift. effectiveRxFrequency() deliberately omits the
    /// DIG term and every existing caller depends on that, so this is a
    /// separate accessor rather than a change to it.
    ///
    /// Codex review of PR #313: +TNF placed its notch from
    /// effectiveRxFrequency() while the passband being listened to is based on
    /// VFO + RIT + DIG, so in DIGU/DIGL the notch was displaced by exactly the
    /// configured offset.
    ///
    /// R-CW-23: in CWU and CWL the CW receive shift (cwShiftHz) is part of
    /// it too, the same term composedShiftHz adds, so the receiver sits one
    /// pitch below the dial in CWU (above it in CWL) and a carrier on the
    /// dial is heard at the pitch.
    double demodulatedRxFrequency() const {
        double hz = effectiveRxFrequency();
        if (m_dspMode == DSPMode::DIGL) {
            hz += static_cast<double>(m_diglOffsetHz);
        } else if (m_dspMode == DSPMode::DIGU) {
            hz += static_cast<double>(m_diguOffsetHz);
        }
        hz += cwShiftHz();
        return hz;
    }

    /// R-CW-23: the CW receive shift, minus the station CW pitch in CWU,
    /// plus it in CWL, 0 in every other mode. The pitch is
    /// stationCwPitchHz() (on a remote window the Core's CWPitch), so every
    /// client computes the Core's value. Thetis tunes the DDC by this term
    /// (console.cs:31826-31838 [v2.10.3.15]); NereusSDR puts it in the WDSP
    /// shift instead and the DDC stays where it is.
    double cwShiftHz() const;

    /// R-CW-24 (D5): where a passband drawer puts filter offset 0: the dial
    /// plus cwShiftHz(). The filter numbers stay baseband, centered on the
    /// pitch, so a CW passband drawn from here straddles the dial. A drag
    /// converts back by subtracting it before setFilter. The VFO line and
    /// TX marker stay on frequency().
    double passbandOriginHz() const { return m_frequency + cwShiftHz(); }

    /// R-CW-28 (D8): recenters a CW filter on pitchHz keeping its width
    /// (CWU on +pitch, CWL on -pitch), then slides it off the image limit, as
    /// Thetis's CWPitch setter does (console.cs:18230-18265 [v2.10.3.15]).
    /// Any other mode is unchanged.
    static void recenterCwFilterOnPitch(int& low, int& high, DSPMode mode, int pitchHz);

    /// R-CW-28 (D8): every stored per-band CW filter of every slice
    /// (Slice<N>/Band<b>/ModeCWU|ModeCWL/FilterLow|FilterHigh, and the
    /// legacy Slice<N>/Band<b>/FilterLow|FilterHigh pair where that band's
    /// DspMode is CW) recentered by recenterCwFilterOnPitch. Writes AppSettings, so
    /// only the side that owns the settings (a local radio or the Core)
    /// calls it.
    static void recenterStoredCwFilters(int oldPitchHz, int newPitchHz);

    // ---- Per-mode filter presets ----
    // Returns the F5 (default) filter low/high for a given mode.
    // Ported from Thetis console.cs:5180-5575 InitFilterPresets.
    static std::pair<int, int> defaultFilterForMode(DSPMode mode);

    // Returns the full ordered filter preset list for the given mode.
    // Source of truth: InitFilterPresets() table (Thetis console.cs:5180-5575 [v2.10.3.13]).
    // Each pair is (low_hz, high_hz) relative to the carrier.
    static QList<std::pair<int, int>> presetsForMode(DSPMode mode);

    // Returns the 5-6 most-common filter presets for the given mode,
    // matching Thetis main-panel filter buttons (compact subset of presetsForMode).
    static QList<std::pair<int, int>> commonPresetsForMode(DSPMode mode);

    // Returns human-readable mode name (e.g., DSPMode::LSB → "LSB")
    static QString modeName(DSPMode mode);

    // Returns DSPMode from name string (e.g., "LSB" → DSPMode::LSB)
    static DSPMode modeFromName(const QString& name);

    // ── Phase 3G-10 Stage 2: per-slice-per-band persistence ──────────────────
    //
    // Key namespace (see AppSettings.h §Per-slice-per-band DSP state):
    //   Per-band DSP: Slice<N>/Band<key>/AgcThreshold  etc.
    //   Session state: Slice<N>/Locked  etc.
    //
    // saveToSettings(band):
    //   Writes per-band DSP keys and session-state keys to AppSettings.
    //   Does NOT call AppSettings::save() — caller is responsible for flushing.
    //
    // restoreFromSettings(band):
    //   Reads per-band DSP keys and session-state keys from AppSettings.
    //   Missing keys fall back to current SliceModel defaults (no change).
    //
    // migrateLegacyKeys():
    //   One-shot migration. Checks for the legacy "VfoFrequency" flat key.
    //   If found, migrates to Slice0/Band<current>/... using the persisted
    //   frequency to derive the band. Then removes all legacy Vfo* keys.
    //   Call once on startup, before restoreFromSettings().
    //
    // Returns true iff the per-band AppSettings namespace for this slice
    // has any persisted state for `band` (probes the DspMode key).
    // Used by RadioModel::onBandButtonClicked (#118) to decide whether a
    // band click should seed defaults or restore last-used state.
    bool hasSettingsFor(Band band) const;

    // What this slice's per-band memory holds for `band`, as a band restore
    // would read it: nullopt when the frequency or mode was never saved. The
    // filter is 0 to 0 when none is saved for that mode.
    struct SavedBandSpot {
        double  frequencyHz{0.0};
        DSPMode mode{DSPMode::USB};
        int     filterLow{0};
        int     filterHigh{0};
    };
    std::optional<SavedBandSpot> savedBandSpot(Band band) const;

    // R-R3-49: the sample rate saved for this receiver, on every band, or 0
    // when none is saved or the saved value is not a positive integer. Settings
    // from before it had one rate supply the rate of the band it was last on.
    // Reads settings only; changes nothing. RadioModel reads it before a bind
    // makes the slice adopt its stream's rate.
    int savedSampleRateHz() const;

    // A band change's restore: everything restoreFromSettings brings back,
    // except the tune step. One step per slice on every band (JJ's ruling,
    // 2026-11-05), so a band change leaves the step the slice is on, even when
    // a newer step has not reached the settings yet.
    void restoreFromSettingsForBandChange(NereusSDR::Band band);

    // Immutable per-band values, in save order; excludes session/NNR state.
    // RadioModel retains these until its existing coalesced save runs.
    QList<QPair<QString, QVariant>> captureBandSettings(Band band) const;
    void saveToSettings(NereusSDR::Band band);
    std::optional<int> storedAgcThreshold(NereusSDR::Band band) const;
    // Fresh creation that is not a new receiver passes false after its
    // creator/station VFO seed (a new receiver does not come here at all):
    // frequency, DSP mode, filter and sample rate stay with that seed and
    // its effective DDC. Receiver
    // preferences, including Locked, still restore; the lock cannot veto
    // the seed because it is restored afterwards. Existing callers retain
    // full tuning restoration, including layout hydration. RIT and XIT
    // restore only with full tuning: fresh creation decides them itself
    // (RadioModel::addSliceImpl).
    void restoreFromSettings(NereusSDR::Band band, bool restoreTuning = true);

    // The RIT and XIT half of a full restore, for fresh creation that is not
    // a new receiver: the window's starting slice at connect, and any other
    // caller that did not say the slice is new.
    void restoreRitXitFromSettings();

    // Removes this letter's saved RIT and XIT, so a new receiver on a used
    // letter leaves what a never-used letter has. Without this a receiver
    // that saves nothing of its own gets the old offsets back at next start.
    void forgetSavedRitXit();

    // Seed a manifest-validated receive descriptor while its Local RadioModel
    // is completely offline.  This is intentionally narrower than the normal
    // setters: it restores ordinary legacy preferences, then makes the
    // manifest frequency/mode and that mode's filter authoritative without
    // signals, wire commands, DSP work, or RADE channel construction.
    //
    // A parentless SliceModel is refused.  It cannot prove the Local role or
    // that no RadioModel-owned receive resources are live, including in unit
    // tests; exercise this path with an offline Local RadioModel parent.
    bool restoreReceiveState(double frequencyHz, NereusSDR::DSPMode mode,
                             std::optional<Band> transverterBand = std::nullopt);

    static void migrateLegacyKeys();

    // Reads the persisted "last band" marker for this slice index from
    // AppSettings (Slice<N>/LastBand). saveToSettings(band) writes this
    // every time it runs, so on next startup the caller can restore the
    // user's actual last-used band rather than falling back to the
    // panadapter's default. Returns std::nullopt when the key is absent
    // (fresh install, or pre-LastBand settings file). Static so RadioModel
    // can read it before any SliceModel exists.
    static std::optional<NereusSDR::Band> loadLastBandFromSettings(int sliceIndex);

    // Load band-agnostic slice settings (e.g. VAX channel) from AppSettings.
    // Called on startup when no specific band context is needed. Does NOT
    // restore per-band DSP state — use restoreFromSettings(band) for that.
    void loadFromSettings();
    // The VAX channel and output route half of loadFromSettings.
    void loadAudioRoutingFromSettings();

    // ── Phase 3O VAX routing ──────────────────────────────────────────────────
    // VAX routing (Phase 3O) — 0=Off, 1..4=VAX channel.
    int vaxChannel() const { return m_vaxChannel.load(std::memory_order_acquire); }
    void setVaxChannel(int ch);

    // R-R3-44: where setVaxChannel() keeps the channel. Unset (a local
    // window), it writes Slice<N>/VaxChannel as before. Set, it calls the
    // store instead and writes no setting: a remote window's RadioModel
    // installs one on every slice, because the Core's Slice<N>/VaxChannel
    // is the Core computer's VAX, not this one's. Owner thread.
    using VaxChannelStore = std::function<void(int sliceIndex, int channel)>;
    void setVaxChannelStore(VaxChannelStore store);

    // ── R-R3-45: speakers or headphones (VAX design 6.2) ─────────────────────
    // Speakers by default. Atomic so the audio thread reads it without a
    // lock. setOutputRoute persists Slice<N>/OutputRoute ("Speakers" or
    // "Headphones") and emits on change; restoreOutputRoute reads it back
    // (an unknown value means speakers).
    OutputRoute outputRoute() const
    {
        return static_cast<OutputRoute>(m_outputRoute.load(std::memory_order_acquire));
    }
    void setOutputRoute(OutputRoute route);
    void restoreOutputRoute();
    // R-R3-45: whether setOutputRoute() writes Slice<N>/OutputRoute. True
    // (the default) for a local slice. A remote window's RadioModel sets it
    // false: the route is the Core's slice property, mirrored both ways, and
    // the Core saves and restores it. Owner thread.
    void setOutputRoutePersisted(bool persisted) { m_outputRoutePersisted = persisted; }
    static QString outputRouteSettingValue(OutputRoute route);

    // ── Phase 3J-2 Task D5: per-slice live SNR (NereusSDR-native) ──
    // NaN sentinel means "no SNR available." setSnrDb() emits
    // snrDbChanged only on actual change: NaN -> NaN is a no-op,
    // numeric -> identical-numeric is a no-op, NaN -> numeric and
    // numeric -> NaN both emit (signal-acquired / signal-lost events).
    double snrDb() const { return m_snrDb; }
    void setSnrDb(double db);

    // ── 2026-05-11 bench: last RADE-decoded speaker callsign ────────────────
    // See Q_PROPERTY comment above for full semantics.
    QString lastRadeRxCallsign() const { return m_lastRadeRxCallsign; }
    void setLastRadeRxCallsign(const QString& callsign);

    // R-DV-06: the grid square of the station lastRadeRxCallsign names, when
    // NORA V2, PACE V1 or MONDRIAN gave one; empty otherwise. The Core's
    // RadioModel sets it, in a remote window the Core's value as mirrored;
    // so for the two below.
    QString lastDigitalVoiceGrid() const { return m_lastDigitalVoiceGrid; }
    void setLastDigitalVoiceGrid(const QString& grid);

    // What the operator should know about sending in NORA V2, PACE V1 or
    // MONDRIAN: "NORA V2 cannot send your callsign." when that is so, empty
    // otherwise.
    QString digitalVoiceNotice() const { return m_digitalVoiceNotice; }
    void setDigitalVoiceNotice(const QString& notice);

    // R-DV-17: the slice is in MONDRIAN and its small model is the one open.
    // False while a model opens.
    bool mondrianLite() const { return m_mondrianLite; }
    void setMondrianLite(bool lite);

public slots:
    // Phase 3P-I-a T13 — refresh cached antenna values from AlexController
    // for the given band. Called by RadioModel on
    // AlexController::antennaChanged for the current band so VFO Flag /
    // RxApplet button labels stay in sync when the user edits the per-band
    // grid in Setup. Relies on AlexController::setTxAnt being idempotent
    // (no signal on equal value) to avoid a feedback loop with the T12
    // slice→AlexController write path. The receive side takes the slice's
    // remembered jack for the band before the band's row, and is not a pick.
    //
    // Issue #257: when the per-band AlexController state has rxOnlyAnt != 0
    // (user picked EXT1 / EXT2 / BYPS / XVTR), the indicator must show the
    // SKU-specific RX-only label instead of "ANT1/2/3" (which would lie
    // about the actual radio routing). The optional SkuUiProfile parameter
    // carries the per-SKU label trio; nullptr keeps the prior ANT-only
    // behavior for callers that have no SKU context.
    void refreshAntennasFromAlex(const NereusSDR::AlexController& alex,
                                 NereusSDR::Band band,
                                 const NereusSDR::SkuUiProfile* sku = nullptr);

signals:
    void nnrDiagnosticsRequested(int testMode, int outputMode);
    void frequencyChanged(double freq);
    // Phase 3P-II Task 64: emitted when frequency crosses a ham-band boundary.
    // Uses Band::bandFromFrequency(freq) to detect crossings; emits once per
    // distinct Band change. Consumed by MainWindow to notify PgxlConnection.
    void bandChanged(NereusSDR::Band newBand);
    /// The slice is on another transverter, or on none (-1).
    void transverterSlotChanged(int slot);
    // Remote Daemon R2 Task 12: per-slice S-meter readings changed.
    void signalStrengthDbmChanged(double dbm);
    void signalPeakDbmChanged(double dbm);
    void signalAverageDbmChanged(double dbm);
    // Parity Task 15: the ADC and AGC readings changed.
    void adcPeakDbfsChanged(double dbfs);
    void adcAverageDbfsChanged(double dbfs);
    void agcGainDbChanged(double db);
    void agcPeakDbChanged(double db);
    void agcAverageDbChanged(double db);
    // Parity Task 16: minNotchWidthHz changed.
    void minNotchWidthHzChanged(double hz);
    /// The frequency, diversity phase or gain moved the pattern.
    void diversityPatternChanged(const QString& pattern);
    /// The RADE decoder gained or lost sync.
    void radeSyncedChanged(bool synced);
    /// The RADE decoder reported a new frequency offset (Hz).
    void radeFreqOffsetHzChanged(double hz);
    void radeVersionHintChanged(const QString& hint);
    void radeReceivePolicyChanged(int policy);
    void radeDetectedModeChanged(const QString& mode);
    /// Why this RADE slice has no working decoder changed (empty: none).
    void radeReasonChanged(const QString& reason);
    /// The RX meter readings' measurement time moved.
    void meterReadingNsChanged(qint64 ns);
    void stationAutoAgcNoiseFloorChanged();
    void dspModeChanged(NereusSDR::DSPMode mode);
    void filterChanged(int low, int high);
    void agcModeChanged(NereusSDR::AGCMode mode);
    void rxLevelerModeChanged(NereusSDR::RxLevelerMode mode);
    void rxLevelerTargetDbChanged(int dB);
    void rxLevelerMaxBoostDbChanged(int dB);
    void rxLevelerAttackMsChanged(int ms);
    void rxLevelerReleaseMsChanged(int ms);
    void rxLevelerMaxCutDbChanged(int dB);
    void rxLevelerGainDbChanged(double dB);
    void stepHzChanged(int hz);
    void afGainChanged(int gain);
    void rfGainChanged(int gain);
    void rxAntennaChanged(const QString& ant);
    void rxJackChanged(RxJack jack);
    /// The operator picked `jack` for this slice, whether or not it was on
    /// it already. A band change or an Antenna Control edit is not a pick.
    void rxJackPicked(RxJack jack);
    void receiveConflictChanged();
    void txAntennaChanged(const QString& ant);
    void activeChanged(bool active);
    void txSliceChanged(bool tx);

    // ── Phase 3F Sub-Epic A: multi-panadapter / multi-slice identity ────────────
    void chainIndexChanged(int idx);
    void ddcIndexChanged(int ddc);
    void streamIndexChanged(int idx);      // Phase 3F Sub-Epic I
    void streamCtunPinnedChanged(bool pinned);
    void streamEpochChanged(quint64 epoch);
    void shiftOffsetHzChanged(double hz);  // Phase 3F Sub-Epic I
    void panKeyChanged(const QString& key);  // Phase 3F multi-pan routing
    void sampleRateHzChanged(int hz);
    void diversityEnabledChanged(bool on);
    void diversityPhaseDegChanged(double deg);     // Phase 3F Sub-Epic G T2
    void diversityGainDbChanged(double db);         // Phase 3F Sub-Epic G T2
    void diversityFineNullEnabledChanged(bool on);  // Phase 3F Sub-Epic G T2
    void widebandExtensionRequestedChanged(bool on);
    void psPausedChanged(bool paused);

    // ── Phase 3G-10 Stage 1 stubs ──
    void lockedChanged(bool v);
    void mutedChanged(bool v);
    void audioPanChanged(double pan);
    void ssqlEnabledChanged(bool v);
    void ssqlThreshChanged(double dB);
    void amsqEnabledChanged(bool v);
    void amsqThreshChanged(double dB);
    void fmsqEnabledChanged(bool v);
    void fmsqThreshChanged(double dB);
    void agcThresholdChanged(int dBu);
    void agcHangChanged(int ms);
    void agcSlopeChanged(int dB);
    void agcAttackChanged(int ms);
    void agcDecayChanged(int ms);
    void autoAgcEnabledChanged(bool on);
    void autoAgcOffsetChanged(double dB);
    void agcFixedGainChanged(int dB);
    void agcHangThresholdChanged(int val);
    void agcMaxGainChanged(int dB);
    void ritEnabledChanged(bool v);
    void ritHzChanged(int hz);
    void xitEnabledChanged(bool v);
    void xitHzChanged(int hz);
    void nbModeChanged(NereusSDR::NbMode v);
    // NR signals (Sub-epic C-1)
    void activeNrChanged(NereusSDR::NrSlot slot);
    void nnrModelSlotChanged(int value);
    void nnrMaskFloorDbChanged(double value);
    void nnrPositionChanged(NereusSDR::NrPosition value);
    void nnrAlphaChanged(double value);
    void nnrAlphaKneeDbChanged(double value);
    void nnrTauSecondsChanged(double value);
    void nnrMaxGainDbChanged(double value);
    void nnrAttackMsChanged(double value);
    void nnrReleaseMsChanged(double value);
    void nnrConfigurationChanged();
    void nnrDiagnosticsChanged();
    void nnrLastErrorChanged();
    void nnrEditRejected(const QString& reason);
    void nnrLoadWarningChanged(const QString& warning);
    void nnrLimitChanged(int limit);
    // The operator wants the saved NNR choice back: "Try again", or choosing
    // a model while a limit is in force.
    void nnrRetryRequested();
    // Fix wave I3: setActiveNr() was refused (for example NR3 on a Core with
    // no NR3 model). The active reducer is unchanged; the reason is plain
    // words for the operator.
    void nrSelectionRefused(const QString& reason);
    // Slice control plan Task 5: isReadOnlyListener() changed.
    void readOnlyListenerChanged(bool readOnly);
    // Slice control plan Task 5: a change was held back because this window
    // only listens to the slice; `reason` is the Core's listener words.
    void listenerWriteHeld(const QString& reason);

    void nr1TapsChanged(int v);
    void nr1DelayChanged(int v);
    void nr1GainChanged(double v);
    void nr1LeakageChanged(double v);
    void nr1PositionChanged(NereusSDR::NrPosition v);
    void nr2GainMethodChanged(NereusSDR::EmnrGainMethod v);
    void nr2NpeMethodChanged(NereusSDR::EmnrNpeMethod v);
    void nr2TrainT1Changed(double v);
    void nr2TrainT2Changed(double v);
    void nr2AeFilterChanged(bool v);
    void nr2PositionChanged(NereusSDR::NrPosition v);
    void nr2Post2RunChanged(bool v);
    void nr2Post2LevelChanged(double v);
    void nr2Post2FactorChanged(double v);
    void nr2Post2RateChanged(double v);
    void nr2Post2TaperChanged(int v);
    void nr3PositionChanged(NereusSDR::NrPosition v);
    void nr3UseDefaultGainChanged(bool v);
    void nr4ReductionChanged(double v);
    void nr4SmoothingChanged(double v);
    void nr4WhiteningChanged(double v);
    void nr4RescaleChanged(double v);
    void nr4PostThreshChanged(double v);
    void nr4AlgoChanged(NereusSDR::SbnrAlgo v);
    void dfnrAttenLimitChanged(double v);
    void dfnrPostFilterBetaChanged(double v);
    // Receive plugin (FX), plan Task 7.
    void rxPluginIdChanged(const QString& id);
    void rxPluginOnChanged(bool on);
    void rxPluginStateChanged();
    void rxPluginStatusChanged();
    void bnrStrengthChanged(double v);
    void mnrStrengthChanged(double v);
    void mnrOversubChanged(double v);
    void mnrFloorChanged(double v);
    void mnrAlphaChanged(double v);
    void mnrBiasChanged(double v);
    void mnrGsmoothChanged(double v);
    void snbEnabledChanged(bool v);
    void anfEnabledChanged(bool v);
    void anfTapsChanged(int v);
    void anfDelayChanged(int v);
    void anfGainChanged(double v);
    void anfLeakageChanged(double v);
    void anfPositionChanged(NereusSDR::NrPosition v);
    void nb1ThresholdChanged(int v);
    void nb1TransitionMsChanged(double v);
    void nb1LeadMsChanged(double v);
    void nb1LagMsChanged(double v);
    void nb2ModeChanged(int v);
    void snbK1Changed(double v);
    void snbK2Changed(double v);
    void snbOutputBandwidthHzChanged(int v);
    void apfEnabledChanged(bool v);
    void apfTuneHzChanged(int hz);
    void apfTypeChanged(int type);
    void apfBandwidthHzChanged(int hz);
    void apfGainChanged(int gain);
    void binauralEnabledChanged(bool v);
    void fmCtcssModeChanged(int mode);
    void fmCtcssValueHzChanged(double hz);
    void fmOffsetHzChanged(int hz);
    void fmTxModeChanged(NereusSDR::FmTxMode mode);
    void fmReverseChanged(bool v);
    void diglOffsetHzChanged(int hz);
    void diguOffsetHzChanged(int hz);
    void rttyMarkHzChanged(int hz);
    void rttyShiftHzChanged(int hz);

    // ── Phase 3O VAX routing ──────────────────────────────────────────────────
    void vaxChannelChanged(int ch);

    // ── R-R3-45: speakers or headphones ──
    void outputRouteChanged(NereusSDR::SliceModel::OutputRoute route);

    // ── Phase 3J-2 Task D5: live SNR (NereusSDR-native) ──
    void snrDbChanged(double db);

    // ── 2026-05-11 bench: RADE speaker callsign ──
    void lastRadeRxCallsignChanged(const QString& callsign);
    void lastDigitalVoiceGridChanged(const QString& grid);
    void digitalVoiceNoticeChanged(const QString& notice);
    void mondrianLiteChanged(bool lite);

private:
    friend class RadioModel;
    friend class BandStackController;
    friend class NewSliceDefaults;
    std::optional<int> pendingMaxGain(Band band) const;
    void setFrequencyIgnoringBandPlan(double freq, std::optional<Band> memory = std::nullopt);
    // Shows and uses `jack` without it being a pick: nothing is remembered.
    void followRxJack(RxJack jack);
    void applyRxJack(RxJack jack, const QString& label);
    void setReceiveConflict(const ReceiveConflict& conflict);
    bool offersRxJack(RxJack jack) const;
    void applyFrequency(double freq, std::optional<Band> memory = std::nullopt);
    void commitTuning(double freq, Band band);
    /// A slice on the air may not go to a transverter; the operator is told.
    bool refusesWhileKeyed(Band band);
    Band memoryForRestore(double frequencyHz) const;
    // Phase 3R Task J3 - resolves the RadeChannel model-path argument
    // used when setDspMode transitions into DSPMode::RADE_U or
    // DSPMode::RADE_L.  Lookup
    // chain: AppSettings "Rade/ModelPath" if set AND the file exists;
    // otherwise the literal "dummy" sentinel.  Librade has weights
    // compiled in per Phase A2b finding, so the model_file argument is
    // logged then discarded in rade_open() and the sentinel form is
    // the conventional way to "ignore the model_file argument and use
    // the built-in weights".  AetherSDR RADEEngine.cpp:34 [@0cd4559]
    // hard-codes the same literal for the same reason.
    QString radeModelPath() const;

    double  m_frequency{14225000.0};     // Default: 14.225 MHz (20m USB)
    Band    m_currentBand{Band::Band20m}; // Moves with m_frequency
    Band    m_announcedBand{Band::Band20m}; // Phase 3P-II Task 64: tracks last emitted band
    quint64 m_tuningRevision{0};
    Band    m_receiverBand{Band::Band20m}; // Slice settings, including separate SWL memories
    // Remote Daemon R2 Task 12: per-slice S-meter reading, dBm. -140.0
    // matches MeterPoller.cpp's smeterDbm / TciServer.cpp's rx1Dbm "no WDSP
    // data yet" fallback.
    double  m_signalStrengthDbm{-140.0};
    double  m_signalPeakDbm{-140.0};
    double  m_signalAverageDbm{-140.0};
    // Parity Task 15: no reading (-400, SliceMeterPump::kNoReadingDbm)
    // until the pump or the mirror writes one.
    double  m_adcPeakDbfs{-400.0};
    double  m_adcAverageDbfs{-400.0};
    double  m_agcGainDb{-400.0};
    double  m_agcPeakDb{-400.0};
    double  m_agcAverageDb{-400.0};
    // Parity Task 16: 0 until a channel (or the Core) gives one.
    double  m_minNotchWidthHz{0.0};
    // The diversityPattern last read or announced, so an input change that
    // leaves the rounded pattern as it was announces nothing.
    mutable QString m_diversityPatternLast;
    // The RADE decoder's sync and frequency offset (radeSynced,
    // radeFreqOffsetHz).
    bool    m_radeSynced{false};
    double  m_radeFreqOffsetHz{0.0};
    QString m_radeVersionHint;
    int m_radeReceivePolicy{0};
    QString m_radeDetectedMode;
    // Why this RADE slice has no working decoder (radeReason).
    QString m_radeReason;
    // When the RX meter readings were measured (meterReadingNs).
    qint64 m_meterReadingNs{0};
    void noteDiversityPatternInputs();
    double  m_stationAutoAgcNoiseFloorDbm{-200.0};
    bool    m_stationAutoAgcNoiseFloorValid{false};
    quint64 m_stationAutoAgcNoiseFloorGeneration{0};
    bool    m_streamCtunPinned{false};
    bool    m_bandViewActive{false};
    bool    m_bandViewFollowsTuning{false};
    quint64 m_streamEpoch{0};
    quint64 m_modeRevision{0};
    quint64 m_modeFilterRevision{0};
    DSPMode m_dspMode{DSPMode::USB};
    // From Thetis console.cs:7516 [v2.10.3.15]:
    //   private bool m_bLimitFiltersToSidebands = false;    //MW0LGE_21k9
    bool    m_limitFiltersToSidebands{false};
    // True only inside setDspModeForNewReceiver.
    bool    m_skipFilterMemory{false};
    int     m_filterLow{100};            // USB default from Thetis F5
    int     m_filterHigh{3000};
    AGCMode m_agcMode{AGCMode::Med};
    // Receive leveler. Off, so an existing receiver sounds as it did.
    // The custom numbers start at the Auto preset (RxLeveler.h).
    RxLevelerMode m_rxLevelerMode{RxLevelerMode::Off};
    int m_rxLevelerTargetDb{RxLeveler::kAutoTargetDb};
    int m_rxLevelerMaxBoostDb{RxLeveler::kAutoMaxBoostDb};
    int m_rxLevelerAttackMs{RxLeveler::kAutoAttackMs};
    int m_rxLevelerReleaseMs{RxLeveler::kAutoReleaseMs};
    int m_rxLevelerMaxCutDb{RxLeveler::kAutoMaxCutDb};
    double m_rxLevelerGainDb{0.0};
    // From Thetis console.cs:1984 [v2.10.3.15]: Thetis starts at tune_step_index = 2 (10 Hz).
    int     m_stepHz{100};               // kTuneStepList[5]; NereusSDR default kept pending maintainer review
    int     m_afGain{50};                // 0-100, maps to 0.0-1.0 volume
    int     m_rfGain{80};                // -20..120, AGC-T / WDSP AGC top (Thetis ptbRF, console.designer.cs:3708-3709 [v2.10.3.15])
    RxJack  m_rxJack{RxJack::Ant1};
    ReceiveConflict m_receiveConflict;
    bool m_applyingStationFrequency{false};
    QString m_rxAntenna{QStringLiteral("ANT1")};  // m_rxJack's name on this radio
    QString m_txAntenna{QStringLiteral("ANT1")};
    bool    m_active{false};
    bool    m_txSlice{false};
    bool    m_txMarkAllowed{true};  // Task 77, ruling 5.4a
    int     m_sliceIndex{0};
    int     m_panId{-1};
    QString m_panKey;                    // Phase 3F: owning pan id ("pan-N")
    int     m_wdspChannelId{-1};

    // ── Phase 3F Sub-Epic A: multi-panadapter / multi-slice identity ────────────
    int     m_chainIndex{0};     // Phase 3F: 0 or 1 on 2-ADC boards; always 0 on 1-ADC
    int     m_ddcIndex{-1};      // Phase 3F: codec-assigned DDC; -1 = unassigned sentinel
    int    m_streamIndex{-1};     // Phase 3F Sub-Epic I: -1 = unbound
    double m_shiftOffsetHz{0.0};  // offset from stream centre
    int     m_sampleRateHz{kDefaultSampleRate};  // Phase 3F: per-slice DDC sample rate; default 192 kHz (NereusSDR::kDefaultSampleRate)
    bool    m_diversityEnabled{false};  // Requested single-owner Diversity state; resource pause keeps it true
    // Phase 3F Sub-Epic G Task 2: per-band diversity tuning. Defaults match
    // a passive reference-receiver setup (no rotation, no gain bias).
    double  m_diversityPhaseDeg{0.0};       // 0..360 deg
    double  m_diversityGainDb{0.0};         // -20..+20 dB
    bool    m_diversityFineNullEnabled{false};
    bool    m_widebandExtensionRequested{false};  // Phase 3F: true when pan zoom exceeds DDC bandwidth; triggers Alex BPF bypass
    bool    m_psPaused{false};  // Phase 3F: true when DDC reclaimed by PureSignal during MOX; UI shows "PS HOLD" pill

    // ── Phase 3G-10 Stage 1 stubs (DSP state, Stage 2 wires to RxChannel) ──
    bool   m_locked{false};           // Neutral default — no Thetis citation needed
    bool   m_muted{false};            // Neutral default — no Thetis citation needed
    double m_audioPan{0.0};           // Neutral default — center pan (−1..+1), no Thetis citation needed
    bool   m_ssqlEnabled{false};      // Neutral default — feature off at start
    double m_ssqlThresh{16.0};        // Slider units 0–100; From Thetis radio.cs:1187 _fSSqlThreshold = 0.16f → 16 in slider scale
    bool   m_amsqEnabled{false};      // Neutral default — feature off at start
    double m_amsqThresh{-150.0};      // From Thetis radio.cs:1164-1165 — rx_squelch_threshold = -150.0f (AM reuses same field)
    bool   m_fmsqEnabled{false};      // Neutral default — feature off at start
    double m_fmsqThresh{0.0};         // From Thetis console.cs:171 [v2.10.3.15] (rx1_fm_squelch_threshold_scroll = 0) and console.Designer.cs:7578 (ptbSquelch.Value = 0): -160..0 squelch slider position; RxChannel::fmsqThresholdForWdsp maps it to WDSP's linear threshold as console.cs:47295-47304 does, so 0 sends 0.01.
    // The placeholder shown before the channel opens is not a gain request.
    // An explicit -20 from settings or a control is a real threshold.
    bool   m_hasAgcThreshold{false};
    // The old slider value is still an actionable request after a gain write.
    bool   m_agcThresholdStale{false};
    // Both controls write WDSP max_gain. Until the lane replies, save
    // whichever control last wrote it, keeping the Setup value separate.
    enum class PendingGain : unsigned char { None, Setup, Rf };
    PendingGain m_pendingGain{PendingGain::None};
    int    m_agcThreshold{-20};       // Thetis default — citation pending Stage 2 gate (no explicit default found in radio.cs AGCThreshold)
    int    m_agcHang{250};            // From Thetis radio.cs:1056-1057 — rx_agc_hang = 250 ms
    int    m_agcSlope{0};             // From Thetis radio.cs:1107-1108 — rx_agc_slope = 0 dB
    int    m_agcAttack{2};            // Thetis default — citation pending Stage 2 gate (AGC attack not exposed as explicit property in radio.cs)
    int    m_agcDecay{250};           // From Thetis radio.cs:1037-1038 — rx_agc_decay = 250 ms
    bool   m_autoAgcEnabled{false};   // From Thetis v2.10.3.13 console.cs:45926 — m_bAutoAGCRX1
    double m_autoAgcOffset{20.0};     // From Thetis v2.10.3.13 setup.designer.cs:38630 — udRX1AutoAGCOffset
    int    m_agcFixedGain{20};        // From Thetis v2.10.3.13 setup.designer.cs:39320 — udDSPAGCFixedGaindB
    int    m_agcHangThreshold{0};     // From Thetis v2.10.3.13 setup.designer.cs:39418 — tbDSPAGCHangThreshold
    int    m_agcMaxGain{90};          // From Thetis v2.10.3.13 setup.designer.cs:39245 — udDSPAGCMaxGaindB
    bool   m_ritEnabled{false};       // Neutral default — no Thetis citation needed
    int    m_ritHz{0};                // Neutral default — zero offset
    bool   m_xitEnabled{false};       // Neutral default — no Thetis citation needed
    int    m_xitHz{0};                // Neutral default — zero offset
    NereusSDR::NbMode   m_nbMode{NereusSDR::NbMode::Off};  // Tri-state: Off/NB/NB2

    // --- NR state (Sub-epic C-1) ---
    // See Thetis console.cs:43297-43450 SelectNR() [v2.10.3.13].
    NereusSDR::NrSlot m_activeNr{NereusSDR::NrSlot::Off};
    NnrSettings m_nnrSettings;
    // CWU and CWL share a preference. Keep the active slot on the existing wire.
    int m_nnrVoiceSlot{m_nnrSettings.modelSlot};
    int m_nnrCwSlot{m_nnrSettings.modelSlot};
    bool usesCwNnrPreference() const
    {
        return m_dspMode == DSPMode::CWU || m_dspMode == DSPMode::CWL;
    }
    NnrDiagnostics m_nnrDiagnostics;
    NnrSettingsApplier m_nnrSettingsApplier;
    NrSelectionApplier m_nrSelectionApplier;
    // Slice control plan Task 5 (see isReadOnlyListener()).
    bool m_readOnlyListener{false};
    QString m_readOnlyListenerReason;
    StationApplyProbe m_stationApplyProbe;
    // setFilter's steps; requestAlreadyChanged marks a request a caller
    // (shiftFilter) has already constrained, so a stored pair that does
    // not move is re-sent.
    void applyFilterRequest(int low, int high, bool requestAlreadyChanged);
    // A setter's check: true (and announced) when `requested` would change
    // the value on a read-only listener outside the Core's own apply.
    template <typename T, typename U>
    bool holdsListenerWrite(const T& current, const U& requested)
    {
        if (!m_readOnlyListener || current == requested) {
            return false;
        }
        return holdForListener();
    }
    QString sampleRateSettingsKey() const;
    // Reads Slice<N>/StepHz, or an older per-band step when that is absent.
    void restoreStepFromSettings(NereusSDR::Band band);
    QString m_settingsRadioMac;
    QString m_nnrLastError;
    QString m_nnrLoadWarning;
    int m_nnrLimit{0};   // R-R3-40 runtime only; see nnrLimit()
    bool m_nnrLimitFromCore{false};   // set by the station mirror; see nnrLimitText()
    void setNnrLastError(const QString& error);


    // NR1: Thetis's NR spinbox defaults as Thetis hands them to
    // SetRXAANRVals (taps 64, delay 16, gain 100 x 1e-6, leak 100 x 1e-3;
    // see ControlRanges.h). Gain and leak are WDSP-domain values.
    int    m_nr1Taps    = static_cast<int>(ControlRanges::kNr1Taps.defaultValue);
    int    m_nr1Delay   = static_cast<int>(ControlRanges::kNr1Delay.defaultValue);
    double m_nr1Gain    = ControlRanges::kNr1Gain.defaultValue;
    double m_nr1Leakage = ControlRanges::kNr1Leak.defaultValue;
    NereusSDR::NrPosition m_nr1Position =
        static_cast<NereusSDR::NrPosition>(ControlRanges::kNrPositionDefault);

    // NR2 — from RxChannel::Nr2Tuning defaults (Task 8 commit 8747ae4),
    // matching Thetis radio.cs:2062-2213, setup.cs:34711-34748 [v2.10.3.13].
    NereusSDR::EmnrGainMethod m_nr2GainMethod = static_cast<NereusSDR::EmnrGainMethod>(
        ControlRanges::kNr2GainMethod.defaultValue);   // Gamma
    NereusSDR::EmnrNpeMethod  m_nr2NpeMethod  = static_cast<NereusSDR::EmnrNpeMethod>(
        ControlRanges::kNr2NpeMethod.defaultValue);    // OSMS
    double m_nr2TrainT1 = -0.5;         // EMNR zetaThresh default (unsigned domain)
    double m_nr2TrainT2 = 0.20;         // EMNR t2 default
    bool   m_nr2AeFilter = ControlRanges::kNr2AeFilter.defaultValue != 0.0;  // rx_nr2_ae_run = 1
    NereusSDR::NrPosition m_nr2Position = NereusSDR::NrPosition::PostAgc;    // radio.cs:2237
    bool   m_nr2Post2Run    = ControlRanges::kNr2Post2Run.defaultValue != 0.0;  // default off
    double m_nr2Post2Level  = 15.0;    // radio.cs:2139  rx_nr2_ae_post2_nlevel = 15.0
    double m_nr2Post2Factor = ControlRanges::kNr2Post2Factor.defaultValue;  // 15.0
    double m_nr2Post2Rate   = ControlRanges::kNr2Post2Rate.defaultValue;    // 5.0
    int    m_nr2Post2Taper  = 12;      // radio.cs:2196  rx_nr2_ae_post2_taper = 12

    // NR3 — from RxChannel::Nr3Tuning defaults (Task 8 commit 8747ae4),
    // matching Thetis radio.cs:2257-2311, setup.cs:35460-35462 [v2.10.3.13].
    NereusSDR::NrPosition m_nr3Position =
        static_cast<NereusSDR::NrPosition>(ControlRanges::kNr3Position.defaultValue);  // Post-AGC
    bool   m_nr3UseDefaultGain = ControlRanges::kNr3UseDefaultGain.defaultValue != 0.0;  // fixed gain

    // NR4: Thetis defaults from ControlRanges.h; saved settings override these.
    double m_nr4Reduction  = ControlRanges::kNr4Reduction.defaultValue;   // 10
    double m_nr4Smoothing  = ControlRanges::kNr4Smoothing.defaultValue;   // 0
    double m_nr4Whitening  = ControlRanges::kNr4Whitening.defaultValue;   // 0
    double m_nr4Rescale    = ControlRanges::kNr4Rescale.defaultValue;     // 2
    double m_nr4PostThresh = ControlRanges::kNr4PostThresh.defaultValue;  // -10
    NereusSDR::SbnrAlgo m_nr4Algo =
        static_cast<NereusSDR::SbnrAlgo>(ControlRanges::kNr4Algo.defaultValue);  // Algo 1

    // DFNR — AetherSDR DeepFilterFilter defaults [@0cd4559] (post-WDSP, not
    // in Thetis). m_attenLimit{100.0f}, m_postFilterBeta{0.0f} verbatim.
    double m_dfnrAttenLimit     = ControlRanges::kDfnrAttenLimit.defaultValue;      // 100
    double m_dfnrPostFilterBeta = ControlRanges::kDfnrPostFilterBeta.defaultValue;  // 0

    // Receive plugin (FX), plan Task 7: off and empty by default (design V3).
    QString m_rxPluginId;
    bool m_rxPluginOn{false};
    QByteArray m_rxPluginState;
    RxPluginStatus m_rxPluginStatus{RxPluginStatus::None};
    QString m_rxPluginStatusText;
    QString m_rxPluginName;
    QString m_rxPluginVendor;

    // BNR + MNR — AetherSDR filter defaults (post-WDSP, not in Thetis).
    double m_bnrStrength = 1.0;
    // MNR: MacNRFilter's DEF_* values, from ControlRanges.h.
    double m_mnrStrength = ControlRanges::kMnrStrengthDefault;
    double m_mnrOversub  = ControlRanges::kMnrOversubDefault;  // range 0.01-1000 at filter
    double m_mnrFloor    = ControlRanges::kMnrFloorDefault;    // range 0.0-2.0 at filter
    double m_mnrAlpha    = ControlRanges::kMnrAlphaDefault;    // range 0.0-1.0
    double m_mnrBias     = ControlRanges::kMnrBiasDefault;     // range 0.0-10.0
    double m_mnrGsmooth  = ControlRanges::kMnrGsmoothDefault;  // range 0.0-1.0

    bool   m_snbEnabled{false};       // Neutral default — feature off at start
    bool   m_anfEnabled{false};       // Neutral default, feature off at start
    // What WDSP creates the notch with (RXA.c create_anf).
    int    m_anfTaps    = static_cast<int>(ControlRanges::kAnfTaps.defaultValue);
    int    m_anfDelay   = static_cast<int>(ControlRanges::kAnfDelay.defaultValue);
    double m_anfGain    = ControlRanges::kAnfGain.defaultValue;
    double m_anfLeakage = ControlRanges::kAnfLeak.defaultValue;
    NereusSDR::NrPosition m_anfPosition =
        static_cast<NereusSDR::NrPosition>(ControlRanges::kAnfPositionDefault);
    // NB1 / NB2 / SNB detailed tuning. Defaults are Thetis's own widget
    // defaults, carried over verbatim from the radio-global AppSettings keys
    // the NB/SNB setup page used to write: udDSPNB=30, udDSPNBTransition /
    // Lead / Lag = 0.01 ms, comboDSPNOBmode=0, udDSPSNBThresh1=8.0,
    // udDSPSNBThresh2=20.0 (setup.designer.cs grpDSPNB:44399-44604 +
    // grpDSPSNB:44280-44398 [v2.10.3.13]). SNB output bandwidth has no Thetis
    // Setup control (Thetis sets it per mode at rxa.cs:112-124); 6000 Hz is
    // NereusSDR's existing native default for that override.
    int    m_nb1Threshold{30};
    double m_nb1TransitionMs{0.01};
    double m_nb1LeadMs{0.01};
    double m_nb1LagMs{0.01};
    int    m_nb2Mode{0};
    double m_snbK1{8.0};
    double m_snbK2{20.0};
    int    m_snbOutputBandwidthHz{6000};
    bool   m_apfEnabled{false};       // Neutral default — feature off at start
    int    m_apfTuneHz{0};            // Neutral default — zero tune offset
    int    m_apfType{ControlRanges::kApfTypeDefault};
    int    m_apfBandwidthHz{ControlRanges::kApfBandwidthDefaultHz};
    int    m_apfGain{ControlRanges::kApfGainDefault};
    bool   m_binauralEnabled{false};  // Neutral default — feature off at start
    int    m_fmCtcssMode{0};          // Neutral default — Off (0 = disabled)
    double m_fmCtcssValueHz{100.0};   // From Thetis console.cs:40500 — ctcss_freq = 100.0; radio.cs:2899 — ctcss_freq_hz = 100.0
    int      m_fmOffsetHz{0};           // Neutral default — zero offset
    FmTxMode m_fmTxMode{FmTxMode::Simplex};  // From Thetis console.cs:20873 — current_fm_tx_mode = FMTXMode.Simplex
    bool     m_fmReverse{false};        // Neutral default — normal direction
    // Upstream inline attribution preserved verbatim:
    //   console.cs:14669  //reset preset filter's center frequency - W4TME
    int      m_diglOffsetHz{0};         // From Thetis console.cs:14672 — DIGLClickTuneOffset default 0 Hz
    int      m_diguOffsetHz{0};         // From Thetis console.cs:14637 — DIGUClickTuneOffset default 0 Hz
    int    m_rttyMarkHz{2295};        // From Thetis setup.designer.cs:40635 — tooltip "RTTY MARK frequency" on udDSPRX1DollyF1; value 2295 (line 40637). F0=2125 is SPACE (line 40665).
    int    m_rttyShiftHz{170};        // From Thetis radio.cs:2043-2044 — rx_dolly_freq1 = 2295, rx_dolly_freq0 = 2125 → shift = 2295−2125 = 170 Hz

    // ── Phase 3O VAX routing ──────────────────────────────────────────────────
    std::atomic<int> m_vaxChannel{0};  // 0=Off, 1..4=VAX N. Atomic for audio-thread-safe reads.
    VaxChannelStore m_vaxChannelStore;  // R-R3-44: see setVaxChannelStore()
    std::atomic<int> m_outputRoute{0};  // R-R3-45: OutputRoute; 0 = speakers
    bool m_outputRoutePersisted{true};  // R-R3-45: see setOutputRoutePersisted()

    // ── Phase 3J-2 Task D5: live SNR (NereusSDR-native) ──
    // Default NaN means "no SNR available." Populated by RadeChannel
    // (Phase R) when slice mode is RADE; future digital modes wire the
    // same setSnrDb slot.
    double m_snrDb{std::numeric_limits<double>::quiet_NaN()};

    // 2026-05-11 bench: last RADE-decoded speaker callsign.  Empty
    // string is the "no decode yet" sentinel; setLastRadeRxCallsign
    // emits lastRadeRxCallsignChanged only on actual change so the VFO
    // flag does not redraw on every EOO repeat decode of the same call.
    QString m_lastRadeRxCallsign;
    QString m_lastDigitalVoiceGrid;
    QString m_digitalVoiceNotice;
    bool m_mondrianLite{false};

    // ── 2026-05-12 bench: RADE idle-clear timer ──────────────────────
    //
    // The Phase 3R callsign + SNR display on the VFO flag was sticky
    // until mode-off-RADE / sideband swap / 2s-debounced sync rise.
    // Operator-reported gap: when the remote station stops transmitting
    // mid-QSO (no mode change, no sideband swap, sync may still be
    // marginal-true), the last decoded callsign + SNR hang on the
    // flag indefinitely.  Adds a per-slice single-shot timer that
    // clears both fields after 20 s of inactivity (no fresh SNR
    // update AND no fresh callsign decode).
    //
    // Restart triggers (recent activity heard):
    //   - setSnrDb(non-NaN) while m_dspMode is RADE_U/RADE_L
    //   - setLastRadeRxCallsign(non-empty) while in RADE
    //
    // Stop triggers (we already cleared via another path):
    //   - setDspMode() leaving RADE
    //   - setDspMode() swapping RADE_U <-> RADE_L (existing clear)
    //
    // Expiry: clear callsign to "" and SNR to NaN.  VfoWidget renders
    // those as "RADE" prefix + "---" SNR respectively (no "NaN" on
    // screen).
    //
    // Window is operator-configurable via AppSettings key
    // RadeIdleClearMs (default 20000, clamp 5000..120000).
    QTimer*  m_radeIdleClearTimer{nullptr};
    int      m_radeIdleClearMs{20000};

    // Helper: restart the idle timer if we're currently in RADE and the
    // timer was constructed.  No-op otherwise (e.g. SSB receive doesn't
    // care about RADE idle).
    void restartRadeIdleClearTimer();

    // Constructor helper: build the timer + connect its expiry lambda.
    // Called from both SliceModel ctor overloads.
    void setupRadeIdleClearTimer();

    // The RADE decoder's start and stop for a mode change from oldMode to
    // newMode (m_dspMode already holds newMode): create, destroy or
    // recreate the slice's RadeChannel and clear the old decoder's
    // callsign, sync and idle timer. Every path that changes the mode runs
    // it, setDspMode and restoreFromSettings (band buttons, a device's
    // slice made again) alike, so a slice that reads RADE always has its
    // decoder and one that does not has none. No-op when neither mode is
    // RADE.
    void applyRadeModeChange(DSPMode oldMode, DSPMode newMode);
    // restoreReceiveState's offline seam, before the radio and its DSP
    // exist: the restored layout's own RADE start
    // (RadioModel::activateRestoredVoiceReceivers) runs later, so
    // applyRadeModeChange creates no decoder while this is set.
    bool m_radeStartDeferredToAdmission{false};
    // Set by restoreFromSettingsForBandChange: restoreFromSettings skips the step.
    bool m_keepStepOnRestore{false};
};

} // namespace NereusSDR
