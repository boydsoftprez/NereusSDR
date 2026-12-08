// no-port-check: test-only. NereusSDR-original.
// =================================================================
// tests/FakeZeroBeatHost.h  (NereusSDR)
// =================================================================
// A ZeroBeatHost for tests: the radio's power state, the stream's rate and
// a capture that hands over whatever frame the test sends (or one set to
// arrive during beginCapture). send() and frameOnBegin hand the frame over
// ZeroBeatService::kAverageFrames times, a whole capture of a steady
// spectrum; sendOne() hands it over once. The stream runs at 48 kHz, so
// the capture is 16384 points and one bin is 2.93 Hz.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-07 - Written for NereusSDR by Simo (IU3QEZ), with AI-assisted
//                implementation via Anthropic Claude Code; moved out of
//                tst_zero_beat_service for tst_zero_beat_station.
//   2026-12-08 - send() and frameOnBegin give kAverageFrames frames;
//                sendOne() gives one. Simo (IU3QEZ), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/ZeroBeatService.h"

#include <QVector>

#include <cmath>
#include <functional>
#include <optional>

namespace NereusSDR::ZeroBeatTest {

constexpr double kRate = 48000.0;
constexpr int kFft = 16384;
constexpr double kHzPerBin = kRate / kFft;  // 2.93 Hz
constexpr double kCentreBelowDialHz = 10000.0;
// The peak and the origin bin are both truncated to a bin: the result is
// within two bins of exact.
constexpr double kToleranceHz = 2.0 * kHzPerBin;

class FakeHost : public ZeroBeatHost {
public:
    bool live = true;
    double rateHz = kRate;
    bool canBegin = true;
    std::optional<ZeroBeatFrame> frameOnBegin;

    int begins = 0;
    int ends = 0;
    int stream = -1;
    int fftSize = 0;
    int fps = 0;
    std::function<void(const ZeroBeatFrame&)> deliver;

    bool radioLive() const override { return live; }
    double streamSampleRateHz(int) const override { return rateHz; }

    bool beginCapture(int s, int fft, int f,
                      std::function<void(const ZeroBeatFrame&)> frame) override
    {
        ++begins;
        stream = s;
        fftSize = fft;
        fps = f;
        if (!canBegin) {
            return false;
        }
        deliver = std::move(frame);
        if (frameOnBegin) {
            send(*frameOnBegin);
        }
        return true;
    }

    void endCapture() override
    {
        ++ends;
        deliver = nullptr;
    }

    // One frame. The service may end the capture inside, which clears
    // `deliver`, so it runs from a copy.
    void sendOne(const ZeroBeatFrame& frame)
    {
        const auto d = deliver;
        if (d) {
            d(frame);
        }
    }

    // A whole capture of the same frame; stops once the capture ends.
    void send(const ZeroBeatFrame& frame)
    {
        for (int i = 0; i < ZeroBeatService::kAverageFrames && deliver; ++i) {
            sendOne(frame);
        }
    }
};

// A frame centred at `centreHz` with one carrier at `carrierHz`.
ZeroBeatFrame frameWithCarrier(double centreHz, double carrierHz)
{
    ZeroBeatFrame f;
    f.centreHz = centreHz;
    f.sampleRateHz = kRate;
    f.binsLinear = QVector<float>(kFft, 1.0e-6f);
    const int bin = kFft / 2 + int(std::lround((carrierHz - centreHz) / kHzPerBin));
    if (bin >= 0 && bin < kFft) {
        f.binsLinear[bin] = 1.0f;
    }
    return f;
}

} // namespace NereusSDR::ZeroBeatTest
