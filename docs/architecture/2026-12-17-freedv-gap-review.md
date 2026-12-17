# FreeDV GUI comparison, 17 December 2026

This review compares the October Nereus RADE integration (`a613a055c`) with
[PR #907](https://github.com/boydsoftprez/NereusSDR/pull/907). **Covered**
means the operator outcome exists in the branch. **Partial** identifies a
remaining gap. **Missing** means the operator cannot use it through this
integration. The last column lists proposed checks. See the [audio review](2026-12-13-freedv-audio.md)
for completed offline comparisons.

[FreeDV GUI 2.4.1](https://github.com/freedv/freedv-gui/blob/321db15f631db102bb4c3f112148a600b130b68b/src/freedv_interface.cpp#L54-L64)
offers RADE V1 alongside older Codec2 modes. The [maintenance branch](https://github.com/freedv/freedv-gui/compare/321db15f...7bf502cf)
includes subsequent fixes. The two development trees differ even though
they share much of the manual. [v3.0-dev](https://github.com/freedv/freedv-gui/blob/22155a3c7c57d8cf876a9c9d1a37ccefdf681058/src/freedv_interface.cpp#L46-L51)
still selects V1. [ms-rade-v2](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/freedv_interface.cpp#L146-L150)
selects V2.

| Operator task | FreeDV evidence | Nereus branch | Recommendation and test |
| --- | --- | --- | --- |
| Select a waveform | [V2 development](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L945-L951) favors USB. | **Covered.** Updated [Cores](../../src/core/RadeV2Feature.cpp) offer V1 and V2 by default on either sideband. Remote clients follow the Core. | Keep both. Reconnect desktop and phone to old, updated and explicitly disabled Cores. Check saved mode identity and both passbands. |
| End a short over | [#1686](https://github.com/freedv/freedv-gui/pull/1686) preserves a short final buffer. | **Covered.** [RadeChannel](../../src/core/RadeChannel.cpp) drains held whole frames before the end marker and flushes resampler latency. [TxWorkerThread](../../src/core/TxWorkerThread.cpp) pads the final block. | Retain the [tail tests](../../tests/tst_rade_end_of_over_tail.cpp). Replay both modes with release on either side of a frame boundary. Check one marker and no speech leaking into the next over. |
| Hear the first syllable | [#1562](https://github.com/freedv/freedv-gui/pull/1562) addresses startup gaps. [#1621](https://github.com/freedv/freedv-gui/pull/1621) covers late mic data. | **Partial.** The TX worker fills short pulls with silence. The new encoder resets between overs. Neither establishes first-syllable retention. | Feed a timed onset through local and delayed remote mic paths. Compare the first decoded sound and missing blocks across repeated short overs. |
| Confirm the other station | [V2 development](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L963-L966) carries longer callsigns during a transmission. | **Partial.** [V1 text](../../src/core/RadeTextCodec.cpp) carries the callsign at the end. V2 carries voice and an end marker. Its modem symbol test does not populate Last RX. | Test independent V2 messages in both directions, including a slash, lost sync and a different next caller. Keep V1 decoding separate. |
| Know when to retune | [#1664 and #1675](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L963-L966) add arrows and optional signal-center display. | **Partial.** [The applet](../../src/gui/applets/RadeApplet.cpp) shows signed offset. [The modem](../../third_party/rade/src/rade_api.h) exposes mistune direction. The operator gets no coarse direction hint. | Show direction only when unlocked. Inject positive and negative offsets on both sidebands. Check arrow direction, disappearance on lock and unchanged dial frequency. |
| Compare the signal and decoded voice | [#1501](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/playrec.cpp#L419-L427) records both streams. | **Missing.** [Waveform meters](../manual/15-rade-freedv.md#watch-the-rade-audio-in-a-container) show mic and decoded speech. There is no paired RADE input and output recording. | Evaluate an explicit per-slice capture. Replay a known gap and align both recordings by sample time. Verify another slice stays private. |
| Identify a lock on Reporter | [The V2 GUI](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/freedv_interface.cpp#L48-L51) identifies its waveform as RADEV2. | **Partial.** The [bridge fix](../../src/core/FreeDVRadeReporterBridge.cpp) restricts sync-only reports to the listed V1 receiver and its SNR. V2 reporting remains separate work. | Use a [mock connection](../../tests/tst_freedv_rade_reporter_bridge.cpp) to check simultaneous V1 and V2, a dial change, loss of lock and receiver reuse. Never label V2 as V1. |
| Follow a station to another frequency | [V2 Reporter](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L475-L482) shares sideband for tuning and QSY requests. | **Partial.** [Reporter](../../src/core/FreeDVReporterClient.cpp) exchanges frequency without sideband in frequency updates and QSY requests. | Verify optional sideband against a local server and an older peer. Preserve the dial when displaying center frequency. |
| Understand refused identification | [Maintenance changes](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L1024-L1032) explain rejection and retain viewing. | **Partial.** The [client](../../src/core/FreeDVReporterClient.cpp) handles connection errors. A refused identity has no equivalent automatic viewing fallback. | Simulate rejection, verify an actionable reason, no retry loop and no station uploads while viewing. |

## Audio experiments

The [speech API migration](https://github.com/freedv/freedv-gui/pull/1693)
keeps LPCNet and FARGAN. It does not establish a listening improvement.
Evaluate [receive expansion](https://github.com/freedv/freedv-gui/blob/321db15f631db102bb4c3f112148a600b130b68b/src/freedv_interface.cpp#L891-L899)
on a full 48 kHz path. Measure delay, CPU per receiver and missed playback
deadlines on the Pi. Compare [development TX leveling and limiting](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/pipeline/TxRxThread.cpp#L232-L246)
against the current leveler on matched speech. Test [8 kHz microphone recovery](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/src/freedv_interface.cpp#L372-L377)
with known device rates. These comparisons are separate from the API change.
