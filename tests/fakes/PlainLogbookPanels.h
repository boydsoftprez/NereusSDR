// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test double.
#pragma once
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookPanel.h"
#include "gui/logbook/PanelArea.h"

#include <QLabel>
#include <QVBoxLayout>

namespace NereusSDR::Test {

// A panel with nothing but its smallest size in it, for a test or a picture of
// the window around the panels.
class PlainLogbookPanel final : public LogbookPanel {
public:
    PlainLogbookPanel(const QString& id, QWidget* parent) : LogbookPanel(parent), m_id(id)
    {
        const QSize least = usableMinimum();
        auto* words = new QLabel(QStringLiteral("Example panel\nat least %1 by %2").arg(least.width()).arg(least.height()));
        words->setAlignment(Qt::AlignCenter);
        words->setWordWrap(true);
        auto* column = new QVBoxLayout(this);
        column->addWidget(words);
    }
    QString id() const override { return m_id; }
    QString title() const override { return LogbookLayouts::panelTitle(m_id); }
    QSize usableMinimum() const override
    {
        if (m_id == "new") { return {240, 236}; }
        if (m_id == "map") { return {300, 180}; }
        if (m_id == "log") { return {300, 170}; }
        if (m_id == "awards" || m_id == "stats" || m_id == "sync") { return {320, 200}; }
        return {200, 150};
    }

private:
    const QString m_id;
};

inline void addPlainPanels(PanelArea* area, const QStringList& ids = LogbookLayouts::panelIds())
{
    for (const QString& id : ids) {
        area->addKind(id, LogbookLayouts::panelTitle(id),
                      [id](QWidget* parent) { return new PlainLogbookPanel(id, parent); });
    }
}

} // namespace NereusSDR::Test
