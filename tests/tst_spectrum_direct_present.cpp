// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2027-01-01 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//
// The spectrum shown by itself on Windows (SpectrumDirectPresent.h): it draws
// without painting its neighbors, keeps the controls that lie over it, and
// goes on after a resize, a move to another window and a hide. The governor
// that spaces out the window's own refreshes is checked on every platform.
#include "NativeWindowFrames.h"
#include "core/AppSettings.h"
#include "gui/MainWindow.h"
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
            // A refresh still owed to the window draws the spectrum first.
            const qsizetype owed = frames.count();
            QTRY_VERIFY_WITH_TIMEOUT(
                presentSpectrumDirectly(spectrum) && frames.count() > owed, 3000);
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

    // Out to a window of its own and back, twice, in the app's main window.
    void aPanadapterFloatsAndDocks()
    {
        NEREUS_SKIP_WITHOUT_QRHI();
        const bool alone = qEnvironmentVariableIntValue("NEREUS_SPECTRUM_WINDOW_REFRESH") == 0;
        AppSettings::instance().clear();
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        window.resize(980, 660);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack && !stack->allApplets().isEmpty());
        PanadapterApplet* moved = stack->allApplets().constFirst();
        const QString id = moved->panId();

        // Says whether the spectrum reaches the screen, and by which way.
        const auto draws = [&](const char* when) {
            SpectrumWidget* spectrum = moved->spectrumWidget();
            QSignalSpy frames(spectrum, &QRhiWidget::frameSubmitted);
            const bool any = NativeWindowFrames::requestFrame(*spectrum, frames, 5000)
                == NativeWindowFrames::FrameWait::Submitted;
            settle();
            bool byItself = false;
            for (int i = 0; i < 100 && any && !byItself; ++i) {
                const qsizetype before = frames.count();
                byItself = presentSpectrumDirectly(spectrum) && frames.count() > before;
                QTest::qWait(10);
            }
            qInfo() << "stage:" << when << "draws" << any << "by itself" << byItself;
            return any && byItself == alone;
        };
        QVERIFY(draws("docked"));
        // Floated, the spectrum stays blank on Windows (Qt 6.8.3: the new
        // window gets no QRhi), with the window's refresh as well, so that
        // stage is logged and not required. Docked again, it has to draw.
        for (int i = 0; i < 2; ++i) {
            stack->floatPanadapter(id);
            QVERIFY(stack->floatingWindowForTest(id));
            draws("floated");
            stack->dockPanadapter(id);
            QVERIFY(draws("docked again"));
        }
    }
#endif
};

QTEST_MAIN(TstSpectrumDirectPresent)
#include "tst_spectrum_direct_present.moc"
