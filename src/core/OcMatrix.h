// =================================================================
// src/core/OcMatrix.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/HPSDR/Penny.cs:33-150
//   Project Files/Source/Console/enums.cs:443-457
// Ported from mi0bot-Thetis (mi0bot/OpenHPSDR-Thetis fork) sources:
//   Project Files/Source/Console/HPSDR/Penny.cs:158-159, 162-165
//   Project Files/Source/Console/enums.cs:272-325
//   (RXABitMasks[], TXABitMasks[], setBandABitMask,
//    TX pin action mapping, TXPinActions enum)
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Amp pins and the AMP button (ampPin, ampOn): Penny.cs
//                RXPinPA and TXPinPA and their use in adjustForRX and
//                adjustForTXAction. Idea by Joe Torrey (WD5Y). J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-26 - The DX output choice waits while they are held. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-26 - The amp pins can be held off without touching the AMP
//                button (ampHeldOff). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-23 - Transverters (VHF0-VHF13): shortwaveActionsStored. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): clearBand, for a removed
//                 one. J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-04-20 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                (KG4VCF), with AI-assisted transformation via Anthropic
//                Claude Code. Per-MAC persistence via AppSettings;
//                Qt6-native Band enum (14 bands incl. GEN/WWV/XVTR
//                vs Thetis's 12). TXPinAction enum mirrors Thetis
//                enums.cs TXPinActions exactly (7 values: MOX through
//                MOX_TUNE_TWOTONE); no VOX/PA_IN (those do not exist
//                in Thetis TXPinActions as of [@501e3f5]).
//   2026-09-30 - Shared-input filters (ruling (c)): extCtrlBandIndex, the
//                band order mi0bot's HL2 receive arm compares (Penny.cs
//                158-159, enums.cs 272-325 [@c26a8a4]). J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-30 - Added the enums.cs headers (ramdor/Thetis and the mi0bot
//                fork) this file cites. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-09-30 - extCtrlBandIndex now serves only the range test; the HL2
//                pins are ordered by frequency. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Applied the TX pin actions: maskFor(band, tx, tune,
//                twoTone) masks the transmit bits as Penny.cs
//                UpdateExtCtrl / adjustForTXAction / adjustForRX do
//                (J.J. Boyd KG4VCF, AI-assisted: Claude Code)
//   2026-12-25 - The Anvelina PRO III's DX OUT 7 to 10 can follow the band
//                through this table (dxFollowsBand, dxMaskFor). Idea by Joe
//                Torrey (WD5Y). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): the matrix has their bands.
//                J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): the TX pin actions are kept per
//                group, as Thetis keeps them (OcGroup, ocGroupForBand), and
//                extCtrlBandIndex places VHF0 to VHF13. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
// =================================================================
//
// === Verbatim Thetis Console/HPSDR/Penny.cs header ===
/*
*
* Copyright (C) 2008 Bill Tracey, KD5TFD, bill@ewjt.com
* Copyright (C) 2010-2020  Doug Wigley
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
//
// this module contains code to support the Penelope Transmitter board
//
//
// The mi0bot/OpenHPSDR-Thetis fork's Penny.cs [@c26a8a4] carries the same
// header as above, byte-for-byte.
//
// --- From enums.cs (ramdor/Thetis) ---
/*  enums.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2000-2025 Original authors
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

// --- From enums.cs (mi0bot/OpenHPSDR-Thetis fork) ---
/*  enums.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2000-2025 Original authors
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

// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include <QObject>
#include <QReadWriteLock>
#include <QString>
#include <array>
#include "models/Band.h"

namespace NereusSDR {

// The bands that share one set of TX pin actions.
//   From Thetis HPSDR/Penny.cs:71, 96 [v2.10.3.15]
//     private TXPinActions[,] TXPinAction = new TXPinActions[3,7]; // group=0-2, 7 output pins = 0-6
//     //group 0-2, 0=B160-B2M, 1=VHF0-VHF11, 2=B120-B11
enum class OcGroup { Hf, Transverter, Swl };
inline constexpr int kOcGroupCount = 3;

// From Thetis HPSDR/Penny.cs:202-257 [v2.10.3.15] getGroup: 0 is GEN, 160 m
// to 2 m and WWV, 1 VHF0 to VHF13, 2 the SWL bands. XVTR, which Thetis does
// not have, counts as HF.
constexpr OcGroup ocGroupForBand(Band band) noexcept
{
    if (isTransverterBand(band)) { return OcGroup::Transverter; }
    if (band >= Band::SwlFirst && band <= Band::SwlLast) { return OcGroup::Swl; }
    return OcGroup::Hf;
}

// OC (open-collector) output assignments per band per pin per
// {RX, TX}. Plus TX Pin Action mapping (which pin triggers on
// which TX event: MOX, Tune, TwoTone, MOX+Tune, MOX+TwoTone,
// Tune+TwoTone, or MOX+Tune+TwoTone).
//
// Source: HPSDR/Penny.cs:33-150 + Console/enums.cs:443-457 [@501e3f5]
class NEREUS_CORE_EXPORT OcMatrix : public QObject {
    Q_OBJECT

public:
    // Mirrors Thetis enums.cs:443-457 TXPinActions [@501e3f5].
    // Note: Thetis uses FIRST=-1 and LAST as sentinels for range validation
    // in setTXPinAction(); those sentinels are not needed in this C++ API.
    // From Thetis Console/enums.cs:443-457 [@501e3f5]
    enum class TXPinAction {
        Mox           = 0,   // MOX: tx only
        Tune          = 1,   // TUNE: tune
        TwoTone       = 2,   // TWOTONE: twoTone
        MoxTune       = 3,   // MOX_TUNE: tx or tune
        MoxTwoTone    = 4,   // MOX_TWOTONE: tx or twoTone
        TuneTwoTone   = 5,   // TUNE_TWOTONE: tune or twoTone
        MoxTuneTwoTone = 6,  // MOX_TUNE_TWOTONE: tx or tune or twoTone (Thetis init default)
        Count
    };

    explicit OcMatrix(QObject* parent = nullptr);

    // Pins 1 to 7 are 0 to 6 here. The Anvelina PRO III's DX OUT 7 to 10
    // follow them as 7 to 10: the same ticks and transmit actions, on their
    // own wire byte and only while dxFollowsBand().
    static constexpr int kPinCount    = 7;
    static constexpr int kDxPinCount  = 4;
    static constexpr int kAllPinCount = kPinCount + kDxPinCount;
    static constexpr int kFirstDxOutput = 7;  // pin 7 is DX OUT 7
    static constexpr bool isDxPin(int pin) noexcept
    {
        return pin >= kPinCount && pin < kAllPinCount;
    }

    // ── Per-band × per-pin × per-mode pin assignments ──────────────────────
    // From Thetis HPSDR/Penny.cs:117-132 [@501e3f5] setBandABitMask
    bool   pinEnabled(Band band, int pin, bool tx) const;
    void   setPin(Band band, int pin, bool tx, bool enabled);
    // 7-bit mask, bit N = pin N. The two-argument form is the
    // four-argument one with tune and twoTone false.
    quint8 maskFor(Band band, bool tx) const;

    // The OC byte UpdateExtCtrl sends: the band's RX or TX pins, then on
    // transmit each pin masked by its TX pin action against the live MOX,
    // TUNE and two-tone state, on receive by adjustForRX.
    //   From Thetis HPSDR/Penny.cs:182-186 [v2.10.3.15]
    //   From Thetis-Enhanced (EU2AV) HPSDR/Penny.cs:182-186 [@567a7ec]
    //     // adjust for pin action and/or PA
    //     if (tx)
    //         bits = adjustForTXAction(band, bandb, bits, tx, tune, twoTone, pa);
    //     else
    //         bits = adjustForRX(band, bandb, bits, tx, tune, twoTone, pa);
    // Thetis's callers pass tx = _mox, tune = _tuning and twoTone =
    // SetupForm.TestIMD (console.cs:29106 [v2.10.3.15]; Thetis-Enhanced
    // (EU2AV) console.cs:29162 [@567a7ec]). pa, its xPA
    // button, is ampOn() below.
    quint8 maskFor(Band band, bool tx, bool tune, bool twoTone) const;

    // ── Anvelina PRO III, DX OUT 7 to 10 ────────────────────────────────────
    // "Follow the band" in Setup > OC Outputs. Off (the default), the four
    // outputs are AnvelinaDxOutputs' hand switches and nothing here reaches
    // them. Changing it changes no tick and no hand switch.
    bool dxFollowsBand() const;
    void setDxFollowsBand(bool on);
    // The DX byte for the band, by the same rules as maskFor: bit 1 is DX
    // OUT 7 to bit 4 DX OUT 10, as AnvelinaDxOutputs::wireByte (Spec:
    // Open_Collector_Anvelina_DX for Thetis (EU2AV, 2026-05-21), page 2).
    quint8 dxMaskFor(Band band, bool tx, bool tune, bool twoTone) const;

    // ── Amp pins and the AMP button ─────────────────────────────────────────
    // Thetis's "Ext PA" ticks and its xPA button. A ticked pin switches only
    // while ampOn(); a pin without the tick never looks at it. The ticks are
    // kept per band group and separately for receive and transmit.
    // From Thetis HPSDR/Penny.cs:75-92 [v2.10.3.15] setRXPinPA, setTXPinPA
    //   //group 0-2, 0=B160-B2M, 1=VHF0-VHF11, 2=B120-B11
    enum class PinGroup : int { Hf = 0, Vhf = 1, Swl = 2, Count = 3 };
    static PinGroup pinGroup(Band band);
    bool ampPin(PinGroup group, int pin, bool tx) const;
    void setAmpPin(PinGroup group, int pin, bool tx, bool amp);
    // True with a tick on any pin the radio has: DX OUT 7 to 10 count only
    // with `dxOutputs` (an Anvelina PRO III) and while dxFollowsBand().
    bool ampInUse(bool dxOutputs) const;
    // DX OUT 7 to 10 with an amp tick on any band, receive or transmit, as
    // bits of the DX byte (bit 1 is DX OUT 7), those held included. Whatever
    // dxFollowsBand() says: a PA gain calibration keeps them off either way.
    quint8 dxAmpBits() const;
    // The operator's AMP button. Off on a new radio. save() leaves it out, so
    // a remote window's copy of this table never writes it back; only
    // setAmpOn, on the machine that runs the radio, saves it.
    bool ampOn() const;
    void setAmpOn(bool on);
    // NereusSDR: while held, the ticked pins are off whatever ampOn() says,
    // on receive and transmit. Never saved, and load() leaves it alone.
    // RadioModel::syncAmpHold sets it, for a PA gain calibration. A held pin
    // stays an amp pin to the end of the hold: setAmpPin, setDxFollowsBand and
    // resetDefaults change nothing, and a load() can add amp pins but not free
    // one, nor hand the DX outputs back to their hand switches.
    bool ampHeldOff() const;
    void setAmpHeldOff(bool held);

    // "Penny Ext Control enabled" unticked: maskFor and dxMaskFor are 0, on
    // receive and transmit. Hand-switched DX outputs never come from here and
    // are left alone: Thetis-Enhanced (EU2AV) has the DX byte (netInterface.c
    // SetOCExtraBits [@567a7ec]) but never clears it with this box.
    // Never saved here (PennyLaneController saves the box), and load() leaves
    // it alone. RadioModel::syncOutputPinsOff sets it.
    bool outputsOff() const;
    void setOutputsOff(bool off);

    // Shared-input filters, ruling (c) 2026-09-30: a band's index as
    // mi0bot's UpdateExtCtrl computes it, the order its HL2 receive arm
    // compares ("the filter for the high band"):
    //   From mi0bot-Thetis HPSDR/Penny.cs:158-159 [@c26a8a4]
    //     int idx = (int)band - (int)Band.B160M;
    //     int idxb = (int)bandb - (int)Band.B160M;
    // over mi0bot's Band enum (enums.cs:272-325 [@c26a8a4]): B160M .. B6M
    // are 0 .. 10, B2M 11, WWV 12, VHF0 .. VHF13 13 .. 26, BLMF 27, B120M
    // .. B11M 28 .. 40. GEN comes before B160M (-1); NereusSDR's XVTR has
    // no place in that enum and is -1 too. BLMF (27) has no NereusSDR band.
    // NereusSDR uses it only for mi0bot's range test (idx < 0 or idx > 40
    // sends no pins, Penny.cs:162-165 [@c26a8a4]); which receiver's band
    // the pins follow is ordered by frequency (SharedInputLowPass.h,
    // maintainer ruling 2026-09-30), not by this index.
    static constexpr int extCtrlBandIndex(Band band) noexcept
    {
        const int n = static_cast<int>(band);
        if (n >= static_cast<int>(Band::Band160m) && n <= static_cast<int>(Band::Band6m)) {
            return n - static_cast<int>(Band::Band160m);
        }
        if (band == Band::Band2m) { return 11; }
        if (band == Band::WWV)    { return 12; }
        if (isTransverterBand(band)) { return 13 + n - static_cast<int>(Band::VHF0); }
        if (n >= static_cast<int>(Band::SwlFirst) && n <= static_cast<int>(Band::SwlLast)) {
            return 28 + (n - static_cast<int>(Band::SwlFirst));
        }
        return -1;
    }

    // ── TX pin action mapping ───────────────────────────────────────────────
    // From Thetis HPSDR/Penny.cs:94-100 [v2.10.3.15] setTXPinAction
    TXPinAction pinAction(OcGroup group, int pin) const;
    void        setPinAction(OcGroup group, int pin, TXPinAction action);

    // Clears every RX and TX pin of one band.
    void clearBand(Band band);

    // Clears every transverter band's pins and puts the transverter group's
    // TX pin actions back to MoxTuneTwoTone, as one change.
    void resetTransverters();

    // ── Persistence ─────────────────────────────────────────────────────────
    void setMacAddress(const QString& mac);
    QString macAddress() const { return m_mac; }
    void load();   // hydrate from AppSettings under hardware/<mac>/oc/...
    void save();   // persist current state to AppSettings

    // Clear every cell, restore Thetis init defaults
    // (pins all clear; all pin actions → MoxTuneTwoTone per Penny.cs:59)
    void resetDefaults();

signals:
    void changed();  // fires on any state mutation; UI re-reads

private:
    static constexpr int kBandCount   = int(Band::Count);
    static constexpr int kActionCount = int(TXPinAction::Count);

    // [band][pin][tx?] — 3D bool array, matches Thetis RXABitMasks[] / TXABitMasks[]
    std::array<std::array<std::array<bool, 2>, kAllPinCount>, kBandCount> m_pins{};

    // [group][pin] — per-pin TX action, matches Thetis TXPinAction[group,pin]
    std::array<std::array<TXPinAction, kAllPinCount>, kOcGroupCount> m_pinActions{};

    bool m_dxFollowsBand{false};

    // [group][pin][tx?], Thetis RXPinPA / TXPinPA, all false.
    // From Thetis HPSDR/Penny.cs:72-73 [v2.10.3.15]
    //   // group=0-2, 7 output pins = 0-6
    std::array<std::array<std::array<bool, 2>, kAllPinCount>, int(PinGroup::Count)> m_ampPins{};
    bool m_ampOn{false};
    bool m_ampHeldOff{false};
    bool m_outputsOff{false};
    // Every amp tick seen during the hold; empty outside one.
    std::array<std::array<std::array<bool, 2>, kAllPinCount>, int(PinGroup::Count)> m_heldAmpPins{};
    bool m_heldDxFollowsBand{false};  // the same for "Follow the band"

    // Callers hold m_lock for writing.
    void addHeldAmpPins();
    // Callers hold m_lock for reading.
    bool dxFollowsBandNow() const { return m_dxFollowsBand || m_heldDxFollowsBand; }

    QString m_mac;

    // Guards every member above but m_mac. Connection thread reads (maskFor,
    // pinEnabled, pinAction) take a read lock; GUI-thread writes (setPin,
    // setPinAction, load, resetDefaults) take a write lock. Writers release
    // the lock before emitting changed() so slot handlers cannot re-enter
    // under the write lock. (Codex PR #94 review: data race between
    // buildCodecContext()'s maskFor() and OcOutputsHfTab's setPin().)
    mutable QReadWriteLock m_lock;

    QString persistenceKey() const;  // "hardware/<mac>/oc"
    QString pinKey(Band band, int pin, bool tx) const;

    QString ampPinKey(PinGroup group, int pin, bool tx) const;

    // The band's bits for all eleven pins, adjusted (Penny.cs UpdateExtCtrl).
    int bitsFor(Band band, bool tx, bool tune, bool twoTone) const;

    // Penny.cs adjustForTXAction / adjustForRX over the stored actions.
    // Callers hold m_lock for reading.
    bool isAmpPin(Band band, int pin, bool tx) const;
    int adjustForTxAction(Band band, int bits, bool tx, bool tune, bool twoTone, bool pa) const;
    int adjustForRx(Band band, int bits, bool pa) const;

    // hardware/<mac>/oc/actions/pin<n>/action for the HF group, as before
    // the groups; hardware/<mac>/oc/actions/<group>/pin<n>/action for the
    // other two.
    QString actionKey(OcGroup group, int pin) const;
    // Whether the shortwave set has been written; until then it is the HF one.
    bool shortwaveActionsStored() const;

    // Persistence slug for a TXPinAction value
    static QString actionSlug(TXPinAction action);
    static TXPinAction actionFromSlug(const QString& slug);
};

} // namespace NereusSDR
