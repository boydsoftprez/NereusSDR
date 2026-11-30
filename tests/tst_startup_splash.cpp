// =================================================================
// tests/tst_startup_splash.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. The launch splash never runs the event
// loop, and gets out of the way of a dialog.
//
// Modification history (NereusSDR):
//   2026-11-30: Created for the PR 822 review fix round. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code / Opus 5.5.
// =================================================================
#include <QtTest>
#include <QDialog>
#include <QElapsedTimer>
#include <QLabel>
#include <QTimer>

#include "gui/StartupSplash.h"

using namespace NereusSDR;

namespace {

QString loadingText(const StartupSplash& splash)
{
    for (const QLabel* label : splash.findChildren<QLabel*>()) {
        if (label->text().startsWith(QStringLiteral("Loading"))) {
            return label->text();
        }
    }
    return {};
}

} // namespace

class TstStartupSplash : public QObject {
    Q_OBJECT
private slots:
    // Work queued before the main window is built (a zero timer, a queued
    // call) waits for the event loop however long the splash animates.
    void pulseNeverRunsQueuedWork()
    {
        bool timerRan = false;
        bool queuedRan = false;
        QTimer::singleShot(0, this, [&timerRan] { timerRan = true; });
        QMetaObject::invokeMethod(this, [&queuedRan] { queuedRan = true; },
                                  Qt::QueuedConnection);

        StartupSplash splash;
        splash.start();
        QVERIFY(splash.isVisible());
        QCOMPARE(loadingText(splash), QStringLiteral("Loading"));
        QSet<QString> frames;
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 1000) {
            splash.pulse();
            frames.insert(loadingText(splash));
        }
        QVERIFY2(frames.size() >= 2, "the Loading line never advanced");
        QVERIFY(!timerRan);
        QVERIFY(!queuedRan);

        QTRY_VERIFY(timerRan && queuedRan);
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

    // A menu or tooltip window leaves it up; only dialogs take it down.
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
