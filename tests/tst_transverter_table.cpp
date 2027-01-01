// =================================================================
// tests/tst_transverter_table.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. The table of transverters: which one a
// frequency belongs to, the frequency the radio tunes for it, what the table
// refuses, and its storage per radio. The table is OZ1CT's: 144H and 144V
// cover the same range, 1296 has its IF on 2 m.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: Transverters (VHF0-VHF13): original test. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QSignalSpy>

#include <limits>

#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/UnbuiltFeatureList.h"
#include "models/RadioModel.h"
#include "models/TransverterTable.h"

using namespace NereusSDR;

namespace {

const QString kMac      = QStringLiteral("00:1c:c0:a2:22:5e");
const QString kOtherMac = QStringLiteral("00:1c:c0:a2:22:5f");

QString key(const QString& rest, const QString& mac = kMac)
{
    return QStringLiteral("hardware/%1/%2").arg(mac, rest);
}

Transverter transverter(const QString& name, double begin, double end, double lo,
                        bool enabled = true)
{
    Transverter t;
    t.used = true;
    t.enabled = enabled;
    t.name = name;
    t.beginMhz = begin;
    t.endMhz = end;
    t.loMhz = lo;
    return t;
}

const BoardCapabilities& anan7000d() { return BoardCapsTable::forModel(HPSDRModel::ANAN7000D); }

// A board that receives 2 m. No row says so yet (BoardCapabilities.h).
BoardCapabilities withTwoMeters()
{
    BoardCapabilities caps = anan7000d();
    caps.receives2m = true;
    return caps;
}

// 144H in slot 0, 144V in 1, 1296 in 2, all enabled.
void fill(TransverterTable& table)
{
    table.setBoardCapabilities(withTwoMeters());
    QVERIFY(table.setSlot(0, transverter(QStringLiteral("144H"), 144, 146, 116)));
    QVERIFY(table.setSlot(1, transverter(QStringLiteral("144V"), 144, 146, 116)));
    QVERIFY(table.setSlot(2, transverter(QStringLiteral("1296"), 1296, 1298, 1152)));
}

} // namespace

class TestTransverterTable : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    }
    void cleanup()
    {
        UnbuiltFeatures::resetForTest();
        AppSettings::instance().clear();
    }

    // ── Translation ──────────────────────────────────────────────────────

    void translates_to_the_if_and_back()
    {
        TransverterTable table;
        fill(table);
        QCOMPARE(table.toIfHz(0, 144120000.0), 28120000.0);
        QCOMPARE(table.toIfHz(2, 1296050000.0), 144050000.0);

        Transverter off = table.slot(0);
        off.loErrorKhz = 1.5;
        QVERIFY(table.setSlot(0, off));
        QCOMPARE(table.toIfHz(0, 144120000.0), 28121500.0);

        for (int slot = 0; slot < 3; ++slot) {
            const Transverter& t = table.slot(slot);
            for (double hz = t.beginMhz * 1e6; hz <= t.endMhz * 1e6; hz += 12345.0) {
                QVERIFY(qAbs(table.toSkyHz(slot, table.toIfHz(slot, hz)) - hz) < 1.0);
            }
        }
        // A free slot or none: the frequency as it is. A disabled one still
        // translates.
        QCOMPARE(table.toIfHz(5, 14200000.0), 14200000.0);
        QCOMPARE(table.toIfHz(-1, 14200000.0), 14200000.0);
        QCOMPARE(table.toSkyHz(kTransverterCount, 14200000.0), 14200000.0);
        off = table.slot(1);
        off.enabled = false;
        QVERIFY(table.setSlot(1, off));
        QCOMPARE(table.toIfHz(1, 144120000.0), 28120000.0);
    }

    // ── Selection ────────────────────────────────────────────────────────

    void a_frequency_picks_its_transverter()
    {
        TransverterTable table;
        fill(table);
        QCOMPARE(table.selectFor(145e6, 1), 1);       // stays on 144V
        QCOMPARE(table.selectFor(144.12e6, -1), 0);   // the lowest
        QCOMPARE(table.selectFor(1296.05e6, 1), 2);   // leaves 144V
        QCOMPARE(table.selectFor(14.2e6, 0), -1);
        // Both ends are inside, a hertz past them is not.
        QCOMPARE(table.selectFor(144000000.0, -1), 0);
        QCOMPARE(table.selectFor(146000000.0, -1), 0);
        QCOMPARE(table.selectFor(143999999.0, 0), -1);
        QCOMPARE(table.selectFor(146000001.0, 0), -1);
        // A slice put on 2 m itself stays there; one on a transverter stays
        // on that.
        QCOMPARE(table.selectFor(144.2e6, -1, true), -1);
        QCOMPARE(table.selectFor(144.2e6, 1, true), 1);

        Transverter off = table.slot(0);
        off.enabled = false;
        QVERIFY(table.setSlot(0, off));
        QCOMPARE(table.selectFor(144.12e6, -1), 1);
        QCOMPARE(table.selectFor(144.12e6, 0), 1);
    }

    void range_ends_with_decimals_are_inside()
    {
        TransverterTable table;
        QVERIFY(table.setSlot(0, transverter(QStringLiteral("144H"), 144.1, 145.7, 116)));
        QCOMPARE(table.selectFor(144100000.0, -1), 0);
        QCOMPARE(table.selectFor(145700000.0, -1), 0);
    }

    // ── What the table refuses ───────────────────────────────────────────

    void refuses_what_is_not_valid_and_changes_nothing()
    {
        TransverterTable table;
        fill(table);
        const Transverter good = table.slot(0);
        QSignalSpy changed(&table, &TransverterTable::slotChanged);
        const auto refused = [&](auto edit) {
            Transverter t = good;
            edit(t);
            return !table.setSlot(0, t) && table.slot(0) == good;
        };
        QVERIFY(refused([](Transverter& t) { t.endMhz = t.beginMhz; }));
        QVERIFY(refused([](Transverter& t) { t.beginMhz = 147; }));
        QVERIFY(refused([](Transverter& t) { t.name.clear(); }));
        QVERIFY(refused([](Transverter& t) { t.name = QStringLiteral("   "); }));
        QVERIFY(refused([](Transverter& t) { t.name = QStringLiteral("144HOR"); }));
        QVERIFY(refused([](Transverter& t) { t.loErrorKhz = 1000.001; }));
        QVERIFY(refused([](Transverter& t) { t.loErrorKhz = -1000.001; }));
        QVERIFY(refused([](Transverter& t) { t.rxGainDb = std::numeric_limits<double>::quiet_NaN(); }));
        QVERIFY(refused([](Transverter& t) { t.used = false; }));
        // An IF at 72 MHz, which no radio tunes. Disabled, it is kept.
        QVERIFY(refused([](Transverter& t) { t.loMhz = 72; }));
        QVERIFY(!table.setSlot(-1, good));
        QVERIFY(!table.setSlot(kTransverterCount, good));
        QCOMPARE(changed.count(), 0);

        Transverter t = good;
        t.loMhz = 72;
        t.enabled = false;
        t.name = QStringLiteral(" 2mtr ");
        t.loErrorKhz = -1000.0;
        QVERIFY(table.setSlot(0, t));
        QCOMPARE(table.slot(0).name, QStringLiteral("2MTR"));
        QCOMPARE(changed.count(), 1);
        QVERIFY(table.setSlot(0, table.slot(0)));  // the same again
        QCOMPARE(changed.count(), 1);
    }

    void the_if_must_be_one_the_radio_tunes()
    {
        TransverterTable table;
        fill(table);
        const BoardCapabilities& hl2 = BoardCapsTable::forBoard(HPSDRHW::HermesLite);
        QVERIFY(table.ifTunable(0, anan7000d()));
        QVERIFY(table.ifTunable(0, hl2));
        QVERIFY(table.ifTunable(2, withTwoMeters()));
        QVERIFY(!hl2.receives2m);
        QVERIFY(!table.ifTunable(2, hl2));
        QVERIFY(!table.ifTunable(7, anan7000d()));  // a free slot

        // The whole range counts: up to 61.44 MHz, and 144 to 148.
        Transverter t = transverter(QStringLiteral("EDGE"), 177.0, 177.44, 116, false);
        QVERIFY(table.setSlot(3, t));
        QVERIFY(table.ifTunable(3, anan7000d()));
        t.endMhz = 177.441;
        QVERIFY(table.setSlot(3, t));
        QVERIFY(!table.ifTunable(3, anan7000d()));
        t = transverter(QStringLiteral("EDGE"), 1296, 1300, 1152, false);
        QVERIFY(table.setSlot(3, t));
        QVERIFY(table.ifTunable(3, withTwoMeters()));
        t.endMhz = 1300.001;
        QVERIFY(table.setSlot(3, t));
        QVERIFY(!table.ifTunable(3, withTwoMeters()));
    }

    // ── Slots ────────────────────────────────────────────────────────────

    void slots_are_taken_from_the_lowest_and_stay_put()
    {
        TransverterTable table;
        QSignalSpy changed(&table, &TransverterTable::slotChanged);
        QSignalSpy removed(&table, &TransverterTable::slotRemoved);
        for (int slot = 0; slot < 14; ++slot) {
            QCOMPARE(table.addSlot(), slot);
            QCOMPARE(table.slot(slot).name, QStringLiteral("VHF%1").arg(slot));
            QVERIFY(table.slot(slot).used);
            QVERIFY(!table.slot(slot).enabled);
        }
        QCOMPARE(table.addSlot(), -1);
        QCOMPARE(changed.count(), 14);

        table.removeSlot(1);
        QCOMPARE(removed.count(), 1);
        QCOMPARE(removed.first().first().toInt(), 1);
        QCOMPARE(changed.count(), 14);
        QCOMPARE(table.slot(0).name, QStringLiteral("VHF0"));
        QVERIFY(!table.slot(1).used);
        QCOMPARE(table.slot(2).name, QStringLiteral("VHF2"));
        table.removeSlot(1);  // already free
        QCOMPARE(removed.count(), 1);
        QCOMPARE(table.addSlot(), 1);
    }

    // ── Storage ──────────────────────────────────────────────────────────

    void every_field_survives_a_save_and_load()
    {
        TransverterTable table;
        table.setBoardCapabilities(withTwoMeters());
        table.load(kMac);
        fill(table);
        Transverter t = transverter(QStringLiteral("70CM"), 432.1, 434.7, 404.0);
        t.loErrorKhz = -12.345;
        t.rxGainDb = 17.3;
        t.input = RxJack::Rx2;
        t.txThrough = TransmitThrough::AntennaOutput;
        QVERIFY(table.setSlot(13, t));
        table.setTunePowerFromTransverter(true);
        table.save();

        const AppSettings& s = AppSettings::instance();
        const QString slot13 = QStringLiteral("Transverters/Slot13/");
        QCOMPARE(s.value(key(slot13 + QStringLiteral("Used"))).toString(), QStringLiteral("True"));
        QCOMPARE(s.value(key(slot13 + QStringLiteral("Enabled"))).toString(), QStringLiteral("True"));
        QCOMPARE(s.value(key(slot13 + QStringLiteral("Input"))).toString(), QStringLiteral("Rx2"));
        QCOMPARE(s.value(key(slot13 + QStringLiteral("TransmitThrough"))).toString(),
                 QStringLiteral("AntennaOutput"));
        QCOMPARE(s.value(key(QStringLiteral("Transverters/TunePowerFromTransverter"))).toString(),
                 QStringLiteral("True"));

        TransverterTable again;
        again.setBoardCapabilities(withTwoMeters());
        QSignalSpy tune(&again, &TransverterTable::tunePowerFromTransverterChanged);
        again.load(kMac);
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            QVERIFY(again.slot(slot) == table.slot(slot));
        }
        QVERIFY(again.slot(13) == t);
        QVERIFY(again.tunePowerFromTransverter());
        QCOMPARE(tune.count(), 1);

        // Removed, its keys go; the others' stay.
        again.removeSlot(13);
        again.save();
        QVERIFY(!s.contains(key(slot13 + QStringLiteral("Used"))));
        QVERIFY(!s.contains(key(slot13 + QStringLiteral("Name"))));
        QVERIFY(s.contains(key(QStringLiteral("Transverters/Slot0/Name"))));

        // Another radio has its own table. Its load is not a removal.
        QSignalSpy removed(&again, &TransverterTable::slotRemoved);
        QSignalSpy changed(&again, &TransverterTable::slotChanged);
        again.load(kOtherMac);
        QVERIFY(!again.slot(0).used);
        QVERIFY(!again.tunePowerFromTransverter());
        QCOMPARE(changed.count(), 3);
        QCOMPARE(removed.count(), 0);
    }

    void a_table_this_radio_cannot_tune_loads_disabled()
    {
        TransverterTable table;
        table.setBoardCapabilities(withTwoMeters());
        table.load(kMac);
        fill(table);
        table.save();

        TransverterTable hl2;
        hl2.setBoardCapabilities(BoardCapsTable::forBoard(HPSDRHW::HermesLite));
        hl2.load(kMac);
        QVERIFY(hl2.slot(0).enabled);
        QVERIFY(hl2.slot(2).used);
        QVERIFY(!hl2.slot(2).enabled);
        QCOMPARE(hl2.slot(2).name, QStringLiteral("1296"));
    }

    void the_old_pages_rows_go_only_once_the_new_page_is_on()
    {
        AppSettings& s = AppSettings::instance();
        const QString row  = key(QStringLiteral("xvtr/row0/rfStart"));
        const QString row2 = key(QStringLiteral("xvtr/row12/enabled"));
        const QString other = key(QStringLiteral("xvtr/row0/rfStart"), kOtherMac);
        const QString kept = key(QStringLiteral("xvtr/autoSelectBand"));
        for (const QString& each : {row, row2, other, kept}) {
            s.setValue(each, QStringLiteral("1"));
        }
        TransverterTable table;
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, false);
        table.load(kMac);
        QVERIFY(s.contains(row));
        QVERIFY(s.contains(row2));

        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        table.load(kMac);
        QVERIFY(!s.contains(row));
        QVERIFY(!s.contains(row2));
        QVERIFY(s.contains(other));
        QVERIFY(s.contains(kept));
    }

    // ── In the running model ─────────────────────────────────────────────

    void the_model_loads_and_saves_it_for_its_radio()
    {
        const AppSettings& s = AppSettings::instance();
        const QString name = key(QStringLiteral("Transverters/Slot0/Name"));
        {
            RadioModel model;
            model.loadTransverterTable(kMac);
            QCOMPARE(model.transverterTable().addSlot(), 0);
            QVERIFY(!s.contains(name));  // waits for the debounced save
            model.flushPendingSettingsSave();
            QCOMPARE(s.value(name).toString(), QStringLiteral("VHF0"));

            // An edit still waiting is saved for the radio it was made on.
            model.transverterTable().setTunePowerFromTransverter(true);
            model.loadTransverterTable(kOtherMac);
            QCOMPARE(s.value(key(QStringLiteral("Transverters/TunePowerFromTransverter")))
                         .toString(), QStringLiteral("True"));
            QVERIFY(!model.transverterTable().slot(0).used);
            model.flushPendingSettingsSave();
            QVERIFY(!s.contains(key(QStringLiteral("Transverters/Slot0/Name"), kOtherMac)));
        }
        RadioModel model;
        model.loadTransverterTable(kMac);
        QCOMPARE(model.transverterTable().slot(0).name, QStringLiteral("VHF0"));
        QVERIFY(model.transverterTable().tunePowerFromTransverter());
    }

    void before_it_is_built_the_model_has_none_and_writes_nothing()
    {
        {
            TransverterTable table;
            table.setBoardCapabilities(withTwoMeters());
            table.load(kMac);
            fill(table);
            table.save();
        }
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, false);
        RadioModel model;
        const QStringList before = AppSettings::instance().allKeys()
            .filter(QStringLiteral("Transverters/"));
        QVERIFY(!before.isEmpty());
        model.loadTransverterTable(kMac);
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            QVERIFY(!model.transverterTable().slot(slot).used);
        }
        model.transverterTable().setTunePowerFromTransverter(true);
        model.flushPendingSettingsSave();
        QCOMPARE(AppSettings::instance().allKeys().filter(QStringLiteral("Transverters/")), before);
        QVERIFY(!AppSettings::instance()
                     .contains(key(QStringLiteral("Transverters/TunePowerFromTransverter"))));
    }
};

QTEST_MAIN(TestTransverterTable)
#include "tst_transverter_table.moc"
