// no-port-check: test-only. Thetis file names appear only in source-cite
// comments. No Thetis logic is ported here; this file is NereusSDR-original.
//
// =================================================================
// A fake PA for PaGainCalibrationRun. As in the radio, the output depends
// only on the drive: commanded dBm minus the copy's effective gain (base
// gain minus the drive step's adjust). Drive to output is either a straight
// line in dB through (Max Power - trueGain, Max Power) with a per-band
// slope, or a table of points. Output is capped at a per-band ceiling to
// model drive headroom, and reads 0 below the meter's threshold.
// Each meter read is a new telemetry sample unless frozen. Nothing here
// touches a radio.
// =================================================================

#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "core/PaGainCalibrationRun.h"

namespace NereusSDR::PaGainCalTest {

class FakePaHost : public PaGainCalibrationHost {
public:
    FakePaHost()
    {
        for (int b = 0; b <= int(Band::Band6m); ++b) {
            gain[b] = 49.0f;
            trueGain[b] = 49.0;
            maxPower[b] = (b == int(Band::Band6m)) ? 75.0 : 100.0;
            ceiling[b] = 1000.0;
            adjustCells[b].fill(0.0f);
            slope[b] = 1.0;
        }
    }

    // Radio.
    bool live = true;
    QString prepareRefusal;
    QString keyRefusalText;  // keyTune() refuses with this
    QString blockedText;     // keyRefusal() answers this
    std::function<QString()> duringKey;  // runs inside keyTune(); its text refuses
    bool tuneDropped = false;  // someone else turned TUNE off
    int cutCount = 0;
    bool keyed = false;
    bool selectOk = true;  // selectBand() can move the slice
    Band selected = Band::GEN;
    int tuneWatts = 0;
    int keyCount = 0;
    bool restored = false;
    int restoreCount = 0;
    std::optional<CopyOutcome> outcome;
    bool active = true;
    QStringList calls;

    // Meter and protection.
    double reflectedRatio = 0.0;  // reflected / forward
    double protect = 1.0;
    bool highSwrFlag = false;
    int tripBand = -1;     // highSwr() goes true while keyed on this band
    double tripAtWatts = 0.0;  // ... with at least this output
    double limit = 3.0;
    bool frozenSample = false;
    std::deque<double> script;  // forward readings, one per sample, if set
    mutable quint64 sample = 0;
    mutable double lastForward = 0.0;

    // PA model, per band index.
    std::array<float, 11> gain{};
    std::array<double, 11> trueGain{};
    std::array<double, 11> maxPower{};
    std::array<double, 11> ceiling{};
    std::array<std::array<float, 9>, 11> adjustCells{};
    // dB of output per dB of drive (1.0 is a linear PA).
    std::array<double, 11> slope{};
    // Drive dBm to output dBm, rising; used in place of the line when set.
    std::array<QVector<std::pair<double, double>>, 11> curve{};
    double meterThreshold = 0.0;  // output below this reads meterRest
    double meterRest = 0.0;
    double dropAtWatts = 0.0;  // the output stops for good at this power
    mutable bool dropped = false;
    std::vector<double> keyPeaks;  // the metered output of each key-down
    double maxActual = 0.0;        // highest output, metered or not
    mutable double maxForward = 0.0;  // highest forward reading taken
    int saves = 0;

    static int idx(Band b) { return int(b); }

    // PaProfile::getGainForBand with calcDriveAdjust's interpolation.
    double effectiveGain(Band b, int watts) const
    {
        const auto& cells = adjustCells[idx(b)];
        auto cell = [&cells](int step) { return step < 1 || step > 9 ? 0.0 : double(cells[step - 1]); };
        if (watts <= 0 || watts >= 100) {
            return gain[idx(b)];
        }
        const double frac = (watts % 10) / 10.0;
        return gain[idx(b)] - (cell(watts / 10) * (1.0 - frac) + cell(watts / 10 + 1) * frac);
    }
    double driveDbm(Band b, int watts) const
    {
        return PaGainCalibrationRun::wattsToDbm(watts) - effectiveGain(b, watts);
    }
    double uncapped(Band b, int watts) const
    {
        const int i = idx(b);
        const double drive = driveDbm(b, watts);
        const double top = PaGainCalibrationRun::wattsToDbm(maxPower[i]);
        double out = top + slope[i] * (drive - (top - trueGain[i]));
        const auto& points = curve[i];
        if (points.size() >= 2) {
            int k = 0;
            while (k < points.size() - 2 && drive > points[k + 1].first) {
                ++k;
            }
            const auto& [x0, y0] = points[k];
            const auto& [x1, y1] = points[k + 1];
            out = y0 + (y1 - y0) * (drive - x0) / (x1 - x0);
        }
        return std::pow(10.0, out / 10.0) / 1000.0;
    }
    double output() const
    {
        if (!keyed) {
            return 0.0;
        }
        const double out = std::min(uncapped(selected, tuneWatts), ceiling[idx(selected)]);
        return dropped || out < meterThreshold ? meterRest : out;
    }

    // PaGainCalibrationHost.
    bool radioLive() const override { return live; }
    QString prepare() override
    {
        calls << QStringLiteral("prepare");
        return prepareRefusal;
    }
    void restoreRadioState() override
    {
        calls << QStringLiteral("restore");
        restored = true;
        ++restoreCount;
    }
    void endCopy(CopyOutcome o) override
    {
        calls << QStringLiteral("endCopy");
        outcome = o;
    }
    bool selectBand(Band b) override
    {
        calls << QStringLiteral("select %1").arg(int(b));
        selected = b;
        return selectOk;
    }
    void setTunePower(Band b, int watts) override
    {
        calls << QStringLiteral("tune %1 %2").arg(int(b)).arg(watts);
        tuneWatts = watts;
    }
    QString keyRefusal() override { return blockedText; }
    bool keyOn() const override { return keyed && !tuneDropped; }
    void cutTune(const QString&) override
    {
        ++cutCount;
        unkeyTune();
    }
    QString keyTune() override
    {
        calls << QStringLiteral("key");
        if (!keyRefusalText.isEmpty()) {
            return keyRefusalText;
        }
        if (duringKey) {
            const QString refusal = duringKey();
            if (!refusal.isEmpty()) {
                return refusal;
            }
        }
        keyed = true;
        ++keyCount;
        keyPeaks.push_back(output());
        maxActual = std::max(maxActual,
                             std::min(uncapped(selected, tuneWatts), ceiling[idx(selected)]));
        return {};
    }
    void unkeyTune() override
    {
        calls << QStringLiteral("unkey");
        keyed = false;
    }
    quint64 telemetrySample() const override
    {
        if (!frozenSample) {
            ++sample;
            if (!script.empty() && keyed) {
                auto* self = const_cast<FakePaHost*>(this);
                lastForward = self->script.front();
                self->script.pop_front();
            } else {
                lastForward = output();
            }
            maxForward = std::max(maxForward, lastForward);
            // This sample still has the power; the next ones do not.
            if (dropAtWatts > 0.0 && lastForward >= dropAtWatts) {
                dropped = true;
            }
        }
        return sample;
    }
    double forwardWatts() const override { return keyed ? lastForward : 0.0; }
    double reflectedWatts() const override { return forwardWatts() * reflectedRatio; }
    double protectFactor() const override { return protect; }
    bool highSwr() const override
    {
        return highSwrFlag
            || (keyed && idx(selected) == tripBand && output() >= tripAtWatts);
    }
    double swrLimit() const override { return limit; }
    bool copyIsActive() const override { return active; }
    float baseGain(Band b) const override { return gain[idx(b)]; }
    void setBaseGain(Band b, float g) override { gain[idx(b)] = g; }
    float adjust(Band b, int step) const override { return adjustCells[idx(b)][step]; }
    void setAdjust(Band b, int step, float v) override { adjustCells[idx(b)][step] = v; }
    void saveCopy() override { ++saves; }
    double maxPowerWatts(Band b) const override { return maxPower[idx(b)]; }
    bool driveAtFullScale(Band b, int watts) const override
    {
        return uncapped(b, watts) >= ceiling[idx(b)];
    }
    int driveByte(Band, int) const override { return 0; }
    QString paReadingsText() const override { return {}; }
};

} // namespace NereusSDR::PaGainCalTest
