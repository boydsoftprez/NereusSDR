# Transverter support: design summary

**Status:** Design agreed 2026-10-25. This is the decision record, not the spec. The spec
waits for JJ's "write the spec".
**Requested by:** OZ1CT (EME and microwave), on an ANAN-7000DLE.
**Mockup:** [`2026-10-25-transverter-mockups/transverters.html`](2026-10-25-transverter-mockups/transverters.html)
(interactive: Setup pages and the main window).
**Thetis baseline:** v2.10.3.15. Cites below are relative to `Project Files/Source/`.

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

## 2. What NereusSDR has today (origin/main `c8510c42a`)

- One `Band::XVTR` slot, which nothing ever switches a slice into. `AlexController::setXvtrActive`
  has no callers.
- A hidden one-row XVTR table (`src/gui/setup/hardware/XvtrTab.cpp`). Nothing reads it, and its
  save keys and restore keys differ (`:263-266` against `:298-303`).
- No frequency translation. Receive admission stops at 61.44 MHz (`SliceModel.h:782-787`).
- The transverter relay bit is always sent as 0 (P1 bank 16, `P1CodecStandard.cpp:358-390`; P2
  byte 1400 bit 0, `P2CodecOrionMkII.cpp:300-309`).
- The XVTR IN receive bit is wired on both protocols. The antenna choice is per band and shared by
  every slice on that band, which is the known defect in
  [`2026-07-30-per-slice-antenna-adc-routing.md`](2026-07-30-per-slice-antenna-adc-routing.md).
- Band outputs never select the XVTR row, because the band comes from the frequency. `OcMatrix::maskFor`
  ignores the transmit pin actions. The VHF tab is a placeholder.
- PA gain has one XVTR row with a 100 dB placeholder.
- Receiving works through USB data modes, but CW transmit and FM transmit are both refused today
  (`BandPlanGuard.cpp:880-940`).

## 3. Decisions made by JJ

| # | Question | Answer |
|---|---|---|
| 1 | How a slice gets onto a transverter | Each transverter is a band of its own with its own band button. A typed frequency picks the first transverter whose range holds it, but a slice already on a transverter that covers the frequency stays on it. The slice's transverter decides its input jack, band output pins, drive and power. The slice flag names the transverter. |
| 2 | Which input jacks a transverter can use | Every receive jack the radio has, named as on its back panel, plus "same as the IF band" as the default. RX2 puts the slice on the second hardware receiver; every other jack is on the first. |
| 3 | Two slices want different jacks on the first receiver | The transmit slice keeps the jack. With no transmit slice, A comes before B, B before C. A slice that loses stays on screen with an amber "Not receiving" line naming the jack it lost to. |
| - | FM and CW transmit | Their own designs, in a separate session. Both are must-haves before this ships to OZ1CT. |

## 4. Settled for JJ's veto

On 2026-10-25 JJ handed the remaining calls to the manager ("I believe in you and trust your
judgment"). This session settled each one below. Each is a recommendation JJ can still overturn.

### 4.1 Bands and capacity

- **Fourteen transverters,** stored as new bands VHF0 to VHF13. They are appended after `Band2m`
  (numbers 28 to 41), and no existing band is renumbered. That is Thetis's limit
  (`Console/enums.cs:295-308`). Thetis's form has 16 rows, but rows 15 and 16 fall into BLMF and
  B120M (`xvtr.cs:5902-5934`), so we stop at 14.
- Every per-band store (band outputs, PA gain, power and tune limits, FM offset, band stack)
  grows by these slots, so a transverter gets the same per-band memory as an HF band.
- `Band::XVTR` keeps its number, so persisted keys keep their meaning, but it is no longer shown.
  Its rows leave Antenna Control, Band Outputs and PA Gain by Band.

### 4.2 Frequency

- **Translation:** the IF the radio is told to tune is the sky frequency minus the LO plus the
  LO error (`xvtr.cs:5343`; the LO error is in kHz and divided by 1000). RIT, XIT and the CW
  pitch apply after translation, as in `Console/console.cs:31734-31867`.
- A slice may tune above 61.44 MHz only while it is on a transverter that covers the frequency.
- The editor refuses to save a transverter whose IF the radio can't tune, and names the range.
  2 m counts as tunable on radios that cover it, which the 1296 transverter needs.

### 4.3 Receive

- **Transverter gain** lowers the S-meter, the display scale and squelch by that many dB, for each
  slice on the transverter (`GetRXGain` returns the negative, `xvtr.cs:5605`; applied through
  `RXCalibrationOffset`, `console.cs:21067`).
- **"Same as the IF band"** uses the Antenna Control row of the band the IF falls in. That row's
  XVTR box applies only while the slice is on a transverter (`Console/HPSDR/Alex.cs:350-365`).
  So OZ1CT's Thetis setup, with XVTR ticked on 10 m, carries over unchanged.
- **Per-slice routing comes first in the plan.** Each slice holds its own receive jack. The stream
  allocator never puts two slices on one stream when they need different hardware receivers, or
  different jacks on the first receiver. This fixes the defect recorded on 2026-07-30. Thetis has
  no equivalent, because it ties the antenna to the band (`Alex.cs:310-413`), so this part is
  NereusSDR's own design.

### 4.4 Transmit (touches what makes the radio transmit)

- **"Transmit through"** has three choices, replacing Thetis's XVTR RF TX, Disable PA and RX Only
  columns:
  - *XVTR output, radio PA off*: sets the transverter relay bit (P1 frame 0x24 C2 bit 0,
    `ChannelMaster/networkproto1.c:663`; P2 byte 1400 bit 0, `ChannelMaster/network.c:1028`) and
    disables the PA (P1 frame 0x12 C3 bit 7, `networkproto1.c:586`; P2 byte 58,
    `network.c:904`). This matches `console.cs:31602-31616`. With the PA disabled, the main T/R
    relay never closes on transmit (`ChannelMaster/netInterface.c:378`). NereusSDR already has
    this gating for "Disable HF PA" (`P2CodecOrionMkII.cpp:231, 451-458`). On HL2, disabling the
    PA goes through the HL2 PA enable, as mi0bot does and `P1CodecHl2.cpp:228-242` already ports.
  - *Antenna output, radio PA on*: both bits off. This is for a transverter that takes high drive.
  - *Receive only*: MOX, TUNE, 2-Tone, VOX and PTT are disabled, with the reason shown, while the
    transmit slice is on it (`console.cs:15312-15334`).
- **XVTR RF TX is dropped.** Nothing in Thetis reads it: `GetXVTRRF` has no caller outside
  `xvtr.cs`. The hidden "Disable ANAN PA" checkbox is dropped too, since its handler is commented
  out (`xvtr.cs:5996`).
- **The transmit slice's transverter** decides transmit routing, drive, power and transmit pins.
  This matches Thetis, where the TX transverter follows the TX VFO (`console.cs:31585-31589`).
- **Drive:** each transverter has its own drive gain and nine drive-adjust steps (10% to 90%),
  the same model as an HF band (`Console/setup.cs:24020-24065`). The PA page's "Actual Power @
  100% slider" value, which NereusSDR already keeps per band as Max Power, comes along with the
  per-band slots (`setup.cs:23853-23860, 24248-24258`). Defaults come from the board's
  table: 63.1 dB on the 7000D, G2, Anvelina and Red Pitaya; 56.2 dB on the Hermes, Orion MkII,
  100, 200 and 8000D (`Console/clsHardwareSpecific.cs:680-758`).
- **Power:** each transverter remembers its RF Power slider position, which loads when the
  transmit slice moves onto it (`console.cs:12120-12124, 17542, 46790-46793`). A setting
  "TUNE uses each transverter's remembered power" carries Thetis's "Use XVTR PWR for Tune"
  (`xvtr.cs:5946-5949`).
- **The P2 drive gate** that zeroes drive on GEN, WWV and 2 m (`P2RadioConnection.cpp:4333-4345`)
  must look at the transmit band (the transverter), not the IF band. Otherwise the 1296
  transverter, whose IF is 2 m, could never transmit.

### 4.5 Transmit safety (NereusSDR differs from Thetis here)

- **Band edges:** a transverter may transmit only inside its own range. Thetis skips the
  band-plan check entirely on transverter bands (`console.cs:6780`, `6818`). Ours is stricter on
  purpose.
- **SWR protection:** skipped while transmitting through the XVTR output, because the radio's SWR
  bridge is not in that path. Thetis skips it for every transverter (`console.cs:26109`). Ours
  keeps it on for "Antenna output, radio PA on", where full power does go through the bridge.

### 4.6 Band outputs

- Each transverter has its own seven receive pins and seven transmit pins.
- One set of transmit pin actions covers all transverters, as Thetis does per group
  (`Console/HPSDR/Penny.cs:71-82`, where group 1 is the transverter bands; actions applied at
  `:330-352`).
- The output byte uses the slice's transverter, not the frequency.
- `OcMatrix::maskFor` starts applying the pin actions. This also fixes HF, where they are
  ignored today.
- Not copied from Thetis: VHF12 and VHF13 have no handlers in its setup (`setup.cs:14507-14888`),
  and its transverter split mask is hard-coded to `0x70` (`setup.cs:14519`). Ours works for all
  14 and uses the configured split.

### 4.7 Screens (see the mockup)

- **Setup › Transverters:** a list of transverters (on/off, name, range, jack, transmit mode),
  with an editor for the selected one: Frequencies, Receive, Transmit, Band output pins. The
  editor shows the IF range the radio will tune and the IF band.
- **Antenna Control:** the XVTR row goes. A new column names the transverters whose "same as the
  IF band" jack comes from each row.
- **Band Outputs:** a Transverters tab replaces the VHF placeholder, with its own transmit pin
  actions.
- **PA Gain by Band:** a Transverters section. Its values are the same ones the transverter
  editor shows.
- **Band menu:** a Transverters row of buttons named as set up. A transverter that is turned off
  shows disabled.
- **Slice flag:** an amber tag with the transverter's name (outlined when receive only). While on
  a transverter, the flag also shows the IF and the jack.
- **Remote and phone:** the Core owns the transverter table. The station link carries the list
  and each slice's transverter. The phone's band picker gets the Transverters row, and its flag
  gets the tag. CAT `ZZUA` returns the names. The TCI `calibration_ex` transverter field is
  filled.
- **Persistence:** the table is stored per radio under `hardware/<mac>/Transverters/`. The old
  `xvtr/` keys are dropped: nothing ever read them.
- The `Transverters` entry in `UnbuiltFeatureList` lifts when this ships.

## 5. Hardware checks the plan must include

These are bench observations, not guesses. They need a person at a radio.

1. **7000DLE, which jack feeds which ADC.** Today NereusSDR assumes EXT1 feeds the second ADC
   (`P2CodecOrionMkII.cpp:1296-1312`). On the 7000DLE, RX2 may be the only jack wired to the
   second ADC. OZ1CT can check this, or any 7000 owner.
2. **7000DLE, transmit through the XVTR output.** With the relay bit set and the PA disabled, RF
   comes out of the XVTR SMA, and none reaches ANT1 to ANT3.
3. **ANAN-G2 (JJ's bench),** the same two checks.
4. **1296's IF:** the 7000DLE receives and transmits at 144 MHz natively.

## 6. Acceptance and evidence

- **Software:** translation and LO error, the transverter selection rule, the allocator's
  jack-conflict rule, the band output mask with pin actions, the drive gate on the transmit band,
  and byte-lock tests for the relay and PA-disable bits on P1 and P2.
- **UI:** captures of the four Setup pages, the band menu and the slice flag, including receive
  only and a lost jack.
- **Hardware:** the four checks in section 5, plus OZ1CT's dual-polarization receive at one
  frequency.

## 7. Outside this design

- CW transmit and FM transmit: separate designs (session "Brainstorm FM and CW transmit"). Both
  are needed before OZ1CT can use NereusSDR as he uses Thetis.
- External PA and USB BCD band outputs: still the separate unbuilt `OcExtras` feature.

## 8. Next step

The design is ready for JJ's "write the spec". The spec then goes to `writing-plans`, as one plan
ordered by dependency: per-slice routing first, then bands and translation, transmit routing and
safety, band outputs and drive, the screens, then remote and phone.
