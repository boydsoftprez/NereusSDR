// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original checks of the station log.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVector>

#include <optional>

namespace NereusSDR {

class LogbookStore;

// Something in one contact that looks wrong.
struct LogProblem {
    QUuid uid;
    QString rule;  // LogChecks::Rule::id
    QString words; // For the operator.
    // Only where the answer is certain. It is a guess otherwise, and the
    // operator has to look.
    std::optional<ContactChange> fix;
    QString fixWords; // What the fix does.
    // The contact it is in, as it was when it was checked.
    qint64 id{0}, rev{0};
    QString call;
    QDateTime utc;
};

// Looks for what is wrong in the log. On the log's thread. Where something
// could not be read or written, LogbookStore::error() says why.
class NEREUS_CORE_EXPORT LogChecks {
public:
    struct Rule {
        QString id, title;
    };
    // In the order they are shown. LogFilter::check takes an id.
    static const QVector<Rule>& rules();
    static QString titleOf(const QString& rule);

    struct Page {
        QVector<LogProblem> problems; // By contact, oldest number first.
        qint64 lastId{0};             // Where the next page starts.
        bool more{false};
    };
    // Checks the next `contacts` contacts after that number, those in Deleted
    // left out. What it finds is what LogFilter::check finds from then on, until
    // the contact changes. `ownCalls` are the operator's callsigns that the log
    // does not have in its contacts or station locations.
    static Page check(LogbookStore& store, qint64 afterId, int contacts, const QStringList& ownCalls = {});

    // The operator says that this is right. It is not a problem again until the
    // contact has another revision than `rev`. It stays in this copy of the log.
    // With `fine` false it is taken back.
    static bool setFine(LogbookStore& store, const LogProblem& problem, bool fine = true);
};

// The problems after that contact, until there are `limit` of them or the log
// ends. All of a contact are given together, so there can be a few more. Go on
// from the last one's `id`. It reads as much of the log as that takes; what
// shares the log with others asks LogChecks::check for 64 contacts at a time.
NEREUS_CORE_EXPORT QVector<LogProblem> nextProblems(LogbookStore& store, qint64 afterId, int limit);

} // namespace NereusSDR
