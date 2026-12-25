// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original stand-in for a Wavelog server.
#include "FakeWavelogServer.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace NereusSDR::Test {
namespace {

QByteArray json(int status, const QJsonObject& body, const QByteArray& headers = {})
{
    return FakeHttpService::whole(status, QJsonDocument(body).toJson(QJsonDocument::Compact),
                                  "Content-Type: application/json\r\n" + headers);
}

QByteArray data(const QJsonValue& value, int status = 200, QJsonObject meta = {})
{
    meta.insert("timestamp", "2026-01-31T00:00:00Z");
    return json(status, {{"data", value}, {"meta", meta}});
}

QByteArray error(int status, const QString& code, const QString& message, const QJsonObject& details = {},
                 const QByteArray& headers = {})
{
    QJsonObject body{{"code", code}, {"message", message}};
    if (!details.isEmpty()) { body.insert("details", details); }
    return json(status, {{"error", body}}, headers);
}

QByteArray noSuchPage() { return FakeHttpService::whole(404, "<html>404 Page Not Found</html>"); }

QString colons(QString time)
{
    time.remove(':');
    time = time.leftJustified(6, '0');
    return time.left(2) + ':' + time.mid(2, 2) + ':' + time.mid(4, 2);
}

// Qso_resource.php, editable_fields().
const QStringList kEditable{"call", "band", "band_rx", "rst_sent", "rst_rcvd", "gridsquare", "name", "comment", "notes",
    "qth", "prop_mode", "sat_name", "sat_mode", "sota_ref", "pota_ref", "wwff_ref", "iota", "sig", "sig_info", "darc_dok",
    "state", "cnty", "cqz", "ituz", "qsl_via", "qsl_sent", "qsl_sent_via", "qsl_rcvd", "qsl_rcvd_via", "email", "srx",
    "stx", "srx_string", "stx_string"};
const QStringList kCapitals{"call", "gridsquare", "sat_name", "sat_mode", "prop_mode", "sota_ref", "pota_ref", "wwff_ref", "iota",
    "sig", "sig_info", "darc_dok", "qsl_sent", "qsl_sent_via", "qsl_rcvd", "qsl_rcvd_via", "srx_string", "stx_string"};
const QStringList kNumbers{"cqz", "ituz", "srx", "stx"};
const QStringList kReported{"mode", "submode", "freq", "freq_rx", "qso_date", "qso_date_off", "qslsdate", "qslrdate", "operator",
    "owner_callsign", "tx_pwr", "contest_id", "station_callsign", "my_sota_ref", "my_pota_ref", "my_wwff_ref", "my_sig",
    "my_sig_info", "my_gridsquare", "my_vucc_grids"};

// install/assets/install.sql, adif_modes: the ones below each mode, and which
// submodes stand for another mode when nothing else is said.
const QMap<QString, QStringList> kModes{
    {"SSB", {"USB", "LSB"}}, {"CW", {"PCW"}}, {"DIGITALVOICE", {"C4FM", "DMR", "DSTAR"}},
    {"MFSK", {"FT4", "JS8", "FST4", "FST4W", "Q65", "JTMS", "FSQCALL", "MFSK4", "MFSK8", "MFSK11", "MFSK16", "MFSK22", "MFSK31",
              "MFSK32", "MFSK64", "MFSK128"}},
    {"PSK", {"PSK31", "PSK63", "PSK63F", "PSK125", "PSK250", "PSK500", "PSK1000", "QPSK31", "QPSK63", "QPSK125", "QPSK250", "QPSK500"}},
    {"JT65", {"JT65A", "JT65B", "JT65C"}}, {"JT9", {"JT9-1", "JT9-2", "JT9-5", "JT9-10", "JT9-30"}},
    {"HELL", {"FMHELL", "FSKHELL", "HELL80", "HFSK", "PSKHELL"}}, {"RTTY", {"ASCI"}},
    {"DYNAMIC", {"VARAHF", "VARASATELLITE", "VARAFM1200", "VARAFM9600"}}};

QString mainMode(const QString& mode)
{
    for (auto it = kModes.cbegin(); it != kModes.cend(); ++it) {
        if (it.value().contains(mode)) { return it.key(); }
    }
    return mode;
}

// The same file, bands: hertz for SSB, for data and for CW. The two odd ones
// are odd there.
const QMap<QString, std::array<qint64, 3>> kBands{
    {"160m", {1900000, 1838000, 1830000}}, {"80m", {3700000, 3583000, 3550000}}, {"60m", {5330000, 5330000, 5260000}},
    {"40m", {7100000, 7040000, 7020000}}, {"30m", {10120000, 10145000, 10120000}}, {"20m", {14200000, 14080000, 14020000}},
    {"17m", {18130000, 18105000, 18080000}}, {"15m", {21300000, 21080000, 21020000}}, {"12m", {24950000, 24925000, 24900000}},
    {"10m", {28300000, 28120000, 28050000}}, {"6m", {50150000, 50230000, 50090000}}, {"4m", {70200000, 70200000, 70200000}},
    {"2m", {144300000, 144370000, 144050000}}, {"1.25m", {222100000, 222100000, 222100000}},
    {"70cm", {432200000, 432088000, 432050000}}, {"33cm", {902100000, 902100000, 902100000}},
    {"23cm", {1296000000, 1296138000, 129600000}}, {"13cm", {2320800000, 2320800000, 2320800000}},
    {"9cm", {3410000000, 3410000000, 3400000000}}, {"6cm", {5670000000, 5670000000, 5670000000}},
    {"3cm", {10225000000, 10225000000, 10225000000}}, {"1.25cm", {24000000000, 24000000000, 240000000000}}};

// config/adif_propmodes.php.
const QStringList kPropagation{"AS", "AUR", "AUE", "BS", "ECH", "EME", "ES", "FAI", "F2", "GWAVE", "INTERNET", "ION", "IRL", "LOS",
    "MS", "RPT", "RS", "SAT", "TEP", "TR"};

// Logbook_model.php, is_valid_callsign(), and input_validation_helper.php.
bool fits(const char* pattern, const QString& value)
{
    return QRegularExpression(QString::fromLatin1(pattern)).match(value.trimmed().toUpper()).hasMatch();
}
bool isCall(const QString& value) { return fits("^[A-Z0-9/\\-]{1,30}$", value); }
bool isSatMode(const QString& value) { return fits("^[A-Z](/?[A-Z])?$", value); }
bool isGrid(const QString& value) { return fits("^[A-R]{2}([0-9]{2}([A-X]{2}([0-9]{2}([A-X]{2})?)?)?)?$", value); }
double watts(double value) { return std::round(value * 1000) / 1000; }

// Frequency.php, convert_band().
qint64 defaultFrequency(const QString& band, const QString& mode)
{
    if (!kBands.contains(band.toLower())) { return 0; }
    const QString main = mode.toUpper();
    return kBands[band.toLower()][main == "SSB" || main == "USB" || main == "LSB" ? 0 : main == "CW" ? 2 : 1];
}

// The columns of TABLE_HRD_CONTACTS_V01.
const QMap<QString, int> kLengths{{"call", 64}, {"band", 10}, {"band_rx", 10}, {"name", 128}, {"qth", 128}, {"rst_sent", 64},
    {"rst_rcvd", 64}, {"gridsquare", 12}, {"iota", 10}, {"mode", 12}, {"prop_mode", 8}, {"sat_name", 64}, {"sat_mode", 64},
    {"sig", 64}, {"sig_info", 128}, {"srx_string", 64}, {"stx_string", 64}, {"state", 64}, {"cnty", 64}, {"email", 255},
    {"qsl_via", 255}, {"qsl_sent", 2}, {"qsl_rcvd", 2}, {"qsl_sent_via", 2}, {"qsl_rcvd_via", 2}, {"darc_dok", 20}, {"sota_ref", 64},
    {"wwff_ref", 64}, {"pota_ref", 128}, {"contest_id", 64}, {"operator", 64}};

QJsonValue stored(const QString& field, const QJsonValue& value)
{
    if (kNumbers.contains(field)) {
        const QString text = value.toVariant().toString();
        return text.isEmpty() ? QJsonValue() : QJsonValue(text.toInt());
    }
    if (!value.isString()) { return value; }
    const QString text = value.toString().left(kLengths.value(field, -1));
    return kCapitals.contains(field) ? QJsonValue(text.trimmed().toUpper()) : QJsonValue(text);
}

// Whether the database takes all of it as it is.
bool isTaken(const QJsonObject& body, bool isChange)
{
    for (auto it = body.begin(); it != body.end(); ++it) {
        const QString value = it.value().toVariant().toString();
        bool ok = false;
        value.toInt(&ok);
        if (kNumbers.contains(it.key()) ? !ok && !it.value().isNull() && (isChange || !value.isEmpty())
                                        : value.size() > kLengths.value(it.key(), int(value.size()))) { return false; }
    }
    return true;
}

QByteArray fault() { return error(500, "internal_error", "Internal server error"); }

void setMode(QJsonObject& contact, const QString& mode)
{
    if (mode.isEmpty()) { // The first main mode of its list, whatever it was before.
        contact["mode"] = "AM";
        contact["submode"] = "";
        return;
    }
    const QString main = mainMode(mode);
    contact["mode"] = main;
    contact["submode"] = main == mode ? QJsonValue() : QJsonValue(mode);
}

} // namespace

FakeWavelogServer::FakeWavelogServer(QObject* parent) : QObject(parent)
{
    m_http.answerer = [this](const Request& request) {
        const QByteArray out = answer(request);
        if (lose > 0 && request.verb == loseVerb) {
            --lose;
            return QByteArray();
        }
        return out;
    };
}

QList<QJsonObject> FakeWavelogServer::bodies(const QByteArray& verb, const QByteArray& path) const
{
    QList<QJsonObject> out;
    static const QRegularExpression number("/\\d+$");
    for (const Request& request : requests()) {
        const QString plain = QUrl(QString::fromLatin1(request.path)).path().remove(number);
        if (request.verb == verb && plain.endsWith(QString::fromLatin1(path))) {
            out.append(QJsonDocument::fromJson(request.body).object());
        }
    }
    return out;
}

int FakeWavelogServer::put(const QJsonObject& given, int station)
{
    // Qso_resource.php, format_qso(): every field is always reported.
    QJsonObject contact = given;
    for (const QString& field : kEditable + kReported) {
        if (!contact.contains(field)) { contact[field] = QJsonValue(); }
    }
    // Of the station location. Only the first two are not empty here.
    for (const auto& [field, value] : {std::pair{"station_callsign", "K1ABC"}, {"my_gridsquare", "FN42AB"}, {"my_vucc_grids", ""},
                                       {"my_sota_ref", ""}, {"my_pota_ref", ""}, {"my_wwff_ref", ""}, {"my_sig", ""}, {"my_sig_info", ""}}) {
        if (contact[QLatin1StringView(field)].isNull()) { contact[QLatin1StringView(field)] = QLatin1StringView(value); }
    }
    contact["id"] = ++m_last;
    contact["station_id"] = station;
    contacts.insert(m_last, contact);
    return m_last;
}

int FakeWavelogServer::renumber(int id)
{
    QJsonObject contact = contacts.take(id);
    contact["id"] = ++m_last;
    contacts.insert(m_last, contact);
    return m_last;
}

void FakeWavelogServer::reuse(int id, QJsonObject contact)
{
    const int last = m_last;
    contact = contacts.take(put(contact, contact["station_id"].toInt(3)));
    contact["id"] = id;
    m_last = std::max(last, id);
    contacts.insert(id, contact);
}

QByteArray FakeWavelogServer::answer(const Request& request)
{
    const QString path = QUrl(QString::fromLatin1(request.path)).path();
    const QString before = "/log/index.php/api/";
    if (!path.startsWith(before)) { return noSuchPage(); }
    const QString rest = path.mid(before.size());
    if (!rest.startsWith("v2/") || !version2) { return version1(request, rest); }
    if (!request.head.toLower().contains("accept-language: en")) { wrongs << "a request without a language"; }

    static const QRegularExpression bearer("\r\nauthorization: bearer ([^\r]+)", QRegularExpression::CaseInsensitiveOption);
    const QString token = bearer.match(QString::fromLatin1(request.head)).captured(1);
    if (token.isEmpty()) { return error(401, "unauthorized", "Missing API token"); }
    if (!keys.contains(token)) { return error(401, "invalid_token", "Invalid API key"); }
    const Key key = keys.value(token);
    if (busy > 0) {
        --busy;
        return error(429, "rate_limited", "Too many requests", {{"retry_after", 1}}, "Retry-After: 1\r\n");
    }
    const QStringList parts = rest.split('/');
    const QString resource = parts.value(1);
    const int id = parts.value(2).toInt();
    const QJsonObject body = QJsonDocument::fromJson(request.body).object();
    // What the client can do is checked first, and then what the key may.
    if (!corrections && (request.verb == "PATCH" || request.verb == "DELETE")) {
        return error(405, "method_not_allowed", "Method not allowed", {}, "Allow: GET, POST\r\n");
    }
    const auto lacks = [&key](const QString& scope) { return !key.scopes.contains(scope); };
    const auto refuse = [](const QString& scope) {
        return error(403, "insufficient_scope", "Missing scope", {{"required_scope", scope}});
    };
    if (resource == "token") {
        return data(QJsonObject{{"id", 5}, {"name", "Invented"}, {"owner", "K1ABC"}, {"user_id", key.user},
                                {"scopes", QJsonArray::fromStringList(key.scopes)}, {"expires_at", QJsonValue()}});
    }
    if (resource == "station") {
        if (request.verb != "GET") { wrongs << "a change to a station location"; }
        if (lacks("station:read")) { return refuse("station:read"); }
        QJsonArray out;
        for (auto it = stations.cbegin(); it != stations.cend(); ++it) {
            if (it.value() == key.user) {
                QJsonObject place{{"id", it.key()}, {"name", QString("Place %1").arg(it.key())}, {"callsign", "K1ABC"}};
                const QJsonObject more = places.value(it.key());
                for (auto one = more.begin(); one != more.end(); ++one) { place[one.key()] = one.value(); }
                out.append(place);
            }
        }
        return data(out);
    }
    if (resource == "radio" && request.verb == "POST") {
        if (lacks("radio:write")) { return refuse("radio:write"); }
        if (body["radio"].toString().isEmpty() || !body["frequency"].isDouble()) {
            return error(400, "validation_error", "Invalid field(s): frequency");
        }
        return data(body, 201);
    }
    if (resource != "qso") { return error(404, "not_found", "Unknown resource"); }
    const QString scope = request.verb == "GET" ? "qso:read" : request.verb == "DELETE" ? "qso:delete" : "qso:write";
    if (lacks(scope)) { return refuse(scope); }
    return contact(request, key, id, body);
}

QByteArray FakeWavelogServer::contact(const Request& request, const Key& key, int id, const QJsonObject& body)
{
    if (request.verb == "POST") { return add(key, body); }
    if (id == 0) { return list(request, key); }
    if (!contacts.contains(id) || stations.value(contacts[id]["station_id"].toInt()) != key.user) {
        return error(404, "not_found", "QSO not found");
    }
    if (request.verb == "GET") { return data(contacts.value(id)); }
    if (request.verb == "DELETE") {
        contacts.remove(id);
        return "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n";
    }
    return change(id, body);
}

QByteArray FakeWavelogServer::list(const Request& request, const Key& key)
{
    const QUrlQuery query(QUrl(QString::fromLatin1(request.path)).query());
    const auto value = [&query](const QString& name) { return query.queryItemValue(name, QUrl::FullyDecoded); };
    const int per = std::clamp(value("per_page").isEmpty() ? 50 : value("per_page").toInt(), 1, mostPerPage);
    const int page = std::max(1, value("page").toInt());
    static const QRegularExpression allowed("^[A-Z0-9/\\-]{1,30}$");
    if (!value("callsign").isEmpty() && !allowed.match(value("callsign")).hasMatch()) {
        return error(400, "validation_error", "Invalid callsign");
    }
    if (!value("station_id").isEmpty() && stations.value(value("station_id").toInt()) != key.user) {
        return error(403, "forbidden", "station_id does not belong to the API key owner");
    }
    const int since = value("since_id").toInt(), station = value("station_id").toInt();
    const QString call = value("callsign"), from = value("qso_since"), until = value("qso_until");
    struct Row {
        QString at; // Which is in the order of time.
        int id;
        QJsonObject contact;
    };
    QList<Row> found;
    for (const QJsonObject& one : std::as_const(contacts)) {
        const QString at = one["qso_date"].toString(), day = at.left(10);
        const int id = one["id"].toInt(), its = one["station_id"].toInt();
        if (stations.value(its) != key.user || id <= since || (station != 0 && its != station)
            || (!call.isEmpty() && one["call"].toString() != call) || (!from.isEmpty() && day < from)
            || (!until.isEmpty() && day > until)) { continue; }
        found.append({at, id, one});
    }
    std::sort(found.begin(), found.end(), [](const Row& a, const Row& b) { return a.at != b.at ? a.at > b.at : a.id > b.id; });
    QJsonArray rows;
    for (const Row& one : found.mid((page - 1) * per, per)) { rows.append(one.contact); }
    const int pages = int((found.size() + per - 1) / per);
    QJsonObject meta{{"page", page}, {"per_page", per}, {"count", rows.size()}, {"total", found.size()},
                     {"total_pages", pages}, {"has_more", page < pages}};
    if (spoil && value("callsign").isEmpty() && !spoil(page, rows, meta)) {
        return FakeHttpService::whole(500, "<html>A Database Error Occurred</html>");
    }
    return data(rows, 200, meta);
}

QByteArray FakeWavelogServer::add(const Key& key, const QJsonObject& body)
{
    const int station = body["station_profile_id"].toInt();
    if (stations.value(station) != key.user) {
        return error(403, "forbidden", "station_profile_id does not belong to the API key owner");
    }
    for (const char* needed : {"call", "band", "mode", "qso_date", "time_on"}) {
        if (body[QLatin1StringView(needed)].toString().isEmpty()) {
            return error(400, "validation_error", QString("Missing required field(s): %1").arg(needed));
        }
    }
    const QString band = body["band"].toString().toLower();
    const qint64 hz = body["freq"].toInteger() > 0 ? body["freq"].toInteger() : defaultFrequency(band, body["mode"].toString());
    const auto wrong = [](const char* words) {
        return error(400, "validation_error", QString::fromLatin1(words),
                     {{"critical", QJsonArray()}, {"validation", QJsonArray{QString::fromLatin1(words)}}, {"duplicate", QJsonArray()}});
    };
    // Logbook_model.php, import(), in its order.
    if (!isCall(body["call"].toString())) { return wrong("The call &#039;K1.ABC&#039; is <b>wrong</b>"); }
    if (const QString mode = body["prop_mode"].toString(); !mode.isEmpty() && !kPropagation.contains(mode.trimmed().toUpper())) {
        return wrong("The propagation mode is wrong");
    }
    if (const QString mode = body["sat_mode"].toString(); !mode.isEmpty() && !isSatMode(mode)) { return wrong("The satellite mode is wrong"); }
    if (hz == 0) { return wrong("Unknown band"); }

    // What is not given is empty, but for numbers and dates. Only these are put
    // in capital letters, and the others stay as they were sent.
    QJsonObject made{{"station_id", station}, {"operator", body["operator"].toString()}, {"contest_id", body["contest_id"].toString()},
                     {"owner_callsign", body["owner_callsign"].toString()}, {"freq", QString::number(hz)},
                     {"tx_pwr", watts(body.contains("tx_pwr") ? body["tx_pwr"].toVariant().toDouble() : 100.0)}};
    for (const QString& field : kEditable) {
        const QString value = body[field].toVariant().toString().left(kLengths.value(field, -1));
        made[field] = kNumbers.contains(field) ? stored(field, body[field])
            : QJsonValue(field == "call" ? value.trimmed().toUpper() : field == "darc_dok" || field == "state" ? value.toUpper() : value);
    }
    made["band"] = band;
    if (body["freq_rx"].toInteger() > 0) { made["freq_rx"] = QString::number(body["freq_rx"].toInteger()); }
    if (made["qsl_rcvd"].toString().toUpper() == "V") { made["qsl_rcvd"] = "Y"; }
    if (!body.contains("gridsquare")) {
        made["gridsquare"] = QJsonValue();
    } else if (const QString grid = body["gridsquare"].toString(); grid.size() < 4 || !isGrid(grid)) {
        made["gridsquare"] = "";
    }
    for (const char* card : {"qslsdate", "qslrdate"}) {
        const QDate day = QDate::fromString(body[QLatin1StringView(card)].toString().remove('-'), "yyyyMMdd");
        if (day.isValid()) { made[QLatin1StringView(card)] = day.toString(Qt::ISODate) + " 00:00:00"; }
    }
    const QString submode = body["submode"].toString();
    setMode(made, submode.isEmpty() ? body["mode"].toString() : submode);
    if (!submode.isEmpty()) {
        made["mode"] = body["mode"];
        made["submode"] = submode;
    }
    // What Wavelog fills in by itself.
    for (const char* status : {"qsl_sent", "qsl_rcvd"}) {
        if (made[QLatin1StringView(status)].toString().isEmpty()) { made[QLatin1StringView(status)] = "N"; }
    }
    if (made["cqz"].isNull()) { made["cqz"] = made["call"].toString().startsWith("DL") ? 14 : 5; }
    if (made["sig"].toString().isEmpty()) { made["sig_info"] = ""; }
    const QString off = body["time_off"].toString();
    const QString date = body["qso_date"].toString();
    if (!QDate::fromString(date, Qt::ISODate).isValid()) { return error(400, "validation_error", "Invalid date"); }
    made["qso_date"] = date + ' ' + colons(body["time_on"].toString());
    const QString last = colons(off.isEmpty() ? body["time_on"].toString() : off);
    const bool isNextDay = last < colons(body["time_on"].toString()); // import() goes by nothing else.
    made["qso_date_off"] = QDate::fromString(date, Qt::ISODate).addDays(isNextDay ? 1 : 0).toString(Qt::ISODate) + ' ' + last;
    for (const QJsonObject& has : std::as_const(contacts)) {
        if (has["station_id"] == made["station_id"] && has["call"] == made["call"] && has["band"] == made["band"]
            && has["mode"] == made["mode"] && has["qso_date"].toString().left(16) == made["qso_date"].toString().left(16)) {
            // Logbook_model.php, import(): the same minute. The 15 minutes of
            // import_check() are for what LoTW, eQSL and QRZ send to Wavelog.
            // In the language of the server, which the client may not go by.
            return error(400, "validation_error", "Doppelt vorhanden",
                         {{"critical", QJsonArray()}, {"validation", QJsonArray()}, {"duplicate", QJsonArray{"Doppelt"}}});
        }
    }
    if ((strict && !isTaken(body, false)) || (!faultyCall.isEmpty() && made["call"] == faultyCall)) { return fault(); }
    return data(contacts.value(put(made, station)), 201);
}

QByteArray FakeWavelogServer::change(int id, const QJsonObject& body)
{
    QJsonObject next = contacts.value(id);
    bool any = false;
    const auto invalid = [](const QString& field) { return error(400, "validation_error", "Invalid field(s): " + field); };
    // Qso_resource.php, build_update_data().
    static const QMap<QString, QString> letters{{"qsl_sent", "YNRQI"}, {"qsl_rcvd", "YNRIV"}, {"qsl_sent_via", "BDEM"},
                                                {"qsl_rcvd_via", "BDEM"}};
    for (auto it = letters.begin(); it != letters.end(); ++it) {
        const QString value = body[it.key()].toString().trimmed().toUpper();
        if (body.contains(it.key()) && (value.size() > 1 || (!value.isEmpty() && !it.value().contains(value)))) { return invalid(it.key()); }
    }
    for (const QString& field : {QString("qslsdate"), QString("qslrdate")}) {
        const QString value = body[field].toString();
        if (!value.isEmpty() && !QDate::fromString(value, Qt::ISODate).isValid()) { return invalid(field); }
    }
    if (const QString value = body["gridsquare"].toString(); !value.isEmpty() && !isGrid(value)) { return invalid("gridsquare"); }
    if (const QString value = body["sat_mode"].toString(); !value.isEmpty() && !isSatMode(value)) { return invalid("sat_mode"); }
    if (const QString value = body["prop_mode"].toString(); !value.isEmpty() && !kPropagation.contains(value.trimmed().toUpper())) {
        return invalid("prop_mode");
    }
    if (const QString value = body["email"].toString(); !value.isEmpty() && !value.contains('@')) { return invalid("email"); }
    if (body.contains("call") && !isCall(body["call"].toString())) { return invalid("call"); }
    if (body.contains("tx_pwr") && !body["tx_pwr"].isDouble() && !body["tx_pwr"].isNull()) { return invalid("tx_pwr"); }
    if (body.contains("qso_date") != body.contains("time_on")) {
        return error(400, "validation_error", "qso_date and time_on must be supplied together");
    }
    if (body.contains("qso_date")) {
        const QStringList date = body["qso_date"].toString().split('-');
        // A day that the month does not have is one of the next month.
        const int days = date.value(2).toInt();
        const QDate day = days < 1 || days > 31 ? QDate() : QDate(date.value(0).toInt(), date.value(1).toInt(), 1).addDays(days - 1);
        if (!day.isValid()) { return invalid("qso_date"); }
        const QString on = colons(body["time_on"].toString());
        const QString given = body["time_off"].toString();
        const QString off = given.isEmpty() ? on : colons(given);
        // Only an end in the first hour of a day counts as the day after.
        const bool isNextDay = off < on && off.startsWith("00");
        next["qso_date"] = day.toString(Qt::ISODate) + ' ' + on;
        next["qso_date_off"] = day.addDays(isNextDay ? 1 : 0).toString(Qt::ISODate) + ' ' + off;
        any = true;
    }
    // A card without its date gets today's, and one that is not sent has none.
    for (const auto& [status, date] : {std::pair<QString, QString>{"qsl_sent", "qslsdate"}, {"qsl_rcvd", "qslrdate"}}) {
        if (!body.contains(status) || body.contains(date)) { continue; }
        const QString value = body[status].toString().trimmed().toUpper();
        if (value == "Y") { next[date] = today.toString(Qt::ISODate) + " 00:00:00"; }
        if (value == "N") { next[date] = QJsonValue(); }
    }
    for (auto it = body.begin(); it != body.end(); ++it) {
        if (it.value().isArray() || it.value().isObject()) { return error(400, "validation_error", "Not a scalar"); }
        if (kEditable.contains(it.key())) {
            next[it.key()] = stored(it.key(), it.value());
        } else if (it.key() == "mode") {
            setMode(next, it.value().toString());
        } else if (it.key() == "freq" || it.key() == "freq_rx") {
            if (it.value().isDouble() && it.value().toDouble() != double(it.value().toInteger())) { wrongs << "a frequency that is not whole"; }
            next[it.key()] = QString::number(it.value().toVariant().toLongLong()); // Taken away, it is 0.
        } else if (it.key() == "tx_pwr") {
            next["tx_pwr"] = it.value().isNull() ? it.value() : QJsonValue(watts(it.value().toDouble()));
        } else if (it.key() == "qslsdate" || it.key() == "qslrdate") {
            next[it.key()] = it.value().toString().isEmpty() ? QJsonValue() : QJsonValue(it.value().toString() + " 00:00:00");
        } else if (it.key() != "qso_date" && it.key() != "time_on" && it.key() != "time_off") {
            wrongs << "a change to " + it.key();
            continue;
        }
        any = true;
    }
    if (!any) { return error(400, "validation_error", "No editable fields in request body"); }
    if ((strict && !isTaken(body, true)) || (!faultyCall.isEmpty() && next["call"] == faultyCall)) { return fault(); }
    contacts[id] = next;
    return data(next);
}

// Api.php. Before 3.1.0 this is all there is.
QByteArray FakeWavelogServer::version1(const Request& request, const QString& path)
{
    const QJsonObject body = QJsonDocument::fromJson(request.body).object();
    const auto refused = [] { return json(401, {{"status", "failed"}, {"reason", "missing or invalid api key"}}); };
    if (path == "version") { return refused(); }
    if (path.startsWith("station_info/")) {
        if (!oldKeys.contains(path.section('/', 1))) { return refused(); }
        if (!listsForOldKeys) { return noSuchPage(); }
        QJsonArray out;
        for (auto it = stations.cbegin(); it != stations.cend(); ++it) {
            out.append(QJsonObject{{"station_id", it.key()}, {"station_profile_name", "Place"}, {"station_callsign", "K1ABC"}});
        }
        return FakeHttpService::whole(200, QJsonDocument(out).toJson(QJsonDocument::Compact));
    }
    if (path != "qso" && path != "radio") { return noSuchPage(); }
    if (!oldKeys.contains(body["key"].toString())) { return refused(); }
    if (path == "radio") { return json(200, {{"status", "success"}}); }
    static const QRegularExpression call("<CALL:\\d+>([^<\\s]+)", QRegularExpression::CaseInsensitiveOption);
    put({{"call", call.match(body["string"].toString()).captured(1)}}, body["station_profile_id"].toVariant().toInt());
    return json(201, {{"status", "created"}, {"adif_count", 1}, {"adif_errors", 0}});
}

} // namespace NereusSDR::Test
