#pragma once
// no-port-check: NereusSDR-original.
// =================================================================
// src/core/session/RxPluginsFacade.h  (NereusSDR)
// =================================================================
//
// The mirrored `rxPlugins` object (rxPluginsVersion 1): the Core's receive
// plugins (FX), so a remote window can choose one for a slice, turn it on
// and off and move its controls through the rxPlugins.* verbs.
// Design: docs/architecture/2026-12-19-rx-vst3-plugins-design.md, 4.6.
//
//   catalog   { "available": bool, "scanning": bool,
//               "plugins":  [ { "id", "name", "vendor" } ],
//               "failures": [ "file name" ] }
//             What this Core can load, and the plugin files it could not
//             read (an empty name: the search itself did not finish).
//             available is false on a Core built without plugins. No path is
//             sent.
//   slices    { "slices": [ { "slice", "id", "name", "vendor", "on",
//               "status" (none, off, on, bypassed, notInstalled,
//               unavailable, loading), "delayMs", "controlCount",
//               "controls": [ { "id", "name", "unit", "value", "default",
//               "steps", "text" } ] } ] }
//             Each slice's plugin. At most kMaxPluginControls controls;
//             controlCount is how many the plugin has. value and default
//             run 0 to 1; steps is 0 for a continuous control, 1 for a
//             switch; text is the plugin's own words for value.
//   revision  moves by one each time either document changes.
//
// The two are apart so that moving a control does not send the whole
// plugin list again. Names and texts from a plugin are its own words; the
// window words every status itself.
//
// On the Core it follows RxPluginController and PluginCatalog from
// publish() on. In a remote window it holds what the mirror last sent.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23 - Why a plugin is bypassed, and olderAppConnected. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-21 - New for NereusSDR (receive plugins phase 2) by Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QVariant>
#include <QVector>

#include "core/NereusCoreExport.h"
#include "core/plugins/PluginListSource.h"

namespace NereusSDR {

class RxPluginController;

class NEREUS_CORE_EXPORT RxPluginsFacade final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString catalog READ catalog NOTIFY catalogChanged)
    Q_PROPERTY(QString slices READ slices NOTIFY slicesChanged)
    Q_PROPERTY(quint32 revision READ revision NOTIFY revisionChanged)

public:
    static constexpr int kVersion = 1;
    // How often the Core looks for controls the plugin moved by itself
    // (its own window, automation) while one is loaded.
    static constexpr int kControlRefreshMs = 1000;
    // The longest a window waits for a Core that said it is loading a
    // plugin and then stopped answering (StationClient::onHeartbeatTick).
    // Clear has taken 27 s on Windows.
    static constexpr int kLoadingGraceMs = 90000;

    struct SliceState {
        QString id;
        QString name;
        QString vendor;
        bool on{false};
        QString status;
        QString reason;   // the Core's words for bypassed
        double delayMs{0.0};
        int controlCount{0};
        QVector<PluginControl> controls;
    };

    explicit RxPluginsFacade(QObject* parent = nullptr);

    // ── The Core ─────────────────────────────────────────────────────
    void bind(RxPluginController* controller);
    // A StationServer serves this object: build it and keep it current.
    void publish();
    // Whether an app that does not know of rxPlugins is connected.
    void setOlderAppConnected(bool connected);

    // ── A remote window ──────────────────────────────────────────────
    // A mirror update. Ignored once bound. True when the property is one of
    // this object's.
    bool applyStationValue(const QByteArray& propertyName, const QVariant& value);
    // The session ended, or this Core does not offer plugins.
    void clearStationValues();
    // Whether the window may use plugins may have changed.
    void noteAvailabilityChanged() { emit availabilityChanged(); }
    // The Core's list has arrived.
    bool hasCatalog() const { return !m_catalog.isEmpty(); }
    bool available() const { return m_available; }
    bool scanning() const { return m_scanning; }
    bool olderAppConnected() const { return m_olderAppConnected; }
    QVector<PluginDescriptor> plugins() const { return m_plugins; }
    QVector<PluginListSource::Failure> failures() const { return m_failures; }
    // The slice's plugin as the Core last said, or none.
    SliceState sliceState(int sliceIndex) const { return m_states.value(sliceIndex); }
    // The Core said it is loading a plugin and has not said more since:
    // its main thread is held, so it cannot answer for a while.
    bool coreIsLoading() const;

    QString catalog() const { return m_catalog; }
    QString slices() const { return m_slices; }
    quint32 revision() const { return m_revision; }

signals:
    // One each: the mirror sends every property a signal belongs to, so a
    // shared one would send the plugin list with every control moved.
    void revisionChanged();
    void catalogChanged();
    void slicesChanged();
    void availabilityChanged();

private:
    void rebuildCatalog();
    void rebuildSlices();
    void parseCatalog();
    void parseSlices();

    QPointer<RxPluginController> m_controller;
    bool m_published{false};
    QTimer m_refresh;

    QString m_catalog;
    QString m_slices;
    quint32 m_revision{0};

    bool m_available{false};
    bool m_scanning{false};
    bool m_olderAppConnected{false};
    QVector<PluginDescriptor> m_plugins;
    QVector<PluginListSource::Failure> m_failures;
    QHash<int, SliceState> m_states;
    QElapsedTimer m_loadingSince;
};

} // namespace NereusSDR
