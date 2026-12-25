// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QObject>
#include <QPointer>
#include <QUuid>
#include <QVector>

namespace NereusSDR {

class LogbookPanel;
class LogTablePanel;

// Makes the logbook's panels one, whichever window each is in: a contact that
// is chosen in one is chosen in all, and all show the contacts that the Log
// panel's filters find.
class NEREUS_GUI_EXPORT LogbookLinks final : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    // For every panel when it is made. It is given what the others show.
    void join(LogbookPanel* panel);
    // Opens the Log panel with these contacts.
    void showInLog(const LogFilter& filter);
    // Opens the map with these contacts chosen on it.
    void showOnMap(const QVector<QUuid>& contacts);
    // The one on screen, in the window of `beside` if there is one. Null for none.
    LogTablePanel* logPanel(const QWidget* beside) const;
    const QVector<QUuid>& chosen() const { return m_chosen; }
    const LogFilter& filter() const { return m_filter; }

signals:
    void logWanted(); // The Log panel has to come up.
    void mapWanted(); // And the map.

private:
    void choose(const QVector<QUuid>& contacts, const LogbookPanel* from);
    void setFilter(const LogFilter& filter, const LogbookPanel* from);

    QVector<QPointer<LogbookPanel>> m_panels;
    QVector<QUuid> m_chosen;
    LogFilter m_filter;
};

} // namespace NereusSDR
