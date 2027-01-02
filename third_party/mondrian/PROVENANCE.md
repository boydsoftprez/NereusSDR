# MONDRIAN provenance

MONDRIAN by Pieter Ibelings (N4IP), MIT license (`LICENSE`).

- Repository: https://github.com/ibelinp/mondrian-vocoder
- Commit: `c3c62eeb885149a9dfc23cc3eafc27180d6a678c` (2027-01-01)
- Copied: 2027-01-01 by J.J. Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code

Only the files the library needs are here. They are the bytes of the commit
itself, with its LF line endings; `.gitattributes` keeps Git from converting
them. `CMakeLists.txt` and this file are NereusSDR's own.

| File | Upstream path | SHA-256 |
| --- | --- | --- |
| `LICENSE` | `LICENSE` | `279afb6dd540d68f8d7d99f8b1a898431d00f8dfe9b649f6bc101c3f0bd86472` |
| `mondrian.c` | `c/mondrian.c` | `b1f5e149a5d4ec3ede598264ca35651106df94db7fd1c68760537325ac18873b` |
| `mondrian.h` | `c/mondrian.h` | `d0e7cfca7c125566efe90daf9852e6d175f48403e0623fe3aeda6c291dc13f3d` |
| `rx.inc` (upstream) | `c/rx.inc` | `b9d1f8da6056b9170d6a6bd16a61a11e7dd422cab89febbd8168216fcb9c943f` |
| `rx.inc` (with our change) | `c/rx.inc` | `cec582dbef6407fcedd3a6b90453fba4bb97dfb22906e98a2586f1d63f7cbf4b` |
| `notch.inc` | `c/notch.inc` | `92df504f55f4e2f3dec46927f0fcf1891c05ec0b153b0da7c295c9cebb371f29` |
| `models/mondrian.bin` | `weights/mondrian.bin` | `0ed4159a40a8af90926457c9a92584faaeaee7702bd1ce63cf22bf018a75a9aa` |
| `models/mondrian_lite.bin` | `weights/mondrian_lite.bin` | `95e4e54751f27fcf18aa503e65290fa2214d3f05c44efb21058c925de6a4fefc` |

## Our one change

`rx.inc:196`, in `id_viterbi()`:

```diff
-    static int8_t back[WRAPS * N][NS];
+    int8_t back[WRAPS * N][NS] = {{0}};
```

The table was shared by every receiver in the program, so two receivers on two
threads could read each other's callsign bits. NereusSDR can have several slices
in MONDRIAN, so each call now has its own (about 10 kB on the stack). It starts
at zero, as a static one does, so every entry is a valid table index from the
start. Nothing else is changed. The change is to be offered to the author.
Drop it when upstream has the same.

## Build

`CMakeLists.txt` makes the static library `mondrian_static` with full optimization and
fast math in every build type. The author asks for `-O3 -ffast-math`, in debug builds too (`docs/using_mondrian.md:10`).
The flags are private to that target. Upstream allows one receiver at a time in a program (`docs/using_mondrian.md:39`); our change above lifts that.

## Test data

`tests/data/voice/mondrian/` holds `test_mondrian.c`, `testdata/` and `testdata_lite/`, from `c/`, unchanged. It is used by the tests
only and ships in no package.
The speech in `testdata` and `testdata_lite` is LibriSpeech, speaker 911, 911-128684-0000,
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (upstream `example/README.md`).

| File | SHA-256 |
| --- | --- |
| `test_mondrian.c` | `1c97959dd132a1008b12a92afcb600f3e324f1e839e0c973841de9cd1372875f` |
| `testdata/dec_csi.f32` | `d099684787f07b1aaa2d2d1b156029d3d39727a1657c82db098e69a2a3f9136e` |
| `testdata/dec_out.f32` | `0498dcc9f4987f02c5a13d38c0258fe96334fda5ae52f4f95e8ae6ed9c42111c` |
| `testdata/dec_z.f32` | `3da5611df42a5d666ae65abb9d7573b9e5784b06bb13fb46122e10f0343c85ca` |
| `testdata/enc_out.f32` | `d2107fafd1e084ef11a80b5202e861521aaaa7ade5be7bf275525c3a64f8d049` |
| `testdata/speech.f32` | `55fafc15f3e9ade858a6bceb24f6c71c24c919a27fd774ab51bf1cd294dbd1b9` |
| `testdata/tx_audio.f32` | `86ecce7b94ed3ed0499f0efcc8fd034fd99196ec9d6fb141ba654ddd44319afc` |
| `testdata_lite/dec_csi.f32` | `1196bbe8544b03cf9b5fe77eb647c7d29439560d9a5d1322dd96786ec96cfc68` |
| `testdata_lite/dec_out.f32` | `72ce3af91d2546e193ee66fab0eb2541b5d22cd02644bfda19be301c18421529` |
| `testdata_lite/dec_z.f32` | `2f94fd1b7c6eec565e29d045384ecad79d8843c6928dde0b86b5d7ae9ce3c10f` |
| `testdata_lite/enc_out.f32` | `604deeced232a437cfbcd15d6fa5dc5977c0903f318884abd954265644541895` |
| `testdata_lite/speech.f32` | `43e6f6a3d0fd4093b80acf07b06e940026d2a6dd3257d9a66857763b3f38b73a` |
| `testdata_lite/tx_audio.f32` | `0d3e084f3c2fbfc3d741e49a8c140facb29c3aceb8f66bf8255bddf51a934f51` |
| `testdata_lite/tx_symbols.f32` | `6335dedcf0ae38a9c70b2ca452f7c8b5cdf1787b13b906d78c5a0e6c04ec8974` |
