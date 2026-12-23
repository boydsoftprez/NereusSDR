// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of a backup saved as ADIF.
//
// A paired computer saves a backup of the Core's log as a file, over the
// loopback link, and neither the log nor the backup is different after it.
#include "LogbookDevices.h"

#include "core/logbook/LogFiles.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookSchema.h"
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
