#pragma once

// =================================================================
// src/gui/containers/ContainerManager.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-17 - placeNewCanvasPanel: a panel new to a Blank Canvas draft
//                 is centred, then fitted clear of the others. Brian Sutton
//                 (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-13 - Per-meter ANAN menu and focused settings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-10 - Scale to Window, per workspace: free containers are shown
//                 scaled to fit the pane, proportions kept and centred, no
//                 smaller than half size; their content zooms with them.
//                 Places are still saved at the size they were laid out
//                 for. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
//   2026-12-10 - Copy to Workspace: the options menu lists the other
//                 workspace profiles and copies the container, whole, into
//                 one. Brian Sutton (W4KZO), AI-assisted via Claude Code /
//                 Opus 5.5.
//   2026-12-05 - Container borders: one workspace switch puts a light border
//                 on every container (colour chosen once), saved per
//                 profile. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-05 - Group selection and move in Arrange: Cmd/Shift-click a
//                 free container's header or draw a box on the canvas;
//                 dragging one selected container moves them all, kept on
//                 the canvas and snapped as one, saved once. Esc or a click
//                 on empty canvas clears. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-05 - Blank Canvas: no edge docking at all (JJ: remove it
//                 entirely). No Move to Edge in the container menu, and no
//                 edge or strip takes a drop while arranging. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-04 - setCanvasColor / canvasColor / canvasColorChanged: the
//                 Blank Canvas background, per workspace. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-04 - Pan container plan phase 2: WorkspaceArrangement::panAreaHidden,
//                 the Containers > Show Main Pan Area switch, per workspace.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-03 - A folded QRZ lookup is saved with the container and opened
//                 folded. The remembered place stays the expanded card.
//                 Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-12-02 - m_reconciledDocument: a commit that only shows or hides
//                 applets skips the container property pass (and its
//                 re-polish). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - clearItemHistory() reaches added S-meter dials. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - setTransmitting reaches widget content fade overlays;
//                 clearItemHistory() for a band change. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-25 - onSliceOpenChanged and onMainWindowStateChanged: Hide when
//                 slice not open and Minimizes, for every slice. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25 - setTransmitting also reaches the items that change on
//                 transmit. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - A good reload that ends a state refusing every save
//                 clears storageError(), so moves and resizes save again
//                 at once; RefusalShownByCaller lets a caller that shows a
//                 refusal in its own message box keep workspaceError (and
//                 its toast) quiet. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-16 - bringAppletOnScreen, hiddenByOwnFlags, keepWindowReachable
//                 and keepWindowsReachable: a floating window is shown where
//                 its header can be reached, and Containers > Hidden lists
//                 every container its own flags hide. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-12 - followContentHeight, refreshWindowSizeLimits and
//                 watchScreen. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-11 - windowIsHome's `restoring`: the header rule is for a place
//                 the app restores, never one the operator just dropped;
//                 m_documentSizing, sizesWindowDifferently. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-11 - headerReachable: a window is at home only where its
//                 header is on a screen. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-11 - m_documentScreen: reconcile moves a window only when a
//                 commit changed its place or monitor. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: nearestClearFreeRect, Return's
//                 fallback place. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: a popped-out container's home is
//                 recorded with the commit that makes it a window, and
//                 Return puts it back there (recordHomes, returnHome). A
//                 window made by an operator command is saved with the
//                 place and monitor it was given (screenForNewWindow).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: setArrangeHeld, arrangeHeld,
//                 arranging, containerDragActive and containerDragFinished
//                 for the Shift hold. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: no Reveal header mode
//                 (revealApplies, hideRevealHeaders). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: no Lock setting (lockApplies,
//                 clearLocks); edgeHandleTouchesLockedContainer is gone.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Windows remember their monitor and no two share a default
//                 spot: screens are read through a ScreenSource, a window
//                 whose monitor is absent is shown on the main window's
//                 screen with its remembered place left alone
//                 (screensChanged), and every default placement goes
//                 through defaultWindowRect. A layout saved with no pane
//                 size takes the pane's settled size for its anchor. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Containers keep the place the operator gave them: one
//                 remembered rect per container, changed only by an
//                 operator move (rememberOperatorGeometry) or a document
//                 commit and the only geometry saveState writes; free
//                 containers are shown from it once the pane has its size
//                 (placeFreeContainers). J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-08 - applyEdgeStripContentHints and
//                 scheduleEdgeStripContentHints: a strip's floor follows
//                 its containers' content minimum at once. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - geometryCommitPendingForTest, so tests wait on the
//                 geometry capture itself rather than a fixed time. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - A duplicated container is always shown, floating, next
//                 to its original (showDuplicate), in both looks. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Containers > Hidden reads hiddenItems() in both looks.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: hidden containers and entries are
//                 listed for Containers > Hidden and shown again where they
//                 were; a container whose entries are all hidden leaves the
//                 screen with them. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: the header source menu commits the
//                 container source as Container Settings does (and Active
//                 slice as rxSourceMode followSelectedRx); a following
//                 container's chip reads Active. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview review fixes: edge drag mode
//                 tracking. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: geometry capture suppression for
//                 workspace profile switches by J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-07 - Workspace preview only: four-edge strips, Move to Edge,
//                 Place Free, the edge drag preview and grid alignment by
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-07 - Workspace preview only: app-level Arrange mode by J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-04 — Track pending container placement by J.J. Boyd (KG4VCF),
//                 AI-assisted via OpenAI Codex.
//   2026-10-02 — Draft-only edits and inert cached previews by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 — Atomic container arrangement and reserved chrome by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 — Mixed container ownership, persistence and source routing by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
// =================================================================

/*  MeterManager.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

#include <QColor>
#include <QHash>
#include <QObject>
#include <QList>
#include <QMap>
#include <QSize>
#include <QPointer>
#include <QTimer>
#include <QSet>
#include <QScopedValueRollback>
#include "ContainerDocument.h"
#include "gui/NereusGuiExport.h"

#include <functional>
#include <optional>

class QScreen;
class QSplitter;
class QSplitterHandle;
class QWidget;

class QAbstractNativeEventFilter;
class QRubberBand;
class QShortcut;

namespace NereusSDR {

class ContainerWorkspaceStore;
class EdgeDockArea;
class ContainerContentRegistry;
class ContainerContentHost;
class GroupContainerHost;
class ContainerWidget;
class FloatingContainer;
class MeterItem;
class MeterPoller;
class MeterWidget;
class ScreenSource;
struct ScreenInfo;
enum class DockMode;

// Factory that materializes the inner content widget for a restored
// container. MainWindow registers one so that the panel container gets
// an AppletPanelWidget while user-created containers get a bare
// MeterWidget. If unset, ContainerManager defaults to a fresh
// MeterWidget — sufficient for unit tests and the common case.
using ContainerContentFactory =
    std::function<QWidget*(const QString& id, int rxSource)>;

class ContainerArrangeController;

class NEREUS_GUI_EXPORT ContainerManager : public QObject {
    Q_OBJECT

public:
    // The Thetis item-mapping version stamped on a helper container when it
    // is imported from its shipped .dat. A container carrying this version is
    // never re-imported, so operator edits (and a layout loaded into the
    // container from a file) survive restarts. ContainerSettingsDialog stamps
    // it again when a container file is loaded into a helper container.
    static constexpr int kHelperThetisLayoutVersion = 48;

    explicit ContainerManager(QWidget* dockParent, QSplitter* splitter,
                              QObject* parent = nullptr);
    ~ContainerManager() override;

    void setWorkspaceAdapter(ContainerWorkspaceStore* store, ContainerContentRegistry* registry);
    ContainerWorkspaceStore* workspaceStore() const;
    ContainerContentRegistry* contentRegistry() const;
    ContainerContentHost* contentHost(const QString& id) const;
    GroupContainerHost* groupHost(const QString& id) const;
    // Group "Allow AmpView": ensure an AmpView helper container is a child of
    // the group (create it when needed), or release it when turned off.
    void setGroupAmpView(const QString& groupId, bool allow);
    // WD5Y overlay: anchor every child pallet of a horizontal group at its
    // current width (on), or clear their width anchors (off).
    void setGroupWidthAnchored(const QString& containerId, bool on);
    // Universal locks, reachable from Containers > Locks.
    void setAllContainerLocks(bool locked);
    void setAllItemLocks(bool locked);
    void setAllLocks(bool locked); // both locks on every container
    // Standalone AmpView dialog: install the helper in a pallet, or keep the
    // dialog outside (detached from every group). Targets are the group
    // pallets, by id and display name.
    QList<QPair<QString, QString>> ampViewDockTargets() const;
    void installAmpViewInGroup(const QString& groupId);
    void detachAmpView();
    bool ampViewDocked() const;
    // Windows native window move ended (WM_EXITSIZEMOVE); hwnd is the shell.
    void onNativeMoveFinished(quintptr hwnd);
    void reconcileWorkspace(const WorkspaceDocument& document);
    CommitResult commitWorkspace(const WorkspaceDocument& document, quint64 expectedRevision);
    // Shows or hides containers by Show on RX / TX, and hands the state to
    // every container meter's items (MeterWidget::setItemTxState: Fade on
    // RX / TX, fade covers, VFO displays and button grids) and to each
    // widget content's fade overlay (ContentFade); meters announced later
    // take it too.
    void setTransmitting(bool transmitting);
    // Every container meter's item history is cleared (Thetis ZeroOut on a
    // band change, MeterManager.cs:4405-4462 [v2.10.3.15]), and each added
    // S-meter dial's history and peak hold (SMeterWidget::clearHistory).
    void clearItemHistory();
    // Hide when slice not open: slice `sliceIndex` (its id, 0 for Slice A,
    // as RadioModel::sliceAdded and sliceRemoved carry it) was opened or
    // closed. A container with the option set is hidden while its slice is
    // not open, and a container on Active slice while no slice is open.
    // Until the first call nothing is hidden for this reason. Thetis asks
    // this only of RX2 (MeterManager.cs:2783-2805 [v2.10.3.15]).
    void onSliceOpenChanged(int sliceIndex, bool open);
    // Minimizes: the main window was minimized or restored. Every floating
    // container hears it (FloatingContainer::onMainWindowStateChanged) with
    // whether its own slice is open.
    void onMainWindowStateChanged(Qt::WindowStates state);
    void setPreviewPoller(MeterPoller* poller);
    MeterPoller* previewPoller() const;
    ContainerArrangeController* arrangeController() const { return m_arrange; }
    // Workspace preview: Arrange shows every header and the resize handles.
    // Runtime only, never saved; locks still hold.
    void setArrangeMode(bool on);
    bool arrangeMode() const { return m_arrangeMode; }
    // The Shift hold (ArrangeHoldFilter): arranges while it is held, apart
    // from the switch. arrangeModeChanged reports the switch only.
    void setArrangeHeld(bool held);
    bool arrangeHeld() const { return m_arrangeHeld; }
    // What containers, entry headers and the edge bands are told.
    bool arranging() const { return m_arrangeMode || m_arrangeHeld; }
    // True while any header drag or grip resize is in progress.
    bool containerDragActive() const;
    QString storageError() const { return m_storageError; }
    // While one is alive, a refused commitWorkspace is still logged and kept
    // in storageError(), but workspaceError is not emitted: the caller shows
    // the refusal itself (the New Container message box), so no toast
    // repeats it.
    class RefusalShownByCaller {
    public:
        explicit RefusalShownByCaller(ContainerManager& manager)
            : m_rollback(manager.m_refusalShownByCaller, true) {}
    private:
        QScopedValueRollback<bool> m_rollback;
    };
    bool isReconciling() const { return m_reconciling; }
    // Workspace profiles: while suppressed, no geometry is captured into
    // the workspace (a profile apply settles its layout first). Turning it
    // off drops what the apply's layout passes queued.
    void setGeometryCaptureSuppressed(bool on);
    bool geometryCaptureSuppressed() const { return m_geometryCaptureSuppressed; }

    // --- Workspace preview: four-edge strips ---
    // Set before the first reconcile. With an area and the preview on,
    // PanelDocked containers go to the strip for their edge, in document
    // order, instead of the splitter.
    void setEdgeDockArea(EdgeDockArea* area);
    EdgeDockArea* edgeDockArea() const;
    // Docks a container in `edge`'s strip at `index` (the position among
    // the strip's containers as shown; -1 appends). Commits a draft.
    void moveContainerToEdge(const QString& id, DockEdge edge, int index = -1);
    // Places a container free over the spectrum pane (OverlayDocked).
    void placeContainerFree(const QString& id);
    // Optional 8 px alignment for free and floating placement, saved in
    // the workspace arrangement. Off by default.
    void setGridAlignment(bool on);
    // Only New Container's editor supplies an id, never profile restore.
    void fitNewCanvasPanel(WorkspaceDocument& draft, const QString& id) const;
    // A panel new to `draft` (its size set, its place not yet) is centred
    // on the canvas, then fitted as fitNewCanvasPanel fits one. Left at
    // the origin before the canvas has a size (placeNewlyFree centres it).
    void placeNewCanvasPanel(WorkspaceDocument& draft, const QString& id) const;
    bool tidyCanvas();
    bool gridAlignment() const;
    /// Pan container plan phase 2: whether the console shows its own pan
    /// stack (WorkspaceArrangement::panAreaHidden, saved per workspace).
    /// Hidden, the pan column is an empty canvas for free containers.
    /// panAreaShownChanged follows every reconcile that changes it, a
    /// profile switch included, not only this setter.
    /// Group selection in Arrange (JJ, 2026-12-05): free containers picked
    /// with Cmd/Shift-click on a header or a box drawn on the canvas, moved
    /// together by dragging any of them. Runtime only; cleared when Arrange
    /// ends. Only free (Place Free) containers can be selected.
    QStringList groupSelection() const;
    void setGroupSelection(const QStringList& ids);
    void toggleGroupSelected(const QString& id);
    void clearGroupSelection();
    void setPanAreaShown(bool shown);
    bool panAreaShown() const;
    /// The canvas background (WorkspaceArrangement::canvasColor), saved per
    /// workspace. An invalid colour is the window's own background.
    /// canvasColorChanged follows every reconcile that changes it.
    void setCanvasColor(const QColor& color);
    QColor canvasColor() const;
    /// Scale to Window (WorkspaceArrangement::scaleToWindow), saved per
    /// workspace: free containers grow and shrink with the pane, the
    /// layout's proportions kept (kMinWindowScale at the least).
    /// canvasScaleToWindowChanged follows every reconcile that changes it.
    void setCanvasScaleToWindow(bool on);
    bool canvasScaleToWindow() const;
    /// The smallest Scale to Window shows a layout at (JJ, 2026-12-10).
    /// Below it the containers are held inside the pane as without it.
    static constexpr double kMinWindowScale = 0.5;
    // Test and preview seam: the target bands and a destination preview
    // at `edge`, `index`, as during a header drag.
    void showDropPreviewForTest(DockEdge edge, int index);
    void clearDropPreviewForTest();
    // Test seam: a geometry capture is scheduled and has not run yet.
    bool geometryCommitPendingForTest() const { return m_geometryCommit.isActive(); }

    // --- Workspace preview: the header source menu ---
    // Whether a slice id exists, for the menu's enabled slices. MainWindow
    // sets it from the RadioModel; unset, every slice counts.
    void setSliceAvailability(std::function<bool(int sliceId)> available);
    // The profiles a container's Copy to Workspace offers. MainWindow sets
    // it from the workspace profiles; unset, the menu offers none.
    void setCopyTargets(std::function<QVector<std::pair<QString, QString>>()> targets);
    // Commits a container's source as Container Settings' Slice combo does:
    // `rxSource` 1..4 is a fixed slice (A to D), and
    // ContainerWidget::kActiveSliceSource follows the selected receiver.
    // Returns true when the draft was saved.
    bool commitContainerSource(const QString& id, int rxSource);

    // --- Container lifecycle ---
    ContainerWidget* createContainer(int rxSource, DockMode mode);
    // Creates (or reveals) the dedicated container for a helper. When a
    // Thetis .dat layout is supplied it is imported as that container (its
    // graphics and items), otherwise a generic panel is placed. Each helper
    // gets its own container, never a shared one.
    QString ensureHelperContainer(const QString& typeId, const QString& title,
                                  bool linkedHfAuto, bool linkedWaveNode,
                                  const QString& thetisDatPath = {},
                                  const QRect& preferredGeometry = QRect());
    // The optional Modern WaveNode panel is its own container, so the shipped
    // Classic cross-meter container is never altered.

    // Removes every helper container (the old combined panels and any imported
    // ones) and re-imports the Thetis layouts for the helpers that are on.
    // This is the "start over" action when a helper window cannot be removed.
    void resetHelperContainers();
    // WaveNode panel style: "classic" keeps the imported Thetis layout;
    // "modern" rearranges the same items into the WaveNode 2026.12.11 face.
    // The setting survives restarts; changing it rebuilds the container in
    // place, keeping its screen position and aspect.
    void setWaveNodePanelStyle(const QString& style);
    // Celsius or Fahrenheit for the single temperature item per module.
    void setWaveNodeTempUnit(const QString& unit);
    // Re-apply the saved Classic/Modern layout and temperature unit after the
    // startup reconcile has finished.
    void repairWaveNodeLayout();
    void destroyContainer(const QString& id);

    // Create a new floating container that clones the user-editable
    // state of an existing container. Meter items are NOT copied here;
    // block 3's dialog rewrite wires the Duplicate button and will
    // copy items via MeterWidget::serializeItems round-trip.
    // From Thetis MeterManager.cs duplicate-container path.
    ContainerWidget* duplicateContainer(const QString& id);

    // How far a duplicate sits from its original, down and to the right,
    // so it does not cover it exactly. NereusSDR-original value.
    static constexpr int kDuplicateOffsetPx = 24;
    // Makes `copy`, a duplicate of `original`, a shown floating container
    // (visible, enabled, at least one widget showing) next to the
    // original's floating geometry, or its on-screen rect when docked,
    // offset by kDuplicateOffsetPx. Reconcile keeps it on screen. Used by
    // duplicateContainer and by Container Settings > Duplicate.
    void showDuplicate(ContainerDocument& copy, const ContainerDocument& original) const;

    // --- Dock mode transitions ---
    void floatContainer(const QString& id);
    void dockContainer(const QString& id);
    void panelDockContainer(const QString& id);
    void overlayDockContainer(const QString& id);
    void recoverContainer(const QString& id);

    // --- Axis-lock repositioning (overlay-docked only) ---
    // With a workspace store this shows the free containers in a pane of
    // (hDelta, vDelta), from their remembered places; it never re-bases them.
    void updateDockedPositions(int hDelta, int vDelta);

    // --- The place the operator gave a container ---
    // Each container has one remembered rect, kept in the document's
    // `geometry`. It changes only here and through document commits (menu
    // commands, dialogs); a move the app makes for itself (restore,
    // clamping, layout, a screen change) never changes it, and saveState()
    // writes it, never the widget's rect.
    //
    // Takes the container's rect as it is now for its remembered place.
    // Called when the operator finishes a drag or a grip resize that moved
    // or resized it. For a free container it also records the pane's size,
    // the baseline its anchor works from. Nothing while geometry capture is
    // suppressed.
    void rememberOperatorGeometry(const QString& id);
    // Shows every free container from its remembered place in the dock
    // parent's current rect: anchored by its AxisLock for the pane's change
    // since the place was remembered, then pulled inside the pane. Display
    // only; safe to call repeatedly. Nothing until the dock parent has a
    // size of its own (a top-level one always has; a child one from its
    // first resize, which also places them).
    void placeFreeContainers();

    // --- Windows and their monitors ---
    // How far a default placement steps, down and to the right, past a
    // spot another container already has. NereusSDR-original value.
    static constexpr int kCascadeOffsetPx = 24;
    // A default place for a floating window, in screen coordinates:
    // `wanted`, held on its screen, then moved down and right by
    // kCascadeOffsetPx as many times as needed until no visible free or
    // floating container has the same top-left.
    QRect defaultWindowRect(const QRect& wanted) const;
    // The monitor a window an operator command places at `geometry` is
    // saved with, so it comes back there on the next start. None when the
    // rect could not be shown where it is (on no screen, or at the origin
    // where the main window hides it): the window is then given a place
    // when it is shown.
    std::optional<SavedScreen> screenForNewWindow(const QRect& geometry) const;
    // Test seam: the screens every placement here consults (the
    // application's own when null). Not owned.
    void setScreenSourceForTest(ScreenSource* source);
    // Containers > Applets ticked an applet on: the floating container
    // holding `typeId`, when it is showing, is given a place where its
    // header can be reached and raised. Display only: nothing is committed.
    void bringAppletOnScreen(const QString& typeId);
    // A screen came or went. A floating window whose monitor is absent is
    // shown on the main window's screen; one whose monitor is back returns
    // to its remembered place. Display only: nothing is committed.
    void screensChanged();

    // --- Panel width (QSplitter state) ---
    void saveSplitterState();
    void restoreSplitterState();

    // --- Persistence ---
    void saveState();
    void restoreState();

    // Register the content factory used by restoreState() to populate
    // each restored container. Must be set before restoreState().
    void setContentFactory(ContainerContentFactory factory);

    // --- Queries ---
    QList<ContainerWidget*> allContainers() const;
    ContainerWidget* container(const QString& id) const;
    ContainerWidget* panelContainer() const;
    int containerCount() const;

    // --- Unit-mode fan-out (Task 3.2) ---
    // Iterates every MeterItem across all containers and invokes fn on each.
    // Used by MultimeterPage to broadcast unit-mode / show-decimal changes
    // to all live MeterItem instances without requiring the items to poll
    // AppSettings on every paint.
    void forEachMeterItem(std::function<void(MeterItem*)> fn);

    // --- Visibility ---
    void setContainerVisible(const QString& id, bool visible);

    // WaveNode's Output-Spectrum button state, across every WaveNode
    // container, and the id of the panel container it drives.
    void updateWaveNodeSpectrumButtons();
    QString waveNodeSpectrumContainerId() const;
    ContainerWidget* waveNodeSpectrumWidget() const;

    // --- Containers > Hidden (both looks) ---
    // One hidden thing: a container (entryId empty) or an entry. `label`
    // is the container's name, or "Entry (Container)".
    struct HiddenItem {
        QString containerId;
        QString entryId;
        QString label;
    };
    // Every hidden container (its saved visibility off, disabled, hidden
    // by a macro, or hidden on receive, or on transmit while transmitting)
    // and every hidden entry, in document order. Empty with no store.
    QVector<HiddenItem> hiddenItems() const;
    // Shows a hidden container where it was (visible and enabled, not
    // hidden by a macro, shown on receive, or on transmit while
    // transmitting; its placement and geometry are kept). Returns true
    // when saved.
    bool showHiddenContainer(const QString& id);    // Shows a hidden entry, and its container with it, where it was.
    bool showHiddenEntry(const QString& entryId);
    void showHelperContainer(const QString& id);
    // The title an entry is shown with: its name, else its type's title.
    QString entryTitle(const ContentEntry& entry) const;

signals:
    void containerAdded(const QString& id);
    // A container's Copy to Workspace chose `profileId`.
    void copyToWorkspaceRequested(const QString& containerId, const QString& profileId);
    void containerRemoved(const QString& id);
    // Emitted when a container's notes change (notes are the source
    // of the display title). MainWindow consumes this in commit 45 to
    // rebuild the Containers → Edit Container submenu.
    void containerTitleChanged(const QString& id, const QString& title);
    // Emitted whenever a MeterWidget becomes (or appears as a
    // descendant of) a container's content. MainWindow connects this
    // to MeterPoller::addTarget so user-created and restored
    // containers both flow into the WDSP/MMIO poll loop. Without this
    // hookup the poller only knew about the panel container's initial
    // m_meterWidget and every other container's items sat at default
    // values forever — symptom: bars frozen at frac=0, needles never
    // moving.
    void meterReadyForPolling(MeterWidget* meter);
    void meterContextReady(MeterWidget* meter, const QJsonObject& context);
    void workspaceReconciled();
    void previewPresentationRequested(MeterWidget* meter, const QJsonObject& context);
    void workspaceError(const QString& error);
    void arrangeModeChanged(bool on);
    // A header drag or grip resize ended, kept or cancelled.
    void containerDragFinished();
    void gridAlignmentChanged(bool on);
    void panAreaShownChanged(bool shown);
    void groupSelectionChanged(const QStringList& ids);
    void canvasColorChanged(const QColor& color);
    void canvasScaleToWindowChanged(bool on);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    bool commitDockMode(const QString& id, DockMode mode);
    bool edgeMode() const;
    void layoutEdgeStrips(const WorkspaceDocument& document);
    // Each edge strip's floor and preferred cross size from its containers
    // (the side strips' floors alone when `sideStripsOnly`).
    void applyEdgeStripContentHints(bool sideStripsOnly);
    void scheduleEdgeStripContentHints();
    void captureArrangement(WorkspaceDocument& document) const;
    // The one place that decides whether the Lock setting exists: it does
    // with the workspace look off, and not with it on. There every
    // container loads, runs and commits unlocked.
    static bool lockApplies();
    // Unlocks every container; true when one was locked.
    static bool clearLocks(WorkspaceDocument& document);
    // The one place that decides whether the Reveal header mode exists: it
    // does with the workspace look off, and not with it on. There a header
    // is Shown or Hidden.
    static bool revealApplies();
    // Makes every Reveal header Hidden; true when one was Reveal.
    static bool hideRevealHeaders(WorkspaceDocument& document);
    // Workspace preview: every commit passes here. A container that
    // becomes a window takes its home from the document as it was (its
    // strip and neighbours there, or its free rect); one that is no longer
    // a window has none.
    void recordHomes(WorkspaceDocument& saved) const;
    // A container made free by this commit whose place is not inside the
    // pane (a window's screen place, a never-placed panel) is centred in it.
    void placeNewlyFree(WorkspaceDocument& saved) const;
    void applyEdgeDocking(bool offered);
    // Workspace preview: Return. Puts a window back at its home: in its
    // strip beside the neighbours it had (after the one before it, else
    // before the one after it, else at the end of that strip), or free at
    // its rect, moved the least that puts it inside the pane and clear of
    // every other free container when the rect no longer fits (see
    // nearestClearFreeRect). With no home it joins the main container's
    // strip. False when the caller's own rule applies (the main container
    // with no home).
    bool returnHome(const QString& id);
    // A window an operator command just made: when it could not be shown
    // at its document place, the place the app gave it is remembered and
    // saved, so the next start does not place it afresh.
    void keepNewWindowPlace(const QString& id);
    void finishEdgeDrag(const QString& id, const QPoint& globalPos);
    // Workspace preview, arranging: the one drop rule for a strip, free,
    // floating or pop-out container, by where the pointer is at release.
    // An edge zone docks at the previewed place; elsewhere over the pane
    // the container sits free there; anywhere else inside the main window
    // the drag is cancelled; outside it the container is a window with its
    // header under the pointer where it was grabbed. One commit for a
    // drop, none for a cancelled one.
    void finishArrangeDrop(const QString& id, const QPoint& globalPos);
    // A free rect wholly inside a pane of size `pane`, on the 8 px grid
    // when "Align to 8 px Grid" is on and Alt is not held.
    QRect freeDropRect(const QRect& wanted, const QSize& pane) const;
    // The pane's rect on the screen once strip container `id` has left its
    // strip: a strip left empty closes and the pane takes its room.
    QRect paneRectWithout(const QString& id) const;
    // Size for a strip container leaving its strip: its width, its
    // content's height.
    QSize freePlacementSize(const QString& id, const ContainerDocument& d) const;
    QPointer<EdgeDockArea> m_edgeArea;
    QString m_edgeDragId;
    // The dragged container's mode when its edge drag started.
    DockMode m_edgeDragMode = DockMode::PanelDocked;
    // Whether the app was arranging when that drag started.
    bool m_edgeDragArranging = false;
    // Containers whose drag the drop rule has already settled: the end of
    // the interaction remembers nothing more for them.
    QSet<QString> m_dropSettled;
    void applyWorkspaceHeader(ContainerWidget* c, const ContainerDocument& d);
    bool m_arrangeMode = false;
    bool m_arrangeHeld = false;
    // The arranging() last pushed to the containers.
    bool m_arrangingApplied = false;
    void applyArranging();
    bool m_geometryCaptureSuppressed = false;
    ContainerArrangeController* m_arrange = nullptr;
    QPointer<MeterPoller> m_previewPoller;
    QPointer<ContainerWorkspaceStore> m_store;
    QPointer<ContainerContentRegistry> m_registry;
    std::function<bool(int)> m_sliceAvailable;
    std::function<QVector<std::pair<QString, QString>>()> m_copyTargets;
    bool m_reconciling = false;
    // The pan-area state last announced by panAreaShownChanged.
    bool m_panAreaShownAnnounced = true;
    // Group selection and move (Arrange).
    QSet<QString> m_groupSelection;
    bool m_groupDrag = false;
    QString m_groupDragId;
    QHash<QString, QPoint> m_groupStart;
    QRubberBand* m_selectionBand = nullptr;
    QPoint m_bandOrigin;
    bool m_bandPressed = false;
    QShortcut* m_clearSelectionShortcut = nullptr;
    void applyGroupSelection();
    // Moves every selected container by `delta` from where the drag began,
    // held so the group stays inside the pane; returns the delta used.
    QPoint moveGroupBy(QPoint delta);
    bool handleSelectionBand(QEvent* event);
    QString m_canvasColorAnnounced;
    // The Scale to Window state last announced.
    bool m_scaleToWindowAnnounced = false;
    // Scale to Window: a free container's live rect, shown scaled for the
    // pane now, as the place it stands for at its remembered pane.
    QRect unscaledPlace(const QString& id, const QRect& live) const;
    bool m_transmitting = false;
    bool m_hfHelperEnabled = false;
    bool m_waveNodeHelperEnabled = false;
    QString m_waveNodeSpectrumId;
    QString ensureAmpViewContainer(WorkspaceDocument& document);
    // Hide when slice not open: the open slice ids, once any is reported.
    QSet<int> m_openSlices;
    bool m_sliceOpenKnown = false;
    bool m_mainWindowMinimized = false;
    bool effectiveVisible(const ContainerDocument& document) const;
    // effectiveVisible before the Hide when slice not open rule.
    bool visibleBesidesSlice(const ContainerDocument& document) const;
    // Whether the container's slice is open: its fixed slice, or for
    // Active slice any slice. True until slices are reported.
    bool containerSliceOpen(const ContainerDocument& document) const;
    // True when the container's own flags take it off the screen: hidden,
    // disabled, hidden by a macro, or hidden on receive (on transmit while
    // transmitting). Containers > Hidden lists exactly these.
    bool hiddenByOwnFlags(const ContainerDocument& document) const;
    bool helperHidden(const ContainerDocument& document) const;
public:
    // Thetis's container link flags: a container tagged HF-Auto or WaveNode
    // is shown only while that helper's switch is on. Called at startup and
    // whenever a helper switch changes.
    void setHelperEnabled(bool hfAuto, bool waveNode);
private:
    // Bench fix 2026-10-16: a showing floating window whose header cannot
    // be reached is put back at its remembered place when that is on a
    // screen, else where displacedWindowRect says. Display only; nothing
    // is remembered or committed. Nothing during a drag or with no screen.
    void keepWindowReachable(const QString& id);
    void keepWindowsReachable();
    // A child dock parent has no size of its own before its first resize.
    bool dockParentLaidOut() const;
    void placeFreeContainersIn(const QSize& pane);
    // The rect a container has now: its shell's when floating.
    QRect liveGeometry(const QString& id) const;
    // Remembered places, by container id. The pane size is the baseline a
    // free container's anchor works from; absent until the pane has a size.
    QMap<QString, QRect> m_rememberedGeometry;
    QMap<QString, QSize> m_rememberedPane;
    QMap<QString, std::optional<QSize>> m_documentPane;
    // Each container's rect when its drag or grip resize started.
    QMap<QString, QRect> m_interactionStart;
    bool m_dockParentResized = false;
    // A place saved with no pane size takes the pane's size once the pane
    // has stopped changing after its first layout; until then that
    // baseline follows the pane.
    bool m_paneSettled = false;
    QTimer m_paneSettle;
    QSet<QString> m_provisionalPane;
    // --- Windows and their monitors ---
    QRect defaultWindowRect(const QRect& wanted, const QString& exceptId) const;
    // defaultWindowRect for a free container, in the pane's coordinates.
    QRect defaultFreeRect(const QRect& wanted, const QString& exceptId) const;
    // Return's fallback for a free home that no longer fits: the rect
    // inside the pane that moves `wanted` least and covers no other
    // visible free container. When no such rect exists, defaultFreeRect.
    QRect nearestClearFreeRect(const QRect& wanted, const QString& exceptId) const;
    // True when a floating window can be shown at its remembered place:
    // its monitor is here (or, with none saved, the place is on a screen)
    // and, when the app is `restoring` the place (start-up, a monitor
    // added, removed or changed, a layout loaded), its header can be
    // reached there. A place the operator's own drop or resize just
    // committed is not judged by its header.
    bool windowIsHome(const QRect& remembered, const std::optional<SavedScreen>& screen, bool restoring) const;
    // True when enough of the header of a window at `remembered` is on the
    // usable area of a present screen to take hold of.
    bool headerReachable(const QRect& remembered) const;
    // True when `now` sizes a window differently from `before` with its
    // geometry left alone.
    static bool sizesWindowDifferently(const ContainerDocument& before, const ContainerDocument& now);
    // Where a window that cannot be shown at its remembered place goes.
    QRect displacedWindowRect(const QString& id, const QRect& remembered,
                              const std::optional<SavedScreen>& screen, const QSize& size) const;
    // Shows a window at its remembered place when it is home; otherwise
    // where displacedWindowRect says, unless it is already shown away
    // from its place on a present screen. `fromDocument`: a commit just
    // placed the window, so one that is home is put at its place; false
    // for a commit that left its place and monitor as they were.
    // `restoring`: see windowIsHome.
    void placeFloatingWindow(const QString& id, const QRect& remembered,
                             const std::optional<SavedScreen>& screen, FloatingContainer* form,
                             bool fromDocument, bool restoring);
    // `wanted` on `screen`, off every other visible container's top-left.
    QRect windowRectOn(const QRect& wanted, const ScreenInfo& screen, const QString& exceptId) const;
    ScreenInfo mainWindowScreen() const;
    // The usable height of the screen `target` is on.
    int availableHeightFor(const QWidget* target) const;
    // Every floating window's maximum size, set again from the screens.
    void refreshWindowSizeLimits();
    void watchScreen(QScreen* screen);
    // Gives a container whose height follows its content that height (a
    // popped-out object's window whose height the operator set only grows
    // to fit). Nothing happens to a window while a drag moves it; the end
    // of the drag runs this again.
    void followContentHeight(const QString& id);
    ScreenSource* m_screens{nullptr};
    // The monitor each floating window's remembered place was chosen on.
    QMap<QString, std::optional<SavedScreen>> m_rememberedScreen;
    // Each window's monitor in the document last reconciled.
    QMap<QString, std::optional<SavedScreen>> m_documentScreen;
    // Each container in the document last reconciled, for what sizes it.
    QMap<QString, ContainerDocument> m_documentSizing;
    // The whole document last reconciled (revision included), so a commit
    // that only shows or hides applets is told from any other.
    WorkspaceDocument m_reconciledDocument;
    bool m_haveReconciledDocument = false;
    // Floating windows shown away from their remembered place.
    QSet<QString> m_displaced;
    QString m_storageError;
    bool m_refusalShownByCaller = false;
    QTimer m_geometryCommit;
    bool m_edgeHintsPending = false;
    QSet<QString> m_pendingGeometry;
    QMap<QString, QRect> m_documentGeometry;
    void setMeterFloating(ContainerWidget* container, FloatingContainer* form);
    void returnMeterFromFloating(ContainerWidget* container, FloatingContainer* form);
    void wireContainer(ContainerWidget* container);
    void openContainerSettings(ContainerWidget* container, const QString& entryId = {});

    // Windows D3D11 QRhiWidget (WA_NativeWindow) cannot survive the HWND
    // recreation that setParent() triggers when moving a container between
    // top-level windows. Call extractMeterItems() before a reparent to
    // serialize and detach the MeterWidget, then installFreshMeter() after
    // the reparent to rebuild meter content in the new parent's HWND
    // context. No-op when the container holds placeholder content.
    QString extractMeterItems(ContainerWidget* container);
    void    installFreshMeter(ContainerWidget* container, const QString& payload);

    // Group containers: a host stacks its groupParentId children. A group
    // child is never placed by an edge strip or the pane.
    static bool isGroupHost(const ContainerDocument& document);
    static bool isGroupChild(const ContainerDocument& document);
    void layoutGroupHosts(const WorkspaceDocument& document);
    void clearGroupHost(const QString& id);
    // Drag/drop into a group.
    struct GroupDropTarget { bool valid{false}; QString groupId; int index{0}; };
    GroupDropTarget groupDropTargetAt(const QPoint& global) const;
    bool groupChainContains(const QString& groupId, const QString& ancestorId) const;
    void moveContainerToGroup(const QString& id, const QString& groupId, int index);
    void finishFloatDrag(const QString& id, const QPoint& global);

    QWidget* m_dockParent{nullptr};
    QSplitter* m_splitter{nullptr};
    QMap<QString, ContainerWidget*> m_containers;
    QMap<QString, FloatingContainer*> m_floatingForms;
    QMap<QString, GroupContainerHost*> m_groupHosts;
    QAbstractNativeEventFilter* m_floatMoveFilter{nullptr};
    QString m_panelContainerId;
    ContainerContentFactory m_contentFactory;

    // Restore path guard. During restoreState() a Floating container
    // goes through setContent(placeholder) + setMeterFloating (which
    // does extractMeterItems/installFreshMeter to survive the native-
    // window reparent), triggering contentChanged → meterReadyForPolling
    // twice: once for the soon-to-be-discarded placeholder, once for
    // the final fresh meter. Listeners (MeterPoller) ended up tracking
    // the placeholder and the real meter, with the placeholder dangling
    // after setMeterFloating destroyed it. Setting this flag suppresses
    // the interim announcements; restoreState emits exactly one manual
    // announcement per container after the final content is in place.
    bool m_suppressMeterAnnouncements{false};
};

} // namespace NereusSDR
