# MONDRIAN Provenance - NereusSDR vendored-library record

MONDRIAN by Pieter Ibelings (N4IP) is a digital voice library: it turns speech
into a radio signal and back with a neural network. It is vendored in
`third_party/mondrian/` and compiled into NereusCore as the static library
`mondrian_static`. NereusSDR calls it through `third_party/mondrian/mondrian.h`.

## Upstream

- **Project:** MONDRIAN
- **Repository:** https://github.com/ibelinp/mondrian-vocoder
- **Author:** Pieter Ibelings (N4IP)
- **Pinned commit:** `c3c62eeb885149a9dfc23cc3eafc27180d6a678c` (2027-01-01)
- **Vendored:** 2026-12-31

## License

MIT, "Copyright (c) 2026 Pieter Ibelings", for the code and the model
files. It is compatible with GPLv3 (root `LICENSE`). The upstream `LICENSE` is
kept as `third_party/mondrian/LICENSE` and copied byte for byte to
`packaging/third-party-licenses/mondrian.txt`, which every package carries. The
source files carry no copyright notice of their own.

## Files and changes

[`third_party/mondrian/PROVENANCE.md`](../../third_party/mondrian/PROVENANCE.md) lists every file with its
upstream path and SHA-256, and the one change made to `rx.inc`.

The model files (`mondrian.bin`, `mondrian_lite.bin`) ship in every package, in `models/mondrian/`.

## Change log

| Date | Author | Note |
| --- | --- | --- |
| 2026-12-31 | J.J. Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code | First copy |
| 2027-01-01 | J.J. Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code | The receiver of 2027-01-01 (`c3c62eeb`): `rx.inc` with our one change kept, and the new `notch.inc` |
