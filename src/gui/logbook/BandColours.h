// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include <QColor>
#include <QHash>
#include <QString>

namespace NereusSDR {

// The color that stands for a band everywhere in the logbook.
inline QColor bandColour(const QString& band)
{
    static const QHash<QString, QColor> colours{
        {QStringLiteral("160m"), QColor(0xb4, 0x8c, 0xff)}, {QStringLiteral("80m"), QColor(0x8c, 0x9b, 0xff)},
        {QStringLiteral("60m"), QColor(0x6f, 0xb3, 0xff)},  {QStringLiteral("40m"), QColor(0x4f, 0xc3, 0xf7)},
        {QStringLiteral("30m"), QColor(0x4d, 0xd0, 0xc0)},  {QStringLiteral("20m"), QColor(0x7d, 0xdc, 0x7a)},
        {QStringLiteral("17m"), QColor(0xc2, 0xdd, 0x5b)},  {QStringLiteral("15m"), QColor(0xf2, 0xcf, 0x4a)},
        {QStringLiteral("12m"), QColor(0xf7, 0xab, 0x45)},  {QStringLiteral("10m"), QColor(0xf7, 0x81, 0x54)},
        {QStringLiteral("6m"), QColor(0xf2, 0x70, 0x8f)},   {QStringLiteral("2m"), QColor(0xe5, 0x8a, 0xd0)}};
    return colours.value(band, QColor(0xb9, 0xb8, 0xc0));
}

} // namespace NereusSDR
