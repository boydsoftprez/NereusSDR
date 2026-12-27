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

// Who else than this user may read, change or take over the file, or why that
// is not known. Empty when nobody may.
static QString othersWithAccess(const QString& path)
{
#ifdef Q_OS_WIN
    // An exFAT drive has no owners and no access lists.
    const std::wstring drive = QDir::toNativeSeparators(path.left(3)).toStdWString();
    DWORD kept = 0;
    if (GetVolumeInformationW(drive.c_str(), nullptr, 0, nullptr, nullptr, &kept, nullptr, 0) && !(kept & FILE_PERSISTENT_ACLS)) {
        return QStringLiteral("drive without permissions");
    }
    HANDLE token = nullptr;
    alignas(TOKEN_USER) char buffer[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
    DWORD size = 0;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) { return QStringLiteral("no token"); }
    const bool known = GetTokenInformation(token, TokenUser, buffer, sizeof(buffer), &size);
    CloseHandle(token);
    if (!known) { return QStringLiteral("no user"); }
    const PSID user = reinterpret_cast<TOKEN_USER*>(buffer)->User.Sid;
    PACL list = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    std::wstring name = QDir::toNativeSeparators(path).toStdWString();
    const DWORD error = GetNamedSecurityInfoW(name.data(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &list,
                                              nullptr, &descriptor);
    if (error != ERROR_SUCCESS) { return QStringLiteral("error %1").arg(error); }
    // Qt lets others see the date and size of a file that is only for its owner.
    constexpr DWORD kReach = FILE_READ_DATA | FILE_WRITE_DATA | FILE_APPEND_DATA | DELETE | WRITE_DAC | WRITE_OWNER
        | GENERIC_READ | GENERIC_WRITE | GENERIC_ALL;
    QStringList out;
    if (!list) { out << QStringLiteral("everybody"); }
    for (DWORD i = 0; list && i < list->AceCount; ++i) {
        void* entry = nullptr;
        if (!GetAce(list, i, &entry)) {
            out << QStringLiteral("not readable");
            continue;
        }
        auto* const allowed = static_cast<ACCESS_ALLOWED_ACE*>(entry);
        if (allowed->Header.AceType == ACCESS_DENIED_ACE_TYPE || !(allowed->Mask & kReach) || EqualSid(&allowed->SidStart, user)) { continue; }
        wchar_t who[256] = L"?";
        wchar_t domain[256];
        DWORD whoSize = 256;
        DWORD domainSize = 256;
        SID_NAME_USE use;
        LookupAccountSidW(nullptr, &allowed->SidStart, who, &whoSize, domain, &domainSize, &use);
        out << QStringLiteral("%1: %2").arg(QString::fromWCharArray(who)).arg(allowed->Mask, 0, 16);
    }
    LocalFree(descriptor);
    return out.join(QStringLiteral(", "));
#else
    const QFileDevice::Permissions others = QFileDevice::ReadGroup | QFileDevice::ReadOther | QFileDevice::WriteGroup
        | QFileDevice::WriteOther;
    return (QFileInfo(path).permissions() & others) == QFileDevice::Permissions() ? QString() : QStringLiteral("others");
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
