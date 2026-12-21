# WD5Y Nereus overlay — 2026.12.20

This folder is the complete **WD5Y Nereus overlay**: the WD5Y delta organised
as an ordered patch series against a clean upstream NereusSDR checkout. It is
the WD5Y 2026.12.20 tree (the full 2026.12.19 WD5Y overlay updated to
Dr. Warren Pratt's WDSP 2.2.0, release 2026-12-15, version 220), with
`upstream/main` `49005f8ae` (upstream 2026.12.2) merged in, split into feature
groups so it can be replayed onto a future upstream pull. See `GROUPS.md`, `INVENTORY.md` and `UPSTREAM-PR.md`.

## Terms

- **WD5Y Nereus overlay** — the whole WD5Y delta on top of upstream NereusSDR.
- **Overlay base** — the upstream commit the overlay applies to (`9cf603d51`).
  The 2026.12.20 tree carries upstream `main` at `49005f8ae` (2026.12.2,
  2026-12-19) merged on top of the 2026.12.17 upstream merges (`main`
  `933f7c3ae`, `codex/bench-20261213-spots-roundtable` `be22dc056`) folded
  into the WD5Y tree.
- **Overlay group** — one patch in the series (a feature area).
- **Overlay tree** — the WD5Y tree produced by applying the overlay.

## Provenance

| Item | Value |
|---|---|
| Upstream anchor (overlay base) | `9cf603d51` (boydsoftprez/NereusSDR) |
| Upstream merged in 2026.12.17 | `main` `933f7c3ae`, `codex/bench-20261213-spots-roundtable` `be22dc056` |
| Upstream merged in 2026.12.19 (upstream 2026.12.2) | `main` `49005f8ae` (RADE Auto/FreeDV RADE 2.5 refresh, Roundtable chat read/clear, dock Fit to dock/tabbed applets, Blank Canvas placement fixes, Andromeda/TCI fixes) |
| WD5Y source | `wd5y/2026.12.14` (`2d3556d01`) + 2026.12.17 merges + 2026.12.19 upstream merge + 2026-12-18 PA reading smoothing + 2026-12-19 text/box items |
| Re-versioned tree | `wd5y/2026.12.20` (`2026.12.20-wd5y`) |
| WDSP upgraded in 2026.12.20 | Official WDSP 2.2.0 (release 2026-12-15, version 220) with the retained Nereus/WD5Y extensions |
| Post-2026.12.20 WD5Y overlay addition | **Signal / Max Bin** fifth S-meter mode (linear, peak-responding in-filter channel-power + Max Bin hybrid, true -73 dBm S9 reference, S9 = -73 dBm), carried by overlay groups `0001`, `0008`, `0009`, `0010`, `0012`, `0015` |
| Patch series | `overlay/patches/0001…0015` |
| Verification | all patches apply to `9cf603d51`; the resulting code tree matches the WD5Y tree (the `overlay/` documentation folder is the series itself and is not part of the delta) |

No WD5Y feature is removed or rewritten by this organisation. The patches are
a byte-for-byte split of the existing delta; applying all of them reconstructs
the WD5Y tree exactly.

The post-2026.12.20 WD5Y overlay feature **Signal / Max Bin** is included in
the series as well: the S-meter right-click menu and VFO-flag S-meter menu
gain the fifth RX mode (`SMeterWidget`, `SpectrumWidget::hybridDbmInPassband`,
`MeterPoller`, `SliceMeterPump`, `MainWindow`, `VfoWidget`,
`SMeterDialContent` and tests, including `tests/tst_smeter_signal_maxbin.cpp`).
It is a WD5Y-original hybrid: Max Bin's exact low noise floor is kept; a
signal in the active filter width reads true in-filter channel power (noise
PSD estimated from bins outside the passband, subtracted linearly, never
below the strongest bin), peak-detected with fast attack and 10 dB/s release
so it reaches true peaks instead of an average; S9 stays -73 dBm, S0 -127 dBm,
6 dB per S-unit, with the slice RX offset applied once.

## Apply it

```powershell
# clean upstream checkout at the anchor
git worktree add C:\NereusSDR-upstream 9cf603d51
powershell -ExecutionPolicy Bypass -File overlay\apply.ps1 -Repo C:\NereusSDR-upstream
```

The same series can be applied to a newer upstream branch with
`git apply --3way`; resolve any conflicts in favour of keeping the WD5Y blocks.

## Take only what you want

Each patch is a self-contained feature group (see `GROUPS.md` and
`INVENTORY.md`). For example, to take only the helper panels:

```powershell
git apply --3way overlay\patches\0003-wavenode.patch
git apply --3way overlay\patches\0004-hf-auto.patch
```

J.J. Boyd can use the same series to pull specific WD5Y items into upstream
without taking the whole overlay.

## Release artifacts

The packaged release is independent: `bin\Release` and the MSI include the
app, Qt, all helper payloads (`WaveNodeUsb`, `HF-Auto MMIO/Controller`,
`SDR Scripts` + JRE, `thetis-dat-bridge.exe`), `Container Files` and `docs`.
Nothing has to be loaded or copied after installation. The patch series is
source-only; see `HELPERS.md` for the payload list.

## Keep it current

1. Merge the new upstream into a copy of the WD5Y tree.
2. Resolve conflicts, keeping every WD5Y block.
3. Re-export against the new upstream anchor:

```powershell
powershell -ExecutionPolicy Bypass -File overlay\export.ps1 -BaseRef <new-upstream-sha> -WipRef HEAD
```

The export partitions every changed file into exactly one group, so the series
never overlaps and always applies in order.

## Files

- `patches/` — ordered plain diffs (`git apply --binary --3way`).
- `patches/MANIFEST.md` — generated group/file counts.
- `GROUPS.md` — group → feature → files → original release/date.
- `INVENTORY.md` — the full WD5Y item inventory from day one.
- `UPSTREAM-PR.md` — short upstream reviewer guide: group map, what is new in
  2026.12.20, suggested review order and how to take individual patches.
- `export.ps1` — regenerate the series from any WD5Y tree and upstream anchor.
- `apply.ps1` — apply the series to a clean checkout.
- `HELPERS.md` — the compiled helper payload list and the independent release.
- `verify.ps1` — guard that checks protected WD5Y markers (including PA Gain) in the tree and patch series.
