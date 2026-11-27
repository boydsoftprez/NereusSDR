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
// =================================================================
#include "gui/spectrum/WaterfallCatchUp.h"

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

} // namespace

class TstWaterfallCatchUp : public QObject {
    Q_OBJECT

private slots:
    void fifteenRowsAfterAStallCatchUpSmoothly_data();
    void fifteenRowsAfterAStallCatchUpSmoothly();
    void steadyRunningHoldsNothingBack_data();
    void steadyRunningHoldsNothingBack();
    void aBacklogOverHalfASecondSnaps();
    void resetClearsTheDebt();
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

QTEST_GUILESS_MAIN(TstWaterfallCatchUp)
#include "tst_waterfall_catchup.moc"
