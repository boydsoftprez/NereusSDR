# WD5Y upstream update workflow

The 12.11 tree (`wd5y/2026.12.11`) is the protected WD5Y base. Upstream
Nereus changes are brought into a **copy** of that base, never merged straight
into it. The installed 12.11 remains the rollback.

## Rule

- `C:\NereusSDR-wd5y-2026.12.11` + `wd5y/2026.12.11` = frozen WD5Y base.
- Every upstream sync happens in a separate worktree/copy.
- WD5Y files and markers are preserved; upstream changes win only where they
  do not remove or replace a WD5Y feature.

## Sync steps

1. **Freeze the base**
   ```powershell
   cd C:\NereusSDR-wd5y-2026.12.11
   git status --short        # only ignored build/bin may show
   ```

2. **Make the update copy**
   ```powershell
   git worktree add C:\NereusSDR-sync-YYYYMMDD -b wd5y/upstream-YYYYMMDD wd5y/2026.12.11
   cd C:\NereusSDR-sync-YYYYMMDD
   ```

3. **Fetch and merge upstream** (J.J. Boyd)
   ```powershell
   git fetch upstream --prune --tags
   git merge upstream/main          # or the named upstream branch
   ```
   Resolve conflicts in the copy only.

4. **Protect the WD5Y overlay**
   - Keep the `WD5Y` / `WD5Y overlay` comments and every file they guard.
   - WD5Y-owned areas include: helper panels and faces, HF-Auto/WaveNode
     applets and MMIO bridges, `HelperApps`, `HfAutoMmio`, `HfAutoControls`,
     the Windows helper folders, SDR scripts, `Container Files`, the MSI/docs
     staging, `ScriptRunner`/start-exit scripts, container locks/minimums,
     VFO additions, and the Anvelina wire facts.
   - If upstream has a newer implementation of the same area, port the WD5Y
     behaviour onto it rather than deleting the feature.

5. **Build and verify in the copy**
   ```powershell
   cmake --build build --config Release --target NereusSDR
   ```
   Check on the running app:
   - HF-Auto and WaveNode panels render and receive MMIO.
   - Output Spectrum, AmpView, Phone/CW, PureSignal present.
   - Anvelina Pro connects; audio opens on the saved ASIO device.
   - Helpers (WaveNode USB, HF-Auto MMIO/Controller, SDR Scripts,
     thetis-dat-bridge) start from the Helpers menu.

6. **Promote only after verification**
   - Package with `packaging\windows\build-msi.ps1` and install the MSI.
   - Keep the previous 12.11 installer as the rollback.
   - Tag the new release only from the verified copy.
   - Do not update the frozen base tree in place; either fast-forward it to
     the verified sync commit or leave it and use the copy as the new base.

## Notes

- `upstream` is `https://github.com/boydsoftprez/NereusSDR.git`; `origin` is
  the WD5Y fork.
- Never force-push or rewrite the frozen base while a sync is in progress.
- Keep one sync worktree per upstream drop; delete it after promotion.
