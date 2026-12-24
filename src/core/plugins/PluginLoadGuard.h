// =================================================================
// src/core/plugins/PluginLoadGuard.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. Remembers a receive plugin whose start
// never finished, so that a plugin that crashes the app while it starts does
// not crash it again at every connect.
//
// A small file beside the settings (kMarkerName) names each plugin while it
// is starting and for a short while after. It is written before the plugin's
// code runs and removed once the plugin has settled, or on an ordinary quit.
// A file still there at the next run means the app ended in between: those
// plugins go on the skipped list, in AppSettings (kSkippedKey), and are not
// loaded until the operator chooses one again. A file rather than a setting,
// because it must be on disk before the load and cost next to nothing.
//
// Main thread only.
//
// Modification history (NereusSDR):
//   2026-12-22 - Created, after LSP's GOTT Compressor crashed the Core at
//                 every connect. Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"

#include <QString>
#include <QStringList>

namespace NereusSDR {

class NEREUS_CORE_EXPORT PluginLoadGuard {
public:
    static constexpr const char* kMarkerName = "plugin-starting";
    static constexpr const char* kSkippedKey = "RxPluginsSkipped";

    PluginLoadGuard() = default;
    ~PluginLoadGuard();
    PluginLoadGuard(const PluginLoadGuard&) = delete;
    PluginLoadGuard& operator=(const PluginLoadGuard&) = delete;

    // The plugin's code is about to run.
    void starting(const QString& identifier);
    // It has started and run for a while (or was refused): no longer watched.
    void settled(const QString& identifier);

    // Its last start never finished, and nobody has chosen it again.
    bool isSkipped(const QString& identifier);
    // The operator chose it again: try it once more.
    void allow(const QString& identifier);

    static QString markerPath();

private:
    void takeUnfinished();
    void writeMarker();

    bool m_looked{false};
    QStringList m_starting;
};

} // namespace NereusSDR
