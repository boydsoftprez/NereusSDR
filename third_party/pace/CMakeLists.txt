# PACE V1 by Pieter Ibelings (N4IP), https://github.com/ibelinp/pace-vocoder
# at 1564ab75ab60cd45240ddf4b029721491f4a265a. License: MIT (see LICENSE).
# What was copied, and any change of ours: PROVENANCE.md.
#
# Only the files listed here are compiled: pace.c includes tables.h and the six .inc files.

add_library(pace_static STATIC pace.c net.c)
target_include_directories(pace_static PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# Qt's generated source has no place in a C library, and with MSVC a Debug
# build could not compile it with the flags below.
set_target_properties(pace_static PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)

# Full optimization and fast math in every build type, Debug included: without
# them the networks are several times slower. PRIVATE, so they reach no other
# target and no link line. With GCC and Clang, -ffast-math on a link line can
# add start-up code that changes floating point for the whole program.
if(MSVC)
    # /O2 and the run-time checks of a Debug build exclude each other. The
    # variable is this directory's own copy.
    string(REGEX REPLACE "/RTC[^ ]*" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    # `restrict` needs the C11 mode there.
    set_target_properties(pace_static PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
    target_compile_definitions(pace_static PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(pace_static PRIVATE /O2 /fp:fast)
else()
    set_target_properties(pace_static PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_compile_options(pace_static PRIVATE -O3 -ffast-math)
    target_link_libraries(pace_static PUBLIC m)
endif()
