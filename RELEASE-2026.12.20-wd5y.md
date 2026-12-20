# NereusSDR 2026.12.20 — WD5Y Nereus overlay

This release upgrades the WD5Y 2026.12.19 tree to Dr. Warren Pratt's
**WDSP 2.2.0** (version 220, release 2026-12-15) while keeping the complete
WD5Y overlay and all WD5Y behaviour. Every custom WD5Y/Nereus WDSP hook was
re-ported onto the 2.2.0 source, and the tree is packaged as the Windows MSI,
portable ZIP and existing local install. The published `wd5y-2026.12.19`
release, tag and branch are unchanged.

## WDSP 2.2.0 upgrade

The vendored `third_party/wdsp/src` tree is now the official WDSP 2.2.0
`Source` release. Its headline improvements are included:

- **Adaptive/Automatic Nulling for Diversity Reception** — the new
  `anull.c`/`anull.h` engine and its multiple nulling modes are compiled into
  the WDSP library (available to consumers of the WDSP EXT API; the existing
  Nereus Diversity controls are unchanged).
- **PureSignal optimization** — calibration handling is more resilient to
  hardware glitches and changes in operating conditions.
- **PureSignal calibration performance** — calculation is about three times
  faster.
- **Broadcast FM** — 384 kHz operation and improved performance.
- **Half-band Resampler** — increased functionality and usage across the
  receive and transmit chains.
- **Parameter checking and return information** — WDSP 2.2.0 validates call
  parameters extensively and returns status/error information (lifecycle
  setters such as `OpenChannel`, `CloseChannel`, `SetChannelState` and rate or
  buffer setters now return `int`; Nereus's `wdsp_api.h` declarations follow
  the new ABI).
- **Same-source Windows/Linux/macOS portability** — the new
  `wdsp_platform.h`/`wdsp_platform_posix.c`/platform layer replaces the old
  per-platform shims in the upstream build.
- **WDSP Reference Manual** — Appendices E (Noise Reduction), F (Building
  WDSP for Windows, Linux, and macOS) and G (Release Notes) accompany 2.2.0.

## WD5Y and Nereus compatibility retained

- **Noise reduction.** Retained NR3 (RNNR) and NR4 (SBNR) stages, NNR runtime
  limit and status/diagnostic adapter, NNR bypass/bandpass scheduling, and the
  slow-NR call timer remain in `RXA.c`, `nnr.c`, `nnr.h` and `nnr_compat.h`.
- **PureSignal 3.** Retained the PS3 lifecycle and cancellation ABI
  (`calcc.c`, `iqc.c`, `ps3_abi.h`), bounded correction display copies and
  hardened correction-file parsing (`nurbs_spline.c`), with the 2.2.0
  calibration engine underneath.
- **RX/TX audio chain.** Retained the receive EQ placement and audio-inspector
  probes/taps (`RXA.c`, `eq.c`, `siphon.c/.h`), 7-argument CFC profile with
  optional Qg/Qe and the 2048-point CFC construction default (`TXA.c`,
  `cfcomp.c`), TX EQ per-point Q (`eq.c`), NB1/NB2 float wrappers
  (`nob.c`/`nobII.c`), and the `emph`/`fmd`/`varsamp`/`shift` compatibility
  helpers.
- **Threading and I/O.** Retained the dsplock `csDSP` turn-taking redirect
  (`comm.h`, `main.c`, `dsplock.c`), worker-exit waits and drain timeout
  pending-flush wait (`channel.c`), `dexchange` ordering plus the test-only
  exchange hook (`iobuffs.c`), and caller checks. WDSP 2.2.0's own delay-line
  clamp covers the earlier WD5Y delay fix.
- **All WD5Y overlay features** from 2026.12.19 (native WaveNode/HF-Auto
  helpers and panels, RX/TX EQ, CFC, live waveforms, audio tools, PA reading
  smoothing, container/text items, station helpers, packaging) are unchanged.

## Release and documentation

- Version, display title, branch, worktree and packaging move to
  **2026.12.20-wd5y**; MSI product/display version is **1.12.20.0**.
- `WD5Y-README.md`, `CHANGELOG.md`, `overlay/` (`README.md`, `GROUPS.md`,
  `INVENTORY.md`, `UPSTREAM-PR.md`, patch series) and
  `docs/attribution/WDSP-PROVENANCE.md` record the WDSP 2.2.0 import and the
  retained Nereus extensions.
- Artifacts: `NereusSDR-2026.12.20-wd5y-Windows-x64.msi` and
  `NereusSDR-2026.12.20-wd5y-portable.zip`.

## Merge policy

- **WD5Y wins on redundancy.** Where an upstream tree duplicates a feature
  WD5Y already provides, the WD5Y implementation stays.
- **No WD5Y feature is removed** while adopting upstream changes; conflicts
  are resolved in favour of the WD5Y blocks with upstream improvements layered
  on top where compatible.
