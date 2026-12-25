// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "ContestPanel.h"

#include "CabrilloDialog.h"
#include "core/AppSettings.h"
#include "core/logbook/ContactFields.h"
#include "gui/logbook/BandColours.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/ContestInProgress.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLocale>
#include <QPointer>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

QString number(qint64 value) { return QLocale().toString(value); }

void empty(QGridLayout* grid)
{
    while (QLayoutItem* const item = grid->takeAt(0)) {
        if (QWidget* const widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
}

QFrame* makeBox(const QString& name, QWidget* parent)
{
    auto* box = new QFrame(parent);
    box->setObjectName(name);
    box->setStyleSheet(QStringLiteral("QFrame#%1 { border: 1px solid %2; border-radius: 4px; }")
                           .arg(name, colour(Style::kBorder, "border").name()));
    return box;
}

} // namespace

ContestPanel::ContestPanel(ContestInProgress* contest, QWidget* parent) : LogbookPanel(parent), m_contest(contest)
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
    // Above the rest, so that a small panel shows it too.
    m_reason = makeLabel(QStringLiteral("contestReason"), 12, Style::kAmberText, inside);
    m_reason->setWordWrap(true);
    column->addWidget(m_reason);
    m_done = makeLabel(QStringLiteral("contestDone"), 12, Style::kTextSecondary, inside);
    m_done->setWordWrap(true);
    m_done->hide();
    column->addWidget(m_done);
    m_idle = makeIdle();
    column->addWidget(m_idle);
    m_running = makeRunning();
    column->addWidget(m_running);
    column->addStretch();
    scroll->setWidget(inside);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->addWidget(scroll);
    connect(contest, &ContestInProgress::changed, this, &ContestPanel::refresh);
    refresh();
}

QString ContestPanel::title() const { return LogbookLayouts::panelTitle(id()); }

QWidget* ContestPanel::makeIdle()
{
    auto* page = new QWidget(this);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(8);
    QLabel* const words = makeLabel(QStringLiteral("contestWords"), 13, Style::kTextSecondary, page);
    words->setText(tr("Contest mode adds the exchange, catches duplicates as you type, and keeps score. "
                      "Everything still goes into your one log."));
    words->setWordWrap(true);
    column->addWidget(words);
    const auto row = [&](const QString& name, const QString& title, const QString& contest) {
        QFrame* const box = makeBox(name + QStringLiteral("Box"), page);
        auto* line = new QHBoxLayout(box);
        line->setContentsMargins(10, 6, 8, 6);
        QLabel* const label = makeLabel(name + QStringLiteral("Title"), 14, Style::kTextPrimary, box, true);
        label->setText(title);
        line->addWidget(label, 1);
        QPushButton* const start = makeButton(name, tr("Start…"), box, true);
        start->setAccessibleName(tr("Start %1").arg(title));
        connect(start, &QPushButton::clicked, this, [this, contest] { setUp(contest, false); });
        line->addWidget(start);
        m_needCore << start;
        column->addWidget(box);
    };
    row(QStringLiteral("startCqWw"), tr("CQ World Wide"), QString::fromLatin1(Contests::kCqWwSsb));
    row(QStringLiteral("startFieldDay"), tr("ARRL Field Day"), QString::fromLatin1(Contests::kFieldDay));

    m_last = new QWidget(page);
    auto* last = new QVBoxLayout(m_last);
    last->setContentsMargins(0, 4, 0, 0);
    last->setSpacing(6);
    m_lastWords = makeLabel(QStringLiteral("lastContest"), 13, Style::kTextPrimary, m_last);
    m_lastWords->setWordWrap(true);
    last->addWidget(m_lastWords);
    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(5);
    QPushButton* const file = makeButton(QStringLiteral("exportLast"), tr("Export Cabrillo…"), m_last);
    connect(file, &QPushButton::clicked, this, &ContestPanel::exportFile);
    m_exports << file;
    buttons->addWidget(file);
    QPushButton* const resume = makeButton(QStringLiteral("resumeContest"), tr("Continue it"), m_last);
    connect(resume, &QPushButton::clicked, this, [this] {
        m_contest->resume([self = QPointer<ContestPanel>(this)](const QString& why) { if (self) { self->say(why); } });
    });
    m_needCore << resume;
    buttons->addWidget(resume);
    buttons->addStretch();
    last->addLayout(buttons);
    column->addWidget(m_last);
    return page;
}

QWidget* ContestPanel::makeRunning()
{
    auto* page = new QWidget(this);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(6);
    m_head = new QBoxLayout(QBoxLayout::LeftToRight);
    m_head->setSpacing(5);
    m_name = makeLabel(QStringLiteral("contestName"), 15, Style::kTextPrimary, page, true);
    m_head->addWidget(m_name, 1);
    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(5);
    QPushButton* const file = makeButton(QStringLiteral("exportContest"), tr("Export Cabrillo…"), page);
    connect(file, &QPushButton::clicked, this, &ContestPanel::exportFile);
    m_exports << file;
    QPushButton* const change = makeButton(QStringLiteral("changeContest"), tr("Change…"), page);
    connect(change, &QPushButton::clicked, this, [this] { setUp(m_contest->session().contest, true); });
    QPushButton* const end = makeButton(QStringLiteral("endContest"), tr("End"), page);
    connect(end, &QPushButton::clicked, this, [this] {
        m_contest->end([self = QPointer<ContestPanel>(this)](const QString& why) { if (self) { self->say(why); } });
    });
    m_needCore << change << end;
    for (QPushButton* const button : {file, change, end}) { buttons->addWidget(button); }
    buttons->addStretch();
    m_head->addLayout(buttons);
    column->addLayout(m_head);

    auto* scores = new QHBoxLayout;
    m_sends = makeLabel(QStringLiteral("contestCallAndSent"), 13, Style::kTextSecondary, page);
    m_sends->setWordWrap(true);
    scores->addWidget(m_sends, 1);
    m_total = makeLabel(QStringLiteral("contestScore"), 38, Style::kAmberText, page, true, true);
    m_total->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_total->setAccessibleName(tr("Score"));
    scores->addWidget(m_total);
    column->addLayout(scores);
    auto* figures = new QGridLayout;
    figures->setHorizontalSpacing(6);
    figures->setVerticalSpacing(0);
    int at = 0;
    for (const char* name : {"contestContacts", "contestPoints", "contestMultipliers", "contestRate"}) {
        const QString key = QString::fromLatin1(name);
        QFrame* const box = makeBox(key + QStringLiteral("Box"), page);
        auto* inside = new QVBoxLayout(box);
        inside->setContentsMargins(7, 3, 4, 4);
        inside->setSpacing(0);
        QLabel* const value = makeLabel(key, 18, kCallColour, box, true, true);
        QLabel* const words = makeLabel(key + QStringLiteral("Title"), 11, Style::kTextSecondary, box);
        inside->addWidget(value);
        inside->addWidget(words);
        figures->addWidget(box, 0, at);
        figures->setColumnStretch(at++, 1);
        m_figures.insert(value->objectName(), value);
        m_figures.insert(words->objectName(), words);
    }
    column->addLayout(figures);
    m_table = new QWidget(page);
    m_table->setObjectName(QStringLiteral("contestBands"));
    m_rows = new QGridLayout(m_table);
    m_rows->setContentsMargins(0, 4, 0, 0);
    m_rows->setHorizontalSpacing(10);
    m_rows->setVerticalSpacing(2);
    column->addWidget(m_table);
    m_notes = makeLabel(QStringLiteral("contestNotes"), 12, Style::kTextSecondary, page);
    m_notes->setWordWrap(true);
    column->addWidget(m_notes);
    m_latest = makeLabel(QStringLiteral("contestLatest"), 13, Style::kTextPrimary, page);
    m_latest->setWordWrap(true);
    column->addWidget(m_latest);
    m_first = makeLabel(QStringLiteral("contestFirst"), 13, Style::kTextSecondary, page);
    m_first->setText(tr("Log your first contact to start the clock."));
    m_first->setWordWrap(true);
    column->addWidget(m_first);
    return page;
}

// The buttons go below the name where one row is too narrow for both.
void ContestPanel::arrange()
{
    constexpr int kEdges = 34; // The margins and a scroll bar.
    int needed = kEdges + m_name->sizeHint().width() + m_head->spacing();
    for (const char* name : {"exportContest", "changeContest", "endContest"}) {
        needed += findChild<QPushButton*>(QLatin1String(name))->sizeHint().width() + m_head->spacing();
    }
    m_head->setDirection(width() >= needed ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
}

void ContestPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    arrange();
}

void ContestPanel::say(const QString& problem)
{
    m_said = problem;
    refresh();
}

void ContestPanel::refresh()
{
    const ContestSession& session = m_contest->session();
    const bool runs = session.isRunning();
    m_idle->setVisible(!runs);
    m_running->setVisible(runs);
    const QString why = m_contest->unavailableReason();
    for (QPushButton* const button : std::as_const(m_needCore)) {
        button->setEnabled(why.isEmpty());
        button->setToolTip(why);
    }
    const ContestScore& score = m_contest->score();
    // Also those that do not count: they are in the file.
    const bool any = m_contest->isScoreKnown() && score.contacts + score.dupes + score.outside > 0;
    for (QPushButton* const button : std::as_const(m_exports)) {
        button->setEnabled(any);
        button->setToolTip(any ? QString() : tr("Log a contact first"));
    }
    QString words = m_said;
    if (!why.isEmpty()) {
        words = runs ? tr("The Core cannot be reached. You can go on logging. Contacts get no number until it is back, "
                          "and the contest cannot be changed or ended.")
                     : tr("A contest is started on the Core, for all your devices. %1").arg(why);
    } else if (words.isEmpty()) {
        words = score.problem;
    }
    setWords(m_reason, words);
    m_reason->setVisible(!words.isEmpty());

    m_last->setVisible(session.isKnown() && !runs);
    if (!runs) {
        if (session.isKnown()) {
            setWords(m_lastWords, tr("%1 ended on %2 UTC. Score %3, from %4.")
                .arg(Contests::nameOf(session.contest),
                     QLocale().toString(session.ended.toUTC(), QStringLiteral("d MMM yyyy, HH:mm")), number(score.total),
                     contactsInWords(score.contacts)));
        }
        return;
    }
    setWords(m_name, Contests::nameOf(session.contest));
    setWords(m_sends, tr("%1 sends %2").arg(session.call, session.sent));
    arrange();
    showScore();
}

void ContestPanel::showScore()
{
    const ContestSession& session = m_contest->session();
    const ContestScore& score = m_contest->score();
    const bool fieldDay = Contests::isFieldDay(session.contest);
    setWords(m_total, number(score.total));
    const auto figure = [this](const char* name, qint64 value, const QString& words) {
        setWords(m_figures.value(QString::fromLatin1(name)), number(value));
        setWords(m_figures.value(QString::fromLatin1(name) + QStringLiteral("Title")), words);
    };
    figure("contestContacts", score.contacts, tr("contacts"));
    figure("contestPoints", score.points, tr("points"));
    figure("contestMultipliers", score.multipliers, fieldDay ? tr("power") : tr("multipliers"));
    figure("contestRate", score.perHour60, tr("last hour"));

    empty(m_rows);
    const auto cell = [this](const QString& words, int row, int column, const char* classic, bool head = false) {
        QLabel* const label = makeLabel(QStringLiteral("cell%1_%2").arg(row).arg(column), head ? 11 : 13, classic, m_table, false,
                                        !head && column > 0);
        label->setText(words);
        label->setAlignment((column > 0 ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
        m_rows->addWidget(label, row, column);
        return label;
    };
    QStringList titles{tr("Band"), tr("Contacts"), tr("Points")};
    if (!fieldDay) { titles << tr("Mults"); }
    for (int column = 0; column < titles.size(); ++column) {
        cell(titles.at(column), 0, column, Style::kTextSecondary, true);
        m_rows->setColumnStretch(column, 1);
    }
    int row = 1;
    const QStringList bands = Contests::bands(session.contest);
    for (int i = 0; i < bands.size(); ++i) {
        const auto found = std::find_if(score.bands.cbegin(), score.bands.cend(),
                                        [&](const ContestScore::Band& b) { return b.band == bands.at(i); });
        const bool worked = found != score.bands.cend();
        if (!worked && i >= 6) { continue; } // The six that every contest has are always there.
        const ContestScore::Band line = worked ? *found : ContestScore::Band{bands.at(i)};
        const char* const shade = worked ? Style::kTextPrimary : Style::kTextSecondary;
        cell(line.band, row, 0, shade)->setStyleSheet(QStringLiteral("QLabel { color: %1; background: transparent; }")
                                                         .arg(bandColour(line.band).name()));
        cell(worked ? number(line.contacts) : QString(), row, 1, shade);
        cell(worked ? number(line.points) : QString(), row, 2, shade);
        if (!fieldDay) { cell(worked ? number(line.multipliers) : QString(), row, 3, shade); }
        ++row;
    }

    QStringList notes;
    if (score.perHour10 > 0) { notes << tr("%1 an hour over the last 10 minutes.").arg(number(score.perHour10)); }
    if (score.dupes > 0) { notes << (score.dupes == 1 ? tr("1 duplicate not counted.") : tr("%1 duplicates not counted.").arg(number(score.dupes))); }
    if (score.outside > 0) { notes << tr("%1 on a band or in a mode that is not in this contest.").arg(contactsInWords(score.outside)); }
    if (score.unplaced > 0) { notes << tr("%1 without points: at sea, or in a country that is not known.").arg(contactsInWords(score.unplaced)); }
    if (score.unnumbered > 0) { notes << tr("%1 without a number, logged while the Core could not be reached.").arg(contactsInWords(score.unnumbered)); }
    if (score.bonus > 0) { notes << tr("%1 bonus points are in the score.").arg(number(score.bonus)); }
    setWords(m_notes, notes.join(u' '));
    m_notes->setVisible(!notes.isEmpty());

    QStringList latest;
    for (const LogContact& contact : m_contest->latest()) {
        latest << QStringList{contact.entry.call.toUpper(), contact.entry.band, contact.field(QStringLiteral("SRX_STRING"))}
                      .join(u' ').simplified();
    }
    setWords(m_latest, latest.join(QStringLiteral(" · ")));
    m_latest->setVisible(!latest.isEmpty());
    m_first->setVisible(m_contest->isScoreKnown() && m_contest->latest().isEmpty());
}

void ContestPanel::setUp(const QString& contest, bool change)
{
    ContestSession session = m_contest->session();
    if (!change) {
        // What was sent the last time is likely to be right again.
        const bool same = Contests::isFieldDay(session.contest) == Contests::isFieldDay(contest) && session.isKnown();
        const QString call = session.call;
        if (!same) { session = {}; }
        session.contest = same ? session.contest : contest;
        session.bonus = 0;
        session.call = call.isEmpty() ? AppSettings::instance().value(QStringLiteral("User/Callsign")).toString() : call;
    }
    auto* const form = new ContestSetup(m_contest, session, change, window());
    form->setAttribute(Qt::WA_DeleteOnClose);
    m_said.clear();
    form->open();
}

void ContestPanel::exportFile()
{
    CabrilloDialog* const dialog = CabrilloDialog::open(m_contest->logbook(), m_contest->session(), window());
    connect(dialog, &CabrilloDialog::exported, this, [this](const QString& words) {
        setWords(m_done, words);
        m_done->show();
    });
}

// ---- what is sent ---------------------------------------------------------

ContestSetup::ContestSetup(ContestInProgress* contest, const ContestSession& session, bool change, QWidget* parent)
    : QDialog(parent), m_contest(contest), m_before(session), m_change(change), m_fieldDay(Contests::isFieldDay(session.contest))
{
    setObjectName(QStringLiteral("contestSetup"));
    const QString name = m_fieldDay ? tr("ARRL Field Day") : tr("CQ World Wide");
    setWindowTitle(change ? tr("Change %1").arg(name) : tr("Start %1").arg(name));
    setStyleSheet(WorkspacePreview::lookQss(QStringLiteral("QDialog#contestSetup { background: %1; }").arg(Style::kAppBg), this));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(16, 12, 16, 12);
    column->setSpacing(8);
    auto* rows = new QGridLayout;
    rows->setHorizontalSpacing(10);
    rows->setVerticalSpacing(8);
    rows->setColumnStretch(1, 1);
    int at = 0;
    const auto add = [&](const QString& words, QWidget* field) {
        QLabel* const label = makeLabel(field->objectName() + QStringLiteral("Title"), 13, Style::kTextSecondary, this);
        label->setText(words);
        label->setBuddy(field);
        field->setAccessibleName(words);
        rows->addWidget(label, at, 0);
        rows->addWidget(field, at++, 1);
    };
    const auto edit = [this](const char* key, const QString& text, int most) {
        auto* field = new QLineEdit(text, this);
        field->setObjectName(QString::fromLatin1(key));
        field->setMaxLength(most);
        field->setMinimumWidth(200);
        dressField(field);
        connect(field, &QLineEdit::textChanged, this, &ContestSetup::check);
        return field;
    };
    const auto combo = [this](const char* key) {
        auto* box = new QComboBox(this);
        box->setObjectName(QString::fromLatin1(key));
        box->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle) + Style::darkPageDisabledRules(), box));
        connect(box, &QComboBox::currentIndexChanged, this, &ContestSetup::check);
        return box;
    };
    m_problem = makeLabel(QStringLiteral("contestProblem"), 12, Style::kAmberText, this);
    m_problem->setWordWrap(true);
    m_save = makeButton(QStringLiteral("contestSave"), change ? tr("Save") : tr("Start"), this, true);
    if (!m_fieldDay) {
        m_mode = combo("contestMode");
        m_mode->addItem(tr("Phone (SSB weekend, October)"), QString::fromLatin1(Contests::kCqWwSsb));
        m_mode->addItem(tr("CW (November)"), QString::fromLatin1(Contests::kCqWwCw));
        m_mode->setCurrentIndex(std::max(0, m_mode->findData(session.contest)));
        // Its contacts are logged under the name of this one.
        m_mode->setEnabled(!change);
        if (change) { m_mode->setToolTip(tr("End this contest to start the other one.")); }
        add(tr("Weekend"), m_mode);
    }
    m_call = edit("contestCall", session.call, 24);
    add(tr("Your callsign"), m_call);
    m_sent = edit("contestSent", session.sent, 8);
    m_sent->setPlaceholderText(m_fieldDay ? tr("Like 3A CT") : tr("1 to 40"));
    m_sentTyped = !session.sent.isEmpty();
    connect(m_sent, &QLineEdit::textEdited, this, [this] { m_sentTyped = true; });
    add(m_fieldDay ? tr("Your class and section") : tr("Your zone"), m_sent);
    if (m_fieldDay) {
        m_power = combo("contestPower");
        m_power->addItem(tr("More than 100 watts (times 1)"), 1);
        m_power->addItem(tr("100 watts or less (times 2)"), 2);
        m_power->addItem(tr("5 watts or less, on battery or the like (times 5)"), 5);
        m_power->setCurrentIndex(std::max(0, m_power->findData(session.power)));
        add(tr("Most power used"), m_power);
        m_bonus = edit("contestBonus", QString::number(session.bonus), 6);
        m_bonus->setValidator(new QIntValidator(0, 100000, m_bonus));
        add(tr("Bonus points"), m_bonus);
    }
    column->addLayout(rows);
    QLabel* const words = makeLabel(QStringLiteral("contestHelp"), 12, Style::kTextSecondary, this);
    words->setText(m_fieldDay
        ? tr("5 watts from commercial power or a generator is times 2. Bonus points are added after the multiplier. You can "
             "change all of this while the contest runs.")
        : tr("The report is added by itself. Your band, frequency and transmitter are left as they are."));
    words->setWordWrap(true);
    column->addWidget(words);
    column->addWidget(m_problem);
    column->addStretch();
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    QPushButton* const cancel = makeButton(QStringLiteral("contestCancel"), tr("Cancel"), this);
    cancel->setAutoDefault(false);
    m_save->setDefault(true);
    buttons->addWidget(cancel);
    buttons->addWidget(m_save);
    column->addLayout(buttons);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_save, &QPushButton::clicked, this, &ContestSetup::save);
    connect(contest, &ContestInProgress::changed, this, &ContestSetup::check);
    setMinimumWidth(420);
    check();
}

ContestSession ContestSetup::entered() const
{
    ContestSession out = m_before;
    if (m_mode && !m_change) { out.contest = m_mode->currentData().toString(); }
    out.call = m_call->text().trimmed().toUpper();
    out.sent = m_sent->text();
    out.power = m_power ? m_power->currentData().toInt() : 1;
    out.bonus = m_bonus ? m_bonus->text().toInt() : 0;
    return out;
}

void ContestSetup::check()
{
    // Signals come while the form is still being made.
    if (!m_save || !m_problem || !m_call || !m_sent || (m_fieldDay && !m_bonus)) { return; }
    if (!m_fieldDay && !m_sentTyped && !m_call->text().trimmed().isEmpty()) {
        LogEntry own;
        own.call = m_call->text();
        const int zone = ContactFields::derive(own).cqZone;
        const QString text = zone > 0 ? QString::number(zone) : QString();
        if (m_sent->text() != text) {
            m_sent->setText(text); // Which checks again.
            return;
        }
    }
    const QString away = m_contest->unavailableReason();
    const QString why = away.isEmpty() ? Contests::problem(entered()) : away;
    setWords(m_problem, why);
    m_save->setEnabled(why.isEmpty() && !m_busy);
}

void ContestSetup::save()
{
    m_busy = true;
    check();
    const auto done = [self = QPointer<ContestSetup>(this)](const QString& why) {
        if (!self) { return; }
        self->m_busy = false;
        self->check();
        if (why.isEmpty()) {
            self->accept();
        } else {
            setWords(self->m_problem, why);
        }
    };
    if (m_change) {
        m_contest->change(entered(), done);
    } else {
        m_contest->start(entered(), done);
    }
}

} // namespace NereusSDR
