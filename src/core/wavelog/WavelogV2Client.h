// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original client for Wavelog's version 2 interface.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceHttp.h"
#include "core/logbook/ServiceQueue.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <optional>

namespace NereusSDR {

// The fields of a contact that Wavelog can change, by Wavelog's names, each
// spelled one way: frequencies in hertz, times as "2026-01-31 14:05:09", dates
// as "2026-01-31". Everything else is neither compared nor sent as a change.
namespace WavelogFields {
using Values = QMap<QString, QString>;
// From a record of the log. Fields without a value are left out.
NEREUS_CORE_EXPORT Values ofRecord(const QByteArray& adif);
// From a contact as Wavelog reports it.
NEREUS_CORE_EXPORT Values ofWavelog(const QJsonObject& contact);
// Whether both mean the same to Wavelog. Times are compared to the minute when
// either has no seconds.
NEREUS_CORE_EXPORT bool same(const QString& field, const QString& a, const QString& b);
// Every field that differs, with the value in `now`.
NEREUS_CORE_EXPORT Values differences(const Values& before, const Values& now);
// The record with values that are too long for Wavelog cut, and without words
// where it has a number.
NEREUS_CORE_EXPORT QByteArray fitted(const QByteArray& adif);
// A new contact with all its fields, as POST takes it.
// With only as much of each value as Wavelog can keep.
NEREUS_CORE_EXPORT QJsonObject toAdd(const QByteArray& adif);
// `fields` as PATCH takes them. `whole` is the contact as Wavelog will have it
// then, because some can only be changed together. Without what Wavelog cannot
// take, which may leave nothing.
NEREUS_CORE_EXPORT QJsonObject toChange(const Values& fields, const Values& whole);
// Whether PATCH can say when `whole` starts and ends. If not, the times must not
// go: Wavelog would put the end on another day.
NEREUS_CORE_EXPORT bool takesTimes(const Values& whole);
// A name from Wavelog as one line, without control characters.
NEREUS_CORE_EXPORT QString plainLine(QString text);

} // namespace WavelogFields

// What Wavelog says in HTML, as plain text.
QString wavelogWords(const QString& html);

// Requests to Wavelog's version 2 interface, which came with 3.1.0. Names,
// limits and answers are those of Wavelog 3.2.6, application/libraries/api_v2.
// It never writes to a station location. Answers come as with ServiceHttp.
class NEREUS_CORE_EXPORT WavelogV2Client {
public:
    // Token_resource.php and scope_labels() of the others.
    static constexpr auto kReadContacts = "qso:read";
    static constexpr auto kWriteContacts = "qso:write";
    static constexpr auto kDeleteContacts = "qso:delete";
    static constexpr auto kReadStations = "station:read";
    static constexpr auto kWriteRadio = "radio:write";
    static constexpr int kMostPerPage = 5000; // Qso_resource.php, index().
    static constexpr int kPerReading = 1000;  // Smaller, so that no page holds anything up here.
    static QStringList neededPermissions();
    // A permission as Wavelog shows it when a key is made.
    static QString permissionName(const QString& scope);
    // Api_v2_model.php, TOKEN_PREFIX. Every other key is one of version 1.
    static bool isVersion2Key(const QString& key) { return key.startsWith(QLatin1StringView("wl2_")); }

    struct Answer {
        bool ok{false};
        ServiceProblem problem{ServiceProblem::None}; // When it says something about the key, the server or the network.
        QString missing;    // The permission that KeyLacksPermission is about, as in kReadContacts.
        bool notThere{false};  // There is no such contact.
        bool refused{false};   // Wavelog will not take this contact or change, for the reason in `words`.
        bool duplicate{false}; // Because it has this contact already, maybe.
        // Wavelog said no before it did anything. When false and not ok, what
        // was asked may have been done.
        bool untouched{false};
        bool fault{false};     // Wavelog failed inside. With the same contact it may do so every time.
        QString words;      // Plain text, from Wavelog.
        int retryAfterSec{0};
        QJsonValue data;
        QJsonObject meta;   // page, per_page, count, total, total_pages, has_more
    };
    using Done = std::function<void(const Answer&)>;

    // `context` as in ServiceHttp::send.
    explicit WavelogV2Client(QObject* context, int timeoutMs = ServiceHttp::kTimeoutMs);
    // `radioUrl` as WavelogSync::endpointOf gives it.
    void use(const QUrl& radioUrl, const QString& key, const QString& radioName = {});
    void cancel() { m_http.cancel(); }

    void token(Done done);    // {user_id, scopes, ...}
    void stations(Done done); // [{id, name, callsign, ...}]
    // Contacts with a number above `sinceId`, the newest first.
    void list(qint64 sinceId, int page, Done done);
    // Those with this call at this station location within a day of `at`.
    void find(int station, const QString& call, const QDate& at, Done done);
    void one(qint64 id, Done done);
    void add(const QByteArray& adif, int station, Done done);
    void change(qint64 id, const QJsonObject& fields, Done done);
    void remove(qint64 id, Done done);
    void sendRadio(qint64 hz, const QString& mode, Done done);
    // Whether this Wavelog has no version 2. No key is sent. Nothing when it
    // cannot be told.
    void isTooOld(std::function<void(std::optional<bool>)> done);

private:
    QUrl urlOf(const QString& path, const QList<std::pair<QString, QString>>& query = {}) const;
    void ask(const QByteArray& verb, const QUrl& url, const QJsonObject& body, Done done);
    Answer read(const QByteArray& verb, const ServiceReply& reply) const;
    QObject* const m_context;
    ServiceHttp m_http;
    QUrl m_radioUrl;
    QString m_key;
    QString m_radioName;
};

} // namespace NereusSDR
