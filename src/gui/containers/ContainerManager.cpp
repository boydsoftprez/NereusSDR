// =================================================================
// src/gui/containers/ContainerManager.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-15 - WD5Y overlay: a container's width anchor (config
//                 "anchorWidthPx") is applied on reconcile, saved on commit
//                 and written at once from the container menu. J.J. Boyd
//                 (KG4VCF), AI-assisted via DeepSeek.
//   2026-12-07 - setTransmitting lays the edge strips out again (content
//                 hints and strip layout, under the reconcile guard): a
//                 container shown only on transmit or only on receive opens
//                 or closes its strip and takes its width on key-down and
//                 key-up, which the removed per-applet rebuild used to do
//                 (PR 844). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-06 - Review fix (PR 837): a commit that says the QRZ lookup is
//                 open opens a folded live card (a profile switch where it
//                 was open), inside the reconcile guard so nothing is saved
//                 back. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-04 - During a timed profile switch, the store-commit and
//                 registry triggers of a reconcile are logged
//                 (ProfileSwitchTrace). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-03 - A folded QRZ lookup is written on the container
//                 (qrzCollapsed) and opened folded. The remembered place
//                 stays the expanded card. Moving it onto an edge clears
//                 the fold. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-12-02 - applyEdgeStripContentHints also reads each content's own
//                 minimum, not only the container's cached size hint: a
//                 window built before it shows had a side strip 14 px too
//                 narrow that widened after the show. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-02 - reconcileWorkspace: a commit whose only change is which
//                 applets are shown (Containers > Applets, an entry's hide
//                 button) leaves every container's properties as they are
//                 and reconciles only the containers holding those applets.
//                 The property pass set each container's style sheet again
//                 and re-polished every widget in the workspace: about
//                 3,500 widgets and 280 ms a toggle offscreen, which put a
//                 stall band in the waterfall (QA 2026-12-01). Every other
//                 commit, a save with nothing changed among them, still
//                 takes the full pass (7cd61fbb9). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-01 - Review fix (PR 824): the expanded width is kept by
//                 trackQrzExpandedWidth before qrzPlaceToRemember reads it.
//                 J.J. Boyd (KG4VCF), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-01 - A collapsed QRZ container stays at header height in Place
//                 Free and in a popped-out window. The remembered place
//                 keeps the expanded height. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-26 - createContainer, destroyContainer and reconcileWorkspace
//                 log where their time goes under nereus.container.timing,
//                 off by default. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - Final review fix wave (I5): Duplicate container gives each
//                 copied LED and web image its own guid. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - clearItemHistory() also clears each added S-meter dial's
//                 history and peak hold (SMeterWidget::clearHistory).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - setTransmitting reaches widget-factory rows through
//                 ContainerContentHost::setTransmitting, which keeps a row
//                 on another session's radio in the receive state; each
//                 host is given the session id (the preview poller's) and
//                 the transmit state when it is made. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-26 - setTransmitting reaches widget content fade overlays;
//                 clearItemHistory() for a band change (Thetis bandChange
//                 / ZeroOut). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-25 - Hide when slice not open hides a container while its slice
//                 is not open (onSliceOpenChanged), for every slice where
//                 Thetis asks it only of RX2; Minimizes follows the main
//                 window for every floating container
//                 (onMainWindowStateChanged). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-25 - setTransmitting hands the transmit state to every
//                 container meter's fade covers, VFO displays and button
//                 grids (MeterWidget::setItemTxState), and each meter that
//                 is announced later takes the current state at once.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-27 - Recover storage errors and reconcile on successful reload
//                 when recovery is needed. J.J. Boyd (KG4VCF), AI-assisted
//                 via OpenAI Codex.
//   2026-10-26 - commitWorkspace logs the refusals it makes itself (no
//                 workspace adapter, a second singleton placement); the
//                 store logs its own. A good reload that ends a state
//                 refusing every save clears m_storageError and shows the
//                 layout as read, so moves and resizes save again at once.
//                 A refusal a caller shows in its own box (RefusalShownBy-
//                 Caller) emits no workspaceError. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-16 - Bench fix (JJ's Rotor window created at (0,1337) on a
//                 1512 x 982 screen): a floating window is given a place
//                 where its header can be reached every time it is shown,
//                 when a screen comes, goes or changes, and when its applet
//                 is ticked under Containers > Applets
//                 (keepWindowReachable, bringAppletOnScreen). Containers >
//                 Hidden lists containers hidden on receive (or transmit)
//                 and by a macro, as effectiveVisible hides them
//                 (hiddenByOwnFlags), and shows them again. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-12 - A floating window is never wider or taller than all the
//                 screens together: the size a document, a remembered
//                 place or the content's height gives it is fitted to
//                 that, and each window's maximum size is kept at it as
//                 screens come, go and change. A window stretched across
//                 monitors keeps its size, and a remembered size is never
//                 rewritten from the screens present (a monitor that is
//                 away must not cost a window its size); the operator's
//                 next move or resize saves the size shown. The height
//                 follower leaves a
//                 window alone while a drag moves it and runs when the
//                 drag ends. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-11 - Both looks: the header rule judges only a place the app
//                 restores (start-up, a monitor change, a layout loaded),
//                 never the place the operator's own drop or resize just
//                 committed, and it reads the screen's usable area. A
//                 commit that changes what sizes a window (auto height,
//                 content, layout, header) sizes it from the document
//                 though its place did not change. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Both looks: a window is at home only where its header can
//                 be reached (headerReachable); one whose rect touches its
//                 screen with the header off it, as after a drop in
//                 resolution, is shown on the screen and keeps its saved
//                 place. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-11 - Both looks: reconcile puts a window at its document
//                 place and size only when the commit changed that place
//                 or its monitor (or the place differs from the remembered
//                 one). A window the system moved with no drag is left
//                 where it is by a commit of something else; that move is
//                 still not remembered or saved. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Both looks: with two monitors reporting one serial, a
//                 window is matched to the one it was on (its saved
//                 geometry, then its remembered place), not the first.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: a free home that no longer fits
//                 the pane returns to the nearest place inside it that
//                 covers no other free container (nearestClearFreeRect),
//                 and steps off the others' top-lefts only when no place is
//                 clear. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-11 - Workspace preview only: a free home is recorded with the
//                 pane its rect was placed in, and Return restores both, so
//                 a container comes back where it was showing after the
//                 pane changed size. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: the commit that makes a container
//                 a window records where it came from (recordHomes), and
//                 Return puts it back there, with fallbacks when the
//                 neighbours, the strip or the free spot are gone
//                 (returnHome). The pin's choice is committed at once. In
//                 both looks a window made by an operator command (Pop
//                 Out, a drop outside the main window, a new or duplicated
//                 container) is saved with the place and monitor it was
//                 given. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-11 - Workspace preview only: while arranging, one drop rule
//                 for every container (finishArrangeDrop). A header drag of
//                 a strip, free, floating or pop-out container docks in an
//                 edge zone at the previewed place, sits free over the
//                 pane, becomes a window outside the main window and is
//                 cancelled anywhere else; a drop commits once and a
//                 cancelled drag commits nothing. Not arranging, a drag is
//                 as before. Each container is told the Arrange switch
//                 apart from the Shift hold. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: arranging is the switch or the
//                 Shift hold (setArrangeHeld, arranging); containers, entry
//                 headers and the edge bands follow arranging(), and
//                 containerDragActive and containerDragFinished report a
//                 header drag or grip resize. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: a header is Shown or Hidden. A
//                 container saved with Reveal loads, runs and commits as
//                 Hidden there (hideRevealHeaders). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: the look has no Lock setting. A
//                 container loads, runs and commits unlocked there
//                 (lockApplies, clearLocks), and a strip divider beside a
//                 container that was saved locked moves. With the look off
//                 Lock is unchanged. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-11 - Windows remember their monitor and no two share a default
//                 spot. Screens are read through a ScreenSource. A floating
//                 window is shown at its remembered place when its monitor
//                 is present (or, with none saved, when its rect is on a
//                 present screen), else on the main window's screen with
//                 its remembered place and monitor left alone; a screen
//                 coming or going follows the same rule and commits
//                 nothing. Every default placement goes through
//                 defaultWindowRect or defaultFreeRect. A window made free
//                 remembers a rect inside the pane. A layout saved with no
//                 pane size takes the pane's settled size as its anchor
//                 baseline. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-11 - Containers keep the place the operator gave them: the
//                 Move/Resize filter and reconcile no longer change or
//                 clamp a remembered place, saveState writes remembered
//                 places only, and free containers are shown from them
//                 once the pane has its size and whenever it resizes. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-09 - A pop-out shell whose objects are all hidden leaves the
//                 screen with them in both looks (effectiveVisible). J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-09 - Container Settings opens after the menu that asked for it
//                 has returned and belongs to the main window, not to the
//                 container's shell, which Remove deletes while the dialog
//                 is open (JJ's crash removing a popped-out container).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - An edge strip's floor follows a container's content
//                 minimum at once (scheduleEdgeStripContentHints, one
//                 layout per burst), not only on the next reconcile. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - A container's minimum width follows what its content host
//                 needs (the widest visible applet, the margins, the
//                 vertical bar), and today's Main Panel splitter applies it
//                 at once without capturing it as a geometry change. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - A duplicated container is always shown, floating, next
//                 to its original, in both looks (showDuplicate). J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: hidden containers and entries are
//                 listed for Containers > Hidden and shown again where they
//                 were; a container whose entries are all hidden leaves the
//                 screen with them. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: the right strip has no padding,
//                 so a migrated Main Panel width is the strip's width.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: applyWorkspaceHeader hands the
//                 container the slice its chip shows for the source menu
//                 tick. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-08 - Workspace preview only: the header source menu commits the
//                 container source as Container Settings does (and Active
//                 slice as rxSourceMode followSelectedRx); a following
//                 container's chip reads Active. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview review fixes: profile strips drop
//                 carried thickness and extents, stale edge drags end,
//                 hidden-strip extents prune deleted ids, Move/Resize honour
//                 capture suppression; a container moved into a strip
//                 takes a default share and the saved split stays.
//                 J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: geometry capture suppression for
//                 workspace profile switches by J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-07 - Workspace preview only: PanelDocked containers in the
//                 strip for their edge, Move to Edge, Place Free, the
//                 edge drag preview and commit, the strip arrangement,
//                 grid alignment, strip size hints, lock on strip handles
//                 and the pop-out size by J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-10-07 - Workspace preview only: app-level Arrange mode, the group
//                 header's title, source chip and lock request, and the
//                 auto-height header extent by J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-04 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Follow responsive content height in auto-height containers by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-04 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Preserve pending container placement and initialize overlay
//                 anchor baselines by J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-04 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Suppress shutdown presentation reconciliation while retaining
//                 persistence by J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Effective contextual draft properties and portable settings by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Draft-only edits and inert cached previews by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Atomic container arrangement and reserved chrome by J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Mixed container ownership, persistence and source routing by
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-04-17 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-10-11 - Both looks: a deleted container drops only its own
//                 registration. One removed and added again under the same
//                 id before the deferred delete ran took the new container
//                 out of the manager, so shutdown never released its
//                 content and the host then read the deleted registry.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-11 - Workspace preview only: a popped-out object's window
//                 whose height the operator set keeps it, growing only
//                 when its content no longer fits; the resize that set it
//                 is saved at once with auto height off (JJ, 2026-10-11).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-22  J.J. Boyd (KG4VCF): dialogs exec()ed with a parent are
//               built through ScopedChildWidget instead of on the stack, so
//               a parent that dies while one is open no longer frees it
//               twice. With AI-assisted transformation via Claude Code.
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

#include "ContainerManager.h"
#include "ProfileSwitchTrace.h"
#include "PanadapterContent.h"
#include "gui/ScopedChildWidget.h"
#include "gui/meters/MeterPoller.h"
#include "ContainerArrangeController.h"
#include <QGuiApplication>
#include <QElapsedTimer>
#include <QScreen>
#include <QApplication>
#include <QCursor>
#include <QPointer>
#include <QTimer>
#include <QAbstractNativeEventFilter>
#include <QScrollArea>
#include <QSplitterHandle>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
#include "ContainerWidget.h"
#include "ContainerSettingsDialog.h"
#include "FloatingContainer.h"
#include "ScreenSource.h"
#include "core/AppSettings.h"
#include "core/LogCategories.h"
#include "gui/applets/AppletPanelWidget.h"
#include "gui/meters/MeterItem.h"
#include "gui/meters/MeterWidget.h"
#include "gui/SMeterWidget.h"
#include "ContentFade.h"

#include <QSplitter>
#include <QElapsedTimer>
#include <QScopeGuard>
#include <QScopedValueRollback>
#include <QJsonArray>
#include <QEvent>
#include <QCoreApplication>
#include <QFile>
#include <QSet>
#include <QUuid>
#include <QMouseEvent>
#include <QRubberBand>
#include <QShortcut>
#include <algorithm>
#include "ContainerContentHost.h"
#include "GroupContainerHost.h"
#include "ContainerContentRegistry.h"
#include "ContainerWorkspaceStore.h"
#include "gui/GuiApplication.h"
#include "ContainerDocumentCodec.h"
#include "ThetisContainerFile.h"
#include "gui/applets/HfAutoApplet.h"
#include "gui/applets/WaveNodeApplet.h"
#include "gui/HelperApps.h"
#include "core/ControlRanges.h"
#include "core/mmio/ExternalVariableEngine.h"
#include "core/mmio/MmioEndpoint.h"
#include "gui/styles/WorkspacePreview.h"
#include "EdgeDockStrip.h"
#include "WorkspaceHeader.h"
#include "ContainerSourceAdapter.h"
#include "gui/styles/WorkspacePalette.h"
#include "gui/styles/WorkspaceStyle.h"
#include "WidgetZoom.h"
#include <cmath>
#include <iterator>
#include <algorithm>

namespace NereusSDR {

namespace {
#ifdef Q_OS_WIN
// A floating window moved by its native title bar/frame sends no Qt mouse
// release, so the group drop is judged when Windows ends the move. Only a
// window the manager owns is considered.
class FloatMoveFilter final : public QAbstractNativeEventFilter {
public:
    explicit FloatMoveFilter(ContainerManager* manager) : m_manager(manager) {}
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override
    {
        Q_UNUSED(result);
        if (eventType == "windows_generic_MSG") {
            auto* msg = static_cast<MSG*>(message);
            if (msg != nullptr && msg->message == WM_EXITSIZEMOVE) {
                m_manager->onNativeMoveFinished(reinterpret_cast<quintptr>(msg->hwnd));
            }
        }
        return false;
    }
private:
    ContainerManager* m_manager;
};
#endif
// The document with every applet entry hidden and no revision: two
// documents equal this way differ in nothing but which applets show.
WorkspaceDocument withAppletsHidden(WorkspaceDocument document)
{
    document.revision = 0;
    for (auto& c : document.containers) {
        for (auto& entry : c.contents) {
            if (entry.typeId.startsWith(QLatin1String("applet:"))) {
                entry.visible = false;
            }
        }
    }
    return document;
}

// The QRZ fold is not a container property and not a content change.
// Compared with the flag cleared, so a commit that only folds or opens
// the lookup does not re-polish the workspace.
WorkspaceDocument withoutQrzCollapsed(WorkspaceDocument document)
{
    document.revision = 0;
    for (auto& c : document.containers) {
        c.qrzCollapsed = false;
    }
    return document;
}
// Locate the MeterWidget hosted inside a container's content widget.
// Container shape varies: user-created containers use a bare MeterWidget
// as content; the panel container wraps a MeterWidget inside an
// AppletPanelWidget. findChild<MeterWidget*>() handles both cases ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â and
// returns the same pointer for the bare case since the search is
// inclusive of the receiver. Returns nullptr for placeholder content.
MeterWidget* innerMeterWidget(QWidget* content)
{
    if (!content) {
        return nullptr;
    }
    if (auto* m = qobject_cast<MeterWidget*>(content)) {
        return m;
    }
    return content->findChild<MeterWidget*>();
}

// Both helper endpoints are removed when their helper is disabled and
// recreated when it is enabled again, so their GUIDs can change. A saved
// helper container keeps the old GUID and its meters go blank. These helpers
// rebind only a dead GUID (an endpoint that no longer exists) to the endpoint
// that currently answers for the helper's four-character ID. A live custom
// binding is left alone. They run at startup and on a reset.
bool isDeadEndpointGuid(const QString& guid)
{
    if (guid.isEmpty()) { return true; }
    return ExternalVariableEngine::instance().endpoint(QUuid(guid)) == nullptr;
}

bool isWaveNodeVariable(const QString& variable)
{
    static const QSet<QString> names{
        QStringLiteral("fwdpwr1"), QStringLiteral("fwdpwr2"),
        QStringLiteral("swr1"), QStringLiteral("swr2"),
        QStringLiteral("refpwr1"), QStringLiteral("refpwr2"),
        QStringLiteral("temp1"), QStringLiteral("temp2"),
        QStringLiteral("tempC1"), QStringLiteral("tempF1"),
        QStringLiteral("tempC2"), QStringLiteral("tempF2"),
        QStringLiteral("tempC"), QStringLiteral("tempF"),
        QStringLiteral("dcvolts"), QStringLiteral("dcamps"),
        QStringLiteral("aux1"), QStringLiteral("aux2"),
        QStringLiteral("aux3"), QStringLiteral("aux4"),
        QStringLiteral("band"), QStringLiteral("logicIn"), QStringLiteral("logicOut"),
    };
    return names.contains(variable);
}

bool rebindWaveNodeItems(ContainerDocument& container)
{
    if (!container.linkedWaveNode) { return false; }
    MmioEndpoint* endpoint = ExternalVariableEngine::instance()
                                 .endpointByFourChar(QStringLiteral("Zjjg"));
    if (!endpoint) { return false; }
    const QString guid = endpoint->guid().toString(QUuid::WithoutBraces);
    bool changed = false;
    for (ContentEntry& entry : container.contents) {
        bool entryChanged = false;
        if (entry.context.contains(QStringLiteral("mmioVariable"))) {
            const QString variable = entry.context.value(QStringLiteral("mmioVariable")).toString();
            const QString oldGuid = entry.context.value(QStringLiteral("mmioGuid")).toString();
            if (isWaveNodeVariable(variable) && oldGuid != guid
                && isDeadEndpointGuid(oldGuid)) {
                entry.context.insert(QStringLiteral("mmioGuid"), guid);
                entryChanged = true;
            }
        }
        QJsonArray variables = entry.context.value(QStringLiteral("mmioVariables")).toArray();
        for (int i = 0; i < variables.size(); ++i) {
            QJsonObject variable = variables.at(i).toObject();
            if (!isWaveNodeVariable(variable.value(QStringLiteral("variable")).toString())) {
                continue;
            }
            const QString oldGuid = variable.value(QStringLiteral("guid")).toString();
            if (oldGuid == guid || !isDeadEndpointGuid(oldGuid)) {
                continue;
            }
            variable.insert(QStringLiteral("guid"), guid);
            variables[i] = variable;
            entryChanged = true;
        }
        if (entryChanged) {
            if (!variables.isEmpty()) {
                entry.context.insert(QStringLiteral("mmioVariables"), variables);
            }
            changed = true;
        }
    }
    return changed;
}

bool rebindHfAutoItems(ContainerDocument& container)
{
    if (!container.linkedHfAuto) { return false; }
    MmioEndpoint* endpoint = ExternalVariableEngine::instance()
                                 .endpointByFourChar(QStringLiteral("QxG4"));
    if (!endpoint) { return false; }
    const QString guid = endpoint->guid().toString(QUuid::WithoutBraces);
    bool changed = false;
    for (ContentEntry& entry : container.contents) {
        bool entryChanged = false;
        if (entry.context.contains(QStringLiteral("mmioVariable"))) {
            const QString oldGuid = entry.context.value(QStringLiteral("mmioGuid")).toString();
            if (oldGuid != guid && isDeadEndpointGuid(oldGuid)) {
                entry.context.insert(QStringLiteral("mmioGuid"), guid);
                entryChanged = true;
            }
        }
        QJsonArray variables = entry.context.value(QStringLiteral("mmioVariables")).toArray();
        for (int i = 0; i < variables.size(); ++i) {
            QJsonObject variable = variables.at(i).toObject();
            const QString oldGuid = variable.value(QStringLiteral("guid")).toString();
            if (oldGuid == guid || !isDeadEndpointGuid(oldGuid)) {
                continue;
            }
            variable.insert(QStringLiteral("guid"), guid);
            variables[i] = variable;
            entryChanged = true;
        }
        if (entryChanged) {
            if (!variables.isEmpty()) {
                entry.context.insert(QStringLiteral("mmioVariables"), variables);
            }
            changed = true;
        }
    }
    return changed;
}

bool repairHelperContainerBindings(WorkspaceDocument& document)
{
    bool changed = false;
    for (ContainerDocument& container : document.containers) {
        changed = rebindWaveNodeItems(container) || changed;
        changed = rebindHfAutoItems(container) || changed;
    }
    return changed;
}

QJsonObject faceEntryToJson(const ContentEntry& entry)
{
    return QJsonObject{
        {QStringLiteral("id"), entry.id},
        {QStringLiteral("typeId"), entry.typeId},
        {QStringLiteral("name"), entry.name},
        {QStringLiteral("context"), entry.context},
        {QStringLiteral("config"), entry.config},
        {QStringLiteral("extensions"), entry.extensions},
        {QStringLiteral("canvasRect"), QJsonArray{entry.canvasRect.x(), entry.canvasRect.y(),
                                                  entry.canvasRect.width(), entry.canvasRect.height()}},
        {QStringLiteral("paintOrder"), entry.paintOrder},
        {QStringLiteral("visible"), entry.visible}};
}

ContentEntry faceEntryFromJson(const QJsonObject& object)
{
    ContentEntry entry;
    entry.id = object.value(QStringLiteral("id")).toString();
    entry.typeId = object.value(QStringLiteral("typeId")).toString();
    entry.name = object.value(QStringLiteral("name")).toString();
    entry.context = object.value(QStringLiteral("context")).toObject();
    entry.config = object.value(QStringLiteral("config")).toObject();
    entry.extensions = object.value(QStringLiteral("extensions")).toObject();
    const QJsonArray rect = object.value(QStringLiteral("canvasRect")).toArray();
    if (rect.size() == 4) {
        entry.canvasRect = QRectF(rect.at(0).toDouble(), rect.at(1).toDouble(),
                                  rect.at(2).toDouble(), rect.at(3).toDouble());
    }
    entry.paintOrder = object.value(QStringLiteral("paintOrder")).toInt();
    entry.visible = object.value(QStringLiteral("visible")).toBool(true);
    return entry;
}

// Replace a helper container's imported Thetis items with one native applet
// entry. The face layout travels in the container's extensions, so restarting
// rebuilds the same face without a .dat import and without the legacy canvas
// reflow. Returns true when the document needs a commit.
bool migrateHelperToApplet(WorkspaceDocument& document, ContainerContentRegistry* registry,
                           const QString& helper, const QString& appletType,
                           const QString& faceKey)
{
    if (!registry) { return false; }
    QWidget* view = registry->singletonView(appletType);
    auto* wave = qobject_cast<WaveNodeApplet*>(view);
    auto* hf = qobject_cast<HfAutoApplet*>(view);
    if (!wave && !hf) { return false; }

    for (ContainerDocument& container : document.containers) {
        if (container.config.value(QStringLiteral("helperContainer")).toString() != helper) {
            continue;
        }
        const bool native = container.contents.size() == 1
            && container.contents.first().typeId == appletType;
        bool changed = false;
        // The face lives on the applet entry's extensions, which the document
        // codec persists. (Container extensions are not written by the codec.)
        QJsonArray face;
        if (native) {
            face = container.contents.first().extensions.value(faceKey).toArray();
        }
        if (face.isEmpty() && !native) {
            for (const ContentEntry& entry : container.contents) {
                if (entry.typeId.startsWith(QLatin1String("applet:"))) { continue; }
                face.append(faceEntryToJson(entry));
            }
        }
        QVector<ContentEntry> entries;
        entries.reserve(face.size());
        for (int i = 0; i < face.size(); ++i) {
            entries.append(faceEntryFromJson(face.at(i).toObject()));
        }
        if (!entries.isEmpty()) {
            if (wave) { wave->setFace(entries); }
            else { hf->setFace(entries); }
        }
        if (hf) {
            hf->setBackgroundColor(
                container.config.value(QStringLiteral("backgroundColor")).toString());
        }
        if (!native) {
            ContentEntry entry;
            entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            entry.typeId = appletType;
            entry.name = wave ? QStringLiteral("WaveNode") : QStringLiteral("HF-Auto");
            entry.canvasRect = QRectF(0.0, 0.0, 1.0, 1.0);
            entry.visible = true;
            entry.extensions[faceKey] = face;
            container.contents = { entry };
            container.layout = ContentLayout::LegacyCanvas;
            // The shipped helper containers arrive with Lock items on. The
            // native face starts arrangeable, like an unlocked legacy canvas.
            container.lockItemPositions = false;
            changed = true;
        } else if (!face.isEmpty()
                   && container.contents.first().extensions.value(faceKey).toArray().isEmpty()) {
            container.contents.first().extensions[faceKey] = face;
            changed = true;
        }
        return changed;
    }
    return false;
}

// Swap only the two meter items between the shipped cross-needle face and the
// native round dial. Every other item, position, size and z-order stays exactly
// as the operator has it, so selecting a meter style cannot move or overlap the
// rest of the container.
bool applyWaveNodePanelLayout(ContainerDocument& target, const QString& style)
{
    const bool modern = style.compare(QLatin1String("modern"), Qt::CaseInsensitive) == 0;
    const bool celsius = AppSettings::instance()
                             .value(QStringLiteral("Helpers/WaveNodeTempUnit"),
                                    QStringLiteral("C"))
                             .toString()
                             .compare(QLatin1String("F"), Qt::CaseInsensitive) != 0;

    QString guid;
    if (MmioEndpoint* ep = ExternalVariableEngine::instance()
                               .endpointByFourChar(QStringLiteral("Zjjg"))) {
        guid = ep->guid().toString(QUuid::WithoutBraces);
    }

    for (ContentEntry& entry : target.contents) {
        if (modern && entry.typeId == QLatin1String("meter.crossNeedle")) {
            // Keep the complete cross-needle record so Classic can restore the
            // exact face, calibration and bindings without re-importing
            // anything (and without touching any other item).
            entry.config[QStringLiteral("waveNodeCrossRecord")] =
                entry.config.value(QStringLiteral("legacyRecord"));
            entry.config[QStringLiteral("waveNodeCrossContext")] = entry.context;
            entry.config[QStringLiteral("waveNodeCrossExtensions")] = entry.extensions;

            const int sensor = entry.canvasRect.center().x() < 0.5 ? 0 : 1;
            const int n = sensor + 1;
            entry.typeId = QStringLiteral("WAVENODEROUND");
            entry.config[QStringLiteral("legacyRecord")] =
                QStringLiteral("WAVENODEROUND|%1|%2|%3|%4|%5|%6|%7")
                    .arg(entry.canvasRect.x()).arg(entry.canvasRect.y())
                    .arg(entry.canvasRect.width()).arg(entry.canvasRect.height())
                    .arg(-1).arg(entry.paintOrder).arg(sensor);
            entry.context = QJsonObject{
                {QStringLiteral("mmioGuid"), guid},
                {QStringLiteral("mmioVariable"), QStringLiteral("fwdpwr%1").arg(n)}};
            if (!guid.isEmpty()) {
                entry.context[QStringLiteral("mmioVariables")] = QJsonArray{
                    QJsonObject{{QStringLiteral("guid"), guid},
                                {QStringLiteral("variable"), QStringLiteral("refpwr%1").arg(n)}},
                    QJsonObject{{QStringLiteral("guid"), guid},
                                {QStringLiteral("variable"), QStringLiteral("swr%1").arg(n)}}};
            }
            entry.extensions = QJsonObject{};
        } else if (!modern && entry.typeId == QLatin1String("WAVENODEROUND")
                   && entry.config.contains(QStringLiteral("waveNodeCrossRecord"))) {
            entry.typeId = QStringLiteral("meter.crossNeedle");
            entry.config[QStringLiteral("legacyRecord")] =
                entry.config.value(QStringLiteral("waveNodeCrossRecord"));
            entry.config.remove(QStringLiteral("waveNodeCrossRecord"));
            entry.context = entry.config.value(QStringLiteral("waveNodeCrossContext")).toObject();
            entry.config.remove(QStringLiteral("waveNodeCrossContext"));
            entry.extensions = entry.config.value(QStringLiteral("waveNodeCrossExtensions")).toObject();
            entry.config.remove(QStringLiteral("waveNodeCrossExtensions"));
        }
    }

    // One temperature item per module: show only the selected unit pair.
    // The large imported Amp-In/OuT captions stay hidden because both meter
    // faces draw their own caption.
    for (ContentEntry& entry : target.contents) {
        if (entry.name == QLatin1String("Temp 1 C")
            || entry.name == QLatin1String("Temp 2 C")
            || entry.name == QLatin1String("Overlay Temp 1 C")
            || entry.name == QLatin1String("Overlay Temp 2 C")) {
            entry.visible = celsius;
        } else if (entry.name == QLatin1String("Temp 1 F")
                   || entry.name == QLatin1String("Temp 2 F")
                   || entry.name == QLatin1String("Overlay Temp 1 F")
                   || entry.name == QLatin1String("Overlay Temp 2 F")) {
            entry.visible = !celsius;
        } else if (entry.typeId == QLatin1String("TEXTOVERLAY")
                   && (entry.name == QLatin1String("Overlay 14,60")
                       || entry.name == QLatin1String("Overlay 68,60"))) {
            entry.visible = false;
        }
    }

    target.config[QStringLiteral("waveNodePanel")] =
        modern ? QStringLiteral("modern") : QStringLiteral("classic");
    target.config[QStringLiteral("waveNodeLayoutVersion")] = modern ? 2 : 1;
    // Report success even when the meters were already the requested face, so
    // the caller still commits the unit choice and caption visibility.
    return true;
}

// Keep the two WaveNode round meters tied to the correct side even when an
// older workspace saved both as sensor 2. Left half = sensor 1 (Amp-In),
// right half = sensor 2 (Amp-Out).
bool repairWaveNodeRoundMeters(WorkspaceDocument& document)
{
    const QString style = AppSettings::instance()
                              .value(QStringLiteral("Helpers/WaveNodePanel"),
                                     QStringLiteral("classic"))
                              .toString();
    bool changed = false;
    if (style.compare(QLatin1String("classic"), Qt::CaseInsensitive) == 0) {
        // A workspace left on the round meters while Classic is selected is
        // restored to the shipped cross-needle contents.
        for (ContainerDocument& container : document.containers) {
            if (container.config.value(QStringLiteral("helperContainer")).toString()
                != QLatin1String("helper.wavenode")) {
                continue;
            }
            const bool hasRound = std::any_of(
                container.contents.cbegin(), container.contents.cend(),
                [](const ContentEntry& e) {
                    return e.typeId == QLatin1String("WAVENODEROUND");
                });
            // A cross-needle container is already the classic face. Rebuilding
            // it here only resets a layout the operator may have adjusted.
            if (!hasRound) { continue; }
            if (applyWaveNodePanelLayout(container, QStringLiteral("classic"))) {
                changed = true;
            }
        }
    }
    QString guid;
    if (MmioEndpoint* ep = ExternalVariableEngine::instance()
                               .endpointByFourChar(QStringLiteral("Zjjg"))) {
        guid = ep->guid().toString(QUuid::WithoutBraces);
    }
    for (ContainerDocument& container : document.containers) {
        const bool waveNode = container.config.value(QStringLiteral("helperContainer")).toString()
            == QLatin1String("helper.wavenode");
        if (!waveNode) { continue; }
        for (ContentEntry& entry : container.contents) {
            if (entry.typeId != QLatin1String("WAVENODEROUND")) { continue; }
            const int sensor = entry.canvasRect.center().x() < 0.5 ? 0 : 1;
            const int n = sensor + 1;
            QStringList parts = entry.config.value(QStringLiteral("legacyRecord")).toString()
                                    .split(QLatin1Char('|'));
            if (parts.size() >= 8 && parts[7].toInt() != sensor) {
                parts[7] = QString::number(sensor);
                entry.config[QStringLiteral("legacyRecord")] = parts.join(QLatin1Char('|'));
                changed = true;
            }
            if (!guid.isEmpty()) {
                const QString primary = QStringLiteral("fwdpwr%1").arg(n);
                if (entry.context.value(QStringLiteral("mmioVariable")).toString() != primary) {
                    entry.context[QStringLiteral("mmioVariable")] = primary;
                    entry.context[QStringLiteral("mmioVariables")] = QJsonArray{
                        QJsonObject{{QStringLiteral("guid"), guid},
                                    {QStringLiteral("variable"), QStringLiteral("refpwr%1").arg(n)}},
                        QJsonObject{{QStringLiteral("guid"), guid},
                                    {QStringLiteral("variable"), QStringLiteral("swr%1").arg(n)}}};
                    changed = true;
                }
            }
        }
    }

    return changed;
}

// Where a free container remembered at `at` shows once its pane has grown
// by `grown` since: the axis rule of updateDockedPositions below.
// From Thetis MeterManager.cs:5812-5865 [v2.10.3.15]
QPoint anchoredTopLeft(const QPoint& at, AxisLock lock, const QSize& grown)
{
    switch (lock) {
    case AxisLock::Right:
    case AxisLock::BottomRight:
    case AxisLock::Bottom:
        return at + QPoint(grown.width(), grown.height());
    case AxisLock::BottomLeft:
    case AxisLock::Left:
        return at + QPoint(0, grown.height());
    case AxisLock::TopLeft:
        return at;
    case AxisLock::Top:
    case AxisLock::TopRight:
        return at + QPoint(grown.width(), 0);
    }
    return at;
}

// How long the pane must go without a resize, once showing, before its
// size counts as settled. NereusSDR-original value: the spectrum pane is
// given a second size a few event-loop turns after its first.
constexpr int kPaneSettleMs = 100;
// A container is never placed smaller than this.
constexpr QSize kPlacementMinimum(260, 24);
// The size a container with no size of its own is placed at.
constexpr QSize kPlacementFallbackSize(360, 300);
constexpr int kMaxCascadeSteps = 256;
// How much of a window's header has to be on a screen for the window to
// count as shown there: a piece wide enough to take hold of, and at least
// half the header's height (a header across the seam between two screens
// has that on one of them). NereusSDR-original values.
constexpr int kHeaderReachWidthPx = 48;
constexpr int kHeaderReachHeightPx = ContainerWidget::kTitleBarHeight / 2;

// `wanted`, held inside `bounds` (when there are any), then moved down and
// right by `step` until its top-left is none of `taken`. A step that would
// leave the bounds wraps to their other side.
QRect cascaded(const QRect& wanted, const QRect& bounds, const QVector<QPoint>& taken, int step)
{
    const bool bounded = bounds.isValid();
    const QRect start = bounded ? FloatingContainer::clampedGeometry(wanted, bounds, kPlacementMinimum) : wanted;
    const int spanX = bounded ? qMax(0, bounds.width() - start.width()) + 1 : 0;
    const int spanY = bounded ? qMax(0, bounds.height() - start.height()) + 1 : 0;
    for (int k = 0; k < kMaxCascadeSteps; ++k) {
        QPoint at = start.topLeft() + QPoint(k * step, k * step);
        if (bounded) {
            at.setX(bounds.left() + (at.x() - bounds.left()) % spanX);
            at.setY(bounds.top() + (at.y() - bounds.top()) % spanY);
        }
        if (!taken.contains(at)) {
            return QRect(at, start.size());
        }
    }
    return start;
}
// Shared by Return, first placement and the explicit Tidy Canvas command.
std::optional<QRect> clearCanvasRect(const QRect& start, const QRect& pane,
                                     const QVector<QRect>& others, const QPoint& preferred)
{
    // The least move ends with each coordinate either where it was wanted
    // (held inside the pane) or flush against a side of the pane or of
    // another container, so those are the only places to try.
    QVector<int> lefts{start.x(), pane.left(), pane.right() + 1 - start.width()};
    QVector<int> tops{start.y(), pane.top(), pane.bottom() + 1 - start.height()};
    for (const QRect& other : others) {
        lefts.append(other.left() - start.width());
        lefts.append(other.right() + 1);
        tops.append(other.top() - start.height());
        tops.append(other.bottom() + 1);
    }
    std::optional<QRect> best;
    qint64 bestMoved = 0;
    for (const int left : lefts) {
        for (const int top : tops) {
            const QRect at(QPoint(left, top), start.size());
            if (!pane.contains(at)) {
                continue;
            }
            const bool covers = std::any_of(others.cbegin(), others.cend(),
                [&at](const QRect& other) { return other.intersects(at); });
            if (covers) {
                continue;
            }
            const QPoint moved = at.topLeft() - preferred;
            const qint64 distance = qint64(moved.x()) * moved.x() + qint64(moved.y()) * moved.y();
            if (!best || distance < bestMoved) {
                best = at;
                bestMoved = distance;
            }
        }
    }
    return best;
}

// Starter dimensions in logical pixels, based on the Mac blank-canvas
// walk. The pan needs room for the full flag beside its left toolbar.
// Give the S-meter its own width for the signed dBm scale. These are
// opening sizes only, never constraints on a manual resize or restore.
QSize canvasPanelSize(const ContainerDocument& panel, QSize size)
{
    constexpr QSize kPanStart(820, 400);
    constexpr int kMeterWidth = 600;
    if (panel.layout != ContentLayout::VerticalStack) {
        return size;
    }
    for (const ContentEntry& entry : panel.contents) {
        if (!entry.visible) {
            continue;
        }
        if (entry.typeId == QLatin1String(PanadapterContent::kTypeId)) {
            size = size.expandedTo(kPanStart);
        } else if (entry.typeId == QLatin1String("meter.sMeter")
                   || entry.typeId == QLatin1String("SMeterPreset")) {
            size.setWidth(qMax(size.width(), kMeterWidth));
        }
    }
    return size;
}

// Scale to Window: the factor and offset that show a layout made for `base`
// in `pane`, its proportions kept and centred. Never below
// kMinWindowScale; never above the largest container zoom.
struct WindowFit {
    double scale = 1.0;
    QPointF offset;
};
WindowFit windowFit(const QSize& base, const QSize& pane)
{
    if (base.isEmpty() || pane.isEmpty()) {
        return {};
    }
    const double fit = std::min(double(pane.width()) / base.width(), double(pane.height()) / base.height());
    const double scale = std::clamp(fit, ContainerManager::kMinWindowScale, WidgetZoom::kMaximum);
    return {scale, QPointF((pane.width() - base.width() * scale) / 2.0,
                           (pane.height() - base.height() * scale) / 2.0)};
}
} // namespace

ContainerManager::ContainerManager(QWidget* dockParent, QSplitter* splitter,
                                   QObject* parent)
    : QObject(parent)
    , m_dockParent(dockParent)
    , m_splitter(splitter)
{
    m_screens = ScreenSource::system();
    m_hfHelperEnabled = AppSettings::instance().value(QStringLiteral("Helpers/HfAutoEnabled"), false).toBool();
    m_waveNodeHelperEnabled = AppSettings::instance().value(QStringLiteral("Helpers/WaveNodeEnabled"), false).toBool();
    // Every meter announced for polling (created, restored, rebuilt or
    // moved) starts in the current transmit state, so an item loaded or
    // added while transmitting does not wait for the next change.
    connect(this, &ContainerManager::meterReadyForPolling, this, [this](MeterWidget* meter) {
        if (meter) {
            meter->setItemTxState(m_transmitting);
        }
    });
    m_geometryCommit.setSingleShot(true);
    m_geometryCommit.setInterval(200);
    connect(&m_geometryCommit, &QTimer::timeout, this, &ContainerManager::saveState);
    m_paneSettle.setSingleShot(true);
    m_paneSettle.setInterval(kPaneSettleMs);
    connect(&m_paneSettle, &QTimer::timeout, this, [this] {
        // Only a pane that is showing has been through its window's first
        // layout; a hidden one is asked again when it shows or resizes.
        if (m_dockParent && m_dockParent->isVisible()) {
            m_paneSettled = true;
            m_provisionalPane.clear();
        }
    });
    // A top-level pane is laid out at once.
    m_paneSettled = m_dockParent && m_dockParent->isWindow();
    if (m_dockParent) {
        // Free containers are shown again whenever the pane resizes, and a
        // child pane has no size of its own before its first resize.
        m_dockParent->installEventFilter(this);
        connect(m_dockParent, &QObject::destroyed, this, [this] { m_dockParent = nullptr; });
    }
    // Queued: the screen list is read once the change has been applied.
    connect(qApp, &QGuiApplication::screenRemoved, this, [this](QScreen *) { screensChanged(); },
            Qt::QueuedConnection);
    connect(qApp, &QGuiApplication::screenAdded, this, [this](QScreen *) { screensChanged(); },
            Qt::QueuedConnection);
    // A floating window's maximum size is all the screens together; it is
    // kept current as they come, go (screensChanged) and change.
    connect(qApp, &QGuiApplication::screenAdded, this, &ContainerManager::watchScreen);
    const QList<QScreen*> present = QGuiApplication::screens();
    for (QScreen* screen : present) {
        watchScreen(screen);
    }
#ifdef Q_OS_WIN
    m_floatMoveFilter = new FloatMoveFilter(this);
    qApp->installNativeEventFilter(m_floatMoveFilter);
#endif
    qCDebug(lcContainer) << "ContainerManager created";
}

void ContainerManager::setPreviewPoller(MeterPoller* poller) { m_previewPoller=poller; }
MeterPoller* ContainerManager::previewPoller() const { return m_previewPoller; }

ContainerManager::~ContainerManager()
{
    m_geometryCommit.stop();
#ifdef Q_OS_WIN
    if (m_floatMoveFilter) {
        qApp->removeNativeEventFilter(m_floatMoveFilter);
        delete m_floatMoveFilter;
        m_floatMoveFilter = nullptr;
    }
#endif
    if (m_store) { disconnect(m_store, nullptr, this, nullptr); }
    if (m_registry) { disconnect(m_registry, nullptr, this, nullptr); }
    for (auto* c : m_containers) { if (auto* host = contentHost(c->id())) { host->releaseViews(); } }
    const auto forms=m_floatingForms.values();
    for (auto* form : forms) { delete form; }
    qCDebug(lcContainer) << "ContainerManager destroyed ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â" << m_containers.size() << "containers";
}

// Nereus-origin structured route: commit first, project only committed snapshots.
ContainerWorkspaceStore* ContainerManager::workspaceStore() const { return m_store; }
ContainerContentRegistry* ContainerManager::contentRegistry() const { return m_registry; }
void ContainerManager::setWorkspaceAdapter(ContainerWorkspaceStore* store, ContainerContentRegistry* registry)
{
    m_geometryCommit.stop();
    m_pendingGeometry.clear();
    m_documentGeometry.clear();
    m_rememberedGeometry.clear();
    m_rememberedPane.clear();
    m_documentPane.clear();
    m_documentScreen.clear();
    m_documentSizing.clear();
    m_interactionStart.clear();
    m_provisionalPane.clear();
    m_rememberedScreen.clear();
    m_displaced.clear();
    if (m_store) { disconnect(m_store, nullptr, this, nullptr); }
    if (m_registry) { disconnect(m_registry, nullptr, this, nullptr); }
    if (m_arrange) {
        delete m_arrange;
        m_arrange = nullptr;
    }
    m_store = store; m_registry = registry;
    if (!store || !registry) { return; }
    m_arrange = new ContainerArrangeController(*store, this, this);
    m_storageError = store->loadError();
    connect(store, &ContainerWorkspaceStore::committed, this, [this] {
        if (ProfileSwitchTrace::active()) {
            qCDebug(lcContainerTiming).noquote() << QStringLiteral("profile switch: reconcile trigger = store committed (reconciling %1)").arg(m_reconciling);
        }
        reconcileWorkspace(m_store->snapshot());
    });
    const auto recoverLoadedWorkspace = [this] {
        // A good reload ended a state that refused every save. Saving resumes
        // at once (geometry capture waits on m_storageError), from the layout
        // as read rather than from what was on screen before it.
        m_storageError.clear();
        if (!m_reconciling && m_store) { reconcileWorkspace(m_store->snapshot()); }
    };
    connect(store, &ContainerWorkspaceStore::blockedChanged, this, [recoverLoadedWorkspace](const QString& reason) {
        if (reason.isEmpty()) { recoverLoadedWorkspace(); }
    });
    connect(store, &ContainerWorkspaceStore::loaded, this, [this, recoverLoadedWorkspace] {
        if (!m_storageError.isEmpty()) { recoverLoadedWorkspace(); }
    });
    connect(registry, &ContainerContentRegistry::runtimeChanged, this, [this] {
        if (ProfileSwitchTrace::active()) {
            qCDebug(lcContainerTiming).noquote() << QStringLiteral("profile switch: reconcile trigger = registry runtimeChanged (reconciling %1)").arg(m_reconciling);
        }
        if (!m_reconciling && m_store) { reconcileWorkspace(m_store->snapshot()); }
    });
    if (m_splitter) {
        m_splitter->installEventFilter(this);
        connect(m_splitter, &QSplitter::splitterMoved, this, [this] {
            if (!m_reconciling) { m_geometryCommit.start(); }
        });
    }
}
ContainerContentHost* ContainerManager::contentHost(const QString& id) const
{
    auto* c = container(id);
    return c ? qobject_cast<ContainerContentHost*>(c->content()) : nullptr;
}

GroupContainerHost* ContainerManager::groupHost(const QString& id) const
{
    return m_groupHosts.value(id, nullptr);
}

bool ContainerManager::isGroupHost(const ContainerDocument& document)
{
    return document.groupLayout == QLatin1String("vertical")
        || document.groupLayout == QLatin1String("horizontal");
}

bool ContainerManager::isGroupChild(const ContainerDocument& document)
{
    return !document.groupParentId.isEmpty();
}

void ContainerManager::clearGroupHost(const QString& id)
{
    if (auto* host = m_groupHosts.take(id)) {
        if (auto* c = container(id); c && c->content() == host) {
            // The container is being destroyed; drop the host without
            // touching the child containers it may still show.
            host->setParent(nullptr);
            host->deleteLater();
        }
    }
}
CommitResult ContainerManager::commitWorkspace(const WorkspaceDocument& document, quint64 expectedRevision)
{
    if (!m_store || !m_registry) {
        qCWarning(lcContainer) << "Container workspace commit refused: Invalid - No workspace adapter";
        return {CommitStatus::Invalid, 0, QStringLiteral("No workspace adapter")};
    }
    // Existing duplicate singleton records remain recoverable; transactions may
    // repair them, but cannot create another supported singleton placement.
    QHash<QString, int> oldCounts, counts;
    for (const auto& c : m_store->snapshot().containers) { for (const auto& e : c.contents) { ++oldCounts[e.typeId]; } }
    for (const auto& c : document.containers) { for (const auto& e : c.contents) { ++counts[e.typeId]; } }
    for (const auto& d : m_registry->descriptors()) {
        if (d.singleton && counts.value(d.typeId) > 1 && counts.value(d.typeId) > oldCounts.value(d.typeId)) {
            const QString reason = QStringLiteral("%1 already has a placement").arg(d.title);
            qCWarning(lcContainer).noquote() << "Container workspace commit refused: Invalid -" << reason;
            return {CommitStatus::Invalid, expectedRevision, reason};
        }
    }
    WorkspaceDocument saved = document;
    // A removed/re-imported container can leave the main panel's ID stale.
    // Repair it here so every later edit (helper enable, new container,
    // move) can still commit instead of failing validation forever.
    if (!saved.mainContainerId.isEmpty()) {
        bool mainPresent = false;
        for (const auto& container : saved.containers) {
            if (container.id == saved.mainContainerId) { mainPresent = true; break; }
        }
        if (!mainPresent) {
            QString repaired;
            for (const auto& container : saved.containers) {
                if (!container.config.value(QStringLiteral("helperContainer")).toString().isEmpty()) {
                    continue;
                }
                repaired = container.id;
                if (container.dockMode == DockMode::PanelDocked) { break; }
            }
            if (repaired.isEmpty() && !saved.containers.isEmpty()) {
                repaired = saved.containers.first().id;
            }
            qCWarning(lcContainer) << "Workspace mainContainerId" << saved.mainContainerId
                                   << "was stale; repaired to" << repaired;
            saved.mainContainerId = repaired;
        }
    }
    if (!lockApplies()) {
        clearLocks(saved);
    }
    if (!revealApplies()) {
        hideRevealHeaders(saved);
    }
    recordHomes(saved);
    placeNewlyFree(saved);
    const CommitResult result = m_store->commit(saved, expectedRevision);
    if (result.status != CommitStatus::Saved) {
        m_storageError = result.error;
        if (!m_refusalShownByCaller) { emit workspaceError(result.error); }
    }
    else { m_storageError.clear(); }
    return result;
}
void ContainerManager::recordHomes(WorkspaceDocument& saved) const
{
    const WorkspaceDocument before = m_store->snapshot();
    for (auto& d : saved.containers) {
        if (d.dockMode != DockMode::Floating) {
            // Only a window has a place to go back to.
            d.home.reset();
            continue;
        }
        if (d.home || d.popOutShell || !WorkspacePreview::enabled()) {
            continue;
        }
        const auto was = std::find_if(before.containers.cbegin(), before.containers.cend(),
            [&d](const ContainerDocument& value) { return value.id == d.id; });
        if (was == before.containers.cend() || was->dockMode == DockMode::Floating) {
            // Created as a window, or already one.
            continue;
        }
        ContainerHome home;
        home.dockMode = was->dockMode;
        if (was->dockMode == DockMode::PanelDocked) {
            home.edge = was->edge;
            // Its neighbours in the strip: document order is strip order.
            QStringList strip;
            for (const auto& other : before.containers) {
                if (other.dockMode == DockMode::PanelDocked && other.edge == was->edge) {
                    strip.append(other.id);
                }
            }
            const int at = strip.indexOf(d.id);
            home.beforeId = strip.value(at - 1);
            home.afterId = strip.value(at + 1);
        } else {
            // The place the operator gave it, not where it is shown, with
            // the pane that place is read against.
            home.geometry = m_rememberedGeometry.value(d.id, was->geometry);
            if (!home.geometry.isValid()) {
                continue;
            }
            if (m_rememberedPane.contains(d.id)) {
                home.geometryPane = m_rememberedPane.value(d.id);
            } else {
                home.geometryPane = was->geometryPane;
            }
        }
        d.home = home;
    }
}

// ---- from upstream: applyEdgeDocking ----
void ContainerManager::applyEdgeDocking(bool offered)
{
    if (!m_edgeArea) {
        return;
    }
    for (DockEdge edge : {DockEdge::Left, DockEdge::Right, DockEdge::Top, DockEdge::Bottom}) {
        m_edgeArea->setEdgeTargetable(edge, offered);
    }
}

// ---- from upstream: applyGroupSelection ----
void ContainerManager::applyGroupSelection()
{
    // Only shown free containers can be in a group.
    for (auto it = m_groupSelection.begin(); it != m_groupSelection.end();) {
        ContainerWidget* c = container(*it);
        it = c && c->isOverlayDocked() && !c->isHidden() ? std::next(it) : m_groupSelection.erase(it);
    }
    for (auto it = m_containers.cbegin(); it != m_containers.cend(); ++it) {
        if (it.value()) {
            it.value()->setGroupSelected(m_groupSelection.contains(it.key()));
        }
    }
    if (!m_groupSelection.isEmpty() && !m_clearSelectionShortcut && m_dockParent) {
        // Esc clears the selection, in the window the canvas is in.
        m_clearSelectionShortcut = new QShortcut(QKeySequence(Qt::Key_Escape), m_dockParent);
        m_clearSelectionShortcut->setContext(Qt::WindowShortcut);
        connect(m_clearSelectionShortcut, &QShortcut::activated, this, &ContainerManager::clearGroupSelection);
    }
    if (m_clearSelectionShortcut) {
        m_clearSelectionShortcut->setEnabled(!m_groupSelection.isEmpty());
    }
    emit groupSelectionChanged(groupSelection());
}

// ---- from upstream: canvasColor ----
QColor ContainerManager::canvasColor() const
{
    return m_store ? QColor(m_store->snapshot().arrangement.canvasColor) : QColor();
}

// ---- from upstream: canvasScaleToWindow ----
bool ContainerManager::canvasScaleToWindow() const
{
    return m_store && m_store->snapshot().arrangement.scaleToWindow;
}

// ---- from upstream: clearGroupSelection ----
void ContainerManager::clearGroupSelection()
{
    if (m_groupSelection.isEmpty()) {
        return;
    }
    m_groupSelection.clear();
    applyGroupSelection();
}

// ---- from upstream: fitNewCanvasPanel ----
void ContainerManager::fitNewCanvasPanel(WorkspaceDocument& draft, const QString& id) const
{
    if (!m_dockParent || !dockParentLaidOut()) {
        return;
    }
    const QSize pane = m_dockParent->size();
    for (ContainerDocument& panel : draft.containers) {
        if (panel.id != id || panel.dockMode != DockMode::OverlayDocked || panel.locked) {
            continue;
        }
        const QSize size = canvasPanelSize(panel, panel.geometry.size()).boundedTo(pane);
        QRect wanted(QPoint(), size);
        wanted.moveCenter(panel.geometry.center());
        panel.geometry = nearestClearFreeRect(wanted, id);
        panel.geometryPane = pane;
        return;
    }
}

// ---- from upstream: groupSelection ----
QStringList ContainerManager::groupSelection() const
{
    QStringList ids = m_groupSelection.values();
    ids.sort();
    return ids;
}

// ---- from upstream: handleSelectionBand ----
bool ContainerManager::handleSelectionBand(QEvent* event)
{
    if (!m_dockParent || !arranging()) {
        return false;
    }
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto* me = static_cast<QMouseEvent*>(event);
        const QPoint at = me->position().toPoint();
        // Only on empty canvas: a press on a container is the container's.
        if (me->button() != Qt::LeftButton || m_dockParent->childAt(at)) {
            return false;
        }
        m_bandPressed = true;
        m_bandOrigin = at;
        return true;
    }
    case QEvent::MouseMove: {
        if (!m_bandPressed) { return false; }
        const QPoint at = static_cast<QMouseEvent*>(event)->position().toPoint();
        if (!m_selectionBand && (at - m_bandOrigin).manhattanLength() < QApplication::startDragDistance()) {
            return true;
        }
        if (!m_selectionBand) {
            m_selectionBand = new QRubberBand(QRubberBand::Rectangle, m_dockParent);
        }
        m_selectionBand->setGeometry(QRect(m_bandOrigin, at).normalized());
        m_selectionBand->show();
        m_selectionBand->raise();
        return true;
    }
    case QEvent::MouseButtonRelease: {
        if (!m_bandPressed) { return false; }
        m_bandPressed = false;
        auto* me = static_cast<QMouseEvent*>(event);
        const bool adding = me->modifiers() & (Qt::ControlModifier | Qt::MetaModifier | Qt::ShiftModifier);
        if (m_selectionBand && m_selectionBand->isVisible()) {
            const QRect box = m_selectionBand->geometry();
            m_selectionBand->hide();
            QSet<QString> picked = adding ? m_groupSelection : QSet<QString>();
            for (auto it = m_containers.cbegin(); it != m_containers.cend(); ++it) {
                ContainerWidget* c = it.value();
                if (c && c->isOverlayDocked() && c->parentWidget() == m_dockParent && c->isVisible()
                    && c->geometry().intersects(box)) {
                    picked.insert(it.key());
                }
            }
            m_groupSelection = picked;
            applyGroupSelection();
        } else if (!adding) {
            // A click on empty canvas clears the selection.
            clearGroupSelection();
        }
        return true;
    }
    default:
        return false;
    }
}

// ---- from upstream: moveGroupBy ----
QPoint ContainerManager::moveGroupBy(QPoint delta)
{
    if (!m_dockParent || m_groupStart.isEmpty()) {
        return delta;
    }
    // The group's box where the drag began; the offset is held so all of
    // it stays on the canvas (a group wider than the canvas keeps its left
    // or top edge on it).
    QRect bounds;
    for (auto it = m_groupStart.cbegin(); it != m_groupStart.cend(); ++it) {
        if (const ContainerWidget* c = container(it.key())) {
            bounds |= QRect(it.value(), c->size());
        }
    }
    const QSize pane = m_dockParent->size();
    const auto hold = [](int d, int low, int high) { return high < low ? low : std::clamp(d, low, high); };
    delta.setX(hold(delta.x(), -bounds.left(), pane.width() - bounds.right() - 1));
    delta.setY(hold(delta.y(), -bounds.top(), pane.height() - bounds.bottom() - 1));
    QScopedValueRollback<bool> guard(m_reconciling, true);
    for (auto it = m_groupStart.cbegin(); it != m_groupStart.cend(); ++it) {
        if (ContainerWidget* c = container(it.key()); c && c->pos() != it.value() + delta) {
            c->move(it.value() + delta);
        }
    }
    return delta;
}

// ---- from upstream: openContainerSettings ----
void ContainerManager::openContainerSettings(ContainerWidget* container, const QString& entryId)
{
    // The dialog opens once the menu that asked for it has returned,
    // and belongs to the main window, never to the container's shell:
    // Remove and Apply delete the container and its shell while the
    // dialog is still open, and a dialog on the stack owned by the
    // shell was freed with it (JJ 2026-10-09, "pointer being freed
    // was not allocated").
    QMetaObject::invokeMethod(this, [this, entryId, view = QPointer<ContainerWidget>(container)] {
        if (!view || this->container(view->id()) != view.data()) {
            return;
        }
        QWidget* shell = view->window();
        QWidget* owner = m_dockParent ? m_dockParent->window() : nullptr;
        // Owned by ScopedChildWidget: freed once even if the parent dies in exec().
        ScopedChildWidget<ContainerSettingsDialog> dialogOwner(view.data(), owner, this);
        ContainerSettingsDialog& dialog = *dialogOwner.get();
        if (!entryId.isEmpty() && !dialog.selectDraftEntry(entryId)) { return; }
        if (shell && shell != owner) {
            // Over the shell, where it opened when the shell owned it.
            if (shell->windowFlags().testFlag(Qt::WindowStaysOnTopHint)) {
                dialog.setWindowFlag(Qt::WindowStaysOnTopHint);
            }
            QRect frame(QPoint(), dialog.size());
            frame.moveCenter(shell->geometry().center());
            dialog.move(frame.topLeft());
        }
        dialog.exec();
    }, Qt::QueuedConnection);
}

// ---- from upstream: panAreaShown ----
bool ContainerManager::panAreaShown() const
{
    return !(m_store && m_store->snapshot().arrangement.panAreaHidden);
}

// ---- from upstream: placeNewlyFree ----
void ContainerManager::placeNewlyFree(WorkspaceDocument& saved) const
{
    if (!m_store || !m_dockParent || !dockParentLaidOut()) {
        return;
    }
    const QRect pane(QPoint(), m_dockParent->size());
    const WorkspaceDocument before = m_store->snapshot();
    for (ContainerDocument& d : saved.containers) {
        if (d.dockMode != DockMode::OverlayDocked) {
            continue;
        }
        const auto was = std::find_if(before.containers.cbegin(), before.containers.cend(),
                                      [&d](const ContainerDocument& b) { return b.id == d.id; });
        const bool becameFree = was == before.containers.cend() || was->dockMode != DockMode::OverlayDocked;
        // A place already saved against a pane (a profile's free cards, a
        // strip drop) is that pane's place, including a card that hangs
        // past the edge. The pane on screen here is still the previous
        // profile's, strips and all: judging a canvas card against it, or
        // against its own pane when the card hangs past that pane, centred
        // it. A window's screen place has no pane size, and is centred when
        // it does not lie in the pane.
        const bool savedAgainstAPane = d.geometry.isValid() && d.geometryPane
            && d.geometryPane->width() > 0 && d.geometryPane->height() > 0;
        if (!becameFree || savedAgainstAPane || (d.geometry.isValid() && pane.contains(d.geometry))) {
            continue;
        }
        // As Place Free puts one: its size where known, in the middle, off
        // any spot another free container has.
        constexpr QSize kFallback(360, 300);
        QSize size = d.geometry.isValid() ? d.geometry.size() : kFallback;
        if (const ContainerWidget* c = container(d.id); !d.geometry.isValid() && c && c->width() > 0) {
            size = c->size();
        }
        size = size.boundedTo(pane.size());
        const QPoint origin(qMax(0, (pane.width() - size.width()) / 2),
                            qMax(0, (pane.height() - size.height()) / 2));
        d.geometry = defaultFreeRect(QRect(origin, size), d.id);
        d.geometryPane.reset();
        d.screen.reset();
    }
}

// ---- from upstream: setCanvasColor ----
void ContainerManager::setCanvasColor(const QColor& color)
{
    const QString name = color.isValid() ? color.name(QColor::HexRgb) : QString();
    if (!m_store || m_reconciling || m_store->snapshot().arrangement.canvasColor == name) {
        return;
    }
    WorkspaceDocument draft = m_store->snapshot();
    draft.arrangement.canvasColor = name;
    // The reconcile this commit runs announces the change.
    commitWorkspace(draft, draft.revision);
}

// ---- from upstream: setCanvasScaleToWindow ----
void ContainerManager::setCanvasScaleToWindow(bool on)
{
    if (!m_store || m_reconciling || m_store->snapshot().arrangement.scaleToWindow == on) {
        return;
    }
    WorkspaceDocument draft = m_store->snapshot();
    draft.arrangement.scaleToWindow = on;
    // The reconcile this commit runs announces the change and re-places.
    commitWorkspace(draft, draft.revision);
}

// ---- from upstream: setCopyTargets ----
void ContainerManager::setCopyTargets(std::function<QVector<std::pair<QString, QString>>()> targets)
{
    m_copyTargets = std::move(targets);
    for (auto* c : std::as_const(m_containers)) {
        c->setCopyTargets(m_copyTargets);
    }
}

// ---- from upstream: setGroupSelection ----
void ContainerManager::setGroupSelection(const QStringList& ids)
{
    m_groupSelection = QSet<QString>(ids.cbegin(), ids.cend());
    applyGroupSelection();
}

// ---- from upstream: setPanAreaShown ----
void ContainerManager::setPanAreaShown(bool shown)
{
    if (!m_store || m_reconciling || panAreaShown() == shown) {
        return;
    }
    WorkspaceDocument draft = m_store->snapshot();
    draft.arrangement.panAreaHidden = !shown;
    // The reconcile this commit runs announces the change.
    commitWorkspace(draft, draft.revision);
}

// ---- from upstream: tidyCanvas ----
bool ContainerManager::tidyCanvas()
{
    if (!m_store || m_reconciling || !m_dockParent || !dockParentLaidOut()) {
        return false;
    }
    WorkspaceDocument draft = m_store->snapshot();
    const QRect pane(QPoint(), m_dockParent->size());
    QVector<QRect> fixed;
    QVector<ContainerDocument*> movable;
    for (ContainerDocument& panel : draft.containers) {
        const ContainerWidget* widget = container(panel.id);
        if (panel.dockMode != DockMode::OverlayDocked || !panel.visible || !widget
            || widget->isHidden() || widget->parentWidget() != m_dockParent) {
            continue;
        }
        if (widget->geometryInteractionActive()) {
            return false;
        }
        if (panel.locked) {
            fixed.append(widget->geometry());
            continue;
        }
        panel.geometry.setSize(canvasPanelSize(panel, widget->size()).boundedTo(pane.size()));
        movable.append(&panel);
    }
    if (movable.isEmpty()) {
        return true;
    }
    const auto pack = [&]() {
        // Pack large surfaces first, preserving document order for equal sizes.
        // Retry without gutters before refusing the whole operation.
        std::stable_sort(movable.begin(), movable.end(), [](const ContainerDocument* a, const ContainerDocument* b) {
            return qint64(a->geometry.width()) * a->geometry.height()
                 > qint64(b->geometry.width()) * b->geometry.height();
        });
        for (const int gap : {EdgeDockStrip::kGapPx, 0}) {
            const QMargins margin(gap, gap, gap, gap);
            QVector<QRect> occupied;
            for (const QRect& rect : fixed) {
                occupied.append(rect.marginsAdded(margin));
            }
            bool fits = true;
            for (ContainerDocument* panel : movable) {
                const QRect wanted(QPoint(), panel->geometry.size());
                const std::optional<QRect> place = clearCanvasRect(wanted, pane, occupied, QPoint());
                if (!place) {
                    fits = false;
                    break;
                }
                panel->geometry = *place;
                panel->geometryPane = pane.size();
                occupied.append(place->marginsAdded(margin));
            }
            if (fits) {
                return true;
            }
        }
        return false;
    };
    if (!pack()) {
        // On a laptop a tall, single-pan panel can leave too little room
        // for a second row. Only explicit Tidy may reclaim that extra height.
        bool shortened = false;
        for (ContainerDocument* panel : movable) {
            if (panel->contents.size() != 1) {
                continue;
            }
            const int startHeight = canvasPanelSize(*panel, QSize(0, 0)).height();
            if (startHeight > 0 && panel->geometry.height() > startHeight) {
                panel->geometry.setHeight(startHeight);
                shortened = true;
            }
        }
        if (!shortened || !pack()) {
            return false;
        }
    }
    return commitWorkspace(draft, draft.revision).status == CommitStatus::Saved;
}

// ---- from upstream: toggleGroupSelected ----
void ContainerManager::toggleGroupSelected(const QString& id)
{
    if (!m_groupSelection.remove(id)) {
        m_groupSelection.insert(id);
    }
    applyGroupSelection();
}

// ---- from upstream: unscaledPlace ----
QRect ContainerManager::unscaledPlace(const QString& id, const QRect& live) const
{
    if (!m_scaleToWindowAnnounced || !m_dockParent || !m_rememberedPane.contains(id)
        || m_provisionalPane.contains(id)) {
        return live;
    }
    const WindowFit fit = windowFit(m_rememberedPane.value(id), m_dockParent->size());
    if (std::abs(fit.scale - 1.0) < 1e-6 && fit.offset.isNull()) {
        return live;
    }
    const QPointF topLeft = (QPointF(live.topLeft()) - fit.offset) / fit.scale;
    return QRect(QPoint(int(std::lround(topLeft.x())), int(std::lround(topLeft.y()))),
                 QSize(int(std::lround(live.width() / fit.scale)), int(std::lround(live.height() / fit.scale))));
}


bool ContainerManager::returnHome(const QString& id)
{
    if (!m_store || m_reconciling) {
        return true;
    }
    WorkspaceDocument draft = m_store->snapshot();
    const auto self = std::find_if(draft.containers.begin(), draft.containers.end(),
        [&id](const ContainerDocument& value) { return value.id == id; });
    if (self == draft.containers.end() || self->dockMode != DockMode::Floating) {
        return true;
    }
    const std::optional<ContainerHome> home = self->home;
    if (home && home->dockMode == DockMode::OverlayDocked && home->geometry.isValid()) {
        // Its rect with the pane that rect was placed in: shown from them,
        // it is where it was showing, whatever size the pane has now.
        QRect place = home->geometry;
        std::optional<QSize> placedIn = home->geometryPane;
        if (dockParentLaidOut()) {
            const QSize pane = m_dockParent->size();
            const QRect showing(anchoredTopLeft(place.topLeft(), self->anchor, pane - placedIn.value_or(pane)),
                                place.size());
            if (!QRect(QPoint(0, 0), pane).contains(showing)) {
                // The spot is no longer inside the pane: the nearest place
                // that is and covers no other free container, placed for
                // the pane as it is now.
                place = nearestClearFreeRect(showing, id);
                placedIn.reset();
            }
        }
        self->dockMode = DockMode::OverlayDocked;
        self->geometry = place;
        self->geometryPane = placedIn;
        self->screen.reset();
        self->home.reset();
        commitWorkspace(draft, draft.revision);
        return true;
    }
    if (!home && id == draft.mainContainerId) {
        return false;
    }
    // Its own strip; with no home, the edge it was last docked to (a group
    // keeps Bottom, for example), else the default.
    DockEdge edge = self->edge;
    if (home) {
        edge = home->edge;
    }
    QStringList strip;
    for (const auto& d : draft.containers) {
        if (d.id != id && d.dockMode == DockMode::PanelDocked && d.edge == edge) {
            strip.append(d.id);
        }
    }
    // After the neighbour it had before it; else before the one it had
    // after it; else at the end. An empty strip opens again with it.
    int index = -1;
    if (home) {
        const int before = home->beforeId.isEmpty() ? -1 : strip.indexOf(home->beforeId);
        const int after = home->afterId.isEmpty() ? -1 : strip.indexOf(home->afterId);
        if (before >= 0) {
            index = before + 1;
        } else if (after >= 0) {
            index = after;
        }
    }
    moveContainerToEdge(id, edge, index);
    return true;
}

bool ContainerManager::lockApplies()
{
    // Locks are part of both looks. The workspace look used to clear them
    // because it had no padlock; the container settings now offer Lock and
    // Lock item positions in either look, so a saved lock is honoured.
    return true;
}
bool ContainerManager::clearLocks(WorkspaceDocument& document)
{
    bool cleared = false;
    for (auto& container : document.containers) {
        cleared = cleared || container.locked;
        container.locked = false;
    }
    return cleared;
}
bool ContainerManager::revealApplies()
{
    return !WorkspacePreview::enabled();
}
bool ContainerManager::hideRevealHeaders(WorkspaceDocument& document)
{
    bool changed = false;
    for (auto& container : document.containers) {
        if (container.header == HeaderMode::Reveal) {
            container.header = HeaderMode::Hidden;
            changed = true;
        }
    }
    return changed;
}
bool ContainerManager::effectiveVisible(const ContainerDocument &document) const
{
    // From Thetis MeterManager.cs:2799-2801 [v2.10.3.15]
    //hide if this is for an rx that is not in use, otherwise show it
    //atm this is only a consideration for rx2
    // Here every slice is: the container's own slice, or any slice for
    // Active slice.
    const bool hide = document.config.value("hidesWhenRxNotUsed").toBool(false)
        && !containerSliceOpen(document);
    return !hide && visibleBesidesSlice(document);
}
bool ContainerManager::visibleBesidesSlice(const ContainerDocument &document) const
{
    // Workspace preview: a container whose entries are all hidden (the
    // entry header's hide button, Containers > Applets) leaves the screen
    // with them and comes back when any of them is shown. An empty
    // container stays, as before.
    // A pop-out shell does the same in both looks: a shell whose objects
    // are all hidden is never left open and blank (JJ 2026-10-09).
    if ((WorkspacePreview::enabled() || document.popOutShell) && !document.contents.isEmpty()
        && std::none_of(document.contents.cbegin(), document.contents.cend(),
                        [](const ContentEntry &entry) { return entry.visible; })) {
        return false;
    }
    return !hiddenByOwnFlags(document);
}
bool ContainerManager::hiddenByOwnFlags(const ContainerDocument &document) const
{
    return !document.visible || !document.config.value("enabled").toBool(true) ||
           document.config.value("hiddenByMacro").toBool(false) ||
           helperHidden(document) ||
           !document.config.value(m_transmitting ? "showOnTx" : "showOnRx").toBool(true);
}
bool ContainerManager::helperHidden(const ContainerDocument &document) const
{
    return (document.linkedHfAuto && !m_hfHelperEnabled)
        || (document.linkedWaveNode && !m_waveNodeHelperEnabled);
}
void ContainerManager::setHelperEnabled(bool hfAuto, bool waveNode)
{
    if (m_hfHelperEnabled == hfAuto && m_waveNodeHelperEnabled == waveNode) { return; }
    m_hfHelperEnabled = hfAuto;
    m_waveNodeHelperEnabled = waveNode;
    if (m_store && !m_reconciling) {
        reconcileWorkspace(m_store->snapshot());
    }
}
void ContainerManager::setTransmitting(bool transmitting)
{
    m_transmitting = transmitting;
    // Items that change on transmit (fade cover, VFO display, button grids)
    // hear it from here; the radio has no other subscription for them.
    for (ContainerWidget* c : std::as_const(m_containers)) {
        if (!c || !c->content()) {
            continue;
        }
        QList<MeterWidget*> meters;
        if (auto* direct = qobject_cast<MeterWidget*>(c->content())) {
            meters.append(direct);
        }
        meters += c->content()->findChildren<MeterWidget*>();
        for (MeterWidget* meter : std::as_const(meters)) {
            meter->setItemTxState(transmitting);
        }
        // Widget content with Fade on RX / TX (ContentFade::attach): the
        // host knows each row's session.
        if (auto* host = qobject_cast<ContainerContentHost*>(c->content())) {
            host->setTransmitting(transmitting);
        }
    }
    if (!m_store) {
        return;
    }
    for (const auto &document : m_store->snapshot().containers) {
        if (auto *c = container(document.id)) {
            (c->isFloating() ? c->window() : c)->setVisible(effectiveVisible(document));
        }
    }
    if (edgeMode()) {
        // 2026-12-07 (PR 844): a container shown only on transmit or only on
        // receive changes which strips hold a shown container and how wide
        // each must be. A strip opens or closes, and takes its width, only
        // when the strips are laid out; key-down and key-up no longer bring
        // a full reconcile that did it. The content's need, not a user
        // resize: nothing is captured.
        QScopedValueRollback<bool> guard(m_reconciling, true);
        applyEdgeStripContentHints(false);
        m_edgeArea->refreshLayout();
    }
}
// From Thetis MeterManager.cs:4405-4462 [v2.10.3.15]: bandChange zeroes
// every meter (m.ZeroOut, and so ClearHistory) whichever receiver changed
// band.
void ContainerManager::clearItemHistory()
{
    for (ContainerWidget* c : std::as_const(m_containers)) {
        if (!c || !c->content()) {
            continue;
        }
        QList<MeterWidget*> meters;
        if (auto* direct = qobject_cast<MeterWidget*>(c->content())) {
            meters.append(direct);
        }
        meters += c->content()->findChildren<MeterWidget*>();
        for (MeterWidget* meter : std::as_const(meters)) {
            meter->clearItemHistory();
        }
        // NereusSDR: an added S-meter dial's history and peak hold, as
        // Thetis's ANANMM needles clear theirs. The Main Panel's dial
        // (SettingsStore::Global) keeps its own behaviour.
        for (SMeterWidget* dial : c->content()->findChildren<SMeterWidget*>()) {
            if (dial->settingsStore() == SMeterWidget::SettingsStore::Instance) {
                dial->clearHistory();
            }
        }
    }
}
bool ContainerManager::containerSliceOpen(const ContainerDocument &document) const
{
    if (!m_sliceOpenKnown) {
        return true;
    }
    if (document.config.value("rxSourceMode").toString() == QStringLiteral("followSelectedRx")) {
        return !m_openSlices.isEmpty();
    }
    const int slice = document.config.contains("sliceId") ? document.config.value("sliceId").toInt()
                                                          : document.config.value("rxSource").toInt(1) - 1;
    return m_openSlices.contains(slice);
}
void ContainerManager::onSliceOpenChanged(int sliceIndex, bool open)
{
    if (open) {
        m_openSlices.insert(sliceIndex);
    } else {
        m_openSlices.remove(sliceIndex);
    }
    m_sliceOpenKnown = true;
    if (!m_store) {
        return;
    }
    for (const auto &document : m_store->snapshot().containers) {
        if (!document.config.value("hidesWhenRxNotUsed").toBool(false)) {
            continue;
        }
        auto *c = container(document.id);
        if (!c) {
            continue;
        }
        bool visible = effectiveVisible(document);
        // A window that minimizes stays hidden while the main window is
        // minimized; restoring the main window shows it.
        if (c->isFloating() && m_mainWindowMinimized
            && document.config.value("containerMinimises").toBool(false)) {
            visible = false;
        }
        (c->isFloating() ? c->window() : c)->setVisible(visible);
    }
}
void ContainerManager::onMainWindowStateChanged(Qt::WindowStates state)
{
    m_mainWindowMinimized = state.testFlag(Qt::WindowMinimized);
    if (!m_store) {
        return;
    }
    for (const auto &document : m_store->snapshot().containers) {
        if (document.dockMode != DockMode::Floating) {
            continue;
        }
        FloatingContainer *form = m_floatingForms.value(document.id);
        if (!form) {
            continue;
        }
        // The form decides from its own flags; they are the document's.
        form->setContainerFloating(true);
        form->setContainerMinimises(document.config.value("containerMinimises").toBool(false));
        form->setContainerHidesWhenRxNotUsed(document.config.value("hidesWhenRxNotUsed").toBool(false));
        form->setHiddenByMacro(document.config.value("hiddenByMacro").toBool(false));
        form->setFormEnabled(visibleBesidesSlice(document));
        form->onMainWindowStateChanged(state, containerSliceOpen(document));
    }
}
bool ContainerManager::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_dockParent && handleSelectionBand(event)) {
        return true;
    }
    if (event->type() == QEvent::Show) {
        // Bench fix: whatever shows a window (a reconcile, the end of a
        // transmit, Containers > Hidden, the main window restored), it is
        // shown where its header can be taken hold of.
        if (auto *form = qobject_cast<FloatingContainer *>(watched); form && m_floatingForms.value(form->id()) == form) {
            keepWindowReachable(form->id());
        }
    }
    if (watched == m_dockParent && !m_paneSettled
        && (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        // Still on the way to its first settled size.
        m_paneSettle.start();
    }
    if (watched == m_dockParent && event->type() == QEvent::Resize) {
        // The pane has its size: free containers are shown from their
        // remembered places, for display only. Nothing is saved for it.
        m_dockParentResized = true;
        placeFreeContainers();
    }
    if (auto *handle = qobject_cast<QSplitterHandle *>(watched);
        handle && edgeMode() && handle->splitter() != m_splitter &&
        (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseMove ||
         event->type() == QEvent::MouseButtonRelease)) {
        // Workspace preview: a strip's handle, and the handle beside a
        // strip, always resize. The look has no Lock setting.
        return false;
    }
    if (qobject_cast<QSplitterHandle *>(watched) &&
        (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseMove ||
         event->type() == QEvent::MouseButtonRelease)) {
        for (auto *c : m_containers) {
            if (c->isPanelDocked() && c->isLocked()) {
                return true;
            }
        }
    }
    if (auto *c = qobject_cast<ContainerWidget *>(watched); c && c->geometryInteractionActive()) {
        return false;
    }
    if (auto *form = qobject_cast<FloatingContainer *>(watched)) {
        if (auto *c = container(form->id()); c && c->geometryInteractionActive()) {
            return false;
        }
    }
    if (m_store && !m_reconciling && !m_geometryCaptureSuppressed && m_storageError.isEmpty()
        && (event->type() == QEvent::Move || event->type() == QEvent::Resize)) {
        if (qobject_cast<ContainerWidget*>(watched) || qobject_cast<FloatingContainer*>(watched)) {
            // A move or resize outside a drag is the app's own (restore,
            // clamping, layout): no remembered place changes for it. The
            // capture still runs for what it saves besides places (splitter
            // sizes, strip thickness and extents, the container flags).
            m_geometryCommit.start();
        }
    }
    return QObject::eventFilter(watched, event);
}
void ContainerManager::reconcileWorkspace(const WorkspaceDocument& document)
{
    QElapsedTimer clock; clock.start();
    // Final geometry/config commits remain durable without showing closed
    // forms again. This also covers aboutToQuit saves after Qt 6.4's Quit scope.
    if (GuiApplication::applicationQuitInProgress()) { return; }
    if (!m_store || !m_registry || m_reconciling) { return; }
    // Refuse draft/preview state. Dependent controllers commit through the store.
    if (document != m_store->snapshot()) { return; }
    if (!lockApplies() || !revealApplies()) {
        // A document saved locked, or with a Reveal header (by an older
        // build, or seeded from the look-off workspace), is saved unlocked
        // and with that header Hidden before anything is shown. That commit
        // reconciles the corrected document, so this call is done.
        WorkspaceDocument unlocked = document;
        const bool cleared = !lockApplies() && clearLocks(unlocked);
        const bool hidden = !revealApplies() && hideRevealHeaders(unlocked);
        if ((cleared || hidden)
            && m_store->commit(unlocked, unlocked.revision).status == CommitStatus::Saved) {
            return;
        }
    }
    QScopedValueRollback<bool> guard(m_reconciling, true);
    // 2026-12-02: a commit that only shows or hides applets. Their rows are
    // shown or hidden by the content pass of the containers holding them;
    // nothing a container's properties set changed. A commit that changed
    // nothing at all is not one of these: it takes the full pass, whose
    // re-polish brings a docked panel on screen on Windows (7cd61fbb9).
    bool appletVisibilityOnly = false;
    bool legacyGeometryOnly = false;
    // A fold or expand of the QRZ lookup. Same rule as an applet toggle:
    // the container's properties stay as they are. A commit that changed
    // nothing still takes the full pass (7cd61fbb9).
    bool qrzFoldOnly = false;
    if (m_haveReconciledDocument && m_storageError.isEmpty()
        && m_containers.size() == document.containers.size()) {
        WorkspaceDocument previous = m_reconciledDocument;
        WorkspaceDocument current = document;
        const bool anyChange = current != previous;
        previous.revision = 0;
        current.revision = 0;
        // A legacy block move and the group-extent save that follows it must
        // not re-fit the group: the live surface already has the new block
        // position, and a re-fit resizes every pallet (the scramble).
        previous.extensions = QJsonObject();
        current.extensions = QJsonObject();
        for (WorkspaceDocument* doc : {&previous, &current}) {
            for (auto& container : doc->containers) {
                for (auto& entry : container.contents) {
                    entry.canvasRect = QRectF();
                    entry.extensions.remove(QStringLiteral("_initialCanvasRect"));
                    entry.config.remove(QStringLiteral("legacyRecord"));
                    entry.config.remove(QStringLiteral("properties"));
                }
            }
        }
        legacyGeometryOnly = anyChange && current == previous;
        // A fold or expand of the QRZ lookup: the container's properties stay
        // as they are (upstream #837).
        qrzFoldOnly = anyChange
            && withoutQrzCollapsed(document) == withoutQrzCollapsed(m_reconciledDocument);
        previous = m_reconciledDocument;
        WorkspaceDocument currentAgain = document;
        currentAgain.revision = 0;
        previous.revision = 0;
        appletVisibilityOnly = !qrzFoldOnly && anyChange
            && withAppletsHidden(currentAgain) == withAppletsHidden(previous);
    }
    // Where a reconcile's time goes (nereus.container.timing, off by default).
    QElapsedTimer timing;
    timing.start();
    QElapsedTimer part;
    qint64 buildNs = 0;
    qint64 reparentNs = 0;
    qint64 contentNs = 0;
    qint64 showNs = 0;
    qint64 propertiesNs = 0;
    qint64 placementNs = 0;
    qint64 unchangedNs = 0;
    qint64 removeNs = 0;
    int built = 0;
    int unchanged = 0;
    m_geometryCommit.stop();
    QHash<QString, QString> placements;
    QSet<QString> ids;
    for (const auto& d : document.containers) {
        ids.insert(d.id);
        for (const auto& e : d.contents) {
            if (e.typeId.startsWith("applet:") && !placements.contains(e.typeId)) { placements[e.typeId] = e.id; }
        }
    }
    m_registry->setSingletonPlacements(placements);
    if (!m_edgeDragId.isEmpty()) {
        // An edge drag ends with its container: gone, or moved out of the
        // mode it was dragged in, the drag and its target bands stop.
        const auto dragged = std::find_if(document.containers.cbegin(), document.containers.cend(),
            [this](const ContainerDocument& value) { return value.id == m_edgeDragId; });
        if (dragged == document.containers.cend() || dragged->dockMode != m_edgeDragMode) {
            m_edgeDragId.clear();
            if (m_edgeArea) {
                m_edgeArea->clearDropPreview();
                m_edgeArea->setTargetBandsVisible(arranging());
            }
        }
    }
    QHash<QString, const ContainerDocument*> docsById;
    for (const auto& d : document.containers) { docsById.insert(d.id, &d); }
    QSet<QString> changed;
    for (const auto& d : document.containers) {
        const bool group = isGroupHost(d);
        const bool hostChanged = !group && (!contentHost(d.id) || contentHost(d.id)->needsReconcile(d));
        const auto prior = m_documentSizing.constFind(d.id);
        const bool groupChanged = prior == m_documentSizing.constEnd()
            || prior->groupParentId != d.groupParentId || prior->groupLayout != d.groupLayout
            || prior->allowAmpView != d.allowAmpView;
        if (hostChanged || groupChanged || (container(d.id) && container(d.id)->dockMode()!=d.dockMode)) { changed.insert(d.id); }
    }
    // Release all singleton trees before removing a host or moving between hosts.
    QSet<QString> rebuildGroupChildren;
    for (auto* c : m_containers) {
        if (auto* host = contentHost(c->id())) {
            if (changed.contains(c->id()) || !ids.contains(c->id())) { host->releaseViews(); }
        }
        // A group host owns its children's content, but the children's
        // QRhiWidgets (spectrum, panadapter) still carry the old top-level
        // window's QRhi when the group is moved between the console and a
        // floating shell. Release them with the host and rebuild after the
        // move, or the new window renders textures from the old device.
        if (groupHost(c->id()) && (changed.contains(c->id()) || !ids.contains(c->id()))) {
            for (const auto& childDoc : document.containers) {
                if (childDoc.groupParentId != c->id()) { continue; }
                if (auto* childHost = contentHost(childDoc.id)) {
                    childHost->releaseViews();
                    rebuildGroupChildren.insert(childDoc.id);
                }
            }
        }
    }
    part.start();
    for (const QString& id : m_containers.keys()) {
        if (!ids.contains(id)) { destroyContainer(id); }
    }
    removeNs = part.nsecsElapsed();
    m_pendingGeometry.intersect(ids);
    m_dropSettled.intersect(ids);
    for (const QString& id : m_documentGeometry.keys()) {
        if (!ids.contains(id)) {
            m_documentGeometry.remove(id);
            m_rememberedGeometry.remove(id);
            m_rememberedPane.remove(id);
            m_documentPane.remove(id);
            m_documentScreen.remove(id);
            m_documentSizing.remove(id);
            m_interactionStart.remove(id);
            m_provisionalPane.remove(id);
            m_rememberedScreen.remove(id);
            m_displaced.remove(id);
        }
    }
    m_panelContainerId = document.mainContainerId;
    for (const auto& d : document.containers) {
        QElapsedTimer containerTiming;
        containerTiming.start();
        auto* c = container(d.id);
        const bool fresh = !c;
        // Timing only: a container this commit did not touch.
        const bool untouched = !fresh && !changed.contains(d.id)
            && m_documentSizing.contains(d.id) && m_documentSizing.value(d.id) == d;
        // Runtime content refresh and unrelated document edits must not replay
        // stale placement over an uncommitted move. Explicit placement/mode
        // edits remain authoritative, and no storage commit occurs here.
        const bool preserveGeometry = c && m_storageError.isEmpty() && c->dockMode() == d.dockMode
            && (m_pendingGeometry.contains(d.id) || c->geometryInteractionActive())
            && m_documentGeometry.contains(d.id) && m_documentGeometry.value(d.id) == d.geometry;
        // A window is put at its document place only when this commit
        // places it: the document's place or monitor changed, or the place
        // differs from the one remembered since (an operator move that was
        // not saved). A commit of something else leaves a window where it
        // is, so one the system moved with no drag does not jump back.
        const bool windowPlaced = fresh || c->dockMode() != d.dockMode
            || !m_documentGeometry.contains(d.id) || m_documentGeometry.value(d.id) != d.geometry
            || m_documentScreen.value(d.id) != d.screen
            || m_rememberedGeometry.value(d.id, d.geometry) != d.geometry;
        // Its size comes from the document then too, and when the commit
        // changed something else that sizes a window with its geometry
        // left alone (auto height switched, its content, layout or header).
        const bool windowSized = windowPlaced || !m_documentSizing.contains(d.id)
            || sizesWindowDifferently(m_documentSizing.value(d.id), d);
        // The place the operator's own drop or resize just committed: the
        // window is already there. It is theirs however little of it is on
        // a screen, so it is not judged as a place the app restores.
        const FloatingContainer* shownForm = c && c->isFloating() ? m_floatingForms.value(d.id) : nullptr;
        const bool atDocumentPlace = shownForm && d.dockMode == DockMode::Floating
            && shownForm->pos() == d.geometry.topLeft();
        if (preserveGeometry) {
            m_pendingGeometry.insert(d.id);
        } else {
            m_pendingGeometry.remove(d.id);
            // The document's place is the remembered one. A free container's
            // baseline pane follows the document when its placement changed;
            // an unrelated commit keeps the baseline already in use.
            const bool placementChanged = fresh || c->dockMode() != d.dockMode
                || !m_documentGeometry.contains(d.id) || m_documentGeometry.value(d.id) != d.geometry
                || m_documentPane.value(d.id) != d.geometryPane;
            m_rememberedGeometry[d.id] = d.geometry;
            if (d.dockMode != DockMode::OverlayDocked) {
                m_rememberedPane.remove(d.id);
                m_provisionalPane.remove(d.id);
            } else if (placementChanged) {
                m_provisionalPane.remove(d.id);
                if (d.geometryPane) {
                    m_rememberedPane[d.id] = *d.geometryPane;
                } else {
                    m_rememberedPane.remove(d.id);
                }
            }
            // A window's monitor is remembered with its place.
            if (d.dockMode == DockMode::Floating) {
                m_rememberedScreen[d.id] = d.screen;
            } else {
                m_rememberedScreen.remove(d.id);
            }
        }
        if (d.dockMode != DockMode::Floating) {
            m_displaced.remove(d.id);
        }
        part.start();
        if (!c) {
            ++built;
            c = new ContainerWidget(); c->setId(d.id);
            c->setRxSource(d.config.value("rxSource").toInt(1));
            auto* form = new FloatingContainer(c->rxSource());
            form->setScreenSource(m_screens);
            form->setProperty("structuredWorkspace", true); form->setId(d.id);
            form->installEventFilter(this); c->installEventFilter(this);
            m_containers[d.id] = c; m_floatingForms[d.id] = form;
            wireContainer(c);
            connect(form, &FloatingContainer::aboutToClose, this, [this, id = d.id] {
                const auto result = m_arrange->closeContainer(id);
                if (!result.ok) {
                    emit workspaceError(result.error);
                }
            });
            connect(c, &ContainerWidget::returnContainerRequested, this, [this, id = d.id] {
                const auto result = m_arrange->closeContainer(id);
                if (!result.ok) {
                    emit workspaceError(result.error);
                }
            });
            connect(c, &ContainerWidget::hideContainerRequested, this,
                    [this, id = d.id] { setContainerVisible(id, false); });
            // Workspace preview: the header's pin and the menu's Pin on
            // Top. Saved at once, so no later reconcile undoes the choice.
            connect(c, &ContainerWidget::pinOnTopRequested, this, [this, id = d.id](bool pin) {
                auto draft = m_store->snapshot();
                bool saved = pin;
                for (auto& value : draft.containers) {
                    if (value.id == id) {
                        saved = value.config.value("pinOnTop").toBool(false);
                        value.config["pinOnTop"] = pin;
                    }
                }
                if (saved != pin && commitWorkspace(draft, draft.revision).status != CommitStatus::Saved) {
                    // Refused: the window shows what is saved.
                    if (ContainerWidget* view = container(id)) {
                        view->setPinOnTop(saved);
                    }
                }
            });
            // WD5Y overlay: the container menu's width anchor. Saved at once
            // as config "anchorWidthPx"; refused, the pallet returns to the
            // width the workspace has.
            connect(c, &ContainerWidget::widthAnchorRequested, this, [this, id = d.id](bool on) {
                auto draft = m_store->snapshot();
                int saved = 0;
                int wanted = 0;
                for (auto& value : draft.containers) {
                    if (value.id != id) { continue; }
                    saved = value.config.value(QStringLiteral("anchorWidthPx")).toInt(0);
                    if (on) {
                        if (ContainerWidget* view = container(id)) { wanted = view->anchorWidthPx(); }
                        if (wanted > 0) { value.config[QStringLiteral("anchorWidthPx")] = wanted; }
                        else { value.config.remove(QStringLiteral("anchorWidthPx")); }
                    } else {
                        value.config.remove(QStringLiteral("anchorWidthPx"));
                    }
                }
                if (wanted != saved
                    && commitWorkspace(draft, draft.revision).status != CommitStatus::Saved) {
                    if (ContainerWidget* view = container(id)) {
                        view->setAnchorWidthPx(saved);
                    }
                }
            });
            connect(c, &ContainerWidget::headerModeRequested, this,
                    [this, id = d.id](HeaderMode mode) {
                        auto draft = m_store->snapshot();
                        for (auto &value : draft.containers) {
                            if (value.id == id) {
                                value.header = mode;
                            }
                        }
                        commitWorkspace(draft, draft.revision);
                    });
            // Workspace preview: the header's Arrange toggle.
            connect(c, &ContainerWidget::arrangeWorkspaceRequested, this, &ContainerManager::setArrangeMode);
            // Workspace preview: the header's source menu. The same config
            // write as Container Settings' Slice combo, committed as a draft;
            // nothing tunes.
            c->setSliceAvailability(m_sliceAvailable);
            c->setCopyTargets(m_copyTargets);
            connect(c, &ContainerWidget::copyToWorkspaceRequested, this, [this, id = d.id](const QString& profileId) {
                emit copyToWorkspaceRequested(id, profileId);
            });
            connect(c, &ContainerWidget::sourceRequested, this, [this, id = d.id](int rxSource) {
                commitContainerSource(id, rxSource);
            });
            // Workspace preview: edges, free placement and the edge drag.
            connect(c, &ContainerWidget::moveToEdgeRequested, this,
                    [this, id = d.id](DockEdge edge) { moveContainerToEdge(id, edge); });
            connect(c, &ContainerWidget::moveToGroupRequested, this,
                    [this, id = d.id](const QString& groupId) { moveContainerToGroup(id, groupId, -1); });
            connect(c, &ContainerWidget::popOutChildRequested, this,
                    [this](const QString& childId) { floatContainer(childId); });
            connect(c, &ContainerWidget::placeFreeRequested, this,
                    [this, id = d.id] { placeContainerFree(id); });
            connect(c, &ContainerWidget::groupSelectClicked, this,
                    [this, id = d.id] { toggleGroupSelected(id); });
            // Group move: dragging a selected container takes the others
            // along by the same offset (applied to each from where it began).
            connect(c, &ContainerWidget::edgeDragStarted, this, [this, id = d.id] {
                m_groupDrag = arranging() && m_groupSelection.contains(id) && m_groupSelection.size() > 1;
                if (!m_groupDrag) { return; }
                m_groupDragId = id;
                m_groupStart.clear();
                for (const QString& selected : std::as_const(m_groupSelection)) {
                    if (ContainerWidget* member = container(selected)) {
                        m_groupStart.insert(selected, member->pos());
                    }
                }
            });
            connect(c, &ContainerWidget::edgeDragMoved, this, [this, id = d.id](const QPoint&) {
                if (!m_groupDrag || id != m_groupDragId) { return; }
                if (ContainerWidget* dragged = container(id)) {
                    moveGroupBy(dragged->pos() - m_groupStart.value(id));
                }
            });
            connect(c, &ContainerWidget::edgeDragCancelled, this, [this, id = d.id] {
                if (!m_groupDrag || id != m_groupDragId) { return; }
                moveGroupBy(QPoint());
                m_groupDrag = false;
                m_groupStart.clear();
            });
            connect(c, &ContainerWidget::edgeDragStarted, this, [this, id = d.id] {
                if (edgeMode()) {
                    m_edgeDragId = id;
                    m_edgeDragArranging = arranging();
                    if (auto* dragged = container(id)) {
                        m_edgeDragMode = dragged->dockMode();
                    }
                    m_edgeArea->setTargetBandsVisible(true);
                }
            });
            connect(c, &ContainerWidget::edgeDragMoved, this, [this, id = d.id](const QPoint& global) {
                if (!edgeMode() || m_edgeDragId != id) {
                    return;
                }
                const auto group = groupDropTargetAt(global);
                if (group.valid) {
                    m_edgeArea->clearDropPreview();
                    return;
                }
                const auto target = m_edgeArea->dropTargetAt(global);
                if (target.valid) {
                    m_edgeArea->showDropPreview(target.edge, target.index);
                } else {
                    m_edgeArea->clearDropPreview();
                }
            });
            connect(c, &ContainerWidget::edgeDragFinished, this, [this, id = d.id](const QPoint& global) {
                finishEdgeDrag(id, global);
                emit containerDragFinished();
            });
            connect(c, &ContainerWidget::floatDragFinished, this, [this, id = d.id](const QPoint& global) {
                finishFloatDrag(id, global);
            });
            connect(c, &ContainerWidget::edgeDragCancelled, this, [this] {
                m_edgeDragId.clear();
                if (m_edgeArea) {
                    m_edgeArea->clearDropPreview();
                    m_edgeArea->setTargetBandsVisible(arranging());
                }
                emit containerDragFinished();
            });
        }
        buildNs += part.nsecsElapsed();
        part.start();
        auto* host = contentHost(d.id);
        const auto parentIt = docsById.constFind(d.groupParentId);
        const bool groupChild = !d.groupParentId.isEmpty() && parentIt != docsById.constEnd()
            && isGroupHost(**parentIt);
        const auto priorSizing = m_documentSizing.constFind(d.id);
        const bool groupMembershipChanged = priorSizing == m_documentSizing.constEnd()
            || priorSizing->groupParentId != d.groupParentId || priorSizing->groupLayout != d.groupLayout;
        // A group that stops being a group must not delete the children with
        // its host. Detach them; the normal content host replaces the host.
        if (!isGroupHost(d) && m_groupHosts.contains(d.id)) {
            if (auto* old = m_groupHosts.take(d.id)) {
                for (QWidget* w : old->containers()) { w->setParent(nullptr); w->hide(); }
            }
        }
        auto* group = isGroupHost(d) ? m_groupHosts.value(d.id) : nullptr;
        if (group != nullptr && c->content() != group) {
            m_groupHosts.remove(d.id);
            group = nullptr;
        }
        const bool reparent = fresh || c->dockMode() != d.dockMode || groupMembershipChanged;
        if (host && reparent) { host->releaseViews(); }
        auto* form = m_floatingForms.value(d.id);
        if (reparent) {
            c->hide(); form->hide(); form->setContainerFloating(d.dockMode == DockMode::Floating);
            if (groupChild) {
                // The group host places it in layoutGroupHosts().
            }
            else if (d.dockMode == DockMode::Floating) { form->takeOwner(c); }
            else if (d.dockMode == DockMode::PanelDocked && edgeMode()) {
                // Workspace preview: its edge's strip; layoutEdgeStrips orders it.
                m_edgeArea->strip(d.edge)->splitter()->addWidget(c);
            }
            else if (d.dockMode == DockMode::PanelDocked) { c->setParent(m_splitter); m_splitter->addWidget(c); }
            else { c->setParent(m_dockParent); }
        }
        reparentNs += part.nsecsElapsed();
        part.start();
        // An applets-only commit, or one that only folds the QRZ lookup,
        // changes none of these.
        if (!appletVisibilityOnly && !qrzFoldOnly) {
            // One sheet set for all of these, not one per setter: each set
            // re-polishes every meter in the container. The set still
            // happens on every reconcile; a docked panel on Windows needs
            // that re-polish to show (7cd61fbb9).
            c->beginStyleBatch();
            c->setDockMode(d.dockMode); c->setNotes(d.name); c->setRxSource(d.config.value("rxSource").toInt(1));
            c->setAxisLock(d.anchor); c->setLocked(lockApplies() && d.locked); c->setLockItemPositions(d.lockItemPositions); c->setAutoHeight(d.autoHeight); c->setFillHeight(d.fillHeight); c->setAllowAmpView(d.allowAmpView);
            c->setPopOutShell(d.popOutShell);
            c->setHeaderMode(d.header);
            // Per-container minimum, orientation-guarded and persisted in the
            // workspace. minFree (Reset) bypasses the automatic content floor
            // so the operator can drag the pallet fully and set a new one.
            const int cfgMinW = d.config.value(QStringLiteral("minWidth")).toInt(0);
            const int cfgMinH = d.config.value(QStringLiteral("minHeight")).toInt(0);
            const bool cfgMinFree = d.config.value(QStringLiteral("minFree")).toBool(false);
            c->setProperty("userMinWidth", cfgMinW);
            c->setProperty("userMinHeight", cfgMinH);
            c->setProperty("userMinFree", cfgMinFree);
            // WD5Y overlay: the width anchor also holds for a pallet inside a
            // horizontal group (Main Panel 2 and the like): its width is the
            // along-group extent there.
            bool horizontalGroupChild = false;
            if (!d.groupParentId.isEmpty()) {
                for (const ContainerDocument& parent : document.containers) {
                    if (parent.id == d.groupParentId) {
                        horizontalGroupChild = parent.groupLayout == QLatin1String("horizontal");
                        break;
                    }
                }
            }
            if (!isGroupHost(d)) {
                // A single container has no group host to apply its floor, so
                // the manager raises the pallet's own minimum. Never LOWER it
                // here: the content host's announced width (the widest row)
                // is a safety floor and is applied by
                // contentMinimumWidthChanged. Lowering it to the bare 260 px
                // was letting a narrow panel clip its rows behind a scrollbar.
                const int widthFloor = qMax(ContainerWidget::kMinContainerWidth, cfgMinW);
                int wantedFloor = widthFloor;
                if (const auto* contentHost = this->contentHost(c->id())) {
                    wantedFloor = qMax(wantedFloor, contentHost->contentMinimumWidth());
                }
                // WD5Y overlay: an anchored pallet sets min = max itself and
                // already raises that fixed width to the content floor, so a
                // plain minimum raise here would fight its maximum.
                const bool anchoredHere = d.config.value(QStringLiteral("anchorWidthPx")).toInt(0) > 0
                    && (horizontalGroupChild
                        || (d.dockMode == DockMode::PanelDocked
                            && (d.edge == DockEdge::Top || d.edge == DockEdge::Bottom)));
                if (!anchoredHere && c->minimumWidth() < wantedFloor) {
                    c->setMinimumWidth(wantedFloor);
                }
                c->setMinimumHeight(cfgMinH);
            }
            if (WorkspacePreview::enabled()) {
                applyWorkspaceHeader(c, d);
                c->setDockEdge(d.edge);
                // The one drop rule needs the edge area to judge a release.
                c->setArrangeDropRule(edgeMode());
                c->setGridAlignment(document.arrangement.gridAlignment ? kWorkspaceSnapGridPx : 0);
                // Every Place Free container sizes freely, in width and
                // height (JJ, 2026-12-05); docked and floating ones stay as
                // wide as their content (JJ, 2026-10-08).
                c->setFreeSizing(d.dockMode == DockMode::OverlayDocked);
                // No Move to Edge on a Blank Canvas.
                c->setEdgeMovesOffered(!document.arrangement.panAreaHidden);
                // Container zoom belongs to a free container; docked or
                // floating it shows at 1 and keeps the value for its return.
                // Scale to Window too (placeFreeContainersIn sets it).
                if (d.dockMode != DockMode::OverlayDocked) {
                    c->setWindowScale(1.0);
                }
                c->setContentZoom(d.dockMode == DockMode::OverlayDocked
                                  ? d.config.value(QStringLiteral("zoom")).toDouble(1.0) : 1.0);
            }
            c->setHelperKind(d.config.value("helperContainer").toString());
            c->setContainerEnabled(d.config.value("enabled").toBool(true));
            c->setShowOnRx(d.config.value("showOnRx").toBool(true)); c->setShowOnTx(d.config.value("showOnTx").toBool(true));
            // A helper container is a fixed helper face; it never minimises.
            const bool helperWindow =
                d.config.value(QStringLiteral("helperContainer")).toString().startsWith(QLatin1String("helper."));
            c->setContainerMinimises(helperWindow ? false
                                                  : d.config.value(QStringLiteral("containerMinimises")).toBool(false));
            c->setContainerHidesWhenRxNotUsed(d.config.value("hidesWhenRxNotUsed").toBool(false));
            c->setBackgroundColor(QColor(d.config.value("backgroundColor").toString("#0f0f1a")));
            c->setClearFloatingBackground(d.config.value("clearFloatingBackground").toBool(false));
            // Border off unless chosen (JJ, 2026-12-06).
            c->setBorder(d.config.value(QLatin1String(ContainerWidget::kBorderConfigKey)).toBool(false));
            c->setBorderColor(QColor(d.config.value("borderColor").toString())); c->setNoControls(d.config.value("noControls").toBool(false));
            c->setPinOnTop(d.config.value("pinOnTop").toBool(false));
            // WD5Y overlay: fixed width in a Top/Bottom strip or a horizontal
            // group (0 = flex). Applied after setDockEdge / setDockMode, and
            // after the group membership is known.
            c->setWidthAnchorAlongGroup(horizontalGroupChild);
            c->setAnchorWidthPx(d.config.value(QStringLiteral("anchorWidthPx")).toInt(0));
            c->endStyleBatch();
        }
        propertiesNs += part.nsecsElapsed();
        part.start();
        if (fresh && d.dockMode==DockMode::Floating && !d.geometry.isValid()) {
            const QByteArray geometry=QByteArray::fromHex(d.config.value("legacyAppletFloatGeometry").toString().toLatin1());
            if (!geometry.isEmpty()) {
                form->QWidget::restoreGeometry(geometry);
                // An imported float window keeps the place it had while that
                // is on a screen; it is not a remembered place.
                if (form->pos() != QPoint(0, 0) && m_screens->onAnyScreen(form->geometry())) {
                    m_displaced.insert(d.id);
                }
            }
        }
        if (!preserveGeometry) {
            // A window takes its size here and its place below, once its
            // height is known; a free or docked container takes its rect.
            if (d.geometry.isValid()) {
                if (d.dockMode == DockMode::Floating) {
                    if (windowSized) {
                        form->resize(form->fittedSize(d.geometry.size()));
                    }
                } else if (d.dockMode != DockMode::PanelDocked || !edgeMode()) {
                    // In the workspace look a strip owns a panel-docked
                    // container's geometry. Re-applying the saved pre-dock
                    // rect here made every commit fight the strip and resize
                    // the group (and scramble its meters).
                    c->setGeometry(d.geometry);
                }
            }
        }
        placementNs += part.nsecsElapsed();
        part.start();
        if (isGroupHost(d)) {
            if (!group) {
                group = new GroupContainerHost(c);
                m_groupHosts.insert(d.id, group);
                c->setContent(group);
            }
            group->setOrientation(d.groupLayout == QLatin1String("horizontal") ? Qt::Horizontal : Qt::Vertical);
            group->setFill(d.groupFill);
            group->setArrangeActive(arranging());
            group->setLocked(d.locked);
        } else if (!host) {
            host = new ContainerContentHost(*m_registry, c);
            // Fade on RX / TX: a widget row made now starts in the current
            // transmit state; a row on another session's radio does not
            // follow this window's.
            host->setSessionIdSource([this] { return m_previewPoller ? m_previewPoller->sessionId() : QString(); });
            host->setTransmitting(m_transmitting);
            connect(host, &ContainerContentHost::meterSurfaceReady, this, [this, c](MeterWidget* meter, const QJsonObject& context) {
                // Structured items route through Main's per-entry wiring; never
                // also install the legacy container-source forwarding signals.
                Q_UNUSED(c);
                emit meterContextReady(meter, context);
                emit meterReadyForPolling(meter);
            });
            // One sweep per workspace reconcile: each host reconciles inside
            // reconcileWorkspace, which emits once at its end. Forwarding every
            // host's signal ran MainWindow's whole-container sweep four times
            // per commit (about 300 ms on a three-container workspace).
            connect(host, &ContainerContentHost::meterSettingsRequested, this,
                    [this, c](const QString& entryId) { openContainerSettings(c, entryId); });
            connect(host, &ContainerContentHost::reconciled, this, [this] {
                if (!m_reconciling) { emit workspaceReconciled(); }
            });
            // The container is never narrower than its content (JJ,
            // 2026-10-08). Queued: a split set while the window is built
            // (MainWindow's first-run setSizes({1024, 256}), a restored
            // size) is set against the 260 px container floor as it always
            // was, and only then raised, so the Main Panel keeps today's
            // width wherever that already fits and takes its content's
            // minimum where it does not. The raise is the content's need,
            // not a user resize: the splitter applies it now, inside the
            // reconcile guard, and no geometry is captured for it.
            connect(host, &ContainerContentHost::contentMinimumWidthChanged, this,
                    [this, id = d.id, view = QPointer<ContainerWidget>(c), content = QPointer<ContainerContentHost>(host)] {
                if (!view || !content || view->content() != content.data()) {
                    return;
                }
                QScopedValueRollback<bool> guard(m_reconciling, true);
                // A lone panel in a group fills the pallet and scrolls its
                // own content; do not push its content width back up as the
                // container floor, or the group is forced wider and the
                // panel's vertical bar leaves the visible area.
                bool groupChild = false;
                const auto sizing = m_documentSizing.constFind(id);
                if (sizing != m_documentSizing.constEnd() && !sizing->groupParentId.isEmpty()) {
                    groupChild = true;
                }
                // A group child scales with its pallet; its content must not
                // raise the container floor and force a scrollbar.
                const int contentMin = groupChild ? 0 : content->contentMinimumWidth();
                view->setContentMinimumWidth(qMax(contentMin, view->property("userMinWidth").toInt()));
                if (m_splitter && view->parentWidget() == m_splitter) {
                    m_splitter->refresh();
                }
                if (view->isPanelDocked()) {
                    // Workspace preview: the edge strip holding it.
                    scheduleEdgeStripContentHints();
                }
            }, Qt::QueuedConnection);
            connect(host, &ContainerContentHost::preferredContentHeightChanged, this,
                    [this, id = d.id, content = QPointer<ContainerContentHost>(host),
                     view = QPointer<ContainerWidget>(c)] {
                if (!m_store || m_reconciling || GuiApplication::applicationQuitInProgress()
                    || !content || !view || container(id) != view.data()
                    || contentHost(id) != content.data()) {
                    return;
                }
                followContentHeight(id);
            }, Qt::QueuedConnection);
            c->setContent(host);
        }
        buildNs += part.nsecsElapsed();
        part.start();
        // An applets-only commit leaves a container whose document did not
        // change as it is: nothing in it is shown or hidden.
        const bool contentUnchanged = qrzFoldOnly
            || (appletVisibilityOnly
                && m_documentSizing.contains(d.id) && m_documentSizing.value(d.id) == d);
        if (!contentUnchanged && host) {
            host->setArrangeController(m_arrange);
            // Workspace preview: entry headers follow the container's header mode
            // and the app-level Arrange (both inert with the switch off).
            host->setContainerHeaderMode(d.header);
            host->setArrangeActive(arranging());
            host->reconcile(d);
        }
        contentNs += part.nsecsElapsed();
        part.start();
        // The document says the QRZ lookup is open and the live card is
        // folded (a profile switch, or a commit made elsewhere): open it
        // before it is placed, so the document's place is the open card.
        // Inside the reconcile guard, so the fold is not saved back.
        if (!d.qrzCollapsed && c->isMinimised() && c->holdsQrzLookup()) {
            c->setQrzCollapsed(false);
        }
        if (d.autoHeight && d.dockMode != DockMode::PanelDocked && !c->isMinimised()) {
            QWidget *target = d.dockMode == DockMode::Floating ? static_cast<QWidget *>(form) : c;
            int height=(group ? group->preferredContentHeight()
                              : (host ? host->preferredContentHeight() : 0)) + c->headerExtent();
            if (const int available = availableHeightFor(target); d.layout == ContentLayout::FreeCanvas && available > 0) {
                height = qMin(height, available);
            }
            QSize wanted(qMax(target->width(), c->minimumSizeHint().width()), height);
            const bool window = d.dockMode == DockMode::Floating;
            if (window) {
                // Never larger than all the screens together.
                wanted = form->fittedSize(wanted);
            }
            // A drag moves a window and never resizes it; the end of the
            // drag gives it its content's height (followContentHeight).
            if (!window || !c->dragActive()) {
                target->resize(wanted);
            }
        }
        if (!d.autoHeight && d.dockMode == DockMode::Floating && !group && c->operatorSizesHeight()
            && !c->isMinimised() && form->height() < c->naturalHeight() && !c->dragActive()) {
            // Workspace preview: the operator's height, but never less than
            // the content needs (nor more than all the screens have).
            form->resize(form->fittedSize(QSize(form->width(), c->naturalHeight())));
        }
        if (d.dockMode == DockMode::Floating && !preserveGeometry) {
            // At its remembered place when its monitor is here; otherwise on
            // the main window's screen, and nothing is remembered for that.
            // A window already shown away from its place stays judged as
            // one the app is restoring.
            const bool restoring = m_displaced.contains(d.id) || (windowPlaced && !atDocumentPlace);
            placeFloatingWindow(d.id, d.geometry, d.screen, form, windowPlaced, restoring);
        }
        if (d.dockMode == DockMode::Floating
            && c->helperKind() == QLatin1String("helper.wavenode")) {
            // The three-column face starts clipping its captions below this
            // size. A fixed floor is used so growing the window does not
            // keep raising the floor.
            form->setMinimumSize(qMax(form->minimumWidth(), 600),
                                 qMax(form->minimumHeight(), 250));
        }
        placementNs += part.nsecsElapsed();
        // The place applied above is the expanded card. Fold it when that
        // is how the QRZ lookup was left. A strip refuses the fold.
        if (d.qrzCollapsed && !c->isMinimised()) {
            c->setQrzCollapsed(true);
        }
        if (c->isMinimised()) {
            c->applyQrzCollapsedFrame();
        }
        if (d.dockMode == DockMode::Floating
            && c->helperKind() == QLatin1String("helper.hfauto")) {
            // A smaller floor still leaves each of the three rows taller
            // than its width-scaled text; it just leaves less air below.
            form->setMinimumSize(qMax(form->minimumWidth(), 320),
                                 qMax(form->minimumHeight(), 160));
        }
        placementNs += part.nsecsElapsed();
          if (c->isMinimised()) {
              c->applyQrzCollapsedFrame();
          }
        // A free container is shown by placeFreeContainers() below, from its
        // remembered place; nothing is clamped into that place here.
        part.start();
        if (groupChild) {
            // layoutGroupHosts() inserts it into its host and shows it there.
            // A legacy-only commit skips that pass, and hiding the child here
            // would then never be undone: the whole group stayed blank until
            // an unrelated window resize ran the full pass. The child is
            // already in its pallet, so leave it there.
            if (legacyGeometryOnly) {
                if (c->isHidden() && effectiveVisible(d)) { c->show(); }
            } else {
                c->hide();
            }
        } else if (d.dockMode == DockMode::Floating) {
            c->show();
            form->setVisible(effectiveVisible(d));
        } else {
            c->setVisible(effectiveVisible(d));
        }
        // Showing a widget the first time polishes it: its style sheets.
        showNs += part.nsecsElapsed();
        if (fresh) { emit containerAdded(d.id); }
        m_documentGeometry[d.id] = d.geometry;
        m_documentPane[d.id] = d.geometryPane;
        m_documentScreen[d.id] = d.screen;
        m_documentSizing[d.id] = d;
        if (untouched) {
            ++unchanged;
            unchangedNs += containerTiming.nsecsElapsed();
        }
    }
    const qint64 walkNs = timing.nsecsElapsed();
    QList<QPair<QString, QString>> groupTargets;
    for (const auto& g : document.containers) {
        if (isGroupHost(g)) {
            groupTargets.append({g.id, g.name});
        }
    }
    for (auto* c : m_containers) {
        QList<QPair<QString, QString>> targets;
        for (const auto& g : groupTargets) {
            if (g.first != c->id()) {
                targets.append(g);
            }
        }
        c->setGroupTargets(targets);
    }
    if (legacyGeometryOnly) {
        // The drop changed only a legacy block's live rect; the group is not
        // re-laid out. Force its scroll viewport to repaint so the pallet does
        // not stay blank until the next window resize.
        for (GroupContainerHost* gh : m_groupHosts) {
            if (gh == nullptr) { continue; }
            QPointer<GroupContainerHost> guard(gh);
            QTimer::singleShot(0, gh, [guard] {
                if (guard) { guard->refreshPaint(); }
            });
        }
    }
    if (!legacyGeometryOnly) { layoutGroupHosts(document); }
    for (const QString& childId : rebuildGroupChildren) {
        const auto it = docsById.constFind(childId);
        if (it != docsById.constEnd()) {
            if (auto* childHost = contentHost(childId)) {
                // The loop's reconcile may already have rebuilt the child in
                // the old host; release again so the final widgets are made
                // in the group's new top-level window.
                childHost->releaseViews();
                childHost->reconcile(**it);
            }
        }
    }
    if (edgeMode() && !legacyGeometryOnly) {
        layoutEdgeStrips(document);
    }
    placeFreeContainers();
    if (m_splitter) {
        for (auto *handle : m_splitter->findChildren<QSplitterHandle *>()) {
            handle->installEventFilter(this);
        }
    }
    if (edgeMode()) {
        // installEventFilter ignores a filter that is already installed.
        for (auto *handle : m_edgeArea->findChildren<QSplitterHandle *>()) {
            handle->installEventFilter(this);
        }
    }
    const bool interactionActive = std::any_of(m_containers.cbegin(), m_containers.cend(),
        [](ContainerWidget* c) { return c->geometryInteractionActive(); });
    if (!m_pendingGeometry.isEmpty() && !interactionActive && m_storageError.isEmpty()) {
        m_geometryCommit.start();
    }
    // A floating shell only shows while it hosts its container as a floating
    // window. An empty shell (a docked or closed container) is hidden, so no
    // blank window appears beside the console at startup.
    for (auto it = m_floatingForms.constBegin(); it != m_floatingForms.constEnd(); ++it) {
        FloatingContainer* shell = it.value();
        ContainerWidget* hosted = m_containers.value(it.key());
        if (!shell) { continue; }
        if (!hosted || hosted->dockMode() != DockMode::Floating || !hosted->isVisible()) {
            shell->hide();
        }
    }
    const auto ms = [](qint64 ns) { return QString::number(ns / 1.0e6, 'f', 2); };
    qCDebug(lcContainerTiming).noquote()
        << QStringLiteral("reconcile: %1 containers, walk %2 ms (remove %3, build %4 for %5 new, "
                          "reparent %6, properties %7, size and place %8, content %9, show and polish %10, "
                          "%11 unchanged %12), edges and free places %13 ms, total %14 ms")
               .arg(document.containers.size()).arg(ms(walkNs), ms(removeNs), ms(buildNs))
               .arg(built).arg(ms(reparentNs), ms(propertiesNs), ms(placementNs), ms(contentNs), ms(showNs))
               .arg(unchanged)
               .arg(ms(unchangedNs), ms(timing.nsecsElapsed() - walkNs), ms(timing.nsecsElapsed()));
    m_reconciledDocument = document;
    m_haveReconciledDocument = true;
    // Phase 2: the console's pan area follows the reconciled workspace, so
    // a profile switch shows or hides it as that profile was saved.
    if (const bool shown = !document.arrangement.panAreaHidden; shown != m_panAreaShownAnnounced) {
        m_panAreaShownAnnounced = shown;
        applyEdgeDocking(shown);
        emit panAreaShownChanged(shown);
    }
    if (document.arrangement.canvasColor != m_canvasColorAnnounced) {
        m_canvasColorAnnounced = document.arrangement.canvasColor;
        emit canvasColorChanged(QColor(m_canvasColorAnnounced));
    }
    if (document.arrangement.scaleToWindow != m_scaleToWindowAnnounced) {
        m_scaleToWindowAnnounced = document.arrangement.scaleToWindow;
        placeFreeContainers();
        emit canvasScaleToWindowChanged(m_scaleToWindowAnnounced);
    }
    emit workspaceReconciled();
    qCInfo(lcContainer) << "workspace reconcile:" << document.containers.size() << "containers,"
                        << changed.size() << "rebuilt" << clock.elapsed() << "ms";
}
void ContainerManager::setArrangeMode(bool on)
{
    if (m_arrangeMode == on) {
        return;
    }
    // Arrange is runtime only, never saved.
    m_arrangeMode = on;
    for (ContainerWidget* c : std::as_const(m_containers)) {
        if (c) {
            c->setArrangeSwitchOn(on);
        }
    }
    applyArranging();
    emit arrangeModeChanged(on);
}

void ContainerManager::setArrangeHeld(bool held)
{
    if (m_arrangeHeld == held) {
        return;
    }
    // The Shift hold: independent of the switch, and never saved.
    m_arrangeHeld = held;
    applyArranging();
}

void ContainerManager::applyArranging()
{
    const bool on = arranging();
    if (m_arrangingApplied == on) {
        return;
    }
    m_arrangingApplied = on;
    if (!on) {
        // A group selection lives only while arranging.
        clearGroupSelection();
    }
    for (auto it = m_containers.cbegin(); it != m_containers.cend(); ++it) {
        if (!it.value()) {
            continue;
        }
        it.value()->setArrangeActive(on);
        if (auto *host = contentHost(it.key())) {
            host->setArrangeActive(on);
        }
    }
    // The edge target bands show through Arrange and while dragging.
    if (edgeMode()) {
        m_edgeArea->setTargetBandsVisible(on || !m_edgeDragId.isEmpty());
    }
}

bool ContainerManager::containerDragActive() const
{
    if (!m_edgeDragId.isEmpty()) {
        return true;
    }
    return std::any_of(m_containers.cbegin(), m_containers.cend(), [](ContainerWidget* c) {
        return c && (c->geometryInteractionActive() || c->edgeDragActive());
    });
}

// ---- Workspace preview: four-edge strips ----------------------------------

bool ContainerManager::edgeMode() const
{
    return m_edgeArea && WorkspacePreview::enabled();
}

void ContainerManager::setEdgeDockArea(EdgeDockArea* area)
{
    if (m_edgeArea) {
        disconnect(m_edgeArea, nullptr, this, nullptr);
    }
    m_edgeArea = area;
    if (!area) {
        return;
    }
    applyEdgeDocking(m_panAreaShownAnnounced);
    // A dragged strip edge or extent is a geometry edit like any other.
    connect(area, &EdgeDockArea::thicknessChanged, this, [this] {
        if (m_store && !m_reconciling) {
            m_geometryCommit.start();
        }
    });
}

EdgeDockArea* ContainerManager::edgeDockArea() const
{
    return m_edgeArea;
}

void ContainerManager::applyEdgeStripContentHints(bool sideStripsOnly)
{
    if (!m_edgeArea) {
        return;
    }
    const DockEdge edges[] = {DockEdge::Left, DockEdge::Right, DockEdge::Top, DockEdge::Bottom};
    // What each strip's containers need across it. The header counts only
    // where it takes room (Shown); Reveal and Hidden reserve none.
    for (DockEdge edge : edges) {
        if (sideStripsOnly && EdgeDockStrip::orientationFor(edge) != Qt::Vertical) {
            // An end strip's preferred height follows its own signal
            // (preferredContentHeightChanged).
            continue;
        }
        int minimumCross = 0;
        int preferredCross = 0;
        for (QWidget* w : m_edgeArea->strip(edge)->containers()) {
            auto* c = qobject_cast<ContainerWidget*>(w);
            if (c == nullptr || c->isHidden()) {
                continue;
            }
            if (EdgeDockStrip::orientationFor(edge) == Qt::Vertical) {
                // The container's own minimum, and its scrolling content's:
                // a scroll area reports a small minimum of its own, so the
                // content's width is read from the scrolled body.
                int widest = qMax(c->minimumWidth(), c->minimumSizeHint().width());
                if (auto* scroll = c->contentHolder()->findChild<QScrollArea*>();
                    scroll != nullptr && scroll->widget() != nullptr) {
                    widest = qMax(widest, scroll->widget()->minimumSizeHint().width());
                }
                // 2026-12-02: and the content's own minimum as it stands
                // now. The container's minimum size hint is its layout's
                // cached one, renewed only when that layout next runs (an
                // event loop turn); a window built before it is shown has
                // had none since its content grew. A reconcile that set
                // each container's style sheet again used to renew it, and
                // set only when it changes (44eec1cc3) it does not, so the
                // side strip started narrow and widened after the window
                // showed, moving the right-anchored free containers.
                if (const auto* host = contentHost(c->id())) {
                    widest = qMax(widest, host->contentMinimumWidth());
                }
                const int userW = c->property("userMinWidth").toInt();
                const bool free = c->property("userMinFree").toBool();
                if (const auto* group = groupHost(c->id())) {
                    minimumCross = qMax(minimumCross,
                                        userW > 0 ? userW
                                                  : (free ? 0 : group->contentMinimumWidth()));
                } else {
                    minimumCross = qMax(minimumCross,
                                        userW > 0 ? userW : (free ? 0 : widest));
                }
            } else if (auto* host = contentHost(c->id())) {
                const int userH = c->property("userMinHeight").toInt();
                const bool free = c->property("userMinFree").toBool();
                minimumCross = qMax(minimumCross,
                                    userH > 0 ? userH
                                              : (free ? 0
                                                      : host->minimumSizeHint().height()
                                                            + c->headerExtent()));
                preferredCross = qMax(preferredCross,
                                      host->preferredContentHeight() + c->headerExtent());
            } else if (auto* group = groupHost(c->id())) {
                // A Top/Bottom tier must not be dragged below the tallest
                // child's visible minimum (AmpView's grid/readouts), unless
                // the operator reset it to free.
                const int userH = c->property("userMinHeight").toInt();
                const bool free = c->property("userMinFree").toBool();
                minimumCross = qMax(minimumCross,
                                    userH > 0 ? userH
                                              : (free ? 0
                                                      : group->contentMinimumHeight()
                                                            + c->headerExtent()));
                preferredCross = qMax(preferredCross,
                                      group->preferredContentHeight() + c->headerExtent());
            }
        }
        // A strip whose pallets are all locked must not be resized by its
        // thickness handle either (Main Panel 2's top divider).
        bool anyContainer = false;
        bool allLocked = true;
        for (QWidget* w : m_edgeArea->strip(edge)->containers()) {
            if (auto* cw = qobject_cast<ContainerWidget*>(w)) {
                anyContainer = true;
                if (!cw->isLocked()) { allLocked = false; }
            }
        }
        m_edgeArea->setStripResizeLocked(edge, anyContainer && allLocked);
        m_edgeArea->setStripContentHint(edge, minimumCross, preferredCross);
    }
}

void ContainerManager::scheduleEdgeStripContentHints()
{
    // A container's content minimum changed with no workspace change (an
    // applet showed wider controls): the side strip's floor follows at once.
    // Coalesced, so a burst of changes lays the strips out once.
    if (!m_edgeArea || m_edgeHintsPending) {
        return;
    }
    m_edgeHintsPending = true;
    QTimer::singleShot(0, this, [this] {
        m_edgeHintsPending = false;
        if (!m_edgeArea) {
            return;
        }
        // The content's need, not a user resize: nothing is captured.
        QScopedValueRollback<bool> guard(m_reconciling, true);
        applyEdgeStripContentHints(true);
        m_edgeArea->refreshLayout();
    });
}

void ContainerManager::layoutEdgeStrips(const WorkspaceDocument& document)
{
    // Document order is strip order.
    QMap<DockEdge, QList<QWidget*>> widgets;
    QMap<DockEdge, QStringList> ids;
    QHash<QString, const ContainerDocument*> byId;
    for (const auto& d : document.containers) { byId.insert(d.id, &d); }
    for (const auto& d : document.containers) {
        if (d.dockMode != DockMode::PanelDocked) {
            continue;
        }
        // A container hosted by a group is laid out by the group, not a strip.
        const auto parent = byId.constFind(d.groupParentId);
        if (!d.groupParentId.isEmpty() && parent != byId.constEnd() && isGroupHost(**parent)) {
            continue;
        }
        if (auto* c = container(d.id)) {
            widgets[d.edge].append(c);
            ids[d.edge].append(d.id);
        }
    }
    const DockEdge edges[] = {DockEdge::Left, DockEdge::Right, DockEdge::Top, DockEdge::Bottom};
    for (DockEdge edge : edges) {
        m_edgeArea->strip(edge)->setContainers(widgets.value(edge));
        const int thickness = document.arrangement.strips.value(edge).thickness;
        if (thickness > 0) {
            m_edgeArea->setThickness(edge, thickness);
        } else if (!m_geometryCommit.isActive()) {
            // A document with no thickness is the default rule, so another
            // profile's dragged thickness is not carried in. A drag still
            // waiting for its geometry commit is kept.
            m_edgeArea->clearThickness(edge);
        }
    }
    // Migration: the right strip takes the Main Panel's saved width, plus
    // the strip's padding (none on the right) so the panel keeps that width.
    if (!m_edgeArea->hasThickness(DockEdge::Right)) {
        const QJsonArray saved = document.extensions.value("splitterSizes").toArray();
        if (saved.size() == 2 && saved.at(1).toInt() > 0) {
            m_edgeArea->setThickness(DockEdge::Right,
                                     saved.at(1).toInt() + 2 * EdgeDockStrip::paddingFor(DockEdge::Right));
        }
    }
    applyEdgeStripContentHints(false);
    m_edgeArea->refreshLayout();
    for (DockEdge edge : edges) {
        const QStringList strip = ids.value(edge);
        const auto saved = document.arrangement.strips.value(edge).extents;
        if (strip.size() < 2) {
            continue;
        }
        // Saved sizes for the containers the strip knows; a container new
        // to the strip (moved in since the last capture) gets the mean
        // known share, so the known split keeps its ratio.
        QList<int> extents;
        int knownTotal = 0;
        int knownCount = 0;
        bool anyMissing = false;
        for (const QString& id : strip) {
            if (saved.contains(id)) {
                const int size = saved.value(id);
                extents.append(size);
                if (size > 0) {
                    knownTotal += size;
                    ++knownCount;
                }
            } else {
                extents.append(-1);
                anyMissing = true;
            }
        }
        if (anyMissing && knownCount > 0) {
            const int share = knownTotal / knownCount;
            for (int& size : extents) {
                if (size < 0) {
                    size = share;
                }
            }
        }
        if (!anyMissing || knownCount > 0) {
            m_edgeArea->strip(edge)->setExtents(extents);
        } else if (!m_geometryCommit.isActive()) {
            // No saved extents for these containers: the default split,
            // not the previous arrangement's.
            m_edgeArea->strip(edge)->resetExtents();
        }
    }
}

void ContainerManager::layoutGroupHosts(const WorkspaceDocument& document)
{
    for (const auto& d : document.containers) {
        if (!isGroupHost(d)) {
            continue;
        }
        auto* c = container(d.id);
        auto* gh = m_groupHosts.value(d.id);
        if (c == nullptr || gh == nullptr) {
            continue;
        }
        QList<QWidget*> children;
        for (const auto& child : document.containers) {
            if (child.groupParentId != d.id) {
                continue;
            }
            // A hidden child leaves the group's splitter; leaving a hidden
            // 1 px item in it made the whole group lay out blank after the
            // Output Spectrum toggle. It is re-added when shown again.
            if (!effectiveVisible(child)) {
                continue;
            }
            if (auto* w = container(child.id)) {
                int visibleRows = -1;
                int contentHeight = 0;
                if (auto* host = contentHost(child.id)) {
                    visibleRows = 0;
                    for (const auto& row : host->entryRows()) {
                        if (row.presentationVisible) {
                            ++visibleRows;
                        }
                    }
                    contentHeight = host->preferredContentHeight();
                }
                w->setProperty("groupContentHeight", contentHeight);
                // A multi-item legacy face (WaveNode) must not be stretched;
                // a single-face meter or an applet stack can take the room.
                // Unknown content (no host) is treated as a fixed face.
                w->setProperty("groupStretch",
                               child.fillHeight || (visibleRows >= 0 && visibleRows <= 1));
                // Horizontal fill: a child's content fills the child (Fill
                // Height), so shortening the pallet scales the faces with it
                // instead of adding per-child scrollbars. Only the header plus
                // a small grip is a hard floor.
                const bool horizontalGroup = d.groupLayout == QLatin1String("horizontal");
                int minHeight = 0;
                auto* groupChildWidget = qobject_cast<ContainerWidget*>(w);
                if (horizontalGroup && groupChildWidget != nullptr) {
                    minHeight = groupChildWidget->headerExtent() + 20;
                    groupChildWidget->setFillHeight(true);
                } else {
                    minHeight = w->minimumSizeHint().height();
                }
                w->setProperty("groupMinHeight", minHeight);
                // The size the child had before it joined the group: a
                // meter container's hint is much smaller than its face, so
                // the group must keep the saved size to avoid squeezing it.
                const QSize natural = child.geometry.isValid() ? child.geometry.size() : QSize();
                w->setProperty("groupNaturalWidth", natural.width());
                w->setProperty("groupNaturalHeight", natural.height());
                // A legacy/free canvas (WaveNode) must keep its aspect when
                // the pallet scales; stretching one axis is what disrupts it.
                const bool canvas = child.layout == ContentLayout::FreeCanvas
                    || child.layout == ContentLayout::LegacyCanvas;
                int contentH = natural.height();
                if (auto* cw = qobject_cast<ContainerWidget*>(w)) {
                    contentH = qMax(1, contentH - cw->headerExtent());
                }
                w->setProperty("groupAspect", canvas && contentH > 0
                                   ? double(natural.width()) / double(contentH)
                                   : 0.0);
                children.append(w);
            }
        }
        gh->setOrientation(d.groupLayout == QLatin1String("horizontal") ? Qt::Horizontal : Qt::Vertical);
        gh->setFill(d.groupFill);
        gh->setLocked(d.locked);
        QList<QPair<QString, QString>> groupChildren;
        for (const auto& child : document.containers) {
            if (child.groupParentId == d.id) {
                groupChildren.append(qMakePair(child.id, child.name));
            }
        }
        c->setGroupChildren(groupChildren);
        // WD5Y overlay: the group's horizontal layout decides whether its
        // children can anchor their width.
        c->setGroupHorizontal(d.groupLayout == QLatin1String("horizontal"));
        gh->setContainers(children);
        // Restore the operator's split for this pallet from the last save.
        // The values are pixel weights and refit() rescales them to the
        // current tier. Apply once per host, and only when every weight is
        // positive: zero weights would collapse every child into a corner.
        if (!gh->property("groupExtentsRestored").toBool()) {
            const QJsonObject all = document.extensions.value(QStringLiteral("groupExtents")).toObject();
            const QJsonArray saved = all.value(d.id).toArray();
            QList<int> extents;
            bool usable = !saved.isEmpty();
            for (const QJsonValue& value : saved) {
                const int size = value.toInt();
                if (size <= 0) { usable = false; }
                extents.append(size);
            }
            if (usable && extents.size() == children.size()) {
                gh->setExtents(extents);
            }
            gh->setProperty("groupExtentsRestored", true);
        }
        const int consoleW = m_dockParent != nullptr ? m_dockParent->width() : 0;
        const int consoleH = m_dockParent != nullptr ? m_dockParent->height() : 0;
        const int userW = qMax(d.config.value(QStringLiteral("minWidth")).toInt(0),
                               consoleW * d.config.value(QStringLiteral("minWidthPct")).toInt(0) / 100);
        const int userH = qMax(d.config.value(QStringLiteral("minHeight")).toInt(0),
                               consoleH * d.config.value(QStringLiteral("minHeightPct")).toInt(0) / 100);
        // A non-zero value replaces the automatic floor; 0 with minFree
        // removed it entirely (Reset); 0 without it is automatic.
        const bool minFree = d.config.value(QStringLiteral("minFree")).toBool(false);
        const int effectiveW = userW > 0 ? userW
                                         : (minFree ? 0 : gh->contentMinimumWidth());
        const int effectiveH = userH > 0 ? userH
                                         : (minFree ? 0 : gh->contentMinimumHeight());
        c->setProperty("userMinWidth", userW);
        c->setProperty("userMinHeight", userH);
        c->setProperty("userMinFree", minFree);
        c->setContentMinimumWidth(effectiveW);
        c->setMinimumHeight(effectiveH);
        QPointer<GroupContainerHost> guard(gh);
        QTimer::singleShot(0, gh, [guard] {
            if (guard) {
                guard->reflow();
            }
        });
        for (const auto& child : document.containers) {
            if (child.groupParentId != d.id) {
                continue;
            }
            if (auto* w = container(child.id)) {
                w->setVisible(effectiveVisible(child));
            }
        }
    }
}

void ContainerManager::setGroupAmpView(const QString& groupId, bool allow)
{
    if (!m_store || m_reconciling) {
        return;
    }
    WorkspaceDocument document = m_store->snapshot();
    int groupIndex = -1;
    int ampIndex = -1;
    for (int i = 0; i < document.containers.size(); ++i) {
        const auto& d = document.containers[i];
        if (d.id == groupId) {
            groupIndex = i;
        }
        if (d.config.value(QStringLiteral("helperContainer")).toString()
            == QLatin1String("helper.ampview")) {
            ampIndex = i;
        }
    }
    if (groupIndex < 0 || !isGroupHost(document.containers[groupIndex])) {
        return;
    }
    // The group's own flag mirrors the choice. It must agree with the helper
    // membership, or the next Container Settings Apply would read an
    // unchecked box and detach the AmpView again.
    document.containers[groupIndex].allowAmpView = allow;
    if (allow) {
        if (ampIndex < 0) {
            ContainerDocument amp;
            amp.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            amp.name = tr("AmpView");
            amp.layout = ContentLayout::VerticalStack;
            amp.dockMode = DockMode::PanelDocked;
            amp.groupParentId = groupId;
            amp.config[QStringLiteral("helperContainer")] = QStringLiteral("helper.ampview");
            amp.config[QStringLiteral("enabled")] = true;
            amp.allowAmpView = true;
            ContentEntry entry;
            entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            entry.typeId = QStringLiteral("helper.ampview");
            entry.name = tr("AmpView");
            entry.visible = true;
            amp.contents.append(entry);
            document.containers.append(amp);
        } else {
            auto& amp = document.containers[ampIndex];
            amp.groupParentId = groupId;
            amp.dockMode = DockMode::PanelDocked;
            amp.visible = true;
            amp.allowAmpView = true;
        }
    } else if (ampIndex >= 0) {
        auto& amp = document.containers[ampIndex];
        if (amp.groupParentId == groupId) {
            amp.groupParentId.clear();
            amp.visible = false;
        }
    }
    if (document != m_store->snapshot()) {
        commitWorkspace(document, document.revision);
    }
}

void ContainerManager::setGroupWidthAnchored(const QString& containerId, bool on)
{
    // WD5Y overlay: every child pallet of a horizontal group (Main Panel 2 and
    // the like) can hold a fixed width. "Anchor widths of all pallets" takes
    // each child's current on-screen width; "Release all" clears the anchors
    // so the row flexes again. The group or any of its children may ask.
    if (!m_store || m_reconciling) { return; }
    WorkspaceDocument document = m_store->snapshot();
    QString groupId;
    for (const ContainerDocument& c : document.containers) {
        if (c.id != containerId) { continue; }
        groupId = c.groupLayout == QLatin1String("horizontal") ? c.id : c.groupParentId;
        break;
    }
    if (groupId.isEmpty()) { return; }
    bool horizontal = false;
    for (const ContainerDocument& c : document.containers) {
        if (c.id == groupId) {
            horizontal = c.groupLayout == QLatin1String("horizontal");
            break;
        }
    }
    if (!horizontal) { return; }
    bool changed = false;
    for (ContainerDocument& c : document.containers) {
        if (c.groupParentId != groupId) { continue; }
        const QString key = QStringLiteral("anchorWidthPx");
        if (on) {
            ContainerWidget* w = container(c.id);
            const int px = (w && w->isVisible()) ? w->width() : 0;
            if (px <= 0) { continue; }
            if (c.config.value(key).toInt(0) != px) { c.config[key] = px; changed = true; }
        } else if (c.config.contains(key)) {
            c.config.remove(key);
            changed = true;
        }
    }
    if (changed) { commitWorkspace(document, document.revision); }
}

void ContainerManager::setAllContainerLocks(bool locked)
{
    if (!m_store || m_reconciling) { return; }
    WorkspaceDocument document = m_store->snapshot();
    bool changed = false;
    for (auto& d : document.containers) {
        if (d.locked != locked) { d.locked = locked; changed = true; }
    }
    if (changed) { commitWorkspace(document, document.revision); }
}

void ContainerManager::setAllItemLocks(bool locked)
{
    if (!m_store || m_reconciling) { return; }
    WorkspaceDocument document = m_store->snapshot();
    bool changed = false;
    for (auto& d : document.containers) {
        if (d.lockItemPositions != locked) { d.lockItemPositions = locked; changed = true; }
    }
    if (changed) { commitWorkspace(document, document.revision); }
}

void ContainerManager::setAllLocks(bool locked)
{
    if (!m_store || m_reconciling) { return; }
    WorkspaceDocument document = m_store->snapshot();
    bool changed = false;
    for (auto& d : document.containers) {
        if (d.locked != locked) { d.locked = locked; changed = true; }
        if (d.lockItemPositions != locked) { d.lockItemPositions = locked; changed = true; }
    }
    if (changed) { commitWorkspace(document, document.revision); }
}

QString ContainerManager::ensureAmpViewContainer(WorkspaceDocument& document)
{
    for (auto& d : document.containers) {
        if (d.config.value(QStringLiteral("helperContainer")).toString()
            == QLatin1String("helper.ampview")) {
            d.visible = true;
            d.allowAmpView = true;
            return d.id;
        }
    }
    ContainerDocument amp;
    amp.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    amp.name = tr("AmpView");
    amp.layout = ContentLayout::VerticalStack;
    amp.dockMode = DockMode::PanelDocked;
    amp.visible = true;
    amp.fillHeight = true;
    amp.allowAmpView = true;
    amp.config[QStringLiteral("helperContainer")] = QStringLiteral("helper.ampview");
    amp.config[QStringLiteral("enabled")] = true;
    ContentEntry entry;
    entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.typeId = QStringLiteral("helper.ampview");
    entry.name = tr("AmpView");
    entry.visible = true;
    amp.contents.append(entry);
    document.containers.append(amp);
    return amp.id;
}

QList<QPair<QString, QString>> ContainerManager::ampViewDockTargets() const
{
    QList<QPair<QString, QString>> targets;
    if (!m_store) {
        return targets;
    }
    const WorkspaceDocument document = m_store->snapshot();
    for (const auto& d : document.containers) {
        if (isGroupHost(d)) {
            targets.append(qMakePair(d.id, d.name));
        }
    }
    return targets;
}

void ContainerManager::installAmpViewInGroup(const QString& groupId)
{
    if (!m_store || m_reconciling) {
        return;
    }
    WorkspaceDocument document = m_store->snapshot();
    int groupIndex = -1;
    for (int i = 0; i < document.containers.size(); ++i) {
        if (document.containers[i].id == groupId) {
            groupIndex = i;
            break;
        }
    }
    if (groupIndex < 0 || !isGroupHost(document.containers[groupIndex])) {
        return;
    }
    // Installing the helper marks the host as allowing it, so Container
    // Settings opens with Allow AmpView checked and Apply keeps it.
    document.containers[groupIndex].allowAmpView = true;
    const QString ampId = ensureAmpViewContainer(document);
    int ampIndex = -1;
    for (int i = 0; i < document.containers.size(); ++i) {
        if (document.containers[i].id == ampId) {
            ampIndex = i;
            break;
        }
    }
    if (ampIndex < 0) {
        return;
    }
    ContainerDocument amp = document.containers.takeAt(ampIndex);
    amp.groupParentId = groupId;
    amp.dockMode = DockMode::PanelDocked;
    amp.visible = true;
    amp.allowAmpView = true;
    amp.screen.reset();
    amp.home.reset();
    amp.geometryPane.reset();
    int insertAt = document.containers.size();
    for (int i = document.containers.size() - 1; i >= 0; --i) {
        if (document.containers[i].groupParentId == groupId) {
            insertAt = i + 1;
            break;
        }
    }
    document.containers.insert(insertAt, amp);
    if (document != m_store->snapshot()) {
        commitWorkspace(document, document.revision);
    }
}

void ContainerManager::detachAmpView()
{
    if (!m_store || m_reconciling) {
        return;
    }
    WorkspaceDocument document = m_store->snapshot();
    bool changed = false;
    QString formerParent;
    for (auto& d : document.containers) {
        if (d.config.value(QStringLiteral("helperContainer")).toString()
            == QLatin1String("helper.ampview")) {
            if (!d.groupParentId.isEmpty() || d.visible) {
                formerParent = d.groupParentId;
                d.groupParentId.clear();
                d.visible = false;
                changed = true;
            }
        }
    }
    // The host no longer allows the helper: keep its flag in step so the
    // Container Settings box shows the real state.
    if (!formerParent.isEmpty()) {
        for (auto& d : document.containers) {
            if (d.id == formerParent) {
                d.allowAmpView = false;
            }
        }
    }
    if (changed) {
        commitWorkspace(document, document.revision);
    }
}

bool ContainerManager::ampViewDocked() const
{
    if (!m_store) {
        return false;
    }
    const WorkspaceDocument document = m_store->snapshot();
    for (const auto& d : document.containers) {
        if (d.config.value(QStringLiteral("helperContainer")).toString()
            == QLatin1String("helper.ampview")) {
            return !d.groupParentId.isEmpty() && d.visible;
        }
    }
    return false;
}

ContainerManager::GroupDropTarget ContainerManager::groupDropTargetAt(const QPoint& global) const
{
    GroupDropTarget best;
    qint64 bestArea = -1;
    for (auto it = m_groupHosts.constBegin(); it != m_groupHosts.constEnd(); ++it) {
        auto* c = container(it.key());
        auto* gh = it.value();
        if (c == nullptr || gh == nullptr || !c->isVisible()) {
            continue;
        }
        const QRect r(c->mapToGlobal(QPoint(0, 0)), c->size());
        if (!r.contains(global)) {
            continue;
        }
        const qint64 area = qint64(r.width()) * r.height();
        if (bestArea < 0 || area < bestArea) {
            bestArea = area;
            best.valid = true;
            best.groupId = it.key();
            best.index = gh->insertionIndexAt(global);
        }
    }
    return best;
}

bool ContainerManager::groupChainContains(const QString& groupId, const QString& ancestorId) const
{
    QString p = groupId;
    int depth = 0;
    while (!p.isEmpty() && depth++ < 32) {
        if (p == ancestorId) {
            return true;
        }
        const auto it = m_documentSizing.constFind(p);
        if (it == m_documentSizing.constEnd()) {
            break;
        }
        p = it->groupParentId;
    }
    return false;
}

void ContainerManager::moveContainerToGroup(const QString& id, const QString& groupId, int index)
{
    if (!m_store || m_reconciling) {
        return;
    }
    WorkspaceDocument document = m_store->snapshot();
    int childIndex = -1;
    int groupIndex = -1;
    for (int i = 0; i < document.containers.size(); ++i) {
        if (document.containers[i].id == id) { childIndex = i; }
        if (document.containers[i].id == groupId) { groupIndex = i; }
    }
    if (childIndex < 0 || groupIndex < 0 || childIndex == groupIndex
        || !isGroupHost(document.containers[groupIndex])) {
        return;
    }
    if (lockApplies() && (document.containers[childIndex].locked
                          || document.containers[groupIndex].locked)) {
        emit workspaceError(tr("Arrangement is locked"));
        return;
    }
    // A group cannot be moved inside itself or one of its descendants.
    QString walk = document.containers[groupIndex].groupParentId;
    int depth = 0;
    while (!walk.isEmpty() && depth++ < 32) {
        if (walk == id) {
            emit workspaceError(tr("A group cannot be placed inside itself"));
            return;
        }
        int parentIndex = -1;
        for (int i = 0; i < document.containers.size(); ++i) {
            if (document.containers[i].id == walk) { parentIndex = i; break; }
        }
        if (parentIndex < 0) {
            break;
        }
        walk = document.containers[parentIndex].groupParentId;
    }

    ContainerDocument child = document.containers.takeAt(childIndex);
    child.groupParentId = groupId;
    child.dockMode = DockMode::PanelDocked;
    child.screen.reset();
    child.home.reset();
    child.geometryPane.reset();

    QStringList order;
    for (const auto& other : document.containers) {
        if (other.groupParentId == groupId && other.id != id) {
            order.append(other.id);
        }
    }
    const int position = qBound(0, index, int(order.size()));
    int insertAt = document.containers.size();
    if (position < order.size()) {
        for (int i = 0; i < document.containers.size(); ++i) {
            if (document.containers[i].id == order.at(position)) {
                insertAt = i;
                break;
            }
        }
    } else if (!order.isEmpty()) {
        for (int i = 0; i < document.containers.size(); ++i) {
            if (document.containers[i].id == order.last()) {
                insertAt = i + 1;
                break;
            }
        }
    }
    document.containers.insert(insertAt, child);
    if (document != m_store->snapshot()) {
        commitWorkspace(document, document.revision);
    }
}

void ContainerManager::finishFloatDrag(const QString& id, const QPoint& global)
{
    if (!m_store || m_reconciling) {
        return;
    }
    const GroupDropTarget target = groupDropTargetAt(global);
    if (!target.valid || target.groupId == id || groupChainContains(target.groupId, id)) {
        return;
    }
    moveContainerToGroup(id, target.groupId, target.index);
}

void ContainerManager::onNativeMoveFinished(quintptr hwnd)
{
    for (auto it = m_floatingForms.constBegin(); it != m_floatingForms.constEnd(); ++it) {
        FloatingContainer* form = it.value();
        if (form != nullptr && quintptr(form->winId()) == hwnd) {
            finishFloatDrag(it.key(), QCursor::pos());
            return;
        }
    }
}

void ContainerManager::captureArrangement(WorkspaceDocument& document) const
{
    WorkspaceArrangement& arrangement = document.arrangement;
    const DockEdge edges[] = {DockEdge::Left, DockEdge::Right, DockEdge::Top, DockEdge::Bottom};
    for (DockEdge edge : edges) {
        EdgeStripLayout layout = arrangement.strips.value(edge);
        if (m_edgeArea->hasThickness(edge)) {
            layout.thickness = m_edgeArea->thickness(edge);
        }
        EdgeDockStrip* strip = m_edgeArea->strip(edge);
        const QList<int> sizes = strip->extents();
        const QList<QWidget*> widgets = strip->containers();
        int total = 0;
        for (int size : sizes) {
            total += size;
        }
        // Extents are read only from a laid-out strip.
        if (strip->isVisible() && total > 0) {
            layout.extents.clear();
            for (int i = 0; i < widgets.size() && i < sizes.size(); ++i) {
                auto* c = qobject_cast<ContainerWidget*>(widgets[i]);
                if (c && !c->isHidden()) {
                    layout.extents.insert(c->id(), sizes[i]);
                }
            }
        }
        // A hidden strip keeps its saved extents; ids of containers that
        // no longer exist are dropped from them.
        for (auto it = layout.extents.begin(); it != layout.extents.end();) {
            const bool exists = std::any_of(document.containers.cbegin(), document.containers.cend(),
                [&it](const ContainerDocument& value) { return value.id == it.key(); });
            it = exists ? std::next(it) : layout.extents.erase(it);
        }
        if (layout.thickness > 0 || !layout.extents.isEmpty() || !layout.extensions.isEmpty()) {
            arrangement.strips.insert(edge, layout);
        } else {
            arrangement.strips.remove(edge);
        }
    }
}

void ContainerManager::moveContainerToEdge(const QString& id, DockEdge edge, int index)
{
    if (!m_store || m_reconciling) {
        return;
    }
    WorkspaceDocument draft = m_store->snapshot();
    const auto indexOfId = [&draft](const QString& value) {
        for (int i = 0; i < draft.containers.size(); ++i) {
            if (draft.containers[i].id == value) {
                return i;
            }
        }
        return -1;
    };
    const int position = indexOfId(id);
    if (position < 0) {
        return;
    }
    if (lockApplies() && draft.containers[position].locked) {
        emit workspaceError(tr("Arrangement is locked"));
        return;
    }
    QStringList order;
    for (const auto& d : draft.containers) {
        if (d.dockMode == DockMode::PanelDocked && d.edge == edge) {
            order.append(d.id);
        }
    }
    int target = index < 0 ? order.size() : qBound(0, index, int(order.size()));
    const int self = order.indexOf(id);
    if (self >= 0) {
        if (self < target) {
            --target;
        }
        order.removeAt(self);
    }
    ContainerDocument moved = draft.containers.takeAt(position);
    moved.dockMode = DockMode::PanelDocked;
    moved.edge = edge;
    moved.groupParentId.clear();
    // A strip has no fold. Leaving it set would fold the card again the
    // next time it is Place Free.
    moved.qrzCollapsed = false;
    int insertAt = draft.containers.size();
    if (target < order.size()) {
        insertAt = indexOfId(order[target]);
    } else if (!order.isEmpty()) {
        insertAt = indexOfId(order.last()) + 1;
    }
    draft.containers.insert(insertAt, moved);
    if (draft != m_store->snapshot()) {
        commitWorkspace(draft, draft.revision);
    }
}

void ContainerManager::placeContainerFree(const QString& id)
{
    if (!m_store || m_reconciling) {
        return;
    }
    WorkspaceDocument draft = m_store->snapshot();
    for (auto& d : draft.containers) {
        if (d.id != id) {
            continue;
        }
        if (lockApplies() && d.locked) {
            emit workspaceError(tr("Arrangement is locked"));
            return;
        }
        // Centred over the spectrum pane, at its strip width and its
        // content's height (a strip stretches it), where it fits.
        QSize size = freePlacementSize(id, d);
        if (m_dockParent) {
            size = size.boundedTo(m_dockParent->size());
        }
        const QPoint origin = m_dockParent
            ? QPoint(qMax(0, (m_dockParent->width() - size.width()) / 2),
                     qMax(0, (m_dockParent->height() - size.height()) / 2))
            : QPoint();
        d.dockMode = DockMode::OverlayDocked;
        d.groupParentId.clear();
        // Off any spot another free container already has.
        d.geometry = defaultFreeRect(QRect(origin, size), id);
        // Placed for the pane as it is now.
        d.geometryPane.reset();
        d.screen.reset();
        commitWorkspace(draft, draft.revision);
        return;
    }
}

QSize ContainerManager::freePlacementSize(const QString& id, const ContainerDocument& d) const
{
    constexpr QSize kFallback(360, 300);
    constexpr int kMinimumHeight = 120;
    ContainerWidget* c = container(id);
    if (c == nullptr || c->width() <= 0) {
        return d.geometry.isValid() ? d.geometry.size() : kFallback;
    }
    if (d.dockMode != DockMode::PanelDocked) {
        QSize size = c->size();
        // A folded QRZ frame is the header. The place it is given keeps
        // the expanded height.
        if (c->isMinimised() && c->qrzExpandedSize().isValid()) {
            size.setHeight(c->qrzExpandedSize().height());
        }
        return size;
    }
    int height = c->height();
    if (auto* host = contentHost(id)) {
        height = qMin(height, qMax(kMinimumHeight,
                                   host->preferredContentHeight() + WorkspaceGroupHeader::kHeight));
    }
    // A top or bottom strip spans the window; free, it takes a usual width.
    constexpr int kEndStripFreeWidth = 640;
    const bool endStrip = d.edge == DockEdge::Top || d.edge == DockEdge::Bottom;
    return QSize(endStrip ? qMin(c->width(), kEndStripFreeWidth) : c->width(), height);
}

void ContainerManager::setGridAlignment(bool on)
{
    if (!m_store || m_reconciling || gridAlignment() == on) {
        return;
    }
    WorkspaceDocument draft = m_store->snapshot();
    draft.arrangement.gridAlignment = on;
    if (commitWorkspace(draft, draft.revision).status == CommitStatus::Saved) {
        emit gridAlignmentChanged(on);
    }
}

bool ContainerManager::gridAlignment() const
{
    return m_store && m_store->snapshot().arrangement.gridAlignment;
}

void ContainerManager::showDropPreviewForTest(DockEdge edge, int index)
{
    if (!m_edgeArea) {
        return;
    }
    m_edgeArea->setTargetBandsVisible(true);
    m_edgeArea->showDropPreview(edge, index);
}

void ContainerManager::clearDropPreviewForTest()
{
    if (!m_edgeArea) {
        return;
    }
    m_edgeArea->clearDropPreview();
    m_edgeArea->setTargetBandsVisible(arranging());
}

void ContainerManager::finishEdgeDrag(const QString& id, const QPoint& globalPos)
{
    if (!edgeMode() || m_edgeDragId != id) {
        return;
    }
    const GroupDropTarget groupTarget = groupDropTargetAt(globalPos);
    if (groupTarget.valid && groupTarget.groupId != id
        && !groupChainContains(groupTarget.groupId, id)) {
        m_edgeDragId.clear();
        m_edgeArea->clearDropPreview();
        m_edgeArea->setTargetBandsVisible(arranging());
        moveContainerToGroup(id, groupTarget.groupId, groupTarget.index);
        return;
    }
    const auto target = m_edgeArea->dropTargetAt(globalPos);
    // Only a strip container reports an edge drag when not arranging.
    const bool oneRule = m_edgeDragArranging || m_edgeDragMode != DockMode::PanelDocked;
    m_edgeDragId.clear();
    m_edgeArea->clearDropPreview();
    m_edgeArea->setTargetBandsVisible(arranging());
    if (oneRule) {
        finishArrangeDrop(id, globalPos);
        return;
    }
    if (target.valid) {
        moveContainerToEdge(id, target.edge, target.index);
        return;
    }
    if (!target.detach || !m_store) {
        // An invalid release restores: the container never left its strip.
        return;
    }
    // Pulled out of the main window: a floating shell under the pointer.
    WorkspaceDocument draft = m_store->snapshot();
    for (auto& d : draft.containers) {
        if (d.id != id) {
            continue;
        }
        const QSize size = freePlacementSize(id, d);
        d.dockMode = DockMode::Floating;
        d.groupParentId.clear();
        d.geometry = QRect(globalPos - QPoint(size.width() / 2, WorkspaceGroupHeader::kHeight / 2), size);
        d.screen = screenForNewWindow(d.geometry);
        if (commitWorkspace(draft, draft.revision).status == CommitStatus::Saved) {
            keepNewWindowPlace(id);
        }
        return;
    }
}
QRect ContainerManager::paneRectWithout(const QString& id) const
{
    QRect pane(m_dockParent->mapToGlobal(QPoint(0, 0)), m_dockParent->size());
    const ContainerWidget* c = container(id);
    if (!edgeMode() || !c || !c->isPanelDocked()) {
        return pane;
    }
    const DockEdge edge = c->dockEdge();
    for (const auto& d : m_store->snapshot().containers) {
        if (d.id != id && d.dockMode == DockMode::PanelDocked && d.edge == edge && effectiveVisible(d)) {
            // The strip stays open for its other containers.
            return pane;
        }
    }
    const QRect area(m_edgeArea->mapToGlobal(QPoint(0, 0)), m_edgeArea->size());
    switch (edge) {
    case DockEdge::Left:
        pane.setLeft(area.left());
        break;
    case DockEdge::Right:
        pane.setRight(area.right());
        break;
    case DockEdge::Top:
        pane.setTop(area.top());
        break;
    case DockEdge::Bottom:
        pane.setBottom(area.bottom());
        break;
    }
    return pane;
}

QRect ContainerManager::freeDropRect(const QRect& wanted, const QSize& pane) const
{
    QRect rect(wanted.topLeft(), wanted.size().boundedTo(pane));
    const auto inside = [&pane, &rect](const QPoint& topLeft) {
        return QPoint(std::clamp(topLeft.x(), 0, std::max(0, pane.width() - rect.width())),
                      std::clamp(topLeft.y(), 0, std::max(0, pane.height() - rect.height())));
    };
    rect.moveTopLeft(inside(rect.topLeft()));
    if (gridAlignment() && !(QApplication::keyboardModifiers() & Qt::AltModifier)) {
        rect.moveTopLeft(inside(workspaceSnappedTopLeft(rect.topLeft(), kWorkspaceSnapGridPx)));
    }
    return rect;
}

void ContainerManager::finishArrangeDrop(const QString& id, const QPoint& globalPos)
{
    if (m_groupDrag && id == m_groupDragId) {
        // A group lands where it was let go, all of it on the canvas: no
        // edge or window decides it. The grid snaps the group as one.
        m_groupDrag = false;
        if (ContainerWidget* dragged = container(id)) {
            QPoint delta = dragged->pos() - m_groupStart.value(id);
            if (gridAlignment() && !(QApplication::keyboardModifiers() & Qt::AltModifier)) {
                const QPoint at = m_groupStart.value(id) + delta;
                delta += workspaceSnappedTopLeft(at, kWorkspaceSnapGridPx) - at;
            }
            moveGroupBy(delta);
        }
        for (auto it = m_groupStart.cbegin(); it != m_groupStart.cend(); ++it) {
            if (container(it.key())) { rememberOperatorGeometry(it.key()); }
        }
        m_groupStart.clear();
        saveState();
        return;
    }
    ContainerWidget* c = container(id);
    FloatingContainer* form = m_floatingForms.value(id);
    if (!c || !m_store || !m_dockParent) {
        return;
    }
    const EdgeDockArea::DropTarget target = m_edgeArea->dropTargetAt(globalPos);
    // A free or floating container followed the pointer; a strip container
    // stayed in its strip.
    const bool followed = !c->isPanelDocked();
    const QRect start = m_interactionStart.value(id);
    QWidget* shown = c->isFloating() && form ? static_cast<QWidget*>(form) : c;
    if (followed) {
        m_dropSettled.insert(id);
    }
    const quint64 revision = m_store->snapshot().revision;
    // The header sits under the pointer where it was grabbed.
    const QPoint grab = c->dragGrabOffset();
    const QRect pane(m_dockParent->mapToGlobal(QPoint(0, 0)), m_dockParent->size());
    const QWidget* mainWindow = m_edgeArea->window();
    const bool outside = target.detach && !mainWindow->frameGeometry().contains(globalPos);

    const auto commitPlace = [this, &id, c](DockMode mode, const QRect& geometry, const QSize& paneSize = QSize()) {
        WorkspaceDocument draft = m_store->snapshot();
        for (auto& d : draft.containers) {
            if (d.id != id) {
                continue;
            }
            const QRect place = c->qrzPlaceToRemember(geometry);
            d.dockMode = mode;
            d.groupParentId.clear();
            d.geometry = place;
            d.geometryPane.reset();
            d.screen.reset();
            // The live fold comes with the place. These drops are free or
            // floating, which is where a QRZ fold is allowed.
            d.qrzCollapsed = c->isMinimised() && c->holdsQrzLookup();
            if (mode == DockMode::OverlayDocked && dockParentLaidOut()) {
                // Placed for the pane it lands in.
                d.geometryPane = paneSize.isValid() ? paneSize : m_dockParent->size();
            } else if (mode == DockMode::Floating) {
                if (const std::optional<ScreenInfo> on = m_screens->screenHolding(place)) {
                    d.screen = savedScreenOf(*on);
                }
            }
            commitWorkspace(draft, draft.revision);
            return;
        }
    };
    // Same dock mode as before: the operator's move, remembered and saved
    // now. A drop back on the start changes nothing.
    const auto keepMoved = [this, &id, &start, shown](const QPoint& topLeft) {
        if (shown->pos() != topLeft) {
            QScopedValueRollback<bool> guard(m_reconciling, true);
            shown->move(topLeft);
        }
        if (liveGeometry(id) != start) {
            rememberOperatorGeometry(id);
            saveState();
        }
    };
    const auto documentOf = [this, &id]() -> ContainerDocument {
        for (const auto& d : m_store->snapshot().containers) {
            if (d.id == id) {
                return d;
            }
        }
        return {};
    };

    if (target.valid) {
        moveContainerToEdge(id, target.edge, target.index);
    } else if (pane.contains(globalPos)) {
        if (c->isOverlayDocked()) {
            keepMoved(freeDropRect(c->geometry(), pane.size()).topLeft());
        } else if (c->isFloating()) {
            commitPlace(DockMode::OverlayDocked,
                        freeDropRect(QRect(m_dockParent->mapFromGlobal(shown->pos()), shown->size()), pane.size()));
        } else {
            // Its strip may close behind it: the place is for the pane as
            // it will be, so the container stays under the pointer.
            const QRect landing = paneRectWithout(id);
            const QSize size = freePlacementSize(id, documentOf());
            const QPoint offset(std::min(grab.x(), size.width() - 1), grab.y());
            commitPlace(DockMode::OverlayDocked,
                        freeDropRect(QRect(globalPos - offset - landing.topLeft(), size), landing.size()),
                        landing.size());
        }
    } else if (outside) {
        if (c->isFloating()) {
            // A window is only moved; the grid applies as it does to any
            // window move.
            QPoint topLeft = shown->pos();
            if (gridAlignment() && !(QApplication::keyboardModifiers() & Qt::AltModifier)) {
                topLeft = workspaceSnappedTopLeft(topLeft, kWorkspaceSnapGridPx);
            }
            keepMoved(topLeft);
        } else if (c->isOverlayDocked()) {
            commitPlace(DockMode::Floating, QRect(c->mapToGlobal(QPoint(0, 0)), c->size()));
        } else {
            const QSize size = freePlacementSize(id, documentOf());
            const QPoint offset(std::min(grab.x(), size.width() - 1), grab.y());
            commitPlace(DockMode::Floating, QRect(globalPos - offset, size));
        }
    }
    // Anywhere else inside the main window (its menu bar, status bar or
    // title bar) nothing can take the container: the drag is cancelled.
    if (followed && m_store->snapshot().revision == revision && liveGeometry(id) != start && start.isValid()) {
        // Cancelled, or nothing was saved: back where it started.
        QScopedValueRollback<bool> guard(m_reconciling, true);
        (c->isFloating() && form ? static_cast<QWidget*>(form) : c)->move(start.topLeft());
    }
}

void ContainerManager::applyWorkspaceHeader(ContainerWidget *c, const ContainerDocument &d)
{
    // A single entry's title is the header, so there is never a second bar.
    QString title = d.name;
    if (d.contents.size() == 1) {
        const auto &entry = d.contents.constFirst();
        title = entry.name;
        if (title.isEmpty() && m_registry) {
            for (const auto &descriptor : m_registry->descriptors()) {
                if (descriptor.typeId == entry.typeId) {
                    title = descriptor.title;
                }
            }
        }
        if (title.isEmpty()) {
            title = d.name;
        }
    }
    c->setWorkspaceTitle(title.isEmpty() ? d.id : title);
    // The source chip names a fixed slice; a container following the
    // selected receiver shows none.
    QString source;
    QColor colour;
    int menuRx = 0;
    if (d.config.value("rxSourceMode").toString() != QStringLiteral("followSelectedRx")
        && (d.config.contains("sliceId") || d.config.contains("rxSource"))) {
        const int slice = d.config.contains("sliceId") ? d.config.value("sliceId").toInt()
                                                       : d.config.value("rxSource").toInt(1) - 1;
        if (slice >= 0 && slice < 26) {
            source = QStringLiteral("RX %1").arg(QChar('A' + slice));
            colour = QColor::fromRgb(ControlRanges::sliceColour(slice));
            menuRx = slice + 1;
        }
    }
    // Workspace preview: a following container's chip reads Active, so the
    // source menu stays reachable.
    const bool follows = d.config.value("rxSourceMode").toString() == QStringLiteral("followSelectedRx");
    if (follows) {
        source = tr("Active");
        colour = QColor(Workspace::role("label-mid", Workspace::kLabelMid));
    }
    c->setFollowsSelectedRx(follows);
    c->setSourceMenuRx(menuRx);
    c->setWorkspaceSource(source, colour);
    c->setArrangeActive(arranging());
    c->setArrangeSwitchOn(m_arrangeMode);
}
void ContainerManager::setSliceAvailability(std::function<bool(int sliceId)> available)
{
    m_sliceAvailable = std::move(available);
    for (auto* c : std::as_const(m_containers)) {
        c->setSliceAvailability(m_sliceAvailable);
    }
}
bool ContainerManager::commitContainerSource(const QString& id, int rxSource)
{
    // No lock check: the source is not geometry, and the Container Settings
    // Source combo does not check the lock either.
    if (!m_store || m_reconciling) {
        return false;
    }
    WorkspaceDocument draft = m_store->snapshot();
    for (auto& d : draft.containers) {
        if (d.id != id) {
            continue;
        }
        if (rxSource == ContainerWidget::kActiveSliceSource) {
            d.config["rxSourceMode"] = QStringLiteral("followSelectedRx");
        } else {
            d.config.remove("rxSourceMode");
            ContainerSourceAdapter::writeContainerSource(d.config, rxSource);
        }
        return commitWorkspace(draft, draft.revision).status == CommitStatus::Saved;
    }
    return false;
}
bool ContainerManager::commitDockMode(const QString& id, DockMode mode)
{
    if (!m_store || m_reconciling) { return false; }
    WorkspaceDocument document = m_store->snapshot();
    for (auto &d : document.containers) {
        if (d.id == id) {
            if (lockApplies() && d.locked) {
                qCWarning(lcContainer) << "commitDockMode refused: locked" << id;
                emit workspaceError(tr("Arrangement is locked"));
                return true;
            }
            // A container that leaves the panel leaves its group too.
            if (mode != DockMode::PanelDocked) {
                d.groupParentId.clear();
            }
            if (mode == DockMode::Floating && d.dockMode == DockMode::PanelDocked && edgeMode()) {
                // Workspace preview: a strip container popped out keeps its
                // own size (its width, its content's height plus the
                // header), centred on the main window. The app has no
                // pop-out default size to use instead.
                const QSize size = freePlacementSize(id, d);
                const QRect anchor = m_edgeArea->window()->geometry();
                d.geometry = defaultWindowRect(
                    QRect(anchor.center() - QPoint(size.width() / 2, size.height() / 2), size));
            } else if (d.dockMode == DockMode::PanelDocked && mode != DockMode::PanelDocked) {
                // A docked container's rect is laid out, not remembered: it
                // leaves the panel at the size it has now, as it always did.
                if (ContainerWidget* docked = container(id); docked && docked->geometry().isValid()) {
                    d.geometry = docked->geometry();
                }
            }
            if (mode == DockMode::OverlayDocked && d.dockMode == DockMode::Floating && dockParentLaidOut()) {                // A window's rect is in screen coordinates. Made free, the
                // container's place is the rect it lands at inside the pane.
                const QSize size = d.geometry.isValid() ? d.geometry.size() : kPlacementFallbackSize;
                const QRect landing = d.geometry.isValid()
                    ? d.geometry
                    : QRect(QPoint((m_dockParent->width() - size.width()) / 2,
                                   (m_dockParent->height() - size.height()) / 2), size);
                d.geometry = defaultFreeRect(landing, id);
            }
            if (d.dockMode != mode) {
                // Its place is for the pane as it is now.
                d.geometryPane.reset();
                d.screen.reset();
                if (mode == DockMode::Floating) {
                    // The place it is given now is its remembered place.
                    d.screen = screenForNewWindow(d.geometry);
                }
            }
            const bool becomesWindow = mode == DockMode::Floating && d.dockMode != mode;
            d.dockMode = mode;
            if (mode == DockMode::PanelDocked) {
                // A strip has no fold.
                d.qrzCollapsed = false;
            }
            const CommitResult result = commitWorkspace(document, document.revision);
            qCWarning(lcContainer) << "commitDockMode" << id << "mode" << int(mode)
                                   << "status" << int(result.status) << result.error;
            if (result.status == CommitStatus::Saved && becomesWindow) {
                keepNewWindowPlace(id);
            }
            return true;
        }
    }
    return true;
}

void ContainerManager::followContentHeight(const QString& id)
{
    ContainerWidget* view = container(id);
    ContainerContentHost* content = contentHost(id);
    FloatingContainer* shell = m_floatingForms.value(id);
    if (!m_store || m_reconciling || GuiApplication::applicationQuitInProgress() || !view || !content
        || view->isMinimised()) {
        return;
    }
    const WorkspaceDocument latest = m_store->snapshot();
    const auto placement = std::find_if(latest.containers.cbegin(), latest.containers.cend(),
        [&id](const ContainerDocument& value) { return value.id == id; });
    if (placement == latest.containers.cend() || placement->dockMode == DockMode::PanelDocked) {
        return;
    }
    // Workspace preview: a popped-out object's window whose
    // height the operator set keeps it and only grows to fit.
    const bool operatorHeight = !placement->autoHeight && view->operatorSizesHeight();
    if ((!placement->autoHeight && !operatorHeight) || view->sizingHeightNow()) {
        return;
    }
    const bool window = placement->dockMode == DockMode::Floating;
    if (window && view->dragActive()) {
        // A drag moves a window and never resizes it. The end of the drag
        // runs this again (wireContainer).
        return;
    }
    QWidget* target = window ? static_cast<QWidget*>(shell) : view;
    if (!target) {
        return;
    }
    int height = content->preferredContentHeight() + view->headerExtent();
    if (const int available = availableHeightFor(target);
        placement->layout == ContentLayout::FreeCanvas && available > 0) {
        height = qMin(height, available);
    }
    if (operatorHeight) {
        height = qMax(height, target->height());
    }
    QSize wanted = QSize(qMax(target->width(), view->minimumSizeHint().width()), height)
        .expandedTo(target->minimumSize()).boundedTo(target->maximumSize());
    if (window && shell) {
        // Never larger than all the screens together.
        wanted = shell->fittedSize(wanted);
    }
    if (target->size() != wanted) {
        // Width changes settle through the host's viewport layout;
        // use live placement rather than replaying saved geometry.
        target->resize(wanted);
    }
}

void ContainerManager::wireContainer(ContainerWidget* container)
{
    connect(container, &ContainerWidget::geometryInteractionStarted, this, [this, container] {
        m_geometryCommit.stop();
        m_interactionStart[container->id()] = liveGeometry(container->id());
    });
    // The QRZ fold is part of the place. Saved as soon as it changes, so a
    // quit does not wait out the geometry timer, and a later commit does
    // not snapshot the card as open.
    connect(container, &ContainerWidget::minimisedChanged, this, [this, container](bool) {
        if (!m_store || m_reconciling || m_geometryCaptureSuppressed || !container->holdsQrzLookup()) {
            return;
        }
        saveState();
    });
    connect(container, &ContainerWidget::geometryInteractionFinished, this, [this, container] {
        if (m_store && !m_reconciling) {
            // Only a drag or grip resize that moved or resized the container
            // is the operator's: a press and release with no move, or a
            // cancelled drag, re-bases nothing.
            const QString id = container->id();
            const bool known = m_interactionStart.contains(id);
            const QRect start = m_interactionStart.take(id);
            if (known && liveGeometry(id).size() == start.size()) {
                // A move, not a resize. The height follower left a window
                // alone while the drag moved it; whatever its content asked
                // for meanwhile is given now.
                followContentHeight(id);
            }
            if (m_dropSettled.remove(id)) {
                // The drop rule placed it, saved it and reported the end of
                // the drag (finishArrangeDrop).
                return;
            }
            if (!known || liveGeometry(id) != start) {
                rememberOperatorGeometry(id);
            }
            if (container->operatorSizesHeight() && !container->autoHeight()) {
                // Workspace preview: a resize in height just made this
                // window's height the operator's. Saved now, so nothing
                // puts the content's height back before the delayed commit.
                saveState();
            } else {
                m_geometryCommit.start();
            }
        }
        emit containerDragFinished();
    });
    // A removed container is deleted later; by then the same id may name
    // a new container (removed and added again in one turn of the event
    // loop), which stays registered: dropped here, it was never released
    // at shutdown and its content host read the deleted registry.
    connect(container, &QObject::destroyed, this, [this, id=container->id(), container] {
        if (m_containers.value(id) == container) { m_containers.remove(id); }
    });
    connect(container, &ContainerWidget::floatRequested, this, [this, container]() {
        floatContainer(container->id());
    });
    connect(container, &ContainerWidget::dockRequested, this, [this, container]() {
        dockContainer(container->id());
    });
    connect(container, &ContainerWidget::waveNodeSpectrumRequested, this, [this](bool open) {
        if (open) {
            const QString id = ensureHelperContainer(QStringLiteral("helper.wavenode_spectrum"),
                                                     tr("Output Spectrum"), false, true);
            if (!id.isEmpty()) { m_waveNodeSpectrumId = id; }
            const auto show = [this] {
                if (ContainerWidget* c = waveNodeSpectrumWidget()) {
                    c->setVisible(true);
                    // Only a floating container has its own shell. For a
                    // docked one c->window() is the main console; showing/
                    // hiding it here closed the console while audio kept
                    // running (the Output Spectrum button bug).
                    if (c->isFloating()) {
                        if (QWidget* shell = c->window(); shell && shell != c) {
                            shell->show();
                            shell->raise();
                            shell->activateWindow();
                        }
                    }
                }
                updateWaveNodeSpectrumButtons();
            };
            show();
            QTimer::singleShot(0, this, show);
            QTimer::singleShot(100, this, show);
        } else {
            const QString id = waveNodeSpectrumContainerId();
            if (!id.isEmpty()) { setContainerVisible(id, false); }
            const auto hide = [this] {
                if (ContainerWidget* c = waveNodeSpectrumWidget()) {
                    // Again, only a floating container owns a shell; a docked
                    // one's window is the main console.
                    if (c->isFloating()) {
                        if (QWidget* shell = c->window(); shell && shell != c) { shell->hide(); }
                    }
                    c->hide();
                }
                updateWaveNodeSpectrumButtons();
            };
            hide();
            QTimer::singleShot(0, this, hide);
            QTimer::singleShot(100, this, hide);
        }
    });
    connect(container, &ContainerWidget::waveNodePanelStyleRequested, this,
            [this](const QString& style) { setWaveNodePanelStyle(style); });
    connect(container, &ContainerWidget::waveNodeTempUnitRequested, this,
            [this](const QString& unit) { setWaveNodeTempUnit(unit); });
    // WD5Y overlay: the container menu's WaveNode items window.
    connect(container, &ContainerWidget::waveNodeItemsRequested, this,
            [this, container] {
        if (auto* applet = qobject_cast<WaveNodeApplet*>(
                m_registry ? m_registry->singletonView(QStringLiteral("applet:wavenode")) : nullptr)) {
            applet->showItemsDialog(container);
        }
    });
    // WD5Y overlay: anchor all pallets of a horizontal group (Main Panel 2),
    // or release them, from the group or one of its child pallets.
    connect(container, &ContainerWidget::groupWidthAnchorRequested, this,
            [this, id = container->id()](bool on) { setGroupWidthAnchored(id, on); });
    connect(container, &ContainerWidget::helperArrangeRequested, this,
            [this, container](bool on) {
        if (!container) { return; }
        const QString kind = container->helperKind();
        if (kind == QLatin1String("helper.wavenode")) {
            if (auto* applet = qobject_cast<WaveNodeApplet*>(
                    m_registry ? m_registry->singletonView(QStringLiteral("applet:wavenode")) : nullptr)) {
                applet->setItemEditEnabled(on);
            }
        } else if (kind == QLatin1String("helper.hfauto")) {
            if (auto* applet = qobject_cast<HfAutoApplet*>(
                    m_registry ? m_registry->singletonView(QStringLiteral("applet:hfauto")) : nullptr)) {
                applet->setItemEditEnabled(on);
            }
        }
    });
    connect(container, &ContainerWidget::settingsRequested, this,
            [this, container]() {
        // The dialog opens once the menu that asked for it has returned,
        // and belongs to the main window, never to the container's shell:
        // Remove and Apply delete the container and its shell while the
        // dialog is still open, and a dialog on the stack owned by the
        // shell was freed with it (JJ 2026-10-09, "pointer being freed
        // was not allocated").
        QMetaObject::invokeMethod(this, [this, view = QPointer<ContainerWidget>(container)] {
            if (!view || this->container(view->id()) != view.data()) {
                return;
            }
            QWidget* shell = view->window();
            QWidget* owner = m_dockParent ? m_dockParent->window() : nullptr;
            // Owned by ScopedChildWidget: freed once even if the parent dies in exec().
            ScopedChildWidget<ContainerSettingsDialog> dialogOwner(view.data(), owner, this);
            ContainerSettingsDialog& dialog = *dialogOwner.get();
            if (shell && shell != owner) {
                // Over the shell, where it opened when the shell owned it.
                if (shell->windowFlags().testFlag(Qt::WindowStaysOnTopHint)) {
                    dialog.setWindowFlag(Qt::WindowStaysOnTopHint);
                }
                QRect frame(QPoint(), dialog.size());
                frame.moveCenter(shell->geometry().center());
                dialog.move(frame.topLeft());
            }
            dialog.exec();
        }, Qt::QueuedConnection);
    });
    connect(container, &ContainerWidget::notesChanged, this,
            [this, container](const QString& notes) {
        emit containerTitleChanged(container->id(), notes);
    });
    // Announce any MeterWidget that becomes a (descendant of) the
    // container's content. Listens for both the create path
    // (createContainer + caller setContent) and the restore path
    // (ContainerManager itself calls setContent after wireContainer).
    // During restoreState() m_suppressMeterAnnouncements is set so
    // the placeholder ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ setMeterFloating ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ fresh-meter cascade
    // doesn't emit twice; restoreState emits one manual announcement
    // after the final content is in place.
    connect(container, &ContainerWidget::contentChanged, this,
            [this](QWidget* content) {
        if (m_suppressMeterAnnouncements) { return; }
        if (auto* meter = innerMeterWidget(content)) {
            emit meterReadyForPolling(meter);
        }
    });
    QTimer::singleShot(0, this, [this] { updateWaveNodeSpectrumButtons(); });
}

QString ContainerManager::extractMeterItems(ContainerWidget* container)
{
    if (!container) { return {}; }
    // A group host owns its child containers; never treat a nested meter as
    // the group's own content.
    if (groupHost(container->id()) || qobject_cast<GroupContainerHost*>(container->content())) {
        return {};
    }
    QWidget* content = container->content();
    MeterWidget* meter = innerMeterWidget(content);
    if (!meter) { return {}; }

    const QString payload = meter->serializeItems();

    if (qobject_cast<MeterWidget*>(content) == meter) {
        // Bare MeterWidget as content ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â clear via setContent(nullptr) so
        // the content holder layout is empty during the upcoming reparent.
        container->setContent(nullptr);
    } else if (auto* panel = qobject_cast<AppletPanelWidget*>(content)) {
        // AppletPanelWidget header ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â detach the MeterWidget so the panel
        // can reparent with no native-window child.
        panel->clearHeaderWidget();
    }
    qCDebug(lcContainer) << "Extracted meter items from" << container->id()
                          << "bytes:" << payload.size();
    return payload;
}

void ContainerManager::installFreshMeter(ContainerWidget* container, const QString& payload)
{
    if (!container || payload.isEmpty()) { return; }
    if (groupHost(container->id()) || qobject_cast<GroupContainerHost*>(container->content())) {
        return;
    }

    auto* fresh = new MeterWidget();
    fresh->deserializeItems(payload);
    fresh->inferStackFromGeometry();
    for (MeterItem* item : fresh->items()) {
        container->wireInteractiveItem(item);
    }

    QWidget* content = container->content();
    if (auto* panel = qobject_cast<AppletPanelWidget*>(content)) {
        panel->setHeaderWidget(fresh, QStringLiteral("Meters"), 1.3f);
        // Same gate as the wireContainer contentChanged listener below
        // ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â restoreState emits one manual announcement per container
        // once the final content is in place.
        if (!m_suppressMeterAnnouncements) {
            emit meterReadyForPolling(fresh);
        }
    } else {
        // Bare content path (user-created containers) ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â setContent emits
        // contentChanged which routes into meterReadyForPolling.
        container->setContent(fresh);
    }
    qCDebug(lcContainer) << "Installed fresh meter for" << container->id()
                          << "items:" << fresh->items().size();
}

ContainerWidget* ContainerManager::duplicateContainer(const QString& sourceId)
{
    if (m_store && !m_reconciling) {
        WorkspaceDocument document=m_store->snapshot();
        for (const auto& source : document.containers) {
            if (source.id!=sourceId) { continue; }
            for (const auto& entry : source.contents) { if(entry.typeId.startsWith("applet:")) {
                m_storageError=QStringLiteral("A singleton applet already has a placement; move it instead of duplicating it"); emit workspaceError(m_storageError); return nullptr;
            } }
            auto copy=source; copy.id=QUuid::createUuid().toString(QUuid::WithoutBraces); copy.dockMode=DockMode::Floating;
            copy.groupParentId.clear();
            for (auto& entry : copy.contents) {
                // A copied LED or web image gets its own 4-char ID.
                if (m_registry) { entry=m_registry->withNewItemIdentity(entry); }
                entry.id=QUuid::createUuid().toString(QUuid::WithoutBraces); entry.returnLocation.reset();
            }
            showDuplicate(copy, source);
            document.containers.append(copy);
            if(commitWorkspace(document,document.revision).status!=CommitStatus::Saved) { return nullptr; }
            return container(copy.id);
        }
        return nullptr;
    }
    ContainerWidget* src = container(sourceId);
    if (!src) {
        qCWarning(lcContainer) << "duplicateContainer: unknown id:" << sourceId;
        return nullptr;
    }

    ContainerWidget* dup = createContainer(src->rxSource(), DockMode::Floating);
    if (!dup) { return nullptr; }

    // Copy user-editable state. The auto-generated ID on the new
    // container is deliberately preserved; everything else mirrors
    // the source.
    dup->setNotes(src->notes());
    dup->setBorder(src->hasBorder());
    dup->setBorderColor(src->borderColor());
    dup->setLocked(src->isLocked());
    dup->setLockItemPositions(src->lockItemPositions());
    dup->setContainerEnabled(src->isContainerEnabled());
    dup->setShowOnRx(src->showOnRx());
    dup->setShowOnTx(src->showOnTx());
    dup->setContainerMinimises(src->containerMinimises());
    dup->setContainerHidesWhenRxNotUsed(src->containerHidesWhenRxNotUsed());
    dup->setAutoHeight(src->autoHeight());
    dup->setFillHeight(src->fillHeight());
    dup->setAllowAmpView(src->allowAmpView());
    dup->setTitleBarVisible(src->isTitleBarVisible());
    dup->setPinOnTop(src->isPinOnTop());
    dup->setAxisLock(src->axisLock());
    dup->setDockedSize(src->dockedSize());

    qCDebug(lcContainer) << "Duplicated container:" << sourceId << "->" << dup->id();
    return dup;
}

void ContainerManager::showDuplicate(ContainerDocument& copy, const ContainerDocument& original) const
{
    // NereusSDR differs from Thetis on purpose here. Thetis's duplicate
    // (setup.cs:35197-35225 through MeterManager.ContainerToString /
    // ContainerFromString, MeterManager.cs:6147, 6217 [v2.10.3.15]) keeps
    // the original's state, so a copy of a hidden or docked container
    // arrives hidden or under the original, and the command looks like it
    // did nothing. Ours always shows the copy, floating, beside the
    // original.
    copy.visible = true;
    copy.config["enabled"] = true;
    copy.config.remove(QStringLiteral("hiddenByMacro"));
    if (!copy.contents.isEmpty()
        && std::none_of(copy.contents.cbegin(), copy.contents.cend(),
                        [](const ContentEntry& entry) { return entry.visible; })) {
        // Workspace preview: a container whose widgets are all hidden
        // leaves the screen (effectiveVisible), so the copy shows them.
        for (auto& entry : copy.contents) {
            entry.visible = true;
        }
    }
    QRect anchor;
    if (original.dockMode == DockMode::Floating) {
        anchor = original.geometry;
    } else if (ContainerWidget* c = container(original.id);
               c && c->width() >= ContainerWidget::kMinContainerWidth
               && c->height() >= ContainerWidget::kMinContainerHeight) {
        // Docked: the document holds dock-local geometry, so the anchor is
        // where the original is (or was last) on screen.
        anchor = QRect(c->mapToGlobal(QPoint(0, 0)), c->size());
    }
    if (!anchor.isValid()) {
        constexpr QSize kFallback(360, 300);
        const QSize size = original.geometry.isValid() ? original.geometry.size() : kFallback;
        const QRect window = m_dockParent ? m_dockParent->window()->geometry() : QRect(QPoint(100, 100), size);
        anchor = QRect(window.center() - QPoint(size.width() / 2, size.height() / 2), size);
    }
    copy.dockMode = DockMode::Floating;
    // Beside the original, and off any spot another container already has
    // (a second copy of the same original would land on the first).
    copy.geometry = defaultWindowRect(anchor.translated(kDuplicateOffsetPx, kDuplicateOffsetPx));
    copy.screen = screenForNewWindow(copy.geometry);
}

namespace {

QString requestedWaveNodePanelStyle()
{
    const QString value = AppSettings::instance()
                              .value(QStringLiteral("Helpers/WaveNodePanel"))
                              .toString().trimmed().toLower();
    return value == QLatin1String("modern") ? QStringLiteral("modern")
                                            : QStringLiteral("classic");
}

// A WaveNode helper keeps its window; only the item rects change with the
// face (Classic: imported Thetis layout; Modern: 2026.12.11 layout).
void setMeterRect(ContainerDocument& container, const QString& name, const QRectF& rect)
{
    for (ContentEntry& entry : container.contents) {
        if (entry.name != name) { continue; }
        entry.canvasRect = rect;
        QJsonObject properties = entry.config.value(QStringLiteral("properties")).toObject();
        if (!properties.isEmpty()) {
            properties[QStringLiteral("x")] = rect.x();
            properties[QStringLiteral("y")] = rect.y();
            properties[QStringLiteral("w")] = rect.width();
            properties[QStringLiteral("h")] = rect.height();
            entry.config[QStringLiteral("properties")] = properties;
        }
        return;
    }
}

void setLegacyRect(ContainerDocument& container, const QString& name, const QRectF& rect)
{
    for (ContentEntry& entry : container.contents) {
        if (entry.name != name) { continue; }
        entry.canvasRect = rect;
        QString raw = entry.config.value(QStringLiteral("legacyRecord")).toString();
        QStringList fields = raw.split(QLatin1Char('|'));
        if (fields.size() >= 5) {
            fields[1] = QString::number(rect.x(), 'f', 6);
            fields[2] = QString::number(rect.y(), 'f', 6);
            fields[3] = QString::number(rect.width(), 'f', 6);
            fields[4] = QString::number(rect.height(), 'f', 6);
            entry.config[QStringLiteral("legacyRecord")] = fields.join(QLatin1Char('|'));
        }
        return;
    }
}

// Rearrange the imported WaveNode items into the 2026.12.11 face. The item
// types, bindings and button macros are unchanged, so every control keeps
// working; only the placement (and the aspect of the window) changes.
void applyModernWaveNodeLayout(ContainerDocument& container)
{
    // Gauges: left = amp in, right = amp out.
    setMeterRect(container, QStringLiteral("RF Left"),  QRectF(0.0955, 0.2675, 0.1750, 0.4900));
    setMeterRect(container, QStringLiteral("RF Right"), QRectF(0.7295, 0.2675, 0.1750, 0.4900));

    // Four temperature bars along the bottom.
    setMeterRect(container, QStringLiteral("Temp 1 C"), QRectF(0.0536, 0.7900, 0.1000, 0.1450));
    setMeterRect(container, QStringLiteral("Temp 1 F"), QRectF(0.1607, 0.7900, 0.1000, 0.1450));
    setMeterRect(container, QStringLiteral("Temp 2 C"), QRectF(0.7393, 0.7900, 0.1000, 0.1450));
    setMeterRect(container, QStringLiteral("Temp 2 F"), QRectF(0.8464, 0.7900, 0.1000, 0.1450));

    // Captions above the temperature bars.
    setLegacyRect(container, QStringLiteral("Overlay Temp 1 C"), QRectF(0.0536, 0.7550, 0.1000, 0.0300));
    setLegacyRect(container, QStringLiteral("Overlay Temp 1 F"), QRectF(0.1607, 0.7550, 0.1000, 0.0300));
    setLegacyRect(container, QStringLiteral("Overlay Temp 2 C"), QRectF(0.7393, 0.7550, 0.1000, 0.0300));
    setLegacyRect(container, QStringLiteral("Overlay Temp 2 F"), QRectF(0.8464, 0.7550, 0.1000, 0.0300));

    // Centre column: status, SWR, power, band and DC volts.
    setLegacyRect(container, QStringLiteral("Overlay 36,39"), QRectF(0.2720, 0.2350, 0.4560, 0.0500));
    setLegacyRect(container, QStringLiteral("Overlay 37,30"), QRectF(0.2720, 0.2950, 0.4560, 0.0700));
    setLegacyRect(container, QStringLiteral("Overlay 36,48"), QRectF(0.2720, 0.3700, 0.4560, 0.0550));
    setLegacyRect(container, QStringLiteral("Overlay 36,58"), QRectF(0.2720, 0.4350, 0.4560, 0.0300));
    setLegacyRect(container, QStringLiteral("Overlay 36,65"), QRectF(0.2720, 0.4650, 0.4560, 0.0500));

    // Gauge captions under the dials, clear of the amp row.
    setLegacyRect(container, QStringLiteral("Overlay 14,60"), QRectF(0.0600, 0.7000, 0.2200, 0.0800));
    setLegacyRect(container, QStringLiteral("Overlay 68,60"), QRectF(0.7200, 0.7000, 0.2200, 0.0800));

    // Amp switches across the lower centre.
    setLegacyRect(container, QStringLiteral("OTHER_BUTTONS"), QRectF(0.2946, 0.7500, 0.4100, 0.0650));

    // Housekeeping buttons stay reachable along the top right.
    setLegacyRect(container, QStringLiteral("Hold"), QRectF(0.7200, 0.0600, 0.0580, 0.0500));
    setLegacyRect(container, QStringLiteral("PK / AVG"), QRectF(0.7830, 0.0600, 0.0550, 0.0500));
    setLegacyRect(container, QStringLiteral("SWR Protect + Reset"), QRectF(0.8430, 0.0600, 0.1420, 0.0500));

    container.config[QStringLiteral("waveNodePanel")] = QStringLiteral("modern");
}

} // namespace

QString ContainerManager::ensureHelperContainer(const QString& typeId, const QString& title,
                                                bool linkedHfAuto, bool linkedWaveNode,
                                                const QString& thetisDatPath,
                                                const QRect& preferredGeometry)
{
    if (!m_store || m_reconciling) { return {}; }
    // A helper container imported by an older build is replaced, so its item
    // positions follow the current .dat instead of the stale import. The
    // version is shared with ContainerSettingsDialog, so a layout loaded into
    // a helper container is not replaced at the next start.
    static constexpr int kThetisLayoutVersion = kHelperThetisLayoutVersion;
    WorkspaceDocument document = m_store->snapshot();
    if (repairWaveNodeRoundMeters(document) || repairHelperContainerBindings(document)) {
        if (commitWorkspace(document, document.revision).status == CommitStatus::Saved) {
            document = m_store->snapshot();
        }
    }


    // The old combined helper window (both panels in one container) is not
    // part of the two-container layout. Remove it as the dedicated ones are
    // made, so the operator does not have to delete it by hand.
    bool removedLegacy = false;
    for (int i = document.containers.size() - 1; i >= 0; --i) {
        const ContainerDocument& candidate = document.containers.at(i);
        if (!candidate.config.value(QStringLiteral("helperContainer")).toString().isEmpty()) {
            continue;
        }
        int helperPanels = 0;
        for (const auto& entry : candidate.contents) {
            if (entry.typeId.startsWith(QLatin1String("helper."))) { ++helperPanels; }
        }
        if (helperPanels > 1) {
            document.containers.removeAt(i);
            removedLegacy = true;
        }
    }
    if (removedLegacy) {
        if (commitWorkspace(document, document.revision).status != CommitStatus::Saved) {
            return {};
        }
        document = m_store->snapshot();
    }

    // A dedicated container already exists (marker, or only this helper's
    // panel): reveal it. A container that holds both helper panels is not
    // reused, so WaveNode and HF-Auto get separate containers.
    int staleImport = -1;
    for (int i = 0; i < document.containers.size(); ++i) {
        ContainerDocument& c = document.containers[i];
        const bool dedicated = c.config.value(QStringLiteral("helperContainer")).toString() == typeId;
        bool hasPanel = false;
        bool hasOtherHelper = false;
        for (const auto& entry : c.contents) {
            if (entry.typeId == typeId) { hasPanel = true; }
            else if (entry.typeId.startsWith(QLatin1String("helper."))) { hasOtherHelper = true; }
        }
        if (!dedicated && (!hasPanel || hasOtherHelper)) { continue; }
        if (dedicated && hasOtherHelper) { continue; }
        // Only a dedicated container that has no items at all needs the
        // shipped .dat import. An existing container is the operator's layout:
        // keep it and merely record the current import version. Re-importing
        // here overwrote every manual position and face change on startup.
        if (dedicated && !thetisDatPath.isEmpty() && QFile::exists(thetisDatPath)
            && c.contents.isEmpty()
            && c.config.value(QStringLiteral("thetisLayoutVersion")).toInt() != kThetisLayoutVersion) {
            staleImport = i;
            break;
        }
        bool renamed = false;
        if (typeId == QLatin1String("helper.wavenode_spectrum")
            && c.name == QLatin1String("Amp-Out Spectrum")) {
            c.name = title;
            renamed = true;
        }
        // Recording the version in memory is enough: the empty-content guard
        // above already prevents a re-import. Committing just to bump the
        // number rebuilt the live canvas on every start for no visual gain.
        const bool changed = renamed || !c.visible
            || c.config.value(QStringLiteral("hiddenByMacro")).toBool(false);
        c.visible = true;
        c.config[QStringLiteral("hiddenByMacro")] = false;
        c.config[QStringLiteral("thetisLayoutVersion")] = kThetisLayoutVersion;
        if (changed) { commitWorkspace(document, document.revision); }
        if (typeId == QLatin1String("helper.wavenode_spectrum")) {
            m_waveNodeSpectrumId = c.id;
        }
        showHelperContainer(c.id);
        return c.id;
    }
    if (staleImport >= 0) {
        document.containers.removeAt(staleImport);
        if (commitWorkspace(document, document.revision).status != CommitStatus::Saved) {
            return {};
        }
        document = m_store->snapshot();
    }

    // The helper's own Thetis layout, when it is shipped and decodes.
    if (!thetisDatPath.isEmpty()) {
        QFile file(thetisDatPath);
        if (file.open(QIODevice::ReadOnly)) {
            const DocumentResult decoded = ThetisContainerFile::decode(file.readAll());
            if (decoded.ok && decoded.document.containers.size() == 1) {
                ContainerDocument container = decoded.document.containers.first();
                QSet<QString> ids;
                for (const auto& existing : document.containers) { ids.insert(existing.id); }
                if (container.id.isEmpty() || ids.contains(container.id)) {
                    container.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                }
                container.name = title;
                container.dockMode = DockMode::Floating;
                // Thetis saves the HF-Auto container with auto-height on,
                // which pins its height and hides the resize grip. A helper
                // window is an ordinary meter window here.
                container.autoHeight = false;
                // The saved "minimises" flag also collapses the window to
                // its minimum before it is shown.
                container.config[QStringLiteral("containerMinimises")] = false;
                container.config[QStringLiteral("waveNodePanel")] = QStringLiteral("classic");
                container.config[QStringLiteral("helperContainer")] = typeId;
                if (preferredGeometry.isValid()) {
                    container.geometry = preferredGeometry;
                    const ScreenInfo screen = m_screens
                        ? m_screens->screenFor(container.geometry) : ScreenInfo{};
                    const QRect available = screen.available.isValid()
                        ? screen.available : screen.geometry;
                    if (available.isValid()) {
                        container.geometry.moveTopLeft(QPoint(
                            qBound(available.left(),
                                   container.geometry.left(),
                                   qMax(available.left(),
                                        available.right() - container.geometry.width())),
                            qBound(available.top(),
                                   container.geometry.top(),
                                   qMax(available.top(),
                                        available.bottom() - container.geometry.height()))));
                    }
                } else if (!container.geometry.isValid() || container.geometry.width() <= 0
                    || container.geometry.height() <= 0) {
                    container.geometry = typeId.contains(QLatin1String("hfauto"))
                        ? QRect(940, 180, 520, 320) : QRect(240, 180, 660, 480);
                } else {
                    // Fit the Thetis window to this monitor while keeping its
                    // aspect ratio, so the item layout is not stretched.
                    const ScreenInfo screen = m_screens
                        ? m_screens->screenFor(container.geometry) : ScreenInfo{};
                    const QRect available = screen.available.isValid()
                        ? screen.available : screen.geometry;
                    if (available.isValid()) {
                        const double scale = qMin(1.0,
                            qMin(qMin(720.0, available.width() * 0.9) / container.geometry.width(),
                                 (available.height() * 0.85) / container.geometry.height()));
                        container.geometry.setSize(QSize(
                            qMax(320, qRound(container.geometry.width() * scale)),
                            qMax(240, qRound(container.geometry.height() * scale))));
                        // The two helpers sit beside each other, not on top
                        // of one another: WaveNode at the left, HF-Auto to
                        // its right.
                        const int left = available.left() + 40;
                        const int wantedX = typeId.contains(QLatin1String("hfauto"))
                            ? left + 740 : left;
                        container.geometry.moveTopLeft(QPoint(
                            qBound(left, wantedX,
                                   qMax(left, available.right()
                                                 - container.geometry.width() - 40)),
                            available.top() + 40));
                    }
                }
                container.visible = true;
                container.linkedHfAuto = linkedHfAuto;
                container.linkedWaveNode = linkedWaveNode;
                container.config[QStringLiteral("helperContainer")] = typeId;
                container.config[QStringLiteral("thetisLayoutVersion")] = kThetisLayoutVersion;
                document.containers.append(container);
                if (commitWorkspace(document, document.revision).status == CommitStatus::Saved) {
                    keepNewWindowPlace(container.id);
                    showHelperContainer(container.id);
                    return container.id;
                }
            }
        }
    }

    // Fallback: a dedicated panel container (the .dat was not available).
    ContainerDocument container;
    container.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    container.name = title;
    container.layout = ContentLayout::VerticalStack;
    container.dockMode = DockMode::Floating;
    container.geometry = typeId.contains(QLatin1String("spectrum"))
        ? QRect(260, 180, 760, 460) : QRect(240, 180, 420, 300);
    container.visible = true;
    container.linkedHfAuto = linkedHfAuto;
    container.linkedWaveNode = linkedWaveNode;
    container.config[QStringLiteral("rxSource")] = 1;
    container.config[QStringLiteral("helperContainer")] = typeId;
    if (typeId == QLatin1String("helper.wavenode")) {
        container.config[QStringLiteral("waveNodePanel")] = QStringLiteral("classic");
    }
    ContentEntry entry;
    entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    entry.typeId = typeId;
    entry.name = title;
    entry.visible = true;
    container.contents.append(entry);
    document.containers.append(container);
    if (commitWorkspace(document, document.revision).status != CommitStatus::Saved) {
        return {};
    }
    keepNewWindowPlace(container.id);
    showHelperContainer(container.id);
    return container.id;
}

void ContainerManager::setWaveNodePanelStyle(const QString& style)
{
    const QString wanted = style.compare(QLatin1String("modern"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("modern") : QStringLiteral("classic");
    AppSettings::instance().setValue(QStringLiteral("Helpers/WaveNodePanel"), wanted);
    if (!m_store
        || !HelperApps::instance().enabled(HelperApps::Helper::WaveNode)) {
        return;
    }
    if (m_reconciling) {
        QTimer::singleShot(400, this, [this, style] { setWaveNodePanelStyle(style); });
        QTimer::singleShot(1200, this, [this, style] { setWaveNodePanelStyle(style); });
        return;
    }

    WorkspaceDocument document = m_store->snapshot();
    QString classicId;
    for (const ContainerDocument& c : document.containers) {
        if (c.config.value(QStringLiteral("helperContainer")).toString()
            == QLatin1String("helper.wavenode")) {
            classicId = c.id;
            break;
        }
    }
    if (classicId.isEmpty()) {
        classicId = ensureHelperContainer(
            QStringLiteral("helper.wavenode"), tr("WaveNode"), false, true,
            QCoreApplication::applicationDirPath()
                + QStringLiteral("/Container Files/WaveNode-good.dat"));
        document = m_store->snapshot();
    }
    if (classicId.isEmpty()) { return; }

    for (int i = document.containers.size() - 1; i >= 0; --i) {
        if (document.containers[i].config.value(QStringLiteral("helperContainer")).toString()
            == QLatin1String("helper.wavenode_modern")) {
            document.containers.removeAt(i);
        }
    }

    int index = -1;
    for (int i = 0; i < document.containers.size(); ++i) {
        if (document.containers[i].id == classicId) { index = i; break; }
    }
    if (index < 0) { return; }
    ContainerDocument& target = document.containers[index];
    target.visible = true;
    target.linkedWaveNode = true;

    // Native panel: the face is already in the applet. Only swap its meter
    // items and record the choice; there is no legacy canvas to re-import.
    if (auto* applet = qobject_cast<WaveNodeApplet*>(
            m_registry ? m_registry->singletonView(QStringLiteral("applet:wavenode")) : nullptr)) {
        // Presentation-only: the applet swaps its meter items in place. Do
        // not commit/re-show the container, which would reflow the pane and
        // change the window size for no layout reason.
        applet->setPanelStyle(wanted);
        if (ContainerWidget* w = container(classicId)) {
            w->setWaveNodePanelStyleName(wanted);
        }
        return;
    }

    if (!applyWaveNodePanelLayout(target, wanted)) { return; }
    target.config[QStringLiteral("waveNodePanel")] = wanted;
    target.config[QStringLiteral("waveNodeLayoutVersion")] =
        wanted == QLatin1String("modern") ? 2 : 1;
    target.config[QStringLiteral("thetisLayoutVersion")] = kHelperThetisLayoutVersion;

    commitWorkspace(document, document.revision);
    if (ContainerWidget* w = container(classicId)) {
        w->setWaveNodePanelStyleName(wanted);
    }
    showHelperContainer(classicId);
}
void ContainerManager::setWaveNodeTempUnit(const QString& unit)
{
    const QString value = unit.compare(QLatin1String("F"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("F") : QStringLiteral("C");
    AppSettings::instance().setValue(QStringLiteral("Helpers/WaveNodeTempUnit"), value);
    if (auto* applet = qobject_cast<WaveNodeApplet*>(
            m_registry ? m_registry->singletonView(QStringLiteral("applet:wavenode")) : nullptr)) {
        applet->setTempUnit(value);
        return;
    }
    setWaveNodePanelStyle(AppSettings::instance()
                              .value(QStringLiteral("Helpers/WaveNodePanel"),
                                     QStringLiteral("classic"))
                              .toString());
}

void ContainerManager::repairWaveNodeLayout()
{
    if (!m_store) { return; }
    if (m_reconciling) {
        QTimer::singleShot(500, this, [this] { repairWaveNodeLayout(); });
        return;
    }
    if (!m_registry) { return; }

    // Native WaveNode/HF-Auto panels: move any legacy helper face into the
    // applet's own canvas and replace the container contents with one applet
    // entry. From then on the container is an ordinary Nereus container.
    const bool waveApplet = m_registry->singletonView(QStringLiteral("applet:wavenode")) != nullptr;
    const bool hfApplet = m_registry->singletonView(QStringLiteral("applet:hfauto")) != nullptr;
    if (waveApplet || hfApplet) {
        WorkspaceDocument document = m_store->snapshot();
        bool changed = false;
        if (waveApplet) {
            changed = migrateHelperToApplet(document, m_registry,
                                            QStringLiteral("helper.wavenode"),
                                            QStringLiteral("applet:wavenode"),
                                            QStringLiteral("waveNodeFace")) || changed;
        }
        if (hfApplet) {
            changed = migrateHelperToApplet(document, m_registry,
                                            QStringLiteral("helper.hfauto"),
                                            QStringLiteral("applet:hfauto"),
                                            QStringLiteral("hfAutoFace")) || changed;
        }
        // Arrange support: save dragged geometry back into the applet entry and
        // mirror the container's "Lock items" switch onto the native face.
        if (auto* applet = qobject_cast<WaveNodeApplet*>(
                m_registry->singletonView(QStringLiteral("applet:wavenode")))) {
            if (!applet->property("waveFacePersist").toBool()) {
                connect(applet, &WaveNodeApplet::faceChanged, this,
                        [this](const QVector<ContentEntry>& face) {
                    if (!m_store) { return; }
                    WorkspaceDocument doc = m_store->snapshot();
                    for (ContainerDocument& c : doc.containers) {
                        if (c.config.value(QStringLiteral("helperContainer")).toString()
                            != QLatin1String("helper.wavenode")) {
                            continue;
                        }
                        if (c.contents.size() != 1
                            || c.contents.first().typeId != QLatin1String("applet:wavenode")) {
                            break;
                        }
                        QJsonArray array;
                        for (const ContentEntry& entry : face) {
                            array.append(faceEntryToJson(entry));
                        }
                        c.contents.first().extensions[QStringLiteral("waveNodeFace")] = array;
                        commitWorkspace(doc, doc.revision);
                        break;
                    }
                });
                applet->setProperty("waveFacePersist", true);
            }
        }
        if (auto* applet = qobject_cast<HfAutoApplet*>(
                m_registry->singletonView(QStringLiteral("applet:hfauto")))) {
            if (!applet->property("hfFacePersist").toBool()) {
                connect(applet, &HfAutoApplet::faceChanged, this,
                        [this](const QVector<ContentEntry>& face) {
                    if (!m_store) { return; }
                    WorkspaceDocument doc = m_store->snapshot();
                    for (ContainerDocument& c : doc.containers) {
                        if (c.config.value(QStringLiteral("helperContainer")).toString()
                            != QLatin1String("helper.hfauto")) {
                            continue;
                        }
                        if (c.contents.size() != 1
                            || c.contents.first().typeId != QLatin1String("applet:hfauto")) {
                            break;
                        }
                        QJsonArray array;
                        for (const ContentEntry& entry : face) {
                            array.append(faceEntryToJson(entry));
                        }
                        c.contents.first().extensions[QStringLiteral("hfAutoFace")] = array;
                        commitWorkspace(doc, doc.revision);
                        break;
                    }
                });
                applet->setProperty("hfFacePersist", true);
            }
        }
        if (!changed) { return; }
        if (commitWorkspace(document, document.revision).status != CommitStatus::Saved) {
            return;
        }
        for (const ContainerDocument& c : document.containers) {
            if (c.contents.size() == 1
                && (c.contents.first().typeId == QLatin1String("applet:wavenode")
                    || c.contents.first().typeId == QLatin1String("applet:hfauto"))) {
                showHelperContainer(c.id);
            }
        }
        return;
    }

    const QString style = AppSettings::instance()
                              .value(QStringLiteral("Helpers/WaveNodePanel"),
                                     QStringLiteral("classic"))
                              .toString()
                              .compare(QLatin1String("modern"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("modern") : QStringLiteral("classic");

    WorkspaceDocument document = m_store->snapshot();
    bool needsApply = false;
    bool found = false;
    bool hasRound = false;
    int version = -1;
    for (const ContainerDocument& c : document.containers) {
        if (c.config.value(QStringLiteral("helperContainer")).toString()
            != QLatin1String("helper.wavenode")) {
            continue;
        }
        found = true;
        hasRound = std::any_of(
            c.contents.cbegin(), c.contents.cend(),
            [](const ContentEntry& e) {
                return e.typeId == QLatin1String("WAVENODEROUND");
            });
        version = c.config.value(QStringLiteral("waveNodeLayoutVersion")).toInt();
        // Classic only needs work when round meters are still present. A
        // clean cross-needle container is already in the requested face; a
        // commit here would rebuild the live canvas and disturb its layout
        // for no visible change.
        needsApply = style == QLatin1String("modern")
            ? (version != 2 || !hasRound)
            : hasRound;
        break;
    }
    qCInfo(lcContainerTiming).noquote()
        << QStringLiteral("waveNode repair: style=%1 found=%2 version=%3 round=%4 needsApply=%5")
               .arg(style).arg(found).arg(version).arg(hasRound).arg(needsApply);
    if (needsApply) {
        // Apply the layout directly: this runs before the external helper is
        // necessarily reported as running, and the workspace must be clean
        // even if the operator never opens the helper's own window.
        bool applied = false;
        for (ContainerDocument& c : document.containers) {
            if (c.config.value(QStringLiteral("helperContainer")).toString()
                != QLatin1String("helper.wavenode")) {
                continue;
            }
            applied = applyWaveNodePanelLayout(c, style);
            c.config[QStringLiteral("thetisLayoutVersion")] = kHelperThetisLayoutVersion;
            break;
        }
        const CommitResult result = applied
            ? commitWorkspace(document, document.revision)
            : CommitResult{CommitStatus::Invalid, document.revision, QStringLiteral("apply failed")};
        qCInfo(lcContainerTiming).noquote()
            << QStringLiteral("waveNode repair commit: applied=%1 status=%2 error=%3")
                   .arg(applied).arg(int(result.status)).arg(result.error);
        if (result.status == CommitStatus::Saved) {
            for (const ContainerDocument& c : document.containers) {
                if (c.config.value(QStringLiteral("helperContainer")).toString()
                    == QLatin1String("helper.wavenode")) {
                    if (ContainerWidget* w = container(c.id)) {
                        w->setWaveNodePanelStyleName(style);
                    }
                    showHelperContainer(c.id);
                    break;
                }
            }
        }
        return;
    }

    if (!repairWaveNodeRoundMeters(document)) { return; }
    if (commitWorkspace(document, document.revision).status != CommitStatus::Saved) {
        return;
    }
    for (const ContainerDocument& c : document.containers) {
        if (c.config.value(QStringLiteral("helperContainer")).toString()
            == QLatin1String("helper.wavenode")) {
            showHelperContainer(c.id);
            break;
        }
    }
}

void ContainerManager::showHelperContainer(const QString& id)
{
    auto* widget = container(id);
    if (widget) {
        widget->setWaveNodePanelStyleName(
            AppSettings::instance()
                .value(QStringLiteral("Helpers/WaveNodePanel"), QStringLiteral("classic"))
                .toString());
        widget->setVisible(true);
    }
    // Only a floating helper has a window of its own. A docked helper's shell
    // is empty, and showing it put a blank frame on the desktop.
    if (widget && widget->dockMode() == DockMode::Floating) {
        if (auto* form = m_floatingForms.value(id)) {
            form->show();
            form->raise();
            form->activateWindow();
            // The main window can re-raise itself after a button press; one
            // more raise after the event loop puts the new panel in front.
            QTimer::singleShot(0, form, [form] { form->raise(); });
        }
    }
}

void ContainerManager::resetHelperContainers()
{
    if (!m_store || m_reconciling) { return; }
    WorkspaceDocument document = m_store->snapshot();
    QVector<ContainerDocument> kept;
    for (const auto& container : document.containers) {
        bool helper = !container.config.value(QStringLiteral("helperContainer")).toString().isEmpty();
        if (!helper) {
            for (const auto& entry : container.contents) {
                if (entry.typeId.startsWith(QLatin1String("helper."))) { helper = true; break; }
            }
        }
        if (!helper) { kept.append(container); }
    }
    document.containers = kept;
    commitWorkspace(document, document.revision);

    HelperApps& helpers = HelperApps::instance();
    const QString files = QCoreApplication::applicationDirPath()
        + QStringLiteral("/Container Files/");
    if (helpers.enabled(HelperApps::Helper::WaveNode)) {
        ensureHelperContainer(QStringLiteral("helper.wavenode"), tr("WaveNode"), false, true,
                              files + QStringLiteral("WaveNode-good.dat"));
        setWaveNodePanelStyle(AppSettings::instance()
                                  .value(QStringLiteral("Helpers/WaveNodePanel"),
                                         QStringLiteral("classic")).toString());
    }
    if (helpers.enabled(HelperApps::Helper::HfAuto)) {
        ensureHelperContainer(QStringLiteral("helper.hfauto"), tr("HF-Auto"), true, false,
                              files + QStringLiteral("Palstar_HF-Auto.dat"));
    }
}

ContainerWidget* ContainerManager::createContainer(int rxSource, DockMode mode)
{
    if (m_store && !m_reconciling) {
        QElapsedTimer timing;
        timing.start();
        const auto logTotal = qScopeGuard([&timing] {
            qCDebug(lcContainerTiming).noquote()
                << QStringLiteral("create container: total %1 ms").arg(timing.nsecsElapsed() / 1.0e6, 0, 'f', 2);
        });
        WorkspaceDocument document = m_store->snapshot();
        ContainerDocument d; d.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        d.name = QStringLiteral("Container"); d.layout = ContentLayout::VerticalStack; d.dockMode = mode; d.config["rxSource"] = rxSource;
        document.containers.append(d);
        if (document.mainContainerId.isEmpty()) { document.mainContainerId = d.id; }
        if (commitWorkspace(document, document.revision).status != CommitStatus::Saved) { return nullptr; }
        if (mode == DockMode::Floating) {
            // A new window has no place of its own: the one it is given is
            // saved, so the next start puts it there again.
            keepNewWindowPlace(d.id);
        }
        return container(d.id);
    }
    // From Thetis MeterManager.cs:5613-5673
    auto* container = new ContainerWidget(nullptr);
    container->setRxSource(rxSource);
    container->setDockMode(mode);

    auto* floatingForm = new FloatingContainer(rxSource);
    floatingForm->setScreenSource(m_screens);
    floatingForm->setId(container->id());

    wireContainer(container);

    m_containers.insert(container->id(), container);
    m_floatingForms.insert(container->id(), floatingForm);

    // Place container according to dock mode
    switch (mode) {
    case DockMode::PanelDocked:
        container->setParent(m_splitter);
        m_splitter->addWidget(container);
        m_panelContainerId = container->id();
        container->show();
        break;
    case DockMode::OverlayDocked:
        container->setParent(m_dockParent);
        container->show();
        container->raise();
        break;
    case DockMode::Floating:
        setMeterFloating(container, floatingForm);
        break;
    }

    qCDebug(lcContainer) << "Created container:" << container->id()
                          << "rx:" << rxSource << "mode:" << static_cast<int>(mode);
    emit containerAdded(container->id());
    return container;
}

void ContainerManager::destroyContainer(const QString& id)
{
    if (m_store && !m_reconciling) {
        QElapsedTimer timing;
        timing.start();
        const auto result = m_arrange->removeContainer(id);
        qCDebug(lcContainerTiming).noquote()
            << QStringLiteral("destroy container: total %1 ms").arg(timing.nsecsElapsed() / 1.0e6, 0, 'f', 2);
        if (!result.ok) {
            emit workspaceError(result.error);
        }
        return;
    }
    // From Thetis MeterManager.cs:6533-6579
    // Upstream inline attribution preserved verbatim (MeterManager.cs:6563):
    //   f.Dispose();//[2.10.3.7]MW0LGE // we have to dispose it because close() prevent this being freed up
    if (!m_containers.contains(id)) {
        qCWarning(lcContainer) << "destroyContainer: unknown id:" << id;
        return;
    }

    if (m_floatingForms.contains(id)) {
        FloatingContainer* form = m_floatingForms.take(id);
        form->hide();
        form->deleteLater();
    }

    // A group host must not take its children down with it. Detach them; the
    // arrange controller has already cleared their parent in the document.
    if (auto* group = m_groupHosts.take(id)) {
        for (QWidget* w : group->containers()) {
            w->setParent(nullptr);
            w->hide();
        }
    }

    ContainerWidget* container = m_containers.take(id);
    container->hide();
    container->setParent(nullptr);
    container->deleteLater();

    if (m_panelContainerId == id) {
        m_panelContainerId.clear();
    }

    qCDebug(lcContainer) << "Destroyed container:" << id;
    emit containerRemoved(id);
}

void ContainerManager::floatContainer(const QString& id)
{
    qCWarning(lcContainer) << "floatContainer requested" << id
                           << "store" << (m_store != nullptr) << "reconciling" << m_reconciling;
    if (commitDockMode(id, DockMode::Floating)) { return; }
    if (!m_containers.contains(id) || !m_floatingForms.contains(id)) {
        return;
    }
    setMeterFloating(m_containers[id], m_floatingForms[id]);
}

void ContainerManager::dockContainer(const QString& id)
{
    if (!m_containers.contains(id) || !m_floatingForms.contains(id)) {
        return;
    }
    if (m_store && WorkspacePreview::enabled() && returnHome(id)) {
        // Workspace preview: back where it was popped out of.
        return;
    }
    // Return to previous dock mode
    if (id == m_panelContainerId) {
        panelDockContainer(id);
    } else {
        overlayDockContainer(id);
    }
}

void ContainerManager::panelDockContainer(const QString& id)
{
    if (commitDockMode(id, DockMode::PanelDocked)) { return; }
    if (!m_containers.contains(id) || !m_floatingForms.contains(id)) {
        return;
    }
    ContainerWidget* container = m_containers[id];
    FloatingContainer* form = m_floatingForms[id];

    form->setContainerFloating(false);
    form->hide();
    container->hide();
    const QString payload = extractMeterItems(container);
    container->setParent(m_splitter);
    m_splitter->addWidget(container);
    container->setDockMode(DockMode::PanelDocked);
    container->show();
    installFreshMeter(container, payload);
    m_panelContainerId = id;

    qCDebug(lcContainer) << "Panel-docked container:" << id;
}

void ContainerManager::overlayDockContainer(const QString& id)
{
    if (commitDockMode(id, DockMode::OverlayDocked)) { return; }
    if (!m_containers.contains(id) || !m_floatingForms.contains(id)) {
        return;
    }
    ContainerWidget* container = m_containers[id];
    FloatingContainer* form = m_floatingForms[id];

    // From Thetis MeterManager.cs:5867-5893
    form->setContainerFloating(false);
    form->hide();
    container->hide();
    const QString payload = extractMeterItems(container);
    container->setParent(m_dockParent);
    container->setDockMode(DockMode::OverlayDocked);
    container->restoreLocation();
    container->show();
    container->raise();
    installFreshMeter(container, payload);

    qCDebug(lcContainer) << "Overlay-docked container:" << id;
}

void ContainerManager::setMeterFloating(ContainerWidget* container, FloatingContainer* form)
{
    // From Thetis MeterManager.cs:5894-5918
    container->hide();
    const QString payload = extractMeterItems(container);
    form->takeOwner(container);
    form->setContainerFloating(true);
    container->setDockMode(DockMode::Floating);
    container->setTopMost();  // Re-apply pin-on-top now that parent is set
    if (form->ensureVisiblePosition(m_dockParent, m_screens)) {
        // A place the app chose: not one another window already has.
        form->setGeometry(defaultWindowRect(form->geometry(), container->id()));
    }
    form->show();
    installFreshMeter(container, payload);
    qCDebug(lcContainer) << "Floated container:" << container->id();
}

void ContainerManager::returnMeterFromFloating(ContainerWidget* container, FloatingContainer* form)
{
    // From Thetis MeterManager.cs:5867-5893
    form->setContainerFloating(false);
    form->hide();
    container->hide();
    const QString payload = extractMeterItems(container);
    container->setParent(m_dockParent);
    container->setDockMode(DockMode::OverlayDocked);
    container->restoreLocation();
    container->show();
    container->raise();
    installFreshMeter(container, payload);
    qCDebug(lcContainer) << "Docked container:" << container->id();
}

void ContainerManager::recoverContainer(const QString& id)
{
    if (m_store && !m_reconciling) {
        WorkspaceDocument document=m_store->snapshot();
        for (auto& d : document.containers) { if(d.id==id) {
            d.visible=true; d.config["enabled"]=true;
            if(d.dockMode==DockMode::Floating) { d.dockMode=DockMode::OverlayDocked; }
            if(m_dockParent) { const QSize size=d.geometry.isValid()?d.geometry.size():QSize(360,300); d.geometry=defaultFreeRect(QRect(QPoint(qMax(0,(m_dockParent->width()-size.width())/2),qMax(0,(m_dockParent->height()-size.height())/2)),size), id); }
            // Centred for the pane as it is now.
            d.geometryPane.reset();
            d.screen.reset();
            commitWorkspace(document,document.revision); return;
        } }
        return;
    }
    // From Thetis MeterManager.cs:6514-6531
    if (!m_containers.contains(id)) {
        return;
    }
    ContainerWidget* container = m_containers[id];

    if (container->isFloating()) {
        overlayDockContainer(id);
    }
    container->setContainerEnabled(true);
    container->show();

    if (m_dockParent) {
        int cx = (m_dockParent->width() / 2) - (container->width() / 2);
        int cy = (m_dockParent->height() / 2) - (container->height() / 2);
        container->move(cx, cy);
        container->storeLocation();
    }
    qCDebug(lcContainer) << "Recovered container:" << id;
}

// ---- Windows and their monitors -------------------------------------------

void ContainerManager::setScreenSourceForTest(ScreenSource* source)
{
    m_screens = source ? source : ScreenSource::system();
    for (FloatingContainer* form : std::as_const(m_floatingForms)) {
        if (form) {
            form->setScreenSource(m_screens);
        }
    }
}

ScreenInfo ContainerManager::mainWindowScreen() const
{
    if (m_dockParent && m_dockParent->window()) {
        return m_screens->screenFor(m_dockParent->window()->geometry());
    }
    return m_screens->primary();
}

int ContainerManager::availableHeightFor(const QWidget* target) const
{
    const QRect onScreen(target->mapToGlobal(QPoint(0, 0)), target->size());
    return m_screens->screenFor(onScreen).available.height();
}

void ContainerManager::refreshWindowSizeLimits()
{
    for (FloatingContainer* form : std::as_const(m_floatingForms)) {
        if (form) {
            form->refreshDesktopLimit();
        }
    }
}

void ContainerManager::watchScreen(QScreen* screen)
{
    if (screen) {
        // A monitor whose resolution or place changed: the limit only.
        connect(screen, &QScreen::geometryChanged, this, &ContainerManager::refreshWindowSizeLimits,
                Qt::UniqueConnection);
        // And its windows as for a screen that came or went: a window left
        // where its header cannot be reached is brought back. Queued, as
        // those are, so the change has been applied.
        connect(screen, &QScreen::geometryChanged, this, &ContainerManager::screensChanged,
                static_cast<Qt::ConnectionType>(Qt::QueuedConnection | Qt::UniqueConnection));
        connect(screen, &QScreen::availableGeometryChanged, this, &ContainerManager::screensChanged,
                static_cast<Qt::ConnectionType>(Qt::QueuedConnection | Qt::UniqueConnection));
    }
}

std::optional<SavedScreen> ContainerManager::screenForNewWindow(const QRect& geometry) const
{
    if (!windowIsHome(geometry, std::nullopt, false)) {
        return std::nullopt;
    }
    const std::optional<ScreenInfo> on = m_screens->screenHolding(geometry);
    return on ? std::optional<SavedScreen>(savedScreenOf(*on)) : std::nullopt;
}

void ContainerManager::keepNewWindowPlace(const QString& id)
{
    const ContainerWidget* c = container(id);
    if (!m_store || m_reconciling || !c || !c->isFloating() || !m_displaced.contains(id)) {
        return;
    }
    // Its document place could not be used, so the app chose one. The
    // operator asked for this window: that place is its own from now on.
    rememberOperatorGeometry(id);
    saveState();
}

QRect ContainerManager::defaultWindowRect(const QRect& wanted) const
{
    return defaultWindowRect(wanted, QString());
}

QRect ContainerManager::defaultWindowRect(const QRect& wanted, const QString& exceptId) const
{
    const std::optional<ScreenInfo> holding = m_screens->screenHolding(wanted);
    return windowRectOn(wanted, holding ? *holding : mainWindowScreen(), exceptId);
}

QRect ContainerManager::windowRectOn(const QRect& wanted, const ScreenInfo& screen, const QString& exceptId) const
{
    // Every visible container's top-left, in screen coordinates.
    QVector<QPoint> taken;
    for (auto it = m_containers.constBegin(); it != m_containers.constEnd(); ++it) {
        ContainerWidget* c = it.value();
        if (!c || it.key() == exceptId) {
            continue;
        }
        if (c->isFloating()) {
            const FloatingContainer* form = m_floatingForms.value(it.key());
            if (form && form->isVisible()) {
                taken.append(form->geometry().topLeft());
            }
        } else if (c->isOverlayDocked() && !c->isHidden() && c->parentWidget()) {
            taken.append(c->mapToGlobal(QPoint(0, 0)));
        }
    }
    return cascaded(wanted, screen.available, taken, kCascadeOffsetPx);
}

QRect ContainerManager::defaultFreeRect(const QRect& wanted, const QString& exceptId) const
{
    QVector<QPoint> taken;
    for (auto it = m_containers.constBegin(); it != m_containers.constEnd(); ++it) {
        const ContainerWidget* c = it.value();
        if (c && it.key() != exceptId && c->isOverlayDocked() && !c->isHidden()
            && c->parentWidget() == m_dockParent) {
            taken.append(c->geometry().topLeft());
        }
    }
    const QRect pane = dockParentLaidOut() ? QRect(QPoint(0, 0), m_dockParent->size()) : QRect();
    return cascaded(wanted, pane, taken, kCascadeOffsetPx);
}

QRect ContainerManager::nearestClearFreeRect(const QRect& wanted, const QString& exceptId) const
{
    if (!dockParentLaidOut()) {
        return defaultFreeRect(wanted, exceptId);
    }
    const QRect pane(QPoint(0, 0), m_dockParent->size());
    const QRect start = FloatingContainer::clampedGeometry(wanted, pane, kPlacementMinimum);
    QVector<QRect> others;
    for (auto it = m_containers.constBegin(); it != m_containers.constEnd(); ++it) {
        const ContainerWidget* c = it.value();
        if (c && it.key() != exceptId && c->isOverlayDocked() && !c->isHidden()
            && c->parentWidget() == m_dockParent) {
            others.append(c->geometry());
        }
    }
    // The least move ends with each coordinate either where it was wanted
    // (held inside the pane) or flush against a side of the pane or of
    // another container, so those are the only places to try.
    QVector<int> lefts{start.x(), pane.left(), pane.right() + 1 - start.width()};
    QVector<int> tops{start.y(), pane.top(), pane.bottom() + 1 - start.height()};
    for (const QRect& other : others) {
        lefts.append(other.left() - start.width());
        lefts.append(other.right() + 1);
        tops.append(other.top() - start.height());
        tops.append(other.bottom() + 1);
    }
    std::optional<QRect> best;
    qint64 bestMoved = 0;
    for (const int left : lefts) {
        for (const int top : tops) {
            const QRect at(QPoint(left, top), start.size());
            if (!pane.contains(at)) {
                continue;
            }
            const bool covers = std::any_of(others.cbegin(), others.cend(),
                [&at](const QRect& other) { return other.intersects(at); });
            if (covers) {
                continue;
            }
            const QPoint moved = at.topLeft() - wanted.topLeft();
            const qint64 distance = qint64(moved.x()) * moved.x() + qint64(moved.y()) * moved.y();
            if (!best || distance < bestMoved) {
                best = at;
                bestMoved = distance;
            }
        }
    }
    // Nowhere in the pane is clear: off the others' top-lefts, as any
    // default placement is.
    return best ? *best : defaultFreeRect(wanted, exceptId);
}

bool ContainerManager::windowIsHome(const QRect& remembered, const std::optional<SavedScreen>& screen,
                                    bool restoring) const
{
    if (!remembered.isValid()) {
        return false;
    }
    if (screen) {
        // Its monitor is here, and the place is still on it (a monitor
        // known by its serial may have been moved in the arrangement).
        const std::optional<ScreenInfo> present = m_screens->matching(*screen, remembered);
        return present && remembered.intersects(present->geometry) && (!restoring || headerReachable(remembered));
    }
    // An older layout names no monitor: any present screen the rect is on
    // will do. A rect at the origin is the place a window never given one
    // lands at, where the main window hides it (see
    // FloatingContainer::ensureVisiblePosition); it was never a chosen place.
    return remembered.topLeft() != QPoint(0, 0) && m_screens->onAnyScreen(remembered)
        && (!restoring || headerReachable(remembered));
}

bool ContainerManager::sizesWindowDifferently(const ContainerDocument& before, const ContainerDocument& now)
{
    // What a window's size follows besides its geometry: whether its
    // height is its content's, and what that content and its header are.
    static const QStringList kChromeKeys{QStringLiteral("border"), QStringLiteral("noControls")};
    const bool chrome = std::any_of(kChromeKeys.cbegin(), kChromeKeys.cend(), [&before, &now](const QString& key) {
        return before.config.value(key) != now.config.value(key);
    });
    return chrome || before.autoHeight != now.autoHeight || before.contents != now.contents
        || before.layout != now.layout || before.header != now.header || before.popOutShell != now.popOutShell;
}

bool ContainerManager::headerReachable(const QRect& remembered) const
{
    // The window's own header is the top strip of its rect. A piece of it
    // under the system's own bars cannot be taken hold of, so it is the
    // screen's usable area that counts.
    const QRect header(remembered.topLeft(), QSize(remembered.width(), ContainerWidget::kTitleBarHeight));
    const int wide = qMin(kHeaderReachWidthPx, header.width());
    const QVector<ScreenInfo> present = m_screens->screens();
    return std::any_of(present.cbegin(), present.cend(), [&header, wide](const ScreenInfo& screen) {
        const QRect usable = screen.available.isValid() ? screen.available : screen.geometry;
        const QRect shared = usable.intersected(header);
        return shared.width() >= wide && shared.height() >= kHeaderReachHeightPx;
    });
}

QRect ContainerManager::displacedWindowRect(const QString& id, const QRect& remembered,
                                            const std::optional<SavedScreen>& screen, const QSize& size) const
{
    const std::optional<ScreenInfo> own = screen ? m_screens->matching(*screen, remembered) : std::nullopt;
    const ScreenInfo target = own ? *own : mainWindowScreen();
    QRect wanted;
    if (remembered.isValid() && screen && target.geometry.isValid()) {
        // Where it was on its own monitor, on this one, so windows that
        // were apart stay apart.
        wanted = QRect(remembered.topLeft() - screen->geometry.topLeft() + target.geometry.topLeft(), size);
    } else {
        // Over the main window, as a window with no place always was.
        const QRect over = m_dockParent && m_dockParent->window() ? m_dockParent->window()->geometry()
                                                                  : target.available;
        wanted = QRect(QPoint(over.center().x() - size.width() / 2, over.center().y() - size.height() / 2), size);
    }
    return windowRectOn(wanted, target, id);
}

void ContainerManager::placeFloatingWindow(const QString& id, const QRect& remembered,
                                           const std::optional<SavedScreen>& screen, FloatingContainer* form,
                                           bool fromDocument, bool restoring)
{
    if (windowIsHome(remembered, screen, restoring)) {
        const bool wasAway = m_displaced.remove(id);
        if ((fromDocument || wasAway) && form->pos() != remembered.topLeft()) {
            form->move(remembered.topLeft());
        }
        const ContainerWidget* c = container(id);
        if (wasAway && c && !c->autoHeight() && form->size() != form->fittedSize(remembered.size())) {
            // Back at its own size too, had the other screen been smaller.
            form->resize(form->fittedSize(remembered.size()));
        }
        return;
    }
    if (m_displaced.contains(id) && m_screens->onAnyScreen(form->geometry())) {
        // Already shown somewhere the operator can reach.
        return;
    }
    form->setGeometry(displacedWindowRect(id, remembered, screen, form->size()));
    m_displaced.insert(id);
}

void ContainerManager::bringAppletOnScreen(const QString& typeId)
{
    if (!m_store || typeId.isEmpty()) {
        return;
    }
    const WorkspaceDocument document = m_store->snapshot();
    for (const auto& d : document.containers) {
        const bool holds = std::any_of(d.contents.cbegin(), d.contents.cend(),
                                       [&typeId](const ContentEntry& entry) { return entry.typeId == typeId; });
        if (!holds) {
            continue;
        }
        FloatingContainer* form = m_floatingForms.value(d.id);
        if (const ContainerWidget* c = container(d.id); c && c->isFloating() && form && form->isVisible()) {
            keepWindowReachable(d.id);
            form->raise();
        }
        return;
    }
}

void ContainerManager::keepWindowReachable(const QString& id)
{
    ContainerWidget* c = container(id);
    FloatingContainer* form = m_floatingForms.value(id);
    if (!c || !form || !c->isFloating() || c->geometryInteractionActive()
        || GuiApplication::applicationQuitInProgress() || m_screens->screens().isEmpty()
        || headerReachable(form->geometry())) {
        return;
    }
    // The app's own move: nothing is remembered or committed for it.
    QScopedValueRollback<bool> guard(m_reconciling, true);
    const QRect remembered = m_rememberedGeometry.value(id, form->geometry());
    const std::optional<SavedScreen> screen = m_rememberedScreen.value(id);
    if (windowIsHome(remembered, screen, true)) {
        // Its own place is on a screen: back there.
        m_displaced.remove(id);
        form->move(remembered.topLeft());
    } else {
        form->setGeometry(displacedWindowRect(id, remembered, screen, form->size()));
        m_displaced.insert(id);
    }
    qCDebug(lcContainer) << "Window" << id << "brought where its header can be reached:" << form->geometry();
}

void ContainerManager::keepWindowsReachable()
{
    const QStringList ids = m_floatingForms.keys();
    for (const QString& id : ids) {
        if (FloatingContainer* form = m_floatingForms.value(id); form && form->isVisible()) {
            keepWindowReachable(id);
        }
    }
}

void ContainerManager::screensChanged()
{
    refreshWindowSizeLimits();
    if (!m_store || m_reconciling || GuiApplication::applicationQuitInProgress()) {
        return;
    }
    // The app's own moves: nothing is remembered or committed for them.
    QScopedValueRollback<bool> guard(m_reconciling, true);
    const WorkspaceDocument document = m_store->snapshot();
    for (const auto& d : document.containers) {
        ContainerWidget* c = container(d.id);
        FloatingContainer* form = m_floatingForms.value(d.id);
        if (d.dockMode != DockMode::Floating || !c || !form || !c->isFloating()
            || c->geometryInteractionActive()) {
            continue;
        }
        placeFloatingWindow(d.id, m_rememberedGeometry.value(d.id, d.geometry),
                            m_rememberedScreen.value(d.id, d.screen), form, false, true);
    }
    // A window at its own place is left there only while its header can be
    // reached (one the system moved off the screens comes back).
    keepWindowsReachable();
}


bool ContainerManager::dockParentLaidOut() const
{
    return m_dockParent && (m_dockParent->isWindow() || m_dockParentResized);
}

QRect ContainerManager::liveGeometry(const QString& id) const
{
    ContainerWidget* c = container(id);
    if (!c) {
        return {};
    }
    FloatingContainer* form = m_floatingForms.value(id);
    return c->isFloating() && form ? form->geometry() : c->geometry();
}

void ContainerManager::rememberOperatorGeometry(const QString& id)
{
    ContainerWidget* c = container(id);
    if (!m_store || !c || m_geometryCaptureSuppressed) {
        return;
    }
    const QRect live = liveGeometry(id);
    c->trackQrzExpandedWidth(live.width());
    // Scale to Window: what the operator set on the scaled layout is kept
    // as the place it stands for in the layout's own size, with that
    // layout's pane, so the rest of the layout and the saved zoom agree.
    const bool scaled = c->isOverlayDocked() && dockParentLaidOut() && unscaledPlace(id, live) != live;
    const QRect place = scaled ? unscaledPlace(id, c->qrzPlaceToRemember(live)) : c->qrzPlaceToRemember(live);
    m_rememberedGeometry[id] = place;
    if (c->isOverlayDocked()) {
        if (dockParentLaidOut()) {
            m_rememberedPane[id] = m_dockParent->size();
            c->setDelta(QPoint(m_dockParent->width(), m_dockParent->height()));
        } else {
            m_rememberedPane.remove(id);
        }
        c->setDockedLocation(place.topLeft());
        c->setDockedSize(place.size());
    } else {
        m_rememberedPane.remove(id);
        if (c->isFloating()) {
            // The monitor it was put on goes with the place, and the window
            // is where the operator wants it wherever it was shown before.
            const std::optional<ScreenInfo> on = m_screens->screenHolding(place);
            m_rememberedScreen[id] = on ? std::optional<SavedScreen>(savedScreenOf(*on)) : std::nullopt;
            m_displaced.remove(id);
        }
    }
    m_provisionalPane.remove(id);
    m_pendingGeometry.insert(id);
    if (!m_reconciling) {
        m_geometryCommit.start();
    }
}

void ContainerManager::placeFreeContainers()
{
    if (m_dockParent) {
        placeFreeContainersIn(m_dockParent->size());
    }
}

void ContainerManager::placeFreeContainersIn(const QSize& pane)
{
    if (!m_store || !dockParentLaidOut()) {
        // Before the pane has a size of its own the containers sit at their
        // remembered rects, as reconcile left them.
        return;
    }
    // The app's own moves: nothing is captured for them.
    QScopedValueRollback<bool> guard(m_reconciling, true);
    for (auto it = m_containers.constBegin(); it != m_containers.constEnd(); ++it) {
        ContainerWidget* c = it.value();
        if (!c || !c->isOverlayDocked() || c->parentWidget() != m_dockParent || c->geometryInteractionActive()) {
            continue;
        }
        const QRect place = m_rememberedGeometry.value(it.key());
        if (!place.isValid()) {
            continue;
        }
        if (!m_rememberedPane.contains(it.key()) || m_provisionalPane.contains(it.key())) {
            // No pane size came with the place (an older document, a menu
            // command): it is for the pane as it is now. While the pane is
            // still on the way to its first settled size that baseline
            // follows it, so the container is shown at its saved place for
            // the size the pane ends at, not for one it passed through.
            m_rememberedPane[it.key()] = pane;
            if (!m_paneSettled) {
                m_provisionalPane.insert(it.key());
            }
        }
        const QSize base = m_rememberedPane.value(it.key());
        // The anchor values the widget carries mirror the remembered place.
        c->setDockedLocation(place.topLeft());
        c->setDockedSize(place.size());
        c->setDelta(QPoint(base.width(), base.height()));
        QRect shown(anchoredTopLeft(place.topLeft(), c->axisLock(), pane - base), place.size());
        QSize minimum = c->minimumSizeHint().expandedTo(QSize(260, 24));
        if (m_scaleToWindowAnnounced) {
            // Scale to Window: the layout scaled to fit the pane, centred;
            // the axis lock has nothing to hold. The content zooms with it.
            const WindowFit fit = windowFit(base, pane);
            const QPointF topLeft = QPointF(place.topLeft()) * fit.scale + fit.offset;
            shown = QRect(QPoint(int(std::lround(topLeft.x())), int(std::lround(topLeft.y()))),
                          QSize(int(std::lround(place.width() * fit.scale)),
                                int(std::lround(place.height() * fit.scale))));
            c->setWindowScale(fit.scale);
            minimum = c->minimumSize().expandedTo(QSize(ContainerWidget::kFreeMinContainerWidth, 24));
        } else {
            c->setWindowScale(1.0);
        }
        if (c->isMinimised()) {
            // The saved place stays the expanded card. The bar is the header.
            // The fold itself is qrzCollapsed, restored when the workspace opens.
            shown.setHeight(ContainerWidget::qrzCollapsedHeight());
        } else if (c->autoHeight()) {
            // Derived from the content on reconcile, not remembered.
            shown.setHeight(c->height());
        }
        shown = FloatingContainer::clampedGeometry(shown, QRect(QPoint(0, 0), pane), minimum);
        if (shown != c->geometry()) {
            c->setGeometry(shown);
        }
    }
}

void ContainerManager::updateDockedPositions(int hDelta, int vDelta)
{
    if (m_store) {
        placeFreeContainersIn(QSize(hDelta, vDelta));
        return;
    }
    // From Thetis MeterManager.cs:5812-5865 ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â overlay-docked only
    for (auto it = m_containers.constBegin(); it != m_containers.constEnd(); ++it) {
        ContainerWidget* c = it.value();
        if (!c->isOverlayDocked()) {
            continue;
        }

        QPoint dockedLoc = c->dockedLocation();
        QPoint delta = c->delta();
        QPoint newLocation;

        switch (c->axisLock()) {
        case AxisLock::Right:
        case AxisLock::BottomRight:
            newLocation = QPoint(dockedLoc.x() - delta.x() + hDelta,
                                 dockedLoc.y() - delta.y() + vDelta);
            break;
        case AxisLock::BottomLeft:
        case AxisLock::Left:
            newLocation = QPoint(dockedLoc.x(),
                                 dockedLoc.y() - delta.y() + vDelta);
            break;
        case AxisLock::TopLeft:
            newLocation = QPoint(dockedLoc.x(), dockedLoc.y());
            break;
        case AxisLock::Top:
        case AxisLock::TopRight:
            newLocation = QPoint(dockedLoc.x() - delta.x() + hDelta,
                                 dockedLoc.y());
            break;
        case AxisLock::Bottom:
            newLocation = QPoint(dockedLoc.x() - delta.x() + hDelta,
                                 dockedLoc.y() - delta.y() + vDelta);
            break;
        }

        if (m_dockParent) {
            int maxX = m_dockParent->width() - c->width();
            int maxY = m_dockParent->height() - c->height();
            newLocation.setX(std::clamp(newLocation.x(), 0, std::max(0, maxX)));
            newLocation.setY(std::clamp(newLocation.y(), 0, std::max(0, maxY)));
        }

        if (newLocation != c->pos()) {
            c->move(newLocation);
        }
    }
}

void ContainerManager::saveSplitterState()
{
    if (m_store) { saveState(); return; }
    if (!m_splitter) {
        return;
    }
    QList<int> sizes = m_splitter->sizes();
    QStringList parts;
    for (int s : sizes) {
        parts << QString::number(s);
    }
    AppSettings::instance().setValue(QStringLiteral("MainSplitterSizes"),
                                    parts.join(QLatin1Char(',')));
}

void ContainerManager::restoreSplitterState()
{
    if (m_store) {
        if (!m_splitter || edgeMode()) { return; }
        const QJsonArray saved = m_store->snapshot().extensions.value("splitterSizes").toArray();
        QList<int> sizes; for (const auto& value : saved) { sizes.append(value.toInt()); }
        if (sizes.size() == m_splitter->count()) { QScopedValueRollback<bool> guard(m_reconciling, true); m_splitter->setSizes(sizes); }
        return;
    }
    if (!m_splitter) {
        return;
    }
    QString val = AppSettings::instance().value(QStringLiteral("MainSplitterSizes")).toString();
    if (val.isEmpty()) {
        return;
    }
    QStringList parts = val.split(QLatin1Char(','));
    QList<int> sizes;
    for (const QString& p : parts) {
        bool ok;
        int s = p.toInt(&ok);
        if (ok) {
            sizes << s;
        }
    }
    if (sizes.size() == m_splitter->count()) {
        m_splitter->setSizes(sizes);
    }
}

QList<ContainerWidget*> ContainerManager::allContainers() const
{
    return m_containers.values();
}

ContainerWidget* ContainerManager::container(const QString& id) const
{
    return m_containers.value(id, nullptr);
}

ContainerWidget* ContainerManager::panelContainer() const
{
    return m_containers.value(m_panelContainerId, nullptr);
}

int ContainerManager::containerCount() const
{
    return m_containers.size();
}

QString ContainerManager::entryTitle(const ContentEntry& entry) const
{
    if (!entry.name.isEmpty()) {
        return entry.name;
    }
    if (m_registry) {
        for (const auto& descriptor : m_registry->descriptors()) {
            if (descriptor.typeId == entry.typeId) {
                return descriptor.title;
            }
        }
    }
    return entry.id;
}

QVector<ContainerManager::HiddenItem> ContainerManager::hiddenItems() const
{
    QVector<HiddenItem> items;
    if (!m_store) {
        return items;
    }
    const WorkspaceDocument document = m_store->snapshot();
    for (const auto& d : document.containers) {
        const QString name = d.name.isEmpty() ? d.id : d.name;
        // Every flag that takes the container off the screen, as
        // effectiveVisible reads them (hidden on receive, or on transmit
        // while transmitting, and hidden by a macro included).
        if (hiddenByOwnFlags(d)) {
            items.append({d.id, {}, name});
        }
        for (const auto& entry : d.contents) {
            if (!entry.visible) {
                items.append({d.id, entry.id, QStringLiteral("%1 (%2)").arg(entryTitle(entry), name)});
            }
        }
    }
    return items;
}

bool ContainerManager::showHiddenContainer(const QString& id)
{
    if (!m_store) {
        return false;
    }
    WorkspaceDocument document = m_store->snapshot();
    bool found = false;
    for (auto& d : document.containers) {
        if (d.id == id) {
            d.visible = true;
            d.config["enabled"] = true;
            // Only a flag that hides it is written.
            if (d.config.value("hiddenByMacro").toBool(false)) {
                d.config["hiddenByMacro"] = false;
            }
            const char *shownNow = m_transmitting ? "showOnTx" : "showOnRx";
            if (!d.config.value(shownNow).toBool(true)) {
                d.config[shownNow] = true;
            }
            found = true;
        }
    }
    return found && commitWorkspace(document, document.revision).status == CommitStatus::Saved;
}

bool ContainerManager::showHiddenEntry(const QString& entryId)
{
    if (!m_arrange) {
        return false;
    }
    const ArrangeResult result = m_arrange->setEntryVisible(entryId, true);
    if (!result.ok) {
        qCWarning(lcContainer) << "showHiddenEntry:" << result.error;
    }
    return result.ok;
}

void ContainerManager::setContainerVisible(const QString& id, bool visible)
{
    const auto applyLive = [this, id, visible] {
        if (!m_containers.contains(id)) { return; }
        ContainerWidget* c = m_containers[id];
        if (c->isFloating()) {
            QWidget* shell = m_floatingForms.value(id, nullptr);
            if (!shell) { shell = c->window(); }
            if (shell && shell != c) {
                shell->setVisible(visible);
                if (visible) { shell->raise(); }
            }
        }
        c->setVisible(visible);
    };
    if (m_store && !m_reconciling) {
        WorkspaceDocument document = m_store->snapshot();
        for (auto& d : document.containers) { if (d.id == id) { d.visible = visible; } }
        commitWorkspace(document, document.revision);
        applyLive();
        QTimer::singleShot(0, this, [applyLive] { applyLive(); });
        updateWaveNodeSpectrumButtons();
        return;
    }
    if (!m_containers.contains(id)) {
        return;
    }
    applyLive();
    updateWaveNodeSpectrumButtons();
}

QString ContainerManager::waveNodeSpectrumContainerId() const
{
    if (m_store) {
        const WorkspaceDocument document = m_store->snapshot();
        for (const auto& c : document.containers) {
            if (c.config.value(QStringLiteral("helperContainer")).toString()
                == QLatin1String("helper.wavenode_spectrum")) {
                return c.id;
            }
        }
    }
    return m_waveNodeSpectrumId;
}

ContainerWidget* ContainerManager::waveNodeSpectrumWidget() const
{
    const QString panelName = QStringLiteral("WaveNodeOutputSpectrumPanel");
    for (ContainerWidget* c : m_containers) {
        if (c && c->findChild<QWidget*>(panelName)) { return c; }
    }
    // The restored helper can live under a floating shell that is not in the
    // map yet; find it by its content instead of by id or helper kind.
    for (QWidget* top : QApplication::topLevelWidgets()) {
        for (ContainerWidget* c : top->findChildren<ContainerWidget*>()) {
            if (c && c->findChild<QWidget*>(panelName)) { return c; }
        }
    }
    return nullptr;
}

void ContainerManager::updateWaveNodeSpectrumButtons()
{
    bool open = false;
    const QString id = waveNodeSpectrumContainerId();
    if (m_store) {
        WorkspaceDocument document = m_store->snapshot();
        bool renamed = false;
        for (auto& c : document.containers) {
            if (c.config.value(QStringLiteral("helperContainer")).toString()
                != QLatin1String("helper.wavenode_spectrum")) {
                continue;
            }
            if (c.name == QLatin1String("Amp-Out Spectrum")) {
                c.name = tr("Output Spectrum");
                renamed = true;
            }
            for (auto& entry : c.contents) {
                if (entry.typeId == QLatin1String("helper.wavenode_spectrum")
                    && entry.name == QLatin1String("Amp-Out Spectrum")) {
                    entry.name = tr("Output Spectrum");
                    renamed = true;
                }
            }
        }
        if (renamed) { commitWorkspace(document, document.revision); }
        if (!id.isEmpty()) {
            for (const auto& c : document.containers) {
                if (c.id == id) {
                    open = c.visible
                        && !c.config.value(QStringLiteral("hiddenByMacro")).toBool(false);
                    break;
                }
            }
        }
    }
    for (ContainerWidget* container : m_containers) {
        if (container && container->helperKind() == QLatin1String("helper.wavenode")) {
            container->setWaveNodeSpectrumOpen(open);
        }
    }
}

// ---------------------------------------------------------------------------
// forEachMeterItem ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â Task 3.2 unit-mode fan-out helper
//
// Walks every container, extracts its MeterWidget via innerMeterWidget(),
// and invokes fn on each MeterItem in that widget.  Used by MultimeterPage
// to broadcast setUnitMode / setShowDecimal to all live items without the
// items having to poll AppSettings on every paint redraw.
// ---------------------------------------------------------------------------
void ContainerManager::forEachMeterItem(std::function<void(MeterItem*)> fn)
{
    for (ContainerWidget* container : m_containers) {
        QList<MeterWidget*> meters;
        if (auto* direct = qobject_cast<MeterWidget*>(container->content())) { meters.append(direct); }
        meters += container->content()->findChildren<MeterWidget*>();
        for (MeterWidget* meter : meters) {
        if (!meter) {
            continue;
        }
        for (MeterItem* item : meter->items()) {
            fn(item);
        }
        }
    }
}

void ContainerManager::setContentFactory(ContainerContentFactory factory)
{
    m_contentFactory = std::move(factory);
}

void ContainerManager::setGeometryCaptureSuppressed(bool on)
{
    m_geometryCaptureSuppressed = on;
    m_geometryCommit.stop();
    if (!on) {
        m_pendingGeometry.clear();
    }
}

void ContainerManager::saveState()
{
    if (m_store) {
        if (m_reconciling || m_geometryCaptureSuppressed || !m_store->loadError().isEmpty()) { return; }
        // Publication projects the final captured geometry; rejection restores
        // committed placement rather than preserving the rejected live draft.
        m_geometryCommit.stop();
        const QSet<QString> moved = m_pendingGeometry;
        m_pendingGeometry.clear();
        WorkspaceDocument document = m_store->snapshot();
        for (auto& d : document.containers) {
            auto* c = container(d.id); if (!c) { continue; }
            // Geometry commits retain the committed content verbatim; live readings
            // and stack projection are presentation state, not document edits.
            d.name = c->notes(); d.dockMode = c->dockMode(); d.locked = c->isLocked(); d.lockItemPositions = c->lockItemPositions(); d.autoHeight = c->autoHeight(); d.fillHeight = c->fillHeight(); d.allowAmpView = c->allowAmpView(); d.anchor = c->axisLock();
            // The fold, not the live height. The geometry below stays the
            // expanded card. A strip, or any container that is not the QRZ
            // lookup, keeps the flag clear.
            d.qrzCollapsed = c->isMinimised() && c->qrzCollapseAvailable();
            // The remembered place, never the widget's rect: what is shown
            // may differ for a while (a small pane, a missing screen).
            d.geometry = m_rememberedGeometry.value(d.id, d.geometry);
            // A window's monitor goes with its place; nothing else has one.
            if (d.dockMode != DockMode::Floating) {
                d.screen.reset();
            } else if (m_rememberedScreen.contains(d.id)) {
                d.screen = m_rememberedScreen.value(d.id);
            }
            if (d.dockMode != DockMode::OverlayDocked) {
                d.geometryPane.reset();
            } else if (moved.contains(d.id)) {
                d.geometryPane = m_rememberedPane.contains(d.id)
                    ? std::optional<QSize>(m_rememberedPane.value(d.id)) : std::nullopt;
            }
            if (c->rxSource() != d.config.value("rxSource").toInt(1)) { d.config["rxSource"] = c->rxSource(); }
            d.config["enabled"] = c->isContainerEnabled();
            d.config["showOnRx"] = c->showOnRx(); d.config["showOnTx"] = c->showOnTx();
            d.config[QLatin1String(ContainerWidget::kBorderConfigKey)] = c->hasBorder();
            d.config.remove(QStringLiteral("border"));  // the old key, never drawn (kBorderConfigKey)
            d.config["pinOnTop"] = c->isPinOnTop();
            // WD5Y overlay: the width anchor, kept while it is set.
            if (c->isWidthAnchored()) {
                d.config[QStringLiteral("anchorWidthPx")] = c->anchorWidthPx();
            } else {
                d.config.remove(QStringLiteral("anchorWidthPx"));
            }
            if (c->borderColor().isValid()) {
                d.config["borderColor"] = c->borderColor().name(QColor::HexRgb);
            } else {
                d.config.remove(QStringLiteral("borderColor"));
            }
            if (d.dockMode == DockMode::OverlayDocked) {
                // Container zoom, saved only while it is not 1.
                if (std::abs(c->contentZoom() - 1.0) > 1e-3) {
                    d.config["zoom"] = std::round(c->contentZoom() * 1000.0) / 1000.0;
                } else {
                    d.config.remove(QStringLiteral("zoom"));
                }
            }
        }
        if (m_splitter && !edgeMode()) { QJsonArray sizes; for (int size : m_splitter->sizes()) { sizes.append(size); } document.extensions["splitterSizes"] = sizes; }
        // Group child widths: captured from the live split at save time
        // (close, lock, Apply), never from the automatic fit. layoutGroupHosts
        // restores them once per host, so this cannot feed back into the fit.
        {
            QJsonObject groupExtents;
            for (auto it = m_groupHosts.constBegin(); it != m_groupHosts.constEnd(); ++it) {
                GroupContainerHost* gh = it.value();
                if (gh == nullptr) { continue; }
                const QList<int> sizes = gh->extents();
                if (sizes.isEmpty()) { continue; }
                bool usable = true;
                for (int size : sizes) { if (size <= 0) { usable = false; break; } }
                if (!usable) { continue; }
                QJsonArray array;
                for (int size : sizes) { array.append(size); }
                groupExtents.insert(it.key(), array);
            }
            if (!groupExtents.isEmpty()) { document.extensions[QStringLiteral("groupExtents")] = groupExtents; }
        }
        // Workspace preview: strip thickness and extents, not the splitter.
        if (edgeMode()) { captureArrangement(document); }
        if (document == m_store->snapshot()) { return; }
        if (commitWorkspace(document, document.revision).status != CommitStatus::Saved) { reconcileWorkspace(m_store->snapshot()); }
        return;
    }
    // From Thetis MeterManager.cs:6391-6447
    // Upstream inline attribution preserved verbatim (MeterManager.cs:6433):
    //   //a.Add("meterIGSettings_" + ig.Value.ID, igs.ToString()); //[2.10.3.6]MW0LGE not used
    auto& s = AppSettings::instance();

    // Clear old data
    QString oldIdList = s.value(QStringLiteral("ContainerIdList")).toString();
    if (!oldIdList.isEmpty()) {
        for (const QString& oldId : oldIdList.split(QLatin1Char(','))) {
            s.remove(QStringLiteral("ContainerData_%1").arg(oldId));
            s.remove(QStringLiteral("ContainerItems_%1").arg(oldId));
            s.remove(QStringLiteral("MeterDisplay_%1_Geometry").arg(oldId));
        }
    }

    // Save current containers
    QStringList idList;
    for (auto it = m_containers.constBegin(); it != m_containers.constEnd(); ++it) {
        ContainerWidget* c = it.value();
        if (c->isOverlayDocked()) {
            c->storeLocation();
        }
        s.setValue(QStringLiteral("ContainerData_%1").arg(c->id()), c->serialize());
        // Persist the meter items hosted inside the container, if any.
        // Bare-MeterWidget and AppletPanelWidget content shapes both
        // resolve via innerMeterWidget(); placeholder content (the
        // QLabel installed by the constructor) returns nullptr and is
        // skipped. Stored in a parallel key ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â items payload contains
        // both '|' and '\n' separators that would corrupt the
        // field-tolerant container metadata format if appended.
        if (auto* meter = innerMeterWidget(c->content())) {
            s.setValue(QStringLiteral("ContainerItems_%1").arg(c->id()),
                       meter->serializeItems());
        }
        idList << c->id();
        if (m_floatingForms.contains(c->id())) {
            m_floatingForms[c->id()]->saveGeometry();
        }
    }

    s.setValue(QStringLiteral("ContainerIdList"), idList.join(QLatin1Char(',')));
    s.setValue(QStringLiteral("ContainerCount"), QString::number(m_containers.size()));
    saveSplitterState();

    qCDebug(lcContainer) << "Saved" << m_containers.size() << "container(s)";
}

void ContainerManager::restoreState()
{
    if (m_store) { reconcileWorkspace(m_store->snapshot()); restoreSplitterState(); return; }
    // From Thetis MeterManager.cs:6012-6105
    auto& s = AppSettings::instance();

    QString idList = s.value(QStringLiteral("ContainerIdList")).toString();
    if (idList.isEmpty()) {
        qCDebug(lcContainer) << "No saved containers found";
        return;
    }

    QStringList ids = idList.split(QLatin1Char(','), Qt::SkipEmptyParts);
    int restored = 0;

    for (const QString& id : ids) {
        QString data = s.value(QStringLiteral("ContainerData_%1").arg(id)).toString();
        if (data.isEmpty()) {
            continue;
        }

        auto* container = new ContainerWidget(nullptr);
        if (!container->deserialize(data)) {
            qCWarning(lcContainer) << "Failed to deserialize:" << id;
            delete container;
            continue;
        }

        // wireContainer BEFORE setContent so the contentChanged
        // listener catches the meterReadyForPolling emit on the
        // restore path. (Originally wireContainer ran after setContent
        // and listeners missed the announcement.)
        wireContainer(container);

        // Suppress interim meterReadyForPolling emissions. The
        // setContent below + setMeterFloating's extract/install cycle
        // would otherwise emit twice for a Floating container (once for
        // the placeholder meter, once for the fresh meter after
        // reparent); a single manual emit is sent at the end of this
        // iteration once the final content is in place.
        m_suppressMeterAnnouncements = true;

        // Materialize the inner content widget. MainWindow registers a
        // factory so the panel container gets an AppletPanelWidget;
        // when no factory is set (tests, headless tools) we default to
        // a bare MeterWidget which matches the user-created shape.
        QWidget* content = m_contentFactory
            ? m_contentFactory(container->id(), container->rxSource())
            : new MeterWidget();
        if (content) {
            container->setContent(content);
        }

        // Restore meter items into whichever MeterWidget the content
        // shape exposes (bare or wrapped). Empty payload ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ leave the
        // fresh meter empty so caller-side seeding can decide what to
        // do (Container #0's default presets, etc.).
        if (auto* meter = innerMeterWidget(content)) {
            const QString itemsPayload =
                s.value(QStringLiteral("ContainerItems_%1").arg(id)).toString();
            if (!itemsPayload.isEmpty()) {
                meter->deserializeItems(itemsPayload);
            }
        }

        auto* floatingForm = new FloatingContainer(container->rxSource());
        floatingForm->setScreenSource(m_screens);
        floatingForm->setId(container->id());

        m_containers.insert(container->id(), container);
        m_floatingForms.insert(container->id(), floatingForm);

        // Track the first restored container as the panel container, regardless
        // of its current dock mode. This ensures panelContainer() returns it so
        // MainWindow can populate its content (meters + applets).
        if (m_panelContainerId.isEmpty()) {
            m_panelContainerId = container->id();
        }

        switch (container->dockMode()) {
        case DockMode::PanelDocked:
            container->setParent(m_splitter);
            m_splitter->addWidget(container);
            m_panelContainerId = container->id();
            container->show();
            break;
        case DockMode::OverlayDocked:
            container->setParent(m_dockParent);
            container->restoreLocation();
            if (container->isContainerEnabled() && !container->isHiddenByMacro()) {
                container->show();
                container->raise();
            }
            break;
        case DockMode::Floating:
            container->resize(floatingForm->size());
            setMeterFloating(container, floatingForm);
            if (container->isContainerEnabled() && !container->isHiddenByMacro()) {
                floatingForm->show();
            }
            break;
        }

        // Interim emissions are done. Announce the final meter (if the
        // container has one) exactly once, then clear the guard so
        // post-restore user interactions announce normally.
        m_suppressMeterAnnouncements = false;
        if (auto* meter = innerMeterWidget(container->content())) {
            emit meterReadyForPolling(meter);
        }

        restored++;
        emit containerAdded(container->id());
    }

    restoreSplitterState();
    qCDebug(lcContainer) << "Restored" << restored << "container(s)";
}

} // namespace NereusSDR
