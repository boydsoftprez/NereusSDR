# PACE V1 provenance

PACE by Pieter Ibelings (N4IP), MIT license (`LICENSE`).

- Repository: https://github.com/ibelinp/pace-vocoder
- Commit: `1564ab75ab60cd45240ddf4b029721491f4a265a` (1.0.4, 2027-01-01)
- Copied: 2027-01-01 by J.J. Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code

Only the files the library needs are here. They are the bytes of the commit
itself, with its LF line endings; `.gitattributes` keeps Git from converting
them. `CMakeLists.txt` and this file are NereusSDR's own.

| File | Upstream path | SHA-256 |
| --- | --- | --- |
| `LICENSE` | `LICENSE` | `279afb6dd540d68f8d7d99f8b1a898431d00f8dfe9b649f6bc101c3f0bd86472` |
| `pace.c` | `c/pace.c` | `26df05a9a53731b14768b903b5b12ade7e90ed0353e2fade4612138401a7c244` |
| `pace.h` | `c/pace.h` | `9f9418abaf2a0d957c7e253b01da4c1b4f742fec0187717f675c54134ed6a9df` |
| `net.c` | `c/net.c` | `65401311bb9b42b053af1d83fa6011e5fce3a71fe89ffed38763554456f98531` |
| `net.h` | `c/net.h` | `5854f513f3a72a80a0c098c754dd745b3ac13ba559d89af124ec6f08c29ffd0b` |
| `tables.h` | `c/tables.h` | `031bad62ffd7af7d174f70b699160f3b5d43b7ba653780ebf4f8e73d560a4a33` |
| `base.inc` | `c/base.inc` | `a6bd83ac4fe1db1918122d49548197039c02c3793e6ffa81fd5a8f319a660ba8` |
| `front.inc` | `c/front.inc` | `c0d0b4f5cc6414e4cbbfd0e8ec28aa086b1170b6bf9396159fc0023dc29e05f0` |
| `search.inc` | `c/search.inc` | `fce31362612f8a9e027743ab62a6094134e654eea43df15d5e367692ee097e32` |
| `rx.inc` | `c/rx.inc` | `7cd75689f856b9c1125ac2d8e6b454c66f4550bc07d714bac23ebdc46ac62c62` |
| `call.inc` | `c/call.inc` | `6a798571cdbe4deb3939b66e97a0c7ad01a2245c5619149cb08131c27f541f5c` |
| `pause.inc` | `c/pause.inc` | `bf135cd45578a600a8c3c93ab0bc0e716845a794dc7bac7ee40aff2984120b0b` |
| `models/pace.bin` | `weights/pace.bin` | `e0d55215878d84804e43a9c984a0eeec13f6f1acd302c83b6b6980dfecbfdbae` |

## Changes

None.

## Build

`CMakeLists.txt` makes the static library `pace_static` with full optimization and
fast math in every build type. The author's Makefile uses `-O3` alone. NereusSDR adds `-ffast-math` (`/fp:fast` with MSVC), as for the other two;
the author's own check and the two-receiver test run with it.
The flags are private to that target. Several modems in one program are allowed (`pace.h:3`).

## Test data

`tests/data/voice/pace/` holds `speech.wav`, from `example/`, unchanged. It is used by the tests
only and ships in no package. PACE has no `test_*.c`: its check is the `check` step of
`c/Makefile`, which `tests/tst_voice_vocoder_selftests.cpp` repeats through the library.
`speech.wav` is from the CSTR VCTK Corpus 0.92, speaker p266, sentences 002 to 004, converted to 16 kHz, trimmed and
set to an even loudness, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (upstream `example/README.md`).

| File | SHA-256 |
| --- | --- |
| `speech.wav` | `bd0355d113717059682b65d3d44723e1a23a3a72d1f51d501ad31691ef136337` |
