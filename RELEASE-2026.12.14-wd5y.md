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

## WD5Y overlay additions in this tree

- **WaveNode independent item sizing (per-item fit / Arrange).** Buttons,
  text and background panels can be moved and resized separately in the
  WaveNode face. Text is fitted to its own item box (single line, centred)
  instead of scaling with the pallet width. Patch groups `0003`/`0010`.
- **Width anchor (fixed) for strip pallets and horizontal groups.** A pallet
  in the Top or Bottom edge strip, or a child of a horizontal group pallet
  such as **Main Panel 2**, can keep a fixed width while the other pallets
  flex. Set from the pallet's right-click menu (**Anchor width (fixed)**) or
  the same checkbox in Container Settings; saved per container as
  `anchorWidthPx`. Right-click the group pallet (or any child) for **Anchor
  widths of all pallets** / **Release all pallet anchors**, which fixes every
  pallet of Main Panel 2 at its current width in one step. Patch group
  `0002`.
- **Add or delete WaveNode items.** The WaveNode right-click menu (face or
  container) has **Add or delete items…**. The window adds a text row,
  numeric reading, round meter, control button, spacer or background panel
  from a catalog, with the list of WaveNode (`Zjjg`) MMIO values and live
  readings beside it for binding, and deletes any item already on the face
  (**Delete selected item** is also in the Arrange menu). Patch groups
  `0002`/`0003`.
- **WaveNode temperature readouts keep their placed positions and size.**
  Moving or resizing `Temp 1` / `Temp 2` (bar and caption) in Arrange now
  sticks across restart for both temperature units: the Celsius and
  Fahrenheit copies share one rectangle (position and size), so the unit
  selected in the menu falls exactly on top of the other instead of jumping
  back to its old spot. Previously the Fahrenheit copies were forced back to
  the Celsius copies' original rectangle on every rebuild. Patch group
  `0003`.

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
