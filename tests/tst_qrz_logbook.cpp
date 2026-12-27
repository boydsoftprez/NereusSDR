// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of what the Core does with a QRZ logbook.
#include "MainThreadHold.h"
#include "core/AdifLog.h"
#include "core/LogbookStore.h"
#include "core/SupportBundle.h"
#include "core/logbook/Confirmations.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/QrzLogbook.h"
#include "fakes/FakeHttpService.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/PanelTable.h"
#include "gui/logbook/panels/QrzLogbookPanel.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QMutex>
#include <QPushButton>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QUrlQuery>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeHttpService;

namespace {

using Fields = QMap<QString, QString>;
constexpr auto kKey = "WALR-US+1-L&N=-TERN"; // It may not go as it is in a form.
const QByteArray kNothing = "RESULT=FAIL&REASON=no%20log%20entries%20found&COUNT=0";
const QByteArray kStatus = "RESULT=OK&ACTION=STATUS&CALLSIGN=K1ABC&COUNT=3105";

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
        if (service != "qrzLogbook") { return false; }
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

ContactChange contact(const QString& call, const char* day, const Fields& more = {})
{
    Fields fields{{"CALL", call}, {"QSO_DATE", day}, {"TIME_ON", "100000"}, {"BAND", "20m"}, {"MODE", "FT8"}, {"RST_SENT", "-05"}};
    for (auto it = more.cbegin(); it != more.cend(); ++it) { fields.insert(it.key(), it.value()); }
    return {QUuid::createUuid(), LogAction::Add, 0, fields};
}

QByteArray adif(const Fields& fields)
{
    QByteArray out;
    for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
        const QByteArray value = it.value().toUtf8();
        out += '<' + it.key().toLatin1() + ':' + QByteArray::number(value.size()) + '>' + value + ' ';
    }
    return out + "<eor>\n";
}
QByteArray theirs(const QString& call, const char* day, int id, const Fields& more = {})
{
    Fields fields = contact(call, day, more).fields;
    fields.insert("APP_QRZLOG_LOGID", QString::number(id));
    return adif(fields);
}
QByteArray page(const QByteArray& records, int count = -1)
{
    return "RESULT=OK" + (count < 0 ? QByteArray() : "&COUNT=" + QByteArray::number(count)) + "&ADIF=" + records;
}

struct Bench {
    QTemporaryDir dir;
    FakeHttpService qrz;
    std::shared_ptr<Shelf> shelf = std::make_shared<Shelf>();
    std::unique_ptr<LogbookService> logbook;
    std::unique_ptr<QrzLogbook> service;
    QDateTime now{QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc()};
    QString station{"K1ABC"};
    QString said; // To the devices.

    // With a key, and the nightly confirmations read.
    explicit Bench(bool signedIn = true, const QJsonObject& options = {{"callsign", "K1ABC"}})
    {
        if (signedIn) { shelf->kept = SignIn{{}, kKey, options}; }
        logbook = std::make_unique<LogbookService>(LogbookPlaces{path(), dir.filePath("backups"), dir.path()}, [this] { return now; });
        qrz.answerAlways(200, kNothing);
        start();
    }
    QString path() const { return dir.filePath("station-logbook.sqlite"); }
    void start()
    {
        service.reset();
        service = std::make_unique<QrzLogbook>(logbook.get(), std::make_unique<FakeStore>(shelf));
        service->setEndpointForTest(QUrl(qrz.address("/api")), 1);
        service->setClock([this] { return now; });
        service->setStationCall([this] { return station; });
    }
    template <typename T>
    T ask(std::function<T(LogbookStore&)> work)
    {
        std::optional<T> out;
        logbook->worker()->ask<T>(logbook.get(), std::move(work), [&out](T answer) { out = std::move(answer); });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 30000)) { qFatal("no answer"); }
        return *out;
    }
    void change(const QVector<ContactChange>& changes, LogSource source = LogSource::Operator)
    {
        for (qsizetype at = 0; at < changes.size(); at += LogbookStore::kBatch) {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.source = source;
            set.changes = changes.mid(at, LogbookStore::kBatch);
            ask<ApplyResult>([set](LogbookStore& store) { return store.apply(set); });
        }
    }
    LogContact in(const QUuid& uid)
    {
        return ask<LogContact>([uid](LogbookStore& store) { return store.contact(uid).value_or(LogContact()); });
    }
    qint64 contacts()
    {
        return ask<qint64>([](LogbookStore& store) { return store.page({}, {}, 0, 0).total; });
    }
    qint64 head()
    {
        return ask<qint64>([](LogbookStore& store) { return store.headSeq(); });
    }
    // As a paired device asks.
    QJsonObject does(const QString& what, QJsonObject more = {})
    {
        more.insert("v", 2);
        more.insert("type", "service");
        more.insert("service", "qrzLogbook");
        more.insert("do", what);
        std::optional<QString> out;
        logbook->exchange(QString::fromUtf8(QJsonDocument(more).toJson()), LogDevice("Phone", "phone"), {}, logbook.get(),
                          [&out](const QString& reply, bool) { out = reply; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 30000)) { qFatal("no answer"); }
        said += *out;
        return QJsonDocument::fromJson(out->toUtf8()).object();
    }
    QJsonObject state() { return does("state"); }
    int waiting() { return state().value("waiting").toInt(-1); }
    // The first look at the confirmations is over, so what is answered next is
    // for what the test asks.
    bool settled()
    {
        return QTest::qWaitFor([this] { return !state().value("confirmationsAt").toString().isEmpty(); }, 30000);
    }
    bool sending(bool older)
    {
        const QJsonObject answer = does("set", {{"enabled", true}, {"older", older}});
        if (!answer.value("ok").toBool()) { qWarning() << answer; }
        return answer.value("ok").toBool();
    }
    QList<QUrlQuery> asked(const char* action) const
    {
        QList<QUrlQuery> out;
        for (const auto& request : qrz.requests) {
            const QUrlQuery form(QString::fromUtf8(request.body));
            if (form.queryItemValue("ACTION") == QLatin1String(action)) { out << form; }
        }
        return out;
    }
    // Compares, and answers what `state` says when that is over.
    QJsonObject compare()
    {
        if (!does("compare").value("ok").toBool()) { return {}; }
        QJsonObject out;
        const bool over = QTest::qWaitFor([&] {
            out = state().value("compare").toObject();
            return out.value("phase").toString() == "done" || out.value("phase").toString() == "failed";
        }, 30000);
        return over ? out : QJsonObject();
    }
    QJsonArray rows(const QJsonObject& compared, const char* list)
    {
        return does("compared", {{"compare", compared.value("id")}, {"list", list}, {"after", 0}}).value("rows").toArray();
    }
    QJsonObject bringIn(const QJsonObject& compared, QJsonObject more)
    {
        more.insert("compare", compared.value("id"));
        if (!does("bringIn", more).value("ok").toBool()) { return {}; }
        QJsonObject out;
        const bool over = QTest::qWaitFor([&] {
            out = state().value("bringIn").toObject();
            return out.value("phase").toString() != "running";
        }, 30000);
        return over ? out : QJsonObject();
    }
    ApplyResult undo(const QString& group)
    {
        std::optional<ApplyResult> out;
        logbook->undo(QUuid(group), QUuid::createUuid(), {}, logbook.get(), [&out](const ApplyResult& result) { out = result; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 30000)) { qFatal("no answer"); }
        return *out;
    }
    int notInLog()
    {
        return ask<int>([](LogbookStore& store) { return Confirmations::unmatched(store, 100).total; });
    }
};

const QJsonObject kAll{{"all", true}};

} // namespace

class TestQrzLogbook : public QObject {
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
        QVERIFY(!s_logged.contains("WALR") && !s_logged.contains("TERN"));
    }

    void answersAreReadCarefully_data()
    {
        using Kind = QrzLogbook::Reply::Kind;
        QTest::addColumn<QByteArray>("body");
        QTest::addColumn<int>("kind");
        QTest::addColumn<int>("problem");
        QTest::addColumn<QString>("reason");
        const auto row = [](const char* name, const QByteArray& body, Kind kind, ServiceProblem problem, const char* reason = "") {
            QTest::newRow(name) << body << int(kind) << int(problem) << QString(reason);
        };
        row("added", "RESULT=OK&LOGID=130877825&COUNT=1", Kind::Ok, ServiceProblem::None);
        row("a duplicate", "RESULT=FAIL&REASON=Unable to add QSO to database: duplicate&EXTENDED=", Kind::Duplicate, ServiceProblem::None,
            "Unable to add QSO to database: duplicate");
        row("a duplicate, encoded", "STATUS=FAIL&RESULT=FAIL&REASON=Unable%20to%20add%20QSO%20to%20database%3A%20duplicate", Kind::Duplicate,
            ServiceProblem::None, "Unable to add QSO to database: duplicate");
        row("refused", "RESULT=FAIL&REASON=wrong%20station_callsign", Kind::Refused, ServiceProblem::None, "wrong station_callsign");
        row("key", "RESULT=AUTH", Kind::Refused, ServiceProblem::KeyRefused);
        row("key, as a status", "STATUS=AUTH&REASON=invalid%20api%20key", Kind::Refused, ServiceProblem::KeyRefused, "invalid api key");
        row("key, as a failure", "RESULT=FAIL&REASON=invalid api key", Kind::Refused, ServiceProblem::KeyRefused, "invalid api key");
        row("subscription", "RESULT=FAIL&REASON=user%20does%20not%20have%20a%20valid%20QRZ%20subscription", Kind::Refused,
            ServiceProblem::SubscriptionEnded, "user does not have a valid QRZ subscription");
        row("nothing", kNothing, Kind::Nothing, ServiceProblem::None, "no log entries found");
        row("a page", "<HTML>Please sign in to this network</HTML>", Kind::Bad, ServiceProblem::BadAnswer);
        row("empty", "", Kind::Bad, ServiceProblem::BadAnswer);
    }
    void answersAreReadCarefully()
    {
        QFETCH(QByteArray, body);
        QFETCH(int, kind);
        QFETCH(int, problem);
        QFETCH(QString, reason);
        const QrzLogbook::Reply reply = QrzLogbook::read(body);
        QCOMPARE(int(reply.kind), kind);
        QCOMPARE(int(reply.problem), problem);
        QCOMPARE(reply.reason, reason);
    }

    void recordsAreTheRestOfTheAnswer()
    {
        const QByteArray one = theirs("JA9QXD", "20261220", 41, {{"COMMENT", "R&B=fun & COUNT=9&RESULT=FAIL"}});
        const QByteArray two = theirs("DL9QXC", "20261220", 42);
        for (const QByteArray& body : {page(one + two, 2), page(one + two), "COUNT=2&RESULT=OK&LOGIDS=41,42&ADIF=" + one + two,
                                       "ADIF=" + (one + two).trimmed() + "&RESULT=OK&COUNT=2",
                                       "RESULT=OK&ADIF=" + QUrl::toPercentEncoding(QString::fromUtf8(one + two)),
                                       page((one + two).replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;"), 2)}) {
            const QrzLogbook::Reply reply = QrzLogbook::read(body);
            QCOMPARE(int(reply.kind), int(QrzLogbook::Reply::Kind::Ok));
            QCOMPARE(reply.count, 2);
            QCOMPARE(reply.lastId, 42);
            QVERIFY(reply.whole);
            QVERIFY(reply.adif.contains("R&B=fun & COUNT=9&RESULT=FAIL "));
        }
        QVERIFY(!QrzLogbook::read(page(one, 2)).whole);
        QVERIFY(!QrzLogbook::read(page(one + two.left(40))).whole);
        QVERIFY(!QrzLogbook::read("RESULT=OK&COUNT=2").whole);
    }

    void offUntilTurnedOnFromToday()
    {
        Bench bench;
        bench.change({contact("JA9QXD", "20261221"), contact("DL9QXC", "20250101"), contact("G9QXA", "20261220", {{"APP_QRZLOG_LOGID", "7"}}),
                      contact("G8QXA", "20261220", {{"APP_NEREUS_QRZUP", "Y"}})});
        QVERIFY(bench.settled());
        const QJsonObject ask = bench.does("set", {{"enabled", true}});
        QVERIFY(!ask.value("ok").toBool(true) && ask.value("needsStart").toBool());
        QCOMPARE(ask.value("older").toInt(), 2);
        QVERIFY(!bench.state().value("enabled").toBool(true));
        QVERIFY(bench.asked("INSERT").isEmpty());

        QVERIFY(bench.sending(false));
        bench.qrz.answer(200, "RESULT=OK&LOGID=130877825&COUNT=1");
        const ContactChange first = contact("F9QXB", "20261222", {{"COMMENT", "50% & more+"}, {"NOTES", "mine"}, {"APP_NEREUS_LOCATION", "Home"},
                                                                  {"LOTW_QSL_SENT", "Y"}});
        bench.change({first, contact("I9QXE", "20261221")});
        bench.change({contact("EA9QXF", "20261222")}, LogSource::Import); // From a file.
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("INSERT").size(), 1, 30000);
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        const QUrlQuery form = bench.asked("INSERT").first();
        QCOMPARE(form.queryItemValue("KEY", QUrl::FullyDecoded), kKey);
        const Fields sent = LogbookStore::fieldsIn(form.queryItemValue("ADIF", QUrl::FullyDecoded).toUtf8());
        QCOMPARE(sent.keys(), (QStringList{"BAND", "CALL", "COMMENT", "MODE", "QSO_DATE", "RST_SENT", "TIME_ON"}));
        QCOMPARE(sent.value("COMMENT"), "50% & more+");
        QCOMPARE(bench.ask<QString>([uid = first.uid](LogbookStore& store) {
            return ServiceLog(store, "qrzLogbook", QrzLogbook::kDestination, {}).numberOf(uid).value_or("?");
        }), "130877825");
        QCOMPARE(bench.state().value("state").toString(), "ok");
        QVERIFY(!bench.state().value("lastOk").toString().isEmpty());
        // It is not sent a second time.
        bench.start();
        QTRY_VERIFY_WITH_TIMEOUT(bench.state().value("signedIn").toBool(), 30000); // The key is read beside this thread.
        QVERIFY(bench.sending(false));
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        QCOMPARE(bench.asked("INSERT").size(), 1);
        for (const auto& request : bench.qrz.requests) { QVERIFY(!request.body.contains("REPLACE")); }
    }

    void aDuplicateIsSentAndARefusedOneIsListed()
    {
        Bench bench;
        QVERIFY(bench.settled());
        bench.change({contact("JA9QXD", "20261220"), contact("DL9QXC", "20261220"), contact("G9QXA", "20261220")}, LogSource::Import);
        bench.qrz.answer(200, "RESULT=FAIL&REASON=Unable%20to%20add%20QSO%20to%20database%3A%20duplicate");
        bench.qrz.answer(200, "RESULT=FAIL&REASON=Unable%20to%20add%20QSO%20to%20database%3A%20outside%20date%20range%20" + QUrl::toPercentEncoding(kKey));
        bench.qrz.answer(200, "RESULT=OK&LOGID=3");
        QVERIFY(bench.sending(true));
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("INSERT").size(), 3, 30000);
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 1, 30000);
        const QJsonObject state = bench.state();
        const QJsonObject refused = state.value("refused").toArray().at(0).toObject();
        QCOMPARE(refused.value("call").toString(), "DL9QXC");
        QCOMPARE(refused.value("reason").toString(), "Unable to add QSO to database: outside date range (key)");
        QCOMPARE(state.value("problem").toString(), "QRZ did not take 1 contact. Correct it in the log and try again.");
        QCOMPARE(state.value("older").toInt(), 1); // Only that one is not there.
    }

    void whatChangesAfterItWasSentIsSaidAndNotSent()
    {
        Bench bench;
        QVERIFY(bench.settled());
        const ContactChange sent = contact("JA9QXD", "20261222");
        const ContactChange other = contact("DL9QXC", "20261222");
        const ContactChange third = contact("G9QXA", "20261222");
        bench.change({sent, other, third});
        for (const char* number : {"1", "2", "3"}) { bench.qrz.answer(200, QByteArray("RESULT=OK&LOGID=") + number); }
        QVERIFY(bench.sending(false));
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("INSERT").size(), 3, 30000);
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        QCOMPARE(bench.state().value("changedSinceSent").toInt(-1), 0);

        bench.change({{sent.uid, LogAction::Edit, bench.in(sent.uid).rev, {{"NAME", "Taro"}}}, {other.uid, LogAction::Delete, 0, {}}});
        // A confirmation is no correction, and what was put back is as it was.
        bench.change({{third.uid, LogAction::Edit, bench.in(third.uid).rev, {{"EQSL_QSL_RCVD", "Y"}}}}, LogSource::Eqsl);
        bench.change({{third.uid, LogAction::Edit, bench.in(third.uid).rev, {{"RST_SENT", "-10"}}}});
        bench.change({{third.uid, LogAction::Edit, bench.in(third.uid).rev, {{"RST_SENT", "-05"}}}});
        QCOMPARE(bench.state().value("changedSinceSent").toInt(-1), 2);
        const QJsonArray rows = bench.rows({}, "changed");
        QCOMPARE(rows.size(), 2);
        QHash<QString, bool> deleted;
        for (const QJsonValue& row : rows) { deleted.insert(row["call"].toString(), row["deleted"].toBool()); }
        QCOMPARE(deleted, (QHash<QString, bool>{{"JA9QXD", false}, {"DL9QXC", true}}));
        QCOMPARE(bench.asked("INSERT").size(), 3);
    }

    void confirmationsSetOnlyWhatQrzSays()
    {
        Bench bench(false);
        const ContactChange logged = contact("JA9QXD", "20261222", {{"NAME", "Taro"}});
        bench.change({logged});
        bench.qrz.answer(200, kStatus);
        bench.qrz.answer(200, page(theirs("JA9QXD", "20261222", 5, {{"APP_QRZLOG_STATUS", "C"}, {"APP_QRZLOG_QSLDATE", "20261222"}, {"NAME", "Someone"},
                                                                    {"QSL_RCVD", "Y"}, {"LOTW_QSL_RCVD", "Y"}})));
        const QJsonObject in = bench.does("signIn", {{"key", kKey}});
        QVERIFY(in.value("ok").toBool());
        QCOMPARE(in.value("callsign").toString(), "K1ABC");
        QTRY_COMPARE_WITH_TIMEOUT(bench.state().value("confirmed").toInt(), 1, 30000);
        QCOMPARE(bench.asked("FETCH").first().queryItemValue("OPTION", QUrl::FullyDecoded), "MODSINCE:1900-01-01;STATUS:CONFIRMED;TYPE:ADIF");
        const LogContact after = bench.in(logged.uid);
        QCOMPARE(after.field("APP_QRZLOG_STATUS"), "C");
        QCOMPARE(after.field("APP_QRZLOG_QSLDATE"), "20261222");
        QCOMPARE(after.field("NAME"), "Taro");
        QVERIFY(after.field("QSL_RCVD").isEmpty() && after.field("LOTW_QSL_RCVD").isEmpty() && after.field("APP_QRZLOG_LOGID").isEmpty());
        // The next night it asks for what is newer.
        QVERIFY(bench.settled());
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("FETCH").size(), 2, 30000);
        QCOMPARE(bench.asked("FETCH").last().queryItemValue("OPTION", QUrl::FullyDecoded), "MODSINCE:2026-12-21;STATUS:CONFIRMED;TYPE:ADIF");
        // Not when the operator does not want them.
        QVERIFY(bench.does("set", {{"confirmations", false}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.state().value("confirmationsAt").toString(), "2026-12-23T12:00:00Z", 30000);
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTest::qWait(300);
        QCOMPARE(bench.asked("FETCH").size(), 2);
    }

    void halfAnAnswerAppliesNothing()
    {
        Bench bench;
        QVERIFY(bench.settled());
        const ContactChange logged = contact("JA9QXD", "20261222");
        bench.change({logged});
        const qint64 head = bench.head();
        bench.now = bench.now.addDays(3);
        const QByteArray one = theirs("JA9QXD", "20261222", 5, {{"APP_QRZLOG_STATUS", "C"}});
        bench.qrz.answer(200, page(one + one.left(30)));
        bench.service->work();
        QTRY_COMPARE_WITH_TIMEOUT(bench.state().value("problem").toString(), problemText("qrzLogbook", ServiceProblem::BadAnswer, 0), 30000);
        QCOMPARE(bench.head(), head);
        // It asks from the same day again, and then it is all there.
        bench.qrz.answer(200, page(one, 1));
        QVERIFY(bench.does("retry").value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.state().value("confirmed").toInt(), 1, 30000);
        QCOMPARE(bench.asked("FETCH").size(), 3);
        for (int at : {1, 2}) {
            QCOMPARE(bench.asked("FETCH").at(at).queryItemValue("OPTION", QUrl::FullyDecoded), "MODSINCE:2026-12-21;STATUS:CONFIRMED;TYPE:ADIF");
        }
        QCOMPARE(bench.state().value("problem").toString(), "");
    }

    // The first one can hold twenty years. It is read beside the Core's main
    // thread, and the day to ask from moves on once it is all in.
    void aVeryLongAnswerIsTakenIn()
    {
        Bench bench;
        QVERIFY(bench.settled());
        const ContactChange first = contact("JA9QXD", "20261222"), last = contact("DL9QXC", "20261222");
        bench.change({first, last});
        bench.now = bench.now.addDays(3);
        const Fields yes{{"APP_QRZLOG_STATUS", "C"}};
        const QByteArray filler = theirs("K9QXB", "20200101", 6, {{"APP_QRZLOG_STATUS", "N"}, {"COMMENT", QString("<EOR> & ADIF=").repeated(2300)}});
        QByteArray body = "RESULT=OK&ADIF=" + theirs("JA9QXD", "20261222", 5, yes) + filler.repeated(1300) + theirs("DL9QXC", "20261222", 7, yes);
        QVERIFY(body.size() > 36 * 1024 * 1024);
        const double reading = NereusSDR::Test::MainThreadHold::msOf([&body] { QCOMPARE(QrzLogbook::read(body).lastId, 7); });
        bench.qrz.answer(200, body);
        body.clear();
        NereusSDR::Test::MainThreadHold hold;
        bench.service->work();
        const auto in = [&bench] {
            const QJsonObject state = bench.state();
            return state.value("confirmed").toInt() == 2 || !state.value("problem").toString().isEmpty();
        };
        QTRY_VERIFY_WITH_TIMEOUT(in(), 60000);
        const double worst = hold.worstMs();
        QCOMPARE(bench.state().value("problem").toString(), "");
        QVERIFY2(worst < reading / 2, qPrintable(QStringLiteral("%1 ms, and reading it takes %2 ms").arg(worst).arg(reading)));
        QCOMPARE(bench.in(first.uid).field("APP_QRZLOG_STATUS"), "C");
        QCOMPARE(bench.in(last.uid).field("APP_QRZLOG_STATUS"), "C");
        QTRY_COMPARE_WITH_TIMEOUT(bench.state().value("confirmationsAt").toString(), "2026-12-25T12:00:00Z", 30000);
        QCOMPARE(QDir(bench.dir.path()).entryList({"service-answer*"}, QDir::Files), QStringList());
        bench.now = bench.now.addDays(1);
        bench.service->work();
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("FETCH").size(), 3, 30000);
        QCOMPARE(bench.asked("FETCH").last().queryItemValue("OPTION", QUrl::FullyDecoded), "MODSINCE:2026-12-24;STATUS:CONFIRMED;TYPE:ADIF");
    }

    void whatIsTooLargeIsSaidSo()
    {
        Bench bench;
        QVERIFY(bench.settled());
        bench.now = bench.now.addDays(3);
        bench.qrz.answerRaw("HTTP/1.1 200 Invented\r\nContent-Length: 999999999999\r\n\r\nRESULT=OK&ADIF=<CALL:6>JA9QXD");
        bench.service->work();
        QTRY_VERIFY_WITH_TIMEOUT(!bench.state().value("problem").toString().isEmpty(), 30000);
        const QString said = bench.state().value("problem").toString();
        QVERIFY2(said.contains("too large") && !said.contains("address"), qPrintable(said));
        QVERIFY(bench.does("retry").value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("FETCH").size(), 3, 30000);
        QCOMPARE(bench.asked("FETCH").last().queryItemValue("OPTION", QUrl::FullyDecoded), "MODSINCE:2026-12-21;STATUS:CONFIRMED;TYPE:ADIF");
    }

    void comparingChangesNothing()
    {
        Bench bench;
        QVERIFY(bench.settled());
        const ContactChange same = contact("JA9QXD", "20261220", {{"NAME", "Taro"}, {"RST_RCVD", "-07"}, {"GRIDSQUARE", "PM95vq"}});
        const ContactChange gone = contact("G9QXA", "20261220");
        const ContactChange mine = contact("I9QXE", "20261220");
        bench.change({same, gone, mine});
        bench.change({{gone.uid, LogAction::Delete, 0, {}}});
        const qint64 head = bench.head();
        QByteArray first = theirs("ja9qxd", "20261220", 11, {{"TIME_ON", "100130"}, {"MODE", "MFSK"}, {"SUBMODE", "FT4"}, {"BAND", "20M"}, {"NAME", "TARO"},
                                                             {"RST_RCVD", "-12"}, {"GRIDSQUARE", "PM95"}, {"QTH", "Tokyo"}, {"APP_QRZLOG_STATUS", "C"}});
        first += theirs("G9QXA", "20261220", 12);
        for (int id = 13; id <= 260; ++id) { first += theirs(QStringLiteral("K9Q%1").arg(id), "20200101", id); }
        bench.qrz.answer(200, page(first, 250));
        // It gives the last one again, and one two and a half minutes off.
        bench.qrz.answer(200, page(theirs("K9Q260", "20200101", 260)
                                   + theirs("I9QXE", "20261220", 300, {{"TIME_ON", "100230"}, {"COMMENT", "R&B=fun"}})));
        const QJsonObject compared = bench.compare();
        QCOMPARE(compared.value("phase").toString(), "done");
        QCOMPARE(bench.asked("FETCH").at(1).queryItemValue("OPTION", QUrl::FullyDecoded), "MAX:250");
        QCOMPARE(bench.asked("FETCH").at(2).queryItemValue("OPTION", QUrl::FullyDecoded), "MAX:250,AFTERLOGID:260");
        QCOMPARE(bench.asked("FETCH").size(), 3);
        QCOMPARE(compared.value("read").toInt(), 251);
        QCOMPARE(compared.value("onlyThere").toInt(), 249);
        QCOMPARE(compared.value("onlyHere").toInt(), 1);
        QCOMPARE(compared.value("same").toInt(), 1);
        QCOMPARE(compared.value("deletedHere").toInt(), 1);
        QCOMPARE(compared.value("confirmations").toInt(), 1);
        QCOMPARE(compared.value("confirmedCalls").toArray(), QJsonArray{"JA9QXD"});
        QCOMPARE(bench.rows(compared, "onlyHere").at(0)["call"].toString(), "I9QXE");
        const QJsonArray different = bench.rows(compared, "different");
        QCOMPARE(different.size(), 1);
        QCOMPARE(different.at(0)["fields"].toArray(), (QJsonArray{QJsonObject{{"name", "RST_RCVD"}, {"here", "-07"}, {"there", "-12"}}}));
        const QJsonArray there = bench.rows(compared, "onlyThere");
        QCOMPARE(there.size(), 64);
        QCOMPARE(there.at(0)["call"].toString(), "I9QXE"); // The latest first.
        QCOMPARE(bench.head(), head);

        // One contact, whole, and what QRZ has right. One Undo takes it back.
        const QJsonObject brought = bench.bringIn(compared, {{"contacts", QJsonObject{{"only", QJsonArray{0}}}}, {"confirmations", true},
            {"use", QJsonArray{QJsonObject{{"row", 0}, {"fields", QJsonArray{"RST_RCVD"}}}}}});
        QCOMPARE(brought.value("problem").toString(), "");
        QCOMPARE(brought.value("added").toInt(), 1);
        QCOMPARE(brought.value("confirmed").toInt(), 1);
        QCOMPARE(brought.value("changed").toInt(), 1);
        const QUuid added(bench.rows({}, "added").at(0)["uid"].toString());
        QCOMPARE(bench.in(added).field("COMMENT"), "R&B=fun");
        QCOMPARE(bench.in(same.uid).field("RST_RCVD"), "-12");
        QCOMPARE(bench.in(same.uid).field("APP_QRZLOG_STATUS"), "C");
        QCOMPARE(bench.ask<QString>([uid = added](LogbookStore& store) { return store.historyOf(uid).first().device; }), "Phone");
        QCOMPARE(bench.contacts(), 3);
        QCOMPARE(bench.undo(brought.value("group").toString()).status, ApplyResult::Status::Applied);
        QCOMPARE(bench.contacts(), 2);
        QCOMPARE(bench.in(same.uid).field("RST_RCVD"), "-07");
        QVERIFY(bench.in(same.uid).field("APP_QRZLOG_STATUS").isEmpty());
        QVERIFY(!bench.does("compared", {{"compare", compared.value("id")}, {"list", "onlyThere"}}).value("ok").toBool(true));
    }

    void aStationAtSeaIsListedInNoCountry()
    {
        Bench bench;
        QVERIFY(bench.settled());
        bench.qrz.answer(200, page(theirs("VP9QXA/MM", "20200101", 1, {{"COUNTRY", "Bermuda"}}) + theirs("VP9QXB", "20200101", 2, {{"COUNTRY", "Bermuda"}})));
        const QJsonArray there = bench.rows(bench.compare(), "onlyThere");
        QCOMPARE(there.size(), 2);
        for (const auto& value : there) {
            const QJsonObject row = value.toObject();
            QCOMPARE(row["country"].toString(), row["call"].toString() == "VP9QXB" ? QString("Bermuda") : QString());
        }
    }

    void aComparisonNeedsTheWholeLogbook_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<QByteArray>("second");
        QTest::addColumn<QString>("phase");
        QTest::newRow("no more") << 200 << QByteArray("RESULT=FAIL&REASON=") << "done";
        QTest::newRow("half") << 200 << page(theirs("K9QAA", "20200101", 999).left(40)) << "failed";
        QTest::newRow("no answer") << 503 << QByteArray("busy") << "failed";
        QTest::newRow("subscription") << 200 << QByteArray("RESULT=FAIL&REASON=subscription required") << "failed";
    }
    void aComparisonNeedsTheWholeLogbook()
    {
        QFETCH(int, status);
        QFETCH(QByteArray, second);
        QFETCH(QString, phase);
        Bench bench;
        QVERIFY(bench.settled());
        QByteArray first;
        for (int id = 1; id <= 250; ++id) { first += theirs(QStringLiteral("K9Q%1").arg(id), "20200101", id); }
        bench.qrz.answer(200, page(first)); // Without a count.
        bench.qrz.answer(status, second);
        const QJsonObject compared = bench.compare();
        QCOMPARE(compared.value("phase").toString(), phase);
        QCOMPARE(compared.value("problem").toString().isEmpty(), phase == "done");
        QCOMPARE(compared.contains("onlyThere"), phase == "done");
    }

    void bringingInMakesABackupFirstAndNothingGoesBackToQrz()
    {
        Bench bench;
        QVERIFY(bench.settled());
        QByteArray records;
        for (int id = 1; id <= 100; ++id) { records += theirs(QStringLiteral("K9Q%1").arg(id), "20200101", id, {{"APP_QRZLOG_STATUS", id == 1 ? "C" : "N"}}); }
        bench.qrz.answer(200, page(records));
        QJsonObject compared = bench.compare();
        QCOMPARE(compared.value("onlyThere").toInt(), 100);
        // Without room for the backup it stops.
        const qsizetype before = bench.logbook->backups()->entries().size();
        bench.logbook->backups()->setFreeBytesForTest(0);
        const QJsonObject failed = bench.bringIn(compared, {{"contacts", kAll}});
        QCOMPARE(failed.value("phase").toString(), "failed");
        QVERIFY2(failed.value("problem").toString().startsWith("Nothing was added, because the log could not be backed up first."),
                 qPrintable(failed.value("problem").toString()));
        QVERIFY(failed.value("group").toString().isEmpty());
        QCOMPARE(bench.contacts(), 0);

        bench.logbook->backups()->setFreeBytesForTest(100LL * 1024 * 1024 * 1024);
        bench.qrz.answer(200, page(records));
        compared = bench.compare();
        const QJsonObject brought = bench.bringIn(compared, {{"contacts", QJsonObject{{"all", true}, {"except", QJsonArray{0, 1}}}}});
        QCOMPARE(brought.value("problem").toString(), "");
        QCOMPARE(brought.value("added").toInt(), 98);
        QCOMPARE(bench.contacts(), 98);
        QTRY_COMPARE(bench.logbook->backups()->entries().size(), before + 1); // One, for all of it.
        // Not to Wavelog by itself, and never back to QRZ.
        QCOMPARE(bench.ask<int>([](LogbookStore& store) { return store.counts({}).waiting; }), 0);
        QVERIFY(bench.sending(true));
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        QCOMPARE(bench.state().value("older").toInt(-1), 0);
        QVERIFY(bench.asked("INSERT").isEmpty());
        QCOMPARE(bench.undo(brought.value("group").toString()).status, ApplyResult::Status::Applied);
        QCOMPARE(bench.contacts(), 0);
        QCOMPARE(bench.state().value("changedSinceSent").toInt(-1), 0); // They were not sent from here.
    }

    void anotherCallsignHoldsEverything()
    {
        Bench bench(false);
        bench.station = "W9QXY/P";
        bench.change({contact("JA9QXD", "20261222")});
        bench.qrz.answer(200, kStatus);
        const QJsonObject in = bench.does("signIn", {{"key", kKey}});
        QVERIFY(in.value("ok").toBool() && in.value("otherCallsign").toBool());
        QVERIFY(bench.sending(false));
        QVERIFY(!bench.does("compare").value("ok").toBool(true));
        const QJsonObject state = bench.state();
        QCOMPARE(state.value("state").toString(), "broken");
        QCOMPARE(state.value("problem").toString(), "This QRZ logbook key is for K1ABC, and your callsign is W9QXY/P. "
                                                    "Nothing is sent or read until you confirm that this is right.");
        QTest::qWait(300);
        QCOMPARE(bench.qrz.requests.size(), 1);
        bench.start(); // Also after a restart.
        QTest::qWait(300);
        QCOMPARE(bench.qrz.requests.size(), 1);
        bench.qrz.answerAlways(200, "RESULT=OK&LOGID=1");
        QVERIFY(bench.does("set", {{"acceptCallsign", true}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("INSERT").size(), 1, 30000);
        QVERIFY(!bench.state().value("otherCallsign").toBool(true));
    }

    void aRefusedKeyIsNotTriedAgain()
    {
        Bench bench;
        QVERIFY(bench.settled());
        bench.change({contact("JA9QXD", "20261222"), contact("DL9QXC", "20261222")});
        bench.qrz.answer(200, "RESULT=AUTH&REASON=invalid%20api%20key%20" + QUrl::toPercentEncoding(kKey));
        QVERIFY(bench.sending(false));
        const QString words = "QRZ logbook refused the key. Enter a new one in Setup. 2 contacts are waiting. Nothing is lost.";
        QTRY_COMPARE_WITH_TIMEOUT(bench.state().value("problem").toString(), words, 30000);
        QVERIFY(bench.state().value("keyRefused").toBool());
        const qsizetype asked = bench.qrz.requests.size();
        QVERIFY(!bench.does("retry").value("ok").toBool(true));
        bench.start();
        bench.now = bench.now.addDays(2);
        bench.service->work();
        QTest::qWait(300);
        QCOMPARE(bench.state().value("problem").toString(), words);
        QCOMPARE(bench.qrz.requests.size(), asked);
        // A new one is tried before it is kept.
        bench.qrz.answer(200, "RESULT=AUTH");
        QVERIFY(!bench.does("signIn", {{"key", "ANOT-HER"}}).value("ok").toBool(true));
        QCOMPARE(bench.shelf->kept->secret, kKey);
        bench.qrz.answer(200, kStatus);
        bench.qrz.answerAlways(200, "RESULT=OK&LOGID=1");
        QVERIFY(bench.does("signIn", {{"key", "GOOD-ONE"}}).value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
    }

    // What one logbook had is new to another, and the operator chooses again.
    void anotherLogbookStartsAnew()
    {
        Bench bench;
        QVERIFY(bench.settled());
        QVERIFY(bench.does("signOut").value("ok").toBool());
        bench.qrz.answer(200, kStatus);
        QVERIFY(bench.does("signIn", {{"key", kKey}}).value("ok").toBool()); // It says whose logbook that is.
        QVERIFY(bench.settled());
        const ContactChange logged = contact("JA9QXD", "20261222");
        bench.change({logged});
        bench.qrz.answer(200, "RESULT=OK&LOGID=11");
        QVERIFY(bench.sending(false));
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        // The same logbook with a new key goes on.
        bench.qrz.answer(200, kStatus);
        bench.qrz.answerAlways(200, "RESULT=OK&LOGID=12");
        QJsonObject in = bench.does("signIn", {{"key", "NEW-KEY"}});
        QVERIFY(in.value("ok").toBool() && !in.value("newAccount").toBool());
        bench.change({contact("DL9QXC", "20261223")});
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("INSERT").size(), 2, 30000);
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        // Another one of the same callsign does not.
        bench.qrz.answer(200, kStatus + "&BOOKID=77");
        in = bench.does("signIn", {{"key", "SECOND-BOOK"}});
        QVERIFY(in.value("ok").toBool() && in.value("newAccount").toBool());
        QVERIFY(!bench.state().value("enabled").toBool(true));
        QTest::qWait(300);
        QCOMPARE(bench.asked("INSERT").size(), 2);
        const QJsonObject ask = bench.does("set", {{"enabled", true}});
        QVERIFY(ask.value("needsStart").toBool());
        QVERIFY(bench.sending(true));
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("INSERT").size(), 4, 30000);
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
        // Back at the first one, which has them. Also after a sign-out.
        QVERIFY(bench.does("signOut").value("ok").toBool());
        bench.qrz.answer(200, kStatus);
        in = bench.does("signIn", {{"key", "NEW-KEY"}});
        QVERIFY(in.value("newAccount").toBool());
        QVERIFY(bench.sending(true));
        QCOMPARE(bench.waiting(), 0);
        QCOMPARE(bench.ask<QString>([uid = logged.uid](LogbookStore& store) {
            return ServiceLog(store, "qrzLogbook", QrzLogbook::kDestination, {}).numberOf(uid).value_or("?");
        }), "11");
    }

    // Contacts from before sending was turned on are told, and can go later.
    void whatIsFromBeforeIsCounted()
    {
        Bench bench;
        // An evening in New York, when it is the next day in UTC already.
        bench.now = QDateTime(QDate(2026, 12, 21), QTime(20, 0), QTimeZone(-5 * 3600));
        QVERIFY(bench.settled());
        bench.change({contact("JA9QXD", "20261220"), contact("DL9QXC", "20261221")}); // 10:00 UTC
        QCOMPARE(bench.state().value("before").toInt(), 0); // Off.
        QCOMPARE(bench.does("set", {{"enabled", true}}).value("older").toInt(), 1);
        bench.qrz.answerAlways(200, "RESULT=OK&LOGID=1");
        QVERIFY(bench.sending(false));
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("INSERT").size(), 1, 30000); // Of this local day.
        bench.change({contact("F9QXB", "20261219")}); // Late from another device.
        QTRY_COMPARE_WITH_TIMEOUT(bench.state().value("before").toInt(), 2, 30000);
        QCOMPARE(bench.state().value("beforeDay").toString(), "2026-12-21");
        QVERIFY(bench.sending(true));
        QTRY_COMPARE_WITH_TIMEOUT(bench.asked("INSERT").size(), 3, 30000);
        QCOMPARE(bench.state().value("before").toInt(), 0);
    }

    void anEndedSubscriptionHasItsOwnWords()
    {
        Bench bench;
        QVERIFY(bench.settled());
        bench.change({contact("JA9QXD", "20261222")});
        bench.qrz.answer(200, "RESULT=FAIL&REASON=user does not have a valid QRZ subscription");
        QVERIFY(bench.sending(false));
        QTRY_COMPARE_WITH_TIMEOUT(bench.state().value("problem").toString(),
                                  "Your QRZ subscription has ended, and the QRZ logbook needs one. Renew it on QRZ.com, then try again. "
                                  "Logging continues. 1 contact is waiting. Nothing is lost.", 30000);
        QVERIFY(bench.state().value("refused").toArray().isEmpty()); // It is not the contact's fault.
        bench.qrz.answer(200, "RESULT=OK&LOGID=1");
        QVERIFY(bench.does("retry").value("ok").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(bench.waiting(), 0, 30000);
    }

    void theKeyStaysInTheRequest()
    {
        Bench bench(false);
        bench.change({contact("JA9QXD", "20261222")});
        // QRZ says it back wherever it can.
        const QByteArray encoded = QUrl::toPercentEncoding(kKey);
        bench.qrz.answer(200, "RESULT=FAIL&REASON=bad%20thing%20" + encoded);
        bench.does("test", {{"key", kKey}});
        bench.qrz.answer(200, "RESULT=OK&CALLSIGN=" + encoded + "&REASON=" + encoded);
        QVERIFY(bench.does("signIn", {{"key", kKey}}).value("ok").toBool());
        QVERIFY(bench.settled());
        bench.qrz.answer(200, "RESULT=FAIL&REASON=" + encoded + "%20is%20bad");
        QVERIFY(bench.sending(false));
        QTRY_COMPARE_WITH_TIMEOUT(bench.state().value("refused").toArray().size(), 1, 30000);
        bench.qrz.answer(200, "RESULT=FAIL&REASON=" + encoded + "%20is%20bad");
        QCOMPARE(bench.compare().value("problem").toString(), "QRZ did not give the logbook: (key) is bad");
        QVERIFY(bench.does("signOut").value("ok").toBool());
        const auto holds = [&encoded](const QByteArray& text) { return text.contains("WALR") || text.contains("TERN") || text.contains(encoded); };
        for (const auto& request : bench.qrz.requests) {
            QVERIFY(!holds(request.path) && !holds(request.head));
            QCOMPARE(request.verb, QByteArray("POST"));
        }
        QVERIFY(!holds(bench.said.toUtf8()));
        const QDateTime now = bench.now;
        bench.service.reset();
        bench.logbook.reset();
        QVERIFY(!holds(s_logged.toUtf8()));
        for (QDirIterator files(bench.dir.path(), QDir::Files, QDirIterator::Subdirectories); files.hasNext();) {
            QFile file(files.next());
            QVERIFY(file.open(QIODevice::ReadOnly));
            QVERIFY2(!holds(file.readAll()), qPrintable(file.fileName()));
        }
        // A bundle is compressed, so what it is made from is looked at above:
        // the program's log, with what the devices were told.
        SupportBundle::Inputs inputs;
        inputs.logDir = bench.dir.filePath("logs");
        QVERIFY(QDir().mkpath(inputs.logDir));
        QFile file(inputs.logDir + "/nereussdr-20261222-120000.log");
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(s_logged.toUtf8() + bench.said.toUtf8());
        file.close();
        inputs.stamp = now;
        const QByteArray bundle = SupportBundle::buildCoreBundle(inputs);
        QVERIFY(!bundle.isEmpty() && !holds(bundle));
    }

    // A confirmation that fitted nothing finds its contact by itself later, and
    // the service is not asked again.
    void aConfirmationWaitsForItsContact_data()
    {
        QTest::addColumn<int>("source");
        QTest::addColumn<QString>("how");
        for (const auto& [name, source] : {std::pair{"LoTW", LogSource::Lotw}, {"eQSL", LogSource::Eqsl}, {"QRZ", LogSource::QrzLogbook}}) {
            for (const char* how : {"logged", "imported", "corrected"}) {
                QTest::addRow("%s, %s", name, how) << int(source) << how;
            }
        }
    }
    void aConfirmationWaitsForItsContact()
    {
        QFETCH(int, source);
        QFETCH(QString, how);
        Bench bench(false);
        const ContactChange wrong = contact("DL9QXC", "20261220");
        bench.change({wrong});
        QVector<LogEntry> records;
        for (int i = 0; i < 70; ++i) { // More than are looked at together.
            records += AdifLog::parse(theirs(QStringLiteral("K9Q%1").arg(i), "20200101", i + 1, {{"APP_QRZLOG_STATUS", "C"}, {"QSL_RCVD", "Y"}}));
        }
        records += AdifLog::parse(theirs("JA9QXD", "20261220", 99, {{"FREQ", "14.074"}, {"BAND", ""}, {"APP_QRZLOG_STATUS", "C"}, {"QSL_RCVD", "Y"}}));
        std::optional<ConfirmationReport> report;
        applyConfirmations(bench.logbook.get(), LogSource(source), records, bench.logbook.get(),
                           [&report](const ConfirmationReport& out) { report = out; });
        QTRY_VERIFY_WITH_TIMEOUT(report, 30000);
        QCOMPARE(bench.notInLog(), 71);
        const ContactChange right = contact("JA9QXD", "20261220");
        const QUuid uid = how == "corrected" ? wrong.uid : right.uid;
        if (how == "corrected") {
            bench.change({{wrong.uid, LogAction::Edit, 1, {{"CALL", "JA9QXD"}}}});
        } else {
            bench.change({right}, how == "logged" ? LogSource::Operator : LogSource::Import);
        }
        QTRY_COMPARE_WITH_TIMEOUT(bench.notInLog(), 70, 30000);
        const char* field = LogSource(source) == LogSource::Lotw ? "LOTW_QSL_RCVD" : LogSource(source) == LogSource::Eqsl ? "EQSL_QSL_RCVD" : "APP_QRZLOG_STATUS";
        QVERIFY(!bench.in(uid).field(field).isEmpty());
        QVERIFY(bench.qrz.requests.isEmpty());
        if (how == "corrected") { return; }
        // What was logged can be taken back all the same.
        const QUuid group = bench.ask<QUuid>([uid](LogbookStore& store) { return store.historyOf(uid).first().groupId; });
        QCOMPARE(bench.undo(group.toString()).status, ApplyResult::Status::Applied);
        QVERIFY(bench.in(uid).deletedAt.isValid());
    }

    void thePanelAsksBeforeItDoesAnything()
    {
        Test::FakeLogbookAccess log;
        QJsonObject state{{"ok", true}, {"signedIn", false}};
        QJsonObject set{{"ok", false}, {"needsStart", true}, {"older", 12}};
        log.answers = [&](const QJsonObject& request) -> QJsonObject {
            const QString what = request.value("do").toString();
            if (what == "state") { return state; }
            if (what == "set") { return set; }
            if (what != "compared") { return {{"ok", true}}; }
            const QString list = request.value("list").toString();
            QJsonArray rows;
            if (list == "onlyThere") {
                for (int row = 0; row < 3; ++row) { rows.append(QJsonObject{{"row", row}, {"call", "JA9QXD"}, {"at", "2026-12-20T10:00:00Z"}, {"mode", "FT8"}}); }
            } else if (list == "different") {
                rows.append(QJsonObject{{"row", 0}, {"call", "F9QXB"}, {"fields", QJsonArray{QJsonObject{{"name", "NAME"}, {"here", "Esempio"}, {"there", "Esempio Marittima detto Il Lungo"}}}}});
            }
            return {{"ok", true}, {"rows", rows}, {"total", rows.size()}};
        };
        QrzLogbookPanel panel(&log);
        panel.resize(330, 500);
        QVERIFY(log.asked.isEmpty());
        panel.show();
        const auto button = [&panel](const char* name) { return panel.findChild<QPushButton*>(name); };
        const auto last = [&log](const char* what) {
            for (qsizetype at = log.asked.size() - 1; at >= 0; --at) {
                if (log.asked.at(at).value("do").toString() == QLatin1String(what)) { return log.asked.at(at); }
            }
            return QJsonObject();
        };
        QVERIFY(button("qrzSetup")->isVisible() && !button("qrzGet")->isVisible() && !button("qrzSend")->isVisible());
        QSignalSpy setup(&panel, &QrzLogbookPanel::setupWanted);
        button("qrzSetup")->click();
        QCOMPARE(setup.size(), 1);

        state.insert("signedIn", true);
        log.setDocument({});
        QTRY_VERIFY(button("qrzGet")->isVisible() && button("qrzGet")->isEnabled());
        // The first answer to turning it on is a question.
        button("qrzSend")->click();
        QVERIFY(button("qrzFromToday")->isVisible() && button("qrzOlderToo")->isVisible());
        QVERIFY(panel.findChild<QLabel*>("qrzSending")->text().startsWith("12 contacts from before today"));
        QVERIFY(!last("set").contains("older"));
        // In the smallest panel none of the words and buttons is cut off.
        panel.resize(panel.usableMinimum());
        for (const char* name : {"qrzWords", "qrzSending"}) {
            const auto* const words = panel.findChild<QLabel*>(name);
            QTRY_VERIFY2(words->height() >= words->heightForWidth(words->width()), name);
        }
        const QPushButton* const notYet = button("qrzNotYet");
        QTRY_VERIFY(notYet->geometry().bottom() < notYet->parentWidget()->height());
        panel.resize(330, 500);
        set = {{"ok", true}};
        state.insert("enabled", true);
        button("qrzOlderToo")->click();
        QCOMPARE(last("set").value("older"), QJsonValue(true));
        QCOMPARE(button("qrzSend")->text(), "Stop sending");
        QVERIFY(panel.findChild<QLabel*>("qrzSending")->text().contains("Corrections and deletions are not sent to QRZ."));

        state.insert("compare", QJsonObject{{"id", "one"}, {"phase", "done"}, {"onlyThere", 3}, {"different", 1}, {"confirmations", 2},
                                            {"confirmedCalls", QJsonArray{"G9QXA", "I9QXE"}}});
        button("qrzGet")->click();
        QCOMPARE(button("qrzBringIn")->text(), "Bring in 5");
        auto* const table = panel.findChild<PanelTable*>("qrzTable");
        QCOMPARE(table->model()->rowCount(), 7); // Two headings.
        QVERIFY(table->model()->setData(table->model()->index(2, 0), Qt::Unchecked, Qt::CheckStateRole));
        QCOMPARE(panel.picked(), 4);
        QTRY_VERIFY(panel.findChild<QPushButton*>("qrzUse"));
        // Both values can be read in full, however small the panel is.
        const auto inFull = [&panel, table](const char* name, const QString& words) {
            for (const QPushButton* const one : panel.findChildren<QPushButton*>(QLatin1String(name))) {
                if (one->toolTip() != words || QString(one->text()).replace(u'\n', u' ') != words) { continue; }
                return one->isVisible() && one->width() >= one->sizeHint().width() && one->height() >= one->sizeHint().height()
                    && one->parentWidget()->rect().contains(one->geometry())
                    && one->parentWidget()->height() <= table->rowHeight(table->model()->rowCount() - 1);
            }
            return false;
        };
        for (const QSize& size : {QSize(700, 700), QSize(panel.usableMinimum().width(), 700)}) {
            panel.resize(size);
            QTRY_VERIFY(inFull("qrzKeep", "Keep Esempio"));
            QTRY_VERIFY(inFull("qrzUse", "Use Esempio Marittima detto Il Lungo"));
        }
        panel.resize(330, 500);
        QTRY_VERIFY(panel.findChild<QPushButton*>("qrzUse"));
        panel.findChild<QPushButton*>("qrzUse")->click();
        QTRY_COMPARE(panel.picked(), 5);
        button("qrzBringIn")->click();
        const QJsonObject brought = last("bringIn");
        QCOMPARE(brought.value("compare").toString(), "one");
        QCOMPARE(brought.value("contacts").toObject(), (QJsonObject{{"all", true}, {"except", QJsonArray{1}}}));
        QCOMPARE(brought.value("use").toArray(), (QJsonArray{QJsonObject{{"row", 0}, {"fields", QJsonArray{"NAME"}}}}));
        QVERIFY(brought.value("confirmations").toBool());

        state.remove("compare");
        const QUuid group = QUuid::createUuid();
        state.insert("bringIn", QJsonObject{{"phase", "done"}, {"added", 2}, {"confirmed", 2}, {"group", group.toString()}});
        log.setDocument({});
        auto* const message = panel.findChild<UndoBar*>("qrzMessage");
        QTRY_COMPARE(message->words(), "2 contacts added, 2 confirmations.");
        QVERIFY(button("qrzSendOn")->isVisible());
        QCOMPARE(button("qrzGet")->text(), "Check again");
        button("qrzMessageUndo")->click();
        QCOMPARE(log.undone, QList<QUuid>{group});
        QCOMPARE(message->words(), "Undone.");
        QVERIFY(!button("qrzSendOn")->isVisible());

        log.setState(LogbookAccess::State::NotConnected, "Core offline.");
        QTRY_COMPARE(panel.findChild<QLabel*>("qrzWords")->text(), "Core offline.");
        QVERIFY(button("qrzGet")->isVisible() && !button("qrzGet")->isEnabled());
    }
};

QTEST_MAIN(TestQrzLogbook)
#include "tst_qrz_logbook.moc"
