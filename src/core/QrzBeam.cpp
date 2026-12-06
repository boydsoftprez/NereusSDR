// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. See QrzBeam.h.
// =================================================================
// src/core/QrzBeam.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-11-30 - New: QRZ position steers the rotor. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code (Opus 5.5).
// =================================================================

#include "core/QrzBeam.h"

#include <QObject>
#include <QPointer>
#include <QTimer>

#include <cmath>
#include <memory>

namespace NereusSDR::QrzBeam {

namespace {

// One international mile in kilometres (exact by definition, 1959).
constexpr double kKmPerMile = 1.609344;

std::optional<double> readDegrees(const QString& text, double limit)
{
    bool ok = false;
    const double v = text.trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(v) || v < -limit || v > limit) {
        return std::nullopt;
    }
    return v;
}

int wholeDegrees(double deg)
{
    int whole = static_cast<int>(std::lround(deg));
    if (whole >= 360) {
        whole -= 360;
    }
    return whole;
}

} // namespace

std::optional<GeoPosition> position(const QrzLocation& location)
{
    const std::optional<double> lat = readDegrees(location.lat, 90.0);
    const std::optional<double> lon = readDegrees(location.lon, 180.0);
    if (lat && lon && !(*lat == 0.0 && *lon == 0.0)) {
        return GeoPosition{*lat, *lon};
    }
    return GreatCircle::fromMaidenhead(location.grid);
}

std::optional<Aim> aim(const QString& stationGrid, const GeoPosition& to)
{
    const std::optional<GeoPosition> station = GreatCircle::fromMaidenhead(stationGrid);
    if (!station) {
        return std::nullopt;
    }
    Aim a;
    a.shortPathDeg = GreatCircle::initialBearingDeg(*station, to);
    a.longPathDeg = GreatCircle::longPathBearingDeg(a.shortPathDeg);
    a.distanceKm = GreatCircle::distanceKm(*station, to);
    return a;
}

QString aimText(const Aim& a, const QLocale& locale)
{
    const QString degree(QChar(0x00B0));
    const auto km = static_cast<qlonglong>(std::llround(a.distanceKm));
    const auto mi = static_cast<qlonglong>(std::llround(a.distanceKm / kKmPerMile));
    return QStringLiteral("Beam %1%2 (long path %3%2), %4 km (%5 mi)")
        .arg(QString::number(wholeDegrees(a.shortPathDeg)), degree,
             QString::number(wholeDegrees(a.longPathDeg)), locale.toString(km),
             locale.toString(mi));
}

void awaitPosition(QObject* context, const Lookup& lookup, const QString& call, int waitMs,
                   const std::function<void(std::optional<GeoPosition>)>& decide)
{
    // Whichever comes first, the answer or the wait running out, decides;
    // the other finds `done` set and does nothing.
    auto done = std::make_shared<bool>(false);
    const QPointer<QObject> guard(context);
    const auto finish = [done, guard, decide](std::optional<GeoPosition> at) {
        if (*done || guard.isNull()) {
            return;
        }
        *done = true;
        decide(at);
    };
    if (!lookup) {
        finish(std::nullopt);
        return;
    }
    if (!lookup(call, [finish](std::optional<GeoPosition> at) { finish(at); })) {
        finish(std::nullopt);
        return;
    }
    if (*done) {
        return;
    }
    QTimer::singleShot(waitMs, context, [finish]() { finish(std::nullopt); });
}

} // namespace NereusSDR::QrzBeam
