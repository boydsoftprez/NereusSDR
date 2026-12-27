// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original small beam map of the station logbook.
#include "BeamMap.h"

#include "MapOutlines.h"
#include "core/logbook/MapGeometry.h"

#include <QPainter>

#include <algorithm>
#include <cmath>

namespace NereusSDR {
namespace {
constexpr double kBeamWidthDeg = 52; // To see it, not the antenna's.
}

BeamMap::BeamMap(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("logbookBeamMap"));
    setAccessibleName(tr("Beam map"));
    QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
}

void BeamMap::setHome(const std::optional<GeoPosition>& home)
{
    const bool same = home.has_value() == m_home.has_value()
        && (!home || (home->latitudeDeg == m_home->latitudeDeg && home->longitudeDeg == m_home->longitudeDeg));
    if (same) { return; }
    m_home = home;
    m_land = home ? MapOutlines::shared().beamLand(*home) : QPainterPath();
    update();
}

void BeamMap::setStation(const std::optional<GeoPosition>& position, const std::optional<double>& beamDeg)
{
    m_station = position;
    m_beam = beamDeg;
    update();
}

void BeamMap::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (!m_home) {
        p.setPen(palette().color(QPalette::WindowText));
        p.drawText(rect().adjusted(4, 4, -4, -4), Qt::AlignCenter | Qt::TextWordWrap,
                   tr("The beam map needs your grid square."));
        return;
    }
    const double radius = std::min(width(), height()) / 2.0 - 2;
    p.translate(rect().toRectF().center());
    const QRectF disk(-radius, -radius, 2 * radius, 2 * radius);
    p.setPen(Qt::NoPen);
    p.setBrush(MapColours::kSea);
    p.drawEllipse(disk);
    p.setBrush(MapColours::kLand);
    p.drawPath(QTransform::fromScale(radius, radius).map(m_land));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(MapColours::kLine, 1));
    for (const double part : {0.25, 0.5, 0.75, 1.0}) { p.drawEllipse(QPointF(0, 0), radius * part, radius * part); }
    if (m_beam) {
        QColor shade = MapColours::kBeam;
        shade.setAlpha(46);
        p.setPen(Qt::NoPen);
        p.setBrush(shade);
        p.drawPie(disk, qRound((90 - *m_beam - kBeamWidthDeg / 2) * 16), qRound(kBeamWidthDeg * 16));
        p.setPen(QPen(MapColours::kBeam, 1.5));
        const QLineF north(0, 0, 0, -radius);
        p.drawLine(QTransform().rotate(*m_beam).map(north));
    }
    if (m_station) {
        const QPointF at = MapGeometry::beam(*m_home, *m_station) * radius;
        p.setPen(QPen(MapColours::kHome, 2));
        p.drawLine(QPointF(0, 0), at);
        p.setPen(Qt::NoPen);
        p.setBrush(MapColours::kChosen);
        p.drawEllipse(at, 4, 4);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(MapColours::kChosen);
    p.drawEllipse(QPointF(0, 0), 3, 3);
}

} // namespace NereusSDR
