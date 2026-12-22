#pragma once
// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. Where QRZ puts a station, and the beam
// heading to it from this station's grid square.
// =================================================================
// src/core/QrzBeam.h  (NereusSDR)
// =================================================================
//
// One place for the QRZ panel, the Rotor panel's Turn and the spot Turn
// beam to work out a heading from a QRZ record. All of it runs in the
// window; only the heading leaves, through
// RotorCommandSink::requestRotorTarget. No GUI headers (Rule R1): the
// record comes in as plain strings and the lookup as a callback the window
// supplies.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-30 - New: QRZ position steers the rotor. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code (Opus 5.5).
// =================================================================

#include "core/GreatCircle.h"
#include "core/NereusCoreExport.h"

#include <QLocale>
#include <QString>

#include <functional>
#include <optional>

class QObject;

namespace NereusSDR {

// The location fields of a QRZ record, as QRZ sends them.
struct QrzLocation {
    QString lat;   // decimal degrees, + north
    QString lon;   // decimal degrees, + east
    QString grid;  // Maidenhead, 4 or 6 characters
};

namespace QrzBeam {

// How long a turn waits for QRZ before it turns the old way.
constexpr int kWaitMs = 3000;

// The station's position: lat/lon when both read as numbers in range,
// else the grid square's centre, else none. Lat and lon both exactly 0 are
// taken as not set (a blank location), not a station in the Gulf of Guinea.
NEREUS_CORE_EXPORT std::optional<GeoPosition> position(const QrzLocation& location);

struct Aim {
    double shortPathDeg{0.0};  // 0 to under 360
    double longPathDeg{0.0};   // 0 to under 360
    double distanceKm{0.0};    // short path
};

// The heading from the station's grid square to `to`; none when the grid
// square is empty or cannot be read.
NEREUS_CORE_EXPORT std::optional<Aim> aim(const QString& stationGrid, const GeoPosition& to);

// "Beam 47° (long path 227°), 7,420 km (4,610 mi)": whole degrees and whole
// kilometres and miles, with the locale's thousands separators.
NEREUS_CORE_EXPORT QString aimText(const Aim& aim, const QLocale& locale = QLocale());

// The window's QRZ lookup. Returns false at once when QRZ cannot be asked
// (no username and password at hand); otherwise true, and `answer` is
// called once, now or later, with the station's position or none (not
// found, a failed lookup, or a record without a location).
using Answer = std::function<void(std::optional<GeoPosition>)>;
using Lookup = std::function<bool(const QString& call, const Answer& answer)>;

// Asks `lookup` about `call` and calls `decide` exactly once: with the
// position if it arrives within `waitMs`, else with none (no lookup, QRZ
// cannot be asked, no position, or the wait ran out). An answer after
// `decide` has run is ignored. Nothing is called once `context` is gone.
NEREUS_CORE_EXPORT void awaitPosition(QObject* context, const Lookup& lookup,
                                      const QString& call, int waitMs,
                                      const std::function<void(std::optional<GeoPosition>)>& decide);

} // namespace QrzBeam
} // namespace NereusSDR
