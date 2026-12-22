// =================================================================
// src/core/plugins/PluginLoadGuard.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PluginLoadGuard.h.
//
// Modification history (NereusSDR):
//   2026-12-22 - Created. Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-22 - Make the settings folder when a first run has none yet,
//                 or the marker cannot be written. Brian Sutton (W4KZO),
//                 AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/plugins/PluginLoadGuard.h"

#include "core/AppSettings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QUuid>

namespace NereusSDR {

namespace {

Q_LOGGING_CATEGORY(lcPluginGuard, "nereus.plugins.guard", QtInfoMsg)

// The marker's first line: which run of the app wrote it. One written by
// this run is a start still going on, not one that never finished.
const QString& thisRun()
{
    static const QString s_run =
        QStringLiteral("run ") + QUuid::createUuid().toString(QUuid::WithoutBraces);
    return s_run;
}

QStringList skippedList()
{
    return AppSettings::instance()
        .value(QString::fromLatin1(PluginLoadGuard::kSkippedKey)).toString()
        .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

void saveSkippedList(const QStringList& list)
{
    AppSettings::instance().setValue(QString::fromLatin1(PluginLoadGuard::kSkippedKey),
                                     list.join(QLatin1Char('\n')));
}

} // namespace

PluginLoadGuard::~PluginLoadGuard()
{
    // An ordinary quit: nothing crashed.
    if (!m_starting.isEmpty()) {
        m_starting.clear();
        writeMarker();
    }
}

QString PluginLoadGuard::markerPath()
{
    return QFileInfo(AppSettings::instance().filePath())
        .dir().filePath(QString::fromLatin1(kMarkerName));
}

void PluginLoadGuard::takeUnfinished()
{
    if (m_looked) {
        return;
    }
    m_looked = true;
    QFile file(markerPath());
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    QStringList unfinished =
        QString::fromUtf8(file.read(64 * 1024)).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    file.close();
    if (!unfinished.isEmpty() && unfinished.first().startsWith(QLatin1String("run "))) {
        if (unfinished.first() == thisRun()) {
            return;
        }
        unfinished.removeFirst();
    }
    QStringList skipped = skippedList();
    for (const QString& id : unfinished) {
        qCWarning(lcPluginGuard) << "the app ended while plugin" << id
                                 << "was starting; it is skipped until it is chosen again";
        if (!skipped.contains(id, Qt::CaseInsensitive)) {
            skipped << id;
        }
    }
    saveSkippedList(skipped);
    // On disk before the file goes: a second crash must not lose it.
    if (AppSettings::instance().save()) {
        QFile::remove(markerPath());
    }
}

void PluginLoadGuard::writeMarker()
{
    if (m_starting.isEmpty()) {
        QFile::remove(markerPath());
        return;
    }
    // A first run has no settings folder until the settings are first saved.
    QDir().mkpath(QFileInfo(markerPath()).absolutePath());
    QFile file(markerPath());
    const QByteArray bytes =
        (QStringList{thisRun()} + m_starting).join(QLatin1Char('\n')).toUtf8();
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(bytes) != bytes.size()
        || !file.flush()) {
        qCWarning(lcPluginGuard) << "could not note that a plugin is starting:" << file.errorString();
    }
}

void PluginLoadGuard::starting(const QString& identifier)
{
    takeUnfinished();
    if (!m_starting.contains(identifier, Qt::CaseInsensitive)) {
        m_starting << identifier;
    }
    writeMarker();
}

void PluginLoadGuard::settled(const QString& identifier)
{
    if (m_starting.removeAll(identifier) > 0) {
        writeMarker();
    }
}

bool PluginLoadGuard::isSkipped(const QString& identifier)
{
    takeUnfinished();
    return skippedList().contains(identifier, Qt::CaseInsensitive);
}

void PluginLoadGuard::allow(const QString& identifier)
{
    takeUnfinished();
    QStringList list = skippedList();
    const qsizetype before = list.size();
    list.removeIf([&identifier](const QString& id) {
        return id.compare(identifier, Qt::CaseInsensitive) == 0;
    });
    if (list.size() != before) {
        saveSkippedList(list);
    }
}

} // namespace NereusSDR
