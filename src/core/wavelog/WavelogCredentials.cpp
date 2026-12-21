// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original integration with desktop credential stores.
#include "WavelogCredentials.h"

#include "WavelogSync.h"
#include "core/AppSettings.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <wincred.h>
#elif defined(Q_OS_MACOS)
#include <Security/Security.h>
#elif defined(Q_OS_LINUX)
#include <QProcess>
#endif

namespace NereusSDR::WavelogCredentials {
namespace {
constexpr auto kCredentialId = "Wavelog/CredentialId";
constexpr auto kEnabled = "Wavelog/Enabled";

enum class Action { Read, Write, Delete };

// Only a random reference lives in the settings file. The URL goes inside
// the credential too, so restoring or editing settings cannot redirect a key.
bool accessStore(Action action, const QUuid& id, QByteArray& data)
{
    if (id.isNull()) { return false; }
    const QString account = id.toString(QUuid::WithoutBraces);
#ifdef Q_OS_WIN
    std::wstring target = ("NereusSDR/Wavelog/" + account).toStdWString();
    if (action == Action::Delete) {
        return CredDeleteW(target.c_str(), CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND;
    }
    if (action == Action::Read) {
        PCREDENTIALW stored = nullptr;
        if (!CredReadW(target.c_str(), CRED_TYPE_GENERIC, 0, &stored)) { return false; }
        data = QByteArray(reinterpret_cast<const char*>(stored->CredentialBlob), stored->CredentialBlobSize);
        CredFree(stored);
        return true;
    }
    CREDENTIALW item{};
    item.Type = CRED_TYPE_GENERIC;
    item.TargetName = target.data();
    item.Persist = CRED_PERSIST_LOCAL_MACHINE;
    item.CredentialBlob = reinterpret_cast<LPBYTE>(data.data());
    item.CredentialBlobSize = static_cast<DWORD>(data.size());
    return CredWriteW(&item, 0);
#elif defined(Q_OS_MACOS)
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(nullptr, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, CFSTR("NereusSDR Wavelog"));
    CFStringRef user = account.toCFString();
    CFDictionarySetValue(query, kSecAttrAccount, user);
    CFRelease(user);
    OSStatus result;
    if (action == Action::Read) {
        CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
        CFTypeRef found = nullptr;
        result = SecItemCopyMatching(query, &found);
        if (result == errSecSuccess) {
            data = QByteArray::fromCFData(static_cast<CFDataRef>(found));
            CFRelease(found);
        }
    } else if (action == Action::Delete) {
        result = SecItemDelete(query);
        if (result == errSecItemNotFound) { result = errSecSuccess; }
    } else {
        CFDataRef bytes = data.toCFData();
        CFMutableDictionaryRef change = CFDictionaryCreateMutable(nullptr, 0,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        CFDictionarySetValue(change, kSecValueData, bytes);
        result = SecItemUpdate(query, change);
        if (result == errSecItemNotFound) {
            CFDictionarySetValue(query, kSecValueData, bytes);
            result = SecItemAdd(query, nullptr);
        }
        CFRelease(change);
        CFRelease(bytes);
    }
    CFRelease(query);
    return result == errSecSuccess;
#elif defined(Q_OS_LINUX)
    // secret-tool receives the secret via stdin, never in process arguments.
    QStringList args;
    if (action == Action::Write) {
        args << "store" << "--label=NereusSDR Wavelog";
    } else {
        args << (action == Action::Read ? "lookup" : "clear");
    }
    args << "application" << "NereusSDR" << "wavelog" << account;
    QProcess tool;
    tool.start(QStringLiteral("/usr/bin/secret-tool"), args);
    if (action == Action::Write) { tool.write(data); }
    tool.closeWriteChannel();
    if (!tool.waitForFinished(5000) || tool.exitStatus() != QProcess::NormalExit
        || tool.exitCode() != 0) {
        return false;
    }
    if (action == Action::Read) { data = tool.readAllStandardOutput(); }
    return true;
#else
    Q_UNUSED(action);
    Q_UNUSED(data);
    return false;
#endif
}

QUuid credentialId()
{
    return QUuid(AppSettings::instance().value(kCredentialId).toString());
}
} // namespace

bool remembered()
{
    return !credentialId().isNull();
}

bool save(const WavelogSync& sync)
{
    // Never resume with a previous key if a replacement fails to save.
    AppSettings& settings = AppSettings::instance();
    settings.remove(kEnabled);
    if (!sync.validServer() || sync.key().isEmpty()) { return false; }
    QUuid id = credentialId();
    if (id.isNull()) { id = QUuid::createUuid(); }
    QByteArray data = QJsonDocument(QJsonObject{{"server", sync.server()}, {"key", sync.key()}})
                          .toJson(QJsonDocument::Compact);
    if (!accessStore(Action::Write, id, data)) { return false; }
    settings.setValue(kCredentialId, id.toString(QUuid::WithoutBraces));
    settings.setValue(kEnabled, sync.enabled() ? "True" : "False");
    return true;
}

bool forget()
{
    AppSettings& settings = AppSettings::instance();
    settings.remove(kEnabled);
    QByteArray unused;
    if (remembered() && !accessStore(Action::Delete, credentialId(), unused)) { return false; }
    settings.remove(kCredentialId);
    return true;
}

void restore(WavelogSync& sync)
{
    if (!remembered()) { return; }
    const AppSettings& settings = AppSettings::instance();
    const QString server = settings.value("Wavelog/Server").toString();
    QByteArray data;
    if (!accessStore(Action::Read, credentialId(), data)) { return; }
    const QJsonObject stored = QJsonDocument::fromJson(data).object();
    if (stored.value("server").toString() != server || stored.value("key").toString().isEmpty()) {
        return;
    }
    sync.configure(server, settings.value("Wavelog/RadioName", "NereusSDR").toString(),
                   stored.value("key").toString(), settings.value(kEnabled).toString() == "True");
}

} // namespace NereusSDR::WavelogCredentials
