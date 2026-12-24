// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original picture of a QSL card.
#pragma once

#include "core/GreatCircle.h"
#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QDateTime>
#include <QImage>
#include <QSize>
#include <QString>

#include <optional>

namespace NereusSDR::CardPicture {

// 5.5 by 3.5 inches at 300 dots an inch.
constexpr QSize kSize(1650, 1050);

enum class Design { NightSky, BeamMap, Plain };

// What a card says. Drawn as plain text, whatever is in it.
struct Facts {
    QString myCall, myPlace, myGrid;
    QString call, name, band, mode, report;
    QDateTime utc;
    std::optional<GeoPosition> home, station; // For the beam map.
};
// Of a logged contact. What it does not say about this station is taken from
// `myCall` and `myGrid`, but no grid for one made from a park or a summit.
NEREUS_GUI_EXPORT Facts factsOf(const LogContact& contact, const QString& myCall, const QString& myGrid);

// For the main thread.
NEREUS_GUI_EXPORT QImage draw(Design design, const Facts& facts);
// As a PNG file. False with the reason when it cannot be written.
NEREUS_GUI_EXPORT bool save(const QImage& picture, const QString& path, QString* problem);

} // namespace NereusSDR::CardPicture
