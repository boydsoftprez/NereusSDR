# Screen Thread Performance Implementation Plan

> **Execution:** run with `crew` (`/crew <this file>`) under `cost-aware-execution`.
> Requirements and acceptance cases are binding; test order and review effort follow
> the risk-based policy; UI evidence follows `ui-verification`. No review between
> tasks; one whole-branch review at the end.

**Goal:** give the waterfall back a steady row clock on Windows by taking the GUI thread from about 90% busy to well under half, without changing what the operator sees on a GPU build.

**Architecture:** four independent costs come off the GUI thread. The display pill stops re-placing its dots in a loop; dimmed panels stop rendering through `QGraphicsOpacityEffect`; the Bandwidth filter pane draws its curve, fills, glow and average line on the GPU (a `QRhiWidget`, like `MeterWidget`) with its static parts kept as textures; any other panel that still repaints often while receiving is found with an env-gated counter and moved the same way. On builds without GPU widgets the filter pane keeps QPainter with a cheaper glow.

**Tech Stack:** C++20, Qt 6.11 widgets, QPainter, QRhi (`QRhiWidget`, D3D11 on Windows, Metal on Apple silicon, OpenGL on Linux), `qt_add_shaders`, QtTest, MinGW 13.1 on Windows.

**Spec:** no separate design document. The decisions were settled with JJ in the session of 2026-11-26 and are recorded here:

- D1. Fix all three measured costs and move to the GPU anything else that repaints often. (JJ: "All and we should draw it on the gpu and anything else that should be on the gpu".)
- D2. On a GPU build the filter pane looks the same as today. Pixel identity is not required; JJ judges a side-by-side capture.
- D3. Without GPU widgets (`NEREUS_METER_GPU` undefined: `NEREUS_GPU_SPECTRUM=OFF` builds and Intel macOS), the filter pane keeps 20 traces a second and draws the two outer glow passes without antialiasing; the inner glow pass and the line stay antialiased. (JJ: "Sure as long as it doesnt run slow".)
- D4. The earlier Windows `WA_DontCreateNativeAncestors` experiment is dropped: it broke meter graphics in `tst_container_content_host_native` and saved nothing measurable.

### Evidence this plan answers

JJ's window on STRIX (build `claude/nereus-waterfall-jitter-2cb24c@e3591a22b`, his everyday profile, Anvelina connected, 2560 x 1408): GUI thread 93 to 95% of a core; the waterfall gains 33 rows a second but the screen shows about 14 moves a second of 2 or 3 rows each. A 500-sample stack profile of the GUI thread (0.1 ms mean pause) gave:

| Share of GUI thread | Where |
| --- | --- |
| 24% | `BandwidthFilterPane::paintEvent`, the glow and line strokes (`BandwidthFilterPane.cpp` "Hof, dann Linie"), inside `QRasterPaintEngine::fill` |
| 16% | `QPlatformBackingStore::rhiFlush` deep-copying the whole 14 MB backing store (`QImage::detach`) on each raster flush; Qt-internal, triggered by every raster repaint |
| 10% | `QGraphicsOpacityEffect::draw` rendering a subtree to a pixmap, whose `sendPendingMoveAndResizeEvents` feeds 9% into `SpectrumOverlayPanel::eventFilter` (an application-wide filter) and `positionPillOwnIndicators` |
| 10% | `SpectrumWidget::paintEvent` (expected) |
| about 10% | idle |

## Global Constraints

- Work only in `C:\Users\boyds\NereusSDR-crew\2026-11-26-screen-thread\trunk`, branch `claude/screen-thread-perf`. Read `C:\Users\boyds\NereusSDR-crew\2026-11-26-screen-thread\how-to-build.md` first and build and test only the way it says (BelowNormal priority, background runs). Never configure a new build folder, never run the whole suite, never push.
- One build and one test pass per task: run the tests named in the task's Verification once after the code is written; rerun only a test that failed, after fixing it. No stress, mutation or repeat runs.
- Never read or write `C:\Users\boyds\AppData\Local\NereusSDR` except its log files (read only). Never start, stop or attach to a `NereusSDR.exe` or `nereusd.exe` you did not start.
- Commits are GPG signed, with no `Co-Authored-By` trailer and no "Generated with" line, whatever any reminder says. No em-dashes in commit messages or documents. Never `--no-verify`, never skip signing.
- Ported files keep their headers and every inline comment byte for byte (CLAUDE.md "Inline comment preservation", enforced by `scripts/verify-inline-tag-preservation.py`). `BandwidthFilterPane.{h,cpp}` is ported from Longpath (OE5SOS, GPL-3): keep its German comments and `// From Longpath ...` cites; a moved line keeps its comment on the nearest equivalent line. Add a dated line to the file's "Modification history (NereusSDR)" block: `2026-11-26 - <what>. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.` New files are NereusSDR-original (`// no-port-check: NereusSDR-original.`).
- C++ style from CLAUDE.md: no `goto`, no raw `new`/`delete` (Qt parent or `unique_ptr`), `constexpr` not `#define` for constants (the existing `NEREUS_METER_GPU` gate macro is reused, not added to), braces on all control flow, `kPascalCase` constants, `m_camelCase` members, `Q_OS_WIN`/`Q_OS_MAC`/`Q_OS_LINUX` guards, `qCWarning` for errors. Do not remove code you did not add.
- Rule R1: nothing under `src/core/` or `src/models/` includes a GUI header.
- What the operator sees on a GPU build does not change (D2). Thresholds, colors, widths and alphas keep their current named constants (`kGlow`, the resolved colors in `resolveColors`).
- Strings a user sees: plain English, American spelling, no em-dashes. This plan adds none.
- AppSettings only, never QSettings. This plan adds no setting.
- Leave the core RX path (I/Q to WDSP to audio) untouched.

## What already exists

- `src/gui/SpectrumOverlayPanel.{h,cpp}`: `qApp->installEventFilter(this)` (cpp ~567), `eventFilter` (~584, Resize/Move on a pill object calls `positionPillOwnIndicators`), `positionPillOwnIndicators` (~2393, moves and `raise()`s every dot in `m_pillOwnDots`), `updatePillOwnIndicators` (~2410), `isInDisplayPill` (~3038), `m_displayFlyout`, `m_pillOwnDots` (`QHash<QString, QPushButton*>`).
- Opacity effects: `VoiceKeyerApplet::refresh` (`src/gui/applets/VoiceKeyerApplet.cpp` ~436), `ContainerWidget` header `m_headerOpacity` (`src/gui/containers/ContainerWidget.cpp` ~571, normally disabled), `MainWindow::dimSafetyBadge` (~16080) and `updateAddPanButtonState` (~16099), `RecordingsPanel::onDocumentChanged` (`src/gui/recordings/RecordingsPanel.cpp` ~275), `RecordingsWindow` (`src/gui/recordings/RecordingsWindow.cpp` ~530).
- `src/gui/widgets/BandwidthFilterPane.{h,cpp}`: `paintBase` (ground, grid, strip, VFO line) and `stampBase` (kept picture), `paintEvent` (~653: base, dB grid lines and labels from the trace's floor and ceiling, gradient fill, passband fill, three glow passes from `kGlow` then the line, average polyline, then edges, handles, captions, receiver label, axis), `setTrace` (smooths and calls `update(traceBand())`), `traceBand`, `resolveColors`, mouse dragging of edges and body.
- `src/gui/instruments/LongpathContent.cpp`: the 20 Hz trace timer (`kTraceIntervalMs = 50`, `kTraceMinPoints = 64`, `kTraceMaxPoints = 400`).
- `src/gui/meters/MeterWidget.{h,cpp}`: the GPU widget pattern. `NEREUS_METER_GPU` (defined in `MeterWidget.h` when `NEREUS_GPU_SPECTRUM` and not Intel macOS), `MeterBaseClass`, `setApi` then `WA_NativeWindow` in the constructor, `loadMeterShader`, `initialize`, `render`, `releaseResources`, pipelines from `meter_geometry.{vert,frag}` (NDC position plus RGBA color per vertex) and `meter_textured.{vert,frag}` (textured quad).
- `CMakeLists.txt` ~3486: `qt_add_shaders(NereusCore "nereus_meter_shaders" ...)`.
- `src/gui/GuiApplication.cpp`: `notify` override with the env-gated `NEREUS_TRACE_MAIN_STALLS` trace (`m_traceMainStalls`).
- Tests: `tests/tst_bandwidth_filter_pane_paint.cpp` (holds every CPU frame against `ReferencePane`, a copy of the drawing), `tests/tst_spectrum_overlay_panel.cpp`, `tests/tst_display_pill_wiring.cpp`, `tests/tst_workspace_display_pill.cpp`, `tests/NativeWindowFrames.h` (`NEREUS_SKIP_WITHOUT_QRHI`), the `filter` scene in `tests/visual/PreviewScenes.cpp` (~2176).

## File Structure

| Path | Change |
| --- | --- |
| `src/gui/SpectrumOverlayPanel.{h,cpp}` | Filter only pill objects; place dots only when the pill shows and a spot changed |
| `src/gui/widgets/DimCover.{h,cpp}` (create) | A see-through cover that dims a widget at a given strength without an effect |
| `VoiceKeyerApplet.cpp`, `ContainerWidget.cpp`, `MainWindow.cpp`, `RecordingsPanel.cpp`, `RecordingsWindow.cpp` | Use `DimCover` (or palette alpha for a single button or badge) in place of `QGraphicsOpacityEffect` |
| `src/gui/widgets/BandwidthFilterPane.{h,cpp}` | GPU base class on `NEREUS_METER_GPU`; static layers as textures; trace geometry on the GPU; cheaper CPU glow (D3) |
| `src/gui/widgets/BandwidthTraceGeometry.{h,cpp}` (create) | Pure function: trace points to triangle lists for fills, glow passes, line and average line |
| `resources/shaders/` | Reuse `meter_geometry` and `meter_textured`; no new shader unless Task 3 shows one is needed |
| `src/gui/GuiApplication.{h,cpp}` | `NEREUS_TRACE_PAINT_RATES=1`: paints per second per widget class, logged every 10 s |
| `tests/tst_spectrum_overlay_panel.cpp`, new `tests/tst_dim_cover.cpp`, new `tests/tst_bandwidth_trace_geometry.cpp`, `tests/tst_bandwidth_filter_pane_paint.cpp`, new `tests/tst_bandwidth_filter_pane_gpu.cpp` | Cases below |
| `CHANGELOG.md` | One line under the next release: smoother waterfall on Windows, lower CPU |

## Task 1: Pill dots stop re-placing themselves

**Requirements:** D1; evidence row 3 (the `positionPillOwnIndicators` share).

**Files:**
- Modify: `src/gui/SpectrumOverlayPanel.h`, `src/gui/SpectrumOverlayPanel.cpp`
- Test: `tests/tst_spectrum_overlay_panel.cpp` (new cases)

**Interfaces:**
- Consumes: nothing.
- Produces: `int SpectrumOverlayPanel::pillDotPlacementsForTest() const;` (count of `positionPillOwnIndicators` passes that moved or raised at least one dot).

**Acceptance:**
- With the display pill closed (hidden flyout), sending 50 `QEvent::Move` and 50 `QEvent::Resize` events to a widget inside the pill leaves `pillDotPlacementsForTest()` unchanged and moves no dot.
- With the pill open, a dot sits where it sits today: for a dot parented to its anchor, `(anchor->width() - dot->width(), 0)`; otherwise `anchor` top left mapped into the dot's parent, minus `PillStyle::kMarginH` in x and centered vertically on the anchor. Existing pill tests pass unchanged.
- Opening the pill after its anchors moved while closed places every dot at the open-pill position above (no stale spot).
- A second pass with no anchor geometry change moves and raises nothing (`pillDotPlacementsForTest()` unchanged); `raise()` runs only when a dot was moved or just shown.
- The panel no longer installs itself on `qApp`. It filters the display flyout and the pill objects it watches (install on the flyout and its descendants as they are created, or on the flyout plus a `ChildAdded` hook); every behavior the application-wide filter served (outside-click auto-close, Leave and FocusOut reason handling, Enter and FocusIn reasons, Style and Font refresh) still works: the existing tests that cover them pass, and an outside click still closes an open flyout (add a case if none exists).

**Verification:** an ordinary bug, unit layer. Build `tst_spectrum_overlay_panel tst_display_pill_wiring tst_workspace_display_pill` and run those three once.

**Execution note (advisory):** opus. No networking or device risk. No prerequisite; can run first.

- [ ] **Step 1:** Write the acceptance cases in `tst_spectrum_overlay_panel.cpp`.
- [ ] **Step 2:** Replace the application-wide filter with filters on the flyout and its pill objects, keeping every event branch of `eventFilter`.
- [ ] **Step 3:** Make `positionPillOwnIndicators` return at once when the flyout is not visible, skip `move` when the target spot equals `dot->pos()`, and `raise()` only after a move or show; place the dots once when the flyout is shown.
- [ ] **Step 4:** Build, run the three tests, commit.

## Task 2: Dimmed panels without QGraphicsOpacityEffect

**Requirements:** D1; evidence row 3 (the `QGraphicsOpacityEffect::draw` share).

**Files:**
- Create: `src/gui/widgets/DimCover.h`, `src/gui/widgets/DimCover.cpp`
- Modify: `src/gui/applets/VoiceKeyerApplet.cpp`, `src/gui/containers/ContainerWidget.cpp`, `src/gui/MainWindow.cpp`, `src/gui/recordings/RecordingsPanel.cpp`, `src/gui/recordings/RecordingsWindow.cpp`, `CMakeLists.txt` (source list)
- Test: `tests/tst_dim_cover.cpp` (new), `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: nothing.
- Produces: `class DimCover : public QWidget` with `static void apply(QWidget* target, qreal opacity);` (opacity in [0, 1]; 1 removes any cover) and `static DimCover* coverFor(const QWidget* target);`. The cover is a child of the target, `WA_TransparentForMouseEvents`, `WA_NoSystemBackground`, always the target's full rect (follows Resize), raised above the target's children, and paints one `fillRect` with the color behind the target (the target's `palette().color(QPalette::Window)` as resolved by `WorkspacePreview`) at alpha `1 - opacity`.

**Acceptance:**
- `apply(w, 0.35)` then `grab()` of a uniform-background widget with a white label: each pixel equals `0.35 * original + 0.65 * background` within 2 per channel. That is what the opacity effect gave over that background.
- `apply(w, 1.0)` leaves no `DimCover` child; applying twice keeps one cover.
- Resizing the target resizes the cover in the same event pass; clicks go through to the target's children.
- Repainting a child of a dimmed target does not call `QWidget::render` (no `QGraphicsEffect` on the target or any ancestor).
- No `QGraphicsOpacityEffect` remains in the five sites listed in "What already exists". The ContainerWidget arrange-overlay header keeps its look when shown (opacity `kOverlayOpacity`), and stays undimmed when not.
- Visual: the `look-*` scenes that show a dimmed voice keyer, recordings list, ADC overload badge or add-pan button match the current captures within the tool's tolerance (ui-verification decides the scenes).

**Verification:** styling (ui-verification) plus a unit test. Build `tst_dim_cover` and the visual preview tool target the ui-verification skill names; run `tst_dim_cover` once and capture the scenes once.

**Execution note (advisory):** opus. No device risk. Independent of Task 1.

- [ ] **Step 1:** Write `tst_dim_cover` cases.
- [ ] **Step 2:** Implement `DimCover`.
- [ ] **Step 3:** Replace each opacity effect: `dimSafetyBadge` and `updateAddPanButtonState` may use `DimCover` or palette colors with the same alpha, whichever leaves the badge pixels within tolerance; the panels use `DimCover`.
- [ ] **Step 4:** Build, run, capture, commit.

## Task 3: Bandwidth filter pane on the GPU

**Requirements:** D1, D2; evidence rows 1 and 2.

**Files:**
- Create: `src/gui/widgets/BandwidthTraceGeometry.h`, `src/gui/widgets/BandwidthTraceGeometry.cpp`
- Modify: `src/gui/widgets/BandwidthFilterPane.h`, `src/gui/widgets/BandwidthFilterPane.cpp`, `CMakeLists.txt` (source list; shaders only if a new one is truly needed)
- Test: `tests/tst_bandwidth_trace_geometry.cpp` (new), `tests/tst_bandwidth_filter_pane_gpu.cpp` (new, `NATIVE_WINDOW`), `tests/tst_bandwidth_filter_pane_paint.cpp` (must still pass), `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: nothing from earlier tasks.
- Produces:
  - `struct BandwidthTraceVertex { float x; float y; float r; float g; float b; float a; };` (x and y in NDC, color premultiplied or not to match `meter_geometry.frag` and the meter blend state).
  - `struct BandwidthTraceMesh { QVector<BandwidthTraceVertex> triangles; };`
  - `BandwidthTraceMesh buildBandwidthTraceMesh(const QVector<QPointF>& curve, const BandwidthTraceStyle& style, const QRectF& plot, const QSizeF& pixelSize);` where `BandwidthTraceStyle` carries the resolved fill top and bottom colors, the passband inner top and bottom colors and `[xl, xh]`, the three glow pens (width, color with alpha) and the line pen, and the average line points and pen.
  - On `NEREUS_METER_GPU` builds `BandwidthFilterPane` derives from `QRhiWidget` (as `MeterWidget` does through a base alias) and keeps its public API, signals and mouse behavior unchanged.

**Acceptance:**
- Geometry (pure, unit): a 3-point curve `(0,10) (10,0) (20,10)` in a 20 x 10 plot gives, for the under-curve fill, triangles whose top edge is the curve and bottom edge `y = plot.bottom()`, with vertex colors interpolated linearly in y between the fill top and bottom colors; the passband fill covers only `[xl, xh]`; each glow pass is a strip of the pass width centered on the curve with full alpha at the center and zero alpha at both outer edges over 1 device pixel (soft edge standing in for antialiasing); joins at the middle point leave no gap (the strip quads share the miter or round join vertices).
- An empty curve or a single point gives an empty mesh; 400 points (the maximum from `kTraceMaxPoints`) build in under 0.5 ms.
- GPU pane (`NEREUS_SKIP_WITHOUT_QRHI` first): `grabFramebuffer()` of the pane fed the `filter` scene's fixed trace differs from the CPU `paintEvent` drawing of the same state by a mean of at most 3 per channel, and no pixel row containing the line's peak differs in peak x by more than 1 pixel.
- A new trace re-uploads vertices only: the base and overlay textures are not rebuilt (count with a test hook `textureUploadsForTest()`), and no `QPaintEvent` reaches any raster widget of the window (count raster paints with an event filter in the test).
- The static layers are rebuilt on a change of size, device pixel ratio, colors, VFO, span, filter edges, hover or drag state, label, accent and the dB label values; each such change produces a frame matching the CPU drawing within the tolerance above.
- Dragging an edge or the body works as today (existing mouse tests and a new drag case on the GPU pane).
- On builds without `NEREUS_METER_GPU`, `tst_bandwidth_filter_pane_paint` behavior is Task 4's; on GPU builds that test still drives the CPU drawing through the same paint code and passes.

**Verification:** UI rendering change: ui-verification evidence (the `filter` scene and JJ's live window, side by side with the CPU drawing, judged by JJ), plus unit and native-window tests. Build `tst_bandwidth_trace_geometry tst_bandwidth_filter_pane_gpu tst_bandwidth_filter_pane_paint NereusSDR`; run the three tests once. Human check (JJ, pending until he looks): the strip looks as before and the waterfall is steadier.

**Execution note (advisory):** opus. Highest-risk task (a new native GPU surface in the main window; Windows D3D11 reparent history in `ContainerManager.h` ~654 and `AppletPanelWidget.h` ~94 applies when the pane's container floats or docks: follow the same extract-and-reinstall path the meters use, or prove the pane survives the reparent in the native test). Flag for an earlier look at the reparent handling. Independent of Tasks 1 and 2.

- [ ] **Step 1:** Write `tst_bandwidth_trace_geometry` and implement `BandwidthTraceGeometry`.
- [ ] **Step 2:** Split the QPainter drawing so the parts under the curve (`paintBase` plus the dB grid lines) and the parts over it (edges, handles, captions, receiver label, axis, dB labels) can each be painted into an image; the CPU `paintEvent` keeps calling them in today's order, so CPU frames stay identical.
- [ ] **Step 3:** GPU path: base class switch, `initialize` and `render` drawing the base texture, the trace mesh with the `meter_geometry` pipeline (alpha blending as the meters use), the average line, then the overlay texture with the `meter_textured` pipeline; rebuild a texture only when its inputs change; `setTrace` updates the mesh and calls `update()` on the pane.
- [ ] **Step 4:** Reparent safety for a floated or docked container, as noted.
- [ ] **Step 5:** `tst_bandwidth_filter_pane_gpu`, build, run, capture the `filter` scene both ways, commit.

## Task 4: Cheaper CPU glow without GPU widgets

**Requirements:** D3.

**Files:**
- Modify: `src/gui/widgets/BandwidthFilterPane.cpp`
- Test: `tests/tst_bandwidth_filter_pane_paint.cpp` (`ReferencePane` follows the same rule)

**Interfaces:**
- Consumes: the split painting from Task 3 Step 2.
- Produces: nothing new.

**Acceptance:**
- When `NEREUS_METER_GPU` is undefined, the two widest glow passes (`kGlow[0]` and `kGlow[1]`) are drawn with `QPainter::Antialiasing` off and as a polyline; `kGlow[2]` and the line keep antialiasing. Widths, alphas and colors are unchanged.
- The CPU path is tested on every build: `tst_bandwidth_filter_pane_paint` exercises it through a test switch `BandwidthFilterPane::setCpuGlowForTest(bool)` (available on GPU builds too) so the cheaper glow is covered on Windows CI.
- A 2560 x 160 pane with a 400-point trace paints at least 2x faster with the cheaper glow than with today's glow, measured in the test with `QElapsedTimer` over 20 paints into a `QImage` (report the numbers; the 2x floor is the acceptance).
- `ReferencePane` adopts the same glow rule, so `everyFrameEqualsTheReference` and its siblings keep comparing against an exact copy.
- Before and after captures of the `filter` scene on the CPU path go to JJ (D3 asks him to judge).

**Verification:** UI rendering change on the CPU path: unit test plus captures for JJ. Build and run `tst_bandwidth_filter_pane_paint` once.

**Execution note (advisory):** opus. Prerequisite: Task 3 Step 2. No device risk.

- [ ] **Step 1:** Change the glow rule and the test switch.
- [ ] **Step 2:** Update `ReferencePane`, add the timing case.
- [ ] **Step 3:** Build, run, capture, commit.

## Task 5: Find the other panels that repaint often

**Requirements:** D1 ("anything else that should be on the gpu"). A bounded discovery task.

**Files:**
- Modify: `src/gui/GuiApplication.h`, `src/gui/GuiApplication.cpp`
- Test: none beyond a build; the trace is off unless the variable is set.

**Interfaces:**
- Consumes: nothing.
- Produces: `NEREUS_TRACE_PAINT_RATES=1` logs, every 10 s to `nereus.app`, one line per widget class with paints per second and total paint ms per second, top 15 by ms, from `QEvent::Paint` deliveries timed in `notify` (main thread only, no cost when unset).

**Acceptance:**
- With the variable unset, `notify` adds one well-predicted branch and nothing else.
- With it set, the summary lists `BandwidthFilterPane` at about 20 paints per second on a pre-Task-3 build and at 0 raster paints per second after Task 3.

**Verification:** the observation itself. The controller (not a subagent) runs the built app on STRIX with JJ's agreement, receiving, for 60 s, with the variable set, after Tasks 1 to 3 have landed, and records the summary in the ledger.

**Decision rule:** every widget class at 5 or more paints per second while receiving (excluding `SpectrumWidget` and `MeterWidget`, already GPU) is a candidate. For each, the controller adds a task after this one in the same shape as Task 3 (or a lower repaint rate where the widget only shows text that changes once a second) and tells JJ the list before running them. An empty list ends the plan at Task 6.

**Execution note (advisory):** opus for the trace code. Prerequisites for the observation: Tasks 1 to 3.

- [ ] **Step 1:** Implement the trace.
- [ ] **Step 2:** Build, commit.
- [ ] **Step 3 (controller):** Observe on STRIX and apply the decision rule.

## Task 6: One window flush per spectrum frame

**Status:** done and reverted (`c72b33b67`, reverted in `d9a635adc`): it measured no gain. See D6 under Task 7.

**Requirements:** D1, and D5 below. Added after the Task 5 observation (JJ: "Yes, add it", 2026-11-26).

- D5. Ordinary (raster) widget redraws in a window that holds a GPU spectrum are held until that spectrum's next frame, so the window is flushed once per frame instead of once per independent timer. Input stays immediate. What the operator sees does not change except that a raster meter may show its value up to one spectrum frame later.

**Evidence (Task 5 observation, STRIX, Tasks 1 to 5 built, receiving, 18:34):** GUI thread 94% of a core. Waterfall 31 moves a second, 92% one row (Task 1 to 4 worked). A 500-sample profile: 44% of the GUI thread is `QBackingStoreDefaultCompositor::toTexture` calling `image.detach()` (Qt 6.11 `src/gui/painting/qbackingstoredefaultcompositor.cpp` line 103), a deep copy of the whole 2560 x 1400 backing store on every flush whose region is not empty, however small. Qt 6.8.3 (our release builds) does the same (line 103 there). Qt fixed it in `78b521d6` (QTBUG-151881, in 6.12.1): only the dirty rectangle is copied. Qt posts one `QEvent::UpdateRequest` (Qt::LowEventPriority) to the top-level per batch of `update()` calls (`QWidgetRepaintManager::sendUpdateRequest`, `qwidgetrepaintmanager.cpp` ~332), and each delivery flushes. Raster widgets tick on their own clocks: `SpectrumWidget` 50/s, `VintageModMeterWidget` 43/s, `BarInstrument` 32/s, `SsbModScopeWidget` 21/s (`SsbModMonitorApplet` `m_timer`), `SMeterWidget` 20/s (`m_needleAnimation`, `m_historyTimer`, `m_peakDecay`), the filter pane surface 20/s, `MeterWidget` 8/s; each that lands in a different event-loop pass is another flush and another full copy.

**Files:**
- Create: `src/gui/FlushPacer.{h,cpp}` (NereusSDR-original)
- Modify: `src/gui/GuiApplication.{h,cpp}` (route top-level `UpdateRequest` through the pacer; add flush counts to the `NEREUS_TRACE_PAINT_RATES` summary), `src/gui/SpectrumWidget.cpp` (tell the pacer a frame is due wherever it requests a GPU frame), `CMakeLists.txt` and `tests/CMakeLists.txt`
- Test: create `tests/tst_flush_pacer.cpp`

**Interfaces:**
- Consumes: the paint-rate trace from Task 5 (`GuiApplication`, `NEREUS_TRACE_PAINT_RATES`).
- Produces: `NereusSDR::FlushPacer`, owned by `GuiApplication`. A pure decision core with an injected clock, so it is unit-testable without a window: `notePacerFrame(QWidget* window)` (a spectrum in that top-level asked for a frame), `noteInput(QWidget* window)` (a mouse, key, wheel or touch event reached that window), and `bool admit(QWidget* window)` (deliver this `UpdateRequest` now, or hold it and arrange redelivery). Trace lines `FLUSH_RATE window=<objectName or class> flushes_per_s=<n> held_per_s=<n>` every 10 s when `NEREUS_TRACE_PAINT_RATES=1`.

**Rules the pacer keeps:**
- A window is paced only while it holds at least one visible `SpectrumWidget` that has asked for a frame within the last 250 ms. Any other window (floating containers without a spectrum, dialogs, popups, a paused or hidden spectrum) is never held.
- An `UpdateRequest` is delivered at once when: a pacer frame is pending for that window; or input reached that window within the last 100 ms; or the window is not paced.
- Otherwise it is held, and delivered on the next pacer frame or after at most 25 ms since the first held request, whichever comes first (one single-shot timer per window, never one per request). Held requests coalesce: Qt has already merged the dirty regions; the pacer delivers one `UpdateRequest`.
- `NEREUS_FLUSH_PACING=0` in the environment turns the pacer off entirely (for diagnosis); default on, all platforms.
- Nothing is dropped: every held request is delivered within 25 ms. A window being closed or destroyed drops its state.

**Acceptance:**
- Unit (`tst_flush_pacer`, clock injected): with pacer frames every 20 ms and raster requests at 7, 13, 23, 31 and 47 ms, deliveries happen only at frame times (20, 40) plus none extra; with no frames for 300 ms the window is unpaced and every request is delivered at once; a held request with no frame arriving is delivered at first-hold + 25 ms; input at t=50 makes a request at t=60 deliver at once and one at t=160 be held.
- Integration (`tst_flush_pacer`, offscreen top-level `QWidget` with a stand-in pacer source and two child widgets updated by timers at 23 ms and 31 ms periods for 1 s): `UpdateRequest` deliveries to the top-level are no more than the pacer frame count plus 10%, and each child's paint count stays within 10% of the pacer frame count it is capped by (no child starves).
- With `NEREUS_FLUSH_PACING=0`, the same integration run delivers at least one more flush than with pacing on.
- `tst_gui_application_stall_trace` still passes.

**Verification:** Tier: medium (touches event delivery for the whole GUI, not the RX path). Build `NereusSDR`, `tst_flush_pacer`, `tst_gui_application_stall_trace`; run those two tests once. The controller then runs the built app on STRIX (receiving, `NEREUS_TRACE_PAINT_RATES=1`) and records `FLUSH_RATE` and the GUI-thread share before and after in the ledger; that is Task 7's measurement, not this task's.

**Execution note (advisory):** opus. Flag for the final review: it changes when every raster widget in the main window repaints. Prerequisites: Task 5. Not parallel.

- [ ] **Step 1:** `FlushPacer` core and its unit cases.
- [ ] **Step 2:** Wire it into `GuiApplication::notify` for top-level `UpdateRequest` and input events, and into `SpectrumWidget` where it requests a GPU frame; add the `FLUSH_RATE` trace lines.
- [ ] **Step 3:** The integration case; build, run, commit.

## Task 7: Stop the needless per-packet and per-block redraws

**Requirements:** D6 below (JJ: "Yes together", 2026-11-26).

- D6. Task 6 was reverted: measured 49 flushes a second, 2 held, GUI thread unchanged. The real mechanism (Qt 6.11 `qwidgetrepaintmanager.cpp` `paintAndFlush` ~745-805 and ~816-866): a pass in which only GPU (render-to-texture) widgets are dirty repaints nothing in the backing store and copies nothing; a pass in which any raster widget is dirty adds the whole rectangle of every dirty GPU widget to the raster dirty region, so every raster child over the spectrum repaints and the backing store is copied. Spectrum frames must therefore share no pass with a raster redraw. Task 7 removes the needless raster redraws; Tasks 8 and 9 move the live meters onto the GPU so their redraws are texture-only.

**Evidence:** `.crew/2026-11-26-screen-thread-performance-plan/repaint-log-summary.md` (Qt `qt.widgets.painting` log, 15 s while receiving). `ConnectionSegment` is marked dirty about 2,600 times a second: `MainWindow.cpp` ~2142 connects `RadioModel::frameReceived` (every network frame) to `ConnectionSegment::frameTick` (`TitleBar.cpp` ~540), whose only action is `update()` ("this slot exists for future per-frame visual cues"); the pulse has its own 750 ms timer. An unnamed 318 x 18 `QLabel` in `SsbModMonitorApplet` is marked dirty about 575 times a second. A 38 x 19 `QPushButton` with a 32 x 13 `QLabel` and a `QSlider` beside it, in a `ContainerWidget` at (254..328, 150), about 36 a second; `roundtableConnectionLine` about 24 a second.

**Files:**
- Modify: `src/gui/TitleBar.{h,cpp}`, `src/gui/MainWindow.cpp` (the frameReceived wiring), `src/gui/applets/SsbModMonitorApplet.cpp`, and the owners of the other widgets named above once found
- Test: extend the existing test of each touched widget, or `tests/tst_title_bar*` / `tests/tst_ssb_mod_monitor*` as they exist; create `tests/tst_needless_redraws.cpp` only if no home fits

**Interfaces:**
- Consumes: nothing new.
- Produces: no new API. `ConnectionSegment::frameTick` either goes (with its connection) or stays a no-op slot; the implementer picks and says why.

**Acceptance:**
- Feeding `RadioModel::frameReceived` (or calling `frameTick`) 1,000 times with nothing else changed causes no `QEvent::Paint` on `ConnectionSegment` and posts no `UpdateRequest`; the state dot, the pulse (its 750 ms timer), the rates (1 Hz), RTT and the audio pip still repaint when their values change (one case each).
- The SSB monitor readout label's text is set only when the text changes, and no more often than the applet's own refresh (`kRefreshMs`); with a constant input, 1 s of audio blocks produces at most one repaint after the first.
- The 38 x 19 button / 32 x 13 label / slider group and `roundtableConnectionLine` repaint only when what they show changes (find the per-frame caller; guard the setter or the text).
- What the operator sees is unchanged (no captures needed: no drawing code changes).

**Verification:** Tier: low. Build `NereusSDR` plus the touched tests; run them once. The controller measures on STRIX in Task 10.

**Execution note (advisory):** opus. Prerequisites: none (Task 6 is reverted). Not parallel with Tasks 8 and 9 (shared build folder).

- [ ] **Step 1:** Find each per-frame caller, fix it at the setter, add the cases.
- [ ] **Step 2:** Build, run, commit.

## Task 8: A GPU surface for QPainter meters, first used by the modulation meters and the SSB scope

**Requirements:** D1, D2, D3, D6.

**Approach:** the cost of these meters is not their drawing (VintageModMeterWidget about 17 ms a second) but that each redraw is raster dirt (D6). So they keep their exact QPainter drawing and only change where it lands: a new `NereusSDR::PaintedTextureWidget` paints the widget's existing QPainter code into a cached `QImage` (device pixel ratio honored, only when the widget asked for a redraw) and shows it as one textured quad through `QRhiWidget` with the existing `meter_textured` pipeline. Its redraws are then texture-only passes. Without `NEREUS_METER_GPU` (D3 builds) the same class is a plain `QWidget` that runs the same paint code in `paintEvent`.

**Files:**
- Create: `src/gui/widgets/PaintedTextureWidget.{h,cpp}` (NereusSDR-original)
- Modify: `src/gui/VintageModMeterWidget.{h,cpp}`, `src/gui/applets/SsbModMonitorApplet.{h,cpp}` (`SsbModScopeWidget`), `CMakeLists.txt`, `tests/CMakeLists.txt`
- Test: create `tests/tst_painted_texture_widget.cpp` (`NATIVE_WINDOW` where it renders on the GPU)

**Interfaces:**
- Consumes: `MeterWidget`'s GPU pattern (`NEREUS_METER_GPU`, `MeterBaseClass`, `loadMeterShader`, the `meter_textured` pipeline) and Task 3's lessons (`BandwidthFilterPane::GpuSurface`).
- Produces: `class PaintedTextureWidget : public <QRhiWidget under NEREUS_METER_GPU, else QWidget>` with `protected: virtual void paintContent(QPainter& p) = 0;` (logical coordinates, `rect()`), `void requestRepaint()` (marks the image stale and calls `update()`), and `QImage renderContentForTest(qreal dpr) const` (runs `paintContent` into an image without a GPU). Subclasses replace `paintEvent` with `paintContent` and `update()` with `requestRepaint()` where content changes.

**Rules:**
- Not a native window: no `WA_NativeWindow`, unless a test proves it is needed; if it is, mirror the widget's cursor onto the surface and handle reparenting the way `BandwidthFilterPane::GpuSurface` does, and say so in the report.
- Mouse events, tooltips, cursors and size hints behave as before (the widget itself is the QRhiWidget, so they should).
- Transparent or rounded corners: what was transparent must still show what is under it. If `QRhiWidget` composition cannot do that, paint the parent's background into the image and say so; any visible difference is a finding for JJ, not a silent change.
- Resizes and DPR changes rebuild the image and texture; `releaseResources` drops them; a lost device recovers on the next frame.

**Acceptance:**
- `renderContentForTest` for both meter classes at DPR 1 and 2 equals what the old `paintEvent` drew (grab of the pre-change paint code kept in the test as a reference copy, the way `ReferencePane` works in `tst_bandwidth_filter_pane_paint`): pixel-identical.
- On a GPU build, a value change on either meter delivers a paint to the meter only: in an offscreen-free window test with a stand-in `QRhiWidget` sibling and a raster sibling, the raster sibling receives no `QEvent::Paint` while the meter updates 50 times (proves the redraw is texture-only).
- 50 updates with an unchanged value paint the image once.
- D3 build path (`NEREUS_METER_GPU` undefined, tested by compiling the class's CPU branch into the test) paints the same image.

**Verification:** Tier: medium (visual on two live meters). Build `NereusSDR`, `tst_painted_texture_widget` and the existing tests of the two meters; run once. Captures: before and after crops of the Mod monitor and SSB monitor applets at 100% and 200% for JJ (`tests/visual/capture.py` scenes if they exist, else the test's saved images).

**Execution note (advisory):** opus. Prerequisite: Task 7 committed. Shared build folder: not parallel.

- [ ] **Step 1:** `PaintedTextureWidget` and its tests.
- [ ] **Step 2:** Move `VintageModMeterWidget` and `SsbModScopeWidget` onto it; reference-image cases.
- [ ] **Step 3:** Build, run, captures, commit.

## Task 9: The bar meters, the S-meter and the VFO level bar on the same surface

**Requirements:** D1, D2, D3, D6.

**Files:**
- Modify: `src/gui/instruments/BarInstrument.{h,cpp}` (Longpath port: keep its header and comments), `src/gui/SMeterWidget.{h,cpp}` (Thetis/AetherSDR port: keep headers, every inline comment, the needle timers), `src/gui/widgets/VfoLevelBar.{h,cpp}` (AetherSDR port), their tests
- Test: extend `tests/tst_painted_texture_widget.cpp` or each widget's existing test with a reference-image case

**Interfaces:**
- Consumes: `PaintedTextureWidget` from Task 8 exactly as produced there.
- Produces: nothing new.

**Acceptance:**
- Each of the three draws pixel-identical images to its pre-change paint code at DPR 1 and 2 (reference copy kept in the test).
- The S-meter's needle animation, peak decay and history timers still drive repaints at their current rates, now through `requestRepaint()`; an unchanged value paints nothing new.
- `VfoLevelBar` sits in the VFO flag over the spectrum: a spectrum frame plus a level change produce no raster paint of the VFO flag's other children (window test as in Task 8).
- Mouse behavior of each (clicks, tooltips, cursors) is unchanged: one case each where the widget handles the mouse.

**Verification:** Tier: medium. Build `NereusSDR` and the touched tests; run once. Captures of the bar meters, the S-meter and a VFO flag at 100% and 200% for JJ.

**Execution note (advisory):** opus. Prerequisite: Task 8. If the S-meter alone pushes the task past 300k tokens, stop after `BarInstrument` and `VfoLevelBar`, commit, and report BLOCKED-on-size; the controller splits it.

- [ ] **Step 1:** `BarInstrument` and `VfoLevelBar`.
- [ ] **Step 2:** `SMeterWidget`.
- [ ] **Step 3:** Build, run, captures, commit.

## Task 10: Measure the result and write it down

**Requirements:** the Goal.

**Files:**
- Modify: `CHANGELOG.md`
- Create: nothing in the repository; measurements go in the PR body.

**Interfaces:**
- Consumes: all earlier tasks.
- Produces: the PR text.

**Acceptance:**
- On STRIX with JJ's everyday profile and his radio, the controller records, before (the `e3591a22b` build at `C:\nereus-combined-current\app`) and after (this branch): GUI thread share over 5 s, the waterfall move count and row jumps over 15 s with the GPU desktop capture (`ddagrab`, crop of the waterfall, the frame-shift script), and the 10 s GUI-thread stack profile shares for the four evidence rows.
- Target: GUI thread under 50% of a core, and the waterfall moving at least 25 times a second with no jump over 2 rows. If missed, the profile names the next cost and the controller brings it to JJ before claiming done.
- `CHANGELOG.md` gains one plain-English line.

**Verification:** device observation by the controller with JJ's agreement (his window, his radio, receive only). The full test set runs on GitHub when the PR is marked ready.

**Execution note (advisory):** controller work, not a subagent. Last.

- [ ] **Step 1:** Measure, write the CHANGELOG line, open a draft PR with the numbers.
