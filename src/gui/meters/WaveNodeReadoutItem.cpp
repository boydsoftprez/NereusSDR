#include "WaveNodeReadoutItem.h"

#include <QFont>
#include <QPainter>

#include <algorithm>

namespace NereusSDR {

WaveNodeReadoutItem::WaveNodeReadoutItem(QObject* parent) : MeterItem(parent) {}

void WaveNodeReadoutItem::setSecondaryValue(int index, double value)
{
    if (index == 1) { m_ref = value; }
    else if (index == 2) { m_swr = std::max(1.0, value); }
}

QString WaveNodeReadoutItem::serialize() const
{
    return QStringLiteral("WAVENODEREADOUT|%1|%2")
        .arg(MeterItem::serialize()).arg(m_sensor);
}

bool WaveNodeReadoutItem::deserialize(const QString& data)
{
    const QStringList parts = data.split(QLatin1Char('|'));
    if (parts.size() < 8 || parts[0] != QLatin1String("WAVENODEREADOUT")) { return false; }
    if (!MeterItem::deserialize(parts.mid(1, 6).join(QLatin1Char('|')))) { return false; }
    bool ok = false;
    const int sensor = parts[7].toInt(&ok);
    if (ok) { m_sensor = sensor == 1 ? 1 : 0; }
    return true;
}

void WaveNodeReadoutItem::paint(QPainter& p, int widgetW, int widgetH)
{
    const QRect rect = pixelRect(widgetW, widgetH);
    if (rect.width() < 24 || rect.height() < 12) { return; }
    const double fwd = std::max(0.0, value());
    const double ref = std::max(0.0, m_ref);
    const double swr = std::max(1.0, m_swr);
    const double lineHeight = rect.height() / 3.0;
    QFont font(QStringLiteral("Segoe UI"));
    font.setPixelSize(qMax(7, qRound(lineHeight * 0.62)));
    p.save();
    p.setFont(font);
    p.setPen(QColor(0xc0, 0xd8, 0xc4));
    const auto line = [&](int index, const QString& text) {
        p.drawText(QRectF(rect.left(), rect.top() + index * lineHeight,
                          rect.width(), lineHeight),
                   Qt::AlignCenter, text);
    };
    line(0, QStringLiteral("RF %1W")
                .arg(QString::number(fwd, 'f', fwd >= 100.0 ? 0 : 2)));
    line(1, QStringLiteral("SWR %1").arg(QString::number(swr, 'f', 2)));
    line(2, QStringLiteral("REF %1W")
                .arg(QString::number(ref, 'f', ref >= 100.0 ? 0 : 2)));
    p.restore();
}

} // namespace NereusSDR
