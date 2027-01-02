# NORA V2, PACE V1 and MONDRIAN digital voice, Roundtable and the HamDV map: design

**Date:** 2026-12-30, revised 2026-12-31
**Author:** J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
**Status:** Approved by JJ on 2026-12-31, with every call in section 12, the RADE microphone path included. The build plan is [2026-12-31-digital-voice-modes-plan.md](2026-12-31-digital-voice-modes-plan.md). No app code exists yet.
**Base:** `fe570d10e`. Every `file:line` below is on that tree.
**Applies to:** the desktop app, the Core (inside the desktop app and `nereusd`), the iPhone and iPad app, and the Roundtable server and website.
**Mockup:** [2026-12-30-digital-voice-modes/mockup.html](2026-12-30-digital-voice-modes/mockup.html). Open it in a browser. The buttons on top choose who is talking. Section 11 lists where the app differs from it.

---

## 1. Goal

Add three digital voice modes by Pieter Ibelings (N4IP), for receive and transmit, on the desktop, the Core and the phone:

- **NORA V2**: 0.8 kHz wide, made for weak signals and narrow spaces.
- **PACE V1**: 0.6 kHz wide, made for the weakest signals. It has the longest delay.
- **MONDRIAN**: 2.3 kHz wide, made for better sound on good signals.

With the RADE V2 that NereusSDR already has, an operator can then talk to a station using any mode in N4IP's HamDV program (4.2).

Then show each station's exact digital voice mode in Roundtable (RADE V1, RADE V2, NORA V2, PACE V1 or MONDRIAN), and let an operator put their station on the HamDV live map.

## 2. Non-goals

- No change to how RADE decodes, encodes or reports. What reaches its encoder and its transmitter changes as section 6.4 says.
- No NORA V1, which HamDV does not have. No Escher, which is for VHF FM and is not in HamDV yet.
- Not N4IP's own receiver for RADE V2. It hears the same signal as ours, so it is not needed to talk to those stations.
- No list or spots of HamDV stations inside NereusSDR. A button opens the map in the browser.
- No automatic search for the new modes. RADE Auto still searches for RADE only.
- No use of a graphics or neural processor. Section 5.4 shows that the processor is enough.

## 3. Decisions

### 3.1 What JJ asked for and approved

| # | Decision | Basis, 2026-12-30 unless dated |
| --- | --- | --- |
| DV1 | **NORA is a mode**, chosen like any other. | "lets get this added to nereus as a mode" |
| DV2 | **RADE and NORA show in Roundtable**, and the station can go on the HamDV map. | "adding rade and nora also to roundtable, then yes ideally we would feed thiier map too" |
| DV3 | **MONDRIAN is added with it.** | Approved in the mockup |
| DV4 | **The screens are those of the mockup:** the mode lists, the flag, the Digital Voice panel, the Roundtable card and line, the switch button, the Spot Hub tab and the phone's pages. | "Looks right" |
| DV5 | **NORA V2 and MONDRIAN were timed on a Raspberry Pi before any app code.** PACE V1 has only been timed on a PC (5.4). | "I time both modes on a Raspberry Pi next. No app code yet" |
| DV11 | **PACE V1 is added,** so that NereusSDR works with every mode in HamDV. | 2026-12-31: "Ideally we would habe interop with each mode in his hamdv" |
| DV12 | **The full MONDRIAN model ships,** and is used wherever the computer can run it (4.1). | 2026-12-31, on shipping only the small one: "I think that's the wrong call" |
| DV13 | **EQ and leveler act on the microphone, never on the transmitted signal** (6.4). | 2026-12-31: "still enabled for the microphone input, but did not affect the transmitted waveform audio" |
| DV14 | **PACE V1 ends an over as HamDV does:** the radio unkeys as soon as the ending has been sent, two seconds after release at most. The other modes keep one second (6.4). | 2026-12-31: "do it like HamDV, two seconds max for PACE" |
| DV15 | **The HamDV map follows the slice last used,** on whichever device (9.2). Before, a phone's slice stayed hidden while the PC had one. | Decided by JJ, 2027-01-01 |

### 3.2 What the mockup settles

| # | Decision | Reason | Rejected |
| --- | --- | --- | --- |
| DV6 | Three new modes, upper sideband only. | N4IP's documents say upper sideband on every band. | Lower sideband versions, which no other program would hear |
| DV7 | The RADE panel becomes **Digital Voice** and serves all of these modes. | One place for sync, signal, offset and last station. | A panel for each mode |
| DV8 | Roundtable keeps **one group per frequency and sideband** for digital voice, with the exact mode beside each callsign. | People on one frequency are together even when their modes differ, and can see what to switch to. | A separate group for each mode |
| DV9 | When the talker's mode differs from the slice's, one button says **Switch slice A to NORA V2**. | One step from seeing someone to hearing them. | Changing the mode without being asked |
| DV10 | HamDV reporting is **off until the operator presses Start**, and has its own switch. | The map's rules say that turning on FreeDV Reporter is not consent for this map. | One switch for both |

## 4. The three modes

| | NORA V2 | PACE V1 | MONDRIAN |
| --- | --- | --- | --- |
| Mode number (`DSPMode`) | 16 | 17 | 18 |
| Name in the mode lists | `NORA V2 (USB)` | `PACE V1 (USB)` | `MONDRIAN (USB)` |
| Short name (flag, status bar, phone, settings) | `NORA2` | `PACE` | `MONDRIAN` |
| Name in the panel, Roundtable and messages | NORA V2 | PACE V1 | MONDRIAN |
| The signal, in audio | 1100 to 1900 Hz | 1200 to 1800 Hz | 350 to 2650 Hz |
| Filter, one choice | 1.2K: 900 to 2100 Hz | 1K: 1000 to 2000 Hz | 2.7K: 150 to 2850 Hz |
| Finds a station off tune by up to | 150 Hz | 50 Hz | about 200 Hz |
| Delay, mouth to ear (author) | 510 ms | 840 ms | 330 ms |
| Sends the callsign | in pauses of the voice and at the end | at both ends of an over, and in pauses | all through the over |
| End of an over | 4904 samples, 613 ms | 9600 to 11520 samples measured, 1.2 to 1.44 s; 14400 (1.8 s) at most | 1610 samples, 201 ms |
| Name on the HamDV map | `NORAV2` | `PACEV1` | `MONDRIAN1` |
| Source | [nora-vocoder](https://github.com/ibelinp/nora-vocoder) `7b4b3d1b`, folder `v2` | [pace-vocoder](https://github.com/ibelinp/pace-vocoder) `1564ab75` (1.0.4) | [mondrian-vocoder](https://github.com/ibelinp/mondrian-vocoder) `c3c62eeb` |
| Model files | `nora2.bin`, 6.9 MB | `pace.bin`, 6.9 MB | `mondrian.bin`, 15.5 MB, and `mondrian_lite.bin`, 3.2 MB |

Mode numbers are only ever added at the end (`src/core/WdspTypes.h:185-215`), because they are saved and sent between devices. Each mode hears only its own signal: none hears another, NORA V1 or RADE.

PACE's 1K filter was checked with the author's receiver on this PC, on simulated steady signals at 5, -4 and -8 dB. It reported the same signal quality through 1000 to 2000 Hz as through 300 to 2700 Hz. The author's advice since 1.0.3 is to keep at least 1100 to 1900 Hz on receive, which it does with 100 Hz to spare on each side.

PACE V1 was first published on 2026-12-30. The author's program and its repository can still change quickly, so the pinned version is checked again just before the release.

### 4.1 Which MONDRIAN model

MONDRIAN comes in a full and a small ("Lite") model. Both send the same signal, and any station hears any other. **NereusSDR ships both, and uses the full one wherever the computer can run it.** HamDV ships the full one.

- The receiver decides most of the sound, and sound is the reason to choose MONDRIAN. From 0 dB up, the full receiver scores about 0.1 higher in almost every row of the author's tables (2.99 against 2.90 at 10 dB, on a speech quality scale that runs to about 4.5). On weaker signals they are about the same.
- The full receiver took 34% of one core on a fast Windows PC (Core Ultra 9 275HX) and 43% on a Pi 5. The small one took 5% and 8%.
- **How the Core chooses:** the first time MONDRIAN is chosen on a computer, the Core times the full receiver on a short built-in recording, in the background. If it needs half a core or less, the full model is used for receive and transmit, and otherwise the small one. The answer is kept until the app is updated. By these numbers, a PC and a Pi 5 get the full one.
- When the small one is in use, Receive in the Digital Voice panel says "MONDRIAN Lite", with the tip "This Core is using the small MONDRIAN model. Either its computer is not fast enough for the full one, or the full model's file is missing."

### 4.2 Working with HamDV

| HamDV's mode | In NereusSDR |
| --- | --- |
| NORA V2, PACE V1, MONDRIAN | New here, from the author's own code |
| RADE V2 | Already there. HamDV builds the newest `rade_c`. All the trained numbers in it are the same as in our `aae32b9`; since then the filter code got faster and the files got license notes and a different memory layout (compared 2026-12-31 with `9728c286`). |
| RADE V2 N4IP | The same signal as RADE V2, with another receiver |

HamDV has no RADE V1. Check H5 proves each row on the air.

## 5. What exists today, and what was measured

### 5.1 RADE

- A RADE slice still runs the normal SSB receiver. Its audio feeds a decoder with a thread of its own (`RadeChannel`, made by `WdspEngine::createRadeChannel`, `src/core/WdspEngine.cpp:1163`), and the decoded voice goes to the speakers.
- On transmit, the microphone feeds the encoder. The encoded signal then takes the microphone's place in the normal SSB transmitter (`TxWorkerThread.cpp:1030-1060`).
- After the operator lets go of PTT, the radio stays keyed for at most one second while the end of the over goes out. JJ set that limit on 2026-09-23 (`MoxController.h:474`).
- **The microphone settings act in the wrong place.** Mic gain and leveler are applied to the voice before the encoder (`TxWorkerThread.cpp:880-945`), and then a second time by the transmitter to the encoded signal, because nothing holds the transmitter's own stages off. The EQ never reaches the voice: when it is on, it reshapes the encoded signal instead. This is from reading the code, here and in the [October audit](2026-10-11-rade-audio-audit.md); its effect on the air has not been measured. The RADE microphone profile avoids part of it by turning EQ off, but it keeps the leveler on (`MicProfileManager.cpp:770-805`). RADE's [first design](phase3j2-3r-spots-and-rade-design.md) put EQ and leveler before the encoder.
- The encoder runs on the app's main thread (`RadioModel.cpp:10972-10989`).

### 5.2 Roundtable

- RADE slices are already listed, all as "FreeDV". A slice is sent as `FDVU` or `FDVL`, which says the sideband but not the version (`docs/architecture/2026-10-23-roundtable-v1.md`, 6.1).
- The server ignores keys it does not know (same document, 5.1).

### 5.3 FreeDV Reporter

The Core owns the connection (`SpotSourceHost`, `FreeDVReporterClient`). When several slices are in RADE, the first one made is the one reported. The HamDV map uses the same message format at another address.

### 5.4 Computing time

Measured on 2026-12-30 on a Pi 5 with 8 GB, at the lowest priority, beside a Core that was running a radio. The author's self-tests passed there. "Share" is the time taken for each second of speech on one of its four cores.

| | Share, receive | Share, transmit | Slowest 120 ms piece, receive | Time to open |
| --- | --- | --- | --- | --- |
| NORA V2 | 12% | 15% | 25 ms with a signal, 52 ms on noise | 0.8 s |
| MONDRIAN, small | 8% | 2% | 13 ms | under 0.05 s |
| MONDRIAN, full | 43% | 15% | 57 ms | under 0.05 s |

PACE V1 came out after that. On the Windows PC of section 4.1 on 2026-12-31, it took 11% to receive, 10% to transmit and 18% on noise, with a slowest piece of 28 ms. NORA V2 in the same run took 9%, 10% and 5%, with 29 ms. So PACE should cost a Pi about what NORA does with a signal, and more while it waits for one. That is an estimate until H1.

Not measured: PACE on any Pi, a Pi 4, a Rock 5C, memory use, several slices at once, and anything on the air.

## 6. Inside the Core

### 6.1 The vocoder code

- The three libraries go into `third_party/nora/`, `third_party/pace/` and `third_party/mondrian/`: only the files the library needs, each folder with the author's `LICENSE` and a `PROVENANCE.md` naming the commit, the files and any change of ours.
- They build with full optimization and fast math in every build type, debug included (`/O2 /fp:fast` with MSVC, `-O3 -ffast-math` elsewhere), as their author asks. These flags apply to those libraries and to nothing else in the app.
- The model files are kept in the repository beside the code and installed with the app, the Core package and every installer. A test compares their SHA-256 with the author's:
  - `nora2.bin`: `f0582a627f22b99bd21629b6e9443be68f3c33dcb920acb25cd5d50af082ffe6`
  - `pace.bin`: `e0d55215878d84804e43a9c984a0eeec13f6f1acd302c83b6b6980dfecbfdbae`
  - `mondrian.bin`: `0ed4159a40a8af90926457c9a92584faaeaee7702bd1ce63cf22bf018a75a9aa`
  - `mondrian_lite.bin`: `95e4e54751f27fcf18aa503e65290fa2214d3f05c44efb21058c925de6a4fefc`
- **One change to MONDRIAN's code.** Its receivers share one work table, so the author allows only one receiver at a time in a program (`c/rx.inc:196`, `static int8_t back`). NereusSDR can have several slices in MONDRIAN, so our copy gives each call its own table (about 10 kB). `PROVENANCE.md` records it, and the change is offered to the author once JJ has approved the message. NORA V2 and PACE V1 already allow several at once.

### 6.2 One channel for each slice

A new `NeuralVoiceChannel` stands beside `RadeChannel` and offers the same signals: decoded speech, sync, signal strength, offset, callsign, encoded transmit audio, and "the end has been sent". The shared part moves to a small common base, so `WdspEngine`, `RadioModel` and `SliceModel` handle either one the same way. How RADE decodes and encodes does not change.

- **Receive:** one receiver per slice, each on its own decoder thread, never on the audio thread. The SSB receiver's audio goes in at 8 kHz and voice comes out at 16 kHz.
- **Transmit:** one encoder per Core, for the transmit slice, on a thread of its own. NORA's encoder can take 20 ms for each piece on a Pi 5, too long for the main thread. PACE's last piece took 37 ms on a fast PC.
- **Opening:** a mode is opened in the background, one at a time. The slice shows its new mode at once, and decoding starts when the model is ready.
- **Starting over:** the receiver starts fresh after a frequency change and after the station's own transmission.

### 6.3 Receive

- Noise reduction, the spectral noise blanker (SNB) and the automatic notch are held off on the slice in these modes, as they are in RADE. The operator's settings come back on leaving the mode. NB and NB2 work on the whole receiver, which other slices may share, so they stay as the operator set them, also as in RADE (`RxChannel.cpp:692-743`).
- When a receiver finds a signal, it can hand over up to a few seconds of speech it had stored. Playing it all would leave the rest of the over that late. If more than 500 ms arrives at once, only the last 300 ms is played. HamDV's own app uses these numbers.
- **The callsign belongs to the station being heard.** MONDRIAN's receiver keeps the last callsign it read, so the Core clears the receiver after one second without a signal. The next station is then never shown under the last one's name. NORA V2 and PACE V1 clear their own.
- NORA V2, and PACE V1 on weak signals, may give the callsign only as an over ends, so the Core reads it after every piece of audio.

### 6.4 Transmit

- **The microphone settings act on the voice, once, before the encoder:** mic gain, then the EQ, then the leveler, as set in the chosen microphone profile, then the 80 Hz high-pass. The EQ is WDSP's own (`third_party/wdsp/src/eq.h`), run on the voice with the profile's curve. The leveler is the one RADE already uses there.
- **Nothing reshapes the encoded signal.** During an over in a digital voice mode, the transmitter's own mic gain, EQ, leveler, compressor, phase rotator, CFC and noise gate are held off, whatever profile is chosen. The ALC stays on as a limiter with no added gain. No saved setting changes, and everything is back when the over ends. The signal is set to peak just below the point where the ALC acts.
- Compressor, CFC and phase rotator are not moved to the voice. They exist to raise the average power of a voice signal, and here the encoder sets that power.
- **This holds for RADE too.** It corrects 5.1, so RADE gets the same path and one set of rules covers every digital voice mode. The factory RADE profile leaves EQ off, so what reaches the RADE encoder changes only for operators who turned EQ on. What reaches the transmitter changes for everyone, because mic gain and leveler no longer act twice, so the signal level is set again and H4 checks it.
- Each over in the three new modes sends the station's callsign and grid, the ones in Spot Hub's Settings, whether or not HamDV reporting is on. With no callsign saved, none is sent.
- NORA V2 and MONDRIAN can carry callsigns of up to two characters, a digit and up to three letters. PACE V1 also carries longer ones, up to eight characters (`KG4VCF/P`). For any other, voice is sent without a callsign, and the panel says "NORA V2 cannot send your callsign." (or the mode's name).
- On release, the last voice and the end marker go out before the radio unkeys. NORA V2's 613 ms, plus at most one 120 ms piece still being encoded, fits in today's one second limit, and so does MONDRIAN's.
- **PACE V1 does not fit in one second, so it alone gets two (DV14).** Its last words, callsign and closing signal took 1.2 to 1.44 seconds in every one of 75 overs of different lengths. Without a callsign it was still up to 0.96 seconds before the 120 ms piece and the app's own delay of about 70 ms. Cut off at one second, it would lose the callsign and the end marker. The radio unkeys as soon as the end has been sent, so a normal PACE over ends about a second and a half after release. HamDV has no limit for each mode. It keeps transmitting until everything has been sent, and gives up only when something is stuck: after about two seconds if the end is not ready, and then after the time the waiting audio needs plus half a second, or one second if that is longer (HamDV `src/ongui.cpp:1631-1681`, `1ccbde3e`). The other modes keep one second. Hardware test H3 checks all of them.
- If PTT is pressed before the encoder has opened, the key is refused with "NORA V2 is still starting." On a Pi 5 that is the first 0.8 seconds after choosing the mode.
- If no microphone audio arrives while keyed, the Core holds and then stops as it does in RADE. Band edges and transmit rules are those of the RADE modes.

### 6.5 When a mode cannot start

If a model file is missing or damaged, the slice stays in the mode, decodes nothing and shows the reason where RADE shows its own: "NORA V2 could not start. Its model file is missing or damaged." PTT is refused with the same words.

## 7. What the operator sees

### 7.1 Desktop

- **Mode lists.** `NORA V2 (USB)`, `PACE V1 (USB)` and `MONDRIAN (USB)` follow `RADE V2 (USB)` in the Mode menu, the flag's list and the RX panel's list. Their tips:
  - NORA V2: "Experimental narrow digital voice by N4IP. Made for weak signals. USB on all bands."
  - PACE V1: "Experimental digital voice by N4IP for the weakest signals. Your voice arrives a little later. USB on all bands."
  - MONDRIAN: "Experimental wide digital voice by N4IP. Sounds best on good signals. USB on all bands."
- The new slice defaults and hot keys offer all three modes too. "RADE sideband" is disabled in the Mode menu while the slice is in one of them.
- **Flag.** The tab shows the short name in the digital voice color. The row under the meter shows the callsign once it is known (the mode's name before that), then sync, signal in dB and offset in Hz.
- **Digital Voice panel.** The RADE panel under its new name, shown and hidden as before. Its saved place and visibility carry over.
  - Receive and Sideband show the mode and `USB`, disabled, with the tip "NORA V2 has one version and always uses USB." (or the mode's name). For the small MONDRIAN model, see 4.1.
  - Transmit gains `NORA V2 USB`, `PACE V1 USB` and `MONDRIAN USB`. Last RX shows the callsign and grid.
  - Analog and Reset vocoder work as they do for RADE. Analog switches to USB on the same frequency.
  - In any other mode the panel says "Choose a RADE, NORA V2, PACE V1 or MONDRIAN mode to use this panel."
- **Waveform meters.** The two container meters that draw RADE's audio also work in these modes.

### 7.2 Phone

- The Modes page adds `NORA2*`, `PACE*` and `MONDRIAN*`, with the note "* RADE2, NORA2, PACE and MONDRIAN are experimental." and the one filter choice.
- The flag shows the same row as the desktop's. Tapping the mode on the flag opens its Mode panel, which has the same buttons, note and filter choice as the Modes page.

### 7.3 A Core or app that is older

| Case | What happens |
| --- | --- |
| New app, older Core | The three modes are listed and disabled, with "Update the Core to use NORA V2." (or the mode's name). |
| Older phone app, new Core | The phone builds its mode buttons from the Core's list, so all three appear and work. It has no signal row for them. |
| Older desktop app, new Core | It refuses a mode number it does not know and keeps showing the slice's previous mode (`MirrorSchema.cpp:495-535`). Sound still works. The release notes say to update it. |

### 7.4 Logbook, other programs and accessories

- A contact made in these modes is logged as `DIGITALVOICE`, with no submode. ADIF has no name for any of them. An empty comment is filled with "NORA V2", "PACE V1" or "MONDRIAN 1", and can be edited before saving.
- CAT and TCI treat the modes as they treat RADE today.
- The Hermes Lite 2 I/O board is told `DIGU`, as for RADE on upper sideband.

## 8. Roundtable

### 8.1 The message

Each slice in a station's `presence` may carry one more key, `voice`: 1 to 12 capital letters and digits.

```
{"id":0,"hz":14225000,"mode":"FDVU","voice":"NORAV2","filterHz":1200,"keyed":false}
```

- NereusSDR sends `RADEV1`, `RADEV2`, `NORAV2`, `PACEV1` or `MONDRIAN1`. The three new modes are sent as `FDVU`, so they join the same group as RADE on that frequency.
- The server copies `voice` to the station's row in `room` and `delta`, and leaves the key out when it was not sent. A `voice` in any other form counts as not sent and is never an error, so a mistake in it cannot remove a station.
- A screen shows **FreeDV** when there is no `voice` and for a name it does not know. The server therefore needs no change when a mode is added.
- An older server ignores the key and older apps ignore it in a row, so everything still works with only the exact name missing.
- Under RADE Auto a station sends the mode it would transmit.
- The Core passes `voice` on to its own apps with the rest of the Roundtable state, so the phone and a remote desktop show the same names.

The protocol stays at version 1, and its document gains the key.

### 8.2 On screen

- **Desktop card:** the talker's mode is beside the callsign. "On frequency" lists the others by mode, in the order NORA V2, PACE V1, MONDRIAN, RADE V2, RADE V1, FreeDV. A mode with nobody in it is left out.
- **Desktop line and flag row:** the talker's mode follows the callsign.
- **Phone:** each row shows its mode, and the page's title for these groups is "Digital voice".
- **Website:** the same names beside each callsign, and "Digital voice" for the group.

### 8.3 The switch button

**Switch slice A to NORA V2** (with the slice's letter and the talker's mode) takes the place of "Tune slice A here" on the card, and sits in a bar at the bottom of the phone's page.

- It shows when someone else is talking, their exact mode is known, and the slice would not hear them. A slice in RADE Auto already hears both RADE versions, so it is not asked to switch between them.
- Pressing it sets the mode. If the slice is not on that frequency it also tunes there. It never transmits.
- While this station transmits, or the slice is locked, it is disabled and its tip says why.
- If the Core does not have that mode, it is disabled with the words in 7.3.

## 9. The HamDV map

### 9.1 Rules this follows

From N4IP's [reporting document](https://github.com/ibelinp/nora-vocoder/blob/main/docs/reporting.md):

- Off until the operator turns it on, with a notice that the map is public.
- NORA V2, PACE V1 and MONDRIAN only go to the HamDV map. RADE only goes to FreeDV Reporter. Neither ever goes to the other.
- Report only while the radio is connected and a slice is in one of the three modes.
- Send only callsigns the receiver decoded.
- **Never test against the live map.** Every test uses a stand-in server on the same computer.

### 9.2 Connection

A `HamDvReporterClient` in the Core shares its connection code with the FreeDV Reporter client: `wss://hamdv.rfcake.com/socket.io/?EIO=4&transport=websocket`, role `report_wo`, protocol version 2, with the callsign and grid from Spot Hub's Settings and `NereusSDR` with its version.

- It connects when reporting is on, a radio is connected and a slice is in NORA V2, PACE V1 or MONDRIAN. It disconnects when one of these ends, which takes the station off the map.
- With several such slices, one is reported (DV15): the one on the air; otherwise the one last tuned, changed in mode or keyed, from any device. Entering one of the modes counts as use, and a keyed slice stays the one reported after the key ends until another is used. When the reported slice closes or leaves the modes, the one used before it takes over. Keying a slice in another mode changes nothing. Until one is used after the Core starts, it is the first one made; slices coming back from the settings do not count as used.
- It retries a lost connection with the FreeDV client's growing delays, and keeps to at most 5 messages a second.

| Report | When |
| --- | --- |
| Frequency and `USB` | after signing on, and when the dial comes to rest |
| Mode, transmitting or not | after signing on, on key and unkey, and on a change between the three modes |
| Station heard: callsign (empty until read), mode, signal in dB | once a second while a signal is held; never while transmitting or for 2 seconds after |
| Status message, up to 100 characters | after signing on, and when it changes |

Stations heard in these modes are not sent to PSK Reporter.

### 9.3 Spot Hub

A **HamDV** tab follows FreeDV on the desktop, and a HamDV page follows FreeDV on the phone. Both control the Core's connection, so any device shows and changes the same state.

- The identity, with where to set it. Start is refused without a callsign and grid: "Enter your callsign and grid square in Spot Hub first."
- **Auto-Start**, off by default, and **Start** or **Stop**.
- The state: Stopped, Connecting, Connected, "Waiting for a slice in NORA V2, PACE V1 or MONDRIAN", or the reason it failed.
- The message with **Save**, the notice below, what was sent with its UTC time, and **Open the map**.

> The map is public. It shows your callsign, grid, frequency, message and who you hear, while a slice is in NORA V2, PACE V1 or MONDRIAN.

Settings, on the Core: `HamDvAutoStart` (`"True"` or `"False"`) and `HamDvReporter/Message`.

## 10. Between the Core and its apps

| What | How |
| --- | --- |
| The modes and their filters | Three more entries in the Core's catalog. An app offers a mode only when the catalog lists it. |
| Sync, signal, offset, callsign, reason | The slice properties RADE uses, under their present names. |
| Grid of the last station, the callsign notice of 6.4 and "MONDRIAN Lite" | New slice properties, `lastDigitalVoiceGrid`, `digitalVoiceNotice` and `mondrianLite`, sent to apps that declare the next version of `radeStatus`. |
| HamDV | A new `stationHamdvVersion` 1, with commands to start, stop, set Auto-Start and set the message, and the state and sent list. It has the shape of the FreeDV Reporter's. |

RADE's receive choice (`radeReceivePolicy`) stays 0 in these modes, and the Core refuses any other value for them. Choosing a mode is refused while the slice is locked or transmitting, as for RADE. The station link document gains all of this.

## 11. Where the app differs from the mockup

- **HamDV's state.** The mockup stays "Connected" with nothing to report. The app disconnects, so the station leaves the map, and says "Waiting for a slice in NORA V2, PACE V1 or MONDRIAN".
- **The phone's HamDV page** is not in the mockup. It copies the phone's FreeDV page with the HamDV words.
- **The Roundtable website** is not in the mockup. It gets the same names in its present look.
- **"MONDRIAN Lite"** in the panel (4.1) is not in the mockup. The mockup shows a computer that runs the full model.
- **Messages for a mode that is starting, missing or not on the Core** (6.4, 6.5, 7.3) are not in the mockup.

The phone's HamDV page and the website are shown to JJ as captures before they merge.

## 12. Calls made while writing this, all approved 2026-12-31

1. **How the Core chooses the MONDRIAN model** (4.1): the full one when it needs half a core or less, else the small one, with no setting for it.
2. **The microphone rule covers RADE as well as the new modes** (6.4): mic gain, EQ and leveler on the voice, and nothing on the encoded signal. This changes RADE's transmitted audio.
3. **The callsign and grid are sent in every over,** even with HamDV reporting off (6.4).
4. **At the start of an over, stored speech is cut to the last 300 ms** (6.3), trading the first words for no added delay.
5. **PTT is refused until the encoder is ready** (6.4), rather than keying with nothing to send.
6. **The model files are kept in the repository,** about 33 MB (6.1).
7. **One callsign rule for the log:** `DIGITALVOICE`, with the mode's name in an empty comment (7.4).
8. **Nothing from these modes goes to PSK Reporter** (9.2).
9. **The three modes are on by default and marked experimental,** with no separate switch to turn them on.

## 13. Requirements and verification

**Software:** automated tests for the changed code, on this computer and in CI. **Screens:** captures at real size, read by eye against the mockup. **Hardware:** a person at a radio.

| ID | Requirement | Evidence |
| --- | --- | --- |
| R-DV-01 | Mode numbers 16, 17 and 18 are added; 0 to 15 are unchanged. Names, saved settings and band memories restore all three modes. | Software |
| R-DV-02 | Each vocoder passes its author's self-test on Windows x64, macOS on Apple silicon and Linux x64 in CI, and once by hand on an Intel macOS build and on Linux ARM64 before the release. PACE's is the `check` step of its Makefile. The model files match their checksums. | Software |
| R-DV-03 | A recorded over in each mode decodes through a slice to speech, callsign and grid. | Software |
| R-DV-04 | Two slices decode two different MONDRIAN signals at once, each with its own callsign. The same holds for NORA V2, for PACE V1, and for one of each. | Software, also run with a thread checker |
| R-DV-05 | Nothing in these libraries runs on the audio thread, and the encoder does not run on the main thread. | Software |
| R-DV-06 | The second of two MONDRIAN stations is never shown or reported under the first one's callsign. | Software |
| R-DV-07 | Speech handed over at the start of an over adds no more than 500 ms of delay. | Software |
| R-DV-08 | In every digital voice mode, RADE included, the profile's mic gain, EQ and leveler change the voice that reaches the encoder, once. With every transmit processor on, the encoded signal reaches the modulator the same as with them off. All settings are as before after the over. | Software, H2 |
| R-DV-09 | On release, the last word and the end marker are sent before the radio unkeys: within two seconds in PACE V1, within one second in every other mode. | Software, H3 |
| R-DV-10 | A missing or damaged model file, an unready encoder and an older Core each give the stated words and never key the radio. | Software |
| R-DV-11 | All mode lists, the flag, the panel and the phone pages match the mockup. | Screens |
| R-DV-12 | A station's exact mode shows in Roundtable on the desktop, phone and website. New and old apps and servers work together, with "FreeDV" where the mode is not known. | Software, Screens |
| R-DV-13 | The switch button follows 8.3 in every case listed there. | Software, Screens |
| R-DV-14 | HamDV reporting sends nothing before Start, follows 9.1 and 9.2, and shows the public notice. No RADE report reaches it, and no report of the three new modes reaches FreeDV Reporter or PSK Reporter. | Software, against a stand-in server |
| R-DV-15 | The author's licenses ship in every package, and `docs/attribution/` and the About credits name "NORA by Pieter Ibelings (N4IP)", and PACE and MONDRIAN the same way. | Software |
| R-DV-16 | RADE receive, reporting and screens behave as before, apart from the panel's name and the exact mode in Roundtable. RADE transmit changes only as 6.4 says. | Software, H4 |
| R-DV-17 | The Core uses the full MONDRIAN model when it needs half a core or less and the small one otherwise, and the panel names the small one. | Software |

Hardware checks, each once, on JJ's word:

| # | Check |
| --- | --- |
| H1 | Pi 5 for PACE V1, and Pi 4 for all three: the timing of 5.4 and memory use, beside a running Core. If one receiver takes more than half a core or falls behind, stop and ask JJ before offering the mode there. MONDRIAN has its small model for this case. |
| H2 | Into a dummy load, each mode is received by a second receiver and compared with the author's own program. The ALC stays still. |
| H3 | Into a dummy load, the last word and the end marker arrive in all three modes, from the desktop and from the phone. |
| H4 | One RADE V1 and one RADE V2 over into a dummy load, before and after the change in 6.4, with the same drive and with EQ and leveler on: the received voice and signal are at least as good, and the ALC stays still. Then one RADE V2 over each way on the air. |
| H5 | On the air: a contact with a station using HamDV in each of its modes, RADE V2 included. |
| H6 | The live map, once, with JJ's own callsign: he starts it, checks what it shows, and stops it. |

## 14. Delivery

One plan covers all of it, in an order where each step can be used by itself:

1. The microphone path of 6.4, for RADE.
2. All three modes, receive then transmit, on the Core and the desktop.
3. The phone.
4. Exact modes and the switch button in Roundtable.
5. The HamDV map.

The new Roundtable server goes live only when JJ says so. Apps can ship before or after it (8.1). The manual's chapter 15, the logbook chapter, the phone chapter, the release notes and the two protocol documents are updated in the same change as the feature they describe.

## 15. Out of scope, noted

- N4IP's own receiver for RADE V2 (`RADE2-RX`), as a possible better ear for a signal we already hear.
- Escher, his VHF FM mode. The map accepts it, but HamDV itself does not have it yet.
