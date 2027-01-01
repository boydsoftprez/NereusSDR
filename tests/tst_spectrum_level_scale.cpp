// no-port-check: NereusSDR-original test. Nothing in this file is ported.
//
// The level scale and the grid stand still for a given range, and the receive
// offset (attenuation, calibration, a transverter's gain) moves the trace
// alone, as Thetis draws them (display.cs:9656 and 5255 [v2.10.3.15]).
//
// Modification history (NereusSDR):
//   2026-12-22: Created. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

#include <QtTest/QtTest>
#include <QImage>
#include <QPainter>

#include <cmath>
#include <optional>

#include "core/AppSettings.h"
#include "gui/SpectrumWidget.h"
#include "support/ImdSpectrumTestAccess.h"

using namespace NereusSDR;

namespace {
constexpr float kTop = -36.0f;      // the range the transverter captures show
constexpr float kBottom = -104.0f;
constexpr float kRawDbm = -75.0f;
constexpr int kPixels = 64;

template <typename Draw>
QImage drawn(const QSize& size, Draw&& draw)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    draw(p);
    return image;
}

// The rows holding a tick at the scale strip's left edge, below its arrows.
QVector<int> tickRows(const QImage& image, int stripLeft)
{
    QVector<int> rows;
    for (int y = 20; y < image.height(); ++y) {
        if (image.pixelColor(stripLeft + 3, y) != image.pixelColor(stripLeft + 5, y)
            && image.pixelColor(stripLeft + 2, y) == image.pixelColor(stripLeft + 3, y)) {
            rows.append(y);
        }
    }
    return rows;
}
} // namespace

class TestSpectrumLevelScale : public QObject
{
    Q_OBJECT

private slots:
    void init()    { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void theScaleStandsStillAndTheTraceMovesByTheOffset_data()
    {
        QTest::addColumn<float>("offsetDb");
        QTest::newRow("0 dB") << 0.0f;
        QTest::newRow("+20 dB") << 20.0f;
        QTest::newRow("-30 dB") << -30.0f;
    }

    void theScaleStandsStillAndTheTraceMovesByTheOffset()
    {
        QFETCH(float, offsetDb);
        SpectrumWidget still;
        SpectrumWidget moved;
        for (SpectrumWidget* w : {&still, &moved}) {
            w->resize(1000, 700);
            w->setDbmRange(-140.0f, -20.0f);
            w->setRenderedPixelsForTest(QVector<float>(kPixels, kRawDbm));
        }
        moved.setStationCalOffsetDb(offsetDb);

        const QRect r = still.spectrumRectForTest();
        const QRect strip(0, 0, 1000, r.height());
        const auto scale = [&](SpectrumWidget& w) {
            return drawn({1000, r.height()}, [&](QPainter& p) { w.drawDbmScaleForTest(p, strip); });
        };
        const auto grid = [&](SpectrumWidget& w) {
            return drawn({1000, r.height()}, [&](QPainter& p) { w.drawGridForTest(p, r); });
        };
        QCOMPARE(scale(moved), scale(still));
        QCOMPARE(grid(moved), grid(still));

        // The top is the reference level, the bottom the reference level less
        // the range, and the levels between are evenly spaced.
        const float top = moved.gridYForTest(-20.0f);
        const float bottom = moved.gridYForTest(-140.0f);
        QVERIFY(std::abs(top - float(r.top())) <= 1.0f);
        QVERIFY(std::abs(moved.gridYForTest(-80.0f) - (top + bottom) / 2.0f) < 0.01f);

        // The CPU path's trace, drawn alone, by its brightest row.
        const auto traceRow = [&](SpectrumWidget& w) {
            w.setPanFillEnabled(false);
            const QImage image = drawn({1000, r.height()}, [&](QPainter& p) {
                w.drawSpectrumForTest(p, r);
            });
            int row = -1;
            int best = 0;
            for (int y = 0; y < image.height(); ++y) {
                const int alpha = qAlpha(image.pixel(500, y));
                if (alpha > best) { best = alpha; row = y; }
            }
            return row;
        };
        QVERIFY(std::abs(traceRow(moved) - moved.gridYForTest(kRawDbm + offsetDb)) <= 1.5f);
#ifdef NEREUS_GPU_SPECTRUM
        // What the GPU path uploads: moved by exactly the offset.
        const auto traceY = [](SpectrumWidget& w) {
            const auto v = w.fftTraceVerticesForTest();
            return double(v.line.at(1)) * -0.5 * w.spectrumRectForTest().height();
        };
        const double perDb = (bottom - top) / 120.0;
        QVERIFY(std::abs((traceY(still) - traceY(moved)) - offsetDb * perDb)
                <= 0.01 * std::abs(offsetDb) + 0.05);
#endif
    }

    // Every number the scale shows at a multiple of the grid's step has a grid
    // line at its height, whatever the range's ends are.
    void gridLinesStandAtTheScalesNumbers_data()
    {
        QTest::addColumn<float>("bottom");
        QTest::addColumn<float>("top");
        QTest::newRow("68 dB, uneven ends") << kBottom << kTop;
        QTest::newRow("whole tens") << -140.0f << -40.0f;
        QTest::newRow("fraction") << -133.7f << -51.2f;
        QTest::newRow("across 0 dBm") << -97.0f << 13.0f;
        QTest::newRow("narrow") << -103.0f << -71.0f;
    }

    void gridLinesStandAtTheScalesNumbers()
    {
        QFETCH(float, bottom);
        QFETCH(float, top);
        SpectrumWidget w;
        w.resize(1000, 700);
        w.setDbmRange(bottom, top);
        const QVector<float> lines = w.dbGridLinesForTest();
        QVERIFY(!lines.isEmpty());
        QVERIFY(lines.first() > bottom && lines.first() <= bottom + 10.0f);
        QVERIFY(lines.last() < top && lines.last() >= top - 10.0f);
        for (const float line : lines) {
            QCOMPARE(std::fmod(line, 10.0f), 0.0f);
        }

        const int h = w.spectrumRectForTest().height();
        const QImage scale = drawn({1000, h}, [&](QPainter& p) {
            w.drawDbmScaleForTest(p, QRect(0, 0, 1000, h));
        });
        const QVector<int> ticks = tickRows(scale, 1000 - 36);
        QVERIFY2(ticks.size() >= 3, qPrintable(QString::number(ticks.size())));
        // No tick on top of another: the numbers do not crowd.
        for (int i = 1; i < ticks.size(); ++i) {
            QVERIFY2(ticks.at(i) - ticks.at(i - 1) > 10,
                     qPrintable(QStringLiteral("ticks at %1 and %2").arg(ticks.at(i - 1)).arg(ticks.at(i))));
        }
        int shared = 0;
        for (const float line : lines) {
            for (const int tick : ticks) {
                shared += std::abs(tick - w.gridYForTest(line)) <= 1.0f ? 1 : 0;
            }
        }
        QVERIFY2(shared >= 2, qPrintable(QStringLiteral("%1 lines at a number").arg(shared)));
    }

    // In 3D the bottom number is always drawn: no other runs into it.
    void the3DScaleKeepsItsBottomNumberClear()
    {
        SpectrumWidget w;
        const auto labels = [&w](float top) {
            return drawn({200, 600}, [&](QPainter& p) {
                w.drawDbmScaleLabelsForTest(p, QRect(0, 0, 200, 600), top, 68.0f);
            });
        };
        // The range ends 1 dB under a number, 9 px away.
        const QVector<int> ticks = tickRows(labels(-73.0f), 200 - 36);
        QVERIFY(ticks.size() >= 3);
        QVERIFY(ticks.last() - ticks.at(ticks.size() - 2) > 15);
    }

    // In 3D the grid lines stand on the 3D scale, not on the 2D range.
    void theGridFollowsThe3DScale()
    {
        SpectrumWidget w;
        w.resize(1000, 700);
        w.setSpectrumRenderMode(static_cast<int>(SpectrumRenderMode::Mode3D));
        w.setDbmRange(kBottom, kTop);
        w.setMeasuredNoiseFloorForTest(-72.0f);
        w.setStationCalOffsetDb(-40.0f);
        const float floorDbm = w.dssFloorDbm();
        const int h = w.spectrumRectForTest().height();
        const QImage scale = drawn({1000, h}, [&](QPainter& p) {
            w.drawDbmScale3DForTest(p, QRect(0, 0, 1000, h), floorDbm);
        });
        const QVector<int> ticks = tickRows(scale, 1000 - 36);
        const QVector<float> lines = w.dbGridLinesForTest();
        QVERIFY(lines.size() >= 6);
        QVERIFY(lines.first() > floorDbm && lines.last() < floorDbm + 68.0f);
        int shared = 0;
        for (const float line : lines) {
            for (const int tick : ticks) {
                shared += std::abs(tick - w.gridYForTest(line)) <= 1.0f ? 1 : 0;
            }
        }
        QVERIFY2(shared >= 5, qPrintable(QString::number(shared)));
    }

    // The 3D floor and the grid's noise floor follow are in dBm.
    void theMeasuredFloorTakesTheOffset()
    {
        SpectrumWidget w;
        w.setMeasuredNoiseFloorForTest(-80.0f);
        const float before = w.dssFloorDbm();
        w.setStationCalOffsetDb(-40.0f);
        QCOMPARE(w.dssFloorDbm(), before - 40.0f);
    }

    void theImdReadingsAreInDbm()
    {
        SpectrumWidget w;
        w.resize(800, 600);
        w.setDbmScaleVisible(false);
        w.setSampleRate(192000.0);
        w.setDdcCenterFrequency(14200000.0);
        w.setDisplayWindowPreservingHistory(14200000.0, 48000.0);
        w.setDisplayDuplex(true);
        w.setMoxOverlay(true);
        w.setTestingIMD(true);
        w.setShowIMDMeasurements(true);
        QVector<float> pixels(800, -120.0f);
        const QVector<int> at{100, 220, 340, 460, 580, 700};
        const QVector<float> level{-88.0f, -65.0f, -22.0f, -22.0f, -65.0f, -88.0f};
        for (int i = 0; i < at.size(); ++i) { pixels[at.at(i)] = level.at(i); }
        w.setTxAttenuatorOffsetDb(31.0f);
        ImdSpectrumTestAccess::seedVisiblePixels(w, pixels);
        const ImdMeasurementFrame& frame = w.imdMeasurementFrame();
        QCOMPARE(frame.status, ImdStatus::Valid);
        QCOMPARE(frame.peaks[0]->absoluteDbm, 9.0f);
        QCOMPARE(frame.peaks[0]->relativeDbc, std::optional<float>(0.0f));
    }
};

QTEST_MAIN(TestSpectrumLevelScale)
#include "tst_spectrum_level_scale.moc"
