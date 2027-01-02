# NORA V2 Provenance - NereusSDR vendored-library record

NORA by Pieter Ibelings (N4IP) is a digital voice library: it turns speech
into a radio signal and back with a neural network. It is vendored in
`third_party/nora/` and compiled into NereusCore as the static library
`nora_static`. NereusSDR calls it through `third_party/nora/nora2.h`.

## Upstream

- **Project:** NORA V2
- **Repository:** https://github.com/ibelinp/nora-vocoder
- **Author:** Pieter Ibelings (N4IP)
- **Pinned commit:** `7b4b3d1b586c09af5b8a7cbb3471dc47038e32d9` (2026-12-27)
- **Vendored:** 2026-12-31

## License

MIT, "Copyright (c) 2026 Pieter Ibelings", for the code and the model
file. It is compatible with GPLv3 (root `LICENSE`). The upstream `LICENSE` is
kept as `third_party/nora/LICENSE` and copied byte for byte to
`packaging/third-party-licenses/nora.txt`, which every package carries. The
source files carry no copyright notice of their own.

## Files and changes

[`third_party/nora/PROVENANCE.md`](../../third_party/nora/PROVENANCE.md) lists every file with its
upstream path and SHA-256. Nothing is changed.

The model file (`nora2.bin`) ships in every package, in `models/nora/`.

## Change log

| Date | Author | Note |
| --- | --- | --- |
| 2026-12-31 | J.J. Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code | First copy |
