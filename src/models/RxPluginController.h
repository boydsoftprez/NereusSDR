// =================================================================
// src/models/RxPluginController.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. Keeps each slice's receive plugin
// (FX) slot in step with the slice: loads the chosen plugin with its saved
// state into the slice's RxChannel, follows FX on and off, resets a plugin
// after a NaN bypass, reports an overrun bypass, saves the plugin's state,
// and loads it again when the slice's channel is rebuilt. Owned by
// RadioModel; main thread only.
//
// Design: docs/architecture/2026-12-19-rx-vst3-plugins-design.md (4.3,
// 4.5, 4.8); plan Task 7.
//
// Phase 1: plugins run only where this app runs the Core. In a remote
// window FX says why it cannot be chosen (plan, corrections table).
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 7). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-20 - A load says Loading first and starts kLoadStartDelayMs
//                 later, so the window redraws before a slow plugin holds
//                 it. Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-21 - pluginLoadStarted / pluginLoadFinished, for the window's
//                 loading overlay. Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/plugins/AudioPlugin.h"

#include <QObject>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <map>

namespace NereusSDR {

class RxChannel;
class SliceModel;

class NEREUS_CORE_EXPORT RxPluginController : public QObject {
    Q_OBJECT

public:
    // The receive audio rate the slot runs at: WDSP's RX output, always
    // 48 kHz (RxChannel.cpp, kWdspRxOutputRate before audioFrameReady).
    static constexpr double kSampleRate = 48000.0;
    // How often the main thread looks after the slots while a plugin is
    // loaded, and how many looks between saves of the plugin's state.
    static constexpr int kTickMs = 50;
    static constexpr int kStateSaveTicks = 100;   // 5 s
    // How long after a slice says Loading its plugin's load starts: time
    // for the window to redraw first, since the load runs on this thread
    // (VST 3 wants a plugin's initialize and setActive there) and a slow
    // plugin holds it for seconds (Clear: 10-25 s on Windows).
    static constexpr int kLoadStartDelayMs = 50;

    struct Hooks {
        std::function<RxChannel*(int sliceIndex)> channelFor;
        std::function<bool()> isRemote;
        std::function<void(SliceModel*)> scheduleSave;
    };

    explicit RxPluginController(Hooks hooks, QObject* parent = nullptr);
    ~RxPluginController() override;

    // ── RadioModel ───────────────────────────────────────────────────
    void attachSlice(SliceModel* slice);
    // (Re)loads the slice's plugin into its current channel; call after
    // the channel is built and its settings pushed.
    void applyToChannel(SliceModel* slice);

    // ── The GUI ──────────────────────────────────────────────────────
    // Why plugins cannot be chosen here, in plain words, or empty.
    QString cannotRunReason() const;
    // Chooses a plugin for the slice (its id; any saved state is dropped)
    // and turns FX on.
    void choose(SliceModel* slice, const PluginDescriptor& plugin);
    // Removes the slice's plugin.
    void clear(SliceModel* slice);
    // The slice's loaded plugin, or null. For parameters and its window;
    // do not keep the pointer past pluginChanged.
    AudioPlugin* plugin(const SliceModel* slice) const;
    void setParameter(SliceModel* slice, quint32 id, float value);
    // The plugin's delay in milliseconds, 0 without one.
    double latencyMs(const SliceModel* slice) const;
    // Saves the plugin's state into the slice now (the window closed).
    void captureState(SliceModel* slice);

    // Tests: one look after the slots, as the timer does.
    void tickForTest() { tick(); }

signals:
    // The slice's plugin is about to be removed or replaced, and is still
    // alive: detach its window now.
    void pluginAboutToChange(NereusSDR::SliceModel* slice);
    // A slice's plugin was loaded, replaced or removed: any window or
    // control holding the old one must let go. When its channel was
    // rebuilt, the old plugin is already gone (it detached its own view).
    void pluginChanged(NereusSDR::SliceModel* slice);
    // A plugin's load is about to hold this thread, and has let go of it
    // (loaded or not). Emitted directly around the load, so a receiver can
    // draw a notice first; name is the plugin's, or empty when unknown.
    void pluginLoadStarted(NereusSDR::SliceModel* slice, const QString& name);
    void pluginLoadFinished(NereusSDR::SliceModel* slice);

private:
    struct Entry {
        QPointer<SliceModel> slice;
        RxChannel* channel{nullptr};
        QString loadedId;
        QByteArray lastSavedState;
        // A load is waiting for kLoadStartDelayMs; a later applyToChannel
        // bumps the generation, and the waiting load then does nothing.
        bool loadPending{false};
        quint64 loadGeneration{0};
    };

    Entry* entryFor(const SliceModel* slice);
    const Entry* entryFor(const SliceModel* slice) const;
    void updateStatus(SliceModel* slice);
    void loadNow(SliceModel* slice, quint64 generation);
    void unload(Entry& entry, RxChannel* rx);
    void tick();
    void startTimerIfNeeded();

    Hooks m_hooks;
    std::map<const SliceModel*, Entry> m_entries;
    QTimer m_timer;
    int m_ticks{0};
};

} // namespace NereusSDR
