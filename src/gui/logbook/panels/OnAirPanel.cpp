// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#include "OnAirPanel.h"

#include "core/AppSettings.h"
#include "gui/logbook/BandColours.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LiveSpots.h"
#include "models/logbook/PlaceNames.h"

#include <QAbstractListModel>
#include <QComboBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QListView>
#include <QPainter>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <algorithm>
#include <optional>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr auto kShowKey = "Logbook/OnAir/Show";
constexpr auto kBandKey = "Logbook/OnAir/Band";
constexpr int kAgeMs = 15 * 1000;
constexpr int kRowHeight = 66;
constexpr int kSideBySide = 250; // Wide enough for both pickers in one line.
constexpr const char* kBands[] = {"160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m", "4m", "2m", "70cm"};

} // namespace

class OnAirPanel::Rows final : public QAbstractListModel {
public:
    Rows(PlaceNames* places, QObject* parent) : QAbstractListModel(parent), m_places(places) {}
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : static_cast<int>(m_spots.size()); }
    QVariant data(const QModelIndex& at, int role) const override
    {
        if (!at.isValid() || at.row() >= m_spots.size()) { return {}; }
        const RankedSpot& spot = m_spots.at(at.row());
        if (role == Qt::DisplayRole || role == Qt::AccessibleTextRole) {
            const QString said = OnAirPanel::tr("%1 on %2, %3 %4, %5. %6. Heard %7 minutes ago.")
                .arg(spot.call, spot.band, spotMhz(spot.hz), spot.mode, spot.country, SpotRanking::words(spot))
                .arg(minutes(spot));
            const QString where = m_places->words(spot.park, spot.summit);
            return where.isEmpty() ? said : said + u' ' + where + u'.';
        }
        if (role == Qt::ToolTipRole) {
            const QString where = m_places->words(spot.park, spot.summit);
            const QString does = OnAirPanel::tr("Tunes to %1 and fills in the callsign").arg(spot.call);
            if (where.isEmpty()) { return does; }
            // The names are not from here, so nothing in them counts as HTML.
            return QStringLiteral("<qt>%1<br>%2</qt>").arg(where.toHtmlEscaped(), does.toHtmlEscaped());
        }
        return {};
    }
    void put(const QVector<RankedSpot>& spots, const QDateTime& now)
    {
        beginResetModel();
        m_spots = spots;
        m_now = now;
        endResetModel();
    }
    void setNow(const QDateTime& now) { m_now = now; }
    const RankedSpot& spot(int row) const { return m_spots.at(row); }
    const QVector<RankedSpot>& spots() const { return m_spots; }
    qint64 minutes(const RankedSpot& spot) const { return std::max<qint64>(0, spot.at.secsTo(m_now) / 60); }

private:
    PlaceNames* const m_places;
    QVector<RankedSpot> m_spots;
    QDateTime m_now;
};

class OnAirPanel::Painter final : public QStyledItemDelegate {
public:
    Painter(const Rows* rows, const ContactInProgress* contact, QObject* parent)
        : QStyledItemDelegate(parent), m_rows(rows), m_contact(contact) {}
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {100, kRowHeight}; }
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& at) const override
    {
        const RankedSpot& spot = m_rows->spot(at.row());
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRectF card = QRectF(option.rect).adjusted(0.5, 0.5, -0.5, -4.5);
        const bool over = option.state & (QStyle::State_MouseOver | QStyle::State_HasFocus);
        p->setPen(colour(over ? Style::kAccent : Style::kBorderSubtle, over ? "accent" : "border"));
        p->setBrush(colour(Style::kPanelBg, "panel"));
        p->drawRoundedRect(card, 3, 3);
        if (spot.call == m_contact->call()) { // The station on the form.
            QColor under = colour(Style::kAccent, "accent");
            under.setAlpha(38);
            p->setBrush(under);
            p->drawRoundedRect(card, 3, 3);
        }
        p->fillRect(QRectF(card.left(), card.top() + 1, 3, card.height() - 2), needColour(spot.need));

        const QRect in = option.rect.adjusted(11, 5, -8, -9);
        const int line = in.height() / 3;
        const auto lineAt = [&in, line](int row) { return QRect(in.left(), in.top() + row * line, in.width(), line); };
        const auto font = [&option](int px, bool bold) {
            QFont out = option.font;
            out.setPixelSize(px);
            out.setWeight(bold ? QFont::Bold : QFont::Normal);
            return out;
        };
        const QColor plain = colour(Style::kTextPrimary, "text-primary");
        const QColor quiet = colour(Style::kTextSecondary, "text-secondary");
        // On the right first, and the left has what remains.
        const auto put = [p](QRect box, const QString& words, const QFont& font, const QColor& tone, Qt::Alignment side) {
            const QFontMetrics size(font);
            p->setFont(font);
            p->setPen(tone);
            const QString shown = size.elidedText(words, Qt::ElideRight, box.width());
            p->drawText(box, static_cast<int>(side | Qt::AlignVCenter), shown);
            return size.horizontalAdvance(shown);
        };
        QRect top = lineAt(0);
        top.setRight(top.right() - put(top, OnAirPanel::tr("%1m").arg(m_rows->minutes(spot)), font(12, false), quiet, Qt::AlignRight) - 6);
        QFont pillFont = font(11, true);
        const int pill = QFontMetrics(pillFont).horizontalAdvance(spot.band) + 12;
        const int call = put(top.adjusted(0, 0, -pill - 8, 0), spot.call, font(14, true), colour(Style::kAccent, "accent"), Qt::AlignLeft);
        const QRectF box(top.left() + call + 8, top.top() + 1, pill, top.height() - 2);
        p->setPen(Qt::NoPen);
        p->setBrush(bandColour(spot.band));
        p->drawRoundedRect(box, 2, 2);
        p->setPen(QColor(0x06, 0x10, 0x1a));
        p->setFont(pillFont);
        p->drawText(box, Qt::AlignCenter, spot.band);

        QRect middle = lineAt(1);
        middle.setRight(middle.right() - 8
            - put(middle, spotMhz(spot.hz) + u' ' + spot.mode, Workspace::monoFont(option.font, 11), quiet, Qt::AlignRight));
        put(CountryFlags::drawBeside(p, middle, spot.country, QFontMetrics(font(13, false))), spot.country, font(13, false), plain,
            Qt::AlignLeft);
        QRect last = lineAt(2);
        QString where = m_contact->places()->words(spot.park, spot.summit);
        last.setLeft(last.left() + put(last, SpotRanking::words(spot), font(12, false), quiet, Qt::AlignLeft) + 8);
        // In a narrow row the reference counts for more than what kind it is.
        const QString first = (spot.park.isEmpty() ? spot.summit : spot.park).section(u',', 0, 0);
        if (!first.isEmpty() && QFontMetrics(font(12, false)).horizontalAdvance(where) > last.width()) {
            where = where.mid(std::max<qsizetype>(0, where.indexOf(first)));
        }
        if (!where.isEmpty() && last.width() > 0) {
            put(last, where, font(12, false), WorkspacePreview::statusColour(QColor(QLatin1String(Style::kGreenText)), "ok"), Qt::AlignLeft);
        }
        p->restore();
    }

private:
    const Rows* const m_rows;
    const ContactInProgress* const m_contact;
};

OnAirPanel::OnAirPanel(LiveSpots* spots, ContactInProgress* contact, GoToSpot go, QWidget* parent)
    : LogbookPanel(parent), m_spots(spots), m_go(std::move(go))
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(8, 8, 8, 6);
    column->setSpacing(6);
    m_picks = new QHBoxLayout;
    m_picks->setSpacing(6);
    const auto picker = [this](const QString& name, const QString& title, int share) {
        auto* box = new QComboBox(this);
        box->setObjectName(name);
        box->setAccessibleName(title);
        box->setToolTip(title);
        box->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), box));
        box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        m_picks->addWidget(box, share);
        return box;
    };
    AppSettings& settings = AppSettings::instance();
    // Each says how far down the ranking to go.
    m_show = picker(QStringLiteral("onAirShow"), tr("Which callsigns to show"), 3);
    m_show->addItem(tr("New countries"), static_cast<int>(SpotNeed::NewCountry));
    m_show->addItem(tr("New countries and bands"), static_cast<int>(SpotNeed::NewOnBand));
    m_show->addItem(tr("Everything new"), static_cast<int>(SpotNeed::NewForMode));
    m_show->addItem(tr("New or not confirmed"), static_cast<int>(SpotNeed::NotConfirmed));
    m_show->addItem(tr("All spots"), static_cast<int>(SpotNeed::Worked));
    const int kept = m_show->findData(settings.value(QLatin1String(kShowKey), static_cast<int>(SpotNeed::NewForMode)).toInt());
    m_show->setCurrentIndex(kept < 0 ? 2 : kept);
    m_band = picker(QStringLiteral("onAirBand"), tr("Which band to show"), 2);
    m_band->addItem(tr("All bands"), QString());
    for (const char* band : kBands) { m_band->addItem(QString::fromLatin1(band), QString::fromLatin1(band)); }
    m_band->setCurrentIndex(std::max(0, m_band->findData(settings.value(QLatin1String(kBandKey)).toString())));
    column->addLayout(m_picks);

    m_words = makeLabel(QStringLiteral("onAirWords"), 12, Style::kTextSecondary, this);
    m_words->setWordWrap(true);
    column->addWidget(m_words);
    m_rows = new Rows(contact->places(), this);
    m_list = new QListView(this);
    m_list->setObjectName(QStringLiteral("onAirList"));
    m_list->setAccessibleName(tr("Callsigns on the air"));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setStyleSheet(QStringLiteral("QListView { background: transparent; }"));
    m_list->viewport()->setAutoFillBackground(false);
    m_list->setUniformItemSizes(true);
    m_list->setMouseTracking(true);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setModel(m_rows);
    m_list->setItemDelegate(new Painter(m_rows, contact, m_list));
    m_list->installEventFilter(this);
    column->addWidget(m_list, 1);

    connect(m_list, &QListView::clicked, this, &OnAirPanel::choose);
    for (QComboBox* const box : {m_show, m_band}) {
        connect(box, &QComboBox::activated, this, [this] {
            AppSettings::instance().setValue(QLatin1String(kShowKey), m_show->currentData().toInt());
            AppSettings::instance().setValue(QLatin1String(kBandKey), m_band->currentData().toString());
            m_refused.clear();
            refresh();
        });
    }
    connect(spots, &LiveSpots::changed, this, [this] {
        if (isVisible()) { refresh(); }
    });
    connect(contact, &ContactInProgress::changed, m_list->viewport(), qOverload<>(&QWidget::update));
    connect(contact->places(), &PlaceNames::changed, m_list->viewport(), qOverload<>(&QWidget::update));
    m_ageTimer.setInterval(kAgeMs);
    connect(&m_ageTimer, &QTimer::timeout, this, [this] {
        m_rows->setNow(m_spots->now());
        m_list->viewport()->update();
    });
    refresh();
}

QString OnAirPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void OnAirPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    m_ageTimer.start();
    refresh();
}

void OnAirPanel::resizeEvent(QResizeEvent* event)
{
    m_picks->setDirection(width() < kSideBySide ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    LogbookPanel::resizeEvent(event);
}

void OnAirPanel::hideEvent(QHideEvent* event)
{
    m_ageTimer.stop();
    LogbookPanel::hideEvent(event);
}

bool OnAirPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::KeyPress) {
        const auto* const key = static_cast<QKeyEvent*>(event);
        if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) && m_list->currentIndex().isValid()) {
            if (!key->isAutoRepeat()) { choose(m_list->currentIndex()); }
            return true;
        }
    }
    return LogbookPanel::eventFilter(watched, event);
}

void OnAirPanel::refresh()
{
    const auto least = static_cast<SpotNeed>(m_show->currentData().toInt());
    const QString band = m_band->currentData().toString();
    QVector<RankedSpot> shown;
    for (const RankedSpot& spot : m_spots->spots()) {
        if (spot.need <= least && (band.isEmpty() || spot.band == band)) { shown.append(spot); }
    }
    if (shown != m_rows->spots()) {
        // The operator stays where he was in the list.
        const int scrolled = m_list->verticalScrollBar()->value();
        std::optional<RankedSpot> chosen;
        if (const QModelIndex at = m_list->currentIndex(); at.isValid()) { chosen = m_rows->spot(at.row()); }
        m_rows->put(shown, m_spots->now());
        const auto same = [&chosen](const RankedSpot& spot) {
            return chosen && spot.call == chosen->call && spot.band == chosen->band && spot.modeGroup == chosen->modeGroup;
        };
        const auto found = std::find_if(shown.cbegin(), shown.cend(), same);
        if (found != shown.cend()) { m_list->setCurrentIndex(m_rows->index(static_cast<int>(found - shown.cbegin()))); }
        m_list->verticalScrollBar()->setValue(scrolled);
    } else {
        m_rows->setNow(m_spots->now());
        m_list->viewport()->update();
    }
    const QString problem = m_spots->problem();
    QString words = shown.size() == 1 ? tr("1 callsign") : tr("%1 callsigns").arg(shown.size());
    if (!problem.isEmpty()) {
        words = problem;
    } else if (m_spots->spots().isEmpty()) {
        words = tr("No spots so far. Tools > Spot Hub turns on where they come from.");
    } else if (shown.isEmpty()) {
        words = least == SpotNeed::Worked ? tr("Nobody is spotted on %1 right now.").arg(band)
            : band.isEmpty()              ? tr("Nothing on the air right now that you need.")
                                          : tr("Nothing on %1 right now that you need.").arg(band);
    }
    setWords(m_words, m_refused.isEmpty() ? words : m_refused);
}

void OnAirPanel::choose(const QModelIndex& at)
{
    if (!at.isValid() || !m_go) { return; }
    m_refused = m_go(m_rows->spot(at.row()).index);
    refresh();
}

} // namespace NereusSDR
