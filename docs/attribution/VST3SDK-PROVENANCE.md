# VST 3 SDK Provenance - NereusSDR vendored-library inventory

This document catalogs Steinberg's VST 3 SDK as vendored into NereusSDR under
`third_party/vst3sdk/`. The Core (the desktop app's own Core and `nereusd`) uses its
hosting classes to load audio effect plugins on receive; the test tree builds its
`adelay` sample as a plugin to load in tests. Design:
`docs/architecture/2026-12-19-rx-vst3-plugins-design.md`; plan:
`docs/architecture/2026-12-19-rx-vst3-plugins-plan.md` (Task 0).

The SDK is MIT-licensed since 3.8. MIT is compatible with NereusSDR's GPLv3.

Developer material may name the SDK. User-facing text, release notes and the shipped
licence README do not use the "VST" name or logo (design 4.9); the shipped notice calls
it the "Steinberg audio plugin SDK" and gives its repository.

## Upstream

- **Project:** VST 3 SDK (Steinberg Media Technologies GmbH)
- **Repository:** https://github.com/steinbergmedia/vst3sdk
- **Tag:** `v3.8.1_build_84`
- **Commit (root):** `3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96`
- **Submodule `base`:** `fcf9da0bd27a16f7f03773a3a39822f28f5c8477`
- **Submodule `pluginterfaces`:** `4f547e8e102b47de4a8b8aaf343c73b700786372`
- **Submodule `public.sdk`:** `586dc5e6c8012c3e4b01c79389375cbe96bdb1da`
- **Vendored:** 2026-12-19 (receive plugins plan, Task 0)

The per-file SHA-256 hashes are in `third_party/vst3sdk/VERSION.txt`.

## License

`LICENSE.txt` at the top and in `base/`, `pluginterfaces/` and `public.sdk/` is the same
MIT text, kept unchanged and reproduced in `packaging/third-party-licenses/vst3sdk.txt`.
Each source file's own header points to that LICENSE file ("subject to the license terms
in the LICENSE file found in the top-level directory of this distribution").

## Files vendored

Kept at their upstream paths, so the SDK's own `#include` lines resolve with
`third_party/vst3sdk` on the include path:

| Path | Why |
|---|---|
| `LICENSE.txt`, `README.md` | Licence and upstream description. |
| `pluginterfaces/base/`, `pluginterfaces/gui/`, `pluginterfaces/vst/`, its `LICENSE.txt`, `README.md` | The interfaces every host and plugin uses. |
| `pluginterfaces/test/` | `itest.h`, which `public.sdk/source/vst/utility/testing.h` includes; the `adelay` fixture's factory uses it (plan Task 3). |
| `base/source/`, `base/thread/`, its `LICENSE.txt`, `README.md` | The SDK's `base` library (the `base` target in upstream `cmake/modules/SMTG_VST3_SDK.cmake`). |
| `public.sdk/source/common/` | The `sdk_common` target (NereusSDR builds the thread checker with `PlugProvider`'s `ConnectionProxy`, not the clipboard or URL opener), plus `memorystream` (plugin state) and `pluginview`. |
| `public.sdk/source/vst/hosting/` (without `test/`) | The `sdk_hosting` target, `plugprovider` (component and controller setup, as upstream's hosting samples use it) and the per-OS module loaders (`module_mac.mm`, `module_win32.cpp`, `module_linux.cpp`), which hosts add themselves. |
| `public.sdk/source/vst/moduleinfo/` | Reading a bundle's `moduleinfo.json` without loading its code (plan Task 6). |
| `public.sdk/source/vst/utility/` (without `test/`) | Utilities `sdk_hosting` and the plugin side use (`stringconvert`, `optional`, `uid`, `versionparser`, ...). |
| `public.sdk/source/vst/*.cpp`, `*.h` (top level) | The plugin-side `sdk` target, for building `adelay` in tests, and `vstpresetfile`, `vstinitiids` for hosting. |
| `public.sdk/source/main/` | Plugin entry points and factory, for building `adelay` in tests. |
| `public.sdk/samples/vst/adelay/` | The test fixture plugin (no VSTGUI; `again` needs VSTGUI). |
| `public.sdk/LICENSE.txt`, `README.md` | Licence and upstream description. |

## Files left out

- VSTGUI (`vstgui4` submodule) and the files that need it:
  `public.sdk/source/vst/vstguieditor.*`, `vstgui_linux_runloop_support.*`,
  `vstgui_win32_bundle_support.*`.
- `adelay`'s iOS editor (`source/interappaudio/`, `interappaudio/`) and its validator test
  (`source/exampletest.cpp`, which needs `public.sdk/source/vst/testsuite/`, not vendored).
- The `cmake`, `doc` and `tutorials` submodules, `vst3_doc` (including the logo artwork,
  which NereusSDR does not use), every other sample, the AU, AUv3, AAX and InterApp Audio
  wrappers, `public.sdk/source/vst/testsuite/`, and the `test/` folders under `hosting` and
  `utility`.

NereusSDR builds the parts it needs with its own CMake (plan Task 0) from upstream's
source lists in `cmake/modules/SMTG_VST3_SDK.cmake` at the tag above: `base`
(lines 19-89), `pluginterfaces` (92-198), `sdk_common` (201-255) and `sdk_hosting`
(342-395).

## Local change

None.
