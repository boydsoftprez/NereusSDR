// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original stand-in for a Wavelog server.
#pragma once
#include "FakeHttpService.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QStringList>

namespace NereusSDR::Test {

// A Wavelog on this computer that keeps contacts and answers by the rules of
// Wavelog 3.2.6: application/controllers/Api_v2.php and
// application/libraries/api_v2 for version 2, and as much of version 1 as is
// used. The facts were read there, and none of its code is here.
class FakeWavelogServer : public QObject {
public:
    explicit FakeWavelogServer(QObject* parent = nullptr);

    struct Key {
        int user{1};
        QStringList scopes{"qso:read", "qso:write", "qso:delete", "station:read", "radio:write"};
    };
    QMap<QString, Key> keys;      // Version 2, by token.
    QStringList oldKeys;          // Version 1.
    QMap<int, int> stations{{3, 1}, {7, 1}, {9, 2}}; // Whose each location is.
    QMap<int, QJsonObject> contacts; // As GET reports them.

    // 3.0 has no version 2 at all. `corrections` false is one that has it but
    // cannot change or delete contacts.
    bool version2{true};
    bool corrections{true};
    // How near the same station counts as a duplicate. Wavelog 3.2.6 compares
    // the minute in Logbook_model.php, import(), and 15 minutes in
    // import_check(), which its other importers use.
    int duplicateSec{15 * 60};
    // Does as many of the next requests with this verb as it is told to,
    // without a word about it.
    QByteArray loseVerb;
    int lose{0};
    int busy{0}; // Refuses as many of the next requests with a 429 of 1 second.

    QString address() const { return m_http.address(QStringLiteral("/log")); }
    using Request = FakeHttpService::Request;
    const QList<Request>& requests() const { return m_http.requests; }
    // The bodies of all requests with this verb whose path ends in `path`, or
    // has it before the number.
    QList<QJsonObject> bodies(const QByteArray& verb, const QByteArray& path) const;
    int count(const QByteArray& verb, const QByteArray& path) const { return int(bodies(verb, path).size()); }
    // As somebody at Wavelog's own screen.
    int put(const QJsonObject& contact, int station = 3);
    // Anything that no client of ours may ever do.
    QStringList wrongs;

private:
    QByteArray answer(const Request& request);
    QByteArray version1(const Request& request, const QString& path);
    QByteArray contact(const Request& request, const Key& key, int id, const QJsonObject& body);
    QByteArray list(const Request& request, const Key& key);
    QByteArray add(const Key& key, const QJsonObject& body);
    QByteArray change(int id, const QJsonObject& body);
    FakeHttpService m_http;
    int m_last{100};
};

} // namespace NereusSDR::Test
