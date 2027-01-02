# Ham Digital Voice Detector provenance

Ham Digital Voice Detector by Pieter Ibelings (N4IP), MIT license (`LICENSE`).

- Repository: https://github.com/ibelinp/ham-digitalvoice-detector
- Commit: `ecf61c1e4333150a6ce3c7e1721e87e3b1879392` (2027-01-01)
- Copied: 2027-01-01 by J.J. Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code

Only the files the library needs are here. They are the bytes of the commit
itself, with its LF line endings; `.gitattributes` keeps Git from converting
them. `CMakeLists.txt` and this file are NereusSDR's own.

| File | Upstream path | SHA-256 |
| --- | --- | --- |
| `LICENSE` | `LICENSE` | `279afb6dd540d68f8d7d99f8b1a898431d00f8dfe9b649f6bc101c3f0bd86472` |
| `dvdetect.c` | `c/dvdetect.c` | `d7f5f36c078ff2aca79ed101372f2d339adc563962c92264943b816c5ca2f54d` |
| `dvdetect.h` | `c/dvdetect.h` | `c4929fe0b001ce772918c2ea4cce31914f41d0915897a56dea872a9a32bf2b4b` |

## Changes

None.

## Build

`CMakeLists.txt` makes the static library `dvdetect_static` with full optimization and
fast math in every build type, as the author asks (`docs/in_a_radio_program.md`, "Compiler").
The flags are private to that target. There is no global state: one detector for each receiver,
each used by one thread at a time.

Nothing in it depends on NaN or infinity, which fast math does not keep. NereusSDR gives it
finite audio only (`src/core/RadeSidebands.h`).

## Test data

`tests/data/voice/dvdetect/` holds `signals.wav`, `expected.txt` and `README.md`, from `example/`,
unchanged. They are used by the tests only and ship in no package. The recording was made by a
computer. Its voices are from LibriSpeech (train-clean-360, 7832-114468-0000) and FLEURS
(ja_jp, 18091133708988275999), both [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/),
trimmed, set to an even loudness, sent through each mode's transmitter, with noise added
(`README.md` there).

| File | SHA-256 |
| --- | --- |
| `signals.wav` | `0dc69caaa751339456a2e3795e29921c544b6b9fabcd579bd94a2474a334ca49` |
| `expected.txt` | `9d9b34dc07df94ad0eb32e11686aeb3929ce0d4295456f3acc9a6aea50f9e83b` |
| `README.md` | `38362f4de7ab97d7bb33ae73fcfa7f9006f9151fc5405582934fffbe09a7416a` |
