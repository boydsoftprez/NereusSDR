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
// There is no window in it, so a Core uses it as it is.
NEREUS_CORE_EXPORT void applyConfirmations(LogbookWorker* log, const ApplyChanges& apply, LogSource source,
                                           const QVector<LogEntry>& records, QObject* context,
                                           std::function<void(ConfirmationReport)> done);
// On the program that owns the log.
NEREUS_CORE_EXPORT void applyConfirmations(LogbookService* service, LogSource source, const QVector<LogEntry>& records,
                                           QObject* context, std::function<void(ConfirmationReport)> done);

// A contact to ask for a card, because nothing like it is confirmed.
struct CardToAsk {
    enum class For { Country, State, Zone };
    For what{For::Country};
    QString name;       // "Japan", "Ohio" or "25".
    LogContact contact; // The one that was asked already, or the latest.
    int contacts{0};    // How many there are of that country, state or zone.
    bool asked{false};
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

    // Every country, US state and CQ zone that was worked and is not confirmed
    // by LoTW or a card. A state or zone that comes with a contact for another
    // one is left out. Those with the most contacts are first.
    static QVector<CardToAsk> whoToAsk(LogbookStore& store);

    // Marks a card as requested. It sends nothing.
    static ContactChange asking(const LogContact& contact);
    // Name, callsign and address, one to a line.
    static QString address(const LogContact& contact);
    static bool hasAddress(const LogContact& contact);
};

} // namespace NereusSDR
