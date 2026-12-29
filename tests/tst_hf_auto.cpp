// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original synthetic serial fixtures, never transmitted.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "core/AppSettings.h"
#include "core/accessories/HfAutoControl.h"
#include "core/accessories/HfAutoMonitor.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QBuffer>

#include <QTemporaryDir>
#include <QtTest>
#if defined(HAVE_SERIALPORT) && (defined(Q_OS_MAC) || defined(Q_OS_LINUX))
#include <QScopeGuard>
#include <QSerialPort>
#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#endif

namespace NereusSDR {

class HfAutoTest : public QObject {
    Q_OBJECT
    // Synthetic examples of the reports documented in docs/protocols/hf-auto.md.
    const QByteArray m_auto = QByteArray::fromHex("77013764000400802a007ec1");
    const QByteArray m_manual = QByteArray::fromHex("77021b8a000800805a00a060");
    const QByteArray m_bypass = QByteArray::fromHex("77031b8a000800806400bc39");

    using Command = HfAutoControl::Command;

    // A tuner on a fake port that keeps every byte it is sent.
    struct Bench {
        RadioModel radio;
        HfAutoMonitor* input = radio.findChild<HfAutoMonitor*>();
        HfAutoControl* control = input->control();
        QBuffer port;
        Bench()
        {
            port.open(QIODevice::ReadWrite);
            input->m_source = HfAutoMonitor::Source::Desktop;
            radio.addSlice();
            radio.setActiveSlice(0);
        }
        void allow() { control->attach(&port); control->m_timer.stop(); }
        void connectRadio(bool on)
        {
            radio.setConnectionStateForTest(on ? ConnectionState::Connected : ConnectionState::Disconnected);
        }
        void tune(double hz) { radio.txBoundSlice()->setFrequency(hz); }
        QByteArray take()
        {
            const QByteArray sent = port.data().toHex();
            port.buffer().clear();
            port.seek(0);
            return sent;
        }
    };

private slots:
    void everySplitAndBackToBackFrames()
    {
        for (qsizetype i = 0; i < m_auto.size(); ++i) {
            HfAutoStream stream;
            stream.feed(m_auto.left(i), 1);
            QVERIFY(!stream.report(1));
            stream.feed(m_auto.mid(i), 2);
            const auto report = stream.report(2);
            QVERIFY(report);
            QCOMPARE(report->mode, HfAutoReport::Mode::Auto);
            QCOMPARE(report->frequencyKhz, 14180);
            QCOMPARE(report->antenna, 1);
            QVERIFY(report->watts && report->swr);
            QCOMPARE(*report->watts, 42);
            QCOMPARE(*report->swr, 1.26);
            stream.feed(m_auto + m_manual, 3);
            QCOMPARE(stream.report(3)->mode, HfAutoReport::Mode::Manual);
            QCOMPARE(stream.report(3)->antenna, 2);
            QCOMPARE(stream.report(3)->frequencyKhz, 7050);
            QCOMPARE(*stream.report(3)->watts, 90);
            QCOMPARE(*stream.report(3)->swr, 1.6);
        }
    }

    void corruptionAndStaleness()
    {
        HfAutoStream stream;
        stream.feed(m_auto, 0);
        QByteArray damaged = m_manual;
        damaged[3] ^= 1;
        stream.feed("noise" + damaged + m_manual.left(5), 1000);
        QCOMPARE(stream.rejected(), 1);
        QCOMPARE(stream.age(1000), 1000);
        QVERIFY(stream.report(1999));
        QVERIFY(!stream.report(2000));
        stream.feed(m_manual, 2800);
        QCOMPARE(stream.rejected(), 2);
        QCOMPARE(stream.frame(), m_manual);
        QVERIFY(stream.report(3000));
        stream.feed(m_auto.left(7), 3500);
        stream.feed(m_auto.mid(7), 7500);
        QVERIFY(!stream.report(7500));
    }

    void ambiguousFieldsAreUnavailable()
    {
        HfAutoStream stream;
        for (const auto& hex : {"7700376400040000000000ea", "77031b8a000800806400bc39",
                                "77041b8a000800806400bc38", "77021b8a000800813600bc67"}) {
            stream.feed(QByteArray::fromHex(hex), 1);
            const auto report = stream.report(1);
            QVERIFY(report);
            QVERIFY(!report->watts);
            QVERIFY(!report->swr);
        }
        QCOMPARE(stream.rejected(), 0);
        stream.feed(QByteArray::fromHex("770137640004008000000069"), 2);
        QCOMPARE(*stream.report(2)->watts, 0);
        QVERIFY(!stream.report(2)->swr);
        stream.feed(QByteArray::fromHex("77011b8a0008008064f07c8b"), 3);
        QCOMPARE(*stream.report(3)->watts, 100);
        QVERIFY(!stream.report(3)->swr);
        stream.feed(QByteArray::fromHex("77011b8a0008008064010ee8"), 4);
        QCOMPARE(*stream.report(4)->swr, 2.7);
    }

    void roundTripAndDisconnect()
    {
        QTemporaryDir home;
        QVERIFY(home.isValid());
        const QString path = home.filePath(QStringLiteral("capture.hfa"));
        HfAutoMonitor input;
        QVERIFY(input.snapshot().isEmpty());
        QVERIFY(!input.startCapture(path));
        input.m_source = HfAutoMonitor::Source::Desktop;
        QVERIFY(input.startCapture(path));
        QVERIFY(!input.finishCapture());
        QVERIFY(!QFile::exists(path));
        QVERIFY(input.startCapture(path));
        input.receive(m_auto.left(7));
        input.receive(m_auto.mid(7) + m_manual);
        QCOMPARE(input.m_stream.frame(), m_manual);
        input.stop();
        QVERIFY(!input.capturing());
        QVERIFY(!input.report());
        QVERIFY(input.replayFile(path));
        input.advance(1000);
        QCOMPARE(input.m_stream.frame(), m_manual);
        QVERIFY(input.snapshot().isEmpty());
        input.stop();
        input.receive(m_manual.left(6));
        input.stop();
        input.receive(m_manual.mid(6));
        QVERIFY(!input.report());
        input.receive(m_auto);
        QCOMPARE(input.m_stream.frame(), m_auto);
    }

    void captureLimits()
    {
        QTemporaryDir home;
        QVERIFY(home.isValid());
        const QString path = home.filePath(QStringLiteral("capture.hfa"));
        HfAutoMonitor input;
        input.m_source = HfAutoMonitor::Source::Desktop;
        for (bool hitSizeLimit : {false, true}) {
            QVERIFY(input.startCapture(path));
            input.receive(m_auto);
            if (hitSizeLimit) {
                input.receive(QByteArray(524288, 'a'));
            } else {
                input.m_capture.m_start -= 600001;
                input.receive(m_manual);
            }
            QVERIFY(!input.capturing());
            QVERIFY(input.error().contains(QStringLiteral("limit")));
            HfAutoMonitor playback;
            QVERIFY(playback.replayFile(path));
            playback.advance(1000);
            QCOMPARE(playback.m_stream.frame(), m_auto);
        }
    }

    void captureValidation()
    {
        HfAutoMonitor input;
        for (const auto& lines : {"", "0 aa\n-1 aa", "0 a", "0 zz", "0 22!3", "12 aa\n11 bb", "601000 aa"}) {
            QVERIFY(!input.replay(QByteArray("Nereus-HF-AUTO-1\n") + lines, HfAutoMonitor::Source::Replay));
            QVERIFY(!input.error().isEmpty());
            QCOMPARE(input.source(), HfAutoMonitor::Source::Idle);
        }
        QVERIFY(!input.replay("wrong\n0 77", HfAutoMonitor::Source::Replay));
        QVERIFY(!input.replay("Nereus-HF-AUTO-1\n0 " + QByteArray(1024 * 1024, 'a'),
                              HfAutoMonitor::Source::Replay));
    }

    void demoLifecycle()
    {
        HfAutoMonitor input;
        input.demo();
        QVERIFY(!input.report());
        input.advance(60);
        QCOMPARE(input.m_stream.frame(), m_auto);
        input.advance(1500);
        QCOMPARE(input.rejected(), 1);
        input.advance(3200);
        QVERIFY(!input.m_stream.report(3200));
        input.advance(4500);
        QCOMPARE(input.m_stream.frame(), m_manual);
        input.advance(6000);
        QCOMPARE(input.m_stream.report(6000)->mode, HfAutoReport::Mode::Bypass);
        input.advance(7500);
        QCOMPARE(*input.m_stream.report(7500)->watts, 0);
        input.advance(9500);
        QCOMPARE(input.source(), HfAutoMonitor::Source::Idle);
        QVERIFY(!input.report());
    }

    // The bytes as WB0Z ShackControl lists them (tuner.js:27-39 [@bce6829]).
    void exactBytesForEachButton()
    {
        Bench bench;
        bench.input->receive(m_auto);
        bench.allow();
        QCOMPARE(bench.take(), QByteArray()); // opening sends nothing
        const std::pair<Command, const char*> kButtons[] = {
            {Command::Auto, "7a610025"},     {Command::Bypass, "7a620024"},   {Command::Antenna1, "7a310055"},
            {Command::Antenna2, "7a320054"}, {Command::Antenna3, "7a330053"},
        };
        for (const auto& [command, bytes] : kButtons) {
            QVERIFY(bench.control->send(command));
            QCOMPARE(bench.take(), QByteArray(bytes));
        }
        QCOMPARE(HfAutoControl::bytes(Command::SetFrequency, 14200).toHex(),
                 QByteArray("7a5600307a74000031343230301b7a560030"));
        QCOMPARE(HfAutoControl::bytes(Command::SetFrequency, 1840).toHex().mid(8, 20),
                 QByteArray("7a740000303138343015"));

        // The frequency needs a connected radio. The first goes twice.
        QVERIFY(!bench.control->send(Command::SetFrequency));
        QCOMPARE(bench.control->view().frequencyRefusal, QStringLiteral("Connect to the radio first."));
        bench.connectRadio(true);
        bench.tune(14200700);
        const QByteArray set = HfAutoControl::bytes(Command::SetFrequency, 14200).toHex();
        QVERIFY(bench.control->send(Command::SetFrequency));
        const qint64 sent = bench.input->now();
        QCOMPARE(bench.take(), set);
        bench.control->tick(sent + 300);
        QCOMPARE(bench.take(), QByteArray());
        bench.control->tick(sent + 500);
        QCOMPARE(bench.take(), set);
        QVERIFY(bench.control->send(Command::SetFrequency));
        QCOMPARE(bench.take(), set);
        bench.control->tick(bench.input->now() + 500);
        QCOMPARE(bench.take(), QByteArray());
        bench.tune(60000000);
        QVERIFY(!bench.control->send(Command::SetFrequency));

        // Closing sends nothing.
        bench.input->stop();
        QCOMPARE(bench.take(), QByteArray());
        QVERIFY(!bench.control->send(Command::Auto));
    }

    void nothingWhileKeyedOrNotAllowed()
    {
        Bench bench;
        bench.input->receive(m_auto);
        QVERIFY(!bench.control->send(Command::Auto));
        QCOMPARE(bench.control->view().refusal, QStringLiteral("Turn on Allow control first."));
        bench.allow();
        bench.connectRadio(true);
        bench.tune(14200000);
        QVERIFY(bench.control->send(Command::SetFrequency));
        const qint64 sent = bench.input->now();
        bench.take();
        bench.radio.transmitModel().setMox(true);
        for (const auto command : {Command::Auto, Command::Bypass, Command::Antenna1, Command::Antenna2,
                                   Command::Antenna3, Command::SetFrequency}) {
            QVERIFY(!bench.control->send(command));
        }
        QCOMPARE(bench.control->view().refusal, QStringLiteral("Wait until the radio stops transmitting."));
        // The second copy of the first frequency waits for another click.
        bench.control->tick(sent + 500);
        QCOMPARE(bench.take(), QByteArray());
        bench.radio.transmitModel().setMox(false);
        QVERIFY(bench.control->view().refusal.isEmpty());
        QVERIFY(bench.control->send(Command::SetFrequency));
        QVERIFY(bench.control->m_repeatAt >= 0);
    }

    void onlyTheTunersOwnReportConfirms()
    {
        Bench bench;
        bench.input->m_stream.feed(m_auto, 0);
        bench.allow();
        QVERIFY(bench.control->send(Command::Antenna2));
        const qint64 sent = bench.input->now();
        const QString waiting = bench.control->view().status;
        QVERIFY(waiting.startsWith(QStringLiteral("Waiting")));
        QCOMPARE(bench.input->report()->antenna, 1);
        // Garbage, then a report of the old antenna: still waiting.
        bench.input->m_stream.feed("garbage" + m_auto, sent + 1);
        bench.control->tick(sent + 1);
        QCOMPARE(bench.control->view().status, waiting);
        // The clock has to pass the report's time before it can be read.
        QTRY_VERIFY(bench.input->now() > sent + 5);
        bench.input->receive(m_manual);
        bench.control->tick(bench.input->now());
        QVERIFY(bench.control->view().status.isEmpty());

        QVERIFY(bench.control->send(Command::Bypass));
        bench.control->tick(bench.input->now() + 2900);
        QVERIFY(bench.control->view().status.startsWith(QStringLiteral("Waiting")));
        bench.control->tick(bench.input->now() + 3100);
        QCOMPARE(bench.control->view().status, QStringLiteral("The tuner did not confirm."));
        // Antenna and frequency can be confirmed in bypass too.
        bench.input->receive(m_bypass);
        QCOMPARE(bench.input->report()->antenna, 2);
        QVERIFY(!bench.input->report()->watts && !bench.input->report()->swr);
    }

    void silentOrBusyTunerGetsNothing()
    {
        Bench bench;
        bench.allow();
        QVERIFY(!bench.control->send(Command::Auto));
        QCOMPARE(bench.control->view().refusal, QStringLiteral("The tuner is not sending reports."));
        for (const char* hex : {"7700376400040000000000ea", "77041b8a000800806400bc38"}) { // startup, setup
            bench.input->receive(QByteArray::fromHex(hex));
            QVERIFY(!bench.control->send(Command::Auto));
        }
        QCOMPARE(bench.take(), QByteArray());
        bench.input->demo();
        QVERIFY(!bench.control->send(Command::Auto));
        QVERIFY(bench.control->view().refusal.contains(QStringLiteral("recorded data")));
    }

    void aPortThatWillNotOpenIsNotRemembered()
    {
        Bench bench;
        bench.input->m_port = QStringLiteral("no-such-port");
        bench.control->setAllowed(true);
        QVERIFY(!HfAutoControl::allowsPort(QStringLiteral("no-such-port")));
        QVERIFY(!bench.control->view().allowed);
        QVERIFY(!bench.input->error().isEmpty());
        QCOMPARE(bench.input->source(), HfAutoMonitor::Source::Idle);
    }

    void followWaitsAndNeverStartsOnItsOwn()
    {
        AppSettings::instance().setValue(QStringLiteral("HfAuto/FollowTransmitFrequency"), QStringLiteral("True"));
        Bench bench;
        bench.allow();
        qint64 now = bench.input->now();
        const auto run = [&](qint64 ms) {
            for (const qint64 end = now + ms; now < end; now += 100) {
                bench.input->receive(m_auto);
                bench.control->tick(now);
            }
        };
        bench.tune(7100000);
        run(2000);
        // Connecting and the frequency the radio comes up on send nothing.
        bench.connectRadio(true);
        bench.tune(14100000);
        run(500);
        bench.tune(14150000);
        run(6000);
        QCOMPARE(bench.take(), QByteArray());
        // Nothing during tuning, one set after it stops.
        for (int step = 1; step <= 10; ++step) {
            bench.tune(14150000 + 5000 * step);
            run(300);
        }
        QCOMPARE(bench.take(), QByteArray());
        run(1300);
        const QByteArray set = HfAutoControl::bytes(Command::SetFrequency, 14200).toHex();
        QVERIFY(bench.take().startsWith(set));
        run(3000);
        bench.take();
        // Tuned while keyed: sent after the transmission.
        bench.radio.transmitModel().setMox(true);
        bench.tune(14250000);
        run(3000);
        QCOMPARE(bench.take(), QByteArray());
        bench.radio.transmitModel().setMox(false);
        run(300);
        QCOMPARE(bench.take(), HfAutoControl::bytes(Command::SetFrequency, 14250).toHex());
        // Off: tuning sends nothing. On again: the tuner is brought along.
        bench.control->setFollowing(false);
        bench.tune(14300000);
        run(3000);
        QCOMPARE(bench.take(), QByteArray());
        bench.control->setFollowing(true);
        run(200);
        QCOMPARE(bench.take(), HfAutoControl::bytes(Command::SetFrequency, 14300).toHex());
        AppSettings::instance().remove(QStringLiteral("HfAuto/FollowTransmitFrequency"));
    }

#if defined(HAVE_SERIALPORT) && (defined(Q_OS_MAC) || defined(Q_OS_LINUX))
    void readOnlySerialAndReconnect()
    {
        const int master = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK);
        QVERIFY(master >= 0);
        const auto cleanup = qScopeGuard([master] { ::close(master); });
        QCOMPARE(grantpt(master), 0);
        QCOMPARE(unlockpt(master), 0);
        const QString device = QString::fromLocal8Bit(ptsname(master));
        QVERIFY(!device.isEmpty());
        HfAutoMonitor input;
        for (const QByteArray& frame : {m_auto, m_manual}) {
            QVERIFY2(input.attachSerial(device), qPrintable(input.error()));
            QVERIFY(!input.report());
            QVERIFY(!input.m_serial->isWritable());
            QCOMPARE(input.m_serial->baudRate(), 4800);
            QCOMPARE(input.m_serial->stopBits(), QSerialPort::TwoStop);
            QCOMPARE(::write(master, frame.constData(), 5), 5);
            QCOMPARE(::write(master, frame.constData() + 5, frame.size() - 5), 7);
            QTRY_VERIFY(input.report().has_value());
            QCOMPARE(input.m_stream.frame(), frame);
            char unexpected;
            QCOMPARE(::read(master, &unexpected, 1), -1);
            QVERIFY(errno == EAGAIN || errno == EWOULDBLOCK);
            input.stop();
            QVERIFY(!input.report());
        }
        // With control allowed for this port, opening still sends nothing.
        AppSettings::instance().setValue(QStringLiteral("HfAuto/ControlPort"), device);
        QVERIFY2(input.attachSerial(device), qPrintable(input.error()));
        QVERIFY(input.m_serial->isWritable());
        QVERIFY(input.control()->view().allowed);
        QCOMPARE(::write(master, m_auto.constData(), m_auto.size()), m_auto.size());
        QTRY_VERIFY(input.report().has_value());
        char byte[8];
        QCOMPARE(::read(master, byte, sizeof(byte)), -1);
        QVERIFY(input.control()->send(Command::Auto));
        // QTRY_COMPARE reads its value again after it matched, and what was
        // read is gone by then, so the bytes are kept here.
        QByteArray sent;
        const auto sentSoFar = [&] {
            const auto count = ::read(master, byte, sizeof(byte));
            if (count > 0) { sent.append(byte, count); }
            return sent.toHex();
        };
        QTRY_COMPARE(sentSoFar(), QByteArray("7a610025"));
        input.stop();
        QCOMPARE(::read(master, byte, sizeof(byte)), -1);
        AppSettings::instance().remove(QStringLiteral("HfAuto/ControlPort"));
    }
#endif

    void remoteBindingNoReplay()
    {
        HfAutoMonitor station;
        station.m_source = HfAutoMonitor::Source::Desktop;
        station.receive(m_manual);
        QVERIFY(station.snapshot().isEmpty());
        station.m_serveStation = true;
        const QString frame = station.snapshot();
        QVERIFY(!frame.isEmpty());
        HfAutoMonitor client;
        client.chooseCore();
        QVERIFY(!client.beginRequest(1));
        client.offerCore(true);
        client.chooseCore();
        QSignalSpy requests(&client, &HfAutoMonitor::readCore);
        client.poll();
        QCOMPARE(requests.count(), 1);
        QVERIFY(client.beginRequest(2));
        client.acceptReply(1, frame);
        QVERIFY(!client.report());
        client.acceptReply(2, frame);
        QVERIFY(client.report());
        QCOMPARE(client.m_stream.frame(), m_manual);
        QVERIFY(client.snapshot().isEmpty());
        QVERIFY(client.beginRequest(3));
        client.acceptReply(3, QStringLiteral("2000 ") + QString::fromLatin1(m_manual.toHex()));
        QVERIFY(!client.report());
        client.acceptReply(3, frame);
        QVERIFY(!client.report());
        QVERIFY(!client.error().isEmpty());
        QVERIFY(client.beginRequest(4));
        client.acceptReply(3, QString(), false);
        QVERIFY(client.coreOffered());
        client.acceptReply(4, frame);
        QVERIFY(client.error().isEmpty());
        QVERIFY(client.beginRequest(5));
        client.acceptReply(5, QString(), false);
        QVERIFY(!client.coreOffered());
        client.acceptReply(4, frame);
        QVERIFY(!client.report());
        QCOMPARE(client.source(), HfAutoMonitor::Source::Idle);
        station.demo();
        QVERIFY(station.snapshot().isEmpty());
    }
};

} // namespace NereusSDR

QTEST_GUILESS_MAIN(NereusSDR::HfAutoTest)
#include "tst_hf_auto.moc"
