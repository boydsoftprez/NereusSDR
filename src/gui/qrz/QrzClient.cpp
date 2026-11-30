// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. QRZ XML Logbook Data, spec 1.34
// (https://www.qrz.com/XML/current_spec.html).
// =================================================================
// src/gui/qrz/QrzClient.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-11-30 - Review fixes: request fields are percent-encoded by
//                 qrzEncodeQuery (a "+" or "%41" in the password reaches
//                 QRZ as typed); a failed request shows the fixed words of
//                 qrzNetworkErrorText, never QNetworkReply::errorString(),
//                 whose text carries the login URL and its password; an
//                 unreadable reply fails before any field is used.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code (Opus 5.5).
//   2026-11-30 - signIn() starts a session without a callsign lookup.
//                 Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - New. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
// =================================================================

#include "gui/qrz/QrzClient.h"

#include <QNetworkAccessManager>
#include <QRegularExpression>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QXmlStreamReader>

#include <utility>

namespace NereusSDR {

namespace {

constexpr int kTransferTimeoutMs = 15000;

QString fieldText(QXmlStreamReader& reader)
{
    return reader.readElementText(QXmlStreamReader::SkipChildElements).trimmed();
}

} // namespace

QString qrzNormalizeCall(const QString& callsign)
{
    QString call = callsign.trimmed();
    for (int i = 0; i < call.size(); ++i) {
        if (call[i].isLetter()) {
            call[i] = call[i].toUpper();
        }
    }
    return call;
}

QByteArray qrzEncodeQuery(const QList<std::pair<QString, QString>>& fields)
{
    // QUrlQuery leaves "+" alone, which the server reads as a space, and
    // takes "%41" as already encoded. toPercentEncoding encodes every byte
    // but the unreserved set, so the server decodes exactly what was typed.
    QByteArray query;
    for (const auto& field : fields) {
        if (!query.isEmpty()) {
            query += '&';
        }
        query += QUrl::toPercentEncoding(field.first);
        query += '=';
        query += QUrl::toPercentEncoding(field.second);
    }
    return query;
}

QString qrzNetworkErrorText(QNetworkReply::NetworkError error, int httpStatus)
{
    if (httpStatus >= 400) {
        return QrzClient::tr("QRZ answered with error %1. Try again later.").arg(httpStatus);
    }
    switch (error) {
    case QNetworkReply::OperationCanceledError:
    case QNetworkReply::TimeoutError:
        return QrzClient::tr("QRZ did not answer in time.");
    case QNetworkReply::SslHandshakeFailedError:
        return QrzClient::tr("Could not make a secure connection to QRZ.");
    case QNetworkReply::HostNotFoundError:
    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::RemoteHostClosedError:
    case QNetworkReply::TemporaryNetworkFailureError:
    case QNetworkReply::NetworkSessionFailedError:
    case QNetworkReply::UnknownNetworkError:
        return QrzClient::tr("Could not reach QRZ. Check the internet connection.");
    default:
        break;
    }
    return QrzClient::tr("Could not reach QRZ.");
}

QrzReply parseQrzXml(const QByteArray& xml)
{
    QrzReply reply;
    QXmlStreamReader reader(xml);
    QString section;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement()) {
            const QString name = reader.name().toString();
            if (name == QLatin1String("Session") || name == QLatin1String("Callsign")
                || name == QLatin1String("DXCC")) {
                section = name;
                continue;
            }
            if (section.isEmpty()) {
                continue;
            }
            const QString text = fieldText(reader);
            if (section == QLatin1String("Session")) {
                if (name == QLatin1String("Key")) { reply.sessionKey = text; }
                else if (name == QLatin1String("Error")) { reply.error = text; }
                else if (name == QLatin1String("Message")) { reply.message = text; }
                else if (name == QLatin1String("SubExp")) { reply.subExp = text; }
            } else if (section == QLatin1String("Callsign")) {
                reply.hasCallsign = true;
                QrzRecord& call = reply.callsign;
                if (name == QLatin1String("call")) { call.call = text; }
                else if (name == QLatin1String("name_fmt")) { call.nameFmt = text; }
                else if (name == QLatin1String("fname")) { call.fname = text; }
                else if (name == QLatin1String("name")) { call.name = text; }
                else if (name == QLatin1String("nickname")) { call.nickname = text; }
                else if (name == QLatin1String("attn")) { call.attn = text; }
                else if (name == QLatin1String("addr1")) { call.street = text; }
                else if (name == QLatin1String("addr2")) { call.city = text; }
                else if (name == QLatin1String("state")) { call.state = text; }
                else if (name == QLatin1String("zip")) { call.zip = text; }
                else if (name == QLatin1String("country")) { call.country = text; }
                else if (name == QLatin1String("grid")) { call.grid = text; }
                else if (name == QLatin1String("lat")) { call.lat = text; }
                else if (name == QLatin1String("lon")) { call.lon = text; }
                else if (name == QLatin1String("county")) { call.county = text; }
                else if (name == QLatin1String("land")) { call.land = text; }
                else if (name == QLatin1String("class")) { call.licenseClass = text; }
                else if (name == QLatin1String("efdate")) { call.effectiveDate = text; }
                else if (name == QLatin1String("expdate")) { call.expireDate = text; }
                else if (name == QLatin1String("p_call")) { call.previousCall = text; }
                else if (name == QLatin1String("aliases")) { call.aliases = text; }
                else if (name == QLatin1String("cqzone")) { call.cqZone = text; }
                else if (name == QLatin1String("ituzone")) { call.ituZone = text; }
                else if (name == QLatin1String("iota")) { call.iota = text; }
                else if (name == QLatin1String("email")) { call.email = text; }
                else if (name == QLatin1String("qslmgr")) { call.qslMgr = text; }
                else if (name == QLatin1String("eqsl")) { call.eqsl = text; }
                else if (name == QLatin1String("mqsl")) { call.paperQsl = text; }
                else if (name == QLatin1String("lotw")) { call.lotw = text; }
                else if (name == QLatin1String("TimeZone")) { call.timeZone = text; }
                else if (name == QLatin1String("GMTOffset")) { call.gmtOffset = text; }
                else if (name == QLatin1String("image")) { call.imageUrl = text; }
                else if (name == QLatin1String("url")) { call.pageUrl = text; }
            }
        } else if (reader.isEndElement() && reader.name().toString() == section) {
            section.clear();
        }
    }
    if (reader.hasError()) {
        reply.parseError = reader.errorString();
    }
    return reply;
}

QString qrzPrimaryImageUrl(const QString& html)
{
    const QRegularExpression img(QStringLiteral("<img\\b[^>]*>"),
                                 QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression attr(
        QStringLiteral("\\b(src|alt)\\s*=\\s*(?:\"([^\"]*)\"|'([^']*)')"),
        QRegularExpression::CaseInsensitiveOption);
    QString bio;
    auto tags = img.globalMatch(html);
    while (tags.hasNext()) {
        const QString tag = tags.next().captured(0);
        QString src;
        QString alt;
        auto fields = attr.globalMatch(tag);
        while (fields.hasNext()) {
            const auto field = fields.next();
            const QString value = field.captured(2).isNull() ? field.captured(3) : field.captured(2);
            if (field.captured(1).compare(QStringLiteral("src"), Qt::CaseInsensitive) == 0) {
                src = value;
            } else {
                alt = value;
            }
        }
        src.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
        if (src.isEmpty() || src.contains(QStringLiteral("/ads/"), Qt::CaseInsensitive)) {
            continue;
        }
        if (alt.contains(QStringLiteral("Primary Image"), Qt::CaseInsensitive)) {
            return src;
        }
        if (bio.isEmpty() && src.contains(QStringLiteral("cdn-bio.qrz.com"), Qt::CaseInsensitive)) {
            bio = src;
        }
    }
    return bio;
}

QrzClient::QrzClient(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<QrzRecord>();
}

void QrzClient::setCredentials(const QString& username, const QString& password)
{
    if (username == m_username && password == m_password) {
        return;
    }
    m_username = username;
    m_password = password;
    m_sessionKey.clear();
    ++m_generation;
}

bool QrzClient::hasCredentials() const
{
    return !m_username.isEmpty() && !m_password.isEmpty();
}

void QrzClient::signIn()
{
    const int generation = ++m_generation;
    m_retried = false;
    m_signInOnly = true;
    if (!hasCredentials()) {
        emit signInFailed(tr("Enter your QRZ username and password."));
        return;
    }
    if (!m_sessionKey.isEmpty()) {
        emit signedIn();
        return;
    }
    startLogin(generation);
}

void QrzClient::lookup(const QString& callsign)
{
    const int generation = ++m_generation;
    m_signInOnly = false;
    m_call = qrzNormalizeCall(callsign);
    m_retried = false;
    if (m_call.isEmpty()) {
        emit lookupFailed(tr("Enter a callsign."));
        return;
    }
    if (!hasCredentials()) {
        emit lookupFailed(tr("Enter your QRZ username and password."));
        return;
    }
    if (m_sessionKey.isEmpty()) {
        startLogin(generation);
    } else {
        startLookup(generation);
    }
}

QUrl QrzClient::requestUrl(const QList<std::pair<QString, QString>>& fields) const
{
    QUrl url = m_endpoint;
    url.setQuery(QString::fromLatin1(qrzEncodeQuery(fields)), QUrl::StrictMode);
    return url;
}

void QrzClient::request(const QUrl& url, const std::function<void(const QrzReply&, const QString&)>& done)
{
    if (m_transport) {
        m_transport(url, [done](const QByteArray& body, const QString& error) {
            if (!error.isEmpty()) {
                done(QrzReply{}, error);
                return;
            }
            done(parseQrzXml(body), QString{});
        });
        return;
    }
    if (m_network == nullptr) {
        m_network = new QNetworkAccessManager(this);
    }
    QNetworkRequest req(url);
    req.setTransferTimeout(kTransferTimeoutMs);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("NereusSDR"));
    QNetworkReply* reply = m_network->get(req);
    reply->setParent(this);
    connect(reply, &QNetworkReply::finished, this, [reply, done]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            // Never errorString(): for an HTTP error it quotes the request
            // URL, and the login URL carries the password.
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            done(QrzReply{}, qrzNetworkErrorText(reply->error(), status));
            return;
        }
        done(parseQrzXml(reply->readAll()), QString{});
    });
}

void QrzClient::startLogin(int generation)
{
    const QUrl url = requestUrl({
        {QStringLiteral("username"), m_username},
        {QStringLiteral("password"), m_password},
        {QStringLiteral("agent"), QStringLiteral("NereusSDR")}});
    request(url, [this, generation](const QrzReply& reply, const QString& transportError) {
        handleLogin(generation, reply, transportError);
    });
}

void QrzClient::startLookup(int generation)
{
    const QUrl url = requestUrl({
        {QStringLiteral("s"), m_sessionKey},
        {QStringLiteral("callsign"), m_call}});
    request(url, [this, generation](const QrzReply& reply, const QString& transportError) {
        handleLookup(generation, reply, transportError);
    });
}

void QrzClient::handleLogin(int generation, const QrzReply& reply, const QString& transportError)
{
    if (generation != m_generation) {
        return;
    }
    const auto fail = [this](const QString& error) {
        if (m_signInOnly) {
            emit signInFailed(error);
        } else {
            emit lookupFailed(error);
        }
    };
    if (!transportError.isEmpty()) {
        fail(transportError);
        return;
    }
    // A cut-off or broken reply is not a session, even if a Key was read
    // before it broke.
    if (!reply.parseError.isEmpty()) {
        fail(tr("QRZ returned an unreadable reply."));
        return;
    }
    if (reply.sessionKey.isEmpty()) {
        if (!reply.error.isEmpty()) {
            fail(reply.error);
        } else {
            fail(tr("QRZ did not start a session."));
        }
        return;
    }
    m_sessionKey = reply.sessionKey;
    if (m_signInOnly) {
        emit signedIn();
        return;
    }
    startLookup(generation);
}

void QrzClient::handleLookup(int generation, const QrzReply& reply, const QString& transportError)
{
    if (generation != m_generation) {
        return;
    }
    if (!transportError.isEmpty()) {
        emit lookupFailed(transportError);
        return;
    }
    // A reply that broke part way would show a partial card.
    if (!reply.parseError.isEmpty()) {
        emit lookupFailed(tr("QRZ returned an unreadable reply."));
        return;
    }
    const bool refused = reply.error.contains(QStringLiteral("Connection refused"), Qt::CaseInsensitive);
    if (reply.sessionKey.isEmpty() && !m_retried && !refused) {
        m_sessionKey.clear();
        m_retried = true;
        startLogin(generation);
        return;
    }
    if (!reply.sessionKey.isEmpty()) {
        m_sessionKey = reply.sessionKey;
    }
    if (!reply.hasCallsign) {
        if (!reply.error.isEmpty()) {
            emit lookupFailed(reply.error);
        } else {
            emit lookupFailed(tr("Callsign not found."));
        }
        return;
    }
    QString notice = reply.message;
    if (notice.isEmpty() && reply.subExp.compare(QStringLiteral("non-subscriber"), Qt::CaseInsensitive) == 0) {
        notice = tr("A QRZ XML subscription is required for the full record.");
    }
    QrzRecord record = reply.callsign;
    if (record.call.isEmpty()) {
        record.call = m_call;
    }
    emit lookupReady(record, notice);
}

} // namespace NereusSDR
