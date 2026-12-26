// =================================================================
// src/core/PaGainCalibrationRun.h  (NereusSDR)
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
//   2026-12-13 - The run logs its readings and the reason of a stop, and
//                stops when the forward power disappears. Simo (IU3QEZ),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25 - Every stop while keyed cuts the RF at once (cutTune); the
//                host is asked before each key-down (keyRefusal) and the run
//                stops when its TUNE has ended (keyOn). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25 - remoteHeld, and SWR from measuredForwardWatts and
//                measuredReflectedWatts. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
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

#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <array>

#include "core/NereusCoreExport.h"
#include "core/PaProfile.h"
#include "models/Band.h"

namespace NereusSDR {

// The radio a PA gain calibration runs on. The Core's service implements it
// on RadioModel; tests implement it with a fake PA. Every method is called
// on the main thread.
class PaGainCalibrationHost {
public:
    virtual ~PaGainCalibrationHost() = default;

    virtual bool radioLive() const = 0;

    // Saves the radio state, creates the profile copy and makes it active,
    // and sets the drive source, XIT and PureSignal for the run. Returns an
    // empty string when ready, or the reason it is not.
    virtual QString prepare() = 0;
    // Puts back what prepare() and the band moves changed, except the
    // active profile.
    virtual void restoreRadioState() = 0;
    // How the profile copy ends.
    enum class CopyOutcome { Keep, Revert, Delete };
    virtual void endCopy(CopyOutcome outcome) = 0;

    // Moves the TX slice to `band`'s calibration frequency in USB while
    // unkeyed. False when the slice is not there afterwards (gone, locked,
    // or no longer the transmit slice).
    virtual bool selectBand(Band band) = 0;
    // Sets the band's tune power to `watts` as the power TUNE uses, and
    // lifts the Tune limit in use when it is lower.
    virtual void setTunePower(Band band, int watts) = 0;
    // Why TUNE cannot key now (the radio is on the air, another device holds
    // transmit, a safety block), or empty. Asked before every key-down and
    // before the slice moves, so a refused key changes nothing.
    virtual QString keyRefusal() = 0;
    // Keys TUNE. Returns an empty string when keyed, or the refusal reason.
    virtual QString keyTune() = 0;
    // True while the TUNE keyTune() keyed is still on.
    virtual bool keyOn() const = 0;
    // True when the RF has been held silent since keyTune(), even briefly,
    // because the link of the remote device that keyed dropped out. The meter
    // then says nothing about the PA.
    virtual bool remoteHeld() const { return false; }
    // The end of a good reading: TUNE off, as the TUNE button.
    virtual void unkeyTune() = 0;
    // A stop: the RF is cut at once, without waiting for the transmit
    // buffers to empty, and TUNE goes off. `reason` is for the operator.
    virtual void cutTune(const QString& reason) = 0;

    // Meter: forward and reflected watts of the latest PA telemetry, and a
    // counter that changes on every telemetry update.
    virtual double forwardWatts() const = 0;
    virtual double reflectedWatts() const = 0;
    virtual quint64 telemetrySample() const = 0;
    // The same two powers as measured, before the operator's watt meter
    // corrections: what SWR protection judges SWR from.
    virtual double measuredForwardWatts() const { return forwardWatts(); }
    virtual double measuredReflectedWatts() const { return reflectedWatts(); }
    // SWR protection state and the configured SWR limit.
    virtual double protectFactor() const = 0;
    virtual bool highSwr() const = 0;
    virtual double swrLimit() const = 0;

    // The profile copy.
    virtual bool copyIsActive() const = 0;
    virtual float baseGain(Band band) const = 0;
    virtual void setBaseGain(Band band, float gainDb) = 0;
    virtual float adjust(Band band, int step) const = 0;
    virtual void setAdjust(Band band, int step, float gainDb) = 0;
    virtual void saveCopy() = 0;
    virtual double maxPowerWatts(Band band) const = 0;
    // True when the drive for `watts` on `band` is already at full scale,
    // so a lower gain cannot raise the output.
    virtual bool driveAtFullScale(Band band, int watts) const = 0;

    // For the log: the drive byte (0 .. 255) sent for `watts` on `band`, and
    // the PA volts and amps of the latest telemetry (empty when unknown).
    virtual int driveByte(Band band, int watts) const = 0;
    virtual QString paReadingsText() const = 0;
};

// Calibrates PA gain band by band, from low to high power: the 10 W to 90 W
// drive steps below the band's Max Power, then Max Power. Every reading is
// one TUNE key-down, repeated with a corrected drive until it is within
// tolerance. The tune power stays at Max Power and only the copy's base gain
// moves, so the drive starts low and rises. When the last reading is in, the
// base gain and the drive-step adjusts are calculated from the gain each
// step needed. The operator answers Go, Skip or Stop before the drive steps
// and before full power.
class NEREUS_CORE_EXPORT PaGainCalibrationRun : public QObject {
    Q_OBJECT
public:
    enum class State {
        Idle,          // never started
        AwaitSteps,    // waiting for Go at a band's drive-step prompt
        StepsKeying,   // drive-step readings in progress
        AwaitFull,     // waiting for Go at a band's full-power prompt
        FullKeying,    // full-power readings in progress
        AskKeep,       // stopped; waiting for the keep-or-revert answer
        Done,          // finished; results are final
    };

    enum class BandStatus {
        Pending,
        Complete,
        OutsideTolerance,  // written, but a step ran out of readings
        HeadroomReached,   // written, but full drive could not reach the power
        Skipped,
        Stopped,
        NotReached,
    };

    struct BandResult {
        Band band = Band::Band20m;
        BandStatus status = BandStatus::Pending;
        float gainBefore = 0.0f;
        float gainAfter = 0.0f;
        double fullDriveWatts = 0.0;  // 0 when not measured
        QString stopReason;
    };

    struct Timings {
        int pollMs = 100;      // meter poll while keyed
        int capMs = 1500;      // longest key-down for one reading
        int pauseMs = 1500;    // unkeyed pause between readings
        double agreement = 0.02;  // two distinct samples within 2 %
        double agreementWatts = 0.1;  // or within 0.1 W, for small readings
    };

    // Drive-step watts, one per adjust cell.
    static constexpr int kDriveSteps = PaProfile::kDriveSteps;
    // At most this many readings per step. Thetis has no limit (it stops
    // only after 6 tries at the gain floor, console.cs:10341 [v2.10.3.15]).
    static constexpr int kMaxReadings = 8;
    // The first carrier can be too small for the meter. With no forward
    // power the drive rises this many times, by kMaxUpStepDb each (.cpp),
    // before the run stops.
    static constexpr int kMaxSilentRaises = 2;

    explicit PaGainCalibrationRun(PaGainCalibrationHost* host, QObject* parent = nullptr);
    ~PaGainCalibrationRun() override;

    void setTimings(const Timings& timings) { m_timings = timings; }

    // Starts a run over `bands` (in order). Keys nothing: the run waits at
    // the first band's prompt. Returns an empty string when it
    // started, or the reason it did not.
    QString start(const QVector<Band>& bands);
    // Answers to the prompts. Each does nothing in a state it does not fit.
    void go();
    void skip();
    void stop();
    // Stops as stop() does, with `reason` as the stop reason.
    void stopFor(const QString& reason);
    void answerKeep(bool keep);

    State state() const { return m_state; }
    bool isActive() const;
    Band currentBand() const;
    // The power the current step aims at.
    int targetWatts() const;
    // The highest forward power allowed while aiming at `target`.
    static double powerLimit(double target, double maxPower);
    double liveForwardWatts() const { return m_liveForward; }
    double liveSwr() const { return m_liveSwr; }
    // Readings taken so far at the current step.
    int readingCount() const { return m_readings; }
    // The latest refusal or stop reason, empty when none.
    QString message() const { return m_message; }
    const QVector<BandResult>& results() const { return m_results; }

    // Thetis's calibration frequency for `band`, in Hz; 0 for a band it
    // does not calibrate.
    static double bandFrequencyHz(Band band);
    static double wattsToDbm(double watts);
    static double swrFrom(double forwardWatts, double reflectedWatts);
    static double tolerance(double targetWatts);

signals:
    // Any change of state, prompt, live reading or result.
    void changed();
    void finished();

private:
    void enterBand();       // at the current band's first prompt
    void beginBand();       // first Go: saves the source values, sets the start gain
    void keyReading();
    void poll(quint64 generation);
    void accept(double watts);
    void noForwardPower();
    void updateSlope(double watts, double gain);
    // Moves the base gain so that the next reading aims at `target`, from a
    // reading of `watts` at the present gain. False when a lower gain cannot
    // raise the output any more.
    bool aimAt(double target, double watts);
    void finishBand(double watts);
    void advanceBand();
    void stopWith(const QString& reason);
    void cutKeying(const QString& reason);
    // A band left before it is finished gets its source base gain and
    // adjusts back (R21: bands not reached keep the source values).
    void undoBand();
    bool atFullPower() const;
    void finishRun();
    void endKeying();
    // For the log: the band, target and gain of the present reading, and the
    // meter samples of its key-down.
    QString readingText() const;
    QString samplesText() const;
    void scheduleAfterPause(void (PaGainCalibrationRun::*next)());
    void setState(State s);
    BandResult& current();

    PaGainCalibrationHost* m_host = nullptr;
    Timings m_timings;
    State m_state = State::Idle;
    quint64 m_generation = 0;

    QVector<BandResult> m_results;
    int m_index = -1;
    bool m_bandStarted = false;  // the copy holds sweep values for the band
    std::array<float, kDriveSteps> m_sourceAdjust{};  // to put back
    bool m_outsideTolerance = false;
    bool m_headroom = false;
    bool m_anyWritten = false;

    // The band's steps in watts, rising; the last one is Max Power.
    QVector<int> m_targets;
    int m_target = 0;
    // The base gain, with the tune power at Max Power, that gave each drive
    // step its power.
    QVector<float> m_stepGain;
    int m_readings = 0;
    int m_silentRaises = 0;
    bool m_bandSawPower = false;
    // The previous reading and the gain it was taken at (0 W: none yet), and
    // the slope measured between the last two in dB out per dB of drive
    // (0: not measured yet).
    double m_lastWatts = 0.0;
    double m_lastGain = 0.0;
    double m_slope = 0.0;
    // The band's strongest reading and the gain it was taken at.
    double m_peakWatts = 0.0;
    double m_peakGain = 0.0;

    bool m_keyed = false;
    bool m_stopping = false;  // in stopWith: its own cut must not stop it again
    int m_polls = 0;
    int m_samples = 0;
    quint64 m_lastSample = 0;
    bool m_sawPower = false;
    bool m_everPower = false;
    double m_prevWatts = 0.0;
    double m_keyPeakWatts = 0.0;  // the strongest sample of this key-down
    double m_liveForward = 0.0;
    double m_liveSwr = 1.0;
    QStringList m_sampleLog;  // this key-down's samples, for the log
    QString m_message;
};

} // namespace NereusSDR
