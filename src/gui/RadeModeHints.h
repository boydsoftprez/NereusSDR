#pragma once

// no-port-check: NereusSDR-original guidance for the desktop mode pickers.
// Modification history (NereusSDR):
//   2026-12-17 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "models/SliceModel.h"
#include "models/RadioModel.h"
#include <QPointer>
#include "gui/QtCocoaAccessibleTableCache.h"

#include <QComboBox>

namespace NereusSDR {

// freedv/freedv-gui USER_MANUAL.md:314 [@810f8ae]. USB is the starting
// point on every band. Match LSB explicitly for existing contacts.
inline QString radeModeHint(DSPMode mode)
{
    const QString sideband = isRadeUpperDspMode(mode)
        ? QStringLiteral("USB is recommended on all bands.")
        : QStringLiteral("Use LSB when the other operator uses LSB.");
    return isRade2DspMode(mode) ? QStringLiteral("Experimental RADE v2 speech mode. ") + sideband
                                : sideband;
}

// Only the picker labels change. The compact VFO, saved modes and CAT keep their keys.
inline QString radePickerLabel(DSPMode mode)
{
    const QString version = isRade2DspMode(mode) ? QStringLiteral("RADE V2") : QStringLiteral("RADE V1");
    return version + (isRadeUpperDspMode(mode) ? QStringLiteral(" (USB)") : QStringLiteral(" (LSB)"));
}

inline QString selectedModeKey(const QComboBox* combo)
{
    return combo->currentData().isValid() ? combo->currentData().toString() : combo->currentText();
}

inline int modePickerIndex(const QComboBox* combo, const QString& key)
{
    const int row = combo->findData(key);
    return row >= 0 ? row : combo->findText(key);
}

// This key is strictly a picker action. It never goes to DSPMode, CAT or the radio.
inline const QString kRadeAutoKey = QStringLiteral("RADE-AUTO");

// Receive policy zero follows TX. Each subsequent group of three encodes
// Auto, USB and LSB for the selected receive version (Auto, V1 or V2).
struct RadeReceiveChoice {
    int version{};
    int sideband{};

    int policy() const { return 1 + 3 * version + sideband; }

    static RadeReceiveChoice from(const SliceModel* slice)
    {
        const int policy = slice->radeReceivePolicy();
        if (policy >= 1 && policy <= 9) {
            return {(policy - 1) / 3, (policy - 1) % 3};
        }
        return {isRade2DspMode(slice->dspMode()) ? 2 : 1,
                isRadeUpperDspMode(slice->dspMode()) ? 1 : 2};
    }
};

inline bool radeAutoActive(const SliceModel* slice)
{
    return slice && isRadeDspMode(slice->dspMode()) && slice->radeReceivePolicy() > 0;
}

inline QString radeCompactName(DSPMode mode)
{
    return (isRade2DspMode(mode) ? QStringLiteral("V2 ") : QStringLiteral("V1 "))
        + (isRadeUpperDspMode(mode) ? QStringLiteral("USB") : QStringLiteral("LSB"));
}

inline QString radeReceiveStatus(const SliceModel* slice)
{
    const QString key = slice->radeDetectedMode();
    const DSPMode mode = SliceModel::modeFromName(key);
    if (!isRadeDspMode(mode) || SliceModel::modeName(mode) != key) {
        return QObject::tr("Searching");
    }
    return QObject::tr("RX %1").arg(radeCompactName(mode));
}

inline bool canChangeRade(const RadioModel* model, const SliceModel* slice)
{
    return model && slice && !slice->locked() && !slice->isReadOnlyListener()
        && !model->isTransmitting() && (model->ownsLocalDsp() || model->isConnected());
}

inline void selectRadeAuto(RadioModel* model, SliceModel* target)
{
    if (!canChangeRade(model, target) || !model->radeAutoAvailable()) {
        return;
    }
    QPointer<SliceModel> slice(target);
    if (!isRadeDspMode(slice->dspMode())) {
        slice->setDspMode(DSPMode::RADE2_U);
    }
    if (slice && isRadeDspMode(slice->dspMode()) && canChangeRade(model, slice)) {
        slice->setRadeReceivePolicy(RadeReceiveChoice{}.policy());
    }
}

// Selecting even the same manual TX mode exits a separate receive policy.
inline void selectManualMode(SliceModel* slice, DSPMode mode)
{
    if (radeAutoActive(slice) && slice->dspMode() == mode) {
        slice->setRadeReceivePolicy(0);
    } else {
        slice->setDspMode(mode);
    }
}

// Group USB choices first. Keep LSB accessible without a menu bar.
// Call under a signal blocker on capability changes.
inline void refreshRadeChoices(QComboBox* combo, bool enableV2, bool enableAuto)
{
    for (DSPMode mode : {DSPMode::RADE_U, DSPMode::RADE_L, DSPMode::RADE2_U, DSPMode::RADE2_L}) {
        const QString key = SliceModel::modeName(mode);
        const int row = combo->findData(key);
        if (isRade2DspMode(mode) && !enableV2) {
            if (row >= 0) {
                resetItemsBeforeRowChange(combo);
                combo->removeItem(row);
            }
        } else if (row < 0) {
            const int position = mode == DSPMode::RADE2_U
                ? combo->findData(SliceModel::modeName(DSPMode::RADE_L)) : combo->count();
            resetItemsBeforeRowChange(combo);
            combo->insertItem(position, radePickerLabel(mode), key);
            combo->setItemData(position, radeModeHint(mode), Qt::ToolTipRole);
        }
    }
    const int row = combo->findData(kRadeAutoKey);
    if (enableAuto && row < 0) {
        const int position = combo->findData(SliceModel::modeName(DSPMode::RADE_U));
        resetItemsBeforeRowChange(combo);
        combo->insertItem(position, QObject::tr("RADE Auto"), kRadeAutoKey);
        combo->setItemData(position, QObject::tr("Search both versions and sidebands on receive. "
                                               "Choose transmit separately in the RADE panel."), Qt::ToolTipRole);
    } else if (!enableAuto && row >= 0) {
        resetItemsBeforeRowChange(combo);
        combo->removeItem(row);
    }
}

} // namespace NereusSDR
