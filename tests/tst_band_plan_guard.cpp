// no-port-check: test fixture asserting BandPlanGuard predicates against Thetis source rules
//
// Modification history (NereusSDR):
//   2026-12-22 - Transverters (VHF0-VHF13): transmit inside a transverter's
//                range only. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - 2 m itself, and all else above 61.44 MHz, is refused with
//                extended transmit too. J.J. Boyd (KG4VCF), AI-assisted via
//                Claude Code.
#include <QtTest>
#include <limits>
#include "core/safety/BandPlanGuard.h"
#include "core/WdspTypes.h"
#include "models/Band.h"

using namespace NereusSDR;
using namespace NereusSDR::safety;

class TestBandPlanGuard : public QObject
{
    Q_OBJECT
private slots:
    void transmitPassbandHonorsTuneCwAndDrm()
    {
        BandPlanGuard guard;
        QVERIFY(!guard.isValidTxPassband(Region::UnitedStates, 14349000,
                    DSPMode::USB, 100, 2900, false));
        QVERIFY(guard.isValidTxPassband(Region::UnitedStates, 14349000,
                    DSPMode::USB, 100, 2900, false, true));
        QVERIFY(guard.isValidTxPassband(Region::UnitedStates, 14349000,
                    DSPMode::CWU, 100, 2900, false));
        QVERIFY(!guard.isValidTxPassband(Region::UnitedStates, 14351000,
                    DSPMode::CWU, -2900, -100, false));
        QVERIFY(guard.isValidTxPassband(Region::UnitedStates, 14361000,
                    DSPMode::DRM, 0, 1000, false));
        QVERIFY(!guard.isValidTxPassband(Region::UnitedStates, 14361000,
                    DSPMode::DRM, 0, 1001, false));
        QVERIFY(!guard.isValidTxPassband(Region::UnitedStates, 14200000,
                    DSPMode::USB, 2900, 100, false));
        QVERIFY(!guard.isValidTxPassband(Region::UnitedStates,
                    std::numeric_limits<std::int64_t>::max(),
                    DSPMode::USB, 100, 2900, false));
        QVERIFY(!guard.isValidTxPassband(Region::UnitedStates,
                    std::numeric_limits<std::int64_t>::min(),
                    DSPMode::LSB, -2900, -100, false));
        QVERIFY(guard.isValidTxPassband(Region::UnitedStates, 4500000,
                    DSPMode::USB, 100, 2900, true));
    }
    void us60m_validChannelCenter_returnsTrue();
    void us60m_betweenChannels_returnsTrue();
    void us60m_usbDialChannel1_returnsTrue();
    void us60m_usbDialChannel5_returnsTrue();
    void us60m_belowBandEdge_returnsFalse();
    void us60m_aboveBandEdge_returnsFalse();
    void us60m_LSBmode_returnsFalse();
    void us60m_permittedModes_returnTrue();
    void uk60m_channel1_3kHz_returnsTrue();
    void uk60m_channel8_12_5kHz_returnsTrue();
    void japan60m_4_63MHz_returnsTrue();
    void japan60m_5_3MHz_returnsFalse();
    void extended_bypassesAllGuards_returnsTrue();
    void differentBandGuard_blocksMismatch_returnsFalse();
    void band20m_USB_validRange_returnsTrue();
    void band20m_USB_outOfBand_returnsFalse();
    void europe40m_inBand_returnsTrue();
    void europe40m_outOfBand_returnsFalse();
    void australia60m_wideRange_returnsTrue();
    void australia6m_outOfBand_returnsFalse();
    void spain20m_inBand_returnsTrue();
    void spain6m_outOfBand_returnsFalse();
    void countryRanges_data();
    void countryRanges();
    void unsupportedRegion_failsClosed();
    void transverterRangeIsTheLimit_data();
    void transverterRangeIsTheLimit();
    void aTransverterKeepsTheOtherChecks();
    void twoMetersIsNeverTransmittedOn();
};

void TestBandPlanGuard::us60m_validChannelCenter_returnsTrue()
{
    // US 60m channel 1 CW dial: 5.3320 MHz (channel center, FCC 47 CFR
    // 97.303(h) CW operating frequency).
    BandPlanGuard guard;
    auto result = guard.isValidTxFreq(
        Region::UnitedStates, 5'332'000, DSPMode::USB, /*extended=*/false);
    QVERIFY(result);
}

void TestBandPlanGuard::us60m_betweenChannels_returnsTrue()
{
    // Regression for issue #271: a USB dial between channel centers must still
    // pass once the dial sits inside the broad B60M 5.1-5.5 MHz range.
    // Thetis IsOKToTX (clsBandStackManager.cs:1063-1083 [v2.10.3.13]) accepts
    // the entire range, gated only by the US-specific USB/CWL/CWU/DIGU mode
    // restriction.
    BandPlanGuard guard;
    auto result = guard.isValidTxFreq(
        Region::UnitedStates, 5'340'000, DSPMode::USB, /*extended=*/false);
    QVERIFY(result);
}

void TestBandPlanGuard::us60m_usbDialChannel1_returnsTrue()
{
    // Regression for issue #271 (funsutton, ANAN-10E, macOS, 2026-05-18).
    // FCC 47 CFR 97.303(h) puts the US 60m channel 1 USB suppressed-carrier
    // dial at 5330.5 kHz (= channel center 5332.0 - 1.5 kHz). The previous
    // channelized gate rejected this dial because 5330.5 < 5330.6 (the lower
    // edge of channel_center ± 1.4 kHz). Must now pass.
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(
        Region::UnitedStates, 5'330'500, DSPMode::USB, /*extended=*/false));
}

void TestBandPlanGuard::us60m_usbDialChannel5_returnsTrue()
{
    // FCC 47 CFR 97.303(h) channel 5 USB dial: 5403.5 kHz (channel center
    // 5405.0 - 1.5 kHz). Same regression path as channel 1.
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(
        Region::UnitedStates, 5'403'500, DSPMode::USB, /*extended=*/false));
}

void TestBandPlanGuard::us60m_belowBandEdge_returnsFalse()
{
    // 5.099 MHz is below the US B60M lower edge of 5.1 MHz (kUsBandRanges).
    BandPlanGuard guard;
    QVERIFY(!guard.isValidTxFreq(
        Region::UnitedStates, 5'099'000, DSPMode::USB, /*extended=*/false));
}

void TestBandPlanGuard::us60m_aboveBandEdge_returnsFalse()
{
    // 5.501 MHz is above the US B60M upper edge of 5.5 MHz (kUsBandRanges).
    BandPlanGuard guard;
    QVERIFY(!guard.isValidTxFreq(
        Region::UnitedStates, 5'501'000, DSPMode::USB, /*extended=*/false));
}

void TestBandPlanGuard::us60m_LSBmode_returnsFalse()
{
    // US 60m allows USB / CWL / CWU / DIGU only (console.cs:29416-29432 [v2.10.3.13])
    BandPlanGuard guard;
    auto result = guard.isValidTxFreq(
        Region::UnitedStates, 5'332'000, DSPMode::LSB, /*extended=*/false);
    QVERIFY(!result);
}

void TestBandPlanGuard::us60m_permittedModes_returnTrue()
{
    // All four US 60m permitted modes pass on a valid channel center
    // (console.cs:29420-29423 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(Region::UnitedStates, 5'332'000, DSPMode::USB,  false));
    QVERIFY(guard.isValidTxFreq(Region::UnitedStates, 5'332'000, DSPMode::CWL,  false));
    QVERIFY(guard.isValidTxFreq(Region::UnitedStates, 5'332'000, DSPMode::CWU,  false));
    QVERIFY(guard.isValidTxFreq(Region::UnitedStates, 5'332'000, DSPMode::DIGU, false));
}

void TestBandPlanGuard::uk60m_channel1_3kHz_returnsTrue()
{
    // UK 60m channel 1: 5.26125 MHz, 5.5 kHz BW (console.cs:2644 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(Region::UnitedKingdom, 5'261'250, DSPMode::USB, false));
}

void TestBandPlanGuard::uk60m_channel8_12_5kHz_returnsTrue()
{
    // UK 60m channel 8: 5.36825 MHz, 12.5 kHz BW (console.cs:2651 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(Region::UnitedKingdom, 5'368'250, DSPMode::USB, false));
}

void TestBandPlanGuard::japan60m_4_63MHz_returnsTrue()
{
    // Japan 60m allocation 4.629995-4.630005 MHz
    // (clsBandStackManager.cs:1471 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(Region::Japan, 4'630'000, DSPMode::USB, false));
}

void TestBandPlanGuard::japan60m_5_3MHz_returnsFalse()
{
    // Japan does NOT have IARU-style 5.3 MHz 60m allocation.
    // Thetis clsBandStackManager.cs Japan case has no 5.x entry other than 4.63.
    BandPlanGuard guard;
    QVERIFY(!guard.isValidTxFreq(Region::Japan, 5'332'000, DSPMode::USB, false));
}

void TestBandPlanGuard::extended_bypassesAllGuards_returnsTrue()
{
    // chkExtended short-circuits to true for any frequency
    // (console.cs:6772 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(Region::UnitedStates, 13'500'000, DSPMode::USB, /*extended=*/true));
}

void TestBandPlanGuard::differentBandGuard_blocksMismatch_returnsFalse()
{
    // VFO-A on 20m, VFO-B-TX on 40m, _preventTXonDifferentBandToRXband ON
    // (console.cs:29451-29465 [v2.10.3.15], //MW0LGE [2.9.0.7])
    BandPlanGuard guard;
    QVERIFY(!guard.isValidTxBand(
        Band::Band20m, Band::Band40m, /*preventDifferentBand=*/true));
}

void TestBandPlanGuard::band20m_USB_validRange_returnsTrue()
{
    // 14.200 MHz is squarely in the US 20m band (14.000-14.350 MHz)
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(Region::UnitedStates, 14'200'000, DSPMode::USB, false));
}

void TestBandPlanGuard::band20m_USB_outOfBand_returnsFalse()
{
    // 14.500 MHz is above the US 20m band edge of 14.350 MHz
    BandPlanGuard guard;
    QVERIFY(!guard.isValidTxFreq(Region::UnitedStates, 14'500'000, DSPMode::USB, false));
}

void TestBandPlanGuard::europe40m_inBand_returnsTrue()
{
    // 7.100 MHz is squarely in the Europe 40m band (7.000-7.200 MHz)
    // (clsBandStackManager.cs:1109 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(Region::Europe, 7'100'000, DSPMode::USB, false));
}

void TestBandPlanGuard::europe40m_outOfBand_returnsFalse()
{
    // 7.250 MHz is above the Europe 40m band edge of 7.200 MHz
    // (clsBandStackManager.cs:1109 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(!guard.isValidTxFreq(Region::Europe, 7'250'000, DSPMode::USB, false));
}

void TestBandPlanGuard::australia60m_wideRange_returnsTrue()
{
    // Australia has a wide 60m allocation 5.000-7.000 MHz with no channelization
    // (clsBandStackManager.cs:1485 [v2.10.3.13]). With C1 fixed, Region::Australia
    // returns an empty channels span, so 5.500 MHz falls through to the band-range
    // check where the B60M row (not skipped for unchannelized regions) matches.
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(Region::Australia, 5'500'000, DSPMode::USB, false));
}

void TestBandPlanGuard::australia6m_outOfBand_returnsFalse()
{
    // 54.500 MHz is above Australia's 6m band edge of 54.000 MHz
    // (clsBandStackManager.cs:1499 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(!guard.isValidTxFreq(Region::Australia, 54'500'000, DSPMode::USB, false));
}

void TestBandPlanGuard::spain20m_inBand_returnsTrue()
{
    // 14.200 MHz is in the Spain 20m band (14.000-14.350 MHz)
    // (clsBandStackManager.cs:1455 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(guard.isValidTxFreq(Region::Spain, 14'200'000, DSPMode::USB, false));
}

void TestBandPlanGuard::spain6m_outOfBand_returnsFalse()
{
    // 52.500 MHz is above Spain's 6m band edge of 52.000 MHz
    // (clsBandStackManager.cs:1464 [v2.10.3.13])
    BandPlanGuard guard;
    QVERIFY(!guard.isValidTxFreq(Region::Spain, 52'500'000, DSPMode::USB, false));
}

void TestBandPlanGuard::countryRanges_data()
{
    // Independent boundary samples from GetBandFrequencyDataForRegion,
    // clsBandStackManager.cs:1334-1730 [v2.10.3.15 @3759d096]. The sample
    // for each country differs from the former US fallback (or Region1's
    // former Europe alias), including regions with identical source tables.
    QTest::addColumn<int>("region");
    QTest::addColumn<qint64>("sampleHz");
    QTest::addColumn<bool>("permitted");
    QTest::newRow("US") << int(Region::UnitedStates) << qint64(7'300'000) << true;
    QTest::newRow("India") << int(Region::India) << qint64(5'000'001) << true;
    QTest::newRow("Spain") << int(Region::Spain) << qint64(7'200'001) << false;
    QTest::newRow("Europe") << int(Region::Europe) << qint64(7'200'001) << false;
    QTest::newRow("Israel") << int(Region::Israel) << qint64(5'000'001) << true;
    QTest::newRow("UK") << int(Region::UnitedKingdom) << qint64(7'299'999) << false;
    QTest::newRow("Italy Plus") << int(Region::Italy) << qint64(5'987'500) << true;
    QTest::newRow("Japan") << int(Region::Japan) << qint64(3'999'999) << false;
    QTest::newRow("Australia") << int(Region::Australia) << qint64(3'999'999) << false;
    QTest::newRow("Norway") << int(Region::Norway) << qint64(5'499'999) << false;
    QTest::newRow("Denmark") << int(Region::Denmark) << qint64(5'499'999) << false;
    QTest::newRow("Latvia") << int(Region::Latvia) << qint64(6'000'000) << true;
    QTest::newRow("Slovakia") << int(Region::Slovakia) << qint64(6'000'000) << true;
    QTest::newRow("Bulgaria") << int(Region::Bulgaria) << qint64(6'000'000) << true;
    QTest::newRow("Greece") << int(Region::Greece) << qint64(5'099'999) << true;
    QTest::newRow("Hungary") << int(Region::Hungary) << qint64(6'999'999) << true;
    QTest::newRow("Netherlands") << int(Region::Netherlands) << qint64(5'500'001) << true;
    QTest::newRow("France") << int(Region::France) << qint64(6'000'000) << true;
    QTest::newRow("Russia") << int(Region::Russia) << qint64(7'200'001) << false;
    QTest::newRow("Sweden") << int(Region::Sweden) << qint64(5'620'000) << true;
    QTest::newRow("Germany") << int(Region::Germany) << qint64(5'499'999) << false;
    QTest::newRow("Region 1") << int(Region::Region1) << qint64(5'351'499) << false;
    QTest::newRow("Region 2") << int(Region::Region2) << qint64(5'351'499) << false;
    QTest::newRow("Region 3") << int(Region::Region3) << qint64(5'351'499) << false;
}

void TestBandPlanGuard::countryRanges()
{
    QFETCH(int, region);
    QFETCH(qint64, sampleHz);
    QFETCH(bool, permitted);
    BandPlanGuard guard;
    const auto selected = static_cast<Region>(region);
    QCOMPARE(guard.isValidTxFreq(selected, sampleHz, DSPMode::USB, false), permitted);
    QVERIFY(guard.isValidTxFreq(selected, 14'200'000, DSPMode::USB, false));
}

void TestBandPlanGuard::unsupportedRegion_failsClosed()
{
    BandPlanGuard guard;
    QVERIFY(!guard.isValidTxFreq(static_cast<Region>(255), 14'200'000,
                                 DSPMode::USB, false));
}

namespace {
const QString k144H = QStringLiteral("144H");
const std::pair<double, double> k144HRange{144.0, 146.0};
const QString kOutside144H = QStringLiteral("Outside 144H's range");
}

// Thetis allows any frequency on a transverter (console.cs:6780-6781, 6818
// [v2.10.3.15]); NereusSDR holds the slice to the transverter's range.
void TestBandPlanGuard::transverterRangeIsTheLimit_data()
{
    QTest::addColumn<qint64>("hz");
    QTest::addColumn<int>("mode");
    QTest::addColumn<int>("low");
    QTest::addColumn<int>("high");
    QTest::addColumn<bool>("tune");
    QTest::addColumn<bool>("allowed");
    const int cw = int(DSPMode::CWU);
    const int usb = int(DSPMode::USB);
    const int lsb = int(DSPMode::LSB);
    QTest::newRow("145.999") << qint64(145'999'000) << cw << 100 << 2900 << false << true;
    QTest::newRow("146.001") << qint64(146'001'000) << cw << 100 << 2900 << false << false;
    QTest::newRow("both ends are inside: top") << qint64(146'000'000) << cw << 0 << 0 << false << true;
    QTest::newRow("both ends are inside: bottom") << qint64(144'000'000) << cw << 0 << 0 << false << true;
    QTest::newRow("1 Hz above") << qint64(146'000'001) << cw << 0 << 0 << false << false;
    QTest::newRow("1 Hz below") << qint64(143'999'999) << cw << 0 << 0 << false << false;
    QTest::newRow("145.999 LSB") << qint64(145'999'000) << lsb << -2900 << -100 << false << true;
    QTest::newRow("146.001 LSB, carrier outside") << qint64(146'001'000) << lsb << -900 << -100 << false << false;
    QTest::newRow("145.999 USB, filter past the top") << qint64(145'999'000) << usb << 100 << 2900 << false << false;
    QTest::newRow("145.999 USB, tune") << qint64(145'999'000) << usb << 100 << 2900 << true << true;
    QTest::newRow("146.001 tune") << qint64(146'001'000) << usb << 100 << 2900 << true << false;
    QTest::newRow("the IF is not the range") << qint64(28'500'000) << usb << 100 << 2900 << false << false;
}

void TestBandPlanGuard::transverterRangeIsTheLimit()
{
    QFETCH(qint64, hz);
    QFETCH(int, mode);
    QFETCH(int, low);
    QFETCH(int, high);
    QFETCH(bool, tune);
    QFETCH(bool, allowed);
    BandPlanGuard guard;
    // Extended transmit and the region change neither answer.
    for (const bool extended : {false, true}) {
        for (const Region region : {Region::UnitedStates, Region::Europe, Region::Japan}) {
            const auto r = guard.checkMoxAllowed(region, hz, DSPMode(mode), Band::VHF0, Band::VHF0,
                                                 false, extended, low, high, tune, k144HRange, k144H);
            QCOMPARE(r.ok, allowed);
            QCOMPARE(r.reason, allowed ? QString() : kOutside144H);
        }
    }
}

void TestBandPlanGuard::aTransverterKeepsTheOtherChecks()
{
    BandPlanGuard guard;
    const auto check = [&](DSPMode mode, Band rxBand, bool preventDifferentBand) {
        return guard.checkMoxAllowed(Region::UnitedStates, 144'200'000, mode, rxBand, Band::VHF0,
                                     preventDifferentBand, true, 100, 2900, false, k144HRange, k144H);
    };
    QVERIFY(check(DSPMode::CWL, Band::VHF0, true).ok);
    QVERIFY(check(DSPMode::USB, Band::VHF0, true).ok);
    QCOMPARE(check(DSPMode::FM, Band::VHF0, false).reason,
             QStringLiteral("FM transmit is not available on this Core"));
    QVERIFY(!check(DSPMode::SPEC, Band::VHF0, false).ok);
    QVERIFY(check(DSPMode::USB, Band::Band20m, false).ok);
    QVERIFY(check(DSPMode::USB, Band::Band20m, true)
                .reason.startsWith(QStringLiteral("Transmit would be on 144H while another slice you "
                                                  "have open is on 20 m,")));
    QVERIFY(check(DSPMode::USB, Band::VHF2, true)
                .reason.contains(QStringLiteral("is on another transverter,")));
    // From an ordinary band, with the listening slice on a transverter.
    QVERIFY(guard.checkMoxAllowed(Region::UnitedStates, 14'200'000, DSPMode::USB, Band::VHF0,
                                  Band::Band20m, true, false, 100, 2900)
                .reason.contains(QStringLiteral("on 20 m while another slice you have open is on a "
                                                "transverter,")));
}

// Extended transmit opens everything outside the bands up to 61.44 MHz. XIT
// carries a slice on 2 m past either end of it.
void TestBandPlanGuard::twoMetersIsNeverTransmittedOn()
{
    BandPlanGuard guard;
    const QString words = QStringLiteral("Above 61.44 MHz this radio transmits only through a transverter.");
    for (const bool extended : {false, true}) {
        for (const bool tune : {false, true}) {
            for (const DSPMode mode : {DSPMode::USB, DSPMode::CWU}) {
                for (const std::int64_t hz : {61'440'001, 143'997'000, 146'500'000, 148'001'000}) {
                    const Band band = bandFromFrequency(double(hz));
                    const auto r = guard.checkMoxAllowed(Region::UnitedStates, hz, mode, band,
                                                         band, false, extended, 100, 2900, tune);
                    QVERIFY(!r.ok);
                    QCOMPARE(r.reason, words);
                }
            }
        }
    }
    for (const std::int64_t hz : {13'000'000, 14'500'000, 61'440'000}) {
        const Band band = bandFromFrequency(double(hz));
        QVERIFY(guard.checkMoxAllowed(Region::UnitedStates, hz, DSPMode::USB, band, band, false,
                                      true, 100, 2900).ok);
    }
}

QTEST_GUILESS_MAIN(TestBandPlanGuard)
#include "tst_band_plan_guard.moc"
