// no-port-check: NereusSDR-original offscreen regressions for the place the operator gave a container.
// Modification history (NereusSDR):
//   2026-12-18 - Catch intermediate moves of scaled canvas panels.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-10 - Scale to Window: the layout is shown scaled to the pane,
//                 proportions kept, centred, no smaller than half; nothing is
//                 saved for it, and a drag on the scaled layout is saved at
//                 the layout's own size. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-27 - Reloading a blocked store restores the saved placement
//                 even without a manager error. J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-26 - Right after a good reload ends a state that refused every
//                 save (the saved layout changed underneath), the geometry
//                 capture runs again with no other commit first: a header
//                 anchor change is saved by the next resize, and a drag is
//                 saved. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-11 - A layout saved with no pane size is shown for the pane as
//                 it settles after the window's first layout. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Containers keep the place the operator gave them: a free
//                 container restored before the pane has its size, a pane
//                 too small for it, anchoring, operator drags and grip
//                 resizes, the look-off layout copied for the look-on one,
//                 and a profile captured live. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
#include <QtTest>
#include <QApplication>
#include <QJsonArray>
#include <QLoggingCategory>
#include <QMouseEvent>
#include <QPushButton>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <memory>
#include <optional>
#include <utility>

#include "core/AppSettings.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerDocumentCodec.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/containers/ContainerWorkspaceStore.h"
#include "gui/containers/ContainerArrangeController.h"
#include "gui/containers/WorkspaceProfiles.h"
#include "gui/styles/WorkspacePreview.h"

using namespace NereusSDR;

namespace {

constexpr QSize kPaneSize(1000, 700);
constexpr QSize kSmallPaneSize(500, 300);
constexpr QRect kFirstRect(100, 80, 300, 200);
constexpr QRect kSecondRect(520, 300, 320, 240);
// The geometry capture's own debounce is 200 ms; the cases that prove
// nothing was saved wait this long, as the plan's acceptance states.
constexpr int kNothingSavedWaitMs = 300;
constexpr int kSaveTimeoutMs = 10000;

// A free container as the manager itself would write it back, so a save
// that changes nothing leaves the document's bytes alone.
ContainerDocument freeContainer(const QString& id, const QRect& geometry, AxisLock anchor = AxisLock::Left)
{
    ContainerDocument d;
    d.id = id;
    d.name = id;
    d.layout = ContentLayout::VerticalStack;
    d.dockMode = DockMode::OverlayDocked;
    d.anchor = anchor;
    d.geometry = geometry;
    d.config = {{QStringLiteral("enabled"), true},
                {QStringLiteral("showOnRx"), true},
                {QStringLiteral("showOnTx"), true},
                {QStringLiteral("showBorder"), false},
                {QStringLiteral("pinOnTop"), false}};
    return d;
}

WorkspaceDocument workspace(const QVector<ContainerDocument>& containers)
{
    WorkspaceDocument document;
    document.mainContainerId = containers.first().id;
    document.containers = containers;
    return document;
}

// A pane that is a child of its window, as the spectrum pane is: it has
// no size of its own until the window is shown and laid out.
struct Rig {
    QWidget host;
    QWidget* pane{nullptr};
    ContainerContentRegistry registry;
    std::unique_ptr<ContainerManager> manager;

    explicit Rig(ContainerWorkspaceStore& store, const QSize& size = kPaneSize)
    {
        auto* layout = new QVBoxLayout(&host);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        pane = new QWidget(&host);
        layout->addWidget(pane);
        host.resize(size);
        manager = std::make_unique<ContainerManager>(pane, nullptr);
        manager->setWorkspaceAdapter(&store, &registry);
    }

    bool show()
    {
        host.show();
        return QTest::qWaitFor([this] { return pane->size() == host.size(); }, kSaveTimeoutMs);
    }

    bool resizePane(const QSize& size)
    {
        host.resize(size);
        return QTest::qWaitFor([this, size] { return pane->size() == size; }, kSaveTimeoutMs);
    }

    QRect shown(const QString& id) const
    {
        ContainerWidget* c = manager->container(id);
        return c != nullptr ? c->geometry() : QRect();
    }

    // Lets a scheduled geometry capture run, and proves it has.
    bool settleCapture()
    {
        QTest::qWait(kNothingSavedWaitMs);
        return QTest::qWaitFor([this] { return !manager->geometryCommitPendingForTest(); }, kSaveTimeoutMs);
    }
};

std::optional<QSize> storedPane(const ContainerWorkspaceStore& store, const QString& id)
{
    for (const auto& d : store.snapshot().containers) {
        if (d.id == id) {
            return d.geometryPane;
        }
    }
    return std::nullopt;
}

QRect storedGeometry(const ContainerWorkspaceStore& store, const QString& id)
{
    for (const auto& d : store.snapshot().containers) {
        if (d.id == id) {
            return d.geometry;
        }
    }
    return {};
}

void mouse(QWidget* target, QEvent::Type type, const QPoint& global, Qt::MouseButtons buttons)
{
    QMouseEvent event(type, QPointF(target->mapFromGlobal(global)), QPointF(global), Qt::LeftButton, buttons,
                      Qt::NoModifier);
    QApplication::sendEvent(target, &event);
}

// A press on `handle`, a move by `by`, a release: what the operator does.
void dragBy(QWidget* handle, const QPoint& by)
{
    const QPoint start = handle->mapToGlobal(handle->rect().center());
    mouse(handle, QEvent::MouseButtonPress, start, Qt::LeftButton);
    if (!by.isNull()) {
        mouse(handle, QEvent::MouseMove, start + by, Qt::LeftButton);
    }
    mouse(handle, QEvent::MouseButtonRelease, start + by, Qt::NoButton);
}

} // namespace

class TstContainerRememberedPlace : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase() { QLoggingCategory::setFilterRules(QStringLiteral("*.debug=false")); }
    void init() { WorkspacePreview::setEnabledForTest(false); }
    void cleanup() { WorkspacePreview::setEnabledForTest(false); }

    void firstCanvasFitIsExplicitAndTidyPreservesLockedPanels_data()
    {
        QTest::addColumn<bool>("preview");
        QTest::newRow("current-workspace") << true;
        QTest::newRow("classic-with-locks") << false;
    }

    void firstCanvasFitIsExplicitAndTidyPreservesLockedPanels()
    {
        QFETCH(bool, preview);
        WorkspacePreview::setEnabledForTest(preview);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("tidy.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store, QSize(1700, 1000));
        QVERIFY(rig.show());
        const QString panId = QStringLiteral("pan");
        const QString meterId = QStringLiteral("meter");
        const QString fixedId = QStringLiteral("fixed");
        ContainerDocument pan = freeContainer(panId, kFirstRect);
        ContainerDocument meter = freeContainer(meterId, kSecondRect);
        ContainerDocument fixed = freeContainer(fixedId, QRect(0, 0, 300, 190));
        fixed.locked = true;
        pan.layout = ContentLayout::VerticalStack;
        meter.layout = ContentLayout::VerticalStack;
        ContentEntry view;
        view.id = QStringLiteral("panItem");
        view.typeId = QStringLiteral("view:panadapter");
        pan.contents.append(view);
        ContentEntry bar;
        bar.id = QStringLiteral("meterItem");
        bar.typeId = QStringLiteral("meter.sMeter");
        meter.contents.append(bar);
        QCOMPARE(rig.manager->commitWorkspace(workspace({pan, meter, fixed}), 0).status, CommitStatus::Saved);
        QCOMPARE(storedGeometry(store, panId), kFirstRect);
        QCOMPARE(storedGeometry(store, meterId), kSecondRect);
        WorkspaceDocument draft = store.snapshot();
        rig.manager->fitNewCanvasPanel(draft, panId);
        QCOMPARE(draft.containers.first().geometry.size(), QSize(820, 400));
        QVERIFY(!draft.containers.first().geometry.intersects(rig.shown(meterId)));
        QCOMPARE(storedGeometry(store, panId), kFirstRect);
        QVERIFY(rig.manager->tidyCanvas());
        const QRect newPan = storedGeometry(store, panId);
        const QRect newMeter = storedGeometry(store, meterId);
        const QRect placed = storedGeometry(store, fixedId);
        if (!preview) {
            QCOMPARE(placed, fixed.geometry);
        }
        QCOMPARE(newMeter.width(), 600);
        QCOMPARE(newPan.size(), QSize(820, 400));
        QVERIFY(!newMeter.intersects(newPan));
        QVERIFY(!placed.intersects(newPan));
        QVERIFY(!placed.intersects(newMeter));
        QVERIFY(rig.pane->rect().contains(newPan));
        QVERIFY(rig.pane->rect().contains(newMeter));
    }

    void tidyFitsFourPanelsOnLaptop()
    {
        WorkspacePreview::setEnabledForTest(true);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("laptop.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store, QSize(1510, 785));
        QVERIFY(rig.show());
        ContainerDocument pan = freeContainer(QStringLiteral("pan"), QRect(0, 0, 720, 542));
        ContentEntry view;
        view.id = QStringLiteral("panItem");
        view.typeId = QStringLiteral("view:panadapter");
        pan.contents.append(view);
        const ContainerDocument meter = freeContainer(QStringLiteral("meter"), QRect(726, 0, 600, 306));
        const ContainerDocument wave = freeContainer(QStringLiteral("wave"), QRect(726, 312, 360, 300));
        const ContainerDocument bench = freeContainer(QStringLiteral("bench"), QRect(1092, 312, 360, 300));
        QCOMPARE(rig.manager->commitWorkspace(workspace({pan, meter, wave, bench}), 0).status,
                 CommitStatus::Saved);
        QCOMPARE(storedGeometry(store, pan.id), pan.geometry);
        QVERIFY(rig.manager->tidyCanvas());
        QCOMPARE(storedGeometry(store, pan.id).size(), QSize(820, 400));
        QVector<QRect> occupied;
        const WorkspaceDocument tidied = store.snapshot();
        for (const ContainerDocument& panel : tidied.containers) {
            QVERIFY(rig.pane->rect().contains(panel.geometry));
            for (const QRect& other : occupied) {
                QVERIFY(!other.intersects(panel.geometry));
            }
            occupied.append(panel.geometry);
        }
    }

    void noRoomToTidyLeavesDocumentUntouched()
    {
        WorkspacePreview::setEnabledForTest(true);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("full.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store, kSmallPaneSize);
        QVERIFY(rig.show());
        const QRect full(QPoint(), kSmallPaneSize);
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("a"), full),
                                                        freeContainer(QStringLiteral("b"), full)}), 0).status,
                 CommitStatus::Saved);
        const QByteArray before = ContainerDocumentCodec::encode(store.snapshot());
        QVERIFY(!rig.manager->tidyCanvas());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);
    }


    // Spec "The stacking bug", cause 1: restore runs before the pane has
    // its size.
    void restoreBeforeThePaneIsLaidOutKeepsSavedPlaces()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("restore.settings"));
        {
            AppSettings settings(path);
            ContainerWorkspaceStore store(settings);
            QCOMPARE(store.commit(workspace({freeContainer(QStringLiteral("a"), kFirstRect),
                                             freeContainer(QStringLiteral("b"), kSecondRect)}), 0).status,
                     CommitStatus::Saved);
        }
        AppSettings settings(path);
        settings.load();
        ContainerWorkspaceStore store(settings);
        QVERIFY(store.load().ok);
        const QByteArray before = ContainerDocumentCodec::encode(store.snapshot());
        const QString beforeRaw = settings.value(QStringLiteral("ContainerWorkspace")).toString();

        Rig rig(store);
        const QSize unlaidOut = rig.pane->size();
        QVERIFY2(unlaidOut != kPaneSize, "the pane must not have its size yet");
        rig.manager->restoreState();
        qInfo() << "dock parent size at restore:" << unlaidOut << "a:" << rig.shown(QStringLiteral("a"))
                << "b:" << rig.shown(QStringLiteral("b"));
        QVERIFY(rig.show());
        QVERIFY(rig.settleCapture());
        QCOMPARE(rig.pane->size(), kPaneSize);
        qInfo() << "after the pane has its size, a:" << rig.shown(QStringLiteral("a"))
                << "b:" << rig.shown(QStringLiteral("b"));
        QCOMPARE(rig.shown(QStringLiteral("a")), kFirstRect);
        QCOMPARE(rig.shown(QStringLiteral("b")), kSecondRect);
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);
        QCOMPARE(settings.value(QStringLiteral("ContainerWorkspace")).toString(), beforeRaw);
    }

    // Cause 3: a pane smaller than at save.
    void smallPaneShowsContainersInsideAndKeepsTheirPlace()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("small.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("a"), kFirstRect),
                                                        freeContainer(QStringLiteral("b"), kSecondRect)}), 0)
                     .status,
                 CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        QCOMPARE(rig.shown(QStringLiteral("a")), kFirstRect);
        QCOMPARE(rig.shown(QStringLiteral("b")), kSecondRect);
        const QByteArray before = ContainerDocumentCodec::encode(store.snapshot());

        QVERIFY(rig.resizePane(kSmallPaneSize));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QVERIFY2(rig.pane->rect().contains(rig.shown(QStringLiteral("a"))), "a is wholly inside the pane");
        QVERIFY2(rig.pane->rect().contains(rig.shown(QStringLiteral("b"))), "b is wholly inside the pane");
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);

        QVERIFY(rig.resizePane(kPaneSize));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(rig.shown(QStringLiteral("a")), kFirstRect);
        QCOMPARE(rig.shown(QStringLiteral("b")), kSecondRect);
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);
    }

    void rightAnchoredContainerFollowsThePaneAndKeepsItsPlace()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("anchor.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        const QRect saved(600, 100, 300, 200);
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("a"), saved, AxisLock::Right)}), 0)
                     .status,
                 CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        QCOMPARE(rig.shown(QStringLiteral("a")), saved);
        const QByteArray before = ContainerDocumentCodec::encode(store.snapshot());

        QVERIFY(rig.resizePane(QSize(1200, 700)));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(rig.shown(QStringLiteral("a")).x(), 800);
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);

        QVERIFY(rig.resizePane(kPaneSize));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(rig.shown(QStringLiteral("a")), saved);
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);
    }

    // A layout saved with no pane size (one from before places carried
    // it, or one no operator has moved) is for the pane as it settles
    // after the window's first layout, not for the first size the pane is
    // given on the way there. The real spectrum pane is given two.
    void layoutWithoutAPaneSizeIsShownForTheSettledPane()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("settled.settings"));
        const QRect saved(600, 100, 300, 200);
        const QSize firstSize(1041, 700);
        {
            AppSettings settings(path);
            ContainerWorkspaceStore store(settings);
            QCOMPARE(store.commit(workspace({freeContainer(QStringLiteral("a"), saved, AxisLock::Right)}), 0).status,
                     CommitStatus::Saved);
        }
        AppSettings settings(path);
        settings.load();
        ContainerWorkspaceStore store(settings);
        QVERIFY(store.load().ok);
        QVERIFY(!storedPane(store, QStringLiteral("a")).has_value());
        const QByteArray before = ContainerDocumentCodec::encode(store.snapshot());

        Rig rig(store, firstSize);
        rig.manager->restoreState();
        rig.host.show();
        QCOMPARE(rig.pane->size(), firstSize);
        // The pane's second size arrives before the window has settled.
        rig.host.resize(kPaneSize);
        QCOMPARE(rig.pane->size(), kPaneSize);
        qInfo() << "pane" << firstSize << "then" << kPaneSize << "a:" << rig.shown(QStringLiteral("a"));
        QCOMPARE(rig.shown(QStringLiteral("a")), saved);
        QVERIFY(rig.settleCapture());
        QCOMPARE(rig.shown(QStringLiteral("a")), saved);
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);

        // From the settled pane on, the anchor works as it always did.
        QVERIFY(rig.resizePane(QSize(1200, 700)));
        QCOMPARE(rig.shown(QStringLiteral("a")).x(), 800);
        QVERIFY(rig.resizePane(kPaneSize));
        QCOMPARE(rig.shown(QStringLiteral("a")), saved);
        QVERIFY(rig.settleCapture());
        // Still never saved without an operator move.
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);
        QVERIFY(!storedPane(store, QStringLiteral("a")).has_value());
    }

    void changesAfterAReloadAreSavedAtOnce()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("reload.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("a"), kFirstRect)}), 0).status,
                 CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        // Another writer replaces the saved layout: every save is refused.
        WorkspaceDocument external = store.snapshot();
        external.revision += 5;
        settings.setValue(QStringLiteral("ContainerWorkspace"),
                          QString::fromUtf8(ContainerDocumentCodec::encode(external)));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
            QStringLiteral("^Container workspace commit refused: Conflict - Workspace changed; reload before editing$")));
        WorkspaceDocument edit = store.snapshot();
        edit.containers[0].name = QStringLiteral("renamed while stuck");
        QCOMPARE(rig.manager->commitWorkspace(edit, edit.revision).status, CommitStatus::Conflict);
        QVERIFY(!rig.manager->storageError().isEmpty());
        // A good reload ends it; what changes next saves with no commit between.
        QVERIFY(store.load().ok);
        ContainerWidget* a = rig.manager->container(QStringLiteral("a"));
        QVERIFY(a);
        QPushButton* axis = nullptr;
        for (QPushButton* button : a->findChildren<QPushButton*>()) {
            if (button->toolTip().startsWith(QStringLiteral("Axis lock"))) {
                axis = button;
            }
        }
        QVERIFY(axis);
        axis->click();
        const AxisLock anchor = a->axisLock();
        QVERIFY(anchor != AxisLock::Left);
        // The container is resized by the app, not dragged: the capture that
        // follows saves the header's anchor.
        a->resize(a->size() + QSize(0, 1));
        QVERIFY(rig.settleCapture());
        QTRY_COMPARE_WITH_TIMEOUT(store.snapshot().containers[0].anchor, anchor, kSaveTimeoutMs);
        auto* bar = rig.manager->container(QStringLiteral("a"))->findChild<QWidget*>(QStringLiteral("containerTitleBar"));
        QVERIFY(bar);
        dragBy(bar, QPoint(40, 30));
        QCOMPARE(rig.shown(QStringLiteral("a")), kFirstRect.translated(40, 30));
        QVERIFY(rig.settleCapture());
        QTRY_COMPARE_WITH_TIMEOUT(storedGeometry(store, QStringLiteral("a")), kFirstRect.translated(40, 30),
                                  kSaveTimeoutMs);
    }

    void aStoreOnlyBlockedReloadRestoresSavedPlacement()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("store-only-reload.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("a"), kFirstRect)}), 0).status,
                 CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        const WorkspaceDocument before = store.snapshot();
        WorkspaceDocument external = before;
        external.revision += 5;
        external.containers[0].geometry = kSecondRect;
        settings.setValue(QStringLiteral("ContainerWorkspace"),
                          QString::fromUtf8(ContainerDocumentCodec::encode(external)));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(
            QStringLiteral("^Container workspace commit refused: Conflict - Workspace changed; reload before editing$")));
        // This caller bypasses the manager, so only the store is blocked.
        QCOMPARE(store.commit(before, before.revision).status, CommitStatus::Conflict);
        QVERIFY(!store.blockedReason().isEmpty());
        QVERIFY(rig.manager->storageError().isEmpty());
        QCOMPARE(rig.shown(QStringLiteral("a")), kFirstRect);

        QVERIFY(store.load().ok);
        QVERIFY(store.blockedReason().isEmpty());
        QVERIFY(rig.manager->storageError().isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(rig.shown(QStringLiteral("a")), kSecondRect, kSaveTimeoutMs);
    }

    void operatorDragIsSaved()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("drag.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("a"), kFirstRect)}), 0).status,
                 CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        QCOMPARE(storedGeometry(store, QStringLiteral("a")), kFirstRect);
        auto* bar = rig.manager->container(QStringLiteral("a"))->findChild<QWidget*>(QStringLiteral("containerTitleBar"));
        QVERIFY(bar);
        dragBy(bar, QPoint(40, 30));
        QCOMPARE(rig.shown(QStringLiteral("a")), kFirstRect.translated(40, 30));
        QVERIFY(rig.settleCapture());
        QTRY_COMPARE_WITH_TIMEOUT(storedGeometry(store, QStringLiteral("a")), kFirstRect.translated(40, 30),
                                  kSaveTimeoutMs);
        // The pane it was placed in is saved with it.
        QCOMPARE(storedPane(store, QStringLiteral("a")), std::optional<QSize>(kPaneSize));
    }

    // Scale to Window: the layout follows the pane, proportions kept, and
    // the content zooms with it. Nothing is saved for it.
    void closingANeighbourNeverDisplacesAScaledPanel()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("scale.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        const QRect wide(100, 80, 600, 250);
        ContainerDocument a = freeContainer(QStringLiteral("a"), wide);
        a.geometryPane = kPaneSize;
        ContainerDocument b = freeContainer(QStringLiteral("b"), kSecondRect);
        b.geometryPane = kPaneSize;
        WorkspaceDocument document = workspace({a, b});
        document.arrangement.scaleToWindow = true;
        QCOMPARE(rig.manager->commitWorkspace(document, 0).status, CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        QVERIFY(rig.manager->canvasScaleToWindow());
        QCOMPARE(rig.shown(QStringLiteral("a")), wide);

        // 0.8 of the layout's pane, both ways: everything at 0.8.
        QVERIFY(rig.resizePane(QSize(800, 560)));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(rig.shown(QStringLiteral("a")), QRect(80, 64, 480, 200));
        ContainerWidget* c = rig.manager->container(QStringLiteral("a"));
        QCOMPARE(c->windowScale(), 0.8);
        QCOMPARE(c->contentZoom(), 1.0);

        // Even when the final position is right, native children can briefly
        // move to the unscaled rectangle during reconciliation.
        struct GeometryProbe final : QObject {
            QList<QRect> seen;
            bool eventFilter(QObject* object, QEvent* event) override
            {
                if (event->type() == QEvent::Move || event->type() == QEvent::Resize) {
                    seen.append(static_cast<QWidget*>(object)->geometry());
                }
                return false;
            }
        } probe;
        QVERIFY(c->isVisible());
        c->installEventFilter(&probe);
        WorkspaceDocument edit = store.snapshot();
        edit.containers.removeLast();
        QCOMPARE(rig.manager->commitWorkspace(edit, edit.revision).status, CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        QVERIFY(!rig.manager->container(b.id));
        QCOMPARE(rig.manager->container(a.id), c);
        const QRect scaled(80, 64, 480, 200);
        QCOMPARE(rig.shown(a.id), scaled);
        for (const QRect& rect : std::as_const(probe.seen)) {
            QCOMPARE(rect, scaled);
        }
        QCOMPARE(storedGeometry(store, a.id), wide);
    }

    void scaleToWindowScalesTheLayoutAndSavesNothing()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("scale.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        const QRect wide(100, 80, 600, 250);
        ContainerDocument a = freeContainer(QStringLiteral("a"), wide);
        a.geometryPane = kPaneSize;
        WorkspaceDocument document = workspace({a});
        document.arrangement.scaleToWindow = true;
        QCOMPARE(rig.manager->commitWorkspace(document, 0).status, CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        QVERIFY(rig.manager->canvasScaleToWindow());
        QCOMPARE(rig.shown(QStringLiteral("a")), wide);
        const QByteArray before = ContainerDocumentCodec::encode(store.snapshot());

        // 0.8 of the layout's pane, both ways: everything at 0.8.
        QVERIFY(rig.resizePane(QSize(800, 560)));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(rig.shown(QStringLiteral("a")), QRect(80, 64, 480, 200));
        ContainerWidget* c = rig.manager->container(QStringLiteral("a"));
        QCOMPARE(c->windowScale(), 0.8);
        QCOMPARE(c->contentZoom(), 1.0);

        // Wider than the layout's shape: the height sets the scale (0.5)
        // and the layout is centred across.
        QVERIFY(rig.resizePane(QSize(900, 350)));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(rig.shown(QStringLiteral("a")), QRect(50 + 200, 40, 300, 125));

        // Never below half size: held inside the pane instead.
        QVERIFY(rig.resizePane(QSize(300, 200)));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        // QCOMPARE binds by reference. Materialize the constexpr locally
        // so MinGW never needs to import a data symbol from the GUI DLL.
        constexpr double kExpectedFloor = ContainerManager::kMinWindowScale;
        QCOMPARE(c->windowScale(), kExpectedFloor);
        QCOMPARE(rig.shown(QStringLiteral("a")).width(), 300);
        QVERIFY2(rig.pane->rect().contains(rig.shown(QStringLiteral("a"))), "a is wholly inside the pane");

        QVERIFY(rig.resizePane(kPaneSize));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(rig.shown(QStringLiteral("a")), wide);
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);

        // Off again: shown at its place as without it, at zoom 1.
        rig.manager->setCanvasScaleToWindow(false);
        QVERIFY(!rig.manager->canvasScaleToWindow());
        QVERIFY(rig.resizePane(QSize(800, 560)));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(c->windowScale(), 1.0);
        QCOMPARE(rig.shown(QStringLiteral("a")).size(), wide.size());
    }

    // Scale to Window: a drag on the scaled layout is saved at the layout's
    // own size, with the layout's pane, so the rest of it stays put.
    void dragOnAScaledLayoutIsSavedAtTheLayoutsSize()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("scaledrag.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        const QRect wide(100, 80, 600, 250);
        ContainerDocument a = freeContainer(QStringLiteral("a"), wide);
        a.geometryPane = kPaneSize;
        WorkspaceDocument document = workspace({a});
        document.arrangement.scaleToWindow = true;
        QCOMPARE(rig.manager->commitWorkspace(document, 0).status, CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        QVERIFY(rig.resizePane(QSize(800, 560)));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(rig.shown(QStringLiteral("a")), QRect(80, 64, 480, 200));

        auto* bar = rig.manager->container(QStringLiteral("a"))->findChild<QWidget*>(QStringLiteral("containerTitleBar"));
        QVERIFY(bar);
        dragBy(bar, QPoint(40, 32));
        QCOMPARE(rig.shown(QStringLiteral("a")), QRect(120, 96, 480, 200));
        QVERIFY(rig.settleCapture());
        QTRY_COMPARE_WITH_TIMEOUT(storedGeometry(store, QStringLiteral("a")), wide.translated(50, 40),
                                  kSaveTimeoutMs);
        QCOMPARE(storedPane(store, QStringLiteral("a")), std::optional<QSize>(kPaneSize));
        // Still shown where it was dropped.
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QCOMPARE(rig.shown(QStringLiteral("a")), QRect(120, 96, 480, 200));
    }

    // A press and release with no move re-bases nothing, even while the
    // container is shown away from its place.
    void pressAndReleaseWithNoMoveSavesNothing()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("press.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("b"), kSecondRect)}), 0).status,
                 CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        const QByteArray before = ContainerDocumentCodec::encode(store.snapshot());
        QVERIFY(rig.resizePane(kSmallPaneSize));
        QVERIFY(rig.shown(QStringLiteral("b")) != kSecondRect);
        auto* bar = rig.manager->container(QStringLiteral("b"))->findChild<QWidget*>(QStringLiteral("containerTitleBar"));
        QVERIFY(bar);
        dragBy(bar, QPoint());
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);
        QVERIFY(rig.resizePane(kPaneSize));
        QCOMPARE(rig.shown(QStringLiteral("b")), kSecondRect);
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);
    }

    // A move the app makes is never saved; the same move reported as the
    // operator's is, and not while capture is suppressed.
    void onlyAnOperatorMoveChangesTheRememberedPlace()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("remember.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("a"), kFirstRect)}), 0).status,
                 CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        const QByteArray before = ContainerDocumentCodec::encode(store.snapshot());
        ContainerWidget* a = rig.manager->container(QStringLiteral("a"));
        a->move(a->pos() + QPoint(25, 15));
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);
        // Showing them again is safe to repeat and puts it back.
        rig.manager->placeFreeContainers();
        rig.manager->placeFreeContainers();
        QCOMPARE(a->geometry(), kFirstRect);
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);

        rig.manager->setGeometryCaptureSuppressed(true);
        a->move(a->pos() + QPoint(25, 15));
        rig.manager->rememberOperatorGeometry(QStringLiteral("a"));
        rig.manager->setGeometryCaptureSuppressed(false);
        QVERIFY(rig.settleCapture());
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), before);

        rig.manager->rememberOperatorGeometry(QStringLiteral("a"));
        QTRY_COMPARE_WITH_TIMEOUT(storedGeometry(store, QStringLiteral("a")), kFirstRect.translated(25, 15),
                                  kSaveTimeoutMs);
        QCOMPARE(storedPane(store, QStringLiteral("a")), std::optional<QSize>(kPaneSize));
    }

    // Placed, then the pane resized, then quit and a start at that pane
    // size: shown exactly where it was showing at quit.
    void placedContainerRestartsWhereItWasShowing_data()
    {
        QTest::addColumn<int>("anchor");
        QTest::addColumn<QPoint>("shift");
        QTest::newRow("AxisLock::Left") << int(AxisLock::Left) << QPoint(0, 100);
        QTest::newRow("AxisLock::Right") << int(AxisLock::Right) << QPoint(200, 100);
    }

    void placedContainerRestartsWhereItWasShowing()
    {
        QFETCH(int, anchor);
        QFETCH(QPoint, shift);
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("showing.settings"));
        const QSize resized(1200, 800);
        const QRect placed = kFirstRect.translated(40, 30);
        QRect showingAtQuit;
        QByteArray atQuit;
        {
            AppSettings settings(path);
            ContainerWorkspaceStore store(settings);
            Rig rig(store);
            QVERIFY(rig.show());
            QCOMPARE(rig.manager->commitWorkspace(
                         workspace({freeContainer(QStringLiteral("a"), kFirstRect, static_cast<AxisLock>(anchor))}), 0)
                         .status,
                     CommitStatus::Saved);
            QVERIFY(rig.settleCapture());
            auto* bar = rig.manager->container(QStringLiteral("a"))->findChild<QWidget*>(QStringLiteral("containerTitleBar"));
            QVERIFY(bar);
            dragBy(bar, QPoint(40, 30));
            QTRY_COMPARE_WITH_TIMEOUT(storedGeometry(store, QStringLiteral("a")), placed, kSaveTimeoutMs);
            QVERIFY(rig.resizePane(resized));
            QVERIFY(rig.settleCapture());
            showingAtQuit = rig.shown(QStringLiteral("a"));
            QCOMPARE(showingAtQuit, placed.translated(shift));
            rig.manager->saveState();
            QCOMPARE(storedGeometry(store, QStringLiteral("a")), placed);
            QCOMPARE(storedPane(store, QStringLiteral("a")), std::optional<QSize>(kPaneSize));
            atQuit = ContainerDocumentCodec::encode(store.snapshot());
        }
        AppSettings settings(path);
        settings.load();
        ContainerWorkspaceStore store(settings);
        QVERIFY(store.load().ok);
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), atQuit);
        Rig rig(store, resized);
        rig.manager->restoreState();
        QVERIFY(rig.show());
        QVERIFY(rig.settleCapture());
        QCOMPARE(rig.pane->size(), resized);
        QCOMPARE(rig.shown(QStringLiteral("a")), showingAtQuit);
        QCOMPARE(ContainerDocumentCodec::encode(store.snapshot()), atQuit);
    }

    void operatorGripResizeIsSaved()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("grip.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("a"), kFirstRect)}), 0).status,
                 CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        auto* grip = rig.manager->container(QStringLiteral("a"))->findChild<QWidget*>(QStringLiteral("containerResizeGrip"));
        QVERIFY(grip);
        dragBy(grip, QPoint(40, 30));
        const QRect resized(kFirstRect.topLeft(), kFirstRect.size() + QSize(40, 30));
        QCOMPARE(rig.shown(QStringLiteral("a")), resized);
        QVERIFY(rig.settleCapture());
        QTRY_COMPARE_WITH_TIMEOUT(storedGeometry(store, QStringLiteral("a")), resized, kSaveTimeoutMs);
    }

    // Today's look: the window of one popped-out object follows its
    // content's height and has no resize corner (unchanged; the workspace
    // look alone lets the operator set its height).
    void lookOffAPoppedOutObjectsWindowIsAutoHeightWithNoCorner()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("shell.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        ContainerDocument a = freeContainer(QStringLiteral("a"), kFirstRect);
        ContentEntry entry = rig.registry.makeEntry(QStringLiteral("meter.signalMaxBin"));
        entry.id = QStringLiteral("a-meter");
        entry.context["sliceId"] = 0;
        a.contents.append(entry);
        ContentEntry other = rig.registry.makeEntry(QStringLiteral("meter.signalMaxBin"));
        other.id = QStringLiteral("a-meter-2");
        other.context["sliceId"] = 0;
        a.contents.append(other);
        QCOMPARE(rig.manager->commitWorkspace(workspace({a}), 0).status, CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        QVERIFY(rig.manager->arrangeController());
        QVERIFY(rig.manager->arrangeController()->popOut(QStringLiteral("a-meter")).ok);
        QVERIFY(rig.settleCapture());
        const ContainerDocument shell = store.snapshot().containers.last();
        QVERIFY(shell.popOutShell);
        QVERIFY(shell.autoHeight);
        ContainerWidget* c = rig.manager->container(shell.id);
        QVERIFY(c && c->isFloating());
        QVERIFY(c->autoHeight());
        QVERIFY(!c->operatorSizesHeight());
        auto* grip = c->findChild<QWidget*>(QStringLiteral("containerResizeGrip"));
        QVERIFY(grip);
        QVERIFY(!grip->isVisible());
        // A press and drag on it does nothing.
        const QSize before = c->window()->size();
        dragBy(grip, QPoint(0, 40));
        QCOMPARE(c->window()->size(), before);
        QVERIFY(c->autoHeight());
        QVERIFY(rig.settleCapture());
        QVERIFY(store.snapshot().containers.last().autoHeight);
        // Back in the main window before the rig goes (offscreen platform).
        rig.manager->recoverContainer(shell.id);
        QCoreApplication::processEvents();
    }

    // Cause 6: the first run with the look on copies the look-off layout,
    // which was measured for a pane of a different width.
    void lookOffLayoutCopiedForLookOnIsNotClamped()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("look.settings"));
        const QRect saved(600, 400, 300, 200);
        {
            AppSettings settings(path);
            ContainerWorkspaceStore store(settings);
            QCOMPARE(store.commit(workspace({freeContainer(QStringLiteral("a"), saved)}), 0).status, CommitStatus::Saved);
        }
        WorkspacePreview::setEnabledForTest(true);
        AppSettings settings(path);
        settings.load();
        ContainerWorkspaceStore store(settings);
        QVERIFY(store.load().ok);
        QCOMPARE(store.workspaceKey(), QStringLiteral("ContainerWorkspacePreview"));
        QCOMPARE(storedGeometry(store, QStringLiteral("a")), saved);
        QWidget dock;
        dock.resize(500, 700);
        ContainerContentRegistry registry;
        ContainerManager manager(&dock, nullptr);
        manager.setWorkspaceAdapter(&store, &registry);
        manager.restoreState();
        manager.saveState();
        ContainerWidget* a = manager.container(QStringLiteral("a"));
        QVERIFY(a);
        QVERIFY2(dock.rect().contains(a->geometry()), "shown inside the narrower pane");
        QCOMPARE(storedGeometry(store, QStringLiteral("a")), saved);
        if (settings.contains(QStringLiteral("ContainerWorkspacePreview"))) {
            const DocumentResult decoded = ContainerDocumentCodec::decode(
                settings.value(QStringLiteral("ContainerWorkspacePreview")).toString().toUtf8());
            QVERIFY2(decoded.ok, qPrintable(decoded.error));
            QCOMPARE(decoded.document.containers.first().geometry, saved);
        }
    }

    // A profile captured live holds remembered places, not what a small
    // window is showing.
    void profileCapturedLiveHoldsRememberedPlaces()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("profile.settings")));
        ContainerWorkspaceStore store(settings);
        Rig rig(store);
        QVERIFY(rig.show());
        QCOMPARE(rig.manager->commitWorkspace(workspace({freeContainer(QStringLiteral("a"), kFirstRect),
                                                        freeContainer(QStringLiteral("b"), kSecondRect)}), 0)
                     .status,
                 CommitStatus::Saved);
        QVERIFY(rig.settleCapture());
        QVERIFY(rig.resizePane(kSmallPaneSize));
        rig.manager->updateDockedPositions(rig.pane->width(), rig.pane->height());
        QVERIFY(rig.shown(QStringLiteral("b")) != kSecondRect);
        WorkspaceProfiles profiles(settings, rig.manager.get());
        QVERIFY(profiles.load().ok());
        QVERIFY(profiles.save().ok());
        const WorkspaceProfile* active = profiles.profile(profiles.activeId());
        QVERIFY(active);
        QCOMPARE(active->workspace.containers.size(), 2);
        QCOMPARE(active->workspace.containers[0].geometry, kFirstRect);
        QCOMPARE(active->workspace.containers[1].geometry, kSecondRect);
    }
};

QTEST_MAIN(TstContainerRememberedPlace)
#include "tst_container_remembered_place.moc"
