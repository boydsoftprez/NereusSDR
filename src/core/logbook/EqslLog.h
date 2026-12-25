// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of what eQSL has and is to get.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceLog.h"

#include <QDateTime>
#include <QSet>
#include <QString>
#include <QVector>

#include <optional>

namespace NereusSDR {

// What the log keeps for eQSL: the same as for any service, and the location
// nicknames.
class NEREUS_CORE_EXPORT EqslLog : public ServiceLog {
public:
    static constexpr auto kService = "eqsl";
    static constexpr auto kDestination = "https://www.eqsl.cc";

    explicit EqslLog(LogbookStore& store);

    // A station location as contacts name it, or an empty name for those that
    // name none, and what eQSL calls it. Nothing is sent without a nickname.
    struct Place {
        QString name, nickname;
        int waiting{0};
    };
    std::optional<QVector<Place>> places();
    bool setNickname(const QString& place, const QString& nickname);

    struct Batch {
        QString nickname; // Of all of them.
        QVector<ServiceQueue::Contact> contacts;
    };
    // Up to `most` contacts to send in one request, without those whose
    // nickname is one of `notThese`. Empty when there are none.
    std::optional<Batch> nextBatch(const QSet<QString>& notThese, int most);
    // eQSL has these, so they are not sent another time.
    bool sent(const QVector<ServiceQueue::Contact>& contacts, const QDateTime& now);

    // Where the inbox of a nickname was read to, as eQSL takes it.
    static QString inbox(const QString& nickname) { return QStringLiteral("inbox#") + nickname; }
    std::optional<QString> since(const QString& nickname);
    bool setSince(const QString& nickname, const QString& since);
};

} // namespace NereusSDR
