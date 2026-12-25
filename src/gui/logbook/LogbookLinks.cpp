// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#include "LogbookLinks.h"

#include "LogbookPanel.h"
#include "panels/LogTablePanel.h"
#include "panels/MapPanel.h"

#include <utility>

namespace NereusSDR {

void LogbookLinks::join(LogbookPanel* panel)
{
    if (!panel || m_panels.contains(panel)) { return; }
    m_panels.append(panel);
    connect(panel, &LogbookPanel::contactsChosen, this,
            [this, panel](const QVector<QUuid>& contacts) { choose(contacts, panel); });
    connect(panel, &LogbookPanel::filterChosen, this, [this, panel](const LogFilter& filter) { setFilter(filter, panel); });
    connect(panel, &LogbookPanel::contactsWanted, this, &LogbookLinks::showInLog);
    connect(panel, &LogbookPanel::mapWanted, this, &LogbookLinks::showOnMap);
    connect(panel, &QObject::destroyed, this, [this] {
        m_panels.removeIf([](const QPointer<LogbookPanel>& one) { return one.isNull(); });
        if (!m_panels.isEmpty()) { return; }
        // The next window starts with the whole log.
        m_chosen.clear();
        m_filter = {};
    });
    if (m_filter.toJson() != LogFilter().toJson()) { panel->showContacts(m_filter); }
    if (!m_chosen.isEmpty()) { panel->showChosen(m_chosen); }
}

void LogbookLinks::showInLog(const LogFilter& filter)
{
    setFilter(filter, nullptr);
    emit logWanted();
}

void LogbookLinks::showOnMap(const QVector<QUuid>& contacts)
{
    if (contacts != m_chosen) { choose(contacts, nullptr); }
    emit mapWanted();
    for (const QPointer<LogbookPanel>& panel : std::as_const(m_panels)) {
        if (auto* const map = dynamic_cast<MapPanel*>(panel.data())) { map->revealChosen(); }
    }
}

LogTablePanel* LogbookLinks::logPanel(const QWidget* beside) const
{
    LogTablePanel* found = nullptr;
    for (const QPointer<LogbookPanel>& panel : m_panels) {
        auto* const log = dynamic_cast<LogTablePanel*>(panel.data());
        if (!log || !log->isVisible()) { continue; }
        if (beside && log->window() == beside->window()) { return log; }
        found = log;
    }
    return found;
}

void LogbookLinks::choose(const QVector<QUuid>& contacts, const LogbookPanel* from)
{
    m_chosen = contacts;
    const QVector<QPointer<LogbookPanel>> panels = m_panels;
    for (const QPointer<LogbookPanel>& panel : panels) {
        if (panel && panel != from) { panel->showChosen(contacts); }
    }
}

void LogbookLinks::setFilter(const LogFilter& filter, const LogbookPanel* from)
{
    // What a panel says about a filter it was just given is nothing new.
    if (from && filter.toJson() == m_filter.toJson()) { return; }
    m_filter = filter;
    const QVector<QPointer<LogbookPanel>> panels = m_panels;
    for (const QPointer<LogbookPanel>& panel : panels) {
        if (panel && panel != from) { panel->showContacts(filter); }
    }
}

} // namespace NereusSDR
