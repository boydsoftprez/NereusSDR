// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original map panel of the station logbook.
#include "MapPanel.h"

#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/SpotSourceHost.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/StyleConstants.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/SpotModel.h"
#include "models/logbook/LogbookAccess.h"

#include <QGuiApplication>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QShortcut>
#include <QTimeZone>
#include <QVBoxLayout>

#include <algorithm>

namespace NereusSDR {
namespace {

constexpr auto kSettings = "Logbook/Map/";
constexpr int kSettleMs = 250;
constexpr int kSpotsMs = 1000;
constexpr int kNightMs = 60 * 1000;
constexpr int kPlayMs = 110;
constexpr int kPlaySteps = 240; // A long log goes by several months at a time.
constexpr int kMostSpots = 400;
constexpr int kShortWords = 480; // Narrower than this the note says less.

bool isOn(const char* key, bool usual)
{
    return AppSettings::instance().value(QLatin1String(kSettings) + QLatin1String(key),
                                         usual ? QStringLiteral("True") : QStringLiteral("False")).toString() == "True";
}
void keep(const char* key, bool on)
{
    AppSettings::instance().setValue(QLatin1String(kSettings) + QLatin1String(key),
                                     on ? QStringLiteral("True") : QStringLiteral("False"));
}

QString lookOfButtons(QWidget* owner)
{
    return WorkspacePreview::lookQss(QString::fromLatin1(Style::kButtonStyle) + Style::darkPageDisabledRules(), owner)
        + Style::blueCheckedStyle();
}

QString stationKey(const SpotData& spot, QString& band, QString& group)
{
    band = ContactFields::bandOf(spot.rxFreqMhz);
    group = ContactFields::modeGroup(spot.mode, {});
    return spot.callsign.trimmed().toUpper() + u'|' + band + u'|' + group;
}

QString words(const LogContact& contact)
{
    const LogEntry& entry = contact.entry;
    const QString mode = entry.submode.isEmpty() ? entry.mode : entry.submode;
    return QStringList{entry.call, entry.band, mode, entry.timeOn.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm"))}
        .join(QStringLiteral("  "));
}

} // namespace

// The buttons in one row. Those that do not fit are in a menu at the end, so
// the panel can be narrow and nothing is out of reach.
class MapPanel::Strip final : public QWidget {
public:
    explicit Strip(QWidget* parent) : QWidget(parent), m_more(new QPushButton(MapPanel::tr("More ▾"), this))
    {
        m_more->setObjectName(QStringLiteral("mapMore"));
        m_more->setStyleSheet(lookOfButtons(m_more));
        m_menu = new QMenu(this);
        m_menu->setObjectName(QStringLiteral("mapMoreMenu"));
        m_menu->setToolTipsVisible(true);
        connect(m_menu, &QMenu::aboutToShow, this, [this] { fillMenu(); });
        connect(m_more, &QPushButton::clicked, this,
                [this] { m_menu->popup(m_more->mapToGlobal(QPoint(0, m_more->height()))); });
        setFixedHeight(m_more->sizeHint().height() + 2 * kAround);
    }
    void add(QPushButton* button, bool newGroup)
    {
        m_buttons.append({button, newGroup});
        place();
    }
    void place()
    {
        const auto end = [this](qsizetype many) {
            int x = kAround;
            for (qsizetype i = 0; i < many; ++i) {
                x += (i > 0 ? (m_buttons.at(i).newGroup ? kGroupGap : kGap) : 0) + m_buttons.at(i).button->sizeHint().width();
            }
            return x;
        };
        qsizetype fit = m_buttons.size();
        if (end(fit) + kAround > width()) {
            do { --fit; } while (fit > 0 && end(fit) + kGap + m_more->sizeHint().width() + kAround > width());
        }
        int x = kAround;
        for (qsizetype i = 0; i < m_buttons.size(); ++i) {
            QPushButton* const button = m_buttons.at(i).button;
            button->setVisible(i < fit);
            if (i >= fit) { continue; }
            x += i > 0 ? (m_buttons.at(i).newGroup ? kGroupGap : kGap) : 0;
            button->setGeometry(QRect(QPoint(x, kAround), button->sizeHint()));
            x += button->width();
        }
        m_fit = fit;
        m_more->setVisible(fit < m_buttons.size());
        m_more->setGeometry(QRect(QPoint(fit > 0 ? x + kGap : x, kAround), m_more->sizeHint()));
    }

protected:
    void resizeEvent(QResizeEvent*) override { place(); }

private:
    static constexpr int kAround = 5;
    static constexpr int kGap = 5;
    static constexpr int kGroupGap = 14;
    struct Item {
        QPushButton* button;
        bool newGroup;
    };
    void fillMenu()
    {
        m_menu->clear();
        for (qsizetype i = m_fit; i < m_buttons.size(); ++i) {
            QPushButton* const button = m_buttons.at(i).button;
            QAction* const action = m_menu->addAction(button->text());
            action->setObjectName(button->objectName());
            action->setCheckable(button->isCheckable());
            action->setChecked(button->isChecked());
            action->setEnabled(button->isEnabled());
            action->setToolTip(button->toolTip());
            connect(action, &QAction::triggered, button, [button] { button->click(); });
        }
    }

    QVector<Item> m_buttons;
    QPushButton* m_more;
    QMenu* m_menu;
    qsizetype m_fit{0};
};

MapPanel::MapPanel(LogbookAccess* logbook, SpotModel* spots, QWidget* parent, std::function<QDateTime()> now)
    : LogbookPanel(parent)
    , m_logbook(logbook)
    , m_spotModel(spots)
    , m_now(now ? std::move(now) : [] { return QDateTime::currentDateTimeUtc(); })
{
    setObjectName(QStringLiteral("logbookMap"));
    m_options.beam = isOn("BeamHeadings", false);
    m_options.paths = isOn("Paths", true);
    m_options.grids = isOn("GridSquares", false);
    m_options.night = isOn("DayAndNight", true);
    m_options.spots = isOn("Spots", true);
    m_options.byConfirmed = isOn("ColorByConfirmed", false);

    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    m_strip = new Strip(this);
    column->addWidget(m_strip);
    m_canvas = new MapCanvas(this);
    column->addWidget(m_canvas, 1);
    m_note = new QLabel(this);
    m_note->setObjectName(QStringLiteral("mapNote"));
    m_note->setTextFormat(Qt::PlainText);
    m_note->setWordWrap(true);
    m_note->setContentsMargins(8, 3, 8, 4);
    QFont small = m_note->font();
    small.setPixelSize(12);
    m_note->setFont(small);
    m_note->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QLabel { color: %1; background: transparent; }").arg(QLatin1String(Style::kTextSecondary)), m_note));
    column->addWidget(m_note);

    m_world = addButton(QStringLiteral("mapWorld"), tr("World"), tr("The whole world, with north at the top"));
    m_beam = addButton(QStringLiteral("mapBeam"), tr("Beam headings"), {});
    m_paths = addButton(QStringLiteral("mapPaths"), tr("Paths"), {});
    m_grids = addButton(QStringLiteral("mapGrids"), tr("Grid squares"),
                        tr("Grid squares you have worked: green when confirmed, blue when not"));
    m_night = addButton(QStringLiteral("mapNight"), tr("Day and night"),
                        tr("Where it is dark now or, with one contact chosen, where it was dark then"));
    m_spots = addButton(QStringLiteral("mapSpots"), tr("Spots"), tr("Stations that are on the air now"));
    m_colours = addButton(QStringLiteral("mapColors"), {}, {}, false);
    m_play = addButton(QStringLiteral("mapPlay"), {}, tr("Watch your log grow, month by month"), false);
    QPushButton* const reset = addButton(QStringLiteral("mapReset"), tr("Reset view"), tr("Back to the whole map"), false);
    showOptions();
    const auto place = [this](QPushButton* button, bool newGroup = false) { m_strip->add(button, newGroup); };
    place(m_world);
    place(m_beam);
    place(m_paths, true);
    for (QPushButton* const button : {m_grids, m_night, m_spots, m_colours, m_play, reset}) { place(button); }

    using Options = MapCanvas::Options;
    connect(m_world, &QPushButton::clicked, this, [this] { change([](Options& o) { o.beam = false; }); });
    connect(m_beam, &QPushButton::clicked, this, [this] { change([](Options& o) { o.beam = true; }); });
    connect(m_paths, &QPushButton::clicked, this, [this] { change([](Options& o) { o.paths = !o.paths; }); });
    connect(m_grids, &QPushButton::clicked, this, [this] { change([](Options& o) { o.grids = !o.grids; }); });
    connect(m_night, &QPushButton::clicked, this, [this] { change([](Options& o) { o.night = !o.night; }); });
    connect(m_spots, &QPushButton::clicked, this, [this] { change([](Options& o) { o.spots = !o.spots; }); });
    connect(m_colours, &QPushButton::clicked, this, [this] { change([](Options& o) { o.byConfirmed = !o.byConfirmed; }); });
    connect(m_play, &QPushButton::clicked, this, &MapPanel::togglePlay);
    connect(reset, &QPushButton::clicked, m_canvas, &MapCanvas::resetView);
    connect(m_canvas, &MapCanvas::placesClicked, this, &MapPanel::openPlaces);
    connect(m_canvas, &MapCanvas::spotClicked, this, &MapPanel::spotChosen);
    connect(m_canvas, &MapCanvas::emptyClicked, this, [this] {
        if (!m_chosen.isEmpty()) { choose({}); }
    });

    const auto once = [this](QTimer& timer, int ms, void (MapPanel::*then)()) {
        timer.setInterval(ms);
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, this, then);
    };
    once(m_loadTimer, kSettleMs, &MapPanel::load);
    once(m_spotTimer, kSpotsMs, &MapPanel::refreshSpots);
    m_nightTimer.setInterval(kNightMs);
    connect(&m_nightTimer, &QTimer::timeout, this, [this] { m_canvas->setNow(m_now()); });
    m_playTimer.setInterval(kPlayMs);
    connect(&m_playTimer, &QTimer::timeout, this, &MapPanel::playStep);

    if (logbook) {
        const auto changed = [this] {
            ++m_logState;
            m_stations.clear();
            if (!isVisible()) { return; }
            if (!m_loadTimer.isActive()) { m_loadTimer.start(); }
            if (m_options.spots && !m_spotTimer.isActive()) { m_spotTimer.start(); }
        };
        connect(logbook, &LogbookAccess::changed, this, changed);
        connect(logbook, &LogbookAccess::stateChanged, this, changed);
    }
    if (spots) {
        const auto changed = [this] {
            if (isVisible() && m_options.spots && !m_spotTimer.isActive()) { m_spotTimer.start(); }
        };
        connect(spots, &SpotModel::spotAdded, this, changed);
        connect(spots, &SpotModel::spotUpdated, this, changed);
        connect(spots, &SpotModel::spotRemoved, this, changed);
        connect(spots, &SpotModel::spotsCleared, this, changed);
        connect(spots, &SpotModel::spotsRefreshed, this, changed);
    }
    showNote();
}

MapPanel::~MapPanel() = default;

QString MapPanel::id() const { return QStringLiteral("map"); }
QString MapPanel::title() const { return LogbookLayouts::panelTitle(id()); }

QPushButton* MapPanel::addButton(const QString& name, const QString& words, const QString& tip, bool checkable)
{
    auto* button = new QPushButton(words, m_strip);
    button->setObjectName(name);
    button->setCheckable(checkable);
    button->setToolTip(tip);
    button->setStyleSheet(lookOfButtons(button));
    return button;
}

void MapPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    refreshHome();
    m_canvas->setNow(m_now());
    m_nightTimer.start();
    load();
    refreshSpots();
}

void MapPanel::hideEvent(QHideEvent* event)
{
    stopPlay();
    for (QTimer* const timer : {&m_nightTimer, &m_loadTimer, &m_spotTimer}) { timer->stop(); }
    LogbookPanel::hideEvent(event);
}

void MapPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    if ((event->size().width() < kShortWords) != (event->oldSize().width() < kShortWords)) { showNote(); }
}

// ---- what is shown ---------------------------------------------------------

void MapPanel::change(const std::function<void(MapCanvas::Options&)>& how)
{
    const bool hadSpots = m_options.spots;
    how(m_options);
    keep("BeamHeadings", m_options.beam);
    keep("Paths", m_options.paths);
    keep("GridSquares", m_options.grids);
    keep("DayAndNight", m_options.night);
    keep("Spots", m_options.spots);
    keep("ColorByConfirmed", m_options.byConfirmed);
    showOptions();
    if (m_options.spots && !hadSpots) { refreshSpots(); }
}

void MapPanel::showOptions()
{
    m_canvas->setOptions(m_options);
    const bool beam = m_options.beam && m_hasHome;
    m_world->setChecked(!beam);
    m_beam->setChecked(beam);
    m_beam->setEnabled(m_hasHome);
    m_paths->setChecked(m_options.paths && m_hasHome);
    m_paths->setEnabled(m_hasHome);
    const QString missing = tr("Needs your grid square");
    m_beam->setToolTip(m_hasHome ? tr("Your station in the middle, and every other one where the beam points") : missing);
    m_paths->setToolTip(m_hasHome ? tr("The shortest way to each station") : missing);
    m_grids->setChecked(m_options.grids);
    m_night->setChecked(m_options.night);
    m_spots->setChecked(m_options.spots);
    m_colours->setText(m_options.byConfirmed ? tr("Colored by confirmed") : tr("Colored by band"));
    m_colours->setToolTip(m_options.byConfirmed ? tr("Color the contacts by band") : tr("Color the contacts by whether they are confirmed"));
    m_play->setText(m_playTimer.isActive() ? tr("Stop") : tr("▶ Play my log"));
    m_play->setEnabled(!m_places.months.isEmpty());
    m_strip->place();
}

void MapPanel::refreshHome()
{
    const std::optional<GeoPosition> home = GreatCircle::fromMaidenhead(SpotSourceHost::freedvGridSquare());
    m_hasHome = home.has_value();
    m_canvas->setHome(home);
    showOptions();
    showNote();
}

void MapPanel::showNote()
{
    QStringList lines;
    const auto count = [](qint64 many) { return QLocale().toString(many); };
    if (!m_problem.isEmpty()) {
        lines << m_problem;
    } else if (m_known && m_places.total == 0) {
        lines << tr("No contacts to show.");
    }
    if (m_places.atCountry > 0) {
        lines << (m_places.atCountry == 1 ? tr("1 contact has no grid square. It is drawn hollow, at its country.")
                  : width() < kShortWords ? tr("%1 hollow: no grid square.").arg(count(m_places.atCountry))
                                          : tr("%1 contacts have no grid square. They are drawn hollow, at their country.").arg(count(m_places.atCountry)));
    }
    if (m_places.nowhere > 0) {
        lines << (m_places.nowhere == 1 ? tr("1 contact has no place to show.")
                                        : tr("%1 contacts have no place to show.").arg(count(m_places.nowhere)));
    }
    if (!m_hasHome) {
        lines << tr("Beam headings and paths need your grid square. Enter it in Tools > Spot Hub, Settings.");
    }
    m_note->setText(lines.join(u' '));
    m_note->setVisible(!lines.isEmpty());
}

// ---- contacts --------------------------------------------------------------

void MapPanel::showContacts(const LogFilter& filter)
{
    m_filter = filter;
    m_known = false;
    ++m_question;
    stopPlay();
    if (isVisible()) { load(); }
}

void MapPanel::load()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        m_asked = nullptr;
        take({}, tr("There is no logbook to show."));
        return;
    }
    if (m_asked == log) {
        m_again = true;
        return;
    }
    m_asked = log;
    struct Answer {
        LogPlaces places;
        QString problem;
    };
    log->ask<Answer>(this, [filter = m_filter](LogbookStore& store) {
        Answer answer;
        answer.places = store.places(filter);
        answer.problem = store.error();
        return answer;
    }, [this, log, question = m_question](const Answer& answer) {
        if (m_asked != log) { return; }
        m_asked = nullptr;
        if (question == m_question) { take(answer.places, answer.problem); }
        if (m_again) {
            m_again = false;
            load();
        }
    });
    readChosen();
}

void MapPanel::take(const LogPlaces& places, const QString& problem)
{
    m_places = places;
    m_problem = problem;
    m_known = true;
    m_canvas->setPlaces(places);
    if (places.months.isEmpty()) { stopPlay(); }
    showOptions();
    showNote();
}

void MapPanel::select(const QVector<QUuid>& contacts)
{
    m_chosen = contacts.first(std::min<qsizetype>(contacts.size(), kMostChosen));
    ++m_choice;
    readChosen();
}

void MapPanel::readChosen()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log || m_chosen.isEmpty()) {
        m_canvas->setChosen({});
        return;
    }
    using Marks = QVector<MapCanvas::Chosen>;
    log->ask<Marks>(this, [uids = m_chosen](LogbookStore& store) {
        Marks out;
        for (const QUuid& uid : uids) {
            const std::optional<LogContact> contact = store.contact(uid);
            if (!contact || contact->deletedAt.isValid()) { continue; }
            if (const auto place = ContactFields::placeOf(contact->entry)) {
                out.append({contact->entry.call, place->position, place->fromGrid, contact->entry.timeOn});
            }
        }
        return out;
    }, [this, choice = m_choice](const Marks& marks) {
        if (choice == m_choice) { m_canvas->setChosen(marks); }
    });
}

void MapPanel::choose(const QUuid& uid)
{
    select(uid.isNull() ? QVector<QUuid>() : QVector<QUuid>{uid});
    emit contactSelected(uid);
}

void MapPanel::openPlaces(const QStringList& places, const QPoint& globalAt)
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) { return; }
    qint64 total = 0;
    for (const LogPlace& row : m_places.rows) { total += places.contains(row.at) ? row.contacts : 0; }
    log->ask<QVector<LogContact>>(this, [filter = m_filter, places, length = m_places.gridLength](LogbookStore& store) {
        return store.contactsAt(filter, places, length, kMostListed);
    }, [this, total, globalAt, question = m_question](const QVector<LogContact>& contacts) {
        if (question != m_question || contacts.isEmpty() || !isVisible()) { return; }
        if (contacts.size() == 1) {
            choose(contacts.first().uid);
        } else {
            listContacts(contacts, total, globalAt);
        }
    });
}

void MapPanel::listContacts(const QVector<LogContact>& contacts, qint64 total, const QPoint& globalAt)
{
    auto* frame = new QFrame(this, Qt::Popup);
    frame->setObjectName(QStringLiteral("mapChoices"));
    frame->setAttribute(Qt::WA_DeleteOnClose);
    frame->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QFrame#mapChoices { background: %1; border: 1px solid %2; }"
                       "QLabel { color: %4; background: transparent; border: none; }"
                       "QListWidget { background: %1; color: %3; border: none; }"
                       "QListWidget::item:selected { background: %5; color: %6; }")
            .arg(Style::kPanelBg, Style::kBorder, Style::kTextPrimary, Style::kTextSecondary, Style::kBlueBg, Style::kBlueText),
        frame));
    auto* column = new QVBoxLayout(frame);
    column->setContentsMargins(6, 6, 6, 6);
    const QString all = QLocale().toString(std::max<qint64>(total, contacts.size()));
    auto* heading = new QLabel(total > contacts.size()
                                   ? tr("%1 contacts here. These are the newest %2.").arg(all, QLocale().toString(contacts.size()))
                                   : tr("%1 contacts here").arg(all), frame);
    heading->setTextFormat(Qt::PlainText);
    column->addWidget(heading);
    auto* list = new QListWidget(frame);
    list->setObjectName(QStringLiteral("mapChoiceList"));
    list->setAccessibleName(heading->text());
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    for (const LogContact& contact : contacts) {
        auto* item = new QListWidgetItem(words(contact), list);
        item->setData(Qt::UserRole, contact.uid);
    }
    list->setCurrentRow(0);
    column->addWidget(list);
    const QPointer<QFrame> open(frame);
    const auto pick = [this, list, open] {
        const QListWidgetItem* const item = list->currentItem();
        const QUuid uid = item ? item->data(Qt::UserRole).toUuid() : QUuid();
        if (open) { open->close(); }
        if (!uid.isNull()) { choose(uid); }
    };
    connect(list, &QListWidget::itemClicked, this, pick);
    for (const Qt::Key key : {Qt::Key_Return, Qt::Key_Enter}) {
        auto* shortcut = new QShortcut(key, frame);
        connect(shortcut, &QShortcut::activated, this, pick);
    }
    constexpr int kMostRows = 12;
    const int rows = static_cast<int>(std::min<qsizetype>(contacts.size(), kMostRows));
    list->setFixedSize(std::max(heading->sizeHint().width(), list->sizeHintForColumn(0) + 28), rows * list->sizeHintForRow(0) + 4);
    frame->adjustSize();
    // Beside the pointer, and on the screen it is on.
    QPoint at = globalAt + QPoint(8, 8);
    if (const QScreen* const screen = QGuiApplication::screenAt(globalAt)) {
        const QRect room = screen->availableGeometry();
        at.setX(std::max(room.left(), std::min(at.x(), room.right() - frame->width())));
        at.setY(std::max(room.top(), std::min(at.y(), room.bottom() - frame->height())));
    }
    frame->move(at);
    frame->show();
    list->setFocus();
}

// ---- spots -----------------------------------------------------------------

void MapPanel::refreshSpots()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!m_spotModel || !m_options.spots || m_askedSpots) { return; }
    struct Question {
        QString key, call, band, group;
    };
    QVector<Question> questions;
    QHash<QString, Station> kept;
    const QList<SpotData> spots = m_spotModel->spots().values();
    for (auto it = spots.crbegin(); it != spots.crend(); ++it) { // The newest first.
        const SpotData& spot = *it;
        Question question;
        question.key = stationKey(spot, question.band, question.group);
        question.call = spot.callsign.trimmed().toUpper();
        if (kept.contains(question.key)) { continue; }
        const auto known = m_stations.constFind(question.key);
        if (known == m_stations.cend()) { questions.append(question); }
        kept.insert(question.key, known == m_stations.cend() ? Station{} : *known);
        if (kept.size() >= kMostSpots) { break; }
    }
    if (questions.isEmpty() || !log) {
        m_stations = kept;
        placeSpots();
        return;
    }
    m_askedSpots = true;
    using Answers = QHash<QString, Station>;
    log->ask<Answers>(this, [questions](LogbookStore& store) {
        Answers out;
        for (const Question& question : questions) {
            LogEntry entry;
            entry.call = question.call;
            Station station;
            if (const auto place = ContactFields::placeOf(entry)) { station.position = place->position; }
            const WorkedStatus status = store.worked(question.call, question.band, question.group, {}, {});
            station.need = status.newCountry ? MapCanvas::Need::Country
                : status.newBand             ? MapCanvas::Need::Band
                : status.newMode             ? MapCanvas::Need::Mode
                : status.needQsl             ? MapCanvas::Need::Confirmation
                                             : MapCanvas::Need::None;
            out.insert(question.key, station);
        }
        return out;
    }, [this, kept, state = m_logState](const Answers& answers) {
        m_askedSpots = false;
        m_stations = kept;
        m_stations.insert(answers);
        placeSpots();
        if (state != m_logState) { // The log has changed since. Ask again.
            m_stations.clear();
            if (isVisible() && !m_spotTimer.isActive()) { m_spotTimer.start(); }
        }
    });
}

void MapPanel::placeSpots()
{
    QVector<MapCanvas::Spot> out;
    if (m_spotModel) {
        for (const SpotData& spot : m_spotModel->spots()) {
            QString band, group;
            const auto station = m_stations.constFind(stationKey(spot, band, group));
            if (station == m_stations.cend() || !station->position) { continue; }
            out.append({spot.index, *station->position,
                        QStringLiteral("%1  %2 %3").arg(spot.callsign, QString::number(spot.rxFreqMhz, 'f', 3), spot.mode).trimmed(),
                        station->need});
        }
    }
    m_canvas->setSpots(out);
}

// ---- replay ----------------------------------------------------------------

void MapPanel::togglePlay()
{
    if (m_playTimer.isActive()) {
        stopPlay();
        return;
    }
    if (m_places.months.isEmpty()) { return; }
    m_month = 0;
    const QDate first = m_places.months.first().first;
    const QDate last = m_places.months.last().first;
    const int months = (last.year() - first.year()) * 12 + last.month() - first.month() + 1;
    m_monthStep = std::max(1, (months + kPlaySteps - 1) / kPlaySteps);
    m_playTimer.start();
    showOptions();
    playStep();
}

void MapPanel::playStep()
{
    const QDate first = m_places.months.isEmpty() ? QDate() : m_places.months.first().first;
    const QDate next = first.addMonths(m_month + m_monthStep);
    if (!first.isValid() || first.addMonths(m_month) > m_places.months.last().first) {
        stopPlay();
        return;
    }
    const qint64 until = QDateTime(next, QTime(0, 0), QTimeZone::utc()).toSecsSinceEpoch() - 1;
    qint64 contacts = 0;
    for (const auto& [month, many] : std::as_const(m_places.months)) { contacts += month < next ? many : 0; }
    const auto countries = std::upper_bound(m_places.newCountries.cbegin(), m_places.newCountries.cend(), until)
        - m_places.newCountries.cbegin();
    m_canvas->setReplay(until, tr("%1  ·  %2  ·  %3")
        .arg(next.addDays(-1).toString(QStringLiteral("yyyy-MM")),
             contacts == 1 ? tr("1 contact") : tr("%1 contacts").arg(QLocale().toString(contacts)),
             countries == 1 ? tr("1 country") : tr("%1 countries").arg(countries)));
    m_month += m_monthStep;
}

void MapPanel::stopPlay()
{
    m_playTimer.stop();
    m_canvas->setReplay(std::nullopt);
    showOptions();
}

} // namespace NereusSDR
