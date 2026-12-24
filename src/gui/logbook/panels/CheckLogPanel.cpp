// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Check log panel of the station logbook.
#include "CheckLogPanel.h"

#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/PanelTable.h"
#include "models/logbook/LogbookAccess.h"

#include <QAbstractButton>
#include <QAbstractTableModel>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLocale>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kSettleMs = 250;
constexpr int kNarrow = 640; // Below this the rules are in a list to pull down.
// What is wrong matters most, then the fix, then when it was.
constexpr int kRoomForFix = 540;
constexpr int kRoomForDate = 660;
constexpr int kRulesWide = 224;
constexpr int kDuplicateSec = 10 * 60;
enum Column { DateColumn, CallColumn, WordsColumn, FixColumn, ButtonsColumn, Columns };

QStringList ownCalls()
{
    const AppSettings& settings = AppSettings::instance();
    return {settings.value(QStringLiteral("User/Callsign")).toString(), settings.value(QStringLiteral("StationCallsign")).toString()};
}

} // namespace

// A rule with how many contacts it finds.
class CheckLogPanel::RuleButton final : public QAbstractButton {
public:
    RuleButton(const LogChecks::Rule& rule, QWidget* parent) : QAbstractButton(parent)
    {
        setObjectName(QStringLiteral("checkRule_") + rule.id);
        setText(rule.title);
        setCheckable(true);
        setAutoExclusive(true);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        QFont words = font();
        words.setPixelSize(12);
        setFont(words);
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        setCount(-1);
    }
    void setCount(int count) // Below 0 it is not known.
    {
        m_count = count;
        const QString said = count < 0 ? tr("not checked") : count == 0 ? tr("nothing wrong") : contactsInWords(count);
        setAccessibleName(tr("%1, %2").arg(text(), said));
        update();
    }
    QSize sizeHint() const override { return {180, heightForWidth(180)}; }
    QSize minimumSizeHint() const override { return {120, 30}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override
    {
        return fontMetrics().boundingRect(QRect(0, 0, width - kAround - kForCount, 1000), Qt::TextWordWrap, text()).height() + 14;
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        const bool on = isChecked();
        p.setPen(on || hasFocus() ? colour(Style::kBlueBorder, "accent") : colour(Style::kOverlayBorder, "border"));
        QColor fill = on ? colour(Style::kBlueBg, "accent") : colour(underMouse() ? Style::kButtonHover : Style::kButtonBg, "button");
        if (on) { fill.setAlpha(80); }
        p.setBrush(fill);
        p.drawRoundedRect(box, 4, 4);
        const QRect inside = rect().adjusted(kAround / 2, 7, -kAround / 2, -7);
        p.setPen(m_count == 0 ? colour(Style::kTextSecondary, "text-secondary") : colour(Style::kTextPrimary, "text"));
        p.drawText(inside.adjusted(0, 0, -kForCount, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, text());
        if (m_count < 0) { return; }
        QFont bold = font();
        bold.setWeight(QFont::Bold);
        p.setFont(bold);
        p.setPen(m_count == 0 ? WorkspacePreview::statusColour(QColor(QLatin1String(Style::kGreenText)), "ok")
                              : colour(Style::kAmberText, "warn"));
        p.drawText(inside, Qt::AlignRight | Qt::AlignVCenter, m_count == 0 ? QStringLiteral("\u2713") : QLocale().toString(m_count));
    }

private:
    static constexpr int kAround = 18;
    static constexpr int kForCount = 42;
    int m_count{-1};
};

class CheckLogPanel::Rows final : public QAbstractTableModel {
public:
    using QAbstractTableModel::QAbstractTableModel;
    void set(const QVector<LogProblem>& problems)
    {
        beginResetModel();
        m_problems = problems;
        endResetModel();
    }
    const LogProblem& at(int row) const { return m_problems.at(row); }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : int(m_problems.size()); }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : Columns; }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation != Qt::Horizontal) { return {}; }
        if (role == Qt::TextAlignmentRole) { return QVariant(Qt::AlignLeft | Qt::AlignVCenter); }
        if (role != Qt::DisplayRole) { return {}; }
        switch (section) {
        case DateColumn: return CheckLogPanel::tr("Date (UTC)");
        case CallColumn: return CheckLogPanel::tr("Callsign");
        case WordsColumn: return CheckLogPanel::tr("What looks wrong");
        case FixColumn: return CheckLogPanel::tr("Suggested fix");
        default: return {};
        }
    }
    QVariant data(const QModelIndex& index, int role) const override
    {
        const LogProblem& problem = m_problems.at(index.row());
        if (role == Qt::ForegroundRole && index.column() == CallColumn) { return QColor(QLatin1String(kCallColour)); }
        if (role == Qt::ForegroundRole && index.column() == FixColumn && !problem.fix) {
            return colour(Style::kTextSecondary, "text-secondary");
        }
        if (role == Qt::ToolTipRole && index.column() == WordsColumn) { return problem.words.toHtmlEscaped(); }
        if (role != Qt::DisplayRole) { return {}; }
        switch (index.column()) {
        case DateColumn: return problem.utc.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
        case CallColumn: return problem.call;
        case WordsColumn: return problem.words;
        case FixColumn: return problem.fix ? problem.fixWords : CheckLogPanel::tr("Needs you");
        default: return {};
        }
    }

private:
    QVector<LogProblem> m_problems;
};

CheckLogPanel::CheckLogPanel(LogbookAccess* logbook, QWidget* parent)
    : LogbookPanel(parent), m_logbook(logbook), m_changer(new LogChanger(logbook, this)), m_rule(LogChecks::rules().first().id)
{
    setObjectName(QStringLiteral("checkLogPanel"));
    auto* across = new QHBoxLayout(this);
    across->setContentsMargins(0, 0, 0, 0);
    across->setSpacing(0);

    m_rules = new QScrollArea(this);
    m_rules->setObjectName(QStringLiteral("checkRules"));
    m_rules->setWidgetResizable(true);
    m_rules->setFrameShape(QFrame::NoFrame);
    m_rules->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_rules->setFixedWidth(kRulesWide);
    m_rules->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QScrollArea#checkRules, QWidget#checkRulesBody { background: transparent; }"), m_rules));
    auto* body = new QWidget;
    body->setObjectName(QStringLiteral("checkRulesBody"));
    auto* list = new QVBoxLayout(body);
    list->setContentsMargins(8, 8, 6, 8);
    list->setSpacing(5);
    m_ruleList = new QComboBox(this);
    m_ruleList->setObjectName(QStringLiteral("checkRuleList"));
    m_ruleList->setAccessibleName(tr("What to look for"));
    m_ruleList->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_ruleList->setMinimumContentsLength(10);
    m_ruleList->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), m_ruleList));
    for (const LogChecks::Rule& rule : LogChecks::rules()) {
        auto* button = new RuleButton(rule, body);
        connect(button, &QAbstractButton::clicked, this, [this, id = rule.id] { showRule(id); });
        m_ruleButtons.insert(rule.id, button);
        list->addWidget(button);
        m_ruleList->addItem(rule.title, rule.id);
    }
    list->addStretch(1);
    m_rules->setWidget(body);
    across->addWidget(m_rules);
    connect(m_ruleList, &QComboBox::activated, this, [this](int index) { showRule(m_ruleList->itemData(index).toString()); });

    auto* down = new QVBoxLayout;
    down->setContentsMargins(0, 0, 0, 0);
    down->setSpacing(0);
    across->addLayout(down, 1);
    auto* top = new QHBoxLayout;
    top->setContentsMargins(8, 8, 8, 4);
    top->setSpacing(5);
    m_title = makeLabel(QStringLiteral("checkTitle"), 14, Style::kTextPrimary, this, true);
    m_title->setWordWrap(true);
    top->addWidget(m_title, 1);
    top->addWidget(m_ruleList, 1);
    m_showInLog = makeButton(QStringLiteral("checkShowInLog"), tr("Show in log"), this);
    connect(m_showInLog, &QPushButton::clicked, this, [this] {
        LogFilter filter;
        filter.check = m_rule;
        emit contactsWanted(filter);
    });
    top->addWidget(m_showInLog);
    m_fixAll = makeButton(QStringLiteral("checkFixAll"), tr("Fix all"), this, true);
    connect(m_fixAll, &QPushButton::clicked, this, [this] { fix(found(m_rule)); });
    top->addWidget(m_fixAll);
    down->addLayout(top);
    m_hint = makeLabel(QStringLiteral("checkHint"), 12, Style::kTextSecondary, this);
    m_hint->setWordWrap(true);
    m_hint->setContentsMargins(8, 0, 8, 5);
    down->addWidget(m_hint);

    m_rows = new Rows(this);
    m_table = new PanelTable(QStringLiteral("checkTable"), 32, this);
    m_table->setAccessibleName(tr("What looks wrong"));
    m_table->setModel(m_rows);
    m_table->setRowWidgets([this](int row, QWidget* on) { return rowButtons(row, on); });
    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex& index) { open(m_rows->at(index.row())); });
    down->addWidget(m_table, 1);
    m_message = new UndoBar(QStringLiteral("checkMessage"), this);
    down->addWidget(m_message);

    m_timer.setInterval(kSettleMs);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &CheckLogPanel::check);
    if (logbook) {
        const auto later = [this] {
            m_stale = true;
            if (isVisible() && !m_timer.isActive()) { m_timer.start(); }
        };
        connect(logbook, &LogbookAccess::changed, this, later);
        connect(logbook, &LogbookAccess::stateChanged, this, later);
    }
    showFound();
    arrange();
}

CheckLogPanel::~CheckLogPanel() = default;

QString CheckLogPanel::title() const { return LogbookLayouts::panelTitle(id()); }

const QVector<LogProblem>& CheckLogPanel::found(const QString& rule) const
{
    static const QVector<LogProblem> none;
    const auto at = m_found.constFind(rule);
    return at == m_found.cend() ? none : *at;
}

void CheckLogPanel::showRule(const QString& rule)
{
    if (LogChecks::titleOf(rule).isEmpty()) { return; }
    m_rule = rule;
    showFound();
    m_table->scrollToTop();
}

void CheckLogPanel::check()
{
    m_timer.stop();
    if (m_checking || !isVisible()) { return; } // It looks again by itself then.
    m_stale = false;
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        m_problem = tr("There is no logbook in this window.");
        showFound();
        return;
    }
    struct Run {
        LogChecks::Page page;
        QHash<QString, QVector<LogProblem>> found;
        QString problem;
    };
    const auto run = std::make_shared<Run>();
    m_checking = true;
    log->inBatches(this, [run, own = ownCalls()](LogbookStore& store) {
        run->page = LogChecks::check(store, run->page.lastId, LogbookStore::kBatch, own);
        run->problem = store.error();
        for (const LogProblem& problem : std::as_const(run->page.problems)) { run->found[problem.rule].append(problem); }
        return run->page.more && run->problem.isEmpty();
    }, [this, run] {
        m_checking = false;
        m_problem = run->problem;
        if (m_problem.isEmpty()) {
            m_checked = true;
            m_found = run->found;
            for (QVector<LogProblem>& problems : m_found) {
                std::stable_sort(problems.begin(), problems.end(), [](const LogProblem& a, const LogProblem& b) { return a.utc > b.utc; });
            }
        }
        showFound();
        if (m_stale) { m_timer.start(); }
    });
}

void CheckLogPanel::showFound()
{
    const QVector<LogProblem>& problems = found(m_rule);
    const bool known = m_checked && m_problem.isEmpty();
    for (const LogChecks::Rule& rule : LogChecks::rules()) {
        const int count = known ? int(found(rule.id).size()) : -1;
        m_ruleButtons.value(rule.id)->setCount(count);
        const int row = m_ruleList->findData(rule.id);
        m_ruleList->setItemText(row, count > 0 ? tr("%1 (%2)").arg(rule.title, QLocale().toString(count)) : rule.title);
    }
    m_ruleButtons.value(m_rule)->setChecked(true);
    m_ruleList->setCurrentIndex(m_ruleList->findData(m_rule));
    setWords(m_title, LogChecks::titleOf(m_rule));

    const qsizetype fixes = std::count_if(problems.cbegin(), problems.cend(), [](const LogProblem& one) { return one.fix.has_value(); });
    m_fixAll->setText(fixes > 0 ? tr("Fix all %1").arg(QLocale().toString(fixes)) : tr("Fix all"));
    m_fixAll->setEnabled(fixes > 0 && !m_changer->isBusy());
    m_showInLog->setEnabled(!problems.isEmpty());
    // Beside the two buttons, why they cannot be used.
    QString hint;
    if (m_changer->isBusy()) {
        hint = tr("Saving…");
    } else if (!problems.isEmpty() && fixes == 0) {
        hint = tr("None of these has a certain fix, so each one needs you.");
    } else if (!problems.isEmpty() && fixes < problems.size()) {
        hint = tr("Fix all changes only those with a certain fix.");
    }
    setWords(m_hint, hint);
    m_hint->setVisible(!hint.isEmpty());
    m_table->setWords(!m_problem.isEmpty() ? m_problem : !m_checked ? tr("Checking the log…") : tr("Nothing wrong here."));
    const int at = m_table->verticalScrollBar() ? m_table->verticalScrollBar()->value() : 0;
    m_rows->set(problems);
    m_table->verticalScrollBar()->setValue(at);
}

QWidget* CheckLogPanel::rowButtons(int row, QWidget* parent)
{
    const LogProblem problem = m_rows->at(row);
    auto* box = new QWidget(parent);
    auto* across = new QHBoxLayout(box);
    across->setContentsMargins(4, 2, 4, 2);
    across->setSpacing(4);
    const auto button = [&](const QString& name, const QString& words, const QString& says, auto act) {
        QPushButton* const out = makeButton(name, words, box);
        out->setAccessibleName(tr("%1, %2").arg(words, problem.call));
        out->setToolTip(says);
        // Later, because it can take this row away.
        connect(out, &QPushButton::clicked, this, act, Qt::QueuedConnection);
        across->addWidget(out);
        return out;
    };
    QPushButton* const fixIt = button(QStringLiteral("checkFix"), tr("Fix"),
                                      problem.fix ? problem.fixWords.toHtmlEscaped() : tr("There is no certain fix. Open the contact to change it."),
                                      [this, problem] { fix({problem}); });
    fixIt->setEnabled(problem.fix.has_value() && !m_changer->isBusy());
    button(QStringLiteral("checkOpen"), tr("Open"), tr("Shows the contact in the Log panel"), [this, problem] { open(problem); });
    button(QStringLiteral("checkFine"), tr("It's fine"), tr("Not shown here again until the contact changes"),
           [this, problem] { setFine(problem, true); });
    return box;
}

void CheckLogPanel::fix(const QVector<LogProblem>& problems)
{
    if (m_changer->isBusy()) { return; }
    LogChanger::Job job;
    QString call;
    for (const LogProblem& problem : problems) {
        if (!problem.fix) { continue; }
        job.changes.append(*problem.fix);
        call = problem.call;
    }
    if (job.changes.isEmpty()) { return; }
    const qsizetype count = job.changes.size();
    job.title = count == 1 ? tr("Fixed %1").arg(call)
                           : tr("Fixed %1: %2").arg(contactsInWords(count), LogChecks::titleOf(problems.first().rule).toLower());
    job.said = [words = job.title](const LogChanger::Outcome& outcome) {
        return outcome.problem.isEmpty() ? words + u'.'
            : outcome.done == 0          ? outcome.problem
                                : tr("Fixed %1. %2").arg(partInWords(outcome.done, outcome.asked), outcome.problem);
    };
    m_changer->run(job, [this](const LogChanger::Outcome& outcome) {
        const auto undo = [this, group = outcome.group] {
            if (!m_logbook) { return; }
            m_logbook->undo(group, [self = QPointer<CheckLogPanel>(this)](const ApplyResult& result) {
                using Status = ApplyResult::Status;
                if (!self) { return; }
                self->m_message->say(result.status == Status::Applied || result.status == Status::AlreadyApplied ? tr("Undone.") : result.reason);
            });
        };
        m_message->say(outcome.words, outcome.group.isNull() ? std::function<void()>() : std::function<void()>(undo));
        showFound();
    });
    showFound();
}

void CheckLogPanel::open(const LogProblem& problem)
{
    LogFilter filter;
    filter.text = problem.call;
    // With the one it may be a copy of.
    filter.from = problem.rule == u"duplicate" ? problem.utc.addSecs(-kDuplicateSec) : problem.utc;
    filter.to = problem.utc;
    emit contactsWanted(filter);
    emit contactsChosen({problem.uid});
}

void CheckLogPanel::setFine(const LogProblem& problem, bool fine)
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) { return; }
    using Answer = QPair<bool, QString>;
    log->ask<Answer>(this, [problem, fine](LogbookStore& store) {
        const bool ok = LogChecks::setFine(store, problem, fine);
        return Answer{ok, store.error()};
    }, [this, problem, fine](const Answer& answer) {
        if (!answer.first) {
            m_message->say(answer.second);
            return;
        }
        // One that is being looked at now may have been read before this.
        if (m_checking) { m_stale = true; }
        QVector<LogProblem>& problems = m_found[problem.rule];
        const auto same = [&problem](const LogProblem& one) { return one.uid == problem.uid; };
        problems.removeIf(same);
        if (!fine) {
            const auto place = std::find_if(problems.cbegin(), problems.cend(), [&problem](const LogProblem& one) { return one.utc < problem.utc; });
            problems.insert(place, problem);
            m_message->say(tr("Undone."));
        } else {
            m_message->say(tr("%1 is not shown here again until the contact changes.").arg(problem.call),
                           [this, problem] { setFine(problem, false); });
        }
        showFound();
    });
}

void CheckLogPanel::arrange()
{
    const bool narrow = width() < kNarrow;
    m_rules->setVisible(!narrow);
    m_title->setVisible(!narrow);
    m_ruleList->setVisible(narrow);
    const int room = width() - (narrow ? 0 : kRulesWide);
    const bool fixes = room >= kRoomForFix;
    const bool dates = room >= kRoomForDate;
    m_table->setColumnHidden(FixColumn, !fixes);
    m_table->setColumnHidden(DateColumn, !dates);
    QHeaderView* const header = m_table->horizontalHeader();
    header->resizeSection(DateColumn, 122);
    header->resizeSection(CallColumn, 82);
    header->resizeSection(FixColumn, 124);
    header->resizeSection(ButtonsColumn, 176);
    header->setSectionResizeMode(WordsColumn, QHeaderView::Stretch);
}

void CheckLogPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    arrange();
}

void CheckLogPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    if (m_stale) { check(); }
}

} // namespace NereusSDR
