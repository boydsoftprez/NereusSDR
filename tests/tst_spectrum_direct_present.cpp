// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2027-01-01 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//
// The spectrum shown by itself on Windows (SpectrumDirectPresent.h): it draws
// without painting its neighbors, keeps the controls that lie over it, and
// goes on after a resize, a move to another window and a hide. The governor
// that spaces out the window's own refreshes is checked on every platform.
#include "NativeWindowFrames.h"
#include "gui/PanadapterApplet.h"
#include "gui/PanadapterStack.h"
#include "gui/SpectrumDirectPresent.h"
#include "gui/SpectrumWidget.h"

#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QScreen>
#include <QtTest>

using namespace NereusSDR;

namespace {

class CountingWidget : public QWidget {
public:
    using QWidget::QWidget;
    int paints{0};

protected:
    void paintEvent(QPaintEvent*) override { ++paints; }
};

// Until the widget's pending paints are done, so a count starts from rest.
void settle()
{
    QTest::qWait(250);
}

} // namespace

class TstSpectrumDirectPresent : public QObject {
    Q_OBJECT
private slots:
    void gapFollowsTheRefreshAndIsBounded()
    {
        QCOMPARE(WindowRefreshGovernor::gapAfterMs(0), qint64(0));
        QCOMPARE(WindowRefreshGovernor::gapAfterMs(12), qint64(12));
        QCOMPARE(WindowRefreshGovernor::gapAfterMs(900), WindowRefreshGovernor::kMaxGapMs);
    }

    void aRefreshInTheGapWaitsAndIsNotLost()
    {
        CountingWidget top;
        top.resize(200, 120);
        top.show();
        QVERIFY(QTest::qWaitForWindowExposed(&top));
        settle();
        WindowRefreshGovernor* governor = WindowRefreshGovernor::forWindow(&top);
        QCOMPARE(WindowRefreshGovernor::forWindow(&top), governor);

        QElapsedTimer sinceGap;
        sinceGap.start();
        governor->noteSpectrumPresented();
        governor->startGapForTest(400);
        const int before = top.paints;
        top.update();
        QTest::qWait(60);
        // Only a wait that ended inside the gap says anything.
        if (sinceGap.elapsed() < 350) {
            QCOMPARE(top.paints, before);
        }
        QTRY_COMPARE_WITH_TIMEOUT(top.paints, before + 1, 2000);
    }

    // The plugin cover: repaint(), and then the thread is held.
    void refreshNowPaintsInsideTheGap()
    {
        CountingWidget top;
        top.resize(200, 120);
        top.show();
        QVERIFY(QTest::qWaitForWindowExposed(&top));
        settle();
        WindowRefreshGovernor* governor = WindowRefreshGovernor::forWindow(&top);
        governor->noteSpectrumPresented();
        governor->startGapForTest(60'000);
        const int before = top.paints;
        top.repaint();
        WindowRefreshGovernor::refreshNow(&top);
        QCOMPARE(top.paints, before + 1);
    }

    void withoutTheSpectrumNothingWaits()
    {
        CountingWidget top;
        top.resize(200, 120);
        top.show();
        QVERIFY(QTest::qWaitForWindowExposed(&top));
        settle();
        WindowRefreshGovernor::forWindow(&top)->startGapForTest(60'000);
        const int before = top.paints;
        top.update();
        QTRY_VERIFY_WITH_TIMEOUT(top.paints > before, 2000);
    }

#if defined(Q_OS_WIN) && defined(NEREUS_GPU_SPECTRUM)
    void spectrumDrawsAloneAndSurvivesItsWindow()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
        QTest::failOnWarning(QRegularExpression(QStringLiteral("QRhi|swapchain|Failed to")));
        // The comparison switch: the same moves with the window's refresh.
        const bool alone = qEnvironmentVariableIntValue("NEREUS_SPECTRUM_WINDOW_REFRESH") == 0;
        QWidget first;
        auto* row = new QHBoxLayout(&first);
        auto* spectrum = new SpectrumWidget(&first);
        spectrum->setWaterfallTickerPausedForTest(true);
        auto* neighbor = new CountingWidget(&first);
        row->addWidget(spectrum, 3);
        row->addWidget(neighbor, 1);
        // Stands for the flag: an ordinary control on top of the spectrum.
        auto* flag = new QLabel(spectrum);
        flag->setAutoFillBackground(true);
        QPalette red;
        red.setColor(QPalette::Window, QColor(230, 20, 20));
        flag->setPalette(red);
        flag->setGeometry(40, 40, 60, 40);
        first.resize(800, 480);
        first.show();
        QVERIFY(QTest::qWaitForWindowExposed(&first));
        QSignalSpy frames(spectrum, &QRhiWidget::frameSubmitted);
        NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(*spectrum, frames, 5000));
        settle();

        const auto presentsAlone = [&](const char* when) {
            qInfo() << "stage:" << when;
            if (!alone) {
                QVERIFY2(!presentSpectrumDirectly(spectrum), when);
                NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(*spectrum, frames, 5000));
                return;
            }
            const int paintsBefore = neighbor->paints;
            const qsizetype framesBefore = frames.count();
            for (int i = 0; i < 5; ++i) {
                QVERIFY2(presentSpectrumDirectly(spectrum), when);
            }
            QCOMPARE(neighbor->paints, paintsBefore);
            QCOMPARE(frames.count(), framesBefore + 5);
        };
        const auto flagIsOnScreen = [&] {
            const QPoint middle = flag->mapToGlobal(flag->rect().center());
            const QImage shot = flag->screen()->grabWindow(
                0, middle.x(), middle.y(), 1, 1).toImage();
            const QColor seen = shot.isNull() ? QColor() : shot.pixelColor(0, 0);
            return seen.red() > 180 && seen.green() < 80 && seen.blue() < 80;
        };
        presentsAlone("at rest");
        if (QTest::currentTestFailed()) { return; }
        QTRY_VERIFY_WITH_TIMEOUT(flagIsOnScreen(), 3000);

        // A control changed over the spectrum reaches the screen, and stays
        // there when the spectrum next shows itself.
        // Moved, it goes with the window's refresh, which does not wait.
        if (alone) {
            WindowRefreshGovernor* governor = WindowRefreshGovernor::forWindow(&first);
            governor->noteSpectrumPresented();
            governor->startGapForTest(60'000);
        }
        const qsizetype framesBeforeMove = frames.count();
        flag->move(120, 90);
        if (alone) {
            QVERIFY(presentSpectrumDirectly(spectrum));
            QCOMPARE(frames.count(), framesBeforeMove);
        }
        QTRY_VERIFY_WITH_TIMEOUT(frames.count() > framesBeforeMove, 2000);
        settle();
        presentsAlone("after the flag moved");
        if (QTest::currentTestFailed()) { return; }
        QTRY_VERIFY_WITH_TIMEOUT(flagIsOnScreen(), 3000);

        first.resize(1000, 600);
        settle();
        presentsAlone("after a resize");
        if (QTest::currentTestFailed()) { return; }

        spectrum->hide();
        QVERIFY(!presentSpectrumDirectly(spectrum));
        spectrum->show();
        settle();
        presentsAlone("shown again");
    }

    // Out to a window of its own and back, twice, by the app's own path: the
    // stack releases the spectrum from its window before it moves.
    void aPanadapterFloatsAndDocks()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
        QTest::failOnWarning(QRegularExpression(QStringLiteral("QRhi|swapchain|Failed to")));
        const bool alone = qEnvironmentVariableIntValue("NEREUS_SPECTRUM_WINDOW_REFRESH") == 0;
        QWidget window;
        auto* row = new QHBoxLayout(&window);
        auto* stack = new PanadapterStack(&window);
        row->addWidget(stack);
        PanadapterApplet* moved = stack->addPanadapter(QStringLiteral("pan-0"));
        PanadapterApplet* stays = stack->addPanadapter(QStringLiteral("pan-1"));
        QVERIFY(moved && stays);
        window.resize(900, 600);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        const auto bothDraw = [&](const char* when) {
            qInfo() << "stage:" << when;
            for (SpectrumWidget* spectrum : {moved->spectrumWidget(), stays->spectrumWidget()}) {
                spectrum->setWaterfallTickerPausedForTest(true);
                QSignalSpy frames(spectrum, &QRhiWidget::frameSubmitted);
                NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(*spectrum, frames, 5000));
                settle();
                // A pending refresh of the window draws it instead; then again.
                const qsizetype before = frames.count();
                QTRY_VERIFY_WITH_TIMEOUT(
                    presentSpectrumDirectly(spectrum) == alone
                        && (!alone || frames.count() > before), 3000);
            }
        };
        bothDraw("docked");
        for (int i = 0; i < 2 && !QTest::currentTestFailed(); ++i) {
            stack->floatPanadapter(QStringLiteral("pan-0"));
            QVERIFY(stack->floatingWindowForTest(QStringLiteral("pan-0")));
            bothDraw("floated");
            if (QTest::currentTestFailed()) { return; }
            stack->dockPanadapter(QStringLiteral("pan-0"));
            bothDraw("docked again");
        }
    }
#endif
};

QTEST_MAIN(TstSpectrumDirectPresent)
#include "tst_spectrum_direct_present.moc"
