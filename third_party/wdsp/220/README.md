# WDSP 2.2.0 integration build

This experimental backend uses Warren Pratt's [TAPR WDSP 2.2.0 release](https://github.com/TAPR/OpenHPSDR-wdsp/tree/92e842f90aa903f56f48a5df9a9375cdb1db7c38/wdsp%202.2.0), released December 15, 2026. The default build remains the vendored 2.10 backend. Use a separate build directory and the normal Nereus platform options.

```sh
cmake -S . -B build-220 -DNEREUS_WDSP_220=ON
cmake --build build-220 --target wdsp220-smoke --config Release
cmake --build build-220 --config Release
```

Run the wdsp220-smoke executable under build-220/third_party/wdsp (Release subfolder with multi-config generators, unless your build overrides runtime output paths). It checks version 220, invalid block sizes, two-input diversity summing, RX and TX tone processing, live rate configuration errors and teardown. No radio is required. Keep transmit disconnected during initial bench verification.

## Source and build

Configuration requires Git and Python 3.8 or newer. The first configure fetches the pinned TAPR commit into the build directory. For an offline WDSP build, pass -DWDSP_TAPR_REPO=/path/to/OpenHPSDR-wdsp with that commit available. Other Nereus dependencies still follow the normal project setup.

sources.txt identifies the origin of each staged file. prepare.py normalizes line endings and applies nereus.patch to the staging copy. Edit the patch or retained source, never the generated files. The existing voice model arrays nnr_model_0.c and nnr_model_1.c are compiled directly from the Nereus tree. Upstream copyright and GPL notices remain applicable. See also [the Nereus WDSP provenance record](../../../docs/attribution/WDSP-PROVENANCE.md) for the retained files.

This build uses TAPR's new platform layer, channel checks, half-band resampling, diversity and WBFM code. It merges the PS3 and IQC updates with Nereus correction status, file handling and shutdown logic. The Nereus EQ, CFC, NR3/4, float noise blankers, worker instrumentation, meter and tuning extensions remain. The C++ facade checks channel creation before seeding the DSP or admitting a worker.

## Before enabling by default

- Build Core, desktop and daemon on Linux, macOS and Windows with the actual models and external libraries. Run the existing WDSP, channel lifecycle, PS3, diversity, EQ and noise reduction suites. Exercise asynchronous failure recovery and queued setters on a rejected open.
- Verify real model loading, switching, CPU limits and NR3/4 audio. This port retains the two-slot Nereus voice model interface and conventional receive path. CW models and the neural bypass path are pending.
- Compare PureSignal feedback and saved correction round trips on a bench. Check 384 kHz WBFM on hardware. Adaptive nulling is compiled but has no new Nereus controls in this branch.
- Review the remaining return codes at application call sites and audit the staged source inventory before promotion. The existing 2.10 provenance audit covers the default tree only.
