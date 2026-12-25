// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the station logbook over the link.
//
// logbook.exchange.v2 and .v1 on a Core, over the loopback: who may read and
// change the log, answers that come late, and how long the Core is held up.
#include "MultiDeviceHarness.h"

#include "core/LogbookStore.h"
#include "core/logbook/LogbookBackups.h"
#include "core/session/LogbookFacade.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QMutex>
#include <QSemaphore>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTcpServer>
#include <QTcpSocket>

#include <ctime>

namespace {

constexpr int kWaitMs = 30000;
const QString kRefused = QStringLiteral("Core logbook unavailable.");
const QHash<QByteArray, int> kLogbook{{"deviceAuth", 1}, {"sessionHolder", 1}, {"logbook", 2}};
const QStringList kSignInWords{QStringLiteral("zebra-marmalade"), QStringLiteral("invented-host")};

QJsonObject parsed(const QString& text) { return QJsonDocument::fromJson(text.toUtf8()).object(); }
QString written(const QJsonObject& json) { return QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)); }

LogEntry entry(int number)
{
    LogEntry contact;
    contact.call = QStringLiteral("K%1ABC").arg(number);
    contact.band = QStringLiteral("20m");
    contact.mode = QStringLiteral("SSB");
    contact.timeOn = QDateTime(QDate(2020, 1, 1), QTime(0, 0), QTimeZone::utc()).addSecs(number * 3600LL);
    return contact;
}
ContactChange add(int number)
{
    return {QUuid::createUuid(), LogAction::Add, 0,
            LogbookStore::fieldsIn(entry(number).toAdifRecord().toUtf8())};
}
ChangeSet setOf(const QVector<ContactChange>& changes)
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.changes = changes;
    return set;
}
QJsonObject contact(const QUuid& uid, const QString& action, qint64 base, const QMap<QString, QString>& fields)
{
    QJsonObject json;
    for (auto it = fields.cbegin(); it != fields.cend(); ++it) { json.insert(it.key(), it.value()); }
    return {{"uid", uid.toString(QUuid::WithoutBraces)}, {"action", action}, {"base", base}, {"fields", json}};
}
QJsonObject change(const QJsonArray& contacts)
{
    return {{"op", QUuid::createUuid().toString(QUuid::WithoutBraces)}, {"contacts", contacts}};
}
QJsonObject changeAdding(int number)
{
    const ContactChange added = add(number);
    return change({contact(added.uid, "add", 0, added.fields)});
}

// A Wavelog that takes every contact, on this computer. The path has an
// invented word, as an operator's address can.
class StandIn {
public:
    StandIn()
    {
        m_server.listen(QHostAddress::LocalHost);
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this] {
            QTcpSocket* const socket = m_server.nextPendingConnection();
            QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket, bytes = QByteArray()]() mutable {
                bytes += socket->readAll();
                const auto split = bytes.indexOf("\r\n\r\n");
                const auto at = bytes.toLower().indexOf("content-length: ");
                if (split < 0 || at < 0 || bytes.size() - split - 4 < bytes.mid(at + 16).split('\r').first().toInt()) { return; }
                requests.append(bytes);
                socket->write("HTTP/1.1 201 Created\r\nConnection: close\r\n\r\n{\"status\":\"created\",\"adif_count\":1,\"adif_errors\":0}");
                socket->disconnectFromHost();
            });
        });
    }
    QString address() const
    {
        return QStringLiteral("http://127.0.0.1:%1/%2/").arg(m_server.serverPort()).arg(kSignInWords.at(1));
    }
    QList<QByteArray> requests;

private:
    QTcpServer m_server;
};

// A version 1 message that carries these contacts.
QString olderBatch(const QList<int>& numbers)
{
    QJsonArray rows;
    for (const int number : numbers) {
        rows.append(QJsonObject{{"id", QString::number(rows.size() + 1)}, {"live", true},
                                {"adif", QString::fromLatin1(entry(number).toAdifRecord().toUtf8().toBase64())}});
    }
    return written({{"book", ""}, {"after", "0"}, {"rows", rows}});
}

// What the program logs, from every thread.
class LogCapture {
public:
    struct Line {
        QtMsgType type;
        QString text;
    };
    LogCapture()
    {
        s_lines.clear();
        s_previous = qInstallMessageHandler([](QtMsgType type, const QMessageLogContext& context, const QString& text) {
            {
                const QMutexLocker lock(&s_mutex);
                s_lines.append({type, text});
            }
            s_previous(type, context, text);
        });
    }
    ~LogCapture() { qInstallMessageHandler(s_previous); }
    // Above debug level.
    QStringList about(const QString& word) const
    {
        const QMutexLocker lock(&s_mutex);
        QStringList out;
        for (const Line& line : std::as_const(s_lines)) {
            if (line.type != QtDebugMsg && line.text.contains(word)) { out.append(line.text); }
        }
        return out;
    }
    void clear()
    {
        const QMutexLocker lock(&s_mutex);
        s_lines.clear();
    }
    QString all() const
    {
        const QMutexLocker lock(&s_mutex);
        QString out;
        for (const Line& line : std::as_const(s_lines)) { out += line.text + '\n'; }
        return out;
    }

private:
    static inline QMutex s_mutex;
    static inline QList<Line> s_lines;
    static inline QtMessageHandler s_previous = nullptr;
};

// Holds the log's thread until it is let go.
class LogHeld {
public:
    explicit LogHeld(LogbookWorker* worker)
    {
        worker->ask<int>(worker, [state = m_state](LogbookStore&) {
            state->reached.release();
            state->go.tryAcquire(1, 2 * kWaitMs);
            return 0;
        }, [](int) {});
        m_ok = m_state->reached.tryAcquire(1, kWaitMs);
    }
    ~LogHeld() { letGo(); }
    void letGo() { m_state->go.release(); }
    bool ok() const { return m_ok; }

private:
    struct State {
        QSemaphore reached, go;
    };
    std::shared_ptr<State> m_state = std::make_shared<State>();
    bool m_ok = false;
};

// The longest any one event took on this thread, by the clock and in the
// processor time it used. A busy computer does not count in the second.
class TimedApplication : public QApplication {
public:
    using QApplication::QApplication;
    bool notify(QObject* receiver, QEvent* event) override
    {
        // This is called on every thread, the log's too, which may wait.
        if (QThread::currentThread() != thread() || m_inside || !m_timing) {
            return QApplication::notify(receiver, event);
        }
        m_inside = true;
        const double before = used();
        const QByteArray what = QByteArray(receiver->metaObject()->className()) + ' ' + QByteArray::number(int(event->type()));
        QElapsedTimer clock;
        clock.start();
        const bool result = QApplication::notify(receiver, event);
        m_longest.usedMs = std::max(m_longest.usedMs, used() - before);
        const double taken = clock.nsecsElapsed() / 1e6;
        if (taken > m_longest.takenMs) {
            m_longest.takenMs = taken;
            m_longest.what = what;
        }
        m_inside = false;
        return result;
    }
    struct Longest {
        double usedMs = 0;  // Processor time.
        double takenMs = 0; // By the clock, waiting included.
        QByteArray what;    // Who the event that took it was for, and its type.
    };
    void start() { m_longest = {}; m_timing = true; }
    Longest stop() { m_timing = false; return m_longest; }

private:
    static double used()
    {
#ifdef Q_OS_WIN
        return double(QDeadlineTimer::current(Qt::PreciseTimer).deadlineNSecs()) / 1e6;
#else
        timespec at{};
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &at);
        return at.tv_sec * 1e3 + at.tv_nsec / 1e6;
#endif
    }
    bool m_timing = false;
    bool m_inside = false;
    Longest m_longest;
};

// A Core with a log.
struct Bench {
    QTemporaryDir dir;
    LogbookService logbook{{dir.filePath("station-logbook.sqlite"), dir.filePath("backups"), dir.path()},
                           [] { return QDateTime::currentDateTime(); }};
    Core core;

    explicit Bench(bool withLog = true, bool withToken = false) : core(withToken)
    {
        if (withLog) { core.model->setLogbookService(&logbook); }
    }

    WavelogSync* uploadTo(const StandIn& service)
    {
        auto* sync = new WavelogSync([] { return std::optional<WavelogRadio>(); }, core.model.get());
        sync->uploads()->setLogbook(&logbook);
        sync->configure(service.address(), QStringLiteral("Desktop"), kSignInWords.at(0), false);
        sync->uploads()->enableServiceStation(7);
        return sync;
    }

    template<typename R> R inLog(std::function<R(LogbookStore&)> work)
    {
        std::optional<R> out;
        logbook.worker()->ask<R>(&logbook, std::move(work),
                                 [&](const R& result) { out = result; });
        if (!QTest::qWaitFor([&] { return out.has_value(); }, kWaitMs)) { qFatal("the log did not answer"); }
        return *out;
    }
    QString book() { return inLog<QString>([](LogbookStore& store) { return store.book(); }); }
    qint64 head() { return inLog<qint64>([](LogbookStore& store) { return store.headSeq(); }); }
    qint64 contacts() { return inLog<qint64>([](LogbookStore& store) { return store.counts({}).contacts; }); }
    void fill(int first, int count)
    {
        QVERIFY(inLog<bool>([=](LogbookStore& store) {
            for (int next = first; next < first + count; next += LogbookStore::kBatch) {
                QVector<ContactChange> some;
                for (int i = next; i < std::min(first + count, next + LogbookStore::kBatch); ++i) { some.append(add(i)); }
                if (store.apply(setOf(some)).status != ApplyResult::Status::Applied) { return false; }
            }
            return true;
        }));
    }
    QJsonObject exchange(const QJsonArray& changes = {}, qint64 after = 0)
    {
        return {{"v", 2}, {"type", "exchange"}, {"book", book()}, {"after", after}, {"changes", changes}};
    }
    QJsonObject ask(LoopbackTransport* app, const QJsonObject& request)
    {
        return batchIn(core.invoke(app, "logbook.exchange.v2", {utf8("batch", written(request))}));
    }
    static QJsonObject batchIn(const QJsonObject& result)
    {
        return parsed(result.value("values")[0]["value"].toString());
    }
};

QJsonObject stateOn(const LoopbackTransport* app)
{
    return parsed(latest(app->received(), QStringLiteral("logbook"), QStringLiteral("json")).toString());
}
// Every message about the log that reached `app`. The list of paired devices,
// which has their ids for whoever manages them, is another matter.
QList<QByteArray> ofLogbook(const LoopbackTransport* app)
{
    QList<QByteArray> out;
    for (const QByteArray& wire : app->received()) {
        if (wire.contains("logbook") && !wire.contains("StationDevicesFacade")) { out.append(wire); }
    }
    return out;
}
int answersTo(const LoopbackTransport* app, quint32 id)
{
    int count = 0;
    for (const QJsonObject& result : ofType(app->received(), QStringLiteral("command.result"))) {
        count += result.value("id").toInteger() == id;
    }
    return count;
}
void sendInvoke(LoopbackTransport* app, const QByteArray& verb, quint32 id, const QString& batch)
{
    app->sendText(SessionMessages::encode(SessionMessages::commandInvoke(verb, id, {utf8("batch", batch)})));
}
// Refused, and the answer has the refusal's words and nothing else.
bool saysNothing(const QJsonObject& result)
{
    return !result.isEmpty() && !result.value("accepted").toBool(true) && result.value("reason").toString() == kRefused
        && result.value("values").toArray().isEmpty() && result.value("affected").toArray().isEmpty();
}
bool offered(const LoopbackTransport* app)
{
    if (capability(app->received(), QStringLiteral("logbookVersion")).has_value()) { return true; }
    for (const QByteArray& wire : app->received()) {
        if (wire.contains("LogbookFacade")) { return true; }
    }
    return everSaw(app, QStringLiteral("logbook"));
}

} // namespace

class TestLogbookLink : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    // Each condition missing in turn. Every request would add a contact.
    void onlyAPairedDeviceThatDeclaredItIsAnswered()
    {
        Bench bench(true, true);
        Core& core = bench.core;
        bench.fill(1, 3);
        const QString request = written(bench.exchange({changeAdding(100)}));
        const QString older = written({{"book", ""}, {"after", "0"}, {"rows", QJsonArray{QJsonObject{
            {"id", "1"}, {"live", true}, {"adif", QString::fromLatin1(entry(101).toAdifRecord().toUtf8().toBase64())}}}}});
        const auto untouched = [&] { return bench.head() == 3 && bench.contacts() == 3; };

        // Signed in with the Core's token, not paired.
        LoopbackTransport* token = core.tokenSignIn({{"logbook", 2}});
        QVERIFY(admitted(token));
        QVERIFY(!offered(token));
        QVERIFY(saysNothing(core.invoke(token, "logbook.exchange.v2", {utf8("batch", request)})));
        QVERIFY(saysNothing(core.invoke(token, "logbook.exchange.v1", {utf8("batch", older)})));
        QVERIFY(untouched());

        // Not signed in at all.
        LoopbackTransport* stranger = core.open();
        sendInvoke(stranger, "logbook.exchange.v2", 700, request);
        sendInvoke(stranger, "logbook.exchange.v1", 701, older);
        QTest::qWait(200);
        QVERIFY(!offered(stranger));
        for (const QJsonObject& result : ofType(stranger->received(), QStringLiteral("command.result"))) {
            QVERIFY(saysNothing(result));
        }
        QVERIFY(untouched());

        // Paired, without the feature, with another version of it, and with an
        // older minor.
        struct Peer {
            QHash<QByteArray, int> features;
            quint16 minor;
        };
        for (const Peer& peer : {Peer{kHolder, kSessionProtocolMinor},
                                 Peer{{{"deviceAuth", 1}, {"sessionHolder", 1}, {"logbook", 1}}, kSessionProtocolMinor},
                                 Peer{kLogbook, 10}}) {
            Device device;
            core.pair(device);
            LoopbackTransport* app = core.signIn(device, peer.features, peer.minor);
            QVERIFY(admitted(app));
            QVERIFY(saysNothing(core.invoke(app, "logbook.exchange.v2", {utf8("batch", request)})));
            QVERIFY(!offered(app));
            QVERIFY(untouched());
            QVERIFY(core.server->deviceStore()->remove(device.record().id)); // Makes room for the next.
        }

        // Paired and declared, with arguments that are not one text `batch`.
        Device device;
        core.pair(device);
        LoopbackTransport* app = core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        QCOMPARE(capability(app->received(), QStringLiteral("logbookVersion")), 2);
        MirrorUpdate second = utf8("batch", request);
        second.ordinal = 1;
        for (const QList<MirrorUpdate>& arguments :
             {QList<MirrorUpdate>{}, {utf8("batch", request), second}, {second}, {utf8("text", request)},
              {int64("batch", 1)}}) {
            QVERIFY(saysNothing(core.invoke(app, "logbook.exchange.v2", arguments)));
            QVERIFY(saysNothing(core.invoke(app, "logbook.exchange.v1", arguments)));
        }
        QVERIFY(untouched());

        // Nothing is missing.
        const QJsonObject reply = bench.ask(app, parsed(request));
        QCOMPARE(reply.value("results")[0]["status"].toString(), "applied");
        QCOMPARE(bench.contacts(), 4);
    }

    void aDeviceThatWaitsForAPlaceIsNotAnswered()
    {
        Bench bench;
        std::vector<std::unique_ptr<Device>> devices;
        LoopbackTransport* last = nullptr;
        for (int i = 0; i < 5; ++i) {
            devices.push_back(std::make_unique<Device>(QStringLiteral("Phone %1").arg(i), QStringLiteral("phone")));
            bench.core.pair(*devices.back());
            last = bench.core.signIn(*devices.back(), kLogbook);
        }
        verifyHeld(last);
        sendInvoke(last, "logbook.exchange.v2", 700, written(bench.exchange({changeAdding(1)})));
        QTest::qWait(200);
        QVERIFY(!offered(last));
        for (const QJsonObject& result : ofType(last->received(), QStringLiteral("command.result"))) {
            QVERIFY(saysNothing(result));
        }
        QCOMPARE(bench.head(), 0);
    }

    void aCoreWithoutALogOffersNone()
    {
        Bench bench(false);
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        QVERIFY(!offered(app));
        const QString request = written(bench.exchange({changeAdding(1)}));
        QVERIFY(saysNothing(bench.core.invoke(app, "logbook.exchange.v2", {utf8("batch", request)})));
        QVERIFY(saysNothing(bench.core.invoke(app, "logbook.exchange.v1", {utf8("batch", "{}")})));
        QCOMPARE(bench.head(), 0);
    }

    // The Core goes on while the log is busy, and the same command sent again
    // meanwhile is one command.
    void theAnswerComesWhenTheLogHasIt()
    {
        Bench bench;
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        const QString request = written(bench.exchange({changeAdding(1)}));
        LogHeld held(bench.logbook.worker());
        QVERIFY(held.ok());
        for (int i = 0; i < 3; ++i) { sendInvoke(app, "logbook.exchange.v2", 900, request); }
        sendInvoke(app, "logbook.exchange.v1", 901, written({{"book", ""}, {"after", "0"}, {"rows", QJsonArray()}}));
        sendInvoke(app, "logbook.exchange.v1", 901, written({{"book", ""}, {"after", "0"}, {"rows", QJsonArray()}}));
        // Another device comes in while the log is held.
        Device other(QStringLiteral("iPad"), QStringLiteral("tablet"));
        bench.core.pair(other);
        QVERIFY(admitted(bench.core.signIn(other, kLogbook)));
        QCOMPARE(answersTo(app, 900) + answersTo(app, 901), 0);
        held.letGo();
        QTRY_COMPARE_WITH_TIMEOUT(answersTo(app, 901), 1, kWaitMs);
        bench.head(); // Everything asked before this is done.
        QTest::qWait(100);
        QCOMPARE(answersTo(app, 900), 1);
        QCOMPARE(answersTo(app, 901), 1);
        QCOMPARE(bench.contacts(), 1);
        // Answered, the number is free again.
        sendInvoke(app, "logbook.exchange.v2", 900, request);
        QTRY_COMPARE_WITH_TIMEOUT(answersTo(app, 900), 2, kWaitMs);
        QCOMPARE(bench.contacts(), 1);
    }

    // The change is kept. The answer goes to nobody, and above all not to the
    // session that took its place.
    void aSessionThatEndedGetsNoAnswer()
    {
        Bench bench;
        Device device;
        bench.core.pair(device);
        const QJsonObject request = bench.exchange({changeAdding(1)});
        LoopbackTransport* first = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(first));
        LogHeld held(bench.logbook.worker());
        QVERIFY(held.ok());
        sendInvoke(first, "logbook.exchange.v2", 900, written(request));
        LoopbackTransport* second = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(second));
        endOf(first);
        held.letGo();
        QCOMPARE(bench.head(), 1);
        QTest::qWait(100);
        QCOMPARE(answersTo(first, 900), 0);
        QCOMPARE(answersTo(second, 900), 0);
        QCOMPARE(bench.ask(second, request).value("results")[0]["status"].toString(), "already");
        QCOMPARE(bench.contacts(), 1);

        // A device that is removed while it waits.
        LogHeld again(bench.logbook.worker());
        QVERIFY(again.ok());
        // What it still waits for is not done.
        QJsonObject unwanted = request;
        unwanted.insert("changes", QJsonArray{changeAdding(2)});
        sendInvoke(second, "logbook.exchange.v2", 901, written(unwanted));
        sendInvoke(second, "logbook.exchange.v1", 902, olderBatch({3}));
        QTest::qWait(50);
        QVERIFY(bench.core.server->deviceStore()->remove(device.record().id));
        again.letGo();
        QCOMPARE(bench.contacts(), 1);
        QTest::qWait(100);
        QCOMPARE(answersTo(second, 901) + answersTo(second, 902), 0);

        // The whole Core.
        LogHeld last(bench.logbook.worker());
        QVERIFY(last.ok());
        Device other(QStringLiteral("iPad"), QStringLiteral("tablet"));
        bench.core.pair(other);
        LoopbackTransport* app = bench.core.signIn(other, kLogbook);
        sendInvoke(app, "logbook.exchange.v2", 902, written(request));
        QTest::qWait(50);
        bench.core.server.reset();
        last.letGo();
        QTest::qWait(100);
        QCOMPARE(answersTo(app, 902), 0);
    }

    // The history has the name of the pairing, whatever the message says, and
    // the other device learns of the change without asking.
    void aChangeReachesTheOtherDevice()
    {
        Bench bench;
        Core& core = bench.core;
        Device a(QStringLiteral("Bench phone"), QStringLiteral("phone"));
        Device b(QStringLiteral("Bench tablet"), QStringLiteral("tablet"));
        const QString idOfA = a.id();
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a, kLogbook);
        LoopbackTransport* appB = core.signIn(b, kLogbook);
        QVERIFY(admitted(appA) && admitted(appB));
        const QString book = bench.book();
        QTRY_COMPARE_WITH_TIMEOUT(stateOn(appB).value("book").toString(), book, kWaitMs);
        QCOMPARE(stateOn(appB).keys(), QStringList({"backup", "book", "contacts", "head", "questions", "services", "version"}));
        QCOMPARE(stateOn(appB).value("head").toInt(-1), 0);

        QJsonObject named = changeAdding(1);
        named.insert("device", "Somebody else");
        QJsonObject request = bench.exchange({named});
        request.insert("device", "Somebody else");
        QCOMPARE(bench.ask(appA, request).value("head").toInt(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(stateOn(appB).value("head").toInt(), 1, kWaitMs);
        QCOMPARE(stateOn(appB).value("contacts").toInt(), 1);
        const QJsonValue got = bench.ask(appB, bench.exchange()).value("changes")[0];
        QCOMPARE(got["device"].toString(), "Bench phone");
        QCOMPARE(got["source"].toString(), "operator");
        // Its pairing is between it and the Core.
        QVERIFY(ofLogbook(appB).size() > 1);
        for (const QByteArray& wire : ofLogbook(appB)) { QVERIFY(!wire.contains(idOfA.toUtf8())); }

        // The state is read, not written, however it is named.
        const QJsonObject before = stateOn(appB);
        MirrorUpdate revision = int64("revision", 99);
        revision.ordinal = 1;
        quint32 writeId = 40;
        for (const MirrorUpdate& write : {utf8("json", R"({"version":2,"head":77})"), revision}) {
            appB->sendText(SessionMessages::encode(SessionMessages::propertyWrite("logbook", {write}, ++writeId)));
            QTRY_VERIFY_WITH_TIMEOUT(!propertyResult(appB, writeId).isEmpty(), kWaitMs);
            const QJsonValue result = propertyResult(appB, writeId).value("results")[0];
            QVERIFY(!result["accepted"].toBool(true));
        }
        QCOMPARE(parsed(core.server->logbookFacade()->json()), before);
        QCOMPARE(stateOn(appB), before);
    }

    // Two devices that are both called "iPhone". One edits a contact and the
    // other, not knowing, deletes it.
    void devicesOfOneNameAreTwoDevices()
    {
        Bench bench;
        Device a, b;
        QCOMPARE(a.name, b.name);
        bench.core.pair(a);
        bench.core.pair(b);
        LoopbackTransport* appA = bench.core.signIn(a, kLogbook);
        LoopbackTransport* appB = bench.core.signIn(b, kLogbook);
        QVERIFY(admitted(appA) && admitted(appB));
        const ContactChange added = add(1);
        bench.ask(appA, bench.exchange({change({contact(added.uid, "add", 0, added.fields)})}));
        const QJsonObject edited = change({contact(added.uid, "edit", 1, {{"NAME", "Ann"}})});
        QCOMPARE(bench.ask(appA, bench.exchange({edited}, 1)).value("results")[0]["status"].toString(), "applied");
        const QJsonObject deleting = bench.exchange({change({contact(added.uid, "delete", 1, {})})}, 1);
        for (int i = 0; i < 2; ++i) { // The second time as after a lost answer.
            const QJsonObject reply = bench.ask(appB, deleting);
            QCOMPARE(reply.value("results")[0]["status"].toString(), "kept");
            QVERIFY(!reply.value("results")[0]["reason"].toString().isEmpty());
            const QJsonValue note = reply.value("changes")[1];
            QCOMPARE(note["rev"].toInt(), 2);
            QVERIFY(note["fields"].toObject().isEmpty());
        }
        QCOMPARE(bench.contacts(), 1);

        // Nor can one add to the other's change, to be undone with it.
        QJsonObject joining = changeAdding(2);
        joining.insert("group", edited.value("op"));
        const QJsonValue refused = bench.ask(appB, bench.exchange({joining}, 1)).value("results")[0];
        QCOMPARE(refused["status"].toString(), "refused");
        QVERIFY(!refused["reason"].toString().isEmpty());
        QCOMPARE(bench.contacts(), 1);
        QCOMPARE(bench.ask(appA, bench.exchange({joining}, 1)).value("results")[0]["status"].toString(), "applied");

        // A device's own edit is no reason to keep what it then deletes.
        const QJsonObject own = change({contact(added.uid, "delete", 1, {})});
        QCOMPARE(bench.ask(appA, bench.exchange({own}, 1)).value("results")[0]["status"].toString(), "applied");
    }

    void aDeviceHasOnlySoMuchWaiting()
    {
        Bench bench;
        Device a, b;
        bench.core.pair(a);
        bench.core.pair(b);
        LoopbackTransport* appA = bench.core.signIn(a, kLogbook);
        LoopbackTransport* appB = bench.core.signIn(b, kLogbook);
        QVERIFY(admitted(appA) && admitted(appB));
        const QString book = bench.book();
        const auto adding = [&book](int number) {
            return written({{"v", 2}, {"type", "exchange"}, {"book", book}, {"after", 0}, {"changes", QJsonArray{changeAdding(number)}}});
        };
        const auto resultOf = [](const LoopbackTransport* app, quint32 id) {
            for (const QJsonObject& result : ofType(app->received(), QStringLiteral("command.result"))) {
                if (result.value("id").toInteger() == id) { return result; }
            }
            return QJsonObject();
        };
        LogHeld held(bench.logbook.worker());
        QVERIFY(held.ok());
        for (int i = 0; i < 4; ++i) { sendInvoke(appA, "logbook.exchange.v2", 800 + i, adding(i)); }
        // A number that is still waiting, with another request.
        sendInvoke(appA, "logbook.exchange.v2", 800, adding(50));
        QTRY_COMPARE_WITH_TIMEOUT(answersTo(appA, 800), 1, kWaitMs);
        QVERIFY(Bench::batchIn(resultOf(appA, 800)).contains("error"));
        // One too many, in either version, also after signing in again.
        sendInvoke(appA, "logbook.exchange.v2", 804, adding(4));
        QTRY_COMPARE_WITH_TIMEOUT(answersTo(appA, 804), 1, kWaitMs);
        const QString busy = Bench::batchIn(resultOf(appA, 804)).value("error").toString();
        QVERIFY(!busy.isEmpty());
        LoopbackTransport* again = bench.core.signIn(a, kLogbook);
        QVERIFY(admitted(again));
        sendInvoke(again, "logbook.exchange.v1", 805, olderBatch({5}));
        QTRY_COMPARE_WITH_TIMEOUT(answersTo(again, 805), 1, kWaitMs);
        QVERIFY(!resultOf(again, 805).value("accepted").toBool(true));
        QCOMPARE(resultOf(again, 805).value("reason").toString(), busy);
        // The other device is not in its way, and the first is served again.
        sendInvoke(appB, "logbook.exchange.v2", 806, adding(6));
        held.letGo();
        QTRY_COMPARE_WITH_TIMEOUT(answersTo(appB, 806), 1, kWaitMs);
        QCOMPARE(bench.contacts(), 5);
        QCOMPARE(bench.ask(again, parsed(adding(7))).value("results")[0]["status"].toString(), "applied");
    }

    // A window's radio model does not have the log it shows.
    void aModelOfAnotherCoreIsNotAnswered()
    {
        Bench bench(false);
        RadioModel remote(RadioModel::Role::Remote);
        remote.setLogbookService(&bench.logbook);
        AppSettings settings(bench.dir.filePath("remote.settings"));
        const QString security = Test::withSharedTlsIdentity(Test::seedCoreIdentity(bench.dir.filePath("security")));
        bench.core.server = std::make_unique<StationServer>(&remote, settings, security);
        bench.core.server->setHeartbeatIntervalMs(0);
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        QVERIFY(!offered(app));
        QVERIFY(saysNothing(bench.core.invoke(app, "logbook.exchange.v2", {utf8("batch", written(bench.exchange({changeAdding(1)})))})));
        QVERIFY(saysNothing(bench.core.invoke(app, "logbook.exchange.v1", {utf8("batch", olderBatch({1}))})));
        QCOMPARE(bench.head(), 0);
        bench.core.server.reset();
    }

    void otherKindsOfMessage()
    {
        Bench bench;
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        const QJsonObject backups = bench.ask(app, {{"v", 2}, {"type", "backup"}, {"action", "list"}});
        QCOMPARE(backups.value("v").toInt(), 2);
        QCOMPARE(backups.value("type").toString(), "backup");
        QVERIFY(backups.value("ok").toBool());
        for (const char* const type : {"lookup", "service", "invented"}) {
            const QJsonObject reply = bench.ask(app, {{"v", 2}, {"type", type}, {"request", "backup"}, {"action", "make"}});
            QCOMPARE(reply.keys(), QStringList({"error", "v"}));
            QVERIFY(!reply.value("error").toString().isEmpty());
        }
        // Nothing goes out without a whole request.
        const QJsonObject spot = bench.ask(app, {{"v", 2}, {"type", "spot"}, {"hz", 14250000}, {"to", QJsonArray{"cluster"}}});
        QCOMPARE(spot.value("type").toString(), "spot");
        QVERIFY(!spot.value("ok").toBool(true));
        QVERIFY(!spot.value("reason").toString().isEmpty());
        const QJsonObject unasked = bench.ask(app, {{"v", 2}, {"type", "answer"}, {"choice", "keepOne"},
                                                    {"question", QUuid::createUuid().toString(QUuid::WithoutBraces)}});
        QCOMPARE(unasked.value("type").toString(), "answer");
        QVERIFY(!unasked.value("ok").toBool(true));
        QVERIFY(!unasked.value("reason").toString().isEmpty());
        // Too long to be read, and not JSON.
        QVERIFY(bench.ask(app, {{"v", 2}, {"type", "snapshot"}, {"after", 0}, {"pad", QString(256 * 1024, 'x')}}).contains("error"));
        const QJsonObject result = bench.core.invoke(app, "logbook.exchange.v2", {utf8("batch", "not JSON")});
        QVERIFY(result.value("accepted").toBool());
        QVERIFY(Bench::batchIn(result).contains("error"));
    }

    // One action of 20 contacts has a backup first, and so has a long copy
    // from an older device: one, however many messages it comes in.
    void aLargeChangeHasABackupFirst()
    {
        Bench bench;
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        const auto count = [&] {
            std::optional<int> all;
            bench.logbook.backups()->list(this, [&](const QVector<BackupEntry>& entries) { all = entries.size(); });
            return QTest::qWaitFor([&] { return all.has_value(); }, kWaitMs) ? *all : -1;
        };
        const int before = count();
        QVERIFY(before >= 0);
        QJsonArray contacts;
        for (int i = 0; i < 20; ++i) {
            const ContactChange added = add(i);
            contacts.append(contact(added.uid, "add", 0, added.fields));
        }
        bench.ask(app, bench.exchange({change(contacts)}));
        QCOMPARE(count(), before + 1);
        for (int batch = 0; batch < 2; ++batch) {
            QJsonArray rows;
            for (int i = 0; i < 64; ++i) {
                rows.append(QJsonObject{{"id", QString::number(batch * 64 + i + 1)}, {"live", true}, {"adif", QString::fromLatin1(
                    entry(100 + batch * 64 + i).toAdifRecord().toUtf8().toBase64())}});
            }
            const QJsonObject result = bench.core.invoke(app, "logbook.exchange.v1",
                {utf8("batch", written({{"book", ""}, {"after", "0"}, {"rows", rows}}))});
            QVERIFY(result.value("accepted").toBool());
            QCOMPARE(Bench::batchIn(result).value("added").toInt(), 64);
        }
        QCOMPARE(count(), before + 2);
        QCOMPARE(bench.contacts(), 148);
    }

    // Spec 5.3: an older device and this Core.
    void anOlderDeviceStillSharesContacts()
    {
        Bench bench;
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kHolder);
        QVERIFY(admitted(app));
        const ContactChange first = add(1);
        QVERIFY(bench.inLog<bool>([first](LogbookStore& store) {
            return store.apply(setOf({first})).status == ApplyResult::Status::Applied;
        }));

        QTemporaryDir dir;
        QDir(dir.path()).mkpath("logbook-replicas");
        LogbookStore replica;
        QVERIFY(replica.open(dir.filePath("logbook-replicas/a.sqlite")));
        const auto exchange = [&](bool lost = false) {
            QJsonObject request;
            if (!replica.request(request)) { return -1; }
            const QJsonObject result = bench.core.invoke(app, "logbook.exchange.v1", {utf8("batch", written(request))});
            int added = 0;
            if (!result.value("accepted").toBool()) { return -1; }
            return lost || replica.acknowledge(request, Bench::batchIn(result), added) ? added : -1;
        };
        const auto calls = [](LogbookStore& store) {
            QVector<LogbookStore::Contact> rows;
            int count = 0;
            store.page({}, 0, 50, rows, count);
            return count;
        };
        QCOMPARE(exchange(), 1);
        QCOMPARE(calls(replica), 1);

        // Its own contact, sent twice because the first answer was lost.
        QCOMPARE(replica.saveContact(entry(2)), LogbookStore::SaveResult::Saved);
        QVERIFY(exchange(true) >= 0);
        QCOMPARE(bench.contacts(), 2);
        QVERIFY(exchange() >= 0);
        QCOMPARE(bench.contacts(), 2);
        QCOMPARE(calls(replica), 2);
        const LogChange logged = bench.inLog<LogChange>([](LogbookStore& store) { return store.changesSince(1, 1).value(0); });
        QCOMPARE(logged.device, device.name);
        QCOMPARE(logged.source, LogSource::OldDevice);

        // An edit here stays here, and new contacts still get there.
        QVERIFY(bench.inLog<bool>([uid = first.uid](LogbookStore& store) {
            return store.apply(setOf({{uid, LogAction::Edit, 1, {{"NAME", "Ann"}}}})).status == ApplyResult::Status::Applied
                && store.apply(setOf({add(3)})).status == ApplyResult::Status::Applied;
        }));
        QVERIFY(exchange() >= 0);
        QVERIFY(exchange() >= 0);
        QCOMPARE(calls(replica), 3);
        QCOMPARE(bench.contacts(), 3);
        QVector<LogbookStore::Contact> rows;
        int count = 0;
        QVERIFY(replica.page({}, 0, 50, rows, count));
        for (const LogbookStore::Contact& row : rows) { QVERIFY(row.entry.name.isEmpty()); }
        QVERIFY(bench.inLog<QString>([uid = first.uid](LogbookStore& store) {
            return store.contact(uid)->entry.name;
        }) == "Ann");
    }

    void anExchangeThatCarriesNothingIsNotLogged()
    {
        Bench bench;
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kHolder);
        QVERIFY(admitted(app));
        const auto invoke = [&](const QJsonArray& rows) {
            return bench.core.invoke(app, "logbook.exchange.v1",
                                     {utf8("batch", written({{"book", ""}, {"after", "0"}, {"rows", rows}}))});
        };
        LogCapture log;
        for (int i = 0; i < 3; ++i) {
            QTest::qWait(300); // Long enough to be a gap.
            QVERIFY(invoke({}).value("accepted").toBool());
        }
        QCOMPARE(log.about(QStringLiteral("logbook")), QStringList());
        QCOMPARE(log.about(QStringLiteral("Control gap")), QStringList());
        QVERIFY(invoke({QJsonObject{{"id", "1"}, {"live", true}, {"adif", QString::fromLatin1(entry(1).toAdifRecord().toUtf8().toBase64())}}})
                    .value("accepted").toBool());
        const QStringList lines = log.about(QStringLiteral("logbook.exchange.v1"));
        QCOMPARE(lines.size(), 2);
        QVERIFY(lines.first().startsWith("Control in"));
        QVERIFY(lines.last().startsWith("Control out"));
    }

    void nothingTellsTheSignIn()
    {
        LogCapture log;
        Bench bench;
        StandIn service;
        WavelogSync* const sync = bench.uploadTo(service);
        bench.fill(1, 2);
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        QTRY_COMPARE_WITH_TIMEOUT(stateOn(app).value("contacts").toInt(), 2, kWaitMs);
        QCOMPARE(stateOn(app).value("services")[0]["id"].toString(), "wavelog");
        QVERIFY(stateOn(app).value("services")[0]["state"].toString() != "off");
        QVERIFY(bench.ask(app, bench.exchange({changeAdding(5)})).contains("results"));
        // It was sent, with the words, to the stand-in and nowhere else.
        QTRY_COMPARE_WITH_TIMEOUT(service.requests.size(), 1, kWaitMs);
        for (const QString& word : kSignInWords) { QVERIFY(service.requests.first().contains(word.toUtf8())); }
        QTRY_VERIFY_WITH_TIMEOUT(!stateOn(app).value("services")[0]["lastOk"].toString().isEmpty(), kWaitMs);
        bench.ask(app, {{"v", 2}, {"type", "snapshot"}, {"after", 0}});
        bench.ask(app, {{"v", 2}, {"type", "backup"}, {"action", "list"}});
        QVERIFY(bench.core.invoke(app, "logbook.exchange.v1",
                                  {utf8("batch", written({{"book", ""}, {"after", "0"}, {"rows", QJsonArray()}}))})
                    .value("accepted").toBool());
        // A request that holds the words is not repeated anywhere either.
        bench.core.invoke(app, "logbook.exchange.v2", {utf8("batch", kSignInWords.at(0))});
        bench.core.invoke(app, "wavelog.configure.v1", {utf8("batch", kSignInWords.at(0))});
        sync->uploads()->reset();
        QTRY_COMPARE_WITH_TIMEOUT(stateOn(app).value("services")[0]["state"].toString(), "off", kWaitMs);
        for (const QString& word : kSignInWords) {
            for (const QByteArray& wire : app->received()) { QVERIFY(!wire.contains(word.toUtf8())); }
            QVERIFY(!log.all().contains(word));
        }
    }

    // Another program holds the log's file, as a copy or a check can. The
    // uploads wait for it on the log's own thread.
    void aLogHeldElsewhereDoesNotHoldTheCore()
    {
        Bench bench;
        StandIn service;
        bench.uploadTo(service);
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        const QString request = written(bench.exchange({changeAdding(1)}));
        auto* const application = static_cast<TimedApplication*>(qApp);
        const QString name = QStringLiteral("held elsewhere");
        {
            QSqlDatabase other = QSqlDatabase::addDatabase("QSQLITE", name);
            other.setDatabaseName(bench.logbook.places().logPath);
            QVERIFY(other.open());
            // Before the queue is read.
            QVERIFY(QSqlQuery(other).exec("BEGIN EXCLUSIVE"));
            application->start();
            bench.core.model->findChild<WavelogSync*>()->uploads()->wake();
            QTest::qWait(3000);
            QVERIFY(QSqlQuery(other).exec("ROLLBACK"));
            sendInvoke(app, "logbook.exchange.v2", 900, request);
            QTRY_COMPARE_WITH_TIMEOUT(answersTo(app, 900), 1, kWaitMs);
            const auto uploads = bench.core.model->findChild<WavelogSync*>()->uploads();
            uploads->retry();
            // Before a contact that was sent is taken from the queue.
            QTRY_COMPARE_WITH_TIMEOUT(service.requests.size(), 1, kWaitMs);
            QVERIFY(QSqlQuery(other).exec("BEGIN EXCLUSIVE"));
            QTest::qWait(3000);
            QVERIFY(QSqlQuery(other).exec("ROLLBACK"));
        }
        QSqlDatabase::removeDatabase(name);
        const TimedApplication::Longest longest = application->stop();
        qInfo("held elsewhere: the longest event used %.1f ms and took %.1f ms (%s)", longest.usedMs, longest.takenMs,
              longest.what.constData());
        QVERIFY(longest.takenMs < 1000); // The wait is 2 s.
    }

    // On 2026-12-21 the first copy of a log to a device held the Core for up
    // to 6.5 s.
    void aLongCopyDoesNotHoldTheCore()
    {
        constexpr int kContacts = 10000;
        Bench bench;
        bench.fill(0, kContacts);
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        auto* const application = static_cast<TimedApplication*>(qApp);
        const auto ask = [&](const QByteArray& verb, const QJsonObject& request) {
            app->clearReceived();
            sendInvoke(app, verb, bench.core.nextCommandId++, written(request));
            if (!QTest::qWaitFor([&] { return app->receivedKinds().contains(QByteArrayLiteral("command.result")); },
                                 kWaitMs)) { return QJsonObject(); }
            return Bench::batchIn(firstOfType(app->received(), QStringLiteral("command.result")));
        };

        int copied = 0;
        application->start();
        for (qint64 next = 0; copied == 0 || next > 0;) {
            const QJsonObject reply = ask("logbook.exchange.v2", {{"v", 2}, {"type", "snapshot"}, {"after", next}});
            const qsizetype rows = reply.value("rows").toArray().size();
            QVERIFY(rows > 0);
            copied += rows;
            next = reply.value("next").toInteger();
        }
        TimedApplication::Longest longest = application->stop();
        QCOMPARE(copied, kContacts);
        qInfo("version 2: the longest event used %.1f ms and took %.1f ms (%s)", longest.usedMs, longest.takenMs,
              longest.what.constData());
        QVERIFY(longest.usedMs < 50);
        QVERIFY(longest.takenMs < 1000); // A wait for the log would be longer. A busy computer is not.

        copied = 0;
        QString after = QStringLiteral("0");
        QString book;
        application->start();
        while (copied < kContacts) {
            const QJsonObject reply = ask("logbook.exchange.v1", {{"book", book}, {"after", after}, {"rows", QJsonArray()}});
            const QJsonArray rows = reply.value("rows").toArray();
            QVERIFY(!rows.isEmpty());
            copied += rows.size();
            after = rows.last()["id"].toString();
            book = reply.value("book").toString();
        }
        longest = application->stop();
        qInfo("version 1: the longest event used %.1f ms and took %.1f ms (%s)", longest.usedMs, longest.takenMs,
              longest.what.constData());
        QVERIFY(longest.usedMs < 50);
        QVERIFY(longest.takenMs < 1000); // A wait for the log would be longer. A busy computer is not.
    }
};

int main(int argc, char** argv)
{
    TimedApplication app(argc, argv);
    TestLogbookLink test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}
#include "tst_logbook_link.moc"
