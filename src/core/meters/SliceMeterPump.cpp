// =================================================================
// src/core/meters/SliceMeterPump.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//
// See SliceMeterPump.h for the full design comment. This is the same
// per-slice polling logic src/gui/meters/MeterPoller.cpp's
// pollSliceSMeters() ran, plus pollSMeter()'s rxMode()-driven source
// selection (Remote-daemon R2 Task 12 step 7), relocated to src/core/ and
// adapted to write SliceModel::signalStrengthDbm directly instead of
// emitting a signal MainWindow had to route by hand.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-08-06 -- Remote-daemon R2 Task 12: extracted from
//                 src/gui/meters/MeterPoller.cpp's pollSliceSMeters() /
//                 pollSMeter() into a core-side, RadioModel-owned QTimer.
//                 J.J. Boyd (KG4VCF), with AI-assisted transformation via
//                 Anthropic Claude Code.
//   2026-09-23 -- R-R3-13: link-down and no-channel slices get the -400
//                 dBm no-reading value on all three readings. J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via Anthropic
//                 Claude Code.
//   2026-09-26 -- R-R3-13 / R-R3-49 (remote-window parity Task 15): the
//                 ADC and AGC readings (dsp.cs CalculateRXMeter, console.cs
//                 :46910-46914 [v2.10.3.15]) per slice, cleared with the
//                 rest; polled(). J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-09-24 -- R-R3-39: RxChannel::getMeter reads the cache the
//                 receive lane refreshes, so this poll, on the event loop,
//                 makes no WDSP call; its reads keep the cache refreshed at
//                 this timer's interval. J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-28 -- R-R3-46 / R-R3-11: each slice's readings take the
//                 offset of the ADC it is on (RadioModel::
//                 rxMeterOffsetDbForSlice), not slice A's. J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via Anthropic
//                 Claude Code.
//   2026-10-11 -- Max Bin per slice (setMaxBinSource): with several
//                 slices every flag showed the one display-0 value, which
//                 followed the active pan. J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-10-22 -- RX meter stamps: each slice's readings come from one
//                 receive lane refresh (RxChannel::meterReadings) and carry
//                 its read time as the slice's meterReadingNs, so a remote
//                 window can hold them until their audio plays. NereusSDR-
//                 original. J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-10-25 -- Roundtable fix wave: a clear stamps the slice after the
//                 eight no-reading values, as a poll does, so a listener on
//                 meterReadingNsChanged never reads the last real value
//                 under the new stamp. NereusSDR-original. J.J. Boyd
//                 (KG4VCF), AI-assisted via Claude Code.
// =================================================================

/*  MeterManager.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

#include "core/meters/SliceMeterPump.h"

#include "core/AppSettings.h"
#include "core/ConnectionState.h"
#include "core/RadioStatus.h"
#include "core/RxChannel.h"
#include "core/WdspEngine.h"
#include "core/dsp/RxNoiseFloor.h"
#include "core/WdspTypes.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QDateTime>
#include <QtNumeric>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

SliceMeterPump::SliceMeterPump(RadioModel* radioModel, QObject* parent)
    : QObject(parent)
    , m_radioModel(radioModel)
{
    // Seed the interval from the persisted Multimeter delay so a headless
    // daemon -- which never constructs MultimeterPage, ever -- still
    // honours the operator's last-chosen cadence from the very first
    // tick, rather than a hardcoded default the delay slider cannot
    // reach. Same key MultimeterPage.cpp's loadSettings()/connectSignals()
    // read/write, and the same AppSettings-at-construction pattern
    // SliceModel::setupRadeIdleClearTimer already uses for RadeIdleClearMs.
    auto& s = AppSettings::instance();
    const int ms = s.value(QStringLiteral("MultimeterDelayMs"), 100).toInt();
    m_timer.setInterval(std::clamp(ms, 10, 2000));
    connect(&m_timer, &QTimer::timeout, this, &SliceMeterPump::poll);
}

SliceMeterPump::~SliceMeterPump() = default;

void SliceMeterPump::setSourceSelector(std::function<MeterSource()> selector)
{
    m_sourceSelector = std::move(selector);
}

void SliceMeterPump::setMaxBinSource(std::function<double(const SliceModel*)> source)
{
    m_maxBinSource = std::move(source);
}

void SliceMeterPump::setDisplayFloorSource(
    std::function<double(const SliceModel*)> source)
{
    m_displayFloorSource = std::move(source);
}

// Matches MeterPoller::setIntervalMs's clamp (MeterPoller.cpp) against the
// same MultimeterPage spinbox range.
void SliceMeterPump::setIntervalMs(int ms)
{
    m_timer.setInterval(std::clamp(ms, 10, 2000));
}

int SliceMeterPump::intervalMs() const
{
    return m_timer.interval();
}

// From Thetis console.cs:46914 [v2.10.3.15]:
//   if (MeterManager.RequiresUpdate(1, Reading.AGC_GAIN)) _RX1MeterValues[Reading.AGC_GAIN] = 0 - WDSP.CalculateRXMeter(0, 0, WDSP.MeterType.AGC_GAIN);
double SliceMeterPump::thetisAgcGainReading(double rawRxaAgcGain)
{
    // NereusSDR (R-R3-13): WDSP's meter reads -400 until it has measured a
    // block (its no-reading floor); negated, that would show as a 400 dB
    // gain. It stays the no-reading value, shown as "--".
    if (!(rawRxaAgcGain > kNoReadingDbm)) {
        return kNoReadingDbm;
    }
    return 0.0 - rawRxaAgcGain;
}

void SliceMeterPump::start()
{
    m_timer.start();
}

void SliceMeterPump::stop()
{
    m_timer.stop();
}

namespace {

// R-R3-13: all three readings of one slice go to the no-reading value.
// Parity Task 15: the ADC and AGC readings with them.
// RX meter stamps: a clear that changes a reading is stamped with the time
// of this tick, so a remote window keeps it in order behind the readings
// before it; one that changes nothing keeps the last stamp. The stamp goes
// last, as poll() stamps last: a listener on meterReadingNsChanged (the
// Roundtable meter push) reads the values when the stamp moves.
void clearSliceReadings(SliceModel* slice)
{
    const double kNone = SliceMeterPump::kNoReadingDbm;
    const bool alreadyClear = slice->signalStrengthDbm() == kNone
        && slice->signalPeakDbm() == kNone && slice->signalAverageDbm() == kNone
        && slice->adcPeakDbfs() == kNone && slice->adcAverageDbfs() == kNone
        && slice->agcGainDb() == kNone && slice->agcPeakDb() == kNone
        && slice->agcAverageDb() == kNone;
    slice->setSignalStrengthDbm(SliceMeterPump::kNoReadingDbm);
    slice->setSignalPeakDbm(SliceMeterPump::kNoReadingDbm);
    slice->setSignalAverageDbm(SliceMeterPump::kNoReadingDbm);
    slice->setAdcPeakDbfs(SliceMeterPump::kNoReadingDbm);
    slice->setAdcAverageDbfs(SliceMeterPump::kNoReadingDbm);
    slice->setAgcGainDb(SliceMeterPump::kNoReadingDbm);
    slice->setAgcPeakDb(SliceMeterPump::kNoReadingDbm);
    slice->setAgcAverageDb(SliceMeterPump::kNoReadingDbm);
    if (!alreadyClear) {
        slice->setMeterReadingNs(RxChannel::meterClockNs());
    }
}

qint64 meterFloorKey(int sliceId, int band)
{
    const int b = std::clamp(band, RxNoiseFloor::kBandMin, RxNoiseFloor::kBandMax);
    return (static_cast<qint64>(sliceId) << 8) | static_cast<qint64>(b);
}

void eraseSliceFloors(QHash<qint64, double>& floors, int sliceId)
{
    for (auto it = floors.begin(); it != floors.end();) {
        if ((it.key() >> 8) == static_cast<qint64>(sliceId)) {
            it = floors.erase(it);
        } else {
            ++it;
        }
    }
}

QString meterFloorSettingKey(int sliceId, int band, const char* field)
{
    return QStringLiteral("RxNoiseFloor/Slice%1/Band%2/%3")
        .arg(sliceId).arg(band).arg(QLatin1String(field));
}

void loadMeterFloor(QHash<qint64, double>& map, qint64 key,
                    int sliceId, int band, const char* field,
                    double& relearnLeft)
{
    if (map.contains(key)) { return; }
    auto& settings = AppSettings::instance();
    const QString skey = meterFloorSettingKey(sliceId, band, field);
    if (!settings.contains(skey)) { return; }
    bool ok = false;
    const double value = settings.value(skey).toDouble(&ok);
    if (ok && std::isfinite(value) && value > -300.0 && value < 100.0) {
        map.insert(key, value);
        relearnLeft = std::max(relearnLeft, RxNoiseFloor::kBandRelearnSec);
    }
}

void persistMeterFloors(const QHash<qint64, double>& peakFloors,
                        const QHash<qint64, double>& averageFloors,
                        qint64 key, int sliceId, int band)
{
    auto& settings = AppSettings::instance();
    if (peakFloors.contains(key)) {
        settings.setValue(meterFloorSettingKey(sliceId, band, "PeakFloorDbm"),
                          QString::number(peakFloors.value(key), 'f', 2));
    }
    if (averageFloors.contains(key)) {
        settings.setValue(meterFloorSettingKey(sliceId, band, "AverageFloorDbm"),
                          QString::number(averageFloors.value(key), 'f', 2));
    }
}

} // namespace

void SliceMeterPump::poll()
{
    emit polled();
    if (!m_radioModel) { return; }

    // NereusSDR (R-R3-13): only a Connected link carries receive readings.
    // A local LinkLost keeps the RX channels alive, so the channel alone
    // cannot say whether a reading exists; without this the flag would
    // hold a frozen or floor value. Same rule MainWindow applies to the
    // container meters and the S-meter header (setLocalRxReadingAvailable
    // fed from connectionStateChanged). Checked before the TX gate so a
    // link that drops while keyed still clears the flags.
    if (m_radioModel->connectionState() != ConnectionState::Connected) {
        for (SliceModel* slice : m_radioModel->slices()) {
            if (slice) { clearSliceReadings(slice); }
        }
        return;
    }

    // MOX gate. RadioStatus::isTransmitting() covers MOX asserted by ANY
    // PTT source, unlike MeterPoller's own m_inTx, which is fed only by
    // MoxController::moxStateChanged (MeterPoller.cpp's setInTx doc
    // comment) -- the narrower of the two. Matches the headless precedent
    // at TciServer.cpp's TX-sensor broadcast timer, which gates the same
    // way for the same reason. While transmitting this touches NO slice at
    // all, leaving every S-meter reading exactly where the last RX-mode poll
    // left it.
    if (m_radioModel->radioStatus().isTransmitting()) {
        return;
    }

    WdspEngine* engine = m_radioModel->wdspEngine();
    if (!engine) { return; }

    // rxMode()-driven source selection (Task 12 step 7). Unset (every
    // headless-daemon construction, and any test that never calls
    // setSourceSelector) defaults to SignalAverage, matching the
    // pre-Task-12 pollSliceSMeters()'s fixed choice exactly.
    const MeterSource source =
        m_sourceSelector ? m_sourceSelector() : MeterSource::SignalAverage;

    // From Thetis console.cs:21040 [v2.10.3.13] -- RXOffset = RXPreampOffset
    // + RXCalibrationOffset. Same cumulative cal term MeterPoller.cpp's
    // poll()/pollSMeter() apply, read once per tick here too.
    // RXCalibrationOffset, which RXOffset sums, ends its rx2 6 m gain
    // branch on this line (that branch is not ported: rxMeterOffsetDb()
    // applies the meter cal only, see its comment in RadioModel.h):
    //   console.cs:21035 [v2.10.3.13]
    //   HardwareSpecific.Model == HPSDRModel.ANAN_G2_1K || HardwareSpecific.Model == HPSDRModel.REDPITAYA) //DH1KLM
    // R-R3-46 / R-R3-11: slice A's (RX1's) offset, for Max Bin, which reads
    // display channel 0; each slice's own below.
    const double rxOffsetDb = m_radioModel->rxMeterOffsetDb();

    // With no per-slice source (setMaxBinSource: nereusd, tests), MaxBin
    // is the engine's single reading (FFTEngine display channel 0 --
    // single-panadapter assumption; see WdspEngine::getMaxBinDbm's own doc
    // comment), so it is computed once per tick rather than once per
    // slice -- every slice reads the identical value. A window supplies the
    // per-slice source, used in the loop below instead.
    // Matches MeterPoller::pollSMeter()'s MaxBin branch:
    //
    // From Thetis console.cs:46881 [v2.10.3.13]:
    //   if (max_bin > -400f)
    //       _RX1MeterValues[Reading.SIGNAL_MAX_BIN] = max_bin + offset;
    // (else the -400 "not active" sentinel passes through unchanged).
    double maxBinDbm = -400.0;
    if (source == MeterSource::MaxBin && !m_maxBinSource) {
        const double raw = engine->getMaxBinDbm(/*disp=*/0);
        maxBinDbm = (raw > -400.0) ? (raw + rxOffsetDb) : raw;
    }

    for (SliceModel* slice : m_radioModel->slices()) {
        if (!slice) { continue; }

        // Slice id doubles as the WDSP RX channel id (the invariant
        // Sub-Epic I establishes), so sliceIndex() indexes rxChannel()
        // directly -- the same fact the now-removed MeterPoller::
        // setSliceChannels() relied on for the mechanism this replaces.
        RxChannel* ch = engine->rxChannel(slice->sliceIndex());
        if (!ch) {
            // No channel (this slice has not been bound to hardware): there
            // is no reading, so show none (R-R3-13) rather than leaving a
            // stale value or the -140.0 construction default on the flag.
            clearSliceReadings(slice);
            continue;
        }

        // R-R3-46 / R-R3-11: each slice's own receive offset, Thetis
        // RXOffset(rx) for the receiver whose attenuator its ADC carries
        // (RadioModel::rxMeterOffsetDbForSlice): a slice on the other ADC
        // reads that ADC's attenuator, not slice A's.
        double sliceOffsetDb =
            m_radioModel->rxMeterOffsetDbForSlice(slice->sliceIndex());
        if (slice->rxNoiseFloorEnabled()) {
            // RX Noise Floor keeps RX ATT visible: leave the step-attenuator
            // term out so every S-meter source moves with ATT like the pan.
            sliceOffsetDb -= m_radioModel->rxStepAttOffsetDbForSlice(
                slice->sliceIndex());
        }

        // Read and publish both source readings on every RX tick.  The
        // selected signalStrengthDbm below remains the legacy analog-meter
        // view; publishing the sources independently lets a remote GUI make
        // that selection from station telemetry without a local WDSP read.
        // From Thetis Console/dsp.cs:954 [@501e3f5] (CalculateRXMeter):
        //   case MeterType.SIGNAL_STRENGTH: val = GetRXAMeter(channel, RXA_S_PK);
        // The adjacent ADC_REAL case at dsp.cs:959 carries //MW0LGE [2.9.0.7]
        // attribution that we preserve verbatim per GPL inline-tag rule.
        // Display-side offset per console.cs:46824 [v2.10.3.13].
        // RX meter stamps: every reading below comes from this one lane
        // refresh, read when readings.readNs says (asking the lane for the
        // next one, as getMeter did).
        const RxChannel::MeterReadings readings = ch->meterReadings();
        double signalPeakDbm =
            readings.value(RxMeterType::SignalPeak) + sliceOffsetDb;


        // From Thetis Console/dsp.cs:957 [@501e3f5] (CalculateRXMeter):
        //   case MeterType.AVG_SIGNAL_STRENGTH: val = GetRXAMeter(channel, RXA_S_AV);
        // The adjacent ADC_REAL case at dsp.cs:959 carries //MW0LGE [2.9.0.7]
        // attribution that we preserve verbatim per GPL inline-tag rule.
        // Display-side offset per console.cs:46828 [v2.10.3.13].
        double signalAverageDbm =
            readings.value(RxMeterType::SignalAvg) + sliceOffsetDb;

        // R-R3-39: the readings above come from the receive lane's cache,
        // and reading them asked the lane for a fresh one. Until the lane
        // has read the channel since its last start or stop the cache may
        // hold the state before it, so the slice shows no reading yet, the
        // same as a slice with no channel.
        if (!ch->meterReadingReady()) {
            clearSliceReadings(slice);
            continue;
        }

        double dbm = -140.0;
        switch (source) {
        case MeterSource::SignalPeak:
            // From Thetis Console/dsp.cs:954 [@501e3f5] (CalculateRXMeter):
            //   case MeterType.SIGNAL_STRENGTH: val = GetRXAMeter(channel, RXA_S_PK);
            // The adjacent ADC_REAL case at dsp.cs:959 carries //MW0LGE [2.9.0.7]
            // attribution that we preserve verbatim per GPL inline-tag rule
            // (same preservation MeterPoller.cpp's own pollSMeter() carries
            // for this identical citation).
            // Display-side offset per console.cs:46824 [v2.10.3.13].
            dbm = signalPeakDbm;
            break;
        case MeterSource::SignalAverage:
            // From Thetis Console/dsp.cs:957 [@501e3f5] (CalculateRXMeter):
            //   case MeterType.AVG_SIGNAL_STRENGTH: val = GetRXAMeter(channel, RXA_S_AV);
            // The adjacent ADC_REAL case at dsp.cs:959 carries //MW0LGE [2.9.0.7]
            // attribution that we preserve verbatim per GPL inline-tag rule
            // (same preservation MeterPoller.cpp's own pollSMeter() carries
            // for this identical citation).
            // Display-side offset per console.cs:46828 [v2.10.3.13].
            dbm = signalAverageDbm;
            break;
        case MeterSource::MaxBin:
            if (m_maxBinSource) {
                // This slice's own reading, with its own receiver's offset.
                // From Thetis console.cs:47136-47137 [v2.10.3.15] (RX2;
                // RX1 is :46959-46960, each with its receiver's offset):
                //   float max_bin = (float)WDSP.GetDetectMaxBin(1);
                //   if (max_bin > -400f) _RX2MeterValues[Reading.SIGNAL_MAX_BIN] = max_bin + offset;
                // No pan of this window shows this slice's receiver: no
                // reading (R-R3-13), never another slice's.
                const double raw = m_maxBinSource(slice);
                dbm = (std::isfinite(raw) && raw > kNoReadingDbm)
                    ? raw + sliceOffsetDb : kNoReadingDbm;
            } else {
                dbm = maxBinDbm;
            }
            break;
        }
        // Receive noise-floor display shaping. Peak and average readings
        // have different quiet levels, so each tracks its own floor: it
        // follows a quieter reading down and rises slowly only while no
        // signal holds it up. The same rule lowers the floor readings by
        // the selected depth and leaves a signal above floor + threshold
        // untouched. MaxBin readings from a pan are already shaped on the
        // trace; only the raw engine fallback is shaped here.
        const int nfDepth = slice->rxNoiseFloorDepthDb();
        const int nfThreshold = slice->rxNoiseFloorThresholdDb();
        const bool nfEnabled = slice->rxNoiseFloorEnabled() && nfDepth > 0;
        const bool rawPeakValid = std::isfinite(signalPeakDbm)
            && signalPeakDbm > kNoReadingDbm;
        const bool rawAvgValid = std::isfinite(signalAverageDbm)
            && signalAverageDbm > kNoReadingDbm;
        const bool nfActive = nfEnabled && (rawPeakValid || rawAvgValid);
        const double rawPeakDbm = signalPeakDbm;
        const double rawAverageDbm = signalAverageDbm;
        double peakFloorDbm = -400.0;
        double averageFloorDbm = -400.0;
        if (nfActive) {
            const int id = slice->sliceIndex();
            const int band = std::clamp(static_cast<int>(slice->band()),
                                        RxNoiseFloor::kBandMin,
                                        RxNoiseFloor::kBandMax);
            const qint64 key = meterFloorKey(id, band);
            const double bandwidthHz = std::abs(
                static_cast<double>(slice->filterHigh() - slice->filterLow()));
            const int lastBand = m_meterLastBand.value(id, -1);
            const double lastBandwidthHz = m_meterLastBandwidthHz.value(id, bandwidthHz);
            const bool bandChanged = lastBand >= 0 && lastBand != band;
            if (bandChanged) {
                const qint64 oldKey = meterFloorKey(id, lastBand);
                persistMeterFloors(m_meterPeakFloorDbm, m_meterAverageFloorDbm,
                                   oldKey, id, lastBand);
                m_meterLastPersistMs.remove(oldKey);
            }
            if (lastBand != band
                || (bandwidthHz > 0.0 && lastBandwidthHz > 0.0
                    && std::abs(bandwidthHz - lastBandwidthHz) > 1.0)) {
                // Band, mode/filter or receiver change: let the restored
                // per-band floor re-acquire the current noise quickly while
                // no station is present.
                m_meterRelearnLeftSec[id] = RxNoiseFloor::kBandRelearnSec;
            }
            double& relearnLeft = m_meterRelearnLeftSec[id];
            loadMeterFloor(m_meterPeakFloorDbm, key, id, band,
                           "PeakFloorDbm", relearnLeft);
            loadMeterFloor(m_meterAverageFloorDbm, key, id, band,
                           "AverageFloorDbm", relearnLeft);
            m_meterLastBand[id] = band;
            m_meterLastBandwidthHz[id] = bandwidthHz;
            const double dt = std::clamp(m_timer.interval() / 1000.0,
                                         0.01, 2.0);
            const bool stationPresent = m_radioModel->rxStationPresent(id);
            const bool relearn = relearnLeft > 0.0 && !stationPresent;
            const double riseRate = relearn
                ? RxNoiseFloor::kBandRelearnRiseDbPerSec
                : RxNoiseFloor::kNoiseRiseDbPerSec;
            const double rise = riseRate * dt;
            const auto track = [&](QHash<qint64, double>& map, double reading,
                                   bool valid) -> double {
                if (!valid) { return map.value(key, reading); }
                auto it = map.find(key);
                if (it == map.end()) {
                    it = map.insert(key, reading);
                } else if (reading < it.value()) {
                    it.value() += 0.3 * (reading - it.value());
                } else {
                    const bool nearFloor = reading < it.value()
                        + static_cast<double>(nfThreshold) + 3.0;
                    if (nearFloor || !stationPresent) {
                        it.value() = std::min(reading, it.value() + rise);
                    }
                }
                return it.value();
            };
            peakFloorDbm = track(m_meterPeakFloorDbm, rawPeakDbm, rawPeakValid);
            averageFloorDbm = track(m_meterAverageFloorDbm, rawAverageDbm,
                                    rawAvgValid);
            relearnLeft = std::max(0.0, relearnLeft - dt);
            const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
            const auto persistIt = m_meterLastPersistMs.constFind(key);
            if (persistIt == m_meterLastPersistMs.constEnd()) {
                // First tick on this band: let the floor settle before the
                // first persisted write, so a signal present on entry cannot
                // be saved as the baseline.
                m_meterLastPersistMs.insert(key, nowMs);
            } else if (nowMs - persistIt.value() >= 3000) {
                persistMeterFloors(m_meterPeakFloorDbm, m_meterAverageFloorDbm,
                                   key, id, band);
                m_meterLastPersistMs.insert(key, nowMs);
            }
            const double panFloorDbm = m_displayFloorSource
                ? m_displayFloorSource(slice) : qQNaN();
            const bool alignToPan = std::isfinite(panFloorDbm)
                && panFloorDbm > -300.0;
            const auto shape = [&](double reading, double sourceFloorDbm) {
                return alignToPan
                    ? RxNoiseFloor::shapedDisplayDbmToFloor(
                          reading, sourceFloorDbm, nfThreshold, panFloorDbm)
                    : RxNoiseFloor::shapedDisplayDbm(
                          reading, sourceFloorDbm, nfThreshold, nfDepth);
            };
            if (rawPeakValid) {
                signalPeakDbm = shape(rawPeakDbm, peakFloorDbm);
            }
            if (rawAvgValid) {
                signalAverageDbm = shape(rawAverageDbm, averageFloorDbm);
            }
            const bool panAlreadyShaped =
                source == MeterSource::MaxBin && m_maxBinSource;
            if (!panAlreadyShaped) {
                const double floorDbm = (source == MeterSource::SignalPeak)
                    ? peakFloorDbm : averageFloorDbm;
                dbm = shape(dbm, floorDbm);
            }
        } else {
            const int id = slice->sliceIndex();
            eraseSliceFloors(m_meterPeakFloorDbm, id);
            eraseSliceFloors(m_meterAverageFloorDbm, id);
            m_meterLastBand.remove(id);
            m_meterLastBandwidthHz.remove(id);
            m_meterRelearnLeftSec.remove(id);
            for (auto it = m_meterLastPersistMs.begin();
                 it != m_meterLastPersistMs.end();) {
                if ((it.key() >> 8) == static_cast<qint64>(id)) {
                    it = m_meterLastPersistMs.erase(it);
                } else {
                    ++it;
                }
            }
        }

        slice->setSignalStrengthDbm(dbm);
        slice->setSignalPeakDbm(signalPeakDbm);
        slice->setSignalAverageDbm(signalAverageDbm);

        // R-R3-13 / R-R3-49 (parity Task 15): the ADC and AGC readings a
        // container meter binds, for a remote window's meters. The same
        // WDSP meters the local MeterPoller reads (MeterPoller.cpp poll()),
        // with no RXOffset: Thetis adds it to the two signal readings only.
        // From Thetis Console/dsp.cs:959-974 [v2.10.3.15] (CalculateRXMeter):
        //   case MeterType.ADC_REAL:  // MW0LGE [2.9.0.7] not sure how these are real + imaginary values, they are ADC peak, and ADC average, according to rxa.c and rxa.h
        //       val = GetRXAMeter(channel, rxaMeterType.RXA_ADC_PK); // input peak MW0LGE [2.9.0.7]
        //   case MeterType.ADC_IMAG:
        //       val = GetRXAMeter(channel, rxaMeterType.RXA_ADC_AV); // input average MW0LGE [2.9.0.7]
        //   case MeterType.AGC_GAIN: val = GetRXAMeter(channel, rxaMeterType.RXA_AGC_GAIN);
        //   case MeterType.AGC_PK:   val = GetRXAMeter(channel, rxaMeterType.RXA_AGC_PK);
        //   case MeterType.AGC_AV:   val = GetRXAMeter(channel, rxaMeterType.RXA_AGC_AV);
        // and console.cs:46910-46914 [v2.10.3.15], no offset on any of them;
        // AGC_GAIN is 0 - the reading (thetisAgcGainReading).
        slice->setAdcPeakDbfs(readings.value(RxMeterType::AdcPeak));
        slice->setAdcAverageDbfs(readings.value(RxMeterType::AdcAvg));
        slice->setAgcGainDb(thetisAgcGainReading(readings.value(RxMeterType::AgcGain)));
        slice->setAgcPeakDb(readings.value(RxMeterType::AgcPeak));
        slice->setAgcAverageDb(readings.value(RxMeterType::AgcAvg));
        // RX meter stamps: when the lane read them (before its first
        // refresh, the time of this tick).
        slice->setMeterReadingNs(readings.readNs > 0 ? readings.readNs
                                                     : RxChannel::meterClockNs());
    }
}

} // namespace NereusSDR
