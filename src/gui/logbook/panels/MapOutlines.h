// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original outlines for the logbook's maps.
#pragma once

#include "core/GreatCircle.h"

#include <QColor>
#include <QPainterPath>
#include <QVector>

namespace NereusSDR {

// Land and the states of the United States (Natural Earth, public domain; see
// scripts/make-map-outlines.py), as MapGeometry places them on its two maps.
class MapOutlines {
public:
    // Read once, when a map is first drawn. For the main thread.
    static const MapOutlines& shared();

    const QPainterPath& flatLand() const { return m_flatLand; }
    const QPainterPath& flatStates() const { return m_flatStates; }
    QPainterPath beamLand(const GeoPosition& center) const;
    QPainterPath beamStates(const GeoPosition& center) const;

private:
    using Ring = QVector<GeoPosition>;
    MapOutlines();
    static QVector<Ring> read(const QString& name);

    QVector<Ring> m_land, m_states;
    QPainterPath m_flatLand, m_flatStates;
};

namespace MapColours {
// A map looks the same in every theme, as the panadapter does.
inline constexpr QColor kSea{11, 20, 28};
inline constexpr QColor kLand{38, 50, 58};
inline constexpr QColor kLine{51, 66, 76};
inline constexpr QColor kStates{58, 74, 84};
inline constexpr QColor kWords{195, 194, 202};
inline constexpr QColor kChosen{255, 255, 255};
inline constexpr QColor kHome{0, 180, 216};
inline constexpr QColor kBeam{230, 169, 74};
} // namespace MapColours

} // namespace NereusSDR
