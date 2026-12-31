#pragma once

// =================================================================
// src/core/ModelPaths.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original (no Thetis equivalent — Thetis bundles rnnoise
// as a DLL and loads it via P/Invoke; NereusSDR resolves the .bin
// file path at runtime across platform install layouts).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-04-23 — Written for NereusSDR by J.J. Boyd (KG4VCF),
//                 with AI-assisted development via Anthropic Claude Code.
//   2026-04-23 — Added rnnoiseDefaultSmallBin() and dfnrModelTarball()
//                 helpers for Sub-epic C-1 packaging.
//   2026-09-25 - setDfnrModelTarballForTest() (NEREUS_BUILD_TESTS only), so
//                 a test can make the DFNR model missing (R-R3-39), by
//                 J.J. Boyd (KG4VCF), with AI-assisted implementation via
//                 Anthropic Claude Code.
//   2026-12-31 - nora2Bin(), paceBin(), mondrianBin(), mondrianLiteBin() and
//                 fopenPath() (R-DV-02), by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include <QByteArray>
#include <QString>

namespace NereusSDR::ModelPaths {

// Path to the bundled rnnoise "Default (large)" model. Resolves to:
//   macOS:   .app/Contents/Resources/models/rnnoise/Default_large.bin
//   Linux:   <exe-dir>/../share/NereusSDR/models/rnnoise/Default_large.bin
//            OR <XDG_DATA>/NereusSDR/models/rnnoise/Default_large.bin
//   Windows: <exe-dir>/models/rnnoise/Default_large.bin
//   Dev:     <source>/third_party/rnnoise/models/Default_large.bin
//            (located via relative path from the build-dir binary)
//
// Returns empty QString if the file isn't found at any of the search
// locations. The caller should warn and disable NR3 in that case.
// See docs/architecture/phase3g-rx-epic-c1-nr-xplat-plan.md Task 22
// for packaging details.
QString rnnoiseDefaultLargeBin();

// Path to the bundled rnnoise "Default (small)" model. Same probe
// sequence as rnnoiseDefaultLargeBin() but for Default_small.bin.
// Returns empty QString if not found.
QString rnnoiseDefaultSmallBin();

// Path to the bundled DeepFilterNet3 ONNX model tarball. Resolves to:
//   macOS:   .app/Contents/Resources/models/dfnet3/DeepFilterNet3_onnx.tar.gz
//   Linux:   <exe-dir>/../share/NereusSDR/models/dfnet3/DeepFilterNet3_onnx.tar.gz
//            OR <XDG_DATA>/NereusSDR/models/dfnet3/DeepFilterNet3_onnx.tar.gz
//   Windows: <exe-dir>/models/dfnet3/DeepFilterNet3_onnx.tar.gz
//   Dev:     <source>/third_party/deepfilter/models/DeepFilterNet3_onnx.tar.gz
//            (located via relative path from the build-dir binary)
//
// Returns empty QString if not found. The caller should warn and
// disable DFNR in that case.
QString dfnrModelTarball();

// Paths to the bundled models of the digital voice libraries: NORA V2,
// PACE V1, MONDRIAN and MONDRIAN Lite. The same search as above, in
// models/nora, models/pace and models/mondrian (in a development build,
// third_party/<library>/models). Each is empty when the file is missing.
QString nora2Bin();
QString paceBin();
QString mondrianBin();
QString mondrianLiteBin();

// `path` in the form a C library's fopen() can open: nora2_open(),
// pace_open() and mondrian_open() take such a path. On Windows fopen() reads
// it in the system code page; a path with characters that code page lacks is
// given in its short (8.3) form. Windows keeps short names per drive and they
// can be off; then the returned path does not open and the library reports
// the model as unusable.
QByteArray fopenPath(const QString& path);

#ifdef NEREUS_BUILD_TESTS
// Tests only: dfnrModelTarball() returns `path` (an empty string means the
// model is missing) until clearDfnrModelTarballForTest().
void setDfnrModelTarballForTest(const QString& path);
void clearDfnrModelTarballForTest();
#endif

} // namespace NereusSDR::ModelPaths
