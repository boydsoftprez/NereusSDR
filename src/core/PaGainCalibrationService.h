// =================================================================
// src/core/PaGainCalibrationService.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original; Thetis files are cited only for facts
// (the copy's model and name rules, the max_pwr table), no logic is ported.
//
// NereusSDR-original. Runs a PaGainCalibrationRun on the Core's radio:
// keying through RadioModel's TUNE, the TX slice, the per-band tune power,
// the PA profile copy, PureSignal and the PA meter. Thetis facts it uses
// are cited where they appear.
//
// Modification history (NereusSDR):
//   2026-12-08 - Written by Simo (IU3QEZ), with AI-assisted transformation
//                via Anthropic Claude Code.
//   2026-12-25 - Stops cut the RF at once; a key press from any source ends
//                the run (interceptKey); a transmit stop ends it
//                (transmitStopped); the calibration frequency follows the
//                region's band plan; Max Power is held to the radio's
//                rating; a remote device can start and answer a run
//                (startFor), which ends when that device is gone (abandon).
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - The operator's Tune limits are never written: only the limit
//                in use is lifted, and the transmit band's own is put back. A
//                locked slice goes back to its frequency. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/HpsdrModel.h"
#include "core/MoxController.h"
#include "core/PaGainCalibrationRun.h"
#include "core/safety/BandPlanGuard.h"
#include "models/Band.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>
#include <memory>
#include <optional>

namespace NereusSDR {

class RadioModel;

class PaGainCalibrationService : public QObject {
    Q_OBJECT
public:
    explicit PaGainCalibrationService(RadioModel* model, QObject* parent = nullptr);
    ~PaGainCalibrationService() override;

    // Empty when `model`'s radio and Core can run a calibration now,
    // otherwise the reason it cannot.
    static QString availabilityRefusal(const RadioModel& model);
    // Empty when `model`'s radio (its Core's, in a remote window) is one the
    // calibration covers, otherwise the reason it is not: the Hermes Lite 2,
    // the ANAN-G2E, a board with no PA or forward power reading, and a Core
    // that only receives. The connection is not checked.
    static QString radioRefusal(const RadioModel& model);

    // availabilityRefusal for this service's own radio.
    QString unavailableReason() const;

    // Starts a run over `bands`. Empty when it started, otherwise the
    // reason it did not.
    QString start(const QVector<Band>& bands);
    // The same for `starter`, a remote device's session or the Core's own
    // window: every key is that one's, by the Core's rules for who
    // transmits.
    QString startFor(const KeyerIdentity& starter, const QVector<Band>& bands);
    const KeyerIdentity& starter() const { return m_starter; }
    // True when `who` started the run: its Go, Skip and keep are answered.
    bool startedBy(const KeyerIdentity& who) const
    {
        return m_starter.deviceId == who.deviceId && m_starter.session == who.session;
    }
    bool isActive() const { return m_run->isActive(); }
    // True while the run holds the tune power and Tune limit of the bands it
    // visited: until they are put back, which can be after the run ended. Not
    // while it only waits to hear whether to keep the calibration profile.
    bool holdsTuneSettings() const;
    // Keys TUNE for a remote device: empty when keyed, else the reason.
    // StationServer installs it (RemoteKeying::tuneForCalibration).
    using RemoteKeyFn = std::function<QString(const KeyerIdentity& keyer)>;
    void setRemoteKey(RemoteKeyFn key) { m_remoteKey = std::move(key); }
    void go();
    void skip();
    void stop();
    void answerKeep(bool keep);
    // The radio is going away: stop the run, put the radio back and, when
    // the run was waiting for keep or revert, revert, all while the
    // connection still exists.
    void radioDisconnected();
    // Stop All TX ran (the STOP button, a protection, the watchdog): the run
    // ends with it, at a prompt too, so nothing keys again by itself.
    void transmitStopped(const QString& reason);
    // Stops with `reason`, keeping the question about the finished bands for
    // the one who started the run.
    void stopFor(const QString& reason);
    // The one who started the run is gone: stop, and answer that question
    // with the previous profile. The calibration profile stays in the list.
    void abandon(const QString& reason);
    // MoxController's key intercept: an admitted key press of another source
    // is about to act. True when it was used up ending the run (or while the
    // radio is still being put back after one); false for the run's own key.
    bool interceptKey();

    const PaGainCalibrationRun& run() const { return *m_run; }

    // Full power for a band, whatever Max W the profile holds.
    // Thetis console.cs:10283 [v2.10.3.15] uses
    // max_pwr = { 100 x 8, 75, 75, 75 }; NereusSDR keeps the PA page's
    // values: 75 W on 6 m only, 200 W HF on the ANAN-8000D. The run caps
    // every band at 100 W, the tune slider's top, as Thetis's table does.
    static double defaultMaxPowerWatts(HPSDRModel model, Band band);
    // The band's last step: the value above, held to 100 W and to the
    // radio's rating. What the run aims at, and what the page says.
    static double fullStepWatts(HPSDRModel model, Band band);
    // Where `band` is calibrated in USB: Thetis's frequency when the region
    // allows transmitting there, else the nearest one it allows that the
    // radio still counts as `band`. 0 when the region has none.
    static double calibrationFrequencyHz(safety::Region region, Band band, bool extended);
    // The copy's name for `source` on `date` (yyyy-MM-dd), made unique
    // against `existing` with " (2)", " (3)", ...
    static QString copyName(const QString& source, const QString& date,
                            const QStringList& existing);

    // Tests: run on `host` in place of the radio (nullptr puts the radio
    // back), and with short timings. Take effect while nothing runs.
    void setHostForTest(PaGainCalibrationHost* host);
    void setTimingsForTest(const PaGainCalibrationRun::Timings& timings);

signals:
    void stateChanged();
    // The run has put the Tune settings back.
    void tuneSettingsReleased();

private:
    class ModelHost;

    void rebuildRun();
    KeyerIdentity m_starter = KeyerIdentity::station(PttMode::Manual);
    RemoteKeyFn m_remoteKey;

    RadioModel* m_model = nullptr;
    std::unique_ptr<ModelHost> m_modelHost;
    PaGainCalibrationHost* m_testHost = nullptr;
    std::unique_ptr<PaGainCalibrationRun> m_run;
    std::optional<PaGainCalibrationRun::Timings> m_timings;
};

} // namespace NereusSDR
