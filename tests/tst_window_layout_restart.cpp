// =================================================================
// tests/tst_window_layout_restart.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test infrastructure.
//
// What the main window brings back after a restart: a real MainWindow is
// built, changed the way an operator changes it, destroyed, and built again
// on the same settings.
//
// Modification history (NereusSDR):
//   2026-11-05 - Created for the persistence audit. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-11-25 - Run as three ctest entries (TestFunctionGroups), past the
//                 120 s limit as one on a loaded Linux runner. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================
#include "TestFunctionGroups.h"

#include <QtTest/QtTest>

#include <QApplication>
#include <QLabel>
#include <QSignalSpy>
#include <QSlider>
#include <QSplitter>
#include <QStandardPaths>

#include "core/AppSettings.h"
#include "core/settings/PanDisplayKeys.h"
#include "fakes/MainWindowTestSettings.h"
#include "gui/MainWindow.h"
#include "gui/PanFloatingWindow.h"
#include "gui/PanadapterStack.h"
#include "gui/SpectrumWidget.h"
#include "gui/SpotHubDialog.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/EdgeDockStrip.h"
#include "gui/styles/WorkspacePreview.h"

using namespace NereusSDR;

namespace {

constexpr auto kPanelHiddenKey = "ContainerPanelHidden";

void settle()
{
    QTest::qWait(20);
}

void place(MainWindow& window)
{
    window.resize(1280, 800);
    window.show();
    settle();
}

QLabel* panelToggle(MainWindow& window)
{
    for (QLabel* label : window.findChildren<QLabel*>()) {
        if (label->property("isPanelToggle").toBool()) {
            return label;
        }
    }
    return nullptr;
}

bool panelHidden(MainWindow& window)
{
    if (auto* area = window.findChild<EdgeDockArea*>()) {
        return area->userCollapsed(DockEdge::Right) && !area->strip(DockEdge::Right)->isVisible();
    }
    auto* splitter = qobject_cast<QSplitter*>(window.centralWidget());
    return splitter && splitter->count() >= 2 && splitter->widget(1)->isHidden();
}

QSlider* zoomBar(MainWindow& window)
{
    for (QSlider* slider : window.findChildren<QSlider*>()) {
        if (slider->toolTip().startsWith(QStringLiteral("Zoom: drag"))) {
            return slider;
        }
    }
    return nullptr;
}

} // namespace

class TstWindowLayoutRestart : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        AppSettings::setProfileOverride(
            QStringLiteral("window-layout-restart-%1").arg(QCoreApplication::applicationPid()));
    }

    void init()
    {
        AppSettings::instance().clear();
        Test::markAudioFirstRunDone();
        WorkspacePreview::setEnabledForTest(false);
    }

    void cleanupTestCase()
    {
        WorkspacePreview::setEnabledForTest(false);
        AppSettings::instance().clear();
    }

    // Hiding the panel with the bottom bar's menu icon survives a restart, in
    // both looks, and showing it again survives too. In the classic look the
    // panel comes back at the width it was hidden at.
    void panelHideComesBackAfterARestart_data()
    {
        QTest::addColumn<bool>("workspaceLook");
        QTest::newRow("workspace look") << true;
        QTest::newRow("classic look") << false;
    }

    void panelHideComesBackAfterARestart()
    {
        QFETCH(bool, workspaceLook);
        WorkspacePreview::setEnabledForTest(workspaceLook);
        auto& s = AppSettings::instance();
        const QString key = QString::fromLatin1(kPanelHiddenKey);

        int rightWidth = 0;
        {
            MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
            place(window);
            QVERIFY(!panelHidden(window));
            if (!workspaceLook) {
                auto* splitter = qobject_cast<QSplitter*>(window.centralWidget());
                QVERIFY(splitter);
                splitter->setSizes({900, 300});
                rightWidth = splitter->sizes().at(1);
                QVERIFY(rightWidth > 0);
            }
            QLabel* toggle = panelToggle(window);
            QVERIFY(toggle);
            QTest::mouseClick(toggle, Qt::LeftButton);
            QVERIFY(panelHidden(window));
            QCOMPARE(s.value(key).toString(), QStringLiteral("True"));
        }
        {
            MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
            place(window);
            QVERIFY2(panelHidden(window), "the hidden panel came back after a restart");
            QTest::mouseClick(panelToggle(window), Qt::LeftButton);
            QVERIFY(!panelHidden(window));
            QCOMPARE(s.value(key).toString(), QStringLiteral("False"));
            if (!workspaceLook) {
                auto* splitter = qobject_cast<QSplitter*>(window.centralWidget());
                QVERIFY(qAbs(splitter->sizes().at(1) - rightWidth) <= 2);
            }
        }
        {
            MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
            place(window);
            QVERIFY(!panelHidden(window));
        }
    }

    // The window floats a pan again by itself when it opens. Docked again
    // before the window goes: the offscreen platform's backing store crashes
    // tearing down a main window with a visible floating child
    // (QOffscreenBackingStore::clearHash), which is the test platform, not this.
    // Bench report 2026-12-05: the Blank Canvas background colour did not
    // come back when NereusSDR was reopened. The main pan area switch is
    // checked beside it: both are workspace settings applied at startup.
    void canvasColourAndPanAreaComeBackAfterARestart()
    {
        WorkspacePreview::setEnabledForTest(true);
        {
            MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
            place(window);
            auto* manager = window.findChild<ContainerManager*>();
            QVERIFY(manager);
            manager->setCanvasColor(QColor(QStringLiteral("#1f1f1f")));
            manager->setPanAreaShown(false);
            settle();
            window.close();
            settle();
        }
        {
            MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
            place(window);
            auto* manager = window.findChild<ContainerManager*>();
            auto* column = window.findChild<QWidget*>(QStringLiteral("panColumn"));
            auto* stack = window.findChild<PanadapterStack*>();
            QVERIFY(manager && column && stack);
            QCOMPARE(manager->canvasColor(), QColor(QStringLiteral("#1f1f1f")));
            // What the canvas draws, in its middle (empty: the pans are off).
            QCOMPARE(column->grab().toImage().pixelColor(column->width() / 2, column->height() / 2),
                     QColor(QStringLiteral("#1f1f1f")));
            QVERIFY2(!stack->isVisible(), "the main pan area came back after a restart");
        }
    }

    void aPanLeftFloatingFloatsAgainWhenTheWindowOpens()
    {
        auto& s = AppSettings::instance();
        s.setValue(QStringLiteral("PanLayoutId"), QStringLiteral("2v"));
        s.setValue(QStringLiteral("FloatingPan_pan-1_Floating"), QStringLiteral("True"));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        place(window);
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack);
        QVERIFY(stack->isFloating(QStringLiteral("pan-1")));
        QVERIFY(!stack->isFloating(QStringLiteral("pan-0")));
        QVERIFY(stack->floatingWindowForTest(QStringLiteral("pan-1"))->isVisible());
        stack->dockPanadapter(QStringLiteral("pan-1"));
        settle();
        QCOMPARE(s.value(QStringLiteral("FloatingPan_pan-1_Floating")).toString(),
                 QStringLiteral("False"));
    }

    // The slider under the pans shows the active pan's span, and following
    // the pan never changes a span.
    void zoomSliderFollowsTheActivePan()
    {
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        place(window);
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack);
        stack->applyLayout(QStringLiteral("2v"), MainWindow::panIdsForLayout(QStringLiteral("2v")));
        settle();
        SpectrumWidget* first = stack->spectrum(QStringLiteral("pan-0"));
        SpectrumWidget* second = stack->spectrum(QStringLiteral("pan-1"));
        QVERIFY(first);
        QVERIFY(second);
        QSlider* bar = zoomBar(window);
        QVERIFY(bar);
        QCOMPARE(stack->activePanId(), QStringLiteral("pan-0"));

        QSignalSpy firstAsked(first, &SpectrumWidget::bandwidthChangeRequested);
        QSignalSpy secondAsked(second, &SpectrumWidget::bandwidthChangeRequested);

        first->setFrequencyRange(14'100'000.0, 48'000.0);
        QCOMPARE(bar->value(), 48);
        // A pan that is not the active one moves nothing.
        second->setFrequencyRange(7'100'000.0, 96'000.0);
        QCOMPARE(bar->value(), 48);

        stack->setActivePan(QStringLiteral("pan-1"));
        QCOMPARE(bar->value(), 96);
        QCOMPARE(first->bandwidth(), 48'000.0);
        QCOMPARE(second->bandwidth(), 96'000.0);

        // Wider than the slider's range: the thumb sits at the end and the
        // span stays what it is.
        second->setFrequencyRange(7'100'000.0, 2'000'000.0);
        QCOMPARE(bar->value(), 768);
        QCOMPARE(second->bandwidth(), 2'000'000.0);

        stack->setActivePan(QStringLiteral("pan-0"));
        QCOMPARE(bar->value(), 48);
        QCOMPARE(first->bandwidth(), 48'000.0);
        QCOMPARE(second->bandwidth(), 2'000'000.0);
        QVERIFY(firstAsked.isEmpty());
        QVERIFY(secondAsked.isEmpty());

        // The slider still sets the active pan's span.
        bar->setValue(100);
        QCOMPARE(first->bandwidth(), 100'000.0);
        QCOMPARE(second->bandwidth(), 2'000'000.0);
        QCOMPARE(firstAsked.size(), 1);
    }

    // The wheel and the scale drag both end in setFrequencyRange; a transmit
    // view swap writes the span directly and must be followed as well.
    void zoomSliderFollowsATransmitViewSwap()
    {
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        place(window);
        auto* stack = window.findChild<PanadapterStack*>();
        SpectrumWidget* pan = stack->spectrum(QStringLiteral("pan-0"));
        QSlider* bar = zoomBar(window);
        QVERIFY(bar);
        pan->setFrequencyRange(14'100'000.0, 48'000.0);
        QCOMPARE(bar->value(), 48);
        pan->setFrequencyRange(14'100'000.0, 200'000.0);
        pan->setMoxOverlay(true);
        pan->setFrequencyRange(14'100'000.0, 24'000.0);
        QCOMPARE(bar->value(), 24);
        pan->setMoxOverlay(false);
        QCOMPARE(pan->bandwidth(), 200'000.0);
        QCOMPARE(bar->value(), 200);
    }

    // A restart: the saved span and the slider agree before anything is touched.
    void zoomSliderShowsTheSavedSpanAfterARestart()
    {
        {
            MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
            place(window);
            auto* stack = window.findChild<PanadapterStack*>();
            stack->spectrum(QStringLiteral("pan-0"))->setFrequencyRange(14'100'000.0, 48'000.0);
            stack->spectrum(QStringLiteral("pan-0"))->saveSettings();
        }
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        place(window);
        auto* stack = window.findChild<PanadapterStack*>();
        QCOMPARE(stack->spectrum(QStringLiteral("pan-0"))->bandwidth(), 48'000.0);
        QCOMPARE(zoomBar(window)->value(), 48);
        QCOMPARE(stack->spectrum(QStringLiteral("pan-0"))->bandwidth(), 48'000.0);
    }

    // Saved spot settings reach every pan at startup, not only the active one.
    void savedSpotSettingsReachEveryPanAtStartup()
    {
        auto& s = AppSettings::instance();
        s.setValue(QStringLiteral("PanLayoutId"), QStringLiteral("2v"));
        s.setValue(QStringLiteral("IsSpotsEnabled"), QStringLiteral("False"));
        s.setValue(QStringLiteral("SpotFontSize"), QStringLiteral("22"));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        place(window);
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack);
        for (const QString& id : {QStringLiteral("pan-0"), QStringLiteral("pan-1")}) {
            SpectrumWidget* pan = stack->spectrum(id);
            QVERIFY(pan);
            QVERIFY2(!pan->showSpots(), qPrintable(id));
            QCOMPARE(pan->spotFontSizeForTest(), 22);
        }
    }

    // A pan made later loads them too.
    void aNewPanLoadsTheSavedSpotSettings()
    {
        auto& s = AppSettings::instance();
        s.setValue(QStringLiteral("IsSpotsEnabled"), QStringLiteral("False"));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        place(window);
        auto* stack = window.findChild<PanadapterStack*>();
        stack->applyLayout(QStringLiteral("2v"), MainWindow::panIdsForLayout(QStringLiteral("2v")));
        settle();
        SpectrumWidget* added = stack->spectrum(QStringLiteral("pan-1"));
        QVERIFY(added);
        QVERIFY(!added->showSpots());
    }

    // A change in the Spot Hub reaches every pan, as its Spots switch does.
    void aSpotHubChangeReachesEveryPan()
    {
        auto& s = AppSettings::instance();
        s.setValue(QStringLiteral("PanLayoutId"), QStringLiteral("2v"));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        place(window);
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(QMetaObject::invokeMethod(&window, "openSpotHub"));
        auto* hub = window.findChild<SpotHubDialog*>();
        QVERIFY(hub);
        s.setValue(QStringLiteral("SpotFontSize"), QStringLiteral("19"));
        emit hub->settingsChanged();
        QCOMPARE(stack->spectrum(QStringLiteral("pan-0"))->spotFontSizeForTest(), 19);
        QCOMPARE(stack->spectrum(QStringLiteral("pan-1"))->spotFontSizeForTest(), 19);
        hub->close();
    }

    // A quit that never ran closeEvent still hands the layout, the floating
    // place and the pending display save to AppSettings.
    void aboutToQuitSavesWhatCloseEventSaves()
    {
        auto& s = AppSettings::instance();
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        place(window);
        auto* stack = window.findChild<PanadapterStack*>();
        stack->applyLayout(QStringLiteral("2v"), MainWindow::panIdsForLayout(QStringLiteral("2v")));
        settle();
        stack->spectrum(QStringLiteral("pan-0"))->setFrequencyRange(14'100'000.0, 48'000.0);
        stack->floatPanadapter(QStringLiteral("pan-1"));
        settle();

        const QString geometryKey = QStringLiteral("FloatingPan_pan-1_Geometry");
        s.remove(geometryKey);
        s.remove(QStringLiteral("PanLayoutId"));
        s.remove(QStringLiteral("PanSplitter0Sizes"));
        const QString spanKey = PanDisplayKeys::panKey(u"DisplayBandwidth", 0);
        s.setValue(spanKey, QStringLiteral("1"));

        QVERIFY(QMetaObject::invokeMethod(qApp, "aboutToQuit"));

        QCOMPARE(s.value(QStringLiteral("PanLayoutId")).toString(), QStringLiteral("2v"));
        QVERIFY(!s.value(QStringLiteral("PanSplitter0Sizes")).toString().isEmpty());
        QVERIFY(!s.value(geometryKey).toString().isEmpty());
        QCOMPARE(s.value(spanKey).toString().toDouble(), 48'000.0);
        stack->dockPanadapter(QStringLiteral("pan-1"));
        settle();
    }

    // After closeEvent the window is hidden and the radio is gone; what
    // closeEvent saved stands.
    void aboutToQuitAfterCloseEventLeavesItsSavesAlone()
    {
        auto& s = AppSettings::instance();
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        place(window);
        window.close();
        QCOMPARE(s.value(QStringLiteral("PanLayoutId")).toString(), QStringLiteral("1"));

        s.setValue(QStringLiteral("PanLayoutId"), QStringLiteral("marker"));
        const QString spanKey = PanDisplayKeys::panKey(u"DisplayBandwidth", 0);
        s.setValue(spanKey, QStringLiteral("1"));
        QVERIFY(QMetaObject::invokeMethod(qApp, "aboutToQuit"));
        QCOMPARE(s.value(QStringLiteral("PanLayoutId")).toString(), QStringLiteral("marker"));
        QCOMPARE(s.value(spanKey).toString(), QStringLiteral("1"));
    }
};

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    TstWindowLayoutRestart test;
    QTEST_SET_MAIN_SOURCE_PATH
    // Sixteen whole MainWindows in all: 82 to 100 s by itself on GitHub's
    // Linux runner and past ctest's 120 s there once, every case that
    // finished passing. Two groups run as their own ctest entries,
    // tst_window_layout_restart_panel (six windows) and _zoom (four)
    // (tests/CMakeLists.txt); the rest (six) as tst_window_layout_restart.
    // The limit is not raised.
    const std::optional<QStringList> arguments = NereusSDR::TestFunctionGroups::arguments(
        test.metaObject(), app.arguments(), "NEREUS_WINDOW_LAYOUT_RESTART_GROUP",
        {{QStringLiteral("panel"), {QStringLiteral("panelHideComesBackAfterARestart")}},
         {QStringLiteral("zoom"),
          {QStringLiteral("zoomSliderFollowsTheActivePan"),
           QStringLiteral("zoomSliderFollowsATransmitViewSwap"),
           QStringLiteral("zoomSliderShowsTheSavedSpanAfterARestart")}}});
    return arguments ? QTest::qExec(&test, *arguments) : 1;
}
#include "tst_window_layout_restart.moc"
