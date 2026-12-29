// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original storage for service sign-ins.
#pragma once
#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QThreadPool>
#include <QUuid>

#include <functional>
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

    // The same in two parts, for SignInWorker. The system's store can take long
    // and may ask the operator something, so `away` runs on another thread. The
    // settings are used on this one only, where `here` runs after it.
    template <class R> struct Parts {
        std::function<void()> away;
        std::function<R()> here;
    };
    virtual Parts<std::optional<SignIn>> startRead(const QString& service);
    virtual Parts<bool> startWrite(const QString& service, const SignIn& signIn);
    virtual Parts<bool> startForget(const QString& service);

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
        // False on a computer without one.
        virtual bool available() const { return true; }
        virtual bool read(const QString& label, const QUuid& id, QByteArray& data) = 0;
        virtual bool write(const QString& label, const QUuid& id, const QByteArray& data) = 0;
        virtual bool remove(const QString& label, const QUuid& id) = 0;
    };
    // Used by every desktop store from now on. Null puts the system's back.
    static void setSystemKeysForTest(std::shared_ptr<SystemKeys> keys);
};

// Uses a store without holding up the thread this lives on. One thing is done
// after another, in the order they were asked. `done` runs on this thread, and
// not at all once this is gone, though what was begun is finished first.
class NEREUS_CORE_EXPORT SignInWorker {
public:
    explicit SignInWorker(std::shared_ptr<SignInStore> store);
    ~SignInWorker();
    Q_DISABLE_COPY_MOVE(SignInWorker)

    using Done = std::function<void(bool)>;
    // `wanted` is asked right before. When it says no, nothing is done.
    void write(const QString& service, const SignIn& signIn, std::function<bool()> wanted, Done done);
    void forget(const QString& service, std::function<bool()> wanted, Done done);
    // Nothing when there is none, and also when it cannot be read.
    void read(const QString& service, std::function<void(const std::optional<SignIn>&)> done);
    // Reads the sign-in, and writes what `edit` makes of it. Nothing else is
    // done in between.
    void change(const QString& service, std::function<std::optional<SignIn>(const std::optional<SignIn>&)> edit, Done done);

private:
    void add(std::function<void()> task);
    void next();
    void finish(const Done& done, bool ok);
    template <class R> void run(const SignInStore::Parts<R>& parts, std::function<void(R)> then);
    std::shared_ptr<SignInStore> m_store;
    QObject m_here;
    QList<std::function<void()>> m_tasks;
    bool m_running{false};
    QThreadPool m_thread; // Of one thread. It goes first, and waits.
};

} // namespace NereusSDR
