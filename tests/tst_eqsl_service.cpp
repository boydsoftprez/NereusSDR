// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of what the Core does with eQSL.
#include "MainThreadHold.h"
#include "core/LogbookStore.h"
#include "core/SupportBundle.h"
#include "core/logbook/EqslService.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "fakes/FakeHttpService.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMutex>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QUrlQuery>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeHttpService;

namespace {

using Fields = QMap<QString, QString>;
constexpr auto kUser = "K1ABC";
constexpr auto kPassword = "walrus+lan&tern"; // Neither may go as it is in a form.
const QByteArray kEmptyInbox = "<HTML><BODY>You have no log entries</BODY></HTML>";
const QByteArray kRefusedInbox = "<HTML>Error: No such Username/Password found</HTML>";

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

struct Shelf { std::optional<SignIn> kept; };
struct FakeStore final : SignInStore {
    explicit FakeStore(std::shared_ptr<Shelf> shelf) : m_shelf(std::move(shelf)) {}
    std::optional<SignIn> read(const QString&) override { return m_shelf->kept; }
    bool write(const QString& service, const SignIn& signIn) override
    {
        if (service != "eqsl") { return false; }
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

ContactChange contact(const char* call, const char* day, const Fields& more = {})
{
    Fields fields{{"CALL", call}, {"QSO_DATE", day}, {"TIME_ON", "100000"}, {"BAND", "20m"}, {"MODE", "FT8"},
                  {"RST_SENT", "-05"}, {"COMMENT", "between us"}};
    for (auto it = more.cbegin(); it != more.cend(); ++it) { fields.insert(it.key(), it.value()); }
    return {QUuid::createUuid(), LogAction::Add, 0, fields};
}

struct Bench {
    QTemporaryDir dir;
    FakeHttpService eqsl;
    std::shared_ptr<Shelf> shelf = std::make_shared<Shelf>();
    std::unique_ptr<LogbookService> logbook;
    std::unique_ptr<EqslService> service;
    QDateTime now{QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc()};
    QString said; // To the devices.

    explicit Bench(bool signedIn = true)
    {
        if (signedIn) { shelf->kept = SignIn{kUser, kPassword, {}}; }
        logbook = std::make_unique<LogbookService>(LogbookPlaces{path(), dir.filePath("backups"), dir.path()},
                                                   [this] { return now; });
        eqsl.answerAlways(200, kEmptyInbox);
        start();
    }
    QString path() const { return dir.filePath("station-logbook.sqlite"); }
    void start()
    {
        service.reset();
        service = std::make_unique<EqslService>(logbook.get(), std::make_unique<FakeStore>(shelf));
        service->setEndpointForTest(QUrl(eqsl.address("/qslcard/")));
        service->setClock([this] { return now; });
    }
    template <typename T>
    T ask(std::function<T(LogbookStore&)> work)
    {
        std::optional<T> out;
        logbook->worker()->ask<T>(logbook.get(), std::move(work), [&out](T answer) { out = std::move(answer); });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 30000)) { qFatal("no answer"); }
        return *out;
    }
    void add(const QVector<ContactChange>& contacts, LogSource source = LogSource::Operator)
    {
        for (qsizetype at = 0; at < contacts.size(); at += LogbookStore::kBatch) {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.source = source;
            set.changes = contacts.mid(at, LogbookStore::kBatch);
            ask<ApplyResult>([set](LogbookStore& store) { return store.apply(set); });
        }
        service->work();
    }
    // As a paired device asks.
    QJsonObject does(const QString& what, QJsonObject more = {})
    {
        more.insert("v", 2);
        more.insert("type", "service");
        more.insert("service", "eqsl");
        more.insert("do", what);
        std::optional<QString> out;
        logbook->exchange(QString::fromUtf8(QJsonDocument(more).toJson()), LogDevice("Phone", "phone"), {}, logbook.get(),
                          [&out](const QString& reply, bool) { out = reply; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 30000)) { qFatal("no answer"); }
        said += *out;
        return QJsonDocument::fromJson(out->toUtf8()).object();
    }
    // Signed in and sending, with a nickname for contacts that name no
    // location. The inboxes are read before `answers` are given to the uploads.
    bool sending(bool older, const QList<QByteArray>& answers = {})
    {
        const auto read = [this](qsizetype count) { return QTest::qWaitFor([this, count] { return inboxes().size() >= count; }, 30000); };
        if (!read(1) || !does("set", {{"location", ""}, {"nickname", "Home & away"}}).value("ok").toBool() || !read(2)) { return false; }
        for (const QByteArray& page : answers) { eqsl.answer(200, page); }
        return does("set", {{"enabled", true}, {"older", older}}).value("ok").toBool();
    }
    QList<FakeHttpService::Request> to(const char* page) const
    {
        QList<FakeHttpService::Request> out;
        for (const auto& request : eqsl.requests) {
            if (request.path == QByteArray("/qslcard/") + page) { out << request; }
        }
        return out;
    }
    QList<FakeHttpService::Request> uploads() const { return to("ImportADIF.cfm"); }
    QList<FakeHttpService::Request> inboxes() const { return to("DownloadInBox.cfm"); }
    int waiting() { return does("state").value("waiting").toInt(-1); }
    QString since() const { return QUrlQuery(QString::fromUtf8(inboxes().last().body)).queryItemValue("RcvdSince"); }
};

QByteArray inboxPage(const QByteArray& link)
{
    return "<HTML><BODY>Your ADIF log file has been built<BR><A HREF=\"" + link + "\">.ADI file</A></BODY></HTML>";
}
const QByteArray kConfirmed = "eQSL inbox <PROGRAMID:4>eQSL <EOH>\r\n"
    "<CALL:6>JA9QXD <QSO_DATE:8>20261222 <TIME_ON:4>1005 <BAND:3>20M <MODE:3>FT8 <QSL_SENT:1>Y <EOR>\r\n"
    "<CALL:6>DL9QXC <QSO_DATE:8>20261222 <TIME_ON:4>1005 <BAND:3>20M <MODE:3>FT8 <QSL_SENT:1>Y <EOR>\r\n";

} // namespace

class TestEqslService : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        s_before = qInstallMessageHandler(capture);
    }
    void cleanupTestCase()
    {
        qInstallMessageHandler(s_before);
        QVERIFY(!s_logged.contains("walrus"));
    }

    void offUntilTurnedOnFromToday()
    {
        Bench bench;
        bench.add({contact("JA9QXD", "20261221"), contact("DL9QXC", "20250101"),
                   contact("G9QXA", "20261220", {{"EQSL_QSL_SENT", "Y"}})});
        QTRY_COMPARE_WITH_TIMEOUT(bench.inboxes().size(), 1, 30000);
        const QJsonObject ask = bench.does("set", {{"enabled", true}});
        QVERIFY(!ask.value("ok").toBool(true) && ask.value("needsStart").toBool());
        QCOMPARE(ask.value("older").toInt(), 2);
        QVERIFY(!bench.does("state").value("enabled").toBool(true));
        QVERIFY(bench.uploads().isEmpty());

        QVERIFY(bench.sending(false, {"<BR>Result: 1 out of 1 records added<BR>"}));
        bench.add({contact("F9QXB", "20261222"), contact("I9QXE", "20261221")});
        bench.add({contact("EA9QXF", "20261222")}, LogSource::Import); // From a file.
        QTRY_COMPARE_WITH_TIMEOUT(bench.uploads().size(), 1, 30000);
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        const FakeHttpService::Request request = bench.uploads().first();
        QCOMPARE(request.verb, QByteArray("POST"));
        QVERIFY(request.body.contains("name=\"eqsl_user\"\r\n\r\nK1ABC\r\n"));
        QVERIFY(request.body.contains("name=\"eqsl_pswd\"\r\n\r\n" + QByteArray(kPassword) + "\r\n"));
        QVERIFY(request.body.contains("<CALL:5>F9QXB ") && request.body.contains("<APP_EQSL_QTH_NICKNAME:11>Home & away "));
        QCOMPARE(request.body.count("<CALL:"), 1);
        QVERIFY(!request.body.contains("between us"));
        const QJsonObject state = bench.does("state");
        QCOMPARE(state.value("state").toString(), "ok");
        QVERIFY(!state.value("lastOk").toString().isEmpty());
        // It is not sent a second time.
        bench.start();
        QTRY_VERIFY_WITH_TIMEOUT(bench.does("state").value("signedIn").toBool(), 30000); // It is read beside this thread.
        QVERIFY(bench.does("set", {{"enabled", true}, {"older", false}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        QCOMPARE(bench.uploads().size(), 1);
    }

    void olderContactsGoFiftyAtATime()
    {
        Bench bench;
        QVector<ContactChange> contacts;
        for (int i = 0; i < 70; ++i) { contacts << contact(qPrintable(QStringLiteral("K9Q%1").arg(i, 3, 10, QLatin1Char('A'))), "20200101"); }
        bench.add(contacts, LogSource::Import);
        QVERIFY(bench.sending(true, {"Result: 50 out of 50 records added", "Result: 20 out of 20 records added"}));
        QTRY_COMPARE_WITH_TIMEOUT(bench.uploads().size(), 2, 30000);
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        QCOMPARE(bench.does("state").value("older").toInt(-1), 0);
    }

    void aDuplicateIsSentAndABadOneIsListed_data()
    {
        QTest::addColumn<QByteArray>("second"); // The day of the bad one.
        QTest::addColumn<int>("requests");
        QTest::newRow("it can be told apart") << QByteArray("20261221") << 1;
        QTest::newRow("it cannot") << QByteArray("20261222") << 4; // Each by itself then.
    }
    void aDuplicateIsSentAndABadOneIsListed()
    {
        QFETCH(QByteArray, second);
        QFETCH(int, requests);
        Bench bench;
        bench.add({contact("JA9QXD", "20261222"), contact("DL9QXC", second.constData()), contact("G9QXA", "20261222")});
        const QByteArray bad = "Warning: Y=2026 M=12 D=" + second.right(2) + " Bad Mode: FT8<BR>";
        const QByteArray twice = "Warning: Y=2026 M=12 D=22 Bad record: Duplicate<BR>";
        QVERIFY(bench.sending(true, {twice + bad + "Result: 1 out of 3 records added<BR>",
                                     twice + "Result: 0 out of 1 records added<BR>",
                                     bad + "Result: 0 out of 1 records added<BR>",
                                     twice + "Result: 0 out of 1 records added<BR>"}));
        QTRY_COMPARE_WITH_TIMEOUT(bench.does("state").value("refused").toArray().size(), 1, 30000);
        QTRY_COMPARE_WITH_TIMEOUT(bench.uploads().size(), requests, 30000);
        const QJsonObject refused = bench.does("state").value("refused").toArray().at(0).toObject();
        QCOMPARE(refused.value("call").toString(), "DL9QXC");
        QVERIFY(refused.value("reason").toString().contains("Bad Mode: FT8"));
        QTRY_COMPARE_WITH_TIMEOUT(bench.ask<int>([](LogbookStore& store) {
            return int(EqslLog(store).nextBatch({}, 50)->contacts.size());
        }), 0, 30000);
    }

    void answersAreReadCarefully_data()
    {
        using Kind = EqslService::Answer::Kind;
        QTest::addColumn<QByteArray>("page");
        QTest::addColumn<int>("contacts");
        QTest::addColumn<int>("kind");
        QTest::addColumn<int>("taken");
        QTest::newRow("added") << QByteArray("Caution: ProgramID or Logger not found<br/>Result: 1 out of 1 records added") << 1 << int(Kind::Read) << 1;
        QTest::newRow("no result") << QByteArray("<h1>Welcome</h1>") << 1 << int(Kind::Bad) << 0;
        QTest::newRow("a duplicate and no result") << QByteArray("Warning: Bad record: Duplicate<BR>") << 1 << int(Kind::Bad) << 0;
        QTest::newRow("another count") << QByteArray("Result: 1 out of 2 records added") << 1 << int(Kind::Bad) << 0;
        QTest::newRow("two results") << QByteArray("Result: 1 out of 1 records added<br>Result: 0 out of 1 records added") << 1 << int(Kind::Bad) << 0;
        QTest::newRow("both") << QByteArray("Warning: Bad Mode: X<BR>Result: 1 out of 1 records added") << 1 << int(Kind::Bad) << 0;
        QTest::newRow("a mode of that name") << QByteArray("Warning: Bad Mode: Duplicate<BR>Result: 0 out of 1 records added") << 1 << int(Kind::Read) << 0;
        QTest::newRow("an error after it") << QByteArray("Result: 1 out of 1 records added<br>Error: File not saved") << 1 << int(Kind::Bad) << 0;
        QTest::newRow("no reason") << QByteArray("Result: 1 out of 2 records added") << 2 << int(Kind::Unsure) << 0;
        QTest::newRow("password") << QByteArray("Error: No match on eQSL_User/eQSL_Pswd") << 1 << int(Kind::PasswordRefused) << 0;
        QTest::newRow("no account on that day") << QByteArray("Error: No match on eQSL_User/eQSL_Pswd for date Y=2026 M=12 D=22<BR>Result: 0 out of 1 records added") << 1 << int(Kind::Read) << 0;
        QTest::newRow("nickname") << QByteArray("Error: No match on APP_EQSL_QTH_NICKNAME") << 1 << int(Kind::UnknownNickname) << 0;
    }
    void answersAreReadCarefully()
    {
        QFETCH(QByteArray, page);
        QFETCH(int, contacts);
        QFETCH(int, kind);
        QFETCH(int, taken);
        const QByteArray one = "<CALL:6>JA9QXD<QSO_DATE:8>20261222<EOR>";
        const EqslService::Answer answer = EqslService::readAnswer(page, QVector<QByteArray>(contacts, one));
        QCOMPARE(int(answer.kind), kind);
        QCOMPARE(int(answer.refusals.count(QString())), taken);
    }

    void aPageWithoutAResultSendsNothing()
    {
        Bench bench;
        bench.add({contact("JA9QXD", "20261222")});
        QVERIFY(bench.sending(false, {"<HTML>Welcome to this network. Please sign in.</HTML>"}));
        const QString words = problemText("eqsl", ServiceProblem::BadAnswer, 1);
        QTRY_COMPARE_WITH_TIMEOUT(bench.does("state").value("problem").toString(), words, 30000);
        QCOMPARE(bench.waiting(), 1);
        QCOMPARE(bench.uploads().size(), 1);
        bench.eqsl.answer(200, "Result: 1 out of 1 records added");
        QVERIFY(bench.does("retry").value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
    }

    void aLocationWithoutANicknameSendsNothingAndSaysSo()
    {
        Bench bench;
        bench.add({contact("JA9QXD", "20261222", {{"APP_NEREUS_LOCATION", "Cabin"}}), contact("DL9QXC", "20261222")});
        QVERIFY(bench.sending(false, {"Result: 1 out of 1 records added"})); // Only those without a location have one.
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 1, 30000);
        const QString problem = bench.does("state").value("problem").toString();
        QVERIFY2(problem.contains("Cabin has no eQSL nickname") && problem.contains("1 contact is waiting"), qPrintable(problem));
        QCOMPARE(bench.uploads().size(), 1);
        QVERIFY(!bench.uploads().first().body.contains("JA9QXD"));
        // eQSL does not know the first one that is entered.
        bench.eqsl.answer(200, "Error: No match on APP_EQSL_QTH_NICKNAME");
        QVERIFY(bench.does("set", {{"location", "Cabin"}, {"nickname", "Cabbin"}}).value("ok").toBool());
        QTRY_VERIFY_WITH_TIMEOUT(bench.does("state").value("problem").toString().contains("the nickname Cabbin"), 30000);
        bench.eqsl.answer(200, "Result: 1 out of 1 records added");
        QVERIFY(bench.does("set", {{"location", "Cabin"}, {"nickname", "Cabin"}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        QCOMPARE(bench.does("state").value("problem").toString(), "");
    }

    void theInboxIsReadAndCountsForNoAward()
    {
        Bench bench(false);
        const ContactChange logged = contact("JA9QXD", "20261222");
        bench.add({logged});
        bench.eqsl.answer(200, kEmptyInbox); // The sign-in is tried.
        bench.eqsl.answer(200, inboxPage("/downloadedfiles/abc.adi"));
        bench.eqsl.answer(200, kConfirmed);
        QVERIFY(bench.does("signIn", {{"user", kUser}, {"password", kPassword}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.does("state").value("confirmed").toInt(), 1, 30000);
        QCOMPARE(bench.does("state").value("notInLog").toInt(), 1);
        QCOMPARE(bench.eqsl.requests.size(), 3);
        QCOMPARE(bench.eqsl.requests.at(2).path, QByteArray("/downloadedfiles/abc.adi"));
        const QUrlQuery tried(QString::fromUtf8(bench.eqsl.requests.at(0).body));
        QCOMPARE(tried.queryItemValue("RcvdSince"), "202612221200");
        QCOMPARE(tried.queryItemValue("Password", QUrl::FullyDecoded), kPassword);
        QCOMPARE(bench.since(), ""); // Everything, the first time.
        QCOMPARE(bench.ask<QString>([uid = logged.uid](LogbookStore& store) {
            return store.contact(uid)->field("EQSL_QSL_RCVD");
        }), "Y");
        LogFilter confirmed;
        confirmed.confirmed = 1;
        QCOMPARE(bench.ask<qint64>([confirmed](LogbookStore& store) { return store.page(confirmed, {}, 0, 0).total; }), 0);
        // The next night, from a day before the last time. An empty one is all right.
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTRY_COMPARE_WITH_TIMEOUT(bench.inboxes().size(), 3, 30000);
        QCOMPARE(bench.since(), "202612211200");
        QTRY_VERIFY_WITH_TIMEOUT(bench.does("state").value("inboxAt").toString().startsWith("2026-12-23"), 30000);
        QCOMPARE(bench.does("state").value("problem").toString(), "");
        // All of it once more. That fails, and the next try is still for all.
        bench.eqsl.answer(500, "");
        QVERIFY(bench.does("checkInbox", {{"all", true}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.does("state").value("problem").toString(),
                                  problemText("eqsl", ServiceProblem::NoAnswer, 0), 30000);
        QCOMPARE(bench.inboxes().size(), 4);
        bench.now = bench.now.addSecs(3600);
        bench.service->work();
        QTRY_COMPARE_WITH_TIMEOUT(bench.inboxes().size(), 5, 30000);
        QCOMPARE(bench.since(), "");
        QTRY_COMPARE_WITH_TIMEOUT(bench.does("state").value("problem").toString(), "", 30000);
    }

    // The first file can hold twenty years.
    void aVeryLongFileIsTakenIn()
    {
        Bench bench;
        QTRY_VERIFY_WITH_TIMEOUT(!bench.does("state").value("inboxAt").toString().isEmpty(), 30000);
        const ContactChange logged = contact("DL9QXC", "20261222");
        bench.add({logged});
        QByteArray filler = "<CALL:5>K9QXB <QSO_DATE:8>20200101 <TIME_ON:4>1005 <BAND:3>20M <MODE:3>FT8 <EQSL_QSL_RCVD:1>N <COMMENT:30000>"
            + QByteArray("<EOR> ").repeated(5000) + " <EOR>\r\n";
        QByteArray file = kConfirmed;
        file.insert(file.lastIndexOf("<CALL:"), filler.repeated(1300));
        QVERIFY(file.size() > 36 * 1024 * 1024);
        bench.eqsl.answer(200, inboxPage("/downloadedfiles/abc.adi"));
        bench.eqsl.answer(200, file);
        file.clear();
        bench.now = bench.now.addDays(1);
        bench.service->work();
        const auto in = [&bench] {
            const QJsonObject state = bench.does("state");
            return state.value("confirmed").toInt() == 1 || !state.value("problem").toString().isEmpty();
        };
        QTRY_VERIFY_WITH_TIMEOUT(in(), 60000);
        QCOMPARE(bench.does("state").value("problem").toString(), "");
        QCOMPARE(bench.ask<QString>([uid = logged.uid](LogbookStore& store) { return store.contact(uid)->field("EQSL_QSL_RCVD"); }), "Y");
        QTRY_COMPARE_WITH_TIMEOUT(bench.ask<QString>([](LogbookStore& store) { return EqslLog(store).since({}).value_or("?"); }), "202612221200", 30000);
        // One that is larger than any inbox.
        bench.eqsl.answer(200, inboxPage("/downloadedfiles/abc.adi"));
        bench.eqsl.answerRaw("HTTP/1.1 200 Invented\r\nContent-Length: 999999999999\r\n\r\neQSL <EOH>");
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTRY_VERIFY_WITH_TIMEOUT(!bench.does("state").value("problem").toString().isEmpty(), 30000);
        QVERIFY(bench.does("state").value("problem").toString().contains("too large"));
        QCOMPARE(bench.ask<QString>([](LogbookStore& store) { return EqslLog(store).since({}).value_or("?"); }), "202612221200");
    }

    void onlyAWholeFileOfTheSameHostIsTaken_data()
    {
        QTest::addColumn<QByteArray>("link");
        QTest::addColumn<QByteArray>("file");
        QTest::newRow("another host") << QByteArray("https://files.example/abc.adi") << QByteArray();
        QTest::newRow("another port") << QByteArray("http://127.0.0.1:9/abc.adi") << QByteArray();
        QTest::newRow("no link") << QByteArray("/help.html") << QByteArray();
        QTest::newRow("cut short") << QByteArray("/downloadedfiles/abc.adi") << kConfirmed.chopped(12);
    }
    void onlyAWholeFileOfTheSameHostIsTaken()
    {
        QFETCH(QByteArray, link);
        QFETCH(QByteArray, file);
        Bench bench(false);
        bench.eqsl.answer(200, kEmptyInbox);
        bench.eqsl.answer(200, inboxPage(link));
        if (!file.isEmpty()) { bench.eqsl.answer(200, file); }
        QVERIFY(bench.does("signIn", {{"user", kUser}, {"password", kPassword}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.does("state").value("problem").toString(),
                                  problemText("eqsl", ServiceProblem::BadAnswer, 0), 30000);
        QCOMPARE(bench.eqsl.requests.size(), file.isEmpty() ? 2 : 3);
        QCOMPARE(bench.ask<QString>([](LogbookStore& store) { return EqslLog(store).since({}).value_or("?"); }), "");
        QVERIFY(bench.does("state").value("inboxAt").toString().isEmpty());
    }

    void thePasswordStaysInTheRequest()
    {
        Bench bench;
        bench.add({contact("JA9QXD", "20261222")});
        // One that repeats what it was sent.
        QVERIFY(bench.sending(false, {"Warning: Bad Mode: " + QByteArray(kPassword) + "<BR>Result: 0 out of 1 records added"}));
        QTRY_COMPARE_WITH_TIMEOUT(bench.does("state").value("refused").toArray().size(), 1, 30000);
        bench.eqsl.answer(200, "Error: No match on eQSL_User/eQSL_Pswd");
        QVERIFY(bench.does("retry").value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.does("state").value("state").toString(), "broken", 30000);
        QCOMPARE(bench.does("state").value("problem").toString(), problemText("eqsl", ServiceProblem::PasswordRefused, 1));
        // It is not tried again, also not after a restart.
        const qsizetype asked = bench.eqsl.requests.size();
        bench.start();
        QTRY_COMPARE_WITH_TIMEOUT(bench.does("state").value("state").toString(), "broken", 30000);
        QTRY_VERIFY_WITH_TIMEOUT(!bench.does("checkInbox").value("ok").toBool(true), 30000);
        QCOMPARE(bench.eqsl.requests.size(), asked);
        bench.eqsl.answer(200, kRefusedInbox);
        QCOMPARE(bench.does("signIn", {{"user", kUser}, {"password", "walrus two"}}).value("ok").toBool(true), false);
        QCOMPARE(bench.shelf->kept->secret, kPassword);

        for (const auto& request : std::as_const(bench.eqsl.requests)) {
            QVERIFY(!request.head.contains("walrus") && !request.path.contains('?'));
        }
        QVERIFY(!bench.said.contains("walrus") && !bench.said.contains(kUser));
        for (const char* const end : {"", "-wal"}) {
            QFile file(bench.path() + end);
            if (file.open(QIODevice::ReadOnly)) { QVERIFY(!file.readAll().contains("walrus")); }
        }
        {
            const QMutexLocker lock(&s_mutex);
            QVERIFY(!s_logged.contains("walrus"));
        }
        // A bundle is compressed, so what it is made from is looked at above:
        // the program's log, with what the devices were told.
        SupportBundle::Inputs inputs;
        inputs.logDir = bench.dir.filePath("logs");
        QVERIFY(QDir().mkpath(inputs.logDir));
        QFile log(inputs.logDir + "/nereussdr-20261222-120000.log");
        QVERIFY(log.open(QIODevice::WriteOnly));
        log.write(s_logged.toUtf8() + bench.said.toUtf8());
        log.close();
        inputs.stamp = bench.now;
        const QByteArray bundle = SupportBundle::buildCoreBundle(inputs);
        QVERIFY(!bundle.isEmpty() && !bundle.contains("walrus"));
    }

    void anotherAccountStartsAnew()
    {
        Bench bench;
        bench.add({contact("JA9QXD", "20261222")});
        QVERIFY(bench.sending(false, {"<BR>Result: 1 out of 1 records added<BR>"}));
        QTRY_COMPARE_WITH_TIMEOUT(bench.uploads().size(), 1, 30000);
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        const auto signIn = [&bench](const QString& user) {
            QJsonObject in;
            for (int again = 0; again < 100; ++again) {
                in = bench.does("signIn", {{"user", user}, {"password", kPassword}});
                if (!in.value("busy").toBool()) { break; }
                QTest::qWait(50);
            }
            return in;
        };
        QVERIFY(!signIn(QString(kUser).toLower()).value("newAccount").toBool(true));
        QVERIFY(bench.does("state").value("enabled").toBool());
        const QJsonObject in = signIn("W9QXY");
        QVERIFY(in.value("ok").toBool() && in.value("newAccount").toBool());
        const QJsonObject state = bench.does("state");
        QVERIFY(!state.value("enabled").toBool(true));
        QCOMPARE(state.value("older").toInt(), 0); // It is of today.
        bench.eqsl.answerAlways(200, "<BR>Result: 1 out of 1 records added<BR>");
        QVERIFY(bench.does("set", {{"enabled", true}, {"older", true}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.uploads().size(), 2, 30000);
    }

    void signingOutStopsSending()
    {
        Bench bench;
        QVERIFY(bench.sending(false));
        QVERIFY(bench.does("signOut").value("ok").toBool());
        QVERIFY(!bench.shelf->kept);
        bench.add({contact("JA9QXD", "20261222")});
        QVERIFY(bench.does("signIn", {{"user", kUser}, {"password", kPassword}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.inboxes().size(), 4, 30000);
        const QJsonObject state = bench.does("state");
        QVERIFY(!state.value("enabled").toBool(true));
        QCOMPARE(state.value("state").toString(), "off");
        QVERIFY(bench.uploads().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestEqslService)
#include "tst_eqsl_service.moc"
