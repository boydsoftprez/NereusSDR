// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of what comes from Wavelog into the log.
#include "core/logbook/LogbookBackups.h"
#include "fakes/FakeWavelogServer.h"
#include "fakes/WavelogTestLog.h"

#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeWavelogServer;
using NereusSDR::Test::kKey;
using NereusSDR::Test::one;
using NereusSDR::Test::Run;

namespace {

constexpr int kMinute = 60;

// A contact at Wavelog that is the same as Run::add's.
QJsonObject there(const QString& call, const QJsonObject& more = {}, const QString& time = "14:05:09")
{
    QJsonObject out{{"call", call}, {"band", "20m"}, {"mode", "SSB"}, {"freq", "14205500"}, {"rst_sent", "59"},
                    {"rst_rcvd", "57"}, {"qso_date", "2026-01-31 " + time}, {"qso_date_off", "2026-01-31 " + time}, {"cqz", 5}};
    for (auto it = more.begin(); it != more.end(); ++it) { out[it.key()] = it.value(); }
    return out;
}

QString callOf(int i) { return QString("W%1A%2%3").arg(i / 100).arg(QChar('A' + i % 100 / 10)).arg(QChar('A' + i % 10)); }
QString text(const QUuid& uid) { return uid.toString(QUuid::WithoutBraces); }
const QJsonObject kCheckNow{{"do", "checkNow"}};
const QJsonObject kFirstLook{{"do", "firstLook"}};

QJsonObject answerTo(const QUuid& question, const QString& choice, const QJsonObject& fields = {})
{
    return {{"request", "answer"}, {"question", text(question)}, {"choice", choice}, {"fields", fields}};
}

} // namespace

class TestWavelogMirror : public QObject {
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_path;
    QDateTime m_now;
    std::unique_ptr<FakeWavelogServer> m_server;

    int count(const QString& what) const { return one(m_path, "SELECT count(*) FROM " + what).toInt(); }
    int links() const { return count("wavelog_links WHERE reported<>''"); }
    QString queued() const { return one(m_path, "SELECT group_concat(action) FROM service_queue").toString(); }
    // Every request that changes something there.
    int writes() const
    {
        return int(std::count_if(m_server->requests().cbegin(), m_server->requests().cend(),
                                 [](const FakeWavelogServer::Request& one) { return one.verb != "GET"; }));
    }
    static QVector<LogQuestion> questions(Run& run)
    {
        return run.inLog<QVector<LogQuestion>>([](LogbookStore& store) { return store.openQuestions(); });
    }
    static QString whyNotRead(Run& run)
    {
        const QJsonObject state = run.ask({{"do", "state"}});
        return state["check"]["problem"].toString();
    }
    static qint64 head(Run& run) { return run.inLog<qint64>([](LogbookStore& store) { return store.headSeq(); }); }
    static QVector<LogContact> contacts(Run& run, bool deleted = false)
    {
        return run.inLog<QVector<LogContact>>([deleted](LogbookStore& store) {
            LogFilter filter;
            filter.deleted = deleted;
            return store.page(filter, {}, 0, -1).rows;
        });
    }
    static LogContact contact(Run& run, const QUuid& uid)
    {
        return run.inLog<std::optional<LogContact>>([uid](LogbookStore& store) { return store.contact(uid); }).value();
    }
    static QString lastTitle(Run& run, const QUuid& uid)
    {
        const auto all = run.inLog<QVector<LogChange>>([uid](LogbookStore& store) { return store.historyOf(uid); });
        return std::max_element(all.cbegin(), all.cend(), [](const LogChange& a, const LogChange& b) { return a.seq < b.seq; })->title;
    }
    static LogGroup lastGroup(Run& run)
    {
        return run.inLog<QVector<LogGroup>>([](LogbookStore& store) { return store.groups(0, 1); }).first();
    }
    // As many contacts that both sides have.
    void fill(Run& run, int many)
    {
        for (int i = 0; i < many; ++i) { m_server->put(there(callOf(i))); }
        run.use(*m_server);
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());
        const QJsonObject done = run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}});
        QVERIFY2(done["ok"].toBool(), qPrintable(done["reason"].toString()));
        QCOMPARE(done["broughtIn"].toInt(), many);
        QCOMPARE(links(), many);
        QCOMPARE(queued(), "");
        run.idle();
    }
    QUuid uidOf(const QString& call) const
    {
        return QUuid(one(m_path, "SELECT uid FROM contacts WHERE callsign='" + call + "'").toString());
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_path = m_dir->filePath("station-logbook.sqlite");
        m_now = QDateTime(QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc());
        m_server = std::make_unique<FakeWavelogServer>();
        m_server->keys.insert(kKey, {});
    }
    void cleanup() { QCOMPARE(m_server->wrongs, QStringList()); }

    // ---- Readings that do not count

    void aReadingThatIsNotWholeChangesNothing_data()
    {
        QTest::addColumn<QString>("how");
        for (const char* how : {"a page is missing", "a page fails", "the total changes", "a contact comes twice",
                                "fewer than the total", "nothing at all"}) { QTest::newRow(how) << how; }
    }
    void aReadingThatIsNotWholeChangesNothing()
    {
        QFETCH(QString, how);
        Run run(m_path, m_now);
        fill(run, 5);
        m_server->mostPerPage = 2;
        m_server->contacts.remove(m_server->contacts.firstKey());
        m_server->contacts[m_server->contacts.lastKey()]["name"] = "Ann";
        m_server->put(there("N1NEW", {}, "15:00:00"));
        QJsonArray first;
        m_server->spoil = [&](int page, QJsonArray& rows, QJsonObject& meta) {
            if (page == 1) { first = rows; }
            if (how == "a page is missing" && page == 2) {
                meta["has_more"] = false;
                meta["total_pages"] = 2;
            } else if (how == "a page fails" && page == 2) {
                return false;
            } else if (how == "the total changes" && page == 3) {
                meta["total"] = meta["total"].toInt() + 1;
            } else if (how == "a contact comes twice" && page == 2) {
                rows[0] = first.at(0);
            } else if (how == "fewer than the total" && page == 3) {
                rows.removeLast();
                meta["count"] = rows.size();
            } else if (how == "nothing at all") {
                rows = {};
                meta["count"] = 0;
                meta["has_more"] = false;
            }
            return true;
        };
        const qint64 before = head(run);
        const int sent = writes();
        const QJsonObject answer = run.ask(kCheckNow);
        QVERIFY(!answer["ok"].toBool());
        QVERIFY(!answer["reason"].toString().isEmpty());
        // By itself it does no better.
        run.retry();
        run.pass(61 * kMinute);
        QTRY_VERIFY(!run.uploads->busy());
        QCOMPARE(head(run), before);
        QVERIFY(questions(run).isEmpty());
        QCOMPARE(contacts(run).size(), 5);
        QCOMPARE(links(), 5);
        QCOMPARE(queued(), "");
        QCOMPARE(writes(), sent);
        QVERIFY(!whyNotRead(run).isEmpty());

        // The same contacts, read whole.
        m_server->spoil = {};
        run.retry();
        run.idle();
        const QJsonObject whole = run.ask(kCheckNow);
        QVERIFY2(whole["ok"].toBool(), qPrintable(whole["reason"].toString()));
        QCOMPARE(contacts(run).size(), 6);
        QCOMPARE(questions(run).size(), 1);
        QCOMPARE(writes(), sent);
        QCOMPARE(whyNotRead(run), "");
    }

    void aReadingThatIsInterruptedChangesNothing()
    {
        qint64 before = 0;
        {
            Run run(m_path, m_now);
            fill(run, 5);
            m_server->mostPerPage = 2;
            m_server->contacts.remove(m_server->contacts.firstKey());
            m_server->contacts[m_server->contacts.lastKey()]["name"] = "Ann";
            before = head(run);
            m_server->spoil = [&](int page, QJsonArray&, QJsonObject&) {
                if (page == 2) { run.uploads->enableServiceStation(3, false); }
                return true;
            };
            const QJsonObject answer = run.ask(kCheckNow);
            QVERIFY(answer["reason"].toString().contains("changed meanwhile"));
            QCOMPARE(head(run), before);
            // And the program ends while it reads.
            bool isRead = false;
            m_server->spoil = [&](int page, QJsonArray&, QJsonObject&) {
                isRead = isRead || page == 2;
                return true;
            };
            run.uploads->enableServiceStation(3);
            QTRY_VERIFY(!run.uploads->mirror()->place().isEmpty() && !run.uploads->busy());
            run.pass(61 * kMinute);
            QTRY_VERIFY(isRead);
        }
        m_server->spoil = {};
        Run run(m_path, m_now);
        QCOMPARE(head(run), before);
        QVERIFY(questions(run).isEmpty());
        QCOMPARE(contacts(run).size(), 5);
    }

    void aContactThatFellBetweenTwoPagesIsNotGone()
    {
        Run run(m_path, m_now);
        fill(run, 5);
        const int number = m_server->contacts.firstKey();
        const QJsonObject missed = m_server->contacts.take(number);
        // Everything adds up, and yet it is there.
        m_server->spoil = [&](int, QJsonArray&, QJsonObject&) {
            m_server->contacts.insert(number, missed);
            return true;
        };
        QVERIFY(!run.ask(kCheckNow)["ok"].toBool());
        QVERIFY(questions(run).isEmpty());
        QCOMPARE(contacts(run).size(), 5);
    }

    // ---- Timing

    void whatChangesInWavelogArrivesInTime()
    {
        Run run(m_path, m_now);
        fill(run, 3);
        const int sent = writes();
        const int looks = m_server->count("GET", "/qso");
        const int number = m_server->put(there("N1NEW", {{"name", "Ann"}, {"contest_id", "INVENTED"}, {"operator", "K9XYZ"}}, "15:00:00"));
        const int corrected = m_server->contacts.firstKey();
        m_server->contacts[corrected]["name"] = "Corrected";
        run.pass(5 * kMinute - 1);
        run.idle();
        QCOMPARE(m_server->count("GET", "/qso"), looks);
        run.pass(1);
        QTRY_COMPARE(count("contacts"), 4);
        run.idle();
        const LogContact added = contact(run, uidOf("N1NEW"));
        QCOMPARE(added.field("NAME"), "Ann");
        QCOMPARE(added.field("CONTEST_ID"), "INVENTED");
        QCOMPARE(added.field("OPERATOR"), "K9XYZ");
        QCOMPARE(lastTitle(run, added.uid), "Added in Wavelog");
        QCOMPARE(count("changes WHERE title='Corrected in Wavelog'"), 0);

        run.pass(55 * kMinute);
        QTRY_COMPARE(count("changes WHERE title='Corrected in Wavelog'"), 1);
        QCOMPARE(contact(run, uidOf(callOf(0))).field("NAME"), "Corrected");
        // None of it goes back, and Wavelog's own contest name is no difference.
        m_server->contacts[number]["contest_id"] = "OTHER";
        m_server->contacts[number]["operator"] = "K8XYZ";
        const qint64 before = head(run);
        const QJsonObject answer = run.ask(kCheckNow);
        QCOMPARE(answer["corrected"].toInt(-1), 0);
        QCOMPARE(head(run), before);
        QCOMPARE(queued(), "");
        QCOMPARE(writes(), sent);
    }

    void aContactTakenInHalfWayIsNotAddedTwice()
    {
        Run run(m_path, m_now);
        fill(run, 3);
        run.idle();
        one(m_path, "DELETE FROM wavelog_links"); // The program ended before it knew the numbers.
        one(m_path, "UPDATE service_state SET resume=json_set(resume,'$.floor',0,'$.seen',0)");
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(count("contacts"), 3);
        QCOMPARE(links(), 3);
        QVERIFY(questions(run).isEmpty());
    }

    // ---- Contacts that are gone

    void contactsGoneFromWavelogAreAskedAbout_data()
    {
        QTest::addColumn<int>("gone");
        QTest::addColumn<int>("asked");
        QTest::newRow("1") << 1 << 1;
        QTest::newRow("19") << 19 << 19;
        QTest::newRow("20") << 20 << 1;
        QTest::newRow("all") << 25 << 1;
    }
    void contactsGoneFromWavelogAreAskedAbout()
    {
        QFETCH(int, gone);
        QFETCH(int, asked);
        Run run(m_path, m_now);
        fill(run, 25);
        const qint64 before = head(run);
        for (int i = 0; i < gone; ++i) { m_server->contacts.remove(m_server->contacts.firstKey()); }
        QCOMPARE(run.ask(kCheckNow)["questions"].toInt(), asked);
        for (int again = 0; again < 2; ++again) {
            const QVector<LogQuestion> open = questions(run);
            QCOMPARE(open.size(), asked);
            for (const LogQuestion& question : open) {
                QCOMPARE(question.kind, QuestionKind::GoneFromWavelog);
                QCOMPARE(question.details["count"].toInt(), gone / asked);
                QCOMPARE(question.details["checkFirst"].toBool(), gone >= 20);
                QCOMPARE(question.details["words"].toString().contains("Check Wavelog first"), gone >= 20);
                QVERIFY(!QJsonDocument(question.details).toJson().contains("127.0.0.1"));
            }
            QCOMPARE(contacts(run).size(), 25);
            QCOMPARE(head(run), before);
            QCOMPARE(run.ask(kCheckNow)["questions"].toInt(-1), 0); // It is not asked twice.
        }
    }

    void aFewAtATimeAreNeverDeleted()
    {
        Run run(m_path, m_now);
        fill(run, 25);
        for (int i = 1; i <= 4; ++i) {
            for (int j = 0; j < 6; ++j) { m_server->contacts.remove(m_server->contacts.firstKey()); }
            QVERIFY(run.ask(kCheckNow)["ok"].toBool());
            QCOMPARE(questions(run).size(), 6 * i);
        }
        QCOMPARE(contacts(run).size(), 25);
    }

    void aGoneContactIsPutBackOrDeleted_data()
    {
        QTest::addColumn<int>("gone");
        QTest::addColumn<QString>("choice");
        QTest::newRow("one, back") << 1 << "putBack";
        QTest::newRow("one, delete") << 1 << "deleteHere";
        QTest::newRow("many, delete") << 20 << "deleteHere";
    }
    void aGoneContactIsPutBackOrDeleted()
    {
        QFETCH(int, gone);
        QFETCH(QString, choice);
        Run run(m_path, m_now);
        fill(run, 22);
        const int first = m_server->contacts.firstKey();
        for (int i = 0; i < gone; ++i) { m_server->contacts.remove(m_server->contacts.firstKey()); }
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        const LogQuestion question = questions(run).value(0);
        const int sent = writes();

        // Without Wavelog there is no answer.
        m_server->busy = 1;
        QVERIFY(!run.ask(answerTo(question.id, choice))["ok"].toBool());
        QCOMPARE(contacts(run).size(), 22);
        QCOMPARE(questions(run).size(), 1);
        QVERIFY(!run.ask(answerTo(question.id, "merge"))["ok"].toBool());
        run.retry();
        run.idle();

        const int copies = int(run.logbook.backups()->entries().size());
        const QJsonObject answer = run.ask(answerTo(question.id, choice));
        QVERIFY2(answer["ok"].toBool(), qPrintable(answer["reason"].toString()));
        QCOMPARE(answer["contacts"].toInt(), gone);
        QVERIFY(questions(run).isEmpty());
        QVERIFY(run.ask(answerTo(question.id, choice))["ok"].toBool()); // Said twice.
        if (choice == "putBack") {
            QTRY_COMPARE(m_server->contacts.size(), 22);
            QTRY_COMPARE(queued(), "");
            QCOMPARE(contacts(run).size(), 22);
            QCOMPARE(links(), 22);
            QVERIFY(!one(m_path, "SELECT contact_number FROM wavelog_links WHERE uid='" + text(question.contacts.first())
                                 + "'").isNull());
            QVERIFY(one(m_path, "SELECT contact_number FROM wavelog_links WHERE uid='" + text(question.contacts.first())
                                + "'").toInt() > first);
            return;
        }
        run.idle();
        QCOMPARE(contacts(run).size(), 22 - gone);
        QCOMPARE(contacts(run, true).size(), gone);
        QCOMPARE(writes(), sent);
        QCOMPARE(queued(), "");
        QTRY_COMPARE(int(run.logbook.backups()->entries().size()), copies + (gone >= 20 ? 1 : 0));
        const LogGroup group = lastGroup(run);
        QCOMPARE(group.contacts, gone);
        QCOMPARE(group.source, LogSource::Wavelog);
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QVERIFY(questions(run).isEmpty());
        // Undo is the operator's own change, so they go back there too.
        run.undo(group.groupId);
        QCOMPARE(contacts(run).size(), 22);
        QTRY_VERIFY(writes() > sent);
        QTRY_VERIFY(m_server->contacts.size() > 22 - gone);
    }

    void anAnswerChangesNothingThatWavelogHasAgain()
    {
        Run run(m_path, m_now);
        fill(run, 22);
        const QMap<int, QJsonObject> before = m_server->contacts;
        m_server->contacts.remove(m_server->contacts.firstKey());
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        const LogQuestion single = questions(run).value(0);
        m_server->contacts = before;
        QVERIFY(!run.ask(answerTo(single.id, "deleteHere"))["note"].toString().isEmpty());
        QCOMPARE(contacts(run).size(), 22);

        m_server->contacts.clear(); // As a key that no longer sees them.
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        const LogQuestion all = questions(run).value(0);
        QCOMPARE(all.contacts.size(), 22);
        m_server->contacts = before;
        m_server->contacts.remove(before.firstKey());
        const QJsonObject answer = run.ask(answerTo(all.id, "deleteHere"));
        QCOMPARE(answer["contacts"].toInt(), 1);
        QCOMPARE(contacts(run).size(), 21);
        QVERIFY(questions(run).isEmpty());
    }

    // ---- Both sides changed

    void whatWeDeletedAndWavelogCorrectedComesBack()
    {
        Run run(m_path, m_now);
        fill(run, 3);
        const QUuid uid = uidOf(callOf(0));
        m_server->busy = 1; // The deletion does not get there at first.
        run.apply(LogAction::Delete, uid);
        QTRY_VERIFY(run.uploads->problem().contains("does not answer"));
        const int number = m_server->contacts.firstKey();
        m_server->contacts[number]["name"] = "Corrected";
        run.retry();
        QTRY_COMPARE(contacts(run).size(), 3);
        QTRY_COMPARE(queued(), "");
        QCOMPARE(contact(run, uid).field("NAME"), "Corrected");
        QCOMPARE(lastTitle(run, uid), "Came back, because it was corrected in Wavelog after it was deleted here");
        QCOMPARE(m_server->contacts.size(), 3);
        QCOMPARE(m_server->count("DELETE", "/qso"), 0);
    }

    void theSameDetailChangedOnBothSides()
    {
        Run run(m_path, m_now);
        fill(run, 2);
        const QUuid uid = uidOf(callOf(0));
        const int number = m_server->contacts.firstKey();
        m_server->contacts[number]["name"] = "Theirs";
        m_server->contacts[number]["qth"] = "Their town";
        run.apply(LogAction::Edit, uid, {{"NAME", "Ours"}, {"QTH", "Our town"}, {"COMMENT", "Only here"}});
        QTRY_COMPARE(m_server->contacts[number]["comment"].toString(), "Only here");
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->contacts[number]["name"].toString(), "Theirs");
        QCOMPARE(contact(run, uid).field("NAME"), "Ours");
        const LogQuestion question = questions(run).value(0);
        QCOMPARE(question.kind, QuestionKind::BothChanged);
        const QJsonArray lines = question.details["lines"].toArray();
        QCOMPARE(lines.size(), 2);
        QCOMPARE(lines[0].toObject(), (QJsonObject{{"field", "NAME"}, {"ours", "Ours"}, {"theirs", "Theirs"}}));

        const QJsonObject picks{{"NAME", "ours"}, {"QTH", "theirs"}};
        const auto refused = [&](const QJsonObject& request) { return run.ask(request)["reason"].toString(); };
        QVERIFY(refused(answerTo(question.id, "merge", {{"NAME", "ours"}})).contains("every line"));
        QVERIFY(refused(answerTo(question.id, "deleteHere")).contains("cannot be answered like that"));
        // What was shown is no longer so.
        m_server->contacts[number]["name"] = "Theirs again";
        QVERIFY(refused(answerTo(question.id, "merge", picks)).contains("Look at the question again"));
        QCOMPARE(questions(run).value(0).details["lines"][0]["theirs"].toString(), "Theirs again");
        QCOMPARE(m_server->contacts[number]["name"].toString(), "Theirs again");

        const QJsonObject answer = run.ask(answerTo(question.id, "merge", picks));
        QVERIFY2(answer["ok"].toBool(), qPrintable(answer["reason"].toString()));
        QTRY_COMPARE(m_server->contacts[number]["name"].toString(), "Ours");
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->contacts[number]["qth"].toString(), "Their town");
        QCOMPARE(contact(run, uid).field("QTH"), "Their town");
        QCOMPARE(contact(run, uid).field("NAME"), "Ours");
        QVERIFY(questions(run).isEmpty());
        const qint64 before = head(run);
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(head(run), before);
    }

    void aCallsignCorrectionSaysThatTheCountryStays()
    {
        Run run(m_path, m_now);
        fill(run, 1);
        const QUuid uid = uidOf(callOf(0));
        run.apply(LogAction::Edit, uid, {{"CALL", "DL1ABC"}, {"CONTEST_ID", "INVENTED"}, {"OPERATOR", "K1ABC"}, {"COUNTRY", "Germany"}});
        QTRY_COMPARE(m_server->contacts.first()["call"].toString(), "DL1ABC");
        QCOMPARE(m_server->bodies("PATCH", "/qso").first(), (QJsonObject{{"call", "DL1ABC"}}));
        QTRY_COMPARE(queued(), "");
        const QString title = lastTitle(run, uid);
        QVERIFY2(title.startsWith("Wavelog has the new callsign and still shows the old country, "), qPrintable(title));
        const qint64 before = head(run);
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(head(run), before);
        QCOMPARE(m_server->count("PATCH", "/qso"), 1);
    }

    // ---- The first look

    void theFirstLookChangesNothingUntilTheLogsAreMatched()
    {
        Run run(m_path, m_now);
        // 160 the same, 5 different, 32 only here, 12 only there, and 3 on each
        // side that could be more than one: two of ours for one of theirs, and
        // one of ours for two of theirs.
        ChangeSet set;
        set.opId = QUuid::createUuid();
        const auto ours = [&set](const QString& call, const QString& time = "140509", const QString& name = "Ann") {
            set.changes.append({QUuid::createUuid(), LogAction::Add, 0,
                                {{"CALL", call}, {"QSO_DATE", "20260131"}, {"TIME_ON", time}, {"BAND", "20m"}, {"MODE", "SSB"},
                                 {"FREQ", "14.205500"}, {"RST_SENT", "59"}, {"RST_RCVD", "57"}, {"NAME", name}}});
        };
        const QJsonObject ann{{"name", "Ann"}};
        for (int i = 0; i < 160; ++i) {
            ours(callOf(i));
            m_server->put(there(callOf(i), ann));
        }
        for (int i = 160; i < 165; ++i) {
            ours(callOf(i));
            m_server->put(there(callOf(i), {{"name", "Bob"}}));
        }
        for (int i = 200; i < 230; ++i) { ours(callOf(i)); }
        ours("K1LATE", "140710"); // 2 minutes and 1 second.
        m_server->put(there("K1LATE", ann));
        ours("K1BAND");
        m_server->put(there("K1BAND", {{"band", "40m"}}));
        for (int i = 300; i < 310; ++i) { m_server->put(there(callOf(i), ann)); }
        ours("K2TWO");
        ours("K2TWO", "140600");
        m_server->put(there("K2TWO", ann));
        ours("K3TWO");
        m_server->put(there("K3TWO", ann));
        m_server->put(there("K3TWO", ann, "14:06:00"));
        QCOMPARE(run.apply(set).status, ApplyResult::Status::Applied);
        QCOMPARE(contacts(run).size(), 200);
        QCOMPARE(m_server->contacts.size(), 180);
        const QMap<int, QJsonObject> before = m_server->contacts;
        run.use(*m_server);
        QTRY_VERIFY(run.uploads->problem().contains("Look at both logs first"));
        run.idle();
        QVERIFY(run.ask(kCheckNow)["reason"].toString().contains("Look at both logs first"));
        QVERIFY(run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}})["reason"].toString().contains("Look at both logs"));

        const qint64 was = head(run);
        const int copies = int(run.logbook.backups()->entries().size());
        const QJsonObject look = run.ask(kFirstLook);
        QVERIFY2(look["ok"].toBool(), qPrintable(look["reason"].toString()));
        QCOMPARE(look["here"].toInt(), 200);
        QCOMPARE(look["wavelog"].toInt(), 180);
        QCOMPARE(look["same"].toInt(), 160);
        QCOMPARE(look["different"].toInt(), 5);
        QCOMPARE(look["onlyHere"].toInt(), 32);
        QCOMPARE(look["onlyWavelog"].toInt(), 12);
        QCOMPARE(look["unsure"].toObject(), (QJsonObject{{"here", 3}, {"wavelog", 3}}));
        QCOMPARE(look["samples"]["different"][0]["lines"][0].toObject(),
                 (QJsonObject{{"field", "NAME"}, {"ours", "Ann"}, {"theirs", "Bob"}}));
        run.pass(2 * 60 * kMinute);
        run.retry();
        run.idle();
        QCOMPARE(head(run), was);
        QCOMPARE(writes(), 0);
        QCOMPARE(m_server->contacts, before);
        QCOMPARE(count("wavelog_links"), 0);
        QVERIFY(questions(run).isEmpty());
        QCOMPARE(int(run.logbook.backups()->entries().size()), copies);

        // Something else is there than was shown.
        m_server->contacts.remove(m_server->put(there("N1NEW")));
        const int late = m_server->put(there("N2NEW"));
        const QJsonObject changed = run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}});
        QVERIFY(!changed["ok"].toBool());
        QCOMPARE(changed["look"]["onlyWavelog"].toInt(), 13);
        m_server->contacts.remove(late);
        QCOMPARE(head(run), was);
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());

        const QJsonObject done = run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}});
        QVERIFY2(done["ok"].toBool(), qPrintable(done["reason"].toString()));
        QCOMPARE(done["linked"].toInt(), 165);
        QCOMPARE(done["broughtIn"].toInt(), 12);
        QCOMPARE(done["queued"].toInt(), 32);
        QCOMPARE(done["questions"].toInt(), 5);
        QCOMPARE(contacts(run).size(), 212);
        QCOMPARE(questions(run).size(), 5);
        const QVector<BackupEntry> made = run.logbook.backups()->entries();
        QCOMPARE(int(made.size()), copies + 1);
        QCOMPARE(made.first().contacts, 200); // From before it.
        // What could be more than one is as it was, on both sides.
        QCOMPARE(count("contacts WHERE callsign IN('K2TWO','K3TWO')"), 3);
        QCOMPARE(count("service_queue WHERE uid IN(SELECT uid FROM contacts WHERE callsign IN('K2TWO','K3TWO'))"), 0);
        QCOMPARE(count("wavelog_links WHERE uid IN(SELECT uid FROM contacts WHERE callsign IN('K2TWO','K3TWO'))"), 0);
        QTRY_VERIFY(m_server->count("POST", "/qso") >= 2);
        for (auto it = before.cbegin(); it != before.cend(); ++it) { QCOMPARE(m_server->contacts.value(it.key()), it.value()); }
        QCOMPARE(m_server->count("PATCH", "/qso"), 0);
        QCOMPARE(m_server->count("DELETE", "/qso"), 0);
    }

    void eachBoxLeavesItsSideAlone_data()
    {
        QTest::addColumn<bool>("bringIn");
        QTest::addColumn<bool>("send");
        QTest::newRow("only bring in") << true << false;
        QTest::newRow("only send") << false << true;
        QTest::newRow("neither") << false << false;
    }
    void eachBoxLeavesItsSideAlone()
    {
        QFETCH(bool, bringIn);
        QFETCH(bool, send);
        Run run(m_path, m_now);
        run.use(*m_server);
        run.add("K1HERE");
        const QUuid both = run.add("K1BOTH", {{"NAME", "Ann"}});
        const int number = m_server->put(there("K1BOTH", {{"qth", "Boston"}}));
        m_server->put(there("K1THERE"));
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());
        const QJsonObject done = run.ask({{"do", "match"}, {"bringIn", bringIn}, {"send", send}});
        QVERIFY2(done["ok"].toBool(), qPrintable(done["reason"].toString()));
        QTRY_COMPARE(queued(), "");
        run.idle();
        for (int again = 0; again < 2; ++again) {
            QCOMPARE(count("contacts WHERE callsign='K1THERE'"), bringIn ? 1 : 0);
            QCOMPARE(contact(run, both).field("QTH"), bringIn ? "Boston" : "");
            QCOMPARE(m_server->contacts[number]["name"].toString(), send ? "Ann" : "");
            QCOMPARE(m_server->contacts.size(), send ? 3 : 2);
            QVERIFY(send || writes() == 0);
            QVERIFY(run.ask(kCheckNow)["ok"].toBool()); // It stays like that.
            run.idle();
        }
        // From now on both ways work.
        run.apply(LogAction::Edit, both, {{"COMMENT", "Sent"}});
        QTRY_COMPARE(m_server->contacts[number]["comment"].toString(), "Sent");
    }

    void anotherDestinationStartsAgain_data()
    {
        QTest::addColumn<bool>("server");
        QTest::newRow("another account") << false;
        QTest::newRow("another server") << true;
    }
    void anotherDestinationStartsAgain()
    {
        QFETCH(bool, server);
        const QString key = "wl2_other-lantern";
        FakeWavelogServer other;
        (server ? other : *m_server).keys.insert(key, {2, {"qso:read", "qso:write", "qso:delete", "station:read", "radio:write"}});
        Run run(m_path, m_now);
        fill(run, 3);
        const int sent = writes();
        run.use(server ? other : *m_server, key, 9);
        run.apply(LogAction::Edit, uidOf(callOf(0)), {{"NAME", "Ann"}});
        QTRY_VERIFY(run.uploads->problem().contains("Look at both logs first"));
        run.idle();
        QCOMPARE(links(), 3);
        const QJsonObject look = run.ask(kFirstLook);
        QCOMPARE(look["same"].toInt(-1), 0);
        QCOMPARE(look["onlyHere"].toInt(), 3);
        QVERIFY(run.ask({{"do", "match"}, {"bringIn", true}, {"send", false}})["ok"].toBool());
        QCOMPARE(links(), 3); // Those of the one before, and not used.
        QCOMPARE(contacts(run).size(), 3);
        QVERIFY(questions(run).isEmpty());
        QCOMPARE(writes(), sent);
        QVERIFY(other.contacts.isEmpty());
        // Back at the first one, nothing has to be matched again.
        run.use(*m_server);
        QTRY_COMPARE(m_server->contacts.first()["name"].toString(), "Ann");
    }

    // ---- Station locations

    void contactsGoWhereTheirLocationGoes()
    {
        Run run(m_path, m_now);
        fill(run, 1);
        for (const char* id : {"home", "hill"}) {
            QVERIFY(run.inLog<bool>([id](LogbookStore& store) {
                return store.saveLocation({{"id", id}, {"name", QString("The %1").arg(id)}, {"callsign", "K1ABC"}});
            }));
        }
        const int sent = writes();
        run.add("K1HOME", {{"APP_NEREUS_LOCATION", "home"}});
        QTRY_VERIFY(run.uploads->status().contains("1 rejected"));
        const QString reason = run.ask({{"do", "state"}})["refused"][0]["reason"].toString();
        QVERIFY2(reason.contains("Choose in Setup where contacts from The home go"), qPrintable(reason));
        QCOMPARE(writes(), sent);

        const QJsonObject known = run.ask({{"do", "locations"}});
        QVERIFY2(known["ok"].toBool(), qPrintable(known["reason"].toString()));
        QMap<QString, int> goes;
        for (const QJsonValue& location : known["locations"].toArray()) {
            goes.insert(location["name"].toString(), location["wavelog"].toInt(-1));
        }
        QCOMPARE(goes, (QMap<QString, int>{{"Place 3", 3}, {"The hill", 0}, {"The home", 0}})); // fill() brought the first.
        QCOMPARE(known["stations"].toArray().size(), 2);
        // Only what both sides have.
        QVERIFY(!run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"home", 9}}}})["ok"].toBool());
        QVERIFY(!run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"nowhere", 3}}}})["ok"].toBool());
        QCOMPARE(writes(), sent);
        QVERIFY(run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"home", 7}, {"hill", "doNotSend"}}}})["ok"].toBool());
        QTRY_COMPARE(m_server->contacts.size(), 2);
        QCOMPARE(m_server->contacts.last()["station_id"].toInt(), 7);
        QTRY_COMPARE(queued(), "");
        run.add("K1HILL", {{"APP_NEREUS_LOCATION", "hill"}});
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->contacts.size(), 2);

        // The other way round.
        m_server->put(there("N1NEW"), 7);
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(contact(run, uidOf("N1NEW")).field("APP_NEREUS_LOCATION"), "home");
        QCOMPARE(count("locations"), 3);
    }

    void anUnknownWavelogLocationIsAddedHere()
    {
        m_server->places[7] = {{"name", "Cabin"}, {"callsign", "K1ABC/P"}, {"gridsquare", "fn42ab"}, {"power", 50}, {"pota", "US-0001"}};
        Run run(m_path, m_now);
        run.start(*m_server);
        m_server->put(there("N1NEW"), 7);
        m_server->put(there("N2NEW"), 7);
        run.pass(5 * kMinute);
        QTRY_COMPARE(count("contacts"), 2);
        run.idle();
        const auto all = run.inLog<QVector<QJsonObject>>([](LogbookStore& store) { return store.locations(); });
        QCOMPARE(all.size(), 1);
        QCOMPARE(all.first()["name"].toString(), "Cabin");
        QCOMPARE(all.first()["callsign"].toString(), "K1ABC/P");
        QCOMPARE(all.first()["grid"].toString(), "FN42ab");
        QCOMPARE(all.first()["park"].toString(), "US-0001");
        QCOMPARE(all.first()["watts"].toInt(), 50);
        QCOMPARE(contact(run, uidOf("N2NEW")).field("APP_NEREUS_LOCATION"), all.first()["id"].toString());
        // A contact logged there goes there.
        run.add("K1ABC", {{"APP_NEREUS_LOCATION", all.first()["id"].toString()}});
        QTRY_COMPARE(m_server->contacts.size(), 3);
        QCOMPARE(m_server->contacts.last()["station_id"].toInt(), 7);
    }
};

QTEST_GUILESS_MAIN(TestWavelogMirror)
#include "tst_wavelog_mirror.moc"
