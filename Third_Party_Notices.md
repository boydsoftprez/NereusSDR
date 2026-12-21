# Third-Party Notices — NereusSDR

NereusSDR is distributed under the GNU General Public License, version 3
(root `LICENSE`). This file is the top-level third-party notice for the
project. The authoritative component table, pinned versions, source
locations and full licence texts are in
[`packaging/third-party-licenses/README.md`](packaging/third-party-licenses/README.md)
and that directory.

## Upstream projects

| Upstream | Use in NereusSDR | Licence | Notice |
| --- | --- | --- | --- |
| [Thetis](https://github.com/ramdor/Thetis) | C# to C++/Qt 6 port of logic, DSP integration, protocol and UI behaviour | GPL-2.0-or-later | `packaging/third-party-licenses/thetis.txt` |
| [mi0bot/Thetis-HL2](https://github.com/mi0bot/OpenHPSDR-Thetis) | Hermes Lite 2 discovery and capability ports | GPL-2.0-or-later | `packaging/third-party-licenses/mi0bot-thetis.txt` |
| [AetherSDR](https://github.com/ten9876/AetherSDR) | Qt 6 architectural template and derived files | GPL-3.0 | `packaging/third-party-licenses/aethersdr.txt` |
| [WDSP](https://github.com/TAPR/OpenHPSDR-wdsp) | Signal-processing engine | GPL-2.0-or-later | `packaging/third-party-licenses/wdsp.txt` |
| [PulseAudio](https://www.freedesktop.org/wiki/Software/PulseAudio/) | Selected libpulse ABI declarations for Linux VAX ownership control | LGPL-2.1-or-later | `packaging/third-party-licenses/pulseaudio.txt` |

Per-file attribution is recorded in
[`docs/attribution/THETIS-PROVENANCE.md`](docs/attribution/THETIS-PROVENANCE.md),
[`docs/attribution/WDSP-PROVENANCE.md`](docs/attribution/WDSP-PROVENANCE.md),
[`docs/attribution/AETHERSDR-PROVENANCE.md`](docs/attribution/AETHERSDR-PROVENANCE.md),
[`docs/attribution/thetis-contributor-index.md`](docs/attribution/thetis-contributor-index.md)
and [`docs/attribution/COMPLIANCE-INVENTORY.md`](docs/attribution/COMPLIANCE-INVENTORY.md).

## Components compiled into the binary

| Component | Role | Licence | Notice file |
| --- | --- | --- | --- |
| NereusSDR | Application | GPL-3.0 | root `LICENSE` |
| Qt 6 | GUI, network and audio framework | LGPL-3.0 (dynamic linking) | `packaging/third-party-licenses/qt6.txt` |
| FFTW3 | FFT library | GPL-2.0-or-later | `packaging/third-party-licenses/fftw3.txt`, `fftw3-notices.txt` |
| WDSP | DSP engine | GPL-2.0-or-later | `packaging/third-party-licenses/wdsp.txt`, `wdsp-notices.txt` |
| RADE | RADE digital voice modem | BSD-2-Clause | `packaging/third-party-licenses/rade.txt`, `rade-notices.txt` |
| r8brain-free-src | Sample-rate conversion for RADE transmit audio | MIT | `packaging/third-party-licenses/r8brain.txt`, `r8brain-notices.txt` |
| libspecbleach | NR4 noise reduction | LGPL-2.1-or-later | `packaging/third-party-licenses/libspecbleach.txt` |
| rnnoise | NR3 noise reduction and models | BSD-3-Clause | `packaging/third-party-licenses/rnnoise.txt`, `rnnoise-notices.txt` |
| DeepFilterNet | DFNR noise reduction and model | Apache-2.0 OR MIT | `packaging/third-party-licenses/deepfilternet.txt`, `deepfilternet-crates.txt` |
| PortAudio | Audio device input and output | MIT | `packaging/third-party-licenses/portaudio.txt`, `portaudio-notices.txt` |
| Steinberg ASIO SDK | ASIO driver loading and entry points (Windows) | GPL-3.0-only under the SDK's GPL-3.0 option; host helper files carry a BSD-style notice | `packaging/third-party-licenses/asiosdk.txt`, `asiosdk-notices.txt` |
| nlohmann json | JSON parsing for libdatachannel | MIT | `packaging/third-party-licenses/nlohmann-json.txt` |
| zlib | Compression for stored equaliser settings (Windows) | Zlib | `packaging/third-party-licenses/zlib.txt` |
| libASPL | macOS VAX audio driver | MIT | `packaging/third-party-licenses/libaspl.txt` |
| libdatachannel | DTLS/SCTP and SRTP media transport | MPL-2.0 | `packaging/third-party-licenses/libdatachannel.txt`, `libdatachannel-notices.txt` |
| libjuice | ICE backend for libdatachannel | MPL-2.0 | `packaging/third-party-licenses/libjuice.txt`, `libjuice-notices.txt` |
| plog | libdatachannel logging | MIT | `packaging/third-party-licenses/plog.txt` |
| usrsctp | SCTP implementation for libdatachannel | BSD-3-Clause | `packaging/third-party-licenses/usrsctp.txt`, `usrsctp-notices.txt` |
| libsrtp | SRTP implementation for libdatachannel | BSD-3-Clause | `packaging/third-party-licenses/libsrtp.txt`, `libsrtp-notices.txt` |
| OpenSSL 3 | Certificate, DTLS and application cryptography | Apache-2.0 | `packaging/third-party-licenses/openssl.txt` |
| Opus | Audio codec | BSD-3-Clause | `packaging/third-party-licenses/opus.txt`, `opus-notices.txt` |
| Mbed TLS | DTLS/SRTP cryptography (iPhone and iPad app) | Apache-2.0 | `packaging/third-party-licenses/mbedtls.txt` |
| RtMidi | MIDI controller input (desktop) | MIT | `packaging/third-party-licenses/rtmidi.txt` |
| hidapi | USB tuning knobs and controllers (desktop) | BSD-style | `packaging/third-party-licenses/hidapi.txt` |
| libsodium | Pairing key exchange cryptography | ISC | `packaging/third-party-licenses/libsodium.txt`, `libsodium-notices.txt` |
| SPAKE2+EE | Pairing key exchange | BSD-2-Clause | `packaging/third-party-licenses/spake2-ee.txt` |

## Deck plugins

| Component | Role | Licence | Notice file |
| --- | --- | --- | --- |
| ws | WebSocket client for the Elgato and Ulanzi plugins | MIT | `packaging/third-party-licenses/ws.txt` |
| Ulanzi Studio plugin SDK | Ulanzi plugin connection and settings page | Apache-2.0 | `packaging/third-party-licenses/ulanzi-sdk.txt` |

## Licence texts and source

- Full licence texts ship in
  [`packaging/third-party-licenses/`](packaging/third-party-licenses/):
  `GPLv3.txt`, `GPLv2.txt`, `LGPLv3.txt`, `LGPLv2.1.txt`, `MPLv2.txt`,
  `Apache-2.0.txt` and each component's own notice file.
- The complete component/source table, pinned versions and build sources are
  in [`packaging/third-party-licenses/README.md`](packaging/third-party-licenses/README.md).
- [`scripts/check-third-party-licenses.py`](scripts/check-third-party-licenses.py)
  verifies that every vendored or fetched third-party library has a row and
  that every named notice file exists.
- The third-party files that carry their own copyright or licence notices
  are recorded separately in each `*-notices.txt` file.

## Source and GPL compliance

- NereusSDR is distributed as a whole under GPLv3. Upstream-derived files
  that carry a GPL-2.0-or-later grant keep that grant, and a recipient may
  elect GPLv2 or any later GPL version for those files. See
  [`LICENSE-NOTICE`](LICENSE-NOTICE).
- Richard Samphire's dual-licensing reservation for his own contributions is
  reproduced in [`LICENSE-DUAL-LICENSING`](LICENSE-DUAL-LICENSING).
- If you distribute NereusSDR binaries, provide the corresponding source for
  the GPL and LGPL components as those licences require.
- Qt is dynamically linked under LGPL-3.0; the Qt libraries and their
  licence terms are available from the Qt project.

## No endorsement

NereusSDR is not affiliated with or endorsed by Apache Labs, FlexRadio
Systems, ramdor/Thetis, the OpenHPSDR project, or any of the authors and
projects named above. The names are recorded for attribution only.
