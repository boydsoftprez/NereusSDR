// no-port-check: NereusSDR-original. Resizing the spectrum reuses its
// image buffers and reallocates once the resizing rests.
//
// 2026-11-27, J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//
// Live log 2026-11-27 10:38:47-10:38:58: the spectrum drew one frame a
// second for several seconds while JJ resized it. Every resize step
// replaced the waterfall image and both GPU overlay images, and memory-
// locked each new one, which faulted in every page and trimmed the working
// set of the whole process on each unlock. The images are now shown from
// buffers kept in 256 px buckets (BucketedImage), are not locked, and a size
// that needs a new buffer waits until 150 ms after the last resize, with the
// previous textures drawn scaled.
//
// 2026-11-30: the live image holds kWaterfallRingMarginRows rows below the
// rows shown; its shown size is compared with the waterfall's rectangle.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//
// Needs real GPU frames for the overlays, so it is registered NATIVE_WINDOW
// with the `gpu` label; the overlay checks skip where no QRhi comes up.

#include <QElapsedTimer>
#include <QImage>
#include <QSignalSpy>
#include <QTest>
#include <QVector>

#include "NativeWindowFrames.h"
#include "core/MemoryLock.h"
#include "gui/SpectrumWidget.h"
#include "gui/spectrum/BucketedImage.h"

using namespace NereusSDR;
using NereusSDR::NativeWindowFrames::FrameWait;

namespace {

constexpr QImage::Format kFormat = QImage::Format_RGB32;
constexpr int kBins = 512;
constexpr int kFrameTimeoutMs = 3000;
// The acceptance case: 50 resize events in one second.
constexpr int kDragEvents = 50;
constexpr int kDragSpacingMs = 20;
constexpr int kMaxReallocationsPerDrag = 2;

QVector<float> rampRow(float offsetDbm)
{
    QVector<float> bins(kBins);
    for (int i = 0; i < kBins; ++i) {
        bins[i] = -130.0f + offsetDbm + 90.0f * float(i) / float(kBins);
    }
    return bins;
}

struct Allocations {
    int waterfall{0};
    int overlayStatic{0};
    int overlayDynamic{0};
};

Allocations allocationsOf(const SpectrumWidget& w)
{
    return {w.waterfallImageAllocationsForTest(), w.overlayStaticAllocationsForTest(),
            w.overlayDynamicAllocationsForTest()};
}

// The size of the waterfall picture the live image holds: its width and the
// rows it shows. The image holds kWaterfallRingMarginRows more rows below
// them (2026-11-30, WaterfallCatchUp.h).
QSize shownWaterfallSize(const SpectrumWidget& w)
{
    const QImage& live = w.liveWaterfallForTest();
    if (live.height() != w.waterfallVisibleRowsForTest() + kWaterfallRingMarginRows) {
        return QSize();
    }
    return QSize(live.width(), w.waterfallVisibleRowsForTest());
}

}  // namespace

class TestSpectrumResize : public QObject {
    Q_OBJECT

private:
    // Shows `w` at `size`, waits for one GPU frame (when QRhi is up) and for
    // any resize to settle. Returns false when no GPU frame came.
    static bool showAndSettle(SpectrumWidget& w, QSize size, QSignalSpy& frames)
    {
        w.setWaterfallTickerPausedForTest(true);
        w.resize(size);
        w.show();
        if (!QTest::qWaitForWindowExposed(&w)) {
            return false;
        }
        if (!QTest::qWaitFor([&w]() { return !w.resizeSettlingForTest(); }, 2000)) {
            return false;
        }
        const FrameWait wait = NativeWindowFrames::requestFrame(w, frames, kFrameTimeoutMs);
        return wait == FrameWait::Submitted;
    }

private slots:
    void capacityRoundsUpToABucketPlusOne()
    {
        QCOMPARE(BucketedImage::capacityFor(QSize(1000, 300)), QSize(1280, 768));
        QCOMPARE(BucketedImage::capacityFor(QSize(1024, 256)), QSize(1280, 512));
        QCOMPARE(BucketedImage::capacityFor(QSize(1, 1)), QSize(512, 512));
    }

    void changesUnderABucketReuseTheBuffer()
    {
        BucketedImage store;
        QImage view;
        QVERIFY(store.reshape(view, QSize(1000, 300), kFormat));
        QCOMPARE(store.allocations(), 1);
        const uchar* pixels = view.constBits();
        for (int dw = -255; dw <= 255; dw += 15) {
            for (int dh = -255; dh <= 255; dh += 85) {
                const QSize size(1000 + dw, qMax(1, 300 + dh));
                QVERIFY(!store.reshape(view, size, kFormat));
                QCOMPARE(view.size(), size);
                QVERIFY(view.constBits() == pixels);
                QCOMPARE(view.bytesPerLine(), qsizetype(store.capacity().width() * 4));
            }
        }
        QCOMPARE(store.allocations(), 1);
    }

    void outgrowingOrLeavingThreeSpareBucketsReallocates()
    {
        BucketedImage store;
        QImage view;
        store.reshape(view, QSize(1000, 300), kFormat);
        QVERIFY(store.reshape(view, QSize(1281, 300), kFormat));
        QCOMPARE(store.capacity(), QSize(1792, 768));
        QVERIFY(!store.reshape(view, QSize(1792 - 767, 300), kFormat));
        QVERIFY(store.reshape(view, QSize(1792 - 768, 300), kFormat));
        QVERIFY(store.reshape(view, QSize(1024, 300), QImage::Format_ARGB32));
        QCOMPARE(store.allocations(), 4);
    }

    void aCopyOfAViewOutlivesTheBuffer()
    {
        BucketedImage store;
        QImage view;
        store.reshape(view, QSize(300, 200), kFormat);
        view.fill(QColor(10, 200, 30));
        const QImage copy = view;
        QVERIFY(store.reshape(view, QSize(2000, 1500), kFormat));
        view.fill(Qt::black);
        QCOMPARE(copy.size(), QSize(300, 200));
        QCOMPARE(copy.pixelColor(299, 199), QColor(10, 200, 30));
    }

    void fiftyResizesInASecondReallocateAtMostTwice()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
        SpectrumWidget w;
        QSignalSpy frames(&w, &QRhiWidget::frameSubmitted);
        QVERIFY(showAndSettle(w, QSize(900, 500), frames));
        for (int i = 0; i < 20; ++i) {
            w.pushWaterfallRowForTest(rampRow(float(i)));
        }
        QTRY_VERIFY(!w.waterfallHistoryResizePendingForTest());
        const int historyRows = w.waterfallHistoryRowsForTest();
        const quint64 rescalesBefore = w.waterfallHistoryRescalesForTest();
        const Allocations before = allocationsOf(w);
        QVERIFY(before.overlayStatic > 0);
        const qsizetype framesBefore = frames.count();

        QElapsedTimer clock;
        clock.start();
        for (int i = 1; i <= kDragEvents; ++i) {
            w.resize(900 + 12 * i, 500 + 4 * i);
            w.pushWaterfallRowForTest(rampRow(0.0f));
            QTest::qWait(kDragSpacingMs);
        }
        const qint64 dragMs = clock.elapsed();
        const qsizetype dragFrames = frames.count() - framesBefore;
        qInfo().nospace() << kDragEvents << " resizes in " << dragMs << " ms, "
                          << dragFrames << " frames drawn";

        // 1500 x 700 does not fit the 900 x 500 buffers: the last image
        // that fitted is still shown, scaled, until the resizing rests.
        if (w.resizeSettlingForTest()) {
            QVERIFY(shownWaterfallSize(w) != w.waterfallRectForTest().size());
        }
        QVERIFY2(dragFrames >= kDragEvents / 5,
                 "the spectrum stopped drawing frames during the drag");

        QTRY_VERIFY(!w.resizeSettlingForTest());
        QCOMPARE(shownWaterfallSize(w), w.waterfallRectForTest().size());
        NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(w, frames, kFrameTimeoutMs));

        const Allocations after = allocationsOf(w);
        QVERIFY(after.waterfall - before.waterfall <= kMaxReallocationsPerDrag);
        QVERIFY(after.overlayStatic - before.overlayStatic <= kMaxReallocationsPerDrag);
        QVERIFY(after.overlayDynamic - before.overlayDynamic <= kMaxReallocationsPerDrag);
        QVERIFY(after.waterfall > before.waterfall);  // the drag outgrew a bucket

        // The history keeps its rows and is rescaled once.
        QTRY_VERIFY(!w.waterfallHistoryResizePendingForTest());
        QCOMPARE(w.waterfallHistoryRowsForTest(), historyRows + kDragEvents);
        QCOMPARE(w.waterfallHistoryRescalesForTest() - rescalesBefore, quint64(1));
        QCOMPARE(w.waterfallHistoryForTest().width(), w.liveWaterfallForTest().width());
    }

    void aDragUnderABucketAllocatesNothing()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
        SpectrumWidget w;
        QSignalSpy frames(&w, &QRhiWidget::frameSubmitted);
        QVERIFY(showAndSettle(w, QSize(1000, 520), frames));
        const Allocations before = allocationsOf(w);
        const MemoryLockStats locksBefore = memoryLockStats();

        for (int i = 1; i <= 20; ++i) {
            const int step = (i % 2 == 0) ? i : -i;
            w.resize(1000 + 5 * step, 520 + 2 * step);
            QTest::qWait(kDragSpacingMs);
            // Within the bucket every size is shown at once.
            QCOMPARE(shownWaterfallSize(w), w.waterfallRectForTest().size());
        }
        QTRY_VERIFY(!w.resizeSettlingForTest());
        NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(w, frames, kFrameTimeoutMs));

        const Allocations after = allocationsOf(w);
        QCOMPARE(after.waterfall, before.waterfall);
        QCOMPARE(after.overlayStatic, before.overlayStatic);
        QCOMPARE(after.overlayDynamic, before.overlayDynamic);
        // The GUI images take no memory locks.
        QCOMPARE(memoryLockStats().regionsLocked, locksBefore.regionsLocked);
    }
};

QTEST_MAIN(TestSpectrumResize)
#include "tst_spectrum_resize.moc"
