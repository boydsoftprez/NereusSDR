// no-port-check: NereusSDR-original.
// =================================================================
// src/models/RoundtableModel.cpp  (NereusSDR)
// =================================================================
//
// See RoundtableModel.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-02: Separate active-frequency and detail ownership for existing reads.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-30: Bound retained-history validation and correlate its one-shot answers.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-30: Shared miles-default and bearing display preferences.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-24: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code (Roundtable plan Task 11).
//   2026-10-24: Roundtable plan Task 12: available(), muteList(), the
//               Core's Roundtable settings and settingChanged. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-10-24: Roundtable plan Task 13: earlier turns of the last 30
//               minutes only, pruned on a timer, and the test clock.
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-24: Roundtable plan Task 13: recentNames(), the names used on
//               a room's frequency in the last 24 hours (design 8.6).
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2027-01-01: The callsign this station's own radio decoded goes on the
//               unknown turn it belongs to, as `decoded`; never a signed-in
//               talker's, an ended turn's next station's, or one whose
//               signal has gone from a live turn. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
// =================================================================

#include "models/RoundtableModel.h"

#include "core/AppSettings.h"
#include "core/LogCategories.h"
#include "core/roundtable/RoundtableState.h"
#include "core/roundtable/RoundtableWire.h"
#include "core/session/IStationLink.h"
#include "core/session/RecordStream.h"
#include "models/roundtable/VoiceSwitch.h"

#include <QDateTime>
#include <QJsonValue>

#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace NereusSDR {

namespace {

// The record's kind travels as `record`: a turn has a `kind` of its own.
const QString kRecordKey = QStringLiteral("record");
const QString kDecodedKey = QStringLiteral("decoded");

QJsonObject without(QJsonObject object, const QString& key)
{
    object.remove(key);
    return object;
}

qint64 idOf(const QJsonObject& object)
{
    return object.value(QStringLiteral("id")).toInteger();
}

// A turn's names by count, highest first, then by name.
QJsonObject withSortedNames(QJsonObject turn)
{
    QList<QJsonObject> names;
    for (const QJsonValue& value : turn.value(QStringLiteral("names")).toArray()) {
        names.append(value.toObject());
    }
    std::sort(names.begin(), names.end(), [](const QJsonObject& a, const QJsonObject& b) {
        const qint64 ca = a.value(QStringLiteral("count")).toInteger();
        const qint64 cb = b.value(QStringLiteral("count")).toInteger();
        if (ca != cb) {
            return ca > cb;
        }
        return a.value(QStringLiteral("name")).toString() < b.value(QStringLiteral("name")).toString();
    });
    QJsonArray sorted;
    for (const QJsonObject& name : names) {
        sorted.append(name);
    }
    turn.insert(QStringLiteral("names"), sorted);
    return turn;
}

std::function<qint64()>& testClock()
{
    static std::function<qint64()> clock;
    return clock;
}

std::function<qint64()>& steadyTestClock()
{
    static std::function<qint64()> clock;
    return clock;
}

bool isKnownTalk(const QString& kind)
{
    return kind == QLatin1String("talking") || kind == QLatin1String("doubled");
}

bool isOpen(const QJsonObject& turn)
{
    // An open turn's end is null (or left out on the way).
    const QJsonValue end = turn.value(QStringLiteral("end"));
    return end.isNull() || end.isUndefined();
}

bool endedBefore(const QJsonObject& turn, qint64 cutoffMs)
{
    return !isOpen(turn) && turn.value(QStringLiteral("end")).toInteger() < cutoffMs;
}

} // namespace

qint64 RoundtableModel::nowMs()
{
    const std::function<qint64()>& clock = testClock();
    return clock ? clock() : QDateTime::currentMSecsSinceEpoch();
}

void RoundtableModel::setClockForTest(std::function<qint64()> clock)
{
    testClock() = std::move(clock);
}

qint64 RoundtableModel::steadyMs()
{
    if (const std::function<qint64()>& steady = steadyTestClock()) {
        return steady();
    }
    if (const std::function<qint64()>& clock = testClock()) {
        return clock();
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch()).count();
}

void RoundtableModel::setSteadyClockForTest(std::function<qint64()> clock)
{
    steadyTestClock() = std::move(clock);
}

QString RoundtableModel::frequencyContextId(qint64 hz, const QString& family)
{
    return QStringLiteral("frequency:") + family + QLatin1Char('-') + QString::number(hz);
}

bool RoundtableModel::isFrequencyContext(const QString& id)
{
    return id.startsWith(QLatin1String("frequency:"));
}

QString RoundtableModel::roomStreamName(const QString& roomId)
{
    return isFrequencyContext(roomId)
        ? QLatin1String(kFrequencyStreamPrefix) + roomId.mid(10)
        : QLatin1String(kRoomStreamPrefix) + roomId;
}

QString RoundtableModel::roomIdOfStream(const QString& stream)
{
    if (stream.startsWith(QLatin1String(kFrequencyStreamPrefix))) {
        return QStringLiteral("frequency:") + stream.mid(qstrlen(kFrequencyStreamPrefix));
    }
    if (!stream.startsWith(QLatin1String(kRoomStreamPrefix))) {
        return {};
    }
    return stream.mid(static_cast<qsizetype>(qstrlen(kRoomStreamPrefix)));
}

QHash<QString, QJsonObject> RoundtableModel::roomsRecords(const QJsonArray& rooms, int frequencyVersion)
{
    QHash<QString, QJsonObject> records;
    if (frequencyVersion >= 1) {
        records.insert(QStringLiteral("frequency-capability"), {
            {kRecordKey, QStringLiteral("frequency")}, {QStringLiteral("version"), 1}});
    }
    for (const QJsonValue& value : rooms) {
        QJsonObject fields = value.toObject();
        const QString id = fields.value(QStringLiteral("id")).toString();
        if (id.isEmpty()) {
            continue;
        }
        fields.insert(kRecordKey, QStringLiteral("room"));
        records.insert(id, fields);
    }
    return records;
}

QHash<QString, QJsonObject> RoundtableModel::roomRecords(const QJsonObject& room)
{
    QHash<QString, QJsonObject> records;
    const QJsonArray members = room.value(QStringLiteral("members")).toArray();
    for (qsizetype i = 0; i < members.size(); ++i) {
        const QJsonObject member = members.at(i).toObject();
        const QString wireRef = member.value(QStringLiteral("ref")).toString();
        const QString ref = room.value(QStringLiteral("view")).toString() == QLatin1String("frequency")
            ? member.value(QStringLiteral("sourceRoom")).toString() + QLatin1Char('/') + wireRef
            : wireRef;
        if (ref.isEmpty()) {
            continue;
        }
        QJsonObject fields = without(member, QStringLiteral("reading"));
        fields.insert(kRecordKey, QStringLiteral("member"));
        fields.insert(QStringLiteral("seq"), static_cast<qint64>(i));
        records.insert(QStringLiteral("member:") + ref, fields);
        const QJsonValue reading = member.value(QStringLiteral("reading"));
        if (reading.isObject()) {
            QJsonObject readingFields = reading.toObject();
            readingFields.insert(kRecordKey, QStringLiteral("reading"));
            readingFields.insert(QStringLiteral("ref"), wireRef);
            if (room.value(QStringLiteral("view")).toString() == QLatin1String("frequency")) {
                readingFields.insert(QStringLiteral("sourceRoom"), member.value(QStringLiteral("sourceRoom")));
            }
            records.insert(QStringLiteral("reading:") + ref, readingFields);
        }
    }
    const auto addTurn = [&records](const QJsonObject& turn) {
        const qint64 id = idOf(turn);
        if (id <= 0) {
            return;
        }
        QJsonObject fields = without(turn, QStringLiteral("names"));
        fields.insert(kRecordKey, QStringLiteral("turn"));
        records.insert(QStringLiteral("turn:") + QString::number(id), fields);
        for (const QJsonValue& value : turn.value(QStringLiteral("names")).toArray()) {
            const QJsonObject name = value.toObject();
            const QString callsign = name.value(QStringLiteral("name")).toString();
            if (callsign.isEmpty()) {
                continue;
            }
            records.insert(QStringLiteral("name:%1:%2").arg(id).arg(callsign),
                           QJsonObject{{kRecordKey, QStringLiteral("name")},
                                       {QStringLiteral("turn"), id},
                                       {QStringLiteral("name"), callsign},
                                       {QStringLiteral("count"), name.value(QStringLiteral("count"))}});
        }
    };
    for (const QJsonValue& value : room.value(QStringLiteral("now")).toArray()) {
        addTurn(value.toObject());
    }
    for (const QJsonValue& value : room.value(QStringLiteral("earlier")).toArray()) {
        addTurn(value.toObject());
    }
    for (const QJsonValue& value : room.value(QStringLiteral("messages")).toArray()) {
        QJsonObject fields = value.toObject();
        const qint64 id = idOf(fields);
        if (id <= 0) {
            continue;
        }
        fields.insert(kRecordKey, QStringLiteral("message"));
        records.insert(QStringLiteral("message:") + QString::number(id), fields);
    }
    return records;
}

QStringList RoundtableModel::stationSettingNames()
{
    return {QStringLiteral("AutoStart"), QStringLiteral("AwayChoice"),
            QStringLiteral("HighlightMentions"), QStringLiteral("Callsign"),
            QStringLiteral("GridSquare"), QStringLiteral("DistanceUnits"),
            QStringLiteral("ShowBearing")};
}

QString RoundtableModel::stationSettingDefault(const QString& name)
{
    // The defaults SpotSourceHost and RoundtableClient read (design C15).
    if (name == QLatin1String("AutoStart") || name == QLatin1String("HighlightMentions")
        || name == QLatin1String("ShowBearing")) {
        return QStringLiteral("True");
    }
    if (name == QLatin1String("DistanceUnits")) {
        return QStringLiteral("mi");
    }
    if (name == QLatin1String("AwayChoice")) {
        return QStringLiteral("Report");
    }
    return {};
}

RoundtableModel::RoundtableModel(QObject* parent)
    : QObject(parent)
{
    // Every placement's own writes, and on a Core a device's write applied
    // through the settings proxy, land here.
    m_settingsObserver = AppSettings::instance().addWriteObserver([this](const QString& key) {
        noteSettingChanged(key);
    });
    m_pruneTimer.setSingleShot(true);
    connect(&m_pruneTimer, &QTimer::timeout, this, &RoundtableModel::pruneEarlierTurns);
}

RoundtableModel::~RoundtableModel()
{
    if (m_settingsObserver >= 0) {
        AppSettings::instance().removeWriteObserver(m_settingsObserver);
    }
}

void RoundtableModel::detach()
{
    for (const QMetaObject::Connection& connection : std::as_const(m_connections)) {
        disconnect(connection);
    }
    m_connections.clear();
    m_client = nullptr;
    m_state = nullptr;
    m_link = nullptr;
    const bool hadRooms = !m_summaries.isEmpty();
    const QStringList viewed = viewedRoomIds();
    m_summaries.clear();
    m_serverFrequencyVersion = 0;
    m_views.clear();
    m_records.clear();
    m_overs.clear();
    m_decoderSignals.clear();
    m_unknownTurns.clear();
    m_knownTurns.clear();
    m_decodedNames.clear();
    m_readingRoomId.clear();
    m_activeFrequencyContext.clear();
    if (hadRooms) {
        emit roomsChanged();
    }
    for (const QString& id : viewed) {
        emit roomChanged(id);
    }
}

void RoundtableModel::attachLocal(RoundtableClient* client, RoundtableState* state)
{
    detach();
    m_client = client;
    if (client != nullptr) {
        m_connections.append(connect(client, &RoundtableClient::roomsReceived, this,
                                     &RoundtableModel::applyRooms));
        m_connections.append(connect(client, &RoundtableClient::roomsDeltaReceived, this,
                                     &RoundtableModel::applyRoomsDelta));
        m_connections.append(connect(client, &RoundtableClient::roomReceived, this,
                                     &RoundtableModel::applyRoom));
        m_connections.append(connect(client, &RoundtableClient::roomDeltaReceived, this,
                                     &RoundtableModel::applyRoomDelta));
        m_connections.append(connect(client, &RoundtableClient::historyResult, this,
                                     &RoundtableModel::applyHistoryResult));
        m_connections.append(connect(client, &RoundtableClient::postResult, this,
                                     &RoundtableModel::postResult));
        m_connections.append(connect(client, &RoundtableClient::webLinkReady, this,
                                     &RoundtableModel::webLinkReady));
        m_connections.append(connect(client, &RoundtableClient::errorReceived, this,
                                     [this](const QString& code, const QString& reason) {
            // The archive's own failures (the key, the server out of
            // reach) answer the web sign-in or archive request.
            if (code == QLatin1String("no-key") || code == QLatin1String("unreachable")) {
                refuse(QStringLiteral("webSignIn"), reason);
            }
        }));
    }
    connectState(state);
}

void RoundtableModel::attachStation(IStationLink* link, RoundtableState* state)
{
    detach();
    m_link = link;
    connectState(state);
}

void RoundtableModel::connectState(RoundtableState* state)
{
    m_state = state;
    if (state != nullptr) {
        m_connections.append(connect(state, &RoundtableState::stateChanged, this,
                                     &RoundtableModel::onStateChanged));
    }
    onStateChanged();
}

void RoundtableModel::onStateChanged()
{
    const LinkState link = linkState();
    const qint64 since = linkSince();
    const bool firstRun = firstRunAnswered();
    const bool isHidden = hidden();
    const QString mentions = m_state ? m_state->mentionCounts() : QString();
    const QString sliceRooms = m_state ? m_state->sliceRooms() : QString();
    if (link != m_seenLinkState || since != m_seenLinkSince || isHidden != m_seenHidden) {
        m_seenLinkState = link;
        m_seenLinkSince = since;
        m_seenHidden = isHidden;
        emit linkChanged();
    }
    if (firstRun != m_seenFirstRun) {
        m_seenFirstRun = firstRun;
        emit firstRunChanged();
    }
    if (mentions != m_seenMentions) {
        m_seenMentions = mentions;
        emit mentionsChanged();
    }
    if (sliceRooms != m_seenSliceRooms) {
        m_seenSliceRooms = sliceRooms;
        emit sliceRoomsChanged();
    }
}

// ---------------------------------------------------------------- views

void RoundtableModel::applyRooms(const QJsonObject& full)
{
    m_serverFrequencyVersion = full.value(QStringLiteral("frequencyVersion")).toInt();
    m_summaries.clear();
    for (const QJsonValue& value : full.value(QStringLiteral("rooms")).toArray()) {
        const QJsonObject summary = value.toObject();
        const QString id = summary.value(QStringLiteral("id")).toString();
        if (!id.isEmpty()) {
            m_summaries.insert(id, summary);
        }
    }
    pushRoomsToState();
    const QHash<QString, DecodedName> names = m_decodedNames;
    followUnknownTurns();
    emit roomsChanged();
    announceNames(names, true, {});
}

void RoundtableModel::applyRoomsDelta(const QJsonObject& delta)
{
    for (const QString& key : {QStringLiteral("add"), QStringLiteral("change")}) {
        for (const QJsonValue& value : delta.value(key).toArray()) {
            const QJsonObject summary = value.toObject();
            const QString id = summary.value(QStringLiteral("id")).toString();
            if (!id.isEmpty()) {
                m_summaries.insert(id, summary);
            }
        }
    }
    for (const QJsonValue& value : delta.value(QStringLiteral("remove")).toArray()) {
        m_summaries.remove(value.toString());
    }
    pushRoomsToState();
    const QHash<QString, DecodedName> names = m_decodedNames;
    followUnknownTurns();
    emit roomsChanged();
    announceNames(names, true, {});
}

void RoundtableModel::upsertMember(RoomView& view, const QJsonObject& member, bool scoped)
{
    const QString wireRef = member.value(QStringLiteral("ref")).toString();
    const QString source = scoped ? member.value(QStringLiteral("sourceRoom")).toString() : QString();
    const QString ref = source.isEmpty() ? wireRef : source + QLatin1Char('/') + wireRef;
    if (wireRef.isEmpty()) {
        return;
    }
    QJsonObject stored = member;
    const auto held = view.members.constFind(ref);
    // A row keeps its place in joining order while it stays (6.8).
    stored.insert(QStringLiteral("seq"), held != view.members.cend()
                                             ? held->value(QStringLiteral("seq")).toInteger()
                                             : view.nextSeq++);
    view.members.insert(ref, stored);
}

void RoundtableModel::trimMessages(RoomView& view)
{
    if (view.messages.size() <= kRoomMessages) {
        return;
    }
    QList<qint64> ids = view.messages.keys();
    std::sort(ids.begin(), ids.end());
    for (qsizetype i = 0; i < ids.size() - kRoomMessages; ++i) {
        view.messages.remove(ids.at(i));
    }
}

void RoundtableModel::applyRoom(const QJsonObject& full)
{
    const QString id = (full.value(QStringLiteral("view")).toString() == QLatin1String("frequency")
                        ? QStringLiteral("frequency:") : QString())
                       + full.value(QStringLiteral("id")).toString();
    if (id.isEmpty()) {
        return;
    }
    RoomView view;
    for (const QJsonValue& value : full.value(QStringLiteral("members")).toArray()) {
        upsertMember(view, value.toObject(), full.value(QStringLiteral("view")).toString() == QLatin1String("frequency"));
    }
    for (const QString& key : {QStringLiteral("now"), QStringLiteral("earlier")}) {
        for (const QJsonValue& value : full.value(key).toArray()) {
            const QJsonObject turn = value.toObject();
            if (idOf(turn) > 0) {
                view.turns.insert(idOf(turn), turn);
            }
        }
    }
    for (const QJsonValue& value : full.value(QStringLiteral("messages")).toArray()) {
        const QJsonObject message = value.toObject();
        if (idOf(message) > 0) {
            view.messages.insert(idOf(message), message);
        }
    }
    trimMessages(view);
    noteRecentNames(id, view);
    pruneView(view, nowMs() - kEarlierWindowMs);
    m_views.insert(id, view);
    schedulePrune();
    const QHash<QString, DecodedName> names = m_decodedNames;
    followUnknownTurns();
    emit roomChanged(id);
    announceNames(names, false, id);
}

void RoundtableModel::applyRoomDelta(const QJsonObject& delta)
{
    const QString id = (delta.value(QStringLiteral("view")).toString() == QLatin1String("frequency")
                        ? QStringLiteral("frequency:") : QString())
                       + delta.value(QStringLiteral("room")).toString();
    const auto it = m_views.find(id);
    if (it == m_views.end()) {
        return; // the client asks again for a view it lost
    }
    if (delta.value(QStringLiteral("closed")).toBool()) {
        m_views.erase(it);
        const QHash<QString, DecodedName> names = m_decodedNames;
        followUnknownTurns();
        if (m_readingRoomId == id) {
            m_readingRoomId.clear();
            emit readingRoomChanged();
        }
        emit roomChanged(id);
        announceNames(names, false, id);
        return;
    }
    RoomView& view = it.value();
    for (const QJsonValue& value : delta.value(QStringLiteral("members")).toArray()) {
        upsertMember(view, value.toObject(), delta.value(QStringLiteral("view")).toString() == QLatin1String("frequency"));
    }
    for (const QJsonValue& value : delta.value(QStringLiteral("left")).toArray()) {
        view.members.remove(value.toString());
    }
    for (const QJsonValue& value : delta.value(QStringLiteral("turns")).toArray()) {
        const QJsonObject turn = value.toObject();
        if (idOf(turn) > 0) {
            view.turns.insert(idOf(turn), turn);
        }
    }
    for (const QJsonValue& value : delta.value(QStringLiteral("messages")).toArray()) {
        const QJsonObject message = value.toObject();
        if (idOf(message) > 0) {
            view.messages.insert(idOf(message), message);
        }
    }
    trimMessages(view);
    noteRecentNames(id, view);
    pruneView(view, nowMs() - kEarlierWindowMs);
    schedulePrune();
    const QHash<QString, DecodedName> names = m_decodedNames;
    followUnknownTurns();
    emit roomChanged(id);
    announceNames(names, false, id);
}

void RoundtableModel::pushRoomsToState()
{
    // Only the Core's own state places its slices in rooms.
    if (m_client && m_state && m_state->isBound()) {
        m_state->setRooms(rooms());
    }
}

// ---------------------------------------------------------------- streams

bool RoundtableModel::applyRecordBatch(const RecordBatch& batch)
{
    const bool roomsStream = batch.stream == QLatin1String(kRoomsStream);
    const QString roomId = roomIdOfStream(batch.stream);
    if (!roomsStream && roomId.isEmpty()) {
        return false;
    }
    QHash<QString, QJsonObject>& records = m_records[batch.stream];
    if (batch.reset) {
        records.clear();
    }
    for (const RecordUpsert& upsert : batch.upserts) {
        records.insert(upsert.id, upsert.fields);
    }
    for (const QString& id : batch.removes) {
        records.remove(id);
    }
    if (roomsStream) {
        rebuildRoomsFromRecords();
    } else {
        rebuildRoomFromRecords(roomId);
    }
    return true;
}

void RoundtableModel::rebuildRoomsFromRecords()
{
    m_summaries.clear();
    m_serverFrequencyVersion = 0;
    const QHash<QString, QJsonObject> records = m_records.value(QLatin1String(kRoomsStream));
    for (auto it = records.cbegin(); it != records.cend(); ++it) {
        if (it.value().value(kRecordKey).toString() == QLatin1String("frequency")) {
            m_serverFrequencyVersion = it.value().value(QStringLiteral("version")).toInt();
        } else {
            m_summaries.insert(it.key(), without(it.value(), kRecordKey));
        }
    }
    emit roomsChanged();
}

void RoundtableModel::rebuildRoomFromRecords(const QString& roomId)
{
    const QHash<QString, QJsonObject> records = m_records.value(roomStreamName(roomId));
    if (records.isEmpty()) {
        if (m_views.remove(roomId) > 0) {
            emit roomChanged(roomId);
        }
        return;
    }
    RoomView view;
    QHash<QString, QJsonObject> readings;
    QHash<qint64, QJsonArray> names;
    for (auto it = records.cbegin(); it != records.cend(); ++it) {
        const QJsonObject& fields = it.value();
        const QString kind = fields.value(kRecordKey).toString();
        if (kind == QLatin1String("member")) {
            QJsonObject member = without(fields, kRecordKey);
            const QString source = isFrequencyContext(roomId)
                ? member.value(QStringLiteral("sourceRoom")).toString() : QString();
            const QString ref = member.value(QStringLiteral("ref")).toString();
            view.members.insert(source.isEmpty() ? ref : source + QLatin1Char('/') + ref, member);
        } else if (kind == QLatin1String("reading")) {
            const QString source = isFrequencyContext(roomId)
                ? fields.value(QStringLiteral("sourceRoom")).toString() : QString();
            const QString ref = fields.value(QStringLiteral("ref")).toString();
            readings.insert(source.isEmpty() ? ref : source + QLatin1Char('/') + ref,
                            without(without(without(fields, kRecordKey), QStringLiteral("ref")),
                                    QStringLiteral("sourceRoom")));
        } else if (kind == QLatin1String("turn")) {
            const QJsonObject turn = without(fields, kRecordKey);
            view.turns.insert(idOf(turn), turn);
        } else if (kind == QLatin1String("name")) {
            names[fields.value(QStringLiteral("turn")).toInteger()].append(
                QJsonObject{{QStringLiteral("name"), fields.value(QStringLiteral("name"))},
                            {QStringLiteral("count"), fields.value(QStringLiteral("count"))}});
        } else if (kind == QLatin1String("message")) {
            const QJsonObject message = without(fields, kRecordKey);
            view.messages.insert(idOf(message), message);
        }
    }
    for (auto it = view.members.begin(); it != view.members.end(); ++it) {
        const auto reading = readings.constFind(it.key());
        it->insert(QStringLiteral("reading"), reading != readings.cend()
                                                  ? QJsonValue(reading.value())
                                                  : QJsonValue(QJsonValue::Null));
    }
    for (auto it = view.turns.begin(); it != view.turns.end(); ++it) {
        it->insert(QStringLiteral("names"), names.value(it.key()));
    }
    noteRecentNames(roomId, view);
    pruneView(view, nowMs() - kEarlierWindowMs);
    m_views.insert(roomId, view);
    schedulePrune();
    emit roomChanged(roomId);
}

void RoundtableModel::applyPostResult(const QString& clientId, bool ok,
                                      const QString& messageIdOrReason)
{
    emit postResult(clientId, ok, messageIdOrReason);
}

void RoundtableModel::applyWebLink(const QUrl& url)
{
    emit webLinkReady(url);
}

void RoundtableModel::applyRefusal(const QString& verb, const QString& reason, const QString& context)
{
    if (verb == QLatin1String("readAt") && !context.isEmpty() && context == m_activeFrequencyContext) {
        m_activeFrequencyContext.clear();
    }
    if ((verb == QLatin1String("read") || verb == QLatin1String("readAt"))
        && !m_readingRoomId.isEmpty() && (context.isEmpty() || context == m_readingRoomId)) {
        m_readingRoomId.clear();
        emit readingRoomChanged();
    }
    emit actionRefused(verb, reason);
}

void RoundtableModel::clearStationRooms()
{
    const bool hadRooms = !m_summaries.isEmpty();
    const QStringList viewed = viewedRoomIds();
    m_records.clear();
    m_summaries.clear();
    m_serverFrequencyVersion = 0;
    m_views.clear();
    if (hadRooms) {
        emit roomsChanged();
    }
    for (const QString& id : viewed) {
        emit roomChanged(id);
    }
}

// ---------------------------------------------------------------- readers

QJsonArray RoundtableModel::rooms() const
{
    QList<QJsonObject> list = m_summaries.values();
    std::sort(list.begin(), list.end(), [](const QJsonObject& a, const QJsonObject& b) {
        const qint64 ha = a.value(QStringLiteral("hz")).toInteger();
        const qint64 hb = b.value(QStringLiteral("hz")).toInteger();
        if (ha != hb) {
            return ha < hb;
        }
        return a.value(QStringLiteral("id")).toString() < b.value(QStringLiteral("id")).toString();
    });
    QJsonArray out;
    for (QJsonObject& summary : list) {
        const auto name = m_decodedNames.constFind(unknownSummaryKey(summary));
        if (name != m_decodedNames.cend()) {
            summary.insert(kDecodedKey, name->shown);
        }
        out.append(summary);
    }
    return out;
}

QJsonObject RoundtableModel::room(const QString& roomId) const
{
    const auto it = m_views.constFind(roomId);
    if (it == m_views.cend()) {
        if (roomId == m_readingRoomId && isFrequencyContext(roomId)) {
            const QString context = roomId.mid(10);
            const qsizetype dash = context.indexOf(QLatin1Char('-'));
            const qint64 hz = context.mid(dash + 1).toLongLong();
            return {{QStringLiteral("id"), context}, {QStringLiteral("hz"), hz},
                {QStringLiteral("family"), context.left(dash)},
                {QStringLiteral("band"), RoundtableWire::bandOf(hz)},
                {QStringLiteral("view"), QStringLiteral("frequency")},
                {QStringLiteral("members"), QJsonArray{}}, {QStringLiteral("now"), QJsonArray{}},
                {QStringLiteral("earlier"), QJsonArray{}}, {QStringLiteral("messages"), QJsonArray{}}};
        }
        return {};
    }
    const RoomView& view = it.value();
    // The head comes from the id (6.3), so both placements agree.
    const QString context = isFrequencyContext(roomId) ? roomId.mid(10) : roomId;
    const qsizetype dash = context.indexOf(QLatin1Char('-'));
    const QString family = dash > 0 ? context.left(dash) : QString();
    const qint64 hz = dash > 0 ? context.mid(dash + 1).toLongLong() : 0;

    QList<QJsonObject> members = view.members.values();
    std::sort(members.begin(), members.end(), [](const QJsonObject& a, const QJsonObject& b) {
        return a.value(QStringLiteral("seq")).toInteger() < b.value(QStringLiteral("seq")).toInteger();
    });
    QJsonArray memberArray;
    for (const QJsonObject& member : members) {
        memberArray.append(without(member, QStringLiteral("seq")));
    }

    QList<QJsonObject> open;
    QList<QJsonObject> ended;
    // Wire spec 5.4.6: only the turns that ended in the last 30 minutes,
    // even between the prune timer's runs.
    const qint64 cutoff = nowMs() - kEarlierWindowMs;
    for (QJsonObject turn : view.turns) {
        const auto decoded = m_decodedNames.constFind(unknownTurnKey(roomId, turn));
        if (decoded != m_decodedNames.cend()) {
            turn.insert(kDecodedKey, decoded->shown);
        }
        if (isOpen(turn)) {
            open.append(turn);
        } else if (!endedBefore(turn, cutoff)) {
            ended.append(turn);
        }
    }
    std::sort(open.begin(), open.end(), [](const QJsonObject& a, const QJsonObject& b) {
        const qint64 sa = a.value(QStringLiteral("start")).toInteger();
        const qint64 sb = b.value(QStringLiteral("start")).toInteger();
        return sa != sb ? sa < sb : idOf(a) < idOf(b);
    });
    std::sort(ended.begin(), ended.end(), [](const QJsonObject& a, const QJsonObject& b) {
        const qint64 ea = a.value(QStringLiteral("end")).toInteger();
        const qint64 eb = b.value(QStringLiteral("end")).toInteger();
        return ea != eb ? ea > eb : idOf(a) > idOf(b);
    });
    QJsonArray now;
    for (const QJsonObject& turn : open) {
        now.append(withSortedNames(turn));
    }
    QJsonArray earlier;
    for (const QJsonObject& turn : ended) {
        earlier.append(withSortedNames(turn));
    }

    QList<qint64> messageIds = view.messages.keys();
    std::sort(messageIds.begin(), messageIds.end());
    QJsonArray messages;
    for (const qint64 id : messageIds) {
        messages.append(view.messages.value(id));
    }

    QJsonObject result{{QStringLiteral("id"), context},
                       {QStringLiteral("band"), RoundtableWire::bandOf(hz)},
                       {QStringLiteral("family"), family},
                       {QStringLiteral("hz"), hz},
                       {QStringLiteral("members"), memberArray},
                       {QStringLiteral("now"), now},
                       {QStringLiteral("earlier"), earlier},
                       {QStringLiteral("messages"), messages}};
    if (isFrequencyContext(roomId)) {
        result.insert(QStringLiteral("view"), QStringLiteral("frequency"));
    }
    return result;
}

QStringList RoundtableModel::viewedRoomIds() const
{
    QStringList ids = m_views.keys();
    std::sort(ids.begin(), ids.end());
    return ids;
}

QString RoundtableModel::sliceRoomId(int sliceId) const
{
    return m_state ? m_state->sliceRoomId(sliceId) : QString();
}

RoundtableModel::LinkState RoundtableModel::linkState() const
{
    return m_state ? m_state->linkState() : LinkState::Off;
}

qint64 RoundtableModel::linkSince() const
{
    return m_state ? m_state->linkSince() : 0;
}

bool RoundtableModel::firstRunAnswered() const
{
    return m_state && m_state->firstRunAnswered();
}

bool RoundtableModel::hidden() const
{
    return m_state && m_state->hidden();
}

int RoundtableModel::mentionCount(const QString& roomId) const
{
    return m_state ? m_state->mentionCount(roomId) : 0;
}

bool RoundtableModel::muted(const QString& callsign) const
{
    return m_state && m_state->muted(callsign);
}

QStringList RoundtableModel::muteList() const
{
    return m_state ? m_state->muteList() : QStringList();
}

bool RoundtableModel::available() const
{
    if (m_link != nullptr) {
        return m_link->roundtableAvailable();
    }
    return !m_client.isNull() && !m_state.isNull();
}

QString RoundtableModel::stationSetting(const QString& name) const
{
    return AppSettings::instance()
        .value(QStringLiteral("Roundtable/") + name, stationSettingDefault(name))
        .toString();
}

bool RoundtableModel::setStationSetting(const QString& name, const QString& value)
{
    if (!stationSettingNames().contains(name)) {
        qCWarning(lcDsp) << "Roundtable setting not written:" << name
                         << "changes only through Roundtable";
        return false;
    }
    if ((name == QLatin1String("DistanceUnits") && value != QLatin1String("mi")
         && value != QLatin1String("km"))
        || (name == QLatin1String("ShowBearing") && value != QLatin1String("True")
            && value != QLatin1String("False"))) {
        return false;
    }
    auto& settings = AppSettings::instance();
    settings.setValue(QStringLiteral("Roundtable/") + name, value);
    settings.save();
    return true;
}

void RoundtableModel::noteSettingChanged(const QString& key)
{
    if (key.isEmpty() || key.startsWith(QLatin1String("Roundtable/"), Qt::CaseInsensitive)) {
        emit settingChanged(key);
    }
}

void RoundtableModel::setDraft(const QString& roomId, const QString& text)
{
    if (text.isEmpty()) {
        m_drafts.remove(roomId);
    } else {
        m_drafts.insert(roomId, text);
    }
}

bool RoundtableModel::frequencyAvailable() const
{
    return m_link ? m_link->roundtableFrequencyAvailable() && m_serverFrequencyVersion >= 1
                  : m_client && m_client->frequencyVersion() >= 1;
}

bool RoundtableModel::requestHistory(const QJsonArray& ids, const QString& clientId)
{
    if (m_link) {
        const auto outcome = m_link->requestRoundtableHistory(ids, clientId);
        if (!outcome.sent) { emit historyResult(clientId, false, {}, outcome.reason); }
        return outcome.sent;
    }
    QString reason;
    if (!m_state || !m_state->requestHistory(ids, clientId, &reason)) {
        emit historyResult(clientId, false, {}, reason);
        return false;
    }
    return true;
}

void RoundtableModel::applyHistoryResult(const QString& clientId, bool ok, const QJsonArray& states,
                                        const QString& reason)
{
    emit historyResult(clientId, ok, ok ? states : QJsonArray{}, reason);
}

bool RoundtableModel::postAt(int sliceId, qint64 hz, const QString& family,
                            const QString& text, const QString& clientId)
{
    if (m_link) {
        const auto result = m_link->requestRoundtablePostAt(sliceId, hz, family, text, clientId);
        return stationOutcome(QStringLiteral("postAt"), result.sent, result.reason);
    }
    QString reason;
    if (!m_state || !m_state->postAt(sliceId, hz, family, text, clientId, &reason)) {
        refuse(QStringLiteral("postAt"), reason);
        return false;
    }
    return true;
}

bool RoundtableModel::requestFrequencyRead(qint64 hz, const QString& family)
{
    if (m_link) {
        const auto result = m_link->requestRoundtableReadAt(hz, family);
        return stationOutcome(QStringLiteral("readAt"), result.sent, result.reason);
    }
    QString reason;
    const bool accepted = m_state && m_state->readAt(hz, family, &reason);
    if (!accepted) { refuse(QStringLiteral("readAt"), reason); }
    return accepted;
}

void RoundtableModel::releaseFrequencyRead(const QString& context)
{
    if (!isFrequencyContext(context)) { return; }
    const QString address = context.mid(10);
    const qsizetype dash = address.indexOf(QLatin1Char('-'));
    const qint64 hz = address.mid(dash + 1).toLongLong();
    const QString family = address.left(dash);
    if (m_link) {
        const auto result = m_link->requestRoundtableUnreadAt(hz, family);
        stationOutcome(QStringLiteral("unreadAt"), result.sent, result.reason);
    } else if (m_state) {
        m_state->unreadAt(hz, family);
    }
}

QStringList RoundtableModel::wantedFrequencyContexts() const
{
    QStringList contexts;
    if (isFrequencyContext(m_activeFrequencyContext)) { contexts.append(m_activeFrequencyContext); }
    if (isFrequencyContext(m_readingRoomId) && !contexts.contains(m_readingRoomId)) { contexts.append(m_readingRoomId); }
    return contexts;
}

bool RoundtableModel::setActiveFrequencyContext(qint64 hz, const QString& family)
{
    const QString id = hz > 0 && !family.isEmpty() ? frequencyContextId(hz, family) : QString();
    if (id == m_activeFrequencyContext) { return true; }
    if (!id.isEmpty() && id != m_readingRoomId && !requestFrequencyRead(hz, family)) { return false; }
    const QString previous = m_activeFrequencyContext;
    m_activeFrequencyContext = id;
    if (!previous.isEmpty() && previous != m_readingRoomId) { releaseFrequencyRead(previous); }
    return true;
}

bool RoundtableModel::readAt(qint64 hz, const QString& family)
{
    const QString id = frequencyContextId(hz, family);
    if (m_readingRoomId == id) { return true; }
    if (id != m_activeFrequencyContext && !requestFrequencyRead(hz, family)) { return false; }
    const QString previous = m_readingRoomId;
    m_readingRoomId = id;
    if (isFrequencyContext(previous) && previous != m_activeFrequencyContext) { releaseFrequencyRead(previous); }
    emit readingRoomChanged();
    return true;
}

void RoundtableModel::unreadAt(qint64 hz, const QString& family)
{
    const QString id = frequencyContextId(hz, family);
    if (id != m_activeFrequencyContext) { releaseFrequencyRead(id); }
    if (m_readingRoomId == id) {
        m_readingRoomId.clear();
        emit readingRoomChanged();
    }
}

// ---------------------------------------------------------------- actions

void RoundtableModel::refuse(const QString& verb, const QString& reason)
{
    emit actionRefused(verb, reason);
}

bool RoundtableModel::stationOutcome(const QString& verb, bool sent, const QString& reason)
{
    if (!sent) {
        refuse(verb, reason);
    }
    return sent;
}

namespace {

QString notRunningReason()
{
    return QStringLiteral("Roundtable is not running here.");
}

} // namespace

void RoundtableModel::post(const QString& roomId, const QString& text, const QString& clientId)
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome =
            m_link->requestRoundtablePost(roomId, text, clientId);
        if (!outcome.sent) {
            emit postResult(clientId, false, outcome.reason);
        }
        return;
    }
    if (!m_client || !m_state) {
        emit postResult(clientId, false, notRunningReason());
        return;
    }
    // The client answers through postResult.
    if (!m_state->post(roomId, text, clientId, &reason)) {
        emit postResult(clientId, false, reason);
    }
}

void RoundtableModel::deleteMessage(const QString& messageId)
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome = m_link->requestRoundtableDelete(messageId);
        stationOutcome(QStringLiteral("delete"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->deleteMessage(messageId, &reason)) {
        refuse(QStringLiteral("delete"), m_state ? reason : notRunningReason());
    }
}

void RoundtableModel::nameTurn(const QString& turnId, const QString& name)
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome = m_link->requestRoundtableName(turnId, name);
        stationOutcome(QStringLiteral("name"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->nameTurn(turnId, name, &reason)) {
        refuse(QStringLiteral("name"), m_state ? reason : notRunningReason());
    }
}

void RoundtableModel::report(const QString& kind, const QString& target, const QString& reason)
{
    QString refusal;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome =
            m_link->requestRoundtableReport(kind, target, reason);
        stationOutcome(QStringLiteral("report"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->report(kind, target, reason, &refusal)) {
        refuse(QStringLiteral("report"), m_state ? refusal : notRunningReason());
    }
}

void RoundtableModel::readRoom(const QString& roomId)
{
    if (roomId == m_readingRoomId) {
        return;
    }
    if (!m_readingRoomId.isEmpty()) {
        unreadRoom();
    }
    QString reason;
    bool sent = false;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome = m_link->requestRoundtableRead(roomId);
        sent = stationOutcome(QStringLiteral("read"), outcome.sent, outcome.reason);
    } else if (m_state && m_state->readRoom(roomId, &reason)) {
        sent = true;
    } else {
        refuse(QStringLiteral("read"), m_state ? reason : notRunningReason());
    }
    if (sent) {
        m_readingRoomId = roomId;
        emit readingRoomChanged();
    }
}

void RoundtableModel::unreadRoom()
{
    if (m_readingRoomId.isEmpty()) {
        return;
    }
    if (isFrequencyContext(m_readingRoomId)) {
        const QString previous = m_readingRoomId.mid(10);
        const qsizetype dash = previous.indexOf(QLatin1Char('-'));
        unreadAt(previous.mid(dash + 1).toLongLong(), previous.left(dash));
        return;
    }
    const QString roomId = m_readingRoomId;
    m_readingRoomId.clear();
    if (m_link != nullptr) {
        m_link->requestRoundtableUnread(roomId);
    } else if (m_state) {
        m_state->unreadRoom(roomId);
    }
    emit readingRoomChanged();
}

void RoundtableModel::setHidden(bool isHidden)
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome = m_link->requestRoundtableSetHidden(isHidden);
        stationOutcome(QStringLiteral("setHidden"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->setOperatorHidden(isHidden, &reason)) {
        refuse(QStringLiteral("setHidden"), m_state ? reason : notRunningReason());
    }
}

void RoundtableModel::answerFirstRun(bool live)
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome = m_link->requestRoundtableAnswerFirstRun(live);
        stationOutcome(QStringLiteral("answerFirstRun"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->answerFirstRun(live, &reason)) {
        refuse(QStringLiteral("answerFirstRun"), m_state ? reason : notRunningReason());
    }
}

void RoundtableModel::mute(const QString& callsign)
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome = m_link->requestRoundtableMute(callsign);
        stationOutcome(QStringLiteral("mute"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->mute(callsign, &reason)) {
        refuse(QStringLiteral("mute"), m_state ? reason : notRunningReason());
    }
}

void RoundtableModel::unmute(const QString& callsign)
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome = m_link->requestRoundtableUnmute(callsign);
        stationOutcome(QStringLiteral("unmute"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->unmute(callsign, &reason)) {
        refuse(QStringLiteral("unmute"), m_state ? reason : notRunningReason());
    }
}

void RoundtableModel::markMentionRead(qint64 upToMs)
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome =
            m_link->requestRoundtableMarkMentionRead(upToMs);
        stationOutcome(QStringLiteral("markMentionRead"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->markMentionRead(upToMs, &reason)) {
        refuse(QStringLiteral("markMentionRead"), m_state ? reason : notRunningReason());
    }
}

void RoundtableModel::requestWebLink()
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome = m_link->requestRoundtableWebSignIn();
        stationOutcome(QStringLiteral("webSignIn"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->requestWebLink(&reason)) {
        refuse(QStringLiteral("webSignIn"), m_state ? reason : notRunningReason());
    }
}

void RoundtableModel::deleteArchive(const QString& confirm)
{
    QString reason;
    if (m_link != nullptr) {
        const IStationLink::CommandOutcome outcome = m_link->requestRoundtableDeleteArchive(confirm);
        stationOutcome(QStringLiteral("deleteArchive"), outcome.sent, outcome.reason);
    } else if (!m_state || !m_state->deleteArchive(confirm, &reason)) {
        refuse(QStringLiteral("deleteArchive"), m_state ? reason : notRunningReason());
    }
}

// ---------------------------------------------------------------- decoded

QString RoundtableModel::turnKey(const QString& roomId, const QJsonObject& turn)
{
    QString room = turn.value(QStringLiteral("sourceRoom")).toString();
    if (room.isEmpty()) {
        room = isFrequencyContext(roomId) ? roomId.mid(10) : roomId;
    }
    return room + QLatin1Char('/') + QString::number(turn.value(QStringLiteral("start")).toInteger());
}

QString RoundtableModel::unknownTurnKey(const QString& roomId, const QJsonObject& turn)
{
    return turn.value(QStringLiteral("kind")).toString() == QLatin1String("unknown") ? turnKey(roomId, turn)
                                                                                     : QString();
}

QString RoundtableModel::unknownSummaryKey(const QJsonObject& summary)
{
    // An unknown room's `start` is its one open turn's (wire spec 6.11).
    return summary.value(QStringLiteral("state")).toString() == QLatin1String("unknown")
        ? turnKey(summary.value(QStringLiteral("id")).toString(), summary)
        : QString();
}

RoundtableModel::RoomTurn RoundtableModel::turnInRoom(const QString& key)
{
    // An unknown turn's hz is its room's center (roundtable/server/
    // nereus_roundtable/rooms.py, turn_object), which the room's id carries.
    RoomTurn turn;
    turn.room = key.left(key.lastIndexOf(QLatin1Char('/')));
    const qsizetype dash = turn.room.indexOf(QLatin1Char('-'));
    turn.family = turn.room.left(std::max<qsizetype>(0, dash));
    turn.hz = turn.room.mid(dash + 1).toLongLong();
    return turn;
}

QHash<QString, RoundtableModel::RoomTurn> RoundtableModel::currentUnknownTurns() const
{
    QHash<QString, RoomTurn> current;
    for (const QJsonObject& summary : m_summaries) {
        const QString key = unknownSummaryKey(summary);
        if (!key.isEmpty()) {
            RoomTurn turn = turnInRoom(key);
            turn.live = true;
            current.insert(key, turn);
        }
    }
    // A view says whether the turn is open; the summary may come after it.
    for (auto view = m_views.cbegin(); view != m_views.cend(); ++view) {
        for (const QJsonObject& object : view->turns) {
            const QString key = unknownTurnKey(view.key(), object);
            if (!key.isEmpty()) {
                RoomTurn turn = turnInRoom(key);
                turn.live = isOpen(object);
                current.insert(key, turn);
            }
        }
    }
    return current;
}

// False for our own station's turn, which our receiver does not decode, and
// for a double of ours with one other station. Ours as roundtableTurnIsYours
// (src/gui/roundtable/RoundtableTagLayout.cpp) decides it: the talker is the
// view's `you` member, or an older server named no talker and we are keyed.
bool RoundtableModel::countsAsKnown(const RoomView& view, bool frequency, const QJsonObject& turn)
{
    const QJsonArray talkers = turn.value(QStringLiteral("talkers")).toArray();
    qsizetype ours = 0;
    bool keyed = false;
    for (const QJsonObject& member : view.members) {
        const QString ref = member.value(QStringLiteral("ref")).toString();
        const QString source = member.value(QStringLiteral("sourceRoom")).toString();
        if (!member.value(QStringLiteral("you")).toBool() || ref.isEmpty() || (frequency && source.isEmpty())) {
            continue;
        }
        keyed = keyed || member.value(QStringLiteral("keyed")).toBool();
        ours += std::count_if(talkers.cbegin(), talkers.cend(), [&ref, &source](const QJsonValue& value) {
            const QJsonObject talker = value.toObject();
            return talker.value(QStringLiteral("ref")).toString() == ref
                && talker.value(QStringLiteral("sourceRoom")).toString() == source;
        });
    }
    if (turn.value(QStringLiteral("kind")).toString() == QLatin1String("doubled")) {
        return ours == 0 || talkers.size() - ours > 1;
    }
    return ours == 0 && !(talkers.isEmpty() && keyed && !frequency);
}

QList<RoundtableModel::RoomTurn> RoundtableModel::currentKnownTurns() const
{
    QList<RoomTurn> known;
    const auto add = [&known](const QString& key, bool keyed, const QStringList& talkers) {
        RoomTurn turn = turnInRoom(key);
        turn.live = true;
        turn.keyed = keyed;
        for (const QString& callsign : talkers) {
            turn.talkers.append(RoundtableWire::baseCallsign(callsign.trimmed().toUpper()));
        }
        known.append(turn);
    };
    QSet<QString> viewed;
    for (auto view = m_views.cbegin(); view != m_views.cend(); ++view) {
        const bool frequency = isFrequencyContext(view.key());
        if (!frequency) {
            viewed.insert(view.key());
        }
        for (const QJsonObject& member : view->members) {
            viewed.insert(member.value(QStringLiteral("sourceRoom")).toString());
        }
        for (const QJsonObject& object : view->turns) {
            const QString key = turnKey(view.key(), object);
            viewed.insert(turnInRoom(key).room);
            if (!isKnownTalk(object.value(QStringLiteral("kind")).toString()) || !isOpen(object)
                || !countsAsKnown(view.value(), frequency, object)) {
                continue;
            }
            QStringList talkers;
            for (const QJsonValue& talker : object.value(QStringLiteral("talkers")).toArray()) {
                talkers.append(talker.toObject().value(QStringLiteral("callsign")).toString());
            }
            add(key, !object.value(QStringLiteral("ending")).toBool(), talkers);
        }
    }
    // A summary's talkers are callsigns. It does not say which are ours, or
    // that a turn is ending, so it counts only for a room no view shows.
    for (const QJsonObject& summary : m_summaries) {
        const QString id = summary.value(QStringLiteral("id")).toString();
        if (isKnownTalk(summary.value(QStringLiteral("state")).toString()) && !viewed.contains(id)) {
            QStringList talkers;
            for (const QJsonValue& talker : summary.value(QStringLiteral("talkers")).toArray()) {
                talkers.append(talker.toString());
            }
            add(turnKey(id, summary), true, talkers);
        }
    }
    return known;
}

bool RoundtableModel::overMatches(int sliceId, const DecodedOver& over, const RoomTurn& turn) const
{
    return turn.family == over.family
        && (std::llabs(turn.hz - over.dialHz) <= kDecodedNearHz || turn.room == sliceRoomId(sliceId));
}

bool RoundtableModel::knownTalkerAt(int sliceId, const DecodedOver& over) const
{
    return std::any_of(m_knownTurns.cbegin(), m_knownTurns.cend(), [this, sliceId, &over](const RoomTurn& turn) {
        return turn.keyed && overMatches(sliceId, over, turn);
    });
}

bool RoundtableModel::decodedKnownTalker(int sliceId, const DecodedOver& over) const
{
    const QString callsign = RoundtableWire::baseCallsign(over.callsign.toUpper());
    return !callsign.isEmpty()
        && std::any_of(m_knownTurns.cbegin(), m_knownTurns.cend(), [&](const RoomTurn& turn) {
               return turn.talkers.contains(callsign) && overMatches(sliceId, over, turn);
           });
}

void RoundtableModel::beginOver(DecodedOver& over)
{
    over.serial = ++m_lastOverSerial;
    over.overHz = over.dialHz;
    over.beganMs = steadyMs();
    over.used = false;
    over.callsign.clear();
    over.mode.clear();
    over.named.clear();
    over.refused.clear();
    over.lostMs = 0;
}

void RoundtableModel::setDecodedName(const QString& key, int sliceId, DecodedOver& over)
{
    m_decodedNames.insert(key, DecodedName{sliceId, over.serial,
                                           QJsonObject{{QStringLiteral("callsign"), over.callsign},
                                                       {QStringLiteral("mode"), over.mode}}});
    over.named.insert(key);
    if (!over.signal && over.lostMs == 0) {
        // Read with no signal held since the over began: the same limit.
        over.lostMs = steadyMs();
        startLostTimer(sliceId, over.serial);
    }
}

void RoundtableModel::startLostTimer(int sliceId, quint64 serial)
{
    QTimer::singleShot(kDecodedLostSignalMs, Qt::PreciseTimer, this, [this, sliceId, serial] {
        const auto it = m_overs.find(sliceId);
        if (it == m_overs.end() || it->serial != serial || it->signal) {
            return; // another over, or the slice has gone
        }
        const QHash<QString, DecodedName> names = m_decodedNames;
        const QStringList dropped = dropLiveNames(sliceId);
        it->refused.unite(QSet<QString>(dropped.cbegin(), dropped.cend()));
        offerTurns(dropped);
        announceNames(names, false, {});
    });
}

QStringList RoundtableModel::dropNames(const std::function<bool(const RoomTurn&, const DecodedName&)>& drop)
{
    QStringList live;
    for (auto it = m_decodedNames.begin(); it != m_decodedNames.end();) {
        const RoomTurn turn = m_unknownTurns.value(it.key());
        if (!drop(turn, it.value())) {
            ++it;
            continue;
        }
        if (turn.live) {
            live.append(it.key());
        }
        it = m_decodedNames.erase(it);
    }
    return live;
}

QStringList RoundtableModel::dropLiveNames(int sliceId)
{
    return dropNames([sliceId](const RoomTurn& turn, const DecodedName& name) {
        return turn.live && name.sliceId == sliceId;
    });
}

// Slice `sliceId` has a signal: the live turns there are that station's, not
// one whose signal another slice has lost.
QStringList RoundtableModel::dropNamesOfLostSignals(int sliceId)
{
    const DecodedOver heard = m_overs.value(sliceId);
    if (!heard.signal) {
        return {};
    }
    QStringList dropped;
    for (auto it = m_overs.begin(); it != m_overs.end(); ++it) {
        if (it->signal) {
            continue;
        }
        const QStringList lost = dropNames(
            [this, sliceId, &heard, from = it.key()](const RoomTurn& turn, const DecodedName& name) {
                return turn.live && name.sliceId == from && overMatches(sliceId, heard, turn);
            });
        it->refused.unite(QSet<QString>(lost.cbegin(), lost.cend()));
        dropped += lost;
    }
    return dropped;
}

// An over heard while a signed-in station is keyed there, or that decoded a
// talker whose turn is still open (its 3 s ending wait too), is taken as that
// station's: it names nothing, and the live turns it named lose the name. So
// does a turn that just ended with the talker's own callsign on it, as the
// server ends an unknown turn when a signed-in station keys.
QStringList RoundtableModel::yieldToKnownTalkers()
{
    QSet<quint64> used;
    for (auto it = m_overs.begin(); it != m_overs.end(); ++it) {
        it->used = it->used || (it->signal && knownTalkerAt(it.key(), it.value()))
            || decodedKnownTalker(it.key(), it.value());
        if (it->used) {
            used.insert(it->serial);
        }
    }
    const qint64 now = steadyMs();
    return dropNames([this, &used, now](const RoomTurn& turn, const DecodedName& name) {
        if (turn.live && used.contains(name.over)) {
            return true;
        }
        if (!turn.live && (turn.endedMs == 0 || now - turn.endedMs > kDecodedAfterTurnMs)) {
            return false;
        }
        const QString callsign = RoundtableWire::baseCallsign(
            name.shown.value(QStringLiteral("callsign")).toString().toUpper());
        return std::any_of(m_knownTurns.cbegin(), m_knownTurns.cend(), [&turn, &callsign](const RoomTurn& known) {
            return known.family == turn.family && std::llabs(known.hz - turn.hz) <= kDecodedNearHz
                && known.talkers.contains(callsign);
        });
    });
}

void RoundtableModel::offerTurns(const QStringList& keys)
{
    for (const QString& key : keys) {
        nameTurnFromOver(key);
    }
}

void RoundtableModel::nameTurnFromOver(const QString& key)
{
    const RoomTurn turn = m_unknownTurns.value(key);
    if (!turn.live || m_decodedNames.contains(key)) {
        return;
    }
    const qint64 now = steadyMs();
    for (auto it = m_overs.begin(); it != m_overs.end(); ++it) {
        DecodedOver& over = it.value();
        if (over.callsign.isEmpty() || over.used || over.refused.contains(key)
            || !overMatches(it.key(), over, turn) || knownTalkerAt(it.key(), over)) {
            continue;
        }
        const bool justLost = over.lostMs > 0 && now - over.lostMs <= kDecodedAfterSignalMs && over.named.isEmpty();
        if (over.signal || justLost) {
            setDecodedName(key, it.key(), over);
            return;
        }
    }
}

void RoundtableModel::followUnknownTurns()
{
    if (m_link != nullptr) {
        return; // the Core's records carry the names
    }
    QHash<QString, RoomTurn> current = currentUnknownTurns();
    QStringList opened;
    for (auto it = current.begin(); it != current.end(); ++it) {
        const auto held = m_unknownTurns.constFind(it.key());
        if (held == m_unknownTurns.cend()) {
            // One that had already ended when it came is not named.
            if (it->live) {
                opened.append(it.key());
            }
        } else if (!it->live) {
            it->endedMs = held->live ? steadyMs() : held->endedMs;
        }
    }
    m_unknownTurns = current;
    m_knownTurns = currentKnownTurns();
    m_decodedNames.removeIf([this](const QHash<QString, DecodedName>::iterator& entry) {
        return !m_unknownTurns.contains(entry.key());
    });
    offerTurns(yieldToKnownTalkers() + opened);
}

void RoundtableModel::announceNames(const QHash<QString, DecodedName>& before, bool roomsAnnounced,
                                    const QString& viewAnnounced)
{
    if (before == m_decodedNames) {
        return;
    }
    const auto changed = [this, &before](const QString& key) {
        return !key.isEmpty() && before.value(key) != m_decodedNames.value(key);
    };
    const bool rooms = !roomsAnnounced
        && std::any_of(m_summaries.cbegin(), m_summaries.cend(),
                       [&changed](const QJsonObject& summary) { return changed(unknownSummaryKey(summary)); });
    QStringList views;
    for (auto view = m_views.cbegin(); view != m_views.cend(); ++view) {
        if (view.key() != viewAnnounced
            && std::any_of(view->turns.cbegin(), view->turns.cend(), [&changed, &view](const QJsonObject& turn) {
                   return changed(unknownTurnKey(view.key(), turn));
               })) {
            views.append(view.key());
        }
    }
    std::sort(views.begin(), views.end());
    if (rooms) {
        emit roomsChanged();
    }
    for (const QString& id : std::as_const(views)) {
        emit roomChanged(id);
    }
}

void RoundtableModel::setDecoderSlices(const QList<RoundtableSliceState>& slices)
{
    if (m_link != nullptr) {
        return;
    }
    const QHash<QString, DecodedName> names = m_decodedNames;
    QSet<int> present;
    QSet<int> listed;
    QStringList dropped;
    for (const RoundtableSliceState& slice : slices) {
        present.insert(slice.id);
        const QString family = slice.mode.toLower();
        if (slice.paused || slice.voice.isEmpty() || !isDigitalVoiceFamily(family)) {
            continue;
        }
        listed.insert(slice.id);
        const bool known = m_overs.contains(slice.id);
        DecodedOver& over = m_overs[slice.id];
        over.dialHz = slice.hz;
        if (known && over.voice == slice.voice && over.family == family
            && std::llabs(slice.hz - over.overHz) <= kDecodedNearHz) {
            continue;
        }
        over.voice = slice.voice;
        over.family = family;
        over.signal = m_decoderSignals.contains(slice.id);
        beginOver(over);
        dropped += dropLiveNames(slice.id);
    }
    const QList<int> held = m_overs.keys();
    for (const int id : held) {
        if (!listed.contains(id)) {
            m_overs.remove(id);
            dropped += dropLiveNames(id);
        }
    }
    m_decoderSignals.intersect(present);
    offerTurns(dropped + yieldToKnownTalkers());
    announceNames(names, false, {});
}

void RoundtableModel::noteDecoderSignal(int sliceId, bool present)
{
    if (present) {
        m_decoderSignals.insert(sliceId);
    } else {
        m_decoderSignals.remove(sliceId);
    }
    const auto it = m_overs.find(sliceId);
    if (it == m_overs.end()) {
        return;
    }
    if (!present) {
        if (it->signal) {
            it->signal = false;
            it->lostMs = steadyMs();
            startLostTimer(sliceId, it->serial);
        }
        return;
    }
    it->signal = true;
    startOver(sliceId, *it);
}

void RoundtableModel::startOver(int sliceId, DecodedOver& over)
{
    const QHash<QString, DecodedName> names = m_decodedNames;
    beginOver(over);
    QStringList dropped = dropLiveNames(sliceId);
    dropped += dropNamesOfLostSignals(sliceId);
    dropped += yieldToKnownTalkers();
    offerTurns(dropped);
    announceNames(names, false, {});
}

void RoundtableModel::noteDecodedCallsign(int sliceId, const QString& callsign, const QString& mode)
{
    const auto it = m_overs.find(sliceId);
    if (it == m_overs.end()) {
        return;
    }
    DecodedOver& over = it.value();
    const QString call = callsign.trimmed();
    if (call.isEmpty() || mode.isEmpty()) {
        startOver(sliceId, over);
        return;
    }
    over.callsign = call;
    over.mode = mode;
    const QHash<QString, DecodedName> before = m_decodedNames;
    offerTurns(yieldToKnownTalkers());
    announceNames(before, false, {});
    if (over.used || knownTalkerAt(sliceId, over)) {
        return;
    }
    // The live turn there, the slice's own room before a neighbor; with none,
    // the one that ended last, if that was just now.
    const qint64 now = steadyMs();
    const QString own = sliceRoomId(sliceId);
    QString live;
    QString ended;
    for (auto turn = m_unknownTurns.cbegin(); turn != m_unknownTurns.cend(); ++turn) {
        if (!overMatches(sliceId, over, *turn)) {
            continue;
        }
        if (turn->live) {
            const auto distance = [&over, &own](const RoomTurn& one) {
                return one.room == own ? -1 : std::llabs(one.hz - over.dialHz);
            };
            if (live.isEmpty() || distance(*turn) < distance(m_unknownTurns.value(live))) {
                live = turn.key();
            }
        } else if (turn->endedMs > 0 && now - turn->endedMs <= kDecodedAfterTurnMs
                   && (ended.isEmpty() || turn->endedMs > m_unknownTurns.value(ended).endedMs)) {
            ended = turn.key();
        }
    }
    const QString key = live.isEmpty() ? ended : live;
    if (key.isEmpty()) {
        return;
    }
    const auto held = m_decodedNames.constFind(key);
    const bool hasName = held != m_decodedNames.cend();
    if (live.isEmpty()) {
        // Only the over that was on the air in it, and never a second name.
        if (hasName || m_unknownTurns.value(key).endedMs - over.beganMs < kDecodedTurnQuietMs) {
            return;
        }
    } else if ((hasName && held->over != over.serial) || over.refused.contains(key)
               || (!over.signal && over.lostMs > 0 && now - over.lostMs >= kDecodedLostSignalMs)) {
        return; // another over named it, or this one's station has gone
    }
    const QHash<QString, DecodedName> names = m_decodedNames;
    setDecodedName(key, sliceId, over);
    announceNames(names, false, {});
}

// ---------------------------------------------------------------- earlier

bool RoundtableModel::pruneView(RoomView& view, qint64 cutoffMs)
{
    bool pruned = false;
    for (auto it = view.turns.begin(); it != view.turns.end();) {
        if (endedBefore(it.value(), cutoffMs)) {
            it = view.turns.erase(it);
            pruned = true;
        } else {
            ++it;
        }
    }
    return pruned;
}

void RoundtableModel::noteRecentNames(const QString& roomId, const RoomView& view)
{
    const qint64 now = nowMs();
    QHash<QString, RecentName>& names = m_recentNames[roomId];
    const auto note = [&names](const QString& given, qint64 usedMs) {
        const QString name = given.trimmed().toUpper();
        const QString base = RoundtableWire::baseCallsign(name);
        if (base.isEmpty()) {
            return;
        }
        RecentName& entry = names[base];
        if (usedMs >= entry.usedMs) {
            entry.name = name;
            entry.usedMs = usedMs;
        }
    };
    for (const QJsonObject& turn : view.turns) {
        const qint64 usedMs = isOpen(turn) ? now : turn.value(QStringLiteral("end")).toInteger();
        for (const QJsonValue& value : turn.value(QStringLiteral("talkers")).toArray()) {
            note(value.toObject().value(QStringLiteral("callsign")).toString(), usedMs);
        }
        for (const QJsonValue& value : turn.value(QStringLiteral("names")).toArray()) {
            note(value.toObject().value(QStringLiteral("name")).toString(), usedMs);
        }
    }
    const qint64 cutoff = now - kRecentNamesWindowMs;
    for (auto it = names.begin(); it != names.end();) {
        if (it->usedMs < cutoff) {
            it = names.erase(it);
        } else {
            ++it;
        }
    }
    if (names.isEmpty()) {
        m_recentNames.remove(roomId);
    }
}

QStringList RoundtableModel::recentNames(const QString& roomId) const
{
    const qint64 cutoff = nowMs() - kRecentNamesWindowMs;
    QList<RecentName> recent;
    for (const RecentName& entry : m_recentNames.value(roomId)) {
        if (entry.usedMs >= cutoff) {
            recent.append(entry);
        }
    }
    std::sort(recent.begin(), recent.end(), [](const RecentName& a, const RecentName& b) {
        return a.usedMs != b.usedMs ? a.usedMs > b.usedMs : a.name < b.name;
    });
    QStringList out;
    for (const RecentName& entry : recent) {
        out.append(entry.name);
    }
    return out;
}

void RoundtableModel::pruneEarlierTurns()
{
    const qint64 cutoff = nowMs() - kEarlierWindowMs;
    QStringList changed;
    for (auto it = m_views.begin(); it != m_views.end(); ++it) {
        if (pruneView(it.value(), cutoff)) {
            changed.append(it.key());
        }
    }
    schedulePrune();
    followUnknownTurns();
    std::sort(changed.begin(), changed.end());
    for (const QString& id : std::as_const(changed)) {
        emit roomChanged(id);
    }
}

void RoundtableModel::schedulePrune()
{
    qint64 oldestEnd = -1;
    for (const RoomView& view : std::as_const(m_views)) {
        for (const QJsonObject& turn : view.turns) {
            if (isOpen(turn)) {
                continue;
            }
            const qint64 end = turn.value(QStringLiteral("end")).toInteger();
            if (oldestEnd < 0 || end < oldestEnd) {
                oldestEnd = end;
            }
        }
    }
    if (oldestEnd < 0) {
        m_pruneTimer.stop();
        return;
    }
    // A second past the moment the oldest leaves the window, at least a
    // second from now.
    const qint64 wait = std::clamp<qint64>(oldestEnd + kEarlierWindowMs - nowMs() + 1000, 1000,
                                           kEarlierWindowMs);
    m_pruneTimer.start(static_cast<int>(wait));
}

} // namespace NereusSDR
