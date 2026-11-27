// no-port-check: NereusSDR-original tests for PaintedTextureWidget.
// Modification history (NereusSDR):
//   2026-11-26 - Written: the modulation meter and the SSB scope drawn
//                 through PaintedTextureWidget against copies of their
//                 paintEvent before the change (pixel for pixel, ratio 1
//                 and 2); on the GPU, the frame with what lies under the
//                 widget, redraws that paint no raster widget of the
//                 window, a steady value painting once, a resize and a
//                 move into another window. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
#include <QtTest>
#include <QApplication>
#include <QElapsedTimer>
#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRadialGradient>
#include <QSignalSpy>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include "NativeWindowFrames.h"
#include "gui/StyleConstants.h"
#include "gui/VintageModMeterWidget.h"
#include "gui/applets/SsbModMonitorApplet.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/PaintedTextureWidget.h"

using namespace NereusSDR;

namespace {

// ── Reference copies of the drawing before the change ───────────────────
// VintageModMeterWidget and SsbModScopeWidget as they were at db6e29203,
// QWidgets that paint in paintEvent. The widgets under test must draw the
// same pixels through paintContent.

// Needle sweep: +/- kSweepDeg around straight-up.
constexpr double kSweepDeg = 40.0;
// Peak-reading ballistics: fast rise, slower fall.
constexpr double kAttackMs = 60.0;
constexpr double kDecayMs  = 350.0;

// VU decibel marks printed in red beneath the percent arc.
struct DbMark { double dB; const char* text; };
constexpr DbMark kDbMarks[] = {
    {-20.0, "-20"}, {-10.0, "-10"}, {-7.0, "-7"}, {-5.0, "-5"}, {-3.0, "-3"},
    {-2.0, "-2"}, {-1.0, "-1"}, {0.0, "0"}, {1.0, "+1"}, {2.0, "+2"}, {3.0, "+3"},
};

double pctFromDb(double dB) { return 100.0 * std::pow(10.0, dB / 20.0); }

class RefMeter : public QWidget {
public:
    RefMeter() { m_clock.start(); }
    void setCaption(const QString& text) { m_caption = text; update(); }
    void setRange(double minPct, double maxPct)
    {
        m_min = minPct; m_max = std::max(minPct + 1.0, maxPct); update();
    }
    void setRedZoneStart(double pct) { m_redStart = pct; update(); }
    void setValue(double pct)
    {
        m_target = std::clamp(pct, m_min, m_max);
        advanceNeedle();
        update();
    }
    void setPeakValue(double pct) { m_peak = pct; update(); }
    void setLit(bool lit) { if (m_lit != lit) { m_lit = lit; update(); } }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    double angleFor(double pct) const;
    void   advanceNeedle();

    QString m_caption{QStringLiteral("PEAKS")};
    double  m_min{0.0};
    double  m_max{140.0};
    double  m_redStart{100.0};
    double  m_target{0.0};
    double  m_needle{0.0};
    double  m_peak{-1.0};
    bool    m_lit{true};
    QElapsedTimer m_clock;
    qint64  m_lastMs{0};
};

double RefMeter::angleFor(double pct) const
{
    const double t = (std::clamp(pct, m_min, m_max) - m_min) / (m_max - m_min);
    return -kSweepDeg + t * 2.0 * kSweepDeg;
}

void RefMeter::advanceNeedle()
{
    const qint64 now = m_clock.elapsed();
    const double dt = std::max(0.0, static_cast<double>(now - m_lastMs));
    m_lastMs = now;
    const double tau = (m_target > m_needle) ? kAttackMs : kDecayMs;
    const double a = 1.0 - std::exp(-dt / tau);
    m_needle += (m_target - m_needle) * a;
}

void RefMeter::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF r = rect().adjusted(1, 1, -1, -1);

    // ── Bezel ────────────────────────────────────────────────────────────
    {
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0.0, QColor(0x5a, 0x5a, 0x5c));
        g.setColorAt(0.5, QColor(0x2e, 0x2e, 0x30));
        g.setColorAt(1.0, QColor(0x4a, 0x4a, 0x4c));
        QPainterPath bez;
        bez.addRoundedRect(r, 9, 9);
        p.fillPath(bez, g);
        p.setPen(QPen(QColor(0x1a, 0x1a, 0x1c), 1.0));
        p.drawPath(bez);
    }

    // ── Face ─────────────────────────────────────────────────────────────
    const double bezelW = std::clamp(r.height() * 0.05, 3.0, 8.0);
    const QRectF face = r.adjusted(bezelW, bezelW, -bezelW, -bezelW);
    const double H = face.height();
    const double W = face.width();
    QPainterPath facePath;
    facePath.addRoundedRect(face, 7, 7);
    {
        QLinearGradient g(face.topLeft(), face.bottomLeft());
        if (m_lit) {
            g.setColorAt(0.0, QColor(0xe9, 0xd6, 0xa6));
            g.setColorAt(0.6, QColor(0xe2, 0xc3, 0x84));
            g.setColorAt(1.0, QColor(0xd8, 0xa9, 0x5a));
        } else {
            g.setColorAt(0.0, QColor(0x8a, 0x80, 0x66));
            g.setColorAt(1.0, QColor(0x6a, 0x5e, 0x44));
        }
        p.fillPath(facePath, g);
        if (m_lit) {
            // Two warm lamps glowing up from the bottom corners.
            for (double fx : {0.18, 0.82}) {
                QRadialGradient rg(QPointF(face.left() + W * fx, face.bottom()), H * 0.75);
                rg.setColorAt(0.0, QColor(0xff, 0xe8, 0xb0, 150));
                rg.setColorAt(1.0, QColor(0xff, 0xe8, 0xb0, 0));
                p.fillPath(facePath, rg);
            }
        }
        p.setPen(QPen(QColor(0x2a, 0x22, 0x14), 1.0));
        p.drawPath(facePath);
    }

    // ── Layout (fractions of face height) ───────────────────────────────
    //   0.02..0.16  caption
    //   0.40        arc apex (angle 0); arc bows upward, ends lower
    //   0.62..0.70  "DECIBELS"
    //   0.80..0.96  "PERCENTAGE MODULATION"
    // Radius limited by both height and width so the arc ends stay on the face.
    const double sinSweep = std::sin(qDegreesToRadians(kSweepDeg));
    const double radius = std::min(0.95 * H, (0.5 * W - H * 0.20) / sinSweep);
    const QPointF pivot(face.center().x(), face.top() + H * 0.40 + radius);
    auto pointAt = [&](double pct, double rad) {
        const double a = qDegreesToRadians(angleFor(pct));
        return QPointF(pivot.x() + rad * std::sin(a), pivot.y() - rad * std::cos(a));
    };
    auto fitFont = [&](double px, bool bold, const QString& text, double maxWidth) {
        QFont f = font();
        f.setBold(bold);
        f.setPixelSize(WorkspacePreview::readableTextPixelSize(std::max(5, static_cast<int>(px))));
        QFontMetricsF fm(f);
        while (f.pixelSize() > WorkspacePreview::readableTextPixelSize(5) && fm.horizontalAdvance(text) > maxWidth) {
            f.setPixelSize(WorkspacePreview::readableTextPixelSize(f.pixelSize() - 1));
            fm = QFontMetricsF(f);
        }
        return f;
    };
    auto drawCentered = [&](const QPointF& c, const QString& text) {
        const QFontMetricsF fm(p.font());
        const double tw = fm.horizontalAdvance(text) + 2.0;
        const double th = fm.height();
        p.drawText(QRectF(c.x() - tw / 2.0, c.y() - th / 2.0, tw, th), Qt::AlignCenter, text);
    };

    p.save();
    p.setClipPath(facePath);

    const QColor ink = m_lit ? QColor(0x1a, 0x14, 0x0a) : QColor(0x33, 0x2c, 0x1c);
    const QColor red = m_lit ? QColor(0xc8, 0x22, 0x1e) : QColor(0x7a, 0x22, 0x1e);
    const QRectF arcRect(pivot.x() - radius, pivot.y() - radius, 2 * radius, 2 * radius);

    // ── Red zone arc ─────────────────────────────────────────────────────
    if (m_redStart < m_max) {
        const double a0 = 90.0 - angleFor(m_max);      // Qt: CCW degrees from 3 o'clock
        const double a1 = 90.0 - angleFor(m_redStart);
        p.setPen(QPen(red, std::max(2.5, H * 0.04), Qt::SolidLine, Qt::FlatCap));
        p.drawArc(arcRect, static_cast<int>(a0 * 16), static_cast<int>((a1 - a0) * 16));
    }

    // ── Main arc + percent ticks ─────────────────────────────────────────
    {
        const double a0 = 90.0 - angleFor(m_max);
        const double a1 = 90.0 - angleFor(m_min);
        p.setPen(QPen(ink, 1.2));
        p.drawArc(arcRect, static_cast<int>(a0 * 16), static_cast<int>((a1 - a0) * 16));

        p.setFont(fitFont(H * 0.085, false, QStringLiteral("140"), W));
        const bool narrowFace = W < 170.0;
        const double majorLen = H * 0.065;
        const double minorLen = majorLen * 0.5;
        for (double pct = m_min; pct <= m_max + 0.01; pct += 10.0) {
            const bool major = std::fmod(pct, 20.0) < 0.01;
            const double len = major ? majorLen : minorLen;
            const QColor c = (pct >= m_redStart + 0.01) ? red : ink;
            p.setPen(QPen(c, major ? 1.2 : 1.0));
            p.drawLine(pointAt(pct, radius), pointAt(pct, radius + len));
            // A ~110 px face cannot fit eight numerals; keep every tick but
            // print 0 / 40 / 80 / 140 only (the red zone marks 100).
            const bool printIt = major && (!narrowFace ||
                pct == 0.0 || pct == 40.0 || pct == 80.0 || pct == m_max);
            if (printIt) {
                p.setPen(c);
                drawCentered(pointAt(pct, radius + len + H * 0.07),
                             QString::number(static_cast<int>(pct)));
            }
        }
    }

    // ── VU decibel row (red, inside the arc) ─────────────────────────────
    {
        p.setFont(fitFont(H * 0.062, false, QStringLiteral("-20"), W));
        p.setPen(QPen(red, 1.0));
        const double rIn = radius - H * 0.05;
        const bool narrow = W < 170.0;
        for (const DbMark& m : kDbMarks) {
            const double pct = pctFromDb(m.dB);
            if (pct < m_min || pct > m_max) { continue; }
            p.drawLine(pointAt(pct, radius), pointAt(pct, rIn));
            // On a small face the -7/-2/+2 labels collide with their
            // neighbours; keep their ticks, drop the numerals.
            if (narrow && !(m.dB == -20.0 || m.dB == -10.0 || m.dB == -3.0
                            || m.dB == 0.0 || m.dB == 3.0)) { continue; }
            drawCentered(pointAt(pct, rIn - H * 0.06), QLatin1String(m.text));
        }
    }

    // ── Captions ─────────────────────────────────────────────────────────
    {
        p.setPen(ink);
        p.setFont(fitFont(H * 0.10, true, m_caption, W * 0.90));
        drawCentered(QPointF(face.center().x(), face.top() + H * 0.10), m_caption);

        p.setFont(fitFont(H * 0.06, false, QStringLiteral("DECIBELS"), W * 0.5));
        drawCentered(QPointF(face.center().x(), face.top() + H * 0.66), QStringLiteral("DECIBELS"));

        const QString bottom = QStringLiteral("PERCENTAGE MODULATION");
        p.setFont(fitFont(H * 0.085, true, bottom, W * 0.92));
        drawCentered(QPointF(face.center().x(), face.top() + H * 0.87), bottom);
    }

    // ── Peak-hold dot ────────────────────────────────────────────────────
    if (m_peak >= m_min) {
        const QPointF dp = pointAt(std::min(m_peak, m_max), radius + H * 0.03);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x1e, 0x50, 0xff));
        p.drawEllipse(dp, H * 0.026, H * 0.026);
    }

    // ── Needle ───────────────────────────────────────────────────────────
    {
        advanceNeedle();
        const double a = qDegreesToRadians(angleFor(m_needle));
        const QPointF tip(pivot.x() + (radius + H * 0.075) * std::sin(a),
                          pivot.y() - (radius + H * 0.075) * std::cos(a));
        // Blade runs from the face bottom edge to just past the arc.
        const double baseRad = std::max(0.0, pivot.y() - face.bottom()) / std::max(0.3, std::cos(a));
        const QPointF base(pivot.x() + baseRad * std::sin(a),
                           pivot.y() - baseRad * std::cos(a));
        p.setPen(QPen(QColor(0, 0, 0, 60), 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(base + QPointF(1.5, 1.5), tip + QPointF(1.5, 1.5));
        p.setPen(QPen(QColor(0x10, 0x0c, 0x08), std::max(1.2, H * 0.014), Qt::SolidLine, Qt::RoundCap));
        p.drawLine(base, tip);
        // Teardrop sitting on the arc, bulb up, tapering back toward the
        // pivot, like the original meter's needle.
        const QPointF w = pointAt(m_needle, radius - H * 0.015);
        const double tw = H * 0.028, tl = H * 0.09;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x10, 0x0c, 0x08));
        QPainterPath tear;
        tear.moveTo(w + QPointF(-tw * std::cos(a), -tw * std::sin(a)));
        tear.lineTo(w + QPointF(tw * std::cos(a), tw * std::sin(a)));
        tear.lineTo(w - QPointF(tl * std::sin(a), -tl * std::cos(a)));
        tear.closeSubpath();
        p.drawPath(tear);
        p.drawEllipse(w, tw, tw);
    }

    // Glass highlight.
    {
        QLinearGradient g(face.topLeft(), QPointF(face.left(), face.top() + H * 0.45));
        g.setColorAt(0.0, QColor(255, 255, 255, 46));
        g.setColorAt(1.0, QColor(255, 255, 255, 0));
        p.fillPath(facePath, g);
    }
    p.restore();

    // Keep the needle moving toward its target between value updates.
    if (std::fabs(m_needle - m_target) > 0.05) {
        update();
    }
}

constexpr double kScopeMax  = 120.0;

double envelopeFraction(double pct)
{
    return std::clamp(pct / 100.0, 0.0, 1.0);
}

class RefScope : public QWidget {
public:
    void setTrace(std::vector<float> pct) { m_trace = std::move(pct); update(); }
    void setOverThresholdPct(double pct) { m_overPct = pct; update(); }
    void setVintage(bool on) { if (m_vintage != on) { m_vintage = on; update(); } }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<float> m_trace;
    double m_overPct{89.0};
    bool m_vintage{true};
};

void RefScope::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    if (m_vintage) {
        // Same screen as the AM monitor's VU scope: dark green, an orange
        // graticule of 10 columns by 6 rows, and the envelope mirrored
        // about the centre line. 100% of full scale is full deflection.
        // The dashed pair is the OVER threshold on that same scale.
        p.fillRect(r, QColor(0x10, 0x30, 0x18));
        p.setPen(QPen(QColor(0xc0, 0x70, 0x30, 170), 1.0));
        constexpr int kCols = 10;
        constexpr int kRows = 6;
        for (int i = 1; i < kCols; ++i) {
            const double x = r.left() + r.width() * i / kCols;
            p.drawLine(QPointF(x, r.top()), QPointF(x, r.bottom()));
        }
        for (int j = 1; j < kRows; ++j) {
            const double y = r.top() + r.height() * j / kRows;
            p.drawLine(QPointF(r.left(), y), QPointF(r.right(), y));
        }
        p.setPen(QPen(QColor(0x90, 0x90, 0xa0), 1.0));
        p.drawRect(r);
        const double mid = r.center().y();
        const double half = r.height() / 2.0 * 0.92;
        if (m_trace.size() >= 2) {
            const double dx = r.width() / static_cast<double>(m_trace.size() - 1);
            QPainterPath top;
            top.moveTo(r.left(), mid);
            for (std::size_t i = 0; i < m_trace.size(); ++i) {
                const double amp = envelopeFraction(m_trace[i]);
                const double x = r.left() + dx * static_cast<double>(i);
                if (i == 0) {
                    top.moveTo(x, mid - amp * half);
                } else {
                    top.lineTo(x, mid - amp * half);
                }
            }
            QPainterPath fill = top;
            for (std::size_t i = m_trace.size(); i-- > 0;) {
                const double amp = envelopeFraction(m_trace[i]);
                fill.lineTo(r.left() + dx * static_cast<double>(i), mid + amp * half);
            }
            fill.closeSubpath();
            p.fillPath(fill, QColor(0x8c, 0xe0, 0x50));
            p.setPen(QPen(QColor(0x50, 0x90, 0x30), 1.0));
            p.drawPath(top);
            QPainterPath bottom;
            for (std::size_t i = 0; i < m_trace.size(); ++i) {
                const double amp = envelopeFraction(m_trace[i]);
                const double x = r.left() + dx * static_cast<double>(i);
                const double y = mid + amp * half;
                if (i == 0) {
                    bottom.moveTo(x, y);
                } else {
                    bottom.lineTo(x, y);
                }
            }
            p.drawPath(bottom);
        }
        const double overAmp = envelopeFraction(m_overPct);
        p.setPen(QPen(QColor(Style::kRedBorder), 1.0, Qt::DashLine));
        p.drawLine(QPointF(r.left(), mid - overAmp * half), QPointF(r.right(), mid - overAmp * half));
        p.drawLine(QPointF(r.left(), mid + overAmp * half), QPointF(r.right(), mid + overAmp * half));
        return;
    }

    p.fillRect(r, QColor(Style::kInsetBg));
    p.setPen(QColor(Style::kInsetBorder));
    p.drawRect(r);

    auto yFor = [&](double pct) {
        const double t = (std::clamp(pct, 0.0, kScopeMax)) / kScopeMax;
        return r.bottom() - t * r.height();
    };
    p.setPen(QPen(QColor(Style::kBorderSubtle), 1.0));
    p.drawLine(QPointF(r.left(), yFor(0.0)), QPointF(r.right(), yFor(0.0)));
    p.drawLine(QPointF(r.left(), yFor(50.0)), QPointF(r.right(), yFor(50.0)));
    p.drawLine(QPointF(r.left(), yFor(100.0)), QPointF(r.right(), yFor(100.0)));
    p.setPen(QPen(QColor(Style::kRedBorder), 1.0, Qt::DashLine));
    p.drawLine(QPointF(r.left(), yFor(m_overPct)), QPointF(r.right(), yFor(m_overPct)));

    QFont f = font();
    f.setPointSizeF(std::max(6.0, f.pointSizeF() - 2.0));
    f = WorkspacePreview::readableFont(f);
    p.setFont(f);
    p.setPen(QColor(Style::kTextTertiary));
    p.drawText(QPointF(r.left() + 3, yFor(100.0) - 2), QStringLiteral("100"));
    p.drawText(QPointF(r.left() + 3, yFor(50.0) - 2), QStringLiteral("50"));
    p.drawText(QPointF(r.left() + 3, yFor(0.0) - 2), QStringLiteral("0"));

    if (m_trace.size() < 2) {
        return;
    }
    const double dx = r.width() / static_cast<double>(m_trace.size() - 1);
    QPainterPath path;
    path.moveTo(r.left(), yFor(m_trace[0]));
    for (std::size_t i = 1; i < m_trace.size(); ++i) {
        path.lineTo(r.left() + dx * static_cast<double>(i), yFor(m_trace[i]));
    }
    QPainterPath fill = path;
    fill.lineTo(r.right(), yFor(0.0));
    fill.lineTo(r.left(), yFor(0.0));
    fill.closeSubpath();
    QColor fillCol(Style::kGreenText);
    fillCol.setAlpha(40);
    p.fillPath(fill, fillCol);
    p.setPen(QPen(QColor(Style::kGreenText), 1.2));
    p.drawPath(path);
}

// ── Helpers ─────────────────────────────────────────────────────────────

// The ground the applets draw the meters on, for the GPU host windows and
// the before and after pictures.
const QColor kHostColor(QString::fromLatin1(Style::kPanelBg));
constexpr int kFrameTimeoutMs = 3000;
// The needle rises with a 60 ms time constant; after this long it is on its
// target to the last bit of a double, in the reference and the widget alike.
constexpr int kNeedleSettleMs = 2000;
constexpr int kUpdates = 50;

// The old widget's real paint path into a transparent picture.
QImage referenceFrame(QWidget& w, qreal dpr, const QColor& under = Qt::transparent)
{
    QImage img(w.size() * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(under);
    w.render(&img, QPoint(), QRegion(), QWidget::RenderFlags());
    return img;
}

// Empty when the pictures are the same size and every channel of every
// pixel agrees; otherwise what differs and where.
QString frameDifference(const QImage& wantIn, const QImage& gotIn)
{
    const QImage want = wantIn.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const QImage got = gotIn.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (want.size() != got.size()) {
        return QStringLiteral("size differs: %1x%2 against %3x%4")
            .arg(want.width()).arg(want.height()).arg(got.width()).arg(got.height());
    }
    int count = 0;
    int firstX = -1;
    int firstY = -1;
    for (int y = 0; y < want.height(); ++y) {
        for (int x = 0; x < want.width(); ++x) {
            if (want.pixel(x, y) != got.pixel(x, y)) {
                if (count == 0) {
                    firstX = x;
                    firstY = y;
                }
                ++count;
            }
        }
    }
    if (count == 0) {
        return QString();
    }
    return QStringLiteral("%1 pixels differ; first at (%2, %3): want %4, got %5")
        .arg(count).arg(firstX).arg(firstY)
        .arg(want.pixel(firstX, firstY), 8, 16, QLatin1Char('0'))
        .arg(got.pixel(firstX, firstY), 8, 16, QLatin1Char('0'));
}

// Saves `img` on the applet ground as <NEREUS_T8_CAPTURE_DIR>/<name>.png
// when that variable is set (the before and after pictures for review).
void saveCapture(const QImage& img, const QString& name)
{
    const QByteArray dir = qgetenv("NEREUS_T8_CAPTURE_DIR");
    if (dir.isEmpty()) {
        return;
    }
    QImage out(img.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(kHostColor);
    {
        QPainter p(&out);
        p.drawImage(QPoint(0, 0), img.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    }
    out.save(QString::fromLocal8Bit(dir) + QLatin1Char('/') + name + QStringLiteral(".png"));
}

struct MeterCase {
    const char* name;
    QSize size;
    const char* caption;
    double value;
    double peak;
    bool lit;
};

// The two faces on JJ's screen (about 150 x 132), red-zone, wide and the
// narrow face that drops numerals.
const MeterCase kMeterCases[] = {
    {"peak-lit",      {150, 132}, "PEAK",           57.0, 110.0, true},
    {"average-unlit", {150, 132}, "AVERAGE",         0.0,  -1.0, false},
    {"peak-red",      {150, 132}, "PEAK",          120.0, 130.0, true},
    {"wide",          {260, 150}, "POSITIVE PEAKS", 95.0, 100.0, true},
    {"narrow",        {110, 100}, "NEGATIVE PEAKS", 30.0,  -1.0, true},
};

template <typename Meter>
void setUpMeter(Meter& m, const MeterCase& c)
{
    m.resize(c.size);
    m.setCaption(QString::fromLatin1(c.caption));
    m.setRange(0.0, 140.0);
    m.setRedZoneStart(100.0);
    m.setLit(c.lit);
    m.setPeakValue(c.peak);
    m.setValue(c.value);
}

std::vector<float> envelopeTrace(int points, double top)
{
    std::vector<float> v(static_cast<std::size_t>(points));
    for (int i = 0; i < points; ++i) {
        const double env = 0.5 + 0.5 * std::sin(i * 0.21) * std::cos(i * 0.047);
        v[static_cast<std::size_t>(i)] = static_cast<float>(top * env);
    }
    return v;
}

struct ScopeCase {
    const char* name;
    QSize size;
    bool vintage;
    int points;
    double over;
};

// The scope on JJ's screen (about 304 x 120), both looks, with and
// without a trace.
const ScopeCase kScopeCases[] = {
    {"vintage-trace", {304, 120}, true,  240, 89.0},
    {"vintage-empty", {304, 120}, true,    0, 50.0},
    {"bars-trace",    {304, 120}, false, 240, 89.0},
    {"bars-tall",     {240, 140}, false, 120, 70.0},
};

template <typename Scope>
void setUpScope(Scope& s, const ScopeCase& c)
{
    s.resize(c.size);
    s.setVintage(c.vintage);
    s.setOverThresholdPct(c.over);
    s.setTrace(envelopeTrace(c.points, 130.0));
}

// Counts the paint events a widget receives.
class PaintCounter : public QObject {
public:
    int paints{0};
protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Paint) {
            ++paints;
        }
        return QObject::eventFilter(watched, event);
    }
};

#ifdef NEREUS_METER_GPU
// Stands in for the spectrum: another GPU widget of the window, redrawn
// with every meter update.
class StandInRhi : public QRhiWidget {
public:
    explicit StandInRhi(QWidget* parent) : QRhiWidget(parent)
    {
#ifdef Q_OS_MAC
        setApi(QRhiWidget::Api::Metal);
#elif defined(Q_OS_WIN)
        setApi(QRhiWidget::Api::Direct3D11);
#endif
    }
protected:
    void render(QRhiCommandBuffer* cb) override
    {
        cb->beginPass(renderTarget(), QColor(0x10, 0x20, 0x30), {1.0f, 0});
        cb->endPass();
    }
};

// A frame of `w` from the GPU (QRhiWidget::grabFramebuffer renders one).
QImage gpuFrame(QRhiWidget& w)
{
    return w.grabFramebuffer();
}
#endif

} // namespace

class TstPaintedTextureWidget : public QObject {
    Q_OBJECT

private slots:
    void meterDrawsAsBefore();
    void scopeDrawsAsBefore();
    void gpuFrameShowsWhatLiesUnder();
    void gpuRedrawsPaintNoRasterWidget();
    void steadyValuePaintsOnce();
    void gpuFrameFollowsResizeAndAnotherWindow();
};

// renderContentForTest of the meter equals the old paintEvent, pixel for
// pixel, at ratio 1 and 2.
void TstPaintedTextureWidget::meterDrawsAsBefore()
{
    std::vector<std::unique_ptr<RefMeter>> refs;
    std::vector<std::unique_ptr<VintageModMeterWidget>> meters;
    for (const MeterCase& c : kMeterCases) {
        refs.push_back(std::make_unique<RefMeter>());
        meters.push_back(std::make_unique<VintageModMeterWidget>());
        setUpMeter(*refs.back(), c);
        setUpMeter(*meters.back(), c);
    }
    QTest::qWait(kNeedleSettleMs);
    for (std::size_t i = 0; i < refs.size(); ++i) {
        refs[i]->setValue(kMeterCases[i].value);
        meters[i]->setValue(kMeterCases[i].value);
    }
    for (std::size_t i = 0; i < refs.size(); ++i) {
        const MeterCase& c = kMeterCases[i];
        for (const qreal dpr : {1.0, 2.0}) {
            const QImage want = referenceFrame(*refs[i], dpr);
            const QImage got = meters[i]->renderContentForTest(dpr);
            const QString diff = frameDifference(want, got);
            QVERIFY2(diff.isEmpty(), qPrintable(QStringLiteral("meter %1, ratio %2: %3")
                                                    .arg(QLatin1String(c.name)).arg(dpr).arg(diff)));
            const QString tag = QStringLiteral("meter-%1-dpr%2").arg(QLatin1String(c.name)).arg(int(dpr));
            saveCapture(want, QStringLiteral("before-") + tag);
            saveCapture(got, QStringLiteral("after-") + tag);
        }
    }
}

// renderContentForTest of the scope equals the old paintEvent.
void TstPaintedTextureWidget::scopeDrawsAsBefore()
{
    for (const ScopeCase& c : kScopeCases) {
        RefScope ref;
        SsbModScopeWidget scope;
        setUpScope(ref, c);
        setUpScope(scope, c);
        for (const qreal dpr : {1.0, 2.0}) {
            const QImage want = referenceFrame(ref, dpr);
            const QImage got = scope.renderContentForTest(dpr);
            const QString diff = frameDifference(want, got);
            QVERIFY2(diff.isEmpty(), qPrintable(QStringLiteral("scope %1, ratio %2: %3")
                                                    .arg(QLatin1String(c.name)).arg(dpr).arg(diff)));
            const QString tag = QStringLiteral("scope-%1-dpr%2").arg(QLatin1String(c.name)).arg(int(dpr));
            saveCapture(want, QStringLiteral("before-") + tag);
            saveCapture(got, QStringLiteral("after-") + tag);
        }
    }
}

// On the GPU the meter's frame is the old drawing over what lies under it:
// its rounded corners show the window's ground, not black.
void TstPaintedTextureWidget::gpuFrameShowsWhatLiesUnder()
{
#ifndef NEREUS_METER_GPU
    QSKIP("no GPU widgets in this build (NEREUS_METER_GPU undefined)");
#else
    NEREUS_SKIP_WITHOUT_QRHI();
    QWidget host;
    host.setAutoFillBackground(true);
    QPalette pal = host.palette();
    pal.setColor(QPalette::Window, kHostColor);
    host.setPalette(pal);
    host.resize(500, 300);
    const MeterCase& mc = kMeterCases[0];
    auto* meter = new VintageModMeterWidget(&host);
    meter->move(10, 10);
    setUpMeter(*meter, mc);
    RefMeter refMeter;
    setUpMeter(refMeter, mc);
    const ScopeCase& sc = kScopeCases[0];
    auto* scope = new SsbModScopeWidget(&host);
    scope->move(170, 10);
    setUpScope(*scope, sc);
    RefScope refScope;
    setUpScope(refScope, sc);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    QTest::qWait(kNeedleSettleMs);
    refMeter.setValue(mc.value);
    meter->setValue(mc.value);
    // The resting needle is drawn within kNeedleSettledPct of the target;
    // one more drawing puts it on the target, as the reference's.
    meter->requestRepaint();

    const qreal dpr = meter->devicePixelRatioF();
    const QImage meterFrame = gpuFrame(*meter);
    QVERIFY2(!meterFrame.isNull(), "no GPU frame of the meter");
    const QImage wantMeter = referenceFrame(refMeter, dpr, kHostColor);
    QString diff = frameDifference(wantMeter, meterFrame);
    QVERIFY2(diff.isEmpty(), qPrintable(QStringLiteral("meter frame: ") + diff));
    // The corner outside the bezel is the window's ground.
    QCOMPARE(meterFrame.convertToFormat(QImage::Format_ARGB32_Premultiplied).pixel(1, 1),
             kHostColor.rgba());
    saveCapture(meterFrame, QStringLiteral("after-gpu-meter-%1-dpr%2").arg(QLatin1String(mc.name)).arg(dpr));

    const QImage scopeFrame = gpuFrame(*scope);
    QVERIFY2(!scopeFrame.isNull(), "no GPU frame of the scope");
    diff = frameDifference(referenceFrame(refScope, dpr, kHostColor), scopeFrame);
    QVERIFY2(diff.isEmpty(), qPrintable(QStringLiteral("scope frame: ") + diff));
    saveCapture(scopeFrame, QStringLiteral("after-gpu-scope-%1-dpr%2").arg(QLatin1String(sc.name)).arg(dpr));
#endif
}

// A value change on either meter is a texture-only redraw: a raster
// sibling receives no paint event while the meter and the scope update 50
// times beside a GPU widget that redraws with them.
void TstPaintedTextureWidget::gpuRedrawsPaintNoRasterWidget()
{
#ifndef NEREUS_METER_GPU
    QSKIP("no GPU widgets in this build (NEREUS_METER_GPU undefined)");
#else
    NEREUS_SKIP_WITHOUT_QRHI();
    QWidget host;
    host.resize(640, 300);
    auto* meter = new VintageModMeterWidget(&host);
    meter->setGeometry(10, 10, 150, 132);
    auto* scope = new SsbModScopeWidget(&host);
    scope->setGeometry(170, 10, 304, 120);
    auto* standIn = new StandInRhi(&host);
    standIn->setGeometry(10, 150, 460, 140);
    auto* raster = new QWidget(&host);
    raster->setGeometry(480, 10, 150, 120);
    raster->setAutoFillBackground(true);
    PaintCounter counter;
    raster->installEventFilter(&counter);
    QSignalSpy meterFrames(meter, &QRhiWidget::frameSubmitted);
    QSignalSpy scopeFrames(scope, &QRhiWidget::frameSubmitted);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    QCOMPARE(NativeWindowFrames::waitForFrames(*meter, meterFrames, 1, kFrameTimeoutMs),
             NativeWindowFrames::FrameWait::Submitted);
    QCOMPARE(NativeWindowFrames::waitForFrames(*scope, scopeFrames, 1, kFrameTimeoutMs),
             NativeWindowFrames::FrameWait::Submitted);
    QTest::qWait(300);
    counter.paints = 0;
    const quint64 meterPaints = meter->contentPaintCount();
    const quint64 scopePaints = scope->contentPaintCount();
    const qsizetype meterFramesBefore = meterFrames.count();

    for (int i = 0; i < kUpdates; ++i) {
        meter->setValue((i % 2 == 0) ? 40.0 : 90.0);
        meter->setPeakValue(90.0 + i * 0.1);
        scope->setTrace(envelopeTrace(240, 60.0 + i));
        standIn->update();
        QTest::qWait(16);
    }
    QTest::qWait(100);
    QCOMPARE(counter.paints, 0);
    QVERIFY2(meter->contentPaintCount() > meterPaints, "the meter drew nothing new");
    QVERIFY2(scope->contentPaintCount() > scopePaints, "the scope drew nothing new");
    QVERIFY2(meterFrames.count() > meterFramesBefore, "the meter submitted no frame");
#endif
}

// 50 updates with an unchanged value paint the image once.
void TstPaintedTextureWidget::steadyValuePaintsOnce()
{
#ifndef NEREUS_METER_GPU
    QSKIP("no GPU widgets in this build (NEREUS_METER_GPU undefined)");
#else
    NEREUS_SKIP_WITHOUT_QRHI();
    QWidget host;
    host.resize(500, 160);
    auto* meter = new VintageModMeterWidget(&host);
    meter->setGeometry(10, 10, 150, 132);
    // The needle starts on 0: a reading of 0 is steady from the start.
    meter->setCaption(QStringLiteral("PEAK"));
    meter->setValue(0.0);
    meter->setPeakValue(-1.0);
    auto* scope = new SsbModScopeWidget(&host);
    scope->setGeometry(170, 10, 304, 120);
    const std::vector<float> trace = envelopeTrace(240, 80.0);
    scope->setTrace(trace);
    QSignalSpy meterFrames(meter, &QRhiWidget::frameSubmitted);
    QSignalSpy scopeFrames(scope, &QRhiWidget::frameSubmitted);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    QCOMPARE(NativeWindowFrames::waitForFrames(*meter, meterFrames, 1, kFrameTimeoutMs),
             NativeWindowFrames::FrameWait::Submitted);
    QCOMPARE(NativeWindowFrames::waitForFrames(*scope, scopeFrames, 1, kFrameTimeoutMs),
             NativeWindowFrames::FrameWait::Submitted);
    QTest::qWait(200);
    for (int i = 0; i < kUpdates; ++i) {
        meter->setValue(0.0);
        meter->setPeakValue(-1.0);
        meter->setLit(true);
        scope->setTrace(trace);
        scope->setOverThresholdPct(89.0);
        QTest::qWait(5);
    }
    QTest::qWait(100);
    QCOMPARE(meter->contentPaintCount(), quint64(1));
    QCOMPARE(scope->contentPaintCount(), quint64(1));
#endif
}

// A resize rebuilds the image at the new size; a move into another window
// (another QRhi on Direct3D 11) draws there, over that window's ground.
void TstPaintedTextureWidget::gpuFrameFollowsResizeAndAnotherWindow()
{
#ifndef NEREUS_METER_GPU
    QSKIP("no GPU widgets in this build (NEREUS_METER_GPU undefined)");
#else
    NEREUS_SKIP_WITHOUT_QRHI();
    QWidget host;
    host.setAutoFillBackground(true);
    QPalette pal = host.palette();
    pal.setColor(QPalette::Window, kHostColor);
    host.setPalette(pal);
    host.resize(400, 260);
    const MeterCase& c = kMeterCases[1];
    auto* meter = new VintageModMeterWidget(&host);
    meter->move(10, 10);
    setUpMeter(*meter, c);
    RefMeter ref;
    setUpMeter(ref, c);
    host.show();
    QVERIFY(QTest::qWaitForWindowExposed(&host));
    QVERIFY(!gpuFrame(*meter).isNull());

    meter->resize(220, 180);
    ref.resize(220, 180);
    qreal dpr = meter->devicePixelRatioF();
    QImage frame = gpuFrame(*meter);
    QCOMPARE(frame.size(), QSize(220, 180) * dpr);
    QString diff = frameDifference(referenceFrame(ref, dpr, kHostColor), frame);
    QVERIFY2(diff.isEmpty(), qPrintable(QStringLiteral("after the resize: ") + diff));

    const QColor otherGround(0x30, 0x24, 0x18);
    QWidget other;
    other.setAutoFillBackground(true);
    QPalette otherPal = other.palette();
    otherPal.setColor(QPalette::Window, otherGround);
    other.setPalette(otherPal);
    other.resize(400, 260);
    other.move(host.pos() + QPoint(40, 40));
    other.show();
    QVERIFY(QTest::qWaitForWindowExposed(&other));
    meter->setParent(&other);
    meter->move(20, 20);
    meter->show();
    QTest::qWait(200);
    dpr = meter->devicePixelRatioF();
    frame = gpuFrame(*meter);
    QVERIFY2(!frame.isNull(), "no GPU frame in the other window");
    diff = frameDifference(referenceFrame(ref, dpr, otherGround), frame);
    QVERIFY2(diff.isEmpty(), qPrintable(QStringLiteral("in the other window: ") + diff));
#endif
}

QTEST_MAIN(TstPaintedTextureWidget)
#include "tst_painted_texture_widget.moc"
