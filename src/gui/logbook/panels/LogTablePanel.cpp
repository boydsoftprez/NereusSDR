// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Log panel of the station logbook.
#include "LogTablePanel.h"

#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/Awards.h"
#include "core/logbook/LogChecks.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogFiles.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/logbook/BandColours.h"
#include "gui/logbook/ContactActions.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogDateBar.h"
#include "gui/logbook/LogExporter.h"
#include "gui/logbook/LogTableModel.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/LogbookAccess.h"

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTimeZone>
#include <QVBoxLayout>

#include <algorithm>
#include <tuple>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr auto kColumnsKey = "Logbook/LogColumns";
constexpr int kSettleMs = 250;
constexpr int kTypingMs = 100; // The search answers within 200 ms of the last letter.
constexpr int kNarrow = 640; // Below this the filters take the table's place.
constexpr int kSidebar = 204;
constexpr int kRow = 23;
constexpr int kRoomForDates = 240;
const QStringList kAutomatic{QStringLiteral("utc"),  QStringLiteral("call"),  QStringLiteral("freq"),
                             QStringLiteral("band"), QStringLiteral("mode"),  QStringLiteral("sent"),
                             QStringLiteral("rcvd"), QStringLiteral("name"),  QStringLiteral("country"),
                             QStringLiteral("miles"), QStringLiteral("confirmed")};
// Which of them go first where there is little room.
const QStringList kGivesWay{QStringLiteral("rcvd"), QStringLiteral("sent"), QStringLiteral("miles"),
                            QStringLiteral("name"), QStringLiteral("freq"), QStringLiteral("confirmed"),
                            QStringLiteral("mode"), QStringLiteral("country")};
const QStringList kStretches{QStringLiteral("name"), QStringLiteral("qth"), QStringLiteral("country"), QStringLiteral("comment")};

QString modeGroupName(const QString& group)
{
    return group == u"PHONE" ? LogTablePanel::tr("Phone") : group == u"DATA" ? LogTablePanel::tr("Data") : group;
}

QString continentName(const QString& code)
{
    static const QHash<QString, const char*> names{
        {QStringLiteral("NA"), QT_TRANSLATE_NOOP("NereusSDR::LogTablePanel", "North America")},
        {QStringLiteral("SA"), QT_TRANSLATE_NOOP("NereusSDR::LogTablePanel", "South America")},
        {QStringLiteral("EU"), QT_TRANSLATE_NOOP("NereusSDR::LogTablePanel", "Europe")},
        {QStringLiteral("AF"), QT_TRANSLATE_NOOP("NereusSDR::LogTablePanel", "Africa")},
        {QStringLiteral("AS"), QT_TRANSLATE_NOOP("NereusSDR::LogTablePanel", "Asia")},
        {QStringLiteral("OC"), QT_TRANSLATE_NOOP("NereusSDR::LogTablePanel", "Oceania")},
        {QStringLiteral("AN"), QT_TRANSLATE_NOOP("NereusSDR::LogTablePanel", "Antarctica")}};
    const auto name = names.constFind(code);
    return name == names.cend() ? code : LogTablePanel::tr(*name);
}

// "2026", "2026-03" or "2026-03-14", as the first or the last day of that.
QDate dateIn(const QString& text, bool last)
{
    const QString words = text.trimmed();
    if (const QDate day = QDate::fromString(words, QStringLiteral("yyyy-MM-dd")); day.isValid()) { return day; }
    if (const QDate month = QDate::fromString(words + QStringLiteral("-01"), QStringLiteral("yyyy-MM-dd")); month.isValid()) {
        return last ? month.addDays(month.daysInMonth() - 1) : month;
    }
    const QDate year = QDate::fromString(words + QStringLiteral("-01-01"), QStringLiteral("yyyy-MM-dd"));
    return year.isValid() && last ? QDate(year.year(), 12, 31) : year;
}

QString wordsFor(const QDateTime& at) { return at.isValid() ? at.toUTC().toString(QStringLiteral("yyyy-MM-dd")) : QString(); }

void toggle(QStringList& list, const QString& value, bool on)
{
    list.removeAll(value);
    if (on) { list.append(value); }
}

} // namespace

// One choice of a filter with how many contacts it would show. A band has a
// line in its color.
class LogTablePanel::Chip final : public QAbstractButton {
public:
    Chip(const QString& name, const QString& words, const QColor& line, QWidget* parent)
        : QAbstractButton(parent), m_name(name), m_line(line)
    {
        setText(words);
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        QFont small = font();
        small.setPixelSize(12);
        setFont(small);
        setCount(-1);
    }
    QString name() const { return m_name; }
    void setCount(qint64 count)
    {
        m_count = count < 0 ? QString() : QLocale().toString(count);
        setAccessibleName(count < 0 ? text() : LogTablePanel::tr("%1, %2").arg(text(), contactsInWords(count)));
        updateGeometry();
        update();
    }
    QSize sizeHint() const override
    {
        const int count = m_count.isEmpty() ? 0 : QFontMetrics(countFont()).horizontalAdvance(m_count) + 4;
        return {fontMetrics().horizontalAdvance(text()) + count + 14, 22};
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        const bool on = isChecked();
        p.setPen(on || hasFocus() ? colour(Style::kBlueBorder, "accent") : colour(Style::kOverlayBorder, "border"));
        QColor fill = on ? colour(Style::kBlueBg, "accent") : colour(underMouse() ? Style::kButtonHover : Style::kButtonBg, "button");
        if (on) { fill.setAlpha(110); }
        p.setBrush(fill);
        p.drawRoundedRect(box, 3, 3);
        if (m_line.isValid()) { p.fillRect(QRectF(2, height() - 3, width() - 4, 2), m_line); }
        p.setPen(isEnabled() ? colour(Style::kTextPrimary, "text") : colour(Style::kDisabledText, "text-tertiary"));
        const QRect inside = rect().adjusted(7, 0, -7, -1);
        p.drawText(inside, Qt::AlignLeft | Qt::AlignVCenter, text());
        p.setPen(on ? colour(Style::kTextPrimary, "text") : colour(Style::kTextSecondary, "text-secondary"));
        p.setFont(countFont());
        p.drawText(inside, Qt::AlignRight | Qt::AlignVCenter, m_count);
    }

private:
    QFont countFont() const
    {
        QFont out = font();
        out.setPixelSize(11);
        return out;
    }
    const QString m_name;
    const QColor m_line;
    QString m_count;
};

// Says so when there is nothing in it.
class LogTablePanel::Table final : public QTableView {
public:
    using QTableView::QTableView;
    void setWords(const QString& words)
    {
        m_words = words;
        viewport()->update();
    }

protected:
    void paintEvent(QPaintEvent* event) override
    {
        QTableView::paintEvent(event);
        if (model()->rowCount() > 0 || m_words.isEmpty()) { return; }
        QPainter p(viewport());
        p.setPen(colour(Style::kTextSecondary, "text-secondary"));
        p.drawText(viewport()->rect().adjusted(12, 8, -12, -8), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_words);
    }

private:
    QString m_words;
};

class LogTablePanel::Cells final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QString& column = LogFiles::columns().at(index.column()).id;
        QStyleOptionViewItem cell = option;
        initStyleOption(&cell, index);
        cell.state &= ~QStyle::State_HasFocus; // The whole row is what is chosen.
        if (column == u"call" || column == u"confirmed") {
            const QColor tone = column == u"call"
                ? QColor(QLatin1String(kCallColour))
                : WorkspacePreview::statusColour(QColor(QLatin1String(Style::kGreenText)), "ok");
            cell.palette.setColor(QPalette::Text, tone);
            if (!(cell.state & QStyle::State_Selected)) { cell.palette.setColor(QPalette::HighlightedText, tone); }
            cell.font.setWeight(QFont::DemiBold);
        }
        if (column == u"country") { CountryFlags::putInCell(&cell); }
        const QString band = index.data(LogTableModel::BandRole).toString();
        if (column != u"band" || band.isEmpty()) {
            (cell.widget ? cell.widget->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &cell, p, cell.widget);
            return;
        }
        cell.text.clear();
        (cell.widget ? cell.widget->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &cell, p, cell.widget);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        QFont small = cell.font;
        small.setPixelSize(11);
        small.setWeight(QFont::Bold);
        p->setFont(small);
        const int wide = std::max(36, p->fontMetrics().horizontalAdvance(band) + 10);
        const QRectF pill(cell.rect.left() + 3, cell.rect.center().y() - 7.5, std::min(wide, cell.rect.width() - 4), 16);
        p->setPen(Qt::NoPen);
        p->setBrush(bandColour(band));
        p->drawRoundedRect(pill, 3, 3);
        p->setPen(QColor(0x06, 0x10, 0x1a));
        p->drawText(pill, Qt::AlignCenter, band);
        p->restore();
    }
};

LogTablePanel::LogTablePanel(LogbookAccess* logbook, QWidget* parent, std::function<QDateTime()> now)
    : LogbookPanel(parent)
    , m_logbook(logbook)
    , m_now(now ? std::move(now) : [] { return QDateTime::currentDateTimeUtc(); })
    , m_model(new LogTableModel(logbook, this))
    , m_actions(new ContactActions(logbook, this, m_now))
{
    connect(m_actions, &ContactActions::said, this, &LogTablePanel::say);
    setObjectName(QStringLiteral("logTablePanel"));
    m_across = new QHBoxLayout(this);
    m_across->setContentsMargins(0, 0, 0, 0);
    m_across->setSpacing(0);
    m_across->addWidget(makeFilters());
    m_down = new QVBoxLayout;
    m_down->setSpacing(0);
    m_across->addLayout(m_down, 1);

    m_top = new QGridLayout;
    m_top->setContentsMargins(8, 5, 6, 5);
    m_top->setHorizontalSpacing(4);
    m_top->setVerticalSpacing(4);
    m_top->setColumnStretch(0, 1);
    m_crumbs = new QWidget(this);
    m_crumbs->setObjectName(QStringLiteral("logCrumbs"));
    new FlowLayout(m_crumbs, 4);
    m_edit = makeButton(QStringLiteral("logEdit"), tr("Edit…"), this);
    connect(m_edit, &QPushButton::clicked, this, &LogTablePanel::editSelected);
    m_more = makeButton(QStringLiteral("logMore"), tr("More"), this);
    connect(m_more, &QPushButton::clicked, this, [this] {
        const std::unique_ptr<QMenu> menu(menuForSelected(m_more));
        menu->exec(m_more->mapToGlobal(QPoint(0, m_more->height())));
    });
    m_filtersButton = makeButton(QStringLiteral("logFilters"), tr("Filters"), this);
    m_filtersButton->setCheckable(true);
    connect(m_filtersButton, &QPushButton::clicked, this, [this](bool on) {
        (m_narrow ? m_filtersNarrow : m_filtersWide) = on;
        arrange();
    });
    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(4);
    for (QPushButton* const button : {m_edit, m_more, m_filtersButton}) { buttons->addWidget(button); }
    m_top->addLayout(buttons, 0, 1, Qt::AlignTop);
    m_down->addLayout(m_top);

    m_table = new Table(this);
    m_table->setObjectName(QStringLiteral("logTable"));
    m_table->setAccessibleName(tr("Contacts"));
    m_table->setModel(m_model);
    m_table->setItemDelegate(new Cells(m_table));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setShowGrid(false);
    m_table->setWordWrap(false);
    m_table->setTabKeyNavigation(false);
    m_table->setFrameShape(QFrame::NoFrame);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    m_table->setMinimumSize(0, 0);
    QFont cells = m_table->font();
    cells.setPixelSize(12);
    m_table->setFont(cells);
    m_table->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QTableView { background: %1; color: %2; selection-background-color: %3; selection-color: %4; }"
                       "QHeaderView::section { background: %5; color: %2; border: none; padding: 3px 4px; }")
            .arg(Style::kPanelBg, Style::kTextPrimary, Style::kButtonAltHover, Style::kBlueText, Style::kButtonBg), m_table));
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_table->verticalHeader()->setMinimumSectionSize(kRow);
    m_table->verticalHeader()->setDefaultSectionSize(kRow);
    QHeaderView* const header = m_table->horizontalHeader();
    header->setFont(cells);
    header->setSectionsClickable(true);
    header->setSortIndicatorShown(true);
    header->setHighlightSections(false);
    header->setSectionResizeMode(QHeaderView::Fixed);
    header->setMinimumSectionSize(20);
    m_crumbs->installEventFilter(this);
    m_table->installEventFilter(this);
    m_table->viewport()->installEventFilter(this);
    m_down->addWidget(m_table, 1);
    m_dates = new LogDateBar(this);
    m_dates->setObjectName(QStringLiteral("logDates"));
    connect(m_dates, &LogDateBar::picked, this, &LogTablePanel::pickDates);
    m_down->addWidget(m_dates);
    m_down->addWidget(makeMessage());

    connect(header, &QHeaderView::sectionClicked, this, [this](int section) {
        const LogFiles::Column& column = LogFiles::columns().at(section);
        const LogSort now = m_model->order();
        if (LogTableModel::sortName(column.id).isEmpty()) {
            say(tr("The log cannot be sorted by %1.").arg(column.title));
            sortBy(now.column, now.descending); // The header has moved its arrow already.
            return;
        }
        const QString name = LogTableModel::sortName(column.id);
        sortBy(name, now.column == name ? !now.descending : name == u"utc");
    });
    connect(m_table, &QTableView::doubleClicked, this, &LogTablePanel::editSelected);
    connect(m_table, &QTableView::customContextMenuRequested, this, [this](const QPoint& at) {
        const std::unique_ptr<QMenu> menu(menuForSelected(m_table));
        menu->exec(m_table->viewport()->mapToGlobal(at));
    });
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this, &LogTablePanel::takeSelection);
    connect(m_table->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int first) {
        m_model->look(first, first + m_table->viewport()->height() / kRow + 1);
    });
    connect(m_model, &LogTableModel::replacing, this, [this] {
        m_restoring = true;
        if (std::exchange(m_resolving, false)) { // Its rows are others now.
            ++m_selecting;
            m_selected.clear();
            m_whenSelected = {};
        }
    });
    connect(m_model, &LogTableModel::replaced, this, [this] {
        m_table->setWords(isWholeLog() ? tr("There are no contacts in the log.") : tr("No contacts match these filters."));
        restoreSelection();
        const int first = m_table->verticalScrollBar()->value();
        m_model->look(first, first + m_table->viewport()->height() / kRow + 1);
        showCrumbs();
    });
    connect(m_model, &LogTableModel::failed, this, [this](const QString& reason) {
        m_restoring = false;
        if (m_model->rowCount() == 0) { m_table->setWords(reason); }
        say(reason);
        showSelection();
    });

    m_changedTimer.setInterval(kSettleMs);
    m_changedTimer.setSingleShot(true);
    connect(&m_changedTimer, &QTimer::timeout, this, &LogTablePanel::readAgain);
    m_searchTimer.setInterval(kTypingMs);
    m_searchTimer.setSingleShot(true);
    connect(&m_searchTimer, &QTimer::timeout, this, [this] {
        LogFilter filter = m_filter;
        filter.text = m_search->text().trimmed();
        if (filter.text != m_filter.text) { setFilter(filter); }
    });
    if (logbook) {
        const auto later = [this] {
            m_stale = true;
            if (isVisible() && !m_changedTimer.isActive()) { m_changedTimer.start(); }
        };
        connect(logbook, &LogbookAccess::changed, this, later);
        connect(logbook, &LogbookAccess::stateChanged, this, later);
    }
    m_model->setQuery(m_filter, LogSort());
    sortBy(QStringLiteral("utc"), true);
    readChoices();
    m_stale = false;
    showChoices();
    showCrumbs();
    showSelection();
    arrange();
}

LogTablePanel::~LogTablePanel() = default;

QString LogTablePanel::title() const { return LogbookLayouts::panelTitle(id()); }

// ---- what it is made of ---------------------------------------------------

QWidget* LogTablePanel::makeFilters()
{
    m_filters = new QScrollArea(this);
    m_filters->setObjectName(QStringLiteral("logSidebar"));
    m_filters->setWidgetResizable(true);
    m_filters->setFrameShape(QFrame::NoFrame);
    m_filters->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_filters->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QScrollArea#logSidebar { background: transparent; border-right: 1px solid %1; }"
                       "QWidget#logSidebarBody { background: transparent; }").arg(Style::kBorderSubtle), m_filters));
    auto* body = new QWidget;
    body->setObjectName(QStringLiteral("logSidebarBody"));
    m_sidebarColumn = new QVBoxLayout(body);
    m_sidebarColumn->setContentsMargins(8, 6, 8, 8);
    m_sidebarColumn->setSpacing(4);

    m_search = new QLineEdit(this);
    m_search->setObjectName(QStringLiteral("logSearch"));
    m_search->setPlaceholderText(tr("Search anything"));
    m_search->setAccessibleName(tr("Search callsign, name, place, country, grid and comment"));
    m_search->setToolTip(tr("Finds words in the callsign, name, place, country, grid and comment"));
    m_search->setClearButtonEnabled(true);
    dressField(m_search);
    connect(m_search, &QLineEdit::textEdited, this, [this] { m_searchTimer.start(); });
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString& text) { // The clear button is no edit.
        if (text.isEmpty()) { m_searchTimer.start(); }
    });

    const auto heading = [this, body](const QString& words) {
        QLabel* const label = makeLabel(QStringLiteral("logHeading"), 12, Style::kTextSecondary, body);
        label->setText(words);
        m_sidebarColumn->addSpacing(4);
        m_sidebarColumn->addWidget(label);
    };
    const auto chips = [this, body](const QString& name) {
        auto* box = new QWidget(body);
        box->setObjectName(name);
        new FlowLayout(box, 4);
        m_sidebarColumn->addWidget(box);
        return box;
    };
    const auto chip = [](QWidget* box, const QString& name, const QString& words) {
        auto* out = new Chip(name, words, {}, box);
        out->setObjectName(QStringLiteral("logChip_") + name);
        box->layout()->addWidget(out);
        return out;
    };
    m_filtersProblem = makeLabel(QStringLiteral("logFiltersProblem"), 12, Style::kAmberText, body);
    m_filtersProblem->setWordWrap(true);
    m_filtersProblem->setText(tr("This log can only be searched by words for now."));
    m_sidebarColumn->addWidget(m_filtersProblem);
    heading(tr("Band"));
    m_bandChips = chips(QStringLiteral("logBandChips"));
    heading(tr("Mode"));
    m_modeChips = chips(QStringLiteral("logModeChips"));
    heading(tr("Where"));
    m_continentChips = chips(QStringLiteral("logContinentChips"));
    m_country = new QComboBox(body);
    m_country->setObjectName(QStringLiteral("logCountry"));
    m_country->setAccessibleName(tr("Country"));
    m_country->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_country->setMinimumContentsLength(8);
    m_country->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), m_country));
    connect(m_country, &QComboBox::activated, this, [this](int index) {
        LogFilter filter = m_filter;
        const QString name = m_country->itemData(index).toString();
        filter.countries = name.isEmpty() ? QStringList() : QStringList{name};
        setFilter(filter);
    });
    m_sidebarColumn->addWidget(m_country);

    heading(tr("When"));
    QWidget* const when = chips(QStringLiteral("logDateChips"));
    for (const auto& [name, words] : {std::pair<QString, QString>{"7days", tr("7 days")}, {"30days", tr("30 days")},
                                      {"thisYear", tr("This year")}, {"lastYear", tr("Last year")}}) {
        Chip* const button = chip(when, name, words);
        connect(button, &QAbstractButton::clicked, this, [this, name](bool on) {
            const QDate today = m_now().toUTC().date();
            const int year = today.year() - (name == u"lastYear" ? 1 : 0);
            if (!on) {
                pickDates({}, {});
            } else if (name.endsWith(u"days")) {
                pickDates(today.addDays(name == u"7days" ? -6 : -29), {});
            } else {
                pickDates(QDate(year, 1, 1), QDate(year, 12, 31));
            }
        });
        m_dateChips.insert(name, button);
    }
    auto* dates = new QHBoxLayout;
    dates->setSpacing(4);
    const auto date = [this, body, dates](const QString& name, const QString& hint) {
        auto* edit = new QLineEdit(body);
        edit->setObjectName(name);
        edit->setPlaceholderText(hint);
        edit->setAccessibleName(tr("%1 this date, year first").arg(hint));
        edit->setToolTip(tr("A date such as 2026-03-14, a month such as 2026-03 or a year. UTC"));
        dressField(edit);
        edit->setMinimumWidth(0);
        connect(edit, &QLineEdit::editingFinished, this, [this] {
            const QDate from = dateIn(m_from->text(), false);
            const QDate to = dateIn(m_to->text(), true);
            const bool wrong = (!m_from->text().trimmed().isEmpty() && !from.isValid())
                || (!m_to->text().trimmed().isEmpty() && !to.isValid());
            const bool turned = from.isValid() && to.isValid() && from > to;
            m_dateProblem->setText(wrong ? tr("Write a date as 2026-03-14.") : tr("The first date is after the last."));
            m_dateProblem->setVisible(wrong || turned);
            if (!wrong && !turned && (from != m_filter.from.date() || to != m_filter.to.date())) { pickDates(from, to); }
        });
        dates->addWidget(edit);
        return edit;
    };
    m_from = date(QStringLiteral("logFrom"), tr("From"));
    m_to = date(QStringLiteral("logTo"), tr("To"));
    m_sidebarColumn->addLayout(dates);
    m_dateProblem = makeLabel(QStringLiteral("logDateProblem"), 12, Style::kRedBorder, body);
    m_dateProblem->setWordWrap(true);
    m_dateProblem->hide();
    m_sidebarColumn->addWidget(m_dateProblem);

    heading(tr("Status"));
    QWidget* const status = chips(QStringLiteral("logStatusChips"));
    m_confirmed = chip(status, QStringLiteral("confirmed"), tr("Confirmed"));
    m_notConfirmed = chip(status, QStringLiteral("notConfirmed"), tr("Not confirmed"));
    for (const auto& [first, words, tip] : {
             std::tuple{"country", tr("New country"), tr("Your first contact with each country")},
             std::tuple{"band", tr("New on band"), tr("The first contact with a country on each further band")},
             std::tuple{"state", tr("New state"), tr("The first contact with each further one of the United States")}}) {
        const QString name = QString::fromLatin1(first);
        Chip* const button = chip(status, QStringLiteral("first_") + name, words);
        button->setToolTip(tip);
        connect(button, &QAbstractButton::clicked, this, [this, name](bool on) {
            LogFilter filter = m_filter;
            filter.first = on ? name : QString();
            setFilter(filter);
        });
        m_firsts.insert(name, button);
    }
    m_deleted = chip(status, QStringLiteral("deleted"), tr("Deleted"));
    m_confirmed->setToolTip(tr("Confirmed for awards, by LoTW or a card"));
    const auto confirmed = [this](int value) {
        return [this, value](bool on) {
            LogFilter filter = m_filter;
            filter.confirmed = on ? value : -1;
            setFilter(filter);
        };
    };
    connect(m_confirmed, &QAbstractButton::clicked, this, confirmed(1));
    connect(m_notConfirmed, &QAbstractButton::clicked, this, confirmed(0));
    connect(m_deleted, &QAbstractButton::clicked, this, [this](bool on) {
        LogFilter filter = m_filter;
        filter.deleted = on;
        setFilter(filter);
    });
    m_noneDeleted = makeLabel(QStringLiteral("logNoneDeleted"), 12, Style::kTextSecondary, status);
    m_noneDeleted->setText(tr("Nothing has been deleted"));
    status->layout()->addWidget(m_noneDeleted);
    m_sidebarColumn->addStretch(1);
    m_filters->setWidget(body);
    return m_filters;
}

QWidget* LogTablePanel::makeMessage()
{
    m_message = new QWidget(this);
    m_message->setObjectName(QStringLiteral("logMessage"));
    m_message->setAttribute(Qt::WA_StyledBackground);
    m_message->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QWidget#logMessage { background: %1; border-top: 1px solid %2; }").arg(Style::kButtonBg, Style::kBorder),
        m_message));
    auto* row = new QHBoxLayout(m_message);
    row->setContentsMargins(8, 3, 6, 3);
    m_messageWords = makeLabel(QStringLiteral("logMessageWords"), 12, Style::kTextPrimary, m_message);
    m_messageWords->setWordWrap(true);
    row->addWidget(m_messageWords, 1);
    m_undo = makeButton(QStringLiteral("logUndo"), tr("Undo"), m_message);
    connect(m_undo, &QPushButton::clicked, this, [this] {
        m_undo->setEnabled(false);
        m_actions->undo(m_undoGroup);
    });
    row->addWidget(m_undo);
    QPushButton* const close = makeButton(QStringLiteral("logMessageClose"), tr("Close"), m_message);
    connect(close, &QPushButton::clicked, m_message, &QWidget::hide);
    row->addWidget(close);
    m_message->hide();
    return m_message;
}

void LogTablePanel::say(const QString& words, const QUuid& undoGroup)
{
    m_undoGroup = undoGroup;
    m_leftOut = false;
    setWords(m_messageWords, words);
    m_undo->setVisible(!undoGroup.isNull());
    m_undo->setEnabled(true);
    m_message->setVisible(!words.isEmpty());
}

// Beside the table where there is room, and otherwise in its place.
void LogTablePanel::arrange()
{
    m_narrow = width() < kNarrow;
    const bool filters = m_narrow ? m_filtersNarrow : m_filtersWide;
    const bool searchBeside = !m_narrow && filters;
    const bool typing = m_search->hasFocus();
    m_top->removeWidget(m_search);
    m_top->removeWidget(m_crumbs);
    m_sidebarColumn->removeWidget(m_search);
    if (searchBeside) {
        m_sidebarColumn->insertWidget(0, m_search);
        m_top->addWidget(m_crumbs, 0, 0);
    } else {
        m_top->addWidget(m_search, 0, 0);
        m_top->addWidget(m_crumbs, 1, 0, 1, 2);
    }
    m_search->show();
    if (typing) { m_search->setFocus(); }
    m_across->removeWidget(m_filters);
    m_down->removeWidget(m_filters);
    if (m_narrow) {
        m_down->insertWidget(1, m_filters, 1);
        m_filters->setMinimumWidth(0);
        m_filters->setMaximumWidth(QWIDGETSIZE_MAX);
    } else {
        m_across->insertWidget(0, m_filters);
        m_filters->setFixedWidth(kSidebar);
    }
    m_filters->setVisible(filters);
    const bool table = !(m_narrow && filters);
    m_table->setVisible(table);
    m_dates->setVisible(table && height() >= kRoomForDates);
    m_filtersButton->setChecked(filters);
    m_filtersButton->setToolTip(m_narrow && filters ? tr("Shows the contacts again") : tr("Bands, modes, places and dates"));
    fitColumns();
    showWholeLog();
}

bool LogTablePanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_crumbs && event->type() == QEvent::Resize) { showWholeLog(); }
    if (watched == m_table->viewport() && event->type() == QEvent::Resize) {
        fitColumns();
        const int first = m_table->verticalScrollBar()->value();
        m_model->look(first, first + m_table->viewport()->height() / kRow + 1);
    }
    if (watched == m_table && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            editSelected();
            return true;
        }
        if (key == Qt::Key_Delete || key == Qt::Key_Backspace) {
            if (!m_filter.deleted) { deleteSelected(); }
            return true;
        }
    }
    return LogbookPanel::eventFilter(watched, event);
}

void LogTablePanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    if (m_narrow != (width() < kNarrow) || m_dates->isVisibleTo(this) != (m_table->isVisibleTo(this) && height() >= kRoomForDates)) {
        arrange();
    }
}

void LogTablePanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    if (m_stale) { readAgain(); }
}

// ---- filters --------------------------------------------------------------

bool LogTablePanel::isWholeLog() const { return m_filter.toJson() == LogFilter().toJson(); }

void LogTablePanel::showFilter(const LogFilter& filter)
{
    m_searchTimer.stop();
    m_search->setText(filter.text);
    m_filtersNarrow = false;
    setFilter(filter);
    arrange();
}

void LogTablePanel::setFilter(const LogFilter& filter)
{
    m_searchTimer.stop();
    m_filter = filter;
    m_model->setQuery(m_filter, m_model->order());
    m_table->scrollToTop();
    m_dates->setPicked(filter.from.date(), filter.to.date());
    m_from->setText(wordsFor(filter.from));
    m_to->setText(wordsFor(filter.to));
    m_dateProblem->hide();
    showChoices();
    showCrumbs();
    showSelection();
    readChoices();
    emit filterChosen(m_filter);
}

void LogTablePanel::pickDates(const QDate& from, const QDate& to)
{
    LogFilter filter = m_filter;
    filter.from = from.isValid() ? QDateTime(from, QTime(0, 0), QTimeZone::utc()) : QDateTime();
    filter.to = to.isValid() ? QDateTime(to, QTime(23, 59, 59), QTimeZone::utc()) : QDateTime();
    setFilter(filter);
}

void LogTablePanel::readAgain()
{
    m_changedTimer.stop();
    if (!isVisible()) {
        m_stale = true;
        return;
    }
    m_stale = false;
    m_model->refresh();
    readChoices();
}

void LogTablePanel::readChoices()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    const int asked = ++m_choicesAsked;
    if (m_choicesDropped) { *m_choicesDropped = true; }
    m_choicesDropped = std::make_shared<std::atomic<bool>>(false);
    if (!log) {
        m_choicesKnown = false;
        showChoices();
        return;
    }
    struct Counting {
        LogChoices choices;
        int part{0};
    };
    const auto counting = std::make_shared<Counting>();
    log->inBatches(this, [counting, filter = m_filter, dropped = m_choicesDropped](LogbookStore& store) {
        if (*dropped || !store.choices(filter, counting->part, counting->choices)) { return false; }
        ++counting->part;
        return true;
    }, [this, counting, asked] {
        if (asked != m_choicesAsked) { return; }
        constexpr int kParts = 6;
        m_choicesKnown = counting->part == kParts;
        if (m_choicesKnown) { m_choices = counting->choices; }
        showChoices();
        showCrumbs();
    });
}

void LogTablePanel::showChoices()
{
    const auto fill = [this](QWidget* box, const QStringList& names, const QMap<QString, qint64>& counts, const QStringList& on,
                             const std::function<QString(const QString&)>& words, bool band, QStringList LogFilter::*list) {
        const QList<QAbstractButton*> before = box->findChildren<QAbstractButton*>(Qt::FindDirectChildrenOnly);
        QStringList had;
        for (const QAbstractButton* const button : before) { had << static_cast<const Chip*>(button)->name(); }
        if (had != names) {
            for (QAbstractButton* const button : before) {
                box->layout()->removeWidget(button);
                button->hide();
                button->setParent(nullptr);
                button->deleteLater();
            }
            for (const QString& name : names) {
                auto* chip = new Chip(name, words(name), band ? bandColour(name) : QColor(), box);
                chip->setObjectName(QStringLiteral("logChip_") + name);
                connect(chip, &QAbstractButton::clicked, this, [this, name, list](bool checked) {
                    LogFilter filter = m_filter;
                    toggle(filter.*list, name, checked);
                    setFilter(filter);
                });
                box->layout()->addWidget(chip);
                chip->show();
            }
        }
        for (QAbstractButton* const button : box->findChildren<QAbstractButton*>(Qt::FindDirectChildrenOnly)) {
            auto* const chip = static_cast<Chip*>(button);
            chip->setChecked(on.contains(chip->name()));
            chip->setCount(m_choicesKnown ? counts.value(chip->name()) : -1);
            chip->setEnabled(m_choicesKnown);
        }
    };
    QStringList bands;
    QStringList others = m_choices.allBands;
    for (const QString& band : m_filter.bands) {
        if (!others.contains(band)) { others << band; }
    }
    for (const QString& band : ContactFields::bandNames()) {
        if (others.removeAll(band) > 0) { bands << band; }
    }
    bands << others;
    fill(m_bandChips, bands, m_choices.bands, m_filter.bands, [](const QString& name) { return name; }, true, &LogFilter::bands);
    fill(m_modeChips, {QStringLiteral("CW"), QStringLiteral("PHONE"), QStringLiteral("DATA")}, m_choices.modeGroups,
         m_filter.modeGroups, modeGroupName, false, &LogFilter::modeGroups);
    fill(m_continentChips, {QStringLiteral("NA"), QStringLiteral("SA"), QStringLiteral("EU"), QStringLiteral("AF"),
                            QStringLiteral("AS"), QStringLiteral("OC")},
         m_choices.continents, m_filter.continents, continentName, false, &LogFilter::continents);

    m_country->clear();
    m_country->addItem(tr("Any country"), QString());
    for (auto it = m_choices.countries.cbegin(); it != m_choices.countries.cend(); ++it) {
        m_country->addItem(tr("%1 (%2)").arg(it.key(), QLocale().toString(it.value())), it.key());
    }
    int country = m_filter.countries.isEmpty() ? 0 : m_country->findData(m_filter.countries.first());
    if (country < 0 || m_filter.countries.size() > 1) {
        m_country->insertItem(1, m_filter.countries.join(QStringLiteral(", ")), m_filter.countries.first());
        country = 1;
    }
    m_country->setCurrentIndex(country);
    m_country->setEnabled(m_choicesKnown);

    const QDate today = m_now().toUTC().date();
    const QDate from = m_filter.from.date();
    const QDate to = m_filter.to.date();
    const auto wholeYear = [&](int year) { return from == QDate(year, 1, 1) && to == QDate(year, 12, 31); };
    m_dateChips.value(QStringLiteral("7days"))->setChecked(from == today.addDays(-6) && !to.isValid());
    m_dateChips.value(QStringLiteral("30days"))->setChecked(from == today.addDays(-29) && !to.isValid());
    m_dateChips.value(QStringLiteral("thisYear"))->setChecked(wholeYear(today.year()));
    m_dateChips.value(QStringLiteral("lastYear"))->setChecked(wholeYear(today.year() - 1));
    for (Chip* const chip : std::as_const(m_dateChips)) { chip->setEnabled(m_choicesKnown); }
    m_from->setEnabled(m_choicesKnown);
    m_to->setEnabled(m_choicesKnown);
    m_confirmed->setChecked(m_filter.confirmed == 1);
    m_notConfirmed->setChecked(m_filter.confirmed == 0);
    m_confirmed->setEnabled(m_choicesKnown);
    m_notConfirmed->setEnabled(m_choicesKnown);
    for (auto it = m_firsts.cbegin(); it != m_firsts.cend(); ++it) {
        it.value()->setChecked(m_filter.first == it.key());
        it.value()->setEnabled(m_choicesKnown);
    }
    const bool none = m_choicesKnown && m_choices.deleted == 0;
    m_deleted->setChecked(m_filter.deleted);
    m_deleted->setCount(m_choicesKnown ? m_choices.deleted : -1);
    m_deleted->setEnabled(m_choicesKnown && (!none || m_filter.deleted));
    m_noneDeleted->setVisible(none);
    m_filtersProblem->setVisible(!m_choicesKnown && m_logbook && m_logbook->log() && m_model->isCurrent());
    m_dates->setMonths(m_choicesKnown ? m_choices.months : QVector<LogChoices::Month>());
}

void LogTablePanel::showCrumbs()
{
    struct Crumb {
        QString words;
        std::function<void(LogFilter&)> drop;
    };
    QVector<Crumb> crumbs;
    const auto list = [&](const QStringList& values, QStringList LogFilter::*which, const std::function<QString(const QString&)>& words = {}) {
        if (values.isEmpty()) { return; }
        QStringList names;
        for (const QString& value : values) { names << (words ? words(value) : value); }
        crumbs.append({names.join(QStringLiteral(", ")), [which](LogFilter& filter) { (filter.*which).clear(); }});
    };
    const LogFilter& f = m_filter;
    if (!f.text.isEmpty()) { crumbs.append({tr("“%1”").arg(f.text), [](LogFilter& filter) { filter.text.clear(); }}); }
    list(f.bands, &LogFilter::bands);
    list(f.modeGroups, &LogFilter::modeGroups, modeGroupName);
    list(f.continents, &LogFilter::continents, continentName);
    list(f.countries, &LogFilter::countries);
    list(f.states, &LogFilter::states);
    list(f.grids, &LogFilter::grids);
    if (!f.locations.isEmpty()) {
        crumbs.append({tr("Logged from chosen locations"), [](LogFilter& filter) { filter.locations.clear(); }});
    }
    if (f.from.isValid() || f.to.isValid()) {
        const QString words = !f.to.isValid() ? tr("Since %1").arg(wordsFor(f.from))
            : !f.from.isValid()               ? tr("Until %1").arg(wordsFor(f.to))
                                              : tr("%1 to %2").arg(wordsFor(f.from), wordsFor(f.to));
        crumbs.append({words, [](LogFilter& filter) { filter.from = {}; filter.to = {}; }});
    }
    if (!f.contestId.isEmpty()) { crumbs.append({f.contestId, [](LogFilter& filter) { filter.contestId.clear(); }}); }
    if (!f.park.isEmpty()) { crumbs.append({f.park, [](LogFilter& filter) { filter.park.clear(); }}); }
    if (!f.summit.isEmpty()) { crumbs.append({f.summit, [](LogFilter& filter) { filter.summit.clear(); }}); }
    const std::optional<Award> award = awardWithId(f.award);
    if (award) {
        QStringList names;
        for (const QString& key : f.awardEntries) { names << awardEntryName(*award, key); }
        constexpr qsizetype kFew = 3;
        const QString words = names.isEmpty() ? awardTitle(*award)
            : tr("%1: %2").arg(awardTitle(*award), names.size() > kFew ? tr("%1 of them").arg(names.size()) : names.join(QStringLiteral("; ")));
        crumbs.append({words, [](LogFilter& filter) { filter.award.clear(); filter.awardEntries.clear(); }});
    }
    if (f.confirmed >= 0) {
        // For some awards eQSL and QRZ confirm as well.
        const QString yes = !award || isConfirmedByCardsOnly(*award) ? tr("Confirmed")
            : isConfirmedByQrz(*award) ? tr("Confirmed, also by eQSL or QRZ") : tr("Confirmed, also by eQSL");
        crumbs.append({f.confirmed ? yes : tr("Not confirmed"), [](LogFilter& filter) { filter.confirmed = -1; }});
    }
    if (!f.first.isEmpty()) {
        const Chip* const chip = m_firsts.value(f.first);
        crumbs.append({chip ? chip->text() : f.first, [](LogFilter& filter) { filter.first.clear(); }});
    }
    if (f.deleted) { crumbs.append({tr("Deleted"), [](LogFilter& filter) { filter.deleted = false; }}); }
    if (f.needsYou) { crumbs.append({tr("Needs you"), [](LogFilter& filter) { filter.needsYou = false; }}); }
    if (!f.check.isEmpty()) { crumbs.append({LogChecks::titleOf(f.check), [](LogFilter& filter) { filter.check.clear(); }}); }
    // What the figures of the statistics open contacts by.
    if (f.hour >= 0) {
        crumbs.append({tr("%1:00 to %1:59 UTC").arg(f.hour, 2, 10, QLatin1Char('0')), [](LogFilter& filter) { filter.hour = -1; }});
    }
    for (const LogDistance& distance : f.distances) {
        crumbs.append({distanceInWords(distance), [distance](LogFilter& filter) { filter.distances.removeAll(distance); }});
    }
    for (const QString& detail : f.missing) {
        const QString words = detail == u"band" ? tr("Band not known") : detail == u"modeGroup" ? tr("Mode not known")
                                                                                            : tr("Country not known");
        crumbs.append({words, [detail](LogFilter& filter) { filter.missing.removeAll(detail); }});
    }
    if (!f.contacts.isEmpty()) {
        crumbs.append({f.contacts.size() == 1 ? tr("One chosen contact") : tr("%1 chosen contacts").arg(QLocale().toString(f.contacts.size())),
                       [](LogFilter& filter) { filter.contacts.clear(); }});
    }

    const QList<QWidget*> before = m_crumbs->findChildren<QWidget*>(Qt::FindDirectChildrenOnly);
    for (QWidget* const old : before) {
        m_crumbs->layout()->removeWidget(old);
        old->hide();
        old->setParent(nullptr);
        old->deleteLater(); // One of them may be the one that was clicked.
    }
    const auto add = [this](QWidget* widget) {
        m_crumbs->layout()->addWidget(widget);
        widget->show();
    };
    QLabel* const words = makeLabel(QStringLiteral("logCrumbWords"), 12, Style::kTextSecondary, m_crumbs);
    m_wholeLog = crumbs.isEmpty() ? words : nullptr;
    if (!crumbs.isEmpty() && m_model->isCurrent()) { words->setText(contactsInWords(m_model->rowCount())); }
    showWholeLog();
    words->setFixedHeight(22);
    // Beside a name that is cut the count is read first.
    words->setMinimumWidth(crumbs.isEmpty() ? 0 : words->sizeHint().width());
    add(words);
    for (const Crumb& crumb : std::as_const(crumbs)) {
        QPushButton* const button = makeButton(QStringLiteral("logCrumb"), QString(crumb.words).replace(u'&', QStringLiteral("&&"))
                                                                               + QStringLiteral("  ✕"), m_crumbs);
        button->setToolTip(tr("Takes this filter away"));
        button->setAccessibleName(tr("Take away the filter %1").arg(crumb.words));
        connect(button, &QPushButton::clicked, this, [this, drop = crumb.drop] {
            LogFilter filter = m_filter;
            drop(filter);
            m_search->setText(filter.text);
            setFilter(filter);
        });
        add(button);
    }
    if (!crumbs.isEmpty()) {
        QPushButton* const all = makeButton(QStringLiteral("logClearFilters"), tr("Clear all"), m_crumbs);
        connect(all, &QPushButton::clicked, this, [this] { showFilter(LogFilter()); });
        add(all);
    }
}

void LogTablePanel::showWholeLog()
{
    if (!m_wholeLog) { return; }
    const QString hint = tr("Whole log. Drag across the timeline below to pick dates.");
    const bool dates = m_dates->isVisibleTo(this) && m_choicesKnown && !m_choices.months.isEmpty();
    const bool fits = m_wholeLog->fontMetrics().horizontalAdvance(hint) + 4 <= m_crumbs->width();
    setWords(m_wholeLog, dates && fits ? hint : tr("Whole log"));
}

// ---- columns and order ----------------------------------------------------

LogSort LogTablePanel::sort() const { return m_model->order(); }

void LogTablePanel::sortBy(const QString& column, bool descending)
{
    const LogSort now = m_model->order();
    if (now.column != column || now.descending != descending) {
        m_model->setQuery(m_filter, {column, descending});
        m_table->scrollToTop();
    }
    for (int i = 0; i < m_model->columnCount(); ++i) {
        if (LogTableModel::sortName(LogFiles::columns().at(i).id) == column) {
            m_table->horizontalHeader()->setSortIndicator(i, descending ? Qt::DescendingOrder : Qt::AscendingOrder);
        }
    }
}

void LogTablePanel::chooseColumns(const QStringList& ids)
{
    if (ids.isEmpty()) {
        AppSettings::instance().remove(QLatin1String(kColumnsKey));
    } else {
        AppSettings::instance().setValue(QLatin1String(kColumnsKey), ids.join(u','));
    }
    fitColumns();
}

QStringList LogTablePanel::shownColumns() const
{
    QStringList out;
    for (int i = 0; i < m_model->columnCount(); ++i) {
        if (!m_table->isColumnHidden(i)) { out << LogFiles::columns().at(i).id; }
    }
    return out;
}

void LogTablePanel::fitColumns()
{
    const QFontMetrics metrics(m_table->font());
    static const QHash<QString, QString> samples{
        {QStringLiteral("utc"), QStringLiteral("0000-00-00 00:00")}, {QStringLiteral("call"), QStringLiteral("WW0WWW/P")},
        {QStringLiteral("freq"), QStringLiteral("0000.0000")}, {QStringLiteral("band"), QStringLiteral("2190m000")},
        {QStringLiteral("mode"), QStringLiteral("VARA HF")}, {QStringLiteral("sent"), QStringLiteral("+000")},
        {QStringLiteral("rcvd"), QStringLiteral("+000")}, {QStringLiteral("name"), QStringLiteral("Christopher")},
        {QStringLiteral("qth"), QStringLiteral("Mechanicsburg")}, {QStringLiteral("country"), QStringLiteral("United States of")},
        {QStringLiteral("state"), QStringLiteral("WW")}, {QStringLiteral("grid"), QStringLiteral("WW00ww")},
        {QStringLiteral("miles"), QStringLiteral("00,000")}, {QStringLiteral("confirmed"), QStringLiteral("LCEQ")},
        {QStringLiteral("comment"), QStringLiteral("A few words about it")}, {QStringLiteral("watts"), QStringLiteral("0000")},
        {QStringLiteral("myGrid"), QStringLiteral("WW00ww")}, {QStringLiteral("park"), QStringLiteral("US-00000")},
        {QStringLiteral("summit"), QStringLiteral("W0W/WW-000")}, {QStringLiteral("contest"), QStringLiteral("CQ-WW-SSB-0")}};
    QHash<QString, int> widths;
    constexpr int kArrow = 16;
    for (int i = 0; i < m_model->columnCount(); ++i) {
        const QString& column = LogFiles::columns().at(i).id;
        const QString title = m_model->headerData(i, Qt::Horizontal).toString();
        widths.insert(column, std::max(metrics.horizontalAdvance(samples.value(column)) + 12,
                                       metrics.horizontalAdvance(title) + 8
                                           + (LogTableModel::sortName(column) == m_model->order().column ? kArrow : 2)));
    }
    const int room = m_table->viewport()->width();
    const auto sum = [&widths](const QStringList& columns) {
        int out = 0;
        for (const QString& column : columns) { out += widths.value(column); }
        return out;
    };
    QStringList shown = AppSettings::instance().value(QLatin1String(kColumnsKey)).toString().split(u',', Qt::SkipEmptyParts);
    shown.removeIf([](const QString& column) { return LogTableModel::columnOf(column) < 0; });
    if (shown.isEmpty()) {
        shown = kAutomatic;
        for (const QString& column : kGivesWay) {
            if (sum(shown) <= room) { break; }
            shown.removeAll(column);
        }
        // A narrow one may fit where a wide one did not.
        for (auto column = kGivesWay.crbegin(); column != kGivesWay.crend(); ++column) {
            if (!shown.contains(*column) && sum(shown) + widths.value(*column) <= room) { shown << *column; }
        }
    }
    QStringList wide;
    for (const QString& column : std::as_const(shown)) {
        if (kStretches.contains(column)) { wide << column; }
    }
    int spare = std::max(0, room - sum(shown));
    const int flag = shown.contains(u"country") ? std::min(spare, CountryFlags::kRoom) : 0;
    spare -= flag;
    if (wide.isEmpty()) { wide << shown.last(); }
    for (int i = 0; i < m_model->columnCount(); ++i) {
        const QString& column = LogFiles::columns().at(i).id;
        m_table->setColumnHidden(i, !shown.contains(column));
        if (shown.contains(column)) {
            m_table->setColumnWidth(i, widths.value(column) + (wide.contains(column) ? spare / static_cast<int>(wide.size()) : 0)
                                           + (column == u"country" ? flag : 0));
        }
    }
}

// ---- what is selected -----------------------------------------------------

int LogTablePanel::shownCount() const { return m_model->rowCount(); }

void LogTablePanel::takeSelection()
{
    if (m_restoring) { return; }
    QItemSelection ranges = m_table->selectionModel()->selection();
    std::sort(ranges.begin(), ranges.end(), [](const auto& a, const auto& b) { return a.top() < b.top(); });
    const int selecting = ++m_selecting;
    m_selected.clear();
    m_whenSelected = {};
    const LogContact* const current = m_model->contactAt(m_table->currentIndex().row());
    m_current = current ? current->uid : QUuid();
    bool all = true;
    QVector<std::pair<int, int>> rows; // First, and how many.
    for (const QItemSelectionRange& range : std::as_const(ranges)) {
        rows.append({range.top(), range.height()});
        for (int row = range.top(); all && row <= range.bottom(); ++row) {
            const LogContact* const contact = m_model->contactAt(row);
            all = contact != nullptr;
            if (contact) { m_selected.append(contact->uid); }
        }
    }
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    m_resolving = !all && log;
    if (m_resolving) {
        m_selected.clear();
        using Found = std::pair<QVector<QUuid>, qint64>;
        log->ask<Found>(this, [rows, filter = m_filter, sort = m_model->order()](LogbookStore& store) {
            Found out;
            for (const auto& [first, count] : rows) { out.first += store.identities(filter, sort, first, count); }
            out.second = store.headSeq();
            return out;
        }, [this, selecting](const Found& found) {
            if (selecting != m_selecting) { return; }
            m_resolving = false;
            const auto act = std::exchange(m_whenSelected, {});
            if (found.second != m_model->headSeq()) {
                // Other contacts may be in these rows by now.
                m_table->clearSelection();
                say(tr("The log changed while you were selecting. Select them again."));
                return;
            }
            m_selected = found.first;
            showSelection();
            emit contactsChosen(m_selected);
            if (act) { act(); }
        });
    }
    showSelection();
    if (!m_resolving) { emit contactsChosen(m_selected); }
}

void LogTablePanel::showChosen(const QVector<QUuid>& contacts)
{
    ++m_selecting; // An answer about other rows comes too late.
    m_resolving = false;
    m_whenSelected = {};
    m_selected = contacts;
    m_current = contacts.isEmpty() ? QUuid() : contacts.first();
    m_reveal = !contacts.isEmpty();
    if (std::exchange(m_leftOut, false)) { m_message->hide(); }
    if (m_model->isCurrent()) { restoreSelection(); } // Otherwise when the rows come.
}

void LogTablePanel::whenSelected(std::function<void()> act)
{
    if (m_resolving) {
        m_whenSelected = std::move(act);
    } else {
        act();
    }
}

void LogTablePanel::restoreSelection()
{
    m_restoring = true;
    m_table->clearSelection();
    const QSet<QUuid> wanted(m_selected.cbegin(), m_selected.cend());
    if (wanted.isEmpty()) {
        m_restoring = false;
        showSelection();
        return;
    }
    QHash<QUuid, int> rows;
    for (int row = 0; row < m_model->rowCount() && rows.size() < wanted.size(); ++row) {
        const LogContact* const contact = m_model->contactAt(row);
        if (contact && wanted.contains(contact->uid)) { rows.insert(contact->uid, row); }
    }
    m_restoring = false;
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (rows.size() == wanted.size() || !log) {
        selectRows(rows);
        return;
    }
    const int selecting = ++m_selecting;
    using Found = std::pair<QHash<QUuid, int>, qint64>;
    log->ask<Found>(this, [wanted, filter = m_filter, sort = m_model->order()](LogbookStore& store) {
        Found out;
        const QVector<QUuid> all = store.identities(filter, sort, 0, -1);
        for (int row = 0; row < all.size(); ++row) {
            if (wanted.contains(all.at(row))) { out.first.insert(all.at(row), row); }
        }
        out.second = store.headSeq();
        return out;
    }, [this, selecting](const Found& found) {
        // Otherwise the next answer brings them back, or the operator chose others.
        if (selecting == m_selecting && found.second == m_model->headSeq() && m_model->isCurrent()) { selectRows(found.first); }
    });
}

void LogTablePanel::selectRows(const QHash<QUuid, int>& rows)
{
    QVector<std::pair<int, QUuid>> inOrder;
    for (auto it = rows.cbegin(); it != rows.cend(); ++it) { inOrder.append({it.value(), it.key()}); }
    std::sort(inOrder.begin(), inOrder.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    m_restoring = true;
    const bool fewer = inOrder.size() < m_selected.size();
    m_selected.clear();
    QItemSelection selection;
    const int last = m_model->columnCount() - 1;
    for (qsizetype i = 0; i < inOrder.size();) {
        qsizetype end = i;
        while (end + 1 < inOrder.size() && inOrder.at(end + 1).first == inOrder.at(end).first + 1) { ++end; }
        selection.select(m_model->index(inOrder.at(i).first, 0), m_model->index(inOrder.at(end).first, last));
        for (; i <= end; ++i) { m_selected.append(inOrder.at(i).second); }
    }
    m_table->selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    if (rows.contains(m_current)) {
        m_table->selectionModel()->setCurrentIndex(m_model->index(rows.value(m_current), std::max(0, m_table->currentIndex().column())),
                                                   QItemSelectionModel::NoUpdate);
    }
    m_restoring = false;
    showSelection();
    if (std::exchange(m_reveal, false)) {
        if (inOrder.isEmpty()) {
            say(tr("What you chose is not among the contacts shown here."));
            m_leftOut = true;
        } else {
            m_table->scrollTo(m_model->index(inOrder.first().first, 0));
        }
    } else if (fewer) { // The filters leave some out now, or they are deleted.
        emit contactsChosen(m_selected);
    }
}

void LogTablePanel::showSelection()
{
    const bool any = m_resolving || !m_selected.isEmpty();
    m_edit->setText(m_filter.deleted ? tr("Restore") : tr("Edit…"));
    m_edit->setEnabled(any);
    m_edit->setToolTip(any ? QString() : tr("Select a contact first"));
    disconnect(m_edit, &QPushButton::clicked, this, nullptr);
    connect(m_edit, &QPushButton::clicked, this, m_filter.deleted ? &LogTablePanel::restoreSelected : &LogTablePanel::editSelected);
}

QMenu* LogTablePanel::menuForSelected(QWidget* parent)
{
    auto* menu = new QMenu(parent);
    menu->setObjectName(QStringLiteral("logMenu"));
    const auto add = [menu](const QString& name, const QString& words, bool on) {
        // A name from the log is no keyboard shortcut.
        QAction* const action = menu->addAction(QString(words).replace(u'&', QStringLiteral("&&")));
        action->setObjectName(name);
        action->setEnabled(on);
        return action;
    };
    qsizetype count = m_selected.size();
    if (m_resolving) {
        count = 0;
        const QItemSelection selection = m_table->selectionModel()->selection();
        for (const QItemSelectionRange& range : selection) { count += range.height(); }
    }
    const bool any = count > 0;
    const QString many = contactsInWords(count);
    if (!any) { add(QStringLiteral("logNone"), tr("Select a contact first"), false); }
    if (m_filter.deleted) {
        connect(add(QStringLiteral("logRestore"), count > 1 ? tr("Restore %1").arg(many) : tr("Restore"), any), &QAction::triggered,
                this, &LogTablePanel::restoreSelected);
        add(QStringLiteral("logEditAction"), tr("Edit… (restore it first)"), false);
    } else {
        connect(add(QStringLiteral("logEditAction"), count > 1 ? tr("Edit %1…").arg(many) : tr("Edit…"), any), &QAction::triggered,
                this, &LogTablePanel::editSelected);
        connect(add(QStringLiteral("logDelete"), count > 1 ? tr("Delete %1").arg(many) : tr("Delete"), any), &QAction::triggered,
                this, &LogTablePanel::deleteSelected);
    }
    connect(add(QStringLiteral("logShowOnMap"), m_filter.deleted ? tr("Show on map (restore it first)") : tr("Show on map"),
                any && !m_filter.deleted), &QAction::triggered, this, &LogTablePanel::showSelectedOnMap);
    menu->addSeparator();
    const LogContact* one = m_model->contactAt(m_table->currentIndex().row());
    if (one && !m_selected.contains(one->uid)) { one = nullptr; }
    const QString call = one ? one->entry.call.trimmed().toUpper() : QString();
    const QString country = one ? ContactFields::derive(one->entry).country : QString();
    if (!call.isEmpty()) {
        connect(add(QStringLiteral("logWithCall"), tr("All contacts with %1").arg(call), true), &QAction::triggered, this, [this, call] {
            LogFilter filter;
            filter.text = call;
            showFilter(filter);
        });
    }
    if (!country.isEmpty()) {
        connect(add(QStringLiteral("logWithCountry"), tr("All contacts with %1").arg(country), m_choicesKnown), &QAction::triggered,
                this, [this, country] {
            LogFilter filter;
            filter.countries = {country};
            showFilter(filter);
        });
    }
    connect(add(QStringLiteral("logExportSelected"), tr("Export selected as ADIF…"), any), &QAction::triggered, this,
            &LogTablePanel::exportSelected);
    menu->addSeparator();
    connect(add(QStringLiteral("logSelectAll"), tr("Select all"), m_model->rowCount() > 0), &QAction::triggered, m_table,
            &QTableView::selectAll);
    QMenu* const order = menu->addMenu(tr("Sort by"));
    order->setObjectName(QStringLiteral("logSortMenu"));
    QMenu* const columns = menu->addMenu(tr("Columns"));
    columns->setObjectName(QStringLiteral("logColumnsMenu"));
    const QStringList shown = shownColumns();
    for (const LogFiles::Column& column : LogFiles::columns()) {
        const QString name = LogTableModel::sortName(column.id);
        QAction* const by = order->addAction(name.isEmpty() ? tr("%1 (the log cannot be sorted by this)").arg(column.title) : column.title);
        by->setObjectName(column.id);
        by->setEnabled(!name.isEmpty());
        by->setCheckable(true);
        by->setChecked(name == m_model->order().column);
        connect(by, &QAction::triggered, this, [this, name] {
            const LogSort now = m_model->order();
            sortBy(name, now.column == name ? !now.descending : name == u"utc");
        });
        QAction* const show = columns->addAction(column.title);
        show->setObjectName(column.id);
        show->setCheckable(true);
        show->setChecked(shown.contains(column.id));
        show->setEnabled(shown.size() > 1 || !shown.contains(column.id));
        connect(show, &QAction::triggered, this, [this, shown, id = column.id](bool on) {
            QStringList chosen = shown;
            toggle(chosen, id, on);
            chooseColumns(chosen);
        });
    }
    columns->addSeparator();
    QAction* const automatic = columns->addAction(tr("The ones there is room for"));
    automatic->setObjectName(QStringLiteral("logColumnsAutomatic"));
    automatic->setCheckable(true);
    automatic->setChecked(AppSettings::instance().value(QLatin1String(kColumnsKey)).toString().isEmpty());
    connect(automatic, &QAction::triggered, this, [this] { chooseColumns({}); });
    return menu;
}

// ---- what is done with them -----------------------------------------------

ContactEditor* LogTablePanel::editor() { return m_actions->editor(); }

void LogTablePanel::editSelected()
{
    if (m_filter.deleted) {
        say(tr("Restore a contact before you edit it."));
        return;
    }
    whenSelected([this] { m_actions->edit(m_selected); });
}

void LogTablePanel::deleteSelected()
{
    whenSelected([this] { m_actions->remove(m_selected); });
}

void LogTablePanel::restoreSelected()
{
    whenSelected([this] { m_actions->restore(m_selected); });
}

void LogTablePanel::showSelectedOnMap()
{
    whenSelected([this] {
        if (!m_selected.isEmpty()) { emit mapWanted(m_selected); }
    });
}

void LogTablePanel::exportSelected()
{
    whenSelected([this] {
        if (m_selected.isEmpty()) { return; }
        LogExporter::Job job;
        job.picked = true;
        job.contacts = m_selected;
        job.path = QFileDialog::getSaveFileName(this, tr("Export the selected contacts"), QStringLiteral("contacts.adi"),
                                                tr("ADIF files (*.adi *.adif)"));
        if (job.path.isEmpty()) { return; }
        LogExporter::run(m_logbook, this, job, [this](bool, const QString& words) { say(words); });
    });
}

} // namespace NereusSDR
