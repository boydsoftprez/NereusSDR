// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of parks and summits.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/Activations.h"
#include "core/wavelog/WavelogSync.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/panels/ParksPanel.h"
#include "models/SpotModel.h"
#include "models/logbook/ActivationInProgress.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LiveSpots.h"

#include <QAbstractButton>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QScopeGuard>
#include <QSemaphore>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeLogbookAccess;
using Program = Activation::Program;

namespace {

QDateTime utc(const char* text) { return QDateTime::fromString(QLatin1String(text), Qt::ISODate); }

ContactChange made(const QString& call, const char* at, const QString& band, const QString& mode,
                   const QMap<QString, QString>& more = {})
{
    const QDateTime when = utc(at);
    QMap<QString, QString> fields{{"CALL", call}, {"QSO_DATE", when.toString("yyyyMMdd")}, {"TIME_ON", when.toString("HHmmss")},
                                  {"BAND", band}, {"MODE", mode}};
    fields.insert(more);
    return {QUuid::createUuid(), LogAction::Add, 0, fields};
}

} // namespace

class TestActivations : public QObject {
    Q_OBJECT
private:
    struct Book {
        QTemporaryDir dir;
        LogbookStore store;
        Book() { store.open(dir.filePath("log.sqlite")); }
        QUuid add(const ContactChange& contact)
        {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.changes = {contact};
            const ApplyResult result = store.apply(set);
            if (result.status != ApplyResult::Status::Applied) { qWarning() << result.reason; }
            return contact.uid;
        }
    };
    struct Desk {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        SpotModel spots;
        QDateTime now{utc("2026-12-20T13:05:00Z")};
        ContactInProgress contact{nullptr, [this] { return now; }};
        std::unique_ptr<LiveSpots> live;
        std::unique_ptr<ParksPanel> panel;
        QVector<int> gone;
        Desk()
        {
            AppSettings::instance().setValue("User/Callsign", "W1QRA");
            AppSettings::instance().setValue("Logbook/Parks/Show", "POTA");
            log.openLog(dir.filePath("log.sqlite"));
            contact.setLogbook(&log);
            contact.setRadio(RadioNow::from(WavelogRadio{{14250000, "USB", 'A'}, std::nullopt}));
            live = std::make_unique<LiveSpots>(&spots, &log, nullptr, [this] { return now; });
            panel = std::make_unique<ParksPanel>(live.get(), &contact, [this](int index) {
                gone.append(index);
                return QStringLiteral("Unlock the slice to tune.");
            }, nullptr);
            panel->resize(460, 700);
            panel->show();
        }
        QString words(const char* name) const
        {
            const auto* label = panel->findChild<QLabel*>(QLatin1String(name));
            return label && label->isVisibleTo(panel.get()) ? label->text() : QString();
        }
        QPushButton* button(const char* name) const { return panel->findChild<QPushButton*>(QLatin1String(name)); }
        QLineEdit* field(const char* name) const { return panel->findChild<QLineEdit*>(QLatin1String(name)); }
        void activate(const QString& place, const QString& grid = {})
        {
            field("ownPlace")->setText(place);
            field("ownGrid")->setText(grid);
            button("activate")->click();
        }
        void work(const QString& call)
        {
            contact.setCall(call);
            contact.log();
        }
    };

private slots:
    void readsReferences()
    {
        QCOMPARE(Activations::reference(Program::Pota, " us-0001 , us-0002;us-0001 "), "US-0001,US-0002");
        QCOMPARE(Activations::reference(Program::Pota, "US-1"), "");
        QCOMPARE(Activations::reference(Program::Pota, "US-0001 and more"), "");
        QCOMPARE(Activations::reference(Program::Sota, "w4c/tt-903"), "W4C/TT-903");
        QCOMPARE(Activations::reference(Program::Sota, "W4C/TT-903 W4C/TT-904"), "");
        QCOMPARE(Activations::placesIn("US-0001@US-MI, US-0002,US-0001"), QStringList({"US-0001", "US-0002"}));
        const Activation one{"x", Program::Sota, "W4C/TT-903", utc("2026-12-20T13:05:00Z"), {}, "EM85aa"};
        QCOMPARE(one.toJson(), (QJsonObject{{"id", "x"}, {"program", "SOTA"}, {"reference", "W4C/TT-903"},
                                            {"startUtc", "2026-12-20T13:05:00Z"}, {"endUtc", ""}, {"grid", "EM85aa"}}));
        QCOMPARE(Activation::fromJson(one.toJson()), one);
        QVERIFY(!Activation::fromJson({{"id", "x"}, {"program", "WWFF"}, {"reference", "A"}, {"startUtc", "2026-12-20T13:05:00Z"}}));
    }

    void countsAPark()
    {
        Book book;
        const QMap<QString, QString> here{{"MY_POTA_REF", "US-9004"}};
        const QMap<QString, QString> toPark{{"MY_SIG", "POTA"}, {"MY_SIG_INFO", "US-9004"}, {"POTA_REF", "US-9010"}};
        Activation activation{"a", Program::Pota, "US-9004", utc("2026-12-20T13:05:00Z"), {}, {}};
        QVERIFY(ActivationBook::save(book.store, activation));
        book.add(made("K4QSH", "2026-12-19T23:59:59Z", "20m", "SSB", here)); // The day before.
        book.add(made("K4QSH", "2026-12-20T13:06:00Z", "20m", "SSB", here));
        book.add(made("K4QSH", "2026-12-20T13:16:00Z", "20m", "SSB", {{"MY_POTA_REF", "US-9004"}, {"SUBMODE", "USB"}})); // Again.
        book.add(made("K4QSH", "2026-12-20T13:26:00Z", "40m", "SSB", here));                          // Another band.
        book.add(made("K4QSH", "2026-12-20T13:36:00Z", "20m", "CW", here));                           // Another mode.
        book.add(made("K4QSH", "2026-12-20T13:46:00Z", "20m", "SSB", toPark));                        // From another park.
        book.add(made("N5QTO", "2026-12-20T13:56:00Z", "20m", "SSB"));                                // Not from here.
        const auto day = [&](const char* now, const QDate& date) {
            return Activations::progress(book.store, activation, utc(now)).on(date);
        };
        const QDate first(2026, 12, 20);
        QCOMPARE(day("2026-12-20T14:00:00Z", first), (ActivationProgress::Day{first, 4, 1}));
        for (int i = 0; i < 5; ++i) {
            book.add(made(QString("W%1QRA").arg(i + 1), "2026-12-20T15:00:00Z", "20m", "CW", here));
        }
        QVERIFY(!Activations::progress(book.store, activation, utc("2026-12-20T16:00:00Z")).isComplete(first)); // 9.
        const QUuid tenth = book.add(made("W9QSJ", "2026-12-20T23:59:59Z", "20m", "CW", here));
        QVERIFY(Activations::progress(book.store, activation, utc("2026-12-20T23:59:59Z")).isComplete(first));
        // After 00:00 UTC it goes on with a count of its own.
        book.add(made("W9QSJ", "2026-12-21T00:00:00Z", "20m", "CW", here));
        const ActivationProgress both = Activations::progress(book.store, activation, utc("2026-12-21T00:05:00Z"));
        QCOMPARE(both.days.size(), 2);
        QCOMPARE(both.on(QDate(2026, 12, 21)).counted, 1);
        QVERIFY(both.isComplete(first) && !both.isComplete(QDate(2026, 12, 21)));
        QCOMPARE(both.bothPlaces, 1);
        QCOMPARE(both.contacts, 12);
        // One in Deleted does not count.
        ChangeSet gone;
        gone.opId = QUuid::createUuid();
        gone.changes = {{tenth, LogAction::Delete, 1, {}}};
        QCOMPARE(book.store.apply(gone).status, ApplyResult::Status::Applied);
        QCOMPARE(day("2026-12-21T00:05:00Z", first).counted, 9);
        // By its identity, once it has ended.
        activation.endUtc = utc("2026-12-21T00:10:00Z");
        QVERIFY(ActivationBook::save(book.store, activation));
        QCOMPARE(Activations::progress(book.store, "a").contacts, 11);
        QVERIFY(!Activations::progress(book.store, "none").problem.isEmpty());
    }

    void countsTwoParksAndLongLogs()
    {
        Book book;
        const Activation activation{"a", Program::Pota, "US-9004,US-9005", utc("2026-12-20T13:05:00Z"), {}, {}};
        for (int i = 0; i < 70; ++i) { // More than are read at a time.
            book.add(made(QString("W%1QRA").arg(i), "2026-12-20T15:00:00Z", "20m", "CW", {{"MY_POTA_REF", "US-9005, US-9004"}}));
        }
        book.add(made("K4QSH", "2026-12-20T15:00:00Z", "20m", "CW", {{"MY_POTA_REF", "US-9004"}})); // One park only.
        const ActivationProgress got = Activations::progress(book.store, activation, utc("2026-12-20T16:00:00Z"));
        QCOMPARE(got.contacts, 71);
        QCOMPARE(got.on(QDate(2026, 12, 20)).counted, 70);
    }

    void countsASummit()
    {
        Book book;
        const QMap<QString, QString> here{{"MY_SOTA_REF", "W4C/TT-903"}};
        const Activation activation{"s", Program::Sota, "W4C/TT-903", utc("2026-12-20T13:05:00Z"), {}, {}};
        book.add(made("K4QSH", "2026-12-20T13:06:00Z", "20m", "SSB", here));
        book.add(made("K4QSH/P", "2026-12-20T13:26:00Z", "40m", "CW", here)); // The same station.
        book.add(made("N5QTO", "2026-12-20T13:36:00Z", "20m", "CW", here));
        book.add(made("W6QUV", "2026-12-20T13:46:00Z", "20m", "CW", {{"MY_SOTA_REF", "W4C/TT-903"}, {"SOTA_REF", "W6/QR-001"}}));
        const QDate day(2026, 12, 20);
        QCOMPARE(Activations::progress(book.store, activation, utc("2026-12-20T14:00:00Z")).on(day).counted, 3);
        book.add(made("W9QSJ", "2026-12-20T13:56:00Z", "20m", "CW", here));
        const ActivationProgress got = Activations::progress(book.store, activation, utc("2026-12-20T14:00:00Z"));
        QVERIFY(got.isComplete(day));
        QCOMPARE(got.bothPlaces, 1);
    }

    // The list, by hand: US-9010 in contacts 1, 2 and 5, NZ-9001 in 3 and 5, US-9011 in 6.
    void huntedCounts()
    {
        Book book;
        book.add(made("K4QSH", "2026-01-01T10:00:00Z", "20m", "SSB", {{"POTA_REF", "US-9010"}}));
        book.add(made("K4QSH", "2026-01-02T10:00:00Z", "40m", "SSB", {{"SIG", "POTA"}, {"SIG_INFO", "US-9010"}}));
        book.add(made("ZL2QRI", "2026-01-03T10:00:00Z", "20m", "CW", {{"POTA_REF", "NZ-9001"}}));
        book.add(made("N5QTO", "2026-01-04T10:00:00Z", "20m", "CW", {{"SIG", "WWFF"}, {"SIG_INFO", "KFF-9909"}}));
        book.add(made("W6QUV", "2026-01-05T10:00:00Z", "20m", "CW", {{"POTA_REF", "US-9010,NZ-9001"}, {"MY_POTA_REF", "US-9004"}}));
        book.add(made("W9QSJ", "2026-01-06T10:00:00Z", "20m", "CW", {{"POTA_REF", "US-9011@US-IL"}}));
        book.add(made("W9QSJ", "2026-01-07T10:00:00Z", "20m", "CW", {{"SOTA_REF", "W9/QR-001"}}));
        const HuntedPlaces parks = Activations::hunted(book.store, Program::Pota);
        QCOMPARE(parks.contactsWith, (QMap<QString, int>{{"NZ-9001", 2}, {"US-9010", 3}, {"US-9011", 1}}));
        QCOMPARE(parks.contacts, 5);
        QCOMPARE(parks.bothPlaces, 1);
        const HuntedPlaces summits = Activations::hunted(book.store, Program::Sota);
        QCOMPARE(summits.contactsWith, (QMap<QString, int>{{"W9/QR-001", 1}}));
    }

    void logsFromAPark()
    {
        Desk desk;
        desk.activate("nowhere");
        QTRY_VERIFY(desk.words("parksSaid").contains("US-0001"));
        desk.activate("us-9004, us-9005", "em85AA");
        QTRY_COMPARE(desk.words("activationPlace"), "US-9004, US-9005");
        QCOMPARE(desk.words("activationCount"), "0 / 10");
        QVERIFY(!desk.button("exportActivation")->isEnabled());
        QVERIFY(desk.words("activationReasons").contains("once a contact is logged"));
        QVERIFY(desk.words("activationWarning").isEmpty());

        // Park to park, typed here. Half a reference is not logged.
        QTest::keyClicks(desk.field("theirPlace"), "us-901");
        QCOMPARE(desk.contact.value("POTA_REF"), "");
        QVERIFY(desk.words("theirPlaceWords").contains("Not a park reference"));
        QTest::keyClicks(desk.field("theirPlace"), "0");
        QCOMPARE(desk.contact.value("POTA_REF"), "US-9010");
        desk.work("K4QSH");
        QTRY_COMPARE(desk.words("activationCount"), "1 / 10");
        QCOMPARE(desk.field("theirPlace")->text(), "");
        const QMap<QString, QString> fields = desk.log.applied.last().changes.first().fields;
        QCOMPARE(fields.value("MY_POTA_REF"), "US-9004,US-9005");
        QCOMPARE(fields.value("POTA_REF"), "US-9010");
        QCOMPARE(fields.value("MY_GRIDSQUARE"), "EM85aa");
        QCOMPARE(fields.value("STATION_CALLSIGN"), "W1QRA");
        QVERIFY(!fields.contains("MY_SOTA_REF"));
        QVERIFY(desk.words("activationSince").contains("Park to park: 1."));
        QVERIFY(!desk.words("activationSince").contains("No grid"));

        // One file for each park, and none over another without asking.
        QTemporaryDir out;
        QStringList asked;
        desk.panel->setAsking([&] { return out.path(); }, [&asked](const QString& name) {
            asked << name;
            return false;
        });
        desk.button("exportActivation")->click();
        QTRY_VERIFY(desk.words("parksSaid").contains("Saved "));
        const QStringList files{"W1QRA@US-9004-20261220.adi", "W1QRA@US-9005-20261220.adi"};
        QCOMPARE(QDir(out.path()).entryList(QDir::Files, QDir::Name), files);
        QTRY_VERIFY(desk.button("exportActivation")->isEnabled());
        desk.button("exportActivation")->click();
        QTRY_COMPARE(asked, files);
        QTRY_COMPARE(desk.words("parksSaid"), "Nothing was saved.");

        // Another computer's start of the same log has it still.
        ContactInProgress again(nullptr, [&desk] { return desk.now; });
        again.setLogbook(&desk.log);
        QTRY_VERIFY(again.activation()->isRunning(Program::Pota));

        desk.button("finishActivation")->click();
        QTRY_VERIFY(desk.words("lastActivation").contains("US-9004,US-9005 finished on"));
        QVERIFY(desk.button("exportLastActivation")->isEnabled());
        desk.work("N5QTO");
        QTRY_COMPARE(desk.log.applied.size(), 2);
        QVERIFY(!desk.log.applied.last().changes.first().fields.contains("MY_POTA_REF"));
    }

    // A reading of the log that began before START knows of no activation. It
    // must not end the one that was started, not even for a moment.
    void anOlderReadingDoesNotEndIt()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QSemaphore slow;
        const auto letGo = qScopeGuard([&slow] { slow.release(); });
        log.worker->ask<bool>(&log, [&slow](LogbookStore&) { return slow.tryAcquire(1, 60000); }, [](bool) {});
        ContactInProgress contact;
        contact.setLogbook(&log); // Its reading waits, and START comes after it.
        ActivationInProgress* const activation = contact.activation();
        bool started = false, ended = false;
        activation->start(Program::Pota, "US-0001", {}, [&started](const QString& why) { started = why.isEmpty(); });
        int changes = 0;
        connect(activation, &ActivationInProgress::changed, this, [&] {
            ++changes;
            ended = ended || !activation->isRunning(Program::Pota);
        });
        slow.release();
        QTRY_VERIFY(started);
        QTRY_VERIFY(changes >= 2); // Started, and read again.
        QVERIFY(!ended);
        QCOMPARE(activation->fields().value("MY_POTA_REF"), "US-0001");
    }

    void saysWhenTheDayEnds()
    {
        Desk desk;
        desk.now = utc("2026-12-20T22:58:00Z");
        desk.activate("US-9004");
        QTRY_COMPARE(desk.words("activationPlace"), "US-9004");
        QVERIFY(desk.words("activationSince").contains("No grid is saved."));
        desk.work("K4QSH");
        QTRY_COMPARE(desk.words("activationCount"), "1 / 10");
        QCOMPARE(desk.words("activationWarning"), "");
        const auto tick = [&desk](const char* now) {
            desk.now = utc(now);
            emit desk.log.changed(); // As the timer does, without the wait.
        };
        tick("2026-12-20T23:00:00Z");
        QTRY_VERIFY(desk.words("activationWarning").contains("ends in 60 minutes"));
        tick("2026-12-20T23:59:30Z");
        QTRY_VERIFY(desk.words("activationWarning").contains("ends in 1 minute."));
        tick("2026-12-21T00:00:00Z");
        QTRY_COMPARE(desk.words("activationCount"), "0 / 10");
        QVERIFY(desk.words("activationWarning").contains("A new UTC day has begun"));
        QVERIFY(desk.words("activationWarning").contains("1 contact, not complete."));
        desk.work("K4QSH"); // Counts again.
        QTRY_COMPARE(desk.words("activationCount"), "1 / 10");
        QVERIFY(desk.contact.activation()->isRunning(Program::Pota));
    }

    void spotsAndSpotMyself()
    {
        Desk desk;
        desk.log.worker->ask<bool>(&desk.log, [](LogbookStore& store) {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.changes = {made("K4QSH", "2026-01-01T10:00:00Z", "20m", "SSB", {{"POTA_REF", "US-9010"}})};
            return store.apply(set).status == ApplyResult::Status::Applied;
        }, {});
        int index = 0;
        for (const char* comment : {"US-9010", "US-9011 cq", "W9/QR-001", "nothing"}) {
            ++index;
            desk.spots.applySpotStatus(index, {{"callsign", QString("W%1QSJ").arg(index)}, {"rx_freq", "14.205000"}, {"mode", "USB"},
                {"source", "Cluster"}, {"comment", comment},
                {"timestamp", QString::number(desk.now.addSecs(-60 * index).toSecsSinceEpoch())}});
        }
        const auto rows = [&desk] {
            QStringList out;
            for (const auto* row : desk.panel->findChildren<QAbstractButton*>("parkSpot")) {
                if (row->isVisibleTo(desk.panel.get())) { out << row->text(); }
            }
            return out;
        };
        QTRY_COMPARE(rows(), QStringList({"W1QSJ at US-9010, 14.2050 USB. Hunted 1×.", "W2QSJ at US-9011, 14.2050 USB. New park."}));
        desk.panel->findChildren<QAbstractButton*>("parkSpot").last()->click();
        QCOMPARE(desk.gone, QVector<int>{2});
        QCOMPARE(desk.words("parksSaid"), "Unlock the slice to tune.");

        // The hunted places need somewhere to be shown.
        const auto chip = [&desk] { return desk.panel->findChild<QPushButton*>("huntedPlace"); };
        QTRY_VERIFY(chip());
        QVERIFY(!chip()->isEnabled());
        QVERIFY(desk.words("mostHuntedWords").contains("no Log panel"));
        QString wanted;
        connect(desk.panel.get(), &LogbookPanel::contactsWanted, this, [&wanted](const LogFilter& filter) { wanted = filter.park; });
        emit desk.contact.activation()->changed();
        QVERIFY(chip()->isEnabled());
        chip()->click();
        QCOMPARE(wanted, "US-9010");

        desk.button("showSummits")->click();
        QTRY_COMPARE(rows(), QStringList({"W3QSJ at W9/QR-001, 14.2050 USB. New summit."}));
        QVERIFY(!desk.button("exportChaser")->isEnabled());
        desk.activate("W4C/TT-903");
        QTRY_COMPARE(desk.words("activationCount"), "0 / 4");
        QVERIFY(!desk.button("spotMyself")->isEnabled());
        QStringList spotted;
        desk.panel->setSpotting([&spotted](const QString& call, const QString& reference) { spotted = {call, reference}; });
        desk.button("spotMyself")->click();
        QCOMPARE(spotted, QStringList({"W1QRA", "W4C/TT-903"}));
        QVERIFY(desk.log.asked.isEmpty() || desk.log.asked.last().value("type") != "spot");
        AppSettings::instance().setValue("User/Callsign", "");
        emit desk.contact.activation()->changed();
        QVERIFY(!desk.button("spotMyself")->isEnabled());
        QVERIFY(desk.words("activationReasons").contains("enter your callsign"));
    }

    void withoutALog()
    {
        SpotModel spots;
        ContactInProgress contact;
        LiveSpots live(&spots, nullptr);
        ParksPanel panel(&live, &contact, {}, nullptr);
        QVERIFY(!panel.findChild<QPushButton*>("activate")->isEnabled());
        QCOMPARE(panel.findChild<QLabel*>("lastActivation")->text(), "Pair with the Core to use its logbook.");
    }
};

QTEST_MAIN(TestActivations)
#include "tst_activations.moc"
