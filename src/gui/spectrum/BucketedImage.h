// =================================================================
// src/gui/spectrum/BucketedImage.h  (NereusSDR-native)
// =================================================================
// 2026-11-27  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// no-port-check: NereusSDR-original.
//
// A pixel buffer that a spectrum image (the waterfall, the static and
// dynamic overlays) is shown from, sized in 256 px buckets so a drag of a
// dock edge or the window border does not allocate on every step.
//
// Live log 2026-11-27 10:38:47-10:38:58 KG4VCF: the spectrum drew one
// frame a second for several seconds while JJ resized it. Every resize
// step replaced all three images with new QImages at the new size, and
// each new image was memory-locked (VirtualLock after raising the working
// set), which faulted in every page; each unlock lowered the working set
// again, which trimmed pages from the whole process.
//
// The buffer is allocated with one spare bucket beyond the size it is
// first asked for, in each direction, so any later size within a bucket
// of that one is shown from the same pixels (a QImage over the buffer at
// the buffer's stride). It is replaced only when a size no longer fits
// or leaves more than kSpareBucketsBeforeShrink buckets unused.
//
// Each view keeps the buffer it points into alive, so a QImage copied
// from a view stays valid after the buffer is replaced.
// =================================================================
#pragma once

#include "gui/NereusGuiExport.h"

#include <QImage>
#include <QSize>

#include <memory>

namespace NereusSDR {

class NEREUS_GUI_EXPORT BucketedImage {
public:
    // Capacity step, in pixels, of both dimensions.
    static constexpr int kBucketPx = 256;
    // A buffer this many buckets or more larger than the size asked for,
    // in either dimension, is replaced by a smaller one.
    static constexpr int kSpareBucketsBeforeShrink = 3;

    // The capacity a buffer is allocated with to show `size`: each
    // dimension rounded up to a whole bucket, plus one bucket.
    static QSize capacityFor(QSize size);

    // True when `size` in `format` can be shown from the current buffer
    // without allocating.
    bool fits(QSize size, QImage::Format format) const;

    // Points `view` at the buffer, `size` pixels in `format` (a 32-bit
    // format). Allocates a new buffer only when !fits(size, format), and
    // then returns true. The pixels are not cleared. An empty size leaves
    // `view` null and keeps the buffer.
    bool reshape(QImage& view, QSize size, QImage::Format format);

    // The current buffer's size in pixels; empty before the first reshape.
    QSize capacity() const { return m_capacity; }
    // Buffers allocated so far.
    int allocations() const { return m_allocations; }

private:
    std::shared_ptr<uchar[]> m_pixels;
    QSize m_capacity;
    QImage::Format m_format{QImage::Format_Invalid};
    int m_bytesPerLine{0};
    int m_allocations{0};
};

} // namespace NereusSDR
