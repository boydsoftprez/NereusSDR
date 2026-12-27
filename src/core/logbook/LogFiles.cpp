// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original files of the station log.
#include "LogFiles.h"

#include "core/AdifLog.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookSchema.h"

#include <QCoreApplication>
#include <QIODevice>
#include <QRegularExpression>
#include <QThread>

#include <algorithm>

namespace NereusSDR::LogFiles {
namespace {

constexpr double kMilesPerKm = 0.621371192;

// Where the next field, <EOR> or <EOH> after `at` begins and ends, with the
// lengths counted as AdifLog::parse counts them.
struct Tag {
    enum class Kind { Field, EndOfRecord, EndOfHeader, None } kind{Kind::None};
    qsizetype start{0};
    qsizetype end{0};
};
Tag nextTag(const QByteArray& adif, qsizetype at)
{
    while (at < adif.size()) {
        const qsizetype open = adif.indexOf('<', at);
        const qsizetype close = open < 0 ? -1 : adif.indexOf('>', open);
        if (close < 0) { break; }
        const QByteArray name = adif.mid(open + 1, close - open - 1);
        at = close + 1;
        if (name.compare("EOR", Qt::CaseInsensitive) == 0) { return {Tag::Kind::EndOfRecord, open, at}; }
        if (name.compare("EOH", Qt::CaseInsensitive) == 0) { return {Tag::Kind::EndOfHeader, open, at}; }
        const QList<QByteArray> parts = name.split(':');
        bool ok = false;
        const int length = parts.size() < 2 ? -1 : parts.at(1).toInt(&ok);
        if (ok && length >= 0 && length <= adif.size() - at) { return {Tag::Kind::Field, open, at + length}; }
    }
    return {Tag::Kind::None, adif.size(), adif.size()};
}

bool isYes(const LogContact& contact, const char* field)
{
    const QString value = contact.field(QString::fromLatin1(field)).trimmed().toUpper();
    return value == u"Y" || value == u"V";
}

QByteArray quoted(QString value)
{
    // A spreadsheet runs a cell that begins so, also behind spaces. A plain
    // number, such as a report of -10, does no harm.
    static const QRegularExpression number(QStringLiteral("^[+-]?[0-9]+(\\.[0-9]+)?$"));
    static const QRegularExpression formula(QStringLiteral("^(\\s*[=+\\-@]|[\\t\\r\\n])"));
    if (formula.match(value).hasMatch() && !number.match(value).hasMatch()) { value.prepend(u'\''); }
    if (value.contains(u'"') || value.contains(u',') || value.contains(u'\n') || value.contains(u'\r')) {
        value.replace(u'"', QStringLiteral("\"\""));
        value = u'"' + value + u'"';
    }
    return value.toUtf8();
}

QByteArray lineOf(const QStringList& values)
{
    QByteArrayList out;
    for (const QString& value : values) { out << quoted(value); }
    return out.join(',') + "\r\n";
}

} // namespace

QByteArray adifHeader()
{
    return "NereusSDR logbook\n<ADIF_VER:5>3.1.4 <PROGRAMID:9>NereusSDR <EOH>\n";
}

QByteArray adifRecord(const LogContact& contact)
{
    // The log may hold a record that is not UTF-8, or is damaged. Those are
    // written anew from what could be read of them.
    const QByteArray record = contact.adif.trimmed();
    if (record.isValidUtf8() && nextTag(record, 0).kind == Tag::Kind::Field
        && record.right(5).compare("<EOR>", Qt::CaseInsensitive) == 0) {
        const auto parsed = AdifLog::parse(record);
        if (parsed.size() == 1 && parsed.first().timeOn.isValid()) { return record + "\n"; }
    }
    return contact.entry.toAdifRecord().toUtf8() + "\n";
}

bool writeAdif(QIODevice& device, const QVector<LogContact>& contacts)
{
    bool ok = device.write(adifHeader()) >= 0;
    for (const LogContact& contact : contacts) { ok = ok && device.write(adifRecord(contact)) >= 0; }
    return ok;
}

const QVector<Column>& columns()
{
    const auto tr = [](const char* words) { return QCoreApplication::translate("LogFiles", words); };
    static const QVector<Column> all{
        {QStringLiteral("utc"), tr("Date, time (UTC)")}, {QStringLiteral("call"), tr("Callsign")},
        {QStringLiteral("freq"), tr("MHz")}, {QStringLiteral("band"), tr("Band")}, {QStringLiteral("mode"), tr("Mode")},
        {QStringLiteral("sent"), tr("Sent")}, {QStringLiteral("rcvd"), tr("Rcvd")}, {QStringLiteral("name"), tr("Name")},
        {QStringLiteral("qth"), tr("QTH")}, {QStringLiteral("country"), tr("Country")},
        {QStringLiteral("state"), tr("State")}, {QStringLiteral("grid"), tr("Grid")},
        {QStringLiteral("miles"), tr("Miles")}, {QStringLiteral("confirmed"), tr("Confirmed")},
        {QStringLiteral("comment"), tr("Comment")}, {QStringLiteral("watts"), tr("Watts")},
        {QStringLiteral("myGrid"), tr("My grid")}, {QStringLiteral("park"), tr("Park")},
        {QStringLiteral("summit"), tr("Summit")}, {QStringLiteral("contest"), tr("Contest")}};
    return all;
}

QString titleOf(const QString& column)
{
    for (const Column& known : columns()) {
        if (known.id == column) { return known.title; }
    }
    return {};
}

QString cell(const LogContact& contact, const QString& column)
{
    const LogEntry& entry = contact.entry;
    if (column == u"utc") { return entry.timeOn.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")); }
    if (column == u"call") { return entry.call.trimmed().toUpper(); }
    if (column == u"freq") { return contact.field(QStringLiteral("FREQ")); }
    if (column == u"band") {
        return entry.band.trimmed().isEmpty() ? ContactFields::bandOf(entry.freqMHz) : entry.band.trimmed().toLower();
    }
    if (column == u"mode") { return ContactFields::modeName(entry.mode, entry.submode); }
    if (column == u"sent") { return entry.rstSent; }
    if (column == u"rcvd") { return entry.rstRcvd; }
    if (column == u"name") { return entry.name; }
    if (column == u"qth") { return entry.qth; }
    if (column == u"country") { return ContactFields::derive(entry).country; }
    if (column == u"state") { return ContactFields::derive(entry).state; }
    if (column == u"grid") { return ContactFields::normalized(QStringLiteral("GRIDSQUARE"), entry.gridSquare); }
    if (column == u"miles") {
        return entry.distanceKm > 0 ? QString::number(qRound64(entry.distanceKm * kMilesPerKm)) : QString();
    }
    if (column == u"confirmed") {
        QStringList by;
        if (isYes(contact, "LOTW_QSL_RCVD")) { by << QStringLiteral("LoTW"); }
        if (isYes(contact, "QSL_RCVD")) { by << QStringLiteral("card"); }
        if (isYes(contact, "EQSL_QSL_RCVD")) { by << QStringLiteral("eQSL"); }
        if (contact.field(QStringLiteral("APP_QRZLOG_STATUS")).trimmed().toUpper() == u"C") { by << QStringLiteral("QRZ"); }
        return by.join(QStringLiteral(" and "));
    }
    if (column == u"comment") { return entry.comment; }
    if (column == u"watts") { return contact.field(QStringLiteral("TX_PWR")); }
    if (column == u"myGrid") { return ContactFields::normalized(QStringLiteral("MY_GRIDSQUARE"), entry.myGridSquare); }
    if (column == u"park") {
        return entry.potaRef.trimmed().isEmpty() ? contact.field(QStringLiteral("POTA_REF")) : entry.potaRef.trimmed();
    }
    if (column == u"summit") { return entry.sotaRef.trimmed(); }
    if (column == u"contest") { return contact.field(QStringLiteral("CONTEST_ID")); }
    return {};
}

bool isConfirmed(const LogContact& contact) { return isYes(contact, "LOTW_QSL_RCVD") || isYes(contact, "QSL_RCVD"); }

QByteArray csvHeader(const QStringList& columns)
{
    QStringList titles;
    for (const QString& column : columns) { titles << titleOf(column); }
    // Without this mark a spreadsheet on Windows does not take it as UTF-8.
    return "\xEF\xBB\xBF" + lineOf(titles);
}

QByteArray csvRow(const LogContact& contact, const QStringList& columns)
{
    QStringList values;
    for (const QString& column : columns) { values << cell(contact, column); }
    return lineOf(values);
}

bool writeCsv(QIODevice& device, const QVector<LogContact>& contacts, const QStringList& columns)
{
    bool ok = device.write(csvHeader(columns)) >= 0;
    for (const LogContact& contact : contacts) { ok = ok && device.write(csvRow(contact, columns)) >= 0; }
    return ok;
}

// ---- import ---------------------------------------------------------------

Planner::Planner(const QByteArray& adif) : m_adif(adif) {}

bool Planner::next(LogbookStore& store)
{
    for (int done = 0; done < LogbookStore::kBatch; ++done) {
        qsizetype start = -1;
        qsizetype at = m_at;
        Tag tag;
        do {
            tag = nextTag(m_adif, at);
            at = tag.end;
            if (tag.kind == Tag::Kind::EndOfHeader) { start = -1; } // What came before it is not a contact.
            if (tag.kind == Tag::Kind::Field && start < 0) { start = tag.start; }
        } while (tag.kind == Tag::Kind::Field || tag.kind == Tag::Kind::EndOfHeader);
        m_at = at;
        // The last record of a file may lack its end.
        if (start >= 0) { take(store, m_adif.mid(start, tag.end - start)); }
        if (!m_plan.problem.isEmpty() || tag.kind == Tag::Kind::None) { return false; }
    }
    return true;
}

void Planner::take(LogbookStore& store, const QByteArray& record)
{
    const auto parsed = AdifLog::parse(record);
    const LogEntry entry = parsed.isEmpty() ? LogEntry() : parsed.first();
    const QMap<QString, QString> fields = LogbookStore::fieldsIn(record);
    // Midnight stands in for a time that is missing or none, such as "2500".
    static const QRegularExpression time(QStringLiteral("\\A(?:[0-9]{4}|[0-9]{6})\\z"));
    if (!entry.isValid() || !entry.timeOn.isValid() || !time.match(fields.value(QStringLiteral("TIME_ON")).trimmed()).hasMatch()
        || std::max(record.size(), LogbookStore::recordFrom(fields).size()) > LogbookStore::kLargestContact) {
        ++m_plan.unreadable;
        show(ImportPlan::Kind::Unreadable, entry);
        return;
    }
    // As a contact of an earlier version was identified, so that the same file
    // names the same contacts however often it is read.
    const QUuid uid = LogbookSchema::identityFor(entry.toAdifRecord().toUtf8());
    if (m_seen.contains(uid)) {
        ++m_plan.duplicate;
        show(ImportPlan::Kind::Duplicate, entry);
        return;
    }
    m_seen.insert(uid);
    const ContactChange change{uid, LogAction::Add, 0, fields};
    switch (store.isKnown(uid, record, entry)) {
    case LogbookStore::Known::CannotTell:
        m_plan.problem = store.error();
        break;
    case LogbookStore::Known::Identical:
        ++m_plan.duplicate;
        show(ImportPlan::Kind::Duplicate, entry);
        break;
    case LogbookStore::Known::Similar:
        ++m_plan.similar;
        m_plan.toAddToo.append(change);
        show(ImportPlan::Kind::Similar, entry);
        break;
    case LogbookStore::Known::New:
        ++m_plan.fresh;
        m_plan.toAdd.append(change);
        break;
    }
}

void Planner::show(ImportPlan::Kind kind, const LogEntry& entry)
{
    const int count = kind == ImportPlan::Kind::Duplicate ? m_plan.duplicate
        : kind == ImportPlan::Kind::Similar               ? m_plan.similar
                                                          : m_plan.unreadable;
    if (count > ImportPlan::kMostItems) { return; }
    m_plan.items.append({kind, entry.call.trimmed().toUpper(), entry.band.trimmed().toLower(),
                         ContactFields::modeName(entry.mode, entry.submode), entry.timeOn});
}

ImportPlan plan(LogbookStore& store, const QByteArray& adif)
{
    Planner planner(adif);
    while (planner.next(store)) { QThread::yieldCurrentThread(); }
    return planner.plan();
}

} // namespace NereusSDR::LogFiles
