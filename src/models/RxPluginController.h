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
// In a remote window (phase 2) no plugin is loaded: the slices' plugin
// fields, the controls and the list of plugins are what the Core last sent
// (RxPluginsFacade), and every change goes to the Core as an rxPlugins.*
// command. The GUI makes the same calls on either side.
//
// Modification history (NereusSDR):
//   2026-12-27 - m_stateSaveDue. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-23 - Review fixes: closeSlice and captureAll; a load asked for
//                 during a transmission holds nothing until it ends; bad
//                 output is given up on after a few resets; a saved plugin
//                 missing from the list is looked for once. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-23: shareBudget. Brian Sutton (W4KZO), AI-assisted via
//               Anthropic Claude Code.
//   2026-12-22: holdsTransmit: no key while a plugin starts. A plugin whose
//               last start never finished is skipped (PluginLoadGuard).
//               Brian Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 7). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-20 - A load says Loading first and starts kLoadStartDelayMs
//                 later, so the window redraws before a slow plugin holds
//                 it. Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-21 - pluginLoadStarted / pluginLoadFinished, for the window's
//                 loading overlay. Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-21 - Phase 2: works in a remote window through the Core; the
//                 controls, setOn and the plugin list for either side; a
//                 load waits while the radio transmits, and starts 250 ms
//                 after Loading so remote windows hear of it first. Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-21 - prepareWithState: saved settings after prepare().
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-27 - The hold after a load lasts until the Core has caught up.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/plugins/AudioPlugin.h"
#include "core/plugins/PluginListSource.h"
#include "core/plugins/PluginLoadGuard.h"
#include "models/SliceModel.h"

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>

#include <functional>
#include <map>
#include <memory>

namespace NereusSDR {

class RxChannel;
class RxPluginsFacade;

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
    // plugin holds it for seconds (Clear: 10-25 s on Windows). Long enough
    // too for the station link to tell remote windows (its deltas go every
    // 50 ms, StationServer::kDefaultDeltaFlushMs), which then wait for the
    // Core instead of giving it up.
    static constexpr int kLoadStartDelayMs = 250;
    // How often a load that waits for the end of a transmission looks again.
    static constexpr int kTransmitWaitMs = 250;
    // How long after a load transmit stays held: time for every key press
    // that waited behind it, from any device, to arrive and be refused.
    static constexpr int kTransmitHoldAfterMs = 500;
    // A Core that is still catching up then holds on, and once more this long
    // after it has: a remote press it kept back (RemoteKeying's old presses,
    // looked at every 50 ms) is refused too, not keyed when the hold ends.
    static constexpr int kCatchUpLookMs = 100;
    // How long a started plugin is watched before its start counts as
    // finished: a crash in its first moments of audio is one of its start.
    static constexpr int kSettleMs = 5000;
    // A plugin whose output is not a number is reset this many times, and
    // then stays bypassed until FX is turned off and on. The count starts
    // again after kGoodTicksToForgive looks (10 s) without a bad one.
    static constexpr int kMaxBadOutputResets = 5;
    static constexpr int kGoodTicksToForgive = 200;
    // A plugin's state larger than this is not saved: the settings file is
    // written whole at every save.
    static constexpr qsizetype kMaxSavedStateBytes = 4 * 1024 * 1024;
    // A remote window sends a moving control at most this often.
    static constexpr int kRemoteSendMs = 50;

    struct Hooks {
        std::function<RxChannel*(int sliceIndex)> channelFor;
        std::function<bool()> isRemote;
        std::function<void(SliceModel*)> scheduleSave;
        // The radio is transmitting: no load may start, since it would hold
        // this thread, and with it the end of the transmission.
        std::function<bool()> isTransmitting = {};
        // Remote window: why its Core cannot take plugin commands, or empty.
        std::function<QString()> remoteReason = {};
        // Remote window: sends an rxPlugins.* command; empty when sent,
        // else why not.
        std::function<QString(const QString& verb, const QJsonObject& arguments)>
            sendRemote = {};
        // A press read now may be from before this thread was held
        // (HeldLoopWatch).
        std::function<bool()> pressesMayBeOld = {};
    };

    explicit RxPluginController(Hooks hooks, QObject* parent = nullptr);
    ~RxPluginController() override;

    // ── RadioModel ───────────────────────────────────────────────────
    // Remote window: follow what the Core sends.
    void setRemoteState(RxPluginsFacade* state);
    // Remote window: the Core refused a command this window sent.
    void reportRefusal(const QString& reason);
    void attachSlice(SliceModel* slice);
    // (Re)loads the slice's plugin into its current channel; call after
    // the channel is built and its settings pushed.
    void applyToChannel(SliceModel* slice);
    // The slice is being removed: its window closes and its plugin goes
    // now, while both are alive. Its receiver stays for the next slice.
    void closeSlice(SliceModel* slice);
    // Saves every loaded plugin's state into its slice now (quit,
    // disconnect, handover).
    void captureAll();

    // ── The GUI ──────────────────────────────────────────────────────
    // This window controls a Core on another computer.
    bool isRemote() const { return m_hooks.isRemote && m_hooks.isRemote(); }
    // Why plugins cannot be chosen here, in plain words, or empty.
    QString cannotRunReason() const;
    // The plugins that can be chosen: this computer's, or in a remote
    // window the Core's. Null when neither can be had.
    PluginListSource* pluginList() const;
    // Chooses a plugin for the slice and turns FX on. Another plugin's
    // saved state is dropped; the slice's own plugin chosen again keeps its
    // settings, unless its last start never finished.
    void choose(SliceModel* slice, const PluginDescriptor& plugin);
    // Removes the slice's plugin.
    void clear(SliceModel* slice);
    void setOn(SliceModel* slice, bool on);
    // The slice's plugin's controls as they stand, at most
    // kMaxPluginControls of them, and how many the plugin has.
    QVector<PluginControl> controls(const SliceModel* slice) const;
    int controlCount(const SliceModel* slice) const;
    // The plugin's own words for a control at value (0..1). In a remote
    // window, a percentage until the Core has said it.
    QString controlText(const SliceModel* slice, quint32 id, float value) const;
    // The slice's loaded plugin, or null; always null in a remote window.
    // For its window; do not keep the pointer past pluginChanged.
    AudioPlugin* plugin(const SliceModel* slice) const;
    void setParameter(SliceModel* slice, quint32 id, float value);
    // The plugin's delay in milliseconds, 0 without one.
    double latencyMs(const SliceModel* slice) const;
    // Saves the plugin's state into the slice now (the window closed).
    void captureState(SliceModel* slice);

    // ── The station link ─────────────────────────────────────────────
    // Every slice, by index.
    QList<const SliceModel*> attachedSlices() const;
    // Prepares a freshly loaded plugin for receive audio, then hands it its
    // saved settings (in that order: see the .cpp). False if it would not
    // prepare.
    static bool prepareWithState(AudioPlugin& plugin, const QByteArray& state);
    // A status as the rxPlugins object carries it, and back.
    static QString statusKey(SliceModel::RxPluginStatus status);
    static SliceModel::RxPluginStatus statusFromKey(const QString& key);

    // A plugin is starting, is about to, or has just started: nothing may
    // key the radio. A load holds this thread, so a key pressed during one
    // would reach the radio when it ends, however long ago it was pressed.
    // Not while a load waits for a transmission to end: that would cut it.
    bool holdsTransmit() const;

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
    // holdsTransmit changed.
    void transmitHoldChanged(bool holds);
    // cannotRunReason may have changed (a remote window's Core).
    void availabilityChanged();
    // Remote window: the Core sent the controls' values and words.
    void controlsChanged();
    // Something the rxPlugins object shows changed (the Core).
    void stateChanged();
    // Remote window: a change did not happen, and why.
    void requestRefused(const QString& reason);

private:
    struct Entry {
        QPointer<SliceModel> slice;
        RxChannel* channel{nullptr};
        QString loadedId;
        QByteArray lastSavedState;
        // A load is waiting for kLoadStartDelayMs; a later applyToChannel
        // bumps the generation, and the waiting load then does nothing.
        bool loadPending{false};
        // The pending load waits for the transmission to end first.
        bool waitsForTransmit{false};
        quint64 loadGeneration{0};
        // Resets after bad output, and looks since the last one.
        int badOutputResets{0};
        int goodTicks{0};
        bool stateTooLargeLogged{false};
    };

    Entry* entryFor(const SliceModel* slice);
    const Entry* entryFor(const SliceModel* slice) const;
    void updateStatus(SliceModel* slice);
    static QString digitalVoiceBypassText(DSPMode mode);
    void loadNow(SliceModel* slice, quint64 generation);
    void unload(Entry& entry, RxChannel* rx);
    void tick();
    void startTimerIfNeeded();
    // A chosen plugin is not in the list: look for it, once a run.
    void searchForMissing(const QString& id);
    // The list changed: load what was missing from it.
    void loadFoundPlugins();
    void noteTransmitHold();
    // Sets how much of a block each running plugin may use: every receiver
    // shares one DSP thread, so a plugin running alone gets the larger
    // budget (RxPluginSlot::kSoleBudgetNs).
    void shareBudget();
    // Remote window.
    void sendRemote(const QString& verb, const QJsonObject& arguments);
    void applyRemote(SliceModel* slice);
    void flushRemoteParameters();

    Hooks m_hooks;
    PluginLoadGuard m_loadGuard;
    bool m_loading{false};          // inside a load
    QTimer m_holdAfterLoad;
    bool m_caughtUpAtLastLook{false};
    bool m_transmitHeld{false};     // as last reported
    QPointer<RxPluginsFacade> m_remote;
    std::unique_ptr<PluginListSource> m_remoteList;
    // The latest value of each control moved since the last send.
    std::map<std::pair<int, quint32>, float> m_remoteParameters;
    QTimer m_remoteSend;

    std::map<const SliceModel*, Entry> m_entries;
    // Receivers of removed slices whose plugin is still to be freed.
    std::map<int, RxChannel*> m_closing;
    QSet<QString> m_searchedFor;
    QTimer m_timer;
    int m_ticks{0};
    bool m_stateSaveDue{false};
};

} // namespace NereusSDR
