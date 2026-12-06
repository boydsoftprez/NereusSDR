// no-port-check: NereusSDR-original tests for BandwidthTraceGeometry.
// Modification history (NereusSDR):
//   2026-11-26 - Written: the filter pane's trace mesh. The fill reaches
//                 from the curve to the plot's foot with the gradient's
//                 colors, the passband fill stays inside its edges, each
//                 halo pass is a strip of its width with a one-pixel ramp,
//                 corners leave no gap, short curves give nothing, and 400
//                 points build in under half a millisecond. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-03 - A realtime test: the half-millisecond build is timed
//                 alone, after the other tests, and a failure prints the
//                 load average. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
#include <QtTest>
#include <QElapsedTimer>

#include <algorithm>
#include <cmath>
#include <numbers>

#include "gui/widgets/BandwidthTraceGeometry.h"

#include "RealtimeTestLoad.h"

using namespace NereusSDR;

namespace {

constexpr double kEps = 1e-3;

// The pane pixel a vertex stands for.
QPointF paneOf(const BandwidthTraceVertex& v, const QSizeF& size)
{
    return {(v.x + 1.0) / 2.0 * size.width(), (1.0 - v.y) / 2.0 * size.height()};
}

QPen pen(double width, const QColor& color, bool round)
{
    QPen p(color, width);
    if (round) {
        p.setJoinStyle(Qt::RoundJoin);
        p.setCapStyle(Qt::RoundCap);
    }
    return p;
}

BandwidthTraceStyle testStyle()
{
    BandwidthTraceStyle s;
    s.fillTop = QColor(200, 150, 50, 96);
    s.fillBottom = QColor(200, 150, 50, 0);
    s.innerTop = QColor(200, 150, 50, 150);
    s.innerBottom = QColor(200, 150, 50, 64);
    s.passXl = 5.0;
    s.passXh = 15.0;
    s.glowPens = {pen(8.0, QColor(200, 150, 50, 14), true), pen(4.0, QColor(200, 150, 50, 30), true),
                  pen(2.5, QColor(200, 150, 50, 60), true)};
    s.linePen = pen(0.75, QColor(200, 150, 50), false);
    s.averagePen = pen(1.0, QColor(90, 90, 90, 60), false);
    s.devicePixelRatio = 1.0;
    return s;
}

const QVector<QPointF> kVee = {QPointF(0, 10), QPointF(10, 0), QPointF(20, 10)};
const QRectF kPlot(0, 0, 20, 10);
const QSizeF kSize(20, 10);

double triangleArea(const QPointF& a, const QPointF& b, const QPointF& c)
{
    return std::abs((b.x() - a.x()) * (c.y() - a.y()) - (c.x() - a.x()) * (b.y() - a.y())) / 2.0;
}

bool inTriangle(const QPointF& p, const QPointF& a, const QPointF& b, const QPointF& c)
{
    const auto side = [](const QPointF& p0, const QPointF& p1, const QPointF& q) {
        return (p1.x() - p0.x()) * (q.y() - p0.y()) - (p1.y() - p0.y()) * (q.x() - p0.x());
    };
    const double d0 = side(a, b, p);
    const double d1 = side(b, c, p);
    const double d2 = side(c, a, p);
    const bool neg = d0 < -1e-9 || d1 < -1e-9 || d2 < -1e-9;
    const bool pos = d0 > 1e-9 || d1 > 1e-9 || d2 > 1e-9;
    return !(neg && pos);
}

// The draws of one layer.
QVector<BandwidthTraceDraw> drawsOf(const BandwidthTraceMesh& mesh, int layer)
{
    QVector<BandwidthTraceDraw> out;
    for (const BandwidthTraceDraw& d : mesh.draws) {
        if (d.layer == layer) {
            out.append(d);
        }
    }
    return out;
}

bool covered(const BandwidthTraceMesh& mesh, const BandwidthTraceDraw& d, const QPointF& p)
{
    for (int i = d.first; i + 2 < d.first + d.count; i += 3) {
        const QPointF a = paneOf(mesh.triangles[i], kSize);
        const QPointF b = paneOf(mesh.triangles[i + 1], kSize);
        const QPointF c = paneOf(mesh.triangles[i + 2], kSize);
        if (triangleArea(a, b, c) > 1e-9 && inTriangle(p, a, b, c)) {
            return true;
        }
    }
    return false;
}

double distanceToSegment(const QPointF& p, const QPointF& a, const QPointF& b)
{
    const QPointF ab = b - a;
    const double l2 = ab.x() * ab.x() + ab.y() * ab.y();
    const double t = (l2 > 0.0) ? std::clamp(((p.x() - a.x()) * ab.x() + (p.y() - a.y()) * ab.y()) / l2, 0.0, 1.0)
                                : 0.0;
    const QPointF q = a + ab * t;
    return std::hypot(p.x() - q.x(), p.y() - q.y());
}

double distanceToPolyline(const QPointF& p, const QVector<QPointF>& line)
{
    double best = std::numeric_limits<double>::max();
    for (int i = 0; i + 1 < line.size(); ++i) {
        best = std::min(best, distanceToSegment(p, line[i], line[i + 1]));
    }
    return best;
}

} // namespace

class TstBandwidthTraceGeometry : public QObject {
    Q_OBJECT

private slots:
    void cleanup() { NereusSDR::RealtimeTestLoad::printLoadAverageIfFailed(); }

    void theFillRunsFromTheCurveToThePlotFoot()
    {
        const BandwidthTraceStyle style = testStyle();
        const BandwidthTraceMesh mesh = buildBandwidthTraceMesh(kVee, style, kPlot, kSize);
        const QVector<BandwidthTraceDraw> fill = drawsOf(mesh, 1);
        QCOMPARE(fill.size(), 1);
        const BandwidthTraceDraw d = fill.front();
        QVERIFY(d.count > 0 && d.count % 3 == 0);
        double area = 0.0;
        for (int i = d.first; i < d.first + d.count; ++i) {
            const BandwidthTraceVertex& v = mesh.triangles[i];
            const QPointF p = paneOf(v, kSize);
            // On the foot or on the curve, nowhere else.
            const double curveY = (p.x() <= 10.0) ? 10.0 - p.x() : p.x() - 10.0;
            QVERIFY2(std::abs(p.y() - kPlot.bottom()) < kEps || std::abs(p.y() - curveY) < kEps,
                     qPrintable(QStringLiteral("vertex (%1, %2)").arg(p.x()).arg(p.y())));
            // The gradient, linear in y from the top color to the bottom one.
            const double t = (p.y() - kPlot.top()) / kPlot.height();
            QVERIFY(std::abs(v.a - (style.fillTop.alphaF() * (1 - t) + style.fillBottom.alphaF() * t)) < kEps);
            QVERIFY(std::abs(v.r - style.fillTop.redF()) < kEps);
            QVERIFY(std::abs(v.g - style.fillTop.greenF()) < kEps);
            QVERIFY(std::abs(v.b - style.fillTop.blueF()) < kEps);
        }
        for (int i = d.first; i < d.first + d.count; i += 3) {
            area += triangleArea(paneOf(mesh.triangles[i], kSize), paneOf(mesh.triangles[i + 1], kSize),
                                 paneOf(mesh.triangles[i + 2], kSize));
        }
        // Exactly the area under the vee: half of 20 x 10.
        QVERIFY2(std::abs(area - 100.0) < kEps, qPrintable(QString::number(area)));
    }

    void thePassbandFillStaysInsideItsEdges()
    {
        const BandwidthTraceStyle style = testStyle();
        const BandwidthTraceMesh mesh = buildBandwidthTraceMesh(kVee, style, kPlot, kSize);
        const QVector<BandwidthTraceDraw> inner = drawsOf(mesh, 2);
        QCOMPARE(inner.size(), 1);
        const BandwidthTraceDraw d = inner.front();
        double area = 0.0;
        for (int i = d.first; i < d.first + d.count; ++i) {
            const QPointF p = paneOf(mesh.triangles[i], kSize);
            QVERIFY(p.x() >= style.passXl - kEps && p.x() <= style.passXh + kEps);
            const double t = (p.y() - kPlot.top()) / kPlot.height();
            QVERIFY(std::abs(mesh.triangles[i].a
                             - (style.innerTop.alphaF() * (1 - t) + style.innerBottom.alphaF() * t)) < kEps);
        }
        for (int i = d.first; i < d.first + d.count; i += 3) {
            area += triangleArea(paneOf(mesh.triangles[i], kSize), paneOf(mesh.triangles[i + 1], kSize),
                                 paneOf(mesh.triangles[i + 2], kSize));
        }
        // Under the vee from x 5 to x 15: 37.5 on each side of the tip.
        QVERIFY2(std::abs(area - 75.0) < kEps, qPrintable(QString::number(area)));
    }

    void eachHaloPassIsAStripOfItsWidthWithAOnePixelRamp_data()
    {
        QTest::addColumn<int>("pass");
        QTest::addColumn<qreal>("dpr");
        QTest::newRow("widest, ratio 1") << 0 << qreal(1.0);
        QTest::newRow("middle, ratio 1") << 1 << qreal(1.0);
        QTest::newRow("narrowest, ratio 1") << 2 << qreal(1.0);
        QTest::newRow("widest, ratio 2") << 0 << qreal(2.0);
        QTest::newRow("narrowest, ratio 1.5") << 2 << qreal(1.5);
    }

    void eachHaloPassIsAStripOfItsWidthWithAOnePixelRamp()
    {
        QFETCH(int, pass);
        QFETCH(qreal, dpr);
        BandwidthTraceStyle style = testStyle();
        style.devicePixelRatio = dpr;
        const BandwidthTraceMesh mesh = buildBandwidthTraceMesh(kVee, style, kPlot, kSize);
        const QPen& glow = style.glowPens[static_cast<size_t>(pass)];
        const double half = glow.widthF() / 2.0;
        const double px = 1.0 / dpr;
        const double hIn = half - px / 2.0;
        const double hOut = half + px / 2.0;
        const QVector<BandwidthTraceDraw> draws = drawsOf(mesh, 3 + pass);
        // The full part, then the ramps.
        QCOMPARE(draws.size(), 2);
        double widest = 0.0;
        int outerEdge = 0;
        for (int k = 0; k < draws.size(); ++k) {
            for (int i = draws[k].first; i < draws[k].first + draws[k].count; ++i) {
                const BandwidthTraceVertex& v = mesh.triangles[i];
                const double d = distanceToPolyline(paneOf(v, kSize), kVee);
                widest = std::max(widest, d);
                if (k == 0) {
                    // Full alpha everywhere in the full part.
                    QVERIFY(std::abs(v.a - glow.color().alphaF()) < kEps);
                    QVERIFY2(d <= hIn + kEps, qPrintable(QStringLiteral("full part at %1, past %2").arg(d).arg(hIn)));
                } else if (v.a == 0.0f) {
                    // Zero at the outer edge of the ramp, never past it (an
                    // edge vertex inside a corner sits nearer the other leg).
                    QVERIFY2(d <= hOut + kEps, qPrintable(QStringLiteral("ramp edge at %1").arg(d)));
                    if (std::abs(d - hOut) < kEps) {
                        ++outerEdge;
                    }
                } else {
                    // Full on its inner edge (the center line included).
                    QVERIFY2(d <= hIn + kEps, qPrintable(QStringLiteral("ramp vertex at %1").arg(d)));
                    QVERIFY(std::abs(v.a - glow.color().alphaF()) < kEps);
                }
            }
        }
        // As wide as the pen, plus half a device pixel of ramp each side.
        QVERIFY2(std::abs(widest - hOut) < kEps, qPrintable(QString::number(widest)));
        QVERIFY(outerEdge > 0);
    }

    // Every point well inside the stroke is covered by its full part, at the
    // sharp tip of the vee (a fan) and along a gentle bend (shared vertices).
    void cornersLeaveNoGap_data()
    {
        QTest::addColumn<QVector<QPointF>>("curve");
        QTest::addColumn<QPointF>("corner");
        QTest::newRow("sharp") << kVee << QPointF(10, 0);
        QTest::newRow("gentle") << QVector<QPointF>{QPointF(0, 10), QPointF(10, 9.5), QPointF(20, 10)}
                                << QPointF(10, 9.5);
    }

    void cornersLeaveNoGap()
    {
        QFETCH(QVector<QPointF>, curve);
        QFETCH(QPointF, corner);
        const BandwidthTraceStyle style = testStyle();
        const BandwidthTraceMesh mesh = buildBandwidthTraceMesh(curve, style, kPlot, kSize);
        for (int pass = 0; pass < 3; ++pass) {
            const double half = style.glowPens[static_cast<size_t>(pass)].widthF() / 2.0;
            const BandwidthTraceDraw full = drawsOf(mesh, 3 + pass).front();
            for (int k = 0; k < 72; ++k) {
                const double angle = 2.0 * std::numbers::pi * k / 72.0;
                for (double r : {0.0, 0.3, 0.6, 0.9}) {
                    const double reach = r * (half - 0.5);
                    const QPointF p = corner + QPointF(std::cos(angle), std::sin(angle)) * reach;
                    QVERIFY2(covered(mesh, full, p),
                             qPrintable(QStringLiteral("pass %1: (%2, %3) uncovered").arg(pass).arg(p.x()).arg(p.y())));
                }
            }
        }
    }

    void shortCurvesGiveNothing()
    {
        const BandwidthTraceStyle style = testStyle();
        const BandwidthTraceMesh none = buildBandwidthTraceMesh({}, style, kPlot, kSize);
        QVERIFY(none.triangles.isEmpty());
        QVERIFY(none.draws.isEmpty());
        const BandwidthTraceMesh one = buildBandwidthTraceMesh({QPointF(3, 4)}, style, kPlot, kSize);
        QVERIFY(one.triangles.isEmpty());
        QVERIFY(one.draws.isEmpty());
    }

    void theDrawsCoverEveryVertexOnce()
    {
        BandwidthTraceStyle style = testStyle();
        style.average = {QPointF(0, 8), QPointF(10, 7), QPointF(20, 8)};
        const BandwidthTraceMesh mesh = buildBandwidthTraceMesh(kVee, style, kPlot, kSize);
        int next = 0;
        int lastLayer = 0;
        for (const BandwidthTraceDraw& d : mesh.draws) {
            QCOMPARE(d.first, next);
            QVERIFY(d.count > 0 && d.count % 3 == 0);
            QVERIFY(d.layer >= lastLayer);
            lastLayer = d.layer;
            next += d.count;
        }
        QCOMPARE(next, int(mesh.triangles.size()));
        // Fill, passband, three halo passes, the line and the average line.
        QCOMPARE(lastLayer, 7);
    }

    // kTraceMaxPoints (LongpathContent.cpp) points across a 2560 pixel pane,
    // a noisy floor with a carrier, as the pane gets 20 times a second.
    void fourHundredPointsBuildInUnderHalfAMillisecond()
    {
        constexpr int kPoints = 400;
        const QSizeF size(2560, 140);
        const QRectF plot(6, 36, 2547, 82);
        BandwidthTraceStyle style = testStyle();
        style.passXl = 1100;
        style.passXh = 1500;
        style.devicePixelRatio = 1.5;
        QVector<QPointF> curve(kPoints);
        for (int i = 0; i < kPoints; ++i) {
            const double x = plot.left() + plot.width() * i / (kPoints - 1.0);
            double y = plot.bottom() - 10.0 - 8.0 * std::sin(i * 1.7) - 4.0 * std::sin(i * 0.37);
            if (i == 200) {
                y = plot.top();
            }
            curve[i] = QPointF(x, std::clamp(y, plot.top(), plot.bottom()));
            style.average.append(QPointF(x, plot.bottom() - 10.0));
        }
        BandwidthTraceMesh mesh;
        for (int i = 0; i < 5; ++i) {
            buildBandwidthTraceMesh(curve, style, plot, size, mesh);
        }
        QVector<qint64> ns;
        QElapsedTimer timer;
        for (int i = 0; i < 21; ++i) {
            timer.start();
            buildBandwidthTraceMesh(curve, style, plot, size, mesh);
            ns.append(timer.nsecsElapsed());
        }
        std::sort(ns.begin(), ns.end());
        const qint64 median = ns[ns.size() / 2];
        qInfo().noquote() << QStringLiteral("400 points: %1 vertices, median %2 us, fastest %3 us")
                                 .arg(mesh.triangles.size()).arg(median / 1000.0, 0, 'f', 1)
                                 .arg(ns.front() / 1000.0, 0, 'f', 1);
        QVERIFY(!mesh.triangles.isEmpty());
        QVERIFY2(median < 500000, qPrintable(QStringLiteral("median %1 ns").arg(median)));
    }
};

QTEST_MAIN(TstBandwidthTraceGeometry)
#include "tst_bandwidth_trace_geometry.moc"
