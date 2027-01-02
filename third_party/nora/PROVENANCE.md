# NORA V2 provenance

NORA by Pieter Ibelings (N4IP), MIT license (`LICENSE`).

- Repository: https://github.com/ibelinp/nora-vocoder
- Commit: `7b4b3d1b586c09af5b8a7cbb3471dc47038e32d9` (2026-12-27)
- Copied: 2026-12-31 by J.J. Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code

Only the files the library needs are here. They are the bytes of the commit
itself, with its LF line endings; `.gitattributes` keeps Git from converting
them. `CMakeLists.txt` and this file are NereusSDR's own.

| File | Upstream path | SHA-256 |
| --- | --- | --- |
| `LICENSE` | `LICENSE` | `279afb6dd540d68f8d7d99f8b1a898431d00f8dfe9b649f6bc101c3f0bd86472` |
| `nora2.c` | `v2/c/nora2.c` | `a10031b622ecf32a6dee45a8c55fb2b0da9e105cb24ff35cf4ab8218cbed2f58` |
| `nora2.h` | `v2/c/nora2.h` | `dc018105e6f12063c2006b68009b3571651849e413c1caaa3dcd55e38472d847` |
| `rx.inc` | `v2/c/rx.inc` | `b7a626d0cd84c88c17e2260ce37c91af1ced10d3bec192c034dac0dba83a3c21` |
| `notch.inc` | `v2/c/notch.inc` | `78d97ad36bf2d926387e44a82b7b4d8987f00db489dc4f91cbd05eba1176a90f` |
| `tables.h` | `v2/c/tables.h` | `a406eaf1061e9d2f73a2e3e070d200e5c1823b71a85eb48980594a2a5909f2fe` |
| `models/nora2.bin` | `v2/weights/nora2.bin` | `f0582a627f22b99bd21629b6e9443be68f3c33dcb920acb25cd5d50af082ffe6` |

## Changes

None.

## Build

`CMakeLists.txt` makes the static library `nora_static` with full optimization and
fast math in every build type. The author asks for `-O3 -ffast-math`, in debug builds too (`v2/docs/using_nora.md:13`).
The flags are private to that target. Several receivers in one program are allowed.

## Test data

`tests/data/voice/nora/` holds `test_nora2.c` and `testdata/`, from `v2/c/`, unchanged. It is used by the tests
only and ships in no package.
The speech in `testdata` is LibriSpeech, speaker 911, from 911-128684-0000, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)
(upstream `example/README.md`).

| File | SHA-256 |
| --- | --- |
| `test_nora2.c` | `8c18dd748b280350cd0db7458be7bc7202c6cf27e464f44d3112f66a78c3071d` |
| `testdata/dec_csi.f32` | `8d4be3a233940da39cac018d1bb6a6ef9758bccc34a50e0c56b841e2dd2bffb9` |
| `testdata/dec_out.f32` | `e091daf47e02308a0d1789847784ff187bed1c1dc06f8730dc1f99b161058cca` |
| `testdata/dec_z.f32` | `9034d73006a4f755711a7245cfd0d5d1832a351cba79d85f2dc78205ae4e4f28` |
| `testdata/enc_out.f32` | `15ac97a95a91294333cdca1968880f8bc9d54750ec0d59102e13be1b2379f8c7` |
| `testdata/speech.f32` | `43e6f6a3d0fd4093b80acf07b06e940026d2a6dd3257d9a66857763b3f38b73a` |
| `testdata/tx_audio.f32` | `e2be96d8bb45374da89d3fad59cd00d9224545477df39afd2c293ec8fcf7811b` |
| `testdata/tx_speech.f32` | `4d51a2bbdc9fbcb6e1357b2fbc21d624420ff9d164ff0975eef643a5efdcfbc9` |
