// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "ParksPanel.h"

#include "core/AppSettings.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/ActivationInProgress.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LiveSpots.h"
#include "models/logbook/PlaceNames.h"

#include <QAbstractButton>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QMetaMethod>
#include <QPainter>
#include <QPointer>
#include <QSaveFile>
#include <QScrollArea>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr auto kShowKey = "Logbook/Parks/Show";
constexpr auto kFolderKey = "Logbook/Parks/Folder";
constexpr int kMostSpots = 30;
constexpr int kMostChips = 12;
constexpr int kRowHeight = 46;

QString number(int value) { return QLocale().toString(value); }

QString contactsInWords(int count)
{
    return count == 1 ? ParksPanel::tr("1 contact") : ParksPanel::tr("%1 contacts").arg(number(count));
}

QString dayWords(const QDate& date) { return QLocale().toString(date, QStringLiteral("d MMM yyyy")); }

QString timeWords(const QDateTime& at)
{
    return ParksPanel::tr("%1 UTC").arg(QLocale().toString(at.toUTC(), QStringLiteral("d MMM yyyy, HH:mm")));
}

QFrame* makeBox(const QString& name, QWidget* parent)
{
    auto* box = new QFrame(parent);
    box->setObjectName(name);
    box->setStyleSheet(QStringLiteral("QFrame#%1 { border: 1px solid %2; border-radius: 4px; }")
                           .arg(name, colour(Style::kBorder, "border").name()));
    return box;
}

QColor newTone() { return WorkspacePreview::statusColour(QColor(QLatin1String(Style::kAmberText)), "warn"); }

} // namespace

// One station on the air. A button, so that the keyboard reaches it too.
class ParksPanel::SpotRow final : public QAbstractButton {
public:
    SpotRow(const RankedSpot& spot, const QString& place, const QString& tag, bool isNew, QWidget* parent)
        : QAbstractButton(parent), m_spot(spot), m_place(place), m_tag(tag), m_new(isNew)
    {
        setObjectName(QStringLiteral("parkSpot"));
        setMinimumHeight(kRowHeight);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        const QString said = ParksPanel::tr("%1 at %2, %3 %4. %5.").arg(spot.call, place, spotMhz(spot.hz), spot.mode, tag);
        setText(said);
        setAccessibleName(said);
        // The name is not from here, so nothing in it counts as HTML.
        setToolTip(QStringLiteral("<qt>%1<br>%2</qt>").arg(said.toHtmlEscaped(),
            ParksPanel::tr("Tunes to %1 and fills in the callsign").arg(spot.call).toHtmlEscaped()));
    }
    QSize sizeHint() const override { return {200, kRowHeight}; }

protected:
    void enterEvent(QEnterEvent* event) override
    {
        QAbstractButton::enterEvent(event);
        update();
    }
    void leaveEvent(QEvent* event) override
    {
        QAbstractButton::leaveEvent(event);
        update();
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool over = underMouse() || hasFocus();
        p.setPen(colour(over ? Style::kAccent : Style::kBorderSubtle, over ? "accent" : "border"));
        p.setBrush(colour(Style::kPanelBg, "panel"));
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
        const auto sized = [this](int px, bool bold) {
            QFont out = font();
            out.setPixelSize(px);
            out.setWeight(bold ? QFont::Bold : QFont::Normal);
            return out;
        };
        QRect in = rect().adjusted(9, 4, -8, -4);
        const QFont tagFont = sized(12, false);
        const QColor quiet = colour(Style::kTextSecondary, "text-secondary");
        const QRect tag(in.right() - QFontMetrics(tagFont).horizontalAdvance(m_tag) - 12, in.center().y() - 10,
                        QFontMetrics(tagFont).horizontalAdvance(m_tag) + 12, 21);
        p.setPen(m_new ? newTone() : quiet);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(tag).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3);
        p.setFont(tagFont);
        p.drawText(tag, Qt::AlignCenter, m_tag);
        in.setRight(tag.left() - 8);
        const QRect top(in.left(), in.top(), in.width(), in.height() / 2);
        const QRect under(in.left(), top.bottom() + 1, in.width(), in.height() / 2);
        p.setFont(sized(14, true));
        p.setPen(colour(Style::kAccent, "accent"));
        p.drawText(top, Qt::AlignLeft | Qt::AlignVCenter, m_spot.call);
        const int used = p.fontMetrics().horizontalAdvance(m_spot.call) + 8;
        const QRect rest = top.adjusted(used, 0, 0, 0);
        p.setFont(sized(13, false));
        p.setPen(colour(Style::kTextPrimary, "text-primary"));
        if (rest.width() > 0) {
            p.drawText(rest, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(m_place, Qt::ElideRight, rest.width()));
        }
        p.setFont(Workspace::monoFont(font(), 11));
        p.setPen(quiet);
        p.drawText(under, Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(spotMhz(m_spot.hz) + u' ' + m_spot.mode, Qt::ElideRight, under.width()));
    }

private:
    const RankedSpot m_spot;
    const QString m_place, m_tag;
    const bool m_new;
};

ParksPanel::ParksPanel(LiveSpots* spots, ContactInProgress* contact, GoToSpot go, QWidget* parent)
    : LogbookPanel(parent), m_spots(spots), m_contact(contact), m_activation(contact->activation()), m_go(std::move(go))
{
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->viewport()->setAutoFillBackground(false);
    auto* inside = new QWidget(scroll);
    inside->setAutoFillBackground(false);
    auto* column = new QVBoxLayout(inside);
    column->setContentsMargins(10, 8, 10, 8);
    column->setSpacing(8);

    auto* which = new QHBoxLayout;
    which->setSpacing(6);
    m_parks = makeButton(QStringLiteral("showParks"), tr("Parks (POTA)"), inside);
    m_summits = makeButton(QStringLiteral("showSummits"), tr("Summits (SOTA)"), inside);
    for (QPushButton* const button : {m_parks, m_summits}) {
        button->setCheckable(true);
        which->addWidget(button);
    }
    which->addStretch();
    column->addLayout(which);
    connect(m_parks, &QPushButton::clicked, this, [this] { showProgram(Program::Pota); });
    connect(m_summits, &QPushButton::clicked, this, [this] { showProgram(Program::Sota); });

    auto* figures = new QHBoxLayout;
    figures->setSpacing(6);
    for (const char* name : {"placesHunted", "placeContacts", "bothPlaces"}) {
        const QString key = QString::fromLatin1(name);
        QFrame* const box = makeBox(key + QStringLiteral("Box"), inside);
        auto* in = new QVBoxLayout(box);
        in->setContentsMargins(8, 3, 4, 4);
        in->setSpacing(0);
        QLabel* const value = makeLabel(key, 18, kCallColour, box, true, true);
        QLabel* const words = makeLabel(key + QStringLiteral("Title"), 11, Style::kTextSecondary, box);
        words->setWordWrap(true); // At the narrowest.
        in->addWidget(value);
        in->addWidget(words, 1);
        figures->addWidget(box, 1);
        m_figures.insert(value->objectName(), value);
        m_figures.insert(words->objectName(), words);
    }
    column->addLayout(figures);

    m_said = makeLabel(QStringLiteral("parksSaid"), 12, Style::kAmberText, inside);
    m_said->setWordWrap(true);
    m_said->hide();
    column->addWidget(m_said);
    m_start = makeStart();
    column->addWidget(m_start);
    m_running = makeRunning();
    column->addWidget(m_running);

    auto* theirs = new QHBoxLayout;
    theirs->setSpacing(8);
    m_theirsTitle = makeLabel(QStringLiteral("theirPlaceTitle"), 12, Style::kTextSecondary, inside);
    theirs->addWidget(m_theirsTitle);
    m_theirs = makeField(QStringLiteral("theirPlace"), {}, inside);
    m_theirsTitle->setBuddy(m_theirs);
    theirs->addWidget(m_theirs, 1);
    column->addLayout(theirs);
    m_theirsWords = makeLabel(QStringLiteral("theirPlaceWords"), 12, Style::kTextSecondary, inside);
    m_theirsWords->setWordWrap(true);
    column->addWidget(m_theirsWords);
    connect(m_theirs, &QLineEdit::textEdited, this, [this](const QString& text) {
        m_contact->type(m_program == Program::Pota ? QStringLiteral("POTA_REF") : QStringLiteral("SOTA_REF"),
                        Activations::reference(m_program, text));
        showTheirs();
    });
    // What was not a whole reference was not logged, and is not for the next one.
    connect(contact, &ContactInProgress::logged, m_theirs, &QLineEdit::clear);

    m_onAir = makeLabel(QStringLiteral("parksOnAirTitle"), 13, Style::kTextPrimary, inside, true);
    column->addWidget(m_onAir);
    m_rows = new QVBoxLayout;
    m_rows->setSpacing(4);
    column->addLayout(m_rows);
    m_onAirWords = makeLabel(QStringLiteral("parksOnAirWords"), 12, Style::kTextSecondary, inside);
    m_onAirWords->setWordWrap(true);
    column->addWidget(m_onAirWords);

    m_most = makeLabel(QStringLiteral("mostHuntedTitle"), 13, Style::kTextPrimary, inside, true);
    column->addWidget(m_most);
    m_chips = new QGridLayout;
    m_chips->setSpacing(5);
    column->addLayout(m_chips);
    m_mostWords = makeLabel(QStringLiteral("mostHuntedWords"), 12, Style::kTextSecondary, inside);
    m_mostWords->setWordWrap(true);
    column->addWidget(m_mostWords);
    auto* chaser = new QHBoxLayout;
    chaser->setSpacing(8);
    m_chaser = makeButton(QStringLiteral("exportChaser"), tr("Export chaser log for SOTA…"), inside);
    connect(m_chaser, &QPushButton::clicked, this, [this] { exportFiles(true); });
    chaser->addWidget(m_chaser);
    m_chaserWords = makeLabel(QStringLiteral("exportChaserWords"), 12, Style::kTextSecondary, inside);
    m_chaserWords->setWordWrap(true);
    chaser->addWidget(m_chaserWords, 1);
    chaser->addStretch();
    column->addLayout(chaser);
    column->addStretch(1); // Or the figures would grow, as words that wrap can.
    scroll->setWidget(inside);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->addWidget(scroll);

    m_askFolder = [this] {
        const QString last = AppSettings::instance().value(QLatin1String(kFolderKey)).toString();
        const QString chosen = QFileDialog::getExistingDirectory(this, tr("Choose a folder for the files"),
            last.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) : last);
        if (!chosen.isEmpty()) { AppSettings::instance().setValue(QLatin1String(kFolderKey), chosen); }
        return chosen;
    };
    m_mayReplace = [this](const QString& name) {
        QMessageBox box(QMessageBox::Question, tr("Replace the file?"),
                        tr("%1 is in this folder already. Replace it?").arg(name), QMessageBox::Cancel, this);
        box.setTextFormat(Qt::PlainText);
        QPushButton* const replace = box.addButton(tr("Replace"), QMessageBox::AcceptRole);
        box.exec();
        return box.clickedButton() == replace;
    };

    connect(m_activation, &ActivationInProgress::changed, this, &ParksPanel::refresh);
    connect(contact, &ContactInProgress::changed, this, [this] {
        if (isVisible()) { showTheirs(); }
    });
    connect(contact->places(), &PlaceNames::changed, this, [this] {
        m_shown.clear(); // The rows have the names in them.
        refresh();
    });
    connect(spots, &LiveSpots::changed, this, [this] {
        if (isVisible()) { showSpots(); }
    });
    showProgram(AppSettings::instance().value(QLatin1String(kShowKey)).toString() == u"SOTA" ? Program::Sota : Program::Pota);
}

QString ParksPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void ParksPanel::setSpotting(std::function<void(const QString&, const QString&)> spot)
{
    m_spot = std::move(spot);
    refresh();
}

void ParksPanel::setAsking(std::function<QString()> folder, std::function<bool(const QString&)> mayReplace)
{
    m_askFolder = std::move(folder);
    m_mayReplace = std::move(mayReplace);
}

QLineEdit* ParksPanel::makeField(const QString& name, const QString& title, QWidget* parent)
{
    auto* edit = new QLineEdit(parent);
    edit->setObjectName(name);
    edit->setAccessibleName(title);
    // The workspace look draws the upper and lower edge of a field too dark to see.
    edit->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kLineEditStyle), edit)
                        + QStringLiteral("QWidget#%1 { border: 1px solid %2; }").arg(name, colour(Style::kBorder, "border").name()));
    return edit;
}

QWidget* ParksPanel::makeStart()
{
    auto* page = new QWidget(this);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(6);
    auto* row = new QHBoxLayout;
    row->setSpacing(6);
    m_reference = makeField(QStringLiteral("ownPlace"), {}, page);
    m_grid = makeField(QStringLiteral("ownGrid"), tr("Your grid square there"), page);
    m_grid->setPlaceholderText(tr("Grid"));
    m_grid->setToolTip(tr("Your grid square there, such as EM85aa. You can leave it empty."));
    m_grid->setMaximumWidth(80);
    m_activate = makeButton(QStringLiteral("activate"), tr("Activate"), page);
    m_activate->setStyleSheet(m_activate->styleSheet() + WorkspacePreview::lookQss(
        QStringLiteral("QPushButton:enabled { background: %1; color: %2; border: 1px solid %3; }")
            .arg(Style::kGreenBg, Style::kTextPrimary, Style::kGreenBorder), m_activate));
    row->addWidget(m_reference, 1);
    row->addWidget(m_grid);
    row->addWidget(m_activate);
    column->addLayout(row);
    connect(m_activate, &QPushButton::clicked, this, &ParksPanel::activate);
    for (QLineEdit* const field : {m_reference, m_grid}) {
        connect(field, &QLineEdit::returnPressed, this, &ParksPanel::activate);
        connect(field, &QLineEdit::textEdited, this, [this] { say({}, true); });
    }
    m_last = makeLabel(QStringLiteral("lastActivation"), 12, Style::kTextSecondary, page);
    m_last->setWordWrap(true);
    column->addWidget(m_last);
    auto* buttons = new QHBoxLayout;
    m_exportLast = makeButton(QStringLiteral("exportLastActivation"), {}, page);
    connect(m_exportLast, &QPushButton::clicked, this, [this] { exportFiles(false); });
    buttons->addWidget(m_exportLast);
    buttons->addStretch();
    column->addLayout(buttons);
    return page;
}

QWidget* ParksPanel::makeRunning()
{
    QFrame* const box = makeBox(QStringLiteral("activationBox"), this);
    auto* column = new QVBoxLayout(box);
    column->setContentsMargins(10, 7, 10, 9);
    column->setSpacing(5);
    auto* head = new QHBoxLayout;
    head->setSpacing(8);
    auto* place = new QVBoxLayout;
    place->setSpacing(1);
    m_where = makeLabel(QStringLiteral("activationPlace"), 15, Style::kTextPrimary, box, true);
    m_where->setWordWrap(true);
    m_named = makeLabel(QStringLiteral("activationName"), 12, Style::kTextSecondary, box);
    m_named->setWordWrap(true);
    place->addWidget(m_where);
    place->addWidget(m_named);
    head->addLayout(place, 1);
    m_count = makeLabel(QStringLiteral("activationCount"), 24, Style::kTextPrimary, box, true, true);
    m_count->setAccessibleName(tr("Contacts that count today"));
    head->addWidget(m_count, 0, Qt::AlignRight | Qt::AlignTop);
    column->addLayout(head);
    m_words = makeLabel(QStringLiteral("activationWords"), 13, Style::kTextPrimary, box);
    m_warning = makeLabel(QStringLiteral("activationWarning"), 13, Style::kAmberText, box);
    m_since = makeLabel(QStringLiteral("activationSince"), 12, Style::kTextSecondary, box);
    for (QLabel* const label : {m_words, m_warning, m_since}) {
        label->setWordWrap(true);
        column->addWidget(label);
    }
    m_buttons = new QHBoxLayout;
    m_moreButtons = new QHBoxLayout;
    for (QHBoxLayout* const row : {m_buttons, m_moreButtons}) {
        row->setSpacing(5);
        column->addLayout(row);
    }
    m_self = makeButton(QStringLiteral("spotMyself"), tr("Spot myself…"), box);
    m_export = makeButton(QStringLiteral("exportActivation"), {}, box);
    m_finish = makeButton(QStringLiteral("finishActivation"), tr("Finish"), box);
    for (QPushButton* const button : {m_self, m_export, m_finish}) { m_buttons->addWidget(button); }
    m_buttons->addStretch();
    m_moreButtons->addStretch();
    m_reasons = makeLabel(QStringLiteral("activationReasons"), 12, Style::kTextSecondary, box);
    m_reasons->setWordWrap(true);
    column->addWidget(m_reasons);
    connect(m_self, &QPushButton::clicked, this, [this] {
        if (m_spot) { m_spot(ActivationInProgress::ownCall(), m_activation->activation(m_program).reference); }
    });
    connect(m_export, &QPushButton::clicked, this, [this] { exportFiles(false); });
    connect(m_finish, &QPushButton::clicked, this, [this] {
        m_activation->finish(m_program, [self = QPointer<ParksPanel>(this)](const QString& why) {
            if (self) { self->say(why, false); }
        });
    });
    return box;
}

void ParksPanel::showProgram(Program program)
{
    const bool other = program != m_program;
    m_program = program;
    const bool parks = program == Program::Pota;
    AppSettings::instance().setValue(QLatin1String(kShowKey), parks ? QStringLiteral("POTA") : QStringLiteral("SOTA"));
    m_parks->setChecked(parks);
    m_summits->setChecked(!parks);
    const QString own = parks ? tr("Your park, like US-0001") : tr("Your summit, like W1/AM-001");
    m_reference->setPlaceholderText(own);
    m_reference->setAccessibleName(own);
    const QString theirs = parks ? tr("Their park") : tr("Their summit");
    setWords(m_theirsTitle, theirs);
    m_theirs->setAccessibleName(theirs);
    m_theirs->setPlaceholderText(parks ? tr("For park to park") : tr("For summit to summit"));
    if (other) {
        m_reference->clear();
        m_reference->setModified(false);
        m_theirs->clear();
        say({}, true);
    }
    refresh();
}

void ParksPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    refresh();
}

void ParksPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    placeChips();
    constexpr int kEdges = 54; // The margins, the box's and a scroll bar.
    int needed = kEdges;
    for (const QPushButton* const button : {m_self, m_export, m_finish}) { needed += button->sizeHint().width() + m_buttons->spacing(); }
    const bool one = width() >= needed;
    if (one == (m_buttons->indexOf(m_export) >= 0)) { return; }
    QHBoxLayout* const from = one ? m_moreButtons : m_buttons;
    QHBoxLayout* const to = one ? m_buttons : m_moreButtons;
    int at = one ? 1 : 0; // After Spot myself.
    for (QPushButton* const button : {m_export, m_finish}) {
        from->removeWidget(button);
        to->insertWidget(at++, button);
    }
}

void ParksPanel::say(const QString& words, bool good)
{
    setWords(m_said, words);
    m_said->setVisible(!words.isEmpty());
    m_said->setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QLabel { color: %1; background: transparent; }")
        .arg(QLatin1String(good ? Style::kGreenText : Style::kAmberText)), m_said));
}

void ParksPanel::refresh()
{
    showActivation();
    showTheirs();
    showSpots();
    showHunted();
}

void ParksPanel::showActivation()
{
    const bool parks = m_program == Program::Pota;
    const Activation& activation = m_activation->activation(m_program);
    const ActivationProgress& progress = m_activation->progress(m_program);
    const bool runs = activation.isRunning();
    m_start->setVisible(!runs);
    m_running->setVisible(runs);
    const QString exporting = parks ? tr("Export for POTA…") : tr("Export for SOTA…");
    const bool any = progress.contacts > progress.incomplete;
    for (QPushButton* const button : {m_export, m_exportLast}) {
        button->setText(exporting);
        button->setEnabled(any && !m_busy);
    }
    if (!runs) {
        const QString why = m_activation->unavailableReason();
        for (QWidget* const part : std::initializer_list<QWidget*>{m_reference, m_grid, m_activate}) {
            part->setEnabled(why.isEmpty());
        }
        // A station location can have a park or a summit of its own.
        const QString kept = m_contact->location().value(parks ? "park" : "summit").toString();
        if (!kept.isEmpty() && m_reference->text().isEmpty() && !m_reference->isModified()) { m_reference->setText(kept); }
        QString words = why;
        if (why.isEmpty() && activation.isKnown()) {
            words = any ? tr("%1 finished on %2, with %3.").arg(activation.reference, timeWords(activation.endUtc),
                                                                contactsInWords(progress.contacts))
                        : tr("%1 finished on %2, without a contact.").arg(activation.reference, timeWords(activation.endUtc));
        } else if (why.isEmpty()) {
            words = parks ? tr("%1 contacts in one UTC day activate a park. With several parks at once, put commas between them.")
                                .arg(Activations::kParkContacts)
                          : tr("Contacts with %1 different callsigns earn the points for a summit.").arg(Activations::kSummitStations);
        }
        setWords(m_last, words);
        m_exportLast->setVisible(activation.isKnown());
        return;
    }

    const QStringList places = Activations::placesIn(activation.reference);
    setWords(m_where, places.join(QStringLiteral(", ")));
    QStringList names;
    for (const QString& place : places) {
        if (const QString name = m_contact->places()->name(place); !name.isEmpty()) { names << name; }
    }
    setWords(m_named, names.join(QStringLiteral(", ")));
    m_named->setVisible(!names.isEmpty());
    const ActivationProgress::Day today = progress.on(m_activation->today());
    const int needed = parks ? Activations::kParkContacts : Activations::kSummitStations;
    const bool complete = today.counted >= needed;
    setWords(m_count, tr("%1 / %2").arg(number(today.counted)).arg(needed));
    m_count->setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QLabel { color: %1; background: transparent; }")
        .arg(QLatin1String(complete ? Style::kGreenText : Style::kAmberText)), m_count));

    const int left = needed - today.counted;
    QStringList words;
    if (!progress.problem.isEmpty()) {
        words << progress.problem;
    } else if (parks) {
        words << (complete ? (places.size() > 1 ? tr("The parks are activated for today.") : tr("The park is activated for today."))
                  : left == 1 ? tr("1 more contact today, by 00:00 UTC, activates it.")
                              : tr("%1 more contacts today, by 00:00 UTC, activate it.").arg(left));
    } else {
        words << (complete ? tr("The points for this summit are earned.")
                  : left == 1 ? tr("1 more callsign today, by 00:00 UTC, earns the points.")
                              : tr("%1 more callsigns today, by 00:00 UTC, earn the points.").arg(left));
    }
    if (today.duplicates > 0) {
        words << (today.duplicates == 1 ? tr("1 duplicate does not count.")
                                        : tr("%1 duplicates do not count.").arg(number(today.duplicates)));
    }
    if (progress.incomplete > 0) { words << tr("%1 without a band or mode left out.").arg(contactsInWords(progress.incomplete)); }
    setWords(m_words, words.join(u' '));

    QStringList earlier;
    for (const ActivationProgress::Day& day : progress.days) {
        if (day.date >= today.date) { continue; }
        const QString count = parks ? contactsInWords(day.counted)
            : day.counted == 1 ? tr("1 callsign") : tr("%1 callsigns").arg(number(day.counted));
        earlier << (day.counted >= needed ? tr("%1: %2, complete.") : tr("%1: %2, not complete.")).arg(dayWords(day.date), count);
    }
    const int minutes = m_activation->minutesLeftToday();
    QStringList warning;
    if (minutes <= ActivationInProgress::kWarnMinutes) {
        warning << (minutes == 1 ? tr("The UTC day ends in 1 minute. Contacts after 00:00 UTC start a new count.")
                                 : tr("The UTC day ends in %1 minutes. Contacts after 00:00 UTC start a new count.").arg(minutes));
    }
    if (activation.startUtc.toUTC().date() < today.date) {
        warning << tr("A new UTC day has begun, and a new count with it.") << earlier.mid(std::max<qsizetype>(0, earlier.size() - 3));
    }
    setWords(m_warning, warning.join(u' '));
    m_warning->setVisible(!warning.isEmpty());

    QStringList since{activation.grid.isEmpty()
        ? tr("Since %1. Contacts you log here are marked with it.").arg(timeWords(activation.startUtc))
        : tr("Since %1, in grid %2. Contacts you log here are marked with both.").arg(timeWords(activation.startUtc), activation.grid)};
    if (!m_activation->fields().contains(QStringLiteral("MY_GRIDSQUARE"))) { since << tr("No grid is saved."); }
    if (places.size() > 1) { since << tr("Each park gets a file of its own."); }
    if (progress.bothPlaces > 0) {
        since << (parks ? tr("Park to park: %1.") : tr("Summit to summit: %1.")).arg(number(progress.bothPlaces));
    }
    setWords(m_since, since.join(u' '));

    QStringList reasons;
    const bool hasCall = !ActivationInProgress::ownCall().isEmpty();
    m_self->setEnabled(hasCall && m_spot);
    if (!hasCall) {
        reasons << tr("To spot yourself, enter your callsign in Tools > Spot Hub, on the Settings tab.");
    } else if (!m_spot) {
        reasons << tr("Spots cannot be sent from this window.");
    }
    if (!any) { reasons << tr("There is a file to export once a contact is logged."); }
    setWords(m_reasons, reasons.join(u' '));
    m_reasons->setVisible(!reasons.isEmpty());
}

void ParksPanel::showTheirs()
{
    const bool parks = m_program == Program::Pota;
    const QString known = m_contact->value(parks ? QStringLiteral("POTA_REF") : QStringLiteral("SOTA_REF"));
    // A spot or the last contact changed it, not the typing here.
    if (known != Activations::reference(m_program, m_theirs->text())) { m_theirs->setText(known); }
    QString words;
    if (!known.isEmpty()) {
        words = m_contact->places()->words(parks ? known : QString(), parks ? QString() : known);
    } else if (!m_theirs->text().trimmed().isEmpty()) {
        words = parks ? tr("Not a park reference. One looks like US-0001.") : tr("Not a summit reference. One looks like W1/AM-001.");
    }
    setWords(m_theirsWords, words);
    m_theirsWords->setVisible(!words.isEmpty());
}

void ParksPanel::showSpots()
{
    const bool parks = m_program == Program::Pota;
    setWords(m_onAir, parks ? tr("Parks on the air") : tr("Summits on the air"));
    QVector<RankedSpot> spots;
    for (const RankedSpot& spot : m_spots->spots()) {
        if (!(parks ? spot.park : spot.summit).isEmpty()) { spots.append(spot); }
    }
    std::stable_sort(spots.begin(), spots.end(), [](const RankedSpot& a, const RankedSpot& b) { return a.at > b.at; });
    const qsizetype all = spots.size();
    spots.resize(std::min<qsizetype>(all, kMostSpots));
    QString words = m_spots->problem();
    if (words.isEmpty() && spots.isEmpty()) { words = parks ? tr("No parks on the air right now.") : tr("No summits on the air right now."); }
    if (words.isEmpty() && all > spots.size()) { words = tr("The newest %1 of %2. On the air has them all.").arg(spots.size()).arg(all); }
    setWords(m_onAirWords, words);
    m_onAirWords->setVisible(!words.isEmpty());

    const QMap<QString, int>& hunted = m_activation->hunted(m_program).contactsWith;
    if (spots == m_shown && hunted == m_shownHunted) { return; }
    m_shown = spots;
    m_shownHunted = hunted;
    while (QLayoutItem* const item = m_rows->takeAt(0)) {
        const std::unique_ptr<QLayoutItem> gone(item);
        if (QWidget* const row = item->widget()) {
            row->hide();
            row->deleteLater();
        }
    }
    for (const RankedSpot& spot : std::as_const(spots)) {
        const QStringList places = Activations::placesIn(parks ? spot.park : spot.summit);
        QStringList named;
        int fewest = places.isEmpty() ? 0 : hunted.value(places.first());
        for (const QString& place : places) {
            named << QString(place + u' ' + m_contact->places()->name(place)).trimmed();
            fewest = std::min(fewest, hunted.value(place));
        }
        const QString tag = fewest == 0 ? (parks ? tr("New park") : tr("New summit"))
            : parks                     ? tr("Hunted %1×").arg(number(fewest))
                                        : tr("Worked %1×").arg(number(fewest));
        auto* row = new SpotRow(spot, named.join(QStringLiteral(", ")), tag, fewest == 0, this);
        connect(row, &QAbstractButton::clicked, this, [this, spot] {
            if (m_go) { say(m_go(spot.index), false); }
        });
        m_rows->addWidget(row);
    }
}

void ParksPanel::showHunted()
{
    const bool parks = m_program == Program::Pota;
    const HuntedPlaces& hunted = m_activation->hunted(m_program);
    const auto figure = [this](const char* name, int value, const QString& words) {
        setWords(m_figures.value(QString::fromLatin1(name)), m_activation->isCounted() ? number(value) : QStringLiteral("–"));
        setWords(m_figures.value(QString::fromLatin1(name) + QStringLiteral("Title")), words);
    };
    figure("placesHunted", static_cast<int>(hunted.contactsWith.size()), parks ? tr("parks hunted") : tr("summits worked"));
    figure("placeContacts", hunted.contacts, parks ? tr("park contacts") : tr("summit contacts"));
    figure("bothPlaces", hunted.bothPlaces, parks ? tr("park to park") : tr("summit to summit"));

    setWords(m_most, parks ? tr("Most hunted") : tr("Most worked"));
    QVector<std::pair<QString, int>> most;
    for (auto it = hunted.contactsWith.cbegin(); it != hunted.contactsWith.cend(); ++it) { most.append({it.key(), it.value()}); }
    std::stable_sort(most.begin(), most.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    most.resize(std::min<qsizetype>(most.size(), kMostChips));
    // Only where a Log panel can show them.
    const bool listening = isSignalConnected(QMetaMethod::fromSignal(&LogbookPanel::contactsWanted));
    QStringList words;
    for (const auto& [place, contacts] : std::as_const(most)) { words << place + QStringLiteral("  ") + number(contacts); }
    if (words != m_chipWords) {
        m_chipWords = words;
        for (QPushButton* const chip : std::exchange(m_chipButtons, {})) {
            chip->hide();
            chip->deleteLater();
        }
        for (const auto& [place, contacts] : std::as_const(most)) {
            QPushButton* const chip = makeButton(QStringLiteral("huntedPlace"), place + QStringLiteral("  ") + number(contacts), this);
            chip->setAccessibleName(tr("%1, %2").arg(place, contactsInWords(contacts)));
            connect(chip, &QPushButton::clicked, this, [this, place = place] {
                LogFilter filter;
                (m_program == Program::Pota ? filter.park : filter.summit) = place;
                emit contactsWanted(filter);
            });
            m_chipButtons << chip;
        }
        m_chipColumns = 0;
        placeChips();
    }
    for (QPushButton* const chip : std::as_const(m_chipButtons)) { chip->setEnabled(listening); }
    const QString none = parks ? tr("No parks hunted so far.") : tr("No summits worked so far.");
    setWords(m_mostWords, !m_activation->isCounted() ? m_activation->unavailableReason() : most.isEmpty() ? none : listening ? QString() : tr("There is no Log panel here to show these contacts."));
    m_mostWords->setVisible(!m_mostWords->text().isEmpty());

    const bool chased = hunted.contacts > hunted.bothPlaces;
    m_chaser->setVisible(!parks);
    m_chaser->setEnabled(chased && !m_busy);
    setWords(m_chaserWords, chased ? QString() : tr("Needs a contact with a summit, made from anywhere else."));
    m_chaserWords->setVisible(!parks && !chased);
}

void ParksPanel::placeChips()
{
    int widest = 1;
    for (const QPushButton* const chip : std::as_const(m_chipButtons)) { widest = std::max(widest, chip->sizeHint().width()); }
    constexpr int kEdges = 36; // The margins and a scroll bar.
    const int columns = std::max(1, (width() - kEdges + m_chips->spacing()) / (widest + m_chips->spacing()));
    if (columns == m_chipColumns) { return; }
    for (int column = 0; column < m_chips->columnCount(); ++column) { m_chips->setColumnStretch(column, 0); }
    m_chipColumns = columns;
    int at = 0;
    for (QPushButton* const chip : std::as_const(m_chipButtons)) {
        m_chips->removeWidget(chip);
        m_chips->addWidget(chip, at / columns, at % columns);
        ++at;
    }
    m_chips->setColumnStretch(columns, 1);
}

void ParksPanel::activate()
{
    m_activation->start(m_program, m_reference->text(), m_grid->text(),
                        [self = QPointer<ParksPanel>(this), program = m_program](const QString& why) {
        if (!self) { return; }
        self->say(why, false);
        if (!why.isEmpty() || self->m_program != program) { return; }
        self->m_reference->clear();
        self->m_reference->setModified(false);
        self->m_grid->clear();
    });
}

// ---- files ----------------------------------------------------------------

void ParksPanel::exportFiles(bool chaser)
{
    if (m_busy) { return; }
    m_busy = true;
    refresh();
    m_activation->makeFiles(m_program, chaser, [self = QPointer<ParksPanel>(this)](const ActivationFiles& files) {
        if (!self) { return; }
        self->save(files);
        if (!self) { return; } // Closed while the system's dialog was open.
        self->m_busy = false;
        self->refresh();
    });
}

void ParksPanel::save(const ActivationFiles& files)
{
    if (!files.problem.isEmpty()) {
        say(files.problem, false);
        return;
    }
    const QPointer<ParksPanel> self(this);
    const QString folder = m_askFolder();
    if (!self || folder.isEmpty()) { return; }
    QStringList saved;
    for (const ActivationFiles::File& file : files.files) {
        const QString path = QDir(folder).filePath(file.name);
        if (QFile::exists(path)) {
            const bool replace = m_mayReplace(file.name);
            if (!self) { return; }
            if (!replace) { continue; }
        }
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly) || out.write(file.bytes) != file.bytes.size() || !out.commit()) {
            say(tr("%1 could not be saved: %2").arg(file.name, out.errorString()), false);
            return;
        }
        saved << tr("%1 (%2)").arg(file.name, contactsInWords(file.contacts));
    }
    if (saved.isEmpty()) {
        say(tr("Nothing was saved."), false);
        return;
    }
    QString words = tr("Saved %1 in %2.").arg(saved.join(QStringLiteral(", ")), QDir::toNativeSeparators(folder));
    if (files.leftOut > 0) { words += u' ' + tr("Left out, for want of a band or mode it takes: %1.").arg(contactsInWords(files.leftOut)); }
    say(words, true);
}

} // namespace NereusSDR
