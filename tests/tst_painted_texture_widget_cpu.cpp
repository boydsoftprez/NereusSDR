// no-port-check: NereusSDR-original tests for PaintedTextureWidget.
// Modification history (NereusSDR):
//   2026-11-26 - Written: the class's CPU branch (NEREUS_METER_GPU
//                 undefined, the D3 builds), compiled into this test on its
//                 own: a plain QWidget whose paintEvent draws what
//                 renderContentForTest draws, at ratio 1 and 2, and whose
//                 requestRepaint asks for a paint. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
#include <QtTest>
#include <QApplication>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

#include <type_traits>

#include "gui/widgets/PaintedTextureWidget.h"

#ifdef NEREUS_METER_GPU
#error "tst_painted_texture_widget_cpu must compile PaintedTextureWidget without NEREUS_METER_GPU"
#endif

using namespace NereusSDR;

static_assert(std::is_same_v<PaintedTextureBaseClass, QWidget>,
              "without NEREUS_METER_GPU the widget is a plain QWidget");

namespace {

// Antialiased shapes, a gradient, transparent corners and text: the kinds
// of drawing the meters do.
class Probe : public PaintedTextureWidget {
public:
    int value{40};
protected:
    void paintContent(QPainter& p) override
    {
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0.0, QColor(0x5a, 0x5a, 0x5c));
        g.setColorAt(1.0, QColor(0xe2, 0xc3, 0x84));
        QPainterPath path;
        path.addRoundedRect(r, 9, 9);
        p.fillPath(path, g);
        p.setPen(QPen(QColor(0x10, 0x0c, 0x08), 1.7, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(r.center().x(), r.bottom()),
                   QPointF(r.left() + r.width() * value / 100.0, r.top() + 8.3));
        p.drawText(r, Qt::AlignCenter, QStringLiteral("PERCENT %1").arg(value));
    }
};

QImage widgetFrame(QWidget& w, qreal dpr)
{
    QImage img(w.size() * dpr, QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    w.render(&img, QPoint(), QRegion(), QWidget::RenderFlags());
    return img;
}

} // namespace

class TstPaintedTextureWidgetCpu : public QObject {
    Q_OBJECT

private slots:
    void paintEventDrawsTheContent_data()
    {
        QTest::addColumn<qreal>("dpr");
        QTest::newRow("ratio 1") << qreal(1.0);
        QTest::newRow("ratio 2") << qreal(2.0);
    }

    void paintEventDrawsTheContent()
    {
        QFETCH(qreal, dpr);
        Probe probe;
        probe.resize(150, 132);
        const QImage want = probe.renderContentForTest(dpr);
        const QImage got = widgetFrame(probe, dpr);
        QCOMPARE(got.size(), want.size());
        QVERIFY2(got == want, "paintEvent drew other pixels than renderContentForTest");
        QVERIFY(probe.contentPaintCount() > 0);
    }

    void requestRepaintAsksForAPaint()
    {
        Probe probe;
        probe.resize(150, 132);
        probe.show();
        QVERIFY(QTest::qWaitForWindowExposed(&probe));
        QTRY_VERIFY(probe.contentPaintCount() > 0);
        const quint64 before = probe.contentPaintCount();
        probe.value = 80;
        probe.requestRepaint();
        QTRY_VERIFY(probe.contentPaintCount() > before);
    }
};

QTEST_MAIN(TstPaintedTextureWidgetCpu)
#include "tst_painted_texture_widget_cpu.moc"
