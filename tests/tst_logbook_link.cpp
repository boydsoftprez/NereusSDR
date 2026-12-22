// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the station logbook over the link.
//
// logbook.exchange.v2 and .v1 on a Core, over the loopback: who may read and
// change the log, answers that come late, and how long the Core is held up.
#include "MultiDeviceHarness.h"

#include "core/LogbookStore.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QMutex>
#include <QSemaphore>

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

// The longest any one event took on this thread, in the processor time it
// used, so that a busy computer does not count.
class TimedApplication : public QApplication {
public:
    using QApplication::QApplication;
    bool notify(QObject* receiver, QEvent* event) override
    {
        if (m_inside || !m_timing) { return QApplication::notify(receiver, event); }
        m_inside = true;
        const double before = used();
        const bool result = QApplication::notify(receiver, event);
        m_longestMs = std::max(m_longestMs, used() - before);
        m_inside = false;
        return result;
    }
    void start() { m_longestMs = 0; m_timing = true; }
    double stop() { m_timing = false; return m_longestMs; }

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
    double m_longestMs = 0;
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
        sendInvoke(second, "logbook.exchange.v2", 901, written(request));
        QTest::qWait(50);
        QVERIFY(bench.core.server->deviceStore()->remove(device.record().id));
        again.letGo();
        bench.head();
        QTest::qWait(100);
        QCOMPARE(answersTo(second, 901), 0);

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
        named.insert("source", "wavelog");
        QJsonObject request = bench.exchange({named});
        request.insert("device", "Somebody else");
        QCOMPARE(bench.ask(appA, request).value("head").toInt(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(stateOn(appB).value("head").toInt(), 1, kWaitMs);
        QCOMPARE(stateOn(appB).value("contacts").toInt(), 1);
        const QJsonValue got = bench.ask(appB, bench.exchange()).value("changes")[0];
        QCOMPARE(got["device"].toString(), "Bench phone");
        QCOMPARE(got["source"].toString(), "operator");
        // A device cannot write the state.
        core.invoke(appB, "logbook.exchange.v3", {utf8("batch", "{}")});
        QCOMPARE(stateOn(appB).value("version").toInt(), 2);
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
        for (const char* const type : {"lookup", "answer", "service", "spot", "invented"}) {
            const QJsonObject reply = bench.ask(app, {{"v", 2}, {"type", type}, {"request", "backup"}, {"action", "make"}});
            QCOMPARE(reply.keys(), QStringList({"error", "v"}));
            QVERIFY(!reply.value("error").toString().isEmpty());
        }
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
        auto* sync = new WavelogSync([] { return std::optional<WavelogRadio>(); }, bench.core.model.get());
        sync->configure(QStringLiteral("https://%1.example").arg(kSignInWords.at(1)), QStringLiteral("Desktop"),
                        kSignInWords.at(0), false);
        sync->uploads()->enableServiceStation(7);
        bench.fill(1, 2);
        Device device;
        bench.core.pair(device);
        LoopbackTransport* app = bench.core.signIn(device, kLogbook);
        QVERIFY(admitted(app));
        QTRY_COMPARE_WITH_TIMEOUT(stateOn(app).value("contacts").toInt(), 2, kWaitMs);
        const QJsonValue service = stateOn(app).value("services")[0];
        QCOMPARE(service["id"].toString(), "wavelog");
        QVERIFY(service["state"].toString() != "off");
        QVERIFY(bench.ask(app, bench.exchange({changeAdding(5)})).contains("results"));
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
        double longest = application->stop();
        QCOMPARE(copied, kContacts);
        qInfo("version 2: the longest event used %.1f ms", longest);
        QVERIFY(longest < 50);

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
        qInfo("version 1: the longest event used %.1f ms", longest);
        QVERIFY(longest < 50);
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
