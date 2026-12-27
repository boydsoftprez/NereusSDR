// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original stand-in for a Wavelog server.
#pragma once
#include "FakeHttpService.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QStringList>

#include <functional>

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
    bool listsForOldKeys{true};   // Its locations.
    QMap<int, int> stations{{3, 1}, {7, 1}, {9, 2}}; // Whose each location is.
    QMap<int, QJsonObject> contacts; // As GET reports them.

    // 3.0 has no version 2 at all. `corrections` false is one that has it but
    // cannot change or delete contacts.
    bool version2{true};
    bool corrections{true};
    // More of what GET reports of a station location, by its number.
    QMap<int, QJsonObject> places;
    int mostPerPage{5000};
    // Spoils one page of a reading of the log, or changes something while it is
    // read. Returns false when that page is to fail.
    std::function<bool(int page, QJsonArray& rows, QJsonObject& meta)> spoil;
    // Does as many of the next requests with this verb as it is told to,
    // without a word about it.
    QByteArray loseVerb;
    int lose{0};
    // The database of Wavelog's own container refuses what does not fit, and the
    // whole request ends with a fault. When false it cuts it without a word.
    bool strict{true};
    QString faultyCall; // Has a fault with this one whatever it is sent.
    int busy{0}; // Refuses as many of the next requests with a 429 of 1 second.

    QString address() const { return m_http.address(QStringLiteral("/log")); }
    using Request = FakeHttpService::Request;
    const QList<Request>& requests() const { return m_http.requests; }
    // The bodies of all requests with this verb whose path ends in `path`, or
    // has it before the number.
    QList<QJsonObject> bodies(const QByteArray& verb, const QByteArray& path) const;
    int count(const QByteArray& verb, const QByteArray& path) const { return int(bodies(verb, path).size()); }
    // As somebody at Wavelog's own screen. Fields that are not given are empty.
    int put(const QJsonObject& contact, int station = 3);
    // The same contact under a number that was never used, as after it was
    // deleted and entered or imported again.
    int renumber(int id);
    // `contact` under `id`, whoever had that number before.
    void reuse(int id, QJsonObject contact);
    QDate today{2026, 12, 22}; // What a card status without a date is stamped with.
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
