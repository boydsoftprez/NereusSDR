// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of contest logging.
#include "LogbookDevices.h"
#include "core/logbook/Contests.h"
#include "core/logbook/LogFiles.h"
#include "gui/logbook/panels/ContactEntry.h"
#include "gui/logbook/panels/ContestPanel.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/ContestInProgress.h"

#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

using namespace NereusSDR;
using namespace NereusSDR::Test;

namespace {

QByteArray sample(const QString& name)
{
    QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/") + name);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QDateTime utc(const QString& text) { return QDateTime::fromString(text + u'Z', Qt::ISODate); }

ContestSession session(const char* contest, const QString& call, const QString& sent, const QDateTime& started = {})
{
    ContestSession out;
    out.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    out.contest = QString::fromLatin1(contest);
    out.call = call;
    out.sent = sent;
    out.started = started.isValid() ? started : utc("2026-10-24T00:00:00");
    return out;
}

struct Log {
    Log() { store.open(folder.filePath("log.sqlite")); }
    void add(const QVector<ContactChange>& changes)
    {
        const ApplyResult result = store.apply(logbookSet(changes));
        QVERIFY2(result.status == ApplyResult::Status::Applied, qPrintable(result.reason));
    }
    void add(const QMap<QString, QString>& fields) { add({{QUuid::createUuid(), LogAction::Add, 0, fields}}); }
    void addSample(const QString& name) { add(LogFiles::plan(store, sample(name)).toAdd); }
    QJsonObject ask(const QString& what, QJsonObject more, const QDateTime& now)
    {
        more.insert("do", what);
        return ContestBook::answer(store, more, now);
    }
    QTemporaryDir folder;
    LogbookStore store;
};

QMap<QString, QString> contact(const QString& call, const QString& band, const QString& mode, const QDateTime& at,
                               const QString& contest, const QMap<QString, QString>& more = {})
{
    QMap<QString, QString> out{{"CALL", call}, {"QSO_DATE", at.toString("yyyyMMdd")}, {"TIME_ON", at.toString("HHmmss")},
                               {"BAND", band}, {"MODE", mode}, {"CONTEST_ID", contest}};
    out.insert(more);
    return out;
}

QStringList bandsOf(const ContestScore& score)
{
    QStringList out;
    for (const ContestScore::Band& b : score.bands) {
        out << QStringLiteral("%1 %2 %3 %4").arg(b.band).arg(b.contacts).arg(b.points).arg(b.multipliers);
    }
    return out;
}

} // namespace

class TestContests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { AppSettings::instance().setValue("User/Callsign", "W4QRA"); }

    // The numbers here are worked out by hand at the top of cqww.adi.
    void scoresCqWorldWide()
    {
        Log log;
        log.addSample("cqww.adi");
        const ContestSession own = session(Contests::kCqWwSsb, "W4QRA", "05");
        const ContestScore score = Contests::score(log.store, own, utc("2026-10-24T02:12:00"));
        QCOMPARE(score.problem, "");
        QCOMPARE(bandsOf(score), (QStringList{"40m 3 8 6", "20m 6 14 10", "15m 2 3 3"}));
        QCOMPARE(score.contacts, 11);
        QCOMPARE(score.points, 25);
        QCOMPARE(score.multipliers, 19);
        QCOMPARE(score.total, 475);
        QCOMPARE(score.dupes, 1);
        QCOMPARE(score.outside, 1);
        QCOMPARE(score.unplaced, 1); // At sea.
        QCOMPARE(score.unnumbered, 0);
        // 02:05 is within ten minutes, and 02:00 within the hour too.
        QCOMPARE(score.perHour10, 6);
        QCOMPARE(score.perHour60, 2);
        // The same contacts from Germany: 0 1 3 3 1 1, then 0 3 3, then 3 0.
        const ContestScore german = Contests::score(log.store, session(Contests::kCqWwSsb, "DL1QRA", "14"), utc("2026-10-24T02:12:00"));
        QCOMPARE(bandsOf(german), (QStringList{"40m 3 6 6", "20m 6 9 10", "15m 2 3 3"}));
        QCOMPARE(german.total, 18 * 19);
        // SSB does not count on the CW weekend.
        QCOMPARE(Contests::score(log.store, session(Contests::kCqWwCw, "W4QRA", "05"), utc("2026-10-24T02:12:00")).total, 0);
    }

    // 1,000 points with 30 zones and 70 countries is 100,000.
    void multipliesPointsByZonesAndCountries()
    {
        Log log;
        QVector<ContactChange> all;
        const QDateTime from = utc("2026-10-24T00:00:00");
        for (int i = 0; i < 334; ++i) {
            const QString call = QStringLiteral("JA%1QR%2").arg(i % 10).arg(QChar(u'A' + i / 10 % 26)) + (i / 260 ? "A" : "");
            all.append({QUuid::createUuid(), LogAction::Add, 0, contact(call, "20m", "SSB", from.addSecs(60 * i), Contests::kCqWwSsb)});
        }
        for (qsizetype i = 0; i < all.size(); i += LogbookStore::kBatch) { log.add(all.mid(i, LogbookStore::kBatch)); }
        RawLog raw(log.folder.filePath("log.sqlite"));
        // 333 on another continent at 3, and the last one at 1.
        QVERIFY(raw.run("UPDATE contacts SET entity_prefix='X'||(id%70),cq_zone=1+id%30,continent=CASE WHEN utc=? THEN 'EU' ELSE 'AS' END",
                        {from.addSecs(60 * 333).toSecsSinceEpoch()}));
        const ContestScore score = Contests::score(log.store, session(Contests::kCqWwSsb, "DL1QRA", "14"), from.addDays(1));
        QCOMPARE(score.contacts, 334);
        QCOMPARE(score.points, 1000);
        QCOMPARE(score.multipliers, 100);
        QCOMPARE(score.total, 100000);
    }

    // The numbers here are worked out by hand at the top of fieldday.adi.
    void scoresFieldDay()
    {
        Log log;
        log.addSample("fieldday.adi");
        ContestSession own = session(Contests::kFieldDay, "W1QRA", "3A CT", utc("2026-06-27T18:00:00"));
        own.power = 2;
        own.bonus = 300;
        const ContestScore score = Contests::score(log.store, own, utc("2026-06-27T18:40:00"));
        QCOMPARE(bandsOf(score), (QStringList{"40m 2 3 0", "20m 3 5 0", "6m 1 1 0", "2m 1 1 0"}));
        QCOMPARE(score.contacts, 7);
        QCOMPARE(score.points, 10);
        QCOMPARE(score.multipliers, 2);
        QCOMPARE(score.total, 320);
        QCOMPARE(score.dupes, 2);
        QCOMPARE(score.outside, 1);
        own.power = 5;
        QCOMPARE(Contests::score(log.store, own, utc("2026-06-27T18:40:00")).total, 350);
    }

    void takesOnlyExchangesTheContestHas()
    {
        QCOMPARE(Contests::sections().size(), 85);
        const auto fieldDay = [](const char* typed) { return Contests::exchange(Contests::kFieldDay, typed); };
        QCOMPARE(fieldDay("3a ct"), "3A CT");
        QCOMPARE(fieldDay("22A,ONS"), "22A ONS");
        QCOMPARE(fieldDay("2A DX"), "2A DX");
        for (const char* wrong : {"", "CT", "3A", "3G CT", "0A CT", "3A XX", "3A ON"}) { QCOMPARE(fieldDay(wrong), ""); }
        QCOMPARE(Contests::exchangeProblem(Contests::kFieldDay, "3A XX"),
                 "XX is not an ARRL or RAC section. Outside the US and Canada it is DX.");
        QCOMPARE(Contests::exchange(Contests::kCqWwCw, "5"), "05");
        QCOMPARE(Contests::exchange(Contests::kCqWwCw, "40"), "40");
        for (const char* wrong : {"0", "41", "5A", "-5", ""}) { QCOMPARE(Contests::exchange(Contests::kCqWwCw, wrong), ""); }
    }

    // Last year's contacts have the same CONTEST_ID.
    void countsFromTheStartOfThisRunning()
    {
        Log log;
        const QString id = QString::fromLatin1(Contests::kCqWwSsb);
        const QDateTime lastYear = utc("2025-10-25T00:00:00");
        const QDateTime now = utc("2026-10-24T00:10:00");
        QVERIFY(log.ask("start", {{"contest", session(Contests::kCqWwSsb, "W4QRA", "05").toJson()}}, lastYear).value("ok").toBool());
        log.add(contact("DL1QRB", "20m", "SSB", lastYear.addSecs(60), id, {{"STX", "1"}}));
        const QString old = ContestBook::latest(log.store)->id;
        QCOMPARE(log.ask("number", {{"id", old}}, lastYear).value("number").toInt(), 1);
        const ContestSession next = session(Contests::kCqWwSsb, "W4QRA", "05");
        // Not while the other still runs.
        QVERIFY(!log.ask("start", {{"contest", next.toJson()}}, now).value("ok").toBool());
        QVERIFY(log.ask("end", {{"id", old}}, lastYear.addDays(2)).value("ok").toBool());
        QVERIFY(log.ask("start", {{"contest", next.toJson()}}, now).value("ok").toBool());
        const ContestSession running = *ContestBook::latest(log.store);
        QCOMPARE(running.id, next.id);
        // Asked again, it is the same one.
        QVERIFY(log.ask("start", {{"contest", next.toJson()}}, now).value("ok").toBool());
        QCOMPARE(log.ask("number", {{"id", next.id}}, now).value("number").toInt(), 1);
        QVERIFY(!log.ask("number", {{"id", old}}, now).value("ok").toBool());

        const auto dupe = [&] { return log.store.worked("DL1QRB", "20m", "PHONE", now, id, {}, running.started).dupe; };
        QVERIFY(!dupe());
        QCOMPARE(Contests::score(log.store, id).contacts, 0);
        // One of a few minutes ago without the contest is no dupe in it.
        log.add(contact("DL1QRB", "20m", "SSB", now.addSecs(-30), {}));
        QVERIFY(!dupe());
        log.add(contact("DL1QRB", "20m", "SSB", now, id));
        QVERIFY(dupe());
        QCOMPARE(Contests::score(log.store, id).contacts, 1);
        QCOMPARE(Contests::score(log.store, id).unnumbered, 1);
        // Which stays in the log, and does not count.
        log.add(contact("DL1QRB", "20m", "SSB", now.addSecs(60), id));
        QCOMPARE(Contests::score(log.store, id).dupes, 1);
        QCOMPARE(Contests::score(log.store, id).contacts, 1);
    }

    void neverGivesANumberTwice()
    {
        Log log;
        const ContestSession own = session(Contests::kFieldDay, "W1QRA", "3A CT");
        const QDateTime now = utc("2026-06-27T18:00:00");
        QVERIFY(log.ask("start", {{"contest", own.toJson()}}, now).value("ok").toBool());
        LogbookStore other;
        QVERIFY(other.open(log.folder.filePath("log.sqlite")));
        const QJsonObject wants{{"do", "number"}, {"id", own.id}};
        QCOMPARE(log.ask("number", wants, now).value("number").toInt(), 1);
        QCOMPARE(ContestBook::answer(other, wants, now).value("number").toInt(), 2);
        QCOMPARE(log.ask("number", wants, now).value("number").toInt(), 3);
        // A change of what is sent and a pause keep the count.
        ContestSession changed = own;
        changed.bonus = 100;
        QVERIFY(log.ask("change", {{"contest", changed.toJson()}}, now).value("ok").toBool());
        QVERIFY(log.ask("end", {{"id", own.id}}, now).value("ok").toBool());
        QVERIFY(!log.ask("number", wants, now).value("ok").toBool());
        QVERIFY(log.ask("resume", {{"id", own.id}}, now).value("ok").toBool());
        LogbookStore after;
        QVERIFY(after.open(log.folder.filePath("log.sqlite")));
        QCOMPARE(ContestBook::answer(after, wants, now).value("number").toInt(), 4);
        QCOMPARE(ContestBook::latest(after)->bonus, 100);
    }

    void refusesWhatCannotBeStarted()
    {
        Log log;
        const auto why = [&](const ContestSession& wanted) {
            return log.ask("start", {{"contest", wanted.toJson()}}, utc("2026-10-24T00:00:00")).value("reason").toString();
        };
        QCOMPARE(why(session(Contests::kCqWwSsb, "", "05")), "Enter the callsign you use in the contest.");
        QCOMPARE(why(session(Contests::kCqWwSsb, "W4QRA", "41")), "A CQ zone is a number from 1 to 40.");
        QCOMPARE(why(session(Contests::kFieldDay, "W4QRA", "3A ZZ")), "ZZ is not an ARRL or RAC section. Outside the US and Canada it is DX.");
        ContestSession power = session(Contests::kFieldDay, "W4QRA", "3A CT");
        power.power = 3;
        QCOMPARE(why(power), "The power multiplier is 1, 2 or 5.");
        QVERIFY(!ContestBook::latest(log.store));
    }

    void continuesOnAnotherComputer()
    {
        LogbookCore core;
        LogbookDevice one(core, "one");
        LogbookDevice two(core, "two");
        one.open();
        two.open();
        QVERIFY(one.connect());
        QVERIFY(two.connect());
        QVERIFY(one.inStep() && two.inStep());
        ContactInProgress first;
        ContactInProgress second;
        first.setLogbook(one.log.get());
        second.setLogbook(two.log.get());
        for (ContactInProgress* const entry : {&first, &second}) {
            entry->type("BAND", "20m");
            entry->type("MODE", "SSB");
        }
        const auto logs = [](ContactInProgress& entry, const QString& call) {
            QSignalSpy logged(&entry, &ContactInProgress::logged);
            entry.setCall(call);
            entry.log();
            return QTest::qWaitFor([&logged] { return logged.size() == 1; }, kLogbookWaitMs);
        };
        QString problem = "none yet";
        first.contest()->start(session(Contests::kCqWwSsb, "W4QRA", "5"), [&problem](const QString& why) { problem = why; });
        QTRY_COMPARE_WITH_TIMEOUT(problem, "", kLogbookWaitMs);
        QTRY_VERIFY_WITH_TIMEOUT(second.contest()->isRunning(), kLogbookWaitMs);
        QCOMPARE(second.contest()->session(), first.contest()->session());
        QCOMPARE(second.contest()->session().sent, "05");

        // Both at work at once. Each contact has its own number.
        first.setCall("DL1QRB");
        second.setCall("G4QRC");
        QCOMPARE(first.value("SRX_STRING"), "14");
        QVERIFY(logs(first, "DL1QRB"));
        QVERIFY(logs(second, "G4QRC"));
        QVERIFY(logs(first, "JA1QRI"));
        QVERIFY(one.inStep() && two.inStep());
        const auto numbers = [&] {
            QStringList out;
            for (const LogContact& c : inLog<LogPage>(*core.logbook.worker(), [](LogbookStore& store) { return store.page({}, {}, 0, -1); }).rows) {
                out << c.field("STX");
            }
            out.sort();
            return out;
        };
        const QStringList given = numbers();
        QCOMPARE(given.size(), 3);
        QVERIFY(!given.contains(QString()));
        QCOMPARE(QSet<QString>(given.cbegin(), given.cend()).size(), 3);
        // What one logged is a dupe at the other.
        second.setCall("DL1QRB");
        QTRY_VERIFY_WITH_TIMEOUT(second.worked().dupe, kLogbookWaitMs);
        QTRY_COMPARE_WITH_TIMEOUT(second.contest()->score().contacts, 3, kLogbookWaitMs);
        second.clear();

        // Without the Core the contest goes on, and the contact has no number.
        const int held = second.contest()->number();
        two.disconnect();
        QTRY_VERIFY(!second.contest()->unavailableReason().isEmpty());
        QVERIFY(second.contest()->isRunning());
        if (held > 0) { QVERIFY(logs(second, "PY2QRJ")); } // It has one from before.
        QVERIFY(logs(second, "VK2QRK"));
        QTRY_COMPARE(second.contest()->score().unnumbered, 1);
        problem.clear();
        second.contest()->end([&problem](const QString& why) { problem = why; });
        QCOMPARE(problem, "Connect to the Core to do this.");
        // Also after the program is started again.
        ContactInProgress again;
        again.setLogbook(two.log.get());
        QTRY_VERIFY(again.contest()->isRunning());
        QCOMPARE(again.contest()->session().sent, "05");

        QVERIFY(two.connect());
        QVERIFY(two.inStep());
        second.contest()->end();
        QTRY_VERIFY_WITH_TIMEOUT(first.contest()->session().ended.isValid(), kLogbookWaitMs);
        QVERIFY(!first.contest()->isRunning());
    }

    // At the Core's own window, through the panel and the form.
    void runsFromThePanel()
    {
        LogbookCore core;
        ContactInProgress* const entry = core.model.contactInProgress();
        entry->setRadioReader({});
        entry->setRadio({});
        entry->type("BAND", "20m");
        entry->type("MODE", "SSB");
        ContestPanel panel(entry->contest(), nullptr);
        ContactEntry form(entry, "Log contact", nullptr);
        panel.resize(400, 500);
        panel.show();
        form.show();
        const auto button = [&panel](const char* name) { return panel.findChild<QPushButton*>(QLatin1String(name)); };
        const auto words = [](QWidget& in, const char* name) { return in.findChild<QLabel*>(QLatin1String(name))->text(); };
        QTRY_VERIFY(button("startFieldDay")->isEnabled());
        QVERIFY(button("startFieldDay")->isVisible());
        QVERIFY(!form.findChild<QLineEdit*>("exchange")->isVisible());
        // The zone of CQ World Wide follows the callsign until it is typed.
        button("startCqWw")->click();
        QPointer<ContestSetup> cqWw = panel.findChild<ContestSetup*>();
        QVERIFY(cqWw);
        QCOMPARE(cqWw->findChild<QLineEdit*>("contestSent")->text(), "5");
        cqWw->findChild<QLineEdit*>("contestCall")->setText("DL1QRA");
        QCOMPARE(cqWw->findChild<QLineEdit*>("contestSent")->text(), "14");
        QVERIFY(cqWw->findChild<QPushButton*>("contestSave")->isEnabled());
        cqWw->reject();
        QTRY_VERIFY(!cqWw);
        button("startFieldDay")->click();
        auto* const setUp = panel.findChild<ContestSetup*>();
        QVERIFY(setUp);
        QCOMPARE(setUp->findChild<QLineEdit*>("contestCall")->text(), "W4QRA");
        auto* const save = setUp->findChild<QPushButton*>("contestSave");
        QVERIFY(!save->isEnabled());
        setUp->findChild<QLineEdit*>("contestSent")->setText("3a ct");
        setUp->findChild<QComboBox*>("contestPower")->setCurrentIndex(1);
        QVERIFY(save->isEnabled());
        save->click();
        QTRY_VERIFY(entry->contest()->isRunning());
        QVERIFY(button("endContest")->isVisible() && !button("startFieldDay")->isVisible());
        QVERIFY(!button("exportContest")->isEnabled());
        QCOMPARE(button("exportContest")->toolTip(), "Log a contact first");

        auto* const exchange = form.findChild<QLineEdit*>("exchange");
        QVERIFY(exchange->isVisible() && !form.findChild<QLineEdit*>("grid")->isVisible());
        entry->setCall("VE3QRC");
        QTRY_COMPARE(words(form, "contestSends"), "You send 3A CT. Contact 1.");
        // Nothing is logged without the exchange, or with a section there is not.
        QCOMPARE(entry->problem(), "Enter the class and section, like 3A CT.");
        QTest::keyClicks(exchange, "1D ON");
        QVERIFY(entry->problem().startsWith("ON is not an ARRL or RAC section."));
        QTest::keyClicks(exchange, "S");
        QCOMPARE(entry->problem(), "");
        QTest::keyClick(exchange, Qt::Key_Return);
        QTRY_COMPARE(words(panel, "contestScore"), "2");
        QCOMPARE(words(panel, "contestLatest"), "VE3QRC 20m 1D ONS");
        QVERIFY(button("exportContest")->isEnabled());
        const LogContact saved = inLog<LogPage>(*core.logbook.worker(), [](LogbookStore& store) { return store.page({}, {}, 0, -1); }).rows.value(0);
        const QMap<QString, QString> expected{{"CONTEST_ID", "ARRL-FIELD-DAY"}, {"STX", "1"}, {"SRX", ""}, {"STX_STRING", "3A CT"},
            {"SRX_STRING", "1D ONS"}, {"CLASS", "1D"}, {"ARRL_SECT", "ONS"}, {"STATION_CALLSIGN", "W4QRA"}};
        for (auto it = expected.cbegin(); it != expected.cend(); ++it) { QCOMPARE(saved.field(it.key()), it.value()); }

        // The same station again: its exchange is known, and it is a dupe.
        entry->setCall("VE3QRC");
        QTRY_VERIFY(entry->worked().dupe);
        QCOMPARE(exchange->text(), "1D ONS");
        entry->log();
        QTRY_COMPARE(entry->contest()->score().dupes, 1);
        QCOMPARE(entry->contest()->score().contacts, 1);
        QVERIFY(words(panel, "contestNotes").contains("1 duplicate not counted."));
        entry->type("BAND", "30m");
        QVERIFY(words(form, "contestSends").contains("30m is not in ARRL Field Day."));

        button("endContest")->click();
        QTRY_VERIFY(!entry->contest()->isRunning());
        QVERIFY(!exchange->isVisible() && form.findChild<QLineEdit*>("grid")->isVisible());
        QVERIFY(words(panel, "lastContest").startsWith("ARRL Field Day ended on "));
        button("resumeContest")->click();
        QTRY_VERIFY(entry->contest()->isRunning());
    }
};

QTEST_MAIN(TestContests)
#include "tst_contests.moc"
