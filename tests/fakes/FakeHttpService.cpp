// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original stand-in for a logging service.
#include "FakeHttpService.h"

#include <QTcpSocket>

#include <memory>

namespace NereusSDR::Test {

QByteArray FakeHttpService::whole(int status, const QByteArray& body, const QByteArray& headers)
{
    return "HTTP/1.1 " + QByteArray::number(status) + " Invented\r\nConnection: close\r\nContent-Length: "
        + QByteArray::number(body.size()) + "\r\n" + headers + "\r\n" + body;
}

FakeHttpService::FakeHttpService(QObject* parent) : QObject(parent), m_always(whole(500, "{}"))
{
    if (!m_server.listen(QHostAddress::LocalHost)) { qFatal("the stand-in service could not start"); }
    connect(&m_server, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket* const socket = m_server.nextPendingConnection()) {
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QTcpSocket::readyRead, this, [this, socket, bytes = std::make_shared<QByteArray>()] {
                *bytes += socket->readAll();
                const qsizetype split = bytes->indexOf("\r\n\r\n");
                if (split < 0) { return; }
                const QByteArray head = bytes->left(split);
                const qsizetype at = head.toLower().indexOf("content-length: ");
                const qsizetype length = at < 0 ? 0 : head.mid(at + 16).split('\r').first().toLongLong();
                if (bytes->size() - split - 4 < length) { return; }
                const QList<QByteArray> first = head.split('\r').first().split(' ');
                take(socket, {first.value(0), first.value(1), head, bytes->mid(split + 4, length)});
                bytes->clear();
            });
        }
    });
}

QString FakeHttpService::address(const QString& path) const
{
    return QStringLiteral("http://127.0.0.1:%1%2").arg(m_server.serverPort()).arg(path);
}

void FakeHttpService::answer(int status, const QByteArray& body, const QByteArray& headers)
{
    m_answers.append(whole(status, body, headers));
}

void FakeHttpService::answerRaw(const QByteArray& bytes) { m_answers.append(bytes); }

void FakeHttpService::answerAlways(int status, const QByteArray& body) { m_always = whole(status, body); }

void FakeHttpService::take(QTcpSocket* socket, const Request& request)
{
    requests.append(request);
    if (m_quiet) { return; }
    if (answerer) {
        socket->write(answerer(request));
        socket->disconnectFromHost();
        return;
    }
    socket->write(m_answers.isEmpty() ? m_always : m_answers.takeFirst());
    socket->disconnectFromHost();
}

} // namespace NereusSDR::Test
