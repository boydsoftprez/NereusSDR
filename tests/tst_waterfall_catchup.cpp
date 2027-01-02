// =================================================================
// tests/tst_waterfall_catchup.cpp  (NereusSDR)
// =================================================================
// 2026-11-27  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//             (screen-thread plan, D9).
// no-port-check: NereusSDR-original.
//
// WaterfallCatchUp with a fake clock: after a screen-thread stall the
// ticker's queued rows are written at once, and the picture catches up over
// the next frames instead of jumping them all. In steady running it holds
// nothing back, so the glide is today's.
//
// 2026-11-30  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//             the QPainter waterfall held back by the catch-up shows the
//             ring's margin rows at its bottom edge, not the oldest row
//             repeated (heldBackPictureShowsTheMarginRows); the margin
//             covers the longest catch-up.
// =================================================================
#include "gui/spectrum/WaterfallCatchUp.h"
#include "gui/SpectrumWidget.h"

#include <QImage>
#include <QPainter>
#include <QtTest>

#include <algorithm>
#include <cmath>

using namespace NereusSDR;

namespace {

// The picture's position in rows, as the widget shows it: the rows written,
// less today's glide (renderGpuFrame), less the catch-up rows.
struct Picture {
    WaterfallCatchUp catchUp;
    double periodMs{30.0};
    // The display timer's interval: 30 frames a second, the default.
    double timerMs{33.0};
    qint64 rows{0};
    qint64 lastRowMs{0};

    void row(qint64 nowMs)
    {
        catchUp.rowWritten(nowMs);
        ++rows;
        lastRowMs = nowMs;
    }

    // A drawn frame: the position shown.
    double frame(qint64 nowMs)
    {
        const double debt = catchUp.advance(nowMs, periodMs, timerMs);
        const double glide = rows > 0
            ? 1.0 - WaterfallCatchUp::glideProgress(nowMs, lastRowMs, periodMs) : 0.0;
        return double(rows) - glide - debt;
    }
};

// Rows marked with their own number for the QPainter case: row n is bright
// in band n % kBands of kBandPixels row pixels, from kFirstBandPixel.
constexpr int kRowPixels = 256;
constexpr float kLowDbm = -130.0f;
constexpr float kHighDbm = -50.0f;
constexpr float kDarkDbm = -126.0f;
constexpr float kBrightDbm = -54.0f;
constexpr int kBands = 16;
constexpr int kBandPixels = 6;
constexpr int kFirstBandPixel = 20;
constexpr int kHeldBackRows = 14;
// setWfUpdatePeriodMs() and the first show re-size the rewind history
// 250 ms later and rebuild the picture from it.
constexpr int kHistoryResizeMs = 350;

QVector<float> markedRow(int n)
{
    QVector<float> row(kRowPixels, kDarkDbm);
    const int first = kFirstBandPixel + (n % kBands) * kBandPixels;
    for (int x = first; x < first + kBandPixels; ++x) {
        row[x] = kBrightDbm;
    }
    return row;
}

// The band brightest on line `y` of `image`, drawn into `wf`: the number,
// modulo kBands, of the row drawn there, or -1 where no band stands out.
int markedBand(const QImage& image, const QRect& wf, int y)
{
    const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
    int best = -1;
    int second = -1;
    int bestBand = -1;
    for (int band = 0; band < kBands; ++band) {
        // The middle pixel of the band.
        const int x = wf.left()
            + (kFirstBandPixel * 2 + (2 * band + 1) * kBandPixels) * wf.width()
                  / (2 * kRowPixels);
        const int level = qRed(line[x]) + qGreen(line[x]) + qBlue(line[x]);
        if (level > best) {
            second = best;
            best = level;
            bestBand = band;
        } else if (level > second) {
            second = level;
        }
    }
    return (best - second >= 45) ? bestBand : -1;
}

} // namespace

class TstWaterfallCatchUp : public QObject {
    Q_OBJECT

private slots:
    void fifteenRowsAfterAStallCatchUpSmoothly_data();
    void fifteenRowsAfterAStallCatchUpSmoothly();
    void steadyRunningHoldsNothingBack_data();
    void steadyRunningHoldsNothingBack();
    void aBacklogOverHalfASecondSnaps();
    void heldTickerRowsMoveByTheClock();
    void aHeldRowAfterARestDoesNotStepBack();
    void resetClearsTheDebt();
    void theRingMarginCoversTheLongestCatchUp();
    void heldBackPictureShowsTheMarginRows();
};

void TstWaterfallCatchUp::fifteenRowsAfterAStallCatchUpSmoothly_data()
{
    QTest::addColumn<int>("periodMs");
    QTest::newRow("30 ms rows (33 a second)") << 30;
    QTest::newRow("33 ms rows") << 33;
}

void TstWaterfallCatchUp::fifteenRowsAfterAStallCatchUpSmoothly()
{
    QFETCH(int, periodMs);
    Picture pic;
    pic.periodMs = periodMs;

    // Steady running for a second: a row each period, a frame each 16 ms.
    constexpr qint64 kFrameMs = 16;
    qint64 nextRowMs = 1000;
    qint64 nowMs = 1000;
    double shown = pic.frame(nowMs);
    for (; nowMs < 2000; ++nowMs) {
        if (nowMs == nextRowMs) {
            pic.row(nowMs);
            nextRowMs += periodMs;
        }
        if ((nowMs - 1000) % kFrameMs == 0) {
            shown = pic.frame(nowMs);
            QCOMPARE(pic.catchUp.debtRows(), 0.0);
        }
    }

    // The screen thread stalls 500 ms: no frame, no row. Then the 15 queued
    // ticks write their rows at once, and frames and rows go on.
    const qint64 lastRowBeforeStallMs = pic.lastRowMs;
    const qint64 burstMs = lastRowBeforeStallMs + 500;
    for (int i = 0; i < 15; ++i) {
        pic.row(burstMs);
    }
    nextRowMs = burstMs + periodMs;
    nowMs = burstMs;
    double maxStep = 0.0;
    qint64 caughtUpMs = -1;
    for (; nowMs <= burstMs + 1000; ++nowMs) {
        if (nowMs == nextRowMs) {
            pic.row(nowMs);
            nextRowMs += periodMs;
        }
        if ((nowMs - burstMs) % kFrameMs != 0) {
            continue;
        }
        const double next = pic.frame(nowMs);
        const double step = next - shown;
        QVERIFY2(step >= -1e-9, qPrintable(QStringLiteral("moved back %1 rows at %2 ms")
                                               .arg(step).arg(nowMs - burstMs)));
        QVERIFY2(step <= 2.0 + 1e-9, qPrintable(QStringLiteral("moved %1 rows at %2 ms")
                                                    .arg(step).arg(nowMs - burstMs)));
        QVERIFY(next <= double(pic.rows) + 1e-9);
        maxStep = std::max(maxStep, step);
        shown = next;
        if (caughtUpMs < 0 && pic.catchUp.debtRows() == 0.0) {
            caughtUpMs = nowMs - burstMs;
        }
    }
    // It was held back at all, and it caught up within 0.6 s.
    QVERIFY(maxStep > 1.0);
    QVERIFY2(caughtUpMs >= 0 && caughtUpMs <= 600,
             qPrintable(QStringLiteral("caught up at %1 ms").arg(caughtUpMs)));
    // Every row is shown: the picture ends on the newest row.
    QVERIFY(std::abs(shown - double(pic.rows)) < 1e-9
            || pic.catchUp.debtRows() == 0.0);
}

void TstWaterfallCatchUp::steadyRunningHoldsNothingBack_data()
{
    QTest::addColumn<int>("periodMs");
    QTest::addColumn<int>("frameMs");
    QTest::addColumn<int>("jitterMs");
    QTest::addColumn<int>("timerMs");
    QTest::newRow("144 Hz display, rows on time") << 30 << 7 << 0 << 33;
    QTest::newRow("spectrum at 68 a second") << 30 << 15 << 0 << 33;
    QTest::newRow("rows 10 ms early and late") << 30 << 7 << 10 << 33;
    QTest::newRow("30 frames a second, rows jittered") << 30 << 33 << 12 << 33;
    QTest::newRow("fastest rows, 30 frames a second") << 10 << 33 << 0 << 33;
    QTest::newRow("fastest rows jittered, 30 frames a second") << 10 << 33 << 4 << 33;
    QTest::newRow("15 frames a second") << 30 << 66 << 10 << 66;
    QTest::newRow("60 frames a second") << 30 << 16 << 10 << 16;
}

void TstWaterfallCatchUp::steadyRunningHoldsNothingBack()
{
    QFETCH(int, periodMs);
    QFETCH(int, frameMs);
    QFETCH(int, jitterMs);
    QFETCH(int, timerMs);
    Picture pic;
    pic.periodMs = periodMs;
    // Rows at their slots, each up to jitterMs early or late in turn: the
    // hand-off of a tick to the screen thread lands off its slot.
    int slot = 1;
    qint64 nextRowMs = 1000 + periodMs;
    for (qint64 nowMs = 1000; nowMs < 6000; ++nowMs) {
        if (nowMs == nextRowMs) {
            pic.row(nowMs);
            ++slot;
            const int offset = jitterMs == 0 ? 0 : ((slot % 3) - 1) * jitterMs;
            nextRowMs = std::max(nowMs + 1, 1000 + qint64(slot) * periodMs + offset);
        }
        if ((nowMs - 1000) % frameMs == 0) {
            QCOMPARE(pic.catchUp.advance(nowMs, periodMs, timerMs), 0.0);
        }
    }
}

void TstWaterfallCatchUp::aBacklogOverHalfASecondSnaps()
{
    Picture pic;
    pic.periodMs = 30.0;
    pic.row(1000);
    pic.frame(1000);
    pic.frame(1016);
    // 20 rows of 30 ms is 600 ms behind: shown at once, as before.
    for (int i = 0; i < 20; ++i) {
        pic.row(1600);
    }
    const double shown = pic.frame(1600);
    QCOMPARE(pic.catchUp.debtRows(), 0.0);
    QCOMPARE(shown, double(pic.rows) - 1.0);

    // 16 rows (480 ms) are held back and caught up.
    for (int i = 0; i < 16; ++i) {
        pic.row(2200);
    }
    pic.frame(2200);
    QVERIFY(pic.catchUp.debtRows() > 0.0);
    QVERIFY((1.0 + pic.catchUp.debtRows()) * pic.periodMs <= WaterfallCatchUp::kMaxTrailMs);
}

// 2027-01-01: rows of a busy screen thread, each written 0 to 36 ms after
// its tick was due. Held to the tick's own time the picture moves by the
// clock alone; started when each row was written it rests and jumps.
void TstWaterfallCatchUp::heldTickerRowsMoveByTheClock()
{
    constexpr int kPeriodMs = 30;
    constexpr int kLateMs[] = {3, 36, 0, 28, 11, 36, 7, 19};
    const auto worstStepError = [&](bool held) {
        Picture pic;
        pic.periodMs = kPeriodMs;
        pic.timerMs = 16.0;
        int next = 1;
        double last = 0.0;
        double worst = 0.0;
        for (qint64 nowMs = 1000; nowMs <= 5000; ++nowMs) {
            for (;;) {
                const qint64 slotMs = 1000 + qint64(next) * kPeriodMs;
                if (nowMs < slotMs + kLateMs[next % 8]) {
                    break;
                }
                pic.row(held ? slotMs + WaterfallCatchUp::kTickerRowHoldMs : nowMs);
                ++next;
            }
            if (nowMs % 16 == 0) {
                const double shown = pic.frame(nowMs);
                if (nowMs > 1500) {
                    worst = std::max(worst, std::abs(shown - last - 16.0 / kPeriodMs));
                }
                last = shown;
            }
        }
        return worst;
    };
    QVERIFY2(worstStepError(true) < 1e-6, "a held row moved off the clock");
    QVERIFY(worstStepError(false) > 0.3);
}

// 2027-01-01: rows stop for a second (an un-key) and start again, held. The
// picture waits for the clock instead of stepping back up, and it is on the
// clock again afterwards.
void TstWaterfallCatchUp::aHeldRowAfterARestDoesNotStepBack()
{
    for (const int periodMs : {10, 30, 33}) {
        Picture pic;
        pic.periodMs = periodMs;
        pic.timerMs = 16.0;
        double last = 0.0;
        double worstBack = 0.0;
        for (qint64 nowMs = 1000; nowMs <= 4000; ++nowMs) {
            const bool resting = nowMs > 2000 && nowMs < 3000;
            if (nowMs % periodMs == 0 && !resting) {
                pic.row(nowMs + WaterfallCatchUp::kTickerRowHoldMs);
            }
            if (nowMs % 16 == 0) {
                const double shown = pic.frame(nowMs);
                if (nowMs > 1200) {
                    worstBack = std::max(worstBack, last - shown);
                }
                last = shown;
            }
        }
        QVERIFY2(worstBack < 1e-6, qPrintable(QStringLiteral("%1 ms rows: back %2 rows")
                                                  .arg(periodMs).arg(worstBack)));
        // 4000 - 16 * k: the last frame is at 4000, its picture on the clock.
        const double glide = 1.0 - WaterfallCatchUp::glideProgress(4000, pic.lastRowMs, periodMs);
        QVERIFY(std::abs(last - (double(pic.rows) - glide)) < 1e-6);
    }
}

void TstWaterfallCatchUp::resetClearsTheDebt()
{
    Picture pic;
    pic.row(1000);
    pic.frame(1000);
    pic.frame(1016);
    for (int i = 0; i < 10; ++i) {
        pic.row(1300);
    }
    pic.frame(1300);
    QVERIFY(pic.catchUp.debtRows() > 0.0);
    pic.catchUp.reset();
    QCOMPARE(pic.catchUp.debtRows(), 0.0);
    // The first frame after a reset holds nothing back.
    QCOMPARE(pic.catchUp.advance(1316, pic.periodMs, pic.timerMs), 0.0);
    QCOMPARE(pic.catchUp.advance(1332, pic.periodMs, pic.timerMs), 0.0);
}

// The longest hold-back, kMaxTrailMs of rows at the shortest row period,
// with the glide's row and the shader's tap below it, stays in the margin.
void TstWaterfallCatchUp::theRingMarginCoversTheLongestCatchUp()
{
    const int longest = static_cast<int>(
        std::ceil(WaterfallCatchUp::kMaxTrailMs / kWaterfallMinRowPeriodMs));
    QCOMPARE(longest, 50);
    QVERIFY(kWaterfallRingMarginRows >= longest + 2);
}

// Acceptance (2026-11-30), QPainter path: held back kHeldBackRows rows, the
// bottom lines show the real older rows below the rows shown, each a
// different row in order. Held back by none, the picture is the newest rows
// shown, as before.
void TstWaterfallCatchUp::heldBackPictureShowsTheMarginRows()
{
    SpectrumWidget w;
    w.resize(640, 480);
    w.setSpectrumRenderMode(static_cast<int>(SpectrumRenderMode::Mode2D));
    w.setWaterfallTickerPausedForTest(true);
    w.setWfAgcEnabled(false);
    w.setClarityActive(false);
    w.setWfLowThreshold(kLowDbm);
    w.setWfHighThreshold(kHighDbm);
    w.setWfOpacity(100);
    w.setShowRxFilterOnWaterfall(false);
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QTest::qWait(kHistoryResizeMs);

    const int lines = w.waterfallVisibleRowsForTest();
    const int ringRows = w.waterfallRingRowsForTest();
    QVERIFY(lines > 4 * kHeldBackRows);
    QCOMPARE(ringRows, lines + kWaterfallRingMarginRows);
    const QRect wf = w.waterfallRectForTest();
    QCOMPARE(wf.height(), lines);

    const int rows = ringRows + 20;
    for (int n = 0; n < rows; ++n) {
        w.pushWaterfallRowForTest(markedRow(n));
    }

    auto draw = [&w, &wf](int heldBack) {
        w.setWaterfallCatchUpRowsForTest(heldBack);
        QImage image(w.size(), QImage::Format_RGB32);
        image.fill(Qt::black);
        QPainter p(&image);
        w.drawWaterfallForTest(p, wf);
        p.end();
        return image;
    };

    // Line y shows the row of age y + heldBack.
    auto check = [&](const QImage& image, int heldBack, int firstLine) {
        QString shown;
        bool allMatch = true;
        for (int line = firstLine; line < lines; ++line) {
            const int wanted = (rows - 1 - (line + heldBack)) % kBands;
            const int band = markedBand(image, wf, wf.top() + line);
            shown += QStringLiteral(" %1/%2").arg(band).arg(wanted);
            allMatch = allMatch && band == wanted;
        }
        const QString text = QStringLiteral(
            "held back %1 rows, %2 lines, ring %3 rows; band shown/wanted from line %4:%5")
            .arg(heldBack).arg(lines).arg(ringRows).arg(firstLine).arg(shown);
        qInfo().noquote() << text;
        return allMatch ? QString() : text;
    };

    const QImage heldBack = draw(kHeldBackRows);
    const QString heldBackText = check(heldBack, kHeldBackRows, lines - kHeldBackRows);
    QVERIFY2(heldBackText.isEmpty(), qPrintable(heldBackText));

    const QImage atRest = draw(0);
    const QString atRestText = check(atRest, 0, 0);
    QVERIFY2(atRestText.isEmpty(), qPrintable(atRestText));
    w.setWaterfallCatchUpRowsForTest(-1);
}

QTEST_MAIN(TstWaterfallCatchUp)
#include "tst_waterfall_catchup.moc"
