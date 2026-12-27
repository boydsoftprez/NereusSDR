// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original requests to the logging services.
#include "ServiceHttp.h"

#include <QDateTime>
#include <QNetworkReply>
#include <QTimer>

#include <algorithm>
#include <memory>

namespace NereusSDR {
namespace {

constexpr int kLongestRetryAfterSec = 24 * 60 * 60;

int retryAfter(const QByteArray& header)
{
    bool ok = false;
    qint64 seconds = header.trimmed().toLongLong(&ok);
    if (!ok) {
        // "Tue, 22 Dec 2026 12:00:00 GMT", and Qt knows no "GMT" there.
        const QString text = QString::fromLatin1(header.trimmed()).replace(QStringLiteral("GMT"), QStringLiteral("+0000"));
        const QDateTime at = QDateTime::fromString(text, Qt::RFC2822Date);
        seconds = at.isValid() ? QDateTime::currentDateTimeUtc().secsTo(at) : 0;
    }
    return int(std::clamp<qint64>(seconds, 0, kLongestRetryAfterSec));
}

} // namespace

ServiceHttp::ServiceHttp(int timeoutMs, qint64 maxBytes, int wholeMs)
    : m_timeoutMs(timeoutMs), m_maxBytes(maxBytes), m_wholeMs(wholeMs)
{
}

ServiceHttp::~ServiceHttp() { cancel(); }

bool ServiceHttp::isAllowed(const QUrl& url)
{
    if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty()) { return false; }
    const QString host = url.host();
    const bool here = host == u"127.0.0.1" || host == u"::1" || host == u"localhost";
    return url.scheme() == u"https" || (here && url.scheme() == u"http");
}

void ServiceHttp::cancel()
{
    for (QNetworkReply* reply : m_network.findChildren<QNetworkReply*>()) {
        reply->disconnect();
        reply->abort();
        reply->deleteLater();
    }
}

void ServiceHttp::send(const QNetworkRequest& asked, const QByteArray& verb, const QByteArray& body, QObject* context,
                       std::function<void(ServiceReply)> done)
{
    using Failure = ServiceReply::Failure;
    if (!isAllowed(asked.url())) {
        QMetaObject::invokeMethod(context, [done = std::move(done)] {
            ServiceReply out;
            out.failure = Failure::Insecure;
            done(out);
        }, Qt::QueuedConnection);
        return;
    }
    QNetworkRequest request = asked;
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    // Nothing a service sets is carried from one request to the next.
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(m_timeoutMs);
    request.setRawHeader("Accept-Language", "en");
    QNetworkReply* const reply = verb == "GET" ? m_network.get(request)
        : verb == "POST"                       ? m_network.post(request, body)
                                               : m_network.sendCustomRequest(request, verb, body);
    reply->setParent(&m_network);
    QTimer::singleShot(m_wholeMs, reply, &QNetworkReply::abort);
    struct Read {
        QByteArray body;
        bool tooLarge{false};
    };
    const auto read = std::make_shared<Read>();
    const auto take = [reply, read, most = m_maxBytes] {
        if (read->tooLarge) { return; }
        const qint64 told = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        read->body += reply->readAll();
        if (told <= most && read->body.size() <= most) { return; }
        read->tooLarge = true;
        read->body.clear();
        reply->abort();
    };
    QObject::connect(reply, &QNetworkReply::readyRead, reply, take);
    QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, read, take, done = std::move(done)] {
        // Errors up to 199 are the connection's. The others stand for a status,
        // which the service has to explain itself.
        const bool broken = reply->error() != QNetworkReply::NoError && reply->error() < 200;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (!broken) { take(); }
        ServiceReply out;
        if (read->tooLarge) {
            out.failure = Failure::TooLarge;
        } else if (status >= 300 && status < 400) {
            out.failure = Failure::Redirect;
        } else if (broken || status == 0) {
            out.failure = Failure::NoAnswer;
        } else {
            out.status = status;
            out.body = read->body;
            out.contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();
            out.retryAfterSec = retryAfter(reply->rawHeader("Retry-After"));
        }
        done(out);
    });
}

} // namespace NereusSDR
