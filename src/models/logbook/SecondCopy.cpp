// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original second copy of the station log.
#include "SecondCopy.h"

#include "LogbookAccess.h"
#include "core/AppSettings.h"
#include "core/LogCategories.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookWorker.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QUuid>

#include <utility>

namespace NereusSDR {
namespace {

constexpr auto kOn = "Logbook/SecondCopy";
constexpr auto kFolder = "Logbook/SecondCopyFolder";
constexpr auto kFile = "Logbook/SecondCopyFile";
constexpr auto kOf = "Logbook/SecondCopyOf"; // The Core's backup it was made after.
constexpr auto kOlder = "Logbook/SecondCopyOlder"; // One that was kept, as the newest has less.
// As many contacts gone at once are more than a tidying of the log.
constexpr int kMostGone = 20;

QString read(const char* key) { return AppSettings::instance().value(QLatin1String(key)).toString(); }

} // namespace

SecondCopy::SecondCopy(LogbookAccess* logbook, QObject* parent) : QObject(parent), m_logbook(logbook)
{
    if (!logbook) { return; }
    connect(logbook, &LogbookAccess::documentChanged, this, &SecondCopy::look);
    look();
}

bool SecondCopy::isOn() const { return read(kOn) == QLatin1String("True"); }
QString SecondCopy::folder() const { return read(kFolder); }

QString SecondCopy::file() const
{
    const QString path = read(kFile);
    return path.isEmpty() || !QFileInfo::exists(path) ? QString() : path;
}

QString SecondCopy::olderFile() const
{
    const QString path = read(kOlder);
    return path.isEmpty() || !QFileInfo::exists(path) ? QString() : path;
}

void SecondCopy::set(bool on, const QString& folder)
{
    AppSettings& settings = AppSettings::instance();
    settings.setValue(QLatin1String(kOn), on && !folder.isEmpty() ? QStringLiteral("True") : QStringLiteral("False"));
    settings.setValue(QLatin1String(kFolder), folder);
    m_problem.clear();
    if (isOn()) { write(); }
    emit changed();
}

void SecondCopy::look()
{
    const QString last = m_logbook->document().value("backup").toObject().value("last").toString();
    if (isOn() && !last.isEmpty() && last != read(kOf)) { write(); }
}

void SecondCopy::write()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) { return; }
    if (m_writing) {
        m_again = true;
        return;
    }
    m_writing = true;
    const QString last = m_logbook->document().value("backup").toObject().value("last").toString();
    const QString stamp = QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    using Written = std::pair<QString, bool>; // And whether the one before it was kept.
    log->ask<Written>(this, [folder = this->folder(), before = read(kFile), stamp](LogbookStore& store) -> Written {
        QDir to(folder);
        if (!to.exists()) { return {}; }
        const QString partial = QStringLiteral("logbook-") + QUuid::createUuid().toString(QUuid::WithoutBraces) + QStringLiteral(".partial");
        const std::optional<qint64> contacts = store.copyTo(to.filePath(partial));
        // Named as the Core names its backups, so that a Core can use it.
        const QString stem = contacts ? QStringLiteral("logbook-%1-asked-%2").arg(stamp).arg(*contacts) : QString();
        QString name = stem + QStringLiteral(".sqlite");
        for (int i = 2; contacts && to.exists(name); ++i) { name = stem + QStringLiteral("_%1.sqlite").arg(i); }
        if (!contacts || !to.rename(partial, name)) {
            to.remove(partial);
            return {};
        }
        const QString path = to.filePath(name);
        // The log may have been emptied, or be another one now. Then the copy
        // before it may be the last good one.
        if (before.isEmpty() || !QFileInfo::exists(before)) { return {path, false}; }
        const bool keep = !LogbookSchema::standsInFor(path, before, kMostGone);
        if (!keep) { QFile::remove(before); }
        return {path, keep};
    }, [this, last, before = read(kFile)](const Written& written) {
        m_writing = false;
        const QString& path = written.first;
        if (path.isEmpty()) {
            m_problem = tr("The second copy could not be saved in this folder.");
            qCWarning(lcLogbook) << "the second copy of the log could not be saved";
        } else {
            m_problem.clear();
            AppSettings::instance().setValue(QLatin1String(kFile), path);
            if (written.second) { AppSettings::instance().setValue(QLatin1String(kOlder), before); }
            AppSettings::instance().setValue(QLatin1String(kOf), last);
        }
        if (std::exchange(m_again, false) && isOn()) { write(); }
        emit changed();
    });
}

} // namespace NereusSDR
