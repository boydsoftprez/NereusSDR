// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. See LogbookFacade.h.
#include "core/session/LogbookFacade.h"

#include "core/logbook/Contests.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/wavelog/WavelogUploads.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace NereusSDR {

LogbookFacade::LogbookFacade(QObject* parent) : QObject(parent) {}

void LogbookFacade::bind(LogbookService* service, std::function<WavelogUploads*()> uploads)
{
    m_findUploads = std::move(uploads);
    if (service != nullptr && service != m_service) {
        if (m_service) { disconnect(m_service, nullptr, this, nullptr); }
        m_service = service;
        connect(service, &LogbookService::documentChanged, this, &LogbookFacade::refresh);
    }
    refresh();
}

void LogbookFacade::refresh()
{
    if (!m_service) { return; }
    // What changes while the log is being read is read once more after it.
    if (m_asking) {
        m_askAgain = true;
        return;
    }
    m_asking = true;
    WavelogUploads* const uploads = m_findUploads ? m_findUploads() : nullptr;
    if (uploads != m_uploads) {
        if (m_uploads) { disconnect(m_uploads, nullptr, this, nullptr); }
        m_uploads = uploads;
        if (uploads) { connect(uploads, &WavelogUploads::changed, this, &LogbookFacade::refresh); }
    }
    struct Read {
        QString book;
        qint64 head{0};
        LogbookStore::Counts counts;
        QJsonObject contest;
    };
    const QString destination = uploads ? uploads->destination() : QString();
    m_service->worker()->ask<Read>(this, [destination](LogbookStore& store) {
        Read read;
        read.book = store.book();
        read.head = store.headSeq();
        read.counts = store.counts(destination);
        if (const auto contest = ContestBook::latest(store)) { read.contest = contest->toJson(); }
        return read;
    }, [this](const Read& read) {
        m_asking = false;
        publish(read.book, read.head, read.counts.contacts, read.counts.waiting, read.contest);
        if (m_askAgain) {
            m_askAgain = false;
            refresh();
        }
    });
}

void LogbookFacade::publish(const QString& book, qint64 head, qint64 contacts, int waiting, const QJsonObject& contest)
{
    if (!m_service) { return; }
    const QJsonObject document = m_service->document();
    const QJsonObject backup = document.value("backup").toObject();
    const bool on = m_uploads && m_uploads->enabled();
    const QString problem = on ? m_uploads->problem() : QString();
    const QString state = on ? m_uploads->state(waiting) : QStringLiteral("off");
    const QDateTime lastOk = on ? m_uploads->lastSuccess() : QDateTime();
    const QJsonObject wavelog{{"id", "wavelog"}, {"state", state}, {"problem", problem}, {"waiting", waiting},
                              {"lastOk", lastOk.isValid() ? lastOk.toUTC().toString(Qt::ISODate) : QString()}};
    QJsonArray services{wavelog};
    for (const QJsonValue& one : m_service->toldServices()) { services.append(one); }
    QJsonObject json{{"version", kVersion}, {"book", book}, {"head", head}, {"contacts", contacts},
                           {"questions", document.value("questions")}, {"services", services},
                           {"backup", QJsonObject{{"last", backup.value("last").toObject().value("at").toString()},
                                                  {"problem", backup.value("problem")}}}};
    // A device's own copy still works then, so it has to be told.
    if (const QString lost = document.value("problem").toString(); !lost.isEmpty()) { json.insert("logProblem", lost); }
    if (!contest.isEmpty()) { json.insert("contest", contest); }
    const QString next = QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact));
    if (next == m_json) { return; }
    m_json = next;
    ++m_revision;
    emit changed();
}

bool LogbookFacade::applyStationValue(const QByteArray& propertyName, const QVariant& value)
{
    const bool isJson = propertyName == "json";
    if (!isJson && propertyName != "revision") { return false; }
    if (m_service) { return true; }
    if (isJson && value.toString() != m_json) {
        m_json = value.toString();
        emit changed();
    } else if (!isJson && value.toUInt() != m_revision) {
        m_revision = value.toUInt();
        emit changed();
    }
    return true;
}

void LogbookFacade::clearStationValues()
{
    if (m_service || (m_json.isEmpty() && m_revision == 0)) { return; }
    m_json.clear();
    m_revision = 0;
    emit changed();
}

} // namespace NereusSDR
