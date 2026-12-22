// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include <QSize>
#include <QString>
#include <QWidget>

namespace NereusSDR {

// One panel of the logbook window. PanelArea draws its title bar, places it
// and moves it, and hides it while it is closed or another panel fills the
// window. A panel that does work on its own stops while it is hidden.
class LogbookPanel : public QWidget {
public:
    using QWidget::QWidget;
    virtual QString id() const = 0; // One of LogbookLayouts::panelIds().
    virtual QString title() const = 0;
    // The panel is never shown smaller, its title bar not counted.
    virtual QSize usableMinimum() const = 0;
};

} // namespace NereusSDR
