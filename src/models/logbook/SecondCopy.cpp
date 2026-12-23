// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original second copy of the station log.
#include "SecondCopy.h"

#include "LogbookAccess.h"
#include "core/AppSettings.h"
#include "core/LogCategories.h"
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
    log->ask<QString>(this, [folder = this->folder(), before = read(kFile), stamp](LogbookStore& store) -> QString {
        QDir to(folder);
        if (!to.exists()) { return {}; }
        const QString partial = QStringLiteral("logbook-") + QUuid::createUuid().toString(QUuid::WithoutBraces) + QStringLiteral(".partial");
        const std::optional<qint64> contacts = store.copyTo(to.filePath(partial));
        // Named as the Core names its backups, so that a Core can use it.
        const QString name = contacts ? QStringLiteral("logbook-%1-asked-%2.sqlite").arg(stamp).arg(*contacts) : QString();
        if (!contacts || (!to.exists(name) && !to.rename(partial, name))) {
            to.remove(partial);
            return {};
        }
        to.remove(partial);
        const QString path = to.filePath(name);
        if (!before.isEmpty() && before != path) { QFile::remove(before); }
        return path;
    }, [this, last](const QString& path) {
        m_writing = false;
        if (path.isEmpty()) {
            m_problem = tr("The second copy could not be saved in this folder.");
            qCWarning(lcLogbook) << "the second copy of the log could not be saved";
        } else {
            m_problem.clear();
            AppSettings::instance().setValue(QLatin1String(kFile), path);
            AppSettings::instance().setValue(QLatin1String(kOf), last);
        }
        if (std::exchange(m_again, false) && isOn()) { write(); }
        emit changed();
    });
}

} // namespace NereusSDR
