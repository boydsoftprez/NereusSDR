// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original storage for service sign-ins.
#include "SignInStore.h"
#include "ServiceQueue.h"
#include "core/AppSettings.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>

#include <sodium.h>

#include <utility>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <wincred.h>
#elif defined(Q_OS_MACOS)
#include <Security/Security.h>
#elif defined(Q_OS_LINUX)
#include <QProcess>
#endif

namespace NereusSDR {
namespace {

constexpr auto kWavelog = "wavelog";

enum class Action { Read, Write, Delete };

// Only a random reference lives in the settings file. The URL goes inside
// the credential too, so restoring or editing settings cannot redirect a key.
bool accessStore(Action action, const QString& label, const QUuid& id, QByteArray& data)
{
    if (id.isNull()) { return false; }
    const QString account = id.toString(QUuid::WithoutBraces);
#ifdef Q_OS_WIN
    std::wstring target = ("NereusSDR/" + label + "/" + account).toStdWString();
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
    CFStringRef name = QString("NereusSDR " + label).toCFString();
    CFDictionarySetValue(query, kSecAttrService, name);
    CFRelease(name);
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
        args << "store" << "--label=NereusSDR " + label;
    } else {
        args << (action == Action::Read ? "lookup" : "clear");
    }
    // The first version named the attribute, and the random account is enough
    // to tell the entries apart.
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
    Q_UNUSED(label);
    Q_UNUSED(data);
    return false;
#endif
}

class RealSystemKeys final : public SignInStore::SystemKeys {
public:
    bool read(const QString& label, const QUuid& id, QByteArray& data) override
    {
        return accessStore(Action::Read, label, id, data);
    }
    bool write(const QString& label, const QUuid& id, const QByteArray& data) override
    {
        QByteArray bytes = data;
        return accessStore(Action::Write, label, id, bytes);
    }
    bool remove(const QString& label, const QUuid& id) override
    {
        QByteArray unused;
        return accessStore(Action::Delete, label, id, unused);
    }
};

std::shared_ptr<SignInStore::SystemKeys>& systemKeys()
{
    static std::shared_ptr<SignInStore::SystemKeys> keys = std::make_shared<RealSystemKeys>();
    return keys;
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

bool writeConfig(const QString& path, const QByteArray& key, const QJsonObject& config)
{
    const QByteArray plain = QJsonDocument(config).toJson(QJsonDocument::Compact);
    if (key.isEmpty() || plain.size() > kMaxConfig) { return false; }
    QByteArray data(plain.size() + kOverhead, Qt::Uninitialized);
    auto* nonce = reinterpret_cast<unsigned char*>(data.data());
    randombytes_buf(nonce, kNonce);
    if (crypto_secretbox_easy(nonce + kNonce, bytes(plain), plain.size(), nonce, bytes(key)) != 0) {
        return false;
    }
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly)
        && file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        && file.write(data) == data.size() && file.commit();
}

// Every service but Wavelog. The name inside stops one service's entry from
// being taken for another's.
QJsonObject packed(const QString& service, const SignIn& signIn)
{
    return {{"service", service}, {"user", signIn.user}, {"secret", signIn.secret}, {"options", signIn.options}};
}

std::optional<SignIn> unpacked(const QString& service, const QByteArray& data)
{
    const QJsonObject json = QJsonDocument::fromJson(data).object();
    if (json.value("service").toString() != service || json.value("secret").toString().isEmpty()) { return std::nullopt; }
    return SignIn{json.value("user").toString(), json.value("secret").toString(), json.value("options").toObject()};
}

class CoreStore final : public SignInStore {
public:
    CoreStore(const QString& stateFolder, const QString& credentialsFolder)
        : m_state(QDir::isAbsolutePath(stateFolder) ? stateFolder : QString()),
          m_keyPath(QDir(credentialsFolder).filePath("nereusd.wavelog-store")),
          m_firstPath(QDir(credentialsFolder).filePath("nereusd.wavelog"))
    {
    }

    bool canWrite() const override { return !m_state.isEmpty() && !readKey(m_keyPath).isEmpty(); }
    bool wasGivenAnything() const
    {
        return canWrite() || QFile::exists(m_firstPath) || (!m_state.isEmpty() && QFile::exists(pathOf(kWavelog)));
    }

    std::optional<SignIn> read(const QString& service) override
    {
        if (serviceName(service).isEmpty()) { return std::nullopt; }
        QFile kept(pathOf(service));
        QByteArray data;
        if (!m_state.isEmpty() && kept.exists()) {
            // Never fall back to the bootstrap destination after a failed read.
            data = readConfig(kept, readKey(m_keyPath));
        } else if (QFile first(m_firstPath); service == kWavelog && first.open(QIODevice::ReadOnly)) {
            data = first.read(kMaxConfig + 1);
        }
        if (data.size() > kMaxConfig) { return std::nullopt; }
        if (service != kWavelog) { return unpacked(service, data); }
        QJsonObject config = QJsonDocument::fromJson(data).object();
        const QString key = config.take("key").toString().trimmed();
        if (key.isEmpty()) { return std::nullopt; }
        return SignIn{{}, key, config};
    }

    bool write(const QString& service, const SignIn& signIn) override
    {
        if (m_state.isEmpty() || serviceName(service).isEmpty() || signIn.secret.isEmpty()) { return false; }
        if (service != kWavelog) { return save(service, packed(service, signIn)); }
        QJsonObject config = signIn.options;
        config.insert("key", signIn.secret);
        return save(service, config);
    }

    bool forget(const QString& service) override
    {
        if (serviceName(service).isEmpty()) { return false; }
        // The one the service was started with cannot be removed from here. A
        // file without a key keeps it from being used again, in the first
        // version too.
        if (service == kWavelog && QFile::exists(m_firstPath)) {
            return !m_state.isEmpty() && save(service, {{"enabled", false}});
        }
        return m_state.isEmpty() || !QFile::exists(pathOf(service)) || QFile::remove(pathOf(service));
    }

private:
    QString pathOf(const QString& service) const
    {
        return QDir(m_state).filePath((service == kWavelog ? service : "sign-in-" + service) + ".bin");
    }
    bool save(const QString& service, const QJsonObject& config) const
    {
        return writeConfig(pathOf(service), readKey(m_keyPath), config);
    }

    QString m_state;
    QString m_keyPath;
    QString m_firstPath;
};

class DesktopStore final : public SignInStore {
public:
    std::optional<SignIn> read(const QString& service) override
    {
        QByteArray data;
        const QUuid id = idOf(service);
        if (serviceName(service).isEmpty() || id.isNull() || !systemKeys()->read(serviceName(service), id, data)) {
            return std::nullopt;
        }
        if (service != kWavelog) { return unpacked(service, data); }
        const QJsonObject stored = QJsonDocument::fromJson(data).object();
        const QString key = stored.value("key").toString();
        const QString server = stored.value("server").toString();
        if (key.isEmpty()) { return std::nullopt; }
        SignIn out{{}, key, {{"server", server}}};
        const AppSettings& settings = AppSettings::instance();
        if (settings.value("Wavelog/UploadServer").toString() == server) {
            out.options.insert("station", settings.value("Wavelog/StationId").toInt());
            out.options.insert("label", settings.value("Wavelog/StationLabel").toString());
            out.options.insert("enabled", settings.value("Wavelog/Uploads").toString() == "True");
        }
        return out;
    }

    bool write(const QString& service, const SignIn& signIn) override
    {
        if (serviceName(service).isEmpty() || signIn.secret.isEmpty()) { return false; }
        const bool wavelog = service == kWavelog;
        const QString server = signIn.options.value("server").toString();
        const QJsonObject json = wavelog ? QJsonObject{{"server", server}, {"key", signIn.secret}}
                                         : packed(service, signIn);
        QUuid id = idOf(service);
        if (id.isNull()) { id = QUuid::createUuid(); }
        if (!systemKeys()->write(serviceName(service), id, QJsonDocument(json).toJson(QJsonDocument::Compact))) {
            return false;
        }
        AppSettings& settings = AppSettings::instance();
        settings.setValue(settingOf(service), id.toString(QUuid::WithoutBraces));
        if (!wavelog) { return true; }
        settings.setValue("Wavelog/Server", server);
        if (signIn.options.contains("station")) {
            settings.setValue("Wavelog/UploadServer", server);
            settings.setValue("Wavelog/StationId", signIn.options.value("station").toInt());
            settings.setValue("Wavelog/StationLabel", signIn.options.value("label").toString());
            settings.setValue("Wavelog/Uploads", signIn.options.value("enabled").toBool() ? "True" : "False");
        }
        return true;
    }

    bool forget(const QString& service) override
    {
        const QUuid id = idOf(service);
        if (serviceName(service).isEmpty()) { return false; }
        if (!id.isNull() && !systemKeys()->remove(serviceName(service), id)) { return false; }
        AppSettings::instance().remove(settingOf(service));
        return true;
    }

private:
    static QString settingOf(const QString& service)
    {
        if (service == kWavelog) { return QStringLiteral("Wavelog/CredentialId"); }
        return "Logbook/" + service.left(1).toUpper() + service.mid(1) + "SignInId";
    }
    static QUuid idOf(const QString& service)
    {
        return QUuid(AppSettings::instance().value(settingOf(service)).toString());
    }
};

} // namespace

std::unique_ptr<SignInStore> SignInStore::forCore(const QString& stateFolder, const QString& credentialsFolder)
{
    const QString credentials = credentialsFolder.isEmpty() ? qEnvironmentVariable("CREDENTIALS_DIRECTORY")
                                                            : credentialsFolder;
    if (!QDir::isAbsolutePath(credentials)) { return nullptr; }
    auto store = std::make_unique<CoreStore>(stateFolder, credentials);
    if (!store->wasGivenAnything()) { return nullptr; }
    return store;
}

std::unique_ptr<SignInStore> SignInStore::forDesktop() { return std::make_unique<DesktopStore>(); }

void SignInStore::setSystemKeysForTest(std::shared_ptr<SystemKeys> keys)
{
    systemKeys() = keys ? std::move(keys) : std::make_shared<RealSystemKeys>();
}

} // namespace NereusSDR
