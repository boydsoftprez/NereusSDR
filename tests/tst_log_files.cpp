// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station log file tests.
#include "core/AdifLog.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogFiles.h"

#include <QBuffer>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;

namespace {

QByteArray invented()
{
    QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/invented.adi"));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// As the import does it, 64 at a time in one group.
bool add(LogbookStore& store, const QVector<ContactChange>& changes)
{
    const QUuid group = QUuid::createUuid();
    for (qsizetype at = 0; at < changes.size(); at += LogbookStore::kBatch) {
        ChangeSet set;
        set.opId = QUuid::createUuid();
        set.groupId = group;
        set.source = LogSource::Import;
        set.changes = changes.mid(at, LogbookStore::kBatch);
        if (store.apply(set, QStringLiteral("somewhere")).status != ApplyResult::Status::Applied) { return false; }
    }
    return true;
}

QVector<LogContact> all(LogbookStore& store) { return store.page(LogFilter(), {QStringLiteral("utc"), false}, 0, -1).rows; }

QByteArray exported(LogbookStore& store)
{
    QBuffer out;
    out.open(QIODevice::WriteOnly);
    return LogFiles::writeAdif(out, all(store)) ? out.data() : QByteArray();
}

QByteArray record(const char* call, const char* time, const char* more = "")
{
    return QByteArray("<CALL:") + QByteArray::number(qstrlen(call)) + ">" + call + " <QSO_DATE:8>20250601 <TIME_ON:6>" + time
        + " <BAND:3>20m <MODE:2>CW " + more + "<EOR>\n";
}

} // namespace

class TestLogFiles : public QObject {
    Q_OBJECT
private slots:
    void exportThenImportGivesTheSameContacts()
    {
        QTemporaryDir dir;
        LogbookStore first;
        QVERIFY(first.open(dir.filePath("first.sqlite")));
        const ImportPlan plan = LogFiles::plan(first, invented());
        QCOMPARE(plan.fresh + plan.similar, 200);
        QCOMPARE(plan.unreadable, 0);
        QCOMPARE(all(first).size(), 0); // Making a plan adds nothing.
        QVERIFY(add(first, plan.toAdd + plan.toAddToo));
        QCOMPARE(all(first).size(), 200);
        QCOMPARE(first.counts("somewhere").waiting, 0);

        const QByteArray file = exported(first);
        LogbookStore second;
        QVERIFY(second.open(dir.filePath("second.sqlite")));
        const ImportPlan back = LogFiles::plan(second, file);
        QVERIFY(add(second, back.toAdd + back.toAddToo));
        QCOMPARE(all(second).size(), 200);
        // Two of them were made in the same second, so by what they say.
        const auto contents = [](LogbookStore& store) {
            QStringList out;
            for (const LogContact& contact : all(store)) {
                const QMap<QString, QString> fields = LogbookStore::fieldsIn(contact.adif);
                QStringList words;
                for (auto it = fields.cbegin(); it != fields.cend(); ++it) { words << it.key() + u'=' + it.value(); }
                out << words.join(u'|');
            }
            out.sort();
            return out;
        };
        QCOMPARE(contents(second), contents(first));
        QVERIFY(contents(second).join(u' ').contains("APP_INVENTEDLOG_SHELF=row 3 <top>"));
        // Its own export adds nothing to a log.
        QCOMPARE(LogFiles::plan(first, file).duplicate, 200);
    }

    void theSameFileTwiceAddsNothing()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        const ImportPlan first = LogFiles::plan(store, invented());
        QVERIFY(add(store, first.toAdd + first.toAddToo));
        const ImportPlan again = LogFiles::plan(store, invented());
        QCOMPARE(again.duplicate, 200);
        QVERIFY(again.toAdd.isEmpty() && again.toAddToo.isEmpty());

        // Also once one of them is in Deleted.
        ChangeSet set;
        set.opId = QUuid::createUuid();
        set.changes = {{first.toAdd.first().uid, LogAction::Delete, 1, {}}};
        QCOMPARE(store.apply(set).status, ApplyResult::Status::Applied);
        QCOMPARE(LogFiles::plan(store, invented()).duplicate, 200);
    }

    void aPlanCountsEveryRecord()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        QVERIFY(add(store, LogFiles::plan(store, record("W1QRA", "120000")).toAdd));
        const QByteArray file = "<CALL:5>K9XYZ this is only a header <EOH>\n"
            + record("W1QRA", "120000")                              // The one in the log,
            + record("W1QRA", "120100")                              // and close to it.
            + record("K4QSH", "130000") + record("K4QSH", "130000") // Twice in the file.
            + "<QSO_DATE:8>20250601 <TIME_ON:6>120000 <EOR>\n"       // No callsign,
            + "<CALL:5>N5QTO <TIME_ON:6>120000 <EOR>\n"              // no date,
            + record("N5QTO", "140000", ("<COMMENT:150000>" + QByteArray(150000, 'x') + " ").constData()) // too large.
            + record("W6QUV", "150000").chopped(6);                  // The last one without its end.
        const ImportPlan plan = LogFiles::plan(store, file);
        QCOMPARE(plan.fresh, 2);
        QCOMPARE(plan.duplicate, 2);
        QCOMPARE(plan.similar, 1);
        QCOMPARE(plan.unreadable, 3);
        QCOMPARE(plan.toAdd.size(), 2);
        QCOMPARE(plan.toAdd.last().fields.value("CALL"), "W6QUV");
        QCOMPARE(plan.toAddToo.size(), 1);
        QCOMPARE(plan.items.size(), 6);
        QCOMPARE(LogFiles::plan(store, "No contacts here").fresh, 0);
    }

    // No time is made up for a contact: 12:34 may have become "34".
    void aTimeThatIsNoneIsNotImported()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        const auto at = [](const QByteArray& time) {
            return "<CALL:5>W1QRA <QSO_DATE:8>20250601 <TIME_ON:" + QByteArray::number(time.size()) + '>' + time + " <BAND:3>20m <MODE:2>CW <EOR>\n";
        };
        for (const char* time : {"", "1", "12", "123", "12345", "1234567", "2500", "126000", "12:34"}) {
            const ImportPlan plan = LogFiles::plan(store, at(time));
            QVERIFY2(plan.unreadable == 1 && plan.toAdd.isEmpty() && plan.toAddToo.isEmpty(), time);
            QCOMPARE(plan.items.size(), 1);
        }
        QCOMPARE(LogFiles::plan(store, "<CALL:5>W1QRA <QSO_DATE:8>20250601 <BAND:3>20m <MODE:2>CW <EOR>\n").unreadable, 1);
        for (const char* time : {"1234", "123400", "0000"}) { QVERIFY2(LogFiles::plan(store, at(time)).fresh == 1, time); }
    }

    // What the log keeps byte for byte goes out the same way.
    void aRecordThatIsNotUtf8IsWrittenAnew()
    {
        LogContact contact;
        contact.adif = "<CALL:5>W1QRA <QSO_DATE:8>20250601 <TIME_ON:6>120000 <NAME:3>J\xF6g <EOR>";
        contact.entry = AdifLog::parse(contact.adif).value(0);
        const QByteArray out = LogFiles::adifRecord(contact);
        QVERIFY(out.isValidUtf8());
        QCOMPARE(AdifLog::parse(out).value(0).call, "W1QRA");
    }

    void whoConfirmedAContact()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        const QByteArray file = record("JA9QXD", "120000", "<APP_QRZLOG_STATUS:1>C ")
            + record("DL9QXC", "130000", "<LOTW_QSL_RCVD:1>Y <EQSL_QSL_RCVD:1>Y ");
        QVERIFY(add(store, LogFiles::plan(store, file).toAdd));
        const QVector<LogContact> both = all(store);
        QCOMPARE(both.size(), 2);
        QCOMPARE(LogFiles::cell(both[0], "confirmed"), "QRZ");
        QVERIFY(!LogFiles::isConfirmed(both[0]));
        QCOMPARE(LogFiles::cell(both[1], "confirmed"), "LoTW and eQSL");
        QVERIFY(LogFiles::isConfirmed(both[1]));
    }

    void csv_data()
    {
        QTest::addColumn<QString>("comment");
        QTest::addColumn<QByteArray>("cell");
        QTest::newRow("plain") << "Good signal" << QByteArray("Good signal");
        QTest::newRow("comma") << "Rain, wind" << QByteArray("\"Rain, wind\"");
        QTest::newRow("quote") << "a \"big\" one" << QByteArray("\"a \"\"big\"\" one\"");
        QTest::newRow("lines") << "one\r\ntwo" << QByteArray("\"one\r\ntwo\"");
        QTest::newRow("equals") << "=1+1" << QByteArray("'=1+1");
        QTest::newRow("plus") << "+SUM(A1)" << QByteArray("'+SUM(A1)");
        QTest::newRow("minus") << "-A1" << QByteArray("'-A1");
        QTest::newRow("at") << "@now" << QByteArray("'@now");
        QTest::newRow("behind a space") << " =1+1" << QByteArray("' =1+1");
        QTest::newRow("tab") << "\t=1" << QByteArray("'\t=1");
        QTest::newRow("both") << "=HYPERLINK(\"x\",1)" << QByteArray("\"'=HYPERLINK(\"\"x\"\",1)\"");
        QTest::newRow("report") << "-10" << QByteArray("-10");
        QTest::newRow("signed") << "+08" << QByteArray("+08");
        QTest::newRow("decimal") << "-1.5" << QByteArray("-1.5");
        QTest::newRow("sum of numbers") << "-10+20" << QByteArray("'-10+20");
        QTest::newRow("letters") << QStringLiteral("Zürich") << QStringLiteral("Zürich").toUtf8();
    }
    void csv()
    {
        QFETCH(QString, comment);
        QFETCH(QByteArray, cell);
        LogContact contact;
        contact.entry.call = QStringLiteral("W1QRA");
        contact.entry.comment = comment;
        QBuffer out;
        out.open(QIODevice::WriteOnly);
        QVERIFY(LogFiles::writeCsv(out, {contact}, {QStringLiteral("call"), QStringLiteral("comment")}));
        QCOMPARE(out.data(), "\xEF\xBB\xBF" "Callsign,Comment\r\nW1QRA," + cell + "\r\n");
    }
};

QTEST_GUILESS_MAIN(TestLogFiles)
#include "tst_log_files.moc"
