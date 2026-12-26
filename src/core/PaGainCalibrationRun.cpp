// =================================================================
// src/core/PaGainCalibrationRun.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis [v2.10.3.15]:
//   Project Files/Source/Console/console.cs
//     CalibratePAGain (10241-10400)
//
// Original licence from the Thetis source file is included below,
// verbatim, with // --- From [filename] --- marker per
// CLAUDE.md "Byte-for-byte headers and multi-file attribution".
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-08 - Reimplemented in C++20/Qt6 for NereusSDR by Simo
//                (IU3QEZ), with AI-assisted transformation via Anthropic
//                Claude Code. PA gain calibration as a Core procedure.
//                Differences from Thetis:
//                - Each reading is a TUNE key-down, not MOX with a sine,
//                  and it ends when two telemetry samples agree, not after
//                  a fixed 2.5 s.
//                - The operator answers Go, Skip or Stop before the base
//                  gain and before the drive steps of every band.
//                - After base gain the run reads each 10 W to 90 W drive
//                  step once and corrects its adjust cell.
//                - Base gain is set to 49.0 dB when a band's base step
//                  first keys, not for every ticked band before the run; a
//                  band left before its first correction gets its source
//                  gain back.
//                - The 38.8 dB floor is written (Thetis writes the old
//                  gain), and the run checks SWR, over-power, open antenna
//                  and the protection state itself.
//                - Results go into a profile copy, never the source.
//   2026-12-09 - Each drive step's adjust cell is zeroed before its
//                key-down. Each base-gain step is divided by the PA's
//                slope (dB out per dB of drive): a damped first upward
//                step, then the slope measured between the last two
//                readings; Thetis applies the full difference, which
//                overshot an Anvelina on 12 m and 10 m. At most 6
//                corrections per band. The first upward step assumes
//                2.5 dB per dB (12 m measured 1.74). Each drive step is
//                keyed again after its correction, with the same slope
//                rule, until it is within tolerance or after 3 readings.
//                Simo (IU3QEZ), AI-assisted via Anthropic Claude Code.
//   2026-12-13 - Each band is swept from low to high power: the 10 W to
//                90 W drive steps first, then Max Power after a second Go.
//                The run moves only the base gain while the tune power stays
//                at Max Power, carries the drive found at one step over to
//                the next, limits the power at each step, and calculates
//                the base gain and the adjust cells when the band is done.
//                A band that is not finished keeps its source values.
//                Thetis, and this run before, keyed the full power first.
//                This replaces the order in the 2026-12-08 and 2026-12-09
//                entries. Simo (IU3QEZ), AI-assisted via Anthropic Claude
//                Code.
//   2026-12-13 - The run logs its start, each reading with its meter
//                samples, each written band and the reason of a stop. The
//                run stops when the forward power disappears: during a
//                key-down, or between two readings without less drive. The
//                meter's resting value counts as no power. On the bench a
//                dropout at 80 W on 60 m read 0.0 W and the drive was
//                raised by 3 dB. Simo (IU3QEZ), AI-assisted via Anthropic
//                Claude Code.
//   2026-12-25 - A stop inside the key-down stays a stop; the working gains
//                are written again before each key-down; a held remote
//                transmit has its own stop reason and never raises the drive;
//                SWR comes from the powers as measured. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-26 - The over-power stop gives its limit in watts. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// =================================================================

// --- From console.cs ---
//=================================================================
// console.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems 
// Copyright (C) 2010-2020  Doug Wigley
// Credit is given to Sizenko Alexander of Style-7 (http://www.styleseven.com/) for the Digital-7 font.
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Modifications to support the Behringer Midi controllers
// by Chris Codella, W2PA, May 2017.  Indicated by //-W2PA comment lines. 
// Modifications for using the new database import function.  W2PA, 29 May 2017
// Support QSK, possible with Protocol-2 firmware v1.7 (Orion-MkI and Orion-MkII), and later.  W2PA, 5 April 2019 
// Modfied heavily - Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
// ApacheLabs G2E support added throughout Thetis in various files, all changes marked  //N1GP G2E added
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
//
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Final modifictions by MW0LGE Richard Samphire - 19th April 2026
// Nothing further added by him after this date, and his repo is now in archive https://github.com/ramdor/Thetis
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////

// Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12

#include "core/PaGainCalibrationRun.h"
#include "core/LogCategories.h"

#include <QScopeGuard>
#include <QTimer>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

// From Thetis console.cs:10281-10282 [v2.10.3.15]
//   float[] band_freqs = { 1.85f, 3.75f, 5.3715f, 7.15f, 10.125f, 14.175f, 18.1f, 21.300f, 24.9f, 28.4f, 50.4f };
//   Band[] bands = { Band.B160M, Band.B80M, ... Band.B6M }; //MW0LGE_22b
// The bands are Band160m..Band6m in this order, so the index is the Band.
constexpr double kBandFreqsMhz[] = {1.85, 3.75, 5.3715, 7.15, 10.125, 14.175,
                                    18.1, 21.300, 24.9, 28.4, 50.4};

// From Thetis console.cs:10332 [v2.10.3.15]
//   if (Math.Abs(watts - target) > 2)
// The 2 W tolerance; below 40 W Max Power the run uses 5 % instead.
// //MW0LGE_22b  [original inline comment from console.cs:10336, on the
// gain read that follows the tolerance test]
constexpr double kToleranceWatts = 2.0;
constexpr double kToleranceFraction = 0.05;

// From Thetis console.cs:10339-10346 [v2.10.3.15]
//   if (g + diff_dBm < 38.8)
//   {
//       if (++error_count > 6)
//           goto error;
//       float newG = (float)Math.Max(38.8, g - 2.0);
//       SetupForm.SetBypassGain(bands[i], g);
//   }
// Thetis computes the clamped newG and then writes g, so the gain never
// reaches the floor. This run writes the clamped value.
constexpr float kMinBaseGainDb = 38.8f;

// From Thetis console.cs:10285-10292 [v2.10.3.15]
//   //MW0LGE_22b
//   for (int n = (int)Band.B160M; n <= (int)Band.B6M; n++)
//   {
//       Band b = (Band)n;
//       int ndx = n - (int)Band.B160M;
//
//       if (run[ndx]) SetupForm.SetBypassGain(b, 49.0f);
//   }
// Here 49.0 dB sets the drive of the first step, which is 10 W, not Max
// Power. The tune power is at Max Power, so the gain is higher by the ratio
// of the two powers (59.0 dB for 100 W).
constexpr double kStartGainDb = 49.0;

// From Thetis console.cs:10334-10335 [v2.10.3.15]: diff_dBm is rounded to
// 3 decimals.
constexpr double kDiffDbmScale = 1000.0;

// The run's own over-power stop: forward power above Max Power by 10 %.
constexpr double kOverPowerFactor = 1.1;
// Below full power a step is limited to its own power plus this part of Max
// Power: 50 W at the 10 W step of a 100 W band.
constexpr double kStepOverPowerFraction = 0.4;

// Thetis writes g + diff_dBm (console.cs:10348 [v2.10.3.15]): the full
// difference, as if the output moved 1 dB per dB of drive. A PA that moves
// more overshoots: an Anvelina on 10 m read 20 W at 49.0 dB, then 170 W
// after the full -6.99 dB step (1.33 dB per dB); on 12 m it moved 1.74 dB
// per dB (27.1 W, then 123.2 W after a step divided by 1.5). This run divides each
// step by the output's slope in dB per dB of drive, measured between the last
// two readings and held to kMinSlope .. kMaxSlope. Before a slope is known an
// upward step assumes kFirstUpSlope and a downward step 1.0 (as Thetis; less
// drive cannot over-power). An upward step never assumes less than
// kMinUpSlope: meter noise can make the slope look flat, and dividing by it
// would overshoot.
constexpr double kFirstUpSlope = 2.5;
constexpr double kMinSlope = 0.5;
constexpr double kMinUpSlope = 1.0;
constexpr double kMaxSlope = 3.0;
// The largest drive increase between two readings.
constexpr double kMaxUpStepDb = 3.0;
// A slope is not measured across a smaller gain change, or from a reading
// below kMinSlopeWatts, where the meter is too coarse.
constexpr double kMinSlopeSpanDb = 0.2;
constexpr double kMinSlopeWatts = 1.0;

// The output must follow the drive: when the drive is kFlatDriveDb above the
// drive of the strongest reading and the output is not kFlatRatio times that
// reading (0.1 dB), the PA is saturated or the meter is stuck. Below half of
// Max Power it is taken for the meter, and the run stops.
constexpr double kFlatDriveDb = 1.0;
constexpr double kFlatRatio = 1.023;
constexpr double kSaturationFraction = 0.5;

// Forward power at or below this is no power: with no output the bench
// Anvelina's meter rests at 0.01 to 0.02 W.
constexpr double kMeterRestWatts = 0.05;
// A sample below this part of the strongest one of the same key-down, or a
// reading below this part of the least the last reading and the gain change
// allow (kMaxSlope dB less per dB less drive), is lost power and not a low
// reading: the radio, its supply or the link failed. The run stops; more
// drive would come out at full strength when the power returns.
constexpr double kPowerLostFraction = 0.5;
// Not judged from a strongest sample or a last reading below this.
constexpr double kPowerLostMinWatts = 1.0;

// The drive-step adjust range: PaGainByBandPage's spin boxes, which
// RadioModel's paValueRangeRefusal also applies (-10 .. 10 dB).
constexpr double kMinAdjustDb = -10.0;
constexpr double kMaxAdjustDb = 10.0;

// The open-antenna and low-power values of SwrProtectionController's
// PollPAPWR port: forward above 10 W with forward minus reflected below
// 1 W is an open antenna; forward and reflected both at or below 2 W
// read as SWR 1.
constexpr double kOpenAntennaFwdMin = 10.0;
constexpr double kOpenAntennaDeltaMax = 1.0;
constexpr double kLowPowerFloor = 2.0;

constexpr int kStepWattsStride = 10;  // drive steps 10, 20, ... 90 W

int stepWatts(int step)
{
    return (step + 1) * kStepWattsStride;
}

QString wattsText(double w)
{
    return QString::number(w, 'f', 1) + QStringLiteral(" W");
}

} // namespace

PaGainCalibrationRun::PaGainCalibrationRun(PaGainCalibrationHost* host, QObject* parent)
    : QObject(parent)
    , m_host(host)
{
}

PaGainCalibrationRun::~PaGainCalibrationRun()
{
    // A run torn down mid-way unkeys and puts the radio back. Nobody is left
    // to answer the keep question, so the source profile becomes active.
    if (!isActive() || m_host == nullptr) {
        return;
    }
    m_stopping = true;
    cutKeying(QStringLiteral("PA gain calibration stopped."));
    undoBand();
    if (m_state != State::AskKeep) {
        m_host->restoreRadioState();
    }
    m_host->endCopy(m_anyWritten ? PaGainCalibrationHost::CopyOutcome::Revert
                                 : PaGainCalibrationHost::CopyOutcome::Delete);
}

double PaGainCalibrationRun::bandFrequencyHz(Band band)
{
    const int idx = static_cast<int>(band);
    constexpr int count = int(sizeof(kBandFreqsMhz) / sizeof(kBandFreqsMhz[0]));
    if (idx < 0 || idx >= count) {
        return 0.0;
    }
    return kBandFreqsMhz[idx] * 1.0e6;
}

double PaGainCalibrationRun::wattsToDbm(double watts)
{
    return 10.0 * std::log10(watts * 1000.0);
}

double PaGainCalibrationRun::swrFrom(double forwardWatts, double reflectedWatts)
{
    if (forwardWatts <= kLowPowerFloor && reflectedWatts <= kLowPowerFloor) {
        return 1.0;
    }
    if (forwardWatts <= 0.0) {
        return 1.0;
    }
    const double rho = std::sqrt(std::max(0.0, reflectedWatts) / forwardWatts);
    if (rho >= 1.0) {
        return 99.0;
    }
    return (1.0 + rho) / (1.0 - rho);
}

double PaGainCalibrationRun::tolerance(double targetWatts)
{
    return std::min(kToleranceWatts, kToleranceFraction * targetWatts);
}

double PaGainCalibrationRun::powerLimit(double target, double maxPower)
{
    return std::min(kOverPowerFactor * maxPower, target + kStepOverPowerFraction * maxPower);
}

int PaGainCalibrationRun::targetWatts() const
{
    return m_target < m_targets.size() ? m_targets[m_target] : 0;
}

bool PaGainCalibrationRun::atFullPower() const
{
    return m_target >= m_targets.size() - 1;
}

bool PaGainCalibrationRun::isActive() const
{
    return m_state != State::Idle && m_state != State::Done;
}

Band PaGainCalibrationRun::currentBand() const
{
    if (m_index < 0 || m_index >= m_results.size()) {
        return Band::Band20m;
    }
    return m_results[m_index].band;
}

PaGainCalibrationRun::BandResult& PaGainCalibrationRun::current()
{
    return m_results[m_index];
}

void PaGainCalibrationRun::setState(State s)
{
    m_state = s;
    emit changed();
}

QString PaGainCalibrationRun::start(const QVector<Band>& bands)
{
    if (m_host == nullptr) {
        return QStringLiteral("No radio is connected.");
    }
    if (isActive()) {
        return QStringLiteral("PA gain calibration is already running.");
    }
    if (bands.isEmpty()) {
        return QStringLiteral("Tick at least one band to calibrate.");
    }
    for (Band b : bands) {
        if (bandFrequencyHz(b) <= 0.0) {
            return QStringLiteral("Only the 160 m to 6 m bands can be calibrated.");
        }
    }
    if (!m_host->radioLive()) {
        return QStringLiteral("Connect to the radio before calibrating PA gain.");
    }
    const QString refusal = m_host->prepare();
    if (!refusal.isEmpty()) {
        return refusal;
    }

    m_results.clear();
    for (Band b : bands) {
        BandResult r;
        r.band = b;
        r.gainBefore = m_host->baseGain(b);
        r.gainAfter = r.gainBefore;
        m_results.append(r);
    }
    ++m_generation;
    m_index = 0;
    m_anyWritten = false;
    m_message.clear();
    QStringList names;
    for (Band b : bands) {
        names.append(bandLabel(b));
    }
    qCInfo(lcDsp).noquote() << "PA gain calibration: start," << names.join(QStringLiteral(", "))
                            << "- SWR limit" << m_host->swrLimit();
    enterBand();
    return {};
}

void PaGainCalibrationRun::enterBand()
{
    m_bandStarted = false;
    m_outsideTolerance = false;
    m_headroom = false;
    m_targets.clear();
    m_stepGain.clear();
    m_target = 0;
    m_readings = 0;
    m_silentRaises = 0;
    m_bandSawPower = false;
    m_lastWatts = 0.0;
    m_lastGain = 0.0;
    m_slope = 0.0;
    m_peakWatts = 0.0;
    m_peakGain = 0.0;
    m_liveForward = 0.0;
    m_liveSwr = 1.0;

    const int full =
        std::max(1, int(std::lround(m_host->maxPowerWatts(currentBand()))));
    for (int step = 0; step < kDriveSteps && stepWatts(step) < full; ++step) {
        m_targets.append(stepWatts(step));
    }
    m_targets.append(full);
    setState(atFullPower() ? State::AwaitFull : State::AwaitSteps);
}

void PaGainCalibrationRun::beginBand()
{
    const Band band = currentBand();
    for (int step = 0; step < kDriveSteps; ++step) {
        m_sourceAdjust[size_t(step)] = m_host->adjust(band, step);
        // The cells stay at 0 until the band is finished: at a Max Power
        // between two steps (75 W) they would change the drive.
        m_host->setAdjust(band, step, 0.0f);
    }
    m_host->setBaseGain(band, float(kStartGainDb + wattsToDbm(m_targets.last())
                                    - wattsToDbm(m_targets.first())));
    m_host->saveCopy();
    m_bandStarted = true;
}

void PaGainCalibrationRun::go()
{
    if (m_state != State::AwaitSteps && m_state != State::AwaitFull) {
        return;
    }
    if (!m_bandStarted) {
        beginBand();
    }
    keyReading();
}

void PaGainCalibrationRun::skip()
{
    if (m_state != State::AwaitSteps && m_state != State::AwaitFull) {
        return;
    }
    undoBand();
    current().status = BandStatus::Skipped;
    qCInfo(lcDsp).noquote() << "PA gain calibration:" << bandLabel(currentBand()) << "skipped";
    m_message.clear();
    advanceBand();
}

void PaGainCalibrationRun::stop()
{
    stopFor(QStringLiteral("Stopped by the operator."));
}

void PaGainCalibrationRun::stopFor(const QString& reason)
{
    switch (m_state) {
        case State::AwaitSteps:
        case State::StepsKeying:
        case State::AwaitFull:
        case State::FullKeying:
            stopWith(reason);
            break;
        default:
            break;
    }
}

void PaGainCalibrationRun::answerKeep(bool keep)
{
    if (m_state != State::AskKeep) {
        return;
    }
    m_host->endCopy(keep ? PaGainCalibrationHost::CopyOutcome::Keep
                         : PaGainCalibrationHost::CopyOutcome::Revert);
    setState(State::Done);
    emit finished();
}

void PaGainCalibrationRun::keyReading()
{
    m_message.clear();
    if (!m_host->radioLive()) {
        stopWith(QStringLiteral("Stopped: radio disconnected."));
        return;
    }
    if (!m_host->copyIsActive()) {
        stopWith(QStringLiteral(
            "Stopped: the calibration profile is no longer the active PA profile."));
        return;
    }
    const Band band = currentBand();
    const auto refuse = [this, band](const QString& refusal) {
        m_message = refusal;
        qCInfo(lcDsp).noquote() << "PA gain calibration:" << bandLabel(band)
                                << "TUNE refused:" << refusal;
        setState(atFullPower() ? State::AwaitFull : State::AwaitSteps);
    };
    // Asked before the slice moves: a slice is never retuned while the radio
    // is on the air or another device holds transmit.
    const quint64 asked = m_generation;
    const QString blocked = m_host->keyRefusal();
    if (asked != m_generation || !isActive()) {
        return;   // the question itself ended the run
    }
    if (!blocked.isEmpty()) {
        refuse(blocked);
        return;
    }
    // Before every key-down: the operator or a remote window may have moved
    // the transmit slice since the last one.
    if (!m_host->selectBand(band)) {
        stopWith(QStringLiteral(
            "Stopped: the transmit slice could not be set to USB on the calibration frequency."));
        return;
    }
    m_host->setTunePower(band, m_targets.last());
    // The profile copy can be edited while the run waits: the radio must key
    // at the gain this run worked out.
    m_host->saveCopy();
    if (asked != m_generation || !isActive()) {
        return;   // one of these ended the run
    }
    const QString refusal = m_host->keyTune();
    if (asked != m_generation || !isActive()) {
        // Stopped inside the key-down, and already put back: only a TUNE that
        // keyed all the same is left to end.
        if (m_host->keyOn()) {
            m_host->cutTune(m_message);
        }
        return;
    }
    if (!refusal.isEmpty()) {
        refuse(refusal);
        return;
    }
    m_keyed = true;
    m_polls = 0;
    m_samples = 0;
    m_sawPower = false;
    m_everPower = false;
    m_prevWatts = 0.0;
    m_liveForward = 0.0;
    m_liveSwr = 1.0;
    m_keyPeakWatts = 0.0;
    m_sampleLog.clear();
    const quint64 generation = ++m_generation;
    setState(atFullPower() ? State::FullKeying : State::StepsKeying);
    QTimer::singleShot(m_timings.pollMs, this, [this, generation]() { poll(generation); });
}

void PaGainCalibrationRun::poll(quint64 generation)
{
    if (generation != m_generation || !m_keyed) {
        return;
    }
    if (!m_host->radioLive()) {
        stopWith(QStringLiteral("Stopped: radio disconnected."));
        return;
    }
    // Another active profile means another gain: unkey at once.
    if (!m_host->copyIsActive()) {
        stopWith(QStringLiteral(
            "Stopped: the calibration profile is no longer the active PA profile."));
        return;
    }
    // Before any reading: with the RF held, no power is not a PA that needs
    // more drive.
    if (m_host->remoteHeld()) {
        stopWith(QStringLiteral(
            "Stopped: the connection to the device running the calibration dropped out."));
        return;
    }
    // TUNE was turned off by someone else, or a protection dropped it. Never
    // keyed again without a new Go.
    if (!m_host->keyOn()) {
        stopWith(QStringLiteral("Stopped: TUNE ended before the reading was finished."));
        return;
    }
    ++m_polls;

    if (m_host->highSwr() || m_host->protectFactor() < 1.0) {
        stopWith(QStringLiteral("Stopped: SWR protection tripped."));
        return;
    }

    const quint64 sample = m_host->telemetrySample();
    if (m_samples == 0 || sample != m_lastSample) {
        ++m_samples;
        m_lastSample = sample;
        const double fwd = m_host->forwardWatts();
        const double rev = m_host->reflectedWatts();
        m_liveForward = fwd;
        m_liveSwr = swrFrom(m_host->measuredForwardWatts(), m_host->measuredReflectedWatts());
        m_sampleLog.append(QStringLiteral("%1/%2@%3%4")
                               .arg(fwd, 0, 'f', 2)
                               .arg(rev, 0, 'f', 2)
                               .arg(m_polls * m_timings.pollMs)
                               .arg(m_host->paReadingsText()));

        const double maxPower = m_host->maxPowerWatts(currentBand());
        const double overPower = kOverPowerFactor * maxPower;
        if (fwd > overPower) {
            stopWith(QStringLiteral("Stopped: forward power %1 is above the %2 limit.")
                         .arg(wattsText(fwd), wattsText(overPower)));
            return;
        }
        const double stepLimit = powerLimit(targetWatts(), maxPower);
        if (fwd > stepLimit) {
            stopWith(QStringLiteral("Stopped: forward power %1 is above the %2 limit of the %3 W step.")
                         .arg(wattsText(fwd), wattsText(stepLimit))
                         .arg(targetWatts()));
            return;
        }
        if (fwd > kOpenAntennaFwdMin && (fwd - rev) < kOpenAntennaDeltaMax) {
            stopWith(QStringLiteral("Stopped: open antenna (forward %1, reflected %2).")
                         .arg(wattsText(fwd), wattsText(rev)));
            return;
        }
        const double limit = m_host->swrLimit();
        if (fwd > 0.0 && m_liveSwr > limit) {
            stopWith(QStringLiteral("Stopped: SWR %1 is above the SWR limit %2.")
                         .arg(QString::number(m_liveSwr, 'f', 2),
                              QString::number(limit, 'f', 2)));
            return;
        }

        if (m_keyPeakWatts >= kPowerLostMinWatts && fwd < kPowerLostFraction * m_keyPeakWatts) {
            stopWith(QStringLiteral("Stopped: forward power dropped from %1 to %2 while keyed.")
                         .arg(wattsText(m_keyPeakWatts), wattsText(fwd)));
            return;
        }
        m_keyPeakWatts = std::max(m_keyPeakWatts, fwd);

        if (fwd <= kMeterRestWatts) {
            m_sawPower = false;
        } else {
            m_everPower = true;
            if (m_sawPower
                && std::abs(fwd - m_prevWatts)
                    <= std::max(m_timings.agreement * std::max(fwd, m_prevWatts),
                                m_timings.agreementWatts)) {
                accept(fwd);
                return;
            }
            m_sawPower = true;
            m_prevWatts = fwd;
        }
        emit changed();
    }

    const int maxPolls = std::max(1, m_timings.capMs / std::max(1, m_timings.pollMs));
    if (m_polls >= maxPolls) {
        if (m_everPower) {
            stopWith(QStringLiteral("Stopped: the reading did not settle."));
        } else {
            noForwardPower();
        }
        return;
    }
    QTimer::singleShot(m_timings.pollMs, this, [this, generation]() { poll(generation); });
}

void PaGainCalibrationRun::endKeying()
{
    ++m_generation;
    if (m_keyed) {
        m_host->unkeyTune();
        m_keyed = false;
    }
}

void PaGainCalibrationRun::cutKeying(const QString& reason)
{
    ++m_generation;
    if (m_keyed) {
        m_keyed = false;
        m_host->cutTune(reason);
    }
}

void PaGainCalibrationRun::accept(double watts)
{
    endKeying();
    m_liveForward = watts;
    m_bandSawPower = true;
    ++m_readings;

    const float gain = m_host->baseGain(currentBand());
    const double lastWatts = m_lastWatts;
    // A higher gain is less drive.
    const double lessDriveDb = std::max(0.0, double(gain) - m_lastGain);
    const double least = lastWatts * std::pow(10.0, -kMaxSlope * lessDriveDb / 10.0);
    updateSlope(watts, gain);
    const double target = targetWatts();
    const bool within = std::abs(watts - target) <= tolerance(target);
    qCInfo(lcDsp).noquote() << "PA gain calibration:" << readingText()
                            << "read" << wattsText(watts) << (within ? "(within tolerance)" : "")
                            << "slope" << QString::number(m_slope, 'f', 2)
                            << samplesText();
    if (lastWatts >= kPowerLostMinWatts && watts < kPowerLostFraction * least) {
        stopWith(QStringLiteral("Stopped: forward power dropped from %1 to %2 between two readings.")
                     .arg(wattsText(lastWatts), wattsText(watts)));
        return;
    }
    if (watts > kFlatRatio * m_peakWatts) {
        m_peakWatts = watts;
        m_peakGain = gain;
    } else if (watts < target && !within && gain <= m_peakGain - kFlatDriveDb) {
        if (watts < kSaturationFraction * m_host->maxPowerWatts(currentBand())) {
            stopWith(QStringLiteral("Stopped: forward power stays at %1 while the drive rises. "
                                    "Check the power meter.")
                         .arg(wattsText(watts)));
            return;
        }
        m_headroom = true;
        finishBand(watts);
        return;
    }
    if (!within && m_readings < kMaxReadings) {
        if (!aimAt(target, watts)) {
            // Full drive gives less than this step: the steps above it
            // cannot be reached either.
            m_headroom = true;
            finishBand(watts);
            return;
        }
        emit changed();
        scheduleAfterPause(&PaGainCalibrationRun::keyReading);
        return;
    }
    if (!within) {
        m_outsideTolerance = true;
    }
    if (atFullPower()) {
        finishBand(watts);
        return;
    }

    // The next step starts from the drive this one ended at.
    m_stepGain.append(gain);
    ++m_target;
    m_readings = 0;
    aimAt(targetWatts(), watts);
    if (atFullPower()) {
        setState(State::AwaitFull);
        return;
    }
    emit changed();
    scheduleAfterPause(&PaGainCalibrationRun::keyReading);
}

void PaGainCalibrationRun::noForwardPower()
{
    const Band band = currentBand();
    // One sample can be older than the key-down, so zero counts only when
    // the meter updated while keyed.
    if (m_bandSawPower || m_samples < 2 || m_silentRaises >= kMaxSilentRaises
        || m_host->driveAtFullScale(band, m_targets.last())) {
        stopWith(QStringLiteral("Stopped: no forward power after keying."));
        return;
    }
    endKeying();
    ++m_silentRaises;
    qCInfo(lcDsp).noquote() << "PA gain calibration:" << readingText()
                            << "no forward power, drive raised" << samplesText();
    m_host->setBaseGain(band, std::max(float(m_host->baseGain(band) - kMaxUpStepDb),
                                       kMinBaseGainDb));
    m_host->saveCopy();
    emit changed();
    scheduleAfterPause(&PaGainCalibrationRun::keyReading);
}

void PaGainCalibrationRun::scheduleAfterPause(void (PaGainCalibrationRun::*next)())
{
    const quint64 generation = m_generation;
    QTimer::singleShot(m_timings.pauseMs, this, [this, generation, next]() {
        if (generation == m_generation && isActive()) {
            (this->*next)();
        }
    });
}

void PaGainCalibrationRun::updateSlope(double watts, double gain)
{
    // A lower gain is more drive.
    const double spanDb = m_lastGain - gain;
    if (m_lastWatts >= kMinSlopeWatts && watts >= kMinSlopeWatts
        && std::abs(spanDb) >= kMinSlopeSpanDb) {
        m_slope = std::clamp((wattsToDbm(watts) - wattsToDbm(m_lastWatts)) / spanDb,
                             kMinSlope, kMaxSlope);
    }
    m_lastWatts = watts;
    m_lastGain = gain;
}

bool PaGainCalibrationRun::aimAt(double target, double watts)
{
    const Band band = currentBand();
    // From Thetis console.cs:10334-10335 [v2.10.3.15]
    //   // convert to dBm
    //   float diff_dBm = (float)Math.Round((WattsTodBm(watts) - WattsTodBm((double)target)), 3);
    const double diffDbm =
        std::round((wattsToDbm(watts) - wattsToDbm(target)) * kDiffDbmScale) / kDiffDbmScale;
    const float g = m_host->baseGain(band);
    const bool upward = watts < target;
    double slope = m_slope;
    if (slope <= 0.0) {
        slope = upward ? kFirstUpSlope : 1.0;
    } else if (upward) {
        slope = std::max(slope, kMinUpSlope);
    }
    const double change = std::max(diffDbm / slope, -kMaxUpStepDb);
    const float newG = std::max(float(g + change), kMinBaseGainDb);

    // The drive is already at full scale, or the gain at its floor: a lower
    // gain cannot raise the output.
    if (upward && (m_host->driveAtFullScale(band, m_targets.last()) || newG >= g)) {
        return false;
    }
    m_host->setBaseGain(band, newG);
    m_host->saveCopy();
    return true;
}

void PaGainCalibrationRun::finishBand(double watts)
{
    // The gain at the last reading becomes the base gain. A step was read
    // with the tune power at Max Power; commanding the step's own power asks
    // for that much less drive by itself, so the gain that gives the same
    // drive there is lower by the ratio of the two powers. Effective gain is
    // base gain minus the step's adjust (PaProfile::getGainForBand). Steps
    // at or above Max Power keep 0: they run on the base gain.
    const Band band = currentBand();
    const float base = m_host->baseGain(band);
    for (int step = 0; step < m_stepGain.size(); ++step) {
        const double ratioDb = wattsToDbm(m_targets.last()) - wattsToDbm(m_targets[step]);
        const double needed = double(base) - (double(m_stepGain[step]) - ratioDb);
        const double adjust = std::clamp(needed, kMinAdjustDb, kMaxAdjustDb);
        if (adjust != needed) {
            m_outsideTolerance = true;
        }
        m_host->setAdjust(band, step, float(adjust));
    }
    m_host->saveCopy();
    m_bandStarted = false;
    m_anyWritten = true;

    BandResult& r = current();
    r.fullDriveWatts = watts;
    r.gainAfter = base;
    r.status = m_headroom ? BandStatus::HeadroomReached
        : m_outsideTolerance ? BandStatus::OutsideTolerance
                             : BandStatus::Complete;
    QStringList cells;
    for (int step = 0; step < kDriveSteps; ++step) {
        cells.append(QString::number(m_host->adjust(band, step), 'f', 1));
    }
    qCInfo(lcDsp).noquote() << "PA gain calibration:" << bandLabel(band) << "written, base gain"
                            << QString::number(base, 'f', 1) << "dB, adjusts"
                            << cells.join(QLatin1Char(' '))
                            << (m_headroom ? "- headroom reached" : "")
                            << (m_outsideTolerance ? "- outside tolerance" : "");
    advanceBand();
}

void PaGainCalibrationRun::advanceBand()
{
    ++m_index;
    if (m_index >= m_results.size()) {
        finishRun();
        return;
    }
    enterBand();
}

void PaGainCalibrationRun::finishRun()
{
    ++m_generation;
    m_host->restoreRadioState();
    m_host->endCopy(m_anyWritten ? PaGainCalibrationHost::CopyOutcome::Keep
                                 : PaGainCalibrationHost::CopyOutcome::Delete);
    m_index = m_results.size() - 1;
    setState(State::Done);
    emit finished();
}

void PaGainCalibrationRun::undoBand()
{
    if (!m_bandStarted) {
        return;
    }
    const Band band = currentBand();
    m_host->setBaseGain(band, current().gainBefore);
    for (int step = 0; step < kDriveSteps; ++step) {
        m_host->setAdjust(band, step, m_sourceAdjust[size_t(step)]);
    }
    m_host->saveCopy();
    m_bandStarted = false;
}

QString PaGainCalibrationRun::readingText() const
{
    const Band band = currentBand();
    return QStringLiteral("%1, target %2 W, gain %3 dB, drive %4,")
        .arg(bandLabel(band))
        .arg(targetWatts())
        .arg(m_host->baseGain(band), 0, 'f', 2)
        .arg(m_targets.isEmpty() ? 0 : m_host->driveByte(band, m_targets.last()));
}

QString PaGainCalibrationRun::samplesText() const
{
    return QStringLiteral("[fwd/rev W@ms PA V A: %1]").arg(m_sampleLog.join(QStringLiteral(", ")));
}

void PaGainCalibrationRun::stopWith(const QString& reason)
{
    // The cut below reaches every listener of a transmit stop, this run
    // among them.
    if (m_stopping) {
        return;
    }
    m_stopping = true;
    const auto stopped = qScopeGuard([this]() { m_stopping = false; });
    // Read before unkeying: the gain goes back to the source value below.
    qCWarning(lcDsp).noquote() << "PA gain calibration:" << readingText() << reason
                               << (m_keyed ? "Keyed," : "Not keyed,")
                               << "meter" << wattsText(m_host->forwardWatts()) << "forward,"
                               << wattsText(m_host->reflectedWatts()) << "reflected, protect factor"
                               << m_host->protectFactor() << "high SWR" << m_host->highSwr()
                               << samplesText();
    cutKeying(reason);
    undoBand();
    m_message = reason;
    if (m_index >= 0 && m_index < m_results.size()) {
        BandResult& r = current();
        r.status = BandStatus::Stopped;
        r.stopReason = reason;
        r.gainAfter = m_host->baseGain(r.band);
        for (int i = m_index + 1; i < m_results.size(); ++i) {
            m_results[i].status = BandStatus::NotReached;
        }
    }
    m_host->restoreRadioState();
    if (!m_anyWritten) {
        m_host->endCopy(PaGainCalibrationHost::CopyOutcome::Delete);
        setState(State::Done);
        emit finished();
        return;
    }
    setState(State::AskKeep);
}

} // namespace NereusSDR
