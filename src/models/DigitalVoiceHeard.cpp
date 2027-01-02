// no-port-check: NereusSDR-original. See DigitalVoiceHeard.h.
// =================================================================
// src/models/DigitalVoiceHeard.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2027-01-01  J.J. Boyd (KG4VCF)  Created (R-DV-18, R-DV-19). AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include "models/DigitalVoiceHeard.h"

#include "models/RadioModel.h"
#include "models/RxDspWorker.h"
#include "models/SliceModel.h"

#include <QMetaObject>
#include <QTimer>

#include <utility>

namespace NereusSDR {

namespace {

const QString kOn = QStringLiteral("|on");
const QString kEnded = QStringLiteral("|ended");
const QString kNoraV1 = QStringLiteral("NORA V1");

// The upper sideband's form of each mode NereusSDR has.
constexpr DSPMode kVoiceModes[] = {DSPMode::RADE_U, DSPMode::RADE2_U, DSPMode::NORA2,
                                   DSPMode::PACE, DSPMode::MONDRIAN};

bool isLowerSideband(DSPMode mode)
{
    return mode == DSPMode::LSB || isRadeLowerDspMode(mode);
}

DSPMode radeMode(bool v2, bool upper)
{
    if (v2) {
        return upper ? DSPMode::RADE2_U : DSPMode::RADE2_L;
    }
    return upper ? DSPMode::RADE_U : DSPMode::RADE_L;
}

QString nameOf(HeardVoiceMode mode)
{
    switch (mode) {
    case HeardVoiceMode::RadeV1:   return digitalVoiceDisplayName(DSPMode::RADE_U);
    case HeardVoiceMode::RadeV2:   return digitalVoiceDisplayName(DSPMode::RADE2_U);
    case HeardVoiceMode::NoraV1:   return kNoraV1;
    case HeardVoiceMode::NoraV2:   return digitalVoiceDisplayName(DSPMode::NORA2);
    case HeardVoiceMode::Pace:     return digitalVoiceDisplayName(DSPMode::PACE);
    case HeardVoiceMode::Mondrian: return digitalVoiceDisplayName(DSPMode::MONDRIAN);
    case HeardVoiceMode::None:     break;
    }
    return {};
}

bool isRade(HeardVoiceMode mode)
{
    return mode == HeardVoiceMode::RadeV1 || mode == HeardVoiceMode::RadeV2;
}

// The slice decodes it already. RADE Auto follows both of RADE's versions.
bool receives(const SliceModel& slice, HeardVoiceMode mode)
{
    if (isRade(mode) && isRadeDspMode(slice.dspMode()) && slice.radeReceivePolicy() > 0) {
        return true;
    }
    return nameOf(mode) == digitalVoiceDisplayName(slice.dspMode());
}

}  // namespace

HeardVoice parseHeardVoice(const QString& value)
{
    for (const QString& state : {kOn, kEnded}) {
        if (value.endsWith(state)) {
            return {value.chopped(state.size()), state == kEnded};
        }
    }
    return {};
}

HeardVoiceTarget heardVoiceTarget(const QString& name, const RadioModel* radio,
                                  const SliceModel* slice)
{
    HeardVoiceTarget target;
    if (slice == nullptr) {
        return target;
    }
    if (name == kNoraV1) {
        target.reason = QStringLiteral("NereusSDR does not have NORA V1.");
        return target;
    }
    for (const DSPMode mode : kVoiceModes) {
        if (digitalVoiceDisplayName(mode) == name) {
            target.mode = mode;
        }
    }
    if (!target.mode) {
        return target;
    }
    if (isLowerSideband(slice->dspMode())) {
        if (isNeuralVoiceDspMode(*target.mode)) {
            target.reason = QStringLiteral("NereusSDR receives %1 on USB only.").arg(name);
            return target;
        }
        target.mode = radeMode(isRade2DspMode(*target.mode), false);
    }
    // From here on, what choosing the mode from the list meets.
    if (slice->isReadOnlyListener()) {
        target.reason = slice->readOnlyListenerReason();
        if (target.reason.isEmpty()) {
            target.reason = QStringLiteral("You are only listening to slice %1")
                                .arg(QString(slice->sliceLetter()));
        }
    } else if (radio != nullptr && !radio->coreOffersMode(*target.mode)) {
        target.reason = isRadeDspMode(*target.mode)
            ? QStringLiteral("This Core does not offer RADE V2.")
            : digitalVoiceNeedsCoreUpdate(*target.mode);
    } else if (slice->locked() && slice->radeReceivePolicy() > 0) {
        // The lock holds the dial. Only leaving RADE Auto waits for it.
        target.reason = QStringLiteral("Unlock this slice before changing RADE reception.");
    }
    return target;
}

// ── DigitalVoiceListener ────────────────────────────────────────────────────

DigitalVoiceListener::DigitalVoiceListener(RadioModel* radio) : m_radio(radio)
{
    connect(radio, &RadioModel::transmittingChanged, this,
            &DigitalVoiceListener::onTransmittingChanged);
}

DigitalVoiceListener::~DigitalVoiceListener() = default;

void DigitalVoiceListener::follow(SliceModel* slice)
{
    const auto startOverIt = [this, slice] { startOver(slice); };
    connect(slice, &SliceModel::frequencyChanged, this, startOverIt);
    connect(slice, &SliceModel::ritEnabledChanged, this, startOverIt);
    connect(slice, &SliceModel::ritHzChanged, this, [this, slice] {
        if (slice->ritEnabled()) {
            startOver(slice);
        }
    });
    // Into or out of RADE Auto is a change of what the slice receives.
    connect(slice, &SliceModel::radeReceivePolicyChanged, this, startOverIt);
    connect(slice, &SliceModel::dspModeChanged, this, [this, slice] {
        startOver(slice);
        refresh();
    });
    connect(slice, &SliceModel::radeSyncedChanged, this, [this, slice] {
        const auto it = m_ears.find(slice->sliceIndex());
        if (it != m_ears.end() && it->second.slice == slice) {
            refreshVersionHint(it->first);
        }
    });
}

void DigitalVoiceListener::setWorker(RxDspWorker* worker)
{
    if (m_worker && m_worker != worker) {
        QMetaObject::invokeMethod(
            m_worker.data(), [old = m_worker.data()] { old->clearVoiceDetectors(); },
            Qt::QueuedConnection);
    }
    m_worker = worker;
    for (const auto& [id, ear] : m_ears) {
        attach(id, ear);
    }
    refresh();
}

bool DigitalVoiceListener::listensTo(const SliceModel* slice) const
{
    const DSPMode mode = slice->dspMode();
    return m_worker && m_radio->showDigitalVoiceHeard()
        && (mode == DSPMode::USB || mode == DSPMode::LSB || isDigitalVoiceDspMode(mode));
}

void DigitalVoiceListener::refresh()
{
    std::map<int, SliceModel*> wanted;
    for (SliceModel* slice : m_radio->slices()) {
        if (slice != nullptr && listensTo(slice)) {
            wanted.emplace(slice->sliceIndex(), slice);
        }
    }
    QList<int> gone;
    for (const auto& [id, ear] : m_ears) {
        const auto it = wanted.find(id);
        if (it == wanted.end() || it->second != ear.slice) {
            gone.append(id);
        }
    }
    for (const auto& [id, slice] : wanted) {
        const bool upper = !isLowerSideband(slice->dspMode());
        if (gone.contains(id)) {
            remove(id);
        } else if (const auto it = m_ears.find(id); it != m_ears.end()) {
            if (it->second.upper != upper) {
                it->second.upper = upper;
                attach(id, it->second);
            }
            continue;
        }
        Ear ear;
        ear.slice = slice;
        ear.upper = upper;
        ear.detector = std::make_unique<VoiceModeDetector>(id);
        ear.forget = std::make_unique<QTimer>();
        ear.forget->setSingleShot(true);
        connect(ear.detector.get(), &VoiceModeDetector::heardChanged, this,
                [this](int sliceId, HeardVoiceMode mode) { onHeard(sliceId, mode); });
        connect(ear.forget.get(), &QTimer::timeout, slice,
                [slice] { slice->setDigitalVoiceHeard({}); });
        ear.detector->setGated(m_radio->isTransmitting());
        ear.detector->start();
        attach(id, ear);
        m_ears.emplace(id, std::move(ear));
    }
    for (const int id : std::as_const(gone)) {
        if (!wanted.contains(id)) {
            remove(id);
        }
    }
}

void DigitalVoiceListener::attach(int sliceId, const Ear& ear)
{
    if (!m_worker) {
        return;
    }
    QMetaObject::invokeMethod(
        m_worker.data(),
        [worker = m_worker.data(), sliceId, bridge = ear.detector->bridge(), upper = ear.upper] {
            worker->setVoiceDetector(sliceId, bridge, upper);
        },
        Qt::QueuedConnection);
}

void DigitalVoiceListener::remove(int sliceId)
{
    const auto node = m_ears.extract(sliceId);
    if (node.empty()) {
        return;
    }
    if (m_worker) {
        QMetaObject::invokeMethod(
            m_worker.data(),
            [worker = m_worker.data(), sliceId] { worker->setVoiceDetector(sliceId, nullptr, true); },
            Qt::QueuedConnection);
    }
    node.mapped().detector->stop();
    if (SliceModel* const slice = node.mapped().slice) {
        slice->setRadeVersionHint({});
        slice->setDigitalVoiceHeard({});
    }
}

// What was heard was on another frequency, in another mode, or before an over.
void DigitalVoiceListener::startOver(const SliceModel* slice)
{
    const auto it = m_ears.find(slice->sliceIndex());
    if (it == m_ears.end() || it->second.slice != slice) {
        return;
    }
    it->second.detector->reset();
    it->second.heard = HeardVoiceMode::None;
    it->second.forget->stop();
    it->second.slice->setRadeVersionHint({});
    // Last: what it tells may change the slices.
    it->second.slice->setDigitalVoiceHeard({});
}

void DigitalVoiceListener::onTransmittingChanged()
{
    const bool transmitting = m_radio->isTransmitting();
    QList<QPointer<SliceModel>> slices;
    for (const auto& [id, ear] : m_ears) {
        ear.detector->setGated(transmitting);
        slices.append(ear.slice);
    }
    for (const QPointer<SliceModel>& slice : std::as_const(slices)) {
        if (slice && transmitting) {
            startOver(slice);
        }
    }
}

void DigitalVoiceListener::onHeard(int sliceId, HeardVoiceMode mode)
{
    const auto it = m_ears.find(sliceId);
    if (it == m_ears.end() || !it->second.slice) {
        return;
    }
    SliceModel& slice = *it->second.slice;
    it->second.heard = mode;
    QString value;
    if (mode != HeardVoiceMode::None && !receives(slice, mode)) {
        it->second.forget->stop();
        value = nameOf(mode) + kOn;
    } else {
        // It ended, or the slice's own mode took its place.
        const HeardVoice before = parseHeardVoice(slice.digitalVoiceHeard());
        if (!before.name.isEmpty() && !before.ended) {
            value = before.name + kEnded;
            it->second.forget->start(m_endedMs);
        } else {
            value = slice.digitalVoiceHeard();
        }
    }
    refreshVersionHint(sliceId);
    slice.setDigitalVoiceHeard(value);
}

// A window from before digitalVoiceHeard shows "Try RADE V2" from this. Its
// third field is the signal to noise ratio, which the detector does not know.
void DigitalVoiceListener::refreshVersionHint(int sliceId)
{
    const Ear& ear = m_ears.at(sliceId);
    SliceModel& slice = *ear.slice;
    const DSPMode mode = slice.dspMode();
    QString hint;
    if (isRade(ear.heard) && isRadeDspMode(mode) && !receives(slice, ear.heard) && !slice.radeSynced()
        && m_radio->radeV2Enabled()) {
        const DSPMode other = radeMode(ear.heard == HeardVoiceMode::RadeV2, isRadeUpperDspMode(mode));
        hint = QStringLiteral("%1|%2|0").arg(SliceModel::modeName(other))
                   .arg(qRound64(slice.frequency()));
    }
    slice.setRadeVersionHint(hint);
}

#ifdef NEREUS_BUILD_TESTS
VoiceModeDetector* DigitalVoiceListener::detectorForTest(int sliceId) const
{
    const auto it = m_ears.find(sliceId);
    return it != m_ears.end() ? it->second.detector.get() : nullptr;
}
#endif

}  // namespace NereusSDR
