// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of logbook changes, history and undo.
#include "core/AdifLog.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookSchema.h"

#include <QFile>
#include <QJsonArray>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using Status = ApplyResult::Status;

namespace {

const QString kWavelog = "https://log.example/api/qso#4";

// A connection of the test's own, so nothing here depends on LogbookStore.
class Raw {
public:
    explicit Raw(const QString& path) : m_name(QUuid::createUuid().toString())
    {
        db = QSqlDatabase::addDatabase("QSQLITE", m_name);
        db.setDatabaseName(path);
        db.open();
    }
    ~Raw()
    {
        db = {};
        QSqlDatabase::removeDatabase(m_name);
    }
    Q_DISABLE_COPY_MOVE(Raw)
    bool run(const QString& sql, const QVariantList& values = {})
    {
        QSqlQuery query(db);
        query.prepare(sql);
        for (const auto& value : values) { query.addBindValue(value); }
        const bool ok = query.exec();
        if (!ok) { qWarning() << sql << query.lastError(); }
        return ok;
    }
    QVariant one(const QString& sql)
    {
        QSqlQuery query(db);
        if (!query.exec(sql)) { qWarning() << sql << query.lastError(); }
        return query.next() ? query.value(0) : QVariant();
    }
    QSqlDatabase db;

private:
    QString m_name;
};

QMap<QString, QString> details(const QString& call, int minute = 0)
{
    return {{"CALL", call}, {"QSO_DATE", "20261222"}, {"TIME_ON", QStringLiteral("12%1").arg(minute, 2, 10, QChar(u'0'))},
            {"BAND", "20m"}, {"MODE", "SSB"}, {"NAME", "Alma"}};
}

ChangeSet setOf(const QVector<ContactChange>& changes, const QString& device = "Shack", const QString& title = {})
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.device = device;
    set.deviceId = device;
    set.title = title;
    set.changes = changes;
    return set;
}
ContactChange add(const QUuid& uid, const QString& call, int minute = 0)
{
    return {uid, LogAction::Add, 0, details(call, minute)};
}
ContactChange edit(const QUuid& uid, qint64 baseRev, const QMap<QString, QString>& fields)
{
    return {uid, LogAction::Edit, baseRev, fields};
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

int countOf(LogbookStore& store, bool deleted = false)
{
    QVector<LogbookStore::Contact> rows;
    int total = -1;
    return store.page({}, 0, 100, rows, total, deleted) && rows.size() == total ? total : -1;
}

// Everything a change may write, so that "nothing was written" is one compare.
QStringList everything(const QString& path)
{
    Raw raw(path);
    QStringList out;
    for (const char* sql : {"SELECT group_concat(id||uid||rev||coalesce(deleted_at,'-')||hex(adif)) FROM contacts",
                            "SELECT group_concat(seq||uid||kind||fields) FROM changes",
                            "SELECT group_concat(op_id||seq) FROM applied_ops",
                            "SELECT value FROM meta WHERE key='head_seq'"}) {
        out << raw.one(QString::fromLatin1(sql)).toString();
    }
    for (const char* table : {"service_queue", "outbox"}) {
        const QString name = QString::fromLatin1(table);
        const bool there = raw.one("SELECT count(*) FROM sqlite_master WHERE name='" + name + "'").toInt() == 1;
        out << (there ? raw.one("SELECT count(*) FROM " + name).toString() : QStringLiteral("0"));
    }
    return out;
}

// Schema 1 as the first version of the logbook wrote it.
bool makeVersion1(const QString& path)
{
    Raw raw(path);
    bool ok = raw.run("CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                      "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)")
        && raw.run("CREATE INDEX contacts_time ON contacts(utc DESC,id DESC)")
        && raw.run("CREATE INDEX contacts_call ON contacts(callsign,utc)") && raw.run("PRAGMA user_version=1");
    for (int i = 0; i < 200; ++i) {
        const LogEntry e = entryOf(QStringLiteral("W%1QRA").arg(i));
        ok = ok && raw.run("INSERT INTO contacts(callsign,utc,band,mode,adif) VALUES(?,?,?,?,?)",
                           {e.call, e.timeOn.toSecsSinceEpoch(), e.band, e.mode, e.toAdifRecord().toUtf8()});
    }
    return ok;
}

} // namespace

class TestLogbookChanges : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        m_path = m_dir->filePath("station-logbook.sqlite");
    }
    void cleanup() { LogbookStore::setUpgradeFaultForTest({}); }

    void faultLeavesNothing_data()
    {
        QTest::addColumn<QString>("when");
        QTest::addColumn<bool>("device");
        QTest::newRow("history") << "INSERT ON changes" << false;
        QTest::newRow("upload queue") << "INSERT ON service_queue" << false;
        QTest::newRow("newest number") << "UPDATE ON meta" << false;
        QTest::newRow("list of applied sets") << "INSERT ON applied_ops" << false;
        QTest::newRow("waiting for the Core") << "INSERT ON outbox" << true;
    }
    void faultLeavesNothing()
    {
        QFETCH(QString, when);
        QFETCH(bool, device);
        const QString path = device ? m_dir->filePath("logbook-replicas/copy.sqlite") : m_path;
        LogbookStore store;
        QVERIFY(store.open(path));
        QCOMPARE(store.apply(setOf({add(QUuid::createUuid(), "W1QRA")}), kWavelog).status, Status::Applied);
        const QStringList before = everything(path);
        // The contact is written first, so each of these fails after it.
        Raw raw(path);
        QVERIFY(raw.run("CREATE TRIGGER fault BEFORE " + when + " BEGIN SELECT RAISE(ABORT,'fault'); END"));
        const ChangeSet set = setOf({add(QUuid::createUuid(), "K1ABC")});
        const ApplyResult failed = store.apply(set, kWavelog);
        QCOMPARE(failed.status, Status::Failed);
        QVERIFY(!failed.reason.isEmpty());
        QVERIFY2(!failed.reason.contains("fault"), qPrintable(failed.reason)); // SQLite's own words.
        QCOMPARE(everything(path), before);
        if (!when.contains("applied_ops")) {
            QCOMPARE(store.saveContact(entryOf("K2ABC"), false, kWavelog), LogbookStore::SaveResult::Error);
            QCOMPARE(everything(path), before);
        }
        // Without the fault the same set writes in every one of those places.
        QVERIFY(raw.run("DROP TRIGGER fault"));
        QCOMPARE(store.apply(set, kWavelog).status, Status::Applied);
        const QStringList after = everything(path);
        for (int i = 0; i < 4; ++i) { QVERIFY(after.at(i) != before.at(i)); }
        QCOMPARE(after.at(device ? 5 : 4), "2");
    }

    void fullDisk()
    {
        const QUuid uid = QUuid::createUuid();
        {
            const QStringList known = QSqlDatabase::connectionNames();
            LogbookStore store;
            QVERIFY(store.open(m_path));
            QStringList mine = QSqlDatabase::connectionNames();
            mine.removeIf([&known](const QString& name) { return known.contains(name); });
            QCOMPARE(mine.size(), 1);
            QCOMPARE(store.apply(setOf({add(uid, "W1QRA")})).status, Status::Applied);
            const QStringList before = everything(m_path);
            {
                QSqlQuery query(QSqlDatabase::database(mine.first(), false));
                QVERIFY(query.exec("PRAGMA max_page_count=1")); // SQLite raises this to the present size.
            }
            ContactChange large = add(QUuid::createUuid(), "K1ABC");
            large.fields["COMMENT"] = QString(100000, u'x');
            const ApplyResult full = store.apply(setOf({large}));
            QCOMPARE(full.status, Status::Failed);
            QCOMPARE(full.reason, "There is no room to save. The contact is not logged.");
            QCOMPARE(store.apply(setOf({edit(uid, 1, {{"COMMENT", QString(100000, u'x')}})})).reason,
                     "There is no room to save. Nothing was changed.");
            LogEntry entry = entryOf("K2ABC");
            entry.comment = QString(100000, u'x');
            QCOMPARE(store.saveContact(entry), LogbookStore::SaveResult::Error);
            QCOMPARE(store.error(), "There is no room to save. The contact is not logged.");
            QCOMPARE(everything(m_path), before);
        }
        LogbookStore again;
        QVERIFY(again.open(m_path));
        QCOMPARE(countOf(again), 1);
        QCOMPARE(again.apply(setOf({add(QUuid::createUuid(), "K1ABC")})).status, Status::Applied);
    }

    void sameSetTwice()
    {
        const QUuid uid = QUuid::createUuid();
        const ChangeSet first = setOf({add(uid, "K1ABC")});
        const ChangeSet same = setOf({edit(uid, 1, {{"NAME", "Alma"}})});
        qint64 headOfSame = 0;
        QStringList before;
        {
            LogbookStore store;
            QVERIFY(store.open(m_path));
            QCOMPARE(store.apply(first).headSeq, 1);
            // This one changes nothing, and is remembered all the same.
            const ApplyResult nothing = store.apply(same);
            QCOMPARE(nothing.status, Status::Applied);
            QCOMPARE(store.historyOf(uid).size(), 1);
            headOfSame = nothing.headSeq;
            QCOMPARE(store.apply(setOf({edit(uid, 1, {{"NAME", "Bruno"}})})).headSeq, 2);
            QCOMPARE(store.headSeq(), 2);
            before = everything(m_path);
            QCOMPARE(store.apply(first).status, Status::AlreadyApplied);
        }
        LogbookStore again;
        QVERIFY(again.open(m_path));
        ApplyResult result = again.apply(first);
        QCOMPARE(result.status, Status::AlreadyApplied);
        QCOMPARE(result.headSeq, 1);
        result = again.apply(same);
        QCOMPARE(result.status, Status::AlreadyApplied);
        QCOMPARE(result.headSeq, headOfSame);
        QCOMPARE(everything(m_path), before);
        QCOMPARE(again.contact(uid)->entry.name, "Bruno");
    }

    void editLeavesEveryOtherByte()
    {
        const QUuid uid = QUuid::createUuid();
        LogbookStore store;
        QVERIFY(store.open(m_path));
        QCOMPARE(store.apply(setOf({add(uid, "K1ABC")})).status, Status::Applied);
        // Odd spacing and letters, a type, a value with brackets, an empty
        // field, a field nobody knows, and a Latin-1 name of a town.
        const QByteArray head = "<APP_X_FIRST:3>a>b\r\n<call:5:S>K1ABC<TIME_ON:4>1200  ";
        const QByteArray tail = "<APP_X_NOTE:15><NAME:4>not one<EMPTY:0>\t<QTH:7>K\xf6ln XX <QSO_DATE:8>20261222<eor>\n";
        const QByteArray record = head + "<Name:4:S>Alma" + tail;
        Raw raw(m_path);
        const auto stored = [&raw] { return raw.one("SELECT adif FROM contacts").toByteArray(); };
        QVERIFY(raw.run("UPDATE contacts SET adif=?", {record}));

        const ChangeSet rename = setOf({edit(uid, 1, {{"NAME", QStringLiteral("Jürgen")}})});
        QCOMPARE(store.apply(rename).status, Status::Applied);
        QCOMPARE(stored(), head + "<Name:7:S>J\xc3\xbcrgen" + tail);
        QCOMPARE(store.contact(uid)->entry.name, QStringLiteral("Jürgen"));
        const LogChange change = store.historyOf(uid).last();
        QCOMPARE(change.fields.keys(), QStringList{"NAME"});
        QCOMPARE(change.fields.value("NAME"), qMakePair(QString("Alma"), QStringLiteral("Jürgen")));
        QCOMPARE(change.rev, 2);
        QCOMPARE(change.device, "Shack");

        QCOMPARE(store.undo(rename.opId, QUuid::createUuid(), LogDevice("Shack", "Shack")).status, Status::Applied);
        QCOMPARE(stored(), record);
        // A new field goes at the end of the record, and an empty value removes one.
        QCOMPARE(store.apply(setOf({edit(uid, 3, {{"STATE", "MA"}, {"name", ""}})})).status, Status::Applied);
        QByteArray expected = head + tail;
        expected.replace("<eor>", "<STATE:2>MA <eor>");
        QCOMPARE(stored(), expected);
        QCOMPARE(raw.one("SELECT state FROM contacts").toString(), "MA");
    }

    // Without this macOS says that a contact is on the disk while the disk
    // still holds it in its own memory.
    void savedMeansOnTheDisk()
    {
        QTemporaryDir dir;
        const QStringList before = QSqlDatabase::connectionNames();
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        int looked = 0;
        for (const QString& name : QSqlDatabase::connectionNames()) {
            if (before.contains(name)) { continue; }
            QSqlQuery query(QSqlDatabase::database(name, false));
            QVERIFY(query.exec("PRAGMA fullfsync") && query.next());
            QCOMPARE(query.value(0).toInt(), 1);
            ++looked;
        }
        QVERIFY(looked > 0);
    }

    void incompleteContactsAreRefused()
    {
        const QUuid uid = QUuid::createUuid();
        LogbookStore store;
        QVERIFY(store.open(m_path));
        QCOMPARE(store.apply(setOf({add(uid, "K1ABC")})).status, Status::Applied);
        const QStringList before = everything(m_path);
        const QString incomplete = "A contact needs a callsign and a valid date and time.";
        for (const auto& fields : {QMap<QString, QString>{{"CALL", ""}}, {{"QSO_DATE", "20261340"}}, {{"TIME_ON", "2561"}}}) {
            const ApplyResult result = store.apply(setOf({add(QUuid::createUuid(), "W1QRA"), edit(uid, 1, fields)}));
            QCOMPARE(result.status, Status::Refused);
            QCOMPARE(result.reason, incomplete);
            QCOMPARE(result.blocking, QVector<QUuid>{uid});
        }
        QCOMPARE(store.apply(setOf({{QUuid::createUuid(), LogAction::Add, 0, {{"CALL", "K1ABC"}}}})).reason, incomplete);
        QCOMPARE(store.apply(setOf({edit(uid, 1, {{"NAME:4>x<EOR", "x"}})})).status, Status::Refused);
        QCOMPARE(store.apply(setOf({edit(uid, 1, {{"COMMENT", QString(150000, u'x')}})})).reason,
                 "This contact is too large to save.");
        QCOMPARE(store.apply(setOf({edit(QUuid::createUuid(), 1, {{"NAME", "x"}})})).reason,
                 "That contact is not in this log.");
        ChangeSet nameless = setOf({edit(uid, 1, {{"NAME", "x"}})});
        nameless.opId = QUuid();
        QCOMPARE(store.apply(nameless).status, Status::Refused);
        QCOMPARE(everything(m_path), before);
    }

    void countryAndWorkedOutColumns()
    {
        const QUuid uid = QUuid::createUuid();
        const QString mark = QString::fromLatin1(ContactFields::kCountryCorrected);
        LogbookStore store;
        QVERIFY(store.open(m_path));
        QCOMPARE(store.apply(setOf({add(uid, "K1ABC")})).status, Status::Applied);
        Raw raw(m_path);
        const auto country = [&raw] { return raw.one("SELECT country FROM contacts").toString(); };
        const QString derived = country();
        QVERIFY(!derived.isEmpty() && derived != "Canada");

        // A service's opinion does not outrank cty.dat.
        ChangeSet service = setOf({edit(uid, 1, {{"COUNTRY", "Canada"}})});
        service.source = LogSource::Wavelog;
        QCOMPARE(store.apply(service).status, Status::Applied);
        QCOMPARE(country(), derived);
        // The operator confirming that same text is a correction.
        const ChangeSet correct = setOf({edit(uid, 2, {{"COUNTRY", "Canada"}})});
        QCOMPARE(store.apply(correct).status, Status::Applied);
        QCOMPARE(country(), "Canada");
        QCOMPARE(store.contact(uid)->field(mark), "Y");
        QCOMPARE(store.undo(correct.opId, QUuid::createUuid(), LogDevice("Shack", "Shack")).status, Status::Applied);
        QCOMPARE(country(), derived);
        QCOMPARE(store.contact(uid)->field(mark), "");
        QCOMPARE(store.apply(setOf({edit(uid, 4, {{"COUNTRY", "Canada"}})})).status, Status::Applied);
        QCOMPARE(store.apply(setOf({edit(uid, 5, {{"COUNTRY", ""}})})).status, Status::Applied);
        QCOMPARE(store.contact(uid)->field(mark), "");
        QCOMPARE(country(), derived);

        QCOMPARE(store.apply(setOf({edit(uid, 6, {{"CALL", "dl1abc"}, {"BAND", "40M"}, {"MODE", "CW"},
                                                  {"QSO_DATE", "20260101"}})})).status, Status::Applied);
        QCOMPARE(raw.one("SELECT callsign||' '||band||' '||mode_group||' '||utc FROM contacts").toString(),
                 QStringLiteral("DL1ABC 40m CW %1")
                     .arg(QDateTime(QDate(2026, 1, 1), QTime(12, 0), QTimeZone::utc()).toSecsSinceEpoch()));
        QCOMPARE(country(), "Fed. Rep. of Germany");
    }

    void deleteRestoreAndUndo()
    {
        const QUuid uid = QUuid::createUuid();
        LogbookStore store;
        QVERIFY(store.open(m_path));
        const ChangeSet logged = setOf({add(uid, "K1ABC")}, "Shack", "Logged K1ABC");
        QCOMPARE(store.apply(logged, kWavelog).status, Status::Applied);
        QCOMPARE(store.apply(setOf({add(QUuid::createUuid(), "W1QRA", 5)})).status, Status::Applied);
        const auto uploads = [&store] {
            LogbookStore::PendingUpload pending;
            return store.nextUpload(kWavelog, pending) ? pending.count : -1;
        };
        QCOMPARE(uploads(), 1);

        const auto isDeleted = [&](bool deleted) {
            QVector<LogbookStore::HistoryRow> worked;
            QVector<LogbookStore::Contact> found;
            int total = -1;
            return countOf(store) == (deleted ? 1 : 2) && countOf(store, true) == (deleted ? 1 : 0)
                && store.page("K1A", 0, 5, found, total, deleted) && total == 1 && found.first().entry.call == "K1ABC"
                && store.historySince(0, worked) && worked.size() == (deleted ? 1 : 2)
                && uploads() == (deleted ? 0 : 1) && store.contact(uid)->deletedAt.isValid() == deleted;
        };
        QVERIFY(isDeleted(false));
        QCOMPARE(store.apply(setOf({{uid, LogAction::Delete, 1, {}}})).status, Status::Applied);
        QVERIFY(isDeleted(true));
        // An edit that knows of the delete does not bring the contact back.
        const ApplyResult refused = store.apply(setOf({edit(uid, 2, {{"NAME", "x"}})}));
        QCOMPARE(refused.status, Status::Refused);
        QCOMPARE(refused.reason, "K1ABC is in Deleted. Restore it before changing it.");
        const ChangeSet restore = setOf({{uid, LogAction::Restore, 2, {}}});
        QCOMPARE(store.apply(restore).status, Status::Applied);
        QVERIFY(isDeleted(false));
        QCOMPARE(store.undo(restore.opId, QUuid::createUuid(), LogDevice("Shack", "Shack")).status, Status::Applied);
        QVERIFY(isDeleted(true));
        QVERIFY(store.exportAdif(m_dir->filePath("out.adi")));
        QCOMPARE(AdifLog::read(m_dir->filePath("out.adi")).size(), 1);
        QCOMPARE(store.contact(uid)->rev, 4);

        // Undoing the add, undoing that, and undoing the add once more.
        QCOMPARE(store.apply(setOf({{uid, LogAction::Restore, 4, {}}}, "Shack", "x")).status, Status::Applied);
        const QUuid other = QUuid::createUuid();
        const ChangeSet second = setOf({add(other, "K2ABC", 9)}, "Shack", "Logged K2ABC");
        QCOMPARE(store.apply(second).status, Status::Applied);
        const QUuid undo1 = QUuid::createUuid();
        const QUuid undo2 = QUuid::createUuid();
        const QUuid undo3 = QUuid::createUuid();
        QCOMPARE(store.undo(second.opId, undo1, LogDevice("Phone", "Phone")).status, Status::Applied);
        QVERIFY(store.contact(other)->deletedAt.isValid());
        QCOMPARE(store.historyOf(other).last().undoes, second.opId);
        QCOMPARE(store.historyOf(other).last().title, "Undid: Logged K2ABC");
        QCOMPARE(store.undo(second.opId, QUuid::createUuid(), LogDevice("Phone", "Phone")).reason, "This was already undone.");
        QCOMPARE(store.undo(undo1, undo2, LogDevice("Phone", "Phone")).status, Status::Applied);
        QVERIFY(!store.contact(other)->deletedAt.isValid());
        QCOMPARE(store.historyOf(other).last().title, "Redid: Logged K2ABC");
        QCOMPARE(store.undo(second.opId, undo3, LogDevice("Phone", "Phone")).status, Status::Applied);
        QVERIFY(store.contact(other)->deletedAt.isValid());
        QCOMPARE(store.undo(second.opId, undo3, LogDevice("Phone", "Phone")).status, Status::AlreadyApplied);
        QCOMPARE(store.undo(QUuid::createUuid(), QUuid::createUuid(), LogDevice("Phone", "Phone")).reason, "There is nothing to undo.");
    }

    void undoStopsAtALaterChange()
    {
        const QUuid a = QUuid::createUuid();
        const QUuid b = QUuid::createUuid();
        const QUuid c = QUuid::createUuid();
        LogbookStore store;
        QVERIFY(store.open(m_path));
        QCOMPARE(store.apply(setOf({add(a, "W1QRA", 1), add(b, "K1ABCD", 5), add(c, "K2ABC", 9)})).status, Status::Applied);
        const ChangeSet many = setOf({edit(a, 1, {{"COMMENT", "Field Day"}}), edit(b, 1, {{"COMMENT", "Field Day"}}),
                                      edit(c, 1, {{"COMMENT", "Field Day"}})}, "Shack", "Edited 3 contacts");
        QCOMPARE(store.apply(many).status, Status::Applied);
        // Another detail of one contact in the group is enough.
        const ChangeSet later = setOf({edit(b, 2, {{"NAME", "Bruno"}})}, "Phone", "Edited K1ABCD");
        QCOMPARE(store.apply(later).status, Status::Applied);

        const QString reason = "K1ABCD was changed after this. Undo that change first.";
        const QStringList before = everything(m_path);
        const QUuid refusedOp = QUuid::createUuid();
        const ApplyResult refused = store.undo(many.opId, refusedOp, LogDevice("Shack", "Shack"));
        QCOMPARE(refused.status, Status::Refused);
        QCOMPARE(refused.blocking, QVector<QUuid>{b});
        QCOMPARE(refused.reason, reason);
        QCOMPARE(everything(m_path), before);

        QVector<LogGroup> groups = store.groups(0, 10);
        QCOMPARE(groups.size(), 3);
        QCOMPARE(groups.at(0).title, "Edited K1ABCD");
        QCOMPARE(groups.at(0).device, "Phone");
        QCOMPARE(groups.at(0).cannotUndo, "");
        QCOMPARE(groups.at(1).groupId, many.opId);
        QCOMPARE(groups.at(1).contacts, 3);
        QCOMPARE(groups.at(1).cannotUndo, reason);
        QCOMPARE(groups.at(2).cannotUndo, "W1QRA and 2 others were changed after this. Undo those changes first.");
        QCOMPARE(store.groups(1, 1).first().groupId, many.opId);

        // Doing as the reason says works, though undoing is itself a change.
        // The refused undo may be sent again unchanged.
        const QUuid undoLater = QUuid::createUuid();
        QCOMPARE(store.undo(later.opId, undoLater, LogDevice("Phone", "Phone")).status, Status::Applied);
        QCOMPARE(store.groups(1, 1).first().undone, true);
        QCOMPARE(store.undo(many.opId, refusedOp, LogDevice("Shack", "Shack")).status, Status::Applied);
        for (const QUuid& uid : {a, b, c}) { QCOMPARE(store.contact(uid)->entry.comment, ""); }
        QCOMPARE(store.contact(b)->entry.name, "Alma");
        // Bringing the later change back now would mix the two.
        QCOMPARE(store.undo(undoLater, QUuid::createUuid(), LogDevice("Phone", "Phone")).blocking, QVector<QUuid>{b});
        QCOMPARE(store.undo(refusedOp, QUuid::createUuid(), LogDevice("Shack", "Shack")).status, Status::Applied);
        QCOMPARE(store.contact(c)->entry.comment, "Field Day");
        QCOMPARE(store.undo(undoLater, QUuid::createUuid(), LogDevice("Phone", "Phone")).status, Status::Applied);
        QCOMPARE(store.contact(b)->entry.name, "Bruno");
        QCOMPARE(store.undo(many.opId, QUuid::createUuid(), LogDevice("Shack", "Shack")).reason, reason);
    }

    void groupOfSeveralSets()
    {
        const QUuid a = QUuid::createUuid();
        const QUuid b = QUuid::createUuid();
        const QUuid group = QUuid::createUuid();
        LogbookStore store;
        QVERIFY(store.open(m_path));
        ChangeSet first = setOf({add(a, "W1QRA", 1)}, "Shack", "Imported contacts");
        ChangeSet second = setOf({add(b, "K1ABC", 5), edit(a, 1, {{"NAME", "Bruno"}})});
        ChangeSet late = setOf({add(QUuid::createUuid(), "K2ABC", 9)});
        first.groupId = second.groupId = late.groupId = group;
        QCOMPARE(store.apply(first).status, Status::Applied);
        QCOMPARE(store.apply(second).status, Status::Applied);
        QCOMPARE(store.groups(0, 10).size(), 1);
        QCOMPARE(store.groups(0, 10).first().contacts, 2);
        // A set that names what it undoes is the same as undo().
        ChangeSet undo = setOf({});
        undo.undoes = group;
        QCOMPARE(store.apply(undo).status, Status::Applied);
        QCOMPARE(countOf(store), 0);
        QCOMPARE(countOf(store, true), 2);
        // The rest of an import that was undone meanwhile is not added.
        QCOMPARE(store.apply(late).status, Status::Refused);
        ChangeSet joined = setOf({add(QUuid::createUuid(), "K2ABC", 9)});
        joined.groupId = undo.opId;
        QCOMPARE(store.apply(joined).status, Status::Refused);
        // Nor can an undo be made its own group, or join another.
        ChangeSet knot = setOf({});
        knot.undoes = undo.opId;
        knot.groupId = undo.opId;
        QCOMPARE(store.apply(knot).status, Status::Refused);
        knot.groupId = group;
        QCOMPARE(store.apply(knot).status, Status::Refused);
        QCOMPARE(store.undo(undo.opId, QUuid::createUuid(), LogDevice("Shack", "Shack")).status, Status::Applied);
        QCOMPARE(store.contact(a)->entry.name, "Bruno");
        QCOMPARE(countOf(store), 2);
        QCOMPARE(store.apply(late).status, Status::Applied);
    }

    void twoDevicesChangedOneContact()
    {
        const QUuid uid = QUuid::createUuid();
        LogbookStore store;
        QVERIFY(store.open(m_path));
        QCOMPARE(store.apply(setOf({add(uid, "K1ABC")})).status, Status::Applied);
        // Each was made knowing only the first revision.
        QCOMPARE(store.apply(setOf({edit(uid, 1, {{"QTH", "Mockford"}, {"NAME", "Bruno"}})}, "Phone")).status, Status::Applied);
        const ChangeSet last = setOf({edit(uid, 1, {{"COMMENT", "Loud"}, {"NAME", "Celia"}})}, "Tablet");
        QCOMPARE(store.apply(last).status, Status::Applied);
        LogContact now = *store.contact(uid);
        QCOMPARE(now.entry.qth, "Mockford");
        QCOMPARE(now.entry.comment, "Loud");
        QCOMPARE(now.entry.name, "Celia");
        QCOMPARE(store.historyOf(uid).last().fields.value("NAME"), qMakePair(QString("Bruno"), QString("Celia")));
        QCOMPARE(store.undo(last.opId, QUuid::createUuid(), LogDevice("Tablet", "Tablet")).status, Status::Applied);
        QCOMPARE(store.contact(uid)->entry.name, "Bruno");
        const QVector<LogChange> recent = store.changesSince(1, 2);
        QCOMPARE(recent.size(), 2);
        QCOMPARE(recent.first().seq, 2);
        QCOMPARE(recent.first().device, "Phone");
    }

    void oneDeviceDeletedAnotherEdited()
    {
        const QUuid uid = QUuid::createUuid();
        LogbookStore store;
        QVERIFY(store.open(m_path));
        const ChangeSet logged = setOf({add(uid, "K1ABC")});
        QCOMPARE(store.apply(logged).status, Status::Applied);
        QCOMPARE(store.apply(setOf({{uid, LogAction::Delete, 1, {}}}, "Phone")).status, Status::Applied);
        const ChangeSet late = setOf({edit(uid, 1, {{"NAME", "Bruno"}})}, "Tablet", "Edited K1ABC");
        QCOMPARE(store.apply(late).status, Status::Applied);
        QCOMPARE(countOf(store), 1);
        QCOMPARE(store.contact(uid)->entry.name, "Bruno");
        QCOMPARE(store.historyOf(uid).last().action, LogAction::Restore);
        QCOMPARE(store.historyOf(uid).last().title,
                 "Put back in the log with this change, which was made before the delete was known");

        // The other way round: the delete arrives after an edit it did not know.
        const ChangeSet lateDelete = setOf({{uid, LogAction::Delete, 2, {}}}, "Phone", "Deleted K1ABC");
        ApplyResult kept = store.apply(lateDelete);
        for (int i = 0; i < 2; ++i) {
            QCOMPARE(kept.status, Status::Kept);
            QCOMPARE(kept.blocking, QVector<QUuid>{uid});
            QCOMPARE(kept.reason, "Kept in the log. Another device had changed it before this delete arrived");
            kept = store.apply(lateDelete); // The answer was lost.
        }
        QCOMPARE(countOf(store), 1);
        QCOMPARE(store.contact(uid)->rev, 3);
        QCOMPARE(store.historyOf(uid).size(), 4);
        const LogChange note = store.historyOf(uid).last();
        QCOMPARE(note.title, "Kept in the log. Another device had changed it before this delete arrived");
        QVERIFY(note.fields.isEmpty());
        QCOMPARE(store.groups(0, 1).first().cannotUndo, "There is nothing to undo.");
        // That entry changed nothing, so it does not stand in the way.
        QCOMPARE(store.undo(late.opId, QUuid::createUuid(), LogDevice("Tablet", "Tablet")).status, Status::Applied);
        QVERIFY(store.contact(uid)->deletedAt.isValid());
        QCOMPARE(store.contact(uid)->entry.name, "Alma");

        // A device's own edit is no reason to keep what it then deletes, and
        // neither is having been logged elsewhere.
        const QUuid own = QUuid::createUuid();
        QCOMPARE(store.apply(setOf({add(own, "K2ABC", 9)}, "Shack")).status, Status::Applied);
        QCOMPARE(store.apply(setOf({edit(own, 1, {{"NAME", "Bruno"}})}, "Phone")).status, Status::Applied);
        QCOMPARE(store.apply(setOf({{own, LogAction::Delete, 0, {}}}, "Phone")).status, Status::Applied);
        QVERIFY(store.contact(own)->deletedAt.isValid());
    }

    void version1Writers()
    {
        const LogEntry entry = entryOf("K1ABC");
        const QUuid uid = LogbookSchema::identityFor(entry.toAdifRecord().toUtf8());
        LogbookStore core, device;
        QVERIFY(core.open(m_path));
        QVERIFY(device.open(m_dir->filePath("logbook-replicas/copy.sqlite")));
        QCOMPARE(device.saveContact(entry), LogbookStore::SaveResult::Saved);
        QCOMPARE(device.historyOf(uid).size(), 1);
        QJsonObject packet, reply;
        QVERIFY(device.request(packet));
        QVERIFY(core.exchange(packet, reply, kWavelog));
        QCOMPARE(core.historyOf(uid).size(), 1);
        const LogChange added = core.historyOf(uid).first();
        QCOMPARE(added.action, LogAction::Add);
        QCOMPARE(added.source, LogSource::OldDevice);
        QCOMPARE(added.fields.value("CALL"), qMakePair(QString(), QString("K1ABC")));

        // Deleted on the Core, then sent again because the answer was lost.
        QCOMPARE(core.apply(setOf({{uid, LogAction::Delete, 1, {}}})).status, Status::Applied);
        const qint64 head = core.headSeq();
        QVERIFY(core.exchange(packet, reply, kWavelog));
        QCOMPARE(reply["added"].toInt(), 0);
        QVERIFY(reply["rows"].toArray().isEmpty());
        QCOMPARE(countOf(core), 0);
        QCOMPARE(core.headSeq(), head);
        // The operator logging it again is another matter.
        qint64 saved = 0;
        QCOMPARE(core.saveContact(entry, false, {}, &saved), LogbookStore::SaveResult::Saved);
        QCOMPARE(saved, core.contact(uid)->id);
        QCOMPARE(countOf(core), 1);
        QCOMPARE(core.saveContact(entry), LogbookStore::SaveResult::Identical);

        // An edit leaves the record in another order than an export writes.
        QCOMPARE(core.apply(setOf({edit(uid, 3, {{"STATE", "MA"}, {"NAME", "Alma"}})})).status, Status::Applied);
        const QString file = m_dir->filePath("out.adi");
        QVERIFY(core.exportAdif(file));
        LogbookStore::ImportResult result;
        QVERIFY(core.importAdif(file, result));
        QCOMPARE(result.duplicates, 1);
        QCOMPARE(result.inserted, 0);
        QCOMPARE(countOf(core), 1);
        // A contact deleted on a device before it was sent is not sent.
        QCOMPARE(device.undo(device.groups(0, 1).first().groupId, QUuid::createUuid(), "Phone").status, Status::Applied);
        QVERIFY(device.request(packet));
        QVERIFY(packet["rows"].toArray().isEmpty());
    }

    void logThatCouldNotBeUpgraded()
    {
        QVERIFY(makeVersion1(m_path));
        const QUuid old = LogbookSchema::identityFor(entryOf("W7QRA").toAdifRecord().toUtf8());
        LogbookStore::setUpgradeFaultForTest([](int step) { return step == LogbookSchema::BeforeCommit; });
        LogbookStore store;
        QVERIFY(store.open(m_path));
        QVERIFY(store.readAndAddOnly());
        const ChangeSet logged = setOf({add(QUuid::createUuid(), "K1ABC")});
        QCOMPARE(store.apply(logged, kWavelog).status, Status::Applied);
        QCOMPARE(store.apply(logged, kWavelog).status, Status::AlreadyApplied);
        QCOMPARE(countOf(store), -1); // More than one page of 100.
        QCOMPARE(countOf(store, true), 0);
        QCOMPARE(store.contact(old)->entry.call, "W7QRA");
        QVERIFY(store.groups(0, 10).isEmpty());
        const QString cannot = "Contacts can be added to this logbook, but not changed, until it is upgraded.";
        for (const LogAction action : {LogAction::Edit, LogAction::Delete, LogAction::Restore}) {
            const ApplyResult refused =
                store.apply(setOf({add(QUuid::createUuid(), "K9ABC"), {old, action, 1, {{"NAME", "x"}}}}));
            QCOMPARE(refused.status, Status::Refused);
            QCOMPARE(refused.reason, cannot);
        }
        QCOMPARE(store.undo(logged.opId, QUuid::createUuid(), LogDevice("Shack", "Shack")).status, Status::Refused);
        Raw raw(m_path);
        QCOMPARE(raw.one("PRAGMA user_version").toInt(), 1);
        QCOMPARE(raw.one("SELECT count(*) FROM contacts").toInt(), 201);
        QCOMPARE(raw.one("SELECT count(*) FROM wavelog_pending").toInt(), 1);
        // Once it is upgraded, contacts from before have no history.
        LogbookStore::setUpgradeFaultForTest({});
        LogbookStore later;
        QVERIFY(later.open(m_path));
        QVERIFY(later.contact(old));
        QVERIFY(later.historyOf(old).isEmpty());
        // The window that was open all along can now change contacts too.
        QCOMPARE(store.apply(setOf({edit(old, 1, {{"NAME", "Bruno"}})})).status, Status::Applied);
        QCOMPARE(later.historyOf(old).size(), 1);
    }

    void damagedLogRefusesEveryChange()
    {
        QVERIFY(makeVersion1(m_path));
        QFile file(m_path);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.seek(file.size() - 4096));
        QCOMPARE(file.write(QByteArray(4096, '\x5a')), 4096);
        file.close();
        LogbookStore store;
        QVERIFY(store.open(m_path));
        QVERIFY(store.damaged());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray before = file.readAll();
        file.close();
        const ApplyResult refused = store.apply(setOf({add(QUuid::createUuid(), "K1ABC")}));
        QCOMPARE(refused.status, Status::Refused);
        QVERIFY(!refused.reason.isEmpty());
        QCOMPARE(refused.reason, store.upgradeNotice());
        QCOMPARE(store.undo(QUuid::createUuid(), QUuid::createUuid(), LogDevice("Shack", "Shack")).reason, store.upgradeNotice());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), before);
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_path;
};

QTEST_GUILESS_MAIN(TestLogbookChanges)
#include "tst_logbook_changes.moc"
