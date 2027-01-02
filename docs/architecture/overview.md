# NereusSDR Architecture Overview

## Layer Diagram

```
+---------------------------------------------+
|                  GUI Layer                    |
|  MainWindow, SpectrumWidget, VfoWidget, etc. |
+---------------------------------------------+
|                Model Layer                    |
|  RadioModel, SliceModel, PanadapterModel     |
+---------------------------------------------+
|                 Core Layer                    |
|  RadioDiscovery, RadioConnection, AudioEngine |
|  WdspEngine, AppSettings                     |
+---------------------------------------------+
|              Protocol Layer                   |
|  OpenHPSDR P1 (UDP 1024), P2 (UDP multi-port)|
+---------------------------------------------+
|                DSP Layer                      |
|  WDSP (demod, AGC, NR, NB, ANF, PureSignal) |
|  FFTW3 (spectrum FFT)                        |
+---------------------------------------------+
```

## Key Architectural Difference from AetherSDR

In AetherSDR, the FlexRadio does most DSP and sends:
- Decoded audio (PCM) for speakers
- FFT bin data for spectrum display
- Waterfall tile images for waterfall display

In NereusSDR, the OpenHPSDR radio sends only:
- Raw I/Q samples (24-bit, from the ADC)
- Feedback data (forward power, SWR, etc.)

**The client does ALL signal processing:**
1. I/Q samples -> WDSP -> Demodulated audio
2. I/Q samples -> FFTW3 -> FFT bins -> GPU rendering -> Spectrum/Waterfall
3. I/Q samples -> WDSP -> PureSignal feedback processing

This means:
- Client CPU/GPU usage is significantly higher than AetherSDR
- Multiple receivers require multiple WDSP channels (each is an independent DSP pipeline)
- Spectrum/waterfall quality is limited by client FFT size and GPU rendering performance
- PureSignal feedback loop runs entirely on the client

## Current station arrangement

The Core owns OpenHPSDR transport, station settings, baseband DSP, spectra,
receiver allocation and transmit authority. A GUI renders the operator's
console and exchanges controls, microphone audio and processed station data.
A desktop can run both together; `nereusd` runs the Core headlessly beside
the radio for a desktop GUI or the native Swift/SwiftUI iPhone/iPad app.
Both use the Core's station identity, receiver/TX authority and processed data.
Compatible Linux SBC deployments
include a Raspberry Pi inside an ANAN-G2; development testing used a
Raspberry Pi 4 and a Radxa Rock 5C with 2 GB RAM.

For different networks, the RV signalling service registers Cores, introduces
clients, passes connection candidates and provides pairing mailboxes/relay
credentials. The Core authenticates the device and authorizes its actions.
IPv4/IPv6 station addresses, dual-family LAN discovery and connection
selection support direct and RV-assisted paths, including mobile/CGNAT
networks. The session uses its own direct, TURN or WebSocket-relayed path. See the
[operator explanation](../../README.md#one-station-several-ways-to-operate) and
[RV installation guide](../../rendezvous/README.md). The R1 implementation
notes and historical flow examples below describe the extraction foundation.

## Station logbook (not released)

The Core holds the station's one log and runs the services that keep it in
step. Desktops and phones keep their own copy, work from it without the Core,
and send their changes when it returns. LoTW signing and WSJT-X listening run
on the operator's computer. Log and network work stays off the audio, DSP and
connection threads. Nothing in the logbook keys the radio. Operator
instructions are in the [logbook guide](../manual/22-logbook.md); the design is in
[the station logbook design](2026-12-22-station-logbook-design.md).

## Core/GUI split and the headless daemon (remote-daemon R1)

Moved from CLAUDE.md.

The rule these exist to enforce: **nothing under `src/core/` or `src/models/` may
include a GUI header.** `tst_core_has_no_gui_includes` fails the build if that
breaks. Before adding a GUI type to a core class, extract an interface instead,
the way `ISpectrumSink` did.

* `ISpectrumSink` (`src/core/spectrum/ISpectrumSink.h`): abstract sink `RadioModel` pushes spectrum-adjacent state through, so it no longer includes `gui/SpectrumWidget.h`. `SpectrumWidget` implements it. Also houses the `WfColorScheme` and `AverageMode` display enums.
* `SpectrumDetector` / `SpectrumAvenger` (`src/core/spectrum/`): relocated verbatim from `src/gui/spectrum/`. WDSP `detector()` / `avenger()` ports; bin-to-pixel reduction and frame averaging.
* `SpectrumReducer` (`src/core/spectrum/SpectrumReducer.h`): crop-and-reduce stage, detector then avenger, configured by an injected `ReducerConfig` with no AppSettings dependency. `reduce()` writes into a **caller-owned out-parameter**; do not change it back to returning a reference, that aliases the caller's buffer and costs a detach every frame on the render hot path.
* `FftEnginePool` (`src/core/spectrum/FftEnginePool.h`): per-stream `FFTEngine` lifecycle plus worker-thread parking, previously inline in `MainWindow`. Note `setConfigForNewStreams()` is the live path; `setConfig()` overwrites existing engines and has no production caller.
* `FftTopology` (`src/core/spectrum/FftTopology.h`): which streams each consumer subscribes to, as data rather than as state living inside `PanadapterStack`. `applyTo(FFTRouter&)` is a full rebuild. Many streams per consumer.
* `CoreInit` (`src/core/CoreInit.h`): the process setup both binaries share (settings load, schema migrations, logging). `initialize(profile)` / `shutdown()`, idempotent.
* `DaemonConfig` / `DaemonApp` (`src/core/daemon/`): `/etc/nereusd.conf` parsing and the daemon's own lifecycle. A key that reaches `DaemonConfig` must reach behaviour too, or it does not belong in `packaging/nereusd.conf.sample`; a test pins the two key sets against each other.

## Thread Architecture

Every thread that exists today. The ones that keep time for the radio (the
connection, DSP, transmit and key threads) are placed and raised through
`ThreadPlacement` (`src/core/platform/ThreadPlacement.h`).

| Thread | Components |
|--------|-----------|
| **Main** | GUI rendering, RadioModel, all sub-models, user input |
| **Connection** (`ConnectionThread`) | RadioConnection (UDP I/O, protocol framing) |
| **DSP** (`DspThread`) | RxDspWorker: I/Q into WDSP, receive audio out |
| **WDSP channel workers** | WDSP's own per-channel threads |
| **Transmit pump** (`TxWorkerThread`) | Mic and VAX audio into the TX channel |
| **TX I/Q sender** | P1 EP2 sender / P2 TX I/Q sender, paced to the radio |
| **CWX sender** (`NereusCwxSender`) | CwxSender: CWX text, memories and the Key on the host key line, Thetis element timing |
| **CW serial key input** (`NereusCwSerialKey`) | CwSerialKeyInput: paddles, a straight key and a PTT line on a serial port's DSR and CTS, waiting for an edge (Linux TIOCMIWAIT, Windows WaitCommEvent, macOS a 1 ms poll) |
| **Spectrum** | FFT computation (FftEnginePool workers), waterfall data generation |
| **Wideband FFT** (`WidebandFftThread`) | The Core's wideband display FFT (nereusd) |
| **Waterfall ticker** (`WaterfallTickerThread`) | GUI waterfall row pacing |
| **RADE decoder** | RadeRx: FreeDV RADE receive |
| **Digital voice** | VoiceRx, one for each slice, and VoiceTx, one for the Core: NORA V2, PACE V1 and MONDRIAN decoders and encoder; one shared thread opens their models; MondrianTiming runs once after an update |
| **DSP control lanes** | Receive and transmit DSP setting changes off the main thread |
| **Remote TX cut guard** | RemoteTxCutGuard: cuts transmit when a remote link goes quiet |
| **Audio device catalogue** | AudioDeviceCatalog: device lists and system device notices |
| **Capture supervisor** | CaptureSupervisor and the `nereus-audio-capture` helper process (PC mic) |
| **Audio engine device threads** | Windows audio, ALSA, PipeWire and PulseAudio device callbacks |
| **Remote audio** | MicUplinkCollector, RemoteVaxFeeder, RemoteAudioReceiver, NereusMicRx |
| **Core send threads** | DaemonAudioSendThread, DaemonDisplaySendThread (nereusd) |
| **Log writer** | LogSink file writer |
| **MMIO worker** | MmioWorker: Saturn register access |
| **FFTW wisdom** (`WisdomThread`) | First-launch wisdom generation |
| **One-shot workers** | `QThread::create` jobs (file and network work that must not block the main thread) |

Cross-thread communication uses auto-queued signals exclusively. The one exception is the key line
(`CwKeyLine`): its bits are atomics a
writer thread sets and the connection reads per frame.

## Audio engines and device lists

Audio output and input go through one engine per system, chosen by the
operator under Setup > Audio, with PortAudio kept for the older drivers.

* **Engines** (`src/core/audio/`): Core Audio on macOS; Windows audio, shared
  and exclusive, and ASIO on Windows; PipeWire and PulseAudio on a Linux
  desktop; ALSA direct on the headless Linux Core. A saved device stores its
  engine, id, name, first channel (for an interface pair), mic channel and
  delay; the older keys stay readable and a one-time migration moves them.
* **Device catalogue** (`AudioDeviceCatalog`): lists every engine's devices
  on a thread of its own, never in a device callback. System notices (a
  device added, removed or made the default) are debounced there, and the
  main thread reads the result, so every list updates without Rescan.
* **Stream supervisor** (`AudioStreamSupervisor`): main thread. Decides which
  device each role opens (speakers, headphones, PC mic, VAX 1 to 4), retries,
  and reports each role's state. Speakers and headphones play on the system
  default while their device is missing or busy; the PC mic and VAX channels
  never move to another device on their own.
* **Clock matcher** (`DeviceRateMatcher`, `MatcherRing`): one per output
  device, between the DSP side and the device's clock. The two sides share a
  lock-free ring; the device callback takes no lock, allocates nothing and
  makes no system call. It also feeds the delay readout.
* **PC mic hand-off**: the microphone is owned by the `nereus-audio-capture`
  helper process. The window and the helper share a ring in shared memory
  (`CaptureShm`) with a wake signal, so a stuck device open never stalls the
  window. Keying with the mic missing is unchanged: voice-mode MOX is refused
  while the PC mic is not ready.
* **Core speaker**: a Core with a sound card plays its own speaker through
  its own engine; its volume, mute, device and state are mirrored to windows
  and phones that declare the `coreSpeaker` feature.

Design and requirements:
[2026-10-08-native-audio-engines-design.md](2026-10-08-native-audio-engines-design.md).

## Data Flow: RX Path

```
Radio (ADC) --UDP--> RadioConnection --signal--> RadioModel
                                                      |
                                                      v
                                                 WdspEngine (per-channel)
                                                 |          |
                                                 v          v
                                          AudioEngine   FFT/Spectrum
                                              |              |
                                              v              v
                                          Speakers      SpectrumWidget
```

### RX path in detail (P2, CTUN + zoom)

Moved from CLAUDE.md.

```
Radio (ADC) → UDP port 1037 (DDC2) → P2RadioConnection
    ↓ iqDataReceived(ddcIndex=2, interleaved float I/Q)
ReceiverManager::feedIqData(2) → maps DDC2 → receiver 0
    ↓ iqDataForReceiver(0, samples)
RadioModel lambda:
    ├── emit rawIqData(samples) → FFTEngine → SpectrumWidget
    ├── Deinterleave I/Q, accumulate 238 → 1024 samples
    └── RxChannel::processIq() → fexchange2() → decoded audio
        ↓
    AudioEngine::feedAudio() → float→int16 → m_rxBuffer
        ↓ 10ms timer drain
    QAudioSink (48kHz stereo Int16) → Speakers

FFT → Display (with zoom):
    FFTEngine emits N bins (full DDC bandwidth)
    → SpectrumWidget::updateSpectrum() stores in m_smoothed
    → visibleBinRange(N) maps m_centerHz ± m_bandwidthHz/2 to bin indices
      using m_ddcCenterHz + m_sampleRateHz for bin-to-frequency mapping
    → GPU/CPU renderer iterates only [firstBin..lastBin], stretched to full display
    → pushWaterfallRow() writes only visible bin subset to waterfall texture

User zooms (freq scale drag or Ctrl+scroll):
    m_bandwidthHz changes → visibleBinRange() narrows → immediate visual zoom
    On mouse release → bandwidthChangeRequested → MainWindow replans FFT size
    → FFTEngine delivers more bins → sharper resolution at new zoom level

User tunes VFO:
    VfoWidget (wheel/click/edit) → emit frequencyChanged(hz)
    → SliceModel::setFrequency(hz)
    → ReceiverManager::setReceiverFrequency(0, hz)
      → hardwareFrequencyChanged(DDC2, hz)
      → P2RadioConnection::setReceiverFrequency(2, hz) + Alex HPF/LPF update
      → sendCmdHighPriority() → radio retunes DDC NCO
```

## Data Flow: TX Path

```
Microphone --> AudioEngine --> WdspEngine (TX channel)
                                    |
                                    v
                              Modulated I/Q
                                    |
                                    v
                              RadioConnection --UDP--> Radio (DAC)
```
