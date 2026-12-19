// tests/plugins/fixtures/projectversion.h  (NereusSDR)
//
// no-port-check: NereusSDR-original. Stands in for the header Steinberg's
// CMake generates from cmake/templates/projectversion.h.in (VST 3 SDK
// v3.8.1_build_84) when it builds a sample plugin; the test tree builds
// the adelay sample with its own CMake, so it supplies the macros the
// sample's version.h reads.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 3). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.

#pragma once

#define MAJOR_VERSION_STR "3"
#define MAJOR_VERSION_INT 3
#define SUB_VERSION_STR "8"
#define SUB_VERSION_INT 8
#define RELEASE_NUMBER_STR "1"
#define RELEASE_NUMBER_INT 1
#define BUILD_NUMBER_STR "84"
#define BUILD_NUMBER_INT 84
#define FULL_VERSION_STR "3.8.1.84"
#define VERSION_STR "3.8.1"
