# NereusSDR 2026.12.19 — WD5Y Nereus overlay

This release updates the WD5Y 2026.12.17 tree with two focused WD5Y
additions — PA voltage/current reading smoothing and add/edit/delete for text
and text boxes in WaveNode and ordinary containers — and packages the complete
tree as the Windows MSI and portable ZIP. The published `wd5y-2026.12.17`
release, tag and branch are unchanged.

## Upstream base (unchanged from 2026.12.17)

- `upstream/main` at `933f7c3ae` (pull request #903 integration; 38 commits
  since `e58b5d6f8`).
- `upstream/codex/bench-20261213-spots-roundtable` at `be22dc056`: FreeDV/RADE
  2.5 refresh (`RADE2` default on desktop and Core, per-slice RADE Auto
  reception with separate explicit transmit selection, RADE analog checks,
  live QSY invitations, waveform-aware Reporter updates and Reporter
  dial/sideband following); ANAN multi-meter S-meter insets, RX/TX modes,
  peak hold and face palettes, stable over-S9 S reading, and the reviewed
  contributor fixes in the combined bench.
- Every WD5Y addition from the 2026.12.14/2026.12.17 overlay tree is carried
  forward unchanged.

## What's new in 2026.12.19-wd5y

### PA voltage/current reading smoothing

The status-bar PA tile, PA Values page, meters and remote telemetry smooth
native PA drain voltage and current through `PaReadingSmoother` (overlay group
`0009`):

- First sample and sparse status frames more than 50 ms apart (receive rate,
  key/unkey) snap to the true reading, so RX and fast transitions have no
  lag.
- Dense keyed 1 ms telemetry uses a 250 ms time-weighted exponential filter;
  steady values are unbiased (no offset) and SSB/keyed jitter is damped.
- Disconnects and calibration edits reset the filter so the next sample is
  true immediately.
- The status-bar PA tile paints at most 10 Hz so the 1-decimal volt and
  2-decimal amp text stays steady (overlay group `0008`).
- Tests: `tests/tst_pa_reading_smoother.cpp` (group `0012`).
- No settings keys or radio wire bytes changed.

### Text and text box items

Text and text boxes can now be added, edited and deleted in both ordinary
containers and on the WaveNode face:

- **WaveNode.** Right-click the face or its container and choose **Add, edit
  or delete items…**. The catalog adds **Text** (plain label) and **Text
  box** (label with a filled background box) beside the existing readings,
  round meters, buttons, spacers and background panels. Select an item under
  **Items on this face** and click **Edit text / box…** (or double-click it)
  to edit the text, font size, text colour, **Show background box** and box
  colour; **SOLID** background panels edit their colour and **TEXT** readouts
  edit their label, size and colour. Arrange mode also offers **Edit text /
  box…** and **Delete selected item**.
- **Ordinary containers.** **Container Settings > + > Indicators** offers
  **Text** and **Text box**, creating a visible `Text` overlay with the
  background box hidden or shown. Right-click a text, text box or background
  panel item to open Container Settings on that item (**Edit text / box…**);
  **Remove object** deletes it.
- Edits use the existing container/face records and overrides; there are no
  new settings keys or radio wire changes. Overlay groups `0002` (containers)
  and `0003` (WaveNode); documentation in `docs/manual/10-customize.md`.

### Release and documentation

- Version, MSI product/display version (1.12.19.0), title, collection and
  shortcuts move to `2026.12.19-wd5y`; see `RELEASE-2026.12.19-wd5y.md`.
- `WD5Y-README.md`, `CHANGELOG.md`, `README.md`, `docs/manual/10-customize.md`
  and `overlay/` (`README.md`, `GROUPS.md`, `INVENTORY.md`, `UPSTREAM-PR.md`,
  `verify.ps1`) describe the additions and the patch groups.

## Included from 2026.12.17-wd5y

The complete WD5Y overlay remains: native WaveNode and HF-Auto panels, faces,
controls and MMIO helpers; Output Spectrum, AmpView, helper runtime, SDR
Scripts/Denkovi/JRE; RX/TX EQ, CFC, live waveforms, EQ guards for RX and TX,
stage guards and Power Hold; TX audio check, LimitSlider, P-TU, VFO per-digit
toggle and mute/audio icon; CPU/GPU usage, process usage window, Intel P-cores;
container edge strips, divider lock, universal locks, minimums, memories, width
anchor and the WaveNode items dialog; station 24-bit badge, startup
quiet/retry, Anvelina Pro 3 wire facts and DX open collector outputs (DX OUT
7..10); MSI + portable ZIP packaging with helpers, container faces and docs.
See `RELEASE-2026.12.17-wd5y.md` for the 2026.12.17 upstream merge details.

## Merge policy

- **WD5Y wins on redundancy.** Where an upstream tree duplicates a feature
  WD5Y already has, the WD5Y implementation is kept and the duplicate dropped.
- Upstream code is taken only where it is a strict superset/clear improvement
  and does not remove WD5Y behaviour. Complementary features are kept from
  both sides.
- Every WD5Y marker, member, function, settings key and helper payload stays.

## Overlay

The WD5Y delta is exported against the overlay base `9cf603d51` as 15 ordered
feature-group patches in `overlay/patches/0001`–`0015` with the 2026.12.17
upstream merges folded in. Each patch is self-contained and can be applied
individually with `git apply --3way`; `overlay/apply.ps1` applies the whole
series to a clean checkout. See `overlay/README.md`, `overlay/GROUPS.md`,
`overlay/INVENTORY.md`, `overlay/HELPERS.md` and `overlay/UPSTREAM-PR.md` for
the group-by-group descriptions prepared for upstream review.

## Verification

- Build: Visual Studio 18 2026, x64, Release.
- Overlay: `overlay/verify.ps1` passes (277 checks); re-exported against
  `9cf603d51` and the resulting patch series reconstructs the WD5Y tree.
- PA smoothing: `tst_pa_reading_smoother` unit tests cover first-sample
  exactness, the 250 ms response, sparse-gap snap, reset, and RadioModel
  volts/current plus voltage-only change signal.
- Bench: PA voltage/current smoothing confirmed on the Anvelina Pro 3 with
  live telemetry; text/text-box add, edit and delete verified in WaveNode and
  ordinary containers.
- Packaging: MSI and portable ZIP built from this tree with helpers, container
  files and docs; the staged `bin\Release` binaries match the Release build.
