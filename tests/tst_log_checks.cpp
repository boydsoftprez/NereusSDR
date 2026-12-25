// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the logbook's Check log.
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogChecks.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/panels/CheckLogPanel.h"

#include <QLabel>
#include <QPushButton>
#include <QTableView>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace NereusSDR;

namespace {

using Fields = QMap<QString, QString>;

// A contact with nothing wrong. Nobody has these callsigns.
Fields good(const QString& call = "DL9QXC")
{
    return {{"CALL", call}, {"QSO_DATE", "20260105"}, {"TIME_ON", "120000"}, {"FREQ", "14.030000"},
            {"BAND", "20m"}, {"MODE", "CW"}, {"GRIDSQUARE", "JO62"}, {"COUNTRY", "Fed. Rep. of Germany"}};
}

Fields with(Fields fields, const Fields& more)
{
    for (auto it = more.cbegin(); it != more.cend(); ++it) { fields.insert(it.key(), it.value()); }
    return fields;
}

QUuid add(LogbookStore& store, const Fields& fields)
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.changes = {{QUuid::createUuid(), LogAction::Add, 0, fields}};
    return store.apply(set).status == ApplyResult::Status::Applied ? set.changes.first().uid : QUuid();
}

bool edit(LogbookStore& store, const QUuid& uid, const Fields& fields)
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.changes = {{uid, LogAction::Edit, store.contact(uid)->rev, fields}};
    return store.apply(set).status == ApplyResult::Status::Applied;
}

QStringList rulesIn(const QVector<LogProblem>& problems)
{
    QStringList out;
    for (const LogProblem& problem : problems) { out << problem.rule; }
    return out;
}

} // namespace

class TestLogChecks : public QObject {
    Q_OBJECT
private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<LogbookStore> m_store;

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_store = std::make_unique<LogbookStore>();
        QVERIFY(m_store->open(m_dir->filePath("log.sqlite")));
    }
    void cleanup()
    {
        m_store.reset();
        m_dir.reset();
    }

    void aCleanLogHasNoProblems()
    {
        QVERIFY(!add(*m_store, good()).isNull());
        // Names, places and modes as other programs write them.
        QVERIFY(!add(*m_store, with(good("K4QSH"), {{"GRIDSQUARE", "EM73BN"}, {"COUNTRY", "UNITED STATES OF AMERICA"},
                                                   {"STATE", "ga"}, {"MODE", "DIGITALVOICE"}, {"SUBMODE", "FREEDV"}})).isNull());
        QVERIFY(!add(*m_store, with(good("W3QSD"), {{"GRIDSQUARE", "FM18"}, {"COUNTRY", ""}, {"STATE", "DC"}, {"MODE", "SSB"}, {"SUBMODE", "LSB"}})).isNull());
        QVERIFY(!add(*m_store, with(good("VE7QUX"), {{"GRIDSQUARE", "CN89"}, {"COUNTRY", "Canada"}, {"STATE", "BC"}})).isNull());
        QVERIFY(!add(*m_store, with(good("IT9QSN"), {{"GRIDSQUARE", "JM68"}, {"COUNTRY", "Sicily"}, {"MODE", "VARA HF"}})).isNull());
        QVERIFY(!add(*m_store, with(good("K4QSH/MM"), {{"GRIDSQUARE", "GG66"}, {"COUNTRY", "Brazil"}})).isNull());
        // A name that nobody knows is not called wrong.
        QVERIFY(!add(*m_store, with(good("DL9QXD"), {{"COUNTRY", "Somewhere else"}})).isNull());
        const QVector<LogProblem> problems = nextProblems(*m_store, 0, 100);
        QVERIFY2(problems.isEmpty(), qPrintable(rulesIn(problems).join(' ') + (problems.isEmpty() ? QString() : problems.first().call)));
        QVERIFY(m_store->error().isEmpty());
    }

    void eachRuleFindsItsContact_data()
    {
        QTest::addColumn<QMap<QString, QString>>("more");
        QTest::addColumn<QString>("rule");
        QTest::addColumn<QString>("words");
        QTest::addColumn<QString>("fixed"); // The field and its value, or none.
        const auto row = [](const char* name, const Fields& more, const char* rule, const char* words, const char* fixed = "") {
            QTest::newRow(name) << more << rule << words << fixed;
        };
        row("band", {{"BAND", "15m"}}, "band-and-frequency", "15m, but 14.03 MHz", "BAND=20m");
        row("outside any band", {{"FREQ", "14.5"}}, "band-and-frequency", "20m, but 14.5 MHz is not in an amateur band");
        row("own callsign", {{"STATION_CALLSIGN", "DL9QXC"}}, "own-callsign", "You logged yourself");
        row("own callsign, portable", {{"CALL", "DL9QXC/P"}, {"OPERATOR", "dl9qxc"}}, "own-callsign", "You logged yourself");
        row("country", {{"COUNTRY", "Japan"}}, "wrong-country", "Japan, but the callsign says Fed. Rep. of Germany");
        row("far grid", {{"GRIDSQUARE", "PM95"}}, "far-grid", "Fed. Rep. of Germany, but grid PM95 is 5,707 miles away");
        row("state", {{"CALL", "K4QSH"}, {"COUNTRY", ""}, {"GRIDSQUARE", "EM73"}, {"STATE", "ZZ"}}, "state", "State is \"ZZ\"");
        row("state in full", {{"CALL", "W7QRC"}, {"COUNTRY", ""}, {"GRIDSQUARE", "CN85"}, {"STATE", "OREGON"}}, "state",
            "State is \"OREGON\"", "STATE=OR");
        row("province", {{"CALL", "VE3QTQ"}, {"COUNTRY", ""}, {"GRIDSQUARE", "FN03"}, {"STATE", "XX"}}, "state", "Province is \"XX\"");
        row("mode", {{"MODE", "WARBLE"}}, "mode", "Mode is \"WARBLE\"");
        row("mode that is a sideband", {{"MODE", "USB"}}, "mode", "Mode is \"USB\", which other logs do not take", "MODE=SSB SUBMODE=USB");
        row("double sideband", {{"MODE", "DSB"}}, "mode", "Mode is \"DSB\", which other logs do not take", "MODE=SSB");
        row("the radio's data mode", {{"MODE", "DIGU"}}, "mode", "Mode is \"DIGU\", which other logs do not take");
        row("no mode", {{"MODE", ""}}, "mode", "Mode is blank");
        row("no frequency", {{"FREQ", ""}}, "no-frequency", "Frequency is blank");
        row("no grid", {{"GRIDSQUARE", ""}}, "no-grid", "Grid is blank");
        row("bad grid", {{"GRIDSQUARE", "ZZ99"}}, "no-grid", "\"ZZ99\" is not a grid square");
    }

    void eachRuleFindsItsContact()
    {
        QFETCH(Fields, more);
        QFETCH(QString, rule);
        QFETCH(QString, words);
        QFETCH(QString, fixed);
        QVERIFY(!add(*m_store, good("DL9QXE")).isNull()); // Beside one with nothing wrong.
        const QUuid uid = add(*m_store, with(good(), more));
        QVERIFY(!uid.isNull());
        const QVector<LogProblem> problems = nextProblems(*m_store, 0, 100);
        QCOMPARE(rulesIn(problems), QStringList(rule));
        const LogProblem& problem = problems.first();
        QCOMPARE(problem.uid, uid);
        QVERIFY2(problem.words.startsWith(words), qPrintable(problem.words));
        QVERIFY(!LogChecks::titleOf(rule).isEmpty());
        QCOMPARE(problem.fix.has_value(), !fixed.isEmpty());
        if (!problem.fix) { return; }
        QStringList sets;
        for (auto it = problem.fix->fields.cbegin(); it != problem.fix->fields.cend(); ++it) {
            if (!it.value().isEmpty()) { sets << it.key() + '=' + it.value(); }
        }
        QCOMPARE(sets.join(' '), fixed);
        QVERIFY(!problem.fixWords.isEmpty());
        QVERIFY(edit(*m_store, uid, problem.fix->fields));
        QVERIFY(nextProblems(*m_store, 0, 100).isEmpty());
    }

    void possibleDuplicatesAreTenMinutesApart()
    {
        QVERIFY(!add(*m_store, good()).isNull());
        const QUuid second = add(*m_store, with(good(), {{"TIME_ON", "121000"}, {"FREQ", "14.040"}}));
        QVERIFY(!add(*m_store, with(good(), {{"TIME_ON", "122001"}})).isNull());                     // Too late.
        QVERIFY(!add(*m_store, with(good(), {{"TIME_ON", "120100"}, {"MODE", "SSB"}})).isNull());    // Another mode.
        QVERIFY(!add(*m_store, with(good(), {{"TIME_ON", "120100"}, {"BAND", "40m"}, {"FREQ", "7.03"}})).isNull());
        const QVector<LogProblem> problems = nextProblems(*m_store, 0, 100);
        QCOMPARE(rulesIn(problems), QStringList("duplicate"));
        QCOMPARE(problems.first().uid, second);
        QVERIFY2(problems.first().words.contains("10 minutes earlier"), qPrintable(problems.first().words));
        QVERIFY(!problems.first().fix);
    }

    void twoInTheSameSecondAreOneProblem()
    {
        QVERIFY(!add(*m_store, good()).isNull());
        const QUuid second = add(*m_store, with(good(), {{"NAME", "Alma"}}));
        const QVector<LogProblem> problems = nextProblems(*m_store, 0, 100);
        QCOMPARE(rulesIn(problems), QStringList("duplicate"));
        QCOMPARE(problems.first().uid, second);
    }

    void aCorrectedCountryIsNotWrong()
    {
        const QUuid uid = add(*m_store, with(good("G4QSL"), {{"COUNTRY", "Japan"}, {"GRIDSQUARE", "PM95"}}));
        QCOMPARE(rulesIn(nextProblems(*m_store, 0, 100)), (QStringList{"wrong-country", "far-grid"}));
        QVERIFY(edit(*m_store, uid, {{"COUNTRY", "Japan"}, {"COMMENT", "On holiday"}})); // The operator's own word for it.
        QCOMPARE(m_store->contact(uid)->field(ContactFields::kCountryCorrected), "Y");
        QVERIFY(nextProblems(*m_store, 0, 100).isEmpty());
    }

    void yourCallsignIsAlsoFoundInLocationsAndSettings()
    {
        QVERIFY(!add(*m_store, good()).isNull());
        QVERIFY(nextProblems(*m_store, 0, 100).isEmpty());
        QCOMPARE(rulesIn(LogChecks::check(*m_store, 0, 64, {"dl9qxc"}).problems), QStringList("own-callsign"));
        QVERIFY(m_store->saveLocation({{"id", "home"}, {"name", "Home"}, {"callsign", "DL9QXC"}}));
        QCOMPARE(rulesIn(nextProblems(*m_store, 0, 100)), QStringList("own-callsign"));
    }

    void fineLastsUntilTheContactChanges()
    {
        const QUuid uid = add(*m_store, with(good(), {{"GRIDSQUARE", ""}, {"FREQ", ""}}));
        QVector<LogProblem> problems = nextProblems(*m_store, 0, 100);
        QCOMPARE(rulesIn(problems), (QStringList{"no-frequency", "no-grid"}));
        QVERIFY(LogChecks::setFine(*m_store, problems.last()));
        QCOMPARE(rulesIn(nextProblems(*m_store, 0, 100)), QStringList("no-frequency")); // Only that rule.

        // It is in the file, not only in this program.
        m_store = std::make_unique<LogbookStore>();
        QVERIFY(m_store->open(m_dir->filePath("log.sqlite")));
        QCOMPARE(rulesIn(nextProblems(*m_store, 0, 100)), QStringList("no-frequency"));

        QVERIFY(LogChecks::setFine(*m_store, problems.last(), false)); // Taken back.
        QCOMPARE(rulesIn(nextProblems(*m_store, 0, 100)), (QStringList{"no-frequency", "no-grid"}));
        QVERIFY(LogChecks::setFine(*m_store, problems.last()));
        QVERIFY(edit(*m_store, uid, {{"NAME", "Alma"}}));
        QCOMPARE(rulesIn(nextProblems(*m_store, 0, 100)), (QStringList{"no-frequency", "no-grid"}));
    }

    void theLogCanShowWhatWasFound()
    {
        const QUuid blank = add(*m_store, with(good(), {{"GRIDSQUARE", ""}}));
        const QUuid other = add(*m_store, with(good("G4QSL"), {{"COUNTRY", "England"}, {"GRIDSQUARE", ""}}));
        QVERIFY(!add(*m_store, good("DL9QXE")).isNull());
        LogFilter filter;
        filter.check = "no-grid";
        QCOMPARE(m_store->page(filter, {}, 0, -1).total, 0); // Nothing was checked yet.
        const QVector<LogProblem> problems = nextProblems(*m_store, 0, 100);
        QCOMPARE(m_store->page(filter, {}, 0, -1).total, 2);
        QVERIFY(edit(*m_store, blank, {{"GRIDSQUARE", "JO62"}}));
        QCOMPARE(m_store->identities(filter, {}, 0, -1), QVector<QUuid>{other});
        QVERIFY(LogChecks::setFine(*m_store, problems.last()));
        QCOMPARE(m_store->page(filter, {}, 0, -1).total, 0);
    }

    void aPageCanEndAnywhere()
    {
        for (int i = 0; i < 9; ++i) {
            const Fields blanks = i % 2 ? Fields{{"GRIDSQUARE", ""}, {"FREQ", ""}} : Fields();
            QVERIFY(!add(*m_store, with(good(QStringLiteral("DL%1QXC").arg(i)), blanks)).isNull());
        }
        const QStringList all = rulesIn(nextProblems(*m_store, 0, 100));
        QCOMPARE(all.size(), 8);
        for (int limit : {1, 2, 3}) {
            QStringList found;
            qint64 after = 0;
            while (true) {
                const QVector<LogProblem> page = nextProblems(*m_store, after, limit);
                if (page.isEmpty()) { break; }
                found << rulesIn(page);
                after = page.last().id;
            }
            QCOMPARE(found, all);
        }
        QStringList found;
        LogChecks::Page page;
        do {
            page = LogChecks::check(*m_store, page.lastId, 4);
            found << rulesIn(page.problems);
        } while (page.more);
        QCOMPARE(found, all);
    }

    void deletedContactsAreLeftOut()
    {
        const QUuid uid = add(*m_store, with(good(), {{"GRIDSQUARE", ""}}));
        ChangeSet set;
        set.opId = QUuid::createUuid();
        set.changes = {{uid, LogAction::Delete, 1, {}}};
        QCOMPARE(m_store->apply(set).status, ApplyResult::Status::Applied);
        QVERIFY(nextProblems(*m_store, 0, 100).isEmpty());
    }

    void thePanelFixesOnlyWhatIsCertainInOneStep()
    {
        for (int i = 0; i < 70; ++i) { // More than are saved at once.
            QVERIFY(!add(*m_store, with(good(QStringLiteral("DL%1Q%2X").arg(i % 10).arg(QChar('A' + i / 10))),
                                        {{"BAND", "15m"}, {"FREQ", i == 0 ? "14.5" : "14.03"}})).isNull());
        }
        m_store.reset();
        Test::FakeLogbookAccess log;
        log.openLog(m_dir->filePath("log.sqlite"));
        CheckLogPanel panel(&log);
        panel.resize(900, 500);
        panel.show();
        const QString rule = "band-and-frequency";
        QTRY_COMPARE(panel.found(rule).size(), 70);
        auto* const all = panel.findChild<QPushButton*>("checkFixAll");
        QCOMPARE(all->text(), "Fix all 69");
        all->click();
        QTRY_COMPARE(panel.found(rule).size(), 1);
        QVERIFY(!panel.found(rule).first().fix);
        QCOMPARE(log.applied.size(), 2);
        QCOMPARE(log.applied.at(0).changes.size(), 64);
        QCOMPARE(log.applied.at(1).groupId, log.applied.at(0).groupId);
        QTRY_VERIFY(!all->isEnabled());
        QCOMPARE(panel.findChild<QLabel*>("checkMessageWords")->text(), "Fixed 69 contacts: band and frequency disagree.");
        panel.findChild<QPushButton*>("checkMessageUndo")->click();
        QTRY_COMPARE(panel.found(rule).size(), 70);
        QCOMPARE(log.undone, QList<QUuid>{log.applied.at(0).groupId});
    }

    void thePanelOpensAndTakesBackFine()
    {
        const QUuid uid = add(*m_store, with(good(), {{"GRIDSQUARE", ""}}));
        m_store.reset();
        Test::FakeLogbookAccess log;
        log.openLog(m_dir->filePath("log.sqlite"));
        CheckLogPanel panel(&log);
        panel.resize(900, 500);
        panel.show();
        QTRY_COMPARE(panel.found("no-grid").size(), 1);
        panel.showRule("no-grid");
        auto* const table = panel.findChild<QTableView*>("checkTable");
        const auto button = [table](const char* name) -> QPushButton* {
            QWidget* const box = table->indexWidget(table->model()->index(0, table->model()->columnCount() - 1));
            return box ? box->findChild<QPushButton*>(name) : nullptr;
        };
        QVERIFY(button("checkFix"));
        QVERIFY(!button("checkFix")->isEnabled());
        QSignalSpy chosen(&panel, &LogbookPanel::contactsChosen);
        QSignalSpy wanted(&panel, &LogbookPanel::contactsWanted);
        button("checkOpen")->click();
        QTRY_COMPARE(chosen.size(), 1);
        QCOMPARE(chosen.first().first().value<QVector<QUuid>>(), QVector<QUuid>{uid});
        QCOMPARE(wanted.size(), 1);
        button("checkFine")->click();
        QTRY_VERIFY(panel.found("no-grid").isEmpty());
        QVERIFY(log.applied.isEmpty()); // The contact itself has not changed.
        panel.findChild<QPushButton*>("checkMessageUndo")->click();
        QTRY_COMPARE(panel.found("no-grid").size(), 1);
    }
};

QTEST_MAIN(TestLogChecks)
#include "tst_log_checks.moc"
