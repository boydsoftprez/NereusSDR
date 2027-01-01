// =================================================================
// src/gui/applets/SpeLcdWidget.cpp  (NereusSDR-native)
// =================================================================
// See SpeLcdWidget.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01 - Created by fecrec136, AI-assisted via Anthropic Claude Code.
// =================================================================
#include "SpeLcdWidget.h"

#include "gui/StyleConstants.h"

#include <QFontDatabase>
#include <QPainter>
#include <QResizeEvent>

namespace NereusSDR {

namespace {

// Drawn on a 6 x 8 unit cell, the spacing of the amplifier's own screen, so
// neighbouring graphics join up.
constexpr qreal kCellW = 6.0;
constexpr qreal kCellH = 8.0;
constexpr qreal kMargin = 4.0;
constexpr uint8_t kFirstGraphic = 96;
constexpr uint8_t kMicro = 128;

void drawBar(QPainter& p, const QColor& ink, bool tick, bool leftHalf, bool rightHalf)
{
    p.fillRect(QRectF(0, 3, 6, 1), ink);
    p.fillRect(QRectF(0, 6, 6, 1), ink);
    if (tick) { p.fillRect(QRectF(2.5, 0, 1, 3), ink); }
    if (leftHalf) { p.fillRect(QRectF(0, 4, 3, 2), ink); }
    if (rightHalf) { p.fillRect(QRectF(3, 4, 3, 2), ink); }
}

// Returns false for a code with no drawing here.
bool drawGraphic(QPainter& p, uint8_t glyph, const QColor& ink)
{
    auto h = [&](qreal x, qreal y, qreal w) { p.fillRect(QRectF(x, y, w, 1), ink); };
    auto v = [&](qreal x, qreal y, qreal height) { p.fillRect(QRectF(x, y, 1, height), ink); };
    auto triangle = [&](QPointF a, QPointF b, QPointF c) {
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        const QPointF points[3] = {a, b, c};
        p.drawPolygon(points, 3);
    };
    switch (glyph) {
    // Bar graph cells: ends, plain and ticked middles, half and full fills.
    case 129: v(2, 0, 7); h(2, 3, 4); h(2, 6, 4); return true;
    case 130: drawBar(p, ink, false, false, false); v(2.5, 2, 1); return true;
    case 131: drawBar(p, ink, true, false, false); return true;
    case 132: v(2, 0, 7); h(0, 3, 3); h(0, 6, 3); return true;
    case 133: v(2, 0, 7); h(2, 3, 4); h(2, 6, 4); p.fillRect(QRectF(2, 4, 4, 2), ink); return true;
    case 134: drawBar(p, ink, false, true, false); return true;
    case 135: drawBar(p, ink, false, false, true); return true;
    case 136: drawBar(p, ink, false, true, true); return true;
    case 137: drawBar(p, ink, true, true, false); return true;
    case 138: drawBar(p, ink, true, false, true); return true;
    case 139: drawBar(p, ink, true, true, true); return true;
    case 140: v(2, 0, 3); p.fillRect(QRectF(0, 3, 3, 4), ink); return true;
    // Rules and frames.
    case 141: h(0, 4, 6); return true;
    case 142: h(0, 4, 6); v(3, 4, 4); return true;
    case 143: v(3, 0, 8); return true;
    case 144: v(3, 0, 4); h(0, 4, 4); return true;
    case 145: v(3, 0, 8); v(5, 0, 8); return true;
    case 158: h(0, 7, 6); return true;
    case 159: h(0, 0, 6); return true;
    case 160: h(0, 0, 6); h(0, 7, 6); return true;
    case 161: v(5, 0, 8); return true;
    case 162: h(0, 0, 6); v(5, 0, 8); return true;
    case 163: h(0, 7, 6); v(5, 0, 8); return true;
    case 164: v(0, 0, 8); return true;
    case 165: h(0, 0, 6); v(0, 0, 8); return true;
    case 166: h(0, 7, 6); v(0, 0, 8); return true;
    // Arrow markers.
    case 152: case 154: triangle({0.5, 1}, {5, 4}, {0.5, 7}); return true;
    case 153: case 157: triangle({5, 1}, {0.5, 4}, {5, 7}); return true;
    case 155: triangle({0, 1}, {6, 1}, {3, 6}); return true;
    case 156: triangle({0, 6}, {6, 6}, {3, 1}); return true;
    default: return false;
    }
}

} // namespace

SpeLcdWidget::SpeLcdWidget(QWidget* parent)
    : QWidget(parent)
{
    setAccessibleName(QStringLiteral("SPE amplifier screen"));
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
}

QChar SpeLcdWidget::character(uint8_t glyph)
{
    // The amplifier's codes 0..95 are ASCII 32..127.
    if (glyph < kFirstGraphic) {
        return QChar(glyph == 95 ? '~' : static_cast<char>(glyph + 32));
    }
    return glyph == kMicro ? QChar(0x00B5) : QChar();
}

void SpeLcdWidget::setFrame(const Spe::Frame& frame)
{
    m_frame = frame;
    m_hasFrame = true;
    update();
}

void SpeLcdWidget::clear()
{
    m_hasFrame = false;
    update();
}

QString SpeLcdWidget::text() const
{
    QString out;
    if (!m_hasFrame) {
        return out;
    }
    for (int row = 0; row < Spe::kRows; ++row) {
        for (int column = 0; column < Spe::kColumns; ++column) {
            const QChar c = character(Spe::cellAt(m_frame, row, column).glyph);
            out += c.isNull() ? QChar(' ') : c;
        }
        out += QChar('\n');
    }
    return out;
}

int SpeLcdWidget::heightForWidth(int width) const
{
    const qreal w = Spe::kColumns * kCellW + 2 * kMargin;
    const qreal h = Spe::kRows * kCellH + 2 * kMargin;
    return qRound(width * h / w);
}

QSize SpeLcdWidget::sizeHint() const { return {248, heightForWidth(248)}; }
QSize SpeLcdWidget::minimumSizeHint() const { return {200, heightForWidth(200)}; }

void SpeLcdWidget::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    // Layouts that ignore height-for-width still get the right shape.
    if (event->size().width() != event->oldSize().width()) {
        setFixedHeight(heightForWidth(width()));
    }
}

void SpeLcdWidget::paintEvent(QPaintEvent*)
{
    const QColor paper(QString::fromLatin1(Style::kInsetBg));
    const QColor ink(QString::fromLatin1(Style::kTextPrimary));

    QPainter p(this);
    p.fillRect(rect(), paper);
    p.setPen(QColor(QString::fromLatin1(Style::kInsetBorder)));
    p.drawRect(rect().adjusted(0, 0, -1, -1));
    if (!m_hasFrame) {
        p.setPen(QColor(QString::fromLatin1(Style::kTextInactive)));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("No display"));
        return;
    }

    const qreal sx = width() / (Spe::kColumns * kCellW + 2 * kMargin);
    const qreal sy = height() / (Spe::kRows * kCellH + 2 * kMargin);
    const qreal cellW = kCellW * sx;
    const qreal cellH = kCellH * sy;

    QFont font = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    // Sized so one character's advance fits one cell.
    font.setPixelSize(qMax(5, qFloor(qMin(cellH, cellW / 0.6))));
    p.setFont(font);

    for (int row = 0; row < Spe::kRows; ++row) {
        for (int column = 0; column < Spe::kColumns; ++column) {
            const Spe::Cell cell = Spe::cellAt(m_frame, row, column);
            const QRectF box(kMargin * sx + column * cellW, kMargin * sy + row * cellH,
                             cellW, cellH);
            const QColor fg = cell.inverse ? paper : ink;
            if (cell.inverse) {
                p.fillRect(box, ink);
            }
            const QChar c = character(cell.glyph);
            if (!c.isNull()) {
                if (c != QChar(' ')) {
                    p.setPen(fg);
                    p.drawText(box, Qt::AlignCenter | Qt::TextDontClip, QString(c));
                }
                continue;
            }
            p.save();
            p.translate(box.topLeft());
            p.scale(cellW / kCellW, cellH / kCellH);
            const bool drawn = drawGraphic(p, cell.glyph, fg);
            p.restore();
            // Mark a graphic with no drawing, so it can be reported. Codes
            // 224 and up and 96..127 are blank on the amplifier itself.
            if (!drawn && cell.glyph > kMicro && cell.glyph < 224) {
                p.fillRect(QRectF(box.center().x() - sx / 2, box.center().y() - sy / 2, sx, sy),
                           QColor(QString::fromLatin1(Style::kTextInactive)));
            }
        }
    }
}

} // namespace NereusSDR
