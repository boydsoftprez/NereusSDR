// =================================================================
// src/gui/meters/CrossNeedleArt.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original.
//
// The cross needle meter's pictures are printed on white paper that shows
// around their rounded corners. This cuts the paper away, for the WaveNode
// panel and for the same face in a container.
//
// Modification history (NereusSDR):
//   2026-12-26 - Moved here from AudioToolsDialog.cpp, so containers use it
//                 too. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
// =================================================================
#pragma once

#include <QBrush>
#include <QImage>
#include <QPainter>
#include <QString>

namespace NereusSDR {

/// Whether `path` is one of the two pictures of the cross needle meter.
inline bool isCrossNeedleArt(const QString& path)
{
    return path == QLatin1String(":/meters/cross-needle.png")
        || path == QLatin1String(":/meters/cross-needle-bg.png");
}

/// `printed` without the white paper outside its rounded corners.
inline QImage withoutPaperCorners(const QImage& printed)
{
    // The corner of the face printed in the 1104 x 928 pictures.
    constexpr double kCornerPx = 62;
    if (printed.isNull()) { return printed; }
    QImage face(printed.size(), QImage::Format_ARGB32_Premultiplied);
    face.fill(Qt::transparent);
    QPainter p(&face);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QBrush(printed));
    p.drawRoundedRect(QRectF(printed.rect()), kCornerPx, kCornerPx);
    return face;
}

} // namespace NereusSDR
