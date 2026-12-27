// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of what NereusSDR does with LoTW. LoTW
// and TQSL are stand-ins here.
#include "MainThreadHold.h"
#include "core/LogbookStore.h"
#include "core/SupportBundle.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/LotwService.h"
#include "fakes/FakeHttpService.h"
#include "models/logbook/LocalLogbookAccess.h"
#include "models/logbook/LotwSigner.h"

#include <QDir>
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
constexpr auto kUser = "k9qxa";
constexpr auto kPassword = "walrus+lan&tern%20"; // Nothing of it may go as it is.
const QByteArray kPage = "<HTML><BODY>Sign in: <I>Username/password incorrect</I></BODY></HTML>";

QByteArray reportOf(const QByteArray& records, const QByteArray& last = "2026-12-22 03:04:05")
{
    return "ARRL Logbook of the World Status Report\r\n<PROGRAMID:4>LoTW\r\n<APP_LoTW_LASTQSL:19>" + last
        + "\r\n<eoh>\r\n" + records + "<APP_LoTW_EOF>\r\n";
}
const QByteArray kConfirmed = "<CALL:6>JA9QXD\r\n<BAND:3>20M\r\n<FREQ:8>14.07400\r\n<MODE:3>FT8\r\n<QSO_DATE:8>20261222\r\n"
                              "<TIME_ON:6>100500\r\n<QSL_RCVD:1>Y\r\n<QSLRDATE:8>20261222\r\n<eor>\r\n";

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
        if (service != "lotw") { return false; }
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

ContactChange contact(const QString& call, const char* day = "20261222", const Fields& more = {})
{
    Fields fields{{"CALL", call}, {"QSO_DATE", day}, {"TIME_ON", "100000"}, {"BAND", "20m"}, {"MODE", "FT8"},
                  {"COMMENT", "between us"}, {"APP_NEREUS_LOCATION", "home"}};
    for (auto it = more.cbegin(); it != more.cend(); ++it) { fields.insert(it.key(), it.value()); }
    return {QUuid::createUuid(), LogAction::Add, 0, fields};
}

struct Bench {
    QTemporaryDir dir;
    FakeHttpService lotw;
    std::shared_ptr<Shelf> shelf = std::make_shared<Shelf>();
    std::unique_ptr<LogbookService> logbook;
    std::unique_ptr<LotwService> service;
    QDateTime now{QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc()};
    QString said; // To the devices.

    explicit Bench(bool signedIn = false)
    {
        if (signedIn) { shelf->kept = SignIn{kUser, kPassword, {}}; }
        logbook = std::make_unique<LogbookService>(LogbookPlaces{path(), dir.filePath("backups"), dir.path()},
                                                   [this] { return now; });
        lotw.answerAlways(200, reportOf({}));
        start();
    }
    QString path() const { return dir.filePath("station-logbook.sqlite"); }
    void start()
    {
        service.reset();
        service = std::make_unique<LotwService>(logbook.get(), std::make_unique<FakeStore>(shelf));
        service->setEndpointForTest(QUrl(lotw.address("/lotwuser/lotwreport.adi")));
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
    void apply(const QVector<ContactChange>& changes, LogSource source = LogSource::Operator)
    {
        for (qsizetype at = 0; at < changes.size(); at += LogbookStore::kBatch) {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.source = source;
            set.changes = changes.mid(at, LogbookStore::kBatch);
            const ApplyResult result = ask<ApplyResult>([set](LogbookStore& store) { return store.apply(set); });
            if (result.status != ApplyResult::Status::Applied) { qFatal("not saved"); }
        }
    }
    // As a paired device asks.
    QJsonObject does(const QString& what, QJsonObject more = {})
    {
        more.insert("v", 2);
        more.insert("type", "service");
        more.insert("service", "lotw");
        more.insert("do", what);
        std::optional<QString> out;
        logbook->exchange(QString::fromUtf8(QJsonDocument(more).toJson()), LogDevice("Mac", "mac"), {}, logbook.get(),
                          [&out](const QString& reply, bool) { out = reply; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 30000)) { qFatal("no answer"); }
        said += *out;
        return QJsonDocument::fromJson(out->toUtf8()).object();
    }
    bool isOk(const QString& what, const QJsonObject& more = {}) { return does(what, more).value("ok").toBool(); }
    // Contacts from "home" go with the TQSL location "Home".
    bool sending(bool older = true)
    {
        return isOk("set", {{"location", "home"}, {"tqsl", "Home"}}) && isOk("set", {{"enabled", true}, {"older", older}});
    }
    QJsonObject take(const QJsonArray& locations = {"Home"}) { return does("take", {{"locations", locations}}); }
    QJsonObject report(const QJsonObject& lot, const QString& outcome)
    {
        return does("report", {{"lease", lot.value("lease")}, {"outcome", outcome}});
    }
    int waiting() { return does("state").value("waiting").toInt(-1); }
    QString problem() { return does("state").value("problem").toString(); }
    QString since() { return ask<QString>([](LogbookStore& store) { return LotwLog(store).since().value_or("?"); }); }
};

QStringList callsIn(const QJsonObject& lot)
{
    QStringList out;
    static const QRegularExpression call("<CALL:\\d+>(\\S+)");
    auto all = call.globalMatch(lot.value("adif").toString());
    while (all.hasNext()) { out << all.next().captured(1); }
    return out;
}
bool isEmpty(const QJsonObject& lot) { return lot.value("ok").toBool() && lot.value("lease").toString("?").isEmpty(); }

} // namespace

class TestLotwService : public QObject {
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

    void whatIsLent()
    {
        Bench bench;
        bench.apply({contact("JA9QXD", "20261222", {{"STATION_CALLSIGN", "K9QXA"}, {"SUBMODE", "X"}}), contact("DL9QXC", "20250101"),
                     contact("G9QXA", "20261222", {{"LOTW_QSL_SENT", "Y"}}), contact("F9QXB", "20261222", {{"LOTW_QSL_RCVD", "Y"}}),
                     contact("I9QXE", "20261222", {{"PROP_MODE", "RPT"}}), contact("EA9QXF", "20261222", {{"MODE", ""}})});
        bench.apply({contact("OH9QXG")}, LogSource::Import);
        QVERIFY(isEmpty(bench.take())); // Off.
        QVERIFY(bench.isOk("set", {{"location", "home"}, {"tqsl", "Home"}}));
        const QJsonObject ask = bench.does("set", {{"enabled", true}});
        QVERIFY(!ask.value("ok").toBool(true) && ask.value("needsStart").toBool());
        QCOMPARE(ask.value("older").toInt(), 1);
        QVERIFY(bench.sending(false));
        QVERIFY(isEmpty(bench.take({"Cabin"})));
        const QJsonObject lot = bench.take({"Cabin", "Home"});
        QCOMPARE(callsIn(lot), QStringList{"JA9QXD"}); // Not the older one, nor one from a file.
        QCOMPARE(lot.value("location").toString(), "Home");
        QCOMPARE(lot.value("contacts").toInt(), 1);
        QCOMPARE(lot.value("until").toString(), "2026-12-22T12:15:00Z");
        const QString adif = lot.value("adif").toString();
        QVERIFY(adif.contains("<STATION_CALLSIGN:5>K9QXA ") && adif.contains("<EOH>") && !adif.contains("between us"));
        const QJsonArray refused = bench.does("state").value("refused").toArray();
        QCOMPARE(refused.size(), 2);
        QVERIFY(refused.at(0).toObject().value("reason").toString().contains("repeater"));
        QCOMPARE(refused.at(1).toObject().value("reason").toString(), "LoTW needs the mode.");
    }

    void aLotIsAtMostFiveHundredOfOneLocation()
    {
        Bench bench;
        QVector<ContactChange> contacts;
        for (int i = 0; i < 510; ++i) { contacts << contact(QStringLiteral("K9Q%1").arg(i, 3, 10, QLatin1Char('0'))); }
        contacts << contact("JA9QXD", "20261222", {{"APP_NEREUS_LOCATION", "cabin"}});
        bench.apply(contacts, LogSource::Import);
        QVERIFY(bench.isOk("set", {{"location", "cabin"}, {"tqsl", "Cabin"}}));
        QVERIFY(bench.sending());
        const QJsonObject first = bench.take({"Home", "Cabin"});
        QCOMPARE(callsIn(first).size(), 500);
        QCOMPARE(callsIn(bench.does("take")).size(), 10); // Without names, any.
        QCOMPARE(callsIn(bench.does("take")), QStringList{"JA9QXD"});
        QVERIFY(bench.report(first, "sent").value("counted").toBool());
        QCOMPARE(bench.waiting(), 11);
    }

    void outcomes_data()
    {
        QTest::addColumn<QString>("outcome");
        QTest::addColumn<bool>("sent");
        for (int kind = 0; kind <= int(TqslOutcome::Kind::UnknownCode); ++kind) {
            const QString name = TqslOutcome::nameOf(TqslOutcome::Kind(kind));
            QTest::newRow(qPrintable(name)) << name << (kind == 0 || kind == 8 || kind == 9);
        }
    }
    void outcomes()
    {
        QFETCH(QString, outcome);
        QFETCH(bool, sent);
        Bench bench;
        bench.apply({contact("JA9QXD")});
        QVERIFY(bench.sending());
        const QJsonObject lot = bench.take();
        QVERIFY(bench.report(lot, outcome).value("counted").toBool());
        QVERIFY(bench.report(lot, outcome).value("ok").toBool()); // Sent again after a lost answer.
        const QJsonObject state = bench.does("state");
        QCOMPARE(state.value("waiting").toInt(), sent ? 0 : 1);
        const QString words = TqslOutcome::words(*TqslOutcome::named(outcome));
        QCOMPARE(state.value("locations").toArray().at(0).toObject().value("result").toString(), words);
        const QString problem = state.value("problem").toString();
        if (sent) {
            QCOMPARE(problem, "");
            QCOMPARE(state.value("state").toString(), "ok");
            QVERIFY(!state.value("lastOk").toString().isEmpty());
            QCOMPARE(state.value("leftOut").toInt(), outcome == "sent" ? 0 : 1);
        } else {
            QVERIFY2(problem.endsWith("1 contact is waiting. Nothing is lost."), qPrintable(problem));
            if (outcome == "certificate-expired") { QVERIFY(problem.contains("Renew it in TQSL.")); }
            // It rests, and then the same contact goes again.
            QVERIFY(isEmpty(bench.take()));
            bench.now = bench.now.addDays(1);
            QCOMPARE(callsIn(bench.take()), QStringList{"JA9QXD"});
        }
    }

    // LoTW may not have them, so that is said, and they can go again.
    void whatTqslLeftOutIsTold()
    {
        Bench bench;
        bench.apply({contact("JA9QXD"), contact("DL9QXC")});
        QVERIFY(bench.sending());
        QVERIFY(bench.report(bench.take(), "all-duplicates").value("counted").toBool());
        QJsonObject state = bench.does("state");
        QCOMPARE(state.value("waiting").toInt(), 0);
        QCOMPARE(state.value("leftOut").toInt(), 2);
        QCOMPARE(state.value("leftOutWords").toString(),
                 "TQSL left out 2 contacts. LoTW had them already, or they are outside the dates of your certificate.");
        QCOMPARE(state.value("leftOutContacts").toArray().size(), 2);
        QCOMPARE(state.value("leftOutContacts").toArray().at(0).toObject().value("call").toString(), "DL9QXC");
        // Not every day, and not with the others.
        bench.now = bench.now.addDays(1);
        QVERIFY(isEmpty(bench.take()));
        QVERIFY(bench.isOk("retry"));
        QVERIFY(isEmpty(bench.take()));
        QVERIFY(bench.isOk("retry", {{"leftOut", true}}));
        QCOMPARE(bench.does("state").value("leftOut").toInt(), 0);
        QJsonObject lot = bench.take();
        QCOMPARE(callsIn(lot).size(), 2);
        QVERIFY(bench.report(lot, "some-duplicates").value("counted").toBool());
        state = bench.does("state");
        QCOMPARE(state.value("leftOutWords").toString(),
                 "TQSL left out some of 2 contacts and does not say which. "
                 "LoTW had them already, or they are outside the dates of your certificate.");
        // One that LoTW confirms is there.
        const QUuid uid(state.value("leftOutContacts").toArray().at(0).toObject().value("uid").toString());
        bench.ask<ApplyResult>([uid](LogbookStore& store) {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.source = LogSource::Lotw;
            set.changes = {{uid, LogAction::Edit, store.contact(uid)->rev, {{"LOTW_QSL_RCVD", "Y"}}}};
            return store.apply(set);
        });
        QCOMPARE(bench.does("state").value("leftOut").toInt(), 1);
        QVERIFY(bench.isOk("retry", {{"leftOut", true}}));
        lot = bench.take();
        QCOMPARE(callsIn(lot).size(), 1);
        QVERIFY(bench.report(lot, "sent").value("counted").toBool());
        QCOMPARE(bench.does("state").value("leftOut").toInt(), 0);
    }

    void contactsFromBeforeAreCounted()
    {
        Bench bench;
        bench.apply({contact("JA9QXD", "20261221"), contact("DL9QXC")});
        QVERIFY(bench.sending(false));
        const QJsonObject state = bench.does("state");
        QCOMPARE(state.value("before").toInt(), 1);
        QCOMPARE(state.value("beforeDay").toString(), "2026-12-22");
    }

    void theOperatorCanTryAgainAtOnce()
    {
        Bench bench;
        bench.apply({contact("JA9QXD")});
        QVERIFY(bench.sending());
        bench.report(bench.take(), "certificate-expired");
        QVERIFY(isEmpty(bench.take()));
        QVERIFY(bench.isOk("retry"));
        QCOMPARE(callsIn(bench.take()), QStringList{"JA9QXD"});
    }

    void onceADay()
    {
        Bench bench;
        bench.apply({contact("JA9QXD")});
        QVERIFY(bench.sending());
        QVERIFY(bench.report(bench.take(), "sent").value("counted").toBool());
        bench.apply({contact("DL9QXC")});
        const QJsonObject none = bench.take();
        QVERIFY(isEmpty(none) && none.value("waitSec").toInt() == 3600);
        QCOMPARE(bench.waiting(), 1);
        QCOMPARE(bench.problem(), ""); // It is only not time yet.
        bench.now = bench.now.addSecs(15 * 3600); // Past 3 in the morning.
        QCOMPARE(callsIn(bench.take()), QStringList{"DL9QXC"});
    }

    void noContactIsLentTwice()
    {
        Bench bench;
        bench.apply({contact("JA9QXD")});
        QVERIFY(bench.sending());
        const QJsonObject first = bench.take();
        QCOMPARE(callsIn(first).size(), 1);
        const QJsonObject other = bench.take();
        QVERIFY(isEmpty(other));
        QCOMPARE(other.value("waitSec").toInt(), LotwLog::kLeaseSec);
        // Not after a restart either.
        bench.start();
        QVERIFY(isEmpty(bench.take()));
        bench.now = bench.now.addSecs(LotwLog::kLeaseSec);
        const QJsonObject second = bench.take();
        QCOMPARE(callsIn(second).size(), 1);
        // The first computer reports after all. The second one has it now.
        const QJsonObject late = bench.report(first, "sent");
        QVERIFY(late.value("ok").toBool() && !late.value("counted").toBool(true));
        QCOMPARE(bench.waiting(), 1);
        QVERIFY(isEmpty(bench.take())); // It is still lent.
        QVERIFY(bench.report(second, "all-duplicates").value("counted").toBool());
        QCOMPARE(bench.waiting(), 0);
        QVERIFY(!bench.does("report", {{"lease", QUuid::createUuid().toString()}, {"outcome", "sent"}}).value("counted").toBool(true));
        QVERIFY(!bench.isOk("report", {{"lease", first.value("lease")}, {"outcome", "fine"}}));
    }

    void aLateReportCountsWhenNobodyElseHasThem()
    {
        Bench bench;
        bench.apply({contact("JA9QXD")});
        QVERIFY(bench.sending());
        const QJsonObject lot = bench.take();
        bench.now = bench.now.addSecs(3600);
        QVERIFY(bench.report(lot, "sent").value("counted").toBool());
        QCOMPARE(bench.waiting(), 0);
        QVERIFY(isEmpty(bench.take()));
    }

    void whatChangedMeanwhileIsSentAgain()
    {
        Bench bench;
        const QVector<ContactChange> contacts{contact("JA9QXD"), contact("DL9QXC")};
        bench.apply(contacts);
        QVERIFY(bench.sending());
        const QJsonObject lot = bench.take();
        bench.apply({{contacts.at(1).uid, LogAction::Edit, 1, {{"BAND", "40m"}}}});
        QVERIFY(bench.report(lot, "sent").value("counted").toBool());
        const QJsonObject again = bench.take();
        QCOMPARE(callsIn(again), QStringList{"DL9QXC"});
        QVERIFY(again.value("adif").toString().contains("<BAND:3>40m "));
        // And one whose TQSL location was changed.
        QVERIFY(bench.isOk("set", {{"location", "home"}, {"tqsl", "Cabin"}}));
        QVERIFY(bench.report(again, "sent").value("counted").toBool());
        QCOMPARE(callsIn(bench.take({"Cabin"})), QStringList{"DL9QXC"});
    }

    void doNotSend()
    {
        Bench bench;
        bench.apply({contact("JA9QXD"), contact("DL9QXC", "20261222", {{"APP_NEREUS_LOCATION", ""}})});
        QVERIFY(bench.isOk("set", {{"location", "home"}, {"send", false}}));
        QVERIFY(bench.isOk("set", {{"enabled", true}, {"older", true}}));
        QVERIFY(isEmpty(bench.does("take")));
        const QJsonObject state = bench.does("state");
        QCOMPARE(state.value("waiting").toInt(), 1); // The other one has no choice yet.
        QVERIFY(state.value("problem").toString().startsWith("Contacts without a location have no TQSL location"));
        const QJsonObject home = state.value("locations").toArray().at(1).toObject();
        QCOMPARE(home.value("location").toString(), "home");
        QVERIFY(home.value("chosen").toBool() && !home.value("send").toBool(true));
        QVERIFY(bench.isOk("set", {{"location", ""}, {"send", false}}));
        QCOMPARE(bench.does("state").value("state").toString(), "ok");
        QVERIFY(isEmpty(bench.does("take")));
        // The operator changes that.
        QVERIFY(bench.isOk("set", {{"location", "home"}, {"tqsl", "Home"}}));
        QCOMPARE(callsIn(bench.take()), QStringList{"JA9QXD"});
    }

    void whyNothingGoes()
    {
        Bench bench;
        bench.apply({contact("JA9QXD")});
        QVERIFY(bench.sending());
        const QString noComputer = "Contacts for LoTW wait for a computer that runs NereusSDR and has TQSL with the "
                                   "location Home. 1 contact is waiting. Nothing is lost.";
        QCOMPARE(bench.problem(), noComputer);
        QVERIFY(isEmpty(bench.does("take", {{"tqsl", false}})));
        QCOMPARE(bench.problem(), problemText("lotw", ServiceProblem::ProgramMissing, 1));
        QCOMPARE(bench.does("state").value("state").toString(), "broken");
        QVERIFY(isEmpty(bench.take({"Cabin"})));
        QCOMPARE(bench.problem(), noComputer);
        QVERIFY(!isEmpty(bench.take()));
        QCOMPARE(bench.problem(), "");
    }

    void confirmations()
    {
        Bench bench(true);
        bench.apply({contact("JA9QXD"), contact("DL9QXC")});
        QTRY_VERIFY_WITH_TIMEOUT(!bench.does("state").value("confirmationsAt").toString().isEmpty(), 30000);
        QCOMPARE(bench.lotw.requests.size(), 1);
        const FakeHttpService::Request first = bench.lotw.requests.first();
        QCOMPARE(first.verb, QByteArray("GET"));
        QCOMPARE(first.path, QByteArray("/lotwuser/lotwreport.adi?login=k9qxa&password=walrus%2Blan%26tern%2520"
                                        "&qso_query=1&qso_qsl=yes&qso_qslsince=1900-01-01"));
        QCOMPARE(bench.since(), "2026-12-22 03:04:05");

        // The next night, from that date on.
        bench.lotw.answer(200, reportOf(kConfirmed + QByteArray(kConfirmed).replace("JA9QXD", "ZS9QXH"), "2026-12-23 01:00:00"));
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTRY_COMPARE_WITH_TIMEOUT(bench.since(), "2026-12-23 01:00:00", 30000);
        QCOMPARE(bench.lotw.requests.size(), 2);
        QVERIFY(bench.lotw.requests.last().path.endsWith("&qso_qslsince=2026-12-22"));
        const QJsonObject state = bench.does("state");
        QCOMPARE(state.value("confirmed").toInt(), 1);
        QCOMPARE(state.value("notInLog").toInt(), 1);
        const auto rows = bench.ask<LogPage>([](LogbookStore& store) { return store.page(LogFilter(), LogSort(), 0, -1); }).rows;
        for (const LogContact& row : rows) { QCOMPARE(row.field("LOTW_QSL_RCVD"), row.entry.call == "JA9QXD" ? "Y" : ""); }

        // The operator asks for all of them.
        QVERIFY(!bench.isOk("since", {{"date", "soon"}}));
        QVERIFY(bench.isOk("since", {{"date", ""}}));
        QTRY_COMPARE_WITH_TIMEOUT(bench.lotw.requests.size(), 3, 30000);
        QVERIFY(bench.lotw.requests.last().path.endsWith("&qso_qslsince=1900-01-01"));
    }

    // The first report can hold twenty years.
    void aVeryLongReportIsTakenIn()
    {
        Bench bench(true);
        bench.apply({contact("JA9QXD"), contact("DL9QXC")});
        QTRY_VERIFY_WITH_TIMEOUT(!bench.does("state").value("confirmationsAt").toString().isEmpty(), 30000);
        const QByteArray filler = "<CALL:5>K9QXB\r\n<BAND:3>20M\r\n<MODE:3>FT8\r\n<QSO_DATE:8>20200101\r\n<TIME_ON:6>100500\r\n<QSL_RCVD:1>N\r\n<COMMENT:30000>"
            + QByteArray("<eor> ").repeated(5000) + "\r\n<eor>\r\n";
        bench.lotw.answer(200, reportOf(kConfirmed + filler.repeated(1300) + QByteArray(kConfirmed).replace("JA9QXD", "DL9QXC"), "2026-12-23 01:00:00"));
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTRY_VERIFY_WITH_TIMEOUT(bench.since() == "2026-12-23 01:00:00" || !bench.problem().isEmpty(), 60000);
        QCOMPARE(bench.problem(), "");
        QCOMPARE(bench.since(), "2026-12-23 01:00:00");
        QCOMPARE(bench.does("state").value("confirmed").toInt(), 2);
        QCOMPARE(bench.does("state").value("notInLog").toInt(), 0);
        bench.lotw.answerRaw("HTTP/1.1 200 Invented\r\nContent-Length: 999999999999\r\n\r\n<EOH>");
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTRY_VERIFY_WITH_TIMEOUT(!bench.problem().isEmpty(), 30000);
        QVERIFY2(bench.problem().contains("too large"), qPrintable(bench.problem()));
        QCOMPARE(bench.since(), "2026-12-23 01:00:00");
    }

    void onlyAWholeReportIsTaken_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<QByteArray>("page");
        QTest::addColumn<ServiceProblem>("problem");
        QTest::newRow("no end of header") << 200 << reportOf(kConfirmed).replace("<eoh>", "") << ServiceProblem::BadAnswer;
        QTest::newRow("cut short") << 200 << reportOf(kConfirmed).replace("<APP_LoTW_EOF>", "") << ServiceProblem::BadAnswer;
        QTest::newRow("a page to sign in") << 200 << QByteArray("<HTML><FORM>Log in to LoTW</FORM></HTML>") << ServiceProblem::BadAnswer;
        QTest::newRow("nothing") << 200 << QByteArray() << ServiceProblem::BadAnswer;
        QTest::newRow("too often") << 200 << QByteArray("<B>Page Request Limit!</B>") << ServiceProblem::NoAnswer;
        QTest::newRow("no service") << 503 << QByteArray("later") << ServiceProblem::NoAnswer;
        QTest::newRow("elsewhere") << 302 << QByteArray() << ServiceProblem::BadAnswer;
        QTest::newRow("password") << 200 << kPage << ServiceProblem::PasswordRefused;
    }
    void onlyAWholeReportIsTaken()
    {
        QFETCH(int, status);
        QFETCH(QByteArray, page);
        QFETCH(ServiceProblem, problem);
        Bench bench(true);
        bench.apply({contact("JA9QXD")});
        QTRY_VERIFY_WITH_TIMEOUT(!bench.does("state").value("confirmationsAt").toString().isEmpty(), 30000);
        bench.lotw.answer(status, page);
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTRY_COMPARE_WITH_TIMEOUT(bench.problem(), problemText("lotw", problem, 0), 30000);
        QCOMPARE(bench.since(), "2026-12-22 03:04:05");
        QCOMPARE(bench.lotw.requests.size(), 2);
        const auto rows = bench.ask<LogPage>([](LogbookStore& store) { return store.page(LogFilter(), LogSort(), 0, -1); }).rows;
        QCOMPARE(rows.first().field("LOTW_QSL_RCVD"), "");
        if (problem == ServiceProblem::PasswordRefused) { return; }
        // Later it goes on from the same date.
        bench.now = bench.now.addSecs(3600);
        bench.service->work();
        QTRY_COMPARE_WITH_TIMEOUT(bench.problem(), "", 30000);
        QVERIFY(bench.lotw.requests.last().path.endsWith("&qso_qslsince=2026-12-22"));
    }

    void thePasswordStaysInTheRequest()
    {
        Bench bench;
        bench.apply({contact("JA9QXD")});
        QVERIFY(bench.sending());
        bench.lotw.answer(200, kPage + kPassword); // It repeats what it was sent.
        QVERIFY(!bench.isOk("signIn", {{"user", kUser}, {"password", kPassword}}));
        QVERIFY(!bench.shelf->kept);
        QVERIFY(bench.isOk("signIn", {{"user", kUser}, {"password", kPassword}}));
        QTRY_VERIFY_WITH_TIMEOUT(!bench.does("state").value("confirmationsAt").toString().isEmpty(), 30000);
        QTRY_VERIFY_WITH_TIMEOUT(bench.isOk("test"), 30000);
        // Every way in which a request can fail.
        for (const auto& [status, page] : {std::pair<int, QByteArray>{500, "no"}, {404, "no"}, {200, "no " + QByteArray(kPassword)}}) {
            bench.lotw.answer(status, page);
            QVERIFY(bench.isOk("retry"));
            QTRY_VERIFY_WITH_TIMEOUT(bench.problem().startsWith("LoTW"), 30000);
        }
        bench.lotw.answerRaw("HTTP/1.1 302 Found\r\nLocation: http://127.0.0.1:1/elsewhere\r\nContent-Length: 0\r\n\r\n");
        QVERIFY(bench.isOk("retry"));
        QTRY_VERIFY_WITH_TIMEOUT(bench.problem().startsWith("LoTW"), 30000);
        bench.lotw.answerAlways(200, kPage);
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTRY_COMPARE_WITH_TIMEOUT(bench.problem(), problemText("lotw", ServiceProblem::PasswordRefused, 1), 30000);
        // It is not tried again, also not after a restart.
        const qsizetype asked = bench.lotw.requests.size();
        bench.start();
        QTRY_COMPARE_WITH_TIMEOUT(bench.problem(), problemText("lotw", ServiceProblem::PasswordRefused, 1), 30000);
        QVERIFY(!bench.isOk("since"));
        QCOMPARE(bench.lotw.requests.size(), asked);
        QVERIFY(bench.isOk("signOut"));
        QVERIFY(bench.does("state").value("enabled").toBool()); // Contacts need no password.

        for (const char* const part : {"walrus", "tern"}) {
            QVERIFY(!bench.said.contains(part));
            for (const char* const end : {"", "-wal"}) {
                QFile file(bench.path() + end);
                if (file.open(QIODevice::ReadOnly)) { QVERIFY(!file.readAll().contains(part)); }
            }
            const QMutexLocker lock(&s_mutex);
            QVERIFY(!s_logged.contains(part));
        }
        QVERIFY(!bench.said.contains(kUser) && !bench.said.contains("lotwreport"));
        {
            const QMutexLocker lock(&s_mutex);
            QVERIFY(!s_logged.contains("lotwreport"));
        }
        // A bundle is compressed, so what it is made from is looked at above.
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

    // From the log through the stand-in for TQSL and back.
    void aComputerWithTqslSendsThem()
    {
        Bench bench;
        bench.apply({contact("JA9QXD"), contact("DL9QXC", "20261222", {{"APP_NEREUS_LOCATION", "club"}})});
        QVERIFY(bench.isOk("set", {{"location", "club"}, {"tqsl", "Club"}})); // Not on this computer.
        qputenv("FAKE_TQSL_DIR", bench.dir.path().toUtf8());
        qputenv("FAKE_TQSL_SAYS", "Final Status: Success (0)\n");
        qputenv("FAKE_TQSL_EXIT", "0");
        QFile file(bench.dir.filePath("station_data"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("<StationDataFile><StationData name=\"Home\"><CALL>K9QXA</CALL></StationData></StationDataFile>");
        file.close();
        const auto runs = [&bench] { return QDir(bench.dir.path()).entryList({"run-*.json"}).size(); };

        LocalLogbookAccess access;
        LotwSigner signer(&access);
        signer.runnerForTest().setPlacesForTest({QStringLiteral(NEREUS_FAKE_TQSL)}, {file.fileName()});
        access.setService(bench.logbook.get());
        QVERIFY(bench.sending());
        QCOMPARE(runs(), 0);
        QTRY_VERIFY_WITH_TIMEOUT((signer.work(), bench.waiting() == 1), 60000);
        QCOMPARE(runs(), 1);
        QFile run(bench.dir.filePath("run-0.json"));
        QVERIFY(run.open(QIODevice::ReadOnly));
        const QJsonObject seen = QJsonDocument::fromJson(run.readAll()).object();
        QCOMPARE(callsIn(seen), QStringList{"JA9QXD"});
        QCOMPARE(seen.value("arguments").toArray().at(6).toString(), "Home");
        QVERIFY(bench.problem().contains("TQSL with the location Club"));

        // Another computer's "Home" is another station, so nothing is signed
        // there until the operator chose that one.
        QVERIFY(bench.isOk("set", {{"location", "club"}, {"send", false}}));
        bench.apply({contact("G9QXA", "20261222", {{"STATION_CALLSIGN", "W9QXY"}})});
        QVERIFY(bench.isOk("set", {{"location", "home"}, {"tqsl", "Home"}, {"callsign", "W9QXY"}, {"grid", "EM12"}}));
        QVERIFY(bench.isOk("retry"));
        signer.work();
        QTest::qWait(500);
        QCOMPARE(runs(), 1);
        QVERIFY2(bench.problem().contains("TQSL with the location Home"), qPrintable(bench.problem()));

        // Without TQSL the Core hears why.
        QVERIFY(!signer.choose(bench.dir.path()));
        signer.runnerForTest().setPlacesForTest({}, {});
        bench.start(); // It forgets who asked.
        QCOMPARE(signer.program(), "");
        signer.work();
        QTRY_VERIFY_WITH_TIMEOUT(bench.problem() == problemText("lotw", ServiceProblem::ProgramMissing, 1), 30000);
        QCOMPARE(runs(), 1);
    }
};

QTEST_GUILESS_MAIN(TestLotwService)
#include "tst_lotw_service.moc"
