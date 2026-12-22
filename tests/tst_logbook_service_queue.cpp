// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests for sending contacts to services.
#include "core/LogbookStore.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/ServiceQueue.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"
#include "fakes/FakeHttpService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeHttpService;

namespace {

const QString kPlace = QStringLiteral("https://log.example/index.php/api/qso#4");
const QByteArray kTaken = R"({"status":"created","adif_errors":0})";

LogEntry entryOf(const QString& call)
{
    LogEntry entry;
    entry.call = call;
    entry.timeOn = QDateTime(QDate(2026, 12, 22), QTime(1, 2, 3), QTimeZone::utc());
    entry.band = "20m";
    entry.mode = "SSB";
    return entry;
}

QVariant one(const QString& path, const QString& sql, bool write = false)
{
    const QString name = QUuid::createUuid().toString();
    QVariant out;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", name);
        db.setDatabaseName(path);
        QSqlQuery query(db);
        if (!db.open() || !query.exec(sql)) { qFatal("%s", qPrintable(sql)); }
        if (!write && query.next()) { out = query.value(0); }
    }
    QSqlDatabase::removeDatabase(name);
    return out;
}

} // namespace

class TestLogbookServiceQueue : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_path = m_dir->filePath("station-logbook.sqlite");
        m_now = QDateTime(QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc());
    }

    // Every row of section 10 of the design.
    void words_data()
    {
        QTest::addColumn<QString>("service");
        QTest::addColumn<int>("problem");
        QTest::addColumn<QStringList>("says");
        QTest::addColumn<bool>("held");
        using P = ServiceProblem;
        const auto row = [](const char* name, const char* service, P problem, const QStringList& says, bool held = true) {
            QTest::newRow(name) << QString(service) << int(problem) << says << held;
        };
        row("Wavelog refuses the key", "wavelog", P::KeyRefused, {"Wavelog refused the key", "make a new key", "API Keys"});
        row("Wavelog does not answer", "wavelog", P::NoAnswer, {"Wavelog does not answer", "keeps trying", "Check the address"});
        row("the key lacks a permission", "wavelog", P::KeyLacksPermission,
            {"lacks a permission", "read contacts", "delete contacts", "station locations", "radios", "New contacts still go"});
        row("Wavelog is too old", "wavelog", P::TooOld, {"older than 3.1.0", "Update", "New contacts still go"});
        row("QRZ password refused", "qrz", P::PasswordRefused, {"QRZ refused the password", "Sign in again", "Logging continues"});
        row("QRZ subscription ended", "qrz", P::SubscriptionEnded, {"subscription has ended", "photo", "Logging continues"});
        row("LoTW certificate expired", "lotw", P::CertificateExpired, {"LoTW certificate has expired", "Renew it in TQSL"});
        row("TQSL is missing", "lotw", P::ProgramMissing, {"TQSL was not found", "ARRL", "choose where it is"});
        row("eQSL password refused", "eqsl", P::PasswordRefused, {"eQSL refused the password", "Enter it again"});
        row("WSJT-X is silent", "wsjtx", P::NotHeard, {"WSJT-X", "UDP server", "keeps its own log"}, false);
        row("DX cluster does not answer", "cluster", P::NoAnswer, {"DX cluster does not answer", "try another", "Logging is not affected"});
        row("the Core is unreachable", "core", P::NoAnswer, {"Core offline", "on this device"});
        row("storage is full", "wavelog", P::StorageFull, {"no room to save", "not logged"}, false);
        row("an answer of another kind", "wavelog", P::BadAnswer, {"Wavelog sent an answer", "Check the address"});
        row("QRZ logbook key refused", "qrzLogbook", P::KeyRefused, {"QRZ logbook refused the key"});
    }
    void words()
    {
        QFETCH(QString, service);
        QFETCH(int, problem);
        QFETCH(QStringList, says);
        QFETCH(bool, held);
        const auto text = [&](qint64 waiting) { return problemText(service, ServiceProblem(problem), waiting); };
        const QString place = service == "core" ? " on this device" : "";
        for (const QString& part : says) { QVERIFY2(text(2).contains(part), qPrintable(text(2))); }
        const QString lost = held ? " Nothing is lost." : "";
        QVERIFY2(text(1234).endsWith(" 1,234 contacts are waiting" + place + "." + lost), qPrintable(text(1234)));
        QVERIFY2(text(1).endsWith(" 1 contact is waiting" + place + "." + lost), qPrintable(text(1)));
        QVERIFY2(text(0).endsWith(" No contacts are waiting" + place + "."), qPrintable(text(0)));
        for (const QString& never : {QString("null"), QString("undefined"), QString("NaN"), QString(QChar(0x2014)), QString("%")}) {
            QVERIFY2(!text(2).contains(never), qPrintable(text(2)));
        }
        QCOMPARE(text(2).contains("Nothing is lost."), held);
    }
    void wordsForNoProblemAndANamedPermission()
    {
        QVERIFY(problemText("wavelog", ServiceProblem::None, 3).isEmpty());
        const QString named = problemText("wavelog", ServiceProblem::KeyLacksPermission, 0, "delete contacts");
        QVERIFY(named.contains("lacks a permission: delete contacts."));
        QVERIFY(!named.contains("read contacts"));
    }

    void waitsGrowAndSurviveARestart()
    {
        log({"K1ABC"});
        const QList<int> waits{30, 60, 120, 300, 900, 3600, 3600};
        for (int i = 0; i < waits.size(); ++i) {
            // A store of its own each time, as after a restart.
            LogbookStore store;
            QVERIFY(store.open(m_path));
            ServiceQueue queue(store, "wavelog", kPlace);
            const auto look = queue.look(m_now);
            QVERIFY(look && look->next);
            QCOMPARE(look->next->attempts, i);
            QCOMPARE(look->next->action, "add");
            QVERIFY(queue.failed(*look->next, ServiceProblem::NoAnswer, m_now));
            LogbookStore again;
            QVERIFY(again.open(m_path));
            ServiceQueue later(again, "wavelog", kPlace);
            const auto waiting = later.look(m_now.addSecs(waits.at(i) - 1));
            QVERIFY(waiting && !waiting->next);
            QCOMPARE(waiting->status.nextAttempt, m_now.addSecs(waits.at(i)));
            QCOMPARE(waiting->status.attempts, i + 1);
            QCOMPARE(waiting->status.problem, ServiceProblem::NoAnswer);
            QCOMPARE(waiting->status.waiting, 1);
            m_now = m_now.addSecs(waits.at(i));
        }
        LogbookStore store;
        QVERIFY(store.open(m_path));
        ServiceQueue queue(store, "wavelog", kPlace);
        auto look = queue.look(m_now);
        QVERIFY(look && look->next);
        // What the service asks for counts, whether it is less or more.
        for (const int asked : {5, 7200}) {
            QVERIFY(queue.failed(*look->next, ServiceProblem::NoAnswer, m_now, asked));
            QVERIFY(!queue.look(m_now.addSecs(asked - 1))->next);
            QVERIFY(queue.look(m_now.addSecs(asked))->next);
        }
        // A clock that was a year ahead does not stop it for a year.
        QVERIFY(queue.look(m_now.addYears(-1))->next);
        // Trying now, and success, start over.
        QVERIFY(queue.retry());
        look = queue.look(m_now);
        QVERIFY(look->next);
        QCOMPARE(look->status.attempts, 0);
        QVERIFY(queue.sent(*look->next, m_now));
        look = queue.look(m_now);
        QVERIFY(!look->next);
        QCOMPARE(look->status.waiting, 0);
        QCOMPARE(look->status.lastSuccess, m_now);
        QCOMPARE(look->status.problem, ServiceProblem::None);
    }

    void aRefusedContactLetsTheNextOneGo()
    {
        log({"K1ABC", "K2ABC", "K3ABC"});
        {
            LogbookStore store;
            QVERIFY(store.open(m_path));
            ServiceQueue queue(store, "wavelog", kPlace);
            const auto look = queue.look(m_now);
            QVERIFY(look->next->adif.contains("K1ABC"));
            QVERIFY(queue.refused(*look->next, "Invalid band"));
            const auto next = queue.look(m_now);
            QVERIFY(next->next && next->next->adif.contains("K2ABC"));
            QVERIFY(queue.refused(*next->next, "")); // Listed all the same.
        }
        LogbookStore store;
        QVERIFY(store.open(m_path));
        ServiceQueue queue(store, "wavelog", kPlace);
        auto look = queue.look(m_now);
        QVERIFY(look->next && look->next->adif.contains("K3ABC"));
        QCOMPARE(look->status.waiting, 3);
        QCOMPARE(look->status.refused, 2);
        const auto refusals = queue.refusals();
        QVERIFY(refusals && refusals->size() == 2);
        QCOMPARE(refusals->at(0).call, "K1ABC");
        QCOMPARE(refusals->at(0).reason, "Invalid band");
        QCOMPARE(refusals->at(0).attempts, 1);
        QVERIFY(!refusals->at(1).reason.isEmpty());
        // One that fails each time lets the others go first.
        QVERIFY(queue.retry());
        look = queue.look(m_now);
        QCOMPARE(look->status.refused, 0);
        QVERIFY(look->next->adif.contains("K3ABC")); // The only one not tried yet.
        // Another place has nothing to do with it.
        QCOMPARE(ServiceQueue(store, "wavelog", "https://two.example/api/qso#1").look(m_now)->status.waiting, 0);
        QCOMPARE(ServiceQueue(store, "eqsl", kPlace).look(m_now)->status.waiting, 0);
    }

    void aRefusedSignInPausesThatServiceOnly()
    {
        log({"K1ABC"});
        LogbookStore store;
        QVERIFY(store.open(m_path));
        ServiceQueue queue(store, "wavelog", kPlace);
        ServiceQueue other(store, "eqsl", kPlace);
        QVERIFY(other.failed({}, ServiceProblem::NoAnswer, m_now));
        QVERIFY(queue.failed(*queue.look(m_now)->next, ServiceProblem::KeyRefused, m_now, 5));
        for (const qint64 later : {0, 5, 3600, 86400 * 400}) { QVERIFY(!queue.look(m_now.addSecs(later))->next); }
        QVERIFY(queue.retry());
        QVERIFY(!queue.look(m_now)->next);
        QCOMPARE(queue.look(m_now)->status.problem, ServiceProblem::KeyRefused);
        QCOMPARE(other.look(m_now)->status.problem, ServiceProblem::NoAnswer);
        QVERIFY(other.signInReplaced());
        QCOMPARE(other.look(m_now)->status.problem, ServiceProblem::NoAnswer);
        QVERIFY(queue.signInReplaced());
        QVERIFY(queue.look(m_now)->next);
    }

    // What the first version left waiting is moved once and stays that way.
    void theOlderQueueIsMoved()
    {
        const QString other = "https://two.example/index.php/api/qso#9";
        log({"K1ABC", "K2ABC", "K3ABC"}, {});
        one(m_path, "CREATE TABLE wavelog_pending (destination TEXT NOT NULL, contact_id INTEGER NOT NULL "
                    "REFERENCES contacts(id), PRIMARY KEY(destination,contact_id))", true);
        for (const QString& row : {kPlace + "',1", kPlace + "',3", other + "',2"}) {
            one(m_path, "INSERT INTO wavelog_pending VALUES('" + row + ")", true);
        }
        // Moving either happens as a whole or not at all.
        one(m_path, "CREATE TRIGGER fault BEFORE INSERT ON service_queue WHEN (SELECT count(*) FROM service_queue)=1 "
                    "BEGIN SELECT RAISE(ABORT,'fault'); END", true);
        {
            LogbookStore store;
            QVERIFY(store.open(m_path));
            QVERIFY(!ServiceQueue(store, "wavelog", kPlace).look(m_now));
            QVERIFY(!store.error().isEmpty() && !store.error().contains("fault"));
            QCOMPARE(one(m_path, "SELECT count(*) FROM wavelog_pending").toInt(), 3);
            QCOMPARE(one(m_path, "SELECT count(*) FROM service_queue").toInt(), 0);
        }
        one(m_path, "DROP TRIGGER fault", true);
        for (int i = 0; i < 2; ++i) {
            LogbookStore store;
            QVERIFY(store.open(m_path));
            ServiceQueue queue(store, "wavelog", kPlace);
            const auto look = queue.look(m_now);
            QVERIFY(look && look->next);
            QCOMPARE(look->status.waiting, 2 - i);
            QVERIFY(look->next->adif.contains(i == 0 ? "K1ABC" : "K3ABC"));
            QVERIFY(queue.sent(*look->next, m_now));
            QCOMPARE(ServiceQueue(store, "wavelog", other).look(m_now)->status.waiting, 1);
            QCOMPARE(one(m_path, "SELECT count(*) FROM sqlite_master WHERE name='wavelog_pending'").toInt(), 0);
        }
        QCOMPARE(one(m_path, "SELECT count(*) FROM service_queue").toInt(), 1);
    }

    // The same, all the way to a stand-in service and back.
    void uploadsWaitAndGoOnAfterARestart()
    {
        FakeHttpService service;
        const auto start = [&](const QString& key) {
            auto sync = std::make_unique<WavelogSync>([] { return std::optional<WavelogRadio>(); });
            auto* uploads = new WavelogUploads(sync.get(), m_path); // The sync is its parent.
            uploads->setClock([this] { return m_now; });
            sync->configure(service.address(), "Desk", key, false);
            uploads->enableServiceStation(4);
            return std::pair(std::move(sync), uploads);
        };
        auto [sync, uploads] = start("walrus-lantern");
        const QString place = uploads->destination();
        log({"K1ABC", "K2ABC"}, place);
        service.answer(503, "{}");
        uploads->wake();
        QTRY_VERIFY(uploads->problem().contains("Wavelog does not answer"));
        QVERIFY(uploads->problem().endsWith("2 contacts are waiting. Nothing is lost."));
        QCOMPARE(uploads->state(2), "waiting");
        QCOMPARE(service.requests.size(), 1);
        // One more is counted, and nothing goes before its time.
        log({"K3ABC"}, place);
        uploads->wake();
        QTRY_VERIFY(uploads->problem().contains("3 contacts are waiting."));
        QCOMPARE(service.requests.size(), 1);

        sync.reset();
        auto [second, after] = start("walrus-lantern");
        QTRY_VERIFY(after->problem().contains("Wavelog does not answer"));
        QCOMPARE(service.requests.size(), 1);
        m_now = m_now.addSecs(30);
        service.answer(400, R"({"status":"abort","messages":["","Bad <b>band</b> for walrus-lantern<br>"]})");
        service.answerAlways(201, kTaken);
        after->wake();
        QTRY_VERIFY(after->status().contains("1 rejected"));
        QCOMPARE(service.requests.size(), 4);
        QCOMPARE(after->state(1), "broken");
        QCOMPARE(after->lastSuccess(), m_now);
        std::optional<QJsonObject> state;
        after->request({{"service", "wavelog"}, {"do", "state"}}, [&](const QJsonObject& out) { state = out; });
        QTRY_VERIFY(state.has_value());
        const QJsonObject refused = state->value("refused")[0].toObject();
        QCOMPARE(refused.value("call").toString(), "K2ABC"); // K1ABC had been tried before, so it went last.
        QCOMPARE(refused.value("reason").toString(), "Bad band for (key)");
        QCOMPARE(state->value("waiting").toInt(), 1);
    }

    void aRefusedKeyIsNotUsedAgain()
    {
        FakeHttpService service;
        WavelogSync sync([] { return std::optional(WavelogRadio{{14205000, "USB", 'A'}, std::nullopt}); });
        LogbookService logbook({m_path, m_dir->filePath("backups"), m_dir->path()}, [this] { return m_now; });
        bool open = false;
        logbook.worker()->ask<bool>(this, [](LogbookStore& store) { return store.error().isEmpty(); },
                                    [&](bool ok) { open = ok; });
        QTRY_VERIFY(open);
        WavelogUploads* const uploads = sync.uploads();
        uploads->setLogbook(&logbook);
        uploads->setClock([this] { return m_now; });
        sync.configure(service.address(), "Desk", "walrus-lantern", false);
        uploads->enableServiceStation(4);
        log({"K1ABC"}, uploads->destination());
        service.answerAlways(201, kTaken);
        service.answer(401, R"({"status":"failed","reason":"missing api key"})");
        uploads->wake();
        QTRY_VERIFY(uploads->problem().contains("Wavelog refused the key."));
        QVERIFY(uploads->stopped());
        QCOMPARE(service.requests.size(), 1);
        // Not by the queue, the operator's retry, the stations or the radio.
        m_now = m_now.addDays(2);
        uploads->wake();
        uploads->retry();
        QTRY_VERIFY(!uploads->busy() && uploads->stopped());
        std::optional<QJsonObject> tried;
        uploads->request({{"do", "test"}}, [&](const QJsonObject& out) { tried = out; });
        QVERIFY(tried && !tried->value("ok").toBool(true));
        uploads->select(4, false);
        uploads->loadStations();
        QVERIFY(uploads->status().contains("Wavelog refused the key."));
        sync.sendTest();
        uploads->select(4, true);
        QTRY_VERIFY(uploads->stopped());
        QTest::qWait(100);
        QCOMPARE(service.requests.size(), 1);
        // Another key goes on where it stopped.
        sync.configure(service.address(), "Desk", "pickle-orbit", false);
        uploads->enableServiceStation(4);
        QTRY_VERIFY(uploads->status().contains("Up to date"));
        QCOMPARE(service.requests.size(), 2);
        QVERIFY(service.requests.last().body.contains("pickle-orbit"));

        // Refused for the station, the key is still good.
        log({"K2ABC"}, uploads->destination());
        service.answer(401, R"({"status":"failed","reason":"station id does not belong to the API key owner."})");
        uploads->wake();
        QTRY_VERIFY(uploads->problem().contains("lacks a permission: use this station location"));
        QVERIFY(!sync.keyIsRefused());
        uploads->retry();
        QTRY_VERIFY(uploads->status().contains("Up to date"));
    }

    void aLogThatCouldNotBeUpgradedKeepsWhatWaits()
    {
        one(m_path, "CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                    "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)", true);
        one(m_path, "PRAGMA user_version=1", true);
        LogbookStore::setUpgradeFaultForTest([](int step) { return step == LogbookSchema::BeforeCommit; });
        const auto clear = qScopeGuard([] { LogbookStore::setUpgradeFaultForTest({}); });
        {
            LogbookStore store;
            QVERIFY(store.open(m_path));
            QCOMPARE(store.saveContact(entryOf("K1ABC"), false, kPlace), LogbookStore::SaveResult::Saved);
            QCOMPARE(store.counts(kPlace).waiting, 1);
            QVERIFY(!ServiceQueue(store, "wavelog", kPlace).look(m_now));
            QCOMPARE(store.error(), store.upgradeNotice());
        }
        LogbookStore::setUpgradeFaultForTest({});
        LogbookStore store;
        QVERIFY(store.open(m_path));
        const auto look = ServiceQueue(store, "wavelog", kPlace).look(m_now);
        QVERIFY(look && look->next && look->next->adif.contains("K1ABC"));
        QCOMPARE(store.counts(kPlace).waiting, 1);
    }

private:
    void log(const QStringList& calls, const QString& destination = kPlace)
    {
        LogbookStore store;
        QVERIFY(store.open(m_path));
        for (const QString& call : calls) {
            QCOMPARE(store.saveContact(entryOf(call), true, destination), LogbookStore::SaveResult::Saved);
        }
    }
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_path;
    QDateTime m_now;
};

QTEST_GUILESS_MAIN(TestLogbookServiceQueue)
#include "tst_logbook_service_queue.moc"
