// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test of the station log's awards.
#include "core/LogbookStore.h"
#include "core/logbook/Awards.h"
#include "core/logbook/Confirmations.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogStatistics.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>

using namespace NereusSDR;

namespace {

const QString kFolder = QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/");

QJsonObject counts(const QMap<QString, AwardCount>& from, const char* worked)
{
    QJsonObject out;
    for (auto it = from.cbegin(); it != from.cend(); ++it) {
        out.insert(it.key(), QJsonObject{{QLatin1StringView(worked), it->worked}, {"confirmed", it->confirmed}});
    }
    return out;
}

// An answer as awards-expected.json has it.
QJsonObject asJson(const AwardResult& result)
{
    QJsonObject entries;
    for (const AwardRow& row : result.rows) {
        entries.insert(row.key, QJsonObject{{"contacts", row.worked}, {"confirmed", row.confirmed},
                                            {"byBand", counts(row.byBand, "contacts")}, {"byModeGroup", counts(row.byModeGroup, "contacts")}});
    }
    return {{"worked", result.worked}, {"confirmed", result.confirmed}, {"byBand", counts(result.byBand, "worked")},
            {"byModeGroup", counts(result.byModeGroup, "worked")}, {"entries", entries}};
}

} // namespace

class TestAwards : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QFile file(kFolder + "awards-expected.json");
        QVERIFY(file.open(QIODevice::ReadOnly));
        m_expected = QJsonDocument::fromJson(file.readAll()).object();
        QVERIFY(!m_expected.isEmpty());
        QVERIFY(m_store.open(m_dir.filePath("log.sqlite")));
        LogbookStore::ImportResult imported;
        QVERIFY(m_store.importAdif(kFolder + "awards.adi", imported));
        QCOMPARE(imported.inserted, 62);
        LogSort oldest;
        oldest.descending = false;
        const QVector<LogContact> contacts = m_store.page(LogFilter(), oldest, 0, -1).rows;
        const QJsonArray lines = m_expected["lines"].toArray();
        QCOMPARE(contacts.size(), lines.size());
        ChangeSet set;
        set.opId = QUuid::createUuid();
        for (const auto& value : lines) {
            const QJsonObject line = value.toObject();
            if (!line["deleted"].toBool()) { continue; }
            const auto found = std::find_if(contacts.cbegin(), contacts.cend(),
                                            [&](const LogContact& one) { return one.entry.call == line["call"].toString(); });
            QVERIFY(found != contacts.cend());
            set.changes.append({found->uid, LogAction::Delete, found->rev, {}});
        }
        QCOMPARE(set.changes.size(), 1);
        QCOMPARE(m_store.apply(set).status, ApplyResult::Status::Applied);
    }

    void agreesWithTheCasesWorkedOutByHand_data()
    {
        QTest::addColumn<int>("award");
        for (const Award award : kAwards) { QTest::newRow(qPrintable(awardId(award))) << static_cast<int>(award); }
    }
    void agreesWithTheCasesWorkedOutByHand()
    {
        QFETCH(int, award);
        const AwardResult result = awards(m_store, static_cast<Award>(award));
        QVERIFY2(result.problem.isEmpty(), qPrintable(result.problem));
        const QJsonObject expected = m_expected["awards"].toObject()[awardId(result.award)].toObject();
        const QJsonObject found = asJson(result);
        QStringList keys = expected["entries"].toObject().keys();
        QCOMPARE(found["entries"].toObject().keys(), keys);
        for (const QString& key : std::as_const(keys)) {
            const QJsonValue one = found["entries"].toObject()[key];
            const QJsonValue other = expected["entries"].toObject()[key];
            QVERIFY2(one == other, qPrintable(key + ": " + QJsonDocument(one.toObject()).toJson(QJsonDocument::Compact)));
        }
        QCOMPARE(found, expected);
    }

    void onlyLotwAndCardsConfirmThree()
    {
        const QJsonObject by = m_expected["confirmedBy"].toObject();
        for (const Award award : kAwards) {
            QCOMPARE(isConfirmedByCardsOnly(award), by[awardId(award)].toArray() == (QJsonArray{"lotw", "card"}));
            QCOMPARE(awardWithId(awardId(award)), std::optional(award));
        }
    }

    // LoTW, cards and eQSL: https://www.wia.org.au/members/wiadxawards/wac/
    void qrzDoesNotConfirmAContinent()
    {
        for (const Award award : kAwards) {
            QCOMPARE(isConfirmedByQrz(award), m_expected["confirmedBy"].toObject()[awardId(award)].toArray().contains("qrz"));
        }
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        const auto add = [&store](const char* call, const char* field, const char* value) {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.changes.append({QUuid::createUuid(), LogAction::Add, 0,
                                {{"CALL", call}, {"QSO_DATE", "20260101"}, {"TIME_ON", "120000"}, {"BAND", "20m"}, {"MODE", "CW"}, {field, value}}});
            return store.apply(set).status == ApplyResult::Status::Applied;
        };
        QVERIFY(add("ZS6QRA", "APP_QRZLOG_STATUS", "C") && add("JA1QRA", "EQSL_QSL_RCVD", "Y") && add("PY2QRA", "LOTW_QSL_RCVD", "Y"));
        QCOMPARE(needed(store, Award::Continents), (QStringList{"NA", "EU", "AF", "OC"}));
        QCOMPARE(awards(store, Award::Wpx).confirmed, 3);
        QCOMPARE(awards(store, Award::Dxcc).confirmed, 1);
    }

    void atSeaCountsForNoPlace()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        const auto add = [&store](const QString& call, const QMap<QString, QString>& more) {
            QMap<QString, QString> fields{{"CALL", call}, {"QSO_DATE", "20260101"}, {"TIME_ON", "120000"}, {"BAND", "20m"}, {"MODE", "CW"},
                                          {"STATE", "MA"}, {"CNTY", "MA,Essex"}, {"CQZ", "5"}, {"COUNTRY", "Bermuda"}};
            fields.insert(more);
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.changes.append({QUuid::createUuid(), LogAction::Add, 0, fields});
            return store.apply(set).status == ApplyResult::Status::Applied;
        };
        QVERIFY(add("VP9QXA/MM", {}) && add("W1QRA/AM", {{"LOTW_QSL_RCVD", "Y"}}));
        constexpr Award places[] = {Award::Dxcc, Award::States, Award::CqZones, Award::Continents, Award::Counties};
        for (const Award award : places) { QCOMPARE(awards(store, award).worked, 0); }
        QCOMPARE(awards(store, Award::Wpx).worked, 2);
        const LogTotals totals = store.totals();
        QCOMPARE(totals.contacts, 2);
        QVERIFY(totals.countries == 0 && totals.states == 0 && totals.zones == 0);
        QCOMPARE(statistics(store, {}).countriesWorked, 0);
        QVERIFY(Confirmations::whoToAsk(store).isEmpty());
        // The country that the operator set stays.
        QVERIFY(add("VP9QXB/MM", {{ContactFields::kCountryCorrected, "Y"}, {"STATE", ""}, {"CNTY", ""}}));
        QCOMPARE(awards(store, Award::Dxcc).rows.value(0).key, "VP9");
        QCOMPARE(store.totals().countries, 1);
        QCOMPARE(statistics(store, {}).countriesWorked, 1);
        const QVector<CardToAsk> ask = Confirmations::whoToAsk(store);
        QVERIFY(!ask.isEmpty());
        for (const CardToAsk& one : ask) { QCOMPARE(one.contact.entry.call, "VP9QXB/MM"); }
    }

    // The same numbers as at the top of the window.
    void agreesWithTheTotalsOfTheLog()
    {
        const LogTotals totals = m_store.totals();
        const AwardResult countries = awards(m_store, Award::Dxcc);
        const AwardResult states = awards(m_store, Award::States);
        const AwardResult zones = awards(m_store, Award::CqZones);
        QCOMPARE(totals.countries, countries.worked);
        QCOMPARE(totals.countriesConfirmed, countries.confirmed);
        QCOMPARE(totals.states, states.worked);
        QCOMPARE(totals.statesConfirmed, states.confirmed);
        QCOMPARE(totals.zones, zones.worked);
        QCOMPARE(totals.zonesConfirmed, zones.confirmed);
        LogFilter filter;
        filter.bands = {"20m"};
        QCOMPARE(m_store.totals(filter).statesConfirmed, awards(m_store, Award::States, {"20m", {}}).confirmed);
    }

    // The counts are kept for the next panel that asks, but no longer than they hold.
    void countsAgainAfterAChange()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("log.sqlite");
        LogbookStore store, other;
        QVERIFY(store.open(path));
        LogbookStore::ImportResult imported;
        QVERIFY(store.importAdif(kFolder + "awards.adi", imported));
        const int before = awards(store, Award::Dxcc).worked;
        QVERIFY(before > 1);
        QCOMPARE(awards(store, Award::Dxcc).worked, before);
        const auto remove = [](LogbookStore& from) {
            const LogContact last = from.page({}, {}, 0, 1).rows.value(0);
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.changes.append({last.uid, LogAction::Delete, last.rev, {}});
            return from.apply(set).status == ApplyResult::Status::Applied;
        };
        const auto contacts = [&store] {
            int all = 0;
            for (const AwardRow& row : awards(store, Award::CqZones).rows) { all += row.worked; }
            return all;
        };
        const int all = contacts();
        QVERIFY(remove(store));
        QCOMPARE(contacts(), all - 1);
        QVERIFY(other.open(path)); // As another program would.
        QVERIFY(remove(other));
        QCOMPARE(contacts(), all - 2);
    }

    // An award leaves 60m out. The operator's own log does not.
    void sixtyMetersCountsForNeitherDxccNorStates()
    {
        for (const Award award : kAwards) {
            const bool counts = award != Award::Dxcc && award != Award::States;
            QCOMPARE(countsOnBand(award, "60m"), counts);
            QVERIFY(countsOnBand(award, "40m") && countsOnBand(award, {}));
            const AwardResult there = awards(m_store, award, {"60m", {}});
            QCOMPARE(there.bandCounts, counts);
            if (counts) { continue; }
            QCOMPARE(there.worked, 0);
            QVERIFY(needed(there).isEmpty()); // Nothing is needed on a band that does not count.
        }
        QVERIFY(needed(m_store, Award::Dxcc).contains("OY"));
        QVERIFY(needed(m_store, Award::States).contains("UT"));
        LogFilter there;
        there.bands = {"60m"};
        const LogTotals totals = m_store.totals(there);
        QCOMPARE(totals.contacts, 2);
        QCOMPARE(totals.countries, 0);
        QCOMPARE(totals.states, 0);
        QCOMPARE(totals.zonesConfirmed, 2);

        const QDateTime now = QDateTime::fromString("2026-12-01T00:00:00Z", Qt::ISODate);
        QVERIFY(m_store.worked("OY3QTT", "20m", "CW", now, {}).newBand);
        QVERIFY(!m_store.worked("OY3QTT", "20m", "CW", now, {}).newCountry);
        there.first = "country";
        QCOMPARE(m_store.page(there, {}, 0, 0).total, 1);
        there.first = "state";
        QCOMPARE(m_store.page(there, {}, 0, 0).total, 1);
    }

    void listsWhatIsNeeded()
    {
        for (const auto& value : m_expected["needed"].toArray()) {
            const QJsonObject one = value.toObject();
            const QStringList found = needed(m_store, *awardWithId(one["award"].toString()),
                                             {one["band"].toString(), one["modeGroup"].toString()});
            QCOMPARE(QJsonArray::fromStringList(found), one["entries"].toArray());
        }
        QCOMPARE(awardEntries(Award::Dxcc).size(), 340); // The current DXCC list.
        QCOMPARE(needed(m_store, Award::Dxcc).size(), 340 - awards(m_store, Award::Dxcc).confirmed);
    }

    // Every number opens as many contacts as it counts.
    void everyFigureFindsItsContacts()
    {
        const auto contacts = [this](const Award award, const QStringList& entries, int confirmed, const QString& band, const QString& group) {
            LogFilter filter;
            filter.award = awardId(award);
            filter.awardEntries = entries;
            filter.confirmed = confirmed;
            if (!band.isEmpty()) { filter.bands = QStringList{band}; }
            if (!group.isEmpty()) { filter.modeGroups = QStringList{group}; }
            const LogFilter again = LogFilter::fromJson(filter.toJson());
            const LogPage page = m_store.page(again, {}, 0, 0);
            return m_store.error().isEmpty() ? page.total : -1;
        };
        for (const Award award : kAwards) {
            const AwardResult result = awards(m_store, award);
            QSet<qint64> each;
            for (const AwardRow& row : result.rows) {
                QCOMPARE(contacts(award, {row.key}, -1, {}, {}), row.worked);
                QCOMPARE(contacts(award, {row.key}, 1, {}, {}), row.confirmed);
                for (auto band = row.byBand.cbegin(); band != row.byBand.cend(); ++band) {
                    QCOMPARE(contacts(award, {row.key}, -1, band.key(), {}), band->worked);
                    QCOMPARE(contacts(award, {row.key}, 1, band.key(), {}), band->confirmed);
                }
                for (auto group = row.byModeGroup.cbegin(); group != row.byModeGroup.cend(); ++group) {
                    QCOMPARE(contacts(award, {row.key}, -1, {}, group.key()), group->worked);
                }
            }
            int counting = 0;
            for (const auto& line : m_expected["lines"].toArray()) {
                counting += line.toObject()["counts"].toObject().contains(awardId(award)) ? 1 : 0;
            }
            QCOMPARE(contacts(award, {}, -1, {}, {}), counting);
        }
        LogFilter unknown;
        unknown.award = "somethingNewer";
        QCOMPARE(m_store.page(unknown, {}, 0, 0).total, 0);
    }

    void findsThePrefix_data()
    {
        QTest::addColumn<QString>("call");
        QTest::addColumn<QString>("prefix");
        for (const auto& value : m_expected["prefixes"].toArray()) {
            const QJsonObject one = value.toObject();
            QTest::addRow("%s", qPrintable("call " + one["call"].toString())) << one["call"].toString() << one["prefix"].toString();
        }
    }
    void findsThePrefix()
    {
        QFETCH(QString, call);
        QFETCH(QString, prefix);
        QCOMPARE(wpxPrefix(call), prefix);
    }

    // What a record can hold and no award has.
    void oddValuesCountForNothing()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        ChangeSet set;
        set.opId = QUuid::createUuid();
        const QMap<QString, QString> odd{{"CALL", "W1QRA"}, {"QSO_DATE", "20260101"}, {"TIME_ON", "120000"}, {"BAND", "20m"}, {"MODE", "CW"},
                                         {"GRIDSQUARE", "\"]"}, {"VUCC_GRIDS", "FN\"42\\,["}, {"SIG", "POTA"}, {"SIG_INFO", "\"US-1\\"},
                                         {"IOTA", "everywhere"}, {"CNTY", "ZZ,Nowhere"}, {"SOTA_REF", "/"}};
        set.changes.append({QUuid::createUuid(), LogAction::Add, 0, odd});
        QCOMPARE(store.apply(set).status, ApplyResult::Status::Applied);
        for (const Award award : {Award::Grids, Award::Parks, Award::Iota, Award::Counties, Award::Summits, Award::States}) {
            const AwardResult result = awards(store, award);
            QCOMPARE(result.problem, QString());
            QVERIFY2(result.rows.isEmpty(), qPrintable(awardId(award)));
            LogFilter filter;
            filter.award = awardId(award);
            QCOMPARE(store.page(filter, {}, 0, 0).total, 0);
            QCOMPARE(store.error(), QString());
        }
        QCOMPARE(awards(store, Award::Dxcc).worked, 1);
    }

    void saysWhyThereIsNoAnswer()
    {
        LogbookStore closed;
        QVERIFY(!closed.open({}));
        const AwardResult result = awards(closed, Award::Dxcc);
        QVERIFY(result.rows.isEmpty());
        QVERIFY(!result.problem.isEmpty());
        QVERIFY(needed(result).isEmpty());
    }

private:
    QTemporaryDir m_dir;
    LogbookStore m_store;
    QJsonObject m_expected;
};

QTEST_GUILESS_MAIN(TestAwards)
#include "tst_awards.moc"
