// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests for Wavelog's version 2 interface.
#include "core/LogbookStore.h"
#include "core/logbook/LogbookService.h"
#include "core/wavelog/WavelogLinks.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"
#include "fakes/FakeWavelogServer.h"
#include "fakes/WavelogTestLog.h"

#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeWavelogServer;
using NereusSDR::Test::kKey;
using NereusSDR::Test::one;
using NereusSDR::Test::Run;

namespace {

const QString kOldKey = QStringLiteral("pickle-orbit");
const QString kDuplicate = QStringLiteral("Wavelog already has this callsign in the same minute and will not take another.");

} // namespace

class TestWavelogV2 : public QObject {
    Q_OBJECT
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_path;
    QDateTime m_now;
    std::unique_ptr<FakeWavelogServer> m_server;

    QString queued() const { return one(m_path, "SELECT group_concat(action) FROM service_queue").toString(); }
    int links() const { return one(m_path, "SELECT count(*) FROM wavelog_links WHERE reported<>''").toInt(); }
    QJsonObject reported(const QUuid& uid) const
    {
        return QJsonDocument::fromJson(one(m_path, "SELECT reported FROM wavelog_links WHERE uid='"
            + uid.toString(QUuid::WithoutBraces) + "'").toByteArray())["wavelog"].toObject();
    }

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_path = m_dir->filePath("station-logbook.sqlite");
        m_now = QDateTime(QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc());
        m_server = std::make_unique<FakeWavelogServer>();
        m_server->keys.insert(kKey, {});
        m_server->oldKeys.append(kOldKey);
    }
    void cleanup() { QCOMPARE(m_server->wrongs, QStringList()); }

    void fieldsMeanTheSame()
    {
        using namespace WavelogFields;
        const QByteArray record = LogbookStore::recordFrom({{"CALL", "k1abc"}, {"QSO_DATE", "20260131"}, {"TIME_ON", "1405"},
            {"BAND", "20M"}, {"MODE", "MFSK"}, {"SUBMODE", "FT4"}, {"FREQ", "14.0805"}, {"GRIDSQUARE", "fn31PR"}, {"CQZ", "05"},
            {"CONTEST_ID", "INVENTED"}, {"OPERATOR", "K1ABC"}, {"COUNTRY", "Nowhere"}, {"APP_NEREUS_X", "1"}});
        const QJsonObject there{{"id", 4}, {"call", "K1ABC"}, {"qso_date", "2026-01-31 14:05:40"}, {"qso_date_off", QJsonValue()},
            {"band", "20m"}, {"mode", "MFSK"}, {"submode", "FT4"}, {"freq", "14080500"}, {"freq_rx", "0"}, {"gridsquare", "FN31PR"},
            {"cqz", 5}, {"qsl_sent", "N"}, {"contest_id", QJsonValue()}, {"operator", "K9XYZ"}};
        QCOMPARE(differences(ofRecord(record), ofWavelog(there)), Values());
        const QJsonObject sent = toAdd(record);
        QCOMPARE(sent["freq"].toInteger(), 14080500);
        QCOMPARE(sent["qso_date"].toString(), "2026-01-31");
        QVERIFY(!sent.contains("app_nereus_x"));
        // A time goes with its date and with the time off, which it would replace.
        const Values whole{{"time_on", "2026-01-31 14:06"}, {"time_off", "2026-01-31 14:10:00"}};
        QCOMPARE(toChange({{"time_on", whole["time_on"]}, {"tx_pwr", ""}}, whole),
                 (QJsonObject{{"qso_date", "2026-01-31"}, {"time_on", "14:06"}, {"time_off", "14:10:00"}, {"tx_pwr", QJsonValue()}}));
    }

    void newContactCorrectionAndDeletionGoAtOnce()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        QSignalSpy confirmed(run.uploads, &WavelogUploads::confirmed);
        const QUuid uid = run.add("K1ABC", {{"NAME", "Ann"}, {"MODE", "SSB"}, {"SUBMODE", "USB"}, {"CONTEST_ID", "INVENTED"}});
        QTRY_COMPARE(links(), 1);
        QTRY_COMPARE(confirmed.size(), 1);
        QCOMPARE(m_server->contacts.size(), 1);
        const int number = m_server->contacts.firstKey();
        QCOMPARE(m_server->contacts[number]["freq"].toString(), "14205500");
        QCOMPARE(m_server->contacts[number]["submode"].toString(), "USB");
        QCOMPARE(reported(uid)["freq"].toString(), "14205500");
        QCOMPARE(reported(uid)["cqz"].toString(), "5"); // Wavelog's own, which is not ours to change.
        QCOMPARE(queued(), "");

        run.apply(LogAction::Edit, uid, {{"FREQ", "14.206"}, {"NAME", "Anna"}, {"CONTEST_ID", "OTHER"}, {"OPERATOR", "K1ABC"}});
        QTRY_COMPARE(m_server->count("PATCH", "/qso"), 1);
        QCOMPARE(m_server->bodies("PATCH", "/qso").first(), (QJsonObject{{"freq", 14206000}, {"name", "Anna"}}));
        QTRY_COMPARE(reported(uid)["name"].toString(), "Anna");
        QCOMPARE(reported(uid)["freq"].toString(), "14206000");
        QTRY_COMPARE(queued(), "");

        // Only what Wavelog cannot change: nothing goes, and nothing waits.
        run.apply(LogAction::Edit, uid, {{"CONTEST_ID", "THIRD"}});
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->count("PATCH", "/qso"), 1);

        run.apply(LogAction::Delete, uid);
        QTRY_VERIFY(m_server->contacts.isEmpty());
        QTRY_COMPARE(queued(), "");
        QCOMPARE(links(), 0);
        // Restored here, it goes back there. Once.
        run.undo();
        QTRY_COMPARE(links(), 1);
        QCOMPARE(m_server->contacts.size(), 1);
        QCOMPARE(m_server->contacts.first()["name"].toString(), "Anna");
        QTRY_VERIFY(run.uploads->status().contains("Up to date"));
    }

    void whatCameFromWavelogDoesNotGoBack()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        const QUuid uid = run.add("K1ABC");
        QTRY_COMPARE(links(), 1);
        run.apply(LogAction::Edit, uid, {{"NAME", "Ann"}}, LogSource::Wavelog);
        QCOMPARE(queued(), "");
    }

    void aLostAnswerNeverMakesASecondContact_data()
    {
        QTest::addColumn<QString>("meanwhile");
        QTest::newRow("nothing else") << "";
        QTest::newRow("corrected meanwhile") << "edit";
        QTest::newRow("deleted meanwhile") << "delete";
        QTest::newRow("after a restart") << "restart";
    }
    void aLostAnswerNeverMakesASecondContact()
    {
        QFETCH(QString, meanwhile);
        auto run = std::make_unique<Run>(m_path, m_now);
        run->start(*m_server);
        m_server->loseVerb = "POST";
        m_server->lose = 1;
        const QUuid uid = run->add("K1ABC");
        QTRY_VERIFY(run->uploads->problem().contains("does not answer"));
        QCOMPARE(m_server->contacts.size(), 1);
        QCOMPARE(links(), 0);
        if (meanwhile == "edit") {
            // Even its callsign and time, which nobody could find it by.
            run->apply(LogAction::Edit, uid, {{"CALL", "K1ABD"}, {"TIME_ON", "150000"}});
        } else if (meanwhile == "delete") {
            run->apply(LogAction::Delete, uid);
        } else if (meanwhile == "restart") {
            run.reset();
            run = std::make_unique<Run>(m_path, m_now);
            run->use(*m_server);
            QTRY_VERIFY(run->uploads->problem().contains("does not answer"));
        }
        run->retry();
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->count("POST", "/qso"), 1);
        QCOMPARE(m_server->contacts.size(), meanwhile == "delete" ? 0 : 1);
        QCOMPARE(links(), meanwhile == "delete" ? 0 : 1);
        if (meanwhile == "edit") {
            QCOMPARE(m_server->contacts.first()["call"].toString(), "K1ABD");
            QCOMPARE(m_server->contacts.first()["qso_date"].toString(), "2026-01-31 15:00:00");
        }
    }

    void anAnswerLostBeforeItArrivedIsSentAgain()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        m_server->busy = 1;
        run.add("K1ABC");
        QTRY_VERIFY(run.uploads->problem().contains("does not answer"));
        QVERIFY(m_server->contacts.isEmpty());
        run.retry();
        QTRY_COMPARE(links(), 1);
        QCOMPARE(m_server->contacts.size(), 1);
    }

    void aLostAnswerToACorrectionIsNoConflict()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        const QUuid uid = run.add("K1ABC");
        QTRY_COMPARE(links(), 1);
        m_server->loseVerb = "PATCH";
        m_server->lose = 1;
        run.apply(LogAction::Edit, uid, {{"NAME", "Ann"}});
        QTRY_VERIFY(run.uploads->problem().contains("does not answer"));
        run.apply(LogAction::Edit, uid, {{"NAME", "Anna"}});
        run.retry();
        QTRY_COMPARE(m_server->contacts.first()["name"].toString(), "Anna");
        QTRY_COMPARE(queued(), "");
        // And a deletion that arrived unseen is done.
        m_server->loseVerb = "DELETE";
        m_server->lose = 1;
        run.apply(LogAction::Delete, uid);
        QTRY_VERIFY(run.uploads->problem().contains("does not answer"));
        run.retry();
        QTRY_COMPARE(queued(), "");
    }

    void aDuplicateIsLinkedOrListed()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        const int there = m_server->put({{"call", "K1ABC"}, {"band", "20m"}, {"mode", "SSB"}, {"qso_date", "2026-01-31 14:05:00"},
                                         {"name", "Somebody"}, {"cqz", 5}});
        const QUuid first = run.add("K1ABC", {{"NAME", "Ann"}, {"TIME_ON", "1405"}});
        QTRY_COMPARE(links(), 1);
        QCOMPARE(one(m_path, "SELECT contact_number FROM wavelog_links").toInt(), there);
        // What only we have goes there, and what is different is asked about.
        QTRY_COMPARE(m_server->contacts[there]["freq"].toString(), "14205500");
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->contacts[there]["name"].toString(), "Somebody"); // Nothing of theirs is overwritten.
        QCOMPARE(reported(first)["name"].toString(), "");
        QCOMPARE(one(m_path, "SELECT group_concat(kind||':'||contacts) FROM questions WHERE answer IS NULL OR answer=''").toString(),
                 "both-changed:[\"" + first.toString(QUuid::WithoutBraces) + "\"]");

        run.add("K1ABC", {}, "140559"); // The same station again, in the same minute.
        run.add("K2ABC");
        QTRY_COMPARE(links(), 2); // The next one goes.
        QTRY_VERIFY(run.uploads->status().contains("1 rejected"));
        QCOMPARE(m_server->contacts.size(), 2);
        const QJsonObject state = run.ask({{"do", "state"}});
        QCOMPARE(state["refused"].toArray().size(), 1);
        QCOMPARE(state["refused"][0]["call"].toString(), "K1ABC");
        QCOMPARE(state["refused"][0]["reason"].toString(), kDuplicate);
        QVERIFY(!state.contains("note"));
    }

    void aContactThatWavelogWillNotTakeIsListedInItsWords()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        run.add("K1.ABC");
        run.add("K1"); // This one is a callsign to Wavelog.
        run.add("K2ABC");
        QTRY_COMPARE(links(), 2);
        QTRY_VERIFY(run.uploads->status().contains("1 rejected"));
        QCOMPARE(run.ask({{"do", "state"}})["refused"][0]["reason"].toString(), "The call 'K1.ABC' is wrong");
    }

    // What Wavelog's database does not take makes the whole request fail.
    void whatDoesNotFitHoldsUpNobody_data()
    {
        QTest::addColumn<bool>("strict");
        QTest::newRow("the database refuses it") << true;
        QTest::newRow("the database cuts it") << false;
    }
    void whatDoesNotFitHoldsUpNobody()
    {
        QFETCH(bool, strict);
        m_server->strict = strict;
        Run run(m_path, m_now);
        run.start(*m_server);
        const QUuid uid = run.add("K1ABC", {{"STATE", QString(80, 'X')}, {"SRX", "99999999999"}, {"MY_RIG", QString(300, 'r')}, {"CQZ", "5"}});
        QTRY_COMPARE(links(), 1);
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->count("POST", "/qso"), 1);
        QCOMPARE(m_server->contacts.first()["state"].toString(), QString(64, 'X'));
        const auto titles = [&run, uid] {
            QStringList out;
            for (const LogChange& one : run.inLog<QVector<LogChange>>([uid](LogbookStore& store) { return store.historyOf(uid); })) { out << one.title; }
            return out;
        };
        QVERIFY(titles().contains("Wavelog did not keep this as it was sent: SRX, STATE"));
        run.apply(LogAction::Edit, uid, {{"QTH", QString(200, 'q')}, {"CQZ", ""}, {"STX", "abc"}});
        QTRY_COMPARE(m_server->contacts.first()["qth"].toString().size(), 128);
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->count("PATCH", "/qso"), 1);
        QVERIFY(m_server->bodies("PATCH", "/qso").first()["cqz"].isNull());
        QVERIFY(m_server->contacts.first()["cqz"].isNull());
        const auto contact = run.inLog<std::optional<LogContact>>([uid](LogbookStore& store) { return store.contact(uid); });
        QCOMPARE(contact->field("QTH").size(), 200);
        QCOMPARE(contact->field("STATE").size(), 80);
        QCOMPARE(contact->field("SRX"), "99999999999");
        // Nothing else goes with it, and what Wavelog cannot have at all is listed.
        run.apply(LogAction::Edit, uid, {{"STX", "abcd"}});
        QTRY_VERIFY(run.uploads->status().contains("1 rejected"));
        QCOMPARE(run.ask({{"do", "state"}})["refused"][0]["reason"].toString(), "Wavelog cannot take this change: STX.");
        QCOMPARE(m_server->count("PATCH", "/qso"), 1);
    }

    void aFaultOfWavelogWithOneContactIsListedInTheEnd()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        m_server->faultyCall = "K1ABC";
        run.add("K1ABC");
        QTRY_VERIFY(run.uploads->problem().contains("does not answer"));
        run.add("K2ABC");
        run.retry();
        QTRY_COMPARE(links(), 1); // The other one goes.
        for (int i = 0; i < 3 && !run.uploads->status().contains("1 rejected"); ++i) {
            QTRY_VERIFY(run.uploads->problem().contains("does not answer") || run.uploads->status().contains("1 rejected"));
            run.retry();
            run.idle();
        }
        QTRY_VERIFY(run.uploads->status().contains("1 rejected"));
        QVERIFY(run.ask({{"do", "state"}})["refused"][0]["reason"].toString().contains("fault each time"));
        QCOMPARE(m_server->contacts.size(), 1);
        // When that is over, asking again is enough.
        m_server->faultyCall.clear();
        run.retry();
        QTRY_COMPARE(links(), 2);
        QCOMPARE(m_server->contacts.size(), 2);
    }

    // A correction carries no date for the end.
    void anEndOnTheNextDayIsNotMoved_data()
    {
        QTest::addColumn<QString>("off");
        QTest::addColumn<bool>("taken");
        QTest::newRow("in the first hour") << "000300" << true;
        QTest::newRow("after one o'clock") << "010300" << false;
    }
    void anEndOnTheNextDayIsNotMoved()
    {
        QFETCH(QString, off);
        QFETCH(bool, taken);
        Run run(m_path, m_now);
        run.start(*m_server);
        const QUuid uid = run.add("K1ABC", {{"TIME_OFF", off}, {"QSO_DATE_OFF", "20260201"}}, "235800");
        QTRY_COMPARE(links(), 1);
        const QString end = "2026-02-01 " + off.left(2) + ":03:00";
        QCOMPARE(m_server->contacts.first()["qso_date_off"].toString(), end);
        run.apply(LogAction::Edit, uid, {{"TIME_ON", "235700"}, {"NAME", "Ann"}});
        QTRY_COMPARE(m_server->contacts.first()["name"].toString(), "Ann"); // The rest goes in any case.
        QTRY_VERIFY(taken ? queued().isEmpty() : run.uploads->status().contains("1 rejected"));
        QCOMPARE(m_server->contacts.first()["qso_date_off"].toString(), end);
        QCOMPARE(m_server->contacts.first()["qso_date"].toString(), taken ? "2026-01-31 23:57:00" : "2026-01-31 23:58:00");
        if (taken) { return; }
        QVERIFY(run.ask({{"do", "state"}})["refused"][0]["reason"].toString().contains("Correct the times in Wavelog"));
        // Done there, it is over.
        const int number = m_server->contacts.firstKey();
        m_server->contacts[number]["qso_date"] = "2026-01-31 23:57:00";
        QVERIFY(run.ask({{"do", "checkNow"}})["ok"].toBool());
        QTRY_COMPARE(queued(), "");
        QCOMPARE(m_server->count("PATCH", "/qso"), 1);
    }

    void aFieldThatIsTakenAwayDoesNotBreakTheRest()
    {
        using namespace WavelogFields;
        // Wavelog would make the mode AM, and has no contact without the others.
        QCOMPARE(toChange({{"mode", ""}, {"band", ""}, {"call", ""}, {"srx", ""}, {"name", ""}}, {}),
                 (QJsonObject{{"srx", QJsonValue()}, {"name", ""}}));
        const QByteArray record = LogbookStore::recordFrom({{"CALL", "K1ABC"}, {"QSO_DATE", "20260131"}, {"TIME_ON", "1405"}, {"BAND", "20m"}, {"MODE", "SSB"}});
        QCOMPARE(fitted(record), record);
        QCOMPARE(toAdd(LogbookStore::recordFrom({{"NAME", QString(127, 'x') + QString::fromUcs4(U"\U0001F600")}}))["name"].toString(), QString(127, 'x'));
    }

    void whatWavelogChangedIsNotOverwritten_data()
    {
        QTest::addColumn<bool>("remove");
        QTest::addColumn<bool>("gone");
        QTest::newRow("a correction") << false << false;
        QTest::newRow("a deletion") << true << false;
        QTest::newRow("a correction of one deleted there") << false << true;
        QTest::newRow("a deletion of one deleted there") << true << true;
    }
    void whatWavelogChangedIsNotOverwritten()
    {
        QFETCH(bool, remove);
        QFETCH(bool, gone);
        Run run(m_path, m_now);
        run.start(*m_server);
        const QUuid uid = run.add("K1ABC");
        QTRY_COMPARE(links(), 1);
        const int number = m_server->contacts.firstKey();
        if (gone) {
            m_server->contacts.remove(number);
        } else {
            m_server->contacts[number]["name"] = "Changed there";
        }
        run.apply(remove ? LogAction::Delete : LogAction::Edit, uid,
                  remove ? QMap<QString, QString>() : QMap<QString, QString>{{"QTH", "Boston"}});
        const auto contact = [&run, uid] {
            return run.inLog<std::optional<LogContact>>([uid](LogbookStore& store) { return store.contact(uid); }).value();
        };
        QTRY_COMPARE(queued(), "");
        if (gone) {
            // Of the correction the operator is asked whether it stays here.
            QTRY_COMPARE(one(m_path, "SELECT count(*) FROM questions WHERE kind='gone-from-wavelog'").toInt(), remove ? 0 : 1);
            QCOMPARE(contact().deletedAt.isValid(), remove);
        } else {
            QVERIFY(!contact().deletedAt.isValid());
            QCOMPARE(contact().field("NAME"), "Changed there");
            QCOMPARE(m_server->contacts[number]["name"].toString(), "Changed there");
            QTRY_COMPARE(m_server->contacts[number]["qth"].toString(), remove ? "" : "Boston");
        }
        QCOMPARE(m_server->count("PATCH", "/qso"), remove || gone ? 0 : 1);
        QCOMPARE(m_server->count("DELETE", "/qso"), 0);
        QCOMPARE(m_server->contacts.size(), gone ? 0 : 1);
        run.add("K2ABC"); // It holds up nobody.
        QTRY_COMPARE(m_server->count("POST", "/qso"), 2);
    }

    void aMissingPermissionStopsOnlyWhatNeedsIt_data()
    {
        QTest::addColumn<QString>("scope");
        QTest::addColumn<QString>("name");
        QTest::addColumn<QString>("waits");
        QTest::newRow("read") << "qso:read" << "Read QSOs" << "change,remove";
        QTest::newRow("write") << "qso:write" << "Create and update QSOs" << "change,add";
        QTest::newRow("delete") << "qso:delete" << "Delete QSOs" << "remove";
        QTest::newRow("stations") << "station:read" << "Read your station locations" << "";
        QTest::newRow("radio") << "radio:write" << "Create and update radios" << "";
    }
    void aMissingPermissionStopsOnlyWhatNeedsIt()
    {
        QFETCH(QString, scope);
        QFETCH(QString, name);
        QFETCH(QString, waits);
        QUuid changed, removed;
        {
            Run run(m_path, m_now);
            run.start(*m_server);
            changed = run.add("K1ABC");
            removed = run.add("K2ABC");
            QTRY_COMPARE(links(), 2);
        }
        m_server->keys[kKey].scopes.removeAll(scope);
        Run run(m_path, m_now);
        run.use(*m_server);
        run.apply(LogAction::Edit, changed, {{"NAME", "Ann"}});
        run.apply(LogAction::Delete, removed);
        run.add("K3ABC");
        QTRY_VERIFY(!run.uploads->busy() && run.uploads->problem().contains("lacks a permission: " + name + ". ")
                    && queued() == waits);
        QVERIFY(run.uploads->stopped());
        QCOMPARE(run.ask({{"do", "state"}})["waiting"].toInt(), waits.isEmpty() ? 0 : int(waits.split(',').size()));
        // Once the key has it, everything goes.
        m_server->keys[kKey].scopes.append(scope);
        run.retry();
        QTRY_COMPARE(queued(), "");
        QTRY_VERIFY(run.uploads->status().contains("Up to date"));
        QCOMPARE(m_server->contacts.size(), 2);
        QCOMPARE(m_server->contacts.first()["name"].toString(), "Ann");
    }

    void aPermissionTakenAwayMeanwhile()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        const QUuid uid = run.add("K1ABC");
        QTRY_COMPARE(links(), 1);
        m_server->keys[kKey].scopes.removeAll("qso:delete");
        run.apply(LogAction::Delete, uid);
        QTRY_VERIFY(run.uploads->problem().contains("lacks a permission: Delete QSOs. "));
        run.add("K2ABC");
        QTRY_COMPARE(m_server->contacts.size(), 2);
        QCOMPARE(m_server->count("DELETE", "/qso"), 1);
    }

    void aLostAnswerWaitsForAKeyThatCanRead()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        m_server->keys[kKey].scopes.removeAll("qso:read");
        run.retry();
        QTRY_VERIFY(run.uploads->problem().contains("Read QSOs"));
        m_server->loseVerb = "POST";
        m_server->lose = 1;
        run.add("K1ABC");
        QTRY_VERIFY(run.uploads->problem().contains("does not answer"));
        run.retry();
        run.add("K2ABC");
        QTRY_COMPARE(links(), 1);
        QTRY_VERIFY(!run.uploads->busy() && run.uploads->problem().contains("Read QSOs"));
        QCOMPARE(m_server->contacts.size(), 2);
        QCOMPARE(m_server->count("POST", "/qso"), 2); // K1ABC is not sent again.
        m_server->keys[kKey].scopes.append("qso:read");
        run.retry();
        QTRY_COMPARE(links(), 2);
        QCOMPARE(m_server->contacts.size(), 2);
    }

    void anOlderWavelogStillTakesNewContacts()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        const QUuid uid = run.add("K1ABC");
        QTRY_COMPARE(links(), 1);
        m_server->corrections = false;
        run.apply(LogAction::Edit, uid, {{"NAME", "Ann"}});
        QTRY_VERIFY(run.uploads->problem().contains("older than 3.1.0"));
        run.add("K2ABC");
        QTRY_COMPARE(m_server->contacts.size(), 2);
        QTRY_VERIFY(run.uploads->problem().contains("New contacts still go. 1 contact is waiting. Nothing is lost."));
        QCOMPARE(m_server->count("PATCH", "/qso"), 1);
    }

    void wavelog30HasNoVersion2()
    {
        m_server->version2 = false;
        Run run(m_path, m_now);
        run.use(*m_server);
        run.add("K1ABC");
        QTRY_VERIFY(run.uploads->problem().contains("older than 3.1.0 and cannot use this kind of key"));
        QVERIFY(m_server->contacts.isEmpty());
        // The older kind works there, and is told to be all this Wavelog has.
        run.sync.configure(m_server->address(), "Desk", kOldKey, false);
        run.uploads->signInReplaced();
        run.uploads->enableServiceStation(3);
        QTRY_COMPARE(m_server->contacts.size(), 1);
        run.ask({{"do", "state"}});
        QTRY_VERIFY(run.ask({{"do", "state"}})["note"].toString().contains("older than 3.1.0"));
        for (const auto& request : m_server->requests()) {
            QVERIFY(!request.path.endsWith("/api/version") || !request.body.contains("walrus"));
        }
    }

    void theOldKeyAddsAndTheNewOneWaitsForTheFirstLook()
    {
        Run run(m_path, m_now);
        run.use(*m_server, kOldKey);
        const QUuid old = run.add("K1ABC");
        QTRY_COMPARE(m_server->count("POST", "/api/qso"), 1);
        QTRY_VERIFY(run.uploads->status().contains("Up to date"));
        QCOMPARE(run.ask({{"do", "state"}})["note"].toString(), "This key can only add contacts");
        run.apply(LogAction::Edit, old, {{"NAME", "Ann"}});
        QCOMPARE(queued(), "");
        QCOMPARE(m_server->count("GET", "/v2/qso"), 0);

        const QString before = run.uploads->destination();
        run.uploads->enableServiceStation(3, false);
        run.use(*m_server);
        QCOMPARE(run.uploads->destination(), before);
        run.add("K2ABC");
        QTRY_VERIFY(!run.uploads->busy() && run.uploads->problem().contains("Look at both logs first"));
        QVERIFY(run.uploads->stopped());
        run.add("K3ABC");
        run.retry();
        QTRY_VERIFY(run.uploads->problem().contains("2 contacts are waiting. Nothing is lost."));
        QCOMPARE(m_server->contacts.size(), 1);
        QCOMPARE(m_server->count("POST", "/v2/qso"), 0);
        run.compared();
        QTRY_COMPARE(m_server->contacts.size(), 3);
        QTRY_COMPARE(links(), 2);
    }

    void anotherAccountStartsAgain()
    {
        Run run(m_path, m_now);
        run.start(*m_server);
        run.add("K1ABC");
        QTRY_COMPARE(links(), 1);
        m_server->keys.insert("wl2_other-lantern", {2, {"qso:read", "qso:write", "qso:delete", "station:read", "radio:write"}});
        run.use(*m_server, "wl2_other-lantern", 9);
        run.add("K2ABC");
        QTRY_VERIFY(run.uploads->problem().contains("Look at both logs first"));
        QCOMPARE(m_server->contacts.size(), 1);
        QCOMPARE(links(), 1);
    }

    void aRefusedKeyIsNotTriedAgain()
    {
        m_server->keys.clear();
        Run run(m_path, m_now);
        run.use(*m_server);
        run.add("K1ABC");
        QTRY_VERIFY(run.uploads->problem().contains("Wavelog refused the key"));
        QTRY_VERIFY(!run.uploads->busy());
        const qsizetype asked = m_server->requests().size();
        run.add("K2ABC");
        run.retry();
        QTRY_VERIFY(run.uploads->problem().contains("2 contacts are waiting"));
        QCOMPARE(m_server->requests().size(), asked);
    }

    void aSignInListsTheStationsOfItsAccount()
    {
        Run run(m_path, m_now);
        const QJsonObject tried = run.ask({{"do", "test"}, {"server", m_server->address()}, {"key", kKey}});
        QVERIFY(tried["ok"].toBool());
        QCOMPARE(tried["stations"].toArray().size(), 2);
        QCOMPARE(tried["stations"][0]["name"].toString(), "Place 3 · K1ABC (#3)");
        m_server->keys[kKey].scopes.removeAll("station:read");
        const QJsonObject refused = run.ask({{"do", "test"}, {"server", m_server->address()}, {"key", kKey}});
        QVERIFY(refused["reason"].toString().contains("lacks a permission: Read your station locations."));
        QVERIFY(!QJsonDocument(refused).toJson().contains("walrus"));
    }

    void theRadioGoesAtMostTwiceASecond()
    {
        std::optional<WavelogRadio> radio = WavelogRadio{{14205000, "USB", 'A'}, WavelogSlice{7025000, "CW", 'B'}};
        Run run(m_path, m_now, [&] { return radio; });
        run.sync.configure(m_server->address(), "Desk", kKey, true);
        QTRY_COMPARE(m_server->count("POST", "/v2/radio"), 1);
        QCOMPARE(m_server->bodies("POST", "/v2/radio").first(),
                 (QJsonObject{{"radio", "Desk"}, {"frequency", 14205000}, {"mode", "USB"}}));
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < 1200) {
            ++radio->tx.hz;
            ++radio->rx->hz;
            QTest::qWait(10);
        }
        const int sent = m_server->count("POST", "/v2/radio");
        QVERIFY2(sent >= 2 && sent <= 2 + int(clock.elapsed() / 500), qPrintable(QString::number(sent)));
        QTRY_COMPARE(m_server->bodies("POST", "/v2/radio").last()["frequency"].toInteger(), radio->tx.hz);
        QTRY_VERIFY(run.sync.status().contains("Accepted"));
        // The other slice alone is no news.
        const int before = m_server->count("POST", "/v2/radio");
        ++radio->rx->hz;
        QTest::qWait(650);
        QCOMPARE(m_server->count("POST", "/v2/radio"), before);
        m_server->keys[kKey].scopes.removeAll("radio:write");
        ++radio->tx.hz;
        QTRY_VERIFY(run.sync.status().contains("Create and update radios"));
        QVERIFY(!run.sync.keyIsRefused());
    }
};

QTEST_GUILESS_MAIN(TestWavelogV2)
#include "tst_wavelog_v2.moc"
