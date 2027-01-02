// no-port-check: NereusSDR-original; see HamDvReporterClient.h.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/core/HamDvReporterClient.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2027-01-01 - setReceiveOnly (R-DV-20). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-31 - Created. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include "core/HamDvReporterClient.h"

#include "core/LogCategories.h"
#include "core/WdspTypes.h"

#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonDocument>
#include <algorithm>

namespace NereusSDR {

namespace {

// nora docs/reporting.md [@7b4b3d1]: the address, the role of a station that
// only reports, and the protocol version.
constexpr const char* kServerUrl =
    "wss://hamdv.rfcake.com/socket.io/?EIO=4&transport=websocket";
constexpr int kProtocolVersion = 2;

// A second, and a little more because messages can bunch up on the way.
constexpr qint64 kWindowMs = 1100;
// Reports leave one place in the window for the answer to a server's ping.
constexpr int kMaxReportsPerWindow = HamDvReporterClient::kMaxPerSecond - 1;
// How long the server may take to accept the station.
constexpr int kSignOnTimeoutMs = 20000;
// Then it pings every 25 s; two missed pings mean the connection is dead.
constexpr int kMinPingIntervalMs = 5000;
constexpr int kMaxPingIntervalMs = 60000;
// A server's message to a station that only reports is a few hundred bytes.
constexpr quint64 kMaxIncomingBytes = 65536;
constexpr int kMaxServerTextLength = 100;
// The list names a station once while it is heard, not once a second.
constexpr qint64 kHeardGapMs = 5000;

QString displayMode(const QString& wireName)
{
    for (const DSPMode mode : {DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN}) {
        if (digitalVoiceWireName(mode) == wireName) {
            return digitalVoiceDisplayName(mode);
        }
    }
    return wireName;
}

// One line of printable text, at most `length` characters.
QString plainLine(const QString& text, int length)
{
    QString line;
    for (const QChar ch : text.left(length * 4)) {
        line.append(ch.isPrint() || ch.isSurrogate() ? ch : QLatin1Char(' '));
    }
    line = line.trimmed().left(length);
    if (!line.isEmpty() && line.back().isHighSurrogate()) {
        line.chop(1);
    }
    return line;
}

} // namespace

HamDvReporterClient::HamDvReporterClient(QObject* parent)
    : SocketIoReporter(QString::fromLatin1(kServerUrl), QStringLiteral("HamDvReporterClient:"),
                       false, parent)
    , m_flushTimer(new QTimer(this))
    , m_silenceTimer(new QTimer(this))
    , m_linkText(QStringLiteral("Stopped"))
{
#ifdef HAVE_WEBSOCKETS
    m_ws->setMaxAllowedIncomingMessageSize(kMaxIncomingBytes);
    m_ws->setMaxAllowedIncomingFrameSize(kMaxIncomingBytes);
#endif
    m_flushTimer->setSingleShot(true);
    m_silenceTimer->setSingleShot(true);
    connect(m_flushTimer, &QTimer::timeout, this, &HamDvReporterClient::flush);
    connect(m_silenceTimer, &QTimer::timeout, this, &HamDvReporterClient::onSilence);
    connect(this, &SocketIoReporter::connectionLost, this, &HamDvReporterClient::onLost);
}

HamDvReporterClient::~HamDvReporterClient()
{
    stop();
}

QString HamDvReporterClient::refusalToConnectTo(const QUrl& url)
{
#ifdef NEREUS_BUILD_TESTS
    // An address, never a name: nothing is looked up.
    if (!QHostAddress(url.host()).isLoopback()) {
        return QStringLiteral("This test build reports only to a server on this computer.");
    }
#else
    Q_UNUSED(url);
#endif
    return {};
}

QString HamDvReporterClient::cutMessage(const QString& text)
{
    return plainLine(text, kMaxMessageLength);
}

void HamDvReporterClient::start()
{
    if (m_link != Link::Off && !m_intentionalDisconnect) {
        return;
    }
    const QUrl url(m_serverUrl);
    const QString refusal = refusalToConnectTo(url);
    if (!refusal.isEmpty() && m_link == Link::Error && m_linkText == refusal) {
        return;  // said already; the bridge asks ten times a second
    }
    m_failure.clear();
    m_wasConnected = false;
    if (!refusal.isEmpty()) {
        qCWarning(lcSpots) << "HamDvReporterClient:" << refusal;
        setLink(Link::Error, refusal);
        return;
    }
#ifndef HAVE_WEBSOCKETS
    setLink(Link::Error, QStringLiteral("This build cannot connect to the HamDV map."));
#else
    openConnection();
#endif
}

void HamDvReporterClient::stop()
{
    if (m_link == Link::Off) {
        return;
    }
    closeConnection();
    setLink(Link::Off, QStringLiteral("Stopped"));
}

void HamDvReporterClient::setIdentity(const QString& callsign, const QString& grid,
                                      const QString& message, const QString& version)
{
    m_callsign = callsign;
    m_grid = grid;
    m_version = version;
    setMessage(message);
}

// hamdv src/reporting/HamDVReporter.cpp:88 [@18014d1]: only the sign-on
// carries it, so a change means a new one.
void HamDvReporterClient::setReceiveOnly(bool on)
{
    if (m_receiveOnly == on) {
        return;
    }
    m_receiveOnly = on;
    // Before the sign-on went out, it will carry the new value anyway.
    if (m_opened && !m_signOnDue) {
        closeConnection();
        openConnection();
    }
}

void HamDvReporterClient::setFrequency(quint64 hz)
{
    m_wanted.hz = hz;
    flush();
}

void HamDvReporterClient::setMode(const QString& wireName, bool transmitting)
{
    m_wanted.mode = wireName;
    m_wanted.transmitting = transmitting;
    flush();
}

void HamDvReporterClient::setMessage(const QString& message)
{
    m_wanted.message = cutMessage(message);
    flush();
}

bool HamDvReporterClient::sendRxReport(const QString& callsign, const QString& wireName,
                                       int snrDb)
{
    flush();
    // The server counts these only after it knows the station's mode.
    if (!isConnected() || m_flushTimer->isActive() || m_told.mode.isEmpty()
        || !roomFor(kMaxReportsPerWindow)) {
        return false;
    }
    sendCounted(eventText(QStringLiteral("rx_report"),
                          {{QStringLiteral("callsign"), callsign},
                           {QStringLiteral("mode"), wireName},
                           {QStringLiteral("snr"), snrDb}}));
    const QString heard = callsign.isEmpty()
        ? QStringLiteral("Heard %1, no callsign").arg(displayMode(wireName))
        : QStringLiteral("Heard %1 in %2").arg(callsign, displayMode(wireName));
    if (heard != m_lastHeard || now() - m_lastHeardMs > kHeardGapMs) {
        emit sent(QStringLiteral("%1, SNR %2 dB").arg(heard).arg(snrDb));
    }
    m_lastHeard = heard;
    m_lastHeardMs = now();
    return true;
}

void HamDvReporterClient::sendSignOn()
{
    m_signOnDue = true;
    flush();
}

// "4{"message":"..."}": the server says why and closes.
void HamDvReporterClient::onSocketIoRefused(const QString& payload)
{
    const QString why = plainLine(QJsonDocument::fromJson(payload.toUtf8())
                                      .object().value(QStringLiteral("message")).toString(),
                                  kMaxServerTextLength);
    m_failure = why.isEmpty()
        ? QStringLiteral("The HamDV map refused the connection.")
        : QStringLiteral("The HamDV map refused the connection: %1.")
              .arg(why.endsWith(QLatin1Char('.')) ? why.chopped(1) : why);
    // Its text may name this computer's address, so it stays out of the log.
    qCWarning(lcSpots) << "HamDvReporterClient: the server refused the connection";
    dropConnection();
}

void HamDvReporterClient::onSocketIoEvent(const QJsonArray& event)
{
    if (event.isEmpty() || !m_opened || isConnected() || m_signOnDue
        || event.at(0).toString() != QLatin1String("connection_successful")) {
        return;
    }
    markConnected();
    m_wasConnected = true;
    m_failure.clear();
    m_told = {};
    qCInfo(lcSpots) << "HamDvReporterClient: connected";
    setLink(Link::Connected, QStringLiteral("Connected"));
    emit connected();
    flush();
}

void HamDvReporterClient::onSocketIoDisconnect()
{
    dropConnection();
}

void HamDvReporterClient::onConnectionGone()
{
    m_opened = false;
    m_signOnDue = false;
    m_pongDue = false;
    m_told = {};
    m_flushTimer->stop();
    m_silenceTimer->stop();
}

void HamDvReporterClient::openSocket()
{
#ifdef HAVE_WEBSOCKETS
    abortSocket();
    m_reconnectTimer->stop();
    onConnectionGone();
    m_wasConnected = false;
    m_failure.clear();
    setLink(Link::Connecting, QStringLiteral("Connecting"));
    m_silenceTimer->start(kSignOnTimeoutMs);
    SocketIoReporter::openSocket();
#endif
}

void HamDvReporterClient::onWsError(QAbstractSocket::SocketError err)
{
#ifdef HAVE_WEBSOCKETS
    if (m_intentionalDisconnect || m_abortingSocket) {
        return;
    }
    qCWarning(lcSpots) << "HamDvReporterClient: WebSocket error" << err << m_ws->errorString();
    // A connection that never came up ends without a "disconnected".
    dropConnection();
#else
    Q_UNUSED(err);
#endif
}

void HamDvReporterClient::onWsDisconnected()
{
    if (m_abortingSocket || m_reconnectTimer->isActive()) {
        return;  // given up already
    }
    SocketIoReporter::onWsDisconnected();
}

void HamDvReporterClient::abortSocket()
{
#ifdef HAVE_WEBSOCKETS
    if (m_ws->state() != QAbstractSocket::UnconnectedState) {
        m_abortingSocket = true;
        m_ws->abort();
        m_abortingSocket = false;
    }
#endif
}

// Ends the connection and starts the wait for the next try, once.
void HamDvReporterClient::dropConnection()
{
    if (m_intentionalDisconnect || m_reconnectTimer->isActive()) {
        return;
    }
    onWsDisconnected();
    // Later, because this may run while the socket hands over a message.
    QMetaObject::invokeMethod(this, [this] {
        if (m_reconnectTimer->isActive()) {
            abortSocket();
        }
    }, Qt::QueuedConnection);
}

void HamDvReporterClient::onLost(int retryInMs)
{
    const QString retry = QStringLiteral(" Trying again in %1 s.").arg((retryInMs + 999) / 1000);
    if (m_wasConnected && m_failure.isEmpty()) {
        setLink(Link::Connecting, QStringLiteral("Lost the connection.") + retry);
    } else {
        setLink(Link::Error, (m_failure.isEmpty()
                                  ? QStringLiteral("Could not reach the HamDV map.")
                                  : m_failure) + retry);
    }
}

void HamDvReporterClient::onSilence()
{
    qCWarning(lcSpots) << "HamDvReporterClient: no answer from the server";
    dropConnection();
}

void HamDvReporterClient::handleEngineIO(const QString& raw)
{
    // Late text of a connection that was given up.
    if (raw.isEmpty() || m_intentionalDisconnect || m_reconnectTimer->isActive()) {
        return;
    }
    if (raw.at(0) == QLatin1Char('0')) {
        if (m_opened) {
            return;
        }
        m_opened = true;
    }
    if (raw.at(0) == QLatin1Char('2')) {
        m_pongDue = true;
        flush();
    } else {
        SocketIoReporter::handleEngineIO(raw);
    }
    if (isConnected()) {
        m_silenceTimer->start(2 * std::clamp(m_pingIntervalMs, kMinPingIntervalMs,
                                             kMaxPingIntervalMs));
    }
}

void HamDvReporterClient::setLink(Link link, const QString& text)
{
    if (m_link == link && m_linkText == text) {
        return;
    }
    m_link = link;
    m_linkText = text;
    emit linkChanged();
}

qint64 HamDvReporterClient::now() const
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

bool HamDvReporterClient::roomFor(int limit)
{
    const qint64 since = now() - kWindowMs;
    m_sentAtMs.removeIf([since](qint64 at) { return at <= since; });
    return m_sentAtMs.size() < limit;
}

void HamDvReporterClient::sendCounted(const QString& text)
{
    m_sentAtMs.append(now());
    sendText(text);
}

void HamDvReporterClient::flush()
{
    bool waiting = false;
    const auto due = [this, &waiting](bool wanted, int limit) {
        if (!wanted || waiting) {
            return false;
        }
        waiting = !roomFor(limit);
        return !waiting;
    };
    if (due(m_pongDue, kMaxPerSecond)) {
        m_pongDue = false;
        sendCounted(QStringLiteral("3"));
    }
    if (due(m_signOnDue, kMaxReportsPerWindow)) {
        m_signOnDue = false;
        // nora docs/reporting.md [@7b4b3d1], "Sign on".
        const QJsonObject signOn{
            {QStringLiteral("role"), QStringLiteral("report_wo")},
            {QStringLiteral("callsign"), m_callsign},
            {QStringLiteral("grid_square"), m_grid},
            {QStringLiteral("version"), m_version},
            {QStringLiteral("rx_only"), m_receiveOnly},
            {QStringLiteral("os"), osName()},
            {QStringLiteral("protocol_version"), kProtocolVersion}};
        sendCounted(QStringLiteral("40")
                    + QString::fromUtf8(QJsonDocument(signOn).toJson(QJsonDocument::Compact)));
    }
    if (isConnected()) {
        if (due(m_wanted.hz != 0 && m_wanted.hz != m_told.hz, kMaxReportsPerWindow)) {
            m_told.hz = m_wanted.hz;
            sendCounted(eventText(QStringLiteral("freq_change"),
                                  {{QStringLiteral("freq"), static_cast<qint64>(m_told.hz)},
                                   {QStringLiteral("sideband"), QStringLiteral("USB")}}));
            emit sent(QStringLiteral("Frequency %1 MHz, USB")
                          .arg(static_cast<double>(m_told.hz) / 1.0e6, 0, 'f', 6));
        }
        const bool transmitting = m_wanted.transmitting && !m_receiveOnly;
        if (due(!m_wanted.mode.isEmpty()
                    && (m_wanted.mode != m_told.mode || transmitting != m_told.transmitting),
                kMaxReportsPerWindow)) {
            m_told.mode = m_wanted.mode;
            m_told.transmitting = transmitting;
            sendCounted(eventText(QStringLiteral("tx_report"),
                                  {{QStringLiteral("mode"), m_told.mode},
                                   {QStringLiteral("transmitting"), m_told.transmitting}}));
            emit sent(QStringLiteral("%1, %2")
                          .arg(displayMode(m_told.mode),
                               m_told.transmitting ? QStringLiteral("transmitting")
                                                   : QStringLiteral("receiving")));
        }
        if (due(m_wanted.message != m_told.message, kMaxReportsPerWindow)) {
            m_told.message = m_wanted.message;
            sendCounted(eventText(QStringLiteral("message_update"),
                                  {{QStringLiteral("message"), m_told.message}}));
            emit sent(m_told.message.isEmpty()
                          ? QStringLiteral("Message cleared")
                          : QStringLiteral("Message: %1").arg(m_told.message));
        }
    }
    if (!waiting) {
        m_flushTimer->stop();
    } else if (!m_flushTimer->isActive()) {
        const qint64 oldest = m_sentAtMs.isEmpty() ? now() : m_sentAtMs.first();
        m_flushTimer->start(static_cast<int>(
            std::clamp<qint64>(oldest + kWindowMs + 1 - now(), 1, kWindowMs)));
    }
}

} // namespace NereusSDR
