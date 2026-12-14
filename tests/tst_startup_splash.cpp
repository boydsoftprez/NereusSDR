// =================================================================
// tests/tst_startup_splash.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. The launch splash never runs the event
// loop, gets out of the way of a dialog, shows at launch only, fits a small
// screen, and its bar only moves forward.
//
// Modification history (NereusSDR):
//   2026-11-30: Created for the PR 822 review fix round. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code / Opus 5.5.
//   2026-11-30: JJ's splash decisions: launch only, sized to the screen,
//               step names and a progress bar. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code / Opus 5.5.
//   2026-12-14: A 32-bit window keeps clear corners transparent.
// =================================================================
#include <QtTest>
#include <QDialog>
#include <QImage>
#include <QTimer>

#include "gui/StartupSplash.h"

using namespace NereusSDR;

class TstStartupSplash : public QObject {
    Q_OBJECT
private slots:
    // Work queued before the main window is built (a zero timer, a queued
    // call) waits for the event loop through every step of the splash.
    void stepsNeverRunQueuedWork()
    {
        bool timerRan = false;
        bool queuedRan = false;
        QTimer::singleShot(0, this, [&timerRan] { timerRan = true; });
        QMetaObject::invokeMethod(this, [&queuedRan] { queuedRan = true; },
                                  Qt::QueuedConnection);

        StartupSplash splash;
        splash.start();
        QVERIFY(splash.isVisible());
        for (int step = 0; step <= int(StartupStep::Connecting); ++step) {
            splash.setStep(StartupStep(step));
        }
        splash.finish();
        QVERIFY(!timerRan);
        QVERIFY(!queuedRan);

        QTRY_VERIFY(timerRan && queuedRan);
    }

    // Each step names itself and fills more of the bar; an earlier step
    // never takes it back, and finish fills it.
    void progressNeverDecreasesAndTheStepTextUpdates()
    {
        StartupSplash splash;
        QCOMPARE(splash.stepText(), QStringLiteral("Starting up"));
        QCOMPARE(splash.progress(), 0);

        int last = splash.progress();
        QString lastText = splash.stepText();
        for (int step = 1; step <= int(StartupStep::Connecting); ++step) {
            splash.setStep(StartupStep(step));
            QVERIFY2(splash.progress() > last, qPrintable(splash.stepText()));
            QCOMPARE(splash.progress(), step * StartupSplash::kProgressMax / (int(StartupStep::Connecting) + 1));
            QVERIFY(splash.stepText() != lastText);
            last = splash.progress();
            lastText = splash.stepText();
        }
        QCOMPARE(splash.stepText(), QStringLiteral("Connecting to the radio"));

        splash.setStep(StartupStep::BuildingPanels);
        QCOMPARE(splash.progress(), last);
        QCOMPARE(splash.stepText(), lastText);

        splash.finish();
        QCOMPARE(splash.progress(), StartupSplash::kProgressMax);
        splash.setStep(StartupStep::RestoringLayout);
        QCOMPARE(splash.progress(), StartupSplash::kProgressMax);
    }

    // A step skipped (no connection at launch) does not stop the bar.
    void skippedStepsStillMoveForward()
    {
        StartupSplash splash;
        splash.setStep(StartupStep::RestoringLayout);
        const int layout = splash.progress();
        QCOMPARE(splash.stepText(), QStringLiteral("Restoring your layout"));
        splash.setStep(StartupStep::RestoringWindow);
        QVERIFY(splash.progress() > layout);
        splash.finish();
        QCOMPARE(splash.progress(), StartupSplash::kProgressMax);
    }

    // An 800x480 Pi screen: the splash fits in 60% of it, picture included.
    void sizeFitsA800x480Screen()
    {
        const QRect pi(0, 0, 800, 480);
        const QSize size = StartupSplash::sizeFor(pi);
        QVERIFY2(size.width() <= 480 && size.height() <= 288,
                 qPrintable(QStringLiteral("%1x%2").arg(size.width()).arg(size.height())));
        QVERIFY(size.width() > 100);

        StartupSplash splash(pi, 1.0);
        QCOMPARE(splash.size(), size);
        QVERIFY(pi.contains(splash.geometry()));
    }

    // A large screen keeps the picture at its full size, still within 60%.
    void sizeOnALargeScreenStaysWithinItsShare()
    {
        const QRect desktop(0, 0, 2560, 1400);
        const QSize size = StartupSplash::sizeFor(desktop);
        QVERIFY(size.height() <= 840);
        QVERIFY(size.width() <= 1536);
        QVERIFY(size.width() >= 640);
    }

    void circularArtworkLeavesItsCornersTransparent()
    {
        StartupSplash splash(QRect(0, 0, 1920, 1080), 2.0);
#if !defined(Q_OS_WIN)
        QVERIFY(splash.testAttribute(Qt::WA_TranslucentBackground));
        QVERIFY(!splash.autoFillBackground());
        QCOMPARE(splash.palette().color(QPalette::Window), QColor(Qt::transparent));
#endif
        QImage snapshot(splash.size(), QImage::Format_ARGB32_Premultiplied);
        snapshot.fill(Qt::transparent);
        splash.render(&snapshot);
        QCOMPARE(snapshot.width(), snapshot.height());
        const int edge = snapshot.width() - 1;
        QCOMPARE(snapshot.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(snapshot.pixelColor(edge, 0).alpha(), 0);
        QCOMPARE(snapshot.pixelColor(0, edge).alpha(), 0);
        QCOMPARE(snapshot.pixelColor(edge, edge).alpha(), 0);
        QCOMPARE(snapshot.pixelColor(edge / 2, edge / 2).alpha(), 255);

        splash.setStep(StartupStep::SettingUpApplets);
        snapshot.fill(Qt::transparent);
        splash.render(&snapshot, QPoint(), QRegion(), QWidget::IgnoreMask);
        QVERIFY(snapshot.pixelColor(edge / 2, 7).green() > 200);
        QVERIFY(snapshot.pixelColor(7, edge / 2).green() < 150);
    }

    // Copying the splash into a 32-bit window must not turn a clear corner
    // into opaque black. A shallower window has no alpha channel.
    void windowPixelsKeepClearCornersTransparent()
    {
        QImage rendered(8, 8, QImage::Format_ARGB32_Premultiplied);
        rendered.fill(Qt::transparent);
        rendered.setPixelColor(3, 3, QColor("#7ef6ff"));

        const QImage deep = StartupSplash::pixelsForWindowDepth(rendered, 32);
        QCOMPARE(deep.format(), QImage::Format_ARGB32_Premultiplied);
        QCOMPARE(deep.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(deep.pixelColor(3, 3).alpha(), 255);
        QCOMPARE(deep.pixelColor(3, 3).red(), rendered.pixelColor(3, 3).red());

        const QImage shallow = StartupSplash::pixelsForWindowDepth(rendered, 24);
        QCOMPARE(shallow.format(), QImage::Format_RGB32);
        QCOMPARE(shallow.pixelColor(3, 3).red(), rendered.pixelColor(3, 3).red());
    }

    // The splash belongs to launch: a later window (a Core switch) is told
    // no.
    void secondWindowGetsNoSplash()
    {
        QVERIFY(StartupSplash::claimLaunch());
        QVERIFY(!StartupSplash::claimLaunch());
        QVERIFY(!StartupSplash::claimLaunch());
    }

    // A dialog opened while the splash is up is never under it.
    void dialogHidesTheSplash()
    {
        StartupSplash splash;
        splash.start();
        QVERIFY(splash.isVisible());
        QDialog dialog;
        dialog.setModal(true);
        dialog.show();
        QVERIFY(!splash.isVisible());
    }

    // A plain window leaves it up; only dialogs take it down.
    void otherWindowsLeaveTheSplashUp()
    {
        StartupSplash splash;
        splash.start();
        QWidget window;
        window.show();
        QVERIFY(splash.isVisible());
    }
};

QTEST_MAIN(TstStartupSplash)
#include "tst_startup_splash.moc"
