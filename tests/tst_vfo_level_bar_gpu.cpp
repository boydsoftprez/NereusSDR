// =================================================================
// tests/tst_vfo_level_bar_gpu.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test.
//
// The flag's S-meter bar drawn in the spectrum's GPU pass (screen-thread
// plan, D6). The bar redraws 13 to 16 times a second. As a raster widget
// over the GPU spectrum each redraw put the spectrum into a raster repaint
// pass and a full backing-store copy. Now the flag leaves the bar's
// rectangle clear and the spectrum draws there what the flag showed: the
// flag's translucent panel with the bar on it (VfoWidget::levelBarPicture).
//
// - The picture equals what the flag draws at the bar's rectangle over a
//   clear ground, and the flag drawing elsewhere leaves that rectangle
//   clear, at ratio 1 and 2, classic and workspace look (no GPU needed).
// - On the GPU, the window shows the same flag as the CPU bar does, within
//   readback tolerance, at several levels, after a tune, folded, and with
//   two flags over each other; a widget under or over the bar, or another
//   flag over it, sends it back to the flag.
// - A level step repaints no raster widget.
//
// Pictures go to NEREUS_T9C_CAPTURE_DIR when set. The GPU cases skip where
// no QRhi comes up.
//
// Modification history (NereusSDR):
//   2026-11-27 - Written by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================
#include <QtTest/QtTest>

#include <QDir>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QSignalSpy>
#include <QVector>

#include <algorithm>
#include <cmath>

#include "NativeWindowFrames.h"
#include "gui/SpectrumWidget.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/VfoLevelBar.h"
#include "gui/widgets/VfoWidget.h"

using namespace NereusSDR;

namespace {

struct LevelCase {
    const char* name;
    float dbm;
    const char* source;  // VfoWidget::setSMeterSource: "Max Bin" prints MAX, "Sig Avg" AV
};

const LevelCase kLevelCases[] = {
    {"floor",   -130.0f, "Signal"},
    {"s5",       -97.0f, "Signal"},
    {"s9",       -73.0f, "Signal"},
    {"plus40",   -33.0f, "Max Bin"},
    {"ceiling",  -20.0f, "Sig Avg"},
    {"noread",  -400.0f, "Signal"},
};

// Per channel, between the window's raster blend of the flag and the GPU
// blend of the same premultiplied picture.
constexpr int kReadbackTolerance = 2;
constexpr int kFrameTimeoutMs = 3000;
constexpr double kCentreHz = 14'100'000.0;
constexpr double kSpanHz = 192'000.0;
// A ground for the pictures saved for review.
const QColor kCaptureGround(0x20, 0x30, 0x48);

void setLevel(VfoWidget& flag, const LevelCase& c)
{
    flag.setSMeterSource(QString::fromLatin1(c.source), true);
    flag.setSmeter(c.dbm);
}

QImage renderFlag(VfoWidget& flag, qreal dpr)
{
    QImage img(qRound(flag.width() * dpr), qRound(flag.height() * dpr),
               QImage::Format_ARGB32_Premultiplied);
    img.setDevicePixelRatio(dpr);
    img.fill(Qt::transparent);
    flag.render(&img, QPoint(), QRegion(), QWidget::DrawChildren);
    return img;
}

QRect devicePixels(const QRect& logical, qreal dpr)
{
    return {qRound(logical.x() * dpr), qRound(logical.y() * dpr),
            qRound(logical.width() * dpr), qRound(logical.height() * dpr)};
}

// The largest channel difference between two images of one size, and how
// many pixels differ at all.
struct Diff {
    int maxChannel{0};
    int pixels{0};
    QPoint first{-1, -1};
};

Diff compare(const QImage& a, const QImage& b)
{
    Diff d;
    const QImage ia = a.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const QImage ib = b.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (ia.size() != ib.size()) {
        d.maxChannel = 256;
        return d;
    }
    for (int y = 0; y < ia.height(); ++y) {
        const QRgb* la = reinterpret_cast<const QRgb*>(ia.constScanLine(y));
        const QRgb* lb = reinterpret_cast<const QRgb*>(ib.constScanLine(y));
        for (int x = 0; x < ia.width(); ++x) {
            if (la[x] == lb[x]) {
                continue;
            }
            const int m = std::max({std::abs(qRed(la[x]) - qRed(lb[x])),
                                    std::abs(qGreen(la[x]) - qGreen(lb[x])),
                                    std::abs(qBlue(la[x]) - qBlue(lb[x])),
                                    std::abs(qAlpha(la[x]) - qAlpha(lb[x]))});
            if (d.pixels == 0) {
                d.first = QPoint(x, y);
            }
            ++d.pixels;
            d.maxChannel = std::max(d.maxChannel, m);
        }
    }
    return d;
}

QString describe(const Diff& d)
{
    return QStringLiteral("%1 pixels differ, by up to %2; first at (%3, %4)")
        .arg(d.pixels).arg(d.maxChannel).arg(d.first.x()).arg(d.first.y());
}

void save(const QImage& img, const QString& name)
{
    const QString dir = qEnvironmentVariable("NEREUS_T9C_CAPTURE_DIR");
    if (dir.isEmpty()) {
        return;
    }
    QDir().mkpath(dir);
    QImage out(img.size(), QImage::Format_ARGB32_Premultiplied);
    out.setDevicePixelRatio(img.devicePixelRatio());
    out.fill(kCaptureGround);
    {
        QPainter p(&out);
        p.drawImage(QPoint(0, 0), img.convertToFormat(QImage::Format_ARGB32_Premultiplied));
    }
    out.save(dir + QLatin1Char('/') + name + QStringLiteral(".png"));
}

// Counts the paint events the widgets it watches receive.
class PaintCounter : public QObject {
public:
    int paints{0};
    QStringList who;
protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Paint) {
            ++paints;
            if (who.size() < 8) {
                who.append(QString::fromLatin1(watched->metaObject()->className()));
            }
        }
        return QObject::eventFilter(watched, event);
    }
};

QVector<float> syntheticBins()
{
    constexpr int fftSize = 4096;
    QVector<float> bins(fftSize, 1e-12f);
    for (int i = 0; i < fftSize; ++i) {
        bins[i] += static_cast<float>(std::abs(std::sin(i * 0.013f))) * 3e-11f;
    }
    bins[1700] = 1e-6f;
    bins[2048] = 1e-4f;
    return bins;
}

}  // namespace

class TestVfoLevelBarGpu : public QObject {
    Q_OBJECT

private:
#ifdef NEREUS_GPU_SPECTRUM
    struct Pan {
        QWidget window;
        SpectrumWidget* spectrum{nullptr};
        VfoWidget* flag{nullptr};
    };

    static void buildPan(Pan& pan)
    {
        pan.window.resize(900, 420);
        pan.spectrum = new SpectrumWidget(&pan.window);
        pan.spectrum->setGeometry(0, 0, 900, 420);
        SpectrumWidget& w = *pan.spectrum;
        w.setSpectrumRenderMode(static_cast<int>(SpectrumRenderMode::Mode2D));
        w.setSampleRate(kSpanHz);
        w.setDdcCenterFrequency(kCentreHz);
        w.setFrequencyRange(kCentreHz, kSpanHz);
        w.setDbmRange(-140.0f, -40.0f);
        pan.flag = w.addVfoWidget(0);
        pan.flag->setFrequency(kCentreHz - 30'000.0);
        w.setVfoFrequency(kCentreHz - 30'000.0);
    }

    // Spectrum frames, each drawn, so the flag has a moving trace under it.
    static bool feed(SpectrumWidget& w, QSignalSpy& submitted, int frames)
    {
        const QVector<float> bins = syntheticBins();
        for (int i = 0; i < frames; ++i) {
            w.updateSpectrumLinear(0, bins, 2.0, -10.0);
            const NativeWindowFrames::FrameWait wait =
                NativeWindowFrames::requestFrame(w, submitted, kFrameTimeoutMs);
            if (wait != NativeWindowFrames::FrameWait::Submitted) {
                return false;
            }
        }
        return true;
    }

    // The pan as the window composites it: the GPU frame, and over it the
    // raster children as the backing store holds them, drawn in stacking
    // order on a clear layer (the hole Qt punches for the GPU widget) and
    // blended premultiplied. QWidget::grab() is not that: it draws the
    // children straight onto the opaque frame, where text takes subpixel
    // antialiasing it never gets over the translucent flag on screen.
    static QImage panPicture(SpectrumWidget& w)
    {
        QApplication::processEvents();
        QImage frame = w.grabFramebuffer();
        if (frame.isNull()) {
            return frame;
        }
        frame = frame.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        const qreal dpr = static_cast<qreal>(frame.width()) / w.width();
        frame.setDevicePixelRatio(dpr);
        QImage layer(frame.size(), QImage::Format_ARGB32_Premultiplied);
        layer.setDevicePixelRatio(dpr);
        layer.fill(Qt::transparent);
        for (QObject* o : w.children()) {
            auto* child = qobject_cast<QWidget*>(o);
            if (child == nullptr || child->isWindow() || child->isHidden()) {
                continue;
            }
            child->render(&layer, child->pos(), QRegion(),
                          QWidget::DrawWindowBackground | QWidget::DrawChildren);
        }
        QPainter p(&frame);
        p.drawImage(QPoint(0, 0), layer);
        p.end();
        return frame;
    }

    // The pan's flags as the CPU bar draws them, then with the bars on the
    // GPU: the region `area` (logical) must match within readback tolerance.
    static void verifyAsTheCpuBar(SpectrumWidget& w, const QRect& area, const QString& name)
    {
        w.setLevelBarsOnGpuForTest(false);
        const QImage before = panPicture(w);
        w.setLevelBarsOnGpuForTest(true);
        const QImage after = panPicture(w);
        QVERIFY(!before.isNull() && !after.isNull());
        const qreal dpr = before.devicePixelRatio();
        qInfo().noquote() << name << "frame" << before.size() << "pan" << w.size()
                          << "window ratio" << w.devicePixelRatioF();
        QCOMPARE(before.size(), after.size());
        QCOMPARE(dpr, w.devicePixelRatioF());
        const QRect px = devicePixels(area, dpr);
        const QImage a = before.copy(px);
        const QImage b = after.copy(px);
        save(a, QStringLiteral("before-gpu-%1-dpr%2").arg(name).arg(dpr));
        save(b, QStringLiteral("after-gpu-%1-dpr%2").arg(name).arg(dpr));
        const Diff d = compare(a, b);
        qInfo().noquote() << name << "dpr" << dpr << ":" << describe(d);
        QVERIFY2(d.maxChannel <= kReadbackTolerance,
                 qPrintable(name + QStringLiteral(": ") + describe(d)));
    }
#endif

private slots:
    // What the GPU pass draws at the bar's rectangle is what the flag draws
    // there over a clear ground; drawing elsewhere, the flag leaves it clear.
    void pictureIsWhatTheFlagDrawsThere_data()
    {
        QTest::addColumn<qreal>("dpr");
        QTest::addColumn<bool>("workspace");
        QTest::newRow("classic-dpr1") << qreal(1.0) << false;
        QTest::newRow("classic-dpr2") << qreal(2.0) << false;
        QTest::newRow("workspace-dpr1") << qreal(1.0) << true;
        QTest::newRow("workspace-dpr2") << qreal(2.0) << true;
    }

    void pictureIsWhatTheFlagDrawsThere()
    {
        QFETCH(qreal, dpr);
        QFETCH(bool, workspace);
        WorkspacePreview::setEnabledForTest(workspace);
        {
            QWidget host;
            host.resize(600, 400);
            auto* flag = new VfoWidget(&host);
            flag->setSliceIndex(0);
            host.show();
            flag->show();
            flag->updatePosition(300, 0);
            QVERIFY(QTest::qWaitForWindowExposed(&host));
            QApplication::processEvents();
            VfoLevelBar* bar = flag->levelBar();
            QVERIFY(bar != nullptr);
            QVERIFY(!bar->drawnElsewhere());
            const QRect barPx = devicePixels(bar->geometry(), dpr);

            for (const LevelCase& c : kLevelCases) {
                setLevel(*flag, c);
                flag->setLevelBarDrawnElsewhere(false);
                const QImage cpu = renderFlag(*flag, dpr);
                flag->setLevelBarDrawnElsewhere(true);
                const QImage clear = renderFlag(*flag, dpr);
                const QImage picture = flag->levelBarPicture(dpr);
                flag->setLevelBarDrawnElsewhere(false);
                const QString name = QStringLiteral("%1-%2")
                    .arg(QLatin1String(c.name), workspace ? QStringLiteral("workspace")
                                                          : QStringLiteral("classic"));

                QCOMPARE(picture.size(), barPx.size());
                const Diff inBar = compare(cpu.copy(barPx), picture);
                QVERIFY2(inBar.pixels == 0, qPrintable(name + QStringLiteral(" picture: ")
                                                       + describe(inBar)));
                QImage hole(barPx.size(), QImage::Format_ARGB32_Premultiplied);
                hole.fill(Qt::transparent);
                const Diff holeDiff = compare(clear.copy(barPx), hole);
                QVERIFY2(holeDiff.pixels == 0, qPrintable(name + QStringLiteral(" not clear: ")
                                                          + describe(holeDiff)));
                // The clear flag with the picture laid in is the flag.
                QImage composed = clear;
                {
                    QPainter p(&composed);
                    p.drawImage(bar->geometry().topLeft(), picture);
                }
                const Diff whole = compare(cpu, composed);
                QVERIFY2(whole.pixels == 0, qPrintable(name + QStringLiteral(" flag: ")
                                                       + describe(whole)));
                save(cpu, QStringLiteral("before-cpu-%1-dpr%2").arg(name).arg(dpr));
                save(composed, QStringLiteral("after-cpu-%1-dpr%2").arg(name).arg(dpr));
            }
        }
        WorkspacePreview::setEnabledForTest(false);
    }

    // On the GPU the window shows what the CPU bar showed, at each level,
    // after a tune and with the flag folded.
    void gpuBarLooksAsTheCpuBar()
    {
#ifndef NEREUS_GPU_SPECTRUM
        QSKIP("no GPU spectrum in this build");
#else
        NEREUS_SKIP_WITHOUT_QRHI();
        Pan pan;
        buildPan(pan);
        SpectrumWidget& w = *pan.spectrum;
        VfoWidget& flag = *pan.flag;
        QSignalSpy submitted(&w, &QRhiWidget::frameSubmitted);
        pan.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pan.window));
        w.updateVfoPositions();
        QVERIFY(feed(w, submitted, 6));
        QTRY_VERIFY(flag.levelBarDrawnElsewhere());

        for (const LevelCase& c : kLevelCases) {
            setLevel(flag, c);
            verifyAsTheCpuBar(w, flag.geometry(), QLatin1String(c.name));
            if (QTest::currentTestFailed()) {
                return;
            }
        }

        // Tuned: the bar follows the flag.
        setLevel(flag, kLevelCases[2]);
        const QPoint before = flag.pos();
        flag.setFrequency(kCentreHz + 45'000.0);
        w.updateVfoPositions();
        QVERIFY(flag.pos() != before);
        QVERIFY(flag.levelBarDrawnElsewhere());
        QVERIFY(feed(w, submitted, 2));
        verifyAsTheCpuBar(w, flag.geometry(), QStringLiteral("tuned"));
        if (QTest::currentTestFailed()) {
            return;
        }

        // Folded: the bar is hidden and nothing draws it.
        const QRect open = flag.geometry();
        flag.setCollapsed(true);
        QApplication::processEvents();
        QVERIFY(flag.levelBar()->isHidden());
        verifyAsTheCpuBar(w, open, QStringLiteral("folded"));
        flag.setCollapsed(false);
        QApplication::processEvents();
        QVERIFY(!flag.levelBar()->isHidden());
        QTRY_VERIFY(flag.levelBarDrawnElsewhere());
#endif
    }

    // Two flags over each other draw their bars themselves: the upper bar
    // has the lower flag's panel under it, and the upper flag's text would
    // lose the lower bar under it. A widget under or over a bar sends it
    // back to its flag, and moving away brings it back.
    void overlapsKeepTheBarWithItsFlag()
    {
#ifndef NEREUS_GPU_SPECTRUM
        QSKIP("no GPU spectrum in this build");
#else
        NEREUS_SKIP_WITHOUT_QRHI();
        Pan pan;
        buildPan(pan);
        SpectrumWidget& w = *pan.spectrum;
        VfoWidget& lower = *pan.flag;
        QSignalSpy submitted(&w, &QRhiWidget::frameSubmitted);
        pan.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pan.window));
        w.updateVfoPositions();
        QVERIFY(feed(w, submitted, 4));
        QTRY_VERIFY(lower.levelBarDrawnElsewhere());
        setLevel(lower, kLevelCases[3]);

        VfoWidget* upper = w.addVfoWidget(1);
        upper->setFrequency(kCentreHz - 30'000.0 + 2'000.0);
        w.updateVfoPositions();
        w.setFrontSliceIndex(1);
        w.updateVfoPositions();
        setLevel(*upper, kLevelCases[1]);
        QApplication::processEvents();
        QVERIFY(upper->geometry().intersects(lower.geometry()));
        QVERIFY(!upper->levelBarDrawnElsewhere());
        QVERIFY(!lower.levelBarDrawnElsewhere());
        QVERIFY(feed(w, submitted, 2));
        verifyAsTheCpuBar(w, lower.geometry().united(upper->geometry()),
                          QStringLiteral("two-flags"));
        if (QTest::currentTestFailed()) {
            return;
        }
        w.removeVfoWidget(1);
        QApplication::processEvents();
        QTRY_VERIFY(lower.levelBarDrawnElsewhere());

        // A label stacked under the flag, over the bar.
        auto* under = new QLabel(QStringLiteral("under"), &w);
        under->setAutoFillBackground(true);
        const QRect barInPan(lower.levelBar()->mapTo(&w, QPoint(0, 0)), lower.levelBar()->size());
        under->setGeometry(barInPan.adjusted(10, 2, -10, -2));
        under->show();
        under->lower();
        QApplication::processEvents();
        QVERIFY(!lower.levelBarDrawnElsewhere());
        verifyAsTheCpuBar(w, lower.geometry(), QStringLiteral("under-label"));
        if (QTest::currentTestFailed()) {
            return;
        }
        under->move(barInPan.x(), barInPan.bottom() + 200);
        QApplication::processEvents();
        QVERIFY(lower.levelBarDrawnElsewhere());
        // Stacked over the flag, too.
        under->move(barInPan.topLeft() + QPoint(10, 2));
        under->raise();
        QApplication::processEvents();
        QVERIFY(!lower.levelBarDrawnElsewhere());
        verifyAsTheCpuBar(w, lower.geometry(), QStringLiteral("over-label"));
        if (QTest::currentTestFailed()) {
            return;
        }
        under->hide();
        QApplication::processEvents();
        QVERIFY(lower.levelBarDrawnElsewhere());
#endif
    }

    // A level step on a GPU pan repaints no raster widget; on the CPU bar it
    // does (the check proves something).
    void levelStepRepaintsNoRasterWidget()
    {
#ifndef NEREUS_GPU_SPECTRUM
        QSKIP("no GPU spectrum in this build");
#else
        NEREUS_SKIP_WITHOUT_QRHI();
        Pan pan;
        buildPan(pan);
        SpectrumWidget& w = *pan.spectrum;
        VfoWidget& flag = *pan.flag;
        QSignalSpy submitted(&w, &QRhiWidget::frameSubmitted);
        pan.window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pan.window));
        w.updateVfoPositions();
        QVERIFY(feed(w, submitted, 4));
        QTRY_VERIFY(flag.levelBarDrawnElsewhere());
        QTest::qWait(200);

        PaintCounter counter;
        pan.window.installEventFilter(&counter);
        for (QWidget* child : pan.window.findChildren<QWidget*>()) {
            if (child != &w) {
                child->installEventFilter(&counter);
            }
        }
        const quint64 uploads = w.levelBarUploadsForTest();
        const QVector<float> bins = syntheticBins();
        constexpr int kSteps = 40;
        for (int i = 0; i < kSteps; ++i) {
            flag.setSmeter((i % 2 == 0) ? -61.0 : -104.0);
            w.updateSpectrumLinear(0, bins, 2.0, -10.0);
            NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(w, submitted, kFrameTimeoutMs));
            QTest::qWait(16);
        }
        QTest::qWait(100);
        QVERIFY2(counter.paints == 0, qPrintable(QStringLiteral("%1 raster paints: %2")
                     .arg(counter.paints).arg(counter.who.join(QStringLiteral(", ")))));
        QVERIFY2(w.levelBarUploadsForTest() >= uploads + kSteps / 2,
                 "the GPU pass drew no new level");

        // The CPU bar repaints for the same steps.
        w.setLevelBarsOnGpuForTest(false);
        QApplication::processEvents();
        QTest::qWait(100);
        counter.paints = 0;
        for (int i = 0; i < 4; ++i) {
            flag.setSmeter((i % 2 == 0) ? -61.0 : -104.0);
            QTest::qWait(30);
        }
        QTRY_VERIFY(counter.paints > 0);
        w.setLevelBarsOnGpuForTest(true);
#endif
    }
};

QTEST_MAIN(TestVfoLevelBarGpu)
#include "tst_vfo_level_bar_gpu.moc"
