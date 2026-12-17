#pragma once

// no-port-check: NereusSDR-original guidance for the desktop mode pickers.
// Modification history (NereusSDR):
//   2026-12-17 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "models/SliceModel.h"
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

// Group USB choices first. Keep LSB accessible without a menu bar.
// Call under a signal blocker on capability changes.
inline void refreshRadeChoices(QComboBox* combo, bool enableV2)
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
}

} // namespace NereusSDR
