// =================================================================
// src/models/RxPluginController.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See RxPluginController.h.
//
// Modification history (NereusSDR):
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
// =================================================================

#include "models/RxPluginController.h"

#include "core/RxChannel.h"
#include "models/SliceModel.h"

#ifdef HAVE_PLUGIN_HOST
#include "core/plugins/PluginHost.h"
#include "core/plugins/PluginLog.h"
#include "core/plugins/RxPluginSlot.h"

#include <QElapsedTimer>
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

} // namespace

RxPluginController::RxPluginController(Hooks hooks, QObject* parent)
    : QObject(parent), m_hooks(std::move(hooks))
{
    m_timer.setInterval(kTickMs);
    connect(&m_timer, &QTimer::timeout, this, &RxPluginController::tick);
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
#ifndef HAVE_PLUGIN_HOST
    return tr("Plugins are not part of this build.");
#else
    if (m_hooks.isRemote && m_hooks.isRemote()) {
        return tr("Plugins can be chosen only on the computer running the Core.");
    }
    return {};
#endif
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
    });
    connect(slice, &SliceModel::rxPluginIdChanged, this, [this, slice]() {
        applyToChannel(slice);
        if (m_hooks.scheduleSave) { m_hooks.scheduleSave(slice); }
    });
    connect(slice, &SliceModel::rxPluginOnChanged, this, [this, slice](bool on) {
#ifdef HAVE_PLUGIN_HOST
        Entry* entry = entryFor(slice);
        if (entry != nullptr && entry->channel != nullptr
            && entry->channel->pluginSlot().plugin() != nullptr) {
            entry->channel->pluginSlot().setOn(on);
        }
#else
        Q_UNUSED(on);
#endif
        updateStatus(slice);
        if (m_hooks.scheduleSave) { m_hooks.scheduleSave(slice); }
    });
    connect(slice, &SliceModel::rxPluginStateChanged, this, [this, slice]() {
        if (m_hooks.scheduleSave) { m_hooks.scheduleSave(slice); }
    });
    updateStatus(slice);
}

void RxPluginController::unload(Entry& entry, RxChannel* rx)
{
    if (!entry.loadedId.isEmpty() && entry.slice) {
        emit pluginAboutToChange(entry.slice.data());
    }
#ifdef HAVE_PLUGIN_HOST
    if (rx != nullptr && rx->pluginSlot().plugin() != nullptr) {
        rx->pluginSlot().retire();
        startTimerIfNeeded();
    }
#else
    Q_UNUSED(rx);
#endif
    const bool had = !entry.loadedId.isEmpty();
    entry.loadedId.clear();
    entry.lastSavedState.clear();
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
    const QString id = slice->rxPluginId();
    if (rx == nullptr || id.isEmpty() || !cannotRunReason().isEmpty()) {
        if (rx == nullptr && !id.isEmpty() && cannotRunReason().isEmpty()) {
            qCInfo(lcPlugins) << "slice" << slice->sliceIndex() << "plugin" << id
                              << "waits for its receiver";
        }
        unload(*entry, rx);
        updateStatus(slice);
        return;
    }
    if (entry->loadedId == id && rx->pluginSlot().plugin() != nullptr) {
        rx->pluginSlot().setOn(slice->rxPluginOn());
        updateStatus(slice);
        return;
    }

    unload(*entry, rx);
    // Loading runs on this (the GUI) thread, as VST 3 requires for a
    // plugin's initialize and setActive, and a slow plugin holds it for
    // seconds. Say Loading now and start a moment later, once the window
    // has redrawn, so FX shows why the window stopped.
    entry->loadPending = true;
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
    entry->loadPending = false;
    RxChannel* rx = m_hooks.channelFor ? m_hooks.channelFor(slice->sliceIndex()) : nullptr;
    const QString id = slice->rxPluginId();
    if (rx == nullptr || rx != entry->channel || id.isEmpty() || !cannotRunReason().isEmpty()) {
        applyToChannel(slice);   // changed while waiting: decide again
        return;
    }
    // The window covers itself with what is happening before this thread
    // is held (PluginLoadingOverlay); finished follows on every way out.
    emit pluginLoadStarted(slice, knownNames(slice).first);
    QElapsedTimer loadTime;
    loadTime.start();
    std::unique_ptr<AudioPlugin> plugin = PluginHost::load(id);
    if (!plugin) {
        emit pluginLoadFinished(slice);
        qCInfo(lcPlugins) << "slice" << slice->sliceIndex() << "plugin" << id
                          << "did not load (not in the catalog, or refused)";
        updateStatus(slice);
        return;   // not installed here: shown, not logged as an error (V12)
    }
    const QByteArray state = slice->rxPluginState();
    if (!state.isEmpty() && !plugin->restoreState(state)) {
        qCInfo(lcPlugins) << "saved state not taken by" << id;
    }
    if (!plugin->prepare(kSampleRate, RxPluginSlot::kMaxBlockFrames)) {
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
    entry->loadedId = id;
    entry->lastSavedState = state;
    emit pluginLoadFinished(slice);
    emit pluginChanged(slice);
    startTimerIfNeeded();
#else
    Q_UNUSED(generation);
#endif
    updateStatus(slice);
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
            slice->setRxPluginStatus(slice->rxPluginOn() ? Status::On : Status::Off, {},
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
    } else if (slot.bypass() == RxPluginSlot::Bypass::Overrun) {
        slice->setRxPluginStatus(Status::Bypassed,
                                 tr("Bypassed: the plugin was too slow, so the other "
                                    "receivers could keep up. Turn FX off and on to try again."),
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
    slice->setRxPluginStatus(slice->rxPluginStatus(), slice->rxPluginStatusText(), chosen.name,
                             chosen.vendor);
    slice->setRxPluginState({});
    if (slice->rxPluginId() == chosen.identifier) {
        applyToChannel(slice);   // the same one again: a fresh load
    }
    slice->setRxPluginId(chosen.identifier);
    slice->setRxPluginOn(true);
}

void RxPluginController::clear(SliceModel* slice)
{
    if (slice == nullptr) {
        return;
    }
    slice->setRxPluginOn(false);
    slice->setRxPluginState({});
    slice->setRxPluginId({});
}

AudioPlugin* RxPluginController::plugin(const SliceModel* slice) const
{
#ifdef HAVE_PLUGIN_HOST
    const Entry* entry = entryFor(slice);
    if (entry == nullptr || entry->channel == nullptr || entry->loadedId.isEmpty()) {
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
    if (AudioPlugin* p = plugin(slice)) {
        p->setParameterValue(id, value);
    }
}

double RxPluginController::latencyMs(const SliceModel* slice) const
{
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
    if (!state.isEmpty() && state != entry->lastSavedState) {
        entry->lastSavedState = state;
        slice->setRxPluginState(state);
    }
}

void RxPluginController::startTimerIfNeeded()
{
    if (!m_timer.isActive()) {
        m_timer.start();
    }
}

void RxPluginController::tick()
{
#ifdef HAVE_PLUGIN_HOST
    ++m_ticks;
    const bool saveNow = (m_ticks % kStateSaveTicks) == 0;
    bool busy = false;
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
        if (slot.bypass() == RxPluginSlot::Bypass::NotANumber) {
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
    if (!busy) {
        m_timer.stop();
    }
#endif
}

} // namespace NereusSDR
