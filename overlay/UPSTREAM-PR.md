# WD5Y overlay — upstream PR notes (2026.12.20)

This branch is the **WD5Y Nereus overlay**: the complete WD5Y tree
(`2026.12.20-wd5y`) organised as 15 ordered feature groups so J.J. Boyd can
review the overlay, or take only the groups that are useful, without sorting
through one large change.

- Release: `2026.12.20-wd5y`
- Windows release assets: `NereusSDR-2026.12.20-wd5y-Windows-x64.msi` and
  `NereusSDR-2026.12.20-wd5y-portable.zip`
- Complete feature inventory: `overlay/INVENTORY.md`
- Group map: `overlay/GROUPS.md`
- Patch series: `overlay/patches/0001-version-and-packaging.patch` …
  `0015-misc-gui-and-root.patch`

## Upstream provenance

| Item | Value |
|---|---|
| Overlay base (patch anchor) | upstream `9cf603d51` |
| Upstream merged in 2026.12.17 | `main` `933f7c3ae`, `codex/bench-20261213-spots-roundtable` `be22dc056` |
| Upstream merged in 2026.12.19 (upstream 2026.12.2) | `main` `49005f8ae` |
| WD5Y source | 2026.12.14 WD5Y tree (`2d3556d01`) + 2026.12.17 merges + 2026.12.19 upstream merge + 2026-12-18 PA reading smoothing + 2026-12-19 text/text-box items |
| WDSP upgraded in 2026.12.20 | Official WDSP 2.2.0 (release 2026-12-15, version 220), full WD5Y/Nereus extension set retained |
| Release commit | `wd5y/2026.12.20` (`2026.12.20-wd5y`, tag `wd5y-2026.12.20`) |

The patch series applies cleanly to `9cf603d51` and reconstructs the
2026.12.20 WD5Y tree. The 2026.12.17 and 2026.12.19 upstream merges are
already folded into the WD5Y tree and therefore into the patches. The previous
`wd5y-2026.12.17` release is left intact.

**Merge policy:** where upstream and WD5Y both implement the same thing, WD5Y
wins and the duplicate is dropped; upstream changes are taken only where they
are a strict improvement and keep WD5Y behaviour; complementary features are
kept from both sides. Every WD5Y marker, member, function, settings key and
helper payload stays.

## Upstream 2026.12.2 adopted in this update

`upstream/main` `49005f8ae` (PR #911/#907/#912 and 2026.12.2 release/docs)
brings, and this branch keeps:

- **FreeDV / RADE:** RADE Auto listening for V1 and V2 on USB/LSB with
  version/sideband narrowing and **Match TX**, the RADE 2.5 codec2 speech
  interface and receive bypass, X NNR clear, and FreeDV Reporter/QSY follow.
- **Roundtable:** desktop chat read marks and **Clear**, live talkers marked
  as keyed in the inspector, compact-dock/clear placement, and iPhone
  Roundtable transmit display/mentions/RX passband.
- **Tuning/controls:** Voice keyer Record level, VFO ANF saved-setting fix,
  TCI spot logger callsign/frequency, Andromeda saved button assignments/Band
  Shift, Sigi tuning/Roundtable/band-zoom and Red Pitaya meter fixes.
- **Workspaces/instruments:** **Fit to dock**, **Group applets into tabs**,
  Blank Canvas applet pop-out / `placeNewCanvasPanel` and single-pass free
  container placement, Frequency lock padlock/RX Passband switch, ANAN
  multi-meter menu/compact stack, LongPath passband, Cross needle updates,
  website and manual/docs refresh.

Conflict resolutions keep every WD5Y feature and marker: width anchor,
fill-height, text/text-box editing, PA reading smoothing, Anvelina DX outputs,
helper panels and overlay comments. The relocated `fitNewCanvasPanel` /
`tidyCanvas` copies carry upstream's new `placeNewCanvasPanel`, and container
placement combines WD5Y's strip-edge guard with upstream's `!placedBelow`
once-per-reconcile guard.

## Post-2026.12.20 WD5Y overlay addition — Signal / Max Bin S-meter

A WD5Y-original, right-click-selectable fifth S-meter mode carried by the
overlay patch series (groups `0001`, `0008`, `0009`, `0010`, `0012`, `0015`;
`overlay/verify.ps1` guards it). The S-meter right-click menu and VFO-flag
menu offer **Signal / Max Bin** beside Signal, Sig Avg, Signal Peak and Max
Bin:

- Quiet band: keeps the exact Max Bin reading (traditional low S floor; an
  80 m noise floor near -115 dBm stays low rather than showing the wideband
  Signal mode's -81 to -83 dBm).
- Signal in the active filter width: reads true in-filter channel power
  (total FFT power in the passband minus noise PSD estimated from bins
  outside the passband, never below the strongest bin), so SSB/wideband
  signals filling the filter stay linear and CW tracks the strongest bin. A
  fast-attack, 10 dB/s-release peak hold makes the reading follow true
  signal peaks instead of an average.
- S9 remains -73 dBm (S0 -127 dBm, 6 dB per S-unit), with the same RX offset
  applied once in the main S-meter and persistence (`SMeter_RxSelect = 4`;
  existing values 0-3 unchanged). `tests/tst_smeter_signal_maxbin.cpp` checks
  the mode against a true calibrated -73 dBm reference carrier, linearity,
  the exact Max Bin floor and peak hold. Test builds also carry the WDSP
  2.2.0 compatibility getter (`getMp_nbp` in `nbp.c/.h`, used with
  `getMp_bandpass` by the `NEREUS_BUILD_TESTS`-only `TxChannel` helpers) so
  `-DNEREUS_BUILD_TESTS=ON` compiles after 2.2.0 moved the `_nbp` and
  `_bandpass` structs private; overlay groups `0007` and `0013`.

## What's new in 2026.12.20-over-2026.12.19

WDSP 2.2.0 upgrade (release 2026-12-15, version 220): Adaptive/Automatic
Nulling for Diversity Reception, PureSignal optimization and about 3x faster
calibration calculation, Broadcast FM 384 kHz, increased Half-band Resampler
functionality, extensive parameter checking/return information, same-source
Windows/Linux/macOS portability, Reference Manual Appendices E/F/G; all WD5Y
WDSP hooks retained.

## What's new in 2026.12.19-over-2026.12.17

1. **PA voltage/current reading smoothing** — overlay groups `0008`, `0009`,
   `0012`.
   - `src/core/PaReadingSmoother.h` (new) plus `RadioModel` state
     (`m_paVoltsSmoother`, `m_paCurrentSmoother`, `m_paVoltsSmoothed`,
     `paReadings`, `handlePaTelemetry`): a 250 ms time-weighted EMA for native
     PA drain voltage and current. First sample and gaps >50 ms (RX status
     rate, key/unkey) snap to the true reading, steady values have no offset,
     and disconnects / calibration edits reset the filter. No settings keys or
     radio wire bytes change.
   - `MainWindow.cpp`: status-bar PA tile repaints at most 10 Hz so the
     1-decimal volt / 2-decimal amp text stays steady while keyed telemetry is
     dense.
   - `tests/tst_pa_reading_smoother.cpp`: first-sample exactness, 250 ms
     response, sparse-gap snap, reset, RadioModel volts/current and
     voltage-only change signal.
2. **Text and text box items** — overlay groups `0002`, `0003`, `0014`.
   - WaveNode items window (`WaveNodeItemsDialog.*`, `WaveNodeApplet.*`): the
     catalog adds **Text** (plain `TEXTOVERLAY` label) and **Text box**
     (`TEXTOVERLAY` with a filled background box); **Edit text / box…** (or
     double-click) edits text, font size, text colour, background box on/off
     and box colour; `SOLID` background panels edit colour and `TEXT` readouts
     edit label/size/colour. Arrange mode also offers **Edit text / box…** and
     **Delete selected item**.
   - Ordinary containers (`ContainerSettingsDialog.*`,
     `ContainerContentHost.cpp`): **Add > Indicators** offers **Text** and
     **Text box** beside the existing Text Readout and Text Overlay; item
     right-click **Edit text / box…** opens Container Settings on that entry
     and Remove deletes it.
   - Edits are stored in the existing container/face records and overrides; no
     new settings keys or radio wire fields.
   - Manual: `docs/manual/10-customize.md` ("Add, edit and delete text and text
     boxes").

## Overlay groups (review map)

Each file belongs to exactly one patch; the patches apply in filename order
and never overlap.

| # | Patch | Files | What it covers |
|---|---|---:|---|
| 0001 | `0001-version-and-packaging.patch` | 67 | Version/title bumps, MSI + portable packaging, docs staging, build/export lists, release notes, licences, root README/WD5Y notes |
| 0002 | `0002-containers-and-workspace.patch` | 55 | Containers, edge strips, workspace profiles, locks, minimums, width anchor, WaveNode items menu action, container text/text-box add and quick edit |
| 0003 | `0003-wavenode.patch` | 19 | Native WaveNode panel, faces, readouts, USB reader, Output Spectrum, SWR protect test, WaveNode items dialog (Text / Text box catalog and editor) |
| 0004 | `0004-hf-auto.patch` | 12 | Palstar HF-Auto panel, controls, MMIO bridge, tuner follow |
| 0005 | `0005-helpers-and-scripts.patch` | 8 | Helper runtime/supervision, start/exit scripts, station helper options |
| 0006 | `0006-rx-tx-applets.patch` | 15 | RX/TX applets, stage badges, chain sections, RF/Tune power rows |
| 0007 | `0007-audio-and-dsp.patch` | 31 | RX/TX EQ, CFC, live waveforms, Power Hold, StageGuard, Audio Engine/TX channel audio tools |
| 0008 | `0008-chrome-and-status.patch` | 19 | Main window integration, VFO flag, station/status chrome, 10 Hz PA tile pacing |
| 0009 | `0009-models-and-core.patch` | 190 | RadioModel, calibration, Anvelina PureSignal/DX outputs, OC matrix, audio engine, PA reading smoother, Core helpers |
| 0010 | `0010-meters-and-presets.patch` | 23 | Meter items, presets, legacy items, WaveNode per-item fit/Arrange |
| 0011 | `0011-setup-and-dialogs.patch` | 33 | Setup pages and dialogs, OC Outputs, PA Gain/Auto-Calibrate, hardware pages |
| 0012 | `0012-tests.patch` | 222 | Unit/regression tests, including `tst_pa_reading_smoother` and container/WaveNode workflows |
| 0013 | `0013-third-party.patch` | 88 | Vendored WDSP/FFTW/helper payloads and shipped container-face files |
| 0014 | `0014-docs.patch` | 46 | Architecture, manual, handoff and operator documentation |
| 0015 | `0015-misc-gui-and-root.patch` | 262 | Remaining GUI files and root assets |

See `overlay/GROUPS.md` for the detailed per-feature notes (PA Gain,
Anvelina DX outputs, WaveNode SWR protect, text/text boxes, PA smoothing, etc.)
and `overlay/INVENTORY.md` for the feature-by-feature file map.

## Suggested review order and taking only what you want

The small, independent groups can be reviewed or applied on their own:

- Helper panels: `0003-wavenode` and `0004-hf-auto`
- Helper runtime/scripts: `0005-helpers-and-scripts`
- Chrome/status: `0008-chrome-and-status`
- Meters/presets: `0010-meters-and-presets`
- Setup pages: `0011-setup-and-dialogs`
- Tests: `0012-tests`

For the new 2026.12.19 changes:

- PA reading smoothing: `0008` (paced tile) + `0009` (`PaReadingSmoother` and
  `RadioModel`) + `0012` (tests)
- Text / text boxes: `0002` (container menu/edit) + `0003` (WaveNode catalog
  and editor) + `0014` (manual)
- Release/packaging only: `0001`

Apply one group (with `--3way` to resolve context against a newer branch):

```powershell
git apply --3way overlay\patches\0003-wavenode.patch
git apply --3way overlay\patches\0004-hf-auto.patch
```

Apply the whole overlay to a clean checkout at the base:

```powershell
git worktree add C:\NereusSDR-overlay 9cf603d51
powershell -ExecutionPolicy Bypass -File overlay\apply.ps1 -Repo C:\NereusSDR-overlay
```

The series was exported with `--no-renames`, so a moved file is deleted from
its old path as well as added at its new one.

## Verification

- Release build: Visual Studio 18 2026, x64, Release.
- `overlay/verify.ps1`: passes all 301 WD5Y marker and patch-series checks
  (including upstream 2026.12.2 merge preservation, PA smoothing and
  text/text-box checks).
- `overlay/patches/0001`–`0015` apply to `9cf603d51` and reconstruct the WD5Y
  tree; `overlay/INVENTORY.md` and `overlay/GROUPS.md` match the exported
  series.
- Bench: PA voltage/current smoothing confirmed on the Anvelina Pro 3;
  text/text-box add, edit and delete verified in WaveNode and containers.
- Packaging: MSI and portable ZIP built from this tree with helpers, container
  files and docs; the staged binaries match the Release build.
