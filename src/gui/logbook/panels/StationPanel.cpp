// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "StationPanel.h"

#include "BeamMap.h"
#include "ChosenContact.h"
#include "StationViews.h"
#include "gui/applets/QrzApplet.h"
#include "gui/logbook/ContactActions.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RotorModel.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LogbookAccess.h"
#include "models/logbook/PlaceNames.h"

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
    : LogbookPanel(parent), m_contact(contact), m_sink(rotor), m_rotor(beam), m_seenCall(contact->call())
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* inside = new QWidget(scroll);
    m_inside = inside;
    auto* outer = new QVBoxLayout(inside);
    outer->setContentsMargins(10, 8, 10, 8);
    outer->setSpacing(8);
    m_empty = makeLabel(QStringLiteral("stationEmpty"), 13, Style::kTextSecondary, inside);
    m_empty->setText(tr("Enter a callsign to see who it is."));
    m_empty->setWordWrap(true);
    outer->addWidget(m_empty);
    m_body = new QWidget(inside);
    outer->addWidget(m_body);
    outer->addStretch(1); // All that is left, so that nothing above is pulled apart.
    auto* column = new QVBoxLayout(m_body);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(9);

    auto* top = new QHBoxLayout;
    top->setSpacing(10);
    top->addWidget(new StationPhoto(contact, {kStationPhotoPx, kStationPhotoPx}, m_body), 0, Qt::AlignTop);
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
    m_name = line("stationName", 13 + kNameStepPx, Style::kTextPrimary, true);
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
    for (const auto& [name, title] : {std::pair{"where", tr("At")}, {"grid", tr("Grid")}, {"county", tr("County")}, {"class", tr("License")},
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
    all->setSpacing(0);
    auto* which = new QHBoxLayout;
    which->setContentsMargins(10, 8, 10, 0);
    which->setSpacing(6);
    m_showEntry = makeButton(QStringLiteral("stationShowEntry"), tr("New contact"), this);
    m_showChosen = makeButton(QStringLiteral("stationShowChosen"), tr("Chosen in the log"), this);
    for (QPushButton* const button : {m_showEntry, m_showChosen}) {
        button->setCheckable(true);
        which->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, button] { present(button == m_showChosen); });
    }
    which->addStretch();
    all->addLayout(which);
    auto* news = new QHBoxLayout;
    news->setContentsMargins(10, 6, 10, 0);
    news->setSpacing(6);
    m_said = makeLabel(QStringLiteral("stationSaid"), 12, Style::kTextPrimary, this);
    m_said->setWordWrap(true);
    m_undo = makeButton(QStringLiteral("stationUndo"), tr("Undo"), this);
    connect(m_undo, &QPushButton::clicked, this, [this] {
        m_undo->setEnabled(false);
        m_actions->undo(m_undoGroup);
    });
    news->addWidget(m_said, 1);
    news->addWidget(m_undo, 0, Qt::AlignTop);
    all->addLayout(news);
    all->addWidget(scroll, 1);
    connect(contact, &ContactInProgress::changed, this, [this] {
        if (m_seenCall != m_contact->call()) {
            m_seenCall = m_contact->call();
            say({}, {});
            present(false); // The operator went on with the entry.
        }
        if (!m_showsChosen) { refresh(); }
    });
    connect(contact->places(), &PlaceNames::changed, this, [this] {
        if (!m_showsChosen) { refresh(); }
    });
    connect(contact, &ContactInProgress::cleared, this, [this] {
        say({}, {});
        present(false);
    });
    if (beam) {
        connect(beam, &RotorLink::RotorModel::positionChanged, this, &StationPanel::refreshMap);
        connect(beam, &RotorLink::RotorModel::stateChanged, this, &StationPanel::refreshMap);
    }
    say({}, {});
    present(false);
}

void StationPanel::showChosen(const QVector<QUuid>& contacts)
{
    if (contacts == m_chosenNow) { return; }
    m_chosenNow = contacts;
    LogbookAccess* const logbook = m_contact->logbook();
    if (!contacts.isEmpty() && logbook) {
        if (!m_chosen) {
            m_actions = new ContactActions(logbook, this, {});
            connect(m_actions, &ContactActions::said, this, &StationPanel::say);
            m_chosen = new ChosenContact(logbook, m_actions, m_sink, m_rotor, m_inside);
            connect(m_chosen, &ChosenContact::contactsWanted, this, &LogbookPanel::contactsWanted);
            connect(m_chosen, &ChosenContact::mapWanted, this, &LogbookPanel::mapWanted);
            static_cast<QVBoxLayout*>(m_inside->layout())->insertWidget(2, m_chosen);
        }
        say({}, {});
        m_chosen->showContacts(contacts);
    }
    // After a delete nothing is chosen any more. What was said of it stays.
    present(!contacts.isEmpty());
}

void StationPanel::present(bool chosen)
{
    m_showsChosen = chosen && m_chosen && !m_chosenNow.isEmpty();
    m_showEntry->setChecked(!m_showsChosen);
    m_showChosen->setChecked(m_showsChosen);
    m_showChosen->setEnabled(!m_chosenNow.isEmpty() && m_chosen);
    m_showChosen->setToolTip(m_chosenNow.isEmpty() ? tr("Choose a contact in the log or on the map first.") : QString());
    if (m_chosen) { m_chosen->setVisible(m_showsChosen); }
    if (m_showsChosen) {
        m_empty->hide();
        m_body->hide();
    } else {
        refresh();
    }
}

void StationPanel::say(const QString& words, const QUuid& undoGroup)
{
    setWords(m_said, words);
    m_said->setVisible(!words.isEmpty());
    m_undoGroup = undoGroup;
    m_undo->setVisible(!undoGroup.isNull());
    m_undo->setEnabled(true);
}

QString StationPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void StationPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    refreshMap(); // The operator's grid square may be another one by now.
}

void StationPanel::refreshMap()
{
    ChosenContact::aim(m_map, *m_contact, m_rotor);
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
    CountryFlags::putBeside(m_country, m_country->text());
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
    detail("where", contact.places()->words(contact.value("POTA_REF"), contact.value("SOTA_REF")));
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
