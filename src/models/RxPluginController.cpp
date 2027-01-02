// =================================================================
// src/models/RxPluginController.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See RxPluginController.h.
//
// Modification history (NereusSDR):
//   2026-12-27 - Bypassed during RADE is said before there is a receiver
//                 too. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-27 - The periodic save of a plugin's settings waits while
//                 anything is keyed. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-23 - Review fixes: see RxPluginController.h; also bypassed
//                 during RADE, and a limit on a saved state's size. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-23 - shareBudget: a plugin running alone may use half a block.
//                 An overrun bypass is logged once, not at every look
//                 while FX is off. Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-22: transmit held while a plugin starts; a plugin whose last
//               start never finished is skipped. Brian Sutton (W4KZO),
//               AI-assisted via Anthropic Claude Code.
//   2026-12-22 - Logs an overrun bypass with its figures. Brian Sutton
//                 (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 7). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Logs how long each plugin load takes. Brian Sutton
//                 (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-20 - Says Loading, then loads after the window has had time
//                 to redraw (loadNow). Brian Sutton (W4KZO), AI-assisted
//                 via Anthropic Claude Code.
//   2026-12-20 - Logs when a slice waits for its receiver, shows Loading,
//                 or has a plugin the catalog lacks. Brian Sutton (W4KZO),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-21 - Emits pluginLoadStarted / pluginLoadFinished around the
//                 load. Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-21 - Phase 2: the remote window's side, and what the rxPlugins
//                 object reads. Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-21 - Hands a plugin its saved settings after prepare(), not
//                 before (prepareWithState): LSP GOTT Compressor divided by
//                 zero otherwise. Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================

#include "models/RxPluginController.h"

#include "core/AppSettings.h"
#include "core/RxChannel.h"
#include "core/session/RxPluginsFacade.h"
#include "models/SliceModel.h"

#include <algorithm>
#include <cmath>
#include <vector>

#ifdef HAVE_PLUGIN_HOST
#include "core/plugins/PluginHost.h"
#include "core/plugins/PluginLog.h"
#include "core/plugins/RxPluginSlot.h"

#include <QElapsedTimer>
#include <QScopeGuard>
#endif

namespace NereusSDR {

using Status = SliceModel::RxPluginStatus;

namespace {

// The name and maker the catalog remembers for an id, for a plugin that is
// chosen but not loaded; the slice's own when it has them.
std::pair<QString, QString> knownNames(const SliceModel* slice)
{
    if (!slice->rxPluginName().isEmpty()) {
        return {slice->rxPluginName(), slice->rxPluginVendor()};
    }
#ifdef HAVE_PLUGIN_HOST
    if (auto d = PluginCatalog::instance().find(slice->rxPluginId())) {
        return {d->name, d->vendor};
    }
#endif
    return {};
}

// The Core's list of plugins, in a remote window.
class RemotePluginList final : public PluginListSource {
public:
    RemotePluginList(RxPluginsFacade* state, std::function<void(bool)> scan)
        : m_state(state), m_scan(std::move(scan))
    {
        connect(state, &RxPluginsFacade::catalogChanged, this, [this]() {
            if (!m_state->hasCatalog()) {
                setScannedForChooser(false);   // another Core may be next
            }
            setOlderAppConnected(m_state->olderAppConnected());
            if (m_state->scanning()) {
                emit scanStarted();
            } else {
                emit scanFinished();
            }
        });
    }
    bool isScanning() const override { return m_state && m_state->scanning(); }
    void startScan(bool force) override { m_scan(force); }
    QVector<PluginDescriptor> plugins() const override
    {
        return m_state ? m_state->plugins() : QVector<PluginDescriptor>();
    }
    QVector<Failure> failures() const override
    {
        return m_state ? m_state->failures() : QVector<Failure>();
    }

private:
    QPointer<RxPluginsFacade> m_state;
    std::function<void(bool)> m_scan;
};

const std::pair<Status, const char*> kStatusKeys[] = {
    {Status::None, "none"},           {Status::Off, "off"},
    {Status::On, "on"},               {Status::Bypassed, "bypassed"},
    {Status::NotInstalled, "notInstalled"}, {Status::Unavailable, "unavailable"},
    {Status::Loading, "loading"},     {Status::Skipped, "skipped"},
};

} // namespace

bool RxPluginController::prepareWithState(AudioPlugin& plugin, const QByteArray& state)
{
    // prepare() first: a plugin that is given its settings before it knows
    // the sample rate may divide by zero (LSP GOTT Compressor, in
    // lsp::dspu::Delay::set_delay from update_settings).
#ifdef HAVE_PLUGIN_HOST
    if (!plugin.prepare(kSampleRate, RxPluginSlot::kMaxBlockFrames)) {
        return false;
    }
    if (!state.isEmpty() && !plugin.restoreState(state)) {
        qCInfo(lcPlugins) << "saved state not taken by" << plugin.descriptor().identifier;
    }
    return true;
#else
    Q_UNUSED(plugin);
    Q_UNUSED(state);
    return false;
#endif
}

QString RxPluginController::statusKey(Status status)
{
    for (const auto& [value, key] : kStatusKeys) {
        if (value == status) {
            return QString::fromLatin1(key);
        }
    }
    return QStringLiteral("none");
}

Status RxPluginController::statusFromKey(const QString& key)
{
    for (const auto& [value, name] : kStatusKeys) {
        if (key == QLatin1String(name)) {
            return value;
        }
    }
    // A status a newer Core added: say only that it cannot run.
    return key.isEmpty() ? Status::None : Status::Unavailable;
}

RxPluginController::RxPluginController(Hooks hooks, QObject* parent)
    : QObject(parent), m_hooks(std::move(hooks))
{
    m_holdAfterLoad.setSingleShot(true);
    connect(&m_holdAfterLoad, &QTimer::timeout, this, [this]() {
        const bool caughtUp = !m_hooks.pressesMayBeOld || !m_hooks.pressesMayBeOld();
        if (!caughtUp || !m_caughtUpAtLastLook) {
            m_caughtUpAtLastLook = caughtUp;
            m_holdAfterLoad.start(kCatchUpLookMs);
            return;
        }
        noteTransmitHold();
    });
    m_remoteSend.setInterval(kRemoteSendMs);
    m_remoteSend.setSingleShot(true);
    connect(&m_remoteSend, &QTimer::timeout, this, &RxPluginController::flushRemoteParameters);
    m_timer.setInterval(kTickMs);
    connect(&m_timer, &QTimer::timeout, this, &RxPluginController::tick);
#ifdef HAVE_PLUGIN_HOST
    connect(&PluginCatalog::instance(), &PluginListSource::scanFinished, this,
            &RxPluginController::loadFoundPlugins);
#endif
}

RxPluginController::~RxPluginController() = default;

RxPluginController::Entry* RxPluginController::entryFor(const SliceModel* slice)
{
    auto it = m_entries.find(slice);
    return it == m_entries.end() ? nullptr : &it->second;
}

const RxPluginController::Entry* RxPluginController::entryFor(const SliceModel* slice) const
{
    auto it = m_entries.find(slice);
    return it == m_entries.end() ? nullptr : &it->second;
}

QString RxPluginController::cannotRunReason() const
{
    if (isRemote()) {
        const QString link = m_hooks.remoteReason
            ? m_hooks.remoteReason() : tr("Not connected to a Core.");
        if (!link.isEmpty()) {
            return link;
        }
        if (m_remote.isNull() || !m_remote->hasCatalog()) {
            return tr("Waiting for the Core's list of plugins.");
        }
        return m_remote->available() ? QString()
                                     : tr("Plugins are not part of this Core.");
    }
#ifndef HAVE_PLUGIN_HOST
    return tr("Plugins are not part of this build.");
#else
    return {};
#endif
}

PluginListSource* RxPluginController::pluginList() const
{
    if (isRemote()) {
        return m_remoteList.get();
    }
#ifdef HAVE_PLUGIN_HOST
    return &PluginCatalog::instance();
#else
    return nullptr;
#endif
}

// ── Remote window ──────────────────────────────────────────────────────

void RxPluginController::setRemoteState(RxPluginsFacade* state)
{
    m_remote = state;
    m_remoteList = std::make_unique<RemotePluginList>(state, [this](bool force) {
        sendRemote(QStringLiteral("rxPlugins.scan"), {{QStringLiteral("force"), force}});
    });
    connect(state, &RxPluginsFacade::slicesChanged, this, [this]() {
        for (const auto& [key, entry] : m_entries) {
            if (entry.slice) {
                applyRemote(entry.slice.data());
            }
        }
        emit controlsChanged();
    });
    connect(state, &RxPluginsFacade::availabilityChanged, this,
            &RxPluginController::availabilityChanged);
}

void RxPluginController::reportRefusal(const QString& reason)
{
    // What FX shows never moved ahead of the Core, so there is nothing to
    // put back; a control's own place is, with the Core's values.
    emit requestRefused(reason);
    emit controlsChanged();
}

void RxPluginController::sendRemote(const QString& verb, const QJsonObject& arguments)
{
    const QString reason = m_hooks.sendRemote ? m_hooks.sendRemote(verb, arguments)
                                              : tr("Not connected to a Core.");
    if (!reason.isEmpty()) {
        emit requestRefused(reason);
    }
}

void RxPluginController::applyRemote(SliceModel* slice)
{
    const RxPluginsFacade::SliceState s =
        m_remote ? m_remote->sliceState(slice->sliceIndex()) : RxPluginsFacade::SliceState{};
    const bool another = slice->rxPluginId() != s.id;
    slice->setRxPluginId(s.id);
    slice->setRxPluginOn(s.on);
    const Status status = statusFromKey(s.status);
    QString text;
    switch (status) {
    case Status::Bypassed:
        // The Core says which of its reasons it is; one before that did not.
        text = !s.reason.isEmpty() ? s.reason
            : tr("Bypassed: the plugin was too slow, so the other "
                 "receivers could keep up. Turn FX off and on to try again.");
        break;
    case Status::NotInstalled:
        text = tr("This plugin is not installed on the computer running the Core.");
        break;
    case Status::Unavailable:
        text = tr("This plugin does not run on receive audio.");
        break;
    case Status::Skipped:
        text = tr("Skipped: the Core stopped while this plugin was starting. "
                  "Choose it again to try it once more.");
        break;
    case Status::Loading:
        text = tr("Loading on the Core, which may not answer until the plugin has started.");
        break;
    case Status::None:
    case Status::Off:
    case Status::On:
        break;
    }
    slice->setRxPluginStatus(status, text, s.name, s.vendor);
    if (another) {
        emit pluginChanged(slice);
    }
}

void RxPluginController::flushRemoteParameters()
{
    const auto pending = std::exchange(m_remoteParameters, {});
    for (const auto& [key, value] : pending) {
        sendRemote(QStringLiteral("rxPlugins.setParameter"),
                   {{QStringLiteral("sliceId"), key.first},
                    {QStringLiteral("parameterId"), static_cast<qint64>(key.second)},
                    {QStringLiteral("value"), static_cast<double>(value)}});
    }
}

void RxPluginController::attachSlice(SliceModel* slice)
{
    if (slice == nullptr || m_entries.count(slice) != 0) {
        return;
    }
    Entry e;
    e.slice = slice;
    m_entries.emplace(slice, e);

    connect(slice, &QObject::destroyed, this, [this, slice]() {
        // The channel, and the plugin in its slot, go with the receiver.
        m_entries.erase(slice);
        noteTransmitHold();
        emit stateChanged();
    });
    if (isRemote()) {
        applyRemote(slice);
        return;
    }
    connect(slice, &SliceModel::rxPluginStatusChanged, this, &RxPluginController::stateChanged);
    connect(slice, &SliceModel::rxPluginIdChanged, this, [this, slice]() {
        applyToChannel(slice);
        if (m_hooks.scheduleSave) { m_hooks.scheduleSave(slice); }
    });
    connect(slice, &SliceModel::rxPluginOnChanged, this, [this, slice](bool on) {
#ifdef HAVE_PLUGIN_HOST
        Entry* entry = entryFor(slice);
        if (entry != nullptr && entry->channel != nullptr
            && entry->channel->pluginSlot().plugin() != nullptr) {
            entry->badOutputResets = 0;
            entry->channel->pluginSlot().setOn(on);
        }
        shareBudget();
#else
        Q_UNUSED(on);
#endif
        updateStatus(slice);
        emit stateChanged();
        if (m_hooks.scheduleSave) { m_hooks.scheduleSave(slice); }
    });
    connect(slice, &SliceModel::rxPluginStateChanged, this, [this, slice]() {
        if (m_hooks.scheduleSave) { m_hooks.scheduleSave(slice); }
    });
    // RADE switches the plugin off and back on (RxChannel::processIq).
    connect(slice, &SliceModel::dspModeChanged, this, [this, slice]() { updateStatus(slice); });
    updateStatus(slice);
    emit stateChanged();
}

void RxPluginController::closeSlice(SliceModel* slice)
{
    Entry* entry = entryFor(slice);
    if (entry == nullptr || isRemote()) {
        return;
    }
    ++entry->loadGeneration;
    entry->loadPending = false;
    entry->waitsForTransmit = false;
#ifdef HAVE_PLUGIN_HOST
    RxChannel* rx = m_hooks.channelFor ? m_hooks.channelFor(slice->sliceIndex()) : nullptr;
    if (rx != nullptr && rx == entry->channel) {
        unload(*entry, rx);
        if (rx->pluginSlot().hasRetiring()) {
            m_closing[slice->sliceIndex()] = rx;   // tick() frees it
        }
    }
#endif
    noteTransmitHold();
}

void RxPluginController::unload(Entry& entry, RxChannel* rx)
{
    if (!entry.loadedId.isEmpty() && entry.slice) {
        emit pluginAboutToChange(entry.slice.data());
    }
#ifdef HAVE_PLUGIN_HOST
    if (rx != nullptr && rx->pluginSlot().plugin() != nullptr) {
        rx->pluginSlot().retire();
        shareBudget();
        startTimerIfNeeded();
    }
#else
    Q_UNUSED(rx);
#endif
    const bool had = !entry.loadedId.isEmpty();
    entry.loadedId.clear();
    entry.lastSavedState.clear();
    entry.badOutputResets = 0;
    entry.stateTooLargeLogged = false;
    if (had && entry.slice) {
        emit pluginChanged(entry.slice.data());
    }
}

void RxPluginController::applyToChannel(SliceModel* slice)
{
    Entry* entry = entryFor(slice);
    if (entry == nullptr) {
        attachSlice(slice);
        entry = entryFor(slice);
    }
    if (isRemote()) {
        applyRemote(slice);
        return;
    }
    RxChannel* rx = m_hooks.channelFor ? m_hooks.channelFor(slice->sliceIndex()) : nullptr;
    if (entry->channel != rx) {
        // A new channel: the old one took its plugin with it.
        const bool had = !entry->loadedId.isEmpty();
        entry->channel = rx;
        entry->loadedId.clear();
        if (had) {
            emit pluginChanged(slice);
        }
    }

#ifdef HAVE_PLUGIN_HOST
    // Whatever was waiting to load is overtaken by this call.
    ++entry->loadGeneration;
    entry->loadPending = false;
    entry->waitsForTransmit = false;
    const QString id = slice->rxPluginId();
    if (rx == nullptr || id.isEmpty() || !cannotRunReason().isEmpty()) {
        if (rx == nullptr && !id.isEmpty() && cannotRunReason().isEmpty()) {
            qCInfo(lcPlugins) << "slice" << slice->sliceIndex() << "plugin" << id
                              << "waits for its receiver";
        }
        unload(*entry, rx);
        updateStatus(slice);
        noteTransmitHold();
        return;
    }
    if (m_loadGuard.isSkipped(id)) {
        qCInfo(lcPlugins) << "slice" << slice->sliceIndex() << "plugin" << id
                          << "skipped: its last start never finished";
        unload(*entry, rx);
        updateStatus(slice);
        noteTransmitHold();
        return;
    }
    if (entry->loadedId == id && rx->pluginSlot().plugin() != nullptr) {
        entry->badOutputResets = 0;
        rx->pluginSlot().setOn(slice->rxPluginOn());
        shareBudget();
        updateStatus(slice);
        noteTransmitHold();
        return;
    }

    unload(*entry, rx);
    // Loading runs on this (the GUI) thread, as VST 3 requires for a
    // plugin's initialize and setActive, and a slow plugin holds it for
    // seconds. Say Loading now and start a moment later, once the window
    // has redrawn, so FX shows why the window stopped.
    // During a transmission nothing is held yet: the hold would switch the
    // radio's CW keyer off mid-over. loadNow takes it once that ends.
    entry->loadPending = true;
    entry->waitsForTransmit = m_hooks.isTransmitting && m_hooks.isTransmitting();
    noteTransmitHold();
    const quint64 generation = entry->loadGeneration;
    qCInfo(lcPlugins) << "slice" << slice->sliceIndex() << "shows Loading; plugin" << id
                      << "starts in" << kLoadStartDelayMs << "ms";
    updateStatus(slice);
    const QPointer<SliceModel> guard(slice);
    QTimer::singleShot(kLoadStartDelayMs, this, [this, guard, generation]() {
        if (guard) {
            loadNow(guard.data(), generation);
        }
    });
#endif
    updateStatus(slice);
}

void RxPluginController::loadNow(SliceModel* slice, quint64 generation)
{
#ifdef HAVE_PLUGIN_HOST
    Entry* entry = entryFor(slice);
    if (entry == nullptr || !entry->loadPending || entry->loadGeneration != generation) {
        return;   // overtaken: a later applyToChannel decided again
    }
    if (m_hooks.isTransmitting && m_hooks.isTransmitting()) {
        // The load holds this thread, which also ends the transmission.
        entry->waitsForTransmit = true;
        noteTransmitHold();
        const QPointer<SliceModel> guard(slice);
        QTimer::singleShot(kTransmitWaitMs, this, [this, guard, generation]() {
            if (guard) {
                loadNow(guard.data(), generation);
            }
        });
        return;
    }
    if (entry->waitsForTransmit) {
        // It has ended: hold transmit now, and start once the radio's keyer
        // and the remote windows have had time to hear of it.
        entry->waitsForTransmit = false;
        noteTransmitHold();
        const QPointer<SliceModel> guard(slice);
        QTimer::singleShot(kLoadStartDelayMs, this, [this, guard, generation]() {
            if (guard) {
                loadNow(guard.data(), generation);
            }
        });
        return;
    }
    entry->loadPending = false;
    RxChannel* rx = m_hooks.channelFor ? m_hooks.channelFor(slice->sliceIndex()) : nullptr;
    const QString id = slice->rxPluginId();
    if (rx == nullptr || rx != entry->channel || id.isEmpty() || !cannotRunReason().isEmpty()) {
        applyToChannel(slice);   // changed while waiting: decide again
        noteTransmitHold();
        return;
    }
    // The window covers itself with what is happening before this thread
    // is held (PluginLoadingOverlay); finished follows on every way out.
    // Whatever way this ends, transmit stays held a moment longer.
    m_loading = true;
    const auto ended = qScopeGuard([this]() {
        m_loading = false;
        m_caughtUpAtLastLook = false;
        m_holdAfterLoad.start(kTransmitHoldAfterMs - kCatchUpLookMs);
    });
    emit pluginLoadStarted(slice, knownNames(slice).first);
    m_loadGuard.starting(id);
    QElapsedTimer loadTime;
    loadTime.start();
    std::unique_ptr<AudioPlugin> plugin = PluginHost::load(id);
    if (!plugin) {
        m_loadGuard.settled(id);
        emit pluginLoadFinished(slice);
        qCInfo(lcPlugins) << "slice" << slice->sliceIndex() << "plugin" << id
                          << "did not load (not in the catalog, or refused)";
        updateStatus(slice);
        searchForMissing(id);
        return;   // not installed here: shown, not logged as an error (V12)
    }
    const QByteArray state = slice->rxPluginState();
    if (!prepareWithState(*plugin, state)) {
        m_loadGuard.settled(id);
        emit pluginLoadFinished(slice);
        entry->loadedId.clear();
        slice->setRxPluginStatus(Status::Unavailable,
                                 tr("This plugin does not run on receive audio "
                                    "(48 kHz, stereo or mono)."),
                                 plugin->descriptor().name, plugin->descriptor().vendor);
        return;
    }
    qCInfo(lcPlugins) << "slice" << slice->sliceIndex() << "loaded"
                      << plugin->descriptor().name << "in" << loadTime.elapsed() << "ms";
    rx->pluginSlot().publish(std::move(plugin));
    rx->pluginSlot().setOn(slice->rxPluginOn());
    shareBudget();
    entry->loadedId = id;
    entry->lastSavedState = state;
    QTimer::singleShot(kSettleMs, this, [this, id]() { m_loadGuard.settled(id); });
    emit pluginLoadFinished(slice);
    emit pluginChanged(slice);
    startTimerIfNeeded();
#else
    Q_UNUSED(generation);
#endif
    updateStatus(slice);
}

QString RxPluginController::digitalVoiceBypassText(DSPMode mode)
{
    return tr("Bypassed during %1 to protect the modem signal. Your settings are saved.")
        .arg(isRadeDspMode(mode) ? QStringLiteral("RADE") : digitalVoiceDisplayName(mode));
}

void RxPluginController::updateStatus(SliceModel* slice)
{
    if (slice == nullptr) {
        return;
    }
    const QString id = slice->rxPluginId();
    if (id.isEmpty()) {
        slice->setRxPluginStatus(Status::None, {}, {}, {});
        return;
    }
    const auto [knownName, knownVendor] = knownNames(slice);
    const QString reason = cannotRunReason();
    if (!reason.isEmpty()) {
        slice->setRxPluginStatus(Status::Unavailable, reason, knownName, knownVendor);
        return;
    }
#ifdef HAVE_PLUGIN_HOST
    const Entry* entry = entryFor(slice);
    AudioPlugin* loaded = plugin(slice);
    if (loaded == nullptr) {
        if (entry != nullptr && entry->loadPending) {
            slice->setRxPluginStatus(Status::Loading,
                                     tr("Loading. The window may not respond until the "
                                        "plugin has started."),
                                     knownName, knownVendor);
            return;
        }
        if (entry != nullptr && entry->channel == nullptr) {
            // No channel yet (not connected): say only what is chosen.
            if (slice->rxPluginOn() && isDigitalVoiceDspMode(slice->dspMode())) {
                slice->setRxPluginStatus(Status::Bypassed, digitalVoiceBypassText(slice->dspMode()),
                                         knownName, knownVendor);
                return;
            }
            slice->setRxPluginStatus(slice->rxPluginOn() ? Status::On : Status::Off, {},
                                     knownName, knownVendor);
            return;
        }
        if (m_loadGuard.isSkipped(id)) {
            slice->setRxPluginStatus(Status::Skipped,
                                     tr("Skipped: NereusSDR stopped while this plugin was "
                                        "starting. Choose it again to try it once more."),
                                     knownName, knownVendor);
            return;
        }
        if (slice->rxPluginStatus() == Status::Unavailable) {
            return;   // prepare() refused; the reason stays
        }
        slice->setRxPluginStatus(Status::NotInstalled,
                                 tr("This plugin is not installed on this computer."),
                                 knownName, knownVendor);
        return;
    }
    const PluginDescriptor d = loaded->descriptor();
    const RxPluginSlot& slot = entry->channel->pluginSlot();
    if (!slice->rxPluginOn()) {
        slice->setRxPluginStatus(Status::Off, {}, d.name, d.vendor);
    } else if (isDigitalVoiceDspMode(slice->dspMode())) {
        slice->setRxPluginStatus(Status::Bypassed, digitalVoiceBypassText(slice->dspMode()),
                                 d.name, d.vendor);
    } else if (slot.bypass() == RxPluginSlot::Bypass::Overrun) {
        slice->setRxPluginStatus(Status::Bypassed,
                                 tr("Bypassed: the plugin was too slow, so the other "
                                    "receivers could keep up. Turn FX off and on to try again."),
                                 d.name, d.vendor);
    } else if (slot.bypass() == RxPluginSlot::Bypass::NotANumber
               && entry->badOutputResets >= kMaxBadOutputResets) {
        slice->setRxPluginStatus(Status::Bypassed,
                                 tr("Bypassed: the plugin kept sending unusable audio. "
                                    "Turn FX off and on to try again."),
                                 d.name, d.vendor);
    } else {
        slice->setRxPluginStatus(Status::On, {}, d.name, d.vendor);
    }
#endif
}

void RxPluginController::choose(SliceModel* slice, const PluginDescriptor& chosen)
{
    if (slice == nullptr || !cannotRunReason().isEmpty()) {
        return;
    }
    if (isRemote()) {
        sendRemote(QStringLiteral("rxPlugins.choose"),
                   {{QStringLiteral("sliceId"), slice->sliceIndex()},
                    {QStringLiteral("identifier"), chosen.identifier}});
        return;
    }
    const bool skipped = m_loadGuard.isSkipped(chosen.identifier);
    m_loadGuard.allow(chosen.identifier);
    slice->setRxPluginStatus(slice->rxPluginStatus(), slice->rxPluginStatusText(), chosen.name,
                             chosen.vendor);
    if (slice->rxPluginId() == chosen.identifier) {
        // The same one again keeps its settings, unless they may be what
        // stopped its last start.
        if (skipped) {
            slice->setRxPluginState({});
        }
        applyToChannel(slice);
    } else {
        AppSettings::instance().remove(
            SliceModel::rxPluginStateKey(slice->sliceIndex(), slice->rxPluginId()));
        slice->setRxPluginState({});
    }
    slice->setRxPluginId(chosen.identifier);
    slice->setRxPluginOn(true);
}

void RxPluginController::clear(SliceModel* slice)
{
    if (slice == nullptr) {
        return;
    }
    if (isRemote()) {
        sendRemote(QStringLiteral("rxPlugins.clear"),
                   {{QStringLiteral("sliceId"), slice->sliceIndex()}});
        return;
    }
    slice->setRxPluginOn(false);
    AppSettings::instance().remove(
        SliceModel::rxPluginStateKey(slice->sliceIndex(), slice->rxPluginId()));
    slice->setRxPluginState({});
    slice->setRxPluginId({});
}

void RxPluginController::setOn(SliceModel* slice, bool on)
{
    if (slice == nullptr) {
        return;
    }
    if (isRemote()) {
        sendRemote(QStringLiteral("rxPlugins.setOn"),
                   {{QStringLiteral("sliceId"), slice->sliceIndex()},
                    {QStringLiteral("on"), on}});
        return;
    }
    slice->setRxPluginOn(on);
}

QVector<PluginControl> RxPluginController::controls(const SliceModel* slice) const
{
    if (slice == nullptr) {
        return {};
    }
    if (isRemote()) {
        return m_remote ? m_remote->sliceState(slice->sliceIndex()).controls
                        : QVector<PluginControl>();
    }
    QVector<PluginControl> out;
    if (const AudioPlugin* p = plugin(slice)) {
        for (const PluginParameter& parameter : p->parameters()) {
            if (out.size() >= kMaxPluginControls) {
                break;
            }
            const float value = p->parameterValue(parameter.id);
            out.push_back({parameter, value, p->parameterText(parameter.id, value)});
        }
    }
    return out;
}

int RxPluginController::controlCount(const SliceModel* slice) const
{
    if (slice == nullptr) {
        return 0;
    }
    if (isRemote()) {
        return m_remote ? m_remote->sliceState(slice->sliceIndex()).controlCount : 0;
    }
    const AudioPlugin* p = plugin(slice);
    return p == nullptr ? 0 : static_cast<int>(p->parameters().size());
}

QString RxPluginController::controlText(const SliceModel* slice, quint32 id, float value) const
{
    if (!isRemote()) {
        if (const AudioPlugin* p = plugin(slice)) {
            return p->parameterText(id, value);
        }
        return QString::number(static_cast<double>(value), 'f', 2);
    }
    // The Core's words, when they are for this value (the slider's places
    // are 1/1000 apart).
    for (const PluginControl& c : controls(slice)) {
        if (c.parameter.id == id && std::fabs(c.value - value) < 0.0006f) {
            return c.text;
        }
    }
    return tr("%1%").arg(std::lround(static_cast<double>(value) * 100.0));
}

QList<const SliceModel*> RxPluginController::attachedSlices() const
{
    QList<const SliceModel*> out;
    for (const auto& [key, entry] : m_entries) {
        if (entry.slice) {
            out.push_back(entry.slice.data());
        }
    }
    std::sort(out.begin(), out.end(), [](const SliceModel* a, const SliceModel* b) {
        return a->sliceIndex() < b->sliceIndex();
    });
    return out;
}

AudioPlugin* RxPluginController::plugin(const SliceModel* slice) const
{
#ifdef HAVE_PLUGIN_HOST
    const Entry* entry = entryFor(slice);
    if (entry == nullptr || entry->channel == nullptr || entry->loadedId.isEmpty()) {
        return nullptr;
    }
    // A channel closed or rebuilt since the last look took its plugin along.
    if (!m_hooks.channelFor || m_hooks.channelFor(slice->sliceIndex()) != entry->channel) {
        return nullptr;
    }
    return entry->channel->pluginSlot().plugin();
#else
    Q_UNUSED(slice);
    return nullptr;
#endif
}

void RxPluginController::setParameter(SliceModel* slice, quint32 id, float value)
{
    if (slice == nullptr) {
        return;
    }
    if (isRemote()) {
        m_remoteParameters[{slice->sliceIndex(), id}] = value;
        if (!m_remoteSend.isActive()) {
            m_remoteSend.start();
        }
        return;
    }
    if (AudioPlugin* p = plugin(slice)) {
        p->setParameterValue(id, value);
        emit stateChanged();
    }
}

double RxPluginController::latencyMs(const SliceModel* slice) const
{
    if (isRemote()) {
        return m_remote && slice != nullptr
            ? m_remote->sliceState(slice->sliceIndex()).delayMs : 0.0;
    }
    const AudioPlugin* p = plugin(slice);
    return p == nullptr ? 0.0 : 1000.0 * p->latencyFrames() / kSampleRate;
}

void RxPluginController::captureState(SliceModel* slice)
{
    Entry* entry = entryFor(slice);
    AudioPlugin* p = plugin(slice);
    if (entry == nullptr || p == nullptr) {
        return;
    }
    const QByteArray state = p->saveState();
    if (state.size() > kMaxSavedStateBytes) {
        if (!entry->stateTooLargeLogged) {
            entry->stateTooLargeLogged = true;
#ifdef HAVE_PLUGIN_HOST
            qCWarning(lcPlugins) << "slice" << slice->sliceIndex() << "plugin settings not saved:"
                                 << state.size() << "bytes, limit" << kMaxSavedStateBytes;
#endif
        }
        return;
    }
    if (!state.isEmpty() && state != entry->lastSavedState) {
        entry->lastSavedState = state;
        slice->setRxPluginState(state);
    }
}

void RxPluginController::captureAll()
{
    if (isRemote()) {
        return;
    }
    QList<QPointer<SliceModel>> slices;
    for (const auto& [key, entry] : m_entries) {
        slices.push_back(entry.slice);
    }
    for (const QPointer<SliceModel>& slice : slices) {
        if (slice) {
            captureState(slice.data());
        }
    }
}

void RxPluginController::searchForMissing(const QString& id)
{
#ifdef HAVE_PLUGIN_HOST
    PluginCatalog& catalog = PluginCatalog::instance();
    if (m_searchedFor.contains(id) || catalog.find(id)) {
        return;
    }
    m_searchedFor.insert(id);
    qCInfo(lcPlugins) << "looking for plugin" << id << ": it is chosen but not in the list";
    catalog.startScan();   // nothing when one is running; scanFinished follows
#else
    Q_UNUSED(id);
#endif
}

void RxPluginController::loadFoundPlugins()
{
#ifdef HAVE_PLUGIN_HOST
    if (isRemote()) {
        return;
    }
    QList<QPointer<SliceModel>> found;
    for (const auto& [key, entry] : m_entries) {
        if (entry.slice && entry.slice->rxPluginStatus() == Status::NotInstalled
            && PluginCatalog::instance().find(entry.slice->rxPluginId())) {
            found.push_back(entry.slice);
        }
    }
    for (const QPointer<SliceModel>& slice : found) {
        if (slice) {
            applyToChannel(slice.data());
        }
    }
#endif
}

bool RxPluginController::holdsTransmit() const
{
    if (m_loading || m_holdAfterLoad.isActive()) {
        return true;
    }
    return std::any_of(m_entries.cbegin(), m_entries.cend(),
                       [](const auto& item) {
        return item.second.loadPending && !item.second.waitsForTransmit;
    });
}

void RxPluginController::noteTransmitHold()
{
    const bool holds = holdsTransmit();
    if (holds != m_transmitHeld) {
        m_transmitHeld = holds;
        emit transmitHoldChanged(holds);
    }
}

void RxPluginController::startTimerIfNeeded()
{
    if (!m_timer.isActive()) {
        m_timer.start();
    }
}

void RxPluginController::shareBudget()
{
#ifdef HAVE_PLUGIN_HOST
    std::vector<RxPluginSlot*> running;
    for (const auto& [key, entry] : m_entries) {
        const SliceModel* slice = entry.slice.data();
        RxChannel* rx = slice != nullptr && m_hooks.channelFor
            ? m_hooks.channelFor(slice->sliceIndex()) : nullptr;
        if (rx == nullptr) {
            continue;
        }
        RxPluginSlot& slot = rx->pluginSlot();
        const bool badOutput = slot.bypass() == RxPluginSlot::Bypass::NotANumber
            && entry.badOutputResets >= kMaxBadOutputResets;
        if (slot.plugin() != nullptr && slot.isOn() && !badOutput && !rx->modemNoiseBypass()
            && slot.bypass() != RxPluginSlot::Bypass::Overrun) {
            running.push_back(&slot);
        }
    }
    const qint64 budgetNs =
        running.size() == 1 ? RxPluginSlot::kSoleBudgetNs : RxPluginSlot::kBudgetNs;
    for (RxPluginSlot* slot : running) {
        slot->setBudgetNs(budgetNs);
    }
#endif
}

void RxPluginController::tick()
{
#ifdef HAVE_PLUGIN_HOST
    ++m_ticks;
    if ((m_ticks % kStateSaveTicks) == 0) {
        m_stateSaveDue = true;
    }
    // Reading a plugin's settings holds this thread, which also ends a
    // transmission: while anything is keyed it waits for the first look after.
    const bool saveNow =
        m_stateSaveDue && !(m_hooks.isTransmitting && m_hooks.isTransmitting());
    if (saveNow) {
        m_stateSaveDue = false;
    }
    bool busy = false;
    for (auto it = m_closing.begin(); it != m_closing.end();) {
        // A channel that is gone took what was left with it.
        RxChannel* rx = m_hooks.channelFor ? m_hooks.channelFor(it->first) : nullptr;
        if (rx != nullptr && rx == it->second) {
            rx->pluginSlot().collectRetired();
            if (rx->pluginSlot().hasRetiring()) {
                busy = true;
                ++it;
                continue;
            }
        }
        it = m_closing.erase(it);
    }
    for (auto& [key, entry] : m_entries) {
        SliceModel* slice = entry.slice.data();
        if (slice == nullptr) {
            continue;
        }
        RxChannel* rx = m_hooks.channelFor ? m_hooks.channelFor(slice->sliceIndex()) : nullptr;
        if (rx != entry.channel) {
            // Rebuilt since the last look (a rate change): load it again.
            applyToChannel(slice);
            busy = busy || !entry.loadedId.isEmpty();
            continue;
        }
        if (rx == nullptr) {
            continue;
        }
        RxPluginSlot& slot = rx->pluginSlot();
        slot.collectRetired();
        busy = busy || slot.hasRetiring();
        AudioPlugin* p = slot.plugin();
        if (p == nullptr) {
            continue;
        }
        busy = true;
        p->pumpMainThread();
        // Once: FX turned off keeps the slot's bypass until it is turned on
        // again, and the status is Off meanwhile.
        if (slot.bypass() == RxPluginSlot::Bypass::Overrun && slice->rxPluginOn()
            && slice->rxPluginStatus() != Status::Bypassed) {
            qCInfo(lcPlugins) << "slice" << slice->sliceIndex() << "plugin bypassed: too slow;"
                              << "last window's mean" << slot.lastSlowMeanNs() / 1000
                              << "us without its longest call," << slot.lastSlowLongestNs() / 1000
                              << "us longest; budget" << slot.lastSlowBudgetNs() / 1000 << "us";
        }
        if (slot.bypass() != RxPluginSlot::Bypass::NotANumber) {
            if (entry.badOutputResets > 0 && ++entry.goodTicks >= kGoodTicksToForgive) {
                entry.badOutputResets = 0;
            }
        } else if (entry.badOutputResets >= kMaxBadOutputResets) {
            if (slice->rxPluginOn() && slice->rxPluginStatus() != Status::Bypassed) {
                qCInfo(lcPlugins) << "slice" << slice->sliceIndex()
                                  << "plugin bypassed: its output is still not a number after"
                                  << kMaxBadOutputResets << "resets";
            }
        } else {
            ++entry.badOutputResets;
            entry.goodTicks = 0;
            qCInfo(lcPlugins) << "slice" << slice->sliceIndex()
                              << "plugin output was not a number; reset ("
                              << slot.nanBlocks() << "blocks so far)";
            slot.resetAfterNaN();
        }
        updateStatus(slice);
        if (saveNow) {
            captureState(slice);
        }
    }
    shareBudget();   // a plugin bypassed since the last look runs no more
    if (!busy) {
        m_timer.stop();
    }
#endif
}

} // namespace NereusSDR
