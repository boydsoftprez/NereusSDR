# NereusSDR 2026.12.8-wd5y

Released 2026-12-08. Built from `wd5y/2026.12.8` (source `cd19f12b5`), with
upstream `boydsoftprez/NereusSDR` main merged at `0ce18110d`.

## Patch 1.12.8.1 — bar scale labels

- **Adjustable range-label size.** Right-click an unlocked custom bar (for
  example the WaveNode Temp 1 C / Temp 1 F readouts) and choose **Scale label
  size...**. `0` keeps the automatic fit; `1`–`40` pins the text size in
  pixels. The choice is saved with the bar.
- **No clipping at the automatic size.** On a short bar the range labels now
  shrink to the label box instead of being clipped at the bottom. The 11 px
  workspace text floor is kept whenever it fits the box.

Every 2026.12.7-wd5y feature is carried over unchanged; see
`RELEASE-2026.12.7-wd5y.md` and `RELEASE-2026.12.6-wd5y.md` for the pallets,
Minimum Set/Reset, AmpView, PureSignal, Output Spectrum, locks, VFO lock,
legacy-drag stability, group widths, and the 12.7 upstream merge. This release
adds the upstream work merged on 2026-12-08.

## Upstream merge

- **QRZ lookup remembers its folded state (upstream #837).** An open QRZ lookup
  in the saved layout reopens folded when that is how it was left; unfolding
  and refolding are saved with the workspace. The fold is carried through
  Place Free, floating windows, strips and profile switches. A strip clears the
  flag, so a card cannot remain folded the next time it is placed.
- **IMD inspector test.** The selection cases seed at the settled width, so the
  test no longer depends on an earlier layout pass.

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
- **Visual Studio solution:** `build\NereusSDR-2026.12.8-wd5y.sln` (classic) and
  `build\NereusSDR-2026.12.8-wd5y.slnx` (VS 18). The MSI project is in the
  solution but not part of the default Build; build `NereusSDR-MSI` explicitly.
- Source tree: `C:\NereusSDR-wd5y-2026.12.8`.
- Desktop shortcuts:
  - `NereusSDR 2026.12.8-wd5y` -> `C:\Program Files\NereusSDR\NereusSDR.exe`
  - `NereusSDR 2026.12.8-wd5y bin` -> the tree's `bin` folder

## Package

- `NereusSDR-2026.12.8-wd5y-Windows-x64.msi`
- Size: 227,725,312 bytes
- SHA-256: `A555680A3BF7E7309A122A385833A51188DF045767DF80AB7EA2D7AE6B1BB1C4`
- MSI product version: 1.12.8.1. `NereusSDR --version` reports
  `NereusSDR 2026.12.8-wd5y`; the title bar reads
  `NereusSDR 2026.12.8-wd5y (12.09.26) | wd5y/2026.12.8@cd19f12b5`.

Installed hashes:

- `NereusSDR.exe`: `C2635935B135FED9752CFFD772F402A2672AAC774823B6AF34DE09F8AA54F246`
- `NereusSDRLib.dll`: `ED508D2E9B5B4933AE5EDC1504BFAE29DE9B3C79C85CC63BF874DDB5E8BA1733`
- `NereusCore.dll`: `07458C1A59D9F18904B892BDA7F02EBF4F40266F8D2275C44DFE70204CB184C6`

## Notes

- Only upstream `main` was merged. The branches still ahead of main
  (`claude/tci-tx-refused-popup`, `claude/ios-roundtable-tune-bar`,
  `claude/ios-time-strip-smooth`, `claude/qt64-font-tags`,
  `claude/project-thread-2jygj3`) are iOS/CI/version work and were left
  unmerged.
- The 2026.12.7 DSP test suite is unchanged.

