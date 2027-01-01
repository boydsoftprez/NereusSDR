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
//   2027-01-01 - Integrate transverter routing with the digital voice bench.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-25 - Amp pins and the AMP button: setRXPinPA, setTXPinPA,
//                getGroup and the PA tests in adjustForRX and
//                adjustForTXAction. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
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
//   2026-12-25 - The Anvelina PRO III's DX OUT 7 to 10 can follow the band
//                through this table (dxFollowsBand, dxMaskFor). Idea by Joe
//                Torrey (WD5Y). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-26 - Amp ticks and the resets wait while the amp pins are held,
//                and setOutputsOff: Penny.cs ExtCtrlEnable's disabled arm.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-26 - setAmpHeldOff: the amp pins off for a time, the AMP
//                button's choice kept. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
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

#include <algorithm>

namespace NereusSDR {

namespace {
// Under hardware/<mac>/oc/.
constexpr char kDxFollowsBandKey[] = "dx/followBand";
constexpr char kAmpOnKey[] = "amp/on";
}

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
    if (b < 0 || b >= kBandCount || pin < 0 || pin >= kAllPinCount) { return false; }
    QReadLocker locker(&m_lock);
    return m_pins[b][pin][tx ? 1 : 0];
}

// From Thetis HPSDR/Penny.cs:117-132 [@501e3f5] setBandABitMask
void OcMatrix::setPin(Band band, int pin, bool tx, bool enabled)
{
    const int b = int(band);
    if (b < 0 || b >= kBandCount || pin < 0 || pin >= kAllPinCount) { return; }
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
    constexpr int kPinBits = (1 << kPinCount) - 1;
    return quint8(bitsFor(band, tx, tune, twoTone) & kPinBits);
}

quint8 OcMatrix::dxMaskFor(Band band, bool tx, bool tune, bool twoTone) const
{
    // Wire bit 1 is DX OUT 7 (AnvelinaDxOutputs::bitFor).
    return quint8((bitsFor(band, tx, tune, twoTone) >> kPinCount) << 1);
}

bool OcMatrix::dxFollowsBand() const
{
    QReadLocker locker(&m_lock);
    return dxFollowsBandNow();
}

void OcMatrix::setDxFollowsBand(bool on)
{
    {
        QWriteLocker locker(&m_lock);
        if (m_ampHeldOff || m_dxFollowsBand == on) { return; }
        m_dxFollowsBand = on;
    }
    save();
    emit changed();
}

bool OcMatrix::outputsOff() const
{
    QReadLocker locker(&m_lock);
    return m_outputsOff;
}

void OcMatrix::setOutputsOff(bool off)
{
    {
        QWriteLocker locker(&m_lock);
        if (m_outputsOff == off) { return; }
        m_outputsOff = off;
    }
    emit changed();
}

int OcMatrix::bitsFor(Band band, bool tx, bool tune, bool twoTone) const
{
    const int b = int(band);
    // [original inline comment from Penny.cs:162] //26
    if (b < 0 || b >= kBandCount) { return 0; }
    QReadLocker locker(&m_lock);
    // From Thetis HPSDR/Penny.cs:134-147 [v2.10.3.15] ExtCtrlEnable
    //   if (!enable)
    //   {
    //       NetworkIO.SetOCBits(0);
    //       bits = 0;
    //   }
    if (m_outputsOff) { return 0; }
    int bits = 0;
    for (int pin = 0; pin < kAllPinCount; ++pin) {
        if (m_pins[b][pin][tx ? 1 : 0]) { bits |= 1 << pin; }
    }

    const bool amp = m_ampOn && !m_ampHeldOff;

    // adjust for pin action and/or PA
    if (tx) {
        bits = adjustForTxAction(band, bits, tx, tune, twoTone, amp);
    } else {
        bits = adjustForRx(band, bits, amp);
    }
    //
    return bits;
}

// From Thetis HPSDR/Penny.cs:202-261 [v2.10.3.15] getGroup
// NereusSDR's one XVTR band is Thetis's VHF0 to VHF13. Every band is in a
// group, so Thetis's -1 ("some issue finding band, skip") cannot happen.
OcMatrix::PinGroup OcMatrix::pinGroup(Band band)
{
    if (band == Band::XVTR || isTransverterBand(band)) { return PinGroup::Vhf; }
    return band >= Band::SwlFirst && band <= Band::SwlLast ? PinGroup::Swl : PinGroup::Hf;
}

bool OcMatrix::ampPin(PinGroup group, int pin, bool tx) const
{
    if (group < PinGroup::Hf || group >= PinGroup::Count || pin < 0 || pin >= kAllPinCount) {
        return false;
    }
    QReadLocker locker(&m_lock);
    return m_ampPins[int(group)][pin][tx ? 1 : 0];
}

// From Thetis HPSDR/Penny.cs:75-92 [v2.10.3.15] setRXPinPA, setTXPinPA
//   //group 0-2, 0=B160-B2M, 1=VHF0-VHF11, 2=B120-B11
//   //pins 1-7
//   //the pa state we want if this pin is to change to a high state
void OcMatrix::setAmpPin(PinGroup group, int pin, bool tx, bool amp)
{
    if (group < PinGroup::Hf || group >= PinGroup::Count || pin < 0 || pin >= kAllPinCount) {
        return;
    }
    {
        QWriteLocker locker(&m_lock);
        if (m_ampHeldOff) { return; }
        bool& slot = m_ampPins[int(group)][pin][tx ? 1 : 0];
        if (slot == amp) { return; }
        slot = amp;
    }
    save();
    emit changed();
}

// From Thetis setup.cs:21876-21918 [v2.10.3.15] CheckForAnyExternalPACheckBoxes
bool OcMatrix::ampInUse(bool dxOutputs) const
{
    QReadLocker locker(&m_lock);
    const int pins = dxOutputs && dxFollowsBandNow() ? kAllPinCount : kPinCount;
    for (const auto& group : m_ampPins) {
        for (int pin = 0; pin < pins; ++pin) {
            if (group[pin][0] || group[pin][1]) { return true; }
        }
    }
    return false;
}

quint8 OcMatrix::dxAmpBits() const
{
    QReadLocker locker(&m_lock);
    int bits = 0;
    for (int group = 0; group < int(PinGroup::Count); ++group) {
        for (int pin = kPinCount; pin < kAllPinCount; ++pin) {
            for (int tx = 0; tx < 2; ++tx) {
                if (m_ampPins[group][pin][tx] || m_heldAmpPins[group][pin][tx]) {
                    bits |= 1 << (pin - kPinCount + 1);
                }
            }
        }
    }
    return quint8(bits);
}

bool OcMatrix::ampOn() const
{
    QReadLocker locker(&m_lock);
    return m_ampOn;
}

void OcMatrix::setAmpOn(bool on)
{
    {
        QWriteLocker locker(&m_lock);
        if (m_ampOn == on) { return; }
        m_ampOn = on;
    }
    if (!m_mac.isEmpty()) {
        AppSettings::instance().setValue(
            QStringLiteral("%1/%2").arg(persistenceKey(), QLatin1String(kAmpOnKey)),
            on ? QStringLiteral("True") : QStringLiteral("False"));
    }
    emit changed();
}

bool OcMatrix::ampHeldOff() const
{
    QReadLocker locker(&m_lock);
    return m_ampHeldOff;
}

void OcMatrix::setAmpHeldOff(bool held)
{
    {
        QWriteLocker locker(&m_lock);
        if (m_ampHeldOff == held) { return; }
        m_ampHeldOff = held;
        m_heldAmpPins = {};
        m_heldDxFollowsBand = false;
        addHeldAmpPins();
    }
    emit changed();
}

void OcMatrix::addHeldAmpPins()
{
    if (!m_ampHeldOff) { return; }
    m_heldDxFollowsBand = dxFollowsBandNow();
    for (int group = 0; group < int(PinGroup::Count); ++group) {
        for (int pin = 0; pin < kAllPinCount; ++pin) {
            for (int tx = 0; tx < 2; ++tx) {
                m_heldAmpPins[group][pin][tx] =
                    m_heldAmpPins[group][pin][tx] || m_ampPins[group][pin][tx];
            }
        }
    }
}

bool OcMatrix::isAmpPin(Band band, int pin, bool tx) const
{
    const int group = int(pinGroup(band));
    return m_ampPins[group][pin][tx ? 1 : 0] || m_heldAmpPins[group][pin][tx ? 1 : 0];
}

// From Thetis HPSDR/Penny.cs:262-296 [v2.10.3.15] adjustForRX
// From Thetis-Enhanced (EU2AV) HPSDR/Penny.cs:262-296 [@567a7ec]
//
// One band in, so SplitPins and VFOBTX, which choose between VFO A's group
// and VFO B's, are not ported. Their comments, and the skip's:
//   [original inline comment from Penny.cs:271] // need to find the group that is VFOA/VFOB
//   [original inline comment from Penny.cs:285] // some issue finding band, skip
int OcMatrix::adjustForRx(Band band, int bits, bool pa) const
{
    int mask = 0;

    for (int nPin = 0; nPin < kAllPinCount; nPin++) {
        bool bConisderPA = isAmpPin(band, nPin, false); // are we considering the PA state for this pin?
                                             // PA state is an override button on the front end console

        int nBit = !bConisderPA || (bConisderPA && pa) ? 1 : 0;

        mask |= nBit << nPin;
    }

    return bits & mask;
}

// From Thetis HPSDR/Penny.cs:297-360 [v2.10.3.15] adjustForTXAction
// From Thetis-Enhanced (EU2AV) HPSDR/Penny.cs:297-360 [@567a7ec]
//
// The action group and the amplifier override both follow the RF band.
//   [original inline comment from Penny.cs:306] // need to find the group that is VFOA/VFOB
//   [original inline comment from Penny.cs:320] // some issue finding band, skip
int OcMatrix::adjustForTxAction(Band band, int bits, bool tx, bool tune, bool twoTone,
                                bool pa) const
{
    int mask = 0;

    for (int nPin = 0; nPin < kAllPinCount; nPin++) {
        const TXPinAction action = m_pinActions[int(ocGroupForBand(band))][nPin];
        bool bConisderPA = isAmpPin(band, nPin, true); // are we considering the PA state for this pin?
                                             // PA state is an override button on the front end console

        int nBit = 0;

        if (!bConisderPA || (bConisderPA && pa)) {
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

    return bits & mask;
}

// From Thetis HPSDR/Penny.cs:94-100 [v2.10.3.15] setTXPinAction
OcMatrix::TXPinAction OcMatrix::pinAction(OcGroup group, int pin) const
{
    if (pin < 0 || pin >= kAllPinCount) { return TXPinAction::MoxTuneTwoTone; }
    QReadLocker locker(&m_lock);
    return m_pinActions[int(group)][pin];
}

// From Thetis HPSDR/Penny.cs:94-100 [v2.10.3.15] setTXPinAction
void OcMatrix::setPinAction(OcGroup group, int pin, TXPinAction action)
{
    if (pin < 0 || pin >= kAllPinCount) { return; }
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

// Pins 1 to 7: hardware/<mac>/oc/{rx,tx}/<bandKey>/pin<n>
// DX OUT 7 to 10: hardware/<mac>/oc/dx/{rx,tx}/<bandKey>/out<n>
QString OcMatrix::pinKey(Band band, int pin, bool tx) const
{
    const QString where = tx ? QStringLiteral("tx") : QStringLiteral("rx");
    return isDxPin(pin)
        ? QStringLiteral("%1/dx/%2/%3/out%4").arg(persistenceKey(), where, bandKeyName(band))
              .arg(pin - kPinCount + kFirstDxOutput)
        : QStringLiteral("%1/%2/%3/pin%4").arg(persistenceKey(), where, bandKeyName(band)).arg(pin + 1);
}

// hardware/<mac>/oc/amp/{rx,tx}/{hf,vhf,swl}/pin<n>, or out<n> for DX OUT 7
// to 10
QString OcMatrix::ampPinKey(PinGroup group, int pin, bool tx) const
{
    const QString name = group == PinGroup::Hf ? QStringLiteral("hf")
        : group == PinGroup::Vhf              ? QStringLiteral("vhf")
                                              : QStringLiteral("swl");
    const QString where = tx ? QStringLiteral("tx") : QStringLiteral("rx");
    const QString which = isDxPin(pin)
        ? QStringLiteral("out%1").arg(pin - kPinCount + kFirstDxOutput)
        : QStringLiteral("pin%1").arg(pin + 1);
    return QStringLiteral("%1/amp/%2/%3/%4").arg(persistenceKey(), where, name, which);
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
    if (isDxPin(pin)) {
        return QStringLiteral("%1/dx/actions/%2out%3/action").arg(persistenceKey(), folder)
            .arg(pin - kPinCount + kFirstDxOutput);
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
    for (int pin = 0; pin < kAllPinCount; ++pin) {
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
        // (pinKey)
        for (int b = 0; b < kBandCount; ++b) {
            for (int pin = 0; pin < kAllPinCount; ++pin) {
                const QString rxKey = pinKey(Band(b), pin, /*tx=*/false);
                const QString txKey = pinKey(Band(b), pin, /*tx=*/true);
                m_pins[b][pin][0] = s.value(rxKey, QStringLiteral("False")).toString() == QStringLiteral("True");
                m_pins[b][pin][1] = s.value(txKey, QStringLiteral("False")).toString() == QStringLiteral("True");
            }
        }

        // Hydrate per-pin TX actions (actionKey)
        const QString defaultSlug = actionSlug(TXPinAction::MoxTuneTwoTone);
        for (int group = 0; group < kOcGroupCount; ++group) {
            for (int pin = 0; pin < kAllPinCount; ++pin) {
                m_pinActions[group][pin] = actionFromSlug(
                    s.value(actionKey(OcGroup(group), pin), defaultSlug).toString());
            }
        }
        // The shortwave broadcast bands followed the HF set until they had
        // their own: what the operator set there stays until it is written.
        if (!shortwaveActionsStored()) {
            m_pinActions[int(OcGroup::Swl)] = m_pinActions[int(OcGroup::Hf)];
        }

        m_dxFollowsBand = s.value(QStringLiteral("%1/%2").arg(base, QLatin1String(kDxFollowsBandKey)),
                                  QStringLiteral("False")).toString() == QStringLiteral("True");

        for (int group = 0; group < int(PinGroup::Count); ++group) {
            for (int pin = 0; pin < kAllPinCount; ++pin) {
                for (int tx = 0; tx < 2; ++tx) {
                    m_ampPins[group][pin][tx] =
                        s.value(ampPinKey(PinGroup(group), pin, tx != 0), QStringLiteral("False"))
                            .toString() == QStringLiteral("True");
                }
            }
        }
        addHeldAmpPins();
        m_ampOn = s.value(QStringLiteral("%1/%2").arg(base, QLatin1String(kAmpOnKey)),
                          QStringLiteral("False")).toString() == QStringLiteral("True");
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
        for (int pin = 0; pin < kAllPinCount; ++pin) {
            store(pinKey(Band(b), pin, /*tx=*/false), m_pins[b][pin][0] ? kTrue : kFalse, kFalse);
            store(pinKey(Band(b), pin, /*tx=*/true), m_pins[b][pin][1] ? kTrue : kFalse, kFalse);
        }
    }

    const QString defaultSlug = actionSlug(TXPinAction::MoxTuneTwoTone);
    const bool followsHf = !shortwaveActionsStored();
    for (int group = 0; group < kOcGroupCount; ++group) {
        if (OcGroup(group) == OcGroup::Swl && followsHf) {
            // Its own from the first difference on: every pin, a default one
            // included, since a set that is not there is the HF one (load).
            if (m_pinActions[group] != m_pinActions[int(OcGroup::Hf)]) {
                for (int pin = 0; pin < kAllPinCount; ++pin) {
                    s.setValue(actionKey(OcGroup::Swl, pin), actionSlug(m_pinActions[group][pin]));
                }
            }
            continue;
        }
        for (int pin = 0; pin < kAllPinCount; ++pin) {
            store(actionKey(OcGroup(group), pin), actionSlug(m_pinActions[group][pin]), defaultSlug);
        }
    }
    store(QStringLiteral("%1/%2").arg(base, QLatin1String(kDxFollowsBandKey)),
          m_dxFollowsBand ? kTrue : kFalse, kFalse);
    for (int group = 0; group < int(PinGroup::Count); ++group) {
        for (int pin = 0; pin < kAllPinCount; ++pin) {
            for (int tx = 0; tx < 2; ++tx) {
                store(ampPinKey(PinGroup(group), pin, tx != 0),
                      m_ampPins[group][pin][tx] ? kTrue : kFalse, kFalse);
            }
        }
    }
    // Not the AMP button (setAmpOn).
}

// Thetis Penny.cs:53-63 init: pins all 0; actions all MOX_TUNE_TWOTONE
// From Thetis HPSDR/Penny.cs:55-65 [@501e3f5]
void OcMatrix::resetDefaults()
{
    {
        QWriteLocker locker(&m_lock);
        if (m_ampHeldOff) { return; }
        // The DX ticks go only while they are on the page, so a reset in
        // "Switch by hand" loses nothing the operator cannot see.
        const int pins = m_dxFollowsBand ? kAllPinCount : kPinCount;
        for (auto& band : m_pins) {
            for (int pin = 0; pin < pins; ++pin) { band[pin].fill(false); }
        }
        for (auto& group : m_pinActions) { std::fill_n(group.begin(), pins, TXPinAction::MoxTuneTwoTone); }
        for (auto& group : m_ampPins) {
            for (int pin = 0; pin < pins; ++pin) { group[pin].fill(false); }
        }
    }
    // Issue #191: persist immediately. Reset OC defaults button calls
    // resetDefaults() with no follow-up save().
    save();
    emit changed();
}

} // namespace NereusSDR
