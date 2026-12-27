// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original integration with desktop credential stores.
#include "WavelogCredentials.h"

#include "WavelogSync.h"
#include "WavelogUploads.h"
#include "WavelogV2Client.h"
#include "core/AppSettings.h"
#include "core/logbook/SignInStore.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

#include <utility>

namespace NereusSDR::WavelogCredentials {
namespace {
constexpr auto kService = "wavelog";
constexpr auto kCredentialId = "Wavelog/CredentialId";
constexpr auto kEnabled = "Wavelog/Enabled";
constexpr int kMaxConfig = 8192;

bool applyConfig(WavelogSync& sync, const SignIn& signIn, bool save)
{
    const QString server = signIn.options.value("server").toString().trimmed();
    const QString key = signIn.secret.trimmed();
    const int station = signIn.options.value("station").toInt();
    if (station <= 0 || key.isEmpty() || WavelogSync::endpointOf(server).isEmpty()
        || (signIn.options.contains("enabled") && !signIn.options.value("enabled").isBool())) { return false; }
    if (save && !sync.uploads()->signIns()->write(kService, signIn)) { return false; }
    sync.configure(server, {}, key, false);
    sync.uploads()->enableServiceStation(station, signIn.options.value("enabled").toBool(true));
    return true;
}
} // namespace

bool restoreService(WavelogSync& sync, const QString& directory, const QString& stateDirectory)
{
    if (!QDir::isAbsolutePath(directory)) { return false; }
    std::unique_ptr<SignInStore> store = SignInStore::forCore(stateDirectory, directory);
    if (!store) { return false; }
    sync.configure({}, {}, {}, false);
    const std::optional<SignIn> kept = store->read(kService);
    const bool managed = store->canWrite();
    sync.uploads()->setSignIns(std::move(store), managed);
    if (kept) { applyConfig(sync, *kept, false); }
    return true;
}

bool configureService(WavelogSync& sync, const QString& input)
{
    WavelogUploads* uploads = sync.uploads();
    if (!uploads->serviceManaged() || uploads->mustFinish() || input.size() > kMaxConfig) { return false; }
    const QJsonObject request = QJsonDocument::fromJson(input.toUtf8()).object();
    const QString action = request.value("action").toString();
    if (action == "retry" && uploads->enabled() && !uploads->busy()) {
        uploads->retry();
        return true;
    }
    if (action == "enabled" && request.size() == 2 && request.value("enabled").isBool()) {
        // Whatever else is kept with the sign-in stays.
        SignIn next = uploads->signIns()->read(kService).value_or(SignIn());
        next.secret = sync.key();
        next.options.insert("server", sync.server());
        next.options.insert("station", uploads->station());
        next.options.insert("enabled", request.value("enabled"));
        return applyConfig(sync, next, true);
    }
    if (action != "set" || request.size() != 4) { return false; }
    const QString key = request.value("key").toString().trimmed();
    // This older way asks nobody, so a key that can only add contacts does not
    // take the place of a newer one, and what was turned off stays off.
    const bool has = !sync.key().isEmpty() && uploads->station() > 0;
    if (has && !sync.keyIsRefused() && WavelogV2Client::isVersion2Key(sync.key()) && !WavelogV2Client::isVersion2Key(key)) { return false; }
    const SignIn next{{}, key, {{"server", request.value("server")}, {"station", request.value("station")},
                                {"enabled", !has || uploads->enabled()}}};
    if (!applyConfig(sync, next, true)) { return false; }
    uploads->signInReplaced();
    return true;
}

bool remembered()
{
    return !QUuid(AppSettings::instance().value(kCredentialId).toString()).isNull();
}

void save(WavelogSync& sync, std::function<void(bool)> done)
{
    // Never resume with a previous key if a replacement fails to save.
    AppSettings::instance().remove(kEnabled);
    if (!sync.validServer() || sync.key().isEmpty()) {
        done(false);
        return;
    }
    sync.uploads()->writeSignIn({{}, sync.key(), {{"server", sync.server()}}}, [&sync, done = std::move(done)](bool ok) {
        if (ok) { AppSettings::instance().setValue(kEnabled, sync.wanted() ? "True" : "False"); }
        done(ok);
    });
}

void forget(WavelogSync& sync, std::function<void(bool)> done)
{
    AppSettings::instance().remove(kEnabled);
    sync.uploads()->forgetSignIn(std::move(done));
}

namespace {
void use(WavelogSync& sync, const std::optional<SignIn>& stored)
{
    const AppSettings& settings = AppSettings::instance();
    const QString server = settings.value("Wavelog/Server").toString();
    if (!stored || stored->options.value("server").toString() != server) { return; }
    sync.configure(server, settings.value("Wavelog/RadioName", "NereusSDR").toString(),
                   stored->secret, settings.value(kEnabled).toString() == "True");
}
} // namespace

void restore(WavelogSync& sync)
{
    if (remembered()) { use(sync, SignInStore::forDesktop()->read(kService)); }
}

void restoreSoon(WavelogSync& sync, std::function<void()> done)
{
    if (!remembered()) {
        if (done) { done(); }
        return;
    }
    sync.uploads()->readSignIn([&sync, done = std::move(done)](const std::optional<SignIn>& stored) {
        // A key that was entered meanwhile is the newer one.
        if (sync.key().isEmpty()) { use(sync, stored); }
        if (done) { done(); }
    });
}

} // namespace NereusSDR::WavelogCredentials
