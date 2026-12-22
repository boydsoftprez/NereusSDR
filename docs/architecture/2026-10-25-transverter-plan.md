# Transverter Support Implementation Plan

> **Execution:** run with `crew` (`/crew <this file>`) under `cost-aware-execution`.
> Requirements and acceptance cases are binding; test order and review effort follow
> the risk-based policy; UI evidence follows `ui-verification`. No review between
> tasks; one whole-branch review at the end.

**Goal:** OZ1CT, and any NereusSDR operator, can set up to 14 transverters, each a band of its own
with its own input jack, band output pins, drive and power, and receive or transmit through them
on any slice.

**Architecture:** First, each slice gets a typed receive jack, and the stream allocator and the
Alex receive routing respect it (this fixes the 2026-07-30 per-slice antenna defect for everyone).
Then 14 new bands VHF0 to VHF13 grow every per-band store, a `TransverterTable` model owns the
transverter fields, and `RadioModel` converts between the sky frequency (models, UI) and the IF
(allocator, connections, codecs) at one boundary. Transmit routing reaches the wire through a new
`RadioConnection::setTransverterTx`, and band outputs through `RadioConnection::setBandOutputs`.

**Tech Stack:** C++20, Qt6 (QtTest), `RadioModel` and `SliceModel` on the main thread, the
P1 and P2 connections and codecs (`src/core/codec/`), `AppSettings` XML persistence, the Setup
pages under `src/gui/setup/`, the station link (`src/core/session/`), CAT and TCI, and Swift
(NereusKit, Swift Testing) for the phone task.

**Spec:** [Transverter support: spec](2026-10-25-transverter-design.md). Every decision is settled
there. Its mockup is
[`2026-10-25-transverter-mockups/transverters.html`](2026-10-25-transverter-mockups/transverters.html).
This plan is how it gets built.

**Early review.** Tasks 1 to 5 (per-slice receive routing, the core receive path) and Tasks 14 to
16 (transmit routing and safety) are flagged for an independent review when they land, before
later tasks build on them. JJ decides whether to take it.

**Updated 2026-12-22** against main at `b0d7e23b0`, with the spec. Every file and line below was
traced to that commit. What the update changed: Task 11 (2 m rule, saved layouts, more band sites),
Tasks 14 to 16 (CW), Task 17 (pin actions already on main), Task 19 (band stacks for older peers),
and a new Task 22 for the features that landed since October. The bench task is now Task 23. If main
has moved when this runs, trace the lines again first.

## Global Constraints

- Read `CLAUDE.md`, `CONTRIBUTING.md`, `docs/development/fast-test-loop.md` and
  `docs/attribution/HOW-TO-PORT.md` first. They bind every task.
- Source-first: Thetis v2.10.3.15 (`3759d09`) at `../Thetis/` is authoritative for what it does;
  mi0bot-Thetis at `../mi0bot-Thetis/` (v2.10.3.13-beta2) for HL2. Read the cited lines before
  writing the code that ports them. Never guess a byte, bit, constant or default. If a cite does
  not hold, stop and report BLOCKED with what was found.
- Every ported block and constant carries `// From Thetis <file>:<lines> [v2.10.3.15]` (or
  `[v2.10.3.13-beta2]` for mi0bot). Constants keep their exact values as named `constexpr`.
  Every `//` comment inside ported logic is copied verbatim
  (`scripts/verify-inline-tag-preservation.py` enforces it).
- A file that starts porting from a Thetis or mi0bot file it did not port from before gets that
  upstream file's header byte for byte under `// --- From <filename> ---`, a "Modification history
  (NereusSDR)" line, and a row in `docs/attribution/THETIS-PROVENANCE.md`, in the same commit.
  NereusSDR-original files (the jack table, the arbiter) carry `no-port-check: NereusSDR-original.`
- Every touched source or test file gets a "Modification history (NereusSDR)" line in the file's
  existing style, for example
  `2026-10-25: Transverters (VHF0-VHF13) ... J.J. Boyd (KG4VCF), AI-assisted via Claude Code.`
- C++ style: no `goto`, no raw `new`/`delete` (Qt parent or `unique_ptr`), `constexpr` constants
  named `kPascalCase`, braces on all control flow, `m_camelCase` members, `auto` only when the type
  is obvious, `qCWarning(lcCategory)` for errors, no exceptions. Platform guards `Q_OS_WIN` /
  `Q_OS_MAC` / `Q_OS_LINUX` only.
- Nothing under `src/core/` or `src/models/` includes a GUI header.
- Cross-thread values are `std::atomic`; never hold a mutex in the audio callback. Values reach the
  connection thread only through queued calls, as `setAntennaRouting` does today.
- Settings go through `AppSettings`, never `QSettings`. PascalCase keys. Booleans are the strings
  `"True"` / `"False"`. Radio-authoritative values (attenuation, preamp, TX power, antenna on the
  radio) are never persisted as radio state.
- Don't remove code you didn't add, except what the spec retires by name: the issue #257
  band-wide clear, `P2RadioConnection::ocBandFrequencyHz`, the `xvtr/row<n>` keys, the XVTR rows
  in Antenna Control, Band Outputs and PA Gain by Band.
- With no transverter and one slice on its band's default jack, every P1 and P2 frame stays byte
  for byte (`tst_p1_regression_freeze`, `tst_p2_regression_freeze`). A task that changes a frozen
  byte names it and why; it never regenerates a baseline to make a test pass.
- The `Transverters` entry in `UnbuiltFeatureList` stays until Task 23. Every new surface is
  gated by it until then; tests turn it on through the existing test seam.
- Disabled, never hidden: a control that cannot act shows disabled with the reason as its tooltip.
- Slices are slices: never "VFO A/B" in code, strings or docs.
- American spelling and no em dashes in all new text (comments, test names, strings, docs). No
  source cites in user-visible strings.
- Commits are GPG-signed (`git commit -S`); never `--no-gpg-sign`. No `Co-Authored-By` trailer.
  If signing fails, stop and report BLOCKED. Nothing is pushed without the controller's say.
- Branch `claude/transverter-support`, cut from `origin/main`.
- Build admission is load based: take a slot with
  `~/.config/nereus/work/lane-admit.sh take <task-name>` before any compile or test, and
  `release <task-name>` after. Build with `nice -n 20` and the `-j` cap in
  `~/.config/nereus/work/pr-review-20261021/build-lane-lock.md`. Reuse one build dir per lane.
  A new build dir is configured and compiled with the network denied, never downloading:

  ```bash
  DEPS=~/.config/nereus/work/pr-merge-review/review-deps
  ARGS=()
  for d in "$DEPS"/*-src; do
    n=$(basename "$d" -src | tr '[:lower:]' '[:upper:]')
    ARGS+=("-DFETCHCONTENT_SOURCE_DIR_${n}=${d}")
  done
  sandbox-exec -p '(version 1)(allow default)(deny network*)' \
    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DNEREUS_BUILD_TESTS=ON \
      -DENABLE_DFNR=OFF -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
      -DOPUS_URL=/Users/j.j.boyd/.config/nereus/work/deps-cache/nereus-core-pins-0368ff16/opus/opus-940d4e5-with-model.zip \
      -DOPUS_URL_HASH=SHA256=740a5220180aee546f97030118517eedafa7956fdfbc8e8432d91f2d20aac4b7 \
      "${ARGS[@]}"
  sandbox-exec -p '(version 1)(allow default)(deny network*)' cmake --build build --target <targets>
  ```

  Then grep the configure output for "Performing download step"; it must not appear.
- Build single test targets, never the whole suite by default:
  `cmake --build build --target <tst_name> && ctest --test-dir build -R '^<tst_name>$' --output-on-failure`.
  ctest sets offscreen and a per-test home. A direct binary run sets `HOME`,
  `CFFIXED_USER_HOME` and `NEREUS_TEST_HOME` to one scratch folder, `QT_QPA_PLATFORM=offscreen`,
  and passes `-maxwarnings 0`. New tests are registered with `nereus_add_test(<name>)` in
  `tests/CMakeLists.txt` above the `all_tests` block. New sources join the list in the root
  `CMakeLists.txt` next to their neighbors (for example `src/core/SliceStreamAllocator.cpp` at
  `:1091`, `src/gui/setup/hardware/XvtrTab.cpp` at `:2417`).
- UI captures: `cmake --build build --target nereus_visual_preview`, then
  `python3 tests/visual/capture.py --out <run-dir> --scenes '<scene>' --jobs 4`. New scenes go in
  `tests/visual/PreviewScenes.cpp` next to the Setup hardware scenes (`:12770-12807`) and
  `pa-gain` (`:12832`). Captures are looked at, magnified where a detail matters, before a task
  reports them.
- Swift tests: `ios/scripts/swift-test.sh --jobs 2 --filter <SuiteOrTest>`. App tests:
  `ios/scripts/generate-project.sh`, then
  `xcodebuild -project ios/NereusSDR.xcodeproj -scheme NereusSDR -destination 'platform=iOS Simulator,name=iPhone 17' -collect-test-diagnostics never -parallel-testing-enabled NO -jobs 2 test`.
  The simulator lock stays: one simulator run at a time.
- A failed test is never ignored or retried away. A failure under load is a finding: record the
  load average and the assertion.
- Hardware evidence is never claimed from software. The bench checks in Task 23 stay pending
  until a person at the radio reports them.
- JJ's own NereusSDR settings are off limits except read-only logs. The STRIX is read-only to
  agents unless JJ says yes in chat.

## What already exists

- `src/models/Band.h` / `.cpp`: `enum class Band` (`Band2m = 27`, `Count = 28`, `XVTR = 13`),
  `kPerBandStateCount = 15`, `kPerBandStateBands`, `perBandStateSlot`, `bandFromPerBandStateSlot`,
  `hasPerBandState`, `bandLabel` (falls back to `"GEN"`, `:215-217`), `bandKeyName`,
  `bandFromFrequency`, `bandFromName`, `bandFromUiIndex`, `uiIndexFromBand`.
- `src/models/BandDefaults.cpp`: per-band first-visit seed (`Band2m` USB 144.2 MHz at `:190-192`;
  `XVTR` no seed at `:202`).
- `src/core/accessories/AlexController.{h,cpp}`: per-band `txAnt`, `rxAnt`, `rxOnlyAnt` arrays sized
  `kPerBandStateCount`, flags (`rxOutOnTx`, `ext1OutOnTx`, `ext2OutOnTx`, `rxOutOverride`,
  `useTxAntForRx`), `setXvtrActive`, `antennaChanged(Band)`, keys under
  `hardware/<mac>/alex/antenna/<band>/{tx,rx,rxonly}`, `static int rxOnlyLabelSlot(int)`,
  `hl2IoBoardAerials(Band, Band, bool)`.
- `src/core/SkuUiProfile.{h,cpp}`: `rxOnlyLabels` per SKU (BYPS/EXT1/XVTR; EXT2/EXT1/XVTR;
  RX1/RX2/XVTR default).
- `src/core/BoardCapabilities.{h,cpp}`: `adcCount`, `rxFilterChainCount`, `hasAlex`, `hasAlex2`,
  `rxOnly`, `xvtr`, `bypassRelay`, `maxSlices`, `userDdcCountFor`.
- `src/core/SliceStreamAllocator.{h,cpp}`: `configure`, `placeSlice`, `joinStream`, `retuneSlice`,
  `rejoinStream`, `canFoldDown`, `Stream {active, centreHz, sampleRateHz}`.
- `src/models/RadioModel.{h,cpp}`:
  - `applyAlexAntennaForBand(Band, bool)` (`:29060-29193`), `m_lastBand`, `m_keptRxAntennaBand`,
    `crossBandForSlice` (`:27561-27628`), `onMoxHardwareFlipped` (`:37066-37092`).
  - The per-slice antenna handler (`:28599-28661`), `applyTxAntennaFromBoundSlice` (`:29028`).
  - `rejoinCandidateStreams` (`:16579-16656`), `bindSliceToStream` (`:16677`),
    `buildStreamConfigsForCodec` (`:40550-40563`), `publishDdcAssignment` (`:41989`).
  - `transmitSliceBand` (`:9034`), `applyTransmitBand` (`:9066`), `paOnAirBandIndex`
    (`:8161-8187`), `pushTxFrequencyFromTxSlice` (`:27461`), `installBandPlanMoxCheck` (`:26701`),
    `applyDisableHfPaSetting` (`:12427`), `calibrationXvtr` (`:35386`, returns 0).
- `src/models/SliceModel.{h,cpp}`: `setFrequency` (`:498`), `applyFrequency(freq, memory)`
  (`:557`), `m_currentBand`, `m_receiverBand` (the band its settings are saved under), `band()`, `kMaxReceiveFrequencyHz` (`.h:883`), `rxAntenna`/`setRxAntenna`,
  per-slice keys `Slice<N>/...` with the NB migration pattern (`:4584-4614`).
- `src/core/RadioConnection.h`: `AntennaRouting` (`:147-153`), `setAntennaRouting` (`:433`),
  `setPaDisabled` (`:721`).
- `src/core/codec/CodecContext.h`: `txPaDisabled` (`:353`), `ocByte` (`:491`), `rxOnlyAnt` (`:548`),
  `SliceConfig::bandIndex` (`:75`); no transverter field.
- Codecs writing `xvtr_enable` as 0: `P1CodecStandard.cpp:434-440`, `P1CodecHl2.cpp:475-481`,
  `P1RadioConnection::composeCcBankAlexRx` (`:892`), `P2CodecOrionMkII.cpp:326-334`.
- `src/core/OcMatrix.{h,cpp}`: `pinEnabled`, `setPin`, `maskFor` (four arguments, applies one action
  per pin for every band; no groups), `pinAction`,
  `setPinAction`, `enum class TXPinAction { Mox, Tune, TwoTone, MoxTune, MoxTwoTone, TuneTwoTone,
  MoxTuneTwoTone, Count }`, `extCtrlBandIndex`, keys under `hardware/<mac>/oc/...`.
- `src/core/PaProfile.{h,cpp}` (`kBandCount = 14`, fixed field count at `:419`),
  `src/core/PaGainProfile.cpp` (`defaultPaGainsForBand` `:357`, `lookupHfBand` `:295-336`),
  `src/gui/setup/PaSetupPages.{h,cpp}` (`PaGainByBandPage`, `kPaBandCount = 14`).
- `src/models/TransmitModel.{h,cpp}`: power, tune power, limits and FM offset by band;
  `setPowerUsingTargetDbm` (`:2001`).
- `src/core/safety/BandPlanGuard.{h,cpp}` (`checkMoxAllowed` `:921`, mode allow-list `:883-919`),
  `src/core/safety/SwrProtectionController.{h,cpp}` (`setHfPaDisabled`, trip at `:258-265`).
- P2 drive gate: `P2RadioConnection.cpp:4586-4594` (`buildCodecContext`) and `:4955-4963`
  (`composeCmdHighPriorityLegacy`).
- Setup: `src/gui/setup/HardwarePage.cpp` (tabs `:179-200`, gates `:203`, `:383-384`),
  `src/gui/setup/hardware/XvtrTab.{h,cpp}` (hidden), `AntennaAlexAntennaControlTab.cpp`,
  `OcOutputsTab.cpp` (VHF placeholder `:170-186`), `OcOutputsHfTab.cpp`.
- Main window: `MainWindow.cpp` band menu (`:16526`, empty VHF menu `:16537-16541`, Radio >
  Transverters `:15896-15901`); `src/gui/widgets/VfoWidget.{h,cpp}` (the slice flag);
  `src/gui/SliceFlagPresentationBinding.cpp`; `src/gui/AntennaPopupBuilder.cpp`.
- Remote: `src/core/session/StationServer.cpp`, `StationClient.cpp` (band re-derived at
  `:5955-5960`), `StationCatalog.cpp` (`Offer::Transverters` `:908`), `MirrorEnumDomain.cpp`
  (`:234-243`), `BandLinkFit.{h,cpp}` (`band2m`), `src/core/accessories/AlexAntennaFacade.{h,cpp}`.
- CAT and TCI: `src/core/cat/CatGlobalCommands.cpp` (`ZZUA` unavailable `:945`),
  `src/core/cat/CatRxCommands.cpp`, `src/core/TciProtocol.cpp` (`:1107-1108`, `:4119`).
- Gate: `src/core/UnbuiltFeatureList.{h,cpp}` (`Transverters` `.h:68`, `.cpp:53`), `src/gui/UnbuiltFeatures.h`.

## File Structure

**Create**

| Path | Responsibility |
|---|---|
| `src/core/RxJack.h`, `src/core/RxJack.cpp` | `enum class RxJack`, `struct JackRoute`, `jackRoute()`, `jackLabel()`, name round trip for persistence. NereusSDR-original. |
| `src/models/FirstReceiverArbiter.h`, `.cpp` | Pure `firstReceiverOwner()` and conflict computation. NereusSDR-original. |
| `src/models/TransverterTable.h`, `.cpp` | The 14-slot table: fields, persistence, selection, translation, `ifTunable`. Ports `xvtr.cs`. |
| `src/gui/setup/hardware/TransvertersTab.h`, `.cpp` | Setup > Hardware Config > Transverters list and editor. Replaces `XvtrTab`. |
| `src/gui/setup/hardware/OcOutputsTransvertersTab.h`, `.cpp` | OC Outputs > Transverters subtab. |
| `src/core/accessories/TransverterFacade.h`, `.cpp` | Local and remote access to the table, in the `AlexAntennaFacade` pattern. |
| `tests/tst_rx_jack_table.cpp` | Task 1. |
| `tests/tst_slice_rx_jack.cpp` | Task 2. |
| `tests/tst_first_receiver_arbiter.cpp` | Task 4. |
| `tests/tst_band_transverter_slots.cpp` | Task 7. |
| `tests/tst_transverter_table.cpp` | Task 9. |
| `tests/tst_transverter_frequency.cpp` | Task 11. |
| `tests/tst_transverter_tx_wire.cpp` | Task 14. |
| `tests/tst_transverter_link.cpp` | Task 19. |
| `tests/tst_vfo_widget_receive_conflict.cpp` | Task 6. |
| `tests/tst_transverters_tab.cpp` | Task 10. |
| `tests/tst_vfo_widget_transverter.cpp` | Task 13. |
| `tests/tst_transverter_tx_model.cpp` | Task 15. |
| `tests/tst_oc_outputs_transverters_tab.cpp` | Task 17. |
| `docs/architecture/2026-10-25-transverter-bench.md` | Task 23: bench results. |

**Modify** (main ones; each task lists its own)

| Path | Change |
|---|---|
| `src/models/Band.h`, `.cpp`, `BandDefaults.cpp` | VHF0 to VHF13, labels, helpers, per-band slots, seed. |
| `src/models/SliceModel.h`, `.cpp` | Jack, transverter slot, receive conflict, band ownership, admission. |
| `src/models/RadioModel.h`, `.cpp` | Receive routing split, allocator keys, sky and IF boundary, transmit routing, band outputs. |
| `src/core/SliceStreamAllocator.h`, `.cpp` | Input key. |
| `src/core/RadioConnection.h`, `P1RadioConnection.*`, `P2RadioConnection.*` | `setTransverterTx`, `setBandOutputs`, ADC selection, drive gate. |
| `src/core/codec/CodecContext.h` and the P1 and P2 codecs | `xvtrEnable`, `txOnTransverter`, ADC bits. |
| `src/core/OcMatrix.h`, `.cpp` | Groups, actions in `maskFor`, VHF rows. |
| `src/core/PaProfile.*`, `PaGainProfile.cpp`, `src/gui/setup/PaSetupPages.*` | Transverter rows. |
| `src/core/safety/BandPlanGuard.*`, `SwrProtectionController.*` | Transverter arms. |
| `src/gui/widgets/VfoWidget.*`, `src/gui/SliceFlagPresentationBinding.cpp`, `src/gui/MainWindow.cpp` | Flag tag, IF line, conflict line, disabled jack button, band menu row, transmit gating. |
| `src/gui/setup/HardwarePage.cpp`, `AntennaAlexAntennaControlTab.*`, `OcOutputsTab.cpp` | New tabs, column, XVTR rows gone. |
| `src/core/session/*` | Link feature, catalog, enum domain, older peers. |
| `src/core/cat/*`, `src/core/TciProtocol.cpp` | `ZZUA`, `ZZBS`/`ZZBT` V codes, `ZZBG`, `ZZSM`, `calibration_ex`. |
| `ios/NereusApp/Band/BandStackModel.swift`, `ios/NereusApp/Main/PanSheetModel.swift`, `ios/NereusApp/Band/VfoFlagView.swift`, `ios/NereusKit/Sources/NereusModels/StationCatalog.swift` | Phone. |

---

## Task 1: Typed receive jack and the jack table

**Requirements:** spec 5.4 ("Typed jack", "Jack table", "The EXT1/EXT2 rule stays"); AC6 groundwork.

**Files:**
- Create: `src/core/RxJack.h`, `src/core/RxJack.cpp`
- Modify: `CMakeLists.txt` (source list)
- Test: `tests/tst_rx_jack_table.cpp`

**Interfaces:**
- Consumes: `BoardCapabilities`, `SkuUiProfile`.
- Produces:
  ```cpp
  enum class RxJack { SameAsIfBand, Ant1, Ant2, Ant3, RxOnly1, RxOnly2, XvtrIn, Rx2, Hl2AltRx };
  struct JackRoute { int adc{0}; int trxAnt{0}; int rxOnlyAnt{0}; bool offered{false}; };
  JackRoute jackRoute(const BoardCapabilities& caps, const SkuUiProfile& sku, RxJack jack, int bandTrxAnt);
  QString jackLabel(const SkuUiProfile& sku, RxJack jack);   // back-panel name, e.g. "EXT1", "XVTR IN", "RX2"
  QString jackKey(RxJack jack);                               // persistence name, e.g. "RxOnly1"
  std::optional<RxJack> jackFromKey(const QString& key);
  QList<RxJack> offeredJacks(const BoardCapabilities&, const SkuUiProfile&);  // back-panel order
  RxJack jackFromAlexBand(int rxAnt, int rxOnlyAnt);           // AlexController band default -> jack
  ```
  `bandTrxAnt` is the band's ANT for the rx-only and XVTR rows (they keep the band's main ANT).

**Acceptance:**
- 7000D profile: `Ant1..3` give `{adc 0, trxAnt 1..3, rxOnlyAnt 0, offered}`; `RxOnly1` labeled
  "BYPS", `RxOnly2` "EXT1", `XvtrIn` "XVTR IN" with `rxOnlyAnt 3`; `Rx2` gives `{adc 1, offered}`.
- `RxOnly1` and `RxOnly2` keep today's P2 ADC rule: their `adc` equals what
  `P2CodecOrionMkII.cpp:1351-1367` gives for antenna index 6 and 4 today (BYPS is ADC 0, EXT1 is
  ADC 1 on the 7000D profile). A test names this as pending hardware check 1.
- 100D: `Rx2` not offered (`rxFilterChainCount == 1`) though `adcCount == 2`. G2E: not offered.
- HL2 without the I/O board and Atlas: only `Ant1` offered. `Hl2AltRx` is not offered in this task
  (Task 18 adds the I/O board case).
- `SameAsIfBand` is never in `offeredJacks` (it is a transverter input only).
- `jackFromKey(jackKey(j)) == j` for every jack; an unknown key gives `std::nullopt`.
- `jackFromAlexBand(2, 0) == Ant2`; `(1, 2) == RxOnly2`; `(1, 3) == XvtrIn`; `(1, 4)` (rx1 plus xv)
  maps per `AlexController::rxOnlyLabelSlot` to `XvtrIn`.

**Verification:** low risk, pure code. Unit: `tst_rx_jack_table`.

**Execution note (advisory):** opus. No networking. First task; no prerequisites. Could run in
parallel with Task 7.

- [ ] **Step 1:** Write `tst_rx_jack_table` with the cases above for the 7000D, G2, 100D, Hermes,
  HL2 and Atlas profiles, built from the real `BoardCapabilities` and `SkuUiProfile` tables.
- [ ] **Step 2:** Implement `RxJack.{h,cpp}` (header `no-port-check: NereusSDR-original.`). Labels
  come from `SkuUiProfile::rxOnlyLabels`; "XVTR IN" and "RX2" are fixed back-panel names.
- [ ] **Step 3:** Build and run `tst_rx_jack_table`; commit signed.

## Task 2: Per-slice jack, its memory, and Antenna Control as the default

**Requirements:** spec 5.4 ("Per slice", the four bullets); AC5.

**Files:**
- Modify: `src/models/SliceModel.h`, `.cpp` (jack property, keys, migration)
- Modify: `src/models/RadioModel.cpp` (the per-slice antenna handler `:28599-28661`; the
  `antennaChanged` connect `:2933-2994`)
- Modify: `src/gui/MainWindow.cpp` (`:7306` and `onContainerAntennaSelected` `:20164-20192`),
  `src/gui/widgets/VfoWidget.cpp` (`:1139-1165`), `src/gui/applets/RxApplet.cpp` (`:2596-2638`,
  `:2675`), `src/gui/SliceFlagPresentationBinding.cpp` (`:102-104`)
- Test: `tests/tst_slice_rx_jack.cpp`; update `tests/tst_antenna_routing_model.cpp`,
  `tests/tst_slice_persistence_per_band.cpp`

**Interfaces:**
- Consumes: Task 1's `RxJack`, `jackFromAlexBand`, `jackKey`, `jackFromKey`, `offeredJacks`.
- Produces:
  - `RxJack SliceModel::rxJack() const; void SliceModel::setRxJack(RxJack); signal rxJackChanged(RxJack);`
  - Persistence key `Slice<N>/Band<bandKey>/RxJack` (string from `jackKey`).
  - `void RadioModel::resetSliceJacksForBand(Band)` called when an Antenna Control receive cell
    changes.
  - `SliceModel::rxAntenna()` stays as a label getter derived from the jack (UI and remote read it);
    `setRxAntenna(QString)` maps the label to a jack and calls `setRxJack`.

**Acceptance:**
- Two slices on 80 m: A on ANT1, B picks EXT1. A then picks ANT1 again: B stays EXT1, and
  `AlexController::rxOnlyAnt(80m)` is unchanged by either pick.
- Changing the 80 m receive cell in Antenna Control to ANT2: both slices read ANT2, and both
  `Slice<N>/Band80m/RxJack` keys are gone.
- A slice with no `Band<key>/RxJack` takes `jackFromAlexBand(rxAnt(band), rxOnlyAnt(band))`.
- Migration: a stored `Slice<0>/RxAntenna = "EXT1"` and band 20 m becomes
  `Slice<0>/Band20m/RxJack = "RxOnly2"` on a 7000D, and `Slice<0>/RxAntenna` is deleted after load.
- A remembered `Rx2` on a board where `Rx2` is not offered loads as the band default, with no
  warning logged.
- `tst_antenna_routing_model`'s issue #257 cases are rewritten to the new rule (a pick changes only
  that slice). Every other case in it still passes unchanged.

**Verification:** medium risk (persistence, changes a long-standing behavior). Unit:
`tst_slice_rx_jack`, `tst_antenna_routing_model`, `tst_slice_persistence_per_band`,
`tst_rxapplet_antenna_buttons`, `tst_antenna_popup_builder`.

**Execution note (advisory):** opus. Core receive path (antenna selection): early-review group.
Requires Task 1. Not parallel with Tasks 3 to 5 (same files).

- [ ] **Step 1:** Write `tst_slice_rx_jack` with the cases above and update the #257 cases.
- [ ] **Step 2:** Add the jack property and keys to `SliceModel`, using the `restoreInt` fallback
  shape at `SliceModel.cpp:4584-4614`.
- [ ] **Step 3:** Replace the band-wide writes in the per-slice handler with `setRxJack`; route the
  flag, RX applet, meter antenna buttons and spectrum overlay picks through it.
- [ ] **Step 4:** Add `resetSliceJacksForBand` on Antenna Control receive edits.
- [ ] **Step 5:** Build and run the tests above; commit signed.

## Task 3: Stream allocator input key

**Requirements:** spec 5.4 ("Allocator"); AC6.

**Files:**
- Modify: `src/core/SliceStreamAllocator.h`, `.cpp`
- Modify: `src/models/RadioModel.cpp` (`rejoinCandidateStreams` `:16579-16656`,
  `bindSliceToStream` `:16677`, the jack change path)
- Test: `tests/tst_slice_stream_allocator.cpp`, `tests/tst_new_pan_is_its_own_receiver.cpp`

**Interfaces:**
- Consumes: Task 2's `SliceModel::rxJack`, Task 1's `jackRoute`.
- Produces:
  - `Stream` gains `int inputKey{0}`.
  - `placeSlice(double frequencyHz, int inputKey, bool preferOwnStream = false)`,
    `joinStream(int stream, double frequencyHz, int inputKey)`,
    `retuneSlice(int currentStream, bool soleOccupant, bool ddcPinned, double frequencyHz, int inputKey)`,
    `rejoinStream(int currentStream, double frequencyHz, int inputKey, const QVector<int>& candidates)`.
  - `int RadioModel::inputKeyForSlice(const SliceModel&) const`:
    `adc * 10000 + relayJack * 100`, where `relayJack` is `int(RxJack) + 1` for a jack that goes
    through the Alex relays (`trxAnt != 0`, so EXT1 and EXT2 too) and 0 for `Rx2`. Task 11 adds `transverterSlot + 1` (1 to 14) in the last two digits. Constant 0
    on boards with no Alex.

**Acceptance:**
- Two slices at 3.700 MHz with keys 200 and 500: two streams. Same key: one stream.
- A full pool and a slice needing a new key: `Rejected` with a non-empty reason; the slice is not
  co-hosted against its key.
- A slice whose jack changes while co-hosted moves to its own stream through `bindSliceToStream`
  (assert the stream index changes and a DDC assignment is published).
- `rejoinCandidateStreams` returns only streams with an equal key.
- HL2 and Atlas: every placement result equals today's for the existing allocator cases.

**Verification:** high risk (every DDC placement). Unit: `tst_slice_stream_allocator`,
`tst_new_pan_is_its_own_receiver`, `tst_codec_5_slice_assignment`,
`tst_band_change_retunes_ddc_in_ctun`, `tst_connect_routes_first_iq`.

**Execution note (advisory):** opus. Core receive path: early-review group. Requires Task 2.

- [ ] **Step 1:** Extend the allocator tests with the key cases; keep every existing case.
- [ ] **Step 2:** Add the key to the allocator and its callers; change `rejoinCandidateStreams` to
  compare keys.
- [ ] **Step 3:** Re-place the slice on `rxJackChanged` through `bindSliceToStream`.
- [ ] **Step 4:** Build and run the tests above; commit signed.

## Task 4: First-receiver arbitration and receive routing

**Requirements:** spec 5.4 ("Arbitration"); AC7.

**Files:**
- Create: `src/models/FirstReceiverArbiter.h`, `.cpp`
- Modify: `src/models/RadioModel.h`, `.cpp` (`applyAlexAntennaForBand` split, `m_lastBand` and
  `m_keptRxAntennaBand` roles, triggers), `src/models/SliceModel.h`, `.cpp` (`receiveConflict`)
- Test: `tests/tst_first_receiver_arbiter.cpp`; update `tests/tst_antenna_kept.cpp`,
  `tests/tst_radio_model_mox_hardware_flip.cpp`

**Interfaces:**
- Consumes: Tasks 1 to 3.
- Produces:
  ```cpp
  struct ArbiterSlice { int sliceIndex; RxJack jack; bool usesRelays; bool isTx; bool bound; };  // usesRelays = trxAnt != 0
  int firstReceiverOwner(const QVector<ArbiterSlice>& slices, std::optional<RxJack> keptJack);
  struct ReceiveConflict { bool blocked{false}; RxJack wanted{RxJack::Ant1}; RxJack held{RxJack::Ant1};
                           int holderSliceIndex{-1}; bool holderIsTx{false}; };
  ReceiveConflict SliceModel::receiveConflict() const;  // signal receiveConflictChanged()
  void RadioModel::applyReceiveRouting();
  ```

**Acceptance:**
- Slices A (index 0, ANT1) and B (index 1, EXT1), no transmit slice: owner A; B blocked, wanted
  EXT1, held ANT1, holder 0, holderIsTx false.
- Same with B as the transmit slice: owner B; A blocked, holderIsTx true.
- A on `Rx2`, B on ANT2: owner B; A never blocked.
- One slice on EXT1 on a two-ADC board (EXT1 is on ADC 1 in the table): it is the owner and its relay bit is
  sent, byte for byte as today.
- Kept jack (relay listener) present: it wins over both, as `tst_antenna_kept` expects today; that
  test is rewritten to the jack model with the same scenarios.
- The `AntennaRouting` sent on receive equals the owner's `jackRoute` (trxAnt, rxOnlyAnt) with the
  `rxOutOnTx`, `ext1OutOnTx`, `ext2OutOnTx`, `rxOutOverride` and `useTxAntForRx` flags applied as
  `applyAlexAntennaForBand` does today.
- `applyReceiveRouting` runs on: jack change, slice add and remove, transmit slice change, band
  change, the return to receive, connect, and Antenna Control flag changes (one test per trigger
  counting `setAntennaRouting` calls on a fake connection).
- The transmit branch output is unchanged for every existing `tst_radio_model_mox_hardware_flip`
  case.

**Verification:** high risk. Unit: `tst_first_receiver_arbiter`, `tst_antenna_kept`,
`tst_antenna_routing_model`, `tst_radio_model_mox_hardware_flip`, `tst_alex_controller_event_matrix`.

**Execution note (advisory):** opus. Core receive path: early-review group. Requires Task 3.

- [ ] **Step 1:** Write the arbiter tests (pure) and the trigger tests.
- [ ] **Step 2:** Implement `FirstReceiverArbiter` (`no-port-check: NereusSDR-original.`).
- [ ] **Step 3:** Split `applyAlexAntennaForBand`: the transmit branch stays; receive goes through
  `applyReceiveRouting`. `m_lastBand` no longer decides receive; `m_keptRxAntennaBand` becomes a
  kept jack.
- [ ] **Step 4:** Publish `receiveConflict` per slice after each routing pass.
- [ ] **Step 5:** Build and run the tests above; commit signed.

## Task 5: ADC selection on the wire

**Requirements:** spec 5.4 ("ADC selection on the wire", "Regression invariant"); AC8, AC9.

**Files:**
- Modify: `src/models/RadioModel.cpp` (`buildStreamConfigsForCodec` `:40550-40563`)
- Modify: `src/core/codec/P2CodecOrionMkII.cpp` (`:1334-1374`), `src/core/P1RadioConnection.cpp`
  (bank 4 word, `:4264-4273`), `src/core/codec/P1CodecStandard.cpp` (`:1600-1655`)
- Test: `tests/tst_p2_codec_orionmkii.cpp`, `tests/tst_p2_codec_saturn.cpp`,
  `tests/tst_p1_codec_standard.cpp`, `tests/tst_p1_regression_freeze.cpp`,
  `tests/tst_p2_regression_freeze.cpp`

**Interfaces:**
- Consumes: Task 1's `jackRoute().adc`, Task 3's stream keys.
- Produces: `SliceConfig` (or the stream config the codec reads) carries `int adc` explicitly;
  the codec's antenna-index-to-ADC rule moves into the jack table (Task 1) and the codec reads the
  given ADC.

**Acceptance:**
- P2, one slice on `Rx2`: its DDC's two bits in `adcCtrl1/adcCtrl2` are ADC 1; others ADC 0.
- P2, one slice on EXT1 on a 7000D: ADC 1, as today (pending hardware check 1).
- P1 acts only on `RxJack::Rx2`, never on `adc == 1`: one slice on EXT1 leaves the P1 bank 4 word as today.
- P1 Orion class, one slice on `Rx2`: that stream's slot bits set to ADC 1; all other slots keep
  today's default word. With `hardware/<mac>/p1AdcCntrl` set, the override is sent unchanged.
- `tst_p1_regression_freeze` and `tst_p2_regression_freeze` pass with no baseline change.
- `tst_p2_codec_saturn` EXT1 cases (`:139`, `:167`) still pass.

**Verification:** high risk (bytes on the wire). Unit: the five tests above. Hardware: check 1 in
Task 23 (pending).

**Execution note (advisory):** opus. Core receive path and protocol bytes: early-review group.
Requires Task 4.

- [ ] **Step 1:** Add the `Rx2` and override cases to the codec tests.
- [ ] **Step 2:** Pass the ADC per stream from `buildStreamConfigsForCodec`; make the P2 codec use it.
- [ ] **Step 3:** Build the P1 bank 4 word from the default plus `Rx2` slots.
- [ ] **Step 4:** Build and run the five tests; commit signed. Report the early-review group ready.

## Task 6: Slice flag: jack button and the "Not receiving" line

**Requirements:** spec 5.4 (conflict line), 5.10 (flag); AC7 (UI part), AC18 (flag states).

**Files:**
- Modify: `src/gui/widgets/VfoWidget.h`, `.cpp`, `src/gui/SliceFlagPresentationBinding.cpp`
- Modify: `tests/visual/PreviewScenes.cpp` (scene `flag-not-receiving`)
- Test: `tests/tst_vfo_widget_receive_conflict.cpp` (new), visual capture

**Interfaces:**
- Consumes: Task 4's `ReceiveConflict`, Task 1's `jackLabel`.
- Produces: `VfoWidget::setReceiveConflict(const QString& text)` (empty hides the line).

**Acceptance:**
- B blocked by the transmit slice A on XVTR IN: the line reads exactly
  "Not receiving: the first receiver is listening on XVTR IN for the transmit slice. This slice
  needs ANT2." With a non-transmit holder: "... for slice A. ...".
- Look: the flag's existing output-notice convention (`m_outputNotice`,
  `src/gui/widgets/VfoWidget.cpp:2076-2082`): `kAmberText` from
  `src/gui/styles/WorkspacePalette.h`, `font-size: 10px`, word wrap, no fill, at the foot of the
  flag, as in the mockup.
- The line clears when the conflict ends.
- Capture `flag-not-receiving` looked at and matching the mockup's main window view.

**Verification:** medium (UI). Unit test for the text; UI capture for the look; JJ looks at the
capture.

**Execution note (advisory):** opus. Requires Task 4. May run in parallel with Task 5 in a
worktree (different files), building only when admitted.

- [ ] **Step 1:** Test the text for both holder cases and the clear.
- [ ] **Step 2:** Add the line to `VfoWidget` at the foot of the flag as a word-wrapped `QLabel`
  styled exactly like `m_outputNotice` (`color: kAmberText; font-size: 10px;`), hidden when empty;
  bind it in `SliceFlagPresentationBinding`.
- [ ] **Step 3:** Add the preview scene, capture it, look at it; commit signed.

## Task 7: Bands VHF0 to VHF13 and per-band state

**Requirements:** spec 5.2 (all bullets except PaProfile and the seed); AC3.

**Files:**
- Modify: `src/models/Band.h`, `src/models/Band.cpp`
- Modify: `src/core/accessories/AlexController.h`, `.cpp`, `src/core/accessories/AlexAntennaFacade.h`,
  `.cpp` (list parse at `:195`), `src/models/TransmitModel.h`, `.cpp` (arrays `.h:3064-3093`, link
  JSON `.cpp:1122-1160`), `src/core/StepAttenuatorController.h`, `.cpp` (`:2517-2776`),
  `src/models/PanadapterModel.cpp` (`:158, 419, 464, 480`), `src/models/SliceModel.cpp`
  (band memory), `src/core/session/SessionCommandDispatcher.cpp` (`:1533, 6007, 6047`)
- Modify: `src/gui/setup/hardware/AntennaAlexAntennaControlTab.cpp` (row order `:209`, drop the XVTR
  row), `src/gui/setup/hardware/OcOutputsHfTab.cpp` (`:144`, drop the XVTR row),
  `src/gui/SetupDescriptionService.cpp` (`:675`)
- Test: `tests/tst_band_transverter_slots.cpp`; update `tests/tst_band_2m.cpp` (`:41`, `:94`),
  `tests/tst_band_2m_stores.cpp`, `tests/tst_band_from_name.cpp`, `tests/tst_band_link_fit.cpp`,
  `tests/tst_hl2_io_board_tab_n2adr.cpp` (`:39`)

**Interfaces:**
- Consumes: nothing.
- Produces:
  ```cpp
  // Band.h, appended after Band2m:
  VHF0, VHF1, ..., VHF13,  // From Thetis Console/enums.cs:295-308 [v2.10.3.15]; appended, never renumber
  Count = 42,
  constexpr int kTransverterCount = 14;
  constexpr int kPerBandStateCount = 29;   // slots 15..28 = VHF0..VHF13
  Band bandForTransverterSlot(int slot);   // VHF0 + slot; Band::Count when out of range
  int transverterSlotForBand(Band b);      // -1 for non-transverter bands
  bool isTransverterBand(Band b);
  ```
  `bandLabel` and `bandKeyName` give `"VHF0"`..`"VHF13"`; `bandFromName` accepts them.

**Acceptance:**
- `Band::Count == 42`, `Band::VHF0 == 28`, `Band::VHF13 == 41`; every older band keeps its number.
- `bandKeyName(Band::VHF5) == "VHF5"`; no band in `[0, Count)` returns `"GEN"` except `GEN`.
- `perBandStateSlot(VHF0) == 15`, `bandFromPerBandStateSlot(28) == VHF13`,
  `hasPerBandState(VHF7)`.
- Round trip per store: set a distinct value on VHF3 (TX power, tune power, power limit, tune
  limit, FM offset, TX antenna, RX1 and RX2 step attenuator, display grid max and min, slice band
  memory), save, reload: VHF3 has it and GEN does not.
- RX2 step attenuator memory now covers 2 m and VHF bands (`!hasPerBandState` replaces
  `>= SwlFirst`).
- Antenna Control and OC Outputs HF list no XVTR row.
- Link JSON from an older peer with 15 or 14 entries still parses; the dispatcher refusal text no
  longer names XVTR.
- `bandFromFrequency` never returns a VHF band.

**Verification:** medium risk (persistence across many stores). Unit: the tests above plus
`tst_alex_controller`, `tst_transmit_setup_block_tx`, `tst_antenna_control_tab`.

**Execution note (advisory):** opus. Large mechanical-with-judgment task. No prerequisites; can
run in a worktree in parallel with Tasks 1 to 6 (it does not touch their files except
`AlexController` and `SliceModel`; if those overlap, it waits for Task 2).

- [ ] **Step 1:** Labels and helpers first, with their tests, so no store can write to GEN keys.
- [ ] **Step 2:** Grow `kPerBandStateCount` and the slot maps; walk every store above.
- [ ] **Step 3:** Remove the XVTR rows from the two grids.
- [ ] **Step 4:** Build and run the tests above; commit signed.

## Task 8: PA profile and PA Gain rows for transverters

**Requirements:** spec 5.2 (PaProfile), 5.6 (drive gain and adjust, board defaults), 5.10 (PA
Gain); AC4.

**Files:**
- Modify: `src/core/PaProfile.h`, `.cpp`, `src/core/PaGainProfile.cpp` (`:295-336`, `:357`),
  `src/core/PaProfileManager.cpp`, `src/gui/setup/PaSetupPages.h`, `.cpp` (rows `:635-700`,
  `currentOnAirBandIndex` `:1046`), `src/models/RadioModel.cpp` (`:6101, 8187, 8795`,
  `paOnAirBandIndex` `:8161-8187`)
- Modify: `tests/visual/PreviewScenes.cpp` (`pa-gain` shows the transverter rows)
- Test: `tests/tst_pa_profile.cpp`

**Interfaces:**
- Consumes: Task 7's bands and helpers.
- Produces: `PaProfile` rows for VHF0..VHF13 (gain plus 9 adjusts each);
  `float defaultPaGainForBand(HPSDRModel, Band)` returns the transverter defaults below;
  `paOnAirBandIndex` maps a transverter band to its row.

**Acceptance:**
- Defaults for VHF0..VHF13 read from Thetis before writing: 63.1 on 7000D, G2, G2E, Anvelina, Red
  Pitaya; 56.2 on the other Thetis models (`Console/clsHardwareSpecific.cs:476-501, 680-758`);
  38.8 on HL2 (mi0bot `clsHardwareSpecific.cs:768-796`). Each value cited as a named `constexpr`.
- A profile string in today's field count loads, with transverter rows at the board defaults; a new
  string round-trips all 14 rows; any other field count is refused as today.
- PA Gain by Band loses its XVTR row and shows one row per used slot after WWV, with no section
  header (the table has none, and no 2 m row), named (from Task 9; until then by `VHF<n>` label), and "receive
  only" in place of the gain for a receive-only transverter (wired in Task 10).
- Capture `pa-gain` looked at.

**Verification:** medium. Unit: `tst_pa_profile`, `tst_pa_gain_profile`. UI capture.

**Execution note (advisory):** opus. Requires Task 7. Parallel with Tasks 9 and 10 in a worktree.

- [ ] **Step 1:** Read the cited Thetis and mi0bot default tables; write the default and load tests.
- [ ] **Step 2:** Extend `PaProfile`, its serializer and `PaGainProfile` defaults.
- [ ] **Step 3:** Extend the page and `paOnAirBandIndex`.
- [ ] **Step 4:** Build, test, capture; commit signed.

## Task 9: The transverter table

**Requirements:** spec 5.1 (all); AC1, AC2.

**Files:**
- Create: `src/models/TransverterTable.h`, `.cpp`
- Modify: `src/core/BoardCapabilities.h`, `.cpp` (`receives2m`)
- Modify: `src/models/RadioModel.h`, `.cpp` (own it, load and save per MAC), `CMakeLists.txt`,
  `docs/attribution/THETIS-PROVENANCE.md`
- Test: `tests/tst_transverter_table.cpp`

**Interfaces:**
- Consumes: Task 1's `RxJack`, Task 7's helpers.
- Produces:
  ```cpp
  enum class TransmitThrough { XvtrOutput, AntennaOutput, ReceiveOnly };
  struct Transverter {
      bool used{false}; bool enabled{false}; QString name;
      double beginMhz{0.0}; double endMhz{0.0}; double loMhz{0.0}; double loErrorKhz{0.0};
      double rxGainDb{0.0}; RxJack input{RxJack::SameAsIfBand};
      TransmitThrough txThrough{TransmitThrough::XvtrOutput};
  };
  class TransverterTable : public QObject {
      const Transverter& slot(int) const;
      bool setSlot(int, const Transverter&);          // false, unchanged, when invalid (below)
      int addSlot();                                   // lowest free slot, or -1
      void removeSlot(int);                            // emits slotRemoved(int) for store resets
      int selectFor(double skyHz, int currentSlot) const;
      double toIfHz(int slot, double skyHz) const;
      double toSkyHz(int slot, double ifHz) const;
      bool ifTunable(int slot, const BoardCapabilities&) const;
      bool tunePowerFromTransverter() const; void setTunePowerFromTransverter(bool);
      void load(const QString& mac); void save() const;
  signals: void slotChanged(int); void slotRemoved(int); void tunePowerFromTransverterChanged(bool);
  };
  ```

**Acceptance:**
- `toIfHz` on 144H (LO 116, error 0): 144.120 MHz gives 28.120 MHz. With error 1.5 kHz:
  28.1215 MHz. `toSkyHz(toIfHz(x)) == x` to 1 Hz across each range.
- 1296 (LO 1152): 1296.050 gives 144.050.
- `selectFor(145e6, slot of 144V)` returns 144V; `selectFor(144.12e6, -1)` returns 144H (lowest);
  a disabled slot is never returned; a frequency outside every range returns -1; range ends are
  inclusive.
- `setSlot` refuses `beginMhz >= endMhz`, a name of 0 or more than 5 characters, an LO error
  outside -1000..1000, and enabling a slot whose `ifTunable` is false.
- `ifTunable`: 144H on a 7000D true; 1296 (IF 144-146) true on a 7000D and false on an HL2 if the
  HL2 does not receive 2 m. Nothing records this today: this task adds
  `BoardCapabilities::receives2m`, true only for a board with a cited source, false otherwise.
- Persistence round trip of every field under `hardware/<mac>/Transverters/Slot<n>/...` with
  `Input` and `TransmitThrough` stored as names; old `xvtr/row<n>/...` keys deleted on load.
- `removeSlot(1)` leaves slots 0 and 2 where they were.

**Verification:** medium. Unit: `tst_transverter_table`.

**Execution note (advisory):** opus. Ports `Console/xvtr.cs` (`XVTRFreq` `:5314-5325`,
`TranslateFreq` `:5336-5350`): the file gets xvtr.cs's header byte for byte and a provenance row.
Requires Tasks 1 and 7.

- [ ] **Step 1:** Read `xvtr.cs:5314-5350, 5582, 5605, 2794-2811`; write the tests.
- [ ] **Step 2:** Implement the table with the header and cites.
- [ ] **Step 3:** Own it in `RadioModel`, load on connect per MAC, save on the debounced save.
- [ ] **Step 4:** Build and run; commit signed.

## Task 10: Setup: Transverters tab and Antenna Control column

**Requirements:** spec 5.10 (Transverters tab, Antenna Control, PA Gain receive only), 6 (editor
errors, overlap note); AC18 (Setup pages).

**Files:**
- Create: `src/gui/setup/hardware/TransvertersTab.h`, `.cpp`
- Modify: `src/gui/setup/HardwarePage.cpp` (replace `XvtrTab` at `:179/190, 228, 340, 352`; gate at
  `:203, 383-384`), `src/gui/setup/hardware/AntennaAlexAntennaControlTab.cpp` (new column),
  `src/gui/setup/PaSetupPages.cpp` (receive only), `CMakeLists.txt`
- Delete: `src/gui/setup/hardware/XvtrTab.h`, `.cpp` (the spec retires it)
- Modify: `tests/visual/PreviewScenes.cpp` (scenes `setup-transverters`, `setup-antenna-control`)
- Test: `tests/tst_transverters_tab.cpp` (new), `tests/tst_hardware_page_capability_gating.cpp`,
  `tests/tst_hardware_page_persistence.cpp`

**Interfaces:**
- Consumes: Task 9's table, Task 1's `offeredJacks` and `jackLabel`, Task 8's PA rows.
- Produces: the tab, reading and writing through `TransverterFacade` once Task 19 exists; until
  then directly through `RadioModel::transverterTable()`.

**Acceptance:**
- Matches the mockup's Setup view: the tab sits between OC Outputs and Calibration; the list
  (enabled box, name, range, LO, jack, route), "N of 14", Add (disabled at 14 with the reason) and
  Remove, the TUNE setting, and the editor's four groups, all in the existing Setup widgets.
- The IF line for 144H reads "IF 28.000 to 30.000 MHz, on the 10m row. The radio can tune it." in
  the green help style; when the board cannot tune it, "... The radio cannot tune this IF, so it
  stays off." in amber, and the enabled box refuses with that reason.
- 144H and 144V enabled with the same range: the editor shows "Overlaps 144V; typed frequencies
  pick 144H unless a slice is already on 144V." (spec 6).
- The input menu lists "Same as the IF band" then `offeredJacks` in back-panel order; the help
  under it says "Lands on the first receiver." or "Lands on the second receiver (RX2 jack).", with
  "Uses the <band> row in Antenna Control." first for "Same as the IF band".
- "Transmit through" is three radio buttons; Receive only disables (never hides) drive gain, power,
  drive adjust and the TX pins; on HL2 the first choice reads "RF output, radio PA off".
- Band output pins: RX and TX rows P1 to P7, the help line, and "Open OC Outputs" opening the
  Transverters subtab.
- Drive gain and drive adjust edit the active PA profile's row (same values as PA Gain).
- Overlapping enabled ranges show the overlap note from spec 6.
- Antenna Control loses the XVTR row in both grids; the RX grid's columns close up and a new
  Transverters column names the transverters that use each row (spec 5.10).
- The tab is gated by `Transverters` until Task 23.
- Captures `setup-transverters` and `setup-antenna-control` looked at against the mockup.

**Verification:** medium (UI). Unit for the binding and validation; UI captures; JJ looks.

**Execution note (advisory):** opus. Requires Tasks 8 and 9.

- [ ] **Step 1:** Tests for list, validation, jack menu, route control and PA binding.
- [ ] **Step 2:** Build the tab in the workspace look (the existing Setup widgets and palette),
  following the mockup.
- [ ] **Step 3:** Wire it into `HardwarePage`; delete `XvtrTab`; add the Antenna Control column.
- [ ] **Step 4:** Scenes, capture, look; commit signed.

## Task 11: Sky and IF boundary, admission, band ownership

**Requirements:** spec 5.3 (all), 5.1 (selection rule, V1), 5.2 (band seed), 5.4 ("While on a transverter"), 6 (disabled or
removed transverter); AC1 in the running model.

**Files:**
- Modify: `src/models/SliceModel.h`, `.cpp` (transverter slot, `band()`, `maxReceiveFrequencyHz`,
  `setFrequency` selection)
- Modify: `src/models/RadioModel.cpp` (conversion at `:16297, 24491, 24664, 27080, 27461, 34343,
  35587`; the 26 band-from-frequency sites; input key adds the slot; pan axis offset)
- Modify: `src/models/BandDefaults.cpp` (transverter seed), `src/gui/widgets/VfoWidget.cpp`
  (`:1345, 4870, 4893, 5184`), `src/gui/instruments/FrequencyInstrument.cpp` (`:756`),
  `src/models/NotchModel.h` (`:245`), `src/core/session/StationClient.cpp` (`:5955-5960`)
- Modify: `src/core/DeviceLayoutStore.cpp` (`:54`), `src/core/ReceiveLayoutStore.cpp` (`:169`),
  `src/core/cat/CatReporter.cpp` (`:204`), `src/core/cat/CatRxCommands.cpp` (`:837`)
- Modify: the slice band sites outside `RadioModel` that spec 5.3 lists (`MainWindow.cpp`,
  `ContainerButtonDispatcher.cpp`, `VfoDisplayItem.cpp`, `StationReceivers.cpp`,
  `TwoToneController.cpp`); the band stack and hot key ones are Task 22's
- Test: `tests/tst_transverter_frequency.cpp`

**Interfaces:**
- Consumes: Tasks 3, 7, 9.
- Produces:
  - `int SliceModel::transverterSlot() const; void setTransverterSlot(int); signal transverterSlotChanged(int);`
  - `double SliceModel::maxReceiveFrequencyHz() const;`
  - `double RadioModel::ifHzForSlice(const SliceModel&, double skyHz) const;` and its inverse.
  - `inputKeyForSlice` gains the slot.

**Acceptance:**
- Typing 144.120 on an HF slice selects 144H (lowest covering), sets `band() == VHF0`, and the
  receiver frequency pushed to a fake connection is 28.120 MHz.
- On 144V, typing 145.000 stays on 144V.
- A slice put on `Band2m` by its button and tuned from 144.100 to 144.200 stays on `Band2m`;
  a call that names `Band2m` goes there and never to 144H (AC20).
- `streamCentreHz()` and `streamCentreChanged` for a stream on 144H read sky frequencies, and a
  recording made there names 144 MHz; the allocator and the connection see the IF (AC23).
- A receiver layout with a slice on 144H saves and restores it on 144H; with 144H disabled it
  restores at the IF on the IF band (AC23).
- Typing 150.000 with no covering transverter is refused as today's admission refuses above
  61.44 MHz (148 MHz is 2 m's top on boards with 2 m).
- RIT +500 Hz on 144H: the pushed IF is 28.1205 MHz.
- The panadapter axis for a stream on 144H reads sky frequencies (center = IF center + 116 MHz).
- Two slices on 144H and 144V at one frequency land on two streams (keys differ by slot and jack).
- First visit to a transverter band goes to the middle of its range in USB
  (`console.cs:45708-45726`).
- Disabling 144H while a slice is on it moves the slice to 28.120 MHz on 10 m with 10 m's jack.
- Every listed band-from-frequency site uses `slice->band()`; a test asserts the transmit band of a
  slice on 1296 is VHF2, not 2 m.
- The remote window keeps the slice's band from the server, not from frequency.

**Verification:** high (frequency on the wire). Unit: `tst_transverter_frequency`, plus
`tst_slice_stream_allocator`, `tst_p1_regression_freeze`, `tst_p2_regression_freeze` (unchanged
with no transverter).

**Execution note (advisory):** opus. Touches the receive path (frequency pushed to DDCs). Requires
Tasks 3, 7, 9.

- [ ] **Step 1:** Tests above, against a fake connection.
- [ ] **Step 2:** Slot and band ownership in `SliceModel`; the selection rule in `setFrequency`.
- [ ] **Step 3:** One conversion helper used at every push site; allocator works in IF.
- [ ] **Step 4:** Replace the band-from-frequency sites and the 61.44 MHz clamps.
- [ ] **Step 5:** Build, run; commit signed.

## Task 12: Receiving on a transverter

**Requirements:** spec 5.5 (all); AC15.

**Files:**
- Modify: `src/models/RadioModel.h`, `.cpp`: the transverter offset joins the receive calibration
  part of `rxMeterOffsetDb()` (`RadioModel.h:5193-5219`, whose comment already says "the XVTR offset
  rides a future transverter epic"), per receiver as Thetis's `RXCalibrationOffset` does for RX1
  and RX2; "same as the IF band" jack resolution; filters and TX antenna by the IF band;
  `calibrationXvtr` (`:35386`)
- Modify: every consumer of `rxMeterOffsetDb()` and its receiver-2 counterpart (`MeterPoller`, the
  panadapter level scale, squelch, peak readout); list them with
  `grep -rn "rxMeterOffsetDb" src` and cover each in the test
- Test: `tests/tst_level_calibration.cpp`, `tests/tst_transverter_frequency.cpp`

**Interfaces:**
- Consumes: Tasks 4, 9, 11.
- Produces: `double RadioModel::transverterGainOffsetDb(int sliceId) const` (negative of the
  transverter's gain, 0 when not on one), included in the slice's calibration offset;
  `RxJack RadioModel::effectiveJack(const SliceModel&) const` resolving `SameAsIfBand`.

**Acceptance:**
- A slice on 144H (gain 40): S-meter, display scale reference, squelch threshold, peak readout read
  40 dB lower than the same signal on 10 m; `calibrationXvtr` for its receiver returns -40.
- 144H with `SameAsIfBand` and the 10 m row (rx ANT2, XVTR ticked): effective jack `XvtrIn`; the
  same row with XVTR ticked but the slice on 10 m without a transverter: `Ant2`.
- 1296 with `SameAsIfBand` uses the 2 m row.
- Alex filters and the TX antenna for a slice on 144H are those of 28.120 MHz (10 m row).

**Verification:** medium. Unit: the tests above.

**Execution note (advisory):** opus. Ports the offset path from `console.cs:21062-21078` and
`xvtr.cs:5605`, and the XVTR box rule from `Console/HPSDR/Alex.cs:350-365`: cite and carry
headers as the Global Constraints say. Requires Tasks 4, 9, 11.

- [ ] **Step 1:** Read the cited Thetis lines; write the tests.
- [ ] **Step 2:** Implement the offset and the jack resolution; route filters and TX antenna by IF.
- [ ] **Step 3:** Build, run; commit signed.

## Task 13: Band menu and slice flag on a transverter

**Requirements:** spec 5.10 (band menu, flag), 5.4 (disabled jack button); AC18 (band menu and
flag).

**Files:**
- Modify: `src/gui/MainWindow.cpp` (band menu `:16526-16541`; Radio > Transverters `:15896-15901`
  opens the Transverters tab), the pan BAND flyout, `src/gui/widgets/VfoWidget.h`, `.cpp`,
  `src/gui/SliceFlagPresentationBinding.cpp`
- Modify: `tests/visual/PreviewScenes.cpp` (scenes `band-menu-transverters`, `flag-transverter`,
  `flag-transverter-receive-only`)
- Test: `tests/tst_vfo_widget_transverter.cpp` (new)

**Interfaces:**
- Consumes: Tasks 9, 11, 12.
- Produces: `VfoWidget::setTransverter(const QString& name, bool receiveOnly, double ifHz, const QString& jack)`
  (empty name clears).

**Acceptance:**
- The pan BAND flyout shows a row of transverter buttons after WWV, one per used slot in the
  flyout's own 48 x 26 buttons, named as set up; it acts on that pan's slice.
- The menu bar's Band menu shows a Transverters submenu in place of the hidden "&VHF" one
  (`MainWindow.cpp:16537-16541`); it acts on the active slice.
- In both, a disabled transverter is disabled with "Turned off in Setup"; a click moves the slice
  to the transverter (to its remembered frequency, or the middle of the range if that is outside).
- The flag shows the amber name tag in the header after the TX badge, in the SPLIT badge's place
  (its 36 x 18 geometry, header spacing 2, `kBadgeWarnBg`, `kAmberBorder`, `kAmberText`; outlined and dashed when receive only),
  and under the header the IF line "IF 28.120000 MHz · Jack XVTR IN" in the access-line
  convention, matching the mockup.
- Above 1 GHz the frequency reads as `updateFreqLabel` already formats it ("1297.000.000").
- The receive antenna button shows the transverter's jack and is disabled with "Set by 144H in
  Setup". `m_rxAntBtn`'s flat style (`VfoWidget.cpp:879-887`) has no disabled rule today, so add
  `QPushButton:disabled { color: kTextInactive; }` to it; the disabled button must read grey, not
  `#4488ff`.
- Captures looked at against the mockup.

**Verification:** medium (UI). Unit for state; UI captures; JJ looks.

**Execution note (advisory):** opus. Requires Tasks 11 and 12.

- [ ] **Step 1:** Tests for the menu row and flag states.
- [ ] **Step 2:** Implement the flyout row, the menu-bar submenu, the tag, the IF line and the
  disabled button.
- [ ] **Step 3:** Scenes, capture, look; commit signed.

## Task 14: Transmit routing on the wire

**Requirements:** spec 5.6 ("TransmitThrough", "Connection interface", "P2 drive gate"); AC10, AC12.

**Files:**
- Modify: `src/core/RadioConnection.h` (new virtual), `src/core/P1RadioConnection.h`, `.cpp`
  (`:3664`, `:4573`, `composeCcBankAlexRx` `:892`), `src/core/P2RadioConnection.h`, `.cpp`
  (`:2127`, `:4586-4594`, `:4955-4963`, `buf[58]` `:4894`)
- Modify: `src/core/codec/CodecContext.h`, `src/core/codec/P1CodecStandard.cpp` (`:434-440`,
  `:513`), `src/core/codec/P1CodecHl2.cpp` (`:475-481`, `:236-263`),
  `src/core/codec/P2CodecOrionMkII.cpp` (`:326-334`, `:330`, `:486`, `:622`)
- Test: `tests/tst_transverter_tx_wire.cpp`; update `tests/tst_p1_codec_standard.cpp`,
  `tests/tst_p1_codec_hl2.cpp`, `tests/tst_p2_codec_orionmkii.cpp`, `tests/tst_p2_codec_saturn.cpp`,
  `tests/tst_p2_drive_level_wire.cpp`, `tests/tst_disable_hf_pa.cpp`

**Interfaces:**
- Consumes: nothing from earlier tasks at the connection layer.
- Produces:
  ```cpp
  struct TransverterTx { bool onTransverter{false}; bool relay{false}; bool paOff{false}; };
  virtual void RadioConnection::setTransverterTx(TransverterTx tx);  // queued from RadioModel
  // CodecContext:
  bool xvtrEnable{false};
  bool txOnTransverter{false};
  ```
  PA disabled on the wire = `m_paDisabled || transverterTx.paOff`.

**Acceptance:**
- `relay = true`: P1 frame with `C0 & 0xFE == 0x24` has C2 bit 0 set
  (`ChannelMaster/networkproto1.c:657-663`); P2 high-priority byte 1400 bit 0 set
  (`ChannelMaster/network.c:1028`). Both clear otherwise. HL2 bank 16 the same (mi0bot
  `networkproto1.c:1157`).
- `paOff = true`: P1 frame `0x12` C3 bit 7 shows PA disabled as `networkproto1.c:578-586` encodes
  `prn->tx[0].pa`; P2 byte 58 as `network.c:904`; HL2 through the Apollo bit
  (`P1CodecHl2.cpp:233-247`, mi0bot `netInterface.c:623-633`).
- `Disable HF PA` on and `paOff` false: PA disabled (existing behavior wins).
- P2 drive gate: transmit at 144.050 MHz with `txOnTransverter` true gives nonzero drive; with it
  false, zero (today's 2 m behavior); GEN and WWV unchanged.
- Regression freezes pass unchanged with the default `TransverterTx`.
- CW: with the PA off and the relay on, the P2 CW fields and P1 banks 12 to 14 are unchanged from
  HF; only the relay, PA and drive bytes differ.

**Verification:** high (makes RF; protocol bytes). Unit byte-lock tests above. Hardware: checks 2,
3 and 4 in Task 23 (pending).

**Execution note (advisory):** opus. Transmit path: early-review group. Read the cited
ChannelMaster lines first; the codec files already carry their headers, so check whether
`networkproto1.c` and `network.c` headers are present and add them if not. No prerequisites at
this layer; can run in a worktree parallel with Tasks 7 to 13 (different files), building only
when admitted.

- [ ] **Step 1:** Byte-lock tests for each case above.
- [ ] **Step 2:** Add the struct, the virtual and the context fields; write `xvtrEnable` where 0 is
  written today; OR the PA bit.
- [ ] **Step 3:** Key the P2 drive gate on `txOnTransverter`.
- [ ] **Step 4:** Build and run the tests; commit signed. Report the early-review group ready.

## Task 15: Transmit routing in the model

**Requirements:** spec 5.6 ("The transmit slice decides", ReceiveOnly, drive, power, TUNE); AC11.

**Files:**
- Modify: `src/models/RadioModel.cpp` (push `TransverterTx` on transmit-slice, transverter and
  route changes and before the MOX flip in `onMoxHardwareFlipped` `:37066-37092`; PA gain lookup by
  the transmit band; power load on the transmit band; ReceiveOnly refusals for MOX, TUNE, 2-Tone,
  VOX and PTT)
- Modify: `src/models/TransmitModel.cpp` (`setPowerUsingTargetDbm` `:2001` uses the transverter
  band; TUNE power with the setting)
- Modify: `src/gui/MainWindow.cpp` and the TX applet's MOX, TUNE, VOX and 2-Tone buttons (disabled
  with the reason, in the applet's existing disabled look, as SWR Prot shows it)
- Test: `tests/tst_transverter_tx_model.cpp` (new), `tests/tst_radio_model_mox_hardware_flip.cpp`

**Interfaces:**
- Consumes: Tasks 8, 9, 11, 14.
- Produces: `std::optional<QString> RadioModel::transmitRefusalReason() const` (the receive-only
  reason) used by the TX controls.

**Acceptance:**
- Transmit slice on 144H (`XvtrOutput`): the fake connection receives
  `{onTransverter true, relay true, paOff true}` before the MOX flip; on 1296 `AntennaOutput`:
  `{true, false, false}`; on HF: `{false, false, false}`.
- Moving the transmit slice from 144H to 20 m pushes the HF struct before the next key-down.
- The struct is pushed when the transmit slice or its transverter changes, not only at the MOX flip,
  and the CW keyer gate stays closed until it has been sent (AC24). Files:
  `src/models/CwKeyerController.h`, `.cpp`; tests `tst_cw_keyer_controller`, `tst_cw_keyer_gate`.
- `CwKeyerController::txOnTransverterBand()` (`CwKeyerController.h:129`, returns false today) answers
  from the transmit slice, so QSK is refused on a transverter with its existing words.
- Transmit slice on 144V (receive only): MOX, TUNE, 2-Tone, VOX and PTT refused; the controls are
  disabled with "144V is receive only" (`console.cs:15312-15334`, `:25470`, `:29378-29382`).
- Drive on 144H uses VHF0's PA gain (59.0 in OZ1CT's profile), never 10 m's
  (`console.cs:6452`, `:46801-46811`).
- RF Power slider: on 144H it loads VHF0's remembered power; moving it stores to VHF0.
- TUNE with `tunePowerFromTransverter` on: TUNE on 144H uses and stores VHF0's power; off: the
  band's tune power (`console.cs:46790-46795`).

**Verification:** high. Unit: the tests above, `tst_transmit_setup_block_tx`.

**Execution note (advisory):** opus. Transmit path: early-review group. Requires Tasks 8, 9, 11, 14.

- [ ] **Step 1:** Tests above.
- [ ] **Step 2:** Push `TransverterTx` from the transmit slice at the same points the transmit
  antenna is applied today.
- [ ] **Step 3:** Receive-only refusals and control states.
- [ ] **Step 4:** PA gain, power and TUNE power by the transmit band.
- [ ] **Step 5:** Build, run; commit signed.

## Task 16: Transmit safety

**Requirements:** spec 5.7 (all); AC13.

**Files:**
- Modify: `src/core/safety/BandPlanGuard.h`, `.cpp` (`checkMoxAllowed` `:921`),
  `src/models/RadioModel.cpp` (`installBandPlanMoxCheck` `:26701`,
  `bandPlanCheckForTxSlice` `:26796`, `:26828`, `:26911`)
- Modify: `src/core/safety/SwrProtectionController.h`, `.cpp` (`:258-265`)
- Test: `tests/tst_band_plan_guard.cpp`, `tests/tst_swr_protection_controller.cpp`

**Interfaces:**
- Consumes: Tasks 9, 11, 15.
- Produces: `BandPlanGuard::checkMoxAllowed` takes an optional transverter range
  (`std::optional<std::pair<double,double>>`); `SwrProtectionController::setTransverterXvtrOutput(bool)`.

**Acceptance:**
- On 144H: 145.999 MHz allowed; 146.001 refused with "Outside 144H's range"; extended transmit on
  does not change either.
- Mode allow-list unchanged: CW allowed on a transverter inside its range, checked on the carrier
  alone; FM still refused.
- The MOX check and the CW gate both get the transverter answer from `bandPlanCheckForTxSlice`.
- SWR: a trip condition while `setTransverterXvtrOutput(true)` does not trip; with
  `AntennaOutput` it trips as on HF; `setHfPaDisabled` keeps its bypass.

**Verification:** high (safety). Unit: the two tests.

**Execution note (advisory):** opus. Transmit safety: early-review group. Intentional difference
from Thetis (`console.cs:6780-6781, 6818, 26109`); the code comment says so and cites them.
Requires Task 15.

- [ ] **Step 1:** Tests above.
- [ ] **Step 2:** Implement both arms; feed them from `RadioModel`.
- [ ] **Step 3:** Build, run; commit signed. Report the early-review group ready.

## Task 17: Band outputs

**Requirements:** spec 5.8 (all), 5.10 (OC Outputs); AC14.

**Files:**
- Modify: `src/core/OcMatrix.h`, `.cpp` (groups in `pinAction`, `setPinAction` and
  `adjustForTxAction` `:226`; VHF rows; keys; `extCtrlBandIndex` `.h:228-243`). `maskFor` already
  has the signature below and applies the actions
- Modify: `src/core/RadioConnection.h`, `src/core/P1RadioConnection.cpp` (`:4618-4635`, `:3159`),
  `src/core/P2RadioConnection.cpp` (`:2296-2341`; remove `ocBandFrequencyHz`)
- Modify: `src/models/RadioModel.cpp` (compute and push masks; `bandOutputsBand` `:22229`)
- Create: `src/gui/setup/hardware/OcOutputsTransvertersTab.h`, `.cpp`
- Modify: `src/gui/setup/hardware/OcOutputsTab.cpp` (`:170-186`), `src/gui/setup/hardware/OcOutputsHfTab.cpp`
  (actions now per group), `tests/visual/PreviewScenes.cpp` (scene `setup-oc-transverters`)
- Test: `tests/tst_oc_matrix.cpp`, `tests/tst_oc_outputs_transverters_tab.cpp` (new)

**Interfaces:**
- Consumes: Tasks 4, 7, 9, 15.
- Produces:
  ```cpp
  enum class OcGroup { Hf, Transverter, Swl };
  OcGroup ocGroupForBand(Band);                          // Penny.cs:202-257
  TXPinAction OcMatrix::pinAction(OcGroup, int pin) const;
  void OcMatrix::setPinAction(OcGroup, int pin, TXPinAction);
  quint8 OcMatrix::maskFor(Band band, bool tx, bool tune, bool twoTone) const;
  struct BandOutputs { quint8 rx{0}; quint8 tx{0}; };
  virtual void RadioConnection::setBandOutputs(BandOutputs);
  ```

**Acceptance:**
- `maskFor` matches `Console/HPSDR/Penny.cs:332-352` for all 7 actions and all 8 tx, tune, twoTone
  combinations (table test, values derived from the ported switch).
- Today's per-pin actions load as the Hf group; Transverter and Swl default to
  `MoxTuneTwoTone` (`Penny.cs:59`).
- Receiving with A (144H, transmit slice, first receiver) and B (144V on RX2): `rx` is 144H's
  receive pins only. Keyed: `tx` is 144H's transmit pins with the Transverter group's actions.
- Keyed on HF: today's bits, unchanged.
- The USB band output sends 0 on every transverter band (`tst_usb_bcd_output`, AC25).
- VHF12 and VHF13 pins work (not copied: Thetis's missing handlers and `0x70` mask).
- `extCtrlBandIndex(VHF0) == 13`, `(VHF13) == 26`.
- The connection sends `rx` or `tx` by its MOX state; masks are pushed before the MOX flip.
- OC Outputs > Transverters is a subtab after SWL, laid out like the SWL subtab (RX and TX
  matrices, one row per used transverter, "Reset transverter OC pins"), then the Transverter
  group's TX pin action box, the same widget the HF subtab has (exclusive per pin). Matches the
  mockup; capture looked at.

**Verification:** high (external hardware switching). Unit: `tst_oc_matrix`,
`tst_oc_outputs_transverters_tab`, `tst_p1_regression_freeze`, `tst_p2_regression_freeze`. UI capture.

**Execution note (advisory):** opus. Ports `Penny.cs` (header and provenance if `OcMatrix` does not
already carry it). Requires Tasks 4, 7, 9, 15.

- [ ] **Step 1:** Read `Penny.cs:59, 71-101, 149-198, 202-357`; write the table test.
- [ ] **Step 2:** Groups, actions and VHF rows in `OcMatrix`, with key migration.
- [ ] **Step 3:** `setBandOutputs` on both connections; `RadioModel` computes from the first
  receiver's owner and the transmit slice.
- [ ] **Step 4:** The subtab; capture; commit signed.

## Task 18: Hermes Lite 2

**Requirements:** spec 5.9 (all).

**Files:**
- Modify: `src/core/RxJack.cpp` (`Hl2AltRx` offered with the I/O board), `src/models/RadioModel.cpp`
  (`hl2IoBoardAerials` fed from the first receiver's owner; aerial mode for `Hl2AltRx`),
  `src/core/accessories/AlexController.cpp` (`hl2IoBoardAerials` `:651`)
- Test: `tests/tst_rx_jack_table.cpp`, `tests/tst_hl2_io_board_tab_n2adr.cpp`,
  `tests/tst_p1_codec_hl2.cpp`

**Interfaces:**
- Consumes: Tasks 1, 4, 14.
- Produces: no new public names.

**Acceptance:**
- HL2 with the N2ADR I/O board: `Hl2AltRx` offered and labeled "Alt RX"; without it, not offered
  (mi0bot `xvtr.cs:678-683, 6052-6098`).
- A slice on `Hl2AltRx` owning the first receiver sets the I/O board aerial mode 2 (mi0bot
  `console.cs:25624-25636`, written to `REG_RF_INPUTS` `:25848-25851`); on a transverter with it,
  `rx_only_ant` is 1 (mi0bot `Alex.cs:359-372`).
- Transmit through on HL2 reads "RF output, radio PA off"; `paOff` drives the Apollo bit (Task 14).

**Verification:** medium. Unit: the three tests. Hardware: an HL2 owner's receive on Alt RX
(pending, not blocking).

**Execution note (advisory):** opus. mi0bot is authoritative; cite `[v2.10.3.13-beta2]`. Requires
Tasks 1, 4, 14.

- [ ] **Step 1:** Read the mi0bot lines; write the tests.
- [ ] **Step 2:** Implement; commit signed.

## Task 19: Station link and remote windows

**Requirements:** spec 5.11 (Core owns, link, catalog); AC17.

**Files:**
- Create: `src/core/accessories/TransverterFacade.h`, `.cpp`
- Modify: `src/core/session/BandLinkFit.h`, `.cpp`, `src/core/session/StationServer.cpp`
  (`:2595, 3047, 5459-5466, 12915, 13642`), `src/core/session/StationClient.cpp` (`:1095, 9607`),
  `src/core/session/MirrorEnumDomain.cpp` (`:234-243`), `src/core/session/StationCatalog.cpp`
  (`:908, 950, 975-976, 1015, 1062`), `src/models/BandGrid.h`, `tests/data/link/v1/surface.json`
- Modify: `src/gui/setup/hardware/TransvertersTab.cpp` (read and write through the facade)
- Test: `tests/tst_transverter_link.cpp`, `tests/tst_band_link_fit.cpp`, `tests/tst_station_catalog.cpp`,
  the link conformance tests

**Interfaces:**
- Consumes: Tasks 7, 9, 11.
- Produces: link feature name `transverters`; the slice's `transverterSlot` in the slice state; the
  table as a facade-published list.

**Acceptance:**
- A current peer gets the table and each slice's slot, can select transverters and edit the table
  from the remote Setup tab.
- An older peer (no `transverters` feature) gets 15-entry per-band lists, sees a slice on 144H at
  144.120 MHz, and gets "Update NereusSDR to control transverter slices" when it tries to change it.
- `MirrorEnumDomain` accepts VHF0..VHF13.
- An older peer never receives a transverter's band stack, and its command naming one is refused with
  the same words (AC21).
- The catalog offers Transverters and lists enabled ones by name in its band list.
- Link conformance fixtures change only where this task names the new fields.

**Verification:** medium-high (protocol compatibility). Unit and integration: the tests above.

**Execution note (advisory):** opus. Networking: flag for the controller. Requires Tasks 7, 9, 11.

- [ ] **Step 1:** Tests for both peer kinds.
- [ ] **Step 2:** Facade, feature, enum domain, catalog, older-peer translation and refusal.
- [ ] **Step 3:** Update `surface.json` for the named fields only; build, run; commit signed.

## Task 20: Phone

**Requirements:** spec 5.11 (Phone).

**Files:**
- Modify: `ios/NereusKit/Sources/NereusModels/StationCatalog.swift` (`:721`),
  `ios/NereusApp/Band/BandStackModel.swift` (the band list, `:217`, `:356`), `ios/NereusApp/Main/PanSheetModel.swift`
  (`:48, 52`), `ios/NereusApp/Band/VfoFlagView.swift`,
  `ios/NereusKit/Sources/NereusKitTesting/FakeStation.swift` (`:119`)
- Test: NereusKit suites for the catalog and pan sheet model; app UI test if the band picker has one

**Interfaces:**
- Consumes: Task 19's link fields.
- Produces: nothing new for the desktop.

**Acceptance:**
- The band picker shows a Transverters row with enabled transverters by name; tapping one sends
  `slice.selectBand` with the VHF band.
- The flag shows the amber tag and the "Not receiving" line from the slice state.
- An older Core (no feature) shows no row and no change.

**Verification:** medium. Swift tests; one simulator run; screenshot looked at.

**Execution note (advisory):** opus. Requires Task 19. Simulator lock applies.

- [ ] **Step 1:** Tests for the catalog decode and the pan sheet model.
- [ ] **Step 2:** The row and the flag; screenshot; commit signed.

## Task 21: CAT and TCI

**Requirements:** spec 5.11 (CAT, TCI); AC16, AC15 (CAT and TCI parts).

**Files:**
- Modify: `src/core/cat/CatGlobalCommands.cpp` (`ZZUA` `:945`, list `:428`), `src/core/cat/CatRxCommands.cpp`
  (`ZZBS`, `ZZBT`, `ZZBG`, `ZZSM`), `src/core/TciProtocol.cpp` (`:1107-1108`, `:4119`)
- Test: `tests/tst_cat_rx_commands.cpp`, a CAT global test, `tests/tst_tci_init_burst_live_state.cpp`

**Interfaces:**
- Consumes: Tasks 9, 11, 12.
- Produces: no new public names.

**Acceptance:**
- `ZZUA;` returns 14 fields of 5 characters: `" 144H 144V 1296"` then 11 blank fields for OZ1CT's
  table (`console.cs:9655-9666`).
- `ZZBSV00;` moves the active slice to VHF0; `ZZBTV01;` the second slice to VHF1
  (`CAT/CATCommands.cs:1603-1623`, `String2Band` `:10227`); an unused slot is refused as Thetis's
  `String2Band` result is handled.
- `ZZBG;` reports 1 while on a transverter (`CAT/CATCommands.cs:1499`).
- `ZZSM` includes the gain offset (`CAT/CATCommands.cs:6290-6327`).
- TCI `calibration_ex:<rx>,...,<xvtr>,...;` carries -40 for a receiver on 144H, under the right
  receiver index (not Thetis's off-by-one, `TCIServer.cs:5106-5110`).

**Verification:** medium. Unit: the tests above.

**Execution note (advisory):** opus. Ports from `CAT/CATCommands.cs` and `console.cs`; cite.
Requires Tasks 9, 11, 12.

- [ ] **Step 1:** Read the cited lines; write the tests.
- [ ] **Step 2:** Implement; commit signed.

## Task 22: Band stacks, band keys, diversity, amplifiers and band zoom

**Requirements:** spec 2.1, 3.1 (V2 to V6), 5.2 (band stack), 5.5 (diversity), 5.6 (amplifier and
tuner), 5.10 (band stack, Next band, band zoom); AC21, AC22, AC25, AC26.

**Files:**
- Modify: `src/models/bandstack/BandStackController.cpp` (`:243, 356, 549, 853, 1030`),
  `src/models/bandstack/RemoteBandStackAccess.cpp` (`:254`), `src/gui/bandstack/BandStackRowList.cpp`
  (`:396`)
- Modify: `src/gui/hotkeys/MainWindowHotKeyTargets.cpp` (`walkBand` `:1079-1098`)
- Modify: `src/models/RadioModel.cpp` (`publishAccessoryBand` `:7372`, the 4O3A listener wiring
  around `:7320`; diversity refusal), the diversity control's disabled state
- Modify: `src/gui/MainWindow.cpp` (`bandZoomSettingsKey` `:3156`, `updateBandZoom` `:3188`)
- Test: `tests/tst_bandstack_controller.cpp`, `tests/tst_bandstack_store.cpp`,
  `tests/tst_bandstack_panel.cpp`, `tests/tst_hot_key_window_actions.cpp`,
  `tests/tst_diversity_control.cpp`, an accessory band test

**Interfaces:**
- Consumes: Tasks 4, 7, 9, 11, 13, 19.
- Produces: no new public names.

**Acceptance:**
- First press on 144H goes to the middle of its range in USB; saving, cycling and recalling stay on
  VHF0. A region change leaves the list alone. `Band::XVTR` keeps its refusal.
- After the range is narrowed in Setup, an entry outside it is listed disabled with "Outside 144H's
  range" and the cycle skips it. Removing the transverter clears its list.
- Next band from the last band in `kBandGrid` goes to the first enabled transverter, from the last
  transverter to the first band; Previous band mirrors it. With no transverters both walk as today.
- Diversity on 144H (XVTR IN) works, its first leg on the slice's jack. On 144V (RX2) the control is
  disabled with "144V already uses the RX2 jack", and moving a slice there turns diversity off.
- With the transmit slice on a transverter, the 4O3A amplifier and tuner get no band or frequency;
  back on 20 m they get 20 m.
- Band zoom on 144H (144 to 146 MHz) at a highest rate of 1536 kHz shows 1.413 MHz that holds the slice and
  stays inside the range; a transverter covering 1 MHz shows all of it. The saved state is kept under VHF0.
- Captures of the band stack panel and the disabled diversity control, looked at against the mockup.

**Verification:** medium. Unit: the tests above. UI captures.

**Execution note (advisory):** opus. Requires Tasks 4, 7, 9, 11, 13, 19.

- [ ] **Step 1:** Tests above.
- [ ] **Step 2:** Band stack and band keys by the slice's band.
- [ ] **Step 3:** Diversity refusal, accessory hold, band zoom.
- [ ] **Step 4:** Captures; commit signed.

## Task 23: Bench checks and lifting the gate

**Requirements:** spec 7 (all), 5.12; AC19.

**Files:**
- Modify (only after the checks): `src/core/RxJack.cpp` and `tests/tst_rx_jack_table.cpp` (the
  RxOnly rows, if check 1 or 3 says so), `src/core/UnbuiltFeatureList.h`, `.cpp` (remove
  `Transverters`), `tests/tst_unbuilt_features.cpp`
- Create: `docs/architecture/2026-10-25-transverter-bench.md` (results with dates and who observed)

**Interfaces:**
- Consumes: everything above.
- Produces: the shipped feature.

**Acceptance:**
- Check 1 (7000DLE jack to ADC) and check 3 (G2): observed and written down; the jack table's
  RxOnly rows match what was seen; their test cases say which bench result they follow.
- Check 2 (XVTR output, PA off, no RF on ANT1-3) on a 7000DLE and on the G2: observed, dummy loads,
  low drive first.
- Check 4 (1296's IF at 144 MHz, drive gate passes): observed.
- OZ1CT's dual-polarization receive (144H on XVTR IN, 144V on RX2, one frequency): reported.
- Checks 5 to 7 (amplifiers and tuner, CW from the key jack, diversity on 144H): observed.
- With all observed, the `Transverters` gate is removed and every gated surface shows; band button
  13 and antenna button 5 stay hidden.

**Verification:** hardware, by a person: JJ on the G2, OZ1CT or another 7000 owner on the 7000DLE.
Pending until reported. The controller drafts the request to OZ1CT for JJ to post; agents never
contact him.

**Execution note (advisory):** sonnet for the write-up and the gate edit; opus if the jack table
changes. Requires all other tasks. The gate is not lifted on software evidence alone.

- [ ] **Step 1:** Prepare a test build with the gate on for the bench (the existing test seam).
- [ ] **Step 2:** Record each check as it is reported.
- [ ] **Step 3:** Apply any jack table change with its test; lift the gate; commit signed.

---

## Final checks (once, on the finished branch)

- Every test target touched above, built and run singly, then
  `cmake --build build --target all_tests` and `ctest --test-dir build -L core` once, under an
  admitted lane.
- `python3 scripts/verify-inline-tag-preservation.py` and the pre-commit header and port checks
  (they run on commit; run them once by hand on the branch).
- UI captures of every scene named above, looked at together against the mockup, then JJ looks.
- Swift tests for Task 20 once more after the final rebase.
- Whole-branch review by `crew`, with the early-review groups already looked at.
