// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the logbook access of a window.
//
// A device's copy of the Core's log, its outbox, the whole copy that replaces
// it, and when the device and the Core talk to each other.
#include "LogbookDevices.h"

#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookWire.h"
#include "fakes/FakeLogbookAccess.h"
#include "models/logbook/LocalLogbookAccess.h"

#include <QJsonArray>
#include <QScopeGuard>
#include <QSemaphore>

using namespace NereusSDR;
using namespace NereusSDR::Test;
using Status = ApplyResult::Status;
using State = LogbookAccess::State;

namespace {

const QString kNeedsUpdate = "This Core needs an update to receive corrections.";
const QString kConnect = "Connect to the Core to do this.";

ContactChange added(const QString& call, int second = 0, const QUuid& uid = QUuid::createUuid())
{
    return {uid, LogAction::Add, 0, logbookFields(call, second)};
}
QVector<ContactChange> many(int count, const QString& prefix)
{
    QVector<ContactChange> out;
    for (int i = 0; i < count; ++i) { out.append(added(prefix + QString::number(i) + "QRA", i * 3600)); }
    return out;
}
LogEntry entryOf(const QString& call)
{
    LogEntry entry;
    entry.call = call;
    entry.timeOn = QDateTime(QDate(2026, 12, 22), QTime(1, 2, 3), QTimeZone::utc());
    entry.band = "20m";
    entry.mode = "SSB";
    return entry;
}
bool holds(const QByteArray& wire, const char* type) { return wire.contains(QByteArray(R"(\"type\":\")") + type + R"(\")"); }

// One exchange between two logs, without a link.
LogbookStore::Received exchanged(LogbookStore& device, LogbookStore& core, QJsonObject* said = nullptr)
{
    QJsonObject request;
    if (!device.exchangeRequest(request, 64)) { qWarning() << device.error(); return {}; }
    LogbookWire::Asker asker;
    asker.device = LogDevice("Laptop", "laptop");
    const QJsonObject reply = QJsonDocument::fromJson(
        LogbookWire::answer(core, QString::fromUtf8(QJsonDocument(request).toJson()), asker).text.toUtf8()).object();
    if (said) { *said = reply; }
    const LogbookStore::Received out = device.receive(request, reply);
    if (!out.ok) { qWarning() << device.error() << reply; }
    return out;
}
bool copied(LogbookStore& device, LogbookStore& core)
{
    QStringList notices;
    if (!device.startCopy()) { return false; }
    for (qint64 next = -1; next != 0;) {
        const QJsonObject request{{"v", 2}, {"type", "snapshot"}, {"after", std::max<qint64>(next, 0)}};
        const QJsonObject page = QJsonDocument::fromJson(
            LogbookWire::answer(core, QString::fromUtf8(QJsonDocument(request).toJson()), {}).text.toUtf8()).object();
        if (!device.addToCopy(page)) { return false; }
        next = page.value("next").toInteger();
    }
    return device.useCopy(notices);
}

} // namespace

class TestLogbookAccess : public QObject {
    Q_OBJECT
private slots:
    // The Core has the change, and the device never hears of it.
    void aLostReplyIsAppliedOnce()
    {
        LogbookCore core;
        LogbookDevice device(core, "Laptop");
        device.open();
        QCOMPARE(device.log->state(), State::NotConnected);
        QCOMPARE(device.log->unavailableReason(), kConnect);
        QCOMPARE(device.ask({{"type", "backup"}}), QJsonObject({{"ok", false}, {"reason", kConnect}}));
        QVERIFY(device.connect());
        QVERIFY(device.inStep());
        QCOMPARE(device.log->unavailableReason(), QString());
        QVERIFY(device.ask({{"type", "backup"}, {"action", "list"}}).value("ok").toBool());
        device.disconnect();

        const QUuid uid = QUuid::createUuid();
        QCOMPARE(device.apply(logbookSet({added("K1ABC", 0, uid)}, "Logged K1ABC")).status, Status::Applied);
        QCOMPARE(device.apply(logbookSet({{uid, LogAction::Edit, 1, {{"NAME", "Alma"}}}}, "Edited K1ABC")).status, Status::Applied);
        QTRY_COMPARE(device.log->waiting(), 2);
        int lost = 0;
        device.rewrite = [&lost](const QByteArray& wire) {
            const bool answer = wire.contains("command.result") && wire.contains("applied");
            lost += answer ? 1 : 0;
            return answer ? QByteArray() : wire;
        };
        QVERIFY(device.connect());
        QTRY_VERIFY_WITH_TIMEOUT(lost > 0, kLogbookWaitMs);
        QCOMPARE(core.head(), 2);
        device.disconnect();
        QCOMPARE(device.log->waiting(), 2);
        device.rewrite = {};
        QVERIFY(device.connect());
        QVERIFY(device.inStep());
        QCOMPARE(core.head(), 2);
        QCOMPARE(device.notices, QStringList());
        const auto history = inLog<QVector<LogChange>>(*device.log->log(), [uid](LogbookStore& store) { return store.historyOf(uid); });
        QCOMPARE(history.size(), 2);
        QCOMPARE(history.last().seq, 2);
        QCOMPARE(history.last().device, "Laptop");
    }

    // Every page of a copy is where the link can go.
    void aCopyThatIsCutShortLeavesTheOldOne()
    {
        LogbookCore core;
        LogbookDevice device(core, "Laptop");
        const QUuid old = QUuid::createUuid();
        QCOMPARE(core.apply(logbookSet({added("W1OLD", 0, old)})).status, Status::Applied);
        device.open();
        QVERIFY(device.connect());
        QVERIFY(device.inStep());
        device.disconnect();
        for (int i = 0; i < 4; ++i) { QCOMPARE(core.apply(logbookSet(many(60, "W" + QString::number(i)))).status, Status::Applied); }
        // Part of the Core's history is gone, so the changes no longer follow each other.
        QVERIFY(RawLog(core.logPath).run("DELETE FROM changes WHERE seq=2"));
        QCOMPARE(device.apply(logbookSet({{old, LogAction::Edit, 1, {{"NAME", "Alma"}}}})).status, Status::Applied);
        QCOMPARE(device.apply(logbookSet({added("K1NEW", 5)})).status, Status::Applied);
        const auto before = contactsIn(device.path);
        QCOMPARE(before.size(), 2);

        for (int cut = 0; cut < 4; ++cut) {
            int page = 0;
            bool gone = false;
            device.rewrite = [&](const QByteArray& wire) {
                if (!holds(wire, "snapshot") || !wire.contains("command.result")) { return wire; }
                if (page++ < cut) { return wire; }
                gone = true;
                return QByteArray();
            };
            QVERIFY(device.connect());
            QTRY_VERIFY_WITH_TIMEOUT(gone, kLogbookWaitMs);
            QCOMPARE(page, cut + 1);
            device.disconnect();
            QCOMPARE(contactsIn(device.path), before);
            QCOMPARE(device.log->waiting(), 2);
        }
        device.rewrite = {};
        QVERIFY(device.connect());
        QVERIFY(device.inStep());
        QCOMPARE(device.count(), 242);
        const auto names = inLog<std::optional<LogContact>>(*core.logbook.worker(), [old](LogbookStore& store) { return store.contact(old); });
        QCOMPARE(names->entry.name, "Alma");
        QCOMPARE(QDir(QFileInfo(device.path).path()).entryList(QDir::Files).filter("incoming"), QStringList());
    }

    void anotherLogOnTheCore()
    {
        LogbookCore core;
        QCOMPARE(core.apply(logbookSet(many(3, "W1"))).status, Status::Applied);
        LogbookDevice device(core, "Laptop");
        device.open();
        QVERIFY(device.connect());
        QVERIFY(device.inStep());
        device.disconnect();
        const QUuid mine = QUuid::createUuid();
        QCOMPARE(device.apply(logbookSet({added("K1NEW", 5, mine)})).status, Status::Applied);
        {
            RawLog raw(core.logPath);
            QVERIFY(raw.run("UPDATE meta SET value='another' WHERE key='book'"));
            QVERIFY(raw.run("DELETE FROM contacts WHERE callsign='W10QRA'"));
        }
        QVERIFY(device.connect());
        QVERIFY(device.inStep());
        QCOMPARE(device.count(), 3);
        QVERIFY(contactsIn(core.logPath).contains(mine.toString(QUuid::WithoutBraces)));
        // What was here before is not thrown away.
        const QDir folder(QFileInfo(device.path).path());
        const QStringList kept = folder.entryList(QDir::Files).filter(".replaced-");
        QCOMPARE(kept.size(), 1);
        QCOMPARE(contactsIn(folder.filePath(kept.first())).size(), 4);
        QCOMPARE(device.notices.size(), 1);
        QCOMPARE(device.log->document().value("notices").toArray().size(), 1);
    }

    void aCoreAtVersion1()
    {
        LogbookCore core;
        // Such a Core knows a contact by its text only.
        const auto logged = [&core](const QString& call) {
            return inLog<bool>(*core.logbook.worker(), [call](LogbookStore& store) {
                return store.saveContact(entryOf(call)) == LogbookStore::SaveResult::Saved;
            });
        };
        QVERIFY(logged("W1ABC"));
        qint64 clock = 1000;
        LogbookDevice device(core, "Laptop", &clock);
        device.client->withholdFeatureForTest("logbook");
        device.open();
        QVERIFY(device.connect());
        QTRY_COMPARE_WITH_TIMEOUT(device.count(), 1, kLogbookWaitMs);
        QCOMPARE(device.log->state(), State::NeedsNewerCore);
        QCOMPARE(device.log->unavailableReason(), kNeedsUpdate);
        QCOMPARE(device.ask({{"type", "backup"}}).value("reason").toString(), kNeedsUpdate);
        QTRY_COMPARE_WITH_TIMEOUT(device.log->status(), "Synced with Core", kLogbookWaitMs);

        // A new contact goes at once, with no time passing.
        const QUuid mine = QUuid::createUuid();
        QCOMPARE(device.apply(logbookSet({added("K1ABC", 3600, mine)}, "Logged K1ABC")).status, Status::Applied);
        QTRY_COMPARE_WITH_TIMEOUT(contactsIn(core.logPath).size(), 2, kLogbookWaitMs);
        QTRY_COMPARE_WITH_TIMEOUT(device.log->waiting(), 0, kLogbookWaitMs);
        QTRY_COMPARE_WITH_TIMEOUT(device.log->status(), "Synced with Core", kLogbookWaitMs);
        QCOMPARE(contactsIn(device.path).keys(), contactsIn(core.logPath).keys());

        // An edit waits, and says why.
        const QUuid held(RawLog(device.path).one("SELECT uid FROM contacts WHERE callsign='W1ABC'").toString());
        QCOMPARE(device.apply(logbookSet({{held, LogAction::Edit, 1, {{"NAME", "Alma"}}}}, "Edited W1ABC")).status, Status::Applied);
        QTRY_COMPARE_WITH_TIMEOUT(device.log->waiting(), 1, kLogbookWaitMs);
        QTRY_COMPARE_WITH_TIMEOUT(device.log->status(), kNeedsUpdate, kLogbookWaitMs);
        QCOMPARE(device.log->document().value("waiting").toInt(), 1);
        QCOMPARE(core.head(), 2);

        // Otherwise it is asked every 30 seconds, and no sooner.
        device.sent.clear();
        QVERIFY(logged("W2ABC"));
        for (int second = 0; second < 29; ++second) {
            clock += 1000;
            device.log->checkTime();
            QCoreApplication::processEvents();
        }
        QTest::qWait(50);
        QCOMPARE(device.sent.size(), 0);
        clock += 1000;
        device.log->checkTime();
        QTRY_COMPARE_WITH_TIMEOUT(device.count(), 3, kLogbookWaitMs);
        QCOMPARE(device.log->waiting(), 1);
        device.disconnect();

        // The Core is updated.
        device.client->declareFeatureForTest("logbook", 2);
        QVERIFY(device.connect());
        QVERIFY(device.inStep());
        QCOMPARE(contactsIn(core.logPath).size(), 3);
        QVERIFY(RawLog(core.logPath).one("SELECT group_concat(adif) FROM contacts").toString().contains("Alma"));
        QCOMPARE(device.notices, QStringList());
    }

    // Changed by the earlier version, and not yet sent by it.
    void aCopyFromTheEarlierVersion()
    {
        LogbookCore core;
        QVERIFY(inLog<bool>(*core.logbook.worker(), [](LogbookStore& store) {
            return store.saveContact(entryOf("W1ABC")) == LogbookStore::SaveResult::Saved
                && store.saveContact(entryOf("W2ABC")) == LogbookStore::SaveResult::Saved;
        }));
        const qint64 head = core.head();
        const QString book = RawLog(core.logPath).one("SELECT value FROM meta WHERE key='book'").toString();
        LogbookDevice device(core, "Laptop");
        QVERIFY(QDir().mkpath(QFileInfo(device.path).path()));
        {
            RawLog raw(device.path);
            QVERIFY(raw.run("CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                            "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)"));
            QVERIFY(raw.run("CREATE INDEX contacts_time ON contacts(utc DESC,id DESC)"));
            QVERIFY(raw.run("CREATE INDEX contacts_call ON contacts(callsign,utc)"));
            QVERIFY(raw.run("CREATE TABLE pending_core(contact_id INTEGER PRIMARY KEY REFERENCES contacts(id),live INTEGER NOT NULL)"));
            QVERIFY(raw.run("CREATE TABLE core_cursor(singleton INTEGER PRIMARY KEY CHECK(singleton=1),book TEXT NOT NULL,seq INTEGER NOT NULL)"));
            QVERIFY(raw.run("INSERT INTO core_cursor VALUES(1,?,2)", {book}));
            for (const char* call : {"W1ABC", "W2ABC", "K1NEW", "K2OLD"}) {
                const LogEntry e = entryOf(call);
                QVERIFY(raw.run("INSERT INTO contacts(callsign,utc,band,mode,adif) VALUES(?,?,?,?,?)",
                                {e.call, e.timeOn.toSecsSinceEpoch(), e.band, e.mode, e.toAdifRecord().toUtf8()}));
            }
            QVERIFY(raw.run("INSERT INTO pending_core VALUES(3,1),(4,0)"));
            QVERIFY(raw.run("PRAGMA user_version=1"));
        }
        device.open();
        QTRY_COMPARE_WITH_TIMEOUT(device.log->waiting(), 2, kLogbookWaitMs);
        QVERIFY(device.connect());
        QVERIFY(device.inStep());
        QCOMPARE(contactsIn(core.logPath).size(), 4);
        QCOMPARE(core.head(), head + 2);
        const auto changes = inLog<QVector<LogChange>>(*core.logbook.worker(), [head](LogbookStore& store) { return store.changesSince(head, 10); });
        QCOMPARE(changes.first().fields.value("CALL").second, "K1NEW");
        QCOMPARE(changes.first().source, LogSource::Operator);
        QCOMPARE(changes.last().source, LogSource::Import);
    }

    void aCoreAtVersion2IsNotPolled()
    {
        LogbookCore core;
        QCOMPARE(core.apply(logbookSet(many(2, "W1"))).status, Status::Applied);
        qint64 clock = 1000;
        LogbookDevice a(core, "Laptop", &clock);
        LogbookDevice b(core, "Desktop", &clock);
        for (LogbookDevice* device : {&a, &b}) {
            device->open();
            QVERIFY(device->connect());
            QVERIFY(device->inStep());
        }
        QTest::qWait(300); // The Core tells of its state in its own time.
        a.sent.clear();
        b.sent.clear();
        for (int second = 0; second < 60; ++second) {
            clock += 1000;
            a.log->checkTime();
            b.log->checkTime();
            QCoreApplication::processEvents();
        }
        QTest::qWait(100);
        QCOMPARE(a.sent.size(), 0);
        QCOMPARE(b.sent.size(), 0);
        QSignalSpy changed(b.log.get(), &LogbookAccess::changed);
        QCOMPARE(a.apply(logbookSet({added("K1ABC", 9)})).status, Status::Applied);
        QTRY_COMPARE_WITH_TIMEOUT(b.count(), 3, kLogbookWaitMs);
        QTRY_VERIFY(changed.count() > 0);
        QVERIFY(a.inStep());
        // As when the panel or the dialog writes to the file itself.
        LogbookStore panel;
        QVERIFY(panel.open(a.path));
        QCOMPARE(panel.saveContact(entryOf("K2ABC")), LogbookStore::SaveResult::Saved);
        a.log->wake();
        QTRY_COMPARE_WITH_TIMEOUT(b.count(), 4, kLogbookWaitMs);
    }

    // What the outbox does in the log itself.
    void changesWaitOnTopOfTheCores()
    {
        QTemporaryDir dir;
        LogbookStore core, device;
        QVERIFY(core.open(dir.filePath("station-logbook.sqlite")));
        QVERIFY(device.open(dir.filePath("logbook-replicas/copy.sqlite")));
        const QUuid x = QUuid::createUuid();
        QCOMPARE(core.apply(logbookSet({added("W1ABC", 0, x)})).status, Status::Applied);
        QVERIFY(device.needsCopy());
        QVERIFY(copied(device, core));
        QVERIFY(!device.needsCopy());

        // The numbers of the rows stay as they are, for whoever reads on from one.
        const QUuid y = QUuid::createUuid();
        QCOMPARE(device.apply(logbookSet({added("K1ABC", 1, y)})).status, Status::Applied);
        const ChangeSet edit = logbookSet({{x, LogAction::Edit, 1, {{"NAME", "Alma"}}}});
        QCOMPARE(device.apply(edit).status, Status::Applied);
        const qint64 row = device.contact(y)->id;
        QCOMPARE(core.apply(logbookSet({added("W2ABC", 2)})).status, Status::Applied);
        QCOMPARE(core.apply(logbookSet({{x, LogAction::Edit, 1, {{"QTH", "Springfield"}}}})).status, Status::Applied);
        QCOMPARE(device.waitingForCore(), 2);
        LogbookStore::Received got = exchanged(device, core);
        QVERIFY(got.ok && !got.needsCopy && !got.failed);
        QCOMPARE(device.contact(y)->id, row);
        QCOMPARE(device.contact(x)->rev, 3);
        QCOMPARE(device.contact(x)->entry.name, "Alma");
        QCOMPARE(device.contact(x)->field("QTH"), "Springfield");
        QCOMPARE(device.waitingForCore(), 0);

        // The Core cannot save it now. It stays, on top of what does come.
        QCOMPARE(device.apply(logbookSet({{x, LogAction::Edit, 3, {{"NAME", "Bruno"}}}})).status, Status::Applied);
        QJsonObject request;
        QVERIFY(device.exchangeRequest(request, 64));
        QCOMPARE(core.apply(logbookSet({{x, LogAction::Edit, 3, {{"QTH", "Shelbyville"}}}})).status, Status::Applied);
        const QJsonArray sent = request.value("changes").toArray();
        request.insert("changes", QJsonArray());
        QJsonObject reply = QJsonDocument::fromJson(LogbookWire::answer(core, QString::fromUtf8(QJsonDocument(request).toJson()), {}).text.toUtf8()).object();
        reply.insert("results", QJsonArray{QJsonObject{{"op", sent.first()["op"]}, {"status", "failed"}, {"reason", "No room."}}});
        got = device.receive(request, reply);
        QVERIFY(got.ok && got.failed);
        QCOMPARE(device.waitingForCore(), 1);
        QCOMPARE(device.contact(x)->entry.name, "Bruno");
        QCOMPARE(device.contact(x)->field("QTH"), "Shelbyville");
        // An answer to what was asked before this one changes nothing.
        QVERIFY(!device.receive(request, reply).ok);

        // Refused: it is put back, and the operator is told.
        got = device.refuse(sent.first()["op"].toString(), "It is too large.");
        QVERIFY(got.ok);
        QCOMPARE(got.notices, QStringList{"W1ABC: It is too large."});
        QCOMPARE(device.contact(x)->entry.name, "Alma");
        QCOMPARE(device.contact(x)->rev, core.contact(x)->rev);
        QCOMPARE(device.waitingForCore(), 0);

        // An undo is one change, however many contacts it is about, and a
        // change that the Core did not send is asked for in a whole copy.
        const ChangeSet both = logbookSet({{x, LogAction::Delete, core.contact(x)->rev, {}}, {y, LogAction::Delete, 1, {}}});
        QCOMPARE(device.apply(both).status, Status::Applied);
        QVERIFY(exchanged(device, core).ok);
        QCOMPARE(device.undo(both.opId, QUuid::createUuid(), {}).status, Status::Applied);
        QCOMPARE(device.waitingForCore(), 1);
        QVERIFY(exchanged(device, core).ok);
        QVERIFY(!core.contact(x)->deletedAt.isValid());
        QVERIFY(!core.contact(y)->deletedAt.isValid());
        QCOMPARE(core.apply(logbookSet({added("W3ABC", 3)})).status, Status::Applied);
        QCOMPARE(core.apply(logbookSet({added("W4ABC", 4)})).status, Status::Applied);
        QVERIFY(RawLog(dir.filePath("station-logbook.sqlite")).run("DELETE FROM changes WHERE seq=(SELECT max(seq)-1 FROM changes)"));
        QVERIFY(exchanged(device, core).needsCopy);
        QVERIFY(copied(device, core));
        QCOMPARE(contactsIn(dir.filePath("logbook-replicas/copy.sqlite")), contactsIn(dir.filePath("station-logbook.sqlite")));
        QCOMPARE(device.contact(y)->id, row);
    }

    // The Core will not have it, so this computer is the only place left.
    void aContactThatTheCoreRefusesIsKept()
    {
        QTemporaryDir dir;
        LogbookStore core, device;
        QVERIFY(core.open(dir.filePath("station-logbook.sqlite")));
        QVERIFY(device.open(dir.filePath("logbook-replicas/copy.sqlite")));
        QVERIFY(copied(device, core));
        const QUuid uid = QUuid::createUuid();
        ContactChange lost = added("W1LOST", 0, uid);
        lost.fields.insert("COMMENT", "A long one");
        const ChangeSet set = logbookSet({lost, added("W2LOST", 3600)});
        QCOMPARE(device.apply(set).status, Status::Applied);
        const LogbookStore::Received got = device.refuse(set.opId.toString(QUuid::WithoutBraces), "It is too large.");
        QVERIFY(got.ok);
        QCOMPARE(device.waitingForCore(), 0);
        QVERIFY(!device.contact(uid));
        const QVector<ContactChange> kept = device.onlyHere();
        QCOMPARE(kept.size(), 2);
        QCOMPARE(device.onlyHereCount(), 2);
        QCOMPARE(kept.first().uid, uid);
        QCOMPARE(kept.first().fields.value("COMMENT"), "A long one");
        // Added again it goes to the Core as any other, and is there once.
        QCOMPARE(device.apply(logbookSet(kept)).status, Status::Applied);
        QCOMPARE(device.onlyHereCount(), 0);
        QVERIFY(exchanged(device, core).ok && exchanged(device, core).ok);
        QVERIFY(core.contact(uid).has_value());
        QCOMPARE(core.counts({}).contacts, 2);
        QCOMPARE(device.onlyHereCount(), 0);
        // An edit that is refused leaves the contact that the Core has.
        const ChangeSet edit = logbookSet({{uid, LogAction::Edit, 1, {{"NAME", "Alma"}}}});
        QCOMPARE(device.apply(edit).status, Status::Applied);
        QVERIFY(device.refuse(edit.opId.toString(QUuid::WithoutBraces), "It is too large.").ok);
        QVERIFY(device.contact(uid) && device.contact(uid)->entry.name.isEmpty());
        QCOMPARE(device.onlyHereCount(), 0);
    }

    // Comparing two large logs takes the Core longer than a minute.
    void aLongAnswerIsWaitedFor()
    {
        LogbookCore core;
        qint64 clock = 1000;
        LogbookDevice device(core, "Laptop", &clock);
        device.open();
        QVERIFY(device.connect());
        QVERIFY(device.inStep());
        QSemaphore started, go;
        core.logbook.worker()->ask<int>(&core.logbook, [&](LogbookStore&) {
            started.release();
            return go.tryAcquire(1, kLogbookWaitMs) ? 1 : 0;
        }, {});
        const auto free = qScopeGuard([&go] { go.release(); });
        started.acquire();
        QList<QJsonObject> looked, listed;
        device.log->ask({{"type", "service"}, {"service", "wavelog"}, {"do", "firstLook"}},
                        [&looked](const QJsonObject& answer) { looked << answer; });
        device.log->ask({{"type", "backup"}, {"action", "list"}}, [&listed](const QJsonObject& answer) { listed << answer; });
        clock += 59 * 1000;
        device.log->checkTime();
        QCOMPARE(listed.size(), 0);
        clock += 35 * 1000;
        device.log->checkTime();
        QCOMPARE(listed.size(), 1); // Any other is given up after a minute, as before.
        QVERIFY(listed.first().value("unanswered").toBool());
        QCOMPARE(looked.size(), 0);
        go.release();
        QTRY_COMPARE_WITH_TIMEOUT(looked.size(), 1, kLogbookWaitMs);
        QVERIFY2(!looked.first().contains("unanswered"), qPrintable(looked.first().value("reason").toString()));
    }

    void anImportThatIsUndoneOnTheWayStops()
    {
        QTemporaryDir dir;
        LogbookStore core, device;
        QVERIFY(core.open(dir.filePath("station-logbook.sqlite")));
        QVERIFY(device.open(dir.filePath("logbook-replicas/copy.sqlite")));
        QVERIFY(copied(device, core));
        QVector<LogEntry> contacts;
        for (int i = 0; i < 200; ++i) {
            contacts.append(entryOf(QStringLiteral("W%1ABC").arg(i)));
        }
        LogbookStore::ImportResult result;
        QVERIFY(device.importContacts(contacts, result));
        QCOMPARE(device.waitingForCore(), 200);
        QJsonObject said;
        QVERIFY(exchanged(device, core, &said).ok);
        QCOMPARE(said.value("results").toArray().size(), 1);
        QCOMPARE(device.waitingForCore(), 136);
        QCOMPARE(core.changesSince(0, 1).first().source, LogSource::Import);
        const QUuid group = core.groups(0, 1).first().groupId;
        QCOMPARE(core.undo(group, QUuid::createUuid(), {}).status, Status::Applied);
        LogbookStore::Received got = exchanged(device, core);
        QVERIFY(got.ok);
        QCOMPARE(got.notices, QStringList{"The import stopped because it was undone. 64 contacts had been added, and are in Deleted."});
        QCOMPARE(device.waitingForCore(), 0);
        QVERIFY(exchanged(device, core).ok);
        QCOMPARE(contactsIn(dir.filePath("logbook-replicas/copy.sqlite")), contactsIn(dir.filePath("station-logbook.sqlite")));
    }

    void theLogOfThisProgram()
    {
        RadioModel model;
        QVERIFY(model.logbook());
        QCOMPARE(model.logbook()->state(), State::NotConnected);
        QCOMPARE(model.logbook()->unavailableReason(), kConnect);
        QVERIFY(!model.logbook()->log());
        std::optional<ApplyResult> result;
        const auto keep = [&result](const ApplyResult& got) { result = got; };
        model.logbook()->apply(logbookSet({added("K1ABC")}), keep);
        QVERIFY(result && result->status == Status::Failed);

        LogbookCore core;
        LogbookAccess* const own = core.model.logbook();
        QCOMPARE(own->state(), State::Ready);
        QCOMPARE(own->unavailableReason(), QString());
        QCOMPARE(own->log(), core.logbook.worker());
        QSignalSpy changed(own, &LogbookAccess::changed);
        ChangeSet unnamed = logbookSet({added("K1ABC")}, "Logged K1ABC");
        unnamed.opId = QUuid();
        result.reset();
        own->apply(unnamed, keep);
        QTRY_VERIFY(result);
        QCOMPARE(result->status, Status::Applied);
        QTRY_VERIFY(changed.count() > 0);
        QTRY_COMPARE(own->document().value("contacts").toInt(), 1);
        const QUuid group = inLog<QVector<LogGroup>>(*own->log(), [](LogbookStore& store) { return store.groups(0, 1); }).first().groupId;
        result.reset();
        own->undo(group, keep);
        QTRY_VERIFY(result);
        QCOMPARE(result->status, Status::Applied);
        QTRY_COMPARE(own->document().value("contacts").toInt(), 0);
        std::optional<QJsonObject> answer;
        own->ask({{"type", "backup"}, {"action", "list"}}, [&answer](const QJsonObject& got) { answer = got; });
        QTRY_VERIFY(answer);
        QVERIFY(answer->value("ok").toBool());
        answer.reset();
        own->ask({{"type", "something"}}, [&answer](const QJsonObject& got) { answer = got; });
        QTRY_VERIFY(answer);
        QVERIFY(!answer->value("ok").toBool(true));
        QVERIFY(!answer->value("reason").toString().isEmpty());

        FakeLogbookAccess fake;
        model.setLogbook(&fake);
        QCOMPARE(model.logbook(), static_cast<LogbookAccess*>(&fake));
        fake.setState(State::NeedsNewerCore, kNeedsUpdate);
        QCOMPARE(model.logbook()->unavailableReason(), kNeedsUpdate);
        model.setLogbook(nullptr);
        QVERIFY(model.logbook());
    }
};

QTEST_MAIN(TestLogbookAccess)
#include "tst_logbook_access.moc"
