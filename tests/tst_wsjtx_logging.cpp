// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of logging contacts from WSJT-X.
#include "MainThreadHold.h"
#include "core/AppSettings.h"
#include "core/WsjtxClient.h"
#include "core/logbook/WsjtxLogging.h"
#include "fakes/FakeLogbookAccess.h"
#include "fakes/WsjtxPackets.h"
#include "gui/logbook/panels/WsjtxPanel.h"
#include "models/SpotModel.h"
#include "models/logbook/LiveSpots.h"
#include "models/logbook/ActivationInProgress.h"
#include "models/logbook/ContactInProgress.h"

#include <QDir>
#include <QLabel>
#include <QLockFile>
#include <QPushButton>
#include <QScrollArea>
#include <QTemporaryDir>
#include <QUdpSocket>
#include <QtTest>

using namespace NereusSDR;
using Hearing = WsjtxLogging::Hearing;
using Test::FakeLogbookAccess;
using Test::WsjtxContact;
using Test::wsjtxAdif;
using Test::wsjtxLogged;

namespace {

QString text(const QWidget& in, const char* name)
{
    const auto* label = in.findChild<QLabel*>(QLatin1String(name));
    return label ? label->text() : QStringLiteral("no such label");
}

} // namespace

class TestWsjtxLogging : public QObject {
    Q_OBJECT
private:
    // One window: its own WSJT-X reader, over a log and a waiting list that
    // others can share.
    struct Window {
        Window(FakeLogbookAccess* log, const QString& path, const WsjtxTimes& times = {60000, 20})
            : logging(&client, [log] { return log; }, path, nullptr, times) {}
        void hear(const QByteArray& packet) { client.processPacketForTest(packet); }
        WsjtxClient client;
        WsjtxLogging logging;
    };
    struct Desk {
        Desk() { log.openLog(dir.filePath("log.sqlite")); }
        QString list() const { return dir.filePath("waiting.json"); }
        QVector<LogContact> contacts()
        {
            QVector<LogContact> out;
            bool done = false;
            log.worker->ask<LogPage>(&log, [](LogbookStore& store) { return store.page(LogFilter(), LogSort(), 0, -1); },
                                     [&](const LogPage& page) { out = page.rows; done = true; });
            if (!QTest::qWaitFor([&done] { return done; })) { qFatal("the log does not answer"); }
            return out;
        }
        QTemporaryDir dir;
        FakeLogbookAccess log;
    };
    static void automatic(bool on) { AppSettings::instance().setValue("WsjtxLogAutomatically", on ? "True" : "False"); }

private slots:
    void init()
    {
        AppSettings::instance().clear();
        automatic(true);
    }

    void savesOneContactFromTwoMessages()
    {
        for (const char* mode : {"FT8", "FT4"}) {
            WsjtxContact sent;
            sent.mode = mode;
            sent.moreAdif = "<CONTEST_ID:7>WW-DIGI ";
            sent.exchangeSent = "FN31";
            const QByteArray five = wsjtxLogged(sent), twelve = wsjtxAdif(sent);
            for (const QList<QByteArray>& packets : {QList<QByteArray>{five, twelve}, {twelve, five}, {five}, {twelve}, {five, five}}) {
                Desk desk;
                Window window(&desk.log, desk.list());
                for (const QByteArray& packet : packets) { window.hear(packet); }
                QTRY_COMPARE(window.logging.logged().size(), 1);
                // The other message can also come late.
                for (const QByteArray& packet : {five, twelve}) { window.hear(packet); }
                QTest::qWait(60);
                const QVector<LogContact> all = desk.contacts();
                QCOMPARE(all.size(), 1);
                QCOMPARE(all.first().uid, WsjtxLogging::identityOf(all.first().entry));
                QCOMPARE(all.first().field("CALL"), "K1ABCD");
                QCOMPARE(all.first().field("MODE"), sent.mode == "FT4" ? "MFSK" : "FT8");
                QCOMPARE(desk.log.applied.size(), 1);
                QCOMPARE(desk.log.applied.first().source, LogSource::Wsjtx);
                QVERIFY(window.logging.held().isEmpty());
                // What only one of them says is kept, in either order.
                if (packets.contains(five) && packets.contains(twelve)) {
                    QCOMPARE(all.first().field("CONTEST_ID"), "WW-DIGI");
                    QCOMPARE(all.first().field("STX_STRING"), "FN31");
                }
            }
        }
    }

    // WSJT-X does not know the station locations of the log. What it does say
    // about the station is believed.
    void stampsWhereTheStationIs()
    {
        Desk desk;
        Window window(&desk.log, desk.list());
        window.logging.setPlace([] {
            return QMap<QString, QString>{{"APP_NEREUS_LOCATION", "cabin"}, {"MY_RIG", "Bench"}, {"BAND", "160m"}};
        });
        const WsjtxContact sent;
        window.hear(wsjtxLogged(sent));
        window.hear(wsjtxAdif(sent));
        QTRY_COMPARE(window.logging.logged().size(), 1);
        const QVector<LogContact> all = desk.contacts();
        QCOMPARE(all.size(), 1);
        QCOMPARE(all.first().field("APP_NEREUS_LOCATION"), "cabin");
        QCOMPARE(all.first().field("MY_RIG"), "Bench");
        QVERIFY(all.first().field("BAND").compare("160m", Qt::CaseInsensitive) != 0);
    }

    void aHeldContactKeepsThePlaceItWasMadeAt()
    {
        automatic(false);
        Desk desk;
        Window window(&desk.log, desk.list());
        QString place = QStringLiteral("cabin");
        window.logging.setPlace([&place] { return QMap<QString, QString>{{"APP_NEREUS_LOCATION", place}, {"MY_RIG", place}}; });
        window.hear(wsjtxLogged({}));
        QTRY_COMPARE(window.logging.held().size(), 1);
        place = QStringLiteral("home"); // Where the operator is when it is logged.
        window.logging.readHeld();      // From the file, as after a restart.
        window.logging.logHeld(window.logging.held().first().uid);
        QTRY_COMPARE(window.logging.logged().size(), 1);
        QCOMPARE(desk.contacts().first().field("APP_NEREUS_LOCATION"), "cabin");
        QCOMPARE(desk.contacts().first().field("MY_RIG"), "cabin");
    }

    void leavesTheContactBeingTypedAlone()
    {
        Desk desk;
        ContactInProgress typed;
        typed.setLogbook(&desk.log);
        typed.setCall("W1QR");
        typed.type("NAME", "Half typed");
        Window window(&desk.log, desk.list());
        window.hear(wsjtxLogged({}));
        QTRY_COMPARE(window.logging.logged().size(), 1);
        QCOMPARE(typed.call(), "W1QR");
        QCOMPARE(typed.value("NAME"), "Half typed");
        QCOMPARE(desk.contacts().size(), 1);
    }

    // At a park, as one logged by hand: its reference and grid, on one that
    // waits too, also when it is logged after the activation.
    void carriesTheParkOfAnActivation()
    {
        Desk desk;
        ContactInProgress contact;
        contact.setLogbook(&desk.log);
        ActivationInProgress* const activation = contact.activation();
        Window window(&desk.log, desk.list());
        window.logging.setPortable([activation](QMap<QString, QString>& fields) { activation->addTo(fields); });
        window.hear(wsjtxLogged({}));
        QTRY_COMPARE(window.logging.logged().size(), 1);
        QString problem = QStringLiteral("not answered");
        const auto done = [&problem](const QString& why) { problem = why; };
        activation->start(Activation::Program::Pota, "US-9004,US-9005", "FN42ab", done);
        QTRY_COMPARE(problem, QString());
        for (const char* call : {"K2ABCD", "K3ABCD"}) {
            if (call == QLatin1String("K3ABCD")) { automatic(false); }
            WsjtxContact sent;
            sent.call = call;
            window.hear(wsjtxLogged(sent));
            window.hear(wsjtxAdif(sent)); // Has a grid of its own for this station.
            QTRY_COMPARE(window.logging.logged().size() + window.logging.held().size(), sent.call == "K2ABCD" ? 2 : 3);
        }
        problem = QStringLiteral("not answered");
        activation->finish(Activation::Program::Pota, done);
        QTRY_COMPARE(problem, QString());
        QCOMPARE(window.logging.held().size(), 1);
        window.logging.readHeld(); // From the file.
        window.logging.logHeld(window.logging.held().first().uid);
        QTRY_COMPARE(window.logging.logged().size(), 3);
        automatic(true);
        WsjtxContact after;
        after.call = "K4ABCD";
        window.hear(wsjtxLogged(after));
        QTRY_COMPARE(window.logging.logged().size(), 4);

        const QVector<LogContact> all = desk.contacts();
        QCOMPARE(all.size(), 4);
        for (const LogContact& one : all) {
            const bool there = one.entry.call == "K2ABCD" || one.entry.call == "K3ABCD";
            QCOMPARE(Activations::ownPlaces(one, Activation::Program::Pota),
                     there ? QStringList({"US-9004", "US-9005"}) : QStringList());
            QCOMPARE(one.field("MY_GRIDSQUARE").toUpper(), there ? "FN42AB" : "EM85");
            QCOMPARE(one.field("STATION_CALLSIGN"), "N0TEST"); // What WSJT-X says stays.
        }
    }

    // Without a grid for the park, neither WSJT-X nor the location says that
    // this is home, in either order of the two messages, logged at once or later.
    void saysNoGridAtAParkWithoutOne()
    {
        struct Case { const char* grid; const char* place; const char* saved; const char* mine; };
        for (const Case& one : {Case{"", "EM85rv", "", "EM85"}, {"", "EM85rv", "", ""}, {"EM85", "EM85rv", "EM85rv", ""},
                                {"FN42", "EM85rv", "FN42", "EM85"}}) {
            for (const bool now : {true, false}) {
                for (const bool fiveFirst : {true, false}) {
                    automatic(now);
                    Desk desk;
                    ContactInProgress contact;
                    contact.setLogbook(&desk.log);
                    ActivationInProgress* const activation = contact.activation();
                    Window window(&desk.log, desk.list());
                    window.logging.setPortable([activation](QMap<QString, QString>& fields) { activation->addTo(fields); });
                    window.logging.setPlace([&one] {
                        return QMap<QString, QString>{{"APP_NEREUS_LOCATION", "home"}, {"MY_GRIDSQUARE", one.place}};
                    });
                    QString problem = QStringLiteral("not answered");
                    activation->start(Activation::Program::Pota, "US-9004", one.grid, [&problem](const QString& why) { problem = why; });
                    QTRY_COMPARE(problem, QString());
                    WsjtxContact sent;
                    sent.myGrid = one.mine;
                    window.hear(fiveFirst ? wsjtxLogged(sent) : wsjtxAdif(sent));
                    window.hear(fiveFirst ? wsjtxAdif(sent) : wsjtxLogged(sent));
                    if (!now) {
                        QTRY_COMPARE(window.logging.held().size(), 1);
                        window.logging.readHeld(); // From the file.
                        window.logging.logHeld(window.logging.held().first().uid);
                    }
                    QTRY_COMPARE(window.logging.logged().size(), 1);
                    const LogContact saved = desk.contacts().first();
                    QCOMPARE(saved.field("MY_GRIDSQUARE").toUpper(), QString(one.saved).toUpper());
                    QCOMPARE(Activations::ownPlaces(saved, Activation::Program::Pota), QStringList{"US-9004"});
                    QCOMPARE(saved.field("APP_NEREUS_LOCATION"), "home");
                    QCOMPARE(saved.field("STATION_CALLSIGN"), "N0TEST");
                }
            }
        }
    }

    void holdsEachOneWhenItIsOff()
    {
        AppSettings::instance().clear(); // Off until it is turned on.
        Desk desk;
        const auto window = std::make_unique<Window>(&desk.log, desk.list());
        QVERIFY(!window->logging.isAutomatic());
        window->hear(wsjtxLogged({}));
        WsjtxContact second;
        second.call = "K2ABCD";
        window->hear(wsjtxAdif(second));
        QTRY_COMPARE(window->logging.held().size(), 2);
        QCOMPARE(window->logging.held().first().entry.call, "K2ABCD");
        QCOMPARE(window->logging.held().first().why, "Automatic logging is off.");
        QVERIFY(desk.contacts().isEmpty());

        // After a restart they are there, whole.
        Window later(&desk.log, desk.list());
        QCOMPARE(later.logging.held().size(), 2);
        const QUuid first = later.logging.held().at(1).uid;
        QCOMPARE(later.logging.held().at(1).entry.toAdifRecord(), window->logging.held().at(1).entry.toAdifRecord());
        later.logging.logHeld(first);
        QVERIFY(later.logging.isSaving(first));
        later.logging.logHeld(first); // Pressed twice.
        QTRY_COMPARE(later.logging.held().size(), 1);
        later.logging.skip(later.logging.held().first().uid);
        QVERIFY(later.logging.held().isEmpty());
        const QVector<LogContact> all = desk.contacts();
        QCOMPARE(all.size(), 1);
        QCOMPARE(all.first().uid, first);
        QCOMPARE(desk.log.applied.size(), 1);
        window->logging.readHeld();
        QVERIFY(window->logging.held().isEmpty());
    }

    void holdsWhatMayBeADuplicate_data()
    {
        QTest::addColumn<QString>("time");
        QTest::addColumn<QString>("band");
        QTest::addColumn<QString>("mode");
        QTest::addColumn<QString>("call");
        QTest::addColumn<bool>("held");
        // The one from WSJT-X began at 18:30:15.
        QTest::newRow("10 minutes before") << "182015" << "20m" << "FT8" << "K1ABCD" << true;
        QTest::newRow("longer before") << "182014" << "20m" << "FT8" << "K1ABCD" << false;
        QTest::newRow("10 minutes after") << "184015" << "20m" << "FT8" << "K1ABCD" << true;
        QTest::newRow("longer after") << "184016" << "20m" << "FT8" << "K1ABCD" << false;
        QTest::newRow("typed as data") << "183100" << "20m" << "DIGU" << "K1ABCD" << true;
        QTest::newRow("another band") << "183100" << "40m" << "FT8" << "K1ABCD" << false;
        QTest::newRow("another mode") << "183100" << "20m" << "CW" << "K1ABCD" << false;
        QTest::newRow("another station") << "183100" << "20m" << "FT8" << "VE3/K1ABCD" << false;
    }
    void holdsWhatMayBeADuplicate()
    {
        QFETCH(QString, time);
        QFETCH(QString, band);
        QFETCH(QString, mode);
        QFETCH(QString, call);
        QFETCH(bool, held);
        Desk desk;
        ChangeSet set;
        set.changes = {{QUuid::createUuid(), LogAction::Add, 0,
                        {{"CALL", call}, {"QSO_DATE", "20261220"}, {"TIME_ON", time}, {"BAND", band}, {"MODE", mode}}}};
        desk.log.apply(set, {});
        Window window(&desk.log, desk.list());
        window.hear(wsjtxLogged({}));
        QTRY_COMPARE(window.logging.held().size() + window.logging.logged().size(), 1);
        QCOMPARE(window.logging.held().size(), held ? 1 : 0);
        if (held) {
            QCOMPARE(window.logging.held().first().why, QString("Already logged at %1:%2 UTC, so it was not logged again.")
                                                            .arg(time.left(2), time.mid(2, 2)));
            window.logging.logHeld(window.logging.held().first().uid);
            QTRY_VERIFY(window.logging.held().isEmpty());
        }
        QCOMPARE(desk.contacts().size(), 2);
    }

    // Two contacts at the same moment are compared with each other too.
    void comparesThoseThatComeTogether()
    {
        Desk desk;
        Window window(&desk.log, desk.list());
        WsjtxContact again;
        again.on = again.on.addSecs(120);
        window.hear(wsjtxLogged({}));
        window.hear(wsjtxLogged(again));
        QTRY_COMPARE(window.logging.held().size(), 1);
        QCOMPARE(desk.contacts().size(), 1);
    }

    void logsOnceInSeveralWindows()
    {
        Desk desk;
        Window one(&desk.log, desk.list()), two(&desk.log, desk.list());
        for (Window* const window : {&one, &two}) { window->hear(wsjtxLogged({})); }
        QTest::qWait(150);
        QTRY_VERIFY(one.logging.logged().size() + two.logging.logged().size() > 0);
        QCOMPARE(desk.contacts().size(), 1);
        QVERIFY(one.logging.held().isEmpty() && two.logging.held().isEmpty());
        // Two computers with a copy each give it the same name.
        Desk other;
        Window three(&other.log, other.list());
        three.hear(wsjtxAdif({}));
        QTRY_COMPARE(three.logging.logged().size(), 1);
        QCOMPARE(other.contacts().first().uid, desk.contacts().first().uid);

        automatic(false);
        WsjtxContact next;
        next.call = "K2ABCD";
        for (Window* const window : {&one, &two}) { window->hear(wsjtxLogged(next)); }
        QTRY_VERIFY(one.logging.held().size() == 1 && two.logging.held().size() == 1);
        Window later(&desk.log, desk.list());
        QCOMPARE(later.logging.held().size(), 1);
    }

    void logsWithoutACore()
    {
        Desk desk;
        desk.log.setState(LogbookAccess::State::NotConnected, "No signal");
        Window window(&desk.log, desk.list());
        window.hear(wsjtxLogged({}));
        QTRY_COMPARE(window.logging.logged().size(), 1);
        QCOMPARE(desk.contacts().size(), 1);
    }

    void keepsWhatCannotBeSaved()
    {
        Desk desk;
        FakeLogbookAccess none;
        {
            Window window(&none, desk.list());
            window.hear(wsjtxLogged({}));
            QTRY_COMPARE(window.logging.held().size(), 1);
            QCOMPARE(window.logging.held().first().why, "There is no logbook here to save it in.");
            none.result = {ApplyResult::Status::Failed, 0, "The disk is full.", {}};
            window.logging.logHeld(window.logging.held().first().uid);
            QCOMPARE(window.logging.held().size(), 1);
            QCOMPARE(window.logging.held().first().why, "The disk is full.");
            QVERIFY(!window.logging.isSaving(window.logging.held().first().uid));
            // Outside the bands it is for the operator to look at.
            WsjtxContact odd;
            odd.call = "K3ABCD";
            odd.hz = 13000000;
            window.hear(wsjtxLogged(odd));
            // Closed before it was dealt with.
        }
        Window window(&desk.log, desk.list());
        QCOMPARE(window.logging.held().size(), 2);
        QCOMPARE(window.logging.held().first().entry.call, "K3ABCD");
        WsjtxContact odd;
        odd.call = "K4ABCD";
        odd.hz = 13000000;
        window.hear(wsjtxLogged(odd));
        QTRY_COMPARE(window.logging.held().size(), 3);
        QCOMPARE(window.logging.held().first().why, "13 MHz is not in an amateur band.");
    }

    void keepsTheListWithinItsLimit()
    {
        automatic(false);
        Desk desk;
        Window window(&desk.log, desk.list(), {60000, 0});
        for (int i = 0; i < WsjtxLogging::kMostHeld + 3; ++i) {
            WsjtxContact sent;
            sent.call = QString("K1%1%2%3").arg(QChar('A' + i / 100)).arg(QChar('A' + i / 10 % 10)).arg(QChar('A' + i % 10));
            window.hear(wsjtxLogged(sent));
            if (i % 50 == 49) { QTRY_COMPARE(window.logging.held().size(), i + 1); }
        }
        QTest::qWait(100);
        QCOMPARE(window.logging.held().size(), WsjtxLogging::kMostHeld);
        QVERIFY(window.logging.notice().startsWith("200 contacts are waiting"));
        window.logging.skip(window.logging.held().first().uid);
        QVERIFY(window.logging.notice().isEmpty());
    }

    void surviveADamagedList()
    {
        automatic(false);
        Desk desk;
        QFile file(desk.list());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("{\"held\":[{\"uid\":3},");
        file.close();
        Window window(&desk.log, desk.list());
        QVERIFY(window.logging.held().isEmpty());
        window.hear(wsjtxLogged({}));
        QTRY_COMPARE(window.logging.held().size(), 1);
        Window later(&desk.log, desk.list());
        QCOMPARE(later.logging.held().size(), 1);
    }

    // Another window, or a program that hangs, has the list. This one neither
    // waits for it nor writes over it.
    void aListInUseIsChangedLater()
    {
        automatic(false);
        Desk desk;
        const auto inFile = [&desk] {
            QFile file(desk.list());
            return file.open(QIODevice::ReadOnly) ? file.readAll().count("\"uid\"") : 0;
        };
        Window first(&desk.log, desk.list());
        first.hear(wsjtxLogged({}));
        QTRY_COMPARE(first.logging.held().size(), 1);
        {
            Window window(&desk.log, desk.list(), {60000, 0});
            QLockFile lock(desk.list() + ".lock");
            QVERIFY(lock.tryLock(0));
            NereusSDR::Test::MainThreadHold hold;
            WsjtxContact second;
            second.call = "K2ABCD";
            window.hear(wsjtxLogged(second));
            QTRY_COMPARE(window.logging.held().size(), 2);
            const double worst = hold.worstMs();
            QVERIFY2(worst < 400, qPrintable(QString::number(worst)));
            QCOMPARE(inFile(), 1);
            window.logging.skip(first.logging.held().first().uid);
            QCOMPARE(window.logging.held().size(), 1);
            QCOMPARE(inFile(), 1);
            // The other one puts one more in meanwhile.
            QFile file(desk.list());
            QVERIFY(file.open(QIODevice::ReadWrite));
            QByteArray json = file.readAll();
            QVERIFY(json.contains("}]"));
            json.replace("}]", "},{\"uid\":\"" + QUuid::createUuid().toByteArray(QUuid::WithoutBraces)
                                   + "\",\"adif\":\"<CALL:6>K5ABCD <QSO_DATE:8>20261222 <TIME_ON:6>120000 <EOR>\",\"why\":\"\"}]");
            QVERIFY(file.seek(0) && file.write(json) == json.size());
            file.close();
            lock.unlock();
            QTRY_COMPARE_WITH_TIMEOUT(window.logging.held().size(), 2, 10000);
        }
        Window later(&desk.log, desk.list());
        QStringList calls;
        for (const auto& one : later.logging.held()) { calls << one.entry.call; }
        calls.sort();
        QCOMPARE(calls, QStringList({"K2ABCD", "K5ABCD"}));
        // Closed while it still waits: the contact is not lost.
        {
            Window window(&desk.log, desk.list(), {60000, 0});
            QLockFile lock(desk.list() + ".lock");
            QVERIFY(lock.tryLock(0));
            WsjtxContact third;
            third.call = "K3ABCD";
            window.hear(wsjtxLogged(third));
            QTRY_COMPARE(window.logging.held().size(), 3);
            lock.unlock();
        }
        QCOMPARE(inFile(), 3);
    }

    void aListThatCannotBeReadIsPutAside()
    {
        automatic(false);
        Desk desk;
        const QByteArray damaged = "{\"held\":[{\"uid\":3},";
        QFile file(desk.list());
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write(damaged) == damaged.size());
        file.close();
        Window window(&desk.log, desk.list());
        window.hear(wsjtxLogged({}));
        QTRY_COMPARE(window.logging.held().size(), 1);
        const QStringList aside = QDir(desk.dir.path()).entryList({"waiting.json.unreadable-*"}, QDir::Files);
        QCOMPARE(aside.size(), 1);
        QFile kept(desk.dir.filePath(aside.first()));
        QVERIFY(kept.open(QIODevice::ReadOnly));
        QCOMPARE(kept.readAll(), damaged);
        QCOMPARE(Window(&desk.log, desk.list()).logging.held().size(), 1);
    }

    void saysWhenItIsSilent()
    {
        Desk desk;
        Window window(&desk.log, desk.list(), {80, 0});
        const WsjtxLogging& logging = window.logging;
        QCOMPARE(logging.hearing(), Hearing::Off);
        quint16 port = 0;
        {
            QUdpSocket free;
            QVERIFY(free.bind(QHostAddress::LocalHost, 0));
            port = free.localPort();
        }
        AppSettings::instance().setValue("WsjtxAddress", "127.0.0.1");
        AppSettings::instance().setValue("WsjtxPort", port);
        window.logging.setListening(true);
        QVERIFY(logging.isListening());
        QCOMPARE(AppSettings::instance().value("WsjtxAutoStart").toString(), "True");
        QTest::qWait(120);
        QCOMPARE(logging.hearing(), Hearing::NotHeardYet);
        QCOMPARE(logging.problem(), ServiceProblem::None);
        QCOMPARE(logging.statusText(), "Nothing heard so far.");
        QCOMPARE(logging.helpText(), QString("In WSJT-X, open Settings, then Reporting. Set UDP Server to 127.0.0.1 "
                                             "and its port number to %1.").arg(port));
        window.hear("not from WSJT-X");
        QCOMPARE(logging.hearing(), Hearing::NotHeardYet);
        window.hear(Test::wsjtxPacket(0));
        QCOMPARE(logging.hearing(), Hearing::Heard);
        QVERIFY(logging.helpText().isEmpty());
        QTRY_COMPARE(logging.hearing(), Hearing::Silent);
        QCOMPARE(logging.problem(), ServiceProblem::NotHeard);
        QVERIFY(logging.statusText().contains("check the UDP server address and port"));
        window.hear(Test::wsjtxPacket(0));
        QCOMPARE(logging.problem(), ServiceProblem::None);
        window.logging.setListening(false);
        QCOMPARE(logging.hearing(), Hearing::Off);
        QCOMPARE(AppSettings::instance().value("WsjtxAutoStart").toString(), "False");
        QCOMPARE(WsjtxTimes().silentMs, 60000);
    }

    void saysWhatWasNew()
    {
        Desk desk;
        Window window(&desk.log, desk.list());
        WsjtxPanel panel(&window.logging, nullptr);
        panel.resize(420, 500);
        panel.show();
        window.hear(wsjtxLogged({}));
        QTRY_COMPARE(window.logging.logged().size(), 1);
        QCOMPARE(window.logging.logged().first().country, "United States");
        QCOMPARE(window.logging.logged().first().first, "country");
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(text(panel, "loggedCountry"), "United States");
        QCOMPARE(text(panel, "loggedTag"), "New country");
        WsjtxContact second;
        second.call = "K2ABCD";
        window.hear(wsjtxLogged(second));
        QTRY_COMPARE(window.logging.logged().size(), 2);
        QCOMPARE(window.logging.logged().first().first, QString());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(panel.findChildren<QLabel*>("loggedTag").size(), 1);
    }

    void listsTheFt8StationsThatAreNeeded()
    {
        Desk desk;
        Window window(&desk.log, desk.list());
        window.hear(wsjtxLogged({})); // K1ABCD on 20 m with FT8.
        QTRY_COMPARE(window.logging.logged().size(), 1);
        SpotModel spots;
        LiveSpots live(&spots, &desk.log);
        const auto spot = [&spots](int index, const char* call, const char* mhz, const char* mode) {
            spots.applySpotStatus(index, {{"callsign", call}, {"rx_freq", mhz}, {"mode", mode}});
        };
        spot(1, "W4QRA", "14.074", "FT8"); // Its country is worked there but not confirmed.
        spot(2, "ZL2QRB", "21.074", "FT8");
        spot(3, "JA9QXD", "14.205", "USB");
        QVector<int> asked;
        QString refusal = "Receiver A is locked.";
        WsjtxPanel panel(&window.logging, nullptr);
        panel.setSpots(&live, [&](int index) {
            asked.append(index);
            return refusal;
        });
        panel.show();
        const auto rows = [&panel] {
            QVector<QPushButton*> out;
            for (QPushButton* const row : panel.findChildren<QPushButton*>("neededStation")) {
                if (row->isVisibleTo(&panel)) { out.append(row); }
            }
            return out;
        };
        QTRY_COMPARE(rows().size(), 2);
        QCOMPARE(rows().first()->accessibleName(), "ZL2QRB, 15m, New Zealand, New country");
        QVERIFY(rows().last()->accessibleName().endsWith("Country not confirmed"));
        QVERIFY(!panel.findChild<QLabel*>("neededNone")->isVisibleTo(&panel));
        for (const QSize size : {panel.usableMinimum(), QSize(450, 700)}) {
            panel.resize(size);
            QCoreApplication::processEvents();
            const auto* const area = panel.findChild<QScrollArea*>();
            QTRY_VERIFY(area->widget()->width() <= area->viewport()->width());
        }
        QVERIFY(asked.isEmpty()); // Nothing is tuned without a press.
        rows().first()->click();
        QCOMPARE(asked, QVector<int>{2});
        QCOMPARE(text(panel, "neededRefused"), refusal);
        refusal.clear();
        rows().first()->click();
        QVERIFY(!panel.findChild<QLabel*>("neededRefused")->isVisibleTo(&panel));
        spots.removeSpot(1);
        spots.removeSpot(2);
        QTRY_COMPARE(rows().size(), 0);
        QCOMPARE(text(panel, "neededNone"), "None right now.");
    }

    void showsItInThePanel()
    {
        AppSettings::instance().clear();
        Desk desk;
        Window window(&desk.log, desk.list());
        WsjtxPanel panel(&window.logging, nullptr);
        panel.resize(panel.usableMinimum());
        panel.show();
        QCOMPARE(panel.title(), "WSJT-X");
        QCOMPARE(text(panel, "wsjtxStatus"), "Not listening for WSJT-X.");
        QCOMPARE(text(panel, "loggedNone"), "None since NereusSDR started.");
        window.hear(wsjtxLogged({}));
        WsjtxContact second;
        second.call = "K2ABCD";
        second.mode = "FT4";
        window.hear(wsjtxLogged(second));
        QTRY_COMPARE(window.logging.held().size(), 2);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(panel.findChildren<QLabel*>("heldCall").size(), 2);
        QCOMPARE(text(panel, "heldCall"), "K2ABCD");
        QCOMPARE(text(panel, "heldWhere"), "20m FT4 18:30");
        QCOMPARE(text(panel, "heldWhy"), "Automatic logging is off.");
        for (const QLabel* const label : panel.findChildren<QLabel*>()) { QCOMPARE(label->textFormat(), Qt::PlainText); }
        auto* const area = panel.findChild<QScrollArea*>();
        QTRY_VERIFY(area->widget()->width() <= area->viewport()->width());

        panel.findChild<QPushButton*>("heldLog")->click();
        QTRY_COMPARE(window.logging.logged().size(), 1);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCOMPARE(text(panel, "loggedCall"), "K2ABCD");
        QCOMPARE(text(panel, "heldCall"), "K1ABCD");
        panel.findChild<QPushButton*>("heldSkip")->click();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(!panel.findChild<QLabel*>("heldCall"));
        QVERIFY(!panel.findChild<QLabel*>("wsjtxHeldTitle")->isVisible());

        auto* const automatically = panel.findChild<QPushButton*>("wsjtxAutomatic");
        QCOMPARE(automatically->text(), "Off");
        automatically->click();
        QVERIFY(window.logging.isAutomatic());
        QCOMPARE(automatically->text(), "On");
    }
};

QTEST_MAIN(TestWsjtxLogging)
#include "tst_wsjtx_logging.moc"
