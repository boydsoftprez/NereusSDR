// SPDX-License-Identifier: GPL-3.0-or-later
//
// NereusSDR - SocketIoReporter implementation.
//
// Ported from freedv-gui src/reporting/FreeDVReporter.cpp [@77e793a], with the
// Qt6 lifecycle (QWebSocket member + slots, QTimer ping/reconnect,
// exponential-backoff reconnect math) and the Engine.IO / Socket.IO state
// machine from AetherSDR src/core/FreeDvClient.cpp [@0cd4559].
//   Moved here from FreeDVReporterClient.cpp, which had ported them.
//
// License (upstream):
//   - freedv-gui carries an LGPLv2.1+ root license (`freedv-gui/COPYING`).
//     The specific `FreeDVReporter.{h,cpp}` files carry a permissive
//     BSD-2-Clause-style file header (Copyright Mooneer Salem, no per-
//     file project copyright line); the BSD permission block is
//     reproduced verbatim below per the upstream redistribution clause.
//   - AetherSDR is GPL-3.0-or-later
//     (https://github.com/ten9876/AetherSDR/blob/main/LICENSE).
//
// LGPL is upgrade-compatible to GPL-3 (LGPL §3 conversion clause); the
// BSD-2-Clause file-header carve-out is GPL-compatible by its own terms.
//
// --- From freedv-gui src/reporting/FreeDVReporter.cpp [@77e793a] (verbatim header) ---
//
// =========================================================================
//  Name:            FreeDVReporter.h
//  Purpose:         Implementation of interface to freedv-reporter
//
//  Authors:         Mooneer Salem
//  License:
//
//  All rights reserved.
//
//  Redistribution and use in source and binary forms, with or without
//  modification, are permitted provided that the following conditions
//  are met:
//
//  - Redistributions of source code must retain the above copyright
//  notice, this list of conditions and the following disclaimer.
//
//  - Redistributions in binary form must reproduce the above copyright
//  notice, this list of conditions and the following disclaimer in the
//  documentation and/or other materials provided with the distribution.
//
//  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
//  ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
//  LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
//  A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
//  OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
//  EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
//  PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
//  PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
//  LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
//  NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
//  SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
// =========================================================================
//
// Modification history (NereusSDR):
//   2026-12-31 - The WebSocket, the Engine.IO and Socket.IO framing and the
//                reconnects of FreeDVReporterClient, moved here unchanged so
//                that the HamDV map's client shares them. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.

#include "SocketIoReporter.h"
#include "LogCategories.h"

#include <QJsonDocument>
#include <algorithm>

namespace NereusSDR {

SocketIoReporter::SocketIoReporter(const QString& serverUrl, const QString& logName,
                                   bool sendsPings, QObject* parent)
    : QObject(parent)
    , m_reconnectTimer(new QTimer(this))
    , m_serverUrl(serverUrl)
    , m_logName(logName)
    , m_sendsPings(sendsPings)
    , m_pingTimer(new QTimer(this))
{
#ifdef HAVE_WEBSOCKETS
    // From AetherSDR src/core/FreeDvClient.cpp:14-39 [@0cd4559]
    m_ws = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    connect(m_ws, &QWebSocket::connected, this, &SocketIoReporter::onWsConnected);
    connect(m_ws, &QWebSocket::disconnected, this, &SocketIoReporter::onWsDisconnected);
    connect(m_ws, &QWebSocket::textMessageReceived, this, &SocketIoReporter::onWsTextMessage);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(m_ws, &QWebSocket::errorOccurred, this, &SocketIoReporter::onWsError);
#else
    connect(m_ws, QOverload<QAbstractSocket::SocketError>::of(&QWebSocket::error),
            this, &SocketIoReporter::onWsError);
#endif
#endif

    m_pingTimer->setSingleShot(false);
    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, &SocketIoReporter::onReconnectTimer);

    // Engine.IO ping keepalive. Reply handled in handleEngineIO.
    // From AetherSDR src/core/FreeDvClient.cpp:34-38 [@0cd4559]
    connect(m_pingTimer, &QTimer::timeout, this, [this] {
#ifdef HAVE_WEBSOCKETS
        if (m_ws && m_ws->state() == QAbstractSocket::ConnectedState) {
            sendText(QStringLiteral("2"));  // client-side Engine.IO Ping
        }
#endif
    });
}

SocketIoReporter::~SocketIoReporter() = default;

void SocketIoReporter::setServerUrl(const QString& url)
{
    m_serverUrl = url;
}

void SocketIoReporter::openConnection()
{
    m_intentionalDisconnect = false;
    m_reconnectAttempts = 0;

#ifdef HAVE_WEBSOCKETS
    openSocket();
#else
    qCWarning(lcSpots) << qUtf8Printable(m_logName) << "built without Qt6::WebSockets;"
                       << "live connections are disabled.";
    emit connectionError(QStringLiteral("Qt6::WebSockets not available"));
#endif
}

void SocketIoReporter::closeConnection()
{
    m_intentionalDisconnect = true;
    m_pingTimer->stop();
    m_reconnectTimer->stop();

#ifdef HAVE_WEBSOCKETS
    if (m_ws && m_ws->state() != QAbstractSocket::UnconnectedState) {
        m_ws->close();
    }
#endif

    m_connected.store(false);
    onConnectionGone();
    emit disconnected();
}

void SocketIoReporter::openSocket()
{
    const QUrl url(m_serverUrl);
    const QString refusal = refusalToOpen(url);
    if (!refusal.isEmpty()) {
        qCWarning(lcSpots) << qUtf8Printable(m_logName) << refusal;
        emit connectionError(refusal);
        return;
    }
#ifdef HAVE_WEBSOCKETS
    if (m_ws) {
        m_ws->open(url);
    }
#endif
}

void SocketIoReporter::markConnected()
{
    m_connected.store(true);
    m_reconnectAttempts = 0;
}

// ── WebSocket slots ─────────────────────────────────────────────────────

void SocketIoReporter::onWsConnected()
{
    // Engine.IO open packet will arrive as the first text message;
    // we send the Socket.IO Connect from handleEngineIO type '0'
    // (handshake completes on receipt, not on TCP up).
    // From AetherSDR src/core/FreeDvClient.cpp:92-96 [@0cd4559]
    qCDebug(lcSpots) << qUtf8Printable(m_logName) << "WebSocket connected";
}

void SocketIoReporter::onWsDisconnected()
{
    // From AetherSDR src/core/FreeDvClient.cpp:98-115 [@0cd4559]
    m_connected.store(false);
    m_pingTimer->stop();
    onConnectionGone();

    if (m_intentionalDisconnect) {
        qCDebug(lcSpots) << qUtf8Printable(m_logName) << "disconnected (intentional)";
        return;
    }

    // Auto-reconnect with exponential backoff.
    // From AetherSDR src/core/FreeDvClient.cpp:107-113 [@0cd4559] — original
    // pattern is `1 << m_reconnectAttempts`. NereusSDR fix: clamp shift count
    // to avoid signed-int UB. The backoff saturates at MaxReconnectDelayMs
    // well before 30 attempts, so capping has no behavioral effect on a
    // healthy connection.
    // 2026-12-31: clamped at 10, still past the cap; 5000 << 30 overflowed.
    const int shiftBits = std::min(m_reconnectAttempts, 10);
    int delay = std::min(InitialReconnectDelayMs * (1 << shiftBits),
                         MaxReconnectDelayMs);
    qCDebug(lcSpots) << qUtf8Printable(m_logName) << "disconnected, reconnecting in" << delay << "ms";
    emit rawLineReceived(QString("--- Disconnected, reconnecting in %1s ---").arg(delay / 1000));
    m_reconnectTimer->start(delay);
    // iPhone plan Task 22 (NereusSDR addition): the Core's spot source host
    // shows the drop and the retry.
    emit connectionLost(delay);
}

void SocketIoReporter::onWsError(QAbstractSocket::SocketError err)
{
    // From AetherSDR src/core/FreeDvClient.cpp:117-123 [@0cd4559]
    Q_UNUSED(err);
#ifdef HAVE_WEBSOCKETS
    QString msg = m_ws ? m_ws->errorString() : QStringLiteral("(unknown)");
#else
    QString msg = QStringLiteral("(WebSockets disabled)");
#endif
    qCWarning(lcSpots) << qUtf8Printable(m_logName) << "WebSocket error:" << msg;
    emit connectionError(msg);
}

void SocketIoReporter::onReconnectTimer()
{
    // From AetherSDR src/core/FreeDvClient.cpp:125-131 [@0cd4559]
    if (m_intentionalDisconnect) return;
    m_reconnectAttempts++;
    qCDebug(lcSpots) << qUtf8Printable(m_logName) << "reconnect attempt" << m_reconnectAttempts;
#ifdef HAVE_WEBSOCKETS
    openSocket();
#endif
}

void SocketIoReporter::retryNowForTest()
{
    if (m_reconnectTimer->isActive()) {
        m_reconnectTimer->stop();
        onReconnectTimer();
    }
}

void SocketIoReporter::onWsTextMessage(const QString& message)
{
    // From AetherSDR src/core/FreeDvClient.cpp:135-139 [@0cd4559]
    if (message.isEmpty()) return;
    handleEngineIO(message);
}

void SocketIoReporter::sendText(const QString& msg)
{
    m_lastSentForTest = msg;
#ifdef HAVE_WEBSOCKETS
    if (m_ws && m_ws->state() == QAbstractSocket::ConnectedState) {
        m_ws->sendTextMessage(msg);
    }
#endif
}

QString SocketIoReporter::eventText(const QString& name, const QJsonObject& data)
{
    const QJsonArray arr{name, data};
    return QStringLiteral("42")
        + QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QString SocketIoReporter::eventText(const QString& name)
{
    QJsonArray arr;
    arr.append(name);
    return QStringLiteral("42")
        + QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QString SocketIoReporter::osName()
{
#if defined(Q_OS_MACOS)
    return QStringLiteral("macOS");
#elif defined(Q_OS_WIN)
    return QStringLiteral("Windows");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("Linux");
#else
    return QStringLiteral("Unknown");
#endif
}

// ── Engine.IO / Socket.IO framing ───────────────────────────────────────
//
// Wire protocol authority: freedv-gui ships its own SocketIoClient
// (src/util/SocketIoClient.cpp [@77e793a]) which we do not port (it
// uses the websocketpp 3rd-party library and its own thread). Qt
// structure: AetherSDR src/core/FreeDvClient.cpp:141-219 [@0cd4559]
// already implemented the same Engine.IO v4 / Socket.IO v4 state
// machine on top of QWebSocket. We follow the AetherSDR shape with
// freedv-gui-faithful event dispatch.

void SocketIoReporter::handleEngineIO(const QString& raw)
{
    // From AetherSDR src/core/FreeDvClient.cpp:141-179 [@0cd4559]
    if (raw.isEmpty()) return;
    QChar type = raw.at(0);

    if (type == '0') {
        // Engine.IO Open: server sends JSON with sid, pingInterval,
        // pingTimeout. Parse pingInterval and start the keepalive
        // timer, then respond with Socket.IO Connect.
        QJsonDocument doc = QJsonDocument::fromJson(raw.mid(1).toUtf8());
        QJsonObject obj = doc.object();
        m_pingIntervalMs = obj.value(QStringLiteral("pingInterval")).toInt(25000);
        if (m_sendsPings) {
            m_pingTimer->start(m_pingIntervalMs);
        }
        sendSignOn();
        return;
    }

    if (type == '2') {
        // Engine.IO Ping -> reply with Pong
        sendText(QStringLiteral("3"));
        return;
    }

    if (type == '3') {
        // Engine.IO Pong -- response to our keepalive ping
        return;
    }

    if (type == '4') {
        // Engine.IO Message -- contains Socket.IO payload
        handleSocketIO(raw.mid(1));
        return;
    }
    // type '6' = noop, others = ignore
}

void SocketIoReporter::handleSocketIO(const QString& payload)
{
    // From AetherSDR src/core/FreeDvClient.cpp:181-219 [@0cd4559]
    if (payload.isEmpty()) return;

    QChar sioType = payload.at(0);

    if (sioType == '0') {
        // Socket.IO Connect ACK -- "0{"sid":"..."}"
        onSocketIoAccepted();
        return;
    }

    if (sioType == '2') {
        // Socket.IO Event -- "2["event_name",{...}]"
        QString json = payload.mid(1);
        QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
        if (!doc.isArray()) return;
        onSocketIoEvent(doc.array());
        return;
    }

    if (sioType == '1') {
        // Socket.IO Disconnect
        qCDebug(lcSpots) << qUtf8Printable(m_logName) << "server disconnected us";
        onSocketIoDisconnect();
        return;
    }

    if (sioType == '4') {
        // Socket.IO Connect refused -- "4{"message":"..."}"
        onSocketIoRefused(payload.mid(1));
        return;
    }
}

void SocketIoReporter::onSocketIoDisconnect()
{
    m_connected.store(false);
}

} // namespace NereusSDR
