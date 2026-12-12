// NereusSDR-original infrastructure — no Thetis source ported here.
// No upstream attribution required (NereusSDR filter-response test).
//
//   The display computes the unnotched WDSP bandpass design independently
//   of the live impulse cache, preserving both quadratures through the FFT.
//
//   The test constructs an RxChannel on channel 99 (never opened in WDSP),
//   sets filter edges via the carry-only setFilterLow/setFilterHigh setters,
//   then verifies that filterResponseMagnitudes() returns exactly nPoints
//   values and that the passband bin exceeds the out-of-band bin.
//
//   The test is guarded with HAVE_WDSP + HAVE_FFTW3: without both, the method
//   returns an empty vector and the test verifies that contract instead.
//

#include <QtTest/QtTest>
#include "core/RxChannel.h"

using namespace NereusSDR;

static constexpr int kTestChannel  = 99;  // Never opened via OpenChannel
static constexpr int kTestBufSize  = 64;
static constexpr int kTestRate     = 48000;

class TestFilterHighResolution : public QObject {
    Q_OBJECT

private slots:
    void returns_n_points_of_magnitude_data()
    {
        RxChannel ch(kTestChannel, kTestBufSize, kTestRate);

        // setFilterLow/setFilterHigh are carry-only — no WDSP call on ch 99.
        ch.setFilterLow(200);
        ch.setFilterHigh(2700);

        const QVector<float> mag = ch.filterResponseMagnitudes(512);

#if defined(HAVE_WDSP) && defined(HAVE_FFTW3)
        QCOMPARE(mag.size(), 512);

        // The entire returned vector spans DC to DSP Nyquist.
        const int passBandBin = qRound(1450.0 / 24000 * (mag.size()-1));
        const int outsideBin = qRound(5000.0 / 24000 * (mag.size()-1));

        qDebug() << "passband[" << passBandBin << "] =" << mag[passBandBin]
                 << " outside[" << outsideBin << "] =" << mag[outsideBin];

        // The passband magnitude should be substantially higher than the
        // out-of-band magnitude.  A well-designed windowed-sinc BPF achieves
        // ~60–80 dB stop-band rejection; a 10 dB margin is generous.
        QVERIFY(mag[passBandBin] > mag[outsideBin] + 10.0f);
#else
        // Without WDSP + FFTW3, the method returns an empty vector.
        QCOMPARE(mag.size(), 0);
#endif
    }

    void wdspBandpassUsesDspRateAndConfiguredSkirts()
    {
#if defined(HAVE_WDSP) && defined(HAVE_FFTW3)
        RxChannel channel(kTestChannel, kTestBufSize, 192000);
        channel.setFilterLow(300);
        channel.setFilterHigh(2700);
        double step = 0;
        const auto usb = channel.filterResponseBins(&step);
        QVERIFY(!usb.isEmpty());
        QCOMPARE(step * (usb.size() - 1), 24000.0);
        QVERIFY(step <= 3.0);
        const auto at = [&](int hz) { return usb.at(qRound(hz / step)); };
        QVERIFY(at(1500) > 0);
        QVERIFY(at(200) < at(1500) * .001);
        QVERIFY(at(400) > at(1500) * .99);
        channel.setFilterLow(-2700);
        channel.setFilterHigh(-300);
        const auto lsb = channel.filterResponseBins();
        QCOMPARE(lsb.size(), usb.size());
        for (int i = 0; i < usb.size(); ++i) {
            QVERIFY(std::abs(usb[i] - lsb[i]) < 1e-8);
        }
#endif
    }

    void asymmetricPassbandReflectsAroundItsOwnCentre()
    {
#if defined(HAVE_WDSP) && defined(HAVE_FFTW3)
        RxChannel channel(kTestChannel, kTestBufSize, 192000);
        for (int sign : {-1, 1}) {
            const int low = sign > 0 ? -1000 : -3000;
            const int high = sign > 0 ? 3000 : 1000;
            channel.setFilterLow(low);
            channel.setFilterHigh(high);
            double step = 0;
            const auto bins = channel.filterResponseBins(&step);
            QVERIFY(!bins.isEmpty());
            const auto at = [&](int offset) {
                const double hz = RxChannel::filterResponseOffset(offset, low, high);
                return bins.at(qRound(hz / step));
            };
            for (int edge : {low, high}) {
                QVERIFY(at(edge) > .4 && at(edge) < .6);
            }
            QVERIFY(at(low - 100) < .001);
            QVERIFY(at(low + 100) > .99);
            QVERIFY(at(high - 100) > .99);
            QVERIFY(at(high + 100) < .001);
            QVERIFY(at(-2000 * sign) < .001);
            QVERIFY(at(2000 * sign) > .99);
        }
#endif
    }

    void npoints_zero_returns_empty()
    {
        RxChannel ch(kTestChannel, kTestBufSize, kTestRate);
        const QVector<float> mag = ch.filterResponseMagnitudes(0);
        QCOMPARE(mag.size(), 0);
    }

    void npoints_negative_returns_empty()
    {
        RxChannel ch(kTestChannel, kTestBufSize, kTestRate);
        const QVector<float> mag = ch.filterResponseMagnitudes(-1);
        QCOMPARE(mag.size(), 0);
    }
};

QTEST_MAIN(TestFilterHighResolution)
#include "tst_filter_high_resolution.moc"
