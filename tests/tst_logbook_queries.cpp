// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of what the station logbook can be asked.
#include "core/AdifLog.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookSchema.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <memory>

using namespace NereusSDR;

namespace {

QVector<LogEntry> invented()
{
    return AdifLog::read(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/invented.adi"));
}

// A connection of the test's own.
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

const QDateTime kNow(QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc());

QUuid addContact(LogbookStore& store, const QString& call, const QDateTime& at, const QString& band, const QString& mode,
                 const QMap<QString, QString>& more = {})
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    ContactChange change;
    change.uid = QUuid::createUuid();
    change.action = LogAction::Add;
    change.fields = more;
    change.fields.insert("CALL", call);
    change.fields.insert("QSO_DATE", at.toString("yyyyMMdd"));
    change.fields.insert("TIME_ON", at.toString("hhmmss"));
    change.fields.insert("BAND", band);
    change.fields.insert("MODE", mode);
    set.changes = {change};
    return store.apply(set).status == ApplyResult::Status::Applied ? change.uid : QUuid();
}

bool remove(LogbookStore& store, const QUuid& uid)
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.changes = {{uid, LogAction::Delete, 1, {}}};
    return store.apply(set).status == ApplyResult::Status::Applied;
}

QStringList calls(const QVector<LogContact>& rows)
{
    QStringList out;
    for (const LogContact& row : rows) { out << row.entry.call; }
    return out;
}

// Every contact the filter finds, checked against its own total and pages.
QStringList found(LogbookStore& store, const LogFilter& filter)
{
    const LogPage all = store.page(filter, {}, 0, -1);
    const LogPage first = store.page(filter, {}, 0, 3);
    const LogPage second = store.page(filter, {}, 3, 3);
    if (!store.error().isEmpty() || all.total != all.rows.size() || first.total != all.total
        || calls(first.rows) + calls(second.rows) != calls(all.rows).mid(0, 6)
        || store.totals(filter).contacts != all.total) {
        qWarning() << "pages and totals disagree" << store.error();
        return {"disagree"};
    }
    return calls(all.rows);
}

LogFilter withText(const QString& text)
{
    LogFilter filter;
    filter.text = text;
    return filter;
}

} // namespace

class TestLogbookQueries : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        m_path = m_dir->filePath("station-logbook.sqlite");
        m_store = std::make_unique<LogbookStore>();
        QVERIFY2(m_store->open(m_path), qPrintable(m_store->error()));
    }
    void cleanup()
    {
        m_store.reset();
        LogbookStore::setUpgradeFaultForTest({});
    }

    void filtersOnTheInventedLog()
    {
        const auto entries = invented();
        LogbookStore::ImportResult imported;
        QVERIFY(m_store->importContacts(entries, imported));
        QCOMPARE(m_store->page({}, {}, 0, 100).total, entries.size());

        // Each filter against the same question asked of the entries themselves.
        const auto expect = [&](const LogFilter& filter, const std::function<bool(const LogEntry&)>& wanted) {
            QVector<LogEntry> rows;
            std::copy_if(entries.cbegin(), entries.cend(), std::back_inserter(rows), wanted);
            QStringList names;
            for (const LogEntry& entry : rows) { names << entry.call; }
            QStringList got = found(*m_store, filter);
            names.sort();
            got.sort();
            QVERIFY(!names.isEmpty() && names.size() < entries.size());
            QCOMPARE(got, names);
        };
        const auto extra = [](const LogEntry& entry, const QString& name) { return LogContact{0, {}, 0, {}, entry}.field(name); };
        const auto group = [](const LogEntry& entry) { return ContactFields::modeGroup(entry.mode, entry.submode); };

        LogFilter filter;
        filter.bands = {"20m", "40M"};
        expect(filter, [](const LogEntry& e) { return e.band == "20m" || e.band == "40m"; });
        filter.modeGroups = {"CW", "DATA"};
        expect(filter, [&](const LogEntry& e) { return (e.band == "20m" || e.band == "40m") && group(e) != "PHONE"; });
        filter = {};
        filter.modeGroups = {"phone"};
        expect(filter, [&](const LogEntry& e) { return group(e) == "PHONE"; });
        filter = {};
        filter.countries = {"Japan", "Brazil"};
        expect(filter, [](const LogEntry& e) { return e.call.startsWith("JA1") || e.call.startsWith("PY2"); });
        filter = {};
        filter.continents = {"oc"};
        expect(filter, [](const LogEntry& e) {
            return e.call.startsWith("VK2") || e.call.startsWith("ZL2") || e.call.startsWith("KH6");
        });
        filter = {};
        filter.states = {"tx"};
        expect(filter, [](const LogEntry& e) { return e.call.startsWith("N5"); });
        filter = {};
        filter.grids = {"fn42", "JO"};
        expect(filter, [](const LogEntry& e) { return e.gridSquare.startsWith("FN42") || e.gridSquare.startsWith("JO"); });
        filter.grids = {"FN42AM"};
        expect(filter, [](const LogEntry& e) { return e.gridSquare == "FN42AM"; });
        filter = {};
        filter.contestId = "cq-ww-ssb";
        expect(filter, [&](const LogEntry& e) { return extra(e, "CONTEST_ID") == "CQ-WW-SSB"; });
        filter = {};
        filter.park = "US-99006";
        expect(filter, [](const LogEntry& e) { return e.potaRef == "US-99006"; });
        filter = {};
        filter.summit = "w4c/tt-903";
        expect(filter, [](const LogEntry& e) { return e.sotaRef == "W4C/TT-903"; });
        filter = {};
        filter.from = entries.at(10).timeOn;
        filter.to = entries.at(20).timeOn;
        expect(filter, [&](const LogEntry& e) { return e.timeOn >= filter.from && e.timeOn <= filter.to; });
        const auto confirmed = [&](const LogEntry& e) { return extra(e, "LOTW_QSL_RCVD") == "Y" || extra(e, "QSL_RCVD") == "Y"; };
        filter = {};
        filter.confirmed = 1;
        expect(filter, confirmed);
        filter.confirmed = 0;
        expect(filter, [&](const LogEntry& e) { return !confirmed(e); });

        expect(withText("celia"), [](const LogEntry& e) { return e.name == "Celia"; });
        expect(withText("  CELIA   mock"), [](const LogEntry& e) { return e.name == "Celia" && e.qth == "Mockford"; });
        expect(withText("invented 9"), [](const LogEntry& e) {
            return e.comment.contains("Invented")
                && (e.comment + e.call + e.gridSquare).contains(u'9');
        });
        expect(withText("jn18"), [](const LogEntry& e) { return e.gridSquare.startsWith("JN18"); });
        expect(withText("japan"), [](const LogEntry& e) { return e.call.startsWith("JA1"); });
        expect(withText(QStringLiteral("мАРИЯ")), [](const LogEntry& e) { return e.name == QStringLiteral("Мария"); });
        // The letter and its accent, stored apart.
        expect(withText(QStringLiteral("JU\u0308RGEN")), [](const LogEntry& e) { return e.name == QStringLiteral("Jürgen"); });
        for (const char* none : {"celia nowhere", "%", "_", "' OR 1=1"}) {
            QCOMPARE(found(*m_store, withText(QString::fromLatin1(none))), QStringList());
        }
        filter = {};
        filter.check = "band-and-frequency";
        QCOMPARE(found(*m_store, filter), QStringList());
    }

    // As the operator or a program wrote them, and not under a park whose name
    // only begins or ends alike.
    void aContactWithSeveralParksIsFoundUnderEach()
    {
        int minutes = 0;
        const auto add = [&](const char* call, const QMap<QString, QString>& more) {
            QVERIFY(!addContact(*m_store, call, kNow.addSecs(-60 * ++minutes), "20m", "SSB", more).isNull());
        };
        add("W1QRA", {{"MY_POTA_REF", "US-9004,US-9005"}});
        add("W2QRB", {{"POTA_REF", "US-9005@US-WY, US-9006"}});
        add("W3QRC", {{"POTA_REF", "US-9005"}, {"MY_POTA_REF", "US-9004"}});
        add("W4QRD", {{"POTA_REF", "US-90051,AUS-9005"}});
        add("W5QRE", {});
        const auto at = [this](const QString& park) {
            LogFilter filter;
            filter.park = park;
            QStringList calls = found(*m_store, filter);
            calls.sort();
            return calls;
        };
        QCOMPARE(at("US-9004"), QStringList({"W1QRA", "W3QRC"}));
        QCOMPARE(at(" us-9005 "), QStringList({"W1QRA", "W2QRB", "W3QRC"}));
        QCOMPARE(at("US-9006"), QStringList("W2QRB"));
        QCOMPARE(at("US-9004,US-9005"), QStringList("W1QRA"));
        QCOMPARE(at("US-900"), QStringList());
    }

    void wordsInAComment()
    {
        QVERIFY(!addContact(*m_store, "W1QRA", kNow, "20m", "SSB", {{"COMMENT", "Zone 14, first DX"}}).isNull());
        QVERIFY(!addContact(*m_store, "K4QRB", kNow, "20m", "SSB", {{"COMMENT", "Zone 14"}}).isNull());
        QCOMPARE(found(*m_store, withText("zone 14 dx")), QStringList("W1QRA"));
        // An edit is found under its new words only.
        ChangeSet set;
        set.opId = QUuid::createUuid();
        set.changes = {{m_store->page(withText("K4QRB"), {}, 0, 1).rows.first().uid, LogAction::Edit, 1,
                        {{"COMMENT", "Portable"}}}};
        QCOMPARE(m_store->apply(set).status, ApplyResult::Status::Applied);
        QCOMPARE(found(*m_store, withText("portable")), QStringList("K4QRB"));
        QCOMPARE(found(*m_store, withText("zone")), QStringList("W1QRA"));
    }

    void theFirstOfItsCountryBandAndState()
    {
        // Added newest first, so that the time decides and not the order.
        int minutes = 60;
        const auto add = [&](const char* call, const char* band, const QMap<QString, QString>& more = {}) {
            return addContact(*m_store, call, kNow.addSecs(60 * --minutes), band, "SSB", more);
        };
        add("W1QRH", "20m", {{"STATE", "MA"}});
        add("G4QRG", "40m");
        const QUuid band = add("G4QRF", "40m");
        add("W1QRE", "40m", {{"STATE", "MA"}});
        const QUuid state = add("K4QRD", "40m", {{"STATE", "GA"}});
        const QUuid country = add("G4QRC", "20m");
        add("K1QRB", "20m", {{"STATE", "CT"}});
        const QUuid oldest = add("W1QRA", "20m", {{"STATE", "MA"}});
        const auto first = [&](const char* of) {
            LogFilter filter;
            filter.first = of;
            QStringList out = found(*m_store, filter);
            out.sort();
            return out.join(u' ');
        };
        QCOMPARE(first("country"), "G4QRC W1QRA");
        QCOMPARE(first("band"), "G4QRF K4QRD");
        QCOMPARE(first("state"), "K1QRB K4QRD"); // W1QRA is told of as a country.
        QCOMPARE(m_store->error(), QString());
        QCOMPARE(m_store->firstOf(country), "country");
        QCOMPARE(m_store->firstOf(band), "band");
        QCOMPARE(m_store->firstOf(state), "state");
        // Together with other filters it is still the first of the whole log.
        LogFilter both;
        both.first = "country";
        both.states = {"GA"};
        QCOMPARE(m_store->page(both, {}, 0, 10).total, 0);
        // The next one takes the place of a deleted one.
        QVERIFY(remove(*m_store, oldest));
        QCOMPARE(first("country"), "G4QRC K1QRB");
        QCOMPARE(first("state"), "K4QRD W1QRE");
        QCOMPARE(m_store->firstOf(oldest), QString());
    }

    void sorting()
    {
        QVERIFY(!addContact(*m_store, "W1QRA", kNow, "20m", "SSB", {{"STATE", "MA"}}).isNull());
        QVERIFY(!addContact(*m_store, "G4QRB", kNow.addSecs(60), "160m", "CW").isNull());
        QVERIFY(!addContact(*m_store, "K4QRC", kNow.addSecs(120), "70cm", "FM", {{"STATE", "GA"}}).isNull());
        QVERIFY(!addContact(*m_store, "K4QRD", kNow.addSecs(180), "20m", "FT8", {{"STATE", "GA"}}).isNull());
        const auto sorted = [&](const QString& column, bool descending) {
            return calls(m_store->page({}, {column, descending}, 0, 100).rows).join(u' ');
        };
        QCOMPARE(calls(m_store->page({}, {}, 0, 100).rows).join(u' '), "K4QRD K4QRC G4QRB W1QRA");
        QCOMPARE(sorted("utc", false), "W1QRA G4QRB K4QRC K4QRD");
        QCOMPARE(sorted("callsign", false), "G4QRB K4QRC K4QRD W1QRA");
        QCOMPARE(sorted("band", false), "G4QRB K4QRD W1QRA K4QRC");
        QCOMPARE(sorted("band", true), "K4QRC K4QRD W1QRA G4QRB");
        QCOMPARE(sorted("state", false), "K4QRD K4QRC W1QRA G4QRB");
        QCOMPARE(sorted("state", true), "W1QRA K4QRD K4QRC G4QRB");
        QCOMPARE(sorted("id; DROP TABLE contacts", true), "K4QRD K4QRC G4QRB W1QRA");
        QCOMPARE(m_store->error(), QString());
    }

    void filterSurvivesJson()
    {
        QCOMPARE(LogFilter().toJson(), QJsonObject());
        QCOMPARE(LogFilter::fromJson({}).toJson(), QJsonObject());
        QCOMPARE(LogFilter::fromJson({}).confirmed, -1);
        LogFilter filter;
        filter.text = "zone 14";
        filter.bands = {"20m", "40m"};
        filter.modeGroups = {"CW"};
        filter.countries = {"Japan"};
        filter.continents = {"AS"};
        filter.states = {"TX"};
        filter.grids = {"FN42"};
        filter.locations = {"home"};
        filter.from = kNow;
        filter.to = kNow.addDays(1);
        filter.contestId = "CQ-WW-SSB";
        filter.park = "US-99006";
        filter.summit = "W4C/TT-903";
        filter.confirmed = 0;
        filter.deleted = true;
        filter.needsYou = true;
        filter.first = "band";
        filter.check = "no-grid";
        const QJsonObject json = filter.toJson();
        QCOMPARE(json.size(), 18);
        const LogFilter back = LogFilter::fromJson(json);
        QCOMPARE(back.toJson(), json);
        QCOMPARE(back.from, filter.from);
        QCOMPARE(back.bands, filter.bands);
        QCOMPARE(back.confirmed, 0);
        QCOMPARE(back.first, filter.first);
        QCOMPARE(back.check, filter.check);
        filter.confirmed = 1;
        QCOMPARE(LogFilter::fromJson(filter.toJson()).confirmed, 1);
    }

    void totalsCountOnlyLotwAndCards()
    {
        const auto add = [&](const QString& call, const QMap<QString, QString>& more) {
            QVERIFY(!addContact(*m_store, call, kNow, "20m", "SSB", more).isNull());
        };
        add("W1QRA", {{"STATE", "MA"}, {"LOTW_QSL_RCVD", "Y"}});          // zone 5
        add("W6QRA", {{"STATE", "CA"}, {"CQZ", "3"}, {"QSL_RCVD", "V"}}); // zone 3
        add("K4QRA", {{"STATE", "GA"}, {"EQSL_QSL_RCVD", "Y"}, {"APP_QRZLOG_STATUS", "C"}});
        add("VE3QRA", {{"STATE", "ON"}, {"CQZ", "4"}, {"QSL_RCVD", "R"}, {"LOTW_QSL_RCVD", "N"}});
        add("JA1QRA", {{"QSL_RCVD", "y"}});                               // zone 25
        add("DL1QRA", {{"EQSL_QSL_RCVD", "Y"}});                          // zone 14
        add("KH6QRA", {{"STATE", "HI"}});                                 // zone 31
        add("G4QRA/MM", {{"LOTW_QSL_RCVD", "Y"}});                        // No country and no zone.
        const auto check = [&](const LogTotals& got) {
            QCOMPARE(got.contacts, 8);
            QCOMPARE(got.countries, 5);
            QCOMPARE(got.countriesConfirmed, 2);
            QCOMPARE(got.states, 4); // Ontario is not one of the States.
            QCOMPARE(got.statesConfirmed, 2);
            QCOMPARE(got.zones, 6);
            QCOMPARE(got.zonesConfirmed, 3);
        };
        check(m_store->totals());
        LogFilter filter;
        filter.states = {"MA", "GA"};
        const LogTotals some = m_store->totals(filter);
        QCOMPARE(some.contacts, 2);
        QCOMPARE(some.states, 2);
        QCOMPARE(some.statesConfirmed, 1);
        // One more country, and gone again once it is deleted.
        const QUuid uid = addContact(*m_store, "ZL2QRA", kNow, "20m", "SSB", {{"LOTW_QSL_RCVD", "Y"}});
        QCOMPARE(m_store->totals().countriesConfirmed, 3);
        QVERIFY(remove(*m_store, uid));
        check(m_store->totals());
    }

    void dupes()
    {
        const auto isDupe = [&](const QString& call, const QString& band, const QString& group, const QDateTime& now,
                                const QString& contest = {}) { return m_store->worked(call, band, group, now, contest).dupe; };
        QVERIFY(!addContact(*m_store, "W1QRA", kNow, "20m", "FT8").isNull());
        QVERIFY(!addContact(*m_store, "W1QRA", kNow.addDays(-400), "40m", "SSB", {{"CONTEST_ID", "ARRL-FIELD-DAY"}}).isNull());
        const qint64 day = 24 * 60 * 60;
        QVERIFY(isDupe(" w1qra ", "20M", ContactFields::modeGroup("MFSK", "FT4"), kNow.addSecs(day - 60)));
        QCOMPARE(m_store->worked("W1QRA", "20m", "DATA", kNow.addSecs(60), {}).dupeAt, kNow);
        QVERIFY(!isDupe("W1QRA", "20m", "DATA", kNow.addSecs(day + 60)));
        QVERIFY(!isDupe("W1QRA", "20m", "DATA", kNow.addSecs(-3600)));
        QVERIFY(!isDupe("W1QRA", "40m", "DATA", kNow));
        QVERIFY(!isDupe("W1QRA", "20m", "PHONE", kNow));
        QVERIFY(!isDupe("W1QRB", "20m", "DATA", kNow));
        QVERIFY(isDupe("W1QRA", "40m", ContactFields::modeGroup("FM", {}), kNow, "arrl-field-day"));
        QVERIFY(!isDupe("W1QRA", "40m", "PHONE", kNow, "CQ-WW-SSB"));
        QVERIFY(!isDupe("W1QRA", "40m", "PHONE", kNow));
        // Outside the contest's own contacts the last 24 hours still count.
        QVERIFY(isDupe("W1QRA", "20m", "DATA", kNow, "CQ-WW-SSB"));
    }

    void workedAndEarlier()
    {
        const auto status = [&](const QString& call, const QString& band, const QString& group) {
            const WorkedStatus got = m_store->worked(call, band, group, kNow, {});
            QStringList out{got.country};
            if (got.newCountry) { out << "country"; }
            if (got.newBand) { out << "band"; }
            if (got.newMode) { out << "mode"; }
            if (got.needQsl) { out << "qsl"; }
            return out.join(u' ');
        };
        QCOMPARE(status("JA1QRA", "20m", "CW"), "Japan country");
        const QUuid old = addContact(*m_store, "JA1QRA", kNow.addDays(-9), "20m", "CW");
        QCOMPARE(status("JA2QRB", "20m", "CW"), "Japan qsl");
        QCOMPARE(status("JA2QRB", "20m", "PHONE"), "Japan mode");
        QCOMPARE(status("JA2QRB", "15m", "CW"), "Japan band");
        QVERIFY(!addContact(*m_store, "JA1QRA", kNow.addDays(-8), "15m", "SSB", {{"EQSL_QSL_RCVD", "Y"}}).isNull());
        QCOMPARE(status("JA2QRB", "20m", "CW"), "Japan qsl");
        const QUuid card = addContact(*m_store, "JA1QRC", kNow.addDays(-7), "15m", "SSB", {{"QSL_RCVD", "Y"}});
        QCOMPARE(status("JA2QRB", "20m", "CW"), "Japan");
        QCOMPARE(status("G4QRA/MM", "20m", "CW"), "");
        QCOMPARE(status("", "", ""), "");

        QCOMPARE(m_store->earlierWith("ja1qra", 10).size(), 2);
        QCOMPARE(m_store->earlierWith("JA1QRA", 1).first().entry.band, "15m");
        QVERIFY(remove(*m_store, card));
        QCOMPARE(status("JA2QRB", "20m", "CW"), "Japan qsl");
        QVERIFY(remove(*m_store, old));
        QCOMPARE(m_store->earlierWith("JA1QRA", 10).size(), 1);
        QCOMPARE(status("JA2QRB", "20m", "CW"), "Japan band");
    }

    void deletedContactsAreLeftOut()
    {
        const QUuid gone = addContact(*m_store, "W1QRA", kNow, "20m", "SSB", {{"STATE", "MA"}});
        QVERIFY(!addContact(*m_store, "JA1QRA", kNow, "20m", "SSB").isNull());
        QVERIFY(m_store->worked("W1QRA", "20m", "PHONE", kNow, {}).dupe);
        QVERIFY(remove(*m_store, gone));
        QCOMPARE(found(*m_store, {}), QStringList("JA1QRA"));
        LogFilter filter;
        filter.states = {"MA"};
        QCOMPARE(found(*m_store, filter), QStringList());
        const WorkedStatus status = m_store->worked("W1QRA", "20m", "PHONE", kNow, {});
        QVERIFY(!status.dupe && status.newCountry);
        filter.deleted = true;
        QCOMPARE(found(*m_store, filter), QStringList("W1QRA"));
        const LogContact row = m_store->page(filter, {}, 0, 1).rows.first();
        QCOMPARE(row.uid, gone);
        QCOMPARE(row.rev, 2);
        QVERIFY(row.deletedAt.isValid());
        QCOMPARE(m_store->totals(filter).states, 1);
    }

    void questions()
    {
        const QUuid a = addContact(*m_store, "W1QRA", kNow, "20m", "SSB");
        const QUuid b = addContact(*m_store, "W1QRA", kNow.addSecs(200), "20m", "SSB");
        QVERIFY(!addContact(*m_store, "JA1QRA", kNow, "20m", "SSB").isNull());
        LogFilter needsYou;
        needsYou.needsYou = true;
        QCOMPARE(found(*m_store, needsYou), QStringList());

        LogQuestion question{QUuid::createUuid(), QuestionKind::SameContact, {b, a}, {{"minutes", 3}}, kNow, {}};
        QVERIFY2(m_store->saveQuestion(question), qPrintable(m_store->error()));
        QCOMPARE(m_store->openQuestions().size(), 1);
        LogQuestion got = m_store->openQuestions().first();
        QCOMPARE(got.id, question.id);
        QCOMPARE(got.contacts, question.contacts);
        QCOMPARE(got.details, question.details);
        QCOMPARE(got.askedAt, kNow);
        QCOMPARE(found(*m_store, needsYou), QStringList({"W1QRA", "W1QRA"}));

        // Asked again under another name and in another order.
        LogQuestion again{QUuid::createUuid(), QuestionKind::SameContact, {a, b}, {{"minutes", 4}}, kNow.addDays(1), {}};
        QVERIFY(m_store->saveQuestion(again));
        QCOMPARE(m_store->openQuestions().size(), 1);
        got = m_store->openQuestions().first();
        QCOMPARE(got.id, question.id);
        QCOMPARE(got.askedAt, kNow);
        QCOMPARE(got.details, again.details);
        // Another kind, or other contacts, is another question.
        LogQuestion other{QUuid::createUuid(), QuestionKind::GoneFromWavelog, {a}, {}, kNow.addDays(2), {}};
        QVERIFY(m_store->saveQuestion(other));
        QCOMPARE(m_store->openQuestions().size(), 2);

        question.answer = "keep-one";
        QVERIFY(m_store->saveQuestion(question));
        QCOMPARE(m_store->openQuestions().size(), 1);
        QCOMPARE(m_store->openQuestions().first().kind, QuestionKind::GoneFromWavelog);
        QCOMPARE(found(*m_store, needsYou).size(), 1);
        // A late copy of the question does not open it again.
        LogQuestion late = question;
        late.answer.clear();
        QVERIFY(m_store->saveQuestion(late));
        QCOMPARE(m_store->openQuestions().size(), 1);
        late.answer = "keep-both";
        QVERIFY(!m_store->saveQuestion(late));
        QCOMPARE(m_store->error(), "This question was already answered.");
        // Once answered, the same thing can come up again.
        QVERIFY(m_store->saveQuestion(again));
        QCOMPARE(m_store->openQuestions().size(), 2);

        QVERIFY(!m_store->saveQuestion({}));
        QCOMPARE(m_store->openQuestions().size(), 2);
    }

    void rowsWithTheirOwnRevision()
    {
        const QJsonObject home{{"id", "home"}, {"name", "Home"}, {"callsign", "W1QRA"}, {"grid", "FN42"}, {"watts", 100.0}};
        QVERIFY2(m_store->saveLocation(home), qPrintable(m_store->error()));
        QVERIFY(m_store->saveLocation({{"id", "cabin"}, {"name", "cabin"}, {"summit", "W4C/TT-903"}}));
        QJsonObject expected = home;
        expected.insert("rev", 1);
        QCOMPARE(m_store->locations().size(), 2);
        QCOMPARE(m_store->locations().at(0).value("id").toString(), "cabin");
        QCOMPARE(m_store->locations().at(1), expected);
        QJsonObject changed{{"id", "home"}, {"rev", 40}, {"name", "Home"}, {"antenna", "Dipole"}};
        QVERIFY(m_store->saveLocation(changed));
        changed.insert("rev", 2);
        QCOMPARE(m_store->locations().at(1), changed);
        QVERIFY(!m_store->saveLocation({{"id", "x"}}));
        QVERIFY(!m_store->saveLocation({{"name", "No id"}}));
        QVERIFY(m_store->removeLocation("cabin"));
        QCOMPARE(m_store->locations().size(), 1);

        const QJsonObject view{{"id", "v1"}, {"name", "DX on 20"}, {"filter", withText("dx").toJson()}};
        QVERIFY(m_store->saveView(view) && m_store->saveView({{"id", "v0"}, {"name", "Later"}}) && m_store->saveView(view));
        expected = view;
        expected.insert("rev", 2);
        QCOMPARE(m_store->views().size(), 2);
        QCOMPARE(m_store->views().at(0), expected);
        QVERIFY(m_store->removeView("v1"));
        QCOMPARE(m_store->views().size(), 1);

        QCOMPARE(m_store->alerts().size(), 0);
        QVERIFY(m_store->saveAlert({{"id", "a1"}, {"on", true}, {"states", QJsonArray{"DE", "KY"}}}));
        QCOMPARE(m_store->alerts().first(), QJsonObject({{"id", "a1"}, {"rev", 1}, {"on", true}, {"states", QJsonArray{"DE", "KY"}}}));
        QVERIFY(m_store->removeAlert("a1"));
        QCOMPARE(m_store->alerts().size(), 0);
        // None of this is a change to a contact.
        QCOMPARE(m_store->headSeq(), 0);
    }

    // A log that could not be upgraded is read and added to, no more.
    void logNotUpgraded()
    {
        const QString path = m_dir->filePath("old.sqlite");
        {
            Raw raw(path);
            raw.one("CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                    "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)");
            raw.one("CREATE INDEX contacts_time ON contacts(utc DESC,id DESC)");
            raw.one("CREATE INDEX contacts_call ON contacts(callsign,utc)");
            raw.one("PRAGMA user_version=1");
            for (const LogEntry& e : invented().mid(0, 30)) {
                QSqlQuery query(raw.db);
                query.prepare("INSERT INTO contacts(callsign,utc,band,mode,adif) VALUES(?,?,?,?,?)");
                query.addBindValue(e.call);
                query.addBindValue(e.timeOn.toSecsSinceEpoch());
                query.addBindValue(e.band);
                query.addBindValue(e.mode);
                query.addBindValue(e.toAdifRecord().toUtf8());
                QVERIFY(query.exec());
            }
        }
        LogbookStore::setUpgradeFaultForTest([](int step) { return step == LogbookSchema::TablesCreated; });
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(store.readAndAddOnly());
        const LogPage page = store.page({}, {}, 5, 10);
        QCOMPARE(page.total, 30);
        QCOMPARE(page.rows.size(), 10);
        QCOMPARE(store.page({}, {}, 40, 10).rows.size(), 0);
        QCOMPARE(found(store, withText("celia mock")), QStringList("N5QTO"));
        QCOMPARE(store.earlierWith("N5QTO", 5).first().uid, store.page(withText("N5QTO"), {}, 0, 1).rows.first().uid);
        LogFilter filter;
        filter.bands = {"20m"};
        QCOMPARE(store.page(filter, {}, 0, 10).total, 0);
        QVERIFY(!store.error().isEmpty());
        const WorkedStatus status = store.worked("JA1QRA", "20m", "CW", kNow, {});
        QVERIFY(status.country == "Japan" && !status.newCountry && !status.dupe);
        QVERIFY(store.openQuestions().isEmpty() && store.locations().isEmpty() && store.views().isEmpty());
        QVERIFY(!store.saveQuestion({QUuid::createUuid(), QuestionKind::SameContact, {QUuid::createUuid()}, {}, kNow, {}}));
        QVERIFY(!store.saveView({{"id", "v"}}));
        QVERIFY(!store.removeView("v"));
        QCOMPARE(store.error(), "This cannot be saved until the logbook is upgraded.");
        QCOMPARE(Raw(path).one("SELECT count(*) FROM sqlite_master WHERE name='views'").toInt(), 0);
    }

    void everyFilterUsesAnIndex_data()
    {
        QTest::addColumn<QJsonObject>("filter");
        QTest::addColumn<QString>("index"); // Of the total. Empty when any will do.
        const auto list = [](const char* value) { return QJsonArray{value}; };
        QTest::newRow("everything") << QJsonObject() << "contacts_deleted_at";
        QTest::newRow("text") << QJsonObject{{"text", "x"}} << "contacts_deleted_at";
        QTest::newRow("band") << QJsonObject{{"bands", list("20m")}} << "contacts_band";
        QTest::newRow("bands") << QJsonObject{{"bands", QJsonArray{"20m", "40m"}}} << "contacts_band";
        QTest::newRow("mode") << QJsonObject{{"modeGroups", list("CW")}} << "contacts_mode_group";
        QTest::newRow("country") << QJsonObject{{"countries", list("Japan")}} << "contacts_country";
        QTest::newRow("continent") << QJsonObject{{"continents", list("AS")}} << "contacts_continent";
        QTest::newRow("state") << QJsonObject{{"states", list("TX")}} << "contacts_state";
        QTest::newRow("grid") << QJsonObject{{"grids", list("FN42")}} << "";
        QTest::newRow("location") << QJsonObject{{"locations", list("home")}} << "contacts_location_id";
        QTest::newRow("from") << QJsonObject{{"from", "2026-01-01T00:00:00Z"}} << "contacts_deleted_at";
        QTest::newRow("to") << QJsonObject{{"to", "2026-01-01T00:00:00Z"}} << "contacts_deleted_at";
        QTest::newRow("contest") << QJsonObject{{"contestId", "X"}} << "contacts_contest_id";
        QTest::newRow("park") << QJsonObject{{"park", "US-1"}} << "";
        QTest::newRow("summit") << QJsonObject{{"summit", "W4C/TT-903"}} << "";
        QTest::newRow("confirmed") << QJsonObject{{"confirmed", true}} << "contacts_confirmed";
        QTest::newRow("not confirmed") << QJsonObject{{"confirmed", false}} << "contacts_confirmed";
        QTest::newRow("deleted") << QJsonObject{{"deleted", true}} << "contacts_deleted_at";
        QTest::newRow("needs you") << QJsonObject{{"needsYou", true}} << "";
    }
    void everyFilterUsesAnIndex()
    {
        QFETCH(QJsonObject, filter);
        QFETCH(QString, index);
        const QStringList plans = m_store->queryPlanForTest(LogFilter::fromJson(filter));
        QCOMPARE(plans.size(), 2);
        for (const QString& plan : plans) {
            QVERIFY2(plan.contains("SEARCH contacts USING ") && !plan.contains("SCAN contacts"), qPrintable(plan));
            QVERIFY2(plan.contains("INDEX"), qPrintable(plan));
        }
        QVERIFY2(index.isEmpty() || plans.first().contains("INDEX " + index + " "), qPrintable(plans.first()));
    }

    void aLargeLogAnswersQuickly()
    {
        constexpr int kContacts = 100000;
        struct Template {
            QVector<QPair<QString, QVariant>> columns;
            QByteArray adif;
        };
        QVector<Template> templates;
        for (const LogEntry& entry : invented()) {
            templates.append({LogbookSchema::searchColumns(entry), entry.toAdifRecord().toUtf8()});
        }
        {
            Raw raw(m_path);
            QString names, marks;
            for (const auto& column : templates.first().columns) {
                names += "," + column.first;
                marks += ",?";
            }
            QVERIFY(raw.db.transaction());
            QSqlQuery query(raw.db);
            QVERIFY(query.prepare("INSERT INTO contacts(uid,rev,adif" + names + ") VALUES(?,1,?" + marks + ")"));
            const qint64 start = kNow.toSecsSinceEpoch() - qint64(kContacts) * 600;
            for (int i = 0; i < kContacts; ++i) {
                const Template& from = templates.at(i % templates.size());
                int at = 0;
                query.bindValue(at++, QUuid::createUuid().toString(QUuid::WithoutBraces));
                query.bindValue(at++, from.adif);
                for (const auto& column : from.columns) {
                    query.bindValue(at++, column.first == "utc" ? QVariant(start + qint64(i) * 600)
                                        : column.first == "search_text"
                                        ? QVariant(column.second.toString() + QStringLiteral(" number%1").arg(i))
                                        : column.second);
                }
                QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
            }
            query.finish();
            QVERIFY(raw.db.commit());
        }
        const auto timed = [&](const char* what, const std::function<qint64()>& ask) {
            QElapsedTimer timer;
            timer.start();
            const qint64 count = ask();
            const qint64 ms = timer.elapsed();
            qInfo().noquote() << QStringLiteral("%1 contacts, %2: %3 found in %4 ms")
                                     .arg(kContacts).arg(QLatin1StringView(what)).arg(count).arg(ms);
            QVERIFY(count > 0);
            QVERIFY2(ms < 1000, what);
        };
        const auto page = [&](const LogFilter& filter, const LogSort& sort = {}) {
            return [this, filter, sort] {
                const LogPage got = m_store->page(filter, sort, 0, 100);
                return got.rows.size() == std::min<qint64>(got.total, 100) ? got.total : -1;
            };
        };
        LogFilter band;
        band.bands = {"20m"};
        LogFilter several;
        several.bands = {"20m", "40m"};
        several.modeGroups = {"PHONE"};
        several.confirmed = 1;
        LogFilter grid;
        grid.grids = {"FN42"};
        timed("everything", page({}));
        timed("one band", page(band));
        timed("bands, mode and confirmed", page(several));
        timed("grid", page(grid));
        for (const char* const first : {"country", "band", "state"}) {
            LogFilter filter;
            filter.first = first;
            timed(first, page(filter));
        }
        timed("words", page(withText("celia mock")));
        timed("one contact by a word", page(withText("number77777")));
        timed("sorted by country", page({}, {"country", false}));
        timed("sorted by band", page({}, {"band", false}));
        timed("totals", [&] { return qint64(m_store->totals().countries); });
        timed("worked before", [&] {
            const WorkedStatus got = m_store->worked("W1QRA", "2m", "PHONE", kNow, "CQ-WW-SSB");
            return qint64(got.newBand);
        });
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<LogbookStore> m_store;
    QString m_path;
};

QTEST_GUILESS_MAIN(TestLogbookQueries)
#include "tst_logbook_queries.moc"
