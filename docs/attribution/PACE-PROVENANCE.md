# PACE V1 Provenance - NereusSDR vendored-library record

PACE by Pieter Ibelings (N4IP) is a digital voice library: it turns speech
into a radio signal and back with a neural network. It is vendored in
`third_party/pace/` and compiled into NereusCore as the static library
`pace_static`. NereusSDR calls it through `third_party/pace/pace.h`.

## Upstream

- **Project:** PACE V1
- **Repository:** https://github.com/ibelinp/pace-vocoder
- **Author:** Pieter Ibelings (N4IP)
- **Pinned commit:** `af21d2c3974acfc52ed5cbee801449de18e0555f` (2026-12-30)
- **Vendored:** 2026-12-31

## License

MIT, "Copyright (c) 2026 Pieter Ibelings", for the code and the model
file. It is compatible with GPLv3 (root `LICENSE`). The upstream `LICENSE` is
kept as `third_party/pace/LICENSE` and copied byte for byte to
`packaging/third-party-licenses/pace.txt`, which every package carries. The
source files carry no copyright notice of their own.

## Files and changes

[`third_party/pace/PROVENANCE.md`](../../third_party/pace/PROVENANCE.md) lists every file with its
upstream path and SHA-256. Nothing is changed.

The model file (`pace.bin`) ships in every package, in `models/pace/`.

## Change log

| Date | Author | Note |
| --- | --- | --- |
| 2026-12-31 | J.J. Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code | First copy |
