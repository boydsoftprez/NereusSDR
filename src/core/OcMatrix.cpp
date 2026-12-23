// =================================================================
// src/core/OcMatrix.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/HPSDR/Penny.cs:33-150
//   Project Files/Source/Console/enums.cs:443-457
//   (RXABitMasks[], TXABitMasks[], setBandABitMask,
//    TX pin action mapping, TXPinActions enum)
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): the shortwave bands keep the HF
//                pin actions until theirs are written. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): the TX pin actions are looked
//                up, set and saved per group. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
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
//   2026-09-23 - R-R3-46: save() writes only the keys whose saved value
//                differs. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-09-30 - Added the enums.cs header this file cites. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Applied the TX pin actions on the wire: maskFor(band, tx,
//                tune, twoTone) ports Penny.cs UpdateExtCtrl's adjust step,
//                adjustForTXAction and adjustForRX (J.J. Boyd KG4VCF,
//                AI-assisted: Claude Code)
//   2026-10-26 - Fix wave: the raw-bits lookup cites Penny.cs:156-186, and
//                the reduced group lookup keeps its inline comments
//                (J.J. Boyd KG4VCF, AI-assisted: Claude Code)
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

// =================================================================

#include "OcMatrix.h"

#include <QReadLocker>
#include <QWriteLocker>

#include "AppSettings.h"

namespace NereusSDR {

// Thetis Penny.cs:53-63 init: all pin actions default to MOX_TUNE_TWOTONE
// From Thetis HPSDR/Penny.cs:59 [@501e3f5]
OcMatrix::OcMatrix(QObject* parent) : QObject(parent)
{
    for (auto& group : m_pinActions) {
        group.fill(TXPinAction::MoxTuneTwoTone);  // Thetis init: MOX_TUNE_TWOTONE
    }
}

// From Thetis HPSDR/Penny.cs:117-132 [@501e3f5] setBandABitMask (rx path)
bool OcMatrix::pinEnabled(Band band, int pin, bool tx) const
{
    const int b = int(band);
    if (b < 0 || b >= kBandCount || pin < 0 || pin >= kPinCount) { return false; }
    QReadLocker locker(&m_lock);
    return m_pins[b][pin][tx ? 1 : 0];
}

// From Thetis HPSDR/Penny.cs:117-132 [@501e3f5] setBandABitMask
void OcMatrix::setPin(Band band, int pin, bool tx, bool enabled)
{
    const int b = int(band);
    if (b < 0 || b >= kBandCount || pin < 0 || pin >= kPinCount) { return; }
    {
        QWriteLocker locker(&m_lock);
        auto& slot = m_pins[b][pin][tx ? 1 : 0];
        if (slot == enabled) { return; }
        slot = enabled;
    }
    // Issue #191: persist immediately. The HF / SWL OC tab toggle handlers
    // call setPin() directly and don't follow up with save(); without this,
    // user edits never reach AppSettings and are lost on app restart.
    save();
    emit changed();
}

void OcMatrix::clearBand(Band band)
{
    const int b = int(band);
    if (b < 0 || b >= kBandCount) { return; }
    {
        QWriteLocker locker(&m_lock);
        bool any = false;
        for (auto& pin : m_pins[b]) {
            for (auto& on : pin) {
                any = any || on;
                on = false;
            }
        }
        if (!any) { return; }
    }
    save();
    emit changed();
}

void OcMatrix::resetTransverters()
{
    {
        QWriteLocker locker(&m_lock);
        for (int b = int(Band::VHF0); b <= int(Band::VHF13); ++b) {
            m_pins[b] = {};
        }
        m_pinActions[int(OcGroup::Transverter)].fill(TXPinAction::MoxTuneTwoTone);
    }
    save();
    emit changed();
}

// The two-argument form: tune and twoTone false. With every action at its
// MOX_TUNE_TWOTONE default the transmit bits pass through unchanged.
quint8 OcMatrix::maskFor(Band band, bool tx) const
{
    return maskFor(band, tx, /*tune=*/false, /*twoTone=*/false);
}

// From Thetis HPSDR/Penny.cs:156-186 [v2.10.3.15] UpdateExtCtrl
// From Thetis-Enhanced (EU2AV) HPSDR/Penny.cs:156-186 [@567a7ec]
// The raw bits are the band's TX or RX pins (Penny.cs:170-178,
// bits = TXABitMasks[idx] / RXABitMasks[idx]), built here from the
// per-pin matrix; SplitPins and VFOBTX are not ported (one band in).
quint8 OcMatrix::maskFor(Band band, bool tx, bool tune, bool twoTone) const
{
    const int b = int(band);
    // [original inline comment from Penny.cs:162] //26
    if (b < 0 || b >= kBandCount) { return 0; }
    QReadLocker locker(&m_lock);
    quint8 bits = 0;
    for (int pin = 0; pin < kPinCount; ++pin) {
        if (m_pins[b][pin][tx ? 1 : 0]) { bits |= quint8(1 << pin); }
    }

    // adjust for pin action and/or PA
    if (tx) {
        bits = adjustForTxAction(ocGroupForBand(band), bits, tx, tune, twoTone);
    } else {
        bits = adjustForRx(bits);
    }
    //
    return bits;
}

// From Thetis HPSDR/Penny.cs:262-296 [v2.10.3.15] adjustForRX
// From Thetis-Enhanced (EU2AV) HPSDR/Penny.cs:262-296 [@567a7ec]
//
// NereusSDR keeps no RXPinPA array. Every Thetis RXPinPA[group, pin] starts
// false and NereusSDR has no control that sets one:
//   From Thetis HPSDR/Penny.cs:59-61 [v2.10.3.15]
//   From Thetis-Enhanced (EU2AV) HPSDR/Penny.cs:59-61 [@567a7ec]
//     TXPinAction[group, pin] = TXPinActions.MOX_TUNE_TWOTONE;
//     TXPinPA[group, pin] = false;
//     RXPinPA[group, pin] = false;
// so bConisderPA is always false here and every pin keeps its bit: the
// bits come back unchanged. Thetis's group lookup (getGroup, SplitPins,
// VFOBTX) chooses which group's PA flag to read; with one flag value for
// every group it is reduced away, and no NereusSDR band falls outside the
// three groups ("some issue finding band, skip" cannot happen).
// Reduced lines' comments:
//   [original inline comment from Penny.cs:271] // need to find the group that is VFOA/VFOB
//   [original inline comment from Penny.cs:285] // some issue finding band, skip
quint8 OcMatrix::adjustForRx(quint8 bits)
{
    // [original Thetis declaration: bool[,] RXPinPA, reduced to its default]
    constexpr bool kConsiderPa = false;  // From Thetis HPSDR/Penny.cs:61 [v2.10.3.15]
                                         // From Thetis-Enhanced (EU2AV) HPSDR/Penny.cs:61 [@567a7ec]
    constexpr bool kPa = false;          // pa only matters when a pin considers it
    int mask = 0;

    for (int nPin = 0; nPin < kPinCount; nPin++) {
        bool bConisderPA = kConsiderPa; // are we considering the PA state for this pin?
                                        // PA state is an override button on the front end console

        int nBit = !bConisderPA || (bConisderPA && kPa) ? 1 : 0;

        mask |= nBit << nPin;
    }

    return quint8(bits & mask);
}

// From Thetis HPSDR/Penny.cs:297-360 [v2.10.3.15] adjustForTXAction
// From Thetis-Enhanced (EU2AV) HPSDR/Penny.cs:297-360 [@567a7ec]
//
// TXPinPA is reduced to its false default as in adjustForRx
// (Penny.cs:60 [v2.10.3.15]; Thetis-Enhanced (EU2AV) Penny.cs:60
// [@567a7ec]), so the action alone decides each bit. The band is always one
// band here (no Split Pins, no VFOBTX), so its group is the caller's
// ocGroupForBand and every band has one; the lookup's comments:
//   [original inline comment from Penny.cs:306] // need to find the group that is VFOA/VFOB
//   [original inline comment from Penny.cs:320] // some issue finding band, skip
quint8 OcMatrix::adjustForTxAction(OcGroup group, quint8 bits, bool tx, bool tune,
                                   bool twoTone) const
{
    // [original Thetis declaration: bool[,] TXPinPA, reduced to its default]
    constexpr bool kConsiderPa = false;  // From Thetis HPSDR/Penny.cs:60 [v2.10.3.15]
                                         // From Thetis-Enhanced (EU2AV) HPSDR/Penny.cs:60 [@567a7ec]
    constexpr bool kPa = false;          // pa only matters when a pin considers it
    int mask = 0;

    for (int nPin = 0; nPin < kPinCount; nPin++) {
        const TXPinAction action = m_pinActions[int(group)][nPin];
        bool bConisderPA = kConsiderPa; // are we considering the PA state for this pin?
                                        // PA state is an override button on the front end console

        int nBit = 0;

        if (!bConisderPA || (bConisderPA && kPa)) {
            switch (action) {
            case TXPinAction::Mox: // tx only
                nBit = tx && !tune && !twoTone ? 1 : 0;
                break;
            case TXPinAction::Tune: // tune
                nBit = tune ? 1 : 0;
                break;
            case TXPinAction::TwoTone: // twoTone
                nBit = twoTone ? 1 : 0;
                break;
            case TXPinAction::MoxTune: // tx or tune
                nBit = (tx || tune) && !twoTone ? 1 : 0;
                break;
            case TXPinAction::MoxTwoTone: // tx or twoTone
                // Thetis writes (tx || twoTone) & !tune; the bitwise & on
                // two bools gives the same result as && and would draw a
                // -Wbool-operation warning here.
                nBit = (tx || twoTone) && !tune ? 1 : 0;
                break;
            case TXPinAction::TuneTwoTone: // tune or twoTone
                nBit = tune || twoTone ? 1 : 0;
                break;
            case TXPinAction::MoxTuneTwoTone: // tx or tune or twoTone
                nBit = tx || tune || twoTone ? 1 : 0;
                break;
            case TXPinAction::Count:
                break;
            }
        }

        mask |= nBit << nPin;
    }

    return quint8(bits & mask);
}

// From Thetis HPSDR/Penny.cs:94-100 [v2.10.3.15] setTXPinAction
OcMatrix::TXPinAction OcMatrix::pinAction(OcGroup group, int pin) const
{
    if (pin < 0 || pin >= kPinCount) { return TXPinAction::MoxTuneTwoTone; }
    QReadLocker locker(&m_lock);
    return m_pinActions[int(group)][pin];
}

// From Thetis HPSDR/Penny.cs:94-100 [v2.10.3.15] setTXPinAction
void OcMatrix::setPinAction(OcGroup group, int pin, TXPinAction action)
{
    if (pin < 0 || pin >= kPinCount) { return; }
    // The shortwave set follows the HF one until it has been written.
    const bool shortwaveFollows = group == OcGroup::Hf && !shortwaveActionsStored();
    {
        QWriteLocker locker(&m_lock);
        TXPinAction& stored = m_pinActions[int(group)][pin];
        if (stored == action) { return; }
        stored = action;
        if (shortwaveFollows) {
            m_pinActions[int(OcGroup::Swl)][pin] = action;
        }
    }
    // Issue #191: persist immediately. The HF tab pin-action lambda calls
    // setPinAction() directly without an explicit save(); without this,
    // user edits never reach AppSettings and are lost on app restart.
    save();
    emit changed();
}

void OcMatrix::setMacAddress(const QString& mac)
{
    m_mac = mac;
}

QString OcMatrix::persistenceKey() const
{
    return QStringLiteral("hardware/%1/oc").arg(m_mac);
}

// The HF group keeps the key every version has read and written, so another
// version's window or Core stays in step with it.
QString OcMatrix::actionKey(OcGroup group, int pin) const
{
    QString folder;
    switch (group) {
    case OcGroup::Hf:          break;
    case OcGroup::Transverter: folder = QStringLiteral("transverter/"); break;
    case OcGroup::Swl:         folder = QStringLiteral("swl/"); break;
    }
    return QStringLiteral("%1/actions/%2pin%3/action").arg(persistenceKey(), folder).arg(pin + 1);
}

// Stable persistence slug for TXPinAction values
// (slugs are persisted in AppSettings; must not change between releases)
QString OcMatrix::actionSlug(TXPinAction action)
{
    switch (action) {
    case TXPinAction::Mox:            return QStringLiteral("mox");
    case TXPinAction::Tune:           return QStringLiteral("tune");
    case TXPinAction::TwoTone:        return QStringLiteral("twotone");
    case TXPinAction::MoxTune:        return QStringLiteral("mox_tune");
    case TXPinAction::MoxTwoTone:     return QStringLiteral("mox_twotone");
    case TXPinAction::TuneTwoTone:    return QStringLiteral("tune_twotone");
    case TXPinAction::MoxTuneTwoTone: return QStringLiteral("mox_tune_twotone");
    default:                          return QStringLiteral("mox_tune_twotone");
    }
}

OcMatrix::TXPinAction OcMatrix::actionFromSlug(const QString& slug)
{
    if (slug == QStringLiteral("mox"))             { return TXPinAction::Mox; }
    if (slug == QStringLiteral("tune"))            { return TXPinAction::Tune; }
    if (slug == QStringLiteral("twotone"))         { return TXPinAction::TwoTone; }
    if (slug == QStringLiteral("mox_tune"))        { return TXPinAction::MoxTune; }
    if (slug == QStringLiteral("mox_twotone"))     { return TXPinAction::MoxTwoTone; }
    if (slug == QStringLiteral("tune_twotone"))    { return TXPinAction::TuneTwoTone; }
    if (slug == QStringLiteral("mox_tune_twotone")){ return TXPinAction::MoxTuneTwoTone; }
    return TXPinAction::MoxTuneTwoTone;  // default per Thetis Penny.cs:59
}

bool OcMatrix::shortwaveActionsStored() const
{
    const AppSettings& s = AppSettings::instance();
    for (int pin = 0; pin < kPinCount; ++pin) {
        if (s.contains(actionKey(OcGroup::Swl, pin))) { return true; }
    }
    return false;
}

void OcMatrix::load()
{
    if (m_mac.isEmpty()) { return; }
    auto& s = AppSettings::instance();
    const QString base = persistenceKey();

    {
        QWriteLocker locker(&m_lock);

        // Hydrate per-band per-pin bits (RX and TX)
        // Key scheme: hardware/<mac>/oc/rx/<bandKey>/pin<n>  (n = 1..7)
        //             hardware/<mac>/oc/tx/<bandKey>/pin<n>
        for (int b = 0; b < kBandCount; ++b) {
            const QString bandSlug = bandKeyName(Band(b));
            for (int pin = 0; pin < kPinCount; ++pin) {
                const QString rxKey = QStringLiteral("%1/rx/%2/pin%3").arg(base, bandSlug).arg(pin + 1);
                const QString txKey = QStringLiteral("%1/tx/%2/pin%3").arg(base, bandSlug).arg(pin + 1);
                m_pins[b][pin][0] = s.value(rxKey, QStringLiteral("False")).toString() == QStringLiteral("True");
                m_pins[b][pin][1] = s.value(txKey, QStringLiteral("False")).toString() == QStringLiteral("True");
            }
        }

        // Hydrate per-pin TX actions (actionKey)
        const QString defaultSlug = actionSlug(TXPinAction::MoxTuneTwoTone);
        for (int group = 0; group < kOcGroupCount; ++group) {
            for (int pin = 0; pin < kPinCount; ++pin) {
                m_pinActions[group][pin] = actionFromSlug(
                    s.value(actionKey(OcGroup(group), pin), defaultSlug).toString());
            }
        }
        // The shortwave broadcast bands followed the HF set until they had
        // their own: what the operator set there stays until it is written.
        if (!shortwaveActionsStored()) {
            m_pinActions[int(OcGroup::Swl)] = m_pinActions[int(OcGroup::Hf)];
        }
    }

    emit changed();
}

void OcMatrix::save()
{
    if (m_mac.isEmpty()) { return; }
    auto& s = AppSettings::instance();
    const QString base = persistenceKey();

    QReadLocker locker(&m_lock);

    // R-R3-46: write only the keys whose saved value differs, reading them
    // with load()'s own defaults, so an unchanged cell reads back the same
    // either way. One pin click used to rewrite every band and pin (385
    // keys), which in a remote window is 385 writes to the Core, and on the
    // Core 385 settings updates back to the window.
    const auto store = [&s](const QString& key, const QString& value, const QString& fallback) {
        if (s.value(key, fallback).toString() != value) {
            s.setValue(key, value);
        }
    };
    const QString kTrue = QStringLiteral("True");
    const QString kFalse = QStringLiteral("False");
    for (int b = 0; b < kBandCount; ++b) {
        const QString bandSlug = bandKeyName(Band(b));
        for (int pin = 0; pin < kPinCount; ++pin) {
            const QString rxKey = QStringLiteral("%1/rx/%2/pin%3").arg(base, bandSlug).arg(pin + 1);
            const QString txKey = QStringLiteral("%1/tx/%2/pin%3").arg(base, bandSlug).arg(pin + 1);
            store(rxKey, m_pins[b][pin][0] ? kTrue : kFalse, kFalse);
            store(txKey, m_pins[b][pin][1] ? kTrue : kFalse, kFalse);
        }
    }

    const QString defaultSlug = actionSlug(TXPinAction::MoxTuneTwoTone);
    const bool followsHf = !shortwaveActionsStored();
    for (int group = 0; group < kOcGroupCount; ++group) {
        if (OcGroup(group) == OcGroup::Swl && followsHf) {
            // Its own from the first difference on: every pin, a default one
            // included, since a set that is not there is the HF one (load).
            if (m_pinActions[group] != m_pinActions[int(OcGroup::Hf)]) {
                for (int pin = 0; pin < kPinCount; ++pin) {
                    s.setValue(actionKey(OcGroup::Swl, pin), actionSlug(m_pinActions[group][pin]));
                }
            }
            continue;
        }
        for (int pin = 0; pin < kPinCount; ++pin) {
            store(actionKey(OcGroup(group), pin), actionSlug(m_pinActions[group][pin]), defaultSlug);
        }
    }
}

// Thetis Penny.cs:53-63 init: pins all 0; actions all MOX_TUNE_TWOTONE
// From Thetis HPSDR/Penny.cs:55-65 [@501e3f5]
void OcMatrix::resetDefaults()
{
    {
        QWriteLocker locker(&m_lock);
        for (auto& band : m_pins) {
            for (auto& pin : band) {
                for (auto& slot : pin) { slot = false; }
            }
        }
        for (auto& group : m_pinActions) {
            group.fill(TXPinAction::MoxTuneTwoTone);
        }
    }
    // Issue #191: persist immediately. Reset OC defaults button calls
    // resetDefaults() with no follow-up save().
    save();
    emit changed();
}

} // namespace NereusSDR
