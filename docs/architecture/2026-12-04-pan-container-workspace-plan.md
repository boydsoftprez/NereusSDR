# Panadapter as Container Content — Plan

**Goal:** a panadapter (spectrum + waterfall) becomes something the operator
places in a container, like any applet, instead of a fixed column in the main
window. The end state is a workspace option for a single window with nothing
fixed in it: the operator puts pans, applets and meters where they want, or no
pan at all.

**Status:** phases 1-4 on `feature/pan-container-workspace`, uncommitted. Every
phase stays behind `WorkspacePreview::enabled()` until JJ signs it off.

## Where things stand today

| Piece | Today |
| --- | --- |
| Pans | `PanadapterStack` sits in `m_panColumn` inside the fixed spectrum pane (`MainWindow.cpp`, "replace the single SpectrumWidget with a PanadapterStack"). Its only way out is `floatPanadapter`, into a `PanFloatingWindow`. |
| Containers | `WorkspaceDocument` of `ContainerDocument`s: edge-docked, placed free, or floating; free canvas; profiles. A "Main Panel" container already exists (`mainContainerId`). |
| Live widgets in containers | Singleton applets are borrowed (`attachSingleton` / `parkSingleton` / `returnBorrowedView`); per-instance content comes from `registerWidgetFactory` (Longpath instruments, RX/TX sections). |
| Coupling | `MainWindow.cpp` names `m_panStack` ~245 times and calls `activeSpectrumWidget()` 57 times, assuming at least one pan. Slices bind to pans (`windowPanFor`, `setPanKey`, `populateEmptyPans`). |

### The hard constraint: the spectrum is a native GPU surface

`SpectrumWidget` is a `QRhiWidget` (Metal / D3D / Vulkan). On macOS it is an
isolated native leaf; on Intel macOS it lives in its own frameless window. A
change of top-level window needs, in order: hide, `prepareForTopLevelChange()`,
`resetGpuResources()` **before** the reparent, never through
`setParent(nullptr)`, then a deferred re-realize (`refreshAfterTopLevelChange`)
on **only** the pan that moved. Getting any of that wrong froze pans on the
bench in 2026-08 (see the comments in `PanadapterStack.cpp`).

Qt's own `WindowAboutToChangeInternal` propagation does not reach a native
leaf, so a container that is popped out with a pan inside it would move the
Metal layer without the teardown. The design below never lets that happen.

## Design

### Lending, not owning

`PanadapterStack` stays the single owner of every `PanadapterApplet`
(`m_pans`). Everything that walks `allApplets()`, `panadapter(id)` and
`spectrum(id)` keeps working, which is what keeps the 245 call sites out of
phase 1.

A pan can be in one of three places: docked in the stack's splitters, floating
in a `PanFloatingWindow`, or **lent** to a host widget. New stack API:

- `bool lendPanadapter(panId, QWidget* host)` — docks it first if floating,
  does the GPU teardown when the host's top-level differs, reparents straight
  into the host's layout, rebuilds the splitters without it.
- `void reclaimPanadapter(panId, QWidget* host)` — the reverse; a no-op unless
  `host` is the current borrower.
- `bool isLent(panId)`, and `lentAvailabilityChanged()` so waiting hosts retry.
- `applyLayout` places only pans that are not lent; a row left empty is dropped.
  `floatPanadapter` refuses a lent pan.

### The container item: `applet:panadapter`

A per-instance (non-singleton) content type registered with
`registerWidgetFactory`, group Panels, one property: which pan (`pan-0` ..
`pan-N`). The factory returns a `PanadapterSlot`:

- Live mode: on first show it borrows its pan; on destruction it gives it back.
  While its pan is missing or already lent elsewhere it shows a placeholder
  ("Panadapter 2 is not open").
- **Before any ancestor is reparented** (event filter on each ancestor for
  `QEvent::ParentAboutToChange`), it gives the pan back to the stack and
  borrows again on the next show. A container popping out, docking, or being
  rebuilt by a reconcile therefore always goes through the stack's tested
  teardown, never through a bare reparent.
- Preview / validation mode: a static tile, no GPU surface.

### Persistence

The slot's config holds `panId`. The workspace document is the record; no new
`AppSettings` keys. On restore, a slot whose pan does not exist yet waits for
`lentAvailabilityChanged()` (pans are created when the radio connects).

## Phases

1. **Pan as container content** (this branch). Stack lending API, `PanadapterSlot`,
   registration under the workspace preview, tests for lend / reclaim / layout
   skipping / float refusal / slot lifetime.
2. **Main pan area optional** (on this branch). Simpler than first planned:
   free ("Place Free") containers already sit over `m_panColumn`
   (`ContainerManager`'s dock parent), so the column is the canvas. No new
   container kind is needed -- the pan stack only has to be able to go.
   - `WorkspaceArrangement::panAreaHidden`, saved per workspace profile
     (written only while true), toggled by Containers > Show Main Pan Area.
   - `ContainerManager::panAreaShownChanged` follows every reconcile that
     changes it, so a profile switch shows or hides the area as saved.
   - Off hides `m_panStack`; the column (and the band stack column beside
     it) stays. Pans left in the hidden stack are shown nowhere, so phase 3
     rests them; a pan in a container or floating stays live.
3. **Zero pans** (on this branch). Pans never go away -- the stack owns them
   -- so "no pan" means no pan *shown*, and slices keep working untouched.
   - `PanadapterStack::isPanShown` / `panShownChanged`: a pan is shown while
     its applet is visible anywhere (docked, floating, in a container).
     Shown is published at once; hidden only after `kHiddenGraceMs` (1.5 s),
     so a float, dock or container move never counts. Nothing is judged
     before the console first appears. A minimized window still counts as
     shown (JJ, 2026-12-04: keep it so; counting it would gap the waterfall).
   - **Remote window** (`RemoteMediaController`): a hidden pan leaves the
     wanted displays, so its subscription is released and the Core's
     `releaseSourceIfUnused` stops the engine if no other pan, window or mini
     display uses that stream. The waterfall is kept (`keepHistory`); shown
     again, the pan subscribes afresh.
   - **Local window** (`MainWindow::dispatchFftFrameToPans`): a hidden pan
     gets no frames, so its reduction thread rests. The per-stream engine
     keeps running because auto-AGC, noise floor, Max Bin, the RX leveler and
     the mini filter displays read it directly.
   - Shutdown: `beginShutdown()` before MainWindow deletes its containers; a
     pan handed back after that is retired in place instead of moved into the
     closing console.
4. **Blank workspace profile** (on this branch). Containers > Manage
   Workspace Profiles > New > **Blank Canvas**: `WorkspaceProfiles::createBlank`,
   which is Empty (no container shown; the Main Panel stays in the document,
   hidden, because it owns the singleton applets) with `panAreaHidden` set.
   The summary reads "No containers · No main pan area". Switching back to
   another profile brings its pan area back as that profile saved it. The
   band stack column beside the pan area is not part of this switch.
   - Canvas colour: `WorkspaceArrangement::canvasColor` ("#rrggbb", written
     only while set), Containers > Canvas Background Colour… / Default
     Canvas Background. It fills `m_panColumn` (palette + autoFillBackground),
     so it shows wherever the pans are not; it follows profile switches.

## Decisions (settled with JJ, 2026-12-04)

"Lent" means a pan shown in a container instead of the main pan area; the
stack still owns it.

- **D1. Removed, no tile.** A lent pan's place in the main pan area goes away
  and the remaining pans share the space. No "pan is in container X" tile.
- **D2. One place at a time.** A pan is never in a container and floating at
  once. Lending docks a floating pan first; a lent pan cannot float on its own
  (the operator can pop out the whole container instead).
- **D3. No title strip in a container.** A lent pan shows no floating title
  strip or Dock button; the container's own header is the chrome, and removing
  the item sends the pan home. A "send back" menu entry can come later if
  missed.
- **D4. Zero pans (phase 3).** Slices keep working normally with no pan shown
  (audio, VFO, meters, everything but the spectrum). A pan shown nowhere stops
  computing its spectrum and restarts when it is shown again. This touches the
  RX display path; the phase 3 PR says so.

## Free containers: sizing and zoom (JJ, 2026-12-05)

- **Free sizing.** Every Place Free container resizes freely: no minimum
  width from its content (the 2026-10-08 "never narrower than the content"
  rule stays for docked and floating containers) and no height floor; Auto
  height gives way to the first height drag. Content that does not fit
  scrolls. `ContainerWidget::setFreeSizing`, `ContainerContentHost::setFreeSizing`.
- **Blank Canvas docks nothing.** With the main pan area off no edge or strip
  takes a drop and the menu has no Move to Edge (`EdgeDockArea::setEdgeTargetable`).
  New Container makes a free container in the middle of the canvas; any
  container made free with no place inside the pane is centred
  (`ContainerManager::placeNewlyFree`).
- **Container zoom** (decision: scale-aware applets, corner grip sets it).
  In Arrange, dragging a free container's corner grip zooms it: the
  container keeps its proportions and its applets grow or shrink with it
  (0.5x to 3x). The right and bottom edges resize without zooming. Saved per
  container as config "zoom"; a docked or floating container shows 1x and
  keeps the value. `WidgetZoom::apply` multiplies each widget's style-sheet
  px values, explicit fonts, fixed and minimum sizes and layout spacing
  from its unzoomed values, re-applies when an applet restyles itself or
  adds a widget, and puts everything back at 1x (a borrowed applet is
  reset as it returns home). Not zoomed yet: meter runs (the host sizes
  them), free-canvas containers, and text an applet paints itself with
  QPainter at fixed sizes -- per-applet follow-ups.

## Test plan (phase 1)

`tst_panadapter_stack_lending` (new): lend moves the applet under the host and
out of the splitters; reclaim brings it back; lending a floating pan docks it
first; a lent pan cannot float; `applyLayout` skips lent pans and drops an
empty row; destroying the host reclaims; removing the pan clears the loan.
The same file covers `PanadapterSlot`: slot borrows on show, returns on destroy, returns
before an ancestor reparent and borrows again after, shows the placeholder
while the pan is missing, fills a vertical-stack container's height. It runs on the offscreen platform; GPU behaviour on
the bench (macOS Apple silicon, Intel macOS, Windows) is a manual check
before the PR leaves draft.
