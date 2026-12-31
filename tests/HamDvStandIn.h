// tests/HamDvStandIn.h  (NereusSDR)
// no-port-check: NereusSDR-original.
//
// The stand-in for the HamDV map's server, on 127.0.0.1 only, shared by
// tst_hamdv_reporter and tst_spothub_hamdv_tab (R-DV-14).
//
// Modification history (NereusSDR):
//   2026-12-31: Moved out of tst_hamdv_reporter.cpp, unchanged. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.

#pragma once

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QStringList>
#include <QWebSocket>
#include <QWebSocketServer>

namespace {

// A reporter server on 127.0.0.1 that keeps every text it gets.
class StandIn : public QObject {
public:
    enum class Manner { Accepts, HangsUp, Refuses, SaysNothing };

    explicit StandIn(Manner how = Manner::Accepts)
        : manner(how), m_server(QStringLiteral("stand-in"), QWebSocketServer::NonSecureMode)
    {
        connect(&m_server, &QWebSocketServer::newConnection, this, [this] {
            while (QWebSocket* next = m_server.nextPendingConnection()) {
                next->setParent(this);
                socket = next;
                ++connections;
                if (manner == Manner::HangsUp) {
                    next->close();
                    continue;
                }
                connect(next, &QWebSocket::textMessageReceived, this, [this, next](const QString& t) {
                    texts.append(t);
                    if (!t.startsWith(QStringLiteral("40"))) {
                        return;
                    }
                    if (manner == Manner::Refuses) {
                        next->sendTextMessage(refusal);
                        next->close();
                    } else if (manner == Manner::Accepts) {
                        next->sendTextMessage(QStringLiteral("40{\"sid\":\"s\"}"));
                        next->sendTextMessage(QStringLiteral("42[\"connection_successful\"]"));
                    }
                });
                next->sendTextMessage(QStringLiteral(
                    "0{\"sid\":\"e\",\"pingInterval\":25000,\"pingTimeout\":25000}"));
            }
        });
        m_listening = m_server.listen(QHostAddress::LocalHost, 0);
    }
    bool ready() const { return m_listening; }
    QString url() const
    {
        return QStringLiteral("ws://127.0.0.1:%1/socket.io/?EIO=4&transport=websocket")
            .arg(m_server.serverPort());
    }
    bool isOpen() const { return socket && socket->state() == QAbstractSocket::ConnectedState; }
    QList<QJsonObject> events(const char* name) const
    {
        QList<QJsonObject> out;
        for (const QString& text : texts) {
            const QJsonArray event = QJsonDocument::fromJson(text.mid(2).toUtf8()).array();
            if (text.startsWith(QStringLiteral("42")) && event.at(0) == QLatin1String(name)) {
                out.append(event.at(1).toObject());
            }
        }
        return out;
    }
    bool mentions(const QString& what) const { return texts.join(QLatin1Char('\n')).contains(what); }

    Manner manner;
    QString refusal;
    QPointer<QWebSocket> socket;
    QStringList texts;
    int connections{0};

private:
    QWebSocketServer m_server;
    bool m_listening{false};
};

} // namespace
