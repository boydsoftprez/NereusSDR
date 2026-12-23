// =================================================================
// tests/tst_rx_jack_table.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. The receive jack table
// (src/core/RxJack.h) against the real board and model tables.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: Transverters (VHF0-VHF13): which jacks each radio offers
//               and how each is reached. J.J. Boyd (KG4VCF), AI-assisted
//               via Claude Code.
//   2026-12-22: Alt RX with the Hermes Lite 2 I/O board. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include "core/BoardCapabilities.h"
#include "core/HpsdrModel.h"
#include "core/RxJack.h"
#include "core/SkuUiProfile.h"

using namespace NereusSDR;

namespace {

const QList<RxJack> kAllJacks{
    RxJack::SameAsIfBand, RxJack::Ant1, RxJack::Ant2, RxJack::Ant3, RxJack::RxOnly1,
    RxJack::RxOnly2, RxJack::XvtrIn, RxJack::Rx2, RxJack::Hl2AltRx};

const QList<RxJack> kAlexJacks{RxJack::Ant1, RxJack::Ant2, RxJack::Ant3,
                               RxJack::RxOnly1, RxJack::RxOnly2, RxJack::XvtrIn};

JackRoute routeOn(HPSDRModel model, RxJack jack, int bandTrxAnt = 1)
{
    return jackRoute(BoardCapsTable::forModel(model), skuUiProfileFor(model), jack, bandTrxAnt);
}

void compareRoute(const JackRoute& route, int adc, int trxAnt, int rxOnlyAnt, bool offered)
{
    QCOMPARE(route.adc, adc);
    QCOMPARE(route.trxAnt, trxAnt);
    QCOMPARE(route.rxOnlyAnt, rxOnlyAnt);
    QCOMPARE(route.offered, offered);
}

} // namespace

class TestRxJackTable : public QObject {
    Q_OBJECT
private slots:
    void offeredJacksByModel_data();
    void offeredJacksByModel();
    void routesOn7000D();
    void pendingHardwareCheck1_rxOnlyInputsKeepTodaysAdc_data();
    void pendingHardwareCheck1_rxOnlyInputsKeepTodaysAdc();
    void jackNotOfferedHasNoRoute();
    void altRxNeedsTheHl2IoBoard();
    void labels();
    void keysRoundTrip();
    void jackFromBandDefault();
};

void TestRxJackTable::offeredJacksByModel_data()
{
    QTest::addColumn<HPSDRModel>("model");
    QTest::addColumn<QList<RxJack>>("expected");

    const QList<RxJack> withRx2 = kAlexJacks + QList<RxJack>{RxJack::Rx2};
    const QList<RxJack> ant1Only{RxJack::Ant1};

    QTest::newRow("7000D") << HPSDRModel::ANAN7000D << withRx2;
    QTest::newRow("G2") << HPSDRModel::ANAN_G2 << withRx2;
    // Two ADCs, one set of receive filters: no RX2 jack.
    QCOMPARE(BoardCapsTable::forModel(HPSDRModel::ANAN100D).adcCount, 2);
    QTest::newRow("100D") << HPSDRModel::ANAN100D << kAlexJacks;
    QTest::newRow("G2E") << HPSDRModel::ANAN_G2E << kAlexJacks;
    QTest::newRow("Hermes") << HPSDRModel::HERMES << kAlexJacks;
    QTest::newRow("HL2") << HPSDRModel::HERMESLITE << ant1Only;
    QTest::newRow("Atlas") << HPSDRModel::HPSDR << ant1Only;
}

void TestRxJackTable::offeredJacksByModel()
{
    QFETCH(HPSDRModel, model);
    QFETCH(QList<RxJack>, expected);
    QCOMPARE(offeredJacks(BoardCapsTable::forModel(model), skuUiProfileFor(model)), expected);
}

void TestRxJackTable::routesOn7000D()
{
    constexpr HPSDRModel kModel = HPSDRModel::ANAN7000D;
    // The ANT jacks are their own ANT, whatever the band's is.
    compareRoute(routeOn(kModel, RxJack::Ant1, 3), 0, 1, 0, true);
    compareRoute(routeOn(kModel, RxJack::Ant2, 3), 0, 2, 0, true);
    compareRoute(routeOn(kModel, RxJack::Ant3, 1), 0, 3, 0, true);
    // The receive-only and XVTR IN jacks keep the band's ANT.
    compareRoute(routeOn(kModel, RxJack::RxOnly1, 2), 0, 2, 1, true);
    compareRoute(routeOn(kModel, RxJack::RxOnly2, 3), 1, 3, 2, true);
    compareRoute(routeOn(kModel, RxJack::XvtrIn, 2), 0, 2, 3, true);
    // RX2 has no relays of its own.
    compareRoute(routeOn(kModel, RxJack::Rx2, 2), 1, 0, 0, true);
}

// Pending hardware check 1: these are the ADCs Protocol 2 uses today for
// antenna index 6 (BYPS), 4 (EXT1) and 5 (EXT2) in P2CodecOrionMkII.cpp. A
// bench test on a 7000DLE decides whether EXT1 and EXT2 stay on the second.
void TestRxJackTable::pendingHardwareCheck1_rxOnlyInputsKeepTodaysAdc_data()
{
    QTest::addColumn<HPSDRModel>("model");
    QTest::addColumn<int>("rxOnly1Adc");
    QTest::addColumn<int>("rxOnly2Adc");

    QTest::newRow("7000D BYPS, EXT1") << HPSDRModel::ANAN7000D << 0 << 1;
    QTest::newRow("G2 BYPS, EXT1") << HPSDRModel::ANAN_G2 << 0 << 1;
    QTest::newRow("100D EXT2, EXT1") << HPSDRModel::ANAN100D << 1 << 1;
    // One ADC: the same names stay on the only one there is.
    QTest::newRow("100B EXT2, EXT1") << HPSDRModel::ANAN100B << 0 << 0;
    QTest::newRow("G2E BYPS, EXT1") << HPSDRModel::ANAN_G2E << 0 << 0;
    QTest::newRow("Hermes RX1, RX2") << HPSDRModel::HERMES << 0 << 0;
}

void TestRxJackTable::pendingHardwareCheck1_rxOnlyInputsKeepTodaysAdc()
{
    QFETCH(HPSDRModel, model);
    QFETCH(int, rxOnly1Adc);
    QFETCH(int, rxOnly2Adc);
    QCOMPARE(routeOn(model, RxJack::RxOnly1).adc, rxOnly1Adc);
    QCOMPARE(routeOn(model, RxJack::RxOnly2).adc, rxOnly2Adc);
}

void TestRxJackTable::jackNotOfferedHasNoRoute()
{
    compareRoute(routeOn(HPSDRModel::ANAN100D, RxJack::Rx2), 0, 0, 0, false);
    compareRoute(routeOn(HPSDRModel::ANAN_G2E, RxJack::Rx2), 0, 0, 0, false);
    compareRoute(routeOn(HPSDRModel::HERMESLITE, RxJack::Hl2AltRx), 0, 0, 0, false);
    compareRoute(routeOn(HPSDRModel::HERMESLITE, RxJack::Ant2), 0, 0, 0, false);
    compareRoute(routeOn(HPSDRModel::HPSDR, RxJack::XvtrIn), 0, 0, 0, false);
    compareRoute(routeOn(HPSDRModel::ANAN7000D, RxJack::SameAsIfBand), 0, 0, 0, false);
    // The one jack a radio without antenna relays has.
    compareRoute(routeOn(HPSDRModel::HERMESLITE, RxJack::Ant1), 0, 1, 0, true);
}

// mi0bot xvtr.cs:6054-6073 [v2.10.3.13-beta2]: Alt Rx is in the lists only
// with the I/O board; Alex.cs:366-370: it is rx_only_ant 1.
void TestRxJackTable::altRxNeedsTheHl2IoBoard()
{
    const auto offered = [](HPSDRModel model, bool ioBoard) {
        return offeredJacks(BoardCapsTable::forModel(model), skuUiProfileFor(model), ioBoard);
    };
    const QList<RxJack> withBoard{RxJack::Ant1, RxJack::Hl2AltRx};
    QCOMPARE(offered(HPSDRModel::HERMESLITE, true), withBoard);
    QCOMPARE(offered(HPSDRModel::HERMESLITE, false), QList<RxJack>{RxJack::Ant1});
    // Another radio has no such board, whatever was found before.
    QCOMPARE(offered(HPSDRModel::HERMES, true), kAlexJacks);

    const SkuUiProfile hl2 = skuUiProfileFor(HPSDRModel::HERMESLITE);
    compareRoute(jackRoute(BoardCapsTable::forModel(HPSDRModel::HERMESLITE), hl2,
                           RxJack::Hl2AltRx, 1, /*ioBoardFound=*/true), 0, 1, 1, true);
    QCOMPARE(jackLabel(hl2, RxJack::Hl2AltRx), QStringLiteral("Alt RX"));
}

void TestRxJackTable::labels()
{
    const SkuUiProfile anan7000 = skuUiProfileFor(HPSDRModel::ANAN7000D);
    QCOMPARE(jackLabel(anan7000, RxJack::Ant1), QStringLiteral("ANT1"));
    QCOMPARE(jackLabel(anan7000, RxJack::Ant2), QStringLiteral("ANT2"));
    QCOMPARE(jackLabel(anan7000, RxJack::Ant3), QStringLiteral("ANT3"));
    QCOMPARE(jackLabel(anan7000, RxJack::RxOnly1), QStringLiteral("BYPS"));
    QCOMPARE(jackLabel(anan7000, RxJack::RxOnly2), QStringLiteral("EXT1"));
    QCOMPARE(jackLabel(anan7000, RxJack::XvtrIn), QStringLiteral("XVTR IN"));
    QCOMPARE(jackLabel(anan7000, RxJack::Rx2), QStringLiteral("RX2"));

    const SkuUiProfile anan100d = skuUiProfileFor(HPSDRModel::ANAN100D);
    QCOMPARE(jackLabel(anan100d, RxJack::RxOnly1), QStringLiteral("EXT2"));
    QCOMPARE(jackLabel(anan100d, RxJack::RxOnly2), QStringLiteral("EXT1"));

    const SkuUiProfile hermes = skuUiProfileFor(HPSDRModel::HERMES);
    QCOMPARE(jackLabel(hermes, RxJack::RxOnly1), QStringLiteral("RX1"));
    QCOMPARE(jackLabel(hermes, RxJack::RxOnly2), QStringLiteral("RX2"));
}

void TestRxJackTable::keysRoundTrip()
{
    for (const RxJack jack : kAllJacks) {
        const std::optional<RxJack> back = jackFromKey(jackKey(jack));
        QVERIFY(back.has_value());
        QCOMPARE(*back, jack);
    }
    // Settings files hold these, so they must not drift.
    QCOMPARE(jackKey(RxJack::RxOnly1), QStringLiteral("RxOnly1"));
    QCOMPARE(jackKey(RxJack::Rx2), QStringLiteral("Rx2"));

    QVERIFY(!jackFromKey(QStringLiteral("EXT1")).has_value());
    QVERIFY(!jackFromKey(QString()).has_value());
}

void TestRxJackTable::jackFromBandDefault()
{
    QCOMPARE(jackFromAlexBand(1, 0), RxJack::Ant1);
    QCOMPARE(jackFromAlexBand(2, 0), RxJack::Ant2);
    QCOMPARE(jackFromAlexBand(3, 0), RxJack::Ant3);
    QCOMPARE(jackFromAlexBand(1, 1), RxJack::RxOnly1);
    QCOMPARE(jackFromAlexBand(1, 2), RxJack::RxOnly2);
    QCOMPARE(jackFromAlexBand(1, 3), RxJack::XvtrIn);
    // XVTR checked with RX1 or RX2: named by the XVTR box.
    QCOMPARE(jackFromAlexBand(1, 4), RxJack::XvtrIn);
    QCOMPARE(jackFromAlexBand(1, 5), RxJack::XvtrIn);
}

QTEST_APPLESS_MAIN(TestRxJackTable)
#include "tst_rx_jack_table.moc"
