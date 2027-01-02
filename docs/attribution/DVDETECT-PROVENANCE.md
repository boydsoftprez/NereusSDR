# Ham Digital Voice Detector Provenance - NereusSDR vendored-library record

Ham Digital Voice Detector by Pieter Ibelings (N4IP) says which digital voice
mode is in a receiver's audio. It is vendored in `third_party/dvdetect/` and
compiled into NereusCore as the static library `dvdetect_static`. NereusSDR
calls it through `third_party/dvdetect/dvdetect.h`, from
`src/core/voice/VoiceModeDetector.cpp`.

## Upstream

- **Project:** Ham Digital Voice Detector
- **Repository:** https://github.com/ibelinp/ham-digitalvoice-detector
- **Author:** Pieter Ibelings (N4IP)
- **Pinned commit:** `ecf61c1e4333150a6ce3c7e1721e87e3b1879392` (2027-01-01)
- **Vendored:** 2027-01-01

## License

MIT, "Copyright (c) 2026 Pieter Ibelings". It is compatible with GPLv3 (root
`LICENSE`). The upstream `LICENSE` is kept as `third_party/dvdetect/LICENSE`
and copied byte for byte to `packaging/third-party-licenses/dvdetect.txt`,
which every package carries. The source files carry no copyright notice of
their own.

## Files and changes

[`third_party/dvdetect/PROVENANCE.md`](../../third_party/dvdetect/PROVENANCE.md) lists every file
with its upstream path and SHA-256. Nothing is changed. It has no model file.

## Change log

| Date | Author | Note |
| --- | --- | --- |
| 2027-01-01 | J.J. Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code | First copy |
