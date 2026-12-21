// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original SQLite storage for desktop contacts.
#pragma once
#include "core/NereusCoreExport.h"

#include "models/LogEntry.h"
#include <QSqlDatabase>
#include <QJsonObject>

namespace NereusSDR {

class NEREUS_CORE_EXPORT LogbookStore final {
public:
    struct Contact {
        qint64 id;
        LogEntry entry;
    };
    struct ImportResult {
        int inserted = 0;
        int duplicates = 0;
        int similar = 0;
    };

    LogbookStore() = default;
    ~LogbookStore();
    Q_DISABLE_COPY_MOVE(LogbookStore)

    static QString defaultPath();
    static QString corePath(const QString& settingsPath);
    static QString replicaPath(const QByteArray& identity);
    static bool isReplica(const QString& path);
    // Replication is append-only, matching the logbook's save/import operations.
    bool request(QJsonObject& packet);
    bool exchange(const QJsonObject& packet, QJsonObject& reply, const QString& destination = {});
    bool acknowledge(const QJsonObject& packet, const QJsonObject& reply, int& added);
    static constexpr int kBatch = 64;
    bool open(const QString& path);
    QString error() const { return m_error; }
    enum class SaveResult { Saved, Similar, Identical, Error };
    SaveResult saveContact(const LogEntry& entry, bool allowSimilar = false,
                           const QString& destination = {}, qint64* savedId = nullptr);
    struct PendingUpload {
        int count = 0;
        qint64 id = 0;
        QString adif;
    };
    bool nextUpload(const QString& destination, PendingUpload& pending, qint64 afterId = 0);
    bool completeUpload(const QString& destination, qint64 id);
    bool importContacts(const QVector<LogEntry>& contacts, ImportResult& result);
    bool importAdif(const QString& path, ImportResult& result);
    bool exportAdif(const QString& path);
    struct HistoryRow {
        qint64 id;
        QString call;
        qint64 utc;
        QString band;
        QString mode;
        QByteArray adif;
    };
    bool historySince(qint64 id, QVector<HistoryRow>& rows);
    bool page(const QString& call, int offset, int limit, QVector<Contact>& rows, int& total);

private:
    bool insertContacts(const QVector<LogEntry>& contacts, ImportResult& result, bool allowSimilar,
                        const QString& destination = {}, qint64* savedId = nullptr);
    bool ensureQueue();
    bool configureReplica();
    bool writeBatch(const QJsonArray& rows, const QString& destination, int& added);
    bool readBatch(bool outbox, qint64 after, QJsonArray& rows);
    bool m_replica = false;
    bool fail(const QString& reason);
    QSqlDatabase m_db;
    QString m_error;
};
} // namespace NereusSDR
