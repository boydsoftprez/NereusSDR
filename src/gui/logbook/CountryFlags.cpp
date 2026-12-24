// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original flags beside the countries of the logbook.
#include "CountryFlags.h"

#include "core/LogCategories.h"
#include "core/logbook/ContactFields.h"

#include <QApplication>
#include <QEvent>
#include <QFile>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QSvgRenderer>

#include <algorithm>
#include <cmath>

namespace NereusSDR::CountryFlags {
namespace {

struct Table {
    QHash<int, QString> codes;     // By number, those with a flag only.
    QHash<QString, int> numbers;   // By name.
};

const Table& table()
{
    static const Table read = [] {
        Table out;
        QHash<QString, int> byPrefix;
        QFile file(QStringLiteral(":/dxcc-flags.csv"));
        if (!file.open(QIODevice::ReadOnly)) { qCWarning(lcLogbook) << "the table of flags could not be read"; }
        for (const QString& line : QString::fromUtf8(file.readAll()).split(u'\n')) {
            // number,prefix,code,name. The name is for the reader of the file.
            const QStringList parts = line.split(u',');
            const int number = parts.first().toInt();
            if (line.startsWith(u'#') || number <= 0 || parts.size() < 4) { continue; }
            byPrefix.insert(parts.at(1), number);
            if (!parts.at(2).isEmpty()) { out.codes.insert(number, parts.at(2).toLower()); }
        }
        for (const ContactFields::Country& country : ContactFields::countryList()) {
            out.numbers.insert(country.name, byPrefix.value(country.prefix.toUpper()));
        }
        return out;
    }();
    return read;
}

QPixmap draw(const QString& code, const QSize& dots)
{
    QSvgRenderer picture(QStringLiteral(":/flags/%1.svg").arg(code));
    if (!picture.isValid()) {
        qCWarning(lcLogbook) << "the flag could not be drawn:" << code;
        return {};
    }
    // Larger first, since fine details drawn this small leave gaps.
    constexpr int kLarger = 4;
    QImage large(dots * kLarger, QImage::Format_ARGB32_Premultiplied);
    large.fill(Qt::transparent);
    {
        QPainter p(&large);
        p.setRenderHint(QPainter::Antialiasing);
        picture.render(&p, QRectF(large.rect()));
    }
    QImage out = large.scaled(dots, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    // The edge, to be seen around a white flag and around a dark one.
    QPainter p(&out);
    p.setCompositionMode(QPainter::CompositionMode_SourceAtop); // Nepal's has no right half.
    p.setPen(QColor(128, 138, 150, 170));
    p.drawRect(out.rect().adjusted(0, 0, -1, -1));
    p.end();
    return QPixmap::fromImage(out);
}

// Whether words this wide can give up `lost`: not when they fit only without.
bool canGive(int words, int room, int lost) { return room > lost && (words <= room - lost || words > room); }

// Draws the flag in front of a label's first line. No widget of its own, so
// that a screen reader finds the label's words alone.
class BesideLabel final : public QObject {
public:
    explicit BesideLabel(QLabel* label) : QObject(label), m_label(label) { label->installEventFilter(this); }
    void show(int country)
    {
        m_country = country;
        fit();
        m_label->update();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Resize) {
            fit();
        } else if (event->type() == QEvent::Paint && m_shown) {
            const QFontMetrics metrics = m_label->fontMetrics();
            const QRect inside = m_label->contentsRect();
            const int words = m_label->wordWrap() ? m_label->heightForWidth(m_label->width()) : metrics.height();
            const int top = inside.top() + std::max(0, (inside.height() - words) / 2) + (metrics.height() - kHigh) / 2;
            QPainter(m_label).drawPixmap(0, top, flag(m_country, m_label->devicePixelRatioF()));
        }
        return QObject::eventFilter(watched, event);
    }

private:
    void fit()
    {
        const QFontMetrics metrics = m_label->fontMetrics();
        int widest = 0; // Of what cannot go on in another line.
        const QString words = m_label->text();
        for (const QString& part : m_label->wordWrap() ? words.split(u' ') : QStringList{words}) {
            widest = std::max(widest, metrics.horizontalAdvance(part));
        }
        const auto high = [&](int wide) { return metrics.boundingRect(0, 0, wide, QWIDGETSIZE_MAX, Qt::TextWordWrap, words).height(); };
        m_shown = !flag(m_country, m_label->devicePixelRatioF()).isNull() && canGive(widest, m_label->width(), kRoom)
            && (!m_label->wordWrap() || high(m_label->width() - kRoom) <= high(m_label->width())); // No line more.
        const QMargins margins(m_shown ? kRoom : 0, 0, 0, 0);
        if (m_label->contentsMargins() != margins) { m_label->setContentsMargins(margins); }
    }

    QLabel* const m_label;
    int m_country{0};
    bool m_shown{false};
};

} // namespace

QPixmap flag(int country, qreal density, int high)
{
    const QString code = table().codes.value(country);
    if (code.isEmpty() || high <= 0 || density <= 0) { return {}; }
    static QHash<QString, QPixmap> kept;
    const QString key = QStringLiteral("%1 %2 %3").arg(code).arg(high).arg(density);
    const auto found = kept.constFind(key);
    if (found != kept.cend()) { return *found; }
    QPixmap drawn = draw(code, {qRound(high * 4 * density / 3), qRound(high * density)});
    drawn.setDevicePixelRatio(density);
    kept.insert(key, drawn);
    return drawn;
}

int numberOf(const QString& country) { return table().numbers.value(country); }

QRect drawBeside(QPainter* p, const QRect& room, const QString& country, const QFontMetrics& metrics, const QString& words)
{
    const QPixmap picture = flag(numberOf(country), p->device()->devicePixelRatioF());
    if (picture.isNull() || !canGive(metrics.horizontalAdvance(words.isEmpty() ? country : words), room.width(), kRoom)) {
        return room;
    }
    p->drawPixmap(room.left(), room.top() + (room.height() - kHigh) / 2, picture);
    return room.adjusted(kRoom, 0, 0, 0);
}

void putInCell(QStyleOptionViewItem* cell)
{
    const QStyle* const style = cell->widget ? cell->widget->style() : QApplication::style();
    // As the style sets the picture and the words apart from what is around.
    const int margin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, cell, cell->widget) + 1;
    const QPixmap picture = flag(numberOf(cell->text), cell->widget ? cell->widget->devicePixelRatioF() : qApp->devicePixelRatio());
    if (picture.isNull() || !canGive(cell->fontMetrics.horizontalAdvance(cell->text), cell->rect.width() - 2 * margin, kWide + 2 * margin)) {
        return;
    }
    QIcon icon(picture);
    icon.addPixmap(picture, QIcon::Selected); // Its own colors in a chosen row.
    cell->icon = icon;
    cell->decorationSize = {kWide, kHigh};
    cell->features |= QStyleOptionViewItem::HasDecoration;
}

void putBeside(QLabel* label, const QString& country)
{
    constexpr auto kName = "countryFlag";
    auto* beside = static_cast<BesideLabel*>(label->findChild<QObject*>(QLatin1String(kName), Qt::FindDirectChildrenOnly));
    if (!beside) {
        beside = new BesideLabel(label);
        beside->setObjectName(QLatin1String(kName));
    }
    beside->show(numberOf(country));
}

} // namespace NereusSDR::CountryFlags
