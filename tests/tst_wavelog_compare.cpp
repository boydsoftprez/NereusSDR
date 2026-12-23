// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests for comparing the log with Wavelog.
#include "core/LogbookStore.h"
#include "core/wavelog/WavelogCompare.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QtTest>

using namespace NereusSDR;
using namespace NereusSDR::WavelogCompare;

namespace {

QJsonObject cases()
{
    QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/wavelog-compare-cases.json"));
    if (!file.open(QIODevice::ReadOnly)) { qFatal("no cases"); }
    return QJsonDocument::fromJson(file.readAll()).object();
}

QVector<Values> logIn(const QJsonValue& json)
{
    QVector<Values> out;
    for (const QJsonValue& row : json.toArray()) {
        Values values;
        const QJsonObject object = row.toObject();
        for (auto it = object.begin(); it != object.end(); ++it) { values.insert(it.key(), it.value().toString()); }
        out.append(values);
    }
    return out;
}

QJsonArray jsonOf(const QVector<qsizetype>& places)
{
    QJsonArray out;
    for (const qsizetype place : places) { out.append(place); }
    return out;
}

QJsonArray jsonOf(const QVector<FirstLook::Pair>& pairs)
{
    QJsonArray out;
    for (const auto& pair : pairs) {
        QJsonArray one{pair.ours, pair.theirs};
        for (const QString& field : pair.fields) { one.append(field); }
        out.append(one);
    }
    return out;
}

QJsonObject metaOf(int page, int perPage, int count, int total, bool more)
{
    return {{"page", page}, {"per_page", perPage}, {"count", count}, {"total", total}, {"has_more", more}};
}

QJsonArray rowsFrom(int first, int last)
{
    QJsonArray out;
    for (int id = first; id <= last; ++id) { out.append(QJsonObject{{"id", id}}); }
    return out;
}

} // namespace

class TestWavelogCompare : public QObject {
    Q_OBJECT
private slots:
    void eachField_data()
    {
        QTest::addColumn<QJsonObject>("one");
        for (const QJsonValue& one : cases()["fields"].toArray()) {
            QTest::newRow(qPrintable(one["name"].toString())) << one.toObject();
        }
    }
    void eachField()
    {
        QFETCH(QJsonObject, one);
        static const QMap<QString, FieldDecision> names{{"take", FieldDecision::Take}, {"send", FieldDecision::Send},
                                                        {"nothing", FieldDecision::Nothing}, {"ask", FieldDecision::Ask}};
        QVERIFY(names.contains(one["decision"].toString()));
        const std::optional<QString> agreed = one.contains("agreed") ? std::optional(one["agreed"].toString()) : std::nullopt;
        QCOMPARE(decide(one["field"].toString(), one["core"].toString(), one["now"].toString(), one["last"].toString(), agreed),
                 names.value(one["decision"].toString()));
    }

    void bothLogs_data()
    {
        QTest::addColumn<QJsonObject>("one");
        for (const QJsonValue& one : cases()["logs"].toArray()) {
            QTest::newRow(qPrintable(one["name"].toString())) << one.toObject();
        }
    }
    void bothLogs()
    {
        QFETCH(QJsonObject, one);
        const FirstLook look = compareLogs(logIn(one["ours"]), logIn(one["theirs"]));
        QCOMPARE(jsonOf(look.same), one["same"].toArray());
        QCOMPARE(jsonOf(look.different), one["different"].toArray());
        QCOMPARE(jsonOf(look.onlyWavelog), one["onlyWavelog"].toArray());
        QCOMPARE(jsonOf(look.onlyHere), one["onlyHere"].toArray());
        QCOMPARE(jsonOf(look.unsure.ours), one["unsureHere"].toArray());
        QCOMPARE(jsonOf(look.unsure.theirs), one["unsureWavelog"].toArray());
    }

    void aReadingCountsOnlyWhenWhole_data()
    {
        struct Page {
            QJsonValue rows;
            QJsonObject meta;
        };
        QTest::addColumn<QJsonArray>("rows");
        QTest::addColumn<QJsonArray>("metas");
        QTest::addColumn<bool>("whole");
        const auto add = [](const char* name, bool whole, const QList<Page>& pages) {
            QJsonArray rows, metas;
            for (const Page& page : pages) {
                rows.append(page.rows);
                metas.append(page.meta);
            }
            QTest::newRow(name) << rows << metas << whole;
        };
        add("one page", true, {{rowsFrom(1, 2), metaOf(1, 5, 2, 2, false)}});
        add("two pages", true, {{rowsFrom(1, 5), metaOf(1, 5, 5, 7, true)}, {rowsFrom(6, 7), metaOf(2, 5, 2, 7, false)}});
        add("exactly full pages", true, {{rowsFrom(1, 5), metaOf(1, 5, 5, 10, true)}, {rowsFrom(6, 10), metaOf(2, 5, 5, 10, false)}});
        add("an empty log", true, {{rowsFrom(1, 0), metaOf(1, 5, 0, 0, false)}});
        add("a page is missing", false, {{rowsFrom(1, 5), metaOf(1, 5, 5, 7, true)}});
        add("another page", false, {{rowsFrom(1, 5), metaOf(1, 5, 5, 12, true)}, {rowsFrom(11, 12), metaOf(3, 5, 2, 12, false)}});
        add("the total changes", false, {{rowsFrom(1, 5), metaOf(1, 5, 5, 7, true)}, {rowsFrom(6, 6), metaOf(2, 5, 1, 6, false)}});
        add("a contact twice", false, {{rowsFrom(1, 5), metaOf(1, 5, 5, 7, true)}, {rowsFrom(5, 6), metaOf(2, 5, 2, 7, false)}});
        add("fewer than the count", false, {{rowsFrom(1, 1), metaOf(1, 5, 2, 2, false)}});
        add("a short page", false, {{rowsFrom(1, 4), metaOf(1, 5, 4, 7, true)}, {rowsFrom(5, 7), metaOf(2, 5, 3, 7, false)}});
        add("empty with a total", false, {{rowsFrom(1, 0), metaOf(1, 5, 0, 7, false)}});
        add("it says there is no more", false, {{rowsFrom(1, 5), metaOf(1, 5, 5, 7, false)}});
        add("no contacts at all", false, {{QJsonValue(), metaOf(1, 5, 0, 0, false)}});
        add("no totals", false, {{rowsFrom(1, 2), {}}});
        add("a contact without a number", false, {{QJsonArray{QJsonObject{{"call", "K1ABC"}}}, metaOf(1, 5, 1, 1, false)}});
        add("other page sizes", false, {{rowsFrom(1, 5), metaOf(1, 5, 5, 9, true)}, {rowsFrom(6, 9), metaOf(2, 4, 4, 9, false)}});
    }
    void aReadingCountsOnlyWhenWhole()
    {
        QFETCH(QJsonArray, rows);
        QFETCH(QJsonArray, metas);
        QFETCH(bool, whole);
        WavelogReading reading;
        for (qsizetype i = 0; i < rows.size(); ++i) { reading.take(rows.at(i), metas.at(i).toObject()); }
        QCOMPARE(reading.isComplete(), whole);
        // Nothing that comes later makes a broken one good.
        reading.take(rowsFrom(1, 2), metaOf(1, 5, 2, 2, false));
        QVERIFY(!reading.isComplete());
    }

    void onlyNewContactsWereAskedFor()
    {
        WavelogReading reading(5);
        QCOMPARE(reading.take(rowsFrom(5, 6), metaOf(1, 5, 2, 2, false)), WavelogReading::State::Broken);
    }

    void whatWavelogSaysAsAdif()
    {
        const QJsonObject there{{"id", 4}, {"call", "K1ABC"}, {"qso_date", "2026-01-31 23:59:09"}, {"qso_date_off", "2026-02-01 00:03:00"},
            {"band", "20m"}, {"mode", "MFSK"}, {"submode", "FT4"}, {"freq", "14080500"}, {"freq_rx", "0"}, {"gridsquare", "FN31PR"},
            {"cqz", 5}, {"name", QJsonValue()}, {"qslrdate", "2026-02-03 00:00:00"}, {"tx_pwr", 12.5}, {"operator", "K9XYZ"},
            {"contest_id", "INVENTED"}, {"station_callsign", "K1ZZ"}, {"my_gridsquare", "FN42"}};
        const QMap<QString, QString> fields = adifOf(there);
        QCOMPARE(fields, (QMap<QString, QString>{{"CALL", "K1ABC"}, {"QSO_DATE", "20260131"}, {"TIME_ON", "235909"},
            {"QSO_DATE_OFF", "20260201"}, {"TIME_OFF", "000300"}, {"BAND", "20m"}, {"MODE", "MFSK"}, {"SUBMODE", "FT4"},
            {"FREQ", "14.080500"}, {"GRIDSQUARE", "FN31pr"}, {"CQZ", "5"}, {"QSLRDATE", "20260203"}, {"TX_PWR", "12.5"},
            {"OPERATOR", "K9XYZ"}, {"CONTEST_ID", "INVENTED"}, {"STATION_CALLSIGN", "K1ZZ"}, {"MY_GRIDSQUARE", "FN42"}}));
        // And back it is the same contact, with nothing to send.
        QCOMPARE(WavelogFields::differences(WavelogFields::ofWavelog(there), WavelogFields::ofRecord(LogbookStore::recordFrom(fields))),
                 Values());
        QCOMPARE(adifOf({"name", "time_off", "mode"}, {{"mode", "SSB"}}),
                 (QMap<QString, QString>{{"NAME", ""}, {"QSO_DATE_OFF", ""}, {"TIME_OFF", ""}, {"MODE", "SSB"}, {"SUBMODE", ""}}));
        // What is not in the answer is not empty.
        QVERIFY(reports(there, "name") && reports(there, "time_on") && !reports(there, "qth") && !reports({}, "mode"));
    }
};

QTEST_GUILESS_MAIN(TestWavelogCompare)
#include "tst_wavelog_compare.moc"
