# Keeping the WD5Y tree current with upstream

The WD5Y Nereus tree is a release branch with its own additions on top of
jjboyd's tree. Upstream does not always merge every feature into `main` before
it is shown on GitHub; new work can sit on a `claude/*` or `fix/*` side branch
for days. Tracking only `upstream/main` therefore misses the newest code.

The rule is simple: **never merge or rebase upstream directly into a WD5Y
release branch.** Bring changes in on a separate sync branch, review them,
build and test, and only then promote that branch.

## What the branches mean

- `upstream/main` is the integration branch. It is the safest base, but it can
  lag the side branches.
- `upstream/claude/*`, `upstream/fix/*`, `upstream/docs/*` and
  `upstream/website/*` are separate PR branches. One branch does **not**
  contain the others. The newest date only means its tip was touched last.
- A WD5Y release branch contains the 2026.11.28 performance snapshot as one
  squashed commit. A later upstream branch may contain the same work as many
  commits, so compare **content**, not commit counts:
  `git diff <snapshot-or-HEAD>..<upstream-branch>`.

## Safe routine

1. Keep a known-good tag:
   ```powershell
   git tag -a wd5y-2026.11.29 -m "Verified 2026.11.29 build"
   git push origin wd5y-2026.11.29
   ```

2. Run the read-only check:
   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass `
     -File scripts\windows\sync-upstream.ps1
   ```
   It fetches upstream and writes a report under
   `%LOCALAPPDATA%\NereusSDR\upstream-sync`. It never merges or checks out.

3. Make a sync branch from the release, not from upstream:
   ```powershell
   git switch -c wd5y/sync-2026-11-30 wd5y/2026.11.29
   ```

4. Bring in **one** upstream branch at a time.

   For a small delta on top of a snapshot you already have:
   ```powershell
   git diff <snapshot>..<upstream-branch> -- <paths> | git apply --3way
   ```

   For a larger feature:
   ```powershell
   git merge --no-commit --no-ff upstream/claude/<branch>
   git diff --cached --stat
   git diff --cached
   # Resolve only the conflicts that touch WD5Y-owned files, then
   git commit
   ```

   If it goes wrong:
   ```powershell
   git merge --abort
   git switch wd5y/2026.11.29
   git branch -D wd5y/sync-2026-11-30
   ```

5. Build and test the sync branch before promoting it:
   ```powershell
   cmake --build C:\NereusSDR_2026-11-29\build --config Release --target NereusSDR
   ```
   Run the relevant tests, then install the MSI only after the sync branch is
   verified.

## WD5Y-owned areas to review first

Any upstream change that touches these is a merge risk and needs a manual
read:

- `src/core/TxChannel.*` - stage guards, drive guard
- `src/core/PowerServo.*` - Power hold loop
- `src/models/RadioModel.*` - Power hold, Anvelina/WaveNode wiring
- `src/gui/applets/TxApplet.*`, `TxPowerSection.*`,
  `AudioChainDialog.*`, `RxApplet.*` - badges, guards, Power hold UI
- WaveNode and Anvelina-specific code and settings keys

The report from `sync-upstream.ps1` lists these files under
**WD5Y-overlap files**.

## Optional daily check

Register a Windows task that only runs the read-only report:

```powershell
schtasks /Create /SC DAILY /TN "NereusSDR upstream check" `
  /TR "powershell -NoProfile -ExecutionPolicy Bypass -File C:\NereusSDR-pr-2026-11-29\scripts\windows\sync-upstream.ps1" `
  /ST 09:00
```

Remove it with:

```powershell
schtasks /Delete /TN "NereusSDR upstream check" /F
```

The task fetches and writes a report. It does not change the working tree.
