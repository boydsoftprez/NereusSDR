// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of what comes from Wavelog into the log.
#include "TestFunctionGroups.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/SignInStore.h"
#include "fakes/FakeWavelogServer.h"
#include "fakes/WavelogTestLog.h"

#include <QCoreApplication>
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
const QString kOther = QStringLiteral("wl2_pickle-orbit");
const QString kOldKind = QStringLiteral("0123marmot");

// Keeps the sign-in of one run.
struct Kept final : SignInStore {
    explicit Kept(std::shared_ptr<std::optional<SignIn>> to) : at(std::move(to)) {}
    std::optional<SignIn> read(const QString&) override { return *at; }
    bool write(const QString&, const SignIn& signIn) override
    {
        *at = signIn;
        return true;
    }
    bool forget(const QString&) override
    {
        at->reset();
        return true;
    }
    std::shared_ptr<std::optional<SignIn>> at;
};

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
    static QMap<QString, QString> goesTo(const QJsonObject& known)
    {
        QMap<QString, QString> out;
        for (const QJsonValue& one : known["locations"].toArray()) { out.insert(one["name"].toString(), one["wavelog"].toVariant().toString()); }
        return out;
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
    // As in a contest, seconds apart.
    void fillContest(Run& run, int many)
    {
        for (int i = 0; i < many; ++i) { m_server->put(there(callOf(i), {{"rst_rcvd", QString::number(570 + i)}}, contestTime(i))); }
        run.use(*m_server);
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());
        QVERIFY(run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}})["ok"].toBool());
        QCOMPARE(links(), many);
        run.idle();
    }
    static QString contestTime(int i) { return QTime(14, 5).addSecs(5 * i).toString("HH:mm:ss"); }
    // Every number stands for the contact after it now, and the first is gone.
    void moveUp()
    {
        const QMap<int, QJsonObject> before = m_server->contacts;
        const int first = before.firstKey();
        m_server->contacts.clear();
        for (auto it = before.cbegin(); it != before.cend(); ++it) {
            if (it.key() > first) { m_server->reuse(it.key() - 1, it.value()); }
        }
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

    // ---- Another key

private:
    QJsonObject signIn(Run& run, const QString& key, bool yes = false)
    {
        QJsonObject request{{"do", "signIn"}, {"server", m_server->address()}, {"key", key}, {"station", 3}, {"enabled", true}};
        if (yes) { request.insert("weaker", true); }
        QJsonObject answer;
        do {
            run.idle();
            answer = run.ask(request);
        } while (answer["busy"].toBool());
        return answer;
    }

private slots:
    void aNewKeyLeavesSendingOff()
    {
        m_server->keys.insert(kOther, {});
        const auto kept = std::make_shared<std::optional<SignIn>>();
        Run run(m_path, m_now);
        run.uploads->setSignIns(std::make_unique<Kept>(kept), false);
        QVERIFY(signIn(run, kKey)["ok"].toBool());
        QVERIFY(run.uploads->enabled()); // The first one turns it on.
        fill(run, 3);
        QVERIFY(run.ask({{"do", "set"}, {"enabled", false}})["ok"].toBool());
        run.apply(LogAction::Delete, uidOf(callOf(0)));
        const QJsonObject answer = signIn(run, kOther);
        QVERIFY2(answer["ok"].toBool(), qPrintable(answer["reason"].toString()));
        QCOMPARE(answer["enabled"].toBool(true), false);
        QCOMPARE((*kept)->secret, kOther);
        QCOMPARE((*kept)->options["enabled"].toBool(true), false);
        QCOMPARE(run.ask({{"do", "state"}})["enabled"].toBool(true), false);
        run.pass(61 * kMinute);
        run.idle();
        QCOMPARE(m_server->count("DELETE", "/qso"), 0);
        // It goes once the operator turns it on.
        QVERIFY(run.ask({{"do", "set"}, {"enabled", true}})["ok"].toBool());
        QTRY_COMPARE(m_server->count("DELETE", "/qso"), 1);
        // And one that is on stays on.
        QVERIFY(signIn(run, kKey)["ok"].toBool());
        QVERIFY(run.uploads->enabled());
    }

    void aKeyThatCanDoLessIsAskedAbout_data()
    {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QStringList>("missing");
        QTest::newRow("version 2") << kOther << QStringList{"Delete QSOs", "Create and update radios"};
        QTest::newRow("version 1") << kOldKind << QStringList{"Read QSOs", "Delete QSOs"};
    }
    void aKeyThatCanDoLessIsAskedAbout()
    {
        QFETCH(QString, key);
        QFETCH(QStringList, missing);
        m_server->oldKeys << kOldKind;
        m_server->keys.insert(kOther, {1, {"qso:read", "qso:write", "station:read"}});
        const auto kept = std::make_shared<std::optional<SignIn>>();
        Run run(m_path, m_now);
        run.uploads->setSignIns(std::make_unique<Kept>(kept), false);
        // With nothing better there is nothing to ask.
        QVERIFY(signIn(run, key)["ok"].toBool());
        QVERIFY(signIn(run, kKey)["ok"].toBool());
        const QJsonObject no = signIn(run, key);
        QVERIFY(!no["ok"].toBool());
        QVERIFY(no["weaker"].toBool());
        QStringList named;
        for (const QJsonValue& one : no["missing"].toArray()) { named << one.toString(); }
        QCOMPARE(named, missing);
        for (const QString& one : missing) { QVERIFY2(no["reason"].toString().contains(one), qPrintable(no["reason"].toString())); }
        QVERIFY(no["reason"].toString().contains("still in use"));
        QCOMPARE((*kept)->secret, kKey);
        QCOMPARE(run.sync.key(), kKey);
        QVERIFY(signIn(run, key, true)["ok"].toBool());
        QCOMPARE((*kept)->secret, key);
        // One that Wavelog refuses is no better one.
        QVERIFY(signIn(run, kKey)["ok"].toBool());
        m_server->keys.remove(kKey);
        run.idle();
        QVERIFY(!run.ask({{"do", "test"}})["ok"].toBool());
        QVERIFY(signIn(run, key)["ok"].toBool());
        QCOMPARE((*kept)->secret, key);
    }

    void anOlderKindOfKeyKeepsToTheLocations()
    {
        m_server->oldKeys << kOldKind;
        Run run(m_path, m_now);
        fill(run, 1);
        for (const char* id : {"home", "hill", "shed"}) {
            QVERIFY(run.inLog<bool>([id](LogbookStore& store) {
                return store.saveLocation({{"id", id}, {"name", QString("The %1").arg(id)}, {"callsign", "K1ABC"}});
            }));
        }
        QVERIFY(run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"home", 7}, {"hill", "doNotSend"}}}})["ok"].toBool());
        run.idle();
        run.use(*m_server, kOldKind);
        run.add("K1HILL", {{"APP_NEREUS_LOCATION", "hill"}});
        run.add("K1HOME", {{"APP_NEREUS_LOCATION", "home"}});
        run.add("K1NONE");
        run.add("K1SHED", {{"APP_NEREUS_LOCATION", "shed"}});
        QTRY_VERIFY(run.uploads->status().contains("1 rejected"));
        run.idle();
        QMap<QString, int> went;
        for (const QJsonObject& one : std::as_const(m_server->contacts)) { went.insert(one["call"].toString(), one["station_id"].toInt()); }
        QCOMPARE(went, (QMap<QString, int>{{callOf(0), 3}, {"K1HOME", 7}, {"K1NONE", 3}}));
        const QJsonObject state = run.ask({{"do", "state"}});
        QCOMPARE(state["waiting"].toInt(), 1);
        QVERIFY(state["refused"][0]["reason"].toString().contains("The shed"));

        // The table is there for this kind too.
        QJsonObject known = run.ask({{"do", "locations"}});
        QVERIFY2(known["ok"].toBool(), qPrintable(known["reason"].toString()));
        QVERIFY(known["listed"].toBool());
        QCOMPARE(known["stations"].toArray().size(), 3);
        QCOMPARE(goesTo(known), (QMap<QString, QString>{{"Place 3", "3"}, {"The hill", "doNotSend"}, {"The home", "7"}, {"The shed", "0"}}));
        QVERIFY(!run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"home", 12}}}})["ok"].toBool());
        QVERIFY(!run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"home", 0}}}})["ok"].toBool());
        QVERIFY(run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"home", "doNotSend"}, {"hill", 3}, {"shed", 7}}}})["ok"].toBool());
        QTRY_COMPARE(run.ask({{"do", "state"}})["waiting"].toInt(), 0); // The one that waited has gone.
        run.idle();
        QCOMPARE(m_server->contacts.last()["call"].toString(), "K1SHED");
        QCOMPARE(m_server->contacts.last()["station_id"].toInt(), 7);
        run.add("K2HOME", {{"APP_NEREUS_LOCATION", "home"}});
        run.add("K2HILL", {{"APP_NEREUS_LOCATION", "hill"}});
        QTRY_COMPARE(m_server->contacts.last()["call"].toString(), "K2HILL");
        run.idle();
        QCOMPARE(m_server->contacts.size(), 5);

        // Wavelog lists nothing for it: the ones from before are still there.
        m_server->listsForOldKeys = false;
        known = run.ask({{"do", "locations"}});
        QVERIFY2(known["ok"].toBool(), qPrintable(known["reason"].toString()));
        QVERIFY(!known["listed"].toBool(true));
        QStringList numbers;
        for (const QJsonValue& one : known["stations"].toArray()) { numbers << QString::number(one["id"].toInt()); }
        QCOMPARE(numbers, (QStringList{"3", "7"}));
        QCOMPARE(goesTo(known).value("The home"), "doNotSend");
        QVERIFY(run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"home", 3}}}})["ok"].toBool());
        QVERIFY(!run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"home", 9}}}})["ok"].toBool());

        // And a newer key finds what was chosen meanwhile.
        run.idle();
        run.use(*m_server);
        known = run.ask({{"do", "locations"}});
        QCOMPARE(goesTo(known), (QMap<QString, QString>{{"Place 3", "3"}, {"The hill", "3"}, {"The home", "3"}, {"The shed", "7"}}));
    }

    // With only that kind of key ever, everything goes to the chosen location
    // until the operator says otherwise of one.
    void anOlderKindOfKeyAloneHasLocations()
    {
        m_server->oldKeys << kOldKind;
        Run run(m_path, m_now);
        for (const char* id : {"home", "hill"}) {
            QVERIFY(run.inLog<bool>([id](LogbookStore& store) {
                return store.saveLocation({{"id", id}, {"name", QString("The %1").arg(id)}, {"callsign", "K1ABC"}});
            }));
        }
        run.use(*m_server, kOldKind);
        QCOMPARE(goesTo(run.ask({{"do", "locations"}})), (QMap<QString, QString>{{"The hill", "3"}, {"The home", "3"}}));
        QVERIFY(run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{"hill", "doNotSend"}}}})["ok"].toBool());
        QCOMPARE(goesTo(run.ask({{"do", "locations"}})), (QMap<QString, QString>{{"The hill", "doNotSend"}, {"The home", "3"}}));
        run.add("K1HILL", {{"APP_NEREUS_LOCATION", "hill"}});
        run.add("K1HOME", {{"APP_NEREUS_LOCATION", "home"}});
        QTRY_COMPARE(m_server->contacts.size(), 1);
        QTRY_COMPARE(queued(), "");
        run.idle();
        QCOMPARE(m_server->contacts.first()["call"].toString(), "K1HOME");
    }

    void aKeyThatCannotReadSaysThatNothingGoes()
    {
        m_server->keys[kKey].scopes = {"qso:write", "station:read", "radio:write"};
        Run run(m_path, m_now);
        run.use(*m_server);
        run.add("K1ABC");
        QTRY_VERIFY(run.uploads->problem().contains("Read QSOs"));
        run.idle();
        QCOMPARE(writes(), 0);
        QVERIFY2(!run.uploads->problem().contains("still go"), qPrintable(run.uploads->problem()));
        QVERIFY(run.uploads->problem().contains("Nothing is sent"));
        QVERIFY(!run.ask(kFirstLook)["reason"].toString().contains("still go"));
    }

    // ---- Much that is different at once

    void whatWasAddedHereAfterTheLookIsNotSent()
    {
        Run run(m_path, m_now);
        run.use(*m_server);
        run.add("K1HERE");
        QCOMPARE(run.ask(kFirstLook)["onlyHere"].toInt(), 1);
        for (int i = 0; i < 4; ++i) { run.add(callOf(i)); }
        const QJsonObject answer = run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}});
        QVERIFY(!answer["ok"].toBool());
        QCOMPARE(answer["look"]["onlyHere"].toInt(), 5);
        run.idle();
        QCOMPARE(writes(), 0);
        QCOMPARE(run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}})["queued"].toInt(), 5);
    }

    void manyCorrectionsAtOnceAreAskedAbout()
    {
        Run run(m_path, m_now);
        fill(run, 30);
        const auto rename = [this](int many, const QString& name) {
            for (QJsonObject& one : m_server->contacts) {
                if (many-- > 0) { one["name"] = name; }
            }
        };
        const auto named = [this](const QString& name) { return count("contacts WHERE CAST(adif AS TEXT) LIKE '%>" + name + "%'"); };
        rename(19, "Ann");
        QCOMPARE(run.ask(kCheckNow)["corrected"].toInt(), 19);
        QCOMPARE(named("Ann"), 19);

        rename(20, "Old");
        run.pass(61 * kMinute);
        QTRY_COMPARE(questions(run).size(), 1);
        run.idle();
        QCOMPARE(named("Old"), 0);
        QCOMPARE(run.ask(kCheckNow)["questions"].toInt(-1), 0);
        LogQuestion question = questions(run).value(0);
        // An older device shows it like the others of this kind.
        QCOMPARE(question.kind, QuestionKind::GoneFromWavelog);
        QVERIFY(question.details["refilled"].toBool() && question.details["checkFirst"].toBool());
        QVERIFY(question.details["corrected"].toBool());
        QCOMPARE(question.details["count"].toInt(), 20);
        QVERIFY(question.details["words"].toString().contains("20 contacts"));
        // Nothing goes either way until there is an answer.
        const int sent = writes();
        run.apply(LogAction::Edit, uidOf(callOf(25)), {{"COMMENT", "Here"}});
        run.idle();
        QCOMPARE(writes(), sent);

        // The answer is about what was asked.
        rename(22, "Older");
        const QJsonObject no = run.ask(answerTo(question.id, "useWavelog"));
        QVERIFY(!no["ok"].toBool());
        QVERIFY(no["reason"].toString().contains("Look at the question again"));
        QCOMPARE(named("Older"), 0);
        QCOMPARE(questions(run).size(), 1);
        question = questions(run).value(0);
        QCOMPARE(question.details["count"].toInt(), 22);
        const QJsonObject yes = run.ask(answerTo(question.id, "useWavelog"));
        QVERIFY2(yes["ok"].toBool(), qPrintable(yes["reason"].toString()));
        QCOMPARE(yes["corrected"].toInt(), 22);
        QCOMPARE(named("Older"), 22);
        QVERIFY(questions(run).isEmpty());
        QVERIFY(run.ask(answerTo(question.id, "useWavelog"))["ok"].toBool()); // Said twice.
        QTRY_COMPARE(writes(), sent + 1);

        // Another time is asked about again, and the other answer keeps what is here.
        rename(20, "Eve");
        QCOMPARE(run.ask(kCheckNow)["questions"].toInt(), 1);
        QVERIFY(run.ask(answerTo(questions(run).value(0).id, "firstLook"))["ok"].toBool());
        QCOMPARE(named("Eve"), 0);
        QCOMPARE(contacts(run).size(), 30);
        QTRY_VERIFY(run.uploads->problem().contains("Look at both logs first"));
    }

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
            // And the program ends while it reads: at once, before the next page.
            QEventLoop reading;
            m_server->spoil = [&](int page, QJsonArray&, QJsonObject&) {
                if (page == 2) { reading.exit(1); }
                return true;
            };
            QTimer::singleShot(20000, &reading, [&reading] { reading.exit(0); });
            run.uploads->enableServiceStation(3);
            QTRY_VERIFY(!run.uploads->mirror()->place().isEmpty() && !run.uploads->busy());
            run.pass(61 * kMinute);
            QCOMPARE(reading.exec(), 1);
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
        // The program ended after a contact was added and before its number was
        // known. The others have theirs.
        m_server->put(there("N1NEW", {}, "15:00:00"));
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(count("contacts"), 4);
        one(m_path, "DELETE FROM wavelog_links WHERE uid='" + text(uidOf("N1NEW")) + "'");
        run.pass(61 * kMinute);
        QTRY_COMPARE(links(), 4);
        run.idle();
        QCOMPARE(count("contacts"), 4);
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
        QTRY_COMPARE_WITH_TIMEOUT(m_server->contacts.size(), 22, 30000);
        QTRY_COMPARE(queued(), "");
        QCOMPARE(writes(), sent + gone);
        QCOMPARE(links(), 22);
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

    // It has another number there since the question was asked.
    void whatIsBackUnderAnotherNumberIsNotDeleted()
    {
        Run run(m_path, m_now);
        fill(run, 3);
        const QJsonObject one = m_server->contacts.take(m_server->contacts.firstKey());
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        const LogQuestion question = questions(run).value(0);
        const int number = m_server->put(one);
        const QJsonObject answer = run.ask(answerTo(question.id, "deleteHere"));
        QVERIFY2(answer["ok"].toBool() && !answer["note"].toString().isEmpty(), QJsonDocument(answer).toJson().constData());
        QCOMPARE(answer["contacts"].toInt(), 0);
        QCOMPARE(contacts(run).size(), 3);
        QVERIFY(questions(run).isEmpty());
        QTRY_COMPARE(count("wavelog_links WHERE contact_number=" + QString::number(number)), 1);
    }

    void theSameStationOnAnotherBandIsAnotherContact()
    {
        Run run(m_path, m_now);
        fill(run, 1);
        const int number = m_server->put(there("K1OLD", {{"band", "20m"}}, "15:00:00"));
        run.pass(5 * kMinute);
        QTRY_COMPARE(count("contacts"), 2);
        run.idle();
        const QUuid old = uidOf("K1OLD");
        m_server->reuse(number, there("K1OLD", {{"band", "40m"}}, "16:00:00"));
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(questions(run).value(0).contacts, QVector<QUuid>{old});
        QCOMPARE(contact(run, old).field("TIME_ON"), "150000");
        QCOMPARE(contact(run, old).field("BAND").toLower(), "20m");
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

    // ---- What a Wavelog that was filled again may not do

    void newNumbersInWavelogDoubleNothing_data()
    {
        QTest::addColumn<int>("many");
        QTest::addColumn<bool>("onlySome");
        QTest::newRow("one entered again") << 1 << true;
        QTest::newRow("all imported again") << 25 << false;
    }
    void newNumbersInWavelogDoubleNothing()
    {
        QFETCH(int, many);
        QFETCH(bool, onlySome);
        Run run(m_path, m_now);
        fill(run, onlySome ? 3 : many);
        const int all = int(m_server->contacts.size());
        const int first = m_server->contacts.firstKey();
        const int sent = writes();
        const qint64 before = head(run);
        for (int i = 0; i < many; ++i) { m_server->renumber(first + i); }
        run.pass(5 * kMinute); // A look for new contacts, which cannot know what is gone.
        QTRY_VERIFY(m_server->count("GET", "/qso") > 2 && !run.uploads->busy());
        QCOMPARE(count("contacts"), all);
        run.pass(55 * kMinute);
        run.idle();
        QTRY_COMPARE(count(QString("wavelog_links WHERE reported<>'' AND contact_number>=%1").arg(first + all)), many);
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(count("contacts"), all);
        QCOMPARE(links(), all);
        QVERIFY(questions(run).isEmpty());
        QCOMPARE(head(run), before);
        QCOMPARE(writes(), sent);
        // The link is the one in use: a correction goes to the new number.
        run.apply(LogAction::Edit, uidOf(callOf(0)), {{"NAME", "Ann"}});
        QTRY_COMPARE(m_server->contacts[first + all]["name"].toString(), "Ann");
    }

    void aNewNumberThatFitsTwiceIsAskedAbout()
    {
        Run run(m_path, m_now);
        fill(run, 2);
        m_server->contacts.remove(m_server->contacts.firstKey());
        m_server->put(there(callOf(0), {}, "14:05:30"));
        m_server->put(there(callOf(0), {}, "14:06:10"));
        QCOMPARE(run.ask(kCheckNow)["unsure"].toInt(), 2);
        QCOMPARE(count("contacts"), 2);
        QCOMPARE(questions(run).size(), 1);
        QCOMPARE(questions(run).first().kind, QuestionKind::GoneFromWavelog);
    }

    void reusedNumbersOverwriteNothing()
    {
        Run run(m_path, m_now);
        fillContest(run, 6);
        const qint64 before = head(run);
        const int sent = writes();
        moveUp(); // The first is gone, and every other number is another contact now.
        const QJsonObject answer = run.ask(kCheckNow);
        QCOMPARE(answer["corrected"].toInt(-1), 0);
        QCOMPARE(answer["added"].toInt(-1), 0);
        QCOMPARE(head(run), before);
        for (int i = 0; i < 6; ++i) {
            const LogContact mine = contact(run, uidOf(callOf(i)));
            QCOMPARE(mine.field("TIME_ON"), contestTime(i).remove(':'));
            QCOMPARE(mine.field("RST_RCVD"), QString::number(570 + i));
        }
        QCOMPARE(writes(), sent);
        QCOMPARE(questions(run).size(), 1);
        QCOMPARE(questions(run).first().contacts, QVector<QUuid>{uidOf(callOf(0))});
        // Each is linked where it is now.
        for (int i = 1; i < 6; ++i) {
            QCOMPARE(one(m_path, "SELECT contact_number FROM wavelog_links WHERE uid='" + text(uidOf(callOf(i))) + "'").toInt(),
                     m_server->contacts.firstKey() + i - 1);
        }
    }

    void manyOtherCallsOrTimesStopAndAskOnce_data()
    {
        QTest::addColumn<bool>("onlyTimes");
        QTest::addColumn<QString>("choice");
        QTest::newRow("other contacts, an older device answers") << false << "putBack";
        QTest::newRow("other times") << true << "firstLook";
    }
    void manyOtherCallsOrTimesStopAndAskOnce()
    {
        QFETCH(bool, onlyTimes);
        QFETCH(QString, choice);
        Run run(m_path, m_now);
        fillContest(run, 25);
        const QMap<int, QJsonObject> was = m_server->contacts;
        const qint64 before = head(run);
        const int sent = writes();
        if (onlyTimes) {
            for (QJsonObject& one : m_server->contacts) { one["qso_date"] = "2026-01-31 15" + one["qso_date"].toString().mid(13); }
        } else {
            moveUp();
        }
        QCOMPARE(run.ask(kCheckNow)["questions"].toInt(), 1);
        QCOMPARE(run.ask(kCheckNow)["questions"].toInt(-1), 0);
        const QVector<LogQuestion> open = questions(run);
        QCOMPARE(open.size(), 1);
        // An older device shows it like the others of this kind.
        QCOMPARE(open.first().kind, QuestionKind::GoneFromWavelog);
        QVERIFY(open.first().details["checkFirst"].toBool());
        QVERIFY(open.first().details["refilled"].toBool());
        QVERIFY(open.first().details["words"].toString().contains("replaced or filled again"));
        QVERIFY(open.first().details["calls"].toArray().size() == 20);
        // Until it is answered nothing goes either way.
        run.apply(LogAction::Edit, uidOf(callOf(3)), {{"NAME", "Ann"}});
        run.add("K9NEW");
        run.idle();
        run.pass(6 * kMinute);
        run.idle();
        QCOMPARE(writes(), sent);
        QCOMPARE(count("contacts"), 26);
        QCOMPARE(count("changes WHERE source='wavelog' AND kind<>'add'"), 0);
        QVERIFY(head(run) > before);
        QVERIFY(run.uploads->problem().contains("Answer the question"));

        const QJsonObject no = run.ask(answerTo(open.first().id, "deleteHere"));
        QVERIFY(!no["ok"].toBool());
        QCOMPARE(contacts(run).size(), 26);
        if (choice == "firstLook") {
            // It was a mistake there, and is over.
            m_server->contacts = was;
            QVERIFY(run.ask(kCheckNow)["ok"].toBool());
            QVERIFY(questions(run).isEmpty());
            QTRY_COMPARE(m_server->contacts.size(), 26);
            for (QJsonObject& one : m_server->contacts) { one["qso_date"] = "2026-01-31 15" + one["qso_date"].toString().mid(13); }
            QCOMPARE(run.ask(kCheckNow)["questions"].toInt(), 1);
        }
        const QJsonObject yes = run.ask(answerTo(questions(run).value(0).id, choice));
        QVERIFY2(yes["ok"].toBool(), qPrintable(yes["reason"].toString()));
        QVERIFY(questions(run).isEmpty());
        QCOMPARE(links(), 0);
        QTRY_VERIFY(run.uploads->problem().contains("Look at both logs first"));
        QCOMPARE(contacts(run).size(), 26);
        if (onlyTimes) { return; }
        const QJsonObject look = run.ask(kFirstLook);
        QCOMPARE(look["same"].toInt(), 24);
        QCOMPARE(look["onlyHere"].toInt(), 2);
        QVERIFY(run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}})["ok"].toBool());
        QTRY_COMPARE(m_server->contacts.size(), 26);
        QTRY_COMPARE(m_server->contacts[was.firstKey() + 2]["name"].toString(), "Ann");
        QCOMPARE(contacts(run).size(), 26);
        QVERIFY(questions(run).isEmpty());
    }

    void anotherContactUnderAnOldNumberIsNotOverwritten()
    {
        Run run(m_path, m_now);
        fill(run, 1);
        const int number = m_server->put(there("K1OLD", {}, "15:00:00"));
        run.pass(5 * kMinute);
        QTRY_COMPARE(count("contacts"), 2);
        run.idle();
        const QUuid old = uidOf("K1OLD");
        m_server->reuse(number, there("K2OTHER", {{"name", "Bob"}}, "16:00:00"));
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        const LogQuestion question = questions(run).value(0);
        QCOMPARE(question.contacts, QVector<QUuid>{old});
        QVERIFY(run.ask(answerTo(question.id, "putBack"))["ok"].toBool());
        QTRY_COMPARE(m_server->contacts.size(), 3);
        QTRY_COMPARE(queued(), "");
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QTRY_COMPARE(queued(), "");
        run.idle();
        QCOMPARE(m_server->contacts[number]["call"].toString(), "K2OTHER");
        QCOMPARE(m_server->contacts[number]["name"].toString(), "Bob");
        QCOMPARE(m_server->contacts.last()["call"].toString(), "K1OLD");
        QCOMPARE(m_server->count("PATCH", "/qso"), 0);
        QCOMPARE(contacts(run).size(), 3);
        QCOMPARE(contact(run, old).field("CALL"), "K1OLD");
        QCOMPARE(links(), 3);
    }

    void aNumberThatIsUsedAgainIsSeen()
    {
        Run run(m_path, m_now);
        fill(run, 3);
        const int number = m_server->contacts.firstKey();
        run.apply(LogAction::Delete, uidOf(callOf(0)));
        QTRY_COMPARE(m_server->contacts.size(), 2);
        QTRY_COMPARE(queued(), "");
        m_server->reuse(number, there("K2OTHER", {}, "16:00:00"));
        QCOMPARE(run.ask(kCheckNow)["added"].toInt(), 1);
        QCOMPARE(count("contacts WHERE callsign='K2OTHER' AND deleted_at IS NULL"), 1);
        // The one that had it before can still come back.
        run.apply(LogAction::Restore, QUuid(one(m_path, "SELECT uid FROM contacts WHERE callsign='" + callOf(0) + "'").toString()));
        QTRY_COMPARE(m_server->contacts.size(), 4);
        QCOMPARE(m_server->contacts[number]["call"].toString(), "K2OTHER");
        QTRY_COMPARE(queued(), "");

        // Neither does matching the logs again bring back the one before it.
        const int second = m_server->contacts.keys().at(1);
        run.apply(LogAction::Delete, uidOf(callOf(1)));
        QTRY_COMPARE(m_server->contacts.size(), 3);
        QTRY_COMPARE(queued(), "");
        m_server->reuse(second, there("K3OTHER", {}, "17:00:00"));
        QCOMPARE(run.ask(kFirstLook)["onlyWavelog"].toInt(), 1);
        QCOMPARE(run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}})["broughtIn"].toInt(), 1);
        QVERIFY(contact(run, uidOf(callOf(1))).deletedAt.isValid());
        QCOMPARE(contacts(run).size(), 4);
        QCOMPARE(count("contacts WHERE callsign='K3OTHER' AND deleted_at IS NULL"), 1);
    }

    // ---- What is sent

    void aTimeThatIsAskedAboutIsNotSent_data()
    {
        QTest::addColumn<QString>("theirs");
        QTest::newRow("they corrected the start") << "start";
        QTest::newRow("they corrected the end") << "end";
    }
    void aTimeThatIsAskedAboutIsNotSent()
    {
        QFETCH(QString, theirs);
        const bool start = theirs == "start";
        const int number = m_server->put(there("K1ABC", {{"qso_date_off", "2026-01-31 14:10:00"}}));
        Run run(m_path, m_now);
        run.use(*m_server);
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());
        QVERIFY(run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}})["ok"].toBool());
        run.idle();
        const QUuid uid = uidOf("K1ABC");
        m_server->contacts[number][start ? "qso_date" : "qso_date_off"] = start ? "2026-01-31 14:03:00" : "2026-01-31 14:12:00";
        run.apply(LogAction::Edit, uid, {{"TIME_ON", "140400"}, {"TIME_OFF", "141100"}});
        QTRY_COMPARE(questions(run).size(), 1);
        QTRY_COMPARE(queued(), "");
        run.idle();
        const QJsonObject now = m_server->contacts[number];
        QCOMPARE(now["qso_date"].toString(), start ? "2026-01-31 14:03:00" : "2026-01-31 14:05:09");
        QCOMPARE(now["qso_date_off"].toString(), start ? "2026-01-31 14:10:00" : "2026-01-31 14:12:00");
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(questions(run).size(), 1); // It is still open.
        // With the answer the other one goes too.
        const QJsonObject answer = run.ask(answerTo(questions(run).first().id, "merge", {{start ? "TIME_ON" : "TIME_OFF", "theirs"}}));
        QVERIFY2(answer["ok"].toBool(), qPrintable(answer["reason"].toString()));
        QTRY_COMPARE(queued(), "");
        run.idle();
        QCOMPARE(m_server->contacts[number]["qso_date"].toString(), start ? "2026-01-31 14:03:00" : "2026-01-31 14:04:00");
        QCOMPARE(m_server->contacts[number]["qso_date_off"].toString(), start ? "2026-01-31 14:11:00" : "2026-01-31 14:12:00");
    }

    void aStartAloneLeavesTheEndThere()
    {
        Run run(m_path, m_now);
        run.use(*m_server);
        const QUuid uid = run.add("K1ABC");
        const int number = m_server->put(there("K1ABC", {{"qso_date_off", "2026-01-31 14:20:00"}}));
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());
        QVERIFY(run.ask({{"do", "match"}, {"bringIn", false}, {"send", true}})["ok"].toBool());
        run.idle();
        run.apply(LogAction::Edit, uid, {{"TIME_ON", "140700"}});
        QTRY_COMPARE(m_server->contacts[number]["qso_date"].toString(), "2026-01-31 14:07:00");
        QCOMPARE(m_server->contacts[number]["qso_date_off"].toString(), "2026-01-31 14:20:00");
        QTRY_COMPARE(queued(), "");
        QCOMPARE(contact(run, uid).field("TIME_OFF"), "");
    }

    void aCardGoesWithItsDate()
    {
        Run run(m_path, m_now);
        const int number = m_server->put(there("K1ABC", {{"qsl_sent", "R"}, {"qslsdate", "2026-02-03 00:00:00"}, {"qsl_rcvd", "Y"},
                                                         {"qslrdate", "2026-03-04 00:00:00"}}));
        run.use(*m_server);
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());
        QVERIFY(run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}})["ok"].toBool());
        run.idle();
        const QUuid uid = uidOf("K1ABC");
        run.apply(LogAction::Edit, uid, {{"QSL_SENT", "Y"}, {"QSL_RCVD", "N"}});
        QTRY_COMPARE(m_server->contacts[number]["qsl_sent"].toString(), "Y");
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->contacts[number]["qslsdate"].toString().left(10), "2026-02-03");
        QCOMPARE(m_server->contacts[number]["qslrdate"].toString().left(10), "2026-03-04");
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(contact(run, uid).field("QSLSDATE"), "20260203");
        QCOMPARE(contact(run, uid).field("QSLRDATE"), "20260304");
    }

    void whatWavelogCutsIsSaid()
    {
        Run run(m_path, m_now);
        fill(run, 1);
        const QUuid uid = uidOf(callOf(0));
        run.apply(LogAction::Edit, uid, {{"QTH", QString(200, 'x')}, {"NAME", "Ann"}});
        QTRY_COMPARE(m_server->contacts.first()["qth"].toString().size(), 128);
        QTRY_COMPARE(queued(), "");
        QCOMPARE(contact(run, uid).field("QTH").size(), 200);
        QCOMPARE(lastTitle(run, uid), "Wavelog did not keep this as it was sent: QTH");
        const qint64 before = head(run);
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(head(run), before);
    }

    // ---- Undo

    void undoingTheMatchSendsNothing()
    {
        Run run(m_path, m_now);
        run.use(*m_server);
        const QUuid both = run.add("K1BOTH");
        const int number = m_server->put(there("K1BOTH", {{"name", "Ann"}, {"qth", "Boston"}}));
        const int theirs = m_server->put(there("K1THERE", {{"name", "Bob"}}));
        const QMap<int, QJsonObject> before = m_server->contacts;
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());
        QVERIFY(run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}})["ok"].toBool());
        run.idle();
        QCOMPARE(contact(run, both).field("NAME"), "Ann");
        const QUuid matched = lastGroup(run).groupId;
        const QUuid brought = uidOf("K1THERE");
        QUuid group = matched;
        for (const bool isIn : {false, true, false}) { // Undone, done again, and undone again.
            run.undo(group);
            group = lastGroup(run).groupId;
            QTRY_COMPARE(queued(), "");
            run.idle();
            QCOMPARE(contact(run, both).field("NAME"), isIn ? "Ann" : "");
            QCOMPARE(contact(run, brought).deletedAt.isValid(), !isIn);
            QCOMPARE(links(), isIn ? 2 : 1);
            QCOMPARE(writes(), 0);
            QCOMPARE(m_server->contacts, before);
        }

        // It stays away, whatever is corrected there.
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        m_server->contacts[theirs]["name"] = "Bobby";
        m_server->contacts[theirs]["call"] = "K1THESE";
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        m_server->contacts[theirs]["qso_date"] = "2026-01-31 14:35:00";
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(m_server->renumber(theirs), theirs + 1);
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(contacts(run).size(), 1);
        QCOMPARE(contact(run, both).field("NAME"), "");
        QVERIFY(questions(run).isEmpty());
        QCOMPARE(writes(), 0);
        // A change of ours goes, and takes nothing else with it.
        run.apply(LogAction::Edit, both, {{"COMMENT", "Sent"}});
        QTRY_COMPARE(m_server->contacts[number]["comment"].toString(), "Sent");
        QCOMPARE(m_server->bodies("PATCH", "/qso").last(), (QJsonObject{{"comment", "Sent"}}));
        QCOMPARE(m_server->contacts[number]["name"].toString(), "Ann");
        QTRY_COMPARE(queued(), "");

        // A new first look has it, and the operator can bring it in.
        const QJsonObject look = run.ask(kFirstLook);
        QCOMPARE(look["onlyWavelog"].toInt(), 1);
        QCOMPARE(look["samples"]["onlyWavelog"][0]["call"].toString(), "K1THESE");
        QCOMPARE(run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}})["broughtIn"].toInt(), 1);
        QCOMPARE(contacts(run).size(), 2);
        QCOMPARE(count("contacts"), 2);
        const QUuid back = uidOf("K1THESE");
        QCOMPARE(contact(run, back).field("NAME"), "Bobby");
        // And out again.
        const int sent = writes();
        run.undo(lastGroup(run).groupId);
        run.idle();
        QCOMPARE(contacts(run).size(), 1);
        QCOMPARE(writes(), sent);
        QCOMPARE(m_server->contacts.size(), 2);
        // Restored by hand it is the same contact there.
        run.apply(LogAction::Restore, back);
        QTRY_COMPARE(queued(), "");
        run.idle();
        QCOMPARE(m_server->contacts.size(), 2);
        QCOMPARE(m_server->count("POST", "/qso"), 0);
    }

    void undoingWhatALookBroughtInDeletesNothingThere()
    {
        Run run(m_path, m_now);
        fill(run, 2);
        m_server->put(there("N1NEW", {}, "15:00:00"));
        run.pass(5 * kMinute);
        QTRY_COMPARE(count("contacts"), 3);
        run.idle();
        const int sent = writes();
        run.undo(lastGroup(run).groupId);
        run.idle();
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(contacts(run).size(), 2);
        QCOMPARE(writes(), sent);
        QCOMPARE(m_server->contacts.size(), 3);
        // One correction from there that is undone is the operator's own word.
        m_server->contacts[m_server->contacts.firstKey()]["name"] = "Wrong";
        QCOMPARE(run.ask(kCheckNow)["corrected"].toInt(), 1);
        run.undo(lastGroup(run).groupId);
        QTRY_COMPARE(m_server->contacts.first()["name"].toString(), "");
    }

    // ---- Large changes and refusals

    void nothingLargeHappensWithoutItsBackup()
    {
        Run run(m_path, m_now);
        fill(run, 50);
        const qint64 before = head(run);
        run.logbook.backups()->setFreeBytesForTest(0);
        for (QJsonObject& one : m_server->contacts) { one["name"] = "Changed"; }
        QCOMPARE(run.ask(kCheckNow)["questions"].toInt(), 1);
        QJsonObject answer = run.ask(answerTo(questions(run).value(0).id, "useWavelog"));
        QVERIFY(!answer["ok"].toBool());
        QVERIFY2(answer["reason"].toString().contains("No backup could be made, so nothing was changed"), qPrintable(answer["reason"].toString()));
        QCOMPARE(head(run), before);
        QCOMPARE(whyNotRead(run), answer["reason"].toString());
        for (QJsonObject& one : m_server->contacts) { one["name"] = QJsonValue(); }

        run.retry();
        run.idle();
        const QMap<int, QJsonObject> there = m_server->contacts;
        for (int i = 0; i < 30; ++i) { m_server->contacts.remove(m_server->contacts.firstKey()); }
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        const LogQuestion question = questions(run).value(0);
        for (const char* choice : {"deleteHere", "putBack"}) {
            answer = run.ask(answerTo(question.id, choice));
            QVERIFY(!answer["ok"].toBool());
            QVERIFY2(answer["reason"].toString().contains("No backup could be made"), qPrintable(answer["reason"].toString()));
            QCOMPARE(head(run), before);
            QCOMPARE(contacts(run).size(), 50);
            QCOMPARE(questions(run).size(), 1);
            QCOMPARE(m_server->contacts.size(), 20);
        }
        // With room again it is done, with one backup of all of it.
        run.logbook.backups()->setFreeBytesForTest(qint64(1) << 40);
        const int copies = int(run.logbook.backups()->entries().size());
        answer = run.ask(answerTo(question.id, "deleteHere"));
        QVERIFY2(answer["ok"].toBool(), qPrintable(answer["reason"].toString()));
        QCOMPARE(contacts(run).size(), 20);
        QTRY_COMPARE(int(run.logbook.backups()->entries().size()), copies + 1);
    }

    void whatTheLogWillNotTakeIsNamed()
    {
        Run run(m_path, m_now);
        run.use(*m_server);
        m_server->put(there("K1GOOD"));
        m_server->put(there("K1BIG", {{"notes", QString(200 * 1024, 'x')}}));
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());
        const QJsonObject done = run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}});
        QVERIFY(done["ok"].toBool());
        QCOMPARE(done["broughtIn"].toInt(), 1);
        for (int again = 0; again < 2; ++again) {
            const QJsonObject answer = again == 0 ? done : run.ask(kCheckNow);
            QCOMPARE(answer["notTaken"].toArray().size(), 1);
            QCOMPARE(answer["notTaken"][0]["call"].toString(), "K1BIG");
            QCOMPARE(answer["notTaken"][0]["reason"].toString(), "This contact is too large to save.");
            QVERIFY2(answer["note"].toString().contains("K1BIG"), qPrintable(answer["note"].toString()));
            QCOMPARE(run.ask({{"do", "state"}}).value("check")["unsure"].toInt(), 1);
        }
        QCOMPARE(contacts(run).size(), 1);
    }

    void aMatchThatIsUndoneMeanwhileStops()
    {
        Run run(m_path, m_now);
        run.use(*m_server);
        for (int i = 0; i < 900; ++i) { m_server->put(there(callOf(i))); }
        QVERIFY(run.ask(kFirstLook)["ok"].toBool());
        std::optional<QJsonObject> done;
        run.logbook.request({{"request", "service"}, {"service", "wavelog"}, {"do", "match"}, {"bringIn", true}, {"send", true}}, {},
                            &run.logbook, [&](const QJsonObject& answer) { done = answer; });
        QUuid group;
        QTRY_VERIFY(!(group = run.inLog<QUuid>([](LogbookStore& store) {
            const QVector<LogGroup> all = store.groups(0, 1);
            return all.isEmpty() ? QUuid() : all.first().groupId;
        })).isNull());
        run.undo(group);
        QTRY_VERIFY(done.has_value());
        QVERIFY(!(*done)["ok"].toBool());
        QVERIFY2((*done)["reason"].toString().contains("undone"), qPrintable((*done)["reason"].toString()));
        run.idle();
        QVERIFY(!run.ask({{"do", "state"}}).value("check")["compared"].toBool());
        QCOMPARE(contacts(run).size(), 0);
        QCOMPARE(writes(), 0);
        QCOMPARE(m_server->contacts.size(), 900);
    }

    void aMatchIsRefusedWhenSomethingWasDeletedThere()
    {
        Run run(m_path, m_now);
        run.use(*m_server);
        for (int i = 0; i < 3; ++i) {
            run.add(callOf(i));
            m_server->put(there(callOf(i)));
        }
        QCOMPARE(run.ask(kFirstLook)["same"].toInt(), 3);
        m_server->contacts.remove(m_server->contacts.firstKey());
        const QJsonObject answer = run.ask({{"do", "match"}, {"bringIn", true}, {"send", true}});
        QVERIFY(!answer["ok"].toBool());
        QCOMPARE(answer["look"]["onlyHere"].toInt(), 1);
        run.idle();
        QCOMPARE(writes(), 0);
        QCOMPARE(m_server->contacts.size(), 2);
    }

    // ---- Two that were never compared before

    void smallDifferencesOfANewPairAreNone()
    {
        Run run(m_path, m_now);
        fill(run, 1);
        // Another program logs the same contacts there, a moment off.
        run.add("K1SEC", {{"TIME_OFF", "141000"}}, "140559");
        run.idle();
        QTRY_COMPARE(m_server->contacts.size(), 2);
        QTRY_COMPARE(queued(), "");
        run.uploads->enableServiceStation(3, false);
        const QUuid seconds = run.apply(LogAction::Add, QUuid::createUuid(), {{"CALL", "K2SEC"}, {"QSO_DATE", "20260131"},
            {"TIME_ON", "140559"}, {"TIME_OFF", "140958"}, {"BAND", "20m"}, {"MODE", "SSB"}, {"SUBMODE", "USB"}, {"RST_SENT", "59"},
            {"RST_RCVD", "57"}}).status == ApplyResult::Status::Applied ? uidOf("K2SEC") : QUuid();
        QVERIFY(!seconds.isNull());
        const int number = m_server->put(there("K2SEC", {{"freq", "14200000"}, {"qso_date_off", "2026-01-31 14:10:03"}}, "14:06:01"));
        run.uploads->enableServiceStation(3);
        run.pass(61 * kMinute);
        QTRY_COMPARE(links(), 3);
        run.idle();
        QVERIFY(questions(run).isEmpty());
        const LogContact mine = contact(run, seconds);
        QCOMPARE(mine.field("TIME_ON"), "140559");
        QCOMPARE(mine.field("TIME_OFF"), "140958");
        QCOMPARE(mine.field("SUBMODE"), "USB");
        QCOMPARE(mine.field("FREQ"), ""); // Wavelog made that one up.
        QCOMPARE(m_server->contacts[number]["qso_date"].toString(), "2026-01-31 14:06:01");
        QCOMPARE(m_server->contacts[number]["mode"].toString(), "SSB");
    }

    void aDuplicateWithAnotherSidebandIsLinked()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        const int number = m_server->put(there("K1ABC"));
        run.add("K1ABC", {{"SUBMODE", "USB"}});
        QTRY_COMPARE(links(), 1);
        QTRY_COMPARE(queued(), "");
        QCOMPARE(one(m_path, "SELECT contact_number FROM wavelog_links").toInt(), number);
        QVERIFY(questions(run).isEmpty());
        // Two sidebands are the same contact to Wavelog, and a difference to ask about.
        m_server->put(there("K2ABC", {{"submode", "LSB"}}));
        run.add("K2ABC", {{"SUBMODE", "USB"}});
        QTRY_COMPARE(links(), 2);
        QTRY_COMPARE(questions(run).size(), 1);
        QCOMPARE(m_server->contacts.size(), 2);
    }

    void aContactWithoutABandIsNotTakenInTwice()
    {
        Run run(m_path, m_now);
        fill(run, 1);
        run.uploads->enableServiceStation(3, false);
        run.apply(LogAction::Add, QUuid::createUuid(), {{"CALL", "K1ABC"}, {"QSO_DATE", "20260131"}, {"TIME_ON", "140509"}});
        m_server->put(there("K1ABC"));
        run.uploads->enableServiceStation(3);
        QTRY_VERIFY(!run.uploads->mirror()->place().isEmpty() && !run.uploads->busy());
        QCOMPARE(run.ask(kCheckNow)["unsure"].toInt(), 1);
        QCOMPARE(contacts(run).size(), 2);
    }

    // Counted, not timed: what is read of the log for each contact stays the
    // same however long the log is and however many questions are open.
    void theWorkGrowsNoFasterThanTheLog()
    {
        struct Cost {
            qint64 queries{0}, questions{0}, mostQueries{0}, mostQuestions{0};
        };
        const auto measure = [this](int many) {
            const QString path = m_dir->filePath(QString("log-%1.sqlite").arg(many));
            Run run(path, m_now);
            const int half = many / 2;
            QMap<qint64, QJsonObject> contacts;
            for (int start = 0; start < many; start += 100) {
                ChangeSet set;
                set.opId = QUuid::createUuid();
                for (int i = start; i < start + 100; ++i) {
                    contacts.insert(100 + i, there(callOf(i), {{"id", 100 + i}, {"station_id", 3}, {"name", "Ann"}}));
                    set.changes.append({QUuid::createUuid(), LogAction::Add, 0,
                                        {{"CALL", callOf(i)}, {"QSO_DATE", "20260131"}, {"TIME_ON", "140509"}, {"BAND", "20m"},
                                         {"MODE", "SSB"}, {"FREQ", "14.205500"}, {"NAME", "Bob"}}});
                }
                if (run.apply(set).status != ApplyResult::Status::Applied) { qFatal("not added"); }
            }
            Cost cost;
            const WavelogReceive::Setup with{"http://127.0.0.1/v2#1", m_now, nullptr, QUuid::createUuid(), {}};
            // One turn of the log's thread after the other.
            const auto turns = [&](const std::function<bool(WavelogReceive&)>& next) {
                while (run.inLog<bool>([&](LogbookStore& store) {
                    const qint64 queries = store.queriesForTest();
                    const qint64 questions = store.questionsReadForTest();
                    ServiceQueue queue(store, "wavelog", "http://127.0.0.1/#3");
                    WavelogReceive receive(queue, with);
                    const bool more = next(receive);
                    cost.queries += store.queriesForTest() - queries;
                    cost.questions += store.questionsReadForTest() - questions;
                    cost.mostQueries = std::max(cost.mostQueries, store.queriesForTest() - queries);
                    cost.mostQuestions = std::max(cost.mostQuestions, store.questionsReadForTest() - questions);
                    return more;
                })) {}
            };
            WavelogLook look;
            look.contacts = contacts;
            turns([&](WavelogReceive& receive) { return receive.look(look); });
            look.bringIn = true;
            look.send = true;
            turns([&](WavelogReceive& receive) { return receive.match(look); });
            if (look.failed || look.questions != many) { qFatal("not matched: %d", look.questions); }
            // Everything is changed there once more, and then half of it is gone.
            for (int time = 0; time < 2; ++time) {
                WavelogRun reading;
                reading.whole = true;
                for (QJsonObject& contact : contacts) { contact["name"] = time == 0 ? "Eve" : "Kim"; }
                if (time == 1) {
                    for (int i = 0; i < half; ++i) { contacts.remove(100 + i); }
                }
                reading.contacts = contacts;
                turns([&](WavelogReceive& receive) { return receive.plan(reading); });
                turns([&](WavelogReceive& receive) { return receive.apply(reading); });
                if (reading.failed || !reading.refused.isEmpty()) { qFatal("not taken in"); }
            }
            const int open = one(path, "SELECT count(*) FROM questions WHERE answer IS NULL").toInt();
            if (open != many - half + 1) { qFatal("%d questions", open); }
            return cost;
        };
        const Cost small = measure(400);
        const Cost large = measure(1200);
        QVERIFY2(large.queries < small.queries * 33 / 10, qPrintable(QString("%1, then %2").arg(small.queries).arg(large.queries)));
        QVERIFY2(large.questions < small.questions * 33 / 10, qPrintable(QString("%1, then %2").arg(small.questions).arg(large.questions)));
        QVERIFY2(large.mostQueries < small.mostQueries * 12 / 10,
                 qPrintable(QString("%1, then %2").arg(small.mostQueries).arg(large.mostQueries)));
        QVERIFY2(large.mostQuestions <= 3 * 64, qPrintable(QString::number(large.mostQuestions)));
    }

    void aLocationThatIsNotToBeSentStaysSo()
    {
        m_server->places[7] = {{"name", "Cabin"}, {"gridsquare", "FN42ab"}};
        Run run(m_path, m_now);
        run.start(*m_server);
        m_server->put(there("N1NEW"), 7);
        run.pass(5 * kMinute);
        QTRY_COMPARE(count("contacts"), 1);
        run.idle();
        const QString id = contact(run, uidOf("N1NEW")).field("APP_NEREUS_LOCATION");
        QVERIFY(run.inLog<bool>([id](LogbookStore& store) {
            return store.saveLocation({{"id", id}, {"name", "My cabin"}, {"grid", "FN43"}});
        }));
        QVERIFY(run.ask({{"do", "mapLocations"}, {"map", QJsonObject{{id, "doNotSend"}}}})["ok"].toBool());
        m_server->put(there("N2NEW"), 7);
        QVERIFY(run.ask(kCheckNow)["ok"].toBool());
        QCOMPARE(contact(run, uidOf("N2NEW")).field("APP_NEREUS_LOCATION"), id);
        const auto all = run.inLog<QVector<QJsonObject>>([](LogbookStore& store) { return store.locations(); });
        QCOMPARE(all.size(), 1);
        QCOMPARE(all.first()["name"].toString(), "My cabin");
        QCOMPARE(all.first()["grid"].toString(), "FN43");
        const QJsonObject known = run.ask({{"do", "locations"}});
        QCOMPARE(known["locations"][0]["wavelog"].toString(), "doNotSend");
        run.add("K1ABC", {{"APP_NEREUS_LOCATION", id}});
        QTRY_COMPARE(queued(), "");
        QCOMPARE(writes(), 0);
    }
};

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTEST_SET_MAIN_SOURCE_PATH
    TestWavelogMirror test;
    // Together the cases come near ctest's limit of 120 s, so they run as three
    // entries of this binary (tests/CMakeLists.txt). A new one is in the first.
    const std::optional<QStringList> arguments = NereusSDR::TestFunctionGroups::arguments(
        test.metaObject(), app.arguments(), "NEREUS_WAVELOG_MIRROR_GROUP",
        {{QStringLiteral("refilled"),
          {QStringLiteral("newNumbersInWavelogDoubleNothing"),
           QStringLiteral("aNewNumberThatFitsTwiceIsAskedAbout"),
           QStringLiteral("reusedNumbersOverwriteNothing"),
           QStringLiteral("manyOtherCallsOrTimesStopAndAskOnce"),
           QStringLiteral("anotherContactUnderAnOldNumberIsNotOverwritten"),
           QStringLiteral("aNumberThatIsUsedAgainIsSeen"),
           QStringLiteral("aTimeThatIsAskedAboutIsNotSent"),
           QStringLiteral("aStartAloneLeavesTheEndThere"),
           QStringLiteral("aCardGoesWithItsDate"),
           QStringLiteral("whatWavelogCutsIsSaid")}},
         {QStringLiteral("matched"),
          {QStringLiteral("undoingTheMatchSendsNothing"),
           QStringLiteral("undoingWhatALookBroughtInDeletesNothingThere"),
           QStringLiteral("nothingLargeHappensWithoutItsBackup"),
           QStringLiteral("whatTheLogWillNotTakeIsNamed"),
           QStringLiteral("aMatchThatIsUndoneMeanwhileStops"),
           QStringLiteral("aMatchIsRefusedWhenSomethingWasDeletedThere"),
           QStringLiteral("smallDifferencesOfANewPairAreNone"),
           QStringLiteral("aDuplicateWithAnotherSidebandIsLinked"),
           QStringLiteral("aContactWithoutABandIsNotTakenInTwice"),
           QStringLiteral("theWorkGrowsNoFasterThanTheLog"),
           QStringLiteral("aLocationThatIsNotToBeSentStaysSo")}}});
    return arguments ? QTest::qExec(&test, *arguments) : 1;
}
#include "tst_wavelog_mirror.moc"
