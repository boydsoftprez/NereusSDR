// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#include "PanelArea.h"

#include "LogbookLayouts.h"
#include "LogbookPanel.h"
#include "gui/StyleConstants.h"
#include "gui/styles/WorkspacePreview.h"

#include <QAbstractButton>
#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace NereusSDR {
namespace {

constexpr int kGap = 7; // Between two panels: the divider.
constexpr int kEdge = 1; // The frame around a panel.
constexpr int kHeaderHeight = 24;
constexpr int kStep = 40; // One "Make wider".
constexpr int kDropEdge = 4;
constexpr double kSidePart = 0.18; // Of a panel's width, for dropping beside it.
constexpr int kMostPanels = 64;
constexpr int kMostIdLength = 64;
constexpr double kMostShare = 1e6;
constexpr double kMostLonger = 20;

QColor colour(const char* classic, const char* role)
{
    return WorkspacePreview::roleColour(QColor::fromString(QLatin1String(classic)), role);
}

int sum(const QVector<int>& sizes) { return std::accumulate(sizes.cbegin(), sizes.cend(), 0); }

// The small signs in a title bar.
class SignButton final : public QAbstractButton {
public:
    enum class Sign { Fill, Restore, MainWindow, Menu, Close };

    SignButton(Sign sign, QWidget* parent) : QAbstractButton(parent), m_sign(sign)
    {
        setFixedSize(24, 18);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        setCursor(Qt::PointingHandCursor);
    }
    void setSign(Sign sign)
    {
        m_sign = sign;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool lit = isEnabled() && (underMouse() || isDown());
        if (lit || hasFocus()) {
            p.setPen(hasFocus() ? QPen(colour(Style::kAccent, "accent")) : QPen(Qt::NoPen));
            p.setBrush(lit ? QBrush(colour(Style::kButtonHover, "button-hover")) : QBrush(Qt::NoBrush));
            p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
        }
        p.setPen(QPen(!isEnabled() ? colour(Style::kDisabledText, "disabled-text")
                          : lit    ? colour(Style::kTextPrimary, "text")
                                   : colour(Style::kTextSecondary, "text-secondary"),
                      1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.translate(width() / 2.0, height() / 2.0);
        switch (m_sign) {
        case Sign::Fill:
            for (const QPointF corner : {QPointF(-4, -4), QPointF(4, -4), QPointF(4, 4), QPointF(-4, 4)}) {
                p.drawLine(corner, QPointF(corner.x() * 0.35, corner.y()));
                p.drawLine(corner, QPointF(corner.x(), corner.y() * 0.35));
            }
            break;
        case Sign::Restore:
            p.drawRect(QRectF(-4.5, -1.5, 6, 6));
            p.drawPolyline(QPolygonF{{-1.5, -4.5}, {4.5, -4.5}, {4.5, 1.5}});
            break;
        case Sign::MainWindow:
            p.drawLine(QPointF(-3.5, 3.5), QPointF(3.5, -3.5));
            p.drawPolyline(QPolygonF{{-1, -3.5}, {3.5, -3.5}, {3.5, 1}});
            break;
        case Sign::Menu:
            for (const double x : {-4.0, 0.0, 4.0}) { p.drawEllipse(QPointF(x, 0), 0.6, 0.6); }
            break;
        case Sign::Close:
            p.drawLine(QPointF(-3.5, -3.5), QPointF(3.5, 3.5));
            p.drawLine(QPointF(-3.5, 3.5), QPointF(3.5, -3.5));
            break;
        }
    }

private:
    Sign m_sign;
};

} // namespace

// The title bar. It drags the panel, and a double click fills the area.
class PanelArea::Header final : public QWidget {
public:
    Header(PanelArea* area, const QString& id, const QString& title, QWidget* parent)
        : QWidget(parent), m_area(area), m_id(id), m_title(title)
    {
        setFixedHeight(kHeaderHeight);
        setCursor(Qt::OpenHandCursor);
        setToolTip(tr("Drag to move"));
        QFont bold = font();
        bold.setPixelSize(12);
        bold.setWeight(QFont::DemiBold);
        setFont(bold);
        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(0, 0, 4, 0);
        row->setSpacing(2);
        row->addStretch();
        m_fill = add(row, SignButton::Sign::Fill, QStringLiteral("panelFill"), {});
        m_send = add(row, SignButton::Sign::MainWindow, QStringLiteral("panelToMainWindow"), {});
        m_menu = add(row, SignButton::Sign::Menu, QStringLiteral("panelMenu"), tr("Panel menu"));
        SignButton* const close = add(row, SignButton::Sign::Close, QStringLiteral("panelClose"), tr("Close panel"));
        connect(m_fill, &QAbstractButton::clicked, area, [area, id] { area->fill(id); });
        connect(m_send, &QAbstractButton::clicked, area, [area, id] { emit area->sendToMainWindow(id); });
        connect(close, &QAbstractButton::clicked, area, [area, id] { area->close(id); });
        connect(m_menu, &QAbstractButton::clicked, this,
                [this] { openMenu(m_menu->mapToGlobal(QPoint(0, m_menu->height()))); });
        refresh();
    }
    void refresh()
    {
        const bool filling = m_area->filling() == m_id;
        m_fill->setSign(filling ? SignButton::Sign::Restore : SignButton::Sign::Fill);
        say(m_fill, filling ? tr("Back to normal size") : tr("Fill the window"));
        m_send->setEnabled(m_area->m_mainWindowTakes);
        say(m_send, m_area->m_mainWindowTakes ? tr("Show in the main window")
                                              : tr("Show in the main window (not in this version yet)"));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        QLinearGradient shade(0, 0, 0, height());
        shade.setColorAt(0, colour(Style::kTitleGradTop, "titlebar-top"));
        shade.setColorAt(1, colour(Style::kTitleGradBot, "titlebar-bottom"));
        p.fillRect(rect(), shade);
        p.fillRect(0, height() - 1, width(), 1, colour(Style::kTitleBorder, "titlebar-border"));
        p.setPen(colour(Style::kTitleText, "title-text"));
        const QRect room(9, 0, m_fill->x() - 13, height() - 1);
        p.drawText(room, Qt::AlignVCenter | Qt::AlignLeft, fontMetrics().elidedText(m_title, Qt::ElideRight, room.width()));
    }
    void mousePressEvent(QMouseEvent* event) override
    {
        m_pressed = event->button() == Qt::LeftButton;
        m_dragging = false;
        m_from = event->globalPosition().toPoint();
    }
    void mouseMoveEvent(QMouseEvent* event) override
    {
        const QPoint at = event->globalPosition().toPoint();
        if (!m_pressed || !m_area->filling().isEmpty()) { return; }
        if (!m_dragging && (at - m_from).manhattanLength() < QApplication::startDragDistance()) { return; }
        m_dragging = true;
        setCursor(Qt::ClosedHandCursor);
        m_area->dragPanel(m_id, at);
    }
    void mouseReleaseEvent(QMouseEvent* event) override
    {
        const bool dropped = m_dragging;
        m_pressed = false;
        m_dragging = false;
        setCursor(Qt::OpenHandCursor);
        if (dropped) { m_area->dropPanel(m_id, event->globalPosition().toPoint()); }
    }
    void mouseDoubleClickEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton) { m_area->fill(m_id); }
    }
    void contextMenuEvent(QContextMenuEvent* event) override { openMenu(event->globalPos()); }

private:
    SignButton* add(QHBoxLayout* row, SignButton::Sign sign, const QString& name, const QString& words)
    {
        auto* button = new SignButton(sign, this);
        button->setObjectName(name);
        say(button, words);
        row->addWidget(button);
        return button;
    }
    void say(QAbstractButton* button, const QString& words)
    {
        button->setToolTip(words);
        button->setAccessibleName(tr("%1: %2").arg(m_title, words));
    }
    void openMenu(const QPoint& at)
    {
        QMenu* const menu = m_area->menuFor(m_id, this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        menu->popup(at);
    }

    PanelArea* const m_area;
    const QString m_id;
    const QString m_title;
    SignButton* m_fill;
    SignButton* m_send;
    SignButton* m_menu;
    bool m_pressed{false};
    bool m_dragging{false};
    QPoint m_from;
};

class PanelArea::Frame final : public QWidget {
public:
    Frame(PanelArea* area, const QString& id, const Kind& kind, QWidget* parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("panelFrame_") + id);
        auto* column = new QVBoxLayout(this);
        column->setContentsMargins(kEdge, kEdge, kEdge, kEdge);
        column->setSpacing(0);
        header = new Header(area, id, kind.title, this);
        column->addWidget(header);
        panel = kind.make(this);
        // The size is the area's to give, whatever is in the panel.
        panel->setMinimumSize(1, 1);
        column->addWidget(panel, 1);
        setAccessibleName(kind.title);
    }
    QSize least() const { return panel->usableMinimum() + QSize(2 * kEdge, 2 * kEdge + kHeaderHeight); }

    Header* header;
    LogbookPanel* panel;

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(), colour(Style::kPanelBg, "panel"));
        p.setPen(colour(Style::kBorder, "border"));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
    }
};

class PanelArea::Divider final : public QWidget {
public:
    Divider(PanelArea* area, QWidget* parent) : QWidget(parent), m_area(area)
    {
        setObjectName(QStringLiteral("panelDivider"));
        setAttribute(Qt::WA_Hover);
        setToolTip(tr("Drag to resize"));
    }
    // Between columns when `inColumn` is -1.
    void stand(int inColumn, int part)
    {
        column = inColumn;
        before = part;
        setCursor(column < 0 ? Qt::SplitHCursor : Qt::SplitVCursor);
    }
    int column{-1};
    int before{0}; // The part of the line that ends here.

protected:
    void paintEvent(QPaintEvent*) override
    {
        const bool lit = underMouse() || m_start.has_value();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(lit ? colour(Style::kAccent, "accent") : colour(Style::kTextInactive, "text-inactive"));
        const QSizeF size = column < 0 ? QSizeF(3, std::min(40, height())) : QSizeF(std::min(40, width()), 3);
        p.drawRoundedRect(QRectF(QPointF((width() - size.width()) / 2, (height() - size.height()) / 2), size), 1.5, 1.5);
    }
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton) { return; }
        m_start = column < 0 ? m_area->m_columnLine : m_area->m_panelLines.value(column);
        m_from = event->globalPosition().toPoint();
        m_changed = false;
        update();
    }
    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (!m_start) { return; }
        const QPoint by = event->globalPosition().toPoint() - m_from;
        // Always from where the drag began, so the way back is the same way.
        const QVector<int> sizes = PanelArea::moved(*m_start, before, column < 0 ? by.x() : by.y());
        m_area->keepSizes(column, sizes.isEmpty() ? m_start->sizes : sizes);
        m_changed = !sizes.isEmpty();
        m_area->place();
    }
    void mouseReleaseEvent(QMouseEvent*) override
    {
        const bool tell = m_changed;
        m_start.reset();
        m_changed = false;
        update();
        if (tell) { emit m_area->arrangementChanged(); }
    }

private:
    PanelArea* const m_area;
    std::optional<Line> m_start;
    QPoint m_from;
    bool m_changed{false};
};

PanelArea::PanelArea(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_scroll = new QScrollArea(this);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setFocusPolicy(Qt::NoFocus);
    m_scroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; }"));
    m_board = new QWidget;
    m_board->setObjectName(QStringLiteral("panelBoard"));
    m_board->installEventFilter(this);
    m_scroll->setWidget(m_board);
    m_scroll->viewport()->setAutoFillBackground(false);
    m_board->setAutoFillBackground(false);
    layout->addWidget(m_scroll);
    m_words = new QLabel(m_board);
    m_words->setObjectName(QStringLiteral("panelWords"));
    m_words->setTextFormat(Qt::PlainText);
    m_words->setAlignment(Qt::AlignCenter);
    m_words->setWordWrap(true);
    m_words->setMargin(24);
    m_words->setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QLabel { color: %1; font-size: 13px; background: transparent; }").arg(Style::kTextSecondary),
        m_words));
    m_dropMark = new QWidget(m_board);
    m_dropMark->setObjectName(QStringLiteral("panelDropMark"));
    m_dropMark->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_dropMark->setAutoFillBackground(true);
    QPalette mark = m_dropMark->palette();
    mark.setColor(QPalette::Window, colour(Style::kAccent, "accent"));
    m_dropMark->setPalette(mark);
    m_dropMark->hide();
}

PanelArea::~PanelArea() = default;

void PanelArea::addKind(const QString& id, const QString& title, PanelFactory make)
{
    if (id.isEmpty() || !make || m_kinds.contains(id)) { return; }
    m_kinds.insert(id, {title, std::move(make), nullptr});
    place();
}

void PanelArea::setAway(const QSet<QString>& ids)
{
    if (m_away == ids) { return; }
    m_away = ids;
    if (m_away.contains(m_filling)) { m_filling.clear(); }
    place();
}

void PanelArea::show(const QString& id)
{
    if (!isHere(id)) { return; }
    const bool wasFilling = !m_filling.isEmpty() && m_filling != id;
    if (wasFilling) { m_filling.clear(); }
    if (find(id)) {
        place();
    } else {
        int widest = -1;
        for (int i = 0; i < m_columns.size(); ++i) {
            const bool seen = std::any_of(m_columns[i].panels.cbegin(), m_columns[i].panels.cend(),
                                          [this](const Place& at) { return isHere(at.id); });
            if (seen && (widest < 0 || m_columns[i].width > m_columns[widest].width)) { widest = i; }
        }
        if (widest < 0) {
            m_columns.append(Column{1, 1, {{id, 1}}});
        } else {
            Column& column = m_columns[widest];
            double all = 0;
            for (const Place& at : std::as_const(column.panels)) { all += at.height; }
            column.panels.append({id, all / column.panels.size()});
            column.tall = 1;
        }
        changedByOperator();
    }
    Frame* const frame = m_kinds.value(id).frame;
    if (frame && isVisible()) { m_scroll->ensureWidgetVisible(frame, 0, 0); }
}

void PanelArea::close(const QString& id)
{
    if (!isHere(id) || !take(m_columns, id)) { return; }
    if (m_filling == id) { m_filling.clear(); }
    m_wide = 1;
    changedByOperator();
}

void PanelArea::fill(const QString& id)
{
    if (!isInUse(id)) { return; }
    m_filling = m_filling == id ? QString() : id;
    place();
}

bool PanelArea::isInUse(const QString& id) const { return isHere(id) && find(id).has_value(); }

std::optional<QPoint> PanelArea::find(const QString& id) const
{
    for (int column = 0; column < m_columns.size(); ++column) {
        const QVector<Place>& panels = m_columns[column].panels;
        for (int place = 0; place < panels.size(); ++place) {
            if (panels[place].id == id) { return QPoint(column, place); }
        }
    }
    return std::nullopt;
}

bool PanelArea::take(QVector<Column>& columns, const QString& id) const
{
    for (int i = 0; i < columns.size(); ++i) {
        const qsizetype taken = columns[i].panels.removeIf([&id](const Place& at) { return at.id == id; });
        if (taken == 0) { continue; }
        columns[i].tall = 1;
        if (columns[i].panels.isEmpty()) { columns.removeAt(i); }
        return true;
    }
    return false;
}

bool PanelArea::isSeen(const QString& id) const { return isHere(id) && (m_filling.isEmpty() || m_filling == id); }

void PanelArea::movePanel(const QString& id, const QString& target, Side side)
{
    if (id == target || !isInUse(id) || !isInUse(target)) { return; }
    const auto order = [](const QVector<Column>& columns) {
        QVector<QStringList> out;
        for (const Column& column : columns) {
            QStringList ids;
            for (const Place& at : column.panels) { ids.append(at.id); }
            out.append(ids);
        }
        return out;
    };
    QVector<Column> columns = m_columns;
    const QPoint from = *find(id);
    const bool sameColumn = from.x() == find(target)->x();
    const double ownHeight = m_columns[from.x()].panels[from.y()].height;
    take(columns, id);
    int column = 0;
    qsizetype place = 0;
    for (; column < columns.size(); ++column) {
        const QVector<Place>& panels = columns[column].panels;
        place = std::find_if(panels.cbegin(), panels.cend(), [&target](const Place& at) { return at.id == target; })
            - panels.cbegin();
        if (place < panels.size()) { break; }
    }
    if (side == Side::Left || side == Side::Right) {
        columns[column].width /= 2;
        const Column made{columns[column].width, 1, {{id, 1}}};
        columns.insert(column + (side == Side::Right ? 1 : 0), made);
    } else {
        QVector<Place>& panels = columns[column].panels;
        double height = ownHeight;
        if (!sameColumn) {
            panels[place].height /= 2;
            height = panels[place].height;
            columns[column].tall = 1;
        }
        panels.insert(place + (side == Side::Below ? 1 : 0), {id, height});
    }
    if (order(columns) == order(m_columns)) { return; }
    m_columns = columns;
    m_wide = 1;
    changedByOperator();
}

LogbookPanel* PanelArea::panel(const QString& id) const
{
    const Frame* const frame = m_kinds.value(id).frame;
    return frame ? frame->panel : nullptr;
}

void PanelArea::setMainWindowTakesPanels(bool takes)
{
    m_mainWindowTakes = takes;
    for (const Kind& kind : std::as_const(m_kinds)) {
        if (kind.frame) { kind.frame->header->refresh(); }
    }
}

// ---- sizes ----------------------------------------------------------------

QVector<int> PanelArea::share(int total, const QVector<double>& shares, const QVector<int>& least)
{
    // Whoever would get less than it needs gets that, and the rest share again.
    QVector<bool> settled(least.size(), false);
    int left = total;
    double of = std::accumulate(shares.cbegin(), shares.cend(), 0.0);
    for (bool again = true; again;) {
        again = false;
        const int room = left;
        const double all = of;
        for (int i = 0; i < least.size(); ++i) {
            if (settled[i] || room * shares[i] / all >= least[i]) { continue; }
            settled[i] = true;
            left -= least[i];
            of -= shares[i];
            again = true;
        }
    }
    QVector<int> sizes = least;
    double done = 0;
    int given = 0;
    int last = -1;
    for (int i = 0; i < least.size(); ++i) {
        if (settled[i]) { continue; }
        done += shares[i];
        const int upTo = static_cast<int>(std::lround(left * done / of));
        sizes[i] = std::max(least[i], upTo - given);
        given += sizes[i];
        last = i;
    }
    // Rounding, and a total that all of them fit in with room to spare.
    if (last < 0) { last = static_cast<int>(least.size()) - 1; }
    if (last >= 0) { sizes[last] = std::max(least[last], sizes[last] + total - sum(sizes)); }
    return sizes;
}

QVector<int> PanelArea::moved(const Line& line, int before, int by)
{
    QVector<int> sizes = line.sizes;
    const int total = sum(sizes);
    int left = std::abs(by);
    const auto takeFrom = [&](int i) {
        const int taken = std::min(sizes[i] - line.least[i], left);
        sizes[i] -= taken;
        left -= taken;
        return taken;
    };
    if (by > 0) {
        int taken = 0;
        for (int i = before + 1; i < sizes.size() && left > 0; ++i) { taken += takeFrom(i); }
        // Nothing can give: the line becomes longer than the area instead.
        if (left > 0 && (total == sum(line.least) || total > line.room)) {
            const int most = std::max(line.view, line.least[before]);
            taken += std::clamp(most - sizes[before] - taken, 0, left);
        }
        sizes[before] += taken;
    } else {
        int taken = 0;
        for (int i = before; i >= 0 && left > 0; --i) { taken += takeFrom(i); }
        // A line that is too long becomes shorter first.
        sizes[before + 1] += taken - std::min(taken, std::max(0, total - line.room));
    }
    return sizes == line.sizes ? QVector<int>() : sizes;
}

QVector<int> PanelArea::resized(const Line& line, int part, int by)
{
    QVector<int> sizes = line.sizes;
    const int total = sum(sizes);
    const int many = static_cast<int>(sizes.size());
    if (by > 0) {
        int taken = 0;
        const auto takeFrom = [&](int i) {
            const int here = std::min(sizes[i] - line.least[i], by - taken);
            sizes[i] -= here;
            taken += here;
        };
        for (int i = part + 1; i < many; ++i) { takeFrom(i); }
        for (int i = part - 1; i >= 0; --i) { takeFrom(i); }
        if (taken == 0 && many > 1) { taken = std::clamp(std::max(line.view, line.least[part]) - sizes[part], 0, by); }
        sizes[part] += taken;
    } else {
        const int taken = std::min(sizes[part] - line.least[part], -by);
        const int shorter = std::min(taken, std::max(0, total - line.room));
        if (many == 1 && shorter == 0) { return {}; }
        sizes[part] -= many == 1 ? shorter : taken;
        if (many > 1) { sizes[part + 1 < many ? part + 1 : part - 1] += taken - shorter; }
    }
    return sizes == line.sizes ? QVector<int>() : sizes;
}

const PanelArea::Line* PanelArea::lineOf(const QString& id, Qt::Orientation direction, int& part) const
{
    const std::optional<QPoint> at = find(id);
    if (!at || !m_panelLines.contains(at->x())) { return nullptr; }
    const Line& line = direction == Qt::Horizontal ? m_columnLine : *m_panelLines.constFind(at->x());
    part = static_cast<int>(line.parts.indexOf(direction == Qt::Horizontal ? at->x() : at->y()));
    return part < 0 ? nullptr : &line;
}

bool PanelArea::resizePanel(const QString& id, Qt::Orientation direction, int by)
{
    int part = -1;
    const Line* const line = m_filling.isEmpty() ? lineOf(id, direction, part) : nullptr;
    if (!line) { return false; }
    const QVector<int> sizes = resized(*line, part, by);
    if (sizes.isEmpty()) { return false; }
    keepSizes(direction == Qt::Horizontal ? -1 : find(id)->x(), sizes);
    changedByOperator();
    return true;
}

QString PanelArea::resizeReason(const QString& id, Qt::Orientation direction, int by) const
{
    if (!m_filling.isEmpty()) { return tr("go back to normal size first"); }
    int part = -1;
    const Line* const line = lineOf(id, direction, part);
    if (!line) { return tr("not on screen"); }
    if (!resized(*line, part, by).isEmpty()) { return {}; }
    if (line->parts.size() < 2) {
        return direction == Qt::Horizontal ? tr("nothing beside it") : tr("nothing above or below it");
    }
    return by > 0 ? tr("as large as it goes") : tr("as small as it goes");
}

void PanelArea::keepSizes(int column, const QVector<int>& sizes)
{
    const bool across = column < 0;
    const Line& line = across ? m_columnLine : *m_panelLines.constFind(column);
    const auto shareOf = [&](int part) -> double& {
        return across ? m_columns[line.parts[part]].width : m_columns[column].panels[line.parts[part]].height;
    };
    // Together they keep what they had, beside panels that are not seen.
    double all = 0;
    for (int i = 0; i < sizes.size(); ++i) { all += shareOf(i); }
    const int total = sum(sizes);
    for (int i = 0; i < sizes.size(); ++i) { shareOf(i) = all * sizes[i] / total; }
    const bool longer = total > line.room && total > sum(line.least);
    (across ? m_wide : m_columns[column].tall) = longer ? static_cast<double>(total) / line.view : 1;
}

void PanelArea::measure(const QSize& room, QSize& needed)
{
    m_columnLine = {};
    m_panelLines.clear();
    QVector<double> widths;
    QVector<int> totals; // Of the panels in each column seen, without the gaps.
    int tallest = room.height();
    for (int i = 0; i < m_columns.size(); ++i) {
        const Column& column = m_columns[i];
        Line line;
        int least = 0;
        for (int j = 0; j < column.panels.size(); ++j) {
            if (!isSeen(column.panels[j].id)) { continue; }
            const QSize size = frameOf(column.panels[j].id)->least();
            line.parts.append(j);
            line.least.append(size.height());
            least = std::max(least, size.width());
        }
        if (line.parts.isEmpty()) { continue; }
        const int gaps = kGap * static_cast<int>(line.parts.size() - 1);
        line.view = std::max(1, room.height() - gaps);
        const double tall = m_filling.isEmpty() ? column.tall : 1;
        const int total = std::max(sum(line.least), static_cast<int>(std::lround(line.view * tall)));
        totals.append(total);
        tallest = std::max(tallest, total + gaps);
        m_columnLine.parts.append(i);
        m_columnLine.least.append(least);
        widths.append(column.width);
        m_panelLines.insert(i, line);
    }
    if (widths.isEmpty()) {
        needed = room;
        return;
    }
    for (int at = 0; at < m_columnLine.parts.size(); ++at) {
        const Column& column = m_columns[m_columnLine.parts[at]];
        Line& line = m_panelLines[m_columnLine.parts[at]];
        const int gaps = kGap * static_cast<int>(line.parts.size() - 1);
        line.room = line.view;
        for (int other = 0; other < totals.size(); ++other) {
            const int otherGaps = kGap * static_cast<int>(m_panelLines[m_columnLine.parts[other]].parts.size() - 1);
            if (other != at) { line.room = std::max(line.room, totals[other] + otherGaps - gaps); }
        }
        QVector<double> heights;
        for (const int part : std::as_const(line.parts)) { heights.append(column.panels[part].height); }
        line.sizes = share(tallest - gaps, heights, line.least);
    }
    const int gaps = kGap * static_cast<int>(widths.size() - 1);
    m_columnLine.view = std::max(1, room.width() - gaps);
    m_columnLine.room = m_columnLine.view;
    const double wide = m_filling.isEmpty() ? m_wide : 1;
    const int total = std::max(sum(m_columnLine.least), static_cast<int>(std::lround(m_columnLine.view * wide)));
    m_columnLine.sizes = share(total, widths, m_columnLine.least);
    needed = QSize(total + gaps, tallest);
}

PanelArea::Frame* PanelArea::frameOf(const QString& id)
{
    Kind& kind = m_kinds[id];
    if (!kind.frame) {
        kind.frame = new Frame(this, id, kind, m_board);
        emit panelMade(kind.frame->panel);
    }
    return kind.frame;
}

void PanelArea::place()
{
    // Nothing is made before the window is on screen.
    if (m_placing || !isVisible()) { return; }
    const QScopedValueRollback<bool> placing(m_placing, true);
    const QSize all = m_scroll->maximumViewportSize();
    const QSize bars(m_scroll->verticalScrollBar()->sizeHint().width(), m_scroll->horizontalScrollBar()->sizeHint().height());
    QSize room = all;
    QSize needed;
    // One scroll bar takes room from the other direction.
    for (int pass = 0; pass < 3; ++pass) {
        measure(room, needed);
        const QSize now(needed.height() > room.height() ? all.width() - bars.width() : room.width(),
                        needed.width() > room.width() ? all.height() - bars.height() : room.height());
        if (now == room) { break; }
        room = now;
    }
    m_board->resize(needed);

    QSet<const Frame*> seen;
    int dividers = 0;
    const auto divide = [&](int column, int before, const QRect& at) {
        if (dividers == m_dividers.size()) { m_dividers.append(new Divider(this, m_board)); }
        Divider* const divider = m_dividers[dividers++];
        divider->stand(column, before);
        divider->setGeometry(at);
        divider->show();
    };
    int x = 0;
    for (int i = 0; i < m_columnLine.parts.size(); ++i) {
        const int index = m_columnLine.parts[i];
        const Line line = m_panelLines.value(index);
        const int width = m_columnLine.sizes[i];
        if (i > 0) { divide(-1, i - 1, {x - kGap, 0, kGap, needed.height()}); }
        int y = 0;
        for (int j = 0; j < line.parts.size(); ++j) {
            if (j > 0) { divide(index, j - 1, {x, y - kGap, width, kGap}); }
            Frame* const frame = frameOf(m_columns[index].panels[line.parts[j]].id);
            frame->setGeometry(x, y, width, line.sizes[j]);
            frame->header->refresh();
            frame->show();
            seen.insert(frame);
            y += line.sizes[j] + kGap;
        }
        x += width + kGap;
    }
    for (int i = dividers; i < m_dividers.size(); ++i) { m_dividers[i]->hide(); }
    for (const Kind& kind : std::as_const(m_kinds)) {
        if (kind.frame && !seen.contains(kind.frame)) { kind.frame->hide(); }
    }
    m_words->setVisible(seen.isEmpty());
    if (seen.isEmpty()) {
        m_words->setText(words());
        m_words->setGeometry(m_board->rect());
    }
}

QString PanelArea::words() const
{
    QStringList coming;
    QStringList away;
    for (const Column& column : m_columns) {
        for (const Place& at : column.panels) {
            const QString title = LogbookLayouts::panelTitle(at.id);
            if (!title.isEmpty()) { (m_away.contains(at.id) ? away : coming).append(title); }
        }
    }
    if (!away.isEmpty()) {
        return tr("In the main window for now: %1. Pick it in the Panels menu to bring it back.").arg(QLocale().createSeparatedList(away));
    }
    if (coming.isEmpty()) { return tr("Add a panel from the Panels menu."); }
    if (coming.size() == 1) {
        return tr("This layout will hold %1. It is not in this version yet.").arg(coming.first());
    }
    const QString last = coming.takeLast();
    return tr("This layout will hold %1 and %2. They are not in this version yet.").arg(coming.join(tr(", ")), last);
}

void PanelArea::changedByOperator()
{
    place();
    emit arrangementChanged();
}

void PanelArea::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    place();
}

void PanelArea::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    place();
}

bool PanelArea::eventFilter(QObject* watched, QEvent* event)
{
    // A panel's smallest size is another one now.
    if (watched == m_board && event->type() == QEvent::LayoutRequest) { place(); }
    return QWidget::eventFilter(watched, event);
}

// ---- dragging a panel -----------------------------------------------------

std::optional<PanelArea::Drop> PanelArea::dropAt(const QString& id, const QPoint& globalAt) const
{
    if (!m_scroll->viewport()->rect().contains(m_scroll->viewport()->mapFromGlobal(globalAt))) { return std::nullopt; }
    const QPoint at = m_board->mapFromGlobal(globalAt);
    for (auto kind = m_kinds.cbegin(); kind != m_kinds.cend(); ++kind) {
        if (kind.key() == id || !kind->frame || !kind->frame->isVisible()) { continue; }
        const QRect box = kind->frame->geometry();
        if (!box.contains(at)) { continue; }
        const double across = static_cast<double>(at.x() - box.x()) / box.width();
        const double down = static_cast<double>(at.y() - box.y()) / box.height();
        if (across < kSidePart) { return Drop{kind.key(), Side::Left, {box.x(), box.y(), kDropEdge, box.height()}}; }
        if (across > 1 - kSidePart) {
            return Drop{kind.key(), Side::Right, {box.right() + 1 - kDropEdge, box.y(), kDropEdge, box.height()}};
        }
        if (down < 0.5) { return Drop{kind.key(), Side::Above, {box.x(), box.y(), box.width(), kDropEdge}}; }
        return Drop{kind.key(), Side::Below, {box.x(), box.bottom() + 1 - kDropEdge, box.width(), kDropEdge}};
    }
    return std::nullopt;
}

void PanelArea::dragPanel(const QString& id, const QPoint& globalAt)
{
    // At an edge the area scrolls to the panels beyond it.
    const QPoint here = m_scroll->viewport()->mapFromGlobal(globalAt);
    if (m_scroll->viewport()->rect().contains(here)) {
        const QPoint at = m_board->mapFromGlobal(globalAt);
        m_scroll->ensureVisible(at.x(), at.y(), 24, 24);
    }
    const std::optional<Drop> drop = dropAt(id, globalAt);
    m_dropMark->setVisible(drop.has_value());
    if (drop) {
        m_dropMark->setGeometry(drop->mark);
        m_dropMark->raise();
    }
}

void PanelArea::dropPanel(const QString& id, const QPoint& globalAt)
{
    m_dropMark->hide();
    if (const std::optional<Drop> drop = dropAt(id, globalAt)) { movePanel(id, drop->target, drop->side); }
}

// ---- the menu of a panel --------------------------------------------------

QMenu* PanelArea::menuFor(const QString& id, QWidget* parent)
{
    auto* menu = new QMenu(parent);
    menu->setObjectName(QStringLiteral("panelMenuList"));
    const auto add = [this, menu](const QString& name, const QString& words, const QString& reason,
                                  std::function<void()> run) {
        QAction* const action = menu->addAction(reason.isEmpty() ? words : tr("%1 (%2)").arg(words, reason));
        action->setObjectName(name);
        action->setEnabled(reason.isEmpty());
        connect(action, &QAction::triggered, this, std::move(run));
    };
    add(QStringLiteral("fill"), m_filling == id ? tr("Back to normal size") : tr("Fill the window"), {}, [this, id] { fill(id); });
    menu->addSeparator();
    QStringList others;
    for (const Column& column : std::as_const(m_columns)) {
        for (const Place& at : column.panels) {
            if (at.id != id && isHere(at.id)) { others.append(at.id); }
        }
    }
    struct Way {
        const char* name;
        QString words;
        Side side;
    };
    const QString cannotMove = !m_filling.isEmpty() ? tr("go back to normal size first")
        : others.isEmpty()                          ? tr("no other panel")
                                                    : QString();
    for (const Way& way : {Way{"moveLeft", tr("Move left of"), Side::Left}, Way{"moveRight", tr("Move right of"), Side::Right},
                           Way{"moveAbove", tr("Move above"), Side::Above}, Way{"moveBelow", tr("Move below"), Side::Below}}) {
        if (!cannotMove.isEmpty()) {
            add(QString::fromLatin1(way.name), way.words, cannotMove, [] {});
            continue;
        }
        QMenu* const targets = menu->addMenu(way.words);
        targets->menuAction()->setObjectName(QString::fromLatin1(way.name));
        for (const QString& other : std::as_const(others)) {
            QAction* const action = targets->addAction(m_kinds.value(other).title);
            action->setObjectName(other);
            connect(action, &QAction::triggered, this, [this, id, other, side = way.side] { movePanel(id, other, side); });
        }
    }
    menu->addSeparator();
    struct Size {
        const char* name;
        QString words;
        Qt::Orientation direction;
        int by;
    };
    for (const Size& size : {Size{"wider", tr("Make wider"), Qt::Horizontal, kStep}, Size{"narrower", tr("Make narrower"), Qt::Horizontal, -kStep},
                             Size{"taller", tr("Make taller"), Qt::Vertical, kStep}, Size{"shorter", tr("Make shorter"), Qt::Vertical, -kStep}}) {
        add(QString::fromLatin1(size.name), size.words, resizeReason(id, size.direction, size.by),
            [this, id, direction = size.direction, by = size.by] { resizePanel(id, direction, by); });
    }
    menu->addSeparator();
    add(QStringLiteral("mainWindow"), tr("Show in the main window"), m_mainWindowTakes ? QString() : tr("not in this version yet"),
        [this, id] { emit sendToMainWindow(id); });
    add(QStringLiteral("close"), tr("Close panel"), {}, [this, id] { close(id); });
    return menu;
}

// ---- saving ---------------------------------------------------------------

QJsonObject PanelArea::arrangement() const
{
    QJsonArray columns;
    for (const Column& column : m_columns) {
        QJsonArray panels;
        for (const Place& at : column.panels) { panels.append(QJsonObject{{"id", at.id}, {"height", at.height}}); }
        QJsonObject json{{"width", column.width}, {"panels", panels}};
        if (column.tall != 1) { json.insert("tall", column.tall); }
        columns.append(json);
    }
    QJsonObject json{{"columns", columns}};
    if (m_wide != 1) { json.insert("wide", m_wide); }
    return json;
}

bool PanelArea::setArrangement(const QJsonObject& json)
{
    // A number that is there must be a good one.
    const auto read = [](const QJsonValue& value, double least, double most) -> std::optional<double> {
        const double number = value.toDouble(-1);
        return value.isDouble() && number >= least && number <= most ? std::optional<double>(number) : std::nullopt;
    };
    const auto longer = [&read](const QJsonObject& from, const char* name) {
        const QJsonValue value = from.value(QLatin1String(name));
        return value.isUndefined() ? std::optional<double>(1) : read(value, 1, kMostLonger);
    };
    const QJsonValue list = json.value("columns");
    const std::optional<double> wide = longer(json, "wide");
    if (!list.isArray() || !wide) { return false; }
    constexpr double kLeastShare = 1.0 / kMostShare;
    QVector<Column> columns;
    QSet<QString> ids;
    const QJsonArray all = list.toArray();
    for (const QJsonValue& entry : all) {
        const QJsonObject from = entry.toObject();
        const std::optional<double> width = read(from.value("width"), kLeastShare, kMostShare);
        const std::optional<double> tall = longer(from, "tall");
        const QJsonArray panels = from.value("panels").toArray();
        if (!width || !tall || panels.isEmpty()) { return false; }
        Column column{*width, *tall, {}};
        for (const QJsonValue& panel : panels) {
            const QString id = panel.toObject().value("id").toString();
            const std::optional<double> height = read(panel.toObject().value("height"), kLeastShare, kMostShare);
            if (id.isEmpty() || id.size() > kMostIdLength || ids.contains(id) || !height || ids.size() >= kMostPanels) {
                return false;
            }
            ids.insert(id);
            column.panels.append({id, *height});
        }
        columns.append(column);
    }
    m_columns = columns;
    m_wide = *wide;
    m_filling.clear();
    place();
    return true;
}

} // namespace NereusSDR
