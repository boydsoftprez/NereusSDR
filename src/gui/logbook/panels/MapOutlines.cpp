// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original outlines for the logbook's maps.
#include "MapOutlines.h"

#include "core/LogCategories.h"
#include "core/logbook/MapGeometry.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace NereusSDR {
namespace {

constexpr double kRad = std::numbers::pi / 180.0;
// Longer lines are divided, since a straight one is a curve on the beam map.
constexpr double kLongestDeg = 2.0;

QPainterPath flatPath(const QVector<QVector<GeoPosition>>& rings)
{
    QPainterPath out;
    for (const auto& ring : rings) {
        out.moveTo(MapGeometry::flat(ring.first()));
        for (const GeoPosition& point : ring) { out.lineTo(MapGeometry::flat(point)); }
        out.closeSubpath();
    }
    return out;
}

// Whether a ring goes around a point, by longitude and latitude.
bool isAround(const QVector<GeoPosition>& ring, const GeoPosition& point)
{
    bool in = false;
    for (qsizetype i = 0, last = ring.size() - 1; i < ring.size(); last = i++) {
        const GeoPosition& a = ring.at(i);
        const GeoPosition& b = ring.at(last);
        if ((a.latitudeDeg > point.latitudeDeg) != (b.latitudeDeg > point.latitudeDeg)
            && point.longitudeDeg < a.longitudeDeg + (b.longitudeDeg - a.longitudeDeg)
                    * (point.latitudeDeg - a.latitudeDeg) / (b.latitudeDeg - a.latitudeDeg)) {
            in = !in;
        }
    }
    return in;
}

// Close to the far side a short line can go a long way around the edge. This
// follows the edge instead of cutting across the map.
void lineAlongEdge(QPainterPath& path, const QPointF& from, const QPointF& to)
{
    const double r1 = std::hypot(from.x(), from.y());
    const double r2 = std::hypot(to.x(), to.y());
    const double a1 = std::atan2(from.y(), from.x());
    const double turn = std::remainder(std::atan2(to.y(), to.x()) - a1, 2 * std::numbers::pi);
    if (r1 > 0.5 && r2 > 0.5) {
        const int parts = static_cast<int>(std::abs(turn) / (4 * kRad));
        for (int i = 1; i < parts; ++i) {
            const double share = static_cast<double>(i) / parts;
            const double r = r1 + (r2 - r1) * share;
            path.lineTo(r * std::cos(a1 + turn * share), r * std::sin(a1 + turn * share));
        }
    }
    path.lineTo(to);
}

QPainterPath beamPath(const QVector<QVector<GeoPosition>>& rings, const GeoPosition& center, bool filled)
{
    const GeoPosition farSide{-center.latitudeDeg, std::remainder(center.longitudeDeg + 180.0, 360.0)};
    QPainterPath out;
    out.setFillRule(Qt::OddEvenFill);
    for (const auto& ring : rings) {
        QPointF last = MapGeometry::beam(center, ring.first());
        out.moveTo(last);
        for (qsizetype i = 1; i < ring.size(); ++i) {
            const GeoPosition& a = ring.at(i - 1);
            const GeoPosition& b = ring.at(i);
            const int parts = std::max(1, static_cast<int>(std::ceil(
                std::hypot(b.longitudeDeg - a.longitudeDeg, b.latitudeDeg - a.latitudeDeg) / kLongestDeg)));
            for (int part = 1; part <= parts; ++part) {
                const double share = static_cast<double>(part) / parts;
                const QPointF next = MapGeometry::beam(center, {a.latitudeDeg + (b.latitudeDeg - a.latitudeDeg) * share,
                                                                a.longitudeDeg + (b.longitudeDeg - a.longitudeDeg) * share});
                lineAlongEdge(out, last, next);
                last = next;
            }
        }
        out.closeSubpath();
        // Land that covers the far side is outside its ring and not inside.
        if (filled && isAround(ring, farSide)) { out.addEllipse(QPointF(0, 0), 1, 1); }
    }
    return out;
}

} // namespace

const MapOutlines& MapOutlines::shared()
{
    static const MapOutlines outlines;
    return outlines;
}

MapOutlines::MapOutlines()
    : m_land(read(QStringLiteral("land")))
    , m_states(read(QStringLiteral("states")))
    , m_flatLand(flatPath(m_land))
    , m_flatStates(flatPath(m_states))
{
}

QVector<MapOutlines::Ring> MapOutlines::read(const QString& name)
{
    QFile file(QStringLiteral(":/maps/%1.json").arg(name));
    QVector<Ring> out;
    if (file.open(QIODevice::ReadOnly)) {
        for (const QJsonValue& ring : QJsonDocument::fromJson(file.readAll()).array()) {
            Ring points;
            for (const QJsonValue& point : ring.toArray()) { points.append({point[1].toDouble(), point[0].toDouble()}); }
            if (!points.isEmpty()) { out.append(points); }
        }
    }
    if (out.isEmpty()) { qCWarning(lcLogbook) << "the map outline could not be read:" << name; }
    return out;
}

QPainterPath MapOutlines::beamLand(const GeoPosition& center) const { return beamPath(m_land, center, true); }
QPainterPath MapOutlines::beamStates(const GeoPosition& center) const { return beamPath(m_states, center, false); }

} // namespace NereusSDR
