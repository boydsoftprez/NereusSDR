// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Confirmations panel of the station logbook.
#include "ConfirmationsPanel.h"

#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/Awards.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/ServiceQueue.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/PanelTable.h"
#include "models/logbook/LogbookAccess.h"

#include <QAbstractTableModel>
#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLocale>
#include <QPainter>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kSettleMs = 250;
constexpr int kRowHigh = 46;
constexpr int kUnmatchedHigh = 66;
constexpr int kForDxcc = 100;

QString setting(const char* key) { return AppSettings::instance().value(QString::fromLatin1(key)).toString().trimmed(); }

QString myCall()
{
    const QString call = setting("User/Callsign");
    return call.isEmpty() ? setting("StationCallsign") : call;
}

QString cardsInWords(qsizetype count)
{
    return count == 1 ? ConfirmationsPanel::tr("1 card") : ConfirmationsPanel::tr("%1 cards").arg(QLocale().toString(count));
}

} // namespace

class ConfirmationsPanel::Rows final : public QAbstractTableModel {
public:
    using QAbstractTableModel::QAbstractTableModel;
    void set(const QVector<CardToAsk>& cards)
    {
        beginResetModel();
        m_cards = cards;
        endResetModel();
    }
    const CardToAsk& at(int row) const { return m_cards.at(row); }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : int(m_cards.size()); }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 2; }
    QVariant data(const QModelIndex& index, int role) const override
    {
        // For a screen reader. RowPainter draws the same.
        if (role != Qt::AccessibleTextRole || index.column() != 0) { return {}; }
        const CardToAsk& card = at(index.row());
        return QStringLiteral("%1, %2, %3").arg(nameOf(card), callOf(card), detailsOf(card));
    }
    static QString nameOf(const CardToAsk& card)
    {
        return card.what == CardToAsk::For::Zone ? ConfirmationsPanel::tr("Zone %1").arg(card.name) : card.name;
    }
    static QString callOf(const CardToAsk& card) { return card.contact.entry.call.trimmed().toUpper().simplified(); }
    static QString detailsOf(const CardToAsk& card)
    {
        const LogEntry& entry = card.contact.entry;
        QStringList words{entry.timeOn.toUTC().toString(QStringLiteral("yyyy-MM-dd")),
                          ContactFields::normalized(QStringLiteral("BAND"), entry.band),
                          ContactFields::modeName(entry.mode, entry.submode).simplified()};
        words.removeAll(QString());
        const QString out = words.join(u' ');
        return card.contacts < 2 ? out : ConfirmationsPanel::tr("%1 and %2 more").arg(out, QLocale().toString(card.contacts - 1));
    }

private:
    QVector<CardToAsk> m_cards;
};

// The country and callsign over when it was.
class ConfirmationsPanel::RowPainter final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyleOptionViewItem box(option);
        initStyleOption(&box, index);
        box.widget->style()->drawControl(QStyle::CE_ItemViewItem, &box, p, box.widget);
        p->save();
        p->setPen(colour(Style::kOverlayBorder, "border"));
        p->drawLine(option.rect.bottomLeft(), option.rect.bottomRight());
        p->restore();
        if (index.column() != 0) { return; } // The button is there.
        const auto* rows = static_cast<const Rows*>(index.model());
        const CardToAsk& card = rows->at(index.row());
        const QRect inside = option.rect.adjusted(8, 5, -4, -5);
        const QRect upper(inside.left(), inside.top(), inside.width(), inside.height() / 2);
        const QRect lower(inside.left(), upper.bottom() + 1, inside.width(), inside.height() / 2);
        p->save();
        QFont bold = option.font;
        bold.setPixelSize(13);
        bold.setWeight(QFont::DemiBold);
        const QFontMetrics metrics(bold);
        const QString call = Rows::callOf(card);
        QFont plain = option.font;
        plain.setPixelSize(13);
        // The callsign whole, and the country in what is left. Rounded up: where
        // letters have a part of a pixel, as on Linux and a Mac, the nearest
        // whole number can be too narrow, and the end became three dots.
        const int forCall = std::min(int(std::ceil(QFontMetricsF(plain).horizontalAdvance(call))), upper.width());
        QRect named = upper.adjusted(0, 0, -forCall - 6, 0);
        if (card.what == CardToAsk::For::Country) { named = CountryFlags::drawBeside(p, named, card.name, metrics); }
        const QString name = metrics.elidedText(Rows::nameOf(card), Qt::ElideRight, named.width());
        p->setFont(bold);
        p->setPen(colour(Style::kTextPrimary, "text"));
        p->drawText(named, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, name);
        p->setFont(plain);
        p->setPen(QColor(QLatin1String(kCallColour)));
        p->drawText(upper.adjusted(named.left() - upper.left() + metrics.horizontalAdvance(name) + 6, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                    QFontMetrics(plain).elidedText(call, Qt::ElideRight, forCall));
        plain.setPixelSize(12);
        p->setFont(plain);
        p->setPen(colour(Style::kTextSecondary, "text-secondary"));
        p->drawText(lower, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
                    QFontMetrics(plain).elidedText(Rows::detailsOf(card), Qt::ElideRight, lower.width()));
        p->restore();
    }
};

class ConfirmationsPanel::UnmatchedRows final : public QAbstractTableModel {
public:
    using QAbstractTableModel::QAbstractTableModel;
    void set(const QVector<Unmatched>& rows)
    {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    }
    const Unmatched& at(int row) const { return m_rows.at(row); }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : int(m_rows.size()); }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 2; }
    QVariant data(const QModelIndex& index, int role) const override
    {
        // For a screen reader. The painter draws the same.
        if (role != Qt::AccessibleTextRole || index.column() != 0) { return {}; }
        const Unmatched& one = at(index.row());
        return QStringLiteral("%1, %2, %3, %4").arg(one.call, one.from, one.details, whyOf(one));
    }
    static QString whyOf(const Unmatched& one)
    {
        if (one.several) { return ConfirmationsPanel::tr("Fits more than one contact"); }
        return one.withStation == 0 ? ConfirmationsPanel::tr("Callsign not in your log")
            : one.withStation == 1  ? ConfirmationsPanel::tr("1 other contact in your log")
                                    : ConfirmationsPanel::tr("%1 other contacts in your log").arg(QLocale().toString(one.withStation));
    }

    // The callsign and who confirmed it, when it was, and why it is here.
    class Painter final : public QStyledItemDelegate {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;
        void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
        {
            QStyleOptionViewItem box(option);
            initStyleOption(&box, index);
            box.widget->style()->drawControl(QStyle::CE_ItemViewItem, &box, p, box.widget);
            p->save();
            p->setPen(colour(Style::kOverlayBorder, "border"));
            p->drawLine(option.rect.bottomLeft(), option.rect.bottomRight());
            if (index.column() == 0) {
                const Unmatched& one = static_cast<const UnmatchedRows*>(index.model())->at(index.row());
                const QRect inside = option.rect.adjusted(8, 5, -4, -5);
                const int high = inside.height() / 3;
                const auto line = [&](int which, int left, const QFont& font, const QColor& ink, const QString& words) {
                    const QRect room(inside.left() + left, inside.top() + which * high, inside.width() - left, high);
                    const QString shown = QFontMetrics(font).elidedText(words, Qt::ElideRight, room.width());
                    p->setFont(font);
                    p->setPen(ink);
                    p->drawText(room, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, shown);
                    return QFontMetrics(font).horizontalAdvance(shown);
                };
                QFont large = option.font;
                large.setPixelSize(13);
                large.setWeight(QFont::DemiBold);
                QFont small = option.font;
                small.setPixelSize(12);
                const int call = line(0, 0, large, QColor(QLatin1String(kCallColour)), one.call);
                line(0, call + 8, small, colour(Style::kTextPrimary, "text"), one.from);
                line(1, 0, small, colour(Style::kTextSecondary, "text-secondary"), one.details);
                line(2, 0, small, colour(Style::kTextSecondary, "text-secondary"), whyOf(one));
            }
            p->restore();
        }
    };

private:
    QVector<Unmatched> m_rows;
};

// The card as large as there is room for.
class ConfirmationsPanel::Preview final : public QWidget {
public:
    explicit Preview(QWidget* parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("cardPreview"));
        setMinimumHeight(60);
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }
    void show(const QImage& picture)
    {
        m_picture = picture;
        m_scaled = {};
        update();
    }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override { return width * CardPicture::kSize.height() / CardPicture::kSize.width(); }
    QSize sizeHint() const override { return {330, heightForWidth(330)}; }

protected:
    void paintEvent(QPaintEvent*) override
    {
        if (m_picture.isNull()) { return; }
        const QSize shown = CardPicture::kSize.scaled(size(), Qt::KeepAspectRatio);
        const double ratio = devicePixelRatioF();
        const QSize dots = (QSizeF(shown) * ratio).toSize();
        if (m_scaled.size() != dots) { m_scaled = m_picture.scaled(dots, Qt::IgnoreAspectRatio, Qt::SmoothTransformation); }
        QPainter(this).drawImage(QRect(QPoint((width() - shown.width()) / 2, 0), shown), m_scaled);
    }

private:
    QImage m_picture, m_scaled;
};

ConfirmationsPanel::ConfirmationsPanel(LogbookAccess* logbook, QWidget* parent)
    : LogbookPanel(parent), m_logbook(logbook), m_changer(new LogChanger(logbook, this))
{
    setObjectName(QStringLiteral("confirmationsPanel"));
    auto* down = new QVBoxLayout(this);
    down->setContentsMargins(0, 0, 0, 0);
    down->setSpacing(0);
    auto* tabs = new QWidget(this);
    auto* top = new FlowLayout(tabs, 5);
    auto* pages = new QButtonGroup(this);
    const auto tab = [&](const char* name, const QString& words, int page) {
        QPushButton* const out = makeButton(QString::fromLatin1(name), words, this);
        out->setCheckable(true);
        pages->addButton(out, page);
        top->addWidget(out);
        return out;
    };
    m_askTab = tab("confirmationsAsk", tr("Who to ask"), 0);
    m_cardTab = tab("confirmationsCard", tr("My QSL card"), 1);
    m_unmatchedTab = tab("confirmationsUnmatched", tr("Not in your log"), 2);
    m_askTab->setChecked(true);
    top->setRightFrom(3);
    m_askAll = makeButton(QStringLiteral("confirmationsAskAll"), tr("Ask all"), this);
    m_askAll->setToolTip(tr("Marks these cards as requested in the log. Nothing is sent."));
    connect(m_askAll, &QPushButton::clicked, this, [this] { ask(m_cards); });
    top->addWidget(m_askAll);
    auto* above = new QVBoxLayout;
    above->setContentsMargins(8, 8, 8, 6);
    above->addWidget(tabs);
    down->addLayout(above);

    m_pages = new QStackedWidget(this);
    m_pages->addWidget(makeAskPage());
    m_pages->addWidget(makeCardPage());
    m_pages->addWidget(makeUnmatchedPage());
    down->addWidget(m_pages, 1);
    connect(pages, &QButtonGroup::idClicked, this, &ConfirmationsPanel::showPage);
    m_message = new UndoBar(QStringLiteral("confirmationsMessage"), this);
    down->addWidget(m_message);

    m_timer.setInterval(kSettleMs);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &ConfirmationsPanel::read);
    if (logbook) {
        const auto later = [this] {
            m_stale = true;
            if (isVisible() && !m_timer.isActive()) { m_timer.start(); }
        };
        connect(logbook, &LogbookAccess::changed, this, later);
        connect(logbook, &LogbookAccess::stateChanged, this, later);
    }
    showCards();
    showPicture();
    showUnmatched();
}

ConfirmationsPanel::~ConfirmationsPanel() = default;

QString ConfirmationsPanel::title() const { return LogbookLayouts::panelTitle(id()); }

QWidget* ConfirmationsPanel::makeAskPage()
{
    auto* page = new QWidget(m_pages);
    auto* down = new QVBoxLayout(page);
    down->setContentsMargins(0, 0, 0, 0);
    down->setSpacing(4);
    auto* across = new QHBoxLayout;
    across->setContentsMargins(8, 0, 8, 0);
    m_words = makeLabel(QStringLiteral("confirmationsWords"), 12, Style::kTextSecondary, page);
    m_words->setWordWrap(true);
    across->addWidget(m_words, 1);
    m_copy = makeButton(QStringLiteral("confirmationsCopy"), tr("Copy addresses"), page);
    connect(m_copy, &QPushButton::clicked, this, &ConfirmationsPanel::copyAddresses);
    across->addWidget(m_copy, 0, Qt::AlignTop);
    down->addLayout(across);

    m_rows = new Rows(this);
    m_table = new PanelTable(QStringLiteral("confirmationsTable"), kRowHigh, page);
    m_table->setAccessibleName(tr("Who to ask"));
    m_table->horizontalHeader()->hide();
    m_table->setModel(m_rows);
    m_table->setItemDelegate(new RowPainter(m_table));
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->resizeSection(1, 84);
    m_table->setRowWidgets([this](int row, QWidget* parent) {
        const CardToAsk card = m_rows->at(row);
        auto* box = new QWidget(parent);
        auto* line = new QHBoxLayout(box);
        line->setContentsMargins(4, 4, 8, 4);
        QPushButton* const button = makeButton(QStringLiteral("confirmationsAskOne"), card.asked ? tr("Asked") : tr("Ask"), box);
        button->setAccessibleName(QStringLiteral("%1, %2").arg(button->text(), Rows::callOf(card)));
        button->setToolTip(card.asked ? tr("This card is marked as requested in the log.")
                                      : tr("Marks the card as requested in the log. Nothing is sent."));
        button->setEnabled(!card.asked && !m_changer->isBusy());
        connect(button, &QPushButton::clicked, this, [this, card] { ask({card}); }, Qt::QueuedConnection);
        line->addWidget(button);
        return box;
    });
    // The contact itself, in the other panels.
    connect(m_table, &QTableView::clicked, this,
            [this](const QModelIndex& index) { emit contactsChosen({m_rows->at(index.row()).contact.uid}); });
    down->addWidget(m_table, 1);
    return page;
}

QWidget* ConfirmationsPanel::makeCardPage()
{
    auto* page = new QWidget(m_pages);
    auto* down = new QVBoxLayout(page);
    down->setContentsMargins(8, 2, 8, 6);
    down->setSpacing(6);
    m_preview = new Preview(page);
    down->addWidget(m_preview);
    auto* buttons = new QWidget(page);
    auto* line = new QHBoxLayout(buttons);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(5);
    auto* designs = new QButtonGroup(this);
    using Design = CardPicture::Design;
    const auto design = [&](const char* name, const QString& words, Design which) {
        QPushButton* const button = makeButton(QString::fromLatin1(name), words, buttons);
        button->setCheckable(true);
        button->setChecked(which == m_design);
        designs->addButton(button);
        connect(button, &QPushButton::clicked, this, [this, which] {
            m_design = which;
            showPicture();
        });
        line->addWidget(button);
    };
    design("cardNightSky", tr("Night sky"), Design::NightSky);
    design("cardBeamMap", tr("Beam map"), Design::BeamMap);
    design("cardPlain", tr("Plain"), Design::Plain);
    line->addStretch(1);
    m_save = makeButton(QStringLiteral("cardSave"), tr("Save…"), buttons);
    m_save->setAccessibleName(tr("Save the picture of the card"));
    connect(m_save, &QPushButton::clicked, this, &ConfirmationsPanel::savePicture);
    line->addWidget(m_save);
    down->addWidget(buttons);
    m_cardWords = makeLabel(QStringLiteral("cardWords"), 12, Style::kTextSecondary, page);
    m_cardWords->setWordWrap(true);
    down->addWidget(m_cardWords);
    down->addStretch(1);
    return page;
}

QWidget* ConfirmationsPanel::makeUnmatchedPage()
{
    auto* page = new QWidget(m_pages);
    auto* down = new QVBoxLayout(page);
    down->setContentsMargins(0, 0, 0, 0);
    down->setSpacing(4);
    auto* across = new QHBoxLayout;
    across->setContentsMargins(8, 0, 8, 0);
    m_unmatchedWords = makeLabel(QStringLiteral("unmatchedWords"), 12, Style::kTextSecondary, page);
    m_unmatchedWords->setWordWrap(true);
    across->addWidget(m_unmatchedWords);
    down->addLayout(across);

    m_unmatchedRows = new UnmatchedRows(this);
    m_unmatchedTable = new PanelTable(QStringLiteral("unmatchedTable"), kUnmatchedHigh, page);
    m_unmatchedTable->setAccessibleName(tr("Not in your log"));
    m_unmatchedTable->horizontalHeader()->hide();
    m_unmatchedTable->setModel(m_unmatchedRows);
    m_unmatchedTable->setItemDelegate(new UnmatchedRows::Painter(m_unmatchedTable));
    m_unmatchedTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_unmatchedTable->horizontalHeader()->resizeSection(1, 128);
    m_unmatchedTable->setRowWidgets([this](int row, QWidget* parent) {
        const Unmatched one = m_unmatchedRows->at(row);
        auto* box = new QWidget(parent);
        auto* lines = new QVBoxLayout(box);
        lines->setContentsMargins(4, 4, 8, 5);
        lines->setSpacing(4);
        QPushButton* const show = makeButton(QStringLiteral("unmatchedShow"), tr("Show in the log"), box);
        show->setAccessibleName(QStringLiteral("%1, %2").arg(show->text(), one.call));
        show->setEnabled(one.withStation > 0);
        show->setToolTip(show->isEnabled() ? tr("Shows every contact with %1, whenever it was").arg(one.call)
                                           : tr("There is no contact with %1 in your log").arg(one.call));
        connect(show, &QPushButton::clicked, this, [this, call = one.call] {
            LogFilter filter;
            filter.text = call;
            emit contactsWanted(filter);
        }, Qt::QueuedConnection);
        lines->addWidget(show);
        QPushButton* const hide = makeButton(QStringLiteral("unmatchedHide"), tr("Not mine"), box);
        hide->setAccessibleName(QStringLiteral("%1, %2").arg(hide->text(), one.call));
        hide->setToolTip(tr("Takes this off the list. Your log does not change."));
        connect(hide, &QPushButton::clicked, this, [this, one] { hideUnmatched(one, true); }, Qt::QueuedConnection);
        lines->addWidget(hide);
        return box;
    });
    down->addWidget(m_unmatchedTable, 1);
    return page;
}

void ConfirmationsPanel::readUnmatched()
{
    if (!m_logbook) { return; }
    m_logbook->ask({{"type", "confirmations"}, {"action", "list"}},
                   [self = QPointer<ConfirmationsPanel>(this), asked = ++m_unmatchedAsked](const QJsonObject& reply) {
        if (!self || asked != self->m_unmatchedAsked) { return; }
        self->m_unmatchedProblem = reply.value("ok").toBool() ? QString() : reply.value("reason").toString();
        if (self->m_unmatchedProblem.isEmpty()) {
            self->m_unmatchedKnown = true;
            self->m_unmatchedTotal = reply.value("total").toInt();
            self->m_unmatched.clear();
            for (const QJsonValue& value : reply.value("confirmations").toArray()) {
                const QDateTime at = QDateTime::fromString(value["at"].toString(), Qt::ISODate);
                QStringList details{at.isValid() ? at.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")) : tr("No date"),
                                    value["band"].toString(), value["mode"].toString()};
                details.removeAll(QString());
                self->m_unmatched.append({value["id"].toInteger(), serviceName(value["service"].toString()),
                                          value["call"].toString(), details.join(u' '), value["several"].toBool(),
                                          value["withStation"].toInt()});
            }
        }
        self->showUnmatched();
    });
}

void ConfirmationsPanel::showUnmatched()
{
    QString words;
    if (!m_unmatched.isEmpty()) {
        words = m_unmatchedTotal == 1 ? tr("1 confirmation fits no contact in your log, or more than one.")
                                      : tr("%1 confirmations fit no contact in your log, or more than one.")
                                            .arg(QLocale().toString(m_unmatchedTotal));
        words += u' ' + tr("Your log was not changed for them.");
        if (m_unmatchedTotal > m_unmatched.size()) {
            words += u' ' + tr("These are the latest %1.").arg(QLocale().toString(m_unmatched.size()));
        }
    }
    setWords(m_unmatchedWords, words);
    m_unmatchedWords->setVisible(!words.isEmpty());
    m_unmatchedTable->setWords(!m_unmatchedProblem.isEmpty() ? m_unmatchedProblem
                               : !m_unmatchedKnown           ? tr("Reading the log…")
                                   : tr("Nothing is waiting here. A confirmation from LoTW, eQSL or QRZ that fits no contact in your log is listed here."));
    const int at = m_unmatchedTable->verticalScrollBar()->value();
    m_unmatchedRows->set(m_unmatched);
    m_unmatchedTable->verticalScrollBar()->setValue(at);
}

void ConfirmationsPanel::hideUnmatched(const Unmatched& one, bool hidden)
{
    if (!m_logbook) { return; }
    m_logbook->ask({{"type", "confirmations"}, {"action", "hide"}, {"id", one.id}, {"hidden", hidden}},
                   [self = QPointer<ConfirmationsPanel>(this), one, hidden](const QJsonObject& reply) {
        if (!self) { return; }
        if (!reply.value("ok").toBool()) {
            self->m_message->say(reply.value("reason").toString());
            return;
        }
        if (hidden) {
            self->m_message->say(tr("%1 is off the list.").arg(one.call), [self, one] {
                if (self) { self->hideUnmatched(one, false); }
            });
        } else {
            self->m_message->say(tr("Undone."));
        }
        self->readUnmatched();
    });
}

void ConfirmationsPanel::showPage(int page)
{
    m_pages->setCurrentIndex(page);
    m_askAll->setVisible(page == 0);
    if (page == 2) { readUnmatched(); }
}

void ConfirmationsPanel::showChosen(const QVector<QUuid>& contacts)
{
    const QUuid chosen = contacts.isEmpty() ? QUuid() : contacts.first();
    if (chosen == m_chosen) { return; }
    m_chosen = chosen;
    m_stale = true;
    if (isVisible() && !m_timer.isActive()) { m_timer.start(); }
}

void ConfirmationsPanel::read()
{
    m_timer.stop();
    if (!isVisible()) { return; }
    m_stale = false;
    if (m_pages->currentIndex() == 2) { readUnmatched(); }
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        m_problem = tr("There is no logbook in this window.");
        showCards();
        return;
    }
    struct Answer {
        QVector<CardToAsk> cards;
        int needed{0};
        std::optional<LogContact> contact;
        QString problem;
    };
    if (m_dropped) { *m_dropped = true; }
    m_dropped = std::make_shared<std::atomic<bool>>(false);
    // In parts, so that a contact can be logged between them.
    const auto found = std::make_shared<Answer>();
    log->inBatches(this, [found, chosen = m_chosen, dropped = m_dropped, part = 0](LogbookStore& store) mutable {
        if (*dropped) { return false; }
        Answer& out = *found;
        switch (part++) {
        case 0:
            out.cards = Confirmations::whoToAsk(store);
            break;
        case 1:
            out.needed = std::max(0, kForDxcc - awards(store, Award::Dxcc).confirmed);
            break;
        default:
            if (!chosen.isNull()) { out.contact = store.contact(chosen); }
            if (!out.contact) {
                const QVector<LogContact> latest = store.page({}, {}, 0, 1).rows;
                if (!latest.isEmpty()) { out.contact = latest.first(); }
            }
            return false;
        }
        out.problem = store.error();
        return out.problem.isEmpty();
    }, [this, found, asked = ++m_asked] {
        if (asked != m_asked) { return; }
        const Answer& answer = *found;
        m_problem = answer.problem;
        if (m_problem.isEmpty()) {
            m_known = true;
            m_cards = answer.cards;
            m_needed = answer.needed;
            m_contact = answer.contact;
        }
        showCards();
        showPicture();
    });
}

void ConfirmationsPanel::showCards()
{
    int countries = 0;
    int states = 0;
    int zones = 0;
    qsizetype open = 0;
    for (const CardToAsk& card : std::as_const(m_cards)) {
        ++(card.what == CardToAsk::For::Country ? countries : card.what == CardToAsk::For::State ? states : zones);
        open += card.asked ? 0 : 1;
    }
    const bool busy = m_changer->isBusy();
    m_askAll->setText(open > 0 ? tr("Ask all %1").arg(QLocale().toString(open)) : tr("Ask all"));
    m_askAll->setEnabled(open > 0 && !busy);
    m_copy->setEnabled(open < m_cards.size());
    m_copy->setToolTip(m_copy->isEnabled() ? tr("Copies the names and addresses of those you have asked, for labels or mail")
                                           : tr("Ask for a card first"));
    QString words;
    if (!m_cards.isEmpty()) {
        QStringList parts;
        const auto part = [&parts](int count, const QString& many) {
            if (count > 0) { parts << many.arg(count); }
        };
        // Cards, not what is unconfirmed: one card for a country can bring a
        // state and a zone too, so the Awards panel counts more of those.
        part(countries, tr("%1 for a country"));
        part(states, tr("%1 for a state"));
        part(zones, tr("%1 for a zone"));
        QString list = parts.takeLast();
        if (!parts.isEmpty()) { list = tr("%1 and %2").arg(parts.join(QStringLiteral(", ")), list); }
        words = m_cards.size() == 1 ? tr("1 card would count: %1.").arg(list)
                                    : tr("%1 cards would count: %2.").arg(QString::number(m_cards.size()), list);
        if (m_needed > 0) {
            words += u' ' + (m_needed == 1 ? tr("You need 1 more country for DXCC.") : tr("You need %1 more countries for DXCC.").arg(m_needed));
        }
        if (open == 0) {
            words += u' ' + tr("You have asked for every card.");
        } else if (open == m_cards.size()) {
            words += u' ' + tr("Once you have asked, you can copy the addresses.");
        }
    }
    setWords(m_words, words);
    m_table->setWords(!m_problem.isEmpty() ? m_problem : !m_known ? tr("Reading the log…")
                                                                  : tr("Every country, state and zone in your log is confirmed."));
    const int at = m_table->verticalScrollBar()->value();
    m_rows->set(m_cards);
    m_table->verticalScrollBar()->setValue(at);
}

void ConfirmationsPanel::showPicture()
{
    const CardPicture::Facts facts = CardPicture::factsOf(m_contact.value_or(LogContact()), myCall(), setting("User/GridSquare"));
    m_picture = m_contact ? CardPicture::draw(m_design, facts) : QImage();
    m_preview->show(m_picture);
    m_preview->setAccessibleName(m_contact ? tr("Card from %1 to %2").arg(facts.myCall, facts.call) : tr("No card"));
    const bool complete = m_contact && !facts.myCall.isEmpty();
    m_save->setEnabled(complete);
    setWords(m_cardWords, !m_contact ? tr("There is no contact in the log to make a card for.")
                 : !complete         ? tr("Enter your callsign in Settings to save a card.")
                 : m_chosen.isNull() ? tr("This is your latest contact. Choose another in the log to fill in the card.")
                                     : tr("The card fills in from the contact you choose in the log."));
}

void ConfirmationsPanel::ask(const QVector<CardToAsk>& cards)
{
    if (m_changer->isBusy()) { return; }
    LogChanger::Job job;
    QString call;
    for (const CardToAsk& card : cards) {
        if (card.asked) { continue; }
        job.changes.append(Confirmations::asking(card.contact));
        call = Rows::callOf(card);
    }
    if (job.changes.isEmpty()) { return; }
    job.title = job.changes.size() == 1 ? tr("Asked %1 for a card").arg(call) : tr("Asked for %1").arg(cardsInWords(job.changes.size()));
    job.said = [call](const LogChanger::Outcome& outcome) {
        return outcome.done == 0 ? outcome.problem
            : outcome.done == 1 && outcome.asked == 1
                ? tr("%1 is marked as asked. Nothing was sent. Copy addresses has the address.").arg(call)
                : tr("%1 marked as asked. Nothing was sent. Copy addresses has their addresses. %2")
                      .arg(cardsInWords(outcome.done), outcome.problem).trimmed();
    };
    m_changer->run(job, [this](const LogChanger::Outcome& outcome) {
        const auto undo = [this, group = outcome.group] {
            if (!m_logbook) { return; }
            m_logbook->undo(group, [self = QPointer<ConfirmationsPanel>(this)](const ApplyResult& result) {
                using Status = ApplyResult::Status;
                if (!self) { return; }
                self->m_message->say(result.status == Status::Applied || result.status == Status::AlreadyApplied ? tr("Undone.") : result.reason);
            });
        };
        m_message->say(outcome.words, outcome.group.isNull() ? std::function<void()>() : std::function<void()>(undo));
        showCards();
    });
    showCards();
}

void ConfirmationsPanel::copyAddresses()
{
    QStringList out;
    int without = 0;
    for (const CardToAsk& card : std::as_const(m_cards)) {
        if (!card.asked) { continue; }
        out << Confirmations::address(card.contact);
        without += Confirmations::hasAddress(card.contact) ? 0 : 1;
    }
    if (out.isEmpty()) { return; }
    QApplication::clipboard()->setText(out.join(QStringLiteral("\n\n")) + u'\n');
    const QString copied = out.size() == 1 ? tr("Copied 1 address.") : tr("Copied %1 addresses.").arg(QLocale().toString(out.size()));
    m_message->say(without == 0 ? copied : copied + u' ' + (without == 1 ? tr("1 has no street address in the log.")
                                                                         : tr("%1 have no street address in the log.").arg(QLocale().toString(without))));
}

void ConfirmationsPanel::savePicture()
{
    if (!m_contact || m_picture.isNull()) { return; }
    const QImage picture = m_picture; // What is on screen now, whatever is chosen meanwhile.
    QString name = QStringLiteral("QSL %1 %2.png").arg(Rows::callOf({{}, {}, *m_contact, 0, false}),
                                                       m_contact->entry.timeOn.toUTC().toString(QStringLiteral("yyyy-MM-dd")));
    for (QChar& c : name) {
        if (!c.isLetterOrNumber() && c != u' ' && c != u'.' && c != u'-') { c = u'-'; }
    }
    const QString path = QFileDialog::getSaveFileName(this, tr("Save the picture of the card"), name, tr("PNG pictures (*.png)"));
    if (path.isEmpty()) { return; }
    QString problem;
    m_message->say(CardPicture::save(picture, path, &problem) ? tr("The picture is saved.")
                                                              : tr("The picture could not be saved: %1").arg(problem));
}

void ConfirmationsPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    if (m_stale) { read(); }
}

} // namespace NereusSDR
