# Helper payloads for the WD5Y Nereus overlay

The overlay patch series carries the **source and integration** for the WD5Y
helpers, but not their compiled payloads. The payloads are staged separately
because they are large binaries and `/third_party/helpers/` is git-ignored.

## What is staged

`third_party/helpers/` (from the 2026.12.11 distribution):

| Folder / file | Contents | Purpose |
|---|---|---|
| `WaveNodeUsb/` | `WaveNodeUsb.exe`, INI | Direct WN-2 USB reader; MMIO `Zjjg`, WNFS spectrum on 9390 |
| `HF-Auto MMIO/` | `HFAuto_MMIO.exe` + .NET 8 runtime | Frontend that supervises the controller; `QxG4` on 12050, commands on 12052, CAT 13013 |
| `HF-Auto Controller/` | `HFAutoController.exe`, config, dependencies | Palstar controller |
| `SDR Scripts/` | `nereus-start.bat`, `nereus-stop.bat`, `Denkovi/` (jar + libs), `jre/` | Start/exit relay scripts and bundled Java runtime; `ScriptRunner` seeds them to `%LOCALAPPDATA%\NereusSDR\helpers\SDR Scripts` and Setup > General > Options enables the Denkovi start/exit scripts |
| `source/` | HF-Auto MMIO source | Rebuild the frontend if needed |

`thetis-dat-bridge.exe` is built from `tools/thetis-dat-bridge/` by the
`thetis-dat-bridge` target and copied from `build\Release`.

## How they reach the install

`packaging/windows/build-msi.ps1`:

1. copies `WaveNodeUsb`, `HF-Auto MMIO`, `HF-Auto Controller` and
   `SDR Scripts` from `third_party/helpers/` (or a sibling `helpers/` folder)
   into `bin\Release` and the MSI;
2. copies `thetis-dat-bridge.exe` from the build output;
3. copies `container-files/` to `Container Files`;
4. stages the docs and licences.

The installed app finds the helpers beside `NereusSDR.exe`; `HelperApps`
seeds them into the per-user folder and wires the MMIO endpoints on first use.

## Pulling the overlay elsewhere

A clean upstream checkout plus the 15 overlay patches gives the app code.
For a complete install, also copy the helper payloads above (or rebuild
`WaveNodeUsb` from `src/wavenode` and the bridge from `tools/`) before running
`build-msi.ps1`.

## Independent release

The **release artifacts are self-contained**. `bin\Release` and the MSI carry
the app, Qt, every helper payload above, `SDR Scripts` with its JRE, the
`.dat` bridge, `Container Files`, and `docs`. Installing or unzipping the
release needs no separate download or later staging step.

The patch series is source-only by design: binaries are not patch content.
A full independent build = upstream checkout + overlay patches + the helper
payload folder + `build-msi.ps1`.

## Endpoints

| Helper | Four-char | Listen | Outbound / commands |
|---|---|---|---|
| WaveNode | `Zjjg` | UDP 9388 | 9389; WNFS spectrum UDP 9390 |
| HF-Auto | `QxG4` | UDP 12050 | commands UDP 12052; helper owns CAT 13013 |
