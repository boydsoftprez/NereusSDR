# WD5Y Nereus overlay — 2026.12.17

This folder is the complete **WD5Y Nereus overlay**: the WD5Y delta organised
as an ordered patch series against a clean upstream NereusSDR checkout. It is
the WD5Y 2026.12.17 tree (2026.12.14 WD5Y additions plus the 2026.12.13/16
upstream merges) split into feature groups so it can be replayed onto a future
upstream pull. It also carries the 2026-12-18 post-release PA voltage/current
reading smoothing update (`PaReadingSmoother`) and the 2026-12-19 text /
text-box add, edit and delete update (see `GROUPS.md` and `INVENTORY.md`).

## Terms

- **WD5Y Nereus overlay** — the whole WD5Y delta on top of upstream NereusSDR.
- **Overlay base** — the upstream commit the overlay applies to (`9cf603d51`).
  The 2026.12.17 tree additionally carries upstream `main` at `933f7c3ae` and
  `codex/bench-20261213-spots-roundtable` at `be22dc056` (updated 2026-12-17:
  FreeDV/RADE 2.5 refresh, RADE Auto and ANAN multi-meter work).
- **Overlay group** — one patch in the series (a feature area).
- **Overlay tree** — the WD5Y tree produced by applying the overlay.

## Provenance

| Item | Value |
|---|---|
| Upstream anchor (overlay base) | `9cf603d51` (boydsoftprez/NereusSDR) |
| Upstream merged in 2026.12.17 | `main` `933f7c3ae`, `codex/bench-20261213-spots-roundtable` `be22dc056` |
| WD5Y source | `wd5y/2026.12.14` (`2d3556d01`) + 2026.12.17 merges + 2026-12-18 PA reading smoothing + 2026-12-19 text/box items |
| Re-versioned tree | `wd5y/2026.12.17` |
| Patch series | `overlay/patches/0001…0015` |
| Verification | all patches apply to `9cf603d51`; the resulting code tree matches the WD5Y tree (the `overlay/` documentation folder is the series itself and is not part of the delta) |

No WD5Y feature is removed or rewritten by this organisation. The patches are
a byte-for-byte split of the existing delta; applying all of them reconstructs
the WD5Y tree exactly.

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
- `export.ps1` — regenerate the series from any WD5Y tree and upstream anchor.
- `apply.ps1` — apply the series to a clean checkout.
- `HELPERS.md` — the compiled helper payload list and the independent release.
- `verify.ps1` — guard that checks protected WD5Y markers (including PA Gain) in the tree and patch series.
