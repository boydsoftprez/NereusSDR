// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original changes to many logged contacts.
#include "LogChanger.h"

#include "core/LogbookStore.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/ServiceQueue.h"
#include "models/logbook/LogbookAccess.h"

#include <QCoreApplication>
#include <QHash>
#include <QJsonArray>
#include <QLocale>
#include <QWidget>

#include <algorithm>
#include <memory>
#include <utility>

namespace NereusSDR {

QString distanceInWords(const LogDistance& distance)
{
    if (distance.unknown) { return LogChanger::tr("Distance not known"); }
    const QLocale locale;
    const QString unit = distance.miles ? LogChanger::tr("mi") : LogChanger::tr("km");
    const QString from = locale.toString(distance.atLeast);
    const QString to = locale.toString(distance.below);
    if (distance.below <= 0) { return LogChanger::tr("%1 %2 and more").arg(from, unit); }
    return distance.atLeast <= 0 ? LogChanger::tr("Under %1 %2").arg(to, unit)
                                 : LogChanger::tr("%1 to %2 %3").arg(from, to, unit);
}

QString contactsInWords(qint64 count)
{
    return count == 1 ? QCoreApplication::translate("Logbook", "1 contact")
                      : QCoreApplication::translate("Logbook", "%1 contacts").arg(QLocale().toString(count));
}

QString contactsAreInWords(qint64 count)
{
    return count == 1 ? QCoreApplication::translate("Logbook", "1 contact is")
                      : QCoreApplication::translate("Logbook", "%1 contacts are").arg(QLocale().toString(count));
}

QString partInWords(qint64 done, qint64 asked)
{
    return done == asked ? contactsInWords(done)
                         : QCoreApplication::translate("Logbook", "%1 of %2").arg(QLocale().toString(done), contactsInWords(asked));
}

QString fieldInWords(const QString& field)
{
    static const QHash<QString, const char*> names{
        {QStringLiteral("CALL"), QT_TRANSLATE_NOOP("Logbook", "Callsign")},
        {QStringLiteral("QSO_DATE"), QT_TRANSLATE_NOOP("Logbook", "Date")},
        {QStringLiteral("TIME_ON"), QT_TRANSLATE_NOOP("Logbook", "Time")},
        {QStringLiteral("FREQ"), QT_TRANSLATE_NOOP("Logbook", "MHz")},
        {QStringLiteral("BAND"), QT_TRANSLATE_NOOP("Logbook", "Band")},
        {QStringLiteral("MODE"), QT_TRANSLATE_NOOP("Logbook", "Mode")},
        {QStringLiteral("RST_SENT"), QT_TRANSLATE_NOOP("Logbook", "Sent")},
        {QStringLiteral("RST_RCVD"), QT_TRANSLATE_NOOP("Logbook", "Received")},
        {QStringLiteral("NAME"), QT_TRANSLATE_NOOP("Logbook", "Name")},
        {QStringLiteral("GRIDSQUARE"), QT_TRANSLATE_NOOP("Logbook", "Grid")},
        {QStringLiteral("QTH"), QT_TRANSLATE_NOOP("Logbook", "QTH")},
        {QStringLiteral("STATE"), QT_TRANSLATE_NOOP("Logbook", "State")},
        {QStringLiteral("COUNTRY"), QT_TRANSLATE_NOOP("Logbook", "Country")},
        {QStringLiteral("TX_PWR"), QT_TRANSLATE_NOOP("Logbook", "Power")},
        {QStringLiteral("COMMENT"), QT_TRANSLATE_NOOP("Logbook", "Comment")}};
    const auto name = names.constFind(field);
    return name == names.cend() ? field : QCoreApplication::translate("Logbook", *name);
}

// ---- one change -----------------------------------------------------------

LogChanger::LogChanger(LogbookAccess* logbook, QObject* parent) : QObject(parent), m_logbook(logbook) {}

void LogChanger::run(Job job, std::function<void(Outcome)> done)
{
    LogWork* const work = LogWork::of(m_logbook);
    if (!work || work->isBusy()) {
        const auto asked = static_cast<int>(job.changes.isEmpty() ? job.contacts.size() : job.changes.size());
        const QString why = work ? tr("Another change is still being saved.") : tr("There is no logbook in this window.");
        if (done) { done({{}, 0, asked, why, why}); }
        return;
    }
    m_busy = true;
    m_done = std::move(done);
    work->start(std::move(job), this);
}

void LogChanger::stop()
{
    LogWork* const work = LogWork::of(m_logbook);
    if (m_busy && work) { work->stop(); }
}

void LogChanger::finished(const Outcome& outcome)
{
    m_busy = false;
    const auto done = std::exchange(m_done, {});
    if (done) { done(outcome); }
}

bool LogChanger::isSeen() const
{
    for (const QObject* at = parent(); at; at = at->parent()) {
        if (at->isWidgetType()) { return static_cast<const QWidget*>(at)->isVisible(); }
    }
    return false;
}

LogWork::LogWork(LogbookAccess* logbook) : QObject(logbook), m_logbook(logbook) {}

LogWork* LogWork::of(LogbookAccess* logbook)
{
    if (!logbook) { return nullptr; }
    auto* const known = logbook->findChild<LogWork*>(QString(), Qt::FindDirectChildrenOnly);
    return known ? known : new LogWork(logbook);
}

void LogWork::start(LogChanger::Job job, LogChanger* from)
{
    m_busy = true;
    m_stop = false;
    m_from = from;
    m_job = std::move(job);
    m_next = 0;
    m_untold = {};
    m_outcome = {};
    m_outcome.group = QUuid::createUuid();
    m_outcome.asked = static_cast<int>(m_job.changes.isEmpty() ? m_job.contacts.size() : m_job.changes.size());
    emit changed();
    step();
}

void LogWork::stop()
{
    if (!m_busy || m_stop) { return; }
    m_stop = true;
    emit changed();
}

void LogWork::step()
{
    LogbookWorker* const log = m_logbook->log();
    if (!log) {
        finish(LogChanger::tr("There is no logbook in this window."));
        return;
    }
    if (m_next >= m_outcome.asked || m_stop) {
        finish(m_next < m_outcome.asked ? LogChanger::tr("It was stopped.") : QString());
        return;
    }
    const qsizetype from = std::exchange(m_next, std::min<qsizetype>(m_outcome.asked, m_next + LogbookStore::kBatch));
    if (!m_job.changes.isEmpty()) {
        apply(m_job.changes.mid(from, m_next - from));
        return;
    }
    using Read = std::pair<QVector<ContactChange>, QString>;
    log->ask<Read>(this, [contacts = m_job.contacts.mid(from, m_next - from), action = m_job.action,
                          fields = m_job.fields](LogbookStore& store) {
        Read out;
        for (const QUuid& uid : contacts) {
            const std::optional<LogContact> contact = store.contact(uid);
            if (contact) { out.first.append({uid, action, contact->rev, fields}); }
            if (!store.error().isEmpty()) { out.second = store.error(); }
        }
        return out;
    }, [this](const Read& read) {
        if (!read.second.isEmpty()) {
            finish(read.second);
        } else if (read.first.isEmpty()) {
            step(); // None of them is in this log any more.
        } else {
            apply(read.first);
        }
    });
}

void LogWork::apply(QVector<ContactChange> changes)
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = m_outcome.group;
    set.title = m_job.title;
    set.source = m_job.source;
    set.madeAt = QDateTime::currentDateTimeUtc();
    set.changes = std::move(changes);
    const int count = static_cast<int>(set.changes.size());
    m_logbook->apply(set, [self = QPointer<LogWork>(this), count](const ApplyResult& result) {
        if (!self) { return; }
        using Status = ApplyResult::Status;
        if (result.status == Status::Refused || result.status == Status::Failed) {
            self->finish(result.reason.isEmpty() ? LogChanger::tr("The logbook did not take this change.") : result.reason);
            return;
        }
        self->m_outcome.done += count - static_cast<int>(result.blocking.size());
        if (result.status == Status::Kept) { self->m_outcome.problem = result.reason; }
        if (self->m_from) { emit self->m_from->progressed(self->m_outcome.done, self->m_outcome.asked); }
        emit self->changed();
        self->step();
    });
}

void LogWork::finish(const QString& problem)
{
    if (!problem.isEmpty()) { m_outcome.problem = problem; }
    if (m_outcome.done == 0) { m_outcome.group = QUuid(); }
    m_outcome.words = m_job.said ? m_job.said(m_outcome)
        : QString(m_job.title + QStringLiteral(": ") + partInWords(m_outcome.done, m_outcome.asked) + QStringLiteral(". ")
                  + m_outcome.problem).trimmed();
    m_job = {};
    m_busy = false;
    const LogChanger::Outcome outcome = m_outcome;
    // Whoever asked may be gone, or out of sight.
    if (!m_from || !m_from->isSeen()) { m_untold = {outcome.words, outcome.group}; }
    const QPointer<LogChanger> from = std::exchange(m_from, nullptr);
    if (from) { from->finished(outcome); }
    emit changed();
}

void LogWork::setTold()
{
    m_untold = {};
    emit changed();
}

void LogWork::undo()
{
    const QUuid group = std::exchange(m_untold.group, {});
    if (group.isNull()) { return; }
    m_logbook->undo(group, [self = QPointer<LogWork>(this), group](const ApplyResult& result) {
        if (!self || self->m_busy) { return; }
        using Status = ApplyResult::Status;
        const bool done = result.status == Status::Applied || result.status == Status::AlreadyApplied;
        // Only what failed may be tried again.
        self->m_untold = {done ? LogChanger::tr("Undone.") : result.reason, result.status == Status::Failed ? group : QUuid()};
        emit self->changed();
    });
}

// ---- the services ---------------------------------------------------------

namespace {

QStringList namesIn(const QJsonArray& services)
{
    QStringList out;
    for (const QJsonValue& one : services) {
        const QString name = serviceName(one.toString());
        if (!name.isEmpty() && !out.contains(name)) { out << name; }
    }
    return out;
}

} // namespace

QString servicesInWords(const QStringList& names)
{
    if (names.size() < 2) { return names.join(QString()); }
    return LogChanger::tr("%1 and %2").arg(names.first(names.size() - 1).join(QStringLiteral(", ")), names.last());
}

void LogChanger::askServices(LogbookAccess* logbook, QObject* context, std::function<void(std::optional<QStringList>)> done)
{
    logbook->ask({{"type", "send"}, {"names", true}}, [context = QPointer<QObject>(context), done = std::move(done)](const QJsonObject& answer) {
        if (!context) { return; }
        done(answer.value("ok").toBool() && answer.value("services").isArray() ? std::optional(namesIn(answer.value("services").toArray()))
                                                                               : std::nullopt);
    });
}

void LogChanger::sendToServices(LogbookAccess* logbook, QObject* context, const QVector<QUuid>& contacts,
                                std::function<void(bool, QString)> done)
{
    struct Sending {
        QPointer<LogbookAccess> logbook;
        QPointer<QObject> context;
        QVector<QUuid> contacts;
        std::function<void(bool, QString)> done;
        qsizetype next{0};
        int waiting{0}, there{0}, missing{0};
        QStringList on{}, to{}; // The services that are on, and those that get some.
    };
    const auto sending = std::make_shared<Sending>(Sending{logbook, context, contacts, std::move(done)});
    // It holds itself only through the answer it waits for.
    const auto step = std::make_shared<std::function<void()>>();
    *step = [sending, weak = std::weak_ptr<std::function<void()>>(step)] {
        const auto again = weak.lock();
        const auto tell = [&sending](bool ok, const QString& words) {
            if (sending->context && sending->done) { sending->done(ok, words); }
        };
        if (!sending->context) { return; }
        if (!sending->logbook) {
            tell(false, tr("There is no logbook in this window."));
            return;
        }
        if (sending->next >= sending->contacts.size()) {
            QStringList words;
            if (sending->waiting > 0) { words << tr("%1 will go to %2.").arg(contactsInWords(sending->waiting), servicesInWords(sending->to)); }
            if (sending->there > 0) {
                words << (sending->on.size() > 1 ? tr("%1 have %2 already.") : tr("%1 has %2 already."))
                             .arg(servicesInWords(sending->on), contactsInWords(sending->there));
            }
            if (sending->missing > 0) {
                words << tr("%1 did not go: the Core does not have them. Try again once it does.")
                             .arg(contactsInWords(sending->missing));
            }
            tell(true, words.isEmpty() ? tr("There is nothing to send.") : words.join(u' '));
            return;
        }
        QJsonArray uids;
        for (int i = 0; i < LogbookStore::kBatch && sending->next < sending->contacts.size(); ++i) {
            uids.append(sending->contacts.at(sending->next++).toString(QUuid::WithoutBraces));
        }
        sending->logbook->ask({{"type", "send"}, {"uids", uids}}, [sending, again](const QJsonObject& answer) {
            if (!answer.value("ok").toBool()) {
                QString words = answer.value("reason").toString();
                if (sending->waiting > 0) { words += u' ' + tr("%1 will go to %2.").arg(contactsInWords(sending->waiting), servicesInWords(sending->to)); }
                if (sending->context && sending->done) { sending->done(false, words.trimmed()); }
                return;
            }
            sending->waiting += answer.value("waiting").toInt();
            // An older Core only knows the services, and that is Wavelog.
            const QStringList on = namesIn(answer.value("services").toArray());
            for (const QString& name : on) {
                if (!sending->on.contains(name)) { sending->on << name; }
            }
            for (const QString& name : answer.contains("to") ? namesIn(answer.value("to").toArray()) : on) {
                if (!sending->to.contains(name)) { sending->to << name; }
            }
            sending->there += answer.value("there").toInt();
            sending->missing += answer.value("missing").toInt();
            if (again) { (*again)(); }
        });
    };
    (*step)();
}

} // namespace NereusSDR
