// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original geometry of the logbook's map.
#pragma once
#include "core/GreatCircle.h"
#include "core/NereusCoreExport.h"

#include <QDateTime>
#include <QPointF>
#include <QString>
#include <QVector>

#include <optional>

namespace NereusSDR::MapGeometry {

// Both maps have x to the right and y down, as a screen does.

// Beam headings: `center` is in the middle and every other point in its true
// direction, as far out as it is away (azimuthal equidistant). The far side of
// the Earth is the circle of radius 1.
NEREUS_CORE_EXPORT QPointF beam(const GeoPosition& center, const GeoPosition& point);
// The other way. Nothing for a point outside the circle.
NEREUS_CORE_EXPORT std::optional<GeoPosition> beamPosition(const GeoPosition& center, const QPointF& at);

// The world: x is the longitude and y the latitude with the sign changed.
NEREUS_CORE_EXPORT QPointF flat(const GeoPosition& point);

// The shortest way from `a` to `b` in `steps` equal parts. It is in two pieces
// where it crosses the date line, the first ending and the second starting on it.
NEREUS_CORE_EXPORT QVector<QVector<GeoPosition>> path(const GeoPosition& a, const GeoPosition& b, int steps);

// The area of a Maidenhead field, square or subsquare (2, 4 or 6 characters).
struct GridSquare {
    double west{0}, south{0}, width{0}, height{0}; // Degrees.
    GeoPosition middle() const { return {south + height / 2, west + width / 2}; }
};
NEREUS_CORE_EXPORT std::optional<GridSquare> gridSquare(const QString& grid);

// Where the sun is overhead, the equation of time included. Within 0.02
// degrees from 1950 to 2050.
NEREUS_CORE_EXPORT GeoPosition dayNight(const QDateTime& utc);
// The sine of the sun's height over the horizon: below 0 it is night.
NEREUS_CORE_EXPORT double sunHeight(const GeoPosition& sun, const GeoPosition& point);

} // namespace NereusSDR::MapGeometry
