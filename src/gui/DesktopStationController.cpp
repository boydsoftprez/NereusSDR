// no-port-check: NereusSDR-original. Task 48 desktop hosting over one borrowed local model.
#include "gui/DesktopStationController.h"

#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/PaGainCalibrationService.h"
#include "core/SliceOwnership.h"
#include "core/StepAttenuatorController.h"
#include "core/TwoToneController.h"
#include "core/safety/TransmitHolder.h"
#include "core/session/StationServer.h"
#include "models/RadioModel.h"

#include <QDir>
#include <QFileInfo>

#include <utility>

namespace NereusSDR {

DesktopStationController::DesktopStationController(RadioModel* localModel,
                                                   StationHostOptions options, QObject* parent)
    : QObject(parent), m_model(localModel), m_options(std::move(options))
{
    if (localModel) {
        connect(localModel, &QObject::destroyed, this, [this] {
            ++m_intentGeneration;
            m_model = nullptr;
            stop();
        });
    }
}

DesktopStationController::~DesktopStationController()
{
    stop();
}

bool DesktopStationController::start(bool profileOwnershipEstablished)
{
    if (m_host || m_startingHost || m_stopping || !profileOwnershipEstablished || !m_model
        || m_model->role() != RadioModel::Role::Local || !m_options.settings
        || m_options.securityDirectory.isEmpty() || !m_options.hostingDevice
        || QDir::cleanPath(QFileInfo(m_options.settings->filePath()).absolutePath())
               != QDir::cleanPath(QFileInfo(m_options.securityDirectory).absoluteFilePath())
        || m_options.remotePort <= 0 || m_options.remotePort > 65535
        || StationHost::listenerAddressFor(m_options.remoteBind).isNull()) {
        return false;
    }
    // Keep ownership on this stack while start() can emit synchronous signals.
    // A callback may delete the controller without deleting a Host whose own
    // start() is still running.
    auto host = std::make_unique<StationHost>(m_model.data(), m_options);
#ifdef NEREUS_BUILD_TESTS
    if (m_serverCreatedForTest) { host->setServerCreatedForTest(m_serverCreatedForTest); }
#endif
    const QPointer<DesktopStationController> self(this);
    m_startingHost = host.get();
    m_stopDuringStart = false;
    const bool started = host->start();
    if (!self) { return false; }
    m_startingHost = nullptr;
    if (m_stopDuringStart || !started) {
        m_stopDuringStart = false;
        host->stop();
        return false;
    }
    m_host = std::move(host);
    // A change a signed-in window or phone makes to the attenuator or the
    // preamp is on disk a short while after this Core applies it, as on
    // nereusd (DaemonApp::start()), not only when the window closes. Only
    // what this Core turned on is turned off again in stop().
    StepAttenuatorController* const stepAtt = m_model ? m_model->stepAttController() : nullptr;
    if (stepAtt && !stepAtt->debouncedSaveEnabled()) {
        stepAtt->setDebouncedSaveEnabled(true);
        m_savingStepAtt = stepAtt;
    }
    emit hostingStateChanged(enabled());
    if (!self) { return false; }
    return enabled();
}

void DesktopStationController::stop()
{
    supersedeTake();
    supersedeKeyTake();
    ++m_intentGeneration;
    m_question.reset();
    m_moxRequested = false;
    m_tuneRequested = false;
    m_panelTuneTag = 0;
    if (m_stopping) { return; }
    m_stopping = true;
    const QPointer<DesktopStationController> self(this);
    // As in start(), keep the Host alive through callbacks that may delete
    // this controller while its stop() is on the stack.
    auto host = std::move(m_host);
    // Taken now for the same reason: no member is safe to read after the
    // calls below.
    const QPointer<StepAttenuatorController> savingStepAtt(m_savingStepAtt);
    m_savingStepAtt.clear();
    StationHost* const startingHost = m_startingHost;
    if (startingHost) {
        // Latch the cancel before stopAllTx() can emit a reentrant callback.
        m_stopDuringStart = true;
    }
    if (!host && !startingHost) {
        m_stopping = false;
        return;
    }
    const QPointer<RadioModel> model(m_model);
    // This is a Core shutdown, so even a different device's on-air key must
    // end before ingress closes. Ordinary button-off below is owner-scoped.
    if (model) {
        model->stopAllTx(QStringLiteral("The Core is closing."));
    }
    // Both Host lifetimes are owned by an active stack, even if stopAllTx()
    // synchronously deleted this controller. Close ingress only after TX.
    if (startingHost) {
        startingHost->quiesce();
    }
    if (host) {
        host->stop();
    }
    // Ingress is closed, so no client change can arrive after this. Write a
    // change still waiting to be saved, then go back to how a window with no
    // Core saves.
    if (savingStepAtt) {
        savingStepAtt->flushPendingSave();
        savingStepAtt->setDebouncedSaveEnabled(false);
    }
    host.reset();
    if (self) {
        m_stopping = false;
        emit hostingStateChanged(false);
    }
}

StationServer* DesktopStationController::server() const
{
    return m_host ? m_host->server() : nullptr;
}

bool DesktopStationController::enabled() const
{
    return m_host && m_host->listenerReady();
}

DesktopStationController::RequestResult DesktopStationController::requestMox(bool on)
{
    return request(Key::Mox, on);
}

DesktopStationController::RequestResult DesktopStationController::requestTune(bool on)
{
    return request(Key::Tune, on);
}

DesktopStationController::RequestResult DesktopStationController::requestPanelTune()
{
    // MainWindow already excludes an open question. A cancelled badge
    // question can still have a take ID, but no transfer to wait for.
    if (m_keyTakeWaiting || (m_takeInFlight && !m_question)
        || !m_model || m_model->transmitModel().isTune()) {
        return {RequestState::NoChange, {}, {}};
    }
    return request(Key::PanelTune, true);
}

bool DesktopStationController::panelTunePending() const
{
    return (m_question && m_question->key == Key::PanelTune)
        || m_keyTakeWaiting == Key::PanelTune;
}

void DesktopStationController::rejectPanelTune(quint64 questionId)
{
    if (m_question && m_question->key == Key::PanelTune && m_question->questionId == questionId) {
        m_question.reset();
    }
}

void DesktopStationController::releasePanelTune()
{
    if (panelTunePending()) {
        ++m_intentGeneration; // a transfer already accepted can finish, but cannot key
        m_question.reset();
        supersedeKeyTake();
        return;
    }
    const quint64 tag = std::exchange(m_panelTuneTag, 0);
    if (!tag || !m_model || !stationHoldsTransmit()) { return; }
    const QPointer<DesktopStationController> self(this);
    const quint64 intent = m_intentGeneration;
    if (!m_panelTuneGeneration) {
        // Reentrant loss inside setTune. Cancel only the matching admission
        // or start, before it can progress to MOX. Like CatTxCoordinator::retire,
        // an idle typed off covers requestAccepted before the cycle is latched.
        MoxController* const mox = m_model->moxController();
        mox->cancelPendingAdmissionIfRequest(tag);
        if (!m_model->endTuneIfRequest(tag, mox->acceptedRequestGeneration()) && !mox->isMox()) {
            KeyerIdentity requester = KeyerIdentity::station(PttMode::Manual);
            requester.requestTag = tag;
            mox->setMox(false, requester);
        }
        return;
    }
    if (m_model->transmitModel().isTune()
        && m_model->endTuneIfRequest(tag, m_panelTuneGeneration)
        && self && self->m_intentGeneration == intent) {
        self->m_tuneRequested = false;
    }
}

DesktopStationController::RequestResult DesktopStationController::requestTwoTone(bool on)
{
    return request(Key::TwoTone, on);
}

DesktopStationController::RequestResult DesktopStationController::requestTakeTransmit()
{
    supersedeTake();
    supersedeKeyTake();
    ++m_intentGeneration;
    m_question.reset();
    if (!m_model || !enabled() || !server()) {
        return {RequestState::Refused, {}, QStringLiteral("This computer is not hosting a Core.")};
    }
    if (stationHoldsTransmit()) {
        return {RequestState::NoChange, {}, {}};
    }
    const quint64 takeId = ++m_nextTakeId;
    m_takeInFlight = takeId;
    const QPointer<DesktopStationController> self(this);
    const RequestResult result = takeAndKey(Key::Take, std::nullopt, std::nullopt);
    if (!self) { return result; }
    return settleTake(takeId, result);
}

void DesktopStationController::supersedeKeyTake()
{
    if (std::exchange(m_keyTakeWaiting, std::nullopt)) {
        emit keyTakeNotGranted(true);
    }
}

void DesktopStationController::supersedeTake()
{
    const quint64 takeId = std::exchange(m_takeInFlight, 0);
    if (takeId != 0) {
        emit takeFinished(takeId, false);
    }
}

DesktopStationController::RequestResult DesktopStationController::settleTake(
    quint64 takeId, RequestResult result)
{
    result.takeId = takeId;
    // Ended within the call: refused, or held already. A take the Core
    // grants later, or a question shown, stays in flight.
    if (m_takeInFlight == takeId
        && (result.state == RequestState::Refused
            || (result.state == RequestState::Pending && stationHoldsTransmit()))) {
        m_takeInFlight = 0;
    }
    return result;
}

DesktopStationController::RequestResult DesktopStationController::request(Key key, bool on)
{
    supersedeTake();
    supersedeKeyTake();
    ++m_intentGeneration;
    m_question.reset();
    if (!on && key == Key::TwoTone) {
        // Stopping the test needs no transmit; the button always could.
        if (m_model) { m_model->setTwoTone(false); }
        return {RequestState::NoChange, {}, {}};
    }
    if (!on) {
        bool& requested = key == Key::Mox ? m_moxRequested : m_tuneRequested;
        const bool wasRequested = requested;
        requested = false;
        if (wasRequested && m_model && stationHoldsTransmit()) {
            if (key == Key::Mox) {
                MoxController* const mox = m_model->moxController();
                if (mox && mox->isManualKey() && mox->currentKeyer().isStation()
                    && mox->currentKeyer().source != PttMode::Mic) {
                    m_model->setMoxFromButton(false);
                }
            } else if (m_model->isTune()) {
                m_model->setTune(false);
            }
        }
        return {RequestState::NoChange, {}, {}};
    }
    if (!m_model || !enabled() || !server()) {
        return {RequestState::Refused, {}, QStringLiteral("This computer is not hosting a Core.")};
    }
    return takeAndKey(key, std::nullopt, std::nullopt);
}

DesktopStationController::RequestResult DesktopStationController::confirmTake(
    const TakeQuestion& shown)
{
    if (!m_question || shown.questionId != m_question->questionId
        || shown.key != m_question->key || shown.holderEpoch != m_question->holderEpoch
        || shown.holderKeyed != m_question->holderKeyed
        || shown.holderName != m_question->holderName
        || shown.holderShortName != m_question->holderShortName) {
        return {RequestState::Refused, {}, QStringLiteral("That transmit question is no longer current.")};
    }
    // TX badge take: the answer to a take's question continues that take.
    const quint64 takeId = shown.key == Key::Take ? m_takeInFlight : 0;
    if (takeId == 0) { supersedeTake(); }
    supersedeKeyTake();
    ++m_intentGeneration;
    m_question.reset();
    if (!m_model || !enabled() || !server()) {
        if (takeId != 0) { m_takeInFlight = 0; }
        return {RequestState::Refused, {}, QStringLiteral("This computer is not hosting a Core.")};
    }
    const QPointer<DesktopStationController> self(this);
    const RequestResult result = takeAndKey(shown.key, shown.holderEpoch, shown.holderKeyed);
    if (!self || takeId == 0) { return result; }
    return settleTake(takeId, result);
}

DesktopStationController::RequestResult DesktopStationController::takeAndKey(
    Key key, std::optional<quint64> shownEpoch, std::optional<bool> shownKeyed)
{
    StationServer* const stationServer = server();
    if (!stationServer || !m_model) {
        return {RequestState::Refused, {}, QStringLiteral("This computer is not hosting a Core.")};
    }
    if (stationHoldsTransmit()) {
        keyNow(key);
        return {RequestState::Pending, {}, {}};
    }

    const QPointer<DesktopStationController> self(this);
    const QPointer<StationServer> serverRef(stationServer);
    const QPointer<RadioModel> modelRef(m_model);
    const quint64 intent = m_intentGeneration;
    if (key != Key::Take) { m_keyTakeWaiting = key; }
    // Taking transmit ends a PA gain calibration the other device runs. The
    // press then keys nothing, as any press that stops one. The take leaves
    // this computer's own run going (one started before Run Core was turned
    // on): keyNow ends that one, as it does with transmit held already.
    const PaGainCalibrationService* const calibration = m_model->paGainCalibrationServiceOrNull();
    const bool endsCalibration = calibration && calibration->holdsTuneSettings()
        && !calibration->starter().isStation();
    const TransmitHolder::TakeVerdict verdict = stationServer->takeTransmitForStation(
        shownEpoch, shownKeyed,
        [self, serverRef, modelRef, intent, key, endsCalibration](bool assigned) {
            // TX badge take: the take ends here, held or not.
            if (key == Key::Take) {
                if (!self || self->m_intentGeneration != intent || self->m_takeInFlight == 0) {
                    return;
                }
                const quint64 takeId = std::exchange(self->m_takeInFlight, 0);
                emit self->takeFinished(takeId, assigned && serverRef && modelRef
                                                    && self->server() == serverRef
                                                    && self->stationHoldsTransmit());
                return;
            }
            if (self && self->m_intentGeneration == intent) {
                self->m_keyTakeWaiting.reset();
            }
            if (!self || !serverRef || !modelRef || !assigned
                || self->m_intentGeneration != intent || self->server() != serverRef
                || self->m_model != modelRef || !self->stationHoldsTransmit()) {
                if (self && self->m_intentGeneration == intent) {
                    emit self->keyTakeNotGranted(false);
                }
                return;
            }
            if (endsCalibration) {
                emit self->keyTakeNotGranted(false);
                if (modelRef && modelRef->moxController()) {
                    modelRef->moxController()->reportStoppedCalibration();
                }
                return;
            }
            self->keyNow(key);
        });
    // runTake() may complete synchronously and keyNow() may emit callbacks
    // that stop, replace, or delete this controller before this call returns.
    if (!self || !serverRef || !modelRef || self->m_intentGeneration != intent
        || self->server() != serverRef || self->m_model != modelRef) {
        return {RequestState::Refused, {}, QStringLiteral("The transmit request changed.")};
    }
    // Only AtOnce leaves its callback still to come.
    if (verdict != TransmitHolder::TakeVerdict::AtOnce) {
        self->m_keyTakeWaiting.reset();
    }
    switch (verdict) {
    case TransmitHolder::TakeVerdict::AtOnce:
        return {RequestState::Pending, {}, {}};
    case TransmitHolder::TakeVerdict::AlreadyHeld:
        self->keyNow(key);
        return {RequestState::Pending, {}, {}};
    case TransmitHolder::TakeVerdict::Ask:
        return self->ask(key);
    case TransmitHolder::TakeVerdict::Refuse:
        return {RequestState::Refused, {}, serverRef->transmitHolder()
            ->askTake(SliceOwnership::stationDevice(), shownEpoch, shownKeyed).refusal.text};
    }
    return {RequestState::Refused, {}, {}};
}

DesktopStationController::RequestResult DesktopStationController::ask(Key key)
{
    StationServer* const stationServer = server();
    if (!stationServer) { return {RequestState::Refused, {}, {}}; }
    TransmitHolder* const holder = stationServer->transmitHolder();
    const QPointer<DesktopStationController> self(this);
    const QPointer<StationServer> serverRef(stationServer);
    const quint64 intent = m_intentGeneration;
    const std::optional<TransmitHolder::Holder> current = holder->holder();
    if (!self || !serverRef || self->m_intentGeneration != intent || !current) {
        return {RequestState::Refused, {}, {}};
    }
    TakeQuestion question;
    question.key = key;
    question.holderEpoch = holder->epoch();
    question.holderKeyed = current->keyed;
    question.holderName = current->name;
    question.holderShortName = current->shortName;
    question.questionId = ++m_nextQuestionId;
    m_question = question;
    return {RequestState::Ask, question, {}};
}

void DesktopStationController::keyNow(Key key)
{
    // TX badge take: a take alone keys nothing.
    if (key == Key::Take) { return; }
    if (!m_model || !stationHoldsTransmit()) { return; }
    const QPointer<DesktopStationController> self(this);
    const QPointer<RadioModel> model(m_model);
    const quint64 intent = m_intentGeneration;
    if (key == Key::TwoTone) {
        // TwoToneController::setActive, with the station's own keyer.
        model->setTwoTone(true);
        return;
    }
    if (key == Key::Mox) {
        model->setMoxFromButton(true);
        if (!self || !model || self->m_model != model || self->m_intentGeneration != intent) {
            return;
        }
        MoxController* const mox = model->moxController();
        self->m_moxRequested = mox && mox->isManualKey();
    } else if (key == Key::PanelTune) {
        // Keep the ordinary station identity and admission gate. The tag
        // lets RadioModel distinguish even a new TUNE without an off edge.
        if (model->transmitModel().isTune()) { return; }
        constexpr quint64 kPanelTagBase = 0x4150000000000000ULL; // "AP", separate from CAT and voice
        KeyerIdentity requester = KeyerIdentity::station(PttMode::Manual);
        const quint64 tag = kPanelTagBase + intent;
        requester.requestTag = tag;
        m_panelTuneTag = tag;
        m_panelTuneGeneration = 0;
        model->setTune(true, requester);
        if (!self || !model || self->m_model != model || self->m_panelTuneTag != tag) { return; }
        self->m_panelTuneGeneration = model->moxController()->acceptedRequestGeneration();
        const bool on = model->transmitModel().isTune();
        if (!on) { self->m_panelTuneTag = 0; }
        if (self->m_intentGeneration == intent) { self->m_tuneRequested = on; }
    } else {
        // A reentrant desktop request must not inherit a panel start's tag.
        model->setTune(true, KeyerIdentity::station(PttMode::Manual));
        if (!self || !model || self->m_model != model || self->m_intentGeneration != intent) {
            return;
        }
        self->m_tuneRequested = model->isTune();
    }
}

bool DesktopStationController::stationHoldsTransmit() const
{
    StationServer* const stationServer = server();
    return stationServer && stationServer->transmitHolder()
        ->isHeldBy(SliceOwnership::stationDevice());
}

} // namespace NereusSDR
