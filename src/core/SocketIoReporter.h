// SPDX-License-Identifier: GPL-3.0-or-later
//
// NereusSDR - SocketIoReporter: a reporter server's connection (Engine.IO v4 and
// Socket.IO v4 over a WebSocket), for FreeDVReporterClient and
// HamDvReporterClient. A subclass gives the sign-on and reads the events.
//
// Ported from freedv-gui src/reporting/FreeDVReporter.h [@77e793a], with the
// Qt6 lifecycle (QWebSocket member + slots, QTimer ping/reconnect,
// exponential-backoff reconnect math) and the Engine.IO / Socket.IO state
// machine from AetherSDR src/core/FreeDvClient.h [@0cd4559].
//   Moved here from FreeDVReporterClient.h, which had ported them.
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
// --- From freedv-gui src/reporting/FreeDVReporter.h [@77e793a] (verbatim header) ---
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

#pragma once

#include "core/NereusCoreExport.h"
#include <QObject>
#include <QAbstractSocket>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <atomic>

#ifdef HAVE_WEBSOCKETS
#include <QWebSocket>
#else
class QWebSocket;
#endif

namespace NereusSDR {

class NEREUS_CORE_EXPORT SocketIoReporter : public QObject {
    Q_OBJECT

public:
    ~SocketIoReporter() override;

    bool isConnected() const { return m_connected.load(); }
    void setServerUrl(const QString& url);
    QString serverUrl() const { return m_serverUrl; }

    // Test seams: a test may drive the parsers without a socket.
    int pingIntervalMsForTest() const { return m_pingIntervalMs; }
    QString lastSentMessageForTest() const { return m_lastSentForTest; }
    void clearLastSentForTest() { m_lastSentForTest.clear(); }
    void handleEngineIOForTest(const QString& msg) { handleEngineIO(msg); }
    void handleSocketIOForTest(const QString& msg) { handleSocketIO(msg); }
    // The wait for the next try, if there is one, ends now.
    void retryNowForTest();

signals:
    // Connection lifecycle
    void connected();
    void disconnected();
    void connectionError(const QString& error);
    /// iPhone plan Task 22: the connection dropped without a stop; the
    /// client tries again in `retryInMs`.
    void connectionLost(int retryInMs);

    // Debug stream
    void rawLineReceived(const QString& line);

protected:
    // `logName` begins each log line. With `sendsPings` the client pings the
    // server too, as FreeDV's does; every client answers the server's pings.
    SocketIoReporter(const QString& serverUrl, const QString& logName, bool sendsPings,
                     QObject* parent);

    void openConnection();
    void closeConnection();

    // What a server gets once the WebSocket is up (Engine.IO Open).
    virtual void sendSignOn() = 0;
    // Socket.IO Connect ACK, a refusal of it, an event and a Disconnect.
    virtual void onSocketIoAccepted() = 0;
    virtual void onSocketIoRefused(const QString& payload) { Q_UNUSED(payload); }
    virtual void onSocketIoEvent(const QJsonArray& event) = 0;
    virtual void onSocketIoDisconnect();
    // The connection ended, asked for or not.
    virtual void onConnectionGone() {}
    // Why this client may not connect to `url`; empty when it may. The one
    // place that opens a socket asks first.
    virtual QString refusalToOpen(const QUrl& url) const { Q_UNUSED(url); return {}; }

    // Opens the socket at the server's address.
    virtual void openSocket();
    virtual void onWsError(QAbstractSocket::SocketError err);
    virtual void onWsDisconnected();

    // The server took the sign-on: connected, and the retry delay starts over.
    void markConnected();

    // Send helper (records the last message for the test seam, then
    // forwards to QWebSocket if a real socket is wired in HAVE_
    // WEBSOCKETS builds).
    void sendText(const QString& msg);
    // One Socket.IO event: "42" and the array [name, data], or [name].
    static QString eventText(const QString& name, const QJsonObject& data);
    static QString eventText(const QString& name);
    // The host's name in the sign-on's "os".
    static QString osName();

    // Engine.IO / Socket.IO framing. See FreeDVReporter.cpp parser
    // body in freedv-gui [@77e793a] for the wire format authority;
    // FreeDvClient.cpp [@0cd4559] for the Qt-side Socket.IO state
    // machine these methods follow.
    virtual void handleEngineIO(const QString& raw);
    void handleSocketIO(const QString& payload);

    QWebSocket*  m_ws{nullptr};
    QTimer*      m_reconnectTimer{nullptr};
    bool         m_intentionalDisconnect{false};
    int          m_pingIntervalMs{25000};
    QString      m_serverUrl;

private:
    void onWsConnected();
    void onWsTextMessage(const QString& message);
    void onReconnectTimer();

    const QString m_logName;
    const bool    m_sendsPings;
    QTimer*       m_pingTimer{nullptr};
    std::atomic<bool> m_connected{false};
    int           m_reconnectAttempts{0};

    // Last-sent text for the test seam. We mirror the message here on
    // every sendText(); production callers ignore this field.
    QString m_lastSentForTest;

    // Defaults from AetherSDR (FreeDvClient.h:81-84 [@0cd4559]).
    static constexpr int MaxReconnectDelayMs     = 60000;
    static constexpr int InitialReconnectDelayMs = 5000;
};

} // namespace NereusSDR
