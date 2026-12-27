// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook access.
#pragma once
#include "models/logbook/LogbookAccess.h"

#include <QPointer>

#include <memory>

namespace NereusSDR {

class LogbookFacade;
class LogbookService;
class WavelogUploads;

// The log of a program that owns its radio. Without a service there is no log,
// and nothing can be asked.
class NEREUS_CORE_EXPORT LocalLogbookAccess final : public LogbookAccess {
    Q_OBJECT
public:
    // `uploads` finds the Wavelog uploader, which may come and go.
    explicit LocalLogbookAccess(std::function<WavelogUploads*()> uploads = {}, QObject* parent = nullptr);
    ~LocalLogbookAccess() override;
    void setService(LogbookService* service);

    State state() const override;
    QString unavailableReason() const override;
    LogbookWorker* log() const override;
    int waiting() const override { return 0; }
    QJsonObject document() const override;
    void apply(ChangeSet set, std::function<void(ApplyResult)> done) override;
    void undo(const QUuid& groupId, std::function<void(ApplyResult)> done) override;
    void ask(const QJsonObject& request, std::function<void(QJsonObject)> done) override;
    void wake() override;

private:
    WavelogUploads* uploads() const { return m_uploads ? m_uploads() : nullptr; }

    std::function<WavelogUploads*()> m_uploads;
    QPointer<LogbookService> m_service;
    std::unique_ptr<LogbookFacade> m_document;
};

} // namespace NereusSDR
