// tst_band_link_fit.cpp
//
// no-port-check: NereusSDR-original test.
//
// 2 m on the station link (R-IOS-26, R-R3-49; link document section 6.1).
// A peer that did not declare band2m sees exactly the wire it was built
// for, in which 2 m is part of GEN; a Core without band2mVersion reads a
// window's per-band lists and maps without their 2 m entry.
//
// 2026-12-22: Transverters (VHF0-VHF13): the lists and maps with their
// entries lose them with 2 m's, and an app that knows 2 m but not the
// transverters loses only theirs.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

#include <QtTest/QtTest>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "core/PaProfile.h"
#include "core/session/BandLinkFit.h"
#include "models/Band.h"

using namespace NereusSDR;

namespace {

QJsonObject parse(const QByteArray& wire)
{
    return QJsonDocument::fromJson(wire).object();
}

QByteArray compact(const QJsonObject& o)
{
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

QJsonObject entry(const char* name, const QJsonValue& value, const char* kind)
{
    return QJsonObject{{"ordinal", 0}, {"name", name}, {"kind", kind}, {"value", value}};
}

} // namespace

class TestBandLinkFit : public QObject {
    Q_OBJECT

private slots:
    void numbers_are_the_contract()
    {
        QCOMPARE(BandLinkFit::k2mNumber, static_cast<int>(Band::Band2m));
        QCOMPARE(BandLinkFit::kGenNumber, static_cast<int>(Band::GEN));
        QCOMPARE(QByteArray(BandLinkFit::kFeature), QByteArray("band2m"));
    }

    void a_slice_on_2m_reads_gen()
    {
        const QJsonObject delta{
            {"type", "delta"}, {"key", "slice:0"},
            {"properties", QJsonArray{entry("band", 27, "enum"),
                                      entry("frequency", 144200000.0, "f64")}}};
        const QJsonObject out = parse(BandLinkFit::forPeerWithout2m(compact(delta)));
        const QJsonArray props = out.value("properties").toArray();
        QCOMPARE(props.at(0).toObject().value("value").toInt(), 11);
        QCOMPARE(props.at(1).toObject().value("value").toDouble(), 144200000.0);
    }

    void a_message_without_2m_is_unchanged()
    {
        const QByteArray wire = compact(QJsonObject{
            {"type", "delta"}, {"key", "slice:0"},
            {"properties", QJsonArray{entry("band", 5, "enum"),
                                      entry("frequency", 14027000.0, "f64")}}});
        QCOMPARE(BandLinkFit::forPeerWithout2m(wire), wire);
        QCOMPARE(BandLinkFit::forStationWithout2m(wire), wire);
    }

    void a_spot_record_on_2m_reads_gen()
    {
        const QJsonObject batch{
            {"type", "record.batch"}, {"stream", "spots"}, {"generation", 1},
            {"reset", false}, {"removes", QJsonArray{}},
            {"upserts", QJsonArray{
                QJsonObject{{"id", "1"}, {"fields", QJsonObject{{"band", 27}, {"call", "W1AW"}}}},
                QJsonObject{{"id", "2"}, {"fields", QJsonObject{{"band", 10}, {"call", "K1AB"}}}}}}};
        const QJsonArray upserts =
            parse(BandLinkFit::forPeerWithout2m(compact(batch))).value("upserts").toArray();
        QCOMPARE(upserts.size(), 2);
        QCOMPARE(upserts.at(0).toObject().value("fields").toObject().value("band").toInt(), 11);
        QCOMPARE(upserts.at(1).toObject().value("fields").toObject().value("band").toInt(), 10);
    }

    void the_catalogue_drops_the_2m_button()
    {
        const QJsonObject catalogue{
            {"bands", QJsonArray{QJsonObject{{"id", 10}, {"label", "6"}},
                                 QJsonObject{{"id", 27}, {"label", "2"}},
                                 QJsonObject{{"id", 12}, {"label", "WWV"}}}}};
        const QJsonObject delta{
            {"type", "delta"}, {"key", "catalog"},
            {"properties", QJsonArray{entry("json", QString::fromUtf8(compact(catalogue)), "utf8")}}};
        const QJsonObject out = parse(BandLinkFit::forPeerWithout2m(compact(delta)));
        const QString text =
            out.value("properties").toArray().at(0).toObject().value("value").toString();
        const QJsonArray bands = QJsonDocument::fromJson(text.toUtf8()).object().value("bands").toArray();
        QCOMPARE(bands.size(), 2);
        QCOMPARE(bands.at(0).toObject().value("id").toInt(), 10);
        QCOMPARE(bands.at(1).toObject().value("id").toInt(), 12);
    }

    void a_labelled_2m_row_is_left_out_and_a_slice_reads_gen()
    {
        const QJsonObject message{
            {"type", "notice"},
            {"rows", QJsonArray{QJsonObject{{"band", 13}, {"label", "XVTR"}},
                                QJsonObject{{"band", 27}, {"label", "2m"}}}},
            {"slices", QJsonArray{QJsonObject{{"sliceId", 0}, {"letter", "A"}, {"band", 27}}}}};
        const QJsonObject out = parse(BandLinkFit::forPeerWithout2m(compact(message)));
        QCOMPARE(out.value("rows").toArray().size(), 1);
        QCOMPARE(out.value("slices").toArray().at(0).toObject().value("band").toInt(), 11);
    }

    void per_band_lists_and_maps_lose_2m_both_ways()
    {
        const QString list15 = QStringLiteral("1,1,1,1,1,1,1,1,1,1,1,1,1,1,3");
        QJsonObject watts;
        for (const Band b : kPerBandStateBands) {
            watts.insert(bandKeyName(b), 50);
        }
        const QJsonObject delta{
            {"type", "delta"}, {"key", "alexAntennas"},
            {"properties", QJsonArray{
                entry("rxAntennas", list15, "utf8"),
                entry("powerByBandJson",
                      QString::fromUtf8(QJsonDocument(watts).toJson(QJsonDocument::Compact)),
                      "utf8")}}};
        // The list as a Core that knows the transverters sends it.
        const QString list29 = list15 + QStringLiteral(",2,2,2,2,2,2,2,2,2,2,2,2,2,2");
        for (const QByteArray& fitted : {BandLinkFit::forPeerWithout2m(compact(delta)),
                                         BandLinkFit::forStationWithout2m(compact(delta))}) {
            const QJsonArray props = parse(fitted).value("properties").toArray();
            QCOMPARE(props.at(0).toObject().value("value").toString(),
                     QStringLiteral("1,1,1,1,1,1,1,1,1,1,1,1,1,1"));
            const QJsonObject map = QJsonDocument::fromJson(
                props.at(1).toObject().value("value").toString().toUtf8()).object();
            QCOMPARE(map.size(), 14);
            QVERIFY(!map.contains("2m"));
            QVERIFY(map.contains("GEN"));
            QVERIFY(!map.contains("VHF0"));
        }
        const QJsonObject longDelta{
            {"type", "delta"}, {"key", "alexAntennas"},
            {"properties", QJsonArray{entry("txAntennas", list29, "utf8")}}};
        for (const QByteArray& fitted : {BandLinkFit::forPeerWithout2m(compact(longDelta)),
                                         BandLinkFit::forStationWithout2m(compact(longDelta))}) {
            QCOMPARE(parse(fitted).value("properties").toArray().at(0).toObject()
                         .value("value").toString(),
                     QStringLiteral("1,1,1,1,1,1,1,1,1,1,1,1,1,1"));
        }
    }

    // One message with every per-band form a transverter is in.
    void a_peer_without_transverters_reads_the_older_forms()
    {
        BandLinkFit::StandInBands standIns;
        standIns.fill(BandLinkFit::kGenNumber);
        standIns[0] = BandLinkFit::k2mNumber;
        QStringList list;
        for (int i = 0; i < 29; ++i) { list.append(QString::number(1 + i % 3)); }
        QJsonObject watts;
        for (const Band b : kPerBandStateBands) { watts.insert(bandKeyName(b), 50); }
        const auto text = [](const QJsonObject& o) { return QString::fromUtf8(compact(o)); };
        const QJsonObject stack{
            {"bands", QJsonObject{{"20m", QJsonObject{}}, {"VHF3", QJsonObject{}}}},
            {"entries", QJsonArray{QJsonObject{{"id", "a"}, {"band", "20m"}},
                                   QJsonObject{{"id", "b"}, {"band", "VHF3"}}}},
            {"places", QJsonObject{{"A", QJsonObject{{"20m", "a"}, {"VHF3", "b"}}}}}};
        const QJsonObject catalog{
            {"bands", QJsonArray{QJsonObject{{"id", 27}}, QJsonObject{{"id", 28}}}},
            {"radioItems", QJsonArray{QJsonObject{{"id", "transverters"}, {"offered", true}}}}};
        const PaProfile profile(QStringLiteral("Mine"), HPSDRModel::ANAN8000D, false);
        const QByteArray wire = compact(QJsonObject{
            {"type", "delta"}, {"key", "x"},
            {"properties", QJsonArray{
                entry("txAntennas", list.join(','), "utf8"),
                entry("powerByBandJson", text(watts), "utf8"),
                entry("band", 28, "enum"), entry("rxFilter1Band", 30, "i64"),
                entry("paTransmitBand", 14, "i64"),
                entry("hardware/m/pa/profile/Mine", profile.dataToString(), "utf8"),
                entry("hardware/m/powerByBand/VHF2", "10", "utf8"),
                entry("DisplayGridMax_VHF13_1", "10", "utf8"),
                entry("hardware/m/Transverters/Slot0/Name", "144H", "utf8"),
                entry("json", text(stack), "utf8"), entry("json", text(catalog), "utf8")}}});
        const QJsonArray p = parse(BandLinkFit::forPeerWithoutTransverters(wire, standIns))
                                 .value("properties").toArray();
        const auto at = [&p](int i) { return p.at(i).toObject().value("value"); };
        QCOMPARE(p.size(), 8);
        QCOMPARE(at(0).toString(), QStringList(list.first(15)).join(','));
        const QJsonObject map = QJsonDocument::fromJson(at(1).toString().toUtf8()).object();
        QCOMPARE(map.size(), 15);
        QVERIFY(map.contains("2m"));
        QCOMPARE(at(2).toInt(), 27);
        QCOMPARE(at(3).toInt(), 11);
        QCOMPARE(at(4).toInt(), -1);
        QCOMPARE(at(5).toString().split('|').size(), 171);
        PaProfile read;
        QVERIFY(read.dataFromString(at(5).toString()));
        for (const Band b : {Band::Band160m, Band::Band6m, Band::XVTR}) {
            QCOMPARE(read.getGainForBand(b), profile.getGainForBand(b));
        }
        const QJsonObject fittedStack = QJsonDocument::fromJson(at(6).toString().toUtf8()).object();
        QCOMPARE(fittedStack.value("bands").toObject().keys(), QStringList{"20m"});
        QCOMPARE(fittedStack.value("entries").toArray().size(), 1);
        QCOMPARE(fittedStack.value("places").toObject().value("A").toObject().keys(),
                 QStringList{"20m"});
        const QJsonObject fittedCatalog = QJsonDocument::fromJson(at(7).toString().toUtf8()).object();
        QCOMPARE(fittedCatalog.value("bands").toArray().size(), 1);
        QVERIFY(!fittedCatalog.value("radioItems").toArray().at(0).toObject()
                     .value("offered").toBool());
    }

    void a_message_without_a_transverter_is_unchanged()
    {
        const QByteArray wire = compact(QJsonObject{
            {"type", "delta"}, {"key", "slice:0"},
            {"properties", QJsonArray{entry("band", 27, "enum"), entry("volume", 28.5, "f64"),
                                      entry("frequency", 280000000.0, "f64")}}});
        QCOMPARE(BandLinkFit::forPeerWithoutTransverters(wire, {}), wire);
        QCOMPARE(BandLinkFit::forStationWithoutTransverters(wire), wire);
    }

    // A window's own lists and PA strings to a Core from before them, and an
    // older window's PA string merged into the Core's.
    void pa_profiles_both_ways()
    {
        PaProfile stored(QStringLiteral("Mine"), HPSDRModel::ANAN8000D, false);
        stored.setGainForBand(Band::VHF5, 33.3f);
        stored.setMaxPowerUse(Band::VHF13, true);
        const QByteArray out = BandLinkFit::forStationWithoutTransverters(compact(QJsonObject{
            {"type", "settings.write"}, {"key", "hardware/m/pa/profile/Mine"},
            {"value", QJsonObject(entry("hardware/m/pa/profile/Mine", stored.dataToString(),
                                        "utf8"))}}));
        const QString sent = parse(out).value("value").toObject().value("value").toString();
        QCOMPARE(sent.split('|').size(), 171);
        PaProfile older;
        QVERIFY(older.dataFromString(sent));
        older.setGainForBand(Band::Band6m, 21.0f);
        older.setMaxPowerUse(Band::XVTR, true);
        PaProfile merged;
        QVERIFY(merged.dataFromString(BandLinkFit::paProfileKeepingTransverters(
            stored.dataToString(),
            BandLinkFit::paProfileWithoutTransverters(older.dataToString()))));
        QCOMPARE(merged.getGainForBand(Band::Band6m), 21.0f);
        QVERIFY(merged.getMaxPowerUse(Band::XVTR));
        QCOMPARE(merged.getGainForBand(Band::VHF5), 33.3f);
        QVERIFY(merged.getMaxPowerUse(Band::VHF13));
    }

    void a_window_to_an_older_core_keeps_band_numbers()
    {
        // A window never sends band 27 to a Core without 2 m (it refuses
        // first); the station direction touches only lists and maps.
        const QByteArray wire = compact(QJsonObject{
            {"type", "command.invoke"}, {"verb", "slice.selectBand"}, {"id", 3},
            {"args", QJsonArray{entry("sliceId", 0, "i64"), entry("band", 27, "i64")}}});
        QCOMPARE(BandLinkFit::forStationWithout2m(wire), wire);
    }
};

QTEST_APPLESS_MAIN(TestBandLinkFit)
#include "tst_band_link_fit.moc"
