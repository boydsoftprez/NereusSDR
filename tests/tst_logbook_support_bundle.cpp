// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test of what a support bundle says of the station log.
//
// A log, sign-ins and settings are made of invented words that are found
// nowhere else. Every logbook service runs against its stand-in, with every
// category of the app's log on, and some of them fail. Then a real bundle is
// made and every file in it is searched for the words.
#include "core/AppSettings.h"
#include "core/DxClusterClient.h"
#include "core/LogCategories.h"
#include "core/LogbookStore.h"
#include "core/PotaClient.h"
#include "core/PskReporterClient.h"
#include "core/SpotCollectorClient.h"
#include "core/SpotSourceHost.h"
#include "core/SupportBundle.h"
#include "core/WsjtxClient.h"
#include "core/ZipArchive.h"
#include "core/logbook/EqslService.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LotwService.h"
#include "core/logbook/QrzLogbook.h"
#include "core/logbook/SpotSender.h"
#include "core/logbook/SummitList.h"
#include "core/logbook/TqslRunner.h"
#include "core/logbook/WsjtxLogging.h"
#include "core/qrz/QrzLookupService.h"
#include "fakes/FakeWavelogServer.h"
#include "fakes/WavelogTestLog.h"
#include "fakes/WsjtxPackets.h"
#include "models/RadioModel.h"
#include "models/SpotModel.h"
#include "models/logbook/LocalLogbookAccess.h"

#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QProcess>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QUdpSocket>
#include <QtTest>

using namespace NereusSDR;
using namespace NereusSDR::Test;

namespace {

constexpr int kWaitMs = 30000;

// Whoever reads one of these in a bundle has read the log or a sign-in.
const QStringList kWords{
    "W9QZXK", "DL7QZXW", "JA1QZXV", "OH2QZXU", "G4QZXT", "F5QZXS", "SP5QZXR", "EA3QZXP", // Callsigns
    "Walrusina", "Quillfeather", "marmalade", "lighthouse", "Pickleford", "Gherkin Row", "Turnip Hill",
    "JN58QZ", "Hollyhock", "zebrakettle", "crumpet", "walrus-lantern", "otterkey"};
constexpr auto kMine = "W9QZXK";
constexpr auto kUser = "zebrakettle";
constexpr auto kSecret = "crumpet-9f27";

QMutex s_mutex;
QByteArray s_logged;
QtMessageHandler s_before{nullptr};
void capture(QtMsgType type, const QMessageLogContext& context, const QString& text)
{
    {
        const QMutexLocker lock(&s_mutex);
        s_logged += "[12:00:00.000] INF: " + text.toUtf8() + '\n';
    }
    if (s_before) { s_before(type, context, text); }
}
QByteArray logged()
{
    const QMutexLocker lock(&s_mutex);
    return s_logged;
}

struct FakeStore final : SignInStore {
    explicit FakeStore(const SignIn& signIn) : kept(signIn) {}
    std::optional<SignIn> read(const QString&) override { return kept; }
    bool write(const QString&, const SignIn& signIn) override
    {
        kept = signIn;
        return true;
    }
    bool forget(const QString&) override
    {
        kept.reset();
        return true;
    }
    std::optional<SignIn> kept;
};
std::unique_ptr<SignInStore> signedIn(const QJsonObject& options = {})
{
    return std::make_unique<FakeStore>(SignIn{kUser, kSecret, options});
}

QMap<QString, QString> fieldsOf(const QString& call, const QString& time)
{
    return {{"CALL", call}, {"QSO_DATE", "20261222"}, {"TIME_ON", time}, {"BAND", "20m"}, {"MODE", "FT8"},
            {"STATION_CALLSIGN", kMine}, {"NAME", "Walrusina Quillfeather"}, {"QTH", "Pickleford"},
            {"ADDRESS", "7 Gherkin Row"}, {"COMMENT", "marmalade at the lighthouse"}, {"GRIDSQUARE", "JN58QZ"}};
}

QHash<QString, QByteArray> entriesOf(const QByteArray& zip)
{
    QHash<QString, QByteArray> out;
    const auto entries = ZipArchive::read(zip);
    if (!entries) { return out; }
    for (const ZipEntry& entry : *entries) { out.insert(entry.name, entry.data); }
    return out;
}

// Which words are in any of these files or their names, and where.
QStringList foundIn(const QHash<QString, QByteArray>& files)
{
    QStringList out;
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        for (const QString& word : kWords) {
            if (it.key().contains(word, Qt::CaseInsensitive)) { out << word + " in the name " + it.key(); }
            for (const QByteArray& line : it.value().split('\n')) {
                if (QString::fromUtf8(line).contains(word, Qt::CaseInsensitive)) {
                    out << word + " in " + it.key() + ": " + QString::fromUtf8(line).left(200);
                }
            }
        }
    }
    return out;
}

} // namespace

class TestLogbookSupportBundle : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        s_before = qInstallMessageHandler(capture);
        QStringList all;
        for (const LogCategoryInfo& category : LogManager::instance().categories()) { all << category.id; }
        LogManager::instance().setEnabledList(all);
    }
    void cleanupTestCase()
    {
        LogManager::instance().setEnabledList({});
        qInstallMessageHandler(s_before);
    }

    void withoutALogItSaysSo()
    {
        const auto files = entriesOf(SupportBundle::buildCoreBundle(SupportBundle::gatherInputs(nullptr)));
        QCOMPARE(QJsonDocument::fromJson(files.value("logbook.json")).object().value("note").toString(),
                 "There was no station log here.");
    }

    void countsAndKindsAndNoneOfTheWords()
    {
        // The folder has the operator's name, as a home folder does.
        QTemporaryDir outside;
        const QString home = outside.filePath("Hollyhock");
        QVERIFY(QDir().mkpath(home));
        const QString path = home + "/station-logbook.sqlite";
        makeOldLog(path);

        FakeWavelogServer wavelog;
        wavelog.keys.insert(kKey, {});
        // One that comes into the log, and one that is too large for it.
        for (const int size : {20, 200 * 1024}) {
            wavelog.put({{"call", size > 100 ? "JA1QZXV" : "OH2QZXU"}, {"band", "20m"}, {"mode", "SSB"}, {"freq", "14205500"},
                         {"qso_date", "2026-12-21 14:05:09"}, {"qso_date_off", "2026-12-21 14:05:09"}, {"name", "Walrusina"},
                         {"qth", "Pickleford"}, {"comment", "marmalade " + QString(size, 'x')}});
        }
        Run run(path, QDateTime(QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc()));
        const auto clock = [&run] { return *run.clock; };
        RadioModel model;
        model.setLogbookService(&run.logbook);
        LocalLogbookAccess access;
        access.setService(&run.logbook);

        // The operator's own contacts, one from a file, one corrected and one deleted.
        const QUuid first = run.add("DL7QZXW", fieldsOf("DL7QZXW", "100000"));
        run.add("SP5QZXR", fieldsOf("SP5QZXR", "101000"));
        QCOMPARE(run.apply(LogAction::Edit, first, {{"COMMENT", "lighthouse again"}}).status, ApplyResult::Status::Applied);
        QCOMPARE(run.apply(LogAction::Add, QUuid::createUuid(), fieldsOf("EA3QZXP", "102000"), LogSource::Import).status,
                 ApplyResult::Status::Applied);
        const bool saved = run.inLog<bool>([first](LogbookStore& store) {
            LogQuestion question;
            question.id = QUuid::createUuid();
            question.kind = QuestionKind::SameContact;
            question.contacts = {first, QUuid::createUuid()};
            question.details = {{"call", "DL7QZXW"}, {"comment", "marmalade"}};
            return store.saveQuestion(question)
                && store.saveLocation({{"id", "home"}, {"name", "Turnip Hill"}, {"callsign", kMine}, {"grid", "JN58QZ"}});
        });
        QVERIFY(saved);

        // Wavelog.
        run.use(wavelog);
        QVERIFY(run.ask({{"do", "firstLook"}}).value("ok").toBool());
        wavelog.faultyCall = "SP5QZXR"; // Which it cannot take.
        run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}});
        run.idle();

        // QRZ knows one station, and then has another password.
        FakeHttpService qrz;
        qrz.answerAlways(200, "<?xml version=\"1.0\" ?><QRZDatabase version=\"1.34\"><Session><Error>Username/password incorrect "
                              "for zebrakettle</Error></Session></QRZDatabase>");
        const QByteArray session = "<Session><Key>otterkey</Key></Session></QRZDatabase>";
        qrz.answer(200, "<?xml version=\"1.0\" ?><QRZDatabase version=\"1.34\">" + session);
        qrz.answer(200, "<?xml version=\"1.0\" ?><QRZDatabase version=\"1.34\"><Callsign><call>DL7QZXW</call>"
                        "<fname>Walrusina</fname><name>Quillfeather</name><addr1>7 Gherkin Row</addr1>"
                        "<addr2>Pickleford</addr2></Callsign>" + session);
        QrzLookupService lookups(&run.logbook, signedIn());
        lookups.setEndpointForTest(QUrl(qrz.address("/xml/current/")));
        QVERIFY(run.ask({{"request", "lookup"}, {"call", "DL7QZXW"}}).value("found").toBool());
        QVERIFY(!run.ask({{"request", "lookup"}, {"call", "SP5QZXR"}}).value("found").toBool());

        // The QRZ logbook will not take a contact, for a reason that names it.
        FakeHttpService qrzLog;
        qrzLog.answerAlways(200, "RESULT=FAIL&REASON=no%20log%20entries%20found&COUNT=0");
        QrzLogbook uploads(&run.logbook, signedIn({{"callsign", kMine}}));
        uploads.setEndpointForTest(QUrl(qrzLog.address("/api")), 1);
        uploads.setClock(clock);
        uploads.setStationCall([] { return QString(kMine); });
        const auto service = [&run](const char* id, const char* what, QJsonObject more = {}) {
            more.insert("request", "service");
            more.insert("service", id);
            more.insert("do", what);
            return run.ask(more);
        };
        QTRY_VERIFY_WITH_TIMEOUT(!service("qrzLogbook", "state").value("confirmationsAt").toString().isEmpty(), kWaitMs);
        qrzLog.answerAlways(200, "RESULT=FAIL&REASON=wrong station_callsign W9QZXK for DL7QZXW, marmalade");
        QVERIFY(service("qrzLogbook", "set", {{"enabled", true}, {"older", true}}).value("ok").toBool());
        QTRY_VERIFY_WITH_TIMEOUT(!service("qrzLogbook", "state").value("refused").toArray().isEmpty(), kWaitMs);

        // eQSL and LoTW have other passwords.
        FakeHttpService eqslSite, lotwSite;
        eqslSite.answerAlways(200, "<HTML>Error: No such Username/Password found</HTML>");
        lotwSite.answerAlways(200, "<HTML><BODY>Sign in: <I>Username/password incorrect</I> zebrakettle</BODY></HTML>");
        EqslService eqsl(&run.logbook, signedIn());
        eqsl.setEndpointForTest(QUrl(eqslSite.address("/qslcard/")));
        eqsl.setClock(clock);
        LotwService lotw(&run.logbook, signedIn());
        lotw.setEndpointForTest(QUrl(lotwSite.address("/lotwuser/lotwreport.adi")));
        lotw.setClock(clock);
        service("eqsl", "set", {{"location", ""}, {"nickname", "Turnip Hill"}});
        service("eqsl", "checkInbox");
        service("lotw", "retry");
        for (const char* const id : {"eqsl", "lotw"}) {
            QTRY_VERIFY_WITH_TIMEOUT(!service(id, "state").value("problem").toString().isEmpty(), kWaitMs);
        }
        signWithTqsl(home);
        if (QTest::currentTestFailed()) { return; }

        // A list of summits that is none.
        SummitList summits(&run.logbook);
        const QByteArray notAList = qCompress("SummitCode,SummitName\nW1/AM-001,Turnip Hill\n").toBase64();
        QVERIFY(!service("sota", "put", {{"id", QUuid::createUuid().toString(QUuid::WithoutBraces)}, {"part", 0}, {"parts", 1},
                                         {"data", QString::fromLatin1(notAList)}}).value("ok").toBool());

        spotAndListen(run, access, home);
        if (QTest::currentTestFailed()) { return; }

        // No room for a backup.
        run.logbook.backups()->setFreeBytesForTest(0);
        QVERIFY(!run.ask({{"request", "backup"}, {"action", "make"}}).value("ok").toBool());

        // As the services and the pages keep them.
        AppSettings& settings = AppSettings::instance();
        settings.setValue("Wavelog/Server", "https://turnip hill.example/walrus-lantern");
        settings.setValue("Wavelog/StationLabel", "Turnip Hill");
        settings.setValue("DxCluster/Callsign", kMine);
        settings.setValue("User/Callsign", kMine);
        settings.setValue("User/GridSquare", "JN58QZ");
        settings.setValue("Logbook/Password", kSecret);
        settings.save();

        // The app's log has something of each, so what is not found was looked for.
        const QByteArray log = logged();
        for (const char* const line : {"logbook upgraded, 1 contacts", "A contact from Wavelog was not taken in:", "TQSL ended:",
                                       "the station locations of TQSL are damaged", "list was not replaced:",
                                       "DxClusterClient: sent the callsign", "DxClusterClient TX:", "DxClusterClient: spot on",
                                       "WsjtxClient: left out a packet", "There is not enough"}) {
            QVERIFY2(log.contains(line), line);
        }
        const QString logs = home + "/logs";
        QVERIFY(QDir().mkpath(logs));
        QFile file(logs + "/nereussdr-20261222-120000.log");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(log);
        file.close();

        // The Core's bundle.
        SupportBundle::Inputs inputs = SupportBundle::gatherInputs(&model);
        inputs.logDir = logs;
        const QByteArray zip = SupportBundle::buildCoreBundle(inputs);
        const QHash<QString, QByteArray> core = entriesOf(zip);
        QVERIFY(core.contains("settings.xml") && core.contains("nereussdr.log") && core.contains("logbook.json"));
        QCOMPARE(foundIn(core), QStringList());
        QVERIFY(core.value("nereussdr.log").contains("logbook upgraded, 1 contacts"));

        const QJsonObject counts = QJsonDocument::fromJson(core.value("logbook.json")).object();
        const auto held = [&run](const QString& what) { return one(run.logbook.places().logPath, "SELECT count(*) FROM " + what).toInt(); };
        QVERIFY(counts.value("usable").toBool() && counts.value("backupsFail").toBool());
        QVERIFY(held("contacts") >= 5);
        QCOMPARE(counts.value("contacts").toInt(), held("contacts WHERE deleted_at IS NULL"));
        QCOMPARE(counts.value("deleted").toInt(), held("contacts WHERE deleted_at IS NOT NULL"));
        QCOMPARE(counts.value("locations").toInt(), held("locations"));
        QCOMPARE(counts.value("openQuestions").toObject().value("same-contact").toInt(), 1);
        const QJsonObject services = counts.value("services").toObject();
        QVERIFY(services.value("wavelog").toObject().value("queued").toInt() >= 1);
        QVERIFY(services.value("qrzLogbook").toObject().value("refusedContacts").toInt() >= 1);
        for (const char* const id : {"qrz", "eqsl", "lotw"}) {
            QVERIFY2(services.value(QLatin1StringView(id)).toObject().value("problems").toObject().contains("password-refused"), id);
        }

        // A window's, with that of its Core beside it.
#ifndef Q_OS_WIN // It writes a zip there, which has no reader here.
        inputs = SupportBundle::gatherInputs(&model);
        inputs.logDir = logs;
        const QString archive = SupportBundle::writeBundle(inputs, {true, zip, {}});
        QVERIFY(!archive.isEmpty());
        const QString unpacked = outside.filePath("unpacked");
        QVERIFY(QDir().mkpath(unpacked));
        QCOMPARE(QProcess::execute("tar", {"xzf", archive, "-C", unpacked}), 0);
        QFile::remove(archive);
        QHash<QString, QByteArray> window;
        QDirIterator all(unpacked, QDir::Files, QDirIterator::Subdirectories);
        while (all.hasNext()) {
            QFile one(all.next());
            QVERIFY(one.open(QIODevice::ReadOnly));
            window.insert(QDir(unpacked).relativeFilePath(one.fileName()).section('/', 1), one.readAll());
        }
        QVERIFY(window.contains("logbook.json") && window.contains("core/logbook.json") && window.contains("nereussdr.log"));
        QCOMPARE(foundIn(window), QStringList());
        QCOMPARE(QJsonDocument::fromJson(window.value("logbook.json")).object().value("contacts"), counts.value("contacts"));
#endif
        settings.clear();
    }

private:
    // One contact, as the first version of the logbook kept it.
    static void makeOldLog(const QString& path)
    {
        LogEntry entry;
        entry.call = "G4QZXT";
        entry.timeOn = QDateTime(QDate(2025, 1, 2), QTime(3, 4), QTimeZone::utc());
        entry.band = "20m";
        entry.mode = "CW";
        entry.name = "Walrusina";
        const QString name = QUuid::createUuid().toString();
        bool ok = false;
        {
            QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", name);
            db.setDatabaseName(path);
            ok = db.open();
            QSqlQuery query(db);
            ok = ok && query.exec("CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                                  "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)")
                && query.prepare("INSERT INTO contacts(callsign,utc,band,mode,adif) VALUES(?,?,?,?,?)");
            for (const QVariant& value : {QVariant(entry.call), QVariant(entry.timeOn.toSecsSinceEpoch()), QVariant(entry.band),
                                          QVariant(entry.mode), QVariant(entry.toAdifRecord().toUtf8())}) {
                query.addBindValue(value);
            }
            ok = ok && query.exec() && query.exec("PRAGMA user_version=1");
        }
        QSqlDatabase::removeDatabase(name);
        QVERIFY(ok);
    }

    static void signWithTqsl(const QString& home)
    {
        QFile places(home + "/station_data");
        QVERIFY(places.open(QIODevice::WriteOnly));
        places.write("<StationDataFile><StationData name=\"Turnip Hill\"><CALL>W9QZXK</CALL>");
        places.close();
        TqslRunner runner;
        runner.setPlacesForTest({QStringLiteral(NEREUS_FAKE_TQSL)}, {places.fileName()});
        runner.locations();
        qputenv("FAKE_TQSL_DIR", home.toUtf8());
        qputenv("FAKE_TQSL_SAYS", "Error: W9QZXK has no certificate for Turnip Hill\nFinal Status: failed (4)\n");
        qputenv("FAKE_TQSL_EXIT", "4");
        bool done = false;
        runner.sign("<EOH><CALL:7>DL7QZXW <EOR>", "Turnip Hill", [&done](const TqslOutcome&) { done = true; });
        QVERIFY(QTest::qWaitFor([&done] { return done; }, 60000));
    }

    // A DX cluster that asks for the callsign, says it again and shows a spot,
    // and WSJT-X with a contact and with what cannot be read.
    static void spotAndListen(Run& run, LocalLogbookAccess& access, const QString& home)
    {
        QTcpServer cluster;
        QVERIFY(cluster.listen(QHostAddress::LocalHost));
        QByteArray heard;
        QObject::connect(&cluster, &QTcpServer::newConnection, &cluster, [&] {
            QTcpSocket* const socket = cluster.nextPendingConnection();
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [&heard, socket] {
                const bool first = heard.isEmpty();
                heard += socket->readAll();
                if (first) {
                    socket->write("Hello W9QZXK, in Pickleford\r\n"
                                  "DX de W9QZXK:     14025.0  F5QZXS       marmalade lighthouse           1824Z\r\n");
                }
            });
            socket->write("login: ");
        });
        DxClusterClient dx, rbn;
        WsjtxClient wsjtx;
        SpotCollectorClient collector;
        PotaClient pota;
        PskReporterClient psk;
        SpotModel spots;
        SpotSourceHost sources(&dx, &rbn, &wsjtx, &collector, &pota, &psk, &spots);
        SpotSender sender(&sources);
        sender.setSettleMsForTest(100);
        run.logbook.setSpotSender(&sender);
        QSignalSpy seen(&dx, &DxClusterClient::spotReceived);
        dx.connectToCluster("127.0.0.1", cluster.serverPort(), kMine);
        QVERIFY(seen.wait(kWaitMs));
        run.ask({{"request", "spot"}, {"call", "F5QZXS"}, {"hz", 14025000}, {"comment", "marmalade lighthouse"},
                 {"to", QJsonArray{"cluster"}}});
        QTRY_VERIFY_WITH_TIMEOUT(heard.contains("DX 14025.0 F5QZXS marmalade"), kWaitMs);
        dx.disconnect();
        run.logbook.setSpotSender(nullptr);

        WsjtxLogging logging(&wsjtx, [&access] { return &access; }, home + "/waiting.json", nullptr, {60000, 20});
        logging.setAutomatic(true);
        WsjtxContact contact;
        contact.call = "G4QZXT";
        contact.myCall = kMine;
        contact.name = "Walrusina";
        contact.comment = "marmalade";
        wsjtx.processPacketForTest(wsjtxLogged(contact));
        contact.call.clear();
        contact.comment = "lighthouse";
        wsjtx.processPacketForTest(wsjtxLogged(contact));
        QTRY_VERIFY_WITH_TIMEOUT(!logging.logged().isEmpty() || !logging.held().isEmpty(), kWaitMs);
        logging.setAutomatic(false);
    }
};

QTEST_MAIN(TestLogbookSupportBundle)
#include "tst_logbook_support_bundle.moc"
