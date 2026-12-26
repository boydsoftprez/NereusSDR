#pragma once
// no-port-check: NereusSDR-original test helper.
// What a radio's forward and reflected power read during a pulsed TUNE, fed
// to the real SWR protection. A simulation, no radio and no RF.
// Modification history (NereusSDR):
//   2026-12-25 - Created from tst_pulsed_tune.cpp, with Protocol 1's own
//                status order, averaging, slow readings and a chosen
//                alignment of pulse and reading. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25 - A TUNE that goes steady is followed on to the trip.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include "core/safety/SwrProtectionController.h"

namespace PulsedTuneReadings {

struct Pulse {
    int perSecond;
    double onPercent;
    double rampMs;
    double periodMs() const { return 1000.0 / perSecond; }
    double onMs() const { return periodMs() * onPercent / 100.0; }
    // Part of the full level (volts), `ms` after TUNE went on. The generator
    // starts with the gap and its ramps are raised cosines in level.
    double level(double ms) const
    {
        const double gapMs = periodMs() - onMs() - 2.0 * rampMs;
        const double t = ms < 0.0 ? -1.0 : std::fmod(ms, periodMs()) - gapMs;
        if (t < 0.0) { return 0.0; }
        if (t < rampMs) { return 0.5 * (1.0 - std::cos(std::numbers::pi * t / rampMs)); }
        if (t > rampMs + onMs()) {
            return 0.5 * (1.0 + std::cos(std::numbers::pi * (t - rampMs - onMs()) / rampMs));
        }
        return 1.0;
    }
};

struct Load {
    double forwardW;
    double swr;
    double rho() const { return (swr - 1.0) / (swr + 1.0); }
};

struct Train {
    Pulse pulse;
    // Protocol 2: both powers in one reading. Else Protocol 1: five status
    // words in turn, the forward power in the second and the reflected power
    // in the third, a word per USB frame of 1.3125 ms (one receiver at
    // 48 kHz) and a reading for each packet of two.
    bool paired = true;
    double readingMs = 1.0;    // Protocol 2, time between readings
    double averageMs = 0.0;    // the radio's detector averages its volts
    double startMs = 0.0;      // the first reading, against the pulses
    bool steady = false;       // a steady TUNE instead
    double peakW = 50.0;       // forward power at the top of a pulse
};

// SWR protection as Setup sets it. The app's own default is off, limit 2.0
// (RadioModel's constructor); it is on here.
struct Protection {
    float limit = 2.0f;
};

struct Outcome {
    double tripMs = -1.0;           // when the protection tripped
    double wentSteadyMs = -1.0;     // when TUNE went steady, if before that
    int fullPowerReadings = 0;      // until the trip
    double lowestSwr = 99.0;        // read with 5 W or more
    double highestSwr = 0.0;
    // The end of the pulsing: the trip, or going steady.
    double endMs() const { return wentSteadyMs >= 0.0 ? wentSteadyMs : tripMs; }
};

// Feeds `train` for `forMs`, or until the protection trips. The load changes
// at `changeMs`. `Picker` is the app's choice of readings: start(train),
// accept(f, r, newPair, ms), shouldGoSteady() and goSteady(ms). When it goes
// steady the carrier does as SetTXAPostGenPulseHold makes it: the pulse that is
// on stays on, or else the next one.
template <typename Picker>
Outcome run(const Train& train, const Load& before, const Load& after, double changeMs,
            double forMs, const Protection& settings = {})
{
    constexpr double kStepMs = 0.0625;
    constexpr double kUsbFrameMs = 63.0 / 48.0;
    const auto count = static_cast<std::size_t>(forMs / kStepMs) + 1;
    std::vector<double> forward(count);     // volts
    std::vector<double> reflected(count);
    double steadyFromMs = train.steady ? 0.0 : forMs + 1.0;
    const auto levelAt = [&](double ms) {
        return ms >= steadyFromMs ? 1.0 : train.pulse.level(ms);
    };
    const auto fill = [&] {
        for (std::size_t i = 0; i < count; ++i) {
            const double ms = double(i) * kStepMs;
            const Load& load = ms < changeMs ? before : after;
            forward[i] = levelAt(ms) * std::sqrt(load.forwardW);
            reflected[i] = forward[i] * load.rho();
        }
        if (train.averageMs <= 0.0) { return; }
        const auto average = [&](std::vector<double>& volts) {
            const auto width = static_cast<std::size_t>(train.averageMs / kStepMs);
            const std::vector<double> in = volts;
            double sum = 0.0;
            for (std::size_t i = 0; i < in.size(); ++i) {
                sum += in[i] - (i >= width ? in[i - width] : 0.0);
                volts[i] = sum / double(width);
            }
        };
        average(forward);
        average(reflected);
    };
    fill();
    const auto watts = [](const std::vector<double>& volts, double ms) {
        const double v = volts[std::min(volts.size() - 1, std::size_t(ms / kStepMs))];
        return v * v;
    };

    NereusSDR::safety::SwrProtectionController protection;
    protection.setEnabled(true);
    protection.setLimit(settings.limit);
    Picker picker;
    if (!train.steady) { picker.start(train); }
    Outcome out;
    // False: done.
    const auto feed = [&](double ms, double f, double r, bool newPair) {
        if (ms >= changeMs && levelAt(ms) > 0.999) {
            ++out.fullPowerReadings;
        }
        const bool counts = train.steady || picker.accept(f, r, newPair, ms);
        if (!train.steady && out.wentSteadyMs < 0.0 && picker.shouldGoSteady()) {
            out.wentSteadyMs = ms;
            picker.goSteady(ms);
            for (steadyFromMs = ms; train.pulse.level(steadyFromMs) < 0.9999;) {
                steadyFromMs += kStepMs;
            }
            fill();
        }
        if (!counts) { return true; }
        protection.ingest(float(f), float(r), true);
        if (f >= 5.0) {
            out.lowestSwr = std::min(out.lowestSwr, double(protection.measuredSwr()));
            out.highestSwr = std::max(out.highestSwr, double(protection.measuredSwr()));
        }
        if (protection.highSwr()) {
            out.tripMs = ms;
            return false;
        }
        return true;
    };
    if (train.paired) {
        for (double ms = train.startMs; ms < forMs; ms += train.readingMs) {
            if (!feed(ms, watts(forward, ms), watts(reflected, ms), true)) { break; }
        }
        return out;
    }
    double heldForward = 0.0;
    double heldReflected = 0.0;
    bool newPair = false;
    bool news = false;    // powers or volts, else nothing is passed on
    int word = 0;
    for (double ms = train.startMs; ms < forMs; ms += kUsbFrameMs, ++word) {
        if (word % 5 == 1) { heldForward = watts(forward, ms); }
        if (word % 5 == 2) {
            heldReflected = watts(reflected, ms);
            newPair = true;
        }
        news |= word % 5 >= 1 && word % 5 <= 3;
        if (word % 2 == 1 && news) {
            if (!feed(ms, heldForward, heldReflected, newPair)) { break; }
            newPair = false;
            news = false;
        }
    }
    return out;
}

} // namespace PulsedTuneReadings
