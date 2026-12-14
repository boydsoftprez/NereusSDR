// no-port-check: AetherSDR-derived NereusSDR file; Thetis cmaster.cs /
// audio.cs references in inline cites are behavioral source-first cites
// for sample sizes / timing / mix coefficient parity only, not Thetis
// logic ports.

// =================================================================
// src/core/AudioEngine.cpp  (NereusSDR)
// =================================================================
//
// Source attribution (AetherSDR — GPLv3):
//
//   Copyright (C) 2024-2026  Jeremy (KK7GWY) / AetherSDR contributors
//       — per https://github.com/ten9876/AetherSDR (GPLv3; see LICENSE
//       and About dialog for the live contributor list)
//
//   This file is a port or structural derivative of AetherSDR source.
//   AetherSDR is licensed under the GNU General Public License v3.
//   NereusSDR is also GPLv3. Attribution follows GPLv3 §5 requirements.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-16: The microphone clip tap in pullTxMic (recording plan Task
//               12). J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//               Code.
//   2026-11-15: Recording player (spec 6.1, 6.3): the playback slots are
//               registered with the speakers mixer, and each drain names
//               the local one and each owner mix's own, each topped up
//               from the playback feed first.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-22 : Re-review: MOX resets the leveler keeping its hiss
//                (resetForTransmit), and a new reset count lets the gain go
//                at its rates (startOver), not in one block. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-11-22 : The transmitting slice's leveler starts over while MOX
//                holds its audio back, so no key-down gain lifts the hiss
//                after the over, and a new reset count from RadioModel
//                starts a leveler over (a retune, a new receiver). J.J.
//                Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-11-16 : The leveler gets its measuring band (the middle of the
//                filter) from a second word per slice. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-11-14 : rxBlockReady runs each receiver's leveler (RxLeveler) on
//                a copy for the speakers and remote-listening mix; VAX and
//                the receiver taps keep the plain block. RX Leveler feature
//                by Brian Sutton (W4KZO), AI-assisted via xAI Grok; engine
//                and placement by J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-10-17 : openRole() gives the bus its stream event sink before
//                 it opens, so a device lost during or right after the
//                 open reaches the supervisor; each bus has a generation
//                 never used before, taken by the role once it opens.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
//   2026-10-16 : openRemoteSpeakers() opens a remote window's speakers at
//                 window start; speakersAwaitDeviceList() says they wait
//                 for this computer's first device list; begin says when
//                 it refused the device's format, which asking again
//                 cannot change. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-16 : pullVaxTxMicKeepingBacklog(): a remote window's uplink
//                 keeps the VAX TX device's backlog. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-16 : setDeviceListInBackground(): the window's catalog lists
//                 in the background, so nothing waits for this computer's
//                 first device list (the window held its open up to 3 s
//                 for it); the stream supervisor waits for it instead.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
//   2026-10-15 : openVaxOutputs() opens the VAX TX device in a remote
//                 window, as start() does, so VAX can be its transmit
//                 source. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-13 : Owner-thread ASIO output snapshots without role locks.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-09  J.J. Boyd / KG4VCF  hasCaptureDemand(): the capture
//                                    supervisor's hasDemand().
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-09 : Native audio plan Task 16 fix round (R-AUD-01, R-AUD-03)
//                 by J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code. catalogue() builds the device catalogue on first
//                 use (ensureCatalogue()), before start(), opening no
//                 device; it migrates only saved keys, as the start
//                 does.  roleFormat(): the format an output role plays now.
//   2026-10-09 : Native audio plan Task 21 (R-AUD-30, D31) by J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//                 setSpeakersWaitForPick() and prepareAudioDevices().
//   2026-10-09  J.J. Boyd / KG4VCF  Native audio plan Task 13 (R-AUD-11,
//                                    R-AUD-17, R-AUD-18): the mic open
//                                    answers only its own capture request;
//                                    a mic another program holds reads in
//                                    use; the mic's delay parts come from
//                                    the helper's ring and Ready.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-09  J.J. Boyd / KG4VCF  Native audio plan Task 12 (R-AUD-11,
//                                    R-AUD-25): the Linux Core's saved
//                                    choices migrate to ALSA direct
//                                    (alsaDirectOnly); an output refused
//                                    because another program holds the
//                                    device opens as InUse.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-09  J.J. Boyd / KG4VCF  Native audio plan early-review fix
//                                    wave follow-up (R-AUD-08, R-AUD-14):
//                                    a capture demand before start()
//                                    starts the mic role alone; the
//                                    outputs open at start(), or when an
//                                    output setting changes, on their
//                                    current choice and once.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-09  J.J. Boyd / KG4VCF  Native audio plan early-review fix
//                                    wave (R-AUD-02, R-AUD-06, R-AUD-08,
//                                    R-AUD-12, R-AUD-16): a failed open
//                                    keeps the playing bus (closed first
//                                    only for the same device or an engine
//                                    that runs one stream at a time);
//                                    Windows shared asks for bufferFrames
//                                    0; Rescan waits out a large callback;
//                                    the first capture demand opens the
//                                    helper once, on the matched mic.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-09  J.J. Boyd / KG4VCF  Native audio plan Task 7 fix (R-AUD-06,
//                                    R-AUD-08): PortAudio's lifetime goes
//                                    through PortAudioLibrary and Rescan
//                                    keeps the engine's reference; an idle
//                                    PC mic on a listed device reads
//                                    Playing; a setter's first choice is
//                                    the one opened (no second open).
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-09  J.J. Boyd / KG4VCF  Native audio plan Task 7 (R-AUD-02,
//                                    R-AUD-05, R-AUD-06, R-AUD-15,
//                                    R-AUD-32, R-AUD-34): engine backends,
//                                    the settings migration, the device
//                                    catalogue and the stream supervisor;
//                                    openRole / closeRole for speakers,
//                                    headphones, the PC mic and Windows
//                                    VAX; makeBus through the config's
//                                    engine; Rescan for older drivers;
//                                    delayParts(role).
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-09  J.J. Boyd / KG4VCF  Native audio plan Task 6 (R-AUD-15):
//                                    a bus with a clock matcher takes the
//                                    48 kHz stereo mix (no converter;
//                                    silence while muted), remote playback
//                                    into its matcher, the probe readout.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF  Native audio plan Task 1 (V-HW-8):
//                                    the audio delay probe's click on the
//                                    speakers push, its Test Mic lease,
//                                    pairing and summary log.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-06  J.J. Boyd / KG4VCF  Radio speaker plan Task 1 (R-SPK-01 to
//                                    R-SPK-04): the radio tap takes the
//                                    RADIO level and mute, the speakers
//                                    keep the PC level and mute.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-30  J.J. Boyd / KG4VCF  Fix wave RD-I10: the VAX tee try-locks
//                                    the channel's bus lock and skips the
//                                    push while another thread holds it.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-30  J.J. Boyd / KG4VCF  Radio codec: setRadioOutputTap, the
//                                    station's program at the master
//                                    volume for the radio's own speaker
//                                    out. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-09-30  J.J. Boyd / KG4VCF  Radio codec (JJ's ruling): the radio
//                                    tap takes the mixer's radio sum,
//                                    every receiving slice whichever
//                                    device owns it, as Thetis's mixer 0.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Slice control plan Task 6: the AF
//                                    level is applied in the mix to the
//                                    controller's sums (JJ's ruling, a
//                                    departure from Thetis radio.cs, which
//                                    sets it as WDSP's panel gain); each
//                                    listener hears the slice at its own
//                                    level; VAX and the receiver taps no
//                                    longer undo the AF gain, so VAX stays
//                                    audible at AF 0. AI-assisted
//                                    implementation via Anthropic Claude
//                                    Code.
//   2026-09-27  J.J. Boyd / KG4VCF  Task 24: remote-window audio reset
//                                    keeps Core-owned DSP settings.
//                                    AI-assisted implementation via Codex.
//   2026-09-24 : R-R3-45 transmit monitor output by J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code. setTxMonitorOutput
//                 picks the speakers or the headphones for MON;
//                 txMonitorBlockReady builds MON into that sum only;
//                 resetAudioSettings puts it back on the speakers.
//   2026-09-24 : setVaxEnabled, setVaxConfig, openVaxOutputSlots,
//                 resetAudioSettings and stop() emit vaxBusOpenChanged
//                 (R-R3-49, R-R3-21) by J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-24 : R-R3-45 fix wave by J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code. The mix, headphones and program
//                 scratch are engine members sized off the DSP thread
//                 (ensureMixScratchFrames); headphonesEnabledChanged.
//   2026-09-23 : R-R3-45 Task 2 by J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code. The master tap can take the
//                 speakers' mix alone, a headphones-mix tap beside it feeds
//                 a remote window's headphones stream, and remote playback
//                 can play on the headphones output.
//   2026-09-23 : R-R3-45 by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code. Speakers or headphones per receiver (VAX
//                 design 6.2): the master mixer builds both sums, the
//                 headphones output opens at start() when enabled and gets
//                 its own format converter, master volume and mute stay on
//                 the speakers (design 6.3), the remote program tap carries
//                 both sums, and the anti-VOX reference leaves out receivers
//                 on the headphones (their audio is not in the room).
//   2026-09-23 : R3 receiver audio fix wave follow-up by J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//                 setDeviceBusFactoryForTest(); in a test run with no
//                 test device the engine opens no real PortAudio or VAX
//                 device.
//   2026-09-23 : R-R3-43 Task 2 by J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code. Per-slice receiver audio taps
//                 beside the VAX tee; the VAX tee undoes the feeding
//                 slice's own AF gain, not receiver 1's.
//   2026-09-22 : R-R3-36 fix wave by J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code. isCaptureReaderOpen() for the MOX
//                 admission check.
//   2026-09-22 : R-R3-36 Task 5 by J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code. ensureTxInputOpen() removed: start()
//                 opens no input. The engine owns a CaptureSupervisor built
//                 in the constructor with the persisted audio/TxInput config;
//                 the TX path reads its stable reader, stop() leaves it alone,
//                 and setTxInputConfig() only reconfigures the supervisor.
//   2026-09-22 — R-R3-36 prerequisite by J.J. Boyd (KG4VCF), AI-assisted
//                 via OpenAI Codex. Adds a source-intent-only PC-mic query
//                 while preserving the existing combined readiness query.
//   2026-04-16 — Ported/adapted in C++20/Qt6 for NereusSDR by
//                 J.J. Boyd (KG4VCF), with AI-assisted transformation
//                 via Anthropic Claude Code.
//                 QAudioSink feed-and-drain pattern ported from AetherSDR
//                 `src/core/AudioEngine.{h,cpp}` (48 kHz Int16 stereo,
//                 10 ms timer drain, 200 ms buffer cap).
//   2026-04-19 — Sub-Phase 4 refactor by J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code. Replaced QAudioSink direct-drain
//                 model with IAudioBus-based speakers / TX-input / VAX[1..4]
//                 ownership + MasterMixer per-slice accumulation. Inline
//                 synchronous flush on the DSP thread; no QTimer, no
//                 QAudioSink. (docs/architecture/2026-04-19-phase3o-vax-plan.md
//                 §Sub-Phase 4 Task 4.1.)
//   2026-04-19 — Sub-Phase 8.5 platform-bus wiring by J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code. start() eagerly
//                 constructs CoreAudioHalBus (macOS) / LinuxPipeBus (Linux)
//                 instances for VAX RX 1..4 and a separate VAX TX virtual
//                 bus (m_vaxTxBus). Failed open() per slot logs and
//                 degrades to silence on that channel; surviving slots
//                 stay live. Windows path stays null pending Sub-Phase 9
//                 BYO wiring.
//   2026-04-20 — Sub-Phase 10 Task 10a master-mute API by J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code. Adds
//                 setMasterMuted implementation (acq_rel exchange +
//                 masterMutedChanged emission on distinct state), and a
//                 single-atomic-load mute gate around the speakers push in
//                 rxBlockReady. Gate covers the speakers bus ONLY — VAX
//                 tap path and master-mix accumulation remain unconditional
//                 so 3rd-party consumers of VAX aren't silenced by the
//                 local monitor mute. No alloc, no lock, no logging —
//                 RT-safety preserved.
//   2026-04-20 — Sub-Phase 9 Task 9.2a per-channel VAX rx gain + mute + tx
//                 gain by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code. rxBlockReady grafts the mute/gain path onto
//                 the VAX tap: muted channels skip push entirely; unity
//                 gain preserves the raw-samples fast path; non-unity gain
//                 copy-multiplies into a thread_local scratch distinct from
//                 the existing master-mix scratch. setVaxRxGain /
//                 setVaxMuted / setVaxTxGain follow the acq_rel exchange
//                 pattern from setVolume, and change-signals fire only
//                 when the stored value differs from the new one.
//   2026-04-20 — Sub-Phase 12 Task 12.2 by J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code. Adds per-endpoint config-changed
//                 signals (speakersConfigChanged / headphonesConfigChanged /
//                 txInputConfigChanged / vaxConfigChanged), m_speakersBusMutex
//                 live-reconfig safety (try_lock in rxBlockReady + exclusive
//                 lock in setSpeakersConfig), ensureSpeakersOpen() now reads
//                 AudioDeviceConfig::loadFromSettings("audio/Speakers"),
//                 setHeadphonesConfig() added, and MasterOutputWidget wired
//                 to speakersConfigChanged for live device-label sync.
//                 Code-review follow-up: 200ms buffer-size debounce moved from
//                 AudioEngine::setSpeakersConfig to DeviceCard (addendum §2.1);
//                 setSpeakersConfig now applies synchronously.
//   2026-04-27 — Phase 3M-1b E.3 by J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code. Adds txMonitorBlockReady(samples,frames)
//                 — the audio-thread consumer of TxChannel::sip1OutputReady.
//                 Expands mono TXA block to interleaved stereo, accumulates
//                 into m_masterMix at kTxMonitorSlotId (-2). Slot pre-registered
//                 in ctor with initial gain = m_txMonitorVolume default (0.5f).
//                 setTxMonitorVolume now pushes gain updates to MasterMixer
//                 via setSliceGain. Plan: 3M-1b E.3. Pre-code review §4.3 §4.4.
//   2026-04-28 — Phase 3M-1c D.1 / D.2 by J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code. pullTxMic feeds a 720-sample
//                 accumulator and emits micBlockReady on every full block.
//                 clearMicBuffer() resets the accumulator (called on MOX-off
//                 in Phase E). Source: Thetis cmaster.cs:493-518 [v2.10.3.13].
//   2026-04-29 — Phase 3M-1c TX pump architecture redesign by J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via Anthropic
//                 Claude Code.  Reverted the D.1 accumulator + D.2
//                 clearMicBuffer + bench-fix-A pumpMic timer; pullTxMic
//                 returns to a pure drain (no accumulator side effects).
//                 TX pump now lives in src/core/TxWorkerThread.{h,cpp}.
//                 Plan: docs/architecture/phase3m-1c-tx-pump-architecture-plan.md
//   2026-05-07 — Issue #201 (master-mute echo tail) by J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.  setMasterMuted(true)
//                 now calls m_speakersBus->flush() under m_speakersBusMutex on
//                 the false→true transition so already-queued samples in the
//                 PortAudio output ring don't keep draining out the device
//                 after the mute click — surfaced as a ~1 s "echo" tail on
//                 macOS Intel / Core Audio.  Pairs with new IAudioBus::flush()
//                 (default no-op) and PortAudioBus::flush() (atomic
//                 ringRead := ringWrite).
//   2026-09-23: R-R3-44 by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code. openVaxOutputs() (a remote window's VAX
//                 outputs without starting the engine), vaxOutputPacing() /
//                 writeVaxOutput() / vaxOutputHasReader() for its VAX
//                 feeder, a per-channel lock around VAX output replacement,
//                 and setVaxOutputsAllowed(false) so nereusd publishes no VAX
//                 devices. The local VAX tee is unchanged.
//   2026-09-25: iPhone app plan Task 73 (R-IOS-02, ruling 5.14) by J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code. The
//                 local VAX tee skips a slice setVaxSliceMask() leaves out.
//                 NereusSDR-original.
//   2026-09-25: iPhone app plan Task 76 (R-IOS-31, ruling 9.2) by J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code. One
//                 mix per owner from the one drain (owner mixes with their
//                 own taps), and a local output mask. NereusSDR-original.
//   2026-09-27: Remote-window parity Task 32 (R-IOS-13, R-R3-49) by J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code. An
//                 owner mix may carry the transmit monitor (its speakers or
//                 headphones sum), and the local outputs may leave it out
//                 while a remote device holds transmit. The MOX-gated
//                 slice's block drains the mix too (drainMixes, split out
//                 of rxBlockReady unchanged), so MON is heard when that is
//                 the only slice. NereusSDR-original.
//   2026-09-27: R-R3-49 by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code. rxBlockReady reads the slice's mute, route
//                 and VAX channel from setSliceAudioView's per-id atomic
//                 word instead of RadioModel::sliceById (a use-after-free
//                 when a slice was removed while audio ran).
//                 NereusSDR-original.
//   2026-10-09: native audio plan Task 8 (R-AUD-18) by J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code. Every speakers open
//                 bumps the workgroup generation the DSP thread follows.
//                 NereusSDR-original.
//   2026-10-09: native audio plan Task 15 (R-AUD-19, R-AUD-22) by J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code. The
//                 ASIO backend reaches the mic helper through the capture
//                 supervisor, and an ASIO output holds Demand::AsioDevice
//                 so the helper runs with the PC mic off. NereusSDR-original.
//   2026-10-09: native audio plan Task 17 (R-AUD-07, R-AUD-19 to R-AUD-22)
//                 by J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code. asioStatus(), planAsioSwitchFor(), applyAsioSwitch(),
//                 setAsioBufferAndRate(), openAsioControlPanel(), the 5 s
//                 restarted note after a driver reset, and the role each
//                 output's stream request plays. NereusSDR-original.
//   2026-10-09: settings scope fix (R-AUD-07, R-AUD-20): the saved ASIO
//               buffer size and rate and the headphones Enabled box are
//               read through AudioEngine, so a Setup page does not read
//               a key a core consumer reads. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-09: final review fix (R-AUD-06, R-AUD-08, R-AUD-15): a VAX
//               bus opened before the stream supervisor ran is closed
//               before the supervisor opens that role, and VAX on Windows
//               never falls back to the system default; Rescan waits out
//               its fades from a timer; the DSP thread publishes the
//               speakers' delay for speakersDelayNowMs(). J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-09: native audio plan final fix wave (R-AUD-20, R-AUD-21):
//               a driver reset's new buffer size and rate are saved, so
//               the next open asks for them.  J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-09: final review fix round 2 (R-AUD-15): the DSP thread
//               publishes the delay parts and format of every output it
//               plays (speakers, headphones, VAX 1 to 4), for
//               delayPartsNow() and roleFormatNow(), so Setup's cards read
//               them without the role's bus lock. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-10: final review fix round 3 (R-AUD-06): the catalogue's
//               answer finishes the Rescan that asked for it, so a late
//               answer from an earlier Rescan never ends a later one.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-10: bench regression (R-AUD-15): remote playback tells the
//               bus's clock matcher its packet with each write, and the
//               block writer again at its end; the room check is the
//               receiver's. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-10-10: headless Core speaker (JJ's ruling, R-AUD-27): with
//               setSpeakersPlayEverySlice(), drainMixes hands the speakers
//               bus the mixer's every-slice sum in place of the masked
//               one, after every tap has had its block. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-10: transmit monitor at the transmit channel's rate (bench:
//               MON unreadable on a Protocol 2 radio). txMonitorBlockReady
//               took 192 kHz blocks into the 48 kHz mix unconverted, from
//               the transmit thread, into a ring the DSP thread reads. It
//               now resamples to the mix rate with WDSP's float resampler
//               and queues the result; pumpTxMonitorHandoff, at the top of
//               drainMixes, moves the queue into the mixer slot on the DSP
//               thread. Structure studied from Thetis cmaster.c:295-296,
//               565 and aamix.c:185-197, 246-251 [v2.10.3.15]. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-12: the constructor no longer starts PortAudio; it starts on
//               first need (PortAudioLibrary::ensureStarted), and the older
//               drivers are listed from the start only for a saved choice on
//               them. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-12: retain a TX input choice migrated during the setter's first
//               device setup, including its supervisor and GUI projection.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-12: writeRemotePlayback() passes the bus's clock matcher a
//               packet's timing (MatcherPacketTiming), where it passed
//               only whether the packet had waited for room (R-AUD-15).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-16: an engine uses the application's shared capture
//               supervisor when one is set (setSharedCaptureSupervisor(),
//               the Mac's standing helper) and leaves it running when it
//               goes.  J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-10-26: CW transmit, the computer sidetone (R-CW-39, D15):
//               produceCwSidetone fills the transmit monitor slot from
//               drainMixes while it runs. J.J. Boyd (KG4VCF), AI-assisted
//               via Claude Code.
// =================================================================

#include "AudioEngine.h"
#include <QDateTime>
#include "audio/PlaybackFeed.h"
#include "core/settings/SettingsScope.h"

#include "AppSettings.h"
#include "LogCategories.h"
#include "WdspEngine.h"       // rxChannel(0) lookup
#include "audio/AsioBackend.h"
#include "audio/AudioDeviceCatalog.h"
#include "audio/AudioDeviceMatching.h"
#include "audio/AudioStreamSupervisor.h"
#include "audio/PortAudioLibrary.h"
#include "audio/CaptureAudioBus.h"
#include "audio/DeviceRateMatcher.h"
#include "audio/PortAudioBus.h"
#include "../models/RadioModel.h"
#include "../models/SliceModel.h"

#ifdef Q_OS_MAC
#include "audio/CoreAudioHalBus.h"
#endif
#ifdef Q_OS_LINUX
#include "audio/LinuxPipeBus.h"
#endif
#if defined(Q_OS_LINUX) && defined(NEREUS_HAVE_PIPEWIRE)
#include "core/audio/AsioBackend.h"
#include "core/audio/PipeWireBus.h"
#include "core/audio/PipeWireThreadLoop.h"
#endif

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

#include <portaudio.h>

#include <algorithm>
#include <cmath>
#include <bit>
#include <array>
#include <thread>
#include <vector>

#ifdef HAVE_WDSP
extern "C" {
// WDSP's float resampler, for the transmit monitor (txMonitorBlockReady).
// The void*-opaque FV wrappers live in resample.c:347-372 and are not
// declared in resample.h; same forward declarations as TxChannel.cpp and
// TciServer.cpp.
void* create_resampleFV(int in_rate, int out_rate);
void  xresampleFV(float* input, float* output, int numsamps, int* outsamps, void* ptr);
void  destroy_resampleFV(void* ptr);
}
#endif

namespace NereusSDR {

namespace {

// Translate a NereusSDR AudioDeviceConfig into the IAudioBus AudioFormat
// contract. Float32 stereo is the canonical DSP format; channels is kept
// cfg-overridable but the single live path is stereo today.
AudioFormat toAudioFormat(const AudioDeviceConfig& cfg)
{
    AudioFormat f;
    f.sampleRate = cfg.sampleRate;
    f.channels   = cfg.channels;
    f.sample     = AudioFormat::Sample::Float32;
    return f;
}

// R-R3-21: process-wide Pa_Initialize / Pa_Terminate calls by any
// AudioEngine, read by the test seam below.

// Native audio plan Task 7: the settings prefix of each role.
QString rolePrefix(AudioRole role)
{
    switch (role) {
    case AudioRole::Speakers: return QStringLiteral("audio/Speakers");
    case AudioRole::Headphones: return QStringLiteral("audio/Headphones");
    case AudioRole::TxInput: return QStringLiteral("audio/TxInput");
    case AudioRole::Vax1: return QStringLiteral("audio/Vax1");
    case AudioRole::Vax2: return QStringLiteral("audio/Vax2");
    case AudioRole::Vax3: return QStringLiteral("audio/Vax3");
    case AudioRole::Vax4: return QStringLiteral("audio/Vax4");
    }
    return {};
}

// R-AUD-20, R-AUD-21: after the driver's reset the session runs at the
// driver's new buffer size and rate; they are saved as the ASIO size and
// rate, and for each role on the driver, so the next open asks for them
// rather than the old ones.  Any other state saves nothing.
void saveAsioResetSize(const CaptureProtocol::AsioState& state, const QList<AudioRole>& users)
{
    if (state.state != CaptureProtocol::AsioStateKind::Restarted
        || state.detail != QLatin1String(CaptureProtocol::kAsioResetDetail)
        || state.bufferFrames <= 0 || state.rate <= 0.0) {
        return;
    }
    AppSettings& s = AppSettings::instance();
    s.setValue(QStringLiteral("audio/Asio/BufferFrames"), QString::number(state.bufferFrames));
    s.setValue(QStringLiteral("audio/Asio/SampleRate"), QString::number(state.rate));
    for (const AudioRole role : users) {
        s.setValue(rolePrefix(role) + QStringLiteral("/BufferSamples"),
                   QString::number(state.bufferFrames));
        s.setValue(rolePrefix(role) + QStringLiteral("/SampleRate"),
                   QString::number(static_cast<int>(std::lround(state.rate))));
    }
}

std::size_t roleIndex(AudioRole role)
{
    return static_cast<std::size_t>(role);
}

// VAX 1..4 for a VAX role, 0 otherwise.
int vaxChannelOf(AudioRole role)
{
    switch (role) {
    case AudioRole::Vax1: return 1;
    case AudioRole::Vax2: return 2;
    case AudioRole::Vax3: return 3;
    case AudioRole::Vax4: return 4;
    default: return 0;
    }
}

[[maybe_unused]] AudioRole vaxRole(int channel)
{
    switch (channel) {
    case 2: return AudioRole::Vax2;
    case 3: return AudioRole::Vax3;
    case 4: return AudioRole::Vax4;
    default: return AudioRole::Vax1;
    }
}

} // namespace

#ifdef NEREUS_BUILD_TESTS
int AudioEngine::paInitializeCallsForTest()
{
    return PortAudioLibrary::initializeCalls();
}

int AudioEngine::paTerminateCallsForTest()
{
    return PortAudioLibrary::terminateCalls();
}
#endif

namespace {
bool& startupEnumerationDeferred()
{
    static bool deferred = false;
    return deferred;
}
} // namespace

AudioEngine::AudioEngine(QObject* parent)
    : QObject(parent)
{
    auto* diagnosticTimer = new QTimer(this);
    diagnosticTimer->setInterval(2000);
    connect(diagnosticTimer, &QTimer::timeout, this, &AudioEngine::logRxAudioDiagnostics);
    if (m_rxDiagnosticsEnabled) { diagnosticTimer->start(); }
    m_rxTuningDiagnosticTimer = new QTimer(this);
    m_rxTuningDiagnosticTimer->setSingleShot(true);
    m_rxTuningDiagnosticTimer->setInterval(250);
    connect(m_rxTuningDiagnosticTimer, &QTimer::timeout,
            this, &AudioEngine::logRxAudioDiagnostics);

    // R-R3-45 fix wave: the mix scratch rxBlockReady uses, sized here and
    // grown only by ensureMixScratchFrames(), never on the DSP thread.
    m_mixScratch.assign(static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    m_hpMixScratch.assign(static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    m_programScratch.assign(static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    m_radioOutScratch.assign(static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    m_everySliceScratch.assign(static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    m_avMixScratch.assign(static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    m_vaxScratch.assign(static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    m_rxLevelerScratch.assign(static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    // CW transmit (R-CW-39): the computer sidetone renders at the mix
    // rate. From Thetis cmaster.c:235-250 [v2.10.3.15]: the raised-cosine
    // edge of 0.005 s that create_sidetone is given.
    m_cwSidetoneScratch.assign(static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    m_cwSidetone.setEdge(CwSidetone::kRaisedCosineEdge, CwSidetone::kDefaultEdgeSeconds);
    m_cwSidetone.configure(kMasterMixSampleRateHz, kMixScratchMinFrames);
    // 2026.11.29: unity until an RX panel guard writes a trim.
    for (auto& gain : m_sliceGuardGain) {
        gain.store(1.0f, std::memory_order_relaxed);
    }
    for (int k = 0; k < kMaxOwnerMixes; ++k) {
        m_ownerSpeakersScratch[static_cast<size_t>(k)].assign(
            static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
        m_ownerHeadphonesScratch[static_cast<size_t>(k)].assign(
            static_cast<size_t>(kMixScratchMinFrames) * 2, 0.0f);
    }
    m_mixScratchFrames.store(kMixScratchMinFrames, std::memory_order_seq_cst);

    // Native audio plan Task 17: a role's new choice may change who is on
    // the ASIO driver (asioStatusChanged for the Setup cards).
    connect(this, &AudioEngine::speakersConfigChanged, this, [this]() { noteAsioStatusMaybeChanged(); });
    connect(this, &AudioEngine::headphonesConfigChanged, this, [this]() { noteAsioStatusMaybeChanged(); });
    connect(this, &AudioEngine::headphonesEnabledChanged, this, [this]() { noteAsioStatusMaybeChanged(); });
    connect(this, &AudioEngine::txInputConfigChanged, this, [this]() { noteAsioStatusMaybeChanged(); });
    connect(this, &AudioEngine::vaxConfigChanged, this, [this]() { noteAsioStatusMaybeChanged(); });
    // Native audio plan Task 7: roleStatusChanged may be queued.
    qRegisterMetaType<NereusSDR::AudioRole>();
    qRegisterMetaType<NereusSDR::AudioRoleStatus>();
#if defined(Q_OS_LINUX)
    // Cache the Linux audio backend detection result up front so Task 14's
    // dispatch (PipeWireBus vs. LinuxPipeBus pactl path) has a stable
    // answer by the time start() runs. Log only — no signal emission at
    // ctor time (nothing is listening yet; rescanLinuxBackend() is the
    // live-change path).
    m_linuxBackend = detectLinuxBackend();
    qCInfo(lcAudio) << "Linux audio backend detected:"
                    << toString(m_linuxBackend);
#  if defined(NEREUS_HAVE_PIPEWIRE)
    if (m_linuxBackend == LinuxAudioBackend::PipeWire) {
        m_pwLoop = std::make_unique<PipeWireThreadLoop>();
        if (!m_pwLoop->connect()) {
            qCWarning(lcAudio) << "PipeWire connect failed — falling back to Pactl detection";
            m_pwLoop.reset();
            m_linuxBackend = LinuxAudioBackend::Pactl;
            // No linuxBackendChanged emit here — ctor runs before any subscriber
            // (UI / SetupDialog) has been wired. rescanLinuxBackend() emits on
            // the same condition because by then subscribers exist.
        }
    }
#  endif
#endif

    // PortAudio starts on first need, never here.  Pa_Initialize walks
    // every audio device, on this thread, before the window shows: many
    // seconds on a system that is slow to list them (macOS 27 while Voice
    // Isolation is re-applied), for a library the Mac's engine never uses
    // and that Windows and Linux use only for the older drivers.  The
    // first need starts it (PortAudioLibrary::ensureStarted): a stream on
    // the older drivers, or their device list.  Until then the static
    // PortAudioBus enumeration helpers (hostApis / outputDevicesFor /
    // inputDevicesFor) list nothing.
    //
    // R-R3-21: a test run never initialises PortAudio. On Linux its ALSA
    // host API opens every PCM to probe it, and on macOS it walks
    // CoreAudio, so the device guard in makeBus alone still let a test
    // touch the real audio devices. The device layer counts as ready
    // anyway, so the device paths still reach makeBus, which hands out the
    // test's fake devices or nothing (see setDeviceBusFactoryForTest).
    m_deviceLayerReady = true;
    // This engine may come to need PortAudio; the last engine to go gives
    // it back (the destructor).
    PortAudioLibrary::addUser();

    // Pre-register the TX-monitor mixer slot so txMonitorBlockReady's
    // accumulate() call finds the entry without a main-thread insert/rehash
    // race. Initial gain matches m_txMonitorVolume default (0.5f); updated
    // atomically by setTxMonitorVolume via setSliceGain.
    // Plan: 3M-1b E.3. Pre-code review §4.3.
    m_masterMix.setSliceGain(kTxMonitorSlotId, m_txMonitorVolume.load(std::memory_order_relaxed), 0.0f);

    // The monitor only feeds during MOX, so it must never join the
    // mixer's readiness barrier: an intermittent member would stall the
    // drain for kStallTolerance periods on every TX transition.
    m_masterMix.setSliceOpportunistic(kTxMonitorSlotId, true);

    // Recording player (imported feature): the playback slots, registered here
    // for the same reason as the monitor's (no insert once the DSP thread
    // reads the map). Each reaches only the speakers sum that names it, and
    // never the anti-VOX mixer.
    m_masterMix.setSliceGain(kLocalPlaybackSlotId, 1.0f, 0.0f);
    m_masterMix.setPlaybackSlot(kLocalPlaybackSlotId, true);
    for (int k = 0; k < kMaxOwnerMixes; ++k) {
        m_masterMix.setSliceGain(ownerPlaybackSlotId(k), 1.0f, 0.0f);
        m_masterMix.setPlaybackSlot(ownerPlaybackSlotId(k), true);
    }

    // kTxMonitorSlotId is registered with m_masterMix and ONLY with
    // m_masterMix. Upstream hands the speakers mixer RX1 + RX1S + RX2 + MON
    // and the anti-VOX mixer RX1 + RX1S + RX2 on the very next line
    // (console.cs:27650-27651 [v2.10.3.15]). Monitor audio suppressing the
    // operator's own VOX would be feedback by definition, and an
    // unregistered id is dropped by MasterMixer::accumulate, so leaving it
    // out here is the whole enforcement.

    // No fade on the anti-VOX reference. Thetis creates this mixer with
    // 0.000 on all four slew parameters (cmaster.c:159-175 [v2.10.3.15]),
    // unlike the RX mixer's 0.010 (cmaster.c:297-313 [v2.10.3.15]), because
    // DEXP needs an amplitude-faithful reference from the first sample
    // after a transition. A faded reference under-reports the audio the
    // operator is actually hearing for the length of the fade, and
    //   asig = avsig - antivox_gain * antivox_level   (dexp.c:313-316)
    // then cancels too little: a false VOX trigger, meaning unintended
    // transmit, in exactly the window a transition opens.
    //
    // The per-slice anti-click ramp (kDefaultRampFrames, 5 ms) is left
    // alone. It is ours rather than upstream's, it only bites on a slice's
    // very first block after a join, and DEXP's hang time keeps the state
    // machine out of DEXP_LOW, where antivox_level is recomputed
    // (dexp.c:288 [v2.10.3.15]), for far longer than 5 ms after an unkey.
    m_antiVoxMix.setSlewUpFrames(0);

    // R-R3-36: the PC microphone is captured by the supervised helper
    // process, and only while someone holds a capture demand. Creating the
    // supervisor applies the persisted selection without opening anything.
    m_txInputConfig =
        AudioDeviceConfig::loadFromSettings(QStringLiteral("audio/TxInput"));

    // R-R3-45: the headphones selection, opened by start() when enabled.
    m_headphonesConfig =
        AudioDeviceConfig::loadFromSettings(QStringLiteral("audio/Headphones"));
    m_headphonesEnabled = AppSettings::instance()
        .value(QStringLiteral("audio/Headphones/Enabled"), QStringLiteral("False"))
        .toString() == QStringLiteral("True");
    // R-R3-45: where MON plays. Speakers unless the operator chose the
    // headphones; this computer's setting, like the device choices.
    m_txMonitorToHeadphones.store(
        AppSettings::instance()
            .value(QStringLiteral("audio/TxMonitor/Output"), QStringLiteral("Speakers"))
            .toString() == QStringLiteral("Headphones"),
        std::memory_order_release);
    // The supervisor needs an application object: its I/O thread runs an
    // event loop and its status reaches this thread through queued calls.
    // Every process that captures has one; an engine built without one
    // (application-less unit tests) has no capture input, exactly like an
    // engine whose capture never became Ready.
    if (QCoreApplication::instance() != nullptr) {
        // 2026-10-16: on the Mac the application's standing helper serves
        // every engine (CaptureStandby); a failure the last window saw is
        // not this one's, as a supervisor of its own would start Closed.
        if (CaptureSupervisor* const shared = sharedCaptureSupervisor().data()) {
            attachCaptureSupervisor(shared);
            if (shared->status().state == CaptureSupervisor::Status::State::Failed
                && !shared->hasDemand()) {
                shared->retry();
            }
        } else {
            installCaptureSupervisor({});
        }
    }

    // (Phase 3M-1c bench-fix-A added an m_micPumpTimer here that drove
    //  pullTxMic at 5 ms cadence to keep the D.1 720-sample accumulator
    //  ticking after the E.1 push-slot refactor dropped TxChannel's
    //  QTimer.  The TX pump architecture redesign (2026-04-29) deleted
    //  both the timer and the accumulator.  TX pump now lives in
    //  src/core/TxWorkerThread.{h,cpp}, which calls pullTxMic directly.)
}

AudioEngine::~AudioEngine()
{
    // FORWARD CONTRACT #1: stop() drops every IAudioBus member explicitly
    // here, while m_pwLoop is still alive. Implicit member-teardown order
    // (m_pwLoop declared LAST → destroyed LAST) is the second line of defense.
    // See AudioEngine.h §"FORWARD CONTRACT #1 — DECLARED LAST".
    stop();
    // The ASIO backend's link calls into this engine; it goes first.
    if (AsioBackend* const asio = asioBackend()) {
        asio->setHelperLink({});
    }
    m_asioLease.release();
    // Bounded (stop deadline plus slack); kills a helper that ignores Stop.
    if (m_ownedCaptureSupervisor) {
        m_ownedCaptureSupervisor->shutdown();
    } else if (m_captureSupervisor) {
        // 2026-10-16: the shared supervisor and its helper stay for the
        // next engine; only this engine's uses of it end.
        if (m_delayProbeEnabled.load(std::memory_order_acquire)) {
            m_captureSupervisor->setProbeEnabled(false);
        }
        m_delayProbeLease.release();
        disconnect(m_captureSupervisor, nullptr, this, nullptr);
    }
    // Pa_Terminate when this was the last engine and PortAudio was started.
    PortAudioLibrary::removeUser();
#ifdef HAVE_WDSP
    // The transmit thread built it and has stopped by now: the transmit
    // channel that feeds txMonitorBlockReady goes before this engine does.
    if (m_txMonitorResampler != nullptr) {
        destroy_resampleFV(m_txMonitorResampler);
        m_txMonitorResampler = nullptr;
    }
#endif
}

void AudioEngine::setRadioModel(RadioModel* radio)
{
    m_radio = radio;
}

// R-R3-49: one word per slice id, so a block reads a slice's whole view in
// one lock-free load and never sees half of one publish. Slice control plan
// Task 6: 64 bits now, the AF level's float bits in the high half.
namespace {
constexpr quint64 kViewPresent = 1u << 0;
constexpr quint64 kViewMuted = 1u << 1;
constexpr quint64 kViewHeadphones = 1u << 2;
constexpr int kViewVaxShift = 3;
constexpr quint64 kViewVaxMask = 0x7u;
constexpr int kViewAfShift = 32;
static_assert(std::atomic<quint64>::is_always_lock_free,
              "the audio thread reads the slice view without a lock");
}  // namespace

void AudioEngine::setSliceAudioView(int sliceId, const SliceAudioView& view) noexcept
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return;
    }
    quint64 word = 0;
    if (view.present) {
        const int vax = (view.vaxChannel >= 1 && view.vaxChannel <= 4) ? view.vaxChannel : 0;
        // NaN reads as 0 (std::clamp would pass it through).
        const float af = view.afGain >= 0.0f ? std::min(view.afGain, 1.0f) : 0.0f;
        word = kViewPresent | (view.muted ? kViewMuted : 0u)
            | (view.headphones ? kViewHeadphones : 0u)
            | (static_cast<quint64>(vax) << kViewVaxShift)
            | (static_cast<quint64>(std::bit_cast<quint32>(af)) << kViewAfShift);
    }
    m_sliceAudioViews[static_cast<size_t>(sliceId)].store(word, std::memory_order_release);
}

AudioEngine::SliceAudioView AudioEngine::sliceAudioView(int sliceId) const noexcept
{
    SliceAudioView view;
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return view;
    }
    const quint64 word =
        m_sliceAudioViews[static_cast<size_t>(sliceId)].load(std::memory_order_acquire);
    view.present = (word & kViewPresent) != 0;
    view.muted = (word & kViewMuted) != 0;
    view.headphones = (word & kViewHeadphones) != 0;
    view.vaxChannel = static_cast<int>((word >> kViewVaxShift) & kViewVaxMask);
    view.afGain = view.present
        ? std::bit_cast<float>(static_cast<quint32>(word >> kViewAfShift))
        : 1.0f;
    return view;
}

void AudioEngine::setSliceRxLeveler(int sliceId, const RxLevelerParams& params) noexcept
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return;
    }
    m_sliceRxLevelerBand[static_cast<size_t>(sliceId)].store(params.packBand(),
                                                             std::memory_order_release);
    m_sliceRxLeveler[static_cast<size_t>(sliceId)].store(params.pack(),
                                                         std::memory_order_release);
}

double AudioEngine::sliceRxLevelerGainDb(int sliceId) const noexcept
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return 0.0;
    }
    return m_rxLevelers[static_cast<size_t>(sliceId)].gainDb();
}

RxLevelerParams AudioEngine::sliceRxLeveler(int sliceId) const noexcept
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return RxLevelerParams{};
    }
    RxLevelerParams p = RxLevelerParams::unpack(
        m_sliceRxLeveler[static_cast<size_t>(sliceId)].load(std::memory_order_acquire));
    RxLevelerParams::unpackBand(
        m_sliceRxLevelerBand[static_cast<size_t>(sliceId)].load(std::memory_order_acquire), p);
    return p;
}

#if defined(Q_OS_LINUX)
void AudioEngine::rescanLinuxBackend()
{
    const auto previous = m_linuxBackend;
    m_linuxBackend = detectLinuxBackend();
    if (m_linuxBackend == previous) { return; }

    qCInfo(lcAudio) << "Linux audio backend changed:"
                    << toString(previous) << "→"
                    << toString(m_linuxBackend);

#  if defined(NEREUS_HAVE_PIPEWIRE)
    // Transitioning TO PipeWire (None/Pactl → PipeWire): create m_pwLoop.
    // On connect failure revert m_linuxBackend rather than emitting a
    // phantom-PipeWire signal with no backing loop.
    if (m_linuxBackend == LinuxAudioBackend::PipeWire && !m_pwLoop) {
        m_pwLoop = std::make_unique<PipeWireThreadLoop>();
        if (!m_pwLoop->connect()) {
            qCWarning(lcAudio) << "PipeWire connect failed during rescan — reverting to"
                               << toString(previous);
            m_pwLoop.reset();
            m_linuxBackend = previous;
            return;  // skip the linuxBackendChanged emit
        }
    }
    // NOTE: transitioning AWAY from PipeWire (PipeWire → Pactl/None)
    // requires bus teardown first per Forward Contract #1 (PipeWireThreadLoop.cpp
    // §"FORWARD CONTRACT #1"). Buses in m_vaxBus[N] and m_vaxTxBus may be
    // PipeWire-backed; destroying m_pwLoop while they're alive crashes on
    // m_loop->lock(). For now, app restart is the supported recovery path
    // for the PipeWire daemon dying mid-session. A future task will add
    // graceful downgrade with proper bus teardown.
#  endif

    emit linuxBackendChanged(previous, m_linuxBackend);
}
#endif

void AudioEngine::preregisterSlices(int count)
{
    // Slice A always exists, so a caller that has no radio (unit tests, a
    // disconnected engine) still gets id 0 — this is the behaviour the
    // former slice-0-only pre-registration had.
    const int wanted = std::max(1, count);
    for (int id = m_preregisteredSlices; id < wanted; ++id) {
        // Unity gain, centre pan: identical to the slice-0 registration
        // this generalises, so slice A behaviour is unchanged and the
        // extra ids are inert until a slice actually binds to them.
        m_masterMix.setSliceGain(id, 1.0f, 0.0f);

        // Same slots on the anti-VOX instance, registered here for the same
        // reason: accumulate() drops ids it has no entry for, and the map
        // must not be mutated once the DSP thread is reading it lock-free.
        // Unity gain rather than the operator's per-slice volume, because
        // the reference is the receiver audio itself: upstream feeds
        // pcm->rcvr[rx].audio[j] to both mixers unmodified and lets each
        // apply its own (cmaster.c:370-372 [v2.10.3.15]).
        m_antiVoxMix.setSliceGain(id, 1.0f, 0.0f);
    }
    if (wanted > m_preregisteredSlices) {
        m_preregisteredSlices = wanted;
    }
}

void AudioEngine::setSliceTuneMuted(int sliceId, bool muted)
{
    // The mixer's mute is a ramp target, so short tune mutes fade rather
    // than click. The slice map is stable while audio streams.
    m_masterMix.setSliceTuneMuted(sliceId, muted);
}

void AudioEngine::setSliceStreaming(int sliceId, bool streaming)
{
    if (!streaming) {
        // Close first so no new audio callback can enter behind the
        // invalidation and escape the acknowledgment wait below.
        m_mixAdmissionClosed.store(true, std::memory_order_seq_cst);
    }

    m_masterMix.setSliceStreaming(sliceId, streaming);

    // Membership mirrors the speakers mixer, and every membership change in
    // the engine funnels through here so the two cannot drift apart.
    //
    // Mandatory rather than stylistic. setMoxState withdraws the gated slice
    // for the length of a transmission, and neither barrier has a timeout
    // that would give up on a member (MasterMixer.h, divergence 3). A slice
    // left enrolled here would wedge the anti-VOX mix for the whole over,
    // leaving DEXP with a stale antivox_level exactly when the operator is
    // keyed up.
    //
    // Upstream keeps the pair in step the same way: the two mixers are
    // driven by adjacent SetAAudioMixStates / SetAntiVOXSourceStates calls
    // on every transition (console.cs:27650-27651 [v2.10.3.15]).
    m_antiVoxMix.setSliceStreaming(sliceId, streaming);

    // R-R3-44 (fix wave): the VAX channel mixes wait on their slices the
    // same way, so a withdrawn slice must leave its channel's mix too, or a
    // channel it shares would stop for the whole withdrawal.
    m_vaxMix.setSliceStreaming(sliceId, streaming);

#ifdef NEREUS_BUILD_TESTS
    if (!streaming && m_withdrawalPublishedHookForTest) {
        m_withdrawalPublishedHookForTest();
    }
#endif

    if (!streaming) {
        unsigned inFlight =
            m_mixRegionsInFlight.load(std::memory_order_seq_cst);
        while (inFlight != 0) {
            m_mixRegionsInFlight.wait(inFlight,
                                      std::memory_order_seq_cst);
            inFlight =
                m_mixRegionsInFlight.load(std::memory_order_seq_cst);
        }
        m_mixAdmissionClosed.store(false, std::memory_order_seq_cst);
    }
}

void AudioEngine::start()
{
    if (m_running) {
        return;
    }

#ifdef NEREUS_BUILD_TESTS
    if (m_startInitializerForTest) {
        m_startInitializerForTest(*this);
    }
#endif

    // Pre-register every slice id this radio can host with MasterMixer,
    // before any audio-thread accumulate() can race against a main-thread
    // unordered_map insert+rehash on first-block (design-decision D6,
    // plan §Sub-Phase 4 Task 4.1).
    //
    // Only slice 0 was registered until Sub-Epic I connected the
    // multi-slice data plane. MasterMixer::accumulate drops any id it has
    // no entry for, so slices B-E were demodulated by RxDspWorker and then
    // silently discarded here — the "secondary slices produce no audio"
    // bench symptom. Enrolling a slice lazily on its first block is not an
    // option: that is a main-thread insert into a map the DSP thread is
    // already reading lock-free.
    //
    // boardCapabilities() rather than RadioModel::maxSlices(): start() runs
    // from the WDSP-init lambda in connectToRadio, before m_connection is
    // assigned, so the accessor would still report the disconnected default
    // of 1. Same reason the WDSP RX channel pool is sized off caps directly
    // (RadioModel.cpp §"open the WDSP channel pool").
    preregisterSlices(m_radio ? m_radio->boardCapabilities().maxSlices : 1);
    // R-R3-45 fix wave: the mix scratch covers the configured DSP block.
    ensureMixScratchFrames(AppSettings::instance()
                               .value(QStringLiteral("audio/DspBlockSize"), QStringLiteral("0"))
                               .toString().toInt());

    // Native audio plan Task 7: the stream supervisor opens the speakers,
    // the headphones (when enabled) and the PC mic role from their saved
    // choices (R-AUD-02).  Without the device layer, the direct paths.
    if (!ensureAudioDevices()) {
        ensureSpeakersOpen();
        // R-R3-45: the headphones output opens at startup too, when Setup,
        // Audio, Devices has it enabled (audio/Headphones/Enabled). Before this
        // it opened only on a Devices card change and nothing ever fed it.
        if (m_headphonesEnabled
            && !(m_headphonesBus && m_headphonesBus->isOpen())) {
            reopenHeadphones();
        }
    }
    // R-R3-36: no TX input is opened here. PC microphone capture starts only
    // when RadioModel (local session with PC mic selected) or Test Mic
    // acquires a capture demand, and it never blocks this call.

    // Sub-Phase 8.5: eagerly construct platform-native VAX RX buses + the
    // VAX TX virtual bus on macOS / Linux so coreaudiod / pactl publish the
    // virtual devices the moment audio is running. Each slot opens
    // independently — a single failure (e.g. HAL plugin not installed,
    // pactl missing) logs a warning, leaves the slot null, and the
    // rxBlockReady tee silently skips that channel.
    //
    // On Windows m_vaxBus / m_vaxTxBus stay null here.
    // TODO(sub-phase-9-byo): wire user-picked virtual cables via
    // setVaxConfig() once the Setup → Audio → VAX BYO UI lands.
    //
    // R-R3-44: the loop moved into openVaxOutputSlots(), which a remote
    // window reaches through openVaxOutputs(); on nereusd
    // (vaxOutputsAllowed() false) it opens nothing, and neither is the VAX
    // TX device opened below.
    openVaxOutputSlots();
    if (!m_vaxOutputsAllowed) {
        qCInfo(lcAudio) << "VAX devices are not published on this computer (Core)";
    }

    if (!m_vaxTxBus && m_vaxOutputsAllowed) {
        m_vaxTxBus = makeVaxTxBus();
        if (m_vaxTxBus) {
            qCInfo(lcAudio) << "VAX TX bus opened (eager)"
                            << "[" << m_vaxTxBus->backendName() << "]";
        } else {
            qCWarning(lcAudio) << "VAX TX bus open failed — TX disabled "
                                  "(see preceding LinuxPipeBus / PipeWireBus log)";
        }
        // TODO(phase3M): pull TX audio from m_vaxTxBus when
        // TransmitModel::txOwnerSlot() != MicDirect. The bus is opened
        // here so 3rd-party apps see the virtual TX device immediately;
        // no consumer is wired in this phase.
    }

    m_running = true;

    qCInfo(lcAudio) << "AudioEngine started ("
                    << (m_speakersBus && m_speakersBus->isOpen()
                            ? "speakers bus open"
                            : "speakers bus NOT open")
                    << ")";

    // V-HW-8: --audio-delay-probe turns the probe on once audio runs.
    if (delayProbeRequestedAtStart().load(std::memory_order_acquire)) {
        setDelayProbeEnabled(true);
    }
}

void AudioEngine::stop()
{
    // V-HW-8: the probe ends with the audio it measures.
    setDelayProbeEnabled(false);

    // Native audio plan Task 7: the supervisor and the catalogue end
    // before the buses they opened; the next start() builds them again.
    tearDownAudioDevices();

    // Close every owned bus unconditionally — setVaxConfig / setHeadphonesConfig
    // etc. may populate bus slots even when start() was never called (test
    // paths, SetupDialog preview on a freshly constructed engine). If we only
    // reset buses when m_running is true the implicit member-destructor order
    // tears down m_pwLoop AFTER the bus dtors try to call m_loop->lock(),
    // causing a SEGFAULT on Linux/PipeWire.  unique_ptr::reset() on a null
    // pointer is a no-op, so resetting unpopulated slots is always safe.
    //
    // LinuxPipeBus::close() invokes QProcess to drive `pactl unload-module`,
    // which requires a running event loop on the calling thread; AudioEngine
    // is parented to the main (GUI) thread by RadioModel so stop() always
    // runs there. The same contract covers the destructor path (~unique_ptr
    // → ~LinuxPipeBus → close()). The CoreAudioHalBus / PortAudioBus dtors
    // have no main-thread requirement.
    {
        std::lock_guard<std::mutex> lock(m_speakersBusMutex);
        m_remotePlayback = false;
        m_speakersBus.reset();
    }
    {
        std::lock_guard<std::mutex> lock(m_headphonesBusMutex);
        m_remoteHeadphonesPlayback = false;
        m_headphonesBus.reset();
        configureHeadphonesConverter();
    }
    publishHeadphonesAvailable();
    // Drops only a test-injected TX input. The capture supervisor and its
    // reader outlive stop(): the TX worker may still be reading it until
    // RadioModel has stopped the worker and released its demand (R-R3-36).
    m_txInputBus.reset();
    // Reset VAX TX before iterating m_vaxBus so the close ordering is
    // TX-first then RX-1..4 — symmetric with the start() construction
    // order (RX-1..4 then TX) inverted on teardown, and lets a future
    // TX-poll consumer release any reference to the TX bus before the
    // RX taps come down.
    m_vaxTxBus.reset();
    for (int idx = 0; idx < 4; ++idx) {
        bool wasOpen = false;
        {
            std::lock_guard<std::mutex> lock(m_vaxBusMutex[idx]);
            wasOpen = m_vaxBus[idx] && m_vaxBus[idx]->isOpen();
            m_vaxBus[idx].reset();
        }
        // R-R3-21: an output that was open is closed; announced once the
        // bus lock is released.
        if (wasOpen) { emit vaxBusOpenChanged(idx + 1); }
    }

    if (!m_running) {
        return;
    }
    m_running = false;
    qCInfo(lcAudio) << "AudioEngine stopped";
}

// ---------------------------------------------------------------------------
// pauseInput / resumeInput / reinitForSampleRate — Task 1.6
//
// Coordination hooks for the sample-rate live-apply coordinator in RadioModel.
//
// In the current architecture AudioEngine is driven purely passively:
// RxDspWorker calls rxBlockReady() from the DSP thread; AudioEngine does not
// have its own pump timer.  Quiescing audio during a rate change is therefore
// accomplished by stopping the I/Q feed into the DSP worker (done by
// RadioModel::setSampleRateLive before calling rebuild), not by stopping
// AudioEngine itself.
//
// pauseInput() and resumeInput() are coordination markers — they log the
// transition and are the natural extension point for future implementations
// that require an explicit bus close/reopen (e.g. PipeWire rate negotiation
// on a rate-constrained device).
//
// reinitForSampleRate() records the new wire rate for diagnostics and is
// the extension point for VAX-rate tracking in Phase 3M.  WDSP always
// delivers 64-sample / 48 kHz audio blocks to AudioEngine regardless of
// the wire rate, so the speakers bus does NOT need to be closed and reopened.
// ---------------------------------------------------------------------------
void AudioEngine::pauseInput()
{
    qCDebug(lcAudio) << "AudioEngine: pauseInput (sample-rate live-apply quiesce)";
    // Hook: future active-drain implementations (PipeWire, PortAudio restart)
    // go here.  For now the caller (RadioModel::setSampleRateLive) stops the
    // DSP worker feed before calling this; the bus drains naturally via the
    // absence of rxBlockReady() calls.
}

void AudioEngine::resumeInput()
{
    qCDebug(lcAudio) << "AudioEngine: resumeInput (sample-rate live-apply resume)";
    // Hook: counterpart to pauseInput(). Future active-drain implementations
    // re-open the bus here.  Current architecture: DSP worker resumes feeding
    // after RadioModel::setSampleRateLive reconnects the I/Q signal.
}

void AudioEngine::reinitForSampleRate(int newWireRateHz)
{
    // WDSP decimates input_rate → 48 kHz and always delivers 64-sample
    // blocks to AudioEngine.  The speakers bus frame-size is set at open
    // time and does not need to change when the wire rate changes.
    // This method is a forward-compatibility hook for VAX rate tracking
    // and PipeWire per-stream rate negotiation (Phase 3M).
    qCDebug(lcAudio) << "AudioEngine: reinitForSampleRate" << newWireRateHz
                     << "Hz (note: WDSP output remains 64 samples @ 48 kHz; "
                        "bus does not need to be reopened)";
}

std::unique_ptr<IAudioBus> AudioEngine::makeBus(const AudioDeviceConfig& cfg,
                                                bool capture,
                                                bool* inUse,
                                                std::optional<AudioRole> role,
                                                std::function<void(const AudioStreamEvent&)> eventSink)
{
    if (inUse != nullptr) {
        *inUse = false;
    }
    // PortAudio path — used for speakers / mic / Windows-BYO VAX devices.
    // Platform-native VAX RX/TX virtual buses use makeVaxBus() /
    // makeVaxTxBus() (Sub-Phase 8.5).
#ifdef NEREUS_BUILD_TESTS
    // Fix wave follow-up: a test never opens this computer's real devices.
    if (m_deviceBusFactoryForTest) {
        std::unique_ptr<IAudioBus> fake = m_deviceBusFactoryForTest(cfg, capture);
        if (fake && eventSink) {
            fake->setStreamEventSink(std::move(eventSink));
        }
        if (!fake || !fake->open(toAudioFormat(cfg))) {
            return nullptr;
        }
        return fake;
    }
    // Native audio plan Task 7: a test's injected engine backends supply
    // its output devices; the capture path never opens one here.
    if (QStandardPaths::isTestModeEnabled() && (capture || !m_backendsInjectedForTest)) {
        qCInfo(lcAudio) << "Audio device not opened: test run with no test devices";
        return nullptr;
    }
#endif
    // Native audio plan Task 7 (R-AUD-02): an output opens through the
    // engine backend for the config's engine.  A config with no engine
    // (only before the migration) is PortAudio, as before.
    if (!capture && !m_backends.empty()) {
        const AudioEngineKind engine = cfg.engine.value_or(AudioEngineKind::PortAudio);
        const AudioBackendId backendId = audioBackendFor(engine);
        IAudioEngineBackend* backend = nullptr;
        for (const std::shared_ptr<IAudioEngineBackend>& candidate : m_backends) {
            if (candidate && candidate->id() == backendId) {
                backend = candidate.get();
                break;
            }
        }
        if (backend != nullptr) {
            AudioStreamRequest request;
            request.direction = AudioDeviceDirection::Output;
            request.deviceId = (!cfg.deviceId.isEmpty() && !cfg.isNone()) ? cfg.deviceId
                                                                          : cfg.deviceName;
            request.hostApi = cfg.driverApi;
            // A host API saved by its PortAudio index names an older
            // driver: reading its name is a first need of PortAudio.
            if (request.hostApi.isEmpty() && cfg.hostApiIndex >= 0
                && engine == AudioEngineKind::PortAudio && PortAudioLibrary::ensureStarted()) {
                for (const PortAudioBus::HostApiInfo& api : PortAudioBus::hostApis()) {
                    if (api.index == cfg.hostApiIndex) {
                        request.hostApi = api.name;
                        break;
                    }
                }
            }
            request.pair.firstChannel = std::max(1, cfg.firstChannel);
            request.pair.channelCount = std::clamp(cfg.channels, 1, 2);
            request.sampleRate = cfg.sampleRate;
            // R-AUD-16: Windows audio, shared runs at the engine's smallest
            // period (0); the other engines keep the saved buffer size.
            request.bufferFrames = engine == AudioEngineKind::WindowsShared
                                       ? 0
                                       : std::max(0, cfg.bufferSamples);
            request.delayMs = std::max(0, cfg.delayMs);
            request.exclusive = engine == AudioEngineKind::WindowsExclusive
                                || (engine == AudioEngineKind::PortAudio && cfg.exclusiveMode);
            request.role = role;   // Task 17: the helper's ASIO use names it
            std::unique_ptr<IAudioBus> bus = backend->createOutput(request);
            if (!bus) {
                qCWarning(lcAudio) << "Audio output not created on" << audioEngineLabel(engine);
                return nullptr;
            }
            // Before open(): a device lost from the moment the bus watches
            // it reaches the sink (most buses drop an event with no sink).
            if (eventSink) {
                bus->setStreamEventSink(std::move(eventSink));
            }
            if (!bus->open(toAudioFormat(cfg))) {
                qCWarning(lcAudio) << "IAudioBus open failed:" << bus->errorString();
                if (inUse != nullptr) {
                    *inUse = bus->openRefusedInUse();
                }
                return nullptr;
            }
            return bus;
        }
        if (engine != AudioEngineKind::PortAudio) {
            qCWarning(lcAudio) << "Audio output not opened:" << audioEngineLabel(engine)
                               << "is not available here";
            return nullptr;
        }
    }
    auto bus = std::make_unique<PortAudioBus>();
    if (eventSink) {
        bus->setStreamEventSink(std::move(eventSink));
    }
    PortAudioConfig pcfg;
    pcfg.direction     = capture ? AudioDirection::Input
                                 : AudioDirection::Output;
    pcfg.hostApiIndex  = cfg.hostApiIndex;
    pcfg.deviceName    = cfg.deviceName;
    pcfg.bufferSamples = cfg.bufferSamples;
    pcfg.exclusiveMode = cfg.exclusiveMode;
    bus->setConfig(pcfg);

    const AudioFormat fmt = toAudioFormat(cfg);
    if (!bus->open(fmt)) {
        qCWarning(lcAudio) << "IAudioBus open failed:" << bus->errorString();
        return nullptr;
    }
    return bus;
}

std::unique_ptr<IAudioBus> AudioEngine::makeVaxBus(int channel)
{
    // Sub-Phase 8.5: platform-native VAX RX virtual bus. Format is fixed at
    // 48 kHz stereo float32 — this is the contract both CoreAudioHalBus and
    // LinuxPipeBus enforce in open(), and it matches the spec §8.1 wire
    // format the HAL plugin / pactl source expose to consumer apps.
    if (channel < 1 || channel > 4 || !m_vaxOutputsAllowed) {
        return nullptr;
    }
#ifdef NEREUS_BUILD_TESTS
    if (m_vaxBusFactoryForTest) {
        return m_vaxBusFactoryForTest(channel);
    }
    // Fix wave follow-up: a test run never attaches to this computer's
    // real VAX devices (the macOS ring is shared with any NereusSDR here).
    if (QStandardPaths::isTestModeEnabled()) {
        qCInfo(lcAudio) << "VAX device not opened: test run with no test VAX devices";
        return nullptr;
    }
#endif

    AudioFormat fmt;
    fmt.sampleRate = 48000;
    fmt.channels   = 2;
    fmt.sample     = AudioFormat::Sample::Float32;

#if defined(Q_OS_MAC)
    CoreAudioHalBus::Role role = CoreAudioHalBus::Role::Vax1;
    switch (channel) {
        case 1: role = CoreAudioHalBus::Role::Vax1; break;
        case 2: role = CoreAudioHalBus::Role::Vax2; break;
        case 3: role = CoreAudioHalBus::Role::Vax3; break;
        case 4: role = CoreAudioHalBus::Role::Vax4; break;
    }
    auto bus = std::make_unique<CoreAudioHalBus>(role);
    if (!bus->open(fmt)) {
        qCWarning(lcAudio) << "CoreAudioHalBus open failed for VAX" << channel
                           << ":" << bus->errorString();
        return nullptr;
    }
    return bus;
#elif defined(Q_OS_LINUX)
#  ifdef NEREUS_HAVE_PIPEWIRE
    if (m_linuxBackend == LinuxAudioBackend::PipeWire && m_pwLoop) {
        PipeWireBus::Role role = PipeWireBus::Role::Vax1;
        switch (channel) {
            case 1: role = PipeWireBus::Role::Vax1; break;
            case 2: role = PipeWireBus::Role::Vax2; break;
            case 3: role = PipeWireBus::Role::Vax3; break;
            case 4: role = PipeWireBus::Role::Vax4; break;
        }
        auto bus = std::make_unique<PipeWireBus>(role, m_pwLoop.get());
        if (!bus->open(fmt)) {
            qCWarning(lcAudio) << "PipeWireBus open failed for VAX"
                               << channel << ":" << bus->errorString();
            return nullptr;
        }
        return bus;
    }
#  endif
    // Pactl fallback: existing LinuxPipeBus path — unchanged.
    if (m_linuxBackend == LinuxAudioBackend::Pactl) {
        LinuxPipeBus::Role role = LinuxPipeBus::Role::Vax1;
        switch (channel) {
            case 1: role = LinuxPipeBus::Role::Vax1; break;
            case 2: role = LinuxPipeBus::Role::Vax2; break;
            case 3: role = LinuxPipeBus::Role::Vax3; break;
            case 4: role = LinuxPipeBus::Role::Vax4; break;
        }
        auto bus = std::make_unique<LinuxPipeBus>(role);
        if (!bus->open(fmt)) {
            qCWarning(lcAudio) << "LinuxPipeBus open failed for VAX" << channel
                               << ":" << bus->errorString();
            return nullptr;
        }
        return bus;
    }
    qCInfo(lcAudio) << "Linux VAX" << channel << "disabled — no audio backend";
    return nullptr;
#else
    // Windows: TODO(sub-phase-9-byo): wire user-picked virtual cables via
    // setVaxConfig(). Returning nullptr here leaves the slot empty so the
    // rxBlockReady tee silently skips this channel until BYO config arrives.
    //
    // Native audio plan Task 7: a saved device opens through the backend
    // for the channel's engine, as makeBus opens any output.  No saved
    // device (or "(none)") leaves the slot empty: VAX never plays on the
    // system default.
    static_cast<void>(fmt);
    const AudioDeviceConfig cfg =
        AudioDeviceConfig::loadFromSettings(QStringLiteral("audio/Vax%1").arg(channel));
    if (cfg.isPlatformDefault() || cfg.isNone() || !m_deviceLayerReady) {
        return nullptr;
    }
    return makeBus(cfg, /*capture=*/false);
#endif
}

std::unique_ptr<IAudioBus> AudioEngine::makeVaxTxBus()
{
    // Sub-Phase 8.5: platform-native VAX TX virtual bus. Opened so coreaudiod
    // / pactl publish the virtual TX device for 3rd-party apps that write
    // outgoing audio (WSJT-X, fldigi, VARA). Consumption (pull() into
    // TxChannel) is a Phase 3M concern — see m_vaxTxBus comment in
    // AudioEngine.h and the TODO in start().
    //
    // R-R3-44: nereusd publishes no VAX device of either direction.
    if (!m_vaxOutputsAllowed) {
        return nullptr;
    }
#ifdef NEREUS_BUILD_TESTS
    if (m_vaxBusFactoryForTest) {
        return m_vaxBusFactoryForTest(0);
    }
    if (QStandardPaths::isTestModeEnabled()) {
        qCInfo(lcAudio) << "VAX TX device not opened: test run with no test VAX devices";
        return nullptr;
    }
#endif
    AudioFormat fmt;
    fmt.sampleRate = 48000;
    fmt.channels   = 2;
    fmt.sample     = AudioFormat::Sample::Float32;

#if defined(Q_OS_MAC)
    auto bus = std::make_unique<CoreAudioHalBus>(CoreAudioHalBus::Role::TxInput);
    if (!bus->open(fmt)) {
        qCWarning(lcAudio) << "CoreAudioHalBus open failed for VAX TX:"
                           << bus->errorString();
        return nullptr;
    }
    return bus;
#elif defined(Q_OS_LINUX)
#  ifdef NEREUS_HAVE_PIPEWIRE
    if (m_linuxBackend == LinuxAudioBackend::PipeWire && m_pwLoop) {
        auto bus = std::make_unique<PipeWireBus>(
            PipeWireBus::Role::TxInput, m_pwLoop.get());
        if (!bus->open(fmt)) {
            qCWarning(lcAudio) << "PipeWireBus open failed for VAX TX:"
                               << bus->errorString();
            return nullptr;
        }
        return bus;
    }
#  endif
    // Pactl fallback: existing LinuxPipeBus path — unchanged.
    auto bus = std::make_unique<LinuxPipeBus>(LinuxPipeBus::Role::TxInput);
    if (!bus->open(fmt)) {
        qCWarning(lcAudio) << "LinuxPipeBus open failed for VAX TX:"
                           << bus->errorString();
        return nullptr;
    }
    return bus;
#else
    // Windows: TODO(sub-phase-9-byo): wire user-picked virtual cables via
    // setVaxConfig() (a future TX-side equivalent setter).
    return nullptr;
#endif
}

// ---------------------------------------------------------------------------
// Task 14: split output stream factories.
// On PipeWire, each method opens a dedicated PipeWireBus with the appropriate
// Role. The targetNode / sourceNode override is passed through to PipeWireBus
// so callers (Tasks 15-16, per-slice routing) can bind to a specific node.
// All other platforms (macOS, Windows) and the non-PipeWire Linux paths return
// nullptr — later sub-phases (Task 17+) may wire QAudioSinkAdapter for Primary
// on non-PipeWire Linux, but that is out of Task 14 scope.
// ---------------------------------------------------------------------------

std::unique_ptr<IAudioBus> AudioEngine::makeTxInputBus(const QString& sourceNode)
{
    // 48 kHz stereo Float32 — canonical DSP format.
    AudioFormat fmt;
    fmt.sampleRate = 48000;
    fmt.channels   = 2;
    fmt.sample     = AudioFormat::Sample::Float32;

#if defined(Q_OS_LINUX) && defined(NEREUS_HAVE_PIPEWIRE)
    if (m_linuxBackend == LinuxAudioBackend::PipeWire && m_pwLoop) {
        // TxInput is a capture (INPUT direction) stream; sourceNode names the
        // PipeWire source node to link from (e.g. the mic or a software
        // source). Empty = PipeWire default routing.
        auto bus = std::make_unique<PipeWireBus>(
            PipeWireBus::Role::TxInput, m_pwLoop.get(), sourceNode);
        if (!bus->open(fmt)) {
            qCWarning(lcAudio) << "PipeWireBus open failed for TxInput:"
                               << bus->errorString();
            return nullptr;
        }
        return bus;
    }
    (void)sourceNode;  // PipeWire available but backend is Pactl/None
#else
    (void)sourceNode;  // Non-Linux or Linux without libpipewire-0.3
#endif
    qCInfo(lcAudio) << "makeTxInputBus: no PipeWire backend — returning nullptr";
    return nullptr;
}

std::unique_ptr<IAudioBus> AudioEngine::makePrimaryOut(const QString& targetNode)
{
    AudioFormat fmt;
    fmt.sampleRate = 48000;
    fmt.channels   = 2;
    fmt.sample     = AudioFormat::Sample::Float32;

#if defined(Q_OS_LINUX) && defined(NEREUS_HAVE_PIPEWIRE)
    if (m_linuxBackend == LinuxAudioBackend::PipeWire && m_pwLoop) {
        auto bus = std::make_unique<PipeWireBus>(
            PipeWireBus::Role::Primary, m_pwLoop.get(), targetNode);
        if (!bus->open(fmt)) {
            qCWarning(lcAudio) << "PipeWireBus open failed for Primary:"
                               << bus->errorString();
            return nullptr;
        }
        return bus;
    }
    (void)targetNode;
#else
    (void)targetNode;
#endif
    qCInfo(lcAudio) << "makePrimaryOut: no PipeWire backend — returning nullptr";
    return nullptr;
}

std::unique_ptr<IAudioBus> AudioEngine::makeSidetoneOut(const QString& targetNode)
{
    AudioFormat fmt;
    fmt.sampleRate = 48000;
    fmt.channels   = 2;
    fmt.sample     = AudioFormat::Sample::Float32;

#if defined(Q_OS_LINUX) && defined(NEREUS_HAVE_PIPEWIRE)
    if (m_linuxBackend == LinuxAudioBackend::PipeWire && m_pwLoop) {
        auto bus = std::make_unique<PipeWireBus>(
            PipeWireBus::Role::Sidetone, m_pwLoop.get(), targetNode);
        if (!bus->open(fmt)) {
            qCWarning(lcAudio) << "PipeWireBus open failed for Sidetone:"
                               << bus->errorString();
            return nullptr;
        }
        return bus;
    }
    (void)targetNode;
#else
    (void)targetNode;
#endif
    qCInfo(lcAudio) << "makeSidetoneOut: no PipeWire backend — returning nullptr";
    return nullptr;
}

std::unique_ptr<IAudioBus> AudioEngine::makeMonitorOut(const QString& targetNode)
{
    AudioFormat fmt;
    fmt.sampleRate = 48000;
    fmt.channels   = 2;
    fmt.sample     = AudioFormat::Sample::Float32;

#if defined(Q_OS_LINUX) && defined(NEREUS_HAVE_PIPEWIRE)
    if (m_linuxBackend == LinuxAudioBackend::PipeWire && m_pwLoop) {
        auto bus = std::make_unique<PipeWireBus>(
            PipeWireBus::Role::Monitor, m_pwLoop.get(), targetNode);
        if (!bus->open(fmt)) {
            qCWarning(lcAudio) << "PipeWireBus open failed for Monitor:"
                               << bus->errorString();
            return nullptr;
        }
        return bus;
    }
    (void)targetNode;
#else
    (void)targetNode;
#endif
    qCInfo(lcAudio) << "makeMonitorOut: no PipeWire backend — returning nullptr";
    return nullptr;
}

void AudioEngine::ensureSpeakersOpen()
{
    if (m_speakersBus && m_speakersBus->isOpen()) {
        return;
    }
    if (!m_deviceLayerReady) {
        return;
    }
    // Native audio plan Task 7 (R-AUD-34): with the device layer, the
    // stream supervisor opens the speakers (a remote window's too).
    if (ensureAudioDevices()) {
        return;
    }

    // Sub-Phase 12 Task 12.2: read persisted config instead of hardcoded
    // defaults. On a fresh install with no audio/Speakers/* keys,
    // loadFromSettings returns a default-constructed AudioDeviceConfig
    // (empty deviceName) → makeBus treats it as "platform default" —
    // same behavior as the pre-Sub-Phase-12 code.
    const AudioDeviceConfig cfg =
        AudioDeviceConfig::loadFromSettings(QStringLiteral("audio/Speakers"));

    {
        std::lock_guard<std::mutex> lk(m_speakersBusMutex);
        m_speakersBus = makeBus(cfg, /*capture=*/false);
        configureSpeakersConverter();
    }
    if (m_speakersBus) {
        m_speakersFormat = m_speakersBus->negotiatedFormat();
        qCInfo(lcAudio) << "Speakers bus opened @"
                        << m_speakersFormat.sampleRate << "Hz /"
                        << m_speakersFormat.channels << "ch"
                        << "[" << m_speakersBus->backendName() << "]";
        emit speakersConfigChanged(cfg);
    }
}

void AudioEngine::installCaptureSupervisor(CaptureSupervisor::Options options)
{
    m_asioLease.release();
    if (m_captureSupervisor) {
        disconnect(m_captureSupervisor, nullptr, this, nullptr);
    }
    m_captureSupervisor.clear();
    m_ownedCaptureSupervisor.reset();
    m_ownedCaptureSupervisor = std::make_unique<CaptureSupervisor>(std::move(options));
    attachCaptureSupervisor(m_ownedCaptureSupervisor.get());
}

QPointer<CaptureSupervisor>& AudioEngine::sharedCaptureSupervisor()
{
    static QPointer<CaptureSupervisor> shared;
    return shared;
}

void AudioEngine::setSharedCaptureSupervisor(CaptureSupervisor* supervisor)
{
    sharedCaptureSupervisor() = supervisor;
}

void AudioEngine::attachCaptureSupervisor(CaptureSupervisor* supervisor)
{
    m_captureSupervisor = supervisor;
    // Task 15: the helper's ASIO answers go to the ASIO backend; a held
    // ASIO demand moves to the new supervisor.
    connect(m_captureSupervisor.get(), &CaptureSupervisor::asioCaps, this,
            [this](const CaptureProtocol::AsioCapsRecord& caps) {
                if (AsioBackend* const asio = asioBackend()) {
                    asio->onAsioCaps(caps);
                }
            });
    connect(m_captureSupervisor.get(), &CaptureSupervisor::asioState, this,
            [this](const CaptureProtocol::AsioState& state) {
                saveAsioResetSize(state, asioStatus().users);
                if (AsioBackend* const asio = asioBackend()) {
                    asio->onAsioState(state);
                }
                onAsioSessionState(state);
            });
    if (m_asioDemanded) {
        m_asioLease = m_captureSupervisor->acquire(CaptureSupervisor::Demand::AsioDevice);
    }
    connect(m_captureSupervisor.get(), &CaptureSupervisor::statusChanged,
            this, &AudioEngine::captureStatusChanged);
    // Native audio plan Task 7: the PC mic role follows the capture status.
    connect(m_captureSupervisor.get(), &CaptureSupervisor::statusChanged, this,
            [this](const CaptureSupervisor::Status& status) { onCaptureStatusForRole(status); });
    connect(m_captureSupervisor.get(), &CaptureSupervisor::probeHit,
            this, [this](qint64 captureNs) { onDelayProbeHit(captureNs); });
    m_captureSupervisor->configure(m_txInputConfig);
}

std::atomic<bool>& AudioEngine::delayProbeRequestedAtStart()
{
    static std::atomic<bool> requested{false};
    return requested;
}

void AudioEngine::setDelayProbeRequestedAtStart(bool requested)
{
    delayProbeRequestedAtStart().store(requested, std::memory_order_release);
}

std::atomic<bool>& AudioEngine::deviceListInBackground()
{
    static std::atomic<bool> inBackground{false};
    return inBackground;
}

void AudioEngine::setDeviceListInBackground(bool inBackground)
{
    deviceListInBackground().store(inBackground, std::memory_order_release);
}

// V-HW-8: the lease opens the helper; the supervisor tells it to listen
// once it is Ready. Off: the helper is told first, then the lease goes.
void AudioEngine::setDelayProbeEnabled(bool enabled)
{
    if (enabled == m_delayProbeEnabled.load(std::memory_order_acquire)) {
        return;
    }
    if (enabled) {
        qCInfo(lcAudio) << "Audio delay probe: on (a click on the speakers once a second)";
        m_delayProbeMatchedClickNs = 0;
        m_delayProbeLastClickNs.store(0, std::memory_order_release);
        m_delayProbeLease = acquireCaptureDemand(CaptureSupervisor::Demand::TestMic);
        if (m_captureSupervisor) {
            m_captureSupervisor->setProbeEnabled(true);
        }
        m_delayProbeEnabled.store(true, std::memory_order_release);
        return;
    }
    m_delayProbeEnabled.store(false, std::memory_order_release);
    if (m_captureSupervisor) {
        m_captureSupervisor->setProbeEnabled(false);
    }
    m_delayProbeLease.release();
    qCInfo(lcAudio) << "Audio delay probe: off";
}

void AudioEngine::onDelayProbeHit(qint64 captureNs)
{
    if (!m_delayProbeEnabled.load(std::memory_order_acquire)) {
        return;
    }
    ++m_delayProbeHitCount;
    // The click is handed over here, on the main thread, so the DSP thread
    // only stores one atomic. A hit always follows its click's push.
    const std::int64_t clickNs = m_delayProbeLastClickNs.load(std::memory_order_acquire);
    if (clickNs != 0 && clickNs != m_delayProbeMatchedClickNs) {
        m_delayProbeMatcher.addClick(clickNs);
        m_delayProbeMatchedClickNs = clickNs;
    }
    // R-AUD-15: with a clock matcher on the speakers, the summary carries
    // the delay the matcher, resampler and device account for.
    {
        const double readoutMs = delayParts(AudioRole::Speakers).totalMs();
        m_delayProbeMatcher.setReadoutMs(readoutMs >= 0.0 ? std::optional<double>(readoutMs)
                                                          : std::nullopt);
    }
    m_delayProbeMatcher.addHit(static_cast<std::int64_t>(captureNs));
    const QString summary = m_delayProbeMatcher.takeSummary();
    if (!summary.isEmpty()) {
        qCInfo(lcAudio).noquote() << summary;
    }
}

IAudioBus* AudioEngine::txInputSource() const noexcept
{
    if (m_txInputBus) {
        return m_txInputBus.get();
    }
    return m_captureSupervisor ? m_captureSupervisor->reader() : nullptr;
}

AudioDeviceConfig AudioEngine::txInputConfig() const
{
    return m_txInputConfig;
}

CaptureSupervisor::Status AudioEngine::captureStatus() const
{
    return m_captureSupervisor ? m_captureSupervisor->status() : CaptureSupervisor::Status{};
}

bool AudioEngine::isCaptureReaderOpen() const
{
    return m_captureSupervisor != nullptr && m_captureSupervisor->reader()->isOpen();
}

AsioBackend* AudioEngine::asioBackend() const
{
    for (const std::shared_ptr<IAudioEngineBackend>& backend : m_backends) {
        if (backend && backend->id() == AudioBackendId::Asio) {
            return dynamic_cast<AsioBackend*>(backend.get());
        }
    }
    return nullptr;
}

// Task 15 (R-AUD-19, R-AUD-22): the ASIO backend reaches the helper through
// the capture supervisor.  Its calls may come from any thread, so each is
// queued to this engine's thread and finds the supervisor there.
void AudioEngine::linkAsioBackend()
{
    AsioBackend* const asio = asioBackend();
    if (asio == nullptr) {
        return;
    }
    AsioHelperLink link;
    link.describe = [this](const QString& driver) {
        QMetaObject::invokeMethod(this, [this, driver]() {
            if (m_captureSupervisor) {
                m_captureSupervisor->describeAsio(driver);
            }
        }, Qt::QueuedConnection);
    };
    link.open = [this](const CaptureProtocol::AsioOpen& open) {
        QMetaObject::invokeMethod(this, [this, open]() {
            if (m_captureSupervisor) {
                m_captureSupervisor->openAsio(open);
            }
        }, Qt::QueuedConnection);
    };
    link.openControlPanel = [this]() {
        QMetaObject::invokeMethod(this, [this]() {
            if (m_captureSupervisor) {
                m_captureSupervisor->openAsioControlPanel();
            }
        }, Qt::QueuedConnection);
    };
    link.setDemanded = [this](bool demanded) {
        QMetaObject::invokeMethod(this, [this, demanded]() { setAsioDemanded(demanded); },
                                  Qt::QueuedConnection);
    };
    asio->setHelperLink(std::move(link));
}

void AudioEngine::setAsioDemanded(bool demanded)
{
    m_asioDemanded = demanded;
    if (!demanded) {
        m_asioLease.release();
        return;
    }
    if (m_captureSupervisor && !m_asioLease.isActive()) {
        m_asioLease = m_captureSupervisor->acquire(CaptureSupervisor::Demand::AsioDevice);
    }
}

CaptureSupervisor::Lease AudioEngine::acquireCaptureDemand(CaptureSupervisor::Demand demand)
{
    if (!m_captureSupervisor) {
        return CaptureSupervisor::Lease();
    }
    // The first demand opens the helper once, on the matched mic: the
    // stream supervisor hands its config over before the demand starts a
    // generation, never the saved choice first and the matched one after.
    // Only the mic role starts: the outputs open at start() (follow-up).
    if (m_deviceLayerReady && !m_micHandledBySupervisor) {
        ensureAudioDevices(DeviceStart::MicOnly);
    }
    return m_captureSupervisor->acquire(demand);
}

bool AudioEngine::hasCaptureDemand() const
{
    return m_captureSupervisor && m_captureSupervisor->hasDemand();
}

void AudioEngine::retryCapture()
{
    if (m_captureSupervisor) {
        m_captureSupervisor->retry();
    }
}

// ---------------------------------------------------------------------------
// Native audio plan Task 7: engine backends, the device catalogue and the
// stream supervisor (R-AUD-02, R-AUD-05, R-AUD-06, R-AUD-15, R-AUD-34).
// ---------------------------------------------------------------------------

void AudioEngine::setAudioBackendContext(const AudioBackendContext& context)
{
    m_backendContext = context;
}

#ifdef NEREUS_BUILD_TESTS
void AudioEngine::setAudioBackendsForTest(std::vector<std::shared_ptr<IAudioEngineBackend>> backends)
{
    tearDownAudioDevices();
    m_backendsInjectedForTest = !backends.empty();
    m_backends = std::move(backends);
}
#endif

IAudioDeviceCatalog* AudioEngine::catalogue()
{
    // Native audio plan Task 16 fix round (R-AUD-01, R-AUD-03): the lists
    // exist before start(), so the device cards (and the Core speaker's
    // list) fill before a radio connects.  Listing opens no device and
    // saves nothing: the saved keys migrate only when the device layer
    // starts, so the daemon's audio_device seeding still applies.
    ensureCatalogue();
    return m_catalogue.get();
}

bool AudioEngine::ensureCatalogue()
{
    // Startup holds the first enumeration until the window is up.
    if (m_deferDeviceEnumeration) {
        return false;
    }
    if (m_catalogue) {
        return true;
    }
    if (!m_deviceLayerReady || !audioDevicesApply()) {
        return false;
    }
    if (m_backends.empty()) {
        m_backends = makeSystemAudioBackends(m_backendContext);
    }
    linkAsioBackend();
    // Fast startup: describe only the operator's saved ASIO driver(s) first;
    // the rest follow a moment later (describeRemainingDrivers), so the Setup
    // list is complete without paying eight driver loads before the window.
    {
        QStringList savedAsioDrivers;
        const auto addSaved = [&savedAsioDrivers](const QString& prefix) {
            const AudioDeviceConfig cfg = AudioDeviceConfig::loadFromSettings(prefix);
            if (cfg.engine && *cfg.engine == AudioEngineKind::Asio
                && !cfg.deviceId.isEmpty() && !savedAsioDrivers.contains(cfg.deviceId)) {
                savedAsioDrivers.append(cfg.deviceId);
            }
        };
        addSaved(rolePrefix(AudioRole::Speakers));
        addSaved(rolePrefix(AudioRole::Headphones));
        addSaved(rolePrefix(AudioRole::TxInput));
        for (int channel = 1; channel <= 4; ++channel) { addSaved(rolePrefix(vaxRole(channel))); }
        for (const auto& backend : m_backends) {
            if (auto* asio = dynamic_cast<AsioBackend*>(backend.get())) {
                asio->setStartupDriverFilter(savedAsioDrivers);
            }
        }
        if (!savedAsioDrivers.isEmpty()) {
            QTimer::singleShot(2500, this, [this] {
                for (const auto& backend : m_backends) {
                    if (auto* asio = dynamic_cast<AsioBackend*>(backend.get())) {
                        asio->describeRemainingDrivers();
                    }
                }
            });
        }
    }
    m_defaultEngine = defaultAudioEngine(m_backends);
    m_catalogue = std::make_unique<AudioDeviceCatalog>(m_backends);
    // The older drivers are listed, and PortAudio started, only on need.
    // A saved choice on them is one: asked before the start, so the first
    // list has their devices and the choice is matched as before.
    if (savedChoicesNeedOlderDrivers()) {
        m_catalogue->wantOlderDrivers();
    }
    m_catalogue->start(deviceListInBackground().load(std::memory_order_acquire)
                           ? AudioDeviceCatalog::FirstList::InBackground
                           : AudioDeviceCatalog::FirstList::Wait);
    // R-AUD-06 (round 3): the catalogue answers its rescans in the order
    // they were asked, one answer each, so each answer finishes the
    // Rescan that asked for it.  An answer that comes after its Rescan
    // finished on the timer finishes nothing: it is not the later one's.
    m_rescanRequestTokens.clear();
    connect(m_catalogue.get(), &IAudioDeviceCatalog::olderDriversRescanned, this, [this]() {
        if (m_rescanRequestTokens.empty()) {
            return;
        }
        const quint64 token = m_rescanRequestTokens.front();
        m_rescanRequestTokens.pop_front();
        finishOlderDriversRescan(token);
    });
    // The cards show the saved choices on their engines.  Migrating writes
    // nothing for a role with nothing saved, so a later seed still applies.
    migrateSavedChoices();
    return true;
}

void AudioEngine::setSpeakersWaitForPick(bool waiting)
{
    m_speakersWaitForPick = waiting;
    if (m_streamSupervisor) {
        m_streamSupervisor->setNoneMeansWaitingForPick(AudioRole::Speakers, waiting);
        return;
    }
    if (waiting) {
        // D31: nothing opens until a pick, and nothing is saved for it.
        AudioDeviceConfig none = AudioDeviceConfig::loadFromSettings(rolePrefix(AudioRole::Speakers));
        none.deviceId = QString::fromLatin1(kAudioDeviceNone);
        none.deviceName.clear();
        m_speakersChoiceBeforeDevices = none;
    } else if (m_speakersChoiceBeforeDevices && m_speakersChoiceBeforeDevices->isNone()) {
        m_speakersChoiceBeforeDevices.reset();
    }
}

bool AudioEngine::prepareAudioDevices()
{
    return ensureAudioDevices(DeviceStart::MicOnly);
}

void AudioEngine::deferDeviceEnumeration(bool defer)
{
    m_deferDeviceEnumeration = defer;
}

void AudioEngine::deferStartupEnumeration()
{
    startupEnumerationDeferred() = true;
}

void AudioEngine::resumeDeviceEnumeration()
{
    if (!m_deferDeviceEnumeration) {
        return;
    }
    m_deferDeviceEnumeration = false;
    // What the construction-time call would have done: list the devices and
    // start the outputs (the microphone opens on its own demand).
    ensureAudioDevices();
}

AudioRoleStatus AudioEngine::roleStatus(AudioRole role) const
{
    return m_streamSupervisor ? m_streamSupervisor->status(role) : AudioRoleStatus{};
}

bool AudioEngine::audioDevicesApply() const
{
    // The catalogue's thread and the supervisor's timers need an
    // application object; an engine built without one keeps the direct
    // device paths.
    if (QCoreApplication::instance() == nullptr) {
        return false;
    }
#ifdef NEREUS_BUILD_TESTS
    // R-AUD-32: a test run lists and opens only the test's own engines.
    if (QStandardPaths::isTestModeEnabled() && !m_backendsInjectedForTest) {
        return false;
    }
#endif
    return true;
}

AudioDeviceConfig AudioEngine::withDefaultEngine(const AudioDeviceConfig& cfg) const
{
    // R-AUD-02: "(platform default)" with no saved engine plays through
    // this computer's default engine.
    AudioDeviceConfig out = cfg;
    if (!out.engine && out.isPlatformDefault()) {
        out.engine = m_defaultEngine;
    }
    return out;
}

bool AudioEngine::savedChoicesNeedOlderDrivers() const
{
    // A role with nothing saved opens on the default engine.
    if (m_defaultEngine == AudioEngineKind::PortAudio) {
        return true;
    }
    static constexpr std::array<AudioRole, 7> kRoles{
        AudioRole::Speakers, AudioRole::Headphones, AudioRole::Vax1, AudioRole::Vax2,
        AudioRole::Vax3,     AudioRole::Vax4,       AudioRole::TxInput};
    const AppSettings& s = AppSettings::instance();
    for (AudioRole role : kRoles) {
        const QString base = rolePrefix(role) + QLatin1Char('/');
        // Nothing saved for the role (migrateAudioDeviceKeys' own test).
        if (!s.contains(base + QStringLiteral("Engine"))
            && !s.contains(base + QStringLiteral("DriverApi"))
            && !s.contains(base + QStringLiteral("DeviceName"))) {
            continue;
        }
        // No Engine key is a choice not migrated yet: older drivers until
        // it is (AudioStreamSupervisor::engineOf).
        const AudioDeviceConfig saved = AudioDeviceConfig::loadFromSettings(rolePrefix(role));
        if (saved.engine.value_or(AudioEngineKind::PortAudio) == AudioEngineKind::PortAudio) {
            return true;
        }
    }
    return false;
}

void AudioEngine::migrateSavedChoices()
{
    // R-AUD-05: the saved device keys gain their engine before anything
    // is matched.  An in-memory choice the migration rewrote is reloaded.
    AudioMigrationContext migration;
    if (m_defaultEngine != AudioEngineKind::PortAudio) {
        migration.nativeEngine = m_defaultEngine;
        migration.nativeRunning = true;   // defaultAudioEngine() takes running engines only
    }
#if defined(Q_OS_WIN)
    migration.windows = true;
#elif defined(Q_OS_LINUX)
    migration.onLinux = true;
#if defined(NEREUS_HAVE_ALSA_DIRECT)
    // Settled call 33: ALSA direct is the Linux Core's only engine, so
    // every saved choice there moves to it (the registry, settled call 9).
    migration.alsaDirectOnly = m_backendContext.daemon;
#endif
#endif
    const AudioDeviceConfig headphonesBefore =
        AudioDeviceConfig::loadFromSettings(rolePrefix(AudioRole::Headphones));
    const AudioDeviceConfig micBefore =
        AudioDeviceConfig::loadFromSettings(rolePrefix(AudioRole::TxInput));
    migrateAllAudioDeviceKeys(migration);
    const AudioDeviceConfig headphonesAfter =
        AudioDeviceConfig::loadFromSettings(rolePrefix(AudioRole::Headphones));
    const AudioDeviceConfig micAfter =
        AudioDeviceConfig::loadFromSettings(rolePrefix(AudioRole::TxInput));
    if (!(headphonesBefore == headphonesAfter) && m_headphonesConfig == headphonesBefore) {
        m_headphonesConfig = headphonesAfter;
    }
    if (!(micBefore == micAfter) && m_txInputConfig == micBefore) {
        m_txInputConfig = micAfter;
    }
}

bool AudioEngine::ensureAudioDevices(DeviceStart start)
{
    if (m_streamSupervisor) {
        if (start == DeviceStart::All) {
            m_streamSupervisor->startOutputs();
        }
        return true;
    }
    // The catalogue may already list the devices (catalogue()).
    if (!ensureCatalogue()) {
        return false;
    }

    // R-AUD-05: every time the layer starts (a key seeded since the
    // catalogue was built migrates now).
    migrateSavedChoices();

    m_streamSupervisor = std::make_unique<AudioStreamSupervisor>(*m_catalogue, *this);
    connect(m_streamSupervisor.get(), &AudioStreamSupervisor::statusChanged,
            this, &AudioEngine::roleStatusChanged);
    connect(m_streamSupervisor.get(), &AudioStreamSupervisor::savedIdentityLearned, this,
            [this](AudioRole role, const QString& deviceId) { onSavedIdentityLearned(role, deviceId); });

    // Task 21 (D31): before the speakers' first choice, so a waiting
    // "(none)" never reads Off.
    m_streamSupervisor->setNoneMeansWaitingForPick(AudioRole::Speakers, m_speakersWaitForPick);
    m_streamSupervisor->setChoice(
        AudioRole::Speakers,
        withDefaultEngine(m_speakersChoiceBeforeDevices.value_or(
            AudioDeviceConfig::loadFromSettings(rolePrefix(AudioRole::Speakers)))));
    m_streamSupervisor->setRoleEnabled(AudioRole::Headphones, m_headphonesEnabled);
    m_streamSupervisor->setChoice(AudioRole::Headphones, withDefaultEngine(m_headphonesConfig));
    m_streamSupervisor->setChoice(AudioRole::TxInput, withDefaultEngine(m_txInputConfig));
#if defined(Q_OS_WIN)
    // VAX on Windows plays on the operator's chosen device; on the Mac and
    // Linux VAX is NereusSDR's own device and keeps its buses.
    if (m_vaxOutputsAllowed) {
        for (int channel = 1; channel <= 4; ++channel) {
            const AudioRole role = vaxRole(channel);
            m_streamSupervisor->setRoleEnabled(role,
                                               m_vaxRoleEnabled[static_cast<std::size_t>(channel - 1)]);
            const std::optional<AudioDeviceConfig>& first =
                m_vaxChoiceBeforeDevices[static_cast<std::size_t>(channel - 1)];
            m_streamSupervisor->setChoice(
                role, first.value_or(AudioDeviceConfig::loadFromSettings(rolePrefix(role))));
        }
    }
#endif
    // Every choice is known: the supervisor starts now, so the outputs are
    // open when this returns, as the direct paths left them.  For MicOnly
    // the mic role starts alone; the outputs wait for start() or an output
    // setting (the posted start then does nothing).  Before the catalog's
    // first list (the window lists in the background) the start waits for
    // it, no longer than the catalog's start would have
    // (IAudioDeviceCatalog::firstListWaitLeftMs()).
    if (start == DeviceStart::MicOnly) {
        m_streamSupervisor->startMicOnly();
    }
    QCoreApplication::sendPostedEvents(m_streamSupervisor.get(), QEvent::MetaCall);
    qCInfo(lcAudio) << "Audio devices: default engine" << audioEngineLabel(m_defaultEngine);
    return true;
}

void AudioEngine::tearDownAudioDevices()
{
    m_rescanPending = false;
    ++m_rescanToken;
    m_rescanRoles.clear();
    m_rescanRequestTokens.clear();
    m_rescanFading.clear();
    m_rescanMic = false;
    m_streamSupervisor.reset();
    if (m_catalogue) {
        m_catalogue->stop();
        m_catalogue.reset();
    }
    for (quint64& generation : m_roleBusGeneration) {
        generation = ++m_lastBusGeneration;
    }
    m_roleOpenEngine.fill(std::nullopt);
    for (QString& id : m_roleOpenDeviceId) {
        id.clear();
    }
    m_micPending = false;
    m_micOpen = false;
    m_micEngine.reset();
    // The capture supervisor goes back to the saved choice, as before the
    // device layer handled the mic.
    if (m_micHandledBySupervisor) {
        m_micHandledBySupervisor = false;
        if (m_captureSupervisor) {
            m_captureSupervisor->configure(m_txInputConfig);
        }
    }
}

std::mutex& AudioEngine::roleBusMutex(AudioRole role) const
{
    const int channel = vaxChannelOf(role);
    if (channel != 0) {
        return m_vaxBusMutex[static_cast<std::size_t>(channel - 1)];
    }
    return role == AudioRole::Headphones ? m_headphonesBusMutex : m_speakersBusMutex;
}

IAudioBus* AudioEngine::roleBusLocked(AudioRole role) const
{
    const int channel = vaxChannelOf(role);
    if (channel != 0) {
        return m_vaxBus[static_cast<std::size_t>(channel - 1)].get();
    }
    return role == AudioRole::Headphones ? m_headphonesBus.get() : m_speakersBus.get();
}

std::unique_ptr<IAudioBus>& AudioEngine::roleBusSlot(AudioRole role)
{
    const int channel = vaxChannelOf(role);
    if (channel != 0) {
        return m_vaxBus[static_cast<std::size_t>(channel - 1)];
    }
    return role == AudioRole::Headphones ? m_headphonesBus : m_speakersBus;
}

bool AudioEngine::backendOpensOneStreamAtATime(AudioEngineKind engine) const
{
    const AudioBackendId backendId = audioBackendFor(engine);
    for (const std::shared_ptr<IAudioEngineBackend>& backend : m_backends) {
        if (backend && backend->id() == backendId) {
            return backend->opensOneStreamAtATime();
        }
    }
    return false;
}

std::function<void(const AudioStreamEvent&)> AudioEngine::makeStreamEventSink(AudioRole role,
                                                                           quint64 generation)
{
    // The bus may call this on its device thread: it only posts.
    return [this, role, generation](const AudioStreamEvent& event) {
        QMetaObject::invokeMethod(
            this,
            [this, role, generation, event]() {
                if (!m_streamSupervisor || m_roleBusGeneration[roleIndex(role)] != generation) {
                    return;   // the bus that sent it has been replaced or closed, or never opened
                }
                m_streamSupervisor->onStreamEvent(role, event);
            },
            Qt::QueuedConnection);
    };
}

AudioOpenResult AudioEngine::openRole(AudioRole role, AudioEngineKind engine,
                                      const std::optional<AudioDeviceInfo>& device,
                                      const AudioDeviceConfig& config)
{
    if (role == AudioRole::TxInput) {
        return openMicRole(engine, device, config);
    }
    const int vaxChannel = vaxChannelOf(role);
    if (vaxChannel != 0 && (!m_vaxOutputsAllowed || !device)) {
        return AudioOpenResult::Failed;   // VAX never plays on the system default
    }

    AudioDeviceConfig cfg = config;
    cfg.engine = engine;
    cfg.hostApiIndex = -1;
    if (device) {
        cfg.deviceId = device->id;
        cfg.deviceName = device->name;
        cfg.driverApi = device->hostApi;
    } else {
        cfg.deviceId.clear();
        cfg.deviceName.clear();
        cfg.driverApi.clear();
    }

    const std::size_t idx = roleIndex(role);
    // R-AUD-08: the bus that plays now is replaced only when the new one
    // has opened; a failed open leaves it playing, as the supervisor
    // expects.  It is closed first only to reopen the same device, or on
    // an engine that runs one stream at a time; when that open fails the
    // role is closed and the supervisor is told so.
    QString targetId;
    if (device) {
        targetId = device->id;
    } else if (m_catalogue) {
        const std::optional<AudioDeviceInfo> def =
            m_catalogue->defaultDevice(audioBackendFor(engine), AudioDeviceDirection::Output);
        if (def) {
            targetId = def->id;
        }
    }
    bool closeFirst = false;
    bool closesSupervisedBus = false;
    {
        std::lock_guard<std::mutex> lock(roleBusMutex(role));
        if (roleBusSlot(role) && m_roleOpenEngine[idx] == engine) {
            const bool sameDevice = !targetId.isEmpty() && m_roleOpenDeviceId[idx] == targetId;
            closeFirst = sameDevice || backendOpensOneStreamAtATime(engine);
            closesSupervisedBus = closeFirst;
        } else if (vaxChannel != 0 && roleBusSlot(role) && !m_roleOpenEngine[idx]) {
            // A VAX bus opened before the supervisor ran (openVaxOutputs,
            // setVaxConfig): the supervisor never knew of it, and it may
            // hold this same device, so it closes before the open.
            closeFirst = true;
        }
    }
    if (closeFirst) {
        m_roleBusGeneration[idx] = ++m_lastBusGeneration;
        m_roleOpenEngine[idx].reset();
        m_roleOpenDeviceId[idx].clear();
        std::unique_ptr<IAudioBus> old;
        {
            // The DSP thread's push try-locks it and drops a block rather
            // than wait.
            std::lock_guard<std::mutex> lock(roleBusMutex(role));
            old = std::move(roleBusSlot(role));
            if (role == AudioRole::Speakers) {
                configureSpeakersConverter();
            } else if (role == AudioRole::Headphones) {
                configureHeadphonesConverter();
            }
        }
        old.reset();
    }

    // The bus has its sink before it opens, so a device lost during the
    // open, or before the bus is in the slot, reaches the supervisor (a
    // bus drops an event it has no sink for).  Its generation is new; the
    // role takes it only once the bus has opened, so the events of a
    // failed open are dropped and the bus playing now keeps its own.
    const quint64 busGeneration = ++m_lastBusGeneration;
    bool inUse = false;
    std::unique_ptr<IAudioBus> bus = makeBus(cfg, /*capture=*/false, &inUse, role,
                                             makeStreamEventSink(role, busGeneration));
    const bool opened = bus != nullptr;
    QString backendName;
    if (opened) {
        m_roleBusGeneration[idx] = busGeneration;
        backendName = bus->backendName();
        std::unique_ptr<IAudioBus> old;
        {
            std::lock_guard<std::mutex> lock(roleBusMutex(role));
            std::unique_ptr<IAudioBus>& slot = roleBusSlot(role);
            old = std::move(slot);
            slot = std::move(bus);
            if (role == AudioRole::Speakers) {
                configureSpeakersConverter();
                m_speakersFormat = m_speakersBus->negotiatedFormat();
                noteSpeakersWorkgroup(m_speakersBus.get());
            } else if (role == AudioRole::Headphones) {
                configureHeadphonesConverter();
            }
        }
        old.reset();   // closed outside the lock
        m_roleOpenEngine[idx] = engine;
        m_roleOpenDeviceId[idx] = targetId;
    }

    if (role == AudioRole::Headphones) {
        publishHeadphonesAvailable();
    } else if (vaxChannel != 0) {
        emit vaxBusOpenChanged(vaxChannel);
    }
    if (!opened) {
        qCWarning(lcAudio) << "Audio role" << int(role) << "did not open"
                           << (device ? device->name : QStringLiteral("the system default"))
                           << "on" << audioEngineLabel(engine);
        if (closesSupervisedBus && m_streamSupervisor) {
            m_streamSupervisor->onRoleClosed(role);
        }
        // R-AUD-11: held by another program reads "in use".
        return inUse ? AudioOpenResult::InUse : AudioOpenResult::Failed;
    }
    qCInfo(lcAudio) << "Audio role" << int(role) << "opened"
                    << (device ? device->name : QStringLiteral("the system default"))
                    << "on" << audioEngineLabel(engine) << "[" << backendName << "]";
    if (role == AudioRole::Speakers) {
        ++m_speakersAnnouncements;
        emit speakersConfigChanged(cfg);
    }
    return AudioOpenResult::Opened;
}

void AudioEngine::noteSpeakersWorkgroup(const IAudioBus* bus)
{
    // R-AUD-18: the device first, then the generation the DSP thread loads.
    m_speakersWorkgroupDevice.store(bus != nullptr ? bus->audioWorkgroupDevice() : 0,
                                    std::memory_order_release);
    m_speakersWorkgroupGeneration.fetch_add(1, std::memory_order_acq_rel);
}

void AudioEngine::closeRole(AudioRole role)
{
    if (role == AudioRole::TxInput) {
        // The demand leases stay as updatePcCaptureDemand holds them; the
        // helper is told to open nothing.
        m_micPending = false;
        m_micOpen = false;
        m_micEngine.reset();
        if (!m_captureSupervisor) {
            return;
        }
        m_micHandledBySupervisor = true;
        AudioDeviceConfig none = m_captureSupervisor->config();
        none.deviceId = QString::fromLatin1(kAudioDeviceNone);
        none.deviceName.clear();
        m_captureSupervisor->configure(none);
        return;
    }
    const std::size_t idx = roleIndex(role);
    m_roleBusGeneration[idx] = ++m_lastBusGeneration;
    m_roleOpenEngine[idx].reset();
    m_roleOpenDeviceId[idx].clear();
    bool wasOpen = false;
    {
        std::lock_guard<std::mutex> lock(roleBusMutex(role));
        std::unique_ptr<IAudioBus>& slot = roleBusSlot(role);
        wasOpen = slot != nullptr;
        slot.reset();
        if (role == AudioRole::Speakers) {
            configureSpeakersConverter();
        } else if (role == AudioRole::Headphones) {
            configureHeadphonesConverter();
        }
    }
    if (role == AudioRole::Headphones) {
        publishHeadphonesAvailable();
    } else if (const int channel = vaxChannelOf(role); channel != 0 && wasOpen) {
        emit vaxBusOpenChanged(channel);
    }
}

AudioOpenResult AudioEngine::openMicRole(AudioEngineKind engine,
                                         const std::optional<AudioDeviceInfo>& device,
                                         const AudioDeviceConfig& config)
{
    // The PC mic is captured by the helper process: the matched config
    // goes to the capture supervisor, and its status completes the open.
    // The helper opens it on the saved engine by its saved identity
    // (Task 13); the older drivers still go by deviceName on the host API
    // driverApi names (bug 1: never a device of the same name on another
    // host API); hostApiIndex -1 leaves that to it.
    if (!m_captureSupervisor) {
        return AudioOpenResult::Failed;
    }
    AudioDeviceConfig cfg = config;
    cfg.engine = engine;
    cfg.hostApiIndex = -1;
    if (device) {
        cfg.deviceId = device->id;
        cfg.deviceName = device->name;
        cfg.driverApi = device->hostApi;
    } else {
        cfg.deviceId.clear();
        cfg.deviceName.clear();
        cfg.driverApi.clear();
    }
    m_micHandledBySupervisor = true;
    m_micEngine = engine;
    m_micOpen = false;
    m_micPending = false;

    using State = CaptureSupervisor::Status::State;
    const CaptureSupervisor::Status before = m_captureSupervisor->status();
    const bool changed = !(m_captureSupervisor->config() == cfg);
    if (changed) {
        m_captureSupervisor->configure(cfg);
    }
    const CaptureSupervisor::Status now = m_captureSupervisor->status();
    if (!changed && now.state == State::Ready) {
        m_micOpen = true;
        return AudioOpenResult::Opened;
    }
    // Nothing captures yet: the listed mic is the one the helper will open,
    // so the role reads Playing on it (the transmit badge reads Silent as
    // "PC mic not connected").  A failure once capture is demanded reaches
    // the supervisor as a stream event.  A failed open of this same config
    // still waits for its retry below and reads silent.
    if (!m_captureSupervisor->hasDemand() && (changed || now.state != State::Failed)) {
        m_micOpen = true;
        return AudioOpenResult::Opened;
    }
    // Only a status of a later generation than this answers the open:
    // the restart a change makes, the retry of a failure, or the open now
    // in flight for this same config.
    if (changed) {
        m_micGenerationFloor = before.generation;
    } else if (now.state == State::Failed) {
        m_micGenerationFloor = now.generation;
        m_captureSupervisor->retry();
    } else if (now.state == State::Opening || now.state == State::PreparingPermission) {
        m_micGenerationFloor = now.generation > 0 ? now.generation - 1 : 0;
    } else {
        m_micGenerationFloor = now.generation;
    }
    // Carried finding (Task 5): the host reports only the latest open and
    // onOpenFinished has no token, so the open answers only a status of
    // the request made here (the configure or retry above, or the one in
    // flight); an earlier open's status still in the queue is dropped.
    m_micRequestFloor = m_captureSupervisor->requestSerial();
    m_micPending = true;
    return AudioOpenResult::Pending;
}

void AudioEngine::onCaptureStatusForRole(const CaptureSupervisor::Status& status)
{
    if (!m_streamSupervisor) {
        return;
    }
    using State = CaptureSupervisor::Status::State;
    using Reason = CaptureSupervisor::Status::Reason;
    if (m_micPending) {
        if (status.generation <= m_micGenerationFloor || status.request < m_micRequestFloor) {
            return;   // an earlier generation's or request's, queued before this open
        }
        if (status.state == State::Ready) {
            m_micPending = false;
            m_micOpen = true;
            m_streamSupervisor->onOpenFinished(AudioRole::TxInput, AudioOpenResult::Opened);
        } else if (status.state == State::Failed) {
            // R-AUD-11: the helper's busy reason reads in use.
            m_micPending = false;
            AudioOpenResult result = AudioOpenResult::Failed;
            if (status.reason == Reason::DeviceNotFound) {
                result = AudioOpenResult::NotFound;
            } else if (status.reason == Reason::DeviceInUse) {
                result = AudioOpenResult::InUse;
            }
            m_streamSupervisor->onOpenFinished(AudioRole::TxInput, result);
        }
        return;
    }
    if (m_micOpen && status.state == State::Failed) {
        m_micOpen = false;
        AudioStreamEvent event;
        if (status.reason == Reason::InputLost || status.reason == Reason::DeviceNotFound) {
            event.kind = AudioStreamEvent::Kind::DeviceLost;
        } else if (status.reason == Reason::DeviceInUse) {
            event.kind = AudioStreamEvent::Kind::DeviceBusy;
        } else {
            event.kind = AudioStreamEvent::Kind::ResetRequested;
        }
        m_streamSupervisor->onStreamEvent(AudioRole::TxInput, event);
    }
}

void AudioEngine::onSavedIdentityLearned(AudioRole role, const QString& deviceId)
{
    // A name match: the device's ID is saved back, on a migrated profile
    // only (saveToSettings writes the identity keys only with an engine).
    const QString prefix = rolePrefix(role);
    AudioDeviceConfig saved = AudioDeviceConfig::loadFromSettings(prefix);
    if (!saved.engine || saved.isPlatformDefault() || saved.isNone() || saved.deviceId == deviceId) {
        return;
    }
    saved.deviceId = deviceId;
    saved.saveToSettings(prefix);
    if (role == AudioRole::Headphones && m_headphonesConfig.engine) {
        m_headphonesConfig.deviceId = deviceId;
    } else if (role == AudioRole::TxInput && m_txInputConfig.engine) {
        m_txInputConfig.deviceId = deviceId;
    }
}

void AudioEngine::rescanOlderDrivers()
{
    // R-AUD-06: every role on PortAudio fades out and closes, PortAudio
    // lists its devices again, and those roles reopen.  A role on another
    // engine is never closed.
    if (m_rescanPending || !ensureAudioDevices()) {
        return;
    }
    static constexpr std::array<AudioRole, 6> kOutputRoles{
        AudioRole::Speakers, AudioRole::Headphones, AudioRole::Vax1,
        AudioRole::Vax2,     AudioRole::Vax3,       AudioRole::Vax4};
    std::vector<AudioRole> fading;
    // At most the larger of kRescanFadeMs and one callback period plus the
    // fade, so a large callback is never cut mid-audio.
    double fadeWaitMs = kRescanFadeMs;
    for (AudioRole role : kOutputRoles) {
        if (m_roleOpenEngine[roleIndex(role)] != AudioEngineKind::PortAudio) {
            continue;
        }
        std::lock_guard<std::mutex> lock(roleBusMutex(role));
        if (IAudioBus* bus = roleBusLocked(role)) {
            bus->requestFadeOut();
            fading.push_back(role);
            const std::optional<IAudioBus::OutputPacing> pacing = bus->outputPacing();
            const int rate = bus->negotiatedFormat().sampleRate;
            if (pacing && pacing->callbackFrames > 0 && rate > 0) {
                const double periodMs = 1000.0 * pacing->callbackFrames / rate;
                fadeWaitMs = std::max(fadeWaitMs, periodMs + kRescanSlewMs);
            }
        }
    }
    // No lock is held while waiting, and the main thread keeps running:
    // the wait is polled from a timer.
    m_rescanPending = true;
    const quint64 token = ++m_rescanToken;
    m_rescanFading.clear();
    for (AudioRole role : fading) {
        m_rescanFading.emplace_back(role, m_roleBusGeneration[roleIndex(role)]);
    }
    m_rescanFadeWaitMs = fadeWaitMs;
    m_rescanFadeStartNs = audioProbeNowNs();
    if (m_rescanFading.empty()) {
        continueOlderDriversRescan(token);
        return;
    }
    QTimer::singleShot(1, this, [this, token]() { continueOlderDriversRescan(token); });
}

void AudioEngine::continueOlderDriversRescan(quint64 token)
{
    if (!m_rescanPending || token != m_rescanToken) {
        return;   // stopped, or a later Rescan took over
    }
    // A role whose bus was reopened or closed meanwhile is not the bus that
    // faded: it is left alone.
    const auto unchanged = [this](const std::pair<AudioRole, quint64>& entry) {
        return m_roleBusGeneration[roleIndex(entry.first)] == entry.second;
    };
    bool allFaded = true;
    for (const std::pair<AudioRole, quint64>& entry : m_rescanFading) {
        if (!unchanged(entry)) {
            continue;
        }
        std::lock_guard<std::mutex> lock(roleBusMutex(entry.first));
        IAudioBus* bus = roleBusLocked(entry.first);
        if (bus != nullptr && !bus->fadedOut()) {
            allFaded = false;
        }
    }
    const double waitedMs = double(audioProbeNowNs() - m_rescanFadeStartNs) / 1e6;
    if (!allFaded && waitedMs < m_rescanFadeWaitMs) {
        QTimer::singleShot(1, this, [this, token]() { continueOlderDriversRescan(token); });
        return;
    }
    std::vector<AudioRole> closed;
    for (const std::pair<AudioRole, quint64>& entry : m_rescanFading) {
        if (unchanged(entry)) {
            closeRole(entry.first);   // the supervisor still has it open; finish reopens it
            closed.push_back(entry.first);
        }
    }
    m_rescanFading.clear();
    m_rescanRoles = std::move(closed);
    m_rescanMic = m_micEngine == AudioEngineKind::PortAudio && (m_micOpen || m_micPending);

    // The backend's rescan starts PortAudio again under PortAudioLibrary's
    // lock, with this engine's reference kept (PortAudioLibrary.h).
    qCInfo(lcAudio) << "Older drivers: rescanning;" << m_rescanRoles.size() << "outputs closed";
    if (!m_catalogue) {
        finishOlderDriversRescan(token);
        return;
    }
    m_rescanRequestTokens.push_back(token);
    m_catalogue->rescanOlderDrivers();
    // The catalogue answers well inside its start wait; the timer finishes
    // a rescan whose answer never came.
    QTimer::singleShot(AudioDeviceCatalog::kStartWaitMs, this,
                       [this, token]() { finishOlderDriversRescan(token); });
}

void AudioEngine::finishOlderDriversRescan(quint64 token)
{
    if (!m_rescanPending || token != m_rescanToken) {
        return;
    }
    m_rescanPending = false;
    const std::vector<AudioRole> roles = std::move(m_rescanRoles);
    m_rescanRoles.clear();
    if (m_streamSupervisor) {
        AudioStreamEvent reset;
        reset.kind = AudioStreamEvent::Kind::ResetRequested;
        for (AudioRole role : roles) {
            m_streamSupervisor->onStreamEvent(role, reset);
        }
    }
    if (m_rescanMic && m_captureSupervisor) {
        m_captureSupervisor->retry();   // the helper lists the devices again
    }
    m_rescanMic = false;
}

bool AudioEngine::beginRemotePlayback(QString* error, RemotePlaybackOutput output,
                                      RemotePlaybackRefusal* refusal)
{
    if (refusal) { *refusal = RemotePlaybackRefusal::Unavailable; }
    if (output == RemotePlaybackOutput::Headphones) {
        return beginRemoteHeadphonesPlayback(error, refusal);
    }
    if (m_running) {
        if (error) { *error = QStringLiteral("Local DSP already owns speaker playback"); }
        return false;
    }
    // No remote worker exists yet. This may emit speakersConfigChanged, so
    // do not hold the bus mutex across opening or that notification.
    ensureSpeakersOpen();
    std::lock_guard<std::mutex> lock(m_speakersBusMutex);
    if (!m_speakersBus || !m_speakersBus->isOpen()) {
        if (error) { *error = QStringLiteral("Could not open the selected speaker device"); }
        return false;
    }
    // R-R3-23: any rate and channel count the Devices page offers. The
    // receiver matches the stream to this rate and mixes it to one channel
    // for a mono device; a format outside that is refused in plain words.
    const AudioFormat format = m_speakersBus->negotiatedFormat();
    if ((format.channels != 1 && format.channels != 2)
        || format.sampleRate < kMinRemotePlaybackRateHz
        || format.sampleRate > kMaxRemotePlaybackRateHz
        || format.sample != AudioFormat::Sample::Float32) {
        if (error) {
            *error = QStringLiteral("Remote audio cannot play on a speaker device set to "
                                    "%1 channels at %2 Hz")
                         .arg(format.channels).arg(format.sampleRate);
        }
        if (refusal) { *refusal = RemotePlaybackRefusal::Format; }
        return false;
    }
    if (!m_speakersBus->outputPacing()) {
        if (error) { *error = QStringLiteral("The selected speaker device does not report its playback timing"); }
        return false;
    }
    m_speakersBus->flush();
    // R-AUD-15: a clock matcher starts its control afresh for the remote
    // stream (no-op for a bus without one).
    m_speakersBus->restartClockMatch();
    m_remotePlaybackFormat = format;
    m_remotePlayback = true;
    if (refusal) { *refusal = RemotePlaybackRefusal::None; }
    return true;
}

bool AudioEngine::beginRemoteHeadphonesPlayback(QString* error, RemotePlaybackRefusal* refusal)
{
    // R-R3-45: the speakers' rules, on the headphones output.
    if (m_running) {
        if (error) { *error = QStringLiteral("Local DSP already owns headphones playback"); }
        return false;
    }
    // The headphones are opened by the Enabled box, or when a remote window
    // starts (MainWindow); never here, so begin cannot report a device
    // change to the controller that is starting playback.
    std::lock_guard<std::mutex> lock(m_headphonesBusMutex);
    if (!m_headphonesBus || !m_headphonesBus->isOpen()) {
        if (error) {
            *error = m_headphonesEnabled
                ? QStringLiteral("Could not open the selected headphones device")
                : QStringLiteral("No headphones are set up on this computer");
        }
        return false;
    }
    const AudioFormat format = m_headphonesBus->negotiatedFormat();
    if ((format.channels != 1 && format.channels != 2)
        || format.sampleRate < kMinRemotePlaybackRateHz
        || format.sampleRate > kMaxRemotePlaybackRateHz
        || format.sample != AudioFormat::Sample::Float32) {
        if (error) {
            *error = QStringLiteral("Remote audio cannot play on a headphones device set to "
                                    "%1 channels at %2 Hz")
                         .arg(format.channels).arg(format.sampleRate);
        }
        if (refusal) { *refusal = RemotePlaybackRefusal::Format; }
        return false;
    }
    if (!m_headphonesBus->outputPacing()) {
        if (error) { *error = QStringLiteral("The selected headphones device does not report its playback timing"); }
        return false;
    }
    m_headphonesBus->flush();
    m_headphonesBus->restartClockMatch();   // R-AUD-15, as the speakers
    m_remoteHeadphonesFormat = format;
    m_remoteHeadphonesPlayback = true;
    if (refusal) { *refusal = RemotePlaybackRefusal::None; }
    return true;
}

void AudioEngine::endRemotePlayback(RemotePlaybackOutput output)
{
    if (output == RemotePlaybackOutput::Headphones) {
        std::lock_guard<std::mutex> lock(m_headphonesBusMutex);
        m_remoteHeadphonesPlayback = false;
        m_remoteHeadphonesFormat = AudioFormat{};
        if (m_headphonesBus) {
            m_headphonesBus->flush();
            m_headphonesBus->setClockMatchWritePacket(0, {});   // the block writer again
            m_headphonesBus->restartClockMatch();   // R-AUD-15
        }
        return;
    }
    std::lock_guard<std::mutex> lock(m_speakersBusMutex);
    m_remotePlayback = false;
    m_remotePlaybackFormat = AudioFormat{};
    if (m_speakersBus) {
        m_speakersBus->flush();
        // R-AUD-15: local playback that follows starts its own control,
        // at the block writer's own size.
        m_speakersBus->setClockMatchWritePacket(0, {});
        m_speakersBus->restartClockMatch();
    }
}

bool AudioEngine::remotePlaybackIntoMatcher(RemotePlaybackOutput output) const
{
    // R-AUD-15, settled call 30: the output's bus takes the 48 kHz stereo
    // mix into its own clock matcher, so remote audio is written as it is
    // released (once the matcher has room for the packet) and the bus
    // matches the device clock.
    if (output == RemotePlaybackOutput::Headphones) {
        std::lock_guard<std::mutex> lock(m_headphonesBusMutex);
        return m_headphonesBus && m_headphonesBus->isOpen()
            && m_headphonesBus->takesStereoMix();
    }
    std::lock_guard<std::mutex> lock(m_speakersBusMutex);
    return m_speakersBus && m_speakersBus->isOpen() && m_speakersBus->takesStereoMix();
}

std::optional<DeviceRateMatcherStats> AudioEngine::remotePlaybackMatcherStats(
    RemotePlaybackOutput output) const
{
    if (output == RemotePlaybackOutput::Headphones) {
        std::lock_guard<std::mutex> lock(m_headphonesBusMutex);
        if (!m_headphonesBus || !m_headphonesBus->isOpen()) { return std::nullopt; }
        return m_headphonesBus->matcherStats();
    }
    std::lock_guard<std::mutex> lock(m_speakersBusMutex);
    if (!m_speakersBus || !m_speakersBus->isOpen()) { return std::nullopt; }
    return m_speakersBus->matcherStats();
}

std::optional<AudioFormat> AudioEngine::roleFormat(AudioRole role) const
{
    // Task 16 fix round (R-AUD-15): the format the role's output bus
    // plays now, for Setup's Negotiated line whenever it opens.
    if (role == AudioRole::TxInput) {
        return std::nullopt;
    }
    std::lock_guard<std::mutex> lock(roleBusMutex(role));
    const IAudioBus* bus = roleBusLocked(role);
    if (bus == nullptr || !bus->isOpen()) {
        return std::nullopt;
    }
    return bus->negotiatedFormat();
}

// ── ASIO for the Setup cards (native audio plan Task 17) ────────────────────

namespace {

QString asioRoleKeyPath(AudioRole role, const char* key)
{
    return rolePrefix(role) + QLatin1Char('/') + QLatin1String(key);
}

bool savedTrue(const QString& key)
{
    return AppSettings::instance().value(key, QStringLiteral("False")).toString()
           == QStringLiteral("True");
}

} // namespace

std::optional<AsioDriverCaps> AudioEngine::asioDriverCaps(const QString& driver) const
{
    if (driver.isEmpty()) {
        return std::nullopt;
    }
#ifdef NEREUS_BUILD_TESTS
    const auto known = m_asioCapsForTest.constFind(driver);
    if (known != m_asioCapsForTest.constEnd()) {
        return *known;
    }
#endif
    if (AsioBackend* const asio = asioBackend()) {
        return asio->driverCaps(driver);
    }
    return std::nullopt;
}

QList<AsioUse> AudioEngine::asioUses() const
{
    // R-AUD-19: the saved choices on ASIO.  The headphones and a VAX
    // channel count only while their Enabled box is on, as they play only
    // then.
    QList<AsioUse> uses;
    for (int i = 0; i < kAudioRoleCount; ++i) {
        const AudioRole role = static_cast<AudioRole>(i);
        const AudioDeviceConfig saved = AudioDeviceConfig::loadFromSettings(rolePrefix(role));
        if (saved.engine != AudioEngineKind::Asio || saved.isNone()) {
            continue;
        }
        if (role == AudioRole::Headphones
            && !(m_headphonesEnabled || savedTrue(asioRoleKeyPath(role, "Enabled")))) {
            continue;
        }
        if (vaxChannelOf(role) != 0 && !savedTrue(asioRoleKeyPath(role, "Enabled"))) {
            continue;
        }
        const QString driver = !saved.deviceId.isEmpty() ? saved.deviceId : saved.deviceName;
        if (driver.isEmpty()) {
            continue;
        }
        AsioUse use{role, driver, AudioChannelPair{}, AudioDeviceDirection::Output};
        use.direction = role == AudioRole::TxInput ? AudioDeviceDirection::Input
                                                   : AudioDeviceDirection::Output;
        // The saved first channel, as the pair the driver's channels give
        // it (an odd last channel is a one-channel pair).
        int channels = 2;
        if (const std::optional<AsioDriverCaps> caps = asioDriverCaps(driver)) {
            channels = use.direction == AudioDeviceDirection::Input ? caps->inputChannels
                                                                    : caps->outputChannels;
        } else if (m_catalogue) {
            for (const AudioDeviceInfo& device :
                 m_catalogue->devices(AudioBackendId::Asio, use.direction)) {
                if (device.id == driver) {
                    channels = device.channelCount;
                    break;
                }
            }
        }
        const int first = std::max(1, saved.firstChannel);
        use.pair = AudioChannelPair{first, 2};
        for (const AudioChannelPair& pair : audioChannelPairs(channels)) {
            if (pair.firstChannel == first) {
                use.pair = pair;
                break;
            }
        }
        uses.append(use);
    }
    return uses;
}

AsioStatus AudioEngine::asioStatus() const
{
    AsioStatus status;
    const QList<AsioUse> uses = asioUses();
    AsioBackend* const asio = asioBackend();
    const QString session = asio != nullptr ? asio->sessionDriver() : QString();
    status.driver = !session.isEmpty() ? session
                                       : (uses.isEmpty() ? QString() : uses.first().driver);
    if (status.driver.isEmpty()) {
        return status;
    }
    for (const AsioUse& use : uses) {
        if (use.driver == status.driver) {
            status.users.append(use.role);
        }
    }
    status.caps = asioDriverCaps(status.driver);
    // Settled call 28: a driver whose sample format NereusSDR cannot convert.
    status.formatUnsupported = status.caps && !asioDeviceFormat(status.caps->sampleType);

    // R-AUD-20: what the session runs at, else what it will open at (the
    // saved values inside the driver's caps, as AsioBackend opens).
    const AppSettings& s = AppSettings::instance();
    const int savedFrames = s.value(QStringLiteral("audio/Asio/BufferFrames"), 0).toInt();
    const double savedRate = s.value(QStringLiteral("audio/Asio/SampleRate"), 48000).toDouble();
    const int runningFrames = asio != nullptr ? asio->sessionBufferFrames() : 0;
    if (runningFrames > 0 && session == status.driver) {
        status.bufferFrames = runningFrames;
        status.sampleRate = asio->sessionRate();
    } else if (status.caps) {
        status.bufferFrames = asioSessionBufferFrames(*status.caps, savedFrames);
        status.sampleRate = status.caps->sampleRates.contains(savedRate)
                                ? savedRate
                                : status.caps->currentRate;
    } else {
        status.bufferFrames = savedFrames;
        status.sampleRate = savedRate;
    }
    status.restartedRecently = m_asioRestartNote != nullptr && m_asioRestartNote->isActive();
    return status;
}

AsioSwitchPlan AudioEngine::planAsioSwitchFor(AudioRole role, const QString& driver,
                                              AudioChannelPair pair) const
{
    const AudioDeviceDirection direction = role == AudioRole::TxInput
                                               ? AudioDeviceDirection::Input
                                               : AudioDeviceDirection::Output;
    const AsioUse requested{role, driver, pair, direction};
    std::optional<AsioDriverCaps> caps = asioDriverCaps(driver);
    if (!caps) {
        // Not described yet: its channel counts from the device lists.
        AsioDriverCaps listed;
        listed.name = driver;
        listed.inputChannels = 0;
        listed.outputChannels = 0;
        if (m_catalogue) {
            for (const AudioDeviceInfo& device :
                 m_catalogue->devices(AudioBackendId::Asio, AudioDeviceDirection::Input)) {
                if (device.id == driver) {
                    listed.inputChannels = device.channelCount;
                }
            }
            for (const AudioDeviceInfo& device :
                 m_catalogue->devices(AudioBackendId::Asio, AudioDeviceDirection::Output)) {
                if (device.id == driver) {
                    listed.outputChannels = device.channelCount;
                }
            }
        }
        caps = listed;
    }
    return planAsioSwitch(asioUses(), requested, *caps);
}

void AudioEngine::applyRoleChoice(AudioRole role, const AudioDeviceConfig& cfg)
{
    switch (role) {
    case AudioRole::Speakers: setSpeakersConfig(cfg); break;
    case AudioRole::Headphones: setHeadphonesConfig(cfg); break;
    case AudioRole::TxInput: setTxInputConfig(cfg); break;
    case AudioRole::Vax1:
    case AudioRole::Vax2:
    case AudioRole::Vax3:
    case AudioRole::Vax4: setVaxConfig(vaxChannelOf(role), cfg); break;
    }
}

void AudioEngine::applyAsioSwitch(const AsioSwitchPlan& plan)
{
    // R-AUD-19: each moved role keeps its other settings; only its driver
    // and pair change (the retired WASAPI keys are never rewritten).  A
    // role that opens while the old driver still runs for another retries
    // through the stream supervisor once that one has moved.
    AppSettings& s = AppSettings::instance();
    for (const AsioUse& move : plan.moves) {
        s.setValue(asioRoleKeyPath(move.role, "Engine"), audioEngineKey(AudioEngineKind::Asio));
        s.setValue(asioRoleKeyPath(move.role, "DeviceId"), plan.toDriver);
        s.setValue(asioRoleKeyPath(move.role, "DeviceName"), plan.toDriver);
        s.setValue(asioRoleKeyPath(move.role, "FirstChannel"),
                   QString::number(std::max(1, move.pair.firstChannel)));
    }
    for (const AsioUse& move : plan.moves) {
        applyRoleChoice(move.role, AudioDeviceConfig::loadFromSettings(rolePrefix(move.role)));
    }
    m_lastAsioStatus = asioStatus();
    if (!plan.moves.isEmpty()) {
        emit asioStatusChanged();   // the moved cards show their new pairs
    }
}

int AudioEngine::savedAsioBufferFrames()
{
    return AppSettings::instance().value(QStringLiteral("audio/Asio/BufferFrames"), 0).toInt();
}

double AudioEngine::savedAsioSampleRate()
{
    return AppSettings::instance().value(QStringLiteral("audio/Asio/SampleRate"), 48000).toDouble();
}

bool AudioEngine::savedHeadphonesEnabled()
{
    return AppSettings::instance()
               .value(QStringLiteral("audio/Headphones/Enabled"), QStringLiteral("False"))
               .toString()
        == QStringLiteral("True");
}

void AudioEngine::setAsioBufferAndRate(int bufferFrames, double sampleRate)
{
    // R-AUD-20: one buffer size and one rate for every role on the driver.
    AppSettings& s = AppSettings::instance();
    const int frames = std::max(0, bufferFrames);
    s.setValue(QStringLiteral("audio/Asio/BufferFrames"), QString::number(frames));
    s.setValue(QStringLiteral("audio/Asio/SampleRate"), QString::number(sampleRate));
    if (AsioBackend* const asio = asioBackend()) {
        asio->preferencesChanged();
    }
    const QList<AudioRole> users = asioStatus().users;
    for (const AudioRole role : users) {
        s.setValue(asioRoleKeyPath(role, "BufferSamples"), QString::number(frames));
        s.setValue(asioRoleKeyPath(role, "SampleRate"),
                   QString::number(static_cast<int>(std::lround(sampleRate))));
    }
    for (const AudioRole role : users) {
        applyRoleChoice(role, AudioDeviceConfig::loadFromSettings(rolePrefix(role)));
    }
    m_lastAsioStatus = asioStatus();
    emit asioStatusChanged();
}

void AudioEngine::openAsioControlPanel()
{
    // R-AUD-22: the driver's own settings window, shown by the helper.
    const QString driver = asioStatus().driver;
    if (driver.isEmpty()) {
        return;
    }
    for (const std::shared_ptr<IAudioEngineBackend>& backend : m_backends) {
        if (backend && backend->id() == AudioBackendId::Asio) {
            backend->openControlPanel(driver);
            return;
        }
    }
}

void AudioEngine::onAsioSessionState(const CaptureProtocol::AsioState& state)
{
    // R-AUD-21: a restart after the driver's reset shows its note for
    // kAsioRestartNoteMs; a restart for the mic coming or going does not.
    if (state.state == CaptureProtocol::AsioStateKind::Restarted
        && state.detail == QLatin1String(CaptureProtocol::kAsioResetDetail)) {
        if (m_asioRestartNote == nullptr) {
            m_asioRestartNote = new QTimer(this);
            m_asioRestartNote->setSingleShot(true);
            connect(m_asioRestartNote, &QTimer::timeout, this, [this]() {
                m_lastAsioStatus = asioStatus();
                emit asioStatusChanged();
            });
        }
        m_asioRestartNote->start(m_asioRestartNoteMs);
        m_lastAsioStatus = asioStatus();
        emit asioStatusChanged();
        return;
    }
    noteAsioStatusMaybeChanged();
}

void AudioEngine::noteAsioStatusMaybeChanged()
{
    const AsioStatus status = asioStatus();
    if (m_lastAsioStatus && *m_lastAsioStatus == status) {
        return;
    }
    m_lastAsioStatus = status;
    emit asioStatusChanged();
}

#ifdef NEREUS_BUILD_TESTS
void AudioEngine::setAsioDriverCapsForTest(const QString& driver, std::optional<AsioDriverCaps> caps)
{
    if (caps) {
        m_asioCapsForTest.insert(driver, *caps);
    } else {
        m_asioCapsForTest.remove(driver);
    }
    noteAsioStatusMaybeChanged();
}

void AudioEngine::deliverAsioStateForTest(const CaptureProtocol::AsioState& state)
{
    saveAsioResetSize(state, asioStatus().users);
    onAsioSessionState(state);
}
#endif

AudioDelayParts AudioEngine::delayParts(AudioRole role) const
{
    // R-AUD-15: the readout per role.  The PC mic's capture runs in the
    // helper: its clock matcher's fill comes from the shared ring, plus
    // the measured hop from the helper's write to the window's wake; the
    // resampler, device buffer and latency from the helper's Ready.
    if (role == AudioRole::TxInput) {
        if (!m_micHandledBySupervisor || !m_captureSupervisor) {
            return {};
        }
        const CaptureSupervisor::Status status = m_captureSupervisor->status();
        const CaptureAudioBus* reader = m_captureSupervisor->reader();
        if (status.state != CaptureSupervisor::Status::State::Ready || reader == nullptr
            || !reader->isOpen()) {
            return {};
        }
        const std::optional<double> fill = reader->fillFrames();
        if (!fill) {
            return {};
        }
        constexpr double kMsPerFrame = 1000.0 / double(CaptureAudioBus::kSampleRate);
        AudioDelayParts parts;
        parts.matcherFillMs = *fill * kMsPerFrame + status.hopMs.value_or(0.0);
        parts.resamplerMs = double(DeviceRateMatcher::resamplerDelayFramesFor(
                                status.nativeRate, CaptureAudioBus::kSampleRate))
                            * kMsPerFrame;
        parts.deviceBufferMs = status.deviceBufferMs;
        parts.deviceLatencyMs = status.deviceLatencyMs;
        return parts;
    }
    std::lock_guard<std::mutex> lock(roleBusMutex(role));
    IAudioBus* bus = roleBusLocked(role);
    if (bus == nullptr || !bus->isOpen()) { return {}; }
    return bus->delayParts();
}

// R-AUD-15: IAudioBus::instanceId()'s counter, here so that every image
// linking NereusCore draws from the one count.
std::uint64_t IAudioBus::nextInstanceId() noexcept
{
    static std::atomic<std::uint64_t> next{1};
    return next.fetch_add(1, std::memory_order_relaxed);
}

AudioEngine::OutputReading AudioEngine::readOutputNow(AudioRole role) const
{
    // R-AUD-15 (final review fix): Setup's cards and the Core's speaker
    // refresh read on a timer.  Taking the role's bus lock while the DSP
    // thread plays it would make that thread's try-lock fail and cost a
    // block, so the values it published with its last block are read
    // instead.
    Q_ASSERT(QThread::currentThread() == thread());
    OutputReading reading;
    if (role == AudioRole::TxInput) {
        return reading;
    }
    // This thread is the only one that replaces or frees a role's bus, so
    // the pointer is read here without the lock; only its id is used.
    const IAudioBus* current = roleBusLocked(role);
    if (current == nullptr) {
        return reading;
    }
    const std::uint64_t id = current->instanceId();

    const PublishedOutput& out = m_publishedOutput[roleIndex(role)];
    bool whole = false;
    std::uint64_t busId = 0;
    std::int64_t atNs = 0;
    OutputReading published;
    constexpr int kReadAttempts = 8;
    for (int attempt = 0; attempt < kReadAttempts && !whole; ++attempt) {
        const std::uint32_t before = out.sequence.load(std::memory_order_acquire);
        if ((before & 1u) != 0) {
            std::this_thread::yield();   // a store is under way
            continue;
        }
        busId = out.busId.load(std::memory_order_relaxed);
        atNs = out.atNs.load(std::memory_order_relaxed);
        published.parts.matcherFillMs = out.matcherFillMs.load(std::memory_order_relaxed);
        published.parts.resamplerMs = out.resamplerMs.load(std::memory_order_relaxed);
        published.parts.deviceBufferMs = out.deviceBufferMs.load(std::memory_order_relaxed);
        published.parts.deviceLatencyMs = out.deviceLatencyMs.load(std::memory_order_relaxed);
        AudioFormat format;
        format.sampleRate = out.sampleRate.load(std::memory_order_relaxed);
        format.channels = out.channels.load(std::memory_order_relaxed);
        format.sample = static_cast<AudioFormat::Sample>(out.sample.load(std::memory_order_relaxed));
        published.format = format;
        std::atomic_thread_fence(std::memory_order_acquire);
        whole = out.sequence.load(std::memory_order_relaxed) == before;
    }
    // A read that lands while the DSP thread stores (it may be preempted
    // there) uses the last whole one, at most a few blocks old.
    LastPublishedReading& last = m_lastPublishedReading[roleIndex(role)];
    if (whole && atNs != 0) {
        last = LastPublishedReading{published, busId, atNs};
    }
    const bool forThisBus = last.atNs != 0 && last.busId == id;
    if (forThisBus && audioProbeNowNs() - last.atNs < kPublishedDelayFreshNs) {
        return last.reading;
    }
    // Nothing plays this bus now (or it opened since the last block): no
    // block to cost.  A try-lock all the same, so this never waits.
    std::unique_lock<std::mutex> lock(roleBusMutex(role), std::try_to_lock);
    if (lock.owns_lock()) {
        const IAudioBus* bus = roleBusLocked(role);
        if (bus != nullptr && bus->isOpen()) {
            reading.parts = bus->delayParts();
            reading.format = bus->negotiatedFormat();
        }
        return reading;
    }
    return forThisBus ? last.reading : reading;
}

AudioDelayParts AudioEngine::delayPartsNow(AudioRole role) const
{
    if (role == AudioRole::TxInput) {
        return delayParts(role);   // the helper's figures; no bus lock
    }
    return readOutputNow(role).parts;
}

std::optional<AudioFormat> AudioEngine::roleFormatNow(AudioRole role) const
{
    return readOutputNow(role).format;
}

std::optional<AudioEngine::AsioOutputSnapshot> AudioEngine::asioOutputSnapshotNow(AudioRole role) const
{
    const bool ownerThread = QThread::currentThread() == thread();
    if (!ownerThread || (role != AudioRole::Speakers && role != AudioRole::Headphones)) {
        return std::nullopt;
    }
    Q_ASSERT(ownerThread);
    // Same owner/lifetime invariant as readOutputNow(): only this thread
    // replaces/frees a role bus. These direct ASIO getters neither lock the
    // role nor process events; no bus or matcher pointer is retained.
    const IAudioBus* current = roleBusLocked(role);
    if (current == nullptr) {
        return std::nullopt;
    }
    const QString backend = current->backendName();
    if (backend != QStringLiteral("ASIO") || !current->isOpen()) {
        return std::nullopt;
    }
    const std::optional<DeviceRateMatcherStats> stats = current->matcherStats();
    if (!stats) {
        return std::nullopt;
    }
    const std::size_t index = roleIndex(role);
    AsioOutputSnapshot snapshot;
    snapshot.capturedUtc = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    snapshot.capturedNs = audioProbeNowNs();
    snapshot.backend = backend;
    snapshot.openDeviceId = m_roleOpenDeviceId[index];
    snapshot.instanceId = current->instanceId();
    // The existing generation advances on supervised open/close. The
    // immutable instanceId also catches legacy replacement/address reuse.
    snapshot.roleGeneration = m_roleBusGeneration[index];
    snapshot.moxObserved = moxState();
    // AsioOutputBus returns its API input format, not its negotiated driver
    // rate. Queue/fill below stay in output frames; never convert with this.
    snapshot.busInputFormat = current->negotiatedFormat();
    snapshot.matcher = *stats;
    return snapshot;
}

double AudioEngine::speakersDelayNowMs() const
{
    return delayPartsNow(AudioRole::Speakers).totalMs();
}

std::optional<AudioFormat> AudioEngine::remotePlaybackFormat(RemotePlaybackOutput output)
{
    if (output == RemotePlaybackOutput::Headphones) {
        std::lock_guard<std::mutex> lock(m_headphonesBusMutex);
        if (!m_remoteHeadphonesPlayback) { return std::nullopt; }
        return m_remoteHeadphonesFormat;
    }
    std::lock_guard<std::mutex> lock(m_speakersBusMutex);
    if (!m_remotePlayback) { return std::nullopt; }
    return m_remotePlaybackFormat;
}

std::optional<IAudioBus::OutputPacing> AudioEngine::remotePlaybackPacing(
    RemotePlaybackOutput output)
{
    if (output == RemotePlaybackOutput::Headphones) {
        std::lock_guard<std::mutex> lock(m_headphonesBusMutex);
        if (!m_remoteHeadphonesPlayback || !m_headphonesBus || !m_headphonesBus->isOpen()
            || m_headphonesBus->negotiatedFormat() != m_remoteHeadphonesFormat) {
            return std::nullopt;
        }
        return m_headphonesBus->outputPacing();
    }
    std::lock_guard<std::mutex> lock(m_speakersBusMutex);
    // A device reopened in another format no longer matches the stream the
    // receiver makes for it: no pacing, so the receiver restarts.
    if (!m_remotePlayback || !m_speakersBus || !m_speakersBus->isOpen()
        || m_speakersBus->negotiatedFormat() != m_remotePlaybackFormat) { return std::nullopt; }
    return m_speakersBus->outputPacing();
}

bool AudioEngine::writeRemotePlayback(const QVector<float>& pcm, RemotePlaybackOutput output,
                                      const MatcherPacketTiming& timing)
{
    // Bounded worker-side scratch; never called by the device callback.
    // The block is interleaved in the format begin accepted (one or two
    // channels); the channel count is checked again under the lock.
    if (pcm.isEmpty() || pcm.size() > qsizetype(kMaxRemotePlaybackFrames) * 2) { return false; }
    if (output == RemotePlaybackOutput::Headphones) {
        // R-R3-45: no master volume or mute on the headphones (design 6.3).
        for (qsizetype i = 0; i < pcm.size(); ++i) {
            if (!std::isfinite(pcm[i])) { return false; }
        }
        std::lock_guard<std::mutex> lock(m_headphonesBusMutex);
        if (!m_remoteHeadphonesPlayback || !m_headphonesBus || !m_headphonesBus->isOpen()
            || m_headphonesBus->negotiatedFormat() != m_remoteHeadphonesFormat) { return false; }
        // R-AUD-15: a bus with a clock matcher takes 48 kHz stereo. The
        // block is one packet: the matcher is told its length and keeps a
        // size that holds it. The room check is the caller's
        // (remotePlaybackMatcherStats()); the matcher makes no room for a
        // burst.
        const bool intoMatcher = m_headphonesBus->takesStereoMix();
        const int channels = intoMatcher ? 2 : m_remoteHeadphonesFormat.channels;
        if (channels <= 0 || pcm.size() % channels != 0
            || pcm.size() / channels > kMaxRemotePlaybackFrames) { return false; }
        const int frames = int(pcm.size() / channels);
        if (!intoMatcher) {
            const auto pacing = m_headphonesBus->outputPacing();
            if (!pacing || pacing->capacityFrames - pacing->queuedFrames < frames) { return false; }
        } else {
            m_headphonesBus->setClockMatchWritePacket(frames, timing);
        }
        const auto bytes = static_cast<qint64>(pcm.size()) * qint64(sizeof(float));
        return m_headphonesBus->push(reinterpret_cast<const char*>(pcm.constData()), bytes)
            == bytes;
    }
    std::array<float, kMaxRemotePlaybackFrames * 2> scaled;
    const float gain = m_masterVolume.load(std::memory_order_acquire);
    for (qsizetype i = 0; i < pcm.size(); ++i) {
        if (!std::isfinite(pcm[i])) { return false; }
        scaled[static_cast<size_t>(i)] = pcm[i] * gain;
    }
    std::lock_guard<std::mutex> lock(m_speakersBusMutex);
    if (!m_remotePlayback || !m_speakersBus || !m_speakersBus->isOpen()
        || m_speakersBus->negotiatedFormat() != m_remotePlaybackFormat) { return false; }
    // R-AUD-15: a bus with a clock matcher takes 48 kHz stereo. The block
    // is one packet: the matcher is told its length and keeps a size that
    // holds it, and the room check is the caller's
    // (remotePlaybackMatcherStats()); the matcher makes no room for a
    // burst. Muted, it is fed the block as silence so its clock keeps
    // matching, as the local push.
    const bool intoMatcher = m_speakersBus->takesStereoMix();
    const int channels = intoMatcher ? 2 : m_remotePlaybackFormat.channels;
    if (channels <= 0 || pcm.size() % channels != 0
        || pcm.size() / channels > kMaxRemotePlaybackFrames) { return false; }
    const int frames = int(pcm.size() / channels);
    if (m_masterMuted.load(std::memory_order_acquire)) {
        if (!intoMatcher) { return true; }
        std::fill(scaled.begin(), scaled.begin() + pcm.size(), 0.0f);
    } else if (!intoMatcher) {
        const auto pacing = m_speakersBus->outputPacing();
        if (!pacing || pacing->capacityFrames - pacing->queuedFrames < frames) { return false; }
    }
    if (intoMatcher) {
        m_speakersBus->setClockMatchWritePacket(frames, timing);
    }
    const auto bytes = static_cast<qint64>(pcm.size()) * qint64(sizeof(float));
    return m_speakersBus->push(reinterpret_cast<const char*>(scaled.data()), bytes) == bytes;
}

void AudioEngine::setSpeakersConfig(const AudioDeviceConfig& cfg)
{
    // Sub-Phase 12 Task 12.2: applies synchronously.  The 200 ms intra-control
    // debounce for rapid buffer-size scrub lives in DeviceCard (buffer-size
    // combo only) — not here.  Mutex released before emit so handlers may
    // call setSpeakersConfig without deadlocking.
    //
    // Native audio plan Task 7: with the device layer the choice goes to
    // the stream supervisor, which opens it (or falls back) through
    // openRole(); the config is announced when no open announced one.
    if (m_deviceLayerReady && audioDevicesApply()) {
        const quint64 announcedBefore = m_speakersAnnouncements;
        // The first choice is this one, not the saved one before it: one
        // open, never the saved device and then this.
        if (!m_streamSupervisor) {
            m_speakersChoiceBeforeDevices = cfg;
        }
        const bool supervised = ensureAudioDevices(DeviceStart::MicOnly);
        m_speakersChoiceBeforeDevices.reset();
        if (supervised) {
            m_streamSupervisor->setChoice(AudioRole::Speakers, withDefaultEngine(cfg));
            ensureAudioDevices();   // the outputs start on this choice
            if (m_speakersAnnouncements == announcedBefore) {
                emit speakersConfigChanged(cfg);
            }
            return;
        }
    }
    applySpeakersConfig(cfg);
}

void AudioEngine::applySpeakersConfig(const AudioDeviceConfig& cfg)
{
    if (!m_deviceLayerReady) {
        return;
    }

    // Hold the mutex during tear-down + rebuild. rxBlockReady uses
    // try_lock and drops the block if it can't acquire (≤1 ms of silence
    // is inaudible vs. a use-after-free on the old bus pointer).
    std::unique_lock<std::mutex> lk(m_speakersBusMutex);

    m_speakersBus.reset();
    m_speakersBus = makeBus(cfg, /*capture=*/false);
    configureSpeakersConverter();

    AudioDeviceConfig negotiated = cfg;  // carry non-bus fields through
    if (m_speakersBus) {
        m_speakersFormat = m_speakersBus->negotiatedFormat();
        qCInfo(lcAudio) << "Speakers bus reconfigured @"
                        << m_speakersFormat.sampleRate << "Hz /"
                        << m_speakersFormat.channels << "ch";
    } else {
        qCWarning(lcAudio) << "setSpeakersConfig: bus open failed for device"
                           << cfg.deviceName << "— audio silenced on speakers";
    }

    lk.unlock();  // release before emitting so signal handlers can call
                  // setSpeakersConfig without deadlocking
    emit speakersConfigChanged(negotiated);
}

void AudioEngine::setHeadphonesConfig(const AudioDeviceConfig& cfg)
{
    m_headphonesConfig = cfg;
    if (!m_deviceLayerReady) {
        return;
    }
    // Native audio plan Task 7: through the stream supervisor, which opens
    // it only while the role is enabled.
    if (ensureAudioDevices(DeviceStart::MicOnly)) {
        m_streamSupervisor->setChoice(AudioRole::Headphones, withDefaultEngine(cfg));
        ensureAudioDevices();   // the outputs start on this choice
        emit headphonesConfigChanged(cfg);
        return;
    }
    // R-R3-45: the device opens only while the headphones are enabled.
    reopenHeadphones();
    emit headphonesConfigChanged(cfg);
}

void AudioEngine::setHeadphonesEnabled(bool enabled)
{
    // Native audio plan Task 7: the supervisor's Headphones role.
    if (m_deviceLayerReady && ensureAudioDevices(DeviceStart::MicOnly)) {
        const bool changed = m_headphonesEnabled != enabled;
        m_headphonesEnabled = enabled;
        m_streamSupervisor->setRoleEnabled(AudioRole::Headphones, enabled);
        ensureAudioDevices();   // the outputs start with this setting
        if (changed) {
            emit headphonesEnabledChanged(enabled);
        }
        return;
    }
    if (m_headphonesEnabled == enabled
        && (m_headphonesBus != nullptr) == enabled) {
        return;
    }
    const bool changed = m_headphonesEnabled != enabled;
    m_headphonesEnabled = enabled;
    reopenHeadphones();
    if (changed) {
        emit headphonesEnabledChanged(enabled);
    }
}

void AudioEngine::reopenHeadphones()
{
    {
        // Held across tear-down and rebuild; the DSP thread's push uses
        // try_lock and drops a block rather than wait (as the speakers do).
        std::lock_guard<std::mutex> lk(m_headphonesBusMutex);
        m_headphonesBus.reset();
        if (m_headphonesEnabled) {
            m_headphonesBus = makeBus(m_headphonesConfig, /*capture=*/false);
        }
        configureHeadphonesConverter();
    }
    if (m_headphonesBus) {
        qCInfo(lcAudio) << "Headphones bus opened"
                        << "[" << m_headphonesBus->backendName() << "]";
    } else if (m_headphonesEnabled) {
        qCWarning(lcAudio) << "Headphones bus open failed for device"
                           << m_headphonesConfig.deviceName
                           << "- receivers on the headphones are silent";
    }
    publishHeadphonesAvailable();
}

void AudioEngine::publishHeadphonesAvailable()
{
    const bool available = m_headphonesBus && m_headphonesBus->isOpen();
    if (available == m_headphonesAvailable) {
        return;
    }
    m_headphonesAvailable = available;
    emit headphonesAvailableChanged(available);
}

void AudioEngine::configureHeadphonesConverter()
{
    // Caller holds m_headphonesBusMutex.
    if (m_headphonesBus) {
        const AudioFormat format = m_headphonesBus->negotiatedFormat();
        m_headphonesConverter.configure(format.sampleRate, format.channels);
    } else {
        m_headphonesConverter.configure(0, 0);
    }
}

void AudioEngine::setTxInputConfig(const AudioDeviceConfig& cfg)
{
    // R-R3-36: no native bus is reset or opened here, so the TX worker's
    // reader is never replaced under it. The supervisor retires the old
    // input and, if capture is demanded, prepares the new one on its own
    // thread.
    m_txInputConfig = cfg;
    // Native audio plan Task 7: the stream supervisor matches the choice
    // and hands the matched config to the capture supervisor (openRole).
    // Until it has handled the mic once, the choice also goes straight to
    // the capture supervisor, as before.
    const bool supervised = m_deviceLayerReady && ensureAudioDevices(DeviceStart::MicOnly);
    // First device setup may migrate the saved choice and learn its native
    // identity. Use that effective choice, not the original legacy argument.
    if (supervised) {
        m_streamSupervisor->setChoice(AudioRole::TxInput, withDefaultEngine(m_txInputConfig));
    }
    if (m_captureSupervisor && !(supervised && m_micHandledBySupervisor)) {
        m_captureSupervisor->configure(m_txInputConfig);
    }
    emit txInputConfigChanged(m_txInputConfig);
}

void AudioEngine::setVaxConfig(int channel, const AudioDeviceConfig& cfg)
{
    // BYO override path. Replaces whatever bus is currently in the slot
    // (platform-native eager bus from start(), or a previous BYO PortAudio
    // bus) with a user-picked PortAudio device. On Mac/Linux this is
    // intentional — power users may prefer to route VAX through a third-
    // party virtual cable instead of the bundled HAL plugin / pactl
    // module. On Windows this is the only VAX path (Sub-Phase 9 BYO).
    if (channel < 1 || channel > 4) {
        return;
    }
    // R-R3-21: the output is replaced (or closed) on every path below;
    // announced once the bus lock is released, whichever branch returns.
    const auto announce = qScopeGuard([this, channel] { emit vaxBusOpenChanged(channel); });
    const int idx = channel - 1;
#if defined(Q_OS_WIN)
    // Native audio plan Task 7: the stream supervisor's VAX role opens,
    // reopens or closes the channel's device (openRole / closeRole).
    if (m_vaxOutputsAllowed && m_deviceLayerReady && !m_streamSupervisor) {
        m_vaxChoiceBeforeDevices[static_cast<std::size_t>(idx)] = cfg;   // one open, on this choice
    }
    const bool supervisedVax =
        m_vaxOutputsAllowed && m_deviceLayerReady && ensureAudioDevices(DeviceStart::MicOnly);
    m_vaxChoiceBeforeDevices[static_cast<std::size_t>(idx)].reset();
    if (supervisedVax) {
        m_streamSupervisor->setChoice(vaxRole(channel), cfg);
        ensureAudioDevices();   // the outputs start on this choice
        emit vaxConfigChanged(channel, cfg);
        return;
    }
#endif
    // R-R3-44: a remote window's VAX feeder writes this slot from its own
    // worker; it waits while the output is replaced.
    std::unique_lock<std::mutex> busLock(m_vaxBusMutex[idx]);
    m_vaxBus[idx].reset();
    if (!m_vaxOutputsAllowed) {
        return;
    }

#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    // Empty deviceName = user has not picked a BYO override. Fall back to
    // the platform-native HAL bus (shmem bridge) rather than PortAudio's
    // platform default — the latter resolves to the speakers device on a
    // machine with no virtual cable installed and causes raw VAX audio to
    // bleed through the speakers (pre-master-volume tee, uncontrollable).
    // Matches the addendum §2.2 default-on-Mac/Linux contract.
    if (cfg.deviceName.isEmpty()) {
        m_vaxBus[idx] = makeVaxBus(channel);
        if (m_vaxBus[idx]) {
            qCInfo(lcAudio) << "VAX" << channel
                            << "bus restored (native HAL fallback)"
                            << "[" << m_vaxBus[idx]->backendName() << "]";
        }
        busLock.unlock();
        emit vaxConfigChanged(channel, cfg);
        return;
    }
#endif

    if (!m_deviceLayerReady) {
        return;
    }
    m_vaxBus[idx] = makeBus(cfg, /*capture=*/false);
    if (m_vaxBus[idx]) {
        qCInfo(lcAudio) << "VAX" << channel << "bus reconfigured (BYO)"
                        << "[" << m_vaxBus[idx]->backendName() << "]";
    }
    busLock.unlock();
    emit vaxConfigChanged(channel, cfg);
}

void AudioEngine::setVaxEnabled(int channel, bool on)
{
    if (channel < 1 || channel > 4) {
        return;
    }
    // R-R3-21: emitted once the bus lock below is released, whichever
    // branch returns.
    const auto announce = qScopeGuard([this, channel] { emit vaxBusOpenChanged(channel); });
    const int idx = channel - 1;
#if defined(Q_OS_WIN)
    // Native audio plan Task 7: the supervisor's VAX role; a channel with
    // no saved device stays closed (VAX never plays on the system default).
    if (m_vaxOutputsAllowed && m_deviceLayerReady && ensureAudioDevices(DeviceStart::MicOnly)) {
        m_vaxRoleEnabled[static_cast<std::size_t>(idx)] = on;
        m_streamSupervisor->setRoleEnabled(vaxRole(channel), on);
        ensureAudioDevices();   // the outputs start with this setting
        return;
    }
#endif
    // R-R3-44: see setVaxConfig().
    std::lock_guard<std::mutex> busLock(m_vaxBusMutex[idx]);
    if (!on) {
        m_vaxBus[idx].reset();
        return;
    }
    if (!m_vaxOutputsAllowed) {
        return;
    }
    // Already populated (eagerly opened by start() on Mac/Linux, or via a
    // prior setVaxConfig BYO call): no-op. Empty slot: mint the
    // platform-native bus (Mac/Linux) or the PortAudio default (Windows
    // BYO) below.
    if (m_vaxBus[idx]) {
        return;
    }

#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
    // Re-mint the platform-native bus that start() would have used. Lets
    // a user toggle a VAX channel off and back on without restarting
    // AudioEngine.
    m_vaxBus[idx] = makeVaxBus(channel);
    if (m_vaxBus[idx]) {
        qCInfo(lcAudio) << "VAX" << channel << "bus re-enabled"
                        << "[" << m_vaxBus[idx]->backendName() << "]";
    }
#else
    // Windows lazy PortAudio fallback: enable with defaults if no explicit
    // setVaxConfig has been wired yet. Real config lands via the
    // VirtualCableDetector / Setup→Audio→VAX BYO UI in Sub-Phase 9.
    if (!m_deviceLayerReady) {
        return;
    }
    // Final review fix: the channel's saved device, as start() opens it;
    // none saved leaves it closed (VAX never plays on the system default).
    m_vaxBus[idx] = makeVaxBus(channel);
#endif
}

// ---------------------------------------------------------------------------
// R-R3-44: VAX outputs in a remote window, none on the Core
// ---------------------------------------------------------------------------

void AudioEngine::setVaxOutputsAllowed(bool allowed)
{
    m_vaxOutputsAllowed = allowed;
}

void AudioEngine::openVaxOutputs()
{
#ifdef NEREUS_BUILD_TESTS
    // A remote window built by a test (the window harness, the gating
    // sweeps) must not attach to this computer's real VAX devices: the
    // macOS ring is shared with any NereusSDR running here. A test that
    // wants outputs supplies them through setVaxBusFactoryForTest().
    if (QStandardPaths::isTestModeEnabled() && !m_vaxBusFactoryForTest) {
        qCInfo(lcAudio) << "VAX outputs not opened: test run with no test VAX devices";
        return;
    }
#endif
    openVaxOutputSlots();
    // 2026-10-15: the VAX TX device, as start() opens it, so an app can
    // write "NereusSDR TX" in a remote window and the uplink can send it
    // when VAX is the transmit source.
    if (!m_vaxTxBus && m_vaxOutputsAllowed) {
        m_vaxTxBus = makeVaxTxBus();
        if (m_vaxTxBus) {
            qCInfo(lcAudio) << "VAX TX bus opened (remote window)"
                            << "[" << m_vaxTxBus->backendName() << "]";
        } else {
            qCWarning(lcAudio) << "VAX TX bus open failed in a remote window: VAX cannot be sent";
        }
    }
}

void AudioEngine::openRemoteSpeakers()
{
    if (m_running) {
        return;
    }
    // With the device layer this starts the outputs; with the speakers'
    // device not listed yet they open on the list's arrival.
    ensureSpeakersOpen();
}

bool AudioEngine::speakersAwaitDeviceList() const
{
#ifdef NEREUS_BUILD_TESTS
    if (m_speakersAwaitDeviceListForTest) {
        return *m_speakersAwaitDeviceListForTest;
    }
#endif
    return m_streamSupervisor && m_catalogue && !m_catalogue->hasListed();
}

void AudioEngine::openVaxOutputSlots()
{
#if defined(Q_OS_WIN)
    // Native audio plan Task 7: the stream supervisor owns the Windows VAX
    // outputs once it runs.
    if (m_streamSupervisor) {
        return;
    }
#endif
    for (int channel = 1; channel <= 4; ++channel) {
        const int idx = channel - 1;
        bool opened = false;
        {
            std::lock_guard<std::mutex> busLock(m_vaxBusMutex[idx]);
            if (m_vaxBus[idx]) {
                // Caller wired an explicit device via setVaxConfig() before
                // start() ran — honour that and don't clobber it with the
                // platform-native bus.
                continue;
            }
            m_vaxBus[idx] = makeVaxBus(channel);
            if (m_vaxBus[idx]) {
                qCInfo(lcAudio) << "VAX" << channel << "bus opened (eager)"
                                << "[" << m_vaxBus[idx]->backendName() << "]";
                opened = true;
            }
        }
        // R-R3-21: announced once the bus lock is released.
        if (opened) { emit vaxBusOpenChanged(channel); }
    }
}

std::optional<IAudioBus::OutputPacing> AudioEngine::vaxOutputPacing(int channel)
{
    if (channel < 1 || channel > 4) {
        return std::nullopt;
    }
    std::lock_guard<std::mutex> busLock(m_vaxBusMutex[channel - 1]);
    IAudioBus* bus = m_vaxBus[channel - 1].get();
    if (bus == nullptr || !bus->isOpen()) {
        return std::nullopt;
    }
    return bus->outputPacing();
}

bool AudioEngine::writeVaxOutput(int channel, const float* stereo, int frames)
{
    if (channel < 1 || channel > 4 || stereo == nullptr || frames <= 0
        || frames > kMaxVaxWriteFrames) {
        return false;
    }
    const int idx = channel - 1;
    // The same channel gain and mute the local tee in rxBlockReady applies.
    // The receiver stream already carries the slice's audio with its AF gain
    // undone (feedSliceTaps on the Core), the tee's other factor.
    const bool muted = m_vaxMuted[idx].load(std::memory_order_acquire);
    const float gain = muted ? 0.0f : m_vaxRxGain[idx].load(std::memory_order_acquire);
    // Worker-thread scratch, never an audio callback: 32 KiB on the stack.
    std::array<float, kMaxVaxWriteFrames * 2> scaled;
    const int count = frames * 2;
    for (int i = 0; i < count; ++i) {
        if (!std::isfinite(stereo[i])) {
            return false;
        }
        scaled[static_cast<size_t>(i)] = stereo[i] * gain;
    }
    std::lock_guard<std::mutex> busLock(m_vaxBusMutex[idx]);
    IAudioBus* bus = m_vaxBus[idx].get();
    if (bus == nullptr || !bus->isOpen()) {
        return false;
    }
    const auto bytes = static_cast<qint64>(count) * static_cast<qint64>(sizeof(float));
    return bus->push(reinterpret_cast<const char*>(scaled.data()), bytes) == bytes;
}

bool AudioEngine::vaxOutputTakesStereoMix(int channel)
{
    if (channel < 1 || channel > 4) {
        return false;
    }
    std::lock_guard<std::mutex> busLock(m_vaxBusMutex[channel - 1]);
    const IAudioBus* bus = m_vaxBus[channel - 1].get();
    return bus != nullptr && bus->isOpen() && bus->takesStereoMix();
}

void AudioEngine::restartVaxOutputClockMatch(int channel)
{
    if (channel < 1 || channel > 4) {
        return;
    }
    std::lock_guard<std::mutex> busLock(m_vaxBusMutex[channel - 1]);
    IAudioBus* bus = m_vaxBus[channel - 1].get();
    if (bus != nullptr && bus->isOpen()) {
        bus->restartClockMatch();
    }
}

std::optional<bool> AudioEngine::vaxOutputHasReader(int channel)
{
    if (channel < 1 || channel > 4) {
        return std::nullopt;
    }
    // Owner thread, the only thread that replaces the output, so no lock:
    // the platform query (CoreAudio's device list) must not hold up a
    // feeder writing this channel.
    const IAudioBus* bus = m_vaxBus[channel - 1].get();
    if (bus == nullptr || !bus->isOpen()) {
        return std::nullopt;
    }
    return bus->outputHasReader();
}

void AudioEngine::configureSpeakersConverter()
{
    // Caller holds m_speakersBusMutex. A closed or missing bus leaves the
    // converter passing through (nothing is pushed to it anyway).
    if (m_speakersBus) {
        const AudioFormat format = m_speakersBus->negotiatedFormat();
        m_speakersConverter.configure(format.sampleRate, format.channels);
    } else {
        m_speakersConverter.configure(0, 0);
    }
}

#ifdef NEREUS_BUILD_TESTS
void AudioEngine::setVaxBusForTest(int channel, std::unique_ptr<IAudioBus> bus)
{
    if (channel < 1 || channel > 4) {
        return;
    }
    std::lock_guard<std::mutex> busLock(m_vaxBusMutex[channel - 1]);
    m_vaxBus[channel - 1] = std::move(bus);
}

void AudioEngine::setSpeakersBusForTest(std::unique_ptr<IAudioBus> bus)
{
    std::lock_guard<std::mutex> lk(m_speakersBusMutex);
    m_speakersBus = std::move(bus);
    configureSpeakersConverter();
}

void AudioEngine::setHeadphonesBusForTest(std::unique_ptr<IAudioBus> bus)
{
    {
        std::lock_guard<std::mutex> lk(m_headphonesBusMutex);
        m_headphonesBus = std::move(bus);
        configureHeadphonesConverter();
    }
    publishHeadphonesAvailable();
}

void AudioEngine::setTxInputBusForTest(std::unique_ptr<IAudioBus> bus)
{
    m_txInputBus = std::move(bus);
}

void AudioEngine::setCaptureSupervisorOptionsForTest(CaptureSupervisor::Options options)
{
    Q_ASSERT_X(!m_captureSupervisor || !m_captureSupervisor->hasDemand(),
               "AudioEngine::setCaptureSupervisorOptionsForTest",
               "capture demand is active");
    installCaptureSupervisor(std::move(options));
}

qint64 AudioEngine::captureHelperProcessIdForTest() const
{
    return m_captureSupervisor ? m_captureSupervisor->helperProcessId() : 0;
}

void AudioEngine::setVaxTxBusForTest(std::unique_ptr<IAudioBus> bus)
{
    m_vaxTxBus = std::move(bus);
}

#endif

void AudioEngine::setMasterMixAudioTap(MasterMixAudioTap* tap, bool speakersOnly)
{
    std::lock_guard<std::mutex> controlLock(m_masterMixTapControlMutex);

    // Close first, then wait for an already-admitted DSP callback.  The
    // callback checks the gate again after incrementing, so one that raced
    // this store cannot invoke a pointer being replaced.
    m_masterMixTapAdmissionClosed.store(true, std::memory_order_seq_cst);
    unsigned calls = m_masterMixTapCallsInFlight.load(std::memory_order_seq_cst);
    while (calls != 0) {
        m_masterMixTapCallsInFlight.wait(calls, std::memory_order_relaxed);
        calls = m_masterMixTapCallsInFlight.load(std::memory_order_seq_cst);
    }
    // R-R3-45: what the tap takes, published with it while no callback runs.
    m_masterMixTapSpeakersOnly.store(speakersOnly, std::memory_order_seq_cst);
    m_masterMixAudioTap.store(tap, std::memory_order_seq_cst);
    m_masterMixTapAdmissionClosed.store(false, std::memory_order_seq_cst);
}

void AudioEngine::setHeadphonesMixAudioTap(MasterMixAudioTap* tap)
{
    // R-R3-45: the master tap's gate, on its own slot.
    std::lock_guard<std::mutex> controlLock(m_headphonesMixTapControlMutex);
    m_headphonesMixTapAdmissionClosed.store(true, std::memory_order_seq_cst);
    unsigned calls = m_headphonesMixTapCallsInFlight.load(std::memory_order_seq_cst);
    while (calls != 0) {
        m_headphonesMixTapCallsInFlight.wait(calls, std::memory_order_relaxed);
        calls = m_headphonesMixTapCallsInFlight.load(std::memory_order_seq_cst);
    }
    m_headphonesMixAudioTap.store(tap, std::memory_order_seq_cst);
    m_headphonesMixTapAdmissionClosed.store(false, std::memory_order_seq_cst);
}

void AudioEngine::clearHeadphonesMixAudioTap(MasterMixAudioTap* tap)
{
    if (tap == nullptr) {
        return;
    }
    std::lock_guard<std::mutex> controlLock(m_headphonesMixTapControlMutex);
    m_headphonesMixTapAdmissionClosed.store(true, std::memory_order_seq_cst);
    unsigned calls = m_headphonesMixTapCallsInFlight.load(std::memory_order_seq_cst);
    while (calls != 0) {
        m_headphonesMixTapCallsInFlight.wait(calls, std::memory_order_relaxed);
        calls = m_headphonesMixTapCallsInFlight.load(std::memory_order_seq_cst);
    }
    MasterMixAudioTap* expected = tap;
    m_headphonesMixAudioTap.compare_exchange_strong(expected, nullptr,
                                                    std::memory_order_seq_cst,
                                                    std::memory_order_seq_cst);
    m_headphonesMixTapAdmissionClosed.store(false, std::memory_order_seq_cst);
}

void AudioEngine::clearMasterMixAudioTap(MasterMixAudioTap* tap)
{
    if (tap == nullptr) {
        return;
    }

    std::lock_guard<std::mutex> controlLock(m_masterMixTapControlMutex);
    m_masterMixTapAdmissionClosed.store(true, std::memory_order_seq_cst);
    unsigned calls = m_masterMixTapCallsInFlight.load(std::memory_order_seq_cst);
    while (calls != 0) {
        m_masterMixTapCallsInFlight.wait(calls, std::memory_order_relaxed);
        calls = m_masterMixTapCallsInFlight.load(std::memory_order_seq_cst);
    }
    MasterMixAudioTap* expected = tap;
    m_masterMixAudioTap.compare_exchange_strong(expected, nullptr,
                                                std::memory_order_seq_cst,
                                                std::memory_order_seq_cst);
    m_masterMixTapAdmissionClosed.store(false, std::memory_order_seq_cst);
}

void AudioEngine::closeAndDrainMixTap(MixTapGate& gate)
{
    // As the master tap: close first, then wait for an admitted callback.
    gate.admissionClosed.store(true, std::memory_order_seq_cst);
    unsigned calls = gate.callsInFlight.load(std::memory_order_seq_cst);
    while (calls != 0) {
        gate.callsInFlight.wait(calls, std::memory_order_relaxed);
        calls = gate.callsInFlight.load(std::memory_order_seq_cst);
    }
}

void AudioEngine::invokeMixTap(MixTapGate& gate, const float* samples, int frames) noexcept
{
    // DSP thread: the master tap's admission, on this gate.
    if (gate.admissionClosed.load(std::memory_order_seq_cst)) {
        return;
    }
    gate.callsInFlight.fetch_add(1, std::memory_order_seq_cst);
    if (!gate.admissionClosed.load(std::memory_order_seq_cst)) {
        MasterMixAudioTap* tap = gate.tap.load(std::memory_order_seq_cst);
        if (tap != nullptr) {
            tap->consume(samples, frames, kMasterMixSampleRateHz);
        }
    }
    if (gate.callsInFlight.fetch_sub(1, std::memory_order_seq_cst) == 1) {
        gate.callsInFlight.notify_all();
    }
}

void AudioEngine::setRadioOutputTap(MasterMixAudioTap* tap)
{
    std::lock_guard<std::mutex> lock(m_radioOutputControlMutex);
    closeAndDrainMixTap(m_radioOutputTap);
    m_radioOutputTap.tap.store(tap, std::memory_order_seq_cst);
    m_radioOutputTap.admissionClosed.store(false, std::memory_order_seq_cst);
}

void AudioEngine::clearRadioOutputTap(MasterMixAudioTap* tap)
{
    if (tap == nullptr) {
        return;
    }
    std::lock_guard<std::mutex> lock(m_radioOutputControlMutex);
    closeAndDrainMixTap(m_radioOutputTap);
    MasterMixAudioTap* expected = tap;
    m_radioOutputTap.tap.compare_exchange_strong(expected, nullptr, std::memory_order_seq_cst,
                                                 std::memory_order_seq_cst);
    m_radioOutputTap.admissionClosed.store(false, std::memory_order_seq_cst);
}

int AudioEngine::acquireOwnerMix()
{
    std::lock_guard<std::mutex> lock(m_ownerMixControlMutex);
    for (int k = 0; k < kMaxOwnerMixes; ++k) {
        OwnerMixSlot& slot = m_ownerMixes[static_cast<size_t>(k)];
        if (!slot.taken.load(std::memory_order_acquire)) {
            slot.sliceMask.store(0, std::memory_order_release);
            slot.monitor.store(0, std::memory_order_release);
            slot.playback.store(false, std::memory_order_release);
            slot.listenMask.store(0, std::memory_order_release);
            slot.taken.store(true, std::memory_order_release);
            return k;
        }
    }
    return -1;
}

void AudioEngine::releaseOwnerMix(int slot)
{
    if (!validOwnerMixSlot(slot)) {
        return;
    }
    std::lock_guard<std::mutex> lock(m_ownerMixControlMutex);
    OwnerMixSlot& owner = m_ownerMixes[static_cast<size_t>(slot)];
    closeAndDrainMixTap(owner.program);
    owner.program.tap.store(nullptr, std::memory_order_seq_cst);
    owner.program.admissionClosed.store(false, std::memory_order_seq_cst);
    closeAndDrainMixTap(owner.headphones);
    owner.headphones.tap.store(nullptr, std::memory_order_seq_cst);
    owner.headphones.admissionClosed.store(false, std::memory_order_seq_cst);
    owner.sliceMask.store(0, std::memory_order_release);
    owner.monitor.store(0, std::memory_order_release);
    owner.playback.store(false, std::memory_order_release);
    owner.listenMask.store(0, std::memory_order_release);
    owner.taken.store(false, std::memory_order_release);
}

// Slice control plan Task 6: the level lands before the bit, so a drain
// that sees the bit sees a level for it.
void AudioEngine::setOwnerMixListen(int slot, int sliceId, float level, bool muted)
{
    if (!validOwnerMixSlot(slot) || sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return;
    }
    OwnerMixSlot& owner = m_ownerMixes[static_cast<size_t>(slot)];
    const float stored = muted || !(level > 0.0f) ? 0.0f : std::min(level, 1.0f);
    owner.listenLevels[static_cast<size_t>(sliceId)].store(stored, std::memory_order_release);
    owner.listenMask.fetch_or(quint32{1} << sliceId, std::memory_order_acq_rel);
}

void AudioEngine::clearOwnerMixListen(int slot, int sliceId)
{
    if (!validOwnerMixSlot(slot) || sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return;
    }
    m_ownerMixes[static_cast<size_t>(slot)].listenMask.fetch_and(~(quint32{1} << sliceId),
                                                                 std::memory_order_acq_rel);
}

quint32 AudioEngine::ownerMixListenMask(int slot) const
{
    return validOwnerMixSlot(slot)
        ? m_ownerMixes[static_cast<size_t>(slot)].listenMask.load(std::memory_order_acquire)
        : 0u;
}

float AudioEngine::ownerMixListenLevel(int slot, int sliceId) const
{
    if (!validOwnerMixSlot(slot) || sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return 0.0f;
    }
    return m_ownerMixes[static_cast<size_t>(slot)]
        .listenLevels[static_cast<size_t>(sliceId)]
        .load(std::memory_order_acquire);
}

void AudioEngine::setLocalListen(int sliceId, float level, bool muted)
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return;
    }
    const float stored = muted || !(level > 0.0f) ? 0.0f : std::min(level, 1.0f);
    m_localListenLevels[static_cast<size_t>(sliceId)].store(stored, std::memory_order_release);
    m_localListenMask.fetch_or(quint32{1} << sliceId, std::memory_order_acq_rel);
}

void AudioEngine::clearLocalListen(int sliceId)
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return;
    }
    m_localListenMask.fetch_and(~(quint32{1} << sliceId), std::memory_order_acq_rel);
}

void AudioEngine::setOwnerMixMonitor(int slot, MasterMixer::OwnerMonitor monitor)
{
    if (!validOwnerMixSlot(slot)) {
        return;
    }
    m_ownerMixes[static_cast<size_t>(slot)].monitor.store(static_cast<int>(monitor),
                                                          std::memory_order_release);
}

MasterMixer::OwnerMonitor AudioEngine::ownerMixMonitor(int slot) const
{
    return validOwnerMixSlot(slot)
        ? static_cast<MasterMixer::OwnerMonitor>(
              m_ownerMixes[static_cast<size_t>(slot)].monitor.load(std::memory_order_acquire))
        : MasterMixer::OwnerMonitor::None;
}

void AudioEngine::setOwnerMixPlayback(int slot, bool on)
{
    if (!validOwnerMixSlot(slot)) {
        return;
    }
    m_ownerMixes[static_cast<size_t>(slot)].playback.store(on, std::memory_order_release);
}

bool AudioEngine::ownerMixPlayback(int slot) const
{
    return validOwnerMixSlot(slot)
        && m_ownerMixes[static_cast<size_t>(slot)].playback.load(std::memory_order_acquire);
}

void AudioEngine::setOwnerMixSliceMask(int slot, quint32 mask)
{
    if (!validOwnerMixSlot(slot)) {
        return;
    }
    m_ownerMixes[static_cast<size_t>(slot)].sliceMask.store(mask, std::memory_order_release);
}

quint32 AudioEngine::ownerMixSliceMask(int slot) const
{
    return validOwnerMixSlot(slot)
        ? m_ownerMixes[static_cast<size_t>(slot)].sliceMask.load(std::memory_order_acquire)
        : 0u;
}

bool AudioEngine::setOwnerMixAudioTap(int slot, MasterMixAudioTap* tap, bool speakersOnly)
{
    if (!validOwnerMixSlot(slot)) {
        return false;
    }
    std::lock_guard<std::mutex> lock(m_ownerMixControlMutex);
    OwnerMixSlot& owner = m_ownerMixes[static_cast<size_t>(slot)];
    if (!owner.taken.load(std::memory_order_acquire)) {
        return false;
    }
    closeAndDrainMixTap(owner.program);
    owner.programSpeakersOnly.store(speakersOnly, std::memory_order_seq_cst);
    owner.program.tap.store(tap, std::memory_order_seq_cst);
    owner.program.admissionClosed.store(false, std::memory_order_seq_cst);
    return true;
}

void AudioEngine::clearOwnerMixAudioTap(int slot, MasterMixAudioTap* tap)
{
    if (!validOwnerMixSlot(slot) || tap == nullptr) {
        return;
    }
    std::lock_guard<std::mutex> lock(m_ownerMixControlMutex);
    OwnerMixSlot& owner = m_ownerMixes[static_cast<size_t>(slot)];
    closeAndDrainMixTap(owner.program);
    MasterMixAudioTap* expected = tap;
    owner.program.tap.compare_exchange_strong(expected, nullptr, std::memory_order_seq_cst,
                                              std::memory_order_seq_cst);
    owner.program.admissionClosed.store(false, std::memory_order_seq_cst);
}

bool AudioEngine::setOwnerHeadphonesMixAudioTap(int slot, MasterMixAudioTap* tap)
{
    if (!validOwnerMixSlot(slot)) {
        return false;
    }
    std::lock_guard<std::mutex> lock(m_ownerMixControlMutex);
    OwnerMixSlot& owner = m_ownerMixes[static_cast<size_t>(slot)];
    if (!owner.taken.load(std::memory_order_acquire)) {
        return false;
    }
    closeAndDrainMixTap(owner.headphones);
    owner.headphones.tap.store(tap, std::memory_order_seq_cst);
    owner.headphones.admissionClosed.store(false, std::memory_order_seq_cst);
    return true;
}

void AudioEngine::clearOwnerHeadphonesMixAudioTap(int slot, MasterMixAudioTap* tap)
{
    if (!validOwnerMixSlot(slot) || tap == nullptr) {
        return;
    }
    std::lock_guard<std::mutex> lock(m_ownerMixControlMutex);
    OwnerMixSlot& owner = m_ownerMixes[static_cast<size_t>(slot)];
    closeAndDrainMixTap(owner.headphones);
    MasterMixAudioTap* expected = tap;
    owner.headphones.tap.compare_exchange_strong(expected, nullptr, std::memory_order_seq_cst,
                                                 std::memory_order_seq_cst);
    owner.headphones.admissionClosed.store(false, std::memory_order_seq_cst);
}

int AudioEngine::ownerMixCount() const
{
    std::lock_guard<std::mutex> lock(m_ownerMixControlMutex);
    int count = 0;
    for (const OwnerMixSlot& slot : m_ownerMixes) {
        if (slot.taken.load(std::memory_order_acquire)) {
            ++count;
        }
    }
    return count;
}

void AudioEngine::setPlaybackFeed(RecordingPlaybackFeed* feed)
{
    m_playbackFeed.store(feed, std::memory_order_seq_cst);
    while (m_playbackFeedCalls.load(std::memory_order_seq_cst) != 0) {
        std::this_thread::yield();
    }
}

// DSP thread, just before the mix: the slot is topped up to `frames`, what
// this drain can take, so it never holds more than one drain's worth.
void AudioEngine::feedPlaybackSlot(int slotId, int frames)
{
    m_playbackFeedCalls.fetch_add(1, std::memory_order_seq_cst);
    RecordingPlaybackFeed* const feed = m_playbackFeed.load(std::memory_order_seq_cst);
    if (feed != nullptr) {
        int want = frames - m_masterMix.queuedFrames(slotId);
        while (want > 0) {
            const int ask = std::min(want, kPlaybackPumpFrames);
            const int got = feed->pullSpeaker(slotId, m_playbackPumpMono.data(), ask);
            if (got <= 0) {
                break;
            }
            for (int i = 0; i < got; ++i) {
                m_playbackPumpStereo[static_cast<size_t>(2 * i)] = m_playbackPumpMono[static_cast<size_t>(i)];
                m_playbackPumpStereo[static_cast<size_t>(2 * i + 1)] =
                    m_playbackPumpMono[static_cast<size_t>(i)];
            }
            m_masterMix.accumulate(slotId, m_playbackPumpStereo.data(), got);
            want -= got;
            if (got < ask) {
                break;
            }
        }
    }
    m_playbackFeedCalls.fetch_sub(1, std::memory_order_seq_cst);
}

void AudioEngine::closeAndDrainSliceTap(SliceTapSlot& slot)
{
    // As the master tap: close first, then wait for an admitted callback.
    // The callback re-checks the gate after incrementing, so one that
    // raced this store cannot use a pointer being replaced.
    slot.admissionClosed.store(true, std::memory_order_seq_cst);
    unsigned calls = slot.callsInFlight.load(std::memory_order_seq_cst);
    while (calls != 0) {
        slot.callsInFlight.wait(calls, std::memory_order_relaxed);
        calls = slot.callsInFlight.load(std::memory_order_seq_cst);
    }
}

bool AudioEngine::setSliceAudioTap(int sliceId, SliceAudioTap* tap)
{
    if (sliceId < 0 || tap == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> controlLock(m_sliceTapControlMutex);
    SliceTapSlot* target = nullptr;
    for (SliceTapSlot& slot : m_sliceTaps) {
        if (slot.tap.load(std::memory_order_seq_cst) == tap) {
            target = &slot;
            break;
        }
    }
    if (target == nullptr) {
        for (SliceTapSlot& slot : m_sliceTaps) {
            if (slot.tap.load(std::memory_order_seq_cst) == nullptr) {
                target = &slot;
                break;
            }
        }
    }
    if (target == nullptr) {
        return false;
    }
    closeAndDrainSliceTap(*target);
    target->sliceId.store(sliceId, std::memory_order_seq_cst);
    target->tap.store(tap, std::memory_order_seq_cst);
    target->admissionClosed.store(false, std::memory_order_seq_cst);
    return true;
}

void AudioEngine::clearSliceAudioTap(SliceAudioTap* tap)
{
    if (tap == nullptr) {
        return;
    }
    std::lock_guard<std::mutex> controlLock(m_sliceTapControlMutex);
    for (SliceTapSlot& slot : m_sliceTaps) {
        if (slot.tap.load(std::memory_order_seq_cst) != tap) {
            continue;
        }
        closeAndDrainSliceTap(slot);
        slot.tap.store(nullptr, std::memory_order_seq_cst);
        slot.sliceId.store(-1, std::memory_order_seq_cst);
        slot.admissionClosed.store(false, std::memory_order_seq_cst);
    }
}

int AudioEngine::sliceAudioTapCount() const
{
    int count = 0;
    for (const SliceTapSlot& slot : m_sliceTaps) {
        if (slot.tap.load(std::memory_order_seq_cst) != nullptr) {
            ++count;
        }
    }
    return count;
}

void AudioEngine::feedSliceTaps(int sliceId, const float* samples, int frames) noexcept
{
    // Slice control plan Task 6: the block as the receiver produced it. The
    // AF level is applied in the mix, after this point, so there is no AF
    // gain to undo here any more (the 1 / AF scaling is gone). A block no
    // tap wants costs four atomic loads.
    for (SliceTapSlot& slot : m_sliceTaps) {
        if (slot.sliceId.load(std::memory_order_relaxed) != sliceId
            || slot.admissionClosed.load(std::memory_order_seq_cst)) {
            continue;
        }
        slot.callsInFlight.fetch_add(1, std::memory_order_seq_cst);
        if (!slot.admissionClosed.load(std::memory_order_seq_cst)
            && slot.sliceId.load(std::memory_order_seq_cst) == sliceId) {
            if (SliceAudioTap* tap = slot.tap.load(std::memory_order_seq_cst)) {
                tap->consume(samples, frames, kMasterMixSampleRateHz);
            }
        }
        if (slot.callsInFlight.fetch_sub(1, std::memory_order_seq_cst) == 1) {
            slot.callsInFlight.notify_all();
        }
    }
}

void AudioEngine::skipSliceTaps(int sliceId, int frames) noexcept
{
    if (frames <= 0) {
        return;
    }
    for (SliceTapSlot& slot : m_sliceTaps) {
        if (slot.sliceId.load(std::memory_order_relaxed) != sliceId
            || slot.admissionClosed.load(std::memory_order_seq_cst)) {
            continue;
        }
        slot.callsInFlight.fetch_add(1, std::memory_order_seq_cst);
        if (!slot.admissionClosed.load(std::memory_order_seq_cst)
            && slot.sliceId.load(std::memory_order_seq_cst) == sliceId) {
            if (SliceAudioTap* tap = slot.tap.load(std::memory_order_seq_cst)) {
                tap->skip(frames, kMasterMixSampleRateHz);
            }
        }
        if (slot.callsInFlight.fetch_sub(1, std::memory_order_seq_cst) == 1) {
            slot.callsInFlight.notify_all();
        }
    }
}

void AudioEngine::measureRxAudio(std::atomic<quint64>& snapshot, const float* samples, int count)
{
    float peak = 0.0f;
    for (int i = 0; i < count; ++i) {
        const float magnitude = std::abs(samples[i]);
        if (std::isfinite(magnitude)) { peak = std::max(peak, magnitude); }
    }
    recordRxDiagnosticPeak(snapshot, peak);
}

void AudioEngine::recordWdspInputPeak(int sliceId, float peak)
{
    if (sliceId >= 0 && sliceId < kMaxSliceAudioViews && peak >= 0.0f) {
        recordRxDiagnosticPeak(m_wdspInputDiagnostics[sliceId], peak);
    }
}

void AudioEngine::recordRxDiagnosticPeak(std::atomic<quint64>& snapshot, float peak)
{
    static_assert(std::atomic<quint64>::is_always_lock_free);
    const auto units = static_cast<quint64>(std::min(peak, 16.0f) * 1'000'000.0f);
    quint64 previous = snapshot.load(std::memory_order_relaxed);
    quint64 next;
    do {
        next = ((previous >> 32) + 1) << 32;
        next |= std::max(previous & quint64{0xffffffff}, units);
    } while (!snapshot.compare_exchange_weak(previous, next, std::memory_order_relaxed));
}

void AudioEngine::setRxDiagnosticContext(std::function<QString(int)> context)
{
    m_rxDiagnosticContext = std::move(context);
}

void AudioEngine::scheduleRxTuningDiagnostic()
{
    if (m_rxDiagnosticsEnabled && m_running && !m_rxTuningDiagnosticTimer->isActive()) {
        m_rxTuningDiagnosticTimer->start();
    }
}

void AudioEngine::logRxAudioDiagnostics()
{
    const auto describe = [](quint64 value) {
        const quint64 blocks = value >> 32;
        const double peak = (value & quint64{0xffffffff}) / 1'000'000.0;
        const QString level = peak > 0.0
            ? QString::number(20.0 * std::log10(peak), 'f', 1) + QStringLiteral(" dBFS")
            : QStringLiteral("silent");
        return QStringLiteral("%1 blocks, peak %2").arg(blocks).arg(level);
    };

    QStringList wdsp;
    for (int id = 0; id < kMaxSliceAudioViews; ++id) {
        const quint64 value = m_wdspAudioDiagnostics[id].exchange(0, std::memory_order_relaxed);
        const quint64 input = m_wdspInputDiagnostics[id].exchange(0, std::memory_order_relaxed);
        const SliceAudioView slice = sliceAudioView(id);
        if (input || value || slice.present) {
            QString line = QStringLiteral("slice %1 [I/Q in: %2; audio out: %3; mute=%4 headphones=%5]")
                               .arg(id).arg(describe(input), describe(value))
                               .arg(slice.muted).arg(slice.headphones);
            if (m_rxDiagnosticContext) {
                line += m_rxDiagnosticContext(id);
            }
            wdsp.append(line);
        }
    }
    const quint64 speakers = m_speakerMixDiagnostics.exchange(0, std::memory_order_relaxed);
    if (!m_running) { return; }
    qCInfo(lcAudio).noquote() << "RX audio diagnostic: WDSP" << wdsp.join(QStringLiteral("; "))
                             << "| PC speaker mix:" << describe(speakers)
                             << "| master mute:" << masterMuted();
}

void AudioEngine::rxBlockReady(int sliceId, const float* samples, int frames)
{
    // The incoming interleaved stereo block is still straight from WDSP.
    if (m_rxDiagnosticsEnabled && sliceId >= 0 && sliceId < kMaxSliceAudioViews && samples && frames > 0) {
        measureRxAudio(m_wdspAudioDiagnostics[sliceId], samples, frames * 2);
    }
    // R-R3-45 fix wave: seq_cst on both sides of this gate (a Dekker
    // pattern: store-closed then load-count against increment then
    // load-closed), as the tap gates beside it already are. Acquire and
    // release alone let each side miss the other's write.
    if (m_mixAdmissionClosed.load(std::memory_order_seq_cst)) {
        return;
    }
    m_mixRegionsInFlight.fetch_add(1, std::memory_order_seq_cst);
    struct MixRegionGuard {
        std::atomic<unsigned>& count;
        ~MixRegionGuard()
        {
            if (count.fetch_sub(1, std::memory_order_seq_cst) == 1) {
                count.notify_all();
            }
        }
    } mixRegion{m_mixRegionsInFlight};
    // Pairs with the control thread's close-before-invalidate sequence. If
    // close raced the first check, acknowledge without touching either mix.
    if (m_mixAdmissionClosed.load(std::memory_order_seq_cst)) {
        return;
    }

    if (!m_radio || samples == nullptr || frames <= 0) {
        return;
    }

    // SliceModel exposes muted() / setMuted() plus vaxChannel(). The
    // design spec uses audioMuted() as shorthand for the same property;
    // the alias is intentionally not introduced here (design-decision D5,
    // plan §Sub-Phase 4 Task 4.1). A formal rename (if chosen) happens in
    // Sub-Phase 9 alongside per-slice volume / pan control surfaces.
    //
    // R-R3-49: read from the view RadioModel publishes, not from the slice
    // list. sliceById() walked m_slices here while the main thread took a
    // slice out of it and deleted the SliceModel (ThreadSanitizer: a
    // use-after-free on this thread whenever a slice was removed while
    // audio ran).
    const SliceAudioView slice = sliceAudioView(sliceId);
    if (!slice.present) {
        return;
    }

    // 3M-1b E.4 fold: silence the TX-bound slice's RX audio during MOX.
    // Listening focus can move independently, so the gate follows the stable
    // ID captured at key-down rather than SliceModel::isActiveSlice().
    //
    // The acquire loads pair with setMoxState's releases so the gate observes
    // the captured ID before it observes MOX active.
    //
    // This queues silence rather than returning outright, and the slice
    // keeps its place in the mixer's readiness barrier. The barrier has no
    // timeout that would give up on a member, so withholding the feed
    // would hold the drain for the whole transmission and silence every
    // other slice along with it.
    //
    // Thetis takes the stream out of the mix instead, on every MOX
    // transition (console.cs:27650-27771 [v2.10.3.15], via
    // SetAAudioMixStates). We cannot call the equivalent from here: this
    // is the audio thread and setSliceStreaming() takes the slice-map
    // mutex. Same audible result, since the slice contributes nothing.
    //
    // Nothing is queued and nothing is pushed: a gated slice must not put
    // anything on the speakers bus, which is the PR #144 regression where RX
    // audio leaked during TUN/MOX, pinned by
    // tst_audio_engine_rx_leak_during_mox.
    //
    // Dropping out of the mix without wedging it is handled on the main
    // thread in setMoxState(), which withdraws this slice from the readiness
    // barrier for the duration of the transmission. So this really is just a
    // return, and the slice's ring is left exactly as the transmission found
    // it.
    if (m_moxActive.load(std::memory_order_acquire)
        && sliceId == m_moxWithdrawnSlice.load(std::memory_order_acquire)) {
        if (sliceId >= 0 && sliceId < kMaxSliceAudioViews) {
            m_sliceRxPeak[static_cast<size_t>(sliceId)].store(
                0.0f, std::memory_order_relaxed);
        }
        // R-R3-43: a receiver tap hears nothing either, but is told how
        // many frames were withheld so its positions keep real time.
        skipSliceTaps(sliceId, frames);
        // Receive leveler: the gain it had at key-down would lift the hiss
        // for about a second after the over, so it goes to unity while this
        // slice transmits, keeping the hiss it learned (cheap: a few
        // stores, no lock).
        m_rxLevelers[static_cast<size_t>(sliceId)].resetForTransmit();
        // Remote-window parity Task 32: nothing of this slice is queued,
        // but while no other slice is a barrier member its call drains the
        // mix, so MON (the transmit monitor, an opportunistic slot that
        // never holds the barrier) is heard when this is the only slice.
        // Without it a one-slice station drained nothing for the whole
        // transmission and MON was silent, here and in the holder's own
        // audio. With another slice playing, that slice's call drains the
        // period as before, so no period gets two blocks. Thetis's mixer
        // runs on the transmitter's stream alone while RX1 is out of the
        // mix:
        // From Thetis audio.cs:407-424 [v2.10.3.15] (Audio.MON, which calls
        // SetAAudioMixWhat for the transmitter's stream).
        drainMixes(frames, /*monitorOnly=*/true);
        return;  // silenced — TX-bound slice's RX audio gated during MOX
    }

    // Always queue, even when muted. MasterMixer treats mute as a ramp
    // TARGET rather than a gate, so the slice fades out over ~5 ms
    // instead of clicking. Withholding the feed here would defeat that
    // and also drop the slice out of the readiness barrier, which is
    // what the mute path used to do.
    // Mute rides in as an argument rather than through setSliceMuted(),
    // which takes the slice-map mutex: this is the audio thread, and
    // CLAUDE.md's rule is that it never holds a lock.
    //
    // R-R3-45: the route rides in the same way (VAX design 6.2): the mixer
    // builds this slice into the speakers sum or the headphones sum.
    const bool toHeadphones = slice.headphones;

    // RX EQ badge tap: the loudest sample in this block, after WDSP's RX EQ
    // and before AF, volume and mute. A muted slice reads 0 so a muted
    // receiver does not look alive to the meter.
    //
    // 2026.11.29: the panel guard is a temporary mixer gain after this tap.
    // The EQ guard keeps reading the pre-guard peak, so the two stages do not
    // fight; the panel guard reads the post-gain peak below.
    const float panelGuardGain =
        (sliceId >= 0 && sliceId < kMaxSliceAudioViews)
            ? m_sliceGuardGain[static_cast<size_t>(sliceId)].load(
                  std::memory_order_acquire)
            : 1.0f;
    if (sliceId >= 0 && sliceId < kMaxSliceAudioViews) {
        float peak = 0.0f;
        if (!slice.muted) {
            const int count = frames * 2;
            for (int i = 0; i < count; ++i) {
                const float v = std::fabs(samples[i]);
                if (v > peak) {
                    peak = v;
                }
            }
        }
        m_sliceRxPeak[static_cast<size_t>(sliceId)].store(
            peak, std::memory_order_relaxed);
        m_slicePanelPeak[static_cast<size_t>(sliceId)].store(
            peak * panelGuardGain, std::memory_order_relaxed);
    }
    //
    // Slice control plan Task 6 (JJ's ruling): the slice's AF level rides
    // in too. WDSP's panel gain stays at 1.0, so the mixer applies AF to
      // the controller's sums and each listener's own level to its sum. The
      // panel guard multiplies that level; it never writes the saved AF value.
      const float mixerGain =
          std::clamp(slice.afGain * panelGuardGain, 0.0f, 1.0f);
    //
    // Receive leveler (RxLeveler.h): the speakers, the remote listeners
    // (their sums are built from this same mix) and anti-VOX hear the
    // leveled copy; the receiver taps and VAX below read `samples`, the
    // plain block, in every mode. The AF level is applied in the mix,
    // after this, so the leveler's reading never includes the slider and
    // the slider stays the volume. Off passes `samples` itself, untouched.
    RxLevelerParams leveler = RxLevelerParams::unpack(
        m_sliceRxLeveler[static_cast<size_t>(sliceId)].load(std::memory_order_acquire));
    RxLevelerParams::unpackBand(
        m_sliceRxLevelerBand[static_cast<size_t>(sliceId)].load(std::memory_order_acquire),
        leveler);
    RxLeveler& rxLeveler = m_rxLevelers[static_cast<size_t>(sliceId)];
    // A retune, a band, mode or filter change, or a new receiver on this id
    // (RadioModel bumps the count): nothing learned before carries on.
    int& resetSeen = m_rxLevelerResetSeen[static_cast<size_t>(sliceId)];
    if (leveler.resetCount != resetSeen) {
        rxLeveler.startOver();      // the gain lets go at its rates, no step
        resetSeen = leveler.resetCount;
    }
    // The scratch is sized off this thread with the mix scratch; a larger
    // block is leveled and queued a scratch at a time.
    const int chunkMax = std::min(m_mixScratchFrames.load(std::memory_order_seq_cst),
                                  static_cast<int>(m_rxLevelerScratch.size() / 2));
    const bool leveled = leveler.on && chunkMax > 0;
    if (!leveled) {
        rxLeveler.process(nullptr, 0, kMasterMixSampleRateHz, RxLevelerParams{});  // resets once
        m_masterMix.accumulate(sliceId, samples, frames, slice.muted,
                               toHeadphones, mixerGain);
    } else {
        for (int done = 0; done < frames;) {
            const int n = std::min(chunkMax, frames - done);
            float* copy = m_rxLevelerScratch.data();
            std::copy(samples + static_cast<std::ptrdiff_t>(done) * 2,
                      samples + static_cast<std::ptrdiff_t>(done + n) * 2, copy);
            rxLeveler.process(copy, n, kMasterMixSampleRateHz, leveler);
            m_masterMix.accumulate(sliceId, copy, n, slice.muted,
                                   toHeadphones, mixerGain);
            m_antiVoxMix.accumulate(sliceId, copy, n, slice.muted,
                                    toHeadphones, mixerGain);
            done += n;
        }
    }

    // Anti-VOX hears exactly what the speakers hear. From Thetis
    // cmaster.c:370-372 [v2.10.3.15], every sub-receiver's audio is handed
    // to the transmitter's anti-VOX mixer in the same loop, and from the
    // same buffer, that feeds the speakers mix:
    //   xMixAudio (0, 0, chid (stream, j), pcm->rcvr[rx].audio[j]);
    //   for (k = 0; k < pcm->cmXMTR; k++)
    //       xMixAudio (pcm->xmtr[k].pavoxmix, -1, chid (stream, j), ...);
    //
    // Mute rides in for the same reason it does above, with one deliberate
    // difference from upstream. Thetis reflects an RX mute in the speakers
    // mixer's `what` mask only (audio.cs:1291-1309 [v2.10.3.15]) and leaves
    // the anti-VOX mask alone, yet describes that mask's source as "use
    // audio going to hardware minus MON" (cmaster.cs:946 [v2.10.3.15]). A
    // muted slice contributes nothing to the speakers, so nothing of it is
    // in the room for the microphone to pick up, and counting it would have
    // DEXP subtract audio that was never there. Following the stated intent
    // rather than the mask.
    //
    // R-R3-45: a slice on the headphones is left out by the same reasoning:
    // the reference is drained speakers-only (tryDrain(out, n)), so a
    // headphones slice is queued, keeps its barrier place, and adds
    // nothing, since its audio is not in the room either.
    //
    // Slice control plan Task 6: at the AF level, as the speakers hear it.
    // (The leveled path above has queued anti-VOX with the leveled copy.)
    if (!leveled) {
        m_antiVoxMix.accumulate(sliceId, samples, frames, slice.muted,
                                toHeadphones, mixerGain);
    }

    // VAX tap receives raw demodulated audio — pre-MasterMixer gain/pan,
    // pre-master-volume, matching Thetis VAC behavior and the spec §3.4
    // pseudocode. Per-channel mute skips the push; the per-channel gain
    // scales the block as it is queued for the channel's mix below. See docs/architecture/2026-04-19-vax-design.md
    // §3.4 and §6.4.
    // R-R3-43 receiver taps: the same point as the VAX tee below (no AF
    // level, no VAX channel gain or mute), so a remote VAX or TCI app gets
    // the level a local one would.
    feedSliceTaps(sliceId, samples, frames);

    // R-R3-44 (fix wave): slices that share a VAX channel are summed into
    // one block per period (VaxChannelMixer). Each used to push its own
    // block, so a channel carrying two slices got two periods of audio per
    // real period and its device ring overran.
    static_assert(VaxChannelMixer::kMaxSlices >= WdspEngine::kMaxSliceChannels,
                  "every slice id needs a VAX mix slot");
    // iPhone app Task 73 (ruling 5.14): VAX on this computer carries only
    // the slices its mask allows (the station device's own on a Core with
    // several devices); another device's slice is heard on that device.
    const bool vaxCarried = sliceId < 0 || sliceId >= 32
        || ((m_vaxSliceMask.load(std::memory_order_acquire) >> sliceId) & 1u) != 0;
    const int vaxCh = vaxCarried ? slice.vaxChannel : 0;
    const bool vaxValid = vaxCh >= 1 && vaxCh <= 4;
    float vaxGain = 1.0f;
    if (vaxValid) {
        const int vaxIdx = vaxCh - 1;
        const float gainUser =
            m_vaxRxGain[vaxIdx].load(std::memory_order_acquire);

        // Slice control plan Task 6 (JJ's ruling): the AF level is applied
        // in the mix, after this tee, and WDSP's panel gain stays at 1.0, so
        // `samples` is already the level VAX wants. The 1 / AF gain scaling
        // that undid the panel gain here is gone, and with it the silence at
        // AF 0: VAX stays audible whatever the speaker AF slider says. This
        // departs from Thetis, where radio.cs sets AF as the receiver's
        // panel gain (SetRXAPanelGain1) and VAC hears it.
        vaxGain = gainUser;
    }
    // A slice with no (or an out-of-range) channel leaves any channel it
    // was on, so it stops holding that channel's mix.
    m_vaxMix.accumulate(sliceId, vaxValid ? vaxCh : 0, samples, frames, vaxGain);

    if (vaxValid) {
        const int vaxIdx = vaxCh - 1;
        // Distinct from `mix` scratch below: that one is reserved for the
        // master-mix accumulate path. R-R3-45 fix wave: an engine member
        // sized off this thread with the mix scratch (never resized here);
        // the loop below drains any backlog a capacity at a time.
        std::vector<float>& vaxScratch = m_vaxScratch;
        const int vaxDrainFrames =
            std::min(frames, m_mixScratchFrames.load(std::memory_order_seq_cst));
        // Mute wins over gain: when muted the channel's block is taken and
        // not pushed; spec says "tags / level UI still reflect routing,
        // but no downstream audio". Taking it keeps the mix in step.
        const bool muted = m_vaxMuted[vaxIdx].load(std::memory_order_acquire);
        // RD-I10 (fix wave 2026-09-30): the owner thread replaces or closes
        // this output, and a remote window's feeder writes it, under
        // m_vaxBusMutex. The tee try-locks it, as the speakers push below
        // does: a contending replace or feeder write drops this block's
        // push instead of the tee waiting, or reading a bus being freed.
        // The mix is still drained, so it stays in step.
        std::unique_lock<std::mutex> vaxLk(m_vaxBusMutex[vaxIdx], std::try_to_lock);
        IAudioBus* vaxBus = vaxLk.owns_lock() ? m_vaxBus[vaxIdx].get() : nullptr;
        if (vaxBus != nullptr && vaxBus->isOpen()) {
            publishRoleOutput(vaxRole(vaxCh), *vaxBus);
        }
        // Normally one block. More only after a slice on the channel was
        // late: then the backlog every slice has queued goes out at once.
        int mixedVax = 0;
        while ((mixedVax = m_vaxMix.tryDrain(vaxCh, vaxScratch.data(), vaxDrainFrames)) > 0) {
            if (!muted && vaxBus != nullptr && vaxBus->isOpen()) {
                vaxBus->push(reinterpret_cast<const char*>(vaxScratch.data()),
                             static_cast<qint64>(mixedVax) * 2
                                 * static_cast<qint64>(sizeof(float)));
            }
        }
    }

    drainMixes(frames);
}

float AudioEngine::sliceRxPeak(int sliceId) const
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return 0.0f;
    }
    return m_sliceRxPeak[static_cast<size_t>(sliceId)].load(
        std::memory_order_relaxed);
}

void AudioEngine::setSliceGuardGain(int sliceId, float gain) noexcept
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return;
    }
    if (!std::isfinite(gain)) {
        gain = 1.0f;
    }
    m_sliceGuardGain[static_cast<size_t>(sliceId)].store(
        std::clamp(gain, 0.0f, 1.0f), std::memory_order_release);
}

float AudioEngine::sliceGuardGain(int sliceId) const noexcept
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return 1.0f;
    }
    return m_sliceGuardGain[static_cast<size_t>(sliceId)].load(
        std::memory_order_acquire);
}

float AudioEngine::slicePanelPeak(int sliceId) const
{
    if (sliceId < 0 || sliceId >= kMaxSliceAudioViews) {
        return 0.0f;
    }
    return m_slicePanelPeak[static_cast<size_t>(sliceId)].load(
        std::memory_order_relaxed);
}

// Remote-window parity Task 32: the drain, the taps and the output pushes,
// split out of rxBlockReady unchanged so the MOX-gated slice's own call
// runs them too. Called only from rxBlockReady, inside its mix region.
void AudioEngine::drainMixes(int frames, bool monitorOnly)
{
    // The transmit monitor arrives from the transmit thread through a
    // queue; move it into its mixer slot before the drain below reads it.
    pumpTxMonitorHandoff();

    // Flush synchronously on the DSP thread. thread_local scratch so the
    // per-block vector reuse costs zero allocation after the first block
    // per thread. Channel count = 2 is intentionally hard-coded here:
    // the MasterMixer contract and the DSP pipeline both emit stereo.
    //
    // R-R3-45 fix wave: the scratch is owned by the engine and sized off
    // this thread (constructor, setDspBlockSize, start), so nothing here
    // allocates. Each drain takes at most the scratch's frames. A producer
    // whose blocks are larger than that (not seen: the scratch starts at
    // the mixer ring's own 4096-frame floor and follows the DSP block size)
    // leaves the rest queued in its ring, the queue grows every period, and
    // the ring's drop-oldest overflow then discards audio. So the fix for
    // such a block is to size the scratch first, which setDspBlockSize does.
    std::vector<float>& mix = m_mixScratch;
    const int drainFrames =
        std::min(frames, m_mixScratchFrames.load(std::memory_order_seq_cst));

    // Phase 3F: the mixer decides whether a block leaves, not us. It
    // returns 0 until every slice feeding the mix this period has
    // delivered, so N slices produce ONE push instead of N. Draining
    // unconditionally here is what handed the sink two blocks per period
    // on the 2026-07-26 G2E bench and distorted the audio.
    //
    // With a single slice the barrier is satisfied by this very call, so
    // the push happens in the same call stack at the same instant it
    // always did: no added latency on the common path.
    //
    // R-R3-45: the same drain builds the headphones sum, the slices routed
    // there, so both outputs are paced by one barrier.
    std::vector<float>& hpMix = m_hpMixScratch;
    // iPhone app Task 76 (ruling 9.2): the same drain builds one mix per
    // owner with a tap on it, each of its own slices, and the local sums
    // carry only the local output's slices (the station device's).
    std::array<MasterMixer::OwnerOutput, kMaxOwnerMixes> owners{};
    // Slice control plan Task 6: each owner's listen levels, copied once
    // per drain so the mixer reads plain floats.
    std::array<std::array<float, kMaxSliceAudioViews>, kMaxOwnerMixes> ownerListenLevels{};
    int ownerCount = 0;
    for (int k = 0; k < kMaxOwnerMixes; ++k) {
        OwnerMixSlot& slot = m_ownerMixes[static_cast<size_t>(k)];
        MasterMixer::OwnerOutput& owner = owners[static_cast<size_t>(ownerCount)];
        owner = {};
        if (!slot.taken.load(std::memory_order_acquire)
            || (slot.program.tap.load(std::memory_order_acquire) == nullptr
                && slot.headphones.tap.load(std::memory_order_acquire) == nullptr)) {
            continue;
        }
        owner.sliceMask = slot.sliceMask.load(std::memory_order_acquire);
        owner.speakers = m_ownerSpeakersScratch[static_cast<size_t>(k)].data();
        owner.headphones = m_ownerHeadphonesScratch[static_cast<size_t>(k)].data();
        // Remote-window parity Task 32: the transmit monitor, when this
        // owner's device holds transmit (DaemonMediaController sets it).
        owner.monitor = static_cast<MasterMixer::OwnerMonitor>(
            slot.monitor.load(std::memory_order_acquire));
        // Slice control plan Task 6: its listening, keyed by its slot so a
        // listen ramp carries across drains whatever the other slots do.
        owner.listenMask = slot.listenMask.load(std::memory_order_acquire);
        if (owner.listenMask != 0) {
            std::array<float, kMaxSliceAudioViews>& levels =
                ownerListenLevels[static_cast<size_t>(ownerCount)];
            for (int id = 0; id < kMaxSliceAudioViews; ++id) {
                levels[static_cast<size_t>(id)] =
                    slot.listenLevels[static_cast<size_t>(id)].load(std::memory_order_acquire);
            }
            owner.listenLevels = levels.data();
        }
        owner.listenSlot = k;
        // Recording player: this owner's own playback, in its speakers.
        if (slot.playback.load(std::memory_order_acquire)) {
            owner.playbackSlot = ownerPlaybackSlotId(k);
        }
        ++ownerCount;
    }
    const quint32 localListen = m_localListenMask.load(std::memory_order_acquire);
    std::array<float, kMaxSliceAudioViews> localListenLevels{};
    if (localListen != 0) {
        for (int id = 0; id < kMaxSliceAudioViews; ++id) {
            localListenLevels[static_cast<size_t>(id)] =
                m_localListenLevels[static_cast<size_t>(id)].load(std::memory_order_acquire);
        }
    }
    // Task 32 (JJ's MON ruling): MON stays off this computer's outputs, and
    // the master taps, while a remote device holds transmit.
    // Radio codec (JJ's ruling 2026-09-30): the radio's speaker out is a
    // second sum built beside the local ones, every receiving slice whatever
    // the local mask says; summed only while the radio tap is installed.
    std::vector<float>& radioSum = m_radioOutScratch;
    const bool radioTapped =
        m_radioOutputTap.tap.load(std::memory_order_acquire) != nullptr;
    // Headless Core speaker (JJ's ruling 2026-10-10): a third sum beside
    // the local ones, every receiving slice routed to the speakers whatever
    // the local mask says, for the speakers bus alone. Built only while
    // setSpeakersPlayEverySlice() is on; read once, so one drain is all one
    // rule.
    std::vector<float>& everySum = m_everySliceScratch;
    const bool speakersPlayEvery =
        m_speakersPlayEverySlice.load(std::memory_order_acquire);
    // CW transmit (R-CW-39, D15): the computer sidetone into the monitor
    // slot, the frames this drain will take, just before it sums.
    produceCwSidetone(drainFrames);
    // Recording player: each playback slot this drain sums, topped up from
    // the decoded playback just before it sums.
    feedPlaybackSlot(kLocalPlaybackSlotId, drainFrames);
    for (int k = 0; k < ownerCount; ++k) {
        if (owners[static_cast<size_t>(k)].playbackSlot != MasterMixer::kNoPlaybackSlot) {
            feedPlaybackSlot(owners[static_cast<size_t>(k)].playbackSlot, drainFrames);
        }
    }
    const int mixed = m_masterMix.tryDrain(
        mix.data(), hpMix.data(), drainFrames,
        m_localOutputSliceMask.load(std::memory_order_acquire), owners.data(), ownerCount,
        m_txMonitorLocal.load(std::memory_order_acquire), monitorOnly, localListen,
        localListenLevels.data(), radioTapped ? radioSum.data() : nullptr,
        speakersPlayEvery ? everySum.data() : nullptr, kLocalPlaybackSlotId);

    // Drain the anti-VOX reference in the same call stack, so both mixes are
    // paced by their own barrier over the same period.
    //
    // Cadence is the whole point. The slice-0 gate this replaces guaranteed
    // exactly one block per outSize/outRate seconds, which is what DEXP was
    // configured for: SetAntiVOXSize / SetAntiVOXRate describe a block, and
    // xdexp walks antivox_size samples through a single-pole IIR calibrated
    // in sample steps at antivox_rate on each pass (dexp.c:288-297
    // [v2.10.3.15]). Delivery is destructive, not accumulating
    // (dexp.c:708-715 [v2.10.3.15]), so a second block inside one period
    // silently replaces the first. Barrier pacing supplies that cadence now:
    // one drained block per period whatever the stream width.
    //
    // Deliberately AHEAD of the `mixed <= 0` return below rather than after
    // the speakers push. The two barriers are congruent today (same ids,
    // same membership funnel, same feed), so the return would only ever skip
    // a drain that was going to yield nothing anyway; sitting ahead of it
    // means the anti-VOX reference does not silently inherit a future
    // divergence in the speakers path. Nothing else separates the two: the
    // master volume and master-mute gates below apply to `mix`, never to
    // `avMix`, matching upstream, where each mixer carries its own volume
    // and the anti-VOX instance is created at 1.0 (cmaster.c:167
    // [v2.10.3.15]).
    // R-R3-45 fix wave: an engine member sized off this thread, as `mix`.
    std::vector<float>& avMix = m_avMixScratch;
    // Task 32: the MOX-gated slice's monitor-only call leaves the anti-VOX
    // reference to the members' own calls (MON is never in it).
    const int avFrames = monitorOnly ? 0 : m_antiVoxMix.tryDrain(avMix.data(), drainFrames);
    if (avFrames > 0) {
        // DirectConnection only: avMix is the engine's scratch and the next
        // block overwrites it. See the signal's contract in AudioEngine.h.
        //
        // The consumer, TxWorkerThread::onAntiVoxBlockReady, therefore runs
        // synchronously on this thread inside this emit. It returns on an
        // atomic load while the operator has anti-VOX off, which is the
        // default; with anti-VOX on it copies the block, which is one
        // allocation per period on this thread. That is what the retired
        // slice-0 fork did too, one frame up the stack in
        // RxDspWorker::processIqBatch, except unconditionally.
        emit antiVoxBlockReady(avMix.data(), avFrames);
    }

    if (mixed > 0) {
        m_cwSidetoneQueued = std::max(0, m_cwSidetoneQueued - mixed);
    }
    if (mixed <= 0) {
        return;
    }
    const int stereoFloats = mixed * 2;

    // R3 receive-only master tap.  This is the output of MasterMixer, after
    // per-slice gain/mute/pan and the readiness barrier, and deliberately
    // before local speaker volume/mute/device handling.  A local-monitor
    // setting therefore cannot alter the station's remote mixed program.
    // The raw pointer is valid only during this synchronous call.
    if (!m_masterMixTapAdmissionClosed.load(std::memory_order_seq_cst)) {
        m_masterMixTapCallsInFlight.fetch_add(1, std::memory_order_seq_cst);
        if (!m_masterMixTapAdmissionClosed.load(std::memory_order_seq_cst)) {
            MasterMixAudioTap* tap =
                m_masterMixAudioTap.load(std::memory_order_seq_cst);
            if (tap != nullptr
                && m_masterMixTapSpeakersOnly.load(std::memory_order_seq_cst)) {
                // R-R3-45: an app that plays the headphones mix on its own
                // stream gets the speakers' mix alone here.
                tap->consume(mix.data(), mixed, kMasterMixSampleRateHz);
            } else if (tap != nullptr) {
                // R-R3-45: the station's program is every receiver, on
                // whichever local output it plays, so the local speakers or
                // headphones choice cannot change it either.
                std::vector<float>& program = m_programScratch;
                for (int i = 0; i < stereoFloats; ++i) {
                    program[static_cast<size_t>(i)] = mix[static_cast<size_t>(i)]
                        + hpMix[static_cast<size_t>(i)];
                }
                tap->consume(program.data(), mixed, kMasterMixSampleRateHz);
            }
        }
        if (m_masterMixTapCallsInFlight.fetch_sub(1, std::memory_order_seq_cst) == 1) {
            m_masterMixTapCallsInFlight.notify_all();
        }
    }

    // R-R3-45: the headphones mix for a remote window's headphones stream,
    // on its own gate, before any local device handling.
    if (!m_headphonesMixTapAdmissionClosed.load(std::memory_order_seq_cst)) {
        m_headphonesMixTapCallsInFlight.fetch_add(1, std::memory_order_seq_cst);
        if (!m_headphonesMixTapAdmissionClosed.load(std::memory_order_seq_cst)) {
            MasterMixAudioTap* tap =
                m_headphonesMixAudioTap.load(std::memory_order_seq_cst);
            if (tap != nullptr) {
                tap->consume(hpMix.data(), mixed, kMasterMixSampleRateHz);
            }
        }
        if (m_headphonesMixTapCallsInFlight.fetch_sub(1, std::memory_order_seq_cst) == 1) {
            m_headphonesMixTapCallsInFlight.notify_all();
        }
    }

    // iPhone app Task 76: each owner's taps, on their own gates. The owner
    // outputs were built in slot order, skipping slots without a tap, so
    // walk the slots the same way. A program tap takes the owner's two
    // sums added, in place (the speakers scratch is this owner's alone),
    // unless it takes the speakers' mix alone.
    {
        int built = 0;
        for (int k = 0; k < kMaxOwnerMixes && built < ownerCount; ++k) {
            OwnerMixSlot& slot = m_ownerMixes[static_cast<size_t>(k)];
            float* const speakers = m_ownerSpeakersScratch[static_cast<size_t>(k)].data();
            if (owners[static_cast<size_t>(built)].speakers != speakers) {
                continue;
            }
            ++built;
            float* const headphones = m_ownerHeadphonesScratch[static_cast<size_t>(k)].data();
            invokeMixTap(slot.headphones, headphones, mixed);
            if (!slot.programSpeakersOnly.load(std::memory_order_acquire)) {
                for (int i = 0; i < stereoFloats; ++i) {
                    speakers[i] += headphones[i];
                }
            }
            invokeMixTap(slot.program, speakers, mixed);
        }
    }

    // R-R3-45: the headphones output. No master volume or mute: design 6.3
    // puts both on the speakers. Same try_lock idiom as the speakers push
    // below, so a contending reopen drops this block instead of waiting.
    {
        std::unique_lock<std::mutex> hpLk(m_headphonesBusMutex, std::try_to_lock);
        if (hpLk.owns_lock()) {
            IAudioBus* headphonesBus = m_headphonesBus.get();
            if (headphonesBus != nullptr && headphonesBus->isOpen()) {
                publishRoleOutput(AudioRole::Headphones, *headphonesBus);
                // R-AUD-15: a bus with a clock matcher takes the 48 kHz
                // stereo mix itself and makes the device's format; the
                // converter is for a bus without one.
                if (headphonesBus->takesStereoMix() || m_headphonesConverter.passthrough()) {
                    headphonesBus->push(
                        reinterpret_cast<const char*>(hpMix.data()),
                        static_cast<qint64>(stereoFloats) * sizeof(float));
                } else {
                    const int hpSamples =
                        m_headphonesConverter.convert(hpMix.data(), mixed);
                    if (hpSamples > 0) {
                        headphonesBus->push(
                            reinterpret_cast<const char*>(m_headphonesConverter.output()),
                            static_cast<qint64>(hpSamples) * sizeof(float));
                    }
                }
            }
        }
    }

    // Headless Core speaker (JJ's ruling 2026-10-10, R-AUD-27): from here
    // on `mix` is only what the speakers bus plays. The master tap, the
    // headphones tap and bus and every owner tap have had their blocks
    // above, built from the masked sums, so they are what they were. A
    // Core with no window plays every receiver: the every-slice sum, each
    // slice at its own AF level, pan and mute, takes the masked sum's
    // place, and the master volume and mute below (the Core speaker's)
    // apply to it. A copy within the scratch sized off this thread: no
    // allocation, no lock.
    if (speakersPlayEvery) {
        std::copy(everySum.begin(), everySum.begin() + stereoFloats, mix.begin());
    }

    const float vol = m_masterVolume.load(std::memory_order_acquire);
    if (vol != 1.0f) {
        for (int i = 0; i < stereoFloats; ++i) {
            mix[i] *= vol;
        }
    }

    if (m_rxDiagnosticsEnabled) { measureRxAudio(m_speakerMixDiagnostics, mix.data(), stereoFloats); }

    // Radio codec (2026-09-30): the radio's own speaker out. Thetis hands
    // the receive audio mixer's output, every receiver and MON, to the
    // radio when the codec is the radio's (netInterface.c:1571-1575
    // [v2.10.3.15]):
    //   switch (pcm->audioCodecId)
    //   {
    //   case HERMES:
    //       SendpOutboundRx(OutBound);
    //       break;
    // which makes OutBound the output of audio mixer 0 (cmaster.c:408-412
    // [v2.10.3.15]: SetAAudioMixOutputPointer (0, 0, pcm->OutboundRx);),
    // at the AF volume, the mixer's own volume (cmaster.cs:954-957
    // [v2.10.3.15]):
    //   public static void CMSetAudioVolume(double volume)
    //   {
    //       cmaster.SetAAudioMixVolume((void*)0, 0, volume);
    //   }
    // Mixer 0 takes RX1, RX1S and RX2 whoever listens to them
    // (console.cs:27650-27664 [v2.10.3.15], UpdateAAudioMixerStates), and
    // MON on the same mixer (audio.cs:417-418 [v2.10.3.15]:
    // SetAAudioMixWhat(0, 0, WDSP.id(1, 0), mon)), so what the radio plays
    // while transmitting is the receivers plus the transmit monitor.
    // Here (JJ's ruling 2026-09-30): the mixer's radio sum, every receiving
    // slice whichever device owns it, both routes, and MON exactly while
    // this computer's outputs carry it: while a remote device holds
    // transmit MON stays off the radio's speaker as off the local ones
    // (Task 32). At the RADIO level, or silence while the RADIO is muted,
    // so the radio's stream never stops (R-SPK-01, R-SPK-02). The PC level
    // and mute stay on the speakers below; Thetis has one AF volume for
    // both (cmaster.cs:954-957 above), NereusSDR splits it.
    if (radioTapped) {
        const bool radioMuted = m_radioSpeakerMuted.load(std::memory_order_acquire);
        const float radioVol = m_radioSpeakerVolume.load(std::memory_order_acquire);
        if (radioMuted) {
            std::fill(radioSum.begin(), radioSum.begin() + stereoFloats, 0.0f);
        } else if (radioVol != 1.0f) {
            for (int i = 0; i < stereoFloats; ++i) {
                radioSum[static_cast<size_t>(i)] *= radioVol;
            }
        }
        invokeMixTap(m_radioOutputTap, radioSum.data(), mixed);
    }

    // Same snapshot idiom as the VAX tap: one load into a local so the
    // isOpen() guard and the push() observe the same IAudioBus.
    //
    // Master-mute gate (Sub-Phase 10 Task 10a): single atomic acquire
    // load per block. Gates the speakers push ONLY — the master-mix
    // accumulate() above and the VAX tap earlier in this method run
    // unconditionally, so 3rd-party apps consuming a VAX channel keep
    // receiving audio while the local monitor is muted. No alloc, no
    // logging — RT-safety preserved.  setMasterMuted(true) also flushes
    // the speakers bus's queued samples (issue #201) so already-buffered
    // pre-mute audio doesn't keep draining out the device after the
    // gate engages — see PortAudioBus::flush() and the call site in
    // setMasterMuted().
    //
    // Sub-Phase 12 live-reconfig: try_lock the speakers bus mutex only
    // around the push itself.  Previously this was held for the entire
    // rxBlockReady (including master-mix accumulate + VAX tap + volume
    // multiply), which meant a contending setSpeakersConfig on the GUI
    // thread dropped the whole block (~1.3 ms of audio) — audible pops.
    // Scoping down to just the push means a contending reconfig drops
    // at most the speakers-push step; the VAX tap and master-mix
    // accumulate keep running uninterrupted.
    if (!m_masterMuted.load(std::memory_order_acquire)) {
        std::unique_lock<std::mutex> speakersLk(m_speakersBusMutex,
                                                std::try_to_lock);
        if (speakersLk.owns_lock()) {
            IAudioBus* speakersBus = m_speakersBus.get();
            if (speakersBus != nullptr && speakersBus->isOpen()) {
                publishRoleOutput(AudioRole::Speakers, *speakersBus);
                // V-HW-8: the delay probe's click, into this block only,
                // after every gain and mute. One atomic load; off, the
                // block is untouched. A click starting in this block is
                // stamped just before its push.
                const bool probeOn = m_delayProbeEnabled.load(std::memory_order_acquire);
                if (probeOn && !m_delayProbeOnLastBlock) {
                    m_delayProbeClicker = AudioDelayProbeClicker{};
                }
                m_delayProbeOnLastBlock = probeOn;
                const bool clickStarts =
                    probeOn && m_delayProbeClicker.process(mix.data(), mixed, 2);
                // R-AUD-15: a bus with a clock matcher takes the 48 kHz
                // stereo mix itself; the converter is for a bus without.
                if (speakersBus->takesStereoMix() || m_speakersConverter.passthrough()) {
                    if (clickStarts) {
                        m_delayProbeLastClickNs.store(audioProbeNowNs(),
                                                      std::memory_order_release);
                    }
                    speakersBus->push(
                        reinterpret_cast<const char*>(mix.data()),
                        static_cast<qint64>(stereoFloats) * sizeof(float));
                } else {
                    // R-R3-23 (fix wave): the device's own rate and channel
                    // count, not the 48 kHz stereo mix read as if it were
                    // (a 96 kHz device played it at twice the speed, a mono
                    // one read interleaved stereo). Preallocated at open.
                    const int samples = m_speakersConverter.convert(mix.data(), mixed);
                    if (clickStarts) {
                        m_delayProbeLastClickNs.store(audioProbeNowNs(),
                                                      std::memory_order_release);
                    }
                    if (samples > 0) {
                        speakersBus->push(
                            reinterpret_cast<const char*>(m_speakersConverter.output()),
                            static_cast<qint64>(samples) * sizeof(float));
                    }
                }
            }
        }
        // A contending writer holding m_speakersBusMutex
        // (setSpeakersConfig, master-mute flush) silently drops the
        // current block.  The try_to_lock scope is narrowed to just
        // the push specifically to keep that drop window short and
        // bounded; we no longer trace mutex misses since the bench
        // confirmed the contention is rare enough to be inaudible.
    } else {
        // R-AUD-15: muted, a bus with a clock matcher is fed silence, the
        // block after the mute, so its writer applies the mute's flush at
        // once and its clock keeps matching the device (a matcher left
        // without writes runs dry and steps its size up).  A bus without
        // one is left as it always was: nothing is pushed.
        std::unique_lock<std::mutex> speakersLk(m_speakersBusMutex,
                                                std::try_to_lock);
        if (speakersLk.owns_lock()) {
            IAudioBus* speakersBus = m_speakersBus.get();
            if (speakersBus != nullptr && speakersBus->isOpen()) {
                publishRoleOutput(AudioRole::Speakers, *speakersBus);
            }
            if (speakersBus != nullptr && speakersBus->isOpen()
                && speakersBus->takesStereoMix()) {
                std::fill(mix.begin(), mix.begin() + stereoFloats, 0.0f);
                speakersBus->push(
                    reinterpret_cast<const char*>(mix.data()),
                    static_cast<qint64>(stereoFloats) * sizeof(float));
            }
        }
    }
}

void AudioEngine::publishRoleOutput(AudioRole role, const IAudioBus& bus)
{
    // DSP thread, under its own try-lock of the role's bus, so one writer
    // at a time.  Every bus's delayParts() reads atomics only, and its
    // format is fixed while it is open: stores only, no lock, no wait.
    const AudioDelayParts parts = bus.delayParts();
    const AudioFormat format = bus.negotiatedFormat();
    PublishedOutput& out = m_publishedOutput[roleIndex(role)];
    const std::uint32_t sequence = out.sequence.load(std::memory_order_relaxed);
    out.sequence.store(sequence + 1, std::memory_order_relaxed);   // odd: under way
    std::atomic_thread_fence(std::memory_order_release);
    out.busId.store(bus.instanceId(), std::memory_order_relaxed);
    out.matcherFillMs.store(parts.matcherFillMs, std::memory_order_relaxed);
    out.resamplerMs.store(parts.resamplerMs, std::memory_order_relaxed);
    out.deviceBufferMs.store(parts.deviceBufferMs, std::memory_order_relaxed);
    out.deviceLatencyMs.store(parts.deviceLatencyMs, std::memory_order_relaxed);
    out.sampleRate.store(format.sampleRate, std::memory_order_relaxed);
    out.channels.store(format.channels, std::memory_order_relaxed);
    out.sample.store(static_cast<int>(format.sample), std::memory_order_relaxed);
    out.atNs.store(audioProbeNowNs(), std::memory_order_relaxed);
    out.sequence.store(sequence + 2, std::memory_order_release);
}

bool AudioEngine::isPcMicSelected() const noexcept
{
    return m_micSourceWantsPc.load(std::memory_order_acquire);
}

bool AudioEngine::isPcMicOverrideActive() const noexcept
{
    // Combined selection/readiness query for callers that need both:
    //   - the user explicitly selected MicSource::Pc (m_micSourceWantsPc)
    //   - we have an open TX-input bus to pull from
    // Worker source routing uses isPcMicSelected() independently of readiness.
    if (!isPcMicSelected()) {
        return false;
    }
    const IAudioBus* bus = txInputSource();
    return (bus != nullptr) && bus->isOpen();
}

void AudioEngine::onMicSourceChanged(bool selectedSourceIsPc)
{
    m_micSourceWantsPc.store(selectedSourceIsPc, std::memory_order_release);
}

bool AudioEngine::isVaxMicOverrideActive() const noexcept
{
    // Phase VAX-TX (eager-borg-d64bed, 2026-05-06).  Both conditions must
    // hold for the worker to overlay VAX TX samples on radio mic samples:
    //   - the user explicitly selected MicSource::Vax (m_micSourceWantsVax)
    //   - the VAX TX bus exists and is open (so pullVaxTxMic has somewhere
    //     to read from)
    if (!m_micSourceWantsVax.load(std::memory_order_acquire)) {
        return false;
    }
    return (m_vaxTxBus != nullptr) && m_vaxTxBus->isOpen();
}

void AudioEngine::onMicSourceChangedVax(bool selectedSourceIsVax)
{
    m_micSourceWantsVax.store(selectedSourceIsVax, std::memory_order_release);
}

int AudioEngine::pullTxMic(float* dst, int n)
{
    // Plan: 3M-1b E.1. Pre-code review §0.3 (PcMicSource arch).
    // R-R3-36: the capture reader (or an injected test bus); the reader
    // returns nothing unless capture is Ready.
    IAudioBus* const bus = txInputSource();
    if (bus == nullptr || dst == nullptr || n <= 0) {
        return 0;
    }

    const AudioFormat fmt = bus->negotiatedFormat();
    const int channels = (fmt.channels > 0) ? fmt.channels : 1;

    int bytesPerSample = 0;
    if (fmt.sample == AudioFormat::Sample::Int16) {
        bytesPerSample = 2;
    } else if (fmt.sample == AudioFormat::Sample::Float32) {
        bytesPerSample = 4;
    } else {
        // Int24 and Int32 are not supported on the TX-mic path.
        qCWarning(lcAudio) << "pullTxMic: unsupported sample format"
                           << static_cast<int>(fmt.sample);
        return 0;
    }

    // To produce n mono output samples we need n * channels source samples.
    const int needSrcSamples = n * channels;
    const qint64 needBytes = static_cast<qint64>(needSrcSamples) * bytesPerSample;

    // thread_local scratch avoids heap allocation on every audio-thread call.
    // Grows once per thread; zero-alloc thereafter.
    static thread_local std::vector<char> scratch;
    if (static_cast<qint64>(scratch.size()) < needBytes) {
        scratch.resize(static_cast<size_t>(needBytes));
    }

    const qint64 gotBytes = bus->pull(scratch.data(), needBytes);
    if (gotBytes <= 0) {
        return 0;
    }

    const int gotSrcSamples = static_cast<int>(gotBytes / bytesPerSample);
    const int gotMonoSamples = gotSrcSamples / channels;

    if (fmt.sample == AudioFormat::Sample::Int16) {
        const int16_t* src = reinterpret_cast<const int16_t*>(scratch.data());
        for (int i = 0; i < gotMonoSamples; ++i) {
            // Take left channel (index 0 in each interleaved frame).
            dst[i] = static_cast<float>(src[i * channels]) / 32768.0f;
        }
    } else {
        // Float32
        const float* src = reinterpret_cast<const float*>(scratch.data());
        for (int i = 0; i < gotMonoSamples; ++i) {
            dst[i] = src[i * channels];
        }
    }

    // Recording plan Task 12 (imported feature): a copy for the microphone
    // clip tap, before any processing. Lock-free and allocation-free; a copy
    // that does not fit is dropped, and what goes to the transmitter is
    // unchanged.
    if (gotMonoSamples > 0 && m_txMicClipTapOn.load(std::memory_order_acquire)) {
        m_txMicClipTapRateHz.store(fmt.sampleRate > 0 ? fmt.sampleRate : 48000,
                                   std::memory_order_release);
        (void)m_txMicClipTap.tryPush(dst, gotMonoSamples);
    }

    // Phase 3M-1c TX pump architecture redesign (2026-04-29): no
    // accumulator side effects.  TxWorkerThread::onPumpTick is the
    // sole caller and uses the returned sample count directly.

    return gotMonoSamples;
}

void AudioEngine::setTxMicClipTap(bool on)
{
    if (on && !m_txMicClipTapOn.load(std::memory_order_acquire)) {
        // The reader's side: what an earlier recording left goes first.
        std::array<float, 4096> scratch{};
        while (m_txMicClipTap.pop(scratch.data(), static_cast<int>(scratch.size())) > 0) {
        }
    }
    m_txMicClipTapOn.store(on, std::memory_order_release);
}

int AudioEngine::drainTxMicClipTap(float* dst, int n)
{
    return m_txMicClipTap.pop(dst, n);
}

int AudioEngine::pullVaxTxMic(float* dst, int n)
{
    return pullVaxTxMicImpl(dst, n, 0);
}

int AudioEngine::pullVaxTxMicKeepingBacklog(float* dst, int n, int maxBacklogFrames)
{
    return pullVaxTxMicImpl(dst, n, std::max(1, maxBacklogFrames));
}

int AudioEngine::pullVaxTxMicImpl(float* dst, int n, int maxBacklogFrames)
{
    // VaxTxMicSource → CompositeTxMicRouter → TxChannel mic input.
    // Closes the AudioEngine.cpp:306 TODO ("pull TX audio from
    // m_vaxTxBus when [...] consumer that pulls from m_vaxTxBus / mic
    // lives — Sub-Phase 9").
    //
    // VAX TX shm is fixed at 48 kHz stereo float32 by the
    // plugin↔CoreAudioHalBus contract (see makePCMFormat in
    // hal-plugin/NereusSDRVAX.cpp + CoreAudioHalBus negotiated
    // format).  We assume that contract here — if a Linux backend
    // ever negotiates a different format, this method will need the
    // same dispatch shape as pullTxMic.
    if (m_vaxTxBus == nullptr || dst == nullptr || n <= 0) {
        return 0;
    }
    if (!m_vaxTxBus->isOpen()) {
        return 0;
    }

    constexpr int kVaxTxChannels        = 2;
    constexpr int kVaxTxBytesPerSample  = static_cast<int>(sizeof(float));
    constexpr int kVaxTxBytesPerFrame   = kVaxTxChannels * kVaxTxBytesPerSample;

    // To produce n mono output samples we pull n stereo frames.
    const qint64 needBytes = static_cast<qint64>(n) * kVaxTxBytesPerFrame;

    // thread_local scratch avoids heap allocation on every audio-thread call.
    // Grows once per thread; zero-alloc thereafter.
    static thread_local std::vector<char> scratch;
    if (static_cast<qint64>(scratch.size()) < needBytes) {
        scratch.resize(static_cast<size_t>(needBytes));
    }

    const qint64 gotBytes = maxBacklogFrames > 0
        ? m_vaxTxBus->pullKeepingBacklog(scratch.data(), needBytes,
                                         qint64(maxBacklogFrames) * kVaxTxBytesPerFrame)
        : m_vaxTxBus->pull(scratch.data(), needBytes);
    if (gotBytes <= 0) {
        return 0;
    }

    const int gotFrames = static_cast<int>(gotBytes / kVaxTxBytesPerFrame);
    const float* src = reinterpret_cast<const float*>(scratch.data());
    // VAC's TX preamp, as Thetis applies it in ivac.c:129-143. Read once so
    // a UI change takes effect on the next block, not mid-buffer.
    const float vaxGain = m_vaxTxGain.load(std::memory_order_acquire);

    // Stereo → mono via 0.5 * (L + R).  Apps writing to "NereusSDR
    // TX" send stereo (FreeDV/WSJT-X usually mirror to both channels);
    // averaging is the conservative downmix that preserves level when
    // both channels carry the same content and avoids one-sided clipping
    // when only one channel is active.
    for (int i = 0; i < gotFrames; ++i) {
        const float l = src[i * 2];
        const float r = src[i * 2 + 1];
        dst[i] = 0.5f * (l + r) * vaxGain;
    }
    return gotFrames;
}

void AudioEngine::setVolume(float volume)
{
    volume = std::clamp(volume, 0.0f, 1.0f);
    // acq_rel pairs with the DSP-thread acquire load in rxBlockReady on
    // weak memory models (ARM / Apple Silicon); release alone would not
    // synchronize the read-side observation order here.
    const float prev = m_masterVolume.exchange(volume, std::memory_order_acq_rel);
    if (prev != volume) {
        emit volumeChanged(volume);
    }
}

void AudioEngine::setRadioSpeakerVolume(float linear)
{
    // R-SPK-03: percent / 100, clamped as setVolume. Same acq_rel pairing
    // as setVolume with the once-per-block acquire load in rxBlockReady.
    linear = std::clamp(linear, 0.0f, 1.0f);
    const float prev = m_radioSpeakerVolume.exchange(linear, std::memory_order_acq_rel);
    if (prev != linear) {
        emit radioSpeakerVolumeChanged(linear);
    }
}

void AudioEngine::setRadioSpeakerMuted(bool muted)
{
    // R-SPK-02: no flush. rxBlockReady zero-fills the radio's blocks while
    // muted; the radio's ring keeps its cushion and its stream keeps
    // running.
    const bool prev = m_radioSpeakerMuted.exchange(muted, std::memory_order_acq_rel);
    if (prev != muted) {
        emit radioSpeakerMutedChanged(muted);
    }
}

void AudioEngine::setMasterMuted(bool muted)
{
    // Same acq_rel / acquire pairing as setVolume above — the
    // DSP-thread read in rxBlockReady uses acquire; a plain release
    // would not synchronize the read-side observation order on weak
    // memory models.
    const bool prev = m_masterMuted.exchange(muted, std::memory_order_acq_rel);
    if (prev == muted) {
        return;
    }

    // Issue #201 (macOS Intel / Core Audio): on the false→true
    // transition, drop any samples already queued in the speakers bus's
    // internal ring.  rxBlockReady's mute gate stops NEW pushes, but
    // the PortAudio output ring (1 s capacity — see PortAudioBus.cpp)
    // can hold up to a second of pre-mute audio that would otherwise
    // keep playing out the device after the click, surfacing as a
    // ~1 s "echo" tail.  The flush atomically equalizes the ring's
    // read/write cursors so the next paCallback iteration sees no
    // unread samples and outputs silence.  No flush on unmute — the
    // DSP thread resuming pushes is enough, and a flush there would
    // create an audible click.
    //
    // Hold m_speakersBusMutex around the flush so a concurrent
    // setSpeakersConfig (which tears down + rebuilds m_speakersBus)
    // can't free the bus out from under us.  rxBlockReady try_locks
    // this same mutex; ≤1 ms of dropped speakers-push from contention
    // here is inaudible (and only happens on the rare race of mute +
    // device-reconfigure simultaneously).
    if (muted) {
        std::lock_guard<std::mutex> lk(m_speakersBusMutex);
        if (m_speakersBus) {
            m_speakersBus->flush();
        }
    }

    emit masterMutedChanged(muted);
}

// Plan: 3M-1b E.4. Pre-code review §10.3 + §10.4.
void AudioEngine::setMoxState(bool active)
{
    // Take the gated slice out of the mixer's readiness barrier for the
    // duration of the transmission, and put it back afterwards.
    //
    // This is where Thetis does it too: console.cs:27650-27771 [v2.10.3.15]
    // calls SetAAudioMixStates on every MOX transition, dropping RX1 / RX1S /
    // RX2 from the mix and restoring them on unkey. Doing it here rather than
    // on the audio thread is what makes that possible for us: setSliceStreaming
    // takes the slice-map mutex, and CLAUDE.md forbids locking in rxBlockReady.
    //
    // Without this, rxBlockReady's MOX gate would stop feeding a slice that is
    // still a barrier member, and the drain would wait on it for the whole
    // transmission, silencing every other slice. The earlier fix for that fed
    // the gated slice silence from the audio thread instead, which worked but
    // churned the slice's ring on every transition (ensureRing, drop-oldest,
    // and up to kRingBlocks of stale silence queued ahead of the real audio on
    // unkey). Withdrawing membership leaves the ring completely untouched.
    // Remember exactly which slice was withdrawn and re-admit that same one,
    // rather than consulting mutable listening focus on the way out. The
    // active slice can change during a transmission, and
    // withdrawing X then re-admitting Y would strand X out of the mix with
    // nothing to put it back: it would stay silent until something else
    // re-admitted it, which is what "does not restore until the flag is
    // retuned" looks like from the operator's seat.
    //
    // Routed through AudioEngine::setSliceStreaming rather than straight at
    // m_masterMix, so the anti-VOX mixer is withdrawn and re-admitted in the
    // same breath. Poking one mixer directly is how the two would drift
    // apart, and a slice left enrolled in the anti-VOX barrier alone would
    // wedge that mix for the whole transmission.
    if (active) {
        // Duplicate true edges are possible when a release walk is cancelled
        // by an immediate re-key. Keep the original key-down identity rather
        // than releasing and re-sampling mutable UI focus.
        if (m_moxWithdrawnSlice.load(std::memory_order_acquire) < 0
            && m_radio != nullptr) {
            if (SliceModel* const slice = m_radio->txBoundSlice()) {
                const int sliceId = slice->sliceIndex();
                setSliceStreaming(sliceId, false);
                m_moxWithdrawnSlice.store(sliceId, std::memory_order_release);
            }
        }
        m_moxActive.store(true, std::memory_order_release);
        return;
    }

    m_moxActive.store(false, std::memory_order_release);
    const int withdrawn =
        m_moxWithdrawnSlice.exchange(-1, std::memory_order_acq_rel);
    if (withdrawn >= 0) {
        setSliceStreaming(withdrawn, true);
    }
}

void AudioEngine::onActiveSliceChanged()
{
    // Listening focus is independent of transmit authority. The bound slice
    // captured at key-down remains gated until key-up, so an active-slice
    // change requires no mixer membership update.
}

// Plan: 3M-1b E.2. Pre-code review §4.4.
void AudioEngine::setTxMonitorEnabled(bool enabled)
{
    // Same acq_rel / acquire pairing as setMasterMuted above — the
    // audio-thread read in E.3's txMonitorBlockReady uses acquire; a
    // plain release would not synchronize on weak memory models (ARM /
    // Apple Silicon).
    const bool prev = m_txMonitorEnabled.exchange(enabled, std::memory_order_acq_rel);
    if (prev == enabled) {
        return;  // idempotent
    }
    emit txMonitorEnabledChanged(enabled);
}

// Plan: 3M-1b E.2 + E.3. Pre-code review §4.4.
void AudioEngine::setTxMonitorVolume(float volume)
{
    const float clamped = std::clamp(volume, 0.0f, 1.0f);
    // Same acq_rel / acquire pairing as setVolume above.
    const float prev = m_txMonitorVolume.exchange(clamped, std::memory_order_acq_rel);
    if (prev == clamped) {
        return;  // idempotent (float == compared after clamp)
    }
    // Push the new gain into MasterMixer so accumulate() picks it up on
    // the next audio-thread call. setSliceGain acquires m_sliceMapMutex
    // (main-thread only; not called from the audio callback).
    m_masterMix.setSliceGain(kTxMonitorSlotId, clamped, 0.0f);
    emit txMonitorVolumeChanged(clamped);
}

// R-R3-45: the operator's MON output. The audio thread reads the atomic on
// the next monitor block and hands it to MasterMixer::accumulate, which
// ramps the slot out of one sum and into the other (the same crossfade a
// receiver gets when its route changes), so a change mid-transmission has
// no gap and no doubling. MON stays out of the anti-VOX mixer either way.
void AudioEngine::setTxMonitorOutput(TxMonitorOutput output)
{
    const bool headphones = output == TxMonitorOutput::Headphones;
    const bool prev =
        m_txMonitorToHeadphones.exchange(headphones, std::memory_order_acq_rel);
    if (prev == headphones) {
        return;  // idempotent
    }
    AppSettings::instance().setValue(
        QStringLiteral("audio/TxMonitor/Output"),
        headphones ? QStringLiteral("Headphones") : QStringLiteral("Speakers"));
    emit txMonitorOutputChanged(output);
}

void AudioEngine::setTxMonitorSampleRate(int hz)
{
    if (hz <= 0) {
        return;
    }
    m_txMonitorSampleRateHz.store(hz, std::memory_order_release);
}

// Plan: 3M-1b E.3. Pre-code review §4.3 + §4.4.
//
// Receives the transmit channel's output (its I leg) from
// TxChannel::sip1OutputReady via Qt::DirectConnection, on the transmit
// thread. When TX monitor is enabled it brings the mono block to the mix
// rate and queues it for the DSP thread; pumpTxMonitorHandoff() expands it
// to interleaved stereo (L = R = each sample) and accumulates it into
// MasterMixer at kTxMonitorSlotId. The per-slot gain is maintained by
// setTxMonitorVolume via MasterMixer::setSliceGain; accumulate() reads it
// atomically, so no per-sample multiply is needed here.
//
// Two things this block is not, and the mixer needs both:
//
//  - It is not at the mix rate. It is the transmit channel's output, at
//    the rate the radio takes its transmit I/Q: 192 kHz on Protocol 2, so
//    256 frames for every 64 the mixer plays. Mixed in as it stands, it
//    plays at a quarter of its speed and the ring discards three quarters
//    of it. Thetis registers the transmitter's mixer input at that rate
//    and resamples it in the mixer:
//    From Thetis cmaster.c:295-296 [v2.10.3.15]
//      for (i = 0; i < pcm->cmXMTR; i++)
//          pcm->aamix_inrates[pcm->cmRCVR * pcm->cmSubRCVR + i] = pcm->xmtr[i].ch_outrate;
//    From Thetis aamix.c:246-251 [v2.10.3.15]
//      EnterCriticalSection (&a->cs_in[stream]);
//      if (a->rsmp[stream]->run)
//      {
//          a->rsmp[stream]->in = data;
//          indata = a->resampbuff[stream];
//          xresample (a->rsmp[stream]);
//      }
//    Thetis's stream is I/Q, so it uses WDSP's complex resampler. Ours is
//    one leg, so it uses the float one from the same file (resample.c),
//    which designs its filter the same way: cutoff 0.45 of the lower rate.
//
//  - It is not on the DSP thread. MasterMixer's rings have one owner, the
//    DSP thread that drains them. So nothing here touches the mixer: the
//    block goes into m_txMonitorHandoff and the DSP thread takes it out.
//
// MON then joins the next drain. The hand-off is emptied at every drain,
// so it adds no delay of its own; the resampler's filter adds about
// 1.4 ms at 192 kHz, as Thetis's does.
//
// RT-safety contract:
//   - atomic acquire loads for m_txMonitorEnabled and the rate; no lock.
//   - No allocation after the first block at a rate and size: the
//     resampler and its output buffer are built once on this thread.
//   - tryPushCopy never waits. A block that finds the hand-off full (the
//     DSP thread has not drained for 85 ms) is dropped whole and counted.
void AudioEngine::txMonitorBlockReady(const float* samples, int frames)
{
    if (!m_txMonitorEnabled.load(std::memory_order_acquire)) {
        return;
    }
    if (samples == nullptr || frames <= 0) {
        return;
    }

    const float* mono = samples;
    int monoFrames = frames;
    const int inRate = m_txMonitorSampleRateHz.load(std::memory_order_acquire);
    if (inRate != kMasterMixSampleRateHz) {
#ifdef HAVE_WDSP
        if (m_txMonitorResampler != nullptr && m_txMonitorResamplerRateHz != inRate) {
            destroy_resampleFV(m_txMonitorResampler);
            m_txMonitorResampler = nullptr;
        }
        if (m_txMonitorResampler == nullptr) {
            m_txMonitorResampler = create_resampleFV(inRate, kMasterMixSampleRateHz);
            m_txMonitorResamplerRateHz = inRate;
            if (m_txMonitorResampler == nullptr) {
                return;
            }
        }
        // xresampleF writes at most one output more than the rate ratio
        // gives for the block (resample.c:309-340).
        const qint64 maxOut =
            static_cast<qint64>(frames) * kMasterMixSampleRateHz / inRate + 2;
        if (static_cast<qint64>(m_txMonitorResampled.size()) < maxOut) {
            m_txMonitorResampled.resize(static_cast<size_t>(maxOut));
        }
        int outFrames = 0;
        xresampleFV(const_cast<float*>(samples), m_txMonitorResampled.data(),
                    frames, &outFrames, m_txMonitorResampler);
        if (outFrames <= 0) {
            return;
        }
        mono = m_txMonitorResampled.data();
        monoFrames = outFrames;
#else
        // No WDSP, so no transmit channel and nothing to convert with.
        return;
#endif
    }

    const qint64 bytes =
        static_cast<qint64>(monoFrames) * static_cast<qint64>(sizeof(float));
    if (m_txMonitorHandoff.tryPushCopy(reinterpret_cast<const uint8_t*>(mono), bytes) == 0) {
        m_txMonitorDroppedFrames.fetch_add(static_cast<quint64>(monoFrames),
                                           std::memory_order_relaxed);
    }
}

// CW transmit (R-CW-39, D15): DSP thread, from drainMixes. Thetis runs
// xsidetone on the transmitter's output block and mixes its sidetone
// buffer as the monitor (cmaster.c:391-395 [v2.10.3.15]); here it fills the
// monitor slot instead, so it follows MON's level and output, and reaches a
// remote owner's mix as MON does. With several slices every slice's call
// drains (only the last one's sums), so only the frames the slot does not
// already hold are rendered: one block per period, never ahead of it. D15:
// it keeps running in QSK (Thetis silences it there because the radio
// mixes its own sidetone in; NereusSDR's operator may not be at the radio).
void AudioEngine::produceCwSidetone(int frames)
{
    const int want = std::min(frames, static_cast<int>(m_cwSidetoneScratch.size() / 2))
        - m_cwSidetoneQueued;
    if (want <= 0) {
        return;
    }
    if (!m_cwSidetone.render(m_cwSidetoneScratch.data(), want)) {
        m_cwSidetoneQueued = 0;
        return;
    }
    const bool toHeadphones = m_txMonitorToHeadphones.load(std::memory_order_acquire);
    // The slot's gain is MON's level (setTxMonitorVolume), applied in the
    // mix as it is for MON's own audio.
    m_masterMix.accumulate(kTxMonitorSlotId, m_cwSidetoneScratch.data(), want,
                           /*muted*/ false, toHeadphones);
    m_cwSidetoneQueued += want;
}

// DSP thread. The other half of txMonitorBlockReady: everything the
// transmit thread has queued goes into the monitor's mixer slot, so this
// drain mixes it. Called at the top of drainMixes, the only place the
// mixer is drained.
void AudioEngine::pumpTxMonitorHandoff()
{
    // R-R3-45: the operator's MON output rides in as the route, so the
    // mixer builds MON into the speakers sum or the headphones sum, never
    // both. Only m_masterMix: MON is never in the anti-VOX reference.
    const bool toHeadphones = m_txMonitorToHeadphones.load(std::memory_order_acquire);
    // One pass over the hand-off's capacity at most, so a transmit thread
    // that keeps filling it cannot hold this drain.
    constexpr int kMaxChunks =
        static_cast<int>(kTxMonitorHandoffBytes / sizeof(float)) / kTxMonitorPumpFrames;
    for (int chunk = 0; chunk < kMaxChunks; ++chunk) {
        const qint64 bytes = m_txMonitorHandoff.popInto(
            reinterpret_cast<uint8_t*>(m_txMonitorPumpMono.data()),
            static_cast<qint64>(sizeof(float)) * kTxMonitorPumpFrames);
        const int frames = static_cast<int>(bytes / static_cast<qint64>(sizeof(float)));
        if (frames <= 0) {
            return;
        }
        // Expand mono to interleaved stereo (L=R) so MasterMixer sees the
        // same format as RX blocks.
        for (int i = 0; i < frames; ++i) {
            const float sample = m_txMonitorPumpMono[static_cast<size_t>(i)];
            m_txMonitorPumpStereo[static_cast<size_t>(i) * 2 + 0] = sample;  // L
            m_txMonitorPumpStereo[static_cast<size_t>(i) * 2 + 1] = sample;  // R
        }
        // The slot's gain (= m_txMonitorVolume) was written by
        // setTxMonitorVolume via setSliceGain and is read atomically inside
        // accumulate(). No separate multiply needed here.
        m_masterMix.accumulate(kTxMonitorSlotId, m_txMonitorPumpStereo.data(), frames,
                               /*muted*/ false, toHeadphones);
        if (frames < kTxMonitorPumpFrames) {
            return;
        }
    }
}

void AudioEngine::setVaxRxGain(int channel, float gain)
{
    if (channel < 1 || channel > 4) {
        return;
    }
    gain = std::clamp(gain, 0.0f, 1.0f);
    const int idx = channel - 1;
    // Same acq_rel handshake as setVolume — pairs with the DSP-thread
    // acquire load in rxBlockReady.
    const float prev =
        m_vaxRxGain[idx].exchange(gain, std::memory_order_acq_rel);
    if (prev != gain) {
        emit vaxRxGainChanged(channel, gain);
    }
}

void AudioEngine::setVaxMuted(int channel, bool muted)
{
    if (channel < 1 || channel > 4) {
        return;
    }
    const int idx = channel - 1;
    const bool prev =
        m_vaxMuted[idx].exchange(muted, std::memory_order_acq_rel);
    if (prev != muted) {
        emit vaxMutedChanged(channel, muted);
    }
}

void AudioEngine::setVaxTxGain(float gain)
{
    gain = std::clamp(gain, 0.0f, 1.0f);
    const float prev = m_vaxTxGain.exchange(gain, std::memory_order_acq_rel);
    if (prev != gain) {
        emit vaxTxGainChanged(gain);
    }
}

float AudioEngine::vaxRxGain(int channel) const
{
    if (channel < 1 || channel > 4) {
        return 0.0f;
    }
    return m_vaxRxGain[channel - 1].load(std::memory_order_acquire);
}

bool AudioEngine::vaxMuted(int channel) const
{
    if (channel < 1 || channel > 4) {
        return false;
    }
    return m_vaxMuted[channel - 1].load(std::memory_order_acquire);
}

float AudioEngine::vaxRxLevel(int channel) const
{
    if (channel < 1 || channel > 4) {
        return 0.0f;
    }
    const IAudioBus* bus = m_vaxBus[channel - 1].get();
    if (bus == nullptr || !bus->isOpen()) {
        return 0.0f;
    }
    return bus->rxLevel();
}

bool AudioEngine::isVaxBusOpen(int channel) const
{
    if (channel < 1 || channel > 4) {
        return false;
    }
    const IAudioBus* bus = m_vaxBus[channel - 1].get();
    return bus != nullptr && bus->isOpen();
}

float AudioEngine::vaxTxLevel() const
{
    const IAudioBus* bus = m_vaxTxBus.get();
    if (bus == nullptr || !bus->isOpen()) {
        return 0.0f;
    }
    return bus->txLevel();
}

// ── PC Mic input level (3M-1b I.2) ───────────────────────────────────────────
//
// Provides a peak-amplitude readout from the TX input (R-R3-36: the capture
// supervisor's reader, whose level is the peak of the latest PCM record from
// the helper, or an injected test bus).  Lock-free read from the main thread.
//
// Returns 0.0f when capture is not Ready (no demand, still opening, or
// failed).
//
// Used by AudioTxInputPage's Test Mic VU bar (I.2) to show live mic level
// without opening a separate capture stream.

float AudioEngine::pcMicInputLevel() const
{
    const IAudioBus* bus = txInputSource();
    if (bus == nullptr || !bus->isOpen()) {
        return 0.0f;
    }
    return bus->txLevel();
}

// Sub-Phase 12 Task 12.4 — DSP sample-rate / block-size persistence.
// ---------------------------------------------------------------------------

void AudioEngine::setDspSampleRate(int rate)
{
    AppSettings::instance().setValue(QStringLiteral("audio/DspRate"),
                                     QString::number(rate));
    // TODO(sub-phase-12-dsp-live-apply): delegate to WdspEngine once
    // channel teardown/rebuild infrastructure is available.
    qCInfo(lcAudio) << "DspRate change queued — applied on next channel rebuild"
                    << "(requested:" << rate << "Hz)";
    emit dspSampleRateChanged(rate);
}

void AudioEngine::ensureMixScratchFrames(int frames)
{
    // R-R3-45 fix wave: owner thread. Grows the DSP thread's mix scratch
    // while no block is being mixed: the same close-then-drain gate
    // setSliceStreaming uses, so rxBlockReady never sees a vector being
    // replaced and never allocates itself.
    if (frames <= m_mixScratchFrames.load(std::memory_order_acquire)) {
        return;
    }
    m_mixAdmissionClosed.store(true, std::memory_order_seq_cst);
    unsigned inFlight = m_mixRegionsInFlight.load(std::memory_order_seq_cst);
    while (inFlight != 0) {
        m_mixRegionsInFlight.wait(inFlight, std::memory_order_seq_cst);
        inFlight = m_mixRegionsInFlight.load(std::memory_order_seq_cst);
    }
    const auto floats = static_cast<size_t>(frames) * 2;
    m_mixScratch.assign(floats, 0.0f);
    m_hpMixScratch.assign(floats, 0.0f);
    m_programScratch.assign(floats, 0.0f);
    m_radioOutScratch.assign(floats, 0.0f);
    m_everySliceScratch.assign(floats, 0.0f);
    m_avMixScratch.assign(floats, 0.0f);
    m_vaxScratch.assign(floats, 0.0f);
    m_rxLevelerScratch.assign(floats, 0.0f);
    m_cwSidetoneScratch.assign(floats, 0.0f);
    for (int k = 0; k < kMaxOwnerMixes; ++k) {
        m_ownerSpeakersScratch[static_cast<size_t>(k)].assign(floats, 0.0f);
        m_ownerHeadphonesScratch[static_cast<size_t>(k)].assign(floats, 0.0f);
    }
    m_mixScratchFrames.store(frames, std::memory_order_seq_cst);
    m_mixAdmissionClosed.store(false, std::memory_order_seq_cst);
}

void AudioEngine::setDspBlockSize(int blockSize)
{
    ensureMixScratchFrames(blockSize);
    AppSettings::instance().setValue(QStringLiteral("audio/DspBlockSize"),
                                     QString::number(blockSize));
    // TODO(sub-phase-12-dsp-live-apply): delegate to WdspEngine once
    // channel teardown/rebuild infrastructure is available.
    qCInfo(lcAudio) << "DspBlockSize change queued — applied on next channel rebuild"
                    << "(requested:" << blockSize << ")";
    emit dspBlockSizeChanged(blockSize);
}

// Sub-Phase 12 Task 12.4 — resetAudioSettings (addendum §2.5).
// ---------------------------------------------------------------------------

void AudioEngine::resetAudioSettings(bool operatorLocalOnly)
{
    auto& s = AppSettings::instance();
    const QStringList keys = s.allKeys();

    // Delete all audio/* keys (addendum §2.5).
    // slice/<N>/VaxChannel and tx/OwnerSlot are implicitly preserved because
    // they live under the "slice/" and "tx/" namespaces — no key can start
    // with both "audio/" and "slice/" simultaneously, so no explicit exclusion
    // guard is needed here.
    for (const QString& key : keys) {
        if (key.startsWith(QStringLiteral("audio/"))
            && (!operatorLocalOnly || classifySettingsKey(key) == SettingsScope::OperatorLocal)) {
            s.remove(key);
        }
    }

    // Force a speakers-bus rebuild from defaults.  ensureSpeakersOpen()
    // early-exits when the bus is already open, so the previous call here
    // left the pre-reset device/config live at runtime until the next app
    // restart.  setSpeakersConfig(empty) goes through applySpeakersConfig
    // which tears down and rebuilds under m_speakersBusMutex, and emits
    // speakersConfigChanged so MasterOutputWidget + AudioDevicesPage
    // refresh.  Empty deviceName → makeBus opens PortAudio's platform
    // default, matching addendum §2.5 "rebuild buses from seeded defaults".
    setSpeakersConfig(AudioDeviceConfig{});

    // R-R3-45: audio/Headphones/Enabled is gone with the rest, so the
    // headphones close (the default is off) and forget their device.
    m_headphonesConfig = AudioDeviceConfig{};
    setHeadphonesEnabled(false);
    // Native audio plan Task 7: the supervisor forgets the device too.
    if (m_streamSupervisor) {
        m_streamSupervisor->setChoice(AudioRole::Headphones, withDefaultEngine(m_headphonesConfig));
    }
    emit headphonesConfigChanged(AudioDeviceConfig{});
    // R-R3-45: audio/TxMonitor/Output went too, so MON is back on the
    // speakers. Not through setTxMonitorOutput(), which would write the
    // key straight back.
    if (m_txMonitorToHeadphones.exchange(false, std::memory_order_acq_rel)) {
        emit txMonitorOutputChanged(TxMonitorOutput::Speakers);
    }

    // Rebuild each VAX bus as well — previously we only emitted the config-
    // changed signal, but rxBlockReady kept pushing audio to whatever bus
    // was live pre-reset (stale BYO PortAudio bus, or the prior native HAL
    // bus tied to the wiped settings).  Mirror the setVaxConfig native-HAL
    // fallback contract: on Mac/Linux re-mint the platform HAL bus; on
    // Windows leave the slot null until the user picks a device.
    for (int ch = 1; ch <= 4; ++ch) {
        const int idx = ch - 1;
        {
            std::lock_guard<std::mutex> busLock(m_vaxBusMutex[idx]);
            m_vaxBus[idx].reset();
#if defined(Q_OS_MAC) || defined(Q_OS_LINUX)
            m_vaxBus[idx] = makeVaxBus(ch);
            if (m_vaxBus[idx]) {
                qCInfo(lcAudio) << "VAX" << ch
                                << "bus restored to native HAL (reset)"
                                << "[" << m_vaxBus[idx]->backendName() << "]";
            }
#endif
        }
        emit vaxBusOpenChanged(ch);  // R-R3-21: the output was rebuilt or closed
        emit vaxConfigChanged(ch, AudioDeviceConfig{});
    }
#if defined(Q_OS_WIN)
    // Native audio plan Task 7: no saved VAX device is left to open.
    if (m_streamSupervisor) {
        for (int ch = 1; ch <= 4; ++ch) {
            m_streamSupervisor->setChoice(vaxRole(ch), AudioDeviceConfig{});
        }
    }
#endif

    emit audioSettingsReset();

    qCInfo(lcAudio) << "Audio settings reset to defaults (all audio/* keys cleared)";
}

// ---------------------------------------------------------------------------
// Flow-state FSM (sub-PR-2 B.4)
//
// Tracks the audio pipeline health for the ConnectionSegment ♪ pip.
// Production wiring of QAudioSink::stateChanged → setFlowState lands with
// the segment integration in sub-PR-4 / D.2.
// ---------------------------------------------------------------------------

void AudioEngine::setFlowState(FlowState s)
{
    if (m_flowState == s) { return; }
    m_flowState = s;
    emit flowStateChanged(s);
}

void AudioEngine::simulateSuccessfulFeed()
{
    m_successiveUnderruns = 0;
    setFlowState(FlowState::Healthy);
}

void AudioEngine::simulateUnderrun()
{
    m_successiveUnderruns++;
    if (m_successiveUnderruns >= 3) {
        setFlowState(FlowState::Stalled);
    } else {
        setFlowState(FlowState::Underrun);
    }
}

void AudioEngine::simulatePersistentUnderrun()
{
    m_successiveUnderruns = 3;
    setFlowState(FlowState::Stalled);
}

} // namespace NereusSDR
