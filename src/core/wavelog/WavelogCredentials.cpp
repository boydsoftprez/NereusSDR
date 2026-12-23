// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original integration with desktop credential stores.
#include "WavelogCredentials.h"

#include "WavelogSync.h"
#include "WavelogUploads.h"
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
    const SignIn next{{}, request.value("key").toString().trimmed(),
                      {{"server", request.value("server")}, {"station", request.value("station")}, {"enabled", true}}};
    if (!applyConfig(sync, next, true)) { return false; }
    uploads->signInReplaced();
    return true;
}

bool remembered()
{
    return !QUuid(AppSettings::instance().value(kCredentialId).toString()).isNull();
}

bool save(const WavelogSync& sync)
{
    // Never resume with a previous key if a replacement fails to save.
    AppSettings& settings = AppSettings::instance();
    settings.remove(kEnabled);
    if (!sync.validServer() || sync.key().isEmpty()) { return false; }
    if (!SignInStore::forDesktop()->write(kService, {{}, sync.key(), {{"server", sync.server()}}})) { return false; }
    settings.setValue(kEnabled, sync.wanted() ? "True" : "False");
    return true;
}

bool forget()
{
    AppSettings::instance().remove(kEnabled);
    return SignInStore::forDesktop()->forget(kService);
}

void restore(WavelogSync& sync)
{
    if (!remembered()) { return; }
    const AppSettings& settings = AppSettings::instance();
    const QString server = settings.value("Wavelog/Server").toString();
    const std::optional<SignIn> stored = SignInStore::forDesktop()->read(kService);
    if (!stored || stored->options.value("server").toString() != server) { return; }
    sync.configure(server, settings.value("Wavelog/RadioName", "NereusSDR").toString(),
                   stored->secret, settings.value(kEnabled).toString() == "True");
}

} // namespace NereusSDR::WavelogCredentials
