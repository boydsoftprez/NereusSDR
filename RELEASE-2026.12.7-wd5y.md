# NereusSDR 2026.12.7-wd5y

Released 2026-12-07. Built from `wd5y/2026.12.7` (source `822421e9c`), with
upstream `boydsoftprez/NereusSDR` main merged at `00f118e2c`.

Every 2026.12.6-wd5y feature is carried over unchanged; see
`RELEASE-2026.12.6-wd5y.md` for the pallets, Minimum Set/Reset, AmpView,
PureSignal, Output Spectrum, locks, VFO lock and legacy-drag details. This
release adds the upstream work merged on 2026-12-07.

## Upstream merge

- **Waterfall first-frame crash fixed (upstream #842).** The waterfall texture
  is created at the waterfall image's size, so the first frame no longer
  recreates it and sends the recorded upload to a released D3D11 texture. This
  was the Intel driver crash on layouts whose waterfall is narrower than the
  widget (for example RagChew2).
- **Workspace profile loading (upstream #844).** A profile switch reconciles
  the workspace once instead of once per applet. On the bench a switch fell
  from roughly 4-6 s to roughly 1-2 s. macOS creates native windows only for
  the meters, spectrum and the overlays that ask for one
  (`Qt::AA_DontCreateNativeWidgetSiblings`, with `NEREUS_NATIVE_SIBLINGS=1` to
  restore Qt's default). `ProfileSwitchTrace` timings are available under
  `nereus.container.timing`.
- **Edge strips after the profile change.** Key-down and key-up lay the edge
  strips out again: a transmit-only panel alone on an edge opens its strip at
  full width, a receive-only panel leaves no empty band while transmitting,
  and a shared strip takes the right width. Meter-only panels keep the fix.
- **macOS overlays.** The pan status strip, the free-object header/resize
  corner, and the container headers, grips and drop line stay above the native
  spectrum and meters through the new `stackAboveNativeViews()` helper.
- **Container dialog (issue #743, upstream #754).** A hidden plain RHI child
  gives the container preview dialog its RHI surface from the first show, so
  adding the first meter no longer destroys and recreates the dialog's window
  inside `QDialog::exec()` on Linux (QTBUG-139109).
- **Rotor (upstream #846, #847; fixes #836).** Other programs on this computer
  can aim the rotor through PstRotator UDP commands on 127.0.0.1:12000 (off by
  default; Setup > CAT & Network > Rotor). It works with a local or remote
  Core, reports a port already in use, retries binding every 5 s, and shows a
  remote Core's refusal. The rotor serial port box is editable: pick a listed
  port or type a path; a port the scan does not list is accepted only when it
  resolves to a real tty/cu/rfcomm character device, and the whole list
  scrolls.
- **Tests and docs.** The recorder rewind test holds its own drain, the wording
  sweep knows GridTracker is a program name, the container-dialog tests run the
  real `exec()`, and the rotor plan/mockup and workspace diagnostics are in
  `docs/`.

## WD5Y behaviour kept in the merge

- Main-panel pallets and child scaling, Minimum Set/Reset, AmpView persistence,
  compact PureSignal, the Output Spectrum toggle and compact panel, locked edge
  dividers, session VFO lock with memory release.
- Legacy item dragging stays stable: a dropped text label or meter block stays
  where it is dropped, Main Panel 2 does not blank, and strip-docked panels
  keep the strip's geometry.
- Group child widths persist: a handle drag between group children is captured
  when the workspace is written and restored once on the next start, scaled to
  the pallet and validated against zero/partial splits.

## Builds

- **Release:** `build\Release\NereusSDR.exe` (packaged into the MSI).
- **Debug:** not provided. MSVC's automatic DLL-export scan exceeds the
  65,535-member link limit in Debug (LNK1189); turning auto-export off leaves
  unannotated symbols unresolved. The solution keeps the Debug configuration,
  but the supported build is Release.
- **Visual Studio solution:** `build\NereusSDR-2026.12.7-wd5y.sln` (classic) and
  `build\NereusSDR-2026.12.7-wd5y.slnx` (VS 18). The MSI project is in the
  solution but not part of the default Build; build `NereusSDR-MSI` explicitly.
- Source tree: `C:\NereusSDR-wd5y-2026.12.7`.
- Desktop shortcuts:
  - `NereusSDR 2026.12.7-wd5y` -> `C:\Program Files\NereusSDR\NereusSDR.exe`
  - `NereusSDR 2026.12.7-wd5y bin` -> the tree's `bin` folder

## Package

- `NereusSDR-2026.12.7-wd5y-Windows-x64.msi`
- Size: 227,725,312 bytes
- SHA-256: `271C84E38C5D544D6DC8F2523FABF992CD955499176B83E55EAB8DF4F7AB5DD6`
- MSI product version: 1.12.7.1. `NereusSDR --version` reports
  `NereusSDR 2026.12.7-wd5y`; the title bar reads
  `NereusSDR 2026.12.7-wd5y (12.07.26) | wd5y/2026.12.7@822421e9c`.

Installed hashes:

- `NereusSDR.exe`: `4E65EE27BB059D5F5E5103038C82FB597FFDC61DBE4A9754AB08FC70CD2857B4`
- `NereusSDRLib.dll`: `3C663175BD283EAD001BFF19386409589DE5836304084ABF3E078C1EDE442342`
- `NereusCore.dll`: `BB2E79A8CD194EC731B43D9FB0CB19A41F30A0B00DA985B93963562C2272D6AD`

## Notes

- Only upstream `main` was merged. The five branches still ahead of main
  (`claude/tci-tx-refused-popup`, `claude/ios-roundtable-tune-bar`,
  `claude/ios-time-strip-smooth`, `claude/qt64-font-tags`,
  `claude/project-thread-2jygj3`) are iOS/CI/version work and were left
  unmerged.
- The 2026.12.6 DSP test suite is unchanged.
