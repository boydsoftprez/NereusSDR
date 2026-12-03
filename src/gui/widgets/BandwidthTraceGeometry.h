// src/gui/widgets/BandwidthTraceGeometry.h
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-11-26 - Written: the filter pane's curve, its fills, halo and
//                 average line as GPU triangles, so a new trace on a GPU
//                 build is a vertex upload and not a raster repaint.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#pragma once

#include <QColor>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QVector>

#include <array>

namespace NereusSDR {

// BandwidthTraceGeometry - the moving part of BandwidthFilterPane as
// triangles for the meter_geometry pipeline (MeterWidget's geometry layer):
// the gradient under the whole curve, the brighter gradient inside the
// passband, the three halo passes, the line and the average line.
//
// Coordinates come in in the pane's own (logical) pixels and go out in
// NDC, x right and y up, as MeterItem::emitVertices makes them. Colors go
// out straight (not premultiplied), 0..1, for meter_geometry.frag under
// the meter blend state (SrcAlpha, OneMinusSrcAlpha), which over an opaque
// ground gives what QPainter's source-over gives.
//
// A stroke is a strip of the pen width centered on the line. Its outer
// device pixel is a ramp, alpha full on the inner side and zero on the
// outer, standing in for QPainter's antialiasing: the ramp straddles the
// ideal edge, half a device pixel each way, so the strip carries the same
// total coverage as the pen. A pen thinner than a device pixel has no full
// part; its center alpha is scaled so the total is still the pen width.
// Joins share the strip's vertices (a miter) while the corner is gentle;
// a sharp corner ends both strips square at the point and closes the
// outside with a fan (round pens) or one triangle (bevel), as QPainter's
// stroker does.
//
// Overlap within one pass: QPainter strokes the outline once, so a pixel
// two pieces of one stroke cover is still drawn once. The mesh keeps that
// with the stencil buffer: each pass is a layer, drawn with the stencil
// test "layer greater than stored" and Replace, so a pixel takes each layer
// once. Each layer is drawn in two ranges, the full-alpha part first and
// the ramps after, so a ramp never lands on a pixel its own stroke already
// covers fully.

struct BandwidthTraceVertex {
    float x;
    float y;
    float r;
    float g;
    float b;
    float a;
};

// One draw of the mesh: a vertex range and the stencil layer it is drawn
// with (1, 2, ... in drawing order).
struct BandwidthTraceDraw {
    int first{0};
    int count{0};
    int layer{0};
};

struct BandwidthTraceMesh {
    QVector<BandwidthTraceVertex> triangles;
    // NereusSDR: the ranges of triangles in drawing order; together they
    // cover every vertex once.
    QVector<BandwidthTraceDraw> draws;
};

struct BandwidthTraceStyle {
    // The gradient under the whole curve, from plot.top() to plot.bottom().
    QColor fillTop;
    QColor fillBottom;
    // The same inside the passband only, x from passXl to passXh.
    QColor innerTop;
    QColor innerBottom;
    double passXl{0.0};
    double passXh{0.0};
    // The halo passes, widest first, then the line. Width, color, cap and
    // join are read from each pen.
    std::array<QPen, 3> glowPens;
    QPen linePen;
    // The average line, an open polyline, drawn last.
    QVector<QPointF> average;
    QPen averagePen;
    // Device pixels per pane pixel: the ramp is one device pixel wide.
    qreal devicePixelRatio{1.0};
};

// The mesh for `curve` (points left to right, already clamped into `plot`)
// on a pane `pixelSize` pane pixels large. The fills run from the curve
// down to plot.bottom(); the strokes follow the curve with a leg from
// plot.bottom() up to its first point and one down from its last, as the
// pane's closed trace path does. Fewer than two points give an empty mesh.
BandwidthTraceMesh buildBandwidthTraceMesh(const QVector<QPointF>& curve,
                                           const BandwidthTraceStyle& style,
                                           const QRectF& plot,
                                           const QSizeF& pixelSize);

// The same into `out`, keeping its storage: the pane builds one on every
// trace.
void buildBandwidthTraceMesh(const QVector<QPointF>& curve,
                             const BandwidthTraceStyle& style,
                             const QRectF& plot,
                             const QSizeF& pixelSize,
                             BandwidthTraceMesh& out);

} // namespace NereusSDR
