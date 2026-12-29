// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original small beam map of the station logbook.
#pragma once

#include "core/GreatCircle.h"
#include "gui/NereusGuiExport.h"

#include <QPainterPath>
#include <QWidget>

#include <optional>

namespace NereusSDR {

// A small map with this station in the middle, the way to another one and,
// when it is known, where the beam points.
class NEREUS_GUI_EXPORT BeamMap final : public QWidget {
    Q_OBJECT
public:
    explicit BeamMap(QWidget* parent = nullptr);

    // Where this station is. Without it there is no map, only words that say so.
    void setHome(const std::optional<GeoPosition>& home);
    // The other station, and the heading of the beam in degrees from north.
    void setStation(const std::optional<GeoPosition>& position, const std::optional<double>& beamDeg);

    QSize sizeHint() const override { return {172, 172}; }
    QSize minimumSizeHint() const override { return {96, 96}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return qMin(width, sizeHint().height()); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::optional<GeoPosition> m_home;
    std::optional<GeoPosition> m_station;
    std::optional<double> m_beam;
    QPainterPath m_land; // For m_home.
};

} // namespace NereusSDR
