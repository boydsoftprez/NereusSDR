// =================================================================
// tests/tst_plugin_loading_overlay.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test.
//
// The window's loading overlay: hidden until a plugin load starts, then
// over the whole window saying "Loading FX plugin…", following the
// window's size, and gone when the load finishes. Plain words only
// (design 4.9).
//
// Modification history (NereusSDR):
//   2026-12-21 - Created. Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================
#include <QtTest/QtTest>

#include <QWidget>

#include "gui/plugins/PluginLoadingOverlay.h"

using namespace NereusSDR;

class TestPluginLoadingOverlay : public QObject {
    Q_OBJECT

private slots:
    void coversTheWindowWhileLoading()
    {
        QWidget window;
        window.resize(400, 300);
        auto* child = new QWidget(&window);   // stands in for the window's contents
        child->setGeometry(0, 0, 400, 300);
        auto* overlay = new PluginLoadingOverlay(&window);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(!overlay->isVisible());

        overlay->showLoading();
        QVERIFY(overlay->isVisible());
        QCOMPARE(overlay->geometry(), window.rect());
        QCOMPARE(overlay->message(), QStringLiteral("Loading FX plugin\u2026"));
        QVERIFY(!overlay->message().contains(QStringLiteral("VST")));
        // Above the window's contents: last in the stacking order. (childAt
        // skips it: clicks pass through, as nothing can answer them anyway.)
        QCOMPARE(window.children().last(), static_cast<QObject*>(overlay));

        window.resize(500, 350);
        QTRY_COMPARE(overlay->geometry(), window.rect());

        overlay->hideLoading();
        QVERIFY(!overlay->isVisible());
    }
};

QTEST_MAIN(TestPluginLoadingOverlay)
#include "tst_plugin_loading_overlay.moc"
