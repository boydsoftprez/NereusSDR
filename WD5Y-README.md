# WD5Y Additions - Thetis and Nereus

This file collects the WD5Y work from its start so it can be reviewed in one
place. It covers three eras:

1. **Thetis additions** - 2023-01-14 through 2026-11-22.
2. **Hand-offs into Nereus** - the HF-Auto MMIO helper, the WaveNode helper and
   the Thetis display/control ideas carried into the Nereus container model.
3. **Nereus additions** - 2026-11-21 through 2026-11-29.

The commits remain the authoritative record; this is the human-readable map.

**When it started.** The Nereus-side work began roughly a month before the
2026-11-21 revision. The preserved working trees date from 2026-10-08
(`Nereus - SDR\Nereus-10.0` and `Nereus-5.2`), the 11.7-11.11 snapshots from
2026-11-07 through 2026-11-19, and the HF-Auto project plus its hand-off from
2026-11-09/10. The private Nereus git history begins with the 2026-11-21 base
edition; the earlier work survives as those trees and the hand-off package.
The Thetis work is older still, starting 2023-01-14.

---

## Post-2026.12.20 WD5Y overlay addition — Signal / Max Bin S-meter mode

- **Signal / Max Bin S-meter mode (WD5Y overlay/patch feature):** the S-meter
  right-click menu and the VFO flag S-meter menu now offer a fifth RX mode,
  **Signal / Max Bin**, beside Signal, Sig Avg, Signal Peak and Max Bin.
  On a quiet band it keeps the exact Max Bin reading, so an 80 m noise floor
  at about -115 dBm stays at the traditional low S reading instead of the
  wideband Signal meter's roughly -81 to -83 dBm (Signal reads the pre-filter
  DSP bandwidth, not the IF filter). When a signal is present in the active
  filter width, it measures the true in-filter channel power: total FFT power
  in the passband minus the noise power estimated from bins *outside* the
  passband, peak-detected with a fast attack and a 10 dB/s release so it
  reaches true signal peaks rather than following an average, and never below
  the strongest bin. Because the noise estimate stays outside the signal, the
  reading is linear in signal power from minimal signal to the top of scale,
  including wideband/SSB signals that fill the whole filter. S9 remains
  calibrated at -73 dBm (S0 -127 dBm, 6 dB per S-unit); the main S-meter
  applies the slice's RX offset once (an earlier double application on this
  mode was removed). The choice persists in `SMeter_RxSelect` as value 4;
  existing modes/values 0-3 are unchanged. `tests/tst_smeter_signal_maxbin.cpp`
  verifies the mode against a true calibrated -73 dBm reference carrier.
- Implementation: `src/gui/SpectrumWidget.cpp/.h`
  (`hybridDbmInPassband` / `hybridDbmInSlicePassband`, raw FFT-bin channel
  power, outside-passband noise PSD estimate, 4-sigma significance gate,
  frame-rate fast-attack/10-dB/s-release peak hold keyed per passband, and
  Max Bin fallback), `src/gui/SMeterWidget.cpp/.h` (fifth RX
  mode/menu/legend/persistence), `src/gui/meters/MeterPoller.cpp/.h`
  (local, adapted and remote polling, single RX offset), `src/core/meters/SliceMeterPump.cpp/.h`
  (per-slice flag readings and Max Bin fallback), `src/gui/MainWindow.cpp`
  (wiring and RX offset), `src/gui/widgets/VfoWidget.cpp` (flag S-meter menu
  and `S/B` tag), `src/gui/instruments/SMeterDialContent.cpp/.h`, plus the
  tests updated for the fifth mode and the new `tst_smeter_signal_maxbin`
  reference-signal/linearity/peak test. A WDSP 2.2.0 test-build follow-up
  added the read-only `getMp_nbp` accessor beside `getNc_nbp`
  (`third_party/wdsp/src/nbp.c/.h`) and made the `NEREUS_BUILD_TESTS`-only
  `TxChannel` helpers use the public minimum-phase getters, so test builds
  compile after WDSP 2.2.0 moved the `_nbp`/`_bandpass` structs into `.c`
  files. It is carried by the WD5Y overlay patch series groups `0001`, `0007`,
  `0008`, `0009`, `0010`, `0012`, `0013` and `0015`, is documented in
  `overlay/GROUPS.md`, `overlay/INVENTORY.md`, `overlay/UPSTREAM-PR.md` and
  `CHANGELOG.md` under Unreleased, and is guarded by `overlay/verify.ps1`.

## 2026.12.20-wd5y (WDSP 2.2.0 upgrade)

- Upgrades the vendored WDSP library from the WDSP 2.10/2.11-era baseline to
  the official **WDSP 2.2.0** source (release 2026-12-15, version 220),
  keeping the complete WD5Y overlay and every custom WD5Y/Nereus WDSP hook.
  The published 2026.12.19 tag, branch and release stay unchanged.
- WDSP 2.2.0 improvements now in the build: Adaptive/Automatic Nulling for
  Diversity Reception (`anull.c/.h`, multiple modes); PureSignal optimization
  for hardware glitches and operating-condition changes; about 3× faster
  PureSignal calibration calculation; Broadcast FM 384 kHz operation and
  improved performance; increased Half-band Resampler functionality and
  usage; extensive call-parameter checking and return status information;
  same-source Windows/Linux/macOS portability (`wdsp_platform.h`,
  `wdsp_platform_posix.c`); Reference Manual Appendices E, F and G.
- Re-ported the WD5Y/Nereus extensions onto 2.2.0: NR3/NR4 stages and
  bandpass arbitration; NNR runtime limit, status/diagnostic adapter and
  slow-NR timing; PS3 lifecycle/cancellation APIs and correction-file
  hardening; RX/TX EQ Q compatibility and RX EQ placement; 7-argument CFC
  profile with optional Qg/Qe and the 2048-point CFC default; audio-inspector
  probes and siphon captures; NB1/NB2 float wrappers; `varsamp` phase-major
  coefficients; `shift` smooth tuning; `emph`/`fmd` ownership; and the
  dsplock scheduling, worker-exit, drain-timeout and exchange-order hooks.
- Version, MSI defaults (1.12.20.0), title, docs, overlay patch series and
  shortcuts move to `2026.12.20-wd5y`; see `RELEASE-2026.12.20-wd5y.md`.

## 2026.12.19-wd5y (post-2026.12.17 update + upstream 2026.12.2)

- Builds on the 2026.12.17-wd5y tree (`upstream/main` `933f7c3ae` and
  `upstream/codex/bench-20261213-spots-roundtable` `be22dc056` merged into the
  complete WD5Y 2026.12.14 overlay tree) and merges `upstream/main` at
  `49005f8ae` (upstream 2026.12.2, 2026-12-19). Every WD5Y addition is kept;
  the published 2026.12.17 tag and release stay intact.
- Adopts upstream 2026.12.2: RADE Auto for V1/V2 on USB/LSB and the FreeDV
  RADE 2.5 codec2 refresh, RADE receive bypass/NNR shortcut and Reporter/QSY
  following; Roundtable chat read marks/Clear and live-talker inspector;
  iPhone Roundtable transmit display/mentions/RX passband; Voice keyer Record
  level, VFO ANF flag fix, TCI spot logger callsign/frequency, Andromeda
  saved button assignments/Band Shift, Sigi tuning/Roundtable/band-zoom and
  Red Pitaya meter fixes; **Fit to dock** and **Group applets into tabs**,
  Blank Canvas panel pop-out and single-pass free-container placement,
  Frequency lock padlock/RX Passband switch, ANAN multi-meter menu/compact
  stack, LongPath passband and Cross needle updates; website/docs refresh.
- Merge keeps WD5Y width anchor, fill-height, text/text-box editing, PA
  reading smoothing, Anvelina DX outputs, helpers and overlay markers intact
  alongside the upstream changes.
- **PA voltage/current reading smoothing (2026-12-18):** the status-bar PA
  tile, PA Values page, meters and remote telemetry smooth native PA drain
  voltage and current through `PaReadingSmoother` (group `0009`). First
  sample and sparse status frames (>50 ms apart, such as receive) snap to
  the true reading; dense keyed 1 ms telemetry uses a 250 ms time-weighted
  exponential filter so steady inputs have no offset and SSB/keyed jitter
  is damped. Disconnects and calibration edits reset the filter so the next
  sample is true immediately; the status-bar tile paints at most 10 Hz so
  the 1-decimal volt / 2-decimal amp text stays steady (group `0008`). No
  settings keys or radio wire bytes changed.
- **Text and text box items (2026-12-19):** the WaveNode items window
  (**Add, edit or delete items…**) now offers **Text** (plain label) and
  **Text box** (label with a filled background panel) in addition to the
  existing reading, meter, button, spacer and background panel items. Select
  an item under **Items on this face** and use **Edit text / box…** or
  double-click it to change the words, font size, text colour, box on/off
  and box colour; **SOLID** background panels edit their colour and **TEXT**
  readouts edit their label, size and colour. Arrange mode also offers
  **Edit text / box…** for the selected item. In ordinary containers,
  **Container Settings > + > Indicators** now has **Text** and **Text box**
  choices (creating a visible `Text` overlay with the box shown or hidden)
  beside the existing Text Readout and Text Overlay; an item's right-click
  **Edit text / box…** opens its existing properties, and Remove deletes it.
  All edits use the existing container/face records and overrides (no new
  settings keys or wire changes). The overlay patch series and
  `overlay/verify.ps1` guard the feature.
- Version, MSI defaults (1.12.19.0), title, docs and overlay patch series
  move to `2026.12.19-wd5y`; see `RELEASE-2026.12.19-wd5y.md`.

---

## 2026.12.17-wd5y (upstream 2026.12.13/16 merge)

- Starts from the complete WD5Y 2026.12.14 overlay tree and merges the
  updated `upstream/codex/bench-20261213-spots-roundtable` at `be22dc056`
  (FreeDV/RADE 2.5 refresh, per-slice RADE Auto, FRS Reporter/QSY updates,
  ANAN multi-meter insets/peak hold/face palettes, stable over-S9 S reading)
  and `upstream/main` at `933f7c3ae` (38 commits since `e58b5d6f8`), keeping
  every WD5Y addition. `wd5y/2026.12.14` is left untouched.
- Upstream: LongPath recovery and pan detail, listener Roundtable report,
  tuning-audio/Roundtable responsiveness (#896), band zoom after reconnect
  (#891), PA voltage/current and Red Pitaya telemetry (#893), Roundtable chat
  window with per-computer geometry and zoom, unread Messages alert colour,
  Frequency lock container control, transparent splash corners (#895), RX
  passband shading visibility, ANAN multi meter/LongPath/Cross needle work.
- WD5Y 2026.12.14 additions are carried forward unchanged: per-item text fit,
  width anchor for strip pallets and horizontal groups, WaveNode add/delete
  items dialog, Celsius/Fahrenheit twin placement and size, RX guard polling
  while hidden.
- RX EQ, TX EQ and CFC **Show audio** waveform/spectrum toggles keep their
  persisted settings (`Audio/RxEq/ShowAudio`, `Audio/TxEq/ShowAudio`,
  `cfc/showAudio`). The waveform taps read the post-EQ RX siphon and
  post-CFC TX siphon (`RXAGetaSipF` / `TXAGetaSipF`).
- **Anvelina Pro 3 DX open collector outputs (DX OUT 7..10)** in Settings ->
  Hardware Config -> **OC Outputs**: shown only for the **Anvelina Pro 3**
  radio profile (no other model has this extended OC capability). The DX
  capability was designed and built by **Yury (EU2AV)** and **Aivars
  (Anvelina Pro 3)**; specification "Open_Collector_Anvelina_DX for Thetis"
  (Yuri EU2AV, 2026-05-21). An **Anvelina DX outputs operation** button
  selects either the specification's manual **Anvelina DX Outputs** group
  (DX OUT 7..10, names, **All on** / **All off**, per-radio state at
  `hardware/<mac>/oc/dx/out<7..10>/{enabled,label}`) or **Extended OC pins
  P8..P11**, which rearranges the tab to show the four outputs as the
  extension of P1..P7 in the HF and SWL RX/TX matrices, **TX Pin Action
  mapping**, **External PA (xPA)** and **Live OC pin state** (and resets).
  The mode is saved per radio at `hardware/<mac>/oc/dx/mode` (`dx` default
  or `extended`). Both modes drive USEROUT7..USEROUT10 through Protocol 2
  high-priority byte 1397 bits 1..4 (mask `0x1E`; bits 7:5 sent as 0) and
  Protocol 1 bank 17 C1 by analogy; the gateware holds the pins off while
  stopped. The overlay patch series and `overlay/verify.ps1` guard the
  feature.
- Version, MSI defaults (1.12.17.0), title, docs and overlay patch series
  move to `2026.12.17-wd5y`; see `RELEASE-2026.12.17-wd5y.md`.

---

## 2026.12.13-wd5y (WD5Y Nereus overlay)

- Re-versioned the final 2026.12.11 feature set to `2026.12.13-wd5y`.
- Organised the complete WD5Y delta as the **WD5Y Nereus overlay**: 15 ordered
  patch groups against upstream `9cf603d51`, with `overlay/README.md`,
  `GROUPS.md`, `INVENTORY.md`, `export.ps1` and `apply.ps1`.
- No WD5Y feature was removed or changed; the patches reconstruct the 12.11
  tree exactly (tree-hash verified).
- MSI/deploy tree now ships the README, WD5Y notes, this release note,
  changelog and licences in `docs`.

---

## 2026.12.11-wd5y (upstream 2026.12.11 merge)

- Merged `boydsoftprez/NereusSDR` `main` at `9cf603d51` (2026-12-11):
  Windows CI now falls back to PowerShell `Expand-Archive` when the runner
  image has no `unzip`, and verifies the FFTW header was extracted (#871).
  CI only; no application change.
- Keeps every 2026.12.8 change, including the QRZ collapsed-card merge and the
  12.8.1 right-click **Scale label size...** option for custom bars.
- Version, MSI, tree, title, solutions and desktop shortcuts move to
  `2026.12.11-wd5y` (MSI 1.12.11.0).

---

## 2026.12.8-wd5y (upstream 2026.12.8 merge)

- Merged `boydsoftprez/NereusSDR` `main` at `0ce18110d` (2026-12-08) while
  keeping every WD5Y change.
- Upstream: the QRZ lookup remembers a collapsed card (#837) across the saved
  layout, Place Free, floating windows, strips and profile switches, and an
  IMD inspector test seeds at the settled width.
- Version, MSI, tree, title, solutions and desktop shortcuts move to
  `2026.12.8-wd5y` (MSI 1.12.8.0).
- Patch 1.12.8.1: custom-bar range labels no longer clip on short bars, and
  right-click an unlocked bar -> **Scale label size...** pins the pixel size
  (0 = automatic). Saved with the bar.

---

## 2026.12.7-wd5y (upstream 2026.12.7 merge)

- Merged `boydsoftprez/NereusSDR` `main` at `00f118e2c` (2026-12-07) while
  keeping every WD5Y change.
- Upstream: waterfall first-frame texture crash fixed (#842); workspace profile
  switching reconciles once instead of once per applet and macOS limits native
  windows to the views that ask for one (#844); edge strips lay out again on
  key-down/key-up; macOS overlays stack above the native spectrum/meters;
  container preview dialog keeps its window on Linux (#743/#754).
- Rotor: other programs on this computer can aim the beam through PstRotator
  UDP commands (127.0.0.1:12000, off by default), and the serial port box is
  editable with a validated tty/cu/rfcomm path and a scrolling list
  (#846/#847, fixes #836).
- Kept: main-panel pallets, Minimum Set/Reset, AmpView persistence, compact
  PureSignal, Output Spectrum toggle/compact panel, locked edge dividers,
  session VFO lock, stable legacy item drags, strip-docked geometry, and
  persisted group child widths.
- Version, MSI, tree, title, solutions and desktop shortcuts move to
  `2026.12.7-wd5y` (MSI 1.12.7.1).

---

## 2026.12.6-wd5y (upstream 2026.12.6 merge)

- Merged `boydsoftprez/NereusSDR` `main` at `0184c3fa6` (display pixel
  decimation, View band-edge switches, PSK Reporter default server, Linux
  portal file dialogs, tests/website) while keeping every WD5Y change.
- Main-panel pallets: horizontal panels fill width and scale children with
  height (AmpView included); vertical panels fill height and scale with width.
- Container Settings Minimum: orientation-aware **Set to current size** and
  **Reset (free)**, persisted in the workspace.
- AmpView stays attached to its group across restarts and Container Settings
  applies; the compact PureSignal keeps the correction threshold bar and moves
  the action buttons behind **Settings...**.
- VFO lock is session-only, the VFO flag follows the model lock, and memory
  recall releases the lock and tunes; the red banner explains it.
- Output Spectrum toggles only its helper and re-flows the remaining group.

---

## 2026.12.4 (maintenance on 2026.12.3)

- **Waterfall colour-map row cache.** `pushWaterfallRow()` resolves the row's
  effective levels, palette stops and custom LUT once per row instead of once
  per display pixel. The waterfall and trace are visually unchanged. The
  GUI-thread CPU cost of the live display fell; total process CPU stayed
  within measurement noise.
- No feature, settings, DSP, radio or container changes. The WD5Y additions
  from 2026.12.3 are unchanged.

---

## 2026.12.3 (upstream 2026.12.0 merge)

- Merged upstream **2026.12.0** into the WD5Y tree: recordings, the voice
  keyer, the Digital Spectrum Recorder, the receive leveler (RXL), the faster
  launch/splash, the lighter Windows display work and the remote-window,
  Roundtable, hot-key and band-stack changes.
- Kept the WD5Y additions: WaveNode and HF-Auto (helper safety, Output
  Spectrum, Celsius/Fahrenheit, persisted endpoints), Anvelina Pro 3
  PureSignal/Rx Bypass, Audio Chain, TX/RX EQ and CFC, the stage guards, Power
  hold and the Thetis container model.
- Restored upstream session/media/roundtable/hot-key pieces that the 11.29
  commit had reverted, and the recording-player owner-mix API in
  `AudioEngine`.
- Windows build: both FFTW import libraries (double and float) are generated
  from their `.def` files. GPU meters stay on the CPU path on Windows
  (`NEREUS_METER_GPU` off) for AMD stability; the spectrum and waterfall stay
  on the GPU. An opt-in GPU-meter build is a follow-up.
- The WD5Y-only file audit remains 64/64.

---

## Pull request summary (copy/paste)

**Suggested title:** WD5Y 2026.11.21: WDSP 2.11, TX/RX EQ and CFC display,
WaveNode helper safety and Output Spectrum

**Summary**

- Move the DSP base to WDSP 2.11, including the xPA/PureSignal P-TU work and
  Fixed Tune.
- Add TX stage badges (leveler, EQ, CFC, ALC) and RX EQ BOOST/LVL badges.
- Give the TX/RX EQ panels Follow filter edges and a live floor.
- Bring the same display controls to the CFC panel, plus a compression scale
  and a live time-domain TX waveform; fix the manual Range being overwritten
  at startup.
- Restore Anvelina Pro 3 PureSignal BYPS feedback and apply Rx Bypass on Tx
  Auto at connect.
- Add Thetis OC matrix import and per-radio persistence fixes.
- Keep WaveNode meter bindings across helper toggles and restarts, show both
  Celsius and Fahrenheit, and persist the helper endpoint GUIDs.
- Add the WaveNode **Output-Spectrum** panel behind a centred, checkable
  button: either input, FFT in dBc, a Hz span (1-40 kHz), display floor
  (-100 to -40 dBc), peak-frequency readout, sampling range, averaging, peak
  hold, pause, two-tone demo and a 20-100 ksps rate trim. It keeps running
  with the amplifier off.
- Ship the licence notice and third-party notices with the installer, and add
  consolidated credits.

**Verification**

- Release MSVC x64 builds: 0 errors / 0 warnings (full and base trees).
- Clean clone: builds with DFNR off and on.
- CFC: Follow rescales the 1â€“10 points to the filter; Follow off restores the
  manual range exactly; both survive dialog close and app restart; Comp max
  and Gain scales persist; waveform and spectrum show with Show audio.
- ADC overload: two brief hardware clips in a session, no sustained red, no
  automatic attenuation change.

**Notes**

- The earlier Thetis Collapsed/Pana-View, VFO display and helper work predates
  this branch; see Part 1 and Part 2 below.
- The private base edition removes the HF-Auto program/helper/container/UI;
  WaveNode stays optional.
- MSI artifacts from before the final CFC commits must be rebuilt before an
  install from MSI.

---

## Timeline at a glance

| Date | Repository / tree | What happened |
|---|---|---|
| 2023-01-14 | `WD5Y/Thetis` | First WD5Y Thetis additions |
| 2023â€“2026 | `WD5Y/Thetis` | 55 commits: Collapsed/Pana-View, VFO displays, Andromeda, meters, PTT/OC safety, amp limits, memory, tuner buttons, licence/notices |
| ~2026-10 | Nereus working trees | WD5Y Nereus work begins; `Nereus-10.0`/`5.2` snapshots on 2026-10-08 |
| 2026-11-07/19 | Nereus 11.7â€“11.11 | In-use snapshots and the 11.10/11.11 hand-off trees |
| 2026-11-09/10 | `HFAuto_MMIO` | Standalone HF-Auto tuner frontend and controller proxy |
| 2026-11-10/11 | Hand-off package | `HFAuto-Nereus-handoff-2026-11-10`: helper + Nereus integration source, config, MSI, manifest |
| 2026-11-21/22 | Nereus git history | WDSP 2.11, TX/RX EQ and CFC display, WaveNode helper safety, Anvelina PureSignal, OC matrix, installer/licences |
| 2026-11-22 | `WD5Y/Thetis` | Third-party notices and licence files in the Thetis installer |
| 2026-11-23 | Nereus | WaveNode **Output-Spectrum** panel, fast-sample forwarding and the span/floor/peak/rate tuning controls |
| 2026-11-25 | Nereus | TX/N shows the transmit trace/waterfall (DUP lifted before the switch, MON untouched); Output Spectrum Hold, WAITING ON TX receive view, first-TX guards |
| 2026-11-26 | Nereus | EQ/CFC live-audio **Hold** with adjustable decay; overlays read the channel DSP rate (48 kHz RX, 96 kHz TX) with an 8-192 kHz clamp |
| 2026-11-26 | Nereus | TX REC/PLAY: PLAY checkable, engine speaker path, newest-clip fallback, REC then PLAY finalizes |
| 2026-11-26 | Nereus | Output-Spectrum: key-up/marker rejection, mode-aware view (AM/CW centred, USB/LSB one-sided), UDP re-arm |
| 2026-11-27 | Nereus | Audio Chain inspector (RX/TX STG), real TX EQ/leveler/CFC/comp meters, VAX TX gain, TX DEXP audio, measurement procedure |
| 2026-11-27 | Nereus | RX stage probes (true dBFS), AGC-T -100 dBm default/migration, Auto AGC-T applied and persistent |
| 2026-11-27 | Nereus | Auto AGC-T 20 dB trim + 2 dB/1 s hysteresis; RX EQ pre/post-AGC and NR placement selectors with Reset |
| 2026-11-27 | Nereus | Auto AGC-T single writer, 4096-referred floor + adjustable CAL, live AGC-T/RF ptbs locked while AUTO is on |
| 2026-11-27 | Nereus | Click or right-click the live NF/CAL/offset line to open Setup → AGC/ALC |
| 2026-11-27 | Nereus | Master volume ships at 50% (Thetis Master AF 50); saved levels unchanged |
| 2026-11-28 | Nereus | TX stage display: GR labels, PROC/COMP stage and CLIP flag |
| 2026-11-28 | Nereus | TX drive guard: mic-referenced input ALC + output safety, toggle in TX STG |
| 2026-11-28 | Nereus | RX audio guard: EQ-preamp trim with adjustable attack/release and Test/Reset in RX STG; TX drive guard gets the same presets |
| 2026-11-28 | Nereus | TX/N guard release: silence in TX audio check counts as clean, so the trim backs down to gray |
| 2026-11-28 | Nereus | Merge jjboyd's screen/thread performance branch (`6916e9dc8`) into 2026.11.28; all WD5Y additions preserved |
| 2026-11-28 | Nereus | Release 2026.11.28: Boyd screen/thread performance merge, WD5Y guards/audio chain re-verified |
| 2026-11-28 | Nereus | Stable 2026.11.28 ships CPU-render spectrum/waterfall: the GPU path (`NEREUS_GPU_SPECTRUM` / `NEREUS_GPU_METERS`) faults in `amdxx64.dll` on AMD Adrenalin 26.11.2 and is dormant on Windows |
| 2026-11-28 | Nereus | GPU-enabled test MSI and a ready-to-submit Qt/AMD QRhiWidget crash report (`docs/QTBUG-2026.11.28-AMD-QRhiWidget-crash.md`) produced for re-testing after a driver or Qt update |
| 2026-11-29 | Nereus | Console shows CPU% and GPU% side by side; General Options adds a System usage window listing per-process CPU and GPU |
| 2026-11-29 | Nereus | AMD GPU path fixed by priming the first GPU frame: spectrum/waterfall, meters and filter strip run on the GPU; texture-painted instruments stay on the CPU on Windows |
| 2026-11-29 | Nereus | Retune clicks removed by a 120 ms click-free audio fade around each frequency change; the panadapter still recentres and scrolls normally |
| 2026-11-29 | Nereus | TX stage guards: EQ/CFC/COMP watch their **average** stage meter; ALC and leveler guards removed; the drive guard becomes a clip-only safety |
| 2026-11-29 | Nereus | RX defaults: EQ guard off, panel/output DAC guard on; the **PNL** badge reads continuously whether the guard is on or off |
| 2026-11-29 | Nereus | Power hold: RF Power target in the slider's own units, WaveNode peak/average or Anvelina PA sensor, adjustable step, opt-in bench trace |
| 2026-11-29 | Nereus | Release 2026.11.29 MSI built and verified; hashes and test totals in `RELEASE-2026.11.29.md` |

---

# Part 1 â€” Thetis additions (2023â€“2026)

The Thetis work is the origin of the display and helper concepts later carried
into Nereus. It ran in `WD5Y/Thetis` from 2023-01-14 to 2026-11-22 (55 WD5Y
commits). Several commits explicitly fold in Richard "Richie" Samphire's
(MW0LGE) latest work, and the upstream changes they carry include work by Rick
Koch (N1GP), Laurence Barker (G8NJJ), Steve's `database.cs`, and the wider
Thetis team. See **Attribution** below.

## 1.1 Collapsed View and Pana-View

The largest body of work: a compact operating view alongside the expanded
console.

- **2023-01/02** â€” first additions (`f5ce61b`, `00a3de2`): AmpView startup
  selection on the PureSignal form; drive, AF and AGC values in collapsed
  popups; keyboard VFO-B transmit option; VAC buffer toggle at startup to stop
  over/under-flow runaways.
- **2023-04/05** â€” menu relocation and hide option, less clutter for the new
  metering (`f404f89`, `5efe3e7`, `f0e6537`); Appearance â†’ Meter & Collapsed
  tabs to hide/show the new meters, with correct start state.
- **2023-09** â€” VFO A/B text views in the Collapsed forms (`9bac6bd`,
  `eb7273d`, `e6cec9e`): the large VFO digit readouts are no longer chopped
  off, and the Mute labels stop covering the VFO data. This is the "VFO
  scrolling digits" display work.
- **2024-04** â€” Tune label and scrollbar in the Collapsed display; Tune
  push-to-button in the collapsed Top Controls (`f21bbb3`, `9778241`).
- **2024-08/09** â€” setup-menu hide, new Collapsed View, Pana-View menu item,
  and an always-visible status strip on Pana-View (`927aae7`, `0d89728`,
  `a799c27`, `45a1236`).
- **2024-10/11** â€” menu-strip changes and the corrected attenuation display on
  the Collapsed view (`4b7586b`, `e49d758`, `6b013a3`).
- **2025** â€” memory/power recall fixes and Pana-View top-view controls
  (`2418a9e`); streamlined Collapsed view with selectable operating panels and
  tuner "u"/"c" selections (`36a13d0`, `065ea53`, `9d01a1e`, `812833e`).
- **2026-06** â€” latest Collapsed/Pana-View additions (`7c44779`).

## 1.2 Andromeda display and sliders (2023)

- Andromeda display changes and mode-form positioning (`e4325a4`, `f2c57d2`,
  `54f3e06`), including the fix for the collapsedâ†’expanded hang.
- SliderForm (Gain tab), squelch track-bar scaling, sub-receiver and Auto AGC
  links, and button-bar cleanup (`1bce2ab`, `44405fc`, `e5708af`, `55226b3`,
  `e8c645a`).

## 1.3 Meters, audio and setup options

- Meter start state and Appearance tabs (`5efe3e7`, `f0e6537`).
- Setup â†’ Audio â†’ Options tab checkbox that links all AF controls to Master AF
  (`9d319e1`).
- N1GP Alex updates folded in (`e1a63eb`).
- G2 Saturn mic (XLR) additions (`1b9a1ae`).

## 1.4 Safety and PA limits

- **PTT-out hard limits** in Setup (`b5f3644`, 2024-02): selectable limits for
  both OC xPA and the main PTT output, enforced before the radio enters MOX.
- **Amp power limits checkbox** and settings on the PA tab (`e7c218a`, 2025-02).

## 1.5 Memory, auto-start and tuner controls

- RX1/RX2 memory headers for Auto AGC plus an "auto start at program launch"
  checkbox in Setup â†’ General â†’ Options (`286e0f9`, 2023-12).
- Memory power-by-band recall fix and Pana-View top controls (`2418a9e`,
  2025-01).
- Split Tune button and MFJ-998-style tuner operation (`8126539`,
  `36a13d0`, 2025).

## 1.6 Notes and licence files

- Running notes commits (`6a3d72d`, `bcbc8e3`, 2024-02).
- `Third_Party_Notices.md` and licence inventory for the Thetis solution
  (`1a046c8`, 2026-11-22).
- WiX installer now places `Third_Party_Notices.md`, `LICENSE` and
  `LICENSE-DUAL-LICENSING` in the Thetis install folder (`66282e9`,
  2026-11-22).

---

# Part 2 â€” Hand-offs into Nereus (2026-11)

## 2.1 HF-Auto MMIO helper

An independent Windows frontend for the Palstar HF-AUTO tuner, built in the
same spirit as the WaveNode helper and used to feed Nereus's `QxG4.*` MMIO
variables.

The HF-AUTO Controller itself is ramdor's proprietary program
(<https://github.com/ramdor/HF-AUTO-Controller>) and is **not** included. The
WD5Y helper only starts it, redirects its output and republishes the values;
there is no decompilation, disassembly or code extraction.

- Visual Studio 2026 / .NET 8 WinForms.
- **Controller proxy mode:** the existing HF-AUTO Controller stays the only
  process talking to the tuner. The helper starts it minimised, redirects its
  UDP output to a private port, feeds its CAT input, and republishes the JSON
  to Nereus.
- **Simulator / capture mode:** for development and protocol capture. Direct
  tuner control is not implemented until the proprietary frame format is
  available.
- Publishes the controller's full JSON to `127.0.0.1:12050`, preserving the
  original key spellings (`LoadImpeadance`, `MissmatchLoss`,
  `OptionSetupDesciprion`).
- Kenwood-style CAT server on `127.0.0.1:13013` (`FA;`/`FB;`, 11-digit set).
- Command port `127.0.0.1:12052` for container buttons (`auto`, `manual`,
  `bypass`, `antenna`, `dummy`, `tf`, `cl`, `plus`, `minus`, `store`, `fine`,
  `hold`, `frequency`, `startup`, `setup`, `shutdown`).
- Stateful **DL** (dummy load), **Hold** last readings, active-antenna
  markers, and **Install Controllerâ€¦** for the external proprietary package
  (`ramdor/HF-AUTO-Controller`; not included).

## 2.2 HF-Auto â†’ Nereus hand-off package (2026-11-10/11)

`HFAuto-Nereus-handoff-2026-11-10` preserves the working set:

- `HANDOFF.md` â€” where things live, build instructions, ports, what changed,
  and the verification performed before shutdown.
- `source/` â€” Nereus 11.10 working tree, the HF-Auto MMIO project, and a
  generated solution.
- `config/` â€” helper config, controller config and its backup.
- `installer/` â€” the 2026.11.1 MSI built for the hand-off.
- `MANIFEST-SHA256.txt` â€” hashes for the installer, helper, Nereus sources
  and notes.

Nereus-side integration in that hand-off:

- `src/gui/HfAutoMmio.cpp/.h` â€” UDP JSON client and startup frequency
  handshake.
- `src/gui/containers/HfAutoControls.cpp/.h` â€” HF-Auto control strip.
- `src/gui/containers/ContainerWidget.cpp/.h` â€” strip placement.
- `src/gui/HelperApps.cpp` â€” install/launch helper and controller, minimised
  start, and the graceful `{"command":"shutdown"}` path.
- `src/gui/MainWindow.cpp/.h` â€” tuner-follow policy (off in Manual, restored
  in Auto) and startup sync.
- Controller config `UDPPort` is moved to the helper's private port while
  Nereus runs and restored on clean exit.

Helper-side work in the same hand-off:

- `ControllerProxyTuner.cs` â€” TF sync, startup read, hold cache, DL state,
  `ReturnLoss` numeric handling, rounded `LoadImpeadance`, graceful restore.
- `TunerStatus.cs` â€” 35 controller keys plus 7 helper additions; accepts
  `ReturnLoss` as either `"Infinity"` (idle) or a number.
- `MainForm.cs` â€” container UI mirror, tray minimise, shutdown command.
- `AppConfig.cs` â€” Hold / MinimizeToTray / StartMinimized.

The Nereus 2026.11.21 revision carried the helper integration and container
import (`ce659fe1e`). The private base edition later removed the HF-Auto
program, helper, container file and UI; WaveNode remained optional.

## 2.3 WaveNode helper

WaveNode is vendor software; its own terms apply. The Nereus integration and
display work below is WD5Y's.

- The optional WaveNode USB helper is part of the base source tree
  (`third_party/helpers`), so deploy and MSI include it (`4ad957d`).
- The container shows both **Celsius and Fahrenheit** for both sensors, with
  four bars across the bottom row (`bd0a496af`).
- Helper endpoint GUIDs persist across disable/enable, and dead helper
  container bindings are rebound at startup (`aaa740d45`). Power, SWR and
  temperature meters no longer blank after a helper toggle or restart.
- The **Output-Spectrum** button on the WaveNode container opens a movable,
  pinnable panel fed by the WN-2 fast-sample stream (1045 samples per frame,
  forwarded as `WNFS` UDP on 9390). It shows either input (Ch. 1/2), a
  5/20 kHz span centred on 0 Hz, the WN-2 sampling range, averaging, peak
  hold and a two-tone demo. The button is checked while the panel is shown;
  the panel's position, size and settings persist. It keeps displaying with
  the amplifier off, because the WN-2 input is sampled continuously.

## 2.4 VFO / Collapsed-View lineage

The Thetis Collapsed View produced the large VFO A/B digit displays and the
compact control strips later reflected in the Nereus container and applet
approach. The Thetis commits are listed in Appendix A (notably 2023-09
`9bac6bd`, `eb7273d`, `e6cec9e`, and the 2024â€“2026 Collapsed/Pana-View work).

---

# Part 3 â€” Nereus additions (2026-11-21/29)

## 3.1 WDSP 2.11 and the TX chain â€” `ce659fe1e`

- WDSP 2.11, including the xPA/PureSignal P-TU work and Fixed Tune.
- TX stage badges for **leveler, EQ, CFC and ALC**, plus **RX EQ BOOST/LVL**
  badges.
- Follow-filter-edges and live-floor support on the TX and RX EQ panels.
- Optional WaveNode/HF-Auto helper integration and container import (HF-Auto
  later removed from the private base edition).
- Windows MSI packaging and fixed export lists.

Primary areas: `third_party/wdsp`, `src/gui/applets/TxApplet.cpp`,
`src/gui/applets/TxEqDialog.cpp`, `src/gui/applets/RxEqDialog.cpp`,
`tools/thetis-dat-bridge`.

## 3.2 CFC config panel â€” `34b84210d`, `66a8b8722`

### Display controls (`34b84210d`)

- **Follow filter edges** for both CFC curves. The 1â€“10 band points rescale
  to the live TX filter passband, not just the graph axis.
- **Range** low/high while Follow is off, persisted and restored when Follow
  is switched off.
- **Gain max / Gain min** for the post-EQ gain graph.
- **Show audio** spectrum behind both graphs, with **Floor** and a measured
  **Live xx dB** floor readout.

### Compression scale, waveform and persistence (`66a8b8722`)

- **Comp max** scales the compression graph top; the bottom stays at 0 dB
  because compression amount is never negative. The grid step adapts as the
  span is zoomed.
- **TX audio Â· live waveform** strip between the two curves: a true
  time-axis trace fed from the same TX audio siphon as the spectrum.
- Fixed the manual Range being overwritten at startup: `refreshControls()`
  sampled the graph axis back into the saved Range before the Follow state
  loaded. The Range now survives dialog close and app restart, and Follow off
  restores it exactly.
- Added the `manualRangeSurvivesStartupProfileLoad` regression test.

### Persistence keys

| Key | Meaning | Default |
|---|---|---|
| `cfc/followTxFilter` | Follow the live TX filter | `false` |
| `cfc/rangeLowHz` / `cfc/rangeHighHz` | Manual range while Follow is off | `0` / `10000` |
| `cfc/compMaxDb` | Top of the compression scale (bottom fixed 0 dB) | `16` |
| `cfc/gainMaxDb` / `cfc/gainMinDb` | Post-EQ gain scale | `24` / `-24` |
| `cfc/showAudio` | Spectrum overlay and waveform strip | `false` |
| `cfc/spectrumFloorDb` | Bottom of the dBFS scale | `-80` |

## 3.3 Anvelina Pro 3 PureSignal BYPS â€” `2d4261e53`

- Send a run-only `CmdHighPriority` packet immediately after the relay change,
  then the keyed/TR packet (the BYPS relay latches on the first word).
- Do not put `_TR_Relay` (bit 27) or `_trx_status` (bit 18) in Alex0 on the
  Anvelina; Alex1 keeps the T/R status.
- Force **HPF Bypass** (Alex0 bit 12) while PureSignal runs on this board.
- Apply the saved **Rx Bypass on Tx Auto** link at connect, so the Ext 2 relay
  follows xPA without a checkbox toggle.

## 3.4 Thetis OC matrix and persistence â€” `ce659fe1e`

- Thetis OC matrix import, including per-radio identity and persistence fixes,
  so OC definitions keep their radio association and survive a reload.

## 3.5 Packaging, licensing and the base edition

- Base edition (`e63850a`): HF-Auto program/helper/container/UI removed;
  WaveNode optional; Thetis attribution and GPL notices retained; no personal
  settings, recordings or first-run seed.
- Ship `LICENSE-NOTICE` and `Third_Party_Notices.md` in the installed payload
  (`827ae81` / `9e94b5455`).
- Install `LICENSE-NOTICE` from both CMake install blocks (`db01c34` /
  `b39e2a557`).
- Add `CREDITS.md` (`8917bef`) and the consolidated `Third_Party_Notices.md`
  (`9e06852`).
- The base installer stays a local test artifact (`f8cdb11`).

## 3.6 Build reliability

- Anchor the `recordings/` ignore pattern to the repo root (`75fa23c`).
- Generate the FFTW import library without a Developer prompt (`134ac47`) and
  keep `libfftw3f-3.a` (`9d21496`).
- Drop DFNR exports when the optional library is absent (`173fab2`) and honor
  `-DENABLE_DFNR=OFF` (`a629c6a`).
- Record the clean-clone build verification, DFNR off and on (`82b3c17`).

## 3.7 WaveNode output spectrum (2026-11-23)

- **Output-Spectrum** button, centred in the WaveNode container's control
  strip, with the same checked/unchecked accent style as the other helper
  buttons. Checked opens the panel; unchecked hides it.
- The panel is a normal container: movable, dockable, pinnable, with its
  geometry and visibility saved. Its span, input, range, averaging and peak
  hold persist under `wavenode/spectrum/*`.
- Data: WaveNodeUsb forwards the WN-2's 1050-byte fast-sample frames as
  `WNFS` UDP (sequence, count, 1045 samples) on port 9390. The panel sends
  `FAST=1`, `SCOPE=1`, `CHANNEL=n` and `RANGE=n` to the helper on 9389.
- Display: FFT of the samples, shown as a spectrum centred on 0 Hz (carrier
  in the middle) in dBc. The Hz **Span** spin (1-40 kHz) sets the window and
  rescales the X axis; the **Floor** (-100 to -40 dBc) rescales the Y axis;
  a **Peak xx kHz** readout names the strongest tone. Also input (Ch. 1/2),
  WN-2 sampling range (High 0-10 W, Med 0-150 W, Low 0-2400 W), averaging
  (off to 16), peak hold/reset, pause, two-tone demo, and a **Rate**
  (20-100 ksps, default 40) trim for the frequency axis.
- Continuous with the amplifier off: the WN-2 input is sampled regardless
  of amplifier state, so the panel keeps showing the exciter/through signal.
- The helper's host control packet now carries the high-speed channel,
  sampling range and scope-page bit; previously these were hard-coded to
  sensor 1, lower 8 bits, scope hidden.

---

## 3.8 Stage guards and Power hold (2026-11-29)

- **TX stage guards use the average meter.** EQ, CFC/PROC and COMP each trim
  only their own gain when that stage's average level reaches its ceiling.
  Peak was the wrong input: speech peaks and a compressor's controlled peaks
  sit near full scale continuously, so a peak guard trimmed average power
  without ever lowering the peak it watched.
- **ALC and leveler are not guardable.** They set their own level; trimming
  their gain makes them work harder instead of lowering a regulated peak.
  Their rows are removed and a stale enabled setting is ignored.
- **The TX drive guard is a clip guard.** It trims only when the mic peak is
  within 3 dB of digital clip, or the output/ALC is genuinely overloaded.
  Normal speech peaks no longer walk the input down.
- **RX defaults.** The EQ-preamp guard starts off; the panel/output guard
  starts on as DAC protection. The **PNL** badge reads continuously, like the
  TX stage badges, and adds `/trim` only while the guard is correcting.
- **Power hold.** A slow post-chain gain trim holds the RF Power setting from
  a selected sensor: WaveNode peak (`fwdpwr1`), WaveNode average
  (`fwdpwravg1`), or the radio's own PA forward power (Anvelina TX output).
  The target follows the slider's units (watts, 0-100 share, or HL2 dB) and a
  relative row is converted with the band's PA max or the radio's rating.
  One correction step every 100 ms to 5 s, by 0.1 to 3 dB (defaults 500 ms and
  0.3 dB); maximum correction 6 dB. Saved power and drive are never changed.
- **Bench trace is opt-in.** A CSV beside the settings file records target,
  measured, trims, guard states and the mic/output/ALC levels while Power
  hold is keyed. Off writes nothing.
- **Verification.** `tst_stage_guard` 7/7, `tst_power_servo` 11/11, TX EQ
  17/17, CFC/CPDR 50/50, leveler/ALC 22/22, audio-engine 9/9, 17/17, 9/9 and
  7/7. Clean install; installed hashes match the build.

## Where the work lives

| Location | Contents |
|---|---|
| `WD5Y/Thetis` (public) | 55 WD5Y commits, 2023-01-14 â†’ 2026-11-22 |
| `wd5y/2026.11.21` (local PR tree) | 11 Nereus feature/fix commits on upstream `e56b3b44c`; PR #814 closed, not pushed |
| `WD5Y/Nereus_Base` (private, pushed) | base edition, helper source, build fixes, credits/notices, installers, feature mirrors |
| `WD5Y/NereusSDR` (public fork) | main only; not used for this work |
| Desktop hand-off tree | `Thetis_Wavenode_ThetisTunnel_HF-Auto_WD5Y-In_Use`, including `HFAuto-Nereus-handoff-2026-11-10` and the 11.7â€“11.11 Nereus snapshots |

---

# Attribution

This work builds directly on other people's projects. The authoritative record
is in the Nereus source trees: `CREDITS.md` and `LICENSE-NOTICE` in the base
edition, and `Third_Party_Notices.md`, `LICENSE-DUAL-LICENSING`,
`docs/attribution/` and `packaging/third-party-licenses/` in the working tree.
The short form:

## NereusSDR

- **J.J. Boyd (KG4VCF)** â€” C++20 / Qt 6 port, packaging and CI (the upstream
  baseline for this work).
- **Brian Sutton (W4KZO / funsutton)** â€” receiver state, tuning, clock and
  interface contributions.
- **Joe (WD5Y)** â€” Thetis interface refinements and fixes; maintenance of the
  Nereus_Base edition.

## Thetis / PowerSDR

- **Richard "Richie" Samphire (MW0LGE)** â€” Thetis lead maintainer; many of the
  Thetis commits above integrate his latest work.
- **Warren Pratt (NR0V)** â€” WDSP and many other contributions.
- **Bryan Rambo (W4WMT)** â€” resampler, VAC and cmASIO.
- **Doug Wigley (W5WC)** â€” interface, ChannelMaster and the Thetis name.
- **Reid Campbell (MI0BOT)** â€” Hermes Lite 2 integration and ChannelMaster
  variants.
- **Laurence Barker (G8NJJ)** â€” G2, Andromeda and radio protocols.
- **Rick Koch (N1GP)** â€” firmware-related changes.
- **Chris Codella (W2PA)** â€” QSK and MIDI.
- **Andrew (M0YGG)** â€” MIDI and other features.
- **Phil Harman (VK6APH)** â€” firmware and protocols.
- **Bill (KD5TFD)** â€” early Protocol 1 implementation.
- **Joe (K5SO)** â€” diversity reception and firmware.
- **Dave (WA8YWQ), Darrin (KE9NS), Scott (WU2O), Gary (NC3Z), Ernst (OE3IDE),
  Rob (W1AEX), Sigi (DH1KLM)** â€” contributions, skins, interface work and
  testing.
- **Steve** â€” the `database.cs` fold-in named in the 2023 Thetis log.
- **FlexRadio Systems and the PowerSDR lineage.**

## WDSP / DttSP

- **Frank Brickle (AB2KT)** and **Bob McGwier (N4HY)** â€” original DttSP DSP
  engine.
- **Warren Pratt (NR0V)** â€” DttSP to WDSP evolution and current WDSP.
- **John Melton (G0ORX)** â€” Linux port and cross-platform shims.

## AetherSDR

- **Jeremy Fielder (KK7GWY / ten9876)** â€” architecture, Qt 6 patterns and GPU
  rendering.

## Helpers

- **HF-AUTO Controller** â€” ramdor
  (<https://github.com/ramdor/HF-AUTO-Controller>), proprietary, not included.
  The WD5Y helper proxies it only.
- **WaveNode USB helper** â€” vendor software; its own terms apply. The Nereus
  integration, container display and endpoint-binding work are WD5Y's.

## Licences

- NereusSDR as a whole is GPLv3. Thetis-derived and other upstream-derived
  files keep their GPL-2.0-or-later grants; see `LICENSE-NOTICE`.
- Richard Samphire's dual-licensing reservation for his own contributions is
  reproduced in `LICENSE-DUAL-LICENSING`.
- Bundled third-party components keep their own licences; see
  `packaging/third-party-licenses/`.
- No endorsement by any upstream author, vendor or project named above is
  implied.

---

## Keeping this file current

Regenerate the Nereus feature list:

```powershell
git -C <PR tree> log --reverse --format="%h|%ad|%s" --date=short upstream/main..HEAD
```

Regenerate the base list:

```powershell
git -C <base tree> log --reverse --format="%h|%ad|%s" --date=short
```

Regenerate the Thetis list:

```powershell
git -C <Thetis tree> log --all --author="WD5Y" --author="joetorrey" --reverse --format="%h|%ad|%s" --date=short
```

When a change lands, add it to the matching part above and to the appendix.

---

## Notes and caveats

- The MSI artifacts built before the last two CFC commits do not carry them.
  Rebuild the installer before reinstalling from MSI.
- The CFC controls were bench-verified for persistence and rescaling; the full
  automated test suite was not run for the final commit (the new regression
  test is in place).
- The ADC0 overload indication is informational. Auto-ATT (Classic) only
  changes attenuation after sustained red overload, so brief static-crash
  blips do not move the operator's ATT setting.
- The HF-Auto Controller is proprietary and is not included in any tree. Only
  the WD5Y helper and the Nereus integration are part of this work.

---

# Appendix A â€” Thetis commits (oldest first)

| Commit | Date | Subject |
|---|---|---|
| `f5ce61b` | 2023-01-14 | WD5Y-Thetis_Additions |
| `00a3de2` | 2023-02-19 | WD5Y_Additions |
| `f404f89` | 2023-04-29 | WD5Y-Updates |
| `5efe3e7` | 2023-05-21 | More Additions - May 2023 |
| `f0e6537` | 2023-05-21 | Fixed Meters Coming Up From Start - Correct. |
| `f23e8b0` | 2023-05-24 | Added Steve's Folders, Information |
| `9d319e1` | 2023-07-02 | Update - Richie's Latest / Additions |
| `98a8ba4` | 2023-07-09 | Latest Updates @ 2.10 |
| `c2fb3ab` | 2023-07-10 | Update ReadMe.md |
| `e4325a4` | 2023-08-06 | Additional Andromeda Display Changes |
| `f2c57d2` | 2023-08-08 | Corrected Andromeda Mode Form Positioning |
| `54f3e06` | 2023-08-17 | Andromeda - Mode Settings Form closes when going to Expanded |
| `1b9a1ae` | 2023-08-26 | Added LaurenceBarker Additions - G2 Saturn |
| `33cdf00` | 2023-08-27 | Fixed Collapsedâ†’Expanded hang / locked screen |
| `9bac6bd` | 2023-09-03 | Corrected VFOA & VFOB Text Views In Collapsed Forms |
| `eb7273d` | 2023-09-04 | Fixed Mute Label From Blocking Collapsed View Data |
| `e6cec9e` | 2023-09-13 | Additional Cleanup of VFOA & B Display |
| `7a6e669` | 2023-09-24 | Additional Work |
| `4fe2ff2` | 2023-09-24 | Folded Steve's database.cs into 2.10.1 |
| `0c635c0` | 2023-09-30 | More Updates & Andromeda Cleanup |
| `81f5684` | 2023-09-30 | Additions / Updates |
| `281c768` | 2023-10-01 | Latest Additions Added From Ritchie |
| `6cca149` | 2023-10-01 | Added Ritchie's Master Latest |
| `aaac336` | 2023-10-01 | Update display.cs |
| `04898b5` | 2023-11-19 | Latest Richie's Version with Added Andromeda Work |
| `1bce2ab` | 2023-12-03 | Andromeda Additions |
| `44405fc` | 2023-12-04 | Andromeda Squelch Track-Bar Correction |
| `e5708af` | 2023-12-05 | Fixed Andromeda SliderForm Links |
| `55226b3` | 2023-12-06 | SliderForm - Andromeda |
| `e8c645a` | 2023-12-10 | Ritchie's Squelch - Andromeda button bar update |
| `286e0f9` | 2023-12-11 | Two memory headers & auto-start at launch |
| `4e3bc4b` | 2023-12-23 | Ritchie's Updates |
| `b5f3644` | 2024-02-18 | Additions (PTT-out hard limits) |
| `6a3d72d` | 2024-02-23 | Thetis-WD5Y_Notes |
| `bcbc8e3` | 2024-02-23 | WD5Y-Notes |
| `e1a63eb` | 2024-03-02 | N1GP Updates |
| `f21bbb3` | 2024-04-13 | Additional Collapsed Display |
| `9778241` | 2024-04-20 | Collapsed Top Controls addition |
| `927aae7` | 2024-08-10 | Ritchie's Updates with WD5Y Collapsed View Changes |
| `0d89728` | 2024-09-22 | New Collapsed View |
| `a799c27` | 2024-09-28 | Pana-View Additional Menu Item |
| `45a1236` | 2024-09-29 | Status Strip Shown on Pana-View |
| `4b7586b` | 2024-10-26 | Additional Menu-Strip Changes |
| `e49d758` | 2024-11-05 | Corrected Attenuation Display on Collapsed view |
| `6b013a3` | 2024-11-17 | Latest Pana-View (Collapsed) View Updates |
| `2418a9e` | 2025-01-04 | Additional Changes - Memory & PanaView |
| `e7c218a` | 2025-02-02 | Added Amp PWR Limits ChkBox |
| `8126539` | 2025-03-30 | Additional Changes (split Tune) |
| `36a13d0` | 2025-05-20 | Many changes to Collapsed view |
| `065ea53` | 2025-06-29 | Some items cleaned up on Collapsed view |
| `9d01a1e` | 2025-08-17 | Additions to Collapsed View |
| `812833e` | 2025-11-23 | Additional Updates |
| `7c44779` | 2026-06-05 | Latest Changes / Additions (Collapsed View - Pana-View) |
| `1a046c8` | 2026-11-22 | Add third-party notices and licence inventory |
| `66282e9` | 2026-11-22 | Install third-party notices and licence files with Thetis |

---

# Appendix B â€” Nereus feature branches `wd5y/2026.11.21` to `2026.11.29`

| Commit | Date | Subject |
|---|---|---|
| `ce659fe1e` | 2026-11-21 | WD5Y 2026.11.21: WDSP 2.11, OC persistence, TX/RX EQ badges |
| `2d4261e53` | 2026-11-21 | Restore Anvelina Pro 3 PureSignal BYPS feedback |
| `bd0a496af` | 2026-11-22 | Show Celsius and Fahrenheit temperatures in the WaveNode container |
| `9e94b5455` | 2026-11-22 | Ship the licence notice and third-party notices in the installer |
| `b39e2a557` | 2026-11-22 | Install the licence notice with the other licence files |
| `aaa740d45` | 2026-11-22 | Keep helper meter bindings across endpoint recreation |
| `34b84210d` | 2026-11-22 | Add EQ display controls to the CFC panel |
| `66a8b8722` | 2026-11-22 | Add CFC compression scale and TX waveform; fix range persistence |
| `05fcdb2af` | 2026-11-23 | Add WaveNode output spectrum panel and fast-sample forwarding |
| `95c144c44` | 2026-11-23 | Add output-spectrum tuning controls |
| `03cc125d0` | 2026-11-25 | Fix TX/N transmit display; add output-spectrum hold and waiting view |
| `df63f5a61` | 2026-11-26 | Add EQ/CFC audio hold and channel-rate-safe overlays |
| `d74432ab9` | 2026-11-26 | Release PLAY from a stuck WDM sink |
| `6db4209b8` | 2026-11-26 | Play TX audio through the engine speaker path |
| `ad1f432fe` | 2026-11-26 | Keep the last TX clip playable across restarts |
| `0298a8b18` | 2026-11-26 | Keep the output-spectrum key-up burst out of Hold |
| `90a1d6864` | 2026-11-26 | Add the mode-aware output-spectrum view and keep its stream alive |
| `fb3414180` | 2026-11-26 | Sync the final output-spectrum source |

---

# Appendix C â€” Base tree `WD5Y/Nereus_Base`

| Commit | Date | Subject |
|---|---|---|
| `e63850a` | 2026-11-21 | NereusSDR 2026.11.21 base edition |
| `4ad957d` | 2026-11-21 | Include the optional WaveNode USB helper |
| `75fa23c` | 2026-11-21 | Fix ignore rules so a clean clone includes all sources |
| `134ac47` | 2026-11-21 | Generate the FFTW import library outside a Developer prompt |
| `9d21496` | 2026-11-21 | Keep the float FFTW archive when generating the import library |
| `f8cdb11` | 2026-11-21 | Clarify that the base installer stays local |
| `173fab2` | 2026-11-21 | Do not export DFNR core symbols when DFNR is disabled |
| `a629c6a` | 2026-11-21 | Detect optional DFNR from its library at export-list time |
| `82b3c17` | 2026-11-21 | Record the clean-clone build verification |
| `e717719` | 2026-11-21 | Restore Anvelina Pro 3 PureSignal BYPS feedback |
| `0924635` | 2026-11-22 | Show Celsius and Fahrenheit temperatures in the WaveNode container |
| `49d4776` | 2026-11-22 | Record the rebuilt base installer hash |
| `8917bef` | 2026-11-22 | Add consolidated credits and license record |
| `9e06852` | 2026-11-22 | Add consolidated third-party notices |
| `827ae81` | 2026-11-22 | Ship the licence notice and third-party notices in the installer |
| `db01c34` | 2026-11-22 | Install the licence notice with the other licence files |
| `df3a598` | 2026-11-22 | Keep helper meter bindings across endpoint recreation |
| `d8a0c73` | 2026-11-22 | Document helper endpoint binding safety |
| `ee03206` | 2026-11-22 | Add EQ display controls to the CFC panel |
| `1d0221f` | 2026-11-22 | Add CFC compression scale and TX waveform; fix range persistence |
| `e1f9d22` | 2026-11-23 | Add WaveNode output spectrum panel and fast-sample forwarding |
| `c2188a2` | 2026-11-23 | Bump to 2026.11.23 and finish output-spectrum tuning |
| `5ec93fa` | 2026-11-25 | Release 2026.11.25: TX/N transmit display and output-spectrum hold |
| `15535fe` | 2026-11-26 | Release 2026.11.26: EQ/CFC audio hold and rate-safe overlays |
| `312b0bf` | 2026-11-26 | Play TX audio through the engine and keep the last clip |
| `3d4e22f` | 2026-11-26 | Output spectrum: mode view, key-up guard and UDP re-arm |
| `839384d` | 2026-11-27 | Release 2026.11.27: audio chain inspector and audio-path fixes |
| `00a989dd2` | 2026-11-27 | Add the audio chain inspector and audio-path fixes |
| `0a032a1` | 2026-11-27 | Add RX stage probes, fix AGC-T and apply Auto AGC |
| `62cf72b2f` | 2026-11-27 | Add RX stage probes, fix AGC-T and apply Auto AGC (PR) |
| `4632777` | 2026-11-27 | Refresh the AGC top and damp its console display |
| `6f276c33d` | 2026-11-27 | Refresh the AGC top and damp its console display (PR) |
| `6436d49` | 2026-11-27 | Delay the AUTO AGC tick until the UI and radio are up |
| `3d024c3ee` | 2026-11-27 | Delay the AUTO AGC tick until the UI and radio are up (PR) |
| `525ea8b` | 2026-11-27 | Add Auto AGC-T hysteresis and RX stage placement |
| `c4b38d110` | 2026-11-27 | Add Auto AGC-T hysteresis and RX stage placement (PR) |
| `21176ae` | 2026-11-27 | Track the applied RX EQ placement |
| `6b9582b3f` | 2026-11-27 | Track the applied RX EQ placement (PR) |
| `83681be` | 2026-11-27 | Show the full pre/post-AGC notation in the NR chain row |
| `4c47f5b58` | 2026-11-27 | Show the full pre/post-AGC notation in the NR chain row (PR) |
| `b1205c4` | 2026-11-27 | Stabilize Auto AGC-T and add the floor calibration |
| `3a4bae348` | 2026-11-27 | Stabilize Auto AGC-T and add the floor calibration (PR) |
| `5dfb660` | 2026-11-27 | Open AGC/ALC setup from the live AGC line |
| `3a258c276` | 2026-11-27 | Open AGC/ALC setup from the live AGC line (PR) |
| `722b009` | 2026-11-27 | Ship master volume at 50 percent |
| `c094391e7` | 2026-11-27 | Ship master volume at 50 percent (PR) |
| `7f87170` | 2026-11-28 | Add TX stage display and drive guard |
| `c0f592a74` | 2026-11-28 | Add TX stage display and drive guard (PR) |
| `cdac94899` | 2026-11-28 | Add RX audio guard and TX guard pill |
| `9f65d766c` | 2026-11-28 | Add RX audio guard and TX guard pill (PR) |
| `02f60631b` | 2026-11-28 | Add selectable guard attack and release |
| `2537ee047` | 2026-11-28 | Add selectable guard attack and release (PR) |
| `7489f12d2` | 2026-11-28 | Release the TX guard in TX/N silence |
| `5ea8d2951` | 2026-11-28 | Release the TX guard in TX/N silence (PR) |
| `bfb2821f6` | 2026-11-28 | Merge Boyd screen/thread performance branch into 2026.11.28 |
| `27f262c5d` | 2026-11-28 | Bump to 2026.11.28 |
| `955035566` | 2026-11-28 | Bring Roundtable tag layout to the perf baseline |
| `87c1029e8` | 2026-11-28 | Align Roundtable tests with the perf inspector API |
| `59e1a3caf` | 2026-11-28 | Integrate the perf spectrum, Roundtable, S-meter and container APIs |
| `cdd41f047` | 2026-11-29 | Add WaveNode Power Hold servo and TX Audio Chain control |
| `2004b0c8d` | 2026-11-29 | Power hold: follow RF Power units, choose sensor, tune step speed |
| `d668ca3ba` | 2026-11-29 | Stop guard over-trimming: average stage meters, clip-only drive guard |
| `d30f578c0` | 2026-11-29 | Remove ALC/leveler stage guards; make Power Hold trace opt-in |
| `60b02833a` | 2026-11-29 | RX: panel badge reads continuously; EQ guard off, panel DAC guard on by default |
| `4661b6d6a` | 2026-11-29 | Docs: add 2026.11.29 changelog |

---

# Appendix D â€” HF-Auto hand-off contents

`HFAuto-Nereus-handoff-2026-11-10`

| Path | Contents |
|---|---|
| `HANDOFF.md` | Paths, build steps, ports, changes, verification, 11-11 additions |
| `source/NereusSDR/` | Nereus 11.10 working tree with the HF-Auto integration |
| `source/HFAuto_MMIO/` | Standalone helper project and publish output |
| `source/build-solution/` | Generated `NereusSDR.sln` and the slnxâ†’sln script |
| `config/` | Helper config, controller config and backup |
| `installer/` | `NereusSDR-2026.11.1-Windows-x64.msi` |
| `MANIFEST-SHA256.txt` | SHA-256 for the payload and key sources |
