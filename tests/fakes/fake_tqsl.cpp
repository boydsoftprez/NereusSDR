// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original stand-in for the ARRL's TQSL program.
//
// It signs and sends nothing. It writes what it was given into the folder
// FAKE_TQSL_DIR, prints FAKE_TQSL_SAYS, and ends with FAKE_TQSL_EXIT: a number,
// "crash", or "sleep" to go on until it is stopped.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>
#ifdef Q_OS_WIN
#include <windows.h>
#if QT_VERSION < QT_VERSION_CHECK(6, 6, 0)
extern Q_CORE_EXPORT int qt_ntfs_permission_lookup;
#endif
#else
#include <csignal>
#endif

#include <cstdio>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
#ifdef Q_OS_WIN
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    const QNtfsPermissionCheckGuard permissions;
#else
    ++qt_ntfs_permission_lookup;
#endif
#endif
    const QStringList arguments = app.arguments().mid(1);
    const QString path = arguments.value(arguments.size() - 1);
    QFile contacts(path);
    const bool open = contacts.open(QIODevice::ReadOnly);
    const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::ReadOther | QFileDevice::WriteGroup
        | QFileDevice::WriteOther;
    const QJsonObject seen{{"arguments", QJsonArray::fromStringList(arguments)}, {"file", path}, {"opened", open},
                           {"adif", QString::fromUtf8(contacts.readAll())},
                           {"private", (QFileInfo(path).permissions() & others) == QFileDevice::Permissions()}};
    // What is there under this name is whole.
    const QDir dir(qEnvironmentVariable("FAKE_TQSL_DIR"));
    const QString name = QStringLiteral("run-%1.json").arg(dir.entryList({"run-*.json"}).size());
    QFile out(dir.filePath(name + ".part"));
    if (!out.open(QIODevice::WriteOnly)) { return 99; }
    out.write(QJsonDocument(seen).toJson());
    out.close();
    if (!out.rename(dir.filePath(name))) { return 99; }

    std::fputs(qgetenv("FAKE_TQSL_SAYS").constData(), stderr);
    std::fflush(stderr);
    const QByteArray end = qgetenv("FAKE_TQSL_EXIT");
    if (end == "sleep") {
        while (true) { QThread::sleep(1); }
    }
    if (end == "crash") {
#ifdef Q_OS_WIN
        TerminateProcess(GetCurrentProcess(), 0xC0000005);
#else
        std::raise(SIGKILL);
#endif
    }
    return end.toInt();
}
