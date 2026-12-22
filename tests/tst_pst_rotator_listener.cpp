// no-port-check: NereusSDR-original test.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// tests/tst_pst_rotator_listener.cpp  (NereusSDR)
// =================================================================
//
// Rotor other-programs plan Task 1: other programs on this computer
// (GridTracker, loggers) turn the rotor by sending PstRotator commands to
// the window. The parser, what each command asks of the rotor, the status
// line, a real UDP datagram on 127.0.0.1, a port already in use, and the
// saved settings. Every socket uses a port picked at run time, never
// 12000, so the tests do not clash with a GridTracker set up on the same
// computer. No real rotor turns.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-05  J.J. Boyd / KG4VCF  Created (rotor other-programs plan,
//                                    Task 1). AI-assisted via Anthropic
//                                    Claude Code (Opus 5.5).
//   2026-12-05  J.J. Boyd / KG4VCF  Final review I1, M6: a port another
//                                    program holds on 0.0.0.0 (a copy of
//                                    this test run as a second process)
//                                    shows as in use; an elevation sent
//                                    alone reads as elevation. AI-assisted
//                                    via Anthropic Claude Code (Opus 5.5).
//   2026-12-06  J.J. Boyd / KG4VCF  PR 846 review fixes: a remote Core's
//                                    later refusal shows on the status line,
//                                    and a port in use is tried again until
//                                    it frees. AI-assisted via Anthropic
//                                    Claude Code (Opus 5.5).
// =================================================================

#include <QtTest/QtTest>

#include <QCoreApplication>
#include <QHostAddress>
#include <QLoggingCategory>
#include <QProcess>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QUdpSocket>

#include "core/AppSettings.h"
#include "models/PstRotatorListener.h"
#include "models/RotorCommandSink.h"
#include "models/RotorModel.h"

#include <cstring>
#include <memory>
#include <iostream>
#include <string>

using namespace NereusSDR;
using RotorLink::RotorModel;

namespace {

const QString kNotConnected = QStringLiteral("The rotor is not connected.");

class FakeSink final : public RotorCommandSink {
public:
    struct Target {
        double az;
        double el;
    };
    QList<Target> targets;
    int stops{0};
    QString refuse;  // non-empty: every command is refused with this
    quint32 commandId{0};  // what lastRotorCommandId() answers (a remote Core's id)

    bool rotorControlAvailable(QString*) const override { return true; }
    bool requestRotorTarget(double az, double el, QString* reason) override
    {
        if (!refuse.isEmpty()) {
            *reason = refuse;
            return false;
        }
        targets.append({az, el});
        return true;
    }
    bool requestStopRotor(QString* reason) override
    {
        if (!refuse.isEmpty()) {
            *reason = refuse;
            return false;
        }
        ++stops;
        return true;
    }
    bool requestTurnRotorToCall(const QString&, bool, QString*) override { return false; }
    bool requestNudgeRotor(Nudge, bool, QString*) override { return false; }
    bool requestConfigureRotor(const Setup&, QString*) override { return false; }
    bool requestRotorPresets(const QString&, QString*) override { return false; }
    quint32 lastRotorCommandId() const override { return commandId; }
};

// A UDP port on 127.0.0.1 that nothing holds right now.
quint16 freePort()
{
    QUdpSocket probe;
    if (!probe.bind(QHostAddress(QHostAddress::LocalHost), 0,
                    QAbstractSocket::DontShareAddress)) {
        return 0;
    }
    return probe.localPort();
}

// The second process: hold 0.0.0.0:<port> the way a program that does not
// ask for an exclusive port does (Qt's default, which shares on Windows),
// say "ready", and keep it until the test closes our input.
constexpr const char* kHoldAnyArg = "--hold-udp-any";

int holdAnyIPv4(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const quint16 port = static_cast<quint16>(QString::fromLocal8Bit(argv[2]).toUInt());
    QUdpSocket holder;
    if (port == 0 || !holder.bind(QHostAddress(QHostAddress::AnyIPv4), port,
                                  QAbstractSocket::DefaultForPlatform)) {
        std::cout << "failed" << std::endl;
        return 1;
    }
    std::cout << "ready" << std::endl;
    std::string line;
    while (std::getline(std::cin, line)) {
    }
    return 0;
}

RotorModel::State azElRotor(double azimuth, RotorModel::Motion motion, double target)
{
    RotorModel::State s;
    s.connectionPhase = TunerModel::ConnectionPhase::Connected;
    s.driver = RotorModel::Driver::Gs232b;
    s.axes = RotorModel::Axes::AzimuthElevation;
    s.azimuthDeg = azimuth;
    s.motion = motion;
    s.targetAzimuthDeg = target;
    return s;
}

} // namespace

class TstPstRotatorListener : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // The ignored-datagram notes are for a live window's debug log.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.rotor.pst.debug=false"));
    }
    void init() { AppSettings::instance().clear(); }

    void parsesTheThreeCommands()
    {
        PstRotatorListener::Command c;
        QVERIFY(PstRotatorListener::parse("<PST><AZIMUTH>273</AZIMUTH></PST>", &c));
        QCOMPARE(c.azimuthDeg, 273.0);
        QCOMPARE(c.elevationDeg, -1.0);
        QVERIFY(!c.stop);

        QVERIFY(PstRotatorListener::parse("<PST><AZIMUTH>45.6</AZIMUTH></PST>", &c));
        QCOMPARE(c.azimuthDeg, 45.6);

        c = {};
        QVERIFY(PstRotatorListener::parse("  <PST><STOP>1</STOP></PST>\r\n", &c));
        QVERIFY(c.stop);

        c = {};
        QVERIFY(PstRotatorListener::parse(
            "<PST><AZIMUTH>120</AZIMUTH><ELEVATION>30</ELEVATION></PST>", &c));
        QCOMPARE(c.azimuthDeg, 120.0);
        QCOMPARE(c.elevationDeg, 30.0);

        c = {};
        QVERIFY(PstRotatorListener::parse("<PST><ELEVATION>15</ELEVATION></PST>", &c));
        QCOMPARE(c.azimuthDeg, -1.0);
        QCOMPARE(c.elevationDeg, 15.0);
    }

    void rejectsAnythingElse()
    {
        PstRotatorListener::Command c;
        QVERIFY(!PstRotatorListener::parse("<PST></PST>", &c));
        QVERIFY(!PstRotatorListener::parse("AZ:273", &c));
        QVERIFY(!PstRotatorListener::parse("<PST><AZIMUTH>x</AZIMUTH></PST>", &c));
        QVERIFY(!PstRotatorListener::parse(QByteArray(), &c));
        // Tags are case-sensitive, as sent.
        QVERIFY(!PstRotatorListener::parse("<pst><azimuth>273</azimuth></pst>", &c));
        QVERIFY(!PstRotatorListener::parse("<PST><STOP>0</STOP></PST>", &c));
        QVERIFY(!PstRotatorListener::parse("<PST><AZIMUTH>273</AZIMUTH>junk</PST>", &c));
    }

    void azimuthTurnsTheRotor()
    {
        FakeSink sink;
        PstRotatorListener listener(&sink, nullptr);
        listener.handleDatagram("<PST><AZIMUTH>273</AZIMUTH></PST>");
        QCOMPARE(sink.targets.size(), 1);
        QCOMPARE(sink.targets[0].az, 273.0);
        QCOMPARE(sink.targets[0].el, -1.0);

        // Reduced into 0 to 360.
        listener.handleDatagram("<PST><AZIMUTH>370</AZIMUTH></PST>");
        listener.handleDatagram("<PST><AZIMUTH>-90</AZIMUTH></PST>");
        QCOMPARE(sink.targets.size(), 3);
        QCOMPARE(sink.targets[1].az, 10.0);
        QCOMPARE(sink.targets[2].az, 270.0);

        listener.handleDatagram("<PST><STOP>1</STOP></PST>");
        QCOMPARE(sink.stops, 1);

        // Nothing else reaches the rotor.
        listener.handleDatagram("AZ:273");
        QCOMPARE(sink.targets.size(), 3);
        QCOMPARE(sink.stops, 1);
    }

    void elevationAloneNeedsAnAzElRotor()
    {
        FakeSink sink;
        RotorModel rotor;
        PstRotatorListener listener(&sink, &rotor);
        // An azimuth-only rotor (the default) ignores it.
        listener.handleDatagram("<PST><ELEVATION>30</ELEVATION></PST>");
        QVERIFY(sink.targets.isEmpty());
        // So does a window with no rotor object.
        PstRotatorListener bare(&sink, nullptr);
        bare.handleDatagram("<PST><ELEVATION>30</ELEVATION></PST>");
        QVERIFY(sink.targets.isEmpty());

        // An az/el rotor standing still keeps its azimuth.
        rotor.setState(azElRotor(100.0, RotorModel::Motion::Stopped, 100.0));
        listener.handleDatagram("<PST><ELEVATION>30</ELEVATION></PST>");
        QCOMPARE(sink.targets.size(), 1);
        QCOMPARE(sink.targets[0].az, 100.0);
        QCOMPARE(sink.targets[0].el, 30.0);

        // One that is turning keeps where it is turning to.
        rotor.setState(azElRotor(100.0, RotorModel::Motion::Turning, 200.0));
        listener.handleDatagram("<PST><ELEVATION>45</ELEVATION></PST>");
        QCOMPARE(sink.targets.size(), 2);
        QCOMPARE(sink.targets[1].az, 200.0);
        QCOMPARE(sink.targets[1].el, 45.0);

        // Both in one datagram carries both.
        listener.handleDatagram("<PST><AZIMUTH>120</AZIMUTH><ELEVATION>10</ELEVATION></PST>");
        QCOMPARE(sink.targets.size(), 3);
        QCOMPARE(sink.targets[2].az, 120.0);
        QCOMPARE(sink.targets[2].el, 10.0);
    }

    void offByDefault()
    {
        FakeSink sink;
        PstRotatorListener listener(&sink, nullptr);
        listener.loadSettings();
        QVERIFY(!listener.enabled());
        QCOMPARE(listener.port(), quint16{PstRotatorListener::kDefaultPort});
        QCOMPARE(listener.state(), PstRotatorListener::State::Off);
        QCOMPARE(listener.statusText(), QStringLiteral("Off."));
    }

    void datagramOnLocalhostReachesTheRotor()
    {
        const quint16 port = freePort();
        QVERIFY(port != 0);
        FakeSink sink;
        PstRotatorListener listener(&sink, nullptr);
        listener.setPort(port);
        QCOMPARE(listener.state(), PstRotatorListener::State::Off);
        QSignalSpy changed(&listener, &PstRotatorListener::stateChanged);
        listener.setEnabled(true);
        QVERIFY(changed.count() >= 1);
        QCOMPARE(listener.state(), PstRotatorListener::State::Listening);
        QCOMPARE(listener.statusText(), QStringLiteral("Listening on port %1.").arg(port));

        QUdpSocket sender;
        sender.writeDatagram(QByteArrayLiteral("<PST><AZIMUTH>273</AZIMUTH></PST>"),
                             QHostAddress(QHostAddress::LocalHost), port);
        QTRY_COMPARE(sink.targets.size(), 1);
        QCOMPARE(sink.targets[0].az, 273.0);
        QVERIFY2(listener.statusText().startsWith(
                     QStringLiteral("Listening on port %1. Last aim: 273° from another "
                                    "program at ").arg(port)),
                 qPrintable(listener.statusText()));
        QVERIFY(listener.statusText().endsWith(QLatin1Char('.')));
        QVERIFY(!listener.lastCommandRefused());

        sender.writeDatagram(QByteArrayLiteral("<PST><STOP>1</STOP></PST>"),
                             QHostAddress(QHostAddress::LocalHost), port);
        QTRY_COMPARE(sink.stops, 1);
        QVERIFY2(listener.statusText().startsWith(
                     QStringLiteral("Listening on port %1. Stopped by another program at ")
                         .arg(port)),
                 qPrintable(listener.statusText()));

        listener.setEnabled(false);
        QCOMPARE(listener.state(), PstRotatorListener::State::Off);
        QCOMPARE(listener.statusText(), QStringLiteral("Off."));
    }

    void refusalShowsWithTheHeading()
    {
        const quint16 port = freePort();
        QVERIFY(port != 0);
        FakeSink sink;
        sink.refuse = kNotConnected;
        PstRotatorListener listener(&sink, nullptr);
        listener.setPort(port);
        listener.setEnabled(true);
        QCOMPARE(listener.state(), PstRotatorListener::State::Listening);
        listener.handleDatagram("<PST><AZIMUTH>45</AZIMUTH></PST>");
        QCOMPARE(listener.statusText(),
                 QStringLiteral("Listening on port %1. Last aim (45° from another program) "
                                "was not carried out: the rotor is not connected.")
                     .arg(port));
        QVERIFY(listener.lastCommandRefused());
    }

    void portInUseShowsAndAnotherPortListens()
    {
        const quint16 taken = freePort();
        QVERIFY(taken != 0);
        QUdpSocket holder;
        QVERIFY(holder.bind(QHostAddress(QHostAddress::LocalHost), taken,
                            QAbstractSocket::DontShareAddress));

        FakeSink sink;
        PstRotatorListener listener(&sink, nullptr);
        listener.setPort(taken);
        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression(QStringLiteral("cannot listen on 127\\.0\\.0\\.1 port")));
        listener.setEnabled(true);
        QCOMPARE(listener.state(), PstRotatorListener::State::PortInUse);
        QCOMPARE(listener.statusText(),
                 QStringLiteral("Port %1 is already in use by another program, perhaps "
                                "PstRotator. Close that program or choose another port. "
                                "Listening starts by itself once the port is free.")
                     .arg(taken));

        const quint16 free = freePort();
        QVERIFY(free != 0 && free != taken);
        listener.setPort(free);
        QCOMPARE(listener.state(), PstRotatorListener::State::Listening);
        QCOMPARE(listener.statusText(), QStringLiteral("Listening on port %1.").arg(free));
    }

    void coresLaterRefusalShowsWithItsReason()
    {
        const quint16 port = freePort();
        QVERIFY(port != 0);
        FakeSink sink;
        sink.commandId = 41;  // a remote Core's id: its answer comes later
        PstRotatorListener listener(&sink, nullptr);
        listener.setPort(port);
        listener.setEnabled(true);
        QCOMPARE(listener.state(), PstRotatorListener::State::Listening);

        listener.handleDatagram("<PST><AZIMUTH>326</AZIMUTH></PST>");
        QVERIFY2(listener.statusText().startsWith(
                     QStringLiteral("Listening on port %1. Last aim: 326° from another "
                                    "program at ").arg(port)),
                 qPrintable(listener.statusText()));
        QVERIFY(!listener.lastCommandRefused());

        // Another command's answer, or an acceptance, changes nothing.
        listener.commandFinished(40, false, kNotConnected);
        QVERIFY(!listener.lastCommandRefused());
        listener.commandFinished(41, true, QString());
        QVERIFY(!listener.lastCommandRefused());
        // Each command is answered once: a later refusal under the same id is ignored.
        listener.commandFinished(41, false, kNotConnected);
        QVERIFY(!listener.lastCommandRefused());

        // The Core refuses the next aim: the status says so, with its reason.
        sink.commandId = 42;
        listener.handleDatagram("<PST><AZIMUTH>45</AZIMUTH></PST>");
        QSignalSpy changed(&listener, &PstRotatorListener::stateChanged);
        listener.commandFinished(42, false, kNotConnected);
        QCOMPARE(changed.count(), 1);
        QVERIFY(listener.lastCommandRefused());
        QCOMPARE(listener.statusText(),
                 QStringLiteral("Listening on port %1. Last aim (45° from another program) "
                                "was not carried out: the rotor is not connected.")
                     .arg(port));

        // A stop the Core refuses reads as a refused stop.
        sink.commandId = 43;
        listener.handleDatagram("<PST><STOP>1</STOP></PST>");
        QVERIFY(!listener.lastCommandRefused());
        listener.commandFinished(43, false, kNotConnected);
        QCOMPARE(listener.statusText(),
                 QStringLiteral("Listening on port %1. Last stop from another program was "
                                "not carried out: the rotor is not connected.")
                     .arg(port));
        listener.setEnabled(false);
    }

    void portInUseIsTriedAgainUntilItFrees()
    {
        const quint16 taken = freePort();
        QVERIFY(taken != 0);
        auto holder = std::make_unique<QUdpSocket>();
        QVERIFY(holder->bind(QHostAddress(QHostAddress::LocalHost), taken,
                             QAbstractSocket::DontShareAddress));

        FakeSink sink;
        PstRotatorListener listener(&sink, nullptr);
        listener.setRetryIntervalForTesting(50);
        listener.setPort(taken);
        // One warning for the first failure; the retries are quiet.
        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression(QStringLiteral("cannot listen on 127\\.0\\.0\\.1 port")));
        listener.setEnabled(true);
        QCOMPARE(listener.state(), PstRotatorListener::State::PortInUse);
        // Still in use after several retries.
        QTest::qWait(200);
        QCOMPARE(listener.state(), PstRotatorListener::State::PortInUse);

        // The other program lets go: listening starts by itself.
        QSignalSpy changed(&listener, &PstRotatorListener::stateChanged);
        QTest::ignoreMessage(QtInfoMsg,
                             QRegularExpression(QStringLiteral("now that it is free")));
        holder.reset();
        QTRY_COMPARE(listener.state(), PstRotatorListener::State::Listening);
        QVERIFY(changed.count() >= 1);
        QCOMPARE(listener.statusText(), QStringLiteral("Listening on port %1.").arg(taken));
        listener.setEnabled(false);

        // Unticked while in use: no retry starts listening later.
        auto again = std::make_unique<QUdpSocket>();
        QVERIFY(again->bind(QHostAddress(QHostAddress::LocalHost), taken,
                            QAbstractSocket::DontShareAddress));
        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression(QStringLiteral("cannot listen on 127\\.0\\.0\\.1 port")));
        listener.setEnabled(true);
        QCOMPARE(listener.state(), PstRotatorListener::State::PortInUse);
        listener.setEnabled(false);
        again.reset();
        QTest::qWait(200);
        QCOMPARE(listener.state(), PstRotatorListener::State::Off);
    }

    void portHeldOnAnyAddressByAnotherProgramShowsInUse()
    {
        const quint16 taken = freePort();
        QVERIFY(taken != 0);
        QProcess holder;
        holder.setProgram(QCoreApplication::applicationFilePath());
        holder.setArguments({QString::fromLatin1(kHoldAnyArg), QString::number(taken)});
        holder.start();
        QVERIFY(holder.waitForStarted(10000));
        QVERIFY(holder.waitForReadyRead(10000));
        const QByteArray said = holder.readAllStandardOutput().trimmed();
        QCOMPARE(said, QByteArrayLiteral("ready"));

        FakeSink sink;
        PstRotatorListener listener(&sink, nullptr);
        listener.setPort(taken);
        QTest::ignoreMessage(QtWarningMsg,
                             QRegularExpression(QStringLiteral("cannot listen on 127\\.0\\.0\\.1 port")));
        listener.setEnabled(true);
        const PstRotatorListener::State state = listener.state();
        const QString status = listener.statusText();
        listener.setEnabled(false);
        holder.closeWriteChannel();
        if (!holder.waitForFinished(10000)) {
            holder.kill();
            holder.waitForFinished(5000);
        }
        QCOMPARE(state, PstRotatorListener::State::PortInUse);
        QCOMPARE(status,
                 QStringLiteral("Port %1 is already in use by another program, perhaps "
                                "PstRotator. Close that program or choose another port. "
                                "Listening starts by itself once the port is free.")
                     .arg(taken));
    }

    void elevationAloneReadsAsElevation()
    {
        const quint16 port = freePort();
        QVERIFY(port != 0);
        FakeSink sink;
        RotorModel rotor;
        rotor.setState(azElRotor(100.0, RotorModel::Motion::Stopped, 100.0));
        PstRotatorListener listener(&sink, &rotor);
        listener.setPort(port);
        listener.setEnabled(true);
        QCOMPARE(listener.state(), PstRotatorListener::State::Listening);
        listener.handleDatagram("<PST><ELEVATION>30</ELEVATION></PST>");
        QCOMPARE(sink.targets.size(), 1);
        QVERIFY2(listener.statusText().startsWith(
                     QStringLiteral("Listening on port %1. Last aim: elevation 30° from another "
                                    "program at ").arg(port)),
                 qPrintable(listener.statusText()));

        sink.refuse = kNotConnected;
        listener.handleDatagram("<PST><ELEVATION>40</ELEVATION></PST>");
        QCOMPARE(listener.statusText(),
                 QStringLiteral("Listening on port %1. Last aim (elevation 40° from another "
                                "program) was not carried out: the rotor is not connected.")
                     .arg(port));

        // An azimuth aim reads as the heading again.
        sink.refuse.clear();
        listener.handleDatagram("<PST><AZIMUTH>120</AZIMUTH><ELEVATION>10</ELEVATION></PST>");
        QVERIFY2(listener.statusText().startsWith(
                     QStringLiteral("Listening on port %1. Last aim: 120° from another "
                                    "program at ").arg(port)),
                 qPrintable(listener.statusText()));
        listener.setEnabled(false);
    }

    void settingsPersist()
    {
        const quint16 port = freePort();
        QVERIFY(port != 0);
        FakeSink sink;
        {
            PstRotatorListener first(&sink, nullptr);
            // The port first, so the default (a GridTracker's) is never bound.
            first.setPort(port);
            first.setEnabled(true);
        }
        QCOMPARE(AppSettings::instance()
                     .value(QString::fromLatin1(PstRotatorListener::kEnabledKey))
                     .toString(),
                 QStringLiteral("True"));
        QCOMPARE(AppSettings::instance()
                     .value(QString::fromLatin1(PstRotatorListener::kPortKey))
                     .toInt(),
                 int(port));

        PstRotatorListener second(&sink, nullptr);
        second.loadSettings();
        QVERIFY(second.enabled());
        QCOMPARE(second.port(), port);
        QCOMPARE(second.state(), PstRotatorListener::State::Listening);
    }
};

// QTEST_MAIN, plus the second process portHeldOnAnyAddressByAnotherProgramShowsInUse
// starts from this same binary.
int main(int argc, char** argv)
{
    if (argc == 3 && std::strcmp(argv[1], kHoldAnyArg) == 0) {
        return holdAnyIPv4(argc, argv);
    }
    QCoreApplication app(argc, argv);
    TstPstRotatorListener test;
    QTEST_SET_MAIN_SOURCE_PATH
    return QTest::qExec(&test, argc, argv);
}
#include "tst_pst_rotator_listener.moc"
