// =================================================================
// src/core/PaGainCalibrationService.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original; Thetis files are cited only for facts
// (the copy's model and name rules, the max_pwr table), no logic is ported.
//
// NereusSDR-original. See PaGainCalibrationService.h.
//
// Modification history (NereusSDR):
//   2026-12-25 - Full power is the radio's rating, not the profile's Max W,
//                 and the tune settings are free while the run only asks
//                 whether to keep its profile. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-25 - holdsTuneSettings: the Tune limit cannot be set meanwhile.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - Fixes after the feature's review. See the header.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-08 - Written by Simo (IU3QEZ), with AI-assisted transformation
//                via Anthropic Claude Code.
//   2026-12-25 - See PaGainCalibrationService.h. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/PaGainCalibrationService.h"

#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/LogCategories.h"
#include "core/MoxController.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/PureSignal.h"
#include "core/RadioStatus.h"
#include "core/safety/SwrProtectionController.h"
#include "core/safety/TxRefusal.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include <QDate>
#include <QPointer>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QTimer>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <utility>

namespace NereusSDR {

namespace {

constexpr int kHfBandCount = 11;  // Band160m .. Band6m
// The tune slider's top on every radio but the HL2 (TransmitModel::
// setTunePowerForBand clamps to 100); Thetis calibrates at most at 100 W
// too (console.cs:10283 [v2.10.3.15] max_pwr).
constexpr double kTuneSliderMaxWatts = 100.0;
// After a stop while keyed, the radio state is put back once the TX to RX
// walk and the TUNE-off settle are over: polled at this interval, for at
// most kRestoreWaitMaxMs.
constexpr int kRestorePollMs = 20;
constexpr int kRestoreWaitMaxMs = 2000;

} // namespace

// The Core's radio as PaGainCalibrationHost. Everything it changes is saved
// in prepare() and on the first visit to a band, and put back in
// restoreRadioState().
class PaGainCalibrationService::ModelHost final : public PaGainCalibrationHost {
public:
    ModelHost(RadioModel* model, const PaGainCalibrationService* service)
        : m_model(model)
        , m_service(service)
    {
        // A hold can begin and end between two meter polls.
        QObject::connect(model, &RadioModel::remoteRfHoldChanged, m_timerContext.get(),
                         [this](bool held) { m_remoteHeld = m_remoteHeld || held; });
    }
    ~ModelHost() override
    {
        if (m_restorePending) {
            applyRestore();
        }
    }

    // While true, restoreRadioState() puts the radio back at once, even
    // while it still transmits: the connection or the model is going away.
    // Setting it applies a restore that is still waiting.
    void setRestoreAtOnce(bool atOnce)
    {
        m_restoreAtOnce = atOnce;
        if (atOnce && m_restorePending) {
            applyRestore();
        }
    }

    bool radioLive() const override { return m_model->isConnected(); }

    QString prepare() override
    {
        if (m_restorePending) {
            return QStringLiteral(
                "The radio is still being put back after the last calibration. Try again.");
        }
        SliceModel* slice = m_model->txBoundSlice();
        if (slice == nullptr) {
            return QStringLiteral("There is no transmit slice to calibrate on.");
        }
        // SliceModel::setFrequency ignores a locked slice, so the run could
        // not move it to each band.
        if (slice->locked()) {
            return QStringLiteral("Unlock the transmit slice before calibrating PA gain.");
        }
        PaProfileManager* bank = m_model->paProfileManager();
        const PaProfile* source = bank ? bank->activeProfile() : nullptr;
        if (source == nullptr) {
            return QStringLiteral("There is no active PA profile to copy.");
        }

        m_sourceName = bank->activeProfileName();
        const HPSDRModel model = m_model->hardwareProfile().model;
        for (int i = 0; i < kHfBandCount; ++i) {
            const Band b = static_cast<Band>(i);
            // The radio's own power, as Thetis's fixed table does; the
            // profile's Max W is another limit, grayed while its box is
            // clear, and a low one would leave the band half calibrated. A
            // 10 W radio is held to its rating: the table is for 100 W.
            m_maxPower[size_t(i)] = PaGainCalibrationService::fullStepWatts(model, b);
        }

        // The copy: as the PA page's Copy (setup.cs:23055-23070 [v2.10.3.15]),
        // a profile tied to no model holding the active profile's values.
        m_copyName = PaGainCalibrationService::copyName(
            m_sourceName, QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")),
            bank->profileNames());
        m_work = PaProfile(m_copyName, HPSDRModel::FIRST, /*isFactoryDefault=*/false);
        m_work.copySettings(*source);
        if (!bank->saveProfile(m_copyName, m_work) || !bank->setActiveProfile(m_copyName)) {
            bank->deleteProfile(m_copyName);
            bank->setActiveProfile(m_sourceName);
            return QStringLiteral("The calibration profile could not be saved.");
        }

        m_slice = slice;
        TransmitModel& tx = m_model->transmitModel();
        m_saved = Saved{};
        m_saved.frequencyHz = slice->frequency();
        m_saved.mode = slice->dspMode();
        m_saved.xit = slice->xitEnabled();
        m_saved.tuneSource = tx.tuneDrivePowerSource();
        if (PureSignal* ps = m_model->pureSignal()) {
            m_saved.psEnabled = ps->isEnabled();
            m_saved.psAuto = ps->isAutoCalEnabled();
        }
        m_visited.clear();

        // Drive comes from the transmitting band's tune power.
        tx.setTuneDrivePowerSource(DrivePowerSource::TuneSlider);
        // XIT moves the carrier off the calibration frequency.
        slice->setXitEnabled(false);
        // A PA gain change makes the old correction wrong; PS-A off first so
        // it does not re-engage the correction.
        if (PureSignal* ps = m_model->pureSignal()) {
            if (m_saved.psAuto) {
                ps->setAutoCalEnabled(false);
            }
            if (m_saved.psEnabled) {
                ps->setEnabled(false);
            }
        }
        return {};
    }

    void restoreRadioState() override
    {
        // The run unkeys before it restores; a TUNE it did not end is ended
        // here, once.
        if (m_model->isTune() && !m_unkeyRequested) {
            m_model->setTune(false);
            m_unkeyRequested = true;
        }
        if (m_restoreAtOnce || !stillKeyed()) {
            applyRestore();
            return;
        }
        // Moving the slice while the carrier is still on would retune the
        // TX path under power, and RadioModel does not re-derive the TX
        // band from a frequency change made while transmitting.
        m_restorePending = true;
        m_restoreWaitedMs = 0;
        scheduleRestoreCheck();
    }

    void applyRestore()
    {
        m_restorePending = false;
        TransmitModel& tx = m_model->transmitModel();
        for (const auto& [index, tunePower] : m_visited) {
            tx.setTunePowerForBand(static_cast<Band>(index), tunePower);
        }
        if (m_slice) {
            // A lock set during the run would keep the slice on the
            // calibration frequency; it is set again afterwards.
            const bool locked = m_slice->locked();
            m_slice->setLocked(false);
            m_slice->setFrequency(m_saved.frequencyHz);
            m_slice->setLocked(locked);
            if (m_slice->dspMode() != m_saved.mode) {
                m_slice->setDspMode(m_saved.mode);
            }
            m_slice->setXitEnabled(m_saved.xit);
        }
        tx.setTuneDrivePowerSource(m_saved.tuneSource);
        // Transmit may be on another band by now, when another device took it:
        // the limit in use is always the transmit band's own.
        tx.setTunePowerLimit(tx.limitTunePowerForBand(m_model->driveTxBand()));
        if (PureSignal* ps = m_model->pureSignal()) {
            if (m_saved.psEnabled) {
                ps->setEnabled(true);
            }
            if (m_saved.psAuto) {
                ps->setAutoCalEnabled(true);
            }
        }
        m_visited.clear();
        if (m_onRestored) {
            m_onRestored();
        }
    }

    void endCopy(CopyOutcome outcome) override
    {
        PaProfileManager* bank = m_model->paProfileManager();
        if (bank == nullptr || outcome == CopyOutcome::Keep) {
            return;
        }
        if (!bank->setActiveProfile(m_sourceName)) {
            qCWarning(lcDsp) << "PA gain calibration: could not make" << m_sourceName
                             << "the active PA profile again";
        }
        if (outcome == CopyOutcome::Delete) {
            bank->deleteProfile(m_copyName);
        }
    }

    bool selectBand(Band band) override
    {
        if (!m_slice || m_model->txBoundSlice() != m_slice) {
            return false;
        }
        // From Thetis console.cs:10254-10255 [v2.10.3.15]: the run transmits
        // in USB; applyRestore puts the saved mode back, as console.cs:10385.
        //   DSPMode dsp_mode = _rx1_dsp_mode;			// save current wdsp mode
        //   RX1DSPMode = DSPMode.USB;					// set wdsp mode to CWL
        // Set before every key-down, as the frequency is. LSB, for one, is
        // refused on 60 m in the United States region (BandPlanGuard).
        if (m_slice->dspMode() != DSPMode::USB) {
            m_slice->setDspMode(DSPMode::USB);
        }
        // With none allowed in the region, Thetis's own: the key is then
        // refused with the region's words, and the operator skips the band.
        const double legal = PaGainCalibrationService::calibrationFrequencyHz(
            currentRegion(), band, RadioModel::extendedTransmitSetting());
        const double hz = legal > 0.0 ? legal : PaGainCalibrationRun::bandFrequencyHz(band);
        m_slice->setFrequency(hz);
        return m_slice->dspMode() == DSPMode::USB && m_slice->frequency() == hz;
    }

    void setTunePower(Band band, int watts) override
    {
        TransmitModel& tx = m_model->transmitModel();
        const int index = static_cast<int>(band);
        if (m_visited.find(index) == m_visited.end()) {
            m_visited[index] = tx.tunePowerForBand(band);
        }
        // Again before every key-down: another window may have changed it.
        tx.setTuneDrivePowerSource(DrivePowerSource::TuneSlider);
        // The limit in use only; the operator's own for the band stays.
        if (tx.tunePowerLimit() < watts) {
            tx.setTunePowerLimit(watts);
        }
        tx.setTunePowerForBand(band, watts);
    }

    QString keyRefusal() override
    {
        if (m_model->isTune()) {
            return QStringLiteral("The previous TUNE has not ended. Press Go again.");
        }
        MoxController* mox = m_model->moxController();
        if (m_model->isTransmitting() || (mox && mox->state() != MoxState::Rx)) {
            return TxRefusals::radioOnAir().text;
        }
        // Every rule a TUNE press meets: transmit inhibit, the PA trip,
        // receive only, the interlock, and who holds transmit.
        if (mox && !mox->admitKey(m_service->starter())) {
            return mox->lastAdmitTook() || mox->lastRefusal().isEmpty()
                ? TxRefusals::changingHands().text
                : mox->lastRefusal().text;
        }
        return {};
    }

    bool ownKey() const { return m_ownKey; }
    bool restorePending() const { return m_restorePending; }

    // Called when the radio is as it was before the run. A run that ended
    // under a carrier restores after its last stateChanged.
    void setOnRestored(std::function<void()> onRestored) { m_onRestored = std::move(onRestored); }
    void setTransmitStopped(bool stopped) { m_transmitStopped = stopped; }

    bool keyOn() const override
    {
        const MoxController* mox = m_model->moxController();
        return m_model->isTune() && (mox == nullptr || mox->isMox());
    }

    void cutTune(const QString& reason) override
    {
        // Stop All TX has already cut the RF when the stop came from it.
        if (!m_transmitStopped) {
            m_model->stopAllTx(reason);
        }
        m_unkeyRequested = true;
    }

    QString keyTune() override
    {
        // TUNE off completes about 100 ms after the radio is back in
        // receive (RadioModel m_tuneOffSettleMs); setTune(true) before then
        // would not start a new key-down.
        if (m_model->isTune()) {
            return QStringLiteral("The previous TUNE has not ended. Press Go again.");
        }
        // A band-plan or interlock refusal inside the MOX walk arrives as
        // MoxController::moxRefused, not tuneRefused (RadioModel::setTune).
        QString tuneReason;
        TxRefusal moxRefusal;
        const QMetaObject::Connection tuneCapture = QObject::connect(
            m_model, &RadioModel::tuneRefused, m_model,
            [&tuneReason](const QString& reason) { tuneReason = reason; });
        QMetaObject::Connection moxCapture;
        if (MoxController* mox = m_model->moxController()) {
            moxCapture = QObject::connect(
                mox, &MoxController::moxRefused, m_model,
                [&moxRefusal](const TxRefusal& refusal) { moxRefusal = refusal; });
        }
        m_unkeyRequested = false;
        m_remoteHeld = false;
        m_ownKey = true;
        const KeyerIdentity& starter = m_service->starter();
        QString remoteReason;
        if (starter.isStation()) {
            m_model->setTune(true, starter);
        } else {
            remoteReason = m_service->m_remoteKey
                ? m_service->m_remoteKey(starter)
                : QStringLiteral("The Core cannot key for this device.");
        }
        m_ownKey = false;
        QObject::disconnect(tuneCapture);
        QObject::disconnect(moxCapture);
        if (m_model->isTune()) {
            // Keying can move the transmit slice; the run's power and gain
            // are for this one only.
            if (m_model->txBoundSlice() != m_slice) {
                const QString moved = QStringLiteral(
                    "The transmit slice changed. Make it the transmit slice again.");
                cutTune(moved);
                return moved;
            }
            return {};
        }
        if (!remoteReason.isEmpty()) {
            return remoteReason;
        }
        if (!moxRefusal.isEmpty()) {
            return moxRefusal.text;
        }
        if (!tuneReason.isEmpty()) {
            return tuneReason;
        }
        return QStringLiteral("The radio did not key TUNE.");
    }

    void unkeyTune() override
    {
        if (m_model->isTune() && !m_unkeyRequested) {
            m_model->setTune(false);
            m_unkeyRequested = true;
        }
    }

    bool remoteHeld() const override { return m_remoteHeld || m_model->isRemoteRfHeld(); }

    double measuredForwardWatts() const override { return m_model->paMeasuredForwardWatts(); }
    double measuredReflectedWatts() const override { return m_model->paMeasuredReflectedWatts(); }
    double forwardWatts() const override { return m_model->radioStatus().forwardPowerWatts(); }
    double reflectedWatts() const override
    {
        return m_model->radioStatus().reflectedPowerWatts();
    }
    quint64 telemetrySample() const override { return m_model->paTelemetrySampleCount(); }
    double protectFactor() const override { return m_model->swrProt().protectFactor(); }
    bool highSwr() const override { return m_model->swrProt().highSwr(); }
    double swrLimit() const override { return m_model->swrProt().limit(); }

    bool copyIsActive() const override
    {
        const PaProfileManager* bank = m_model->paProfileManager();
        return bank != nullptr && bank->activeProfileName() == m_copyName;
    }
    float baseGain(Band band) const override { return m_work.getGainForBand(band); }
    void setBaseGain(Band band, float gainDb) override { m_work.setGainForBand(band, gainDb); }
    float adjust(Band band, int step) const override { return m_work.getAdjust(band, step); }
    void setAdjust(Band band, int step, float gainDb) override
    {
        m_work.setAdjust(band, step, gainDb);
    }
    void saveCopy() override
    {
        if (PaProfileManager* bank = m_model->paProfileManager()) {
            bank->saveProfile(m_copyName, m_work);
        }
    }
    double maxPowerWatts(Band band) const override
    {
        const int index = static_cast<int>(band);
        return (index >= 0 && index < kHfBandCount) ? m_maxPower[size_t(index)] : 0.0;
    }
    bool driveAtFullScale(Band band, int watts) const override
    {
        // TransmitModel::computeAudioVolume clamps at 1.0: past that a lower
        // gain no longer raises the drive.
        const double volume = m_model->transmitModel().computeAudioVolume(
            m_work, band, watts, m_model->hardwareProfile().model);
        return volume >= 1.0;
    }
    int driveByte(Band band, int watts) const override
    {
        // As RadioModel::pumpAudioVolume, without the SWR protect factor.
        const double volume = m_model->transmitModel().computeAudioVolume(
            m_work, band, watts, m_model->hardwareProfile().model);
        return static_cast<int>(255.0 * std::clamp(volume * 1.02, 0.0, 1.0));
    }
    QString paReadingsText() const override
    {
        const RadioModel::PaReadings readings = m_model->paReadings();
        QString text;
        if (readings.paVolts) {
            text += QStringLiteral(" %1V").arg(*readings.paVolts, 0, 'f', 1);
        }
        if (readings.paCurrentAmps) {
            text += QStringLiteral(" %1A").arg(*readings.paCurrentAmps, 0, 'f', 1);
        }
        return text;
    }

private:
    static safety::Region currentRegion()
    {
        // As RadioModel::bandPlanCheckForTxSlice, which refuses the key when
        // the setting is not a region.
        const int region = AppSettings::instance()
            .value(QStringLiteral("BandPlanRegion"),
                   QString::number(static_cast<int>(safety::Region::UnitedStates)))
            .toString().toInt();
        return static_cast<safety::Region>(std::clamp(
            region, static_cast<int>(safety::Region::Australia),
            static_cast<int>(safety::Region::Germany)));
    }

    bool stillKeyed() const { return m_model->isTransmitting() || m_model->isTune(); }

    void scheduleRestoreCheck()
    {
        QTimer::singleShot(kRestorePollMs, m_timerContext.get(), [this]() {
            if (!m_restorePending) {
                return;
            }
            m_restoreWaitedMs += kRestorePollMs;
            if (stillKeyed() && m_restoreWaitedMs < kRestoreWaitMaxMs) {
                scheduleRestoreCheck();
                return;
            }
            if (stillKeyed()) {
                // Nothing is retuned under a carrier: cut it first.
                m_model->stopAllTx(QStringLiteral("PA gain calibration stopped."));
            }
            applyRestore();
        });
    }

    struct Saved {
        double frequencyHz = 0.0;
        DSPMode mode = DSPMode::USB;
        bool xit = false;
        DrivePowerSource tuneSource = DrivePowerSource::DriveSlider;
        bool psEnabled = false;
        bool psAuto = false;
    };

    RadioModel* m_model = nullptr;
    const PaGainCalibrationService* m_service = nullptr;
    QPointer<SliceModel> m_slice;
    QString m_sourceName;
    QString m_copyName;
    PaProfile m_work{QStringLiteral("AutoCal"), HPSDRModel::FIRST, false};
    std::array<double, kHfBandCount> m_maxPower{};
    Saved m_saved;
    std::map<int, int> m_visited;    // band index to its own tune power
    bool m_ownKey = false;           // in the run's own setTune(true)
    bool m_transmitStopped = false;  // the stop comes from Stop All TX
    bool m_unkeyRequested = false;
    bool m_remoteHeld = false;       // the RF was held since the last key-down
    bool m_restoreAtOnce = false;
    bool m_restorePending = false;
    std::function<void()> m_onRestored;
    int m_restoreWaitedMs = 0;
    // Owns the restore poll timers and the hold connection: they end with the
    // host.
    std::unique_ptr<QObject> m_timerContext = std::make_unique<QObject>();
};

PaGainCalibrationService::PaGainCalibrationService(RadioModel* model, QObject* parent)
    : QObject(parent)
    , m_model(model)
    , m_modelHost(std::make_unique<ModelHost>(model, this))
{
    m_modelHost->setOnRestored([this]() { emit tuneSettingsReleased(); });
    rebuildRun();
}

PaGainCalibrationService::~PaGainCalibrationService()
{
    // The run's teardown unkeys and restores through the host, so it goes
    // first, and the model is going away, so the restore cannot wait.
    m_modelHost->setOnRestored({});
    m_modelHost->setRestoreAtOnce(true);
    m_run.reset();
}

void PaGainCalibrationService::rebuildRun()
{
    PaGainCalibrationHost* host = m_testHost
        ? m_testHost
        : static_cast<PaGainCalibrationHost*>(m_modelHost.get());
    m_run = std::make_unique<PaGainCalibrationRun>(host);
    if (m_timings.has_value()) {
        m_run->setTimings(*m_timings);
    }
    connect(m_run.get(), &PaGainCalibrationRun::changed,
            this, &PaGainCalibrationService::stateChanged);
}

void PaGainCalibrationService::setHostForTest(PaGainCalibrationHost* host)
{
    if (m_run->isActive()) {
        return;
    }
    m_testHost = host;
    rebuildRun();
}

void PaGainCalibrationService::setTimingsForTest(const PaGainCalibrationRun::Timings& timings)
{
    m_timings = timings;
    m_run->setTimings(timings);
}

double PaGainCalibrationService::defaultMaxPowerWatts(HPSDRModel model, Band band)
{
    const bool is6m = (band == Band::Band6m);
    if (model == HPSDRModel::ANAN8000D) {
        return is6m ? 75.0 : 200.0;
    }
    return is6m ? 75.0 : 100.0;
}

double PaGainCalibrationService::fullStepWatts(HPSDRModel model, Band band)
{
    return std::min({defaultMaxPowerWatts(model, band), kTuneSliderMaxWatts,
                     static_cast<double>(paMaxWattsFor(model))});
}

double PaGainCalibrationService::calibrationFrequencyHz(safety::Region region, Band band,
                                                        bool extended)
{
    // Thetis calibrates 60 m on 5.3715 MHz (console.cs:10281 [v2.10.3.15]),
    // a United States channel that most regions do not have.
    const double preferred = PaGainCalibrationRun::bandFrequencyHz(band);
    if (preferred <= 0.0) {
        return 0.0;
    }
    const safety::BandPlanGuard plan;
    // The margin keeps the carrier off a band edge.
    const auto allowed = [&](double hz, qint64 marginHz) {
        const qint64 carrier = std::llround(hz);
        return bandFromFrequency(hz) == band
            && plan.isValidTxFreq(region, carrier - marginHz, DSPMode::USB, extended)
            && plan.isValidTxFreq(region, carrier + marginHz, DSPMode::USB, extended);
    };
    if (allowed(preferred, 0)) {
        return preferred;
    }
    const auto range = hamBandRangeHz(band);
    if (!range) {
        return 0.0;
    }
    constexpr double kStepHz = 500.0;
    constexpr qint64 kEdgeMarginHz = 1000;
    for (const qint64 margin : {kEdgeMarginHz, qint64(0)}) {
        for (double away = kStepHz; away <= range->second - range->first; away += kStepHz) {
            for (const double hz : {preferred - away, preferred + away}) {
                if (hz >= range->first && hz <= range->second && allowed(hz, margin)) {
                    return hz;
                }
            }
        }
    }
    return 0.0;
}

QString PaGainCalibrationService::copyName(const QString& source, const QString& date,
                                           const QStringList& existing)
{
    // "AutoCal" first keeps clear of the reserved "Default" prefix
    // (setup.cs:23032-23053 [v2.10.3.15] validatePAProfileName).
    // A source that is itself a calibration copy drops its "AutoCal <date> "
    // prefixes and its " (n)" clash counter, so the name does not grow by
    // one prefix per run.
    static const QRegularExpression kCopyPrefix(
        QStringLiteral("^(?:AutoCal \\d{4}-\\d{2}-\\d{2} )+"));
    static const QRegularExpression kClashCounter(QStringLiteral(" \\(\\d+\\)$"));
    QString stem = source;
    if (stem.contains(kCopyPrefix)) {
        stem.remove(kCopyPrefix);
        stem.remove(kClashCounter);
    }
    const QString base = QStringLiteral("AutoCal %1 %2").arg(date, stem);
    QString name = base;
    for (int n = 2; existing.contains(name, Qt::CaseInsensitive); ++n) {
        name = QStringLiteral("%1 (%2)").arg(base).arg(n);
    }
    return name;
}

QString PaGainCalibrationService::radioRefusal(const RadioModel& model)
{
    if (model.role() == RadioModel::Role::Local && model.receiveOnlyStationPolicy()) {
        return TxRefusals::stationReceiveOnly().text;
    }
    if (model.hardwareProfile().model == HPSDRModel::HERMESLITE) {
        return QStringLiteral("PA gain calibration is not available on the Hermes Lite 2.");
    }
    const BoardCapabilities& caps = model.boardCapabilities();
    if (!caps.hasPaProfile) {
        return QStringLiteral(
            "This radio has no PA power reading, so its PA gain cannot be calibrated.");
    }
    if (!caps.allowsAutoPaCalibrate) {
        return QStringLiteral("PA gain calibration is not available on this radio.");
    }
    return {};
}

QString PaGainCalibrationService::availabilityRefusal(const RadioModel& model)
{
    // First: with no radio there is no board to judge.
    if (!model.isConnected()) {
        return QStringLiteral("Connect to the radio before calibrating PA gain.");
    }
    return radioRefusal(model);
}

QString PaGainCalibrationService::unavailableReason() const
{
    return m_testHost != nullptr ? QString() : availabilityRefusal(*m_model);
}

QString PaGainCalibrationService::start(const QVector<Band>& bands)
{
    return startFor(KeyerIdentity::station(PttMode::Manual), bands);
}

QString PaGainCalibrationService::startFor(const KeyerIdentity& starter,
                                           const QVector<Band>& bands)
{
    if (m_run->isActive()) {
        return QStringLiteral("PA gain calibration is already running.");
    }
    if (const QString refusal = unavailableReason(); !refusal.isEmpty()) {
        return refusal;
    }
    const KeyerIdentity before = std::exchange(m_starter, starter);
    QString refusal;
    if (m_testHost == nullptr && !bands.isEmpty()) {
        // Before the profile and the slice are touched: the radio is off the
        // air and transmit is this starter's to use, on its own slice.
        refusal = m_modelHost->keyRefusal();
    }
    if (refusal.isEmpty()) {
        refusal = m_run->start(bands);
    }
    if (!refusal.isEmpty()) {
        m_starter = before;
    }
    return refusal;
}

void PaGainCalibrationService::go()
{
    m_run->go();
}

void PaGainCalibrationService::skip()
{
    m_run->skip();
}

void PaGainCalibrationService::stop()
{
    m_run->stop();
}

void PaGainCalibrationService::answerKeep(bool keep)
{
    m_run->answerKeep(keep);
}

void PaGainCalibrationService::transmitStopped(const QString& reason)
{
    m_modelHost->setTransmitStopped(true);
    m_run->stopFor(reason.isEmpty() ? QStringLiteral("Stopped: transmit was stopped.") : reason);
    m_modelHost->setTransmitStopped(false);
}

void PaGainCalibrationService::stopFor(const QString& reason)
{
    m_run->stopFor(reason);
}

void PaGainCalibrationService::abandon(const QString& reason)
{
    m_run->stopFor(reason);
    if (m_run->state() == PaGainCalibrationRun::State::AskKeep) {
        m_run->answerKeep(false);
    }
}

bool PaGainCalibrationService::holdsTuneSettings() const
{
    // The run put the tune settings back before it asks whether to keep the
    // calibration profile, and the question can wait for hours.
    return (m_run->isActive() && m_run->state() != PaGainCalibrationRun::State::AskKeep)
        || m_modelHost->restorePending();
}

bool PaGainCalibrationService::interceptKey()
{
    if (m_modelHost->ownKey()) {
        return false;
    }
    if (m_modelHost->restorePending()) {
        return true;
    }
    if (!m_run->isActive() || m_run->state() == PaGainCalibrationRun::State::AskKeep) {
        return false;
    }
    m_run->stopFor(QStringLiteral("Stopped: another transmit key was pressed."));
    return true;
}

void PaGainCalibrationService::radioDisconnected()
{
    // The connection is going away: restore now, and answer Revert while
    // the PA profile bank still has its radio (teardownConnection clears
    // it next, and setActiveProfile then fails).
    m_modelHost->setRestoreAtOnce(true);
    abandon(QStringLiteral("Stopped: radio disconnected."));
    m_modelHost->setRestoreAtOnce(false);
}

} // namespace NereusSDR
