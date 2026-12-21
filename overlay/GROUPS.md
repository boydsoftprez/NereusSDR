# WD5Y Nereus overlay groups (2026.12.20)

Base anchor: upstream `9cf603d51`.
WD5Y source: WD5Y 2026.12.14 (`2d3556d01`) plus the 2026.12.17 upstream merges
(`main` `933f7c3ae`, `codex/bench-20261213-spots-roundtable` `be22dc056`), the
2026.12.17 version/documentation commit, the 2026-12-18 PA reading smoothing,
the 2026-12-19 text/text-box items, and `upstream/main` `49005f8ae`
(upstream 2026.12.2, 2026-12-19) merged with the 2026.12.19 version/docs
updates, then upgraded to WDSP 2.2.0 and re-versioned as 2026.12.20. Every changed file belongs to exactly one group; the series applies
in order.

| Group | Feature | Patch | Files | Original era / release |
|---|---|---|---:|---|
| 0001 | Version, packaging, scripts, licences, release docs | `0001-version-and-packaging.patch` | 67 | 2026-11-21 → 2026-12-19 |
| 0002 | Containers, edge strips, workspace, locks, minimums | `0002-containers-and-workspace.patch` | 55 | 2026-11-21 → 2026-12-19 |
| 0003 | WaveNode panel, faces, readouts, USB reader, Output Spectrum | `0003-wavenode.patch` | 19 | 2026-11-23 → 2026-12-19 |
| 0004 | HF-Auto panel, controls, MMIO bridge, follow | `0004-hf-auto.patch` | 12 | 2026-11-09/10 handoff → 2026-12-11 |
| 0005 | Helper runtime, start/exit scripts, station options | `0005-helpers-and-scripts.patch` | 8 | 2026-11-21 → 2026-12-11 |
| 0006 | RX/TX applets, stage badges, chain sections | `0006-rx-tx-applets.patch` | 15 | 2026-11-21 → 2026-12-11 |
| 0007 | Audio tools, EQ/CFC, Power Hold, guards, DSP | `0007-audio-and-dsp.patch` | 31 | 2026-11-21 → 2026-12-11 |
| 0008 | Main window, VFO flag, station/status chrome | `0008-chrome-and-status.patch` | 19 | 2026-11-21 → 2026-12-18 |
| 0009 | Models, radio, core (Anvelina, TX/RX, audio engine, PA smoothing) | `0009-models-and-core.patch` | 192 | 2026-11-21 → 2026-12-19 |
| 0010 | Meters, presets, legacy items, WaveNode items | `0010-meters-and-presets.patch` | 23 | 2026-11-21 → 2026-12-11 |
| 0011 | Setup pages and dialogs | `0011-setup-and-dialogs.patch` | 33 | 2026-11-21 → 2026-12-11 |
| 0012 | Tests (including PA reading smoothing) | `0012-tests.patch` | 230 | 2026-11-21 → 2026-12-19 |
| 0013 | Third-party WDSP/FFTW/helper payloads | `0013-third-party.patch` | 88 | 2026-11-21 → 2026-12-11 |
| 0014 | Architecture and handoff documentation | `0014-docs.patch` | 51 | 2026-11-09 → 2026-12-19 |
| 0015 | Remaining GUI files and root assets | `0015-misc-gui-and-root.patch` | 280 | 2026-11-21 → 2026-12-19 |

## Notes

- **Signal / Max Bin S-meter mode (post-2026.12.20 WD5Y overlay addition):**
  `SMeterWidget` adds the fifth RX mode **Signal / Max Bin** (right-click
  menu, legend, `SMeter_RxSelect` value 4). `SpectrumWidget::hybridDbmInPassband`
  computes total FFT channel power inside the active filter width, estimates
  the noise PSD from bins outside the passband with a window-mainlobe guard,
  subtracts it linearly with a 4-sigma significance gate, peak-detects the
  significant signal with fast attack and 10 dB/s release, keeps the exact
  Max Bin reading at idle, and never reads below the strongest bin; S9
  remains -73 dBm (S0 -127 dBm, 6 dB/S-unit) with the slice RX offset applied
  once (the main S-meter's earlier double offset is removed).
  `MeterPoller`, `SliceMeterPump`, `MainWindow` and `VfoWidget` route the
  local, adapted, remote and per-slice flag readings, with Max Bin as the
  flag pump's fallback when no hybrid source is attached; tests cover the
  menu, persistence, tags, face modes and the calibrated -73 dBm reference
  carrier, linearity, quiet-band floor and peak hold
  (`tests/tst_smeter_signal_maxbin.cpp`). Patch groups: `0001` (CHANGELOG/release
  notes), `0008` (MainWindow/VfoWidget), `0009` (SliceMeterPump),
  `0010` (MeterPoller), `0012` (tests), `0015` (SpectrumWidget, SMeterWidget,
  SMeterDialContent, MainWindow helpers). `0007` (`TxChannel` test helpers)
  and `0013` (`third_party/wdsp/src/nbp.c/.h` read-only `getMp_nbp`) carry
  the WDSP 2.2.0 test-build fix that keeps `-DNEREUS_BUILD_TESTS=ON`
  compiling after 2.2.0 moved the `_nbp`/`_bandpass` structs into `.c`
  files. `overlay/verify.ps1` guards the feature markers and patch contents.
- **PA Gain settings** (WD5Y): `src/gui/setup/PaSetupPages.cpp/.h` is in group
  `0011`; `CalibrationController.*` is in group `0009`; the RF Power/Tune Power
  LimitSlider rows are in groups `0006` and `0015`. The inventory lists the
  Auto-Calibrate Sequence, the per-band watt targets, the nine wattage point
  buttons, the RF/Tune Power trackbar drive and the on-air gating.

- **WaveNode SWR Protect test (WD5Y):** the test control is in the right-click
  menus and Container Settings, never on the face. Its interface/state lives in
  `WaveNodeSwrTest.h` and `WaveNodeApplet.cpp` (group `0003`), the settings and
  container menu wiring in `ContainerSettingsDialog.*` and
  `ContainerWidget.cpp` (group `0002`), and the local MMIO override support in
  `MmioEndpoint.*` and `ExternalVariableEngine.*` (group `0009`).

- **Anvelina Exciter TX protect (WD5Y):** the two WaveNode Container Settings
  checkboxes (protect toggle and TUNE bypass) live in
  `ContainerSettingsDialog.*` (group `0002`); the `Zjjg` SWR-trip interlock and
  TUNE bypass live in `RadioModel.*` and the separate `MoxController` exciter
  gate in `MoxController.*` (group `0009`). While SWR protection is engaged the
  Anvelina Pro 3 exciter has no PTT/MOX/RF; Anvelina TUNE bypasses the gate so
  the antenna tuner gets RF.

- **WaveNode per-item fit / Arrange (WD5Y):** `TextOverlayItem.*`
  (`setFitTextToItem`, `m_fitTextToItem`, `fitSwapFont`, the `paintSwap` fit
  branch) is in group `0010`; the WaveNode face enabling it on every
  `TEXTOVERLAY` item is in `WaveNodeApplet.cpp` (group `0003`). In Arrange mode
  a text item, button and background panel are moved and resized separately;
  the text is scaled to its own item box (single line, centred) so widening the
  pallet no longer grows it past its row. Every other container keeps Thetis's
  canvas-width scaling.

- **WaveNode add / delete items (WD5Y):** `WaveNodeItemsDialog.h/.cpp` and
  the `WaveNodeApplet.*` catalog / add / delete code are in group `0003`; the
  **Add or delete items…** container-menu action and its signal live in
  `ContainerWidget.*` and `ContainerManager.cpp` (group `0002`); the new
  source file is listed in `CMakeLists.txt` (group `0001`). The window lists
  the item catalog to add (text row, reading, round meter, button, spacer,
  background panel) next to the `Zjjg` MMIO values with live readings, and
  deletes items that are on the face. A deleted readout stays deleted on
  rebuild. The same file's rebuild also keeps a temperature readout or
  caption (`Temp 1/2`, `Overlay Temp 1/2`) at the rectangle (position and
  size) the operator placed it at in Arrange (`waveNodeTempPlaced`): its
  C/F twin is moved onto the same rectangle, so selecting Celsius or
  Fahrenheit shows the temperature in the same place and size; only an
  untouched pair mirrors the Celsius copy.

- **RX / TX audio stage guards (WD5Y):** `StageGuard.*` is in group `0009`
  (core); the TX guard poll and trim application are in `TxChannel.*` and
  `TxApplet.*` (group `0006`); the RX EQ and panel guard poll is in
  `RxApplet.*` (group `0006`) with `RxChannel.*`, `AudioEngine.*` and
  `RadioModel.*` (group `0009`); the Audio Chain Stage guards group is in
  `AudioChainDialog.*` (group `0007`). After the tabbed-applet merge
  `pollRxEqMeters` checks `m_rxEqBadgeRow->isHidden()` (not `isVisible()`),
  so RX guards keep trimming when the RX applet is hidden behind another tab
  or a hidden container. `tests/CMakeLists.txt` registers `tst_stage_guard`
  once (`CORE_ONLY`); the merge had left a duplicate registration.

- **Width anchor (WD5Y):** `ContainerWidget.*`, `ContainerManager.*`,
  `ContainerSettingsDialog.*` and `GroupContainerHost.cpp` are all in group
  `0002`. The container menu's **Anchor width (fixed)** (and the same
  checkbox in Container Settings) pins a Top/Bottom strip pallet's width, or
  a child of a horizontal group pallet (Main Panel 2), with min = max, so a
  divider drag or a window resize leaves that pallet fixed and the other
  pallets flex. The width is stored per container as config `anchorWidthPx`;
  0 (or absent) means flex. On a horizontal group the group menu (and each
  child's menu) also offers **Anchor widths of all pallets** (capture every
  child's current width) and **Release all pallet anchors**. The group
  splitter (`GroupContainerHost`) keeps anchored children at their width and
  shares the remaining width among the flexible ones, scrolling when even
  their 120 px floors do not fit.

- **Anvelina Pro 3 DX open collector outputs (DX OUT 7..10 / P8..P11):** the
  **Anvelina DX Outputs** group and its **Anvelina DX outputs operation**
  mode selector on Settings → Hardware Config → **OC Outputs** are
  `OcOutputsTab.*` / `OcOutputsHfTab.*` / `OcOutputsSwlTab.*` /
  `HardwarePage.*` (group `0011`). The state, names, mode and wire byte
  (`AnvelinaDxOutputs.*`, `OcMatrix.*` `dxMaskFor` + P8..P11, `RadioModel.*`,
  `RadioConnection.h`, `P2CodecOrionMkII.cpp` byte 1397,
  `P1CodecAnvelinaPro3.cpp` bank 17, `CodecContext.h` `kDxWireMask`) are
  group `0009`; the tests are group `0012`. They are shown only for
  `HPSDRModel::ANVELINAPRO3`: **Anvelina DX Outputs** mode uses the manual
  DX OUT 7..10 group, **Extended OC pins P8..P11** mode shows them in the
  HF/SWL RX/TX matrices, TX Pin Action mapping, External PA and Live OC pin
  state. Manual state is saved at `hardware/<mac>/oc/dx/out<7..10>/{enabled,label}`,
  mode at `hardware/<mac>/oc/dx/mode` (`dx`/`extended`), and the extended
  pins at the OC matrix keys (`pin8..pin11`). The capability and
  specification were designed and built by Yury (EU2AV) and Aivars
  (Anvelina Pro 3) — *Specification: Open_Collector_Anvelina_DX for Thetis*
  (2026-05-21).

- 0001 also carries the MSI documentation staging (`build-msi.ps1`), the
  release notes and the version bump to 2026.12.20 (WDSP 2.2.0 upgrade).
- **Upstream 2026.12.2 merge (2026-12-19):** `upstream/main` `49005f8ae`
  merged into the WD5Y tree: upstream RADE Auto/FreeDV RADE 2.5 codec2
  refresh, Roundtable chat read marks/Clear and live-talker inspector, dock
  **Fit to dock** / **Group applets into tabs**, Blank Canvas
  `placeNewCanvasPanel` / single-pass reconcile fixes, Andromeda/TCI spot
  fixes, website and docs are adopted. Conflicts were resolved keeping every
  WD5Y feature and marker: width anchor and fill-height, text/text-box
  editing, PA reading smoothing, Anvelina DX outputs and helper panels stay.
  The relocated `fitNewCanvasPanel` / `tidyCanvas` copies also carry
  upstream's new `placeNewCanvasPanel`, and container placement keeps WD5Y's
  strip-edge guard together with upstream's `!placedBelow` once-per-reconcile
  guard. No WD5Y feature was removed.
- **EQ / CFC waveform toggle persistence:** the **Show audio** checkbox is in
  `RxEqDialog.*`, `TxEqDialog.*`, `TxCfcDialog.*` and `ParametricEqWidget.*`
  (group `0007`). Its state is saved under `Audio/RxEq/ShowAudio`,
  `Audio/TxEq/ShowAudio` and `cfc/showAudio`, restored when each dialog is
  built, and drives the live waveform/spectrum timer. The waveform is read
  from the post-EQ RX siphon (`RXAGetaSipF` in `RxChannel.*`) and post-CFC TX
  siphon (`TXAGetaSipF` in `TxChannel.*`), both in group `0007`.
- **Text and text box items (WD5Y, 2026-12-19):**
  `WaveNodeItemsDialog.h/.cpp` and `WaveNodeApplet.h/.cpp` are group `0003`:
  the catalog adds **Text box** beside **Text**; **Edit text / box…** and
  double-click selected item open the text editor (text, font size, text
  colour, background box on/off and box colour) for `TEXTOVERLAY`, colour for
  `SOLID`, and label/size/colour for `TEXT`; `WaveNodeApplet::updateFaceEntry`
  and `editFaceEntryText` save the edit through the existing face record and
  overrides. In ordinary containers, `ContainerSettingsDialog.h/.cpp` and
  `ContainerContentHost.cpp` are group `0002`: the Add menu's Indicators
  branch offers **Text** and **Text box** (`addNewItem("TEXTOVERLAY", true,
  textBox)` styles a visible `Text` label with no box or a filled box), and
  the item right-click menu offers **Edit text / box…** to open its existing
  properties. Delete remains the existing Remove object action. No new
  settings keys or wire fields.
- **PA voltage/current reading smoothing (WD5Y, 2026-12-18):**
  `src/core/PaReadingSmoother.h` (new header), `src/models/RadioModel.h/.cpp`
  (`m_paVoltsSmoother`, `m_paCurrentSmoother`, `m_paVoltsSmoothed`,
  `paReadings`, `handlePaTelemetry`) are group `0009`; the paced 10 Hz
  SystemTile refresh in `src/gui/MainWindow.cpp` is group `0008`;
  `tests/tst_pa_reading_smoother.cpp` and `tests/CMakeLists.txt` are group
  `0012`. The 250 ms time-weighted EMA passes the first sample and sparse
  (>50 ms gap) frames straight through, resets on disconnect and calibration
  edits, and leaves no settings or radio wire changes. It is what keeps the
  status-bar PA volts/amps steady without biasing the true reading.
- 0003 and 0004 are the two native helper panels; they can be applied alone to
  add just those pallets.
- 0009 is large because `RadioModel`, `AudioEngine` and `TxChannel` carry many
  WD5Y behaviours; the inventory maps them item by item.
- No file is split across groups, so patches never conflict with each other.
