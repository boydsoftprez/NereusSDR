# NereusSDR 2026.12.14 — WD5Y Nereus overlay

This release starts from the complete WD5Y 2026.12.13 tree and merges J.J.
Boyd's newest upstream branch, keeping every WD5Y addition.

## Upstream

- Branch: `codex/bench-20261213-spots-roundtable`
- Commit: `e58b5d6f8` (21 commits ahead of `upstream/main` `218e409d9`, and it
  contains all of main).
- Scope: Roundtable Live desk/dock work, docked Mac filter presentation,
  spectrum/display changes, TX panel split, container/dock updates, WDSP
  changes, tests and docs.

## Merge policy

- **WD5Y wins on redundancy.** Where J.J.'s tree duplicates a feature WD5Y
  already has, the WD5Y implementation is kept and the duplicate is dropped.
- J.J.'s code is taken only where it is a strict superset/clear improvement
  and does not remove WD5Y behaviour.
- Complementary features are kept from both sides.
- Every WD5Y marker, member, function, settings key and helper payload stays.

## What stays from WD5Y

- Native WaveNode and HF-Auto panels, faces, controls and MMIO helpers.
- Output Spectrum, AmpView, helper runtime, SDR Scripts/Denkovi/JRE.
- RX/TX EQ, CFC and their live waveforms; EQ guards for RX and TX.
- Power Hold, StageGuard, TX audio check, LimitSlider, P-TU.
- VFO per-digit frequency toggle and mute/audio-icon fix.
- CPU/GPU usage, process usage window, Intel P-cores.
- Containers: edge strips, divider lock, universal locks, minimums, memories.
- Station 24-bit badge, startup quiet/retry, Anvelina wire facts.
- Packaging: MSI + portable ZIP with helpers, container faces and docs.

## Verification

- Build: VS 18 2026, x64, Release.
- Panels: HF-Auto and WaveNode render, helpers start, Output Spectrum live.
- Radio: Anvelina Pro 3 connects; ASIO audio opens.
- Overlay: re-exported against `e58b5d6f8`; apply test reconstructs the tree.
- MSI and portable ZIP built from this tree.

## Overlay

The WD5Y delta is re-exported against the new upstream anchor
`e58b5d6f8`. See `overlay/README.md`, `GROUPS.md`, `INVENTORY.md` and
`HELPERS.md`.
