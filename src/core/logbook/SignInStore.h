// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original storage for service sign-ins.
#pragma once
#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QUuid>

#include <memory>
#include <optional>

namespace NereusSDR {

struct SignIn {
    QString user;
    QString secret;
    // Nothing secret. For Wavelog "server", "station" and "enabled", and on a
    // desktop "label", the station's name.
    QJsonObject options;
};

// Where the sign-ins of the logging services are kept, by service id. Nothing
// here logs or reports what it holds.
//
// Wavelog's is kept exactly as the first version kept it, so either version
// finds the key that the other saved.
class NEREUS_CORE_EXPORT SignInStore {
public:
    virtual ~SignInStore() = default;
    // Nothing when there is none, and also when it cannot be read.
    virtual std::optional<SignIn> read(const QString& service) = 0;
    // When false, the one from before is still there.
    virtual bool write(const QString& service, const SignIn& signIn) = 0;
    virtual bool forget(const QString& service) = 0;
    virtual bool canWrite() const { return true; }

    // Encrypted files in the service's state folder. The key to them is a
    // credential of the service itself, in `credentialsFolder` or else in the
    // folder systemd names. Null when the service was given neither a key nor
    // a Wavelog sign-in.
    static std::unique_ptr<SignInStore> forCore(const QString& stateFolder, const QString& credentialsFolder = {});
    // The system's credential store. The settings hold only a random name for
    // each entry.
    static std::unique_ptr<SignInStore> forDesktop();

    // The system's store itself, so that a test never touches the real one.
    class SystemKeys {
    public:
        virtual ~SystemKeys() = default;
        virtual bool read(const QString& label, const QUuid& id, QByteArray& data) = 0;
        virtual bool write(const QString& label, const QUuid& id, const QByteArray& data) = 0;
        virtual bool remove(const QString& label, const QUuid& id) = 0;
    };
    // Used by every desktop store from now on. Null puts the system's back.
    static void setSystemKeysForTest(std::shared_ptr<SystemKeys> keys);
};

} // namespace NereusSDR
