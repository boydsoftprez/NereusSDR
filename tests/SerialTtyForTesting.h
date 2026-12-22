// no-port-check: NereusSDR-original test helper.
//
// SerialTtyForTesting: a real serial-named character device under /dev
// (tty*, cu.* or rfcomm*) on this computer, for the rotor tests that need
// a typed port the Core takes (issue 836). The tests link to it from a
// temporary folder, as a udev link would; nothing ever opens it, since
// the tests replace the rotor's transport. Empty on Windows, and on a
// computer with no such device (the test then skips).
//
// Modification history (NereusSDR):
//   2026-12-06: Created by J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code. Issue 836 review.
#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>

#ifndef Q_OS_WIN
#include <sys/stat.h>
#endif

namespace NereusSDR::TestSupport {

inline QString serialTtyForTesting()
{
#ifdef Q_OS_WIN
    return {};
#else
    const QDir dev(QStringLiteral("/dev"));
    const QStringList names = dev.entryList(
        {QStringLiteral("tty*"), QStringLiteral("cu.*"), QStringLiteral("rfcomm*")},
        QDir::System | QDir::Files | QDir::NoSymLinks, QDir::Name);
    for (const QString& name : names) {
        const QString path = dev.filePath(name);
        struct stat st {};
        if (::stat(QFile::encodeName(path).constData(), &st) == 0 && S_ISCHR(st.st_mode)) {
            return path;
        }
    }
    return {};
#endif
}

} // namespace NereusSDR::TestSupport
