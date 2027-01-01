// tests/tst_rx_noise_floor.cpp
//
// no-port-check: NereusSDR-original tests for the receive-only noise-floor
// gate and display shaper (src/core/dsp/RxNoiseFloor.*).
//
// Pins:
//   - Params pack/unpack round-trips and clamps.
//   - Off is bit-identical bypass.
//   - Noise at the learned floor is lowered by the chosen depth.
//   - A signal burst returns at full level and its first samples are not
//     chopped (the 10 ms look-ahead opens the gate before audio reaches it).
//   - The panadapter/S-meter display rule lowers the floor by the same
//     depth, returns the true signal level above the threshold, and leaves
//     no-reading values alone.
//   - SliceModel clamps, signals and copies the per-receiver settings.

#include <QtTest/QtTest>

#include "core/dsp/RxNoiseFloor.h"
#include "models/SliceModel.h"

#include <cmath>
#include <vector>

using namespace NereusSDR;

namespace {

constexpr double kRate = 48000.0;
constexpr int kLookahead = 480;  // 10 ms

void fillInput(std::vector<float>& stereo, int frames)
{
    stereo.assign(static_cast<size_t>(frames) * 2, 0.0f);
    const int burstStart = static_cast<int>(0.40 * kRate);
    const int burstEnd = static_cast<int>(0.70 * kRate);
    for (int n = 0; n < frames; ++n) {
        const double t = n / kRate;
        const double noise = 0.0020 * std::sin(2.0 * 3.14159265358979323846 * 400.0 * t);
        const double signal = (n >= burstStart && n < burstEnd)
            ? 0.20 * std::sin(2.0 * 3.14159265358979323846 * 1000.0 * t)
            : 0.0;
        const float v = static_cast<float>(noise + signal);
        stereo[static_cast<size_t>(n) * 2] = v;
        stereo[static_cast<size_t>(n) * 2 + 1] = v;
    }
}

double rms(const std::vector<float>& stereo, int begin, int end)
{
    double sum = 0.0;
    for (int n = begin; n < end; ++n) {
        const double l = stereo[static_cast<size_t>(n) * 2];
        const double r = stereo[static_cast<size_t>(n) * 2 + 1];
        sum += 0.5 * (l * l + r * r);
    }
    return std::sqrt(sum / std::max(1, end - begin));
}

}  // namespace

class TestRxNoiseFloor : public QObject {
    Q_OBJECT

private slots:
    void paramsRoundTrip_data()
    {
        QTest::addColumn<int>("depth");
        QTest::addColumn<int>("threshold");
        QTest::addColumn<int>("reset");
        QTest::addColumn<int>("band");
        QTest::newRow("defaults") << 18 << 6 << 0 << 0;
        QTest::newRow("min") << 0 << 2 << 0 << 3;
        QTest::newRow("max") << 40 << 20 << 31 << 27;
        QTest::newRow("wild") << 999 << -99 << 77 << 99;
    }

    void paramsRoundTrip()
    {
        QFETCH(int, depth);
        QFETCH(int, threshold);
        QFETCH(int, reset);
        QFETCH(int, band);
        RxNoiseFloorParams p;
        p.on = true;
        p.stationPresent = true;
        p.depthDb = depth;
        p.thresholdDb = threshold;
        p.resetCount = reset;
        p.band = band;
        const RxNoiseFloorParams back = RxNoiseFloorParams::unpack(p.pack());
        QVERIFY(back.on);
        QVERIFY(back.stationPresent);
        QCOMPARE(back.depthDb, std::clamp(depth, RxNoiseFloor::kDepthMinDb,
                                          RxNoiseFloor::kDepthMaxDb));
        QCOMPARE(back.thresholdDb, std::clamp(threshold, RxNoiseFloor::kThresholdMinDb,
                                              RxNoiseFloor::kThresholdMaxDb));
        QCOMPARE(back.resetCount, reset & RxNoiseFloorParams::kResetCountMask);
        QCOMPARE(back.band, std::clamp(band, RxNoiseFloor::kBandMin,
                                       RxNoiseFloor::kBandMax));
    }

    void offIsBitIdentical()
    {
        const int frames = static_cast<int>(0.25 * kRate);
        std::vector<float> input;
        fillInput(input, frames);
        std::vector<float> out = input;
        RxNoiseFloor gate;
        RxNoiseFloorParams p;
        p.on = false;
        for (int done = 0; done < frames;) {
            const int n = std::min(256, frames - done);
            gate.process(out.data() + done * 2, n, kRate, p);
            done += n;
        }
        QVERIFY(out == input);
        QCOMPARE(gate.gainDb(), 0.0);
    }

    void noiseLoweredSignalRestoredAndNotChopped()
    {
        const int frames = static_cast<int>(1.0 * kRate);
        std::vector<float> input;
        fillInput(input, frames);
        std::vector<float> out = input;

        RxNoiseFloor gate;
        RxNoiseFloorParams p;
        p.on = true;
        p.depthDb = 20;
        p.thresholdDb = 6;
        for (int done = 0; done < frames;) {
            const int n = std::min(256, frames - done);
            gate.process(out.data() + done * 2, n, kRate, p);
            done += n;
        }

        // The output is delayed by the look-ahead window.
        // Just before the burst: the 120 ms release has had ~340 ms to
        // settle after the 20 ms floor warm-up.
        const int noiseA = static_cast<int>(0.34 * kRate) + kLookahead;
        const int noiseB = static_cast<int>(0.39 * kRate) + kLookahead;
        const double inNoise = rms(input, noiseA - kLookahead, noiseB - kLookahead);
        const double outNoise = rms(out, noiseA, noiseB);
        const double changeDb = 20.0 * std::log10(std::max(outNoise, 1e-12)
                                                  / std::max(inNoise, 1e-12));
        QVERIFY2(std::abs(changeDb + 20.0) < 1.5,
                 qPrintable(QStringLiteral("noise change %1 dB").arg(changeDb)));

        // Burst onset: first 5 ms at full level, not chopped. Compare the
        // delayed raw input with the gated output over the same output time.
        const int burst = static_cast<int>(0.40 * kRate) + kLookahead;
        const int onsetEnd = burst + static_cast<int>(0.005 * kRate);
        const double inOnset = rms(input, burst - kLookahead, onsetEnd - kLookahead);
        const double outOnset = rms(out, burst, onsetEnd);
        const double onsetDb = 20.0 * std::log10(std::max(outOnset, 1e-12)
                                                 / std::max(inOnset, 1e-12));
        QVERIFY2(onsetDb > -0.3,
                 qPrintable(QStringLiteral("onset change %1 dB").arg(onsetDb)));

        // Settled signal is unity gain (full normal level).
        const int sigA = static_cast<int>(0.50 * kRate) + kLookahead;
        const int sigB = static_cast<int>(0.65 * kRate) + kLookahead;
        const double inSig = rms(input, sigA - kLookahead, sigB - kLookahead);
        const double outSig = rms(out, sigA, sigB);
        const double sigDb = 20.0 * std::log10(std::max(outSig, 1e-12)
                                               / std::max(inSig, 1e-12));
        QVERIFY2(std::abs(sigDb) < 0.3,
                 qPrintable(QStringLiteral("signal change %1 dB").arg(sigDb)));
        QVERIFY(std::abs(gate.gainDb()) < 0.1);
    }

    void rfStationPresentKeepsAudioOpen()
    {
        const int frames = static_cast<int>(0.50 * kRate);
        std::vector<float> input;
        fillInput(input, frames);
        std::vector<float> out = input;
        RxNoiseFloor gate;
        RxNoiseFloorParams p;
        p.on = true;
        p.stationPresent = true;
        p.depthDb = 20;
        p.thresholdDb = 6;
        for (int done = 0; done < frames;) {
            const int n = std::min(256, frames - done);
            gate.process(out.data() + done * 2, n, kRate, p);
            done += n;
        }
        const int a = static_cast<int>(0.25 * kRate) + kLookahead;
        const int b = static_cast<int>(0.35 * kRate) + kLookahead;
        const double inRms = rms(input, a - kLookahead, b - kLookahead);
        const double outRms = rms(out, a, b);
        const double changeDb = 20.0 * std::log10(std::max(outRms, 1e-12)
                                                  / std::max(inRms, 1e-12));
        QVERIFY2(std::abs(changeDb) < 0.2,
                 qPrintable(QStringLiteral("station-open change %1 dB").arg(changeDb)));
        QVERIFY(std::abs(gate.gainDb()) < 0.1);
    }

    void perBandFloorIsRememberedAndFollowsNoiseChange()
    {
        RxNoiseFloor gate;
        RxNoiseFloorParams p;
        p.on = true;
        p.depthDb = 20;
        p.thresholdDb = 6;
        p.band = 3;   // 40 m in models/Band.h

        const auto runNoise = [&](double amplitude, double seconds) {
            const int frames = static_cast<int>(seconds * kRate);
            std::vector<float> input(static_cast<size_t>(frames) * 2, 0.0f);
            for (int n = 0; n < frames; ++n) {
                const double t = n / kRate;
                const float v = static_cast<float>(
                    amplitude * std::sin(2.0 * 3.14159265358979323846 * 400.0 * t));
                input[static_cast<size_t>(n) * 2] = v;
                input[static_cast<size_t>(n) * 2 + 1] = v;
            }
            std::vector<float> out = input;
            for (int done = 0; done < frames;) {
                const int n = std::min(256, frames - done);
                gate.process(out.data() + done * 2, n, kRate, p);
                done += n;
            }
            const int a = std::max(0, frames - static_cast<int>(0.25 * kRate));
            const double inRms = rms(input, a, frames);
            const double outRms = rms(out, a, frames);
            return 20.0 * std::log10(std::max(outRms, 1e-12)
                                     / std::max(inRms, 1e-12));
        };

        // 40 m floor learned.
        QVERIFY2(std::abs(runNoise(0.002, 0.8) + 20.0) < 1.5, "40 m floor");
        // 20 m is 14 dB noisier: a new band learns its own floor instead of
        // staying open against the old band's lower floor.
        p.band = 5;
        QVERIFY2(std::abs(runNoise(0.010, 0.8) + 20.0) < 1.5, "20 m floor");
        // Back to 40 m: its remembered floor is restored.
        p.band = 3;
        QVERIFY2(std::abs(runNoise(0.002, 0.8) + 20.0) < 1.5, "40 m recalled");
        // Same band, time-of-day/band-opening rise of 12 dB: follow it while
        // no station is present, then gate the new floor by the full depth.
        p.band = 5;
        QVERIFY2(std::abs(runNoise(0.010, 0.6) + 20.0) < 1.5, "20 m baseline");
        p.stationPresent = false;
        QVERIFY2(std::abs(runNoise(0.040, 9.0) + 20.0) < 2.0,
                 "noise rise tracked");
    }

    void perBandFloorSeedsAndReadsBack()
    {
        RxNoiseFloor gate;
        double floor = -999.0;
        QVERIFY(!gate.savedBandFloorDb(3, floor));
        gate.seedBandFloorDb(3, -58.5);
        QVERIFY(gate.savedBandFloorDb(3, floor));
        QCOMPARE(floor, -58.5);
        gate.seedBandFloorDb(99, -50.0);
        QVERIFY(!gate.savedBandFloorDb(99, floor));

        RxNoiseFloorParams p;
        p.on = true;
        p.depthDb = 20;
        p.thresholdDb = 6;
        p.band = 5;
        std::vector<float> input(static_cast<size_t>(0.4 * kRate) * 2, 0.0f);
        for (int n = 0; n < static_cast<int>(0.4 * kRate); ++n) {
            const float v = static_cast<float>(0.002 * std::sin(
                2.0 * 3.14159265358979323846 * 400.0 * n / kRate));
            input[static_cast<size_t>(n) * 2] = v;
            input[static_cast<size_t>(n) * 2 + 1] = v;
        }
        for (int done = 0; done < static_cast<int>(0.4 * kRate);) {
            const int n = std::min(256, static_cast<int>(0.4 * kRate) - done);
            gate.process(input.data() + done * 2, n, kRate, p);
            done += n;
        }
        QVERIFY(gate.savedBandFloorDb(5, floor));
        QVERIFY(floor > -190.0 && floor < -10.0);
    }

    void displayShaping()
    {
        const double floor = -120.0;
        QCOMPARE(RxNoiseFloor::shapedDisplayDbm(floor, floor, 6, 18), -138.0);
        QCOMPARE(RxNoiseFloor::shapedDisplayDbm(floor + 6.0, floor, 6, 18), -132.0);
        QCOMPARE(RxNoiseFloor::shapedDisplayDbm(floor + 9.0, floor, 6, 18),
                 floor + 9.0);
        QCOMPARE(RxNoiseFloor::shapedDisplayDbm(-80.0, floor, 6, 18), -80.0);
        // Halfway across the 3 dB knee: half the depth.
        const double mid = RxNoiseFloor::shapedDisplayDbm(floor + 7.5, floor, 6, 18);
        QVERIFY(std::abs(mid - (floor + 7.5 - 9.0)) < 1e-9);
        // Depth zero is a bypass; no-reading sentinels stay untouched.
        QCOMPARE(RxNoiseFloor::shapedDisplayDbm(-100.0, floor, 6, 0), -100.0);
        QCOMPARE(RxNoiseFloor::shapedDisplayDbm(-400.0, floor, 6, 18), -400.0);
    }

    void floorAlignmentShaping()
    {
        const double floor = -100.0;
        const double target = -135.0;
        // Quiet noise at the tracked floor maps to the displayed pan floor.
        QCOMPARE(RxNoiseFloor::shapedDisplayDbmToFloor(floor, floor, 6, target),
                 target);
        // Signal threshold and the 3 dB knee still exist above the floor.
        QCOMPARE(RxNoiseFloor::shapedDisplayDbmToFloor(floor + 6.0, floor, 6,
                                                       target),
                 target + 6.0);
        QCOMPARE(RxNoiseFloor::shapedDisplayDbmToFloor(floor + 9.0, floor, 6,
                                                       target),
                 floor + 9.0);
        // A calibrated S9 signal far above the knee is untouched.
        QCOMPARE(RxNoiseFloor::shapedDisplayDbmToFloor(-73.0, floor, 6, target),
                 -73.0);
        // A floor above the target maps down to it and signals return true.
        const double highFloor = -80.0;
        QCOMPARE(RxNoiseFloor::shapedDisplayDbmToFloor(highFloor, highFloor, 6,
                                                       target), target);
        QCOMPARE(RxNoiseFloor::shapedDisplayDbmToFloor(highFloor + 9.0,
                                                       highFloor, 6, target),
                 highFloor + 9.0);
        // Sentinels and non-finite input stay untouched.
        QCOMPARE(RxNoiseFloor::shapedDisplayDbmToFloor(-400.0, floor, 6, target),
                 -400.0);
        QVERIFY(qIsNaN(RxNoiseFloor::shapedDisplayDbmToFloor(
            qQNaN(), floor, 6, target)));
    }

    void sliceSettingsClampAndCopy()
    {
        SliceModel slice(0);
        QVERIFY(!slice.rxNoiseFloorEnabled());
        QCOMPARE(slice.rxNoiseFloorDepthDb(), RxNoiseFloor::kDefaultDepthDb);
        QCOMPARE(slice.rxNoiseFloorThresholdDb(), RxNoiseFloor::kDefaultThresholdDb);

        QSignalSpy depthSpy(&slice, &SliceModel::rxNoiseFloorDepthDbChanged);
        slice.setRxNoiseFloorDepthDb(999);
        QCOMPARE(slice.rxNoiseFloorDepthDb(), RxNoiseFloor::kDepthMaxDb);
        QCOMPARE(depthSpy.count(), 1);
        slice.setRxNoiseFloorDepthDb(-10);
        QCOMPARE(slice.rxNoiseFloorDepthDb(), RxNoiseFloor::kDepthMinDb);

        slice.setRxNoiseFloorThresholdDb(999);
        QCOMPARE(slice.rxNoiseFloorThresholdDb(), RxNoiseFloor::kThresholdMaxDb);
        slice.setRxNoiseFloorThresholdDb(-10);
        QCOMPARE(slice.rxNoiseFloorThresholdDb(), RxNoiseFloor::kThresholdMinDb);

        slice.setRxNoiseFloorEnabled(true);
        QVERIFY(slice.rxNoiseFloorEnabled());

        SliceModel copy(1);
        copy.copyReceiverSettingsFrom(slice);
        QVERIFY(copy.rxNoiseFloorEnabled());
        QCOMPARE(copy.rxNoiseFloorDepthDb(), slice.rxNoiseFloorDepthDb());
        QCOMPARE(copy.rxNoiseFloorThresholdDb(), slice.rxNoiseFloorThresholdDb());
    }
};

QTEST_APPLESS_MAIN(TestRxNoiseFloor)
#include "tst_rx_noise_floor.moc"
