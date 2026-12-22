// src/gui/widgets/BandwidthTraceGeometry.cpp
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-12-12 - Allocate the vertices of each primitive together.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-26 - Written: the filter pane's curve, its fills, halo and
//                 average line as GPU triangles (see the header). J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.

#include "gui/widgets/BandwidthTraceGeometry.h"

#include <QVarLengthArray>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace NereusSDR {

namespace {

// A join keeps shared (mitered) vertices while the miter is at most this
// many half widths long: the corner then stands at most 8 % of a half
// width past where a round or bevel join would end, under a pixel for
// every pen the pane has. A sharper corner is closed with a fan.
constexpr double kMiterLimit = 1.08;

// The angle one triangle of a round join or cap spans: 16 to the circle.
constexpr double kRoundStep = std::numbers::pi / 8.0;

// Points closer than this are one point.
constexpr double kSamePoint = 1e-6;

struct Rgba {
    float r;
    float g;
    float b;
    float a;
};

Rgba rgbaOf(const QColor& c, double alphaScale = 1.0)
{
    return {static_cast<float>(c.redF()), static_cast<float>(c.greenF()),
            static_cast<float>(c.blueF()), static_cast<float>(c.alphaF() * alphaScale)};
}

Rgba mix(const Rgba& a, const Rgba& b, double t)
{
    const auto f = static_cast<float>(t);
    return {a.r + (b.r - a.r) * f, a.g + (b.g - a.g) * f,
            a.b + (b.b - a.b) * f, a.a + (b.a - a.a) * f};
}

double dot(const QPointF& a, const QPointF& b)
{
    return a.x() * b.x() + a.y() * b.y();
}

double cross(const QPointF& a, const QPointF& b)
{
    return a.x() * b.y() - a.y() * b.x();
}

double length(const QPointF& v)
{
    return std::sqrt(v.x() * v.x() + v.y() * v.y());
}

// Appends triangles in NDC to one vertex list.
class Emitter
{
public:
    Emitter(QVector<BandwidthTraceVertex>& out, const QSizeF& size)
        : m_out(out)
        , m_sx(size.width() > 0.0 ? 2.0 / size.width() : 0.0)
        , m_sy(size.height() > 0.0 ? 2.0 / size.height() : 0.0)
    {
    }

    BandwidthTraceVertex vertex(const QPointF& p, const Rgba& c) const
    {
        return {static_cast<float>(p.x() * m_sx - 1.0),
                static_cast<float>(1.0 - p.y() * m_sy),
                c.r, c.g, c.b, c.a};
    }

    // Grow the pre-reserved list once per primitive. A quad shares two
    // corners, so it only needs four coordinate transforms.
    BandwidthTraceVertex* allocate(qsizetype count)
    {
        const qsizetype first = m_out.size();
        m_out.resize(first + count);
        return m_out.data() + first;
    }

    void triangle(const QPointF& p0, const Rgba& c0, const QPointF& p1, const Rgba& c1,
                  const QPointF& p2, const Rgba& c2)
    {
        auto* v = allocate(3);
        v[0] = vertex(p0, c0);
        v[1] = vertex(p1, c1);
        v[2] = vertex(p2, c2);
    }

    // a, b, c, d in order around the quad.
    void quad(const QPointF& a, const Rgba& ca, const QPointF& b, const Rgba& cb,
              const QPointF& c, const Rgba& cc, const QPointF& d, const Rgba& cd)
    {
        auto* v = allocate(6);
        v[0] = vertex(a, ca);
        v[1] = vertex(b, cb);
        v[2] = vertex(c, cc);
        v[3] = v[0];
        v[4] = v[2];
        v[5] = vertex(d, cd);
    }

private:
    QVector<BandwidthTraceVertex>& m_out;
    double m_sx;
    double m_sy;
};

// The area between the curve and plot.bottom(), x limited to [xl, xh],
// colored by a vertical gradient from plot.top() to plot.bottom(). The
// color is linear in y, so the GPU's interpolation inside each triangle is
// the gradient itself.
void fillUnder(const QVector<QPointF>& curve, const QRectF& plot, const QColor& top,
               const QColor& bottom, double xl, double xh, Emitter& e)
{
    const Rgba ct = rgbaOf(top);
    const Rgba cb = rgbaOf(bottom);
    const double y0 = plot.top();
    const double h = plot.height();
    const double base = plot.bottom();
    const auto colorAt = [&](double y) {
        const double t = (h > 0.0) ? std::clamp((y - y0) / h, 0.0, 1.0) : 0.0;
        return mix(ct, cb, t);
    };
    const Rgba cBase = colorAt(base);
    for (int i = 0; i + 1 < curve.size(); ++i) {
        const QPointF& p0 = curve[i];
        const QPointF& p1 = curve[i + 1];
        const double dx = p1.x() - p0.x();
        if (dx <= 0.0) {
            continue;
        }
        const double x0 = std::max(p0.x(), xl);
        const double x1 = std::min(p1.x(), xh);
        if (x1 <= x0) {
            continue;
        }
        const double ya = p0.y() + (p1.y() - p0.y()) * (x0 - p0.x()) / dx;
        const double yb = p0.y() + (p1.y() - p0.y()) * (x1 - p0.x()) / dx;
        e.quad(QPointF(x0, ya), colorAt(ya), QPointF(x1, yb), colorAt(yb),
               QPointF(x1, base), cBase, QPointF(x0, base), cBase);
    }
}

// One pen along an open polyline: the full-alpha part into `core`, the
// one-device-pixel ramps into `ramp` (see the header).
void strokePolyline(const QVector<QPointF>& points, const QPen& pen, double dpr,
                    Emitter& core, Emitter& ramp)
{
    if (pen.style() == Qt::NoPen || points.size() < 2) {
        return;
    }
    const double px = 1.0 / std::max(dpr, 0.01);
    // A zero width is Qt's cosmetic pen, one device pixel.
    const double width = (pen.widthF() > 0.0) ? pen.widthF() : px;
    const double half = width / 2.0;
    const double hOut = half + px / 2.0;
    const double hIn = std::max(half - px / 2.0, 0.0);
    const double scale = std::min(1.0, width / (hIn + hOut));
    const Rgba c = rgbaOf(pen.color(), scale);
    const Rgba c0{c.r, c.g, c.b, 0.0f};
    const bool round = pen.joinStyle() == Qt::RoundJoin;

    QVarLengthArray<QPointF, 512> p;
    for (const QPointF& q : points) {
        if (p.isEmpty() || length(q - p.back()) > kSamePoint) {
            p.append(q);
        }
    }
    const qsizetype n = p.size();
    if (n < 2) {
        return;
    }
    const qsizetype m = n - 1;

    QVarLengthArray<QPointF, 512> dir(m);
    QVarLengthArray<QPointF, 512> nrm(m);
    QVarLengthArray<double, 512> len(m);
    for (qsizetype i = 0; i < m; ++i) {
        const QPointF d = p[i + 1] - p[i];
        const double l = length(d);
        len[i] = l;
        dir[i] = d / l;
        nrm[i] = QPointF(-dir[i].y(), dir[i].x());
    }
    if (pen.capStyle() == Qt::SquareCap) {
        p[0] -= dir[0] * half;
        p[n - 1] += dir[m - 1] * half;
        len[0] += half;
        len[m - 1] += half;
    }

    // Joint j sits between segment j - 1 and segment j. Shared: both
    // strips meet on the miter, offset miter[j] per unit of distance.
    QVarLengthArray<bool, 512> shared(n);
    QVarLengthArray<QPointF, 512> miter(n);
    shared[0] = false;
    shared[n - 1] = false;
    for (qsizetype j = 1; j < m; ++j) {
        shared[j] = false;
        const QPointF sum = nrm[j - 1] + nrm[j];
        const double l = length(sum);
        if (l < 1e-6) {
            continue;
        }
        const QPointF md = sum / l;
        const double cosHalf = dot(md, nrm[j - 1]);
        if (cosHalf <= 0.0 || 1.0 / cosHalf > kMiterLimit) {
            continue;
        }
        // The inner corner reaches this far back along each segment; past
        // half a segment the strips would fold over.
        const double tanHalf = std::sqrt(std::max(0.0, 1.0 - cosHalf * cosHalf)) / cosHalf;
        if (hOut * tanHalf > 0.5 * std::min(len[j - 1], len[j])) {
            continue;
        }
        shared[j] = true;
        miter[j] = md / cosHalf;
    }

    // A fan around `at` from direction u0, turning by `angle` (sign gives
    // the way), in `steps` triangles.
    const auto fan = [&](const QPointF& at, const QPointF& u0, double angle, int steps) {
        const double stepCos = std::cos(angle / steps);
        const double stepSin = std::sin(angle / steps);
        QPointF a = u0;
        for (int k = 1; k <= steps; ++k) {
            const QPointF b(a.x() * stepCos - a.y() * stepSin, a.x() * stepSin + a.y() * stepCos);
            if (hIn > 0.0) {
                core.triangle(at, c, at + a * hIn, c, at + b * hIn, c);
            }
            ramp.quad(at + a * hIn, c, at + a * hOut, c0, at + b * hOut, c0, at + b * hIn, c);
            a = b;
        }
    };

    for (qsizetype i = 0; i < m; ++i) {
        const QPointF& a = p[i];
        const QPointF& b = p[i + 1];
        const QPointF oa = shared[i] ? miter[i] : nrm[i];
        const QPointF ob = shared[i + 1] ? miter[i + 1] : nrm[i];
        if (hIn > 0.0) {
            core.quad(a - oa * hIn, c, a + oa * hIn, c, b + ob * hIn, c, b - ob * hIn, c);
        }
        ramp.quad(a - oa * hOut, c0, a - oa * hIn, c, b - ob * hIn, c, b - ob * hOut, c0);
        ramp.quad(a + oa * hIn, c, a + oa * hOut, c0, b + ob * hOut, c0, b + ob * hIn, c);

        const qsizetype j = i + 1;
        if (j < m && !shared[j]) {
            // The outside of the corner: the side the next segment turns
            // away from.
            const double side = (dot(dir[j], nrm[j - 1]) > 0.0) ? -1.0 : 1.0;
            const QPointF u0 = nrm[j - 1] * side;
            const QPointF u1 = nrm[j] * side;
            const double angle = std::acos(std::clamp(dot(u0, u1), -1.0, 1.0));
            double turn = cross(u0, u1);
            if (std::abs(turn) < 1e-9) {
                // Straight back: round the end, through the incoming way.
                turn = (dot(QPointF(-u0.y(), u0.x()), dir[j - 1]) > 0.0) ? 1.0 : -1.0;
            }
            const double signedAngle = (turn > 0.0) ? angle : -angle;
            const int steps = round ? std::max(1, static_cast<int>(std::ceil(angle / kRoundStep))) : 1;
            fan(b, u0, signedAngle, steps);
        }
    }

    if (pen.capStyle() == Qt::RoundCap) {
        // Turning a normal by +90 degrees gives minus the direction.
        const int steps = static_cast<int>(std::ceil(std::numbers::pi / kRoundStep));
        fan(p[0], nrm[0], std::numbers::pi, steps);
        fan(p[n - 1], nrm[m - 1], -std::numbers::pi, steps);
    }
}

} // namespace

BandwidthTraceMesh buildBandwidthTraceMesh(const QVector<QPointF>& curve,
                                           const BandwidthTraceStyle& style,
                                           const QRectF& plot,
                                           const QSizeF& pixelSize)
{
    BandwidthTraceMesh mesh;
    buildBandwidthTraceMesh(curve, style, plot, pixelSize, mesh);
    return mesh;
}

void buildBandwidthTraceMesh(const QVector<QPointF>& curve,
                             const BandwidthTraceStyle& style,
                             const QRectF& plot,
                             const QSizeF& pixelSize,
                             BandwidthTraceMesh& out)
{
    out.triangles.resize(0);
    out.draws.resize(0);
    if (curve.size() < 2) {
        return;
    }
    // About what a noisy trace takes; more only grows the list once.
    out.triangles.reserve(curve.size() * 200);

    // The ramps of one stroke wait here until its full part is in.
    thread_local QVector<BandwidthTraceVertex> ramps;

    Emitter main(out.triangles, pixelSize);
    int layer = 0;
    const auto close = [&](int first) {
        ++layer;
        const int count = static_cast<int>(out.triangles.size()) - first;
        if (count > 0) {
            out.draws.append({first, count, layer});
        }
    };

    int first = static_cast<int>(out.triangles.size());
    constexpr double kAll = std::numeric_limits<double>::infinity();
    fillUnder(curve, plot, style.fillTop, style.fillBottom, -kAll, kAll, main);
    close(first);

    first = static_cast<int>(out.triangles.size());
    if (style.passXh > style.passXl) {
        fillUnder(curve, plot, style.innerTop, style.innerBottom, style.passXl, style.passXh, main);
    }
    close(first);

    // The strokes follow the closed trace path: up from the plot's foot to
    // the first point, along the curve, down to the foot again.
    thread_local QVector<QPointF> path;
    path.resize(0);
    path.reserve(curve.size() + 2);
    path.append(QPointF(curve.front().x(), plot.bottom()));
    path.append(curve);
    path.append(QPointF(curve.back().x(), plot.bottom()));

    const auto stroke = [&](const QVector<QPointF>& points, const QPen& pen) {
        ramps.resize(0);
        Emitter rampOut(ramps, pixelSize);
        const int coreFirst = static_cast<int>(out.triangles.size());
        strokePolyline(points, pen, style.devicePixelRatio, main, rampOut);
        const int coreCount = static_cast<int>(out.triangles.size()) - coreFirst;
        ++layer;
        if (coreCount > 0) {
            out.draws.append({coreFirst, coreCount, layer});
        }
        if (!ramps.isEmpty()) {
            out.draws.append({static_cast<int>(out.triangles.size()),
                              static_cast<int>(ramps.size()), layer});
            out.triangles.append(ramps);
        }
    };
    for (const QPen& glow : style.glowPens) {
        stroke(path, glow);
    }
    stroke(path, style.linePen);
    if (style.average.size() >= 2) {
        stroke(style.average, style.averagePen);
    }
}

} // namespace NereusSDR
