#pragma once

// no-port-check: NereusSDR-original guidance for the desktop mode pickers.
// Modification history (NereusSDR):
//   2026-12-17 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "models/SliceModel.h"

#include <QComboBox>

namespace NereusSDR {

// freedv/freedv-gui USER_MANUAL.md:314 [@810f8ae]. Keep the mode names
// unchanged for saved layouts, mode selection and accessibility.
inline QString radeModeHint(DSPMode mode)
{
    const QString sideband = isRadeUpperDspMode(mode)
        ? QStringLiteral("USB is recommended on all bands.")
        : QStringLiteral("Use LSB when the other operator uses LSB.");
    return isRade2DspMode(mode) ? QStringLiteral("Experimental RADE v2 speech mode. ") + sideband
                                : sideband;
}

inline void setRadeModeHints(QComboBox* combo)
{
    for (DSPMode mode : {DSPMode::RADE_U, DSPMode::RADE_L, DSPMode::RADE2_U, DSPMode::RADE2_L}) {
        const int index = combo->findText(SliceModel::modeName(mode));
        if (index >= 0) {
            combo->setItemData(index, radeModeHint(mode), Qt::ToolTipRole);
        }
    }
}

} // namespace NereusSDR
