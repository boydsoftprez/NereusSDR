// =================================================================
// src/core/WdspTypes.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/dsp.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/setup.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/console.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - NORA2, PACE and MONDRIAN, with their passbands and names.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-31 - isDigitalVoiceDspMode(), by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-09-25 — wdspTxaMeterIndex(): each TxMeterType maps to the WDSP
//                 txaMeterType index Thetis's CalculateTXMeter reads for it
//                 (D14, R-R3-49), by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-09-25 - calculateTxMeter() / thetisTxReading(): Thetis's whole
//                 transmit meter reading, CalculateTXMeter (dsp.cs) and the
//                 MOX reading step that floors and signs it (console.cs)
//                 (D14, R-R3-49), by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-11-14 - RxLevelerMode (Off, Auto, Custom), the receive leveler's
//                 setting per receiver. NereusSDR-original. Brian Sutton
//                 (W4KZO), AI-assisted via xAI Grok.
//   2026-12-22 - radeAudioPassband() and radeSlicePassband(): RADE V2 has
//                 its own 1000 Hz passband. NereusSDR-original. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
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

#pragma once

#include <QString>

#include <utility>

namespace NereusSDR {

// Demodulation mode. Values match WDSP's internal mode enum.
// From Thetis dsp.cs DSPMode
//
// NereusSDR-native extension: RADE_U = 12 and RADE_L = 13 are NOT WDSP
// modes.  WDSP has no knowledge of RADE; the values signal that the
// slice's signal chain runs through the RADE neural codec (RadeChannel
// from Phase 3R I1-I3) instead of WDSP's RxChannel.  Phase 3R Task J3
// swaps the underlying channel on the transition into and out of either
// RADE sideband.  Like USB/LSB, RADE has upper/lower sideband variants:
// RADE_U occupies the +650..+2350 Hz baseband; RADE_L mirrors it on
// the negative side (-2350..-650 Hz).  The 1700 Hz wide passband
// matches the RADE V1 modem footprint centered at +/-1500 Hz.  V2 is
// narrower and has its own passband: see radeAudioPassband().
enum class DSPMode : int {
    LSB  = 0,
    USB  = 1,
    DSB  = 2,
    CWL  = 3,
    CWU  = 4,
    FM   = 5,
    AM   = 6,
    DIGU = 7,
    SPEC = 8,
    DIGL = 9,
    SAM  = 10,
    DRM  = 11,
    // Phase 3R Task J1.  NereusSDR-native extension; not WDSP modes.
    // RADE_U / RADE_L are sideband variants of the FreeDV RADE neural
    // codec; split from a single "RADE" value after bench testing
    // revealed the codec needs upper/lower variants like USB/LSB.
    RADE_U = 12,
    RADE_L = 13,
    // Experimental RADE v2; append to preserve persisted/wire mode IDs.
    RADE2_U = 14,
    RADE2_L = 15,
    // N4IP's digital voice modes, always on the upper sideband. Not WDSP
    // modes either: NORA V2, PACE V1 and MONDRIAN.
    NORA2 = 16,
    PACE = 17,
    MONDRIAN = 18
};

// Every declared mode has a value from 0 to this less one. The mode numbers
// are saved and sent between devices, so new ones go at the end.
inline constexpr int kDspModeCount = static_cast<int>(DSPMode::MONDRIAN) + 1;

constexpr bool isRadeUpperDspMode(DSPMode mode)
{
    return mode == DSPMode::RADE_U || mode == DSPMode::RADE2_U;
}

constexpr bool isRadeLowerDspMode(DSPMode mode)
{
    return mode == DSPMode::RADE_L || mode == DSPMode::RADE2_L;
}

constexpr bool isRadeDspMode(DSPMode mode)
{
    return isRadeUpperDspMode(mode) || isRadeLowerDspMode(mode);
}

// NORA V2, PACE V1 and MONDRIAN.
constexpr bool isNeuralVoiceDspMode(DSPMode mode)
{
    return mode == DSPMode::NORA2 || mode == DSPMode::PACE || mode == DSPMode::MONDRIAN;
}

// The modes that send a digital voice encoder's signal: the operator's
// settings act on the voice before the encoder, and the transmitter leaves
// the signal alone.
constexpr bool isDigitalVoiceDspMode(DSPMode mode)
{
    return isRadeDspMode(mode) || isNeuralVoiceDspMode(mode);
}

constexpr bool isRade2DspMode(DSPMode mode)
{
    return mode == DSPMode::RADE2_U || mode == DSPMode::RADE2_L;
}

// The modes whose transmit audio the noise gate (DEXP) may change. Digital
// modes, RADE's modem signal among them, are left out: a gate can cut weak
// tones. MoxController::isVoiceMode is a different list (Thetis's for VOX,
// which counts DIGU and DIGL).
constexpr bool isDexpGateDspMode(DSPMode mode)
{
    return mode == DSPMode::LSB || mode == DSPMode::USB || mode == DSPMode::DSB
        || mode == DSPMode::AM || mode == DSPMode::SAM || mode == DSPMode::FM;
}

// RADE passbands in audio Hz, low then high (NereusSDR-original).
// V1's 30 carriers fill 1700 Hz. V2's 14 carriers run from 1062.5 to 1875 Hz
// (third_party/rade/src/rade_v2_ofdm.c, rade_v2_ofdm_init), 99% of its power
// measured inside 1070..1891 Hz, so 1000 Hz leaves room for the modem's
// +/-31 Hz capture range and keeps strong neighbors out.
inline constexpr std::pair<int, int> kRadeV1AudioPassband{650, 2350};
inline constexpr std::pair<int, int> kRadeV2AudioPassband{1000, 2000};

constexpr std::pair<int, int> radeAudioPassband(DSPMode mode)
{
    return isRade2DspMode(mode) ? kRadeV2AudioPassband : kRadeV1AudioPassband;
}

// The same passband as a slice filter: negative on the lower sideband.
constexpr std::pair<int, int> radeSlicePassband(DSPMode mode)
{
    const std::pair<int, int> audio = radeAudioPassband(mode);
    return isRadeLowerDspMode(mode) ? std::pair<int, int>{-audio.second, -audio.first} : audio;
}

// The passband of any digital voice mode in audio Hz, low then high. The
// signals fill 1100 to 1900 Hz (NORA V2), 1200 to 1800 Hz (PACE V1) and 350
// to 2650 Hz (MONDRIAN); the rest is room for a station off tune. The three
// are on the upper sideband, so this is their slice filter too.
constexpr std::pair<int, int> digitalVoiceAudioPassband(DSPMode mode)
{
    switch (mode) {
    case DSPMode::NORA2:    return {900, 2100};
    case DSPMode::PACE:     return {1000, 2000};
    case DSPMode::MONDRIAN: return {150, 2850};
    default:                return radeAudioPassband(mode);
    }
}

// A digital voice mode's name in panels and messages; empty for the others.
inline QString digitalVoiceDisplayName(DSPMode mode)
{
    switch (mode) {
    case DSPMode::NORA2:    return QStringLiteral("NORA V2");
    case DSPMode::PACE:     return QStringLiteral("PACE V1");
    case DSPMode::MONDRIAN: return QStringLiteral("MONDRIAN");
    case DSPMode::RADE_U:
    case DSPMode::RADE_L:   return QStringLiteral("RADE V1");
    case DSPMode::RADE2_U:
    case DSPMode::RADE2_L:  return QStringLiteral("RADE V2");
    default:                return {};
    }
}

// Why a remote window cannot choose a digital voice mode its Core does not
// have; empty for the others.
inline QString digitalVoiceNeedsCoreUpdate(DSPMode mode)
{
    const QString name = digitalVoiceDisplayName(mode);
    return name.isEmpty() ? QString() : QStringLiteral("Update the Core to use %1.").arg(name);
}

// Its name on the HamDV map, in FreeDV Reporter and in Roundtable; empty for
// the others.
inline QString digitalVoiceWireName(DSPMode mode)
{
    switch (mode) {
    case DSPMode::NORA2:    return QStringLiteral("NORAV2");
    case DSPMode::PACE:     return QStringLiteral("PACEV1");
    case DSPMode::MONDRIAN: return QStringLiteral("MONDRIAN1");
    case DSPMode::RADE_U:
    case DSPMode::RADE_L:   return QStringLiteral("RADEV1");
    case DSPMode::RADE2_U:
    case DSPMode::RADE2_L:  return QStringLiteral("RADEV2");
    default:                return {};
    }
}

// AGC operating mode. Values match WDSP wcpAGC enum.
// From Thetis dsp.cs AGCMode
enum class AGCMode : int {
    Off    = 0,
    Long   = 1,
    Slow   = 2,
    Med    = 3,
    Fast   = 4,
    Custom = 5
};

// Receive loudness rider. Defined with the other DSP enums so SliceModel
// can publish it. The processor lives in dsp/RxLeveler.h.
enum class RxLevelerMode : int {
    Off    = 0,
    Auto   = 1,
    Custom = 2
};

// RX meter types. Values match WDSP GetRXAMeter 'mt' argument.
// From Thetis wdsp.cs rxaMeterType
enum class RxMeterType : int {
    SignalPeak   = 0,   // RXA_S_PK
    SignalAvg    = 1,   // RXA_S_AV
    AdcPeak      = 2,   // RXA_ADC_PK
    AdcAvg       = 3,   // RXA_ADC_AV
    AgcGain      = 4,   // RXA_AGC_GAIN
    AgcPeak      = 5,   // RXA_AGC_PK — MW0LGE [2.9.0.7] added pk + av + last [Thetis dsp.cs:881]
    AgcAvg       = 6    // RXA_AGC_AV — MW0LGE [2.9.0.7] added av [Thetis dsp.cs:882]
};

// TX meter types. NereusSDR's own order, NOT WDSP's GetTXAMeter index:
// map with wdspTxaMeterIndex() below (D14, R-R3-49).
enum class TxMeterType : int {
    MicPeak      = 0,
    MicAvg       = 1,
    EqPeak       = 2,
    EqAvg        = 3,
    CfcPeak      = 4,
    CfcAvg       = 5,   // CFC_AV — MW0LGE [2.9.0.7] added av [Thetis dsp.cs:883]
    CfcGain      = 6,
    CompPeak     = 7,
    CompAvg      = 8,
    AlcPeak      = 9,
    AlcAvg       = 10,
    AlcGain      = 11,
    OutPeak      = 12,
    OutAvg       = 13,
    LevelerPeak  = 14,
    LevelerAvg   = 15,
    LevelerGain  = 16
};

// D14, R-R3-49: the GetTXAMeter index (WDSP txaMeterType) a TxMeterType
// reads. TxMeterType's values are NereusSDR's own order, not WDSP's, so
// nothing passes one to WDSP raw; TxChannel::txMeter(TxMeterType) maps it
// here. The WDSP enum this build compiles is third_party/wdsp/src/TXA.h
// txaMeterType (TXA_MIC_PK 0 .. TXA_OUT_AV 16), the same order as Thetis's
// own copy of it:
// From Thetis Console/dsp.cs:899-919 [v2.10.3.15] — enum txaMeterType
//   TXA_MIC_PK, TXA_MIC_AV, TXA_EQ_PK, TXA_EQ_AV, TXA_LVLR_PK, TXA_LVLR_AV,
//   TXA_LVLR_GAIN, TXA_CFC_PK, TXA_CFC_AV, TXA_CFC_GAIN, TXA_COMP_PK,
//   TXA_COMP_AV, TXA_ALC_PK, TXA_ALC_AV, TXA_ALC_GAIN, TXA_OUT_PK,
//   TXA_OUT_AV, TXA_METERTYPE_LAST
// Each meter reads the index Thetis reads for it:
// From Thetis Console/dsp.cs:992-1050 [v2.10.3.15] — CalculateTXMeter
//   MIC -> TXA_MIC_AV, PWR -> TXA_OUT_PK, ALC -> TXA_ALC_AV,
//   EQ -> TXA_EQ_AV, LEVELER -> TXA_LVLR_AV, COMP -> TXA_COMP_AV,
//   ALC_G -> TXA_ALC_GAIN, LVL_G -> TXA_LVLR_GAIN, MIC_PK -> TXA_MIC_PK,
//   ALC_PK -> TXA_ALC_PK, EQ_PK -> TXA_EQ_PK, LEVELER_PK -> TXA_LVLR_PK,
//   COMP_PK -> TXA_COMP_PK, CFC_PK -> TXA_CFC_PK, CFC_G -> TXA_CFC_GAIN,
//   CFC_AV -> TXA_CFC_AV
// Thetis reads no output average; OutAvg reads TXA_OUT_AV, the meter it
// names.
constexpr int wdspTxaMeterIndex(TxMeterType meter) noexcept
{
    switch (meter) {
    case TxMeterType::MicPeak:     return 0;    // TXA_MIC_PK
    case TxMeterType::MicAvg:      return 1;    // TXA_MIC_AV
    case TxMeterType::EqPeak:      return 2;    // TXA_EQ_PK
    case TxMeterType::EqAvg:       return 3;    // TXA_EQ_AV
    case TxMeterType::LevelerPeak: return 4;    // TXA_LVLR_PK
    case TxMeterType::LevelerAvg:  return 5;    // TXA_LVLR_AV
    case TxMeterType::LevelerGain: return 6;    // TXA_LVLR_GAIN
    case TxMeterType::CfcPeak:     return 7;    // TXA_CFC_PK
    case TxMeterType::CfcAvg:      return 8;    // TXA_CFC_AV
    case TxMeterType::CfcGain:     return 9;    // TXA_CFC_GAIN
    case TxMeterType::CompPeak:    return 10;   // TXA_COMP_PK
    case TxMeterType::CompAvg:     return 11;   // TXA_COMP_AV
    case TxMeterType::AlcPeak:     return 12;   // TXA_ALC_PK
    case TxMeterType::AlcAvg:      return 13;   // TXA_ALC_AV
    case TxMeterType::AlcGain:     return 14;   // TXA_ALC_GAIN
    case TxMeterType::OutPeak:     return 15;   // TXA_OUT_PK
    case TxMeterType::OutAvg:      return 16;   // TXA_OUT_AV
    }
    return -1;
}

// D14, R-R3-49: Thetis's transmit meter reading, the whole of it. A WDSP
// reading becomes what Thetis shows in two steps: CalculateTXMeter reads
// one GetTXAMeter index per meter type and returns it offset and negated,
// and the MOX branch of the meter update negates it again (for most
// readings) and floors it.
//
// The transmit members of Thetis's WDSP.MeterType, the argument of
// CalculateTXMeter (dsp.cs:857-885 [v2.10.3.15] lists them among the
// receive ones; the names here are NereusSDR's, the set is Thetis's).
enum class ThetisTxMeterType : int {
    Mic, Pwr, Alc, Eq, Leveler, Comp, Cpdr, AlcG, LvlG,
    MicPk, AlcPk, EqPk, LevelerPk, CompPk, CpdrPk, CfcPk, CfcG, CfcAv
};

// From Thetis Console/dsp.cs:982 [v2.10.3.15]:
//   private static double alcgain = 3.0;
// (ALCGain has a setter; nothing in Thetis v2.10.3.15 calls it.)
inline constexpr double kThetisAlcGain = 3.0;

// The GetTXAMeter index CalculateTXMeter reads for `meter`, as the
// TxMeterType that wdspTxaMeterIndex maps to it.
// From Thetis Console/dsp.cs:992-1053 [v2.10.3.15], CalculateTXMeter:
//   case MeterType.MIC:        val = GetTXAMeter(channel, txaMeterType.TXA_MIC_AV);
//   case MeterType.PWR:        val = GetTXAMeter(channel, txaMeterType.TXA_OUT_PK);
//   case MeterType.ALC:        val = GetTXAMeter(channel, txaMeterType.TXA_ALC_AV);
//   case MeterType.EQ:         val = GetTXAMeter(channel, txaMeterType.TXA_EQ_AV);
//   case MeterType.LEVELER:    val = GetTXAMeter(channel, txaMeterType.TXA_LVLR_AV);
//   case MeterType.COMP:       val = GetTXAMeter(channel, txaMeterType.TXA_COMP_AV);
//   case MeterType.CPDR:       val = GetTXAMeter(channel, txaMeterType.TXA_COMP_AV);
//   case MeterType.ALC_G:      val = GetTXAMeter(channel, txaMeterType.TXA_ALC_GAIN) + alcgain;
//   case MeterType.LVL_G:      val = GetTXAMeter(channel, txaMeterType.TXA_LVLR_GAIN);
//   case MeterType.MIC_PK:     val = GetTXAMeter(channel, txaMeterType.TXA_MIC_PK);
//   case MeterType.ALC_PK:     val = GetTXAMeter(channel, txaMeterType.TXA_ALC_PK);
//   case MeterType.EQ_PK:      val = GetTXAMeter(channel, txaMeterType.TXA_EQ_PK);
//   case MeterType.LEVELER_PK: val = GetTXAMeter(channel, txaMeterType.TXA_LVLR_PK);
//   case MeterType.COMP_PK:    val = GetTXAMeter(channel, txaMeterType.TXA_COMP_PK);
//   case MeterType.CPDR_PK:    val = GetTXAMeter(channel, txaMeterType.TXA_COMP_PK);
//   case MeterType.CFC_PK:     val = GetTXAMeter(channel, txaMeterType.TXA_CFC_PK);
//   case MeterType.CFC_G:      val = GetTXAMeter(channel, txaMeterType.TXA_CFC_GAIN);
//   case MeterType.CFC_AV:     val = GetTXAMeter(channel, txaMeterType.TXA_CFC_AV);
//   default:                   val = -400.0;
//   ...
//   return -(float)val;
constexpr TxMeterType calculateTxMeterSource(ThetisTxMeterType meter) noexcept
{
    switch (meter) {
    case ThetisTxMeterType::Mic:       return TxMeterType::MicAvg;
    case ThetisTxMeterType::Pwr:       return TxMeterType::OutPeak;
    case ThetisTxMeterType::Alc:       return TxMeterType::AlcAvg;
    case ThetisTxMeterType::Eq:        return TxMeterType::EqAvg;
    case ThetisTxMeterType::Leveler:   return TxMeterType::LevelerAvg;
    case ThetisTxMeterType::Comp:      return TxMeterType::CompAvg;
    case ThetisTxMeterType::Cpdr:      return TxMeterType::CompAvg;
    case ThetisTxMeterType::AlcG:      return TxMeterType::AlcGain;
    case ThetisTxMeterType::LvlG:      return TxMeterType::LevelerGain;
    case ThetisTxMeterType::MicPk:     return TxMeterType::MicPeak;
    case ThetisTxMeterType::AlcPk:     return TxMeterType::AlcPeak;
    case ThetisTxMeterType::EqPk:      return TxMeterType::EqPeak;
    case ThetisTxMeterType::LevelerPk: return TxMeterType::LevelerPeak;
    case ThetisTxMeterType::CompPk:    return TxMeterType::CompPeak;
    case ThetisTxMeterType::CpdrPk:    return TxMeterType::CompPeak;
    case ThetisTxMeterType::CfcPk:     return TxMeterType::CfcPeak;
    case ThetisTxMeterType::CfcG:      return TxMeterType::CfcGain;
    case ThetisTxMeterType::CfcAv:     return TxMeterType::CfcAvg;
    }
    return TxMeterType::MicAvg;   // every enumerator is handled above
}

// CalculateTXMeter's value for `meter`, given the GetTXAMeter reading of its
// source (calculateTxMeterSource): ALC_G adds alcgain, and every value is
// returned negated, as a float (the dsp.cs lines above).
constexpr float calculateTxMeter(ThetisTxMeterType meter, double reading) noexcept
{
    double val = reading;
    if (meter == ThetisTxMeterType::AlcG) {
        val = reading + kThetisAlcGain;
    }
    return -static_cast<float>(val);
}

// The transmit readings Thetis's meters show while keyed (its Reading
// enum's transmit members; PWR, SWR and the PA readings come from the
// hardware, not CalculateTXMeter).
enum class ThetisTxReading : int {
    Mic, MicPk, Eq, EqPk, Leveler, LevelerPk, LvlG, CfcG, CfcPk, CfcAv,
    Comp, CompPk, Alc, AlcPk, AlcG, AlcGroup
};

// What Thetis shows for `reading`. `readRaw(TxMeterType)` returns the
// GetTXAMeter reading of one WDSP meter (TxChannel::txMeter).
// From Thetis Console/console.cs:46969-46986 [v2.10.3.15], the MOX branch:
//   updateMetersReading(Reading.MIC, (float)Math.Max(-195.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.MIC)), 0);
//   updateMetersReading(Reading.MIC_PK, (float)Math.Max(-195.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.MIC_PK)), 0);
//   updateMetersReading(Reading.EQ, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.EQ)), 0);
//   updateMetersReading(Reading.EQ_PK, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.EQ_PK)), 0);
//   updateMetersReading(Reading.LEVELER, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.LEVELER)), 0);
//   updateMetersReading(Reading.LEVELER_PK, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.LEVELER_PK)), 0);
//   updateMetersReading(Reading.LVL_G, (float)Math.Max(0, WDSP.CalculateTXMeter(1, WDSP.MeterType.LVL_G)), 0);
//   updateMetersReading(Reading.CFC_G, (float)Math.Max(0, -WDSP.CalculateTXMeter(1, WDSP.MeterType.CFC_G)), 0);
//   updateMetersReading(Reading.CFC_PK, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.CFC_PK)), 0);
//   updateMetersReading(Reading.CFC_AV, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.CFC_AV)), 0);
//   updateMetersReading(Reading.COMP, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.COMP)), 0);
//   updateMetersReading(Reading.COMP_PK, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.COMP_PK)), 0);
//
//   updateMetersReading(Reading.ALC, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.ALC)), 0);
//   updateMetersReading(Reading.ALC_PK, (float)Math.Max(-195.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.ALC_PK)), 0);
//   updateMetersReading(Reading.ALC_G, (float)Math.Max(-195.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.ALC_G)), 0);
//
//   updateMetersReading(Reading.ALC_GROUP, (float)Math.Max(-30.0f, -WDSP.CalculateTXMeter(1, WDSP.MeterType.ALC_PK)) + (float)Math.Max(0, -WDSP.CalculateTXMeter(1, WDSP.MeterType.ALC_G)), 0);
// (the RX2 transmit branch, console.cs:47146-47163, reads the same way).
// One NereusSDR choice: a non-finite reading shows the floor (C#'s
// Math.Max would pass NaN on); WDSP's meters never return one.
template <class ReadRaw>
float thetisTxReading(ThetisTxReading reading, ReadRaw&& readRaw)
{
    const auto calc = [&readRaw](ThetisTxMeterType meter) {
        return calculateTxMeter(meter, readRaw(calculateTxMeterSource(meter)));
    };
    // Math.Max(floor, value) for floats, with a non-finite value taking the
    // floor (see above). .NET's Math.Max returns +0 over -0, so a zero
    // reading shows as 0, never -0.
    const auto atLeast = [](float floor, float value) {
        const float v = (value >= floor) ? value : floor;
        return v == 0.0f ? 0.0f : v;
    };
    switch (reading) {
    case ThetisTxReading::Mic:       return atLeast(-195.0f, -calc(ThetisTxMeterType::Mic));
    case ThetisTxReading::MicPk:     return atLeast(-195.0f, -calc(ThetisTxMeterType::MicPk));
    case ThetisTxReading::Eq:        return atLeast(-30.0f, -calc(ThetisTxMeterType::Eq));
    case ThetisTxReading::EqPk:      return atLeast(-30.0f, -calc(ThetisTxMeterType::EqPk));
    case ThetisTxReading::Leveler:   return atLeast(-30.0f, -calc(ThetisTxMeterType::Leveler));
    case ThetisTxReading::LevelerPk: return atLeast(-30.0f, -calc(ThetisTxMeterType::LevelerPk));
    case ThetisTxReading::LvlG:      return atLeast(0.0f, calc(ThetisTxMeterType::LvlG));
    case ThetisTxReading::CfcG:      return atLeast(0.0f, -calc(ThetisTxMeterType::CfcG));
    case ThetisTxReading::CfcPk:     return atLeast(-30.0f, -calc(ThetisTxMeterType::CfcPk));
    case ThetisTxReading::CfcAv:     return atLeast(-30.0f, -calc(ThetisTxMeterType::CfcAv));
    case ThetisTxReading::Comp:      return atLeast(-30.0f, -calc(ThetisTxMeterType::Comp));
    case ThetisTxReading::CompPk:    return atLeast(-30.0f, -calc(ThetisTxMeterType::CompPk));
    case ThetisTxReading::Alc:       return atLeast(-30.0f, -calc(ThetisTxMeterType::Alc));
    case ThetisTxReading::AlcPk:     return atLeast(-195.0f, -calc(ThetisTxMeterType::AlcPk));
    case ThetisTxReading::AlcG:      return atLeast(-195.0f, -calc(ThetisTxMeterType::AlcG));
    case ThetisTxReading::AlcGroup:
        return atLeast(-30.0f, -calc(ThetisTxMeterType::AlcPk))
             + atLeast(0.0f, -calc(ThetisTxMeterType::AlcG));
    }
    return -400.0f;   // every enumerator is handled above
}

// WDSP channel type for OpenChannel 'type' parameter.
enum class ChannelType : int {
    RX = 0,
    TX = 1
};

// Noise-reduction mode for the NR/NR2 stage.
// Off = disabled, ANR = classic noise reduction, EMNR = enhanced NR2.
enum class NrMode      : int { Off = 0, ANR = 1, EMNR = 2 };

// Noise-blanker mode.
// From Thetis console.cs:43513-43560 [v2.10.3.13] — chkNB tri-state mapping:
// Upstream tags preserved: //MW0LGE (from cited console.cs:43545) [v2.10.3.15]
//   CheckState.Unchecked    → Off (0)
//   CheckState.Checked      → NB  (1)  ≡ nob.c (Whitney blanker)
//   CheckState.Indeterminate→ NB2 (2)  ≡ nobII.c (second-gen blanker)
enum class NbMode : int { Off = 0, NB = 1, NB2 = 2 };

// From Thetis console.cs:43297-43450 [v2.10.3.13] — SelectNR() enforces
// at-most-one-NR-per-channel by setting all 4 RXANR*Run flags atomically.
// NereusSDR extends the set with 3 post-WDSP external filters (DFNR/BNR/MNR)
// that don't exist in Thetis.
enum class NrSlot : int {
    Off  = 0,
    NR1  = 1,   // WDSP anr.c     (Warren Pratt, NR0V)
    NR2  = 2,   // WDSP emnr.c    (Warren Pratt, NR0V)
    NR3  = 3,   // WDSP rnnr.c    (Samphire MW0LGE, rnnoise backend)
    NR4  = 4,   // WDSP sbnr.c    (Samphire MW0LGE, libspecbleach backend)
    DFNR = 5,   // AetherSDR DeepFilterFilter (DeepFilterNet3, post-WDSP)
    BNR  = 6,   // AetherSDR NvidiaBnrFilter (NVIDIA Broadcast, Windows+NVIDIA, post-WDSP)
    MNR  = 7,   // AetherSDR MacNRFilter (Apple Accelerate, macOS, post-WDSP)
    NNR  = 8    // TAPR WDSP 2.10 neural NR; append to preserve saved values.
};

// From Thetis wdsp/anr.h:102 [v2.10.3.13] — SetRXAANRPosition(int channel, int position)
// Applies to NR1, NR2, NR3 equally (all three are WDSP stages with Position).
// NR4/DFNR/BNR/MNR have no Position control.
enum class NrPosition : int {
    PreAgc  = 0,
    PostAgc = 1
};

// From Thetis setup.cs:17354-17468 [v2.10.3.13] — EMNR Gain Method radio group.
enum class EmnrGainMethod : int {
    Linear  = 0,
    Log     = 1,
    Gamma   = 2,   // default per Thetis EMNR_DEFAULT_GAIN_METHOD
    Trained = 3
};

// From Thetis setup.cs:17374-17404 [v2.10.3.13] — EMNR NPE Method radio group.
enum class EmnrNpeMethod : int {
    Osms  = 0,   // default
    Mmse  = 1,
    Nstat = 2
};

// From Thetis setup.cs:34511-34527 [v2.10.3.13] — SBNR Algo 1/2/3 radio group.
// Calls SetRXASBNRnoiseScalingType(channel, 0/1/2).
enum class SbnrAlgo : int {
    Algo1 = 0,
    Algo2 = 1,   // default per Thetis screenshot (selected in shipped config)
    Algo3 = 2
};

// Squelch type active on a slice.
enum class SquelchMode : int { Off, Voice, AM, FM };

// AGC hang-time class — maps to Thetis custom hang bucket in setup.cs.
enum class AgcHangMode : int { Off, Fast, Med, Slow };

// FM transmit mode (repeater offset direction).
// Values match Thetis enums.cs:380 — FMTXMode (order is memory-form; take care before rearranging).
// From Thetis console.cs:20873 — current_fm_tx_mode = FMTXMode.Simplex
enum class FmTxMode : int { High = 0, Simplex = 1, Low = 2 };  // High = TX above RX (+), Simplex = no repeater offset (S), Low = TX below RX (-)

} // namespace NereusSDR

// Qt metatype registration for enum Q_PROPERTYs.
// Required so NrSlot / NrPosition / EmnrGainMethod / EmnrNpeMethod / SbnrAlgo
// can be used as Q_PROPERTY types without triggering "unable to find metatype"
// warnings at runtime. Mirror the pattern used by NbMode below.
#include <QMetaType>
Q_DECLARE_METATYPE(NereusSDR::NrMode)
Q_DECLARE_METATYPE(NereusSDR::NbMode)
Q_DECLARE_METATYPE(NereusSDR::NrSlot)
Q_DECLARE_METATYPE(NereusSDR::NrPosition)
Q_DECLARE_METATYPE(NereusSDR::EmnrGainMethod)
Q_DECLARE_METATYPE(NereusSDR::EmnrNpeMethod)
Q_DECLARE_METATYPE(NereusSDR::SbnrAlgo)
Q_DECLARE_METATYPE(NereusSDR::RxLevelerMode)
