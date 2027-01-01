// no-port-check: NereusSDR-original.
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// tests/tst_roundtable_model.cpp  (NereusSDR)
// =================================================================
//
// RoundtableModel in its two placements (Roundtable design 10.3): fed from
// the Core's own RoundtableClient (Everything) and fed from the Core's
// record streams (a window), the same scripted rooms read back equal from
// rooms() and room(). The window's records travel through a RecordStream
// exactly as the Core builds them (roomsRecords, roomRecords, upserts in id
// order, removes for what went). A window's actions go to its link; a
// model with neither placement refuses them plainly.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01: The callsign this radio decoded on an unknown turn.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-30: Scoped frequency-member records and shared path defaults.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-24: Created (Roundtable plan Task 11). J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-24: Roundtable plan Task 13: earlier turns of the last 30
//               minutes in both placements, on a test clock. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-10-24: Roundtable plan Task 13: the names used on a frequency
//               in the last 24 hours, in both placements. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>

#include <algorithm>

#include "OperatorWording.h"
#include "core/roundtable/RoundtableClient.h"
#include "core/roundtable/RoundtableState.h"
#include "core/session/IStationLink.h"
#include "core/session/RecordStream.h"
#include "models/RoundtableModel.h"

using namespace NereusSDR;

namespace {

const QString kRoom = QStringLiteral("usb-14200000");
const QString kOtherRoom = QStringLiteral("cw-7030000");

QJsonObject member(const QString& ref, const QString& callsign, const QJsonValue& reading)
{
    return QJsonObject{{QStringLiteral("ref"), ref},
                       {QStringLiteral("callsign"), callsign},
                       {QStringLiteral("grid"), QStringLiteral("EM73")},
                       {QStringLiteral("reading"), reading}};
}

QJsonObject reading(double dbm, qint64 t)
{
    return QJsonObject{{QStringLiteral("dbm"), dbm}, {QStringLiteral("t"), t}};
}

QJsonObject turn(qint64 id, qint64 start, const QJsonValue& end, const QJsonArray& names)
{
    return QJsonObject{{QStringLiteral("id"), id},
                       {QStringLiteral("kind"), QStringLiteral("voice")},
                       {QStringLiteral("start"), start},
                       {QStringLiteral("end"), end},
                       {QStringLiteral("names"), names}};
}

QJsonObject name(const QString& callsign, int count)
{
    return QJsonObject{{QStringLiteral("name"), callsign}, {QStringLiteral("count"), count}};
}

QJsonObject message(qint64 id, qint64 t, const QString& callsign, const QString& text)
{
    return QJsonObject{{QStringLiteral("id"), id},
                       {QStringLiteral("t"), t},
                       {QStringLiteral("callsign"), callsign},
                       {QStringLiteral("text"), text}};
}

QJsonObject summary(const QString& id, const QString& family, qint64 hz, int members)
{
    return QJsonObject{{QStringLiteral("id"), id},
                       {QStringLiteral("family"), family},
                       {QStringLiteral("hz"), hz},
                       {QStringLiteral("members"), members}};
}

QJsonObject roomsFull()
{
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("rooms")},
                       {QStringLiteral("rooms"),
                        QJsonArray{summary(kRoom, QStringLiteral("usb"), 14200000, 2),
                                   summary(kOtherRoom, QStringLiteral("cw"), 7030000, 1)}}};
}

QJsonObject roomFull()
{
    return QJsonObject{
        {QStringLiteral("type"), QStringLiteral("room")},
        {QStringLiteral("id"), kRoom},
        {QStringLiteral("members"),
         QJsonArray{member(QStringLiteral("a/1"), QStringLiteral("W1AW"), reading(-73.5, 1000)),
                    member(QStringLiteral("b/0"), QStringLiteral("KG4VCF"), QJsonValue::Null)}},
        {QStringLiteral("now"),
         QJsonArray{turn(11, 900, QJsonValue::Null,
                         QJsonArray{name(QStringLiteral("W1AW"), 1),
                                    name(QStringLiteral("K1ABC"), 3)})}},
        {QStringLiteral("earlier"),
         QJsonArray{turn(9, 100, 400, QJsonArray{}),
                    turn(10, 450, 800, QJsonArray{name(QStringLiteral("N0CALL"), 2)})}},
        {QStringLiteral("messages"),
         QJsonArray{message(21, 950, QStringLiteral("W1AW"), QStringLiteral("good signal")),
                    message(20, 940, QStringLiteral("KG4VCF"), QStringLiteral("hello all"))}}};
}

QJsonObject roomDelta()
{
    // A third station joins, the first leaves, a turn ends and another
    // opens, and a message arrives.
    return QJsonObject{
        {QStringLiteral("type"), QStringLiteral("roomDelta")},
        {QStringLiteral("room"), kRoom},
        {QStringLiteral("members"),
         QJsonArray{member(QStringLiteral("c/2"), QStringLiteral("K1ABC"), reading(-80.0, 1200)),
                    member(QStringLiteral("b/0"), QStringLiteral("KG4VCF"), reading(-61.0, 1210))}},
        {QStringLiteral("left"), QJsonArray{QStringLiteral("a/1")}},
        {QStringLiteral("turns"),
         QJsonArray{turn(11, 900, 1100, QJsonArray{name(QStringLiteral("K1ABC"), 4)}),
                    turn(12, 1150, QJsonValue::Null, QJsonArray{})}},
        {QStringLiteral("messages"),
         QJsonArray{message(22, 1160, QStringLiteral("K1ABC"), QStringLiteral("thanks"))}}};
}

// The Core's side of one stream: what StationServer::syncRoundtableStream
// does (removes what went, upserts what changed, in id order), and the one
// window subscribed to it.
class CoreStream {
public:
    explicit CoreStream(const QString& name, int capacity)
        : m_stream(name, capacity)
    {
    }

    // The window subscribes; its first batch.
    RecordBatch subscribe() { return m_stream.subscribe(this, m_stream.capacity()); }

    // The records as the Core's model now gives them; what the window is
    // owed (empty when nothing changed).
    RecordBatch sync(const QHash<QString, QJsonObject>& records)
    {
        for (auto it = m_held.begin(); it != m_held.end();) {
            if (!records.contains(it.key())) {
                m_stream.remove(it.key());
                it = m_held.erase(it);
            } else {
                ++it;
            }
        }
        QStringList ids = records.keys();
        std::sort(ids.begin(), ids.end());
        for (const QString& id : ids) {
            const auto was = m_held.constFind(id);
            if (was != m_held.cend() && was.value() == records.value(id)) {
                continue;
            }
            m_stream.upsert(id, records.value(id));
            m_held.insert(id, records.value(id));
        }
        RecordBatch batch;
        for (const auto& [peer, pending] : m_stream.takePending()) {
            if (peer == this) {
                batch = pending;
            }
        }
        return batch;
    }

private:
    RecordStream m_stream;
    QHash<QString, QJsonObject> m_held;
};

// A window's link: records what the model asked for, and answers as told.
class RecordingLink : public IStationLink {
public:
    QStringList calls;
    CommandOutcome answer{true, QString()};

    CommandOutcome requestAddSlice(const QString&) override { return {}; }
    CommandOutcome requestAddSliceOnPan(const QString&) override { return {}; }
    CommandOutcome requestRemoveSlice(int) override { return {}; }
    CommandOutcome requestActiveSlice(int) override { return {}; }
    CommandOutcome requestSliceSampleRate(int, int) override { return {}; }

    bool roundtableAvailable() const override { return true; }
    bool roundtableFrequencyAvailable() const override { return true; }
    CommandOutcome requestRoundtablePost(const QString& roomId, const QString& text,
                                         const QString& clientId) override
    {
        return note(QStringLiteral("post %1 %2 %3").arg(roomId, text, clientId));
    }
    CommandOutcome requestRoundtableDelete(const QString& id) override
    {
        return note(QStringLiteral("delete ") + id);
    }
    CommandOutcome requestRoundtableName(const QString& turnId, const QString& callsign) override
    {
        return note(QStringLiteral("name %1 %2").arg(turnId, callsign));
    }
    CommandOutcome requestRoundtableReport(const QString& kind, const QString& target,
                                           const QString& reason) override
    {
        return note(QStringLiteral("report %1 %2 %3").arg(kind, target, reason));
    }
    CommandOutcome requestRoundtableRead(const QString& roomId) override
    {
        return note(QStringLiteral("read ") + roomId);
    }
    CommandOutcome requestRoundtableHistory(const QJsonArray& ids, const QString& caller) override
    {
        return note(QStringLiteral("history %1 %2").arg(caller).arg(ids.size()));
    }
    CommandOutcome requestRoundtableReadAt(qint64 hz, const QString& family) override
    {
        return note(QStringLiteral("readAt %1 %2").arg(hz).arg(family));
    }
    CommandOutcome requestRoundtableUnreadAt(qint64 hz, const QString& family) override
    {
        return note(QStringLiteral("unreadAt %1 %2").arg(hz).arg(family));
    }
    CommandOutcome requestRoundtableUnread(const QString& roomId) override
    {
        return note(QStringLiteral("unread ") + roomId);
    }
    CommandOutcome requestRoundtableSetHidden(bool hidden) override
    {
        return note(QStringLiteral("setHidden %1").arg(hidden));
    }
    CommandOutcome requestRoundtableAnswerFirstRun(bool live) override
    {
        return note(QStringLiteral("answerFirstRun %1").arg(live));
    }
    CommandOutcome requestRoundtableMute(const QString& callsign) override
    {
        return note(QStringLiteral("mute ") + callsign);
    }
    CommandOutcome requestRoundtableUnmute(const QString& callsign) override
    {
        return note(QStringLiteral("unmute ") + callsign);
    }
    CommandOutcome requestRoundtableMarkMentionRead(qint64 upToMs) override
    {
        return note(QStringLiteral("markMentionRead %1").arg(upToMs));
    }
    CommandOutcome requestRoundtableWebSignIn() override
    {
        return note(QStringLiteral("webSignIn"));
    }
    CommandOutcome requestRoundtableDeleteArchive(const QString& confirm) override
    {
        return note(QStringLiteral("deleteArchive ") + confirm);
    }

private:
    CommandOutcome note(const QString& call)
    {
        calls.append(call);
        return answer;
    }
};

// The two placements side by side: `local` fed by the Core's client, the
// window's `remote` fed by the Core's streams of `local`.
struct Placements {
    RoundtableClient client;
    RoundtableState coreState;
    RoundtableModel local;
    RoundtableState windowState;
    RecordingLink link;
    RoundtableModel remote;
    CoreStream roomsStream{QString::fromLatin1(RoundtableModel::kRoomsStream),
                           RoundtableModel::kRoomsCapacity};
    CoreStream roomStream{RoundtableModel::roomStreamName(kRoom), RoundtableModel::kRoomCapacity};

    Placements()
    {
        local.attachLocal(&client, &coreState);
        remote.attachStation(&link, &windowState);
        remote.applyRecordBatch(roomsStream.subscribe());
        remote.applyRecordBatch(roomStream.subscribe());
    }

    // What the Core sends after its model changed.
    void carry()
    {
        const RecordBatch rooms = roomsStream.sync(RoundtableModel::roomsRecords(local.rooms()));
        if (!rooms.isEmpty()) {
            remote.applyRecordBatch(rooms);
        }
        const RecordBatch room = roomStream.sync(RoundtableModel::roomRecords(local.room(kRoom)));
        if (!room.isEmpty()) {
            remote.applyRecordBatch(room);
        }
    }
};

// The Core's model with one digital voice slice, an unknown turn in the room
// it names, and the test clock. Server times (start, end) are not the Core's.
struct Decoding {
    Placements p;
    qint64 now = 1'000'000;
    QJsonArray members;
    QJsonArray live;
    QJsonArray ended;

    Decoding()
    {
        RoundtableModel::setClockForTest([this] { return now; });
        tune(7160000);
    }
    ~Decoding()
    {
        RoundtableModel::setClockForTest([] { return qint64(2000); });
        RoundtableModel::setSteadyClockForTest({});
    }

    static QString room(qint64 hz) { return QStringLiteral("fdvu-%1").arg(hz); }

    void tune(qint64 hz, const QString& voice = QStringLiteral("PACEV1"))
    {
        RoundtableSliceState slice;
        slice.hz = hz;
        slice.mode = QStringLiteral("FDVU");
        slice.voice = voice;
        p.coreState.setSlices({slice});
        p.local.setDecoderSlices({slice});
    }
    void send(qint64 hz)
    {
        emit p.client.roomReceived(QJsonObject{{"id", room(hz)}, {"members", members}, {"now", live},
                                               {"earlier", ended}, {"messages", QJsonArray{}}});
    }
    // The room lists the talker `w` of key(), our own station or another.
    void talkerIsYou(bool you)
    {
        members = {QJsonObject{{"ref", "w"}, {"sourceRoom", room(7160000)}, {"you", you}, {"hz", 7160000},
                               {"keyed", false}}};
        send(7160000);
    }
    // The talking turn's 3 s wait after its talker unkeys begins, or he keys again.
    void ending(bool on, qint64 hz = 7160000)
    {
        QJsonObject turn = live.first().toObject();
        turn.insert("ending", on);
        live = {turn};
        emit p.client.roomDeltaReceived(QJsonObject{{"room", room(hz)}, {"turns", live}});
    }
    // Turn `id` opens or ends in the room centered on `hz`.
    void open(qint64 id, qint64 hz = 7160000)
    {
        live = {QJsonObject{{"id", id}, {"kind", "unknown"}, {"hz", hz}, {"sourceRoom", room(hz)},
                            {"start", id * 100}, {"end", QJsonValue::Null}, {"talkers", QJsonArray{}},
                            {"names", QJsonArray{}}, {"heard", 3}}};
        send(hz);
    }
    void end(qint64 hz = 7160000)
    {
        QJsonObject turn = live.first().toObject();
        turn.insert("end", now);
        ended.prepend(turn);
        live = {};
        send(hz);
    }
    QJsonObject turn(qint64 id, qint64 hz = 7160000) const
    {
        const QJsonObject view = p.local.room(room(hz));
        for (const char* list : {"now", "earlier"}) {
            for (const QJsonValue& value : view.value(QLatin1String(list)).toArray()) {
                if (value.toObject().value("id").toInteger() == id) { return value.toObject(); }
            }
        }
        return {};
    }
    QString name(qint64 id, qint64 hz = 7160000) const
    {
        const QJsonObject turnNow = turn(id, hz);
        const QJsonObject decoded = turnNow.value("decoded").toObject();
        return turnNow.contains("decoded")
            ? decoded.value("callsign").toString() + QLatin1Char('/') + decoded.value("mode").toString()
            : QStringLiteral("none");
    }
    void decode(const char* callsign, const char* mode = "PACE V1", int slice = 0)
    {
        p.local.noteDecodedCallsign(slice, QLatin1String(callsign), QLatin1String(mode));
    }
    void signal(bool present, int slice = 0) { p.local.noteDecoderSignal(slice, present); }
    // Slices 0 and up, all in PACE V1, on these dials.
    void tuneAll(const QList<qint64>& dials)
    {
        QList<RoundtableSliceState> slices;
        for (const qint64 hz : dials) {
            RoundtableSliceState slice;
            slice.id = int(slices.size());
            slice.hz = hz;
            slice.mode = QStringLiteral("FDVU");
            slice.voice = QStringLiteral("PACEV1");
            slices.append(slice);
        }
        p.coreState.setSlices(slices);
        p.local.setDecoderSlices(slices);
    }
    static QJsonObject talking(qint64 id, qint64 hz, const char* callsign)
    {
        return {{"id", id}, {"kind", "talking"}, {"hz", hz}, {"sourceRoom", room(hz)}, {"start", id * 100},
                {"end", QJsonValue::Null}, {"names", QJsonArray{}}, {"heard", 3},
                {"talkers", QJsonArray{QJsonObject{{"ref", "w"}, {"callsign", callsign}, {"sourceRoom", room(hz)}}}}};
    }
    // Signed-in `callsign` keys: an open unknown turn ends at that moment.
    void key(qint64 id, const char* callsign, qint64 hz = 7160000)
    {
        QJsonArray turns;
        if (!live.isEmpty()) {
            QJsonObject unknown = live.first().toObject();
            unknown.insert("end", now);
            ended.prepend(unknown);
            turns.append(unknown);
        }
        live = {talking(id, hz, callsign)};
        turns.append(live.first());
        emit p.client.roomDeltaReceived(QJsonObject{{"room", room(hz)}, {"turns", turns}});
    }
};

QString compact(const QJsonObject& o)
{
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}

QString compact(const QJsonArray& a)
{
    return QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact));
}

QStringList refsOf(const QJsonObject& room)
{
    QStringList refs;
    for (const QJsonValue& m : room.value(QStringLiteral("members")).toArray()) {
        refs.append(m.toObject().value(QStringLiteral("ref")).toString());
    }
    return refs;
}

} // namespace

class TstRoundtableModel : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // The scripted rooms' times are a few seconds after the epoch.
        RoundtableModel::setClockForTest([] { return qint64(2000); });
    }

    void cleanupTestCase() { RoundtableModel::setClockForTest({}); }

    void historyAnswersStaySeparateFromNearbyViews()
    {
        Placements p;
        QSignalSpy results(&p.remote, &RoundtableModel::historyResult);
        QVERIFY(p.remote.requestHistory(QJsonArray{1, 2}, QStringLiteral("cache")));
        QVERIFY(p.link.calls.contains(QStringLiteral("history cache 2")));
        const QJsonArray states{QJsonObject{{"id", 1}, {"state", "expired"}, {"text", QJsonValue::Null}}};
        p.remote.applyHistoryResult(QStringLiteral("cache"), true, states, {});
        QCOMPARE(results.size(), 1);
        QCOMPARE(qvariant_cast<QJsonArray>(results.last().at(2)), states);
        QVERIFY(p.remote.viewedRoomIds().isEmpty());
        RoundtableModel detached;
        QSignalSpy refused(&detached, &RoundtableModel::historyResult);
        QVERIFY(!detached.requestHistory(QJsonArray{1}, QStringLiteral("offline")));
        QCOMPARE(refused.size(), 1);
        QVERIFY(!refused.last().at(1).toBool());
    }

    void frequencyViewsKeepRoomScopedRefsSeparate()
    {
        RoundtableModel local;
        RoundtableModel remote;
        const QString context = RoundtableModel::frequencyContextId(14200007, QStringLiteral("usb"));
        QCOMPARE(RoundtableModel::roomStreamName(context), QStringLiteral("roundtableFrequency:usb-14200007"));
        QCOMPARE(RoundtableModel::roomIdOfStream(RoundtableModel::roomStreamName(context)), context);
        QJsonObject full = roomFull();
        full.insert(QStringLiteral("view"), QStringLiteral("frequency"));
        full.insert(QStringLiteral("id"), QStringLiteral("usb-14200007"));
        QJsonObject a = member(QStringLiteral("abcdefgh"), QStringLiteral("K1ABC"), reading(-83, 1000));
        a.insert(QStringLiteral("sourceRoom"), kRoom);
        a.insert(QStringLiteral("hz"), 14200007);
        QJsonObject b = a;
        b.insert(QStringLiteral("sourceRoom"), QStringLiteral("usb-14204000"));
        b.insert(QStringLiteral("callsign"), QStringLiteral("K2ABC"));
        b.insert(QStringLiteral("hz"), 14204003);
        full.insert(QStringLiteral("members"), QJsonArray{a, b});
        local.applyRoom(full);
        QCOMPARE(local.room(context).value(QStringLiteral("members")).toArray().size(), 2);
        CoreStream stream(RoundtableModel::roomStreamName(context), RoundtableModel::kRoomCapacity);
        remote.applyRecordBatch(stream.subscribe());
        remote.applyRecordBatch(stream.sync(RoundtableModel::roomRecords(local.room(context))));
        QCOMPARE(compact(local.room(context)), compact(remote.room(context)));
        local.applyRoomDelta({{QStringLiteral("view"), QStringLiteral("frequency")},
            {QStringLiteral("room"), QStringLiteral("usb-14200007")},
            {QStringLiteral("left"), QJsonArray{kRoom + QStringLiteral("/abcdefgh")}}});
        const QJsonArray remaining = local.room(context).value(QStringLiteral("members")).toArray();
        QCOMPARE(remaining.size(), 1);
        QCOMPARE(remaining.first().toObject().value(QStringLiteral("callsign")).toString(), QStringLiteral("K2ABC"));
        QVERIFY(local.room(QStringLiteral("usb-14200007")).isEmpty());
    }

    void backendNegotiationReachesAnEmptyBandWindow()
    {
        RecordingLink link;
        RoundtableState state;
        RoundtableModel remote;
        remote.attachStation(&link, &state);
        QVERIFY(!remote.frequencyAvailable()); // Updated Core, server support not established.
        CoreStream stream(QString::fromLatin1(RoundtableModel::kRoomsStream), RoundtableModel::kRoomsCapacity);
        remote.applyRecordBatch(stream.subscribe());
        remote.applyRecordBatch(stream.sync(RoundtableModel::roomsRecords({}, 1)));
        QVERIFY(remote.frequencyAvailable());
        QVERIFY(remote.rooms().isEmpty()); // Metadata is never a station or RF room.
        remote.applyRecordBatch(stream.sync(RoundtableModel::roomsRecords({}, 0)));
        QVERIFY(!remote.frequencyAvailable());
    }

    void sharedPathPreferencesHaveApprovedDefaults()
    {
        QCOMPARE(RoundtableModel::stationSettingDefault(QStringLiteral("DistanceUnits")), QStringLiteral("mi"));
        QCOMPARE(RoundtableModel::stationSettingDefault(QStringLiteral("ShowBearing")), QStringLiteral("True"));
        QVERIFY(RoundtableModel::stationSettingNames().contains(QStringLiteral("DistanceUnits")));
        QVERIFY(RoundtableModel::stationSettingNames().contains(QStringLiteral("ShowBearing")));
    }

    void bothPlacementsHoldEqualRooms()
    {
        Placements p;
        emit p.client.roomsReceived(roomsFull());
        emit p.client.roomReceived(roomFull());
        p.carry();
        QCOMPARE(compact(p.remote.rooms()), compact(p.local.rooms()));
        QCOMPARE(compact(p.remote.room(kRoom)), compact(p.local.room(kRoom)));

        emit p.client.roomDeltaReceived(roomDelta());
        emit p.client.roomsDeltaReceived(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("roomsDelta")},
            {QStringLiteral("change"),
             QJsonArray{summary(kRoom, QStringLiteral("usb"), 14200000, 2)}},
            {QStringLiteral("remove"), QJsonArray{kOtherRoom}},
            {QStringLiteral("add"),
             QJsonArray{summary(QStringLiteral("am-3885000"), QStringLiteral("am"), 3885000, 1)}}});
        p.carry();
        QCOMPARE(compact(p.remote.rooms()), compact(p.local.rooms()));
        QCOMPARE(compact(p.remote.room(kRoom)), compact(p.local.room(kRoom)));
    }

    // R-DV-12: the exact mode in a member, a talker and the band list's
    // stations reaches a window, changes there, and goes when it is not sent.
    void theExactModeReachesAWindow()
    {
        const QString key = QStringLiteral("voice");
        Placements p;
        QJsonObject talker{{QStringLiteral("ref"), QStringLiteral("a/1")},
                           {QStringLiteral("callsign"), QStringLiteral("W1AW")},
                           {key, QStringLiteral("NORAV2")}};
        QJsonObject open = turn(11, 900, QJsonValue::Null, QJsonArray{});
        open.insert(QStringLiteral("talkers"), QJsonArray{talker});
        QJsonObject row = member(QStringLiteral("a/1"), QStringLiteral("W1AW"), reading(-73.5, 1000));
        row.insert(key, QStringLiteral("NORAV2"));
        QJsonObject full = roomFull();
        full.insert(QStringLiteral("members"), QJsonArray{row});
        full.insert(QStringLiteral("now"), QJsonArray{open});
        QJsonObject rooms = roomsFull();
        QJsonObject listed = summary(kRoom, QStringLiteral("usb"), 14200000, 1);
        listed.insert(QStringLiteral("stations"), QJsonArray{talker});
        rooms.insert(QStringLiteral("rooms"), QJsonArray{listed});
        emit p.client.roomsReceived(rooms);
        emit p.client.roomReceived(full);
        p.carry();
        const auto memberVoice = [&p, &key] {
            return p.remote.room(kRoom).value(QStringLiteral("members")).toArray().first().toObject().value(key);
        };
        QCOMPARE(memberVoice().toString(), QStringLiteral("NORAV2"));
        QCOMPARE(p.remote.room(kRoom).value(QStringLiteral("now")).toArray().first().toObject()
                     .value(QStringLiteral("talkers")).toArray().first().toObject().value(key).toString(),
                 QStringLiteral("NORAV2"));
        QCOMPARE(p.remote.rooms().first().toObject().value(QStringLiteral("stations")).toArray().first()
                     .toObject().value(key).toString(),
                 QStringLiteral("NORAV2"));

        row.insert(key, QStringLiteral("RADEV2"));
        emit p.client.roomDeltaReceived(QJsonObject{{QStringLiteral("room"), kRoom},
                                                    {QStringLiteral("members"), QJsonArray{row}}});
        p.carry();
        QCOMPARE(memberVoice().toString(), QStringLiteral("RADEV2"));
        row.remove(key);
        emit p.client.roomDeltaReceived(QJsonObject{{QStringLiteral("room"), kRoom},
                                                    {QStringLiteral("members"), QJsonArray{row}}});
        p.carry();
        QVERIFY(memberVoice().isUndefined());
        QCOMPARE(compact(p.remote.room(kRoom)), compact(p.local.room(kRoom)));
    }

    void roomsAndRoomReadAsTheDesignSays()
    {
        Placements p;
        emit p.client.roomsReceived(roomsFull());
        emit p.client.roomReceived(roomFull());
        p.carry();
        // The band list by center frequency.
        const QJsonArray rooms = p.remote.rooms();
        QCOMPARE(rooms.size(), 2);
        QCOMPARE(rooms.at(0).toObject().value(QStringLiteral("id")).toString(), kOtherRoom);
        QCOMPARE(rooms.at(1).toObject().value(QStringLiteral("id")).toString(), kRoom);
        QVERIFY(!rooms.at(0).toObject().contains(QStringLiteral("record")));

        const QJsonObject room = p.remote.room(kRoom);
        QCOMPARE(room.value(QStringLiteral("family")).toString(), QStringLiteral("usb"));
        QCOMPARE(room.value(QStringLiteral("hz")).toInteger(), 14200000);
        QCOMPARE(refsOf(room), (QStringList{QStringLiteral("a/1"), QStringLiteral("b/0")}));
        const QJsonArray now = room.value(QStringLiteral("now")).toArray();
        QCOMPARE(now.size(), 1);
        // A turn's names by count, highest first.
        const QJsonArray names = now.at(0).toObject().value(QStringLiteral("names")).toArray();
        QCOMPARE(names.at(0).toObject().value(QStringLiteral("name")).toString(),
                 QStringLiteral("K1ABC"));
        QCOMPARE(names.at(1).toObject().value(QStringLiteral("name")).toString(),
                 QStringLiteral("W1AW"));
        // Ended turns newest first; messages oldest first.
        const QJsonArray earlier = room.value(QStringLiteral("earlier")).toArray();
        QCOMPARE(earlier.at(0).toObject().value(QStringLiteral("id")).toInteger(), 10);
        QCOMPARE(earlier.at(1).toObject().value(QStringLiteral("id")).toInteger(), 9);
        const QJsonArray messages = room.value(QStringLiteral("messages")).toArray();
        QCOMPARE(messages.at(0).toObject().value(QStringLiteral("id")).toInteger(), 20);
        QCOMPARE(messages.at(1).toObject().value(QStringLiteral("id")).toInteger(), 21);
    }

    void joiningOrderSurvivesAMemberLeaving()
    {
        Placements p;
        emit p.client.roomsReceived(roomsFull());
        emit p.client.roomReceived(roomFull());
        p.carry();
        emit p.client.roomDeltaReceived(roomDelta());
        p.carry();
        // b/0 stayed in its place; c/2 joined after it.
        QCOMPARE(refsOf(p.local.room(kRoom)),
                 (QStringList{QStringLiteral("b/0"), QStringLiteral("c/2")}));
        QCOMPARE(refsOf(p.remote.room(kRoom)), refsOf(p.local.room(kRoom)));
    }

    void aRoomKeepsItsLastFiftyMessages()
    {
        Placements p;
        emit p.client.roomsReceived(roomsFull());
        emit p.client.roomReceived(roomFull());
        QJsonArray many;
        for (int i = 0; i < 60; ++i) {
            many.append(message(100 + i, 2000 + i, QStringLiteral("W1AW"),
                                QStringLiteral("line %1").arg(i)));
        }
        emit p.client.roomDeltaReceived(
            QJsonObject{{QStringLiteral("room"), kRoom}, {QStringLiteral("messages"), many}});
        p.carry();
        const QJsonArray messages = p.local.room(kRoom).value(QStringLiteral("messages")).toArray();
        QCOMPARE(messages.size(), RoundtableModel::kRoomMessages);
        QCOMPARE(messages.first().toObject().value(QStringLiteral("id")).toInteger(), 110);
        QCOMPARE(compact(p.remote.room(kRoom)), compact(p.local.room(kRoom)));
    }

    void aClosedRoomLeavesBothViews()
    {
        Placements p;
        emit p.client.roomsReceived(roomsFull());
        emit p.client.roomReceived(roomFull());
        p.carry();
        QVERIFY(!p.remote.room(kRoom).isEmpty());
        QSignalSpy changed(&p.remote, &RoundtableModel::roomChanged);
        emit p.client.roomDeltaReceived(
            QJsonObject{{QStringLiteral("room"), kRoom}, {QStringLiteral("closed"), true}});
        p.carry();
        QVERIFY(p.local.room(kRoom).isEmpty());
        QVERIFY(p.remote.room(kRoom).isEmpty());
        QVERIFY(!changed.isEmpty());
        QCOMPARE(changed.last().at(0).toString(), kRoom);
    }

    void otherStreamsAreNotRoundtables()
    {
        RoundtableModel model;
        RecordBatch spots;
        spots.stream = QStringLiteral("spots");
        spots.reset = true;
        QVERIFY(!model.applyRecordBatch(spots));
        QCOMPARE(RoundtableModel::roomIdOfStream(QStringLiteral("roundtableRoom:usb-14200000")),
                 kRoom);
        QVERIFY(RoundtableModel::roomIdOfStream(QStringLiteral("roundtableRooms")).isEmpty());
    }

    void activeAndDetailFrequencyOwnersShareAndReleaseOnlyTheirOwnViews()
    {
        Placements p;
        const QString first = RoundtableModel::frequencyContextId(14212000, QStringLiteral("usb"));
        const QString second = RoundtableModel::frequencyContextId(14217000, QStringLiteral("usb"));
        QVERIFY(p.remote.setActiveFrequencyContext(14212000, QStringLiteral("usb")));
        QVERIFY(p.remote.readAt(14212000, QStringLiteral("usb")));
        QCOMPARE(p.link.calls.count(QStringLiteral("readAt 14212000 usb")), 1);
        QVERIFY(p.remote.readAt(14217000, QStringLiteral("usb")));
        QVERIFY(p.remote.wantedFrequencyContexts().contains(first));
        QVERIFY(p.remote.wantedFrequencyContexts().contains(second));
        QCOMPARE(p.link.calls.count(QStringLiteral("unreadAt 14212000 usb")), 0);
        QVERIFY(p.remote.setActiveFrequencyContext(14217000, QStringLiteral("usb")));
        QCOMPARE(p.link.calls.count(QStringLiteral("unreadAt 14212000 usb")), 1);
        QCOMPARE(p.link.calls.count(QStringLiteral("readAt 14217000 usb")), 1);
        p.remote.unreadRoom();
        QCOMPARE(p.remote.wantedFrequencyContexts(), QStringList{second});
        QCOMPARE(p.link.calls.count(QStringLiteral("unreadAt 14217000 usb")), 0);
        QVERIFY(p.remote.setActiveFrequencyContext(0, {}));
        QVERIFY(p.remote.wantedFrequencyContexts().isEmpty());
        QCOMPARE(p.link.calls.count(QStringLiteral("unreadAt 14217000 usb")), 1);
    }

    void refusedFrequencyReadCanRetryWithoutClearingANewerView()
    {
        Placements p;
        const QString first = RoundtableModel::frequencyContextId(14212000, QStringLiteral("usb"));
        const QString second = RoundtableModel::frequencyContextId(14217000, QStringLiteral("usb"));
        QVERIFY(p.remote.readAt(14212000, QStringLiteral("usb")));
        QCOMPARE(p.remote.readingRoomId(), first);
        p.remote.applyRefusal(QStringLiteral("readAt"), QStringLiteral("Close another frequency view."), first);
        QVERIFY(p.remote.readingRoomId().isEmpty());
        QVERIFY(p.remote.readAt(14212000, QStringLiteral("usb")));
        QCOMPARE(p.link.calls.count(QStringLiteral("readAt 14212000 usb")), 2);
        QVERIFY(p.remote.readAt(14217000, QStringLiteral("usb")));
        p.remote.applyRefusal(QStringLiteral("readAt"), QStringLiteral("Old request refused."), first);
        QCOMPARE(p.remote.readingRoomId(), second);
    }

    void aWindowsActionsGoToItsLink()
    {
        Placements p;
        p.remote.post(kRoom, QStringLiteral("hello"), QStringLiteral("c1"));
        p.remote.deleteMessage(QStringLiteral("21"));
        p.remote.nameTurn(QStringLiteral("11"), QStringLiteral("W1AW"));
        p.remote.report(QStringLiteral("message"), QStringLiteral("21"), QStringLiteral("spam"));
        p.remote.readRoom(kRoom);
        QCOMPARE(p.remote.readingRoomId(), kRoom);
        p.remote.unreadRoom();
        QVERIFY(p.remote.readingRoomId().isEmpty());
        p.remote.setHidden(true);
        p.remote.answerFirstRun(true);
        p.remote.mute(QStringLiteral("W1AW"));
        p.remote.unmute(QStringLiteral("W1AW"));
        p.remote.markMentionRead(1234);
        p.remote.requestWebLink();
        p.remote.deleteArchive(QStringLiteral("delete my archive"));
        QCOMPARE(p.link.calls,
                 (QStringList{QStringLiteral("post usb-14200000 hello c1"),
                              QStringLiteral("delete 21"), QStringLiteral("name 11 W1AW"),
                              QStringLiteral("report message 21 spam"),
                              QStringLiteral("read usb-14200000"),
                              QStringLiteral("unread usb-14200000"),
                              QStringLiteral("setHidden 1"), QStringLiteral("answerFirstRun 1"),
                              QStringLiteral("mute W1AW"), QStringLiteral("unmute W1AW"),
                              QStringLiteral("markMentionRead 1234"), QStringLiteral("webSignIn"),
                              QStringLiteral("deleteArchive delete my archive")}));
    }

    void aLinkThatCannotSendIsShown()
    {
        Placements p;
        p.link.answer = {false, IStationLink::roundtableUnavailableReason()};
        QSignalSpy posted(&p.remote, &RoundtableModel::postResult);
        QSignalSpy refused(&p.remote, &RoundtableModel::actionRefused);
        p.remote.post(kRoom, QStringLiteral("hello"), QStringLiteral("c1"));
        QCOMPARE(posted.size(), 1);
        QCOMPARE(posted.at(0).at(0).toString(), QStringLiteral("c1"));
        QCOMPARE(posted.at(0).at(1).toBool(), false);
        p.remote.readRoom(kRoom);
        QVERIFY(p.remote.readingRoomId().isEmpty());
        QCOMPARE(refused.size(), 1);
        QCOMPARE(refused.at(0).at(0).toString(), QStringLiteral("read"));
        const QString reason = refused.at(0).at(1).toString();
        QVERIFY2(OperatorWording::isPlain(reason), qPrintable(reason));

        // A refusal the Core sent back clears the room being read.
        p.link.answer = {true, QString()};
        p.remote.readRoom(kRoom);
        QCOMPARE(p.remote.readingRoomId(), kRoom);
        p.remote.applyRefusal(QStringLiteral("read"),
                              QStringLiteral("Roundtable has no room there right now."));
        QVERIFY(p.remote.readingRoomId().isEmpty());
    }

    void aModelWithNoPlacementRefusesPlainly()
    {
        RoundtableModel model;
        QSignalSpy posted(&model, &RoundtableModel::postResult);
        QSignalSpy refused(&model, &RoundtableModel::actionRefused);
        model.post(kRoom, QStringLiteral("hello"), QStringLiteral("c1"));
        model.mute(QStringLiteral("W1AW"));
        QCOMPARE(posted.size(), 1);
        QCOMPARE(posted.at(0).at(1).toBool(), false);
        QCOMPARE(refused.size(), 1);
        QVERIFY(OperatorWording::isPlain(posted.at(0).at(2).toString()));
        QVERIFY(OperatorWording::isPlain(refused.at(0).at(1).toString()));
    }

    void theWindowReadsTheCoresRoundtableObject()
    {
        Placements p;
        QSignalSpy firstRun(&p.remote, &RoundtableModel::firstRunChanged);
        QSignalSpy mentions(&p.remote, &RoundtableModel::mentionsChanged);
        QSignalSpy slices(&p.remote, &RoundtableModel::sliceRoomsChanged);
        QVERIFY(p.windowState.applyStationValue("firstRunAnswered", true));
        QVERIFY(p.windowState.applyStationValue("mentionCounts",
                                                QStringLiteral("{\"usb-14200000\":2}")));
        QVERIFY(p.windowState.applyStationValue("sliceRooms",
                                                QStringLiteral("{\"0\":\"usb-14200000\"}")));
        QVERIFY(p.remote.firstRunAnswered());
        QCOMPARE(p.remote.mentionCount(kRoom), 2);
        QCOMPARE(p.remote.sliceRoomId(0), kRoom);
        QCOMPARE(firstRun.size(), 1);
        QCOMPARE(mentions.size(), 1);
        QCOMPARE(slices.size(), 1);
        QVERIFY(!p.windowState.applyStationValue("notAProperty", 1));
        p.windowState.clearStationValues();
        QVERIFY(!p.remote.firstRunAnswered());
        QCOMPARE(p.remote.mentionCount(kRoom), 0);
    }

    // Wire spec 5.4.6: a turn that leaves the 30-minute earlier window is
    // not announced; each placement drops it itself, on its own timer.
    void earlierTurnsAreTheLastThirtyMinutes()
    {
        constexpr qint64 kMinute = 60LL * 1000LL;
        qint64 now = 100LL * kMinute;
        RoundtableModel::setClockForTest([&now] { return now; });

        QJsonObject full = roomFull();
        full.insert(QStringLiteral("now"), QJsonArray{});
        full.insert(QStringLiteral("earlier"),
                    QJsonArray{turn(1, 60LL * kMinute, 65LL * kMinute, QJsonArray{}),
                               turn(2, 70LL * kMinute, 75LL * kMinute, QJsonArray{}),
                               turn(3, 90LL * kMinute, 95LL * kMinute, QJsonArray{})});
        Placements p;
        emit p.client.roomReceived(full);
        p.carry();
        const auto earlierIds = [](const QJsonObject& room) {
            QList<qint64> ids;
            for (const QJsonValue& t : room.value(QStringLiteral("earlier")).toArray()) {
                ids.append(t.toObject().value(QStringLiteral("id")).toInteger());
            }
            return ids;
        };
        // Turn 1 ended 35 minutes ago: dropped on arrival.
        QCOMPARE(earlierIds(p.local.room(kRoom)), (QList<qint64>{3, 2}));
        QCOMPARE(earlierIds(p.remote.room(kRoom)), (QList<qint64>{3, 2}));

        // Turn 2 leaves the window: room() stops showing it at once, and
        // the prune drops it and tells the screens.
        now = 105LL * kMinute + 1;
        QCOMPARE(earlierIds(p.local.room(kRoom)), (QList<qint64>{3}));
        QSignalSpy changed(&p.local, &RoundtableModel::roomChanged);
        p.local.pruneEarlierTurns();
        QCOMPARE(changed.size(), 1);
        QCOMPARE(changed.at(0).at(0).toString(), kRoom);
        p.local.pruneEarlierTurns();
        QCOMPARE(changed.size(), 1); // nothing more to drop
        QCOMPARE(earlierIds(p.remote.room(kRoom)), (QList<qint64>{3}));

        // The timer does it unasked once the last one ages out: half a
        // second before turn 3 leaves, on a clock that runs.
        QElapsedTimer running;
        running.start();
        const qint64 base = 125LL * kMinute - 500;
        RoundtableModel::setClockForTest([&running, base] { return base + running.elapsed(); });
        p.local.pruneEarlierTurns(); // reschedules from the running clock
        changed.clear();
        QVERIFY(!earlierIds(p.local.room(kRoom)).isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(changed.size() >= 1, 4000);
        QVERIFY(earlierIds(p.local.room(kRoom)).isEmpty());
        QVERIFY(earlierIds(p.remote.room(kRoom)).isEmpty());
        RoundtableModel::setClockForTest([] { return qint64(2000); });
    }

    void recentNamesAreTheLastDayOnThatFrequency()
    {
        // Design 8.6: names are picked from those used on that frequency
        // in the last 24 hours.
        constexpr qint64 kMinute = 60LL * 1000LL;
        constexpr qint64 kHour = 60LL * kMinute;
        qint64 now = 30LL * kHour;
        RoundtableModel::setClockForTest([&now] { return now; });

        const auto talked = [](qint64 id, qint64 start, const QJsonValue& end, const QString& callsign,
                               const QJsonArray& names) {
            QJsonObject t = turn(id, start, end, names);
            t.insert(QStringLiteral("talkers"),
                     QJsonArray{QJsonObject{{QStringLiteral("ref"), QJsonValue::Null},
                                            {QStringLiteral("callsign"), callsign},
                                            {QStringLiteral("nth"), 1}}});
            return t;
        };
        QJsonObject full = roomFull();
        full.insert(QStringLiteral("now"), QJsonArray{});
        // K4ABC/P talked 10 minutes ago; an unknown turn 5 minutes ago was
        // named W4XYZ by two and k9awy by one.
        full.insert(QStringLiteral("earlier"),
                    QJsonArray{talked(1, now - 12 * kMinute, now - 10 * kMinute, QStringLiteral("K4ABC/P"),
                                      QJsonArray{}),
                               turn(2, now - 6 * kMinute, now - 5 * kMinute,
                                    QJsonArray{name(QStringLiteral("W4XYZ"), 2),
                                               name(QStringLiteral("k9awy"), 1)})});
        Placements p;
        emit p.client.roomReceived(full);
        p.carry();
        const QStringList firstSeen{QStringLiteral("K9AWY"), QStringLiteral("W4XYZ"),
                                    QStringLiteral("K4ABC/P")};
        QCOMPARE(p.local.recentNames(kRoom), firstSeen);
        QCOMPARE(p.remote.recentNames(kRoom), firstSeen);
        QVERIFY(p.local.recentNames(kOtherRoom).isEmpty());

        // Two hours on, the earlier turns are gone from the room; their
        // names are not. W1AW talks now: used now, so first. A name
        // given as the base callsign of one already listed replaces it.
        now += 2 * kHour;
        p.local.pruneEarlierTurns();
        p.carry();
        QVERIFY(p.local.room(kRoom).value(QStringLiteral("earlier")).toArray().isEmpty());
        emit p.client.roomDeltaReceived(QJsonObject{
            {QStringLiteral("room"), kRoom},
            {QStringLiteral("turns"),
             QJsonArray{talked(3, now - kMinute, QJsonValue::Null, QStringLiteral("W1AW"),
                               QJsonArray{name(QStringLiteral("K4ABC"), 1)})}}});
        p.carry();
        const QStringList later{QStringLiteral("K4ABC"), QStringLiteral("W1AW"), QStringLiteral("K9AWY"),
                                QStringLiteral("W4XYZ")};
        QCOMPARE(p.local.recentNames(kRoom), later);
        QCOMPARE(p.remote.recentNames(kRoom), later);

        // The room closes and reopens on the same center: the same room
        // for this, so its names stay.
        emit p.client.roomDeltaReceived(
            QJsonObject{{QStringLiteral("room"), kRoom}, {QStringLiteral("closed"), true}});
        p.carry();
        QVERIFY(p.local.room(kRoom).isEmpty());
        QCOMPARE(p.local.recentNames(kRoom), later);
        QJsonObject reopened = roomFull();
        reopened.insert(QStringLiteral("now"), QJsonArray{});
        reopened.insert(QStringLiteral("earlier"), QJsonArray{});
        emit p.client.roomReceived(reopened);
        p.carry();
        QCOMPARE(p.local.recentNames(kRoom), later);

        // A day after each was last used, it leaves the list: the names of
        // turn 2 (ended at 30 h less 5 minutes) go first.
        now = 30LL * kHour - 5 * kMinute + RoundtableModel::kRecentNamesWindowMs + 1;
        QCOMPARE(p.local.recentNames(kRoom), (QStringList{QStringLiteral("K4ABC"), QStringLiteral("W1AW")}));
        now = 32LL * kHour + RoundtableModel::kRecentNamesWindowMs + 1;
        QVERIFY(p.local.recentNames(kRoom).isEmpty());
        QVERIFY(p.remote.recentNames(kRoom).isEmpty());
        RoundtableModel::setClockForTest([] { return qint64(2000); });
    }

    // ── The callsign this radio decoded ───────────────────────────

    void aDecodedCallsignGoesOnTheLiveUnknownTurn()
    {
        Decoding d;
        d.p.local.noteDecoderSignal(0, true);
        d.open(1);
        QCOMPARE(d.name(1), QStringLiteral("none"));
        QSignalSpy changed(&d.p.local, &RoundtableModel::roomChanged);
        d.decode("VA3WTB");
        QCOMPARE(changed.size(), 1);
        QCOMPARE(d.turn(1).value("decoded").toObject(),
                 (QJsonObject{{"callsign", "VA3WTB"}, {"mode", "PACE V1"}}));
        QCOMPARE(d.turn(1).value("kind").toString(), QStringLiteral("unknown"));
        QCOMPARE(d.turn(1).value("heard").toInt(), 3);  // the server's count is another field
        // The same name again changes nothing.
        d.decode("VA3WTB");
        QCOMPARE(changed.size(), 1);

        // The published record, and a window fed those records.
        const QString room = Decoding::room(7160000);
        const QHash<QString, QJsonObject> records = RoundtableModel::roomRecords(d.p.local.room(room));
        QCOMPARE(records.value("turn:1").value("decoded"), d.turn(1).value("decoded"));
        CoreStream stream(RoundtableModel::roomStreamName(room), RoundtableModel::kRoomCapacity);
        d.p.remote.applyRecordBatch(stream.subscribe());
        d.p.remote.applyRecordBatch(stream.sync(records));
        QCOMPARE(d.p.remote.room(room), d.p.local.room(room));
        // It is not a name somebody gave the turn.
        QVERIFY(d.p.local.recentNames(room).isEmpty());

        // Another over in the same turn, then its name.
        d.decode("");
        QCOMPARE(d.name(1), QStringLiteral("none"));
        QVERIFY(!d.turn(1).contains("decoded"));
        d.decode("K1ABC");
        QCOMPARE(d.name(1), QStringLiteral("K1ABC/PACE V1"));
        // So does a signal found again.
        d.p.local.noteDecoderSignal(0, false);
        QCOMPARE(d.name(1), QStringLiteral("K1ABC/PACE V1"));
        d.p.local.noteDecoderSignal(0, true);
        QCOMPARE(d.name(1), QStringLiteral("none"));

        // The turn is sent whole again, then its talker is known.
        d.decode("K1ABC");
        d.send(7160000);
        QCOMPARE(d.name(1), QStringLiteral("K1ABC/PACE V1"));
        QJsonObject known = d.live.first().toObject();
        known.insert("kind", "talking");
        known.insert("talkers", QJsonArray{QJsonObject{{"ref", "w"}, {"callsign", "W1AW"}}});
        emit d.p.client.roomDeltaReceived(QJsonObject{{"room", room}, {"turns", QJsonArray{known}}});
        QVERIFY(!d.turn(1).contains("decoded"));
        QCOMPARE(d.turn(1).value("kind").toString(), QStringLiteral("talking"));
        d.decode("K1ABC");
        QVERIFY(!d.turn(1).contains("decoded"));
    }

    void aNameReadBeforeTheTurnOpensGoesOnIt()
    {
        Decoding d;
        d.p.local.noteDecoderSignal(0, true);
        d.decode("VA3WTB");
        d.now += 1000;
        d.open(1);
        QCOMPARE(d.name(1), QStringLiteral("VA3WTB/PACE V1"));
        // The signal goes, the turn ends with its name, and the next turn is
        // somebody else's until its own over is read.
        d.p.local.noteDecoderSignal(0, false);
        d.end();
        d.now += 1000;
        d.open(2);
        QCOMPARE(d.name(1), QStringLiteral("VA3WTB/PACE V1"));
        QCOMPARE(d.name(2), QStringLiteral("none"));

        // Lost before any turn opened: the first one within 2 s has it.
        for (const auto& [late, named] : {std::pair{2000, true}, std::pair{2001, false}}) {
            Decoding other;
            other.p.local.noteDecoderSignal(0, true);
            other.decode("K1ABC");
            other.p.local.noteDecoderSignal(0, false);
            other.now += late;
            other.open(3);
            QCOMPARE(other.name(3), named ? QStringLiteral("K1ABC/PACE V1") : QStringLiteral("none"));
        }
    }

    // RADE V1 sends the callsign in the frame that ends the over.
    void aNameReadAfterTheTurnEndedGoesOnIt()
    {
        for (const auto& [late, named] : {std::pair{2000, true}, std::pair{4000, false}}) {
            Decoding d;
            d.tune(7160000, QStringLiteral("RADEV1"));
            d.p.local.noteDecoderSignal(0, true);
            d.open(1);
            d.now += 1000;
            d.p.local.noteDecoderSignal(0, false);
            d.now += 2000;
            d.end();
            d.now += late;
            d.decode("W5ABC", "RADE V1");
            QCOMPARE(d.name(1), named ? QStringLiteral("W5ABC/RADE V1") : QStringLiteral("none"));
        }
    }

    void anEndedTurnIsNamedOnlyByItsOwnOver()
    {
        // K1ABC's turn ended with its name; the next station is read before
        // the server opens a turn for it.
        Decoding d;
        d.signal(true);
        d.open(1);
        d.decode("K1ABC");
        d.now += 5000;
        d.signal(false);
        d.end();
        d.now += 300;
        d.signal(true);
        d.now += 500;
        d.decode("K2XYZ");
        QCOMPARE(d.name(1), QStringLiteral("K1ABC/PACE V1"));
        d.open(2);
        QCOMPARE(d.name(1), QStringLiteral("K1ABC/PACE V1"));
        QCOMPARE(d.name(2), QStringLiteral("K2XYZ/PACE V1"));

        // The ended turn had no name: still not the next station's.
        Decoding unnamed;
        unnamed.signal(true);
        unnamed.open(1);
        unnamed.now += 5000;
        unnamed.signal(false);
        unnamed.end();
        unnamed.signal(true);
        unnamed.now += 500;
        unnamed.decode("K2XYZ");
        QCOMPARE(unnamed.name(1), QStringLiteral("none"));

        // Nor one that began in the 3 s the server waits after the last reading.
        for (const auto& [before, named] : {std::pair{1000, false}, std::pair{2999, false}, std::pair{3000, true}}) {
            Decoding late;
            late.open(1);
            late.now += 5000;
            late.signal(true);
            late.now += before;
            late.end();
            late.now += 500;
            late.decode("K2XYZ");
            QCOMPARE(late.name(1), named ? QStringLiteral("K2XYZ/PACE V1") : QStringLiteral("none"));
        }
    }

    void aSignedInTalkerNeverNamesTheUnknownTurnItEnded()
    {
        {
            Decoding d;
            d.open(1);
            d.now += 1000;
            d.signal(true);
            d.now += 200;
            d.key(2, "W1AW");
            d.now += 1000;
            d.decode("W1AW");
            QCOMPARE(d.name(1), QStringLiteral("none"));
            QCOMPARE(d.name(2), QStringLiteral("none"));
        }
        // Read just before the server says who it is, its signal still there
        // or already gone.
        for (const bool gone : {false, true}) {
            Decoding d;
            d.open(1);
            d.now += 1000;
            d.signal(true);
            d.decode("W1AW");
            d.signal(!gone);
            if (!gone) { d.decode("W1AW"); }
            QCOMPARE(d.name(1), QStringLiteral("W1AW/PACE V1"));
            d.now += 200;
            d.key(2, "W1AW");
            QCOMPARE(d.name(1), QStringLiteral("none"));
            QCOMPARE(d.name(2), QStringLiteral("none"));
            d.decode("W1AW");
            QCOMPARE(d.name(1), QStringLiteral("none"));
        }
        // Another station's name stays on the turn that W1AW ended.
        Decoding other;
        other.signal(true);
        other.open(1);
        other.decode("K1ABC");
        other.now += 5000;
        other.signal(false);
        other.key(2, "W1AW");
        other.signal(true);
        other.decode("W1AW");
        QCOMPARE(other.name(1), QStringLiteral("K1ABC/PACE V1"));
    }

    void aSignedInTalkersOverNamesNoUnknownTurn()
    {
        {
            Decoding d;
            d.send(7160000);
            d.signal(true);
            d.key(1, "W1AW");
            d.decode("W1AW");
            d.now += 5000;
            d.end();
            d.signal(false);
            d.now += 1000;
            d.open(2);
            QCOMPARE(d.name(2), QStringLiteral("none"));
            // A new over starts clean.
            d.signal(true);
            d.decode("K1ABC");
            QCOMPARE(d.name(2), QStringLiteral("K1ABC/PACE V1"));
        }
        // W1AW in the slice's own room, an unknown turn in a neighbor.
        Decoding d;
        d.send(7160000);
        d.key(1, "W1AW");
        d.signal(true);
        d.decode("W1AW");
        d.live = {};
        d.ended = {};
        d.open(2, 7160800);
        QCOMPARE(d.name(2, 7160800), QStringLiteral("none"));
        d.decode("W1AW");
        QCOMPARE(d.name(2, 7160800), QStringLiteral("none"));
    }

    // The server holds a talking turn open 3 s after its talker unkeys.
    void aReplyRightAfterASignedInTalkerIsNamed()
    {
        for (const bool ours : {true, false}) {
            Decoding d;
            d.talkerIsYou(ours);
            d.key(1, ours ? "KG4VCF" : "W1AW");
            d.now += 5000;
            d.ending(true);
            d.now += 1000;
            d.signal(true);
            d.now += 500;
            d.decode("K2XYZ");
            d.now += 1500;
            d.end();
            d.open(2);
            QCOMPARE(d.name(2), QStringLiteral("K2XYZ/PACE V1"));
        }

        // W1AW's own callsign, read 1 s after he unkeys, from the over that
        // began while he was keyed or from one found again after.
        for (const bool foundAgain : {false, true}) {
            Decoding d;
            d.talkerIsYou(false);
            d.signal(true);
            d.key(1, "W1AW");
            d.now += 5000;
            d.ending(true);
            d.now += 500;
            if (foundAgain) {
                d.signal(false);
                d.signal(true);
            }
            d.now += 500;
            d.decode("W1AW");
            d.now += 2000;
            d.end();
            d.open(2);
            QCOMPARE(d.name(2), QStringLiteral("none"));
            d.decode("W1AW");
            QCOMPARE(d.name(2), QStringLiteral("none"));
        }
    }

    void ourOwnTurnNeverTakesAnOver()
    {
        // We answer before the decoder lets go of K2XYZ. The band list says
        // somebody talks before the room says it is us.
        Decoding d;
        d.talkerIsYou(true);
        d.signal(true);
        d.open(1);
        d.decode("K2XYZ");
        d.now += 5000;
        emit d.p.client.roomsReceived(QJsonObject{{"rooms", QJsonArray{QJsonObject{
            {"id", Decoding::room(7160000)}, {"family", "fdvu"}, {"hz", 7160000}, {"state", "talking"},
            {"start", 200}, {"members", 2}, {"talkers", QJsonArray{"KG4VCF"}}}}}});
        QCOMPARE(d.name(1), QStringLiteral("K2XYZ/PACE V1"));
        d.key(2, "KG4VCF");
        QCOMPARE(d.name(1), QStringLiteral("K2XYZ/PACE V1"));
        d.end();
        d.open(3);
        QCOMPARE(d.name(3), QStringLiteral("K2XYZ/PACE V1"));

        // Us and one other do not count; us and two others do, and so does a
        // double whose talkers are not told.
        const QJsonObject us{{"ref", "w"}, {"callsign", "KG4VCF"}, {"sourceRoom", Decoding::room(7160000)}};
        const QJsonObject one{{"ref", "x"}, {"callsign", "W1AW"}, {"sourceRoom", Decoding::room(7160000)}};
        const QJsonObject two{{"ref", "y"}, {"callsign", "N1MM"}, {"sourceRoom", Decoding::room(7160000)}};
        for (const auto& [talkers, named] : {std::pair{QJsonArray({us, one}), true},
                                             std::pair{QJsonArray({us, one, two}), false},
                                             std::pair{QJsonArray(), false}}) {
            Decoding doubled;
            doubled.talkerIsYou(true);
            doubled.key(1, "KG4VCF");
            QJsonObject turn = doubled.live.first().toObject();
            turn.insert("kind", "doubled");
            turn.insert("talkers", talkers);
            doubled.live = {turn};
            doubled.send(7160000);
            doubled.signal(true);
            doubled.decode("K2XYZ");
            doubled.end();
            doubled.open(2);
            QCOMPARE(doubled.name(2), named ? QStringLiteral("K2XYZ/PACE V1") : QStringLiteral("none"));
        }
    }

    void aTalkerWhoKeysAgainTakesTheOver()
    {
        // W1AW in the slice's own room, the unknown turn in a neighbor.
        Decoding d;
        d.talkerIsYou(false);
        d.key(1, "W1AW");
        const QJsonArray w1aw = d.live;
        d.ending(true);
        d.live = {};
        d.open(2, 7160800);
        d.signal(true);
        d.decode("K2XYZ");
        QCOMPARE(d.name(2, 7160800), QStringLiteral("K2XYZ/PACE V1"));
        d.live = w1aw;
        d.ending(false);
        QCOMPARE(d.name(2, 7160800), QStringLiteral("none"));
        d.ending(true);
        d.decode("K2XYZ");
        QCOMPARE(d.name(2, 7160800), QStringLiteral("none"));
    }

    void aLiveTurnLosesItsNameOnceTheSignalHasGone()
    {
        // The real 4.5 s timer: one turn still live, one that ended first.
        Decoding d;
        d.tuneAll({7160000, 7170000});
        for (const int slice : {0, 1}) {
            d.signal(true, slice);
            d.open(slice + 1, 7160000 + slice * 10000);
            d.decode(slice == 0 ? "K1ABC" : "K2XYZ", "PACE V1", slice);
            d.signal(false, slice);
        }
        QSignalSpy changed(&d.p.local, &RoundtableModel::roomChanged);
        d.now += 3000;
        d.end(7170000);
        QCOMPARE(d.name(1), QStringLiteral("K1ABC/PACE V1"));
        changed.clear();
        d.now += 1500;
        QTRY_COMPARE_WITH_TIMEOUT(d.name(1), QStringLiteral("none"), 20000);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(d.name(2, 7170000), QStringLiteral("K2XYZ/PACE V1"));
        // It does not come back with that over, only with a new one.
        d.decode("K1ABC");
        QCOMPARE(d.name(1), QStringLiteral("none"));
        d.signal(true);
        d.decode("K1ABC");
        QCOMPARE(d.name(1), QStringLiteral("K1ABC/PACE V1"));
    }

    void anotherSlicesSignalClearsTheNameOfOneThatWent()
    {
        for (const bool stillHeard : {true, false}) {
            Decoding d;
            d.tuneAll({7160000, 7160000});
            d.signal(true, 0);
            d.open(1);
            d.decode("K1ABC", "PACE V1", 0);
            if (!stillHeard) { d.signal(false, 0); }
            d.now += 500;
            d.signal(true, 1);
            QCOMPARE(d.name(1), stillHeard ? QStringLiteral("K1ABC/PACE V1") : QStringLiteral("none"));
            if (!stillHeard) {
                d.decode("K1ABC", "PACE V1", 0);  // read late: not given back
                QCOMPARE(d.name(1), QStringLiteral("none"));
            }
        }
    }

    void aNameOneSliceLosesComesFromTheOther()
    {
        for (const int retuned : {0, 1}) {
            Decoding d;
            d.tuneAll({7160000, 7160000});
            d.open(1);
            for (const int slice : {0, 1}) {
                d.signal(true, slice);
                d.decode("VA3WTB", "PACE V1", slice);
            }
            d.tuneAll({retuned == 0 ? 7180000 : 7160000, retuned == 1 ? 7180000 : 7160000});
            QCOMPARE(d.name(1), QStringLiteral("VA3WTB/PACE V1"));
        }
    }

    void aWallClockSetBackNamesNothingWrong()
    {
        for (const auto& [late, named] : {std::pair{2000, true}, std::pair{4000, false}}) {
            qint64 steady = 50'000;
            Decoding d;
            RoundtableModel::setSteadyClockForTest([&steady] { return steady; });
            d.signal(true);
            d.open(1);
            steady += 3000;
            d.signal(false);
            d.end();
            steady += late;
            d.now -= 3000;  // the wall clock is set back
            d.decode("W5ABC", "RADE V1");
            QCOMPARE(d.name(1), named ? QStringLiteral("W5ABC/RADE V1") : QStringLiteral("none"));
            // An over that began after the turn ended, however the clock reads.
            d.signal(true);
            d.decode("K1ABC");
            QCOMPARE(d.name(1), named ? QStringLiteral("W5ABC/RADE V1") : QStringLiteral("none"));
        }
    }

    void onlyTheSlicesOwnFrequencyIsNamed()
    {
        // 3 kHz away is another room.
        Decoding d;
        d.p.local.noteDecoderSignal(0, true);
        d.open(1, 7163000);
        d.decode("VA3WTB");
        QCOMPARE(d.name(1, 7163000), QStringLiteral("none"));

        // A retune of more than 1 kHz, another mode, or the slice gone, ends
        // the over: a live turn loses the name, an ended one keeps it.
        const auto named = [](Decoding& on) {
            on.p.local.noteDecoderSignal(0, true);
            on.open(1);
            on.decode("VA3WTB");
            on.end();
            on.open(2);
            on.decode("VA3WTB");
            return on.name(2) == QLatin1String("VA3WTB/PACE V1");
        };
        Decoding tuned;
        QVERIFY(named(tuned));
        tuned.tune(7161000);
        QCOMPARE(tuned.name(2), QStringLiteral("VA3WTB/PACE V1"));
        tuned.tune(7161001);
        QCOMPARE(tuned.name(2), QStringLiteral("none"));
        QCOMPARE(tuned.name(1), QStringLiteral("VA3WTB/PACE V1"));
        Decoding mode;
        QVERIFY(named(mode));
        mode.tune(7160000, QStringLiteral("NORAV2"));
        QCOMPARE(mode.name(2), QStringLiteral("none"));
        QCOMPARE(mode.name(1), QStringLiteral("VA3WTB/PACE V1"));
        Decoding gone;
        QVERIFY(named(gone));
        gone.p.local.setDecoderSlices({});
        QCOMPARE(gone.name(2), QStringLiteral("none"));
        QCOMPARE(gone.name(1), QStringLiteral("VA3WTB/PACE V1"));
        gone.decode("K1ABC");
        QCOMPARE(gone.name(2), QStringLiteral("none"));
    }

    // A slice's room whose view is not in reach: its summary has the name, as
    // has a turn in the slice's own room with its center past 1 kHz.
    void theSummaryOfTheSlicesRoomIsNamed()
    {
        Decoding d;
        const QString room = Decoding::room(7160000);
        const auto list = [&d, &room](const char* state, qint64 start) {
            const QJsonArray rooms{QJsonObject{
                {"id", room}, {"family", "fdvu"}, {"hz", 7160000}, {"state", state}, {"start", start},
                {"members", 2}, {"talkers", QJsonArray{}}}};
            emit d.p.client.roomsReceived(QJsonObject{{"rooms", rooms}});
            d.p.coreState.setRooms(rooms);  // as the Core's own bound state hears it
        };
        const auto summaryName = [&d] {
            return d.p.local.rooms().first().toObject().value("decoded").toObject().value("callsign").toString();
        };
        list("unknown", 100);
        d.tune(7161400);
        d.p.local.noteDecoderSignal(0, true);
        QSignalSpy changed(&d.p.local, &RoundtableModel::roomsChanged);
        d.decode("VA3WTB");
        QCOMPARE(changed.size(), 1);
        QCOMPARE(summaryName(), QStringLiteral("VA3WTB"));
        const QHash<QString, QJsonObject> records = RoundtableModel::roomsRecords(d.p.local.rooms());
        CoreStream stream(QString::fromLatin1(RoundtableModel::kRoomsStream), RoundtableModel::kRoomsCapacity);
        d.p.remote.applyRecordBatch(stream.subscribe());
        d.p.remote.applyRecordBatch(stream.sync(records));
        QCOMPARE(d.p.remote.rooms(), d.p.local.rooms());
        // The view opens: the same turn, the same name.
        d.open(1);
        QCOMPARE(d.name(1), QStringLiteral("VA3WTB/PACE V1"));
        d.p.local.noteDecoderSignal(0, false);
        d.end();
        list("quiet", 0);
        QVERIFY(!d.p.local.rooms().first().toObject().contains("decoded"));
        QCOMPARE(d.name(1), QStringLiteral("VA3WTB/PACE V1"));
        list("unknown", 200);
        QVERIFY(!d.p.local.rooms().first().toObject().contains("decoded"));
    }
};

QTEST_MAIN(TstRoundtableModel)
#include "tst_roundtable_model.moc"
