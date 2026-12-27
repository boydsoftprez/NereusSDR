// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of a backup saved as ADIF.
//
// A paired computer saves a backup of the Core's log as a file, over the
// loopback link, and neither the log nor the backup is different after it.
#include "LogbookDevices.h"

#include "core/logbook/LogFiles.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookSchema.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogExporter.h"
#include "gui/logbook/panels/BackupsPanel.h"

#include <QAbstractButton>
#include <QCryptographicHash>
#include <QLabel>

using namespace NereusSDR;
using namespace NereusSDR::Test;

namespace {

constexpr int kContacts = 700;

QByteArray bytesOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
QByteArray hashOf(const QString& path) { return QCryptographicHash::hash(bytesOf(path), QCryptographicHash::Sha256); }

QAbstractButton* button(const QWidget& in, const char* name)
{
    for (QAbstractButton* const one : in.findChildren<QAbstractButton*>(QLatin1String(name))) {
        if (one->isVisibleTo(&in)) { return one; }
    }
    return nullptr;
}
QString said(const QWidget& in)
{
    QStringList out;
    for (const QLabel* const label : in.findChildren<QLabel*>()) {
        if (label->isVisibleTo(&in)) { out << label->text(); }
    }
    return out.join(u'\n');
}

// A Core with a backup of many contacts and a log that has changed since.
struct Bench {
    LogbookCore core;
    QString backup;
    QVector<QByteArray> held; // By the backup, in its order.

    bool fill()
    {
        QVector<ContactChange> adds;
        for (int i = 0; i < kContacts; ++i) {
            QMap<QString, QString> fields = logbookFields(QStringLiteral("K%1ABC").arg(i), i * 60);
            fields.insert("NAME", i % 3 == 0 ? QStringLiteral("Jürgen \"%1\"").arg(i) : QStringLiteral("Op %1").arg(i));
            fields.insert("APP_INVENTED_FIELD", QStringLiteral("kept %1").arg(i));
            if (i % 50 == 0) { fields.insert("COMMENT", QString(9000, u'x')); }
            adds.append({QUuid::createUuid(), LogAction::Add, 0, fields});
        }
        if (core.apply(logbookSet(adds)).status != ApplyResult::Status::Applied) { return false; }
        // One in Deleted is not in the file.
        if (core.apply(logbookSet({{adds.at(5).uid, LogAction::Delete, 1, {}}})).status != ApplyResult::Status::Applied) { return false; }
        std::optional<QString> reason;
        core.logbook.backups()->make(&core.model, [&reason](const QString& why) { reason = why; });
        if (!QTest::qWaitFor([&reason] { return reason.has_value(); }, kLogbookWaitMs) || !reason->isEmpty()) { return false; }
        const QString folder = core.logbook.places().backupFolder;
        for (const QString& name : QDir(folder).entryList({"logbook-*-asked-*.sqlite"})) { backup = QDir(folder).filePath(name); }
        LogbookSchema::readCopy(backup, [this](const QUuid&, const QByteArray& adif) {
            held.append(adif.trimmed() + "\n");
            return true;
        }, nullptr);
        // The log goes on.
        return core.apply(logbookSet({{adds.at(6).uid, LogAction::Edit, 1, {{"NAME", "Later"}}},
                                      {QUuid::createUuid(), LogAction::Add, 0, logbookFields("W1AW", 7)}})).status
            == ApplyResult::Status::Applied;
    }
};

} // namespace

class TestLogbookBackupFile : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }

    void everyContactOfTheBackup()
    {
        Bench bench;
        QVERIFY(bench.fill());
        QCOMPARE(bench.held.size(), kContacts - 1);
        LogbookDevice laptop(bench.core, "Laptop");
        laptop.open();
        QVERIFY(laptop.connect());
        QVERIFY(laptop.inStep());
        const QByteArray before = hashOf(bench.backup);
        const qint64 head = bench.core.head();
        const auto log = contactsIn(bench.core.logPath);

        QTemporaryDir out;
        QString file = out.filePath("saved.adi");
        QString suggested;
        int choices = 0;
        BackupsPanel panel(laptop.log.get(), nullptr, nullptr, {}, [&](QWidget*, const QString& name) {
            suggested = name;
            ++choices;
            return file;
        });
        panel.resize(560, 500);
        panel.show();
        // The panel makes its rows anew, so the button is not always there.
        const auto canSave = [&panel] {
            const QAbstractButton* const save = button(panel, "backupSave");
            return save && save->isEnabled();
        };
        const auto open = [&] {
            // Not the empty weekly one, made as the log was opened.
            const auto asked = [&panel]() -> QAbstractButton* {
                for (QAbstractButton* const look : panel.findChildren<QAbstractButton*>("backupLookAt")) {
                    if (look->isVisibleTo(&panel) && said(*look->parentWidget()).contains("You asked")) { return look; }
                }
                return nullptr;
            };
            QTRY_VERIFY_WITH_TIMEOUT(asked(), kLogbookWaitMs);
            asked()->click();
        };
        open();
        laptop.sent.clear();
        QTRY_VERIFY_WITH_TIMEOUT(canSave(), kLogbookWaitMs);
        button(panel, "backupSave")->click();
        QVERIFY2(QTest::qWaitFor([&] { return said(panel).contains("Saved 699 contacts to "); }, kLogbookWaitMs), qPrintable(said(panel)));
        QVERIFY(suggested.startsWith("logbook-backup-20") && suggested.endsWith(".adi"));
        QVERIFY2(laptop.sent.size() >= kContacts / LogbookStore::kBatch, qPrintable(QString::number(laptop.sent.size())));
        QByteArray wanted = LogFiles::adifHeader();
        for (const QByteArray& record : std::as_const(bench.held)) { wanted += record; }
        QVERIFY(bytesOf(file) == wanted);

        // Closing the file dialog writes nothing and says nothing went wrong.
        file.clear();
        QTRY_VERIFY_WITH_TIMEOUT(canSave(), kLogbookWaitMs);
        button(panel, "backupSave")->click();
        QTRY_COMPARE_WITH_TIMEOUT(choices, 2, kLogbookWaitMs);
        QTRY_VERIFY(canSave());
        QVERIFY(!said(panel).contains("Nothing was saved"));
        // A log or a backup is never written over.
        file = bench.backup;
        QTRY_VERIFY_WITH_TIMEOUT(canSave(), kLogbookWaitMs);
        button(panel, "backupSave")->click();
        QVERIFY2(QTest::qWaitFor([&] { return said(panel).contains("That is a logbook or a backup of one."); }, kLogbookWaitMs), qPrintable(said(panel)));

        QCOMPARE(hashOf(bench.backup), before);
        QCOMPARE(bench.core.head(), head);
        QCOMPARE(contactsIn(bench.core.logPath), log);

        // Damaged: it says so, and the file that is there stays.
        QFile damage(bench.backup);
        QVERIFY(damage.open(QIODevice::ReadWrite));
        QVERIFY(damage.seek(damage.size() / 2));
        damage.write(QByteArray(20000, '\x5a'));
        damage.close();
        file = out.filePath("saved.adi");
        QTRY_VERIFY_WITH_TIMEOUT(canSave(), kLogbookWaitMs);
        button(panel, "backupSave")->click();
        QVERIFY2(QTest::qWaitFor([&] { return said(panel).contains("Nothing was saved. This backup is damaged"); }, kLogbookWaitMs), qPrintable(said(panel)));
        QCOMPARE(choices, 3);
        QVERIFY(bytesOf(file) == wanted);
    }

    // The operator may pick any file, also through the system's question whether
    // to replace it.
    void anExportSparesABackup()
    {
        Bench bench;
        QVERIFY(bench.fill());
        LogbookDevice laptop(bench.core, "Laptop");
        laptop.open();
        const QByteArray before = hashOf(bench.backup);
        std::optional<ApplyResult> logged;
        laptop.log->apply(logbookSet({{QUuid::createUuid(), LogAction::Add, 0, logbookFields("W1AW")}}),
                          [&logged](const ApplyResult& result) { logged = result; });
        QTRY_VERIFY(logged.has_value());
        std::optional<QString> said;
        LogExporter::Job job;
        job.path = bench.backup;
        LogExporter::run(laptop.log.get(), &bench.core.model, job, [&said](bool ok, const QString& words) {
            said = QString(ok ? "yes " : "no ") + words;
        });
        QTRY_VERIFY_WITH_TIMEOUT(said.has_value(), kLogbookWaitMs);
        QCOMPARE(*said, "no That is a logbook or a backup of one. Choose another file.");
        QCOMPARE(hashOf(bench.backup), before);
    }

    // The Core has another log than the one these computers copied. What only
    // they still have is the operator's to say, and comes back in one change.
    void contactsThatOnlyDevicesHave()
    {
        LogbookCore core;
        QVector<ContactChange> log;
        for (int i = 0; i < 6; ++i) { log.append({QUuid::createUuid(), LogAction::Add, 0, logbookFields(QStringLiteral("W1%1QRA").arg(QChar(u'A' + i)), i * 3600)}); }
        QCOMPARE(core.apply(logbookSet(log)).status, ApplyResult::Status::Applied);
        LogbookDevice laptop(core, "Laptop");
        LogbookDevice desktop(core, "Desktop");
        for (LogbookDevice* const one : {&laptop, &desktop}) {
            one->open();
            QVERIFY(one->connect());
            QVERIFY(one->inStep());
            one->disconnect();
        }
        // Deleted there since, which the devices have not heard.
        QCOMPARE(core.apply(logbookSet({{log.at(5).uid, LogAction::Delete, 1, {}}})).status, ApplyResult::Status::Applied);
        {
            RawLog raw(core.logPath);
            QVERIFY(raw.run("UPDATE meta SET value='another' WHERE key='book'"));
            QVERIFY(raw.run("DELETE FROM contacts WHERE callsign IN('W1AQRA','W1BQRA','W1CQRA')"));
        }
        // Logged again by hand, so it is there under another identity.
        QCOMPARE(core.apply(logbookSet({{QUuid::createUuid(), LogAction::Add, 0, logbookFields("W1CQRA", 2 * 3600 + 60)}})).status,
                 ApplyResult::Status::Applied);
        const qint64 head = core.head();
        const auto offered = [](const LogbookDevice& device) { return device.log->document().value("onlyHere").toInt(); };
        for (LogbookDevice* const one : {&laptop, &desktop}) {
            QVERIFY(one->connect());
            QVERIFY(one->inStep());
            QTRY_COMPARE_WITH_TIMEOUT(offered(*one), 2, kLogbookWaitMs);
            QCOMPARE(one->notices.size(), 1);
            QVERIFY2(one->notices.first().contains("2 contacts are only in that copy."), qPrintable(one->notices.first()));
        }
        QCOMPARE(core.head(), head); // Not without a yes.

        BackupsPanel panel(laptop.log.get(), nullptr, nullptr);
        panel.resize(560, 500);
        panel.show();
        QTRY_VERIFY(button(panel, "onlyHereLeave"));
        QTRY_VERIFY(said(panel).contains("W1AQRA, W1BQRA"));
        QVERIFY(said(panel).contains("2 contacts are only on this computer."));
        button(panel, "onlyHereLeave")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!button(panel, "onlyHereAdd"), kLogbookWaitMs);
        QCOMPARE(offered(laptop), 0);
        QTRY_VERIFY(button(panel, "backupsSaidUndo"));
        button(panel, "backupsSaidUndo")->click();
        QTRY_VERIFY_WITH_TIMEOUT(button(panel, "onlyHereAdd"), kLogbookWaitMs);
        QCOMPARE(core.head(), head);

        QTRY_VERIFY(button(panel, "onlyHereAdd")->isEnabled());
        button(panel, "onlyHereAdd")->click();
        QTRY_VERIFY_WITH_TIMEOUT(said(panel).contains("Added 2 contacts to the log."), kLogbookWaitMs);
        QVERIFY(laptop.inStep());
        QVERIFY(desktop.inStep());
        const auto has = [&core](const QUuid& uid) {
            return inLog<bool>(*core.logbook.worker(), [uid](LogbookStore& store) {
                const auto contact = store.contact(uid);
                return contact && !contact->deletedAt.isValid();
            });
        };
        // The same contacts, with the names they had.
        QVERIFY(has(log.at(0).uid) && has(log.at(1).uid));
        QVERIFY(!has(log.at(2).uid) && !has(log.at(5).uid));
        QTRY_COMPARE_WITH_TIMEOUT(offered(desktop), 0, kLogbookWaitMs); // Nobody is asked twice.
        const auto groups = inLog<QVector<LogGroup>>(*core.logbook.worker(), [](LogbookStore& store) { return store.groups(0, 1); });
        QCOMPARE(groups.first().contacts, 2);
        QCOMPARE(groups.first().title, "Added 2 contacts from this computer's older copy");

        button(panel, "backupsSaidUndo")->click();
        QTRY_VERIFY_WITH_TIMEOUT(said(panel).contains("Undone."), kLogbookWaitMs);
        QVERIFY(laptop.inStep());
        QVERIFY(!has(log.at(0).uid) && !has(log.at(1).uid));
        QTest::qWait(100);
        QCOMPARE(offered(laptop), 0);
        QCOMPARE(offered(desktop), 0);
    }

    // They are added for the log and not for the panel, as one change.
    void contactsThatOnlyADeviceHasGoInWithoutThePanel()
    {
        constexpr int kOnly = 150;
        LogbookCore core;
        QVector<ContactChange> log{{QUuid::createUuid(), LogAction::Add, 0, logbookFields("W1AQRA", 0)}};
        for (int i = 0; i < kOnly; ++i) { log.append({QUuid::createUuid(), LogAction::Add, 0, logbookFields(QStringLiteral("K%1QRB").arg(i), (i + 1) * 3600)}); }
        QCOMPARE(core.apply(logbookSet(log)).status, ApplyResult::Status::Applied);
        LogbookDevice laptop(core, "Laptop");
        laptop.open();
        QVERIFY(laptop.connect());
        QVERIFY(laptop.inStep());
        laptop.disconnect();
        {
            RawLog raw(core.logPath);
            QVERIFY(raw.run("UPDATE meta SET value='another' WHERE key='book'"));
            QVERIFY(raw.run("DELETE FROM contacts WHERE callsign LIKE 'K%'"));
        }
        QVERIFY(laptop.connect());
        QVERIFY(laptop.inStep());
        const auto offered = [&laptop] { return laptop.log->document().value("onlyHere").toInt(); };
        QTRY_COMPARE_WITH_TIMEOUT(offered(), kOnly, kLogbookWaitMs);
        const auto there = [&core] { return inLog<qint64>(*core.logbook.worker(), [](LogbookStore& store) { return store.page({}, {}, 0, -1).rows.size(); }); };
        {
            BackupsPanel panel(laptop.log.get(), nullptr, nullptr);
            panel.show();
            QTRY_VERIFY(button(panel, "onlyHereAdd") && button(panel, "onlyHereAdd")->isEnabled());
            button(panel, "onlyHereAdd")->click();
        } // Closed before the first of them was read.
        LogWork* const work = LogWork::of(laptop.log.get());
        QTRY_COMPARE_WITH_TIMEOUT(work->untold().words, "Added 150 contacts to the log.", kLogbookWaitMs);
        QVERIFY(laptop.inStep());
        QCOMPARE(there(), kOnly + 1);
        QTRY_COMPARE_WITH_TIMEOUT(offered(), 0, kLogbookWaitMs);
        const auto groups = inLog<QVector<LogGroup>>(*core.logbook.worker(), [](LogbookStore& store) { return store.groups(0, 1); });
        QCOMPARE(groups.first().contacts, kOnly);
        work->undo();
        QTRY_COMPARE_WITH_TIMEOUT(work->untold().words, "Undone.", kLogbookWaitMs);
        QVERIFY(laptop.inStep());
        QCOMPARE(there(), 1);
    }

    void anotherCore()
    {
        LogbookCore core;
        LogbookDevice laptop(core, "Laptop");
        laptop.open();
        QVERIFY(laptop.connect());
        QVERIFY(laptop.inStep());
        const auto ask = [&laptop](const QString& action, const QString& id) {
            return laptop.ask({{"type", "backup"}, {"action", action}, {"id", id}});
        };
        // What the panel takes for a Core that needs an update.
        QVERIFY(ask("not-known-here", {}).value("unknown").toBool());
        const QJsonObject gone = ask("contacts", "../station-logbook");
        QVERIFY(!gone.value("ok").toBool() && !gone.value("unknown").toBool());
        QVERIFY(gone.value("reason").toString().contains("no longer there"));
    }
};

QTEST_MAIN(TestLogbookBackupFile)
#include "tst_logbook_backup_file.moc"
