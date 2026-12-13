# Vendored codec provenance

Updated 2026-12-13 by J.J. Boyd (KG4VCF) with OpenAI Codex assistance.

The compiled codec comes from [freedv/rade_c](https://github.com/freedv/rade_c/tree/79e3374f1cebd8bbccf037243c7f6d83b1ebac14)
at `79e3374f1cebd8bbccf037243c7f6d83b1ebac14` (2026-12-01, API 2.4).
This replaces `c8a3dc156045cae2cd251e1a4be0c304c9ddf2f9` (API 2.2).
The upstream BSD notices, generated-model notices, inline comments and
OFDM line endings are preserved. See the [audio review](../../docs/architecture/2026-12-13-freedv-audio.md)
for integration decisions and the related FreeDV and Codec2 revisions.

## Recorded hashes

SHA-256 of all unmodified upstream sources and both versions of the API header.
The CMake file, local Opus header patch and retained legacy tools are described below.

| File | SHA-256 |
| --- | --- |
| `src/_kiss_fft_guts.h` | `25fbd1b559e52dd255bc0129806c84c863f21bbafe652c83e169438cff517a9e` |
| `src/kiss_fft.c` | `f16ca65e00a766c8c17bbd8c068168e9615c9b9e493fda2acf2822d743cc40c8` |
| `src/kiss_fft.h` | `cef46109553a42087a7efde3f0a133b96c78561d6b0a0764651b37cf0be1f035` |
| `src/kiss_fftr.c` | `fcd5fb59beae112c91a53832e4ff24242ef3192fa57f0845dd8dcbf11e46c16d` |
| `src/kiss_fftr.h` | `6c44114389a80c558da06415a01e54f7438cc04a39033570280d7d5d26ede637` |
| `src/lpcnet_demo.c` | `5b2f48d1a656c97de0bdc4cee160b67b9379fe020cf7c43d2ae3aff161856b37` |
| `src/opus-nnet.c.diff` | `f8c8689fbfed55f636249aa302d2f17e375596e4a569d0f1f8df6d51fa04e18d` |
| `src/rade_acq.c` | `25ecbe2b9f3ff0a343ebb93613f0198c69ff93af36c484f19378e248feb73ccc` |
| `src/rade_acq.h` | `d65c382ad1ce64fe7f6b05dffbf21e0bf7607bf683654ca0294a72a1e7cbad66` |
| `src/rade_api.c` | `0c3754e92144b70e48d51eb544648b6b9535b6b4a651ca467db9494f632d0927` |
| `src/rade_api.h` (upstream) | `55d3cabbd80be50808a43eb4410b2bc5653e29df7dbce66f49c02912732f42a6` |
| `src/rade_api.h (with Windows export patch)` | `7ca794459d6ebdadd761c2de8fc770c096445846d704271a3c681073f62e923e` |
| `src/rade_ber_test.c` | `f1c8492963e248fecf5fe840124ae542d7377e24aebecb54f3d0524c12410161` |
| `src/rade_bpf.c` | `48a25350d830fc23c7c2bb36dcaf3d96c4598942826bdc503127ac8921b0b8e3` |
| `src/rade_bpf.h` | `4d3fc1f6a679de4e1909292310cf5f1eab6cb4b0540801d4780f4f9bf2ec54dc` |
| `src/rade_bpf_test.c` | `3eea97634690492c658ec599d5591aa9b620b300aa17e33fd7c124414a1ad117` |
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
| `src/rade_dsp.h` | `fbe3c2e6816911ce458aac205d93aefb1846ece8e00ab5581a4b674877108e76` |
| `src/rade_enc.c` | `5949619f45577479bfde7a708d853d1b0a3d75ed7b11ba105176e94322d23785` |
| `src/rade_enc.h` | `9a528b1fe7d8af952c38b9f8cf96b8937fe48323b1950e6688b8f8d2d093c5aa` |
| `src/rade_enc_data.c` | `1531c9cb3a9c28079d8ab01fc95802bdf58b8fe4edc927d114c5fb97fc178a27` |
| `src/rade_enc_data.h` | `baeda1501b24e69dbf9012277902e2f1eceec67cc4ea2c59a944132e8f6d1b64` |
| `src/rade_enc_v2.c` | `a23dbd7206f4ffff6a6c6d9267e23dde1ec3e0240e9ad458d222b8f644b89ee8` |
| `src/rade_enc_v2.h` | `ecc6ff9b93762ab5a43dcdce5cb2569253945283f384e22c4f0f9f6711643d00` |
| `src/rade_enc_v2_data.c` | `2b54ad912166f56b754044ef33021eb4da4679a1c752b9b2de9f8b023fd2c824` |
| `src/rade_enc_v2_data.h` | `dc178a5d94d89a9d4cacf328260fe0fa3db401e28a82e036ec6d827757911313` |
| `src/rade_enc_v2_test.c` | `fc972eb4240dbd9615a6964ce5aa8c2edb10deec67be37ae6bf0017d4ba709da` |
| `src/rade_ofdm.c` | `d7883f2fb4a683578a129a8acacaaaf80f33052fea5fa850811877b8dd37924b` |
| `src/rade_ofdm.h` | `2c81c89a626aa8f38a8c5032fed1c2d104966a0c3fc88e2bd265186101e68190` |
| `src/rade_rx.c` | `4a5d966ab2d83a7b55197f9b33f986984be9b41a5c4044eb1067e4caa2095002` |
| `src/rade_rx.h` | `c55d5b27e159e5a3fb0baba035a178561498879921e10bee21f37b78a0e1e413` |
| `src/rade_rx_iq.c` | `dbbe07404768a08b759d7a3d81e0cc4b4495c6172fc2cb5ae3f2952c0a3872fc` |
| `src/rade_rx_v2.c` | `c87f12793563e6f5e636b5ebea65cf40fcfcf5f147d48258b7c033afacc59297` |
| `src/rade_rx_v2.h` | `5051ed69b2ce3bb8f46880df0e1ee6095b64aede59737ebcbcf7de901c54576e` |
| `src/rade_rx_wav.c` | `77182d03ae694c1e402c10605386a68b351bb869cd2d9f3be6f24fdc68867015` |
| `src/rade_sync.c` | `64a73629c14411e82ad2a8f9e887da0716af072052a304f1a48875baa9ba203b` |
| `src/rade_sync.h` | `743c0df3f32070fd8280819ad81db96424f8dff50a789e86328fa802b7cedffd` |
| `src/rade_sync_data.c` | `f0cbf91142399ba74b531f84de388b8927e8edb1d0fb18c0860ab93db95e783b` |
| `src/rade_sync_data.h` | `95f937539610b0ff89682c2a8e4a80134905185f1dc876c6b8d3576642c04814` |
| `src/rade_tx.c` | `864f128be0622d78adca2f70c60dd30ad593b34822e91ebc0f90cc87bcd8abe5` |
| `src/rade_tx.h` | `798b09c90324bd59846fb4f5e6835e4d9ba15e7c8f354e5e74b803a145c92aac` |
| `src/rade_tx_iq.c` | `da240299c7a4c5e3c8bf8066a9cf3b53e2a92c0bd46144677e87ffe9b1a7d09c` |
| `src/rade_tx_v2.c` | `aed21fc16bb14884c076911903e8e802afed63623f4a1838c3f9cd78a61fb7eb` |
| `src/rade_tx_v2.h` | `167c9ada37f4ae5762df67a6382a223b878028c8e1de6716801d679b0ef7862b` |
| `src/rade_tx_wav.c` | `66cd8e1f5e0c569ce7c0391cc51b8cc880a256710a14aa4b780e9708eeeac59c` |
| `src/rade_v1_text_test.c` | `199cc1310be21e911a932fb0965352ad408bb129d2c79ce39f079e4b8069f639` |
| `src/rade_v2_constants.h` | `fa8ec164810e9912e72447ca90d63ce5505547ac418b5ed1e7c4af1391380a53` |
| `src/rade_v2_core.h` | `74d5dda96f68b56810c316b83cc25b0089d9fb4c3a837f57da2d6fa8bd31bb1d` |
| `src/rade_v2_ofdm.c` | `ae99a1e1ea9e9a3ffb8c5266d073e2830541dae8c68ce5510312c7cb216bfd82` |
| `src/rade_v2_ofdm.h` | `2fdefcc0e3d1889978fec7fb8202f860e7ba2e7e2f1cba16ae15e4eeec388c89` |
| `src/rade_v2_text_test.c` | `1689e3e6cdc0ba5c946519585bfbb0b9bf3b514f8b926fa6b77df0e18b769f6c` |
| `src/real2iq.c` | `0cea17871183d444cf13bbb64ac7b1e7508ecae51468022c4e00d7986d01220e` |

The second Opus patch is NereusSDR's own and has no upstream copy:

| File | SHA-256 |
| --- | --- |
| `src/opus-nnet.h.diff` | `668d3b0a8e0e472ac3301d4fb18f9408ec6502e8a11d5c7afc584805d4389dfd` |

## Nereus build adaptations retained

- Keep existing `rade` shared and imported `opus` targets, native MSVC Opus
  CMake build, non-Windows libm gating, Ninja make/byproducts fixes, macOS
  architecture handling, verified archive hash and model stash behavior.
- Keep Nereus's existing `opus-nnet.h.diff`: it exports the upstream neural
  functions and preserves the `_MSC_VER` guard absent in upstream's patch.
- Copy upstream `opus-nnet.c.diff` verbatim: raise convolution scratch from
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

Checked 2026-12-13 against a freedv/rade_c checkout at the pin: 61 files in
`src/` are byte-for-byte upstream, 3 differ on purpose, and 6 are older
radae_nopy files that rade_c does not have.

- `src/rade_api.h`: upstream bytes except the `RADE_EXPORT` block. The
  NereusSDR patch from 2026-05-14 (commit `bbab84aa3`) is kept: `__stdcall`
  is dropped from the two Windows definitions and the comment that explains
  it stays above the block. Upstream's `__declspec(...) __stdcall` before the
  return type is MSVC error C2059, and the Windows release package is built
  with MSVC. Nothing else in the file differs from upstream.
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
`src/rade_api.h:107-174` and `src/rade_api.c:216-229`.
