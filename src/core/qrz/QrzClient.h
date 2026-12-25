#pragma once
// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. QRZ XML Logbook Data, spec 1.34.
// =================================================================
// src/core/qrz/QrzClient.h  (NereusSDR)
// =================================================================
//
// One operator's callsign lookup against xmldata.qrz.com. The username
// and password belong to that operator. The session key stays in memory
// and is reused until QRZ drops it. restoreSession() puts a key saved
// from an earlier run back; lookups use it with no password.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22 - Moved from src/gui/qrz to the core library, so the Core can
//                 look callsigns up for every device. Reads the birth year.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-01 - A restored session key looks up with no password. When
//                 QRZ drops that key and there is no password, sessionExpired
//                 is sent instead of logging in again. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-30 - lookupQuietly: a lookup for the rotor that shares the
//                 session key and the cache but sends no signal, so the
//                 QRZ panel neither shows it nor loses its own lookup.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code (Opus 5.5).
//   2026-11-30 - qrzPrimaryImageUrl removed (no callsign-page download).
//                 A session cache of found records: the same call twice in
//                 one run asks QRZ once; cleared by clearCache and a new
//                 username. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code (Opus 5.5).
//   2026-11-30 - Review fixes: every request field is percent-encoded
//                 by hand, so "+", "%", "&", "=", spaces and non-ASCII
//                 reach QRZ as typed; a failed request shows fixed words
//                 (qrzNetworkErrorText), never Qt's text with the login
//                 URL; one qrzNormalizeCall; setEndpointForTest.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code (Opus 5.5).
//   2026-11-30 - signIn() starts a session without a callsign lookup.
//                 Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30 - New. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
// =================================================================

#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QHash>
#include <QNetworkReply>
#include <QObject>
#include <QString>
#include <QUrl>

#include <QList>

#include <functional>
#include <utility>

class QNetworkAccessManager;

namespace NereusSDR {

struct NEREUS_CORE_EXPORT QrzRecord {
    QString call;
    QString nameFmt;
    QString fname;
    QString name;
    QString nickname;
    QString attn;
    QString street;
    QString city;
    QString state;
    QString zip;
    QString country;
    QString grid;
    QString lat;
    QString lon;
    QString county;
    QString land;
    QString licenseClass;
    QString effectiveDate;
    QString expireDate;
    QString previousCall;
    QString aliases;
    QString cqZone;
    QString ituZone;
    QString iota;
    QString email;
    QString born;
    QString qslMgr;
    QString eqsl;
    QString paperQsl;
    QString lotw;
    QString timeZone;
    QString gmtOffset;
    QString imageUrl;
    QString pageUrl;
};

// What one QRZ XML reply said. parseError is set when the body was not
// the QRZ document; error and message are QRZ's own Session fields.
struct NEREUS_CORE_EXPORT QrzReply {
    QString sessionKey;
    QString error;
    QString message;
    QString subExp;
    bool hasCallsign = false;
    QString parseError;
    QrzRecord callsign;
};

NEREUS_CORE_EXPORT QrzReply parseQrzXml(const QByteArray& xml);
// A callsign as QRZ wants it: trimmed, letters upper case.
NEREUS_CORE_EXPORT QString qrzNormalizeCall(const QString& call);
// The query string sent to QRZ: each name=value with every byte outside
// A-Z a-z 0-9 - . _ ~ percent-encoded from UTF-8, so "+" is %2B and an
// existing "%41" goes out as %2541.
NEREUS_CORE_EXPORT QByteArray qrzEncodeQuery(
    const QList<std::pair<QString, QString>>& fields);
// What the operator sees when a request to QRZ fails. Fixed words built
// from the error code and HTTP status only, never from the request URL,
// which carries the password.
NEREUS_CORE_EXPORT QString qrzNetworkErrorText(QNetworkReply::NetworkError error, int httpStatus);

class NEREUS_CORE_EXPORT QrzClient : public QObject {
    Q_OBJECT
public:
    explicit QrzClient(QObject* parent = nullptr);

    void setCredentials(const QString& username, const QString& password);
    // Puts back a session key from an earlier run. The username must already
    // be set. Lookups use the key and do not send the password.
    void restoreSession(const QString& sessionKey);
    QString username() const { return m_username; }
    QString sessionKey() const { return m_sessionKey; }
    bool hasCredentials() const;
    // A username and a session key, with or without a password.
    bool hasSession() const;

    // Starts a session and stops. A later lookup reuses the key.
    void signIn();
    // Looks the call up. Logs in first when there is no session key, and
    // once more if QRZ drops the key during the lookup.
    // A call found earlier in this run is answered from memory, with no
    // request to QRZ.
    void lookup(const QString& callsign);
    // Forgets the records found so far. Sign-out calls it; a new username
    // does it too.
    void clearCache() { m_cache.clear(); }
    // Looks the call up for the rotor, without a signal: the panel's own
    // lookup keeps running and the panel shows nothing new. Shares the
    // session key and the cache. done(true, record) when found; done(false,
    // {}) when not found, on any failure, with no username and password,
    // or when the username or password changed meanwhile. A cached call is
    // answered before this returns.
    using RecordHandler = std::function<void(bool found, const QrzRecord& record)>;
    void lookupQuietly(const QString& callsign, RecordHandler done);

    // Replaces the HTTPS port. deliver(body, error) is called with the
    // reply body, or with an empty body and the reason it did not arrive.
    using ReplyHandler = std::function<void(const QByteArray& body, const QString& error)>;
    using Transport = std::function<void(const QUrl& url, const ReplyHandler& deliver)>;
    void setTransport(Transport transport) { m_transport = std::move(transport); }
    void setTransportForTest(Transport transport) { setTransport(std::move(transport)); }
    // Points the real network path at another server, such as a local
    // one in a test. The default is https://xmldata.qrz.com/xml/current/.
    void setEndpointForTest(const QUrl& endpoint) { m_endpoint = endpoint; }

signals:
    void signedIn();
    void signInFailed(QString error);
    // The saved key was rejected and there is no password to sign in again.
    void sessionExpired();
    void lookupReady(NereusSDR::QrzRecord record, QString notice);
    void lookupFailed(QString error);

private:
    void startLogin(int generation);
    QUrl loginUrl() const;
    QUrl lookupUrl(const QString& call) const;
    void quietLogin(const QString& call, int credentialEpoch, bool retried, RecordHandler done);
    void quietLookup(const QString& call, int credentialEpoch, bool retried, RecordHandler done);
    void startLookup(int generation);
    QUrl requestUrl(const QList<std::pair<QString, QString>>& fields) const;
    void request(const QUrl& url, const std::function<void(const QrzReply&, const QString&)>& done);
    void handleLogin(int generation, const QrzReply& reply, const QString& transportError);
    void handleLookup(int generation, const QrzReply& reply, const QString& transportError);

    QString m_username;
    QString m_password;
    QString m_sessionKey;
    QString m_call;
    bool m_retried = false;
    bool m_signInOnly = false;
    int m_generation = 0;
    // Changes with the username or password; a quiet lookup started under
    // other credentials gives up.
    int m_credentialEpoch = 0;
    struct CachedLookup {
        QrzRecord record;
        QString notice;
    };
    // Found records only, keyed on qrzNormalizeCall; never "not found" or
    // an error.
    QHash<QString, CachedLookup> m_cache;
    Transport m_transport;
    QUrl m_endpoint{QStringLiteral("https://xmldata.qrz.com/xml/current/")};
    QNetworkAccessManager* m_network = nullptr;
};

} // namespace NereusSDR

Q_DECLARE_METATYPE(NereusSDR::QrzRecord)
