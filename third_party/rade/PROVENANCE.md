# Vendored codec provenance

Updated 2026-12-17 by J.J. Boyd (KG4VCF) with OpenAI Codex assistance.

The compiled codec comes from [freedv/rade_c](https://github.com/freedv/rade_c/tree/aae32b90a8f24188bd64f94b04a4e13e54cc7383)
at `aae32b90a8f24188bd64f94b04a4e13e54cc7383` (2026-12-16, API 2.5).
This replaces `c8a3dc156045cae2cd251e1a4be0c304c9ddf2f9` (API 2.2).
The upstream BSD notices, generated-model notices, inline comments and
OFDM line endings are preserved. See the [audio review](../../docs/architecture/2026-12-13-freedv-audio.md)
for integration decisions and the related FreeDV and Codec2 revisions.

## Recorded hashes

SHA-256 of all unmodified upstream sources and the upstream and patched public headers.
The CMake file, local Opus header patch and retained legacy tools are described below.

| File | SHA-256 |
| --- | --- |
| `src/_kiss_fft_guts.h` | `25fbd1b559e52dd255bc0129806c84c863f21bbafe652c83e169438cff517a9e` |
| `src/kiss_fft.c` | `f16ca65e00a766c8c17bbd8c068168e9615c9b9e493fda2acf2822d743cc40c8` |
| `src/kiss_fft.h` | `0a0550e5889aaddad14f5ef370c53e6eec2a34a6fe9b43be60a2898fa4e2aecf` |
| `src/kiss_fftr.c` | `fcd5fb59beae112c91a53832e4ff24242ef3192fa57f0845dd8dcbf11e46c16d` |
| `src/kiss_fftr.h` | `016c33f1ef558b6f1a885922e21b18be2889d622e403b98b2c09eafacf1ae4a5` |
| `src/lpcnet_demo.c` | `5b2f48d1a656c97de0bdc4cee160b67b9379fe020cf7c43d2ae3aff161856b37` |
| `src/rade_acq.c` | `25ecbe2b9f3ff0a343ebb93613f0198c69ff93af36c484f19378e248feb73ccc` |
| `src/rade_acq.h` | `d65c382ad1ce64fe7f6b05dffbf21e0bf7607bf683654ca0294a72a1e7cbad66` |
| `src/rade_api.c` | `fd0360dfc7705549094b953c7e5526cc8f47feef6d36fe8d08a81f9cf61f5ad6` |
| `src/rade_api.h` (upstream) | `36c94438c3b25a98a4d63a62037e916cba272abd56e0e5ba04720e4db07cd6e3` |
| `src/rade_api.h` (Windows export patch) | `2ba212ffc89d129ac8aebe5dfed371ef5f3da44eab32bae86d419dba29403c95` |
| `src/rade_ber_test.c` | `f1c8492963e248fecf5fe840124ae542d7377e24aebecb54f3d0524c12410161` |
| `src/rade_bpf.c` | `48a25350d830fc23c7c2bb36dcaf3d96c4598942826bdc503127ac8921b0b8e3` |
| `src/rade_bpf.h` | `4d3fc1f6a679de4e1909292310cf5f1eab6cb4b0540801d4780f4f9bf2ec54dc` |
| `src/rade_bpf_test.c` | `549347d77096774659a7e2b8830dc1308642aba58f37d107a4e416982bab09ab` |
| `src/rade_constants.h` | `f3f40f9e8a2907db2cadb9a1b9f0ecf64975dbf2904c0264fb430a37c176ec2d` |
| `src/rade_core.h` | `dfe6d00ddc438d4d68708bc0a537acf55486622383a631011b80d643c42a0744` |
| `src/rade_dec.c` | `57d03f51a99311133e33e25adec170b96760a92e5de4dd27f4a980b724412699` |
| `src/rade_dec.h` | `49b7c71f69900cc2120a20c4590f5696f67f8d0bdda5aa6e4896a8f4b4baeef2` |
| `src/rade_dec_data.c` | `b02b29406af9168a25539a2afee26a1f2eef76d84bd3bfb28bbb3771d94992ac` |
| `src/rade_dec_data.h` | `4f8ac776c5418979b72f9f4b570dd87cd54a22ac0113e27dac971ef6e0cf8e58` |
| `src/rade_dec_v2.c` | `de6355c97a2694f453085bc2f55ee8381cb689cd858fb73382d89a781c336c2e` |
| `src/rade_dec_v2.h` | `fa3554ac400bc35730f8ad99a8f40ebf76c619c82593fd32945bc062b1225b8f` |
| `src/rade_dec_v2_data.c` | `f06f591c4fb5b3aa142acd54d79731bfc87abcc7bd73ad603098c4f9221149c5` |
| `src/rade_dec_v2_data.h` | `9c21e8b19d54c928b8a82b4371e23672596367e6757fa3e263aae29c286670d1` |
| `src/rade_dec_v2_test.c` | `db08a2e4f06aeee3aed96597c0d94b16ad1694ab9987287cacdf89dc1ff2b00c` |
| `src/rade_dsp.c` | `7f1eae7d19311c3cf34613c7918332a13047dd72934f77d1262752f1672e4036` |
| `src/rade_dsp.h` | `3911b897e304ed65ec31571e2479506f4d131c8520ee568d3dbdd79b94d94161` |
| `src/rade_enc.c` | `5949619f45577479bfde7a708d853d1b0a3d75ed7b11ba105176e94322d23785` |
| `src/rade_enc.h` | `9a528b1fe7d8af952c38b9f8cf96b8937fe48323b1950e6688b8f8d2d093c5aa` |
| `src/rade_enc_data.c` | `1531c9cb3a9c28079d8ab01fc95802bdf58b8fe4edc927d114c5fb97fc178a27` |
| `src/rade_enc_data.h` | `baeda1501b24e69dbf9012277902e2f1eceec67cc4ea2c59a944132e8f6d1b64` |
| `src/rade_enc_v2.c` | `a23dbd7206f4ffff6a6c6d9267e23dde1ec3e0240e9ad458d222b8f644b89ee8` |
| `src/rade_enc_v2.h` | `ecc6ff9b93762ab5a43dcdce5cb2569253945283f384e22c4f0f9f6711643d00` |
| `src/rade_enc_v2_data.c` | `2b54ad912166f56b754044ef33021eb4da4679a1c752b9b2de9f8b023fd2c824` |
| `src/rade_enc_v2_data.h` | `dc178a5d94d89a9d4cacf328260fe0fa3db401e28a82e036ec6d827757911313` |
| `src/rade_enc_v2_test.c` | `a9d13f83eb9589d0e40dea82692c83508dac609edbe6b9dd910fedd0f929a723` |
| `src/rade_internal.h` | `849d7a751cd0a56944c5f4fa1c3a65227160e4d68031f4d1e888d5ec41791ee4` |
| `src/rade_ofdm.c` | `d7883f2fb4a683578a129a8acacaaaf80f33052fea5fa850811877b8dd37924b` |
| `src/rade_ofdm.h` | `2c81c89a626aa8f38a8c5032fed1c2d104966a0c3fc88e2bd265186101e68190` |
| `src/rade_rx.c` | `263ee017b2716255e4d7e0a3b75ac172610a82131dc462384314f1107f3b6ef3` |
| `src/rade_rx.h` | `6a928360788fdfc2a141976dee6ae50af3f15aee49a8f92457e2e1311b6ab2fb` |
| `src/rade_rx_iq.c` | `b7e7e0773e34df5802bc2c7d33707a80f6f52072c3261c3c34b66a8d2c964955` |
| `src/rade_rx_v2.c` | `0c526cd5ee279933341b41c4e665a4acb46e63233991416c48248a0126557b5b` |
| `src/rade_rx_v2.h` | `ba518dd1b802132b404da24e86449f0977e88d5b52993cdfa6ee555142d316d3` |
| `src/rade_rx_wav.c` | `782dcfbf58b2dbb2a3e356ec86f7f22cd569dc528c188f89c1f15b77d1e06f06` |
| `src/rade_speech.c` | `d49c203d73b60f65d585263cde53bfcce9a38035ea945306becef2101b1435a1` |
| `src/rade_speech.h` (upstream) | `ca93337427c086752f077500b50d15c6a42a6a6f5b0cbfe02d96dc37b3a0e136` |
| `src/rade_speech.h` (Windows export patch) | `16f1446dc9a0d109f36345202c8e5c7813c0b0c65e324e963e710187862a916c` |
| `src/rade_speech_test.c` | `1e6a1893e0c3f5576271d8b8a96999a03dbd682b39ea6c44c294f615c78f2c56` |
| `src/rade_sync.c` | `64a73629c14411e82ad2a8f9e887da0716af072052a304f1a48875baa9ba203b` |
| `src/rade_sync.h` | `743c0df3f32070fd8280819ad81db96424f8dff50a789e86328fa802b7cedffd` |
| `src/rade_sync_data.c` | `f0cbf91142399ba74b531f84de388b8927e8edb1d0fb18c0860ab93db95e783b` |
| `src/rade_sync_data.h` | `95f937539610b0ff89682c2a8e4a80134905185f1dc876c6b8d3576642c04814` |
| `src/rade_tx.c` | `e94a3b6a8385e826d14ce36f15a71855f937c1512115f3a244180bf0d1202150` |
| `src/rade_tx.h` | `cc2233dadefc3a08b77b6b615440e5400d5f3a83590e2fc8522e0b152ec537a4` |
| `src/rade_tx_iq.c` | `da240299c7a4c5e3c8bf8066a9cf3b53e2a92c0bd46144677e87ffe9b1a7d09c` |
| `src/rade_tx_v2.c` | `86ae7dea6d3596624239dd859f4a927cba75bcdd4e3038d93e60b899f6e9e59a` |
| `src/rade_tx_v2.h` | `1cc403df466b3fb9d0abeab24f49da1184724de7f29a84b3913dc2f3ec367da6` |
| `src/rade_tx_wav.c` | `66cd8e1f5e0c569ce7c0391cc51b8cc880a256710a14aa4b780e9708eeeac59c` |
| `src/rade_v1_text_test.c` | `8e1baabaae7c98ae6a9c17f8d10197bd7422de9fcd7a6557d16b90756d4eebdb` |
| `src/rade_v2_constants.h` | `fa8ec164810e9912e72447ca90d63ce5505547ac418b5ed1e7c4af1391380a53` |
| `src/rade_v2_core.h` | `74d5dda96f68b56810c316b83cc25b0089d9fb4c3a837f57da2d6fa8bd31bb1d` |
| `src/rade_v2_ofdm.c` | `ae99a1e1ea9e9a3ffb8c5266d073e2830541dae8c68ce5510312c7cb216bfd82` |
| `src/rade_v2_ofdm.h` | `2fdefcc0e3d1889978fec7fb8202f860e7ba2e7e2f1cba16ae15e4eeec388c89` |
| `src/rade_v2_text_test.c` | `1689e3e6cdc0ba5c946519585bfbb0b9bf3b514f8b926fa6b77df0e18b769f6c` |
| `src/real2iq.c` | `5490959ae33682b5a04bbac65068a5b2fcecefb15b21fe3847865d411577d296` |

Both patches apply to the existing NereusSDR Opus pin.

| File | SHA-256 |
| --- | --- |
| `src/opus-nnet.c.diff` | `f8c8689fbfed55f636249aa302d2f17e375596e4a569d0f1f8df6d51fa04e18d` |
| `src/opus-nnet.h.diff` | `668d3b0a8e0e472ac3301d4fb18f9408ec6502e8a11d5c7afc584805d4389dfd` |

## Nereus build adaptations retained

- Keep existing `rade` shared and imported `opus` targets, native MSVC Opus
  CMake build, non-Windows libm gating, Ninja make/byproducts fixes, macOS
  architecture handling, verified archive hash and model stash behavior.
- Keep Nereus's existing `opus-nnet.h.diff`: it exports the upstream neural
  functions and preserves the `_MSC_VER` guard needed by the NereusSDR Windows build.
- Retain the earlier `opus-nnet.c.diff` from 79e3374: raise convolution scratch from
  1536 to 2048 floats for V2 decoder's 1792 inputs. Apply both patches in all
  five ExternalProject build paths, including Windows and universal macOS.
  Native `cmake/NereusOpusPatches.cmake` verifies pinned source pre/postimages
  and applies only missing patches, supporting upgrades from a V1 build
  without reapplying its header patch. Unexpected source is rejected before
  either file changes.
- Add V2 source lists and current standalone IQ/WAV/text tools while preserving
  existing V1 convenience tool targets and files (except the
  `rade_callsign_test` target, see below).

## NereusSDR changes kept on top of upstream

Checked 2026-12-17 against the pinned checkout. 63 C sources and headers
match upstream byte-for-byte. Keep NereusSDR’s verified shared Opus build
for the media transport and modem. The speech self-test compares the public
API with direct vocoder calls. The SILK include is private to speech sources.

- `src/rade_api.h` and `src/rade_speech.h`: upstream bytes except the `RADE_EXPORT` block. The
  NereusSDR patch from 2026-05-14 (commit `bbab84aa3`) is kept: `__stdcall`
  is dropped from the two Windows definitions and the comment that explains
  it stays above the block. Upstream's `__declspec(...) __stdcall` before the
  return type is MSVC error C2059, and the Windows release package is built
  with MSVC. The empty export definition has its trailing space trimmed.
- `src/CMakeLists.txt`: NereusSDR's own build file (the adaptations above).
  The `rade_callsign_test` tool is no longer built: it calls
  `rade_tx_set_eoo_callsign` and `rade_rx_get_eoo_callsign`, which radae_nopy
  had and rade_c at the pin does not. Its source file stays in place.
- `src/opus-nnet.h.diff`: NereusSDR's MSVC-safe version, as described above.
- Kept from radae_nopy `b2891023f3aecdf8b1793618000b1be6bcb2c4d1`, absent
  from rade_c: `src/radae_rx_nopy.c`, `src/radae_tx_nopy.c`,
  `src/rade_api_nopy.c`, `src/rade_callsign_test.c`, `src/rade_demod_wav.c`,
  `src/rade_modulate_wav.c`. None is compiled into the `rade` library.

The notices NereusSDR ships for the compiled sources are generated from
this folder: `python3 scripts/collect-source-notices.py rade --output packaging/third-party-licenses/rade-notices.txt` writes
`packaging/third-party-licenses/rade-notices.txt`. Rerun it whenever the
source list in `src/CMakeLists.txt` changes.

The native adapter reads dimensions from the handle and requests an EOO
indicator for both modes. Only V1 supplies an EOO text buffer. See
`src/rade_api.h:102-159` and `src/rade_api.c:214-227`.
