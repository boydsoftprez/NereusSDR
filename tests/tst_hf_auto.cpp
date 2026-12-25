// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original synthetic serial fixtures, never transmitted.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "core/accessories/HfAutoMonitor.h"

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
