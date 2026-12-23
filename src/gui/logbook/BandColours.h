// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include <QColor>
#include <QString>

#include <algorithm>
#include <iterator>

namespace NereusSDR {

// The color that stands for a band everywhere in the logbook.
struct BandColour {
    const char* band;
    QColor colour;
};
inline constexpr BandColour kBandColours[] = {
    {"160m", {180, 140, 255}}, {"80m", {140, 155, 255}}, {"60m", {111, 179, 255}}, {"40m", {79, 195, 247}},
    {"30m", {77, 208, 192}}, {"20m", {125, 220, 122}}, {"17m", {194, 221, 91}}, {"15m", {242, 207, 74}},
    {"12m", {247, 171, 69}}, {"10m", {247, 129, 84}}, {"6m", {242, 112, 143}}, {"2m", {229, 138, 208}},
};
inline constexpr QColor kOtherBandColour{185, 184, 192};

inline QColor bandColour(const QString& band)
{
    const auto* const found = std::find_if(std::begin(kBandColours), std::end(kBandColours),
                                           [&band](const BandColour& row) { return band == QLatin1StringView(row.band); });
    return found == std::end(kBandColours) ? kOtherBandColour : found->colour;
}

} // namespace NereusSDR
