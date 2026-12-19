# NereusSDR 2026.12.11-wd5y

Released 2026-12-11. Built from `wd5y/2026.12.11` (source `4b77204ed`), with
upstream `boydsoftprez/NereusSDR` main merged at `9cf603d51`.

Every 2026.12.8-wd5y change is carried over unchanged, including the QRZ
collapsed-card merge, the pallets/Minimum/AmpView/PureSignal/Output Spectrum
work, stable legacy drags, persisted group widths, and the 12.8.1 right-click
**Scale label size...** option for custom bars.

## Upstream merge

- **Windows CI FFTW unpack (#871).** The Windows CI runner image no longer
  supplies `unzip` in Git Bash, so the FFTW3 download step failed before
  compiling. It now uses `unzip` when present and PowerShell
  `Expand-Archive` otherwise, then checks that `fftw3.h` was extracted. This
  is a CI-only change; the application is unchanged.

## Builds

- **Release:** `build\Release\NereusSDR.exe` (packaged into the MSI).
- **Debug:** not provided. MSVC's automatic DLL-export scan exceeds the
  65,535-member link limit in Debug (LNK1189); turning auto-export off leaves
  unannotated symbols unresolved. The solution keeps the Debug configuration,
  but the supported build is Release.
- **Visual Studio solution:** `build\NereusSDR-2026.12.11-wd5y.sln` (classic)
  and `build\NereusSDR-2026.12.11-wd5y.slnx` (VS 18). The MSI project is in the
  solution but not part of the default Build; build `NereusSDR-MSI` explicitly.
- Source tree: `C:\NereusSDR-wd5y-2026.12.11`.
- Desktop shortcuts:
  - `NereusSDR 2026.12.11-wd5y` -> `C:\Program Files\NereusSDR\NereusSDR.exe`
  - `NereusSDR 2026.12.11-wd5y bin` -> the tree's `bin` folder

## Package

- `NereusSDR-2026.12.11-wd5y-Windows-x64.msi`
- Size: 227,725,312 bytes
- SHA-256: `537207D824F5FFF5A9DD0C00B1C3A0ABE778CB127FFE77132A475F2789235283`
- MSI product version: 1.12.11.1. `NereusSDR --version` reports
  `NereusSDR 2026.12.11-wd5y`; the title bar reads
  `NereusSDR 2026.12.11-wd5y (12.11.26) | wd5y/2026.12.11@4b77204ed`.

Installed hashes:

- `NereusSDR.exe`: `8449433305DDAAA094F28C16E34DB3F87F227F88E37FCB5EF28ED6406949A63A`
- `NereusSDRLib.dll`: `B190DA7B9A40912562AA6724523B95E41B1E55F09AC7170A5518445A6AA9D043`
- `NereusCore.dll`: `6261153D578941A84115ED16028EE944A7574B14CF2EDF6E05B798DE9F9D0209`

## Notes

- Only upstream `main` was merged. The branches still ahead of main
  (`claude/tci-tx-refused-popup`, `claude/ios-roundtable-tune-bar`,
  `claude/ios-time-strip-smooth`, `claude/qt64-font-tags`,
  `claude/project-thread-2jygj3`) are iOS/CI/version work and were left
  unmerged.
- The 2026.12.8 test suite is unchanged.

