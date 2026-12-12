// no-port-check: test-only. Thetis file names appear only in source-cite
// comments that document which upstream line each assertion verifies.
// No Thetis logic is ported here; this file is NereusSDR-original.
//
// =================================================================
// ZeroBeat's pure functions: the filter-origin bin, the peak search over a
// synthetic |X|^2 frame and btnZeroBeat_Click's per-mode table
// (console.cs:36095-36258 [v2.10.3.15]).
// =================================================================
//
// Every frame here has 2048 bins at 204800 Hz, so one bin is 100 Hz and
// bin 1024 is the frame centre. Nothing here touches a radio.
// =================================================================

#include <QtTest/QtTest>

#include <limits>

#include "core/ZeroBeat.h"

using namespace NereusSDR;

namespace {

constexpr int kFft = 2048;
constexpr double kRate = 204800.0;
constexpr double kHzPerBucket = kRate / kFft;  // 100 Hz
constexpr int kCentreBin = kFft / 2;

// A flat floor of 1 with a carrier of `level` at each bin in `peaks`.
QVector<float> frameWith(std::initializer_list<std::pair<int, float>> peaks)
{
    QVector<float> bins(kFft, 1.0f);
    for (const auto& [bin, level] : peaks) {
        bins[bin] = level;
    }
    return bins;
}

} // namespace

class TestZeroBeat : public QObject {
    Q_OBJECT
private slots:
    // zero_hz_bucket = FFTSize / 2 + (int)dBucketOffset (console.cs:36195-36201).
    void zeroBucketIsTheCentreWhenTheOriginIsTheCentre()
    {
        QCOMPARE(ZeroBeat::zeroBucket(kFft, 7.0e6, 7.0e6, kHzPerBucket), kCentreBin);
    }

    // (int) truncates toward zero on both sides of the centre.
    void zeroBucketTruncatesTowardZero()
    {
        QCOMPARE(ZeroBeat::zeroBucket(kFft, 7.0e6 + 1050.0, 7.0e6, kHzPerBucket), kCentreBin + 10);
        QCOMPARE(ZeroBeat::zeroBucket(kFft, 7.0e6 - 1050.0, 7.0e6, kHzPerBucket), kCentreBin - 10);
    }

    void silentPassbandHasNoPeak()
    {
        QVector<float> bins(kFft, 0.0f);
        bins[kCentreBin + 9] = 1000.0f;
        QVERIFY(!ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, 400, 800));
    }

    void invalidPassbandPowerHasNoPeak()
    {
        const QVector<float> bins(kFft, std::numeric_limits<float>::quiet_NaN());
        QVERIFY(!ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, 400, 800));
    }

    void nonFinitePowerCannotOutrankACarrier()
    {
        const QVector<float> bins = frameWith({{kCentreBin + 4, std::numeric_limits<float>::infinity()},
                                               {kCentreBin + 7, 1000.0f}});
        QCOMPARE(ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, 400, 800), std::optional<int>(700));
    }

    void findsThePeakInsideThePassband()
    {
        const QVector<float> bins = frameWith({{kCentreBin + 7, 1000.0f}});
        QCOMPARE(ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, 400, 800), std::optional<int>(700));
    }

    // A stronger signal outside the filter does not count.
    void ignoresSignalsOutsideThePassband()
    {
        const QVector<float> bins = frameWith({{kCentreBin + 7, 1000.0f}, {kCentreBin + 20, 9000.0f}});
        QCOMPARE(ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, 400, 800), std::optional<int>(700));
    }

    // mag_sqr > max_val: on a tie the lowest bin wins (console.cs:36244).
    void aTieKeepsTheFirstBin()
    {
        const QVector<float> bins = frameWith({{kCentreBin + 5, 1000.0f}, {kCentreBin + 7, 1000.0f}});
        QCOMPARE(ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, 400, 800), std::optional<int>(500));
    }

    // LSB side: buckets and the peak are negative offsets.
    void findsAPeakBelowTheOrigin()
    {
        const QVector<float> bins = frameWith({{kCentreBin - 7, 1000.0f}});
        QCOMPARE(ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, -800, -400), std::optional<int>(-700));
    }

    // A peak 100 Hz below the origin is a result, not Thetis's -1 failure code.
    void aPeakOneBinBelowTheOriginIsAResult()
    {
        const QVector<float> bins = frameWith({{kCentreBin - 1, 1000.0f}});
        QCOMPARE(ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, -300, 300), std::optional<int>(-100));
    }

    // //MW0LGE_21d belts and braces (console.cs:36207-36211).
    void aPassbandOffTheFrameFindsNothing()
    {
        const QVector<float> bins = frameWith({{kCentreBin + 7, 1000.0f}});
        QVERIFY(!ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, 400, 200000));
        QVERIFY(!ZeroBeat::findPeakHz(bins, kHzPerBucket, kCentreBin, -200000, 800));
    }

    void anEmptyFrameFindsNothing()
    {
        QVERIFY(!ZeroBeat::findPeakHz({}, kHzPerBucket, kCentreBin, 400, 800));
        QVERIFY(!ZeroBeat::findPeakHz(frameWith({}), 0.0, kCentreBin, 400, 800));
    }

    // CWU/USB: target +CWPitch; CWL/LSB: -CWPitch (console.cs:36110-36124).
    void cwAndSsbMoveThePeakOntoThePitch()
    {
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::CWU, 700, 600, 350, 850), 100);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::CWL, -700, 600, -850, -350), -100);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::USB, 1000, 600, 100, 2900), 400);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::LSB, -1000, 600, -2900, -100), -400);
    }

    // Pitch outside the passband: the peak goes to its centre (console.cs:36126-36133).
    void cwPitchOutsideThePassbandUsesTheCentre()
    {
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::CWU, 750, 600, 700, 900), -50);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::USB, 1000, 600, 700, 2900), -800);
    }

    // DIGU: +1500; DIGL: -2210 (console.cs:14658, 14693, 36135-36166).
    void digModesMoveThePeakOntoTheClickTuneOffset()
    {
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::DIGU, 1700, 600, 150, 2850), 200);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::DIGL, -2000, 600, -3560, -860), 210);
    }

    void digOffsetOutsideThePassbandUsesTheCentre()
    {
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::DIGU, 2600, 600, 2000, 3000), 100);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::DIGL, -900, 600, -1500, -500), 100);
    }

    // int division truncates toward zero: (-500 + -1501) / 2 is -1000, not -1001.
    void theCentreTruncatesTowardZero()
    {
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::DIGL, -900, 600, -1501, -500), 100);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::CWU, 800, 600, 701, 900), 0);
    }

    // AM/SAM/FM: delta_hz = peak_hz (console.cs:36167-36171).
    void amSamFmPutThePeakOnTheOrigin()
    {
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::AM, 230, 600, -5000, 5000), 230);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::SAM, -230, 600, -5000, 5000), -230);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::FM, 75, 600, -8000, 8000), 75);
    }

    // No case in Thetis's switch: delta_hz stays 0.
    void otherModesDoNothing()
    {
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::DSB, 230, 600, -5000, 5000), 0);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::DRM, 230, 600, -5000, 5000), 0);
        QCOMPARE(ZeroBeat::deltaHz(DSPMode::SPEC, 230, 600, -5000, 5000), 0);
    }

    // End to end in CWU. Dial 7.030 MHz, pitch 600 Hz, so the receiver (the
    // filter origin) sits at 7.0294 MHz. A carrier 100 Hz above the dial is
    // heard at 700 Hz; zero beat moves the dial onto the carrier.
    void cwuZeroBeatPutsTheDialOnTheCarrier()
    {
        const double frameCentreHz = 7.000e6;
        const double dialHz = 7.030e6;
        const int pitchHz = 600;
        const double originHz = dialHz - pitchHz;  // SliceModel::cwShiftHz in CWU
        const double carrierHz = dialHz + 100.0;

        const int carrierBin = kCentreBin + int((carrierHz - frameCentreHz) / kHzPerBucket);
        const QVector<float> bins = frameWith({{carrierBin, 1000.0f}});

        const int zero = ZeroBeat::zeroBucket(kFft, originHz, frameCentreHz, kHzPerBucket);
        const std::optional<int> peak = ZeroBeat::findPeakHz(bins, kHzPerBucket, zero, 350, 850);
        QCOMPARE(peak, std::optional<int>(700));
        const int delta = ZeroBeat::deltaHz(DSPMode::CWU, *peak, pitchHz, 350, 850);
        QCOMPARE(dialHz + delta, carrierHz);
    }
};

QTEST_MAIN(TestZeroBeat)
#include "tst_zero_beat.moc"
