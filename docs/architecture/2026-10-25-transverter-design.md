# Transverter support: spec

**Status:** Spec, written 2026-10-25 at JJ's go-ahead. Waiting for JJ's review. Nothing is built
until he signs off.
**Requested by:** OZ1CT (EME and microwave), on an ANAN-7000DLE.
**Mockup:** [`2026-10-25-transverter-mockups/transverters.html`](2026-10-25-transverter-mockups/transverters.html)
(interactive, in the workspace look: Setup pages and the main window). The spec was settled on
this mockup. A screen or shape not in it goes back to JJ as a mockup before it enters the plan.
**Thetis baseline:** v2.10.3.15 (`3759d09`). Thetis cites are relative to
`Project Files/Source/`. mi0bot-Thetis cites (HL2) are at v2.10.3.13-beta2 and marked "mi0bot".
NereusSDR cites are at `c8510c42a`.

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

He listens to 144H and 144V together at one frequency (dual-polarization EME). 144H comes in
on the XVTR IN jack and 144V on the RX2 jack. He transmits from the low-level XVTR SMA output.
He asked for:

1. Thetis-style transverter setup.
2. A choice of input jack for each transverter, not just "default" or ANT 1-3.
3. Open-collector band outputs on the DB9 for the transverter bands.
4. Antenna control that covers the transverter bands.
5. Drive gain set per transverter.

In Thetis, his 144V row is never used. `XVTRForm.XVTRFreq` returns the first enabled row whose
range holds the frequency (`Console/xvtr.cs:5314-5325`), and 144H covers the same range. His
setup works because the two rows are identical and the RX2 jack is wired to the second receiver.

## 2. What NereusSDR has today

- One `Band::XVTR` slot (13), which nothing ever switches a slice into.
  `AlexController::setXvtrActive` has no callers. `Band::Count` is 28 and `Band2m` is 27
  (`src/models/Band.h:114-151`).
- `bandLabel()` returns `"GEN"` for any band it does not list (`src/models/Band.cpp:211-213`), and
  `bandKeyName()` calls it. A new band added without a label would write into GEN's keys.
- A hidden one-row XVTR table (`src/gui/setup/hardware/XvtrTab.cpp`). Nothing reads it, and its
  save keys and restore keys differ (`:263-266` against `:290-303`).
- No frequency translation. Receive admission stops at 61.44 MHz (`SliceModel.h:782-788`), with
  more hard-coded 61.44 MHz clamps in `VfoWidget.cpp:1079, 4201, 4224, 4488`,
  `FrequencyInstrument.cpp:749` and `NotchModel.h:245`.
- The transverter relay bit is always sent as 0: P1 bank 16 C2 bit 0 (`P1CodecStandard.cpp:383-389`,
  `P1CodecHl2.cpp:413-419`, legacy `P1RadioConnection::composeCcBankAlexRx` `:858`), P2 byte 1400
  bit 0 (`P2CodecOrionMkII.cpp:300-308`). `CodecContext` has no transverter field.
- The antenna is stored per band and shared by every slice on that band. Receive routing is one
  value per radio, built from the band alone (`RadioModel::applyAlexAntennaForBand`,
  `RadioModel.cpp:25821-25954`). The stream allocator places slices by frequency only. This is the
  known defect in [`2026-07-30-per-slice-antenna-adc-routing.md`](2026-07-30-per-slice-antenna-adc-routing.md).
- On P2 2-ADC boards, EXT1 and EXT2 put a DDC on the second ADC (`P2CodecOrionMkII.cpp:1279-1319`,
  a NereusSDR rule). Labels other than ANT1-3, EXT1, EXT2 and BYPS fall to ADC0
  (`RadioModel.cpp:35705-35718`). Nothing names the RX2 jack as an input.
- Band outputs come from the band of a frequency (`P2RadioConnection::ocBandFrequencyHz`,
  `:2107-2117`), so the XVTR row is never selected. `OcMatrix::maskFor` ignores the transmit pin
  actions. The VHF tab is a placeholder.
- `PaProfile` holds 14 bands (no 2 m, no transverters), with a fixed field count
  (`PaProfile.h:115`, `PaProfile.cpp:419`).
- The P2 drive gate zeroes drive on GEN, WWV and 2 m by the IF frequency
  (`P2RadioConnection.cpp:4338-4346`, `:4693-4701`). P1 has no such gate.
- CW transmit and FM transmit are both refused today (`BandPlanGuard.cpp:880-911`).

## 3. Decisions made by JJ

| # | Question | Answer |
|---|---|---|
| 1 | How a slice gets onto a transverter | Each transverter is a band of its own with its own band button. A typed frequency picks the first transverter whose range holds it, but a slice already on a transverter that covers the frequency stays on it. The slice's transverter decides its input jack, band output pins, drive and power. The slice flag names the transverter. |
| 2 | Which input jacks a transverter can use | Every receive jack the radio has, named as on its back panel, plus "same as the IF band" as the default. RX2 puts the slice on the second hardware receiver; every other jack is on the first. |
| 3 | Two slices want different jacks on the first receiver | The transmit slice keeps the jack. With no transmit slice, A comes before B, B before C. A slice that loses stays on screen with an amber "Not receiving" line naming the jack it lost to. |
| - | FM and CW transmit | Their own designs, in a separate session. Both are must-haves before this ships to OZ1CT. |

On 2026-10-25 JJ handed the remaining calls to the manager ("I believe in you and trust your
judgment"). Every call in section 5 not covered by the table above was settled by this session
and is open to JJ's veto. Calls that are NereusSDR's own design, with no Thetis behavior behind
them, say so.

## 4. Goals

- OZ1CT can set up his three transverters, receive 144H and 144V at once on two slices, and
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

**Selection rule** (decision 1): `int TransverterTable::selectFor(double skyHz, int currentSlot) const`
returns `currentSlot` if that slot is enabled and its range holds `skyHz`, otherwise the lowest
enabled slot whose range holds it (as `XVTRForm.XVTRFreq`, `xvtr.cs:5314-5325`), otherwise -1.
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
    `SwlFirst` today (`StepAttenuatorController.cpp:2541-2738`), which would drop transverters.
    That test becomes `!hasPerBandState(band)`;
  - `OcMatrix`, `TuneMemoryStore`, `SharedInputLowPass`, `N2adrPreset`;
  - the display grid per band, whose loops stop at `SwlFirst` (`PanadapterModel.cpp:158, 419, 464,
    480`);
  - slice band memory (`Slice<N>/Band<key>/...`, `SliceModel.cpp:3167-3190, 728-741`).
- **PaProfile** grows by 14 transverter rows, each with a gain and nine drive-adjust steps. A
  profile string in today's field count still loads, with the transverter rows at the board's
  defaults (5.6). `PaGainByBandPage::kPaBandCount` and the `RadioModel` loops bound by
  `PaProfile::kBandCount` follow.
- **Band::XVTR is retired from the UI.** It keeps its number so stored keys keep their meaning.
  Its rows leave Antenna Control, Band Outputs and PA Gain by Band, and its band button (button 13,
  already hidden) and antenna button 5 stay hidden. No data is migrated from it: its table was
  never readable.
- **Band seed.** On a transverter band's first visit, the slice goes to the middle of the
  transverter's range, as Thetis does when a VHF band has no stack entries
  (`console.cs:45708-45726`: `GetBegin + (GetEnd - GetBegin) / 2`). Thetis leaves the mode
  unset. NereusSDR uses USB, the same seed as 2 m (`BandDefaults.cpp:96-98`). After that, the
  band's own memory applies, as on HF.

### 5.3 Frequency: sky and IF

- **One boundary.** Models and the UI hold the sky frequency (what the operator tunes and reads).
  The stream allocator, `ReceiverManager`, the connections and the codecs hold the IF. `RadioModel`
  converts at the points where it pushes frequencies down (`setReceiverFrequency` callers at
  `RadioModel.cpp:14518, 21612, 21785, 24087`; `pushTxFrequencyFromTxSlice` `:24458` and the other
  `setTxFrequency` callers at `:30700, :31908`) and where the allocator's stream centers come back
  up for the panadapter axis.
- **One transverter per stream.** A stream's input key (5.4) includes the transverter slot, so all
  slices on one stream share one offset and the panadapter axis is the IF axis plus that offset.
- **Order of offsets.** RIT, XIT and the CW pitch apply to the IF after translation, as Thetis does
  (`console.cs:31734-31867`).
- **Admission.** A slice may tune above 61.44 MHz only while it is on a transverter whose range
  holds the frequency. All the 61.44 MHz clamps listed in section 2 use one helper,
  `SliceModel::maxReceiveFrequencyHz()`, which returns the transverter's end while on one and
  `kMaxReceiveFrequencyHz` otherwise.
- **Band from frequency.** `SliceModel` owns its band. While on a transverter, `band()` is that
  transverter's band, never `bandFromFrequency()`. The `RadioModel` sites that recompute a slice's
  band from its frequency (26 of them; the main ones are `transmitSliceBand` `:7894`,
  `bindSliceToStream` `:15012`, the antenna handlers `:25555, :25562`,
  `applyTxAntennaFromBoundSlice` `:25806`, `republishAlexAdcSlices`, `saveSliceState` `:28324`,
  the band-plan check `:23816, :23899`, `onSliceBandChanged` `:35687`) read `slice->band()`
  instead. The remote window does the same: today it re-derives the band from frequency
  (`StationClient.cpp:5415-5420`).
- **Which IF the radio can tune.** `bool TransverterTable::ifTunable(int slot, const BoardCapabilities&)`
  is true when the whole IF range lies inside the board's receive coverage: 0 to 61.44 MHz, plus
  144 to 148 MHz on boards that receive 2 m. The editor shows the IF range and its band, and
  refuses to enable a transverter whose IF fails this check (mockup: the green and amber line under
  Frequencies).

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
  (`RadioModel.cpp:25533-25595`) goes: picking ANT1 on slice A no longer changes slice B.
- **Editing a row in Antenna Control** changes that band's default and clears every slice's
  memory for that band, so the grid stays authoritative as in Thetis and a flag pick is a per-slice
  override until the grid changes. NereusSDR's own call.
- **TX antenna** stays per band in `AlexController`, unchanged.
- **While on a transverter**, the slice's jack is the transverter's input, and the flag's receive
  antenna button shows it, disabled, with the tooltip "Set by <name> in Setup". Disabled, not
  hidden.

**Arbitration** (decision 3). The Alex receive selection is one value per radio and feeds only the
first ADC; there is no per-DDC antenna bit on either protocol (`buildAlex0`,
`P2CodecOrionMkII.cpp:411`; P1 bank 0 C3 and C4, `P1RadioConnection.cpp:2798`). So:

- `int firstReceiverOwner(slices, txSlice)` is a pure function: among bound slices whose jack is on
  ADC 0, the transmit slice wins, otherwise the lowest slice index. -1 when none.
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
- A slice on ADC 0 that is not the owner and needs a different jack gets
  `SliceModel::receiveConflict()`, a `ReceiveConflict { bool blocked; RxJack wanted; RxJack held;
  int holderSliceIndex; bool holderIsTx; }`, with a `receiveConflictChanged` signal. The flag shows
  the amber line from the mockup: "Not receiving: the first receiver is listening on <held> for
  the transmit slice. This slice needs <wanted>." (or "for slice <letter>"). The slice is not
  removed and its audio is not changed: what it hears comes from the held jack, and the line says
  so. Muting it would be a new behavior for JJ to decide, so this spec does not.

**Allocator.** `SliceStreamAllocator::Stream` gains `int inputKey`. `placeSlice`, `joinStream`,
`retuneSlice` and `rejoinStream` take the slice's key and only co-host slices with equal keys;
otherwise they claim a free DDC, or return Rejected with a reason through the existing path. The
key is built from (ADC, jack on ADC 0, transverter slot). It is constant on boards with no Alex, so
placement there is exactly today's. `rejoinCandidateStreams` (`RadioModel.cpp:14800-14877`)
compares keys instead of antenna labels. A jack change re-places the slice through
`bindSliceToStream`, not only `requestDdcAssignment()`.

**ADC selection on the wire.** `buildStreamConfigsForCodec` (`RadioModel.cpp:35705-35718`) stops
reading the first slice's label and passes each stream's ADC from the jack table.
- P2: the per-DDC ADC bits in `adcCtrl1/adcCtrl2` (`P2CodecOrionMkII.cpp:1279-1319`) come from the
  stream's ADC. `P2CodecHermes` keeps ADC 0.
- P1: the bank 4 word starts from today's default (`P1RadioConnection.cpp:4087-4096`), and the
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

### 5.6 Transmit routing (early review)

**`enum class TransmitThrough { XvtrOutput, AntennaOutput, ReceiveOnly }`** replaces Thetis's
Disable PA, XVTR RF and RX Only columns:

- **XvtrOutput** ("XVTR output, radio PA off"): sets the transverter relay bit and disables the PA,
  as `console.cs:31602-31616` does with `GetDisablePA` driving both `SetXVTREnable` and `DisablePA`.
  - Relay: P1 frame `C0 |= 0x24`, `C2 = (xvtr_enable & 1) | ...` (`ChannelMaster/networkproto1.c:657-663`);
    P2 byte 1400 bit 0 (`ChannelMaster/network.c:1028`).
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
`RadioModel.cpp:32277-32303`). `CodecContext` gains `bool xvtrEnable` and `bool txOnTransverter`.
Every codec writes `xvtrEnable` where it writes 0 today (section 2). The PA bit becomes
`disableHfPa || transverterTx.paOff`, so the existing "Disable HF PA" setting still wins.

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
  transverter's range.
- **Mode.** The mode allow-list is unchanged. CW and FM transmit stay refused until their own
  designs land (section 9).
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
  initial value (`Penny.cs:59`). Keys gain the group: `.../oc/actions/<group>/pin<n>/action`, with
  today's key read once as the Hf group's.
- **maskFor applies the actions.** `quint8 OcMatrix::maskFor(Band band, bool tx, bool tune,
  bool twoTone) const` ports `adjustForTXAction` exactly:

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

  This also fixes HF, where the actions are ignored today.
- **Which band drives the pins.** Thetis: transmitting, the TX VFO's band; receiving, RX1's band
  (`Penny.cs:174-177`). NereusSDR: transmitting, the transmit slice's band; receiving, the band of
  the slice that owns the first receiver (5.4). On a transverter that band is the transverter's.
  `RadioModel` computes both masks and pushes them through
  `RadioConnection::setBandOutputs(BandOutputs)`, `struct BandOutputs { quint8 rx{0}; quint8 tx{0}; }`,
  where `tx` already has the actions applied for the current TUNE and 2-Tone state. It pushes on
  any change to those inputs and before the MOX flip. The connections pick `rx` or `tx` by their
  MOX state and stop reading the band from a frequency (`ocBandFrequencyHz` goes).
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
  already ports it (`P1CodecHl2.cpp:228-242`). `TransverterTx::paOff` feeds it.
- **The relay bit** is still sent in bank 16 C2 bit 0 (mi0bot `networkproto1.c:1157`), harmless on
  HL2.
- **Labels.** HL2 has no XVTR jack. Its "Transmit through" first choice reads "RF output, radio PA
  off", since the low-level signal leaves the normal RF connector.
- **Inputs.** ANT, plus "Alt RX" (`RxJack::Hl2AltRx`) when the N2ADR I/O board is present
  (mi0bot `xvtr.cs:678-683, 6052-6098`). Selecting it sets the I/O board aerial mode 2
  (mi0bot `console.cs:32712-32717, 25624-25636`; written to `REG_RF_INPUTS`, `:25848-25851`), and
  on a transverter with it, `rx_only_ant` is 1 (mi0bot `Alex.cs:359-372`). NereusSDR feeds
  `hl2IoBoardAerials` from the first receiver's owner (5.4).
- **Band outputs** use the same rule as other boards. mi0bot's HL2-only "higher band wins" receive
  rule (`Penny.cs:174-198`) belongs with Split Pins and is out of scope.
- **Ext-ctrl band index.** `OcMatrix::extCtrlBandIndex` maps VHF0 to VHF13 to 13 to 26, as mi0bot
  does.

### 5.10 Screens (all in the mockup)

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
- **Catalog.** `StationCatalog` offers Transverters, and its band list gains the enabled
  transverters by name.
- **Phone.** The band picker (`ios/NereusApp/Main/PanSheet.swift`) gets the Transverters row; the
  flag (`ios/NereusApp/Band/VfoFlagView.swift`) gets the tag and the "Not receiving" line. Editing
  the table from the phone is out of scope.
- **CAT.** `ZZUA` returns the 14 names, each padded to 5, blanks for unused or disabled slots
  (`console.cs:9655-9666`). `ZZBS` and `ZZBT` accept `V00` to `V13` (`CAT/CATCommands.cs:1603-1623`,
  `String2Band` `:10227`). `ZZBG` reports group 1 while on a transverter (`CAT/CATCommands.cs:1499`,
  `CATBandGroup` `console.cs:7352-7368`). `ZZSM`
  includes the gain offset. Band up and down (`ZZBU`, `ZZBD`) are unchanged.
- **TCI.** `calibration_ex` fills its transverter field from `RadioModel::calibrationXvtr`, which
  returns the receiver's gain offset instead of 0 (`TciProtocol.cpp:1081-1082`). Thetis sends it
  under the wrong receiver index (`TCIServer.cs:5106-5110` against `console.cs:11795, 11808`);
  NereusSDR sends it under the right one.

### 5.12 Shipping gate

The `Transverters` entry in `UnbuiltFeatureList` (`src/core/UnbuiltFeatureList.h:57`) lifts when the
feature ships. Until then every surface stays gated as today: the Radio menu entry, the band
menu row, the Setup tab and the OC subtab. Band button 13 and antenna button 5 on the meter items
belong to the retired `Band::XVTR` and stay hidden after the gate lifts (5.2). Transverter buttons
on the meter's band button item are not in the mockup and are out of scope.

## 6. Error handling

| Situation | What happens |
|---|---|
| A transverter's IF is outside what the board tunes | The editor shows the amber IF line and refuses to enable it. A stored table that fails on a different board loads disabled with the same line. |
| Ranges of two enabled transverters overlap | Allowed (OZ1CT needs it). Typing picks by decision 1. The editor notes "Overlaps <name>; typed frequencies pick <first> unless a slice is already on <name>". |
| A slice's remembered jack is not on this board | It uses the band default, silently. |
| A slice needs a free DDC for its jack and none is free | Placement is Rejected through the allocator's existing path, with its reason shown. |
| Transmit slice on a receive-only transverter | MOX, TUNE, 2-Tone, VOX and PTT refused with the reason. |
| Transmit outside the transverter's range | Refused: "Outside <name>'s range". |
| A transverter is disabled or removed while a slice is on it | The slice leaves the transverter: it moves to the IF frequency on the IF band, with the band's antenna. NereusSDR's own call: the slice stays audible rather than jumping elsewhere. |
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
| AC19 | Section 7 checks 1 to 4 and OZ1CT's dual-polarization receive. | Hardware, pending |

## 9. Out of scope

- CW transmit and FM transmit: separate designs (session "Brainstorm FM and CW transmit"). Both are
  needed before OZ1CT can use NereusSDR as he uses Thetis.
- External PA and USB BCD band outputs: still the separate unbuilt `OcExtras` feature.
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
5. Transmit routing, drive, power and the drive gate (5.6). Early review.
6. Transmit safety (5.7). Early review.
7. Band outputs (5.8) and HL2 (5.9).
8. Remote, phone, CAT and TCI (5.11).
9. Lift the gate (5.12) once section 7's checks pass.
