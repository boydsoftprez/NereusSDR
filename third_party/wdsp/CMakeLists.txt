# WDSP DSP Library - static build for NereusSDR
#
# Based on TAPR/OpenHPSDR-wdsp 2.2.0 by Warren Pratt, NR0V
# Pinned source and retained extensions: docs/attribution/WDSP-PROVENANCE.md
# Cross-platform support via upstream wdsp_platform.h/wdsp_platform_posix.c,
# plus the retained NereusSDR scheduling, NR3/NR4 and Core glue sources.
#
# WDSP is licensed under GPL-2.0-or-later. NereusSDR distributes the
# combined work under GPLv3 via GPLv3 5(b) upgrade. See
# docs/attribution/WDSP-PROVENANCE.md.

cmake_minimum_required(VERSION 3.20)
project(wdsp C)

# WDSP 2.2.0 sources plus the retained NereusSDR extensions.
set(WDSP_SOURCES
    src/RXA.c
    src/TXA.c
    src/amd.c
    src/ammod.c
    src/amsq.c
    src/analyzer.c
    src/anf.c
    src/anr.c
    src/anull.c
    src/apfshadow.c
    src/bandpass.c
    src/calcc.c
    src/calculus.c
    src/cblock.c
    src/cfcomp.c
    src/cfir.c
    src/channel.c
    src/cmath.c
    src/compress.c
    src/delay.c
    src/dexp.c
    src/div.c
    src/doublepole.c
    src/dsplock.c
    src/eer.c
    src/emnr.c
    src/emph.c
    src/eq.c
    src/extrapolate.c
    src/fcurve.c
    src/fir.c
    src/firmin.c
    src/fmd.c
    src/fmmod.c
    src/fmsq.c
    src/functions.c
    src/gain.c
    src/gaussian.c
    src/gen.c
    src/icfir.c
    src/iir.c
    src/iobuffs.c
    src/iqc.c
    src/lmath.c
    src/main.c
    src/matchedCW.c
    src/meter.c
    src/meterlog10.c
    src/nbp.c
    src/netinterface_stub.c
    src/nnet.c
    src/nnio.c
    src/nnr.c
    src/nnrbypass.c
    src/nnr_model_0.c
    src/nnr_model_1.c
    src/nnr_model_2.c
    src/nnr_model_3.c
    src/nob.c
    src/nobII.c
    src/nurbs.c
    src/nurbs_fit.c
    src/nurbs_spline.c
    src/osctrl.c
    src/patchpanel.c
    src/phrot.c
    src/ps_sync_stub.c
    src/resample.c
    src/reshb.c
    src/rmatch.c
    src/rnnr.c
    src/sbnr.c
    src/sender.c
    src/shift.c
    src/siphon.c
    src/slew.c
    src/snb.c
    src/snoop.c
    src/ssql.c
    src/syncbuffs.c
    src/txgain_stub.c
    src/utilities.c
    src/varsamp.c
    src/version.c
    src/wbfm.c
    src/wcpAGC.c
    src/wisdom.c
    src/zetaHat.c
)

# Upstream's POSIX platform layer (wdsp_platform_posix.c) is compiled only on
# non-Windows; the legacy linux_port.c shim is no longer part of the build.
if(NOT WIN32)
    list(APPEND WDSP_SOURCES src/wdsp_platform_posix.c)
endif()

add_library(wdsp_static STATIC ${WDSP_SOURCES})

target_include_directories(wdsp_static
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Retained NR3 and NR4 backends:
#   rnnr.c (NR3) needs rnnoise.h + rnnoise symbols -> rnnoise_static
#   sbnr.c (NR4) needs specbleach_adenoiser.h + specbleach symbols -> specbleach_static
# PUBLIC linkage transitively exposes the targets' include dirs.
if(TARGET rnnoise_static)
    target_link_libraries(wdsp_static PUBLIC rnnoise_static)
endif()
if(TARGET specbleach_static)
    target_link_libraries(wdsp_static PUBLIC specbleach_static)

    # API compatibility shim for libspecbleach rename of
    # SpectralBleachParameters -> SpectralBleachAdaptiveParameters.
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/specbleach_compat")
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/specbleach_compat/specbleach_compat.h"
"/* NereusSDR specbleach API compatibility shim. */
#pragma once
#include <specbleach_adenoiser.h>
typedef SpectralBleachAdaptiveParameters SpectralBleachParameters;
")
    target_include_directories(wdsp_static PRIVATE
        "${CMAKE_CURRENT_BINARY_DIR}/specbleach_compat")
    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU|AppleClang")
        target_compile_options(wdsp_static PRIVATE
            "-include${CMAKE_CURRENT_BINARY_DIR}/specbleach_compat/specbleach_compat.h")
    elseif(CMAKE_C_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(wdsp_static PRIVATE
            "/FI${CMAKE_CURRENT_BINARY_DIR}/specbleach_compat/specbleach_compat.h")
    endif()
endif()

# FFTW3 - header needed for compilation, library for final link
if(FFTW3_INCLUDE_DIRS)
    target_include_directories(wdsp_static PRIVATE ${FFTW3_INCLUDE_DIRS})
endif()
if(FFTW3_LIBRARIES)
    target_link_libraries(wdsp_static PUBLIC ${FFTW3_LIBRARIES})
endif()

# Static build: WDSP_API/PORT are empty (no dllexport)
target_compile_definitions(wdsp_static PRIVATE
    WDSP_STATIC_BUILD
    "PORT="
    "WDSP_API="
    "WDSP_BUILD"
)

# Platform-specific configuration
if(WIN32)
    target_link_libraries(wdsp_static PRIVATE avrt)
    target_compile_definitions(wdsp_static PRIVATE
        _CRT_SECURE_NO_WARNINGS
        _USE_MATH_DEFINES
    )
    target_compile_options(wdsp_static PRIVATE
        $<$<C_COMPILER_ID:MSVC>:/wd4005>
    )
else()
    target_link_libraries(wdsp_static PRIVATE pthread m)
    target_compile_definitions(wdsp_static PRIVATE _GNU_SOURCE)
endif()

# Keep vendored upstream compiler diagnostics quiet; Nereus custom sources
# can be given their own warning flags separately.
set_source_files_properties(${WDSP_SOURCES}
    TARGET_DIRECTORY wdsp_static
    PROPERTIES COMPILE_OPTIONS
        "$<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-w>;$<$<C_COMPILER_ID:MSVC>:/W0>"
)
