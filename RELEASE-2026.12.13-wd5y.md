# NereusSDR 2026.12.13 — WD5Y Nereus overlay

This release is the complete WD5Y Nereus overlay: the final 2026.12.11 WD5Y
feature set, re-versioned to 2026.12.13 and organised as an ordered patch
series over upstream NereusSDR.

## What changed from 2026.12.11

- Version, product name, MSI defaults and docs move to `2026.12.13-wd5y`.
- The complete WD5Y delta is exported as 15 overlay groups against upstream
  `9cf603d51` (2026-12-11).
- New `overlay/` documentation: `README.md`, `GROUPS.md`, `INVENTORY.md`,
  `export.ps1`, `apply.ps1`, and `patches/`.

No WD5Y feature was removed, rewritten or reorganised in code. The overlay is
a byte-for-byte split of the existing 12.11 delta.

## Overlay

- Base anchor: `9cf603d51` (boydsoftprez/NereusSDR).
- WD5Y tree: final 2026.12.11 (`c64ac896b`).
- Series: `overlay/patches/0001…0015`.
- Verification: applying all patches to a clean `9cf603d51` checkout
  reconstructs the WD5Y tree exactly (tree hash match).

Apply:

```powershell
git worktree add C:\NereusSDR-upstream 9cf603d51
powershell -ExecutionPolicy Bypass -File overlay\apply.ps1 -Repo C:\NereusSDR-upstream
```

Individual groups can be applied on their own (for example `0003-wavenode.patch`
and `0004-hf-auto.patch`) so upstream can take only the items it wants.

## Inventory

`overlay/INVENTORY.md` lists every WD5Y item from day one, including:

- VFO per-digit frequency toggle and VFO mute/audio-icon fix.
- CPU and GPU usage, the process CPU/GPU window and Intel P-cores.
- WaveNode and HF-Auto native panels, faces, helpers and MMIO.
- Output Spectrum, AmpView, stage badges, EQ/CFC waveform, Power Hold,
  guards, TX audio check, Limit slider and P-TU.
- Containers, locks, minimums, memories, 24-bit badge, startup/Anvelina,
  scripts, helpers, packaging and docs.

## Build and install

```powershell
cmake --build build --config Release --target NereusSDR
powershell -ExecutionPolicy Bypass -File packaging\windows\build-msi.ps1
```

The MSI carries the app, helpers, container files, scripts, licences and the
`docs` folder (README, WD5Y notes, this release note, changelog and licences).

## Future upstream pulls

Merge the new upstream into a copy of the WD5Y tree, keep every WD5Y marker,
then re-export the overlay against the new anchor:

```powershell
powershell -ExecutionPolicy Bypass -File overlay\export.ps1 -BaseRef <new-upstream-sha> -WipRef HEAD
```

The export assigns every changed file to exactly one group, so the series
never overlaps and applies in order.
