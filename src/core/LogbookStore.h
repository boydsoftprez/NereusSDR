// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original SQLite storage for desktop contacts.
#pragma once
#include "core/NereusCoreExport.h"

#include "core/logbook/Awards.h"
#include "core/logbook/LogTypes.h"
#include "models/LogEntry.h"
#include <QSqlDatabase>
#include <QHash>
#include <QJsonObject>
#include <QSet>

#include <functional>
#include <memory>
#include <optional>

class QThread;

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

    LogbookStore();
    ~LogbookStore();
    Q_DISABLE_COPY_MOVE(LogbookStore)

    static QString defaultPath();
    static QString corePath(const QString& settingsPath);
    static QString replicaPath(const QByteArray& identity);
    // After another file was put at `path`: what was wrong with the one before.
    static void forgetTrouble(const QString& path);
    static bool isReplica(const QString& path);
    // A log with a worker is kept on that worker's thread. The worker says so
    // before it opens the log and until it has closed it. Elsewhere the log is
    // then never upgraded, cannot be opened while the worker opens it, and
    // apply(ChangeSet) and page(LogFilter) must not be called.
    static void keepOn(const QString& path, const QThread* thread);
    static void keeperHasOpened(const QString& path, const QThread* thread);
    static void letGo(const QString& path, const QThread* thread);
    static bool isKeptElsewhere(const QString& path);
    // Version 1 of the exchange with a Core, which carries new contacts only.
    bool request(QJsonObject& packet);
    bool exchange(const QJsonObject& packet, QJsonObject& reply, const QString& destination = {},
                  const LogDevice& device = {});
    bool acknowledge(const QJsonObject& packet, const QJsonObject& reply, int& added);
    static constexpr int kBatch = 64;
    static constexpr qsizetype kLargestContact = 144 * 1024; // Bytes of its record.
    // The history titles of what came from Wavelog when a contact was first
    // matched with one there, or brought back into the log. An undo of them
    // leaves Wavelog as it is.
    static constexpr auto kFilledFromWavelog = "Filled in from Wavelog";
    static constexpr auto kBroughtFromWavelog = "Brought in from Wavelog again";
    bool open(const QString& path);
    QString error() const { return m_error; }
    // The log could not be upgraded and is still in use as it was. Contacts
    // can be read and added, and the next upgrade carries them over.
    bool readAndAddOnly() const { return m_db.isOpen() && !m_notice.isEmpty() && !m_damaged; }
    // The file is damaged. What can still be read is read and exported, and
    // every write is refused with upgradeNotice().
    bool damaged() const { return m_damaged; }
    // Reads the whole file for damage. False when it is damaged, and from then
    // on nothing in this process writes to it. For the worker, as it opens.
    bool checkForDamage();
    // Copies the log to a new file and checks the copy. Returns how many
    // contacts it has outside Deleted, or nothing when no good copy was made.
    std::optional<qint64> copyTo(const QString& copyPath);
    // The changes that would leave this log with the contacts of a copy, each
    // as it is there. `leftOut` counts those of the copy that have no callsign
    // or no time, which cannot be put in a log.
    bool differencesFrom(const QString& copyPath, QVector<ContactChange>& changes, int& leftOut);
    // Why, in words for the operator. Empty when there is nothing to say.
    QString upgradeNotice() const { return m_notice; }
    // Passed to LogbookSchema::upgrade by every open. Setting it, or clearing
    // it, also forgets earlier failures.
    static void setUpgradeFaultForTest(std::function<bool(int step)> fault);
    // Milliseconds, for the wait before a failed upgrade is tried again.
    static void setUpgradeClockForTest(std::function<qint64()> now);
    enum class SaveResult { Saved, Similar, Identical, Error };
    SaveResult saveContact(const LogEntry& entry, bool allowSimilar = false,
                           const QString& destination = {}, qint64* savedId = nullptr);
    struct PendingUpload {
        int count = 0;
        qint64 id = 0;
        QString adif;
    };
    // How many contacts wait for Wavelog at `destination` and the first of them
    // that was logged after `afterId`. ServiceQueue says what may be sent.
    bool nextUpload(const QString& destination, PendingUpload& pending, qint64 afterId = 0);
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
    // At most `most` rows, oldest first. Below 0 means all.
    bool historySince(qint64 id, QVector<HistoryRow>& rows, int most = -1);
    // The contacts in the log or, with `deleted`, only those in Deleted.
    bool page(const QString& call, int offset, int limit, QVector<Contact>& rows, int& total, bool deleted = false);

    // Every change to a contact is made here or by the version 1 functions
    // above, which write in the same way: the contact, its history and its
    // place in the upload queue together, or nothing. New contacts are queued
    // for `destination`, as saveContact does.
    ApplyResult apply(const ChangeSet& set, const QString& destination = {});
    // Reverses a whole group as a new group named by `opId`, which can itself
    // be undone.
    ApplyResult undo(const QUuid& groupId, const QUuid& opId, const LogDevice& device);
    // Oldest first. A limit below 0 means all.
    QVector<LogChange> changesSince(qint64 seq, int limit);
    // Empty for a contact that has not changed since the log was upgraded.
    QVector<LogChange> historyOf(const QUuid& uid);
    // Newest first.
    QVector<LogGroup> groups(int offset, int limit);
    std::optional<LogContact> contact(const QUuid& uid);
    qint64 headSeq();
    // Whether undoing this group, which came from Wavelog, changes Wavelog too:
    // taking back a correction does, taking back what was brought in does not.
    bool undoReachesWavelog(const QUuid& groupId);
    // Whether the set with this name is already in the log.
    bool hasApplied(const QUuid& opId);
    // Every contact a group has changed.
    QSet<QUuid> contactsIn(const QUuid& groupId);

    // For sharing this log with a device. The book identity stays with the log
    // for its life. Empty, with error(), when it cannot be read, and while the
    // log needs another one and cannot get it.
    QString book();
    // For a log that is not what the devices copied from, as an older file put in
    // its place: they see another log and copy it again. While that cannot be
    // saved nothing else is either, and each write tries it first.
    bool startNewBook();
    bool needsNewBook() const { return m_newBookDue; }
    // This open made it out of a log of the first version.
    bool wasUpgraded() const { return m_upgraded; }
    // Contacts outside Deleted, and those waiting to be sent to `destination`.
    struct Counts {
        qint64 contacts = 0;
        int waiting = 0;
    };
    Counts counts(const QString& destination);
    // Every contact in the order it was added, those in Deleted too, for a
    // whole copy of the log. Empty in a log that could not be upgraded.
    struct CopyRow {
        qint64 number = 0;
        QUuid uid;
        qint64 rev = 0;
        QDateTime deletedAt;
        QByteArray adif;
    };
    QVector<CopyRow> rowsToCopy(qint64 afterNumber, int limit);

    // A device's copy of the Core's log. Every contact here is as the Core has
    // it, with what is still to be sent done on top of that. What is changed
    // here is put in the outbox in the same write, and stays there until the
    // Core has answered and its history has come back.
    //
    // Whether the log has to be copied whole before changes can be exchanged.
    bool needsCopy();
    // Changes to contacts that the Core has not confirmed. An undo is one.
    int waitingForCore();
    // Says that what is in the outbox now was changed without a connection.
    bool markOffline();
    // The next logbook.exchange.v2 request, with up to `mostChanges` changes.
    bool exchangeRequest(QJsonObject& request, int mostChanges);
    struct Received {
        bool ok = false;
        bool needsCopy = false; // Changes were missed, or this is another log.
        bool failed = false;    // The Core could not save something. Try again.
        QStringList notices;    // What the Core did not do, for the operator.
    };
    // Takes in the reply to such a request: all of it, or nothing.
    Received receive(const QJsonObject& request, const QJsonObject& reply);
    // Lets go of one change that can never be sent, as if the Core refused it.
    Received refuse(const QString& opId, const QString& reason);
    // A whole copy of the log. The pages go into a file of their own, and
    // replace what is here in one write when the last one is in.
    bool startCopy();
    bool addToCopy(const QJsonObject& page);
    bool useCopy(QStringList& notices);
    void dropCopy();
    // Contacts that were in this copy and are not in the log it was replaced
    // with, neither there nor in Deleted, for the operator to say whether they
    // are to be added. As new contacts, each with the identity it had.
    QVector<ContactChange> onlyHere();
    int onlyHereCount();
    // They are not asked about any more or, to undo that, are again.
    bool leaveOut(const QVector<QUuid>& contacts, bool out);

    // Names as the history and the exchange with devices spell them.
    static QString nameOf(LogAction action);
    static QString nameOf(LogSource source);
    static QString nameOf(QuestionKind kind);
    static std::optional<LogAction> actionNamed(const QString& name);
    static LogSource sourceNamed(const QString& name); // The operator, when it is not known.
    static std::optional<QuestionKind> questionNamed(const QString& name);
    // What a record says, by ADIF name, and a record made from that.
    static QMap<QString, QString> fieldsIn(const QByteArray& record);
    static QByteArray recordFrom(const QMap<QString, QString>& fields);

    // Questions about the log. Where one could not be answered the result is
    // empty and error() says why. In a log that could not be upgraded only
    // `text` can be asked for.
    LogPage page(const LogFilter& filter, const LogSort& sort, qint64 offset, int limit); // Below 0 means all.
    LogTotals totals(const LogFilter& filter = {}); // Counted by awards().
    // For awards(): the contacts that count, added up by what they count for,
    // band and mode group.
    struct AwardGroup {
        QString entry; // As AwardSql has it.
        QString band, modeGroup;
        int contacts{0}, confirmed{0};
    };
    QVector<AwardGroup> awardGroups(Award award, const LogFilter& filter = {});
    // For the statistics: how many contacts, and how many of them confirmed as
    // `filter` means it, there are of each of these things, or of each
    // combination of several. What a contact does not have is an empty text.
    // Grid and MyGrid, the operator's own in that contact, are up to 6
    // characters. In the order of the first, then of the second and so on.
    // False when it could not be read.
    enum class CountBy { Hour, Day, Band, ModeGroup, Country, Grid, MyGrid };
    struct Counted {
        QStringList values;
        qint64 contacts{0}, confirmed{0};
        QUuid latest; // The newest of them.
        qint64 latestAt{0};
    };
    bool countBy(const LogFilter& filter, const QVector<CountBy>& by, QVector<Counted>& out);
    qint64 stations(const LogFilter& filter); // Different callsigns.
    // For the map: the contacts added up by place and band. Where that is more
    // than `mostPlaces` places, by 4 character squares.
    static constexpr int kMostPlaces = 20000;
    LogPlaces places(const LogFilter& filter, int mostPlaces = kMostPlaces);
    // The newest contacts of these places, named as in LogPlace::at.
    QVector<LogContact> contactsAt(const LogFilter& filter, const QStringList& places, int gridLength, int limit);
    // Only who is on that page, in its order.
    QVector<QUuid> identities(const LogFilter& filter, const LogSort& sort, qint64 offset, int limit);
    // Fills in one part of the counts, from part 0 up, so that other work can
    // be done in between. False after the last one, or when it could not be
    // read. There are none in a log that could not be upgraded.
    bool choices(const LogFilter& filter, int part, LogChoices& out);
    // Whether a contact from a file is in the log or in Deleted already, or
    // looks like one in the log. `uid` is LogbookSchema::identityFor() of its
    // LogEntry::toAdifRecord().
    enum class Known { New, Identical, Similar, CannotTell };
    Known isKnown(const QUuid& uid, const QByteArray& record, const LogEntry& entry);
    // `now` is when the contact would be made. A dupe is the same callsign,
    // band and mode group in the 24 hours before it or in the named contest.
    // With a `state` of the United States, needQsl also says that no contact
    // with that state is confirmed. With `contestFrom` only the contest's own
    // contacts since then make a dupe.
    WorkedStatus worked(const QString& call, const QString& band, const QString& modeGroup, const QDateTime& now,
                        const QString& contestId, const QString& state = {}, const QDateTime& contestFrom = {});
    // What this contact is the first of, as LogFilter::first names it: its
    // country, or else its state, or else its country on its band.
    QString firstOf(const QUuid& uid);
    // The bands and mode groups the country has been worked on.
    QVector<WorkedOn> workedOn(const QString& country);
    // Newest first.
    QVector<LogContact> earlierWith(const QString& call, int limit);
    // Oldest first.
    QVector<LogQuestion> openQuestions();
    // One open question, or those of one kind. There can be thousands about
    // changes on both sides, so nobody reads all of them for one contact.
    std::optional<LogQuestion> openQuestion(const QUuid& id);
    std::optional<LogQuestion> changeQuestionAbout(const QUuid& contact); // The kind BothChanged.
    QVector<LogQuestion> openQuestions(QuestionKind kind);
    int openQuestionCount();
    // Asks a question or, with an answer, closes it. One that is already open
    // for the same contacts is not asked twice: it keeps its id and takes these
    // details and this answer. A closed question stays closed.
    bool saveQuestion(const LogQuestion& question);
    // Answers whether two contacts are the same one: "keepOne" fills what is
    // blank in the first from the second, which goes to Deleted, and "keepBoth"
    // leaves them. Either is a group named by `opId`. Undoing it opens the
    // question again.
    ApplyResult answerQuestion(const QUuid& id, const QString& choice, const QUuid& opId, const LogDevice& device);
    // Puts the title of `set` in the history of its contacts and changes
    // nothing. The same `opId` writes it once.
    ApplyResult note(const ChangeSet& set);

    // Station locations hold id, rev, name, callsign, grid, watts, antenna,
    // park and summit. Views and alerts hold id, rev and whatever else they
    // were saved with. Saving replaces the row with that id, and the log counts
    // its `rev` up by itself.
    QVector<QJsonObject> locations();
    bool saveLocation(const QJsonObject& location);
    bool removeLocation(const QString& id);
    // How many contacts outside Deleted were logged from each, by its id.
    QHash<QString, qint64> contactsByLocation();
    QVector<QJsonObject> views();
    bool saveView(const QJsonObject& view);
    bool removeView(const QString& id);
    QVector<QJsonObject> alerts();
    bool saveAlert(const QJsonObject& alert);
    bool removeAlert(const QString& id);
    // How SQLite would find the total and the rows of a page.
    // How much was read, to show that work does not grow faster than the log.
    qint64 questionsReadForTest() const { return m_questionsRead; }
    qint64 queriesForTest() const { return m_queries; }
    QStringList queryPlanForTest(const LogFilter& filter, const LogSort& sort = {});

private:
    // Their tables are in this file.
    friend class ServiceQueue;
    friend struct LogbookCounts;
    friend class LogChecks;
    friend class Confirmations;
    friend class ServiceLog;
    friend class EqslLog;
    friend class QrzComparison;
    friend class LotwLog;
    friend class ContestBook;
    friend class ActivationBook;
    struct Stored;  // A contact as the file holds it.
    struct Writing; // One change set on its way into the file.
    struct Match;   // What the log already holds of a new contact.
    ApplyResult write(const ChangeSet& set, const QString& destination,
                      const std::function<bool(Writing&, ApplyResult&)>& changes);
    bool startWriting(Writing& writing);
    bool finishWriting(Writing& writing);
    bool commit(bool adding);
    bool applyChange(Writing& writing, const ContactChange& change, ApplyResult& result);
    // With `only`, for those contacts and without asking whether it may be undone.
    bool undoGroup(Writing& writing, ApplyResult& result, const QSet<QUuid>* only = nullptr);
    // After `group` was undone: opens the question it answered, or closes it
    // again when what was undone is itself an undo.
    bool turnAnswer(const QString& group);
    bool askIfSame(const Writing& writing, qint64 newId);
    // `id` is the new row, or 0 when the contact was already there.
    bool addContact(Writing& writing, const QUuid& uid, const QByteArray& record, const LogEntry& entry, bool live,
                    qint64& id);
    bool changeContact(Writing& writing, const Stored& before, bool deleted, const QMap<QString, QString>& fields,
                       const QString& title, ApplyResult* checked);
    // Has a changed contact that Wavelog has, or may have, changed there too.
    bool queueForWavelog(const Writing& writing, const QUuid& uid, bool deleted);
    // For an undo: which contacts were brought in from Wavelog, or had their
    // blanks filled from there. Taking that back is no change of Wavelog's.
    bool findBroughtIn(Writing& writing, const QString& group);
    bool leaveAtWavelog(const QUuid& uid, bool deleted);
    QVector<LogQuestion> readQuestions(const QString& rest, const QVariantList& values = {});
    bool addHistory(Writing& writing, const QUuid& uid, qint64 rev, LogAction action, const QJsonObject& fields,
                    const QString& title);
    bool load(const QUuid& uid, std::optional<Stored>& stored);
    bool changedElsewhere(const Stored& stored, const ContactChange& change, const QString& deviceId, bool& changed);
    bool isUndone(const QString& group, bool& undone);
    // The contacts a later change stops this group being undone for.
    bool laterChanges(const QString& group, QVector<QUuid>& blocking, QString& reason);
    bool findMatch(const QUuid& uid, const QByteArray& record, const LogEntry& entry, Match& match);
    QVector<LogChange> readChanges(const QString& filter, const QVariantList& values);
    // Whether the file has deleted contacts and a history. Another program may
    // have upgraded it since it was opened.
    bool hasHistory();
    bool failDatabase(const QSqlError& error, bool adding = true);
    bool ask(QSqlQuery& query, const QString& sql, const QVariantList& values = {});
    // Starts a write that is not of contacts. Refused in a log without the tables.
    bool beginRows();
    QVector<LogContact> readContacts(const QString& rest, const QVariantList& values);
    // The contacts of a log that could not be upgraded, newest first.
    QVector<LogContact> plainContacts(const LogFilter& filter);
    QVector<QJsonObject> readRows(const QString& table);
    bool saveRow(const QString& table, const QJsonObject& row);
    bool removeRow(const QString& table, const QString& id);
    bool insertContacts(const QVector<LogEntry>& contacts, ImportResult& result, bool allowSimilar,
                        const QString& destination = {}, qint64* savedId = nullptr);
    // Starts a write. Another program or window may have upgraded the file
    // since it was opened, so each write learns the layout again.
    bool begin();
    bool openFile(const QString& path);
    bool upgradeIfDue(const QString& path);
    void assertThread() const;
    // True, with the reason as error(), when nothing may be written.
    bool refusedAsDamaged();
    struct ReadableContact {
        Contact contact;
        QByteArray adif;
        QUuid uid;
        qint64 rev{1};
    };
    // Reads a damaged log one contact at a time, newest first, leaving out
    // what cannot be read.
    QVector<ReadableContact> readableContacts();
    bool bookAndLastId(QString& book, qint64& lastId);
    bool ensureQueue();
    bool hasOlderQueue(bool& there);
    bool moveOlderQueue();
    bool takeOlderQueue(); // The same, in a transaction of its own.
    bool runs(const QString& sql);
    bool configureReplica();
    std::optional<QString> meta(const char* key);
    bool setMeta(const char* key, const QString& value);
    // Remembers how the Core has a contact, before its first change here.
    // `before` is null for a new one.
    bool keepBase(const Writing& writing, const QUuid& uid, const Stored* before);
    bool queue(Writing& writing, ContactChange change, bool live, const QByteArray& record);
    bool sendQueued(Writing& writing);
    struct Queued;
    bool addToOutbox(const ChangeSet& set, const QVector<Queued>& queued, qint64 at);
    bool removeFromOutbox(const QVector<qint64>& rows);
    // Puts a contact in the log as the Core has it, whatever is here.
    bool putContact(Writing& writing, const QUuid& uid, qint64 rev, const QVariant& deletedAt, const QByteArray& record);
    bool backToCore(Writing& writing, const QUuid& uid);
    bool addReceived(Writing& writing, const LogChange& change, bool& missing);
    bool changeAgain(Writing& writing, const QSet<QUuid>& uids);
    bool putInPlace(const Writing& writing, const QUuid& uid, qint64& id);
    bool startReceiving(Writing& writing);
    bool keepOnlyHere(const QString& which, const QVariantList& values);
    bool settle(Writing& writing, const QJsonArray& results, bool complete, QSet<QUuid>& touched, Received& out);
    bool finishReceiving(Writing& writing);
    bool useOnlyCoreIdentities(const QJsonArray& rows);
    bool sentByVersion1(const QJsonArray& rows);
    bool writeBatch(const QJsonArray& rows, const QString& destination, const LogDevice& device, int& added);
    bool readBatch(bool outbox, qint64 after, QJsonArray& rows);
    bool m_replica = false;
    bool fail(const QString& reason);
    QSqlDatabase m_db;
    int m_schema = 0;
    QString m_error;
    qint64 m_questionsRead{0};
    qint64 m_queries{0};
    // awardGroups() of the whole log for the awards that several panels count at
    // once, and what the database was at then.
    QHash<Award, QVector<AwardGroup>> m_groups;
    QString m_groupsAt;
    QString nowAt() const;
    QString m_notice;
    QString m_key; // The file, as failed upgrades and damage are remembered.
    QString m_place; // The file, as the thread it is kept on is remembered.
    bool m_damaged = false;
    bool m_newBookDue = false;
    bool m_upgraded = false;
    struct Incoming;
    std::unique_ptr<Incoming> m_incoming;
};
} // namespace NereusSDR
