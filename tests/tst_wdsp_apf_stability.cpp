// =================================================================
// tests/tst_wdsp_apf_stability.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original linked-WDSP test.
//
// Before WDSP 2.2.0 the APF's bi-quad (third_party/wdsp/src/iir.c,
// calc_speak) turned unstable once its bandwidth passed about 1.18 times its
// centre frequency; 2.2.0 holds that ratio to 1. An impulse through WDSP's
// own filter must die away for every centre and bandwidth the controls
// allow, and at the 600 Hz NereusSDR used to send.
//
// Simo (IU3QEZ), AI-assisted via Anthropic Claude Code. 2026-12-23.
// =================================================================
#include <QtTest>

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/ControlRanges.h"
#include "core/CwTypes.h"

// third_party/wdsp/src/iir.h; SPEAK is a struct pointer, opaque here.
extern "C" {
void* create_speak(int run, int size, double* in, double* out, int rate, double f,
                   double bw, double gain, int nstages, int design);
void xspeak(void* a);
void destroy_speak(void* a);
}

using namespace NereusSDR;

namespace {

constexpr int kRateHz = 48000;
constexpr int kSamples = 24000;   // half a second

// Whether an impulse's last tenth is finite and far below its peak.
bool impulseDies(double centreHz, double bandwidthHz)
{
    std::vector<double> buffer(static_cast<std::size_t>(2 * kSamples), 0.0);
    buffer[0] = 1.0;
    // As RXA.c creates it: four stages, design 1.
    void* filter = create_speak(1, kSamples, buffer.data(), buffer.data(), kRateHz,
                                centreHz, bandwidthHz, 1.0, 4, 1);
    xspeak(filter);
    destroy_speak(filter);
    double peak = 0.0;
    double tail = 0.0;
    for (int i = 0; i < kSamples; ++i) {
        const double v = std::abs(buffer[static_cast<std::size_t>(2 * i)]);
        if (!std::isfinite(v)) { return false; }
        peak = std::max(peak, v);
        if (i >= kSamples * 9 / 10) { tail = std::max(tail, v); }
    }
    return peak > 0.0 && tail < peak * 1.0e-3;
}

} // namespace

class TestWdspApfStability : public QObject {
    Q_OBJECT
private slots:
    void theBiQuadIsStableOverTheControlsRange()
    {
        for (int pitch : {kCwPitchMinHz, 300, 400, 600, 1000, kCwPitchMaxHz}) {
            for (int tune : {ControlRanges::kApfTuneMinHz, -100, 0, ControlRanges::kApfTuneMaxHz}) {
                for (int width : {ControlRanges::kApfBandwidthMinHz, 50,
                                  ControlRanges::kApfBandwidthMaxHz}) {
                    QVERIFY2(impulseDies(pitch + tune, width),
                             qPrintable(QStringLiteral("pitch %1 tune %2 bandwidth %3")
                                            .arg(pitch).arg(tune).arg(width)));
                }
            }
        }
    }

    // WDSP 2.2.0's own hold on the ratio. A WDSP without it grows here.
    void wdspHoldsAWideBandwidthStable()
    {
        QVERIFY(impulseDies(450.0, 600.0));
        QVERIFY(impulseDies(400.0, 600.0));
    }
};

QTEST_MAIN(TestWdspApfStability)
#include "tst_wdsp_apf_stability.moc"
