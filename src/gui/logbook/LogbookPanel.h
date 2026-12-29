// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QSize>
#include <QString>
#include <QUuid>
#include <QVector>
#include <QWidget>

namespace NereusSDR {

// One panel of the logbook window. PanelArea draws its title bar, places it
// and moves it, and hides it while it is closed or another panel fills the
// window. A panel that does work on its own stops while it is hidden.
//
// What is chosen and which contacts are shown is the same in every panel.
// LogbookLinks carries it from one to the others.
class NEREUS_GUI_EXPORT LogbookPanel : public QWidget {
    Q_OBJECT
public:
    using QWidget::QWidget;
    virtual QString id() const = 0; // One of LogbookLayouts::panelIds().
    virtual QString title() const = 0;
    // The panel is never shown smaller, its title bar not counted.
    virtual QSize usableMinimum() const = 0;

    // Another panel's choice, and the filters of the Log panel. Neither of
    // them emits contactsChosen().
    virtual void showChosen(const QVector<QUuid>& contacts) { Q_UNUSED(contacts) }
    virtual void showContacts(const LogFilter& filter) { Q_UNUSED(filter) }

signals:
    void contactsChosen(const QVector<QUuid>& contacts); // By the operator. Empty for none.
    void filterChosen(const NereusSDR::LogFilter& filter);
    // The Log panel is to come up with these, from a count or a question.
    void contactsWanted(const NereusSDR::LogFilter& filter);
    // The map is to come up and show these.
    void mapWanted(const QVector<QUuid>& contacts);
};

} // namespace NereusSDR
