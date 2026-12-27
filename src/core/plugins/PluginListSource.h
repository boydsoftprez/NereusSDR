// =================================================================
// src/core/plugins/PluginListSource.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. What the plugin chooser and Setup's
// Plugins tab read: the plugins that can be chosen, the ones that could not
// be read, and a scan. PluginCatalog is the one on the computer running the
// Core; a remote window's shows the Core's list (RxPluginController).
// In every build, with or without the plugin host, so a window without it
// can still control a Core that has it.
//
// Main thread only.
//
// Modification history (NereusSDR):
//   2026-12-27 - missingFolder.
//                 J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-23 - olderAppConnected. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-21 - Created for receive plugins phase 2 (remote control).
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic Claude
//                 Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/plugins/AudioPlugin.h"

#include <QObject>
#include <QString>
#include <QVector>

namespace NereusSDR {

// The most controls the FX panel shows for one plugin, and the most the
// Core sends a remote window.
inline constexpr int kMaxPluginControls = 24;

// One control as it stands now: the plugin's description, its value 0..1
// and the plugin's own words for that value.
struct PluginControl {
    PluginParameter parameter;
    float value{0.0f};
    QString text;
};

class NEREUS_CORE_EXPORT PluginListSource : public QObject {
    Q_OBJECT

public:
    struct Failure {
        QString module;
        QString reason;
    };

    explicit PluginListSource(QObject* parent = nullptr);
    ~PluginListSource() override;

    virtual bool isScanning() const = 0;
    // Unchanged modules come from the cache unless force is set.
    virtual void startScan(bool force = false) = 0;
    // Sorted by name. path is empty on a remote window's list.
    virtual QVector<PluginDescriptor> plugins() const = 0;
    virtual QVector<Failure> failures() const = 0;

    // The extra plugin folder when one is set and is not there.
    virtual QString missingFolder() const { return {}; }

    // The first opening of the chooser in a run scans once.
    bool scannedForChooser() const { return m_scannedForChooser; }
    void setScannedForChooser(bool scanned) { m_scannedForChooser = scanned; }

    // A phone or computer connected to the Core does not know that a
    // starting plugin holds it (rxPlugins 1), and may give the link up.
    bool olderAppConnected() const { return m_olderAppConnected; }
    void setOlderAppConnected(bool connected) { m_olderAppConnected = connected; }

signals:
    void scanStarted();
    // Also when a remote window's list changed.
    void scanFinished();

private:
    bool m_scannedForChooser{false};
    bool m_olderAppConnected{false};
};

} // namespace NereusSDR
