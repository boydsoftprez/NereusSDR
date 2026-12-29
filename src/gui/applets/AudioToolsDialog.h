// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. J.J. Boyd (KG4VCF) with Codex, 2026-12-11.
#pragma once
#include <functional>
class QObject;
class QWidget;
class QMenu;
namespace NereusSDR {
class RadioModel;
class ContainerContentRegistry;
class SliceModel;
class TransmitModel;

// What the Audio Chain window and the transmit panel's stage lights share,
// so both call a stage bypassed, stale or over by the same rule
// (J.J. Boyd (KG4VCF), 2026-12-25, AI-assisted via Anthropic Claude Code).
// The transmit channel's id and its readings, in AudioTools::audioFrame order.
inline constexpr int kAudioChainTx = -1;
enum class AudioChainTxReading { Microphone, Eq, Cfc, Compressor, Leveler, Alc };
inline constexpr int kAudioChainTxReadings = 6;
inline constexpr int kAudioChainPollMs = 100;
inline constexpr int kAudioChainFreshMs = 400;
inline constexpr double kAudioChainOverDb = 0.0;
// WDSP's value for a stage with nothing to read (meter.c xmeter).
inline constexpr double kAudioChainNoReadingDb = -400.0;
bool audioChainTxBypassed(const TransmitModel& tx, AudioChainTxReading reading);
// The object names the lights' click finds the window and its menu item by.
inline constexpr auto kAudioChainDialogName = "AudioChainDialog";
inline constexpr auto kAudioChainActionName = "toolsAudioChain";

// Resolve the window's RX once at open. Recheck the bound slice on each
// operation, including replies that were in flight during a handoff.
struct AudioToolReceivers {
    std::function<SliceModel*()> selected;
    std::function<bool(const SliceModel*)> controls;
    std::function<void(QObject*, std::function<void()>)> watchAccess;

    bool permits(const SliceModel* slice) const;
};
void registerAudioTools(QMenu* menu, RadioModel* radio, QWidget* parent,
                        AudioToolReceivers receivers = {});
void registerWaveNode(ContainerContentRegistry& registry, RadioModel* radio);
}
