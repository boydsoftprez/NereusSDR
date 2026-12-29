// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original SQLite storage for desktop contacts.
#include "LogbookStore.h"
#include "AdifLog.h"
#include "AppSettings.h"
#include "LogCategories.h"
#include "logbook/Awards.h"
#include "logbook/ContactFields.h"
#include "logbook/LogbookSchema.h"
#include "logbook/LogbookWire.h"
#include "logbook/MapGeometry.h"
#include "wavelog/WavelogLinks.h"
#include <QJsonArray>
#include <QJsonDocument>

#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QLoggingCategory>
#include <QMutex>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QSet>
#include <QThread>
#include <QTimeZone>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <limits>
#include <utility>

namespace NereusSDR {
namespace {
constexpr int kDiskFull = 13; // SQLite's own number.
constexpr auto kNoRoomToAdd = "There is no room to save. The contact is not logged.";
constexpr auto kNoRoomToChange = "There is no room to save. Nothing was changed.";
constexpr auto kIncomplete = "A contact needs a callsign and a valid date and time.";
constexpr auto kTooLarge = "This contact is too large to save.";
constexpr auto kAlreadyUndone = "This was already undone.";
constexpr auto kNothingToUndo = "There is nothing to undo.";
constexpr auto kRestoredByEdit = "Put back in the log with this change, which was made before the delete was known";
constexpr auto kDeleteNotMade = "Kept in the log. Another device had changed it before this delete arrived";
// A history entry that says why nothing changed. It is never undone and never
// stops an undo.
constexpr auto kIsNote = "(kind='edit' AND fields='{}')";
// A question that is still for the operator to answer. Whether two contacts are
// the same does not matter while one of them is in Deleted.
constexpr auto kIsOpen =
    "(q.answer IS NULL AND NOT (q.kind='same-contact' AND EXISTS(SELECT 1 FROM json_each(q.contacts) j "
    "JOIN contacts t ON t.uid=j.value WHERE t.deleted_at IS NOT NULL)))";

// On a device, what is numbered above this is its own, and gives way when the
// same comes back from the Core with the Core's number.
constexpr qint64 kOwnNumbers = qint64(1) << 40;
constexpr auto kIsOwn = "seq>1099511627776";
static_assert(kOwnNumbers == 1099511627776);
constexpr auto kCoreSeq = "core_seq"; // The last of the Core's changes that a copy has.
// What is sent at once: less than LogbookWire takes, as the history that comes
// back says more than the change did.
constexpr int kLargestSet = 128 * 1024;
constexpr int kLargestOne = 240 * 1024;
constexpr int kLargestSend = 176 * 1024;

QString text(const QUuid& uid) { return uid.toString(QUuid::WithoutBraces); }
QVariant textOrNull(const QUuid& uid) { return uid.isNull() ? QVariant() : QVariant(text(uid)); }
QVariant textOrNull(const QString& value) { return value.isEmpty() ? QVariant() : QVariant(value); }

struct KindName {
    QuestionKind kind;
    const char* name;
};
constexpr KindName kKinds[] = {{QuestionKind::SameContact, "same-contact"},
                               {QuestionKind::BothChanged, "both-changed"},
                               {QuestionKind::GoneFromWavelog, "gone-from-wavelog"}};

QString nameOf(QuestionKind kind)
{
    for (const KindName& known : kKinds) {
        if (known.kind == kind) { return QString::fromLatin1(known.name); }
    }
    return {};
}

struct ActionName {
    LogAction action;
    const char* name;
};
constexpr ActionName kActions[] = {
    {LogAction::Add, "add"}, {LogAction::Edit, "edit"}, {LogAction::Delete, "delete"}, {LogAction::Restore, "restore"}};
struct SourceName {
    LogSource source;
    const char* name;
};
constexpr SourceName kSources[] = {
    {LogSource::Operator, "operator"}, {LogSource::OldDevice, "old-device"}, {LogSource::Wavelog, "wavelog"},
    {LogSource::QrzLogbook, "qrz"}, {LogSource::Eqsl, "eqsl"}, {LogSource::Lotw, "lotw"},
    {LogSource::Wsjtx, "wsjtx"}, {LogSource::Import, "import"}, {LogSource::Backup, "backup"}};

QString nameOf(LogAction action)
{
    for (const ActionName& known : kActions) {
        if (known.action == action) { return QString::fromLatin1(known.name); }
    }
    return {};
}
LogAction actionOf(const QString& name)
{
    for (const ActionName& known : kActions) {
        if (name == QLatin1StringView(known.name)) { return known.action; }
    }
    return LogAction::Edit;
}
QString nameOf(LogSource source)
{
    for (const SourceName& known : kSources) {
        if (known.source == source) { return QString::fromLatin1(known.name); }
    }
    return {};
}
LogSource sourceOf(const QString& name)
{
    for (const SourceName& known : kSources) {
        if (name == QLatin1StringView(known.name)) { return known.source; }
    }
    return LogSource::Operator;
}

// One field of a stored ADIF record, by position, so that a change to it can
// leave every other byte alone.
struct RecordField {
    QString name; // Upper case.
    qsizetype start{0};
    qsizetype valueStart{0};
    qsizetype end{0};
};

// Finds the same fields AdifLog::parse does. `eor` is where the record ends.
QVector<RecordField> recordFields(const QByteArray& record, qsizetype& eor)
{
    QVector<RecordField> out;
    eor = record.size();
    qsizetype pos = 0;
    while (pos < record.size()) {
        const qsizetype open = record.indexOf('<', pos);
        const qsizetype close = open < 0 ? -1 : record.indexOf('>', open);
        if (close < 0) { break; }
        const QByteArray tag = record.mid(open + 1, close - open - 1);
        pos = close + 1;
        if (tag.compare("EOR", Qt::CaseInsensitive) == 0) {
            eor = open;
            break;
        }
        if (tag.compare("EOH", Qt::CaseInsensitive) == 0) {
            out.clear();
            continue;
        }
        const QList<QByteArray> parts = tag.split(':');
        bool ok = false;
        const int length = parts.size() < 2 ? -1 : parts.at(1).toInt(&ok);
        if (!ok || length < 0 || length > record.size() - pos) { continue; }
        out.append({QString::fromLatin1(parts.at(0)).toUpper(), open, pos, pos + length});
        pos += length;
    }
    return out;
}

QString valueOf(const QByteArray& record, const RecordField& field)
{
    const QByteArray raw = record.mid(field.valueStart, field.end - field.valueStart);
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString value = utf8.decode(raw);
    return utf8.hasError() ? QString::fromLatin1(raw) : value;
}

QByteArray newField(const QString& name, const QString& value)
{
    const QByteArray bytes = value.toUtf8();
    return "<" + name.toLatin1() + ":" + QByteArray::number(bytes.size()) + ">" + bytes + " ";
}

// Changes one field and nothing else. Returns the value it had.
QString setField(QByteArray& record, const QString& name, const QString& value)
{
    qsizetype eor = 0;
    QVector<RecordField> same = recordFields(record, eor);
    same.removeIf([&name](const RecordField& field) { return field.name != name; });
    if (same.isEmpty()) {
        if (!value.isEmpty()) { record.insert(eor, newField(name, value)); }
        return {};
    }
    // ADIF allows a name once. Where a record repeats it, the last one counts.
    const RecordField field = same.takeLast();
    const QString before = valueOf(record, field);
    if (before == value) { return before; }
    if (value.isEmpty()) {
        const bool spaced = field.end < record.size() && record.at(field.end) == ' ';
        record.remove(field.start, field.end - field.start + (spaced ? 1 : 0));
    } else {
        const QByteArray bytes = value.toUtf8();
        QList<QByteArray> tag = record.mid(field.start + 1, field.valueStart - field.start - 2).split(':');
        tag[1] = QByteArray::number(bytes.size());
        record.replace(field.start, field.end - field.start, "<" + tag.join(':') + ">" + bytes);
    }
    for (auto it = same.crbegin(); it != same.crend(); ++it) { record.remove(it->start, it->end - it->start); }
    return before;
}

bool isFieldName(const QString& name)
{
    static const QRegularExpression legal(QStringLiteral("^[!-~]([ -~]*[!-~])?$"));
    static const QRegularExpression reserved(QStringLiteral("[<>:,{}]"));
    return legal.match(name).hasMatch() && !reserved.match(name).hasMatch() && name != u"EOR" && name != u"EOH";
}

// A name that a stored record can carry and be read back with.
bool isStoredName(const QString& name)
{
    return !name.trimmed().isEmpty() && !name.contains(u'<') && !name.contains(u'>') && !name.contains(u':')
        && name != u"EOR" && name != u"EOH";
}

// What a record says, by name.
QMap<QString, QString> fieldsOf(const QByteArray& record)
{
    QMap<QString, QString> out;
    qsizetype eor = 0;
    for (const RecordField& field : recordFields(record, eor)) { out.insert(field.name, valueOf(record, field)); }
    out.removeIf([](const auto& field) { return field.value().isEmpty(); });
    return out;
}

// A new contact's record: who and when first, the rest by name.
QByteArray recordOf(const QMap<QString, QString>& fields)
{
    static const QStringList first{"CALL", "QSO_DATE", "TIME_ON"};
    QByteArray record;
    for (const QString& name : first) {
        if (!fields.value(name).isEmpty()) { record += newField(name, fields.value(name)); }
    }
    for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
        if (!first.contains(it.key()) && !it.value().isEmpty()) { record += newField(it.key(), it.value()); }
    }
    return record + "<EOR>";
}

// The contact in a record, or nothing when it has no callsign or no time.
std::optional<LogEntry> completeEntry(const QByteArray& record)
{
    const auto parsed = AdifLog::parse(record);
    if (parsed.size() != 1 || !parsed.first().isValid() || !parsed.first().timeOn.isValid()) { return std::nullopt; }
    return parsed.first();
}

QString titleOfUndo(const QString& title)
{
    static const QString undid = QStringLiteral("Undid: ");
    static const QString redid = QStringLiteral("Redid: ");
    if (title.isEmpty()) { return QStringLiteral("Undid a change"); }
    if (title.startsWith(undid)) { return redid + title.mid(undid.size()); }
    return undid + (title.startsWith(redid) ? title.mid(redid.size()) : title);
}

struct Condition {
    QString sql;
    QVariantList values;
    void require(const QString& term, const QVariantList& with = {})
    {
        sql += (sql.isEmpty() ? "" : " AND ") + term;
        values += with;
    }
    void anyOf(const QString& column, const QStringList& wanted)
    {
        if (wanted.isEmpty()) { return; }
        QVariantList with;
        for (const QString& value : wanted) { with << value; }
        require(column + " IN (?" + QStringLiteral(",?").repeated(wanted.size() - 1) + ")", with);
    }
};

// The hour of a contact, and its grid square to 6 characters.
constexpr auto kHour = "CAST(strftime('%H',utc,'unixepoch') AS INTEGER)";
constexpr auto kSquare = "ifnull(substr(grid,1,6),'')";
// The square it was made from, as far as the contact itself says.
QString mySquareSql()
{
    return "ifnull(substr(upper(trim(" + LogbookSchema::recordField("MY_GRIDSQUARE") + ")),1,6),'')";
}

// What `confirmed` means together with the rest of a filter.
QString confirmedSql(const LogFilter& filter)
{
    const std::optional<Award> award = awardWithId(filter.award);
    return award ? AwardSql::confirmed(*award) : QStringLiteral("confirmed");
}

// The filter's values as the columns spell them.
QStringList spelled(const QStringList& values, const char* adifName)
{
    QStringList out;
    for (const QString& value : values) { out << ContactFields::normalized(QString::fromLatin1(adifName), value); }
    return out;
}

// The contacts that LogFilter::first asks for, as a JSON list. The database is
// asked once for the oldest contact of each part of each country, and the rest
// is quicker here. Of contacts at the same second the first in the log counts.
QString firstContacts(const QString& first, const QSqlDatabase& db)
{
    struct Oldest {
        qint64 id{0}, utc{0};
        bool before(const Oldest& other) const { return utc != other.utc ? utc < other.utc : id < other.id; }
    };
    const bool byCountry = first == u"country", byBand = first == u"band";
    if (!byCountry && !byBand && first != u"state") { return QStringLiteral("[]"); }
    // With min(utc), SQLite takes the id from that same row.
    QSqlQuery query(db);
    query.setForwardOnly(true);
    if (!query.exec("SELECT country," + (byCountry ? QStringLiteral("''") : byBand ? QStringLiteral("band") : AwardSql::state())
                    + ",id,min(utc) FROM contacts WHERE deleted_at IS NULL AND country<>'' GROUP BY 1,2")) {
        qCWarning(lcLogbook) << "logbook database:" << query.lastError().text();
    }
    QHash<QString, Oldest> countries, parts;
    const auto keep = [](QHash<QString, Oldest>& in, const QString& key, const Oldest& one) {
        const auto known = in.find(key);
        if (known == in.end()) {
            in.insert(key, one);
        } else if (one.before(*known)) {
            *known = one;
        }
    };
    while (query.next()) {
        if (query.value(3).isNull()) { continue; }
        const QString country = query.value(0).toString(), part = query.value(1).toString();
        const Oldest one{query.value(2).toLongLong(), query.value(3).toLongLong()};
        keep(countries, country, one);
        if (!part.isEmpty()) { keep(parts, byBand ? country + u'|' + part : part, one); }
    }
    QSet<qint64> ids;
    for (const Oldest& one : std::as_const(countries)) { ids.insert(one.id); }
    if (!byCountry) {
        QSet<qint64> others;
        for (const Oldest& one : std::as_const(parts)) {
            if (!ids.contains(one.id)) { others.insert(one.id); }
        }
        ids = others;
    }
    QJsonArray listed;
    for (const qint64 id : std::as_const(ids)) { listed.append(id); }
    return QString::fromUtf8(QJsonDocument(listed).toJson(QJsonDocument::Compact));
}

// The callsigns in the log with one of these WPX prefixes, or with any, as a
// JSON list. The rules for a prefix are more than the database can follow.
QString callsWithPrefix(const QStringList& prefixes, const QSqlDatabase& db)
{
    const QSet<QString> wanted(prefixes.cbegin(), prefixes.cend());
    QJsonArray calls;
    QSqlQuery query(db);
    query.setForwardOnly(true);
    if (!query.exec("SELECT DISTINCT callsign FROM contacts")) { qCWarning(lcLogbook) << "logbook database:" << query.lastError().text(); }
    while (query.next()) {
        const QString prefix = wpxPrefix(query.value(0).toString());
        if (wanted.isEmpty() ? !prefix.isEmpty() : wanted.contains(prefix)) { calls.append(query.value(0).toString()); }
    }
    return QString::fromUtf8(QJsonDocument(calls).toJson(QJsonDocument::Compact));
}

void requireAward(Condition& out, const LogFilter& filter, const QSqlDatabase& db)
{
    const std::optional<Award> award = awardWithId(filter.award);
    if (!award) {
        out.require("0");
        return;
    }
    if (*award == Award::Wpx) {
        out.require("callsign IN (SELECT value FROM json_each(?))", {callsWithPrefix(filter.awardEntries, db)});
        return;
    }
    const AwardSql::Source source = AwardSql::source(*award);
    Condition entry;
    entry.anyOf("(" + source.entry + ")", filter.awardEntries);
    if (filter.awardEntries.isEmpty()) { entry.require("(" + source.entry + ") IS NOT NULL"); }
    out.require(source.list.isEmpty() ? entry.sql : "EXISTS(SELECT 1 FROM json_each(" + source.list + ") WHERE " + entry.sql + ")",
                entry.values);
}

// The hour, distance and other details that the statistics open contacts by.
void requireFigure(Condition& out, const LogFilter& filter, const QSqlDatabase& db)
{
    const auto listed = [](const QJsonArray& values) {
        return QString::fromUtf8(QJsonDocument(values).toJson(QJsonDocument::Compact));
    };
    if (filter.hour >= 0) { out.require(QString::fromLatin1(kHour) + "=?", {filter.hour}); }
    if (!filter.contacts.isEmpty()) {
        QJsonArray uids;
        for (const QUuid& uid : filter.contacts) { uids.append(uid.toString(QUuid::WithoutBraces)); }
        out.require("uid IN (SELECT value FROM json_each(?))", {listed(uids)});
    }
    for (const QString& detail : filter.missing) {
        const auto noneOf = [&](const char* column, const QStringList& names) {
            const QString name = QString::fromLatin1(column);
            out.require("(" + name + " IS NULL OR " + name + " NOT IN (SELECT value FROM json_each(?)))",
                        {listed(QJsonArray::fromStringList(names))});
        };
        if (detail == u"band") {
            noneOf("band", ContactFields::bandNames());
        } else if (detail == u"modeGroup") {
            noneOf("mode_group", ContactFields::modeGroups());
        } else if (detail == u"country") {
            out.require("country IS NULL");
        } else {
            out.require("0");
        }
    }
    if (filter.distances.isEmpty()) { return; }
    // The database cannot work out a distance, so it is given the squares: of
    // each contact the other station's and the operator's own.
    const QString pair = QString::fromLatin1(kSquare) + "||'|'||" + mySquareSql();
    QStringList squares;
    QSqlQuery query(db);
    query.setForwardOnly(true);
    if (!query.exec("SELECT DISTINCT " + pair + " FROM contacts")) {
        qCWarning(lcLogbook) << "logbook database:" << query.lastError().text();
    }
    while (query.next()) { squares << query.value(0).toString(); }
    for (const LogDistance& distance : filter.distances) {
        QJsonArray in;
        for (const QString& square : std::as_const(squares)) {
            const qsizetype between = square.indexOf(u'|');
            if (distance.holds(square.left(between), square.mid(between + 1))) { in.append(square); }
        }
        out.require("(" + pair + ") IN (SELECT value FROM json_each(?))", {listed(in)});
    }
}

Condition conditionOf(const LogFilter& filter, const QSqlDatabase& db)
{
    Condition out;
    out.require(filter.deleted ? "deleted_at IS NOT NULL" : "deleted_at IS NULL");
    out.anyOf("band", spelled(filter.bands, "BAND"));
    QStringList groups;
    for (const QString& group : filter.modeGroups) { groups << group.trimmed().toUpper(); }
    out.anyOf("mode_group", groups);
    out.anyOf("country", filter.countries);
    out.anyOf("continent", spelled(filter.continents, "CONT"));
    out.anyOf("state", spelled(filter.states, "STATE"));
    out.anyOf("location_id", filter.locations);
    if (!filter.grids.isEmpty()) {
        QStringList squares;
        QVariantList ends;
        for (const QString& wanted : filter.grids) {
            // Letters 5, 6, 9 and 10 are stored small, also when only some are given.
            QString grid = wanted.trimmed().toUpper();
            for (const int at : {4, 5, 8, 9}) {
                if (at < grid.size()) { grid[at] = grid.at(at).toLower(); }
            }
            if (grid.isEmpty()) { continue; }
            QString end = grid;
            end.back() = QChar(end.back().unicode() + 1);
            squares << "(grid>=? AND grid<?)";
            ends << grid << end;
        }
        out.require(squares.isEmpty() ? "0" : "(" + squares.join(" OR ") + ")", ends);
    }
    if (filter.from.isValid()) { out.require("utc>=?", {filter.from.toSecsSinceEpoch()}); }
    if (filter.to.isValid()) { out.require("utc<=?", {filter.to.toSecsSinceEpoch()}); }
    const auto reference = [&out](const QString& value, const QString& term, int times) {
        const QString wanted = value.trimmed().toUpper();
        if (!wanted.isEmpty()) { out.require(term, QVariantList(times, wanted)); }
    };
    reference(filter.contestId, "contest_id=?", 1);
    // A contact can have several parks, as "US-0001,US-0002@US-WY". It is found
    // under each. The comparison with '' lets the index leave out the others.
    if (const QString park = filter.park.toUpper().remove(u' '); !park.isEmpty()) {
        QStringList either;
        for (const char* const column : {"park", "my_park"}) {
            either << QStringLiteral("(%1>'' AND (instr(','||replace(%1,' ','')||',',?)>0 "
                                     "OR instr(','||replace(%1,' ',''),?)>0))").arg(QLatin1StringView(column));
        }
        const QString whole = u',' + park + u',', withState = u',' + park + u'@';
        out.require("(" + either.join(" OR ") + ")", {whole, withState, whole, withState});
    }
    reference(filter.summit, "(summit=? OR my_summit=?)", 2);
    if (filter.confirmed >= 0) { out.require(confirmedSql(filter) + "=?", {filter.confirmed > 0 ? 1 : 0}); }
    if (!filter.award.isEmpty()) { requireAward(out, filter, db); }
    if (filter.needsYou) {
        out.require("uid IN (SELECT c.value FROM questions q,json_each(q.contacts) c WHERE " + QString::fromLatin1(kIsOpen) + ")");
    }
    if (!filter.first.isEmpty()) { out.require("id IN (SELECT value FROM json_each(?))", {firstContacts(filter.first, db)}); }
    // What LogChecks found in the contact as it is now.
    if (!filter.check.isEmpty()) {
        out.require("(uid,rev) IN (SELECT uid,rev FROM temp.check_findings WHERE rule=?)", {filter.check});
    }
    requireFigure(out, filter, db);
    // Last, so that it is asked only of what the rest leaves.
    for (const QString& word : LogbookSchema::searchable(filter.text).simplified().split(u' ', Qt::SkipEmptyParts)) {
        out.require("instr(search_text,?)>0", {word});
    }
    return out;
}

// Where a contact is, as LogPlace::at spells it. Empty when it is nowhere.
QString placeSql(int gridLength)
{
    return QStringLiteral("CASE WHEN grid GLOB '[A-R][A-R][0-9][0-9]*' THEN substr(grid,1,%1) "
                          "WHEN entity_prefix IS NOT NULL THEN '='||entity_prefix ELSE '' END").arg(gridLength);
}

// Only the names listed here reach the database.
QString orderOf(const LogSort& sort, bool deleted)
{
    static const QSet<QString> kColumns{
        "callsign", "freq_hz", "mode", "mode_group", "country", "continent", "state", "cq_zone", "itu_zone", "grid",
        "park", "my_park", "summit", "my_summit", "contest_id", "confirmed", "deleted_at"};
    const QString way = sort.descending ? " DESC" : " ASC";
    QString column = sort.column;
    if (column == "band") {
        // By wavelength, as 160m belongs beside 80m. The lowest band is first.
        column = "-CAST(band AS REAL)*CASE WHEN band LIKE '%cm' THEN 0.01 WHEN band LIKE '%mm' THEN 0.001 ELSE 1 END";
    } else if (!kColumns.contains(column)) {
        // Few contacts are deleted. The "+" has SQLite sort those, and not look
        // for them through the whole log in time order.
        return QString(deleted ? " ORDER BY +utc" : " ORDER BY utc") + way + ",id" + way;
    }
    return " ORDER BY " + column + way + (sort.descending ? "" : " NULLS LAST") + ",utc DESC,id DESC";
}

constexpr auto kContactColumns = "id,uid,rev,deleted_at,adif,callsign,utc,band,mode";

QString countSql(const Condition& where) { return "SELECT count(*) FROM contacts WHERE " + where.sql; }
QString rowsAfter(const Condition& where, const LogSort& sort, bool deleted)
{
    return where.sql + orderOf(sort, deleted) + " LIMIT ? OFFSET ?";
}

const QStringList& locationColumns()
{
    static const QStringList columns{"name", "callsign", "grid", "watts", "antenna", "park", "summit"};
    return columns;
}
// The log is opened every few seconds while a device is in step. A failed
// upgrade copies and checks the whole file, so it is not tried on every open.
constexpr qint64 kUpgradeRetryMs = 10 * 60 * 1000;
constexpr qint64 kNever = std::numeric_limits<qint64>::max();
struct UpgradeFailures {
    struct Failure {
        qint64 retryAt = 0;
        QString reason;
        bool damaged = false;
        int schema = 1; // The layout it was found in.
    };
    QMutex mutex;
    QHash<QString, Failure> byPath;
    std::function<bool(int)> faultForTest;
    std::function<qint64()> clockForTest;
    qint64 now() const
    {
        using namespace std::chrono;
        return clockForTest ? clockForTest()
                            : duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }
};
UpgradeFailures& upgradeFailures()
{
    static UpgradeFailures failures;
    return failures;
}

// The logs that have a worker, and its thread. More than one for a moment when
// one window takes over from another.
struct Keepers {
    struct Keeper {
        const QThread* thread = nullptr;
        bool opening = true;
    };
    QMutex mutex;
    QHash<QString, QVector<Keeper>> byPlace;
    // Null when the log is not kept, or is kept on this thread.
    const Keeper* elsewhere(const QString& place) const
    {
        const auto found = byPlace.constFind(place);
        if (found == byPlace.constEnd()) { return nullptr; }
        for (const Keeper& keeper : *found) {
            if (keeper.thread == QThread::currentThread()) { return nullptr; }
        }
        return &found->first();
    }
    void setOpening(const QString& place, const QThread* thread, bool opening)
    {
        const auto found = byPlace.find(place);
        if (found == byPlace.end()) { return; }
        for (Keeper& keeper : *found) {
            if (keeper.thread == thread) { keeper.opening = opening; }
        }
    }
};
Keepers& keepers()
{
    static Keepers all;
    return all;
}
bool isBeingOpenedElsewhere(const QString& place)
{
    Keepers& all = keepers();
    const QMutexLocker lock(&all.mutex);
    const Keepers::Keeper* keeper = all.elsewhere(place);
    return keeper && keeper->opening;
}
// The same for every spelling of the path, whether or not the file exists yet.
QString placeOf(const QString& path)
{
    const QFileInfo info(path);
    const QString folder = info.absoluteDir().canonicalPath();
    return folder.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : folder + u'/' + info.fileName();
}
constexpr auto kBeingOpened = "The logbook is being opened. Try again in a moment.";
} // namespace

struct LogbookStore::Stored {
    qint64 id{0};
    QUuid uid;
    qint64 rev{0};
    QVariant deletedAt;
    QByteArray record;
    LogEntry columns; // What the columns say, for a record that cannot be read.
    bool deleted() const { return !deletedAt.isNull(); }
};

struct LogbookStore::Queued {
    ContactChange change;
    bool live{false};
    QByteArray record; // Of a new contact, as it was logged.
};

struct LogbookStore::Incoming {
    ~Incoming()
    {
        const QString name = db.connectionName();
        db = {};
        QSqlDatabase::removeDatabase(name);
        for (const char* end : {"", "-journal", "-wal", "-shm"}) { QFile::remove(path + QLatin1StringView(end)); }
    }
    QString path;
    QSqlDatabase db;
    QString book;
    qint64 head{-1};
    qint64 last{0}; // The Core's number of the last contact.
    bool complete{false};
};

struct LogbookStore::Writing {
    Writing(const ChangeSet& changeSet, const QString& uploadTo, QSqlDatabase& db)
        : set(changeSet), destination(uploadTo), insert(db), history(db)
    {
        for (const ContactChange& change : set.changes) { adding = adding || change.action == LogAction::Add; }
    }
    ChangeSet set;
    QString destination;
    QSqlQuery insert;
    QSqlQuery history;
    qint64 at{QDateTime::currentSecsSinceEpoch()};
    qint64 seq{0};
    int written{0};
    bool adding{false};
    bool forCore{true}; // On a device: this is to be sent.
    QSet<QUuid> broughtIn; // By findBroughtIn().
    QVector<Queued> queued;
    // On a device, contacts keep their numbers while they are taken out and put
    // back, and new ones are numbered from here.
    qint64 nextId{0};
    QHash<QUuid, qint64> ids;
};

struct LogbookStore::Match {
    bool identical{false};
    bool similar{false};
    bool deleted{false}; // The identical contact is in Deleted.
    QUuid uid;
};

void LogbookStore::setUpgradeFaultForTest(std::function<bool(int step)> fault)
{
    UpgradeFailures& failures = upgradeFailures();
    const QMutexLocker lock(&failures.mutex);
    failures.byPath.clear();
    failures.faultForTest = std::move(fault);
}

void LogbookStore::setUpgradeClockForTest(std::function<qint64()> now)
{
    UpgradeFailures& failures = upgradeFailures();
    const QMutexLocker lock(&failures.mutex);
    failures.clockForTest = std::move(now);
}

QString LogbookStore::defaultPath()
{
    return corePath(AppSettings::instance().filePath());
}

QString LogbookStore::corePath(const QString& settingsPath)
{
    if (settingsPath.isEmpty()) { return {}; }
    return QFileInfo(settingsPath).absoluteDir().filePath("station-logbook.sqlite");
}

QString LogbookStore::replicaPath(const QByteArray& identity)
{
    // A window with a profile keeps its files in the profile.
    const QString profile = AppSettings::profileOverride();
    const QString root = AppSettings::isValidProfileName(profile)
        ? AppSettings::resolveConfigDir(profile)
        : QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (identity.size() != 32 || root.isEmpty()) { return {}; }
    return QDir(root).filePath("logbook-replicas/" + QString::fromLatin1(identity.toHex()) + ".sqlite");
}

bool LogbookStore::isReplica(const QString& path)
{
    return QFileInfo(path).fileName() != "station-logbook.sqlite"
        && QFileInfo(path).dir().dirName() == "logbook-replicas";
}

void LogbookStore::forgetTrouble(const QString& path)
{
    UpgradeFailures& failures = upgradeFailures();
    const QMutexLocker lock(&failures.mutex);
    failures.byPath.remove(QFileInfo(path).canonicalFilePath());
}

void LogbookStore::keepOn(const QString& path, const QThread* thread)
{
    Keepers& all = keepers();
    const QMutexLocker lock(&all.mutex);
    all.byPlace[placeOf(path)].append({thread, true});
}

void LogbookStore::keeperHasOpened(const QString& path, const QThread* thread)
{
    Keepers& all = keepers();
    const QMutexLocker lock(&all.mutex);
    all.setOpening(placeOf(path), thread, false);
}

void LogbookStore::letGo(const QString&, const QThread* thread)
{
    Keepers& all = keepers();
    const QMutexLocker lock(&all.mutex);
    // The folder may be gone, and with it the spelling the log was kept under.
    for (auto it = all.byPlace.begin(); it != all.byPlace.end();) {
        it->removeIf([thread](const Keepers::Keeper& keeper) { return keeper.thread == thread; });
        it = it->isEmpty() ? all.byPlace.erase(it) : std::next(it);
    }
}

bool LogbookStore::isKeptElsewhere(const QString& path)
{
    Keepers& all = keepers();
    const QMutexLocker lock(&all.mutex);
    return all.elsewhere(placeOf(path)) != nullptr;
}

void LogbookStore::assertThread() const
{
    Keepers& all = keepers();
    const QMutexLocker lock(&all.mutex);
    const bool wrong = all.elsewhere(m_place) != nullptr;
#ifdef NEREUS_BUILD_TESTS
    // Test builds are optimized, and Q_ASSERT is then left out.
    if (wrong) { qFatal("The logbook was used on a thread other than its worker's."); }
#endif
    Q_ASSERT(!wrong);
}

LogbookStore::LogbookStore() = default;

LogbookStore::~LogbookStore()
{
    m_incoming.reset();
    const QString name = m_db.connectionName();
    m_db = {};
    if (!name.isEmpty()) { QSqlDatabase::removeDatabase(name); }
}

bool LogbookStore::fail(const QString& reason)
{
    m_error = reason;
    return false;
}

bool LogbookStore::failDatabase(const QSqlError& error, bool adding)
{
    qCWarning(lcLogbook) << "logbook database:" << error.text();
    if ((error.nativeErrorCode().toInt() & 0xff) == kDiskFull) {
        return fail(QString::fromLatin1(adding ? kNoRoomToAdd : kNoRoomToChange));
    }
    return fail(LogbookSchema::plainReason(error));
}

bool LogbookStore::hasHistory()
{
    return !m_damaged && m_db.isOpen() && LogbookSchema::version(m_db) >= LogbookSchema::kVersion;
}

// QSqlDatabase::commit does not pass on SQLite's error number.
bool LogbookStore::commit(bool adding)
{
    QSqlQuery query(m_db);
    if (query.exec("COMMIT")) { return true; }
    failDatabase(query.lastError(), adding);
    m_db.rollback();
    return false;
}

bool LogbookStore::open(const QString& path)
{
    if (path.isEmpty() || m_db.isValid()) { return fail("Invalid logbook path or already open."); }
    if (openFile(path)) {
        // Of this connection only. LogChecks fills it. Without it nothing else
        // is lost, so this does not say that the log could not be opened.
        const QString error = m_error;
        runs("CREATE TEMP TABLE IF NOT EXISTS check_findings(rule TEXT NOT NULL,uid TEXT NOT NULL,rev INTEGER NOT NULL,"
             "PRIMARY KEY(rule,uid)) WITHOUT ROWID");
        m_error = error;
        return true;
    }
    // Nothing can be asked of a log that did not open, and each answer says why.
    m_db.close();
    m_notice = m_error;
    return false;
}

bool LogbookStore::openFile(const QString& path)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) { return fail("Cannot create logbook directory."); }
    m_place = placeOf(path);
    if (isBeingOpenedElsewhere(m_place)) { return fail(QString::fromLatin1(kBeingOpened)); }
    m_db = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
    m_replica = isReplica(path);
    m_db.setDatabaseName(path);
    m_groups.clear();
    m_groupsAt.clear();
    m_db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=%1").arg(LogbookSchema::kBusyWaitMs));
    if (!m_db.open()) { return failDatabase(m_db.lastError(), false); }
    // On a Mac only this puts a saved contact on the disk itself, and not in the
    // drive's own memory, which is lost with the power. Elsewhere it does nothing.
    if (!runs("PRAGMA fullfsync=ON")) { return false; }
    m_schema = LogbookSchema::version(m_db);
    if (m_schema == 0) {
        // Another window may be making the same new log, so look again inside.
        if (!begin()) { return false; }
        if (m_schema == 0) {
            QString reason;
            if (!LogbookSchema::create(m_db, m_replica, &reason)) {
                m_db.rollback();
                return fail(reason);
            }
            m_schema = LogbookSchema::kVersion;
        }
        if (!m_db.commit()) {
            failDatabase(m_db.lastError(), false);
            m_db.rollback();
            return false;
        }
    }
    const QString problem = LogbookSchema::versionProblem(m_schema);
    m_damaged = m_schema == LogbookSchema::kUnreadable;
    if (!problem.isEmpty()) { return fail(problem); }
    m_key = QFileInfo(path).canonicalFilePath();
    if (m_schema < LogbookSchema::kVersion) {
        if (!upgradeIfDue(path)) { return false; }
    } else {
        UpgradeFailures& failures = upgradeFailures();
        const QMutexLocker lock(&failures.mutex);
        const auto found = failures.byPath.constFind(m_key);
        // When it is time to look again, the worker does, with checkForDamage.
        if (found != failures.byPath.constEnd() && found->damaged && found->schema == m_schema
            && (failures.now() < found->retryAt || isKeptElsewhere(path))) {
            m_notice = found->reason;
            m_damaged = true;
        }
    }
    return !m_replica || m_damaged || configureReplica();
}

bool LogbookStore::upgradeIfDue(const QString& path)
{
    UpgradeFailures& failures = upgradeFailures();
    const bool elsewhere = isKeptElsewhere(path);
    std::function<bool(int)> fault;
    {
        const QMutexLocker lock(&failures.mutex);
        const auto failed = failures.byPath.constFind(m_key);
        if (failed != failures.byPath.constEnd() && (elsewhere || failures.now() < failed->retryAt)) {
            m_notice = failed->reason;
            m_damaged = failed->damaged;
            return true;
        }
        fault = failures.faultForTest;
    }
    if (elsewhere) { return fail(QString::fromLatin1(kBeingOpened)); }
    {
        Keepers& all = keepers();
        const QMutexLocker lock(&all.mutex);
        all.setOpening(m_place, QThread::currentThread(), true);
    }
    const LogbookSchema::UpgradeResult result = LogbookSchema::upgrade(m_db, path, fault);
    const QMutexLocker lock(&failures.mutex);
    if (result.ok) {
        failures.byPath.remove(m_key);
        m_schema = LogbookSchema::kVersion;
        m_upgraded = true;
        return true;
    }
    if (!result.readOnly && !result.damaged) { return fail(result.reason); }
    // Contacts missing from a log leave nothing for a later check to find, so
    // one that lost some to a failed upgrade is not tried again.
    const bool lost = result.damaged && !result.copyPath.isEmpty();
    failures.byPath.insert(m_key, {lost ? kNever : failures.now() + kUpgradeRetryMs, result.reason, result.damaged});
    m_notice = result.reason;
    m_damaged = result.damaged;
    return true;
}

bool LogbookStore::refusedAsDamaged()
{
    int schema = 0;
    {
        // Another window may have found the damage since this one opened.
        UpgradeFailures& failures = upgradeFailures();
        const QMutexLocker lock(&failures.mutex);
        const auto failed = failures.byPath.constFind(m_key);
        if (failed == failures.byPath.constEnd() || !failed->damaged) { return false; }
        m_notice = failed->reason;
        schema = failed->schema;
    }
    // Another program may have put it right.
    if (LogbookSchema::version(m_db) > schema) { return false; }
    m_damaged = true;
    fail(m_notice);
    return true;
}

bool LogbookStore::checkForDamage()
{
    if (m_damaged || !m_db.isOpen() || m_schema < LogbookSchema::kVersion) { return !m_damaged; }
    const LogbookSchema::Answer sound = LogbookSchema::isSound(m_db);
    if (sound == LogbookSchema::Answer::Unknown) { return true; }
    UpgradeFailures& failures = upgradeFailures();
    const QMutexLocker lock(&failures.mutex);
    if (sound == LogbookSchema::Answer::Yes) {
        failures.byPath.remove(m_key);
        return true;
    }
    m_notice = LogbookSchema::damagedReason();
    m_damaged = true;
    failures.byPath.insert(m_key, {failures.now() + kUpgradeRetryMs, m_notice, true, m_schema});
    qCWarning(lcLogbook) << m_notice;
    return false;
}

std::optional<qint64> LogbookStore::copyTo(const QString& copyPath)
{
    if (!m_db.isOpen() || refusedAsDamaged()) { return std::nullopt; }
    return LogbookSchema::makeCopy(m_db.databaseName(), copyPath);
}

bool LogbookStore::begin()
{
    if (!m_db.isOpen()) { return fail(m_notice.isEmpty() ? QStringLiteral("The logbook is not open.") : m_notice); }
    if (isBeingOpenedElsewhere(m_place)) { return fail(QString::fromLatin1(kBeingOpened)); }
    if (refusedAsDamaged() || (m_newBookDue && !startNewBook())) { return false; }
    QSqlQuery query(m_db);
    if (!query.exec("BEGIN IMMEDIATE")) { return failDatabase(query.lastError(), false); }
    m_schema = LogbookSchema::version(m_db);
    const QString problem = LogbookSchema::versionProblem(m_schema);
    if (!problem.isEmpty()) {
        m_db.rollback();
        return fail(problem);
    }
    if (refusedAsDamaged()) {
        m_db.rollback();
        return false;
    }
    if (m_schema == LogbookSchema::kVersion) {
        m_notice.clear();
        m_damaged = false;
        if (!moveOlderQueue()) {
            m_db.rollback();
            return false;
        }
    }
    return true;
}

// What waited for Wavelog in the first version's own table goes to the queue
// that all services share, and that table goes away. Part of the caller's
// transaction, so nothing is lost and nothing is there twice.
bool LogbookStore::moveOlderQueue()
{
    bool there = false;
    return hasOlderQueue(there)
        && (!there || (runs("INSERT OR IGNORE INTO service_queue(service,destination,uid,action) "
                            "SELECT 'wavelog',p.destination,c.uid,'add' FROM wavelog_pending p "
                            "JOIN contacts c ON c.id=p.contact_id ORDER BY p.contact_id")
                       && runs("DROP TABLE wavelog_pending")));
}

bool LogbookStore::hasOlderQueue(bool& there)
{
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT 1 FROM sqlite_master WHERE type='table' AND name='wavelog_pending'")) { return false; }
    there = query.next();
    return true;
}

bool LogbookStore::runs(const QString& sql)
{
    QSqlQuery query(m_db);
    return ask(query, sql);
}

bool LogbookStore::takeOlderQueue()
{
    if (refusedAsDamaged()) { return false; }
    if (!hasHistory()) { return fail(m_notice.isEmpty() ? QStringLiteral("The logbook is not open.") : m_notice); }
    bool there = false;
    if (!hasOlderQueue(there)) { return false; }
    return !there || (begin() && commit(false)); // begin() moves it.
}

QVector<LogbookStore::ReadableContact> LogbookStore::readableContacts()
{
    // The table and its index each know the row numbers. Where one is broken
    // the other may not be.
    QSet<qint64> ids;
    for (const char* sql : {"SELECT id FROM contacts NOT INDEXED", "SELECT id FROM contacts INDEXED BY contacts_time"}) {
        QSqlQuery query(m_db);
        query.setForwardOnly(true);
        if (!query.exec(QString::fromLatin1(sql))) { continue; }
        while (query.next()) { ids.insert(query.value(0).toLongLong()); }
    }
    QVector<ReadableContact> out;
    for (const qint64 id : std::as_const(ids)) {
        QSqlQuery query(m_db);
        query.prepare(m_schema >= LogbookSchema::kVersion
                          ? "SELECT adif,uid,rev FROM contacts NOT INDEXED WHERE id=? AND deleted_at IS NULL"
                          : "SELECT adif,NULL,1 FROM contacts NOT INDEXED WHERE id=?");
        query.addBindValue(id);
        if (!query.exec() || !query.next()) { continue; }
        const QByteArray adif = query.value(0).toByteArray();
        const auto parsed = AdifLog::parse(adif);
        if (parsed.size() != 1) { continue; }
        const QUuid uid = query.value(1).isNull() ? LogbookSchema::identityFor(adif) : QUuid(query.value(1).toString());
        out.append({{id, parsed.first()}, adif, uid, query.value(2).toLongLong()});
    }
    std::sort(out.begin(), out.end(), [](const ReadableContact& a, const ReadableContact& b) {
        const QDateTime left = a.contact.entry.timeOn;
        const QDateTime right = b.contact.entry.timeOn;
        return left == right ? a.contact.id > b.contact.id : left > right;
    });
    return out;
}

bool LogbookStore::startWriting(Writing& writing)
{
    if (m_schema == 1) {
        return writing.insert.prepare("INSERT INTO contacts(callsign,utc,band,mode,adif) "
                                      "VALUES(?,?,?,?,?) ON CONFLICT(adif) DO NOTHING")
            || failDatabase(writing.insert.lastError(), writing.adding);
    }
    QString names = "uid,rev,adif";
    QString marks = "?,1,?";
    for (const auto& column : LogbookSchema::searchColumns({})) {
        names += "," + column.first;
        marks += ",?";
    }
    if (!writing.insert.prepare("INSERT INTO contacts(" + names + ") VALUES(" + marks + ") ON CONFLICT(uid) DO NOTHING")) {
        return failDatabase(writing.insert.lastError(), writing.adding);
    }
    if (!writing.history.prepare("INSERT INTO changes(seq,uid,rev,kind,fields,at,device,source,group_id,op_id,undoes,"
                                 "title,device_id,made_at,offline) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)")) {
        return failDatabase(writing.history.lastError(), writing.adding);
    }
    QSqlQuery query(m_db);
    if (!query.exec("SELECT value FROM meta WHERE key='head_seq'") || !query.next()) {
        return failDatabase(query.lastError(), writing.adding);
    }
    writing.seq = query.value(0).toLongLong();
    return true;
}

bool LogbookStore::finishWriting(Writing& writing)
{
    if (m_schema == 1 || writing.written == 0) { return true; }
    if (m_replica && writing.forCore && !sendQueued(writing)) { return false; }
    QSqlQuery query(m_db);
    query.prepare("UPDATE meta SET value=? WHERE key='head_seq'");
    query.addBindValue(QString::number(writing.seq));
    return query.exec() || failDatabase(query.lastError(), writing.adding);
}

bool LogbookStore::addHistory(Writing& writing, const QUuid& uid, qint64 rev, LogAction action,
                              const QJsonObject& fields, const QString& title)
{
    const ChangeSet& set = writing.set;
    const bool dated = set.madeAt.isValid() && set.madeAt.toSecsSinceEpoch() <= writing.at;
    const QVariantList values{++writing.seq, text(uid), rev, nameOf(action),
                              QString::fromUtf8(QJsonDocument(fields).toJson(QJsonDocument::Compact)), writing.at,
                              textOrNull(set.device), nameOf(set.source), text(set.groupId), text(set.opId),
                              textOrNull(set.undoes), textOrNull(title), textOrNull(set.deviceId),
                              dated ? QVariant(set.madeAt.toSecsSinceEpoch()) : QVariant(), set.offline ? 1 : 0};
    for (int i = 0; i < values.size(); ++i) { writing.history.bindValue(i, values.at(i)); }
    if (!writing.history.exec()) { return failDatabase(writing.history.lastError(), writing.adding); }
    if (++writing.written % kBatch == 0) { QThread::yieldCurrentThread(); }
    return true;
}

bool LogbookStore::addContact(Writing& writing, const QUuid& uid, const QByteArray& record, const LogEntry& entry,
                              bool live, qint64& id)
{
    id = 0;
    QSqlQuery& insert = writing.insert;
    int at = 0;
    if (m_schema == 1) {
        insert.bindValue(at++, entry.call.trimmed().toUpper());
        insert.bindValue(at++, entry.timeOn.toSecsSinceEpoch());
        insert.bindValue(at++, entry.band);
        insert.bindValue(at++, entry.mode);
        insert.bindValue(at++, record);
    } else {
        insert.bindValue(at++, text(uid));
        insert.bindValue(at++, record);
        for (const auto& column : LogbookSchema::searchColumns(entry)) { insert.bindValue(at++, column.second); }
    }
    if (!insert.exec()) { return failDatabase(insert.lastError()); }
    if (insert.numRowsAffected() == 0) { return true; }
    id = insert.lastInsertId().toLongLong();
    if (m_schema == 1) {
        ++writing.written; // This layout has no history.
    } else {
        if (!putInPlace(writing, uid, id) || !keepBase(writing, uid, nullptr)) { return false; }
        QJsonObject fields;
        qsizetype eor = 0;
        for (const RecordField& field : recordFields(record, eor)) {
            const QString value = valueOf(record, field);
            if (!value.isEmpty()) { fields.insert(field.name, QJsonArray{QString(), value}); }
        }
        if (!addHistory(writing, uid, 1, LogAction::Add, fields, writing.set.title)
            || !queue(writing, {uid, LogAction::Add, 0, fieldsOf(record)}, live, record)) { return false; }
        if (!m_replica && live && !askIfSame(writing, id)) { return false; }
    }
    QSqlQuery queue(m_db);
    if (m_replica) {
        if (!writing.forCore || m_schema != 1) { return true; }
        queue.prepare("INSERT INTO pending_core(contact_id,live) VALUES(?,?)");
        queue.addBindValue(id);
        queue.addBindValue(live);
    } else {
        if (!live || writing.destination.isEmpty()) { return true; }
        if (m_schema == 1) {
            if (!ensureQueue()) { return false; }
            queue.prepare("INSERT INTO wavelog_pending(destination,contact_id) VALUES(?,?)");
            queue.addBindValue(writing.destination);
            queue.addBindValue(id);
        } else {
            queue.prepare("INSERT INTO service_queue(service,destination,uid,action) VALUES('wavelog',?,?,'add')");
            queue.addBindValue(writing.destination);
            queue.addBindValue(text(uid));
        }
    }
    return queue.exec() || failDatabase(queue.lastError());
}

// Changes fields, moves the contact in or out of Deleted, or both. Writes
// nothing when it is already so. With `checked`, a result that is not a
// contact is refused there; an undo only puts back what was accepted before.
bool LogbookStore::changeContact(Writing& writing, const Stored& before, bool deleted,
                                 const QMap<QString, QString>& fields, const QString& title, ApplyResult* checked)
{
    QByteArray record = before.record;
    QJsonObject changed;
    for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
        const QString old = setField(record, it.key(), it.value());
        if (old != it.value()) { changed.insert(it.key(), QJsonArray{old, it.value()}); }
    }
    if (changed.isEmpty() && deleted == before.deleted()) { return true; }
    if (!keepBase(writing, before.uid, &before)) { return false; }
    QSqlQuery query(m_db);
    if (!changed.isEmpty()) {
        const std::optional<LogEntry> entry = completeEntry(record);
        if (checked && (!entry || record.size() > kLargestContact)) {
            checked->status = ApplyResult::Status::Refused;
            checked->blocking = {before.uid};
            return fail(QString::fromLatin1(entry ? kTooLarge : kIncomplete));
        }
        const auto columns = LogbookSchema::searchColumns(entry.value_or(before.columns));
        QString sql = "UPDATE contacts SET adif=?";
        for (const auto& column : columns) { sql += "," + column.first + "=?"; }
        query.prepare(sql + " WHERE id=?");
        query.addBindValue(record);
        for (const auto& column : columns) { query.addBindValue(column.second); }
        query.addBindValue(before.id);
        if (!query.exec()) { return failDatabase(query.lastError(), writing.adding); }
    }
    query.prepare("UPDATE contacts SET rev=?,deleted_at=? WHERE id=?");
    query.addBindValue(before.rev + 1);
    query.addBindValue(deleted ? (before.deleted() ? before.deletedAt : QVariant(writing.at)) : QVariant());
    query.addBindValue(before.id);
    if (!query.exec()) { return failDatabase(query.lastError(), writing.adding); }
    const LogAction action = deleted == before.deleted() ? LogAction::Edit
        : deleted                                        ? LogAction::Delete
                                                         : LogAction::Restore;
    return addHistory(writing, before.uid, before.rev + 1, action, changed, title)
        && queueForWavelog(writing, before.uid, deleted);
}

bool LogbookStore::queueForWavelog(const Writing& writing, const QUuid& uid, bool deleted)
{
    // What came from Wavelog does not go back.
    if (m_replica || m_schema == 1 || writing.set.source == LogSource::Wavelog) { return true; }
    if (writing.broughtIn.contains(uid)) { return leaveAtWavelog(uid, deleted); }
    QSqlQuery query(m_db);
    // One that was sent and never answered may be there. Any other new contact
    // just goes as it is by then.
    if (!ask(query, "UPDATE service_queue SET action=?,last_refusal=NULL WHERE uid=? AND service='wavelog' "
                    "AND tried IS NOT NULL", {deleted ? "remove" : "add", text(uid)})
        || !ask(query, "SELECT l.destination,s.resume,l.reported='',l.contact_number>0 AND coalesce(json_extract(l.was,'$.left'),0) "
                       "FROM wavelog_links l LEFT JOIN service_state s "
                       "ON s.service='wavelog' AND s.destination=l.destination WHERE l.uid=?", {text(uid)})) {
        return false;
    }
    // Each account that has it, and whether it was deleted there already.
    QVector<std::pair<QString, bool>> places;
    QStringList left; // Those that have it still, and it was only taken out here.
    while (query.next()) {
        const QString place = QJsonDocument::fromJson(query.value(1).toString().toUtf8()).object().value("queue").toString();
        const bool isLeft = query.value(2).toBool() && query.value(3).toBool() && !deleted;
        if (isLeft) { left.append(query.value(0).toString()); }
        places.append({place.isEmpty() ? query.value(0).toString() : place, query.value(2).toBool() && !isLeft});
    }
    query.finish();
    for (const QString& place : std::as_const(left)) {
        if (!ask(query, "UPDATE wavelog_links SET reported=json_remove(was,'$.left','$.unsure','$.call','$.at'),was=NULL "
                        "WHERE destination=? AND uid=?", {place, text(uid)})) { return false; }
    }
    for (const auto& [place, gone] : std::as_const(places)) {
        if (gone && deleted) { continue; } // One that waits to be added again just waits.
        if (!ask(query, "INSERT INTO service_queue(service,destination,uid,action) VALUES('wavelog',?,?,?) "
                        "ON CONFLICT(service,destination,uid) DO UPDATE SET action=excluded.action,last_refusal=NULL",
                 {place, text(uid), gone ? "add" : deleted ? "remove" : "change"})) { return false; }
    }
    return true;
}

bool LogbookStore::findBroughtIn(Writing& writing, const QString& group)
{
    // An undo of an undo does it again, and the one after that takes it back.
    QString first = group;
    bool takesBack = true;
    QSqlQuery query(m_db);
    while (true) {
        if (!ask(query, "SELECT undoes FROM changes WHERE group_id=? AND undoes IS NOT NULL LIMIT 1", {first})) { return false; }
        if (!query.next()) { break; }
        first = query.value(0).toString();
        takesBack = !takesBack;
        query.finish();
    }
    query.finish();
    if (!takesBack) { return true; }
    if (!ask(query, "SELECT DISTINCT uid FROM changes WHERE group_id=? AND source=? AND (kind='add' OR title IN(?,?))",
             {first, NereusSDR::nameOf(LogSource::Wavelog), QString::fromLatin1(kFilledFromWavelog),
              QString::fromLatin1(kBroughtFromWavelog)})) { return false; }
    while (query.next()) { writing.broughtIn.insert(QUuid(query.value(0).toString())); }
    return !query.lastError().isValid() || failDatabase(query.lastError(), false);
}

// The contact is as it was before Wavelog was matched, and Wavelog stays as it
// is. One that came from there is remembered as left out, so that no reading
// brings it back, and what was filled in here is a difference that is settled.
bool LogbookStore::leaveAtWavelog(const QUuid& uid, bool deleted)
{
    QSqlQuery query(m_db);
    if (deleted) {
        return ask(query, "UPDATE wavelog_links SET was=json_set(reported,'$.left',json('true')),reported='' "
                          "WHERE uid=? AND reported<>''", {text(uid)})
            && ask(query, "DELETE FROM service_queue WHERE uid=? AND service='wavelog' AND action<>'add'", {text(uid)});
    }
    if (!ask(query, "SELECT l.destination,l.reported,c.adif FROM wavelog_links l JOIN contacts c ON c.uid=l.uid "
                    "WHERE l.uid=? AND l.reported<>''", {text(uid)})) { return false; }
    QVector<std::pair<QString, QString>> links;
    while (query.next()) {
        links.append({query.value(0).toString(), WavelogLinks::settled(query.value(1).toString(), query.value(2).toByteArray())});
    }
    query.finish();
    for (const auto& [place, reported] : std::as_const(links)) {
        if (!ask(query, "UPDATE wavelog_links SET reported=? WHERE destination=? AND uid=?", {reported, place, text(uid)})) { return false; }
    }
    return ask(query, "DELETE FROM service_queue WHERE uid=? AND service='wavelog' AND action='change'", {text(uid)});
}

bool LogbookStore::load(const QUuid& uid, std::optional<Stored>& stored)
{
    stored.reset();
    QSqlQuery query(m_db);
    query.prepare("SELECT id,rev,deleted_at,adif,callsign,utc,band,mode FROM contacts WHERE uid=?");
    query.addBindValue(text(uid));
    if (!query.exec()) { return failDatabase(query.lastError(), false); }
    if (query.next()) {
        Stored found{query.value(0).toLongLong(), uid, query.value(1).toLongLong(), query.value(2),
                     query.value(3).toByteArray(), {}};
        found.columns.call = query.value(4).toString();
        found.columns.timeOn = QDateTime::fromSecsSinceEpoch(query.value(5).toLongLong(), QTimeZone::utc());
        found.columns.band = query.value(6).toString();
        found.columns.mode = query.value(7).toString();
        stored = found;
    }
    return !query.lastError().isValid() || failDatabase(query.lastError(), false);
}

// A contact sent or imported again is the same one, even after an edit here
// has left its fields in another order than an export writes them.
bool LogbookStore::findMatch(const QUuid& uid, const QByteArray& record, const LogEntry& entry, Match& match)
{
    match = {};
    const bool history = m_schema != 1;
    QSqlQuery query(m_db);
    query.prepare(history ? "SELECT uid,deleted_at FROM contacts WHERE adif=? OR uid=? ORDER BY deleted_at IS NOT NULL"
                          : "SELECT NULL,NULL FROM contacts WHERE adif=?");
    query.addBindValue(record);
    if (history) { query.addBindValue(text(uid)); }
    if (!query.exec()) { return failDatabase(query.lastError()); }
    if (query.next()) {
        match = {true, false, !query.value(1).isNull(), QUuid(query.value(0).toString())};
        return true;
    }
    constexpr int kWindowSeconds = AdifLog::kDuplicateToleranceMinutes * 60;
    const qint64 utc = entry.timeOn.toSecsSinceEpoch();
    query.prepare(QStringLiteral("SELECT adif,%1 FROM contacts WHERE callsign=? AND utc BETWEEN ? AND ?")
                      .arg(QLatin1StringView(history ? "uid,deleted_at" : "NULL,NULL")));
    query.addBindValue(entry.call.trimmed().toUpper());
    query.addBindValue(utc - kWindowSeconds);
    query.addBindValue(utc + kWindowSeconds);
    if (!query.exec()) { return failDatabase(query.lastError()); }
    const auto reread = completeEntry(record);
    const QString spelled = reread ? reread->toAdifRecord() : QString();
    while (query.next()) {
        const auto candidates = AdifLog::parse(query.value(0).toByteArray());
        if (candidates.size() != 1) { continue; }
        const bool deleted = !query.value(2).isNull();
        if (candidates.first().toAdifRecord() == spelled) {
            // One in the log counts before one in Deleted.
            if (!match.identical || match.deleted) {
                match.identical = true;
                match.deleted = deleted;
                match.uid = QUuid(query.value(1).toString());
            }
        } else if (!deleted && AdifLog::isSameQso(entry, candidates.first())) {
            match.similar = true;
        }
    }
    return !query.lastError().isValid() || failDatabase(query.lastError());
}

ApplyResult LogbookStore::write(const ChangeSet& asked, const QString& destination,
                                const std::function<bool(Writing&, ApplyResult&)>& changes)
{
    using Status = ApplyResult::Status;
    m_error.clear();
    ApplyResult result;
    const auto stop = [&](Status status, const QString& reason) {
        fail(reason);
        result.status = status;
        result.reason = reason;
        return result;
    };
    if (asked.opId.isNull()) {
        return stop(Status::Refused, QStringLiteral("This change has no identity, so it cannot be saved."));
    }
    ChangeSet set = asked;
    if (set.groupId.isNull()) { set.groupId = set.opId; }
    if (!begin()) { return stop(m_damaged ? Status::Refused : Status::Failed, m_error); }
    // Every way out below but the last leaves the log as it was.
    auto rollback = qScopeGuard([this] { m_db.rollback(); });
    Writing writing(set, destination, m_db);
    if (m_schema != 1) {
        QSqlQuery query(m_db);
        query.prepare("SELECT seq FROM applied_ops WHERE op_id=?");
        query.addBindValue(text(set.opId));
        if (!query.exec()) { failDatabase(query.lastError(), writing.adding); return stop(Status::Failed, m_error); }
        if (query.next()) {
            result.status = Status::AlreadyApplied;
            result.headSeq = query.value(0).toLongLong();
            // A delete that was not made is still not made.
            query.prepare("SELECT uid,title FROM changes WHERE op_id=? AND kind='edit' AND fields='{}' AND title=? ORDER BY seq");
            query.addBindValue(text(set.opId));
            query.addBindValue(QString::fromLatin1(kDeleteNotMade));
            if (!query.exec()) { failDatabase(query.lastError(), writing.adding); return stop(Status::Failed, m_error); }
            while (query.next()) {
                result.status = Status::Kept;
                result.blocking.append(QUuid(query.value(0).toString()));
                result.reason = query.value(1).toString();
            }
            return result;
        }
        // An undo is one set, and a group that is undone is closed. Otherwise
        // what Undo reverses would not be the whole group. Nor may anyone else
        // add to it, whose changes would then be undone with it. As this looks
        // before each set, its newest change says it for all of them.
        query.prepare("SELECT undoes IS NOT NULL,coalesce(device_id,'')<>? OR source<>? "
                      "FROM changes WHERE group_id=? ORDER BY seq DESC LIMIT 1");
        query.addBindValue(set.deviceId.isEmpty() ? QStringLiteral("") : set.deviceId);
        query.addBindValue(NereusSDR::nameOf(set.source));
        query.addBindValue(text(set.groupId));
        bool undone = false;
        if (!query.exec()) {
            failDatabase(query.lastError(), writing.adding);
            return stop(Status::Failed, m_error);
        }
        const bool used = query.next();
        if (query.lastError().isValid()) {
            failDatabase(query.lastError(), writing.adding);
            return stop(Status::Failed, m_error);
        }
        const bool isUndo = used && query.value(0).toBool();
        const bool isOthers = used && query.value(1).toBool();
        query.finish();
        if (!isUndone(text(set.groupId), undone)) { return stop(Status::Failed, m_error); }
        if (isUndo || undone || (used && !set.undoes.isNull())) {
            return stop(Status::Refused, QStringLiteral("This belongs to a change that was undone, "
                                                        "so nothing more can be added to it."));
        }
        if (isOthers) {
            return stop(Status::Refused, QStringLiteral("This belongs to a change that was made elsewhere, "
                                                        "so nothing can be added to it."));
        }
    }
    if (!startWriting(writing)) { return stop(Status::Failed, m_error); }
    if (!changes(writing, result)) { return stop(result.status, m_error); }
    if (!finishWriting(writing)) { return stop(Status::Failed, m_error); }
    if (m_schema != 1) {
        QSqlQuery query(m_db);
        query.prepare("INSERT INTO applied_ops(op_id,seq) VALUES(?,?)");
        query.addBindValue(text(set.opId));
        query.addBindValue(writing.seq);
        if (!query.exec()) { failDatabase(query.lastError(), writing.adding); return stop(Status::Failed, m_error); }
    }
    writing.insert.finish();
    writing.history.finish();
    rollback.dismiss();
    if (!commit(writing.adding)) { return stop(Status::Failed, m_error); }
    result.headSeq = writing.seq;
    // A log that could not be upgraded has no list of what was applied. There,
    // finding every contact already logged says the same.
    result.status = !result.blocking.isEmpty()              ? Status::Kept
        : m_schema == 1 && writing.written == 0 ? Status::AlreadyApplied
                                                : Status::Applied;
    return result;
}

ApplyResult LogbookStore::apply(const ChangeSet& set, const QString& destination)
{
    assertThread();
    if (!set.undoes.isNull()) {
        ChangeSet undoing = set;
        undoing.changes.clear();
        return write(undoing, {}, [this](Writing& writing, ApplyResult& result) { return undoGroup(writing, result); });
    }
    return write(set, destination, [this](Writing& writing, ApplyResult& result) {
        for (const ContactChange& change : writing.set.changes) {
            const int written = writing.written;
            const qsizetype kept = result.blocking.size();
            if (!applyChange(writing, change, result)) { return false; }
            if (change.action != LogAction::Add && writing.written > written && result.blocking.size() == kept
                && !queue(writing, change, false, {})) { return false; }
        }
        return true;
    });
}

ApplyResult LogbookStore::undo(const QUuid& groupId, const QUuid& opId, const LogDevice& device)
{
    ChangeSet set;
    set.opId = opId;
    set.device = device.name;
    set.deviceId = device.id;
    set.undoes = groupId;
    if (groupId.isNull()) {
        ApplyResult result;
        result.status = ApplyResult::Status::Refused;
        result.reason = QString::fromLatin1(kNothingToUndo);
        fail(result.reason);
        return result;
    }
    return apply(set);
}

bool LogbookStore::applyChange(Writing& writing, const ContactChange& change, ApplyResult& result)
{
    const auto refuse = [&](const QString& reason) {
        result.status = ApplyResult::Status::Refused;
        result.blocking = {change.uid};
        return fail(reason);
    };
    if (change.uid.isNull()) { return refuse(QStringLiteral("This contact has no identity, so it cannot be saved.")); }
    QMap<QString, QString> fields;
    for (auto it = change.fields.cbegin(); it != change.fields.cend(); ++it) {
        const QString name = it.key().toUpper();
        // A backup may hold a name that was stored before names were checked,
        // and a file that is imported one from another program.
        const bool stored = (writing.set.source == LogSource::Backup || writing.set.source == LogSource::Import
                             || writing.set.source == LogSource::QrzLogbook) && isStoredName(name);
        if (!stored && !isFieldName(name)) { return refuse(QStringLiteral("A detail of this contact has a name ADIF does not allow.")); }
        fields.insert(name, it.value());
    }
    const bool byOperator = writing.set.source == LogSource::Operator;
    if (change.action == LogAction::Add) {
        const QByteArray record = recordOf(fields);
        const std::optional<LogEntry> entry = completeEntry(record);
        if (!entry) { return refuse(QString::fromLatin1(kIncomplete)); }
        if (record.size() > kLargestContact) { return refuse(QString::fromLatin1(kTooLarge)); }
        // One already in the log or in Deleted stays as it is: this is a set
        // sent again under another name.
        qint64 id = 0;
        const bool live = byOperator || writing.set.source == LogSource::Wsjtx;
        return addContact(writing, change.uid, record, *entry, live, id);
    }
    if (m_schema == 1) {
        return refuse(QStringLiteral("Contacts can be added to this logbook, but not changed, until it is upgraded."));
    }
    std::optional<Stored> stored;
    if (!load(change.uid, stored)) { return false; }
    if (!stored) { return refuse(QStringLiteral("That contact is not in this log.")); }
    if (change.action == LogAction::Delete) {
        bool changed = false;
        if (stored->deleted()) { return true; }
        if (!changedElsewhere(*stored, change, writing.set.deviceId, changed)) { return false; }
        if (changed) {
            result.blocking.append(stored->uid);
            result.reason = QString::fromLatin1(kDeleteNotMade);
            return addHistory(writing, stored->uid, stored->rev, LogAction::Edit, {}, QString::fromLatin1(kDeleteNotMade));
        }
        return changeContact(writing, *stored, true, {}, writing.set.title, nullptr);
    }
    if (byOperator && fields.contains("COUNTRY")) {
        fields.insert(QString::fromLatin1(ContactFields::kCountryCorrected),
                      fields.value("COUNTRY").trimmed().isEmpty() ? QString() : QStringLiteral("Y"));
    }
    QString title = writing.set.title;
    if (change.action == LogAction::Edit && stored->deleted()) {
        if (fields.isEmpty()) { return true; }
        // Nothing changes a contact while it is in Deleted, so its revision is
        // the delete's.
        if (change.baseRev >= stored->rev) {
            return refuse(QStringLiteral("%1 is in Deleted. Restore it before changing it.").arg(stored->columns.call));
        }
        title = QString::fromLatin1(kRestoredByEdit);
    }
    return changeContact(writing, *stored, false, fields, title, &result);
}

bool LogbookStore::changedElsewhere(const Stored& stored, const ContactChange& change, const QString& deviceId,
                                    bool& changed)
{
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("SELECT 1 FROM changes WHERE uid=? AND rev>? AND kind IN ('edit','restore') "
                                 "AND NOT %1 AND coalesce(device_id,'')<>? LIMIT 1").arg(QLatin1StringView(kIsNote)));
    query.addBindValue(text(stored.uid));
    query.addBindValue(change.baseRev);
    query.addBindValue(deviceId.isEmpty() ? QStringLiteral("") : deviceId);
    if (!query.exec()) { return failDatabase(query.lastError(), false); }
    changed = query.next();
    return true;
}

bool LogbookStore::isUndone(const QString& group, bool& undone)
{
    undone = false;
    QStringList undoing;
    {
        QSqlQuery query(m_db);
        query.prepare("SELECT DISTINCT group_id FROM changes WHERE undoes=?");
        query.addBindValue(group);
        if (!query.exec()) { return failDatabase(query.lastError(), false); }
        while (query.next()) { undoing << query.value(0).toString(); }
    }
    // An undo that was itself undone no longer counts. An undo is always newer
    // than what it reverses, so this ends.
    for (const QString& undo : std::as_const(undoing)) {
        bool gone = false;
        if (!isUndone(undo, gone)) { return false; }
        if (!gone) {
            undone = true;
            return true;
        }
    }
    return true;
}

bool LogbookStore::laterChanges(const QString& group, QVector<QUuid>& blocking, QString& reason)
{
    blocking.clear();
    reason.clear();
    struct Later {
        QString uid;
        QString group;
        QString undoes;
        qint64 first; // Where the group being undone first touched the contact.
    };
    QVector<Later> later;
    {
        QSqlQuery query(m_db);
        // A contact that was added can go to Deleted again although a service
        // has confirmed it since, which happens by itself.
        query.prepare(QStringLiteral(
            "SELECT DISTINCT c.uid,c.group_id,c.undoes,g.first FROM "
            "(SELECT uid,min(seq) AS first,kind AS began FROM changes WHERE group_id=? AND NOT %1 GROUP BY uid) g "
            "JOIN changes c ON c.uid=g.uid AND c.seq>g.first WHERE c.group_id<>? AND NOT %1 "
            "AND NOT (g.began='add' AND c.kind='edit' AND c.source IN ('lotw','eqsl','qrz') "
            "AND NOT EXISTS(SELECT 1 FROM json_each(c.fields) j WHERE j.key NOT IN "
            "('LOTW_QSL_RCVD','LOTW_QSLRDATE','EQSL_QSL_RCVD','EQSL_QSLRDATE','APP_QRZLOG_STATUS','APP_QRZLOG_QSLDATE'))) "
            "ORDER BY g.first")
                          .arg(QLatin1StringView(kIsNote)));
        query.addBindValue(group);
        query.addBindValue(group);
        if (!query.exec()) { return failDatabase(query.lastError(), false); }
        while (query.next()) {
            later.append({query.value(0).toString(), query.value(1).toString(), query.value(2).toString(),
                          query.value(3).toLongLong()});
        }
    }
    QHash<QString, bool> undoneGroups;
    for (const Later& change : std::as_const(later)) {
        const QUuid uid(change.uid);
        if (!blocking.isEmpty() && blocking.last() == uid) { continue; }
        auto known = undoneGroups.constFind(change.group);
        if (known == undoneGroups.constEnd()) {
            bool undone = false;
            if (!isUndone(change.group, undone)) { return false; }
            known = undoneGroups.insert(change.group, undone);
        }
        if (*known) { continue; }
        if (!change.undoes.isEmpty()) {
            // Undoing something that also came later put the contact back as
            // this group left it.
            QSqlQuery query(m_db);
            query.prepare("SELECT min(seq) FROM changes WHERE uid=? AND group_id=?");
            query.addBindValue(change.uid);
            query.addBindValue(change.undoes);
            if (!query.exec() || !query.next()) { return failDatabase(query.lastError(), false); }
            if (query.value(0).toLongLong() > change.first) { continue; }
        }
        blocking.append(uid);
    }
    if (blocking.isEmpty()) { return true; }
    std::optional<Stored> first;
    if (!load(blocking.first(), first)) { return false; }
    const QString call = first ? first->columns.call : QStringLiteral("A contact");
    const qsizetype others = blocking.size() - 1;
    if (others == 0) {
        reason = QStringLiteral("%1 was changed after this. Undo that change first.").arg(call);
    } else {
        reason = QStringLiteral("%1 and %2 %3 were changed after this. Undo those changes first.")
                     .arg(call).arg(others).arg(QLatin1StringView(others == 1 ? "other" : "others"));
    }
    return true;
}

bool LogbookStore::undoGroup(Writing& writing, ApplyResult& result, const QSet<QUuid>* only)
{
    const auto refuse = [&](const QString& reason) {
        result.status = ApplyResult::Status::Refused;
        return fail(reason);
    };
    if (m_schema == 1) {
        return refuse(QStringLiteral("Nothing can be undone in this logbook until it is upgraded."));
    }
    const QString group = text(writing.set.undoes);
    bool undone = false;
    if (!only && !isUndone(group, undone)) { return false; }
    if (undone) { return refuse(QString::fromLatin1(kAlreadyUndone)); }

    struct Reversal {
        QUuid uid;
        LogAction first;
        QMap<QString, QString> fields;
    };
    QVector<Reversal> reversals;
    {
        QHash<QUuid, qsizetype> places;
        QSqlQuery query(m_db);
        query.setForwardOnly(true);
        query.prepare(QStringLiteral("SELECT uid,kind,fields,title FROM changes WHERE group_id=? AND NOT %1 ORDER BY seq")
                          .arg(QLatin1StringView(kIsNote)));
        query.addBindValue(group);
        if (!query.exec()) { return failDatabase(query.lastError(), false); }
        while (query.next()) {
            const QUuid uid(query.value(0).toString());
            if (reversals.isEmpty()) { writing.set.title = titleOfUndo(query.value(3).toString()); }
            if (only && !only->contains(uid)) { continue; }
            if (!places.contains(uid)) {
                places.insert(uid, reversals.size());
                reversals.append({uid, actionOf(query.value(1).toString()), {}});
            }
            Reversal& reversal = reversals[places.value(uid)];
            if (reversal.first == LogAction::Add) { continue; } // It goes to Deleted as it is.
            const QJsonObject fields = QJsonDocument::fromJson(query.value(2).toString().toUtf8()).object();
            for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
                if (!reversal.fields.contains(it.key())) {
                    reversal.fields.insert(it.key(), it.value().toArray().at(0).toString());
                }
            }
        }
        if (query.lastError().isValid()) { return failDatabase(query.lastError(), false); }
    }
    if (reversals.isEmpty()) {
        // An answer that changed no contact is written as notes, and so is this.
        QVector<QUuid> noted;
        QSqlQuery query(m_db);
        if (!ask(query, "SELECT uid,title FROM changes WHERE group_id=? AND title<>? ORDER BY seq",
                 {group, QString::fromLatin1(kDeleteNotMade)})) { return false; }
        while (query.next()) {
            const QUuid uid(query.value(0).toString());
            writing.set.title = titleOfUndo(query.value(1).toString());
            if (!noted.contains(uid) && (!only || only->contains(uid))) { noted.append(uid); }
        }
        if (noted.isEmpty()) { return only || refuse(QString::fromLatin1(kNothingToUndo)); }
        for (const QUuid& uid : std::as_const(noted)) {
            std::optional<Stored> stored;
            if (!load(uid, stored)
                || (stored && !addHistory(writing, uid, stored->rev, LogAction::Edit, {}, writing.set.title))) {
                return false;
            }
        }
        return only || turnAnswer(group);
    }
    QString reason;
    if (!only && !laterChanges(group, result.blocking, reason)) { return false; }
    if (!result.blocking.isEmpty()) { return refuse(reason); }
    if (!m_replica && !findBroughtIn(writing, group)) { return false; }
    for (const Reversal& reversal : std::as_const(reversals)) {
        std::optional<Stored> stored;
        if (!load(reversal.uid, stored)) { return false; }
        if (!stored && only) { continue; }
        if (!stored) { return refuse(QStringLiteral("That contact is not in this log.")); }
        const bool deleted = reversal.first == LogAction::Add || reversal.first == LogAction::Restore;
        if (!changeContact(writing, *stored, deleted, reversal.fields, writing.set.title, nullptr)) { return false; }
    }
    return only || turnAnswer(group);
}

bool LogbookStore::turnAnswer(const QString& group)
{
    if (m_replica) { return true; } // The Core says which questions are open.
    QString answered = group;
    bool open = true;
    while (true) {
        QSqlQuery query(m_db);
        if (!ask(query, "SELECT undoes FROM changes WHERE group_id=? AND undoes IS NOT NULL LIMIT 1", {answered})) { return false; }
        if (!query.next()) { break; }
        answered = query.value(0).toString();
        open = !open;
    }
    QSqlQuery query(m_db);
    return open ? ask(query, "UPDATE questions SET undone_answer=answer,answer=NULL,answered_at=NULL "
                             "WHERE answer_group=? AND answer IS NOT NULL", {answered})
                : ask(query, "UPDATE questions SET answer=undone_answer,undone_answer=NULL,answered_at=? "
                             "WHERE answer_group=? AND answer IS NULL", {QDateTime::currentSecsSinceEpoch(), answered});
}

// Two devices can log one contact, when at least one of them could not see what
// the other had. Both stay in the log, and the operator is asked.
bool LogbookStore::askIfSame(const Writing& writing, qint64 newId)
{
    constexpr int kSameSeconds = 10 * 60;
    QSqlQuery query(m_db);
    if (!ask(query, QStringLiteral(
                 "SELECT n.uid,c.uid,n.callsign FROM contacts n JOIN contacts c ON c.callsign=n.callsign "
                 "AND c.utc BETWEEN n.utc-%1 AND n.utc+%1 AND c.id<>n.id AND c.deleted_at IS NULL "
                 "AND c.band=n.band AND c.mode_group=n.mode_group "
                 "JOIN changes h ON h.uid=c.uid AND h.kind='add' AND h.source NOT IN ('import','backup') "
                 "AND coalesce(h.device_id,'')<>? AND (h.offline<>0 OR ?) "
                 "WHERE n.id=? AND n.band<>'' AND n.mode_group<>'' ORDER BY abs(c.utc-n.utc),c.id LIMIT 1").arg(kSameSeconds),
             {writing.set.deviceId.isEmpty() ? QStringLiteral("") : writing.set.deviceId, writing.set.offline, newId})) {
        return false;
    }
    if (!query.next()) { return true; }
    const QJsonArray contacts{query.value(0).toString(), query.value(1).toString()};
    const QJsonObject details{{"call", query.value(2).toString()}};
    query.finish();
    return ask(query, "INSERT INTO questions(id,kind,contacts,details,asked_at) VALUES(?,?,?,?,?)",
               {text(QUuid::createUuid()), nameOf(QuestionKind::SameContact),
                QString::fromUtf8(QJsonDocument(contacts).toJson(QJsonDocument::Compact)),
                QString::fromUtf8(QJsonDocument(details).toJson(QJsonDocument::Compact)), writing.at});
}

ApplyResult LogbookStore::answerQuestion(const QUuid& id, const QString& choice, const QUuid& opId, const LogDevice& device)
{
    assertThread();
    using Status = ApplyResult::Status;
    m_error.clear();
    const auto refused = [this](const QString& reason) {
        fail(reason);
        ApplyResult result;
        result.status = Status::Refused;
        result.reason = reason;
        return result;
    };
    if (!m_db.isOpen() || m_damaged) { return refused(m_notice); }
    if (m_replica || !hasHistory()) { return refused(QStringLiteral("Questions are answered on the Core's logbook.")); }
    ChangeSet set;
    set.opId = opId;
    set.device = device.name;
    set.deviceId = device.id;
    bool answered = false;
    const ApplyResult result = write(set, {}, [&](Writing& writing, ApplyResult& outcome) {
        const auto refuse = [&](const char* reason) {
            outcome.status = Status::Refused;
            return fail(QString::fromLatin1(reason));
        };
        QSqlQuery query(m_db);
        if (!ask(query, "SELECT kind,contacts,answer FROM questions WHERE id=?", {text(id)})) { return false; }
        if (!query.next()) { return refuse("That question is no longer in the log."); }
        if (!query.value(2).isNull()) {
            answered = query.value(2).toString() == choice;
            return refuse("This question was already answered.");
        }
        const bool one = choice == "keepOne";
        if (query.value(0).toString() != nameOf(QuestionKind::SameContact) || (!one && choice != "keepBoth")) {
            return refuse("This question cannot be answered like that.");
        }
        const QJsonArray contacts = QJsonDocument::fromJson(query.value(1).toByteArray()).array();
        query.finish();
        std::optional<Stored> kept;
        std::optional<Stored> other;
        if (!load(QUuid(contacts.at(0).toString()), kept) || !load(QUuid(contacts.at(1).toString()), other)) { return false; }
        if (!kept || !other || kept->deleted() || other->deleted()) {
            return refuse("One of these contacts is no longer in the log.");
        }
        writing.set.title = (one ? QStringLiteral("Kept one contact with %1") : QStringLiteral("Kept both contacts with %1"))
                                .arg(kept->columns.call);
        if (one) {
            const QMap<QString, QString> has = fieldsOf(kept->record);
            QMap<QString, QString> blanks = fieldsOf(other->record);
            // These say something about another detail, and are only true with it.
            if (has.value("MODE") != blanks.value("MODE")) { blanks.remove("SUBMODE"); }
            if (has.contains("COUNTRY")) { blanks.remove(QString::fromLatin1(ContactFields::kCountryCorrected)); }
            blanks.removeIf([&has](const auto& field) { return has.contains(field.key()); });
            if (!changeContact(writing, *kept, false, blanks, writing.set.title, &outcome)
                || !changeContact(writing, *other, true, {}, writing.set.title, nullptr)) { return false; }
        } else {
            for (const Stored& contact : {*kept, *other}) {
                if (!addHistory(writing, contact.uid, contact.rev, LogAction::Edit, {}, writing.set.title)) { return false; }
            }
        }
        return ask(query, "UPDATE questions SET answer=?,answered_at=?,answer_group=?,undone_answer=NULL WHERE id=?",
                   {choice, writing.at, text(writing.set.groupId), text(id)});
    });
    if (!answered) { return result; }
    ApplyResult already;
    already.status = Status::AlreadyApplied;
    already.headSeq = headSeq();
    m_error.clear();
    return already;
}

QVector<LogChange> LogbookStore::readChanges(const QString& filter, const QVariantList& values)
{
    m_error.clear();
    QVector<LogChange> out;
    if (!hasHistory()) { return out; }
    QSqlQuery query(m_db);
    query.setForwardOnly(true);
    query.prepare("SELECT seq,uid,rev,kind,fields,at,device,source,group_id,op_id,undoes,title,made_at FROM changes " + filter);
    for (const QVariant& value : values) { query.addBindValue(value); }
    if (!query.exec()) {
        failDatabase(query.lastError(), false);
        return out;
    }
    while (query.next()) {
        LogChange change;
        change.seq = query.value(0).toLongLong();
        change.uid = QUuid(query.value(1).toString());
        change.rev = query.value(2).toLongLong();
        change.action = actionOf(query.value(3).toString());
        const QJsonObject fields = QJsonDocument::fromJson(query.value(4).toString().toUtf8()).object();
        for (auto it = fields.constBegin(); it != fields.constEnd(); ++it) {
            const QJsonArray pair = it.value().toArray();
            change.fields.insert(it.key(), {pair.at(0).toString(), pair.at(1).toString()});
        }
        change.at = QDateTime::fromSecsSinceEpoch(query.value(5).toLongLong(), QTimeZone::utc());
        change.device = query.value(6).toString();
        change.source = sourceOf(query.value(7).toString());
        change.groupId = QUuid(query.value(8).toString());
        change.opId = QUuid(query.value(9).toString());
        change.undoes = QUuid(query.value(10).toString());
        change.title = query.value(11).toString();
        change.madeAt = query.value(12).isNull() ? change.at
                                                 : QDateTime::fromSecsSinceEpoch(query.value(12).toLongLong(), QTimeZone::utc());
        out.append(change);
    }
    if (query.lastError().isValid()) { failDatabase(query.lastError(), false); }
    return out;
}

QVector<LogChange> LogbookStore::changesSince(qint64 seq, int limit)
{
    return readChanges("WHERE seq>? ORDER BY seq LIMIT ?", {seq, limit});
}

QVector<LogChange> LogbookStore::historyOf(const QUuid& uid)
{
    return readChanges("WHERE uid=? ORDER BY seq", {text(uid)});
}

QVector<LogGroup> LogbookStore::groups(int offset, int limit)
{
    m_error.clear();
    QVector<LogGroup> out;
    if (!hasHistory()) { return out; }
    {
        // With one min(), SQLite takes the other columns from that same row.
        QSqlQuery query(m_db);
        query.prepare(QStringLiteral("SELECT group_id,min(seq),count(DISTINCT CASE WHEN NOT %1 THEN uid END),"
                                     "title,device,source,at FROM changes GROUP BY group_id "
                                     "ORDER BY min(seq) DESC LIMIT ? OFFSET ?").arg(QLatin1StringView(kIsNote)));
        query.addBindValue(limit);
        query.addBindValue(offset);
        if (!query.exec()) {
            failDatabase(query.lastError(), false);
            return out;
        }
        while (query.next()) {
            LogGroup group;
            group.groupId = QUuid(query.value(0).toString());
            group.contacts = query.value(2).toInt();
            group.title = query.value(3).toString();
            group.device = query.value(4).toString();
            group.source = sourceOf(query.value(5).toString());
            group.at = QDateTime::fromSecsSinceEpoch(query.value(6).toLongLong(), QTimeZone::utc());
            out.append(group);
        }
    }
    for (LogGroup& group : out) {
        QVector<QUuid> blocking;
        if (!isUndone(text(group.groupId), group.undone)
            || (!group.undone && !laterChanges(text(group.groupId), blocking, group.cannotUndo))) {
            group.cannotUndo = m_error;
        } else if (group.undone) {
            group.cannotUndo = QString::fromLatin1(kAlreadyUndone);
        } else if (group.contacts == 0) {
            QSqlQuery query(m_db);
            const bool answer = ask(query, "SELECT 1 FROM changes WHERE group_id=? AND title<>? LIMIT 1",
                                    {text(group.groupId), QString::fromLatin1(kDeleteNotMade)}) && query.next();
            if (!answer) { group.cannotUndo = QString::fromLatin1(kNothingToUndo); }
        }
    }
    return out;
}

std::optional<LogContact> LogbookStore::contact(const QUuid& uid)
{
    m_error.clear();
    if (!hasHistory()) {
        // This layout does not hold identities, but each can be worked out.
        for (const ReadableContact& row : readableContacts()) {
            if (row.uid == uid) { return LogContact{row.contact.id, uid, row.rev, {}, row.contact.entry, row.adif}; }
        }
        return std::nullopt;
    }
    std::optional<Stored> stored;
    if (!load(uid, stored) || !stored) { return std::nullopt; }
    LogContact out{stored->id, uid, stored->rev, {}, completeEntry(stored->record).value_or(stored->columns),
                   stored->record};
    if (stored->deleted()) {
        out.deletedAt = QDateTime::fromSecsSinceEpoch(stored->deletedAt.toLongLong(), QTimeZone::utc());
    }
    return out;
}

qint64 LogbookStore::headSeq()
{
    if (!hasHistory()) { return 0; }
    QSqlQuery query(m_db);
    if (!query.exec("SELECT value FROM meta WHERE key='head_seq'") || !query.next()) {
        failDatabase(query.lastError(), false);
        return 0;
    }
    return query.value(0).toLongLong();
}

bool LogbookStore::undoReachesWavelog(const QUuid& groupId)
{
    if (!hasHistory()) { return false; }
    QSqlQuery query(m_db);
    return ask(query, QStringLiteral("SELECT 1 FROM changes WHERE group_id=? AND source=? AND kind<>'add' AND NOT %1 "
                                     "AND title NOT IN(?,?) LIMIT 1").arg(QLatin1StringView(kIsNote)),
               {text(groupId), NereusSDR::nameOf(LogSource::Wavelog), QString::fromLatin1(kFilledFromWavelog),
                QString::fromLatin1(kBroughtFromWavelog)}) && query.next();
}

bool LogbookStore::hasApplied(const QUuid& opId)
{
    if (!hasHistory()) { return false; }
    QSqlQuery query(m_db);
    return ask(query, "SELECT 1 FROM applied_ops WHERE op_id=?", {text(opId)}) && query.next();
}

QSet<QUuid> LogbookStore::contactsIn(const QUuid& groupId)
{
    QSet<QUuid> out;
    if (!hasHistory()) { return out; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT DISTINCT uid FROM changes WHERE group_id=?", {text(groupId)})) { return out; }
    while (query.next()) { out.insert(QUuid(query.value(0).toString())); }
    return out;
}

QString LogbookStore::nameOf(LogAction action) { return NereusSDR::nameOf(action); }
QString LogbookStore::nameOf(LogSource source) { return NereusSDR::nameOf(source); }
std::optional<LogAction> LogbookStore::actionNamed(const QString& name)
{
    for (const ActionName& known : kActions) {
        if (name == QLatin1StringView(known.name)) { return known.action; }
    }
    return std::nullopt;
}
QString LogbookStore::nameOf(QuestionKind kind) { return NereusSDR::nameOf(kind); }
LogSource LogbookStore::sourceNamed(const QString& name) { return sourceOf(name); }
std::optional<QuestionKind> LogbookStore::questionNamed(const QString& name)
{
    for (const KindName& known : kKinds) {
        if (name == QLatin1StringView(known.name)) { return known.kind; }
    }
    return std::nullopt;
}
QMap<QString, QString> LogbookStore::fieldsIn(const QByteArray& record) { return fieldsOf(record); }
QByteArray LogbookStore::recordFrom(const QMap<QString, QString>& fields) { return recordOf(fields); }

QString LogbookStore::book()
{
    m_error.clear();
    if (!hasHistory() || (m_newBookDue && !startNewBook())) { return {}; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT value FROM meta WHERE key='book'") || !query.next()) { return {}; }
    return query.value(0).toString();
}

bool LogbookStore::startNewBook()
{
    m_newBookDue = false; // begin() would come back here.
    if (beginRows()) {
        if (LogbookSchema::makeCoresOwn(m_db)) {
            if (commit(false)) { return true; }
        } else {
            m_db.rollback();
            fail("The logbook could not be given its own identity. Check that its disk has room and can be written.");
        }
    }
    m_newBookDue = true;
    return false;
}

LogbookStore::Counts LogbookStore::counts(const QString& destination)
{
    Counts out;
    if (!m_db.isOpen()) { return out; }
    {
        QSqlQuery query(m_db);
        const QString kept = hasHistory() ? " WHERE deleted_at IS NULL" : "";
        if (ask(query, "SELECT count(*) FROM contacts" + kept) && query.next()) { out.contacts = query.value(0).toLongLong(); }
    }
    PendingUpload pending;
    if (!destination.isEmpty() && nextUpload(destination, pending)) { out.waiting = pending.count; }
    return out;
}

QVector<LogbookStore::CopyRow> LogbookStore::rowsToCopy(qint64 afterNumber, int limit)
{
    m_error.clear();
    QVector<CopyRow> out;
    if (!hasHistory()) { return out; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT id,uid,rev,deleted_at,adif FROM contacts WHERE id>? ORDER BY id LIMIT ?",
             {afterNumber, limit})) { return out; }
    while (query.next()) {
        CopyRow row{query.value(0).toLongLong(), QUuid(query.value(1).toString()), query.value(2).toLongLong(), {},
                    query.value(4).toByteArray()};
        if (!query.value(3).isNull()) {
            row.deletedAt = QDateTime::fromSecsSinceEpoch(query.value(3).toLongLong(), QTimeZone::utc());
        }
        out.append(row);
    }
    if (query.lastError().isValid()) { failDatabase(query.lastError(), false); }
    return out;
}

bool LogbookStore::differencesFrom(const QString& copyPath, QVector<ContactChange>& changes, int& leftOut)
{
    changes.clear();
    leftOut = 0;
    m_error.clear();
    if (!m_db.isOpen() || m_damaged) { return fail(m_notice); }
    if (refusedAsDamaged()) { return false; }
    if (!hasHistory()) { return fail("A backup can be restored once this logbook is upgraded."); }
    QSet<QUuid> held;
    QString reason;
    const bool read = LogbookSchema::readCopy(copyPath, [&](const QUuid& uid, const QByteArray& adif) {
        held.insert(uid);
        std::optional<Stored> stored;
        if (!load(uid, stored)) { return false; }
        if (stored && !stored->deleted() && stored->record == adif) { return true; }
        const QMap<QString, QString> wanted = fieldsOf(adif);
        const bool complete = completeEntry(adif).has_value() && adif.size() <= kLargestContact;
        if (!stored) {
            if (complete) {
                changes.append({uid, LogAction::Add, 0, wanted});
            } else {
                ++leftOut;
            }
            return true;
        }
        QMap<QString, QString> different;
        const QMap<QString, QString> now = fieldsOf(stored->record);
        for (auto it = wanted.cbegin(); it != wanted.cend(); ++it) {
            if (now.value(it.key()) != it.value()) { different.insert(it.key(), it.value()); }
        }
        for (auto it = now.cbegin(); it != now.cend(); ++it) {
            if (!wanted.contains(it.key())) { different.insert(it.key(), QString()); }
        }
        if (!different.isEmpty() && !complete) {
            ++leftOut;
        } else if (stored->deleted()) {
            changes.append({uid, LogAction::Restore, stored->rev, different});
        } else if (!different.isEmpty()) {
            changes.append({uid, LogAction::Edit, stored->rev, different});
        }
        return true;
    }, &reason);
    if (!read) { return m_error.isEmpty() ? fail(reason) : false; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT uid,rev FROM contacts WHERE deleted_at IS NULL ORDER BY id")) { return false; }
    while (query.next()) {
        const QUuid uid(query.value(0).toString());
        if (!held.contains(uid)) { changes.append({uid, LogAction::Delete, query.value(1).toLongLong(), {}}); }
    }
    return !query.lastError().isValid() || failDatabase(query.lastError(), false);
}

bool LogbookStore::importAdif(const QString& path, ImportResult& result)
{
    result = {};
    QString reason;
    const auto contacts = AdifLog::read(path, &reason);
    if (!reason.isEmpty()) { return fail(reason); }
    return importContacts(contacts, result);
}

// Where new contacts wait in a log that is still as the first version made it.
// The destination contains only the API endpoint and station ID.
bool LogbookStore::ensureQueue()
{
    QSqlQuery query(m_db);
    if (!query.exec("CREATE TABLE IF NOT EXISTS wavelog_pending ("
                    "destination TEXT NOT NULL, contact_id INTEGER NOT NULL REFERENCES contacts(id),"
                    "PRIMARY KEY(destination,contact_id))")) {
        return failDatabase(query.lastError(), false);
    }
    return true;
}

bool LogbookStore::nextUpload(const QString& destination, PendingUpload& pending, qint64 afterId)
{
    pending = {};
    if (refusedAsDamaged()) { return false; }
    const bool history = hasHistory();
    if (history ? !takeOlderQueue() : !ensureQueue()) { return false; }
    QSqlQuery query(m_db);
    // A contact deleted before it was sent waits, in case it is restored.
    const QString waiting = history
        ? QStringLiteral("FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                         "WHERE q.service='wavelog' AND q.destination=? AND (c.deleted_at IS NULL OR q.action='remove')")
        : QStringLiteral("FROM wavelog_pending p JOIN contacts c ON c.id=p.contact_id WHERE p.destination=?");
    if (!ask(query, "SELECT c.id,c.adif,(SELECT count(*) " + waiting + ") " + waiting + " AND c.id>? ORDER BY c.id LIMIT 1",
             {destination, destination, afterId})) { return false; }
    if (query.next()) {
        pending.id = query.value(0).toLongLong();
        pending.adif = QString::fromUtf8(query.value(1).toByteArray());
        pending.count = query.value(2).toInt();
    }
    return !query.lastError().isValid() || failDatabase(query.lastError(), false);
}

LogbookStore::SaveResult LogbookStore::saveContact(const LogEntry& entry, bool allowSimilar,
                                                  const QString& destination, qint64* savedId)
{
    ImportResult result;
    qint64 internalId = 0;
    if (!savedId) { savedId = &internalId; }
    *savedId = 0;
    if (!insertContacts({entry}, result, allowSimilar, destination, savedId)) {
        return SaveResult::Error;
    }
    if (result.duplicates) { return SaveResult::Identical; }
    return result.inserted ? SaveResult::Saved : SaveResult::Similar;
}

bool LogbookStore::importContacts(const QVector<LogEntry>& contacts, ImportResult& result)
{
    return insertContacts(contacts, result, true);
}

bool LogbookStore::insertContacts(const QVector<LogEntry>& contacts, ImportResult& result,
                                  bool allowSimilar, const QString& destination, qint64* savedId)
{
    result = {};
    m_error.clear();
    if (contacts.isEmpty()) { return fail("No contacts found in the ADIF file."); }
    if (!begin()) { return false; }
    const auto rollback = [this](const QString& reason) {
        m_db.rollback();
        return fail(reason);
    };
    const bool live = savedId != nullptr;
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = set.opId;
    set.source = live ? LogSource::Operator : LogSource::Import;
    set.title = live ? QStringLiteral("Logged %1").arg(contacts.first().call.trimmed().toUpper())
                     : QStringLiteral("Imported contacts");
    Writing writing(set, destination, m_db);
    writing.adding = true;
    if (!startWriting(writing)) { return rollback(m_error); }
    ImportResult pending;
    qint64 id = 0;
    for (const LogEntry& entry : contacts) {
        if (!entry.isValid() || !entry.timeOn.isValid()) {
            return rollback("A contact is missing its callsign or a valid date. Nothing was imported.");
        }
        const QByteArray record = entry.toAdifRecord().toUtf8();
        if (record.size() > kLargestContact) {
            return rollback("A contact exceeds the 144 KiB sync limit. Nothing was saved.");
        }
        // Until every writer sends identities, the other side knows this contact
        // only by its ADIF text. An identity made from that text is the same on
        // a device and on the Core.
        const QUuid uid = LogbookSchema::identityFor(record);
        Match match;
        if (!findMatch(uid, record, entry, match)) { return rollback(m_error); }
        if (match.identical && match.deleted && live) {
            // The operator has logged it again, so it comes out of Deleted.
            std::optional<Stored> stored;
            if (!load(match.uid, stored)
                || !changeContact(writing, *stored, false, {}, writing.set.title, nullptr)
                || !queue(writing, {match.uid, LogAction::Restore, stored->rev, {}}, true, {})) {
                return rollback(m_error);
            }
            id = stored->id;
            ++pending.inserted;
            continue;
        }
        if (match.identical) {
            ++pending.duplicates;
            continue;
        }
        // A time match can be a second contact or an updated confirmation.
        // Report these to the operator and retain both records.
        if (match.similar) {
            // Release the write lock before asking about a single live contact.
            if (!allowSimilar) {
                if (!m_db.rollback()) { return failDatabase(m_db.lastError()); }
                result.similar = 1;
                return true;
            }
            ++pending.similar;
        }
        if (!addContact(writing, uid, record, entry, live, id)) { return rollback(m_error); }
        ++pending.inserted;
    }
    if (!finishWriting(writing)) { return rollback(m_error); }
    if (!commit(true)) { return false; }
    if (savedId && pending.inserted) { *savedId = id; }
    result = pending;
    return true;
}

bool LogbookStore::configureReplica()
{
    QSqlQuery query(m_db);
    const bool history = m_schema >= LogbookSchema::kVersion;
    if (query.exec(history ? "SELECT 1 FROM core_cursor WHERE singleton=1 AND NOT EXISTS(SELECT 1 FROM pending_core) "
                             "AND (SELECT CAST(value AS INTEGER) FROM meta WHERE key='head_seq')>=" + QString::number(kOwnNumbers)
                           : QStringLiteral("SELECT 1 FROM core_cursor WHERE singleton=1"))
        && query.next()) { return true; }
    query.finish();
    if (!begin()) { return false; }
    auto rollback = qScopeGuard([this, &query] {
        query.finish();
        m_db.rollback();
    });
    if (!ask(query, "CREATE TABLE IF NOT EXISTS pending_core("
                    "contact_id INTEGER PRIMARY KEY REFERENCES contacts(id),live INTEGER NOT NULL)")
        || !ask(query, "CREATE TABLE IF NOT EXISTS core_cursor("
                       "singleton INTEGER PRIMARY KEY CHECK(singleton=1),book TEXT NOT NULL,seq INTEGER NOT NULL)")
        || !ask(query, "INSERT OR IGNORE INTO core_cursor VALUES(1,'',0)")) { return false; }
    if (m_schema >= LogbookSchema::kVersion) {
        // What waited before there was an outbox moves there, once.
        if (!ask(query, "SELECT c.uid,c.adif,p.live,c.callsign FROM pending_core p JOIN contacts c ON c.id=p.contact_id "
                        "WHERE c.deleted_at IS NULL ORDER BY p.contact_id")) { return false; }
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        QVector<Queued> imported;
        QVector<QPair<QString, Queued>> logged;
        while (query.next()) {
            const QByteArray record = query.value(1).toByteArray();
            const Queued item{{QUuid(query.value(0).toString()), LogAction::Add, 0, fieldsOf(record)}, query.value(2).toBool(), record};
            if (item.live) {
                logged.append({query.value(3).toString(), item});
            } else {
                imported.append(item);
            }
        }
        if (query.lastError().isValid()) { return failDatabase(query.lastError()); }
        const auto add = [&](const QString& title, LogSource source, const QVector<Queued>& items) {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.groupId = set.opId;
            set.source = source;
            set.title = title;
            return addToOutbox(set, items, now);
        };
        for (const auto& [call, item] : std::as_const(logged)) {
            if (!add(QStringLiteral("Logged %1").arg(call), LogSource::Operator, {item})) { return false; }
        }
        if (!add(QStringLiteral("Imported contacts"), LogSource::Import, imported)
            || !ask(query, "INSERT OR IGNORE INTO outbox_base(uid,rev) SELECT uid,0 FROM outbox_contacts WHERE adif IS NOT NULL")
            || !ask(query, "DELETE FROM pending_core")
            || !ask(query, "UPDATE meta SET value=? WHERE key='head_seq' AND CAST(value AS INTEGER)<?",
                    {QString::number(kOwnNumbers), kOwnNumbers})) { return false; }
    }
    query.finish();
    rollback.dismiss();
    return commit(true);
}

std::optional<QString> LogbookStore::meta(const char* key)
{
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT value FROM meta WHERE key=?", {QString::fromLatin1(key)}) || !query.next()) { return std::nullopt; }
    return query.value(0).toString();
}

bool LogbookStore::setMeta(const char* key, const QString& value)
{
    QSqlQuery query(m_db);
    return ask(query, "INSERT OR REPLACE INTO meta(key,value) VALUES(?,?)", {QString::fromLatin1(key), value});
}

bool LogbookStore::keepBase(const Writing& writing, const QUuid& uid, const Stored* before)
{
    if (!m_replica || !writing.forCore || m_schema == 1) { return true; }
    QSqlQuery query(m_db);
    return ask(query, "INSERT OR IGNORE INTO outbox_base(uid,rev,deleted_at,adif) VALUES(?,?,?,?)",
               before ? QVariantList{text(uid), before->rev, before->deletedAt, before->record}
                      : QVariantList{text(uid), 0, QVariant(), QVariant()});
}

bool LogbookStore::queue(Writing& writing, ContactChange change, bool live, const QByteArray& record)
{
    if (!m_replica || !writing.forCore || m_schema == 1) { return true; }
    // The Core counts revisions without the changes that wait here, so the
    // latest that this one can have been based on is the Core's.
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT rev FROM outbox_base WHERE uid=?", {text(change.uid)})) { return false; }
    if (query.next()) { change.baseRev = std::min(change.baseRev, query.value(0).toLongLong()); }
    writing.queued.append({std::move(change), live, record});
    return true;
}

bool LogbookStore::sendQueued(Writing& writing)
{
    if (writing.set.undoes.isNull()) { return writing.queued.isEmpty() || addToOutbox(writing.set, writing.queued, writing.at); }
    // The Core works out for itself what an undo changes.
    ChangeSet set = writing.set;
    set.changes.clear();
    if (!set.madeAt.isValid()) { set.madeAt = QDateTime::fromSecsSinceEpoch(writing.at, QTimeZone::utc()); }
    QSqlQuery query(m_db);
    if (!ask(query, "INSERT INTO outbox(op_id,group_id,change_set,queued_at) VALUES(?,?,?,?)",
             {text(set.opId), text(set.groupId),
              QString::fromUtf8(QJsonDocument(LogbookWire::toJson(set)).toJson(QJsonDocument::Compact)), writing.at})) {
        return false;
    }
    const qint64 row = query.lastInsertId().toLongLong();
    return ask(query, "INSERT INTO outbox_contacts(outbox_id,uid,live) SELECT DISTINCT ?,uid,0 FROM changes WHERE op_id=?",
               {row, text(set.opId)});
}

// The Core takes only so much at once. What is over that goes in further sets
// of the same group, so Undo still reverses all of it.
bool LogbookStore::addToOutbox(const ChangeSet& set, const QVector<Queued>& queued, qint64 at)
{
    ChangeSet part = set;
    if (!part.madeAt.isValid()) { part.madeAt = QDateTime::fromSecsSinceEpoch(at, QTimeZone::utc()); }
    QSqlQuery query(m_db);
    int parts = 0;
    for (qsizetype next = 0; next < queued.size(); ++parts) {
        part.changes.clear();
        part.opId = parts == 0 ? set.opId : QUuid::createUuidV5(set.opId, QByteArray::number(parts));
        const qsizetype first = next;
        qsizetype bytes = 0;
        while (next < queued.size() && next - first < kBatch) {
            ChangeSet one;
            one.changes = {queued.at(next).change};
            const qsizetype size = QJsonDocument(LogbookWire::toJson(one)).toJson(QJsonDocument::Compact).size();
            if (size > kLargestOne) { return fail(QString::fromLatin1(kTooLarge)); }
            if (next > first && bytes + size > kLargestSet) { break; }
            bytes += size;
            part.changes.append(queued.at(next).change);
            ++next;
        }
        if (!ask(query, "INSERT INTO outbox(op_id,group_id,change_set,queued_at) VALUES(?,?,?,?)",
                 {text(part.opId), text(part.groupId),
                  QString::fromUtf8(QJsonDocument(LogbookWire::toJson(part)).toJson(QJsonDocument::Compact)), at})) {
            return false;
        }
        const qint64 row = query.lastInsertId().toLongLong();
        for (qsizetype i = first; i < next; ++i) {
            const Queued& item = queued.at(i);
            if (!ask(query, "INSERT INTO outbox_contacts(outbox_id,uid,live,adif) VALUES(?,?,?,?) "
                            "ON CONFLICT(outbox_id,uid) DO NOTHING",
                     {row, text(item.change.uid), item.live ? 1 : 0, item.record.isEmpty() ? QVariant() : QVariant(item.record)})) {
                return false;
            }
        }
        QThread::yieldCurrentThread();
    }
    return true;
}

bool LogbookStore::removeFromOutbox(const QVector<qint64>& rows)
{
    QSqlQuery query(m_db);
    for (const qint64 row : rows) {
        if (!ask(query, "DELETE FROM outbox_contacts WHERE outbox_id=?", {row})
            || !ask(query, "DELETE FROM outbox WHERE id=?", {row})) { return false; }
    }
    return true;
}

bool LogbookStore::needsCopy()
{
    return m_replica && hasHistory() && (!meta(kCoreSeq) || book().isEmpty());
}

int LogbookStore::waitingForCore()
{
    if (!m_replica || !m_db.isOpen() || m_damaged) { return 0; }
    QSqlQuery query(m_db);
    const QString sql = hasHistory()
        ? "SELECT coalesce(sum(CASE WHEN json_extract(o.change_set,'$.undoes')<>'' THEN 1 "
          "ELSE (SELECT count(*) FROM outbox_contacts c WHERE c.outbox_id=o.id) END),0) FROM outbox o WHERE o.confirmed=0"
        : "SELECT count(*) FROM pending_core";
    return ask(query, sql) && query.next() ? query.value(0).toInt() : 0;
}

bool LogbookStore::markOffline()
{
    if (!m_replica || !hasHistory()) { return true; }
    QSqlQuery query(m_db);
    return ask(query, "UPDATE outbox SET offline=1 WHERE offline=0 AND confirmed=0");
}

bool LogbookStore::exchangeRequest(QJsonObject& request, int mostChanges)
{
    m_error.clear();
    if (!m_replica) { return fail("A Core logbook cannot be used as a client copy."); }
    if (refusedAsDamaged()) { return false; }
    if (!hasHistory()) { return fail(m_notice); }
    const std::optional<QString> after = meta(kCoreSeq);
    if (!after) { return fail(m_error.isEmpty() ? QStringLiteral("This copy of the logbook is not complete.") : m_error); }
    QJsonArray changes;
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT change_set,offline FROM outbox WHERE confirmed=0 ORDER BY id LIMIT ?",
             {std::clamp(mostChanges, 0, LogbookWire::kMaxContacts)})) { return false; }
    qsizetype contacts = 0;
    qsizetype bytes = 0;
    while (query.next()) {
        const QByteArray text = query.value(0).toByteArray();
        QJsonObject change = QJsonDocument::fromJson(text).object();
        contacts += change.value("contacts").toArray().size();
        bytes += text.size();
        if (!changes.isEmpty() && (contacts > LogbookWire::kMaxContacts || bytes > kLargestSend)) { break; }
        if (query.value(1).toBool()) { change.insert("offline", true); }
        changes.append(change);
    }
    if (query.lastError().isValid()) { return failDatabase(query.lastError(), false); }
    request = {{"v", LogbookWire::kVersion}, {"type", "exchange"}, {"book", book()}, {"after", after->toLongLong()},
               {"changes", changes}};
    // The name of the last change that came from the Core, where this copy has
    // it. A Core with another one under that number has an older log now.
    if (!ask(query, "SELECT op_id FROM changes WHERE seq=? AND op_id IS NOT NULL", {after->toLongLong()})) { return false; }
    if (query.next()) { request.insert("last", query.value(0).toString()); }
    return m_error.isEmpty();
}

bool LogbookStore::startReceiving(Writing& writing)
{
    writing.forCore = false;
    if (!startWriting(writing)) { return false; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT coalesce(max(id),0)+1 FROM contacts") || !query.next()) { return false; }
    writing.nextId = query.value(0).toLongLong();
    return true;
}

bool LogbookStore::finishReceiving(Writing& writing)
{
    // What waits is numbered again, so the number always moves on.
    ++writing.seq;
    ++writing.written;
    return finishWriting(writing);
}

bool LogbookStore::putInPlace(const Writing& writing, const QUuid& uid, qint64& id)
{
    if (writing.nextId == 0) { return true; }
    qint64 wanted = writing.ids.value(uid, 0);
    QSqlQuery query(m_db);
    if (wanted == 0) {
        // The highest there is may be one that was taken out for a moment.
        if (!ask(query, "SELECT max(?,coalesce(max(id),0)+1) FROM contacts WHERE id<>?", {writing.nextId, id}) || !query.next()) {
            return false;
        }
        wanted = query.value(0).toLongLong();
    }
    if (wanted == id) { return true; }
    if (!ask(query, "UPDATE contacts SET id=? WHERE id=?", {wanted, id})) { return false; }
    id = wanted;
    return true;
}

bool LogbookStore::putContact(Writing& writing, const QUuid& uid, qint64 rev, const QVariant& deletedAt,
                              const QByteArray& record)
{
    std::optional<Stored> stored;
    if (!load(uid, stored)) { return false; }
    const auto columns = LogbookSchema::searchColumns(
        completeEntry(record).value_or(stored ? stored->columns : LogEntry()));
    QSqlQuery query(m_db);
    qint64 id = stored ? stored->id : 0;
    if (stored) {
        QString sql = "UPDATE contacts SET adif=?";
        QVariantList values{record};
        for (const auto& column : columns) {
            sql += "," + column.first + "=?";
            values << column.second;
        }
        if (!ask(query, sql + " WHERE id=?", values + QVariantList{id})) { return false; }
    } else {
        int at = 0;
        writing.insert.bindValue(at++, text(uid));
        writing.insert.bindValue(at++, record);
        for (const auto& column : columns) { writing.insert.bindValue(at++, column.second); }
        if (!writing.insert.exec()) { return failDatabase(writing.insert.lastError()); }
        id = writing.insert.lastInsertId().toLongLong();
        if (!putInPlace(writing, uid, id)) { return false; }
    }
    return ask(query, "UPDATE contacts SET rev=?,deleted_at=? WHERE id=?", {rev, deletedAt, id});
}

bool LogbookStore::backToCore(Writing& writing, const QUuid& uid)
{
    const QString name = text(uid);
    QSqlQuery query(m_db);
    if (!ask(query, QStringLiteral("DELETE FROM changes WHERE uid=? AND ") + QLatin1StringView(kIsOwn), {name})
        || !ask(query, "SELECT rev,deleted_at,adif FROM outbox_base WHERE uid=?", {name})) { return false; }
    if (!query.next()) { return true; } // It is as the Core has it.
    const qint64 rev = query.value(0).toLongLong();
    const QVariant deletedAt = query.value(1);
    const QVariant record = query.value(2);
    query.finish();
    if (!record.isNull()) {
        if (!putContact(writing, uid, rev, deletedAt, record.toByteArray())) { return false; }
    } else {
        std::optional<Stored> stored;
        if (!load(uid, stored)) { return false; }
        if (stored) { writing.ids.insert(uid, stored->id); }
        if (!ask(query, "DELETE FROM contacts WHERE uid=?", {name})) { return false; }
    }
    return ask(query, "DELETE FROM outbox_base WHERE uid=?", {name});
}

bool LogbookStore::addReceived(Writing& writing, const LogChange& change, bool& missing)
{
    QJsonObject fields;
    for (auto it = change.fields.cbegin(); it != change.fields.cend(); ++it) {
        fields.insert(it.key(), QJsonArray{it.value().first, it.value().second});
    }
    const qint64 at = change.at.toSecsSinceEpoch();
    const QVariantList values{change.seq, text(change.uid), change.rev, NereusSDR::nameOf(change.action),
                              QString::fromUtf8(QJsonDocument(fields).toJson(QJsonDocument::Compact)), at,
                              textOrNull(change.device), NereusSDR::nameOf(change.source), text(change.groupId),
                              text(change.opId), textOrNull(change.undoes), textOrNull(change.title), QVariant(),
                              change.madeAt.isValid() ? QVariant(change.madeAt.toSecsSinceEpoch()) : QVariant(), 0};
    for (int i = 0; i < values.size(); ++i) { writing.history.bindValue(i, values.at(i)); }
    if (!writing.history.exec()) { return failDatabase(writing.history.lastError()); }
    std::optional<Stored> stored;
    if (!load(change.uid, stored)) { return false; }
    // A whole copy can be newer than the changes that follow it.
    if (stored && change.rev <= stored->rev) { return true; }
    if (!stored && change.action != LogAction::Add) {
        missing = true;
        return true;
    }
    if (stored && change.rev != stored->rev + 1) {
        missing = true;
        return true;
    }
    if (!stored) {
        QMap<QString, QString> added;
        for (auto it = change.fields.cbegin(); it != change.fields.cend(); ++it) { added.insert(it.key(), it.value().second); }
        return putContact(writing, change.uid, change.rev, QVariant(), recordOf(added));
    }
    QByteArray record = stored->record;
    for (auto it = change.fields.cbegin(); it != change.fields.cend(); ++it) { setField(record, it.key(), it.value().second); }
    const QVariant deletedAt = change.action == LogAction::Delete ? QVariant(at)
        : change.action == LogAction::Edit                        ? stored->deletedAt
                                                                  : QVariant();
    return putContact(writing, change.uid, change.rev, deletedAt, record);
}

// Does what is still in the outbox for these contacts again, on top of what the
// Core has now.
bool LogbookStore::changeAgain(Writing& writing, const QSet<QUuid>& uids)
{
    QMap<qint64, QSet<QUuid>> rows;
    QSqlQuery query(m_db);
    for (const QUuid& uid : uids) {
        const QString name = text(uid);
        if (!ask(query, "SELECT outbox_id FROM outbox_contacts WHERE uid=?", {name})) { return false; }
        bool waits = false;
        while (query.next()) {
            rows[query.value(0).toLongLong()].insert(uid);
            waits = true;
        }
        if (!waits) { continue; }
        std::optional<Stored> stored;
        if (!load(uid, stored)
            || !ask(query, "INSERT OR REPLACE INTO outbox_base(uid,rev,deleted_at,adif) VALUES(?,?,?,?)",
                    stored ? QVariantList{name, stored->rev, stored->deletedAt, stored->record}
                           : QVariantList{name, 0, QVariant(), QVariant()})) {
            return false;
        }
    }
    const qint64 now = writing.at;
    for (auto row = rows.cbegin(); row != rows.cend(); ++row) {
        if (!ask(query, "SELECT change_set,queued_at,offline FROM outbox WHERE id=?", {row.key()}) || !query.next()) { return false; }
        const std::optional<ChangeSet> set =
            LogbookWire::changeSetFrom(QJsonDocument::fromJson(query.value(0).toByteArray()).object());
        if (!set) { continue; }
        writing.set = *set;
        writing.set.offline = query.value(2).toBool();
        if (writing.set.groupId.isNull()) { writing.set.groupId = writing.set.opId; }
        writing.at = query.value(1).toLongLong();
        QSet<QUuid> left;
        for (const QUuid& uid : row.value()) {
            // The Core may have done it already, and is only still to say so.
            if (!ask(query, QStringLiteral("SELECT 1 FROM changes WHERE uid=? AND op_id=? AND NOT ") + QLatin1StringView(kIsOwn),
                     {text(uid), text(writing.set.opId)})) { return false; }
            if (!query.next()) { left.insert(uid); }
        }
        ApplyResult result;
        if (!writing.set.undoes.isNull()) {
            if (!left.isEmpty() && !undoGroup(writing, result, &left)) { return false; }
            continue;
        }
        for (const ContactChange& change : set->changes) {
            if (!left.contains(change.uid)) { continue; }
            result = {};
            bool ok = false;
            if (change.action == LogAction::Add) {
                if (!ask(query, "SELECT adif,live FROM outbox_contacts WHERE outbox_id=? AND uid=?", {row.key(), text(change.uid)})
                    || !query.next()) { return false; }
                const QByteArray record = query.value(0).isNull() ? recordOf(change.fields) : query.value(0).toByteArray();
                const std::optional<LogEntry> entry = completeEntry(record);
                qint64 id = 0;
                ok = !entry || addContact(writing, change.uid, record, *entry, query.value(1).toBool(), id);
            } else {
                // Here it can be refused, as the Core will when it gets there.
                ok = applyChange(writing, change, result) || result.status == ApplyResult::Status::Refused;
            }
            if (!ok) { return false; }
        }
    }
    writing.at = now;
    m_error.clear();
    return true;
}

// Keeps these contacts for Backups, which offers to add them to the log.
bool LogbookStore::keepOnlyHere(const QString& which, const QVariantList& values)
{
    QSqlQuery query(m_db);
    return ask(query, "CREATE TABLE IF NOT EXISTS only_here(uid TEXT PRIMARY KEY,callsign TEXT NOT NULL,utc INTEGER NOT NULL,"
                      "band TEXT,mode TEXT,adif BLOB NOT NULL,left_out INTEGER NOT NULL DEFAULT 0)")
        && ask(query, "INSERT INTO only_here(uid,callsign,utc,band,mode,adif) "
                      "SELECT c.uid,c.callsign,c.utc,c.band,c.mode,c.adif FROM contacts c WHERE " + which
                          + " ON CONFLICT(uid) DO UPDATE SET callsign=excluded.callsign,utc=excluded.utc,band=excluded.band,"
                            "mode=excluded.mode,adif=excluded.adif,left_out=0", values);
}

// What the Core said of each change that was sent. `touched` are the contacts
// that no longer have it waiting.
bool LogbookStore::settle(Writing& writing, const QJsonArray& results, bool complete, QSet<QUuid>& touched, Received& out)
{
    Q_UNUSED(writing);
    QSqlQuery query(m_db);
    QVector<qint64> gone;
    QSet<QString> stopped;
    const auto aboutWhat = [&](qint64 row, const QJsonObject& set, QString& words) {
        if (!ask(query, "SELECT c.callsign FROM outbox_contacts o JOIN contacts c ON c.uid=o.uid WHERE o.outbox_id=? ORDER BY o.id",
                 {row})) { return false; }
        QStringList calls;
        while (query.next()) { calls << query.value(0).toString(); }
        words = calls.isEmpty()    ? set.value("title").toString()
            : calls.size() == 1    ? calls.first()
                                   : QStringLiteral("%1 and %2 more").arg(calls.first()).arg(calls.size() - 1);
        if (words.isEmpty()) { words = QStringLiteral("A change"); }
        return true;
    };
    for (const QJsonValue& item : results) {
        const QString status = item["status"].toString();
        if (status == "failed") {
            out.failed = true;
            continue;
        }
        if (!ask(query, "SELECT id,change_set,group_id FROM outbox WHERE op_id=?", {item["op"].toString()})) { return false; }
        if (!query.next()) { continue; }
        const qint64 row = query.value(0).toLongLong();
        const QJsonObject set = QJsonDocument::fromJson(query.value(1).toByteArray()).object();
        const QString group = query.value(2).toString();
        QString words;
        if ((status == "kept" || status == "refused") && !aboutWhat(row, set, words)) { return false; }
        const QString reason = item["reason"].toString();
        if (status == "applied" || status == "already" || status == "kept") {
            if (status == "kept") { out.notices << QStringLiteral("%1: %2").arg(words, reason); }
            if (!ask(query, "UPDATE outbox SET confirmed=1 WHERE id=?", {row})) { return false; }
            continue;
        }
        if (status != "refused") { continue; }
        gone.append(row);
        if (!ask(query, "DELETE FROM applied_ops WHERE op_id=?", {item["op"].toString()})) { return false; }
        bool undone = false;
        const bool import = set.value("source").toString() == NereusSDR::nameOf(LogSource::Import);
        if (stopped.contains(group)) { continue; }
        if (import && !isUndone(group, undone)) { return false; }
        if (!undone) {
            out.notices << QStringLiteral("%1: %2").arg(words, reason);
            // What the Core will not have is only on this computer then.
            if (!ask(query, "SELECT count(*) FROM outbox_contacts o JOIN outbox_base b ON b.uid=o.uid JOIN contacts c ON c.uid=o.uid "
                            "WHERE o.outbox_id=? AND b.adif IS NULL AND c.deleted_at IS NULL", {row}) || !query.next()) { return false; }
            if (query.value(0).toInt() > 0
                && !keepOnlyHere("c.uid IN (SELECT o.uid FROM outbox_contacts o JOIN outbox_base b ON b.uid=o.uid "
                                 "WHERE o.outbox_id=? AND b.adif IS NULL) AND c.deleted_at IS NULL", {row})) { return false; }
            continue;
        }
        // Someone undid the import while it was still being sent. None of the
        // rest of it can be saved.
        stopped.insert(group);
        if (!ask(query, "SELECT id FROM outbox WHERE group_id=? AND confirmed=0", {group})) { return false; }
        while (query.next()) {
            if (!gone.contains(query.value(0).toLongLong())) { gone.append(query.value(0).toLongLong()); }
        }
        if (!ask(query, QStringLiteral("SELECT count(DISTINCT uid) FROM changes WHERE group_id=? AND kind='add' AND NOT ")
                            + QLatin1StringView(kIsOwn), {group}) || !query.next()) { return false; }
        out.notices << QStringLiteral("The import stopped because it was undone. %1 contacts had been added, and are in Deleted.")
                           .arg(query.value(0).toLongLong());
    }
    if (complete) {
        if (!ask(query, "SELECT id FROM outbox WHERE confirmed=1")) { return false; }
        while (query.next()) { gone.append(query.value(0).toLongLong()); }
    }
    for (const qint64 row : std::as_const(gone)) {
        if (!ask(query, "SELECT uid FROM outbox_contacts WHERE outbox_id=?", {row})) { return false; }
        while (query.next()) { touched.insert(QUuid(query.value(0).toString())); }
    }
    if (!out.notices.isEmpty()) { qCWarning(lcLogbook) << "changes that the Core did not make:" << out.notices.size(); }
    for (const QUuid& uid : std::as_const(touched)) {
        if (!backToCore(writing, uid)) { return false; }
    }
    return removeFromOutbox(gone);
}

LogbookStore::Received LogbookStore::receive(const QJsonObject& request, const QJsonObject& reply)
{
    Received out;
    m_error.clear();
    if (!m_replica) {
        fail("A Core logbook cannot be used as a client copy.");
        return out;
    }
    const auto needCopy = [&out] {
        out = {};
        out.ok = true;
        out.needsCopy = true;
        return out;
    };
    const QJsonArray received = reply.value("changes").toArray();
    QVector<LogChange> changes;
    qint64 last = request.value("after").toInteger(-1);
    for (const QJsonValue& item : received) {
        const std::optional<LogChange> change = LogbookWire::changeFrom(item.toObject());
        if (!change) {
            fail("The Core's logbook sent something that cannot be read.");
            return out;
        }
        if (change->seq != ++last) { return needCopy(); }
        changes.append(*change);
    }
    const bool complete = !reply.value("more").toBool();
    if (reply.value("book") != request.value("book") || (complete && last != reply.value("head").toInteger(-1))) { return needCopy(); }
    if (changes.isEmpty() && reply.value("results").toArray().isEmpty() && !reply.contains("questions")) {
        out.ok = true;
        return out;
    }
    if (!begin()) { return out; }
    auto rollback = qScopeGuard([this] { m_db.rollback(); });
    if (m_schema == 1 || meta(kCoreSeq) != QString::number(request.value("after").toInteger())
        || meta("book") != request.value("book").toString()) {
        fail("This copy of the logbook changed while the Core was asked.");
        return out;
    }
    ChangeSet none;
    Writing writing(none, {}, m_db);
    writing.adding = true;
    if (!startReceiving(writing)) { return out; }
    QSet<QUuid> touched;
    for (const LogChange& change : std::as_const(changes)) { touched.insert(change.uid); }
    QSqlQuery query(m_db);
    Received answer;
    for (const QUuid& uid : std::as_const(touched)) {
        if (!backToCore(writing, uid)) { return out; }
    }
    bool missing = false;
    for (const LogChange& change : std::as_const(changes)) {
        if (!addReceived(writing, change, missing)) { return out; }
        if (missing) { return needCopy(); }
        if (++writing.written % kBatch == 0) { QThread::yieldCurrentThread(); }
    }
    if (!settle(writing, reply.value("results").toArray(), complete, touched, answer) || !changeAgain(writing, touched)) {
        return out;
    }
    if (reply.contains("questions")) {
        if (!ask(query, "DELETE FROM questions")) { return out; }
        for (const QJsonValue& item : reply.value("questions").toArray()) {
            const std::optional<LogQuestion> question = LogbookWire::questionFrom(item.toObject());
            if (!question) { continue; }
            QJsonArray contacts;
            for (const QUuid& uid : question->contacts) { contacts.append(text(uid)); }
            if (!ask(query, "INSERT OR REPLACE INTO questions(id,kind,contacts,details,asked_at) VALUES(?,?,?,?,?)",
                     {text(question->id), nameOf(question->kind),
                      QString::fromUtf8(QJsonDocument(contacts).toJson(QJsonDocument::Compact)),
                      QString::fromUtf8(QJsonDocument(question->details).toJson(QJsonDocument::Compact)),
                      question->askedAt.toSecsSinceEpoch()})) { return out; }
        }
    }
    if (!setMeta(kCoreSeq, QString::number(last))) { return out; }
    if ((!changes.isEmpty() || !touched.isEmpty()) && !finishReceiving(writing)) { return out; }
    writing.insert.finish();
    writing.history.finish();
    query.finish();
    rollback.dismiss();
    if (!commit(true)) { return out; }
    answer.ok = true;
    return answer;
}

LogbookStore::Received LogbookStore::refuse(const QString& opId, const QString& reason)
{
    QJsonObject request;
    Received out;
    if (!exchangeRequest(request, 0)) { return out; }
    return receive(request, {{"book", request.value("book")}, {"head", request.value("after")}, {"more", true},
                             {"results", QJsonArray{QJsonObject{{"op", opId}, {"status", "refused"}, {"reason", reason}}}},
                             {"changes", QJsonArray()}});
}

bool LogbookStore::startCopy()
{
    m_error.clear();
    m_incoming.reset();
    if (!m_replica || !hasHistory()) { return fail("A Core logbook cannot be used as a client copy."); }
    auto incoming = std::make_unique<Incoming>();
    incoming->path = m_db.databaseName() + QStringLiteral(".incoming");
    for (const char* end : {"", "-journal", "-wal", "-shm"}) { QFile::remove(incoming->path + QLatin1StringView(end)); }
    incoming->db = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
    incoming->db.setDatabaseName(incoming->path);
    if (!incoming->db.open()) { return failDatabase(incoming->db.lastError()); }
    QSqlQuery query(incoming->db);
    if (!query.exec("CREATE TABLE incoming(n INTEGER PRIMARY KEY,uid TEXT NOT NULL UNIQUE,rev INTEGER NOT NULL,"
                    "deleted_at INTEGER,adif BLOB NOT NULL)")) { return failDatabase(query.lastError()); }
    query.finish();
    m_incoming = std::move(incoming);
    return true;
}

bool LogbookStore::addToCopy(const QJsonObject& page)
{
    m_error.clear();
    if (!m_incoming || m_incoming->complete) { return fail("No copy of the logbook was started."); }
    Incoming& in = *m_incoming;
    const QString from = page.value("book").toString();
    if (from.isEmpty() || !page.value("rows").isArray() || page.value("head").toInteger(-1) < 0
        || (in.head >= 0 && from != in.book)) { return fail("The Core's logbook changed while it was being copied."); }
    if (in.head < 0) {
        in.book = from;
        in.head = page.value("head").toInteger();
    }
    if (!in.db.transaction()) { return failDatabase(in.db.lastError()); }
    auto rollback = qScopeGuard([&in] { in.db.rollback(); });
    {
        QSqlQuery query(in.db);
        query.prepare("INSERT INTO incoming(n,uid,rev,deleted_at,adif) VALUES(?,?,?,?,?)");
        for (const QJsonValue& row : page.value("rows").toArray()) {
            const QUuid uid(row["uid"].toString());
            const qint64 number = row["n"].toInteger();
            if (uid.isNull() || number <= in.last || row["rev"].toInteger() <= 0) {
                return fail("The Core's logbook sent something that cannot be read.");
            }
            const QDateTime deletedAt = QDateTime::fromString(row["deleted"].toString(), Qt::ISODate);
            query.bindValue(0, number);
            query.bindValue(1, text(uid));
            query.bindValue(2, row["rev"].toInteger());
            query.bindValue(3, deletedAt.isValid() ? QVariant(deletedAt.toSecsSinceEpoch()) : QVariant());
            query.bindValue(4, row["adif"].toString().toUtf8());
            if (!query.exec()) { return failDatabase(query.lastError()); }
            in.last = number;
        }
    }
    rollback.dismiss();
    if (!in.db.commit()) { return failDatabase(in.db.lastError()); }
    in.complete = page.value("next").toInteger() == 0;
    return true;
}

void LogbookStore::dropCopy() { m_incoming.reset(); }

bool LogbookStore::useCopy(QStringList& notices)
{
    m_error.clear();
    if (!m_incoming || !m_incoming->complete) { return fail("This copy of the logbook is not complete."); }
    const std::unique_ptr<Incoming> incoming = std::move(m_incoming);
    incoming->db.close();
    const QString before = book();
    const bool another = !before.isEmpty() && before != incoming->book;
    QSqlQuery query(m_db);
    if (!ask(query, "ATTACH DATABASE ? AS fresh", {incoming->path})) { return false; }
    const auto detach = qScopeGuard([this] {
        QSqlQuery last(m_db);
        last.exec("DETACH DATABASE fresh");
    });
    // What waits to be added goes to the Core by itself.
    const QString lost = QStringLiteral("c.deleted_at IS NULL AND c.uid NOT IN (SELECT uid FROM fresh.incoming) AND c.uid NOT IN "
                                        "(SELECT p.uid FROM outbox_contacts p JOIN outbox o ON o.id=p.outbox_id "
                                        "WHERE o.confirmed=0 AND p.adif IS NOT NULL)");
    const QString differs = QStringLiteral("SELECT 1 FROM contacts c LEFT JOIN fresh.incoming i ON i.uid=c.uid "
                                           "WHERE i.uid IS NULL OR i.adif<>c.adif OR i.deleted_at IS NOT c.deleted_at LIMIT 1");
    if (!before.isEmpty() && !ask(query, another ? differs : QString("SELECT 1 FROM contacts c WHERE " + lost + " LIMIT 1"))) { return false; }
    // The Core's log was replaced, and has not all of this one. What was here
    // is kept beside it.
    QString kept;
    auto dropKept = qScopeGuard([&kept] {
        if (!kept.isEmpty()) { QFile::remove(kept); }
    });
    if (!before.isEmpty() && query.next()) {
        query.finish();
        const QString name = m_db.databaseName() + QDateTime::currentDateTime().toString(QStringLiteral("'.replaced-'yyyyMMdd-HHmmss"));
        kept = name;
        for (int i = 2; QFileInfo::exists(kept); ++i) { kept = name + QStringLiteral("_%1").arg(i); }
        if (!copyTo(kept)) {
            return m_error.isEmpty() ? fail("The old copy of the logbook could not be kept, so it was not replaced.") : false;
        }
    }
    query.finish();
    if (!begin()) { return false; }
    auto rollback = qScopeGuard([this, &query] {
        query.finish();
        m_db.rollback();
    });
    if (m_schema == 1) { return fail(m_notice); }
    ChangeSet none;
    Writing writing(none, {}, m_db);
    writing.adding = true;
    if (!startReceiving(writing)) { return false; }
    QSet<QUuid> waiting;
    if (!ask(query, "DELETE FROM outbox_contacts WHERE outbox_id IN (SELECT id FROM outbox WHERE confirmed=1)")
        || !ask(query, "DELETE FROM outbox WHERE confirmed=1")
        || !ask(query, "SELECT DISTINCT o.uid,coalesce(c.id,0) FROM outbox_contacts o LEFT JOIN contacts c ON c.uid=o.uid")) {
        return false;
    }
    while (query.next()) {
        const QUuid uid(query.value(0).toString());
        waiting.insert(uid);
        if (query.value(1).toLongLong() > 0) { writing.ids.insert(uid, query.value(1).toLongLong()); }
    }
    if (!kept.isEmpty() && !keepOnlyHere(lost, {})) { return false; }
    if (!ask(query, "DELETE FROM contacts WHERE uid NOT IN (SELECT uid FROM fresh.incoming)")
        || !ask(query, "DELETE FROM changes") || !ask(query, "DELETE FROM outbox_base") || !ask(query, "DELETE FROM questions")
        || !ask(query, "SELECT i.n FROM fresh.incoming i LEFT JOIN contacts c ON c.uid=i.uid WHERE c.id IS NULL OR c.rev<>i.rev "
                       "OR c.adif<>i.adif OR c.deleted_at IS NOT i.deleted_at ORDER BY i.n")) { return false; }
    QVector<qint64> different;
    while (query.next()) { different.append(query.value(0).toLongLong()); }
    for (qsizetype i = 0; i < different.size(); ++i) {
        if (!ask(query, "SELECT uid,rev,deleted_at,adif FROM fresh.incoming WHERE n=?", {different.at(i)}) || !query.next()
            || !putContact(writing, QUuid(query.value(0).toString()), query.value(1).toLongLong(), query.value(2),
                           query.value(3).toByteArray())) { return false; }
        if (i % kBatch == kBatch - 1) { QThread::yieldCurrentThread(); }
    }
    if (!changeAgain(writing, waiting) || !setMeta("book", incoming->book) || !setMeta(kCoreSeq, QString::number(incoming->head))
        || !ask(query, "UPDATE core_cursor SET book=?,seq=? WHERE singleton=1", {incoming->book, incoming->last})
        || !finishReceiving(writing)) { return false; }
    writing.insert.finish();
    writing.history.finish();
    query.finish();
    rollback.dismiss();
    if (!commit(true)) { return false; }
    dropKept.dismiss();
    if (kept.isEmpty()) { return true; }
    const int only = onlyHereCount();
    QString words = QStringLiteral("The Core has another log now. The copy of the old one was kept on this computer.");
    if (only > 0) {
        words += QStringLiteral(" %1 only in that copy. Open Backups to add %2 to the log.")
                     .arg(only == 1 ? QStringLiteral("1 contact is") : QStringLiteral("%1 contacts are").arg(QLocale::c().toString(only)),
                          only == 1 ? QStringLiteral("it") : QStringLiteral("them"));
    }
    notices << words;
    m_error.clear();
    return true;
}

namespace {

// Of only_here. One that is in the log by now, or that the operator has moved
// to Deleted there, does not come back, nor does one that was imported or
// logged there again, which AdifLog::isSameQso finds by the same things.
QString stillOnlyHere()
{
    return QStringLiteral("FROM only_here o WHERE o.left_out=0 AND NOT EXISTS(SELECT 1 FROM contacts c WHERE c.uid=o.uid) "
                          "AND NOT EXISTS(SELECT 1 FROM contacts c WHERE c.callsign=o.callsign AND c.utc BETWEEN o.utc-%1 AND o.utc+%1 "
                          "AND (coalesce(c.band,'')='' OR coalesce(o.band,'')='' OR c.band=o.band COLLATE NOCASE) "
                          "AND (coalesce(c.mode,'')='' OR coalesce(o.mode,'')='' OR c.mode=o.mode COLLATE NOCASE))")
        .arg(AdifLog::kDuplicateToleranceMinutes * 60);
}

} // namespace

QVector<ContactChange> LogbookStore::onlyHere()
{
    QVector<ContactChange> out;
    if (onlyHereCount() == 0) { return out; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT o.uid,o.adif " + stillOnlyHere() + " ORDER BY o.utc,o.uid")) { return out; }
    while (query.next()) {
        out.append({QUuid(query.value(0).toString()), LogAction::Add, 0, fieldsOf(query.value(1).toByteArray())});
    }
    if (query.lastError().isValid()) { failDatabase(query.lastError(), false); }
    return out;
}

int LogbookStore::onlyHereCount()
{
    m_error.clear();
    if (!m_replica || !hasHistory()) { return 0; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT 1 FROM sqlite_master WHERE type='table' AND name='only_here'") || !query.next()) { return 0; }
    query.finish();
    return ask(query, "SELECT count(*) " + stillOnlyHere()) && query.next() ? query.value(0).toInt() : 0;
}

bool LogbookStore::leaveOut(const QVector<QUuid>& contacts, bool out)
{
    if (!m_replica) { return fail("A Core logbook cannot be used as a client copy."); }
    if (!beginRows()) { return false; }
    QSqlQuery query(m_db);
    for (const QUuid& uid : contacts) {
        if (!ask(query, "UPDATE only_here SET left_out=? WHERE uid=?", {out ? 1 : 0, text(uid)})) {
            m_db.rollback();
            return false;
        }
    }
    query.finish();
    return commit(false);
}

bool LogbookStore::readBatch(bool outbox, qint64 after, QJsonArray& rows)
{
    QSqlQuery query(m_db);
    // Version 1 messages cannot say that a contact is deleted, so it is left out.
    const QString kept = hasHistory() ? " AND c.deleted_at IS NULL" : "";
    const QString sql = outbox && hasHistory()
        ? "SELECT p.id,p.adif,p.live FROM outbox_contacts p JOIN outbox o ON o.id=p.outbox_id JOIN contacts c ON c.uid=p.uid "
          "WHERE p.adif IS NOT NULL AND o.confirmed=0 AND p.id>?" + kept + " ORDER BY p.id LIMIT ?"
        : outbox
        ? "SELECT c.id,c.adif,p.live FROM pending_core p JOIN contacts c ON c.id=p.contact_id "
          "WHERE p.contact_id>?" + kept + " ORDER BY p.contact_id LIMIT ?"
        : "SELECT c.id,c.adif,0 FROM contacts c WHERE c.id>?" + kept + " ORDER BY c.id LIMIT ?";
    if (!query.prepare(sql)) { return failDatabase(query.lastError(), false); }
    query.addBindValue(after);
    query.addBindValue(kBatch);
    if (!query.exec()) { return failDatabase(query.lastError(), false); }
    int bytes = 0;
    while (query.next()) {
        const QByteArray adif = query.value(1).toByteArray();
        const QString data = QString::fromLatin1(adif.toBase64());
        if (data.size() > 192 * 1024) { return fail("Contact too large for Core sync."); }
        bytes += data.size();
        if (bytes > 192 * 1024) { break; }
        rows.append(QJsonObject{{"id", query.value(0).toString()}, {"adif", data},
                                {"live", query.value(2).toBool()}});
    }
    if (query.lastError().isValid()) { return failDatabase(query.lastError(), false); }
    return true;
}

bool LogbookStore::request(QJsonObject& packet)
{
    if (!m_replica) { return fail("A Core logbook cannot be used as a client copy."); }
    if (refusedAsDamaged()) { return false; } // What it holds may not be what was logged.
    QSqlQuery query(m_db);
    if (!query.exec("SELECT book,seq FROM core_cursor WHERE singleton=1") || !query.next()) {
        return failDatabase(query.lastError(), false);
    }
    QJsonArray rows;
    if (!readBatch(true, 0, rows) || !useOnlyCoreIdentities(rows)) { return false; }
    packet = {{"book", query.value(0).toString()}, {"after", query.value(1).toString()}, {"rows", rows}};
    return true;
}

// Version 1 cannot say which contact it means, and the Core works that out from
// the text. A contact that has another identity here takes that one before it is
// sent, so that it is one contact also when the answer is lost.
bool LogbookStore::useOnlyCoreIdentities(const QJsonArray& rows)
{
    if (!hasHistory()) { return true; }
    QVector<QPair<QString, QString>> renamed;
    QSqlQuery query(m_db);
    for (const QJsonValue& row : rows) {
        const auto parsed = AdifLog::parse(QByteArray::fromBase64(row["adif"].toString().toLatin1()));
        if (parsed.size() != 1) { continue; }
        const QString theirs = text(LogbookSchema::identityFor(parsed.first().toAdifRecord().toUtf8()));
        if (!ask(query, "SELECT uid FROM outbox_contacts WHERE id=? AND uid<>?", {row["id"].toString().toLongLong(), theirs})) {
            return false;
        }
        if (query.next()) { renamed.append({query.value(0).toString(), theirs}); }
    }
    query.finish();
    if (renamed.isEmpty()) { return true; }
    if (!begin()) { return false; }
    auto rollback = qScopeGuard([this, &query] {
        query.finish();
        m_db.rollback();
    });
    for (const auto& [ours, theirs] : std::as_const(renamed)) {
        if (!ask(query, "SELECT 1 FROM contacts WHERE uid=?", {theirs})) { return false; }
        if (query.next()) { continue; } // It is here twice, and will be one on the Core.
        if (!ask(query, "UPDATE outbox SET change_set=replace(change_set,?,?) WHERE id IN "
                        "(SELECT outbox_id FROM outbox_contacts WHERE uid=?)", {ours, theirs, ours})) { return false; }
        for (const char* table : {"contacts", "changes", "outbox_contacts", "outbox_base"}) {
            if (!ask(query, QStringLiteral("UPDATE %1 SET uid=? WHERE uid=?").arg(QLatin1StringView(table)), {theirs, ours})) {
                return false;
            }
        }
    }
    query.finish();
    rollback.dismiss();
    return commit(false);
}

// The Core has these new contacts now. Whatever else is waiting for them stays.
bool LogbookStore::sentByVersion1(const QJsonArray& rows)
{
    QSqlQuery query(m_db);
    for (const QJsonValue& row : rows) {
        const qint64 id = row["id"].toString().toLongLong();
        const QByteArray record = QByteArray::fromBase64(row["adif"].toString().toLatin1());
        if (m_schema == 1) {
            if (!ask(query, "DELETE FROM pending_core WHERE contact_id=?", {id})) { return false; }
            continue;
        }
        // The numbers mean something else since the log was upgraded, so the
        // contact itself is asked for as well.
        if (!ask(query, "SELECT c.outbox_id,c.uid,o.change_set FROM outbox_contacts c JOIN outbox o ON o.id=c.outbox_id "
                        "WHERE c.id=? AND c.adif=?", {id, record})) { return false; }
        if (!query.next()) { continue; }
        const qint64 set = query.value(0).toLongLong();
        const QString uid = query.value(1).toString();
        QJsonObject json = QJsonDocument::fromJson(query.value(2).toByteArray()).object();
        QJsonArray left;
        bool others = false;
        for (const QJsonValue& contact : json.value("contacts").toArray()) {
            const bool same = contact["uid"].toString() == uid;
            if (same && contact["action"].toString() == NereusSDR::nameOf(LogAction::Add)) { continue; }
            others = others || same;
            left.append(contact);
        }
        json.insert("contacts", left);
        const auto parsed = AdifLog::parse(record);
        const QByteArray theirs = parsed.size() == 1 ? parsed.first().toAdifRecord().toUtf8() : record;
        const bool ok = others ? ask(query, "UPDATE outbox_contacts SET adif=NULL WHERE id=?", {id})
                               : ask(query, "DELETE FROM outbox_contacts WHERE id=?", {id});
        if (!ok
            || !(left.isEmpty() ? ask(query, "DELETE FROM outbox WHERE id=?", {set})
                                : ask(query, "UPDATE outbox SET change_set=? WHERE id=?",
                                      {QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)), set}))
            || !ask(query, "UPDATE outbox_base SET rev=1,deleted_at=NULL,adif=? WHERE uid=?", {theirs, uid})
            || !ask(query, "DELETE FROM outbox_base WHERE uid=? AND uid NOT IN (SELECT uid FROM outbox_contacts)", {uid})) {
            return false;
        }
    }
    // What came this way has no history, so a Core that can send changes is
    // asked for a whole copy first.
    return m_schema == 1 || ask(query, "DELETE FROM meta WHERE key=?", {QString::fromLatin1(kCoreSeq)});
}

bool LogbookStore::writeBatch(const QJsonArray& rows, const QString& destination, const LogDevice& device, int& added)
{
    if (rows.size() > kBatch) { return fail("Invalid logbook batch."); }
    if (rows.isEmpty()) { return true; }
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = set.opId;
    set.device = device.name;
    set.deviceId = device.id;
    set.source = LogSource::OldDevice;
    set.title = m_replica ? QStringLiteral("Received from the Core") : QStringLiteral("Received from a device");
    Writing writing(set, destination, m_db);
    writing.adding = true;
    writing.forCore = false;
    if (!startWriting(writing)) { return false; }
    qint64 previous = 0;
    for (const auto& item : rows) {
        const QJsonObject row = item.toObject();
        const qint64 id = row.value("id").toString().toLongLong();
        const QByteArray data = QByteArray::fromBase64(row.value("adif").toString().toLatin1(),
                                                       QByteArray::AbortOnBase64DecodingErrors);
        if (id <= previous || data.isEmpty() || data.size() > kLargestContact || !row.value("live").isBool()) {
            return fail("Invalid logbook record.");
        }
        previous = id;
        const auto parsed = AdifLog::parse(data);
        if (parsed.size() != 1 || !parsed.first().isValid() || !parsed.first().timeOn.isValid()) {
            return fail("Invalid ADIF in shared logbook.");
        }
        const auto& e = parsed.first();
        const QByteArray record = e.toAdifRecord().toUtf8();
        const QUuid uid = LogbookSchema::identityFor(record);
        Match match;
        if (!findMatch(uid, record, e, match)) { return false; }
        // One that is in Deleted stays there: this may be a message sent again.
        if (match.identical) { continue; }
        qint64 newId = 0;
        if (!addContact(writing, uid, record, e, row.value("live").toBool(), newId)) { return false; }
        ++added;
    }
    return finishWriting(writing);
}

bool LogbookStore::bookAndLastId(QString& book, qint64& lastId)
{
    QSqlQuery query(m_db);
    if (m_schema == 1
        && (!query.exec("CREATE TABLE IF NOT EXISTS book_identity (singleton INTEGER PRIMARY KEY,book TEXT)")
            || !query.exec("INSERT OR IGNORE INTO book_identity VALUES(1,lower(hex(randomblob(16))))"))) {
        return failDatabase(query.lastError(), false);
    }
    const QString source = m_schema == 1 ? "(SELECT book FROM book_identity WHERE singleton=1)"
                                         : "(SELECT value FROM meta WHERE key='book')";
    if (!query.exec("SELECT " + source + ",coalesce((SELECT max(id) FROM contacts),0)") || !query.next()) {
        return failDatabase(query.lastError(), false);
    }
    book = query.value(0).toString();
    lastId = query.value(1).toLongLong();
    return !book.isEmpty() || fail("The logbook has no identity.");
}

bool LogbookStore::exchange(const QJsonObject& packet, QJsonObject& reply, const QString& destination,
                            const LogDevice& device)
{
    bool ok = false;
    const qint64 after = packet.value("after").toString().toLongLong(&ok);
    if (m_replica || !ok || after < 0 || !packet.value("rows").isArray()
        || !packet.value("book").isString()) { return fail("Invalid logbook request."); }
    if (!begin()) { return false; }
    const auto rollback = [this](const QString& reason) {
        m_db.rollback();
        return fail(reason);
    };
    QString book;
    qint64 lastId = 0;
    if (!bookAndLastId(book, lastId)) { return rollback(m_error); }
    const QString requested = packet.value("book").toString();
    if ((!requested.isEmpty() && requested != book) || after > lastId) {
        return rollback("The Core logbook changed. Existing copy preserved.");
    }
    int added = 0;
    QJsonArray rows;
    if (!writeBatch(packet.value("rows").toArray(), destination, device, added) || !readBatch(false, after, rows)) {
        m_db.rollback();
        return false;
    }
    if (!commit(true)) { return false; }
    reply = {{"book", book}, {"after", QString::number(after)}, {"rows", rows}, {"added", added}};
    return true;
}

bool LogbookStore::acknowledge(const QJsonObject& packet, const QJsonObject& reply, int& added)
{
    added = 0;
    const QString book = reply.value("book").toString();
    const QString old = packet.value("book").toString();
    const QString after = packet.value("after").toString();
    const auto rows = reply.value("rows").toArray();
    if (!m_replica || book.isEmpty() || (!old.isEmpty() && book != old)
        || !reply.value("rows").isArray() || reply.value("after").toString() != after
        || (!rows.isEmpty() && rows.first().toObject().value("id").toString().toLongLong() <= after.toLongLong())) {
        return fail("Unexpected Core logbook response.");
    }
    if (rows.isEmpty() && packet.value("rows").toArray().isEmpty() && old == book) { return true; }
    if (!begin()) { return false; }
    const auto rollback = [this](QString reason) { m_db.rollback(); return fail(reason); };
    QSqlQuery query(m_db);
    query.prepare("UPDATE core_cursor SET book=?,seq=? WHERE singleton=1 AND book=? AND seq=?");
    query.addBindValue(book);
    query.addBindValue(rows.isEmpty() ? after : rows.last().toObject().value("id").toString());
    query.addBindValue(old);
    query.addBindValue(after);
    if (!query.exec() || query.numRowsAffected() != 1) { return rollback("Stale Core reply."); }
    if (m_schema >= 2) {
        query.prepare("UPDATE meta SET value=? WHERE key='book'");
        query.addBindValue(book);
        if (!query.exec()) {
            failDatabase(query.lastError());
            return rollback(m_error);
        }
    }
    int inserted = 0;
    if (!writeBatch(rows, {}, {}, inserted)) { return rollback(m_error); }
    if (!sentByVersion1(packet.value("rows").toArray())) { return rollback(m_error); }
    if (!commit(true)) { return false; }
    added = inserted;
    return true;
}

bool LogbookStore::historySince(qint64 id, QVector<HistoryRow>& rows, int most)
{
    rows.clear();
    if (m_damaged) {
        for (const ReadableContact& row : readableContacts()) {
            const LogEntry& e = row.contact.entry;
            if (row.contact.id <= id) { continue; }
            rows.append(HistoryRow{row.contact.id, e.call.trimmed().toUpper(), e.timeOn.toSecsSinceEpoch(),
                                  e.band.trimmed().toLower(), e.mode.trimmed().toUpper(), row.adif});
        }
        std::sort(rows.begin(), rows.end(), [](const HistoryRow& a, const HistoryRow& b) { return a.id < b.id; });
        if (most >= 0 && rows.size() > most) { rows.resize(most); }
        return true;
    }
    QSqlQuery query(m_db);
    query.setForwardOnly(true);
    // Only fetch the full record if the band needs inferring or normalization.
    if (!query.prepare("SELECT id,callsign,utc,band,mode,"
                       "CASE WHEN lower(band) NOT LIKE '%m' OR band IS NULL THEN adif END "
                       "FROM contacts WHERE id>?" + QString(hasHistory() ? " AND deleted_at IS NULL" : "")
                       + " ORDER BY id LIMIT ?")) {
        return failDatabase(query.lastError(), false);
    }
    query.addBindValue(id);
    query.addBindValue(most);
    if (!query.exec()) { return failDatabase(query.lastError(), false); }
    while (query.next()) {
        rows.append(HistoryRow{query.value(0).toLongLong(), query.value(1).toString(),
                              query.value(2).toLongLong(), query.value(3).toString().trimmed().toLower(),
                              query.value(4).toString().trimmed().toUpper(), query.value(5).toByteArray()});
    }
    if (query.lastError().isValid()) { return failDatabase(query.lastError(), false); }
    return true;
}

bool LogbookStore::page(const QString& call, int offset, int limit, QVector<Contact>& rows, int& total,
                        bool deleted)
{
    rows.clear();
    total = 0;
    m_error.clear();
    const QString needle = call.trimmed().toUpper();
    const bool history = hasHistory();
    if (deleted && !history) { return true; }
    if (m_damaged) {
        for (const ReadableContact& row : readableContacts()) {
            if (!row.contact.entry.call.trimmed().toUpper().contains(needle)) { continue; }
            if (total++ >= offset && (limit < 0 || rows.size() < limit)) { rows.append(row.contact); }
        }
        return true;
    }
    QStringList wanted;
    if (history) { wanted << (deleted ? "deleted_at IS NOT NULL" : "deleted_at IS NULL"); }
    if (!needle.isEmpty()) { wanted << "instr(callsign, ?) > 0"; }
    const QString filter = wanted.isEmpty() ? QString() : " WHERE " + wanted.join(" AND ");
    QSqlQuery query(m_db);
    if (!query.prepare("SELECT count(*) FROM contacts" + filter)) { return failDatabase(query.lastError(), false); }
    if (!needle.isEmpty()) { query.addBindValue(needle); }
    if (!query.exec() || !query.next()) { return failDatabase(query.lastError(), false); }
    total = query.value(0).toInt();
    query.finish();
    if (!query.prepare("SELECT id,adif FROM contacts" + filter + " ORDER BY utc DESC,id DESC LIMIT ? OFFSET ?")) {
        return failDatabase(query.lastError(), false);
    }
    if (!needle.isEmpty()) { query.addBindValue(needle); }
    query.addBindValue(limit);
    query.addBindValue(offset);
    if (!query.exec()) { return failDatabase(query.lastError(), false); }
    while (query.next()) {
        const auto parsed = AdifLog::parse(query.value(1).toByteArray());
        if (parsed.size() != 1) { return fail("Unreadable contact in logbook."); }
        rows.append(Contact{query.value(0).toLongLong(), parsed.first()});
    }
    if (query.lastError().isValid()) { return failDatabase(query.lastError(), false); }
    return true;
}

bool LogbookStore::exportAdif(const QString& path)
{
    if (QFileInfo(path) == QFileInfo(m_db.databaseName())) {
        return fail("Choose an ADIF file outside the logbook database.");
    }
    QVector<Contact> rows;
    int total = 0;
    if (!page({}, 0, -1, rows, total)) { return false; }
    QVector<LogEntry> entries;
    entries.reserve(rows.size());
    for (auto it = rows.crbegin(); it != rows.crend(); ++it) { entries.append(it->entry); }
    return AdifLog::write(path, entries, &m_error);
}

QJsonObject LogFilter::toJson() const
{
    QJsonObject json;
    const auto put = [&json](const char* name, const QString& value) {
        if (!value.isEmpty()) { json.insert(QLatin1StringView(name), value); }
    };
    const auto putAll = [&json](const char* name, const QStringList& values) {
        if (!values.isEmpty()) { json.insert(QLatin1StringView(name), QJsonArray::fromStringList(values)); }
    };
    const auto putTime = [&put](const char* name, const QDateTime& time) {
        if (time.isValid()) { put(name, time.toUTC().toString(Qt::ISODateWithMs)); }
    };
    put("text", text);
    putAll("bands", bands);
    putAll("modeGroups", modeGroups);
    putAll("countries", countries);
    putAll("continents", continents);
    putAll("states", states);
    putAll("grids", grids);
    putAll("locations", locations);
    putTime("from", from);
    putTime("to", to);
    put("contestId", contestId);
    put("park", park);
    put("summit", summit);
    if (confirmed >= 0) { json.insert("confirmed", confirmed > 0); }
    if (deleted) { json.insert("deleted", true); }
    if (needsYou) { json.insert("needsYou", true); }
    put("first", first);
    put("check", check);
    put("award", award);
    putAll("awardEntries", awardEntries);
    if (hour >= 0) { json.insert("hour", hour); }
    if (!distances.isEmpty()) {
        QJsonArray all;
        for (const LogDistance& distance : distances) { all.append(distance.toJson()); }
        json.insert("distances", all);
    }
    putAll("missing", missing);
    QStringList uids;
    for (const QUuid& uid : contacts) { uids << uid.toString(QUuid::WithoutBraces); }
    putAll("contacts", uids);
    return json;
}

LogFilter LogFilter::fromJson(const QJsonObject& json)
{
    const auto text = [&json](const char* name) { return json.value(QLatin1StringView(name)).toString(); };
    const auto all = [&json](const char* name) {
        QStringList out;
        for (const auto& value : json.value(QLatin1StringView(name)).toArray()) {
            if (!value.toString().isEmpty()) { out << value.toString(); }
        }
        return out;
    };
    LogFilter filter;
    filter.text = text("text");
    filter.bands = all("bands");
    filter.modeGroups = all("modeGroups");
    filter.countries = all("countries");
    filter.continents = all("continents");
    filter.states = all("states");
    filter.grids = all("grids");
    filter.locations = all("locations");
    filter.from = QDateTime::fromString(text("from"), Qt::ISODateWithMs);
    filter.to = QDateTime::fromString(text("to"), Qt::ISODateWithMs);
    filter.contestId = text("contestId");
    filter.park = text("park");
    filter.summit = text("summit");
    const QJsonValue confirmed = json.value("confirmed");
    filter.confirmed = confirmed.isBool() ? (confirmed.toBool() ? 1 : 0) : -1;
    filter.deleted = json.value("deleted").toBool();
    filter.needsYou = json.value("needsYou").toBool();
    filter.first = text("first");
    filter.check = text("check");
    filter.award = text("award");
    filter.awardEntries = all("awardEntries");
    filter.hour = json.value("hour").toInt(-1);
    for (const auto& distance : json.value("distances").toArray()) {
        filter.distances.append(LogDistance::fromJson(distance.toObject()));
    }
    filter.missing = all("missing");
    for (const QString& uid : all("contacts")) { filter.contacts.append(QUuid(uid)); }
    return filter;
}

bool LogbookStore::ask(QSqlQuery& query, const QString& sql, const QVariantList& values)
{
    if (!m_db.isOpen()) { return fail(m_notice); }
    ++m_queries;
    query.setForwardOnly(true);
    bool ok = query.prepare(sql);
    for (const QVariant& value : values) { query.addBindValue(value); }
    ok = ok && query.exec();
    return ok || failDatabase(query.lastError(), false);
}

QVector<LogContact> LogbookStore::readContacts(const QString& rest, const QVariantList& values)
{
    QVector<LogContact> out;
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT " + QString::fromLatin1(kContactColumns) + " FROM contacts WHERE " + rest, values)) {
        return out;
    }
    while (query.next()) {
        LogContact contact;
        contact.id = query.value(0).toLongLong();
        contact.uid = QUuid(query.value(1).toString());
        contact.rev = query.value(2).toLongLong();
        if (!query.value(3).isNull()) {
            contact.deletedAt = QDateTime::fromSecsSinceEpoch(query.value(3).toLongLong(), QTimeZone::utc());
        }
        if (const std::optional<LogEntry> entry = completeEntry(query.value(4).toByteArray())) {
            contact.entry = *entry;
        } else {
            contact.entry.call = query.value(5).toString();
            contact.entry.timeOn = QDateTime::fromSecsSinceEpoch(query.value(6).toLongLong(), QTimeZone::utc());
            contact.entry.band = query.value(7).toString();
            contact.entry.mode = query.value(8).toString();
        }
        contact.adif = query.value(4).toByteArray();
        out.append(contact);
    }
    if (query.lastError().isValid()) { failDatabase(query.lastError(), false); }
    return out;
}

QVector<LogContact> LogbookStore::plainContacts(const LogFilter& filter)
{
    QVector<LogContact> out;
    if (!m_db.isOpen()) {
        fail(m_notice);
        return out;
    }
    if (filter.deleted || filter.needsYou || !filter.check.isEmpty()) { return out; } // There are none.
    LogFilter textOnly;
    textOnly.text = filter.text;
    if (filter.toJson() != textOnly.toJson()) {
        fail("This logbook can be searched by words only, until it is upgraded.");
        return out;
    }
    const QStringList words = LogbookSchema::searchable(filter.text).simplified().split(u' ', Qt::SkipEmptyParts);
    for (const ReadableContact& row : readableContacts()) {
        if (!words.isEmpty()) {
            QString text;
            for (const auto& column : LogbookSchema::searchColumns(row.contact.entry)) {
                if (column.first == "search_text") { text = column.second.toString(); }
            }
            if (!std::all_of(words.cbegin(), words.cend(), [&text](const QString& word) { return text.contains(word); })) {
                continue;
            }
        }
        out.append({row.contact.id, row.uid, row.rev, {}, row.contact.entry, row.adif});
    }
    return out;
}

LogPage LogbookStore::page(const LogFilter& filter, const LogSort& sort, qint64 offset, int limit)
{
    assertThread();
    m_error.clear();
    LogPage out;
    offset = std::max<qint64>(offset, 0);
    if (!hasHistory()) {
        QVector<LogContact> rows = plainContacts(filter);
        if (sort.column == "utc" && !sort.descending) { std::reverse(rows.begin(), rows.end()); }
        out.total = rows.size();
        out.rows = rows.mid(std::min<qint64>(offset, rows.size()), limit < 0 ? -1 : limit);
        return out;
    }
    const Condition where = conditionOf(filter, m_db);
    {
        QSqlQuery query(m_db);
        if (!ask(query, countSql(where), where.values)) { return out; }
        if (query.next()) { out.total = query.value(0).toLongLong(); }
    }
    if (offset < out.total && limit != 0) {
        out.rows = readContacts(rowsAfter(where, sort, filter.deleted), where.values + QVariantList{limit, offset});
    }
    return out;
}

QVector<QUuid> LogbookStore::identities(const LogFilter& filter, const LogSort& sort, qint64 offset, int limit)
{
    assertThread();
    m_error.clear();
    QVector<QUuid> out;
    if (!hasHistory()) {
        for (const LogContact& contact : page(filter, sort, offset, limit).rows) { out.append(contact.uid); }
        return out;
    }
    const Condition where = conditionOf(filter, m_db);
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT uid FROM contacts WHERE " + rowsAfter(where, sort, filter.deleted),
             where.values + QVariantList{limit, std::max<qint64>(offset, 0)})) {
        return out;
    }
    while (query.next()) { out.append(QUuid(query.value(0).toString())); }
    if (query.lastError().isValid()) { failDatabase(query.lastError(), false); }
    return out;
}

bool LogbookStore::choices(const LogFilter& filter, int part, LogChoices& out)
{
    m_error.clear();
    if (!hasHistory()) { return false; }
    const auto count = [this](const LogFilter& of, const QString& column, QMap<QString, qint64>& into) {
        const Condition where = conditionOf(of, m_db);
        QSqlQuery query(m_db);
        if (!ask(query, "SELECT " + column + ",count(*) FROM contacts WHERE " + where.sql + " GROUP BY 1", where.values)) {
            return false;
        }
        while (query.next()) {
            if (!query.value(0).toString().isEmpty()) { into.insert(query.value(0).toString(), query.value(1).toLongLong()); }
        }
        return !query.lastError().isValid() || failDatabase(query.lastError(), false);
    };
    LogFilter rest = filter;
    switch (part) {
    case 0:
        rest.bands.clear();
        return count(rest, QStringLiteral("band"), out.bands);
    case 1:
        rest.modeGroups.clear();
        return count(rest, QStringLiteral("mode_group"), out.modeGroups);
    case 2:
        rest.countries.clear();
        return count(rest, QStringLiteral("country"), out.countries);
    case 3:
        rest.continents.clear();
        return count(rest, QStringLiteral("continent"), out.continents);
    case 4: {
        rest.from = {};
        rest.to = {};
        const Condition where = conditionOf(rest, m_db);
        QSqlQuery query(m_db);
        if (!ask(query, "SELECT CAST(strftime('%Y',utc,'unixepoch') AS INTEGER)*12+"
                        "CAST(strftime('%m',utc,'unixepoch') AS INTEGER)-1,band,count(*) FROM contacts WHERE "
                            + where.sql + " GROUP BY 1,2 ORDER BY 1,2", where.values)) {
            return false;
        }
        while (query.next()) {
            out.months.append({query.value(0).toInt(), query.value(1).toString(), query.value(2).toLongLong()});
        }
        return !query.lastError().isValid() || failDatabase(query.lastError(), false);
    }
    case 5: {
        QMap<QString, qint64> bands;
        if (!count({}, QStringLiteral("band"), bands)) { return false; }
        out.allBands = bands.keys();
        QSqlQuery query(m_db);
        if (!ask(query, QStringLiteral("SELECT (SELECT count(*) FROM contacts WHERE deleted_at IS NULL),"
                                       "(SELECT count(*) FROM contacts WHERE deleted_at IS NOT NULL)")) || !query.next()) {
            return false;
        }
        out.all = query.value(0).toLongLong();
        out.deleted = query.value(1).toLongLong();
        return true;
    }
    default:
        return false;
    }
}

LogbookStore::Known LogbookStore::isKnown(const QUuid& uid, const QByteArray& record, const LogEntry& entry)
{
    m_error.clear();
    Match match;
    if (m_damaged || !m_db.isOpen()) {
        fail(m_notice);
        return Known::CannotTell;
    }
    if (!findMatch(uid, record, entry, match)) { return Known::CannotTell; }
    return match.identical ? Known::Identical : match.similar ? Known::Similar : Known::New;
}

QStringList LogbookStore::queryPlanForTest(const LogFilter& filter, const LogSort& sort)
{
    const Condition where = conditionOf(filter, m_db);
    QStringList out;
    const auto explain = [&](const QString& sql, const QVariantList& values) {
        QSqlQuery query(m_db);
        QStringList steps;
        if (ask(query, "EXPLAIN QUERY PLAN " + sql, values)) {
            while (query.next()) { steps << query.value(3).toString(); }
        }
        out << steps.join("; ");
    };
    explain(countSql(where), where.values);
    explain("SELECT " + QString::fromLatin1(kContactColumns) + " FROM contacts WHERE " + rowsAfter(where, sort, filter.deleted),
            where.values + QVariantList{100, 0});
    return out;
}

LogTotals LogbookStore::totals(const LogFilter& filter)
{
    m_error.clear();
    LogTotals out;
    if (!hasHistory()) {
        out.contacts = plainContacts(filter).size();
        return out;
    }
    const auto count = [&](Award award, int& worked, int& confirmed) {
        const AwardResult result = awards(*this, award, {}, filter);
        worked = result.worked;
        confirmed = result.confirmed;
        return result.problem.isEmpty();
    };
    if (!count(Award::Dxcc, out.countries, out.countriesConfirmed) || !count(Award::States, out.states, out.statesConfirmed)
        || !count(Award::CqZones, out.zones, out.zonesConfirmed)) {
        return {};
    }
    const Condition where = conditionOf(filter, m_db);
    QSqlQuery query(m_db);
    if (!ask(query, countSql(where), where.values) || !query.next()) { return {}; }
    out.contacts = query.value(0).toLongLong();
    return out;
}

// Changes with every row that is written, here or by another program. Empty when
// it is not known.
QString LogbookStore::nowAt() const
{
    QSqlQuery query(m_db);
    if (!query.exec("SELECT total_changes(),data_version FROM pragma_data_version") || !query.next()) { return {}; }
    return query.value(0).toString() + u'/' + query.value(1).toString();
}

QVector<LogbookStore::AwardGroup> LogbookStore::awardGroups(Award award, const LogFilter& filter)
{
    assertThread();
    m_error.clear();
    QVector<AwardGroup> out;
    if (!hasHistory()) {
        fail(m_db.isOpen()          ? QStringLiteral("Awards need this logbook to be upgraded first.")
             : m_notice.isEmpty() ? QStringLiteral("The logbook is not open.")
                                  : m_notice);
        return out;
    }
    const bool shared = isConfirmedByCardsOnly(award) && filter.toJson() == LogFilter().toJson();
    if (shared) {
        const QString now = nowAt();
        if (now.isEmpty() || now != m_groupsAt) { m_groups.clear(); }
        m_groupsAt = now;
        if (const auto known = m_groups.constFind(award); known != m_groups.cend()) { return *known; }
    }
    const AwardSql::Source source = AwardSql::source(award);
    const QString each = "SELECT id AS contact,band,mode_group," + AwardSql::confirmed(award) + " AS yes,";
    const Condition where = conditionOf(filter, m_db);
    const QString found = " FROM contacts WHERE " + where.sql;
    QVariantList values = where.values;
    QString counted = each + "(" + source.entry + ") AS entry" + found;
    if (!source.list.isEmpty()) {
        // A contact counts once for an entry, also where its list has it twice.
        counted = "SELECT DISTINCT contact,band,mode_group,yes,(" + source.entry + ") AS entry FROM (" + each + source.list + " AS entries"
            + found + (source.single.isEmpty() ? QString() : " AND " + source.hasList) + ") c,json_each(c.entries)";
        if (!source.single.isEmpty()) {
            counted = each + "(" + source.single + ") AS entry" + found + " AND NOT " + source.hasList + " UNION ALL " + counted;
            values += where.values;
        }
    }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT entry,band,mode_group,count(*),sum(yes) FROM (" + counted + ") WHERE entry IS NOT NULL GROUP BY 1,2,3", values)) {
        return out;
    }
    while (query.next()) {
        out.append({query.value(0).toString(), query.value(1).toString(), query.value(2).toString(), query.value(3).toInt(),
                    query.value(4).toInt()});
    }
    if (query.lastError().isValid()) {
        failDatabase(query.lastError(), false);
        return {};
    }
    if (shared && !m_groupsAt.isEmpty()) { m_groups.insert(award, out); }
    return out;
}

bool LogbookStore::countBy(const LogFilter& filter, const QVector<CountBy>& by, QVector<Counted>& out)
{
    assertThread();
    m_error.clear();
    out.clear();
    if (!hasHistory()) {
        return fail(m_db.isOpen() ? QStringLiteral("Statistics need this logbook to be upgraded first.") : m_notice);
    }
    QStringList columns, numbers;
    for (const CountBy one : by) {
        switch (one) {
        case CountBy::Hour: columns << QString::fromLatin1(kHour); break;
        case CountBy::Day: columns << QStringLiteral("strftime('%Y-%m-%d',utc,'unixepoch')"); break;
        case CountBy::Band: columns << QStringLiteral("band"); break;
        case CountBy::ModeGroup: columns << QStringLiteral("mode_group"); break;
        case CountBy::Country: columns << QStringLiteral("country"); break;
        case CountBy::Grid: columns << QString::fromLatin1(kSquare); break;
        case CountBy::MyGrid: columns << mySquareSql(); break;
        }
        numbers << QString::number(numbers.size() + 1);
    }
    const Condition where = conditionOf(filter, m_db);
    QSqlQuery query(m_db);
    // With max(utc), SQLite takes the uid from that same row.
    if (!ask(query, "SELECT " + columns.join(u',') + ",count(*),sum(" + confirmedSql(filter) + "),uid,max(utc) FROM contacts WHERE " + where.sql
                        + " GROUP BY " + numbers.join(u',') + " ORDER BY " + numbers.join(u','), where.values)) {
        return false;
    }
    const int values = static_cast<int>(by.size());
    while (query.next()) {
        Counted row;
        for (int i = 0; i < values; ++i) { row.values << query.value(i).toString(); }
        row.contacts = query.value(values).toLongLong();
        row.confirmed = query.value(values + 1).toLongLong();
        row.latest = QUuid(query.value(values + 2).toString());
        row.latestAt = query.value(values + 3).toLongLong();
        out.append(row);
    }
    return !query.lastError().isValid() || failDatabase(query.lastError(), false);
}

qint64 LogbookStore::stations(const LogFilter& filter)
{
    assertThread();
    m_error.clear();
    if (!hasHistory()) { return 0; }
    const Condition where = conditionOf(filter, m_db);
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT count(DISTINCT callsign) FROM contacts WHERE " + where.sql, where.values) || !query.next()) { return 0; }
    return query.value(0).toLongLong();
}

LogPlaces LogbookStore::places(const LogFilter& filter, int mostPlaces)
{
    assertThread();
    m_error.clear();
    LogPlaces out;
    if (!hasHistory()) {
        fail(m_db.isOpen() ? QStringLiteral("The map needs this logbook to be upgraded first.") : m_notice);
        return out;
    }
    const Condition where = conditionOf(filter, m_db);
    for (const int length : {6, 4}) {
        out = {};
        out.gridLength = length;
        QSqlQuery query(m_db);
        if (!ask(query, "SELECT " + placeSql(length) + ",band,min(utc),max(utc),count(*),max(confirmed),max(country),"
                        "max(callsign) FROM contacts WHERE " + where.sql + " GROUP BY 1,2", where.values)) {
            return {};
        }
        QString last; // They come in the order of their places.
        int places = 0;
        while (query.next()) {
            LogPlace row;
            row.at = query.value(0).toString();
            row.contacts = query.value(4).toInt();
            out.total += row.contacts;
            const std::optional<MapGeometry::GridSquare> square = MapGeometry::gridSquare(row.at);
            const std::optional<GeoPosition> position = square ? std::optional(square->middle())
                : row.isCountry() ? ContactFields::countryPosition(row.at.mid(1)) : std::nullopt;
            if (!position) {
                out.nowhere += row.contacts;
                continue;
            }
            if (row.isCountry()) { out.atCountry += row.contacts; }
            row.position = *position;
            row.band = query.value(1).toString();
            row.firstUtc = query.value(2).toLongLong();
            row.lastUtc = query.value(3).toLongLong();
            row.confirmed = query.value(5).toBool();
            row.country = query.value(6).toString();
            if (row.contacts == 1) { row.callsign = query.value(7).toString(); }
            places += row.at == last ? 0 : 1;
            last = row.at;
            out.rows.append(row);
        }
        if (query.lastError().isValid()) {
            failDatabase(query.lastError(), false);
            return {};
        }
        if (places <= mostPlaces) { break; }
    }
    std::stable_sort(out.rows.begin(), out.rows.end(),
                     [](const LogPlace& a, const LogPlace& b) { return a.lastUtc < b.lastUtc; });
    QSqlQuery months(m_db);
    if (!ask(months, "SELECT strftime('%Y-%m-01',utc,'unixepoch'),count(*) FROM contacts WHERE " + where.sql
                     + " GROUP BY 1 ORDER BY 1", where.values)) {
        return {};
    }
    while (months.next()) {
        out.months.append({QDate::fromString(months.value(0).toString(), Qt::ISODate), months.value(1).toInt()});
    }
    QSqlQuery countries(m_db);
    if (!ask(countries, "SELECT min(utc) FROM contacts WHERE " + where.sql
                        + " AND entity_prefix IS NOT NULL GROUP BY entity_prefix ORDER BY 1", where.values)) {
        return {};
    }
    while (countries.next()) { out.newCountries.append(countries.value(0).toLongLong()); }
    return out;
}

QVector<LogContact> LogbookStore::contactsAt(const LogFilter& filter, const QStringList& places, int gridLength, int limit)
{
    assertThread();
    m_error.clear();
    if (places.isEmpty() || !hasHistory()) { return {}; }
    Condition where = conditionOf(filter, m_db);
    where.anyOf(placeSql(gridLength), places);
    return readContacts(where.sql + " ORDER BY utc DESC,id DESC LIMIT ?", where.values + QVariantList{limit});
}

WorkedStatus LogbookStore::worked(const QString& call, const QString& band, const QString& modeGroup,
                                  const QDateTime& now, const QString& contestId, const QString& state,
                                  const QDateTime& contestFrom)
{
    m_error.clear();
    WorkedStatus out;
    LogEntry station;
    station.call = call.trimmed().toUpper();
    if (station.call.isEmpty()) { return out; }
    const ContactFields::Derived at = ContactFields::derive(station);
    out.country = at.country;
    if (!hasHistory()) { return out; }
    const QString onBand = ContactFields::normalized(QStringLiteral("BAND"), band);
    const QString inGroup = modeGroup.trimmed().toUpper();

    if (!out.country.isEmpty()) {
        // Nothing is claimed to be new when the log could not be asked.
        const auto isMissing = [this](const QString& term, const QVariantList& values) {
            QSqlQuery query(m_db);
            return ask(query, "SELECT EXISTS(SELECT 1 FROM contacts WHERE deleted_at IS NULL AND " + term + ")", values)
                && query.next() && !query.value(0).toBool();
        };
        out.newCountry = isMissing("country=?", {out.country});
        out.newBand = !out.newCountry && !onBand.isEmpty() && isMissing("country=? AND band=?", {out.country, onBand});
        out.newMode = !out.newCountry && !out.newBand && !onBand.isEmpty() && !inGroup.isEmpty()
            && isMissing("country=? AND band=? AND mode_group=?", {out.country, onBand, inGroup});
        out.needQsl = !out.newCountry && !out.newBand && !out.newMode
            && isMissing("country=? AND +confirmed=1", {out.country});
        QString inState = state.trimmed().toUpper();
        if (inState == u"DC") { inState = QStringLiteral("MD"); } // As totals() counts it.
        const bool hasStates = at.entityPrefix == u"K" || at.entityPrefix == u"KL" || at.entityPrefix == u"KH6";
        if (hasStates && !inState.isEmpty() && !out.newCountry && !out.newBand && !out.newMode && !out.needQsl
            && isMissing("state IN (?,?) AND +entity_prefix IN ('K','KL','KH6') AND +confirmed=1",
                         {inState, inState == u"MD" ? QStringLiteral("DC") : inState})) {
            out.needQsl = true;
            out.needState = inState;
        }
    }

    const QString contest = contestId.trimmed().toUpper();
    if (onBand.isEmpty() || inGroup.isEmpty() || (!now.isValid() && contest.isEmpty())) { return out; }
    // The "+" leaves the callsign as the only thing to search by.
    QString sql = "SELECT max(utc) FROM contacts WHERE callsign=? AND +band=? AND +mode_group=? AND +deleted_at IS NULL AND (";
    QVariantList values{station.call, onBand, inGroup};
    const bool inContest = !contest.isEmpty() && contestFrom.isValid();
    if (inContest) {
        sql += "contest_id=? AND utc>=?";
        values << contest << contestFrom.toSecsSinceEpoch();
    } else if (now.isValid()) {
        constexpr qint64 kDaySeconds = 24 * 60 * 60;
        // Another device's clock may be a little ahead.
        constexpr qint64 kAheadSeconds = AdifLog::kDuplicateToleranceMinutes * 60;
        const qint64 at = now.toSecsSinceEpoch();
        sql += "utc BETWEEN ? AND ?";
        values << at - kDaySeconds << at + kAheadSeconds;
    }
    if (!contest.isEmpty() && !inContest) {
        sql += now.isValid() ? " OR contest_id=?" : "contest_id=?";
        values << contest;
    }
    QSqlQuery query(m_db);
    if (ask(query, sql + ")", values) && query.next() && !query.value(0).isNull()) {
        out.dupe = true;
        out.dupeAt = QDateTime::fromSecsSinceEpoch(query.value(0).toLongLong(), QTimeZone::utc());
    }
    return out;
}

QString LogbookStore::firstOf(const QUuid& uid)
{
    m_error.clear();
    if (!hasHistory()) { return {}; }
    for (const char* const first : {"country", "state", "band"}) {
        QSqlQuery query(m_db);
        if (!ask(query, "SELECT 1 FROM contacts WHERE uid=? AND deleted_at IS NULL AND id IN (SELECT value FROM json_each(?))",
                 {text(uid), firstContacts(QString::fromLatin1(first), m_db)})) {
            return {};
        }
        if (query.next()) { return QString::fromLatin1(first); }
    }
    return {};
}

QVector<WorkedOn> LogbookStore::workedOn(const QString& country)
{
    m_error.clear();
    QVector<WorkedOn> out;
    if (country.isEmpty() || !hasHistory()) { return out; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT band,mode_group,max(confirmed) FROM contacts WHERE deleted_at IS NULL AND country=? "
                    "AND band<>'' AND mode_group<>'' GROUP BY band,mode_group", {country})) {
        return out;
    }
    while (query.next()) { out.append({query.value(0).toString(), query.value(1).toString(), query.value(2).toInt() == 1}); }
    if (query.lastError().isValid()) { failDatabase(query.lastError(), false); }
    return out;
}

QVector<LogContact> LogbookStore::earlierWith(const QString& call, int limit)
{
    m_error.clear();
    const QString wanted = call.trimmed().toUpper();
    if (wanted.isEmpty()) { return {}; }
    if (!hasHistory()) {
        QVector<LogContact> rows = plainContacts({});
        rows.removeIf([&wanted](const LogContact& row) { return row.entry.call.trimmed().toUpper() != wanted; });
        return rows.mid(0, limit < 0 ? -1 : limit);
    }
    return readContacts("callsign=? AND +deleted_at IS NULL ORDER BY utc DESC,id DESC LIMIT ?", {wanted, limit});
}

ApplyResult LogbookStore::note(const ChangeSet& set)
{
    assertThread();
    return write(set, {}, [this](Writing& writing, ApplyResult&) {
        if (m_schema == 1) { return fail(m_notice); } // This layout has no history.
        for (const ContactChange& change : writing.set.changes) {
            std::optional<Stored> stored;
            if (!load(change.uid, stored)) { return false; }
            if (stored && !addHistory(writing, change.uid, stored->rev, LogAction::Edit, {}, writing.set.title)) { return false; }
        }
        return true;
    });
}

QVector<LogQuestion> LogbookStore::openQuestions() { return readQuestions(QStringLiteral("1")); }

QVector<LogQuestion> LogbookStore::openQuestions(QuestionKind kind)
{
    return readQuestions(QStringLiteral("q.kind=?"), {NereusSDR::nameOf(kind)});
}

std::optional<LogQuestion> LogbookStore::openQuestion(const QUuid& id)
{
    const QVector<LogQuestion> found = readQuestions(QStringLiteral("q.id=?"), {text(id)});
    return found.isEmpty() ? std::nullopt : std::optional<LogQuestion>(found.first());
}

std::optional<LogQuestion> LogbookStore::changeQuestionAbout(const QUuid& contact)
{
    // As saveQuestion() spells it. The kind is in words, for the index.
    const QVector<LogQuestion> found = readQuestions(QStringLiteral("q.kind='both-changed' AND q.contacts=?"),
                                                     {QStringLiteral("[\"%1\"]").arg(text(contact))});
    return found.isEmpty() ? std::nullopt : std::optional<LogQuestion>(found.first());
}

QVector<LogQuestion> LogbookStore::readQuestions(const QString& rest, const QVariantList& values)
{
    m_error.clear();
    QVector<LogQuestion> out;
    if (!hasHistory()) { return out; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT id,kind,contacts,details,asked_at FROM questions q WHERE " + rest + " AND " + QString::fromLatin1(kIsOpen)
                        + " ORDER BY asked_at,rowid", values)) {
        return out;
    }
    while (query.next()) {
        ++m_questionsRead;
        LogQuestion question;
        question.id = QUuid(query.value(0).toString());
        const QString name = query.value(1).toString();
        const std::optional<QuestionKind> kind = questionNamed(name);
        if (!kind) { continue; }
        question.kind = *kind;
        for (const auto& uid : QJsonDocument::fromJson(query.value(2).toByteArray()).array()) {
            question.contacts.append(QUuid(uid.toString()));
        }
        question.details = QJsonDocument::fromJson(query.value(3).toByteArray()).object();
        question.askedAt = QDateTime::fromSecsSinceEpoch(query.value(4).toLongLong(), QTimeZone::utc());
        out.append(question);
    }
    if (query.lastError().isValid()) { failDatabase(query.lastError(), false); }
    return out;
}

int LogbookStore::openQuestionCount()
{
    if (!hasHistory()) { return 0; }
    QSqlQuery query(m_db);
    return ask(query, "SELECT count(*) FROM questions q WHERE " + QString::fromLatin1(kIsOpen)) && query.next() ? query.value(0).toInt() : 0;
}

bool LogbookStore::beginRows()
{
    m_error.clear();
    if (!begin()) { return false; }
    if (m_schema >= LogbookSchema::kVersion) { return true; }
    m_db.rollback();
    return fail("This cannot be saved until the logbook is upgraded.");
}

bool LogbookStore::saveQuestion(const LogQuestion& question)
{
    if (question.id.isNull() || question.contacts.isEmpty()) {
        return fail("A question needs an identity and a contact.");
    }
    if (!beginRows()) { return false; }
    auto rollback = qScopeGuard([this] { m_db.rollback(); });
    QString id = text(question.id);
    bool known = false;
    {
        QSqlQuery query(m_db);
        if (!ask(query, "SELECT answer FROM questions WHERE id=?", {id})) { return false; }
        known = query.next();
        if (known && !query.value(0).isNull()) {
            return question.answer.isEmpty() || question.answer == query.value(0).toString()
                || fail("This question was already answered.");
        }
    }
    if (!known) {
        const QSet<QUuid> about(question.contacts.cbegin(), question.contacts.cend());
        QVector<LogQuestion> others;
        if (question.kind == QuestionKind::BothChanged && question.contacts.size() == 1) {
            if (const auto open = changeQuestionAbout(question.contacts.first())) { others.append(*open); }
        } else {
            others = readQuestions(QStringLiteral("q.kind=? AND json_array_length(q.contacts)=?"),
                                   {NereusSDR::nameOf(question.kind), question.contacts.size()});
        }
        for (const LogQuestion& open : std::as_const(others)) {
            if (QSet<QUuid>(open.contacts.cbegin(), open.contacts.cend()) == about) {
                id = text(open.id);
                known = true;
                break;
            }
        }
        if (!m_error.isEmpty()) { return false; }
    }
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const QString details = QString::fromUtf8(QJsonDocument(question.details).toJson(QJsonDocument::Compact));
    const QVariant answeredAt = question.answer.isEmpty() ? QVariant() : QVariant(now);
    QSqlQuery query(m_db);
    if (known) {
        if (!ask(query, "UPDATE questions SET details=?,answer=?,answered_at=? WHERE id=?",
                 {details, textOrNull(question.answer), answeredAt, id})) {
            return false;
        }
    } else {
        QJsonArray contacts;
        for (const QUuid& uid : question.contacts) { contacts.append(text(uid)); }
        if (!ask(query, "INSERT INTO questions(id,kind,contacts,details,asked_at,answer,answered_at) VALUES(?,?,?,?,?,?,?)",
                 {id, NereusSDR::nameOf(question.kind), QString::fromUtf8(QJsonDocument(contacts).toJson(QJsonDocument::Compact)),
                  details, question.askedAt.isValid() ? question.askedAt.toSecsSinceEpoch() : now,
                  textOrNull(question.answer), answeredAt})) {
            return false;
        }
    }
    rollback.dismiss();
    return commit(false);
}

QVector<QJsonObject> LogbookStore::readRows(const QString& table)
{
    m_error.clear();
    QVector<QJsonObject> out;
    if (!hasHistory()) { return out; }
    const bool places = table == "locations";
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT id,rev," + (places ? locationColumns().join(u',') : QStringLiteral("body")) + " FROM " + table
                        + (places ? " ORDER BY name COLLATE NOCASE,id" : " ORDER BY rowid"))) {
        return out;
    }
    while (query.next()) {
        QJsonObject row;
        if (places) {
            for (qsizetype i = 0; i < locationColumns().size(); ++i) {
                const QVariant value = query.value(int(i) + 2);
                if (!value.isNull()) { row.insert(locationColumns().at(i), QJsonValue::fromVariant(value)); }
            }
        } else {
            row = QJsonDocument::fromJson(query.value(2).toByteArray()).object();
        }
        row.insert("id", query.value(0).toString());
        row.insert("rev", query.value(1).toLongLong());
        out.append(row);
    }
    if (query.lastError().isValid()) { failDatabase(query.lastError(), false); }
    return out;
}

bool LogbookStore::saveRow(const QString& table, const QJsonObject& row)
{
    const QString id = row.value("id").toString();
    if (id.isEmpty()) { return fail("This has no identity, so it cannot be saved."); }
    QStringList columns{"body"};
    QVariantList values{id};
    if (table == "locations") {
        if (row.value("name").toString().trimmed().isEmpty()) { return fail("A location needs a name."); }
        columns = locationColumns();
        for (const QString& column : columns) {
            const QJsonValue value = row.value(column);
            values << (value.isDouble() ? QVariant(value.toDouble()) : textOrNull(value.toString().trimmed()));
        }
    } else {
        QJsonObject body = row;
        body.remove("id");
        body.remove("rev");
        values << QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact));
    }
    QString updates;
    for (const QString& column : std::as_const(columns)) { updates += "," + column + "=excluded." + column; }
    if (!beginRows()) { return false; }
    QSqlQuery query(m_db);
    if (!ask(query, "INSERT INTO " + table + "(id," + columns.join(u',') + ") VALUES(?"
                        + QStringLiteral(",?").repeated(columns.size()) + ") ON CONFLICT(id) DO UPDATE SET rev=rev+1"
                        + updates, values)) {
        m_db.rollback();
        return false;
    }
    query.finish();
    return commit(false);
}

bool LogbookStore::removeRow(const QString& table, const QString& id)
{
    if (!beginRows()) { return false; }
    QSqlQuery query(m_db);
    if (!ask(query, "DELETE FROM " + table + " WHERE id=?", {id})) {
        m_db.rollback();
        return false;
    }
    query.finish();
    return commit(false);
}

QVector<QJsonObject> LogbookStore::locations() { return readRows("locations"); }
bool LogbookStore::saveLocation(const QJsonObject& location) { return saveRow("locations", location); }
bool LogbookStore::removeLocation(const QString& id) { return removeRow("locations", id); }
QHash<QString, qint64> LogbookStore::contactsByLocation()
{
    m_error.clear();
    QHash<QString, qint64> out;
    if (!hasHistory()) { return out; }
    QSqlQuery query(m_db);
    if (!ask(query, "SELECT location_id,count(*) FROM contacts WHERE deleted_at IS NULL AND location_id<>'' "
                    "GROUP BY location_id")) { return out; }
    while (query.next()) { out.insert(query.value(0).toString(), query.value(1).toLongLong()); }
    return out;
}
QVector<QJsonObject> LogbookStore::views() { return readRows("views"); }
bool LogbookStore::saveView(const QJsonObject& view) { return saveRow("views", view); }
bool LogbookStore::removeView(const QString& id) { return removeRow("views", id); }
QVector<QJsonObject> LogbookStore::alerts() { return readRows("alerts"); }
bool LogbookStore::saveAlert(const QJsonObject& alert) { return saveRow("alerts", alert); }
bool LogbookStore::removeAlert(const QString& id) { return removeRow("alerts", id); }

} // namespace NereusSDR
