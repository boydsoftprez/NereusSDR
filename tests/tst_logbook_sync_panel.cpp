// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the logbook's sync, location and backup panels.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/ServiceQueue.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/panels/BackupsPanel.h"
#include "gui/logbook/panels/ContactEntry.h"
#include "gui/logbook/panels/LocationsPanel.h"
#include "gui/logbook/panels/SyncPanel.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/SecondCopy.h"
#include "models/logbook/StationPlaces.h"

#include <QAbstractButton>
#include <QComboBox>
#include <QDir>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using Test::FakeLogbookAccess;

namespace {

constexpr int kWaitMs = 20000;

ContactChange add(const QString& call, const QString& time = "180500", const QMap<QString, QString>& more = {})
{
    QMap<QString, QString> fields{{"CALL", call}, {"QSO_DATE", "20261214"}, {"TIME_ON", time}, {"BAND", "20m"}, {"MODE", "SSB"},
                                  {"RST_SENT", "59"}, {"RST_RCVD", "57"}};
    for (auto it = more.cbegin(); it != more.cend(); ++it) { fields.insert(it.key(), it.value()); }
    return {QUuid::createUuid(), LogAction::Add, 0, fields};
}
ChangeSet setOf(const QVector<ContactChange>& changes, const QString& title, LogSource source = LogSource::Operator,
                const QString& device = "Shack")
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.title = title;
    set.source = source;
    set.device = device;
    set.changes = changes;
    return set;
}

template <class T> QList<T*> shown(const QWidget& in, const char* name)
{
    QList<T*> out = in.findChildren<T*>(QLatin1String(name));
    out.removeIf([](const T* one) { return !one->isVisible(); });
    return out;
}
QStringList texts(const QWidget& in, const char* name)
{
    QStringList out;
    for (const QLabel* const one : shown<QLabel>(in, name)) { out << one->text(); }
    return out;
}
QAbstractButton* button(const QWidget& in, const char* name) { return shown<QAbstractButton>(in, name).value(0); }

// A log with what the panels read and ask.
class Bench {
public:
    Bench()
    {
        log.openLog(folder.filePath("log.sqlite"));
        log.answers = [this](const QJsonObject& asked) {
            if (asked.value("type") == "service" && asked.value("do") == "state") {
                return services.value(asked.value("service").toString()).toObject({{"ok", true}, {"state", "off"}});
            }
            return other ? other(asked) : QJsonObject{{"ok", true}};
        };
    }
    template <class R> R ask(std::function<R(LogbookStore&)> work)
    {
        std::optional<R> out;
        log.worker->ask<R>(&log, std::move(work), [&](const R& result) { out = result; });
        if (!QTest::qWaitFor([&] { return out.has_value(); }, kWaitMs)) { qFatal("The logbook did not answer."); }
        return *out;
    }
    void apply(const ChangeSet& set)
    {
        const auto result = ask<ApplyResult>([set](LogbookStore& store) { return store.apply(set); });
        QCOMPARE(result.reason, QString());
    }
    QUuid question(QuestionKind kind, const QVector<QUuid>& contacts, const QJsonObject& details)
    {
        const QUuid id = QUuid::createUuid();
        ask<bool>([=](LogbookStore& store) {
            return store.saveQuestion({id, kind, contacts, details, QDateTime::currentDateTimeUtc(), {}});
        });
        return id;
    }
    void wavelog(const char* state, const QString& problem = {})
    {
        services.insert("wavelog", QJsonObject{{"ok", true}, {"state", QLatin1String(state)}, {"problem", problem}, {"waiting", 0}});
        log.setState(LogbookAccess::State::Ready, {});
    }

    QTemporaryDir folder;
    FakeLogbookAccess log;
    QJsonObject services;
    std::function<QJsonObject(const QJsonObject&)> other;
};

std::unique_ptr<SyncPanel> open(Bench& bench)
{
    auto panel = std::make_unique<SyncPanel>(&bench.log, nullptr);
    panel->resize(900, 640);
    panel->show();
    return panel;
}

} // namespace

class TestLogbookSyncPanel : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }

    // What, who, when and from where, and an Undo that says what it does.
    void showsTheHistory()
    {
        Bench bench;
        const ContactChange first = add("W1AW");
        const ContactChange file = add("K9ABC", "181000");
        bench.apply(setOf({first}, "Logged W1AW"));
        bench.apply(setOf({file}, "Imported 1 contact", LogSource::Import, "Laptop"));
        const ChangeSet edit = setOf({{first.uid, LogAction::Edit, 1, {{"NAME", "Alma"}}}}, "Edited W1AW");
        bench.apply(edit);
        bench.apply(setOf({{first.uid, LogAction::Edit, 2, {{"NAME", "Bo"}}}}, "Corrected W1AW in Wavelog", LogSource::Wavelog, ""));
        bench.apply(setOf({add("N0CALL", "190000")}, "Added N0CALL from Wavelog", LogSource::Wavelog, ""));
        const auto panel = open(bench);
        QTRY_COMPARE(shown<QWidget>(*panel, "change").size(), 5);
        QCOMPARE(texts(*panel, "changeWhat"),
                 QStringList({"Added N0CALL from Wavelog", "Corrected W1AW in Wavelog", "Edited W1AW", "Imported 1 contact", "Logged W1AW"}));
        QCOMPARE(texts(*panel, "changeWhere"),
                 QStringList({"This computer, from Wavelog", "This computer, from Wavelog", "Shack", "Laptop, from a file", "Shack"}));
        QVERIFY(QRegularExpression("^\\d{4}-\\d\\d-\\d\\d \\d\\d:\\d\\d$").match(texts(*panel, "changeWhen").first()).hasMatch());
        const QStringList notes = texts(*panel, "changeNote");
        QCOMPARE(notes.at(0), "Undo puts your log back as it was. Nothing is sent to Wavelog.");
        QCOMPARE(notes.at(1), "Undo puts your value back and sends it to Wavelog.");
        // A later change to the same contact stands in the way, and it says so.
        const QList<QAbstractButton*> undo = shown<QAbstractButton>(*panel, "changeUndo");
        QVERIFY(undo.at(1)->isEnabled());
        QVERIFY(!undo.at(2)->isEnabled());
        const QString blocked = bench.ask<QString>([](LogbookStore& store) { return store.groups(2, 1).first().cannotUndo; });
        QVERIFY(!blocked.isEmpty());
        QCOMPARE(notes.at(2), blocked);
        undo.at(1)->click();
        QTRY_COMPARE(texts(*panel, "changeNote").value(2), "Undone");
        QCOMPARE(bench.ask<QString>([uid = first.uid](LogbookStore& store) { return store.contact(uid)->entry.name; }), "Alma");
    }

    void picksOneValueOnEachLine()
    {
        Bench bench;
        const ContactChange one = add("W1AW");
        bench.apply(setOf({one}, "Logged W1AW"));
        bench.wavelog("ok");
        const QUuid id = bench.question(QuestionKind::BothChanged, {one.uid},
            {{"account", "x"}, {"call", "W1AW"}, {"state", "s1"},
             {"lines", QJsonArray{QJsonObject{{"field", "RST_RCVD"}, {"ours", "57"}, {"theirs", "55"}},
                                  QJsonObject{{"field", "COMMENT"}, {"ours", ""}, {"theirs", "Beam & loop"}}}}});
        const auto panel = open(bench);
        QTRY_COMPARE(shown<QWidget>(*panel, "question").size(), 1);
        QCOMPARE(texts(*panel, "questionTitle"), QStringList("W1AW was changed here and in Wavelog"));
        QCOMPARE(texts(*panel, "questionField"), QStringList({"Received", "Comment"})); // Only those that differ.
        QCOMPARE(button(*panel, "pick_COMMENT_ours")->text(), "Nothing");
        QCOMPARE(button(*panel, "pick_COMMENT_theirs")->text(), "Beam && loop");
        QCOMPARE(texts(*panel, "tileBig").first(), "1");
        QVERIFY(!button(*panel, "questionSave")->isEnabled());
        QCOMPARE(texts(*panel, "questionLeft"), QStringList("2 lines left to pick"));
        button(*panel, "useOurs")->click();
        button(*panel, "pick_COMMENT_theirs")->click();
        QVERIFY(button(*panel, "questionSave")->isEnabled());
        bench.log.asked.clear();
        bench.other = [](const QJsonObject&) { return QJsonObject{{"ok", false}, {"reason", "The contact was changed meanwhile."}}; };
        button(*panel, "questionSave")->click();
        QCOMPARE(bench.log.asked.first(),
                 QJsonObject({{"type", "answer"}, {"question", id.toString(QUuid::WithoutBraces)}, {"choice", "merge"}, {"state", "s1"},
                              {"fields", QJsonObject{{"RST_RCVD", "ours"}, {"COMMENT", "theirs"}}}}));
        QCOMPARE(texts(*panel, "questionProblem"), QStringList("The contact was changed meanwhile."));
        QVERIFY(button(*panel, "questionSave")->isEnabled()); // What was picked stays picked.
    }

    void cannotAnswerWithoutWavelogOrTheCore()
    {
        Bench bench;
        const ContactChange one = add("W1AW");
        const ContactChange two = add("W1AW", "180700");
        bench.apply(setOf({one, two}, "Logged"));
        bench.question(QuestionKind::GoneFromWavelog, {one.uid}, {{"account", "x"}, {"call", "W1AW"}, {"count", 1}});
        bench.question(QuestionKind::SameContact, {one.uid, two.uid}, {{"call", "W1AW"}});
        const auto panel = open(bench);
        const auto enabled = [&panel](const char* name) { return button(*panel, name)->isEnabled(); };
        QTRY_COMPARE(shown<QWidget>(*panel, "question").size(), 2);
        for (const ServiceProblem problem : {ServiceProblem::KeyRefused, ServiceProblem::NoAnswer, ServiceProblem::KeyLacksPermission}) {
            const QString words = problemText("wavelog", problem, 0, problem == ServiceProblem::KeyLacksPermission ? "Read QSOs" : "");
            bench.wavelog("broken", words);
            QVERIFY(!enabled("putBack"));
            QVERIFY(!enabled("deleteHere"));
            QVERIFY(texts(*panel, "questionProblem").value(0).endsWith(words));
            QVERIFY(enabled("keepOne")); // That is about this log alone.
        }
        // Neither of these keeps Wavelog from being asked.
        for (const QString& words : {QString("2 rejected by Wavelog. Saved locally."),
                                     problemText("wavelog", ServiceProblem::KeyLacksPermission, 0, "Read station locations")}) {
            bench.wavelog("broken", words);
            QVERIFY(enabled("putBack"));
        }
        bench.wavelog("off");
        QVERIFY(!enabled("putBack"));
        bench.log.setState(LogbookAccess::State::NotConnected, "Connect to the Core to do this.");
        for (const char* name : {"putBack", "deleteHere", "keepOne", "keepBoth"}) { QVERIFY(!enabled(name)); }
        QCOMPARE(texts(*panel, "questionProblem"), QStringList(2, "You can answer once the Core is connected."));
    }

    void asksEachKindInItsWords()
    {
        Bench bench;
        bench.wavelog("ok");
        QVector<ContactChange> many;
        for (int i = 0; i < 30; ++i) { many << add(QStringLiteral("K%1ABC").arg(i), QStringLiteral("18%1%2").arg(i, 2, 10, QChar('0')).arg("00")); }
        bench.apply(setOf(many, "Logged"));
        QVector<QUuid> all;
        for (const ContactChange& one : many) { all << one.uid; }
        const auto panel = open(bench);
        QUuid id;
        const auto only = [&](QuestionKind kind, const QVector<QUuid>& contacts, const QJsonObject& details) {
            id = bench.question(kind, contacts, details);
            emit bench.log.changed();
            QTRY_COMPARE(shown<QWidget>(*panel, "question").size(), 1);
        };
        // Answered on another device: gone from here, and nothing is said.
        const auto elsewhere = [&](const QUuid& id, QuestionKind kind, const QVector<QUuid>& contacts) {
            bench.ask<bool>([=](LogbookStore& store) { return store.saveQuestion({id, kind, contacts, {}, QDateTime::currentDateTimeUtc(), "putBack"}); });
            emit bench.log.changed();
            QTRY_COMPARE(shown<QWidget>(*panel, "question").size(), 0);
            QVERIFY(!panel->findChild<QWidget*>("syncSaid")->isVisible());
        };
        only(QuestionKind::GoneFromWavelog, {all.first()}, {{"account", "x"}, {"call", "K0ABC"}, {"count", 1}});
        QCOMPARE(texts(*panel, "questionTitle"), QStringList("K0ABC was deleted in Wavelog"));
        QCOMPARE(button(*panel, "putBack")->text(), "Keep, and put back in Wavelog");
        QCOMPARE(button(*panel, "deleteHere")->text(), "Delete here too");
        elsewhere(id, QuestionKind::GoneFromWavelog, {all.first()});

        only(QuestionKind::GoneFromWavelog, all, {{"account", "x"}, {"count", 30}, {"checkFirst", true}, {"calls", QJsonArray{"K0ABC", "K1ABC"}}});
        QCOMPARE(texts(*panel, "questionTitle"), QStringList("30 contacts are gone from Wavelog"));
        QVERIFY(texts(*panel, "questionWords").first().contains("Among them: K0ABC, K1ABC."));
        QCOMPARE(button(*panel, "deleteHere")->text(), "Delete 30 contacts here too");
        QSignalSpy wanted(panel.get(), &LogbookPanel::contactsWanted);
        button(*panel, "questionShow")->click();
        QCOMPARE(wanted.takeFirst().first().value<LogFilter>().contacts, all);
        elsewhere(id, QuestionKind::GoneFromWavelog, all);

        only(QuestionKind::GoneFromWavelog, all, {{"account", "x"}, {"count", 30}, {"checkFirst", true}, {"refilled", true}});
        QCOMPARE(texts(*panel, "questionTitle"), QStringList("Wavelog may have been replaced or filled again"));
        QVERIFY(!button(*panel, "putBack"));
        QVERIFY(!button(*panel, "deleteHere"));
        // The state while it waits for this answer does not stand in its way.
        bench.wavelog("broken", "Wavelog may have been replaced or filled again. Answer the question about it. Nothing is sent until then.");
        QVERIFY(button(*panel, "firstLook")->isEnabled());
        QSignalSpy compare(panel.get(), &SyncPanel::compareWanted);
        bench.log.asked.clear();
        button(*panel, "firstLook")->click();
        QCOMPARE(bench.log.asked.first().value("choice").toString(), "firstLook");
        QCOMPARE(compare.size(), 1); // Setup's first look shows the counts.
        elsewhere(id, QuestionKind::GoneFromWavelog, all);

        // Many corrections at once are one yes.
        only(QuestionKind::GoneFromWavelog, all, {{"account", "x"}, {"count", 30}, {"checkFirst", true}, {"refilled", true}, {"corrected", true}});
        QCOMPARE(texts(*panel, "questionTitle"), QStringList("30 contacts are different in Wavelog now"));
        QVERIFY(button(*panel, "firstLook"));
        QVERIFY(!button(*panel, "deleteHere"));
        bench.log.asked.clear();
        button(*panel, "useWavelog")->click();
        QCOMPARE(bench.log.asked.first().value("choice").toString(), "useWavelog");
        QCOMPARE(compare.size(), 1);
        elsewhere(id, QuestionKind::GoneFromWavelog, all);

        only(QuestionKind::SameContact, {all.at(0), all.at(1)}, {{"call", "K0ABC"}});
        QCOMPARE(texts(*panel, "questionTitle"), QStringList("Is this the same contact?"));
        QVERIFY(texts(*panel, "questionContact1").first().contains("2026-12-14 18:00"));
        QVERIFY(texts(*panel, "questionContact2").first().contains("K1ABC"));
        QCOMPARE(button(*panel, "keepOne")->text(), "Yes, keep one");
        QCOMPARE(button(*panel, "keepBoth")->text(), "No, keep both");
    }

    void showsTheServices()
    {
        Bench bench;
        bench.services.insert("eqsl", QJsonObject{{"ok", true}, {"state", "waiting"}, {"problem", ""}, {"waiting", 12}, {"confirmed", 3},
            {"refused", QJsonArray{QJsonObject{{"uid", QUuid::createUuid().toString()}, {"call", "W1AW"}, {"reason", "Bad record."}}}}});
        bench.services.insert("lotw", QJsonObject{{"ok", true}, {"state", "ok"}, {"problem", ""}, {"waiting", 2}, {"since", "2026-01-01"},
                                                  {"confirmationsAt", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}});
        bench.services.insert("qrzLogbook", QJsonObject{{"ok", true}, {"state", "ok"}, {"problem", ""}, {"waiting", 0}, {"confirmed", 5}});
        bench.wavelog("ok");
        const auto panel = open(bench);
        const QStringList big = texts(*panel, "tileBig");
        QCOMPARE(big, QStringList({"✓", "2", "✓", "12"}));
        QCOMPARE(button(*panel, "lotwSend")->text(), "Send 2");
        QVERIFY(texts(*panel, "tileDim").join(' ').contains("Confirmations checked"));
        for (const auto& [name, what] : {std::pair{"lotwSend", "retry"}, {"lotwCheck", "since"}, {"qrzLogbookCheck", "checkConfirmations"}}) {
            QVERIFY(button(*panel, name)->isEnabled());
            bench.log.asked.clear();
            button(*panel, name)->click();
            QCOMPARE(bench.log.asked.first().value("do").toString(), what);
        }
        QVERIFY(!button(*panel, "qrzLogbookSend")->isEnabled());
        QCOMPARE(button(*panel, "eqslSend")->text(), "Send 12");
        QVERIFY(texts(*panel, "refusedWords").first().startsWith("eQSL did not take 1 contact."));
        bench.services.insert("lotw", QJsonObject{{"ok", true}, {"state", "off"}, {"problem", ""}, {"waiting", 0}});
        const auto unset = open(bench);
        QSignalSpy setUp(unset.get(), &SyncPanel::fixRequested);
        QCOMPARE(button(*unset, "fix_lotw")->text(), "Set up…");
        button(*unset, "fix_lotw")->click();
        QCOMPARE(setUp.takeFirst().first().toString(), "lotw");
        bench.other = [](const QJsonObject&) { return QJsonObject{{"ok", true}, {"added", 2}, {"corrected", 0}, {"questions", 1}}; };
        button(*panel, "wavelogCheck")->click();
        QVERIFY(texts(*panel, "tileDim").first().contains("2 added, 1 to ask you about."));
        bench.log.setState(LogbookAccess::State::NotConnected, "Connect to the Core to do this.");
        QVERIFY(!button(*panel, "wavelogCheck")->isEnabled());
        QVERIFY(texts(*panel, "tileDim").first().contains("Connect to the Core to do this."));
    }

    // The three counts and some of each stand there before Restore does.
    void looksBeforeItRestores()
    {
        Bench bench;
        const QJsonObject backup{{"id", "b1"}, {"at", "2026-12-20T07:00:00Z"}, {"why", "Nightly"}, {"contacts", 40}};
        bool compared = false;
        bench.other = [&](const QJsonObject& asked) {
            const QString action = asked.value("action").toString();
            if (action == "list") { return QJsonObject{{"ok", true}, {"backups", QJsonArray{backup}}}; }
            if (action == "preview") {
                return !compared ? QJsonObject()
                                 : QJsonObject{{"ok", true}, {"bringsBack", 1}, {"movesToDeleted", 2}, {"changes", 0}, {"leftOut", 0},
                                               {"sampleWords", QJsonArray{"W1AW, 2026-03-14, 20m SSB", "K9ABC", "N0CALL"}}};
            }
            return QJsonObject{{"ok", true}, {"groupId", asked.value("opId")}};
        };
        SecondCopy second(&bench.log);
        BackupsPanel panel(&bench.log, &second, nullptr);
        panel.resize(560, 500);
        panel.show();
        QTRY_COMPARE(texts(panel, "backupWhy"), QStringList("Nightly"));
        QVERIFY(!button(panel, "backupRestore"));
        button(panel, "backupLookAt")->click();
        QTRY_COMPARE(shown<QWidget>(panel, "backupLook").size(), 1);
        QVERIFY(!button(panel, "backupRestore"));
        compared = true;
        QTRY_VERIFY(button(panel, "backupLookAt"));
        button(panel, "backupLookAt")->click();
        QTRY_VERIFY(shown<QWidget>(panel, "backupLook").isEmpty() && button(panel, "backupLookAt"));
        button(panel, "backupLookAt")->click();
        QTRY_VERIFY(button(panel, "backupRestore"));
        QCOMPARE(texts(panel, "lookBack"), QStringList("• bring back 1 contact"));
        QCOMPARE(texts(panel, "lookAway"), QStringList("• move 2 contacts to Deleted"));
        QCOMPARE(texts(panel, "lookChanged"), QStringList("• undo edits to 0 contacts"));
        QCOMPARE(texts(panel, "lookSamples"), QStringList({"    W1AW, 2026-03-14, 20m SSB", "    K9ABC; N0CALL"}));
        bench.log.asked.clear();
        button(panel, "backupRestore")->click();
        QTRY_VERIFY(!bench.log.asked.isEmpty());
        QCOMPARE(bench.log.asked.first().value("action").toString(), "restore");
        QCOMPARE(bench.log.asked.first().value("id").toString(), "b1");
    }

    // Restoring a large log takes the Core longer than this waits.
    void aRestoreThatIsStillGoingOnIsNotCalledFailed()
    {
        Bench bench;
        const QString late = "The Core has not answered so far. It may still be working on it.";
        QJsonObject restored;
        bench.other = [&](const QJsonObject& asked) {
            const QString action = asked.value("action").toString();
            if (action == "list") {
                return QJsonObject{{"ok", true}, {"backups", QJsonArray{QJsonObject{
                    {"id", "b1"}, {"at", "2026-12-20T07:00:00Z"}, {"why", "Nightly"}, {"contacts", 40}}}}};
            }
            if (action == "preview") { return QJsonObject{{"ok", true}, {"bringsBack", 1}, {"movesToDeleted", 0}, {"changes", 0}}; }
            restored = asked;
            return QJsonObject{{"ok", false}, {"unanswered", true}, {"reason", late}};
        };
        BackupsPanel panel(&bench.log, nullptr, nullptr);
        panel.resize(560, 500);
        panel.show();
        QTRY_VERIFY(button(panel, "backupLookAt"));
        button(panel, "backupLookAt")->click();
        QTRY_VERIFY(button(panel, "backupRestore"));
        button(panel, "backupRestore")->click();
        QTRY_VERIFY(!restored.isEmpty());
        QTRY_COMPARE(texts(panel, "backupsSaidWords"), QStringList(late));
        const auto restores = [&bench] {
            return std::count_if(bench.log.asked.cbegin(), bench.log.asked.cend(), [](const QJsonObject& one) { return one.value("action") == "restore"; });
        };
        QCOMPARE(restores(), 1);
        bench.apply(setOf({add("W9QRA")}, "Logged"));
        QTest::qWait(100);
        QCOMPARE(texts(panel, "backupsSaidWords"), QStringList(late));
        // It was done after all, and this copy of the log hears of it.
        ChangeSet set = setOf({add("W1QRA")}, "Restored", LogSource::Backup);
        set.opId = QUuid(restored.value("opId").toString());
        bench.apply(set);
        QTRY_COMPARE(texts(panel, "backupsSaidWords"), QStringList("The log is as it was on 2026-12-20 07:00 UTC."));
        QCOMPARE(restores(), 1);
        QVERIFY(button(panel, "backupsSaidUndo"));
        button(panel, "backupsSaidUndo")->click();
        QTRY_COMPARE(bench.log.undone, QList<QUuid>{set.opId});
    }

    // An older Core does not know the request.
    void saysWhenTheCoreCannotSaveABackup()
    {
        Bench bench;
        bench.other = [](const QJsonObject& asked) {
            const QString action = asked.value("action").toString();
            if (action == "list") {
                return QJsonObject{{"ok", true}, {"backups", QJsonArray{QJsonObject{
                    {"id", "b1"}, {"at", "2026-12-20T07:00:00Z"}, {"why", "Nightly"}, {"contacts", 40}}}}};
            }
            if (action == "preview") { return QJsonObject{{"ok", true}, {"bringsBack", 0}, {"movesToDeleted", 0}, {"changes", 0}}; }
            return QJsonObject{{"ok", false}, {"unknown", true}, {"reason", "This logbook does not know that request."}};
        };
        bool chosen = false;
        BackupsPanel panel(&bench.log, nullptr, nullptr, {}, [&chosen](QWidget*, const QString&) {
            chosen = true;
            return QString();
        });
        panel.resize(560, 500);
        panel.show();
        QTRY_VERIFY(button(panel, "backupLookAt"));
        button(panel, "backupLookAt")->click();
        QTRY_VERIFY(button(panel, "backupRestore"));
        QVERIFY(!button(panel, "backupRestore")->isEnabled()); // It is the same as the log.
        QVERIFY(button(panel, "backupSave")->isEnabled());
        button(panel, "backupSave")->click();
        QTRY_COMPARE(texts(panel, "lookCannotSave"), QStringList("This Core needs an update to save a backup as ADIF."));
        QVERIFY(button(panel, "backupSave") && !button(panel, "backupSave")->isEnabled());
        QVERIFY(!chosen);
    }

    void offersABackupForALogThatIsGone()
    {
        Bench bench;
        bench.other = [](const QJsonObject& asked) {
            return asked.value("action") != "list" ? QJsonObject{{"ok", true}}
                : QJsonObject{{"ok", true}, {"replace", true}, {"missing", true},
                              {"backups", QJsonArray{QJsonObject{{"id", "b1"}, {"at", "2026-12-20T07:00:00Z"}, {"why", "Nightly"}, {"contacts", 40}}}}};
        };
        SecondCopy second(&bench.log);
        BackupsPanel panel(&bench.log, &second, nullptr);
        panel.resize(560, 500);
        panel.show();
        QVERIFY(button(panel, "startNew"));
        QVERIFY(!button(panel, "backupNow")->isEnabled());
        QTRY_VERIFY(button(panel, "backupLookAt"));
        button(panel, "backupLookAt")->click();
        QTRY_VERIFY(button(panel, "backupUse"));
        QCOMPARE(texts(panel, "lookTitle"), QStringList("This backup has 40 contacts. It takes the place of the log."));
        bench.log.asked.clear();
        button(panel, "backupUse")->click();
        QTRY_VERIFY(!bench.log.asked.isEmpty());
        QCOMPARE(bench.log.asked.first(), QJsonObject({{"type", "backup"}, {"action", "useInstead"}, {"id", "b1"}}));
    }

    void keepsASecondCopy()
    {
        Bench bench;
        bench.apply(setOf({add("W1AW"), add("K9ABC", "181000")}, "Logged"));
        QTemporaryDir folder;
        SecondCopy second(&bench.log);
        QString chosen;
        BackupsPanel panel(&bench.log, &second, nullptr, [&chosen](QWidget*) { return chosen; });
        panel.resize(560, 500);
        panel.show();
        button(panel, "secondOn")->click(); // No folder was chosen.
        QVERIFY(!second.isOn());
        QCOMPARE(button(panel, "secondOn")->text(), "Off");
        chosen = folder.path();
        button(panel, "secondOn")->click();
        QTRY_VERIFY(!second.file().isEmpty());
        const QString first = second.file();
        QVERIFY(first.endsWith("-asked-2.sqlite"));
        QCOMPARE(LogbookSchema::soundCopy(first), std::optional<qint64>(2));
        // The next backup of the Core takes its place. Another file stays.
        QFile mine(folder.filePath("mine.txt"));
        QVERIFY(mine.open(QIODevice::WriteOnly));
        bench.apply(setOf({add("N0CALL", "182000")}, "Logged"));
        bench.log.setDocument({{"backup", QJsonObject{{"last", "2026-12-23T08:00:00Z"}}}});
        QTRY_VERIFY(second.file().endsWith("-asked-3.sqlite"));
        QCOMPARE(QDir(folder.path()).entryList(QDir::Files).size(), 2);
        bench.log.setDocument({{"backup", QJsonObject{{"last", "2026-12-23T08:00:00Z"}}}, {"waiting", 1}});
        QVERIFY(!second.isWriting());
        // A folder that is gone, as a disk that is not there.
        second.set(true, folder.filePath("not there"));
        QTRY_VERIFY(!second.problem().isEmpty());
        QVERIFY(QFile::exists(second.file()));
        button(panel, "secondOn")->click();
        QVERIFY(!second.isOn());
    }

    // An emptied or another log does not cost the last good copy.
    void aSecondCopyOutlivesTheLog()
    {
        Bench bench;
        QVector<ContactChange> log;
        for (int i = 0; i < 40; ++i) { log.append(add(QStringLiteral("K%1ABC").arg(i))); }
        bench.apply(setOf(log, "Logged"));
        QTemporaryDir folder;
        SecondCopy second(&bench.log);
        second.set(true, folder.path());
        QTRY_VERIFY(second.file().endsWith("-asked-40.sqlite"));
        const QString full = second.file();
        const auto backUp = [&bench](const QString& at) { bench.log.setDocument({{"backup", QJsonObject{{"last", at}}}}); };
        // Most of it went to Deleted.
        QVector<ContactChange> away;
        for (int i = 0; i < 35; ++i) { away.append({log.at(i).uid, LogAction::Delete, 1, {}}); }
        bench.apply(setOf(away, "Deleted"));
        backUp("2026-12-23T08:00:00Z");
        QTRY_VERIFY(second.file().endsWith("-asked-5.sqlite"));
        QCOMPARE(LogbookSchema::soundCopy(full), std::optional<qint64>(40));
        const QString few = second.file();
        // Another log took its place, with as many contacts.
        QTemporaryDir other;
        bench.log.openLog(other.filePath("other.sqlite"));
        QVector<ContactChange> strangers;
        for (int i = 0; i < 6; ++i) { strangers.append(add(QStringLiteral("N%1XYZ").arg(i))); }
        bench.apply(setOf(strangers, "Logged"));
        backUp("2026-12-24T08:00:00Z");
        QTRY_VERIFY(second.file().endsWith("-asked-6.sqlite"));
        QCOMPARE(LogbookSchema::soundCopy(few), std::optional<qint64>(5));
        QCOMPARE(QDir(folder.path()).entryList({"*.sqlite"}, QDir::Files).size(), 3);
    }

    // An import changes the log many times a second, and each comparison reads
    // all of it.
    void looksAgainOnceTheLogIsQuiet()
    {
        Bench bench;
        int comparisons = 0;
        bench.other = [&comparisons](const QJsonObject& asked) {
            if (asked.value("action").toString() == "preview") { ++comparisons; }
            return asked.value("action").toString() == "list"
                ? QJsonObject{{"ok", true}, {"backups", QJsonArray{QJsonObject{
                      {"id", "b1"}, {"at", "2026-12-20T07:00:00Z"}, {"why", "Nightly"}, {"contacts", 40}}}}}
                : QJsonObject{{"ok", true}, {"bringsBack", comparisons}, {"movesToDeleted", 0}, {"changes", 0}};
        };
        BackupsPanel panel(&bench.log, nullptr, nullptr);
        panel.resize(560, 500);
        panel.show();
        QTRY_VERIFY(button(panel, "backupLookAt"));
        button(panel, "backupLookAt")->click();
        QTRY_VERIFY(button(panel, "backupRestore"));
        const int before = comparisons;
        for (int i = 0; i < 50; ++i) {
            emit bench.log.changed();
            QTest::qWait(5);
        }
        QVERIFY2(comparisons <= before + 1, qPrintable(QString::number(comparisons)));
        QTRY_COMPARE(texts(panel, "lookBack"), QStringList(QStringLiteral("• bring back %1 contacts").arg(before + 1)));
        QCOMPARE(comparisons, before + 1);
    }

    void logsFromAPlace()
    {
        Bench bench;
        QJsonArray rows;
        bench.other = [&](const QJsonObject& asked) {
            if (asked.value("action") == "save") { rows.append(asked.value("location")); }
            return QJsonObject{{"ok", true}, {"locations", rows}};
        };
        StationPlaces places(&bench.log);
        ContactInProgress contact(nullptr);
        contact.setLogbook(&bench.log);
        contact.setStationPlaces(&places);
        ContactEntry form(&contact, "Log contact", nullptr);
        form.show();
        auto* const list = form.findChild<QComboBox*>("locationPicker");
        QVERIFY(list->isVisible());
        QVERIFY(!list->isEnabled());
        QCOMPARE(list->placeholderText(), "No locations saved");
        LocationsPanel panel(&bench.log, &places, nullptr);
        panel.resize(520, 500);
        panel.show();

        button(panel, "locationAdd")->click();
        auto* editor = panel.findChild<LocationEditor*>();
        const auto type = [&editor](const char* name, const QString& text) { editor->findChild<QLineEdit*>(QLatin1String(name))->setText(text); };
        const auto wrong = [&editor](const char* name) { return editor->findChild<QLabel*>(QLatin1String(name))->text(); };
        type("location_name", "");
        button(*editor, "locationSave")->click();
        QCOMPARE(wrong("locationProblem_name"), "Give it a name.");
        type("location_name", "Home");
        type("location_callsign", "");
        button(*editor, "locationSave")->click();
        QCOMPARE(wrong("locationProblem_callsign"), "Enter your callsign.");
        type("location_callsign", "w1abc");
        type("location_grid", "Boston");
        button(*editor, "locationSave")->click();
        QCOMPARE(wrong("locationProblem_grid"), "Enter a grid like EM85 or EM85RV.");
        QCOMPARE(rows.size(), 0);
        type("location_grid", "FN42aa");
        type("location_watts", "100");
        button(*editor, "locationSave")->click();
        QCOMPARE(rows.size(), 1);
        // The only one is the one in use, and what is logged carries it.
        QCOMPARE(places.current().value("callsign").toString(), "W1ABC");
        QCOMPARE(list->currentText(), "Home · FN42AA");
        QTRY_COMPARE(texts(panel, "locationInUse"), QStringList("Logging from here"));
        rows.append(QJsonObject{{"id", "cabin"}, {"name", "Cabin"}, {"callsign", "W1ABC"}, {"grid", "FN54"}, {"contacts", 7}});
        places.refresh();
        QCOMPARE(list->count(), 2);
        list->setCurrentIndex(list->findData("cabin"));
        emit list->activated(list->currentIndex());
        QCOMPARE(places.inUse(), "cabin");
        QTRY_COMPARE(bench.ask<int>([](LogbookStore& store) { return int(store.locations().size()); }), 2);
        contact.setCall("K9ABC");
        contact.type("BAND", "20m");
        contact.type("MODE", "SSB");
        contact.log();
        QTRY_COMPARE(bench.log.applied.size(), 1);
        const QMap<QString, QString> fields = bench.log.applied.first().changes.first().fields;
        QCOMPARE(fields.value(QString::fromLatin1(ContactFields::kLocation)), "cabin");
        QCOMPARE(fields.value("MY_GRIDSQUARE"), "FN54");

        // One with contacts, or in use, stays, and says why.
        QTRY_COMPARE(shown<QAbstractButton>(panel, "locationEdit").size(), 2);
        const QList<QAbstractButton*> edits = shown<QAbstractButton>(panel, "locationEdit");
        edits.last()->click();
        editor = panel.findChildren<LocationEditor*>().last();
        QVERIFY(!button(*editor, "locationRemove")->isEnabled());
        QCOMPARE(editor->findChild<QLabel*>("locationStays")->text(), "You are logging from here");
        editor->reject();
        // Contacts chosen in the log go to a place, with its grid.
        const QAbstractButton* move = button(panel, "locationMove");
        QVERIFY(!move->isEnabled());
        const QUuid uid = bench.ask<QUuid>([](LogbookStore& store) { return store.page({}, {}, 0, 1).rows.first().uid; });
        panel.showChosen({uid});
        QTRY_VERIFY(button(panel, "locationMove"));
        button(panel, "locationMove")->click();
        QTRY_COMPARE(bench.ask<QString>([uid](LogbookStore& store) { return store.contact(uid)->field("MY_GRIDSQUARE"); }).toUpper(), "FN42AA");
        places.remove("cabin", [](const QString&) {});
    }
};

QTEST_MAIN(TestLogbookSyncPanel)
#include "tst_logbook_sync_panel.moc"
