// =================================================================
// tests/tst_smeter_signal_maxbin.cpp  (NereusSDR / WD5Y overlay)
// =================================================================
// Verifies the post-2026.12.20 WD5Y overlay S-meter mode
// "Signal / Max Bin" against a TRUE calibrated -73 dBm reference
// carrier and checks that its response is linear and peak-responding.
//
// Reference signal:
//   * A complex I/Q carrier calibrated so its antenna-referred level is
//     exactly -73 dBm (S9) is synthesised through the same FFT window
//     (4-term Blackman-Harris) and coherent-gain dBm offset the real
//     FFTEngine uses.  The station RX calibration offset in these tests
//     is +30 dB (raw bin dBm + 30 = antenna dBm).
//   * A true -73 dBm carrier must read -73.0 dBm and the SMeterWidget
//     must show "S9" / "-73 dBm".
//   * S0 = -127 dBm, S9 = -73 dBm, 6 dB per S-unit, S9+60 = -13 dBm.
//
// Behaviour pinned here:
//   1. Quiet band (noise only): the reading is EXACTLY Max Bin's
//      peakDbmInPassband reading, so the traditional low noise floor stays.
//   2. Linear across minimal signal to peak: calibrated carriers from
//      S0 through S9+60, and wideband in-filter signals filling the whole
//      passband, read their true level (no in-passband q25 compression,
//      no threshold step).
//   3. Peak response: a burst reaches its true level on the frame it
//      arrives (fast attack) and holds/releases at 10 dB/s, instead of
//      reading the average.
//   4. A strong out-of-passband carrier does not compress the in-filter
//      reading.
//
// Source: WD5Y overlay test; NereusSDR-original.
// =================================================================

#include <QtTest/QtTest>
#include <QApplication>
#include <QVector>

#include <algorithm>
#include <cmath>
#include <complex>
#include <random>

#include "core/ControlRanges.h"
#include "gui/SMeterWidget.h"
#include "gui/SpectrumWidget.h"

using namespace NereusSDR;

namespace {

constexpr int    kFftSize       = 16384;
constexpr double kSampleRateHz  = 192000.0;
constexpr double kDdcCentreHz   = 7100000.0;
constexpr double kPanSpanHz     = 48000.0;
constexpr double kPassLowHz     = kDdcCentreHz - 1500.0;
constexpr double kPassHighHz    = kDdcCentreHz + 1500.0;
// Antenna dBm = raw FFT bin dBm + kCalDb (representative station RX offset).
constexpr double kCalDb         = 30.0;
constexpr double kS9Dbm         = ControlRanges::kSMeterS9Dbm;   // -73
constexpr double kS0Dbm         = ControlRanges::kSMeterS0Dbm;   // -127
constexpr double kTopDbm        = ControlRanges::kSMeterMaxDbm;  // -13
constexpr double kPi            = 3.14159265358979323846;

struct Frame {
    QVector<float> bins;
    double enb{1.0};
    double dbmOffset{0.0};
};

// 4-term Blackman-Harris window, identical to FFTEngine::computeWindow.
QVector<double> blackmanHarris4(int n)
{
    QVector<double> w(n);
    const double arg0 = (n > 1) ? 2.0 * kPi / static_cast<double>(n - 1) : 0.0;
    for (int i = 0; i < n; ++i) {
        const double a = arg0 * static_cast<double>(i);
        w[i] = 0.35875
             - 0.48829 * std::cos(a)
             + 0.14128 * std::cos(2.0 * a)
             - 0.01168 * std::cos(3.0 * a);
    }
    return w;
}

// Window coherent gain / ENB exactly as FFTEngine computes them.
struct WindowInfo {
    QVector<double> w;
    double sum{0.0};
    double enb{1.0};
    double dbmOffset{0.0};
    double dbmScale{1.0};
    double norm{1.0};
};

WindowInfo makeWindowInfo()
{
    WindowInfo info;
    info.w = blackmanHarris4(kFftSize);
    double sumSq = 0.0;
    for (double v : info.w) {
        info.sum += v;
        sumSq += v * v;
    }
    info.enb = static_cast<double>(kFftSize) * sumSq / (info.sum * info.sum);
    info.dbmOffset = -20.0 * std::log10(info.sum);
    info.dbmScale = std::pow(10.0, info.dbmOffset / 10.0);
    info.norm = info.dbmScale / info.enb;
    return info;
}

// |W(m)|^2 for the window at bin offset m: a true FFT of the windowed
// complex carrier at bin k0 has bin power 10^(rawDbm/10) * |W(m)|^2.
double windowBinPower(const QVector<double>& w, int m)
{
    if (m == 0) {
        double s = 0.0;
        for (double v : w) { s += v; }
        return s * s;
    }
    std::complex<double> acc(0.0, 0.0);
    for (int n = 0; n < w.size(); ++n) {
        const double ang = -2.0 * kPi * static_cast<double>(m)
                           * static_cast<double>(n) / static_cast<double>(w.size());
        acc += w[n] * std::complex<double>(std::cos(ang), std::sin(ang));
    }
    return std::norm(acc);
}

// Raw linear bin value for a normalised bin dBm (10log10(raw) + dbmOffset).
double rawFromNormalisedDbm(const WindowInfo& wi, double rawBinDbm)
{
    return std::pow(10.0, (rawBinDbm - wi.dbmOffset) / 10.0);
}

int centreBin()
{
    return kFftSize / 2;
}

struct FrameSpec {
    // Carrier raw FFT-bin dBm; -1000 means no carrier.
    double carrierAntennaDbm{-1000.0};
    // Mean noise power per bin, normalised dBm (raw bin dBm, before cal).
    double noiseMeanRawDbm{-153.0};
    // Optional wideband (SSB-like) total in-filter antenna dBm; -1000 = off.
    double widebandAntennaDbm{-1000.0};
    // Optional strong out-of-passband carrier.
    double adjacentAntennaDbm{-1000.0};
    int adjacentOffsetBins{3000};
    unsigned seed{1234};
};

Frame makeFrame(const WindowInfo& wi, const FrameSpec& spec)
{
    Frame f;
    f.enb = wi.enb;
    f.dbmOffset = wi.dbmOffset;
    f.bins.resize(kFftSize);
    for (int i = 0; i < kFftSize; ++i) {
        f.bins[i] = 0.0f;
    }

    // White noise, exponential bin power (mean = noiseMeanRawDbm).
    const double noiseRawMean = rawFromNormalisedDbm(wi, spec.noiseMeanRawDbm);
    std::mt19937 rng(spec.seed);
    std::uniform_real_distribution<double> uniform(1.0e-12, 1.0);
    for (int i = 0; i < kFftSize; ++i) {
        const double u = uniform(rng);
        f.bins[i] += static_cast<float>(-noiseRawMean * std::log(u));
    }

    const auto addCarrier = [&](int k0, double antennaDbm) {
        if (antennaDbm <= -900.0) { return; }
        const double rawDbm = antennaDbm - kCalDb;
        const double amplitudeSq = std::pow(10.0, rawDbm / 10.0);
        for (int m = -10; m <= 10; ++m) {
            const int k = k0 + m;
            if (k < 0 || k >= kFftSize) { continue; }
            const double p = amplitudeSq * windowBinPower(wi.w, m);
            f.bins[k] += static_cast<float>(p);
        }
    };
    // Carrier at an exact bin inside the passband (+199.22 Hz from centre).
    addCarrier(centreBin() + 17, spec.carrierAntennaDbm);
    addCarrier(centreBin() + spec.adjacentOffsetBins, spec.adjacentAntennaDbm);

    if (spec.widebandAntennaDbm > -900.0) {
        const int first = 8064;   // (passLow - fftLow) / binWidth
        const int last = 8320;
        const int count = last - first + 1;
        const double totalRawLin =
            std::pow(10.0, (spec.widebandAntennaDbm - kCalDb) / 10.0);
        const double perBinRaw = totalRawLin / (wi.norm * static_cast<double>(count));
        for (int k = first; k <= last; ++k) {
            f.bins[k] += static_cast<float>(perBinRaw);
        }
    }
    return f;
}

class Fixture
{
public:
    Fixture()
        : wi(makeWindowInfo())
    {
        w.setFrequencyRange(kDdcCentreHz, kPanSpanHz);
        w.setDdcCenterFrequency(kDdcCentreHz);
        w.setSampleRate(kSampleRateHz);
        w.setVfoFrequency(kDdcCentreHz);
        w.setFilterOffset(-1500, 1500);
        w.setSpectrumDetector(SpectrumDetector::Peak);
        w.setSpectrumAveraging(SpectrumAveraging::None);
        w.setWaterfallDetector(SpectrumDetector::Peak);
        w.setWaterfallAveraging(SpectrumAveraging::None);
    }

    void feed(const FrameSpec& spec, qint64 nowMs)
    {
        const Frame f = makeFrame(wi, spec);
        w.setHybridPeakClockMsForTest(nowMs);
        w.updateSpectrumLinear(0, f.bins, f.enb, f.dbmOffset);
    }

    // Raw pan reading (before RX calibration offset).
    double hybridRaw(qint64 nowMs)
    {
        w.setHybridPeakClockMsForTest(nowMs);
        return w.hybridDbmInPassband(kPassLowHz, kPassHighHz);
    }

    // Antenna-referred reading the caller gets after adding the RX offset.
    double hybridAntenna(qint64 nowMs)
    {
        const double raw = hybridRaw(nowMs);
        return (raw > -400.0) ? raw + kCalDb : raw;
    }

    double maxBinAntenna(qint64 nowMs)
    {
        w.setHybridPeakClockMsForTest(nowMs);
        const double raw = w.peakDbmInPassband(kPassLowHz, kPassHighHz);
        return (raw > -400.0) ? raw + kCalDb : raw;
    }

    WindowInfo wi;
    SpectrumWidget w;
};

} // namespace

class TestSMeterSignalMaxBin : public QObject
{
    Q_OBJECT

private slots:
    void trueMinus73DbmCarrierReadsS9();
    void linearFromS0ThroughS9Plus60();
    void linearInNoiseFloorFromMinimalToPeak();
    void widebandInFilterPowerIsLinearAndAligned();
    void quietBandKeepsExactMaxBinFloor();
    void burstReachesAndHoldsTruePeak();
    void adjacentCarrierDoesNotCompressInFilterReading();
};

void TestSMeterSignalMaxBin::trueMinus73DbmCarrierReadsS9()
{
    QCOMPARE(kS9Dbm, -73.0);
    QCOMPARE(kS0Dbm, -127.0);
    QCOMPARE(kTopDbm, -13.0);

    Fixture fx;
    FrameSpec spec;
    spec.carrierAntennaDbm = kS9Dbm;      // true -73 dBm carrier
    // Noise mean per bin = antenna -123 dBm: raw = -153 dBm.
    spec.noiseMeanRawDbm = -123.0 - kCalDb;
    spec.seed = 7;
    fx.feed(spec, 1000);
    const double antenna = fx.hybridAntenna(1000);
    QVERIFY2(std::abs(antenna - kS9Dbm) < 0.15,
             qPrintable(QString("reading %1 dBm, expected -73.0 dBm")
                            .arg(antenna, 0, 'f', 3)));

    SMeterWidget meter;
    meter.setRxMode(QStringLiteral("Signal / Max Bin"));
    meter.setLevel(static_cast<float>(antenna));
    QCOMPARE(meter.testSUnitsReadout(), QStringLiteral("S9"));
    QCOMPARE(meter.testDbmReadout(), QStringLiteral("-73 dBm"));
}

void TestSMeterSignalMaxBin::linearFromS0ThroughS9Plus60()
{
    // Noiseless calibrated carriers: every 6 dB S-unit from S0 to S9, then
    // S9+60 at the top of the scale, plus 1 dB probes between.
    QList<double> levels;
    for (double dbm = kS0Dbm; dbm <= kS9Dbm + 1.0e-6; dbm += 6.0) {
        levels.append(dbm);
    }
    for (double dbm : {-118.0, -70.0, -61.0, -49.0, -37.0, -25.0}) {
        levels.append(dbm);
    }
    levels.append(kTopDbm);
    std::sort(levels.begin(), levels.end());

    Fixture fx;
    qint64 t = 1000;
    for (double expected : levels) {
        FrameSpec spec;
        spec.carrierAntennaDbm = expected;
        spec.noiseMeanRawDbm = -300.0;   // effectively noiseless
        spec.seed = 11;
        fx.feed(spec, t);
        const double got = fx.hybridAntenna(t);
        QVERIFY2(std::abs(got - expected) < 0.05,
                 qPrintable(QString("carrier %1 dBm read %2 dBm")
                                .arg(expected, 0, 'f', 2)
                                .arg(got, 0, 'f', 3)));
        t += 100;
    }
}

void TestSMeterSignalMaxBin::linearInNoiseFloorFromMinimalToPeak()
{
    // Realistic 80 m floor: noise mean per bin antenna -123 dBm
    // (raw -153 dBm), in-filter noise total about -99 dBm antenna.
    // A narrow carrier from S2 up through S9+60 must track true power.
    const double levels[] = {
        -114.0, -108.0, -103.0, -100.0, -94.0, -88.0, -82.0, -76.0,
        kS9Dbm, -67.0, -55.0, -43.0, -31.0, kTopDbm
    };
    Fixture fx;
    qint64 t = 1000;
    double previous = -1000.0;
    for (double expected : levels) {
        FrameSpec spec;
        spec.carrierAntennaDbm = expected;
        spec.noiseMeanRawDbm = -123.0 - kCalDb;
        spec.seed = 23;
        fx.feed(spec, t);
        const double got = fx.hybridAntenna(t);
        const double tol = (expected >= -94.0) ? 0.6
                         : (expected >= -103.0 ? 1.2 : 1.5);
        QVERIFY2(std::abs(got - expected) <= tol,
                 qPrintable(QString("carrier %1 dBm in noise read %2 dBm (tol %3)")
                                .arg(expected, 0, 'f', 2)
                                .arg(got, 0, 'f', 3)
                                .arg(tol, 0, 'f', 2)));
        QVERIFY2(got > previous - 0.05,
                 qPrintable(QString("reading not monotonic at %1 dBm: %2 -> %3")
                                .arg(expected, 0, 'f', 2)
                                .arg(previous, 0, 'f', 2)
                                .arg(got, 0, 'f', 3)));
        previous = got;
        t += 200;
    }
}

void TestSMeterSignalMaxBin::widebandInFilterPowerIsLinearAndAligned()
{
    // Signal energy filling the whole passband (SSB-like).  The first
    // hybrid's in-passband q25 noise estimate treated this signal as noise
    // and compressed/lost the reading; the outside-passband estimate must
    // return true total in-filter power: -73 dBm at S9, linear otherwise.
    const double levels[] = {-103.0, -94.0, -85.0, kS9Dbm, -61.0, -43.0, kTopDbm};
    Fixture fx;
    qint64 t = 1000;
    for (double expected : levels) {
        FrameSpec spec;
        spec.carrierAntennaDbm = -1000.0;
        spec.widebandAntennaDbm = expected;
        spec.noiseMeanRawDbm = -123.0 - kCalDb;
        spec.seed = 37;
        fx.feed(spec, t);
        const double got = fx.hybridAntenna(t);
        const double tol = (expected <= -100.0) ? 2.0
                         : (expected <= -85.0 ? 0.9 : 0.5);
        QVERIFY2(std::abs(got - expected) <= tol,
                 qPrintable(QString("wideband %1 dBm read %2 dBm (tol %3)")
                                .arg(expected, 0, 'f', 2)
                                .arg(got, 0, 'f', 3)
                                .arg(tol, 0, 'f', 2)));
        t += 300;
    }
}

void TestSMeterSignalMaxBin::quietBandKeepsExactMaxBinFloor()
{
    Fixture fx;
    qint64 t = 1000;
    for (unsigned seed = 1; seed <= 40; ++seed) {
        FrameSpec spec;
        spec.carrierAntennaDbm = -1000.0;
        spec.noiseMeanRawDbm = -123.0 - kCalDb;
        spec.seed = seed;
        fx.feed(spec, t);
        const double rawHybrid = fx.hybridRaw(t);
        fx.w.setHybridPeakClockMsForTest(t);
        const double rawMaxBin = fx.w.peakDbmInPassband(kPassLowHz, kPassHighHz);
        QVERIFY2(rawHybrid == rawMaxBin,
                 qPrintable(QString("seed %1: hybrid %2 != Max Bin %3")
                                .arg(seed)
                                .arg(rawHybrid, 0, 'f', 4)
                                .arg(rawMaxBin, 0, 'f', 4)));
        // The floor stays low (traditional Max Bin noise reading, not the
        // wideband Signal meter's much higher noise reading).
        QVERIFY(fx.hybridAntenna(t) < -108.0);
        t += 100;
    }
}

void TestSMeterSignalMaxBin::burstReachesAndHoldsTruePeak()
{
    Fixture fx;
    FrameSpec quiet;
    quiet.carrierAntennaDbm = -1000.0;
    quiet.noiseMeanRawDbm = -123.0 - kCalDb;
    quiet.seed = 5;

    FrameSpec burst = quiet;
    burst.carrierAntennaDbm = kS9Dbm;   // true -73 dBm peak

    qint64 t = 0;
    fx.feed(quiet, t);
    const double floorDbm = fx.hybridAntenna(t);
    QVERIFY(floorDbm < -108.0);

    // Burst arrives: fast attack reaches the true peak at once.
    t += 33;
    fx.feed(burst, t);
    const double peak = fx.hybridAntenna(t);
    QVERIFY2(std::abs(peak - kS9Dbm) < 0.2,
             qPrintable(QString("burst peak read %1 dBm").arg(peak, 0, 'f', 3)));

    // Signal gone: slow release holds the peak, 10 dB/s.
    t += 33;
    fx.feed(quiet, t);
    double held = fx.hybridAntenna(t);
    QVERIFY2(held > kS9Dbm - 0.5,
             qPrintable(QString("peak dropped too fast: %1 dBm").arg(held, 0, 'f', 3)));

    t += 200;
    fx.feed(quiet, t);
    held = fx.hybridAntenna(t);
    const double expected = kS9Dbm - SpectrumWidget::kHybridPeakDecayDbPerSec * 0.2;
    QVERIFY2(std::abs(held - expected) < 0.5,
             qPrintable(QString("held %1 dBm, expected about %2 dBm")
                            .arg(held, 0, 'f', 2).arg(expected, 0, 'f', 2)));

    // A 1-in-6 duty-cycle pulse train: the average power would be about
    // -81 dBm, but the peak meter must keep reaching about -73 dBm.
    t = 5000;
    double maxSeen = -1000.0;
    for (int i = 0; i < 6; ++i) {
        const bool on = (i == 0);
        fx.feed(on ? burst : quiet, t);
        const double got = fx.hybridAntenna(t);
        if (on) { maxSeen = got; }
        t += 166;   // one second per six-frame cycle
    }
    QVERIFY2(maxSeen > kS9Dbm - 0.3,
             qPrintable(QString("pulse peak %1 dBm did not reach true peak")
                            .arg(maxSeen, 0, 'f', 2)));
}

void TestSMeterSignalMaxBin::adjacentCarrierDoesNotCompressInFilterReading()
{
    // A very strong out-of-passband carrier must not bias the outside-bin
    // noise estimate or the in-filter channel power.
    Fixture fx;
    FrameSpec spec;
    spec.carrierAntennaDbm = kS9Dbm;
    spec.adjacentAntennaDbm = -20.0;
    spec.adjacentOffsetBins = 3000;    // ~35 kHz away, inside the 192 kHz DDC
    spec.noiseMeanRawDbm = -123.0 - kCalDb;
    spec.seed = 41;
    fx.feed(spec, 1000);
    const double got = fx.hybridAntenna(1000);
    QVERIFY2(std::abs(got - kS9Dbm) < 0.15,
             qPrintable(QString("with adjacent carrier: %1 dBm").arg(got, 0, 'f', 3)));
}

QTEST_MAIN(TestSMeterSignalMaxBin)
#include "tst_smeter_signal_maxbin.moc"
