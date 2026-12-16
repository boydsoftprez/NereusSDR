# WD5Y Nereus overlay — 2026.12.14

This folder is the complete **WD5Y Nereus overlay**: the WD5Y delta organised
as an ordered patch series against a clean upstream NereusSDR checkout. It is
the same code as the final WD5Y 2026.12.11 tree, re-versioned to 2026.12.14 and
split into feature groups so it can be replayed onto a future upstream pull.

## Terms

- **WD5Y Nereus overlay** — the whole WD5Y delta on top of upstream NereusSDR.
- **Overlay base** — the upstream commit the overlay applies to (`e58b5d6f8`).
- **Overlay group** — one patch in the series (a feature area).
- **Overlay tree** — the WD5Y tree produced by applying the overlay.

## Provenance

| Item | Value |
|---|---|
| Upstream anchor | `e58b5d6f8` (boydsoftprez/NereusSDR, 2026-12-11) |
| WD5Y source | `c64ac896b` (final 2026.12.11-wd5y tree) |
| Re-versioned tree | `wd5y/2026.12.14` |
| Patch series | `overlay/patches/0001…0015` |
| Verification | all patches apply to `e58b5d6f8`; the resulting code tree matches the WD5Y tree (the `overlay/` documentation folder is the series itself and is not part of the delta) |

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
