// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original timeline of the station log.
#include "LogDateBar.h"

#include "BandColours.h"
#include "LogChanger.h"
#include "LogbookLook.h"

#include <QHash>
#include <QHelpEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

LogDateBar::LogDateBar(QWidget* parent) : QWidget(parent)
{
    setFixedHeight(kHeight);
    setCursor(Qt::CrossCursor);
    setAccessibleName(tr("Contacts by month. The dates can be typed under Filters"));
}

void LogDateBar::setMonths(const QVector<LogChoices::Month>& months)
{
    m_months = months;
    m_first = months.isEmpty() ? 0 : months.first().month / 12 * 12;
    m_last = months.isEmpty() ? -1 : months.last().month / 12 * 12 + 11;
    QHash<int, qint64> tall;
    m_most = 0;
    for (const LogChoices::Month& month : months) { m_most = std::max(m_most, tall[month.month] += month.contacts); }
    update();
}

void LogDateBar::setPicked(const QDate& from, const QDate& to)
{
    m_from = from;
    m_to = to;
    update();
}

double LogDateBar::xOf(int month) const { return (month - m_first) * double(width()) / (m_last - m_first + 1); }

int LogDateBar::monthAt(double x) const
{
    return std::clamp(m_first + static_cast<int>(x * (m_last - m_first + 1) / std::max(1, width())), m_first, m_last);
}

void LogDateBar::paintEvent(QPaintEvent*)
{
    using namespace LogbookLook;
    QPainter p(this);
    p.setPen(colour(Style::kBorder, "border"));
    p.drawLine(0, 0, width(), 0);
    if (m_last < m_first) { return; }
    const int foot = height() - kYears;

    // What is picked, or is being picked.
    const auto numberOf = [](const QDate& date) { return date.year() * 12 + date.month() - 1; };
    int from = m_from.isValid() ? numberOf(m_from) : m_first;
    int to = m_to.isValid() ? numberOf(m_to) : m_last;
    const bool dragging = m_pressed >= 0 && m_dragged >= 0;
    if (dragging) {
        from = std::min(m_pressed, m_dragged);
        to = std::max(m_pressed, m_dragged);
    }
    if (dragging || m_from.isValid() || m_to.isValid()) {
        QColor tone = colour(Style::kAccent, "accent");
        tone.setAlpha(60);
        const double left = std::clamp(xOf(from), 0.0, double(width()));
        const double right = std::clamp(xOf(to + 1), 0.0, double(width()));
        p.fillRect(QRectF(left, 1, std::max(2.0, right - left), foot - 1), tone);
    }

    QFont small = font();
    small.setPixelSize(11);
    p.setFont(small);
    const double year = xOf(m_first + 12);
    const int every = std::max(1, static_cast<int>(std::ceil((p.fontMetrics().horizontalAdvance(QStringLiteral("0000")) + 8) / year)));
    for (int month = m_first; month <= m_last; month += 12) {
        if ((month - m_first) / 12 % every != 0) { continue; }
        p.setPen(colour(Style::kBorderSubtle, "border-subtle"));
        p.drawLine(QPointF(xOf(month), 1), QPointF(xOf(month), height()));
        p.setPen(colour(Style::kTextSecondary, "text-secondary"));
        p.drawText(QRectF(xOf(month) + 3, foot, 60, kYears), Qt::AlignLeft | Qt::AlignVCenter, QString::number(month / 12));
    }

    const double wide = std::max(1.0, xOf(m_first + 1) - 1);
    double top = foot;
    int last = -1;
    for (const LogChoices::Month& part : m_months) {
        if (part.month != last) { top = foot; }
        last = part.month;
        const double tall = double(foot - 6) * part.contacts / std::max<qint64>(1, m_most);
        // One contact beside a month of hundreds is still to be seen.
        const double shown = top == foot ? std::max(1.0, tall) : tall;
        p.fillRect(QRectF(xOf(part.month), top - shown, wide, shown), bandColour(part.band));
        top -= shown;
    }
}

void LogDateBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || m_last < m_first) { return; }
    m_pressed = monthAt(event->position().x());
    m_dragged = -1;
}

void LogDateBar::mouseMoveEvent(QMouseEvent* event)
{
    if (m_pressed < 0) { return; }
    const int month = monthAt(event->position().x());
    if (m_dragged < 0 && month == m_pressed) { return; }
    m_dragged = month;
    update();
}

void LogDateBar::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || m_pressed < 0) { return; }
    int from = std::min(m_pressed, m_dragged);
    int to = std::max(m_pressed, m_dragged);
    if (m_dragged < 0) {
        const bool year = event->position().y() >= height() - kYears;
        from = year ? m_pressed / 12 * 12 : m_pressed;
        to = year ? from + 11 : m_pressed;
    }
    m_pressed = -1;
    m_dragged = -1;
    const QDate last(to / 12, to % 12 + 1, 1);
    emit picked(QDate(from / 12, from % 12 + 1, 1), last.addDays(last.daysInMonth() - 1));
    update();
}

bool LogDateBar::event(QEvent* event)
{
    if (event->type() != QEvent::ToolTip || m_last < m_first) { return QWidget::event(event); }
    const auto* const help = static_cast<QHelpEvent*>(event);
    const int month = monthAt(help->pos().x());
    qint64 count = 0;
    for (const LogChoices::Month& part : m_months) { count += part.month == month ? part.contacts : 0; }
    QToolTip::showText(help->globalPos(),
                       tr("%1: %2").arg(QLocale().toString(QDate(month / 12, month % 12 + 1, 1), QStringLiteral("MMMM yyyy")),
                                        contactsInWords(count)), this);
    return true;
}

} // namespace NereusSDR
