// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook access.
#include "LocalLogbookAccess.h"

#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWire.h"
#include "core/logbook/LogbookWorker.h"
#include "core/session/LogbookFacade.h"
#include "core/wavelog/WavelogUploads.h"

#include <QJsonDocument>

namespace NereusSDR {
namespace {

ApplyResult noLog()
{
    ApplyResult result;
    result.reason = QStringLiteral("There is no logbook in this window.");
    return result;
}

bool isSaved(const ApplyResult& result)
{
    return result.status == ApplyResult::Status::Applied || result.status == ApplyResult::Status::Kept;
}

} // namespace

LocalLogbookAccess::LocalLogbookAccess(std::function<WavelogUploads*()> uploads, QObject* parent)
    : LogbookAccess(parent), m_uploads(std::move(uploads))
{
}

LocalLogbookAccess::~LocalLogbookAccess() = default;

void LocalLogbookAccess::setService(LogbookService* service)
{
    if (service == m_service && (service || !m_document)) { return; }
    if (m_service) { disconnect(m_service->worker(), nullptr, this, nullptr); }
    m_document.reset();
    m_service = service;
    if (service) {
        m_document = std::make_unique<LogbookFacade>();
        connect(m_document.get(), &LogbookFacade::changed, this, &LogbookAccess::documentChanged);
        m_document->bind(service, m_uploads);
        connect(service->worker(), &LogbookWorker::changed, this, &LogbookAccess::changed);
    }
    emit stateChanged();
    emit documentChanged();
}

LogbookAccess::State LocalLogbookAccess::state() const { return m_service ? State::Ready : State::NotConnected; }

QString LocalLogbookAccess::unavailableReason() const
{
    return m_service ? QString() : QStringLiteral("Connect to the Core to do this.");
}

LogbookWorker* LocalLogbookAccess::log() const { return m_service ? m_service->worker() : nullptr; }

QJsonObject LocalLogbookAccess::document() const
{
    if (!m_service || !m_document) { return {}; }
    QJsonObject json = QJsonDocument::fromJson(m_document->json().toUtf8()).object();
    json.insert("waiting", 0);
    json.insert("problem", m_service->document().value("problem"));
    return json;
}

void LocalLogbookAccess::apply(ChangeSet set, std::function<void(ApplyResult)> done)
{
    if (!m_service) {
        if (done) { done(noLog()); }
        return;
    }
    if (set.opId.isNull()) { set.opId = QUuid::createUuid(); }
    WavelogUploads* const uploader = uploads();
    m_service->apply(set, uploader ? uploader->destination() : QString(), this,
                     [this, done = std::move(done)](const ApplyResult& result) {
                         if (WavelogUploads* const now = uploads(); now && isSaved(result)) { now->wake(); }
                         if (done) { done(result); }
                     });
}

void LocalLogbookAccess::undo(const QUuid& groupId, std::function<void(ApplyResult)> done)
{
    if (!m_service) {
        if (done) { done(noLog()); }
        return;
    }
    m_service->undo(groupId, QUuid::createUuid(), {}, this, [this, done = std::move(done)](const ApplyResult& result) {
        if (WavelogUploads* const now = uploads(); now && isSaved(result)) { now->wake(); }
        if (done) { done(result); }
    });
}

void LocalLogbookAccess::ask(const QJsonObject& request, std::function<void(QJsonObject)> done)
{
    if (!m_service) {
        if (done) { done({{"ok", false}, {"reason", unavailableReason()}}); }
        return;
    }
    // The same way in as for a device, so that both can ask the same.
    QJsonObject asked = request;
    asked.insert("v", LogbookWire::kVersion);
    WavelogUploads* const uploader = uploads();
    m_service->exchange(QString::fromUtf8(QJsonDocument(asked).toJson(QJsonDocument::Compact)), {},
                        uploader ? uploader->destination() : QString(), this,
                        [this, done = std::move(done)](const QString& text, bool changed) {
                            if (WavelogUploads* const now = uploads(); now && changed) { now->wake(); }
                            if (done) { done(LogbookWire::readReply(text)); }
                        });
}

void LocalLogbookAccess::wake()
{
    // The worker looks at the log after everything it is asked.
    if (m_service) { m_service->worker()->ask<bool>(this, [](LogbookStore&) { return true; }, {}); }
}

} // namespace NereusSDR
