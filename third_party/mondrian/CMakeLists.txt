# MONDRIAN by Pieter Ibelings (N4IP), https://github.com/ibelinp/mondrian-vocoder
# at c3c62eeb885149a9dfc23cc3eafc27180d6a678c. License: MIT (see LICENSE).
# What was copied, and any change of ours: PROVENANCE.md.
#
# Only the files listed here are compiled: mondrian.c includes rx.inc,
# and rx.inc includes notch.inc.

add_library(mondrian_static STATIC mondrian.c)
target_include_directories(mondrian_static PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
# Qt's generated source has no place in a C library, and with MSVC a Debug
# build could not compile it with the flags below.
set_target_properties(mondrian_static PROPERTIES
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
    set_target_properties(mondrian_static PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
    target_compile_definitions(mondrian_static PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(mondrian_static PRIVATE /O2 /fp:fast)
else()
    set_target_properties(mondrian_static PROPERTIES
        C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_compile_options(mondrian_static PRIVATE -O3 -ffast-math)
    target_link_libraries(mondrian_static PUBLIC m)
endif()
