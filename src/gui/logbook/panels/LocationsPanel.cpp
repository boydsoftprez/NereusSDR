// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Station locations panel of the station logbook.
#include "LocationsPanel.h"

#include "core/AppSettings.h"
#include "core/logbook/ContactFields.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/PanelTable.h"
#include "gui/logbook/ServiceStates.h"
#include "models/logbook/LogbookAccess.h"
#include "models/logbook/StationPlaces.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLineEdit>
#include <QLocale>
#include <QScrollArea>
#include <QUuid>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <tuple>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr auto kDoNotSend = "doNotSend";

QString stationName(const QJsonArray& stations, int id)
{
    for (const QJsonValue& value : stations) {
        if (value.toObject().value("id").toInt() == id) { return value.toObject().value("name").toString(); }
    }
    return {};
}

} // namespace

// ---- One location

LocationEditor::LocationEditor(StationPlaces* places, const QJsonObject& place, const QString& cannotRemove, QWidget* parent)
    : QDialog(parent), m_places(places), m_place(place)
{
    const bool isNew = place.value("id").toString().isEmpty();
    setObjectName(QStringLiteral("locationEditor"));
    setWindowTitle(isNew ? tr("Add a location") : tr("Edit a location"));
    setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QDialog#locationEditor { background: %1; }").arg(Style::kAppBg), this));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(16, 12, 16, 12);
    column->setSpacing(6);
    QLabel* const title = makeLabel(QStringLiteral("locationTitle"), 18, Style::kTextPrimary, this, true);
    title->setText(windowTitle());
    column->addWidget(title);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(3);
    grid->setColumnStretch(1, 1);
    grid->setColumnMinimumWidth(1, 260);
    int row = 0;
    const auto label = [&](const QString& words, QWidget* buddy) {
        QLabel* const out = makeLabel(QStringLiteral("locationLabel"), 12, Style::kTextSecondary, this);
        out->setText(words);
        out->setBuddy(buddy);
        buddy->setAccessibleName(words);
        grid->addWidget(out, row, 0);
        grid->addWidget(buddy, row, 1);
    };
    for (const auto& [name, words, hint] : {std::tuple{"name", tr("Name"), tr("Home, the club, the cabin")},
                                            {"callsign", tr("Callsign"), QString()}, {"grid", tr("Grid square"), tr("EM85 or EM85RV")},
                                            {"watts", tr("Watts"), QString()}, {"antenna", tr("Antenna"), QString()}}) {
        auto* edit = new QLineEdit(this);
        edit->setObjectName(QStringLiteral("location_") + QLatin1String(name));
        dressField(edit);
        edit->setPlaceholderText(hint);
        const QJsonValue value = place.value(QLatin1StringView(name));
        edit->setText(value.isDouble() ? (value.toDouble() > 0 ? QString::number(value.toDouble()) : QString()) : value.toString());
        label(words, edit);
        ++row;
        QLabel* const problem = makeLabel(QStringLiteral("locationProblem_") + QLatin1String(name), 12, Style::kRedBorder, this);
        problem->setWordWrap(true);
        problem->hide();
        grid->addWidget(problem, row++, 1);
        m_edits.insert(QLatin1String(name), edit);
        m_problems.insert(QLatin1String(name), problem);
        connect(edit, &QLineEdit::textEdited, this, [this, field = QString::fromLatin1(name)] { say(field, {}); });
    }
    m_wavelog = new QComboBox(this);
    m_wavelog->setObjectName(QStringLiteral("location_wavelog"));
    m_wavelog->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), m_wavelog));
    m_wavelog->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    label(tr("Wavelog location"), m_wavelog);
    m_wavelogWords = makeLabel(QStringLiteral("locationWavelogWords"), 12, Style::kTextSecondary, this);
    m_wavelogWords->setWordWrap(true);
    grid->addWidget(m_wavelogWords, ++row, 1);
    column->addLayout(grid);
    m_message = makeLabel(QStringLiteral("locationMessage"), 12, Style::kAmberText, this);
    m_message->setWordWrap(true);
    m_message->hide();
    column->addWidget(m_message);
    column->addStretch(1);
    auto* buttons = new QHBoxLayout;
    m_save = makeButton(QStringLiteral("locationSave"), tr("Save"), this, true);
    m_save->setDefault(true);
    connect(m_save, &QPushButton::clicked, this, &LocationEditor::save);
    m_cancel = makeButton(QStringLiteral("locationCancel"), tr("Cancel"), this);
    m_cancel->setAutoDefault(false);
    connect(m_cancel, &QPushButton::clicked, this, &LocationEditor::reject);
    buttons->addWidget(m_save);
    buttons->addWidget(m_cancel);
    buttons->addStretch(1);
    m_remove = makeButton(QStringLiteral("locationRemove"), tr("Remove"), this);
    m_remove->setAutoDefault(false);
    const QString stays = isNew ? tr("It is not saved") : cannotRemove;
    m_remove->setEnabled(stays.isEmpty());
    if (!stays.isEmpty() && !isNew) {
        QLabel* const why = makeLabel(QStringLiteral("locationStays"), 12, Style::kTextSecondary, this);
        why->setText(stays);
        buttons->addWidget(why);
    }
    m_remove->setToolTip(stays);
    connect(m_remove, &QPushButton::clicked, this, [this] {
        if (!m_places) { return; }
        m_remove->setEnabled(false);
        m_places->remove(m_place.value("id").toString(), [self = QPointer<LocationEditor>(this)](const QString& reason) {
            if (!self) { return; }
            if (!reason.isEmpty()) {
                self->m_remove->setEnabled(true);
                self->say({}, reason);
                return;
            }
            emit self->removed(self->m_place.value("name").toString());
            self->accept();
        });
    });
    buttons->addWidget(m_remove);
    column->addLayout(buttons);
    setWavelog({}, {}, tr("Asking Wavelog…"));
}

void LocationEditor::setWavelog(const QJsonArray& stations, const QJsonValue& now, const QString& problem)
{
    m_wavelog->clear();
    m_wavelog->addItem(tr("Not chosen"), 0);
    m_wavelog->addItem(tr("Do not send to Wavelog"), QLatin1String(kDoNotSend));
    for (const QJsonValue& value : stations) {
        const QJsonObject one = value.toObject();
        QStringList words{one.value("name").toString(), one.value("callsign").toString(), one.value("grid").toString()};
        words.removeAll(QString());
        m_wavelog->addItem(words.join(QStringLiteral(" · ")), one.value("id").toInt());
    }
    const QVariant wanted = now.isString() ? QVariant(now.toString()) : QVariant(now.toInt());
    m_wavelog->setCurrentIndex(std::max(0, m_wavelog->findData(wanted)));
    m_wavelog->setProperty("was", m_wavelog->currentData());
    m_wavelog->setEnabled(problem.isEmpty());
    setWords(m_wavelogWords, problem);
    m_wavelogWords->setVisible(!problem.isEmpty());
}

void LocationEditor::say(const QString& field, const QString& words)
{
    QLabel* const label = m_problems.value(field, m_message);
    setWords(label, words);
    label->setVisible(!words.isEmpty());
    if (QLineEdit* const edit = m_edits.value(field)) {
        edit->setAccessibleDescription(words);
        if (!words.isEmpty()) { edit->setFocus(); }
    }
    if (layout()->hasHeightForWidth()) { resize(width(), std::max(height(), layout()->totalHeightForWidth(width()))); }
}

void LocationEditor::reject()
{
    if (!m_saving) { QDialog::reject(); }
}

void LocationEditor::save()
{
    if (!m_places) { return; }
    for (const QString& field : m_problems.keys()) { say(field, {}); }
    say({}, {});
    QJsonObject place = m_place;
    for (auto it = m_edits.cbegin(); it != m_edits.cend(); ++it) { place.insert(it.key(), it.value()->text().simplified()); }
    place.insert("callsign", place.value("callsign").toString().toUpper());
    place.insert("grid", place.value("grid").toString().toUpper());
    if (const auto problem = ContactFields::findLocationProblem(place)) {
        say(problem->field, problem->words);
        return;
    }
    const QString watts = place.value("watts").toString().replace(u',', u'.');
    bool number = false;
    const double power = watts.toDouble(&number);
    if (!watts.isEmpty() && (!number || power < 0)) {
        say(QStringLiteral("watts"), tr("%1 is not a number of watts.").arg(watts));
        return;
    }
    place.insert("watts", watts.isEmpty() ? 0.0 : power);
    if (place.value("id").toString().isEmpty()) { place.insert("id", QUuid::createUuid().toString(QUuid::WithoutBraces)); }
    const auto setSaving = [](LocationEditor* editor, bool on) {
        editor->m_saving = on;
        editor->m_save->setEnabled(!on);
        editor->m_cancel->setEnabled(!on);
        editor->m_cancel->setToolTip(on ? tr("The location is being saved") : QString());
    };
    setSaving(this, true);
    m_places->save(place, [self = QPointer<LocationEditor>(this), place, setSaving](const QString& reason) {
        if (!self) { return; }
        setSaving(self, false);
        if (!reason.isEmpty()) {
            self->say({}, reason);
            return;
        }
        const QVariant chosen = self->m_wavelog->currentData();
        const bool changed = self->m_wavelog->isEnabled() && chosen != self->m_wavelog->property("was");
        const QJsonValue wavelog = chosen.typeId() == QMetaType::QString ? QJsonValue(chosen.toString())
            : chosen.toInt() > 0                                        ? QJsonValue(chosen.toInt())
                                                                        : QJsonValue(QJsonValue::Null);
        emit self->saved(place, changed, wavelog);
        self->accept();
    });
}

// ---- The panel

QString LocationsPanel::title() const { return LogbookLayouts::panelTitle(id()); }

LocationsPanel::LocationsPanel(LogbookAccess* logbook, StationPlaces* places, QWidget* parent)
    : LogbookPanel(parent), m_logbook(logbook), m_places(places), m_changer(new LogChanger(logbook, this)),
      m_services(new ServiceStates(logbook, {QStringLiteral("wavelog")}, this))
{
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto* area = new QScrollArea(this);
    area->setObjectName(QStringLiteral("locationsScroll"));
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setStyleSheet(QStringLiteral("QScrollArea#locationsScroll, QWidget#locationsPage { background: transparent; }"));
    auto* page = new QWidget;
    page->setObjectName(QStringLiteral("locationsPage"));
    area->setWidget(page);
    outer->addWidget(area, 1);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(8, 8, 8, 8);
    column->setSpacing(8);
    QLabel* const words = makeLabel(QStringLiteral("locationsWords"), 12, Style::kTextSecondary, page);
    words->setText(tr("Each contact is stamped with the place you made it. Beam headings and distances follow the place you pick."));
    words->setWordWrap(true);
    column->addWidget(words);
    m_empty = makeLabel(QStringLiteral("locationsEmpty"), 12, Style::kTextPrimary, page);
    m_empty->setWordWrap(true);
    m_empty->setText(tr("No locations saved. Add the place you log from, and new contacts carry its callsign and grid."));
    column->addWidget(m_empty);
    m_cards = new QVBoxLayout;
    m_cards->setSpacing(8);
    column->addLayout(m_cards);
    m_add = makeButton(QStringLiteral("locationAdd"), tr("Add a location…"), page, true);
    connect(m_add, &QPushButton::clicked, this, [this] {
        const AppSettings& settings = AppSettings::instance();
        QString call = settings.value(QStringLiteral("User/Callsign")).toString();
        if (call.isEmpty()) { call = settings.value(QStringLiteral("StationCallsign")).toString(); }
        // The first one is nearly always the station itself.
        edit(m_places && m_places->all().isEmpty()
                 ? QJsonObject{{"name", tr("Home")}, {"callsign", call}, {"grid", settings.value(QStringLiteral("User/GridSquare")).toString()}}
                 : QJsonObject{{"callsign", call}});
    });
    column->addWidget(m_add, 0, Qt::AlignLeft);
    m_problem = makeLabel(QStringLiteral("locationsProblem"), 12, Style::kAmberText, page);
    m_problem->setWordWrap(true);
    column->addWidget(m_problem);
    column->addStretch(1);
    m_said = new UndoBar(QStringLiteral("locationsSaid"), this);
    outer->addWidget(m_said);

    if (places) { connect(places, &StationPlaces::changed, this, &LocationsPanel::refresh); }
    connect(m_services, &ServiceStates::changed, this, [this] {
        if (isVisible()) { askWavelog(); }
        refresh();
    });
    refresh();
}

void LocationsPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    m_wavelogAsked = false;
    if (m_places) { m_places->refresh(); }
    m_services->refresh();
    askWavelog();
}

void LocationsPanel::showChosen(const QVector<QUuid>& contacts)
{
    m_chosen = contacts;
    refresh();
}

QString LocationsPanel::wavelogProblem() const
{
    if (!m_logbook || m_logbook->state() != LogbookAccess::State::Ready) { return m_logbook ? m_logbook->unavailableReason() : QString(); }
    const QJsonObject state = m_services->of(QStringLiteral("wavelog"));
    if (state.isEmpty() || state.value("state").toString() == "off") { return tr("Wavelog is not set up on this Core."); }
    return m_wavelogKnown ? QString() : m_wavelogProblem.isEmpty() ? tr("Asking Wavelog…") : m_wavelogProblem;
}

// Once each time the panel is shown, as the Core has to ask Wavelog.
void LocationsPanel::askWavelog()
{
    const QString state = m_services->of(QStringLiteral("wavelog")).value("state").toString();
    if (m_wavelogAsked || !m_logbook || m_logbook->state() != LogbookAccess::State::Ready || state.isEmpty() || state == "off") { return; }
    m_wavelogAsked = true;
    m_logbook->ask({{"type", "service"}, {"service", "wavelog"}, {"do", "locations"}},
                   [self = QPointer<LocationsPanel>(this)](const QJsonObject& answer) {
        if (!self) { return; }
        self->m_wavelogKnown = answer.value("ok").toBool();
        self->m_wavelogProblem = answer.value("reason").toString();
        if (self->m_wavelogKnown) {
            self->m_stations = answer.value("stations").toArray();
            self->m_map.clear();
            for (const QJsonValue& value : answer.value("locations").toArray()) {
                const QJsonObject one = value.toObject();
                self->m_map.insert(one.value("id").toString(), one.value("wavelog"));
            }
        }
        self->refresh();
    });
}

void LocationsPanel::refresh()
{
    while (m_cards->count() > 0) {
        const std::unique_ptr<QLayoutItem> item(m_cards->takeAt(0));
        if (QWidget* const card = item->widget()) {
            card->hide();
            card->deleteLater();
        }
    }
    const QVector<QJsonObject> all = m_places ? m_places->all() : QVector<QJsonObject>();
    for (const QJsonObject& place : all) { m_cards->addWidget(makeCard(place)); }
    m_empty->setVisible(all.isEmpty());
    const QString problem = m_places ? m_places->problem() : tr("There is no logbook in this window.");
    m_add->setEnabled(problem.isEmpty());
    m_add->setToolTip(problem);
    setWords(m_problem, problem);
    m_problem->setVisible(!problem.isEmpty());
}

QWidget* LocationsPanel::makeCard(const QJsonObject& place)
{
    const QString id = place.value("id").toString();
    const QString name = place.value("name").toString();
    const bool inUse = m_places->inUse() == id;
    auto* card = new QWidget(this);
    card->setObjectName(QStringLiteral("location"));
    card->setAttribute(Qt::WA_StyledBackground);
    card->setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QWidget#location { background: %1; border: 1px solid %2; border-radius: 4px; }")
                                                      .arg(Style::kInsetBg, inUse ? Style::kAccent : Style::kInsetBorder), card));
    auto* column = new QVBoxLayout(card);
    column->setContentsMargins(11, 9, 11, 9);
    column->setSpacing(5);
    auto* top = new QHBoxLayout;
    QLabel* const title = makeLabel(QStringLiteral("locationName"), 15, Style::kTextPrimary, card, true);
    title->setText(name);
    title->setWordWrap(true);
    top->addWidget(title, 1);
    if (inUse) {
        QLabel* const here = makeLabel(QStringLiteral("locationInUse"), 12, Style::kGreenText, card, true);
        here->setText(tr("Logging from here"));
        top->addWidget(here);
    } else {
        QPushButton* const use = makeButton(QStringLiteral("locationUse"), tr("Log from here"), card);
        connect(use, &QPushButton::clicked, this, [this, id, place] {
            // This card goes with the change.
            QMetaObject::invokeMethod(this, [this, id, place] {
                m_places->use(id);
                m_said->say(tr("New contacts are now logged from %1.").arg(StationPlaces::inWords(place)));
            }, Qt::QueuedConnection);
        });
        top->addWidget(use);
    }
    column->addLayout(top);
    const double watts = place.value("watts").toDouble();
    QStringList about{place.value("callsign").toString().toUpper(), place.value("grid").toString().toUpper(),
                      watts > 0 ? tr("%1 W").arg(watts) : QString(), place.value("antenna").toString(), place.value("park").toString(),
                      place.value("summit").toString()};
    about.removeAll(QString());
    QLabel* const line = makeLabel(QStringLiteral("locationAbout"), 12, Style::kTextPrimary, card);
    line->setText(about.join(QStringLiteral(" · ")));
    line->setWordWrap(true);
    column->addWidget(line);
    QStringList counts;
    if (m_wavelogKnown && wavelogProblem().isEmpty()) {
        const QJsonValue there = m_map.value(id);
        const QString station = stationName(m_stations, there.toInt());
        counts << (there.toString() == QLatin1String(kDoNotSend) ? tr("Not sent to Wavelog")
                   : !station.isEmpty()                          ? tr("Goes to “%1” in Wavelog").arg(station)
                                                                 : tr("No Wavelog location chosen"));
    }
    const QJsonValue contacts = place.value("contacts");
    if (contacts.isDouble()) { counts << contactsInWords(contacts.toInteger()); }
    if (!counts.isEmpty()) {
        QLabel* const more = makeLabel(QStringLiteral("locationCounts"), 12, Style::kTextSecondary, card);
        more->setText(counts.join(QStringLiteral(" · ")));
        more->setWordWrap(true);
        column->addWidget(more);
    }
    auto* row = new QWidget(card);
    auto* buttons = new FlowLayout(row, 5);
    QPushButton* const show = makeButton(QStringLiteral("locationShow"), tr("Show contacts"), row);
    connect(show, &QPushButton::clicked, this, [this, id] {
        LogFilter filter;
        filter.locations = {id};
        emit contactsWanted(filter);
    });
    buttons->addWidget(show);
    QPushButton* const change = makeButton(QStringLiteral("locationEdit"), tr("Edit…"), row);
    change->setEnabled(m_places->problem().isEmpty());
    change->setToolTip(m_places->problem());
    connect(change, &QPushButton::clicked, this, [this, place] { edit(place); });
    buttons->addWidget(change);
    QPushButton* const move = makeButton(QStringLiteral("locationMove"),
                                         m_chosen.isEmpty() ? tr("Move contacts here") : tr("Move %1 here").arg(contactsInWords(m_chosen.size())), row);
    const QString cannot = m_chosen.isEmpty() ? tr("Select contacts in the log first") : m_changer->isBusy() ? tr("Moving contacts…") : QString();
    move->setEnabled(cannot.isEmpty());
    connect(move, &QPushButton::clicked, this, [this, place] { moveHere(place); });
    buttons->addWidget(move);
    if (!cannot.isEmpty()) {
        QLabel* const why = makeLabel(QStringLiteral("locationMoveWhy"), 12, Style::kTextSecondary, row);
        why->setText(cannot);
        why->setMinimumHeight(change->sizeHint().height()); // On one line with the buttons.
        buttons->addWidget(why);
    }
    column->addWidget(row);
    return card;
}

void LocationsPanel::edit(const QJsonObject& place)
{
    const QString id = place.value("id").toString();
    const QString stays = !id.isEmpty() && m_places->inUse() == id ? tr("You are logging from here")
        : place.value("contacts").toInteger() > 0                 ? tr("It has contacts")
                                                                  : QString();
    auto* editor = new LocationEditor(m_places, place, stays, this);
    editor->setAttribute(Qt::WA_DeleteOnClose);
    editor->setWavelog(m_stations, m_map.value(id), wavelogProblem());
    connect(editor, &LocationEditor::removed, this, [this](const QString& name) { m_said->say(tr("Removed %1.").arg(name)); });
    connect(editor, &LocationEditor::saved, this, [this](const QJsonObject& saved, bool changed, const QJsonValue& wavelog) {
        m_said->say(tr("Saved %1.").arg(StationPlaces::inWords(saved)));
        if (!changed || !m_logbook) { return; }
        const QString id = saved.value("id").toString();
        m_logbook->ask({{"type", "service"}, {"service", "wavelog"}, {"do", "mapLocations"}, {"map", QJsonObject{{id, wavelog}}}},
                       [self = QPointer<LocationsPanel>(this), id, wavelog](const QJsonObject& answer) {
            if (!self) { return; }
            if (answer.value("ok").toBool()) {
                self->m_map.insert(id, wavelog);
            } else {
                self->m_said->say(tr("The location is saved, but not where it goes in Wavelog. %1").arg(answer.value("reason").toString()));
            }
            self->refresh();
        });
    });
    editor->open();
}

void LocationsPanel::moveHere(const QJsonObject& place)
{
    LogChanger::Job job;
    job.contacts = m_chosen;
    job.fields = StationPlaces::fieldsOf(place);
    job.title = tr("Moved %1 to %2").arg(contactsInWords(m_chosen.size()), place.value("name").toString());
    job.said = [name = place.value("name").toString()](const LogChanger::Outcome& outcome) {
        QStringList words;
        if (outcome.done > 0) { words << tr("Moved %1 to %2.").arg(partInWords(outcome.done, outcome.asked), name); }
        if (!outcome.problem.isEmpty()) { words << outcome.problem; }
        return words.isEmpty() ? tr("They are already at %1.").arg(name) : words.join(u' ');
    };
    m_changer->run(job, [this](const LogChanger::Outcome& outcome) {
        const QUuid group = outcome.group;
        m_said->say(outcome.words,
                    outcome.done == 0 ? std::function<void()>() : [this, group] {
            m_logbook->undo(group, [self = QPointer<LocationsPanel>(this)](const ApplyResult& result) {
                if (!self) { return; }
                const bool done = result.status == ApplyResult::Status::Applied || result.status == ApplyResult::Status::AlreadyApplied;
                self->m_said->say(done ? tr("Undone.") : result.reason);
                if (self->m_places) { self->m_places->refresh(); }
            });
        });
        if (m_places) { m_places->refresh(); }
        refresh();
    });
    QMetaObject::invokeMethod(this, &LocationsPanel::refresh, Qt::QueuedConnection);
}

} // namespace NereusSDR
