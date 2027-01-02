# FreeDV GUI comparison, 17 December 2026

This review compares the October Nereus RADE integration (`a613a055c`) with
[PR #907](https://github.com/boydsoftprez/NereusSDR/pull/907). **Covered**
means the operator outcome exists in the branch. **Partial** identifies a
remaining gap. **Missing** means the operator cannot use it through this
integration. The last column lists proposed checks. See the [audio review](2026-12-13-freedv-audio.md)
for completed offline comparisons.

Since 2027-01-01 RADE V2 sends and receives callsigns as FreeDV does (R-DV-21,
[plan](2027-01-01-digital-voice-detection-plan.md)), so "Confirm the other
station" is covered and the FreeDV Reporter shows a V2 station's callsign. The
table is as it was on 17 December.

[FreeDV GUI 2.4.1](https://github.com/freedv/freedv-gui/blob/321db15f631db102bb4c3f112148a600b130b68b/src/freedv_interface.cpp#L54-L64)
offers RADE V1 alongside older Codec2 modes. The [maintenance branch](https://github.com/freedv/freedv-gui/compare/321db15f...7bf502cf)
includes subsequent fixes. The two development trees differ even though
they share much of the manual. [v3.0-dev](https://github.com/freedv/freedv-gui/blob/22155a3c7c57d8cf876a9c9d1a37ccefdf681058/src/freedv_interface.cpp#L46-L51)
still selects V1. [ms-rade-v2](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/freedv_interface.cpp#L146-L150)
selects V2.

| Operator task | FreeDV evidence | Nereus branch | Recommendation and test |
| --- | --- | --- | --- |
| Select a waveform | [V2 development](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L945-L951) standardizes on USB. | **Covered.** Updated [Cores](../../src/core/RadeV2Feature.cpp) offer V1 and V2 by default on either sideband. Remote clients follow the Core. | Use USB for an unspecified sideband and preserve explicit LSB. Reconnect desktop and phone to old, updated and explicitly disabled Cores. Check saved mode identity and both passbands. |
| End a short over | [#1686](https://github.com/freedv/freedv-gui/pull/1686) preserves a short final buffer. | **Bench.** [TxWorkerThread](../../src/core/TxWorkerThread.cpp) resets the mic filters on admission and drains only the outstanding keyed samples. [RadeChannel](../../src/core/RadeChannel.cpp) pads a final partial speech and feature group with silence before the end marker. | Retain the [tail tests](../../tests/tst_rade_end_of_over_tail.cpp). Replay both modes with release on either side of a frame boundary. Check one marker and no speech leaking into the next over. |
| Hear the first syllable | [#1562](https://github.com/freedv/freedv-gui/pull/1562) addresses startup gaps. [#1621](https://github.com/freedv/freedv-gui/pull/1621) covers late mic data. | **Partial.** The TX worker fills short pulls with silence. The new encoder resets between overs. Neither establishes first-syllable retention. | Feed a timed onset through local and delayed remote mic paths. Compare the first decoded sound and missing blocks across repeated short overs. |
| Confirm the other station | [V2 development](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L963-L966) carries longer callsigns during a transmission. | **Partial.** [V1 text](../../src/core/RadeTextCodec.cpp) carries the callsign at the end. V2 carries voice and an end marker. Its modem symbol test does not populate Last RX. | Test independent V2 messages in both directions, including a slash, lost sync and a different next caller. Keep V1 decoding separate. |
| Know when to retune | [#1664 and #1675](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L963-L966) add arrows and optional signal-center display. | **Partial.** [The applet](../../src/gui/applets/RadeApplet.cpp) shows signed offset. [The modem](../../third_party/rade/src/rade_api.h) exposes mistune direction. The operator gets no coarse direction hint. | Show direction only when unlocked. Inject positive and negative offsets on both sidebands. Check arrow direction, disappearance on lock and unchanged dial frequency. |
| Compare the signal and decoded voice | [#1501](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/playrec.cpp#L419-L427) records both streams. | **Missing.** [Waveform meters](../manual/15-rade-freedv.md#watch-the-rade-audio-in-a-container) show mic and decoded speech. There is no paired RADE input and output recording. | Evaluate an explicit per-slice capture. Replay a known gap and align both recordings by sample time. Verify another slice stays private. |
| Identify a lock on Reporter | [The V2 GUI](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/freedv_interface.cpp#L48-L51) identifies its waveform as RADEV2. | **Bench.** The [bridge](../../src/core/FreeDVRadeReporterBridge.cpp) takes the listed receiver’s waveform and SNR together, gated by published dial and sideband. A V2 lock carries no callsign. | Use a [mock connection](../../tests/tst_freedv_rade_reporter_bridge.cpp) to check simultaneous V1 and V2, a dial change, loss of lock and receiver reuse. Never label V2 as V1. |
| Follow a station to another frequency | [V2 Reporter](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L475-L482) shares sideband for tuning and QSY requests. | **Desktop bench.** [Reporter](../../src/core/FreeDVReporterClient.cpp) receives the optional sideband with station updates. Desktop station activation from RADE follows the session’s declared TX version and sideband. Invitations retain the slice’s version. Outgoing requests use the listed sideband. An incoming request needs explicit acceptance and expires after a minute. | Verify optional sideband against a local server and an older peer. Preserve the dial when displaying center frequency. |
| Understand refused identification | [Maintenance changes](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L1024-L1032) explain rejection and retain viewing. | **Partial.** The [client](../../src/core/FreeDVReporterClient.cpp) handles connection errors. A refused identity has no equivalent automatic viewing fallback. | Simulate rejection, verify an actionable reason, no retry loop and no station uploads while viewing. |

## Dial and sideband

[FreeDV’s RADEV2 operating convention](https://freedv.org/operating-convention-for-radev2/)
defines USB on all bands and uses the dial as the published frequency.
An old dial alone cannot identify the sideband. Nereus leaves explicit
modes and saved frequencies intact. Both desktop and Core use the same
spot resolver for automatic mode selection.

| Operation | Reference behavior |
| --- | --- |
| Enter a digital dial frequency | With full CAT control, the digital default is USB. On 7.177 MHz the center is near 7.1785 MHz. An older station on 7.177 MHz LSB has its center near 7.1755 MHz. A sideband change also reverses the modulation spectrum. |
| Check analog on a lower-sideband band | [FreeDV GUI ongui.cpp](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/ongui.cpp#L2008-L2048) adds 3000 Hz going USB digital to LSB analog and subtracts it on return. No shift applies when both use the same sideband. This is a specific analog action. Nereus limits this shift to **Monitor RADE in analog** and remembers the original dial and filter for each slice. |
| Select a station or accept its QSY | [Reporter](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/gui/dialogs/freedv_reporter.cpp#L1759-L1784) follows its dial and known sideband. [QSY](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/main.cpp#L4905-L4925) handles same-frequency changes. The [exception expires when leaving](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/main.h#L241-L269). |

## Audio experiments

The [speech API migration](https://github.com/freedv/freedv-gui/pull/1693)
keeps LPCNet and FARGAN. It does not establish a listening improvement.
Evaluate [receive expansion](https://github.com/freedv/freedv-gui/blob/321db15f631db102bb4c3f112148a600b130b68b/src/freedv_interface.cpp#L891-L899)
on a full 48 kHz path. Measure delay, CPU per receiver and missed playback
deadlines on the Pi. Compare [development TX leveling and limiting](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/pipeline/TxRxThread.cpp#L232-L246)
against the current leveler on matched speech. Test [8 kHz microphone recovery](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/freedv_interface.cpp#L372-L377)
with known device rates. These comparisons are separate from the API change.

## Listening comparison

These experiments use the same microphone recording on each path. Only
the replay tools use the new loudness controller, limiter, narrowband
feature prediction and receive expansion. No live processing switch,
profile change, network call or transmission is required to compare them.
The player starts with average levels matched using attenuation only.

| Test on three recorded voices in both versions | Observed | Decision |
| --- | --- | --- |
| K1, limiter alone, loudness control with limiter | All 18 ended once. No clipped mic input. On one V2 voice the limiter-only and combined WAV outputs reached the PCM ceiling on four and three samples respectively. | Keep K1 as the live baseline. Check decoded headroom and compare with levels matched. |
| Simulated 8 kHz input, with and without prediction, versus original 16 kHz | All six predicted and six reference runs ended once. The untreated V2 Kanda sample ended early and reacquired. Untreated V2 Phyllis produced 400 ms extra audio. | Verify capture rate before selecting prediction. Recheck timing on independent recordings. |
| Normal 16 → 24 → 48 kHz playback versus BBWENet 16 → 48 kHz | All 72 tracks rendered with three output samples per input sample. | Check intelligibility, processing cost and deadlines per slice on the Pi before live use. |
| Mic boundaries | With 64-sample blocks the converter held 2,376 samples at 16 kHz at simulated release. A marker before press emerged inside the key interval. | Synthetic worker tests cover pre-press silence, a final marker, loud input after release, stop, timeout and re-key. The boundary is the block admitted by the Core worker. Device and remote capture queues have their own clocks. No RF test. |

### Replay on macOS or Linux

Use a checkout of rade_c at aae32b90 for the three recordings and a
FreeDV backend checkout containing 8fbef7e for the reference predictor.
The model stays outside the Nereus package. The two scripts require a
C++20 compiler, FFmpeg, Python 3 and NumPy. Run from the repo root in Bash.
The narrowband check returns a failure status for an unexpected end count
after writing the tracks. Inspect the failure before rendering.

```bash
cmake --build build --target rade_tx_wav rade_rx_wav
tools="$PWD/build/third_party/rade/src"
voices=(../rade_c/wav/{mooneer,w0atn_phyllis,jh0pcf_kanda}.wav)
python3 scripts/check-rade-tx.py "$tools" build/tx "${voices[@]}"
python3 scripts/check-rade-narrowband.py ../freedv-backend "$tools" build/nb "${voices[@]}"
c++ -O2 -std=c++20 -Ithird_party/r8brain -Ithird_party/rade/src \
    scripts/check-rade-rx.cpp -L"$tools" -lrade -Wl,-rpath,"$tools" -o build/check-rade-rx
python3 scripts/check-rade-listening.py build/check-rade-rx build/tx build/nb \
    build/listening mooneer w0atn_phyllis jh0pcf_kanda
```

Open `build/listening/index.html`. The choice of microphone processing
and the 8 kHz comparison are separate experiments. Each can be heard
with normal or expanded playback. The WAVs include any codec timing
differences, so the same elapsed time may land on a different word.

## Selecting a version and sideband on desktop

[FreeDV publishes its selected mode at startup](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/main.cpp#L3235-L3243).
The [transmit report](https://github.com/freedv/freedv-backend/blob/e78628c533793530e76e2ab2cb67aacbd03d14c2/src/reporting/FreeDVReporter.cpp#L555-L589)
belongs to one session. Last RX describes another operator. A [QSY
request](https://github.com/freedv/freedv-backend/blob/e78628c533793530e76e2ab2cb67aacbd03d14c2/src/reporting/FreeDVReporter.cpp#L109-L125)
omits the waveform and session ID. Keep the current version on acceptance.
Never resolve an invitation through another session with a matching callsign.

An offline test against the db007f224 library on an arm64 Mac and Pi 5
used eight seconds of the bundled jh0pcf_kanda speech, an end marker and
one second of silence. At the same dial the opposite sideband is already
outside the demodulated audio fed to RADE by RxDspWorker. To test an
inverted signal covering the same RF bandwidth, the probe mirrored the
passband about 1500 Hz. Both clean V2 orientations locked in 300 ms.
The reversed signal stayed locked for 8.825 seconds with 15.7 dB indicated
SNR and no mistune warning on both hosts. A reversed V1 signal even
produced an end marker. Do not switch sidebands based on sync alone.

The Pi used about 32 ms of CPU per second for the clean V2 receiver
and another 58 ms for a V1 receiver on that signal, excluding WDSP,
speech synthesis and audio I/O. Neither decoder locked on the other
version in this small test. Fading, interference and live mixed stations
remain untested. Keep parallel decoding out of the normal receive path.
