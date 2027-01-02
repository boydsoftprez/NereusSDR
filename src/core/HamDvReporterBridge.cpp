// no-port-check: NereusSDR-original; see HamDvReporterBridge.h.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/core/HamDvReporterBridge.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-31 - Created. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include "core/HamDvReporterBridge.h"

#include "core/HamDvReporterClient.h"

#include <QElapsedTimer>
#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

constexpr int kTickMs = 100;
// The dial is at rest after this long, and a jump this far is a new place at
// once: what the FreeDV Reporter's own reports do (RadioModel).
constexpr qint64 kDialRestMs = 7000;
constexpr quint64 kDialJumpHz = 100000;
// nora docs/reporting.md [@7b4b3d1]: one report a second while a signal is
// held. hamdv src/main.cpp:2585-2755 [@1ccbde3]: none for 2 s after this
// station transmitted, and a callsign read as the signal ends still counts.
constexpr qint64 kHeardEveryMs = 1000;
constexpr qint64 kQuietAfterTransmitMs = 2000;
constexpr qint64 kLateCallsignMs = 2000;
constexpr int kSnrLimitDb = 99;

} // namespace

HamDvReporterBridge::HamDvReporterBridge(HamDvReporterClient* client, Look look, QObject* parent)
    : QObject(parent)
    , m_client(client)
    , m_look(std::move(look))
    , m_text(QStringLiteral("Stopped"))
{
    m_tick.setInterval(kTickMs);
    connect(&m_tick, &QTimer::timeout, this, &HamDvReporterBridge::refresh);
    connect(client, &HamDvReporterClient::linkChanged, this, &HamDvReporterBridge::updateState);
}

void HamDvReporterBridge::start()
{
    if (m_started) {
        return;
    }
    m_started = true;
    m_tick.start();
    refresh();
}

void HamDvReporterBridge::stop(const QString& reason)
{
    m_started = false;
    m_tick.stop();
    m_sliceId = -1;
    if (m_client) {
        m_client->stop();
    }
    setState(State::Off, reason.isEmpty() ? QStringLiteral("Stopped") : reason);
}

void HamDvReporterBridge::refreshSoon()
{
    if (!m_started || m_refreshPending) {
        return;
    }
    m_refreshPending = true;
    QMetaObject::invokeMethod(this, [this] {
        m_refreshPending = false;
        refresh();
    }, Qt::QueuedConnection);
}

void HamDvReporterBridge::refresh()
{
    if (!m_started || !m_client) {
        return;
    }
    const Station station = m_look();
    m_radioConnected = station.radioConnected;
    m_hasSlice = station.sliceId >= 0;
    if (m_radioConnected && m_hasSlice) {
        follow(station);
        m_client->start();
    } else {
        m_sliceId = -1;
        m_client->stop();
    }
    updateState();
}

void HamDvReporterBridge::follow(const Station& station)
{
    if (station.sliceId != m_sliceId || station.mode != m_mode) {
        // Another slice or another decoder: nothing heard so far is its.
        const bool anotherSlice = station.sliceId != m_sliceId;
        if (anotherSlice) {
            m_publishedHz = 0;
        }
        m_sliceId = station.sliceId;
        m_mode = station.mode;
        m_synced = false;
        m_overHeard = false;
        // The same slice's sync may still be the old mode's.
        m_needsFreshSignal = station.synced && !anotherSlice;
    }
    followDial(station);
    m_client->setMode(station.mode, station.sliceTransmitting);
    followHeard(station);
}

void HamDvReporterBridge::followDial(const Station& station)
{
    if (station.hz == 0) {
        return;
    }
    const quint64 moved = station.hz > m_publishedHz ? station.hz - m_publishedHz
                                                     : m_publishedHz - station.hz;
    if (m_publishedHz == 0) {
        publishDial(station.hz);
    } else if (moved >= kDialJumpHz) {
        publishDial(station.hz);
        // The decoder may still hold the signal of the old frequency.
        m_overHeard = false;
        m_needsFreshSignal = station.synced;
    } else if (station.hz != m_lastHz) {
        m_dialMovedMs = now();
    }
    m_lastHz = station.hz;
    // Keying says where at once. A station shown as receive only does not
    // tell the map that it keyed, not by this either.
    const bool keyed = station.sliceTransmitting && !m_client->receiveOnly();
    const bool keyedNow = keyed && !m_keyed;
    m_keyed = keyed;
    if (station.hz != m_publishedHz
        && (keyedNow || now() - m_dialMovedMs >= kDialRestMs)) {
        publishDial(station.hz);
    }
}

void HamDvReporterBridge::publishDial(quint64 hz)
{
    m_publishedHz = hz;
    m_client->setFrequency(hz);
}

void HamDvReporterBridge::followHeard(const Station& station)
{
    const qint64 at = now();
    if (station.transmitting) {
        m_wasTransmitting = true;
    } else if (m_wasTransmitting) {
        m_wasTransmitting = false;
        m_quietUntilMs = at + kQuietAfterTransmitMs;
    }

    if (!station.live) {
        // The decoder is on a recording, and may still be when it ends.
        m_synced = false;
        m_overHeard = false;
        m_needsFreshSignal = station.synced;
    }
    if (!station.synced) {
        m_needsFreshSignal = false;
        if (m_synced) {
            m_signalEndedMs = at;
        }
        m_synced = false;
    } else if (!m_needsFreshSignal && !m_synced) {
        m_synced = true;
        m_overHeard = true;
        m_reportedCallsign.clear();
        m_snrDb = std::numeric_limits<double>::quiet_NaN();
    }

    const bool lateCallsign = !m_synced && m_overHeard && !station.callsign.isEmpty()
        && station.callsign != m_reportedCallsign && at - m_signalEndedMs <= kLateCallsignMs;
    if ((!m_synced && !lateCallsign) || m_needsFreshSignal || !station.live
        || station.transmitting || at < m_quietUntilMs || std::isnan(m_snrDb)
        // The map would place it at the frequency it was last told.
        || station.hz != m_publishedHz
        || (m_reported && at - m_lastReportMs < kHeardEveryMs)) {
        return;
    }
    const int snr = static_cast<int>(
        std::lround(std::clamp(m_snrDb, -double(kSnrLimitDb), double(kSnrLimitDb))));
    if (m_client->sendRxReport(station.callsign, station.mode, snr)) {
        m_reported = true;
        m_lastReportMs = at;
        m_reportedCallsign = station.callsign;
    }
}

void HamDvReporterBridge::onSnr(int sliceId, float snrDb)
{
    if (sliceId == m_sliceId && m_synced && !std::isnan(snrDb)) {
        m_snrDb = snrDb;
    }
}

void HamDvReporterBridge::updateState()
{
    if (!m_started || !m_client) {
        return;
    }
    if (!m_radioConnected) {
        setState(State::Waiting, QStringLiteral("Waiting for the radio to connect"));
        return;
    }
    if (!m_hasSlice) {
        setState(State::Waiting,
                 QStringLiteral("Waiting for a slice in NORA V2, PACE V1 or MONDRIAN"));
        return;
    }
    switch (m_client->link()) {
    case HamDvReporterClient::Link::Off:
        break;
    case HamDvReporterClient::Link::Connecting:
        setState(State::Connecting, m_client->linkText());
        break;
    case HamDvReporterClient::Link::Connected:
        setState(State::Connected, m_client->linkText());
        break;
    case HamDvReporterClient::Link::Error:
        setState(State::Error, m_client->linkText());
        break;
    }
}

void HamDvReporterBridge::setState(State state, const QString& text)
{
    if (m_state == state && m_text == text) {
        return;
    }
    m_state = state;
    m_text = text;
    emit stateChanged();
}

qint64 HamDvReporterBridge::now() const
{
    if (m_clock) {
        return m_clock();
    }
    static const QElapsedTimer started = [] {
        QElapsedTimer timer;
        timer.start();
        return timer;
    }();
    return started.elapsed();
}

} // namespace NereusSDR
