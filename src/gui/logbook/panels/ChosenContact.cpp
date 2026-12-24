// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "ChosenContact.h"

#include "BeamMap.h"
#include "StationViews.h"
#include "core/LogbookStore.h"
#include "core/SpotSourceHost.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogFiles.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/applets/QrzApplet.h"
#include "gui/logbook/ContactActions.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogbookLook.h"
#include "models/RotorModel.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LogbookAccess.h"

#include <QDesktopServices>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QUrl>
#include <QVBoxLayout>

#include <memory>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kSettleMs = 250; // Changes to the log come in bursts.

QString dateOf(const QDateTime& at) { return QLocale().toString(at.toUTC().date(), QStringLiteral("d MMM yyyy")); }

} // namespace

ChosenContact::ChosenContact(LogbookAccess* logbook, ContactActions* actions, RotorCommandSink* rotor,
                             const RotorLink::RotorModel* beam, QWidget* parent)
    : QWidget(parent), m_logbook(logbook), m_rotor(beam), m_station(new ContactInProgress(this))
{
    setObjectName(QStringLiteral("chosenContact"));
    m_station->setLogbook(logbook);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(9);

    auto* top = new QHBoxLayout;
    top->setSpacing(10);
    top->addWidget(new StationPhoto(m_station, {86, 86}, this), 0, Qt::AlignTop);
    auto* names = new QVBoxLayout;
    names->setSpacing(3);
    const auto line = [&](const char* name, int px, const char* tone, bool bold) {
        QLabel* const label = makeLabel(QString::fromLatin1(name), px, tone, this, bold);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        names->addWidget(label);
        return label;
    };
    m_call = line("chosenCall", 20, Style::kAccent, true);
    m_name = line("chosenName", 14, Style::kTextPrimary, true);
    m_country = line("chosenCountry", 13, Style::kTextPrimary, false);
    m_place = line("chosenPlace", 13, Style::kTextSecondary, false);
    names->addStretch();
    top->addLayout(names, 1);
    column->addLayout(top);
    m_verdict = makeLabel(QStringLiteral("chosenVerdict"), 13, Style::kGreenText, this);
    m_verdict->setWordWrap(true);
    column->addWidget(m_verdict);

    auto* buttons = new QWidget(this);
    auto* flow = new FlowLayout(buttons, 6);
    const auto button = [&](const char* name, const QString& words) {
        QPushButton* const made = makeButton(QString::fromLatin1(name), words, buttons);
        flow->addWidget(made);
        return made;
    };
    m_edit = button("chosenEdit", tr("Edit…"));
    m_delete = button("chosenDelete", tr("Delete"));
    m_restore = button("chosenRestore", tr("Restore"));
    m_onMap = button("chosenOnMap", tr("Show on map"));
    connect(m_edit, &QPushButton::clicked, this, [this, actions] { actions->edit(m_contacts); });
    connect(m_delete, &QPushButton::clicked, this, [this, actions] { actions->remove(m_contacts); });
    connect(m_restore, &QPushButton::clicked, this, [this, actions] { actions->restore(m_contacts); });
    connect(m_onMap, &QPushButton::clicked, this, [this] { emit mapWanted(m_contacts); });
    column->addWidget(buttons);
    QPushButton* const page = makeButton(QStringLiteral("chosenPage"), tr("QRZ.com"), this);
    page->setToolTip(tr("Opens the callsign's page in your browser"));
    connect(page, &QPushButton::clicked, this, [this] {
        QDesktopServices::openUrl(qrzBrowserPageUrl(QString::fromLatin1(QUrl::toPercentEncoding(m_station->call(), "/"))));
    });
    m_beam = new BeamButton(m_station, rotor, this, page);
    column->addWidget(m_beam);

    m_details = new QWidget(this);
    auto* grid = new QGridLayout(m_details);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(1, 1);
    int row = 0;
    for (const auto& [name, title] : {std::pair{"time", tr("Time (UTC)")}, {"dates", tr("Dates")}, {"stations", tr("Stations")},
                                      {"countries", tr("Countries")}, {"freq", tr("Frequency")}, {"mode", tr("Band, mode")},
                                      {"reports", tr("Reports")}, {"grid", tr("Grid")}, {"county", tr("County")},
                                      {"zone", tr("CQ zone")}, {"power", tr("Power")}, {"confirmed", tr("Confirmed")},
                                      {"park", tr("Park")}, {"summit", tr("Summit")}, {"contest", tr("Contest")},
                                      {"comment", tr("Comment")}}) {
        QLabel* const head = makeLabel(QStringLiteral("chosenTitle"), 12, Style::kTextSecondary, m_details);
        head->setText(title);
        QLabel* const text = makeLabel(QStringLiteral("chosen_") + QLatin1String(name), 12, Style::kTextPrimary, m_details);
        text->setWordWrap(true);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(head, row, 0, Qt::AlignTop);
        grid->addWidget(text, row++, 1);
        m_rows.insert(QString::fromLatin1(name), {head, text});
    }
    column->addWidget(m_details);
    m_map = new BeamMap(this);
    column->addWidget(m_map);
    m_log = new QWidget(this);
    auto* log = new QVBoxLayout(m_log);
    log->setContentsMargins(0, 0, 0, 0);
    log->setSpacing(9);
    log->addWidget(new WorkedTable(m_station, m_log));
    log->addWidget(new EarlierContacts(m_station, [this] {
        LogFilter filter;
        filter.text = m_station->call();
        emit contactsWanted(filter);
    }, m_log, tr("Contacts with this callsign")));
    column->addWidget(m_log);

    connect(m_station, &ContactInProgress::changed, this, &ChosenContact::refreshStation);
    if (beam) {
        connect(beam, &RotorLink::RotorModel::positionChanged, this, [this] { aim(m_map, *m_station, m_rotor); });
        connect(beam, &RotorLink::RotorModel::stateChanged, this, [this] { aim(m_map, *m_station, m_rotor); });
    }
    m_again.setSingleShot(true);
    m_again.setInterval(kSettleMs);
    connect(&m_again, &QTimer::timeout, this, &ChosenContact::read);
    connect(logbook, &LogbookAccess::changed, this, [this] {
        if (isVisible() && !m_again.isActive()) { m_again.start(); }
    });
    showOne({});
}

void ChosenContact::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    read(); // The log, or the operator's grid square, may be another one by now.
}

void ChosenContact::showContacts(const QVector<QUuid>& contacts)
{
    if (contacts == m_contacts) { return; }
    m_contacts = contacts;
    if (isVisible()) { read(); }
}

void ChosenContact::aim(BeamMap* map, const ContactInProgress& contact, const RotorLink::RotorModel* rotor)
{
    if (contact.call().isEmpty()) { return; }
    map->setHome(GreatCircle::fromMaidenhead(SpotSourceHost::freedvGridSquare()));
    const double heading = rotor ? rotor->azimuthDeg() : -1;
    // As the Turn beam button has it, so that the two agree.
    map->setStation(contact.position(), heading >= 0 ? std::optional(heading) : std::nullopt);
}

void ChosenContact::read()
{
    const int turn = ++m_turn;
    if (m_dropped) { *m_dropped = true; }
    m_dropped = std::make_shared<std::atomic<bool>>(false);
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log || m_contacts.isEmpty()) { return; }
    if (m_contacts.size() == 1) {
        log->ask<One>(this, [uid = m_contacts.first()](LogbookStore& store) {
            One out;
            out.contact = store.contact(uid);
            out.problem = store.error();
            if (out.contact && out.problem.isEmpty()) { out.first = store.firstOf(uid); }
            return out;
        }, [this, turn](const One& one) {
            if (turn == m_turn) { showOne(one); }
        });
        return;
    }
    const auto many = std::make_shared<Many>();
    log->inBatches(this, [many, contacts = m_contacts, dropped = m_dropped](LogbookStore& store) {
        if (*dropped) { return false; }
        for (int i = 0; i < LogbookStore::kBatch && many->at < contacts.size(); ++i, ++many->at) {
            const std::optional<LogContact> contact = store.contact(contacts.at(many->at));
            if (!contact) { continue; }
            ++many->found;
            if (contact->deletedAt.isValid()) { ++many->deleted; }
            if (LogFiles::isConfirmed(*contact)) { ++many->confirmed; }
            many->calls.insert(contact->entry.call.trimmed().toUpper());
            const QString country = ContactFields::derive(contact->entry).country;
            if (!country.isEmpty()) { many->countries.insert(country); }
            const QDateTime at = contact->entry.timeOn.toUTC();
            if (!at.isValid()) { continue; }
            if (!many->from.isValid() || at < many->from) { many->from = at; }
            if (!many->to.isValid() || at > many->to) { many->to = at; }
        }
        return many->at < contacts.size();
    }, [this, turn, many] {
        if (turn == m_turn) { showMany(*many); }
    });
}

void ChosenContact::put(const char* name, const QString& words)
{
    const auto [head, label] = m_rows.value(QString::fromLatin1(name));
    setWords(label, words);
    label->setVisible(!words.isEmpty());
    head->setVisible(!words.isEmpty());
}

void ChosenContact::setButtons(int count, bool deleted)
{
    m_edit->setText(count > 1 ? tr("Edit all…") : tr("Edit…"));
    m_edit->setEnabled(count > 0 && !deleted);
    m_edit->setToolTip(deleted ? tr("Restore a contact before you edit it.") : QString());
    m_delete->setVisible(!deleted);
    m_delete->setEnabled(count > 0);
    m_restore->setVisible(deleted);
    m_onMap->setEnabled(count > 0 && !deleted);
    m_onMap->setToolTip(deleted ? tr("Restore a contact to see it on the map.") : QString());
}

void ChosenContact::showOne(const One& one)
{
    m_contact = one.contact;
    m_first = one.first;
    const bool found = m_contact.has_value();
    const bool deleted = found && m_contact->deletedAt.isValid();
    setButtons(found ? 1 : 0, deleted);
    for (QWidget* const part : std::initializer_list<QWidget*>{m_beam, m_details, m_map, m_log}) { part->setVisible(found); }
    if (!found) {
        m_station->clear();
        setWords(m_verdict, one.problem.isEmpty() && !m_contacts.isEmpty() ? tr("This contact is no longer in the log.") : one.problem);
        m_verdict->setVisible(!m_verdict->text().isEmpty());
        for (QLabel* const label : {m_call, m_name, m_country, m_place}) { label->setVisible(false); }
        return;
    }
    const auto cell = [this](const char* column) { return LogFiles::cell(*m_contact, QString::fromLatin1(column)); };
    const LogEntry& entry = m_contact->entry;
    put("time", cell("utc"));
    put("freq", entry.freqMHz > 0 ? tr("%1 MHz").arg(QString::number(entry.freqMHz, 'f', 6)) : QString());
    put("mode", QStringList{cell("band"), cell("mode")}.join(u' ').trimmed());
    QStringList reports;
    if (!entry.rstSent.isEmpty()) { reports << tr("%1 sent").arg(entry.rstSent); }
    if (!entry.rstRcvd.isEmpty()) { reports << tr("%1 received").arg(entry.rstRcvd); }
    put("reports", reports.join(QStringLiteral(", ")));
    put("grid", cell("grid"));
    put("county", m_contact->field(QStringLiteral("CNTY")).section(u',', -1).trimmed());
    put("zone", m_contact->field(QStringLiteral("CQZ")).trimmed());
    put("power", cell("watts").isEmpty() ? QString() : tr("%1 W").arg(cell("watts")));
    put("confirmed", cell("confirmed").isEmpty() ? tr("No") : tr("Yes, by %1").arg(cell("confirmed")));
    put("park", cell("park"));
    put("summit", cell("summit"));
    put("contest", cell("contest"));
    put("comment", cell("comment"));
    for (const char* const name : {"dates", "stations", "countries"}) { put(name, {}); }
    if (m_station->call() != entry.call.trimmed().toUpper()) {
        m_station->clear();
        m_station->setCall(entry.call);
    }
    m_station->type(QStringLiteral("GRIDSQUARE"), entry.gridSquare);
    refreshStation();
}

void ChosenContact::refreshStation()
{
    if (!m_contact) { return; }
    aim(m_map, *m_station, m_rotor);
    const auto put = [](QLabel* label, const QString& words) {
        setWords(label, words);
        label->setVisible(!words.isEmpty());
    };
    // What the contact says goes before what is known of the station today.
    const auto known = [this](const char* name) {
        const QString own = m_contact->field(QString::fromLatin1(name)).trimmed();
        return own.isEmpty() ? m_station->value(QString::fromLatin1(name)).trimmed() : own;
    };
    const QString country = ContactFields::derive(m_contact->entry).country;
    const QString band = LogFiles::cell(*m_contact, QStringLiteral("band"));
    const QString state = m_contact->field(QStringLiteral("STATE")).trimmed().toUpper();
    put(m_call, m_contact->entry.call.trimmed().toUpper());
    put(m_name, known("NAME"));
    put(m_country, country);
    CountryFlags::putBeside(m_country, country);
    QStringList place;
    for (const QString& part : {known("QTH"), known("STATE")}) {
        if (!part.isEmpty()) { place << part; }
    }
    put(m_place, place.join(QStringLiteral(", ")));
    put(m_verdict, m_contact->deletedAt.isValid() ? tr("This contact is in Deleted.")
        : m_first == u"country" ? tr("Your first contact with %1.").arg(country)
        : m_first == u"band"    ? tr("Your first contact with %1 on %2.").arg(country, band)
        : m_first == u"state"   ? tr("Your first contact with %1.").arg(ContactFields::usStates().value(state, state))
                                : m_station->sentence());
}

void ChosenContact::showMany(const Many& many)
{
    m_contact.reset();
    m_station->clear();
    const QLocale locale;
    const bool deleted = many.found > 0 && many.deleted == many.found;
    setButtons(many.found, deleted);
    m_details->setVisible(true);
    for (QWidget* const part : std::initializer_list<QWidget*>{m_beam, m_map, m_log}) { part->setVisible(false); }
    setWords(m_call, tr("%1 contacts").arg(locale.toString(many.found)));
    m_call->setVisible(true);
    for (QLabel* const label : {m_name, m_country, m_place}) { label->setVisible(false); }
    setWords(m_verdict, deleted ? tr("These contacts are in Deleted.") : QString());
    m_verdict->setVisible(deleted);
    for (auto it = m_rows.cbegin(); it != m_rows.cend(); ++it) {
        it->first->hide();
        it->second->hide();
    }
    const QString from = dateOf(many.from);
    const QString to = dateOf(many.to);
    put("dates", from == to ? from : tr("%1 to %2").arg(from, to));
    put("stations", locale.toString(many.calls.size()));
    put("countries", locale.toString(many.countries.size()));
    put("confirmed", tr("%1 of %2").arg(locale.toString(many.confirmed), locale.toString(many.found)));
}

} // namespace NereusSDR
