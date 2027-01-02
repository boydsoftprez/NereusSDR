#pragma once

// no-port-check: original NereusSDR desktop slice control.
// Modification history (NereusSDR):
//   2026-12-31 - NORA V2, PACE V1 and MONDRIAN: USB on the same frequency.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-17 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "gui/RadeModeHints.h"
#include "models/BandDefaults.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include <QPointer>

namespace NereusSDR {

// The window owns one temporary return point per slice. Manual tuning,
// mode selection or losing control retires it. Never store it in a profile.
class RadeAnalogMonitor final : public QObject {
public:
    using QObject::QObject;

    bool monitoring(SliceModel* slice) const { return m_saved.contains(slice); }

    QString label(SliceModel* slice) const
    {
        if (!monitoring(slice)) {
            return tr("Monitor %1 in analog").arg(slice ? digitalVoiceModemName(slice->dspMode())
                                                        : QStringLiteral("RADE"));
        }
        const State saved = m_saved.value(slice);
        return tr("Return to %1 at %2 MHz").arg(SliceModel::modeName(saved.mode),
                                               QString::number(saved.hz / 1e6, 'f', 6));
    }

    QString toggle(SliceModel* target)
    {
        QPointer<SliceModel> slice(target);
        auto* radio = slice ? qobject_cast<RadioModel*>(slice->parent()) : nullptr;
        if (!radio || slice->isReadOnlyListener()) { return tr("Select a slice you control."); }
        if (radio->isTransmitting()) { return tr("Wait until the radio is receiving."); }
        if (slice->locked()) { return tr("Unlock the slice first."); }
        const bool back = monitoring(slice);
        const DSPMode before = slice->dspMode();
        const double dial = slice->frequency();
        const State digital = back ? m_saved.value(slice)
            : State{before, dial, slice->filterLow(), slice->filterHigh(), slice->radeReceivePolicy()};
        if (!isDigitalVoiceDspMode(digital.mode)) { return tr("Select a digital voice mode first."); }
        if (isRade2DspMode(digital.mode) && !radio->radeV2Enabled()) {
            return tr("This Core does not offer RADE2.");
        }
        if (const QString missing = digitalVoiceUnavailableReason(radio, digital.mode); !missing.isEmpty()) {
            return missing;
        }

        // freedv.org/operating-convention-for-radev2/ and freedv-gui
        // src/ongui.cpp:2017-2034 [@810f8ae]. Keep explicit LSB contacts
        // lower. Restore the saved dial instead of calculating it again.
        constexpr double kAnalogBoundaryHz = 10'000'000.0;
        constexpr double kSidebandShiftHz = 3'000.0;
        const Band band = BandDefaults::bandGridBandFromFrequency(digital.hz);
        const DSPMode detected = SliceModel::modeFromName(slice->radeDetectedMode());
        const DSPMode receive = digital.policy && isRadeDspMode(detected) ? detected : digital.mode;
        // The other modes use USB on every band, so their analog calls do too.
        const bool lower = isRadeLowerDspMode(receive)
            || (isRadeDspMode(receive) && digital.hz < kAnalogBoundaryHz && band != Band::Band60m);
        const DSPMode mode = back ? digital.mode : (lower ? DSPMode::LSB : DSPMode::USB);
        const double hz = digital.hz + (!back && lower && isRadeUpperDspMode(receive)
            ? kSidebandShiftHz : 0.0);
        if (hz != dial) {
            if (BandDefaults::bandGridBandFromFrequency(hz) != band) {
                return tr("The analog shift would cross a band boundary.");
            }
            const QString refusal = radio->retuneRefusalFor(slice, hz);
            if (!refusal.isEmpty()) { return refusal; }
            m_returning = back ? target : nullptr;
            slice->setFrequency(hz);
            m_returning.clear();
            if (!slice || slice->frequency() != hz) {
                if (slice && slice->dspMode() == before && !radio->isTransmitting()
                    && !slice->isReadOnlyListener()) {
                    slice->setFrequency(dial);
                }
                return tr("The dial could not reach the requested frequency.");
            }
        }
        if (slice->dspMode() != before || radio->isTransmitting()
            || slice->isReadOnlyListener() || slice->locked()) {
            return tr("The slice changed during tuning. Check its mode and dial.");
        }
        slice->setDspMode(mode);
        if (!slice || slice->dspMode() != mode || slice->frequency() != hz) {
            return tr("The slice changed during tuning. Check its mode and dial.");
        }
        if (back) {
            if (slice->filterLow() != digital.low || slice->filterHigh() != digital.high) {
                slice->setFilter(digital.low, digital.high);
            }
            if (slice && digital.policy && radio->radeAutoAvailable() && slice->dspMode() == mode
                && !radio->isTransmitting() && !slice->isReadOnlyListener() && !slice->locked()) {
                slice->setRadeReceivePolicy(digital.policy);
            }
        } else {
            m_saved.insert(target, digital);
            auto* watch = new QObject(this);
            const auto cancel = [this, target, watch] {
                m_saved.remove(target);
                disconnect(target, nullptr, watch, nullptr);
                watch->deleteLater();
            };
            connect(slice, &QObject::destroyed, watch, cancel);
            connect(slice, &SliceModel::frequencyChanged, watch, [this, target, hz, cancel](double value) {
                if (value != hz && m_returning != target) { cancel(); }
            });
            connect(slice, &SliceModel::dspModeChanged, watch, [mode, cancel](DSPMode value) {
                if (value != mode) { cancel(); }
            });
            connect(slice, &SliceModel::readOnlyListenerChanged, watch, [cancel](bool held) {
                if (held) { cancel(); }
            });
        }
        return {};
    }

private:
    struct State { DSPMode mode{}; double hz{}; int low{}; int high{}; int policy{}; };
    QHash<SliceModel*, State> m_saved;
    QPointer<SliceModel> m_returning;
};

} // namespace NereusSDR
