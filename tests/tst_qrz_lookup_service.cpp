// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests for QRZ lookups on the Core.
#include "core/LogbookStore.h"
#include "core/logbook/LogbookService.h"
#include "core/qrz/QrzLookupService.h"
#include "fakes/FakeHttpService.h"
#include "photo/SmallPhoto.h"

#include <QBuffer>
#include <QImage>
#include <QJsonDocument>
#include <QMutex>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QUrlQuery>
#include <QtEndian>
#include <QtTest>

#include <atomic>

using namespace NereusSDR;
using NereusSDR::Test::FakeHttpService;

namespace {

constexpr auto kUser = "K1ABC";
constexpr auto kPassword = "walrus+lantern";
constexpr auto kSession = "pickleorbit";

QByteArray xml(const QByteArray& inside)
{
    return "<?xml version=\"1.0\" ?><QRZDatabase version=\"1.34\">" + inside + "</QRZDatabase>";
}
QByteArray session(const QByteArray& more = {})
{
    return "<Session><Key>" + QByteArray(kSession) + "</Key>" + more + "</Session>";
}
QByteArray station(const QByteArray& call, const QByteArray& more = {})
{
    return xml("<Callsign><call>" + call + "</call><fname>Invented</fname><name>Person</name><addr1>1 Test Lane</addr1>"
               "<addr2>Sampletown</addr2><state>CT</state><country>United States</country><grid>FN31</grid><lat>41.5</lat>"
               "<lon>-72.5</lon><class>E</class><born>1960</born><lotw>1</lotw><eqsl>0</eqsl><qslmgr>direct</qslmgr>"
               + more + "</Callsign>" + session());
}
const QByteArray kLogin = xml(session());
const QByteArray kRefused = xml("<Session><Error>Username/password incorrect </Error></Session>");
const QByteArray kExpired = xml("<Session><Error>Session Timeout</Error></Session>");
const QByteArray kMissing = xml(session("<Error>Not found: K1ZZZ</Error>"));

QString words(ServiceProblem problem) { return problemText("qrz", problem, 0); }

// Everything that the program logs.
QMutex s_mutex;
QString s_logged;
QtMessageHandler s_before{nullptr};
void capture(QtMsgType type, const QMessageLogContext& context, const QString& text)
{
    {
        const QMutexLocker lock(&s_mutex);
        s_logged += text + '\n';
    }
    if (s_before) { s_before(type, context, text); }
}

// Outlives the service, as a file or the system's store does.
struct Shelf {
    std::optional<SignIn> kept;
    bool fails{false};
};
struct FakeStore final : SignInStore {
    explicit FakeStore(std::shared_ptr<Shelf> shelf) : m_shelf(std::move(shelf)) {}
    std::optional<SignIn> read(const QString&) override { return m_shelf->kept; }
    bool write(const QString& service, const SignIn& signIn) override
    {
        if (m_shelf->fails || service != "qrz") { return false; }
        m_shelf->kept = signIn;
        return true;
    }
    bool forget(const QString&) override
    {
        m_shelf->kept.reset();
        return true;
    }
    std::shared_ptr<Shelf> m_shelf;
};

struct Bench {
    QTemporaryDir dir;
    FakeHttpService qrz, photos;
    std::shared_ptr<Shelf> shelf = std::make_shared<Shelf>();
    std::unique_ptr<LogbookService> logbook;
    std::unique_ptr<QrzLookupService> service;
    QList<QHostAddress> places{QHostAddress("93.184.216.34")};

    explicit Bench(bool signedIn = true)
    {
        if (signedIn) { shelf->kept = SignIn{kUser, kPassword, {}}; }
        start();
    }
    void start()
    {
        service.reset();
        logbook = std::make_unique<LogbookService>(
            LogbookPlaces{dir.filePath("station-logbook.sqlite"), dir.filePath("backups"), dir.path()},
            [] { return QDateTime::currentDateTime(); });
        service = std::make_unique<QrzLookupService>(logbook.get(), std::make_unique<FakeStore>(shelf));
        service->setEndpointForTest(QUrl(qrz.address("/xml/current/")));
        service->setPhotosForTest(QUrl(photos.address()), [this](const QString&) { return places; });
    }
    // As a paired device asks, and as the text that it gets.
    void send(QJsonObject request, const LogDevice& device, std::function<void(QString)> done)
    {
        request.insert("v", 2);
        logbook->exchange(QString::fromUtf8(QJsonDocument(request).toJson()), device, {}, logbook.get(),
                          [done](const QString& reply, bool) { done(reply); });
    }
    QJsonObject ask(const QJsonObject& request, const LogDevice& device = LogDevice("Phone", "phone"))
    {
        std::optional<QString> out;
        send(request, device, [&](const QString& reply) { out = reply; });
        if (!QTest::qWaitFor([&] { return out.has_value(); }, 30000)) { qFatal("no answer"); }
        said += *out;
        return QJsonDocument::fromJson(out->toUtf8()).object();
    }
    QJsonObject lookup(const QString& call, bool photo = false)
    {
        return ask({{"type", "lookup"}, {"call", call}, {"photo", photo}});
    }
    QJsonObject qrzDoes(const QString& what, QJsonObject more = {})
    {
        more.insert("type", "service");
        more.insert("service", "qrz");
        more.insert("do", what);
        return ask(more);
    }
    int logins() const
    {
        return int(std::count_if(qrz.requests.cbegin(), qrz.requests.cend(),
                                 [](const FakeHttpService::Request& request) { return request.path.contains("password="); }));
    }
    QString said; // To the devices.
};

QByteArray picture(const QSize& size, const char* format, bool noise = false)
{
    QImage image(size, QImage::Format_ARGB32);
    image.fill(QColor(200, 30, 30));
    if (noise) {
        QRandomGenerator random(1);
        for (int y = 0; y < size.height(); ++y) {
            random.fillRange(reinterpret_cast<quint32*>(image.scanLine(y)), size.width());
        }
        image = image.convertToFormat(QImage::Format_RGB32);
    }
    QByteArray out;
    QBuffer buffer(&out);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, format)) { qFatal("no picture"); }
    return out;
}

// A whole PNG, but for the size it says it has.
QByteArray pngThatSays(quint32 width, quint32 height)
{
    QByteArray png = picture({4, 4}, "PNG");
    qToBigEndian(width, png.data() + 16);
    qToBigEndian(height, png.data() + 20);
    quint32 crc = 0xFFFFFFFF;
    for (int i = 12; i < 29; ++i) {
        crc ^= quint8(png.at(i));
        for (int bit = 0; bit < 8; ++bit) { crc = (crc >> 1) ^ (crc & 1 ? 0xEDB88320 : 0); }
    }
    qToBigEndian(~crc, png.data() + 29);
    return png;
}

} // namespace

class TestQrzLookupService : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        s_before = qInstallMessageHandler(capture);
        QrzLookupService::setPhotoMaker(smallPhoto);
    }
    void cleanupTestCase()
    {
        qInstallMessageHandler(s_before);
        QVERIFY(!s_logged.contains("walrus") && !s_logged.contains(kSession));
    }

    void twoDevicesOneRequest()
    {
        Bench bench;
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, station("K1ABCD", "<image>https://photos.example/a.jpg</image>"));
        QStringList replies;
        for (const char* const name : {"Phone", "Tablet"}) {
            bench.send({{"type", "lookup"}, {"call", " k1abcd"}, {"photo", false}}, LogDevice(name, name),
                       [&](const QString& reply) { replies << reply; });
        }
        QTRY_COMPARE_WITH_TIMEOUT(replies.size(), 2, 30000);
        QCOMPARE(replies.at(0), replies.at(1));
        const QJsonObject reply = QJsonDocument::fromJson(replies.at(0).toUtf8()).object();
        QCOMPARE(reply.value("type").toString(), "lookup");
        QVERIFY(reply.value("ok").toBool() && reply.value("found").toBool());
        QCOMPARE(reply.value("source").toString(), "qrz");
        QCOMPARE(reply.value("problem").toString(), "");
        const QJsonObject record = reply.value("record").toObject();
        const QJsonObject expected{
            {"call", "K1ABCD"}, {"name", "Invented Person"}, {"street", "1 Test Lane"}, {"city", "Sampletown"},
            {"state", "CT"}, {"county", ""}, {"country", "United States"}, {"grid", "FN31"}, {"lat", "41.5"},
            {"lon", "-72.5"}, {"class", "E"}, {"born", "1960"}, {"email", ""}, {"web", ""}, {"qslVia", "direct"},
            {"lotw", "yes"}, {"eqsl", "no"}, {"mailQsl", ""}, {"photoUrl", "https://photos.example/a.jpg"},
            {"attn", ""}, {"zip", ""}, {"previousCall", ""}};
        QCOMPARE(record, expected);
        const QJsonObject again = bench.lookup("K1ABCD");
        QCOMPARE(again.value("source").toString(), "cache");
        QCOMPARE(again.value("record").toObject(), expected);
        QCOMPARE(bench.qrz.requests.size(), 2);
        QCOMPARE(QUrlQuery(QUrl(bench.qrz.requests.at(1).path)).queryItemValue("callsign"), "K1ABCD");
        QVERIFY(bench.qrz.requests.at(0).head.toLower().contains("\r\naccept-language: en\r\n"));
        // Not a callsign.
        for (const char* const bad : {"", "K1", "K1ABC&s=1", "K1ABCDEFGHIJKLMNOPQRSTU"}) {
            QVERIFY(!bench.lookup(bad).value("ok").toBool(true));
        }
        QCOMPARE(bench.qrz.requests.size(), 2);
    }

    void anExpiredSessionSignsInAgainOnce()
    {
        Bench bench;
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, station("K1ABCD"));
        bench.qrz.answer(200, kExpired);
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, station("K1ABCE"));
        QVERIFY(bench.lookup("K1ABCD").value("found").toBool());
        QVERIFY(bench.lookup("K1ABCE").value("found").toBool());
        QCOMPARE(bench.logins(), 2);
        QCOMPARE(bench.qrz.requests.size(), 5);
        bench.qrz.answer(200, kExpired);
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, kExpired);
        QCOMPARE(bench.lookup("K1ABCF").value("problem").toString(), words(ServiceProblem::BadAnswer));
        QCOMPARE(bench.qrz.requests.size(), 8);
    }

    void notFoundIsKeptAndNoError()
    {
        Bench bench;
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, kMissing);
        for (const char* const source : {"qrz", "cache"}) {
            const QJsonObject reply = bench.lookup("K1ZZZ");
            QVERIFY(reply.value("ok").toBool());
            QVERIFY(!reply.value("found").toBool(true));
            QCOMPARE(reply.value("problem").toString(), "");
            QCOMPARE(reply.value("source").toString(), source);
        }
        QCOMPARE(bench.qrz.requests.size(), 2);
    }

    // The client keeps answers of its own, so one can come without a request.
    void anAnswerIsAboutTheStationThatWasAsked()
    {
        Bench bench;
        bench.service->setMostKeptForTest(1);
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, station("K1ABC"));
        bench.qrz.answer(200, station("W9QXY"));
        QCOMPARE(bench.lookup("K1ABC").value("record").toObject().value("call").toString(), "K1ABC");
        QCOMPARE(bench.lookup("W9QXY").value("record").toObject().value("call").toString(), "W9QXY");
        QCOMPARE(bench.lookup("K1ABC").value("record").toObject().value("call").toString(), "K1ABC");
        QCOMPARE(bench.qrz.requests.size(), 3);
    }

    // The password does not go again with every callsign.
    void aSignInThatIsTurnedAwayRests_data()
    {
        QTest::addColumn<int>("status");
        QTest::newRow("forbidden") << 403;
        QTest::newRow("elsewhere") << 302;
    }
    void aSignInThatIsTurnedAwayRests()
    {
        QFETCH(int, status);
        Bench bench;
        bench.qrz.answerAlways(status, "no");
        QVERIFY(!bench.lookup("K1ABC").value("ok").toBool(true));
        QVERIFY(!bench.lookup("W9QXY").value("ok").toBool(true));
        QCOMPARE(bench.qrz.requests.size(), 1);
    }

    void aWrongPasswordIsTriedOnce()
    {
        Bench bench;
        bench.qrz.answerAlways(200, kRefused);
        const QJsonObject reply = bench.lookup("K1ABCD");
        QVERIFY(!reply.value("ok").toBool(true) && !reply.value("found").toBool(true));
        QVERIFY(reply.value("signedIn").toBool());
        QCOMPARE(reply.value("problem").toString(), words(ServiceProblem::PasswordRefused));
        QCOMPARE(bench.lookup("K1ABCE").value("problem").toString(), words(ServiceProblem::PasswordRefused));
        QVERIFY(!bench.qrzDoes("test").value("ok").toBool(true));
        QVERIFY(!bench.qrzDoes("retry").value("ok").toBool(true));
        QCOMPARE(bench.qrz.requests.size(), 1);
        // Also after a restart.
        bench.start();
        QCOMPARE(bench.qrzDoes("state").value("state").toString(), "broken");
        QCOMPARE(bench.lookup("K1ABCD").value("problem").toString(), words(ServiceProblem::PasswordRefused));
        QCOMPARE(bench.qrz.requests.size(), 1);
        // A new one is tried at once, and does not have to sign in twice.
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, station("K1ABCD"));
        QVERIFY(bench.qrzDoes("signIn", {{"user", kUser}, {"password", "walrus two"}}).value("ok").toBool());
        QVERIFY(bench.lookup("K1ABCD").value("found").toBool());
        QCOMPARE(bench.qrz.requests.size(), 3);
        QCOMPARE(bench.qrzDoes("state").value("state").toString(), "ok");
        QVERIFY(!bench.said.contains("walrus") && !bench.said.contains(kSession) && !bench.said.contains("xmldata"));
    }

    void signInIsTriedBeforeItIsKept()
    {
        Bench bench(false);
        QJsonObject state = bench.qrzDoes("state");
        QCOMPARE(state.value("state").toString(), "off");
        QVERIFY(!state.value("signedIn").toBool(true) && state.value("canSignIn").toBool());
        const QJsonObject none = bench.lookup("K1ABCD");
        QVERIFY(!none.value("ok").toBool(true) && !none.value("signedIn").toBool(true));
        QCOMPARE(bench.qrz.requests.size(), 0);

        const QJsonObject first{{"user", kUser}, {"password", kPassword}};
        bench.qrz.answer(200, kRefused);
        QCOMPARE(bench.qrzDoes("signIn", first).value("reason").toString(), words(ServiceProblem::PasswordRefused));
        QVERIFY(!bench.shelf->kept);
        bench.qrz.answer(200, kLogin);
        QVERIFY(bench.qrzDoes("test", first).value("ok").toBool());
        QVERIFY(!bench.shelf->kept);
        // A device that was removed meanwhile.
        const auto gone = std::make_shared<std::atomic<bool>>(false);
        LogDevice removed("Phone", "phone");
        removed.removed = gone;
        std::optional<QString> late;
        bench.qrz.answer(200, kLogin);
        // As soon as QRZ is asked, and before its answer is read.
        const qsizetype before = bench.qrz.requests.size();
        QTimer watch;
        connect(&watch, &QTimer::timeout, this, [&] { *gone = *gone || bench.qrz.requests.size() > before; });
        watch.start(0);
        bench.send({{"type", "service"}, {"service", "qrz"}, {"do", "signIn"}, {"user", kUser}, {"password", kPassword}},
                   removed, [&](const QString& reply) { late = reply; });
        QTRY_VERIFY_WITH_TIMEOUT(late.has_value(), 30000);
        QVERIFY(*gone && !bench.shelf->kept);
        watch.stop();

        bench.qrz.answer(200, kLogin);
        QVERIFY(bench.qrzDoes("signIn", first).value("ok").toBool());
        QVERIFY(bench.shelf->kept && bench.shelf->kept->user == kUser && bench.shelf->kept->secret == kPassword);
        // One that fails leaves the one in use.
        bench.qrz.answer(200, kRefused);
        QVERIFY(!bench.qrzDoes("signIn", {{"user", kUser}, {"password", "walrus three"}}).value("ok").toBool(true));
        QCOMPARE(bench.shelf->kept->secret, kPassword);
        bench.qrz.answer(200, station("K1ABCD"));
        QVERIFY(bench.lookup("K1ABCD").value("found").toBool());
        QVERIFY(bench.qrzDoes("signOut").value("ok").toBool());
        QVERIFY(!bench.shelf->kept);
        QVERIFY(!bench.lookup("K1ABCD").value("signedIn").toBool(true)); // Nothing from before either.
        QVERIFY(!bench.said.contains("walrus") && !bench.said.contains(kSession));
    }

    void answersThatCannotBeUsed_data()
    {
        QTest::addColumn<QByteArray>("raw");
        QTest::addColumn<int>("problem");
        const auto row = [](const char* name, const QByteArray& raw, ServiceProblem problem) {
            QTest::newRow(name) << raw << int(problem);
        };
        const auto page = [](const QByteArray& body) {
            return "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
        };
        using P = ServiceProblem;
        row("cut short", page(station("K1ABCD").left(150)), P::BadAnswer);
        row("damaged", page(station("K1ABCD").replace("</fname>", "</fnam>")), P::BadAnswer);
        row("not HTTP", "hello", P::BadAnswer);
        row("another page", page("<html><body>Sign in to this network</body></html>"), P::BadAnswer);
        row("empty", page(""), P::BadAnswer);
        row("moved", "HTTP/1.1 302 Moved\r\nLocation: http://127.0.0.1:1/\r\nContent-Length: 0\r\n\r\n", P::BadAnswer);
        row("server error", "HTTP/1.1 503 No\r\nContent-Length: 0\r\n\r\n", P::NoAnswer);
        row("stops halfway", "HTTP/1.1 200 OK\r\nContent-Length: 900\r\n\r\n<?xml", P::NoAnswer);
        row("QRZ gives no service", page(xml("<Session><Error>Connection refused</Error></Session>")), P::NoAnswer);
        row("subscription", page(xml(session("<Error>A subscription is required</Error>"))), P::SubscriptionEnded);
    }
    void answersThatCannotBeUsed()
    {
        QFETCH(QByteArray, raw);
        QFETCH(int, problem);
        Bench bench;
        bench.qrz.answer(200, kLogin);
        bench.qrz.answerRaw(raw);
        bench.qrz.answerAlways(200, xml("<Session><Error>Session Timeout</Error></Session>"));
        const QJsonObject reply = bench.lookup("K1ABCD");
        QVERIFY(!reply.value("ok").toBool(true) && !reply.value("found").toBool(true));
        QCOMPARE(reply.value("problem").toString(), words(ServiceProblem(problem)));
        QCOMPARE(reply.value("reason"), reply.value("problem"));
        // It is not kept.
        bench.qrzDoes("retry");
        bench.qrz.answer(200, station("K1ABCD"));
        const QJsonObject next = bench.lookup("K1ABCD");
        QVERIFY(next.value("found").toBool() || next.value("problem").toString() != words(ServiceProblem::PasswordRefused));
    }

    void aSessionThatIsNotGivenIsNotAskedForEachTime()
    {
        Bench bench;
        bench.qrz.answerAlways(200, xml("<Session><Error>Too many sessions</Error></Session>"));
        for (const char* const call : {"K1ABCD", "K1ABCE"}) {
            QCOMPARE(bench.lookup(call).value("problem").toString(), words(ServiceProblem::BadAnswer));
        }
        QCOMPARE(bench.logins(), 1);
        QVERIFY(bench.qrzDoes("retry").value("ok").toBool());
        bench.lookup("K1ABCD");
        QCOMPARE(bench.logins(), 2);
    }

    void withoutASubscription()
    {
        Bench bench;
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, xml("<Callsign><call>K1ABCD</call><fname>Invented</fname></Callsign>"
                                  + session("<SubExp>non-subscriber</SubExp>")));
        const QJsonObject reply = bench.lookup("K1ABCD");
        QVERIFY(reply.value("ok").toBool() && reply.value("found").toBool());
        QCOMPARE(reply.value("problem").toString(), words(ServiceProblem::SubscriptionEnded));
        QCOMPARE(reply.value("record")["name"].toString(), "Invented");
    }

    void noServiceOnThisCore()
    {
        Bench bench;
        bench.service.reset();
        const QJsonObject reply = bench.lookup("K1ABCD");
        QVERIFY(!reply.value("ok").toBool(true));
        QCOMPARE(reply.value("reason").toString(), "QRZ is not set up on this Core.");
        bench.service = std::make_unique<QrzLookupService>(bench.logbook.get(), nullptr);
        QVERIFY(!bench.lookup("K1ABCD").value("signedIn").toBool(true));
        QVERIFY(!bench.qrzDoes("state").value("canSignIn").toBool(true));
        QVERIFY(!bench.qrzDoes("signIn", {{"user", kUser}, {"password", kPassword}}).value("ok").toBool(true));
        QCOMPARE(bench.qrz.requests.size(), 0);
    }

    void aPhotoIsMadeSmall()
    {
        Bench bench;
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, station("K1ABCD", "<image>//photos.example/a/b.png</image>"));
        bench.photos.answer(200, picture({1600, 800}, "PNG", true), "Content-Type: image/png\r\n");
        const QJsonObject reply = bench.lookup("K1ABCD", true);
        QVERIFY(reply.value("ok").toBool() && !reply.contains("record"));
        const QByteArray jpeg = QByteArray::fromBase64(reply.value("photo").toString().toLatin1());
        QVERIFY(jpeg.startsWith("\xFF\xD8\xFF"));
        QVERIFY(jpeg.size() <= 96 * 1024);
        QCOMPARE(QImage::fromData(jpeg).size(), QSize(480, 240));
        QCOMPARE(bench.photos.requests.size(), 1);
        QCOMPARE(bench.photos.requests.first().path, "/a/b.png");
        QVERIFY(!bench.photos.requests.first().head.contains(kSession));
        // The second device gets the same one, and nobody is asked again.
        QCOMPARE(bench.lookup("K1ABCD", true).value("photo"), reply.value("photo"));
        QCOMPARE(bench.photos.requests.size(), 1);
        QCOMPARE(bench.qrz.requests.size(), 2);
    }

    void picturesThatAreTaken()
    {
        // Not made larger, and see-through is white.
        QImage clear(20, 10, QImage::Format_ARGB32);
        clear.fill(Qt::transparent);
        QByteArray png;
        QBuffer buffer(&png);
        QVERIFY(buffer.open(QIODevice::WriteOnly) && clear.save(&buffer, "PNG"));
        const QImage white = QImage::fromData(smallPhoto(png));
        QCOMPARE(white.size(), QSize(20, 10));
        QVERIFY(qGray(white.pixel(5, 5)) > 250);
        QCOMPARE(QImage::fromData(smallPhoto(picture({500, 4000}, "JPEG"))).size(), QSize(60, 480));
        // One pixel, from the GIF89a specification.
        const QByteArray gif = QByteArray::fromHex("47494638396101000100800000ffffff00000021f90401000000002c00000000010001000002024401003b");
        QCOMPARE(QImage::fromData(smallPhoto(gif)).size(), QSize(1, 1));
        QVERIFY(smallPhoto(picture({20, 20}, "BMP")).isEmpty());
        QVERIFY(smallPhoto(pngThatSays(60000, 60000)).isEmpty());
    }

    void photosThatAreRefused_data()
    {
        QTest::addColumn<QByteArray>("address");
        QTest::addColumn<QByteArray>("type");
        QTest::addColumn<QByteArray>("body");
        QTest::addColumn<QString>("place");
        QTest::addColumn<int>("requests");
        const QByteArray good = "https://photos.example/a.jpg";
        const QByteArray jpeg = picture({20, 20}, "JPEG");
        const QString there = "93.184.216.34";
        QTest::newRow("40 MB") << good << QByteArray("image/jpeg") << QByteArray(jpeg + QByteArray(40 * 1024 * 1024, 'x')) << there << 1;
        QTest::newRow("60,000 px") << good << QByteArray("image/png") << pngThatSays(60000, 60000) << there << 1;
        QTest::newRow("HTML called an image") << good << QByteArray("image/jpeg") << QByteArray("<html>photo</html>") << there << 1;
        QTest::newRow("an image called HTML") << good << QByteArray("text/html") << jpeg << there << 1;
        QTest::newRow("SVG") << good << QByteArray("image/svg+xml") << QByteArray("<svg/>") << there << 1;
        QTest::newRow("http") << QByteArray("http://photos.example/a.jpg") << QByteArray("image/jpeg") << jpeg << there << 0;
        QTest::newRow("with a name in it") << QByteArray("https://a:b@photos.example/a.jpg") << QByteArray("image/jpeg") << jpeg << there << 0;
        QTest::newRow("this computer") << QByteArray("https://127.0.0.1/a.jpg") << QByteArray("image/jpeg") << jpeg << there << 0;
        QTest::newRow("this computer by http") << QByteArray("http://127.0.0.1/a.jpg") << QByteArray("image/jpeg") << jpeg << there << 0;
        QTest::newRow("this computer in IPv6") << QByteArray("https://[::1]/a.jpg") << QByteArray("image/jpeg") << jpeg << there << 0;
        QTest::newRow("a name for the router") << good << QByteArray("image/jpeg") << jpeg << QString("192.168.1.1") << 0;
        QTest::newRow("a file") << QByteArray("file:///etc/hosts") << QByteArray("image/jpeg") << jpeg << there << 0;
    }
    void photosThatAreRefused()
    {
        QFETCH(QByteArray, address);
        QFETCH(QByteArray, type);
        QFETCH(QByteArray, body);
        QFETCH(QString, place);
        QFETCH(int, requests);
        Bench bench;
        bench.places = {QHostAddress("93.184.216.34"), QHostAddress(place)};
        bench.qrz.answer(200, kLogin);
        bench.qrz.answer(200, station("K1ABCD", "<image>" + address + "</image>"));
        bench.photos.answer(200, body, "Content-Type: " + type + "\r\n");
        const QJsonObject reply = bench.lookup("K1ABCD", true);
        QVERIFY(reply.value("ok").toBool());
        QVERIFY(reply.value("photo").isString());
        QCOMPARE(reply.value("photo").toString(), "");
        QVERIFY(!reply.contains("reason") && !reply.contains("problem"));
        QCOMPARE(bench.photos.requests.size(), requests);
    }

    void onlyTheInternetIsPublic()
    {
        for (const char* const good : {"8.8.8.8", "93.184.216.34", "172.32.0.1", "2606:4700::1111", "::ffff:8.8.8.8",
                                       "64:ff9b::808:808"}) {
            QVERIFY2(QrzLookupService::isPublic(QHostAddress(good)), good);
        }
        for (const char* const bad : {"0.0.0.0", "10.1.2.3", "100.64.0.1", "127.0.0.1", "169.254.169.254", "172.16.0.1",
                                      "172.31.255.255", "192.168.1.1", "198.18.0.1", "224.0.0.1", "255.255.255.255", "::",
                                      "::1", "fe80::1", "fd00::1", "ff02::1", "::ffff:192.168.1.1", "64:ff9b::c0a8:101",
                                      "2002:c0a8:101::1", "2001:db8::1", ""}) {
            QVERIFY2(!QrzLookupService::isPublic(QHostAddress(bad)), bad);
        }
    }
};

QTEST_GUILESS_MAIN(TestQrzLookupService)
#include "tst_qrz_lookup_service.moc"
