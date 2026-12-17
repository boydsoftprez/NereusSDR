#pragma once
// no-port-check: NereusSDR-original.
// Copyright (C) 2026 J.J. Boyd / KG4VCF
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QString>

namespace NereusSDR::RoundtableInspectorScale {

inline constexpr double kMinimum = 0.75;
inline constexpr double kMaximum = 2.0;

inline QString key(const QString& workspace)
{
    const QString base = QStringLiteral("Roundtable/InspectorScale");
    return workspace.isEmpty() ? base : base + QLatin1Char('/') + workspace;
}

} // namespace NereusSDR::RoundtableInspectorScale
