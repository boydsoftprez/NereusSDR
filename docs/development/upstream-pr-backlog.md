# Pending upstream (jjboyd) PRs

WD5Y work that is **not** in `boydsoftprez/NereusSDR` yet. Keep each item
separate, based on current `main`; do not send the WD5Y release branch. See
`docs/upstream-sync.md` for the sync rule.

| Item | State | Depends on | Notes |
|---|---|---|---|
| **RX EQ** (model + dialog) | WD5Y-only; **no PR yet** | — | `RxEqModel`, `RxEqDialog` and `AudioEngine::sliceRxPeak` do not exist upstream. Needs its own PR before the Audio Chain inspector can show RX EQ placement/meter (that row currently reads "RX EQ is not exposed here"). |
| **Audio Chain inspector** | Branch `wd5y/pr-audio-chain-ui` ready (2 signed commits) | — | Read-only RX/TX stage meters and the STG buttons. Builds on current `main`; RX EQ row is neutral until the RX EQ PR. |
| **Audio Chain badges + guard controls** | Not started | #826 (merged or stacked) | Stage pills (LEV/EQ/CFC/ALC) and the per-stage guard on/off/trim UI. |
| **Power hold UI** | Not started | #826 | Sensor, limits, step and trace controls in the Audio Chain dialog. |
| **Container item editing + Lock items** | Branch `wd5y/pr-container-edit` ready (2 signed commits) | — | Menu-hang fix and text/spacer body drag. The meter item drag and Lock items feature are the larger follow-up. |
| **IMD3 / WaveNode Output Spectrum** | WD5Y-only; **not planned upstream** | — | The WaveNode fast feed is the transmitter envelope, so RF IMD3 now lives on the RF spectrum. The WaveNode panel offers Shoulder/Off; the console and PureSignal applets carry an IMD3 button for the RF overlay. |

## Notes

- **#826 (TX stage guards and Power hold core)** is rebased on current
  `main`, signed, pushed, and its two tests pass (`tst_stage_guard`,
  `tst_power_servo`). It remains a draft until marked ready.
- New PRs must be GPG-signed; the repository's `main` requires it.
- Attribution/licence headers and modification-history entries must be
  present before a PR is opened.
