// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original geometry of the logbook's map.
#include "MapGeometry.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace NereusSDR::MapGeometry {
namespace {

constexpr double kRad = std::numbers::pi / 180.0;

struct Vector {
    double x, y, z;
};
Vector vectorOf(const GeoPosition& at)
{
    const double lat = at.latitudeDeg * kRad;
    const double lon = at.longitudeDeg * kRad;
    return {std::cos(lat) * std::cos(lon), std::cos(lat) * std::sin(lon), std::sin(lat)};
}
double dot(const Vector& a, const Vector& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector sum(const Vector& a, double ka, const Vector& b, double kb)
{
    return {a.x * ka + b.x * kb, a.y * ka + b.y * kb, a.z * ka + b.z * kb};
}
GeoPosition positionOf(const Vector& v)
{
    return {std::atan2(v.z, std::hypot(v.x, v.y)) / kRad, std::atan2(v.y, v.x) / kRad};
}
double angleBetween(const Vector& a, const Vector& b)
{
    const Vector cross{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    return std::atan2(std::sqrt(dot(cross, cross)), dot(a, b));
}
double wrapped(double longitude) { return std::remainder(longitude, 360.0); }

} // namespace

QPointF beam(const GeoPosition& center, const GeoPosition& point)
{
    const double lat1 = center.latitudeDeg * kRad;
    const double lat2 = point.latitudeDeg * kRad;
    const double dLon = (point.longitudeDeg - center.longitudeDeg) * kRad;
    // East and north of the center, as in GreatCircle::initialBearingDeg.
    const double east = std::sin(dLon) * std::cos(lat2);
    const double north = std::cos(lat1) * std::sin(lat2) - std::sin(lat1) * std::cos(lat2) * std::cos(dLon);
    const double across = std::hypot(east, north);
    const double along = std::sin(lat1) * std::sin(lat2) + std::cos(lat1) * std::cos(lat2) * std::cos(dLon);
    const double distance = std::atan2(across, along) / std::numbers::pi;
    // The far side has no direction. North is as good as any.
    if (across < 1e-12) { return {0, along > 0 ? 0.0 : -1.0}; }
    return {east / across * distance, -north / across * distance};
}

std::optional<GeoPosition> beamPosition(const GeoPosition& center, const QPointF& at)
{
    const double radius = std::hypot(at.x(), at.y());
    if (radius > 1.0) { return std::nullopt; }
    if (radius == 0.0) { return center; }
    const double distance = radius * std::numbers::pi;
    const double lat = center.latitudeDeg * kRad;
    const double north = -at.y() / radius;
    const double east = at.x() / radius;
    const double up = std::sin(lat) * std::cos(distance) + std::cos(lat) * std::sin(distance) * north;
    const double dLon = std::atan2(east * std::sin(distance) * std::cos(lat), std::cos(distance) - std::sin(lat) * up);
    return GeoPosition{std::asin(std::clamp(up, -1.0, 1.0)) / kRad, wrapped(center.longitudeDeg + dLon / kRad)};
}

QPointF flat(const GeoPosition& point) { return {point.longitudeDeg, -point.latitudeDeg}; }

QVector<QVector<GeoPosition>> path(const GeoPosition& a, const GeoPosition& b, int steps)
{
    steps = std::max(steps, 1);
    const Vector from = vectorOf(a);
    const Vector to = vectorOf(b);
    const double whole = angleBetween(from, to);
    // At a right angle to `from`, toward `to`. Any will do for the far side.
    Vector side = sum(to, 1, from, -dot(from, to));
    double length = std::sqrt(dot(side, side));
    if (length < 1e-9) {
        side = std::abs(from.z) < 0.9 ? Vector{-from.y, from.x, 0} : Vector{0, -from.z, from.y};
        length = std::sqrt(dot(side, side));
    }
    side = sum(side, 1 / length, side, 0);

    QVector<QVector<GeoPosition>> out{QVector<GeoPosition>{a}};
    for (int i = 1; i <= steps; ++i) {
        const double part = whole * i / steps;
        const GeoPosition last = out.last().last();
        const GeoPosition next = i == steps ? b : positionOf(sum(from, std::cos(part), side, std::sin(part)));
        const double jump = next.longitudeDeg - last.longitudeDeg;
        if (std::abs(jump) > 180.0) {
            const double edge = last.longitudeDeg < 0 ? -180.0 : 180.0;
            const double step = 360.0 - std::abs(jump);
            const double share = step > 0 ? std::abs(edge - last.longitudeDeg) / step : 0.0;
            const double lat = last.latitudeDeg + (next.latitudeDeg - last.latitudeDeg) * share;
            out.last().append({lat, edge});
            out.append(QVector<GeoPosition>{{lat, -edge}});
        }
        out.last().append(next);
    }
    return out;
}

std::optional<GridSquare> gridSquare(const QString& grid)
{
    const QString name = grid.trimmed().toUpper();
    if (name.size() != 2 && name.size() != 4 && name.size() != 6) { return std::nullopt; }
    // Each pair divides the area before it: fields, squares, subsquares.
    constexpr int kParts[] = {18, 10, 24};
    constexpr char16_t kFirst[] = {u'A', u'0', u'A'};
    GridSquare out{-180, -90, 360, 180};
    for (int pair = 0; pair < name.size() / 2; ++pair) {
        const int across = name.at(2 * pair).unicode() - kFirst[pair];
        const int up = name.at(2 * pair + 1).unicode() - kFirst[pair];
        if (across < 0 || across >= kParts[pair] || up < 0 || up >= kParts[pair]) { return std::nullopt; }
        out.width /= kParts[pair];
        out.height /= kParts[pair];
        out.west += across * out.width;
        out.south += up * out.height;
    }
    return out;
}

GeoPosition dayNight(const QDateTime& utc)
{
    // The Astronomical Almanac's low precision formulas for the sun's
    // coordinates, and mean sidereal time at Greenwich.
    const double days = utc.toMSecsSinceEpoch() / 86400000.0 + 2440587.5 - 2451545.0;
    const double meanLongitude = 280.460 + 0.9856474 * days;
    const double anomaly = (357.528 + 0.9856003 * days) * kRad;
    const double ecliptic = (meanLongitude + 1.915 * std::sin(anomaly) + 0.020 * std::sin(2 * anomaly)) * kRad;
    const double tilt = (23.439 - 0.0000004 * days) * kRad;
    const double ascension = std::atan2(std::cos(tilt) * std::sin(ecliptic), std::cos(ecliptic)) / kRad;
    const double sidereal = 280.46062 + 360.98564737 * days;
    return {std::asin(std::sin(tilt) * std::sin(ecliptic)) / kRad, wrapped(ascension - sidereal)};
}

double sunHeight(const GeoPosition& sun, const GeoPosition& point) { return dot(vectorOf(sun), vectorOf(point)); }

} // namespace NereusSDR::MapGeometry
