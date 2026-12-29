// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original confirmations of logged contacts.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QObject>
#include <QSet>
#include <QString>
#include <QUuid>
#include <QVector>

#include <functional>

namespace NereusSDR {

class AnswerFile;
class LogbookService;
class LogbookStore;
class LogbookWorker;

// What became of the confirmations a service gave.
struct ConfirmationReport {
    int confirmed{0}; // Contacts marked now.
    int already{0};   // Records of contacts that were marked before.
    int others{0};    // Records that say that the contact is not confirmed.
    // Nothing was changed for these: no contact is like it, or more than one.
    QVector<LogEntry> noMatch, twoMatches;
    QUuid group;     // For Undo. Null when nothing was changed.
    QString problem; // Why it was not finished, for the operator.
    qint64 seq{0};   // The newest change of the log when they were compared.
    int unmatched{0}; // How many had no match or two. Of all of them, when they came in parts.
};

// How a set of changes gets into the log: LogbookService::apply, or
// LogbookAccess::apply on a computer that is not the Core.
using ApplyChanges = std::function<void(const ChangeSet& set, std::function<void(ApplyResult)> done)>;

// Marks the contacts that a service has confirmed. `source` is QrzLogbook, Eqsl
// or Lotw, and only that service's own received fields are set. A record is of
// the one contact with that callsign, band and mode group within 30 minutes.
//
// The records are compared on the log's thread and saved 64 at a time as one
// group. Applying the same ones again changes nothing. Call it on the thread of
// `context`, where `done` is called too, unless `context` is gone by then.
// For a computer that is not the Core. The program that owns the log uses the
// one below, which also keeps what fits no contact.
NEREUS_CORE_EXPORT void applyConfirmations(LogbookWorker* log, const ApplyChanges& apply, LogSource source,
                                           const QVector<LogEntry>& records, QObject* context,
                                           std::function<void(ConfirmationReport)> done);
// On the program that owns the log. What fits no contact, or more than one, is
// kept there for the operator to see, before `done` is called.
NEREUS_CORE_EXPORT void applyConfirmations(LogbookService* service, LogSource source, const QVector<LogEntry>& records,
                                           QObject* context, std::function<void(ConfirmationReport)> done);
// The same for more of them than fit in memory. `next` adds some records, up to
// `most`, on the log's thread. It answers false when there are no more, and
// says in `problem` when it could not go on. They are taken in a part at a time, all as one group,
// and the report has no records.
using NextConfirmations = std::function<bool(QVector<LogEntry>& records, int most, QString& problem)>;
NEREUS_CORE_EXPORT void applyConfirmations(LogbookService* service, LogSource source, const NextConfirmations& next,
                                           QObject* context, std::function<void(ConfirmationReport)> done);
// Those in the file of an answer.
NEREUS_CORE_EXPORT NextConfirmations recordsIn(AnswerFile file);

// A contact to ask for a card, because nothing like it is confirmed.
struct CardToAsk {
    enum class For { Country, State, Zone };
    For what{For::Country};
    QString name;       // "Japan", "Ohio" or "25".
    LogContact contact; // The one that was asked already, or the latest.
    int contacts{0};    // How many there are of that country, state or zone.
    bool asked{false};
};

// A confirmation that fits no contact, or several.
struct UnmatchedConfirmation {
    qint64 id{0};
    QString service; // An id that serviceName() takes.
    LogEntry record;
    bool several{false};
    int withStation{0}; // Contacts in the log with the same callsign.
};
struct UnmatchedConfirmations {
    QVector<UnmatchedConfirmation> rows; // The latest contact first.
    int total{0};
};

// On the log's thread.
class NEREUS_CORE_EXPORT Confirmations {
public:
    static constexpr int kMinutesApart = 30;

    // Compares up to LogbookStore::kBatch records from `next` on and moves it.
    // False when it is done or, with the store's error(), when the log could
    // not be read. The changes are for the caller to save.
    struct Matching {
        LogSource source{LogSource::Lotw};
        QVector<LogEntry> records;
        qsizetype next{0};
        QVector<ContactChange> changes;
        QSet<QUuid> matched;
        ConfirmationReport report;
    };
    static bool match(LogbookStore& store, Matching& matching);

    // Keeps those of `records` that `report` says fit no contact or several,
    // from `next` on and up to LogbookStore::kBatch at a time, and drops the
    // others in case they were kept before. One that is there, hidden or not,
    // stays as it is. False when it is done or, with error(), when it failed.
    static bool keepUnmatched(LogbookStore& store, LogSource source, const QVector<LogEntry>& records,
                              const ConfirmationReport& report, qsizetype& next);
    // Those that the operator has not hidden, up to `most`.
    static UnmatchedConfirmations unmatched(LogbookStore& store, int most);
    // Of the kept ones after `after`, those to compare again, because a contact
    // with that callsign was logged or changed since. It looks at up to
    // LogbookStore::kBatch of them, hidden ones too, and gives those of one
    // service. applyConfirmations() then takes off the list what fits.
    struct Again {
        LogSource source{LogSource::Lotw};
        QVector<LogEntry> records;
        qint64 last{0}; // Go on after this one. 0 when there are no more.
    };
    static Again compareAgain(LogbookStore& store, qint64 after);
    static bool hideUnmatched(LogbookStore& store, qint64 id, bool hidden);

    // Every country, US state and CQ zone that was worked and is not confirmed
    // by LoTW or a card, as awards() counts them. A state or zone that comes with a contact for another
    // one is left out. Those with the most contacts are first.
    static QVector<CardToAsk> whoToAsk(LogbookStore& store);

    // Marks a card as requested. It sends nothing.
    static ContactChange asking(const LogContact& contact);
    // Name, callsign and address, one to a line.
    static QString address(const LogContact& contact);
    static bool hasAddress(const LogContact& contact);
};

} // namespace NereusSDR
