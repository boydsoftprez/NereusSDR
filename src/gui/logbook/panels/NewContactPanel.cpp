// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "NewContactPanel.h"

#include "ContactEntry.h"
#include "StationViews.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LiveSpots.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;

NewContactPanel::NewContactPanel(ContactInProgress* contact, RotorCommandSink* rotor, QWidget* parent) : LogbookPanel(parent), m_contact(contact)
{
    // Words that wrap may need more than the smallest size.
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    auto* inside = new QWidget(scroll);
    inside->setAutoFillBackground(false);
    auto* column = new QVBoxLayout(inside);
    column->setContentsMargins(10, 8, 10, 4);
    column->setSpacing(4);
    m_entry = new ContactEntry(contact, tr("Log contact"), inside);
    m_entry->layout()->setSpacing(4); // Room for all of it in Operate, below an alert too.
    m_next = makeButton(QStringLiteral("nextNeeded"), tr("Next needed"), m_entry);
    m_spot = makeButton(QStringLiteral("spot"), tr("Spot…"), m_entry);
    m_entry->buttons()->addStretch();
    column->addWidget(m_entry);
    m_second = new QHBoxLayout;
    m_second->setSpacing(5);
    m_second->addWidget(m_next);
    m_second->addWidget(m_spot);
    m_second->addStretch();
    column->addLayout(m_second);
    column->addWidget(new BeamButton(contact, rotor, inside));
    m_notes = makeLabel(QStringLiteral("buttonNotes"), 11, Style::kTextSecondary, inside);
    m_notes->setWordWrap(true);
    column->addWidget(m_notes);
    column->addStretch();
    scroll->setWidget(inside);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->addWidget(scroll);
    connect(m_next, &QPushButton::clicked, this, [this] {
        const RankedSpot* const best = m_spots ? m_spots->nextNeeded(m_contact->value("BAND"), m_contact->call()) : nullptr;
        if (!best || !m_go) { return; }
        const QString refused = m_go(best->index);
        if (!refused.isEmpty()) { m_entry->say(refused); }
    });
    connect(m_spot, &QPushButton::clicked, this, [this] {
        if (m_openSpot) { m_openSpot(); }
    });
    connect(contact, &ContactInProgress::changed, this, &NewContactPanel::refreshNext);
    refreshNext();
}

void NewContactPanel::setSpots(LiveSpots* spots, GoToSpot go)
{
    if (m_spots) { disconnect(m_spots, nullptr, this, nullptr); }
    m_spots = spots;
    m_go = std::move(go);
    if (spots) { connect(spots, &LiveSpots::changed, this, &NewContactPanel::refreshNext); }
    refreshNext();
}

void NewContactPanel::setSpotting(std::function<void()> open)
{
    m_openSpot = std::move(open);
    refreshNext();
}

void NewContactPanel::refreshNext()
{
    const QString band = m_contact->value("BAND");
    const RankedSpot* const best = m_spots ? m_spots->nextNeeded(band, m_contact->call()) : nullptr;
    const QString why = best            ? QString()
        : !m_spots                      ? tr("Next needed needs the live spots.")
        : !m_spots->problem().isEmpty() ? m_spots->problem()
        : band.isEmpty()                ? tr("Next needed needs a band.")
                                        : tr("Next needed: nothing else on %1 right now that you need.").arg(band);
    m_next->setEnabled(best);
    m_next->setToolTip(best ? tr("Tunes to %1, the best spot on %2: %3").arg(best->call, band, SpotRanking::words(*best)) : why);
    const QString noSpot = m_openSpot ? QString() : tr("Spot… needs the main window.");
    m_spot->setEnabled(noSpot.isEmpty());
    m_spot->setToolTip(noSpot.isEmpty() ? tr("Tell others that this callsign is on the air") : noSpot);
    const QString notes = QString(why + u' ' + noSpot).trimmed();
    setWords(m_notes, notes);
    m_notes->setVisible(!notes.isEmpty());
}

void NewContactPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    constexpr int kEdges = 34; // The margins and a scroll bar.
    int needed = kEdges;
    for (const char* name : {"save", "clear", "nextNeeded", "spot"}) {
        needed += findChild<QPushButton*>(QLatin1String(name))->sizeHint().width() + m_second->spacing();
    }
    const bool one = width() >= needed;
    if (one == (m_second->indexOf(m_next) < 0)) { return; }
    QHBoxLayout* const from = one ? m_second : m_entry->buttons();
    QHBoxLayout* const to = one ? m_entry->buttons() : m_second;
    int at = one ? 2 : 0; // After Log contact and Clear.
    for (QPushButton* const button : {m_next, m_spot}) {
        from->removeWidget(button);
        to->insertWidget(at++, button);
    }
}

QString NewContactPanel::title() const { return LogbookLayouts::panelTitle(id()); }

} // namespace NereusSDR
