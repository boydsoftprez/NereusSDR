// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "StationPanel.h"

#include "BeamMap.h"
#include "StationViews.h"
#include "core/SpotSourceHost.h"
#include "gui/applets/QrzApplet.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RotorModel.h"
#include "models/logbook/ContactInProgress.h"

#include <QDesktopServices>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QUrl>
#include <QVBoxLayout>

namespace NereusSDR {

using namespace LogbookLook;
using Lookup = ContactInProgress::Lookup;

StationPanel::StationPanel(ContactInProgress* contact, RotorCommandSink* rotor, QWidget* parent,
                           const RotorLink::RotorModel* beam)
    : LogbookPanel(parent), m_contact(contact), m_rotor(beam)
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* inside = new QWidget(scroll);
    auto* outer = new QVBoxLayout(inside);
    outer->setContentsMargins(10, 8, 10, 8);
    outer->setSpacing(8);
    m_empty = makeLabel(QStringLiteral("stationEmpty"), 13, Style::kTextSecondary, inside);
    m_empty->setText(tr("Enter a callsign to see the station."));
    m_empty->setWordWrap(true);
    outer->addWidget(m_empty);
    m_body = new QWidget(inside);
    outer->addWidget(m_body);
    outer->addStretch();
    auto* column = new QVBoxLayout(m_body);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(9);

    auto* top = new QHBoxLayout;
    top->setSpacing(10);
    top->addWidget(new StationPhoto(contact, {86, 86}, m_body), 0, Qt::AlignTop);
    auto* names = new QVBoxLayout;
    names->setSpacing(3);
    const auto line = [&](const char* name, int px, const char* tone, bool bold) {
        QLabel* const label = makeLabel(QString::fromLatin1(name), px, tone, m_body, bold);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        names->addWidget(label);
        return label;
    };
    m_call = line("stationCall", 20, Style::kAccent, true);
    m_name = line("stationName", 14, Style::kTextPrimary, true);
    m_country = line("stationCountry", 13, Style::kTextPrimary, false);
    m_place = line("stationPlace", 13, Style::kTextSecondary, false);
    names->addStretch();
    top->addLayout(names, 1);
    column->addLayout(top);
    m_sentence = makeLabel(QStringLiteral("stationSentence"), 13, Style::kGreenText, m_body);
    m_sentence->setWordWrap(true);
    column->addWidget(m_sentence);

    m_page = makeButton(QStringLiteral("stationPage"), tr("QRZ.com"), m_body);
    m_page->setToolTip(tr("Opens the callsign's page in your browser"));
    connect(m_page, &QPushButton::clicked, this, [this] {
        QDesktopServices::openUrl(qrzBrowserPageUrl(QString::fromLatin1(QUrl::toPercentEncoding(m_contact->call(), "/"))));
    });
    column->addWidget(new BeamButton(contact, rotor, m_body, m_page));

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(1, 1);
    int row = 0;
    for (const auto& [name, title] : {std::pair{"grid", tr("Grid")}, {"county", tr("County")}, {"class", tr("License")},
                                      {"previousCall", tr("Was")}, {"qslVia", tr("QSL via")}, {"confirms", tr("Confirms by")},
                                      {"email", tr("Email")}, {"web", tr("Web")}, {"qrz", tr("QRZ")}}) {
        QLabel* const head = makeLabel(QStringLiteral("detailTitle"), 12, Style::kTextSecondary, m_body);
        head->setText(title);
        QLabel* const text = makeLabel(QStringLiteral("detail_") + QLatin1String(name), 12, Style::kTextPrimary, m_body);
        text->setWordWrap(true);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(head, row, 0, Qt::AlignTop);
        grid->addWidget(text, row++, 1);
        m_details.insert(QString::fromLatin1(name), {head, text});
    }
    column->addLayout(grid);
    m_map = new BeamMap(m_body);
    column->addWidget(m_map);
    column->addWidget(new WorkedTable(contact, m_body));
    column->addWidget(new EarlierContacts(contact, [this] {
        LogFilter filter;
        filter.text = m_contact->call();
        emit contactsWanted(filter);
    }, m_body));
    scroll->setWidget(inside);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->addWidget(scroll);
    connect(contact, &ContactInProgress::changed, this, &StationPanel::refresh);
    if (beam) {
        connect(beam, &RotorLink::RotorModel::positionChanged, this, &StationPanel::refreshMap);
        connect(beam, &RotorLink::RotorModel::stateChanged, this, &StationPanel::refreshMap);
    }
    refresh();
}

QString StationPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void StationPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    refreshMap(); // The operator's grid square may be another one by now.
}

void StationPanel::refreshMap()
{
    if (m_contact->call().isEmpty()) { return; }
    m_map->setHome(GreatCircle::fromMaidenhead(SpotSourceHost::freedvGridSquare()));
    const double heading = m_rotor ? m_rotor->azimuthDeg() : -1;
    // As the Turn beam button has it, so that the two agree.
    m_map->setStation(m_contact->position(), heading >= 0 ? std::optional(heading) : std::nullopt);
}

void StationPanel::refresh()
{
    const ContactInProgress& contact = *m_contact;
    const bool on = !contact.call().isEmpty();
    m_empty->setVisible(!on);
    m_body->setVisible(on);
    if (!on) { return; }
    refreshMap();
    const QJsonObject record = contact.record();
    const auto text = [&record](const char* key) { return record.value(QLatin1StringView(key)).toString().trimmed(); };
    const auto put = [](QLabel* label, const QString& words) {
        setWords(label, words);
        label->setVisible(!words.isEmpty());
    };
    put(m_call, contact.call());
    put(m_name, contact.value("NAME").trimmed());
    put(m_country, contact.worked().country.isEmpty() ? text("country") : contact.worked().country);
    QStringList place;
    for (const QString& part : {contact.value("QTH").trimmed(), contact.value("STATE").trimmed()}) {
        if (!part.isEmpty()) { place << part; }
    }
    put(m_place, place.join(QStringLiteral(", ")));
    put(m_sentence, contact.sentence());

    QStringList confirms;
    if (text("lotw") == u"yes") { confirms << tr("LoTW"); }
    if (text("eqsl") == u"yes") { confirms << tr("eQSL"); }
    if (text("mailQsl") == u"yes") { confirms << tr("card"); }
    const QString asked = contact.lookup() == Lookup::Waiting ? tr("Asking…")
        : contact.lookup() == Lookup::NotFound ? tr("Does not have this callsign") : contact.lookupProblem();
    const auto detail = [&](const char* name, const QString& words) {
        const auto [head, label] = m_details.value(QString::fromLatin1(name));
        put(label, words);
        head->setVisible(!words.isEmpty());
    };
    detail("grid", contact.value("GRIDSQUARE").trimmed());
    detail("county", text("county"));
    detail("class", text("class"));
    detail("previousCall", text("previousCall"));
    detail("qslVia", text("qslVia"));
    detail("confirms", confirms.join(QStringLiteral(", ")));
    detail("email", text("email"));
    detail("web", text("web"));
    detail("qrz", asked);
}

} // namespace NereusSDR
