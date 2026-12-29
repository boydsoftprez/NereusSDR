// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests for service sign-ins and requests.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/ServiceHttp.h"
#include "core/logbook/SignInStore.h"
#include "core/wavelog/WavelogCredentials.h"
#include "core/station/StationHost.h"
#include "models/RadioModel.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"
#include "fakes/FakeHttpService.h"

#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMutex>
#include <QSemaphore>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QTimer>
#include <QtTest>

#include <atomic>

#include <sodium.h>

using namespace NereusSDR;
using NereusSDR::Test::FakeHttpService;

namespace {

constexpr auto kKey = "walrus-lantern";
constexpr auto kOther = "pickle-orbit";

QByteArray json(const QJsonObject& object) { return QJsonDocument(object).toJson(QJsonDocument::Compact); }
const QByteArray kStations = R"([{"station_id":"3","station_callsign":"K1ABC","station_profile_name":"Home"}])";

// Everything that the program logs.
class LogCapture {
public:
    LogCapture()
    {
        s_all.clear();
        s_before = qInstallMessageHandler([](QtMsgType type, const QMessageLogContext& context, const QString& text) {
            {
                const QMutexLocker lock(&s_mutex);
                s_all += text + '\n';
            }
            if (s_before) { s_before(type, context, text); }
        });
    }
    ~LogCapture() { qInstallMessageHandler(s_before); }
    QString all() const
    {
        const QMutexLocker lock(&s_mutex);
        return s_all;
    }

private:
    static inline QMutex s_mutex;
    static inline QString s_all;
    static inline QtMessageHandler s_before{nullptr};
};

// The credential store of the system, without the system.
struct FakeKeys final : SignInStore::SystemKeys {
    bool read(const QString& label, const QUuid& id, QByteArray& data) override
    {
        noteThread();
        const auto found = held.constFind({label, id});
        if (locked || found == held.constEnd()) { return false; }
        data = *found;
        return true;
    }
    bool write(const QString& label, const QUuid& id, const QByteArray& data) override
    {
        noteThread();
        if (locked) { return false; }
        held.insert({label, id}, data);
        return true;
    }
    bool remove(const QString& label, const QUuid& id) override
    {
        noteThread();
        if (locked) { return false; }
        held.remove({label, id});
        return true;
    }
    QMap<QPair<QString, QUuid>, QByteArray> held;
    std::atomic<bool> locked{false};
    void noteThread()
    {
        QThread::msleep(slowMs);
        ++(QThread::isMainThread() ? onMain : elsewhere);
    }
    int slowMs{0};
    std::atomic<int> onMain{0}, elsewhere{0};
};

const QByteArray kStoreKey(32, 'k');

// The first version's file, written and read here on its own: a random nonce,
// then a libsodium secretbox of the JSON. Never change this to match newer code.
QByteArray sealedByVersion1(const QByteArray& plain)
{
    QByteArray out(crypto_secretbox_NONCEBYTES + crypto_secretbox_MACBYTES + plain.size(), 0);
    auto* const at = reinterpret_cast<unsigned char*>(out.data());
    randombytes_buf(at, crypto_secretbox_NONCEBYTES);
    crypto_secretbox_easy(at + crypto_secretbox_NONCEBYTES, reinterpret_cast<const unsigned char*>(plain.constData()),
                          plain.size(), at, reinterpret_cast<const unsigned char*>(kStoreKey.constData()));
    return out;
}
struct Version1 {
    bool uses{false};
    QString server, key;
    int station{0};
    bool enabled{false};
};
Version1 readByVersion1(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { return {}; }
    const QByteArray data = file.readAll();
    const int overhead = crypto_secretbox_NONCEBYTES + crypto_secretbox_MACBYTES;
    if (data.size() <= overhead || data.size() > 8192 + overhead) { return {}; }
    QByteArray plain(data.size() - overhead, 0);
    const auto* const at = reinterpret_cast<const unsigned char*>(data.constData());
    if (crypto_secretbox_open_easy(reinterpret_cast<unsigned char*>(plain.data()), at + crypto_secretbox_NONCEBYTES,
                                   data.size() - crypto_secretbox_NONCEBYTES, at,
                                   reinterpret_cast<const unsigned char*>(kStoreKey.constData())) != 0) { return {}; }
    const QJsonObject config = QJsonDocument::fromJson(plain).object();
    const QUrl url(config.value("server").toString().trimmed(), QUrl::StrictMode);
    Version1 out{false, config.value("server").toString(), config.value("key").toString(),
                 config.value("station").toInt(), config.value("enabled").toBool(true)};
    out.uses = out.station > 0 && !out.key.trimmed().isEmpty() && url.scheme() == "https" && !url.host().isEmpty()
        && (!config.contains("enabled") || config.value("enabled").isBool());
    return out;
}

bool writeFile(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

const auto kNoRadio = [] { return std::optional<WavelogRadio>(); };

// A Core with its own store, a log, and uploads to a stand-in.
struct Bench {
    QTemporaryDir dir;
    FakeHttpService service;
    LogbookService logbook{{dir.filePath("station-logbook.sqlite"), dir.filePath("backups"), dir.path()},
                           [] { return QDateTime::currentDateTime(); }};
    std::unique_ptr<WavelogSync> sync;
    QString bin() const { return dir.filePath("wavelog.bin"); }

    Bench()
    {
        if (sodium_init() < 0 || !writeFile(dir.filePath("nereusd.wavelog-store"), kStoreKey)) { qFatal("no key"); }
    }
    void start()
    {
        sync = std::make_unique<WavelogSync>(kNoRadio);
        sync->uploads()->setLogbook(&logbook);
        if (!WavelogCredentials::restoreService(*sync, dir.path(), dir.path())) { qFatal("no store"); }
    }
    // As a paired device asks, and as the text that it gets.
    QString ask(QJsonObject request)
    {
        request.insert("v", 2);
        request.insert("type", "service");
        if (!request.contains("service")) { request.insert("service", "wavelog"); }
        std::optional<QString> out;
        logbook.exchange(QString::fromUtf8(json(request)), LogDevice("Phone", "phone"), {}, &logbook,
                         [&](const QString& reply, bool) { out = reply; });
        if (!QTest::qWaitFor([&] { return out.has_value(); }, 30000)) { qFatal("no answer"); }
        return *out;
    }
    QJsonObject reply(const QJsonObject& request) { return QJsonDocument::fromJson(ask(request).toUtf8()).object(); }
};

} // namespace

class TestLogbookSignIns : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        m_keys = std::make_shared<FakeKeys>();
        SignInStore::setSystemKeysForTest(m_keys);
        clearSettings();
    }
    void cleanup()
    {
        SignInStore::setSystemKeysForTest(nullptr);
        clearSettings();
    }

    void onlyHttpsOrThisComputer()
    {
        for (const char* good : {"https://log.example/x", "http://127.0.0.1:80/", "http://[::1]/", "http://localhost:8086/"}) {
            QVERIFY2(ServiceHttp::isAllowed(QUrl(good)), good);
        }
        for (const char* bad : {"http://log.example/", "http://127.0.0.1.example/", "http://localhost.example/",
                                "http://127.0.0.2/", "http://192.168.1.4/", "ftp://127.0.0.1/", "file:///tmp/x",
                                "https://user:word@log.example/", "https:///x", ""}) {
            QVERIFY2(!ServiceHttp::isAllowed(QUrl(bad)), bad);
        }
    }

    void requestsFailAsNamed_data()
    {
        QTest::addColumn<QByteArray>("raw");
        QTest::addColumn<int>("failure");
        using F = ServiceReply::Failure;
        QTest::newRow("moved") << QByteArray("HTTP/1.1 301 Moved\r\nLocation: OTHER/stolen\r\nContent-Length: 0\r\n\r\n") << int(F::Redirect);
        QTest::newRow("moved, 307") << QByteArray("HTTP/1.1 307 Moved\r\nLocation: OTHER/stolen\r\nContent-Length: 0\r\n\r\n") << int(F::Redirect);
        QTest::newRow("too large, said first") << QByteArray("HTTP/1.1 200 OK\r\nContent-Length: 5000\r\n\r\n" + QByteArray(5000, 'x')) << int(F::TooLarge);
        QTest::newRow("too large, not said") << QByteArray("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n" + QByteArray(5000, 'x')) << int(F::TooLarge);
        QTest::newRow("stops halfway") << QByteArray("HTTP/1.1 200 OK\r\nContent-Length: 100\r\n\r\n[1,2") << int(F::NoAnswer);
        QTest::newRow("stops halfway, in pieces") << QByteArray("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4\r\n[1,2\r\n") << int(F::NoAnswer);
    }
    void requestsFailAsNamed()
    {
        QFETCH(QByteArray, raw);
        QFETCH(int, failure);
        const LogCapture log;
        FakeHttpService service, other;
        service.answerRaw(raw.replace("OTHER", other.address().toUtf8()));
        ServiceHttp http(5000, 1000);
        QNetworkRequest request{QUrl(service.address("/" + QString(kOther)))};
        request.setRawHeader("Authorization", QByteArray("Bearer ") + kKey);
        const ServiceReply reply = send(http, request);
        QCOMPARE(int(reply.failure), failure);
        QCOMPARE(reply.status, 0);
        QVERIFY(reply.body.isEmpty());
        QTest::qWait(50);
        QCOMPARE(service.requests.size(), 1);
        QVERIFY(service.requests.first().head.contains(kKey));
        QCOMPARE(other.requests.size(), 0);
        QVERIFY(!log.all().contains(kKey) && !log.all().contains(kOther));
    }

    // Qt 6.8 sends a request again by itself when the connection ends
    // without an answer. The service may have done what the first one asked.
    void aChangeWithoutAnAnswerIsSentOnce_data()
    {
        QTest::addColumn<QByteArray>("verb");
        QTest::addColumn<QByteArray>("body");
        QTest::newRow("a new contact") << QByteArray("POST") << QByteArray("{\"call\":\"K1ABC\"}");
        QTest::newRow("a correction") << QByteArray("PATCH") << QByteArray("{\"name\":\"Ann\"}");
        QTest::newRow("a deletion") << QByteArray("DELETE") << QByteArray();
    }
    void aChangeWithoutAnAnswerIsSentOnce()
    {
        QFETCH(QByteArray, verb);
        QFETCH(QByteArray, body);
        FakeHttpService service;
        service.answerRaw({}); // Takes the request and hangs up.
        service.answer(200, "{}");
        ServiceHttp http(5000, 1000);
        const QNetworkRequest here{QUrl(service.address("/x"))};
        const ServiceReply lost = send(http, here, verb, body);
        QCOMPARE(lost.failure, ServiceReply::Failure::NoAnswer);
        QCOMPARE(lost.status, 0);
        QTest::qWait(50);
        QCOMPARE(service.requests.size(), 1);
        QCOMPARE(service.requests.first().verb, verb);
        QCOMPARE(service.requests.first().body, body);
        // The next one goes as ever.
        QCOMPARE(send(http, here, verb, body).status, 200);
        QCOMPARE(service.requests.size(), 2);
        QCOMPARE(service.requests.last().body, body);
    }

    void otherFailuresAndWholeAnswers()
    {
        const LogCapture log;
        FakeHttpService service;
        ServiceHttp http(300, 1000);
        // Not sent at all.
        QNetworkRequest open{QUrl("http://log.example/" + QString(kKey))};
        QCOMPARE(send(http, open).failure, ServiceReply::Failure::Insecure);
        // Silent past the time limit.
        service.stayQuiet(true);
        const QNetworkRequest here{QUrl(service.address("/x"))};
        QCOMPARE(send(http, here).failure, ServiceReply::Failure::NoAnswer);
        service.stayQuiet(false);
        // An error of the service's own is an answer.
        service.answer(429, "{\"a\":1}", "Retry-After: 7\r\nContent-Type: application/json\r\n");
        const ServiceReply busy = send(http, here);
        QCOMPARE(busy.failure, ServiceReply::Failure::None);
        QCOMPARE(busy.status, 429);
        QCOMPARE(busy.retryAfterSec, 7);
        QCOMPARE(busy.body, "{\"a\":1}");
        QCOMPARE(busy.contentType, "application/json");
        service.answer(200, QByteArray(1000, 'x'), "Set-Cookie: a=b\r\n");
        QCOMPARE(send(http, here).body.size(), 1000);
        service.answer(200, "{}");
        QCOMPARE(send(http, here, "PATCH", "{\"b\":2}").status, 200);
        QCOMPARE(service.requests.last().verb, "PATCH");
        QCOMPARE(service.requests.last().body, "{\"b\":2}");
        QVERIFY(!service.requests.last().head.toLower().contains("cookie"));
        // As a date, which is how a web server may put it.
        const QDateTime later = QDateTime::currentDateTimeUtc().addSecs(600);
        service.answer(503, "{}", "Retry-After: " + QLocale::c().toString(later, "ddd, dd MMM yyyy hh:mm:ss").toLatin1()
                                      + " GMT\r\n");
        const int wait = send(http, here).retryAfterSec;
        QVERIFY2(wait > 500 && wait <= 600, qPrintable(QString::number(wait)));
        service.answer(503, "{}", "Retry-After: 99999999\r\n");
        QCOMPARE(send(http, here).retryAfterSec, 24 * 60 * 60);
        for (const auto& request : service.requests) {
            QVERIFY(request.head.toLower().contains("\r\naccept-language: en\r\n"));
        }
        // One that sends a little all the time ends too.
        QTcpServer slow;
        QVERIFY(slow.listen(QHostAddress::LocalHost));
        connect(&slow, &QTcpServer::newConnection, this, [&slow] {
            QTcpSocket* const socket = slow.nextPendingConnection();
            socket->write("HTTP/1.1 200 OK\r\nContent-Length: 1000\r\n\r\n");
            auto* const drip = new QTimer(socket);
            connect(drip, &QTimer::timeout, socket, [socket] { socket->write("x"); });
            drip->start(50);
        });
        ServiceHttp whole(2000, 5000, 600);
        QElapsedTimer took;
        took.start();
        QCOMPARE(send(whole, QNetworkRequest(QUrl(QStringLiteral("http://127.0.0.1:%1/").arg(slow.serverPort())))).failure,
                 ServiceReply::Failure::NoAnswer);
        QVERIFY(took.elapsed() >= 550 && took.elapsed() < 1900);
        // Nobody is told once the one who asked is gone.
        bool told = false;
        {
            QObject gone;
            http.send(here, "GET", {}, &gone, [&](const ServiceReply&) { told = true; });
        }
        QTest::qWait(100);
        QVERIFY(!told);
        QVERIFY(!log.all().contains(kKey));
    }

    // A computer without a store of its own has no safe place for a sign-in.
    void aComputerWithoutAStoreSaysSo()
    {
        struct None final : SignInStore::SystemKeys {
            bool available() const override { return false; }
            bool read(const QString&, const QUuid&, QByteArray&) override { return false; }
            bool write(const QString&, const QUuid&, const QByteArray&) override { return false; }
            bool remove(const QString&, const QUuid&) override { return false; }
        };
        const auto restore = qScopeGuard([] { SignInStore::setSystemKeysForTest({}); });
        SignInStore::setSystemKeysForTest(std::make_shared<None>());
        QVERIFY(!SignInStore::forDesktop()->canWrite());
    }

    // Today's build and this one, either way round, with the Core's store.
    void coreKeyOfVersion1()
    {
        Bench bench;
        const QByteArray saved = json({{"server", "https://log.example"}, {"key", kKey}, {"station", 7}, {"enabled", true}});
        QVERIFY(writeFile(bench.bin(), sealedByVersion1(saved)));
        const auto store = SignInStore::forCore(bench.dir.path(), bench.dir.path());
        QVERIFY(store && store->canWrite());
        const std::optional<SignIn> found = store->read("wavelog");
        QVERIFY(found);
        QCOMPARE(found->secret, kKey);
        QCOMPARE(found->options, (QJsonObject{{"server", "https://log.example"}, {"station", 7}, {"enabled", true}}));
        bench.start();
        QVERIFY(bench.sync->uploads()->enabled());
        QCOMPARE(bench.sync->uploads()->destination(), "https://log.example/index.php/api/qso#7");
        QVERIFY(readByVersion1(bench.bin()).uses);

        // This computer's own Wavelog, which the first version's Core reads and
        // then leaves off: it took https only. The next start here uses it.
        QVERIFY(store->write("wavelog", {{}, kKey, {{"server", "http://localhost:8086"}, {"station", 7}, {"enabled", true}}}));
        QCOMPARE(readByVersion1(bench.bin()).key, kKey);
        QVERIFY(!readByVersion1(bench.bin()).uses);
        QVERIFY(store->write("wavelog", *found));

        // Changed here, by a newer device and by an older desktop.
        QVERIFY(bench.reply({{"do", "set"}, {"enabled", false}}).value("ok").toBool());
        Version1 old = readByVersion1(bench.bin());
        QVERIFY(old.uses && !old.enabled);
        QCOMPARE(old.key, kKey);
        QCOMPARE(old.server, "https://log.example");
        QCOMPARE(old.station, 7);
        QVERIFY(WavelogCredentials::configureService(*bench.sync, QString::fromUtf8(json(
            {{"action", "set"}, {"server", "https://two.example"}, {"key", kOther}, {"station", 9}}))));
        old = readByVersion1(bench.bin());
        // Another key does not turn sending on again.
        QVERIFY(old.uses && !old.enabled);
        QCOMPARE(old.key, kOther);
        QCOMPARE(old.station, 9);
        QCOMPARE(store->read("wavelog")->secret, kOther);
        bench.sync->uploads()->reset();
#ifndef Q_OS_WIN
        // Windows has no such bits: there the folder decides who may read, and a Core uses the Credential Manager.
        QVERIFY(!QFile(bench.bin()).permissions().testAnyFlags(QFile::ReadGroup | QFile::ReadOther));
#endif
    }

    // On a slow disk the Core still looks at its log when the next change comes.
    void changedWhileTheLogIsRead()
    {
        QSemaphore slow;
        Bench bench;
        bench.start();
        const auto configure = [&bench](const QJsonObject& request) {
            return WavelogCredentials::configureService(*bench.sync, QString::fromUtf8(json(request)));
        };
        WavelogUploads* const uploads = bench.sync->uploads();
        bench.logbook.worker()->ask<bool>(&bench.logbook, [&slow](LogbookStore&) { return slow.tryAcquire(1, 60000); },
                                          [](bool) {});
        const auto letGo = qScopeGuard([&slow] { slow.release(); });
        QVERIFY(configure({{"action", "set"}, {"server", "https://log.example"}, {"key", kKey}, {"station", 7}}));
        QTRY_VERIFY(uploads->busy());
        QVERIFY(!configure({{"action", "retry"}}));
        QVERIFY(configure({{"action", "enabled"}, {"enabled", false}}));
        QVERIFY(!uploads->enabled());
        const Version1 kept = readByVersion1(bench.bin());
        QVERIFY(kept.uses && !kept.enabled);
        QCOMPARE(kept.key, kKey);
    }

    void firstCredentialOfTheCore()
    {
        Bench bench;
        QVERIFY(writeFile(bench.dir.filePath("nereusd.wavelog"),
                          json({{"server", "https://log.example"}, {"key", kKey}, {"station", 7}})));
        const auto store = SignInStore::forCore(bench.dir.path(), bench.dir.path());
        QCOMPARE(store->read("wavelog")->secret, kKey);
        // Signed out stays signed out, in the first version too: it reads a
        // file that names no key and does not look further.
        QVERIFY(store->forget("wavelog"));
        QVERIFY(!store->read("wavelog"));
        QVERIFY(QFile::exists(bench.bin()));
        QVERIFY(!readByVersion1(bench.bin()).uses);
        // A damaged file does not bring it back either.
        QVERIFY(writeFile(bench.bin(), QByteArray(200, 'x')));
        QVERIFY(!store->read("wavelog"));
        QVERIFY(!SignInStore::forCore(bench.dir.path(), "relative"));
        QTemporaryDir empty;
        QVERIFY(!SignInStore::forCore(empty.path(), empty.path()));
    }

    void otherServicesOnTheCore()
    {
        Bench bench;
        const auto store = SignInStore::forCore(bench.dir.path(), bench.dir.path());
        const SignIn qrz{"K1ABC", kKey, {{"photos", true}}};
        QVERIFY(store->write("qrz", qrz));
        QVERIFY(store->write("eqsl", {"K1ABC", kOther, {}}));
        const auto found = store->read("qrz");
        QVERIFY(found && found->user == qrz.user && found->secret == qrz.secret && found->options == qrz.options);
        QCOMPARE(store->read("eqsl")->secret, kOther);
        // Nothing on the disk says it, and one file cannot stand in for another.
        for (QDirIterator it(bench.dir.path(), QDir::Files); it.hasNext();) {
            QFile file(it.next());
            if (!file.open(QIODevice::ReadOnly)) {
                QVERIFY2(!file.exists(), qPrintable(file.fileName())); // The log's own, which come and go.
                continue;
            }
            const QByteArray bytes = file.readAll();
            QVERIFY(!bytes.contains(kKey) && !bytes.contains(kOther) && !bytes.contains("K1ABC"));
        }
        QVERIFY(QFile::remove(bench.dir.filePath("sign-in-qrz.bin")));
        QVERIFY(QFile::copy(bench.dir.filePath("sign-in-eqsl.bin"), bench.dir.filePath("sign-in-qrz.bin")));
        QVERIFY(!store->read("qrz"));
        QVERIFY(store->forget("eqsl"));
        QVERIFY(!store->read("eqsl"));
        for (const char* id : {"../wavelog", "invented", ""}) {
            QVERIFY(!store->write(id, qrz));
            QVERIFY(!store->read(id));
            QVERIFY(!store->forget(id));
        }
    }

    // Today's build and this one, either way round, with the system's store.
    void desktopKeyOfVersion1()
    {
        AppSettings& settings = AppSettings::instance();
        const QUuid id = QUuid::createUuid();
        settings.setValue("Wavelog/CredentialId", id.toString(QUuid::WithoutBraces));
        settings.setValue("Wavelog/Server", "https://log.example");
        const QPair<QString, QUuid> place{"Wavelog", id};
        m_keys->held.insert(place, json({{"server", "https://log.example"}, {"key", kKey}}));
        const auto store = SignInStore::forDesktop();
        QCOMPARE(store->read("wavelog")->secret, kKey);
        QCOMPARE(store->read("wavelog")->options.value("server").toString(), "https://log.example");
        WavelogSync sync(kNoRadio);
        WavelogCredentials::restore(sync);
        QCOMPARE(sync.key(), kKey);

        // Replaced here: the same place, the same two values, and the server in
        // the settings that the first version compares with.
        QVERIFY(store->write("wavelog", {{}, kOther, {{"server", "https://two.example"}, {"station", 4},
                                                       {"label", "Home"}, {"enabled", true}}}));
        QCOMPARE(QUuid(settings.value("Wavelog/CredentialId").toString()), id);
        QCOMPARE(m_keys->held.size(), 1);
        QCOMPARE(QJsonDocument::fromJson(m_keys->held.value(place)).object(),
                 (QJsonObject{{"server", "https://two.example"}, {"key", kOther}}));
        QCOMPARE(settings.value("Wavelog/Server").toString(), "https://two.example");
        QCOMPARE(settings.value("Wavelog/UploadServer").toString(), "https://two.example");
        QCOMPARE(settings.value("Wavelog/StationId").toInt(), 4);
        QCOMPARE(settings.value("Wavelog/Uploads").toString(), "True");
        // Settings from elsewhere cannot send the key to another server.
        settings.setValue("Wavelog/Server", "https://thief.example");
        WavelogSync moved(kNoRadio);
        WavelogCredentials::restore(moved);
        QVERIFY(moved.key().isEmpty());

        QVERIFY(store->write("qrz", {"K1ABC", kKey, {}}));
        QCOMPARE(store->read("qrz")->user, "K1ABC");
        for (const QString& name : settings.allKeys()) {
            const QString value = settings.value(name).toString();
            QVERIFY(!value.contains(kKey) && !value.contains(kOther));
        }
        // A locked store changes nothing.
        m_keys->locked = true;
        QVERIFY(!store->write("wavelog", {{}, kKey, {{"server", "https://three.example"}}}));
        QVERIFY(!store->read("wavelog"));
        WavelogSync owner(kNoRadio);
        owner.uploads()->setSignIns(SignInStore::forDesktop(), false);
        const auto forgotten = [&owner] {
            std::optional<bool> done;
            WavelogCredentials::forget(owner, [&done](bool ok) { done = ok; });
            return QTest::qWaitFor([&done] { return done.has_value(); }, 10000) && *done;
        };
        QVERIFY(!forgotten());
        m_keys->locked = false;
        QCOMPARE(store->read("wavelog")->secret, kOther);
        QVERIFY(forgotten());
        QVERIFY(!WavelogCredentials::remembered());
        QVERIFY(!store->read("wavelog"));
        QVERIFY(store->read("qrz"));
    }

    // The system may ask the operator first, so the window reads, keeps and
    // forgets the key without waiting for it.
    void desktopKeyWithoutHoldingTheWindow()
    {
        AppSettings& settings = AppSettings::instance();
        const QUuid id = QUuid::createUuid();
        settings.setValue("Wavelog/CredentialId", id.toString(QUuid::WithoutBraces));
        settings.setValue("Wavelog/Server", "https://log.example");
        m_keys->held.insert({"Wavelog", id}, json({{"server", "https://log.example"}, {"key", kKey}}));
        m_keys->slowMs = 50;
        m_keys->onMain = 0;
        const auto fast = qScopeGuard([this] { m_keys->slowMs = 0; });
        QTemporaryDir dir;
        LogbookService logbook({dir.filePath("station-logbook.sqlite"), dir.filePath("backups"), dir.path()},
                               [] { return QDateTime::currentDateTime(); });
        WavelogSync sync(kNoRadio);
        sync.uploads()->setLogbook(&logbook);
        sync.uploads()->setSignIns(SignInStore::forDesktop(), false);
        bool restored = false;
        WavelogCredentials::restoreSoon(sync, [&restored] { restored = true; });
        QVERIFY(!restored && sync.key().isEmpty());
        // One who asks meanwhile hears how it is afterwards.
        std::optional<QJsonObject> state;
        sync.uploads()->request({{"do", "state"}}, {}, [&state](const QJsonObject& answer) { state = answer; });
        QVERIFY(!state);
        QTRY_VERIFY(restored && state);
        QCOMPARE(sync.key(), kKey);
        QVERIFY(state->value("signedIn").toBool());
        sync.configure("https://log.example", "Desk", kOther, true);
        std::optional<bool> done;
        WavelogCredentials::save(sync, [&done](bool ok) { done = ok; });
        QTRY_VERIFY(done.has_value());
        QVERIFY(*done);
        QCOMPARE(settings.value("Wavelog/Enabled").toString(), "True");
        QCOMPARE(QJsonDocument::fromJson(m_keys->held.value({"Wavelog", id})).object().value("key").toString(), kOther);
        done.reset();
        WavelogCredentials::forget(sync, [&done](bool ok) { done = ok; });
        QTRY_VERIFY(done.has_value());
        QVERIFY(*done && !WavelogCredentials::remembered() && m_keys->held.isEmpty());
        QCOMPARE(m_keys->onMain.load(), 0);
    }

    // The system may ask first there too. The Core and its radio go on meanwhile.
    void aCoreStartsWithoutWaitingForTheKey()
    {
        AppSettings& settings = AppSettings::instance();
        const QUuid id = QUuid::createUuid();
        settings.setValue("Wavelog/CredentialId", id.toString(QUuid::WithoutBraces));
        settings.setValue("Wavelog/Server", "https://log.example");
        settings.setValue("Wavelog/UploadServer", "https://log.example");
        settings.setValue("Wavelog/StationId", 3);
        settings.setValue("Wavelog/Uploads", "True");
        m_keys->held.insert({"Wavelog", id}, json({{"server", "https://log.example"}, {"key", kKey}}));
        m_keys->slowMs = 1500;
        m_keys->onMain = 0;
        const auto fast = qScopeGuard([this] { m_keys->slowMs = 0; });
        RadioModel radio;
        StationHostOptions options;
        options.settings = &settings;
        StationHost host(&radio, options);
        QVERIFY(host.start());
        QCOMPARE(m_keys->onMain.load(), 0);
        QTRY_VERIFY_WITH_TIMEOUT(radio.findChild<WavelogSync*>() && radio.findChild<WavelogSync*>()->uploads()->enabled(), 15000);
        QCOMPARE(radio.findChild<WavelogSync*>()->key(), kKey);
        QCOMPARE(radio.findChild<WavelogSync*>()->uploads()->station(), 3);
        // Started again it has the same one, and one that is stopped at once is all right.
        host.stop();
        QVERIFY(host.start());
        QCOMPARE(radio.findChildren<WavelogSync*>().size(), 1);
        host.stop();
        delete radio.findChild<WavelogSync*>();
        QVERIFY(host.start());
        host.stop();
        QCOMPARE(m_keys->onMain.load(), 0);
    }

    // A new credential file is a new key, whatever became of the one before.
    void aReplacedCredentialFile()
    {
        Bench bench;
        const QString place = bench.service.address("/index.php/api/qso#7");
        QVERIFY(bench.reply({{"do", "state"}}).value("ok").toBool()); // The log is open.
        {
            LogbookStore store;
            QVERIFY(store.open(bench.dir.filePath("station-logbook.sqlite")));
            LogEntry entry;
            entry.call = "K1ABC";
            entry.band = "20m";
            entry.mode = "SSB";
            entry.timeOn = QDateTime::currentDateTimeUtc();
            QCOMPARE(store.saveContact(entry, false, place), LogbookStore::SaveResult::Saved);
        }
        const auto start = [&](const char* key) {
            QVERIFY(writeFile(bench.dir.filePath("nereusd.wavelog"),
                              json({{"server", bench.service.address()}, {"key", key}, {"station", 7}})));
            bench.start();
        };
        bench.service.answer(401, R"({"status":"failed","reason":"missing or wrong api key"})");
        bench.service.answerAlways(201, R"({"status":"created","adif_count":1,"adif_errors":0})");
        start(kKey);
        QTRY_VERIFY(bench.sync->uploads()->stopped());
        start(kKey);
        QTRY_VERIFY(bench.sync->uploads()->stopped());
        QCOMPARE(bench.service.requests.size(), 1);
        start(kOther);
        QTRY_VERIFY(bench.sync->uploads()->status().contains("Up to date"));
        QCOMPARE(bench.service.requests.size(), 2);
    }

    // The system may ask the operator before it answers, and must not hold up
    // the window or the Core meanwhile.
    void theSystemStoreIsUsedElsewhere()
    {
        Bench bench;
        bench.sync = std::make_unique<WavelogSync>(kNoRadio);
        bench.sync->uploads()->setLogbook(&bench.logbook);
        bench.sync->uploads()->setSignIns(SignInStore::forDesktop(), false);
        m_keys->slowMs = 100;
        bench.service.answerAlways(200, kStations);
        QVERIFY(bench.reply({{"do", "signIn"}, {"server", bench.service.address()}, {"key", kKey}, {"station", 3}})
                    .value("ok").toBool());
        QVERIFY(bench.reply({{"do", "set"}, {"enabled", false}}).value("ok").toBool());
        QVERIFY(!bench.sync->uploads()->enabled());
        QCOMPARE(AppSettings::instance().value("Wavelog/Uploads").toString(), "False");
        // Asked one after the other without waiting, and done so.
        int answers = 0;
        for (const QJsonObject& request : {QJsonObject{{"do", "set"}, {"enabled", true}}, QJsonObject{{"do", "signOut"}}}) {
            QJsonObject whole = request;
            whole.insert("request", "service");
            whole.insert("service", "wavelog");
            bench.logbook.request(whole, LogDevice("Phone", "phone"), this, [&](const QJsonObject&) { ++answers; });
        }
        QTRY_COMPARE(answers, 2);
        QVERIFY(bench.sync->key().isEmpty());
        QVERIFY(m_keys->held.isEmpty());
        QVERIFY(!WavelogCredentials::remembered());
        QCOMPARE(m_keys->onMain.load(), 0);
        QVERIFY(m_keys->elsewhere.load() >= 4);
    }

    void aStoreThatFailsKeepsTheOneInUse()
    {
        Bench bench;
        bench.sync = std::make_unique<WavelogSync>(kNoRadio);
        bench.sync->uploads()->setLogbook(&bench.logbook);
        bench.sync->uploads()->setSignIns(SignInStore::forDesktop(), false);
        bench.service.answerAlways(200, kStations);
        const auto signIn = [&](const char* key) {
            return bench.reply({{"do", "signIn"}, {"server", bench.service.address()}, {"key", key}, {"station", 3}});
        };
        QVERIFY(signIn(kKey).value("ok").toBool());
        const QString destination = bench.sync->uploads()->destination();
        m_keys->locked = true;
        const QJsonObject failed = signIn(kOther);
        QVERIFY(!failed.value("ok").toBool(true));
        QVERIFY(failed.value("reason").toString().contains("still in use"));
        QVERIFY(!bench.reply({{"do", "set"}, {"enabled", false}}).value("ok").toBool(true));
        QVERIFY(!bench.reply({{"do", "signOut"}}).value("ok").toBool(true));
        QCOMPARE(bench.sync->key(), kKey);
        QCOMPARE(bench.sync->uploads()->destination(), destination);
        m_keys->locked = false;
        QCOMPARE(SignInStore::forDesktop()->read("wavelog")->secret, kKey);

        // A device that is removed while its sign-in is being tried.
        const auto removed = std::make_shared<std::atomic<bool>>(false);
        LogDevice phone("Phone", "phone");
        phone.removed = removed;
        bool answered = false;
        QTRY_VERIFY(!bench.sync->uploads()->busy());
        const qsizetype before = bench.service.requests.size();
        bench.logbook.request({{"request", "service"}, {"service", "wavelog"}, {"do", "signIn"},
                               {"server", bench.service.address()}, {"key", kOther}, {"station", 3}},
                              phone, this, [&](const QJsonObject& reply) { answered = !reply.value("ok").toBool(true); });
        *removed = true;
        QTRY_VERIFY(answered);
        QCOMPARE(bench.service.requests.size(), before + 1);
        QCOMPARE(bench.sync->key(), kKey);
        QCOMPARE(SignInStore::forDesktop()->read("wavelog")->secret, kKey);
    }

    void aNewKeyResumesLiveUpdatesAndSigningOutEndsThem()
    {
        Bench bench;
        bench.sync = std::make_unique<WavelogSync>(
            [] { return std::optional(WavelogRadio{{14205000, "USB", 'A'}, std::nullopt}); });
        bench.sync->uploads()->setLogbook(&bench.logbook);
        bench.sync->uploads()->setSignIns(SignInStore::forDesktop(), false);
        bench.service.answer(403, R"({"status":"failed","reason":"API key does not have write permissions"})");
        bench.sync->configure(bench.service.address(), "Desk", kKey, true);
        AppSettings::instance().setValue("Wavelog/Enabled", "True");
        QTRY_VERIFY(bench.sync->keyIsRefused());
        QVERIFY(!bench.sync->enabled() && bench.sync->wanted());
        bench.service.answer(200, kStations);
        bench.service.answerAlways(200, R"({"status":"success"})");
        QVERIFY(bench.reply({{"do", "signIn"}, {"server", bench.service.address()}, {"key", kOther}, {"station", 3}})
                    .value("ok").toBool());
        QTRY_VERIFY(!bench.sync->lastUpdate().isEmpty());
        QVERIFY(bench.sync->enabled());
        QVERIFY(bench.reply({{"do", "signOut"}}).value("ok").toBool());
        QVERIFY(!bench.sync->enabled() && !bench.sync->wanted());
        QVERIFY(AppSettings::instance().value("Wavelog/Enabled").toString() != "True");
    }

    void aSignInIsTriedBeforeItIsUsed()
    {
        const LogCapture log;
        Bench bench;
        bench.start();
        QStringList replies;
        const auto ask = [&](const QJsonObject& request) {
            replies << bench.ask(request);
            return QJsonDocument::fromJson(replies.last().toUtf8()).object();
        };
        const QString server = bench.service.address("/hidden-attic");
        QCOMPARE(ask({{"do", "state"}}).value("state").toString(), "off");
        bench.service.answer(200, kStations);
        const QJsonObject tried = ask({{"do", "test"}, {"server", server}, {"key", kKey}});
        QVERIFY(tried.value("ok").toBool());
        QCOMPARE(tried.value("stations")[0]["id"].toInt(), 3);
        QVERIFY(bench.sync->key().isEmpty());
        QVERIFY(!QFile::exists(bench.bin()));

        bench.service.answer(200, kStations);
        QVERIFY(ask({{"do", "signIn"}, {"server", server}, {"key", kKey}, {"station", 3}}).value("ok").toBool());
        QCOMPARE(readByVersion1(bench.bin()).key, kKey);
        QVERIFY(bench.sync->uploads()->enabled());
        QTRY_VERIFY(!bench.sync->uploads()->busy() && bench.sync->uploads()->status().contains("Up to date"));
        const QString destination = bench.sync->uploads()->destination();
        const QByteArray kept = [&] { QFile f(bench.bin()); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }();

        // None of these may change what is in use.
        const auto refusedToo = [&](const QJsonObject& request) {
            const QJsonObject out = ask(request);
            QFile f(bench.bin());
            return !out.value("ok").toBool(true) && !out.value("reason").toString().isEmpty() && f.open(QIODevice::ReadOnly)
                && f.readAll() == kept && bench.sync->key() == kKey && !bench.sync->keyIsRefused()
                && bench.sync->uploads()->destination() == destination;
        };
        for (const char* what : {"test", "signIn"}) {
            bench.service.answer(401, R"({"status":"failed","reason":"missing api key"})");
            QVERIFY(refusedToo({{"do", what}, {"server", server}, {"key", kOther}, {"station", 3}}));
            QVERIFY(replies.last().contains("Wavelog refused the key."));
            bench.service.answer(503, "{}");
            QVERIFY(refusedToo({{"do", what}, {"server", server}, {"key", kOther}, {"station", 3}}));
            bench.service.answer(200, "<html>Login</html>");
            QVERIFY(refusedToo({{"do", what}, {"server", server}, {"key", kOther}, {"station", 3}}));
            const qsizetype before = bench.service.requests.size();
            QVERIFY(refusedToo({{"do", what}, {"server", "http://log.example"}, {"key", kOther}, {"station", 3}}));
            QVERIFY(refusedToo({{"do", what}, {"server", server}, {"key", ""}, {"station", 3}}));
            QCOMPARE(bench.service.requests.size(), before);
        }
        bench.service.answer(200, kStations);
        QVERIFY(refusedToo({{"do", "signIn"}, {"server", server}, {"key", kOther}, {"station", 8}}));
        QVERIFY(refusedToo({{"do", "set"}, {"station", -1}}));
        QVERIFY(refusedToo({{"do", "read"}}));

        const QJsonObject state = ask({{"do", "state"}});
        QCOMPARE(state.value("state").toString(), "ok");
        QCOMPARE(state.value("address").toString(), "127.0.0.1");
        QCOMPARE(state.value("station").toInt(), 3);
        QVERIFY(state.value("signedIn").toBool());

        QVERIFY(ask({{"do", "signOut"}}).value("ok").toBool());
        QVERIFY(bench.sync->key().isEmpty());
        QVERIFY(!QFile::exists(bench.bin()));
        QVERIFY(!ask({{"do", "retry"}}).value("ok").toBool(true));

        // Services this Core does not run, and no service at all.
        QCOMPARE(ask({{"service", "eqsl"}, {"do", "state"}}).value("state").toString(), "off");
        QVERIFY(!ask({{"service", "eqsl"}, {"do", "signIn"}, {"key", kKey}}).value("ok").toBool(true));
        QVERIFY(ask({{"service", "invented"}, {"do", "state"}}).contains("error"));

        for (const QString& reply : std::as_const(replies)) {
            for (const char* word : {kKey, kOther, "hidden-attic"}) { QVERIFY2(!reply.contains(word), qPrintable(reply)); }
        }
        for (const char* word : {kKey, kOther, "hidden-attic"}) { QVERIFY(!log.all().contains(word)); }
    }

private:
    static void clearSettings()
    {
        for (const char* key : {"Wavelog/CredentialId", "Wavelog/Enabled", "Wavelog/Server", "Wavelog/UploadServer",
                                "Wavelog/StationId", "Wavelog/StationLabel", "Wavelog/Uploads", "Logbook/QrzSignInId"}) {
            AppSettings::instance().remove(key);
        }
    }
    ServiceReply send(ServiceHttp& http, const QNetworkRequest& request, const QByteArray& verb = "GET",
                      const QByteArray& body = {})
    {
        std::optional<ServiceReply> out;
        http.send(request, verb, body, this, [&](const ServiceReply& reply) { out = reply; });
        if (out || !QTest::qWaitFor([&] { return out.has_value(); }, 30000)) { qFatal("no reply, or too soon"); }
        return *out;
    }
    std::shared_ptr<FakeKeys> m_keys;
};

QTEST_GUILESS_MAIN(TestLogbookSignIns)
#include "tst_logbook_sign_ins.moc"
