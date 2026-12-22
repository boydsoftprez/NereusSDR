// =================================================================
// src/gui/spectrum/BucketedImage.cpp  (NereusSDR-native)
// =================================================================
// 2026-11-27  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// no-port-check: NereusSDR-original. See BucketedImage.h.
// =================================================================
#include "gui/spectrum/BucketedImage.h"

namespace NereusSDR {

namespace {

constexpr int kBytesPerPixel = 4;

int capacityPx(int px)
{
    const int buckets = (px + BucketedImage::kBucketPx - 1) / BucketedImage::kBucketPx;
    return (buckets + 1) * BucketedImage::kBucketPx;
}

bool fitsDimension(int px, int capacity)
{
    return px <= capacity
        && capacity - px < BucketedImage::kSpareBucketsBeforeShrink * BucketedImage::kBucketPx;
}

// The cleanup info a view carries: its own reference to the buffer, so
// the pixels outlive a reshape while any copy of the view is alive.
struct ViewKeepsPixels {
    std::shared_ptr<uchar[]> pixels;
};

void releaseViewPixels(void* info)
{
    std::unique_ptr<ViewKeepsPixels> keep(static_cast<ViewKeepsPixels*>(info));
}

} // namespace

QSize BucketedImage::capacityFor(QSize size)
{
    return QSize(capacityPx(qMax(1, size.width())), capacityPx(qMax(1, size.height())));
}

bool BucketedImage::fits(QSize size, QImage::Format format) const
{
    return m_pixels && format == m_format
        && fitsDimension(size.width(), m_capacity.width())
        && fitsDimension(size.height(), m_capacity.height());
}

bool BucketedImage::reshape(QImage& view, QSize size, QImage::Format format)
{
    Q_ASSERT(QImage::toPixelFormat(format).bitsPerPixel() == kBytesPerPixel * 8);
    view = QImage();
    if (size.isEmpty()) {
        return false;
    }
    bool allocated = false;
    if (!fits(size, format)) {
        m_capacity = capacityFor(size);
        m_format = format;
        m_bytesPerLine = m_capacity.width() * kBytesPerPixel;
        // Not value-initialized: the callers fill or repaint every pixel
        // they show, and touching the whole buffer here is the cost this
        // class exists to avoid.
        m_pixels = std::make_unique_for_overwrite<uchar[]>(
            static_cast<std::size_t>(m_bytesPerLine) * m_capacity.height());
        ++m_allocations;
        allocated = true;
    }
    auto keep = std::make_unique<ViewKeepsPixels>(ViewKeepsPixels{m_pixels});
    view = QImage(m_pixels.get(), size.width(), size.height(), m_bytesPerLine,
                  format, &releaseViewPixels, keep.release());
    return allocated;
}

} // namespace NereusSDR
