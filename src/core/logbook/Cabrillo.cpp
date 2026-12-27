// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contest log files.
#include "Cabrillo.h"

#include "core/logbook/ContactFields.h"

#include <QHash>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <utility>

namespace NereusSDR {
namespace {

// The longest NAME, SOAPBOX and OPERATORS, and the longest line of an ADDRESS.
constexpr int kWordsLength = 75;
constexpr int kAddressLength = 45;
constexpr int kAddressLines = 6;

struct Spelling {
    char16_t letter;
    const char* plain;
};
// Letters that do not come apart into a Latin letter and a mark.
constexpr Spelling kSpellings[] = {
    {u'\u00c6', "AE"}, {u'\u00d0', "D"}, {u'\u00d8', "O"}, {u'\u00de', "Th"}, {u'\u00df', "ss"}, {u'\u00e6', "ae"},
    {u'\u00f0', "d"}, {u'\u00f8', "o"}, {u'\u00fe', "th"}, {u'\u0110', "D"}, {u'\u0111', "d"}, {u'\u0131', "i"},
    {u'\u0141', "L"}, {u'\u0142', "l"}, {u'\u0152', "OE"}, {u'\u0153', "oe"}, {u'\u2010', "-"}, {u'\u2013', "-"},
    {u'\u2014', "-"}, {u'\u2018', "'"}, {u'\u2019', "'"}, {u'\u201c', "\""}, {u'\u201d', "\""},
    // Greek.
    {u'\u0391', "A"}, {u'\u0392', "V"}, {u'\u0393', "G"}, {u'\u0394', "D"}, {u'\u0395', "E"}, {u'\u0396', "Z"},
    {u'\u0397', "I"}, {u'\u0398', "Th"}, {u'\u0399', "I"}, {u'\u039a', "K"}, {u'\u039b', "L"}, {u'\u039c', "M"},
    {u'\u039d', "N"}, {u'\u039e', "X"}, {u'\u039f', "O"}, {u'\u03a0', "P"}, {u'\u03a1', "R"}, {u'\u03a3', "S"},
    {u'\u03a4', "T"}, {u'\u03a5', "Y"}, {u'\u03a6', "F"}, {u'\u03a7', "Ch"}, {u'\u03a8', "Ps"}, {u'\u03a9', "O"},
    {u'\u03c2', "s"},
    // Cyrillic, without the letters that come apart.
    {u'\u0402', "Dj"}, {u'\u0404', "Ye"}, {u'\u0406', "I"}, {u'\u0408', "J"}, {u'\u0409', "Lj"}, {u'\u040a', "Nj"},
    {u'\u040b', "C"}, {u'\u040f', "Dz"}, {u'\u0410', "A"}, {u'\u0411', "B"}, {u'\u0412', "V"}, {u'\u0413', "G"},
    {u'\u0414', "D"}, {u'\u0415', "E"}, {u'\u0416', "Zh"}, {u'\u0417', "Z"}, {u'\u0418', "I"}, {u'\u041a', "K"},
    {u'\u041b', "L"}, {u'\u041c', "M"}, {u'\u041d', "N"}, {u'\u041e', "O"}, {u'\u041f', "P"}, {u'\u0420', "R"},
    {u'\u0421', "S"}, {u'\u0422', "T"}, {u'\u0423', "U"}, {u'\u0424', "F"}, {u'\u0425', "Kh"}, {u'\u0426', "Ts"},
    {u'\u0427', "Ch"}, {u'\u0428', "Sh"}, {u'\u0429', "Shch"}, {u'\u042a', ""}, {u'\u042b', "Y"}, {u'\u042c', ""},
    {u'\u042d', "E"}, {u'\u042e', "Yu"}, {u'\u042f', "Ya"}, {u'\u0490', "G"},
};

QString spelled(QChar letter)
{
    static const QHash<char16_t, QString> all = [] {
        QHash<char16_t, QString> out;
        for (const Spelling& one : kSpellings) { out.insert(one.letter, QString::fromLatin1(one.plain)); }
        return out;
    }();
    if (const auto found = all.constFind(letter.unicode()); found != all.cend()) { return *found; }
    // Small letters are spelled as their capital is.
    return all.value(letter.toUpper().unicode()).toLower();
}

QStringList wrapped(const QString& words, int length)
{
    QStringList out;
    QString line;
    for (QString word : words.split(u' ', Qt::SkipEmptyParts)) {
        while (word.size() > length) {
            if (!line.isEmpty()) { out << std::exchange(line, {}); }
            out << word.left(length);
            word.remove(0, length);
        }
        if (word.isEmpty()) { continue; }
        if (!line.isEmpty() && line.size() + 1 + word.size() > length) { out << std::exchange(line, {}); }
        line += (line.isEmpty() ? QString() : QStringLiteral(" ")) + word;
    }
    if (!line.isEmpty()) { out << line; }
    return out;
}

QString frequencyOf(const LogContact& contact, const QString& band, bool& madeUp)
{
    static const QHash<QString, QString> kNames{
        {"6m", "50"}, {"4m", "70"}, {"2m", "144"}, {"1.25m", "222"}, {"70cm", "432"}, {"33cm", "902"}, {"23cm", "1.2G"},
        {"13cm", "2.3G"}, {"9cm", "3.4G"}, {"6cm", "5.7G"}, {"3cm", "10G"}, {"1.25cm", "24G"}, {"6mm", "47G"},
        {"4mm", "75G"}, {"2.5mm", "122G"}, {"2mm", "134G"}, {"1mm", "241G"}, {"submm", "LIGHT"}};
    if (const auto name = kNames.constFind(band); name != kNames.cend()) { return *name; }
    // Whole kilohertz, and never beyond the end of the band.
    if (contact.entry.freqMHz > 0.0) { return QString::number(qint64(std::floor(contact.entry.freqMHz * 1000.0 + 1e-6))); }
    static const QHash<QString, QString> kLowest{{"160m", "1800"}, {"80m", "3500"}, {"40m", "7000"},
                                                 {"20m", "14000"}, {"15m", "21000"}, {"10m", "28000"}};
    madeUp = true;
    return kLowest.value(band, QStringLiteral("0"));
}

QString modeOf(const LogEntry& entry)
{
    const QString group = ContactFields::modeGroup(entry.mode, entry.submode);
    const QString mode = entry.mode.trimmed().toUpper();
    if (group == u"CW") { return QStringLiteral("CW"); }
    if (group == u"PHONE") { return mode == u"FM" ? QStringLiteral("FM") : QStringLiteral("PH"); }
    return mode == u"RTTY" ? QStringLiteral("RY") : QStringLiteral("DG");
}

} // namespace

QString Cabrillo::plainLetters(const QString& text)
{
    QString out;
    for (const QChar letter : text.normalized(QString::NormalizationForm_KD)) {
        if (letter.unicode() >= 0x20 && letter.unicode() < 0x7f) {
            out += letter;
        } else if (letter.isSpace()) {
            out += u' ';
        } else if (!letter.isMark()) {
            out += spelled(letter);
        }
    }
    return out.simplified();
}

QString CabrilloNotes::inWords() const
{
    QStringList out = spelled;
    if (notCounted > 0) {
        out << (notCounted == 1 ? QStringLiteral("1 contact is marked as not to be counted: its exchange is missing, or its band or mode "
                                                 "is not in this contest.")
                                : QStringLiteral("%1 contacts are marked as not to be counted: their exchange is missing, or their band "
                                                 "or mode is not in this contest.").arg(notCounted));
    }
    if (madeUpFrequency) { out << QStringLiteral("Where the log has no frequency, the file has the start of the band."); }
    if (oneTransmitter) {
        out << QStringLiteral("The log does not say which of your two transmitters made a contact, so the file has them all as "
                              "transmitter 0. Change the last column of the others to 1 before you send it.");
    }
    return out.join(u' ');
}

QByteArray Cabrillo::start(const CabrilloHeader& header, CabrilloNotes& notes)
{
    QString out;
    const auto put = [&out](const char* tag, const QString& value) {
        out += QString::fromLatin1(tag) + u':' + (value.isEmpty() ? QString() : u' ' + value) + u'\n';
    };
    const auto category = [&put](const char* tag, const QString& value) {
        if (!value.isEmpty()) { put(tag, value); }
    };
    // `what` names it in a note when it could not be written as it was typed.
    const auto plain = [&notes](const QString& what, const QString& typed) {
        const QString text = plainLetters(typed);
        if (text == typed.simplified()) { return text; }
        notes.spelled << (text.isEmpty()
            ? QStringLiteral("%1 is left out: this file takes Latin letters only. Type it in Latin letters to have it in.").arg(what)
            : QStringLiteral("This file takes plain Latin letters only, so %1 is written as \"%2\".").arg(what.toLower(), text));
        return text;
    };
    const ContestSession& session = header.session;
    const bool fieldDay = Contests::isFieldDay(session.contest);
    put("START-OF-LOG", QStringLiteral("3.0"));
    put("CONTEST", session.contest);
    put("CALLSIGN", session.call);
    put("LOCATION", header.location.trimmed().toUpper());
    category("CATEGORY-OPERATOR", header.categoryOperator);
    category("CATEGORY-ASSISTED", header.categoryAssisted);
    category("CATEGORY-BAND", header.categoryBand);
    category("CATEGORY-MODE", fieldDay ? QStringLiteral("MIXED")
        : session.contest == QLatin1StringView(Contests::kCqWwCw) ? QStringLiteral("CW") : QStringLiteral("SSB"));
    category("CATEGORY-POWER", header.categoryPower);
    category("CATEGORY-TRANSMITTER", header.categoryTransmitter);
    category("CATEGORY-OVERLAY", header.categoryOverlay);
    put("CLAIMED-SCORE", QString::number(header.claimedScore));
    put("CLUB", plain(QStringLiteral("The club"), header.club));
    put("CREATED-BY", plainLetters(header.createdBy));
    put("NAME", plain(QStringLiteral("The name"), header.name).left(kWordsLength).trimmed());
    QStringList address;
    plain(QStringLiteral("The address"), header.address.join(u' '));
    for (const QString& line : header.address) { address += wrapped(plainLetters(line), kAddressLength); }
    if (address.isEmpty()) { address << QString(); }
    for (const QString& line : address.mid(0, kAddressLines)) { put("ADDRESS", line); }
    if (address.size() > kAddressLines) {
        notes.spelled << QStringLiteral("The address is too long. The file has its first %1 lines.").arg(kAddressLines);
    }
    category("EMAIL", plainLetters(header.email));
    QString operators = plainLetters(header.operators).toUpper();
    operators.replace(QRegularExpression(QStringLiteral("[ ,;]+")), QStringLiteral(" "));
    QStringList lines = wrapped(operators, kWordsLength);
    if (lines.isEmpty()) { lines << session.call; }
    for (const QString& line : std::as_const(lines)) { put("OPERATORS", line); }
    lines.clear();
    plain(QStringLiteral("The comment"), header.soapbox.join(u' '));
    for (const QString& line : header.soapbox) { lines += wrapped(plainLetters(line), kWordsLength); }
    if (lines.isEmpty()) { lines << QString(); }
    for (const QString& line : std::as_const(lines)) { put("SOAPBOX", line); }
    return out.toLatin1();
}

QByteArray Cabrillo::line(const CabrilloHeader& header, const LogContact& contact, CabrilloNotes& notes)
{
    const LogEntry& entry = contact.entry;
    const QString contest = header.session.contest;
    const bool fieldDay = Contests::isFieldDay(contest);
    QString band = ContactFields::normalized(QStringLiteral("BAND"), entry.band);
    if (band.isEmpty()) { band = ContactFields::bandOf(entry.freqMHz); }

    QString received = Contests::exchange(contest, contact.field(QStringLiteral("SRX_STRING")));
    // As other programs log it.
    if (received.isEmpty() && fieldDay) {
        received = Contests::exchange(contest, contact.field(QStringLiteral("CLASS")) + u' ' + contact.field(QStringLiteral("ARRL_SECT")));
    } else if (received.isEmpty()) {
        received = Contests::exchange(contest, contact.field(QStringLiteral("CQZ")));
    }
    QString sent = Contests::exchange(contest, contact.field(QStringLiteral("STX_STRING")));
    if (sent.isEmpty()) { sent = header.session.sent; }
    const bool good = !received.isEmpty()
        && Contests::counts(contest, band, ContactFields::modeGroup(entry.mode, entry.submode));
    if (!good) { ++notes.notCounted; }
    const QString missing = QStringLiteral("-");

    // Zones are written in 6 columns after a report in 3. Field Day has no
    // report, and its class and section take 3 columns each.
    const auto side = [&](const QString& call, const QString& report, const QString& exchange) {
        const QString who = call.trimmed().toUpper().leftJustified(13) + u' ';
        if (fieldDay) {
            return who + exchange.section(u' ', 0, 0).leftJustified(3) + u' ' + exchange.section(u' ', 1, 1).leftJustified(3);
        }
        const QString usual = entry.mode.trimmed().toUpper() == u"CW" ? QStringLiteral("599") : QStringLiteral("59");
        return who + (report.trimmed().isEmpty() ? usual : report.trimmed()).leftJustified(3) + u' ' + exchange.leftJustified(6);
    };
    if (received.isEmpty()) { received = fieldDay ? missing + u' ' + missing : missing; }
    QString out = (good ? QStringLiteral("QSO: ") : QStringLiteral("X-QSO: "))
        + frequencyOf(contact, band, notes.madeUpFrequency).rightJustified(5) + u' ' + modeOf(entry) + u' '
        + entry.timeOn.toUTC().toString(QStringLiteral("yyyy-MM-dd HHmm")) + u' '
        + side(header.session.call, entry.rstSent, sent) + u' ' + side(entry.call, entry.rstRcvd, received);
    // Only the entries that may use two transmitters say which one it was.
    if (!fieldDay && header.categoryOperator == u"MULTI-OP"
        && (header.categoryTransmitter == u"ONE" || header.categoryTransmitter == u"TWO")) {
        if (header.categoryTransmitter == u"TWO") { notes.oneTransmitter = true; }
        out += QStringLiteral(" 0");
    }
    while (out.endsWith(u' ')) { out.chop(1); }
    return out.toLatin1() + '\n';
}

QByteArray Cabrillo::end() { return "END-OF-LOG:\n"; }

QByteArray cabrillo(const CabrilloHeader& header, const QVector<LogContact>& contacts, CabrilloNotes* notes)
{
    CabrilloNotes said;
    QVector<LogContact> inOrder = contacts;
    std::stable_sort(inOrder.begin(), inOrder.end(),
                     [](const LogContact& a, const LogContact& b) { return a.entry.timeOn < b.entry.timeOn; });
    QByteArray out = Cabrillo::start(header, said);
    for (const LogContact& contact : std::as_const(inOrder)) { out += Cabrillo::line(header, contact, said); }
    if (notes) { *notes = said; }
    return out + Cabrillo::end();
}

} // namespace NereusSDR
