// tests/tst_unkey_under_receive_flood.cpp
//
// no-port-check: NereusSDR-original test. A stop posted to the connection
// thread is on the wire within 100 ms while received packets arrive faster
// than that thread reads them, on both protocols: an ordinary unkey, the
// transmit cut and Stop All TX. The connection lives on a thread of its own
// with its own event loop, as RadioModel runs it, so the platform's real
// event dispatcher is the one under test. On Windows that dispatcher handles
// socket messages until none is left before it delivers posted calls, and
// the stops waited for as long as the flood lasted (up to 117 s measured
// 2026-12-26).
//
// And after a stop of the whole program (2026-12-26): the connection's clock
// jumps, as it does when every thread stood still, and the wire is unkeyed
// from the first send on.
//
// Loopback only: no radio, no RF, no audio device.

#include <QtTest/QtTest>

#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QThread>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>

#include "RealtimeTestLoad.h"
#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/P1RadioConnection.h"
#include "core/P2RadioConnection.h"
#include "core/TxChannel.h"
#include "core/WdspEngine.h"
#include "fakes/P1FakeRadio.h"
#include "fakes/P2FakeRadio.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;
using NereusSDR::Test::P1FakeRadio;
using NereusSDR::Test::P2FakeRadio;

namespace {

// What one received packet costs the connection thread here, about 3,300
// packets a second, and how many are sent at a time: far more than that.
constexpr int kReadCostUs = 300;
constexpr int kPacketsPerWave = 40;
constexpr qint64 kLimitMs = 100;

qint64 nowNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// The connection's clock, moved on by a stop of the whole program.
std::atomic<int> g_stoppedMs{0};
ProgramStopWatch::Time clockWithStops()
{
    return ProgramStopWatch::timeWithSleep() + std::chrono::milliseconds(g_stoppedMs.load());
}

// A connection on its own thread, connected to a loopback stand-in of its
// protocol, and what that stand-in saw of the MOX bit.
class Link {
public:
    explicit Link(int protocol) : m_protocol(protocol) {}

    ~Link()
    {
        if (!m_conn) {
            return;
        }
        m_readCostUs.store(0);
        QMetaObject::invokeMethod(m_conn, [this] { m_conn->disconnect(); },
                                  Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait();  // deletes m_conn (finished -> deleteLater)
    }

    bool start()
    {
        RadioInfo info;
        if (m_protocol == 1) {
            m_p1.setAutoStreamEnabled(false);
            m_p1.start();
            m_conn = new P1RadioConnection;
            info.address = m_p1.localAddress();
            info.port = m_p1.localPort();
            info.boardType = HPSDRHW::HermesLite;
            info.protocol = ProtocolVersion::Protocol1;
            info.macAddress = QStringLiteral("aa:bb:cc:11:22:33");
            info.firmwareVersion = 72;
            info.name = QStringLiteral("FakeHL2");
        } else {
            if (!m_p2.start()) {
                return false;
            }
            m_p2.setDatagramObserver([this](int offset, const QByteArray& d) {
                if (offset == 3 && d.size() == 1444) {
                    noteMox((quint8(d.at(4)) & 0x02) != 0, nowNs());
                }
            });
            auto* p2 = new P2RadioConnection;
            p2->setPortBasesForTest(m_p2.outboundPortBase(), m_p2.inputRolePortBase());
            m_conn = p2;
            info = m_p2.radioInfo();
        }
        // One count per packet, on the connection's thread, before the
        // packet's read returns: the slow reader.
        const int counted = m_protocol == 1 ? 0 : 2;
        QObject::connect(m_conn, &RadioConnection::iqDataReceived, m_conn,
                         [this, counted](int receiver, const QVector<float>&) {
                             if (receiver != counted) {
                                 return;
                             }
                             m_read.fetch_add(1);
                             const qint64 until = nowNs() + m_readCostUs.load() * 1000LL;
                             while (nowNs() < until) {
                             }
                         },
                         Qt::DirectConnection);
        m_conn->setSendClockForTest(&clockWithStops);
        m_conn->moveToThread(&m_thread);
        QObject::connect(&m_thread, &QThread::started, m_conn, &RadioConnection::init);
        QObject::connect(&m_thread, &QThread::finished, m_conn, &QObject::deleteLater);
        m_thread.start();
        QMetaObject::invokeMethod(m_conn, [this, info] { m_conn->connectToRadio(info); });
        if (!QTest::qWaitFor([this] { return started(); }, 3000)) {
            return false;
        }
        send(1);
        return QTest::qWaitFor(
            [this] { return m_conn->state() == ConnectionState::Connected; }, 3000);
    }

    RadioConnection* conn() const { return m_conn; }
    int sent() const { return m_sent; }
    int read() const { return m_read.load(); }
    void setReadCostUs(int us) { m_readCostUs.store(us); }

    void send(int packets)
    {
        if (m_protocol == 1) {
            m_p1.sendEp6Frames(packets);
        } else {
            for (int i = 0; i < packets; ++i) {
                m_p2.sendDdc(2);
            }
        }
        m_sent += packets;
    }

    // Sends waves without a pause, running this thread's event loop between
    // them, until `done` or the time is up.
    bool floodUntil(const std::function<bool()>& done, int limitMs)
    {
        QElapsedTimer t;
        t.start();
        while (!done()) {
            if (t.elapsed() > limitMs) {
                return false;
            }
            send(kPacketsPerWave);
            QCoreApplication::processEvents();
            collectP1();
        }
        return true;
    }

    // Forget what the wire showed so far.
    void clearWire()
    {
        collectP1();
        m_firstUnkeyedNs = 0;
        m_keyedAfterUnkey = false;
    }
    bool keyedNow()
    {
        collectP1();
        return m_keyed;
    }
    // When the first packet without MOX came since clearWire(), 0 for none.
    qint64 firstUnkeyedNs() const { return m_firstUnkeyedNs; }
    bool keyedAfterUnkey() const { return m_keyedAfterUnkey; }
    // Protocol 1.
    int keyedFramesSince(qint64 ns)
    {
        const QList<QByteArray> cc = m_p1.ep2CcReceived();
        const QList<qint64> at = m_p1.ep2ArrivalNs();
        int keyed = 0;
        for (int i = 0; i < int(std::min(cc.size(), at.size())); ++i) {
            const bool mox = ((quint8(cc.at(i).at(0)) | quint8(cc.at(i).at(5))) & 0x01) != 0;
            keyed += (mox && at.at(i) >= ns) ? 1 : 0;
        }
        return keyed;
    }

    bool nothingWaiting()
    {
        bool waiting = true;
        QMetaObject::invokeMethod(m_conn, [this, &waiting] {
            waiting = m_protocol == 1
                ? static_cast<P1RadioConnection*>(m_conn)->socketHasPendingDatagramsForTest()
                : static_cast<P2RadioConnection*>(m_conn)->socketHasPendingDatagramsForTest();
        }, Qt::BlockingQueuedConnection);
        return !waiting;
    }

private:
    bool started() { return m_protocol == 1 ? m_p1.isRunning() : m_p2.hasClient(); }

    void noteMox(bool keyed, qint64 atNs)
    {
        m_keyed = keyed;
        if (!keyed && m_firstUnkeyedNs == 0) {
            m_firstUnkeyedNs = atNs;
        }
        if (keyed && m_firstUnkeyedNs != 0) {
            m_keyedAfterUnkey = true;
        }
    }

    // The Protocol 1 stand-in logs each frame on a thread of its own.
    void collectP1()
    {
        if (m_protocol != 1) {
            return;
        }
        const QList<QByteArray> cc = m_p1.ep2CcReceived();
        const QList<qint64> at = m_p1.ep2ArrivalNs();
        const int n = int(std::min(cc.size(), at.size()));
        for (; m_ccSeen < n; ++m_ccSeen) {
            const QByteArray& c = cc.at(m_ccSeen);
            noteMox((quint8(c.at(0)) & 0x01) != 0 || (quint8(c.at(5)) & 0x01) != 0,
                    at.at(m_ccSeen));
        }
    }

    const int m_protocol;
    P1FakeRadio m_p1;
    P2FakeRadio m_p2;
    QThread m_thread;
    RadioConnection* m_conn{nullptr};
    std::atomic<int> m_read{0};
    std::atomic<int> m_readCostUs{0};
    int m_sent{0};
    int m_ccSeen{0};
    bool m_keyed{false};
    bool m_keyedAfterUnkey{false};
    qint64 m_firstUnkeyedNs{0};
};

// A model keyed by its own MOX button through the given connection.
struct Station {
    RadioModel model;
    TxChannel tx{WdspEngine::kTxChannelId};

    explicit Station(RadioConnection* conn)
    {
        model.setCapsForTest(/*hasAlex=*/false);
        model.injectConnectionForTest(conn);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.addSlice();
        if (SliceModel* slice = model.activeSlice()) {
            slice->setDspMode(DSPMode::USB);
            slice->setFrequency(14'200'000.0);
        }
        model.injectTxChannelForTest(&tx);
    }
    ~Station()
    {
        model.injectTxChannelForTest(nullptr);
        model.injectConnectionForTest(nullptr);
    }
};

} // namespace

class TstUnkeyUnderReceiveFlood : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        // The flood overruns the receive buffer on purpose; a line for every
        // gap would use up the test log.
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.protocol.debug=false"));
    }
    void init() { AppSettings::instance().clear(); }
    void cleanup()
    {
        AppSettings::instance().clear();
        RealtimeTestLoad::printLoadAverageIfFailed();
    }

    void stopReachesTheWire_data()
    {
        QTest::addColumn<int>("protocol");
        QTest::addColumn<QString>("stop");
        for (const int protocol : {1, 2}) {
            for (const char* stop : {"unkey", "transmit cut", "Stop All TX"}) {
                QTest::addRow("Protocol %d, %s", protocol, stop) << protocol << QString(stop);
            }
        }
    }

    void stopReachesTheWire()
    {
        QFETCH(int, protocol);
        QFETCH(QString, stop);

        Link link(protocol);
        QVERIFY(link.start());
        RadioConnection* const conn = link.conn();

        std::unique_ptr<Station> station;
        if (stop == QLatin1String("Stop All TX")) {
            station = std::make_unique<Station>(conn);
            station->model.moxController()->setMox(true);
        } else {
            QMetaObject::invokeMethod(conn, [conn] {
                conn->setMox(true);
                conn->setTrxRelay(true);
            });
        }
        QTRY_VERIFY_WITH_TIMEOUT(link.keyedNow(), 3000);

        // The flood, until the reader is well behind.
        link.setReadCostUs(kReadCostUs);
        const int sentBefore = link.sent();
        const int readBefore = link.read();
        link.floodUntil([] { return false; }, 300);
        const int behind = (link.sent() - sentBefore) - (link.read() - readBefore);
        QVERIFY2(behind > 500, qPrintable(QStringLiteral("only %1 packets behind").arg(behind)));
        link.clearWire();

        const qint64 stoppedNs = nowNs();
        if (stop == QLatin1String("unkey")) {
            // As RadioModel::onMoxHardwareFlipped posts it.
            QMetaObject::invokeMethod(conn, [conn] {
                conn->setMox(false);
                conn->setTrxRelay(false);
            });
        } else if (stop == QLatin1String("transmit cut")) {
            conn->cutTransmit();
        } else {
            station->model.stopAllTx(QStringLiteral("test"));
        }
        const bool unkeyed =
            link.floodUntil([&link] { return link.firstUnkeyedNs() != 0; }, 3000);
        const double ms = (link.firstUnkeyedNs() - stoppedNs) / 1e6;
        // And it stays unkeyed.
        link.floodUntil([] { return false; }, 200);

        const bool keyedAgain = link.keyedAfterUnkey();
        station.reset();

        // The flood over, the packets left are all read with nothing new
        // arriving to wake the thread.
        link.setReadCostUs(0);
        QTRY_VERIFY_WITH_TIMEOUT(link.nothingWaiting(), 5000);

        QVERIFY2(unkeyed, "still keyed on the wire after 3 s of the flood");
        qInfo("unkeyed on the wire after %.1f ms", ms);
        QVERIFY2(ms <= kLimitMs, qPrintable(QStringLiteral("unkeyed after %1 ms").arg(ms)));
        QVERIFY2(!keyedAgain, "a packet after the unkey carried MOX again");
    }

    // The program stops while the Protocol 1 sender waits for the lock its
    // frames are built under: the frame it then builds is unkeyed.
    void aStopWhileTheSenderWaitsForItsLock()
    {
        Link link(1);
        QVERIFY(link.start());
        RadioConnection* const conn = link.conn();
        Station station(conn);
        station.model.moxController()->setMox(true);
        QTRY_VERIFY_WITH_TIMEOUT(link.keyedNow(), 3000);
        QTest::qWait(100);
        qint64 wentOnNs = 0;
        // The connection's thread holds that lock while a posted call runs.
        QMetaObject::invokeMethod(conn, [&wentOnNs] {
            QThread::msleep(50);
            g_stoppedMs.fetch_add(2050);
            wentOnNs = nowNs();
        }, Qt::BlockingQueuedConnection);
        QTest::qWait(300);
        QVERIFY(!link.keyedNow());
        QCOMPARE(link.keyedFramesSince(wentOnNs), 0);
    }

    void aStopOfTheWholeProgram_data()
    {
        QTest::addColumn<int>("protocol");
        QTest::addColumn<int>("stopMs");
        for (const int protocol : {1, 2}) {
            for (const int stopMs : {2050, 600}) {
                QTest::addRow("Protocol %d, %d ms", protocol, stopMs) << protocol << stopMs;
            }
        }
    }

    void aStopOfTheWholeProgram()
    {
        QFETCH(int, protocol);
        QFETCH(int, stopMs);
        const bool ends = stopMs >= 1000;
        Link link(protocol);
        QVERIFY(link.start());
        RadioConnection* const conn = link.conn();
        Station station(conn);
        MoxController* const mox = station.model.moxController();
        mox->setMox(true);
        QTRY_VERIFY_WITH_TIMEOUT(link.keyedNow(), 3000);
        QTest::qWait(300);
        link.clearWire();

        g_stoppedMs.fetch_add(stopMs);
        const qint64 wentOnNs = nowNs();
        // A key that waited for the connection's thread through the stop.
        QMetaObject::invokeMethod(conn, [conn] { conn->setMox(true); });
        QTest::qWait(500);
        QCOMPARE(link.keyedNow(), !ends);
        QCOMPARE(station.model.mox(), !ends);
        if (!ends) {
            QCOMPARE(link.firstUnkeyedNs(), 0);
            mox->setMox(false);
            QTRY_VERIFY(!link.keyedNow());
            return;
        }
        const double ms = (link.firstUnkeyedNs() - wentOnNs) / 1e6;
        QVERIFY2(ms <= kLimitMs, qPrintable(QStringLiteral("unkeyed after %1 ms").arg(ms)));
        QVERIFY(!link.keyedAfterUnkey());
        QTRY_VERIFY(!conn->transmitCut());
        // A new press keys.
        mox->setMox(true);
        QTRY_VERIFY_WITH_TIMEOUT(link.keyedNow(), 3000);
        mox->setMox(false);
        QTRY_VERIFY(!link.keyedNow());
    }
};

QTEST_MAIN(TstUnkeyUnderReceiveFlood)
#include "tst_unkey_under_receive_flood.moc"
