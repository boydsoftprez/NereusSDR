// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original lists of parks and summits.
#include "PlaceList.h"

#include "LogbookService.h"
#include "core/LogCategories.h"
#include "core/logbook/ContactFields.h"

#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSaveFile>

#include <algorithm>
#include <cmath>
#include <utility>

namespace NereusSDR {
namespace {

// ADIF's number for each DXCC entity, by its main prefix in cty.dat.
constexpr char kEntities[] =
    "1A=246 1S=247 3A=260 3B6=4 3B8=165 3B9=207 3C=49 3C0=195 3D2=176 3D2/c=489 3D2/r=460 3DA=468 3V=474 "
    "3W=293 3X=107 3Y/b=24 3Y/p=199 4J=18 4L=75 4O=514 4S=315 4U1I=117 4U1U=289 4W=511 4X=336 5A=436 "
    "5B=215 5H=470 5N=450 5R=438 5T=444 5U=187 5V=483 5W=190 5X=286 5Z=430 6W=456 6Y=82 7O=492 7P=432 "
    "7Q=440 7X=400 8P=62 8Q=159 8R=129 9A=497 9G=424 9H=257 9J=482 9K=348 9L=458 9M2=299 9M6=46 9N=369 "
    "9Q=414 9U=404 9V=381 9X=454 9Y=90 A2=402 A3=160 A4=370 A5=306 A6=391 A7=376 A9=304 AP=372 BS7=506 "
    "BV=386 BV9P=505 BY=318 C2=157 C3=203 C5=422 C6=60 C9=181 CE=112 CE0X=217 CE0Y=47 CE0Z=125 CE9=13 "
    "CM=70 CN=446 CP=104 CT=272 CT3=256 CU=149 CX=144 CY0=211 CY9=252 D2=401 D4=409 D6=411 DL=230 DU=375 "
    "E3=51 E4=510 E5/n=191 E5/s=234 E6=188 E7=501 EA=281 EA6=21 EA8=29 EA9=32 EI=245 EK=14 EL=434 EP=330 "
    "ER=179 ES=52 ET=53 EU=27 EX=135 EY=262 EZ=280 F=227 FG=79 FH=169 FJ=516 FK=162 FK/c=512 FM=84 FO=175 "
    "FO/a=508 FO/c=36 FO/m=509 FP=277 FR=453 FS=213 FT/g=99 FT/j=124 FT/t=276 FT/w=41 FT/x=131 FT/z=10 "
    "FW=298 FY=63 G=223 GD=114 GI=265 GJ=122 GM=279 GU=106 GW=294 H4=185 H40=507 HA=239 HB=287 HB0=251 "
    "HC=120 HC8=71 HH=78 HI=72 HK=116 HK0/a=216 HK0/m=161 HL=137 HP=88 HR=80 HS=387 HV=295 HZ=378 I=248 "
    "IS=225 J2=382 J3=77 J5=109 J6=97 J7=95 J8=98 JA=339 JD/m=177 JD/o=192 JT=363 JW=259 JX=118 JY=342 "
    "K=291 KG4=105 KH0=166 KH1=20 KH2=103 KH3=123 KH4=174 KH5=197 KH6=110 KH7K=138 KH8=9 KH8/s=515 "
    "KH9=297 KL=6 KP1=182 KP2=285 KP4=202 KP5=43 LA=266 LU=100 LX=254 LY=146 LZ=212 OA=136 OD=354 OE=206 "
    "OH=224 OH0=5 OJ0=167 OK=503 OM=504 ON=209 OX=237 OY=222 OZ=221 P2=163 P4=91 P5=344 PA=263 PJ2=517 "
    "PJ4=520 PJ5=519 PJ7=518 PY=108 PY0F=56 PY0S=253 PY0T=273 PZ=140 R1FJ=61 S0=302 S2=305 S5=499 S7=379 "
    "S9=219 SM=284 SP=269 ST=466 SU=478 SV=236 SV/a=180 SV5=45 SV9=40 T2=282 T30=301 T31=31 T32=48 "
    "T33=490 T5=232 T7=278 T8=22 TA=390 TF=242 TG=76 TI=308 TI9=37 TJ=406 TK=214 TL=408 TN=412 TR=420 "
    "TT=410 TU=428 TY=416 TZ=442 UA=54 UA2=126 UA9=15 UK=292 UN=130 UR=288 V2=94 V3=66 V4=249 V5=464 "
    "V6=173 V7=168 V8=345 VE=1 VK=150 VK0H=111 VK0M=153 VK9C=38 VK9L=147 VK9M=171 VK9N=189 VK9W=303 "
    "VK9X=35 VP2E=12 VP2M=96 VP2V=65 VP5=89 VP6=172 VP6/d=513 VP8=141 VP8/g=235 VP8/h=241 VP8/o=238 "
    "VP8/s=240 VP9=64 VQ9=33 VR=321 VU=324 VU4=11 VU7=142 XE=50 XF4=204 XT=480 XU=312 XW=143 XX9=152 "
    "XZ=309 YA=3 YB=327 YI=333 YJ=158 YK=384 YL=145 YN=86 YO=275 YS=74 YU=296 YV=148 YV0=17 Z2=452 Z3=502 "
    "Z6=522 Z8=521 ZA=7 ZB=233 ZC4=283 ZD7=250 ZD8=205 ZD9=274 ZF=69 ZK3=270 ZL=170 ZL7=34 ZL8=133 ZL9=16 "
    "ZP=132 ZS=462 ZS8=201 ";

// One record of a CSV file. False at the end, and with `broken` set where the
// file stops inside a quoted field or has something behind one.
bool nextRecord(const QByteArray& csv, qsizetype& at, QList<QByteArray>& fields, bool& broken)
{
    fields.clear();
    const qsizetype size = csv.size();
    if (at >= size) { return false; }
    while (true) {
        QByteArray field;
        if (at < size && csv[at] == '"') {
            ++at;
            while (true) {
                const qsizetype quote = csv.indexOf('"', at);
                if (quote < 0) {
                    broken = true;
                    return false;
                }
                field += QByteArrayView(csv).sliced(at, quote - at);
                at = quote + 1;
                if (at < size && csv[at] == '"') {
                    field += '"';
                    ++at;
                    continue;
                }
                break;
            }
            if (at < size && csv[at] != ',' && csv[at] != '\r' && csv[at] != '\n') {
                broken = true;
                return false;
            }
        } else {
            const qsizetype from = at;
            while (at < size && csv[at] != ',' && csv[at] != '\r' && csv[at] != '\n') { ++at; }
            field = csv.sliced(from, at - from);
        }
        fields.append(field);
        if (at < size && csv[at] == ',') {
            ++at;
            continue;
        }
        while (at < size && (csv[at] == '\r' || csv[at] == '\n')) { ++at; }
        return true;
    }
}

QByteArray clean(const QByteArray& field)
{
    QByteArray out = field.trimmed();
    std::replace_if(out.begin(), out.end(), [](char c) { return static_cast<uchar>(c) < 0x20; }, ' ');
    return out;
}

// Files with a few odd rows are used without those. One with more is damaged.
constexpr int kOneOddIn = 20;
// A list may lose this many of the one before it.
constexpr int kOneGoneIn = 10;

QString damagedFile() { return QStringLiteral("The file is damaged or not complete."); }
QString notRead() { return QStringLiteral("The list on this Core could not be read. It is damaged."); }

} // namespace

std::shared_ptr<const PlaceTable> PlaceTable::read(const QByteArray& csv, const Format& format, QString* problem)
{
    const auto fail = [problem](const QString& why) {
        if (problem) { *problem = why; }
        return std::shared_ptr<const PlaceTable>();
    };
    const QString damaged = damagedFile();
    qsizetype at = csv.startsWith("\xEF\xBB\xBF") ? 3 : 0;
    QList<QByteArray> fields;
    bool broken = false;
    // Where each column is, in the order of the names below.
    const char* const names[] = {format.reference, format.name, format.latitude, format.longitude,
                                 format.grid, format.active, format.entity};
    enum { Reference, Name, Latitude, Longitude, Grid, Active, Entity, Columns };
    qsizetype column[Columns];
    qsizetype width = 0;
    for (int line = 0; line < 2 && !width && nextRecord(csv, at, fields, broken); ++line) {
        for (int i = 0; i < Columns; ++i) {
            column[i] = names[i] ? fields.indexOf(QByteArray(names[i])) : -1;
        }
        if (column[Reference] >= 0 && column[Name] >= 0 && column[Latitude] >= 0 && column[Longitude] >= 0) {
            width = fields.size();
        }
    }
    if (!width) { return fail(QStringLiteral("This is not the list that NereusSDR reads.")); }

    const QRegularExpression whole(QStringLiteral("\\A(?:%1)\\z").arg(QLatin1StringView(format.pattern)));
    const auto out = std::make_shared<PlaceTable>();
    QHash<QByteArray, quint16> entities; // By what is before the slash of a summit.
    qsizetype odd = 0;
    while (nextRecord(csv, at, fields, broken)) {
        if (fields.size() == 1 && fields.first().trimmed().isEmpty()) { continue; }
        if (fields.size() != width) { return fail(damaged); }
        const auto get = [&](int i) { return column[i] < 0 ? QByteArray() : clean(fields.at(column[i])); };
        const QByteArray reference = get(Reference).toUpper();
        if (!whole.match(QString::fromUtf8(reference)).hasMatch()) {
            ++odd;
            continue;
        }
        Row row;
        row.at = static_cast<quint32>(out->m_text.size());
        row.active = get(Active) != "0";
        if (column[Entity] >= 0) {
            row.entity = static_cast<quint16>(get(Entity).toUInt());
        } else {
            const QByteArray start = reference.left(std::max<qsizetype>(0, reference.indexOf('/')));
            auto known = entities.constFind(start);
            if (known == entities.cend()) {
                known = entities.insert(start, static_cast<quint16>(entityOf(QString::fromLatin1(start))));
            }
            row.entity = *known;
        }
        bool north = false, east = false;
        const double latitude = get(Latitude).toDouble(&north);
        const double longitude = get(Longitude).toDouble(&east);
        const bool placed = north && east && std::abs(latitude) <= 90.0 && std::abs(longitude) <= 180.0
            && (latitude != 0.0 || longitude != 0.0);
        out->m_text += reference + '\t' + get(Name) + '\t' + (placed ? get(Latitude) : QByteArray()) + '\t'
            + (placed ? get(Longitude) : QByteArray()) + '\t' + get(Grid) + '\n';
        out->m_rows.append(row);
    }
    if (broken || csv.endsWith(',')) { return fail(damaged); }
    if (out->m_rows.isEmpty() || odd * kOneOddIn > out->m_rows.size()) { return fail(damaged); }
    std::sort(out->m_rows.begin(), out->m_rows.end(), [&out](const Row& a, const Row& b) {
        return out->field(a, 0) < out->field(b, 0);
    });
    out->m_text.squeeze();
    out->m_rows.squeeze();
    return out;
}

QByteArray PlaceTable::reduced(const QByteArray& csv, const Format& format, QString* problem)
{
    const auto table = read(csv, format, problem);
    if (!table) { return {}; }
    const auto text = [&table](const Row& row, int index) {
        QByteArray field = table->field(row, index).toByteArray();
        return '"' + field.replace("\"", "\"\"") + '"';
    };
    QByteArray out = QByteArray(format.reference) + ',' + format.name + ',' + format.latitude + ',' + format.longitude + '\n';
    for (const Row& row : table->m_rows) {
        out += text(row, 0) + ',' + text(row, 1) + ',' + text(row, 2) + ',' + text(row, 3) + '\n';
    }
    return out;
}

QByteArrayView PlaceTable::field(const Row& row, int index) const
{
    qsizetype from = row.at;
    for (int i = 0; i < index; ++i) { from = m_text.indexOf('\t', from) + 1; }
    qsizetype to = from;
    while (m_text.at(to) != '\t' && m_text.at(to) != '\n') { ++to; }
    return QByteArrayView(m_text).sliced(from, to - from);
}

PlaceTable::Place PlaceTable::placeAt(const Row& row) const
{
    Place out;
    out.reference = QString::fromUtf8(field(row, 0));
    out.name = QString::fromUtf8(field(row, 1));
    out.latitude = field(row, 2).toDouble(&out.placed);
    out.longitude = field(row, 3).toDouble();
    out.grid = QString::fromUtf8(field(row, 4));
    return out;
}

std::optional<PlaceTable::Place> PlaceTable::find(const QString& reference) const
{
    const QByteArray wanted = reference.trimmed().toUpper().toUtf8();
    const auto at = std::lower_bound(m_rows.cbegin(), m_rows.cend(), wanted, [this](const Row& row, const QByteArray& than) {
        return field(row, 0) < QByteArrayView(than);
    });
    if (at == m_rows.cend() || field(*at, 0) != QByteArrayView(wanted)) { return std::nullopt; }
    return placeAt(*at);
}

QJsonArray PlaceTable::toJson(const Place& place)
{
    return {place.reference, place.name, place.placed ? QJsonValue(place.latitude) : QJsonValue(),
            place.placed ? QJsonValue(place.longitude) : QJsonValue()};
}

PlaceTable::Page PlaceTable::page(int entity, const QString& after, qsizetype mostBytes) const
{
    constexpr qsizetype kAround = 48; // The numbers and the signs around them.
    const QByteArray from = after.trimmed().toUpper().toUtf8();
    auto at = std::upper_bound(m_rows.cbegin(), m_rows.cend(), from, [this](const QByteArray& than, const Row& row) {
        return QByteArrayView(than) < field(row, 0);
    });
    Page out;
    qsizetype bytes = 0;
    QString last;
    for (; at != m_rows.cend(); ++at) {
        if (at->entity != entity || !at->active) { continue; }
        const Place place = placeAt(*at);
        if (!place.placed) { continue; }
        bytes += field(*at, 0).size() + field(*at, 1).size() + kAround;
        if (bytes > mostBytes && !out.places.isEmpty()) {
            out.next = last;
            break;
        }
        out.places.append(toJson(place));
        last = place.reference;
    }
    return out;
}

int PlaceTable::entityNumber(const QString& mainPrefix)
{
    static const QHash<QString, int> numbers = [] {
        QHash<QString, int> all;
        for (const QString& pair : QString::fromLatin1(kEntities).split(u' ', Qt::SkipEmptyParts)) {
            all.insert(pair.section(u'=', 0, 0), pair.section(u'=', 1).toInt());
        }
        return all;
    }();
    return numbers.value(mainPrefix);
}

int PlaceTable::entityOf(const QString& prefix)
{
    const QString start = prefix.trimmed().toUpper();
    if (start.isEmpty()) { return 0; }
    if (const int number = entityNumber(start)) { return number; }
    LogEntry entry;
    entry.call = start + QStringLiteral("1AA"); // cty.dat reads callsigns.
    return entityNumber(ContactFields::derive(entry).entityPrefix);
}

// ---- the list on disk ------------------------------------------------------

PlaceList::PlaceList(LogbookService* logbook, const QString& id, const QString& file,
                     const PlaceTable::Format& format, qint64 mostBytes, QObject* parent)
    : QObject(parent), m_file(file), m_logbook(logbook), m_id(id), m_format(format), m_mostBytes(mostBytes)
{
    m_pool.setMaxThreadCount(1);
    m_pool.setThreadPriority(QThread::LowPriority);
    if (logbook) { logbook->addService(this); }
}

PlaceList::~PlaceList()
{
    m_pool.waitForDone();
    if (m_logbook) { m_logbook->removeService(this); }
}

void PlaceList::whenRead(std::function<void()> then)
{
    if (m_read == Read::Done) {
        then();
        return;
    }
    m_waiting.append(std::move(then));
    if (m_read == Read::Now) { return; }
    m_read = Read::Now;
    m_pool.start([this, path = m_file] {
        std::shared_ptr<const PlaceTable> table;
        QString problem;
        if (QFile file(path); file.exists()) {
            if (file.size() <= m_mostBytes && file.open(QIODevice::ReadOnly)) {
                table = PlaceTable::read(file.readAll(), m_format, &problem);
            }
            if (!table) { problem = notRead(); }
        }
        QMetaObject::invokeMethod(this, [this, table, problem] {
            m_table = table;
            m_problem = problem;
            m_read = Read::Done;
            for (const auto& waiting : std::exchange(m_waiting, {})) { waiting(); }
        }, Qt::QueuedConnection);
    });
}

void PlaceList::take(const QByteArray& csv, std::function<void(QString)> done)
{
    take([csv] { return csv; }, std::move(done));
}

void PlaceList::take(std::function<QByteArray()> unpack, std::function<void(QString)> done)
{
    // Against the list in use, so that one is read first.
    whenRead([this, unpack = std::move(unpack), done = std::move(done)] {
        m_pool.start([this, unpack, done, had = m_table ? m_table->size() : 0] {
            QString problem;
            const QByteArray csv = unpack();
            std::shared_ptr<const PlaceTable> table;
            if (csv.isEmpty()) {
                problem = damagedFile();
            } else {
                table = PlaceTable::read(csv, m_format, &problem);
            }
            // These lists only grow.
            if (table && table->size() < had - had / kOneGoneIn) {
                table.reset();
                problem = QStringLiteral("The file lacks many that the list in use has, so it is not complete.");
            }
            if (table) {
                QSaveFile file(m_file);
                if (!file.open(QIODevice::WriteOnly) || file.write(csv) != csv.size() || !file.commit()) {
                    table.reset();
                    problem = QStringLiteral("The list could not be saved: %1").arg(file.errorString());
                }
            }
            QMetaObject::invokeMethod(this, [this, table, problem, done] {
                if (table) {
                    m_table = table;
                    m_problem.clear();
                } else {
                    qCWarning(lcLogbook) << "The" << m_id << "list was not replaced:" << problem;
                }
                done(problem);
            }, Qt::QueuedConnection);
        });
    });
}

void PlaceList::request(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString what = request.value("do").toString();
    if (what == "places") {
        whenRead([this, request, answer = std::move(answer)] {
            wanted();
            answerPlaces(request, answer);
        });
    } else if (what == "state") {
        whenRead([this, answer = std::move(answer)] {
            answer({{"ok", true}, {"service", m_id}, {"state", m_table ? "on" : "off"}, {"problem", m_problem},
                    {"waiting", 0}, {"count", m_table ? m_table->size() : 0}});
        });
    } else if (!other(request, device, answer)) {
        answer({{"ok", false}, {"reason", QStringLiteral("This Core does not offer that for %1.").arg(serviceName(m_id))}});
    }
}

void PlaceList::answerPlaces(const QJsonObject& request, const std::function<void(QJsonObject)>& answer)
{
    if (!m_table) {
        answer(m_problem.isEmpty() ? noPlaces() : QJsonObject{{"ok", false}, {"reason", m_problem}});
        return;
    }
    if (request.contains("references")) {
        QJsonArray places;
        const QJsonArray wanted = request.value("references").toArray();
        for (qsizetype i = 0; i < std::min<qsizetype>(wanted.size(), kMostReferences); ++i) {
            if (const auto place = m_table->find(wanted.at(i).toString())) { places.append(PlaceTable::toJson(*place)); }
        }
        answer({{"ok", true}, {"places", places}, {"next", ""}});
        return;
    }
    const int entity = PlaceTable::entityOf(request.value("country").toString());
    if (!entity) {
        answer({{"ok", false}, {"reason", QStringLiteral("The Core does not know that country.")}});
        return;
    }
    const PlaceTable::Page page = m_table->page(entity, request.value("after").toString(), kPageBytes);
    answer({{"ok", true}, {"places", page.places}, {"next", page.next}});
}

} // namespace NereusSDR
