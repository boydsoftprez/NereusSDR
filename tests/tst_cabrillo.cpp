// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of contest log files.
#include "core/LogbookStore.h"
#include "core/logbook/Cabrillo.h"
#include "core/logbook/LogFiles.h"
#include "core/logbook/LogbookWorker.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/panels/CabrilloDialog.h"

#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

#include <algorithm>

using namespace NereusSDR;

namespace {

QByteArray sample(const QString& name)
{
    QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/") + name);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

ContestSession session(const char* contest, const QString& call, const QString& sent, const QString& started)
{
    ContestSession out;
    out.id = QStringLiteral("11111111-2222-4333-8444-555555555555");
    out.contest = QString::fromLatin1(contest);
    out.call = call;
    out.sent = sent;
    out.started = QDateTime::fromString(started, Qt::ISODate);
    return out;
}

QVector<LogContact> contactsOf(const QString& name)
{
    QTemporaryDir folder;
    LogbookStore store;
    store.open(folder.filePath("log.sqlite"));
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.changes = LogFiles::plan(store, sample(name)).toAdd;
    store.apply(set);
    return store.page({}, {QStringLiteral("utc"), true}, 0, -1).rows; // Newest first.
}

LogContact contact(const QMap<QString, QString>& more)
{
    QMap<QString, QString> fields{{"CALL", "DL1QRB"}, {"QSO_DATE", "20261024"}, {"TIME_ON", "000100"}, {"BAND", "20m"},
                                  {"MODE", "SSB"}, {"SRX_STRING", "14"}};
    fields.insert(more);
    QTemporaryDir folder;
    LogbookStore store;
    store.open(folder.filePath("log.sqlite"));
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.changes = {{QUuid::createUuid(), LogAction::Add, 0, fields}};
    store.apply(set);
    return store.page({}, {}, 0, -1).rows.value(0);
}

const ContestSession kCqWw = session(Contests::kCqWwSsb, "W4QRA", "05", "2026-10-24T00:00:00Z");

} // namespace

class TestCabrillo : public QObject {
    Q_OBJECT
private slots:
    void writesTheCqWorldWideSample()
    {
        CabrilloHeader header;
        header.session = kCqWw;
        header.location = "nfl";
        header.categoryOperator = "SINGLE-OP";
        header.categoryAssisted = "NON-ASSISTED";
        header.categoryBand = "ALL";
        header.categoryPower = "LOW";
        header.categoryTransmitter = "ONE";
        header.claimedScore = 475;
        header.club = "Sampletown Radio Club";
        header.createdBy = "NereusSDR Test";
        header.name = QString::fromUtf8("Zo\xc3\xab \xc5\x81ukasz");
        header.address = {"1 Example Street", "Sampletown"};
        header.email = "operator@example.org";
        header.operators = "w4qra";
        header.soapbox = {"Good conditions on 20m."};
        CabrilloNotes notes;
        QCOMPARE(QString::fromLatin1(cabrillo(header, contactsOf("cqww.adi"), &notes)), QString::fromLatin1(sample("cqww.cbr")));
        QCOMPARE(notes.notCounted, 1);
        QCOMPARE(notes.spelled, QStringList{"This file takes plain Latin letters only, so the name is written as \"Zoe Lukasz\"."});
        QVERIFY(!notes.madeUpFrequency);
    }

    void writesTheFieldDaySample()
    {
        CabrilloHeader header;
        header.session = session(Contests::kFieldDay, "W1QRA", "3A CT", "2026-06-27T18:00:00Z");
        header.location = "CT";
        header.claimedScore = 320;
        header.createdBy = "NereusSDR Test";
        header.operators = "w1qra, w1qrb";
        CabrilloNotes notes;
        QCOMPARE(QString::fromLatin1(cabrillo(header, contactsOf("fieldday.adi"), &notes)), QString::fromLatin1(sample("fieldday.cbr")));
        QCOMPARE(notes.notCounted, 1);
        QVERIFY(notes.spelled.isEmpty());
    }

    void writesOtherLettersAsTheFormatAllows()
    {
        // Mariya Yolkina in Cyrillic, Eleni in Greek, and a name in Japanese.
        QCOMPARE(Cabrillo::plainLetters(QString::fromUtf8("\xd0\x9c\xd0\xb0\xd1\x80\xd0\xb8\xd1\x8f")), "Mariya");
        QCOMPARE(Cabrillo::plainLetters(QString::fromUtf8("\xce\x95\xce\xbb\xce\xad\xce\xbd\xce\xb7")), "Eleni");
        QCOMPARE(Cabrillo::plainLetters(QString::fromUtf8("J\xc3\xbcrgen Gro\xc3\x9f")), "Jurgen Gross");
        CabrilloHeader header;
        header.session = kCqWw;
        header.name = QString::fromUtf8("\xe3\x81\x95\xe3\x81\x8f\xe3\x82\x89");
        CabrilloNotes notes;
        const QByteArray file = cabrillo(header, {}, &notes);
        QVERIFY(file.contains("\nNAME:\n"));
        QVERIFY(std::all_of(file.cbegin(), file.cend(), [](char c) { return c == '\n' || (c >= 0x20 && c < 0x7f); }));
        QCOMPARE(notes.spelled.size(), 1);
        QVERIFY2(notes.inWords().startsWith("The name is left out"), qPrintable(notes.inWords()));
    }

    void keepsLinesToTheirLength()
    {
        CabrilloHeader header;
        header.session = kCqWw;
        header.soapbox = {QString("word ").repeated(40)};
        header.address = {QString("x").repeated(100)};
        for (const QByteArray& line : cabrillo(header, {}).split('\n')) {
            const qsizetype text = line.size() - line.indexOf(": ") - 2;
            if (line.startsWith("SOAPBOX")) { QVERIFY(text <= 75); }
            if (line.startsWith("ADDRESS")) { QVERIFY(text <= 45); }
        }
    }

    void writesFrequenciesAndWhatIsMissing()
    {
        CabrilloHeader header;
        header.session = kCqWw;
        CabrilloNotes notes;
        const auto line = [&](const QMap<QString, QString>& more) { return Cabrillo::line(header, contact(more), notes); };
        // Whole kilohertz, and never above the band.
        QVERIFY(line({{"FREQ", "14.349999"}}).startsWith("QSO: 14349 PH"));
        QVERIFY(line({{"FREQ", "1.840500"}, {"BAND", "160m"}}).startsWith("QSO:  1840 PH"));
        QVERIFY(!notes.madeUpFrequency);
        QVERIFY(line({}).startsWith("QSO: 14000 PH"));
        QVERIFY(notes.madeUpFrequency);
        QCOMPARE(notes.notCounted, 0);
        QCOMPARE(line({{"SRX_STRING", "99"}, {"CQZ", ""}}).left(6), "X-QSO:");
        QCOMPARE(notes.notCounted, 1);
        // From a program that only filled in the zone.
        QVERIFY(line({{"SRX_STRING", ""}, {"CQZ", "9"}}).endsWith(" 09\n"));
        header.categoryOperator = "MULTI-OP";
        header.categoryTransmitter = "TWO";
        const QByteArray two = line({{"FREQ", "14.200000"}});
        QCOMPARE(two.trimmed().size(), 81);
        QVERIFY(two.endsWith(" 0\n"));
        QVERIFY(notes.inWords().contains("so the file has them all as transmitter 0"));
    }

    void savesFromTheForm()
    {
        QTemporaryDir folder;
        Test::FakeLogbookAccess log;
        log.openLog(folder.filePath("log.sqlite"));
        CabrilloDialog none(&log, {}, nullptr);
        auto* const problem = none.findChild<QLabel*>("cabrilloProblem");
        QTRY_COMPARE(problem->text(), "There is no contest in this logbook. Start one in the Contest panel.");
        QVERIFY(!none.findChild<QPushButton*>("cabrilloSave")->isEnabled());

        bool ready = false;
        log.worker->ask<bool>(&log, [](LogbookStore& store) {
            QJsonObject json = kCqWw.toJson();
            ContestBook::answer(store, {{"do", "start"}, {"contest", json}}, kCqWw.started.addSecs(60));
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.changes = LogFiles::plan(store, sample("cqww.adi")).toAdd;
            return store.apply(set).status == ApplyResult::Status::Applied;
        }, [&](bool ok) { ready = ok; });
        QTRY_VERIFY(ready);
        CabrilloDialog form(&log, {}, nullptr);
        QSignalSpy exported(&form, &CabrilloDialog::exported);
        auto* const save = form.findChild<QPushButton*>("cabrilloSave");
        auto* const location = form.findChild<QLineEdit*>("cabrilloLocation");
        QTRY_VERIFY(form.findChild<QLabel*>("cabrilloProblem")->text().startsWith("Enter your ARRL"));
        location->setText("XYZ");
        QVERIFY(!save->isEnabled());
        location->setText("NFL");
        QVERIFY(save->isEnabled());
        form.saveTo(folder.filePath("w4qra.cbr"));
        QTRY_COMPARE(exported.size(), 1);
        QVERIFY2(exported.first().first().toString().contains("1 contact is marked"), qPrintable(exported.first().first().toString()));
        QFile file(folder.filePath("w4qra.cbr"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QByteArray text = file.readAll();
        QVERIFY(text.startsWith("START-OF-LOG: 3.0\n"));
        QVERIFY(text.contains("CLAIMED-SCORE: 475\n"));
        QVERIFY(text.endsWith("END-OF-LOG:\n"));
        const QByteArray all = sample("cqww.cbr");
        QCOMPARE(text.mid(text.indexOf("QSO:")), all.mid(all.indexOf("QSO:")));
    }
};

QTEST_MAIN(TestCabrillo)
#include "tst_cabrillo.moc"
