// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of what a spot is worth to the log.
#include "core/DxccColorProvider.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/SpotRanking.h"
#include "models/SpotModel.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;

namespace {

const QDateTime kNow = QDateTime::fromString("2026-12-20T18:30:00Z", Qt::ISODate);

SpotData heard(int index, const QString& call, double mhz, const QString& mode, int minutesAgo, const QString& source = "Cluster")
{
    SpotData out;
    out.index = index;
    out.callsign = call;
    out.rxFreqMhz = mhz;
    out.mode = mode;
    out.source = source;
    out.timestamp = kNow.addSecs(-60 * minutesAgo);
    return out;
}

} // namespace

class TestSpotRanking : public QObject {
    Q_OBJECT
private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<LogbookStore> m_store;

    QUuid add(const QString& call, const QString& band, const QString& mode, bool confirmed = false)
    {
        ChangeSet set;
        set.opId = QUuid::createUuid();
        const QUuid uid = QUuid::createUuid();
        QMap<QString, QString> fields{{"CALL", call}, {"BAND", band}, {"MODE", mode}, {"QSO_DATE", "20260101"}, {"TIME_ON", "120000"}};
        if (confirmed) { fields.insert("LOTW_QSL_RCVD", "Y"); }
        set.changes = {{uid, LogAction::Add, 0, fields}};
        return m_store->apply(set).status == ApplyResult::Status::Applied ? uid : QUuid();
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_store = std::make_unique<LogbookStore>();
        QVERIFY2(m_store->open(m_dir->filePath("log.sqlite")), qPrintable(m_store->error()));
        // Germany is confirmed on 20m CW, Japan is worked there only.
        QVERIFY(!add("DL1QRA", "20m", "CW", true).isNull());
        QVERIFY(!add("JA1QRA", "20m", "CW").isNull());
    }
    void cleanup()
    {
        m_store.reset();
        m_dir.reset();
    }

    void ordersByNeedAndThenTheNewest()
    {
        const auto ranking = SpotRanking::rank(*m_store, {
            heard(1, "DL2QRB", 14.020, "CW", 1),   // Worked.
            heard(2, "JA2QRC", 14.021, "CW", 1),   // Not confirmed.
            heard(3, "DL3QRD", 14.250, "SSB", 1),  // New for phone.
            heard(4, "DL4QRE", 7.010, "CW", 9),    // New on 40m.
            heard(5, "JA5QRF", 21.010, "CW", 2),   // New on 15m.
            heard(6, "ZL6QRG", 14.030, "CW", 25)}); // New country.
        QStringList rows;
        for (const RankedSpot& spot : ranking.spots) { rows << spot.call + ": " + SpotRanking::words(spot); }
        QCOMPARE(rows, QStringList({"ZL6QRG: New country", "JA5QRF: New on 15m", "DL4QRE: New on 40m",
                                    "DL3QRD: New for phone on 20m", "JA2QRC: Country not confirmed", "DL2QRB: Worked before"}));
        QCOMPARE(ranking.spots.first().country, "New Zealand");
        QCOMPARE(ranking.spots.first().hz, 14030000);
        QCOMPARE(ranking.needs.size(), 6);
        QCOMPARE(ranking.needs.value(SpotRanking::keyOf("ja2qrc", 14.021, "CW")), SpotNeed::NotConfirmed);
    }

    void severalSourcesAreOneRow()
    {
        const auto ranking = SpotRanking::rank(*m_store, {
            heard(1, "ZL1QRA", 14.0250, "CW", 12), heard(2, "zl1qra", 14.0251, "CW", 3, "RBN"),
            heard(3, "ZL1QRA", 14.0252, "", 1, "POTA"),        // Says no mode.
            heard(4, "ZL1QRA", 14.2500, "USB", 5),             // Also on phone.
            heard(5, "ZL1QRA", 7.0250, "CW", 5),               // Also on 40m.
            heard(6, "ZL1QRA", 14.0250, "CW", 0, "Memory"),    // Not a spot.
            heard(7, "ZL1QRA", 13.5, "CW", 0), heard(8, "", 14.0250, "CW", 0)});
        QCOMPARE(ranking.spots.size(), 3);
        QCOMPARE(ranking.spots.at(0).index, 3);
        QCOMPARE(ranking.spots.at(0).call, "ZL1QRA");
        QCOMPARE(ranking.spots.at(0).mode, "CW");
        QCOMPARE(ranking.spots.at(0).at, kNow.addSecs(-60));
    }

    void aStationSpottedWithoutAModeIsOneRowNearby()
    {
        // The band plan says data for 7.045, and another spot says CW.
        QCOMPARE(SpotRanking::modeGroupOf({}, 7.045), "DATA");
        const auto ranking = SpotRanking::rank(*m_store, {heard(1, "DL1QRA", 7.045, "", 1), heard(2, "DL1QRA", 7.0451, "CW", 8)});
        QCOMPARE(ranking.spots.size(), 1);
        QCOMPARE(ranking.spots.first().index, 1);
        QCOMPARE(ranking.spots.first().modeGroup, "CW");
        // Both labels say the same.
        QVERIFY(ranking.needs.contains(SpotRanking::keyOf("DL1QRA", 7.045, {})));
        QVERIFY(ranking.needs.contains(SpotRanking::keyOf("DL1QRA", 7.0451, "CW")));
        for (const char* mode : {"RADEV1", "RADE", "NORAV2", "PACEV1", "MONDRIAN1", "FreeDV 700D", "USB"}) { QCOMPARE(SpotRanking::modeGroupOf(mode, 14.236), "PHONE"); }
        QCOMPARE(SpotRanking::modeGroupOf("FT8", 14.074), "DATA");
    }

    void anUnknownCountryIsNotNeeded()
    {
        const auto ranking = SpotRanking::rank(*m_store, {heard(1, "G4QRA/MM", 14.02, "CW", 1)});
        QCOMPARE(ranking.spots.size(), 1);
        QCOMPARE(ranking.spots.first().need, SpotNeed::Worked);
        QCOMPARE(SpotRanking::words(ranking.spots.first()), "Country not known");
    }

    void followsTheLog()
    {
        const QVector<SpotData> spots{heard(1, "ZL1QRA", 14.025, "CW", 1)};
        QCOMPARE(SpotRanking::rank(*m_store, spots).spots.first().need, SpotNeed::NewCountry);
        const QUuid uid = add("ZL2QRB", "20m", "CW");
        QCOMPARE(SpotRanking::rank(*m_store, spots).spots.first().need, SpotNeed::NotConfirmed);
        ChangeSet set;
        set.opId = QUuid::createUuid();
        set.changes = {{uid, LogAction::Delete, 1, {}}};
        QCOMPARE(m_store->apply(set).status, ApplyResult::Status::Applied);
        QCOMPARE(SpotRanking::rank(*m_store, spots).spots.first().need, SpotNeed::NewCountry);
    }

    void alertRules()
    {
        RankedSpot spot;
        spot.call = "VP8/K1QRA";
        spot.country = "Falkland Islands";
        spot.band = "20m";
        spot.mode = "FT8";
        spot.modeGroup = "DATA";
        spot.need = SpotNeed::NewOnBand;
        const auto matches = [&spot](const QJsonObject& wanted) {
            QJsonObject json{{"id", "1"}, {"name", "Invented"}};
            for (auto it = wanted.begin(); it != wanted.end(); ++it) { json.insert(it.key(), it.value()); }
            const auto rule = AlertRule::fromJson(json);
            return rule && rule->matches(spot);
        };
        QVERIFY(matches({}));
        QVERIFY(matches({{"calls", QJsonArray{"W1", "VP8"}}}));
        QVERIFY(matches({{"calls", QJsonArray{"k1qra"}}}));
        QVERIFY(!matches({{"calls", QJsonArray{"P8"}}}));
        QVERIFY(matches({{"countries", QJsonArray{"Falkland Islands"}}, {"bands", QJsonArray{"20m"}}}));
        QVERIFY(!matches({{"countries", QJsonArray{"Falkland Islands"}}, {"bands", QJsonArray{"40m"}}}));
        QVERIFY(matches({{"modes", QJsonArray{"DATA"}}}));
        QVERIFY(matches({{"modes", QJsonArray{"ft8"}}}));
        QVERIFY(!matches({{"modes", QJsonArray{"CW"}}}));
        QVERIFY(matches({{"needs", QJsonArray{"newCountry", "newOnBand"}}}));
        QVERIFY(!matches({{"needs", QJsonArray{"newCountry"}}}));
        // One from a later version, which would match too much without it.
        QVERIFY(!AlertRule::fromJson({{"id", "1"}, {"needs", QJsonArray{"newGrid"}}}));
        spot.country.clear(); // Then nothing is known of what is needed.
        QVERIFY(!matches({{"needs", QJsonArray{"newOnBand"}}}));

        AlertRule rule{"7", "Invented", {"ZL"}, {"New Zealand"}, {"20m"}, {"CW"}, {SpotNeed::NewCountry, SpotNeed::NotConfirmed}, true, false};
        const QJsonObject json = rule.toJson();
        QStringList keys = json.keys();
        QCOMPARE(keys, QStringList({"bands", "calls", "countries", "id", "modes", "name", "needs", "on", "sound"}));
        QCOMPARE(json.value("needs").toArray(), QJsonArray({"newCountry", "notConfirmed"}));
        QCOMPARE(AlertRule::fromJson(json), rule);
    }

    void namesACountry()
    {
        QCOMPARE(ContactFields::countryNamed("new zealand"), "New Zealand");
        QCOMPARE(ContactFields::countryNamed("Sicily"), "Italy"); // As the log counts it.
        QCOMPARE(ContactFields::countryNamed("Atlantis"), "");
        QCOMPARE(ContactFields::countryNamed(""), "");
    }
};

QTEST_GUILESS_MAIN(TestSpotRanking)
#include "tst_spot_ranking.moc"
