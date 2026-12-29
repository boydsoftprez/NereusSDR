// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original flags beside the countries of the logbook.
#pragma once
#include "gui/NereusGuiExport.h"

#include <QFontMetrics>
#include <QPixmap>
#include <QRect>
#include <QString>

class QLabel;
class QPainter;
class QStyleOptionViewItem;

// The flag of a DXCC country, from the table that every device reads
// (resources/dxcc-flags.csv) and the pictures in resources/flags. One that has
// no flag there has none here. The name always stands beside it, and never
// loses its end to it: where a name fits only without the flag, it has none.
namespace NereusSDR::CountryFlags {

constexpr int kHigh = 12;
constexpr int kWide = 16;
constexpr int kRoom = kWide + 5; // With the gap before the name.

// By its DXCC number, for a screen of this density. Drawn once and kept.
NEREUS_GUI_EXPORT QPixmap flag(int country, qreal density, int high = kHigh);
// The DXCC number of a country as the logbook names it, or 0.
NEREUS_GUI_EXPORT int numberOf(const QString& country);

// Draws the flag at the left of `room` and returns what is left for `words`,
// which are the country's name when they are empty. Without a flag that is all.
NEREUS_GUI_EXPORT QRect drawBeside(QPainter* p, const QRect& room, const QString& country, const QFontMetrics& metrics,
                                   const QString& words = {});
// Has a table's cell show the flag before its words, and the words shortened
// when both do not fit.
NEREUS_GUI_EXPORT void putInCell(QStyleOptionViewItem* cell);
// Has a label show the flag before its words, where no line is added. Again after the words change.
NEREUS_GUI_EXPORT void putBeside(QLabel* label, const QString& country);

} // namespace NereusSDR::CountryFlags
