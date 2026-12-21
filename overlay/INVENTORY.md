# WD5Y Nereus overlay inventory — day one to 2026.12.20

This is the human-readable inventory of every WD5Y addition carried by the
2026.12.20 WD5Y Nereus overlay (the 2026.12.19 tree upgraded to Dr. Warren
Pratt's official WDSP 2.2.0, release 2026-12-15, with every WD5Y/Nereus WDSP
hook re-ported). It carries every item from the 2026.12.13 overlay plus the
2026.12.14, 2026.12.17, 2026.12.19 and 2026.12.20 additions listed below.

## Eras and dates

| Era | Dates | What it covers |
|---|---|---|
| Thetis additions | 2023-01-14 → 2026-11-22 | Meter faces, cross-needle and round dials, stage badges, VFO ideas, EQ/CFC displays, container/panel model, helper handoffs |
| HF-Auto / WaveNode handoff | 2026-11-09/10 | HF-Auto MMIO frontend, controller supervision, WaveNode USB reader and MMIO variable set |
| Nereus working trees | 2026-10-08 → 2026-11-19 | Early Nereus experiments, preserved trees and snapshots |
| Nereus releases | 2026-11-21 → 2026-12-20 | 12.3, 12.4, 12.5, 12.6, 12.7, 12.8, 12.11, 12.13, 12.14, 12.17, 12.19 and 12.20-wd5y |

The commits remain the authoritative record; `WD5Y-README.md` has the long-form
history. This inventory is the feature map used by the overlay.

## Release timeline

- **Post-2026.12.20 WD5Y overlay addition - Signal / Max Bin S-meter mode.**
  Fifth S-meter RX mode selected by right-click on the S-meter (and in the
  VFO-flag S-meter menu). A WD5Y-original hybrid: quiet-band reading follows
  the exact Max Bin floor (traditional low S reading; e.g. 80 m noise near
  -115 dBm does not jump to the wideband Signal meter's -81 to -83 dBm);
  when a signal is present in the active filter width the reading is the true
  in-filter channel power (total FFT power in the passband minus noise PSD
  estimated from bins outside the passband with a window-mainlobe guard,
  linear with a 4-sigma significance gate), peak-detected with fast attack
  and 10 dB/s release so it reaches true peaks rather than following an
  average, and never below the strongest bin. SSB/wideband signals filling
  the filter stay linear and aligned (no in-passband q25 self-compression).
  Calibration is S9 = -73 dBm, S0 = -127 dBm, 6 dB per S-unit (same RX offset
  as the other signal readings, applied once in the main S-meter).
  Persisted as `SMeter_RxSelect = 4`; existing modes and values 0-3 are
  unchanged. Verified against a true calibrated -73 dBm reference carrier by
  `tests/tst_smeter_signal_maxbin.cpp`. Files:
  `src/gui/SpectrumWidget.cpp/.h`, `src/gui/SMeterWidget.cpp/.h`,
  `src/gui/meters/MeterPoller.cpp/.h`, `src/core/meters/SliceMeterPump.cpp/.h`,
  `src/gui/MainWindow.cpp`, `src/gui/widgets/VfoWidget.cpp`,
  `src/gui/instruments/SMeterDialContent.cpp/.h`,
  `tests/tst_smeter_signal_maxbin.cpp`, tests, `CHANGELOG.md`,
  `WD5Y-README.md`; overlay groups `0001`, `0007`, `0008`, `0009`, `0010`,
  `0012`, `0013`, `0015` (`0007`/`0013`: WDSP 2.2.0 test-build getter fix).
- **2026.12.20-wd5y** – upgrades the WDSP library to official WDSP 2.2.0
  (release 2026-12-15, version 220) while retaining the full WD5Y overlay and
  every Nereus/WD5Y WDSP extension. WDSP 2.2.0 adds Adaptive/Automatic Nulling
  for Diversity Reception (`anull.c/.h`, multiple modes), PureSignal
  optimization for hardware glitches and operating-condition changes, about
  3x faster PureSignal calibration, Broadcast FM 384 kHz operation, increased
  Half-band Resampler functionality, extensive parameter checking and return
  information, same-source Windows/Linux/macOS portability, and Reference
  Manual Appendices E/F/G. Version, MSI (1.12.20.0), docs and packaging move
  to `2026.12.20-wd5y`.
- **2026.12.19-wd5y** — release on the 2026.12.17 base (`upstream/main`
  `933f7c3ae` and `codex/bench-20261213-spots-roundtable` `be22dc056` merged
  into the 2026.12.14 WD5Y tree), updated with `upstream/main` `49005f8ae`
  (upstream 2026.12.2, 2026-12-19: RADE Auto and FreeDV RADE 2.5 codec2
  refresh, Roundtable chat read marks/Clear and live talkers, dock Fit to
  dock/tabbed applets, Blank Canvas panel placement and reconcile fixes,
  Andromeda/TCI spot fixes, website/docs). Adds native PA drain voltage and
  current display smoothing (`PaReadingSmoother`) and 10 Hz status-bar PA
  tile pacing (see the PA display smoothing table below), plus text and
  text-box add / edit / delete in the WaveNode items window and Container
  Settings (see the text item table below). Keeps every 2026.12.17 addition.
- **2026.12.17-wd5y** — merges `upstream/main` `933f7c3ae` and
  `codex/bench-20261213-spots-roundtable` `be22dc056` into the 2026.12.14
  WD5Y tree. Keeps every WD5Y addition (per-item text fit, width anchor,
  WaveNode items dialog, temperature twin placement, RX guard hidden polling,
  EQ/CFC waveform toggle persistence and post-EQ/post-CFC taps).
- **2026.12.14-wd5y** — upstream `codex/bench-20261213-spots-roundtable`
  `e58b5d6f8`; WaveNode independent item sizing, width anchor for strip
  pallets and horizontal groups, WaveNode add/delete items dialog, Celsius/
  Fahrenheit temperature twin placement and size, RX guard polling fix.
- **2026.12.11-wd5y** — merged upstream `9cf603d51`; keeps every 12.8 change;
  final native WaveNode/HF-Auto panels, helper runtime, Output Spectrum,
  AmpView, stage badges, VFO work, CPU/GPU usage, and the 12.11 MSI/docs.
- **2026.12.8-wd5y** — upstream `0ce18110d`; QRZ collapsed-card persistence,
  custom-bar scale-label size (1.12.8.1).
- **2026.12.7-wd5y** — upstream `00f118e2c`; PstRotator UDP aiming, editable
  serial path, main-panel pallets, Minimum Set/Reset, AmpView persistence,
  compact PureSignal, Output Spectrum toggle, locked dividers, VFO lock.
- **2026.12.6-wd5y** — upstream `0184c3fa6`; horizontal/vertical panel fill,
  orientation-aware container minimums, AmpView attachment, compact PureSignal,
  session VFO lock and memory recall.
- **2026.12.4** — waterfall colour-map row cache (display CPU cost).
- **2026.12.3** — upstream 2026.12.0 merge; WDSP 2.11, TX/RX EQ and CFC
  display, WaveNode helper safety, Output Spectrum, Anvelina PureSignal/Rx
  Bypass, Audio Chain, stage guards, Power hold, Thetis container model.
- **2026.12.5** — release note present in the tree (`RELEASE-2026.12.5.md`).

## Complete feature inventory

### VFO and slice flag

| Item | Where | Notes |
|---|---|---|
| Per-digit frequency toggle | `src/gui/widgets/VfoWidget.cpp/.h` (`FrequencyDigitsLabel`, `followWheelDigit`) | Click/wheel a digit to change its place value; the flag follows the resulting frequency |
| VFO mute fix and audio icon | `VfoWidget.cpp/.h` (`muteChanged`, `pc-on` / `pc-muted`), `MainWindow.cpp` | Flag mute reaches the slice; the audio-tab icon follows mute; listened flag uses the device mute |
| Flag audio seed | `MainWindow.cpp` (`setMuted`, `setAudioPan`, `setSsqlEnabled`, `setBinauralEnabled`, `setLocked`) | A slice that starts muted shows muted, so the first click unmutes |
| VFO lock banner | `MainWindow.cpp`, `VfoWidget.*` | Session-only lock, red banner, memory recall releases it |
| Hover / wheel behaviour | `VfoWidget.cpp` | Pointer follow and wheel-digit handling |

### CPU, GPU and system

| Item | Where | Notes |
|---|---|---|
| CPU usage tile | `src/gui/widgets/SystemTile.*`, `MainWindow::readProcessCpuPercent/readSystemCpuPercent` | Process or system CPU, smoothed |
| GPU usage | `src/gui/widgets/SystemTile.*` (`setGpuPercent`, `gpuRowText`), `MainWindow::readGpuPercent` | Windows GPU Engine counters, busiest engine for this process, hidden without data |
| Process CPU/GPU window | `src/gui/SystemUsageDialog.*` | Per-process list; Setup > General > Options button |
| Intel P-cores only | `src/core/platform/HybridCpu.*`, `GeneralOptionsPage.*` | Keeps Nereus and audio threads on P-cores |
| CPU row cycler | `MainWindow`, `SystemTile` | CPU/Core row source and warning colour |

### Anvelina Pro 3 DX open collector outputs (DX OUT 7–10)

| Item | Where | Notes |
|---|---|---|
| Anvelina DX Outputs group | `src/gui/setup/hardware/OcOutputsTab.cpp/.h` (`buildDxModeRow`, `buildDxGroup`, `applyDxVisibility`, `applyDxRunning`), `HardwarePage.cpp` (`setDxOutputsAvailable`) | Settings → Hardware Config → **OC Outputs**: **Anvelina DX outputs operation** buttons choose **Anvelina DX Outputs** (manual **DX OUT 7..10** checkboxes, name fields, **All on** / **All off**) or **Extended OC pins P8–P11** (rearranges the tab: P8–P11 columns/rows in HF/SWL matrices, TX Pin Action mapping, External PA, Live OC state). Shown only when the radio model is `HPSDRModel::ANVELINAPRO3`; manual group disabled with a note while stopped; remote gate (`radioHardwareVersion` 14). Mode key `hardware/<mac>/oc/dx/mode` (`dx`/`extended`). Group `0011` |
| DX output model / persistence | `src/core/AnvelinaDxOutputs.cpp/.h`, `src/models/RadioModel.cpp` (`ocDx` reload), `src/core/RadioConnection.h` (`setOcExtrasByte`, `setOcExtrasExtended`), `src/core/session/StationServer.cpp` | Per-radio state at `hardware/<mac>/oc/dx/out<7..10>/{enabled,label}` and `.../oc/dx/mode`; `wireByte()` masked with `kDxWireMask` (`0x1E`, bits 1..4) |
| Extended P8–P11 matrix pins | `src/core/OcMatrix.cpp/.h` (`kDxFirstPin`, `dxMaskFor`), `src/gui/setup/hardware/OcOutputsHfTab.cpp/.h` (`setAnvelinaDxPinsVisible`, `setCurrentOcExtras`), `OcOutputsSwlTab.cpp/.h`, `src/core/P2RadioConnection.cpp` (`composedOcExtrasByte`), `src/core/P1RadioConnection.cpp`, `src/models/RadioModel.cpp` (`bandOutputsExtras`) | Pins 7..10 = P8..P11 = DX OUT 7..10 run through the same per-band RX/TX matrix, TX pin actions and xPA flags as P1..P7; stored at `hardware/<mac>/oc/{rx,tx}/<band>/pin8..pin11`, `/actions/pin8..pin11/action`, `/extPa/{tx,rx}Pin8..pin11`; only on the Anvelina Pro 3 profile in extended mode. Groups `0009`/`0011` |
| Protocol 2 wire byte | `src/core/codec/P2CodecOrionMkII.cpp` (`buf[1397]`), `src/core/P2RadioConnection.cpp`, `src/core/codec/CodecContext.h` (`ocExtrasByte`, `kDxWireMask`) | Port 1027 high-priority C&C byte 1397: bit 1 = USEROUT7 … bit 4 = USEROUT10; bits 7:5 sent as 0; only for `ANVELINAPRO3`. Group `0009` |
| Protocol 1 wire byte | `src/core/codec/P1CodecAnvelinaPro3.cpp` (bank 17 C1) | Bank 17 carries the same mask on Anvelina Pro 3 (follows the P2 spec by analogy). Group `0009` |
| Tests | `tests/tst_anvelina_dx_outputs.cpp`, `tests/tst_oc_outputs_dx_group.cpp`, `tests/tst_p2_band_outputs_push.cpp`, `tests/tst_p1_codec_anvelina_pro3.cpp`, `tests/tst_remote_hl2_io.cpp` | Model, UI gating, wire byte, remote Core reload. Group `0012` |

**Credit:** the Anvelina Pro 3 extended open collector capability and the
*Specification: Open_Collector_Anvelina_DX for Thetis* (2026-05-21) were
designed and built by **Yury (EU2AV)** and **Aivars (Anvelina Pro 3)**.

### Audio, EQ/CFC and TX behaviour

| Item | Where | Notes |
|---|---|---|
| RX EQ / STG buttons | `src/gui/applets/RxApplet.*`, `AudioToolsDialog.*` | Open the RX equalizer and audio-chain inspector for the applet's slice |
| TX stage badges | `TxApplet.*`, `TxChainSection.*` | LEV/EQ/CFC/COMP/ALC live pills and STG button |
| TX audio check | `TxApplet.*`, `RadioModel.*`, `TxKeyingSection.*` | TX/N button, banner, RX mute and restore |
| Power Hold | `src/core/PowerServo.*`, `RadioModel.*`, `TxApplet.*`, `AudioToolsDialog.*` | Slow post-chain trim holding RF Power; radio/WaveNode sensor choice |
| Audio guards | `AudioToolsDialog.*`, `AudioTools.*` | Temporary trims, reset, per-stage guard readings |
| EQ waveform overlay | `TxEqDialog.*`, `ParametricEqWidget.*` | Live time-domain display, floor, hold, saved display settings |
| Waveform toggle persistence | `RxEqDialog.*`, `TxEqDialog.*`, `TxCfcDialog.*` | **Show audio** checkbox restored from `Audio/RxEq/ShowAudio`, `Audio/TxEq/ShowAudio`, `cfc/showAudio` and saved on every toggle; waveform tap reads the post-EQ/post-CFC siphon |
| CFC waveform and follow | `TxCfcDialog.*` | Time-domain strip, spectrum, follow edges, `cfc/*` settings |
| Limit slider | `src/gui/widgets/LimitSlider.*`, `TxPowerSection.*` | Right-drag RF/tune power limit |
| Pulsed tune (P-TU) | `TxKeyingSection.*`, `TxApplet.*`, `RadioModel.*` | Protection-aware pulsed tune |
| 2-Tone / IMD3 | `TxApplet.*`, `PureSignalApplet.*` | IMD3 button and measurement overlay |
| Anvelina PureSignal / Rx Bypass | `RadioModel.*`, `src/core/AnvelinaDxOutputs.*` | BYPS feedback and Rx bypass on TX auto |

### PA Gain settings, Auto-Calibrate and power controls

| Item | Where | Notes |
|---|---|---|
| PA Gain by band tab | `src/gui/setup/PaSetupPages.cpp/.h` (`PaGainByBandPage`) | Profile New/Copy/Delete/Reset, per-band PA gain dB table, Max W ceiling, Use Max watt targets; patch group `0011` |
| Auto-Calibrate Sequence | `PaSetupPages.cpp` (`m_autoCalPanel`, `onAutoCalibrateToggled`, `startAutoCal`, `onAutoCalMeasureReady`, `onAutoCalWatchdog`, `applyAutoCalSuggestion`, `stopAutoCal`) | Dummy-load confirm, band, power source (`Anvelina FWD (radio)` or `WaveNode PWR1..4` over `Zjjg` `fwdpwr/refpwr`), key limit, tolerance, target watts, PA Gain dB, mode, key-time countdown, Measure/TUNE/Apply/Clear/PA Bnd Ln; watchdog unkeys at 100 W / target+10 W / key-limit timeout; patch group `0011` |
| PA Band Linearization popup | `PaSetupPages.cpp` (`openLinearizationPopup`, `selectLinearPoint`, `refreshLinearPointButtons`, `applyAutoCalGain`) | Base Gain (Max W) plus nine trim-point buttons showing percent and wattage (`% (% W)` — the wattage pointers), per-point dB trim spins, TUNE/Measure/Apply/Clear; patch group `0011` |
| RF Power and Tune Power during calibration | `PaSetupPages.cpp` (`selectLinearPoint`) → `TransmitModel::setPower`, `setTunePowerForBand`, `setTuneDrivePowerSource`, `setPowerLimit(100)`, `setTunePowerLimit(100)`, `refreshDrivePower` | Selecting a wattage point sets the RF Power or Tune Power trackbar/PTB to the point percentage, then restores the drive after measuring |
| Per-band watt targets | `PaSetupPages.cpp` (`refreshAdjustTargets`) | Nine trim points as a percentage of Max W (or Use Max ceiling); Auto-Cal target capped at 100 W; patch group `0011` |
| On-air gating | `PaSetupPages.cpp` (`applyOnAirState`, `refreshOnAirBand`, `applyCeilingEditOnAir`, `applyPaGates`) | PA profiles/bands follow the transmitting band and lock while keyed; watt-meter points kept available |
| Calibration controller | `src/core/CalibrationController.cpp/.h` | Loaded guard and WD5Y calibration state; patch group `0009` |
| RF Power / Tune Power rows | `src/gui/applets/TxPowerSection.cpp/.h`, `TxApplet.cpp/.h`, `src/gui/widgets/LimitSlider.cpp/.h` | WD5Y LimitSlider right-drag power limit on RF Power and Tune Power, power hold target in the row's units; patch groups `0006` and `0015` |
| Watt Meter tab | `PaSetupPages.cpp` (`PaWattMeterPage`) | Show PA values, reset peak/min, PA readout table and calibrated watt points; patch group `0011` |

### Text and text box items (2026-12-19)

| Item | Where | Notes |
|---|---|---|
| WaveNode text / text box catalog | `src/gui/applets/WaveNodeItemsDialog.cpp/.h` (`Kind::TextRow`, `Kind::TextBox`, `setTextOverlayBox`, `textOverlayHasBox`) | **Text** creates a plain `TEXTOVERLAY` label (background box off); **Text box** creates one with a filled background box. Both can bind `%Zjjg.<value>%` from the data-value list. Group `0003`. |
| WaveNode text / box editor | `src/gui/applets/WaveNodeItemsDialog.cpp` (`m_editButton` / `waveNodeItemsEdit`, `onEdit`, double-click current item), `src/gui/applets/WaveNodeApplet.cpp/.h` (`editFaceEntryText`, `editTextEntry`, `updateFaceEntry`, `waveNodeTextEdit`, `waveNodeTextBoxCheck`, `waveNodeTextColour`, `waveNodeTextBoxColour`) | Edit text (both lines), font size, text colour, **Show background box** and box colour for `TEXTOVERLAY`; edit label/font size/text colour for `TEXT` readouts; edit colour for `SOLID` background panels. Applied through the existing face record/overrides; Arrange right-click also has **Edit text / box…**. Group `0003`. |
| Container text / text box add | `src/gui/containers/ContainerSettingsDialog.cpp/.h` (`onAddItem` Indicators menu **Text** / **Text box**, `addNewItem(typeTag, styleOverlay, textBox)`) | Creates a visible `TEXTOVERLAY` label with the background box hidden or shown; a new item starts as **Text** and is editable in the properties panel. Existing **Text Readout** (`TEXT`) and **Text Overlay** remain. Group `0002`. |
| Container quick edit / delete | `src/gui/containers/ContainerContentHost.cpp` (`addEntryActions` **Edit text / box…**) and Container Settings **Remove object** | Right-click a text, text box or background panel item to open Container Settings on that entry; Remove object/Delete deletes it. Group `0002`. |

### PA voltage/current display smoothing (2026-12-18)

| Item | Where | Notes |
|---|---|---|
| Native PA reading smoother | `src/core/PaReadingSmoother.h`, `src/models/RadioModel.h/.cpp` (`m_paVoltsSmoother`, `m_paCurrentSmoother`, `m_paVoltsSmoothed`, `paReadings`, `handlePaTelemetry`) | 250 ms time-weighted exponential filter for native PA drain volts and current; first sample and >50 ms gaps (RX status rate, key/unkey) snap to the true reading; steady input has no offset; resets on disconnect and `CalibrationController::changed`. Group `0009` |
| Paced status-bar PA tile | `src/gui/MainWindow.cpp` (`buildStatusBar`, `paTileRefreshTimer`) | SystemTile PA row paints immediately on the first change, then at most 10 Hz while keyed telemetry is dense, so 1-decimal volts and 2-decimal amps text stays readable. Group `0008` |
| Smoothing tests | `tests/tst_pa_reading_smoother.cpp`, `tests/CMakeLists.txt` | First-sample exactness, 250 ms response, sparse-gap snap, reset, RadioModel volts/current and voltage-only change signal. Group `0012` |

### WaveNode

| Item | Where | Notes |
|---|---|---|
| Native panel | `src/gui/applets/WaveNodeApplet.*` | Cross-needle Amp-In/Amp-Out, SWR/protect, Amp band, temps, buttons |
| Round meter item | `src/gui/meters/WaveNodeRoundMeterItem.*` | Native cross-needle dial item |
| Readout item | `src/gui/meters/WaveNodeReadoutItem.*` | Movable FWD/REF/SWR numeric block |
| Output Spectrum | `src/gui/instruments/HelperContent.*` (`helper.wavenode_spectrum`) | WNFS fast-sample spectrum, `9390`, Shdr/IMD3 |
| USB reader | `src/wavenode/*` (`WaveNodeUsb.*`, `main.cpp`) | Direct WN-2 USB, status packets, fast frames, own panel |
| MMIO bridge | `HelperApps.*`, `Zjjg` endpoint | `fwdpwr1..4`, `refpwr1..4`, `swr1..4`, `tempC/F1..2` |
| Faces and layout | `Helpers/WaveNodeFace`, `Helpers/WaveNodePanel`, `Container Files/WaveNode-*.dat` | Classic/Modern face, saved item layout |
| Controls | `WaveNodeApplet.*`, `HfAutoControls`-style strip | Output Spectrum, Hold, PK/AVG, SWR Protect, Reset, amp buttons |
| SWR Protect test | `WaveNodeSwrTest.h`, `WaveNodeApplet.cpp`, `ContainerSettingsDialog.*`, `ContainerWidget.cpp`, `MmioEndpoint.*`, `ExternalVariableEngine.*` | **Test SWR Protect** / **Reset SWR Test** in the right-click menus and the right-click Container Settings window, never on the face. Forces SWR just above the reported limit and shows `SWR TRIPPED` only while SWR Protect is on; Reset restores live readings and pulses `SWRRESET` (the face SWR Reset also clears it). Patch groups `0002`/`0003`/`0009`. |
| Anvelina Exciter TX protect | `ContainerSettingsDialog.*`, `RadioModel.*`, `MoxController.*` | WaveNode settings checkboxes **Anvelina Exciter TX protect** and **Anvelina TUNE bypasses WaveNode SWR protect** (persisted as `Helpers/WaveNodeAnvelinaTxProtect`, `Helpers/WaveNodeAnvelinaTuneBypass`). While the connected Anvelina Pro 3 and `Zjjg` `swrtrip`/`swrstate` = `SWR TRIPPED`, the exciter is blocked from PTT, MOX and RF output (`MoxController::setWaveNodeExciterBlocked`). With TUNE bypass on, entering/staying in Anvelina TUNE lifts the block so the antenna tuner gets RF; ending TUNE re-applies it if the trip remains. Patch groups `0002`/`0009`. |
| Per-item fit / Arrange | `TextOverlayItem.*`, `WaveNodeApplet.cpp` | WaveNode face text rows opt into `TextOverlayItem::setFitTextToItem`, so the selected line is scaled to the item's own rectangle (single line, centred) instead of the shared canvas width. **Arrange items** (right-click) then moves and resizes buttons, text and background panels independently: drag an item to move it, drag its lower-right corner to resize. A wider pallet no longer grows text past its row. Runtime only (the flag is re-set each face rebuild); every other container keeps Thetis's canvas-width scaling. Patch groups `0003`/`0010`. |
| Add / edit / delete WaveNode text and items | `WaveNodeItemsDialog.*`, `WaveNodeApplet.*`, `ContainerWidget.*`, `ContainerManager.cpp` | Right-click the WaveNode face or the WaveNode container → **Add, edit or delete items…** opens the WaveNode items window. Add from the item catalog: **Text**, **Text box**, **Reading (FWD / SWR / REF)**, **Round meter (SWR / power)**, **Button** (MOX, Tune, Monitor, 2Tone, PureSignal, ANF, SNB, MNF, Peak, CTUN, VAX 1, VAX 2, Mute, Binaural, Duplex), **Spacer**, **Background panel**. Select an item under **Items on this face** and use **Edit text / box…** (or double-click) to edit text, font size, colours and box on/off; **Delete selected item** deletes it. The right-hand list shows the WaveNode data source values (`Zjjg`: `fwdpwr1..4`, `refpwr1..4`, `swr1..4`, averages, `tempC/F1..2`, `dcvolts`, `dcamps`, `band`, `swrstate`, `swrprotectstate`, `swrprotect`, `swrtrip`, `swrlimit`, plus every value the helper reports with its live reading). A text/text box becomes `%Zjjg.<value>%`; a reading or round meter binds `fwdpwrN`/`refpwrN`/`swrN` for the sensor of the chosen value. The bottom list shows the items on the face with **Edit text / box…** and **Delete selected item** (also **Edit text / box…** / **Delete selected item** in the Arrange right-click menu). Added items are saved with the face in the workspace `waveNodeFace` extension and selected in Arrange mode. Deleting a numeric readout sets the hidden face option `readoutsDismissed` so rebuild does not re-add it. Patch groups `0002`/`0003`. |

### HF-Auto

| Item | Where | Notes |
|---|---|---|
| Native panel | `src/gui/applets/HfAutoApplet.*` | Palstar face, AUTO/ANT/F, C/L/IMP, status |
| Control strip | `src/gui/containers/HfAutoControls.*` | Auto/Man/Byp, A1–A3/DL, TF, Fine, C/L, +/−, Store, Hold |
| MMIO bridge | `src/gui/HfAutoMmio.*` | UDP JSON command port 12052; `QxG4` readings |
| Frequency follow | `HfAutoApplet.*`, `MainWindow.*` | TX frequency and Tuner Follow, startup seed, Manual holds TF off |
| Helper | `HelperApps.*`, `HF-Auto MMIO`, `HF-Auto Controller` | Frontend supervises the controller; CAT 13013 owned by helper |
| Face and persistence | `Helpers/HfAutoFace`, `Container Files/Palstar_HF-Auto.dat` | Saved face and follow setting |

### Containers, layout and chrome

| Item | Where | Notes |
|---|---|---|
| Edge-strip workspace | `src/gui/containers/EdgeDockStrip.*` | Top/middle/bottom/left/right strips, divider handles |
| Divider lock | `EdgeDockStrip.*`, `ContainerManager.*` | Lock strip dividers |
| Container locks | `ContainerManager.*`, `ContainerWidget.*`, `MainWindow.*` | Lock all containers, all items, or both |
| Minimum Set/Reset | `ContainerSettingsDialog.*`, `ContainerManager.*` | Orientation-aware guarded minimum, persisted |
| Width anchor (fixed) | `ContainerWidget.*`, `ContainerManager.*`, `ContainerSettingsDialog.*`, `GroupContainerHost.cpp` | WD5Y: a Top/Bottom strip pallet or a **horizontal group pallet such as Main Panel 2** keeps a fixed width while the other pallets flex. Set from the container menu's **Anchor width (fixed)** or the same checkbox in Container Settings; saved as config `anchorWidthPx`. For Main Panel 2 and other horizontal groups: right-click the group pallet → **Anchor widths of all pallets** / **Release all pallet anchors**, or the same two actions on any child pallet. Patch group `0002`. |
| Main-panel pallets | `ContainerManager.*`, `HelperContent.*` | Pallet arrangement, stable helper pane sizes |
| Group fill / child widths | `ContainerManager.*` | Horizontal/vertical fill and persisted extents |
| Memories | `FrequencyMemoryStore.*`, `MainWindow.*` | Frequency memories menu and store |
| Station 24-bit badge | `StationBlock.*`, `MainWindow.*`, `RadioModel.*` | Anvelina PRO3 HwRev bit, saved/discovered fallback |
| Splash and notices | `StartupSplash.*`, `AboutDialog.*`, packaging notices | Faster splash, licence/third-party notices |
| DSP/NNR tags | `RxDashboard.*` | DSP load readback and NNR premium tag |

### Startup, radio and helpers

| Item | Where | Notes |
|---|---|---|
| Anvelina wire facts | `RadioModel.*` | P2 hardware revision, MAC, saved/discovered adoption |
| Startup quiet | `GuiConnectionController.*` | Connections hidden during startup retries |
| Auto-connect retry | `MainWindow.*` | 3 s × 60 s retry for a booting radio |
| Start/exit scripts | `ScriptRunner.*`, `StationHelperOptions.*`, `main.cpp` | Denkovi relay start/stop, power-on delay, bundled JRE/scripts |
| Helper supervision | `HelperApps.*` | Seed/install, MMIO endpoint wiring, start/stop, fault reporting |
| SDR Scripts | `packaging`/deploy `SDR Scripts` | `nereus-start.bat`, `nereus-stop.bat`, Denkovi jar + JRE |
| thetis-dat-bridge | deploy root | Thetis `.dat` envelope decoding |

### Other carried WD5Y items

- TX/RX EQ follow-filter snapshots and live floor.
- CFC compression scale and live waveform; manual range persistence.
- PureSignal compact panel, settings button and IMD overlay.
- Rotor PstRotator UDP aiming and editable serial path.
- Waterfall colour-map row cache.
- Custom-bar scale label size and QRZ collapsed-card persistence.
- Thetis container import/export and the native helper face model.
- MSI/deploy tree, desktop/Start-menu shortcuts, firewall rule, docs staging.

## Overlay map

Every item above is carried by one of the groups in `GROUPS.md`:

- `0001` version, packaging, docs, licences
- `0002` containers, strips, workspace, locks, minimums
- `0003` WaveNode
- `0004` HF-Auto
- `0005` helpers, scripts, station options
- `0006` RX/TX applets and stage badges
- `0007` audio, EQ/CFC, Power Hold, guards, DSP
- `0008` main window, VFO, station/status chrome
- `0009` models, radio, core
- `0010` meters, presets, WaveNode items
- `0011` setup pages and dialogs
- `0012` tests
- `0013` third-party payloads
- `0014` architecture/handoff docs
- `0015` remaining GUI and root assets

## Protected WD5Y markers

Do not remove or reword these while syncing upstream:

- Comments containing `WD5Y`, `WD5Y overlay`, or `2026.12.x-wd5y`.
- `Helpers/*` settings keys and helper endpoint GUIDs.
- `Zjjg` (WaveNode) and `QxG4` (HF-Auto) four-character MMIO endpoints.
- `Helpers/WaveNodeFace`, `Helpers/HfAutoFace`, `Helpers/WaveNodePanel`,
  `Helpers/HfAutoFollow`.
- `Container Files/*.dat`, `SDR Scripts`, `WaveNodeUsb`, `HF-Auto MMIO`,
  `HF-Auto Controller`, `thetis-dat-bridge.exe`.
- The MSI docs staging in `packaging/windows/build-msi.ps1`.
- **PA Gain settings (group 0011):** `PaGainByBandPage`, `m_autoCalPanel`,
  `m_autoCalTuneButton`, `m_autoCalTargetWatts`, `onAutoCalWatchdog`,
  `openLinearizationPopup`, `refreshAdjustTargets`, `m_linearPointButtons`,
  `selectLinearPoint`, `applyAutoCalGain`, `PaAutoCal/PowerSource`,
  `PaAutoCal/KeyLimitSec`, `PaAutoCal/Tolerance`, and the Watt Meter page's
  PA values controls.
- **Calibration controller (group 0009):** `CalibrationController` loaded
  guard.
- **Power rows (groups 0006/0015):** `LimitSlider` wiring on RF Power and Tune
  Power, `setTunePowerForBand`, and the calibration drive switching.
- **WaveNode SWR Protect test (groups 0002/0003/0009):**
  `WaveNodeSwrTest` (`active`, `protectEnabled`, `statusText`, `start`,
  `reset`), `WaveNodeSwrTest.h`, `containerWaveNodeSwrTest`,
  `containerWaveNodeSwrTestStatus`, `m_waveNodeSwrTest`,
  `refreshWaveNodeSwrTest`, the **Test SWR Protect** / **Reset SWR Test**
  settings and right-click actions, `SWR TRIPPED` only while SWR Protect is
  enabled, and the `SWRRESET` reset handling. The test must stay in the
  right-click menus/settings window and never become a face item.
  Support in `MmioEndpoint` (`setLocalOverride`, `clearLocalOverride`,
  `clearLocalOverrides`, `hasLocalOverrides`, `m_localOverrides`) and
  `ExternalVariableEngine` (`notifyDataReceived`, `outboundQueued`) is also
  protected: the helper's live readings keep updating underneath and Reset
  restores them without restarting the helper.
- **Anvelina Exciter TX protect (groups 0002/0009):**
  `Helpers/WaveNodeAnvelinaTxProtect` (default off),
  `Helpers/WaveNodeAnvelinaTuneBypass` (default on),
  `containerWaveNodeExciterTxProtect`, `containerWaveNodeExciterTuneBypass`,
  `containerWaveNodeExciterNote`, `m_waveNodeExciterTxProtect`,
  `m_waveNodeExciterTuneBypass`, `updateWaveNodeExciterProtect`,
  `waveNodeSwrProtectEngaged`, `m_waveNodeTuneEntry`,
  `m_waveNodeExciterBlockActive`, `setWaveNodeExciterBlocked`,
  `isWaveNodeExciterBlocked`, `m_waveNodeExciterBlocked`,
  `m_waveNodeExciterReason`, and the Anvelina Pro 3-only `Zjjg`
  `swrtrip`/`swrstate` interlock. The TUNE bypass is required because the
  antenna tuner needs RF; do not remove the bypass from `RadioModel::setTune` /
  `completeTuneOff`.
- **Per-item fit / Arrange (groups 0003/0010):**
  `TextOverlayItem::setFitTextToItem`, `TextOverlayItem::fitTextToItem`,
  `m_fitTextToItem`, `fitSwapFont`, the fit branch in `paintSwap`, and the
  WaveNode face enabling `setFitTextToItem(true)` on every `TEXTOVERLAY` item
  in `WaveNodeApplet::rebuild`. Arrange mode (`MeterWidget` corner resize /
  `legacyGeometryEdited`) must keep resizing buttons, text and background
  panels independently; widening the pallet must not enlarge text past its
  row. Do not remove the fit opt-in or the Arrange corner grip.
- **WaveNode add / delete items (groups 0002/0003):**
  `WaveNodeItemsDialog`, `WaveNodeItemsDialog.h/.cpp` (group `0003`),
  `WaveNodeApplet::faceEntries`, `WaveNodeApplet::addFaceEntry`,
  `WaveNodeApplet::removeFaceEntry`, `WaveNodeApplet::showItemsDialog`,
  `isFacePrefsEntry`, `readoutsDismissed`, `markReadoutsDismissed`,
  `WAVENODEFACE`, the **Add or delete items…** and **Delete selected item**
  right-click actions, `waveNodeItemsRequested` (`ContainerWidget.*`,
  `ContainerManager.cpp`, group `0002`), the dialog widgets
  (`waveNodeItemsCatalog`, `waveNodeItemsMmio`, `waveNodeItemsCurrent`,
  `waveNodeItemsAdd`, `waveNodeItemsDelete`, `waveNodeItemsButtonChoice`) and
  the **Text row** / **Reading** / **Round meter** / **Button** / **Spacer** /
  **Background panel** catalog. Added items must stay bound to the `Zjjg`
  values the same way the shipped face is (`fwdpwrN`, `refpwrN`, `swrN` in
  the entry context; `%Zjjg.<value>%` for text rows). Deleting a readout must
  keep it deleted across rebuilds (`WAVENODEFACE` option entry).
- **WaveNode temperature item placement (group 0003):**
  `isWaveNodeTempName`, `temperatureCelsiusTwin`, `temperatureTwinName`,
  `temperatureItemPlaced`, `waveNodeTempPlaced`, and the
  `WaveNodeApplet::rebuild` pairing of `Temp 1/2 C/F` and
  `Overlay Temp 1/2 C/F`: the two unit copies share one rectangle (position
  and size), so the selected unit is drawn and the other stays hidden. A
  temperature readout or caption moved or resized in Arrange
  (`legacyGeometryEdited`) marks itself and its C/F twin and copies the
  rectangle to the twin, so switching the temperature unit lands on the same
  place and size. Never restore the old unconditional `unitRects` overwrite
  that sent a placed Fahrenheit item back to the Celsius position.
- **RX / TX audio stage guards (groups 0006/0007):**
  `StageGuard` (`step`, `adoptTrimDb`, `reset`), `TxChannel::pollStageGuards`,
  `applyStageGuardTrim`, `stageGuardMeter`, `stageGuardTrimDb`,
  `stageGuardHot`, `setStageGuardTestTrim`, `resetStageGuards`,
  `txStageGuardEnabled`, `txStageGuardCeiling`, `m_stageGuardTrimDb`,
  `m_eqGuardTrimDb` / `m_cfcGuardTrimDb` / `m_compGuardTrimDb`, the
  `tx/stageGuard/<stage>/{enabled,ceilingDb}` and `rx/stageGuard/...` /
  `rx/audioGuard` keys; `RxApplet::pollRxEqMeters` (`m_rxEqGuard`,
  `m_rxPanelGuard`, `refreshRxEqBadges`, `m_rxGuardBadge`, `m_rxEqMeterTimer`),
  `RxChannel::setEqPreampTrimDb`, `RadioModel::setRxPanelGuardTrimDb`,
  `AudioEngine::setSliceGuardGain` (`m_sliceGuardGain`), and the Audio Chain
  dialog's Stage guards group (`buildStageGuardGroup`,
  `refreshStageGuardGroup`). `pollRxEqMeters` must keep polling while the RX
  applet is hidden by an applet tab or hidden container (check
  `m_rxEqBadgeRow->isHidden()`, never `isVisible()`); TX guards run from
  `TxApplet::pollTxStageBadges` with no visibility check. The RX panel guard
  defaults on, the other stage guards default off; ALC and the leveler are
  never guarded. `tests/CMakeLists.txt` registers `tst_stage_guard` once
  (`CORE_ONLY`).
- **Width anchor (group 0002):** `ContainerWidget::setAnchorWidthPx`,
  `ContainerWidget::setWidthAnchored`, `ContainerWidget::applyWidthSizing`,
  `ContainerWidget::isWidthAnchorAvailable`,
  `ContainerWidget::isWidthAnchorInEffect`,
  `ContainerWidget::setWidthAnchorAlongGroup`, `m_anchorWidthPx`,
  `m_widthAnchorAlongGroup`, the **Anchor width (fixed)** container-menu
  action, `widthAnchorRequested`, the `anchorWidthPx` workspace config key,
  `m_anchorWidthCheck` / `containerAnchorWidth` in Container Settings,
  `groupWidthAnchorRequested`, `setGroupWidthAnchored`, the group menu's
  **Anchor widths of all pallets** / **Release all pallet anchors** and the
  `GroupContainerHost` anchored-child layout (`isAnchoredChild`,
  `anchoredWidth`). An anchored Top/Bottom strip pallet or horizontal group
  pallet (Main Panel 2 and the like) keeps min = max so its splitter holds
  its width and the other pallets take up the change. Do not drop the anchor
  on reconcile or replace it with a plain minimum width; still keep
  `anchorWidthPx` in `saveState` and the Container Settings draft; other
  containers must stay flexible.

## Updating from J.J. Boyd

1. Create a copy/worktree of this tree (never merge into the frozen base).
2. Merge the new upstream, keeping every marker above.
3. Build and verify the panels, audio, helpers and Anvelina connection.
4. Re-export the overlay against the new upstream anchor with
   `overlay/export.ps1`.
5. Apply the new series to a clean upstream checkout to prove it reconstructs
   the WD5Y tree.
