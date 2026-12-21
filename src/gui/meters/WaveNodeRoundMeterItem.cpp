#include "WaveNodeRoundMeterItem.h"

#include <QFont>
#include <QPainter>
#include <QtMath>
#include <algorithm>

namespace NereusSDR {

WaveNodeRoundMeterItem::WaveNodeRoundMeterItem(QObject* parent)
    : MeterItem(parent)
{
}

void WaveNodeRoundMeterItem::setSecondaryValue(int index, double value)
{
    // MMIO variable 2 (reflected power) and 3 (SWR).
    if (index == 1) { m_ref = value; }
    else if (index == 2) { m_swr = std::max(1.0, value); }
}

QString WaveNodeRoundMeterItem::serialize() const
{
    return QStringLiteral("WAVENODEROUND|%1|%2").arg(MeterItem::serialize()).arg(m_sensor);
}

bool WaveNodeRoundMeterItem::deserialize(const QString& data)
{
    const QStringList parts = data.split(QLatin1Char('|'));
    if (parts.size() < 8 || parts[0] != QLatin1String("WAVENODEROUND")) {
        return false;
    }
    if (!MeterItem::deserialize(parts.mid(1, 6).join(QLatin1Char('|')))) {
        return false;
    }
    bool ok = false;
    const int sensor = parts[7].toInt(&ok);
    if (ok) { m_sensor = sensor == 1 ? 1 : 0; }
    return true;
}

void WaveNodeRoundMeterItem::paint(QPainter& p, int widgetW, int widgetH)
{
    const QRect rect = pixelRect(widgetW, widgetH);
    if (rect.width() < 20 || rect.height() < 20) { return; }

    const double maxWatts = m_sensor == 0 ? 50.0 : 1500.0;
    const double fwd = std::max(0.0, value());
    const double ref = std::max(0.0, m_ref);
    const double swr = std::max(1.0, m_swr);
    const QPointF c(rect.center().x(), rect.top() + rect.height() * 0.46);
    const double radius = std::min(rect.width() * 0.44, rect.height() * 0.40);
    const double s = std::max(0.1, radius / 98.0);
    const QRectF arc(c.x() - radius + 8, c.y() - radius + 8,
                     (radius - 8) * 2, (radius - 8) * 2);
    const auto angleFor = [](double v) {
        const double t = std::clamp((v - 1.0) / 1.5, 0.0, 1.0);
        return 225.0 - 270.0 * t;
    };

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor(0x3a, 0x4a, 0x40), 1.5));
    p.setBrush(QColor(0x0b, 0x14, 0x10));
    p.drawEllipse(c, radius, radius);
    p.setPen(QPen(QColor(0x28, 0x8a, 0x3a), 2.4));
    p.drawArc(arc, int(angleFor(1.0) * 16), int(-(angleFor(1.0) - angleFor(1.5)) * 16));
    p.setPen(QPen(QColor(0xd0, 0x40, 0x40), 2.4));
    p.drawArc(arc, int(angleFor(1.5) * 16), int(-(angleFor(1.5) - angleFor(2.5)) * 16));

    p.setFont(QFont(QStringLiteral("Segoe UI"), qMax(4, qRound(8.0 * s))));
    for (double t = 1.0; t <= 2.5001; t += 0.1) {
        const double a = qDegreesToRadians(angleFor(t));
        const QPointF outer(c.x() + std::cos(a) * (radius - 10),
                            c.y() - std::sin(a) * (radius - 10));
        const QPointF inner(c.x() + std::cos(a) * (radius - 16),
                            c.y() - std::sin(a) * (radius - 16));
        p.setPen(QColor(0x8a, 0x9a, 0x8e));
        p.drawLine(inner, outer);
        if (std::abs(t - std::round(t * 2) / 2.0) < 0.001) {
            const QPointF label(c.x() + std::cos(a) * (radius - 38.0 * s),
                                c.y() - std::sin(a) * (radius - 38.0 * s));
            p.setPen(QColor(0x9a, 0xaa, 0x9e));
            p.drawText(QRectF(label.x() - 14.0 * s, label.y() - 7.0 * s,
                              28.0 * s, 14.0 * s),
                       Qt::AlignCenter, QString::number(t, 'f', 1));
        }
    }

    const auto needle = [&](double angle, const QColor& colour, double length) {
        const double a = qDegreesToRadians(angle);
        p.setPen(QPen(colour, 2.0));
        p.drawLine(c, QPointF(c.x() + std::cos(a) * length,
                              c.y() - std::sin(a) * length));
    };
    needle(angleFor(swr), QColor(0x3a, 0xd0, 0x5a), radius - 26.0 * s);
    const double powerT = maxWatts > 0.0 ? std::clamp(fwd / maxWatts, 0.0, 1.0) : 0.0;
    needle(225.0 - 270.0 * (0.25 + 0.5 * powerT), QColor(0xe0, 0x50, 0x40),
           radius - 32.0 * s);

    p.setFont(QFont(QStringLiteral("Segoe UI"), qMax(4, qRound(7.0 * s)), QFont::DemiBold));
    for (int step = 0; step <= 4; ++step) {
        const double t = step / 4.0;
        const double a = qDegreesToRadians(157.5 - 135.0 * t);
        const QPointF outer(c.x() + std::cos(a) * (radius + 3),
                            c.y() - std::sin(a) * (radius + 3));
        const QPointF inner(c.x() + std::cos(a) * (radius - 3),
                            c.y() - std::sin(a) * (radius - 3));
        p.setPen(QPen(QColor(0xe0, 0x50, 0x40), 1.4));
        p.drawLine(inner, outer);
        const QPointF label(c.x() + std::cos(a) * (radius + 20.0 * s),
                            c.y() - std::sin(a) * (radius + 20.0 * s));
        p.setPen(QColor(0xf0, 0x90, 0x80));
        p.drawText(QRectF(label.x() - 20.0 * s, label.y() - 6.0 * s,
                          40.0 * s, 12.0 * s),
                   Qt::AlignCenter,
                   QString::number(step * maxWatts / 4.0, 'f', maxWatts < 100.0 ? 1 : 0));
    }

    p.setBrush(QColor(0x20, 0x24, 0x22));
    p.setPen(QPen(QColor(0x6a, 0x7a, 0x6e), 1));
    p.drawEllipse(c, 7.0 * s, 7.0 * s);
    // The numeric RF/SWR/REF block is a separate movable item now.
    p.restore();
}

} // namespace NereusSDR
