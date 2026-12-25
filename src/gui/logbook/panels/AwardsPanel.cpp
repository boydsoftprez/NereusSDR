// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Awards panel of the station logbook.
#include "AwardsPanel.h"

#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/logbook/BandColours.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/LogbookAccess.h"

#include <QAbstractButton>
#include <QAbstractListModel>
#include <QButtonGroup>
#include <QComboBox>
#include <QGridLayout>
#include <QHash>
#include <QIcon>
#include <QKeyEvent>
#include <QListView>
#include <QLocale>
#include <QPainter>
#include <QPixmap>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kSettleMs = 250;
constexpr int kNarrow = 600; // Below this a list takes the place of the cards.
constexpr int kCards = 196;
constexpr int kRoomForBands = 330; // Lower than this only the list of bands is left.
constexpr int kBandLine = 152;
constexpr int kUsCounties = 3077; // The county award's own number.
const QStringList kUsualBands{QStringLiteral("160m"), QStringLiteral("80m"), QStringLiteral("40m"), QStringLiteral("30m"),
                              QStringLiteral("20m"), QStringLiteral("17m"), QStringLiteral("15m"), QStringLiteral("12m"),
                              QStringLiteral("10m"), QStringLiteral("6m")};

QColor confirmedTone() { return WorkspacePreview::statusColour(QColor(QLatin1String(Style::kGreenText)), "ok"); }
QColor workedTone() { return colour(Style::kBlueBg, "accent"); }

QString number(int value) { return QLocale().toString(value); }

QString modeWords(const QString& group)
{
    return group == u"PHONE" ? AwardsPanel::tr("Phone") : group == u"DATA" ? AwardsPanel::tr("Data") : group;
}

// How many there are in all, or 0 when nobody can say.
int sizeOf(Award award) { return award == Award::Counties ? kUsCounties : static_cast<int>(awardEntries(award).size()); }

// A number that opens its contacts.
QPushButton* makeFigure(const QString& name, const char* classic, int px, QWidget* parent, int least = 0,
                        const QString& side = QStringLiteral("left"))
{
    auto* button = new QPushButton(parent);
    button->setObjectName(name);
    button->setCursor(Qt::PointingHandCursor);
    const QString tone = QLatin1String(classic) == QLatin1String(Style::kGreenText)
        ? confirmedTone().name() : colour(classic, "text").name();
    button->setStyleSheet(QStringLiteral(
        "QPushButton#%1 { background: transparent; border: none; padding: 0px 1px; min-width: %5px; color: %2; font-size: %3px; "
        "text-align: %6; }"
        "QPushButton#%1:hover, QPushButton#%1:focus { text-decoration: underline; }"
        "QPushButton#%1:disabled { color: %4; }")
        .arg(name, tone, QString::number(px), colour(Style::kTextSecondary, "text-secondary").name(),
             QString::number(least), side));
    return button;
}

void setFigure(QPushButton* button, const QString& text, int count, const QString& means)
{
    if (button->text() != text) { button->setText(text); }
    button->setEnabled(count > 0);
    button->setToolTip(count > 0 ? AwardsPanel::tr("Opens these contacts in the Log panel") : QString());
    button->setAccessibleName(means);
}

// A square in the color that the boxes have.
QIcon keyTo(QColor tone, int alpha)
{
    constexpr int kSide = 10;
    QPixmap square(kSide * 2, kSide * 2);
    square.setDevicePixelRatio(2);
    square.fill(Qt::transparent);
    QPainter p(&square);
    QColor fill = tone;
    fill.setAlpha(alpha);
    p.setPen(tone);
    p.setBrush(fill);
    p.drawRect(QRectF(0.5, 0.5, kSide - 1, kSide - 1));
    p.end();
    QIcon icon(square);
    icon.addPixmap(square, QIcon::Disabled);
    return icon;
}

// Worked, with confirmed in front of it.
void paintBar(QPainter& p, const QRectF& box, int worked, int confirmed, int full)
{
    p.fillRect(box, colour(Style::kInsetBorder, "raised"));
    if (full <= 0) { return; }
    const auto part = [&](int count, QColor tone) {
        if (count <= 0) { return; }
        const double wide = std::clamp(box.width() * count / full, 1.0, box.width());
        p.fillRect(QRectF(box.left(), box.top(), wide, box.height()), tone);
    };
    QColor blue = workedTone();
    blue.setAlpha(170);
    part(worked, blue);
    part(confirmed, confirmedTone().darker(130));
}

struct Shown {
    enum class Kind { Heading, Entry, Gap };
    Kind kind{Kind::Entry};
    QString key;
    QString words;  // On the wall.
    QString name;
    QString detail; // Under a name, or beside a heading.
    int worked{0}, confirmed{0};
    bool country{false}; // Has a flag on the wall.
    QStringList bands;
    QStringList opens; // The entries of a heading that were worked.
    bool operator==(const Shown&) const = default;
};

class ShownModel final : public QAbstractListModel {
public:
    using QAbstractListModel::QAbstractListModel;
    QVector<Shown> rows;
    void setRows(const QVector<Shown>& with)
    {
        beginResetModel();
        rows = with;
        endResetModel();
    }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : static_cast<int>(rows.size()); }
    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        const Shown* const row = at(index);
        return !row || row->kind == Shown::Kind::Gap ? Qt::NoItemFlags : Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    }
    QVariant data(const QModelIndex& index, int role) const override
    {
        const Shown* const row = at(index);
        if (!row || row->kind == Shown::Kind::Gap) { return {}; }
        if (role == Qt::DisplayRole) { return row->words; }
        if (role == Qt::ToolTipRole || role == Qt::AccessibleTextRole) {
            return row->kind == Shown::Kind::Heading ? row->words + QStringLiteral(", ") + row->detail
                                                     : row->name + QStringLiteral("\n") + row->detail;
        }
        return {};
    }
    const Shown* at(const QModelIndex& index) const
    {
        return index.isValid() && index.row() < rows.size() ? &rows.at(index.row()) : nullptr;
    }
};

} // namespace

// ---- a card for one award -------------------------------------------------

class AwardsPanel::Card final : public QAbstractButton {
public:
    Card(Award award, QWidget* parent) : QAbstractButton(parent), m_award(award)
    {
        setObjectName(QStringLiteral("award_") + awardId(award));
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        setText(awardTitle(award));
        auto* column = new QVBoxLayout(this);
        column->setContentsMargins(10, 7, 10, 8);
        column->setSpacing(2);
        QLabel* const title = makeLabel(QStringLiteral("awardCardTitle"), 12, Style::kTextPrimary, this, true);
        title->setText(awardTitle(award));
        column->addWidget(title);
        auto* figures = new QHBoxLayout;
        figures->setSpacing(4);
        m_worked = makeFigure(QStringLiteral("awardCardWorked"), Style::kTextPrimary, 19, this);
        m_of = makeLabel(QStringLiteral("awardCardOf"), 12, Style::kTextSecondary, this);
        figures->addWidget(m_worked, 0, Qt::AlignBaseline);
        figures->addWidget(m_of, 1, Qt::AlignBaseline);
        column->addLayout(figures);
        m_confirmed = makeFigure(QStringLiteral("awardCardConfirmed"), Style::kGreenText, 12, this);
        column->addWidget(m_confirmed, 0, Qt::AlignLeft);
        column->addSpacing(kBar + 6);
        m_goal = makeLabel(QStringLiteral("awardCardGoal"), 12, Style::kTextSecondary, this);
        m_goal->setWordWrap(true);
        m_goal->setVisible(awardGoal(award) > 0);
        column->addWidget(m_goal);
        // Clicking the words is clicking the card.
        for (QLabel* const label : {title, m_of, m_goal}) { label->setAttribute(Qt::WA_TransparentForMouseEvents); }
        show(AwardResult());
    }
    Award award() const { return m_award; }
    QPushButton* worked() const { return m_worked; }
    QPushButton* confirmed() const { return m_confirmed; }
    void show(const AwardResult& result)
    {
        m_result = result;
        const int all = sizeOf(m_award);
        const int goal = awardGoal(m_award);
        setFigure(m_worked, number(result.worked), result.worked, tr("%1 worked").arg(number(result.worked)));
        setWords(m_of, all > 0 ? tr("worked of %1").arg(number(all)) : tr("worked"));
        const QString confirmed = tr("%1 confirmed").arg(number(result.confirmed));
        setFigure(m_confirmed, confirmed, result.confirmed, confirmed);
        setWords(m_goal, result.confirmed >= goal ? tr("Enough confirmed for the award")
                                                  : tr("%1 more confirmed for the award (%2)")
                                                        .arg(number(goal - result.confirmed), number(goal)));
        setAccessibleName(QStringList{awardTitle(m_award), m_worked->accessibleName(), confirmed}.join(QStringLiteral(", ")));
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool on = isChecked();
        p.setPen(on || hasFocus() ? colour(Style::kBlueBorder, "accent") : colour(Style::kBorder, "border"));
        QColor fill = on ? workedTone() : colour(underMouse() ? Style::kButtonHover : Style::kButtonBg, "button");
        if (on) { fill.setAlpha(45); }
        p.setBrush(fill);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
        p.setRenderHint(QPainter::Antialiasing, false);
        const int all = sizeOf(m_award);
        paintBar(p, QRectF(10, m_confirmed->geometry().bottom() + 6, width() - 20, kBar), m_result.worked, m_result.confirmed,
                 all > 0 ? all : std::max(m_result.worked, awardGoal(m_award)));
    }

private:
    static constexpr int kBar = 6;
    const Award m_award;
    AwardResult m_result;
    QPushButton* m_worked;
    QPushButton* m_confirmed;
    QLabel* m_of;
    QLabel* m_goal;
};

// ---- one band ---------------------------------------------------------------

class AwardsPanel::BandLine final : public QWidget {
public:
    BandLine(const QString& band, QWidget* parent) : QWidget(parent), m_band(band)
    {
        setObjectName(QStringLiteral("awardBand_") + band);
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(3);
        m_choose = new QPushButton(band, this);
        m_choose->setObjectName(QStringLiteral("awardBandName"));
        m_choose->setCheckable(true);
        m_choose->setCursor(Qt::PointingHandCursor);
        m_choose->setStyleSheet(QStringLiteral(
            "QPushButton#awardBandName { background: transparent; border: 1px solid transparent; border-radius: 3px; padding: 1px 2px; "
            "min-width: 36px; color: %1; font-size: 12px; text-align: left; }"
            "QPushButton#awardBandName:hover, QPushButton#awardBandName:focus { border-color: %2; }"
            "QPushButton#awardBandName:checked { background: %1; color: #06101a; }")
            .arg(bandColour(band).name(), colour(Style::kBorder, "border").name()));
        row->addWidget(m_choose);
        row->addStretch(1);
        m_worked = makeFigure(QStringLiteral("awardBandWorked"), Style::kTextPrimary, 12, this, 22, QStringLiteral("right"));
        m_confirmed = makeFigure(QStringLiteral("awardBandConfirmed"), Style::kGreenText, 12, this, 18);
        QLabel* const between = makeLabel(QStringLiteral("awardBandBetween"), 12, Style::kTextSecondary, this);
        between->setText(QStringLiteral("/"));
        row->addWidget(m_worked);
        row->addWidget(between);
        row->addWidget(m_confirmed);
        setFixedHeight(20);
    }
    QString band() const { return m_band; }
    QPushButton* choose() const { return m_choose; }
    QPushButton* worked() const { return m_worked; }
    QPushButton* confirmed() const { return m_confirmed; }
    void show(const AwardCount& count, int full, bool chosen)
    {
        m_count = count;
        m_full = full;
        const QString worked = tr("%1 worked").arg(number(count.worked));
        const QString confirmed = tr("%1 confirmed").arg(number(count.confirmed));
        m_choose->setChecked(chosen);
        m_choose->setAccessibleName(QStringList{m_band, worked, confirmed}.join(QStringLiteral(", ")));
        m_choose->setToolTip(chosen ? tr("Shows all bands again") : tr("Shows only %1").arg(m_band));
        setFigure(m_worked, number(count.worked), count.worked, m_band + QStringLiteral(", ") + worked);
        setFigure(m_confirmed, number(count.confirmed), count.confirmed, m_band + QStringLiteral(", ") + confirmed);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        const int left = m_choose->geometry().right() + 5;
        const int right = m_worked->geometry().left() - 6;
        if (right - left >= 12) { paintBar(p, QRectF(left, height() / 2 - 3, right - left, 6), m_count.worked, m_count.confirmed, m_full); }
    }

private:
    const QString m_band;
    AwardCount m_count;
    int m_full{0};
    QPushButton* m_choose;
    QPushButton* m_worked;
    QPushButton* m_confirmed;
};

// ---- the wall ---------------------------------------------------------------

// Everything an award asks for as boxes in rows that fill the width.
class AwardsPanel::Wall final : public QListView {
public:
    explicit Wall(QWidget* parent) : QListView(parent), m_model(new ShownModel(this))
    {
        setObjectName(QStringLiteral("awardWall"));
        setFrameShape(QFrame::NoFrame);
        setFlow(QListView::LeftToRight);
        setWrapping(true);
        setResizeMode(QListView::Adjust);
        setSelectionMode(QAbstractItemView::SingleSelection);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setMouseTracking(true);
        setMinimumSize(0, 0);
        setStyleSheet(QStringLiteral("QListView#awardWall { background: transparent; border: none; }"));
        setModel(m_model);
        setItemDelegate(new Boxes(this));
    }
    const QVector<Shown>& rows() const { return m_model->rows; }
    // `least` is how narrow a box may get. With `across` there are as many in
    // each row where that fits.
    void show(const QVector<Shown>& rows, int least, int across, const QStringList& bands)
    {
        m_bands = bands;
        const bool same = rows == m_model->rows && least == m_least && across == m_across;
        const Shown* const current = m_model->at(currentIndex());
        const QString key = current ? current->key : QString();
        const int scrolled = verticalScrollBar()->value();
        m_least = least;
        m_across = across;
        if (!same) { m_model->setRows(rows); }
        fit();
        if (same) {
            viewport()->update();
            return;
        }
        for (int i = 0; i < rows.size() && !key.isEmpty(); ++i) {
            if (rows.at(i).key == key) { selectionModel()->setCurrentIndex(m_model->index(i), QItemSelectionModel::NoUpdate); }
        }
        verticalScrollBar()->setValue(scrolled);
    }
    QSize minimumSizeHint() const override { return {0, kBoxHeight}; } // One row.

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        fit();
        QListView::resizeEvent(event);
    }

private:
    static constexpr int kBoxHeight = 38;
    static constexpr int kHeading = 28;

    class Boxes final : public QStyledItemDelegate {
    public:
        explicit Boxes(Wall* wall) : QStyledItemDelegate(wall), m_wall(wall) {}
        QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex& index) const override
        {
            const Shown* const row = m_wall->m_model->at(index);
            return row && row->kind == Shown::Kind::Heading ? QSize(m_wall->m_box * m_wall->m_perRow, kHeading)
                                                            : QSize(m_wall->m_box, kBoxHeight);
        }
        void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
        {
            const Shown* const row = m_wall->m_model->at(index);
            if (!row || row->kind == Shown::Kind::Gap) { return; }
            p->save();
            p->setRenderHint(QPainter::Antialiasing);
            const bool current = m_wall->hasFocus() && m_wall->currentIndex() == index;
            QFont font = option.font;
            font.setPixelSize(12);
            if (row->kind == Shown::Kind::Heading) {
                const QRect line = option.rect.adjusted(3, 6, -3, 0);
                font.setWeight(QFont::DemiBold);
                p->setFont(font);
                p->setPen(colour(Style::kTextPrimary, "text"));
                p->drawText(line, Qt::AlignLeft | Qt::AlignVCenter, row->words);
                const int after = p->fontMetrics().horizontalAdvance(row->words) + 8;
                font.setWeight(QFont::Normal);
                font.setUnderline(current || (option.state & QStyle::State_MouseOver && !row->opens.isEmpty()));
                p->setFont(font);
                p->setPen(colour(Style::kTextSecondary, "text-secondary"));
                p->drawText(line.adjusted(after, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, row->detail);
                p->restore();
                return;
            }
            const QRectF box = QRectF(option.rect).adjusted(2.5, 2.5, -2.5, -2.5);
            const bool done = row->confirmed > 0;
            const bool worked = row->worked > 0;
            QColor tone = done ? confirmedTone() : worked ? workedTone() : colour(Style::kBorder, "border");
            QColor fill = tone;
            fill.setAlpha(done ? 62 : worked ? 90 : 0);
            p->setPen(QPen(current || option.state & QStyle::State_MouseOver ? colour(Style::kTextPrimary, "text") : tone, 1));
            p->setBrush(fill);
            p->drawRoundedRect(box, 3, 3);
            p->setFont(font);
            p->setPen(worked ? colour(Style::kTextPrimary, "text") : colour(Style::kTextSecondary, "text-secondary"));
            QRectF words = box.adjusted(6, 2, -4, -9);
            if (row->country) { words = CountryFlags::drawBeside(p, words.toRect(), row->name, p->fontMetrics(), row->words); }
            p->drawText(words, Qt::AlignLeft | Qt::AlignVCenter,
                        p->fontMetrics().elidedText(row->words, Qt::ElideRight, static_cast<int>(words.width())));
            // A dot for each band.
            const qsizetype bands = m_wall->m_bands.size();
            const double step = std::min(6.0, (box.width() - 10) / std::max<qsizetype>(1, bands));
            p->setPen(Qt::NoPen);
            for (qsizetype i = 0; i < bands && step >= 2.5; ++i) {
                const QString& band = m_wall->m_bands.at(i);
                p->setBrush(row->bands.contains(band) ? bandColour(band) : colour(Style::kInsetBorder, "raised"));
                p->drawEllipse(QPointF(box.left() + 7 + i * step, box.bottom() - 5), std::min(2.0, step / 2 - 0.3), std::min(2.0, step / 2 - 0.3));
            }
            p->restore();
        }

    private:
        Wall* const m_wall;
    };

    // Whether there is a scroll bar is worked out here and not left to the
    // view, whose boxes would change their size when it comes and goes.
    void fit()
    {
        const int all = width();
        const int bar = verticalScrollBar()->sizeHint().width();
        const auto tryWidth = [this](int wide) {
            m_perRow = m_across > 0 ? m_across : std::max(1, (wide - 1) / m_least);
            m_box = std::max(1, (wide - 1) / m_perRow);
            int tall = 0;
            int inRow = 0;
            for (const Shown& row : m_model->rows) {
                if (row.kind == Shown::Kind::Heading) {
                    tall += kHeading;
                    inRow = 0;
                } else if (inRow++ % m_perRow == 0) {
                    tall += kBoxHeight;
                }
            }
            return tall;
        };
        const bool scrolls = tryWidth(all) > height();
        if (scrolls) { tryWidth(all - bar); }
        setVerticalScrollBarPolicy(scrolls ? Qt::ScrollBarAlwaysOn : Qt::ScrollBarAlwaysOff);
        scheduleDelayedItemsLayout();
    }

    ShownModel* m_model;
    QStringList m_bands;
    int m_least{70};
    int m_across{0};
    int m_box{70};
    int m_perRow{1};
};

// ---- the panel ----------------------------------------------------------------

AwardsPanel::AwardsPanel(LogbookAccess* logbook, QWidget* parent) : LogbookPanel(parent), m_logbook(logbook)
{
    setObjectName(QStringLiteral("awardsPanel"));
    for (const Award award : kAwards) {
        AwardResult none;
        none.award = award;
        m_all.append(none);
    }
    auto* across = new QHBoxLayout(this);
    across->setContentsMargins(6, 6, 6, 6);
    across->setSpacing(8);
    across->setSizeConstraint(QLayout::SetNoConstraint); // The parts change with the size.

    m_cardArea = new QScrollArea(this);
    m_cardArea->setObjectName(QStringLiteral("awardCards"));
    m_cardArea->setWidgetResizable(true);
    m_cardArea->setFrameShape(QFrame::NoFrame);
    m_cardArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_cardArea->setFixedWidth(kCards);
    m_cardArea->setStyleSheet(QStringLiteral("QScrollArea#awardCards, QWidget#awardCardsBody { background: transparent; border: none; }"));
    auto* cards = new QWidget;
    cards->setObjectName(QStringLiteral("awardCardsBody"));
    auto* cardColumn = new QVBoxLayout(cards);
    cardColumn->setContentsMargins(0, 0, 4, 0);
    cardColumn->setSpacing(6);
    auto* oneOfThem = new QButtonGroup(this);
    for (const Award award : kAwards) {
        auto* card = new Card(award, cards);
        oneOfThem->addButton(card);
        cardColumn->addWidget(card);
        m_cards.append(card);
        connect(card, &QAbstractButton::clicked, this, [this, award] { showAward(award); });
        connect(card->worked(), &QPushButton::clicked, this, [this, award] {
            showAward(award);
            openContacts({}, false, {});
        });
        connect(card->confirmed(), &QPushButton::clicked, this, [this, award] {
            showAward(award);
            openContacts({}, true, {});
        });
    }
    cardColumn->addStretch(1);
    m_cardArea->setWidget(cards);
    across->addWidget(m_cardArea);

    auto* down = new QVBoxLayout;
    down->setSpacing(5);
    across->addLayout(down, 1);
    auto* top = new QWidget(this);
    top->setObjectName(QStringLiteral("awardTop"));
    auto* line = new FlowLayout(top, 6);
    m_heading = makeLabel(QStringLiteral("awardHeading"), 14, Style::kTextPrimary, top, true);
    m_heading->setFixedHeight(24);
    line->addWidget(m_heading);
    const auto choice = [top, line](const QString& name, const QString& means) {
        auto* box = new QComboBox(top);
        box->setObjectName(name);
        box->setAccessibleName(means);
        box->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        box->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), box));
        box->setFixedHeight(24);
        line->addWidget(box);
        return box;
    };
    m_awardChoice = choice(QStringLiteral("awardChoice"), tr("Award"));
    for (const Award award : kAwards) { m_awardChoice->addItem(awardTitle(award)); }
    connect(m_awardChoice, &QComboBox::activated, this, [this](int index) { showAward(kAwards[index]); });
    m_bandChoice = choice(QStringLiteral("awardBand"), tr("Band"));
    connect(m_bandChoice, &QComboBox::activated, this, [this](int index) {
        showFilter({m_bandChoice->itemData(index).toString(), m_filter.modeGroup});
    });
    m_modeChoice = choice(QStringLiteral("awardMode"), tr("Mode"));
    m_modeChoice->addItem(tr("All modes"), QString());
    for (const QString& group : {QStringLiteral("CW"), QStringLiteral("PHONE"), QStringLiteral("DATA")}) {
        m_modeChoice->addItem(modeWords(group), group);
    }
    connect(m_modeChoice, &QComboBox::activated, this, [this](int index) {
        showFilter({m_filter.band, m_modeChoice->itemData(index).toString()});
    });
    m_neededButton = makeButton(QStringLiteral("awardNeeded"), tr("Only what I still need"), top);
    m_neededButton->setCheckable(true);
    m_neededButton->setFixedHeight(24);
    connect(m_neededButton, &QPushButton::clicked, this, &AwardsPanel::showOnlyNeeded);
    line->addWidget(m_neededButton);
    line->setRightFrom(line->count());
    auto* figures = new QWidget(top);
    auto* together = new QHBoxLayout(figures);
    together->setContentsMargins(0, 0, 0, 0);
    together->setSpacing(10);
    m_worked = makeFigure(QStringLiteral("awardWorked"), Style::kTextPrimary, 12, figures);
    m_confirmed = makeFigure(QStringLiteral("awardConfirmed"), Style::kGreenText, 12, figures);
    for (QPushButton* const figure : {m_worked, m_confirmed}) {
        figure->setIconSize({10, 10});
        figure->setFixedHeight(24);
        together->addWidget(figure);
    }
    line->addWidget(figures);
    connect(m_worked, &QPushButton::clicked, this, [this] { openContacts({}, false, m_filter); });
    connect(m_confirmed, &QPushButton::clicked, this, [this] { openContacts({}, true, m_filter); });
    down->addWidget(top);

    m_note = makeLabel(QStringLiteral("awardNote"), 12, Style::kTextSecondary, this);
    m_note->setWordWrap(true);
    down->addWidget(m_note);
    m_bandBox = new QWidget(this);
    m_bandBox->setObjectName(QStringLiteral("awardBands"));
    m_bandGrid = new QGridLayout(m_bandBox);
    m_bandGrid->setContentsMargins(0, 2, 0, 2);
    m_bandGrid->setHorizontalSpacing(16);
    m_bandGrid->setVerticalSpacing(3);
    down->addWidget(m_bandBox);

    m_wall = new Wall(this);
    m_wall->setAccessibleName(tr("What the award asks for"));
    m_wall->installEventFilter(this);
    connect(m_wall, &QListView::clicked, this, [this](const QModelIndex& index) { openIndex(index.row()); });
    down->addWidget(m_wall, 1);
    m_message = makeLabel(QStringLiteral("awardMessage"), 12, Style::kTextSecondary, this);
    m_message->setWordWrap(true);
    m_message->hide();
    down->addWidget(m_message);

    m_changedTimer.setInterval(kSettleMs);
    m_changedTimer.setSingleShot(true);
    connect(&m_changedTimer, &QTimer::timeout, this, &AwardsPanel::readAgain);
    if (logbook) {
        const auto later = [this] {
            m_stale = true;
            if (isVisible() && !m_changedTimer.isActive()) { m_changedTimer.start(); }
        };
        connect(logbook, &LogbookAccess::changed, this, later);
        connect(logbook, &LogbookAccess::stateChanged, this, later);
    }
    m_result.award = m_award;
    fillBands();
    showCards();
    showResult();
    arrange();
}

AwardsPanel::~AwardsPanel() = default;

QString AwardsPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void AwardsPanel::showAward(Award award)
{
    if (award == m_award) { return; }
    m_award = award;
    m_wall->verticalScrollBar()->setValue(0);
    read();
    showCards();
    m_cardArea->ensureWidgetVisible(m_cards.at(m_awardChoice->currentIndex()), 0, 0);
}

void AwardsPanel::showFilter(const AwardFilter& filter)
{
    if (filter.band == m_filter.band && filter.modeGroup == m_filter.modeGroup) { return; }
    m_filter = filter;
    fillBands();
    read();
}

void AwardsPanel::showOnlyNeeded(bool on)
{
    m_onlyNeeded = on;
    showResult();
}

QStringList AwardsPanel::shownEntries() const
{
    QStringList out;
    for (const Shown& row : m_wall->rows()) {
        if (row.kind == Shown::Kind::Entry) { out << row.key; }
    }
    return out;
}

// ---- reading ------------------------------------------------------------------

void AwardsPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    if (m_stale) { readAgain(); }
}

void AwardsPanel::readAgain()
{
    m_changedTimer.stop();
    if (!isVisible()) {
        m_stale = true;
        return;
    }
    m_stale = false;
    read();
    readCards();
}

void AwardsPanel::read()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    const int asked = ++m_asked;
    if (!log) {
        m_result = {};
        m_result.award = m_award;
        const QString reason = m_logbook ? m_logbook->unavailableReason() : QString();
        m_result.problem = reason.isEmpty() ? tr("There is no logbook here.") : reason;
        showResult();
        return;
    }
    log->ask<AwardResult>(this, [award = m_award, filter = m_filter](LogbookStore& store) { return awards(store, award, filter); },
                          [this, asked](const AwardResult& result) {
        if (asked != m_asked) { return; } // Something else was chosen since.
        m_result = result;
        showResult();
    });
}

void AwardsPanel::readCards()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    const int asked = ++m_cardsAsked;
    if (m_cardsDropped) { *m_cardsDropped = true; }
    m_cardsDropped = std::make_shared<std::atomic<bool>>(false);
    if (!log) {
        for (AwardResult& one : m_all) {
            const Award award = one.award;
            one = {};
            one.award = award;
        }
        showCards();
        return;
    }
    // One award at a time, so that a save need not wait for all of them.
    const auto all = std::make_shared<QVector<AwardResult>>();
    log->inBatches(this, [all, dropped = m_cardsDropped](LogbookStore& store) {
        if (*dropped) { return false; }
        all->append(awards(store, kAwards[all->size()]));
        return all->size() < static_cast<qsizetype>(std::size(kAwards));
    }, [this, all, asked] {
        if (asked != m_cardsAsked) { return; }
        m_all = *all;
        fillBands();
        showCards();
        showResult();
    });
}

// ---- showing ------------------------------------------------------------------

QString AwardsPanel::whereInWords() const
{
    QStringList words;
    if (!m_filter.band.isEmpty()) { words << m_filter.band; }
    if (!m_filter.modeGroup.isEmpty()) { words << modeWords(m_filter.modeGroup); }
    return words.isEmpty() ? QString() : tr(" on %1").arg(words.join(QStringLiteral(", ")));
}

void AwardsPanel::showCards()
{
    for (qsizetype i = 0; i < m_cards.size(); ++i) {
        m_cards.at(i)->show(m_all.at(i));
        m_cards.at(i)->setChecked(m_cards.at(i)->award() == m_award);
    }
    m_awardChoice->setCurrentIndex(static_cast<int>(std::find(std::begin(kAwards), std::end(kAwards), m_award) - std::begin(kAwards)));
}

// The usual bands, and whatever else is in the log.
void AwardsPanel::fillBands()
{
    QStringList others = kUsualBands;
    if (!m_filter.band.isEmpty()) { others << m_filter.band; }
    for (const AwardResult& one : std::as_const(m_all)) { others << one.byBand.keys(); }
    others.removeDuplicates();
    QStringList bands;
    for (const QString& band : ContactFields::bandNames()) {
        if (others.removeAll(band) > 0) { bands << band; }
    }
    bands << others;
    if (bands != m_bands) {
        m_bands = bands;
        const QSignalBlocker quiet(m_bandChoice);
        m_bandChoice->clear();
        m_bandChoice->addItem(tr("All bands"), QString());
        for (const QString& band : std::as_const(bands)) { m_bandChoice->addItem(band, band); }
        for (BandLine* const line : std::as_const(m_bandLines)) {
            m_bandGrid->removeWidget(line);
            line->hide();
            line->deleteLater();
        }
        m_bandLines.clear();
        for (const QString& band : std::as_const(bands)) {
            auto* line = new BandLine(band, m_bandBox);
            connect(line->choose(), &QPushButton::clicked, this, [this, band](bool on) {
                showFilter({on ? band : QString(), m_filter.modeGroup});
            });
            connect(line->worked(), &QPushButton::clicked, this, [this, band] { openContacts({}, false, {band, m_filter.modeGroup}); });
            connect(line->confirmed(), &QPushButton::clicked, this, [this, band] { openContacts({}, true, {band, m_filter.modeGroup}); });
            m_bandLines.append(line);
        }
        arrange();
    }
    m_bandChoice->setCurrentIndex(std::max(0, m_bandChoice->findData(m_filter.band)));
    m_modeChoice->setCurrentIndex(std::max(0, m_modeChoice->findData(m_filter.modeGroup)));
}

void AwardsPanel::showResult()
{
    const Award award = m_result.award;
    const bool known = m_result.problem.isEmpty();
    setWords(m_heading, awardTitle(award));
    const QString worked = tr("%1 worked").arg(number(m_result.worked));
    const QString confirmed = tr("%1 confirmed").arg(number(m_result.confirmed));
    setFigure(m_worked, worked, m_result.worked, worked);
    setFigure(m_confirmed, confirmed, m_result.confirmed, confirmed);
    m_neededButton->setChecked(m_onlyNeeded);
    setWords(m_note, !countsOnBand(award, QStringLiteral("60m")) ? tr("Only LoTW and paper cards count here. eQSL and QRZ do not, nor do contacts on 60m.")
                     : isConfirmedByCardsOnly(award) ? tr("Only LoTW and paper cards count here. eQSL and QRZ do not.")
                     : isConfirmedByQrz(award) ? tr("LoTW, paper cards, eQSL and QRZ count here.")
                                               : tr("LoTW, paper cards and eQSL count here. QRZ does not."));
    int most = 1;
    for (const AwardCount& count : std::as_const(m_result.byBand)) { most = std::max(most, count.worked); }
    const int full = awardEntries(award).isEmpty() ? most : sizeOf(award);
    for (BandLine* const line : std::as_const(m_bandLines)) {
        line->show(m_result.byBand.value(line->band()), full, line->band() == m_filter.band);
    }

    const QString where = whereInWords();
    const auto shown = [&](const AwardRow& row) {
        Shown out;
        out.key = row.key;
        out.name = row.name;
        out.words = award == Award::Dxcc || award == Award::States ? row.key : row.name;
        out.country = award == Award::Dxcc;
        out.worked = row.worked;
        out.confirmed = row.confirmed;
        out.bands = row.byBand.keys();
        out.detail = row.worked == 0 ? tr("Not worked%1").arg(where)
            : tr("%1%2, %3").arg(contactsInWords(row.worked), where, row.confirmed > 0 ? tr("confirmed") : tr("not confirmed"));
        return out;
    };
    QHash<QString, AwardRow> rows;
    for (const AwardRow& row : std::as_const(m_result.rows)) { rows.insert(row.key, row); }
    const QStringList missing = needed(m_result);
    const QSet<QString> open(missing.cbegin(), missing.cend());
    const QVector<AwardEntry>& all = awardEntries(award);
    const bool tiles = award == Award::States;
    QVector<Shown> wall;
    const auto entry = [&](const AwardEntry& one) {
        AwardRow row = rows.value(one.key);
        row.key = one.key;
        row.name = one.name;
        return shown(row);
    };
    if (!known || !m_result.bandCounts) {
        // Nothing can be said about any of them.
    } else if (award == Award::Dxcc) {
        for (const AwardEntry& continent : awardEntries(Award::Continents)) {
            Shown heading;
            heading.kind = Shown::Kind::Heading;
            heading.key = QStringLiteral("=") + continent.key;
            heading.words = heading.name = continent.name;
            QVector<Shown> boxes;
            int count = 0;
            for (const AwardEntry& country : all) {
                if (country.continent != continent.key) { continue; }
                ++count;
                if (rows.contains(country.key)) { heading.opens << country.key; }
                if (!m_onlyNeeded || open.contains(country.key)) { boxes.append(entry(country)); }
            }
            heading.detail = tr("%1 of %2 worked%3").arg(number(static_cast<int>(heading.opens.size())), number(count), where);
            heading.worked = static_cast<int>(heading.opens.size());
            if (boxes.isEmpty()) { continue; }
            wall << heading << boxes;
        }
    } else if (tiles && m_wall->width() >= 12 * 36) {
        // Each state about where it is on a map.
        static const QStringList map = QStringLiteral(
            "AK,,,,,,,,,,,ME|,,,,,,,,,,VT,NH|,WA,ID,MT,ND,MN,IL,WI,MI,NY,RI,MA|,OR,NV,WY,SD,IA,IN,OH,PA,NJ,CT,|"
            ",CA,UT,CO,NE,MO,KY,WV,VA,MD,DE,|,,AZ,NM,KS,AR,TN,NC,SC,,,|,,,,OK,LA,MS,AL,GA,,,|HI,,,,TX,,,,,FL,,")
            .split(QRegularExpression(QStringLiteral("[,|]")));
        for (const QString& code : map) {
            const auto state = std::find_if(all.cbegin(), all.cend(), [&code](const AwardEntry& one) { return one.key == code; });
            if (state == all.cend() || (m_onlyNeeded && !open.contains(code))) {
                Shown gap;
                gap.kind = Shown::Kind::Gap;
                wall << gap;
            } else {
                wall << entry(*state);
            }
        }
    } else if (!all.isEmpty()) {
        for (const AwardEntry& one : all) {
            if (!m_onlyNeeded || open.contains(one.key)) { wall << entry(one); }
        }
    } else {
        for (const AwardRow& row : std::as_const(m_result.rows)) {
            if (!m_onlyNeeded || open.contains(row.key)) { wall << shown(row); }
        }
    }
    const bool mapped = tiles && std::any_of(wall.cbegin(), wall.cend(), [](const Shown& one) { return one.kind == Shown::Kind::Gap; });
    const int least = award == Award::Counties || award == Award::Continents ? 150
        : award == Award::Parks || award == Award::Summits                   ? 104
        : award == Award::States                                             ? 44
                                                                             : 72;
    const bool nothing = std::none_of(wall.cbegin(), wall.cend(), [](const Shown& one) { return one.kind == Shown::Kind::Entry; });
    m_wall->show(nothing ? QVector<Shown>() : wall, least, mapped ? 12 : 0, m_bands);
    const QString words = !known   ? m_result.problem
        : !m_result.bandCounts     ? tr("%1 does not count for this award.").arg(m_filter.band)
        : !nothing                 ? QString()
        : m_result.rows.isEmpty()  ? tr("Nothing worked%1 so far.").arg(where)
                                   : tr("Everything here is confirmed%1.").arg(where);
    setWords(m_message, words);
    m_message->setVisible(!words.isEmpty());
}

void AwardsPanel::arrange()
{
    const bool narrow = width() < kNarrow;
    m_cardArea->setVisible(!narrow);
    m_heading->setVisible(!narrow);
    m_awardChoice->setVisible(narrow);
    const bool low = height() < kRoomForBands;
    m_bandBox->setVisible(!low);
    if (m_worked->icon().isNull() != low) {
        m_worked->setIcon(low ? QIcon() : keyTo(workedTone(), 90));
        m_confirmed->setIcon(low ? QIcon() : keyTo(confirmedTone(), 62));
    }
    const int room = width() - 12 - (narrow ? 0 : kCards + 8);
    const int columns = std::clamp((room + 16) / (kBandLine + 16), 1, 5);
    for (BandLine* const line : std::as_const(m_bandLines)) { m_bandGrid->removeWidget(line); }
    for (int i = 0; i < 5; ++i) { m_bandGrid->setColumnStretch(i, i < columns ? 1 : 0); }
    for (int i = 0; i < m_bandLines.size(); ++i) {
        m_bandGrid->addWidget(m_bandLines.at(i), i / columns, i % columns);
        m_bandLines.at(i)->QWidget::show();
    }
}

void AwardsPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    arrange();
}

// ---- opening ------------------------------------------------------------------

bool AwardsPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_wall && event->type() == QEvent::Resize && m_result.award == Award::States) {
        QTimer::singleShot(0, this, &AwardsPanel::showResult); // The map of the states needs room.
    }
    if (watched == m_wall && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space) {
            openIndex(m_wall->currentIndex().row());
            return true;
        }
    }
    return LogbookPanel::eventFilter(watched, event);
}

void AwardsPanel::openContacts(const QStringList& entries, bool confirmed, const AwardFilter& filter)
{
    LogFilter wanted;
    wanted.award = awardId(m_award);
    wanted.awardEntries = entries;
    if (!filter.band.isEmpty()) { wanted.bands = {filter.band}; }
    if (!filter.modeGroup.isEmpty()) { wanted.modeGroups = {filter.modeGroup}; }
    if (confirmed) { wanted.confirmed = 1; }
    emit contactsWanted(wanted);
}

void AwardsPanel::openEntry(const QString& key)
{
    for (int i = 0; i < m_wall->rows().size(); ++i) {
        if (m_wall->rows().at(i).key == key) { openIndex(i); }
    }
}

void AwardsPanel::openIndex(int row)
{
    if (row < 0 || row >= m_wall->rows().size() || m_result.award != m_award) { return; }
    const Shown shown = m_wall->rows().at(row);
    if (shown.kind == Shown::Kind::Gap) { return; }
    if (shown.worked == 0) {
        setWords(m_message, tr("%1: %2.").arg(shown.name, shown.kind == Shown::Kind::Heading ? shown.detail
                                                                                          : tr("not worked%1").arg(whereInWords())));
        m_message->show();
        return;
    }
    m_message->hide();
    openContacts(shown.kind == Shown::Kind::Heading ? shown.opens : QStringList{shown.key}, false, m_filter);
}

} // namespace NereusSDR
