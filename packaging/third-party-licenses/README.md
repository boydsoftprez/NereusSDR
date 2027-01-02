# Third-Party License Notices

NereusSDR binaries are shipped under GPL-3.0 (see root `LICENSE`). The
binary conveys a combined work that links or vendors the dependencies
listed below, each under its own licence. Full licence text for each
licence that governs code compiled into the binary ships in this
directory alongside NereusSDR's own `LICENSE`.

## Dependencies compiled into the binary

| Dependency | Role | Licence | Notice file | Full licence text |
| --- | --- | --- | --- | --- |
| NereusSDR | application | GPL-3.0 | (see root `LICENSE`) | `GPLv3.txt` |
| Qt 6 | GUI / network / audio framework | LGPL-3.0 (dynamic linking) | `qt6.txt` | `LGPLv3.txt` (+ `GPLv3.txt` by LGPL §4 reference) |
| FFTW3 | FFT library | GPL-2.0-or-later | `fftw3.txt`, `fftw3-notices.txt` | `GPLv2.txt` |
| WDSP | DSP engine | GPL-2.0-or-later | `wdsp.txt`, `wdsp-notices.txt` | `GPLv2.txt` |
| RADE (rade_c aae32b90) | RADE digital voice modem, built as the rade shared library | BSD-2-Clause | `rade.txt`, `rade-notices.txt` | `rade.txt` |
| NORA V2 7b4b3d1b | digital voice library by Pieter Ibelings (N4IP) and its bundled model | MIT | `nora.txt` | `nora.txt` |
| PACE V1 1564ab75 | digital voice library by Pieter Ibelings (N4IP) and its bundled model | MIT | `pace.txt` | `pace.txt` |
| MONDRIAN c3c62eeb | digital voice library by Pieter Ibelings (N4IP) and its bundled models; one change, listed in `third_party/mondrian/PROVENANCE.md` | MIT | `mondrian.txt` | `mondrian.txt` |
| Ham Digital Voice Detector ecf61c1e | names the digital voice mode heard on a slice; library by Pieter Ibelings (N4IP) | MIT | `dvdetect.txt` | `dvdetect.txt` |
| r8brain-free-src 5c44bebe | sample rate conversion for RADE transmit audio | MIT | `r8brain.txt`, `r8brain-notices.txt` | `r8brain.txt` |
| libspecbleach 0.2.0 (41d3f583) | NR4 noise reduction | LGPL-2.1-or-later | `libspecbleach.txt` | `LGPLv2.1.txt` |
| rnnoise 70f1d256 | NR3 noise reduction and its two bundled models | BSD-3-Clause | `rnnoise.txt`, `rnnoise-notices.txt` | `rnnoise.txt` |
| DeepFilterNet d375b2d8 | DFNR noise reduction library and its bundled model | Apache-2.0 OR MIT | `deepfilternet.txt`, `deepfilternet-crates.txt` | `deepfilternet-apache.txt`, `deepfilternet-mit.txt` |
| PortAudio v19.7.0 | audio device input and output | MIT | `portaudio.txt`, `portaudio-notices.txt` | `portaudio.txt` |
| Steinberg ASIO SDK 2.3.4 (Windows builds) | ASIO driver loading and the ASIO entry points for the ASIO engine, in the mic helper nereus-audio-capture | GPL-3.0-only (dual Steinberg ASIO License OR GPL-3.0, taken under GPL-3.0); the host helper files carry an embedded BSD-style notice | `asiosdk.txt`, `asiosdk-notices.txt` | `GPLv3.txt` |
| nlohmann json 55f93686 | JSON parsing for libdatachannel | MIT | `nlohmann-json.txt` | `nlohmann-json.txt` |
| zlib v1.3.1 (Windows builds) | compression for stored equaliser settings | Zlib | `zlib.txt` | `zlib.txt` |
| libASPL v3.1.2 (macOS audio driver) | the NereusSDR VAX audio driver installed by the macOS package | MIT | `libaspl.txt` | `libaspl.txt` |
| libdatachannel 0.24.5 | direct DTLS/SCTP and SRTP media transport (desktop/Core with OpenSSL; iPhone/iPad with Mbed TLS); each build applies five MPL-2.0 changes, listed with exact source paths in `libdatachannel.txt` | MPL-2.0 | `libdatachannel.txt`, `libdatachannel-notices.txt` | `MPLv2.txt` |
| libjuice | direct ICE backend for libdatachannel (desktop/Core and app); each build applies three MPL-2.0 patches to release TURN allocations, retain closing agents through bounded release/resolver completion, and retain the poll worker while finished agents own its registry (exact source paths in `libjuice.txt`) | MPL-2.0 | `libjuice.txt`, `libjuice-notices.txt` | `MPLv2.txt` |
| plog | libdatachannel logging dependency (desktop and app) | MIT | `plog.txt` | `plog.txt` |
| usrsctp | SCTP implementation for libdatachannel (desktop and app) | BSD-3-Clause | `usrsctp.txt`, `usrsctp-notices.txt` | `usrsctp.txt` |
| libsrtp | SRTP implementation for libdatachannel (desktop and app) | BSD-3-Clause | `libsrtp.txt`, `libsrtp-notices.txt` | `libsrtp.txt` |
| OpenSSL 3 | certificate, DTLS, and application cryptography | Apache-2.0 | `openssl.txt` | `Apache-2.0.txt` |
| Opus | audio codec (RADE on the desktop; receive audio and the microphone in the iPhone and iPad app) | BSD-3-Clause | `opus.txt` | `opus.txt` |
| Mbed TLS 3.6.7 | DTLS and SRTP cryptography for the media connection in the iPhone and iPad app (not in the desktop) | Apache-2.0 (dual Apache-2.0 OR GPL-2.0-or-later, taken under Apache-2.0) | `mbedtls.txt` | `Apache-2.0.txt` |
| RtMidi 6.0.0 | MIDI controller input in the desktop app (not in the Core); changed by one patch that lets CoreMIDI errors propagate, listed in `rtmidi.txt` | MIT | `rtmidi.txt` | `rtmidi.txt` |
| hidapi 0.15.0 | USB tuning knobs and controllers in the desktop app (not in the Core), under its BSD-style license choice | BSD-style | `hidapi.txt` | `hidapi.txt` |
| Steinberg audio plugin SDK 3.8.1 (vst3sdk) | loading audio effect plugins on receive, in the Core (desktop and `nereusd`), and building the test tree's sample plugin | MIT | `vst3sdk.txt` | `vst3sdk.txt` |
| libsodium 1.0.22 | the cryptography under the pairing code's key exchange (password hashing, the exchange's curve arithmetic, the confirmation boxes), in the desktop, the Core, and the iPhone and iPad app | ISC | `libsodium.txt`, `libsodium-notices.txt` | `libsodium.txt` |
| SPAKE2+EE (spake2-ee fd3ea61f) | the pairing code's key exchange, in the desktop, the Core, and the iPhone and iPad app | BSD-2-Clause | `spake2-ee.txt` | `spake2-ee.txt` |
| libftdi1 and libusb | USB BCD band data and the WaveNode meter on macOS and Linux | LGPL-2.1-only and LGPL-2.1-or-later | `ftdi.txt` | `LGPLv2.1.txt` |
| LAME (libmp3lame) | MP3 encoding of recordings on the Core, linked as a shared library | LGPL-2.0-or-later, used under LGPL-2.1 | `lame.txt` | `LGPLv2.1.txt` |
| minimp3 a2ad968c | MP3 decoding of recordings and voice keyer messages on the Core | CC0-1.0 (public domain dedication) | `minimp3.txt` | `minimp3.txt` |
| Natural Earth 1:110m land 4.1.0 and states 5.1.1 | outlines on the maps of the station logbook, in the desktop app and the iPhone and iPad app (data, not code) | public domain | `natural-earth.txt` | `natural-earth.txt` |
| flag-icons 7.9.0 | flags beside the countries of the station logbook in the desktop app, not in the Core and not in the iPhone and iPad app (pictures, not code) | MIT | `flag-icons.txt` | `flag-icons.txt` |
| SQLite 3.49.1 (as part of Qt 6.8.3; the system's own version in the Debian package and the Linux ARM AppImage) | the file the station logbook keeps its contacts in | public domain | `sqlite.txt` | `sqlite.txt` |
| Country file `cty.dat`, VER20260325, by Jim Reisert, AD1C | the country, continent and zones of a callsign, in the desktop app, the Core, and the iPhone and iPad app (data, not code) | the file states no licence terms | `cty-dat.txt` | none: the file states no terms |

## Libraries inside the deck plugins

These are not compiled into anything. They ship as plain files inside the plugins that run in
Elgato's app and Ulanzi Studio (`plugins/`). Provenance: `docs/attribution/WS-PROVENANCE.md`,
`docs/attribution/ULANZI-SDK-PROVENANCE.md`.

| Dependency | Role | Licence | Notice file | Full licence text |
| --- | --- | --- | --- | --- |
| ws 8.21.0 | WebSocket client the Elgato and Ulanzi plugins talk to their host app with | MIT | `ws.txt` | `ws.txt` |
| Ulanzi Studio plugin SDK 0.1.0 (`common-node`, `common-html`) | the Ulanzi plugin's connection to Ulanzi Studio, and its settings page | Apache-2.0 | `ulanzi-sdk.txt` | `Apache-2.0.txt` |

## Upstream projects whose code is ported into the binary

| Upstream | How used | Licence | Notice file |
| --- | --- | --- | --- |
| Thetis (ramdor/Thetis) | C# → C++/Qt6 port (logic, DSP integration, protocol, UI behaviour) | GPL-2.0-or-later | `thetis.txt` |
| mi0bot/Thetis-HL2 fork | HL2-specific discovery + capability ports | GPL-2.0-or-later | `mi0bot-thetis.txt` |
| AetherSDR (ten9876/AetherSDR) | Qt6 architectural template; ~45 derived files | GPL-3.0 | `aethersdr.txt` |
| PulseAudio v17.0 | Selected public libpulse ABI declarations for bounded Linux VAX ownership control | LGPL-2.1-or-later | `pulseaudio.txt` (+ `LGPLv2.1.txt`) |

## Offline comparisons

| Dependency | Role | Licence | Notice file | Full licence text |
| --- | --- | --- | --- | --- |
| FreeDV backend AgcStep (8fbef7e) | Speech leveler and peak limiter comparison in RadeTxConditioner, built for offline tests only | BSD-2-Clause | `freedv-agc.txt` | `freedv-agc.txt` |

## Where each library comes from

Every directory under `third_party/` and every library the CMake files
fetch has a row here. `scripts/check-third-party-licenses.py` fails CI
when one is missing, when a named file is missing from this
directory, or when a text file here is named by no row.

| Library | Comes from | Pinned version | Ships in | Notice file |
| --- | --- | --- | --- | --- |
| Qt 6 | installed on the build machine; copied into packages by linuxdeploy, macdeployqt and windeployqt | the release workflow's Qt | desktop packages; the Core uses the system's Qt | `qt6.txt` |
| FFTW3 (libfftw3, libfftw3f and libfftw3_threads, all FFTW's own libraries under its one licence) | `third_party/fftw3` (Windows headers and DLLs, fetched from fftw.org by the root CMakeLists.txt when missing; the threads functions are inside libfftw3-3.dll there); system package on Linux (libfftw3-double3 carries libfftw3_threads.so.3); Homebrew on macOS | 3.3.5 on Windows; the system or Homebrew package elsewhere | desktop packages and the Core | `fftw3.txt`, `fftw3-notices.txt` |
| WDSP | `third_party/wdsp` | TAPR v1.29 with NereusSDR changes | desktop packages and the Core | `wdsp.txt`, `wdsp-notices.txt` |
| RADE (rade_c) | `third_party/rade` | aae32b90a8f24188bd64f94b04a4e13e54cc7383 | desktop packages and the Core | `rade.txt`, `rade-notices.txt` |
| Opus | ExternalProject `build_opus`, `build_opus_x86` and `build_opus_arm` in `third_party/rade/cmake/BuildOpus.cmake`, built into the rade library with its LPCNet and FARGAN parts | 940d4e5af64351ca8ba8390df3f555484c567fbb | desktop packages and the Core | `opus.txt`, `opus-notices.txt` |
| NORA V2 | `third_party/nora` (hashes in `third_party/nora/PROVENANCE.md`) | 7b4b3d1b586c09af5b8a7cbb3471dc47038e32d9 | desktop packages and the Core (model too) | `nora.txt` |
| PACE V1 | `third_party/pace` (hashes in `third_party/pace/PROVENANCE.md`) | 1564ab75ab60cd45240ddf4b029721491f4a265a | desktop packages and the Core (model too) | `pace.txt` |
| MONDRIAN | `third_party/mondrian` (hashes in `third_party/mondrian/PROVENANCE.md`) | c3c62eeb885149a9dfc23cc3eafc27180d6a678c | desktop packages and the Core (models too) | `mondrian.txt` |
| Ham Digital Voice Detector | `third_party/dvdetect` (hashes in `third_party/dvdetect/PROVENANCE.md`) | ecf61c1e4333150a6ce3c7e1721e87e3b1879392 | desktop packages and the Core | `dvdetect.txt` |
| r8brain-free-src | `third_party/r8brain` | 5c44bebe9c477d47b1dc7037fcaae2794ff2b4e1 | desktop packages and the Core | `r8brain.txt`, `r8brain-notices.txt` |
| libspecbleach | `third_party/libspecbleach`, FetchContent `libspecbleach_upstream` | 41d3f58310391e05ecfb8b7c9efb62ea2ba8ef05 (v0.2.0) | desktop packages and the Core | `libspecbleach.txt` |
| rnnoise | `third_party/rnnoise`, FetchContent `rnnoise_upstream` | 70f1d256acd4b34a572f999a05c87bf00b67730d | desktop packages and the Core (models too) | `rnnoise.txt`, `rnnoise-notices.txt` |
| DeepFilterNet | `third_party/deepfilter`, built or downloaded by `setup-deepfilter.sh` and `setup-deepfilter.ps1` | d375b2d8309e0935d165700c91da9de862a99c31 | desktop packages, and the Core when its build has the library | `deepfilternet.txt`, `deepfilternet-crates.txt` |
| PortAudio | FetchContent `portaudio` | v19.7.0 | desktop packages and the Core | `portaudio.txt`, `portaudio-notices.txt` |
| Steinberg ASIO SDK | `third_party/asiosdk`, the release archive `ASIO-SDK_2.3.4_2025-10-15.zip` copied unchanged (SHA-256 in `third_party/asiosdk/VERSION.txt`), built as `asiosdk_host` on Windows only | 2.3.4 | Windows packages (the mic helper) | `asiosdk.txt`, `asiosdk-notices.txt` |
| zlib | FetchContent `zlib` on Windows; the system library elsewhere | v1.3.1 on Windows | Windows packages | `zlib.txt` |
| libdatachannel | FetchContent `nereus_libdatachannel`, with build-owned source copies changed by `cmake/patches/libdatachannel-keep-remote-description-first.cpp`, `libdatachannel-set-dtls-mtu-before-incoming.cpp`, `libdatachannel-0003-retain-juice-agent-through-turn-release.patch`, `libdatachannel-0004-retain-ice-lifetime-anchor.patch`, `libdatachannel-0005-defer-dtls-startup.patch`, `libdatachannel-0006-recheck-pool-queue-while-idle.patch` and `libdatachannel-0007-lock-shared-mutexes-once-when-made.patch` in the same directory | v0.24.5 | desktop packages and the Core | `libdatachannel.txt`, `libdatachannel-notices.txt` |
| libjuice | FetchContent `nereus_libjuice`, with build-owned source copies changed by `cmake/patches/libjuice-0001-give-turn-allocations-back.patch`, `libjuice-0002-bounded-turn-release-lifecycle.patch`, `libjuice-0003-keep-poll-worker-with-retained-agents.patch`, `libjuice-0004-dual-stack-owns-ipv4-port-on-macos.patch` and `libjuice-0005-offer-kernel-source-per-ipv6-prefix.patch` in the same directory | 3c40a3545b6b1b62c7adee7f8f2bd58aa290afd6 | desktop packages and the Core | `libjuice.txt`, `libjuice-notices.txt` |
| plog | FetchContent `nereus_plog` | 94899e0b926ac1b0f4750bfbd495167b4a6ae9ef | desktop packages and the Core | `plog.txt` |
| usrsctp | FetchContent `nereus_usrsctp` | fec583d54493f879d2ae44a743423bf8a04371ab | desktop packages and the Core | `usrsctp.txt`, `usrsctp-notices.txt` |
| libsrtp | FetchContent `nereus_libsrtp` | 24b3bf8f19b6f5ab4cd2bcceb4f4064efca86fd5 | desktop packages and the Core | `libsrtp.txt`, `libsrtp-notices.txt` |
| nlohmann json | FetchContent `nereus_json` | 55f93686c01528224f448c19128836e7df245f72 | desktop packages and the Core | `nlohmann-json.txt` |
| libsodium | FetchContent `nereus_libsodium` in `cmake/NereusPairing.cmake`: the release archive `libsodium-1.0.22.tar.gz` of tag 1.0.22-RELEASE, pinned by SHA-256; the iPhone and iPad app vendors the same archive | 1.0.22 (1.0.22-RELEASE) | desktop packages, the Core, and the iPhone and iPad app | `libsodium.txt`, `libsodium-notices.txt` |
| SPAKE2+EE (spake2-ee) | FetchContent `nereus_spake2ee` in `cmake/NereusPairing.cmake`, the commit's archive pinned by SHA-256; the iPhone and iPad app vendors the same commit | fd3ea61f27a75ff63b0f192c9e619b5a494d048e | desktop packages, the Core, and the iPhone and iPad app | `spake2-ee.txt` |
| OpenSSL 3 | vcpkg on Windows; Homebrew, or 3.0.21 built from source for Intel, on macOS; system package on Linux | the release workflow's OpenSSL | desktop packages and the Core | `openssl.txt` |
| RtMidi | `third_party/rtmidi`, tag 6.0.0's `RtMidi.h`, `RtMidi.cpp` and `LICENSE` (hashes in `third_party/rtmidi/VERSION.txt`), with `RtMidi.cpp` changed by AetherSDR commit `5769f480`'s hunks, which remove `throw()` from the CoreMIDI client singleton | 1e5b49925aa60065db52de44c366d446a902547b (6.0.0) | desktop packages | `rtmidi.txt` |
| hidapi | `third_party/hidapi`, tag hidapi-0.15.0's platform C files, headers and `LICENSE-bsd.txt`, unchanged (hashes in `third_party/hidapi/VERSION.txt`) | d6b2a974608dec3b76fb1e36c189f22b9cf3650c (hidapi-0.15.0) | desktop packages | `hidapi.txt` |
| Steinberg audio plugin SDK | `third_party/vst3sdk`, tag v3.8.1_build_84's `base`, `pluginterfaces` and the hosting, plugin and `adelay` sample parts of `public.sdk`, unchanged (hashes in `third_party/vst3sdk/VERSION.txt`, kept and left-out paths in `docs/attribution/VST3SDK-PROVENANCE.md`) | 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96 (v3.8.1_build_84) | desktop packages and the Core | `vst3sdk.txt` |
| libASPL | FetchContent `libASPL` in `hal-plugin/CMakeLists.txt` | v3.1.2 | the macOS audio driver package | `libaspl.txt` |
| Opus (iPhone and iPad app) | `ios/NereusKit/Sources/COpus`, written by `ios/scripts/vendor-sources.sh opus` | 940d4e5af64351ca8ba8390df3f555484c567fbb | the iPhone and iPad app | `opus.txt`, `opus-notices.txt` |
| libdatachannel (iPhone and iPad app) | `ios/NereusKit/Sources/CDataChannel`, written by `ios/scripts/vendor-sources.sh libdatachannel`, patched by the five numbered patches in `ios/patches/libdatachannel/` (Mbed TLS fingerprint checks, C API gathering/fingerprint access, bounded agent retirement, candidate-resource lifetime, and deferred DTLS startup) | v0.24.5 | the iPhone and iPad app | `libdatachannel.txt`, `libdatachannel-notices.txt` |
| libjuice (iPhone and iPad app) | `ios/NereusKit/Sources/CJuice`, written by `ios/scripts/vendor-sources.sh libjuice`, patched by `0001-give-turn-allocations-back.patch`, `0002-bounded-turn-release-lifecycle.patch`, `0003-keep-poll-worker-with-retained-agents.patch` and `0004-offer-kernel-source-per-ipv6-prefix.patch` in `ios/patches/libjuice/` | 3c40a3545b6b1b62c7adee7f8f2bd58aa290afd6 | the iPhone and iPad app | `libjuice.txt`, `libjuice-notices.txt` |
| libsrtp (iPhone and iPad app) | `ios/NereusKit/Sources/CSrtp`, written by `ios/scripts/vendor-sources.sh libsrtp` | 24b3bf8f19b6f5ab4cd2bcceb4f4064efca86fd5 | the iPhone and iPad app | `libsrtp.txt`, `libsrtp-notices.txt` |
| usrsctp (iPhone and iPad app) | `ios/NereusKit/Sources/CUsrsctp`, written by `ios/scripts/vendor-sources.sh usrsctp` | fec583d54493f879d2ae44a743423bf8a04371ab | the iPhone and iPad app | `usrsctp.txt`, `usrsctp-notices.txt` |
| plog (iPhone and iPad app) | `ios/NereusKit/Sources/CPlog`, written by `ios/scripts/vendor-sources.sh plog` | 94899e0b926ac1b0f4750bfbd495167b4a6ae9ef | the iPhone and iPad app | `plog.txt` |
| libftdi1 and libusb | Linux distribution libraries, macOS shared libraries built by `scripts/ci/macos-ftdi.sh` | system packages on Linux, 1.5 and 1.0.30 on macOS | desktop packages and the Core | `ftdi.txt` |
| LAME (libmp3lame) | system package on Linux (libmp3lame-dev; runtime libmp3lame0); Homebrew `lame` on macOS (the Intel macOS release builds LAME 3.100 from the SourceForge source tarball, unchanged but for Homebrew's one symbol-list fix); on Windows LAME 3.100 built by the release workflow from the same source tarball with the MSYS2 MinGW toolchain, without its decoder (code unchanged; the decoder's names and lame_init_old left out of the symbol list), staged in `third_party/lame` (header, `libmp3lame-0.dll` and an import library made from its exports) | the system or Homebrew package; 3.100 where built from source | desktop packages and the Core | `lame.txt` |
| minimp3 | `third_party/minimp3`, `minimp3.h`, `minimp3_ex.h` and `LICENSE` unchanged (hashes in `third_party/minimp3/VERSION.txt`) | a2ad968c94819fb98589cca8026e0a57958c963c | desktop packages and the Core | `minimp3.txt` |
| Natural Earth | `resources/maps/land.json` and `states.json`, made by `scripts/make-map-outlines.py` from two archives of naciscdn.org pinned by SHA-256 (in `natural-earth.txt`) | land 4.1.0, states and provinces 5.1.1 | desktop packages, and the iPhone and iPad app | `natural-earth.txt` |
| flag-icons | `resources/flags`, the pictures the station logbook uses, copied from `flags/4x3` of the release's source archive, whose SHA-256 is in `flag-icons.txt`; those in `resources/flags/changed` were changed | v7.9.0 | desktop packages | `flag-icons.txt` |
| SQLite | no copy in this repository: Qt's SQLite driver plugin (`qsqlite`) brings it. Qt's own builds have SQLite compiled into the plugin; a Linux distribution's Qt, and Homebrew's, use the system library | 3.49.1 in Qt 6.8.3, read from its macOS plugin | desktop packages and the Core; the iPhone and iPad app uses the system's library | `sqlite.txt` |
| Country file `cty.dat` | `cty.dat` at the top of the repository, copied from AetherSDR, which has it from country-files.com; built in through `resources/cty.qrc`, and bundled by `ios/project.yml` | VER20260325 | desktop packages, the Core, and the iPhone and iPad app | `cty-dat.txt` |
| Mbed TLS (iPhone and iPad app) | `ios/NereusKit/Sources/CMbedTLS`, written by `ios/scripts/vendor-sources.sh mbedtls` | v3.6.7 | the iPhone and iPad app | `mbedtls.txt` |

## Libraries a release step copies in

The deploy tools copy shared libraries the application needs from the
build machine. Only a built artifact shows the exact list. These rows
come from the release workflow's steps and each tool's documented
behaviour; confirm each on the next release build and give it a row
above, with its text, if it ships.

| Step | What it copies | Status |
| --- | --- | --- |
| linuxdeploy with its Qt plugin (Linux AppImage) | Qt libraries and plugins, and every other shared library the programs need that is not on linuxdeploy's exclude list, for example FFTW, OpenSSL, the PipeWire client library and the ICU libraries of the Qt install | confirm on the next release build |
| macdeployqt (macOS app) | Qt frameworks and plugins, and every other non-system library the app links, for example FFTW and OpenSSL, plus the libraries Homebrew's Qt depends on for the Apple Silicon build | confirm on the next release build |
| windeployqt (Windows) | Qt libraries and plugins | confirm on the next release build |
| release.yml copy steps (Windows) | `libfftw3-3.dll`, `libfftw3f-3.dll`, `deepfilter.dll`, `rade.dll` and `libmp3lame-0.dll`, all with rows above | listed above |

## Notices inside the compiled sources

Some libraries' source files carry copyright and licence notices that
their top-level licence text does not: other holders, other years or
other licences. Each `<library>-notices.txt` file lists those notices,
each distinct notice once and exactly as the source file writes it, with
the files it appears in. They cover the files NereusSDR compiles into its
programs, and hold upstream notices only: comments NereusSDR itself wrote
in those files (modification histories, port notes, the headers of
NereusSDR's own glue files) are left out. `scripts/collect-source-notices.py <library>` writes them;
rerun it after a vendor update. libspecbleach has no such file: its source
files carry only the notice `libspecbleach.txt` and `LGPLv2.1.txt` already
hold. The DeepFilterNet header NereusSDR compiles carries no notice.
libsodium's file also lists the public-domain and CC0 dedications its
sources carry in place of a copyright notice (the preset reads those
too). The ASIO SDK has no preset in the script: `asiosdk-notices.txt` was
collected by hand from the files `asiosdk_host` compiles and names them. SPAKE2+EE's compiled files carry no notice beyond `spake2-ee.txt`,
so it has no such file. The
plog headers libdatachannel compiles carry no copyright notice, and
libdatachannel's compiled files include no nlohmann json header. The
fetched libraries' files are the ones any supported platform compiles,
read from each library's own CMake lists with NereusSDR's build options,
so every machine writes the same file whichever platform built its tree;
zlib (Windows builds) and libASPL (the macOS audio driver) have not been
surveyed yet.

DeepFilterNet's library is compiled from Rust crates, each under its own
licence. When `setup-deepfilter.sh` or `setup-deepfilter.ps1` builds the
library from source, it also writes `deepfilternet-crates.txt` here with
`scripts/collect-crate-notices.py`: every crate compiled into the library
on any platform, its version, its licence expression and its licence and
notice files, copied byte for byte. The file names the DeepFilterNet
commit it was generated from, and `scripts/check-third-party-licenses.py`
fails when that differs from `third_party/deepfilter/COMMIT`, or from the
commit either setup script pins, because a prebuilt download never
rewrites it. Two crates, crunchy 0.2.2 and realfft 3.3.0, declare MIT in
their manifests but carry no licence file in their sources. The generator
adds an upstream text for each, marked as such, from a pinned source:
crunchy's LICENSE as its repository added it after 0.2.2 (commit
dbc2ec80, covering 2017-2019), and for realfft, which has no licence text
upstream, the SPDX list's MIT text with the authors its manifest names.

## Opus model data

The RADE build of Opus downloads its LPCNet, FARGAN and other neural
network model data as `opus_data-4ed9445b96698bad25d852e912b41495ddfa30c8dbc8a55f9cde5826ed793453.tar.gz`
from media.xiph.org (`dnn/download_model.sh`, called by `autogen.sh` at
Opus 940d4e5a) and compiles the data files it holds into the library.
The archive holds model files and generated C sources, with no licence
file, and the generated C sources carry no notice. Neither
`dnn/download_model.sh` nor `dnn/download_model.bat` says anything about
a licence. The upstream statements nearest to the data are these.

Opus `README` at 940d4e5a:

      The Opus format and this implementation of it are subject to the royalty-
    free patent and copyright licenses specified in the file COPYING.

and, in its "Deep Learning and Opus" section:

    The license behind Opus or the intellectual property position of Opus does
    not change with Opus 1.5.

Opus `dnn/README.md` at 940d4e5a:

    The BSD licensed software is written in C and Python/Keras. For training, a GTX 1080 Ti or better is recommended.

Opus `dnn/torch/fargan/README.md` at 940d4e5a:

    Implementation of FARGAN, a low-complexity neural vocoder. Pre-trained models
    are provided as C code in the dnn/ directory with the corresponding model in
    dnn/models/ directory (name starts with fargan_). If you don't want to train
    a new FARGAN model, you can skip straight to the Inference section.

No upstream statement names a licence for the model data itself.

Per-file attribution for ported code lives in the source-file headers
and is indexed in `docs/attribution/THETIS-PROVENANCE.md`,
`docs/attribution/aethersdr-reconciliation.md`, and
`docs/attribution/WDSP-PROVENANCE.md` inside the NereusSDR source tree.

## Corresponding Source

A binary recipient's source-code rights under GPLv3 §6 / GPLv2 §3 are
detailed in `SOURCE-OFFER.txt`, which points at the public git tag
matching this binary and extends a three-year written source offer as
the §6(b) fallback.

## Combination of licences

- NereusSDR's own code: GPL-3.0.
- GPL-2.0-or-later dependencies (Thetis-derived ports, mi0bot-derived
  ports, WDSP, FFTW3): combined with NereusSDR under GPL-3.0 by
  exercising the "or later" grant (GPLv3 §5(b)).
- Qt 6 dynamic linking: permitted under LGPLv3 §4 when the combined
  work conveys (a) a prominent notice that the library is used and
  covered by LGPLv3 (this file), (b) a copy of the LGPLv3 text
  (`LGPLv3.txt`), and (c) a mechanism for the user to relink with a
  modified Qt (dynamic linking + the upstream Qt source pointer in
  `SOURCE-OFFER.txt` §3).
- libdatachannel and libjuice: MPL-2.0 covered files, without an applied
  Exhibit B incompatible-secondary-license notice in the pinned sources.
  In the desktop/Core build, libdatachannel carries five NereusSDR changes.
  `src/peerconnection.cpp` is
  compiled with `cmake/patches/libdatachannel-keep-remote-description-first.cpp`
  in place of two of its lines (a remote description is kept before the ICE
  agent takes it), and `src/impl/dtlstransport.cpp` with
  `cmake/patches/libdatachannel-set-dtls-mtu-before-incoming.cpp` in place
  of the first lines of the OpenSSL `DtlsTransport::start()` (the DTLS MTU
  is set before incoming records are taken). Three numbered patches retain
  a closing ICE agent through bounded release, keep its application
  resource alive until the agent destroys its socket, and start DTLS on the
  peer's processor instead of inside the ICE Connected callback. Each
  change is part of its
  covered file and is licensed under MPL-2.0 (section 3.1), with that
  file's notice at its top; `libdatachannel.txt` describes them.
  Both the desktop/Core and phone builds apply three libjuice patches for
  TURN allocation release, bounded closing/resolver completion, and retention
  of the poll worker while finished agents own its registry. The
  phone also applies five libdatachannel patches for Mbed TLS fingerprint
  checks, C API access, agent retirement, resource lifetime and deferred
  DTLS startup. These
  changes remain MPL-2.0 with their covered files' upstream notices;
  `libdatachannel.txt` and `libjuice.txt` list the exact patches and paths
  for each build.
- plog, usrsctp and libsrtp: permissive MIT or BSD dependencies whose full
  notices are reproduced here.
- OpenSSL 3: Apache-2.0, compatible with this GPLv3 combined work.
- Steinberg ASIO SDK 2.3.4 (Windows builds): dual licensed, the Steinberg
  ASIO License or GPL version 3; NereusSDR takes it under GPL-3.0, the
  licence of the combined work. Its host helper files' embedded BSD-style
  notice is reproduced in `asiosdk-notices.txt`.
- Mbed TLS: dual Apache-2.0 OR GPL-2.0-or-later, used under Apache-2.0,
  compatible with this GPLv3 combined work and with the App Store
  permission of the iPhone and iPad app (`ios/LICENSE`).
- libsodium (ISC) and SPAKE2+EE (BSD-2-Clause): permissive dependencies
  whose full notices are reproduced here; both are also licences the
  iPhone and iPad app may bundle.
- LAME: LGPL-2.0-or-later, used under LGPL-2.1 and linked dynamically, so
  a user can replace the shipped shared library with a modified LAME
  (LGPL-2.1 section 6(b)); `lame.txt` names where each build gets it.
- minimp3: CC0-1.0, a public domain dedication with no conditions.
- Natural Earth: public domain, with no conditions. It is named here all the same.
- flag-icons: MIT, reproduced here with its copyright notice.
- SQLite: public domain by its authors' own dedication, with no conditions.
- Country file `cty.dat`: a list of facts about callsigns. The file states no
  licence terms, so none are claimed here; `cty-dat.txt` names its author.

## File inventory

- `README.md`           — this index
- `GPLv2.txt`           — full GNU General Public License, version 2
- `GPLv3.txt`           — full GNU General Public License, version 3
- `LGPLv3.txt`          — full GNU Lesser General Public License, version 3
- `MPLv2.txt`           — full Mozilla Public License, version 2.0
- `Apache-2.0.txt`      — full Apache License, version 2.0
- `qt6.txt`             — Qt 6 dependency notice
- `fftw3.txt`           — FFTW 3 dependency notice
- `wdsp.txt`            — WDSP dependency notice
- `libdatachannel.txt`  — libdatachannel dependency notice
- `libjuice.txt`        — libjuice dependency notice
- `plog.txt`            — plog full MIT notice
- `usrsctp.txt`         — usrsctp full BSD-3-Clause notice
- `libsrtp.txt`         — libsrtp full BSD-3-Clause notice
- `openssl.txt`         — OpenSSL dependency notice
- `mbedtls.txt`         Mbed TLS dependency notice
- `libsodium.txt`       libsodium full ISC notice
- `spake2-ee.txt`       SPAKE2+EE (spake2-ee) full BSD-2-Clause notice
- `thetis.txt`          — Thetis upstream-port notice
- `mi0bot-thetis.txt`   — mi0bot/Thetis-HL2 upstream-port notice
- `aethersdr.txt`       — AetherSDR upstream-port notice
- `SOURCE-OFFER.txt`    — written source offer + corresponding-source pointers
- `LGPLv2.1.txt`        full GNU Lesser General Public License, version 2.1
- `freedv-agc.txt`      FreeDV backend AgcStep licence and notice
- `rade.txt`            RADE (rade_c) full BSD-2-Clause notice
- `opus.txt`            Opus full BSD-3-Clause notice
- `r8brain.txt`         r8brain-free-src full MIT notice
- `nora.txt`            NORA V2 full MIT notice
- `pace.txt`            PACE V1 full MIT notice
- `mondrian.txt`        MONDRIAN full MIT notice
- `dvdetect.txt`        Ham Digital Voice Detector full MIT notice
- `libspecbleach.txt`   libspecbleach dependency notice
- `rnnoise.txt`         rnnoise full BSD-3-Clause notice
- `deepfilternet.txt`   DeepFilterNet licence choice (Apache-2.0 or MIT)
- `deepfilternet-apache.txt` DeepFilterNet's copy of the Apache License 2.0
- `deepfilternet-mit.txt` DeepFilterNet full MIT notice
- `portaudio.txt`       PortAudio full MIT notice
- `asiosdk.txt`         Steinberg ASIO SDK licence (dual Steinberg ASIO License or GPL-3.0)
- `nlohmann-json.txt`   nlohmann json full MIT notice
- `zlib.txt`            zlib full notice
- `libaspl.txt`         libASPL full MIT notice
- `ws.txt`              ws full MIT notice
- `ulanzi-sdk.txt`      Ulanzi Studio plugin SDK licence, as it ships
- `rtmidi.txt`          RtMidi full MIT-style notice and the one change made to it
- `hidapi.txt`          hidapi BSD-style notice, the license choice NereusSDR makes
- `vst3sdk.txt`         Steinberg audio plugin SDK full MIT notice
- `fftw3-notices.txt`   notices in the FFTW header NereusSDR compiles
- `wdsp-notices.txt`    notices in the WDSP sources NereusSDR compiles
- `rade-notices.txt`    notices in the RADE sources NereusSDR compiles
- `opus-notices.txt`    notices in the Opus sources the RADE build compiles
- `r8brain-notices.txt` notices in the r8brain-free-src headers NereusSDR compiles
- `rnnoise-notices.txt` notices in the rnnoise sources NereusSDR compiles
- `portaudio-notices.txt` notices in the PortAudio sources NereusSDR compiles
- `asiosdk-notices.txt` notices in the ASIO SDK sources NereusSDR compiles
- `libdatachannel-notices.txt` notices in the libdatachannel sources NereusSDR compiles
- `libjuice-notices.txt` notices in the libjuice sources NereusSDR compiles
- `usrsctp-notices.txt` notices in the usrsctp sources NereusSDR compiles
- `libsrtp-notices.txt` notices in the libsrtp sources NereusSDR compiles
- `deepfilternet-crates.txt` licences and notices of the Rust crates in the DeepFilterNet library
- `libsodium-notices.txt` notices in the libsodium sources NereusSDR compiles, public-domain and CC0 dedications included
- `lame.txt`            LAME dependency notice (LGPL-2.0-or-later, used under LGPL-2.1)
- `minimp3.txt`         minimp3 CC0 dedication and its LICENSE
- `natural-earth.txt`   Natural Earth map data, public domain
- `flag-icons.txt`      flag-icons full MIT notice, and the pictures that were changed
- `sqlite.txt`          SQLite public domain dedication, and how it reaches each package
- `cty-dat.txt`         country file `cty.dat`: its author, source and version

This directory is installed to:

- Linux AppImage: `AppDir/usr/share/doc/nereussdr/licenses/`
- macOS DMG:      `NereusSDR.app/Contents/Resources/licenses/`
- Windows NSIS:   `$INSTDIR\licenses\`
- Windows ZIP:    `deploy\licenses\`
- Core (`cmake --install build --component nereusd`): `<prefix>/share/doc/nereussdr/licenses/`

…via `install(DIRECTORY packaging/third-party-licenses/ ...)` in the
root `CMakeLists.txt` and matching copy steps in
`.github/workflows/release.yml`.
