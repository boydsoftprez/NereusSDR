# NereusSDR Attribution

This directory holds the public-facing attribution record for NereusSDR:

- [`HOW-TO-PORT.md`](HOW-TO-PORT.md) — Authoritative porting protocol.
  Every file ported from Thetis, mi0bot/Thetis-HL2, or any other upstream
  GPL source must carry that source's verbatim top-of-file header plus a
  NereusSDR port-citation and Modification-History block. Verbatim
  preservation supersedes the earlier template model.
- [`THETIS-PROVENANCE.md`](THETIS-PROVENANCE.md) — File-by-file inventory
  mapping each NereusSDR derived source file to its Thetis upstream source,
  line ranges, derivation type, and contributor set.
- [`UPSTREAM-SYNC-PROTOCOL.md`](UPSTREAM-SYNC-PROTOCOL.md) — When and how
  to pull from Thetis / mi0bot / AetherSDR / WDSP upstreams, refresh
  inline-cite version stamps, and log the sync in `REMEDIATION-LOG.md`.
- [`ASSETS.md`](ASSETS.md) — Inventory of every graphical/binary asset
  under `resources/` and `docs/images/` with origin, author, and license.

Per-file license headers live in the source files themselves; this
directory is the index.

NereusSDR as a whole is licensed under GPLv3 (see root `LICENSE`), which
is compatible with Thetis's GPLv2-or-later terms.

## Per-component provenance

- [WDSP-PROVENANCE.md](WDSP-PROVENANCE.md) — WDSP 2.10 from TAPR/OpenHPSDR-wdsp at commit `b02d5bac`, vendored at `third_party/wdsp/`
- [FFTW3-PROVENANCE.md](FFTW3-PROVENANCE.md) — FFTW3 3.3.5 binaries vendored at `third_party/fftw3/` (Windows only)
- [THETIS-PROVENANCE.md](THETIS-PROVENANCE.md) — NereusSDR files derived from Thetis
- [PIHPSDR-PROVENANCE.md](PIHPSDR-PROVENANCE.md): NereusSDR files that port from or cite piHPSDR (dl1ycf/pihpsdr at 4aa95c5)
- [ASIO-SDK-PROVENANCE.md](ASIO-SDK-PROVENANCE.md): Steinberg ASIO SDK 2.3.4, vendored unchanged at `third_party/asiosdk/` (Windows only)
- [LONGPATH-PROVENANCE.md](LONGPATH-PROVENANCE.md): NereusSDR files derived from Longpath (oe5sos/Longpath at bb9f675c), the workspace preview palette
- [NORA-PROVENANCE.md](NORA-PROVENANCE.md): NORA by Pieter Ibelings (N4IP), nora-vocoder at 7b4b3d1b, vendored at `third_party/nora/`
- [PACE-PROVENANCE.md](PACE-PROVENANCE.md): PACE by Pieter Ibelings (N4IP), pace-vocoder at 1564ab75, vendored at `third_party/pace/`
- [MONDRIAN-PROVENANCE.md](MONDRIAN-PROVENANCE.md): MONDRIAN by Pieter Ibelings (N4IP), mondrian-vocoder at c3c62eeb, vendored at `third_party/mondrian/`
- [DVDETECT-PROVENANCE.md](DVDETECT-PROVENANCE.md): Ham Digital Voice Detector by Pieter Ibelings (N4IP), ham-digitalvoice-detector at ecf61c1e, vendored at `third_party/dvdetect/`
- [LIBSODIUM-PROVENANCE.md](LIBSODIUM-PROVENANCE.md): libsodium 1.0.22, fetched by `cmake/NereusPairing.cmake` for the pairing code
- [SPAKE2EE-PROVENANCE.md](SPAKE2EE-PROVENANCE.md): SPAKE2+EE (spake2-ee fd3ea61f), fetched by `cmake/NereusPairing.cmake` for the pairing code
