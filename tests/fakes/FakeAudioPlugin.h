// =================================================================
// tests/fakes/FakeAudioPlugin.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test double. A scriptable AudioPlugin
// for the receive plugin slot and its owners (receive plugins plan,
// Tasks 4, 5 and 7): pass-through, a gain, NaN output on demand, and a
// fake clock it advances by a set cost per call, so overruns are tested
// without wall-clock time.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 4). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/plugins/AudioPlugin.h"

#include <atomic>
#include <limits>
#include <memory>

namespace NereusSDR {

struct FakePluginStats {
    std::atomic<int> processCalls{0};
    std::atomic<int> resets{0};
    std::atomic<int> destroyed{0};
    std::atomic<qint64>* clockNs{nullptr};   // advanced by costNs per call
};

class FakeAudioPlugin final : public AudioPlugin {
public:
    explicit FakeAudioPlugin(std::shared_ptr<FakePluginStats> stats = {})
        : m_stats(stats ? std::move(stats) : std::make_shared<FakePluginStats>())
    {
    }
    ~FakeAudioPlugin() override { m_stats->destroyed.fetch_add(1); }

    std::atomic<float> gain{1.0f};
    std::atomic<bool> emitNaN{false};
    // When set, every output sample is this value: unmistakable downstream.
    std::atomic<bool> constantOut{false};
    std::atomic<float> constantValue{0.25f};
    std::atomic<qint64> costNs{0};
    bool mono{false};
    QByteArray state;
    // Some plugins (LSP's GOTT Compressor) divide by zero when given saved
    // settings before prepare(); this records whether that happened.
    bool prepared{false};
    bool restoredBeforePrepare{false};

    PluginDescriptor descriptor() const override
    {
        return {QStringLiteral("vst3:FAKE"), QStringLiteral("Fake"),
                QStringLiteral("NereusSDR tests"), QStringLiteral("VST3"), {}};
    }
    bool prepare(double, int) override
    {
        prepared = true;
        return true;
    }
    void processMono(float* samples, int frames) noexcept override
    {
        run(samples, frames);
    }
    void processStereo(float* left, float* right, int frames) noexcept override
    {
        if (mono) {
            AudioPlugin::processStereo(left, right, frames);
            return;
        }
        m_stats->processCalls.fetch_add(1);
        apply(left, frames);
        apply(right, frames);
        advanceClock();
    }
    bool prefersMono() const override { return mono; }
    void reset() noexcept override { m_stats->resets.fetch_add(1); }
    QVector<PluginParameter> parameters() const override
    {
        PluginParameter p;
        p.id = 1;
        p.name = QStringLiteral("Gain");
        p.defaultValue = 1.0f;
        return {p};
    }
    float parameterValue(quint32) const override { return gain.load(); }
    void setParameterValue(quint32, float value) override { gain.store(value); }
    QByteArray saveState() const override { return state; }
    bool restoreState(const QByteArray& s) override
    {
        if (!prepared) {
            restoredBeforePrepare = true;
        }
        state = s;
        return true;
    }

    FakePluginStats& stats() { return *m_stats; }

private:
    void run(float* samples, int frames)
    {
        m_stats->processCalls.fetch_add(1);
        apply(samples, frames);
        advanceClock();
    }
    void apply(float* samples, int frames)
    {
        const float g = gain.load();
        for (int i = 0; i < frames; ++i) {
            if (emitNaN.load()) {
                samples[i] = std::numeric_limits<float>::quiet_NaN();
            } else if (constantOut.load()) {
                samples[i] = constantValue.load();
            } else {
                samples[i] = samples[i] * g;
            }
        }
    }
    void advanceClock()
    {
        if (m_stats->clockNs != nullptr) {
            m_stats->clockNs->fetch_add(costNs.load());
        }
    }

    std::shared_ptr<FakePluginStats> m_stats;
};

} // namespace NereusSDR
