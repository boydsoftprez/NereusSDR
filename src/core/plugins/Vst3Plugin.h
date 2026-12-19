// =================================================================
// src/core/plugins/Vst3Plugin.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. A VST3 effect behind AudioPlugin,
// hosted with Steinberg's VST 3 SDK (MIT, third_party/vst3sdk); no SDK
// type appears in this header.
//
// Design: docs/architecture/2026-12-19-rx-vst3-plugins-design.md
// Plan:   docs/architecture/2026-12-19-rx-vst3-plugins-plan.md, Task 3.
//
// Threads: load, prepare, parameters, state, reset, the editor and
// pumpMainThread run on the main thread; processStereo / processMono on
// the DSP thread only, after prepare() and until the slot retires the
// plugin. Parameter edits cross from main to DSP in the SDK's
// single-writer ring (ParameterChangeTransfer), the plugin's own output
// changes the other way in a second one.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 3). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/plugins/AudioPlugin.h"

#include <QString>

#include <memory>

namespace NereusSDR {

class Vst3Plugin final : public AudioPlugin {
public:
    // Main thread. Loads the module at modulePath and makes the audio effect
    // class classIdHex (32 hex digits, as in "vst3:<class id>"), or the
    // module's first audio effect when classIdHex is empty. Returns null and
    // sets *error when it cannot; a missing plugin is not an error to log
    // (design V12), the caller decides.
    static std::unique_ptr<Vst3Plugin> load(const QString& modulePath,
                                            const QString& classIdHex,
                                            QString* error = nullptr);

    ~Vst3Plugin() override;

    Vst3Plugin(const Vst3Plugin&) = delete;
    Vst3Plugin& operator=(const Vst3Plugin&) = delete;

    PluginDescriptor descriptor() const override;
    bool prepare(double sampleRate, int maxBlockFrames) override;
    void processMono(float* samples, int frames) noexcept override;
    void processStereo(float* left, float* right, int frames) noexcept override;
    bool prefersMono() const override;
    void reset() noexcept override;

    QVector<PluginParameter> parameters() const override;
    float parameterValue(quint32 id) const override;
    void  setParameterValue(quint32 id, float value) override;
    QString parameterText(quint32 id, float value) const override;

    QByteArray saveState() const override;
    bool restoreState(const QByteArray& state) override;

    bool hasEditor() const override;
    QSize editorSize() const override;
    bool attachEditor(void* nativeParent, std::function<void(QSize)> onResize) override;
    void detachEditor() override;
    void pumpMainThread() override;

    int latencyFrames() const override;

    // The identifier saved in settings for a class id: "vst3:<32 hex>".
    static QString identifierFor(const QString& classIdHex);
    // The class id part of an identifier, or empty when it is not "vst3:".
    static QString classIdFromIdentifier(const QString& identifier);

    struct Impl;

private:
    explicit Vst3Plugin(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> m;
};

} // namespace NereusSDR
