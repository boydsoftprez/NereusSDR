// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original client for Wavelog's version 2 interface.
#include "WavelogV2Client.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"

#include <QDate>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QUrlQuery>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <utility>

namespace NereusSDR {
namespace WavelogFields {
namespace {

// Wavelog 3.2.6, Qso_resource.php: editable_fields(). It stores the ones marked
// here in capital letters.
struct Field {
    const char* name;
    bool capitals;
};
constexpr Field kPlain[] = {
    {"call", true}, {"band", false}, {"band_rx", false}, {"rst_sent", false}, {"rst_rcvd", false},
    {"gridsquare", true}, {"name", false}, {"comment", false}, {"notes", false}, {"qth", false},
    {"prop_mode", true}, {"sat_name", true}, {"sat_mode", true}, {"sota_ref", true}, {"pota_ref", true},
    {"wwff_ref", true}, {"iota", true}, {"sig", true}, {"sig_info", true}, {"darc_dok", true}, {"state", true},
    {"cnty", false}, {"cqz", false}, {"ituz", false}, {"qsl_via", false}, {"qsl_sent", true}, {"qsl_sent_via", true},
    {"qsl_rcvd", true}, {"qsl_rcvd_via", true}, {"email", false}, {"srx", false}, {"stx", false},
    {"srx_string", true}, {"stx_string", true}};
// numeric_fields() of the same file.
constexpr const char* kNumbers[] = {"cqz", "ituz", "srx", "stx"};

// The columns of Wavelog 3.2.6 that Logbook_model.php, import(), and PATCH fill
// as they are: letters, and whole numbers. A longer or another value makes its
// database fail the whole contact, with a 500 and no word about the reason.
struct Length {
    const char* name;
    int most;
};
constexpr Length kLengths[] = {
    {"address", 255}, {"ant_path", 2}, {"arrl_sect", 10}, {"band", 10}, {"band_rx", 10}, {"call", 64}, {"check", 8},
    {"class", 8}, {"cnty", 64}, {"cnty_alt", 255}, {"cont", 6}, {"country", 64}, {"contacted_op", 64}, {"contest_id", 64}, {"email", 255},
    {"eq_call", 64}, {"eqsl_qsl_rcvd", 2}, {"eqsl_qsl_sent", 2}, {"eqsl_status", 255}, {"eqsl_ag", 10}, {"force_init", 2},
    {"gridsquare", 12}, {"iota", 10}, {"lat", 15}, {"lon", 15}, {"lotw_qsl_rcvd", 2}, {"lotw_qsl_sent", 2},
    {"lotw_status", 255}, {"ms_shower", 64}, {"my_city", 64}, {"my_cnty", 64}, {"my_cnty_alt", 255}, {"my_country", 64},
    {"my_gridsquare", 12}, {"my_iota", 10}, {"my_lat", 15}, {"my_lon", 15}, {"my_name", 64}, {"my_postal_code", 64},
    {"my_rig", 255}, {"my_sig", 64}, {"my_sig_info", 128}, {"my_state", 64}, {"my_street", 64}, {"name", 128},
    {"operator", 64}, {"owner_callsign", 64}, {"pfx", 64}, {"precedence", 64}, {"prop_mode", 8}, {"public_key", 255},
    {"qslmsg", 255}, {"qslmsg_rcvd", 255}, {"qsl_rcvd", 2}, {"qsl_rcvd_via", 2}, {"qsl_sent", 2}, {"qsl_sent_via", 2},
    {"qsl_via", 255}, {"qso_complete", 6}, {"qth", 128}, {"rig", 255}, {"rst_rcvd", 64}, {"rst_sent", 64}, {"sat_mode", 64},
    {"sat_name", 64}, {"sig", 64}, {"sig_info", 128}, {"srx_string", 64}, {"state", 64}, {"stx_string", 64}, {"swl", 2},
    {"web", 128}, {"credit_granted", 64}, {"credit_submitted", 64}, {"address_intl", 255}, {"award_granted", 255},
    {"award_submitted", 255}, {"clublog_qso_upload_status", 20}, {"comment_intl", 255}, {"country_intl", 255},
    {"silent_key", 2}, {"skcc", 255}, {"darc_dok", 20}, {"hrdlog_qso_upload_status", 10}, {"my_antenna", 255},
    {"my_antenna_intl", 255}, {"my_city_intl", 255}, {"my_iota_island_id", 10}, {"my_name_intl", 255}, {"my_rig_intl", 255},
    {"my_sig_intl", 255}, {"my_sig_info_intl", 255}, {"my_sota_ref", 64}, {"my_street_intl", 255},
    {"my_usaca_counties", 255}, {"my_vucc_grids", 64}, {"name_intl", 255}, {"qrzcom_qso_upload_status", 10},
    {"qth_intl", 255}, {"region", 64}, {"morse_key_info", 255}, {"morse_key_type", 10}, {"rig_intl", 255},
    {"sig_intl", 255}, {"sig_info_intl", 255}, {"sota_ref", 64}, {"uksmg", 64}, {"usaca_counties", 255},
    {"vucc_grids", 255}, {"wwff_ref", 64}, {"my_wwff_ref", 64}, {"pota_ref", 128}, {"my_pota_ref", 128},
    {"my_darc_dok", 20}, {"qrzcom_qso_download_status", 10}, {"clublog_qso_download_status", 10}, {"dcl_qsl_rcvd", 10},
    {"dcl_qsl_sent", 10}};
constexpr const char* kWhole[] = {"cqz", "ituz", "srx", "stx", "fists", "fists_cc", "max_bursts", "nr_bursts", "nr_pings",
    "my_itu_zone", "my_fists", "my_country_intl", "ten_ten"};

QString text(const char* latin) { return QString::fromLatin1(latin); }

bool isNumber(const QString& field)
{
    return std::any_of(std::begin(kNumbers), std::end(kNumbers), [&](const char* one) { return field == QLatin1StringView(one); });
}

bool isTime(const QString& field) { return field == u"time_on" || field == u"time_off"; }
bool isFrequency(const QString& field) { return field == u"freq" || field == u"freq_rx"; }

// As much of the value as Wavelog's database takes.
QString fitting(const QString& field, const QString& value)
{
    if (std::any_of(std::begin(kWhole), std::end(kWhole), [&](const char* one) { return field == QLatin1StringView(one); })) {
        bool ok = false;
        value.toInt(&ok);
        return ok ? value : QString();
    }
    const auto length = std::find_if(std::begin(kLengths), std::end(kLengths),
                                     [&](const Length& one) { return field == QLatin1StringView(one.name); });
    if (length == std::end(kLengths) || value.size() <= length->most) { return value; }
    const QString out = value.left(length->most);
    return out.back().isHighSurrogate() ? out.chopped(1) : out;
}

QString dashed(const QString& date)
{
    return date.size() == 8 ? date.left(4) + u'-' + date.mid(4, 2) + u'-' + date.mid(6) : date;
}

// "140509" as "14:05:09" and "1405" as "14:05".
QString withColons(const QString& time)
{
    if (time.size() < 4 || time.contains(u':')) { return time; }
    const QString out = time.left(2) + u':' + time.mid(2, 2);
    return time.size() >= 6 ? out + u':' + time.mid(4, 2) : out;
}

QString spelled(const QString& field, const QString& value)
{
    const QString plain = value.trimmed();
    if (isTime(field) || isFrequency(field) || plain.isEmpty()) { return plain; }
    if (isNumber(field)) {
        bool ok = false;
        const int number = plain.toInt(&ok);
        return ok ? QString::number(number) : plain;
    }
    const QString out = ContactFields::normalized(field, plain);
    const bool capitals = field == u"mode"
        || std::any_of(std::begin(kPlain), std::end(kPlain),
                       [&](const Field& one) { return one.capitals && field == QLatin1StringView(one.name); });
    return capitals && field != u"gridsquare" ? out.toUpper() : out;
}

void put(Values& out, const QString& field, const QString& value)
{
    const QString plain = spelled(field, value);
    if (!plain.isEmpty()) { out.insert(field, plain); }
}

// Any JSON value as text, and nothing for null.
QString textOf(const QJsonValue& value)
{
    return value.isDouble() ? QString::number(value.toDouble(), 'g', 15) : value.toVariant().toString();
}

} // namespace

Values ofRecord(const QByteArray& adif)
{
    const QMap<QString, QString> has = LogbookStore::fieldsIn(adif);
    const auto value = [&has](const char* name) { return has.value(text(name)).trimmed(); };
    Values out;
    for (const Field& one : kPlain) { put(out, text(one.name), has.value(text(one.name).toUpper())); }
    if (!out.contains(text("band"))) { put(out, text("band"), ContactFields::bandOf(value("FREQ").toDouble())); }
    const QString submode = value("SUBMODE");
    put(out, text("mode"), submode.isEmpty() ? value("MODE") : submode);
    for (const char* name : {"FREQ", "FREQ_RX"}) {
        put(out, text(name).toLower(), ContactFields::normalized(text(name), value(name)));
    }
    put(out, text("tx_pwr"), value("TX_PWR"));
    for (const char* name : {"QSLSDATE", "QSLRDATE"}) { put(out, text(name).toLower(), dashed(value(name))); }
    if (const QString date = value("QSO_DATE"), time = value("TIME_ON"); !date.isEmpty()) {
        put(out, text("time_on"), dashed(date) + u' ' + withColons(time));
        if (const QString off = value("TIME_OFF"); !off.isEmpty()) {
            const QString lastDate = value("QSO_DATE_OFF");
            put(out, text("time_off"), dashed(lastDate.isEmpty() ? date : lastDate) + u' ' + withColons(off));
        }
    }
    return out;
}

Values ofWavelog(const QJsonObject& contact)
{
    Values out;
    for (const Field& one : kPlain) { put(out, text(one.name), textOf(contact.value(text(one.name)))); }
    const QString submode = textOf(contact.value(text("submode"))).trimmed();
    put(out, text("mode"), submode.isEmpty() ? textOf(contact.value(text("mode"))) : submode);
    for (const char* name : {"freq", "freq_rx"}) {
        // 0 is how a frequency that was never given is stored.
        if (const QString hz = textOf(contact.value(text(name))).section(u'.', 0, 0); hz != u"0") { put(out, text(name), hz); }
    }
    put(out, text("tx_pwr"), textOf(contact.value(text("tx_pwr"))));
    for (const char* name : {"qslsdate", "qslrdate"}) { put(out, text(name), textOf(contact.value(text(name))).left(10)); }
    put(out, text("time_on"), textOf(contact.value(text("qso_date"))));
    put(out, text("time_off"), textOf(contact.value(text("qso_date_off"))));
    return out;
}

bool same(const QString& field, const QString& a, const QString& b)
{
    QString left = spelled(field, a);
    QString right = spelled(field, b);
    if (isTime(field)) {
        constexpr qsizetype kToTheMinute = 16; // "2026-01-31 14:05"
        if (left.size() == kToTheMinute || right.size() == kToTheMinute) {
            left.truncate(kToTheMinute);
            right.truncate(kToTheMinute);
        }
    } else if (field == u"qsl_sent" || field == u"qsl_rcvd") {
        // Wavelog 3.2.6, Logbook_model.php: import() stores N when there is none.
        if (left.isEmpty()) { left = u'N'; }
        if (right.isEmpty()) { right = u'N'; }
    }
    return left == right;
}

Values differences(const Values& before, const Values& now)
{
    Values out;
    const auto look = [&](const Values& all) {
        for (auto it = all.cbegin(); it != all.cend(); ++it) {
            if (!same(it.key(), before.value(it.key()), now.value(it.key()))) { out.insert(it.key(), now.value(it.key())); }
        }
    };
    look(before);
    look(now);
    return out;
}

QByteArray fitted(const QByteArray& adif)
{
    QMap<QString, QString> has = LogbookStore::fieldsIn(adif);
    bool isCut = false;
    for (auto it = has.begin(); it != has.end();) {
        const QString value = fitting(it.key().toLower(), it.value().trimmed());
        isCut = isCut || value != it.value().trimmed();
        if (value.isEmpty()) {
            it = has.erase(it);
        } else {
            *it++ = value;
        }
    }
    return isCut ? LogbookStore::recordFrom(has) : adif;
}

QJsonObject toAdd(const QByteArray& record)
{
    const QByteArray adif = fitted(record);
    const QMap<QString, QString> has = LogbookStore::fieldsIn(adif);
    QJsonObject out;
    for (auto it = has.cbegin(); it != has.cend(); ++it) {
        const QString name = it.key().toLower();
        const QString value = it.value().trimmed();
        if (value.isEmpty() || name.startsWith(u"app_")) { continue; }
        if (isFrequency(name)) {
            // Qso_resource.php, body_to_record(): hertz.
            const qint64 hz = ContactFields::normalized(it.key(), value).toLongLong();
            if (hz > 0) { out.insert(name, hz); }
        } else {
            out.insert(name, name == u"qso_date" || name == u"qso_date_off" ? dashed(value) : value);
        }
    }
    if (!out.contains(text("band"))) {
        if (const QString band = ofRecord(adif).value(text("band")); !band.isEmpty()) { out.insert(text("band"), band); }
    }
    return out;
}

QJsonObject toChange(const Values& fields, const Values& whole)
{
    QJsonObject out;
    for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
        const QString& name = it.key();
        const QString& value = it.value();
        if (isTime(name) || name == u"qslsdate" || name == u"qslrdate") { continue; }
        if (isFrequency(name) && !value.isEmpty()) {
            out.insert(name, value.toLongLong());
        } else if (name == u"tx_pwr") {
            out.insert(name, value.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(value.toDouble()));
        } else if (value.isEmpty()) {
            // Without a mode Wavelog makes it AM, and a number that is not there
            // is null: its database refuses an empty text.
            if (name != u"mode" && name != u"band" && name != u"call") {
                out.insert(name, isNumber(name) ? QJsonValue(QJsonValue::Null) : QJsonValue(value));
            }
        } else if (const QString some = fitting(name, value); !some.isEmpty()) {
            out.insert(name, some);
        }
    }
    // Qso_resource.php, build_update_data(): the date and the time go together,
    // and without a time_off that is set to time_on too. The date of a card that
    // goes without one becomes today or is taken away, by its new status.
    for (const auto& [status, date] : {std::pair{"qsl_sent", "qslsdate"}, std::pair{"qsl_rcvd", "qslrdate"}}) {
        if (fields.contains(text(status)) || fields.contains(text(date))) { out.insert(text(date), whole.value(text(date))); }
    }
    if (fields.contains(text("time_on")) || fields.contains(text("time_off"))) {
        const QString on = whole.value(text("time_on"));
        const QString off = whole.value(text("time_off"));
        out.insert(text("qso_date"), on.left(10));
        out.insert(text("time_on"), on.mid(11));
        if (!off.isEmpty()) { out.insert(text("time_off"), off.mid(11)); }
    }
    return out;
}

// Qso_resource.php, build_update_data(): PATCH has no date for the end. It is on
// the day of the start, or on the next one when it is before the start and in the
// first hour.
bool takesTimes(const Values& whole)
{
    const QString on = whole.value(text("time_on"));
    const QString off = whole.value(text("time_off"));
    if (off.isEmpty()) { return true; }
    const bool isNextDay = off.mid(11) < on.mid(11) && off.mid(11, 2) == u"00";
    return off.left(10) == QDate::fromString(on.left(10), Qt::ISODate).addDays(isNextDay ? 1 : 0).toString(Qt::ISODate);
}

QString plainLine(QString text)
{
    for (QChar& c : text) {
        if (c.category() == QChar::Other_Control) { c = u' '; }
    }
    return text.simplified();
}

} // namespace WavelogFields

namespace {

constexpr int kLongestWords = 200;

QString plainText(const QString& words, const QString& key)
{
    QString out = wavelogWords(words);
    return key.isEmpty() ? out.left(kLongestWords) : out.replace(key, QStringLiteral("(key)")).left(kLongestWords);
}

} // namespace

QString wavelogWords(const QString& html)
{
    static const QRegularExpression tag(QStringLiteral("<[^>]*>"));
    QString out = html;
    out.replace(tag, QStringLiteral(" "));
    // What PHP's htmlentities() makes of these.
    for (const auto& [name, letter] : {std::pair{"&#039;", '\''}, {"&quot;", '"'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&amp;", '&'}}) {
        out.replace(QLatin1StringView(name), QString(QLatin1Char(letter)));
    }
    return out.simplified();
}

QStringList WavelogV2Client::neededPermissions()
{
    QStringList out;
    for (const char* one : {kReadContacts, kWriteContacts, kDeleteContacts, kReadStations, kWriteRadio}) {
        out.append(QString::fromLatin1(one));
    }
    return out;
}

QString WavelogV2Client::permissionName(const QString& scope)
{
    // Wavelog 3.2.6, scope_labels() in Qso_, Station_ and Radio_resource.php.
    static const QMap<QString, QString> names{
        {QStringLiteral("qso:read"), QStringLiteral("Read QSOs")},
        {QStringLiteral("qso:write"), QStringLiteral("Create and update QSOs")},
        {QStringLiteral("qso:delete"), QStringLiteral("Delete QSOs")},
        {QStringLiteral("station:read"), QStringLiteral("Read station locations")},
        {QStringLiteral("radio:write"), QStringLiteral("Create and update radios")}};
    return names.value(scope, scope);
}

WavelogV2Client::WavelogV2Client(QObject* context, int timeoutMs) : m_context(context), m_http(timeoutMs) {}

void WavelogV2Client::use(const QUrl& radioUrl, const QString& key, const QString& radioName)
{
    m_radioUrl = radioUrl;
    m_key = key;
    m_radioName = radioName;
}

QUrl WavelogV2Client::urlOf(const QString& path, const QList<std::pair<QString, QString>>& query) const
{
    QUrl url = m_radioUrl;
    if (url.isEmpty()) { return url; }
    url.setPath(url.path().chopped(QStringLiteral("radio").size()) + path);
    if (!query.isEmpty()) {
        QUrlQuery all;
        for (const auto& [name, value] : query) {
            all.addQueryItem(name, QString::fromLatin1(QUrl::toPercentEncoding(value)));
        }
        url.setQuery(all);
    }
    return url;
}

void WavelogV2Client::ask(const QByteArray& verb, const QUrl& url, const QJsonObject& body, Done done)
{
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("Authorization", "Bearer " + m_key.toUtf8());
    QByteArray bytes;
    if (!body.isEmpty()) {
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        bytes = QJsonDocument(body).toJson(QJsonDocument::Compact);
    }
    m_http.send(request, verb, bytes, m_context, [this, verb, done = std::move(done)](const ServiceReply& reply) {
        const Answer answer = read(verb, reply);
        if (answer.problem != ServiceProblem::BadAnswer || reply.status != 404) {
            done(answer);
            return;
        }
        // Not even Wavelog's own "not found", so this may be one without version 2.
        isTooOld([done, answer](std::optional<bool> tooOld) {
            Answer out = answer;
            if (tooOld.value_or(false)) { out.problem = ServiceProblem::TooOld; }
            done(out);
        });
    });
}

// Wavelog 3.2.6, Api_v2.php and Api_v2_exception.php: {"data":...,"meta":{...}}
// or {"error":{"code","message","details"}}, and nothing at all after DELETE.
WavelogV2Client::Answer WavelogV2Client::read(const QByteArray& verb, const ServiceReply& reply) const
{
    Answer out;
    out.retryAfterSec = reply.retryAfterSec;
    if (reply.failure == ServiceReply::Failure::NoAnswer) {
        out.problem = ServiceProblem::NoAnswer;
        return out;
    }
    if (verb == "DELETE" && reply.status == 204) {
        out.ok = true;
        return out;
    }
    const QJsonObject body = QJsonDocument::fromJson(reply.body).object();
    if ((reply.status == 200 || reply.status == 201) && body.contains(QStringLiteral("data"))
        && body.value(QStringLiteral("meta")).isObject()) {
        out.ok = true;
        out.data = body.value(QStringLiteral("data"));
        out.meta = body.value(QStringLiteral("meta")).toObject();
        return out;
    }
    const QJsonObject error = body.value(QStringLiteral("error")).toObject();
    const QString code = error.value(QStringLiteral("code")).toString();
    const QJsonObject details = error.value(QStringLiteral("details")).toObject();
    out.words = plainText(error.value(QStringLiteral("message")).toString(), m_key);
    // Wavelog's own refusals come before it does anything. Only a fault inside
    // it can come after.
    out.untouched = !code.isEmpty() && reply.status >= 400 && reply.status < 500;
    if (reply.status == 408 || reply.status == 429 || reply.status >= 500) {
        out.problem = ServiceProblem::NoAnswer;
        out.fault = code == u"internal_error";
    } else if (code == u"unauthorized" || code == u"invalid_token" || code == u"token_expired"
               || code == u"club_access_revoked") {
        out.problem = ServiceProblem::KeyRefused;
    } else if (code == u"insufficient_scope") {
        out.problem = ServiceProblem::KeyLacksPermission;
        out.missing = details.value(QStringLiteral("required_scope")).toString();
    } else if (code == u"insufficient_club_permission") {
        out.problem = ServiceProblem::KeyLacksPermission;
    } else if (code == u"forbidden") {
        out.problem = ServiceProblem::StationRefused; // station_profile_id does not belong to the API key owner
    } else if (code == u"method_not_allowed") {
        out.problem = ServiceProblem::TooOld;
    } else if (code == u"not_found") {
        out.notThere = true;
    } else if (code == u"validation_error" || code == u"invalid_json") {
        out.refused = true;
        // The words are in the language of the server, the names here are not.
        out.duplicate = !details.value(QStringLiteral("duplicate")).toArray().isEmpty();
    } else {
        out.problem = ServiceProblem::BadAnswer;
    }
    return out;
}

void WavelogV2Client::token(Done done) { ask("GET", urlOf(QStringLiteral("v2/token")), {}, std::move(done)); }

void WavelogV2Client::stations(Done done) { ask("GET", urlOf(QStringLiteral("v2/station")), {}, std::move(done)); }

void WavelogV2Client::list(qint64 sinceId, int page, Done done)
{
    ask("GET", urlOf(QStringLiteral("v2/qso"), {{QStringLiteral("since_id"), QString::number(sinceId)},
                                                {QStringLiteral("page"), QString::number(page)},
                                                {QStringLiteral("per_page"), QString::number(kPerReading)}}),
        {}, std::move(done));
}

void WavelogV2Client::find(int station, const QString& call, const QDate& at, Done done)
{
    QList<std::pair<QString, QString>> query{
        {QStringLiteral("station_id"), QString::number(station)},
        {QStringLiteral("qso_since"), at.addDays(-1).toString(Qt::ISODate)},
        {QStringLiteral("qso_until"), at.addDays(1).toString(Qt::ISODate)},
        {QStringLiteral("per_page"), QString::number(kMostPerPage)}};
    // Api_v2_resource.php, normalize_callsign(): anything else is an error. The
    // caller compares the call itself anyway.
    static const QRegularExpression allowed(QStringLiteral("^[A-Z0-9/\\-]{1,30}$"));
    if (allowed.match(call).hasMatch()) { query.append({QStringLiteral("callsign"), call}); }
    ask("GET", urlOf(QStringLiteral("v2/qso"), query), {}, std::move(done));
}

void WavelogV2Client::one(qint64 id, Done done)
{
    ask("GET", urlOf(QStringLiteral("v2/qso/%1").arg(id)), {}, std::move(done));
}

void WavelogV2Client::add(const QByteArray& adif, int station, Done done)
{
    QJsonObject body = WavelogFields::toAdd(adif);
    body.insert(QStringLiteral("station_profile_id"), station);
    ask("POST", urlOf(QStringLiteral("v2/qso")), body, std::move(done));
}

void WavelogV2Client::change(qint64 id, const QJsonObject& fields, Done done)
{
    ask("PATCH", urlOf(QStringLiteral("v2/qso/%1").arg(id)), fields, std::move(done));
}

void WavelogV2Client::remove(qint64 id, Done done)
{
    ask("DELETE", urlOf(QStringLiteral("v2/qso/%1").arg(id)), {}, std::move(done));
}

void WavelogV2Client::sendRadio(qint64 hz, const QString& mode, Done done)
{
    // Radio_resource.php, create(): hertz.
    ask("POST", urlOf(QStringLiteral("v2/radio")),
        {{QStringLiteral("radio"), m_radioName}, {QStringLiteral("frequency"), hz}, {QStringLiteral("mode"), mode}},
        std::move(done));
}

void WavelogV2Client::isTooOld(std::function<void(std::optional<bool>)> done)
{
    const auto request = [this](const QString& path) {
        QNetworkRequest out(urlOf(path));
        out.setRawHeader("Accept", "application/json");
        return out;
    };
    m_http.send(request(QStringLiteral("v2/token")), "GET", {}, m_context, [this, request, done = std::move(done)](const ServiceReply& reply) {
        const QJsonObject body = QJsonDocument::fromJson(reply.body).object();
        if (reply.status == 401 && body.value(QStringLiteral("error")).isObject()) {
            done(false);
            return;
        }
        if (reply.status != 404) {
            done(std::nullopt);
            return;
        }
        // Another server at this address also has no such page. Wavelog 3.2.6,
        // Api.php: version() has always answered this without a key.
        QNetworkRequest version = request(QStringLiteral("version"));
        version.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        m_http.send(version, "POST", "{}", m_context, [done](const ServiceReply& second) {
            const QJsonObject said = QJsonDocument::fromJson(second.body).object();
            const bool wavelog = second.status == 401 && said.value(QStringLiteral("status")).toString() == u"failed";
            done(wavelog ? std::optional<bool>(true) : std::nullopt);
        });
    });
}

} // namespace NereusSDR
