// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original stand-in for a Wavelog server.
#include "FakeWavelogServer.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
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

QDateTime timeOf(const QJsonObject& contact)
{
    return QDateTime::fromString(contact["qso_date"].toString(), "yyyy-MM-dd HH:mm:ss");
}

// Qso_resource.php, editable_fields().
const QStringList kEditable{"call", "band", "band_rx", "rst_sent", "rst_rcvd", "gridsquare", "name", "comment", "notes",
    "qth", "prop_mode", "sat_name", "sat_mode", "sota_ref", "pota_ref", "wwff_ref", "iota", "sig", "sig_info", "darc_dok",
    "state", "cnty", "cqz", "ituz", "qsl_via", "qsl_sent", "qsl_sent_via", "qsl_rcvd", "qsl_rcvd_via", "email", "srx",
    "stx", "srx_string", "stx_string"};
const QStringList kCapitals{"call", "gridsquare", "sat_name", "sat_mode", "sota_ref", "pota_ref", "wwff_ref", "iota",
    "sig", "sig_info", "darc_dok", "qsl_sent", "qsl_sent_via", "qsl_rcvd", "qsl_rcvd_via", "srx_string", "stx_string"};
const QStringList kNumbers{"cqz", "ituz", "srx", "stx"};
const QStringList kReported{"mode", "submode", "freq", "freq_rx", "qso_date", "qso_date_off", "qslsdate", "qslrdate", "operator",
    "owner_callsign", "tx_pwr", "contest_id", "station_callsign", "my_sota_ref", "my_pota_ref", "my_wwff_ref", "my_sig",
    "my_sig_info", "my_gridsquare", "my_vucc_grids"};
// Submodes and the mode each belongs to.
const QMap<QString, QString> kSubmodes{{"USB", "SSB"}, {"LSB", "SSB"}, {"FT4", "MFSK"}, {"PSK31", "PSK"}};

QJsonValue stored(const QString& field, const QJsonValue& value)
{
    if (kNumbers.contains(field)) {
        const QString text = value.toVariant().toString();
        return text.isEmpty() ? QJsonValue() : QJsonValue(text.toInt());
    }
    return kCapitals.contains(field) ? QJsonValue(value.toString().trimmed().toUpper()) : value;
}

void setMode(QJsonObject& contact, const QString& mode)
{
    const QString main = kSubmodes.value(mode);
    contact["mode"] = main.isEmpty() ? mode : main;
    contact["submode"] = main.isEmpty() ? QJsonValue() : QJsonValue(mode);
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
    contact["id"] = ++m_last;
    contact["station_id"] = station;
    contacts.insert(m_last, contact);
    return m_last;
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
    if (token.isEmpty()) { return error(401, "unauthorized", "Missing API key"); }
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
    QList<QJsonObject> found;
    for (const QJsonObject& one : std::as_const(contacts)) {
        const QString day = one["qso_date"].toString().left(10);
        if (stations.value(one["station_id"].toInt()) != key.user || one["id"].toInt() <= value("since_id").toInt()
            || (!value("station_id").isEmpty() && one["station_id"].toInt() != value("station_id").toInt())
            || (!value("callsign").isEmpty() && one["call"].toString() != value("callsign"))
            || (!value("qso_since").isEmpty() && day < value("qso_since"))
            || (!value("qso_until").isEmpty() && day > value("qso_until"))) { continue; }
        found.append(one);
    }
    std::sort(found.begin(), found.end(), [](const QJsonObject& a, const QJsonObject& b) {
        return timeOf(a) != timeOf(b) ? timeOf(a) > timeOf(b) : a["id"].toInt() > b["id"].toInt();
    });
    QJsonArray rows;
    for (const QJsonObject& one : found.mid((page - 1) * per, per)) { rows.append(one); }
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
    QJsonObject made{{"station_id", station}, {"operator", body["operator"]}, {"contest_id", body["contest_id"]},
                     {"tx_pwr", body.contains("tx_pwr") ? body["tx_pwr"].toVariant().toDouble() : 100.0},
                     {"freq", QString::number(body["freq"].toInteger())}, {"freq_rx", QString::number(body["freq_rx"].toInteger())}};
    for (const QString& field : kEditable) { made[field] = stored(field, body[field]); }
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
    if (made["cqz"].isNull()) { made["cqz"] = 5; }
    if (made["sig"].toString().isEmpty()) { made["sig_info"] = QJsonValue(); }
    const QString off = body["time_off"].toString();
    const QString date = body["qso_date"].toString();
    if (!QDate::fromString(date, Qt::ISODate).isValid()) { return error(400, "validation_error", "Invalid date"); }
    made["qso_date"] = date + ' ' + colons(body["time_on"].toString());
    made["qso_date_off"] = date + ' ' + colons(off.isEmpty() ? body["time_on"].toString() : off);
    if (made["call"].toString().size() < 3) {
        return error(400, "validation_error", "The call is <b>wrong</b>",
                     {{"critical", QJsonArray{"The call is wrong"}}, {"validation", QJsonArray()}, {"duplicate", QJsonArray()}});
    }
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
    return data(contacts.value(put(made, station)), 201);
}

QByteArray FakeWavelogServer::change(int id, const QJsonObject& body)
{
    QJsonObject next = contacts.value(id);
    bool any = false;
    if (body.contains("qso_date") != body.contains("time_on")) {
        return error(400, "validation_error", "qso_date and time_on must be supplied together");
    }
    if (body.contains("qso_date")) {
        const QString off = body["time_off"].toString();
        next["qso_date"] = body["qso_date"].toString() + ' ' + colons(body["time_on"].toString());
        next["qso_date_off"] = body["qso_date"].toString() + ' ' + colons(off.isEmpty() ? body["time_on"].toString() : off);
        any = true;
    }
    for (auto it = body.begin(); it != body.end(); ++it) {
        if (it.value().isArray() || it.value().isObject()) { return error(400, "validation_error", "Not a scalar"); }
        if (kEditable.contains(it.key())) {
            next[it.key()] = stored(it.key(), it.value());
        } else if (it.key() == "mode") {
            setMode(next, it.value().toString());
        } else if (it.key() == "freq" || it.key() == "freq_rx") {
            if (it.value().isDouble() && it.value().toDouble() != double(it.value().toInteger())) { wrongs << "a frequency that is not whole"; }
            next[it.key()] = it.value().toVariant().toString();
        } else if (it.key() == "tx_pwr") {
            next["tx_pwr"] = it.value();
        } else if (it.key() == "qslsdate" || it.key() == "qslrdate") {
            next[it.key()] = it.value().toString().isEmpty() ? QJsonValue() : QJsonValue(it.value().toString() + " 00:00:00");
        } else if (it.key() != "qso_date" && it.key() != "time_on" && it.key() != "time_off") {
            wrongs << "a change to " + it.key();
            continue;
        }
        any = true;
    }
    if (!any) { return error(400, "validation_error", "No editable fields in request body"); }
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
