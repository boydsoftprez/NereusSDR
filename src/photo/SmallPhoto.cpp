// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original photos made small for every device.
#include "photo/SmallPhoto.h"

#include <QBuffer>
#include <QImage>
#include <QImageReader>

namespace NereusSDR {
namespace {

// What a picture may be before it is made smaller. 16 million pixels is more
// than a phone's usual photo, and a small Core has the memory for it.
constexpr int kMostSide = 8000;
constexpr qint64 kMostPixels = 16LL * 1000 * 1000;

// Told by the file's own first bytes, so that no other reader ever sees it.
QByteArray photoFormat(const QByteArray& file)
{
    if (file.startsWith("\xFF\xD8\xFF")) { return "jpeg"; }
    if (file.startsWith("\x89PNG\r\n\x1A\n")) { return "png"; }
    if (file.startsWith("GIF87a") || file.startsWith("GIF89a")) { return "gif"; }
    return {};
}

// A JPEG has no see-through parts. They become white, as on a web page.
QImage onWhite(const QImage& image)
{
    QImage out = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < out.height(); ++y) {
        QRgb* const line = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const int white = 255 - qAlpha(line[x]);
            line[x] = qRgb(qRed(line[x]) + white, qGreen(line[x]) + white, qBlue(line[x]) + white);
        }
    }
    return out.convertToFormat(QImage::Format_RGB32);
}

} // namespace

QByteArray smallPhoto(const QByteArray& file)
{
    const QByteArray format = photoFormat(file);
    if (format.isEmpty()) { return {}; }
    QBuffer in;
    in.setData(file);
    in.open(QIODevice::ReadOnly);
    QImageReader reader(&in, format);
    reader.setAutoDetectImageFormat(false);
    reader.setAutoTransform(true); // A phone's photo may lie on its side.
    const QSize size = reader.size();
    if (size.isEmpty() || size.width() > kMostSide || size.height() > kMostSide
        || qint64(size.width()) * size.height() > kMostPixels) {
        return {};
    }
    if (size.width() > kSmallPhotoSide || size.height() > kSmallPhotoSide) {
        reader.setScaledSize(size.scaled(kSmallPhotoSide, kSmallPhotoSide, Qt::KeepAspectRatio).expandedTo({1, 1}));
    }
    const QImage image = reader.read();
    if (image.isNull()) { return {}; }
    const QImage small = onWhite(image);
    for (const int quality : {85, 70, 50, 30, 10}) {
        QByteArray out;
        QBuffer buffer(&out);
        buffer.open(QIODevice::WriteOnly);
        if (!small.save(&buffer, "JPEG", quality)) { return {}; }
        if (out.size() <= kSmallPhotoBytes) { return out; }
    }
    return {};
}

} // namespace NereusSDR
