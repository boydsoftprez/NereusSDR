// no-port-check: NereusSDR-original tests for BandwidthFilterPane on the GPU.
// Modification history (NereusSDR):
//   2026-11-26 - Written: the filter pane as a QRhiWidget. Its GPU frame
//                 against its own raster drawing of the same state (the
//                 instruments sheet's "filter" scene), a new trace uploading
//                 vertices only with no raster widget of the window painted,
//                 every other change rebuilding the kept layers, dragging,
//                 and moving the pane into another window. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
#include <QtTest>
#include <QApplication>
#include <QPointer>
#include <QSignalSpy>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <functional>

#include "NativeWindowFrames.h"
#include "core/ControlRanges.h"
#include "gui/widgets/BandwidthFilterPane.h"

using namespace NereusSDR;

namespace {

// The instruments sheet's "filter" scene (tests/visual/PreviewScenes.cpp):
// RX A, USB 150..2850 on 14.225 MHz, and its fixed trace.
constexpr double kSceneFrequencyHz = 14225000.0;
constexpr int kSceneLowHz = 150;
constexpr int kSceneHighHz = 2850;
constexpr int kSceneTracePoints = 160;

// The tolerance of the acceptance: a mean of at most 3 per channel, and a
// peak no more than one pixel to the side.
constexpr double kMaxMeanDifference = 3.0;
constexpr int kMaxPeakShift = 1;

constexpr int kFrameTimeoutMs = 3000;

// A copy of sheetTrace() in tests/visual/PreviewScenes.cpp: a deterministic
// noise floor near -118 dBm, a USB voice hump from +200 to +2700 Hz, and a
// carrier at +1200 Hz. `humpShift` moves the hump only, which changes
// neither the floor's tenth percentile nor the carrier, so the level grid's
// numbers stay.
QVector<float> sceneTrace(int spanHz, double humpShift = 0.0)
{
    QVector<float> trace(kSceneTracePoints);
    for (int i = 0; i < kSceneTracePoints; ++i) {
        const double offsetHz = -spanHz / 2.0 + spanHz * i / (kSceneTracePoints - 1.0);
        double dbm = -118.0 + 2.5 * std::sin(i * 1.7) + 1.5 * std::sin(i * 0.37);
        if (offsetHz >= 200.0 && offsetHz <= 2700.0) {
            dbm = std::max(dbm, -86.0 + humpShift + 6.0 * std::sin(offsetHz / 350.0) + 2.0 * std::sin(i * 2.3));
        }
        if (std::abs(offsetHz - 1200.0) < spanHz / double(kSceneTracePoints)) {
            dbm = -62.0;
        }
        trace[i] = static_cast<float>(dbm);
    }
    return trace;
}

// The pane's x for an offset, as BandwidthFilterPane::hzToX (plot inset 6).
int xFor(const BandwidthFilterPane& pane, int hz)
{
    const int plotWidth = std::max(1, pane.width() - 12);
    const double frac = (static_cast<double>(hz) + pane.span() / 2.0) / pane.span();
    return 6 + static_cast<int>(std::lround(frac * plotWidth));
}

void sendMouse(QWidget* w, QEvent::Type type, const QPoint& pos)
{
    const Qt::MouseButton button = (type == QEvent::MouseMove) ? Qt::NoButton : Qt::LeftButton;
    const Qt::MouseButtons buttons =
        (type == QEvent::MouseButtonRelease || type == QEvent::MouseMove) ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent ev(type, QPointF(pos), QPointF(w->mapToGlobal(pos)), button, buttons, Qt::NoModifier);
    QCoreApplication::sendEvent(w, &ev);
}

// Counts the paint events of every widget it filters.
class PaintCounter : public QObject {
public:
    int paints{0};
    QStringList who;
    bool eventFilter(QObject* o, QEvent* e) override
    {
        if (e->type() == QEvent::Paint) {
            ++paints;
            who << QString::fromLatin1(o->metaObject()->className());
        }
        return false;
    }
};

// Warnings Qt prints while a frame is read back, for a skip's reason.
QStringList g_warnings;
void collectWarnings(QtMsgType type, const QMessageLogContext&, const QString& msg)
{
    if (type == QtWarningMsg || type == QtCriticalMsg) {
        g_warnings << msg;
    }
}

struct Comparison {
    double mean{0.0};
    int peakShift{0};
    int peakRows{0};
};

// Mean difference per channel over the whole frame, and how far the curve's
// peak sits to the side in the rows that hold it: within `around` pixels of
// the peak's x (found on the raster frame), the center of the line in each
// of the curve's first rows from the top.
Comparison compare(const QImage& gpuIn, const QImage& cpuIn)
{
    const QImage gpu = gpuIn.convertToFormat(QImage::Format_ARGB32);
    const QImage cpu = cpuIn.convertToFormat(QImage::Format_ARGB32);
    const int w = std::min(gpu.width(), cpu.width());
    const int h = std::min(gpu.height(), cpu.height());
    Comparison out;
    qint64 sum = 0;
    for (int y = 0; y < h; ++y) {
        const auto* a = reinterpret_cast<const QRgb*>(gpu.constScanLine(y));
        const auto* b = reinterpret_cast<const QRgb*>(cpu.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            sum += std::abs(qRed(a[x]) - qRed(b[x])) + std::abs(qGreen(a[x]) - qGreen(b[x]))
                 + std::abs(qBlue(a[x]) - qBlue(b[x]));
        }
    }
    out.mean = static_cast<double>(sum) / (3.0 * w * h);

    const qreal dpr = cpuIn.devicePixelRatio();
    const int around = static_cast<int>(std::lround(12 * dpr));
    // Amber: red and green over blue. The edges and handles are blue.
    const auto amber = [](QRgb p) { return qRed(p) + qGreen(p) - 2 * qBlue(p); };
    const int top = static_cast<int>(30 * dpr);
    // The peak: the first row under the plot's top with a bright amber
    // pixel, left of the level numbers.
    int cx = -1;
    for (int y = top; y < h && cx < 0; ++y) {
        for (int x = 0; x < w - static_cast<int>(50 * dpr); ++x) {
            if (amber(cpu.pixel(x, y)) > 120) {
                cx = x;
                break;
            }
        }
    }
    if (cx < 0) {
        return out;
    }
    // In each row from the peak down, where the raster frame holds the
    // line, the line's x as the amber-weighted center of its pixels: a
    // narrow spike has two legs of nearly equal brightness, and the
    // brightest single pixel jumps between them on a difference of two
    // levels out of 255.
    // The GPU frame is read with a lower floor: at the spike's tip a row
    // can sit a few levels under the raster frame's and still hold the line.
    const auto center = [&](const QImage& img, int y, int floor, bool* found) {
        double weight = 0.0;
        double sumX = 0.0;
        for (int x = std::max(0, cx - around); x < std::min(w, cx + around); ++x) {
            const double v = std::max(0, amber(img.pixel(x, y)) - floor);
            weight += v;
            sumX += v * x;
        }
        *found = weight > 0.0;
        return *found ? sumX / weight : 0.0;
    };
    int rowsSeen = 0;
    double worst = 0.0;
    for (int y = top; y < h && rowsSeen < static_cast<int>(6 * dpr); ++y) {
        bool inCpu = false;
        bool inGpu = false;
        const double xc = center(cpu, y, 60, &inCpu);
        const double xg = center(gpu, y, 20, &inGpu);
        if (!inCpu) {
            continue;
        }
        ++rowsSeen;
        worst = std::max(worst, inGpu ? std::abs(xc - xg) : double(w));
    }
    out.peakShift = static_cast<int>(std::lround(worst));
    out.peakRows = rowsSeen;
    return out;
}

} // namespace

class TstBandwidthFilterPaneGpu : public QObject {
    Q_OBJECT

    QWidget* m_host{nullptr};
    BandwidthFilterPane* m_pane{nullptr};

    // A frame from the GPU, or a null image with the reason in `why`.
    QImage gpuFrame(BandwidthFilterPane& pane, QString* why)
    {
#ifdef NEREUS_METER_GPU
        QRhiWidget* surface = pane.gpuSurfaceForTest();
        if (surface == nullptr) {
            *why = QStringLiteral("the pane has no GPU surface");
            return {};
        }
        QSignalSpy submitted(surface, &QRhiWidget::frameSubmitted);
        const NativeWindowFrames::FrameWait wait =
            NativeWindowFrames::requestFrame(*surface, submitted, kFrameTimeoutMs);
        if (wait != NativeWindowFrames::FrameWait::Submitted) {
            *why = QString::fromLatin1(wait == NativeWindowFrames::FrameWait::Hidden
                                           ? NativeWindowFrames::kHiddenFailure
                                           : NativeWindowFrames::kStalledFailure);
            return {};
        }
        g_warnings.clear();
        const QtMessageHandler previous = qInstallMessageHandler(collectWarnings);
        QImage image = surface->grabFramebuffer();
        qInstallMessageHandler(previous);
        if (image.isNull()) {
            *why = QStringLiteral("GPU readback failed on this PC: %1").arg(g_warnings.join(QStringLiteral("; ")));
        }
        return image;
#else
        Q_UNUSED(pane);
        *why = QStringLiteral("this build draws the pane with QPainter");
        return {};
#endif
    }

    // The GPU frame of the pane held against its raster drawing of the same
    // frame. Skips (with the reason) when the frame cannot be read back.
    bool frameMatches(const QString& what)
    {
        QString why;
        const QImage gpu = gpuFrame(*m_pane, &why);
        if (gpu.isNull()) {
            if (why.startsWith(QStringLiteral("GPU readback failed"))) {
                QTest::qSkip(qPrintable(why), __FILE__, __LINE__);
            } else {
                QTest::qFail(qPrintable(QStringLiteral("%1: %2").arg(what, why)), __FILE__, __LINE__);
            }
            return false;
        }
        const QImage cpu = m_pane->cpuFrameForTest(gpu.devicePixelRatio());
        const QString dir = qEnvironmentVariable("NEREUS_FILTER_PANE_GPU_FRAMES");
        if (!dir.isEmpty()) {
            QString name = what;
            name.replace(QLatin1Char(' '), QLatin1Char('_'));
            gpu.save(QStringLiteral("%1/%2_gpu.png").arg(dir, name));
            cpu.save(QStringLiteral("%1/%2_cpu.png").arg(dir, name));
        }
        const Comparison c = compare(gpu, cpu);
        qInfo().noquote() << QStringLiteral("%1: mean difference %2 per channel, peak %3 px over %4 rows (%5x%6)")
                                 .arg(what).arg(c.mean, 0, 'f', 2).arg(c.peakShift).arg(c.peakRows)
                                 .arg(gpu.width()).arg(gpu.height());
        if (c.mean > kMaxMeanDifference) {
            QTest::qFail(qPrintable(QStringLiteral("%1: mean difference %2").arg(what).arg(c.mean)), __FILE__, __LINE__);
            return false;
        }
        if (c.peakShift > kMaxPeakShift) {
            QTest::qFail(qPrintable(QStringLiteral("%1: peak moved %2 px").arg(what).arg(c.peakShift)), __FILE__, __LINE__);
            return false;
        }
        return true;
    }

    // One new trace, and the frame it asks for.
    bool feed(const QVector<float>& trace)
    {
#ifdef NEREUS_METER_GPU
        QRhiWidget* surface = m_pane->gpuSurfaceForTest();
        if (surface == nullptr) {
            return false;
        }
        QSignalSpy submitted(surface, &QRhiWidget::frameSubmitted);
        m_pane->setTrace(trace);
        const NativeWindowFrames::FrameWait wait =
            NativeWindowFrames::waitForFrames(*surface, submitted, 1, kFrameTimeoutMs);
        return wait == NativeWindowFrames::FrameWait::Submitted;
#else
        Q_UNUSED(trace);
        return false;
#endif
    }

private slots:
    void init()
    {
        m_host = new QWidget;
        m_host->setAttribute(Qt::WA_StyledBackground, true);
        m_host->setStyleSheet(QStringLiteral("background: #101014;"));
        auto* layout = new QVBoxLayout(m_host);
        m_pane = new BandwidthFilterPane(m_host);
        m_pane->setLabel(QStringLiteral("RX A"));
        m_pane->setAccent(QColor::fromRgb(ControlRanges::sliceColour(0)));
        m_pane->setHasFrequency(true);
        m_pane->setVfoFrequency(kSceneFrequencyHz);
        m_pane->setFilter(kSceneLowHz, kSceneHighHz);
        m_pane->setTrace(sceneTrace(m_pane->spanHz()));
        layout->addWidget(m_pane);
        m_host->resize(380, 160);
        m_host->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_host, 5000));
    }

    void cleanup()
    {
        delete m_host;
        m_host = nullptr;
        m_pane = nullptr;
    }

    void theGpuFrameMatchesTheRasterDrawing()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
#ifndef NEREUS_METER_GPU
        QSKIP("this build draws the pane with QPainter");
#endif
        QVERIFY(m_pane->drawsOnGpuForTest());
        frameMatches(QStringLiteral("filter scene"));
    }

    void aNewTraceUploadsVerticesOnly()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
#ifndef NEREUS_METER_GPU
        QSKIP("this build draws the pane with QPainter");
#endif
        if (!frameMatches(QStringLiteral("before the traces"))) {
            return;
        }
        const int uploads = m_pane->textureUploadsForTest();
        QVERIFY(uploads >= 2);

        PaintCounter raster;
        m_host->installEventFilter(&raster);
        // Every widget of the window but the GPU surface, the pane itself
        // included: its raster paint would be a raster flush of the window.
        for (QWidget* w : m_host->findChildren<QWidget*>()) {
            if (w != m_pane->gpuSurfaceForTest()) {
                w->installEventFilter(&raster);
            }
        }
        QCoreApplication::processEvents();
        raster.paints = 0;
        raster.who.clear();
        for (int i = 0; i < 10; ++i) {
            QVERIFY2(feed(sceneTrace(m_pane->spanHz(), (i % 4) - 1.5)),
                     qPrintable(QStringLiteral("no frame for trace %1").arg(i)));
        }
        QCoreApplication::processEvents();
        QCOMPARE(m_pane->textureUploadsForTest(), uploads);
        QVERIFY2(raster.paints == 0, qPrintable(QStringLiteral("%1 raster paints: %2")
                                                    .arg(raster.paints).arg(raster.who.join(QLatin1Char(' ')))));
        frameMatches(QStringLiteral("after the traces"));
        QCOMPARE(m_pane->textureUploadsForTest(), uploads);
    }

    void everyOtherChangeRebuildsTheLayers()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
#ifndef NEREUS_METER_GPU
        QSKIP("this build draws the pane with QPainter");
#endif
        if (!frameMatches(QStringLiteral("start"))) {
            return;
        }
        struct Change {
            const char* what;
            std::function<void()> apply;
        };
        BandwidthFilterPane* pane = m_pane;
        const QVector<Change> changes = {
            {"size", [this] { m_host->resize(620, 150); }},
            {"label", [pane] { pane->setLabel(QStringLiteral("RX B")); }},
            {"vfo", [pane] { pane->setVfoFrequency(7192500.0); }},
            {"span", [pane] { pane->setSpan(6000); }},
            {"filter", [pane] { pane->setFilter(-2850, -150); }},
            {"hover", [pane] { sendMouse(pane, QEvent::MouseMove, QPoint(xFor(*pane, -150), 60)); }},
            {"drag state", [pane] { sendMouse(pane, QEvent::MouseButtonPress, QPoint(xFor(*pane, -150), 60)); }},
            {"drag end", [pane] { sendMouse(pane, QEvent::MouseButtonRelease, QPoint(xFor(*pane, -150), 60)); }},
            {"leave", [pane] { QEvent ev(QEvent::Leave); QCoreApplication::sendEvent(pane, &ev); }},
            {"accent", [pane] { pane->setAccent(QColor::fromRgb(ControlRanges::sliceColour(1))); }},
            {"colors", [pane] { QPalette pal = pane->palette(); pal.setColor(QPalette::Window, Qt::darkCyan); pane->setPalette(pal); }},
            {"font", [pane] { QFont f = pane->font(); f.setPointSizeF(f.pointSizeF() + 2.0); pane->setFont(f); }},
            {"level numbers", [pane] {
                 QVector<float> loud = sceneTrace(pane->spanHz());
                 for (float& v : loud) { v += 25.0f; }
                 pane->setTrace(loud);
             }},
            {"no radio", [pane] { pane->setHasFrequency(false); }},
        };
        for (const Change& change : changes) {
            const int before = m_pane->textureUploadsForTest();
            change.apply();
            QCoreApplication::processEvents();
            if (!frameMatches(QString::fromLatin1(change.what))) {
                return;
            }
            // Accent and colors are drawn from the style's roles, not from
            // the pane's palette, so a rebuild there need not change a pixel;
            // the others must have been painted again.
            QVERIFY2(m_pane->textureUploadsForTest() > before,
                     qPrintable(QStringLiteral("%1: no layer rebuilt").arg(QLatin1String(change.what))));
        }
    }

    void draggingWorksAsBefore()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
        // By name: the pointer to a signal of a class in the library does
        // not always resolve to the library's own in this test (MinGW).
        QSignalSpy edges(m_pane, SIGNAL(filterChanged(int,int)));
        QSignalSpy centre(m_pane, SIGNAL(filterCentreChanged(int)));
        QVERIFY(edges.isValid() && centre.isValid());

        // The low edge 40 pixels to the right: only that edge moves.
        const int xl = xFor(*m_pane, kSceneLowHz);
        sendMouse(m_pane, QEvent::MouseButtonPress, QPoint(xl, 60));
        sendMouse(m_pane, QEvent::MouseMove, QPoint(xl + 40, 60));
        sendMouse(m_pane, QEvent::MouseButtonRelease, QPoint(xl + 40, 60));
        QCOMPARE(edges.count(), 1);
        const int low = edges.last().at(0).toInt();
        QCOMPARE(edges.last().at(1).toInt(), kSceneHighHz);
        QVERIFY2(low > kSceneLowHz + 800 && low % 10 == 0, qPrintable(QString::number(low)));

        // The body 30 pixels to the left: the centre moves, not the width.
        const int mid = (xl + xFor(*m_pane, kSceneHighHz)) / 2;
        sendMouse(m_pane, QEvent::MouseButtonPress, QPoint(mid, 60));
        sendMouse(m_pane, QEvent::MouseMove, QPoint(mid - 30, 60));
        sendMouse(m_pane, QEvent::MouseButtonRelease, QPoint(mid - 30, 60));
        QCOMPARE(centre.count(), 1);
        QVERIFY(centre.last().at(0).toInt() < (kSceneLowHz + kSceneHighHz) / 2);
        QCOMPARE(edges.count(), 1);
#ifdef NEREUS_METER_GPU
        if (m_pane->drawsOnGpuForTest()) {
            frameMatches(QStringLiteral("after dragging"));
        }
#endif
    }

    // A container that floats or docks moves its content into another
    // top-level window. The pane must draw there too.
    void survivesMovingToAnotherWindow()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
#ifndef NEREUS_METER_GPU
        QSKIP("this build draws the pane with QPainter");
#endif
        if (!frameMatches(QStringLiteral("first window"))) {
            return;
        }
        QWidget other;
        other.setAttribute(Qt::WA_StyledBackground, true);
        other.setStyleSheet(QStringLiteral("background: #101014;"));
        auto* layout = new QVBoxLayout(&other);
        other.resize(400, 170);
        other.move(m_host->pos() + QPoint(60, 60));
        // Every warning while the pane moves and draws there: a swap chain
        // the new window could not make means a blank pane on the screen,
        // although a read-back frame (rendered to a texture) looks right.
        g_warnings.clear();
        const QtMessageHandler previous = qInstallMessageHandler(collectWarnings);
        m_pane->hide();
        m_pane->setParent(&other);
        layout->addWidget(m_pane);
        m_pane->show();
        other.show();
        const bool exposed = QTest::qWaitForWindowExposed(&other, 5000);
        QTest::qWait(200);
        qInstallMessageHandler(previous);
        const QStringList moveWarnings = g_warnings;
        QVERIFY(exposed);
        for (const QString& warning : moveWarnings) {
            QVERIFY2(!warning.contains(QLatin1String("swapchain")), qPrintable(warning));
        }
        const bool moved = frameMatches(QStringLiteral("second window"));
        // And back, as a container docking again.
        m_pane->hide();
        m_pane->setParent(m_host);
        m_host->layout()->addWidget(m_pane);
        m_pane->show();
        QCoreApplication::processEvents();
        if (moved) {
            frameMatches(QStringLiteral("back in the first window"));
        }
        QVERIFY(m_pane->parentWidget() == m_host);
    }

    // As ContainerManager floats a container: the widget around the pane
    // moves into another window, the pane with it.
    void survivesItsContainerMovingToAnotherWindow()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
#ifndef NEREUS_METER_GPU
        QSKIP("this build draws the pane with QPainter");
#endif
        auto* container = new QWidget(m_host);
        auto* inner = new QVBoxLayout(container);
        m_host->layout()->addWidget(container);
        m_pane->setParent(container);
        inner->addWidget(m_pane);
        m_pane->show();
        container->show();
        QCoreApplication::processEvents();
        if (!frameMatches(QStringLiteral("container docked"))) {
            return;
        }
        QWidget floating;
        floating.setAttribute(Qt::WA_StyledBackground, true);
        floating.setStyleSheet(QStringLiteral("background: #101014;"));
        auto* layout = new QVBoxLayout(&floating);
        floating.resize(420, 190);
        floating.move(m_host->pos() + QPoint(80, 80));
        g_warnings.clear();
        const QtMessageHandler previous = qInstallMessageHandler(collectWarnings);
        container->hide();
        container->setParent(&floating);
        layout->addWidget(container);
        container->show();
        floating.show();
        const bool exposed = QTest::qWaitForWindowExposed(&floating, 5000);
        QTest::qWait(200);
        qInstallMessageHandler(previous);
        const QStringList moveWarnings = g_warnings;
        QVERIFY(exposed);
        for (const QString& warning : moveWarnings) {
            QVERIFY2(!warning.contains(QLatin1String("swapchain")), qPrintable(warning));
        }
        frameMatches(QStringLiteral("container floated"));
        // The container goes back before the floating window goes.
        container->setParent(m_host);
        m_host->layout()->addWidget(container);
        container->show();
        QCoreApplication::processEvents();
    }
};

QTEST_MAIN(TstBandwidthFilterPaneGpu)
#include "tst_bandwidth_filter_pane_gpu.moc"
