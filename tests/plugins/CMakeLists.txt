# tests/plugins/CMakeLists.txt  (NereusSDR)
#
# Test fixture plugins for the receive plugin host (receive plugins plan,
# Tasks 3 and 6). Each is a real plugin module laid out the way the VST 3
# SDK's module loaders look for one (third_party/vst3sdk/public.sdk/source/
# vst/hosting/module_mac.mm, module_win32.cpp, module_linux.cpp), written
# under ${NEREUS_TEST_VST3_DIR}. Built only with the tests.
#
# Modification history (NereusSDR):
#   2026-12-19 - Created for the receive plugins plan (Task 3). Brian
#                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.

set(NEREUS_TEST_VST3_DIR ${CMAKE_BINARY_DIR}/tests/vst3 PARENT_SCOPE)
set(_vst3_out ${CMAKE_BINARY_DIR}/tests/vst3)
set(_sdk ${CMAKE_SOURCE_DIR}/third_party/vst3sdk)

if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    set(_vst3_arch x86_64)
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
    set(_vst3_arch aarch64)
else()
    set(_vst3_arch ${CMAKE_SYSTEM_PROCESSOR})
endif()

# Upstream's plugin-side library (the "sdk" target,
# cmake/modules/SMTG_VST3_SDK.cmake:258-339) with base and pluginterfaces,
# the parts a plugin without VSTGUI needs.
set(_vst3_plugin_sdk_sources
    ${_sdk}/base/source/baseiids.cpp
    ${_sdk}/base/source/fbuffer.cpp
    ${_sdk}/base/source/fdebug.cpp
    ${_sdk}/base/source/fdynlib.cpp
    ${_sdk}/base/source/fobject.cpp
    ${_sdk}/base/source/fstreamer.cpp
    ${_sdk}/base/source/fstring.cpp
    ${_sdk}/base/source/timer.cpp
    ${_sdk}/base/source/updatehandler.cpp
    ${_sdk}/base/thread/source/fcondition.cpp
    ${_sdk}/base/thread/source/flock.cpp
    ${_sdk}/pluginterfaces/base/conststringtable.cpp
    ${_sdk}/pluginterfaces/base/coreiids.cpp
    ${_sdk}/pluginterfaces/base/funknown.cpp
    ${_sdk}/pluginterfaces/base/ustring.cpp
    ${_sdk}/public.sdk/source/common/commoniids.cpp
    ${_sdk}/public.sdk/source/common/commonstringconvert.cpp
    ${_sdk}/public.sdk/source/common/pluginview.cpp
    ${_sdk}/public.sdk/source/main/pluginfactory.cpp
    ${_sdk}/public.sdk/source/main/moduleinit.cpp
    ${_sdk}/public.sdk/source/vst/utility/stringconvert.cpp
    ${_sdk}/public.sdk/source/vst/utility/testing.cpp
    ${_sdk}/public.sdk/source/vst/vstaudioeffect.cpp
    ${_sdk}/public.sdk/source/vst/vstbus.cpp
    ${_sdk}/public.sdk/source/vst/vstcomponent.cpp
    ${_sdk}/public.sdk/source/vst/vstcomponentbase.cpp
    ${_sdk}/public.sdk/source/vst/vsteditcontroller.cpp
    ${_sdk}/public.sdk/source/vst/vstinitiids.cpp
    ${_sdk}/public.sdk/source/vst/vstnoteexpressiontypes.cpp
    ${_sdk}/public.sdk/source/vst/vstparameters.cpp
    ${_sdk}/public.sdk/source/vst/vstrepresentation.cpp
)
if(APPLE)
    list(APPEND _vst3_plugin_sdk_sources ${_sdk}/public.sdk/source/main/macmain.cpp)
elseif(WIN32)
    list(APPEND _vst3_plugin_sdk_sources ${_sdk}/public.sdk/source/main/dllmain.cpp)
else()
    list(APPEND _vst3_plugin_sdk_sources ${_sdk}/public.sdk/source/main/linuxmain.cpp)
endif()

# nereus_test_vst3_module(<name> [BARE] <sources...>): one fixture plugin
# module. BARE leaves the SDK's plugin-side sources out.
function(nereus_test_vst3_module name)
    cmake_parse_arguments(_m "BARE" "" "" ${ARGN})
    if(_m_BARE)
        add_library(${name} MODULE ${_m_UNPARSED_ARGUMENTS})
    else()
        add_library(${name} MODULE ${_m_UNPARSED_ARGUMENTS} ${_vst3_plugin_sdk_sources})
    endif()
    target_include_directories(${name} PRIVATE
        ${_sdk} ${CMAKE_CURRENT_SOURCE_DIR}/fixtures)
    target_compile_definitions(${name} PRIVATE
        "$<IF:$<CONFIG:Debug>,DEVELOPMENT=1,RELEASE=1>")
    set_target_properties(${name} PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        OUTPUT_NAME ${name}
        AUTOMOC OFF
        AUTOUIC OFF
        AUTORCC OFF
        EXCLUDE_FROM_ALL ON)
    if(APPLE)
        # A loadable bundle: <name>.vst3/Contents/MacOS/<name>
        set_target_properties(${name} PROPERTIES
            BUNDLE TRUE
            BUNDLE_EXTENSION vst3
            MACOSX_BUNDLE_BUNDLE_NAME ${name}
            MACOSX_BUNDLE_GUI_IDENTIFIER org.nereussdr.tests.${name}
            LIBRARY_OUTPUT_DIRECTORY ${_vst3_out}/$<0:>)
        target_link_libraries(${name} PRIVATE "-framework CoreFoundation")
    elseif(WIN32)
        # <name>.vst3/Contents/x86_64-win/<name>.vst3 (a DLL)
        set_target_properties(${name} PROPERTIES
            PREFIX "" SUFFIX ".vst3"
            LIBRARY_OUTPUT_DIRECTORY ${_vst3_out}/${name}.vst3/Contents/${_vst3_arch}-win/$<0:>
            RUNTIME_OUTPUT_DIRECTORY ${_vst3_out}/${name}.vst3/Contents/${_vst3_arch}-win/$<0:>)
    else()
        # <name>.vst3/Contents/<arch>-linux/<name>.so
        set_target_properties(${name} PROPERTIES
            PREFIX "" SUFFIX ".so"
            LIBRARY_OUTPUT_DIRECTORY ${_vst3_out}/${name}.vst3/Contents/${_vst3_arch}-linux/$<0:>)
        target_link_libraries(${name} PRIVATE ${CMAKE_DL_LIBS} pthread)
    endif()
endfunction()

# Steinberg's adelay sample, unchanged (third_party/vst3sdk/public.sdk/
# samples/vst/adelay); its validator test file is not vendored.
nereus_test_vst3_module(adelay
    ${_sdk}/public.sdk/samples/vst/adelay/source/adelaycontroller.cpp
    ${_sdk}/public.sdk/samples/vst/adelay/source/adelayprocessor.cpp
    ${_sdk}/public.sdk/samples/vst/adelay/source/factory.cpp)

# A module that aborts when entered (Task 6, A7).
nereus_test_vst3_module(crash_on_load BARE
    ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/crash_on_load.cpp)
