// =================================================================
// src/core/ModelPaths.cpp  (NereusSDR)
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
//                 helpers for Sub-epic C-1 packaging. Refactored to
//                 share probe logic via internal probeModel() helper.
//   2026-09-25 - setDfnrModelTarballForTest() (NEREUS_BUILD_TESTS only), so
//                 a test can make the DFNR model missing (R-R3-39), by
//                 J.J. Boyd (KG4VCF), with AI-assisted implementation via
//                 Anthropic Claude Code.
//   2026-12-31 - nora2Bin(), paceBin(), mondrianBin(), mondrianLiteBin() and
//                 fopenPath() (R-DV-02), by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include "ModelPaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#include <windows.h>

#include <vector>
#endif

#ifdef NEREUS_BUILD_TESTS
#include <QMutex>
#include <QMutexLocker>

#include <optional>
#endif

namespace NereusSDR::ModelPaths {

namespace {

// Probe a path and return it if readable, else empty.
QString probe(const QString& path)
{
    return QFile::exists(path) ? path : QString();
}

// Search all standard install locations for a model file given its
// subdirectory (e.g. "rnnoise", "dfnet3" or "nora") and filename.
// The probe sequence is the same for every model:
//   1. <exeDir>/models/<subdir>/<filename>         Windows portable / Linux installed adjacent
//   2. <exeDir>/../Resources/models/<subdir>/...   macOS .app bundle
//   3. <exeDir>/../share/NereusSDR/models/<subdir>/... Linux install prefix
//   4. <XDG_DATA>/NereusSDR/models/<subdir>/...    XDG (Linux user install)
//   5-7. Dev build fallbacks (2-4 levels up from build-dir binary)
QString probeModel(const QString& subdir, const QString& filename)
{
    const QString exeDir = QCoreApplication::applicationDirPath();
    const QString base   = QStringLiteral("/models/") + subdir + QStringLiteral("/") + filename;

    // 1. Adjacent to the executable (Windows portable / Linux installed adjacent).
    QString p = probe(exeDir + base);
    if (!p.isEmpty()) { return p; }

    // 2. macOS .app bundle Resources.
    p = probe(exeDir + QStringLiteral("/../Resources") + base);
    if (!p.isEmpty()) { return QDir(p).canonicalPath(); }

    // 3. Linux install prefix (cmake --install -> /usr/local/share).
    p = probe(exeDir + QStringLiteral("/../share/NereusSDR") + base);
    if (!p.isEmpty()) { return QDir(p).canonicalPath(); }

    // 4. XDG data dir (Linux user install).
    const QString xdg = QStandardPaths::writableLocation(
        QStandardPaths::GenericDataLocation);
    if (!xdg.isEmpty()) {
        p = probe(xdg + QStringLiteral("/NereusSDR") + base);
        if (!p.isEmpty()) { return p; }
    }

    // 5-8. Dev build — binary is inside the build tree, source is a few levels up.
    //    Windows: build/NereusSDR.exe                              (1 level)
    //    Linux:   build/NereusSDR                                  (1 level)
    //    Linux:   build/bin/NereusSDR                              (2 levels)
    //    macOS:   build/NereusSDR.app/Contents/MacOS/NereusSDR     (4 levels)
    //    The third_party/<libname>/models/ path is relative to the repo root.
    const QString libname = (subdir == QStringLiteral("dfnet3"))
        ? QStringLiteral("deepfilter")
        : subdir;
    for (const char* rel : {
             "/../third_party/",
             "/../../third_party/",
             "/../../../third_party/",
             "/../../../../third_party/",
         }) {
        p = probe(exeDir + QLatin1String(rel) + libname
                  + QStringLiteral("/models/") + filename);
        if (!p.isEmpty()) { return QDir(p).canonicalPath(); }
    }

    return QString();
}

} // namespace

QString rnnoiseDefaultLargeBin()
{
    return probeModel(QStringLiteral("rnnoise"), QStringLiteral("Default_large.bin"));
}

QString rnnoiseDefaultSmallBin()
{
    return probeModel(QStringLiteral("rnnoise"), QStringLiteral("Default_small.bin"));
}

QString nora2Bin()
{
    return probeModel(QStringLiteral("nora"), QStringLiteral("nora2.bin"));
}

QString paceBin()
{
    return probeModel(QStringLiteral("pace"), QStringLiteral("pace.bin"));
}

QString mondrianBin()
{
    return probeModel(QStringLiteral("mondrian"), QStringLiteral("mondrian.bin"));
}

QString mondrianLiteBin()
{
    return probeModel(QStringLiteral("mondrian"), QStringLiteral("mondrian_lite.bin"));
}

QByteArray fopenPath(const QString& path)
{
#ifdef Q_OS_WIN
    const QString native = QDir::toNativeSeparators(path);
    const QByteArray plain = native.toLocal8Bit();
    if (QString::fromLocal8Bit(plain) == native) {
        return plain;
    }
    const auto* wide = reinterpret_cast<const wchar_t*>(native.utf16());
    const DWORD size = GetShortPathNameW(wide, nullptr, 0);
    if (size > 0) {
        std::vector<wchar_t> buffer(size);
        const DWORD length = GetShortPathNameW(wide, buffer.data(), size);
        if (length > 0 && length < size) {
            return QString::fromWCharArray(buffer.data(), int(length)).toLocal8Bit();
        }
    }
    return plain;
#else
    return QFile::encodeName(path);
#endif
}

#ifdef NEREUS_BUILD_TESTS
namespace {
QMutex g_dfnrOverrideMutex;
std::optional<QString> g_dfnrOverride;
} // namespace

void setDfnrModelTarballForTest(const QString& path)
{
    QMutexLocker lock(&g_dfnrOverrideMutex);
    g_dfnrOverride = path;
}

void clearDfnrModelTarballForTest()
{
    QMutexLocker lock(&g_dfnrOverrideMutex);
    g_dfnrOverride.reset();
}
#endif

QString dfnrModelTarball()
{
#ifdef NEREUS_BUILD_TESTS
    {
        QMutexLocker lock(&g_dfnrOverrideMutex);
        if (g_dfnrOverride) {
            return *g_dfnrOverride;
        }
    }
#endif
    return probeModel(QStringLiteral("dfnet3"), QStringLiteral("DeepFilterNet3_onnx.tar.gz"));
}

} // namespace NereusSDR::ModelPaths
