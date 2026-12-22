// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

// The ten layouts of the logbook window and the panels there are.
namespace NereusSDR::LogbookLayouts {

QStringList names(); // As shown, in the order of the buttons.
// The layout as it comes, for PanelArea::setArrangement. Empty for another name.
QJsonObject arrangement(const QString& name);

QStringList panelIds(); // In the order of the Panels menu.
QString panelTitle(const QString& id);

} // namespace NereusSDR::LogbookLayouts
