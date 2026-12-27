#pragma once
// no-port-check: NereusSDR-original.
// Copyright (C) 2026 J.J. Boyd / KG4VCF
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QString>

namespace NereusSDR::RoundtableInspectorScale {

inline constexpr double kMinimum = 0.75;
inline constexpr double kMaximum = 2.0;

/// The height the user pulled the station view to, at 1x. The view itself
/// never goes under what its head, one station and its buttons need.
inline constexpr int kMinimumHeight = 80;
inline constexpr int kMaximumHeight = 8000;

inline QString key(const QString& workspace)
{
    const QString base = QStringLiteral("Roundtable/InspectorScale");
    return workspace.isEmpty() ? base : base + QLatin1Char('/') + workspace;
}

inline QString heightKey(const QString& workspace)
{
    const QString base = QStringLiteral("Roundtable/InspectorHeight");
    return workspace.isEmpty() ? base : base + QLatin1Char('/') + workspace;
}

} // namespace NereusSDR::RoundtableInspectorScale
