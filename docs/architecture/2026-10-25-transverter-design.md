# Transverter support: spec

**Status:** Spec, written 2026-10-25 at JJ's go-ahead and brought up to date on 2026-12-22 against
main at `b0d7e23b0`. Waiting for JJ's review. Nothing is built until he signs off. Section 2.1
says what changed in the update, and section 3.1 lists the calls it settled for his veto.
**Requested by:** OZ1CT (EME and microwave), on an ANAN-7000DLE. PA0XHF asked for transverters
"like in Thetis" on 2026-11-14 (issue 782). **Mockup:**
[`2026-10-25-transverter-mockups/transverters.html`](2026-10-25-transverter-mockups/transverters.html)
(interactive, in the workspace look: Setup pages and the main window). The spec was settled on
this mockup. A screen or shape not in it goes back to JJ as a mockup before it enters the plan.
**Thetis baseline:** v2.10.3.15 (`3759d09`). Thetis cites are relative to `Project Files/Source/`.
mi0bot-Thetis cites (HL2) are at v2.10.3.13-beta2 and marked "mi0bot". NereusSDR cites are at
`b0d7e23b0`. The mockup's captures are still from October (section 5.10 lists what has to be
captured again).

**Early independent review.** Sections 5.6 (transmit routing) and 5.7 (transmit safety) decide
what makes the radio put out RF and where. Section 5.4 (per-slice receive routing) changes the
core receive path. These three are flagged for a review before their tasks are built, not only
at the end of the branch.

---

## 1. The request

OZ1CT runs three transverters in Thetis:

| Name | Covers (MHz) | LO (MHz) | IF | Gain | Notes |
|---|---|---|---|---|---|
| 144H | 144-146 | 116 | 28-30 MHz (10 m) | 40 dB | EME, horizontal |
| 144V | 144-146 | 116 | 28-30 MHz (10 m) | 40 dB | EME, vertical, receive only |
| 1296 | 1296-1298 | 1152 | 144-146 MHz (2 m) | 40 dB | |

They listen to 144H and 144V together at one frequency (dual-polarization EME). 144H comes in
on the XVTR IN jack and 144V on the RX2 jack. They transmit from the low-level XVTR SMA output.
They asked for:

1. Thetis-style transverter setup.
2. A choice of input jack for each transverter, not just "default" or ANT 1-3.
3. Open-collector band outputs on the DB9 for the transverter bands.
4. Antenna control that covers the transverter bands.
5. Drive gain set per transverter.

In Thetis, OZ1CT's 144V row is never used. `XVTRForm.XVTRFreq` returns the first enabled row whose
range holds the frequency (`Console/xvtr.cs:5314-5325`), and 144H covers the same range. That
setup works because the two rows are identical and the RX2 jack is wired to the second receiver.

## 2. What NereusSDR has today

- One `Band::XVTR` slot (13), which nothing ever switches a slice into.
  `AlexController::setXvtrActive` has no callers. `Band::Count` is 28 and `Band2m` is 27
  (`src/models/Band.h:118-155`).
- `bandLabel()` returns `"GEN"` for any band it does not list (`src/models/Band.cpp:213-215`), and
  `bandKeyName()` calls it. A new band added without a label would write into GEN's keys.
- A hidden one-row XVTR table (`src/gui/setup/hardware/XvtrTab.cpp`). Nothing reads it, and its
  save keys and restore keys differ (`:263-266` against `:290-303`).
- No frequency translation. Receive admission stops at 61.44 MHz (`SliceModel.h:877-883`), with
  more hard-coded 61.44 MHz clamps in `VfoWidget.cpp:1345, 4870, 4893, 5184`,
  `FrequencyInstrument.cpp:756` and `NotchModel.h:245`.
- The transverter relay bit is always sent as 0: P1 bank 16 C2 bit 0 (`P1CodecStandard.cpp:434-440`,
  `P1CodecHl2.cpp:475-481`, legacy `P1RadioConnection::composeCcBankAlexRx` `:892`), P2 byte 1400
  bit 0 (`P2CodecOrionMkII.cpp:326-334`). `CodecContext` has no transverter field.
- The antenna is stored per band and shared by every slice on that band. Receive routing is one
  value per radio, built from the band alone (`RadioModel::applyAlexAntennaForBand`,
  `RadioModel.cpp:29060-29193`). The stream allocator places slices by frequency only. This is the
  known defect in
  [`2026-07-30-per-slice-antenna-adc-routing.md`](2026-07-30-per-slice-antenna-adc-routing.md).
- On P2 2-ADC boards, EXT1 and EXT2 put a DDC on the second ADC (`P2CodecOrionMkII.cpp:1334-1374`,
  a NereusSDR rule). Labels other than ANT1-3, EXT1, EXT2 and BYPS fall to ADC0
  (`RadioModel.cpp:40550-40563`). Nothing names the RX2 jack as an input.
- Band outputs come from the band of a frequency (`P2RadioConnection::ocBandFrequencyHz`,
  `:2296-2306`), so the XVTR row is never selected. `OcMatrix::maskFor` applies the transmit pin
  actions (since 2026-10-26), but keeps one action per pin for every band, where Thetis keeps three
  groups. The VHF tab is a placeholder.
- `PaProfile` holds 14 bands (no 2 m, no transverters), with a fixed field count
  (`PaProfile.h:115`, `PaProfile.cpp:419`).
- The P2 drive gate zeroes drive on GEN, WWV and 2 m by the IF frequency
  (`P2RadioConnection.cpp:4586-4594`, `:4955-4963`). P1 has no such gate.
- CW transmits (since 2026-10-27). FM transmit is still refused (`BandPlanGuard.cpp:883-919`).
- A slice keeps the band its settings are saved under (`SliceModel::m_receiverBand`) apart from the
  band its frequency falls in (`m_currentBand`), and `applyFrequency` takes an explicit band for it
  (`SliceModel.cpp:557-593`). It was added on 2026-12-12 for shortwave.

- The 2 m band button puts a slice on 2 m directly (`BandGrid.h:70`, 144.2 MHz), but typing and wheel
  tuning on the flag stop at 61.44 MHz, a saved layout refuses a slice there, and no
  `BoardCapabilities` field says which boards receive 2 m.

### 2.1 What landed since October, and what it changes here

| Landed | Effect on this design |
|---|---|
| Band stacking (November) | A band press now goes through the band stack, which refuses XVTR (`BandStackController.cpp:356-361`). Transverter bands get stacks of their own (5.2). |
| Hot keys, controllers and front panels (November, December) | Next band and Previous band walk a fixed list and find their place by frequency (`MainWindowHotKeyTargets.cpp:1079-1098`). They take in the transverters (5.10). |
| CW transmit (October) | CW works on a transverter. The radio's own keyer can key without the app's MOX, so the relay and PA bits have to be in place before any key (5.6, 5.7). |
| Transmit pin actions on the wire (October) | That part of 5.8 is done. The three groups and the transverter rows remain. |
| USB band output cable (December) | Follows a slice's band and sends 0 for any band outside its table (`UsbBcdOutput.cpp:349-360`), so it sends 0 on a transverter (5.8). |
| Combined diversity display and nulling (December) | Diversity pairs the first and second receivers, which are the two jacks OZ1CT uses (5.5). |
| Recording and rewind (November) | Recordings store each receiver's center frequency, which has to be the sky frequency (5.3). |
| Band zoom fits the band plan (December) | No band plan has most transverter bands, so zoom uses the transverter's range (5.10). |
| Separate settings band per slice (December) | The slice half of 5.3 builds on it instead of adding its own. |
| Saved receiver layouts, CAT reports | More checks stop at 61.44 MHz. Two would refuse a transverter slice when a layout is restored (5.3). |

The defect that per-slice receive routing fixes (5.4) is still on main. The allocator still places
slices by frequency alone.

## 3. Decisions made by JJ

| # | Question | Answer |
|---|---|---|
| 1 | How a slice gets onto a transverter | Each transverter is a band of its own with its own band button. A typed frequency picks the first transverter whose range holds it, but a slice already on a transverter that covers the frequency stays on it. The slice's transverter decides its input jack, band output pins, drive and power. The slice flag names the transverter. |
| 2 | Which input jacks a transverter can use | Every receive jack the radio has, named as on its back panel, plus "same as the IF band" as the default. RX2 puts the slice on the second hardware receiver; every other jack is on the first. |
| 3 | Two slices want different jacks on the first receiver | The transmit slice keeps the jack. With no transmit slice, A comes before B, B before C. A slice that loses stays on screen with an amber "Not receiving" line naming the jack it lost to. JJ, 2026-12-22: the transmit slice wins except over another device that is listening. |
| - | FM and CW transmit | Their own designs, in a separate session. Both are must-haves before this ships to OZ1CT. CW transmit has shipped. FM transmit has a design (branch `claude/fm-cw-transmit-brainstorm-835b20`) and is not built. |

On 2026-10-25 JJ handed the remaining calls to the manager ("I believe in you and trust your
judgment"). Row 3 is one of those: it is the recommended answer, adopted, not a pick JJ made.
Every call in section 5 not covered by the table above was settled by this session and is open to
JJ's veto. Calls that are NereusSDR's own design, with no Thetis behavior behind them, say so.

### 3.1 Settled in the December update, for JJ to veto

| # | Call | Why |
|---|---|---|
| V1 | A slice put on 2 m directly (the 2 m band button) stays there while it is tuned within 2 m. It moves to a transverter only from its band button, or when a frequency is typed from another band. | Same idea as decision 1: a slice stays where it is while that still covers the frequency. The October text would have moved it on the first turn of the knob. **JJ confirmed this on 2026-12-22.** |
| V2 | Each transverter has its own band stack. It starts empty, and the first press goes to the middle of the range in USB. | Same behavior as every other band. There are no regional spots to load for a transverter. |
| V3 | Next band and Previous band step through the enabled transverters after the last regular band, then wrap. | Otherwise a key press on 144H would jump as if it were on 2 m. |
| V4 | Diversity works on a transverter whose input is on the first receiver. It is disabled, with the reason, on one whose input is RX2. | Diversity always adds the RX2 jack as its second signal. On 144H that combines OZ1CT's two polarizations. On 144V there is no second signal to add. |
| V5 | The 4O3A amplifier and tuner are not told a transverter's frequency. They keep the last regular band. | They would be sent 144 or 1296 MHz. Neither is in a transverter's signal path. |
| V6 | Band zoom on a transverter shows the transverter's range, or as much of it as one receiver can show (about 1.4 MHz at 1536 kHz), following the tuning. | The range is what the operator set, and the band plans do not cover it. |
| V7 | A recording made on a transverter is stored and played at the frequency the operator saw. | A 144 MHz contact should not be filed as 28 MHz. |

## 4. Goals

- OZ1CT can set up all three transverters, receive 144H and 144V at once on two slices, and
  transmit 144H and 1296 from the XVTR output with the PA off, each with its own drive and band
  output pins.
- Every OpenHPSDR radio NereusSDR supports gets the same model, sized to what the board has.
- Nothing changes for an operator who has no transverters. With one slice on a jack that equals
  its band's default, every byte on the wire is the same as today.

## 5. Design

### 5.1 The transverter table

**Owner.** A new `TransverterTable` (`src/models/TransverterTable.{h,cpp}`) owned by `RadioModel`,
on the main thread, loaded and saved per radio under `hardware/<mac>/Transverters/`. It is the
only writer of the transverter fields below. The values that belong to a band (drive gain and
adjust, remembered power, tune power, band output pins, step attenuator, display grid) are not
copied into it: they live in the existing per-band stores under the transverter's band (5.2).

**Slots.** Fourteen fixed slots, 0 to 13, each tied to one band, VHF0 to VHF13. That is Thetis's
limit: its form has 16 rows, but rows 15 and 16 map to `VHF0 + 14` and `VHF0 + 15`, which are BLMF
and B120M in its enum (`Console/enums.cs` around 308-311; `chkEnable14` and `chkEnable15` call no
console method, `xvtr.cs:5902-5934`). "Add transverter" takes the lowest free slot. "Remove" frees
the slot and resets its per-band stores to their defaults. Other transverters keep their slots,
so their per-band memory does not move.

**Fields per slot** (`struct Transverter`):

| Field | Type | Thetis column | Rule |
|---|---|---|---|
| `used` | bool | (row exists) | Free slots are not listed. |
| `enabled` | bool | Enabled | A disabled transverter keeps its settings but is never selected, and its band button is disabled. |
| `name` | QString, 1-5 chars | Button Text (`xvtr.cs:5941`) | Upper case. Five characters because CAT `ZZUA` pads each name to 5 (`console.cs:9655-9666`). Default `VHF<n>`. |
| `beginMhz`, `endMhz` | double | Begin, End | `beginMhz < endMhz`. |
| `loMhz` | double | LO Offset | |
| `loErrorKhz` | double, -1000 to 1000, 3 decimals | LO Error (`xvtr.cs:2794-2811`) | |
| `rxGainDb` | double | RX Gain | |
| `input` | `RxJack` | RX1 Ant | `RxJack::SameAsIfBand` by default (5.4). |
| `txThrough` | `TransmitThrough` | Disable PA, RX Only | `XvtrOutput` by default (5.6). |

A new slot starts disabled with a 0 to 0 MHz range, and the editor refuses to enable it until its
range and LO give an IF the radio can tune (5.3). NereusSDR's own call: Thetis's defaults are not
used, because OZ1CT's table is the only one we have seen.

**Selection rule** (decision 1, V1):
`int TransverterTable::selectFor(double skyHz, int currentSlot, bool direct2mHolds) const` returns
`currentSlot` if that slot is enabled and its range holds `skyHz`; otherwise -1 if `direct2mHolds`;
otherwise the lowest enabled slot whose range holds it (as `XVTRForm.XVTRFreq`,
`xvtr.cs:5314-5325`); otherwise -1. `direct2mHolds` is true when the slice is on no transverter, its
band is `Band2m` and `skyHz` is also in 2 m. A call that names a band
(a band button, a band stack entry, CAT, the phone) uses that band and does not run this rule.
Ranges are inclusive at both ends, as in Thetis.

**Translation.** `double toIfHz(int slot, double skyHz) const` is
`skyHz - lo + loError / 1000` in MHz terms, from `XVTRForm.TranslateFreq`:

```
// From Thetis Console/xvtr.cs:5343-5345 [v2.10.3.15]
return (double)(freq -
    (double)lo_offset[i].Value +
    ((double)lo_error[i].Value / 1000.0));
```

`double toSkyHz(int slot, double ifHz) const` is its exact inverse. Thetis translates the RX2
frequency twice (`console.cs:32877-32890`), which only changes anything when an IF falls inside
another transverter's range. NereusSDR translates once.

**Persistence.** `hardware/<mac>/Transverters/Slot<n>/{Used, Enabled, Name, BeginMhz, EndMhz,
LoMhz, LoErrorKhz, RxGainDb, Input, TransmitThrough}`, plus
`hardware/<mac>/Transverters/TunePowerFromTransverter` (5.6). Booleans are `"True"`/`"False"`.
`Input` and `TransmitThrough` are stored as names, not numbers. The old `xvtr/row<n>/...` keys are
deleted on first load: nothing ever read them. Changes save on the existing debounced settings
save.

**Signals.** `slotChanged(int slot)`, emitted after any field of that slot changes, and
`tunePowerFromTransverterChanged(bool)`.

### 5.2 Bands

- **New bands** `VHF0` to `VHF13` are appended after `Band2m` as numbers 28 to 41. `Count` becomes
  42. No band is renumbered. They follow `Band2m` in `Band.h`, and the comment cites Thetis's
  `VHF0..VHF13` (`Console/enums.cs:295-308`).
- **Labels first.** `bandLabel()` and `bandKeyName()` return `"VHF0"` to `"VHF13"`, and
  `bandFromName()` accepts them. These are storage keys. What the operator sees is the
  transverter's name. This lands before any store grows, so nothing writes into GEN's keys.
- **Helpers:** `Band bandForTransverterSlot(int)`, `int transverterSlotForBand(Band)` (-1 for
  other bands), `bool isTransverterBand(Band)`.
- **Per-band state grows.** `kPerBandStateCount` goes from 15 to 29. `kPerBandStateBands` appends
  VHF0 to VHF13 as slots 15 to 28. `perBandStateSlot`, `bandFromPerBandStateSlot` and
  `hasPerBandState` map them. Every store sized by `kPerBandStateCount` or `Band::Count` gets the
  new slots, with keys from `bandKeyName`:
  - `AlexController` (TX antenna; the receive side is 5.4), `AlexAntennaFacade`;
  - `TransmitModel` power, tune power, power limit, tune power limit and FM offset by band;
  - `StepAttenuatorController` RX1 and RX2 memory. Its RX2 memory skips every band at or above
    `SwlFirst` today (`StepAttenuatorController.cpp:2556-2753`), which would drop transverters.
    That test becomes `!hasPerBandState(band)`;
  - `OcMatrix`, `TuneMemoryStore`, `SharedInputLowPass`, `N2adrPreset`;
  - the display grid per band, whose loops stop at `SwlFirst` (`PanadapterModel.cpp:158, 419, 464,
    480`);
  - slice band memory (`Slice<N>/Band<key>/...`, `SliceModel.cpp:3683-3706, 863-876`).
- **PaProfile** grows by 14 transverter rows, each with a gain and nine drive-adjust steps. A
  profile string in today's field count still loads, with the transverter rows at the board's
  defaults (5.6). `PaGainByBandPage::kPaBandCount` and the `RadioModel` loops bound by
  `PaProfile::kBandCount` follow.
- **Band::XVTR is retired from the UI.** It keeps its number so stored keys keep their meaning.
  Its rows leave Antenna Control, Band Outputs and PA Gain by Band, and its band button (button 13,
  already hidden) and antenna button 5 stay hidden. No data is migrated from it: its table was
  never readable.
- **Band stack.** `BandStackStore` keys its lists by `bandKeyName` over `Band::Count`, so VHF0 to
  VHF13 get lists without a format change. The XVTR refusal and skip
  (`BandStackController.cpp:356, 1030`) stay for `Band::XVTR` only. The controller, the row list and
  the remote access read the slice's band where they compare bands by frequency today
  (`BandStackController.cpp:243, 549, 853`, `BandStackRowList.cpp:396`,
  `RemoteBandStackAccess.cpp:254`). A transverter's list has no seeds, and a region change leaves it
  alone. An entry outside the transverter's range (after an edit in Setup) is listed disabled with
  "Outside <name>'s range", and the cycle skips it. Removing a transverter clears its list. This
  replaces V12 of the band stack design.
- **Band seed.** With an empty stack, on a transverter band's first visit, the slice goes to the
  middle of the transverter's range, as Thetis does when a VHF band has no stack entries
  (`console.cs:45708-45726`: `GetBegin + (GetEnd - GetBegin) / 2`). Thetis leaves the mode unset.
  NereusSDR uses USB, the same seed as 2 m (`BandDefaults.cpp:190-192`). After that, the band's
  own memory applies, as on HF.

### 5.3 Frequency: sky and IF

- **One boundary.** Models and the UI hold the sky frequency (what the operator tunes and reads).
  The stream allocator, `ReceiverManager`, the connections and the codecs hold the IF. `RadioModel`
  converts at the points where it pushes frequencies down (`setReceiverFrequency` callers at
  `RadioModel.cpp:16297, 24491, 24664, 27080`; `pushTxFrequencyFromTxSlice` `:27461` and the other
  `setTxFrequency` callers at `:34343, :35587`) and where the allocator's stream centers come back
  up for the panadapter axis. `RadioModel::streamCentreHz()` and `streamCentreChanged` report the
  sky frequency, so the pans and the recorder (`RecordingService.cpp:163, 268, 1700`) need no change
  of their own; the allocator keeps the IF internally.
- **Recordings.** A recording holds sky frequencies (V7) and plays at them whether or not its
  transverter still exists, because playback does not go through the radio's receivers.
- **One transverter per stream.** A stream's input key (5.4) includes the transverter slot, so all
  slices on one stream share one offset and the panadapter axis is the IF axis plus that offset.
- **Order of offsets.** RIT, XIT and the CW pitch apply to the IF after translation, as Thetis does
  (`console.cs:31734-31867`).
- **Admission.** A slice may tune above 61.44 MHz only while it is on a transverter whose range
  holds the frequency. All the 61.44 MHz clamps listed in section 2 use one helper,
  `SliceModel::maxReceiveFrequencyHz()`, which returns the transverter's end while on one, the top
  of 2 m while on `Band2m`, and `kMaxReceiveFrequencyHz` otherwise. `CatReporter.cpp:204`,
  `CatRxCommands.cpp:837` and `SliceModel.cpp:3740` use it too. The two saved-layout checks
  (`DeviceLayoutStore.cpp:54`, `ReceiveLayoutStore.cpp:169`) have no `SliceModel` and take the
  limit from the saved transverter slot. A saved layout records each slice's transverter slot.
  Restoring one whose transverter is gone or disabled follows section 6.
- **Typed frequencies.** A plain number is tried in MHz, kHz and Hz, as before. Above 61.44 MHz it
  counts in any of the three when an enabled transverter covers it: 144200 on 144H is 144.200 MHz.
- **Band from frequency.** `SliceModel` owns its band. While on a transverter, `band()` is that
  transverter's band, never `bandFromFrequency()`. `applyFrequency(freq, memory)`
  (`SliceModel.cpp:557-593`) already takes an explicit band and keeps it in `m_receiverBand`; on a
  transverter, both `m_receiverBand` and `m_currentBand` hold the transverter's band. The
  `RadioModel` sites that recompute a slice's band from its frequency (26 of them; the main ones
  are `transmitSliceBand` `:9034`, `bindSliceToStream` `:16791`, the antenna handlers `:28621,
  :28628`, `applyTxAntennaFromBoundSlice` `:29045`, `republishAlexAdcSlices` and the band-plan
  check `:26828, :26911`) read `slice->band()` instead. `saveSliceState` (`:31713`) already uses
  the settings band. The codec's per-stream band (`:40532`) comes from the IF and stays as it is.
  The remote window does the same: today it re-derives the band from frequency
  (`StationClient.cpp:5955-5960`). Outside `RadioModel`, these also take a slice's band from its
  frequency and change the same way: `MainWindow.cpp:3058, 3158, 3550, 3815, 7384, 19279, 19792,
  19954, 21063`, `ContainerButtonDispatcher.cpp:1249, 1366`, `VfoDisplayItem.cpp:500, 523, 1050`,
  `MainWindowHotKeyTargets.cpp:1095`, `StationReceivers.cpp:446` and `TwoToneController.cpp:717,
  1097`. Without this, a slice on 144H reads as 2 m and one on 1296 reads as GEN. A frequency with
  no slice behind it (a band plan segment, a FreeDV spot) keeps `bandFromFrequency()`.
- **Which IF the radio can tune.** `bool TransverterTable::ifTunable(int slot, const
  BoardCapabilities&)` is true when the whole IF range lies inside the board's receive coverage: 0
  to 61.44 MHz, plus 144 to 148 MHz on boards that receive 2 m. That needs a new
  `BoardCapabilities::receives2m`, since nothing records it today. Its value per board comes from
  Thetis and the gateware, cited, and hardware check 4 confirms it for the 7000DLE; a board with
  no source stays false. The editor shows the IF range and its band, and refuses to enable a
  transverter whose IF fails this check (mockup: the green and amber line under Frequencies).

### 5.4 Per-slice receive routing (core receive path; early review)

NereusSDR's own design. Thetis ties the antenna to the band (`Console/HPSDR/Alex.cs:310-413`) and
has no per-slice answer. This part also fixes the 2026-07-30 defect for every operator, not just
transverter users, and comes first in the plan.

**Typed jack.** `enum class RxJack { SameAsIfBand, Ant1, Ant2, Ant3, RxOnly1, RxOnly2, XvtrIn, Rx2,
Hl2AltRx }`. `RxOnly1` and `RxOnly2` are the first two rx-only mux inputs, labeled per SKU from
`SkuUiProfile::rxOnlyLabels` (BYPS and EXT1 on the 7000D, 8000D, G2, G2E and Anvelina; EXT2 and EXT1
on the 100D, 200D and Orion MkII; RX1 and RX2 on Hermes). `XvtrIn` is the rx-only XVTR input.
`Rx2` is the RX2 jack, which feeds the second ADC. `SameAsIfBand` is valid only as a transverter's
input.

**Jack table.** `JackRoute jackRoute(const BoardCapabilities&, const SkuUiProfile&, RxJack)` returns
`{ int adc; int trxAnt; int rxOnlyAnt; bool offered; }`:

| Jack | ADC | trxAnt | rxOnlyAnt | Offered when |
|---|---|---|---|---|
| Ant1, Ant2, Ant3 | 0 | 1, 2, 3 | 0 | `hasAlex` |
| RxOnly1, RxOnly2 | today's P2 rule (see below) | the band's | 1, 2 | `hasAlex`, `rxOnly >= 2` |
| XvtrIn | 0 | the band's | 3 | `xvtr == 1` |
| Rx2 | 1 | none | none | `rxFilterChainCount == 2` |
| Hl2AltRx | 0 | (I/O board) | (I/O board) | HL2 with the N2ADR I/O board (5.9) |

Boards with no Alex (Atlas, HL2 without the I/O board) offer only ANT1, fixed. `rxFilterChainCount`
decides the RX2 jack, not `adcCount`, because the 100D and 200D report two ADCs without a second
filter chain (2026-07-30 doc, section 6).

**The EXT1/EXT2 rule stays until the bench says otherwise.** Today P2 puts EXT1 and EXT2 on the
second ADC. On the G2, EXT1 is a bit in the Alex0 word, which is the first ADC's input mux, so that
rule probably makes an EXT1 slice hear the RX2 jack. The jack table carries today's rule unchanged.
Hardware checks 1 and 3 (section 7) decide it, and the outcome is one row of the table and its
test. This is pending hardware.

**Per slice.** `SliceModel` gains `RxJack rxJack() const`, `setRxJack(RxJack)` and
`rxJackChanged(RxJack)`. The jack is remembered per slice per band under
`Slice<N>/Band<key>/RxJack`. When that key is missing, the slice takes the band's default from
Antenna Control (`AlexController` `rx` and `rxonly` for that band), the same fallback shape as the
per-slice NB migration in `994177c2`. `Slice<N>/RxAntenna` is read once as a migration source for
the slice's current band and then deleted. A remembered jack that the connected board does not
offer falls back to the band default, silently, since the slice keys are not per radio.

- **Picking on a flag** sets only that slice's jack, through the flag's existing receive antenna
  menu (the same popup, listing the jacks the board offers). The band-wide clear from issue #257
  (`RadioModel.cpp:28599-28661`) goes: picking ANT1 on slice A no longer changes slice B.
- **Editing a row in Antenna Control** changes that band's default and clears every slice's
  memory for that band, so the grid stays authoritative as in Thetis and a flag pick is a per-slice
  override until the grid changes. NereusSDR's own call.
- **TX antenna** stays per band in `AlexController`, unchanged.
- **While on a transverter**, the slice's jack is the transverter's input, and the flag's receive
  antenna button shows it, disabled, with the tooltip "Set by <name> in Setup". Disabled, not
  hidden.

**Arbitration** (decision 3). The Alex receive selection is one value per radio and feeds only the
first ADC; there is no per-DDC antenna bit on either protocol (`buildAlex0`,
`P2CodecOrionMkII.cpp:437`; P1 bank 0 C3 and C4, `P1RadioConnection.cpp:2975`). So:

- `int firstReceiverOwner(slices, txSlice)` is a pure function: among bound slices whose jack goes
  through the Alex relays (`trxAnt != 0`, every jack but `Rx2`), the transmit slice wins, otherwise the
  lowest slice index. -1 when none. The test is the relays, not `adc == 0`: the EXT1/EXT2 rule above puts
  those jacks on ADC 1, and a lone slice on EXT1 still needs its relay bit, as it gets today.
- JJ, 2026-12-22: the transmit slice wins except over another device that is listening. When transmit is
  handed to a slice on another jack while another device listens through the relays, the antenna stays
  with that device, and the person handing transmit over is told as when tuning (ruling 5.11a, D61).
  Closing the transmit slice hands transmit over first, so it follows the same rule. The new transmit
  slice transmits on its own band's transmit antenna, and the relays go back to the kept antenna after
  each transmission. Its flag shows "Not receiving" and names the device. It gets its jack when no other
  device listens on the kept one.
- `applyAlexAntennaForBand` splits in two. Its transmit branch is unchanged. A new
  `applyReceiveRouting()` takes `trxAnt` and `rxOnlyAnt` from the owner's jack and the XVTR receive
  flag from whether the owner is on a transverter (as `Alex.cs:350-365` applies the XVTR box only on
  a transverter). The flags `rxOutOnTx`, `ext1OutOnTx`, `ext2OutOnTx`, `rxOutOverride` and
  `useTxAntForRx` keep their meaning.
- It runs on a jack change, slice add or remove, a transmit-slice change, a band or transverter
  change, the return to receive, connect, and any Antenna Control flag change.
- `m_lastBand` stops deciding the receive routing. `m_keptRxAntennaBand` (the iPhone relay
  listener's kept antenna) becomes a kept jack fed into the arbiter, so a relay listener keeps
  priority as it does today.
- A slice whose jack goes through the relays, that is not the owner and needs a different jack, gets
  `SliceModel::receiveConflict()`, a `ReceiveConflict { bool blocked; RxJack wanted; RxJack held;
  int holderSliceIndex; bool holderIsTx; }`, with a `receiveConflictChanged` signal. The flag shows
  the amber line from the mockup: "Not receiving: the first receiver is listening on <held> for
  the transmit slice. This slice needs <wanted>." (or "for slice <letter>"). The slice is not
  removed and its audio is not changed: what it hears comes from the held jack, and the line says
  so. Muting it would be a new behavior for JJ to decide, so this spec does not.

**Allocator.** `SliceStreamAllocator::Stream` gains `int inputKey`. `placeSlice`, `joinStream`,
`retuneSlice` and `rejoinStream` take the slice's key and only co-host slices with equal keys;
otherwise they claim a free DDC, or return Rejected with a reason through the existing path. The
key is built from (ADC, jack when it goes through the Alex relays, transverter slot). It is constant on boards with no Alex, so
placement there is exactly today's. `rejoinCandidateStreams` (`RadioModel.cpp:16579-16656`)
compares keys instead of antenna labels. A jack change re-places the slice through
`bindSliceToStream`, not only `requestDdcAssignment()`.

**ADC selection on the wire.** `buildStreamConfigsForCodec` (`RadioModel.cpp:40550-40563`) stops
reading the first slice's label and passes each stream's ADC from the jack table.
- P2: the per-DDC ADC bits in `adcCtrl1/adcCtrl2` (`P2CodecOrionMkII.cpp:1334-1374`) come from the
  stream's ADC. `P2CodecHermes` keeps ADC 0.
- P1 acts only on `RxJack::Rx2`, never on `adc == 1`: the EXT1/EXT2 rule is P2's. The bank 4 word starts from today's default (`P1RadioConnection.cpp:4264-4273`), and the
  slot of each stream on `Rx2` is set to ADC 1. Every other slot keeps its default bits, so with no
  slice on `Rx2` the word is unchanged byte for byte. When the per-MAC override
  `hardware/<mac>/p1AdcCntrl` is set, it still wins, as today.

**Regression invariant.** With one slice, on a jack equal to its band's default, and no
transverter, every P1 and P2 frame matches today's (`tst_p1_regression_freeze`,
`tst_p2_regression_freeze`).

### 5.5 Receiving on a transverter

- **Gain offset.** The transverter's gain is subtracted from every level shown or compared for a
  slice on it. Thetis returns the negative (`GetRXGain`, `xvtr.cs:5605`) and adds it into
  `RXCalibrationOffset` (`console.cs:21062-21078`). Consumers in NereusSDR: the S-meter and meter
  items, the panadapter and waterfall level scale, squelch thresholds, the peak readout, CAT `ZZSM`
  (Thetis `CAT/CATCommands.cs:6290-6327`) and TCI `calibration_ex` (5.11).
- **"Same as the IF band"** resolves to the Antenna Control row of the band the IF falls in, with
  that row's XVTR box applied, because the slice is on a transverter (`Alex.cs:350-365`). OZ1CT's
  Thetis setup, with XVTR ticked on 10 m, carries over unchanged. A 2 m IF uses the 2 m row, which
  NereusSDR has and Thetis does not.
- **Filters and TX antenna** follow the frequency the radio tunes, which is the IF: Alex HPF, LPF
  and BPF selection, and the TX antenna from the IF band's row, as Thetis's `AntBandFromFreq`
  translates first.

- **Diversity (V4).** The pair is the first receiver and the second, on ADC 0 and ADC 1
  (`RadioModel::diversityActive`, `RadioModel.cpp:41165-41177`). On a transverter both legs tune the
  same IF. The first leg takes the slice's jack through the arbiter in 5.4 and the second hears the
  RX2 jack. When the transverter's input is `Rx2`, the diversity control is disabled with "<name>
  already uses the RX2 jack".
- **Receive leveler and S-meter.** The gain offset goes into `RadioModel::rxMeterOffsetDb()`
  (`RadioModel.cpp:12680`), which already feeds the meters, so nothing else applies it a second time.

### 5.6 Transmit routing (early review)

**`enum class TransmitThrough { XvtrOutput, AntennaOutput, ReceiveOnly }`** replaces Thetis's
Disable PA, XVTR RF and RX Only columns:

- **XvtrOutput** ("XVTR output, radio PA off"): sets the transverter relay bit and disables the PA,
  as `console.cs:31602-31616` does with `GetDisablePA` driving both `SetXVTREnable` and `DisablePA`.
  - Relay: P1 frame `C0 |= 0x24`, `C2 = (xvtr_enable & 1) | ...`
    (`ChannelMaster/networkproto1.c:657-663`); P2 byte 1400 bit 0
    (`ChannelMaster/network.c:1028`).
  - PA off: P1 frame `C0 |= 0x12`, C3 bit 7 from `prn->tx[0].pa` (`networkproto1.c:578-586`); P2
    byte 58 (`network.c:904`). With the PA disabled the main T/R relay never closes on transmit
    (`ChannelMaster/netInterface.c:378`).
- **AntennaOutput** ("Antenna output, radio PA on"): both bits off, for a transverter that takes
  high drive.
- **ReceiveOnly**: MOX, TUNE, 2-Tone, VOX and PTT are refused while the transmit slice is on it,
  with the reason shown (`console.cs:15312-15334`; PTT in `PollPTT`, `:25470`; MOX at
  `:29378-29382`). The buttons are disabled, not hidden.
- **Dropped:** XVTR RF TX (nothing calls `GetXVTRRF`) and the hidden "Disable ANAN PA" checkbox,
  whose handler is commented out (`xvtr.cs:5996`).

**The transmit slice decides.** The transmit slice's transverter decides routing, drive, power and
transmit pins, as Thetis's TX transverter follows the TX VFO (`console.cs:31585-31589`, and
`:32716-32741` for VFO B).

**Connection interface.** `RadioConnection::setTransverterTx(TransverterTx)` with
`struct TransverterTx { bool onTransverter{false}; bool relay{false}; bool paOff{false}; }`, pushed
whenever the transmit slice, its transverter or that transverter's `txThrough` changes, and before
the MOX flip in the same place the transmit antenna is applied today (`onMoxHardwareFlipped`,
`RadioModel.cpp:37066-37092`). `CodecContext` gains `bool xvtrEnable` and `bool txOnTransverter`.
Every codec writes `xvtrEnable` where it writes 0 today (section 2). The PA bit becomes
`disableHfPa || transverterTx.paOff`, so the existing "Disable HF PA" setting still wins.

**CW and the radio's own keyer.** A key in the radio's jack can key the transmitter without the
app's MOX. So `setTransverterTx` is pushed when the transmit slice or its transverter changes, never
only at the MOX flip, and the CW keyer gate holds the radio's keyer off until that push has gone out.
On a receive-only transverter the gate stays off with the same reason as MOX: it already asks the
transmit check first (`CwKeyerController.cpp:217`, `RadioModel::bandPlanCheckForTxSlice`,
`RadioModel.cpp:26796`). Full break-in (QSK) stays off on a transverter, as the CW work already
decided: its rule and its words exist ("QSK is off on transverter bands."), waiting on
`CwKeyerController::txOnTransverterBand()` (`CwKeyerController.h:129`), which returns false until
this work fills it in.

**CW and the transmit pins (JJ's decision, 2026-12-22, refined 2026-12-23).** On a transverter whose
pins (5.8) a CW key would change, the pins switch and settle before any RF, and the RF ends before
they switch back. "Would change" compares the receive pins in force with `OcMatrix::maskFor(band, tx)`
for a plain key (`RadioModel::transmitPinsSwitchOnCwKey`), so a pin set to TUNE only, or the same pins
on receive and transmit, change nothing. Ordinary bands and every other transverter keep their CW.

The radio shapes all CW, whatever the source, and an ANAN sends none while its keyer is not enabled on
the wire. So "CW is allowed" and "the radio's keyer is on" are two things there. `CwKeyerController`
still decides the first. The second also needs a step of `MoxController`'s own walk
(`CwKeyerStep`), and the connection refuses the enable without MOX as a last guard
(`cwWireUnderMox`):

| Step | What happens | Ends when |
|---|---|---|
| Off | Receive. Keyer off and break-in off on the wire. | A key |
| Pins | The pins and MOX go out together, more than once. | The connection says two have gone out |
| Settling | 30 ms (`kRfDelayMs`). | The timer |
| Enabling | The keyer's enable goes out, more than once. | As Pins |
| On | The radio keys, from its jack too. | MOX off |
| Finishing | The last elements that waited go out. | They have |
| Stopping | The keyer's enable goes off. | The connection says so, 100 ms at most |
| Tail | The radio finishes its last element: twice the RF delay and ramp, plus 3 ms (`cwKeyerTailMs`). | The timer, then MOX and the pins go off |

- **The app's own CW** (typed text, a serial key, hot keys, TCI, remote devices) cannot rely on the
  radio to raise PTT, so with break-in on its first key-down waits in `CwKeyLine`, and the app raises
  MOX itself. Everything then goes out late by what the first element waited, with its lengths and
  spacing kept. The break-in delay runs in the app instead of the radio. With break-in off only MOX
  sends, and a key before it waits for nothing.
- **The key in the radio's jack** works once MOX or a footswitch is on. In receive it does not send,
  and the CW pages say "On this transverter, turn MOX on before using the key in the radio."
- **A key already down when the keyer comes on** starts there with the radio's own shaped rise, so
  what is left of it goes out without a click.
- **A stop** (Stop, an SWR trip, a range left, inhibit, disconnect) waits for nothing: the keyer's off
  goes out first, then MOX and the pins. On Protocol 1 the radio may still finish the shaped fall it
  is in, which the app cannot shorten.
- **Edits under a key** that would move the transmit pins wait for the unkey, and a slice that leaves
  the transverter ends the key in its own order first.
- **Radios that cannot wait.** A Hermes Lite 2 keys from its jack whatever the app says (Hermes-Lite2
  `gateware/rtl/control.v:785-818` [@7472bd1]), Metis with the HPSDR kit raises PTT from its keyer
  without break-in, and nothing is known of the Red Pitaya. CW stays off there, with "CW is off on
  this transverter. Its transmit pin must switch before the radio sends." Setup's two pages with the
  pins also warn on a Hermes Lite 2 that its key jack can transmit before the pins switch.

**Amplifier and tuner (V5).** While the transmit slice is on a transverter,
`RadioModel::publishAccessoryBand` (`RadioModel.cpp:7372`) and the 4O3A listener's
`setSliceFrequencyHz` (`:7320`) send nothing, so both keep the last regular band. The RF2K-S follows
as a TCI client and sees the sky frequency like any TCI program; what it does with one outside its
bands is hardware check 5. The HL2 I/O board gets the sky frequency, as mi0bot sends its VFO
frequency (mi0bot `console.cs:25893`).

The Tuner Genius does not tune on a transverter, whichever way the transverter transmits: the TUNE
on its panel, a remote window's, the phone's and the button on the tuner itself are refused with
"The tuner is not used on a transverter." before anything is keyed and before the amplifier is
switched. The panels show their TUNE disabled with those words.

**Drive gain and adjust.** Each transverter band has a PA gain and nine drive-adjust steps (10% to
90%) in the active PA profile, the same model as an HF band (`Console/setup.cs:24020-24065`). The
transverter editor and PA Gain by Band edit the same values. Board defaults for VHF0 to VHF13:
63.1 dB on the 7000D, G2, G2E, Anvelina and Red Pitaya; 56.2 dB on the others
(`Console/clsHardwareSpecific.cs:476-501, 680-758`); 38.8 dB on HL2 (mi0bot
`clsHardwareSpecific.cs:768-796`). Thetis looks up the gain by the transmit band, which is the
transverter's band, never the IF's (`BandByFreq`, `console.cs:6452`; lookup `:46801-46811`).

**Power.** Each transverter band keeps its own RF Power slider position (`TransmitModel` power by
band), loaded when the transmit slice moves onto it. That is all Thetis's XVTR Power column does:
`GetPower` has no caller, and `udPower` only stores the slider value
(`xvtr.cs:6017-6021`, `console.cs:12120-12124`). Max power per band ("Actual power at 100%") comes
with the per-band slots (`setup.cs:23853-23860, 24248-24258`).

**TUNE on a transverter.** The setting "TUNE uses each transverter's remembered power"
(`TransverterTable::tunePowerFromTransverter`, off by default) ports "Use XVTR PWR for Tune"
(`xvtr.cs:5946-5949`). Thetis's only use is `console.cs:46790-46795`: with it on, moving the slider
during TUNE on a transverter writes that transverter's power. NereusSDR: with it on, TUNE on a
transverter uses and updates the transverter's power; with it off, TUNE uses the band's tune power,
as on HF.

**P2 drive gate.** The gate that zeroes drive on GEN, WWV and 2 m reads the IF frequency today, so
the 1296 transverter (IF 2 m) could never transmit. It is NereusSDR's own gate: Thetis zeroes those
bands through their 100 dB PA gain instead (`clsHardwareSpecific.cs:476-480`). The gate passes when
`txOnTransverter` is set, and is unchanged otherwise. A transverter band's gain comes from its own
row, which is never the 100 dB sentinel unless the operator sets it.

### 5.7 Transmit safety (early review; NereusSDR differs from Thetis)

- **Band edges.** A slice on a transverter may transmit only inside that transverter's range.
  Thetis skips the check entirely on transverter bands (`CheckValidTXFreq`, `console.cs:6780-6781,
  6818`). `BandPlanGuard::checkMoxAllowed` gains a transverter arm: inside the range, allowed;
  outside, refused with "Outside <name>'s range". The extended transmit setting does not widen a
  transverter's range. On the air the check runs again on every change of frequency, XIT, filter or
  mode, before any of it is sent; a change that fails it ends the key first
  (`RadioModel::holdTransmitInsideRange`). Off a transverter the same check ends a key whose signal
  passes a band edge (`BandPlanGuard::checkBandEdges`), except with extended transmit on; from one
  allowed ordinary band to another the key stays on, and the new band's power is set at the unkey.
  **Bench decision, 2027-01-01.** A change of transverter slot, LO, LO correction or transmit
  output ends the key, including any digital voice tail. The relay, PA state, pins, frequency and
  drive wait for receive. A held PTT must be released before it can key the new route. Off a
  transverter, any carrier above 61.44 MHz (2 m,
  and past its ends with XIT) is refused with extended transmit too, and both protocols send no
  drive there.
- **Mode.** The mode allow-list is unchanged. CW transmits on a transverter as it does on HF, checked
  on the carrier alone (`BandPlanGuard::isValidTxPassband`). FM transmit stays refused until its own
  design lands (section 9).
- **Two checks, one answer.** The MOX check and the CW keyer gate share
  `RadioModel::bandPlanCheckForTxSlice`, so the transverter arm goes there once.
- **SWR protection.** Skipped while transmitting through `XvtrOutput`, because the radio's SWR bridge
  is not in that path. Thetis skips it for every transverter (`console.cs:26109`).
  `SwrProtectionController` gains `setTransverterXvtrOutput(bool)` next to `setHfPaDisabled`, and the
  trip is bypassed when either is set. With `AntennaOutput`, full power goes through the bridge, so
  protection stays on.

### 5.8 Band outputs

- Each transverter band has seven receive pins and seven transmit pins in `OcMatrix`, keyed
  `hardware/<mac>/oc/{rx,tx}/VHF<n>/pin<p>`.
- **Pin actions per group.** Thetis keeps transmit pin actions per group: 0 is HF to 2 m (with GEN
  and WWV), 1 is VHF0 to VHF13, 2 is the SWL bands (`Console/HPSDR/Penny.cs:71`, `getGroup`
  `:202-257`). `OcMatrix::pinAction` and `setPinAction` take an `OcGroup { Hf, Transverter, Swl }`.
  Today's single set becomes the Hf group's. The others default to MOX, TUNE and 2-Tone, Thetis's
  initial value (`Penny.cs:59`), except that the Swl group reads the Hf group's until it is changed:
  the shortwave broadcast bands followed that set before it was split. The Hf group keeps today's key, `.../oc/actions/pin<n>/action`, so
  nothing moves and an older version still reads it; the others are
  `.../oc/actions/{transverter,swl}/pin<n>/action`.
- The Hermes Lite 2's I/O board preset, applied at every connect, clears and fills the radio's own
  bands only. It leaves a transverter's pins as they were set up.
- **maskFor applies the actions.** Done on main since 2026-10-26 (`OcMatrix.cpp:157-240`), with one
  action per pin. What is left is to look the action up in the band's group. The rule it ports, for
  reference:

  ```
  // From Thetis Console/HPSDR/Penny.cs:332-352 [v2.10.3.15]
  case TXPinActions.MOX: // tx only
      nBit = tx && !tune && !twoTone ? 1 : 0;
  case TXPinActions.TUNE: // tune
      nBit = tune ? 1 : 0;
  case TXPinActions.TWOTONE: // twoTone
      nBit = twoTone ? 1 : 0;
  case TXPinActions.MOX_TUNE: // tx or tune
      nBit = (tx || tune) && !twoTone ? 1 : 0;
  case TXPinActions.MOX_TWOTONE: // tx or twoTone
      nBit = (tx || twoTone) & !tune ? 1 : 0;
  case TXPinActions.TUNE_TWOTONE: // tune or twoTone
      nBit = tune || twoTone ? 1 : 0;
  case TXPinActions.MOX_TUNE_TWOTONE: // tx or tune or twoTone
      nBit = tx || tune || twoTone ? 1 : 0;
  ```
- **Which band drives the pins.** Thetis: transmitting, the TX VFO's band; receiving, RX1's band
  (`Penny.cs:174-177`). NereusSDR: transmitting, the transmit slice's band; receiving, the band of
  the slice that owns the first receiver (5.4). On a transverter that band is the transverter's.
  `RadioModel` computes both masks and pushes them through
  `RadioConnection::setBandOutputs(BandOutputs)`, `struct BandOutputs { quint8 rx{0}; quint8
  tx{0}; }`, where `tx` already has the actions applied for the current TUNE and 2-Tone state. It
  pushes on any change to those inputs and before the MOX flip, right after the relay when the
  transverter changes, and holds a change of transmit slice until the unkey with the relay. The
  connections pick `rx` or `tx` by their MOX state and stop reading the band from a frequency (`ocBandFrequencyHz` goes).
- **CW.** Where a key would change a transverter's pins, they switch 30 ms before the radio's keyer is
  enabled and switch back after its last element (5.6). On a Hermes Lite 2 the pin page and the
  transverter page warn about its key jack.
- **USB band output cable.** It sends 0 on a transverter, because Thetis's table has no code for one
  (`UsbBcdOutput.cpp:349-360`). A test pins it, so growing the band list cannot change it.
- **Anvelina DX outputs** 7 to 10 are plain switches with no band, so nothing changes.
- **Not copied from Thetis.** Its setup has no handlers for VHF12 and VHF13 (`setup.cs:14507-14888`),
  so their pins are always 0; ours work for all 14. Its transverter B mask is hard-coded to `0x70`
  (`setup.cs:14519`).
- **Out of scope here:** Thetis's Split Pins (pins split between the RX1 and RX2 bands,
  `Penny.cs:149-170`, `setup.cs:17616-17642`) and the per-pin PA state (`TXPinPA`, `RXPinPA`).
  NereusSDR has neither today. When Split Pins is built, the transverter group uses the configured
  split, not `0x70`.

### 5.9 Hermes Lite 2 (mi0bot is authoritative)

- **PA off** on HL2 is the Apollo tuner bit: `EnableApolloTuner(!bit)`, "This call used on HL2 to
  enable/disable PA" (mi0bot `netInterface.c:623-633`, setting `0x8` in bank 10 C2). NereusSDR
  already ports it (`P1CodecHl2.cpp:233-247`). `TransverterTx::paOff` feeds it.
- **The relay bit** is still sent in bank 16 C2 bit 0 (mi0bot `networkproto1.c:1157`), harmless on
  HL2.
- **Labels.** HL2 has no XVTR jack. Its "Transmit through" first choice reads "RF output, radio PA
  off", since the low-level signal leaves the normal RF connector.
- **Inputs.** ANT, plus "Alt RX" (`RxJack::Hl2AltRx`) when the N2ADR I/O board is present
  (mi0bot `xvtr.cs:678-683, 6052-6098`). Selecting it sets the I/O board aerial mode 2
  (mi0bot `console.cs:32712-32717, 25624-25636`; written to `REG_RF_INPUTS`, `:25848-25851`), and
  on a transverter with it, `rx_only_ant` is 1 (mi0bot `Alex.cs:359-372`). NereusSDR feeds
  `hl2IoBoardAerials` from the first receiver's owner (5.4).
  - The transverter's input decides alone. mi0bot also takes Alt RX on every transverter while its
    "TX antenna for RX" (`TRxAnt`) is off, the default (`Alex.cs:366-367`); that would leave ANT
    without effect.
  - Alt RX is a transverter's input only, as in mi0bot, whose transverter form alone lists it. An
    ordinary band stays on the antenna.
  - The aerial mode never changes on the air. mi0bot selects mode 0 for transmit and its poll writes
    that after the key; here the mode stays, and a change made meanwhile goes out after the unkey.
    In mode 2 the I/O board itself passes its PureSignal input in place of Alt RX on transmit
    (the HL2IOBoard README, `REG_RF_INPUTS`).
- **Band outputs** use the same rule as other boards. mi0bot's HL2-only "higher band wins" receive
  rule (`Penny.cs:174-198`) belongs with Split Pins and is out of scope.
- **Ext-ctrl band index.** `OcMatrix::extCtrlBandIndex` maps VHF0 to VHF13 to 13 to 26, as mi0bot
  does.

### 5.10 Screens

The mockup was rebuilt on December 22 from captures of `25f72b44c`, and now also shows a transverter's band
stack (the panel and the right-click list), the disabled Diversity window and band zoom on a transverter.

The mockup is built from captures of the running app (`nereus_visual_preview --workspace-preview`,
1512 x 869 at 2x; Setup at 900 x 650). Existing screens are the real captures; a new part is drawn
only where nothing exists yet, in that component's own conventions.
[`2026-10-25-transverter-mockups/SOURCES.md`](2026-10-25-transverter-mockups/SOURCES.md) lists each
piece as a real capture, a moved real part, or new, and the build it was captured from.

- **Setup > Hardware > Hardware Config > Transverters** (the hidden XVTR tab, renamed and shown,
  between OC Outputs and Calibration): a list of used slots (enabled box, name, range, LO, jack,
  transmit route), "N of 14", Add and Remove, the TUNE setting, and an editor for the selected
  transverter with four groups: Frequencies (name, covers, LO, LO error, and the IF line),
  Receive (input jack, which receiver it lands on, gain and what it does to the meter), Transmit
  (the three-way choice, drive gain, remembered power, drive adjust), Band output pins (with a
  button that opens OC Outputs). Built from the Setup widgets on the captured pages.
- **Antenna / ALEX > Antenna Control:** the XVTR rows go from both grids. The RX grid gains a
  Transverters column naming the transverters that use each row (5.5): those on "same as the IF
  band" take the row's receive jack, filters and TX antenna; those on XVTR IN take its filters and
  TX antenna.
- **OC Outputs:** a Transverters subtab after SWL (the VHF placeholder stays hidden), laid out like
  the SWL subtab: RX and TX matrices with one row per used transverter and a reset button, then the
  transverter group's own TX pin action box, the same box the HF subtab has.
- **PA > PA Gain:** the captured table has no 2 m row and no section headers, so one row per used
  transverter follows WWV, named as set up (the XVTR row goes). A receive-only transverter shows
  "receive only" in place of its gain.
- **Band buttons, both surfaces.** The pan BAND flyout gains a row of transverter buttons, named as
  set up, after WWV, in the flyout's own 48 x 26 buttons. The menu bar's Band menu gains a
  Transverters submenu in place of the hidden VHF one (`MainWindow.cpp`, R-R3-49). A disabled
  transverter shows disabled with the tooltip "Turned off in Setup". The flyout acts on its pan's
  slice; the menu acts on the active slice.
- **Band stack:** the panel and the right-click popup list a transverter's spots under its name, with
  the same rows and menus as any band.
- **Next band and Previous band** (keys, controllers and front panels): after the last band in
  `kBandGrid` come the enabled transverters in slot order, then it wraps (V3). The step starts from
  the slice's band, not its frequency.
- **Band zoom:** on a transverter, `BandPlanManager::bandViewEdgesHz` is not asked; the view is the
  transverter's range (V6), with the same margin and rate choice as `BandPlanManager::bandView`: a range
  wider than 92% of the highest rate (1.413 MHz at 1536 kHz) shows that much, clamped inside the range
  and following the slice, as for a wide band today. 144H's 2 MHz is such a range. The saved zoom is kept under the
  transverter's band.
- **Extended view** shows what the radio's own inputs carry, which a transverter's frequencies are
  not among. While the pan's slice is on one it is off, asks for no receive filter bypass, and its
  menu entry is disabled with "Extended view is not available on 144H. It shows only what the radio
  receives directly." The operator's choice comes back with the slice. The same in a remote window
  and on the phone.
- **Other receive antenna controls:** the RX applet's button, the ANT flyout's RX list, the flag
  menu's antenna list and the container antenna buttons show the jack in use and are disabled with
  "Set by <name> in Setup", as the flag's button is.
- **Slice flag:** an amber tag with the transverter's name in the header, after the TX badge, in
  the SPLIT badge's place and geometry (36 x 18, header spacing 2) and the workspace amber colours
  (`kBadgeWarnBg`, `kAmberBorder`, `kAmberText`); outlined when receive only. While on a
  transverter an IF line under the header, in the flag's access-line convention (`#c8d8e8`,
  10 px), reads "IF 28.120000 MHz · Jack XVTR IN", and the receive antenna button shows the jack,
  disabled, with the tooltip "Set by <name> in Setup" (5.4). The button gains a `:disabled` text
  colour (`kTextInactive`); today's flat button style has none. On an HF band the same button
  opens its existing antenna menu and picks the slice's own jack (5.4). The amber "Not receiving"
  line (5.4 wording) sits at the foot of the flag in the flag's existing output-notice convention
  (`m_outputNotice`: `kAmberText`, 10 px, word wrap) when the slice lost the first receiver.
- **TX applet:** MOX, TUNE, VOX and 2-Tone are disabled, with the reason on hover, while the
  transmit slice is on a receive-only transverter. VOX is included because it keys the same
  transmitter.
- **Pan scale:** labels follow the sky frequency, and the band-plan strip draws the selected
  plan at the sky frequency, as `drawBandPlan` already does for any pan centre. The ARRL and IARU
  plans have nothing above 54 MHz, so the strip is blank there (the mockup's capture uses ARRL).
  RAC Canada has 144, 222 and 432 MHz segments, which show on those transverters. No plan has
  1296 MHz.

### 5.11 Remote, phone, CAT and TCI

- **The Core owns the table.** Remote windows read and edit it through a facade in the
  `AlexAntennaFacade` pattern, so Setup works the same remotely.
- **Station link.** A link feature `transverters` (in the `BandLinkFit` pattern, `band2m`) carries
  the table and each slice's transverter slot. `MirrorEnumDomain` accepts VHF0 to VHF13. Per-band
  lists sent to an older peer drop the transverter entries, as `kListEntriesWithout2m` does for
  2 m. An older peer sees a slice on a transverter at its sky frequency, and the server refuses
  that peer's changes to it with "Update NereusSDR to control transverter slices".
- **Band stack for older peers.** The mirrored band stack drops transverter lists for a peer that did
  not declare `transverters`, and a command naming one is refused with the same words.
- **Catalog.** `StationCatalog` offers Transverters, and its band list gains the enabled
  transverters by name.
- **Phone.** The band list (`ios/NereusApp/Band/BandStackModel.swift`) gets the Transverters row; the
  flag (`ios/NereusApp/Band/VfoFlagView.swift`) gets the tag and the "Not receiving" line. Editing
  the table from the phone is out of scope.
- **CAT.** `ZZUA` returns the 14 names, each padded to 5, blanks for unused or disabled slots
  (`console.cs:9655-9666`). `ZZBS` and `ZZBT` accept `V00` to `V13` (`CAT/CATCommands.cs:1603-1623`,
  `String2Band` `:10227`). `ZZBG` reports group 1 while on a transverter (`CAT/CATCommands.cs:1499`,
  `CATBandGroup` `console.cs:7352-7368`). `ZZSM`
  includes the gain offset. Band up and down (`ZZBU`, `ZZBD`) are unchanged.
- **TCI.** `calibration_ex` fills its transverter field from `RadioModel::calibrationXvtr`, which
  returns the receiver's gain offset instead of 0 (`TciProtocol.cpp:1107-1108`). Thetis sends it
  under the wrong receiver index (`TCIServer.cs:5106-5110` against `console.cs:11795, 11808`);
  NereusSDR sends it under the right one.

### 5.12 Shipping gate

The `Transverters` entry in `UnbuiltFeatureList` (`src/core/UnbuiltFeatureList.h:68`) lifts when the
feature ships. Until then every surface stays gated as today: the Radio menu entry, the band
menu row, the Setup tab and the OC subtab. Band button 13 and antenna button 5 on the meter items
belong to the retired `Band::XVTR` and stay hidden after the gate lifts (5.2). Transverter buttons
on the meter's band button item are not in the mockup and are out of scope.

### 5.13 Going back to a version without transverters

A version without transverters must read everything it knows. Three stored values hold bands or
frequencies it refuses, so each keeps its old form under its old key, and the transverter part goes
beside it:

| Old key (`hardware/<mac>/...`) | Holds | Beside it |
|---|---|---|
| `pa/profile/<name>` | The 171 fields of the 14 rows, byte for byte as before | `pa/transverterProfile/<name>`: 168 fields, written once a row differs from the radio's default |
| `receiveLayout` | A slice on a transverter at its IF | `Transverters/ReceiveLayout`: its transverter, frequency and IF. Not used once the slice has been left at another frequency |
| `bandstack/Document` | Every band but the transverters' | `Transverters/BandStack` |

A development version wrote all three joined. Those still load and are rewritten split. Every other
key this work writes is per transverter band or under `Transverters/`, and an older version ignores
it. A radio's older remote peers get no transverter keys (5.11).

## 6. Error handling

| Situation | What happens |
|---|---|
| A transverter's IF is outside what the board tunes | The editor shows the amber IF line and refuses to enable it. A stored table that fails on a different board loads disabled with the same line. |
| Ranges of two enabled transverters overlap | Allowed (OZ1CT needs it). Typing picks by decision 1. The editor notes "Overlaps <name>; typed frequencies pick <first> unless a slice is already on <name>". |
| A slice's remembered jack is not on this board | It uses the band default, silently. |
| A slice needs a free DDC for its jack and none is free | Placement is Rejected through the allocator's existing path, with its reason shown. |
| Transmit slice on a receive-only transverter | MOX, TUNE, 2-Tone, VOX and PTT refused with the reason. |
| The keyer's pins or enable are not answered within half a second (5.7) | The key ends in the normal order and what was waiting is dropped. The reason goes to the log. |
| Transmit outside the transverter's range | Refused: "Outside <name>'s range". |
| A transverter is disabled or removed while a slice is on it | The slice leaves the transverter: it moves to the IF frequency on the IF band, with the band's antenna. NereusSDR's own call: the slice stays audible rather than jumping elsewhere. |
| A saved layout or band stack entry names a transverter that is gone or disabled | The slice opens at the IF frequency on the IF band, as in the row above. |
| Diversity is on when the slice moves to a transverter on RX2 | Diversity turns off, and the control says why (V4). |
| An older remote peer | As 5.11. |

## 7. Hardware checks (pending hardware)

Each needs a person at a radio. None is assumed.

1. **7000DLE: which jack feeds which ADC.** Today NereusSDR puts EXT1 and EXT2 on the second ADC.
   Observe with one slice on EXT1 and a signal only on the RX2 jack, then only on EXT1. Decides the
   jack table's RxOnly rows (5.4). OZ1CT or any 7000 owner. **Pending hardware.**
2. **7000DLE: transmit through the XVTR output.** With the relay bit set and the PA disabled, RF
   comes out of the XVTR SMA at low level, and none reaches ANT1 to ANT3. Dummy loads on all
   outputs, low drive first. **Pending hardware.**
3. **ANAN-G2 (JJ's bench):** checks 1 and 2. **Pending hardware.**
4. **1296's IF:** the 7000DLE receives and transmits at 144 MHz with the relay bit and PA-off set,
   and the drive gate passes. **Pending hardware.**

5. **4O3A amplifier and tuner, and RF2K-S:** what each does while the transmit slice is on a
   transverter. **Pending hardware.**
6. **CW from the radio's key jack on a transverter:** the first element goes out of the XVTR output,
   with none on ANT1 to ANT3. **Pending hardware.**
7. **Diversity on 144H:** the null and the peak move with phase and gain, with XVTR IN and RX2 as the
   two legs. **Pending hardware.**

8. **CW where an output pin switches the transverter**, on an ANAN, both protocols: a scope on the pin
   and the RF, with typed text, and with MOX and then the key. The RF starts at least 30 ms after the
   pin and ends before it, also with the key held as MOX comes on, and nothing goes out with a key
   pressed in receive. **Pending hardware.**

Plus OZ1CT's own check: 144H and 144V received at one frequency at once, on XVTR IN and RX2.

## 8. Acceptance criteria and evidence

| # | Criterion | Evidence |
|---|---|---|
| AC1 | `toIfHz` and `toSkyHz` are exact inverses, including LO error in kHz with 3 decimals; 144.120 MHz on 144H gives 28.120 MHz; 1296.050 on 1296 gives 144.050. | Unit |
| AC2 | Selection: on 144V at 144.120, typing 145.000 stays on 144V; from HF, typing 144.120 picks 144H; a disabled slot is never picked; outside every range gives -1. | Unit |
| AC3 | VHF0 to VHF13 have labels and keys, `Count == 42`, `kPerBandStateCount == 29`, and no store writes a VHF band into a GEN key. | Unit (`tst_band_2m` and new band tests) |
| AC4 | Old PaProfile strings load, with transverter rows at the board defaults (63.1, 56.2, 38.8 per board). | Unit (`tst_pa_profile`) |
| AC5 | Per-slice jack: two slices on 80 m, A on ANT1 and B on EXT1; picking ANT1 on A does not change B; editing the 80 m grid row resets both. | Unit and integration (`tst_antenna_routing_model`) |
| AC6 | Allocator: two slices at one frequency with different input keys get two streams; equal keys share one; no free DDC gives Rejected with a reason. | Unit (`tst_slice_stream_allocator`) |
| AC7 | Arbitration: the transmit slice owns the first receiver; with none, the lowest slice index; the loser carries `receiveConflict` with the right jacks; a slice on Rx2 is never in conflict. | Unit |
| AC8 | Regression: one slice, default jack, no transverter, P1 and P2 frames unchanged byte for byte. | Unit (`tst_p1_regression_freeze`, `tst_p2_regression_freeze`) |
| AC9 | A slice on Rx2 puts its DDC on ADC 1 on P2 (adcCtrl bits) and its slot on ADC 1 on P1 (bank 4 word); the `p1AdcCntrl` override still wins. | Unit (codec tests) |
| AC10 | XvtrOutput sets P1 bank 16 C2 bit 0 and bank 10 C3 bit 7 as PA off; P2 byte 1400 bit 0 and byte 58; AntennaOutput sets neither; HL2 PA off goes through the Apollo bit. | Unit (byte-lock: `tst_p1_codec_standard`, `tst_p1_codec_hl2`, `tst_p2_codec_orionmkii`, `tst_p2_codec_saturn`) |
| AC11 | Receive only refuses MOX, TUNE, 2-Tone, VOX and PTT on the transmit slice and shows why. | Unit and UI capture |
| AC12 | P2 drive gate passes for 1296 (IF on 2 m) and still zeroes 2 m with no transverter. | Unit (`tst_p2_drive_level_wire`) |
| AC13 | Band edges: transmit inside the transverter's range allowed, outside refused; extended does not widen it. SWR trip bypassed only for XvtrOutput. | Unit (`tst_band_plan_guard`, `tst_swr_protection_controller`) |
| AC14 | `maskFor` matches Thetis's action table for all 7 actions and all 8 combinations of tx, tune and 2-Tone; receive pins follow the first receiver's owner, transmit pins the transmit slice. | Unit (`tst_oc_matrix`) |
| AC15 | Gain offset lowers the S-meter, display scale, squelch, `ZZSM` and `calibration_ex` by the transverter's gain. | Unit |
| AC16 | CAT `ZZUA`, `ZZBS V00`, `ZZBT V01`, `ZZBG` behave as 5.11. | Unit (CAT tests) |
| AC17 | Remote: a current peer sees and drives transverters; an older peer gets 15-entry lists and a clear refusal. | Integration (link tests) |
| AC18 | Screens: the four Setup pages, the band menu, and the slice flag in each state (on a transverter, receive only, not receiving) match the mockup in the workspace look. | UI captures (`tests/visual`, new scenes), JJ looks |
| AC19 | Section 7 checks 1 to 8 and OZ1CT's dual-polarization receive. | Hardware, pending |
| AC20 | A slice on 2 m directly, tuned from 144.100 to 144.200 stays on 2 m; the same frequency typed from 20 m picks 144H; the 2 m button and a 2 m stack entry go to 2 m. | Unit |
| AC21 | A transverter's stack saves, cycles and recalls on its own band; an entry outside the range is skipped; a region change leaves the list alone; an older peer never receives it. | Unit (band stack tests) |
| AC22 | Next band from the last grid band goes to the first enabled transverter, and from the last transverter wraps to the first band. | Unit (hot key targets) |
| AC23 | A layout with a slice on 144H saves and restores it on 144H. `streamCentreHz()` for its stream reads 144 MHz, and a recording made there names 144 MHz. | Unit |
| AC24 | The CW keyer gate stays closed until the transverter bits are sent, and closed on a receive-only transverter; QSK is refused with its existing reason on any transverter. Where a CW key switches pins, the keyer is on only in the steps Enabling, On and Finishing, and every stop in every step turns it off first. | Unit (CW keyer tests, `tst_transverter_tx_model`, `tst_p1_cw_key_overlay`, `tst_p2_cw_wire`) |
| AC25 | With the transmit slice on a transverter, the amplifier and tuner get no band or frequency, and the USB band output sends 0. | Unit |
| AC26 | Diversity is refused on a transverter whose input is RX2, and its first leg follows the slice's jack otherwise. | Unit |

## 9. Out of scope

- FM transmit: its own design, not built. It is needed before OZ1CT can use NereusSDR as they use
  Thetis. CW transmit has shipped.
- External PA and hot switching of the band outputs: still the separate unbuilt `OcExtras` feature.
- FlexRadio transverters. Flex radios hold their own transverter list, so the Flex design covers them.
  This table is for OpenHPSDR radios.
- Split Pins and per-pin PA state in Band Outputs (5.8).
- Editing the transverter table from the phone.
- CAT band up and down across transverters.
- Transverter buttons on the meter's band button item.

## 10. Build order for the plan

One plan, ordered by dependency:

1. Per-slice receive routing (5.4), with its regression invariant. Early review.
2. Bands VHF0 to VHF13, labels first, then every per-band store and PaProfile (5.2).
3. The transverter table, its persistence and the Setup editor (5.1, 5.10).
4. Sky and IF boundary, admission, band ownership on the slice (5.3), receive on a transverter
   (5.5), band menu and flag.
5. Transmit routing, drive, power, CW and the drive gate (5.6). Early review.
6. Transmit safety (5.7). Early review.
7. Band outputs (5.8) and HL2 (5.9).
8. Remote, phone, CAT and TCI (5.11).
9. Band stacks, band keys, saved layouts, recordings, diversity, amplifiers and band zoom
   (2.1, 3.1).
10. Lift the gate (5.12) once section 7's checks pass.
