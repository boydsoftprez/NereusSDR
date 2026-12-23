// =================================================================
// src/core/TciProtocol.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/console.cs, original licence included below
//   Project Files/Source/Console/TCIServer.cs, original licence included below
//
// Modification history (NereusSDR):
//   2026-12-23: Transverters (VHF0-VHF13): vfo_limits reaches the highest
//               one, a vfo set answers where the slice is, and a receiver
//               with no slice reports no transverter gain. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): the transmit band is the slice's.
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-11-01: CW compatibility reporting by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex: share the selected CW wire
//                 mode across initial state, queries, acknowledgments and
//                 live broadcasts, retaining the radio's DSP sideband.
//   2026-10-27 - CW transmit, the TCI CW commands (R-CW-35) by J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code: cw_macros, cw_msg,
//                cw_terminal, cw_macros_stop, cw_macros_speed (set, query,
//                up, down), cw_macros_delay, cw_keyer_speed and keyer, after
//                TCIServer.cs TCICWController [v2.10.3.15], every macro and
//                keyer press through the CWX sender; cw_macros_empty, the
//                speed notifications and the init burst's real values.
//   2026-10-14 - Live TX dial visibility by J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code: the init burst's TX dial rule
//                moves into announcesTxSlice / txFrequencyFor, which the
//                live tune and TX handoff paths share.
//   2026-10-14 - Desktop-host TX dial correction by J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code: the initial TX dial reads the
//                bound slice only when it is one of this client's mapped
//                receivers, so another device's slice never leaks.
//   2026-10-14 - Initial TX dial correction by J.J. Boyd (KG4VCF),
//                AI-assisted via OpenAI Codex: read the arbiter-bound slice
//                for late clients, preserving RX and separate XIT state.
//   2026-10-12 - Dynamic receiver availability correction by J.J. Boyd
//                (KG4VCF), AI-assisted via OpenAI Codex: exact mapped slice
//                existence gates initial/query and live RX/TX availability.
//   2026-10-12 — Transmit receiver state adaptation by J.J. Boyd
//                (KG4VCF), with AI-assisted transformation via Anthropic
//                Claude Code; attribution remediation via OpenAI Codex.
// =================================================================

// --- From console.cs ---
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

//

// --- From TCIServer.cs ---
/*  TCIServer.cs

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
//

// Historical attribution context: NereusSDR-original — parser + dispatch shells ported from
// Thetis TCIServer.cs:4900-5197 [v2.10.3.13]. Handler bodies are stubs;
// Phase 5+ adds individual cases via the matrix runner.

// src/core/TciProtocol.cpp  (NereusSDR)
// NereusSDR-original — TCI command protocol handler implementation.
//
// Parser ported from Thetis TCIServer.cs:4900-4924 [v2.10.3.13].
// Two-switch dispatch shape from Thetis TCIServer.cs:4924-5197 [v2.10.3.13].
//
// This file REPLACES the Phase 1 stub (commit 77d27b3).
//
// Modification history (NereusSDR):
//   2026-05-10 — Phase 3J-1 Task 3.1 by J.J. Boyd (KG4VCF);
//                AI-assisted transformation via Anthropic Claude Code.
//   2026-09-23 - R3 receiver audio plan, Task 4 (R-R3-42, R-R3-25) by
//                J.J. Boyd (KG4VCF): remote-window branches in the init
//                burst, trx, vfo and modulation. AI-assisted transformation
//                via Anthropic Claude Code.
//   2026-09-24 - R-R3-48 / R-R3-25: the Core's station server is
//                receive-only too (transmitRefused()). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-09-24 - R-R3-48 / R-R3-25: the station server refuses TX profile
//                and XIT changes while receive-only
//                (isTransmitSettingChange). J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-09-25 - R-R3-49 / R-R3-42 (parity Task 3): in a remote window
//                tx_profile_ex selects the Core's profile and is not echoed
//                at once; TciServer broadcasts the Core's profile when it
//                arrives, as Thetis's TXProfileChangedHandlers do. J.J.
//                Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-24 - Receiver and transmit gaps plan, Task 7 fix wave
//                (R-R3-49): trx set no longer broadcasts the requested
//                state; the asking app hears the transmitter's real state
//                and every app hears changes from moxStateChanged, as
//                Thetis handleTrxMessage does. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-09-25 - Receiver and transmit gaps plan, Task 12 (R-R3-49) by
//                J.J. Boyd (KG4VCF): if with each VFO and centre change,
//                dds carries the centre, one if builder, gate-tagged
//                drained lines. AI-assisted transformation via Anthropic
//                Claude Code.
//   2026-09-25 - iPhone app Task 73 (R-IOS-02, ruling 5.13): a slice write
//                gate; a per-receiver set command naming a slice the gate
//                refuses changes nothing and is answered as its query.
//                NereusSDR-original. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-09-25 - iPhone app plan Task 35 (R-IOS-13, ruling 8.14): a remote
//                window that forwards transmit leaves the trx answer to
//                TciServer (the Core's verdict). NereusSDR-original. J.J.
//                Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-28 - Desktop-host receiver-to-owned-slice mapping.
//                NereusSDR-original, AI-assisted via OpenAI Codex.
//   2026-09-29 - Level Cal: calibration_ex carries the meter and display
//                calibration and goes to apps when either changes. J.J.
//                Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-12 - transmitReceiverNow: the receiver whose slice transmits,
//                for the trx and tune lines (Thetis's VFOBTX choice); the
//                init burst names it. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.

#include "TciProtocol.h"
#include <QSet>

#include <QHash>

#include "AppSettings.h"
#include "LogCategories.h"
#include "TciVolume.h"
#include "TciVfoCoalescer.h"
#include "models/Band.h"  // bandFromFrequency + bandLabel for tx_frequency_thetis
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "models/TransverterTable.h"
#include "models/CwKeyerController.h"
#include "core/CwxSender.h"
#include "core/CwTypes.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace NereusSDR {

// From Thetis TCIServer.cs:2260-2279 [v2.10.3.15] -- agcModeToTciMode.
// Ported verbatim, including the default-falls-to-"normal" branch.  Input
// is the upper-case enum-style name produced by RadioModel::agcMode()
// ("OFF" / "LONG" / "SLOW" / "MED" / "FAST" / "CUSTOM" / "FIXD"); output
// is the lowercase TCI wire token Thetis sends ("off" / "long" / "slow" /
// "normal" / "fast" / "custom").  Accepts MED / NORMAL / MEDIUM as
// synonyms for "normal" so client-set values that round-trip through the
// shim layer come back unchanged (Thetis tciModeToAgcMode at
// TCIServer.cs:2280-2303 normalises identically).
// static
bool TciProtocol::isTransmitSettingChange(const QString& command)
{
    QString text = command.trimmed();
    if (text.endsWith(QLatin1Char(';'))) {
        text.chop(1);
    }
    const qsizetype colon = text.indexOf(QLatin1Char(':'));
    if (colon < 0) {
        return false;   // tx_profile_ex with no arguments is a query
    }
    const QString name = text.left(colon).trimmed().toLower();
    const int argCount = int(text.mid(colon + 1).split(QLatin1Char(',')).size());
    if (name == QLatin1String("tx_profile_ex")) {
        return argCount >= 1;
    }
    if (name == QLatin1String("xit_enable") || name == QLatin1String("xit_offset")) {
        return argCount >= 2;
    }
    return false;
}

QString TciProtocol::tciAgcModeForWire(const QString& enumName)
{
    const QString u = enumName.trimmed().toUpper();
    if (u == QLatin1String("OFF")
     || u == QLatin1String("FIXD")
     || u == QLatin1String("FIXED")) { return QStringLiteral("off"); }
    if (u == QLatin1String("LONG"))   { return QStringLiteral("long"); }
    if (u == QLatin1String("SLOW"))   { return QStringLiteral("slow"); }
    if (u == QLatin1String("FAST"))   { return QStringLiteral("fast"); }
    if (u == QLatin1String("CUSTOM")) { return QStringLiteral("custom"); }
    // MED / NORMAL / MEDIUM all map to "normal" per agcModeToTciMode +
    // tciModeToAgcMode round-trip semantics.
    return QStringLiteral("normal");
}

TciProtocol::TciProtocol(QObject* radio, QObject* parent)
    : QObject(parent)
    , m_radio(radio)
{
    (void)m_radio;  // dereferenced in Phase 6+ via QMetaObject::invokeMethod for setters.
    hookCw();
}

// From Thetis TCIServer.cs:4900-4924 [v2.10.3.13] — text-frame parser.
// Strip trailing ';', split on first ':', case-insensitive command lookup.
// json_spot exception (parts[0]=="spot" AND msg contains "[json]{") routes
// to set path; the actual JSON brace-aware splitter at TCIServer.cs:4785-4900
// is a Phase 12 (spot stubs) concern.
QString TciProtocol::handleCommand(const QString& command)
{
    // Holding a transmit value with no radio is for the operator's own edits in
    // the app. A logger's write that comes before the radio does is dropped, or
    // it would replace that radio's saved value at connect.
    std::optional<TransmitModel::HeldEditPause> notAnEdit;
    if (RadioModel* radio = cwRadio()) {
        notAnEdit.emplace(radio->transmitModel());
    }
    QString msg = command.trimmed();
    if (msg.endsWith(QLatin1Char(';'))) {
        msg.chop(1);
        msg = msg.trimmed();
    }
    if (msg.isEmpty()) {
        return {};
    }

    const int colonIdx = msg.indexOf(QLatin1Char(':'));
    QStringList parts;
    if (colonIdx >= 0) {
        parts << msg.left(colonIdx);
        parts << msg.mid(colonIdx + 1);
    } else {
        parts << msg;
    }

    const QString name = parts.at(0).toLower().trimmed();

    // From Thetis TCIServer.cs:4917 [v2.10.3.13] — json_spot detour.
    const bool jsonSpot = parts.size() >= 2 && name == QStringLiteral("spot")
                          && msg.toLower().indexOf(QStringLiteral("[json]{")) >= 0;

    if (parts.size() == 2 || jsonSpot) {
        const QStringList args = parts.at(1).split(QLatin1Char(','));
        // iPhone app Task 73 (ruling 5.13): a per-receiver command's set
        // form takes more arguments than its query form. When the gate
        // refuses the slice a set names, nothing changes and the app hears
        // the value the slice holds, as its query would answer. NereusSDR-
        // original: a Thetis console has one operating position.
        if (m_sliceWriteGate && !args.isEmpty()) {
            static const QHash<QString, int> kQueryArgs{
                {QStringLiteral("vfo"), 2},           {QStringLiteral("lock"), 1},
                {QStringLiteral("vfo_lock"), 2},      {QStringLiteral("modulation"), 1},
                {QStringLiteral("rx_filter_band"), 1}, {QStringLiteral("split_enable"), 1},
                {QStringLiteral("rx_mute"), 1},       {QStringLiteral("rx_nb_enable"), 1},
                {QStringLiteral("rx_bin_enable"), 1}, {QStringLiteral("rx_apf_enable"), 1},
                {QStringLiteral("rx_nf_enable"), 1},  {QStringLiteral("rx_anf_enable"), 1},
                {QStringLiteral("rx_nr_enable"), 1},  {QStringLiteral("rx_nr_enable_ex"), 1},
                {QStringLiteral("agc_mode"), 1},      {QStringLiteral("agc_gain"), 1},
                {QStringLiteral("sql_enable"), 1},    {QStringLiteral("sql_level"), 1},
                {QStringLiteral("rit_enable"), 1},    {QStringLiteral("rit_offset"), 1},
                {QStringLiteral("xit_enable"), 1},    {QStringLiteral("xit_offset"), 1},
                {QStringLiteral("rx_balance"), 2},    {QStringLiteral("rx_enable"), 1},
                {QStringLiteral("rx_ctun_ex"), 1},
            };
            const auto query = kQueryArgs.constFind(name);
            bool ok = false;
            const int rx = args.at(0).trimmed().toInt(&ok);
            // Queries whose answer does not come from the receiver's own
            // slice are answered for a receiver with no slice, as Thetis
            // answers them with RX2 off: rx_enable is false then
            // (TCIServer.cs:4624-4627 [v2.10.3.15], RX2Enabled && !MOX),
            // rx_nf_enable is the global notch (GetMNF, console.cs:52317-52330
            // [v2.10.3.15]: "mnf enabled globally") and split_enable is
            // VFOSplit (TCIServer.cs:3268-3275 [v2.10.3.15]), which NereusSDR
            // does not model and answers false. Every other query Thetis
            // answers from RX2's own state, which a receiver with no slice
            // does not have, so those and every set stay dropped.
            static const QSet<QString> kVacantReceiverQueries{
                QStringLiteral("rx_enable"), QStringLiteral("rx_nf_enable"),
                QStringLiteral("split_enable"),
            };
            const bool vacantAnswered = query != kQueryArgs.cend()
                                        && args.size() == *query
                                        && kVacantReceiverQueries.contains(name);
            if (m_receiverSliceMap && query != kQueryArgs.cend() && ok
                && !receiverAvailableNow(rx) && !vacantAnswered) {
                return {};
            }
            // A vfo set can name one receiver and write another's slice
            // (RX2's VFO B, or Use RX1 VFO A for RX2 VFO A): gate the slice
            // actually written.
            int gatedRx = rx;
            if (name == QStringLiteral("vfo") && args.size() >= 2) {
                bool chanOk = false;
                const int chan = args.at(1).trimmed().toInt(&chanOk);
                if (chanOk) { gatedRx = vfoTarget(rx, chan).rx; }
            }
            if (query != kQueryArgs.cend() && args.size() > *query && ok
                && !m_sliceWriteGate(receiverSlice(gatedRx))) {
                return handleSetCommand(name, args.mid(0, *query));
            }
        }
        return handleSetCommand(name, args);
    }
    return handleQueryCommand(name);
}

bool TciProtocol::hasPendingNotification() const
{
    return !m_pendingNotifications.isEmpty() || !m_pendingDrained.isEmpty();
}

QString TciProtocol::takePendingNotification()
{
    return takePendingLine().frame;
}

// Task 12 (R-R3-49). Direct lines first, then drained ones: the order the
// single queue had, since a drain always appended after what was queued.
TciProtocol::PendingLine TciProtocol::takePendingLine()
{
    if (!m_pendingNotifications.isEmpty()) {
        return PendingLine{m_pendingNotifications.takeFirst(), std::nullopt};
    }
    if (!m_pendingDrained.isEmpty()) {
        return m_pendingDrained.takeFirst();
    }
    return {};
}

// Phase 15: drain coalesced VFO updates into m_pendingNotifications.
// Called by TciServer from the 5ms drain timer (and by tst_tci_matrix_runner
// after each handleCommand for synchronous test-model compatibility).
// From Thetis TCIServer.cs:1722-1727 [v2.10.3.13] — outbound-coalesced map.
//
// Task 12 (R-R3-49): if and dds lines are rendered here, from the state the
// slice has settled on, and every drained line keeps the gate its event
// bound to it. A centre event (dds:rx plus if:rx,0@centre) whose centre is
// the one last sent is dropped whole.
void TciProtocol::drainCoalescedNotifications()
{
    const QList<TciVfoCoalescer::Entry> entries = m_vfoCoalescer.drainEntries();

    // Receivers whose centre event moved nothing this tick.
    QList<int> unmovedCentres;
    for (const auto& e : entries) {
        if (e.key.startsWith(QLatin1String("dds:"))) {
            const int rx = e.key.mid(4).toInt();
            const qint64 dds = readDdsHz(rx);
            const auto last = m_lastBroadcastDdsHz.constFind(rx);
            if (last != m_lastBroadcastDdsHz.cend() && last.value() == dds) {
                unmovedCentres << rx;
            }
        }
    }

    for (const auto& e : entries) {
        QString frame = e.frame;
        if (e.key.startsWith(QLatin1String("dds:"))) {
            const int rx = e.key.mid(4).toInt();
            if (unmovedCentres.contains(rx)) {
                continue;
            }
            const qint64 dds = readDdsHz(rx);
            frame = buildDdsLine(rx, dds);
            // The drain is the only writer of the record: it sends to every
            // app, so it is the only sender whose dds every app has seen.
            // An init burst goes to one new app and must not stand in for
            // the others (whole-branch review M3, R-R3-49).
            m_lastBroadcastDdsHz.insert(rx, dds);
        } else if (e.key.startsWith(QLatin1String("if:"))) {
            // Key shape: if:<rx>,<chan>@<event>.
            const qsizetype at = e.key.indexOf(QLatin1Char('@'));
            const QStringList rc = e.key.mid(3, at - 3).split(QLatin1Char(','));
            const int rx = rc.value(0).toInt();
            const int chan = rc.value(1).toInt();
            if (e.key.endsWith(QLatin1String("@centre")) && unmovedCentres.contains(rx)) {
                continue;
            }
            // Use RX1 VFO A for RX2 VFO A: an if:1,0 queued for receiver
            // 0's VFO is read from receiver 0.
            const auto sourceIt = m_ifSourceReceiver.constFind(e.key);
            const int source = sourceIt != m_ifSourceReceiver.cend() ? sourceIt.value() : -1;
            m_ifSourceReceiver.remove(e.key);
            frame = source >= 0 ? buildIfLineFrom(rx, chan, source)
                                : buildIfLineForRx(rx, chan);
        }
        PendingLine line{frame, std::nullopt};
        if (e.tag >= 0 && e.tag < TciUpdateGap::kGateCount) {
            line.gate = static_cast<TciUpdateGap::Gate>(e.tag);
        }
        m_pendingDrained.append(line);
    }
}

// Phase 3J-1 closeout (2026-05-22): bench bug fix.  See header comment for
// the full divergence rationale.  Both methods run on the main thread per
// the m_pendingNotifications thread-safety contract documented at the
// member declaration -- callers are responsible for ensuring the connecting
// signal fires on the same Qt thread.
void TciProtocol::enqueueLocalBroadcast(const QString& frame)
{
    if (frame.isEmpty()) { return; }
    const int colon = frame.indexOf(QLatin1Char(':'));
    if (colon < 0) { m_pendingNotifications.append(frame); return; }
    static const QSet<QString> kSliceLines{
        QStringLiteral("sql_enable"), QStringLiteral("sql_level"),
        QStringLiteral("lock"), QStringLiteral("vfo_lock"),
        QStringLiteral("rx_mute"), QStringLiteral("rit_enable"),
        QStringLiteral("rit_offset"), QStringLiteral("xit_enable"),
        QStringLiteral("xit_offset"), QStringLiteral("rx_balance"),
        QStringLiteral("rx_nb_enable"), QStringLiteral("rx_nr_enable"),
        QStringLiteral("rx_nr_enable_ex"), QStringLiteral("rx_anf_enable"),
        QStringLiteral("rx_volume"), QStringLiteral("rx_apf_enable"),
        QStringLiteral("rx_bin_enable"), QStringLiteral("modulation"),
        QStringLiteral("rx_filter_band"), QStringLiteral("agc_mode"),
        QStringLiteral("agc_gain"), QStringLiteral("split_enable")
    };
    if (!kSliceLines.contains(frame.left(colon))) {
        m_pendingNotifications.append(frame);
        return;
    }
    const int comma = frame.indexOf(QLatin1Char(','), colon + 1);
    if (comma < 0) { return; }
    bool ok = false;
    const int sliceId = frame.mid(colon + 1, comma - colon - 1).toInt(&ok);
    if (!m_receiverSliceMap) {
        if (ok && sliceId >= 0 && sliceId < kExposedReceiverCount) {
            m_pendingNotifications.append(frame);
        }
        return;
    }
    const int receiver = ok ? sliceReceiver(sliceId) : -1;
    if (receiver < 0) { return; }
    m_pendingNotifications.append(frame.left(colon + 1) + QString::number(receiver)
                                  + frame.mid(comma));
}

// VFO push routes through the coalescer (Layer 3 of the Thetis 3-layer
// throttle, TCIServer.cs:1722-1727 [v2.10.3.13]).  Emits the same triplet
// that buildInitialRadioStateLines produces for the same rx, so the live
// client sees identical wire format after operator tuning.  TX frequency
// follows TXFreq's single-RX !VFOBTX path (mirrors RX1 VFO A); full
// VFOBTX/multi-RX logic lands with Phase 3F (see TXFreq cite in
// buildInitialRadioStateLines).
void TciProtocol::enqueueLocalBroadcastVfo(int rxIndex, qint64 hz, bool isTxBound)
{
    const int sliceId = rxIndex;
    rxIndex = sliceReceiver(rxIndex);
    if (rxIndex < 0 || rxIndex >= kExposedReceiverCount) {
        // A slice this client has no receiver for keeps its dial off the
        // wire even while it holds TX (announcesTxSlice).
        if (isTxBound && announcesTxSlice(sliceId)) { enqueueLocalBroadcastTxFrequency(hz); }
        return;
    }
    // Task 12 (R-R3-49): if then vfo for each channel, both on the VFO gate.
    // From Thetis TCIServer.cs:1385-1398 [v2.10.3.15]:
    //   if (vfoData.sendIF) sendIF(vfoData.rx, vfoData.chan, (int)vfoData.offsetHz);
    //   sendVFO(vfoData.rx, vfoData.chan, (long)(vfoData.freqMHz * 1e6));
    // (and the same pair for duplicate_tochan). NereusSDR collapses VFO A/B
    // onto the slice, so both channels read the same hz and offset, as
    // Thetis's VFO B duplicated to channel 0 does. Format strings from
    // sendVFO / sendIF, TCIServer.cs:2099-2158 [v2.10.3.15].
    //
    // The if frame here is a placeholder: drainCoalescedNotifications
    // renders it from the settled state. Its key names the event, so a
    // centre event's if for the same channel in the same tick is a separate
    // slot and never merges with this one (rereview of the fix wave, N2).
    const int vfoGate = static_cast<int>(TciUpdateGap::Gate::Vfo);
    // One channel's if + vfo pair. labelRx is the receiver the lines name;
    // the if is read from rxIndex, the receiver whose VFO moved.
    const auto queuePair = [this, rxIndex, hz](int labelRx, int chan) {
        const QString ifKey = QStringLiteral("if:%1,%2@vfo").arg(labelRx).arg(chan);
        m_vfoCoalescer.update(ifKey, buildIfLine(labelRx, chan, 0), vfoGate);
        if (labelRx != rxIndex) {
            m_ifSourceReceiver.insert(ifKey, rxIndex);
        } else {
            m_ifSourceReceiver.remove(ifKey);
        }
        const QString vfoKey = QStringLiteral("vfo:%1,%2").arg(labelRx).arg(chan);
        m_vfoCoalescer.update(vfoKey, buildVfoLine(labelRx, chan, hz), vfoGate);
    };

    // The second-receiver VFO options, only with RX2 on (console.RX2Enabled
    // in every Thetis test below).
    const bool rx2On = rx2EnabledNow();

    // Receiver 0 is Thetis RX1 VFO A. From Thetis TCIServer.cs:7256-7269
    // [v2.10.3.15] (OnVFOAFrequencyChangeHandler):
    //   bVFOaUseRX2 = console.RX2Enabled && UseRX1VFOaForRX2VFOa;
    //   rx = bVFOaUseRX2 ? 1 : rx - 1, chan = 0
    // so with the option on, receiver 0's VFO goes out as receiver 1's
    // channel 0 only: the VFO A handler sends channel 0 alone, and with RX2
    // on Thetis's VFO B belongs to RX2 (console.cs:32951-32954
    // [v2.10.3.15], rx = 2), so nothing goes out as vfo:0,1 either.
    if (rxIndex == 0 && rx2On && useRx1VfoaForRx2VfoaSetting()) {
        queuePair(1, 0);
    } else if (rxIndex == 1 && rx2On) {
        // Receiver 1 is Thetis VFO B acting as RX2. From Thetis
        // TCIServer.cs:7295-7296 [v2.10.3.15] (OnVFOBFrequencyChangeHandler):
        //   duplicate_tochan = m_bCopyRX2VFObToVFOa && console.RX2Enabled ? 0 : -1,
        //   replace_if_duplicated = m_bCopyRX2VFObToVFOa && _replace_if_copy_RX2VFObToVFOa && console.RX2Enabled,
        // and the listener (TCIServer.cs:1385-1398 [v2.10.3.15]) sends
        // channel 1 unless replaced, then the copy on channel 0.
        const bool copy = copyRx2VfobToVfoaSetting();
        const bool forget = copy && forgetRx2VfobSetting();
        if (!copy) {
            queuePair(1, 1);
        } else if (forget) {
            queuePair(1, 0);
        } else {
            // Both channels, in Thetis's order: channel 1, then its copy on
            // channel 0 (TCIServer.cs:1385-1393 [v2.10.3.15]). A client that
            // acts on the last frame lands on channel 0, as with Thetis.
            queuePair(1, 1);
            queuePair(1, 0);
        }
    } else if (rxIndex == 0 && rx2On) {
        // With RX2 on, Thetis's VFO A handler sends channel 0 alone
        // (TCIServer.cs:7266-7269 [v2.10.3.15]) and VFO B is RX2's
        // (console.cs:32951-32954 [v2.10.3.15]), so receiver 0 has no
        // channel 1 of its own to send.
        queuePair(0, 0);
    } else {
        for (int chan = 0; chan < 2; ++chan) {
            queuePair(rxIndex, chan);
        }
    }
    // TX frequency: emit only from the receiver actually driving the
    // transmitter. Codex review round 6, PR #293.
    //
    // This used to test rxIndex == 0, the single-RX !VFOBTX path, with a
    // comment saying the caller would decide once 3F multi-pan landed the
    // full TXFreq logic. It has landed. TxSliceArbiter binds TX to any slice,
    // so rxIndex == 0 was wrong in both directions at once: tuning Slice A
    // advertised A as the transmit frequency while the transmitter was on B,
    // and tuning B, the slice that actually was transmitting, advertised
    // nothing at all. A TCI client following tx_frequency was pointed at the
    // wrong receiver with no indication anything had changed.
    //
    // The caller answers it, because TciProtocol holds no RadioModel.
    if (isTxBound) {
        enqueueLocalBroadcastTxFrequency(hz);
    }
}

// Task 12 (R-R3-49). From Thetis TCIServer.cs:1378-1382 [v2.10.3.15]:
//   if (vfoData.cen)
//   {
//       sendDDS(vfoData.rx, (long)(vfoData.centreMHz * 1e6));
//       if (vfoData.sendIF) sendIF(vfoData.rx, vfoData.chan, (int)vfoData.offsetHz);
//   }
// with chan = 0 (OnCentreFrequencyChanged, TCIServer.cs:7369-7378
// [v2.10.3.15]). Both lines on the centre gate; both rendered at drain.
void TciProtocol::enqueueLocalBroadcastCentre(int rxIndex)
{
    rxIndex = sliceReceiver(rxIndex);
    if (rxIndex < 0 || rxIndex >= kExposedReceiverCount) { return; }
    const int centreGate = static_cast<int>(TciUpdateGap::Gate::Centre);
    m_vfoCoalescer.update(QStringLiteral("dds:%1").arg(rxIndex),
                          buildDdsLine(rxIndex, 0), centreGate);
    m_vfoCoalescer.update(QStringLiteral("if:%1,0@centre").arg(rxIndex),
                          buildIfLine(rxIndex, 0, 0), centreGate);
}

// Split out of enqueueLocalBroadcastVfo, Codex review round 6, PR #293.
//
// tx_frequency and tx_frequency_thetis carry no receiver index, so they are
// legal to send for ANY slice that has the transmitter, including Slice C or
// beyond, which are internal and never appear as a trx:N. The vfo: and dds:
// frames above are the opposite: they are tagged, and must not name a
// receiver past the advertised trx_count. Keeping the untagged pair
// separately callable is what lets the TX-handoff broadcast publish the new
// transmit frequency without also announcing a receiver that does not exist
// on the wire.
//
// From Thetis sendTXFrequencyChanged at TCIServer.cs:2246-2259 [v2.10.3.13].
QString TciProtocol::txBandLabel(qint64 hz) const
{
    // The announced slice's own band, which can be a transverter's: the
    // transmit slice, or receiver 0's in its place (txFrequencyFor).
    const auto* const radio = qobject_cast<const RadioModel*>(m_radio);
    const SliceModel* slice = radio != nullptr ? radio->txBoundSlice() : nullptr;
    if (radio != nullptr && (slice == nullptr || !announcesTxSlice(slice->sliceIndex()))) {
        slice = radio->sliceById(receiverSlice(0));
    }
    return bandLabel(slice != nullptr && static_cast<qint64>(slice->frequency()) == hz
                         ? slice->band() : bandFromFrequency(static_cast<double>(hz)));
}

void TciProtocol::enqueueLocalBroadcastTxFrequency(qint64 hz)
{
    const int txGate = static_cast<int>(TciUpdateGap::Gate::TxFrequency);
    const QString txKey   = QStringLiteral("tx_frequency");
    const QString txFrame = QStringLiteral("tx_frequency:%1;").arg(hz);
    m_vfoCoalescer.update(txKey, txFrame, txGate);
    // bespoke tx_frequency_thetis -- read the SAME rx2Enabled state used
    // by buildInitialRadioStateLines so the live broadcast doesn't flip
    // RX2 from true to false between init and the first VFO move (review
    // P2 #3, 2026-05-22).  VFOBTX still hardcoded false until Phase 3F
    // multi-pan lands the full TXFreq logic per console.cs:11345-11369
    // [v2.10.3.15].  Format from sendTXFrequencyChanged at
    // TCIServer.cs:2249-2254 [v2.10.3.15]: tx_frequency_thetis:hz,band,
    // rx2en,txvfob.
    const bool rx2en = rx2EnabledNow();
    const QString band = txBandLabel(hz);
    const QString txThetisKey = QStringLiteral("tx_frequency_thetis");
    const QString txThetisFrame =
        QStringLiteral("tx_frequency_thetis:%1,%2,%3,false;")
            .arg(hz)
            .arg(band)
            .arg(rx2en ? QStringLiteral("true") : QStringLiteral("false"));
    m_vfoCoalescer.update(txThetisKey, txThetisFrame, txGate);
}

// From Thetis TCIServer.cs:2512-2552 [v2.10.3.13] — sendInitialisationData
// emits 8 wrapper lines + buildInitialRadioState() + ready;.
QStringList TciProtocol::buildInitBurst() const
{
    QStringList lines;
    auto& s = AppSettings::instance();

    // From Thetis TCIServer.cs:2515-2520 [v2.10.3.13]
    //MW0LGE_22 emulate ee3 protocol
    //
    // Phase 3J-1 bench fix (2026-05-11): default to True (was False).  WSJT-X
    // and Hamlib's TCI driver gate TCI-audio mode on recognising the server
    // identifier — they enable TCI audio ONLY when the server advertises as
    // ExpertSDR3 / SunSDR2PRO.  An unknown identifier (e.g. "Thetis" alone,
    // or "NereusSDR") makes WSJT-X fall back to non-TCI audio: the radio
    // keys via the trx command but WSJT-X never streams TX_AUDIO_STREAM
    // frames, and it sends `trx:0,true;` (without the `,tci` suffix)
    // because it never entered TCI-audio mode.  Bench-verified symptom
    // exactly matched.  These keys also get wiped by the AppSettings
    // unknown-key purge on save, so the user's explicit "True" setting
    // doesn't survive a normal app exit — defaulting to True works around
    // both issues.
    const bool emulateEsdr3 = s.value(QStringLiteral("TciEmulateExpertSDR3Protocol"),
                                      QStringLiteral("True")).toString()
                              == QStringLiteral("True");
    const QString protocolName = emulateEsdr3
        ? QStringLiteral("ExpertSDR3")
        : QStringLiteral("Thetis");
    lines << QStringLiteral("protocol:%1,2.0;").arg(protocolName);

    // From Thetis TCIServer.cs:2523-2528 [v2.10.3.13]
    //MW0LGE_22 emulate sunsdr
    //
    // Phase 3J-1 bench fix (2026-05-11): default to True (see
    // TciEmulateExpertSDR3Protocol comment above for the full rationale).
    const bool emulateSunSdr = s.value(QStringLiteral("TciEmulateSunSDR2Pro"),
                                       QStringLiteral("True")).toString()
                               == QStringLiteral("True");
    // NereusSDR divergence: HardwareSpecific.Model has no NereusSDR equivalent;
    // hardcode "NereusSDR" until Phase 4 Task 4.2 wires RadioModel state.
    const QString deviceName = emulateSunSdr
        ? QStringLiteral("SunSDR2PRO")
        : QStringLiteral("NereusSDR");
    lines << QStringLiteral("device:%1;").arg(deviceName);

    // From Thetis TCIServer.cs:2529 [v2.10.3.13]
    // R-R3-42 / R-R3-25: a remote window's receivers belong to a Core that
    // does not transmit for it, so it tells the app it only receives.
    // R-R3-48: so does the Core's station server until remote transmit.
    lines << (transmitRefused() ? QStringLiteral("receive_only:true;")
                                : QStringLiteral("receive_only:false;"));

    // From Thetis TCIServer.cs:2530 [v2.10.3.13] — locked at 2 per design doc §1.2;
    // Slice C/D are NereusSDR-internal and not exposed via TCI in Phase 3J-1.
    // Reads kExposedReceiverCount so the live-broadcast gate in TciServer
    // cannot drift from the count advertised here (Codex round 6, PR #293).
    lines << QStringLiteral("trx_count:%1;").arg(kExposedReceiverCount);

    // From Thetis TCIServer.cs:2531 [v2.10.3.13]
    lines << QStringLiteral("channels_count:2;");

    // From Thetis TCIServer.cs:2533 [v2.10.3.13] — sendVFOLimits(0, MaxFreq*1e6).
    // Phase 4 Task 4.1 hardcodes 64 MHz; Task 4.2 wires RadioModel state.
    // Thetis raises MaxFreq for its 2 m transverter (console.cs:20637
    // [v2.10.3.15]); here the limit reaches the highest one that is on, or an
    // app that keeps to it could not tune there.
    lines << QStringLiteral("vfo_limits:0,%1;").arg(highestVfoHz());

    // From Thetis TCIServer.cs:2535-2536 [v2.10.3.13] — sendIFLimits(-halfSample, halfSample).
    // halfSample = SampleRateRX1 / 2. Phase 4 Task 4.1 hardcodes 96000 (192 kHz / 2);
    // Task 4.2 wires RadioModel state.
    lines << QStringLiteral("if_limits:-96000,96000;");

    // From Thetis TCIServer.cs:2538-2544 [v2.10.3.13]
    // MW0LGE_22b modulations are upper in sun, so replicate
    const bool cwluBecomesCw = s.value(QStringLiteral("TciCwluBecomesCw"),
                                       QStringLiteral("False")).toString()
                               == QStringLiteral("True");
    const QString cwSuffix = cwluBecomesCw
        ? QStringLiteral("cwl,cwu,cw")
        : QStringLiteral("cwl,cwu");
    const QString modList = QStringLiteral("am,sam,dsb,lsb,usb,nfm,fm,digl,digu,%1")
                                .arg(cwSuffix).toUpper();
    lines << QStringLiteral("modulations_list:%1;").arg(modList);

    // From Thetis TCIServer.cs:2546 [v2.10.3.13] — sendInitialRadioState body.
    // Phase 4 Task 4.2 fills the body (~75-87 wire lines per Sweep D).
    lines.append(buildInitialRadioStateLines());

    // From Thetis TCIServer.cs:2548 [v2.10.3.13]
    lines << QStringLiteral("ready;");

    return lines;
}

// From Thetis TCIServer.cs:2363-2510 [v2.10.3.13] — sendInitialRadioState body.
// Upstream tags preserved: //MW0LGE (from cited TCIServer.cs:2412) [v2.10.3.15]
// Emits up to 97 wire frames (subset depending on bSend + bRX2Enabled flags).
// Phase 4 Task 4.2 ports the source order, 6 inline comments verbatim, and
// the typo-fix divergence (design doc §7 row 1). Value args are hardcoded
// placeholders; Phase 6+ wires RadioModel state via QMetaObject::invokeMethod.
//
// audioGainToDb(gain): if gain<=0 → -60.0; if gain>=1 → 0.0;
//   else 20*log10(gain). From Thetis TCIServer.cs:4553-4562 [v2.10.3.13].
// linearToDbVolume(volume): maps [0..100] linearly to [-60..0] dB, clamped.
//   From Thetis TCIServer.cs:4110-4120 [v2.10.3.13].
QStringList TciProtocol::buildInitialRadioStateLines() const
{
    QStringList lines;
    auto& s = AppSettings::instance();

    // From Thetis TCIServer.cs:2365 [v2.10.3.13]
    const bool bSend = s.value(QStringLiteral("TciSendInitialFrequencyStateOnConnect"),
                               QStringLiteral("True")).toString()
                       == QStringLiteral("True");

    // bRX2Enabled -- From Thetis TCIServer.cs:2489 [v2.10.3.15] reads
    // consoleThreadSafe.RX2Enabled (console.cs:37278 [v2.10.3.15] -- backed by
    // chkRX2.Checked + the rx2_enabled member).  NereusSDR's equivalent is
    // receiver 1 having a slice (rx2EnabledNow).
    const bool bRX2Enabled = rx2EnabledNow();
    // Receiver 1 has no slice on the desktop host. Thetis still sends its
    // receiver-1 lines with RX2 off (TCIServer.cs:2486-2651 [v2.10.3.15];
    // only lock(1) is skipped, at 2596-2599) from RX2's own dormant state,
    // or from RX1's VFO B for vfo:1,*. NereusSDR has no such state for a
    // receiver with no slice, and receiverSlice() would read receiver 0's
    // slice in its place, so those lines are not sent. The receiver-1
    // lines whose value does not come from receiver 1's slice are still
    // sent: rx_enable, rx_nf_enable (global), calibration_ex, split_enable,
    // tx_enable, rx_channel_enable, trx, tune and iq_stop.
    const bool rx1Vacant = m_receiverSliceMap && !receiverAvailableNow(1);

    // Helper: read a qint64 RadioModel accessor via QMetaObject::invokeMethod.
    // Mirrors the query-path pattern at handleVfoCommand below (line ~1140).
    // Qt::DirectConnection is safe because TciServer pumps on the same thread
    // as RadioModel (main), and tests pin single-thread via QTEST_GUILESS_MAIN.
    const auto readVfoHz = [this](int rx, int chan) -> qint64 {
        qint64 hz = 0;
        QMetaObject::invokeMethod(m_radio, "vfoHz",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(qint64, hz),
                                  Q_ARG(int, receiverSlice(rx)),
                                  Q_ARG(int, chan));
        return hz;
    };

    // From Thetis TCIServer.cs:2493-2502 [v2.10.3.15] -- sendDDS/sendVFO read
    // consoleThreadSafe.CentreFrequency / CentreRX2Frequency / VFOAFreq /
    // VFOBFreq. NereusSDR collapses VFO B onto the slice's single VFO; both
    // channels of a slice read the same value.
    const qint64 rx1FreqHz  = readVfoHz(0, 0);
    const qint64 rx2FreqHz  = readVfoHz(1, 0);
    // From Thetis TCIServer.cs:2101-2122 [v2.10.3.15] (sendVFO): with
    // bVFOaUseRX2 = RX2Enabled && UseRX1VFOaForRX2VFOa, vfo:1,0 reads
    // VFOAFreq (receiver 0) instead of VFOBFreq. sendIF is not affected.
    const qint64 rx2VfoaHz = bRX2Enabled && useRx1VfoaForRx2VfoaSetting()
        ? rx1FreqHz : rx2FreqHz;
    // From Thetis TCIServer.cs:2505 [v2.10.3.15] -- sendTXFrequencyChanged
    // uses consoleThreadSafe.TXFreq.  Full TXFreq logic at
    // console.cs:11345-11369 [v2.10.3.15]:
    //   if (!rx2_enabled) {
    //       tx_freq = chkVFOBTX.Checked ? VFOBFreq : VFOAFreq;
    //   } else {
    //       if      (chkVFOBTX.Checked)   tx_freq = VFOBFreq;
    //       else if (chkVFOSplit.Checked) tx_freq = VFOASubFreq;
    //       else if (chkVFOATX.Checked)   tx_freq = VFOAFreq;
    //   }
    //
    // NereusSDR selects transmit through the arbiter's bound slice, which
    // may be an internal slice beyond the two exposed TCI receivers. Thetis
    // TXFreq above is the selected dial, without XIT; XIT enable/offset are
    // sent separately (TCIServer.cs:2587-2594 [v2.10.3.15]). Keep the legacy
    // RX1 fallback for synthetic models and an unresolved transmit binding.
    // With a receiver map (desktop-host mode) this client sees only its
    // mapped slices; a bound slice this client has no receiver for never
    // has its dial announced, and RX1 is used instead (txFrequencyFor,
    // shared with the live paths).
    qint64 txFreqHz = rx1FreqHz;
    if (const auto* radio = qobject_cast<const RadioModel*>(m_radio)) {
        if (const SliceModel* txSlice = radio->txBoundSlice()) {
            txFreqHz = txFrequencyFor(txSlice->sliceIndex(),
                                      static_cast<qint64>(txSlice->frequency()));
        }
    }
    // Derive the band label from the TX frequency. Thetis reads
    // consoleThreadSafe.TXBand directly; NereusSDR derives via
    // Band::bandFromFrequency (IARU Region 2 lookup) + bandLabel ("20m"
    // lowercase format), matching the golden capture format
    // (tx_frequency_thetis:14250000,20m,false,false;).
    const QString txBand    = txBandLabel(txFreqHz);

    // Per-rx mode reader -- From Thetis TCIServer.cs:2508-2509 [v2.10.3.15] --
    // sendMode reads consoleThreadSafe.RX1DSPMode / RX2DSPMode and uppercases.
    // NereusSDR's mode() shim already returns uppercase canonical names.
    const auto readMode = [this](int rx) -> QString {
        QString m;
        QMetaObject::invokeMethod(m_radio, "mode",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(QString, m),
                                  Q_ARG(int, receiverSlice(rx)));
        return m;
    };
    const QString modeUpper[2] = { readMode(0), readMode(1) };

    // Per-rx filter readers -- From Thetis TCIServer.cs:2511-2512 [v2.10.3.15] --
    // sendFilterBand reads RX1FilterLow/High and RX2FilterLow/High.
    const auto readFilterLow = [this](int rx) -> int {
        int v = 0;
        QMetaObject::invokeMethod(m_radio, "filterLow",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(int, v),
                                  Q_ARG(int, receiverSlice(rx)));
        return v;
    };
    const auto readFilterHigh = [this](int rx) -> int {
        int v = 0;
        QMetaObject::invokeMethod(m_radio, "filterHigh",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(int, v),
                                  Q_ARG(int, receiverSlice(rx)));
        return v;
    };
    const int filterLow[2]  = { readFilterLow(0),  readFilterLow(1)  };
    const int filterHigh[2] = { readFilterHigh(0), readFilterHigh(1) };

    // MOX -- From Thetis TCIServer.cs:2515-2516 [v2.10.3.15] reads
    // consoleThreadSafe.MOX.  NereusSDR's mox() shim mirrors this.
    bool mox = false;
    QMetaObject::invokeMethod(m_radio, "mox",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, mox));

    // TUNE -- From Thetis TCIServer.cs:2636-2637 [v2.10.3.15] reads
    // consoleThreadSafe.TUN (console.cs:18677-18684 [v2.10.3.15] -- backed
    // by chkTUN.Checked).  NereusSDR's equivalent is the m_isTuning latch
    // (set true by setTune(true), cleared by completeTuneOff() after the
    // tune-off settle delay; semantically identical to Thetis chkTUN).
    // Exposed via RadioModel::tune() Q_INVOKABLE shim added alongside this
    // commit.
    bool tune = false;
    QMetaObject::invokeMethod(m_radio, "tune",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, tune));

    // NR -- From Thetis TCIServer.cs:2519-2526 [v2.10.3.15]:
    //   for (int rx = 1; rx <= 2; rx++) {
    //       int nr = consoleThreadSafe.GetSelectedNR(rx);  // 0 = off
    //       sendNREnable(zeroBaseRx, nr > 0, false, nr);
    //       sendNREnable(zeroBaseRx, nr > 0, true,  nr);
    //   }
    // Thetis collapses "off" -> 0 in GetSelectedNR.  NereusSDR splits the
    // state in two: rxNr(rx) is the bool gate (true iff active), rxNrIndex(rx)
    // is the preferred slot (1..N) even when NR is off.  To match Thetis
    // semantics we read BOTH and collapse: if the gate is off the slot reads
    // as 0; otherwise the stored slot.
    const auto readRxNrSlot = [this](int rx) -> int {
        bool on = false;
        QMetaObject::invokeMethod(m_radio, "rxNr",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, on),
                                  Q_ARG(int, receiverSlice(rx)));
        if (!on) {
            return 0;  // collapse to Thetis "NR off" sentinel
        }
        int idx = 0;
        QMetaObject::invokeMethod(m_radio, "rxNrIndex",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(int, idx),
                                  Q_ARG(int, receiverSlice(rx)));
        return idx;
    };
    const int rx1nr = readRxNrSlot(0);
    const int rx2nr = readRxNrSlot(1);

    // ── invokeMethod readers (one per Q_INVOKABLE signature) ───────────
    // Each lambda mirrors the query-path pattern in handleVfoCommand
    // (Qt::DirectConnection; TciServer pumps on the same thread as
    // RadioModel, so no cross-thread hop).  Lambdas exist purely to
    // collapse the QMetaObject::invokeMethod ceremony to a single call
    // site -- if a real RadioModel method renames, this is the only file
    // that needs to learn the new name.

    const auto readIntPerRx = [this](const char* method, int rx) -> int {
        int v = 0;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(int, v),
                                  Q_ARG(int, receiverSlice(rx)));
        return v;
    };
    const auto readBoolPerRx = [this](const char* method, int rx) -> bool {
        bool v = false;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, v),
                                  Q_ARG(int, receiverSlice(rx)));
        return v;
    };
    // For shims that take the TCI receiver index rather than a slice id.
    const auto readBoolForReceiver = [this](const char* method, int rx) -> bool {
        bool v = false;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, v),
                                  Q_ARG(int, rx));
        return v;
    };
    const auto readQStringPerRx = [this](const char* method, int rx) -> QString {
        QString v;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(QString, v),
                                  Q_ARG(int, receiverSlice(rx)));
        return v;
    };
    const auto readDoublePerRxChan = [this](const char* method, int rx, int chan) -> double {
        double v = 0.0;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(double, v),
                                  Q_ARG(int, receiverSlice(rx)),
                                  Q_ARG(int, chan));
        return v;
    };
    const auto readDoublePerRx = [this](const char* method, int rx) -> double {
        double v = 0.0;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(double, v),
                                  Q_ARG(int, receiverSlice(rx)));
        return v;
    };
    const auto readIntGlobal = [this](const char* method) -> int {
        int v = 0;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(int, v));
        return v;
    };
    const auto readBoolGlobal = [this](const char* method) -> bool {
        bool v = false;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, v));
        return v;
    };
    const auto readQStringGlobal = [this](const char* method) -> QString {
        QString v;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(QString, v));
        return v;
    };
    const auto readQStringListGlobal = [this](const char* method) -> QStringList {
        QStringList v;
        QMetaObject::invokeMethod(m_radio, method,
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(QStringList, v));
        return v;
    };

    // ── Per-rx AGC reuses the existing per-method lambdas defined above. ──
    // The four agcMode/agcGain values were wired in the earlier vfo/mode/
    // filter pass.  Re-declared here using the generic readers so the
    // earlier lambdas don't outlive their use site.
    const QString agcMode[2] = { readQStringPerRx("agcMode", 0),
                                  readQStringPerRx("agcMode", 1) };
    const int     agcGain[2] = { readIntPerRx("agcGain", 0),
                                  readIntPerRx("agcGain", 1) };

    // ── Per-rx volume (per Thetis TCIServer.cs:2554-2557 [v2.10.3.15]) ─────
    //   rx1vol    = audioGainToDb(RX0Gain / 100f)  // main RX1 audio
    //   rx1Subvol = audioGainToDb(RX1Gain / 100f)  // sub  RX1 audio
    //   rx2vol    = audioGainToDb(RX2Gain / 100f)  // main RX2 audio
    // Thetis uses three SEPARATE physical gain sliders (RX0Gain, RX1Gain,
    // RX2Gain at console.cs:11464-11534 [v2.10.3.15]); each is an int [0..100]
    // mapped via the LOG curve audioGainToDb (TCIServer.cs:4778-4787
    // [v2.10.3.15]).
    //
    // Phase 3F Sub-Epic J Task 10 closeout: NereusSDR has no sub-receiver
    // model (no analog of Thetis's RX1-sub slider), so a single per-slice AF
    // gain -- SliceModel::afGain, read here via RadioModel::afGain(rx) --
    // stands in for BOTH of a receiver's channels.  This mirrors the
    // collapse Thetis itself already applies to RX2: sendRxVolume(1, 1,
    // rx2vol) reuses rx2vol for RX2's "sub" slot too (TCIServer.cs:2557),
    // because Thetis has no RX2-sub gain slider either.  Before this fix all
    // four slots read the single radio-global afLinear (the separate master
    // AF slider, Thetis's "AF" console field / handleVolume), so a client
    // asking for receiver 1's volume got receiver 0's, and moving the master
    // volume moved every slot at once.
    //
    // Mapping decision (protocol-facing, documented here per the handler
    // convention): TCI receiver N, channel M -> slice id N.  Channel M is
    // not consulted (both channels of a receiver report the same afGain, as
    // above), and N maps straight to a slice id via sliceById(N) -- the same
    // convention setMode/mode, setFilterBand/filterLow, setAgcMode/agcMode
    // and every other per-rx shim in RadioModel.cpp already use (rx is
    // passed straight to sliceById(rx), never remapped through a list
    // position). RadioModel::afGain(rx) falls back to the active slice when
    // sliceById(rx) resolves to nothing, rather than defaulting to 0 (which
    // a TCI client would read as "muted") or silently reusing whatever
    // sliceById(0) returns -- see RadioModel.cpp's afGain(int rx) for the
    // fallback.
    const int rx1AfGainVal = readIntPerRx("afGain", 0);
    const int rx2AfGainVal = readIntPerRx("afGain", 1);
    const double rx1vol    = tciAudioGainToDb(rx1AfGainVal / 100.0);
    const double rx1Subvol = tciAudioGainToDb(rx1AfGainVal / 100.0);
    const double rx2vol    = tciAudioGainToDb(rx2AfGainVal / 100.0);

    // Per-rx per-chan balance via rxBalance(rx, chan) shim.  Thetis maps
    // GetBal -> "40.0 - (pan * 0.8)" at sendInitialRadioState; the shim
    // already stores in TCI's F2-dB space so we forward verbatim.
    const double bal[2][2] = {
        { readDoublePerRxChan("rxBalance", 0, 0), readDoublePerRxChan("rxBalance", 0, 1) },
        { readDoublePerRxChan("rxBalance", 1, 0), readDoublePerRxChan("rxBalance", 1, 1) }
    };

    // CTUN per-rx -- From Thetis TCIServer.cs:2578-2579 [v2.10.3.15] -- sendCTUN.
    const bool ctun[2] = { readBoolPerRx("rxCtun", 0), readBoolPerRx("rxCtun", 1) };

    // TX profiles -- From Thetis TCIServer.cs:2581-2582 [v2.10.3.15] -- sendTXProfiles
    // + sendTXProfile(consoleThreadSafe.TXProfile).
    const QStringList txProfiles = readQStringListGlobal("txProfilesList");
    const QString     txProfile  = readQStringGlobal("txProfile");

    // Per-rx calibration -- From Thetis TCIServer.cs:2584-2585 [v2.10.3.15] --
    // CalibrationChanged(0/1) which fires sendCalibration with the
    // five-value tuple.  RadioModel stores the same tuple per slice.
    const double calMeter[2]   = { readDoublePerRx("calibrationMeter", 0),
                                    readDoublePerRx("calibrationMeter", 1) };
    const double calDisplay[2] = { readDoublePerRx("calibrationDisplay", 0),
                                    readDoublePerRx("calibrationDisplay", 1) };
    const double calXvtr[2]    = { transverterGainDb(0), transverterGainDb(1) };
    const double cal6m[2]      = { readDoublePerRx("calibrationSixMeter", 0),
                                    readDoublePerRx("calibrationSixMeter", 1) };
    const double calTxDisp[2]  = { readDoublePerRx("calibrationTxDisplay", 0),
                                    readDoublePerRx("calibrationTxDisplay", 1) };

    // RIT / XIT -- From Thetis TCIServer.cs:2587-2594 [v2.10.3.15] -- both
    // emitted per-rx but driven by the single radio-global RITOn/XITOn/
    // RITValue/XITValue values.  NereusSDR's shim signatures match.
    const bool ritOn = readBoolGlobal("ritEnable");
    const bool xitOn = readBoolGlobal("xitEnable");
    const int  ritVal = readIntGlobal("ritOffset");
    const int  xitVal = readIntGlobal("xitOffset");
    // The hosted desktop has several independent slice owners. Its TCI
    // receivers read their own slices rather than the station-level active
    // slice, which may belong to a phone.
    const auto ritOnFor = [this, ritOn](int rx) {
        const SliceModel* slice = mappedSlice(rx);
        return slice ? slice->ritEnabled() : ritOn;
    };
    const auto xitOnFor = [this, xitOn](int rx) {
        const SliceModel* slice = mappedSlice(rx);
        return slice ? slice->xitEnabled() : xitOn;
    };
    const auto ritValFor = [this, ritVal](int rx) {
        const SliceModel* slice = mappedSlice(rx);
        return slice ? slice->ritHz() : ritVal;
    };
    const auto xitValFor = [this, xitVal](int rx) {
        const SliceModel* slice = mappedSlice(rx);
        return slice ? slice->xitHz() : xitVal;
    };

    // VFO locks -- From Thetis TCIServer.cs:2595-2599 [v2.10.3.15] -- lock(0)
    // always emitted; lock(1) only when bRX2Enabled.  sendAllVFOLocks emits
    // the four-line vfo_lock cross-product per Thetis sendAllVFOLocks.
    const bool vfoALock = readBoolPerRx("lock", 0);
    const bool vfoBLock = readBoolPerRx("lock", 1);

    // Squelch per-rx -- From Thetis TCIServer.cs:2601-2604 [v2.10.3.15].
    const bool sqlEn[2]    = { readBoolPerRx("sqlEnable", 0), readBoolPerRx("sqlEnable", 1) };
    const int  sqlLevel[2] = { readIntPerRx("sqlLevel", 0),   readIntPerRx("sqlLevel", 1) };

    // DIGL / DIGU click-tune offsets -- From Thetis TCIServer.cs:2605-2606
    // [v2.10.3.15] -- sendDiglOffset(consoleThreadSafe.DIGLClickTuneOffset) /
    // sendDiguOffset(consoleThreadSafe.DIGUClickTuneOffset).  Thetis stores
    // these as radio-global Console private members (console.cs:14693 for
    // digl_click_tune_offset default 2210 Hz; console.cs:14658 for
    // digu_click_tune_offset default 1500 Hz).
    //
    // NereusSDR architectural divergence: per-slice storage on SliceModel
    // (m_diglOffsetHz / m_diguOffsetHz; defaults 0 Hz per SliceModel.h:928-929)
    // rather than radio-global.  Per-slice was chosen for the multi-slice
    // future where each slice may run a different DIG profile.  For the TCI
    // init burst we expose the ACTIVE slice's value as the radio's "current"
    // offset.  When the operator switches active slices, sendInitialRadioState
    // is not re-fired; client must read DIGL/DIGU changes via the dedicated
    // notification stream (Phase 15 / coalescer).
    //
    // The Q_INVOKABLE shims RadioModel::diglOffset / diguOffset (added
    // alongside this commit) return the active slice value, falling back to
    // 0 when no slice is active (matches the SliceModel default; safe for
    // pre-connect TCI client probes).
    int diglOffset = 0;
    QMetaObject::invokeMethod(m_radio, "diglOffset",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, diglOffset));
    int diguOffset = 0;
    QMetaObject::invokeMethod(m_radio, "diguOffset",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, diguOffset));

    // CW macro defaults -- From Thetis TCIServer.cs:6950-6973 [v2.10.3.15]
    // (GetCwMacrosSpeed / GetCwMacrosDelay / GetCwKeyerSpeed): each returns
    // m_cwController's value when present, else a hardcoded default.
    // The Thetis null-controller defaults are 30 / 0 / 30:
    //   return m_cwController != null ? m_cwController.GetMacroSpeed() : 30;
    //   return m_cwController != null ? m_cwController.GetMacroDelayMs() : 0;
    //   return m_cwController != null ? m_cwController.GetKeyerSpeed()  : 30;
    // CW transmit (R-CW-35): with a RadioModel the values are the CWX
    // speed, the CWX PTT delay (CwxSender::kPttDelayMs, the hidden udPtt)
    // and the keyer speed, as Thetis's controller reads CWXForm.WPM,
    // CWXForm.PTTDelayMs and CATCWSpeed (TCIServer.cs:8346-8396
    // [v2.10.3.15]). Any other radio object (the test mocks) has no
    // controller and keeps the null-controller defaults below.
    int cwMacrosSpeed = 30;  // WPM (Thetis null-controller default)
    int cwMacrosDelay = 0;   // ms  (Thetis null-controller default)
    int cwKeyerSpeed  = 30;  // WPM (Thetis null-controller default)
    if (RadioModel* cwModel = cwRadio()) {
        cwMacrosSpeed = cwModel->transmitModel().cwxSpeed();
        cwMacrosDelay = CwxSender::kPttDelayMs;
        cwKeyerSpeed = cwModel->transmitModel().cwKeyerSpeed();
    }

    // Split per-rx -- From Thetis TCIServer.cs:2615-2616 [v2.10.3.15].
    const bool split[2] = { readBoolPerRx("split", 0), readBoolPerRx("split", 1) };

    // IQ / audio stream config -- From Thetis TCIServer.cs:2642-2647
    // [v2.10.3.15].
    const int     iqSampleRate        = readIntGlobal("iqSampleRate");
    const int     audioSampleRate     = readIntGlobal("audioSampleRate");
    const QString audioSampleType     = readQStringGlobal("audioStreamSampleType");
    const int     audioStreamChannels = readIntGlobal("audioStreamChannels");
    const int     audioStreamSamples  = readIntGlobal("audioStreamSamples");

    // Phase 3J-1 closeout Item 5 (2026-05-12): honor the
    // TciTxStreamBufferingMs AppSetting written by the Setup → Audio TCI
    // page.  Previously hardcoded to 50; the spin-box wrote a key the
    // server ignored, so the operator's chosen pre-buffer never reached
    // TCI clients.  Range [10..200] matches AudioTciPage's spin-box and
    // Thetis's `udTCIStreamAudioBufferingTime` constraint
    // (Setup.designer.cs:58610-58620 [v2.10.3.13]).  Default 50 ms
    // matches Thetis's m_txStreamAudioBufferingMs default
    // (TCIServer.cs:790 [v2.10.3.13]).
    int txStreamBufferingMs =
        s.value(QStringLiteral("TciTxStreamBufferingMs"), 50).toInt();
    if (txStreamBufferingMs < 10)  { txStreamBufferingMs = 10; }
    if (txStreamBufferingMs > 200) { txStreamBufferingMs = 200; }

    // Mute / volume -- From Thetis TCIServer.cs:2649-2655 [v2.10.3.15].
    // sendMute(MUT || (MUT2 && bRX2Enabled)).  We expose globalMute() and
    // rxMute(rx) shims; the OR shape stays the same when bRX2Enabled
    // toggles.  sendMuteRX(0, MUT) + sendMuteRX(1, MUT2).
    const bool globalMute = readBoolGlobal("globalMute");
    const bool rx0Mute    = readBoolPerRx("rxMute", 0);
    const bool rx1Mute    = readBoolPerRx("rxMute", 1);
    // afLinear is the radio-global master AF slider (Thetis's separate "AF"
    // console field), NOT the per-slice gain rx_volume reads above -- see
    // the rx_volume mapping writeup earlier in this function for the split.
    const int afLinearVal  = readIntGlobal("afLinear");
    const double volumeDb  = tciLinearToDbVolume(afLinearVal);

    // monEnable -- From Thetis TCIServer.cs:2654 [v2.10.3.15] --
    // sendMONEnable(consoleThreadSafe.MON) where MON = chkMON.Checked
    // (console.cs:18656-18663 [v2.10.3.15]).  NereusSDR's equivalent lives
    // on TransmitModel as the m_monEnabled bool (default false, never
    // persisted -- safety: MON loads OFF always per Thetis audio.cs:406).
    // The RadioModel::monEnabled() Q_INVOKABLE shim (added alongside this
    // commit) forwards to TransmitModel::monEnabled.
    bool monEnable = false;
    QMetaObject::invokeMethod(m_radio, "monEnabled",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, monEnable));

    const double monVolDb = tciLinearToDbVolume(readIntGlobal("monLinear"));

    // powerOn -- From Thetis TCIServer.cs:2657 [v2.10.3.15] --
    // sendStartStop(consoleThreadSafe.PowerOn) where PowerOn = chkPower.Checked
    // (console.cs:19799-19803 [v2.10.3.15]).  In Thetis these are two distinct
    // concepts: chkPower toggles whether the radio is actively streaming
    // (separate from "is the radio reachable / network-connected").
    //
    // NereusSDR architectural divergence: there is no separate Power button.
    // Connection IS power -- the moment a radio is connected, it streams.
    // RadioModel::powerOn() Q_INVOKABLE shim (added alongside this commit)
    // therefore returns isConnected().  This is consistent with how the rest
    // of the NereusSDR UI treats connection state (no Off-but-connected
    // mode).  Bench impact: TCI clients see start; while connected, stop;
    // would only be emitted if NereusSDR adds a "soft off" mode later.
    bool powerOn = false;
    QMetaObject::invokeMethod(m_radio, "powerOn",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, powerOn));

    // From Thetis TCIServer.cs:2368-2383 [v2.10.3.13] — bSend gate.
    if (bSend) {
        // From Thetis TCIServer.cs:2370-2379 [v2.10.3.13]
        // Task 12 (R-R3-49): dds is the centre and if the offset from it,
        // through the same builders the live path uses. Thetis sendDDS(rx)
        // reads CentreFrequency / CentreRX2Frequency (TCIServer.cs:2402-2410
        // [v2.10.3.15]); the if sign divergence is at ifOffsetHz.
        lines << buildDdsLineForRx(0);
        if (!rx1Vacant) { lines << buildDdsLineForRx(1); }
        lines << buildIfLineForRx(0, 0);
        lines << buildIfLineForRx(0, 1);
        // NereusSDR divergence (design doc §7 row 1): Thetis TCIServer.cs:2374-2375
        // [v2.10.3.13] calls sendIF(1,1) TWICE (copy-paste bug). We emit the intended
        // (1,0)+(1,1) cross-product instead, matching the sendVFO enumeration below.
        if (!rx1Vacant) {
            lines << buildIfLineForRx(1, 0);
            lines << buildIfLineForRx(1, 1);
        }
        lines << buildVfoLine(0, 0, rx1FreqHz);
        // With RX2 on, sendVFO(0, 1) reads VFOBFreq, which is RX2's
        // (TCIServer.cs:2113-2114, console.cs:32951-32954 [v2.10.3.15]).
        lines << buildVfoLine(0, 1, bRX2Enabled ? rx2FreqHz : rx1FreqHz);
        if (!rx1Vacant) {
            lines << buildVfoLine(1, 0, rx2VfoaHz);
            lines << buildVfoLine(1, 1, rx2FreqHz);
        }

        //bespoke
        lines << buildTxFrequencyLine(txFreqHz);
        lines << buildTxFrequencyThetisLine(txFreqHz, txBand, bRX2Enabled, false);
    }

    // From Thetis TCIServer.cs:2385-2389 [v2.10.3.13]
    // A missing dynamic slice has no mode. Do not put an incomplete
    // modulation message (or an empty frame) in the initial burst.
    if ((!m_receiverSliceMap || receiverAvailableNow(0)) && !modeUpper[0].isEmpty()) {
        lines << buildModulationLine(0, modeUpper[0]);
    }
    if (!rx1Vacant && !modeUpper[1].isEmpty()) {
        lines << buildModulationLine(1, modeUpper[1]);
    }
    lines << buildRxFilterBandLine(0, filterLow[0], filterHigh[0]);
    if (!rx1Vacant) { lines << buildRxFilterBandLine(1, filterLow[1], filterHigh[1]); }

    // From Thetis TCIServer.cs:2391-2392 [v2.10.3.13]
    lines << buildRxEnableLine(0, receiverAvailableNow(0) && !mox);
    lines << buildRxEnableLine(1, bRX2Enabled && !mox);

    // From Thetis TCIServer.cs:2394-2403 [v2.10.3.13]
    lines << buildRxNrEnableLine(0, rx1nr > 0);
    if (!rx1Vacant) { lines << buildRxNrEnableLine(1, rx2nr > 0); }
    lines << buildRxNrEnableExLine(0, rx1nr > 0, rx1nr);
    if (!rx1Vacant) { lines << buildRxNrEnableExLine(1, rx2nr > 0, rx2nr); }
    lines << buildRxNbEnableLine(0, readBoolPerRx("rxNb", 0));
    if (!rx1Vacant) { lines << buildRxNbEnableLine(1, readBoolPerRx("rxNb", 1)); }
    lines << buildRxBinEnableLine(0, readBoolPerRx("rxBin", 0));
    if (!rx1Vacant) { lines << buildRxBinEnableLine(1, readBoolPerRx("rxBin", 1)); }

    // From Thetis TCIServer.cs:2405-2413 [v2.10.3.13]
    // Upstream tags preserved: //MW0LGE (from cited TCIServer.cs:2412) [v2.10.3.15]
    lines << buildRxAnfEnableLine(0, readBoolPerRx("rxAnf", 0));
    if (!rx1Vacant) { lines << buildRxAnfEnableLine(1, readBoolPerRx("rxAnf", 1)); }
    // Gate on !IsSetupFormNull; Phase 4 Task 4.2 always emits (no Setup form yet).
    lines << buildRxApfEnableLine(0, readBoolPerRx("rxApf", 0));
    if (!rx1Vacant) { lines << buildRxApfEnableLine(1, readBoolPerRx("rxApf", 1)); }
    // RadioModel::rxNf takes the receiver index (the flag is global:
    // GetMNF, console.cs:52317-52330 [v2.10.3.15]), not a slice id.
    lines << buildRxNfEnableLine(0, readBoolForReceiver("rxNf", 0));
    lines << buildRxNfEnableLine(1, readBoolForReceiver("rxNf", 1));

    // From Thetis TCIServer.cs:2415-2430 [v2.10.3.13]
    // Upstream tags preserved: //MW0LGE (from cited TCIServer.cs:2412) [v2.10.3.15]
    lines << buildRxVolumeLine(0, 0, rx1vol);
    lines << buildRxVolumeLine(0, 1, rx1Subvol);
    if (!rx1Vacant) {
        lines << buildRxVolumeLine(1, 0, rx2vol);
        lines << buildRxVolumeLine(1, 1, rx2vol);
    }
    lines << buildRxBalanceLine(0, 0, bal[0][0]);
    lines << buildRxBalanceLine(0, 1, bal[0][1]);
    if (!rx1Vacant) {
        lines << buildRxBalanceLine(1, 0, bal[1][0]);
        lines << buildRxBalanceLine(1, 1, bal[1][1]);
    }

    // From Thetis TCIServer.cs:2427-2433 [v2.10.3.13].
    // Normalise enum-style names to TCI wire tokens via tciAgcModeForWire
    // (review P2 #2, 2026-05-22): RadioModel::agcMode returns "MED" / "FAST"
    // etc., but Thetis emits the lowercase normalised form via
    // agcModeToTciMode (TCIServer.cs:2260-2279 [v2.10.3.15]).  Without this
    // pass real clients see frames like "agc_mode:0,MED;" instead of
    // "agc_mode:0,normal;".
    lines << buildAgcModeLine(0, tciAgcModeForWire(agcMode[0]));
    if (!rx1Vacant) { lines << buildAgcModeLine(1, tciAgcModeForWire(agcMode[1])); }
    lines << buildAgcGainLine(0, agcGain[0]);
    if (!rx1Vacant) { lines << buildAgcGainLine(1, agcGain[1]); }
    lines << buildRxCtunExLine(0, ctun[0]);
    if (!rx1Vacant) { lines << buildRxCtunExLine(1, ctun[1]); }

    // From Thetis TCIServer.cs:2435-2439 [v2.10.3.13]
    lines << buildTxProfilesExLine(txProfiles);
    lines << buildTxProfileExLine(txProfile);
    lines << buildCalibrationExLine(0, calMeter[0], calDisplay[0], calXvtr[0], cal6m[0], calTxDisp[0]);
    // Only the transverter gain is a slice's own, and transverterGainDb never
    // gives receiver 1 receiver 0's.
    lines << buildCalibrationExLine(1, calMeter[1], calDisplay[1], calXvtr[1], cal6m[1], calTxDisp[1]);

    //lock
    //TODO rx channel enable
    //rit/xit

    // From Thetis TCIServer.cs:2445-2452 [v2.10.3.13]
    // RITOn / XITOn / RITValue / XITValue are global in Thetis; the desktop
    // host keeps them per slice, so a receiver with no slice has none.
    lines << buildRitEnableLine(0, ritOnFor(0));
    if (!rx1Vacant) { lines << buildRitEnableLine(1, ritOnFor(1)); }
    lines << buildXitEnableLine(0, xitOnFor(0));
    if (!rx1Vacant) { lines << buildXitEnableLine(1, xitOnFor(1)); }
    lines << buildRitOffsetLine(0, ritValFor(0));
    if (!rx1Vacant) { lines << buildRitOffsetLine(1, ritValFor(1)); }
    lines << buildXitOffsetLine(0, xitValFor(0));
    if (!rx1Vacant) { lines << buildXitOffsetLine(1, xitValFor(1)); }

    // From Thetis TCIServer.cs:2453-2458 [v2.10.3.13]
    lines << buildLockLine(0, vfoALock);
    if (bRX2Enabled) {
        lines << buildLockLine(1, vfoBLock);
    }
    lines.append(buildAllVfoLocksLines(bRX2Enabled, vfoALock, vfoBLock));

    // From Thetis TCIServer.cs:2459-2464 [v2.10.3.13]
    lines << buildSqlEnableLine(0, sqlEn[0]);
    if (!rx1Vacant) { lines << buildSqlEnableLine(1, sqlEn[1]); }
    lines << buildSqlLevelLine(0, sqlLevel[0]);
    if (!rx1Vacant) { lines << buildSqlLevelLine(1, sqlLevel[1]); }
    lines << buildDiglOffsetLine(diglOffset);
    lines << buildDiguOffsetLine(diguOffset);

    // From Thetis TCIServer.cs:2465-2470 [v2.10.3.13] — gated on m_server != null
    // (always true in our port; Phase 6+ reads from server config object).
    lines << buildCwMacrosSpeedLine(cwMacrosSpeed);
    lines << buildCwMacrosDelayLine(cwMacrosDelay);
    lines << buildCwKeyerSpeedLine(cwKeyerSpeed);

    // From Thetis TCIServer.cs:2472-2476 [v2.10.3.13]
    lines << buildSplitEnableLine(0, split[0]);
    lines << buildSplitEnableLine(1, bRX2Enabled && split[1]);
    // R-R3-42 / R-R3-25: neither receiver can transmit from a remote window.
    lines << buildTxEnableLine(0, receiverAvailableNow(0) && !transmitRefused() && !mox);
    lines << buildTxEnableLine(1, !transmitRefused() && bRX2Enabled && !mox);

    // From Thetis TCIServer.cs:2478-2481 [v2.10.3.13]
    lines << buildRxChannelEnableLine(0, 0, receiverAvailableNow(0));
    lines << buildRxChannelEnableLine(0, 1, false);  // GetSubRX(1) placeholder
    lines << buildRxChannelEnableLine(1, 0, bRX2Enabled);
    // no sub rx on rx2
    lines << buildRxChannelEnableLine(1, 1, false);

    // From Thetis TCIServer.cs:2483-2487 [v2.10.3.13]
    // VFOBTX && bRX2Enabled is receiver 1 transmitting
    // (transmitReceiverNow).
    const bool vfoBTx = transmitReceiverNow() == 1;
    lines << buildTrxLine(0, mox && !vfoBTx);
    lines << buildTrxLine(1, mox && vfoBTx);
    lines << buildTuneLine(0, tune && !vfoBTx);
    lines << buildTuneLine(1, tune && vfoBTx);

    // From Thetis TCIServer.cs:2489-2497 [v2.10.3.13]
    lines << buildIqStopLine(0);
    lines << buildIqStopLine(1);
    lines << buildIqSampleRateLine(iqSampleRate);
    lines << buildAudioSampleRateLine(audioSampleRate);
    lines << buildAudioStreamSampleTypeLine(audioSampleType);
    lines << buildAudioStreamChannelsLine(audioStreamChannels);
    lines << buildAudioStreamSamplesLine(audioStreamSamples);
    lines << buildTxStreamAudioBufferingLine(txStreamBufferingMs);

    // From Thetis TCIServer.cs:2499-2505 [v2.10.3.13]
    lines << buildMuteLine(globalMute);
    lines << buildRxMuteLine(0, rx0Mute);
    if (!rx1Vacant) { lines << buildRxMuteLine(1, rx1Mute); }
    lines << buildVolumeLine(volumeDb);
    lines << buildMonEnableLine(monEnable);
    lines << buildMonVolumeLine(monVolDb);

    // From Thetis TCIServer.cs:2507 [v2.10.3.13]
    // MW0LGE_22b moved here to replicate sun
    lines << buildStartStopLine(powerOn);

    return lines;
}

// ── Freq / IF / VFO helpers ─────────────────────────────────────────────────

// From Thetis TCIServer.cs:2334-2348 [v2.10.3.13] — sendDDS format string.
QString TciProtocol::buildDdsLine(int rx, qint64 hz)
{
    // ddsFreq += GetDSPcwPitchShiftToZero(rx+1); //MW0LGE [2.9.0.7]
    //   [original inline comment from TCIServer.cs:2344 — cw pitch shift deferred to Phase 6+]
    return QStringLiteral("dds:%1,%2;").arg(rx).arg(hz);
}

// From Thetis TCIServer.cs:2096-2120 [v2.10.3.13] — sendIF format string.
// MW0LGE [2.9.0.7] note we invert with - (the cw pitch shift subtraction is
// part of sendIF; Phase 4 Task 4.2 hardcodes offsetHz = 0 for all IF lines).
QString TciProtocol::buildIfLine(int rx, int chan, qint64 offsetHz)
{
    return QStringLiteral("if:%1,%2,%3;").arg(rx).arg(chan).arg(offsetHz);
}

// Task 12 (R-R3-49). See the declaration for the Thetis cites, the sign
// divergence, and why neither DIG nor the //MW0LGE [2.9.0.7] CW pitch term
// is in it.
qint64 TciProtocol::ifOffsetHz(qint64 vfoHz, qint64 centreHz, int ritHz)
{
    return (vfoHz - centreHz) + ritHz;
}

namespace {
// Whether the radio object offers an invokable. Test doubles offer a subset,
// and invoking a missing method logs a warning on every drain.
bool radioHas(const QObject* radio, const char* normalizedSignature)
{
    return radio != nullptr
        && radio->metaObject()->indexOfMethod(normalizedSignature) >= 0;
}
} // namespace

qint64 TciProtocol::readVfoHzForRx(int rx, int chan) const
{
    qint64 hz = 0;
    if (!radioHas(m_radio, "vfoHz(int,int)")) {
        return 0;
    }
    QMetaObject::invokeMethod(m_radio, "vfoHz",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(qint64, hz),
                              Q_ARG(int, receiverSlice(rx)),
                              Q_ARG(int, chan));
    return hz;
}

// The centre of receiver rx's stream. A radio object without a centre
// accessor (a test double) has no pan, so its centre is its VFO.
qint64 TciProtocol::readDdsHz(int rx) const
{
    qint64 hz = 0;
    if (radioHas(m_radio, "ddsHz(int)")
        && QMetaObject::invokeMethod(m_radio, "ddsHz",
                                     Qt::DirectConnection,
                                     Q_RETURN_ARG(qint64, hz),
                                     Q_ARG(int, receiverSlice(rx)))) {
        return hz;
    }
    return readVfoHzForRx(rx, 0);
}

QString TciProtocol::buildIfLineForRx(int rx, int chan) const
{
    return buildIfLineFrom(rx, chan, rx);
}

QString TciProtocol::buildIfLineFrom(int labelRx, int chan, int sourceRx) const
{
    int ritHz = 0;
    if (radioHas(m_radio, "ritHzForRx(int)")) {
        QMetaObject::invokeMethod(m_radio, "ritHzForRx",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(int, ritHz),
                                  Q_ARG(int, receiverSlice(sourceRx)));
    }
    return buildIfLine(labelRx, chan,
                       ifOffsetHz(readVfoHzForRx(sourceRx, chan), readDdsHz(sourceRx), ritHz));
}

namespace {
bool readTciBool(const char* key, bool fallback)
{
    return AppSettings::instance()
               .value(QLatin1String(key),
                      fallback ? QStringLiteral("True") : QStringLiteral("False"))
               .toString()
           == QStringLiteral("True");
}
} // namespace

bool TciProtocol::copyRx2VfobToVfoaSetting()
{
    return readTciBool("TciCopyRx2VfobToVfoa", kTciCopyRx2VfobToVfoaDefault);
}

bool TciProtocol::forgetRx2VfobSetting()
{
    return readTciBool("TciForgetRx2VfoBOnDisconnect", kTciForgetRx2VfobDefault);
}

bool TciProtocol::useRx1VfoaForRx2VfoaSetting()
{
    return readTciBool("TciUseRx1VfoaForRx2Vfoa", kTciUseRx1VfoaForRx2VfoaDefault);
}

// bRX2Enabled -- From Thetis TCIServer.cs:2489 [v2.10.3.15] reads
// consoleThreadSafe.RX2Enabled (console.cs:37278 [v2.10.3.15]). RX2 is on
// when receiver 1 has a slice: with a receiver map (desktop hosting) the
// map's receiver 1, and without one slice 1, since trx:N is slice N there.
// RadioModel::rx2Enabled() is not used for a RadioModel: it reads the
// connection's active RX count, which is 0 until a connect sets it from
// the persisted count and does not follow slices, so the three RX2 VFO
// options never took effect on the Core's own server.
bool TciProtocol::rx2EnabledNow() const
{
    return receiverAvailableNow(1);
}

// NereusSDR adaptation of Thetis TCIServer.cs:2515-2516; 4617-4628
// [v2.10.3.15]: Thetis's RX1 always exists; either dynamic slice here may
// be absent. Never use receiverSlice's vacant-map fallback for existence.
bool TciProtocol::receiverAvailableNow(int receiver) const
{
    if (receiver < 0 || receiver >= kExposedReceiverCount) { return false; }
    const int sliceId = m_receiverSliceMap ? m_receiverSliceMap(receiver) : receiver;
    if (sliceId < 0) { return false; }
    if (const auto* radio = qobject_cast<const RadioModel*>(m_radio)) {
        return radio->sliceById(sliceId) != nullptr;
    }
    // Synthetic radios have no slice roster: preserve their RX0 convention
    // and their explicit RX2Enabled flag.
    if (receiver == 0) { return true; }
    bool on = false;
    if (radioHas(m_radio, "rx2Enabled()")) {
        QMetaObject::invokeMethod(m_radio, "rx2Enabled",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, on));
    }
    return on;
}

// The receiver that transmits, zero-based.
// From Thetis console.cs:29728 [v2.10.3.15]:
//   if (bOldMox != tx) MoxChangeHandlers?.Invoke(rx2_enabled && VFOBTX ? 2 : 1, bOldMox, tx); // MW0LGE_21a
// MW0LGE_21a [original inline comment from console.cs:29728]
// and console.cs:30208 [v2.10.3.15]:
//   if (oldTune != _tuning) TuneChangedHandlers?.Invoke(RX2Enabled && VFOBTX ? 2 : 1, oldTune, _tuning);
// Thetis's VFOBTX is receiver 1's slice carrying the transmit flag here:
// with a receiver map (desktop hosting) the map's receiver 1, and without
// one slice 1. The flag is read from the slice, not from TxSliceArbiter: a
// remote window's arbiter binds nothing (the Core chooses the slice), and
// the Core's choice arrives as the slice's flag. A test radio that is not a
// RadioModel transmits on receiver 0.
int TciProtocol::transmitReceiverNow() const
{
    if (!rx2EnabledNow()) {
        return 0;
    }
    const auto* radio = qobject_cast<const RadioModel*>(m_radio);
    if (!radio) {
        return 0;
    }
    const SliceModel* second = radio->sliceById(m_receiverSliceMap ? m_receiverSliceMap(1) : 1);
    return second && second->isTxSlice() ? 1 : 0;
}

// The receiver whose slice vfo:rx,chan reads and writes, and which of
// that slice's VFOs. From Thetis handleVFOMessage, TCIServer.cs:3884-3918
// and 3928-3951 [v2.10.3.15]: channel 1 of either receiver is VFOBFreq,
// which with RX2 on is RX2's (console.cs:32951-32954 [v2.10.3.15]), so it
// is receiver 1's slice and that slice's own frequency (channel 0: a slice
// has one); receiver 1 channel 0 is VFOAFreq when bVFOaUseRX2, receiver
// 0's, and VFOBFreq otherwise. With RX2 off each receiver is its own.
TciProtocol::VfoTarget TciProtocol::vfoTarget(int rx, int chan) const
{
    // Thetis acts on receivers 0 and 1 only (TCIServer.cs:3884-3918
    // [v2.10.3.15]); any other receiver keeps its own number and is
    // dropped as before.
    if (rx < 0 || rx >= kExposedReceiverCount || !rx2EnabledNow()) { return {rx, chan}; }
    if (chan == 1) { return {1, 0}; }
    if (rx == 1 && chan == 0 && useRx1VfoaForRx2VfoaSetting()) { return {0, 0}; }
    return {rx, chan};
}

QString TciProtocol::buildDdsLineForRx(int rx) const
{
    return buildDdsLine(rx, readDdsHz(rx));
}

// From Thetis TCIServer.cs:2061-2095 [v2.10.3.13] — sendVFO format string.
QString TciProtocol::buildVfoLine(int rx, int chan, qint64 hz)
{
    return QStringLiteral("vfo:%1,%2,%3;").arg(rx).arg(chan).arg(hz);
}

// From Thetis TCIServer.cs:2246-2259 [v2.10.3.13] — sendTXFrequencyChanged.
// Emits two frames: tx_frequency (lower-cased) and the bespoke tx_frequency_thetis.
// bespoke TCI command for anan to make life easier determining active TX frequency
// format is : tx_frequency_thetis:3700000,b80m,false,false;
// arg1 freq (long) / arg2 band b80m, b40m etc / arg3 rx2 enabled / arg4 tx on vfoB
QString TciProtocol::buildTxFrequencyLine(qint64 hz)
{
    return QStringLiteral("tx_frequency:%1;").arg(hz);
}

QString TciProtocol::buildTxFrequencyThetisLine(qint64 hz, const QString& band,
                                                 bool rx2en, bool txvfob)
{
    return QStringLiteral("tx_frequency_thetis:%1,%2,%3,%4;")
        .arg(hz)
        .arg(band)
        .arg(rx2en ? QStringLiteral("true") : QStringLiteral("false"))
        .arg(txvfob ? QStringLiteral("true") : QStringLiteral("false"));
}

// ── Mode / filter helpers ───────────────────────────────────────────────────

// From Thetis TCIServer.cs:2185-2191 [v2.10.3.15] -- sendMode's
// CWLUbecomesCW translation affects reporting only, never the DSP mode.
QString TciProtocol::tciModeForWire(const QString& modeUpper)
{
    const bool cwluBecomesCw = AppSettings::instance().value(
        QStringLiteral("TciCwluBecomesCw"), QStringLiteral("False")).toString()
        == QStringLiteral("True");
    if (cwluBecomesCw
        && (modeUpper == QStringLiteral("CWL") || modeUpper == QStringLiteral("CWU"))) {
        return QStringLiteral("CW");
    }
    return modeUpper;
}

// From Thetis TCIServer.cs:2136-2157 [v2.10.3.13] — sendMode format string.
// MW0LGE_22b mods are uppercase on the sun, replicate
QString TciProtocol::buildModulationLine(int rx, const QString& modeUpper)
{
    // NereusSDR: deleted slices have no mode. Like Thetis sendMode
    // (TCIServer.cs:2183 [v2.10.3.15], FIRST/LAST), send nothing in that
    // state. WSJT-X expects a mode argument and crashes on an empty one.
    //MW0LGE  [original inline comment from TCIServer.cs:2154]
    if (modeUpper.isEmpty()) {
        return {};
    }
    // MW0LGE_22b mods are uppcase on the sun, replicate
    // From Thetis TCIServer.cs:2193 [v2.10.3.15] -- sendMode format string.
    return QStringLiteral("modulation:%1,%2;").arg(rx).arg(tciModeForWire(modeUpper));
}

// From Thetis TCIServer.cs:2349-2353 [v2.10.3.13] — sendFilterBand.
// Adjacent sendDDS at TCIServer.cs:2344 carries: //MW0LGE [2.9.0.7]
QString TciProtocol::buildRxFilterBandLine(int rx, int lowHz, int highHz)
{
    return QStringLiteral("rx_filter_band:%1,%2,%3;").arg(rx).arg(lowHz).arg(highHz);
}

// ── RX-enable / NR / NB / BIN / ANF / APF / NF ────────────────────────────

// From Thetis TCIServer.cs:2279-2283 [v2.10.3.13] — sendRXEnable.
QString TciProtocol::buildRxEnableLine(int rx, bool en)
{
    return QStringLiteral("rx_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:4472-4480 [v2.10.3.13] — sendNrEnable (non-extended form).
// Upstream tags preserved: //MW0LGE (from cited TCIServer.cs:4482) [v2.10.3.15]
QString TciProtocol::buildRxNrEnableLine(int rx, bool en)
{
    return QStringLiteral("rx_nr_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:4472-4480 [v2.10.3.13] — sendNrEnable (extended form).
// Upstream tags preserved: //MW0LGE (from cited TCIServer.cs:4482) [v2.10.3.15]
QString TciProtocol::buildRxNrEnableExLine(int rx, bool en, int nrIndex)
{
    return QStringLiteral("rx_nr_enable_ex:%1,%2,%3;")
        .arg(rx)
        .arg(en ? QStringLiteral("true") : QStringLiteral("false"))
        .arg(nrIndex);
}

// From Thetis TCIServer.cs:1901-1905 [v2.10.3.13] — sendRxNbEnable.
QString TciProtocol::buildRxNbEnableLine(int rx, bool en)
{
    return QStringLiteral("rx_nb_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:1906-1910 [v2.10.3.13] — sendRxBinEnable.
QString TciProtocol::buildRxBinEnableLine(int rx, bool en)
{
    return QStringLiteral("rx_bin_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:4482-4487 [v2.10.3.13] — sendAnfEnable.
// Upstream tags preserved: //MW0LGE (from cited TCIServer.cs:4482) [v2.10.3.15]
QString TciProtocol::buildRxAnfEnableLine(int rx, bool en)
{
    return QStringLiteral("rx_anf_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:1911-1915 [v2.10.3.13] — sendRxApfEnable.
QString TciProtocol::buildRxApfEnableLine(int rx, bool en)
{
    return QStringLiteral("rx_apf_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:1916-1920 [v2.10.3.13] — sendRxNfEnable.
QString TciProtocol::buildRxNfEnableLine(int rx, bool en)
{
    return QStringLiteral("rx_nf_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// ── Volume / balance helpers ────────────────────────────────────────────────

// From Thetis TCIServer.cs:4563-4568 [v2.10.3.13] — sendRxVolume (F2 C-locale).
QString TciProtocol::buildRxVolumeLine(int rx, int chan, double db)
{
    return QStringLiteral("rx_volume:%1,%2,%3;")
        .arg(rx)
        .arg(chan)
        .arg(QString::number(db, 'f', 2));
}

// From Thetis TCIServer.cs:2187-2191 [v2.10.3.13] — sendRxBalance (F2 C-locale).
QString TciProtocol::buildRxBalanceLine(int rx, int chan, double bal)
{
    return QStringLiteral("rx_balance:%1,%2,%3;")
        .arg(rx)
        .arg(chan)
        .arg(QString::number(bal, 'f', 2));
}

// ── AGC helpers ─────────────────────────────────────────────────────────────

// From Thetis TCIServer.cs:2236-2240 [v2.10.3.13] — sendAgcMode.
QString TciProtocol::buildAgcModeLine(int rx, const QString& mode)
{
    return QStringLiteral("agc_mode:%1,%2;").arg(rx).arg(mode);
}

// From Thetis TCIServer.cs:2241-2245 [v2.10.3.13] — sendAgcGain.
QString TciProtocol::buildAgcGainLine(int rx, int gain)
{
    return QStringLiteral("agc_gain:%1,%2;").arg(rx).arg(gain);
}

// ── CTUN / TX profile / calibration ────────────────────────────────────────

// From Thetis TCIServer.cs:4690-4694 [v2.10.3.13] — sendCTUN (rx_ctun_ex suffix).
QString TciProtocol::buildRxCtunExLine(int rx, bool en)
{
    return QStringLiteral("rx_ctun_ex:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:4721-4731 [v2.10.3.13] — sendTXProfiles.
// Profiles are comma-separated; sendTXProfiles returns early if IsSetupFormNull.
// Phase 4 Task 4.2 always emits with the placeholder list.
QString TciProtocol::buildTxProfilesExLine(const QStringList& names)
{
    return QStringLiteral("tx_profiles_ex:%1;").arg(names.join(QLatin1Char(',')));
}

// From Thetis TCIServer.cs:4715-4720 [v2.10.3.13] — sendTXProfile.
QString TciProtocol::buildTxProfileExLine(const QString& active)
{
    return QStringLiteral("tx_profile_ex:%1;").arg(active);
}

// From Thetis TCIServer.cs:4766-4775 [v2.10.3.13] — sendCalibration (F6 C-locale).
QString TciProtocol::buildCalibrationExLine(int rx, double meter, double display,
                                             double xvtr, double sixMeter,
                                             double txDisplay)
{
    return QStringLiteral("calibration_ex:%1,%2,%3,%4,%5,%6;")
        .arg(rx)
        .arg(QString::number(meter, 'f', 6))
        .arg(QString::number(display, 'f', 6))
        .arg(QString::number(xvtr, 'f', 6))
        .arg(QString::number(sixMeter, 'f', 6))
        .arg(QString::number(txDisplay, 'f', 6));
}

// ── RIT / XIT helpers ───────────────────────────────────────────────────────

// From Thetis TCIServer.cs:1881-1885 [v2.10.3.13] — sendRITEnable.
QString TciProtocol::buildRitEnableLine(int rx, bool en)
{
    return QStringLiteral("rit_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:1886-1890 [v2.10.3.13] — sendXITEnable.
QString TciProtocol::buildXitEnableLine(int rx, bool en)
{
    return QStringLiteral("xit_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:1891-1895 [v2.10.3.13] — sendRITOffset.
QString TciProtocol::buildRitOffsetLine(int rx, int hz)
{
    return QStringLiteral("rit_offset:%1,%2;").arg(rx).arg(hz);
}

// From Thetis TCIServer.cs:1896-1900 [v2.10.3.13] — sendXITOffset.
QString TciProtocol::buildXitOffsetLine(int rx, int hz)
{
    return QStringLiteral("xit_offset:%1,%2;").arg(rx).arg(hz);
}

// ── Lock helpers ────────────────────────────────────────────────────────────

// From Thetis TCIServer.cs:1921-1925 [v2.10.3.13] — sendLock.
QString TciProtocol::buildLockLine(int rx, bool locked)
{
    return QStringLiteral("lock:%1,%2;").arg(rx).arg(locked ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:2032-2049 [v2.10.3.13] — sendAllVFOLocks logic.
// Uses sendVFOLock (TCIServer.cs:1926-1930) for the individual vfo_lock lines.
// When rx2Enabled: emits vfo_lock:0,0; vfo_lock:1,0; vfo_lock:1,1 (3 lines).
// When !rx2Enabled: emits vfo_lock:0,0; vfo_lock:0,1 (2 lines).
QStringList TciProtocol::buildAllVfoLocksLines(bool rx2Enabled,
                                                bool vfoALock, bool vfoBLock)
{
    QStringList out;
    const QString trueStr  = QStringLiteral("true");
    const QString falseStr = QStringLiteral("false");
    if (rx2Enabled) {
        // tryGetVFOLockState(0,0) → VFOALock
        out << QStringLiteral("vfo_lock:0,0,%1;").arg(vfoALock ? trueStr : falseStr);
        // tryGetVFOLockState(1,0) → VFOBLock
        out << QStringLiteral("vfo_lock:1,0,%1;").arg(vfoBLock ? trueStr : falseStr);
        // tryGetVFOLockState(1,1) → VFOBLock
        out << QStringLiteral("vfo_lock:1,1,%1;").arg(vfoBLock ? trueStr : falseStr);
    } else {
        // tryGetVFOLockState(0,0) → VFOALock
        out << QStringLiteral("vfo_lock:0,0,%1;").arg(vfoALock ? trueStr : falseStr);
        // tryGetVFOLockState(0,1) → VFOBLock
        out << QStringLiteral("vfo_lock:0,1,%1;").arg(vfoBLock ? trueStr : falseStr);
    }
    return out;
}

// ── SQL / DIGL / DIGU helpers ────────────────────────────────────────────────

// From Thetis TCIServer.cs:1931-1935 [v2.10.3.13] — sendSqlEnable.
QString TciProtocol::buildSqlEnableLine(int rx, bool en)
{
    return QStringLiteral("sql_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:1936-1940 [v2.10.3.13] — sendSqlLevel.
QString TciProtocol::buildSqlLevelLine(int rx, int level)
{
    return QStringLiteral("sql_level:%1,%2;").arg(rx).arg(level);
}

// From Thetis TCIServer.cs:2051-2055 [v2.10.3.13] — sendDiglOffset.
QString TciProtocol::buildDiglOffsetLine(int hz)
{
    return QStringLiteral("digl_offset:%1;").arg(hz);
}

// From Thetis TCIServer.cs:2056-2060 [v2.10.3.13] — sendDiguOffset.
QString TciProtocol::buildDiguOffsetLine(int hz)
{
    return QStringLiteral("digu_offset:%1;").arg(hz);
}

// ── CW macro helpers ─────────────────────────────────────────────────────────

// From Thetis TCIServer.cs:1941-1944 [v2.10.3.13] — sendCwMacrosSpeed.
QString TciProtocol::buildCwMacrosSpeedLine(int wpm)
{
    return QStringLiteral("cw_macros_speed:%1;").arg(wpm);
}

// From Thetis TCIServer.cs:1945-1948 [v2.10.3.13] — sendCwMacrosDelay.
QString TciProtocol::buildCwMacrosDelayLine(int ms)
{
    return QStringLiteral("cw_macros_delay:%1;").arg(ms);
}

// From Thetis TCIServer.cs:1949-1952 [v2.10.3.13] — sendCwKeyerSpeed.
QString TciProtocol::buildCwKeyerSpeedLine(int wpm)
{
    return QStringLiteral("cw_keyer_speed:%1;").arg(wpm);
}

// ── Split / TX-enable helpers ─────────────────────────────────────────────────

// From Thetis TCIServer.cs:1876-1880 [v2.10.3.13] — sendSplit.
QString TciProtocol::buildSplitEnableLine(int rx, bool en)
{
    return QStringLiteral("split_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:2284-2288 [v2.10.3.13] — sendTXEnable.
QString TciProtocol::buildTxEnableLine(int rx, bool en)
{
    return QStringLiteral("tx_enable:%1,%2;").arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// ── RX channel enable ─────────────────────────────────────────────────────────

// From Thetis TCIServer.cs:5887-5890 [v2.10.3.13] — sendRxChannelEnable.
QString TciProtocol::buildRxChannelEnableLine(int rx, int chan, bool en)
{
    return QStringLiteral("rx_channel_enable:%1,%2,%3;")
        .arg(rx)
        .arg(chan)
        .arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// ── MOX / TUNE helpers ────────────────────────────────────────────────────────

// From Thetis TCIServer.cs:2121-2131 [v2.10.3.13] — sendMOX (no ",tci" suffix in
// init burst; signalTCI=false always for initial state lines).
// Adjacent sendIF at TCIServer.cs:2116 carries: //MW0LGE [2.9.0.7] note we invert with -
QString TciProtocol::buildTrxLine(int rx, bool mox)
{
    return QStringLiteral("trx:%1,%2;").arg(rx).arg(mox ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:2274-2278 [v2.10.3.13] — sendTune.
QString TciProtocol::buildTuneLine(int rx, bool tuning)
{
    return QStringLiteral("tune:%1,%2;").arg(rx).arg(tuning ? QStringLiteral("true") : QStringLiteral("false"));
}

// ── IQ helpers ────────────────────────────────────────────────────────────────

// From Thetis TCIServer.cs:5814-5817 [v2.10.3.13] — sendIQStartStop (iq_stop form).
// Init burst always sends iq_stop (enable=false per Thetis sendIQStartStop(0,false)).
QString TciProtocol::buildIqStopLine(int rx)
{
    return QStringLiteral("iq_stop:%1;").arg(rx);
}

// From Thetis TCIServer.cs:5364-5370 [v2.10.3.13] — sendIQSampleRate.
QString TciProtocol::buildIqSampleRateLine(int sr)
{
    return QStringLiteral("iq_samplerate:%1;").arg(sr);
}

// ── Audio-stream helpers ──────────────────────────────────────────────────────

// From Thetis TCIServer.cs:5372-5375 [v2.10.3.13] — sendAudioSampleRate.
QString TciProtocol::buildAudioSampleRateLine(int sr)
{
    return QStringLiteral("audio_samplerate:%1;").arg(sr);
}

// From Thetis TCIServer.cs:5782-5785 [v2.10.3.15] -- sendAudioStreamSampleType.
// Thetis emits sampleType.ToString().ToLower() on the wire (TCIServer.cs:5784).
// Review P1 #1 fix (2026-05-22): always force lowercase here so the caller
// can pass either the enum-style name ("FLOAT32") or the wire form
// ("float32") and get the canonical Thetis output regardless.  Without
// this, the production RadioModel default of "Float32" capitalized was
// reaching real clients verbatim.
QString TciProtocol::buildAudioStreamSampleTypeLine(const QString& typeName)
{
    return QStringLiteral("audio_stream_sample_type:%1;").arg(typeName.toLower());
}

// From Thetis TCIServer.cs:5382-5385 [v2.10.3.13] — sendAudioStreamChannels.
QString TciProtocol::buildAudioStreamChannelsLine(int n)
{
    return QStringLiteral("audio_stream_channels:%1;").arg(n);
}

// From Thetis TCIServer.cs:5387-5390 [v2.10.3.13] — sendAudioStreamSamples.
QString TciProtocol::buildAudioStreamSamplesLine(int n)
{
    return QStringLiteral("audio_stream_samples:%1;").arg(n);
}

// From Thetis TCIServer.cs:5392-5395 [v2.10.3.13] — sendTxStreamAudioBuffering.
QString TciProtocol::buildTxStreamAudioBufferingLine(int ms)
{
    return QStringLiteral("tx_stream_audio_buffering:%1;").arg(ms);
}

// ── Mute / volume / MON helpers ───────────────────────────────────────────────

// From Thetis TCIServer.cs:2158-2162 [v2.10.3.13] — sendMute.
// Upstream tags preserved: //MW0LGE (from cited TCIServer.cs:2154) [v2.10.3.15]
QString TciProtocol::buildMuteLine(bool muted)
{
    return QStringLiteral("mute:%1;").arg(muted ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:2163-2167 [v2.10.3.13] — sendMuteRX.
QString TciProtocol::buildRxMuteLine(int rx, bool muted)
{
    return QStringLiteral("rx_mute:%1,%2;").arg(rx).arg(muted ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:2173-2179 [v2.10.3.13] — sendVolume.
// Clamped -60..0 dB; F1 C-locale. Thetis returns early if out of range;
// Phase 4 Task 4.2 hardcodes 0.0 dB which is within range.
QString TciProtocol::buildVolumeLine(double db)
{
    if (db < -60.0) { db = -60.0; }
    if (db >   0.0) { db =   0.0; }
    return QStringLiteral("volume:%1;").arg(QString::number(db, 'f', 1));
}

// From Thetis TCIServer.cs:2168-2172 [v2.10.3.13] — sendMONEnable.
QString TciProtocol::buildMonEnableLine(bool en)
{
    return QStringLiteral("mon_enable:%1;").arg(en ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:2180-2186 [v2.10.3.13] — sendMONVolume.
// Clamped -60..0 dB; F1 C-locale.
QString TciProtocol::buildMonVolumeLine(double db)
{
    if (db < -60.0) { db = -60.0; }
    if (db >   0.0) { db =   0.0; }
    return QStringLiteral("mon_volume:%1;").arg(QString::number(db, 'f', 1));
}

// ── Start / stop ──────────────────────────────────────────────────────────────

// From Thetis TCIServer.cs:1868-1875 / 2354-2360 [v2.10.3.13] — sendStartStop.
QString TciProtocol::buildStartStopLine(bool powerOn)
{
    return powerOn ? QStringLiteral("start;") : QStringLiteral("stop;");
}

// NereusSDR architectural divergence — Slice A/B/C/D maps to trx:N wire format.
// Identity through Phase 3; same mapping in subsequent phases (design doc §1.2).
int TciProtocol::sliceToTrx(int slice) { return slice; }
int TciProtocol::trxToSlice(int trx) { return trx; }

int TciProtocol::receiverSlice(int receiver) const
{
    if (!m_receiverSliceMap) { return receiver; }
    const int mapped = m_receiverSliceMap(receiver);
    // Init-burst reads of a vacant receiver must never fall back to a
    // station-level active slice owned by somebody else.
    return mapped >= 0 ? mapped : m_receiverSliceMap(0);
}

SliceModel* TciProtocol::mappedSlice(int receiver) const
{
    if (!m_receiverSliceMap) { return nullptr; }
    auto* radio = qobject_cast<RadioModel*>(m_radio);
    return radio ? radio->sliceById(receiverSlice(receiver)) : nullptr;
}

int TciProtocol::sliceReceiver(int sliceId) const
{
    if (!m_receiverSliceMap) { return sliceId; }
    for (int receiver = 0; receiver < kExposedReceiverCount; ++receiver) {
        if (m_receiverSliceMap(receiver) == sliceId) { return receiver; }
    }
    return -1;
}

// Desktop hosting: a client with a receiver map sees only its mapped
// slices, so a bound slice it has no receiver for (another device's, or the
// station's own beyond the map) never has its dial announced. No map: any
// bound slice is announced. One rule for the init burst and the live paths.
bool TciProtocol::announcesTxSlice(int sliceId) const
{
    if (sliceId < 0) { return false; }
    return !m_receiverSliceMap || sliceReceiver(sliceId) >= 0;
}

qint64 TciProtocol::txFrequencyFor(int boundSliceId, qint64 boundHz) const
{
    return announcesTxSlice(boundSliceId) ? boundHz : readVfoHzForRx(0, 0);
}

void TciProtocol::resetDispatchCounters()
{
    m_setDispatchCount = 0;
    m_queryDispatchCount = 0;
}

// From Thetis TCIServer.cs:4924-5128 [v2.10.3.13] — 60-case set-command switch.
// Phase 6 adds vfo, vfo_lock, lock cases; remaining cases land Phase 7+.
QString TciProtocol::handleSetCommand(const QString& name, const QStringList& args)
{
    ++m_setDispatchCount;

    // From Thetis TCIServer.cs:4929-4931 [v2.10.3.13] — vfo case (set switch).
    // handleVFOMessage at TCIServer.cs:3724 [v2.10.3.13] dispatches by args.Length:
    //   args.Length == 3 → set; args.Length == 2 → query (unicast response).
    if (name == QStringLiteral("vfo")) {
        return handleVfoCommand(args);
    }

    // From Thetis TCIServer.cs:4962-4964 [v2.10.3.13] — lock case (set switch).
    // 2-arg form drops channel per sendLock at TCIServer.cs:1921-1925 [v2.10.3.13].
    if (name == QStringLiteral("lock")) {
        return handleLockCommand(args);
    }

    // From Thetis TCIServer.cs:4965-4967 [v2.10.3.13] — vfo_lock case (set switch).
    if (name == QStringLiteral("vfo_lock")) {
        return handleVfoLockCommand(args);
    }

    // Phase 7: mode/filter family.
    if (name == QStringLiteral("modulation"))     { return handleModulationCommand(args); }
    if (name == QStringLiteral("rx_filter_band")) { return handleRxFilterBandCommand(args); }

    // Phase 8: TRX family.
    // From Thetis TCIServer.cs:4932 [v2.10.3.13] — trx case in set switch.
    if (name == QStringLiteral("trx"))          { return handleTrxCommand(args); }
    // From Thetis TCIServer.cs:4935 [v2.10.3.13] — split_enable case in set switch.
    if (name == QStringLiteral("split_enable")) { return handleSplitEnableCommand(args); }
    // From Thetis TCIServer.cs:5061 [v2.10.3.13] — mute case in set switch.
    if (name == QStringLiteral("mute"))         { return handleMuteSetCommand(args); }
    // From Thetis TCIServer.cs:5067 [v2.10.3.13] — rx_mute case in set switch.
    if (name == QStringLiteral("rx_mute"))      { return handleRxMuteCommand(args); }

    // Phase 9: DSP family.
    // From Thetis TCIServer.cs:4950 [v2.10.3.13] — rx_nb_enable case in set switch.
    if (name == QStringLiteral("rx_nb_enable"))    { return handleRxNbEnableCommand(args); }
    // From Thetis TCIServer.cs:4953 [v2.10.3.13] — rx_bin_enable case in set switch.
    if (name == QStringLiteral("rx_bin_enable"))   { return handleRxBinEnableCommand(args); }
    // From Thetis TCIServer.cs:4956 [v2.10.3.13] — rx_apf_enable case in set switch.
    if (name == QStringLiteral("rx_apf_enable"))   { return handleRxApfEnableCommand(args); }
    // From Thetis TCIServer.cs:4959 [v2.10.3.13] — rx_nf_enable case in set switch.
    if (name == QStringLiteral("rx_nf_enable"))    { return handleRxNfEnableCommand(args); }
    // From Thetis TCIServer.cs:5103 [v2.10.3.13] — rx_anf_enable case in set switch.
    if (name == QStringLiteral("rx_anf_enable"))   { return handleRxAnfEnableCommand(args); }
    // From Thetis TCIServer.cs:5097 [v2.10.3.13] — rx_nr_enable case in set switch.
    if (name == QStringLiteral("rx_nr_enable"))    { return handleRxNrEnableCommand(args); }
    // From Thetis TCIServer.cs:5100 [v2.10.3.13] — rx_nr_enable_ex case in set switch.
    if (name == QStringLiteral("rx_nr_enable_ex")) { return handleRxNrEnableExCommand(args); }
    // From Thetis TCIServer.cs:5112 [v2.10.3.13] — agc_mode case in set switch.
    if (name == QStringLiteral("agc_mode"))        { return handleAgcModeCommand(args); }
    // From Thetis TCIServer.cs:5115 [v2.10.3.13] — agc_gain case in set switch.
    if (name == QStringLiteral("agc_gain"))        { return handleAgcGainCommand(args); }
    // From Thetis TCIServer.cs:4968 [v2.10.3.13] — sql_enable case in set switch.
    if (name == QStringLiteral("sql_enable"))      { return handleSqlEnableCommand(args); }
    // From Thetis TCIServer.cs:4971 [v2.10.3.13] — sql_level case in set switch.
    if (name == QStringLiteral("sql_level"))       { return handleSqlLevelCommand(args); }
    // From Thetis TCIServer.cs:4938 [v2.10.3.13] — rit_enable case in set switch.
    if (name == QStringLiteral("rit_enable"))      { return handleRitEnableCommand(args); }
    // From Thetis TCIServer.cs:4944 [v2.10.3.13] — rit_offset case in set switch.
    if (name == QStringLiteral("rit_offset"))      { return handleRitOffsetCommand(args); }
    // From Thetis TCIServer.cs:4941 [v2.10.3.13] — xit_enable case in set switch.
    if (name == QStringLiteral("xit_enable"))      { return handleXitEnableCommand(args); }
    // From Thetis TCIServer.cs:4947 [v2.10.3.13] — xit_offset case in set switch.
    if (name == QStringLiteral("xit_offset"))      { return handleXitOffsetCommand(args); }
    // From Thetis TCIServer.cs:5109 [v2.10.3.13] — rx_balance case in set switch.
    if (name == QStringLiteral("rx_balance"))      { return handleRxBalanceCommand(args); }

    // Phase 11: IQ stream family.
    // From Thetis TCIServer.cs:5016 [v2.10.3.13] — iq_samplerate case in set switch.
    if (name == QStringLiteral("iq_samplerate"))             { return handleIqSampleRateCommand(args); }
    // From Thetis TCIServer.cs:5022 [v2.10.3.13] — iq_start case (STUB Phase 11).
    if (name == QStringLiteral("iq_start"))                  { return handleIqStartStopCommand(args, true); }
    // From Thetis TCIServer.cs:5025 [v2.10.3.13] — iq_stop case (STUB Phase 11).
    if (name == QStringLiteral("iq_stop"))                   { return handleIqStartStopCommand(args, false); }

    // Phase 10: audio stream family.
    // From Thetis TCIServer.cs:5019 [v2.10.3.13] — audio_samplerate case in set switch.
    if (name == QStringLiteral("audio_samplerate"))          { return handleAudioSampleRateCommand(args); }
    // From Thetis TCIServer.cs:5034 [v2.10.3.13] — audio_stream_sample_type case.
    if (name == QStringLiteral("audio_stream_sample_type"))  { return handleAudioStreamSampleTypeCommand(args); }
    // From Thetis TCIServer.cs:5037 [v2.10.3.13] — audio_stream_channels case.
    if (name == QStringLiteral("audio_stream_channels"))     { return handleAudioStreamChannelsCommand(args); }
    // From Thetis TCIServer.cs:5040 [v2.10.3.13] — audio_stream_samples case.
    if (name == QStringLiteral("audio_stream_samples"))      { return handleAudioStreamSamplesCommand(args); }
    // From Thetis TCIServer.cs:5028 [v2.10.3.13] — audio_start case (STUB Phase 10).
    if (name == QStringLiteral("audio_start"))               { return handleAudioStartCommand(args, true); }
    // From Thetis TCIServer.cs:5031 [v2.10.3.13] — audio_stop case (STUB Phase 10).
    if (name == QStringLiteral("audio_stop"))                { return handleAudioStartCommand(args, false); }
    // From Thetis TCIServer.cs:5064 [v2.10.3.13] — volume case in set switch.
    if (name == QStringLiteral("volume"))                    { return handleVolumeCommand(args); }
    // From Thetis TCIServer.cs:5070 [v2.10.3.13] — mon_volume case in set switch.
    if (name == QStringLiteral("mon_volume"))                { return handleMonVolumeCommand(args); }

    // Phase 13: bespoke _ex commands.
    // From Thetis TCIServer.cs:5010 [v2.10.3.13] — rx_enable case in set switch.
    if (name == QStringLiteral("rx_enable"))     { return handleRxEnableCommand(args); }
    // From Thetis TCIServer.cs:5456-5458 [v2.10.3.15] — rx_channel_enable case.
    if (name == QStringLiteral("rx_channel_enable")) { return handleRxChannelEnableCommand(args); }
    // From Thetis TCIServer.cs:5118 [v2.10.3.13] — rx_ctun_ex case in set switch.
    if (name == QStringLiteral("rx_ctun_ex"))    { return handleRxCtunExCommand(args); }
    // From Thetis TCIServer.cs:5121 [v2.10.3.13] — tx_profile_ex case in set switch.
    if (name == QStringLiteral("tx_profile_ex")) { return handleTxProfileExSetCommand(args); }
    // From Thetis TCIServer.cs:5124 [v2.10.3.13] — calibration_ex case in set switch.
    if (name == QStringLiteral("calibration_ex")) { return handleCalibrationExCommand(args); }

    // Phase 12: Spot + CW stubs.
    // From Thetis TCIServer.cs:5049 [v2.10.3.13] — spot case in set switch.
    if (name == QStringLiteral("spot"))                   { return handleSpotCommand(args); }
    // From Thetis TCIServer.cs:5052 [v2.10.3.13] — spot_delete case in set switch.
    if (name == QStringLiteral("spot_delete"))            { return handleSpotDeleteCommand(args); }
    // From Thetis TCIServer.cs:5082 [v2.10.3.13] — spot_simulate_click case in set switch.
    if (name == QStringLiteral("spot_simulate_click"))    { return handleSpotSimulateClickCommand(args); }
    // CW family (R-CW-35).
    // From Thetis TCIServer.cs:5345-5370 [v2.10.3.15] — the set switch's CW cases.
    if (name == QStringLiteral("cw_macros_speed"))        { return handleCwMacrosSpeedCommand(args, true); }
    if (name == QStringLiteral("cw_macros_delay"))        { return handleCwMacrosDelayCommand(args, true); }
    if (name == QStringLiteral("cw_keyer_speed"))         { return handleCwKeyerSpeedCommand(args, true); }
    if (name == QStringLiteral("cw_macros_speed_up"))     { return handleCwMacrosSpeedUpCommand(args); }
    if (name == QStringLiteral("cw_macros_speed_down"))   { return handleCwMacrosSpeedDownCommand(args); }
    if (name == QStringLiteral("cw_macros"))              { return handleCwMacrosCommand(args); }
    if (name == QStringLiteral("cw_terminal"))            { return handleCwTerminalCommand(args); }
    if (name == QStringLiteral("cw_msg"))                 { return handleCwMsgCommand(args); }
    if (name == QStringLiteral("keyer"))                  { return handleKeyerCommand(args); }

    return {};
}

// From Thetis TCIServer.cs:5134-5197 [v2.10.3.13] — 21-case query-command switch.
// Phase 6: vfo, lock, vfo_lock have no 1-arg query cases in Thetis query switch;
// they self-dispatch (set vs. query) by args.size() inside handleSetCommand.
// Phase 8: adds the first 1-arg query case (mute).
QString TciProtocol::handleQueryCommand(const QString& name)
{
    ++m_queryDispatchCount;

    // Phase 8 — first 1-arg query case.
    // From Thetis TCIServer.cs:5145 [v2.10.3.13] — case "mute" in 1-arg query switch.
    if (name == QStringLiteral("mute")) {
        return handleMuteQueryCommand();
    }

    // Phase 11: IQ stream query cases.
    // From Thetis TCIServer.cs:5175 [v2.10.3.13] — iq_samplerate query case.
    if (name == QStringLiteral("iq_samplerate")) {
        return handleIqSampleRateQueryCommand();
    }

    // Phase 10: audio stream / volume query cases.
    // From Thetis TCIServer.cs:5178 [v2.10.3.13] — audio_samplerate query case.
    if (name == QStringLiteral("audio_samplerate")) {
        return handleAudioSampleRateQueryCommand();
    }
    // From Thetis TCIServer.cs:5148 [v2.10.3.13] — volume query case.
    if (name == QStringLiteral("volume")) {
        return handleVolumeQueryCommand();
    }
    // From Thetis TCIServer.cs:5154 [v2.10.3.13] — mon_volume query case.
    if (name == QStringLiteral("mon_volume")) {
        return handleMonVolumeQueryCommand();
    }

    // Phase 12: Spot + CW stubs (query side).
    // From Thetis TCIServer.cs:5184 [v2.10.3.13] — spot_clear case in 1-arg query switch.
    if (name == QStringLiteral("spot_clear")) {
        return handleSpotClearCommand();
    }

    // Phase 13: bespoke _ex query cases.
    // From Thetis TCIServer.cs:5187 [v2.10.3.13] — tx_profiles_ex case in 1-arg query switch.
    if (name == QStringLiteral("tx_profiles_ex")) {
        return handleTxProfilesExQueryCommand();
    }
    // From Thetis TCIServer.cs:5193 [v2.10.3.13] — tx_profile_ex case in 1-arg query switch.
    // Thetis passes tmpArgs=string[0] to handleTXProfile (zero-length → query path).
    if (name == QStringLiteral("tx_profile_ex")) {
        return handleTxProfileExQueryCommand();
    }
    // From Thetis TCIServer.cs:5190 [v2.10.3.13] — shutdown_ex case in 1-arg query switch.
    if (name == QStringLiteral("shutdown_ex")) {
        return handleShutdownExCommand();
    }

    // CW family (R-CW-35).
    // From Thetis TCIServer.cs:5568-5579 [v2.10.3.15] — the query switch's CW cases.
    if (name == QStringLiteral("cw_macros_speed")) { return handleCwMacrosSpeedCommand({}, false); }
    if (name == QStringLiteral("cw_macros_delay")) { return handleCwMacrosDelayCommand({}, false); }
    if (name == QStringLiteral("cw_keyer_speed"))  { return handleCwKeyerSpeedCommand({}, false); }
    if (name == QStringLiteral("cw_macros_stop"))  { return handleCwMacrosStopCommand(); }

    return {};
}

// ── VFO family handlers (Phase 6) ───────────────────────────────────────────

// From Thetis TCIServer.cs:3724-3833 [v2.10.3.13] — handleVFOMessage.
// 3-arg path: set VFO frequency; enqueue broadcast notification.
// 2-arg path: query VFO frequency; return as direct response (Phase 6 stub —
//   Thetis routes through VFOChange → sendTextFrame broadcast; Phase 14 adds
//   priority-queue coalescing; for Phase 6 we return the value directly).
// UseRX1VFOaForRX2VFOa from Thetis TCIServer.cs:3865-3869 [v2.10.3.15]:
//   bVFOaUseRX2 = consoleThreadSafe.RX2Enabled && m_server.UseRX1VFOaForRX2VFOa;
// Set and query of receiver 1 channel 0 then act on VFOA (receiver 0's
// slice), and a query's answer names receiver 1 (TCIServer.cs:3958 [v2.10.3.15]).
// With RX2 on, channel 1 of either receiver is VFOBFreq, RX2's (vfoTarget).
QString TciProtocol::handleVfoCommand(const QStringList& args)
{
    if (args.size() < 2) {
        return {};
    }
    bool ok1 = false;
    bool ok2 = false;
    const int rx = args.at(0).trimmed().toInt(&ok1);
    const int chan = args.at(1).trimmed().toInt(&ok2);
    if (!ok1 || !ok2) {
        return {};
    }

    // NereusSDR: an absent named receiver cannot read or set an alias.
    if ((m_receiverSliceMap || qobject_cast<const RadioModel*>(m_radio))
        && !receiverAvailableNow(rx)) { return {}; }
    const bool vfoaUseRx2 = useRx1VfoaForRx2VfoaSetting() && rx2EnabledNow();
    // The receiver and slice VFO this rx/chan reads and writes
    // (vfoTarget). handleCommand's ownership gate checks the same
    // receiver, so a set it lets through writes only a slice it allowed.
    const VfoTarget target = vfoTarget(rx, chan);
    const int targetRx = target.rx;
    if ((m_receiverSliceMap || qobject_cast<const RadioModel*>(m_radio))
        && !receiverAvailableNow(targetRx)) { return {}; }

    if (args.size() >= 3) {
        // 3-arg set path.
        // From Thetis TCIServer.cs:3746-3793 [v2.10.3.13] — set VFOAFreq/VFOBFreq.
        bool ok3 = false;
        const qint64 hz = args.at(2).trimmed().toLongLong(&ok3);
        if (!ok3) {
            return {};
        }
        // A set for the second receiver while RX2 is off does nothing, and
        // nothing is echoed. From Thetis TCIServer.cs:3897-3899 [v2.10.3.15]:
        //   else if (rx == 1)
        //   {
        //       if (consoleThreadSafe.RX2Enabled)
        if (rx == 1 && !rx2EnabledNow()) {
            return {};
        }
        // Write to mock via QMetaObject::invokeMethod (DirectConnection — test thread).
        // Production RadioModel exposes setVfoHz as Q_INVOKABLE too (Phase 17+).
        QMetaObject::invokeMethod(m_radio, "setVfoHz",
                                  Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(targetRx)),
                                  Q_ARG(int, target.chan),
                                  Q_ARG(qint64, hz));
        // Phase 15: route through coalescer (Layer 3 of Thetis 3-layer throttle
        // at TCIServer.cs:1722-1727 [v2.10.3.13]) instead of direct enqueue.
        // Rapid VFO bursts within a 5ms drain tick collapse to 1 frame per key.
        // From Thetis sendVFO at TCIServer.cs:2061-2093 [v2.10.3.13] — format string.
        const QString vfoKey   = QStringLiteral("vfo:%1,%2").arg(rx).arg(chan);
        // R-R3-42: in a remote window the slice is the Core's. Answer with
        // what the slice holds now, not with what was asked: a write the
        // slice refused (a locked slice) re-broadcasts the current value,
        // and the Core's own answer reaches every client through the
        // slice's frequency broadcast when it arrives. The same with
        // transverters: a set outside every range, or refused on the air,
        // leaves the slice elsewhere.
        const auto* const station = qobject_cast<const RadioModel*>(m_radio);
        qint64 answered = hz;
        if (m_remoteWindow || (station != nullptr && station->transverterTable().anyUsed())) {
            QMetaObject::invokeMethod(m_radio, "vfoHz",
                                      Qt::DirectConnection,
                                      Q_RETURN_ARG(qint64, answered),
                                      Q_ARG(int, receiverSlice(targetRx)),
                                      Q_ARG(int, target.chan));
        }
        const QString vfoFrame = QStringLiteral("vfo:%1,%2,%3;").arg(rx).arg(chan).arg(answered);
        m_vfoCoalescer.update(vfoKey, vfoFrame);
        return {};
    }

    // 2-arg query path.
    // From Thetis TCIServer.cs:3793-3833 [v2.10.3.13] — reads VFOAFreq/VFOBFreq.
    qint64 hz = 0;
    QMetaObject::invokeMethod(m_radio, "vfoHz",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(qint64, hz),
                              Q_ARG(int, receiverSlice(targetRx)),
                              Q_ARG(int, target.chan));
    // From Thetis TCIServer.cs:3958 [v2.10.3.15]:
    //   rx = bVFOaUseRX2 ? 1 : rx,
    // for any receiver queried, as Thetis answers.
    const int answerRx = vfoaUseRx2 ? 1 : rx;
    // From Thetis sendVFO at TCIServer.cs:2093 [v2.10.3.13] — format string.
    return QStringLiteral("vfo:%1,%2,%3;").arg(answerRx).arg(chan).arg(hz);
}

// From Thetis TCIServer.cs:3284-3302 [v2.10.3.13] — handleVFOLock.
// 3-arg path: set vfo_lock state; enqueue broadcast notification.
// 2-arg path: query vfo_lock state; return as direct response.
QString TciProtocol::handleVfoLockCommand(const QStringList& args)
{
    if (args.size() < 2) {
        return {};
    }
    bool ok1 = false;
    bool ok2 = false;
    const int rx = args.at(0).trimmed().toInt(&ok1);
    const int chan = args.at(1).trimmed().toInt(&ok2);
    if (!ok1 || !ok2) {
        return {};
    }

    if (args.size() >= 3) {
        // 3-arg set path.
        // From Thetis TCIServer.cs:3298 [v2.10.3.13] — trySetVFOLockState.
        const QString boolStr = args.at(2).trimmed().toLower();
        if (boolStr != QStringLiteral("true") && boolStr != QStringLiteral("false")) {
            return {};
        }
        const bool locked = (boolStr == QStringLiteral("true"));
        QMetaObject::invokeMethod(m_radio, "setVfoLock",
                                  Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)),
                                  Q_ARG(int, chan),
                                  Q_ARG(bool, locked));
        // From Thetis sendVFOLock at TCIServer.cs:1926-1930 [v2.10.3.13] — format.
        m_pendingNotifications << QStringLiteral("vfo_lock:%1,%2,%3;")
                                      .arg(rx).arg(chan)
                                      .arg(locked ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    // 2-arg query path.
    // From Thetis TCIServer.cs:3292-3293 [v2.10.3.13] — tryGetVFOLockState + sendVFOLock.
    bool locked = false;
    QMetaObject::invokeMethod(m_radio, "vfoLock",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, locked),
                              Q_ARG(int, receiverSlice(rx)),
                              Q_ARG(int, chan));
    // From Thetis sendVFOLock at TCIServer.cs:1926-1930 [v2.10.3.13] — format.
    return QStringLiteral("vfo_lock:%1,%2,%3;")
        .arg(rx).arg(chan)
        .arg(locked ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:3265-3283 [v2.10.3.13] — handleLock.
// 2-arg path: set lock state; enqueue broadcast notification.
// 1-arg path: query lock state; return as direct response.
// Note: drops channel arg — sendLock at TCIServer.cs:1921-1925 [v2.10.3.13]
// emits lock:rx,bool; (no channel).
QString TciProtocol::handleLockCommand(const QStringList& args)
{
    if (args.size() < 1) {
        return {};
    }
    bool ok1 = false;
    const int rx = args.at(0).trimmed().toInt(&ok1);
    if (!ok1) {
        return {};
    }

    if (args.size() >= 2) {
        // 2-arg set path.
        // From Thetis TCIServer.cs:3277-3282 [v2.10.3.13] — VFOALock/VFOBLock write.
        const QString boolStr = args.at(1).trimmed().toLower();
        if (boolStr != QStringLiteral("true") && boolStr != QStringLiteral("false")) {
            return {};
        }
        const bool locked = (boolStr == QStringLiteral("true"));
        QMetaObject::invokeMethod(m_radio, "setLock",
                                  Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)),
                                  Q_ARG(bool, locked));
        // From Thetis sendLock at TCIServer.cs:1921-1925 [v2.10.3.13] — format.
        m_pendingNotifications << QStringLiteral("lock:%1,%2;")
                                      .arg(rx)
                                      .arg(locked ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    // 1-arg query path.
    // From Thetis TCIServer.cs:3271-3273 [v2.10.3.13] — sendLock(rx, VFOALock/VFOBLock).
    bool locked = false;
    QMetaObject::invokeMethod(m_radio, "lock",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, locked),
                              Q_ARG(int, receiverSlice(rx)));
    // From Thetis sendLock at TCIServer.cs:1921-1925 [v2.10.3.13] — format.
    return QStringLiteral("lock:%1,%2;")
        .arg(rx)
        .arg(locked ? QStringLiteral("true") : QStringLiteral("false"));
}

// ── Mode / filter family handlers (Phase 7) ─────────────────────────────────

// From Thetis TCIServer.cs:4926 [v2.10.3.13] — modulation case in set switch.
// handleModulationMessage at TCIServer.cs:3837-3940 [v2.10.3.13] dispatches by args.size():
//   args.size() == 2 → set (parse mode string, set DSPMode + enqueue notification)
//   args.size() == 1 → query (return current mode uppercase)
// CWLUbecomesCW is applied to outgoing mode lines by buildModulationLine.
// CWbecomesCWUabove10mhz: TCIServer.cs:4003-4025 [v2.10.3.15], ported at the
//   `cw` case below.
QString TciProtocol::handleModulationCommand(const QStringList& args)
{
    if (args.size() < 1) {
        return {};
    }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx >= kExposedReceiverCount
        || ((m_receiverSliceMap || qobject_cast<const RadioModel*>(m_radio))
            && !receiverAvailableNow(rx))) {
        return {};
    }

    if (args.size() == 1) {
        // Query path — return current mode uppercase.
        // From Thetis TCIServer.cs:3933-3940 [v2.10.3.13] — query dispatch.
        QString currentMode;
        QMetaObject::invokeMethod(m_radio, "mode", Qt::DirectConnection,
                                  Q_RETURN_ARG(QString, currentMode),
                                  Q_ARG(int, receiverSlice(rx)));
        return buildModulationLine(rx, currentMode.toUpper());
    }

    if (args.size() >= 2) {
        // Set path — canonicalize mode string.
        // From Thetis TCIServer.cs:3847-3911 [v2.10.3.13] — switch on args[1].ToLower().
        //change if needed [2.10.3.6]MW0LGE fixes #365  [original inline comment from TCIServer.cs:3869]
        // Note: nfm and fm are aliases for DSPMode.FM (TCIServer.cs:3865-3866).
        // Unknown modes map to DSPMode.FIRST, which is treated as a no-op
        // (TCIServer.cs:3909-3913 [v2.10.3.13] — silent drop).
        const QString modeIn = args.at(1).trimmed().toLower();
        QString modeOut;
        if      (modeIn == QStringLiteral("lsb"))  { modeOut = QStringLiteral("LSB"); }
        else if (modeIn == QStringLiteral("usb"))  { modeOut = QStringLiteral("USB"); }
        else if (modeIn == QStringLiteral("dsb"))  { modeOut = QStringLiteral("DSB"); }
        else if (modeIn == QStringLiteral("am"))   { modeOut = QStringLiteral("AM"); }
        else if (modeIn == QStringLiteral("sam"))  { modeOut = QStringLiteral("SAM"); }
        else if (modeIn == QStringLiteral("nfm") || modeIn == QStringLiteral("fm")) {
            // nfm and fm both alias to DSPMode.FM per TCIServer.cs:3865-3866 [v2.10.3.13].
            modeOut = QStringLiteral("FM");
        }
        else if (modeIn == QStringLiteral("cw")) {
            // From Thetis TCIServer.cs:4003-4025 [v2.10.3.15]:
            //   case "cw":
            //       //change if needed [2.10.3.6]MW0LGE fixes #365
            //       bool bChange = false;
            //       if (m_server != null && consoleThreadSafe != null)
            //       {
            //           if(m_server.CWbecomesCWUabove10mhz)
            //           {
            //               bool bVFOA10orAbove = consoleThreadSafe.VFOAFreq >= 10.0;
            //               bool bVFOB10orAbove = consoleThreadSafe.VFOBFreq >= 10.0;
            //               if (rx == 0)
            //               {
            //                   if(consoleThreadSafe.VFOATX) bChange = bVFOA10orAbove;
            //                   else bChange = bVFOB10orAbove;
            //               }
            //               else if (rx == 1)
            //               {
            //                   if (consoleThreadSafe.VFOBTX) bChange = bVFOB10orAbove;
            //                   else bChange = bVFOA10orAbove;
            //               }
            //           }
            //       }
            //       mode = bChange ? DSPMode.CWU : DSPMode.CWL;
            // For either receiver the VFO tested is the one that transmits
            // (VFO A when VFOATX, otherwise VFO B; VFO B when VFOBTX,
            // otherwise VFO A). NereusSDR has no VFO A/B: that VFO is the
            // transmitting slice's frequency (RadioModel::transmitVfoHz).
            // The setting is the page's TciCwBecomesCwuAbove10mhz
            // (Thetis m_bCWbecomesCWUabove10mhz, TCIServer.cs:6679
            // [v2.10.3.15]: //[2.10.3.9]MW0LGE fixes issue #559).
            bool bChange = false;
            if (AppSettings::instance().value(QStringLiteral("TciCwBecomesCwuAbove10mhz"),
                                              QStringLiteral("False")).toString()
                == QStringLiteral("True")) {
                qint64 txHz = 0;
                QMetaObject::invokeMethod(m_radio, "transmitVfoHz", Qt::DirectConnection,
                                          Q_RETURN_ARG(qint64, txHz));
                bChange = txHz >= 10'000'000;
            }
            modeOut = bChange ? QStringLiteral("CWU") : QStringLiteral("CWL");
        }
        else if (modeIn == QStringLiteral("cwl"))  { modeOut = QStringLiteral("CWL"); }
        else if (modeIn == QStringLiteral("cwu"))  { modeOut = QStringLiteral("CWU"); }
        else if (modeIn == QStringLiteral("digl")) { modeOut = QStringLiteral("DIGL"); }
        else if (modeIn == QStringLiteral("digu")) { modeOut = QStringLiteral("DIGU"); }
        else {
            // Unknown mode — silent drop per Thetis DSPMode.FIRST default
            // at TCIServer.cs:3909-3913 [v2.10.3.13].
            return {};
        }

        QMetaObject::invokeMethod(m_radio, "setMode", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(QString, modeOut));
        // R-R3-42: in a remote window, answer with the mode the slice holds
        // now (see handleVfoCommand); the Core's answer follows through the
        // slice's mode broadcast.
        QString held;
        QMetaObject::invokeMethod(m_radio, "mode", Qt::DirectConnection,
                                  Q_RETURN_ARG(QString, held),
                                  Q_ARG(int, receiverSlice(rx)));
        // A setter silently ignores a deleted slice. Do not acknowledge
        // a mode change that never happened, including after removal.
        if (held.isEmpty()) {
            return {};
        }
        if (m_remoteWindow) {
            modeOut = held.toUpper();
        }
        // MW0LGE_22b mods are uppcase on the sun, replicate
        // From Thetis TCIServer.cs:2155 [v2.10.3.13] — sendMode format string.
        // Upstream tags preserved: //MW0LGE (from cited TCIServer.cs:2154) [v2.10.3.15]
        m_pendingNotifications << buildModulationLine(rx, modeOut);
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:5085 [v2.10.3.13] — rx_filter_band case in set switch.
// handleRxFilterBand at TCIServer.cs:4366-4413 [v2.10.3.13] dispatches by args.size():
//   args.size() == 3 → set (rx, low, high — all int)
//     calls UpdateRX1Filters/UpdateRX2Filters at TCIServer.cs:4393-4399 [v2.10.3.13].
//   args.size() == 1 → query (rx)
//     reads RX1FilterLow/High or RX2FilterLow/High at TCIServer.cs:4380-4384 [v2.10.3.13].
QString TciProtocol::handleRxFilterBandCommand(const QStringList& args)
{
    if (args.size() < 1) {
        return {};
    }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) {
        return {};
    }

    if (args.size() == 1) {
        // Query path.
        // From Thetis TCIServer.cs:4380-4384 [v2.10.3.13] — RX1FilterLow/High read.
        int low = 0, high = 0;
        QMetaObject::invokeMethod(m_radio, "filterLow", Qt::DirectConnection,
                                  Q_RETURN_ARG(int, low), Q_ARG(int, receiverSlice(rx)));
        QMetaObject::invokeMethod(m_radio, "filterHigh", Qt::DirectConnection,
                                  Q_RETURN_ARG(int, high), Q_ARG(int, receiverSlice(rx)));
        return QStringLiteral("rx_filter_band:%1,%2,%3;").arg(rx).arg(low).arg(high);
    }

    if (args.size() >= 3) {
        // Set path.
        // From Thetis TCIServer.cs:4393-4399 [v2.10.3.13] — UpdateRX1Filters/UpdateRX2Filters.
        bool ok2 = false, ok3 = false;
        const int low  = args.at(1).trimmed().toInt(&ok2);
        const int high = args.at(2).trimmed().toInt(&ok3);
        if (!ok2 || !ok3) {
            return {};
        }
        QMetaObject::invokeMethod(m_radio, "setFilterBand", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(int, low), Q_ARG(int, high));
        // From Thetis sendFilterBand at TCIServer.cs:2349-2353 [v2.10.3.13] — format string.
        m_pendingNotifications << QStringLiteral("rx_filter_band:%1,%2,%3;")
                                      .arg(rx).arg(low).arg(high);
        return {};
    }

    return {};
}

// ── TRX family handlers (Phase 8) ─────────────────────────────────────────────

// From Thetis TCIServer.cs:3459-3559 [v2.10.3.13] — handleTrxMessage.
// Phase 8 SIMPLIFIED scope: rx + mox parse only. Broadcasts trx:rx,bool;.
// DEFERRED to Phase 17 (TX audio): the m_txUsesTCIAudio / m_tciPttActive
// mutex acquire/release + shouldIgnoreTrxForCurrentCwBreakIn + VFOATX/VFOBTX
// gating + RX2Enabled gating. Phase 17 must restore the full handler body.
//
// 1-arg query path (TCIServer.cs:3555-3558 [v2.10.3.13]):
//   sendMOX(rx, console.ThreadSafeTCIAccessor.MOX, m_txUsesTCIAudio);
//   Phase 8: emits trx:rx,bool; without ",tci" suffix (m_txUsesTCIAudio = false always).
QString TciProtocol::handleTrxCommand(const QStringList& args)
{
    if (args.size() < 1) {
        return {};
    }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) {
        return {};
    }

    if (args.size() >= 2) {
        // Set path — parse mox bool.
        // From Thetis TCIServer.cs:3468-3470 [v2.10.3.13] — bMox parse.
        const QString boolStr = args.at(1).trimmed().toLower();
        if (boolStr != QStringLiteral("true") && boolStr != QStringLiteral("false")) {
            return {};
        }
        const bool mox = (boolStr == QStringLiteral("true"));
        // iPhone app plan Task 35 (ruling 8.14): a remote window that
        // forwards transmit hands the trx to its Core (TciServer); the
        // server answers the app with the Core's verdict. Nothing keys here.
        if (remoteTransmitForwarded()) {
            (void)mox;
            return {};
        }
        // R-R3-42 / R-R3-25: a remote window never keys the transmitter,
        // nor does the Core's station server until remote transmit
        // (R-R3-48). No MOX write and no broadcast; the asking app alone
        // hears that its receiver is not transmitting. TciServer tells the
        // operator why, in plain words, off the wire.
        if (transmitRefused()) {
            (void)mox;
            return buildTrxLine(rx, false);
        }
        // Fix wave RD-I2: only receiver 0, or receiver 1 while RX2 is on,
        // writes TCIPTT; any other index keys and releases nothing.
        // From Thetis TCIServer.cs:3666-3681 [v2.10.3.15] (handleTrxMessage):
        //   if (rx == 0)
        //   {
        //       if (consoleThreadSafe.RX2Enabled && consoleThreadSafe.VFOBTX)
        //           consoleThreadSafe.VFOATX = true;
        //       if (consoleThreadSafe.MOX != bMox)
        //           consoleThreadSafe.TCIPTT = bMox;
        //   }
        //   else if (rx == 1 && consoleThreadSafe.RX2Enabled)
        //   {
        //       if (!consoleThreadSafe.VFOBTX)
        //           consoleThreadSafe.VFOBTX = true;
        //       if (consoleThreadSafe.MOX != bMox)
        //           consoleThreadSafe.TCIPTT = bMox;
        //   }
        // The VFOATX/VFOBTX choice is still not ported (see the header).
        const bool keysReceiver = rx == 0 || (rx == 1 && rx2EnabledNow());
        if (keysReceiver) {
            // Phase 8: store via setMox. In Phase 17 this becomes TCIPTT + VFOATX/VFOBTX logic.
            QMetaObject::invokeMethod(m_radio, "setMox",
                                      Qt::DirectConnection,
                                      Q_ARG(bool, mox));
        }

        // Receiver and transmit gaps plan, Task 7 fix wave (R-R3-49): no
        // broadcast here. The 2026-05-10 bench fix broadcast the requested
        // state (trx:<rx>,<requested>;) to every app so WSJT-X saw a
        // trx:0,true; without the ",tci" suffix. Since Task 7 the trx no
        // longer always acts: PollPTT keeps a MOX-button, mic or VOX key
        // under an app's trx:0,false, and a manual key (TUN-off, two-tone
        // settle) holds off an app's trx:0,true. The echo then told every
        // app the opposite of what the radio was doing.
        //
        // From Thetis TCIServer.cs:3623-3672 [v2.10.3.15] (handleTrxMessage):
        // the handler writes TCIPTT and returns; it broadcasts nothing. Apps
        // hear the real state from the MoxChange handlers (sendMOX), which
        // NereusSDR sends from MoxController::moxStateChanged
        // (TciServer::hookGlobalBroadcasts). WSJT-X still gets its
        // trx:0,true; with no suffix from there.
        //
        // The asking app is answered at once with the transmitter's state
        // after the call (the query path's answer), never with the value it
        // asked for.
        bool keyed = false;
        QMetaObject::invokeMethod(m_radio, "mox",
                                  Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, keyed));
        return buildTrxLine(rx, keyed);
    }

    // 1-arg query path.
    // From Thetis TCIServer.cs:3555-3558 [v2.10.3.13] — sendMOX(rx, MOX, m_txUsesTCIAudio).
    // Phase 8: m_txUsesTCIAudio is always false → no ",tci" suffix on the response.
    bool mox = false;
    QMetaObject::invokeMethod(m_radio, "mox",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, mox));
    // From Thetis sendMOX at TCIServer.cs:2121-2131 [v2.10.3.13] — format string.
    return QStringLiteral("trx:%1,%2;")
        .arg(rx)
        .arg(mox ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:3091-3127 [v2.10.3.13] — handleSplitEnableMessage.
// 2-arg path (set): parse rx + bool → write VFOSplit → broadcast split_enable:rx,bool;.
// 1-arg path (query): read VFOSplit → return split_enable:rx,bool; as direct response.
// SplitFromCATorTCIcancelsQSPLIT at TCIServer.cs:3107 [v2.10.3.13] deferred (no
// quickSplit state on mock; Phase 17 wires when QuickSplitEnabled arrives).
//
// From Thetis sendSplit at TCIServer.cs:1876-1880 [v2.10.3.13] — format:
//   "split_enable:" + rx + "," + bSplit.ToString().ToLower() + ";".
QString TciProtocol::handleSplitEnableCommand(const QStringList& args)
{
    if (args.size() < 1) {
        return {};
    }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) {
        return {};
    }

    if (args.size() >= 2) {
        // Set path — parse split bool.
        // From Thetis TCIServer.cs:3098-3121 [v2.10.3.13] — VFOSplit write.
        const QString boolStr = args.at(1).trimmed().toLower();
        if (boolStr != QStringLiteral("true") && boolStr != QStringLiteral("false")) {
            return {};
        }
        const bool split = (boolStr == QStringLiteral("true"));
        // Phase 3F deletes RadioModel::setSplit per design §3: split is
        // replaced with XIT (plus or minus 10 kHz) or addSliceOnPan (full
        // retune via a second slice).  No dispatch to the model on the set
        // path; we just broadcast the confirmation so WSJT-X / N1MM /
        // Log4OM see the wire-protocol round-trip ("Split Operation:
        // None/Fake It" remains the supported configuration).  The query
        // path below still calls RadioModel::split() which always returns
        // false, keeping init-burst output stable.  See
        // docs/architecture/2026-05-26-phase3f-multi-pan-multi-slice-design.md
        // section 3 ("VFO A/B / split: not implemented").
        // From Thetis sendSplit at TCIServer.cs:1878 [v2.10.3.13] — broadcast format.
        m_pendingNotifications << QStringLiteral("split_enable:%1,%2;")
                                      .arg(rx)
                                      .arg(split ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    // 1-arg query path.
    // From Thetis TCIServer.cs:3123-3127 [v2.10.3.13] — sendSplit(rx, VFOSplit).
    bool split = false;
    QMetaObject::invokeMethod(m_radio, "split",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, split),
                              Q_ARG(int, receiverSlice(rx)));
    // From Thetis sendSplit at TCIServer.cs:1878 [v2.10.3.13] — format string.
    return QStringLiteral("split_enable:%1,%2;")
        .arg(rx)
        .arg(split ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:4051-4067 [v2.10.3.13] — handleMute (set path, hasArgs=true).
// 1-arg form (args.size() == 1): parse bool → set MUT + MUT2 (global mute).
// Called from set switch (TCIServer.cs:5061-5064 [v2.10.3.13]).
//
// From Thetis sendMute at TCIServer.cs:2158-2162 [v2.10.3.13] — format:
//   "mute:" + mute.ToString().ToLower() + ";".
QString TciProtocol::handleMuteSetCommand(const QStringList& args)
{
    if (args.size() < 1) {
        return {};
    }
    const QString boolStr = args.at(0).trimmed().toLower();
    if (boolStr != QStringLiteral("true") && boolStr != QStringLiteral("false")) {
        return {};
    }
    const bool muted = (boolStr == QStringLiteral("true"));
    // From Thetis TCIServer.cs:4059-4060 [v2.10.3.13] — MUT = mute; MUT2 = mute.
    QMetaObject::invokeMethod(m_radio, "setGlobalMute",
                              Qt::DirectConnection,
                              Q_ARG(bool, muted));
    // From Thetis sendMute at TCIServer.cs:2160 [v2.10.3.13] — broadcast format.
    m_pendingNotifications << QStringLiteral("mute:%1;")
                                  .arg(muted ? QStringLiteral("true") : QStringLiteral("false"));
    return {};
}

// From Thetis TCIServer.cs:5145 [v2.10.3.13] — mute case in 1-arg query switch.
// handleMute(null, false) → queries MUT || MUT2 → sendMute(...).
// Phase 8: globalMute() models MUT || MUT2 as a single flag per Thetis.
//
// From Thetis sendMute at TCIServer.cs:2160 [v2.10.3.13] — format:
//   "mute:" + mute.ToString().ToLower() + ";".
QString TciProtocol::handleMuteQueryCommand()
{
    bool muted = false;
    // From Thetis TCIServer.cs:4064 [v2.10.3.13] — MUT || MUT2 read.
    QMetaObject::invokeMethod(m_radio, "globalMute",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, muted));
    // From Thetis sendMute at TCIServer.cs:2160 [v2.10.3.13] — format string.
    return QStringLiteral("mute:%1;")
        .arg(muted ? QStringLiteral("true") : QStringLiteral("false"));
}

// From Thetis TCIServer.cs:4069-4090 [v2.10.3.13] — handleMuteRX.
// 2-arg path (set): parse rx + bool → write MUT (rx==0) or MUT2 (rx==1).
// 1-arg path (query): read MUT or MUT2 → return rx_mute:rx,bool; as direct response.
// Called from set switch (TCIServer.cs:5067-5070 [v2.10.3.13]).
//
// From Thetis sendMuteRX at TCIServer.cs:2163-2167 [v2.10.3.13] — format:
//   "rx_mute:" + rx + "," + mute.ToString().ToLower() + ";".
QString TciProtocol::handleRxMuteCommand(const QStringList& args)
{
    if (args.size() < 1) {
        return {};
    }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) {
        return {};
    }

    if (args.size() >= 2) {
        // Set path.
        // From Thetis TCIServer.cs:4078-4083 [v2.10.3.13] — MUT / MUT2 write.
        const QString boolStr = args.at(1).trimmed().toLower();
        if (boolStr != QStringLiteral("true") && boolStr != QStringLiteral("false")) {
            return {};
        }
        const bool muted = (boolStr == QStringLiteral("true"));
        QMetaObject::invokeMethod(m_radio, "setRxMute",
                                  Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)),
                                  Q_ARG(bool, muted));
        // From Thetis sendMuteRX at TCIServer.cs:2165 [v2.10.3.13] — broadcast format.
        m_pendingNotifications << QStringLiteral("rx_mute:%1,%2;")
                                      .arg(rx)
                                      .arg(muted ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    // 1-arg query path.
    // From Thetis TCIServer.cs:4085-4088 [v2.10.3.13] — sendMuteRX(rx, MUT / MUT2).
    bool muted = false;
    QMetaObject::invokeMethod(m_radio, "rxMute",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(bool, muted),
                              Q_ARG(int, receiverSlice(rx)));
    // From Thetis sendMuteRX at TCIServer.cs:2165 [v2.10.3.13] — format string.
    return QStringLiteral("rx_mute:%1,%2;")
        .arg(rx)
        .arg(muted ? QStringLiteral("true") : QStringLiteral("false"));
}

// ── DSP family handlers (Phase 9) ─────────────────────────────────────────────

// From Thetis TCIServer.cs:4950 [v2.10.3.13] — rx_nb_enable case in set switch.
// handleRxNbEnable at TCIServer.cs:3192-3207 [v2.10.3.13]:
//   1-arg = query → sendRxNbEnable; 2-arg = set → SetSelectedNB(rx+1, en?1:0).
// sendRxNbEnable format at TCIServer.cs:1901-1905 [v2.10.3.13]:
//   "rx_nb_enable:" + rx + "," + enabled.ToLower() + ";"
QString TciProtocol::handleRxNbEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        // Query path.
        bool en = false;
        QMetaObject::invokeMethod(m_radio, "rxNb", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, en), Q_ARG(int, receiverSlice(rx)));
        return QStringLiteral("rx_nb_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
    }

    if (args.size() >= 2) {
        // Set path.
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        QMetaObject::invokeMethod(m_radio, "setRxNb", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(bool, en));
        m_pendingNotifications << QStringLiteral("rx_nb_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:4953 [v2.10.3.13] — rx_bin_enable case in set switch.
// handleRxBinEnable at TCIServer.cs:3208-3223 [v2.10.3.13]:
//   1-arg = query → sendRxBinEnable; 2-arg = set → SetBin(rx+1, en).
// sendRxBinEnable format at TCIServer.cs:1906-1910 [v2.10.3.13]:
//   "rx_bin_enable:" + rx + "," + enabled.ToLower() + ";"
QString TciProtocol::handleRxBinEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        bool en = false;
        QMetaObject::invokeMethod(m_radio, "rxBin", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, en), Q_ARG(int, receiverSlice(rx)));
        return QStringLiteral("rx_bin_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
    }

    if (args.size() >= 2) {
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        QMetaObject::invokeMethod(m_radio, "setRxBin", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(bool, en));
        m_pendingNotifications << QStringLiteral("rx_bin_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:4956 [v2.10.3.13] — rx_apf_enable case in set switch.
// handleRxApfEnable at TCIServer.cs:3224-3247 [v2.10.3.13]:
//   1-arg = query → sendRxApfEnable; 2-arg = set → SetupForm.RX1/RX2APFEnable.
//   Thetis gates on !IsSetupFormNull (TCIServer.cs:3229 [v2.10.3.13]) — DEFERRED to Phase 20.
// sendRxApfEnable format at TCIServer.cs:1911-1915 [v2.10.3.13]:
//   "rx_apf_enable:" + rx + "," + enabled.ToLower() + ";"
QString TciProtocol::handleRxApfEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        bool en = false;
        QMetaObject::invokeMethod(m_radio, "rxApf", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, en), Q_ARG(int, receiverSlice(rx)));
        return QStringLiteral("rx_apf_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
    }

    if (args.size() >= 2) {
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        QMetaObject::invokeMethod(m_radio, "setRxApf", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(bool, en));
        m_pendingNotifications << QStringLiteral("rx_apf_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:4959 [v2.10.3.13] — rx_nf_enable case in set switch.
// handleRxNfEnable at TCIServer.cs:3249-3264 [v2.10.3.13]:
//   1-arg = query → sendRxNfEnable(rx, GetMNF(rx+1)); 2-arg = set → TNFActive = en.
// sendRxNfEnable format at TCIServer.cs:1916-1920 [v2.10.3.13]:
//   "rx_nf_enable:" + rx + "," + enabled.ToLower() + ";"
QString TciProtocol::handleRxNfEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        bool en = false;
        // RadioModel::rxNf takes the receiver index, not a slice id: the
        // flag is global (GetMNF, console.cs:52317-52330 [v2.10.3.15]).
        QMetaObject::invokeMethod(m_radio, "rxNf", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, en), Q_ARG(int, rx));
        return QStringLiteral("rx_nf_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
    }

    if (args.size() >= 2) {
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        QMetaObject::invokeMethod(m_radio, "setRxNf", Qt::DirectConnection,
                                  Q_ARG(int, rx), Q_ARG(bool, en));
        // No notification queued here.  From Thetis TCIServer.cs:3394-3398
        // [v2.10.3.15] the set branch sends nothing at all; the wire frames
        // come from TNFChangedHandlers -> OnTnfChanged (TCIServer.cs:6771,
        // :7686-7696) -> NfChanged, which sends BOTH indices
        // (TCIServer.cs:1315-1320 [v2.10.3.15]) because the flag is global.
        // TciServer::hookSliceBroadcasts carries that path here, so a
        // single-index push from this handler would be a wrong-arity
        // duplicate.  Thetis also gates the fire on change
        // (console.cs:40004 [v2.10.3.15]); NotchModel::globalEnabledChanged
        // gives us the same gate for free.
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:5103 [v2.10.3.13] — rx_anf_enable case in set switch.
// handleAnfEnable at TCIServer.cs:4521-4541 [v2.10.3.13]:
//   1-arg = query → sendAnfEnable(rx, GetANF(rx+1)); 2-arg = set → SetANF(rx+1, en).
// sendAnfEnable format at TCIServer.cs:4482-4487 [v2.10.3.13]:
//   "rx_anf_enable:" + rx + "," + enabled.ToLower() + ";"
QString TciProtocol::handleRxAnfEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        bool en = false;
        QMetaObject::invokeMethod(m_radio, "rxAnf", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, en), Q_ARG(int, receiverSlice(rx)));
        return QStringLiteral("rx_anf_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
    }

    if (args.size() >= 2) {
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        QMetaObject::invokeMethod(m_radio, "setRxAnf", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(bool, en));
        m_pendingNotifications << QStringLiteral("rx_anf_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:5097 [v2.10.3.13] — rx_nr_enable case in set switch.
// handleNrEnable(args, false) at TCIServer.cs:4488-4519 [v2.10.3.13].
// Basic (non-extended) form:
//   1-arg = query → sendNrEnable(rx, en, false, nr) with nr from GetSelectedNR(rx+1).
//   2-arg = set (rx, bool) → SelectNR(rx+1, false, en?1:0).
//   nr range checked 1..4; set defaults nr=1 (TCIServer.cs:4494 [v2.10.3.13]).
// sendNrEnable non-extended format at TCIServer.cs:4472-4480 [v2.10.3.13]:
//   "rx_nr_enable:" + rx + "," + enabled.ToLower() + ";"
QString TciProtocol::handleRxNrEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        // Query path: also emit the _ex form per Thetis (both forms sent on query).
        // TCIServer.cs:4501-4502 [v2.10.3.13]: sendNrEnable(rx, en, false, nr); sendNrEnable(rx, en, true, nr);
        // Phase 9 returns the basic form as the direct response; ex-form added to notifications.
        bool en = false;
        int nrIndex = 1;
        QMetaObject::invokeMethod(m_radio, "rxNr", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, en), Q_ARG(int, receiverSlice(rx)));
        QMetaObject::invokeMethod(m_radio, "rxNrIndex", Qt::DirectConnection,
                                  Q_RETURN_ARG(int, nrIndex), Q_ARG(int, receiverSlice(rx)));
        const QString enStr = en ? QStringLiteral("true") : QStringLiteral("false");
        // Also enqueue the extended form (Thetis emits both on query).
        m_pendingNotifications << QStringLiteral("rx_nr_enable_ex:%1,%2,%3;")
            .arg(rx).arg(enStr).arg(nrIndex);
        return QStringLiteral("rx_nr_enable:%1,%2;").arg(rx).arg(enStr);
    }

    if (args.size() >= 2) {
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        // Default nr=1 for basic form (TCIServer.cs:4494 [v2.10.3.13]).
        QMetaObject::invokeMethod(m_radio, "setRxNr", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(bool, en), Q_ARG(int, 1));
        m_pendingNotifications << QStringLiteral("rx_nr_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:5100 [v2.10.3.13] — rx_nr_enable_ex case in set switch.
// handleNrEnable(args, true) at TCIServer.cs:4488-4519 [v2.10.3.13].
// Extended form:
//   1-arg = query → same dual-emit as basic but returns extended form.
//   3-arg = set (rx, bool, nr_index) → SelectNR(rx+1, false, en?nr:0); nr in [1..4].
// sendNrEnable extended format at TCIServer.cs:4472-4480 [v2.10.3.13]:
//   "rx_nr_enable_ex:" + rx + "," + enabled.ToLower() + "," + nr + ";"
QString TciProtocol::handleRxNrEnableExCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        bool en = false;
        int nrIndex = 1;
        QMetaObject::invokeMethod(m_radio, "rxNr", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, en), Q_ARG(int, receiverSlice(rx)));
        QMetaObject::invokeMethod(m_radio, "rxNrIndex", Qt::DirectConnection,
                                  Q_RETURN_ARG(int, nrIndex), Q_ARG(int, receiverSlice(rx)));
        const QString enStr = en ? QStringLiteral("true") : QStringLiteral("false");
        // Also enqueue the basic form (Thetis emits both on query).
        m_pendingNotifications << QStringLiteral("rx_nr_enable:%1,%2;")
            .arg(rx).arg(enStr);
        return QStringLiteral("rx_nr_enable_ex:%1,%2,%3;").arg(rx).arg(enStr).arg(nrIndex);
    }

    if (args.size() >= 3) {
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        bool ok2 = false;
        int nrIndex = args.at(2).trimmed().toInt(&ok2);
        if (!ok2) { return {}; }
        // nr range check: 1..4 per TCIServer.cs:4509 [v2.10.3.13].
        if (nrIndex < 1 || nrIndex > 4) { return {}; }
        QMetaObject::invokeMethod(m_radio, "setRxNr", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(bool, en), Q_ARG(int, nrIndex));
        m_pendingNotifications << QStringLiteral("rx_nr_enable_ex:%1,%2,%3;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"))
            .arg(nrIndex);
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:5112 [v2.10.3.13] — agc_mode case in set switch.
// handleAgcMode at TCIServer.cs:4658-4671 [v2.10.3.13]:
//   1-arg = query → sendAgcMode(rx, GetAGCMode(rx+1)).
//   2-arg = set → SetAGCMode(rx+1, tciModeToAgcMode(args[1])).
// agcModeToTciMode / tciModeToAgcMode at TCIServer.cs:2192-2235 [v2.10.3.13]:
//   FIXD→"off", LONG→"long", SLOW→"slow", FAST→"fast", CUSTOM→"custom", MED→"normal".
//   Input aliases: "off"/"fixd"/"fixed"→"off"; "normal"/"med"/"medium"→"normal".
//   Unknown input → "normal" (AGCMode.MED default).
// sendAgcMode format at TCIServer.cs:2236-2240 [v2.10.3.13]:
//   "agc_mode:" + rx + "," + agcModeToTciMode(mode) + ";"
QString TciProtocol::handleAgcModeCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        QString mode;
        QMetaObject::invokeMethod(m_radio, "agcMode", Qt::DirectConnection,
                                  Q_RETURN_ARG(QString, mode), Q_ARG(int, receiverSlice(rx)));
        return QStringLiteral("agc_mode:%1,%2;").arg(rx).arg(mode);
    }

    if (args.size() >= 2) {
        // tciModeToAgcMode canonicalization per TCIServer.cs:2212-2234 [v2.10.3.13].
        const QString modeIn = args.at(1).trimmed().toLower();
        QString modeCanon;
        if      (modeIn == QStringLiteral("off")    ||
                 modeIn == QStringLiteral("fixd")   ||
                 modeIn == QStringLiteral("fixed"))     { modeCanon = QStringLiteral("off"); }
        else if (modeIn == QStringLiteral("long"))      { modeCanon = QStringLiteral("long"); }
        else if (modeIn == QStringLiteral("slow"))      { modeCanon = QStringLiteral("slow"); }
        else if (modeIn == QStringLiteral("fast"))      { modeCanon = QStringLiteral("fast"); }
        else if (modeIn == QStringLiteral("custom"))    { modeCanon = QStringLiteral("custom"); }
        else if (modeIn == QStringLiteral("normal") ||
                 modeIn == QStringLiteral("med")    ||
                 modeIn == QStringLiteral("medium"))    { modeCanon = QStringLiteral("normal"); }
        else {
            // Unknown input defaults to AGCMode.MED → "normal"
            // per TCIServer.cs:2232-2234 [v2.10.3.13] default: return AGCMode.MED.
            modeCanon = QStringLiteral("normal");
        }
        QMetaObject::invokeMethod(m_radio, "setAgcMode", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(QString, modeCanon));
        m_pendingNotifications << QStringLiteral("agc_mode:%1,%2;").arg(rx).arg(modeCanon);
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:5115 [v2.10.3.13] — agc_gain case in set switch.
// handleAgcGain at TCIServer.cs:4673-4689 [v2.10.3.13]:
//   1-arg = query → sendAgcGain(rx, GetAgcT(rx+1)).
//   2-arg = set → gain clamped to [-20, 120] → SetAgcT(rx+1, gain).
// sendAgcGain format at TCIServer.cs:2241-2245 [v2.10.3.13]:
//   "agc_gain:" + rx + "," + gain + ";"
QString TciProtocol::handleAgcGainCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        int gain = 0;
        QMetaObject::invokeMethod(m_radio, "agcGain", Qt::DirectConnection,
                                  Q_RETURN_ARG(int, gain), Q_ARG(int, receiverSlice(rx)));
        return QStringLiteral("agc_gain:%1,%2;").arg(rx).arg(gain);
    }

    if (args.size() >= 2) {
        bool ok2 = false;
        int gain = args.at(1).trimmed().toInt(&ok2);
        if (!ok2) { return {}; }
        // Clamp per TCIServer.cs:4686 [v2.10.3.13]: Math.Max(-20, Math.Min(120, gain)).
        gain = std::max(-20, std::min(120, gain));
        QMetaObject::invokeMethod(m_radio, "setAgcGain", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(int, gain));
        m_pendingNotifications << QStringLiteral("agc_gain:%1,%2;").arg(rx).arg(gain);
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:4968 [v2.10.3.13] — sql_enable case in set switch.
// handleSqlEnable at TCIServer.cs:3301-3316 [v2.10.3.13]:
//   1-arg = query → sendSqlEnable(rx, GetSqlMode(rx+1) != SquelchState.OFF).
//   2-arg = set → SetSqlMode(rx+1, en ? SQL : OFF).
// sendSqlEnable format at TCIServer.cs:1931-1935 [v2.10.3.13]:
//   "sql_enable:" + rx + "," + enabled.ToLower() + ";"
QString TciProtocol::handleSqlEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        bool en = false;
        QMetaObject::invokeMethod(m_radio, "sqlEnable", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, en), Q_ARG(int, receiverSlice(rx)));
        return QStringLiteral("sql_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
    }

    if (args.size() >= 2) {
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        QMetaObject::invokeMethod(m_radio, "setSqlEnable", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(bool, en));
        m_pendingNotifications << QStringLiteral("sql_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:4971 [v2.10.3.13] — sql_level case in set switch.
// handleSqlLevel at TCIServer.cs:3317-3333 [v2.10.3.13]:
//   1-arg = query → sendSqlLevel(rx, GetSql(rx+1)).
//   2-arg = set → level clamped to [-140, 0] → SetSql(rx+1, level).
// sendSqlLevel format at TCIServer.cs:1936-1940 [v2.10.3.13]:
//   "sql_level:" + rx + "," + level + ";"
QString TciProtocol::handleSqlLevelCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        int level = 0;
        QMetaObject::invokeMethod(m_radio, "sqlLevel", Qt::DirectConnection,
                                  Q_RETURN_ARG(int, level), Q_ARG(int, receiverSlice(rx)));
        return QStringLiteral("sql_level:%1,%2;").arg(rx).arg(level);
    }

    if (args.size() >= 2) {
        bool ok2 = false;
        int level = args.at(1).trimmed().toInt(&ok2);
        if (!ok2) { return {}; }
        // Clamp per TCIServer.cs:3330 [v2.10.3.13]: Math.Max(-140, Math.Min(0, level)).
        level = std::max(-140, std::min(0, level));
        QMetaObject::invokeMethod(m_radio, "setSqlLevel", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(int, level));
        m_pendingNotifications << QStringLiteral("sql_level:%1,%2;").arg(rx).arg(level);
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:4938 [v2.10.3.13] — rit_enable case in set switch.
// handleRITEnableMessage at TCIServer.cs:3128-3143 [v2.10.3.13]:
//   1-arg = query → sendRITEnable(rx, RITOn).
//   2-arg = set → RITOn = en (gated rx==0||rx==1, effectively global).
// sendRITEnable format at TCIServer.cs:1881-1885 [v2.10.3.13]:
//   "rit_enable:" + rx + "," + enabled.ToLower() + ";"
// NOTE: RIT is GLOBAL in Thetis; rx arg is cosmetic per TCIServer.cs:3136 [v2.10.3.13].
QString TciProtocol::handleRitEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }
    // Per TCIServer.cs:3136 [v2.10.3.13]: if (rx == 0 || rx == 1) — gate on valid rx.
    if (rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        bool en = false;
        if (const SliceModel* slice = mappedSlice(rx)) { en = slice->ritEnabled(); }
        else { QMetaObject::invokeMethod(m_radio, "ritEnable", Qt::DirectConnection,
                                         Q_RETURN_ARG(bool, en)); }
        return QStringLiteral("rit_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
    }

    if (args.size() >= 2) {
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        if (SliceModel* slice = mappedSlice(rx)) { slice->setRitEnabled(en); }
        else { QMetaObject::invokeMethod(m_radio, "setRitEnable", Qt::DirectConnection,
                                         Q_ARG(bool, en)); }
        m_pendingNotifications << QStringLiteral("rit_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:4944 [v2.10.3.13] — rit_offset case in set switch.
// handleRITOffsetMessage at TCIServer.cs:3160-3175 [v2.10.3.13]:
//   1-arg = query → sendRITOffset(rx, RITValue).
//   2-arg = set → RITValue = offset (global per TCIServer.cs:3169 [v2.10.3.13]).
// sendRITOffset format at TCIServer.cs:1891-1895 [v2.10.3.13]:
//   "rit_offset:" + rx + "," + offset + ";"
QString TciProtocol::handleRitOffsetCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        int offset = 0;
        if (const SliceModel* slice = mappedSlice(rx)) { offset = slice->ritHz(); }
        else { QMetaObject::invokeMethod(m_radio, "ritOffset", Qt::DirectConnection,
                                         Q_RETURN_ARG(int, offset)); }
        return QStringLiteral("rit_offset:%1,%2;").arg(rx).arg(offset);
    }

    if (args.size() >= 2) {
        bool ok2 = false;
        const int offset = args.at(1).trimmed().toInt(&ok2);
        if (!ok2) { return {}; }
        if (SliceModel* slice = mappedSlice(rx)) { slice->setRitHz(offset); }
        else { QMetaObject::invokeMethod(m_radio, "setRitOffset", Qt::DirectConnection,
                                         Q_ARG(int, offset)); }
        m_pendingNotifications << QStringLiteral("rit_offset:%1,%2;").arg(rx).arg(offset);
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:4941 [v2.10.3.13] — xit_enable case in set switch.
// handleXITEnableMessage at TCIServer.cs:3144-3159 [v2.10.3.13]:
//   1-arg = query → sendXITEnable(rx, XITOn).
//   2-arg = set → XITOn = en (global, same rx-gating as RIT).
// sendXITEnable format at TCIServer.cs:1886-1890 [v2.10.3.13]:
//   "xit_enable:" + rx + "," + enabled.ToLower() + ";"
QString TciProtocol::handleXitEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        bool en = false;
        if (const SliceModel* slice = mappedSlice(rx)) { en = slice->xitEnabled(); }
        else { QMetaObject::invokeMethod(m_radio, "xitEnable", Qt::DirectConnection,
                                         Q_RETURN_ARG(bool, en)); }
        return QStringLiteral("xit_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
    }

    if (args.size() >= 2 && m_stationReceiveOnly) {
        // M1 (R-R3-48 / R-R3-25): XIT is transmit configuration; the
        // receive-only station server changes nothing and tells the asking
        // app the value it keeps. TciServer tells the operator why.
        return handleXitEnableCommand({args.at(0)});
    }

    if (args.size() >= 2) {
        const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
        if (SliceModel* slice = mappedSlice(rx)) { slice->setXitEnabled(en); }
        else { QMetaObject::invokeMethod(m_radio, "setXitEnable", Qt::DirectConnection,
                                         Q_ARG(bool, en)); }
        m_pendingNotifications << QStringLiteral("xit_enable:%1,%2;")
            .arg(rx).arg(en ? QStringLiteral("true") : QStringLiteral("false"));
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:4947 [v2.10.3.13] — xit_offset case in set switch.
// handleXITOffsetMessage at TCIServer.cs:3176-3191 [v2.10.3.13]:
//   1-arg = query → sendXITOffset(rx, XITValue).
//   2-arg = set → XITValue = offset (global per TCIServer.cs:3185 [v2.10.3.13]).
// sendXITOffset format at TCIServer.cs:1896-1900 [v2.10.3.13]:
//   "xit_offset:" + rx + "," + offset + ";"
QString TciProtocol::handleXitOffsetCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        int offset = 0;
        if (const SliceModel* slice = mappedSlice(rx)) { offset = slice->xitHz(); }
        else { QMetaObject::invokeMethod(m_radio, "xitOffset", Qt::DirectConnection,
                                         Q_RETURN_ARG(int, offset)); }
        return QStringLiteral("xit_offset:%1,%2;").arg(rx).arg(offset);
    }

    if (args.size() >= 2 && m_stationReceiveOnly) {
        // M1 (R-R3-48 / R-R3-25): as xit_enable.
        return handleXitOffsetCommand({args.at(0)});
    }

    if (args.size() >= 2) {
        bool ok2 = false;
        const int offset = args.at(1).trimmed().toInt(&ok2);
        if (!ok2) { return {}; }
        if (SliceModel* slice = mappedSlice(rx)) { slice->setXitHz(offset); }
        else { QMetaObject::invokeMethod(m_radio, "setXitOffset", Qt::DirectConnection,
                                         Q_ARG(int, offset)); }
        m_pendingNotifications << QStringLiteral("xit_offset:%1,%2;").arg(rx).arg(offset);
        return {};
    }

    return {};
}

// From Thetis TCIServer.cs:5109 [v2.10.3.13] — rx_balance case in set switch.
// handleRxBalance at TCIServer.cs:4631-4656 [v2.10.3.13]:
//   2-arg = query (rx, chan) → sendRxBalance(rx, chan, 40.0-(pan*0.8)).
//   3-arg = set (rx, chan, balance) → balance clamped [-40,40]; pan = round((40-bal)/0.8).
// sendRxBalance format at TCIServer.cs:2187-2191 [v2.10.3.13]:
//   "rx_balance:" + rx + "," + chan + "," + balance.ToString("F2", CultureInfo.InvariantCulture) + ";"
// NOTE: Thetis pan-slider calibration (40-x*0.8 transform at TCIServer.cs:4644-4652
//       [v2.10.3.13]) NOT replicated in Phase 9 stub — NereusSDR stores F2 dB directly.
//       Clamp to [-40.0, 40.0] per TCIServer.cs:4650 [v2.10.3.13] IS replicated.
//       Full Thetis pan math deferred to Phase 20 (SetupForm / mixer integration).
QString TciProtocol::handleRxBalanceCommand(const QStringList& args)
{
    if (args.size() < 2) { return {}; }
    bool ok1 = false, ok2 = false;
    const int rx   = args.at(0).trimmed().toInt(&ok1);
    const int chan = args.at(1).trimmed().toInt(&ok2);
    if (!ok1 || !ok2 || rx < 0 || rx > 1 || chan < 0 || chan > 1) { return {}; }

    if (args.size() == 2) {
        // Query path.
        double bal = 0.0;
        QMetaObject::invokeMethod(m_radio, "rxBalance", Qt::DirectConnection,
                                  Q_RETURN_ARG(double, bal),
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(int, chan));
        return QStringLiteral("rx_balance:%1,%2,%3;")
            .arg(rx).arg(chan)
            .arg(QString::number(bal, 'f', 2));
    }

    if (args.size() >= 3) {
        // Set path. Parse as double; clamp to [-40.0, 40.0] per TCIServer.cs:4650.
        bool ok3 = false;
        double bal = args.at(2).trimmed().toDouble(&ok3);
        if (!ok3) { return {}; }
        bal = std::max(-40.0, std::min(40.0, bal));
        QMetaObject::invokeMethod(m_radio, "setRxBalance", Qt::DirectConnection,
                                  Q_ARG(int, receiverSlice(rx)), Q_ARG(int, chan), Q_ARG(double, bal));
        m_pendingNotifications << QStringLiteral("rx_balance:%1,%2,%3;")
            .arg(rx).arg(chan)
            .arg(QString::number(bal, 'f', 2));
        return {};
    }

    return {};
}

// ── Audio stream family handlers (Phase 10) ────────────────────────────────

// From Thetis TCIServer.cs:5740-5795 [v2.10.3.13] — handleAudioSampleRate.
// 1-arg set. Accepts 8000/12000/24000/48000; ignores other values (echoes
// current rate either way). Phase 10 simplified: default-samples adjustment
// (m_audioStreamSamplesExplicitlySet path) deferred to Phase 16.
// Notification format: audio_samplerate:<int>; (sendAudioSampleRate).
QString TciProtocol::handleAudioSampleRateCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    bool ok = false;
    const int sr = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }

    // From Thetis TCIServer.cs:5750 [v2.10.3.13] — valid-rate gate.
    const bool valid = (sr == 8000 || sr == 12000 || sr == 24000 || sr == 48000);
    if (valid) {
        QMetaObject::invokeMethod(m_radio, "setAudioSampleRate",
                                  Qt::DirectConnection,
                                  Q_ARG(int, sr));
    }

    int current = 48000;
    QMetaObject::invokeMethod(m_radio, "audioSampleRate",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, current));
    // From Thetis TCIServer.cs:5792 [v2.10.3.13] — sendAudioSampleRate(audioSampleRate).
    m_pendingNotifications << buildAudioSampleRateLine(current);
    return {};
}

// From Thetis TCIServer.cs:5178-5179 [v2.10.3.13] — audio_samplerate query case.
// sendAudioSampleRate(m_audioSampleRate).
QString TciProtocol::handleAudioSampleRateQueryCommand()
{
    int sr = 48000;
    QMetaObject::invokeMethod(m_radio, "audioSampleRate",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, sr));
    return buildAudioSampleRateLine(sr);
}

// From Thetis TCIServer.cs:5908-5933 [v2.10.3.13] — handleAudioStreamSampleType.
// 1-arg set. Valid values: "int16", "int24", "int32", "float32".
// Unknown value defaults to "float32" (Thetis: case "float32": default:).
// Notification format: audio_stream_sample_type:<string>;
QString TciProtocol::handleAudioStreamSampleTypeCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    const QString raw = args.at(0).trimmed().toLower();

    QString canonical;
    if (raw == QStringLiteral("int16")) {
        canonical = QStringLiteral("int16");
    } else if (raw == QStringLiteral("int24")) {
        canonical = QStringLiteral("int24");
    } else if (raw == QStringLiteral("int32")) {
        canonical = QStringLiteral("int32");
    } else {
        // From Thetis TCIServer.cs:5924-5927 [v2.10.3.13] — float32 default.
        canonical = QStringLiteral("float32");
    }
    QMetaObject::invokeMethod(m_radio, "setAudioStreamSampleType",
                              Qt::DirectConnection,
                              Q_ARG(QString, canonical));
    m_pendingNotifications << buildAudioStreamSampleTypeLine(canonical);
    return {};
}

// From Thetis TCIServer.cs:5935-5949 [v2.10.3.13] — handleAudioStreamChannels.
// 1-arg set. Accepts 1 (mono) or 2 (stereo); ignores other values but echoes current.
// Notification format: audio_stream_channels:<int>;
QString TciProtocol::handleAudioStreamChannelsCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    bool ok = false;
    const int n = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }

    // From Thetis TCIServer.cs:5941-5943 [v2.10.3.13] — channels == 1 || channels == 2 gate.
    if (n == 1 || n == 2) {
        QMetaObject::invokeMethod(m_radio, "setAudioStreamChannels",
                                  Qt::DirectConnection,
                                  Q_ARG(int, n));
    }
    int current = 2;
    QMetaObject::invokeMethod(m_radio, "audioStreamChannels",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, current));
    m_pendingNotifications << buildAudioStreamChannelsLine(current);
    return {};
}

// From Thetis TCIServer.cs:5951-5983 [v2.10.3.13] — handleAudioStreamSamples.
// 1-arg set. Range [100..2048]. Values outside range: ignored, current echoed.
// Notification format: audio_stream_samples:<int>;
QString TciProtocol::handleAudioStreamSamplesCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    bool ok = false;
    const int n = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }

    // From Thetis TCIServer.cs:5957 [v2.10.3.13] — samples >= 100 && samples <= 2048 gate.
    if (n >= 100 && n <= 2048) {
        QMetaObject::invokeMethod(m_radio, "setAudioStreamSamples",
                                  Qt::DirectConnection,
                                  Q_ARG(int, n));
    }
    int current = 2048;
    QMetaObject::invokeMethod(m_radio, "audioStreamSamples",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, current));
    m_pendingNotifications << buildAudioStreamSamplesLine(current);
    return {};
}

// From Thetis TCIServer.cs:5891-5906 [v2.10.3.13] — handleAudioStart.
// STUBBED in Phase 10: per-client audio stream subscription tracking
// (m_audioStreamEnabled Set<int>) deferred to Phase 16. Returns empty;
// enqueues no notification. The stub accepts the required 1-arg form and
// validates the receiver int silently — unknown commands still produce nothing.
QString TciProtocol::handleAudioStartCommand(const QStringList& args, bool enable)
{
    // Phase 16 will wire per-client m_audioStreamEnabled.Add/Remove(receiver)
    // and call m_server->RefreshStreamRunState(). For now, accept valid args
    // and return empty so the silent-error invariant still holds for bad inputs.
    if (args.size() != 1) { return {}; }
    bool ok = false;
    (void)args.at(0).trimmed().toInt(&ok);
    // Intentionally no notification — subscription model deferred to Phase 16.
    (void)enable;
    return {};
}

// From Thetis TCIServer.cs:4150-4161 [v2.10.3.13] — handleVolume (set path).
// 1-arg set (double dB). Converts via tciDbToLinearVolume and stores AF.
// sendVolume guards: -60 <= db <= 0 before emitting.
// Notification format: volume:<F1 dB>; (sendVolume at TCIServer.cs:2173-2179).
QString TciProtocol::handleVolumeCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    bool ok = false;
    // From Thetis TCIServer.cs:4154 [v2.10.3.13] — double.TryParse.
    const double db = args.at(0).trimmed().toDouble(&ok);
    if (!ok) { return {}; }
    // From Thetis TCIServer.cs:4155 [v2.10.3.13] — AF = dbToLinearVolume(dBLevel).
    const int linear = tciDbToLinearVolume(db);
    QMetaObject::invokeMethod(m_radio, "setAfLinear",
                              Qt::DirectConnection,
                              Q_ARG(int, linear));
    // From Thetis TCIServer.cs:2173-2179 [v2.10.3.13] — sendVolume guards on -60..0.
    // Use linearToDbVolume round-trip to produce the canonical value.
    m_pendingNotifications << buildVolumeLine(tciLinearToDbVolume(linear));
    return {};
}

// From Thetis TCIServer.cs:5148-5149 [v2.10.3.13] — volume query case.
// sendVolume(linearToDbVolume(AF)) → direct unicast response.
QString TciProtocol::handleVolumeQueryCommand()
{
    int linear = 50;
    QMetaObject::invokeMethod(m_radio, "afLinear",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, linear));
    return buildVolumeLine(tciLinearToDbVolume(linear));
}

// From Thetis TCIServer.cs:4133-4148 [v2.10.3.13] — handleMONVolume (set path).
// 1-arg set (double dB). Converts via tciDbToLinearVolume and stores TXAF.
// sendMONVolume guards: -60 <= db <= 0 before emitting.
// Notification format: mon_volume:<F1 dB>; (sendMONVolume at TCIServer.cs:2180-2186).
QString TciProtocol::handleMonVolumeCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    bool ok = false;
    // From Thetis TCIServer.cs:4138 [v2.10.3.13] — double.TryParse.
    const double db = args.at(0).trimmed().toDouble(&ok);
    if (!ok) { return {}; }
    // From Thetis TCIServer.cs:4141 [v2.10.3.13] — TXAF = dbToLinearVolume(dBLevel).
    const int linear = tciDbToLinearVolume(db);
    QMetaObject::invokeMethod(m_radio, "setMonLinear",
                              Qt::DirectConnection,
                              Q_ARG(int, linear));
    // From Thetis TCIServer.cs:2180-2186 [v2.10.3.13] — sendMONVolume guards on -60..0.
    m_pendingNotifications << buildMonVolumeLine(tciLinearToDbVolume(linear));
    return {};
}

// From Thetis TCIServer.cs:5154-5155 [v2.10.3.13] — mon_volume query case.
// sendMONVolume(linearToDbVolume(TXAF)) → direct unicast response.
QString TciProtocol::handleMonVolumeQueryCommand()
{
    int linear = 50;
    QMetaObject::invokeMethod(m_radio, "monLinear",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, linear));
    return buildMonVolumeLine(tciLinearToDbVolume(linear));
}

// ── IQ stream family handlers (Phase 11) ──────────────────────────────────

// From Thetis TCIServer.cs:5705-5722 [v2.10.3.13] — handleIQSampleRate.
// 1-arg set (int). Thetis does NOT clamp to specific rates — it accepts any
// int, stores it, and echoes it back unchanged. The hardware-rate coupling
// that would apply 48000/96000/192000/384000 constraints is commented out at
// TCIServer.cs:5712-5719 [v2.10.3.13]:
//     //just echo out that we have changed to keep client happy, we dont change
//     //Thetis H/W sample rate for now
// Phase 11 faithful: parse int, store if valid, always echo current value.
// Notification format: iq_samplerate:<int>; (sendIQSampleRate at TCIServer.cs:5364).
QString TciProtocol::handleIqSampleRateCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    bool ok = false;
    // From Thetis TCIServer.cs:5708 [v2.10.3.13] — int.TryParse(args[0], out int sampleRate).
    const int sr = args.at(0).trimmed().toInt(&ok);
    if (ok) {
        // From Thetis TCIServer.cs:5710 [v2.10.3.13] — no rate gate; any int stored.
        QMetaObject::invokeMethod(m_radio, "setIqSampleRate",
                                  Qt::DirectConnection,
                                  Q_ARG(int, sr));
    }
    int current = 192000;
    QMetaObject::invokeMethod(m_radio, "iqSampleRate",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, current));
    // From Thetis TCIServer.cs:5720 [v2.10.3.13] — sendIQSampleRate(sampleRate).
    m_pendingNotifications << buildIqSampleRateLine(current);
    return {};
}

// From Thetis TCIServer.cs:5175-5176 [v2.10.3.13] — iq_samplerate query case.
// sendIQSampleRate(getPublishedIQSampleRate()) → direct unicast response.
// getPublishedIQSampleRate at TCIServer.cs:5925-5938 [v2.10.3.13] returns the
// max hardware sample rate across active receivers; Phase 11 returns the stored
// value directly (hardware query path deferred to Phase 18).
QString TciProtocol::handleIqSampleRateQueryCommand()
{
    int sr = 192000;
    QMetaObject::invokeMethod(m_radio, "iqSampleRate",
                              Qt::DirectConnection,
                              Q_RETURN_ARG(int, sr));
    return buildIqSampleRateLine(sr);
}

// From Thetis TCIServer.cs:5022-5026 [v2.10.3.13] — iq_start/iq_stop cases
// dispatch through handleIQStart at TCIServer.cs:5797-5813 [v2.10.3.13].
//
// Phase 11 STUB: validate args parses an int receiver and return empty.
// DEFERRED to Phase 18 (IQ binary stream pipeline): per-client subscription
// tracking via m_iqStreamEnabled HashSet (Thetis TCIServer.cs:766).
// AlwaysStreamIQ flag effect (Thetis TCIServer.cs:5401) lands at the same
// time. Phase 11's placeholder rows for compat_always_stream_iq_on are
// updated in this commit's matrix.csv to reflect Phase 18 deferral.
//
// When Phase 18 wires this:
//   lock (m_objStreamLock) {
//     if (enable) m_iqStreamEnabled.Add(receiver);
//     else         m_iqStreamEnabled.Remove(receiver);
//   }
//   sendIQStartStop(receiver, enable);
//   m_server?.RefreshStreamRunState();
QString TciProtocol::handleIqStartStopCommand(const QStringList& args, bool enable)
{
    // Validate args contains a parseable int receiver; silently ignore bad inputs.
    if (args.size() != 1) { return {}; }
    bool ok = false;
    (void)args.at(0).trimmed().toInt(&ok);
    // Intentionally no notification — per-client subscription model deferred to Phase 18.
    (void)enable;
    return {};
}

// ── Phase 13: Bespoke _ex command handlers ─────────────────────────────────

// Porting from Thetis TCIServer.cs:4595-4629 [v2.10.3.15] — handleRXEnable.
// Original C# logic:
//   rx must parse, and rx < 0 || rx > 1 -> return.
//   2 args (set): enable must parse as bool.
//     // rx0 is always enabled
//     rx == 1 -> if (RX2Enabled != enable) RX2Enabled = enable.
//     Nothing is sent: the rx_enable lines come from RX2Enabled's change
//     handlers (TciServer::refreshRx2Enabled here).
//   1 arg (query): rx == 0 -> sendRXEnable(rx, !MOX);
//                  rx == 1 -> sendRXEnable(rx, RX2Enabled && !MOX).
// sendRXEnable at TCIServer.cs:2279-2283 [v2.10.3.13]: "rx_enable:rx,bool;"
// NereusSDR: RX2 is receiver 1 having a slice (rx2EnabledNow), which TCI
// does not open or close, so a set changes nothing and sends nothing. A
// set the slice write gate refuses is answered in handleCommand with the
// query value, as the other per-receiver sets are.
QString TciProtocol::handleRxEnableCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        //query
        // From Thetis TCIServer.cs:4617-4628 [v2.10.3.15]
        bool mox = false;
        QMetaObject::invokeMethod(m_radio, "mox", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, mox));
        return buildRxEnableLine(rx, receiverAvailableNow(rx) && !mox);
    }

    // From Thetis TCIServer.cs:4603-4616 [v2.10.3.15]: set path. A receiver
    // 1 set would open or close RX2's slice, which TCI does not do; nothing
    // changes and nothing is sent.
    return {};
}

// Porting from Thetis TCIServer.cs:6252-6295 [v2.10.3.15] — handleRxChannelEnable
// and sendRxChannelEnable. Original C# logic:
//   args.Length < 2 || > 3 -> return; receiver and channel must parse as int.
//   2 args (get): receiver 0 -> channel 0 true, else GetSubRX(1);
//                 receiver 1 -> channel 0 RX2Enabled, else false;
//                 any other receiver -> false. Always answered.
//   3 args (set): enabled must parse as bool.
//                 receiver 0 channel 1 -> SetSubRX(1, enabled);
//                 receiver 1 (either channel) -> RX2Enabled = enabled;
//                 anything else changes nothing.
//                 The requested value is echoed in every case.
//   sendRxChannelEnable -> "rx_channel_enable:rx,channel,bool;" to the
//   asking app only.
// NereusSDR: a slice has one channel and there is no sub receiver, so
// receiver 0 channel 1 answers false and a set of it changes nothing and is
// echoed, as Thetis does for receiver 0 channel 0, which it cannot set.
// RX2 is receiver 1 having a slice, which TCI does not create or remove, so
// a receiver 1 set changes nothing either and is echoed. A set the slice
// write gate refuses answers the value held instead, as the other
// per-receiver sets do.
bool TciProtocol::rxChannelEnabledNow(int rx, int chan) const
{
    // From Thetis TCIServer.cs:6260-6271 [v2.10.3.15]
    //get
    if (rx == 0) {
        // GetSubRX(1): NereusSDR has no sub receiver.
        return chan == 0 && receiverAvailableNow(0);
    }
    if (rx == 1) {
        //just return rx2 state as no subrx
        return chan == 0 && rx2EnabledNow();
    }
    return false;
}

QString TciProtocol::handleRxChannelEnableCommand(const QStringList& args)
{
    // From Thetis TCIServer.cs:6254-6255 [v2.10.3.15]
    if (args.size() < 2 || args.size() > 3) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }
    const int chan = args.at(1).trimmed().toInt(&ok);
    if (!ok) { return {}; }

    if (args.size() == 2) {
        // From Thetis TCIServer.cs:6256-6272 [v2.10.3.15]
        return buildRxChannelEnableLine(rx, chan, rxChannelEnabledNow(rx, chan));
    }

    //set len 3
    // From Thetis TCIServer.cs:6276-6278 [v2.10.3.15]: bool.TryParse.
    const QString value = args.at(2).trimmed().toLower();
    if (value != QStringLiteral("true") && value != QStringLiteral("false")) { return {}; }
    const bool enabled = value == QStringLiteral("true");

    // The slice this set names. Receiver 1 has one only while RX2 is on.
    const bool hasSlice = receiverAvailableNow(rx);
    // A dynamic receiver cannot acknowledge enabling a channel it lacks.
    // Preserve the existing authoritative reply pattern for refused writes.
    if (!hasSlice && rx >= 0 && rx < kExposedReceiverCount) {
        return buildRxChannelEnableLine(rx, chan, false);
    }
    if (hasSlice && m_sliceWriteGate && !m_sliceWriteGate(receiverSlice(rx))) {
        return buildRxChannelEnableLine(rx, chan, rxChannelEnabledNow(rx, chan));
    }

    // From Thetis TCIServer.cs:6280-6287 [v2.10.3.15]
    //   if (receiver == 0 && channel == 1)  // rx1 sub rx, cant disable rx1
    //       SetSubRX(1, enabled);
    //   else if(receiver == 1) // main or sub will set state
    //       RX2Enabled = enabled;
    // NereusSDR has no sub receiver, and RX2 is receiver 1's slice, which
    // TCI does not open or close: nothing changes here.

    // From Thetis TCIServer.cs:6289 [v2.10.3.15]
    return buildRxChannelEnableLine(rx, chan, enabled);
}

// Porting from Thetis TCIServer.cs:4696-4710 [v2.10.3.13] — handleCTUN.
// Original C# logic:
//   args.Length < 1 || > 2 → return.
//   args.Length == 1 → get: enable = GetCTUN(rx+1); sendCTUN(rx, enable).
//   args.Length == 2 → set: SetCTUN(rx+1, enable).
// sendCTUN at TCIServer.cs:4690-4694 [v2.10.3.13]: "rx_ctun_ex:rx,bool;"
QString TciProtocol::handleRxCtunExCommand(const QStringList& args)
{
    if (args.size() < 1 || args.size() > 2) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    if (args.size() == 1) {
        // Query path.
        bool en = false;
        QMetaObject::invokeMethod(m_radio, "rxCtun", Qt::DirectConnection,
                                  Q_RETURN_ARG(bool, en), Q_ARG(int, receiverSlice(rx)));
        return buildRxCtunExLine(rx, en);
    }

    // Set path.
    const bool en = args.at(1).trimmed().toLower() == QStringLiteral("true");
    QMetaObject::invokeMethod(m_radio, "setRxCtun", Qt::DirectConnection,
                              Q_ARG(int, receiverSlice(rx)), Q_ARG(bool, en));
    m_pendingNotifications << buildRxCtunExLine(rx, en);
    return {};
}

// Porting from Thetis TCIServer.cs:4732-4748 [v2.10.3.13] — handleTXProfile (set path).
// Original C# logic: args.Length > 1 → return; args.Length == 1 → SafeTXProfileSet(args[0]).
// Set path in switch at TCIServer.cs:5121 [v2.10.3.13] — args has 1 element (the name).
// sendTXProfile at TCIServer.cs:4715-4720 [v2.10.3.13]: "tx_profile_ex:name;"
QString TciProtocol::handleTxProfileExSetCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    const QString name = args.at(0).trimmed();
    if (name.isEmpty()) { return {}; }
    if (m_stationReceiveOnly) {
        // M1 (R-R3-48 / R-R3-25): the TX profile is transmit configuration;
        // the receive-only station server keeps the Core's and says which.
        return handleTxProfileExQueryCommand();
    }
    QMetaObject::invokeMethod(m_radio, "setTxProfile", Qt::DirectConnection,
                              Q_ARG(QString, name));
    if (m_remoteWindow) {
        // R-R3-49 / R-R3-42 (parity Task 3): the window asked the Core
        // (txProfile.select). The app hears tx_profile_ex once the Core has
        // applied it, from TciServer's profile broadcast, which follows the
        // Core's active profile (Thetis handleTXProfile echoes nothing
        // itself: SafeTXProfileSet, then OnTXProfileChanged sends it,
        // TCIServer.cs:5070-5085, 7746-7756 [v2.10.3.15]). A refused pick
        // broadcasts the Core's profile again.
        return {};
    }
    m_pendingNotifications << buildTxProfileExLine(name);
    return {};
}

// Porting from Thetis TCIServer.cs:4732-4748 [v2.10.3.13] — handleTXProfile (query path).
// Original C# logic: args.Length == 0 → get TXProfile; sendTXProfile(prof).
// Query path in switch at TCIServer.cs:5193 [v2.10.3.13]: tmpArgs=string[0] (empty array).
// sendTXProfile at TCIServer.cs:4715-4720 [v2.10.3.13]: "tx_profile_ex:name;"
QString TciProtocol::handleTxProfileExQueryCommand()
{
    QString prof;
    QMetaObject::invokeMethod(m_radio, "txProfile", Qt::DirectConnection,
                              Q_RETURN_ARG(QString, prof));
    return buildTxProfileExLine(prof);
}

// Porting from Thetis TCIServer.cs:4748-4752 [v2.10.3.13] — handleTXProfiles.
// Original C# logic: calls sendTXProfiles().
// sendTXProfiles at TCIServer.cs:4721-4731 [v2.10.3.13]: returns early if IsSetupFormNull;
//   else builds CSV of profile strings and emits "tx_profiles_ex:name1,name2,...;"
// NereusSDR: queries mock for profile list (stub returns {"Default"}).
// Query path in switch at TCIServer.cs:5187 [v2.10.3.13].
QString TciProtocol::handleTxProfilesExQueryCommand()
{
    QStringList profiles;
    QMetaObject::invokeMethod(m_radio, "txProfilesList", Qt::DirectConnection,
                              Q_RETURN_ARG(QStringList, profiles));
    if (profiles.isEmpty()) {
        profiles << QStringLiteral("Default");
    }
    return buildTxProfilesExLine(profiles);
}

// Porting from Thetis TCIServer.cs:4776-4782 [v2.10.3.13] — handleCalibration.
// Original C# logic:
//   args.Length != 1 → return (ignores 0-arg and 2+-arg inputs).
//   args.Length == 1 → parse rx, call CalibrationChanged(rx).
// CalibrationChanged at TCIServer.cs:1152-1170 [v2.10.3.13]:
//   queries 5 floats from radio (meter_offset, display_offset, xvtr_gain_offset,
//   offset_6m, tx_display_offset) and emits sendCalibration.
// sendCalibration at TCIServer.cs:4766-4775 [v2.10.3.13]:
//   "calibration_ex:rx,meter,display,xvtr,six_meter,tx_display;" (F6 C-locale each).
// Note: this is NOT a 6-arg client write; client sends rx only and the server
//   pushes back the radio's calibration values. The plan doc was incorrect.
// Set switch case at TCIServer.cs:5124 [v2.10.3.13].
QString TciProtocol::handleCalibrationExCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok || rx < 0 || rx > 1) { return {}; }

    m_pendingNotifications << calibrationExLineFor(rx);
    return {};
}

// The transverter gain of receiver rx's own slice. A receiver with no slice
// has none: receiverSlice would answer with receiver 0's.
double TciProtocol::transverterGainDb(int rx) const
{
    double db = 0.0;
    if (m_receiverSliceMap && m_receiverSliceMap(rx) < 0) {
        return db;
    }
    QMetaObject::invokeMethod(m_radio, "calibrationXvtr", Qt::DirectConnection,
                              Q_RETURN_ARG(double, db), Q_ARG(int, receiverSlice(rx)));
    return db;
}

// The highest frequency an app may ask for.
qint64 TciProtocol::highestVfoHz() const
{
    constexpr qint64 kOrdinaryHz = 64000000;
    constexpr double kHzPerMhz = 1.0e6;
    qint64 highest = kOrdinaryHz;
    if (const auto* const radio = qobject_cast<const RadioModel*>(m_radio)) {
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            const Transverter& transverter = radio->transverterTable().slot(slot);
            if (transverter.used && transverter.enabled) {
                highest = std::max(highest, qint64(std::llround(transverter.endMhz * kHzPerMhz)));
            }
        }
    }
    return highest;
}

// From Thetis TCIServer.cs:1160-1176 [v2.10.3.15] (CalibrationChanged): the
// five values read for the receiver, then sendCalibration.
QString TciProtocol::calibrationExLineFor(int rx) const
{
    // From Thetis TCIServer.cs:1152-1170 [v2.10.3.13] — CalibrationChanged queries each value.
    double meter = 0.0;
    double display = 0.0;
    const double xvtr = transverterGainDb(rx);
    double sixMeter = 0.0;
    double txDisplay = 0.0;
    QMetaObject::invokeMethod(m_radio, "calibrationMeter",     Qt::DirectConnection,
                              Q_RETURN_ARG(double, meter),    Q_ARG(int, receiverSlice(rx)));
    QMetaObject::invokeMethod(m_radio, "calibrationDisplay",   Qt::DirectConnection,
                              Q_RETURN_ARG(double, display),  Q_ARG(int, receiverSlice(rx)));
    QMetaObject::invokeMethod(m_radio, "calibrationSixMeter",  Qt::DirectConnection,
                              Q_RETURN_ARG(double, sixMeter), Q_ARG(int, receiverSlice(rx)));
    QMetaObject::invokeMethod(m_radio, "calibrationTxDisplay", Qt::DirectConnection,
                              Q_RETURN_ARG(double, txDisplay),Q_ARG(int, receiverSlice(rx)));
    return buildCalibrationExLine(rx, meter, display, xvtr, sixMeter, txDisplay);
}

// From Thetis TCIServer.cs:5190 [v2.10.3.13] — shutdown_ex case in 1-arg query switch.
// handleShutdown at TCIServer.cs:4752-4765 [v2.10.3.13]: BeginInvoke → console.Close().
// STUB: logs warning + returns empty. Actual shutdown wiring is a maintainer-policy
//   decision; Phase 24+ may implement it. TCI clients must not be able to close NereusSDR.
QString TciProtocol::handleShutdownExCommand()
{
    qCWarning(lcTci) << "TCI client requested shutdown_ex; ignored — Phase 13 stub (maintainer-policy decision)";
    return {};
}

// ── Phase 12: Spot + CW command stubs ──────────────────────────────────────
// All stubs log at lcTci info level and return empty. Real handlers land
// post-Phase 3J-1: spot_* in Phase 3J-2 (Spots epic); cw_macros_speed_up/down +
// cw_msg in Phase 3M-2 (CW TX epic).

// From Thetis TCIServer.cs:5049 [v2.10.3.13] — spot case.
// Phase 12 STUB: log + return empty. Real handler lands in Phase 3J-2.
QString TciProtocol::handleSpotCommand(const QStringList& args)
{
    qCInfo(lcTci) << "TCI stub: spot received with" << args.size() << "args (Phase 12 stub)";
    return {};
}

// From Thetis TCIServer.cs:5052 [v2.10.3.13] — spot_delete case.
// Phase 12 STUB: log + return empty. Real handler lands in Phase 3J-2.
QString TciProtocol::handleSpotDeleteCommand(const QStringList& args)
{
    qCInfo(lcTci) << "TCI stub: spot_delete received with" << args.size() << "args (Phase 12 stub)";
    return {};
}

// From Thetis TCIServer.cs:5082 [v2.10.3.13] — spot_simulate_click case.
// Phase 12 STUB: log + return empty. Real handler lands in Phase 3J-2.
QString TciProtocol::handleSpotSimulateClickCommand(const QStringList& args)
{
    qCInfo(lcTci) << "TCI stub: spot_simulate_click received with" << args.size() << "args (Phase 12 stub)";
    return {};
}

// From Thetis TCIServer.cs:5184 [v2.10.3.13] — spot_clear case in 1-arg query switch.
// Phase 12 STUB: log + return empty. Real handler lands in Phase 3J-2.
QString TciProtocol::handleSpotClearCommand()
{
    qCInfo(lcTci) << "TCI stub: spot_clear received (Phase 12 stub)";
    return {};
}

// ── CW family (R-CW-35) ─────────────────────────────────────────────────────
//
// After Thetis TCIServer.cs TCICWController (8231-9330 [v2.10.3.15]) and the
// listener's handlers (3493-3593). NereusSDR differences, each for the
// slices, the remote Core or the one key-line owner:
//   - Every macro goes to the CWX sender, which does the prosigns and the
//     '>' / '<' speed marks itself; so the macro speed is never changed
//     behind the operator's back and nothing is restored afterwards.
//   - A macro's segments go to the sender one after another as the last
//     character of the one before starts (Thetis feeds the next segment
//     once CWX is idle on its 50 ms poll), so a callsign can still be
//     changed while the prefix sends and there is no gap.
//   - The keyer's press and timed release are held by the sender
//     (setKeyHeld, releaseKeyAfter), whose 3 s watchdog drops a press that
//     is never released (DirectKeyerWatchdogMs, TCIServer.cs:8233; Thetis
//     polls it every 50 ms, 8287, and releases at 9066-9093). The sender's
//     stop, a cut and leaving CW release it with whatever else CWX sends.
//   - A keyer press while CWX sends anything, or a macro while the keyer is
//     held, is ignored, as Thetis ignores them against its own operations
//     (8479-8519, 8449-8477).
//   - The keyer's press and release both take the optional duration: a
//     press with one keys for that long (TCI's keyer:rx,true,ms), a release
//     with one releases that long after the press (Thetis's only use,
//     scheduleKeyerReleaseLocked 9050-9064). Neither outlasts the watchdog.
//   - The gate is asked before MOX: the key goes down first and, in Semi,
//     MOX after it (Thetis asserts MOX first, 9194-9210).
//   - rx 1 must be on, but the transmit slice is not moved to it (Thetis
//     sets VFOBTX, 9127-9147); the sender keys the transmit slice.
//   - A remote window keys nothing (its sender is a copy of nothing; the
//     Core's own server keys) and neither does a receive-only station
//     server; settings change only on the Core's own model.

namespace {

// From Thetis TCIServer.cs:8647-8651 [v2.10.3.15] — decodeTciText.
QString cwDecodeTciText(const QString& text)
{
    if (text.isEmpty()) { return QString(); }
    QString out = text;
    out.replace(QLatin1Char('^'), QLatin1Char(':'));
    out.replace(QLatin1Char('~'), QLatin1Char(','));
    out.replace(QLatin1Char('*'), QLatin1Char(';'));
    return out;
}

// From Thetis TCIServer.cs:8653-8657 [v2.10.3.15] — normalizeMessageField.
QString cwNormalizeMessageField(const QString& text)
{
    const QString decoded = cwDecodeTciText(text);
    return decoded == QStringLiteral("_") ? QString() : decoded;
}

// From Thetis TCIServer.cs:8678-8684 [v2.10.3.15] — buildRepeatedCallsign.
QString cwBuildRepeatedCallsign(const QString& callsign, int repeatCount)
{
    const QString trimmed = callsign.trimmed();
    if (repeatCount < 2) { return trimmed; }
    QStringList copies;
    for (int i = 0; i < repeatCount; ++i) { copies << trimmed; }
    return copies.join(QLatin1Char(' '));
}

// From Thetis TCIServer.cs:8686-8701 [v2.10.3.15] — parseCallsignBase:
// "CALL$3" sends CALL three times.
QString cwParseCallsignBase(const QString& callsign, int* repeatCount)
{
    *repeatCount = 1;
    QString base = callsign.trimmed();
    const int dollarIndex = base.lastIndexOf(QLatin1Char('$'));
    if (dollarIndex > 0 && dollarIndex < base.size() - 1) {
        bool ok = false;
        const int parsedRepeat = base.mid(dollarIndex + 1).toInt(&ok);
        if (ok) {
            *repeatCount = std::max(1, parsedRepeat);
            base = base.left(dollarIndex).trimmed();
        }
    }
    return base;
}

// The '>' and '<' marks outside |prosign| bars, net, as Thetis's
// parseMacroText counts them (TCIServer.cs:8703-8762 [v2.10.3.15]): the
// callsign and suffix start at the prefix's final speed.
int cwNetSpeedMarks(const QString& text)
{
    int net = 0;
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (ch == QLatin1Char('|') && i + 1 < text.size()) {
            const int end = text.indexOf(QLatin1Char('|'), i + 1);
            if (end > i + 1) {
                i = end;
                continue;
            }
        }
        if (ch == QLatin1Char('>')) { ++net; }
        if (ch == QLatin1Char('<')) { --net; }
    }
    return net;
}

QString cwSpeedMarks(int net)
{
    return QString(std::abs(net), net >= 0 ? QLatin1Char('>') : QLatin1Char('<'));
}

// C# bool.TryParse: "true" or "false", any case, surrounding white space.
bool cwParseBool(const QString& text, bool* value)
{
    const QString t = text.trimmed().toLower();
    if (t == QStringLiteral("true")) { *value = true; return true; }
    if (t == QStringLiteral("false")) { *value = false; return true; }
    return false;
}

} // namespace

RadioModel* TciProtocol::cwRadio() const
{
    return qobject_cast<RadioModel*>(m_radio);
}

bool TciProtocol::cwSettingsAllowed() const
{
    const RadioModel* radio = cwRadio();
    return radio && !m_remoteWindow && radio->ownsLocalDsp();
}

bool TciProtocol::cwKeyingAllowed() const
{
    const RadioModel* radio = cwRadio();
    return cwSettingsAllowed() && !transmitRefused() && radio->cwxSender() != nullptr
           && radio->cwKeyerController() != nullptr;
}

// From Thetis TCIServer.cs:9121-9125 [v2.10.3.15] — isCwTargetAvailableLocked.
bool TciProtocol::cwTargetAvailable(int rx) const
{
    if (rx < 0 || rx > 1) { return false; }
    if (rx != 1) { return true; }
    return receiverAvailableNow(1);
}

// From Thetis TCIServer.cs:8946-8954 [v2.10.3.15] — isCWModeLocked: the
// transmitting receiver's mode.
bool TciProtocol::cwTxSliceInCw() const
{
    const RadioModel* radio = cwRadio();
    const SliceModel* tx = radio ? radio->txBoundSlice() : nullptr;
    return tx && (tx->dspMode() == DSPMode::CWL || tx->dspMode() == DSPMode::CWU);
}

void TciProtocol::hookCw()
{
    RadioModel* radio = cwRadio();
    if (!radio) { return; }
    // From Thetis TCIServer.cs:1246-1265 [v2.10.3.15] — CwMacrosSpeedChanged
    // and CwKeyerSpeedChanged send the new speed to every app.
    TransmitModel* tx = &radio->transmitModel();
    connect(tx, &TransmitModel::cwxSpeedChanged, this, [this](int wpm) {
        enqueueLocalBroadcast(buildCwMacrosSpeedLine(wpm));
    });
    connect(tx, &TransmitModel::cwKeyerSpeedChanged, this, [this](int wpm) {
        enqueueLocalBroadcast(buildCwKeyerSpeedLine(wpm));
    });
    if (CwxSender* cwx = radio->cwxSender()) {
        connect(cwx, &CwxSender::characterStarted, this, [this](int) { cwOnCharacterStarted(); });
        connect(cwx, &CwxSender::emptied, this, [this]() {
            if (m_cwOperationActive) { cwCompleteOperation(); }
        });
        connect(cwx, &CwxSender::keyHeldChanged, this, [this](bool held) { cwOnKeyHeldChanged(held); });
    }
}

// From Thetis TCIServer.cs:8987-9010 [v2.10.3.15] — isCurrentOwnerLocked,
// tryAcquireOwnershipLocked, releaseOwnershipIfIdleLocked.
bool TciProtocol::cwIsCurrentOwner(const void* owner) const
{
    return owner == nullptr || (m_cwOwner != nullptr && m_cwOwner == owner);
}

bool TciProtocol::cwTryAcquireOwnership(const void* owner)
{
    if (owner == nullptr) { return true; }
    if (m_cwOwner == nullptr || m_cwOwner == owner) {
        m_cwOwner = owner;
        return true;
    }
    return false;
}

void TciProtocol::cwReleaseOwnershipIfIdle()
{
    if (!m_cwTerminalEnabled[0] && !m_cwTerminalEnabled[1] && !m_cwOperationActive
        && m_cwSegments.isEmpty() && !m_cwKeyerPressed && !m_cwKeyerReleasePending) {
        m_cwOwner = nullptr;
    }
}

// From Thetis TCIServer.cs:9178-9181 [v2.10.3.15] — isTerminalEnabledLocked.
bool TciProtocol::cwTerminalEnabled(int rx) const
{
    return rx >= 0 && rx < 2 && m_cwTerminalEnabled[rx];
}

// From Thetis TCIServer.cs:9149-9166 [v2.10.3.15] — ensureTerminalTciPttLocked:
// with the terminal on, a macro holds TCI PTT. RadioModel::setMox is the TCI
// PTT (MoxController::onTciPtt).
void TciProtocol::cwEnsureTerminalPtt()
{
    if (!m_cwOperationActive) { return; }
    if (!cwTerminalEnabled(m_cwOperationRx)) { return; }
    if (m_cwTerminalPttAsserted) {
        m_cwTerminalPttRx = m_cwOperationRx;
        return;
    }
    RadioModel* radio = cwRadio();
    if (!radio || radio->mox()) { return; }
    radio->setMox(true);
    if (radio->mox()) {
        m_cwTerminalPttAsserted = true;
        m_cwTerminalPttRx = m_cwOperationRx;
    }
}

// From Thetis TCIServer.cs:9168-9176 [v2.10.3.15] — releaseTerminalTciPttIfOwnedLocked.
void TciProtocol::cwReleaseTerminalPtt()
{
    if (m_cwTerminalPttAsserted) {
        if (RadioModel* radio = cwRadio()) { radio->setMox(false); }
    }
    m_cwTerminalPttAsserted = false;
    m_cwTerminalPttRx = -1;
    m_cwReleaseTerminalPttWhenIdle = false;
}

// From Thetis TCIServer.cs:9240-9255 [v2.10.3.15] — captureDirectKeyerMoxReleaseLocked
// and releaseDirectKeyerMox. setMox(false) lets go of the TCI key only.
void TciProtocol::cwReleaseKeyerMox()
{
    if (!m_cwKeyerAssertedMox) { return; }
    m_cwKeyerAssertedMox = false;
    if (RadioModel* radio = cwRadio()) {
        if (radio->mox()) { radio->setMox(false); }
    }
}

// From Thetis TCIServer.cs:8883-8904 [v2.10.3.15] — startNextOperationLocked.
// A macro while one is sending follows it.
void TciProtocol::cwStartOperation(int rx, QList<CwSegment> segments)
{
    if (segments.isEmpty()) {
        segments.append(CwSegment{QStringLiteral(" "), false});
    }
    m_cwSegments.append(segments);
    if (m_cwOperationActive) { return; }
    if (!cwTxSliceInCw()) {
        cwAbortOperation();
        return;
    }
    m_cwOperationActive = true;
    m_cwOperationRx = rx;
    m_cwEmptyNotified = false;
    if (m_cwTerminalPttAsserted && m_cwTerminalPttRx != rx && !cwTerminalEnabled(rx)) {
        cwReleaseTerminalPtt();
    }
    cwEnsureTerminalPtt();
    cwFeedNextSegment();
}

// From Thetis TCIServer.cs:8906-8929 [v2.10.3.15] — queueNextSegmentLocked.
void TciProtocol::cwFeedNextSegment()
{
    if (!m_cwOperationActive || m_cwSegments.isEmpty()) { return; }
    RadioModel* radio = cwRadio();
    CwxSender* cwx = radio ? radio->cwxSender() : nullptr;
    if (!cwx || !cwTxSliceInCw()) {
        cwAbortOperation();
        return;
    }
    const CwSegment segment = m_cwSegments.takeFirst();
    const QString text = segment.text.isEmpty() ? QStringLiteral(" ") : segment.text;
    cwEnsureTerminalPtt();
    // A refusal (the request gate's words, or nothing to send) ends the
    // macro; the sender has already told the operator why.
    if (!cwx->sendText(text)) {
        cwAbortOperation();
    }
}

// The sender started a character. Once the last one waiting starts, the
// next segment goes (no gap), or, with nothing left and the terminal on,
// the app is told the buffer is empty so it can type more.
// From Thetis TCIServer.cs:8539-8561, 8845-8857 [v2.10.3.15]
// (OnRemoteCharacterStarted, PollCallback): cw_macros_empty when the last
// segment is queued, the remote buffer is empty and elements still wait.
void TciProtocol::cwOnCharacterStarted()
{
    if (!m_cwOperationActive) { return; }
    const RadioModel* radio = cwRadio();
    const CwxSender* cwx = radio ? radio->cwxSender() : nullptr;
    if (!cwx || cwx->queuedCharacters() > 0) { return; }
    if (!m_cwSegments.isEmpty()) {
        cwFeedNextSegment();
        return;
    }
    if (cwTerminalEnabled(m_cwOperationRx) && !m_cwEmptyNotified) {
        m_cwEmptyNotified = true;
        // From Thetis TCIServer.cs:1991-1994 [v2.10.3.15] — sendCwMacrosEmpty.
        enqueueLocalBroadcast(QStringLiteral("cw_macros_empty:%1;").arg(m_cwOperationRx));
    }
}

// From Thetis TCIServer.cs:8931-8944 [v2.10.3.15] — completeActiveOperationLocked.
// The sender went empty: the macro is done, or it was stopped, cut or left
// CW (abortOperationsForNonCWLocked, 8956-8985, releases the terminal PTT).
void TciProtocol::cwCompleteOperation()
{
    const int rx = m_cwOperationRx;
    m_cwOperationActive = false;
    m_cwOperationRx = -1;
    m_cwSegments.clear();
    if (!cwTerminalEnabled(rx) || m_cwReleaseTerminalPttWhenIdle || !cwTxSliceInCw()) {
        cwReleaseTerminalPtt();
    }
    cwReleaseOwnershipIfIdle();
}

void TciProtocol::cwAbortOperation()
{
    m_cwSegments.clear();
    m_cwOperationActive = false;
    m_cwOperationRx = -1;
    cwReleaseTerminalPtt();
    cwReleaseOwnershipIfIdle();
}

// The sender's Key went up (a release, the watchdog, a stop, the cut, or
// leaving CW): the keyer is free and MOX it raised drops.
// From Thetis TCIServer.cs:9095-9112 [v2.10.3.15] — releaseKeyerLocked.
void TciProtocol::cwOnKeyHeldChanged(bool held)
{
    if (held || !m_cwKeyerPressed) { return; }
    const RadioModel* radio = cwRadio();
    if (radio && radio->cwxSender() && radio->cwxSender()->isKeyHeld()) { return; }  // a later press
    m_cwKeyerPressed = false;
    m_cwKeyerReleasePending = false;
    cwReleaseKeyerMox();
    cwReleaseOwnershipIfIdle();
}

void TciProtocol::cwSetMacroSpeed(int wpm)
{
    // From Thetis TCIServer.cs:8357-8368 [v2.10.3.15] — SetMacroSpeed. The
    // CWX speed setter clamps to 5..60 (D12); Thetis clamps 1..99
    // (clampMacroSpeed, 8642-8645).
    if (!cwSettingsAllowed()) { return; }
    cwRadio()->transmitModel().setCwxSpeed(wpm);
}

QString TciProtocol::handleCwMacrosSpeedCommand(const QStringList& args, bool hasArgs)
{
    if (!hasArgs || args.size() < 1) {
        RadioModel* radio = cwRadio();
        // From Thetis TCIServer.cs:6950-6955 [v2.10.3.15]: 30 with no controller.
        return buildCwMacrosSpeedLine(radio ? radio->transmitModel().cwxSpeed() : 30);
    }
    bool ok = false;
    const int speed = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }
    cwSetMacroSpeed(speed);
    return {};
}

// The CWX PTT delay is the sender's fixed udPtt value (cwx.cs:1381-1385
// [v2.10.3.15], hidden in Thetis's form); a set leaves it, and the query
// answers it.
QString TciProtocol::handleCwMacrosDelayCommand(const QStringList& args, bool hasArgs)
{
    if (!hasArgs || args.size() < 1) {
        return buildCwMacrosDelayLine(cwRadio() ? CwxSender::kPttDelayMs : 0);
    }
    bool ok = false;
    const int delayMs = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }
    qCInfo(lcTci) << "TCI cw_macros_delay" << delayMs
                  << "ms not applied: the CWX PTT delay is fixed at" << CwxSender::kPttDelayMs << "ms";
    return {};
}

QString TciProtocol::handleCwKeyerSpeedCommand(const QStringList& args, bool hasArgs)
{
    if (!hasArgs || args.size() < 1) {
        RadioModel* radio = cwRadio();
        return buildCwKeyerSpeedLine(radio ? radio->transmitModel().cwKeyerSpeed() : 30);
    }
    bool ok = false;
    const int speed = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }
    // From Thetis TCIServer.cs:8398-8401 [v2.10.3.15] — SetKeyerSpeed, 1 to 60.
    if (cwSettingsAllowed()) {
        cwRadio()->transmitModel().setCwKeyerSpeed(std::max(1, std::min(60, speed)));
    }
    return {};
}

QString TciProtocol::handleCwMacrosSpeedUpCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    bool ok = false;
    const int amount = args.at(0).trimmed().toInt(&ok);
    if (!ok || !cwSettingsAllowed()) { return {}; }
    // From Thetis TCIServer.cs:8403-8406 [v2.10.3.15] — IncreaseMacroSpeed.
    cwSetMacroSpeed(cwRadio()->transmitModel().cwxSpeed() + std::max(0, amount));
    return {};
}

QString TciProtocol::handleCwMacrosSpeedDownCommand(const QStringList& args)
{
    if (args.size() != 1) { return {}; }
    bool ok = false;
    const int amount = args.at(0).trimmed().toInt(&ok);
    if (!ok || !cwSettingsAllowed()) { return {}; }
    // From Thetis TCIServer.cs:8408-8411 [v2.10.3.15] — DecreaseMacroSpeed.
    cwSetMacroSpeed(cwRadio()->transmitModel().cwxSpeed() - std::max(0, amount));
    return {};
}

QString TciProtocol::handleCwMacrosCommand(const QStringList& args)
{
    if (args.size() < 2) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }
    if (rx < 0 || rx > 1) { return {}; }
    const QString text = args.mid(1).join(QLatin1Char(','));
    // From Thetis TCIServer.cs:8449-8462 [v2.10.3.15] — SendMacro.
    if (!cwKeyingAllowed() || !cwTargetAvailable(rx)) { return {}; }
    if (!cwTryAcquireOwnership(m_cmdOwner)) { return {}; }
    if (m_cwKeyerPressed) { return {}; }
    // From Thetis TCIServer.cs:8764-8776 [v2.10.3.15] — buildMacroOperation.
    cwStartOperation(rx, {CwSegment{cwDecodeTciText(text), false}});
    cwReleaseOwnershipIfIdle();
    return {};
}

QString TciProtocol::handleCwTerminalCommand(const QStringList& args)
{
    if (args.size() != 2) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }
    if (rx < 0 || rx > 1) { return {}; }
    bool enabled = false;
    if (!cwParseBool(args.at(1), &enabled)) { return {}; }
    if (!cwKeyingAllowed()) { return {}; }
    // From Thetis TCIServer.cs:8413-8447 [v2.10.3.15] — SetTerminalEnabled.
    if (enabled) {
        if (!cwTryAcquireOwnership(m_cmdOwner)) { return {}; }
    } else if (!cwIsCurrentOwner(m_cmdOwner)) {
        return {};
    }
    m_cwTerminalEnabled[rx] = enabled;
    if (enabled) {
        if (m_cwOperationActive && m_cwOperationRx == rx) { cwEnsureTerminalPtt(); }
        m_cwReleaseTerminalPttWhenIdle = false;
    } else if (m_cwOperationActive && m_cwOperationRx == rx) {
        m_cwReleaseTerminalPttWhenIdle = true;
    } else if (!m_cwOperationActive && m_cwTerminalPttAsserted && m_cwTerminalPttRx == rx) {
        cwReleaseTerminalPtt();
    }
    cwReleaseOwnershipIfIdle();
    return {};
}

QString TciProtocol::handleCwMsgCommand(const QStringList& args)
{
    if (args.size() < 1) { return {}; }
    if (args.size() == 1) {
        // From Thetis TCIServer.cs:8521-8537 [v2.10.3.15] — UpdatePendingCallsign:
        // a callsign not yet sent changes.
        if (!cwIsCurrentOwner(m_cmdOwner) || !m_cwOperationActive) { return {}; }
        int repeatCount = 1;
        const QString base = cwParseCallsignBase(cwDecodeTciText(args.at(0)), &repeatCount);
        if (base.trimmed().isEmpty()) { return {}; }
        for (CwSegment& segment : m_cwSegments) {
            if (segment.callsign) {
                // Keep the speed marks the callsign was given (its leading
                // run of '>' or '<').
                int lead = 0;
                while (lead < segment.text.size()
                       && (segment.text.at(lead) == QLatin1Char('>')
                           || segment.text.at(lead) == QLatin1Char('<'))) {
                    ++lead;
                }
                segment.text = segment.text.left(lead) + cwBuildRepeatedCallsign(base, repeatCount);
                break;
            }
        }
        return {};
    }
    if (args.size() < 4) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }
    if (rx < 0 || rx > 1) { return {}; }
    // From Thetis TCIServer.cs:8464-8477 [v2.10.3.15] — SendMessage.
    if (!cwKeyingAllowed() || !cwTargetAvailable(rx)) { return {}; }
    if (!cwTryAcquireOwnership(m_cmdOwner)) { return {}; }
    if (m_cwKeyerPressed) { return {}; }
    // From Thetis TCIServer.cs:8778-8815 [v2.10.3.15] — buildMessageOperation.
    const QString prefix = cwNormalizeMessageField(args.at(1));
    const QString callsign = cwNormalizeMessageField(args.at(2));
    const QString suffix = cwNormalizeMessageField(args.mid(3).join(QLatin1Char(',')));
    int repeatCount = 1;
    QString callsignBase = cwParseCallsignBase(callsign, &repeatCount);
    if (callsignBase.trimmed().isEmpty()) {
        callsignBase = QStringLiteral("?");
    }
    // The callsign and suffix start at the prefix's final speed.
    const QString lead = cwSpeedMarks(cwNetSpeedMarks(prefix));
    QList<CwSegment> segments;
    if (!prefix.isEmpty()) {
        segments.append(CwSegment{prefix, false});
    }
    segments.append(CwSegment{lead + cwBuildRepeatedCallsign(callsignBase, repeatCount), true});
    if (!suffix.isEmpty()) {
        segments.append(CwSegment{lead + suffix, false});
    }
    cwStartOperation(rx, segments);
    cwReleaseOwnershipIfIdle();
    return {};
}

// From Thetis TCIServer.cs:8563-8610 [v2.10.3.15] — Stop: the macros, the
// keyer and CWX (AbortSending) stop, and the terminal's PTT drops.
QString TciProtocol::handleCwMacrosStopCommand()
{
    if (!cwIsCurrentOwner(m_cmdOwner)) { return {}; }
    RadioModel* radio = cwRadio();
    m_cwSegments.clear();
    m_cwOperationActive = false;
    m_cwOperationRx = -1;
    m_cwKeyerPressed = false;
    m_cwKeyerReleasePending = false;
    m_cwReleaseTerminalPttWhenIdle = false;
    if (radio && radio->cwxSender() && cwSettingsAllowed()) {
        radio->cwxSender()->stop();
    }
    cwReleaseKeyerMox();
    cwReleaseTerminalPtt();
    cwReleaseOwnershipIfIdle();
    return {};
}

// From Thetis TCIServer.cs:8625-8640 [v2.10.3.15] — DisconnectClient.
void TciProtocol::cwClientDisconnected(const void* owner)
{
    if (owner == nullptr || !cwIsCurrentOwner(owner)) { return; }
    m_cwTerminalEnabled[0] = false;
    m_cwTerminalEnabled[1] = false;
    m_cwReleaseTerminalPttWhenIdle = false;
    const void* previous = m_cmdOwner;
    m_cmdOwner = owner;
    handleCwMacrosStopCommand();
    m_cmdOwner = previous;
}

QString TciProtocol::handleKeyerCommand(const QStringList& args)
{
    // From Thetis TCIServer.cs:3582-3593 [v2.10.3.15] — handleKeyer.
    if (args.size() < 2 || args.size() > 3) { return {}; }
    bool ok = false;
    const int rx = args.at(0).trimmed().toInt(&ok);
    if (!ok) { return {}; }
    if (rx < 0 || rx > 1) { return {}; }
    bool pressed = false;
    if (!cwParseBool(args.at(1), &pressed)) { return {}; }
    int durationMs = 0;
    if (args.size() > 2) {
        durationMs = args.at(2).trimmed().toInt(&ok);
        if (!ok) { return {}; }
    }
    durationMs = std::max(0, durationMs);

    RadioModel* radio = cwRadio();
    if (!cwKeyingAllowed()) { return {}; }
    CwxSender* cwx = radio->cwxSender();

    // From Thetis TCIServer.cs:8479-8519 [v2.10.3.15] — HandleKeyer.
    if (pressed) {
        if (!cwTryAcquireOwnership(m_cmdOwner)) { return {}; }
        if (m_cwOperationActive || !m_cwSegments.isEmpty()) { return {}; }

        if (m_cwKeyerReleasePending) {
            cwx->setKeyHeld(false);
            cwOnKeyHeldChanged(false);
        }

        if (m_cwKeyerPressed) {
            return {};
        }

        // CWX text from elsewhere (the applet, CAT) keeps sending.
        if (cwx->isSending()) {
            cwReleaseOwnershipIfIdle();
            return {};
        }

        if (!cwTargetAvailable(rx) || !cwTxSliceInCw()) {
            cwReleaseOwnershipIfIdle();
            return {};
        }

        // The request gate first: a refusal emits its words and keys nothing.
        cwx->setKeyHeld(true);
        if (!cwx->isKeyHeld()) {
            cwReleaseOwnershipIfIdle();
            return {};
        }
        // From Thetis TCIServer.cs:9212-9238 [v2.10.3.15] —
        // ensureDirectKeyerMoxLocked: in Semi the keyer raises MOX itself,
        // unless MOX is already on.
        CwKeyerController* keyer = radio->cwKeyerController();
        if (keyer->effectiveBreakInMode() == CwBreakInMode::Semi && !radio->mox()) {
            radio->setMox(true);
            if (!radio->mox()) {
                cwx->setKeyHeld(false);
                cwReleaseOwnershipIfIdle();
                return {};
            }
            m_cwKeyerAssertedMox = true;
        }
        m_cwKeyerPressed = true;
        m_cwKeyerReleasePending = false;
        if (durationMs > 0) {
            m_cwKeyerReleasePending = true;
            cwx->releaseKeyAfter(durationMs);
            if (!cwx->isKeyHeld()) { cwOnKeyHeldChanged(false); }
        }
        return {};
    }

    if (!cwIsCurrentOwner(m_cmdOwner)) { return {}; }
    if (!m_cwKeyerPressed) { return {}; }

    // From Thetis TCIServer.cs:9050-9064 [v2.10.3.15] — scheduleKeyerReleaseLocked.
    m_cwKeyerReleasePending = true;
    cwx->releaseKeyAfter(durationMs);
    if (!cwx->isKeyHeld()) { cwOnKeyHeldChanged(false); }
    return {};
}

} // namespace NereusSDR
