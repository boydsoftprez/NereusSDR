# FreeDV and RADE audio review, 13 December 2026

## Integration update, 17 December 2026

The [main FreeDV backend](https://github.com/freedv/freedv-backend/blob/fdf01d76cae273046f25132794f1dbf807797fea/cmake/BuildRADE.cmake)
and its [V2 branch](https://github.com/freedv/freedv-backend/blob/8fbef7e18c557edc48fb78bd56d8be5ae5a97a45/cmake/BuildRADE.cmake)
both use [rade_c API 2.5](https://github.com/freedv/rade_c/tree/aae32b90a8f24188bd64f94b04a4e13e54cc7383).
FreeDV GUI (`7bf502c`, `22155a3` and `810f8ae`) and the backend have moved to
the public speech functions. Use them for both waveforms on each Core
channel. Speech state stays inside librade. The encoder resets between overs.
The decoder opens primed with silence. Invalid input pairs become silence
before either receive resampler, preserving the sample count.

Retain the verified NereusSDR Opus pin shared with remote media. Run
`rade_speech_test` against this build for direct comparisons with LPCNet
and FARGAN, including reset. The test also covers the upstream bandwidth
expansion helper on supported builds. Playback retains the existing
resampling path. Standalone Codec2 (`e04e2e5`) is outside both RADE paths.

With API 2.5, the clock comparison below again gave 1,571 valid frames
and a recognized end marker in all seven PI cases. IIR missed the four
outer cases. Use the library's PI default on V2. V1 timing is unchanged.
The Core now offers both V2 sidebands by default. An explicit
`NEREUS_ENABLE_RADE_V2=0` still disables V2. Remote clients use the station
catalog and keep V2 hidden when the capability is missing.
These results are from a synthetic channel. Independent radios remain a
separate check.

## Original comparison

NereusSDR base `218e409d95ca9f471cc2e0b198dc4b053f4a4cb3`.
The Core owns RADE in standalone desktop and headless operation. A remote
desktop or phone follows Core capabilities. V1 remains the default RADE
waveform. At this earlier revision, V2 speech and end-of-over detection required
`NEREUS_ENABLE_RADE_V2=1` at the Core. No new mic, filter, routing, radio
control, reporting or network settings are required.

## Revisions compared on 13 December

| Source | Revision checked | Relationship to NereusSDR |
| --- | --- | --- |
| [FreeDV GUI 2.4.1](https://github.com/freedv/freedv-gui/releases/tag/v2.4.1) | `321db15f631db102bb4c3f112148a600b130b68b` | Latest stable app. Fetches backend 1.0.1, whose RADE dependency follows main. |
| [GUI master](https://github.com/freedv/freedv-gui/tree/744ed3ed2d0e8410110c6eebd2630817d4872cbd) | `744ed3ed2d0e8410110c6eebd2630817d4872cbd` | 2.4 maintenance including partial final audio buffer fix #1686. |
| [FreeDV 3.0.0-dev1](https://github.com/freedv/freedv-gui/releases/tag/v3.0.0-dev1) | `9134a59d1dfa5105661a07c2a0f70b379a26a81a` | Source prerelease for translators. |
| [GUI v3.0-dev](https://github.com/freedv/freedv-gui/tree/453e34b7bf1e081fd564626d31db44e1251fd3ff) | `453e34b7bf1e081fd564626d31db44e1251fd3ff` | Uses backend v2.0-dev. Despite the V2 manual entry, src/freedv_interface.cpp lines 50 and 127 select RADEV1. |
| [GUI ms-rade-v2](https://github.com/freedv/freedv-gui/tree/6da406196cbc3a8846bd11e026cc60c82dbcd577) | `6da406196cbc3a8846bd11e026cc60c82dbcd577` | Selects RADEV2 with backend radev2-dev. Separate development track. |
| [FreeDV backend](https://github.com/freedv/freedv-backend) | 1.0.1 `5dd2c52faac68273824cfd5d65cb905770cb5e0a`, main `da56fe33803a3df06a6fed02efb0f754352b8a90` | Regenerated V1 interoperability vectors with main. All expected values match the prior f02e7e9 vectors. |
| Backend development | v2.0-dev `f828f40a02e31baf4069da18c9dd4459891c2e53`, radev2-dev `e78628c533793530e76e2ab2cb67aacbd03d14c2` | Both and main pin the same rade_c and Opus in cmake/BuildRADE.cmake. |
| [rade_c](https://github.com/freedv/rade_c/tree/79e3374f1cebd8bbccf037243c7f6d83b1ebac14) | `79e3374f1cebd8bbccf037243c7f6d83b1ebac14` | API 2.4 replaces 2.2. Both waveforms stable upstream. Weights unchanged. See [file hashes and local patches](../../third_party/rade/PROVENANCE.md). |
| [Opus](https://github.com/xiph/opus/tree/940d4e5af64351ca8ba8390df3f555484c567fbb) | `940d4e5af64351ca8ba8390df3f555484c567fbb` | Already matched. Keep the verified model archive, neural patches and platform builds. |
| [Codec2](https://github.com/drowe67/codec2) | 1.2.0 `06d4c11e699b0351765f10398abb4f663a984f36`, main `d5822013b381c85040e741438e80dcd1e7ba77a2` | Standalone comparison only. Main is 128 commits beyond the tag and still reports 1.2.0. |

The GUI 2.4.1 and master builds use a [local Codec2 tree](https://github.com/freedv/freedv-gui/tree/321db15f631db102bb4c3f112148a600b130b68b/codec2-1.2.0)
(`98a3bd5266a1bff0d2aacfb1155264a936370a98`) with o1heap allocation for
legacy audio. GUI 3 development removes 700D, 700E and 1600. Nereus uses
neither that tree nor libcodec2, and compiles selected backend algorithms
locally. Adding a second speech codec would introduce another mode family.
Remote media transport and phone audio have separate codec requirements.

## Audio path and changes

| Stage | NereusSDR implementation | Refresh and implications |
| --- | --- | --- |
| Mic input | TxWorkerThread.cpp selects the source, observes raw PCM, applies profile gain, optional peak leveler (−9 dBFS target) and 80 Hz high-pass, converts 48 to 16 kHz and saturates to signed 16-bit speech. | Unchanged. Capture rate at the original device matters when evaluating narrowband processing. |
| Speech to modem | RadeChannel.cpp extracts LPCNet features and calls rade_tx. Real modem audio at 8 kHz goes to 24 kHz stereo. RadioModel.cpp takes the left leg to 48 kHz for WDSP TXA. | Float modem path. Backend c649de5 clamps a float-to-short modem conversion absent here. Preserve modem amplitude and avoid a second voice leveler after encoding. |
| End of over | The worker resets the mic filters on the first admitted block and drains outstanding keyed samples on release. RadeChannel completes the last feature group with silence, appends EOO, 200 ms silence and resampler latency. RadioModel flushes the final resampler. TxWorkerThread consumes even a short final block and zero-pads the balance. | The same one-second timeout covers the microphone and modem drains together. Stop cancels both. V1 transmits callsign data, V2 ends the over without V1 bits. |
| RX input | RxDspWorker::processRadeRxBlock feeds real post-SSB WDSP audio at 48 kHz to 24 kHz with Q zero. Per-slice RadeRxWorker hands blocks to RadeChannel for 8 kHz conversion and variable rade_nin consumption. | Preserve float levels. The V2 branch applies 2 / RADE_INT16_SCALE to real **integer** audio. Applying that conversion to Nereus float audio would mis-scale it. |
| V1 RX | rade_acq.c, rade_ofdm.c and rade_rx.c | Per-instance acquisition RNG, vectorizable coarse search, corrected pilot interpolation and final EOO pilot, all 180 soft decisions written, no artificial SNR reduction at EOO. These can change sync, reported SNR and callsign recovery on existing V1 slices. |
| V2 RX | rade_rx_v2.c and RadeChannel::start | Non-finite energy blocks replaced with silence, wrong-carrier veto and mistune direction. The bundled library defaults to PI timing. The first comparison retained IIR. The 17 December revision uses PI, as described above. |
| Callsign | RadeLdpc.cpp and RadeTextCodec.cpp | Fixed-size private messages per decode, bounded exponential, no all-zero confidence decode and missing symbols treated as erasures. Backend dd3fe1a numerical guards adapted to V1 QPSK. |
| Playback | FARGAN synthesizes 16 kHz mono, RadeChannel outputs 24 kHz stereo, RxDspWorker returns 48 kHz to AudioEngine. | Existing deadline policy plays silence for missing slots and discards late speech. Monitor silent slots and late drops when assessing perceived gaps. No routing changes. |

Keep the private shared library name `librade.so.0.1` and platform equivalents.
Package the rebuilt library with the matching Core. The C API revision is
independent of the packaging suffix. No new runtime download or shared
library is needed. Standalone Unix IQ tools use the new upstream names.
The legacy V1 tools remain available. The upstream text tests follow the
same CI shard as tst_rade_channel.

## Priorities for a separate review

1. **V2 timing and tuning guidance.** Compare PI against IIR on independent
   clocks, weak fading recordings and repeated short overs. The experiment
   below favors PI at high drift. Show the new mistune direction only when
   unsynced and account for sideband inversion. Never automatically retune.
   The detector provides direction outside the roughly ±31 Hz capture range,
   not a precise VFO correction.
2. **First syllable and end-of-over reliability.** Exercise delayed mic
   arrivals, underruns, rapid successive overs and receiver restart after TX.
   GUI #1562 and #1621 and backend bb913fe/3c92d14 address these cases in
   their own FIFO and worker lifecycle. Compare first non-silent speech,
   gaps, EOO detection and time to first recovered speech per slice before
   changing Nereus buffering or reset behavior.
3. **Paired audio evidence.** GUI #1501 records raw and decoded RX together.
   Nereus has waveform observation. A synchronized, opt-in capture with
   sequence, sync, gain and late-drop counters would distinguish input loss
   from modem loss and missed playback deadlines. Keep local and remote
   recording controls explicit.
4. **Mic conditioning.** Backend 9922bba adds loudness feedback and a
   4 ms look-ahead limiter. Compare clipping, loudness, delay and decoded
   consonants on matched inputs. Evaluate as an alternative pre-encoder
   stage to avoid stacking levelers. Backend 8c04a3d predicts 4–8 kHz
   speech features for microphones at or below 8 kHz. It needs the original
   input rate and an additional trained model. Test narrowband fixtures
   separately from full-band microphones.
5. **V2 text and Reporter.** radev2-dev streams roughly 25 symbols per
   second with repetition combining, slip handling and reset on loss of
   sync. A full port needs cross-implementation vectors, real-time safety
   and lifecycle tests. Nereus V2 currently has voice and EOO only.
   Evaluate Reporter sideband (f7a55fc), refused-login feedback and
   view-only fallback (29f5a98 and 2f211b9) with a local mock server.
   Review station visibility and version-specific reporting before changing
   anything sent to a service.

References include the [GUI development changelog](https://github.com/freedv/freedv-gui/blob/453e34b7bf1e081fd564626d31db44e1251fd3ff/USER_MANUAL.md),
[backend audio pipeline](https://github.com/freedv/freedv-backend/tree/f828f40a02e31baf4069da18c9dd4459891c2e53/src/pipeline)
and [V2 pipeline](https://github.com/freedv/freedv-backend/tree/e78628c533793530e76e2ab2cb67aacbd03d14c2/src/pipeline).

## Offline evidence

Codec2 main c2enc and c2dec round-tripped raw/hts1a.raw in 3200 and 700C.
Each returned 24,000 non-silent PCM samples. For the modem comparison,
linearly upsample the same 8 kHz, 16-bit mono fixture to 16 kHz and repeat
three times. The nine-second file produced 8.59 seconds of V1 and 8.79
seconds of V2 decoded speech with EOO detected in both. The counts include
acquisition and framing effects. They do not measure intelligibility.

At the V2 modem input, injecting NaN, infinity and a 1e30 sample into
the nine-second loopback still yielded 221 valid frames, finite features
and one EOO, matching the clean frame count. Complex rotation by ±20 Hz
retained sync. At ±45 and ±65 Hz the modem rejected the wrong carrier
and indicated the correct sign in all four cases. These are library
observations. The desktop has no new tuning indicator in this refresh.

Run the [comparison script](../../scripts/check-rade-clock.py) on a 16 kHz
mono PCM16 WAV. It repeats speech to 63 seconds, encodes V2 once, adds a
second of silence and stretches the modem audio by linear interpolation
without changing the receiver sample rate. All files are temporary.

```sh
cmake --build build -j3 --target rade_tx_wav rade_rx_wav
python3 scripts/check-rade-clock.py build/third_party/rade/src speech.wav
```

| Injected stretch (ppm) | IIR end of over | PI end of over |
| --- | --- | --- |
| −125, 0, +125 | All three detected | All three detected |
| −250, −200, +200, +250 | All four missed | All four detected |

PI produced 1,571 valid frames in every case. IIR produced 1,595–1,597
when it missed the end, continuing into silence. This is one clean
synthetic channel, without fading, radio filters or real hardware clocks.
