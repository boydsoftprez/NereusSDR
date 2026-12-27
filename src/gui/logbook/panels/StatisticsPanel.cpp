// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Statistics panel of the station logbook.
#include "StatisticsPanel.h"

#include "core/GreatCircle.h"
#include "core/LogbookStore.h"
#include "core/SpotSourceHost.h"
#include "core/logbook/LogbookWorker.h"
#include "gui/logbook/BandColours.h"
#include "gui/logbook/CountryFlags.h"
#include "gui/logbook/FlowLayout.h"
#include "gui/logbook/LogChanger.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLook.h"
#include "models/logbook/LogbookAccess.h"

#include <QAbstractButton>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <optional>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

namespace {

constexpr int kSettleMs = 250;
constexpr int kEdge = 8;      // Around the tiles.
constexpr int kGap = 8;       // Between them.
constexpr int kInside = 10;   // Around what is in one.
constexpr int kFirstCountries = 10;
constexpr int kWide = 1000;   // From here the tiles stand as in a wide window,
constexpr int kMiddling = 600; // from here two beside each other, and below it one.

QString number(qint64 value) { return QLocale().toString(value); }

QColor trackTone() { return colour(Style::kInsetBorder, "raised"); }
QColor barTone() { return colour(Style::kBlueBg, "accent"); }

QColor faded(QColor tone, double strength)
{
    tone.setAlphaF(static_cast<float>(std::clamp(strength, 0.0, 1.0)));
    return tone;
}

QString nameOr(const QString& name) { return name.isEmpty() ? StatisticsPanel::tr("Not known") : name; }

QString modeWords(const QString& group)
{
    return group == u"PHONE" ? StatisticsPanel::tr("Phone") : group == u"DATA" ? StatisticsPanel::tr("Data") : nameOr(group);
}

QString howFar(double distance, bool miles)
{
    const QString value = number(std::llround(distance));
    return miles ? StatisticsPanel::tr("%1 mi").arg(value) : StatisticsPanel::tr("%1 km").arg(value);
}

} // namespace

// ---- charts ----------------------------------------------------------------

// A drawing whose parts each stand for some contacts and open them, with the
// mouse or with the arrow keys and Enter.
class StatisticsPanel::Chart : public QWidget {
public:
    struct Part {
        QRectF box;
        QColor tone; // Not valid when the chart draws the part itself.
        qint64 contacts{0};
        QString words; // What it is. How many contacts there are is said after it.
        QString more;  // And this after that.
        LogFilter filter;
    };

    Chart(const QString& name, QWidget* parent) : QWidget(parent)
    {
        setObjectName(name);
        setMouseTracking(true);
        setFocusPolicy(Qt::StrongFocus);
        QFont small = font();
        small.setPixelSize(12);
        setFont(small);
    }

    std::function<void(const LogFilter&)> open;
    std::function<void(const QRect&)> reveal; // Brings a part into view.

    virtual int heightFor(int width) const = 0;
    // Asked again when the figures or the size change.
    void place()
    {
        m_parts = parts(width());
        m_over = -1;
        if (m_at >= m_parts.size() || (m_at >= 0 && m_parts.at(m_at).contacts == 0)) { m_at = -1; }
        setEnabled(std::any_of(m_parts.cbegin(), m_parts.cend(), [](const Part& part) { return part.contacts > 0; }));
        update();
    }

protected:
    virtual QVector<Part> parts(int width) const = 0;
    virtual void paintWords(QPainter& p) = 0;
    const QVector<Part>& placed() const { return m_parts; }
    int over() const { return m_over; }

    static QString wordsOf(const Part& part) 
    {
        return part.words + u'\n' + contactsInWords(part.contacts) + (part.more.isEmpty() ? QString() : u'\n' + part.more);
    }

    void resizeEvent(QResizeEvent*) override { place(); }

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setFont(font());
        for (const Part& part : std::as_const(m_parts)) {
            if (part.tone.isValid()) { p.fillRect(part.box, part.tone); }
        }
        paintWords(p);
        const auto outline = [&](int which, const QColor& tone) {
            if (which < 0) { return; }
            p.setPen(tone);
            p.setBrush(Qt::NoBrush);
            p.drawRect(m_parts.at(which).box.adjusted(0.5, 0.5, -0.5, -0.5));
        };
        if (m_over >= 0 && m_parts.at(m_over).tone.isValid()) { outline(m_over, colour(Style::kTextPrimary, "text")); }
        if (hasFocus()) { outline(m_at, colour(Style::kAccent, "accent")); }
    }

    void mouseMoveEvent(QMouseEvent* event) override { hover(partAt(event->position())); }
    void leaveEvent(QEvent*) override { hover(-1); }
    void mousePressEvent(QMouseEvent* event) override { m_pressed = event->button() == Qt::LeftButton ? partAt(event->position()) : -1; }
    void mouseReleaseEvent(QMouseEvent* event) override
    {
        const int pressed = std::exchange(m_pressed, -1);
        if (event->button() != Qt::LeftButton || pressed < 0 || pressed != partAt(event->position())) { return; }
        goTo(pressed);
        use(pressed);
    }
    void focusInEvent(QFocusEvent* event) override
    {
        if (m_at < 0 && event->reason() != Qt::MouseFocusReason) { goTo(next(0, 0)); }
        update();
    }
    void focusOutEvent(QFocusEvent*) override { update(); }
    void keyPressEvent(QKeyEvent* event) override
    {
        int right = 0;
        int down = 0;
        switch (event->key()) {
        case Qt::Key_Left: right = -1; break;
        case Qt::Key_Right: right = 1; break;
        case Qt::Key_Up: down = -1; break;
        case Qt::Key_Down: down = 1; break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
        case Qt::Key_Space:
            if (m_at >= 0) { use(m_at); }
            return;
        default:
            QWidget::keyPressEvent(event);
            return;
        }
        const int to = next(right, down);
        if (to < 0) {
            QWidget::keyPressEvent(event);
            return;
        }
        goTo(to);
    }
    bool event(QEvent* event) override
    {
        if (event->type() != QEvent::ToolTip) { return QWidget::event(event); }
        const auto* const help = static_cast<QHelpEvent*>(event);
        const int which = partAt(help->pos());
        if (which < 0) {
            QToolTip::hideText();
        } else {
            QToolTip::showText(help->globalPos(), wordsOf(m_parts.at(which)).toHtmlEscaped().replace(u'\n', QStringLiteral("<br>")), this, m_parts.at(which).box.toAlignedRect());
        }
        return true;
    }

private:
    int partAt(const QPointF& at) const
    {
        for (int i = 0; i < m_parts.size(); ++i) {
            if (m_parts.at(i).box.contains(at)) { return i; }
        }
        return -1;
    }
    void hover(int which)
    {
        if (which == m_over) { return; }
        m_over = which;
        if (which >= 0 && m_parts.at(which).contacts > 0) {
            setCursor(Qt::PointingHandCursor);
        } else {
            unsetCursor();
        }
        update();
    }
    // The nearest part with contacts that way from the current one. The first
    // one when there is no current one.
    int next(int right, int down) const
    {
        int best = -1;
        double least = 0;
        for (int i = 0; i < m_parts.size(); ++i) {
            if (m_parts.at(i).contacts == 0) { continue; }
            if (m_at < 0) { return i; }
            const QPointF step = m_parts.at(i).box.center() - m_parts.at(m_at).box.center();
            const double along = step.x() * right + step.y() * down;
            const double aside = std::abs(step.x() * down) + std::abs(step.y() * right);
            if (along < 1) { continue; }
            const double away = along + 8 * aside; // Straight on before slantwise.
            if (best < 0 || away < least) {
                best = i;
                least = away;
            }
        }
        return best;
    }
    void goTo(int which)
    {
        if (which < 0) { return; }
        m_at = which;
        setAccessibleDescription(wordsOf(m_parts.at(which)).replace(u'\n', QStringLiteral(", ")));
        if (reveal) { reveal(m_parts.at(which).box.toAlignedRect()); }
        update();
    }
    void use(int which)
    {
        const Part part = m_parts.at(which); // Opening it may change the chart.
        if (part.contacts > 0 && open) { open(part.filter); }
    }

    QVector<Part> m_parts;
    int m_over{-1};
    int m_at{-1};
    int m_pressed{-1};
};

// A row for each band and a column for each hour.
class StatisticsPanel::Hours final : public Chart {
public:
    using Chart::Chart;
    void setHours(const StatisticsResult& result)
    {
        m_rows.clear();
        m_rows.append({tr("All"), colour(Style::kAccent, "accent"), result.hours});
        for (const StatisticsBandHours& band : result.bandHours) {
            m_rows.append({nameOr(band.band), bandColour(band.band), band.hours});
        }
        place();
    }
    int heightFor(int) const override { return kTop + kRow * static_cast<int>(m_rows.size()); }

protected:
    QVector<Part> parts(int width) const override
    {
        QVector<Part> out;
        const double left = names();
        const double wide = (width - left) / 24.0;
        const double gap = wide < 12 ? 1 : 2;
        for (qsizetype i = 0; i < m_rows.size(); ++i) {
            const Row& row = m_rows.at(i);
            qint64 most = 1;
            for (const StatisticsEntry& hour : row.hours) { most = std::max(most, hour.contacts); }
            for (qsizetype hour = 0; hour < row.hours.size(); ++hour) {
                const StatisticsEntry& entry = row.hours.at(hour);
                Part part;
                part.box = {left + hour * wide, double(kTop + i * kRow), wide - gap, kRow - 2.0};
                part.tone = entry.contacts == 0 ? trackTone() : faded(row.tone, 0.18 + 0.82 * entry.contacts / most);
                part.contacts = entry.contacts;
                const QString when = tr("%1:00 to %1:59 UTC").arg(hour, 2, 10, QLatin1Char('0'));
                part.words = i == 0 ? when : tr("%1, %2").arg(row.name, when);
                part.filter = entry.filter;
                out.append(part);
            }
        }
        return out;
    }
    void paintWords(QPainter& p) override
    {
        const double left = names();
        const double wide = (width() - left) / 24.0;
        const int every = 3 * wide >= p.fontMetrics().horizontalAdvance(QStringLiteral("00")) + 6 ? 3 : 6;
        p.setPen(colour(Style::kTextSecondary, "text-secondary"));
        for (int hour = 0; hour < 24; hour += every) {
            p.drawText(QRectF(left + hour * wide - 20, 0, wide + 40, kTop - 2), Qt::AlignCenter, QString::number(hour));
        }
        for (qsizetype i = 0; i < m_rows.size(); ++i) {
            p.setPen(i == 0 ? colour(Style::kTextPrimary, "text") : m_rows.at(i).tone);
            p.drawText(QRectF(0, kTop + i * kRow, left - 6, kRow - 2), Qt::AlignVCenter | Qt::AlignLeft, m_rows.at(i).name);
        }
    }

private:
    static constexpr int kTop = 18;
    static constexpr int kRow = 21;
    struct Row {
        QString name;
        QColor tone;
        QVector<StatisticsEntry> hours;
    };
    int names() const
    {
        int wide = 0;
        for (const Row& row : m_rows) { wide = std::max(wide, fontMetrics().horizontalAdvance(row.name)); }
        return wide + 10;
    }
    QVector<Row> m_rows;
};

// Every day of a year, a column for each week from Sunday. In two halves where
// the days would be too small to point at.
class StatisticsPanel::Calendar final : public Chart {
public:
    using Chart::Chart;
    void setYear(int year, const StatisticsResult& result)
    {
        m_year = year;
        m_days.clear();
        for (const StatisticsEntry& day : result.days) {
            const QDate date = QDate::fromString(day.name, Qt::ISODate);
            if (date.year() == year) { m_days.insert(date, day); }
        }
        place();
    }
    int heightFor(int width) const override
    {
        const Shape shape = shapeFor(width);
        return static_cast<int>(std::ceil(shape.halves * (kTop + 7 * shape.day))) + (shape.halves - 1) * kBetween;
    }

protected:
    QVector<Part> parts(int width) const override
    {
        QVector<Part> out;
        if (m_year == 0) { return out; }
        const Shape shape = shapeFor(width);
        qint64 most = 1;
        for (const StatisticsEntry& day : m_days) { most = std::max(most, day.contacts); }
        const QColor accent = colour(Style::kAccent, "accent");
        for (QDate date(m_year, 1, 1); date.year() == m_year; date = date.addDays(1)) {
            const auto found = m_days.constFind(date);
            Part part;
            part.box = {placeOf(date, shape), QSizeF(shape.day - shape.gap, shape.day - shape.gap)};
            part.contacts = found == m_days.cend() ? 0 : found->contacts;
            part.tone = part.contacts == 0 ? trackTone() : faded(accent, 0.25 + 0.75 * std::sqrt(double(part.contacts) / most));
            part.words = date.toString(Qt::ISODate);
            if (part.contacts > 0) { part.filter = found->filter; }
            out.append(part);
        }
        return out;
    }
    void paintWords(QPainter& p) override
    {
        if (m_year == 0) { return; }
        const Shape shape = shapeFor(width());
        p.setPen(colour(Style::kTextSecondary, "text-secondary"));
        for (int month = 1; month <= 12; ++month) {
            const QDate first(m_year, month, 1);
            const QPointF at = placeOf(first, shape);
            const double top = shape.halves == 2 && month > 6 ? kTop + 7 * shape.day + kBetween : 0;
            const QString name = QLocale().toString(first, QStringLiteral("MMM"));
            // December may start close to the end.
            const double wide = p.fontMetrics().horizontalAdvance(name) + 1;
            p.drawText(QRectF(std::min(at.x(), width() - wide), top, wide, kTop - 3), Qt::AlignVCenter | Qt::AlignLeft, name);
        }
    }

private:
    static constexpr int kTop = 18; // For the names of the months.
    static constexpr int kBetween = 8;
    static constexpr double kLeastDay = 9;
    struct Shape {
        int halves{1};
        double day{0}; // With the gap after it.
        double gap{2};
    };
    static int weekOf(const QDate& date, const QDate& first)
    {
        return static_cast<int>(first.daysTo(date) + first.dayOfWeek() % 7) / 7;
    }
    Shape shapeFor(int width) const
    {
        const int year = m_year == 0 ? 2000 : m_year;
        const QDate first(year, 1, 1);
        const QDate middle(year, 7, 1);
        const QDate last(year, 12, 31);
        Shape shape;
        shape.day = double(width) / (weekOf(last, first) + 1);
        if (shape.day < kLeastDay) {
            shape.halves = 2;
            shape.day = double(width) / (std::max(weekOf(middle.addDays(-1), first), weekOf(last, middle)) + 1);
        }
        shape.gap = shape.day < 12 ? 1 : 2;
        return shape;
    }
    QPointF placeOf(const QDate& date, const Shape& shape) const
    {
        const bool second = shape.halves == 2 && date.month() > 6;
        const QDate first(date.year(), second ? 7 : 1, 1);
        const double top = kTop + (second ? kTop + 7 * shape.day + kBetween : 0);
        return {weekOf(date, first) * shape.day, top + (date.dayOfWeek() % 7) * shape.day};
    }

    int m_year{0};
    QMap<QDate, StatisticsEntry> m_days;
};

// A row for each entry: its name, a bar or some words, and its number.
class StatisticsPanel::Bars final : public Chart {
public:
    struct Row {
        QString name;
        QColor nameTone; // The usual one when not valid.
        QVector<QPair<QColor, double>> bar; // One part after the other.
        double confirmed{0}; // A light strip at the foot of the bar.
        QString middle; // In place of a bar.
        QString country; // The name, or the end of the middle, that a flag goes before.
        QString value;
        qint64 contacts{0};
        QString words, more; // As Chart::Part has them.
        LogFilter filter;
    };
    using Chart::Chart;
    void setRows(const QVector<Row>& rows)
    {
        m_rows = rows;
        place();
    }
    int heightFor(int) const override { return kRow * static_cast<int>(m_rows.size()); }

protected:
    QVector<Part> parts(int width) const override
    {
        QVector<Part> out;
        for (qsizetype i = 0; i < m_rows.size(); ++i) {
            const Row& row = m_rows.at(i);
            out.append({QRectF(0, i * kRow, width, kRow), {}, row.contacts, row.words, row.more, row.filter});
        }
        return out;
    }
    void paintWords(QPainter& p) override
    {
        int names = 0;
        int values = 0;
        double most = 0;
        for (const Row& row : std::as_const(m_rows)) {
            names = std::max(names, p.fontMetrics().horizontalAdvance(row.name));
            values = std::max(values, p.fontMetrics().horizontalAdvance(row.value));
            double all = 0;
            for (const auto& part : row.bar) { all += part.second; }
            most = std::max(most, all);
        }
        names = std::min(names + 2, width() / 2);
        if (std::any_of(m_rows.cbegin(), m_rows.cend(), [](const Row& row) { return !row.country.isEmpty() && row.middle.isEmpty(); })) {
            names += CountryFlags::kRoom;
        }
        const double left = names + 10;
        const double room = std::max(0.0, width() - left - values - 12);
        for (qsizetype i = 0; i < m_rows.size(); ++i) {
            const Row& row = m_rows.at(i);
            const QRectF line(0, i * kRow, width(), kRow);
            const QColor words = row.contacts == 0 ? colour(Style::kTextSecondary, "text-secondary") : colour(Style::kTextPrimary, "text");
            if (over() == i && row.contacts > 0) { p.fillRect(line, trackTone()); }
            p.setPen(row.nameTone.isValid() ? row.nameTone : words);
            QRect named(2, static_cast<int>(line.top()), names, kRow);
            if (row.middle.isEmpty()) { named = CountryFlags::drawBeside(&p, named, row.country, p.fontMetrics()); }
            p.drawText(named, Qt::AlignVCenter | Qt::AlignLeft, p.fontMetrics().elidedText(row.name, Qt::ElideRight, named.width()));
            p.setPen(words);
            p.drawText(line.adjusted(0, 0, -2, 0), Qt::AlignVCenter | Qt::AlignRight, row.value);
            if (!row.middle.isEmpty()) {
                QRect rest(static_cast<int>(left), static_cast<int>(line.top()), static_cast<int>(room), kRow);
                QString shown = row.middle;
                const QString before = shown.chopped(shown.endsWith(row.country) ? row.country.size() : 0);
                if (const int wide = p.fontMetrics().horizontalAdvance(before); !row.country.isEmpty() && wide < rest.width()) {
                    p.drawText(rest, Qt::AlignVCenter | Qt::AlignLeft, before);
                    rest = CountryFlags::drawBeside(&p, rest.adjusted(wide, 0, 0, 0), row.country, p.fontMetrics());
                    shown = row.country;
                }
                p.drawText(rest, Qt::AlignVCenter | Qt::AlignLeft, p.fontMetrics().elidedText(shown, Qt::ElideRight, rest.width()));
                continue;
            }
            const QRectF track(left, line.top() + (kRow - kBar) / 2.0, room, kBar);
            p.fillRect(track, over() == i ? colour(Style::kBorder, "border") : trackTone());
            if (most <= 0) { continue; }
            double x = left;
            for (const auto& [tone, much] : row.bar) {
                // One contact beside a band of thousands is still to be seen.
                const double wide = much > 0 ? std::max(row.bar.size() == 1 ? 2.0 : 0.0, room * much / most) : 0;
                p.fillRect(QRectF(x, track.top(), wide, kBar), tone);
                x += wide;
            }
            if (row.confirmed > 0) {
                p.fillRect(QRectF(left, track.bottom() - 4, std::max(2.0, room * row.confirmed / most), 4), QColor(255, 255, 255, 140));
            }
        }
    }

private:
    static constexpr int kRow = 21;
    static constexpr int kBar = 11;
    QVector<Row> m_rows;
};

// A large number with what it counts under it.
class StatisticsPanel::Figure final : public QAbstractButton {
public:
    Figure(const QString& name, const QString& value, const QString& means, qint64 contacts, QWidget* parent)
        : QAbstractButton(parent), m_value(value), m_means(means)
    {
        setObjectName(name);
        setEnabled(contacts > 0);
        setText(value);
        setAccessibleName(tr("%1 %2").arg(value, means));
        if (contacts > 0) {
            setCursor(Qt::PointingHandCursor);
            setToolTip(contacts == 1 ? tr("Opens this contact in the Log panel") : tr("Opens these contacts in the Log panel"));
        }
    }
    QSize sizeHint() const override
    {
        const QFontMetrics big(fontOf(true));
        const QFontMetrics small(fontOf(false));
        return {std::max(big.horizontalAdvance(m_value), small.horizontalAdvance(m_means)) + 6, big.height() + small.height() + 4};
    }
    QSize minimumSizeHint() const override { return {40, sizeHint().height()}; }

protected:
    void enterEvent(QEnterEvent*) override { update(); }
    void leaveEvent(QEvent*) override { update(); }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setFont(fontOf(true));
        const int tall = p.fontMetrics().height();
        const bool lit = isEnabled() && underMouse();
        p.setPen(lit ? colour(Style::kAccent, "accent") : colour(Style::kTextPrimary, "text"));
        p.drawText(QRect(2, 1, width() - 4, tall), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(m_value, Qt::ElideRight, width() - 4));
        p.setFont(fontOf(false));
        p.setPen(colour(lit ? Style::kTextPrimary : Style::kTextSecondary, lit ? "text" : "text-secondary"));
        p.drawText(QRect(2, tall + 1, width() - 4, height() - tall - 2), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(m_means, Qt::ElideRight, width() - 4));
        if (hasFocus()) {
            p.setPen(colour(Style::kAccent, "accent"));
            p.drawRect(rect().adjusted(0, 0, -1, -1));
        }
    }

private:
    QFont fontOf(bool large) const
    {
        QFont out = font();
        out.setPixelSize(large ? 24 : 12);
        out.setWeight(large ? QFont::DemiBold : QFont::Normal);
        return out;
    }
    const QString m_value;
    const QString m_means;
};

// A frame with a heading, one chart, and a line or a button under it.
class StatisticsPanel::Tile final : public QFrame {
public:
    Tile(const QString& name, const QString& heading, QWidget* parent) : QFrame(parent)
    {
        setObjectName(name);
        setStyleSheet(WorkspacePreview::lookQss(
            QStringLiteral("QFrame#%1 { background: transparent; border: 1px solid %2; border-radius: 4px; }")
                .arg(name, Style::kBorderSubtle), this));
        if (heading.isEmpty()) { return; }
        m_heading = makeLabel(name + QStringLiteral("Heading"), 13, Style::kTextPrimary, this, true);
        m_heading->setWordWrap(true);
        m_heading->setText(heading);
    }
    void setChart(Chart* chart) { m_chart = chart; }
    void setBody(QWidget* body) { m_body = body; } // Its layout knows its height for a width.
    void setBeside(QWidget* beside) // To the right of the heading, which then has one line.
    {
        m_beside = beside;
        m_heading->setWordWrap(false);
    }
    void setFoot(QWidget* foot) { m_foot = foot; }
    QLabel* note()
    {
        if (!m_note) {
            m_note = makeLabel(objectName() + QStringLiteral("Note"), 12, Style::kTextSecondary, this);
            m_note->setWordWrap(true);
            m_note->hide();
        }
        return m_note;
    }
    // Puts everything in place for that width and returns the height it takes.
    int place(int width)
    {
        const int room = width - 2 * kInside;
        int y = kInside;
        if (m_heading) {
            const int tall = m_beside ? std::max(m_heading->sizeHint().height(), m_beside->sizeHint().height())
                                      : m_heading->heightForWidth(room);
            const int wide = m_beside ? std::min(room, m_heading->sizeHint().width()) : room;
            m_heading->setGeometry(kInside, y, wide, tall);
            if (m_beside) {
                m_beside->setGeometry(kInside + wide + 8, y, std::max(0, std::min(room - wide - 8, m_beside->sizeHint().width())), tall);
            }
            y += tall + 8;
        }
        const auto put = [&](QWidget* widget, int wide, int tall, int gap) {
            if (!widget || widget->isHidden()) { return; }
            y += gap;
            widget->setGeometry(kInside, y, wide, tall);
            y += tall;
        };
        put(m_body, room, m_body ? m_body->layout()->heightForWidth(room) : 0, 0);
        put(m_chart, room, m_chart ? m_chart->heightFor(room) : 0, 0);
        put(m_note, room, m_note ? m_note->heightForWidth(room) : 0, m_body || (m_chart && !m_chart->isHidden()) ? 6 : 0);
        put(m_foot, m_foot ? std::min(room, m_foot->sizeHint().width()) : 0, m_foot ? m_foot->sizeHint().height() : 0, 8);
        return y + kInside;
    }

private:
    QLabel* m_heading{nullptr};
    QWidget* m_beside{nullptr};
    QWidget* m_body{nullptr};
    Chart* m_chart{nullptr};
    QLabel* m_note{nullptr};
    QWidget* m_foot{nullptr};
};

// One count of the log on its way.
struct StatisticsPanel::Count {
    std::atomic<bool> dropped{false};
    QPointer<LogbookWorker> log;
    StatisticsResult result; // Only the log's thread uses it until it is done.
    int part{0};
};

// ---- the panel -------------------------------------------------------------

StatisticsPanel::StatisticsPanel(LogbookAccess* logbook, QWidget* parent) : LogbookPanel(parent), m_logbook(logbook)
{
    setObjectName(QStringLiteral("logbookStatistics"));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);

    m_strip = new QWidget(this);
    m_strip->setObjectName(QStringLiteral("statsStrip"));
    auto* across = new QHBoxLayout(m_strip);
    across->setContentsMargins(kEdge + 2, 6, kEdge, 0);
    m_stripWords = makeLabel(QStringLiteral("statsStripWords"), 12, Style::kTextSecondary, m_strip);
    m_stripWords->setWordWrap(true);
    across->addWidget(m_stripWords, 1);
    QPushButton* const whole = makeButton(QStringLiteral("statsWholeLog"), tr("Show the whole log"), m_strip);
    across->addWidget(whole, 0, Qt::AlignVCenter);
    connect(whole, &QPushButton::clicked, this, &StatisticsPanel::showWholeLog);
    m_strip->hide();
    column->addWidget(m_strip);

    m_empty = makeLabel(QStringLiteral("statsEmpty"), 14, Style::kTextSecondary, this);
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setWordWrap(true);
    m_empty->setContentsMargins(12, 12, 12, 12);
    m_empty->hide();
    column->addWidget(m_empty, 1);

    m_scroll = new QScrollArea(this);
    m_scroll->setObjectName(QStringLiteral("statsScroll"));
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setFocusPolicy(Qt::NoFocus);
    m_scroll->setStyleSheet(QStringLiteral("QScrollArea#statsScroll, QWidget#statsBoard { background: transparent; }"));
    m_board = new QWidget;
    m_board->setObjectName(QStringLiteral("statsBoard"));
    m_scroll->setWidget(m_board);
    m_scroll->hide(); // Until something was counted.
    column->addWidget(m_scroll, 1);

    const auto tile = [this](const char* name, const QString& heading) {
        return new Tile(QString::fromLatin1(name), heading, m_board);
    };
    const auto wire = [this](auto* chart, Tile* in, const QString& name) {
        chart->setAccessibleName(name);
        chart->open = [this](const LogFilter& filter) { emit contactsWanted(filter); };
        chart->reveal = [this, chart](const QRect& box) {
            const QPoint at = chart->mapTo(m_board, box.center());
            m_scroll->ensureVisible(at.x(), at.y(), 0, box.height() / 2 + kGap);
        };
        in->setChart(chart);
        return chart;
    };
    m_figuresTile = tile("statsFigures", {});
    m_figures = new QWidget(m_figuresTile);
    m_figures->setLayout(new FlowLayout(m_figures, 20));
    m_figuresTile->setBody(m_figures);
    m_countsWords = m_figuresTile->note();

    m_hoursTile = tile("statsHoursTile", tr("When each band opens for you (UTC hour)"));
    m_hours = wire(new Hours(QStringLiteral("statsHours"), m_hoursTile), m_hoursTile, tr("Contacts by band and hour"));

    m_bandsTile = tile("statsBandsTile", tr("Bands"));
    QLabel* const strip = makeLabel(QStringLiteral("statsBandsHint"), 12, Style::kTextSecondary, m_bandsTile);
    strip->setText(tr("Light strip: confirmed"));
    m_bandsTile->setBeside(strip);
    m_bands = wire(new Bars(QStringLiteral("statsBands"), m_bandsTile), m_bandsTile, tr("Contacts by band"));

    m_calendarTile = tile("statsDaysTile", tr("Every day of"));
    m_years = new QComboBox(m_calendarTile);
    m_years->setObjectName(QStringLiteral("statsYear"));
    m_years->setAccessibleName(tr("Year"));
    m_years->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kComboStyle), m_years));
    m_calendarTile->setBeside(m_years);
    m_calendar = wire(new Calendar(QStringLiteral("statsDays"), m_calendarTile), m_calendarTile, tr("Contacts by day"));
    connect(m_years, &QComboBox::activated, this, [this] {
        m_year = m_years->currentText();
        showDays();
        arrange();
    });

    m_yearsTile = tile("statsYearsTile", tr("By year"));
    m_byYear = wire(new Bars(QStringLiteral("statsYears"), m_yearsTile), m_yearsTile, tr("Contacts by year"));
    m_modesTile = tile("statsModesTile", tr("Modes"));
    m_modes = wire(new Bars(QStringLiteral("statsModes"), m_modesTile), m_modesTile, tr("Contacts by mode"));
    m_countriesTile = tile("statsCountriesTile", tr("Countries"));
    m_countries = wire(new Bars(QStringLiteral("statsCountries"), m_countriesTile), m_countriesTile, tr("Contacts by country"));
    m_moreCountries = makeButton(QStringLiteral("statsMoreCountries"), {}, m_countriesTile);
    m_countriesTile->setFoot(m_moreCountries);
    connect(m_moreCountries, &QPushButton::clicked, this, [this] {
        m_allCountries = !m_allCountries;
        showCountries();
        arrange();
    });
    m_distancesTile = tile("statsDistancesTile", tr("Distance"));
    m_distances = wire(new Bars(QStringLiteral("statsDistances"), m_distancesTile), m_distancesTile, tr("Contacts by distance"));
    m_farthestTile = tile("statsFarthestTile", tr("Farthest on each band"));
    m_farthest = wire(new Bars(QStringLiteral("statsFarthest"), m_farthestTile), m_farthestTile, tr("Farthest contact on each band"));
    for (Tile* const one : {m_distancesTile, m_farthestTile}) {
        one->note()->setText(tr("Distances need your grid square. Enter it in Tools > Spot Hub, Settings."));
    }

    m_changedTimer.setInterval(kSettleMs);
    m_changedTimer.setSingleShot(true);
    connect(&m_changedTimer, &QTimer::timeout, this, &StatisticsPanel::load);
    if (logbook) {
        const auto changed = [this] {
            if (isVisible() && !m_changedTimer.isActive()) { m_changedTimer.start(); }
        };
        connect(logbook, &LogbookAccess::changed, this, changed);
        connect(logbook, &LogbookAccess::stateChanged, this, changed);
    }
}

StatisticsPanel::~StatisticsPanel()
{
    if (m_counting) { m_counting->dropped = true; }
}

QString StatisticsPanel::title() const { return LogbookLayouts::panelTitle(id()); }

void StatisticsPanel::showEvent(QShowEvent* event)
{
    LogbookPanel::showEvent(event);
    load();
}

void StatisticsPanel::hideEvent(QHideEvent* event)
{
    m_changedTimer.stop();
    if (m_counting) { m_counting->dropped = true; }
    m_counting.reset();
    LogbookPanel::hideEvent(event);
}

void StatisticsPanel::resizeEvent(QResizeEvent* event)
{
    LogbookPanel::resizeEvent(event);
    layout()->activate(); // So that the scroll area has its new size.
    arrange();
}

void StatisticsPanel::showContacts(const LogFilter& filter)
{
    m_filter = filter;
    if (m_counting) { m_counting->dropped = true; }
    m_counting.reset();
    if (isVisible()) { load(); }
}

void StatisticsPanel::showWholeLog()
{
    showContacts({});
    emit filterChosen({});
}

void StatisticsPanel::load()
{
    m_changedTimer.stop();
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        StatisticsResult none;
        none.problem = tr("There is no logbook to show.");
        take(none);
        return;
    }
    if (m_counting && m_counting->log == log) {
        m_again = true;
        return;
    }
    if (m_counting) { m_counting->dropped = true; }
    m_again = false;
    const auto count = std::make_shared<Count>();
    m_counting = count;
    count->log = log;
    const StatisticsHome home{SpotSourceHost::freedvGridSquare(), QLocale().measurementSystem() != QLocale::MetricSystem};
    log->inBatches(this, [count, home, filter = m_filter](LogbookStore& store) {
        return !count->dropped && statisticsPart(store, filter, home, count->part++, count->result);
    }, [this, count] {
        if (count != m_counting) { return; } // The filter has changed since.
        m_counting.reset();
        take(count->result);
        if (m_again) { load(); }
    });
}

void StatisticsPanel::take(const StatisticsResult& result)
{
    m_result = result;
    const bool filtered = m_filter.toJson() != LogFilter().toJson();
    const bool any = result.problem.isEmpty() && result.all.contacts > 0;
    setWords(m_empty, !result.problem.isEmpty() ? result.problem
                      : filtered               ? tr("No contacts match the filters of the Log panel.")
                                               : tr("No contacts"));
    m_empty->setVisible(!any);
    m_scroll->setVisible(any);
    m_strip->setVisible(filtered);
    setWords(m_stripWords, !any ? QString()
                           : result.all.contacts == 1
                               ? tr("Only the 1 contact found by the filters of the Log panel.")
                               : tr("Only the %1 contacts found by the filters of the Log panel.").arg(number(result.all.contacts)));
    if (!any) { return; }

    // The figures.
    for (QWidget* const old : m_figures->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        m_figures->layout()->removeWidget(old);
        old->hide();
        old->setParent(nullptr);
        old->deleteLater(); // One of them may be the one that was clicked.
    }
    const auto figure = [this](const char* name, const QString& value, const QString& means, qint64 contacts, const LogFilter& filter) {
        auto* const one = new Figure(QString::fromLatin1(name), value, means, contacts, m_figures);
        connect(one, &QAbstractButton::clicked, this, [this, filter] { emit contactsWanted(filter); });
        m_figures->layout()->addWidget(one);
        one->show();
    };
    const qint64 all = result.all.contacts;
    figure("statsAll", number(all), all == 1 ? tr("contact") : tr("contacts"), all, result.all.filter);
    const int share = static_cast<int>(std::lround(100.0 * result.confirmed.contacts / all));
    figure("statsConfirmed", tr("%1 (%2%)").arg(number(result.confirmed.contacts)).arg(share), tr("confirmed"),
           result.confirmed.contacts, result.confirmed.filter);
    if (result.farthest) {
        figure("statsFarthestOne", howFar(result.farthest->distance, result.home.miles),
               tr("farthest, %1").arg(result.farthest->callsign), 1, result.farthest->filter);
    }
    if (const StatisticsEntry* const best = result.bestDay()) {
        figure("statsBestDay", number(best->contacts), tr("best day, %1").arg(best->name), best->contacts, best->filter);
    }
    const auto many = [](qint64 count, const QString& one, const QString& several) {
        return count == 1 ? one : several.arg(number(count));
    };
    setWords(m_countsWords, tr("With %1 in %2 and %3.")
        .arg(many(result.stations, tr("1 callsign"), tr("%1 callsigns")),
             many(result.countriesWorked, tr("1 country"), tr("%1 countries")),
             many(result.gridSquares, tr("1 grid square"), tr("%1 grid squares"))));
    m_countsWords->show();

    // The charts.
    m_hours->setHours(result);
    const auto plain = [](const StatisticsEntry& entry, const QString& name, const QColor& tone) {
        Bars::Row row;
        row.name = name;
        row.bar = {{tone, double(entry.contacts)}};
        row.value = number(entry.contacts);
        row.contacts = entry.contacts;
        row.words = name;
        row.filter = entry.filter;
        return row;
    };
    QVector<Bars::Row> rows;
    for (const StatisticsEntry& band : result.bands) {
        Bars::Row row = plain(band, nameOr(band.name), bandColour(band.name));
        row.confirmed = double(band.confirmed);
        row.more = tr("%1 confirmed").arg(number(band.confirmed));
        rows.append(row);
    }
    m_bands->setRows(rows);
    rows.clear();
    for (const StatisticsYear& year : result.years) {
        Bars::Row row = plain(year, year.name, {});
        row.bar.clear();
        for (const auto& [band, contacts] : year.bands) { row.bar.append({bandColour(band), double(contacts)}); }
        rows.append(row);
    }
    m_byYear->setRows(rows);
    rows.clear();
    for (const StatisticsEntry& mode : result.modes) { rows.append(plain(mode, modeWords(mode.name), barTone())); }
    m_modes->setRows(rows);
    rows.clear();
    const bool measured = GreatCircle::fromMaidenhead(result.home.grid) || result.farthest; // Some contacts say where they were made.
    for (const StatisticsDistance& group : result.distances) {
        const LogDistance& range = group.range;
        // Nothing is said about a detail that no contact is without.
        if (range.unknown && group.contacts == 0) { continue; }
        rows.append(plain(group, range.unknown ? tr("Not known") : distanceInWords(range), barTone()));
    }
    m_distances->setRows(rows);
    m_distances->setVisible(measured);
    m_distancesTile->note()->setVisible(!measured);
    rows.clear();
    for (const FarthestContact& contact : result.farthestOnBand) {
        Bars::Row row;
        row.name = contact.band;
        row.nameTone = bandColour(contact.band);
        row.middle = contact.country.isEmpty() ? contact.callsign : tr("%1, %2").arg(contact.callsign, contact.country);
        row.country = contact.country;
        row.value = howFar(contact.distance, result.home.miles);
        row.contacts = 1;
        row.words = tr("%1 on %2").arg(row.middle, contact.band) + QStringLiteral("\n")
            + contact.at.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")) + QStringLiteral(" UTC\n") + row.value;
        row.filter = contact.filter;
        rows.append(row);
    }
    m_farthest->setRows(rows);
    m_farthest->setVisible(!rows.isEmpty());
    m_farthestTile->note()->setText(measured ? tr("None of these contacts has a grid square.") : m_distancesTile->note()->text());
    m_farthestTile->note()->setVisible(rows.isEmpty());
    showCountries();

    const QSignalBlocker quiet(m_years);
    m_years->clear();
    for (const StatisticsYear& year : result.years) { m_years->addItem(year.name); }
    const int at = m_years->findText(m_year);
    m_years->setCurrentIndex(at >= 0 ? at : m_years->count() - 1);
    showDays();
    layout()->activate();
    arrange();
}

void StatisticsPanel::showDays()
{
    m_calendar->setYear(m_years->currentText().toInt(), m_result);
}

void StatisticsPanel::showCountries()
{
    QVector<Bars::Row> rows;
    const qsizetype all = m_result.countries.size();
    qsizetype shown = 0;
    for (const StatisticsEntry& country : std::as_const(m_result.countries)) {
        // What is not known is the last one, and always said.
        if (!m_allCountries && all > kFirstCountries + 1 && shown >= kFirstCountries && !country.name.isEmpty()) { continue; }
        ++shown;
        Bars::Row row;
        row.name = nameOr(country.name);
        row.country = country.name;
        row.bar = {{barTone(), double(country.contacts)}};
        row.value = number(country.contacts);
        row.contacts = country.contacts;
        row.words = row.name;
        row.filter = country.filter;
        rows.append(row);
    }
    m_countries->setRows(rows);
    m_moreCountries->setText(m_allCountries ? tr("Show the first %1").arg(kFirstCountries)
                                            : tr("Show all %1").arg(m_result.countriesWorked));
    m_moreCountries->setVisible(all > kFirstCountries + 1);
}

void StatisticsPanel::arrange()
{
    if (m_scroll->isHidden()) { return; }
    struct Place {
        Tile* tile;
        int share;
    };
    using Rows = QVector<QVector<Place>>;
    const auto rowsFor = [this](int width) -> Rows {
        if (width >= kWide) {
            return {{{m_figuresTile, 12}}, {{m_hoursTile, 7}, {m_bandsTile, 5}}, {{m_calendarTile, 8}, {m_yearsTile, 4}},
                    {{m_modesTile, 3}, {m_countriesTile, 3}, {m_distancesTile, 3}, {m_farthestTile, 3}}};
        }
        if (width >= kMiddling) {
            return {{{m_figuresTile, 12}}, {{m_hoursTile, 12}}, {{m_bandsTile, 6}, {m_yearsTile, 6}}, {{m_calendarTile, 12}},
                    {{m_modesTile, 6}, {m_distancesTile, 6}}, {{m_countriesTile, 6}, {m_farthestTile, 6}}};
        }
        Rows rows;
        for (Tile* const tile : {m_figuresTile, m_hoursTile, m_bandsTile, m_calendarTile, m_yearsTile, m_modesTile, m_countriesTile,
                                 m_distancesTile, m_farthestTile}) {
            rows.append({{tile, 12}});
        }
        return rows;
    };
    const auto place = [&](int width) {
        int y = kEdge;
        const int room = width - 2 * kEdge;
        for (QVector<Place> row : rowsFor(width)) {
            row.removeIf([](const Place& one) { return one.tile->isHidden(); });
            if (row.isEmpty()) { continue; }
            int shares = 0;
            for (const Place& one : std::as_const(row)) { shares += one.share; }
            const int wide = room - kGap * static_cast<int>(row.size() - 1);
            int tall = 0;
            int before = 0;
            QVector<QRect> boxes;
            for (const Place& one : std::as_const(row)) {
                const int left = wide * before / shares;
                before += one.share;
                const QRect box(kEdge + left + kGap * static_cast<int>(boxes.size()), y, wide * before / shares - left, 0);
                boxes.append(box);
                tall = std::max(tall, one.tile->place(box.width()));
            }
            for (qsizetype i = 0; i < row.size(); ++i) {
                boxes[i].setHeight(tall);
                row.at(i).tile->setGeometry(boxes.at(i));
            }
            y += tall + kGap;
        }
        return y - kGap + kEdge;
    };
    // Whether there is a scroll bar is decided here, once: its own width must
    // not be what makes it needed.
    const QSize room = m_scroll->size();
    int height = place(room.width());
    const bool bar = height > room.height();
    m_scroll->setVerticalScrollBarPolicy(bar ? Qt::ScrollBarAlwaysOn : Qt::ScrollBarAlwaysOff);
    int width = room.width();
    if (bar) {
        width = m_scroll->viewport()->width();
        height = place(width);
    }
    m_board->resize(width, height);
}

} // namespace NereusSDR
