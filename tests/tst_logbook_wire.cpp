// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the station logbook's messages.
#include "core/LogbookStore.h"
#include "core/logbook/EqslLog.h"
#include "core/logbook/LogbookWire.h"
#include "core/logbook/LotwLog.h"
#include "core/logbook/QrzLogbook.h"
#include "core/logbook/ServiceQueue.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;

namespace {

QJsonObject parsed(const QString& text) { return QJsonDocument::fromJson(text.toUtf8()).object(); }
QString written(const QJsonObject& json) { return QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)); }

QJsonObject contact(const QUuid& uid, const QString& action, qint64 base, const QJsonObject& fields)
{
    return {{"uid", uid.toString(QUuid::WithoutBraces)}, {"action", action}, {"base", base}, {"fields", fields}};
}
QJsonObject newContact(int number, const QString& comment = {})
{
    const QDateTime at = QDateTime(QDate(2020, 1, 1), QTime(0, 0), QTimeZone::utc()).addSecs(number * 3600LL);
    QJsonObject fields{{"CALL", QStringLiteral("K%1ABC").arg(number)}, {"QSO_DATE", at.toString("yyyyMMdd")},
                       {"TIME_ON", at.toString("HHmmss")}, {"BAND", "20m"}, {"MODE", "SSB"}};
    if (!comment.isEmpty()) { fields.insert("COMMENT", comment); }
    return contact(QUuid::createUuid(), "add", 0, fields);
}
QJsonObject change(const QJsonArray& contacts)
{
    return {{"op", QUuid::createUuid().toString(QUuid::WithoutBraces)}, {"contacts", contacts}};
}
QJsonObject exchange(const QString& book, qint64 after, const QJsonArray& changes = {})
{
    return {{"v", 2}, {"type", "exchange"}, {"book", book}, {"after", after}, {"changes", changes}};
}
QJsonObject ask(LogbookStore& store, const QJsonObject& request)
{
    return parsed(LogbookWire::answer(store, written(request), {{QStringLiteral("Bench phone"), QStringLiteral("a")}, {}, {}}).text);
}

// Whether `got` is what `wanted` says, with its $ words.
bool same(const QJsonValue& got, const QJsonValue& wanted, const QString& book)
{
    if (wanted == "$any") { return true; }
    if (wanted == "$book") { return got == book; }
    if (wanted == "$text") { return !got.toString().isEmpty(); }
    if (wanted == "$now") {
        const QDateTime at = QDateTime::fromString(got.toString(), Qt::ISODate);
        return at.isValid() && at <= QDateTime::currentDateTimeUtc();
    }
    if (wanted == "$at") {
        return got.toString().endsWith('Z') && QDateTime::fromString(got.toString(), Qt::ISODate).isValid();
    }
    if (wanted.isObject()) {
        const QJsonObject a = got.toObject(), b = wanted.toObject();
        if (a.keys() != b.keys()) { return false; }
        for (const QString& key : b.keys()) {
            if (!same(a.value(key), b.value(key), book)) { return false; }
        }
        return got.isObject();
    }
    if (wanted.isArray()) {
        const QJsonArray a = got.toArray(), b = wanted.toArray();
        for (int i = 0; i < b.size(); ++i) {
            if (!same(a.at(i), b.at(i), book)) { return false; }
        }
        return got.isArray() && a.size() == b.size();
    }
    return got == wanted;
}

} // namespace

class TestLogbookWire : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_store = std::make_unique<LogbookStore>();
        QVERIFY(m_store->open(m_dir->filePath("station-logbook.sqlite")));
        m_book = m_store->book();
        QVERIFY(!m_book.isEmpty());
    }

    void theConversationInTheFixture()
    {
        QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/wire-cases.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject fixture = QJsonDocument::fromJson(file.readAll()).object();
        const QJsonArray cases = fixture.value("cases").toArray();
        QVERIFY(!cases.isEmpty());
        for (const QJsonValue& item : cases) {
            const QString request = written(item["request"].toObject()).replace("$book", m_book);
            const LogbookWire::Answer answer =
                LogbookWire::answer(*m_store, request, {{fixture.value("device").toString(),
                                                          item["deviceId"].toString(fixture.value("deviceId").toString())}, {}, {}});
            QVERIFY2(!answer.text.contains("invented-"), "a device's id was sent");
            QVERIFY2(same(parsed(answer.text), item["reply"], m_book),
                     qPrintable(item["name"].toString() + ": " + answer.text));
            // It is another log to every device once one was further on than it.
            QCOMPARE(m_store->book() != m_book, item["name"].toString() == "ahead of this log");
            m_book = m_store->book();
        }
    }

    void anotherTypeIsForTheService()
    {
        for (const char* const type : {"lookup", "answer", "service", "backup", "spot"}) {
            const QJsonObject request{{"v", 2}, {"type", type}, {"action", "list"}};
            const LogbookWire::Answer answer = LogbookWire::answer(*m_store, written(request), {});
            QVERIFY(answer.text.isEmpty());
            QCOMPARE(answer.forService, request);
        }
        const QJsonObject request{{"v", 2}, {"type", "backup"}};
        QCOMPARE(parsed(LogbookWire::serviceReply(request, {{"ok", true}, {"backups", QJsonArray()}})),
                 QJsonObject({{"v", 2}, {"type", "backup"}, {"ok", true}, {"backups", QJsonArray()}}));
        QCOMPARE(parsed(LogbookWire::serviceReply(request, {{"ok", false}, {"unknown", true}, {"reason", "No."}})),
                 QJsonObject({{"v", 2}, {"error", "No."}}));
    }

    void tooMuchAtOnceChangesNothing()
    {
        QJsonArray contacts;
        for (int i = 0; i < 65; ++i) { contacts.append(newContact(i)); }
        // Alone, such a change is refused by itself, and does not hold up what
        // is behind it.
        QJsonObject reply = ask(*m_store, exchange(m_book, 0, {change(contacts)}));
        QCOMPARE(reply.value("results")[0]["status"].toString(), "refused");
        // Divided over two changes, they are still 65.
        const QJsonObject last = contacts.takeAt(64).toObject();
        QVERIFY(ask(*m_store, exchange(m_book, 0, {change(contacts), change({last})})).contains("error"));
        const QString long_(100 * 1024, 'x');
        QVERIFY(ask(*m_store, exchange(m_book, 0, {change({newContact(1, long_)}), change({newContact(2, long_)})})).value("tooLarge").toBool());
        reply = ask(*m_store, exchange(m_book, 0, {change({newContact(1, long_), newContact(2, long_)})}));
        QCOMPARE(reply.value("results")[0]["status"].toString(), "refused");
        // One contact that is written longer than it is, and one that no log takes.
        const QJsonObject quotes = change({newContact(2000, QString(120 * 1024, u'"'))});
        QCOMPARE(ask(*m_store, exchange(m_book, 0, {change({newContact(1, QString(200 * 1024, 'x'))})}))
                     .value("results")[0]["status"].toString(), "refused");
        // A long request is refused whatever is in it.
        QVERIFY(ask(*m_store, {{"v", 2}, {"type", "snapshot"}, {"after", 0}, {"pad", QString(256 * 1024, 'x')}}).contains("error"));
        QCOMPARE(m_store->headSeq(), 0);
        QCOMPARE(ask(*m_store, exchange(m_book, 0, {change(contacts)})).value("results")[0]["status"].toString(), "applied");
        QCOMPARE(m_store->headSeq(), 64);
        reply = ask(*m_store, exchange(m_book, 64, {quotes}));
        QCOMPARE(reply.value("results")[0]["status"].toString(), "applied");
        QCOMPARE(reply.value("changes").toArray().size(), 1);
        // A long title is cut, and never in the middle of a character.
        QJsonObject titled = change({newContact(3000)});
        titled.insert("title", QString(199, 'x') + QStringLiteral("\U0001F4FB and more"));
        reply = ask(*m_store, exchange(m_book, 65, {titled}));
        QCOMPARE(reply.value("changes")[0]["title"].toString(), QString(199, 'x'));
        for (const char* const text : {"", "[]", "{", "null", R"({"v":2,"type":"exchange","book":3,"after":0,"changes":[]})",
                                       R"({"v":2,"type":"exchange","book":"","after":-1,"changes":[]})"}) {
            QVERIFY2(parsed(LogbookWire::answer(*m_store, QString::fromLatin1(text), {}).text).contains("error"), text);
        }
    }

    void aReplyAlwaysHoldsAChangeAndSaysWhenOthersRemain()
    {
        const QString long_(130 * 1024, 'x');
        for (int i = 0; i < 3; ++i) { ask(*m_store, exchange(m_book, 0, {change({newContact(i, long_)})})); }
        qint64 after = 0;
        for (int i = 0; i < 3; ++i) {
            const QJsonObject reply = ask(*m_store, exchange(m_book, after));
            QCOMPARE(reply.value("changes").toArray().size(), 1);
            QCOMPARE(reply.value("more").toBool(), i < 2);
            QCOMPARE(reply.value("head").toInteger(), 3);
            after = reply.value("changes")[0]["seq"].toInteger();
        }
        QJsonArray contacts;
        for (int i = 10; i < 74; ++i) { contacts.append(newContact(i)); }
        ask(*m_store, exchange(m_book, 3, {change(contacts)}));
        ask(*m_store, exchange(m_book, 3, {change({newContact(80)})}));
        QJsonObject reply = ask(*m_store, exchange(m_book, 3));
        QCOMPARE(reply.value("changes").toArray().size(), 64);
        QVERIFY(reply.value("more").toBool());
        reply = ask(*m_store, exchange(m_book, 67));
        QCOMPARE(reply.value("changes").toArray().size(), 1);
        QVERIFY(!reply.value("more").toBool());
    }

    // The log changes after every page. What the device then holds is the log.
    void aCopyMadeWhileContactsChangeIsExact()
    {
        QList<QUuid> uids;
        for (int batch = 0; batch < 4; ++batch) {
            QJsonArray contacts;
            for (int i = 0; i < 50; ++i) {
                contacts.append(newContact(batch * 50 + i, i == 7 ? QStringLiteral("Łódź, 見本町") : QString()));
                uids.append(QUuid(contacts.last()["uid"].toString()));
            }
            ask(*m_store, exchange(m_book, 0, {change(contacts)}));
        }
        struct Held {
            qint64 rev{0};
            bool deleted{false};
            QMap<QString, QString> fields;
            // The lists, as GCC does not link a comparison of two QMaps here.
            bool operator==(const Held& other) const
            {
                return rev == other.rev && deleted == other.deleted && fields.keys() == other.fields.keys()
                    && fields.values() == other.fields.values();
            }
        };
        QMap<QUuid, Held> device;
        qint64 head = -1;
        int page = 0;
        for (qint64 next = 0; page == 0 || next > 0; ++page) {
            const QJsonObject reply = ask(*m_store, {{"v", 2}, {"type", "snapshot"}, {"after", next}});
            const QJsonArray rows = reply.value("rows").toArray();
            QVERIFY(!rows.isEmpty());
            if (head < 0) { head = reply.value("head").toInteger(); }
            for (const QJsonValue& row : rows) {
                device.insert(QUuid(row["uid"].toString()),
                              {row["rev"].toInteger(), !row["deleted"].toString().isEmpty(),
                               LogbookStore::fieldsIn(row["adif"].toString().toUtf8())});
            }
            next = reply.value("next").toInteger();
            // One already copied, one still to come, one deleted, one new.
            const QJsonObject made = ask(*m_store, exchange(m_book, 0, {
                change({contact(uids.at(page), "edit", 1, {{"NAME", QStringLiteral("Ann %1").arg(page)}, {"MODE", "CW"}})}),
                change({contact(uids.at(199 - page), "edit", 1, {{"NAME", "Bo"}})}),
                change({contact(uids.at(100 + page), "delete", 1, {})}), change({newContact(1000 + page)})}));
            for (const QJsonValue& result : made.value("results").toArray()) { QCOMPARE(result["status"].toString(), "applied"); }
        }
        QVERIFY(page >= 4);
        for (bool more = true; more;) {
            const QJsonObject reply = ask(*m_store, exchange(m_book, head));
            more = reply.value("more").toBool();
            for (const QJsonValue& row : reply.value("changes").toArray()) {
                head = row["seq"].toInteger();
                Held& held = device[QUuid(row["uid"].toString())];
                if (row["rev"].toInteger() <= held.rev) { continue; }
                held.rev = row["rev"].toInteger();
                const QString action = row["action"].toString();
                held.deleted = action == "delete" || (held.deleted && action != "restore");
                const QJsonObject fields = row["fields"].toObject();
                for (const QString& name : fields.keys()) {
                    const QString value = fields.value(name)[1].toString();
                    if (value.isEmpty()) { held.fields.remove(name); } else { held.fields.insert(name, value); }
                }
            }
        }
        QMap<QUuid, Held> core;
        for (const LogbookStore::CopyRow& row : m_store->rowsToCopy(0, 1000)) {
            core.insert(row.uid, {row.rev, row.deletedAt.isValid(), LogbookStore::fieldsIn(row.adif)});
        }
        QCOMPARE(core.size(), 200 + page);
        QCOMPARE(device.keys(), core.keys());
        for (auto it = core.cbegin(); it != core.cend(); ++it) {
            QVERIFY2(device.value(it.key()) == it.value(), qPrintable(it.key().toString()));
        }
    }

    // Only contacts the operator logs go to a service.
    void anImportQueuesNothing()
    {
        const LogbookWire::Asker asker{{QStringLiteral("Bench phone"), QStringLiteral("a")}, QStringLiteral("somewhere"), {}};
        QJsonObject imported = change({newContact(1)});
        imported.insert("source", "import");
        LogbookWire::answer(*m_store, written(exchange(m_book, 0, {imported})), asker);
        QCOMPARE(m_store->counts("somewhere").contacts, 1);
        QCOMPARE(m_store->counts("somewhere").waiting, 0);
        LogbookWire::answer(*m_store, written(exchange(m_book, 0, {change({newContact(2)})})), asker);
        QCOMPARE(m_store->counts("somewhere").waiting, 1);

        // Until the operator chooses to send it.
        const QString uid = imported["contacts"][0]["uid"].toString();
        const QString unknown = QUuid::createUuid().toString(QUuid::WithoutBraces);
        for (int again = 0; again < 2; ++again) {
            const LogbookWire::Answer sent = LogbookWire::answer(
                *m_store, written({{"v", 2}, {"type", "send"}, {"uids", QJsonArray{uid, unknown}}}), asker);
            QVERIFY(sent.changed);
            const QJsonObject reply = parsed(sent.text);
            QVERIFY(reply.value("ok").toBool());
            QCOMPARE(reply.value("waiting").toInt(), 1);
            QCOMPARE(reply.value("missing").toInt(), 1);
            QCOMPARE(m_store->counts("somewhere").waiting, 2);
        }
        const QJsonObject history = ask(*m_store, {{"v", 2}, {"type", "history"}, {"uid", uid}});
        QCOMPARE(history.value("changes").toArray().size(), 1);
        QCOMPARE(history.value("changes")[0]["source"].toString(), "import");
    }

    // To every service that is on, and to no other.
    void whatIsSentGoesToEveryServiceThatIsOn()
    {
        const LogbookWire::Asker wavelog{{QStringLiteral("Bench phone"), QStringLiteral("a")}, QStringLiteral("somewhere"), {}};
        const LogbookWire::Asker none{{QStringLiteral("Bench phone"), QStringLiteral("a")}, {}, {}};
        const auto send = [this](const QJsonObject& more, const LogbookWire::Asker& asker) {
            QJsonObject request{{"v", 2}, {"type", "send"}};
            for (auto it = more.begin(); it != more.end(); ++it) { request.insert(it.key(), it.value()); }
            return parsed(LogbookWire::answer(*m_store, written(request), asker).text);
        };
        const auto queued = [this](const QString& service, const char* destination) {
            return ServiceQueue(*m_store, service, QString::fromLatin1(destination)).look(QDateTime::currentDateTimeUtc())->status.waiting;
        };
        QJsonObject imported = change({newContact(1)});
        imported.insert("source", "import");
        LogbookWire::answer(*m_store, written(exchange(m_book, 0, {imported})), wavelog);
        const QJsonArray uids{imported["contacts"][0]["uid"]};
        QCOMPARE(send({{"names", true}}, none)["services"].toArray(), QJsonArray());
        QCOMPARE(send({{"names", true}}, wavelog)["services"].toArray(), QJsonArray{"wavelog"});
        QVERIFY(!send({{"uids", uids}}, none)["ok"].toBool(true));

        const QDateTime today = QDateTime::currentDateTimeUtc();
        QVERIFY(EqslLog(*m_store).turnOn(today, false) && LotwLog(*m_store).turnOn(today, false));
        QCOMPARE(send({{"names", true}}, none)["services"].toArray(), (QJsonArray{"eqsl", "lotw"}));
        QJsonObject sent = send({{"uids", uids}}, none);
        QVERIFY(sent["ok"].toBool());
        QCOMPARE(sent["services"].toArray(), (QJsonArray{"eqsl", "lotw"}));
        QCOMPARE(sent["waiting"].toInt(), 1);
        QCOMPARE(queued("eqsl", EqslLog::kDestination), 1);
        QCOMPARE(queued("lotw", LotwLog::kDestination), 1);
        QCOMPARE(queued("qrzLogbook", QrzLogbook::kDestination), 0);
        QCOMPARE(m_store->counts("somewhere").waiting, 0);
        // Once more is not twice, and what a service has does not go again.
        QVERIFY(LotwLog(*m_store).sent({{QUuid(uids[0].toString()), 0, {}}}, today));
        sent = send({{"uids", uids}}, wavelog);
        QCOMPARE(sent["services"].toArray(), (QJsonArray{"wavelog", "eqsl", "lotw"}));
        QCOMPARE(sent["waiting"].toInt(), 1);
        QCOMPARE(queued("eqsl", EqslLog::kDestination), 1);
        QCOMPARE(m_store->counts("somewhere").waiting, 1);
    }

    void aChangeThatWasNotSavedStopsTheOnesAfterIt()
    {
        const QString name = QUuid::createUuid().toString();
        {
            QSqlDatabase other = QSqlDatabase::addDatabase("QSQLITE", name);
            other.setDatabaseName(m_dir->filePath("station-logbook.sqlite"));
            QVERIFY(other.open());
            QVERIFY(QSqlQuery(other).exec("BEGIN IMMEDIATE"));
            const QJsonObject request = exchange(m_book, 0, {change({newContact(1)}), change({newContact(2)})});
            QJsonObject reply = ask(*m_store, request);
            QCOMPARE(reply.value("results").toArray().size(), 2);
            for (const QJsonValue& result : reply.value("results").toArray()) {
                QCOMPARE(result["status"].toString(), "failed");
                QVERIFY(!result["reason"].toString().isEmpty());
            }
            QVERIFY(QSqlQuery(other).exec("ROLLBACK"));
            reply = ask(*m_store, request);
            QCOMPARE(reply.value("results")[1]["status"].toString(), "applied");
            QCOMPARE(reply.value("head").toInteger(), 2);
        }
        QSqlDatabase::removeDatabase(name);
    }

    // A log that could not be upgraded cannot keep the identity a device sent.
    void aLogThatWasNotUpgradedTakesNothing()
    {
        const QString path = m_dir->filePath("older.sqlite");
        const QString name = QUuid::createUuid().toString();
        {
            QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", name);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery query(db);
            QVERIFY(query.exec("CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                               "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)"));
            QVERIFY(query.exec("PRAGMA user_version=1"));
        }
        QSqlDatabase::removeDatabase(name);
        LogbookStore::setUpgradeFaultForTest([](int) { return true; });
        LogbookStore older;
        QVERIFY(older.open(path));
        LogbookStore::setUpgradeFaultForTest({});
        QVERIFY(older.readAndAddOnly());
        for (const QJsonObject& request : {exchange(m_book, 0, {change({newContact(1)})}), exchange({}, 0),
                                           QJsonObject{{"v", 2}, {"type", "snapshot"}, {"after", 0}}}) {
            const QJsonObject reply = ask(older, request);
            QCOMPARE(reply.keys(), QStringList({"error", "v"}));
            QCOMPARE(reply.value("error").toString(), older.upgradeNotice());
        }
        QCOMPARE(older.counts({}).contacts, 0);
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<LogbookStore> m_store;
    QString m_book;
};

QTEST_GUILESS_MAIN(TestLogbookWire)
#include "tst_logbook_wire.moc"
