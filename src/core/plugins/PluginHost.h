// =================================================================
// src/core/plugins/PluginHost.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. The receive plugin catalog: what the
// scan helper found, kept in AppSettings so an unchanged module is not
// read again, and the bodies of Longpath's PluginHost declarations
// (AudioPlugin.h).
//
// The scan never runs at startup (design V9): only when the chooser opens,
// Rescan is pressed, or a saved plugin is not in the catalog yet. Each
// module is read by its own helper run, so one that crashes is reported
// and the others are still read (design V10, plan Task 6).
//
// Main thread only.
//
// Modification history (NereusSDR):
//   2026-12-27 - missingFolder.
//                 J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-27 - kListTimeoutMs. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-23 - The helper is found from the Core inside the Mac app, and a
//                 helper that does not start no longer leaves a search
//                 running. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 6). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-21 - A PluginListSource, so a remote window's chooser reads the
//                 Core's list the same way (phase 2); a module may take 60 s
//                 to read (Clear took 25 s on Windows). Brian Sutton
//                 (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/plugins/AudioPlugin.h"
#include "core/plugins/PluginListSource.h"

#include <QCoreApplication>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QVector>

#include <memory>
#include <optional>

namespace NereusSDR {

// The helper beside its parent, or empty:
//   macOS    <appDir>/../Helpers/nereus-plugin-scan, <appDir>/nereus-plugin-scan,
//            and for the Core in NereusSDR.app/Contents/Helpers/NereusStation.app,
//            that Helpers folder
//   Linux    <appDir>/nereus-plugin-scan, <appDir>/../lib/nereus/nereus-plugin-scan
//   Windows  <appDir>/nereus-plugin-scan.exe
QString locatePluginScanHelper(const QString& applicationDir = QCoreApplication::applicationDirPath());

class NEREUS_CORE_EXPORT PluginCatalog : public PluginListSource {
    Q_OBJECT

public:
    // AppSettings keys.
    static constexpr const char* kCacheKey = "PluginScanCache";
    static constexpr const char* kExtraFolderKey = "PluginExtraFolder";
    // A module that takes longer than this to read is given up on.
    static constexpr int kDescribeTimeoutMs = 60000;
    // And so is a search of the folders (a network folder that hangs).
    static constexpr int kListTimeoutMs = 60000;

    explicit PluginCatalog(QObject* parent = nullptr);
    ~PluginCatalog() override;

    // The app's one catalog.
    static PluginCatalog& instance();

    // The extra plugin folder (Setup, design V17); saved in AppSettings.
    QString extraFolder() const;
    QString missingFolder() const override;
    void setExtraFolder(const QString& folder);

    bool isScanning() const override { return m_scanning; }
    // Starts a scan unless one is running. Unchanged modules come from the
    // cache unless force is set.
    void startScan(bool force = false) override;
    // Runs a scan and waits for it (PluginHost::scan(), tests).
    bool scanBlocking(bool force = false, int timeoutMs = 120000);

    // What the last scan (or the cache) holds, sorted by name.
    QVector<PluginDescriptor> plugins() const override;
    QVector<Failure> failures() const override { return m_failures; }
    std::optional<PluginDescriptor> find(const QString& identifier) const;

    // Tests: the helper to run, whether to include the standard folders,
    // and how many modules were read by the helper (not from the cache).
    void setHelperPathForTest(const QString& path) { m_helperPath = path; }
    void setIncludeStandardFolders(bool include) { m_includeStandard = include; }
    int describeRunsForTest() const { return m_describeRuns; }
    void setListTimeoutMsForTest(int ms) { m_listTimeoutMs = ms; }
    // Forgets the list and what the last scan could not read, as in a
    // process that has not scanned: the one catalog outlives a test's Core.
    void forgetForTest();

private:
    struct CacheEntry {
        QString module;
        qint64 stamp{0};
        QVector<PluginDescriptor> plugins;
        QString error;
    };

    void loadCache();
    void saveCache();
    QString helperPath() const;
    void runList();
    void describeNext();
    void finishScan();
    static qint64 moduleStamp(const QString& module);

    QVector<CacheEntry> m_cache;
    bool m_cacheLoaded{false};
    QVector<Failure> m_failures;

    bool m_scanning{false};
    bool m_force{false};
    bool m_listFailed{false};   // keep the old catalog: nothing was looked at
    QStringList m_pending;
    QVector<CacheEntry> m_next;
    std::unique_ptr<QProcess> m_process;
    QByteArray m_output;

    QString m_helperPath;
    bool m_includeStandard{true};
    int m_describeRuns{0};
    int m_listTimeoutMs{kListTimeoutMs};
};

} // namespace NereusSDR
