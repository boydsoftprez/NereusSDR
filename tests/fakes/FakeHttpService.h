// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original stand-in for a logging service.
#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QTcpServer>

#include <functional>

namespace NereusSDR::Test {

// A web service on this computer that answers with what it is told to, in
// order, and keeps every request as it came.
class FakeHttpService : public QObject {
public:
    explicit FakeHttpService(QObject* parent = nullptr);

    struct Request {
        QByteArray verb;
        QByteArray path;
        QByteArray head; // The first line too.
        QByteArray body;
    };
    QList<Request> requests;

    QString address(const QString& path = {}) const;
    // A whole answer. `headers` is lines that each end with \r\n.
    void answer(int status, const QByteArray& body, const QByteArray& headers = {});
    // Exactly these bytes, and then the connection closes.
    void answerRaw(const QByteArray& bytes);
    // What is answered when nothing else is left. A 500 to begin with.
    void answerAlways(int status, const QByteArray& body);
    // Asked first, when it is set. Nothing at all closes the connection without
    // an answer.
    std::function<QByteArray(const Request&)> answerer;
    static QByteArray whole(int status, const QByteArray& body, const QByteArray& headers = {});
    // Takes requests and never answers.
    void stayQuiet(bool quiet) { m_quiet = quiet; }

private:
    void take(QTcpSocket* socket, const Request& request);
    QTcpServer m_server;
    QList<QByteArray> m_answers;
    QByteArray m_always;
    bool m_quiet{false};
};

} // namespace NereusSDR::Test
