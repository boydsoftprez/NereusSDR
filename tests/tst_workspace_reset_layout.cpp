// =================================================================
// tests/tst_workspace_reset_layout.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original test. No Thetis port; no attribution-registry row.
// Containers > Reset Default Layout with the workspace look on, on the real
// MainWindow, offscreen.
// =================================================================

#include <QtTest/QtTest>
#include <QAction>
#include <QLoggingCategory>
#include <QMenu>
#include <QMenuBar>
#include <QSlider>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>

#include "core/AppSettings.h"
#include "core/RadioDiscovery.h"
#include "TestFunctionGroups.h"
#include "fakes/RemoteWindowHarness.h"
#include "gui/MainWindow.h"
#include "gui/containers/WidgetZoom.h"
#include "gui/containers/ContainerContentHost.h"
#include <QMouseEvent>
#include <QScrollArea>
#include <QPushButton>
#include <QFontInfo>
#include "gui/PanadapterStack.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/containers/ContainerWorkspaceStore.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/RadioModel.h"

using namespace NereusSDR;
using NereusSDR::Test::RemoteWindowHarness;

namespace {

void settle()
{
    for (int pass = 0; pass < 8; ++pass) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QCoreApplication::processEvents(QEventLoop::AllEvents);
    }
}

const QString kSMeter = QStringLiteral("applet:s_meter");

// "type" per shown entry, "type(hidden)" per hidden one, in document order.
QStringList entriesOf(const ContainerDocument& c)
{
    QStringList out;
    for (const auto& e : c.contents) {
        out.append(e.typeId + (e.visible ? QString() : QStringLiteral("(hidden)")));
    }
    return out;
}

struct LookWindow {
    std::unique_ptr<MainWindow> window;
    ContainerManager* manager{nullptr};

    explicit LookWindow(bool preview)
    {
        WorkspacePreview::setEnabledForTest(preview);
        auto& app = *qobject_cast<QApplication*>(QCoreApplication::instance());
        applyDarkPalette(app);
        applyAppBaselineQss(app);
        if (preview) {
            applyWorkspacePalette(app);
        }
        window = std::make_unique<MainWindow>(RemoteStationOptions{}, nullptr,
                                              MainWindow::ConnectionStartup::Deferred);
        window->radioModel()->setBoardForTest(HPSDRHW::Saturn);
        window->resize(1512, 869);
        window->show();
        settle();
        manager = window->findChild<ContainerManager*>();
    }

    WorkspaceDocument document() const { return manager->workspaceStore()->snapshot(); }

    ContainerDocument main() const
    {
        const WorkspaceDocument d = document();
        for (const auto& c : d.containers) {
            if (c.id == d.mainContainerId) {
                return c;
            }
        }
        return {};
    }

    bool edit(const std::function<void(WorkspaceDocument&, ContainerDocument&)>& change)
    {
        WorkspaceDocument d = document();
        for (auto& c : d.containers) {
            if (c.id == d.mainContainerId) {
                change(d, c);
                break;
            }
        }
        const bool saved = manager->commitWorkspace(d, d.revision).status == CommitStatus::Saved;
        settle();
        return saved;
    }

    // Containers > Reset Default Layout, as the menu runs it.
    bool reset()
    {
        for (QAction* action : window->findChildren<QAction*>()) {
            if (action->text() == QStringLiteral("&Reset Default Layout")) {
                action->trigger();
                settle();
                return true;
            }
        }
        return false;
    }

    QWidget* sMeter() const { return manager->contentRegistry()->singletonView(kSMeter); }

    // The S-Meter's check boxes: Containers > Applets and the panel's own menu.
    QList<QAction*> sMeterCheckBoxes() const
    {
        QList<QAction*> out;
        for (QAction* action : window->findChildren<QAction*>()) {
            if (action->isCheckable() && action->text() == QStringLiteral("S-Meter")) {
                out.append(action);
            }
        }
        return out;
    }
    // "checked" or "unchecked" when every check box agrees, else what each says.
    QString sMeterChecked() const
    {
        QStringList states;
        for (const QAction* action : sMeterCheckBoxes()) {
            states.append(action->isChecked() ? QStringLiteral("checked") : QStringLiteral("unchecked"));
        }
        states.removeDuplicates();
        return states.join(QStringLiteral(" and "));
    }

    // Empty when the S-Meter shows in the window's top right quarter.
    QString sMeterMissing() const
    {
        QWidget* view = sMeter();
        if (view == nullptr || !view->isVisibleTo(window.get())) {
            return QStringLiteral("the S-Meter does not show");
        }
        const QPoint centre = view->mapTo(window.get(), view->rect().center());
        if (centre.x() < window->width() / 2 || centre.y() < 0 || centre.y() > window->height() / 2) {
            return QStringLiteral("the S-Meter's centre is at %1,%2 in a %3 x %4 window")
                .arg(centre.x()).arg(centre.y()).arg(window->width()).arg(window->height());
        }
        return {};
    }
};

int indexOfType(const ContainerDocument& c, const QString& typeId)
{
    for (int i = 0; i < c.contents.size(); ++i) {
        if (c.contents[i].typeId == typeId) {
            return i;
        }
    }
    return -1;
}

} // namespace

class TstWorkspaceResetLayout : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
        QVERIFY(RemoteWindowHarness::useIsolatedProfile(QStringLiteral("workspace-reset-layout")));
        qApp->setStyle(QStringLiteral("Fusion"));
        RadioDiscovery::clearHoldOffForTest();
        RadioDiscovery discovery;
        discovery.holdOffScans(std::chrono::minutes{30});
    }
    void init() { QVERIFY(RemoteWindowHarness::clearIsolatedProfile()); }
    void cleanupTestCase()
    {
        WorkspacePreview::setEnabledForTest(false);
        RadioDiscovery::clearHoldOffForTest();
        QVERIFY(RemoteWindowHarness::removeIsolatedProfile());
    }

    // Pan container plan phase 2. Bench report 2026-12-04: with the main
    // pan area off (or on a Blank Canvas profile) the zoom slider stayed,
    // alone in the middle of the empty column. It goes and comes back with
    // the pans.
    void mainPanAreaOffHidesThePansAndTheZoomBar()
    {
        LookWindow f(true);
        auto* stack = f.window->findChild<PanadapterStack*>();
        auto* zoom = f.window->findChild<QSlider*>(QStringLiteral("panZoomBar"));
        auto* toggle = f.window->findChild<QAction*>(QStringLiteral("containersShowMainPanArea"));
        QVERIFY(stack && zoom && toggle);
        QVERIFY(toggle->isChecked());
        QVERIFY(stack->isVisible());
        QVERIFY(zoom->isVisible());

        toggle->trigger();
        settle();

        QVERIFY(!f.manager->panAreaShown());
        QVERIFY(!toggle->isChecked());
        QVERIFY(!stack->isVisible());
        QVERIFY(!zoom->isVisible());

        // Back on, from the workspace itself (as a profile switch does).
        WorkspaceDocument d = f.document();
        d.arrangement.panAreaHidden = false;
        QCOMPARE(f.manager->commitWorkspace(d, d.revision).status, CommitStatus::Saved);
        settle();
        QVERIFY(toggle->isChecked());
        QVERIFY(stack->isVisible());
        QVERIFY(zoom->isVisible());
    }

    // The canvas behind free containers takes the workspace's colour and
    // gives it back with Default (and with a profile that has none).
    void canvasColorPaintsThePanColumn()
    {
        LookWindow f(true);
        auto* column = f.window->findChild<QWidget*>(QStringLiteral("panColumn"));
        auto* reset = f.window->findChild<QAction*>(QStringLiteral("containersCanvasColorDefault"));
        QVERIFY(column && reset);
        QVERIFY(!reset->isEnabled());
        f.manager->setPanAreaShown(false);   // nothing in the column's middle
        settle();
        const auto middle = [column] {
            return column->grab().toImage().pixelColor(column->width() / 2, column->height() / 2);
        };
        const QColor before = middle();

        f.manager->setCanvasColor(QColor(QStringLiteral("#203a5c")));
        settle();
        QCOMPARE(f.document().arrangement.canvasColor, QStringLiteral("#203a5c"));
        QCOMPARE(middle(), QColor(QStringLiteral("#203a5c")));
        QVERIFY(reset->isEnabled());

        reset->trigger();
        settle();
        QVERIFY(f.document().arrangement.canvasColor.isEmpty());
        QCOMPARE(middle(), before);
        QVERIFY(!reset->isEnabled());
    }

    // JJ, 2026-12-05: on a Blank Canvas the RX, TX and PureSignal applets
    // "still don't appear to be scalable", and in Arrange their container
    // kept the applets' full height. Dragged by its Arrange edges, a free
    // container holding them goes narrower and shorter than the applets
    // (they scroll), and the height drag turns Auto height off.
    void freeAppletContainersResizeFreelyOnABlankCanvas()
    {
        LookWindow f(true);
        f.manager->setPanAreaShown(false);
        settle();
        WorkspaceDocument w = f.document();
        ContainerDocument applets;
        applets.id = QStringLiteral("applets");
        applets.name = QStringLiteral("Applets");
        applets.layout = ContentLayout::VerticalStack;
        applets.dockMode = DockMode::OverlayDocked;
        applets.autoHeight = true;
        applets.geometry = QRect(100, 60, 500, 600);
        for (auto& c : w.containers) {
            if (c.id != w.mainContainerId) { continue; }
            for (int i = c.contents.size() - 1; i >= 0; --i) {
                const QString t = c.contents[i].typeId;
                if (t == QLatin1String("applet:rx") || t == QLatin1String("applet:TX")
                    || t == QLatin1String("applet:pure_signal")) {
                    ContentEntry e = c.contents.takeAt(i);
                    e.visible = true;
                    applets.contents.prepend(e);
                }
            }
        }
        QVERIFY(!applets.contents.isEmpty());
        w.containers.append(applets);
        QCOMPARE(f.manager->commitWorkspace(w, w.revision).status, CommitStatus::Saved);
        settle();
        ContainerWidget* c = f.manager->container(QStringLiteral("applets"));
        QVERIFY(c && c->freeSizing() && c->autoHeight());
        auto* host = qobject_cast<ContainerContentHost*>(c->content());
        QVERIFY(host);
        QCOMPARE(host->minimumWidth(), 0);
        QVERIFY(host->contentMinimumWidth() > 300);   // the applets do need more

        f.manager->setArrangeMode(true);
        settle();
        auto* right = c->findChild<QWidget*>(QStringLiteral("containerResizeEdgeRight"));
        auto* bottom = c->findChild<QWidget*>(QStringLiteral("containerResizeEdgeBottom"));
        QVERIFY(right && right->isVisible());
        QVERIFY2(bottom && bottom->isVisible(), "Auto height hid the bottom edge");
        const auto drag = [](QWidget* handle, const QPoint& from, const QPoint& to) {
            for (const auto& [type, at, buttons] : {std::tuple{QEvent::MouseButtonPress, from, Qt::LeftButton},
                                                    std::tuple{QEvent::MouseMove, to, Qt::LeftButton},
                                                    std::tuple{QEvent::MouseButtonRelease, to, Qt::NoButton}}) {
                QMouseEvent event(type, handle->mapFromGlobal(at), at, Qt::LeftButton,
                                  Qt::MouseButtons(buttons), Qt::NoModifier);
                QApplication::sendEvent(handle, &event);
            }
        };
        const QPoint rightMid = right->mapToGlobal(right->rect().center());
        drag(right, rightMid, rightMid - QPoint(c->width() - 200, 0));
        settle();
        QVERIFY2(c->width() <= 210, qPrintable(QString::number(c->width())));
        const QPoint bottomMid = bottom->mapToGlobal(bottom->rect().center());
        // Dragged far up, the bottom edge stops flush with the bottom of
        // the applets (JJ, 2026-12-05): exactly their height, no less.
        drag(bottom, bottomMid, bottomMid - QPoint(0, c->height() - 60));
        settle();
        // (The canvas edge comes first when the applets are taller than it.)
        QCOMPARE(c->height(), qMin(c->naturalHeight(), c->parentWidget()->height() - c->y()));
        QVERIFY(c->height() > 60);
        QVERIFY(!c->autoHeight());
        auto* scroll = host->findChild<QScrollArea*>();
        QVERIFY(scroll);
        QCOMPARE(scroll->horizontalScrollBarPolicy(), Qt::ScrollBarAsNeeded);
        f.manager->setArrangeMode(false);
        settle();
    }

    // JJ, 2026-12-05: in Arrange, dragging a free container's corner down
    // and to the right scales its applets larger. The container keeps its
    // proportions, the applets' fonts and fixed sizes grow with it, the
    // zoom is saved, the edges still resize without zooming, and a docked
    // container shows its applets at their own size.
    void cornerDragZoomsTheApplets()
    {
        LookWindow f(true);
        WorkspaceDocument w = f.document();
        ContainerDocument applets;
        applets.id = QStringLiteral("zoomed");
        applets.name = QStringLiteral("Zoomed");
        applets.layout = ContentLayout::VerticalStack;
        applets.dockMode = DockMode::OverlayDocked;
        applets.autoHeight = false;
        applets.geometry = QRect(60, 40, 400, 300);
        for (auto& c : w.containers) {
            if (c.id != w.mainContainerId) { continue; }
            for (int i = c.contents.size() - 1; i >= 0; --i) {
                const QString t = c.contents[i].typeId;
                if (t == QLatin1String("applet:rx") || t == QLatin1String("applet:TX")) {
                    ContentEntry e = c.contents.takeAt(i);
                    e.visible = true;
                    applets.contents.prepend(e);
                }
            }
        }
        QCOMPARE(applets.contents.size(), 2);
        w.containers.append(applets);
        QCOMPARE(f.manager->commitWorkspace(w, w.revision).status, CommitStatus::Saved);
        settle();
        ContainerWidget* c = f.manager->container(QStringLiteral("zoomed"));
        QVERIFY(c);
        auto* host = qobject_cast<ContainerContentHost*>(c->content());
        QVERIFY(host);
        // A fixed-size control inside the applets, to watch grow.
        QWidget* fixed = nullptr;
        for (QWidget* child : host->findChildren<QWidget*>()) {
            if (child->minimumSize() == child->maximumSize() && child->minimumWidth() >= 16
                && child->minimumWidth() <= 80 && child->isVisibleTo(host)) {
                fixed = child;
                break;
            }
        }
        QVERIFY(fixed);
        const QSize fixedBefore = fixed->minimumSize();
        const QSize before = c->size();

        f.manager->setArrangeMode(true);
        settle();
        auto* grip = c->findChild<QWidget*>(QStringLiteral("containerResizeGrip"));
        QVERIFY(grip && grip->isVisible());
        const auto drag = [](QWidget* handle, const QPoint& from, const QPoint& to) {
            for (const auto& [type, at, buttons] : {std::tuple{QEvent::MouseButtonPress, from, Qt::LeftButton},
                                                    std::tuple{QEvent::MouseMove, to, Qt::LeftButton},
                                                    std::tuple{QEvent::MouseButtonRelease, to, Qt::NoButton}}) {
                QMouseEvent event(type, handle->mapFromGlobal(at), at, Qt::LeftButton,
                                  Qt::MouseButtons(buttons), Qt::NoModifier);
                QApplication::sendEvent(handle, &event);
            }
        };
        // In forty small moves, as a mouse sends them: each step zooms from
        // the unzoomed values, never from the last step's (bench report
        // 2026-12-05: a real drag ran away -- fonts at 900x -- where one
        // big move did not).
        const QPoint corner = grip->mapToGlobal(grip->rect().center());
        const auto send = [grip](QEvent::Type type, const QPoint& at, Qt::MouseButtons buttons) {
            QMouseEvent event(type, grip->mapFromGlobal(at), at, Qt::LeftButton, buttons, Qt::NoModifier);
            QApplication::sendEvent(grip, &event);
        };
        QList<QPair<QWidget*, int>> fonts;   // every widget and its unzoomed font size
        for (QWidget* child : host->findChildren<QWidget*>()) {
            fonts.append({child, QFontInfo(child->font()).pixelSize()});
        }
        send(QEvent::MouseButtonPress, corner, Qt::LeftButton);
        constexpr int kSteps = 40;
        for (int i = 1; i <= kSteps; ++i) {
            send(QEvent::MouseMove, corner + QPoint(before.width() / 2 * i / kSteps,
                                                    before.height() / 2 * i / kSteps), Qt::LeftButton);
            QCoreApplication::processEvents();
        }
        send(QEvent::MouseButtonRelease, corner + QPoint(before.width() / 2, before.height() / 2), Qt::NoButton);
        settle();
        for (const auto& [child, unzoomed] : fonts) {
            if (unzoomed <= 0) { continue; }
            const double ratio = double(QFontInfo(child->font()).pixelSize()) / unzoomed;
            QVERIFY2(ratio < 1.5 + 0.15, qPrintable(QStringLiteral("%1 %2: font %3x")
                .arg(QString::fromLatin1(child->metaObject()->className()), child->objectName()).arg(ratio)));
        }

        QVERIFY2(qAbs(c->contentZoom() - 1.5) < 0.02, qPrintable(QString::number(c->contentZoom())));
        QVERIFY(qAbs(c->width() - before.width() * 1.5) <= 3);
        QVERIFY(qAbs(c->height() - before.height() * 1.5) <= 3);
        QVERIFY(qAbs(fixed->minimumWidth() - fixedBefore.width() * 1.5) <= 1);
        QCOMPARE(WidgetZoom::zoomOf(fixed), c->contentZoom());
        // Saved with the geometry, once its short settle has passed.
        const auto savedZoom = [&f, c] {
            for (const auto& d : f.document().containers) {
                if (d.id == c->id()) { return d.config.value(QStringLiteral("zoom")).toDouble(1.0); }
            }
            return 1.0;
        };
        QTRY_VERIFY(qAbs(savedZoom() - 1.5) < 0.02);

        // The right edge resizes without zooming.
        auto* right = c->findChild<QWidget*>(QStringLiteral("containerResizeEdgeRight"));
        QVERIFY(right && right->isVisible());
        const double zoom = c->contentZoom();
        const QPoint edge = right->mapToGlobal(right->rect().center());
        drag(right, edge, edge + QPoint(40, 0));
        settle();
        QCOMPARE(c->contentZoom(), zoom);
        f.manager->setArrangeMode(false);
        settle();

        // Docked, the applets are at their own size; the zoom is kept for
        // when the container is placed free again.
        f.manager->moveContainerToEdge(c->id(), DockEdge::Left);
        settle();
        QVERIFY(qAbs(fixed->minimumWidth() - fixedBefore.width()) <= 1);
        for (const auto& d : f.document().containers) {
            if (d.id == c->id()) { QVERIFY(d.config.contains(QStringLiteral("zoom"))); }
        }
    }

    // JJ, 2026-12-05: the bottom edge of a free container is not tied to
    // its width and stops flush with the bottom of its applets.
    void theBottomEdgeStopsFlushWithTheApplets()
    {
        LookWindow f(true);
        WorkspaceDocument w = f.document();
        ContainerDocument ps;
        ps.id = QStringLiteral("flush");
        ps.name = QStringLiteral("Flush");
        ps.layout = ContentLayout::VerticalStack;
        ps.dockMode = DockMode::OverlayDocked;
        ps.autoHeight = false;
        ps.geometry = QRect(60, 40, 360, 600);
        for (auto& c : w.containers) {
            if (c.id != w.mainContainerId) { continue; }
            for (int i = c.contents.size() - 1; i >= 0; --i) {
                if (c.contents[i].typeId == QLatin1String("applet:pure_signal")) {
                    ContentEntry e = c.contents.takeAt(i);
                    e.visible = true;
                    ps.contents.append(e);
                }
            }
        }
        QCOMPARE(ps.contents.size(), 1);
        w.containers.append(ps);
        QCOMPARE(f.manager->commitWorkspace(w, w.revision).status, CommitStatus::Saved);
        settle();
        ContainerWidget* c = f.manager->container(QStringLiteral("flush"));
        QVERIFY(c);
        const int width = c->width();
        QVERIFY2(c->naturalHeight() < 560, qPrintable(QString::number(c->naturalHeight())));
        f.manager->setArrangeMode(true);
        settle();
        auto* bottom = c->findChild<QWidget*>(QStringLiteral("containerResizeEdgeBottom"));
        QVERIFY(bottom && bottom->isVisible());
        const QPoint mid = bottom->mapToGlobal(bottom->rect().center());
        for (const auto& [type, at, buttons] : {std::tuple{QEvent::MouseButtonPress, mid, Qt::LeftButton},
                                                std::tuple{QEvent::MouseMove, mid - QPoint(0, 560), Qt::LeftButton},
                                                std::tuple{QEvent::MouseButtonRelease, mid - QPoint(0, 560), Qt::NoButton}}) {
            QMouseEvent event(type, bottom->mapFromGlobal(at), at, Qt::LeftButton, Qt::MouseButtons(buttons), Qt::NoModifier);
            QApplication::sendEvent(bottom, &event);
        }
        settle();
        QCOMPARE(c->height(), c->naturalHeight());
        QCOMPARE(c->width(), width);          // not tied to the width
        QCOMPARE(c->contentZoom(), 1.0);      // and not a zoom
        f.manager->setArrangeMode(false);
        settle();
    }

    // JJ, 2026-12-05: the TX Keying, VOX and Chain items and Roundtable
    // controls take the operator's button colours.
    void txKeyingAndRoundtableTakeButtonColours()
    {
        LookWindow f(true);
        auto* registry = f.manager->contentRegistry();
        for (const char* type : {"tx.keying", "tx.vox", "tx.chain", "applet:roundtable_controls"}) {
            const QString id = QString::fromLatin1(type);
            QVERIFY2(registry->isButtonColoured(id), type);
            QStringList keys;
            for (const auto& p : registry->declaredProperties(id)) { keys << p.key; }
            for (const char* key : {"buttonText", "backgroundTop", "backgroundBottom", "selectedTop", "selectedBottom"}) {
                QVERIFY2(keys.contains(QString::fromLatin1(key)), qPrintable(id + QLatin1Char(' ') + QLatin1String(key)));
            }
        }
        WorkspaceDocument w = f.document();
        ContainerDocument tx;
        tx.id = QStringLiteral("keying");
        tx.name = QStringLiteral("Keying");
        tx.layout = ContentLayout::VerticalStack;
        tx.dockMode = DockMode::OverlayDocked;
        tx.geometry = QRect(60, 40, 360, 200);
        ContentEntry keying = registry->makeEntry(QStringLiteral("tx.keying"));
        keying.id = QStringLiteral("keying-entry");
        keying.config[QStringLiteral("buttonText")] = QStringLiteral("#abcdef");
        tx.contents = {keying};
        w.containers.append(tx);
        QCOMPARE(f.manager->commitWorkspace(w, w.revision).status, CommitStatus::Saved);
        settle();
        ContainerWidget* c = f.manager->container(QStringLiteral("keying"));
        QVERIFY(c);
        QPushButton* mox = nullptr;
        for (QPushButton* b : c->findChildren<QPushButton*>()) {
            if (b->text() == QStringLiteral("MOX")) { mox = b; }
        }
        QVERIFY(mox);
        QTRY_VERIFY(mox->styleSheet().contains(QStringLiteral("#abcdef")));

        // Taken off when the colour is cleared from the item.
        w = f.document();
        for (auto& d : w.containers) {
            if (d.id == tx.id) { d.contents[0].config.remove(QStringLiteral("buttonText")); }
        }
        QCOMPARE(f.manager->commitWorkspace(w, w.revision).status, CommitStatus::Saved);
        settle();
        for (QPushButton* b : c->findChildren<QPushButton*>()) {
            if (b->text() == QStringLiteral("MOX")) { QVERIFY(!b->styleSheet().contains(QStringLiteral("#abcdef"))); }
        }
    }

    // However the S-Meter was lost, a reset draws what a first launch
    // draws: one Main Panel, the applets in the first-launch order, the
    // S-Meter showing in the top right. One window per look (each window
    // takes seconds to build), the ways of losing it one after another.
    void resetDrawsTheFirstLaunch_data()
    {
        QTest::addColumn<bool>("preview");
        QTest::newRow("look on") << true;
        QTest::newRow("look off") << false;
    }
    void resetDrawsTheFirstLaunch()
    {
        QFETCH(bool, preview);
        LookWindow w(preview);
        QVERIFY(w.manager != nullptr && w.sMeter() != nullptr);
        // The first launch: the S-Meter first, showing in the top right.
        const QStringList first = entriesOf(w.main());
        QCOMPARE(w.document().containers.size(), 1);
        QCOMPARE(first.value(0), kSMeter);
        QVERIFY2(w.sMeterMissing().isEmpty(), qPrintable(w.sMeterMissing()));
        const QString rxId = w.main().contents.value(indexOfType(w.main(), QStringLiteral("applet:rx"))).id;
        QVERIFY(!rxId.isEmpty());

        QStringList problems;
        for (const char* lostName : {"nothing", "last in the panel", "hidden", "in another container",
                                     "popped out", "no entry", "a meter first and the S-Meter last"}) {
            const QString lost = QString::fromLatin1(lostName);
            if (indexOfType(w.main(), kSMeter) < 0) {
                // The reset before this one left the panel with no S-Meter
                // (reported below); the next way of losing it needs one.
                QVERIFY2(w.edit([&](WorkspaceDocument&, ContainerDocument& main) {
                    main.contents.prepend(w.manager->contentRegistry()->makeEntry(kSMeter));
                }), lostName);
            }
            QVERIFY2(w.edit([&](WorkspaceDocument& d, ContainerDocument& main) {
                const int at = indexOfType(main, kSMeter);
                if (lost == QLatin1String("last in the panel")) {
                    main.contents.append(main.contents.takeAt(at));
                } else if (lost == QLatin1String("hidden")) {
                    main.contents[at].visible = false;
                } else if (lost == QLatin1String("in another container") || lost == QLatin1String("popped out")) {
                    ContainerDocument other;
                    other.id = QStringLiteral("other");
                    other.name = QStringLiteral("Other");
                    other.layout = ContentLayout::VerticalStack;
                    other.geometry = QRect(200, 200, 320, 240);
                    if (lost == QLatin1String("popped out")) {
                        other.dockMode = DockMode::Floating;
                        other.popOutShell = true;
                        other.visible = false;
                        main.contents[at].returnLocation =
                            ReturnLocation{main.id, {}, main.contents.value(at + 1).id, {}};
                    } else {
                        other.dockMode = DockMode::PanelDocked;
                        other.edge = DockEdge::Left;
                    }
                    other.contents.append(main.contents.takeAt(at));
                    d.containers.append(other);
                } else if (lost == QLatin1String("no entry")) {
                    main.contents.removeAt(at);
                } else if (lost == QLatin1String("a meter first and the S-Meter last")) {
                    // JJ's panel, from his report: a meter at the top, the S-Meter last.
                    main.contents.append(main.contents.takeAt(at));
                    main.contents.prepend(w.manager->contentRegistry()->makeEntry(QStringLiteral("meter.customBar")));
                }
            }), lostName);

            QVERIFY2(w.reset(), lostName);
            if (w.document().containers.size() != 1) {
                problems.append(QStringLiteral("%1: %2 containers").arg(lost).arg(w.document().containers.size()));
            }
            if (entriesOf(w.main()) != first) {
                problems.append(QStringLiteral("%1: the panel holds %2, not %3").arg(lost, entriesOf(w.main()).join(QStringLiteral(", ")), first.join(QStringLiteral(", "))));
            }
            if (!w.sMeterMissing().isEmpty()) {
                problems.append(QStringLiteral("%1: %2").arg(lost, w.sMeterMissing()));
            }
            // A reset keeps each applet's own entry, so its settings stay.
            if (w.main().contents.value(indexOfType(w.main(), QStringLiteral("applet:rx"))).id != rxId) {
                problems.append(QStringLiteral("%1: the RX applet's entry was replaced").arg(lost));
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QStringLiteral("\n"))));

        // A reset leaves the Applets menu's other choices alone: an applet
        // the user hid stays hidden, in its first-launch place.
        QStringList expected = first;
        const int vax = indexOfType(w.main(), QStringLiteral("applet:vax"));
        QVERIFY(vax >= 0);
        expected[vax] += QStringLiteral("(hidden)");
        QVERIFY(w.edit([&](WorkspaceDocument&, ContainerDocument& main) { main.contents[vax].visible = false; }));
        QVERIFY(w.reset());
        QCOMPARE(entriesOf(w.main()), expected);

        // A panel sent here from the logbook window stays, too. It was
        // dropped, and then it was in neither window.
        const int log = indexOfType(w.main(), QStringLiteral("logbook.log"));
        QVERIFY(log >= 0);
        const QString logId = w.main().contents[log].id;
        expected[log] = QStringLiteral("logbook.log");
        QVERIFY(w.edit([&](WorkspaceDocument&, ContainerDocument& main) { main.contents[log].visible = true; }));
        QVERIFY(w.reset());
        QCOMPARE(entriesOf(w.main()), expected);
        QCOMPARE(w.main().contents[log].id, logId);
    }

    // The S-Meter has a check box with the other applets, in Containers >
    // Applets (JJ, 2026-10-12): it hides and shows the S-Meter, and follows
    // a hide made elsewhere and a reset.
    void sMeterHasACheckBox_data()
    {
        QTest::addColumn<bool>("preview");
        QTest::newRow("look on") << true;
        QTest::newRow("look off") << false;
    }
    void sMeterHasACheckBox()
    {
        QFETCH(bool, preview);
        LookWindow w(preview);
        QVERIFY(w.manager != nullptr && w.sMeter() != nullptr);
        // One in the Containers menu, the first of its applet rows.
        QMenu* containers = nullptr;
        QStringList menus;
        // The window's menu bar sits in its title bar (QMainWindow::menuBar()
        // would make a second, empty one).
        for (const QMenuBar* bar : w.window->findChildren<QMenuBar*>()) {
            for (QAction* top : bar->actions()) {
                menus.append(top->text());
                if (top->menu() != nullptr && top->text() == QStringLiteral("Contai&ners")) {
                    containers = top->menu();
                }
            }
        }
        QVERIFY2(containers != nullptr, qPrintable(menus.join(QStringLiteral(" | "))));
        QStringList appletRows;
        QAction* box = nullptr;
        for (QAction* action : containers->actions()) {
            if (action->isCheckable() && action->toolTip().startsWith(QStringLiteral("Show or hide the "))) {
                appletRows.append(action->text());
                if (action->text() == QStringLiteral("S-Meter")) {
                    box = action;
                }
            }
        }
        QVERIFY2(box != nullptr, qPrintable(appletRows.join(QStringLiteral(" | "))));
        QCOMPARE(appletRows.value(0), QStringLiteral("S-Meter"));
        QVERIFY(box->isEnabled());
        QCOMPARE(w.sMeterChecked(), QStringLiteral("checked"));
        const QStringList first = entriesOf(w.main());

        box->trigger();
        settle();
        QCOMPARE(w.sMeterChecked(), QStringLiteral("unchecked"));
        QVERIFY(!w.main().contents.value(indexOfType(w.main(), kSMeter)).visible);
        QVERIFY(!w.sMeter()->isVisibleTo(w.window.get()));

        box->trigger();
        settle();
        QCOMPARE(w.sMeterChecked(), QStringLiteral("checked"));
        QCOMPARE(entriesOf(w.main()), first);
        QVERIFY2(w.sMeterMissing().isEmpty(), qPrintable(w.sMeterMissing()));

        // Hidden, Containers > Hidden lists it too, and picking it there
        // shows it and checks the box.
        box->trigger();
        settle();
        auto* hidden = w.window->findChild<QMenu*>(QStringLiteral("containersHidden"));
        QVERIFY(hidden != nullptr);
        QAction* row = nullptr;
        QStringList rows;
        for (QAction* action : hidden->actions()) {
            rows.append(action->text());
            if (action->text().startsWith(QStringLiteral("S-Meter")) && action->isEnabled()) {
                row = action;
            }
        }
        QVERIFY2(row != nullptr, qPrintable(rows.join(QStringLiteral(" | "))));
        row->trigger();
        settle();
        QCOMPARE(w.sMeterChecked(), QStringLiteral("checked"));
        QVERIFY2(w.sMeterMissing().isEmpty(), qPrintable(w.sMeterMissing()));

        // Hidden some other way, the box shows it; a reset checks it again.
        QVERIFY(w.edit([&](WorkspaceDocument&, ContainerDocument& main) {
            main.contents[indexOfType(main, kSMeter)].visible = false;
        }));
        QCOMPARE(w.sMeterChecked(), QStringLiteral("unchecked"));
        QVERIFY(w.reset());
        QCOMPARE(w.sMeterChecked(), QStringLiteral("checked"));
        QVERIFY2(w.sMeterMissing().isEmpty(), qPrintable(w.sMeterMissing()));
    }
};

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    TstWorkspaceResetLayout test;
    QTEST_SET_MAIN_SOURCE_PATH
    // Hosted Linux CI, 2026-12-29: every case builds its own window, and the
    // whole run was ended at ctest's 120 s with two cases to go. The two
    // functions that build a window per look have an entry each, and the two
    // that zoom the applets share one (tests/CMakeLists.txt); any other
    // function runs in the test's own.
    const std::optional<QStringList> arguments = NereusSDR::TestFunctionGroups::arguments(
        test.metaObject(), app.arguments(), "NEREUS_WORKSPACE_RESET_LAYOUT_GROUP",
        {{QStringLiteral("reset"), {QStringLiteral("resetDrawsTheFirstLaunch")}},
         {QStringLiteral("smeter"), {QStringLiteral("sMeterHasACheckBox")}},
         {QStringLiteral("zoom"), {QStringLiteral("cornerDragZoomsTheApplets"),
                                   QStringLiteral("theBottomEdgeStopsFlushWithTheApplets")}}});
    return arguments ? QTest::qExec(&test, *arguments) : 1;
}
#include "tst_workspace_reset_layout.moc"
