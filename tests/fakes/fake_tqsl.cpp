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
#include <aclapi.h>
#else
#include <csignal>
#endif

#include <cstdio>
#include <string>

// How many others than this user may do anything with the file, or -1.
static int othersWithAccess(const QString& path)
{
#ifdef Q_OS_WIN
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) { return -1; }
    alignas(TOKEN_USER) char user[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    DWORD size = 0;
    const bool known = GetTokenInformation(token, TokenUser, user, sizeof(user), &size);
    CloseHandle(token);
    PACL list = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const std::wstring name = QDir::toNativeSeparators(path).toStdWString();
    if (!known || GetNamedSecurityInfoW(name.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &list,
                                        nullptr, &descriptor) != ERROR_SUCCESS) { return -1; }
    int others = list ? 0 : -1; // Without a list everybody may.
    for (DWORD i = 0; list && i < list->AceCount; ++i) {
        void* entry = nullptr;
        if (!GetAce(list, i, &entry)) { others = -1; break; }
        auto* const allowed = static_cast<ACCESS_ALLOWED_ACE*>(entry);
        if (allowed->Header.AceType == ACCESS_DENIED_ACE_TYPE) { continue; }
        if (allowed->Header.AceType != ACCESS_ALLOWED_ACE_TYPE
            || (allowed->Mask != 0 && !EqualSid(&allowed->SidStart, reinterpret_cast<TOKEN_USER*>(user)->User.Sid))) { ++others; }
    }
    LocalFree(descriptor);
    return others;
#else
    const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::ReadOther | QFileDevice::WriteGroup
        | QFileDevice::WriteOther;
    return (QFileInfo(path).permissions() & others) == QFileDevice::Permissions() ? 0 : 1;
#endif
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const QStringList arguments = app.arguments().mid(1);
    const QString path = arguments.value(arguments.size() - 1);
    QFile contacts(path);
    const bool open = contacts.open(QIODevice::ReadOnly);
    const QJsonObject seen{{"arguments", QJsonArray::fromStringList(arguments)}, {"file", path}, {"opened", open},
                           {"adif", QString::fromUtf8(contacts.readAll())},
                           {"others", othersWithAccess(path)}};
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
