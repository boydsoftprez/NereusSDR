// Original NereusSDR artwork. Drawn on the static layer only.
// 2026-12-13 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#pragma once

#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>

namespace NereusSDR::CrossDialAlloy {

// Keep the lighting fixed across the panel. Only the milled slot rotates.
inline void drawFastener(QPainter& p, QPointF centre, double radius, double angle)
{
    p.save();
    p.translate(centre);
    p.scale(radius, radius);
    p.setPen(Qt::NoPen);
    const auto disk = [&](double r, const QBrush& finish) {
        p.setBrush(finish);
        p.drawEllipse(QPointF(), r, r);
    };
    QLinearGradient seat(-.4, -1, .4, 1);
    seat.setStops({{0, QColor("#030406")}, {.55, QColor("#303137")}, {1, QColor("#858b8e")}});
    disk(1.24, seat);
    disk(1.15, Qt::black);
    QConicalGradient bevel(QPointF(), 15);
    bevel.setStops({{0, QColor("#474d52")}, {.14, QColor("#dce1e3")}, {.29, Qt::white},
                    {.46, QColor("#6b7278")}, {.56, QColor("#20252b")}, {.73, QColor("#a2a7ac")},
                    {.88, QColor("#21252a")}, {1, QColor("#474d52")}});
    disk(1., bevel);
    QConicalGradient turned(QPointF(), 0);
    turned.setStops({{0, QColor("#81868a")}, {.08, QColor("#e8ebed")}, {.19, QColor("#737980")},
                     {.27, QColor("#9ba1a4")}, {.38, Qt::white}, {.47, QColor("#afb5b7")},
                     {.58, QColor("#595f63")}, {.73, QColor("#939a9f")}, {.86, QColor("#e0e3e4")},
                     {1, QColor("#81868a")}});
    disk(.88, turned);
    QRadialGradient crown(-.35, -.45, 1.48);
    crown.setStops({{0, QColor(255, 255, 249, 115)}, {.5, Qt::transparent},
                    {1, QColor(0, 2, 8, 156)}});
    disk(.89, crown);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(30, 34, 34, 41), .019));
    for (int ring = 1; ring < 13; ++ring) {
        p.drawEllipse(QPointF(), ring * .07, ring * .07);
    }
    p.rotate(angle);
    QLinearGradient slot(0, -.15, 0, .15);
    slot.setStops({{0, QColor("#f7f7f7")}, {.14, QColor("#626a70")}, {.28, Qt::black},
                   {.69, QColor("#101316")}, {.84, QColor("#454b50")}, {1, Qt::white}});
    p.setPen(Qt::NoPen);
    p.setBrush(slot);
    p.drawRoundedRect(QRectF(-.96, -.15, 1.92, .3), .05, .05);
    p.restore();
}

// Short strokes interrupted at varying distances keep the brush pattern
// stable as the dial is resized, without repeating a tile across the glass.
inline QImage brushedGrain()
{
    QImage image(1024, 800, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    QRandomGenerator rng(2761);
    for (int y = 0; y < image.height(); ++y) {
        for (int x = -rng.bounded(90); x < image.width(); x += rng.bounded(35, 145)) {
            const int tone = rng.bounded(3) ? 0 : 255;
            const int strength = tone ? rng.bounded(4, 18) : rng.bounded(10, 58);
            QLinearGradient brush(x, y, x + rng.bounded(65, 240), y);
            brush.setStops({{0, Qt::transparent}, {.5, QColor(tone, tone, tone, strength)},
                            {1, Qt::transparent}});
            p.fillRect(QRectF(x, y, brush.finalStop().x() - x, 1), brush);
        }
    }
    p.end();
    return image;
}

inline void drawHousing(QPainter& p, const QRectF& r, const QPainterPath& window,
                        const QPainterPath& foot)
{
    const double w = r.width();
    const auto at = [&](double x, double y) { return r.topLeft() + QPointF(x*w, y*r.height()); };
    p.save();
    p.setPen(Qt::NoPen);
    QLinearGradient frame(r.topLeft(), at(.28, 1));
    frame.setStops({{0, QColor("#c2c6c6")}, {.15, QColor("#484e54")}, {.36, QColor("#1d2023")},
                    {.65, QColor("#08090b")}, {.93, QColor("#24272b")}, {1, QColor("#55595e")}});
    p.setBrush(frame);
    p.drawRoundedRect(r, .032*w, .032*w);
    p.setClipPath(window, Qt::IntersectClip);
    QLinearGradient panel(at(0, .05), at(1, .25));
    panel.setStops({{0, QColor("#15171a")}, {.25, QColor("#45484c")}, {.52, QColor("#25282b")},
                    {.75, QColor("#323538")}, {1, QColor("#121417")}});
    p.fillRect(r, panel);
    QLinearGradient light(r.topLeft(), r.bottomLeft());
    light.setStops({{0, QColor(0, 0, 0, 210)}, {.12, QColor(0, 0, 0, 68)}, {.4, Qt::transparent},
                    {.41, QColor(255, 255, 255, 6)}, {1, QColor(0, 0, 0, 140)}});
    p.fillRect(r, light);
    QLinearGradient apron(at(.1, .75), at(.12, 1));
    apron.setStops({{0, QColor("#54585b")}, {.55, QColor("#292d31")}, {1, QColor("#101215")}});
    p.fillPath(foot, apron);
    static const QImage grain = brushedGrain();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(r, grain);

    // The polished edge follows the actual cutout that masks the needles.
    QLinearGradient edge(r.topLeft(), r.topRight());
    edge.setStops({{0, QColor("#5b6367")}, {.14, Qt::white}, {.28, QColor("#7b818a")},
                   {.33, QColor("#ecf0f2")}, {.53, QColor("#505860")}, {.69, QColor("#bfc4c7")},
                   {.74, Qt::white}, {.9, QColor("#737c82")}, {1, QColor("#d9dde0")}});
    p.strokePath(foot, QPen(QColor(0, 0, 0, 155), .019*w));
    p.strokePath(foot, QPen(edge, .009*w));
    p.strokePath(foot.translated(0, -.003*w), QPen(QColor(255, 255, 255, 175), .0016*w));
    p.strokePath(window, QPen(QColor(0, 0, 0, 50), .041*w));
    p.strokePath(window, QPen(QColor("#090b0e"), .014*w));
    p.strokePath(window, QPen(edge, .003*w));
    drawFastener(p, at(.09, .883), .032*w, -33);
    drawFastener(p, at(.91, .883), .032*w, 23);
    p.restore();
}

} // namespace NereusSDR::CrossDialAlloy
