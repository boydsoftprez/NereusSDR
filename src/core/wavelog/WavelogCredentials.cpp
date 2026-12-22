// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original integration with desktop credential stores.
#include "WavelogCredentials.h"

#include "WavelogSync.h"
#include "WavelogUploads.h"
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <sodium.h>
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
// The systemd credential directory is read-only. Keep subsequent edits in
// StateDirectory using libsodium secretbox, with a separate host credential.
// Format: random nonce followed by the authenticated ciphertext.
// https://doc.libsodium.org/secret-key_cryptography/secretbox
constexpr int kNonce = crypto_secretbox_NONCEBYTES;
constexpr int kOverhead = kNonce + crypto_secretbox_MACBYTES;
constexpr int kMaxConfig = 8192;

QByteArray readKey(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || sodium_init() < 0) { return {}; }
    const QByteArray key = file.read(crypto_secretbox_KEYBYTES + 1);
    return key.size() == crypto_secretbox_KEYBYTES ? key : QByteArray();
}

const unsigned char* bytes(const QByteArray& data)
{
    return reinterpret_cast<const unsigned char*>(data.constData());
}

QByteArray readConfig(QFile& file, const QByteArray& key)
{
    if (key.isEmpty() || !file.open(QIODevice::ReadOnly)) { return {}; }
    const QByteArray data = file.read(kMaxConfig + kOverhead + 1);
    if (data.size() <= kOverhead || data.size() > kMaxConfig + kOverhead) { return {}; }
    QByteArray plain(data.size() - kOverhead, Qt::Uninitialized);
    if (crypto_secretbox_open_easy(reinterpret_cast<unsigned char*>(plain.data()),
            bytes(data) + kNonce, data.size() - kNonce, bytes(data), bytes(key)) != 0) {
        return {};
    }
    return plain;
}

bool writeConfig(const WavelogUploads& uploads, const QJsonObject& config)
{
    const QByteArray key = readKey(uploads.serviceKeyFile());
    const QByteArray plain = QJsonDocument(config).toJson(QJsonDocument::Compact);
    if (key.isEmpty() || plain.size() > kMaxConfig) { return false; }
    QByteArray data(plain.size() + kOverhead, Qt::Uninitialized);
    auto* nonce = reinterpret_cast<unsigned char*>(data.data());
    randombytes_buf(nonce, kNonce);
    if (crypto_secretbox_easy(nonce + kNonce, bytes(plain), plain.size(), nonce, bytes(key)) != 0) {
        return false;
    }
    QSaveFile file(uploads.serviceStateFile());
    return file.open(QIODevice::WriteOnly)
        && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        && file.write(data) == data.size() && file.commit();
}

bool applyConfig(WavelogSync& sync, const QJsonObject& config, bool save)
{
    const QString server = config.value("server").toString().trimmed();
    const QString key = config.value("key").toString().trimmed();
    const int station = config.value("station").toInt();
    const QUrl url(server, QUrl::StrictMode);
    if (station <= 0 || key.isEmpty() || url.scheme() != "https" || !url.isValid()
        || url.host().isEmpty() || !url.userInfo().isEmpty() || url.hasQuery() || url.hasFragment()
        || (config.contains("enabled") && !config.value("enabled").isBool())) { return false; }
    if (save && !writeConfig(*sync.uploads(), config)) { return false; }
    sync.configure(server, {}, key, false);
    sync.uploads()->enableServiceStation(station, config.value("enabled").toBool(true));
    return true;
}
} // namespace

bool restoreService(WavelogSync& sync, const QString& directory, const QString& stateDirectory)
{
    if (!QDir::isAbsolutePath(directory)) { return false; }
    const QDir credentials(directory);
    QFile initial(credentials.filePath("nereusd.wavelog"));
    const QString keyPath = credentials.filePath("nereusd.wavelog-store");
    const bool hasState = QDir::isAbsolutePath(stateDirectory);
    QFile state(QDir(stateDirectory).filePath("wavelog.bin"));
    const bool existing = hasState && state.exists();
    const QByteArray key = hasState ? readKey(keyPath) : QByteArray();
    if (!existing && !initial.exists() && key.isEmpty()) { return false; }
    sync.configure({}, {}, {}, false);
    sync.uploads()->setServiceStore({}, {});
    if (!key.isEmpty()) { sync.uploads()->setServiceStore(keyPath, state.fileName()); }
    QByteArray data;
    if (existing) {
        // Never fall back to the bootstrap destination after a failed read.
        data = readConfig(state, key);
    } else if (initial.open(QIODevice::ReadOnly)) {
        data = initial.read(kMaxConfig + 1);
    }
    if (data.size() <= kMaxConfig) {
        applyConfig(sync, QJsonDocument::fromJson(data).object(), false);
    }
    return true;
}

bool configureService(WavelogSync& sync, const QString& input)
{
    WavelogUploads* uploads = sync.uploads();
    if (!uploads->serviceManaged() || uploads->busy() || input.size() > kMaxConfig) { return false; }
    const QJsonObject request = QJsonDocument::fromJson(input.toUtf8()).object();
    const QString action = request.value("action").toString();
    if (action == "retry" && uploads->enabled()) {
        uploads->retry();
        return true;
    }
    if (action == "enabled" && request.size() == 2 && request.value("enabled").isBool()) {
        return applyConfig(sync, {{"server", sync.server()}, {"key", sync.key()},
                                  {"station", uploads->station()}, {"enabled", request.value("enabled")}}, true);
    }
    if (action != "set" || request.size() != 4) { return false; }
    return applyConfig(sync, {{"server", request.value("server")}, {"key", request.value("key")},
                              {"station", request.value("station")}, {"enabled", true}}, true);
}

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
