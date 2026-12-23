// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "core/logbook/SpotRanking.h"

#include <QColor>
#include <QString>

#include <functional>

namespace NereusSDR {

// Tunes to a spot and fills the form with its station, or returns why not and
// does nothing. The number is the spot's index in the SpotModel.
using GoToSpot = std::function<QString(int index)>;

// As the callsigns on the panadapter, but for a station with nothing new.
inline QColor needColour(SpotNeed need)
{
    switch (need) {
    case SpotNeed::NewCountry: return QColor(0xff, 0x4a, 0x45);
    case SpotNeed::NewOnBand: return QColor(0xff, 0x8c, 0x00);
    case SpotNeed::NewForMode: return QColor(0xff, 0xd7, 0x00);
    case SpotNeed::NotConfirmed: return QColor(0xc9, 0xb4, 0x5a);
    case SpotNeed::Worked: break;
    }
    return QColor(0x9d, 0xb4, 0xc0);
}

inline QString spotMhz(qint64 hz) { return QString::number(static_cast<double>(hz) / 1.0e6, 'f', 4); }

} // namespace NereusSDR
