// no-port-check: NereusSDR-original tests. The comments cite Thetis display.cs
// for the behavior being checked (issue #813); no Thetis code is ported here.
// =================================================================
// tests/tst_spectrum_reducer.cpp  (NereusSDR)
// =================================================================
//
// R1 Task 5 -- crop-and-reduce extracted out of SpectrumWidget into
// core/spectrum/SpectrumReducer.  These tests pin the arithmetic that
// used to live in SpectrumWidget::visibleBinRange() and the reduction
// section of SpectrumWidget::updateSpectrumLinear().
//
// The five tests the R1 plan specified are marked "[plan]".  The rest
// were added after reading the implementation being extracted: each
// pins a guard or a clamping rule the five did not cover, and every
// one of those is a path where dropping the guard is a crash or a
// silent display change rather than a test failure.
//
// Expectation corrections against the plan text are called out inline
// where they occur (halfSpanSelectsMiddleHalf).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-08-02  J.J. Boyd / KG4VCF  Remote daemon R1, extraction 3 of 9.
//                                    AI-assisted transformation via
//                                    Anthropic Claude Code.
//   2026-12-05  J.J. Boyd / KG4VCF  Issue #813: display decimation is pixel
//                                    decimation; a tone keeps its place and
//                                    width at every decimation; the trace
//                                    joins one point per column with lines,
//                                    the waterfall keeps N-wide blocks.
//                                    AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest>

#include <algorithm>
#include <cmath>
#include <iterator>

#include "core/spectrum/PanSpectrumPipeline.h"
#include "core/spectrum/SpectrumReducer.h"

using namespace NereusSDR;

namespace {

// Stream: 192 kHz wide, centred on 14.200 MHz.  4096 bins => 46.875 Hz
// per bin, so every boundary in these tests lands on an exact bin edge
// and the floor/ceil convention is observable rather than masked by
// floating-point slop.
ReducerConfig baseConfig()
{
    ReducerConfig c;
    c.centreHz       = 14'200'000.0;
    c.spanHz         =    192'000.0;
    c.streamCentreHz = 14'200'000.0;
    c.sampleRateHz   =    192'000.0;
    return c;
}

QVector<float> flatBins(int n, float v)
{
    return QVector<float>(n, v);
}

// Issue #813: a 2.9 kHz signal 30 kHz above the stream centre, on the
// baseConfig stream (4096 bins of 46.875 Hz): bins 2688 to 2749, 62 bins,
// 2906.25 Hz, at 1e-6 over a 1e-12 floor.
constexpr int kToneFirstBin = 2048 + 640;
constexpr int kToneBins = 62;
QVector<float> toneBins()
{
    QVector<float> bins(4096, 1.0e-12f);
    for (int i = kToneFirstBin; i < kToneFirstBin + kToneBins; ++i) {
        bins[i] = 1.0e-6f;
    }
    return bins;
}

// The first and last output pixel above -90 dBm (the tone is at -60, the
// floor at -120), or {-1, -1}.
std::pair<int, int> toneExtent(const QVector<float>& row)
{
    int first = -1;
    int last = -1;
    for (int x = 0; x < row.size(); ++x) {
        if (row[x] > -90.0f) {
            if (first < 0) { first = x; }
            last = x;
        }
    }
    return {first, last};
}

}  // namespace

class TstSpectrumReducer : public QObject
{
    Q_OBJECT

private slots:

    void timeWindowFrameCountUsesAcceptedTimeAndCadence_data()
    {
        QTest::addColumn<int>("timeMs");
        QTest::addColumn<int>("fps");
        QTest::addColumn<int>("frames");
        QTest::newRow("short minimum") << 1 << 60 << 2;
        QTest::newRow("ship spectrum time") << 30 << 30 << 2;
        QTest::newRow("ship waterfall time") << 120 << 30 << 4;
        QTest::newRow("below rounding boundary") << 83 << 30 << 2;
        QTest::newRow("above rounding boundary") << 84 << 30 << 3;
        QTest::newRow("half rounds upward") << 150 << 30 << 5;
        QTest::newRow("smooth time") << 650 << 30 << 20;
        QTest::newRow("upper limit") << 9999 << 60 << 60;
        QTest::newRow("changed cadence") << 400 << 10 << 4;
        QTest::newRow("faster cadence") << 400 << 20 << 8;
    }

    void timeWindowFrameCountUsesAcceptedTimeAndCadence()
    {
        QFETCH(int, timeMs);
        QFETCH(int, fps);
        QFETCH(int, frames);
        QCOMPARE(SpectrumAvenger::windowFramesForTimeMs(timeMs, fps), frames);
    }

    void configuredTimeWindowRetainsFramesAndResetsOnlyOnDepthChange()
    {
        SpectrumReducer reducer;
        ReducerConfig cfg = baseConfig();
        cfg.pixels = 32;
        cfg.averageMode = 2;
        cfg.averageFrames = 4;
        cfg.averageAlpha = 0.99; // Recursive alpha does not control a window.
        QVector<float> output;
        for (float power : {1.0f, 3.0f, 5.0f}) {
            reducer.setConfig(cfg); // The widget supplies config every frame.
            reducer.reduce(flatBins(4096, power), 1.0, 0.0, output);
        }
        // Three retained powers average to 3; a fixed-two window yields 4.
        QVERIFY(std::abs(output[16] - 4.7712125f) < 0.0001f);
        reducer.reduce(flatBins(4096, 7.0f), 1.0, 0.0, output);
        QVERIFY(std::abs(output[16] - 6.0206000f) < 0.0001f);
        reducer.reduce(flatBins(4096, 9.0f), 1.0, 0.0, output);
        // Oldest power 1 falls out: (3 + 5 + 7 + 9) / 4 = 6.
        QVERIFY(std::abs(output[16] - 7.7815125f) < 0.0001f);
        cfg.averageFrames = 2;
        reducer.setConfig(cfg);
        reducer.reduce(flatBins(4096, 11.0f), 1.0, 0.0, output);
        QVERIFY(std::abs(output[16] - 10.413927f) < 0.0001f);
        reducer.reduce(flatBins(4096, 13.0f), 1.0, 0.0, output);
        QVERIFY(std::abs(output[16] - 10.791812f) < 0.0001f);
    }

    void changingWindowDepthDoesNotRestartRecursiveAveraging()
    {
        SpectrumReducer subject;
        SpectrumReducer control;
        ReducerConfig cfg = baseConfig();
        cfg.pixels = 32;
        cfg.averageMode = 3;
        cfg.averageAlpha = 0.5;
        cfg.averageFrames = 4;
        subject.setConfig(cfg);
        control.setConfig(cfg);
        QVector<float> got;
        QVector<float> expected;
        for (int i = 0; i < 6; ++i) {
            subject.reduce(flatBins(4096, 1.0e-12f), 1.0, 0.0, got);
            control.reduce(flatBins(4096, 1.0e-12f), 1.0, 0.0, expected);
        }
        cfg.averageFrames = 20;
        cfg.averageAlpha = 0.9;
        subject.setConfig(cfg);
        cfg.averageFrames = 4;
        control.setConfig(cfg);
        subject.reduce(flatBins(4096, 1.0e-10f), 1.0, 0.0, got);
        control.reduce(flatBins(4096, 1.0e-10f), 1.0, 0.0, expected);
        QCOMPARE(got, expected);
    }

    void changingAvengerDepthClearsTheWindowSumAndEqualDepthRetainsIt()
    {
        SpectrumAvenger avenger;
        avenger.resize(1);
        avenger.setNumAverage(4);
        QVector<float> output;
        for (float power : {1.0f, 3.0f}) {
            avenger.apply({power}, 2, 0.99, 1.0, {}, false, 0.0, output);
        }
        avenger.setNumAverage(4);
        avenger.apply({5.0f}, 2, 0.01, 1.0, {}, false, 0.0, output);
        QVERIFY(std::abs(output[0] - 4.7712125f) < 0.0001f);
        avenger.setNumAverage(2);
        avenger.apply({7.0f}, 2, 0.99, 1.0, {}, false, 0.0, output);
        QVERIFY(std::abs(output[0] - 8.4509802f) < 0.0001f);
    }

    void extremeRemoteCropClampsBeforeIntegerConversion()
    {
        ReducerConfig config = baseConfig();
        config.centreHz = 1.0e200;
        QCOMPARE(SpectrumReducer::visibleBinRange(4096, config), std::make_pair(4095, 4095));
        config.centreHz = -1.0e200;
        QCOMPARE(SpectrumReducer::visibleBinRange(4096, config), std::make_pair(0, 0));
        config = baseConfig();
        config.spanHz = 1.0e200;
        QCOMPARE(SpectrumReducer::visibleBinRange(4096, config), std::make_pair(0, 4095));
    }

    // ---- [plan] the five tests the R1 plan specified ------------------

    // Design section 9.4: the pixel count is a bandwidth control, and must
    // come from config alone.  No widget geometry may influence it.
    void outputSizeAlwaysMatchesRequestedPixels()
    {
        SpectrumReducer r;
        QVector<float> out;
        for (int px : {128, 512, 1024, 1184}) {
            ReducerConfig c = baseConfig();
            c.pixels = px;
            r.setConfig(c);
            const QVector<float> bins = flatBins(4096, 1.0e-9f);
            r.reduce(bins, 1.0, 0.0, out);
            const qsizetype got = out.size();
            QVERIFY2(got == px,
                     qPrintable(QStringLiteral("pixels=%1 produced %2")
                                    .arg(px)
                                    .arg(got)));
        }
    }

    // Full-span crop must select every bin.
    void fullSpanSelectsAllBins()
    {
        const ReducerConfig c = baseConfig();
        const auto [first, last] = SpectrumReducer::visibleBinRange(4096, c);
        QCOMPARE(first, 0);
        QCOMPARE(last, 4095);
    }

    // A centred half-span crop must select the middle half.
    //
    // EXPECTATION CORRECTED against the R1 plan, which asserted last==3071.
    // SpectrumWidget::visibleBinRange takes ceil() of the high edge:
    //
    //   binWidth  = 192000 / 4096                     = 46.875 Hz
    //   fftLowHz  = 14200000 - 96000                  = 14104000
    //   highHz    = 14200000 + 48000                  = 14248000
    //   lastBin   = ceil((14248000 - 14104000) / 46.875)
    //             = ceil(3072.0)                      = 3072
    //
    // Bin 3071 is the last bin whose span ends at the window edge, so a
    // half-open reading gives 3071; the shipped code is deliberately
    // inclusive (floor on the low edge, ceil on the high edge) so the
    // crop can never under-cover the requested window.  Per the R1 task
    // rule, the shipped arithmetic wins and the plan's number was wrong.
    void halfSpanSelectsMiddleHalf()
    {
        ReducerConfig c = baseConfig();
        c.spanHz = 96'000.0;
        const auto [first, last] = SpectrumReducer::visibleBinRange(4096, c);
        QCOMPARE(first, 1024);
        QCOMPARE(last, 3072);
    }

    // The floor/ceil convention itself, which halfSpanSelectsMiddleHalf
    // cannot see: at 192 kHz over 4096 bins every edge in that test lands
    // exactly on a bin boundary, where floor and ceil agree, so swapping
    // one for the other leaves it green.  Nudging the span by 1 Hz puts
    // both edges strictly inside a bin:
    //
    //   low  edge -> 1023.989333  floor 1023  (ceil would say 1024)
    //   high edge -> 3072.010667  ceil  3073  (floor would say 3072)
    //
    // Outward rounding on both edges is what guarantees the crop always
    // covers the requested window rather than falling one bin short of it.
    void cropRoundsOutwardOnBothEdges()
    {
        ReducerConfig c = baseConfig();
        c.spanHz = 96'001.0;
        const auto [first, last] = SpectrumReducer::visibleBinRange(4096, c);
        QCOMPARE(first, 1023);
        QCOMPARE(last, 3073);
    }

    // Off-centre crops must not walk off the end of the bin array.
    void cropIsClampedToRange()
    {
        ReducerConfig c = baseConfig();
        c.centreHz = 14'290'000.0;
        const auto [first, last] = SpectrumReducer::visibleBinRange(4096, c);
        QVERIFY(first >= 0);
        QVERIFY(last <= 4095);
        QVERIFY(first <= last);
        // Exact values, so a future change to the clamp is visible rather
        // than merely still-in-bounds.
        QCOMPARE(first, 1920);
        QCOMPARE(last, 4095);
    }

    // A single strong bin must dominate its pixel under Peak detection.
    void peakDetectorFindsTheTone()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels   = 256;
        c.detector = SpectrumDetectorMode::Peak;
        r.setConfig(c);
        QVector<float> bins = flatBins(4096, 1.0e-12f);
        bins[2048] = 1.0f;
        QVector<float> out;
        r.reduce(bins, 1.0, 0.0, out);
        int argmax = 0;
        for (int i = 1; i < out.size(); ++i) {
            if (out[i] > out[argmax]) { argmax = i; }
        }
        QCOMPARE(argmax, 128);
    }

    // ---- crop-window edge rules the five did not pin ------------------

    // visibleBinRange's first guard.  A reducer configured before the
    // stream is known (sampleRateHz still 0) must report an empty range,
    // NOT a range that a caller would then use to index the bin array.
    // The widget relies on this to bail via "sliceCount <= 0".
    void unconfiguredSampleRateYieldsEmptyRange()
    {
        ReducerConfig c = baseConfig();
        c.sampleRateHz = 0.0;
        const auto [first, last] = SpectrumReducer::visibleBinRange(4096, c);
        QCOMPARE(first, 0);
        QCOMPARE(last, -1);
        QVERIFY(last - first + 1 <= 0);   // the widget's bail condition
    }

    // Same guard, other half: an empty bin array.
    void zeroBinCountYieldsEmptyRange()
    {
        const ReducerConfig c = baseConfig();
        const auto [first, last] = SpectrumReducer::visibleBinRange(0, c);
        QCOMPARE(first, 0);
        QCOMPARE(last, -1);
    }

    // Crop entirely below the stream: both edges clamp to 0, and the
    // "firstBin > lastBin -> firstBin = lastBin" collapse keeps the range
    // one bin wide rather than inverted.
    void cropEntirelyBelowStreamCollapsesToFirstBin()
    {
        ReducerConfig c = baseConfig();
        c.centreHz = 13'000'000.0;
        const auto [first, last] = SpectrumReducer::visibleBinRange(4096, c);
        QCOMPARE(first, 0);
        QCOMPARE(last, 0);
    }

    // Crop entirely above the stream: both edges clamp to binCount-1.
    void cropEntirelyAboveStreamCollapsesToLastBin()
    {
        ReducerConfig c = baseConfig();
        c.centreHz = 15'000'000.0;
        const auto [first, last] = SpectrumReducer::visibleBinRange(4096, c);
        QCOMPARE(first, 4095);
        QCOMPARE(last, 4095);
    }

    // Zero span is reachable from the widget (bandwidth 0 before the first
    // setFrequencyRange).  floor and ceil of the same edge agree, so the
    // range is exactly one bin -- non-empty, so the pipeline still runs.
    void zeroSpanSelectsExactlyOneBin()
    {
        ReducerConfig c = baseConfig();
        c.spanHz = 0.0;
        const auto [first, last] = SpectrumReducer::visibleBinRange(4096, c);
        QCOMPARE(first, 2048);
        QCOMPARE(last, 2048);
    }

    // A span wider than the stream must clamp to the stream, not scale
    // the crop.  This is the zoomed-all-the-way-out case.
    void spanWiderThanStreamClampsToWholeStream()
    {
        ReducerConfig c = baseConfig();
        c.spanHz = 768'000.0;
        const auto [first, last] = SpectrumReducer::visibleBinRange(4096, c);
        QCOMPARE(first, 0);
        QCOMPARE(last, 4095);
    }

    // ---- reduce() degenerate-input guards ----------------------------
    //
    // updateSpectrumLinear returns early on empty bins and on an empty
    // crop, leaving the previously rendered frame on screen.  The reducer
    // keeps that semantic: a degenerate call is a no-op, not a wipe.

    void emptyBinsLeavesPreviousOutputUntouched()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels = 64;
        r.setConfig(c);

        QVector<float> out;
        r.reduce(flatBins(4096, 1.0e-6f), 1.0, 0.0, out);
        QCOMPARE(out.size(), 64);
        const QVector<float> snapshot = out;

        r.reduce(QVector<float>{}, 1.0, 0.0, out);
        QCOMPARE(out, snapshot);
    }

    void emptyCropLeavesPreviousOutputUntouched()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels = 64;
        r.setConfig(c);
        QVector<float> out;
        r.reduce(flatBins(4096, 1.0e-6f), 1.0, 0.0, out);
        const QVector<float> snapshot = out;

        c.sampleRateHz = 0.0;          // empty range -> sliceCount <= 0
        r.setConfig(c);
        r.reduce(flatBins(4096, 1.0e-3f), 1.0, 0.0, out);
        QCOMPARE(out, snapshot);
    }

    // pixels is caller-supplied now, so a non-positive value is reachable
    // in a way it never was from widget geometry (which floors at 800).
    // Must be a no-op, not a negative QVector::resize.
    void nonPositivePixelCountIsANoOp()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels = 0;
        r.setConfig(c);
        QVector<float> out;
        r.reduce(flatBins(4096, 1.0e-6f), 1.0, 0.0, out);
        QVERIFY(out.isEmpty());

        c.pixels = -7;
        r.setConfig(c);
        r.reduce(flatBins(4096, 1.0e-6f), 1.0, 0.0, out);
        QVERIFY(out.isEmpty());
    }

    // windowEnb arrives from FFTEngine every frame; the widget clamps it
    // with qMax(windowEnb, 1e-9) before taking the reciprocal.  Drop the
    // clamp and Average/Sample/RMS detection divides by zero.
    void zeroWindowEnbDoesNotProduceNonFiniteOutput()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels   = 128;
        c.detector = SpectrumDetectorMode::Average;
        r.setConfig(c);
        QVector<float> out;
        r.reduce(flatBins(4096, 1.0e-9f), 0.0, 0.0, out);
        QCOMPARE(out.size(), 128);
        for (int i = 0; i < out.size(); ++i) {
            QVERIFY2(std::isfinite(out[i]),
                     qPrintable(QStringLiteral("pixel %1 not finite").arg(i)));
        }
    }

    // ---- config plumbing ---------------------------------------------

    void configRoundTrips()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels      = 333;
        c.detector    = SpectrumDetectorMode::RMS;
        c.averageMode = 3;
        c.averageAlpha  = 0.42;
        r.setConfig(c);
        QCOMPARE(r.config().pixels, 333);
        QCOMPARE(r.config().detector, SpectrumDetectorMode::RMS);
        QCOMPARE(r.config().averageMode, 3);
        QCOMPARE(r.config().averageAlpha, 0.42);
        QCOMPARE(r.config().centreHz, 14'200'000.0);
    }

    // The detector field must actually reach applySpectrumDetector.  A
    // hardcoded Peak would still satisfy peakDetectorFindsTheTone, so
    // prove a different mode gives a different answer: with one hot bin
    // per pixel window, Peak reports the tone and Average reports the
    // mean, which is 16x smaller (12 dB down) for binPerPix = 16.
    void detectorModeReachesTheDetector()
    {
        QVector<float> bins = flatBins(4096, 0.0f);
        for (int i = 0; i < 4096; i += 16) { bins[i] = 1.0e-6f; }

        ReducerConfig c = baseConfig();
        c.pixels = 256;

        QVector<float> peakOut;
        SpectrumReducer peak;
        c.detector = SpectrumDetectorMode::Peak;
        peak.setConfig(c);
        peak.reduce(bins, 1.0, 0.0, peakOut);
        const float peakDb = peakOut[128];

        QVector<float> avgOut;
        SpectrumReducer avg;
        c.detector = SpectrumDetectorMode::Average;
        avg.setConfig(c);
        avg.reduce(bins, 1.0, 0.0, avgOut);
        const float avgDb = avgOut[128];

        QVERIFY2(peakDb > avgDb + 10.0f,
                 qPrintable(QStringLiteral("peak %1 dB vs average %2 dB")
                                .arg(static_cast<double>(peakDb))
                                .arg(static_cast<double>(avgDb))));
    }

    // dbmOffset is folded into the avenger's power-domain scale so that
    // 10*log10(linear * scale) == 10*log10(linear) + dbmOffset.  Verify
    // the identity end to end, because a scale applied in the wrong
    // domain still looks plausible on screen.
    void dbmOffsetShiftsOutputByExactlyTheOffset()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels = 64;
        r.setConfig(c);

        const QVector<float> bins = flatBins(4096, 1.0e-9f);
        QVector<float> zero;
        QVector<float> minus;
        r.reduce(bins, 1.0,   0.0, zero);
        r.clearAveraging();
        r.reduce(bins, 1.0, -12.5, minus);

        QCOMPARE(zero.size(), minus.size());
        for (int i = 0; i < zero.size(); ++i) {
            QVERIFY2(std::abs((zero[i] - 12.5f) - minus[i]) < 1.0e-3f,
                     qPrintable(QStringLiteral("pixel %1: %2 vs %3")
                                    .arg(i)
                                    .arg(static_cast<double>(zero[i]))
                                    .arg(static_cast<double>(minus[i]))));
        }
    }

    // ---- averaging state ---------------------------------------------

    void recursiveAveragingStartsFromWdspFloor_data()
    {
        QTest::addColumn<int>("mode");
        QTest::addColumn<float>("firstQuiet");
        QTest::addColumn<float>("secondQuiet");
        QTest::addColumn<float>("loudAfterClear");
        QTest::newRow("recursive-linear") << 1 << -120.0f << -120.0f << -63.0103f;
        QTest::newRow("recursive-log") << 3 << -140.0f << -130.0f << -110.0f;
    }

    void recursiveAveragingStartsFromWdspFloor()
    {
        QFETCH(int, mode);
        QFETCH(float, firstQuiet);
        QFETCH(float, secondQuiet);
        QFETCH(float, loudAfterClear);
        SpectrumReducer reducer;
        auto config = baseConfig();
        config.pixels = 32;
        config.averageMode = mode;
        config.averageAlpha = 0.5;
        reducer.setConfig(config);
        const auto quiet = flatBins(4096, 1.0e-12f);
        QVector<float> output;
        reducer.reduce(quiet, 1.0, 0.0, output);
        QVERIFY(std::abs(output[16] - firstQuiet) < 0.001f);
        reducer.reduce(quiet, 1.0, 0.0, output);
        QVERIFY(std::abs(output[16] - secondQuiet) < 0.001f);
        reducer.clearAveraging();
        reducer.reduce(flatBins(4096, 1.0e-6f), 1.0, 0.0, output);
        QVERIFY(std::abs(output[16] - loudAfterClear) < 0.001f);
        config.pixels = 64;
        reducer.setConfig(config);
        reducer.reduce(quiet, 1.0, 0.0, output);
        QVERIFY(std::abs(output[16] - firstQuiet) < 0.001f);
    }

    // The reducer owns the avenger, so it owns per-frame state.  Log-
    // recursive averaging must converge across frames (proving state is
    // carried), and clearAveraging() must reset it (proving the widget's
    // FFT-replan and mode-change resets still have a lever).
    void averagingIsStatefulAndClearResetsIt()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels      = 32;
        c.averageMode = 3;      // log recursive
        c.averageAlpha  = 0.9;    // heavy smoothing so convergence is slow
        r.setConfig(c);

        const QVector<float> quiet = flatBins(4096, 1.0e-12f);
        const QVector<float> loud  = flatBins(4096, 1.0e-6f);

        QVector<float> out;
        for (int i = 0; i < 20; ++i) { r.reduce(quiet, 1.0, 0.0, out); }
        r.reduce(quiet, 1.0, 0.0, out);
        const float settled = out[16];

        r.reduce(loud, 1.0, 0.0, out);
        const float firstLoud = out[16];
        QVERIFY2(firstLoud < settled + 55.0f,
                 "smoothing should hold the first loud frame well below its "
                 "un-averaged value");

        r.clearAveraging();
        r.reduce(loud, 1.0, 0.0, out);
        const float afterClear = out[16];
        QVERIFY2(std::abs(afterClear - (-150.0f)) < 0.001f,
                 "clearAveraging must restart log state at the WDSP -160 dB floor");
    }

    // Changing the pixel count must re-size the avenger, which resets its
    // accumulators.  This is the resize path updateSpectrumLinear runs on
    // every widget resize; getting it wrong reads past the old array.
    void pixelCountChangeResizesEverything()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels      = 64;
        c.averageMode = 1;
        c.averageAlpha  = 0.5;
        r.setConfig(c);

        const QVector<float> bins = flatBins(4096, 1.0e-9f);
        QVector<float> out;
        for (int i = 0; i < 5; ++i) { r.reduce(bins, 1.0, 0.0, out); }
        r.reduce(bins, 1.0, 0.0, out);
        QCOMPARE(out.size(), 64);

        c.pixels = 1024;
        r.setConfig(c);
        r.reduce(bins, 1.0, 0.0, out);
        QCOMPARE(out.size(), 1024);
        for (int i = 0; i < out.size(); ++i) {
            QVERIFY(std::isfinite(out[i]));
        }

        c.pixels = 16;
        r.setConfig(c);
        r.reduce(bins, 1.0, 0.0, out);
        QCOMPARE(out.size(), 16);
    }

    // Cropping must read from inside the bin array for every window the
    // range function can return.  Run a sweep with an ASAN-visible access
    // pattern: any off-by-one in firstBin + sliceCount reads past the end.
    void croppedReduceStaysInsideTheBinArray()
    {
        SpectrumReducer r;
        QVector<float> out;
        for (double centre : {13'000'000.0, 14'150'000.0, 14'200'000.0,
                              14'260'000.0, 15'000'000.0}) {
            for (double span : {0.0, 1'000.0, 96'000.0, 192'000.0, 768'000.0}) {
                for (int pixels : {1, 7, 800, 4096, 9000}) {
                    ReducerConfig c = baseConfig();
                    c.centreHz = centre;
                    c.spanHz   = span;
                    c.pixels   = pixels;
                    r.setConfig(c);
                    r.reduce(flatBins(4096, 1.0e-9f), 2.0, -10.0, out);
                    QCOMPARE(out.size(), pixels);
                }
            }
        }
    }

    // ── Issue #813: display decimation is pixel decimation ─────────────

    void decimationKeepsAToneAtItsFrequencyAndWidth_data()
    {
        QTest::addColumn<int>("pixels");
        QTest::addColumn<int>("decimation");
        for (int pixels : {1024, 1000}) {
            for (int decimation : {1, 2, 3, 4, 16}) {
                QTest::newRow(qPrintable(QStringLiteral("%1 px, decimation %2")
                                             .arg(pixels).arg(decimation)))
                    << pixels << decimation;
            }
        }
    }

    // At decimation N the reducer makes ceil(pixels / N) columns over the
    // same crop and draws each about N pixels wide, as Thetis does (see
    // SpectrumReducer.h, ReducerConfig::decimation). A tone stays where
    // it is on the frequency scale, at the same width, give or take one
    // column, instead of being stretched N times about the stream centre.
    void decimationKeepsAToneAtItsFrequencyAndWidth()
    {
        QFETCH(int, pixels);
        QFETCH(int, decimation);
        ReducerConfig cfg = baseConfig();
        cfg.pixels = pixels;

        SpectrumReducer reference;
        reference.setConfig(cfg);
        QVector<float> undecimated;
        reference.reduce(toneBins(), 1.0, 0.0, undecimated);
        const auto [refFirst, refLast] = toneExtent(undecimated);
        // Where the tone is in Hz: 30 kHz above centre is pixel
        // (96 + 30) / 192 of the width; 2.9 kHz is 1.5 % of it.
        QCOMPARE(refFirst, (kToneFirstBin * pixels) / 4096);
        QVERIFY(refLast - refFirst + 1 >= (kToneBins * pixels) / 4096);

        cfg.decimation = decimation;
        SpectrumReducer subject;
        subject.setConfig(cfg);
        QVector<float> row;
        QVector<float> measurement;
        subject.reduce(toneBins(), 1.0, 0.0, row, &measurement);
        QCOMPARE(row.size(), pixels);
        const auto [first, last] = toneExtent(row);
        QVERIFY2(std::abs(first - refFirst) < decimation && std::abs(last - refLast) < decimation,
                 qPrintable(QStringLiteral("tone at %1..%2, %3..%4 undecimated")
                                .arg(first).arg(last).arg(refFirst).arg(refLast)));
        // Same width, give or take a column at each edge.
        QVERIFY(std::abs((last - first) - (refLast - refFirst)) < 2 * decimation);

        // ceil(pixels / N) runs of equal values, each N or N - 1 wide.
        const int columns = (pixels + decimation - 1) / decimation;
        int runs = 1;
        int runStart = 0;
        for (int x = 1; x <= pixels; ++x) {
            if (x == pixels || row[x] != row[runStart]) {
                const int width = x - runStart;
                // Neighbouring columns can hold equal values (the floor),
                // so a run can span several whole columns.
                QVERIFY2(width >= decimation - 1 || x == pixels,
                         qPrintable(QStringLiteral("run of %1 at %2").arg(width).arg(runStart)));
                if (x < pixels) { ++runs; }
                runStart = x;
            }
        }
        QVERIFY(runs <= columns);
        // The tone alone has its own column runs.
        QVERIFY(row[first] > -61.0f && row[first] < -59.0f);
        // No averaging: nothing warming up, so no separate measurement row.
        QVERIFY(measurement.isEmpty());
    }

    void decimationAveragesColumnsAndMeasuresAtFullWidth()
    {
        // Recursive averaging runs per column; the row the noise floor
        // measures while it warms up is laid out at full width too.
        ReducerConfig cfg = baseConfig();
        cfg.pixels = 1000;
        cfg.decimation = 4;
        cfg.averageMode = 1;
        cfg.averageAlpha = 0.5;
        SpectrumReducer reducer;
        reducer.setConfig(cfg);
        QVector<float> row;
        QVector<float> measurement;
        reducer.reduce(toneBins(), 1.0, 0.0, row, &measurement);
        QCOMPARE(row.size(), 1000);
        QCOMPARE(measurement.size(), 1000);
        const auto [first, last] = toneExtent(measurement);
        QVERIFY(first >= 0);
        QVERIFY(std::abs(first - (kToneFirstBin * 1000) / 4096) < 4);
        QVERIFY(last > first);
    }

    void decimationJoinsTheTraceThroughOnePointPerColumn_data()
    {
        QTest::addColumn<int>("pixels");
        QTest::addColumn<int>("decimation");
        for (int pixels : {1024, 1000}) {
            for (int decimation : {1, 2, 4}) {
                QTest::newRow(qPrintable(QStringLiteral("%1 px, decimation %2")
                                             .arg(pixels).arg(decimation)))
                    << pixels << decimation;
            }
        }
    }

    // Issue #813, JJ's call: at decimation N the trace is one point per
    // column joined by straight lines, as Thetis draws it (display.cs
    // :5241-5242, 5376-5377 [v2.10.3.14]), not N-wide steps. Each point is
    // its column's middle pixel and holds the column's value exactly; the
    // pixels between two points lie on the line joining them. Decimation 1
    // is the same row either way.
    void decimationJoinsTheTraceThroughOnePointPerColumn()
    {
        QFETCH(int, pixels);
        QFETCH(int, decimation);
        ReducerConfig cfg = baseConfig();
        cfg.pixels = pixels;

        SpectrumReducer undecimatedReducer;
        undecimatedReducer.setConfig(cfg);
        QVector<float> undecimated;
        undecimatedReducer.reduce(toneBins(), 1.0, 0.0, undecimated);

        cfg.decimation = decimation;
        SpectrumReducer blocksReducer;
        blocksReducer.setConfig(cfg);
        QVector<float> blocks;
        blocksReducer.reduce(toneBins(), 1.0, 0.0, blocks);

        cfg.joinColumns = true;
        SpectrumReducer joinedReducer;
        joinedReducer.setConfig(cfg);
        QVector<float> joined;
        joinedReducer.reduce(toneBins(), 1.0, 0.0, joined);
        QCOMPARE(joined.size(), pixels);

        if (decimation == 1) {
            // Unchanged, pixel for pixel.
            QCOMPARE(joined, undecimated);
            QCOMPARE(blocks, undecimated);
            return;
        }

        const int columns = (pixels + decimation - 1) / decimation;
        QVector<int> points;
        for (int c = 0; c < columns; ++c) {
            const int x = SpectrumReducer::columnPointPixel(c, columns, pixels);
            // Inside its own column, after the point before it.
            QCOMPARE(static_cast<int>((static_cast<qint64>(x) * columns) / pixels), c);
            QVERIFY(points.isEmpty() || x > points.last());
            if (pixels % decimation == 0) {
                // A whole number of N-wide columns: the middle pixel, the
                // left of the two middle ones for an even N.
                QCOMPARE(x, c * decimation + (decimation - 1) / 2);
            }
            // The column's value, exactly as the blocks draw it.
            QCOMPARE(joined[x], blocks[x]);
            points.append(x);
        }
        // Flat before the first point and after the last.
        for (int x = 0; x < points.first(); ++x) {
            QCOMPARE(joined[x], joined[points.first()]);
        }
        for (int x = points.last() + 1; x < pixels; ++x) {
            QCOMPARE(joined[x], joined[points.last()]);
        }
        // On the line between each two points.
        for (int i = 1; i < points.size(); ++i) {
            const int x0 = points[i - 1];
            const int x1 = points[i];
            const float a = joined[x0];
            const float b = joined[x1];
            for (int x = x0 + 1; x < x1; ++x) {
                const float expected = a + (b - a) * float(x - x0) / float(x1 - x0);
                QVERIFY2(std::abs(joined[x] - expected) < 1.0e-3f,
                         qPrintable(QStringLiteral("pixel %1: %2, line gives %3")
                                        .arg(x).arg(joined[x]).arg(expected)));
            }
        }
        // Joined, not stepped: the tone's edges climb through values
        // between the floor and the tone.
        QVERIFY(std::any_of(joined.cbegin(), joined.cend(),
                            [](float v) { return v > -119.0f && v < -61.0f; }));
        // The tone keeps its true place and its level: its highest pixel
        // is a point inside the tone, within a column of where decimation
        // 1 puts it, and reads what the blocks read.
        const auto maxAt = [](const QVector<float>& row) {
            return static_cast<int>(std::distance(row.cbegin(),
                                                  std::max_element(row.cbegin(), row.cend())));
        };
        const int peak = maxAt(joined);
        QVERIFY(points.contains(peak));
        QCOMPARE(joined[peak], blocks[maxAt(blocks)]);
        const auto [refFirst, refLast] = toneExtent(undecimated);
        QVERIFY2(peak >= refFirst - decimation && peak <= refLast + decimation,
                 qPrintable(QStringLiteral("peak at %1, tone at %2..%3 undecimated")
                                .arg(peak).arg(refFirst).arg(refLast)));
        const auto [first, last] = toneExtent(joined);
        QVERIFY(std::abs(first - refFirst) <= decimation);
        QVERIFY(std::abs(last - refLast) <= decimation);
    }

    // The pan's pipeline joins the trace plane and keeps the waterfall in
    // N-wide blocks, as Thetis draws them (display.cs:5241-5242,
    // 7582-7590 [v2.10.3.14]).
    void pipelineJoinsTheTraceAndKeepsTheWaterfallBlocks()
    {
        for (const int decimation : {1, 2, 4}) {
            PanReductionInput input;
            input.binsLinear = toneBins();
            input.geometry = baseConfig();
            input.geometry.pixels = 1024;
            input.geometry.decimation = decimation;
            PanSpectrumPipeline pipeline;
            const PanReducedFrame frame = pipeline.process(std::move(input));

            ReducerConfig cfg = baseConfig();
            cfg.pixels = 1024;
            cfg.decimation = decimation;
            SpectrumReducer blocksReducer;
            blocksReducer.setConfig(cfg);
            QVector<float> blocks;
            blocksReducer.reduce(toneBins(), 1.0, 0.0, blocks);
            cfg.joinColumns = true;
            SpectrumReducer joinedReducer;
            joinedReducer.setConfig(cfg);
            QVector<float> joined;
            joinedReducer.reduce(toneBins(), 1.0, 0.0, joined);

            QCOMPARE(frame.renderedPixels, joined);
            QCOMPARE(frame.wfRenderedPixels, blocks);
            if (decimation > 1) {
                QVERIFY(joined != blocks);
            }
        }
    }

    // ---- allocation behaviour on the render hot path ------------------

    // The regression this out-parameter shape exists to prevent.  reduce()
    // used to return a const reference to an internal QVector, and the
    // widget assigned it: implicit sharing then put both handles on one
    // data block, and the avenger's non-const pixelsOut[i] writes detached
    // it on the very next frame.  That is one malloc plus one full-buffer
    // memcpy per plane per frame -- on a display path that runs at 30 fps
    // and, per the R1 design, on a Pi 4B that is memory-bandwidth bound.
    //
    // Once the buffer has settled at its final size, the data pointer must
    // not move again no matter how many frames go through.
    void steadyStateReduceDoesNotReallocate()
    {
        SpectrumReducer r;
        ReducerConfig c = baseConfig();
        c.pixels      = 1024;
        c.averageMode = 3;
        r.setConfig(c);

        const QVector<float> bins = flatBins(4096, 1.0e-9f);
        QVector<float> out;

        // Two warm-up frames: the first sizes the buffer, the second proves
        // the size has settled before the pointer is latched.
        r.reduce(bins, 1.0, 0.0, out);
        r.reduce(bins, 1.0, 0.0, out);
        QCOMPARE(out.size(), 1024);

        const float* const settled = out.constData();
        for (int f = 0; f < 60; ++f) {
            r.reduce(bins, 1.0, 0.0, out);
            QVERIFY2(out.constData() == settled,
                     qPrintable(QStringLiteral(
                         "frame %1 reallocated the output buffer; reduce() is "
                         "detaching a shared QVector every frame").arg(f)));
        }
    }
};

QTEST_MAIN(TstSpectrumReducer)
#include "tst_spectrum_reducer.moc"
