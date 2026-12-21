# NereusSDR 2026.12.17 — WD5Y Nereus overlay

This release starts from the complete WD5Y 2026.12.14 tree and merges J.J.
Boyd's newest upstream work, keeping every WD5Y addition. The WD5Y
2026.12.14 tree and branch `wd5y/2026.12.14` are untouched.

## Upstream

- Branch: `codex/bench-20261213-spots-roundtable`
  - Commit: `be22dc056` (the 2026.12.14 anchor `e58b5d6f8`, the earlier
    `802704d79` work, and the 2026-12-17 update merged fresh).
  - Includes: recover LongPath from interrupted detail, keep pan detail
    smooth when the Core suspends its mini display, show the listener's own
    Roundtable report; the FreeDV/RADE 2.5 refresh (`RADE2` default on desktop
    and Core, per-slice RADE Auto reception with separate explicit transmit
    selection, RADE analog checks, live QSY invitations, waveform-aware
    Reporter updates and Reporter dial/sideband following); ANAN multi-meter
    S-meter insets, RX/TX modes, peak hold and face palettes, and the stable
    over-S9 S reading; plus the reviewed contributor fixes in the combined
    bench.
- Branch: `main`
  - Commit: `933f7c3ae` (pull request #903 integration; 38 commits since
    `e58b5d6f8`).
  - Scope: tuning-audio and Roundtable responsiveness (#896), band zoom after
    reconnects/restarts (#891), PA voltage/current and Red Pitaya telemetry
    (#893), Roundtable chat window with per-computer geometry and text zoom,
    unread Messages alert colour, the Frequency lock container control,
    transparent launch splash corners (#895), RX passband shading/filter edge
    visibility toggle, ANAN multi meter/LongPath/Cross needle refinements,
    WDSP shifter changes, tests and docs.

## Merge policy

- **WD5Y wins on redundancy.** Where J.J.'s tree duplicates a feature WD5Y
  already has, the WD5Y implementation is kept and the duplicate is dropped.
- J.J.'s code is taken only where it is a strict superset/clear improvement
  and does not remove WD5Y behaviour.
- Complementary features are kept from both sides.
- Every WD5Y marker, member, function, settings key and helper payload stays.
- WD5Y text files were normalised to LF (`6712175c9`) before the `main` merge
  so upstream's LF files merge by content instead of whole-file conflicts.

## What stays from WD5Y

- Native WaveNode and HF-Auto panels, faces, controls and MMIO helpers.
- Output Spectrum, AmpView, helper runtime, SDR Scripts/Denkovi/JRE.
- RX/TX EQ, CFC, their live waveforms, EQ guards for RX and TX, stage guards
  and Power Hold.
- TX audio check, LimitSlider, P-TU, VFO per-digit toggle and mute/audio icon.
- CPU/GPU usage, process usage window, Intel P-cores.
- Containers: edge strips, divider lock, universal locks, minimums, memories,
  width anchor and WaveNode items dialog.
- Station 24-bit badge, startup quiet/retry, Anvelina wire facts.
- Packaging: MSI + portable ZIP with helpers, container faces and docs.

## WD5Y overlay items preserved in this tree

All WD5Y 2026.12.14 additions remain unchanged:

- **WaveNode independent item sizing (per-item fit / Arrange).** Text is
  fitted to its own item box instead of scaling with the pallet width.
- **Width anchor (fixed) for strip pallets and horizontal groups.** Top and
  Bottom strip pallets and children of horizontal groups such as **Main Panel
  2** keep a fixed width (`anchorWidthPx`), with **Anchor widths of all
  pallets** / **Release all pallet anchors** on the group menu.
- **Add or delete WaveNode items.** The WaveNode window adds text, readings,
  round meters, control buttons, spacers or background panels from a catalog
  with the WaveNode MMIO list, and deletes items on the face.
- **WaveNode temperature readouts keep their placed positions and size.**
  Celsius and Fahrenheit twins share one rectangle (`waveNodeTempPlaced`,
  `temperatureTwinName`).
- **RX stage guards keep polling while the RX applet is hidden** behind a tab
  or hidden container (`m_rxEqBadgeRow->isHidden()`).

### Anvelina Pro 3 DX open collector outputs (DX OUT 7–10)

Settings → Hardware Config → **OC Outputs** carries the **Anvelina DX Outputs**
capability directly under **User Dig Out**, shown only when the radio's
profile/model is **Anvelina Pro 3** — no other model has this extended open
collector capability. The capability and its specification were designed and
built by **Yury (EU2AV)** and **Aivars (Anvelina Pro 3)**:
*Specification: Open_Collector_Anvelina_DX for Thetis* (Yuri EU2AV,
2026-05-21).

The four outputs (**DX OUT 7 … DX OUT 10** = USEROUT7 … USEROUT10) can be
operated in either of two modes, chosen with the **Anvelina DX outputs
operation** button above the group (Anvelina Pro 3 only; saved per radio at
`hardware/<mac>/oc/dx/mode` = `dx` / `extended`, default `dx`):

- **Anvelina DX Outputs** — the specification's manual group is shown:
  **DX OUT 7 … DX OUT 10** checkboxes with name fields and **All on** /
  **All off**. The gateware drives the pins only while the radio runs, so
  the boxes and buttons are disabled with a note while stopped; saved
  choices come back when it runs.
- **Extended OC pins P8–P11** — the group is replaced (the button rearranges
  the tab) by the four outputs as an extension of the standard OC pins
  P1–P7: **P8 … P11** become columns in the HF and SWL RX/TX OC pin
  matrices, rows in **TX Pin Action mapping** and **External PA (xPA)**,
  and indicators in **Live OC pin state**, with **Reset OC defaults** /
  **Reset SWL OC pins** clearing them like P1–P7. The matrix, TX pin
  actions and xPA flags then drive the four DX bits directly.

In both modes the byte is Protocol 2 high-priority port 1027 byte 1397
bits 1..4 (mask `0x1E`; bits 7:5 are transmitted as 0, bit 0 reserved), and
Protocol 1 bank 17 C1 by analogy; the AnvelinaDxOutputs manual bits are saved
per radio under `hardware/<mac>/oc/dx/out<7..10>/{enabled,label}`, and the
extended matrix pins use the existing `OcMatrix` keys
(`hardware/<mac>/oc/{rx,tx}/<band>/pin8..pin11`,
`/actions/pin8..pin11/action`, `/extPa/{tx,rx}Pin8..pin11`). A remote window
follows the Core (`radioHardwareVersion` 14, `ocDx` / `oc` reloads).
The feature is carried in overlay groups `0009` (core model/codecs),
`0011` (OC Outputs tab) and `0012` (tests), and is guarded by
`overlay/verify.ps1`.

### EQ / CFC waveform enable toggle and persistence

The WD5Y **Show audio** waveform/spectrum toggle is kept in all three audio
editors and saves its state so the choice survives closing and reopening the
dialog and restarting NereusSDR:

| Editor | Control | Persisted key |
|---|---|---|
| RX EQ (`RxEqDialog`) | **Show audio** (`RxEqSpectrumChk`) | `Audio/RxEq/ShowAudio` |
| TX EQ (`TxEqDialog`) | **Show audio** (`TxEqSpectrumChk`) | `Audio/TxEq/ShowAudio` |
| CFC (`TxCfcDialog`) | **Show audio** (`TxCfcSpectrumChk`) | `cfc/showAudio` |

Each dialog reads its key when it is built, restores the checkbox, the live
waveform/spectrum visibility and timer from it, and writes the key whenever
the toggle changes. The displayed audio is taken **after** the filters:
WDSP runs the RX equalizer (`xeqp`) before the RX display siphon (`xsiphon`),
and runs TX pre-EQ plus CFC/post-EQ (`xeqp`, `xcfcomp`) before the TX siphon.
Nereus reads those siphons with `RXAGetaSipF` / `TXAGetaSipF`
(`RxChannel::readSiphonSamples`, `TxChannel::readSiphonSamples`).

## Verification

- Build: VS 18 2026, x64, Release.
- Overlay: `overlay/verify.ps1` passes (including the waveform toggle keys
  and post-EQ/post-CFC siphon taps); re-exported against the overlay base
  `9cf603d51`; the resulting patch series reconstructs the WD5Y tree.
- Radio/panels: checked by the same bench pass as 2026.12.14 (HF-Auto and
  WaveNode render, helpers start, Output Spectrum live, Anvelina Pro 3
  connects, ASIO audio opens).
- MSI and portable ZIP built from this tree.

## Overlay

The WD5Y delta is re-exported as `overlay/patches/0001`–`0015` against the
overlay base `9cf603d51` with the 2026.12.17 upstream merges folded in. See
`overlay/README.md`, `GROUPS.md`, `INVENTORY.md` and `HELPERS.md`.
