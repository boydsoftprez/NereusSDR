// =================================================================
// tests/tst_settings_schema_v11_migration.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test infrastructure.
//
// SettingsSchemaVersion v10 -> v11: a saved RADE V2 filter that is exactly
// V1's passband (the default V2 used to share) becomes V2's own 1000 Hz
// passband, once. Any other width, and every RADE V1 filter, is kept.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: original test for NereusSDR by J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "core/WdspTypes.h"

using namespace NereusSDR;

namespace {
const QString kVersionKey = QStringLiteral("SettingsSchemaVersion");

void saveFilter(const QString& prefix, int low, int high)
{
    auto& s = AppSettings::instance();
    s.setValue(prefix + QStringLiteral("FilterLow"), low);
    s.setValue(prefix + QStringLiteral("FilterHigh"), high);
}

std::pair<int, int> savedFilter(const QString& prefix)
{
    auto& s = AppSettings::instance();
    return {s.value(prefix + QStringLiteral("FilterLow")).toInt(),
            s.value(prefix + QStringLiteral("FilterHigh")).toInt()};
}
} // namespace

class TestSettingsSchemaV11Migration : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void movesOnlyTheOldRade2Default_data()
    {
        QTest::addColumn<QString>("prefix");
        QTest::addColumn<int>("bandMode");
        QTest::addColumn<int>("low");
        QTest::addColumn<int>("high");
        QTest::addColumn<int>("newLow");
        QTest::addColumn<int>("newHigh");
        const QString band = QStringLiteral("Slice1/Band40m/");
        const int usb = static_cast<int>(DSPMode::USB);
        QTest::newRow("RADE2-U") << band + "ModeRADE2-U/" << usb << 650 << 2350 << 1000 << 2000;
        QTest::newRow("RADE2-L") << band + "ModeRADE2-L/" << usb << -2350 << -650 << -2000 << -1000;
        QTest::newRow("RADE2-U by hand") << band + "ModeRADE2-U/" << usb << 966 << 1984 << 966 << 1984;
        QTest::newRow("RADE2-U one edge") << band + "ModeRADE2-U/" << usb << 650 << 2400 << 650 << 2400;
        QTest::newRow("RADE-U") << band + "ModeRADE-U/" << usb << 650 << 2350 << 650 << 2350;
        QTest::newRow("USB") << band + "ModeUSB/" << usb << 650 << 2350 << 650 << 2350;
        QTest::newRow("band in RADE2-U") << band << static_cast<int>(DSPMode::RADE2_U)
                                         << 650 << 2350 << 1000 << 2000;
        QTest::newRow("band in RADE2-L") << band << static_cast<int>(DSPMode::RADE2_L)
                                         << -2350 << -650 << -2000 << -1000;
        QTest::newRow("band in RADE-U") << band << static_cast<int>(DSPMode::RADE_U)
                                        << 650 << 2350 << 650 << 2350;
    }

    void movesOnlyTheOldRade2Default()
    {
        QFETCH(QString, prefix);
        QFETCH(int, bandMode);
        QFETCH(int, low);
        QFETCH(int, high);
        QFETCH(int, newLow);
        QFETCH(int, newHigh);
        auto& s = AppSettings::instance();
        s.setValue(kVersionKey, QStringLiteral("10"));
        s.setValue(QStringLiteral("Slice1/Band40m/DspMode"), bandMode);
        saveFilter(prefix, low, high);

        s.ensureSettingsAtVersion(11);

        QCOMPARE(savedFilter(prefix), (std::pair{newLow, newHigh}));
        QCOMPARE(s.value(kVersionKey).toString(), QStringLiteral("11"));
    }

    void aFilterWidenedAfterTheUpgradeStays()
    {
        auto& s = AppSettings::instance();
        const QString prefix = QStringLiteral("Slice0/Band20m/ModeRADE2-U/");
        s.setValue(kVersionKey, QStringLiteral("11"));
        saveFilter(prefix, 650, 2350);

        s.ensureSettingsAtVersion(11);

        QCOMPARE(savedFilter(prefix), (std::pair{650, 2350}));
    }
};

QTEST_MAIN(TestSettingsSchemaV11Migration)
#include "tst_settings_schema_v11_migration.moc"
