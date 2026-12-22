// no-port-check: AetherSDR-derived NereusSDR file. Pan layout manager
// (5-template QSplitter tree, active-pan tracking, float-pan signal) is
// adapted structurally from AetherSDR src/gui/PanadapterStack.{h,cpp}
// [@0cd4559]. Registered in
// docs/attribution/aethersdr-reconciliation.md.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/gui/PanadapterStack.cpp  (NereusSDR)
// =================================================================
//
// Ported (structurally) from AetherSDR src/gui/PanadapterStack.{h,cpp}
// [@0cd4559].
//   Copyright (C) 2024-2026  Jeremy (KK7GWY) / AetherSDR contributors
//       per https://github.com/ten9876/AetherSDR (GPLv3; see LICENSE
//       and About dialog for the live contributor list)
//
// See PanadapterStack.h for full Modification history (NereusSDR).
// =================================================================

#include "gui/PanadapterStack.h"
#include "gui/PanadapterApplet.h"
#include "gui/PanFloatingWindow.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/SpectrumWidget.h"
#include "core/AppSettings.h"
#include "core/LogCategories.h"
#include <QLayout>
#include <QVBoxLayout>
#include <QSplitter>
#include <QSplitterHandle>
#include <QPainter>
#include <QCoreApplication>
#include <QEvent>
#include <QTimer>
#include <QWindow>
#include <QSet>
#include <QStringList>

namespace NereusSDR {

namespace {

// A splitter handle that is thin to look at and thick to grab.
//
// QSplitter gives the handle rect both jobs at once: whatever width the
// handle has is both what gets painted and what the mouse must hit. The pan
// handles were left at the style metric, so the operator was aiming at a
// couple of physical millimetres of unpainted gap. Widening the handle alone
// would have traded that for a fat empty channel between pans, so the extra
// width is spent on hit area and the paint stays a hairline.
//
// Colours are the existing divider tokens (StyleConstants kBorderSubtle
// "#203040" is what MainWindow's own splitter already uses,
// MainWindow.cpp:2587), so a docked stack looks the same as before this
// change at rest. Hover is the only new visual state, and it exists to
// answer the other half of the bench complaint -- not just "hard to hit"
// but hard to find, since an unpainted gap gives no feedback that the
// pointer is on target.
class PanSplitterHandle : public QSplitterHandle {
public:
    PanSplitterHandle(Qt::Orientation orientation, QSplitter* parent)
        : QSplitterHandle(orientation, parent)
    {
        setAttribute(Qt::WA_Hover);
    }

protected:
    void enterEvent(QEnterEvent* event) override
    {
        m_hovered = true;
        update();
        QSplitterHandle::enterEvent(event);
    }

    void leaveEvent(QEvent* event) override
    {
        m_hovered = false;
        update();
        QSplitterHandle::leaveEvent(event);
    }

    void paintEvent(QPaintEvent* event) override
    {
        QPainter p(this);
        const QRect r = rect();
        // Workspace preview: roleColour() returns the legacy colour with
        // the switch off.
        const QColor line = m_hovered
            ? WorkspacePreview::roleColour(QColor(0x3d, 0x6f, 0xa0), "accent")
            : WorkspacePreview::roleColour(QColor(0x20, 0x30, 0x40), "border-subtle");
        // Hairline at rest, three logical px under the pointer. Centred in
        // the grab rect so the painted divider sits where the operator's eye
        // says the boundary is, whatever the surrounding hit area costs.
        const int thickness = m_hovered ? 3 : 1;
        if (orientation() == Qt::Horizontal) {
            // Horizontal splitter -> vertical handle -> vertical line.
            const int x = r.center().x() - thickness / 2;
            p.fillRect(QRect(x, r.top(), thickness, r.height()), line);
        } else {
            const int y = r.center().y() - thickness / 2;
            p.fillRect(QRect(r.left(), y, r.width(), thickness), line);
        }
        Q_UNUSED(event);
    }

private:
    bool m_hovered {false};
};

// QSplitter only exposes handle construction through a virtual, so the
// custom handle needs a QSplitter subclass to hand it out.
class PanSplitter : public QSplitter {
public:
    PanSplitter(Qt::Orientation orientation, QWidget* parent)
        : QSplitter(orientation, parent) {}

protected:
    QSplitterHandle* createHandle() override
    {
        return new PanSplitterHandle(orientation(), this);
    }
};

// Whether this pan was floating when the session ended, beside its
// FloatingPan_<id>_Geometry. Set when the pan floats and cleared only when the
// operator or a layout brings it back: quitting with a pan floating is the
// ordinary way to end a session, and neither the quit's close sweep
// (PanFloatingWindow::closeEvent) nor prepareShutdown comes through here.
static void rememberPanFloating(const QString& panId, bool floating)
{
    AppSettings::instance().setValue(QStringLiteral("FloatingPan_%1_Floating").arg(panId),
                                     floating ? QStringLiteral("True") : QStringLiteral("False"));
}

// Re-realize a SpectrumWidget's render context against whatever window it
// now lives in.
//
// From AetherSDR src/gui/PanadapterStack.cpp:22-43 [@1e0718ad].
//
// Must run AFTER the reparent and AFTER the new window is mapped, and must
// NOT re-send WindowAboutToChangeInternal -- that goes out once, before the
// move (SpectrumWidget::prepareForTopLevelChange).
//
// Off macOS the pipelines alone are enough; on macOS the widget owns a native
// NSView whose CAMetalLayer belongs to the old window, so the QWindow is
// destroyed and the native leaf re-realized with its ancestor isolation
// intact. The trailing update() is a belt-and-braces repaint for the case
// where the first frame lands before the layer is fully attached.
// ONLY for a widget whose TOP-LEVEL WINDOW changed -- the pan being floated,
// or the pan coming back from a floating window. Never for a pan that merely
// got reparented inside the same window by a splitter rebuild, and never for
// a pan that did not move at all.
//
// Bench 2026-08-08, second report: "the pop out renders now but the main
// window stops when popped out; when popped back in the top pan renders again
// and the bottom one stops". The pattern is that whichever pan did NOT move
// is the one that dies -- because an earlier revision ran this over every
// docked pan. Destroying the QWindow of a native child whose parent window
// never changed tears down a live Metal layer that nothing re-creates: the
// pan keeps its render context by every measure Qt reports (no "No QRhi" is
// ever logged) and simply stops producing frames.
//
// AetherSDR applies it to exactly the same set -- the `rebound` list of
// widgets that came out of a floating window, PanadapterStack.cpp:503-515
// [@1e0718ad] -- and to nothing else.
//
// `wantVisible` is passed in rather than read off isVisible(): the float and
// dock paths hide the widget before the reparent, and a widget hidden
// explicitly is NOT un-hidden by showing its parent, so reading its own
// visibility would leave it hidden forever.
static void refreshAfterTopLevelChange(NereusSDR::SpectrumWidget* sw,
                                       bool wantVisible)
{
    if (!sw) { return; }
#if defined(Q_OS_MAC) && defined(NEREUS_GPU_SPECTRUM)
    sw->hide();
    sw->resetGpuResources();
    if (QWindow* windowHandle = sw->windowHandle()) {
        windowHandle->destroy();
    }
    sw->applyIntelDetachedPresentFormat();
    sw->applyNativeWindowIsolationPolicy();
    if (wantVisible) {
        sw->show();
    }
    QTimer::singleShot(50, sw, [sw]() { sw->update(); });
#else
    sw->resetGpuResources();
    if (wantVisible) { sw->show(); }
#endif
}

}  // namespace

QSplitter* PanadapterStack::makeSplitter(Qt::Orientation orientation,
                                         QWidget* parent)
{
    auto* s = new PanSplitter(orientation, parent);
    s->setHandleWidth(kSplitterHandleWidth);
    // A collapsible child lets a drag past the end swallow a pan whole,
    // leaving nothing to grab to bring it back. AetherSDR sets the same on
    // every pan splitter it builds (PanadapterStack.cpp:87 [@1e0718ad]).
    s->setChildrenCollapsible(false);
    return s;
}

PanadapterStack::PanadapterStack(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_rootSplitter = makeSplitter(Qt::Vertical, this);
    layout->addWidget(m_rootSplitter);

    m_hiddenGrace = new QTimer(this);
    m_hiddenGrace->setSingleShot(true);
    m_hiddenGrace->setInterval(kHiddenGraceMs);
    connect(m_hiddenGrace, &QTimer::timeout, this, &PanadapterStack::publishHidden);

    addPanadapter(QStringLiteral("pan-0"));
}

PanadapterStack::~PanadapterStack()
{
    prepareShutdown();
}

PanadapterApplet* PanadapterStack::addPanadapter(const QString& panId)
{
    if (m_pans.contains(panId)) {
        return m_pans[panId];
    }
    auto* applet = new PanadapterApplet(panId, this);
    m_pans[panId] = applet;
    // Phase 3: shown until proven hidden, so a pan made before the console
    // is on screen does not release its feed.
    m_shown.insert(panId, true);
    applet->installEventFilter(this);
    // A borrower that dies without reclaimPanadapter takes the applet with it
    // as a child. Forget it then, so nothing here dereferences a dead pan
    // (prepareShutdown would delete it a second time). A PanadapterSlot
    // reclaims in its destructor, so this is the guard, not the path.
    connect(applet, &QObject::destroyed, this, [this, panId, applet] {
        if (m_pans.value(panId) == applet) {
            m_pans.remove(panId);
            m_lent.remove(panId);
            m_shown.remove(panId);
            m_pendingRealize.remove(panId);
            if (m_activePanId == panId) { m_activePanId.clear(); }
        }
    });
    if (m_activePanId.isEmpty()) { setActivePan(panId); }
    if (m_pans.size() == 1) {
        m_rootSplitter->addWidget(applet);
    }
    emit countChanged(m_pans.size());
    // A container slot restored before the radio made this pan is waiting.
    emit lendingChanged();
    return applet;
}

void PanadapterStack::removePanadapter(const QString& panId)
{
    auto* applet = m_pans.take(panId);
    if (!applet) { return; }
    // The borrower's layout drops the applet when it is deleted below; the
    // host learns through lendingChanged and shows its placeholder.
    m_lent.remove(panId);
    m_shown.remove(panId);
    m_pendingRealize.remove(panId);
    applet->removeEventFilter(this);
    // From AetherSDR src/gui/PanadapterStack.cpp:241-249 [@0dea0dd7].
    // Close floating window if this pan is floating
    if (auto* fw = m_floating.take(panId)) {
        fw->saveWindowGeometry();
        rememberPanFloating(panId, false);
        // Don't takeApplet — the applet will be deleted below
        // just disconnect and hide the window
        QObject::disconnect(fw, &PanFloatingWindow::dockRequested,
                            this, &PanadapterStack::dockPanadapter);
        QObject::disconnect(applet, &PanadapterApplet::dockRequested, this, nullptr);
        retireFloatingWindow(fw, applet);
    }
    m_retiringPans.append(applet);
    connect(applet, &QObject::destroyed, this, [this] {
        m_retiringPans.removeIf([](const auto& pan) { return pan.isNull(); });
    });
    applet->deleteLater();

    // R1 Task 7 fix round 1 (coordinator spec review, finding 2): announce
    // the removal before the bookkeeping below so a listener can drop
    // panId from its own state (e.g. FftTopology) using the exact id this
    // pan was known by, regardless of whether it also happened to be the
    // active pan.
    emit panRetired(panId);

    // Re-seat the active id if it named the pan just destroyed. activePanId()
    // feeds "Add slice on active pan" (Ctrl+R), "Float active pan..." and
    // rebuildFftRouting's last-resort pan resolution, so a stale id points all
    // three at a pan that no longer exists. Nothing would ever repair it:
    // setActivePan's only caller is guarded on m_activePanId.isEmpty(), so a
    // stale NON-empty id is permanent.
    //
    // Clearing on the last removal is what re-arms that guard, so the next
    // pan created becomes active. Untouched when some other pan was removed --
    // re-seating on every removal would move the operator's working pan out
    // from under them.
    //
    // m_pans is a QMap, so constBegin() is the lowest surviving pan id rather
    // than an arbitrary one -- "pan-0" before "pan-1". Deterministic on
    // purpose: which pan Ctrl+R targets after a close should not depend on
    // hash ordering.
    if (m_activePanId == panId) {
        setActivePan(m_pans.isEmpty() ? QString() : m_pans.constBegin().key());
    }

    emit countChanged(m_pans.size());
    emit lendingChanged();
}

void PanadapterStack::removeAll() { /* TODO Task 5 */ }

void PanadapterStack::applyLayout(const QString& layoutId, const QStringList& panIds)
{
    // Pans that were floating have just come back from a DIFFERENT top-level
    // window, so their render contexts have to be rebuilt rather than merely
    // re-shown. Every other applet keeps its top-level across this rebuild
    // and must be left alone.
    const auto returnedFromFloat = dockAllFloatingPans();
    // A layout change is the operator's. MainWindow floats again any pan a
    // grown layout keeps out (floatPanadapter sets this back).
    for (const QPointer<PanadapterApplet>& applet : returnedFromFloat) {
        if (applet) { rememberPanFloating(applet->panId(), false); }
    }
    // Detach before retiring orphans, as before; rebuildSplitters clears
    // again, which costs one empty splitter.
    clearSplitters();

    // Retire orphan pans not referenced by the new layout. Without this,
    // switching from a layout that uses "pan-0" to one keyed on different ids
    // (e.g. "p0..p3" in 2x2 tests) would leak the prior pans into m_pans and
    // distort count(). NereusSDR-specific addition; AetherSDR's layout swap
    // assumes the caller passes the canonical id set.
    const QSet<QString> wanted(panIds.constBegin(), panIds.constEnd());
    const QList<QString> existing = m_pans.keys();
    for (const QString& id : existing) {
        if (!wanted.contains(id)) {
            removePanadapter(id);
        }
    }

    rebuildSplitters(layoutId, panIds);

    // Deferred a tick so the rebuilt splitter tree is laid out and mapped
    // before the render context is re-created against it.
    if (!returnedFromFloat.isEmpty()) {
        QTimer::singleShot(0, this, [this, returnedFromFloat]() {
            refreshReturnedFromFloat(returnedFromFloat);
        });
    }
}

PanadapterApplet* PanadapterStack::panadapter(const QString& id) const { return m_pans.value(id, nullptr); }
QList<PanadapterApplet*> PanadapterStack::allApplets() const { return m_pans.values(); }
SpectrumWidget* PanadapterStack::spectrum(const QString& panId) const
{
    PanadapterApplet* applet = m_pans.value(panId, nullptr);
    return applet ? applet->spectrumWidget() : nullptr;
}
void PanadapterStack::setActivePan(const QString& id) { if (m_activePanId != id) { m_activePanId = id; emit activePanChanged(id); } }

// The writer PanadapterApplet::activeSliceIndex() never had after its one-shot
// seed in addSlice. See the header for the bench defect this closes.
//
// The scan is over single-digit pan counts on a user action, and it asks each
// pan the one question that matters -- do you host this slice -- rather than
// resolving through SliceModel::panKey(). panKey is the authoritative binding
// for WHERE a slice belongs, but associatedSlices() is what
// MainWindow::sliceForPan actually reads back, so keying off the same set is
// what makes the pan's answer and this function's answer agree. Every pan that
// lists the slice is updated rather than the first one found: if two ever
// disagree, moving both is the state the operator can act on, where stopping
// at the first would leave a pan silently tuning something else.
void PanadapterStack::setActiveSliceOnHostingPan(int sliceId)
{
    const QList<PanadapterApplet*> pans = allApplets();
    for (PanadapterApplet* applet : pans) {
        if (!applet) { continue; }
        if (!applet->associatedSlices().contains(sliceId)) { continue; }
        applet->setActiveSliceIndex(sliceId);
    }
}

// Keeps associatedSlices() honest across a pan change. See the header.
void PanadapterStack::moveSliceToPan(int sliceId, const QString& destPanId)
{
    PanadapterApplet* dest = m_pans.value(destPanId, nullptr);
    if (!dest) { return; }

    const QList<PanadapterApplet*> pans = allApplets();
    for (PanadapterApplet* applet : pans) {
        if (!applet || applet == dest) { continue; }
        applet->removeSlice(sliceId);
    }
    dest->addSlice(sliceId);
}

// Detach a pan into its own top-level window.
//
// Bench report 2026-08-08: the popped-out pan painted exactly one frame and
// then logged "QRhiWidget: No QRhi" at the display-timer rate forever, i.e.
// a live-looking but frozen panadapter. The previous implementation's
// hide/show cycle acted on the APPLET, and hiding a parent does not make a
// QRhiWidget release its render context, so nothing here ever told the
// SpectrumWidget its window had changed. The three-call teardown below is
// what actually does that, ported from AetherSDR, which hit and fixed the
// same defect on the same widget class.
//
// From AetherSDR src/gui/PanadapterStack.cpp:785-831 [@1e0718ad].
void PanadapterStack::floatPanadapter(const QString& panId)
{
    auto* applet = m_pans.value(panId, nullptr);
    // A lent pan lives in its container; it has one place at a time (plan D2).
    if (!applet || m_floating.contains(panId) || m_lent.contains(panId)) { return; }

    // Release the GPU resources BEFORE the reparent, while the widget still
    // belongs to the window that owns them.
    SpectrumWidget* sw = applet->spectrumWidget();
    if (sw && !m_pendingRealize.contains(panId)) {
        sw->hide();
        sw->prepareForTopLevelChange();
        sw->resetGpuResources();
    }
    m_pendingRealize.insert(panId);

    // Parented to the main window: Qt::Window still makes this top-level (so
    // it can go to a second monitor), and the parent only buys z-order above
    // the console plus destruction with it.
    auto* floater = new PanFloatingWindow(window());
    floater->adoptApplet(applet);       // straight from splitter to window
    applet->setFloatingState(true);     // title strip + Dock button appear
    m_floating[panId] = floater;
    rememberPanFloating(panId, true);

    // Both ways back -- the window's close box and the strip's Dock button --
    // land on the same slot, so they cannot drift apart.
    connect(floater, &PanFloatingWindow::dockRequested,
            this, &PanadapterStack::dockPanadapter);
    connect(applet, &PanadapterApplet::dockRequested,
            this, &PanadapterStack::dockPanadapter, Qt::UniqueConnection);

    floater->restoreWindowGeometry();
    floater->show();
    floater->raise();

    // Deferred a tick so the new window is mapped and Metal is bound to the
    // new NSView before the first render. Showing before the reset can drive
    // render() against a stale surface.
    // Only the floated widget. The pans left behind keep the same top-level
    // and the same splitter -- QSplitter just drops a child and resizes the
    // rest -- so touching them is what used to kill them.
    const QPointer<PanadapterApplet> pendingApplet(applet);
    const QPointer<PanFloatingWindow> pendingWindow(floater);
    Q_UNUSED(pendingWindow);
    QTimer::singleShot(0, this, [this, pendingApplet]() { realizePending(pendingApplet); });
}

// Bring a floated pan back into the splitter tree.
//
// From AetherSDR src/gui/PanadapterStack.cpp:833-860 [@1e0718ad] — same
// teardown-before-reparent order as the float path, for the same reason.
void PanadapterStack::dockPanadapter(const QString& panId)
{
    PanFloatingWindow* floater = m_floating.take(panId);
    if (!floater) { return; }

    floater->saveWindowGeometry();
    rememberPanFloating(panId, false);

    PanadapterApplet* applet = floater->applet();
    SpectrumWidget* sw = applet ? applet->spectrumWidget() : nullptr;
    if (sw && !m_pendingRealize.contains(panId)) {
        sw->hide();
        sw->prepareForTopLevelChange();
        sw->resetGpuResources();
    }
    if (applet) {
        m_pendingRealize.insert(panId);
        applet->setFloatingState(false);
    }

    // Drop our connections before the teardown so a close-driven dock cannot
    // re-enter this slot while it is running.
    QObject::disconnect(floater, nullptr, this, nullptr);
    if (applet) { QObject::disconnect(applet, &PanadapterApplet::dockRequested,
                                      this, nullptr); }

    // Reparent straight onto the stack, never through nullptr, then let
    // applyLayout put it back in the splitter tree.
    floater->takeApplet(this);
    retireFloatingWindow(floater, applet);

    // This pan is already out of m_floating (taken at the top), so
    // applyLayout's own dockAllFloatingPans finds nothing and schedules
    // nothing for it -- the refresh has to be named here. Exactly one pass,
    // over exactly the one widget whose top-level changed.
    const QPointer<PanadapterApplet> pendingApplet(applet);
    applyLayout(m_currentLayoutId, m_pans.keys());

    QTimer::singleShot(0, this, [this, pendingApplet]() {
        refreshReturnedFromFloat({pendingApplet});
    });
}

// Slice control plan Task 16 (ruling U2): a slice selected in a floating
// pan brings that window forward. The pan stays where it is.
bool PanadapterStack::raiseFloatingPan(const QString& panId)
{
    PanFloatingWindow* floater = m_floating.value(panId, nullptr);
    if (!floater) { return false; }
    if (floater->isMinimized()) {
        floater->showNormal();
    } else {
        floater->show();
    }
    floater->raise();
    floater->activateWindow();
    return true;
}

// Re-realize only the pans that just came back from a floating window.
//
// Everything else in the tree kept its top-level, so it needs nothing: a
// plain layout swap moved applets between splitters long before any of this
// and never needed a GPU touch.
void PanadapterStack::refreshReturnedFromFloat(const QList<QPointer<PanadapterApplet>>& applets)
{
    for (const QPointer<PanadapterApplet>& applet : applets) {
        realizePending(applet);
    }
}

// Re-realize a pan whose render context was released for a move, in whatever
// window it is in NOW. Pan container plan, bench report 2026-12-04: a pan
// coming back from a popped-out container was released and hidden, and
// within the same tick lent again to a container in the console. The
// refresh queued for its return then skipped it (it was lent), and the lend
// -- a move inside one window -- queued none, so the spectrum stayed hidden
// with no render context: a black panadapter. m_pendingRealize records the
// release itself, so whichever deferred refresh runs first rebuilds it once,
// wherever the pan landed, and every later one finds nothing to do.
void PanadapterStack::realizePending(const QPointer<PanadapterApplet>& applet)
{
    if (!applet || m_shutdownPrepared || m_pans.value(applet->panId()) != applet) { return; }
    if (!m_pendingRealize.remove(applet->panId())) { return; }
    QWidget* host = applet->window();
    applet->retargetDetachedSpectrum(host);
    refreshAfterTopLevelChange(applet->spectrumWidget(), /*wantVisible=*/true);
    applet->retargetDetachedSpectrum(host);
}

// Build the splitter tree for `layoutId` from the pans in m_pans.
//
// Split out of applyLayout (pan container plan phase 1) so that lending and
// reclaiming a pan can re-flow the docked pans WITHOUT applyLayout's
// dockAllFloatingPans: taking one pan into a container must not pull every
// other floating pan back into the console.
//
// A pan that is lent or floating has no place in the tree. Templates keep
// their shape with whatever pans are left; a row splitter that would be left
// with no pans is not added, so it cannot hold empty space.
void PanadapterStack::rebuildSplitters(const QString& layoutId, const QStringList& panIds)
{
    clearSplitters();
    m_currentLayoutId = layoutId;

    // addPanadapter for every id, placed or not: it is what creates a pan the
    // layout names for the first time, and a lent pan must still exist.
    auto put = [this](QSplitter* splitter, const QString& id) {
        PanadapterApplet* applet = addPanadapter(id);
        if (m_lent.contains(id) || m_floating.contains(id)) { return; }
        splitter->addWidget(applet);
        applet->show();
    };
    auto addRow = [this](QSplitter* row) {
        if (row->count() > 0) {
            m_rootSplitter->addWidget(row);
        } else {
            // Now, not deleteLater: it is a child of the root, and QSplitter
            // takes child widgets in as items, so a deferred delete would
            // hold empty space until the next event loop pass. It has no
            // children and no pending work.
            delete row;
        }
    };

    if (layoutId == QStringLiteral("1") && !panIds.isEmpty()) {
        m_rootSplitter->setOrientation(Qt::Vertical);
        put(m_rootSplitter, panIds[0]);
    }
    else if (layoutId == QStringLiteral("2v") && panIds.size() >= 2) {
        m_rootSplitter->setOrientation(Qt::Vertical);
        put(m_rootSplitter, panIds[0]);
        put(m_rootSplitter, panIds[1]);
    }
    else if (layoutId == QStringLiteral("2h") && panIds.size() >= 2) {
        m_rootSplitter->setOrientation(Qt::Horizontal);
        put(m_rootSplitter, panIds[0]);
        put(m_rootSplitter, panIds[1]);
    }
    else if (layoutId == QStringLiteral("12h") && panIds.size() >= 3) {
        m_rootSplitter->setOrientation(Qt::Vertical);
        put(m_rootSplitter, panIds[0]);
        const bool topPlaced = m_rootSplitter->count() > 0;

        auto* bottomSplitter = makeSplitter(Qt::Horizontal, m_rootSplitter);
        put(bottomSplitter, panIds[1]);
        put(bottomSplitter, panIds[2]);
        addRow(bottomSplitter);

        // wide top gets 2x weight -- only while both rows are there.
        if (topPlaced && m_rootSplitter->count() == 2) {
            m_rootSplitter->setStretchFactor(0, 2);
            m_rootSplitter->setStretchFactor(1, 1);
        }
    }
    else if (layoutId == QStringLiteral("2x2") && panIds.size() >= 4) {
        m_rootSplitter->setOrientation(Qt::Vertical);

        auto* topRow = makeSplitter(Qt::Horizontal, m_rootSplitter);
        put(topRow, panIds[0]);
        put(topRow, panIds[1]);

        auto* bottomRow = makeSplitter(Qt::Horizontal, m_rootSplitter);
        put(bottomRow, panIds[2]);
        put(bottomRow, panIds[3]);

        addRow(topRow);
        addRow(bottomRow);
    }
    else if (layoutId == QStringLiteral("2h1") && panIds.size() >= 3) {
        m_rootSplitter->setOrientation(Qt::Vertical);

        auto* topRow = makeSplitter(Qt::Horizontal, m_rootSplitter);
        put(topRow, panIds[0]);
        put(topRow, panIds[1]);
        addRow(topRow);

        put(m_rootSplitter, panIds[2]);
    }
    else if (layoutId == QStringLiteral("3v") && panIds.size() >= 3) {
        m_rootSplitter->setOrientation(Qt::Vertical);
        for (int i = 0; i < 3; ++i) {
            put(m_rootSplitter, panIds[i]);
        }
    }
    else if (layoutId == QStringLiteral("4v") && panIds.size() >= 4) {
        m_rootSplitter->setOrientation(Qt::Vertical);
        for (int i = 0; i < 4; ++i) {
            put(m_rootSplitter, panIds[i]);
        }
    }
    else if (layoutId == QStringLiteral("3h2") && panIds.size() >= 5) {
        m_rootSplitter->setOrientation(Qt::Vertical);

        auto* topRow = makeSplitter(Qt::Horizontal, m_rootSplitter);
        for (int i = 0; i < 3; ++i) {
            put(topRow, panIds[i]);
        }
        addRow(topRow);

        auto* bottomRow = makeSplitter(Qt::Horizontal, m_rootSplitter);
        for (int i = 3; i < 5; ++i) {
            put(bottomRow, panIds[i]);
        }
        addRow(bottomRow);
    }
}

bool PanadapterStack::lendPanadapter(const QString& panId, QWidget* host)
{
    PanadapterApplet* applet = m_pans.value(panId, nullptr);
    if (m_shutdownPrepared || m_closing || !applet || !host || !host->layout()
        || m_lent.contains(panId)) {
        return false;
    }
    // One place at a time (plan D2): a floating pan comes home first, through
    // the tested dock path, and is then lent from the console like any other.
    if (m_floating.contains(panId)) {
        dockPanadapter(panId);
    }

    // Same order as floatPanadapter: release the GPU while the widget still
    // belongs to the window that owns it. Only when the window changes -- a
    // native child moved inside one window needs nothing, and the splitter
    // rebuilds already rely on that.
    // A pan whose context is already released (a return or dock a moment ago
    // whose refresh has not run) is not released again -- a second
    // WindowAboutToChangeInternal is the crash PanadapterApplet notes -- but
    // it is rebuilt here, wherever it lands.
    const bool windowChanges = host->window() != applet->window();
    SpectrumWidget* sw = applet->spectrumWidget();
    if (windowChanges && sw && !m_pendingRealize.contains(panId)) {
        sw->hide();
        sw->prepareForTopLevelChange();
        sw->resetGpuResources();
    }
    if (windowChanges) { m_pendingRealize.insert(panId); }
    applet->setFloatingState(false);
    m_lent.insert(panId, host);
    qCInfo(lcSpectrum).noquote() << "Pan" << panId << "moves into a container"
                                 << (windowChanges ? "in another window" : "in the console");

    // Straight from the splitter into the host's layout, never through
    // nullptr (see PanFloatingWindow::adoptApplet for why).
    host->layout()->addWidget(applet);
    applet->show();

    rebuildSplitters(m_currentLayoutId, m_pans.keys());

    if (m_pendingRealize.contains(panId)) {
        const QPointer<PanadapterApplet> pendingApplet(applet);
        QTimer::singleShot(0, this, [this, pendingApplet]() { realizePending(pendingApplet); });
    }
    emit lendingChanged();
    return true;
}

void PanadapterStack::reclaimPanadapter(const QString& panId, QWidget* host)
{
    if (!host || !m_lent.contains(panId) || m_lent.value(panId) != host) { return; }
    m_lent.remove(panId);

    PanadapterApplet* applet = m_pans.value(panId, nullptr);
    if (!applet || m_shutdownPrepared) {
        emit lendingChanged();
        return;
    }
    if (m_closing) {
        // Retire in place, the way prepareShutdown retires every pan: the
        // render context goes while the borrower's window still owns it.
        m_pans.remove(panId);
        m_shown.remove(panId);
        m_pendingRealize.remove(panId);
        if (m_activePanId == panId) { m_activePanId.clear(); }
        if (SpectrumWidget* sw = applet->spectrumWidget()) {
            sw->prepareForShutdown();
        }
        delete applet;
        return;
    }

    const bool windowChanges = applet->window() != window();
    SpectrumWidget* sw = applet->spectrumWidget();
    if (windowChanges && sw && !m_pendingRealize.contains(panId)) {
        sw->hide();
        sw->prepareForTopLevelChange();
        sw->resetGpuResources();
    }
    if (windowChanges) { m_pendingRealize.insert(panId); }
    qCInfo(lcSpectrum).noquote() << "Pan" << panId << "returns to the main pan area"
                                 << (windowChanges ? "from another window" : "");
    if (QLayout* hostLayout = host->layout()) {
        hostLayout->removeWidget(applet);
    }
    // Straight onto the stack, never through nullptr.
    applet->setParent(this);
    applet->hide();

    rebuildSplitters(m_currentLayoutId, m_pans.keys());

    if (m_pendingRealize.contains(panId)) {
        const QPointer<PanadapterApplet> pendingApplet(applet);
        QTimer::singleShot(0, this, [this, pendingApplet]() { realizePending(pendingApplet); });
    }
    emit lendingChanged();
}

void PanadapterStack::saveFloatingGeometry()
{
    for (auto it = m_floating.cbegin(); it != m_floating.cend(); ++it) {
        if (PanFloatingWindow* floater = it.value()) {
            floater->saveWindowGeometry();
        }
    }
}

void PanadapterStack::retireFloatingWindow(PanFloatingWindow* window,
                                          PanadapterApplet* applet)
{
    window->hide();
    m_retiringWindows.append(window);
    connect(window, &QObject::destroyed, this, [this] {
        m_retiringWindows.removeIf([](const auto& owner) { return owner.isNull(); });
    });
#ifdef NEREUS_GPU_SPECTRUM
    if (SpectrumWidget* sw = applet ? applet->spectrumWidget() : nullptr) {
        // QRhiWidget retains its outgoing QRhi pointer until the first render
        // in the new window. Keep that owner alive even if the pan is hidden
        // or removed before rendering, so its destructor can deregister safely.
        if (sw->window() != window) {
            connect(sw, &QRhiWidget::frameSubmitted, window, &QObject::deleteLater,
                    Qt::SingleShotConnection);
            // Without a usable QRhi (no GPU, or the offscreen platform) the
            // widget never submits a frame; Qt emits renderFailed instead.
            // QRhiWidget::paintEvent emits it only after ensureRhi() has
            // replaced the outgoing pointer with the new window's QRhi, which
            // is null, and WindowAboutToChangeInternal already removed the
            // cleanup callback from the outgoing QRhi. The widget then holds
            // nothing of this window, so the window can go. On a working GPU
            // path renderFailed does not fire and frameSubmitted still decides.
            connect(sw, &QRhiWidget::renderFailed, window, &QObject::deleteLater,
                    Qt::SingleShotConnection);
        }
        connect(sw, &QObject::destroyed, window, &QObject::deleteLater);
        return;
    }
#else
    Q_UNUSED(applet);
#endif
    window->deleteLater();
}

// Adapted from AetherSDR src/gui/PanadapterStack.cpp:1167-1221 [@0dea0dd7].
// Nereus has no canvas marker; restoreFloatingPans brings a floating pan back
// from FloatingPan_<id>_Floating. Retain its own geometry persistence and
// include outgoing windows held across an unfinished render-context transfer.
void PanadapterStack::prepareShutdown()
{
    if (m_shutdownPrepared) { return; }
    m_shutdownPrepared = true;
    saveFloatingGeometry();
    auto panes = m_retiringPans;
    m_retiringPans.clear();
    for (PanadapterApplet* applet : m_pans) { panes.append(applet); }
    m_pans.clear();
    m_lent.clear();
    m_shown.clear();
    m_pendingRealize.clear();
    if (m_hiddenGrace) { m_hiddenGrace->stop(); }
    m_activePanId.clear();
    // Explicitly delete docked applets so ~QRhiWidget() runs (and calls
    // removeCleanupCallback) while MainWindow's QRhi is still alive.
    // If we leave applets alive, Qt's destructor chain for QWidget destroys
    // the QRhi *before* ~QObject()::deleteChildren() deletes the child
    // SpectrumWidgets — QRhi::runCleanup() then fires against QRhiWidgetPrivate
    // objects that are still live but have internal Qt fields in a stale state
    // → crash at $0_cleanup +24 on exit (#2495 macOS).
    for (const QPointer<PanadapterApplet>& applet : panes) {
        if (!applet) { continue; }
        if (SpectrumWidget* sw = applet->spectrumWidget()) {
            sw->prepareForShutdown();
        }
        delete applet.data();
    }
    // All applets, including retired ones, are now gone. It is safe to destroy
    // both current floating owners and those retained across a pending move.
    auto windows = m_retiringWindows;
    m_retiringWindows.clear();
    for (PanFloatingWindow* window : m_floating) { windows.append(window); }
    m_floating.clear();
    for (const QPointer<PanFloatingWindow>& window : windows) {
        if (window) {
            QObject::disconnect(window, &PanFloatingWindow::dockRequested,
                                this, &PanadapterStack::dockPanadapter);
            delete window.data();
        }
    }
}

QList<QPointer<PanadapterApplet>> PanadapterStack::dockAllFloatingPans()
{
    QList<QPointer<PanadapterApplet>> returned;
    while (!m_floating.isEmpty()) {
        auto it = m_floating.begin();
        PanFloatingWindow* floater = it.value();
        m_floating.erase(it);
        if (!floater) { continue; }

        QObject::disconnect(floater, nullptr, this, nullptr);
        // Before anything else, because this path is also the destructor's,
        // and quitting with a pan still floating is the ordinary way to end a
        // session. dockPanadapter and the window's close box both save; this
        // one did not, so the last move or resize of the day was the one
        // guaranteed to be lost. Found by Codex on PR #318.
        floater->saveWindowGeometry();
        PanadapterApplet* applet = floater->applet();
        if (applet) {
            QObject::disconnect(applet, &PanadapterApplet::dockRequested,
                                this, nullptr);
            // Same teardown-before-reparent order as dockPanadapter. This
            // path also runs from the destructor, where the applets are about
            // to die anyway, but releasing the GPU resources while the widget
            // still has its owning window is what keeps that orderly.
            SpectrumWidget* sw = applet->spectrumWidget();
            if (sw && !m_pendingRealize.contains(applet->panId())) {
                sw->hide();
                sw->prepareForTopLevelChange();
                sw->resetGpuResources();
            }
            m_pendingRealize.insert(applet->panId());
            applet->setFloatingState(false);
            floater->takeApplet(this);
            applet->hide();
            returned << applet;
        }
        retireFloatingWindow(floater, applet);
    }
    return returned;
}

void PanadapterStack::clearSplitters()
{
    // Detach all applets from the current splitter tree but do not delete them
    // (they live in m_pans and may be re-attached by the new layout).
    // A lent or floating pan lives in another widget; leave it there.
    for (auto it = m_pans.cbegin(); it != m_pans.cend(); ++it) {
        if (m_lent.contains(it.key()) || m_floating.contains(it.key())) { continue; }
        it.value()->setParent(this);
        it.value()->hide();
    }
    // Tear down the splitter tree and rebuild from scratch.
    if (m_rootSplitter) {
        layout()->removeWidget(m_rootSplitter);
        m_rootSplitter->deleteLater();
    }
    m_rootSplitter = makeSplitter(Qt::Vertical, this);
    layout()->addWidget(m_rootSplitter);
}

// Phase 3F Sub-Epic D Task 6: persist splitter geometry across launches.
// Storage layout: PanLayoutId + PanSplitter0Sizes (root) + PanSplitter1Sizes /
// PanSplitter2Sizes (the row splitters of 12h, 2h1, 2x2 and 3h2, in root order).
static constexpr int kMaxNestedSplitters = 2;

static QString nestedSplitterKey(int row)
{
    return QStringLiteral("PanSplitter%1Sizes").arg(row + 1);
}

void PanadapterStack::saveSplitterState()
{
    if (!m_rootSplitter) { return; }
    auto& s = AppSettings::instance();
    QStringList parts;
    const QList<int> sizes = m_rootSplitter->sizes();
    for (int sz : sizes) {
        parts << QString::number(sz);
    }
    s.setValue(QStringLiteral("PanSplitter0Sizes"), parts.join(QStringLiteral(",")));
    s.setValue(QStringLiteral("PanLayoutId"), m_currentLayoutId);

    // A row this layout does not have leaves no key behind for a later one.
    const QList<QSplitter*> rows = nestedSplitters();
    for (int row = 0; row < kMaxNestedSplitters; ++row) {
        if (row < rows.size()) {
            QStringList rowParts;
            const QList<int> rowSizes = rows.at(row)->sizes();
            for (int sz : rowSizes) {
                rowParts << QString::number(sz);
            }
            s.setValue(nestedSplitterKey(row), rowParts.join(QStringLiteral(",")));
        } else if (s.contains(nestedSplitterKey(row))) {
            s.remove(nestedSplitterKey(row));
        }
    }
}

void PanadapterStack::restoreSplitterState()
{
    if (!m_rootSplitter) { return; }
    auto& s = AppSettings::instance();
    const QString raw = s.value(QStringLiteral("PanSplitter0Sizes"), QString()).toString();
    if (!raw.isEmpty()) {
        QList<int> sizes;
        const QStringList parts = raw.split(QStringLiteral(","), Qt::SkipEmptyParts);
        for (const QString& part : parts) {
            sizes << part.toInt();
        }
        if (!sizes.isEmpty()) {
            m_rootSplitter->setSizes(sizes);
        }
    }

    // Each row, when what was saved fits it: a row saved with one of its pans
    // floating, or by another layout, keeps its default split.
    const QList<QSplitter*> rows = nestedSplitters();
    for (int row = 0; row < rows.size() && row < kMaxNestedSplitters; ++row) {
        QList<int> sizes;
        int total = 0;
        const QStringList parts = s.value(nestedSplitterKey(row), QString()).toString()
                                      .split(QStringLiteral(","), Qt::SkipEmptyParts);
        for (const QString& part : parts) {
            sizes << part.toInt();
            total += sizes.last();
        }
        if (sizes.size() == rows.at(row)->count() && total > 0) {
            rows.at(row)->setSizes(sizes);
        }
    }
}

QList<int> PanadapterStack::rootSplitterSizes() const
{
    if (!m_rootSplitter) { return {}; }
    return m_rootSplitter->sizes();
}

QList<QSplitter*> PanadapterStack::nestedSplitters() const
{
    QList<QSplitter*> rows;
    if (!m_rootSplitter) { return rows; }
    for (int i = 0; i < m_rootSplitter->count(); ++i) {
        if (auto* row = qobject_cast<QSplitter*>(m_rootSplitter->widget(i))) {
            rows << row;
        }
    }
    return rows;
}

QList<QList<int>> PanadapterStack::nestedSplitterSizes() const
{
    QList<QList<int>> sizes;
    const QList<QSplitter*> rows = nestedSplitters();
    for (const QSplitter* row : rows) {
        sizes << row->sizes();
    }
    return sizes;
}

void PanadapterStack::nestedSplitterSetSizesForTest(int row, const QList<int>& sizes)
{
    const QList<QSplitter*> rows = nestedSplitters();
    if (row >= 0 && row < rows.size()) {
        rows.at(row)->setSizes(sizes);
    }
}

void PanadapterStack::restoreFloatingPans()
{
    auto& s = AppSettings::instance();
    const QList<QString> ids = m_pans.keys();
    for (const QString& id : ids) {
        if (s.value(QStringLiteral("FloatingPan_%1_Floating").arg(id), QStringLiteral("False"))
                .toString() == QStringLiteral("True")) {
            floatPanadapter(id);
        }
    }
}

void PanadapterStack::rootSplitterSetSizesForTest(const QList<int>& sizes)
{
    if (m_rootSplitter) {
        m_rootSplitter->setSizes(sizes);
    }
}

// ── Phase 3: is each pan on screen anywhere (decision D4) ────────────────

void PanadapterStack::beginShutdown()
{
    m_closing = true;
    if (m_hiddenGrace) { m_hiddenGrace->stop(); }
}

bool PanadapterStack::isPanShown(const QString& panId) const
{
    return m_shown.value(panId, false);
}

bool PanadapterStack::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
    case QEvent::Show:
    case QEvent::Hide:
    case QEvent::ParentChange:
        if (!m_shutdownPrepared && qobject_cast<PanadapterApplet*>(watched)) {
            // Queued: a hide arrives in the middle of a reparent, before the
            // applet has reached the place it is going.
            QMetaObject::invokeMethod(this, &PanadapterStack::evaluateShown,
                                      Qt::QueuedConnection);
        }
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void PanadapterStack::evaluateShown()
{
    if (m_shutdownPrepared || m_closing) { return; }
    // Startup builds pans before the console is on screen; they are not
    // hidden, just not shown yet. Nothing is judged until it has been.
    if (!m_consoleEverShown) {
        if (!window()->isVisible()) { return; }
        m_consoleEverShown = true;
    }
    bool anyPendingHide = false;
    for (auto it = m_pans.cbegin(); it != m_pans.cend(); ++it) {
        const bool visible = it.value() && it.value()->isVisible();
        if (visible && !m_shown.value(it.key(), false)) {
            m_shown.insert(it.key(), true);
            qCInfo(lcSpectrum).noquote() << "Pan" << it.key() << "is shown again; its display resumes";
            emit panShownChanged(it.key(), true);
        } else if (!visible && m_shown.value(it.key(), false)) {
            anyPendingHide = true;
        }
    }
    // Restarted, not kept: the grace counts from the LAST change, so a pan
    // that flickers during a move is judged once things settle.
    if (anyPendingHide) {
        m_hiddenGrace->start();
    } else {
        m_hiddenGrace->stop();
    }
}

void PanadapterStack::publishHidden()
{
    if (m_shutdownPrepared || m_closing || !m_consoleEverShown) { return; }
    for (auto it = m_pans.cbegin(); it != m_pans.cend(); ++it) {
        const bool visible = it.value() && it.value()->isVisible();
        if (!visible && m_shown.value(it.key(), false)) {
            m_shown.insert(it.key(), false);
            qCInfo(lcSpectrum).noquote() << "Pan" << it.key() << "is shown nowhere; its display rests"
                                         << (m_lent.contains(it.key()) ? "(in a container)" : "(in the main pan area)");
            emit panShownChanged(it.key(), false);
        }
    }
}

void PanadapterStack::flushShownStateForTest()
{
    QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
    evaluateShown();
    m_hiddenGrace->stop();
    publishHidden();
}

} // namespace NereusSDR
