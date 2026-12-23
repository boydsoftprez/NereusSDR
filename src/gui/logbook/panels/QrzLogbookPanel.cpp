// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original QRZ logbook panel of the station logbook.
#include "QrzLogbookPanel.h"

#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/PanelTable.h"
#include "models/logbook/LogbookAccess.h"

#include <QAbstractTableModel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTextLayout>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kSettleMs = 250;
constexpr int kWatchMs = 1000; // While the Core reads the logbook at QRZ.
constexpr int kHeadingHigh = 30;
constexpr int kRowHigh = 44;
constexpr qint64 kMostShown = 960; // Of one kind.
constexpr int kTick = 14;

QString countOf(qint64 count) { return QLocale().toString(count); }

QString detailsIn(const QJsonObject& row)
{
    const QDateTime at = QDateTime::fromString(row.value("at").toString(), Qt::ISODate);
    const double mhz = row.value("mhz").toDouble();
    QStringList words{at.isValid() ? at.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")) : QrzLogbookPanel::tr("No date"),
                      mhz > 0 ? QString::number(mhz, 'f', 3) : row.value("band").toString(), row.value("mode").toString()};
    words.removeAll(QString());
    return words.join(u' ');
}

QString fieldInWords(const QString& name)
{
    return name == u"NAME"         ? QrzLogbookPanel::tr("Name")
        : name == u"RST_SENT"      ? QrzLogbookPanel::tr("Report sent")
        : name == u"RST_RCVD"      ? QrzLogbookPanel::tr("Report received")
        : name == u"QTH"           ? QrzLogbookPanel::tr("Town")
        : name == u"STATE"         ? QrzLogbookPanel::tr("State")
        : name == u"GRIDSQUARE"    ? QrzLogbookPanel::tr("Grid")
                                   : name;
}

// What the two buttons of a difference say, in full. Side by side where both
// fit, and otherwise one above the other, in as many lines as it takes.
struct Sides {
    QString keep, use;
    bool stacked{false};
};
constexpr int kButtonEdges = 28; // Its border and padding.
constexpr int kSidesAcross = 12; // Around the two, as wide as high.
constexpr int kBetweenSides = 4;

QString inLines(const QString& words, const QFont& font, int room)
{
    QTextLayout layout(words, font);
    QTextOption wrap;
    wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(wrap);
    QStringList lines;
    layout.beginLayout();
    for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine()) {
        line.setLineWidth(std::max(room, 1));
        lines << words.mid(line.textStart(), line.textLength()).trimmed();
    }
    layout.endLayout();
    return lines.join(u'\n');
}

Sides sidesOf(const QString& here, const QString& there, const QFont& font, int width)
{
    Sides out{QrzLogbookPanel::tr("Keep %1").arg(here.simplified()), QrzLogbookPanel::tr("Use %1").arg(there.simplified())};
    const QFontMetrics metrics(font);
    const int widest = std::max(metrics.horizontalAdvance(out.keep), metrics.horizontalAdvance(out.use));
    out.stacked = widest > (width - kSidesAcross) / 2 - kButtonEdges;
    if (out.stacked) {
        const int room = width - kSidesAcross - kButtonEdges;
        out.keep = inLines(out.keep, font, room);
        out.use = inLines(out.use, font, room);
    }
    return out;
}

} // namespace

class QrzLogbookPanel::Rows final : public QAbstractTableModel {
public:
    explicit Rows(QrzLogbookPanel* panel) : QAbstractTableModel(panel), m_panel(panel) {}
    void set(const QVector<Row>& rows)
    {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    }
    void renew()
    {
        if (!m_rows.isEmpty()) { emit dataChanged(index(0, 0), index(int(m_rows.size()) - 1, 1), {Qt::CheckStateRole}); }
    }
    const Row& at(int row) const { return m_rows.at(row); }
    static bool canTick(const Row& row)
    {
        return row.kind == Row::Kind::There || row.kind == Row::Kind::Confirmations
            || (row.kind == Row::Kind::Heading && row.of == Row::Kind::There);
    }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : int(m_rows.size()); }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 2; }
    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        const Qt::ItemFlags out = QAbstractTableModel::flags(index);
        return index.column() == 0 && canTick(at(index.row())) ? out | Qt::ItemIsUserCheckable : out;
    }
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (index.column() != 0) { return {}; }
        const Row& row = at(index.row());
        if (role == Qt::CheckStateRole && canTick(row)) { return m_panel->isTicked(row) ? Qt::Checked : Qt::Unchecked; }
        // For a screen reader. The painter draws the same.
        if (role == Qt::AccessibleTextRole) {
            QStringList words{row.call, row.details, row.more};
            words.removeAll(QString());
            return words.join(QStringLiteral(", "));
        }
        return {};
    }
    bool setData(const QModelIndex& index, const QVariant& value, int role) override
    {
        if (role != Qt::CheckStateRole || !canTick(at(index.row()))) { return false; }
        m_panel->tick(at(index.row()), value.toInt() == Qt::Checked);
        return true;
    }

private:
    QrzLogbookPanel* const m_panel;
    QVector<Row> m_rows;
};

// A box to tick where there is something to choose, and two lines of words.
class QrzLogbookPanel::Painter final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const Row& row = static_cast<const Rows*>(index.model())->at(index.row());
        const bool heading = row.kind == Row::Kind::Heading;
        p->save();
        p->fillRect(option.rect, heading ? colour(Style::kButtonBg, "button") : option.state.testFlag(QStyle::State_Selected)
                                             ? colour(Style::kButtonAltHover, "button-alt-hover") : QColor(Qt::transparent));
        p->setPen(colour(Style::kOverlayBorder, "border"));
        p->drawLine(option.rect.bottomLeft(), option.rect.bottomRight());
        if (index.column() != 0) {
            p->restore();
            return;
        }
        QRect inside = option.rect.adjusted(8, 4, -6, -4);
        if (!heading && inside.height() > kRowHigh - 8) { // Its two lines stay together.
            inside.setHeight(kRowHigh - 8);
            inside.moveCenter(QPoint(inside.center().x(), option.rect.center().y()));
        }
        if (Rows::canTick(row)) {
            drawTick(p, QRect(inside.left(), option.rect.center().y() - kTick / 2 + 1, kTick, kTick),
                     index.data(Qt::CheckStateRole).toInt() == Qt::Checked);
            inside.setLeft(inside.left() + kTick + 8);
        }
        const auto line = [&](const QRect& room, int px, bool bold, const QColor& ink, const QString& words) {
            QFont font = option.font;
            font.setPixelSize(px);
            font.setWeight(bold ? QFont::DemiBold : QFont::Normal);
            const QString shown = QFontMetrics(font).elidedText(words, Qt::ElideRight, room.width());
            p->setFont(font);
            p->setPen(ink);
            p->drawText(room, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, shown);
            return QFontMetrics(font).horizontalAdvance(shown);
        };
        const QColor strong = colour(Style::kTextPrimary, "text");
        const QColor quiet = colour(Style::kTextSecondary, "text-secondary");
        if (heading) {
            const int used = line(inside, 12, true, strong, row.call);
            line(inside.adjusted(used + 8, 0, 0, 0), 12, false, quiet, row.details);
        } else {
            QRect upper = inside;
            upper.setHeight(inside.height() / 2);
            QRect lower = inside;
            lower.setTop(upper.bottom() + 1);
            const bool aCall = row.kind != Row::Kind::Confirmations;
            const int used = line(upper, 13, true, aCall ? QColor(QLatin1String(kCallColour)) : strong, row.call);
            line(upper.adjusted(used + 8, 0, 0, 0), 12, false, strong, row.more);
            line(lower, 12, false, quiet, row.details);
        }
        p->restore();
    }

    // The whole line but its buttons ticks the box, and so does the space bar.
    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem&, const QModelIndex& index) override
    {
        if (index.column() != 0 || !model->flags(index).testFlag(Qt::ItemIsUserCheckable)) { return false; }
        const bool clicked = event->type() == QEvent::MouseButtonRelease
            && static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton;
        const bool pressed = event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Space;
        if (!clicked && !pressed) { return event->type() == QEvent::MouseButtonDblClick; }
        return model->setData(index, index.data(Qt::CheckStateRole).toInt() == Qt::Checked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
    }

private:
    static void drawTick(QPainter* p, const QRect& box, bool on)
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(on ? colour(Style::kBlueBorder, "accent") : colour(Style::kTextInactive, "text-inactive"));
        p->setBrush(on ? colour(Style::kBlueBg, "accent") : QColor(Qt::transparent));
        p->drawRoundedRect(QRectF(box).adjusted(0.5, 0.5, -0.5, -0.5), 2, 2);
        if (on) {
            p->setPen(QPen(QColor(QLatin1String(Style::kBlueText)), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            const QPointF at = box.topLeft();
            p->drawPolyline(QPolygonF{at + QPointF(3.5, 7.2), at + QPointF(6, 9.8), at + QPointF(10.5, 4.4)});
        }
        p->restore();
    }
};

QrzLogbookPanel::QrzLogbookPanel(LogbookAccess* logbook, QWidget* parent) : LogbookPanel(parent), m_logbook(logbook)
{
    setObjectName(QStringLiteral("qrzLogbookPanel"));
    auto* down = new QVBoxLayout(this);
    down->setContentsMargins(0, 0, 0, 0);
    down->setSpacing(0);
    m_above = new QWidget(this);
    auto* above = new QVBoxLayout(m_above);
    above->setContentsMargins(8, 8, 8, 8);
    above->setSpacing(6);
    m_words = makeLabel(QStringLiteral("qrzWords"), 12, Style::kTextPrimary, this);
    m_words->setWordWrap(true);
    above->addWidget(m_words);

    const auto button = [this](const char* name, const QString& words, QWidget* on, QLayout* in, auto press, bool main = false) {
        QPushButton* const out = makeButton(QString::fromLatin1(name), words, on, main);
        connect(out, &QPushButton::clicked, this, press);
        in->addWidget(out);
        return out;
    };
    m_buttons = new QWidget(this);
    auto* row = new FlowLayout(m_buttons, 5);
    m_get = button("qrzGet", tr("Get from QRZ"), m_buttons, row, [this] { act(QStringLiteral("compare")); }, true);
    m_accept = button("qrzAccept", tr("Yes, use this logbook"), m_buttons, row,
                      [this] { act(QStringLiteral("set"), {{"acceptCallsign", true}}); });
    m_setup = button("qrzSetup", tr("Set up"), m_buttons, row, [this] { emit setupWanted(); });
    m_retry = button("qrzRetry", tr("Try again"), m_buttons, row, [this] { act(QStringLiteral("retry")); });
    above->addWidget(m_buttons);

    m_sending = makeLabel(QStringLiteral("qrzSending"), 12, Style::kTextSecondary, this);
    m_sending->setWordWrap(true);
    above->addWidget(m_sending);
    auto* choices = new QWidget(this);
    auto* line = new FlowLayout(choices, 5);
    m_send = button("qrzSend", {}, choices, line, [this] { send(!m_state.value("enabled").toBool()); });
    m_today = button("qrzFromToday", tr("Start from today"), choices, line,
                     [this] { act(QStringLiteral("set"), {{"enabled", true}, {"older", false}}); });
    m_all = button("qrzOlderToo", tr("Send the older ones too"), choices, line,
                   [this] { act(QStringLiteral("set"), {{"enabled", true}, {"older", true}}); });
    m_notYet = button("qrzNotYet", tr("Not now"), choices, line, [this] {
        m_older = -1;
        refresh();
    });
    above->addWidget(choices);
    down->addWidget(m_above);

    m_rows = new Rows(this);
    m_table = new PanelTable(QStringLiteral("qrzTable"), kHeadingHigh, this);
    m_table->setAccessibleName(tr("Compared with your log"));
    m_table->horizontalHeader()->hide();
    m_table->setModel(m_rows);
    m_table->setItemDelegate(new Painter(m_table));
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->setRowWidgets([this](int at, QWidget* parent) { return choice(m_rows->at(at), parent); });
    connect(m_table, &QTableView::clicked, this, [this](const QModelIndex& index) {
        const Row& chosen = m_rows->at(index.row());
        if (!chosen.uid.isNull()) { emit contactsChosen({chosen.uid}); }
    });
    down->addWidget(m_table, 1);

    m_below = new QWidget(this);
    auto* last = new QHBoxLayout(m_below);
    last->setContentsMargins(8, 6, 8, 6);
    m_bring = button("qrzBringIn", {}, m_below, last, [this] { bringIn(); }, true);
    m_notNow = button("qrzNotNow", tr("Not now"), m_below, last, [this] { act(QStringLiteral("stop")); });
    m_picked = makeLabel(QStringLiteral("qrzPicked"), 12, Style::kTextSecondary, m_below);
    last->addWidget(m_picked, 1);
    down->addWidget(m_below);

    m_message = new UndoBar(QStringLiteral("qrzMessage"), this);
    m_sendOn = makeButton(QStringLiteral("qrzSendOn"), tr("Send these to my services"), this);
    m_sendOn->setToolTip(tr("Sends the contacts that came from QRZ to Wavelog"));
    connect(m_sendOn, &QPushButton::clicked, this, [this] {
        m_sendOn->setEnabled(false);
        m_added.clear();
        sendOn(0);
    });
    auto* onward = new QHBoxLayout;
    onward->setContentsMargins(8, 0, 8, 4);
    onward->addWidget(m_sendOn);
    onward->addStretch(1);
    m_sendOn->hide();
    down->addLayout(onward);
    down->addWidget(m_message);

    m_settle.setInterval(kSettleMs);
    m_settle.setSingleShot(true);
    connect(&m_settle, &QTimer::timeout, this, &QrzLogbookPanel::read);
    m_watch.setInterval(kWatchMs);
    m_watch.setSingleShot(true);
    connect(&m_watch, &QTimer::timeout, this, &QrzLogbookPanel::read);
    if (logbook) {
        const auto later = [this] {
            m_stale = true;
            if (isVisible() && !m_settle.isActive()) { m_settle.start(); }
        };
        connect(logbook, &LogbookAccess::changed, this, later);
        connect(logbook, &LogbookAccess::documentChanged, this, later);
        connect(logbook, &LogbookAccess::stateChanged, this, later);
    }
    refresh();
}

QrzLogbookPanel::~QrzLogbookPanel() = default;

QString QrzLogbookPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void QrzLogbookPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    if (m_stale || m_watch.isActive()) { read(); }
}

void QrzLogbookPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    const int wide = std::clamp(width() * 6 / 10, 190, 340);
    if (wide != m_table->horizontalHeader()->sectionSize(1)) {
        m_table->horizontalHeader()->resizeSection(1, wide);
        fitRows();
    }
    fitWords();
}

// The words and their buttons are never cut off. The list has what is left.
void QrzLogbookPanel::fitWords()
{
    m_above->layout()->activate();
    m_above->setFixedHeight(std::max(1, m_above->layout()->heightForWidth(width())));
}

// ---- what the Core says ----------------------------------------------------

void QrzLogbookPanel::ask(const QString& what, QJsonObject more, std::function<void(const QJsonObject&)> done)
{
    if (!m_logbook) { return; }
    more.insert("type", "service");
    more.insert("service", "qrzLogbook");
    more.insert("do", what);
    m_logbook->ask(more, [self = QPointer<QrzLogbookPanel>(this), done = std::move(done)](const QJsonObject& reply) {
        if (self) { done(reply); }
    });
}

void QrzLogbookPanel::read()
{
    m_settle.stop();
    m_watch.stop();
    if (!isVisible()) { return; }
    m_stale = false;
    if (!m_logbook || m_logbook->state() != LogbookAccess::State::Ready) {
        m_problem = m_logbook ? m_logbook->unavailableReason() : tr("There is no logbook in this window.");
        refresh();
        return;
    }
    ask(QStringLiteral("state"), {}, [this, asked = ++m_asked](const QJsonObject& reply) {
        if (asked != m_asked) { return; }
        m_problem = reply.value("ok").toBool() ? QString() : reply.value("reason").toString();
        if (m_problem.isEmpty()) {
            m_state = reply;
            if (m_older >= 0) { m_older = reply.value("enabled").toBool() || !reply.value("signedIn").toBool() ? -1 : reply.value("older").toInt(m_older); }
            readLists();
            sayResult();
        }
        refresh();
        const QString phase = m_state.value("compare").toObject().value("phase").toString();
        const bool busy = phase == u"reading" || phase == u"comparing" || m_state.value("bringIn").toObject().value("phase").toString() == u"running";
        if (isVisible() && (busy || !m_problem.isEmpty())) { m_watch.start(busy ? kWatchMs : 10 * kWatchMs); }
    });
}

void QrzLogbookPanel::readLists()
{
    const QJsonObject compare = m_state.value("compare").toObject();
    const QString now = compare.value("phase").toString() == u"done" ? compare.value("id").toString() : QString();
    if (now != m_compare) {
        m_compare = now;
        for (const char* name : {"onlyThere", "onlyHere", "different"}) { m_lists.remove(QString::fromLatin1(name)); }
        m_left.clear();
        m_use.clear();
        m_confirmations = true;
        if (!now.isEmpty()) {
            for (const char* name : {"onlyThere", "different", "onlyHere"}) { readList(QString::fromLatin1(name), 0); }
        }
    }
    const qint64 changed = m_state.value("changedSinceSent").toInteger();
    if (changed != m_changedTotal) {
        m_changedTotal = changed;
        m_lists.remove(QStringLiteral("changed"));
        if (changed > 0) { readList(QStringLiteral("changed"), 0); }
    }
}

void QrzLogbookPanel::readList(const QString& name, qint64 after)
{
    ask(QStringLiteral("compared"), {{"compare", m_compare}, {"list", name}, {"after", after}},
        [this, name, after, compare = m_compare](const QJsonObject& reply) {
        List& list = m_lists[name];
        if (compare != m_compare || !reply.value("ok").toBool() || (after == 0 && !list.rows.isEmpty())) { return; }
        using Kind = Row::Kind;
        const Kind kind = name == u"onlyThere" ? Kind::There : name == u"onlyHere" ? Kind::Here : name == u"different" ? Kind::Different : Kind::Changed;
        for (const QJsonValue& value : reply.value("rows").toArray()) {
            const QJsonObject one = value.toObject();
            Row row;
            row.kind = kind;
            row.row = one.value("row").toInteger(-1);
            row.uid = QUuid(one.value("uid").toString());
            row.call = one.value("call").toString();
            row.details = detailsIn(one);
            if (kind == Kind::Different) {
                for (const QJsonValue& field : one.value("fields").toArray()) {
                    row.field = field["name"].toString();
                    row.here = field["here"].toString();
                    row.there = field["there"].toString();
                    row.details = fieldInWords(row.field);
                    list.rows.append(row);
                }
                continue;
            }
            if (kind == Kind::Changed && one.value("deleted").toBool()) { row.more = tr("Deleted here"); }
            if (kind == Kind::There) {
                row.more = one.value("country").toString();
                if (one.value("confirmed").toBool()) { row.details += QStringLiteral(" · ") + tr("confirmed"); }
            }
            list.rows.append(row);
        }
        list.total = reply.value("total").toInteger();
        const qint64 next = reply.value("next").toInteger();
        list.complete = next <= after || next >= kMostShown;
        if (!list.complete) { readList(name, next); }
        refresh();
    });
}

// ---- what is shown ---------------------------------------------------------

QString QrzLogbookPanel::wordsNow() const
{
    const QString what = tr("Brings in contacts that are only in your QRZ logbook, and QRZ confirmations. "
                            "You see everything before it touches your log.");
    if (!m_problem.isEmpty()) { return m_problem; }
    if (m_state.isEmpty()) { return tr("Asking the Core…"); }
    if (!m_state.value("signedIn").toBool()) {
        return tr("Brings in contacts that are only in your QRZ logbook. It needs your QRZ logbook key first.");
    }
    const QJsonObject compare = m_state.value("compare").toObject();
    const QString phase = compare.value("phase").toString();
    if (m_state.value("bringIn").toObject().value("phase").toString() == u"running") {
        return tr("Adding to your log: %1 of %2…").arg(countOf(m_state.value("bringIn").toObject().value("added").toInteger()),
                                                      contactsInWords(m_state.value("bringIn").toObject().value("asked").toInteger()));
    }
    if (phase == u"reading") {
        const qint64 read = compare.value("read").toInteger();
        return read > 0 ? tr("Reading your QRZ logbook… %1 so far.").arg(contactsInWords(read)) : tr("Reading your QRZ logbook…");
    }
    if (phase == u"comparing") { return tr("Comparing it with your log…"); }
    if (phase == u"failed") { return compare.value("problem").toString(); }
    if (const QString problem = m_state.value("problem").toString(); !problem.isEmpty()) { return problem; }
    if (phase == u"done") {
        QStringList words{tr("Compared with your log. %1 the same in both.").arg(contactsInWords(compare.value("same").toInteger()))};
        if (const qint64 deleted = compare.value("deletedHere").toInteger(); deleted > 0) {
            words << (deleted == 1 ? tr("1 contact at QRZ is in Deleted here, so it is not offered.")
                                   : tr("%1 contacts at QRZ are in Deleted here, so they are not offered.").arg(countOf(deleted)));
        }
        return words.join(u' ');
    }
    return what;
}

void QrzLogbookPanel::refresh()
{
    const bool ready = m_problem.isEmpty() && !m_state.isEmpty();
    const bool signedIn = ready && m_state.value("signedIn").toBool();
    const bool refused = m_state.value("keyRefused").toBool();
    const bool other = m_state.value("otherCallsign").toBool();
    const bool on = m_state.value("enabled").toBool();
    const QString phase = m_state.value("compare").toObject().value("phase").toString();
    const bool bringing = m_state.value("bringIn").toObject().value("phase").toString() == u"running";
    const bool busy = phase == u"reading" || phase == u"comparing" || bringing;
    const bool compared = ready && phase == u"done";
    const int waiting = m_state.value("waiting").toInt();

    setWords(m_words, wordsNow());
    m_get->setText(m_state.contains("bringIn") || compared ? tr("Check again") : tr("Get from QRZ"));
    m_get->setVisible(!ready || (signedIn && !refused && !other && !compared));
    m_get->setEnabled(signedIn && !busy && !m_waiting);
    m_get->setToolTip(!ready ? m_problem : busy ? tr("This is being done now") : tr("Reads your QRZ logbook and compares it with your log"));
    m_accept->setVisible(signedIn && other && !refused);
    m_accept->setEnabled(!m_waiting);
    m_setup->setVisible(ready && (!signedIn || refused || other));
    m_retry->setVisible(signedIn && !refused && !other && !busy && !compared && !m_state.value("problem").toString().isEmpty());
    m_retry->setEnabled(!m_waiting);
    m_buttons->setVisible(!compared);

    const bool asking = signedIn && m_older >= 0;
    QString sending;
    if (asking) {
        sending = m_older == 0 ? tr("Every contact from before today is at QRZ. New contacts are sent from now on.")
            : m_older == 1     ? tr("1 contact from before today has not been sent to QRZ. Send it too?")
                               : tr("%1 contacts from before today have not been sent to QRZ. Send them too?").arg(countOf(m_older));
        if (m_older > 0) { sending += u' ' + tr("One that QRZ has already is not added twice."); }
    } else if (signedIn && !refused && !other) {
        sending = on ? (waiting == 0 ? tr("New contacts are sent to QRZ.")
                                     : tr("New contacts are sent to QRZ. %1 waiting.").arg(contactsInWords(waiting)))
                     : tr("New contacts are not sent to QRZ.");
        sending += u' ' + tr("Corrections and deletions are not sent to QRZ.");
    }
    setWords(m_sending, sending);
    m_sending->setVisible(!sending.isEmpty() && (!compared || asking));
    m_send->setText(on ? tr("Stop sending") : tr("Send new contacts"));
    m_send->setVisible(signedIn && !refused && !other && !asking && !compared);
    m_send->setEnabled(!m_waiting);
    m_today->setText(m_older == 0 ? tr("Start sending") : tr("Start from today"));
    m_today->setVisible(asking);
    m_all->setVisible(asking && m_older > 0);
    m_notYet->setVisible(asking);
    m_send->parentWidget()->setVisible(m_send->isVisibleTo(m_send->parentWidget()) || asking);

    fitWords();
    showRows();
    const int count = picked();
    m_below->setVisible(compared);
    m_bring->setText(count > 0 ? tr("Bring in %1").arg(countOf(count)) : tr("Bring in"));
    m_bring->setEnabled(count > 0 && !m_waiting);
    setWords(m_picked, count > 0 ? QString() : tr("Nothing is picked"));
}

void QrzLogbookPanel::showRows()
{
    using Kind = Row::Kind;
    QVector<Row> rows;
    const auto heading = [&rows](Kind of, const QString& words, qint64 count, const QString& more = {}) {
        Row row;
        row.of = of;
        row.call = QStringLiteral("%1 (%2)").arg(words, countOf(count));
        row.details = more;
        rows.append(row);
    };
    const auto list = [&](const char* name, Kind of, const QString& words, qint64 count, const QString& more = {}) {
        if (count <= 0) { return; }
        const List found = m_lists.value(QString::fromLatin1(name));
        heading(of, words, count, found.complete && found.total > kMostShown ? tr("The latest %1 are shown. %2").arg(countOf(kMostShown), more).trimmed() : more);
        rows += found.rows;
    };
    const bool shown = m_problem.isEmpty() && m_state.value("signedIn").toBool();
    const QJsonObject compare = m_state.value("compare").toObject();
    if (shown && !m_compare.isEmpty()) {
        list("onlyThere", Kind::There, tr("Only on QRZ"), compare.value("onlyThere").toInteger());
        if (const qint64 count = compare.value("confirmations").toInteger(); count > 0) {
            Row row;
            row.kind = Kind::Confirmations;
            row.call = count == 1 ? tr("1 new QRZ confirmation") : tr("%1 new QRZ confirmations").arg(countOf(count));
            row.details = tr("These do not count for DXCC.");
            QStringList calls;
            for (const QJsonValue& call : compare.value("confirmedCalls").toArray()) { calls << call.toString(); }
            row.more = calls.join(QStringLiteral(", "));
            if (count > calls.size()) { row.more += QStringLiteral("…"); }
            rows.append(row);
        }
        list("different", Kind::Different, tr("QRZ says something different"), compare.value("different").toInteger());
        list("onlyHere", Kind::Here, tr("Only in your log"), compare.value("onlyHere").toInteger());
    }
    if (shown) {
        const QJsonArray refused = m_state.value("refused").toArray();
        if (!refused.isEmpty()) { heading(Kind::Refused, tr("QRZ did not take these"), refused.size()); }
        for (const QJsonValue& one : refused) {
            Row row;
            row.kind = Kind::Refused;
            row.uid = QUuid(one["uid"].toString());
            row.call = one["call"].toString();
            row.details = one["reason"].toString();
            rows.append(row);
        }
        list("changed", Kind::Changed, tr("Changed here since it was sent"), m_changedTotal, tr("QRZ still has them as they were."));
    }
    const int at = m_table->verticalScrollBar()->value();
    m_rows->set(rows);
    m_table->clearSpans();
    for (int row = 0; row < rows.size(); ++row) {
        if (rows.at(row).kind != Kind::Different) { m_table->setSpan(row, 0, 1, 2); }
    }
    fitRows();
    m_table->verticalScrollBar()->setValue(at);
    const bool same = !m_compare.isEmpty() && rows.isEmpty();
    m_table->setWords(same ? tr("Your log and your QRZ logbook have the same contacts.") : QString());
}

void QrzLogbookPanel::fitRows()
{
    const std::unique_ptr<QPushButton> like(makeButton({}, QStringLiteral("Keep"), this));
    like->ensurePolished();
    const int oneLine = like->sizeHint().height();
    const int nextLine = like->fontMetrics().lineSpacing();
    const int width = m_table->horizontalHeader()->sectionSize(1);
    for (int at = 0; at < m_rows->rowCount(); ++at) {
        const Row& row = m_rows->at(at);
        int high = row.kind == Row::Kind::Heading ? kHeadingHigh : kRowHigh;
        if (row.kind == Row::Kind::Different) {
            const Sides sides = sidesOf(row.here, row.there, like->font(), width);
            const auto more = static_cast<int>(sides.keep.count(u'\n') + sides.use.count(u'\n'));
            if (sides.stacked) { high = kSidesAcross + 2 * oneLine + kBetweenSides + more * nextLine; }
        }
        m_table->verticalHeader()->resizeSection(at, high);
    }
    m_table->renewRowWidgets(); // The lines have their heights only now.
}

QWidget* QrzLogbookPanel::choice(const Row& row, QWidget* parent)
{
    if (row.kind != Row::Kind::Different) { return nullptr; }
    auto* box = new QWidget(parent);
    auto* line = new QBoxLayout(QBoxLayout::LeftToRight, box);
    line->setContentsMargins(4, 6, 8, 6);
    const bool theirs = m_use.value(row.row).contains(row.field);
    const auto side = [&](const char* name, const QString& words, bool use) {
        QPushButton* const out = makeButton(QString::fromLatin1(name), {}, box);
        out->ensurePolished();
        const Sides sides = sidesOf(row.here, row.there, out->font(), m_table->horizontalHeader()->sectionSize(1));
        line->setDirection(sides.stacked ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        line->setSpacing(sides.stacked ? kBetweenSides : 0);
        out->setCheckable(true);
        out->setChecked(use == theirs);
        out->setAccessibleName(QStringLiteral("%1, %2, %3").arg(row.call, row.details, words));
        out->setToolTip(words);
        out->setMinimumWidth(0);
        out->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        out->setText(QString(use ? sides.use : sides.keep).replace(u'&', QStringLiteral("&&")));
        connect(out, &QPushButton::clicked, this, [this, row, use] {
            QSet<QString>& fields = m_use[row.row];
            if (use) {
                fields.insert(row.field);
            } else {
                fields.remove(row.field);
            }
            refresh();
        }, Qt::QueuedConnection);
        line->addWidget(out, 1);
    };
    side("qrzKeep", tr("Keep %1").arg(row.here), false);
    side("qrzUse", tr("Use %1").arg(row.there), true);
    return box;
}

bool QrzLogbookPanel::isTicked(const Row& row) const
{
    return row.kind == Row::Kind::Confirmations ? m_confirmations
        : row.kind == Row::Kind::Heading        ? m_left.isEmpty()
                                                : !m_left.contains(row.row);
}

void QrzLogbookPanel::tick(const Row& row, bool on)
{
    if (row.kind == Row::Kind::Confirmations) {
        m_confirmations = on;
    } else if (row.kind == Row::Kind::Heading) {
        m_left.clear();
        for (qint64 one = 0; !on && one < m_state.value("compare").toObject().value("onlyThere").toInteger(); ++one) { m_left.insert(one); }
    } else if (on) {
        m_left.remove(row.row);
    } else {
        m_left.insert(row.row);
    }
    m_rows->renew();
    const int count = picked();
    m_bring->setText(count > 0 ? tr("Bring in %1").arg(countOf(count)) : tr("Bring in"));
    m_bring->setEnabled(count > 0 && !m_waiting);
    setWords(m_picked, count > 0 ? QString() : tr("Nothing is picked"));
}

int QrzLogbookPanel::picked() const
{
    if (m_compare.isEmpty()) { return 0; }
    const QJsonObject compare = m_state.value("compare").toObject();
    int out = compare.value("onlyThere").toInt() - int(m_left.size());
    out += m_confirmations ? compare.value("confirmations").toInt() : 0;
    for (const QSet<QString>& fields : m_use) { out += fields.isEmpty() ? 0 : 1; }
    return out;
}

// ---- what is done ----------------------------------------------------------

void QrzLogbookPanel::act(const QString& what, const QJsonObject& more)
{
    m_waiting = true;
    refresh();
    ask(what, more, [this, what](const QJsonObject& reply) {
        m_waiting = false;
        if (reply.value("needsStart").toBool()) {
            m_older = reply.value("older").toInt();
            refresh();
            return;
        }
        if (!reply.value("ok").toBool()) {
            m_message->say(reply.value("reason").toString());
        } else {
            if (what == u"set") { m_older = -1; }
            m_group = QUuid();
            m_message->say({});
            m_sendOn->hide();
        }
        read();
    });
}

void QrzLogbookPanel::send(bool on) { act(QStringLiteral("set"), {{"enabled", on}}); }

void QrzLogbookPanel::bringIn()
{
    QJsonArray left;
    QList<qint64> rows(m_left.cbegin(), m_left.cend());
    std::sort(rows.begin(), rows.end());
    const qint64 all = m_state.value("compare").toObject().value("onlyThere").toInteger();
    const bool most = m_left.size() * 2 <= all;
    if (most) {
        for (const qint64 row : std::as_const(rows)) { left.append(row); }
    } else {
        for (qint64 row = 0; row < all; ++row) {
            if (!m_left.contains(row)) { left.append(row); }
        }
    }
    QJsonArray use;
    for (auto it = m_use.cbegin(); it != m_use.cend(); ++it) {
        if (it->isEmpty()) { continue; }
        use.append(QJsonObject{{"row", it.key()}, {"fields", QJsonArray::fromStringList(QStringList(it->cbegin(), it->cend()))}});
    }
    act(QStringLiteral("bringIn"), {{"compare", m_compare}, {"confirmations", m_confirmations}, {"use", use},
                                    {"contacts", QJsonObject{{"all", most}, {most ? "except" : "only", left}}}});
}

// Once for each time that something was brought in.
void QrzLogbookPanel::sayResult()
{
    const QJsonObject bring = m_state.value("bringIn").toObject();
    const QString phase = bring.value("phase").toString();
    const QString which = bring.value("group").toString() + bring.value("problem").toString();
    if (bring.isEmpty()) { m_told.clear(); }
    if (phase.isEmpty() || phase == u"running" || m_told == which + phase) { return; }
    m_told = which + phase;
    QStringList parts;
    const qint64 added = bring.value("added").toInteger();
    const qint64 confirmed = bring.value("confirmed").toInteger();
    const qint64 changed = bring.value("changed").toInteger();
    if (added > 0) { parts << tr("%1 added").arg(contactsInWords(added)); }
    if (confirmed > 0) { parts << (confirmed == 1 ? tr("1 confirmation") : tr("%1 confirmations").arg(countOf(confirmed))); }
    if (changed > 0) { parts << tr("%1 changed").arg(contactsInWords(changed)); }
    QString words = parts.isEmpty() ? QString() : parts.join(QStringLiteral(", ")) + u'.';
    if (const qint64 left = bring.value("left").toInteger(); left > 0) {
        words += u' ' + tr("%1 left as in your log, because it has them or they changed meanwhile.").arg(contactsInWords(left));
    }
    words = (words + u' ' + bring.value("problem").toString()).trimmed();
    if (words.isEmpty()) { words = tr("Nothing was changed."); }
    m_group = QUuid(bring.value("group").toString());
    say(words);
    m_sendOn->setVisible(added > 0);
    m_sendOn->setEnabled(true);
}

// With Undo for as long as what was brought in is there.
void QrzLogbookPanel::say(const QString& words)
{
    if (m_group.isNull()) {
        m_message->say(words);
        return;
    }
    m_message->say(words, [this] {
        if (!m_logbook) { return; }
        m_sendOn->setEnabled(false);
        m_logbook->undo(m_group, [self = QPointer<QrzLogbookPanel>(this)](const ApplyResult& result) {
            using Status = ApplyResult::Status;
            if (!self) { return; }
            const bool undone = result.status == Status::Applied || result.status == Status::AlreadyApplied;
            if (undone) { self->m_group = QUuid(); }
            self->m_sendOn->setVisible(!undone && self->m_sendOn->isVisible());
            self->m_sendOn->setEnabled(!undone);
            self->say(undone ? tr("Undone.") : result.reason);
        });
    });
}

void QrzLogbookPanel::sendOn(qint64 after)
{
    ask(QStringLiteral("compared"), {{"list", "added"}, {"after", after}}, [this, after](const QJsonObject& reply) {
        for (const QJsonValue& one : reply.value("rows").toArray()) { m_added.append(QUuid(one["uid"].toString())); }
        const qint64 next = reply.value("next").toInteger();
        if (next > after) {
            sendOn(next);
            return;
        }
        if (!reply.value("ok").toBool()) {
            say(reply.value("reason").toString());
            m_sendOn->setEnabled(true);
            return;
        }
        LogChanger::sendToServices(m_logbook, this, m_added, [this](bool ok, const QString& words) {
            m_sendOn->setEnabled(!ok);
            m_sendOn->setVisible(!ok);
            say(words);
        });
    });
}

} // namespace NereusSDR
