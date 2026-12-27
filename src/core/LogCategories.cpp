#include "LogCategories.h"
#include "AppSettings.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>

namespace NereusSDR {

// --- Category Definitions ---
// lcApp: see the usage comment in LogCategories.h -- deliberately not in
// LogManager::m_categories below (no GUI toggle row).
Q_LOGGING_CATEGORY(lcApp,        "nereus.app")
Q_LOGGING_CATEGORY(lcDiscovery,  "nereus.discovery")
Q_LOGGING_CATEGORY(lcConnection, "nereus.connection")
Q_LOGGING_CATEGORY(lcProtocol,   "nereus.protocol")
Q_LOGGING_CATEGORY(lcReceiver,   "nereus.receiver")
Q_LOGGING_CATEGORY(lcAudio,      "nereus.audio",  QtInfoMsg)
Q_LOGGING_CATEGORY(lcDsp,        "nereus.dsp",    QtInfoMsg)
Q_LOGGING_CATEGORY(lcSpectrum,   "nereus.spectrum", QtInfoMsg)
Q_LOGGING_CATEGORY(lcContainer,  "nereus.container")
// See LogCategories.h. Off unless asked for.
Q_LOGGING_CATEGORY(lcContainerTiming, "nereus.container.timing", QtInfoMsg)
Q_LOGGING_CATEGORY(lcMeter,      "nereus.meter")
Q_LOGGING_CATEGORY(lcMmio,       "nereus.mmio")
Q_LOGGING_CATEGORY(lcCat,        "nereus.cat")
Q_LOGGING_CATEGORY(lcTci,        "nereus.tci")
Q_LOGGING_CATEGORY(lcSpots,      "nereus.spots")
Q_LOGGING_CATEGORY(lcHotKeys,    "nereus.hotkeys")
// Raw knob and controller reports, for an owner to send a capture. Off unless asked for:
// QT_LOGGING_RULES="nereus.hotkeys.device.debug=true".
Q_LOGGING_CATEGORY(lcHotKeyDevice, "nereus.hotkeys.device", QtInfoMsg)
Q_LOGGING_CATEGORY(lcRecordings, "nereus.recordings")
Q_LOGGING_CATEGORY(lcLogbook,    "nereus.logbook")

// --- LogManager ---

LogManager& LogManager::instance()
{
    static LogManager mgr;
    return mgr;
}

LogManager::LogManager()
{
    // Register all categories with metadata
    // Discovery and Connection enabled by default so first-time users see activity
    m_categories = {
        { QStringLiteral("nereus.discovery"),  QStringLiteral("Discovery"),
          QStringLiteral("UDP radio discovery broadcasts and responses"), true },
        { QStringLiteral("nereus.connection"), QStringLiteral("Connection"),
          QStringLiteral("Radio connection lifecycle, state changes, reconnect"), true },
        { QStringLiteral("nereus.protocol"),   QStringLiteral("Protocol"),
          QStringLiteral("P1/P2 packet framing, I/Q data parsing, sequence tracking"), false },
        { QStringLiteral("nereus.receiver"),   QStringLiteral("Receiver"),
          QStringLiteral("Receiver lifecycle, hardware DDC mapping, I/Q routing"), false },
        { QStringLiteral("nereus.audio"),      QStringLiteral("Audio"),
          QStringLiteral("Audio device negotiation, I/Q-to-audio pipeline"), false },
        { QStringLiteral("nereus.dsp"),        QStringLiteral("DSP"),
          QStringLiteral("WDSP channel processing, demodulation, FFT"), false },
        { QStringLiteral("nereus.spectrum"),   QStringLiteral("Spectrum"),
          QStringLiteral("FFT engine, spectrum display, waterfall rendering"), false },
        { QStringLiteral("nereus.container"), QStringLiteral("Container"),
          QStringLiteral("Container dock/float/resize, lifecycle, persistence"), false },
        { QStringLiteral("nereus.meter"),    QStringLiteral("Meter"),
          QStringLiteral("Meter widget rendering, polling, and item lifecycle"), false },
        { QStringLiteral("nereus.mmio"),     QStringLiteral("MMIO"),
          QStringLiteral("Multi-Meter I/O endpoints, transports, parsers"), false },
        { QStringLiteral("nereus.tci"),     QStringLiteral("TCI"),
          QStringLiteral("TCI WebSocket server, command dispatch, client lifecycle"), false },
        { QStringLiteral("nereus.spots"),    QStringLiteral("Spots"),
          QStringLiteral("DX spot ingest (cluster, RBN, SpotCollector, WSJT-X)"), false },
        { QStringLiteral("nereus.cat"),      QStringLiteral("CAT"),
          QStringLiteral("CAT serial, TCP and rigctld ports, PTT input, refused settings"), false },
        { QStringLiteral("nereus.recordings"), QStringLiteral("Recordings"),
          QStringLiteral("Contact recordings, voice keyer messages, spectrum recorder files"), false },
    };
}

bool LogManager::isEnabled(const QString& id) const
{
    for (const auto& cat : m_categories) {
        if (cat.id == id) {
            return cat.enabled;
        }
    }
    return false;
}

void LogManager::setEnabled(const QString& id, bool on)
{
    for (auto& cat : m_categories) {
        if (cat.id == id) {
            if (cat.enabled != on) {
                cat.enabled = on;
                applyFilterRules();
                saveSettings();
                emit categoryChanged(id, on);
            }
            return;
        }
    }
}

void LogManager::setAllEnabled(bool on)
{
    bool changed = false;
    for (auto& cat : m_categories) {
        if (cat.enabled != on) {
            cat.enabled = on;
            changed = true;
        }
    }
    if (changed) {
        applyFilterRules();
        saveSettings();
        for (const auto& cat : m_categories) {
            emit categoryChanged(cat.id, cat.enabled);
        }
    }
}

QString LogManager::enabledList() const
{
    QStringList ids;
    for (const auto& cat : m_categories) {
        if (cat.enabled) {
            ids.append(cat.id);
        }
    }
    return ids.join(QLatin1Char(','));
}

QString LogManager::categoryListJson() const
{
    QJsonArray list;
    for (const auto& cat : m_categories) {
        list.append(QJsonObject{{QStringLiteral("id"), cat.id},
                                {QStringLiteral("label"), cat.label}});
    }
    const QJsonObject object{{QStringLiteral("categories"), list}};
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

void LogManager::setEnabledList(const QStringList& ids)
{
    QStringList changedIds;
    for (auto& cat : m_categories) {
        const bool on = ids.contains(cat.id);
        if (cat.enabled != on) {
            cat.enabled = on;
            changedIds.append(cat.id);
        }
    }
    if (changedIds.isEmpty()) {
        return;
    }
    applyFilterRules();
    saveSettings();
    for (const auto& cat : m_categories) {
        if (changedIds.contains(cat.id)) {
            emit categoryChanged(cat.id, cat.enabled);
        }
    }
}

void LogManager::applyFilterRules()
{
    QStringList rules;
    // Default: disable all debug output for nereus.*
    rules << QStringLiteral("nereus.*.debug=false");

    // Enable specific categories
    for (const auto& cat : m_categories) {
        if (cat.enabled) {
            rules << QStringLiteral("%1.debug=true").arg(cat.id);
        }
    }

    QLoggingCategory::setFilterRules(rules.join(QLatin1Char('\n')));
}

QString LogManager::logDirPath() const
{
    // Issue #100 / PR #103: honor the --profile override so SupportDialog
    // and SupportBundle read from the same directory main.cpp writes logs
    // to. AppSettings::resolveConfigDir returns the legacy path when no
    // profile is set and .../NereusSDR/profiles/<name>/ when one is.
    return AppSettings::resolveConfigDir(AppSettings::profileOverride());
}

QString LogManager::logFilePath() const
{
    // Find the most recent log file
    QDir dir(logDirPath());
    QStringList logs = dir.entryList({QStringLiteral("nereussdr-*.log")},
                                     QDir::Files, QDir::Name);
    if (logs.isEmpty()) {
        return {};
    }
    return dir.absoluteFilePath(logs.last());
}

qint64 LogManager::logFileSize() const
{
    QString path = logFilePath();
    if (path.isEmpty()) {
        return 0;
    }
    return QFileInfo(path).size();
}

void LogManager::clearLog()
{
    QString path = logFilePath();
    if (!path.isEmpty()) {
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            f.close();
        }
    }
}

void LogManager::saveSettings()
{
    auto& s = AppSettings::instance();
    for (const auto& cat : m_categories) {
        s.setValue(QStringLiteral("LogCategory_%1").arg(cat.id),
                   cat.enabled ? QStringLiteral("True") : QStringLiteral("False"));
    }
}

void LogManager::loadSettings()
{
    auto& s = AppSettings::instance();
    for (auto& cat : m_categories) {
        QString key = QStringLiteral("LogCategory_%1").arg(cat.id);
        if (s.contains(key)) {
            cat.enabled = (s.value(key).toString() == QStringLiteral("True"));
        }
        // If key doesn't exist, keep the default from constructor
    }
    applyFilterRules();
}

} // namespace NereusSDR
