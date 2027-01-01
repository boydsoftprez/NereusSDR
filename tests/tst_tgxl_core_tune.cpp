// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_tgxl_core_tune.cpp  (NereusSDR)
// =================================================================
//
// The Tuner Genius XL tune cycle on a Core (bench 2026-09-30): the tuner's
// own LAN PTT (`transmit tune on/off` on the SmartSDR API listener) and a
// device's tx.tunerTune, against a real Core over loopback links.
//
// The fake tuner does only what the bench log (Core 01d797e5,
// 2026-09-30 23:30) and captures/flex-tgxl-direct-CONTROL.pcapng show a
// real TGXL doing. On :9010 it sends its `V` banner, answers every command
// `R<seq>|0|`, and pushes `S0|state tuning=1/0` and `M|<text>` lines. On
// the Core's SmartSDR API listener it sends `C<seq>|transmit tune on/off`
// from its own address: on a front-panel press, as its answer to an
// `autotune`, and when it ends or gives up a tune. As the bench showed
// (2026-05-20, commit 01ca5b824 item 8) it also echoes the Core's
// `transmit ... tune=1` with its own tune on. How often is unmeasured, so
// the fake has both cadences (LanClient::Echo): PerFrame echoes every
// tune=1 frame (the default here), PerChange only each change; both echo
// a change to tune=0 with a tune off. A test that needs the echo late
// turns it Off and sends it itself. Every test drives those lines over
// real sockets: the fake tuner is at ::1, and any other client connects
// from 127.0.0.1.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-26: startTuner waits for the tuner's first status.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-23 - Transverters (VHF0-VHF13): the tuner does not tune on one,
//                nor when its own TUNE moves transmit onto one. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-09-30: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), TGXL tune lane, with AI-assisted implementation
//               via Anthropic Claude Code.
//   2026-10-01: fix round: a socket fake tuner and LAN PTT lines through
//               the listener; the sender, our own autotune and tuning=1
//               cases; the untested ends. J.J. Boyd (KG4VCF), AI-assisted
//               via Anthropic Claude Code.
//   2026-10-01: round 2: the fake tuner echoes the Core's tune state;
//               a late echo of a device's plain tune, the amplifier-wait
//               press, a v4-mapped tuner, and the answer window's
//               recoveries (rejection, a sweep, a reconnect, the window).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-01: round 3: echo per frame or per change; late echoes never
//               key on any holder; frames sent while :9010 is down or to a
//               reconnecting client are counted. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-01: round 4: a sub push and a new client during a tune are
//               counted, an idle push is not; the recall's answer keys as
//               a station key and never takes. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-01: tune-ended lane: each end of a device's cycle before its
//               carrier keyed tells that device once (notice tuneEnded,
//               plain words) and nobody else; its own stop and a keyed
//               cycle are not told. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-10-02: offline regressions for carrier readiness and a cancelled
//               cycle's settle callback. J.J. Boyd (KG4VCF), AI-assisted
//               via OpenAI Codex.
//   2026-10-15: the cancelled-cycle settle case lengthens the settle and
//               waits for A's own settle callback instead of a wall-clock
//               window, so machine load cannot fail its setup. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26: CI load round: five ctest entries, each function in one
//               by its place in the list (the whole file took 95 s of
//               ctest's 120 s on a quiet Linux runner). J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-26: the tuner's own TUNE gives back what it took when its
//               cycle ends: the device's transmit, unheld transmit, and
//               the flag on a hosting desktop; a take meanwhile stands.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26: PR 670 fix wave: a device's tune overlapping the give-back,
//               a second press's own loan and flag, the station's MOX and
//               PTT during the tune, a program's refusal check, the 5 s
//               expiry and the holder leaving; the take during the tune is
//               B's tx.take, waited for without a fixed wait. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-27: PR 670 fix wave 2: the overlap is made deterministic with
//               the give-back held and rechecked by the test; the recall
//               case waits for the sweep's end before the press and
//               records any key with a signal spy. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-27: PR 670 fix wave 3: the expiry ends the walk itself; the
//               recall case waits for tuning=1 and the LAN answer instead
//               of a fixed wait; the MOX button, a held PTT with a remote
//               VOX armed, a press carrying the loan, a press after a take
//               and the holder away during the tune. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-27: PR 670 fix wave 4: every second press waits for the last
//               sweep's tuning=0 (in place of a fixed wait). J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26: Remote transmit hold then cut: a 1 s link hold during a
//               device's tune keeps the cycle, MOX and TUNE with the
//               carrier held silent, and moves neither the tuner nor the
//               amplifier; a 3 s silence ends the cycle with the lost
//               link's stop. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
// =================================================================

#include "MultiDeviceHarness.h"
#include "TestFunctionGroups.h"

#include "core/PgxlConnection.h"
#include "core/DspControlThread.h"
#include "core/SmartSdrApiListener.h"
#include "core/TgxlAnswerTracker.h"
#include "core/TgxlConnection.h"
#include "core/TuneMemoryStore.h"
#include "core/TxChannel.h"
#include "core/UnbuiltFeatureList.h"
#include "core/WdspEngine.h"
#include "core/safety/RemoteTxWatchdog.h"
#include "core/safety/TransmitHolder.h"
#include "core/safety/TxRefusal.h"
#include "core/session/TransmitStateFacade.h"
#include "models/SliceModel.h"
#include "models/TransverterTable.h"

#include <QApplication>
#include <QHostAddress>
#include <QPointer>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

#include <chrono>

using namespace NereusSDR;

namespace {

const MirrorUpdate kOn{0, "on", MirrorWireKind::Bool, QVariant(true)};
const MirrorUpdate kOff{0, "on", MirrorWireKind::Bool, QVariant(false)};

// The Power Genius has no socket in these tests (the Core's operate
// commands to it are counted, not delivered); its unopened-socket write
// warnings are not findings here. Same filter as tst_amp_changeover_gate.
QtMessageHandler g_previousHandler = nullptr;
void quietUnopenedSockets(QtMsgType type, const QMessageLogContext& context, const QString& msg)
{
    if (msg.startsWith(QLatin1String("QIODevice::write"))
        && msg.contains(QLatin1String("device not open"))) {
        return;
    }
    if (g_previousHandler != nullptr) {
        g_previousHandler(type, context, msg);
    }
}

// A SmartSDR-API client of the Core's listener, from a given address.
class LanClient {
public:
    LanClient()
    {
        QObject::connect(&m_sock, &QTcpSocket::readyRead, &m_sock, [this]() { readStatus(); });
    }
    bool connectTo(const QHostAddress& listener, quint16 port)
    {
        m_sock.connectToHost(listener, port);
        return m_sock.waitForConnected(2000);
    }
    /// The tune state the Core last broadcast to this client.
    bool tuneSeen() const { return m_tuneSeen; }
    /// Frames with tune=1 this client has been sent.
    int tuneFramesSeen() const { return m_tuneFrames; }
    /// How this client echoes the Core's tune state (see the file header).
    enum class Echo { Off, PerChange, PerFrame };
    Echo echo{Echo::Off};
    int send(const QString& command)
    {
        m_sock.write(QStringLiteral("C%1|%2\n").arg(++m_seq).arg(command).toUtf8());
        m_sock.flush();
        return m_seq;
    }
    QString response(int sequence) const { return m_responses.value(sequence); }
    bool greeted() const { return m_greeted; }
    void close() { m_sock.abort(); }

private:
    void readStatus()
    {
        while (m_sock.canReadLine()) {
            const QString line = QString::fromUtf8(m_sock.readLine());
            if (line.startsWith(QLatin1Char('H'))) {
                m_greeted = true;
                continue;
            }
            if (line.startsWith(QLatin1Char('R'))) {
                const int bar = line.indexOf(QLatin1Char('|'));
                if (bar > 1) {
                    m_responses.insert(line.mid(1, bar - 1).toInt(), line.trimmed());
                }
                continue;
            }
            const int at = line.indexOf(QLatin1String("|transmit "));
            if (at < 0) {
                continue;
            }
            const int key = line.indexOf(QLatin1String(" tune="), at);
            if (key < 0) {
                continue;
            }
            const bool tune = line.mid(key + 6, 1) == QLatin1String("1");
            const bool change = tune != m_tuneSeen;
            m_tuneSeen = tune;
            if (tune) {
                ++m_tuneFrames;
            }
            if (echo == Echo::Off) {
                continue;
            }
            if (tune && (change || echo == Echo::PerFrame)) {
                send(QStringLiteral("transmit tune on"));
            } else if (!tune && change) {
                send(QStringLiteral("transmit tune off"));
            }
        }
    }

    QTcpSocket m_sock;
    QHash<int, QString> m_responses;
    bool m_greeted{false};
    int m_seq{0};
    bool m_tuneSeen{false};
    int m_tuneFrames{0};
};

// The Tuner Genius: its :9010 control port, and its LAN PTT client.
class FakeTuner : public QObject {
    Q_OBJECT
public:
    FakeTuner()
    {
        lan.echo = LanClient::Echo::PerFrame;
        connect(&m_server, &QTcpServer::newConnection, this, [this]() {
            m_conn = m_server.nextPendingConnection();
            connect(m_conn, &QTcpSocket::readyRead, this, [this]() { readCommands(); });
            m_conn->write("V1.2.17\n");
            m_conn->flush();
        });
    }
    bool listen(const QHostAddress& at = QHostAddress::LocalHostIPv6)
    {
        return m_server.listen(at, 0);
    }
    /// Answer `status` S<seq>|status <this>, when set.
    QString status;
    /// Answer `autotune` R<seq>|1| (refused) instead of R<seq>|0|.
    bool rejectAutotune{false};
    quint16 port() const { return m_server.serverPort(); }
    void push(const QString& line)
    {
        if (!m_conn.isNull()) {
            m_conn->write((line + QLatin1Char('\n')).toUtf8());
            m_conn->flush();
        }
    }
    void dropLink()
    {
        if (!m_conn.isNull()) {
            m_conn->abort();
        }
        m_server.close();
    }
    int count(const QString& command) const { return m_commands.count(command); }
    LanClient lan;   // from ::1, the tuner's own address

signals:
    void commandReceived(const QString& command);

private:
    void readCommands()
    {
        while (!m_conn.isNull() && m_conn->canReadLine()) {
            const QString line = QString::fromUtf8(m_conn->readLine()).trimmed();
            const int bar = line.indexOf(QLatin1Char('|'));
            if (!line.startsWith(QLatin1Char('C')) || bar < 0) {
                continue;
            }
            const QString command = line.mid(bar + 1);
            m_commands << command;
            emit commandReceived(command);
            if (command == QLatin1String("status") && !status.isEmpty()) {
                push(QStringLiteral("S%1|status %2").arg(line.mid(1, bar - 1), status));
                continue;
            }
            const bool refuse = rejectAutotune && command == QLatin1String("autotune");
            m_conn->write(QStringLiteral("R%1|%2|\n")
                              .arg(line.mid(1, bar - 1))
                              .arg(refuse ? 1 : 0)
                              .toUtf8());
            m_conn->flush();
        }
    }

    QTcpServer m_server;
    QPointer<QTcpSocket> m_conn;
    QStringList m_commands;
};

// Legacy socket cases also need a real carrier gate. No WDSP channel or
// radio is initialized: only the production RadioModel keying wiring.
struct TuningCore : Core {
    TxChannel tx{WdspEngine::kTxChannelId};

    TuningCore()
    {
        model->injectTxChannelForTest(&tx);
        model->wireTxChannelKeyingForTest();
    }
    ~TuningCore()
    {
        tx.closeRfGate();
        model->injectTxChannelForTest(nullptr);
    }
};

// The Core with its SmartSDR API listener up (any address, a free port)
// and the fake tuner connected on :9010 and to the listener from ::1.
// `tunerAt` is where the tuner listens and the Core dials it; `lanFrom` is
// the address its LAN PTT client dials the listener at.
bool startTuner(Core& core, FakeTuner& tuner,
                const QHostAddress& tunerAt = QHostAddress::LocalHostIPv6,
                const QString& dial = QStringLiteral("::1"),
                const QHostAddress& lanFrom = QHostAddress::LocalHostIPv6)
{
    SmartSdrApiListener* listener = core.model->smartSdrListener();
    if (!listener->start(QHostAddress::Any, 0) || !tuner.listen(tunerAt)) {
        return false;
    }
    // Up once its first status is answered: a sweep reported before that began
    // before the link, and the Core gives it no carrier.
    TgxlConnection* const link = core.model->tgxlConnection();
    QSignalSpy replies(link, &TgxlConnection::replyReceived);   // info, then status
    QSignalSpy statuses(link, &TgxlConnection::statusUpdated);
    link->connectToTgxl(dial, tuner.port());
    if (!QTest::qWaitFor([&]() {
            return link->isConnected() && (statuses.count() > 0 || replies.count() > 1);
        }, 3000)) {
        return false;
    }
    return tuner.lan.connectTo(lanFrom, listener->serverPort());
}

// The band-change recall armed for 40 m and 20 m; each call moves the TX
// slice to the other band, so the Core sends one more `autotune`.
void armRecall(Core& core)
{
    AppSettings::instance().setValue(QStringLiteral("TGXL_AutoTuneMemoryRecall"),
                                     QStringLiteral("True"));
    core.model->tuneMemoryStore()->store({1, Band::Band40m, 10, 20, 30, 1});
    core.model->tuneMemoryStore()->store({1, Band::Band20m, 10, 20, 30, 1});
}
void recallOnce(Core& core, FakeTuner& tuner)
{
    SliceModel* tx = core.model->txBoundSlice();
    QVERIFY(tx != nullptr);
    const int before = tuner.count(QStringLiteral("autotune"));
    tx->setFrequency(tx->frequency() < 10'000'000.0 ? 14'100'000.0 : 7'100'000.0);
    QTRY_COMPARE(tuner.count(QStringLiteral("autotune")), before + 1);
    QTest::qWait(100);   // its reply is read
}

// How many times `spy` (on tuneStateSent) saw `tune`.
int countEmits(const QSignalSpy& spy, bool tune)
{
    int n = 0;
    for (const QList<QVariant>& args : spy) {
        if (args.at(0).toBool() == tune) {
            ++n;
        }
    }
    return n;
}

// The tuner's tune on (and its tune off) take nothing: the holder keeps
// transmit and nothing keys.
void tuneOnTakesNothing(Core& core, FakeTuner& tuner, const QByteArray& holderId,
                        int waitMs = 500)
{
    tuner.lan.send(QStringLiteral("transmit tune on"));
    QTest::qWait(waitMs);
    QVERIFY(!core.model->moxController()->isMox());
    QVERIFY(!core.model->isTune());
    QVERIFY(!core.model->isTgxlAutotuneInProgress());
    QVERIFY(core.server->transmitHolder()->isHeldBy(holderId));
}

// The tuner's tune on is its own TUNE: it takes and keys; its tune off
// ends it.
void tuneOnTakesAndKeys(Core& core, FakeTuner& tuner)
{
    tuner.lan.send(QStringLiteral("transmit tune on"));
    QTRY_VERIFY(core.model->moxController()->isMox());
    QVERIFY(core.server->transmitHolder()->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
    tuner.lan.send(QStringLiteral("transmit tune off"));
    QTRY_COMPARE(core.model->moxController()->state(), MoxState::Rx);
    QTRY_VERIFY(!core.model->isTune());
}

// Device A holds transmit, unkeyed, after its own app TUNE, which the
// tuner answered as the pcap shows (its tune on, its sweep, its tune off).
void deviceHoldsAfterItsTune(Core& core, FakeTuner& tuner, LoopbackTransport* appA)
{
    MoxController* mox = core.model->moxController();
    QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
    QTRY_VERIFY(mox->isMox());
    QTRY_COMPARE_WITH_TIMEOUT(tuner.count(QStringLiteral("autotune")), 1, 3000);
    tuner.lan.send(QStringLiteral("transmit tune on"));
    tuner.push(QStringLiteral("S0|state tuning=1"));
    QTest::qWait(100);
    QVERIFY(mox->isMox());   // the answer is an echo of this cycle
    tuner.lan.send(QStringLiteral("transmit tune off"));
    tuner.push(QStringLiteral("S0|state tuning=0"));
    QTRY_COMPARE(mox->state(), MoxState::Rx);
    QTRY_VERIFY_WITH_TIMEOUT(!core.model->isTune(), 5000);
    QVERIFY(!core.model->isTgxlAutotuneInProgress());
    QTRY_VERIFY(!tuner.lan.tuneSeen());   // and its echo of tune=0 is sent
    // PR 670 fix wave 4: the sweep's end (tuning=0, on the tuner's own
    // :9010 link) is read before anything presses again; read after a
    // press, it would end the press's cycle as that cycle's sweep end.
    QTRY_VERIFY(!core.model->tunerModel()->isTuning());
}

// Device A's plain TUN (no autotune), on and off, short; it then holds
// transmit, unkeyed.
void plainTuneBy(Core& core, FakeTuner& tuner, LoopbackTransport* app)
{
    MoxController* mox = core.model->moxController();
    QVERIFY(core.invoke(app, "tx.tune", {kOn}).value(QStringLiteral("accepted")).toBool());
    QTRY_VERIFY(core.model->isTune());
    QTRY_VERIFY(tuner.lan.tuneSeen());
    QVERIFY(core.invoke(app, "tx.tune", {kOff}).value(QStringLiteral("accepted")).toBool());
    QTRY_COMPARE(mox->state(), MoxState::Rx);
    QTRY_VERIFY(!core.model->isTune());
    QTRY_VERIFY(!tuner.lan.tuneSeen());
    QTest::qWait(100);
}

// Tune-ended lane: the tuneEnded notices `app` was sent.
QList<QJsonObject> tuneEndedNotices(const LoopbackTransport* app)
{
    QList<QJsonObject> found;
    for (const QJsonObject& n : ofType(app->received(), QStringLiteral("notice"))) {
        if (n.value(QStringLiteral("kind")).toString() == QStringLiteral("tuneEnded")) {
            found.append(n);
        }
    }
    return found;
}

// Tune-ended lane: the Power Genius reports operating, so a device's cycle
// waits for its standby with nothing keyed.
void ampOperating(Core& core)
{
    PgxlConnection* amp = core.model->pgxlConnection();
    amp->injectLineForTesting(QStringLiteral("V3.8.9"));
    amp->injectLineForTesting(QStringLiteral("R1|0|state=OPERATE"));
}

// Tune-ended lane: station VOX armed by `device`, which holds transmit (as
// tst_station_multi_session's armVoxAsDevice), so its key is the holder's.
void armVoxAsHolder(Core& core, LoopbackTransport* app, const Device& device, quint32 writeId)
{
    const QByteArray id = device.key.fingerprint();
    QVERIFY(core.server->transmitHolder()->isHeldBy(id));
    core.model->openRemoteMicLine(id);
    app->sendText(SessionMessages::encode(SessionMessages::propertyWrite(
        "transmit", {MirrorUpdate{0, "voxEnabled", MirrorWireKind::Bool, QVariant(true)}},
        writeId)));
    QTRY_VERIFY(!propertyResult(app, writeId).isEmpty());
    const QJsonObject result =
        propertyResult(app, writeId).value(QStringLiteral("results")).toArray().first().toObject();
    QVERIFY2(result.value(QStringLiteral("accepted")).toBool(),
             qPrintable(result.value(QStringLiteral("reason")).toString()));
    core.model->setRemoteMicVoxArmed(id, true);
}

// The transmit slice on 144H.
void putOnTransverter(Core& core, SliceModel* slice, TransmitThrough through)
{
    Transverter t;
    t.used = true;
    t.enabled = true;
    t.name = QStringLiteral("144H");
    t.beginMhz = 144.0;
    t.endMhz = 146.0;
    t.loMhz = 116.0;
    t.txThrough = through;
    QVERIFY(core.model->transverterTable().setSlot(0, t));
    slice->setFrequency(144'200'000.0);
    QCOMPARE(slice->transverterSlot(), 0);
}

// PR 670 fix wave: the tuner's own TUNE, with another device holding
// transmit: it takes and keys.
void tunerPressTakes(Core& core, FakeTuner& tuner)
{
    // PR 670 fix wave 4: the last sweep's tuning=0 is read first (see
    // deviceHoldsAfterItsTune).
    QTRY_VERIFY(!core.model->tunerModel()->isTuning());
    tuner.push(QStringLiteral("S0|state tuning=1"));
    tuner.lan.send(QStringLiteral("transmit tune on"));
    QTRY_VERIFY(core.model->moxController()->isMox());
    QVERIFY(core.server->transmitHolder()->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
    QVERIFY(core.server->hasTunerLoanForTest());
}

// The tuner lets its TUNE go: its tune off, its sweep's end.
void tunerLetsGo(FakeTuner& tuner)
{
    tuner.lan.send(QStringLiteral("transmit tune off"));
    tuner.push(QStringLiteral("S0|state tuning=0"));
}

// PR 670 fix wave (I1): device `id`'s own Tuner Genius tune (its
// tx.tunerTune's cycle) runs while the give-back's recheck is pending, and
// a recheck sees it in progress. Deterministic: the give-back is held
// (setTunerLoanHeldForTest) through the tuner's tune off, the device's
// cycle starts once the radio is back in receive and TUN is off, and the
// recheck runs at once in the same turn (recheckTunerLoanForTest), so no
// timer or machine stall can come between. The amplifier operating, the
// device's cycle waits for its standby with nothing keyed.
void deviceTuneOverlapsTheGiveBack(Core& core, FakeTuner& tuner, const QByteArray& id)
{
    MoxController* mox = core.model->moxController();
    core.server->setTunerLoanHeldForTest(true);
    tunerLetsGo(tuner);
    QTRY_COMPARE(mox->state(), MoxState::Rx);
    QTRY_VERIFY(!core.model->isTune());
    QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
    QVERIFY(core.server->hasTunerLoanForTest());
    ampOperating(core);
    KeyerIdentity keyer;
    keyer.deviceId = id;
    keyer.source = PttMode::Manual;
    QString why;
    QVERIFY2(core.model->startTgxlAutotuneFor(keyer, &why), qPrintable(why));
    QVERIFY(core.model->isTgxlAutotuneInProgress());
    QCOMPARE(core.model->tgxlAutotuneDeviceId(), id);
    core.server->recheckTunerLoanForTest();
    QVERIFY(core.server->tunerLoanWaitedOnAnotherCycleForTest());
    QVERIFY(core.server->hasTunerLoanForTest());
    QVERIFY(core.server->transmitHolder()->isHeldBy(
        QByteArray(KeyerIdentity::kStationDeviceId)));
}

// Tune-ended lane: the ends of a device's cycle before its carrier keyed.
enum class UnkeyedEnd {
    TunerDisconnected,
    TunerLetGo,
    ReceiveOnly,
    OnAir,
    CarrierRefused,
    TransmitTaken,
    LinkLost,
    NoReasonGiven,
};

} // namespace

Q_DECLARE_METATYPE(UnkeyedEnd)

class TgxlCoreTuneTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { g_previousHandler = qInstallMessageHandler(quietUnopenedSockets); }
    void cleanupTestCase() { qInstallMessageHandler(g_previousHandler); }

    void deviceAutotuneWaitsForTxReadyAndRfGate_data()
    {
        QTest::addColumn<bool>("grantFirst");
        QTest::addColumn<bool>("loseInterlockListener");
        QTest::newRow("grant before txReady") << true << false;
        QTest::newRow("txReady before grant") << false << false;
        QTest::newRow("interlock fallback before txReady") << true << true;
    }

    // A TRANSMITTING interlock frame alone cannot prove the carrier can
    // flow. Exercise the production RF-gate wiring, not a second copy of
    // its two-signal condition, and record it at the real :9010 boundary.
    // The injected channel has no radio/WDSP lane: this observes the Core's
    // gate, not RF power or the tuner's coupler threshold.
    void deviceAutotuneWaitsForTxReadyAndRfGate()
    {
        QFETCH(bool, grantFirst);
        QFETCH(bool, loseInterlockListener);
        Core core;
        allowTransmit(core);
        MoxController* mox = core.model->moxController();
        mox->setTimerIntervals(loseInterlockListener ? 2200 : (grantFirst ? 800 : 0),
                              0, 0, 0, 0, 0);
        core.model->setTuneOffSettleMsForTest(0);
        TxChannel tx{WdspEngine::kTxChannelId};
        core.model->injectTxChannelForTest(&tx);
        core.model->wireTxChannelKeyingForTest();
        const auto detachTx = qScopeGuard([&]() {
            tx.closeRfGate();
            core.model->injectTxChannelForTest(nullptr);
        });
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        tuner.lan.echo = LanClient::Echo::Off;
        QVERIFY(startTuner(core, tuner));
        SmartSdrApiListener* listener = core.model->smartSdrListener();
        tuner.lan.send(QStringLiteral("interlock create type=AMP name=TG serial=TEST valid_antennas=1"));
        QTRY_VERIFY(listener->hasInterlockedAmp());
        QSignalSpy ready(mox, &MoxController::txReady);
        QSignalSpy grants(listener, &SmartSdrApiListener::interlockGranted);
        QList<QPair<bool, bool>> atAutotune;
        QObject observation;
        connect(&tuner, &FakeTuner::commandReceived, &observation, [&](const QString& command) {
            if (command == QLatin1String("autotune")) {
                atAutotune.append({!ready.isEmpty(), tx.isRfGateOpen()});
            }
        });

        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QVERIFY(core.model->isTgxlAutotuneInProgress());
        if (grantFirst) {
            QVERIFY(ready.isEmpty());
        } else {
            QTRY_COMPARE(ready.count(), 1);
        }
        QVERIFY(!tx.isRfGateOpen());
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
        if (loseInterlockListener) {
            // Stop only the LAN listener, cancelling its lenient 500 ms
            // interlock grant. The :9010 tuner connection stays up, so the
            // orchestration's 1.5 s fallback is reached without txReady.
            listener->stop();
            QVERIFY(core.model->tgxlConnection()->isConnected());
            QTimer deadline;
            deadline.setSingleShot(true);
            deadline.setTimerType(Qt::PreciseTimer);
            QSignalSpy elapsed(&deadline, &QTimer::timeout);
            deadline.start(1700);
            QTRY_VERIFY_WITH_TIMEOUT(!elapsed.isEmpty() || !atAutotune.isEmpty(), 2500);
            QCOMPARE(grants.count(), 0);
            QVERIFY(ready.isEmpty());
            QVERIFY(!tx.isRfGateOpen());
            QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
            QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
            QTRY_COMPARE(mox->state(), MoxState::Rx);
            return;
        }
        tuner.lan.send(QStringLiteral("interlock ready 1"));
        QTRY_COMPARE(grants.count(), 1);
        if (grantFirst) {
            QVERIFY(ready.isEmpty());
            QVERIFY(!tx.isRfGateOpen());
        }
        QTRY_COMPARE_WITH_TIMEOUT(atAutotune.size(), 1, 3000);
        QVERIFY2(atAutotune.first().first, "autotune arrived before the real MoxController txReady");
        QVERIFY2(atAutotune.first().second, "autotune arrived while the production TX RF gate was closed");
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 1);
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE(mox->state(), MoxState::Rx);
    }

    // Both prerequisites can arrive while the real control lane is still
    // stopped: setRunningAsync has only queued the gate-opening job. The
    // tune command must wait for that actual opening and its own settle.
    void deviceAutotuneSettlesAfterDelayedLaneRfGateOpening_data()
    {
        QTest::addColumn<bool>("ampHold");
        QTest::newRow("lane delayed") << false;
        QTest::newRow("amplifier hold then lane delayed") << true;
    }
    void deviceAutotuneSettlesAfterDelayedLaneRfGateOpening()
    {
        QFETCH(bool, ampHold);
        Core core;
        allowTransmit(core);
        core.model->setTuneOffSettleMsForTest(0);
        core.model->moxController()->setTimerIntervals(ampHold ? 300 : 0, 0, 0, 0, 0, 0);
        DspControlThread lane(DspLane::Transmit);
        TxChannel tx{WdspEngine::kTxChannelId};
        tx.setControlLane(&lane);
        core.model->injectTxChannelForTest(&tx);
        core.model->wireTxChannelKeyingForTest();
        const auto nowNs = []() -> qint64 {
            return std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
        };
        std::atomic<qint64> openedNs{-1};
        tx.setRfGateObserverForTest([&openedNs, nowNs](bool open) {
            if (open) {
                openedNs.store(nowNs(), std::memory_order_release);
            }
        });
        const auto detachTx = qScopeGuard([&]() {
            // Invalidate any queued on before draining, including on an
            // early QtTest assertion return. Keep the channel and observer
            // alive until the real lane has drained and joined.
            tx.closeRfGate();
            lane.start();
            lane.stop();
            tx.setRfGateObserverForTest({});
            tx.setControlLane(nullptr);
            core.model->injectTxChannelForTest(nullptr);
        });
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        tuner.lan.echo = LanClient::Echo::Off;
        QVERIFY(startTuner(core, tuner));
        SmartSdrApiListener* listener = core.model->smartSdrListener();
        tuner.lan.send(QStringLiteral("interlock create type=AMP name=TG serial=TEST valid_antennas=1"));
        QTRY_VERIFY(listener->hasInterlockedAmp());
        QSignalSpy ready(core.model->moxController(), &MoxController::txReady);
        QSignalSpy grants(listener, &SmartSdrApiListener::interlockGranted);
        if (ampHold) {
            core.model->pgxlConnection()->injectLineForTesting(QStringLiteral("V3.8.9"));
            core.model->pgxlConnection()->injectLineForTesting(QStringLiteral("R1|0|state=STANDBY"));
        }
        qint64 commandNs = -1;
        qint64 openedAtCommandNs = -1;
        bool gateAtCommand = false;
        QObject observation;
        connect(&tuner, &FakeTuner::commandReceived, &observation, [&](const QString& command) {
            if (command == QLatin1String("autotune")) {
                commandNs = nowNs();
                openedAtCommandNs = openedNs.load(std::memory_order_acquire);
                gateAtCommand = tx.isRfGateOpen();
            }
        });
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        if (ampHold) {
            // A pre-existing changeover correctly refuses the tune. Start
            // the cycle first, then introduce the hold before txReady.
            QVERIFY(ready.isEmpty());
            core.model->pgxlConnection()->sendCommand(QStringLiteral("operate=0"));
            QVERIFY(core.model->ampChangingOver());
        }
        QTRY_COMPARE(ready.count(), 1);
        tuner.lan.send(QStringLiteral("interlock ready 1"));
        QTRY_COMPARE(grants.count(), 1);
        QVERIFY(!tx.isRfGateOpen());
        QCOMPARE(openedNs.load(std::memory_order_acquire), qint64(-1));

        QTimer deadline;
        deadline.setSingleShot(true);
        deadline.setTimerType(Qt::PreciseTimer);
        QSignalSpy elapsed(&deadline, &QTimer::timeout);
        deadline.start(200);
        QTRY_VERIFY_WITH_TIMEOUT(!elapsed.isEmpty() || tuner.count(QStringLiteral("autotune")) > 0, 1000);
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
        QVERIFY(!tx.isRfGateOpen());
        QCOMPARE(openedNs.load(std::memory_order_acquire), qint64(-1));

        lane.start();
        if (ampHold) {
            QVERIFY(lane.waitIdleForTest(1000));
            QVERIFY(!tx.isRfGateOpen());
            QCOMPARE(openedNs.load(std::memory_order_acquire), qint64(-1));
            QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
            core.model->pgxlConnection()->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
        }
        QTRY_VERIFY(openedNs.load(std::memory_order_acquire) >= 0);
        QTRY_COMPARE_WITH_TIMEOUT(tuner.count(QStringLiteral("autotune")), 1, 2000);
        QVERIFY(gateAtCommand);
        QVERIFY(openedAtCommandNs >= 0);
        QVERIFY2(commandNs - openedAtCommandNs >= 150'000'000,
                 "autotune arrived less than 150 ms after the lane actually opened the RF gate");
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE(core.model->moxController()->state(), MoxState::Rx);
    }

    void cancelledCycleSettleCannotAutotuneNextCycle_data()
    {
        QTest::addColumn<bool>("waitForStandby");
        QTest::newRow("next cycle waits for PGXL standby") << true;
        QTest::newRow("next cycle waits for interlock") << false;
    }

    // Cycle A gets the interlock grant and arms its settle. End A and
    // start B before that settle fires; A's callback must not send B an
    // autotune while B has no carrier gate (standby or interlock pending).
    // The settle is lengthened here (release: 150 ms) so this setup cannot
    // outrun it under load, and the test waits for A's actual callback
    // rather than a wall-clock guess at when it fires. 450 ms stays below
    // every bound that can end B or open its gate: the listener's 500 ms
    // interlock ACK timeout (a coarse timer, so as early as 475 ms) and
    // the 1.5 s PGXL standby wait. The listener's 400 ms interlock repeat
    // can fire first, but it only resends the state and cannot end B. A's
    // settle, armed earlier with a shorter interval, therefore always
    // comes due before any of those bounds. B's state is recorded at that
    // moment and checked.
    void cancelledCycleSettleCannotAutotuneNextCycle()
    {
        QFETCH(bool, waitForStandby);
        Core core;
        allowTransmit(core);
        core.model->setTuneOffSettleMsForTest(0);
        constexpr int kSettleMs = 450;
        core.model->setTgxlRfSettleMsForTest(kSettleMs);
        TxChannel tx{WdspEngine::kTxChannelId};
        // Each settle callback: whether it found its cycle stale, and the
        // next cycle's state at that moment. `autotunesAfter` is read by a
        // queued call, so after the callback itself has returned.
        struct Settle {
            bool stale{false};
            bool cycleInProgress{false};
            bool rfGateOpen{true};
            int autotunesAtStart{-1};
            int autotunesAfter{-1};
        };
        QList<Settle> settles;
        QObject observation;
        QSignalSpy autotunes(core.model->tgxlConnection(), &TgxlConnection::autotuneSent);
        core.model->setTgxlSettleFiredObserverForTest([&](quint64, bool stale) {
            settles.append({stale, core.model->isTgxlAutotuneInProgress(), tx.isRfGateOpen(),
                            static_cast<int>(autotunes.count()), -1});
            const qsizetype at = settles.size() - 1;
            QMetaObject::invokeMethod(&observation, [&settles, &autotunes, at]() {
                settles[at].autotunesAfter = static_cast<int>(autotunes.count());
            }, Qt::QueuedConnection);
        });
        core.model->injectTxChannelForTest(&tx);
        core.model->wireTxChannelKeyingForTest();
        const auto detachTx = qScopeGuard([&]() {
            core.model->setTgxlSettleFiredObserverForTest({});
            tx.closeRfGate();
            core.model->injectTxChannelForTest(nullptr);
        });
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        tuner.lan.echo = LanClient::Echo::Off;
        QVERIFY(startTuner(core, tuner));
        SmartSdrApiListener* listener = core.model->smartSdrListener();
        // Establish transport before A's settle window. Register
        // only after A stops, so B has a genuinely unacknowledged amp.
        LanClient waitingAmp;
        if (!waitForStandby) {
            QVERIFY(waitingAmp.connectTo(QHostAddress::LocalHostIPv6, listener->serverPort()));
            QVERIFY(QTest::qWaitFor([&]() { return waitingAmp.greeted(); }, 1000));
        }
        tuner.lan.send(QStringLiteral("interlock create type=AMP name=TG serial=TEST valid_antennas=1"));
        QTRY_VERIFY(listener->hasInterlockedAmp());
        MoxController* mox = core.model->moxController();
        QSignalSpy ready(mox, &MoxController::txReady);
        QSignalSpy grants(listener, &SmartSdrApiListener::interlockGranted);
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QVERIFY(QTest::qWaitFor([&ready]() { return ready.count() == 1; }, 1000));
        QVERIFY(!tx.isRfGateOpen());
        tuner.lan.send(QStringLiteral("interlock ready 1"));
        QVERIFY(QTest::qWaitFor([&grants]() { return grants.count() == 1; }, 1000));
        QVERIFY(tx.isRfGateOpen());

        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
        QVERIFY(QTest::qWaitFor([mox]() { return mox->state() == MoxState::Rx; }, 1000));
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QVERIFY(!tx.isRfGateOpen());
        if (waitForStandby) {
            ampOperating(core);
        } else {
            // The listener preserves A's recent pre-ACK for 500 ms. A
            // second real participant must withhold its ACK to hold B.
            const int registration = waitingAmp.send(QStringLiteral(
                "interlock create type=AMP name=WAIT serial=WAIT valid_antennas=1"));
            QVERIFY(QTest::qWaitFor([&]() { return !waitingAmp.response(registration).isEmpty(); }, 1000));
            QCOMPARE(waitingAmp.response(registration), QStringLiteral("R%1|0|2").arg(registration));
        }
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QVERIFY(core.model->isTgxlAutotuneInProgress());
        QCOMPARE(core.model->tgxlAutotuneDeviceId(), a.key.fingerprint());
        QVERIFY(!tx.isRfGateOpen());
        if (waitForStandby) {
            QCOMPARE(mox->state(), MoxState::Rx);
            QCOMPARE(ready.count(), 1);
        } else {
            QVERIFY(QTest::qWaitFor([&ready]() { return ready.count() == 2; }, 1000));
        }
        // B started while A's settle was still armed: its callback has not
        // run yet, so it can only run against cycle B.
        QVERIFY2(settles.isEmpty(), "test setup missed cycle A's settle window");
        QCOMPARE(autotunes.count(), 0);
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);

        // Wait for A's own settle callback to have run and returned, not a
        // wall-clock deadline. At that moment B was current with its gate
        // closed; the callback found its cycle stale and sent nothing.
        // `autotunes` records the Core's own write of the command, so it
        // does not depend on the socket delivering it to the fake tuner.
        QVERIFY(QTest::qWaitFor([&settles]() {
            return !settles.isEmpty() && settles.first().autotunesAfter >= 0;
        }, kSettleMs + 3000));
        QCOMPARE(settles.size(), 1);
        const Settle settleA = settles.first();
        QVERIFY2(settleA.stale, "cycle A's settle callback ran as if A were current");
        QVERIFY2(settleA.cycleInProgress, "cycle B ended before A's settle callback ran");
        QVERIFY2(!settleA.rfGateOpen, "cycle B's RF gate was open when A's settle callback ran");
        QCOMPARE(settleA.autotunesAtStart, 0);
        QCOMPARE(settleA.autotunesAfter, 0);
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
        // B's own bound can end it in the same timer pass under load; then
        // there is nothing left to stop.
        if (core.model->isTgxlAutotuneInProgress()) {
            QVERIFY(!tx.isRfGateOpen());
            QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
        }
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QCOMPARE(autotunes.count(), 0);
    }

    void noTxChannelRefusesDeviceAutotuneWithoutKeying()
    {
        Core core; // Explicit null-channel fixture; do not adapt this case.
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        const QJsonObject answer = core.invoke(appA, "tx.tunerTune", {kOn});
        QVERIFY(!answer.value(QStringLiteral("accepted")).toBool());
        QCOMPARE(answer.value(QStringLiteral("reason")).toString(),
                 QStringLiteral("The Core could not start the tune carrier."));
        QCOMPARE(core.model->moxController()->state(), MoxState::Rx);
        QVERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
    }

    void pendingLaneCompletionCannotAutotuneAfterEnding_data()
    {
        QTest::addColumn<int>("ending");
        QTest::newRow("own stop") << 0;
        QTest::newRow("Stop All TX") << 1;
        QTest::newRow("receive only") << 2;
        QTest::newRow("transmit taken") << 3;
        QTest::newRow("tuner disconnected") << 4;
        QTest::newRow("device disconnected") << 5;
    }
    void pendingLaneCompletionCannotAutotuneAfterEnding()
    {
        QFETCH(int, ending);
        TuningCore core;
        allowTransmit(core);
        core.model->setTuneOffSettleMsForTest(0);
        DspControlThread lane(DspLane::Transmit);
        core.tx.setControlLane(&lane);
        const auto stopLane = qScopeGuard([&]() {
            core.tx.closeRfGate();
            lane.start();
            lane.stop();
            core.tx.setControlLane(nullptr);
        });
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        LoopbackTransport* appB = core.signIn(b, kTransmitter);
        QVERIFY(admitted(appA));
        QVERIFY(admitted(appB));
        FakeTuner tuner;
        tuner.lan.echo = LanClient::Echo::Off;
        QVERIFY(startTuner(core, tuner));
        SmartSdrApiListener* listener = core.model->smartSdrListener();
        tuner.lan.send(QStringLiteral("interlock create type=AMP name=TG serial=TEST valid_antennas=1"));
        QTRY_VERIFY(listener->hasInterlockedAmp());
        QSignalSpy ready(core.model->moxController(), &MoxController::txReady);
        QSignalSpy grants(listener, &SmartSdrApiListener::interlockGranted);
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE(ready.count(), 1);
        tuner.lan.send(QStringLiteral("interlock ready 1"));
        QTRY_COMPARE(grants.count(), 1);
        QVERIFY(!core.tx.isRfGateOpen());
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);

        switch (ending) {
        case 0:
            QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
            break;
        case 1:
            core.model->stopAllTx(QStringLiteral("Test stop"));
            break;
        case 2:
            core.model->setReceiveOnlyStationPolicy(true);
            break;
        case 3: {
            const QJsonObject ask = core.invoke(appB, "tx.take", {});
            QCOMPARE(ask.value(QStringLiteral("reason")).toString(),
                     QStringLiteral("Waiting for you to confirm."));
            QTRY_VERIFY(!ofType(appB->received(), QStringLiteral("confirm.request")).isEmpty());
            const QJsonObject question = ofType(appB->received(), QStringLiteral("confirm.request")).last();
            const QJsonObject took = core.invoke(appB, "confirm.proceed",
                {int64("id", question.value(QStringLiteral("id")).toInteger()), int64("choice", -1)});
            QVERIFY(took.value(QStringLiteral("accepted")).toBool());
            break;
        }
        case 4:
            tuner.dropLink();
            QTRY_VERIFY(!core.model->tgxlConnection()->isConnected());
            break;
        case 5:
            appA->closeLink(QStringLiteral("Test disconnect"));
            QTRY_VERIFY(!appA->isOpen());
            break;
        }
        lane.start();
        QTRY_VERIFY_WITH_TIMEOUT(!core.model->isTgxlAutotuneInProgress(), 4000);
        QTRY_COMPARE(core.model->moxController()->state(), MoxState::Rx);
        QVERIFY(!core.tx.isRfGateOpen());
        if (ending == 3) {
            QVERIFY(core.server->transmitHolder()->isHeldBy(b.key.fingerprint()));
        }
        QTimer deadline;
        deadline.setSingleShot(true);
        deadline.setTimerType(Qt::PreciseTimer);
        QSignalSpy elapsed(&deadline, &QTimer::timeout);
        deadline.start(200);
        QTRY_VERIFY_WITH_TIMEOUT(!elapsed.isEmpty() || tuner.count(QStringLiteral("autotune")) > 0, 1000);
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
    }

    // A long but bounded ready wait must not consume the tuner's 3 s
    // sweep-start observation before the command was even submitted.
    void softwareSweepTimeoutStartsAtCommandSubmission()
    {
        TuningCore core;
        allowTransmit(core);
        core.model->setTuneOffSettleMsForTest(0);
        core.model->moxController()->setTimerIntervals(1700, 0, 0, 0, 0, 0);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        tuner.lan.echo = LanClient::Echo::Off;
        QVERIFY(startTuner(core, tuner));
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE_WITH_TIMEOUT(tuner.count(QStringLiteral("autotune")), 1, 3000);
        QTimer deadline;
        deadline.setSingleShot(true);
        deadline.setTimerType(Qt::PreciseTimer);
        QSignalSpy elapsed(&deadline, &QTimer::timeout);
        deadline.start(1500); // Past 3 s from key request, before 3 s from send.
        QTRY_VERIFY_WITH_TIMEOUT(!elapsed.isEmpty() || !core.model->isTgxlAutotuneInProgress(), 2000);
        QVERIFY(core.model->isTgxlAutotuneInProgress());
        QVERIFY(core.model->isTune());
        QVERIFY(core.tx.isRfGateOpen());
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 1); // The 1.5 s retry cannot duplicate it.
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE(core.model->moxController()->state(), MoxState::Rx);
    }

    // An ending observer may immediately retry after unkeying the old
    // carrier. The old readiness deadline must not stop that new cycle.
    void readinessTimeoutCannotUnkeyAReentrantReplacementCycle()
    {
        TuningCore core;
        allowTransmit(core);
        core.model->setTuneOffSettleMsForTest(0);
        core.model->moxController()->setTimerIntervals(4000, 0, 0, 0, 0, 0);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        tuner.lan.echo = LanClient::Echo::Off;
        QVERIFY(startTuner(core, tuner));
        bool retried = false;
        bool replacementAccepted = false;
        bool returnedToRx = false;
        bool gateClosedAtEnding = false;
        QString endedReason;
        QObject observation;
        connect(core.model.get(), &RadioModel::tgxlAutotuneEnded, &observation,
                [&](const QByteArray&, const QString& reason) {
            if (retried) {
                return;
            }
            retried = true;
            endedReason = reason;
            gateClosedAtEnding = !core.tx.isRfGateOpen();
            core.model->setTune(false);
            // Complete the real zero-delay walk in this observer's nested
            // event loop, then retry before the old timeout returns.
            returnedToRx = QTest::qWaitFor([&]() {
                return core.model->moxController()->state() == MoxState::Rx;
            }, 1000);
            if (!returnedToRx) {
                return;
            }
            core.model->moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
            replacementAccepted = core.invoke(appA, "tx.tunerTune", {kOn})
                                      .value(QStringLiteral("accepted")).toBool();
        });
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY_WITH_TIMEOUT(retried, 4000);
        QCOMPARE(endedReason, RadioModel::tunerTuneEndedReason(RadioModel::TunerTuneEnd::CarrierNotStarted));
        QVERIFY(gateClosedAtEnding);
        QVERIFY2(returnedToRx, "The ending observer's bounded real unkey walk did not reach receive");
        QVERIFY(replacementAccepted);
        QTRY_COMPARE_WITH_TIMEOUT(tuner.count(QStringLiteral("autotune")), 1, 1000);
        QVERIFY(core.model->isTgxlAutotuneInProgress());
        QVERIFY(core.model->isTune());
        QVERIFY(core.tx.isRfGateOpen());
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE(core.model->moxController()->state(), MoxState::Rx);
    }

    // Bug 2 replay, with JJ's ruling (2026-09-30): a device holds transmit
    // after its own tune; the operator presses the tuner's front-panel
    // TUNE, which arrives as its `transmit tune on` (before its interlock
    // ready, 23:30:16.249). It takes transmit as the radio's own PTT does
    // (ruling 8.9) and keys the tune carrier once the take ends; the
    // device is told; the Core sends no autotune of its own.
    void hardwareTuneTakesFromTheHolderAndKeys()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();
        QVERIFY(holder->isHeldBy(a.key.fingerprint()));
        appA->clearReceived();

        tuner.push(QStringLiteral("S0|state tuning=1"));
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(core.model->isTgxlAutotuneInProgress());
        QTRY_VERIFY(core.model->isTune());
        QTRY_VERIFY(mox->isMox());
        QVERIFY(holder->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
        QCOMPARE(holder->holder()->source, TransmitHolder::Source::RadioPtt);

        QTRY_VERIFY(!ofType(appA->received(), QStringLiteral("notice")).isEmpty());
        const QJsonObject notice = ofType(appA->received(), QStringLiteral("notice")).last();
        QCOMPARE(notice.value(QStringLiteral("kind")).toString(), QStringLiteral("transmitTaken"));
        QCOMPARE(notice.value(QStringLiteral("bySource")).toString(), QStringLiteral("radioPtt"));
        QCOMPARE(notice.value(QStringLiteral("byName")).toString(), QStringLiteral("Radio"));

        tuner.lan.send(QStringLiteral("transmit tune off"));
        tuner.push(QStringLiteral("S0|state tuning=0"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 1);   // only the device's

        // TGXL tune lane (JJ, 2026-10-26): the tune only borrowed transmit.
        // It goes back to the device when the cycle ends, and its key is
        // admitted again.
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        QCOMPARE(holder->holder()->source, TransmitHolder::Source::Device);
        QVERIFY(holder->keyRefusalFor(a.key.fingerprint()).isEmpty());
    }

    // Another take while the tuner's TUNE runs stands: the end of the cycle
    // gives nothing back over it. PR 670 fix wave (minor 1): the take is
    // B's own tx.take, and the test waits for the give-back to have run.
    void aTakeDuringTheTunersTuneStands()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        LoopbackTransport* appB = core.signIn(b, kTransmitter);
        QVERIFY(admitted(appA));
        QVERIFY(admitted(appB));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        tunerPressTakes(core, tuner);
        // B was shown the station holding, on the air: its take is at once.
        const qint64 epoch = qint64(holder->epoch());
        QTRY_COMPARE(latest(appB->received(), QStringLiteral("txState"),
                            QStringLiteral("holderEpoch")).toInteger(),
                     epoch);
        const MirrorUpdate shownKeyed{0, "shownKeyed", MirrorWireKind::Bool, QVariant(true)};
        const QJsonObject take =
            core.invoke(appB, "tx.take", {int64("holderEpoch", epoch), shownKeyed});
        QVERIFY2(take.value(QStringLiteral("accepted")).toBool(),
                 qPrintable(take.value(QStringLiteral("reason")).toString()));
        QTRY_VERIFY(holder->isHeldBy(b.key.fingerprint()));
        tunerLetsGo(tuner);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        QTRY_VERIFY(!core.server->hasTunerLoanForTest());
        QVERIFY(holder->isHeldBy(b.key.fingerprint()));
    }

    // On a hosting desktop the tuner's TUNE keys the desktop's active slice
    // (ruling 8.11), moving the flag off the device's slice; the flag goes
    // back there with the device's transmit when the cycle ends.
    void theTunersTuneGivesTheFlagBackOnAHostingDesktop()
    {
        TuningCore core;
        core.model->configureStreamPool(3, 5, 192000);
        allowTransmit(core);
        const QByteArray station = SliceOwnership::stationDevice();
        core.server->deviceSessions()->registerHostingDevice(station, QStringLiteral("Mac"),
                                                             QStringLiteral("Mac"));
        core.server->setStationDeviceWords(QStringLiteral("Mac"), QStringLiteral("Mac"));
        // A hosting desktop takes its notices (Slice control plan Task 10),
        // which makes it a keyer that shares slices.
        core.server->setStationNoticeHandler([](const SessionMessage&) {});
        SliceOwnership* ownership = core.model->sliceOwnership();
        if (!ownership->adoptUnowned(station).isEmpty()) {
            core.model->setActiveSliceByIdFor(station, ownership->activeFor(station));
        }
        const int desktopSlice = ownership->activeRxFor(station);
        QVERIFY(desktopSlice >= 0);
        const QHash<QByteArray, int> sharesTx{
            {"deviceAuth", 1}, {"sessionHolder", 1}, {"sliceAccess", 2}, {"remoteTx", 1}};
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, sharesTx);
        QVERIFY(admitted(appA));
        if (ownership->ownedBy(a.key.fingerprint()).isEmpty()) {
            core.invoke(appA, "addSlice", {utf8("initialPanId", QString())});
        }
        QVERIFY(!ownership->ownedBy(a.key.fingerprint()).isEmpty());
        const int p = ownership->ownedBy(a.key.fingerprint()).first();
        QVERIFY(p != desktopSlice);
        core.invoke(appA, "tx.take");
        TransmitHolder* holder = core.server->transmitHolder();
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        core.invoke(appA, "tx.setTxSlice", {int64("sliceId", p)});
        TxSliceArbiter* arbiter = core.model->txSliceArbiter();
        QTRY_COMPARE(arbiter->txBoundSliceId(), p);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();

        tuner.push(QStringLiteral("S0|state tuning=1"));
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(mox->isMox());
        QVERIFY(holder->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
        QCOMPARE(arbiter->txBoundSliceId(), desktopSlice);

        tuner.lan.send(QStringLiteral("transmit tune off"));
        tuner.push(QStringLiteral("S0|state tuning=0"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        QTRY_COMPARE(arbiter->txBoundSliceId(), p);
    }

    // PR 670 fix wave (I1): a device's own Tuner Genius tune that starts
    // before the give-back's recheck, its cycle ending with that device's
    // id, still gives transmit back when it ends.
    void aDevicesTuneOverlappingTheGiveBackStillGivesItBack()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        TransmitHolder* holder = core.server->transmitHolder();
        const QByteArray station(KeyerIdentity::kStationDeviceId);

        tunerPressTakes(core, tuner);
        deviceTuneOverlapsTheGiveBack(core, tuner, a.key.fingerprint());
        // Nothing goes back while the device's cycle runs.
        QVERIFY(holder->isHeldBy(station));
        QVERIFY(core.server->hasTunerLoanForTest());

        // The device's cycle ends (its own stop): its end gives it back.
        QVERIFY(core.model->cancelTgxlAutotuneFor(a.key.fingerprint()));
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        QCOMPARE(holder->holder()->source, TransmitHolder::Source::Device);
        QVERIFY(!core.server->hasTunerLoanForTest());
    }

    // PR 670 fix wave (I1): after a device's tune overlapped the give-back,
    // a second press of the tuner's TUNE starts its own loan: the flag goes
    // back to the slice it found, never to the slice of the earlier loan.
    void aSecondPressStartsItsOwnLoan()
    {
        TuningCore core;
        core.model->configureStreamPool(3, 5, 192000);
        allowTransmit(core);
        const QByteArray station = SliceOwnership::stationDevice();
        core.server->deviceSessions()->registerHostingDevice(station, QStringLiteral("Mac"),
                                                             QStringLiteral("Mac"));
        core.server->setStationDeviceWords(QStringLiteral("Mac"), QStringLiteral("Mac"));
        core.server->setStationNoticeHandler([](const SessionMessage&) {});
        SliceOwnership* ownership = core.model->sliceOwnership();
        if (!ownership->adoptUnowned(station).isEmpty()) {
            core.model->setActiveSliceByIdFor(station, ownership->activeFor(station));
        }
        const int desktopSlice = ownership->activeRxFor(station);
        QVERIFY(desktopSlice >= 0);
        const QHash<QByteArray, int> sharesTx{
            {"deviceAuth", 1}, {"sessionHolder", 1}, {"sliceAccess", 2}, {"remoteTx", 1}};
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, sharesTx);
        QVERIFY(admitted(appA));
        while (ownership->ownedBy(a.key.fingerprint()).size() < 2) {
            const qsizetype before = ownership->ownedBy(a.key.fingerprint()).size();
            core.invoke(appA, "addSlice", {utf8("initialPanId", QString())});
            QVERIFY(ownership->ownedBy(a.key.fingerprint()).size() > before);
        }
        const int p = ownership->ownedBy(a.key.fingerprint()).at(0);
        const int q = ownership->ownedBy(a.key.fingerprint()).at(1);
        QVERIFY(p != desktopSlice && q != desktopSlice);
        core.invoke(appA, "tx.take");
        TransmitHolder* holder = core.server->transmitHolder();
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        core.invoke(appA, "tx.setTxSlice", {int64("sliceId", p)});
        TxSliceArbiter* arbiter = core.model->txSliceArbiter();
        QTRY_COMPARE(arbiter->txBoundSliceId(), p);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        PgxlConnection* amp = core.model->pgxlConnection();

        // The first press, a device's tune overlapping its give-back.
        tunerPressTakes(core, tuner);
        QCOMPARE(arbiter->txBoundSliceId(), desktopSlice);
        deviceTuneOverlapsTheGiveBack(core, tuner, a.key.fingerprint());
        QVERIFY(core.model->cancelTgxlAutotuneFor(a.key.fingerprint()));
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        QTRY_COMPARE(arbiter->txBoundSliceId(), p);
        // The amplifier confirms standby, then the operate=1 the cycle's
        // end sent it.
        amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
        amp->injectLineForTesting(QStringLiteral("S0|status state=OPERATE"));
        QTRY_VERIFY(!core.model->ampChangingOver());

        // A moves its flag to q; the second press finds it there. The
        // amplifier operating again, its cycle waits for the standby.
        core.invoke(appA, "tx.setTxSlice", {int64("sliceId", q)});
        QTRY_COMPARE(arbiter->txBoundSliceId(), q);
        tuner.push(QStringLiteral("S0|state tuning=1"));
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(core.model->isTgxlAutotuneInProgress());
        amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
        QTRY_VERIFY(mox->isMox());
        QVERIFY(holder->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
        QCOMPARE(arbiter->txBoundSliceId(), desktopSlice);
        tunerLetsGo(tuner);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        QTRY_COMPARE(arbiter->txBoundSliceId(), q);
        QVERIFY(!core.server->hasTunerLoanForTest());
    }

    // PR 670 fix wave (I2): a station MOX key accepted on the tune's
    // carrier (MoxController::setMox(true), as a local key that does not
    // end the tune first) is the station's key: transmit stays with the
    // station when the tune ends. The desktop's MOX button ends the tune
    // first (theMoxButtonDuringTheTuneKeepsTransmit).
    void aStationMoxKeyOnTheCarrierKeepsTransmit()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        tunerPressTakes(core, tuner);
        mox->setMox(true);   // a station MOX key, on the tune's carrier
        QVERIFY(!core.server->hasTunerLoanForTest());
        tunerLetsGo(tuner);
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        mox->setMox(false);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(holder->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
    }

    // PR 670 fix wave (I2): the radio's own PTT pressed during the tune,
    // held as it ends, is the station's key too: transmit stays with the
    // station. (While the tune's manual key is up the press keys nothing,
    // as in Thetis's PollPTT; it keys once TUN is off.)
    void radioPttDuringTheTuneKeepsTransmit()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        tunerPressTakes(core, tuner);
        const quint64 epoch = holder->epoch();
        // Pressed during the tune, held as it ends: it keys once TUN is off.
        mox->onMicPttFromRadio(true);
        tunerLetsGo(tuner);
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        QTRY_VERIFY(!core.server->hasTunerLoanForTest());
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(holder->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
        mox->onMicPttFromRadio(false);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QVERIFY(holder->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
        // Transmit never went back to A (and was taken again by the press).
        QCOMPARE(holder->epoch(), epoch);
    }

    // PR 670 fix wave 3: the desktop's MOX button during the tune
    // (RadioModel::setMoxFromButton). Pressed on, it keys MOX on the tune's
    // carrier (MoxController::onMoxButton); pressed off, it ends the tune
    // (chkMOX_Click's else branch). The station keeps transmit.
    void theMoxButtonDuringTheTuneKeepsTransmit()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        tunerPressTakes(core, tuner);
        const quint64 epoch = holder->epoch();
        core.model->setMoxFromButton(true);
        QTRY_VERIFY(!core.server->hasTunerLoanForTest());
        core.model->setMoxFromButton(false);
        tunerLetsGo(tuner);
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(holder->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
        QCOMPARE(holder->epoch(), epoch);
    }

    // PR 670 fix wave 3: with a remote device's VOX armed (remoteVoxDevice),
    // a station PTT held across the tune's end still keeps transmit with
    // the station: only the VOX level is left out of the check.
    void aHeldPttWithARemoteVoxArmedKeepsTransmit()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        LoopbackTransport* appB = core.signIn(b, kTransmitter);
        QVERIFY(admitted(appA));
        QVERIFY(admitted(appB));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        tunerPressTakes(core, tuner);
        const quint64 epoch = holder->epoch();
        // B has VOX armed with its microphone line open.
        core.model->openRemoteMicLine(b.key.fingerprint());
        core.model->setRemoteMicVoxArmed(b.key.fingerprint(), true);
        QCOMPARE(core.model->remoteVoxDevice(), b.key.fingerprint());
        mox->onMicPttFromRadio(true);
        tunerLetsGo(tuner);
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        QTRY_VERIFY(!core.server->hasTunerLoanForTest());
        QTRY_VERIFY(!core.model->isTune());
        mox->onMicPttFromRadio(false);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QVERIFY(holder->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
        // Transmit never went back to A (and was taken again by the press).
        QCOMPARE(holder->epoch(), epoch);
    }

    // PR 670 fix wave 3: a second press while the first one's give-back
    // still waits carries what the first one found: transmit goes back to
    // the device when the second tune ends.
    void aPressBeforeTheGiveBackCarriesTheLoan()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();
        const QByteArray station(KeyerIdentity::kStationDeviceId);

        tunerPressTakes(core, tuner);
        core.server->setTunerLoanHeldForTest(true);
        tunerLetsGo(tuner);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(core.server->hasTunerLoanForTest());
        QVERIFY(holder->isHeldBy(station));
        // The second press finds the station holding from the first take.
        // The first sweep's tuning=0 is read before it (PR 670 fix wave 4).
        QTRY_VERIFY(!core.model->tunerModel()->isTuning());
        tuner.push(QStringLiteral("S0|state tuning=1"));
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(mox->isMox());
        QVERIFY(holder->isHeldBy(station));
        core.server->setTunerLoanHeldForTest(false);
        tunerLetsGo(tuner);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        QVERIFY(!core.server->hasTunerLoanForTest());
    }

    // PR 670 fix wave 3: a second press after transmit changed hands while
    // the first one's give-back waited starts afresh: what goes back is
    // what the second press took (B's transmit), not the first one's.
    void aPressAfterATakeStartsAFreshLoan()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        LoopbackTransport* appB = core.signIn(b, kTransmitter);
        QVERIFY(admitted(appA));
        QVERIFY(admitted(appB));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        tunerPressTakes(core, tuner);
        core.server->setTunerLoanHeldForTest(true);
        tunerLetsGo(tuner);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(core.server->hasTunerLoanForTest());
        // B takes transmit while the first give-back waits.
        const qint64 epoch = qint64(holder->epoch());
        QTRY_COMPARE(latest(appB->received(), QStringLiteral("txState"),
                            QStringLiteral("holderEpoch")).toInteger(),
                     epoch);
        const MirrorUpdate shownUnkeyed{0, "shownKeyed", MirrorWireKind::Bool, QVariant(false)};
        const QJsonObject take =
            core.invoke(appB, "tx.take", {int64("holderEpoch", epoch), shownUnkeyed});
        QVERIFY2(take.value(QStringLiteral("accepted")).toBool(),
                 qPrintable(take.value(QStringLiteral("reason")).toString()));
        QTRY_VERIFY(holder->isHeldBy(b.key.fingerprint()));
        // The second press takes from B; its own loan goes back to B.
        tunerPressTakes(core, tuner);
        core.server->setTunerLoanHeldForTest(false);
        tunerLetsGo(tuner);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(holder->isHeldBy(b.key.fingerprint()));
        QVERIFY(!core.server->hasTunerLoanForTest());
    }

    // PR 670 fix wave 3: the device that held transmit goes away (its link
    // drops) during the tune: transmit goes back to it, held away for its
    // 180 s (ruling 8.15).
    void theHolderAwayDuringTheTuneIsHeldAway()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        tunerPressTakes(core, tuner);
        appA->closeLink(QStringLiteral("lost"));
        QTRY_VERIFY(core.server->deviceSessions()->entry(a.key.fingerprint()).has_value()
                    && core.server->deviceSessions()->entry(a.key.fingerprint())->state
                           == DeviceSessionRegistry::State::Away);
        tunerLetsGo(tuner);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.server->hasTunerLoanForTest());
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        QVERIFY(holder->holder()->away);
    }

    // PR 670 fix wave (I2): a TCI program's refusal check asks the keying
    // gate but keys nothing, so the give-back stands.
    void aProgramRefusalCheckDuringTheTuneKeysNothing()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        tunerPressTakes(core, tuner);
        KeyerIdentity program = KeyerIdentity::station(PttMode::Tci);
        program.program = true;
        mox->programKeyRefusal(program);
        QVERIFY(core.server->hasTunerLoanForTest());
        tunerLetsGo(tuner);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(holder->isHeldBy(a.key.fingerprint()));
        QVERIFY(!core.server->hasTunerLoanForTest());
    }

    // PR 670 fix wave (minor 5): the radio never returns to receive within
    // 5 s of the tune's end: transmit stays with the station and the loan
    // is cleared, so nothing goes back when the radio settles later.
    void theGiveBackEndsWhenTheRadioNeverSettles()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();
        const QByteArray station(KeyerIdentity::kStationDeviceId);
        // The walk back to receive does not end by itself (60 s); the test
        // ends it once the expiry has been seen.
        mox->setTimerIntervals(0, 0, 0, 0, 60000, 0);

        tunerPressTakes(core, tuner);
        QTest::ignoreMessage(QtWarningMsg,
                             "The tuner's tune ended, but the radio did not return to receive"
                             " within 5 s; transmit stays with the station");
        tunerLetsGo(tuner);
        // 101 rechecks of 50 ms; generous for a loaded machine.
        QTRY_VERIFY_WITH_TIMEOUT(!core.server->hasTunerLoanForTest(), 30000);
        QVERIFY(mox->state() != MoxState::Rx);
        QVERIFY(holder->isHeldBy(station));
        // The radio reads receive at last (the running ptt-out timer is
        // restarted at 0): with the loan gone, nothing goes back.
        mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QVERIFY(!core.server->hasTunerLoanForTest());
        QVERIFY(holder->isHeldBy(station));
    }

    // PR 670 fix wave (minor 5): the device that held transmit leaves the
    // Core during the tune: transmit is let go, not given to it.
    void theHolderLeavingDuringTheTuneLetsTransmitGo()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        tunerPressTakes(core, tuner);
        core.invoke(appA, "session.leave");
        QTRY_VERIFY(!core.server->deviceSessions()->entry(a.key.fingerprint()).has_value());
        tunerLetsGo(tuner);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.server->hasTunerLoanForTest());
        QCOMPARE(holder->state(), TransmitHolder::State::Unheld);
    }

    // C1: `transmit tune on` from any other SmartSDR-API client is not the
    // tuner's press: the station key is refused naming the holder (8.9a).
    void tuneOnFromAnotherClientDoesNotTake()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        LanClient other;
        QVERIFY(other.connectTo(QHostAddress::LocalHost,
                                core.model->smartSdrListener()->serverPort()));
        other.send(QStringLiteral("transmit tune on"));
        QTest::qWait(500);
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QVERIFY(holder->isHeldBy(a.key.fingerprint()));
    }

    // I2a: the band-change recall sends `autotune`; the tuner's answering
    // `transmit tune on` is not a press and takes nothing.
    void autoRecallAnswerDoesNotTake()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        AppSettings::instance().setValue(QStringLiteral("TGXL_AutoTuneMemoryRecall"),
                                         QStringLiteral("True"));
        core.model->tuneMemoryStore()->store({1, Band::Band40m, 10, 20, 30, 1});
        SliceModel* tx = core.model->txBoundSlice();
        QVERIFY(tx != nullptr);
        tx->setFrequency(7'100'000.0);
        QTRY_COMPARE(tuner.count(QStringLiteral("autotune")), 2);

        // PR 670 fix wave: any key at all in the answer's window is seen
        // (a brief one between polls included), not only the state read
        // at the end.
        QSignalSpy keys(mox, &MoxController::moxStateChanged);
        tuner.push(QStringLiteral("S0|state tuning=1"));
        QTRY_VERIFY(core.model->tunerModel()->isTuning());
        // The Core answers each LAN line after it has handled it.
        const int answer = tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(!tuner.lan.response(answer).isEmpty());
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        QVERIFY(!mox->isMox());
        QCOMPARE(keys.count(), 0);
        QVERIFY(!core.model->isTune());
        QVERIFY(holder->isHeldBy(a.key.fingerprint()));
        tuner.lan.send(QStringLiteral("transmit tune off"));
        tuner.push(QStringLiteral("S0|state tuning=0"));
        // The sweep's end (tuning=0, on the tuner's own :9010 link) is read
        // before the press: on a loaded machine it could land after it and
        // end the press's cycle as that cycle's sweep end (CI, load 12).
        QTRY_VERIFY(!core.model->tunerModel()->isTuning());
        QCOMPARE(keys.count(), 0);

        // Answered: the next tune on is a press again.
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(mox->isMox());
        QVERIFY(holder->isHeldBy(QByteArray(KeyerIdentity::kStationDeviceId)));
        tuner.lan.send(QStringLiteral("transmit tune off"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
    }

    // I2b: a device's tune turned off before the tuner answers its
    // autotune: the late `transmit tune on` takes nothing and keys nothing.
    void lateAnswerToADevicesTuneDoesNotTake()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE_WITH_TIMEOUT(tuner.count(QStringLiteral("autotune")), 1, 3000);
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY_WITH_TIMEOUT(!core.model->isTune(), 5000);
        QVERIFY(holder->isHeldBy(a.key.fingerprint()));

        tuner.push(QStringLiteral("S0|state tuning=1"));
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTest::qWait(500);
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QVERIFY(holder->isHeldBy(a.key.fingerprint()));
    }

    // I-A (round 2), round 3: a device's plain tune short enough that the
    // tuner's echoes of our tune=1 frames arrive after the carrier dropped.
    // Every frame is counted, so every late echo is dropped (it neither
    // keys nor takes); once they are all in, the tuner's next tune on is
    // its own TUNE again. Under PerChange the tuner echoes once; a press
    // inside the window uses up one of the other frames' entries and is
    // dropped (it keys nothing and takes nothing) until the window passes.
    void lateEchoesOfAPlainTuneDoNotTake_data()
    {
        QTest::addColumn<bool>("perFrame");
        QTest::newRow("tuner echoes every frame") << true;
        QTest::newRow("tuner echoes each change") << false;
    }
    void lateEchoesOfAPlainTuneDoNotTake()
    {
        QFETCH(bool, perFrame);
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        tuner.lan.echo = LanClient::Echo::Off;
        plainTuneBy(core, tuner, appA);
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);

        const int late = perFrame ? tuner.lan.tuneFramesSeen() : 1;
        for (int i = 0; i < late; ++i) {
            tuneOnTakesNothing(core, tuner, a.key.fingerprint(), 150);   // a late echo
        }
        tuner.lan.send(QStringLiteral("transmit tune off"));        // the echo of tune=0
        QTest::qWait(100);
        tuner.lan.echo = LanClient::Echo::PerFrame;
        if (!perFrame && tuner.lan.tuneFramesSeen() > 1) {
            // Frames the tuner did not echo: a press inside the window uses
            // up one of their entries and is dropped, failing closed.
            tuneOnTakesNothing(core, tuner, a.key.fingerprint());
            QTest::qWait(int(TgxlAnswerTracker::kAnswerWindowMs) + 200);
        }
        tuneOnTakesAndKeys(core, tuner);
    }

    // m-5: a counted echo never keys and never takes, whoever holds
    // transmit: nobody, the station, or a device.
    void aLateEchoNeverKeys_data()
    {
        QTest::addColumn<QString>("holder");
        QTest::newRow("unheld") << QStringLiteral("none");
        QTest::newRow("station holds") << QStringLiteral("station");
        QTest::newRow("device holds") << QStringLiteral("device");
    }
    void aLateEchoNeverKeys()
    {
        QFETCH(QString, holder);
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        tuner.lan.echo = LanClient::Echo::Off;
        TransmitHolder* held = core.server->transmitHolder();
        MoxController* mox = core.model->moxController();
        if (holder == QLatin1String("device")) {
            plainTuneBy(core, tuner, appA);
        } else {
            core.model->setTune(true);
            QTRY_VERIFY(core.model->isTune());
            QTRY_VERIFY(tuner.lan.tuneSeen());
            core.model->setTune(false);
            QTRY_COMPARE(mox->state(), MoxState::Rx);
            QTRY_VERIFY(!core.model->isTune());
            QTRY_VERIFY(!tuner.lan.tuneSeen());
            if (holder == QLatin1String("none") && held->holder().has_value()) {
                held->release(held->holder()->deviceId, QStringLiteral("test"));
            }
        }
        QByteArray holderId;
        if (holder == QLatin1String("device")) {
            holderId = a.key.fingerprint();
        } else if (holder == QLatin1String("station")) {
            holderId = QByteArray(KeyerIdentity::kStationDeviceId);
        }
        if (holderId.isEmpty()) {
            QVERIFY(!held->holder().has_value());
        } else {
            QVERIFY(held->isHeldBy(holderId));
        }

        tuner.lan.send(QStringLiteral("transmit tune on"));   // a late echo of tune=1
        QTest::qWait(500);
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        if (holderId.isEmpty()) {
            QVERIFY(!held->holder().has_value());
        } else {
            QVERIFY(held->isHeldBy(holderId));
        }
    }

    // m-2: frames sent while the tuner's :9010 link is down are counted
    // (the echo comes on :4992), and so is a reconnecting client's first
    // frame during a tune: none of their late echoes takes. A frame the
    // Core wrote to the dropped socket is counted too and never echoed:
    // a press inside the window uses up its entry and is dropped.
    void framesSentAroundReconnectsAreCounted()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        tuner.lan.echo = LanClient::Echo::Off;
        MoxController* mox = core.model->moxController();
        TgxlConnection* link = core.model->tgxlConnection();
        const quint16 listenerPort = core.model->smartSdrListener()->serverPort();

        tuner.dropLink();
        QTRY_VERIFY(!link->isConnected());
        QVERIFY(core.invoke(appA, "tx.tune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY(core.model->isTune());
        QTRY_VERIFY(tuner.lan.tuneSeen());
        const int beforeDrop = tuner.lan.tuneFramesSeen();
        tuner.lan.close();   // its LAN PTT link drops and comes back mid-tune
        QVERIFY(tuner.lan.connectTo(QHostAddress::LocalHostIPv6, listenerPort));
        QTRY_VERIFY(tuner.lan.tuneFramesSeen() > beforeDrop);   // its first frame: tune=1
        QVERIFY(core.invoke(appA, "tx.tune", {kOff}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QTRY_VERIFY(!tuner.lan.tuneSeen());
        QVERIFY(tuner.listen());
        link->connectToTgxl(QStringLiteral("::1"), tuner.port());
        QTRY_VERIFY_WITH_TIMEOUT(link->isConnected(), 3000);

        for (int i = 0; i < tuner.lan.tuneFramesSeen(); ++i) {
            tuneOnTakesNothing(core, tuner, a.key.fingerprint(), 150);
        }
        QTest::qWait(int(TgxlAnswerTracker::kAnswerWindowMs) + 200);
        tuneOnTakesAndKeys(core, tuner);
    }

    // N-2 (round 4): the tuner subscribes during a tune; the Core's
    // `transmit ... tune=1` push to it is counted like any other frame, so
    // its late echo takes nothing. Each tune=1 frame the tuner saw is one
    // count; one more tune on is a press.
    void aSubscriptionPushDuringATuneIsCounted()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        tuner.lan.echo = LanClient::Echo::Off;
        QSignalSpy sent(core.model->smartSdrListener(), &SmartSdrApiListener::tuneStateSent);
        MoxController* mox = core.model->moxController();

        QVERIFY(core.invoke(appA, "tx.tune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY(core.model->isTune());
        QTRY_VERIFY(tuner.lan.tuneSeen());
        const int beforeSub = tuner.lan.tuneFramesSeen();
        tuner.lan.send(QStringLiteral("sub transmit all"));
        QTRY_VERIFY(tuner.lan.tuneFramesSeen() > beforeSub);
        QVERIFY(core.invoke(appA, "tx.tune", {kOff}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!tuner.lan.tuneSeen());
        QTest::qWait(100);
        QCOMPARE(countEmits(sent, true), tuner.lan.tuneFramesSeen());

        for (int i = 0; i < tuner.lan.tuneFramesSeen(); ++i) {
            tuneOnTakesNothing(core, tuner, a.key.fingerprint(), 100);
        }
        tuneOnTakesAndKeys(core, tuner);
    }

    // N-2 (round 4): a client that connects during a tune is sent tune=1,
    // and that frame is counted: one more than the frame rounds the
    // tuner's own connection saw. Deterministic: the tuner's connection
    // stays up, so no frame goes to a dropped socket.
    void aClientConnectingDuringATuneIsCounted()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        tuner.lan.echo = LanClient::Echo::Off;
        SmartSdrApiListener* listener = core.model->smartSdrListener();
        QSignalSpy sent(listener, &SmartSdrApiListener::tuneStateSent);
        MoxController* mox = core.model->moxController();

        QVERIFY(core.invoke(appA, "tx.tune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY(core.model->isTune());
        QTRY_VERIFY(tuner.lan.tuneSeen());
        LanClient other;
        QVERIFY(other.connectTo(QHostAddress::LocalHost, listener->serverPort()));
        QTRY_VERIFY(other.tuneSeen());
        QVERIFY(core.invoke(appA, "tx.tune", {kOff}).value(QStringLiteral("accepted")).toBool());
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!tuner.lan.tuneSeen());
        QTRY_VERIFY(!other.tuneSeen());
        QTest::qWait(100);
        const int counted = countEmits(sent, true);
        QCOMPARE(counted, tuner.lan.tuneFramesSeen() + 1);

        for (int i = 0; i < counted; ++i) {
            tuneOnTakesNothing(core, tuner, a.key.fingerprint(), 100);
        }
        tuneOnTakesAndKeys(core, tuner);
    }

    // N-4 (round 4): while idle, a new client's and a sub's tune=0 push
    // is not a change the tuner can echo, so nothing is counted; the
    // tuner's tune off after that ends its sweep as before.
    void anIdlePushIsNotCounted()
    {
        TuningCore core;
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        SmartSdrApiListener* listener = core.model->smartSdrListener();
        QSignalSpy sent(listener, &SmartSdrApiListener::tuneStateSent);
        LanClient other;
        QVERIFY(other.connectTo(QHostAddress::LocalHost, listener->serverPort()));
        tuner.lan.send(QStringLiteral("sub transmit all"));
        other.send(QStringLiteral("sub transmit all"));
        QTest::qWait(1500);   // a 1 Hz idle tick too
        QCOMPARE(sent.count(), 0);
    }

    // N-2 (round 4), the recall exception: the tuner's tune on that
    // answers the band-change recall's `autotune` keys the carrier the
    // sweep needs as a station key, and never takes. Transmit unheld, and
    // held by the station. (A device holding it: autoRecallAnswerDoesNotTake.)
    void aRecallAnswerKeysAsAStationKey_data()
    {
        QTest::addColumn<bool>("stationHolds");
        QTest::newRow("unheld") << false;
        QTest::newRow("station holds") << true;
    }
    void aRecallAnswerKeysAsAStationKey()
    {
        QFETCH(bool, stationHolds);
        TuningCore core;
        allowTransmit(core);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        tuner.lan.echo = LanClient::Echo::Off;
        TransmitHolder* held = core.server->transmitHolder();
        MoxController* mox = core.model->moxController();
        const QByteArray station(KeyerIdentity::kStationDeviceId);
        if (stationHolds) {
            core.model->setTune(true);
            QTRY_VERIFY(core.model->isTune());
            core.model->setTune(false);
            QTRY_COMPARE(mox->state(), MoxState::Rx);
            QTRY_VERIFY(!core.model->isTune());
            QTest::qWait(int(TgxlAnswerTracker::kAnswerWindowMs) + 200);   // its echoes' entries pass
            QVERIFY(held->isHeldBy(station));
        } else {
            QVERIFY(!held->holder().has_value());
        }
        const quint64 epochBefore = held->epoch();

        armRecall(core);
        recallOnce(core, tuner);
        tuner.push(QStringLiteral("S0|state tuning=1"));
        tuner.lan.send(QStringLiteral("transmit tune on"));   // the recall's answer
        QTRY_VERIFY(mox->isMox());
        QVERIFY(held->isHeldBy(station));
        if (stationHolds) {
            QCOMPARE(held->epoch(), epochBefore);   // no change of holder: nothing taken
        }
        tuner.lan.send(QStringLiteral("transmit tune off"));
        tuner.push(QStringLiteral("S0|state tuning=0"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(held->isHeldBy(station));
    }

    // m-A (round 2): two autotunes in flight, the second refused: the
    // first's answer still takes nothing (counted, not one flag).
    void aRefusedAutotuneLeavesAnEarlierOneCounted()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        armRecall(core);
        recallOnce(core, tuner);
        tuner.rejectAutotune = true;
        recallOnce(core, tuner);
        tuneOnTakesNothing(core, tuner, a.key.fingerprint());
    }

    // m-B: recovery by the tuner refusing the autotune: nothing is left
    // to answer, so its next tune on is its own TUNE.
    void aRefusedAutotuneIsNotWaitedFor()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        armRecall(core);
        tuner.rejectAutotune = true;
        recallOnce(core, tuner);
        tuneOnTakesAndKeys(core, tuner);
    }

    // m-A / m-B: a tuning fall left from an earlier sweep does not clear
    // an autotune sent after it went up; a sweep that starts after the
    // send and ends without a tune on does.
    void onlyTheAutotunesOwnSweepClearsIt()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        armRecall(core);

        tuner.push(QStringLiteral("S0|state tuning=1"));   // an earlier sweep
        QTest::qWait(100);
        recallOnce(core, tuner);
        tuner.push(QStringLiteral("S0|state tuning=0"));   // ... ends
        QTest::qWait(100);
        tuneOnTakesNothing(core, tuner, a.key.fingerprint());
        tuner.lan.send(QStringLiteral("transmit tune off"));
        QTest::qWait(100);

        recallOnce(core, tuner);
        tuner.push(QStringLiteral("S0|state tuning=1"));   // its own sweep
        tuner.push(QStringLiteral("S0|state tuning=0"));
        QTest::qWait(100);
        tuneOnTakesAndKeys(core, tuner);
    }

    // m-A / m-B: the tuner's link dropping and coming back inside the
    // answer window does not clear the autotune (its answer comes on the
    // SmartSDR API port); the window does.
    void aReconnectDoesNotClearAnAutotuneTheWindowDoes()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        armRecall(core);
        recallOnce(core, tuner);

        TgxlConnection* link = core.model->tgxlConnection();
        tuner.dropLink();
        QTRY_VERIFY(!link->isConnected());
        QVERIFY(tuner.listen());
        link->connectToTgxl(QStringLiteral("::1"), tuner.port());
        QTRY_VERIFY_WITH_TIMEOUT(link->isConnected(), 3000);
        tuneOnTakesNothing(core, tuner, a.key.fingerprint());
        tuner.lan.send(QStringLiteral("transmit tune off"));

        recallOnce(core, tuner);
        QTest::qWait(int(TgxlAnswerTracker::kAnswerWindowMs) + 200);
        tuneOnTakesAndKeys(core, tuner);
    }

    // m-B: the tuner seen at its IPv4 address on :9010 and at the mapped
    // IPv6 form of it on the listener is the same tuner: its press takes.
    void aMappedAddressIsTheSameTuner()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QSignalSpy lines(core.model->smartSdrListener(), &SmartSdrApiListener::tuneRequested);
        QVERIFY(startTuner(core, tuner, QHostAddress::Any, QStringLiteral("127.0.0.1"),
                           QHostAddress(QStringLiteral("::ffff:127.0.0.1"))));
        QCOMPARE(QHostAddress(core.model->tgxlConnection()->peerAddress()).protocol(),
                 QAbstractSocket::IPv4Protocol);
        deviceHoldsAfterItsTune(core, tuner, appA);
        QVERIFY(!lines.isEmpty());
        const QHostAddress seen = lines.first().at(1).value<QHostAddress>();
        QCOMPARE(seen.protocol(), QAbstractSocket::IPv6Protocol);
        QVERIFY2(seen.toString().startsWith(QLatin1String("::ffff:")), qPrintable(seen.toString()));
        tuneOnTakesAndKeys(core, tuner);
    }

    // m-B: a cycle a desktop's Tuner page started from the tuner's
    // tuning=1 is waiting for the amplifier's standby when the tuner's own
    // press arrives: the press makes it the tuner's TUNE, which takes.
    void aPressDuringTheAmplifierWaitMakesTheCycleTheTuners()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        PgxlConnection* amp = core.model->pgxlConnection();
        amp->injectLineForTesting(QStringLiteral("V3.8.9"));
        amp->injectLineForTesting(QStringLiteral("R1|0|state=OPERATE"));

        core.model->startTgxlAutotune(true);
        QTRY_VERIFY(core.model->isTgxlAutotuneInProgress());
        QVERIFY(!mox->isMox());   // waiting for the amplifier's standby
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTest::qWait(200);
        amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
        QTRY_VERIFY(mox->isMox());
        QVERIFY(core.server->transmitHolder()->isHeldBy(
            QByteArray(KeyerIdentity::kStationDeviceId)));
        tuner.lan.send(QStringLiteral("transmit tune off"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
    }

    // I1: a cycle a desktop's Tuner page starts from the tuner's tuning=1
    // (startTgxlAutotune(true), TunerApplet.cpp) is not a press: it keys
    // as the station and is refused while a device holds transmit.
    void aTuningEdgeAloneDoesNotTake()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        core.model->startTgxlAutotune(/*fromHardware=*/true);
        QTest::qWait(500);
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QVERIFY(holder->isHeldBy(a.key.fingerprint()));
    }

    // The tuner lets go while its take runs: the take ends, nothing keys.
    void hardwareTuneReleasedDuringTheTakeKeysNothing()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();

        tuner.lan.send(QStringLiteral("transmit tune on"));
        tuner.lan.send(QStringLiteral("transmit tune off"));
        QTest::qWait(500);
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTune());
        QCOMPARE(mox->state(), MoxState::Rx);
        // TGXL tune lane (JJ, 2026-10-26): the take ended after the cycle;
        // transmit still goes back to the device.
        QTRY_VERIFY(core.server->transmitHolder()->isHeldBy(a.key.fingerprint()));
    }

    // M2: a take that does not finish ends the cycle; nothing keys after.
    void aTakeThatFailsEndsTheCycle()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();

        // The take's end reported as failed, in the same call that asked
        // for it (after the Core's own handler, connected first), so before
        // the real transfer's end arrives a turn later.
        bool failedOnce = false;
        connect(core.model->smartSdrListener(), &SmartSdrApiListener::tuneRequested, this,
                [&core, mox, &failedOnce](bool on) {
                    if (on && !failedOnce && core.model->isTgxlAutotuneInProgress()
                        && !mox->isMox()) {
                        failedOnce = true;
                        emit mox->tunerTakeFinished(false);
                    }
                });
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(failedOnce);
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QTest::qWait(500);
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTune());
    }

    // M2: a holder on the air is never taken from: the cycle refuses to
    // start while RF flows.
    void aHolderOnTheAirIsNotTaken()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();
        mox->setMox(true, keyerFor(a));
        QTRY_VERIFY(mox->isMox());
        QVERIFY(holder->isHeldBy(a.key.fingerprint()));

        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTest::qWait(500);
        QVERIFY(mox->isMox());
        QCOMPARE(mox->currentKeyer().deviceId, a.key.fingerprint());
        QVERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QVERIFY(holder->isHeldBy(a.key.fingerprint()));
        mox->setMox(false, keyerFor(a));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
    }

    // M2: the start watchdog covers a carrier keyed by a take.
    void aTakenCarrierDropsOnTheSafetyTimeout()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();

        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(mox->isMox());
        QTest::qWait(1000);
        QVERIFY(mox->isMox());
        QTRY_COMPARE_WITH_TIMEOUT(mox->state(), MoxState::Rx, 5000);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
    }

    // M2: the tuner lets go during the amplifier's standby wait: the cycle
    // ends, and the standby arriving afterwards keys nothing.
    void tuneOffDuringTheAmplifierStandbyKeysNothing()
    {
        TuningCore core;
        allowTransmit(core);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        PgxlConnection* amp = core.model->pgxlConnection();
        amp->injectLineForTesting(QStringLiteral("V3.8.9"));
        amp->injectLineForTesting(QStringLiteral("R1|0|state=OPERATE"));

        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(core.model->isTgxlAutotuneInProgress());
        QVERIFY(!mox->isMox());   // waiting for the amplifier's standby
        tuner.lan.send(QStringLiteral("transmit tune off"));
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
        QTest::qWait(500);
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTune());
    }

    // A device's tx.tunerTune never takes: with another device holding
    // transmit it is refused, and nothing keys.
    void aDeviceTunerTuneStillCannotTake()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        LoopbackTransport* appB = core.signIn(b, kTransmitter);
        QVERIFY(admitted(appA));
        QVERIFY(admitted(appB));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        deviceHoldsAfterItsTune(core, tuner, appA);
        MoxController* mox = core.model->moxController();
        TransmitHolder* holder = core.server->transmitHolder();

        const QJsonObject answer = core.invoke(appB, "tx.tunerTune", {kOn});
        QVERIFY(!answer.value(QStringLiteral("accepted")).toBool());
        QVERIFY2(answer.value(QStringLiteral("reason")).toString().contains(QStringLiteral("iPhone")),
                 qPrintable(answer.value(QStringLiteral("reason")).toString()));
        QTest::qWait(500);
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTune());
        QVERIFY(holder->isHeldBy(a.key.fingerprint()));
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 1);
    }

    // Final review I6: the tuner sits between the radio and an HF antenna. On
    // a transverter no TUNE for it keys, whoever presses it and either way
    // the transverter transmits, and the amplifier is not touched.
    void onATransverterNothingTunes_data()
    {
        QTest::addColumn<int>("through");
        QTest::newRow("XVTR output") << int(TransmitThrough::XvtrOutput);
        QTest::newRow("ANT1") << int(TransmitThrough::AntennaOutput);
    }
    void onATransverterNothingTunes()
    {
        QFETCH(int, through);
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        const auto reset = qScopeGuard([] { UnbuiltFeatures::resetForTest(); });
        const QString kWhy = QStringLiteral("The tuner is not used on a transverter.");
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* app = core.signIn(a, kTransmitter);
        QVERIFY(admitted(app));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        ampOperating(core);
        MoxController* const mox = core.model->moxController();
        SliceModel* const slice = core.model->txBoundSlice();
        QVERIFY(slice != nullptr);
        putOnTransverter(core, slice, static_cast<TransmitThrough>(through));
        QSignalSpy keyed(mox, &MoxController::moxStateChanged);
        QSignalSpy refused(core.model.get(), &RadioModel::tuneRefused);
        QSignalSpy operate(core.model->pgxlConnection(), &PgxlConnection::operateCommanded);

        // The Tuner panel's TUNE.
        core.model->startTgxlAutotune(/*fromHardware=*/false);
        QCOMPARE(refused.count(), 1);
        QCOMPARE(refused.last().at(0).toString(), kWhy);
        QVERIFY(!core.model->isTgxlAutotuneInProgress());

        // The tuner's own button, over the LAN and through its state.
        tuner.push(QStringLiteral("S0|state tuning=1"));
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_COMPARE(refused.count(), 2);
        QCOMPARE(refused.last().at(0).toString(), kWhy);
        tuner.lan.send(QStringLiteral("transmit tune off"));
        tuner.push(QStringLiteral("S0|state tuning=0"));
        QTRY_VERIFY(!core.model->tunerModel()->isTuning());

        // A device's.
        const QJsonObject answer = core.invoke(app, "tx.tunerTune", {kOn});
        QVERIFY(!answer.value(QStringLiteral("accepted")).toBool());
        QCOMPARE(answer.value(QStringLiteral("reason")).toString(), kWhy);
        // Refused, it took nothing.
        QVERIFY(!core.server->transmitHolder()->holder().has_value());

        QTest::qWait(500);
        QCOMPARE(keyed.count(), 0);
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTune());
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
        QCOMPARE(operate.count(), 0);

        // Back on the radio's own bands it tunes again.
        slice->setFrequency(14200000.0);
        QCOMPARE(slice->transverterSlot(), -1);
        core.model->startTgxlAutotune(/*fromHardware=*/false);
        QVERIFY(core.model->isTgxlAutotuneInProgress());
    }

    // It went onto a transverter while the cycle waited for the amplifier.
    void onATransverterBeforeTheCarrierTheCycleEnds()
    {
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        const auto reset = qScopeGuard([] { UnbuiltFeatures::resetForTest(); });
        TuningCore core;
        allowTransmit(core);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        ampOperating(core);
        MoxController* const mox = core.model->moxController();
        QSignalSpy keyed(mox, &MoxController::moxStateChanged);
        QSignalSpy refused(core.model.get(), &RadioModel::tuneRefused);
        core.model->startTgxlAutotune(/*fromHardware=*/false);
        QVERIFY(core.model->isTgxlAutotuneInProgress());
        QVERIFY(!mox->isMox());
        putOnTransverter(core, core.model->txBoundSlice(), TransmitThrough::XvtrOutput);
        core.model->pgxlConnection()->injectLineForTesting(
            QStringLiteral("S0|status state=STANDBY"));
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        QCOMPARE(refused.last().at(0).toString(),
                 QStringLiteral("The tuner is not used on a transverter."));
        QTest::qWait(300);
        QCOMPARE(keyed.count(), 0);
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
    }

    // On a hosting desktop the key of the cycle itself moves transmit from
    // the phone's 20 m slice to the desktop's, which is on a transverter:
    // nothing keys, the amplifier goes back to operate, and transmit is left
    // as the cycle's other refusals leave it.
    void aTuneThatMovesOntoATransverterKeysNothing_data()
    {
        QTest::addColumn<bool>("phoneHolds");
        QTest::addColumn<bool>("frontPanel");
        QTest::newRow("front panel, the phone holds transmit") << true << true;
        QTest::newRow("front panel, transmit is free") << false << true;
        QTest::newRow("Tuner page, transmit is free") << false << false;
    }
    void aTuneThatMovesOntoATransverterKeysNothing()
    {
        QFETCH(bool, phoneHolds);
        QFETCH(bool, frontPanel);
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        const auto reset = qScopeGuard([] { UnbuiltFeatures::resetForTest(); });
        TuningCore core;
        core.model->configureStreamPool(3, 5, 192000);
        allowTransmit(core);
        const QByteArray station = SliceOwnership::stationDevice();
        core.server->deviceSessions()->registerHostingDevice(station, QStringLiteral("Mac"),
                                                             QStringLiteral("Mac"));
        core.server->setStationDeviceWords(QStringLiteral("Mac"), QStringLiteral("Mac"));
        core.server->setStationNoticeHandler([](const SessionMessage&) {});
        SliceOwnership* ownership = core.model->sliceOwnership();
        if (!ownership->adoptUnowned(station).isEmpty()) {
            core.model->setActiveSliceByIdFor(station, ownership->activeFor(station));
        }
        const int desktopSlice = ownership->activeRxFor(station);
        QVERIFY(desktopSlice >= 0);
        const QHash<QByteArray, int> sharesTx{
            {"deviceAuth", 1}, {"sessionHolder", 1}, {"sliceAccess", 2}, {"remoteTx", 1}};
        Device a;
        core.pair(a);
        const QByteArray phone = a.key.fingerprint();
        LoopbackTransport* appA = core.signIn(a, sharesTx);
        QVERIFY(admitted(appA));
        if (ownership->ownedBy(phone).isEmpty()) {
            core.invoke(appA, "addSlice", {utf8("initialPanId", QString())});
        }
        QVERIFY(!ownership->ownedBy(phone).isEmpty());
        const int p = ownership->ownedBy(phone).first();
        QVERIFY(p != desktopSlice);
        core.model->sliceById(p)->setFrequency(14'200'000.0);
        core.invoke(appA, "tx.take");
        TransmitHolder* holder = core.server->transmitHolder();
        QTRY_VERIFY(holder->isHeldBy(phone));
        core.invoke(appA, "tx.setTxSlice", {int64("sliceId", p)});
        TxSliceArbiter* arbiter = core.model->txSliceArbiter();
        QTRY_COMPARE(arbiter->txBoundSliceId(), p);
        if (!phoneHolds) {
            holder->release(phone, QStringLiteral("The test let transmit go."));
            QTRY_VERIFY(!holder->holder().has_value());
            QCOMPARE(arbiter->txBoundSliceId(), p);
        }
        putOnTransverter(core, core.model->sliceById(desktopSlice),
                         TransmitThrough::AntennaOutput);
        QCOMPARE(core.model->sliceById(p)->transverterSlot(), -1);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        ampOperating(core);
        MoxController* const mox = core.model->moxController();
        PgxlConnection* const amp = core.model->pgxlConnection();
        QSignalSpy keyed(mox, &MoxController::moxStateChanged);
        QSignalSpy refused(core.model.get(), &RadioModel::tuneRefused);
        QSignalSpy operate(amp, &PgxlConnection::operateCommanded);

        if (frontPanel) {
            tuner.push(QStringLiteral("S0|state tuning=1"));
            tuner.lan.send(QStringLiteral("transmit tune on"));
        } else {
            core.model->startTgxlAutotune(/*fromHardware=*/false);
        }
        QTRY_VERIFY(core.model->isTgxlAutotuneInProgress());
        QCOMPARE(operate.count(), 1);
        QCOMPARE(operate.last().at(0).toBool(), false);
        QCOMPARE(arbiter->txBoundSliceId(), p);   // every check so far saw 20 m
        amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));

        QTRY_VERIFY(mox->isMox() || !core.model->isTgxlAutotuneInProgress());
        QVERIFY2(!mox->isMox(), "the tune carrier keyed on the transverter");
        QVERIFY(!core.model->isTune());
        QCOMPARE(refused.count(), 1);
        QCOMPARE(refused.last().at(0).toString(),
                 QStringLiteral("The tuner is not used on a transverter."));
        QTRY_COMPARE(operate.count(), 2);
        QCOMPARE(operate.last().at(0).toBool(), true);
        amp->injectLineForTesting(QStringLiteral("S0|status state=OPERATE"));
        if (phoneHolds) {
            QTRY_VERIFY(holder->isHeldBy(phone));
        } else {
            QTRY_VERIFY(!holder->holder().has_value());
        }
        if (frontPanel) {
            QTRY_COMPARE(arbiter->txBoundSliceId(), p);
            QVERIFY(!core.server->hasTunerLoanForTest());
            tunerLetsGo(tuner);
        }
        QTest::qWait(300);
        QCOMPARE(keyed.count(), 0);
        QCOMPARE(operate.count(), 2);
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);

        // The desktop's ordinary TUNE still works on its transverter.
        if (!phoneHolds) {
            QTRY_VERIFY(!core.model->ampChangingOver());
            core.model->setTune(true);
            QVERIFY(mox->isMox());
            QVERIFY(core.model->isTune());
            QCOMPARE(arbiter->txBoundSliceId(), desktopSlice);
            core.model->setTune(false);
            QTRY_COMPARE(mox->state(), MoxState::Rx);
        }
    }

    // Pulsed tune is for a person's TUNE. Whatever starts a tune cycle, the
    // tuner measures on a steady carrier; the person's next TUNE pulses.
    void aTuneATunerStartsIsSteady_data()
    {
        QTest::addColumn<QString>("start");
        for (const char* start : {"the tuner's own button", "the Tuner panel",
                                  "a device's tuner button", "another FlexRadio client"}) {
            QTest::newRow(start) << QString::fromLatin1(start);
        }
    }
    void aTuneATunerStartsIsSteady()
    {
        QFETCH(QString, start);
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        TransmitModel& tx = core.model->transmitModel();
        tx.setPulsedTune(true);
        MoxController* mox = core.model->moxController();
        QSignalSpy pulsing(&tx, &TransmitModel::tunePulsingChanged);
        LanClient other;
        if (start.startsWith(QLatin1String("the tuner's"))) {
            tuner.lan.send(QStringLiteral("transmit tune on"));
        } else if (start.startsWith(QLatin1String("the Tuner"))) {
            core.model->startTgxlAutotune(/*fromHardware=*/false);
        } else if (start.startsWith(QLatin1String("a device"))) {
            QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn})
                        .value(QStringLiteral("accepted")).toBool());
        } else {
            QVERIFY(other.connectTo(QHostAddress::LocalHost,
                                    core.model->smartSdrListener()->serverPort()));
            other.send(QStringLiteral("transmit tune on"));
        }
        QTRY_VERIFY(core.model->isTune() && mox->isMox());
        QTest::qWait(50);
        QVERIFY(!tx.tunePulsing());
        QCOMPARE(pulsing.count(), 0);
        core.model->setTune(false);
        QTRY_VERIFY(!core.model->isTune());
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());

        // A person's TUNE after it pulses again: the device's, which still
        // holds transmit, or the one at the radio.
        const bool device = start.startsWith(QLatin1String("a device"));
        const auto person = [&](bool on) {
            if (!device) {
                core.model->setTune(on);
                return true;
            }
            return core.invoke(appA, "tx.tune", {on ? kOn : kOff})
                .value(QStringLiteral("accepted")).toBool();
        };
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QVERIFY(person(true));
        QTRY_VERIFY(mox->isMox());
        QVERIFY(tx.tunePulsing());
        QVERIFY(person(false));
        QTRY_VERIFY(!core.model->isTune());
    }

    // A tuner that starts to tune on a person's pulsing TUNE gets a steady
    // carrier from then on; the next TUNE pulses again.
    void aTunerJoiningAPulsingTuneMakesItSteady_data()
    {
        QTest::addColumn<bool>("ownButton");
        QTest::newRow("the tuner's own button") << true;
        QTest::newRow("the Tuner panel") << false;
    }
    void aTunerJoiningAPulsingTuneMakesItSteady()
    {
        QFETCH(bool, ownButton);
        TuningCore core;
        allowTransmit(core);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        TransmitModel& tx = core.model->transmitModel();
        tx.setPulsedTune(true);
        core.model->setTune(true);
        QTRY_VERIFY(core.model->isTune() && tx.tunePulsing());
        if (ownButton) {
            tuner.push(QStringLiteral("S0|state tuning=1"));
        } else {
            core.model->tunerModel()->autoTune();
        }
        QTRY_VERIFY(!tx.tunePulsing());
        QVERIFY(core.model->isTune());
        if (ownButton) {
            tuner.push(QStringLiteral("S0|state tuning=0"));
            QTRY_VERIFY(!core.model->tunerModel()->isTuning());
        }
        QVERIFY(core.model->isTune() && !tx.tunePulsing());
        core.model->setTune(false);
        QTRY_VERIFY(!core.model->isTune());
        core.model->setTune(true);
        QVERIFY(core.model->isTune() && tx.tunePulsing());
        core.model->setTune(false);
        QTRY_VERIFY(!core.model->isTune());
    }

    // The tuner's front-panel TUNE with transmit unheld keys the station's
    // tune carrier without an autotune of ours, and its tune off drops it.
    void hardwareTuneKeysAndDropsOnTheTunersTuneOff()
    {
        TuningCore core;
        allowTransmit(core);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(core.model->isTune());
        QTRY_VERIFY(mox->isMox());
        QVERIFY(core.model->isTgxlAutotuneInProgress());

        tuner.lan.send(QStringLiteral("transmit tune off"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 0);
        // TGXL tune lane (JJ, 2026-10-26): nobody held transmit before the
        // press, so nobody holds it after the cycle.
        QTRY_VERIFY(!core.server->transmitHolder()->holder().has_value());
    }

    // A front-panel TUNE from before the tuner's link came up (the radio's
    // link was lost, which closes the tuner's too) gets no carrier, by the
    // Tuner page or by the tuner's own request. The next press does.
    void aSweepOlderThanTheLinkGetsNoCarrier()
    {
        TuningCore core;
        allowTransmit(core);
        FakeTuner tuner;
        tuner.status = QStringLiteral("pttA=0 tuning=1");
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        QTRY_VERIFY(core.model->tunerModel()->isTuning());
        core.model->startTgxlAutotune(/*fromHardware=*/true);
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTest::qWait(300);
        QVERIFY(!mox->isMox());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());

        tuner.status = QStringLiteral("pttA=0 tuning=0");
        QTRY_VERIFY(!core.model->tunerModel()->isTuning());
        tuner.status = QStringLiteral("pttA=0 tuning=1");
        QTRY_VERIFY(core.model->tunerModel()->isTuning());
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(mox->isMox());
        tuner.lan.send(QStringLiteral("transmit tune off"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
    }

    // Bug 1 replay (23:30:30.091): the tuner answers a device's autotune
    // with `transmit tune off` before its sweep starts. The pcap shows that
    // as the tuner giving the tune up (tune off with interlock not_ready,
    // then `M|LOW RF POWER`), so the carrier drops and the cycle ends.
    void appTuneDropsWhenTheTunerGivesUp()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY(mox->isMox());
        QTRY_COMPARE_WITH_TIMEOUT(tuner.count(QStringLiteral("autotune")), 1, 3000);

        tuner.lan.send(QStringLiteral("transmit tune off"));
        tuner.push(QStringLiteral("M|LOW RF POWER"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
    }

    // A device's cycle ends with the tuner's sweep: tuning 1 then 0.
    void deviceCycleDropsWhenTheSweepEnds()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY(mox->isMox());
        tuner.push(QStringLiteral("S0|state tuning=1"));
        QTest::qWait(100);
        QVERIFY(mox->isMox());
        tuner.push(QStringLiteral("S0|state tuning=0"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
    }

    // Remote transmit hold then cut: the device's link goes quiet for 1 s
    // during its Tuner Genius tune, sweep running. The Core holds the
    // carrier silent (the TX channel's link hold) and keeps the cycle, MOX
    // and TUNE; the keepalive that ends the hold gives the carrier back.
    // Neither the tuner's nor the amplifier's state moves for the hold.
    void aLinkHoldDuringADevicesTuneKeepsTheCycle()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        QSignalSpy held(core.server->txWatchdog(), &RemoteTxWatchdog::holdStarted);
        QSignalSpy ended(core.server->txWatchdog(), &RemoteTxWatchdog::holdEnded);
        QSignalSpy tripped(core.server->txWatchdog(), &RemoteTxWatchdog::tripped);
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY(mox->isMox());
        QTRY_COMPARE_WITH_TIMEOUT(tuner.count(QStringLiteral("autotune")), 1, 3000);
        tuner.push(QStringLiteral("S0|state tuning=1"));
        QTest::qWait(100);
        QVERIFY(mox->isMox());
        QCOMPARE(core.model->keyedBy().deviceId, a.key.fingerprint());
        const qint64 epoch = core.model->keyedBy().epoch;
        QVERIFY(!core.tx.isRfHeld());

        // What the tuner and the amplifier show before the hold.
        const int autotunes = tuner.count(QStringLiteral("autotune"));
        const bool tuneSeen = tuner.lan.tuneSeen();
        const bool gateOpen = core.tx.isRfGateOpen();
        const bool ampChanging = core.model->ampChangingOver();
        const QStringList ampWire = core.model->pgxlConnection()->recentWireForTesting();
        const auto unchanged = [&]() {
            QVERIFY(core.model->isTgxlAutotuneInProgress());
            QCOMPARE(core.model->tgxlAutotuneDeviceId(), a.key.fingerprint());
            QVERIFY(core.model->isTune());
            QVERIFY(mox->isMox());
            QCOMPARE(tuner.count(QStringLiteral("autotune")), autotunes);
            QCOMPARE(tuner.lan.tuneSeen(), tuneSeen);
            QCOMPARE(core.tx.isRfGateOpen(), gateOpen);
            QCOMPARE(core.model->ampChangingOver(), ampChanging);
            QCOMPARE(core.model->pgxlConnection()->recentWireForTesting(), ampWire);
        };

        // 1 s of link silence on the Core's clock, which moves with real
        // time here, 50 ms a step, so the watchdog's real timer finds it
        // moved.
        for (int i = 0; i < 20; ++i) {
            core.now += 50;
            QTest::qWait(50);
        }
        QCOMPARE(held.count(), 1);
        QCOMPARE(tripped.count(), 0);
        QVERIFY(core.tx.isRfHeld());
        QVERIFY(core.model->isRemoteRfHeld());
        unchanged();
        if (QTest::currentTestFailed()) {
            return;
        }

        // The link is back: the carrier with it, the cycle never left.
        QVERIFY(core.invoke(appA, "tx.keepalive", {int64("sequence", 1), int64("epoch", epoch)})
                    .value(QStringLiteral("accepted"))
                    .toBool());
        QTRY_COMPARE(ended.count(), 1);
        QCOMPARE(ended.first().at(2).value<RemoteTxWatchdog::HoldEnd>(),
                 RemoteTxWatchdog::HoldEnd::Heard);
        QVERIFY(!core.tx.isRfHeld());
        QVERIFY(!core.model->isRemoteRfHeld());
        unchanged();
        if (QTest::currentTestFailed()) {
            return;
        }
        QCOMPARE(tripped.count(), 0);

        // The sweep ends the cycle as usual.
        tuner.push(QStringLiteral("S0|state tuning=0"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
        QCOMPARE(tripped.count(), 0);
    }

    // The same tune with the link quiet for 3 s: held, then cut. The
    // cycle ends as any keyed cycle does (the lost link's stop on
    // txState), the tuner is told tune=0, and the device gets no
    // tuneEnded notice.
    void aQuietLinkDuringADevicesTuneEndsTheCycle()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        QSignalSpy held(core.server->txWatchdog(), &RemoteTxWatchdog::holdStarted);
        QSignalSpy tripped(core.server->txWatchdog(), &RemoteTxWatchdog::tripped);
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY(mox->isMox());
        QTRY_COMPARE_WITH_TIMEOUT(tuner.count(QStringLiteral("autotune")), 1, 3000);
        tuner.push(QStringLiteral("S0|state tuning=1"));
        QTest::qWait(100);
        QVERIFY(mox->isMox());
        const QStringList ampWire = core.model->pgxlConnection()->recentWireForTesting();

        bool cycleRanWhileHeld = false;
        for (int i = 0; i < 80 && tripped.isEmpty(); ++i) {
            core.now += 50;
            QTest::qWait(50);
            if (held.count() == 1 && tripped.isEmpty() && core.tx.isRfHeld()) {
                cycleRanWhileHeld = cycleRanWhileHeld
                    || (core.model->isTgxlAutotuneInProgress() && mox->isMox());
            }
        }
        QCOMPARE(held.count(), 1);
        QVERIFY(cycleRanWhileHeld);
        QCOMPARE(tripped.count(), 1);
        QVERIFY(!tripped.first().at(1).toBool());
        const qint64 silent = tripped.first().at(2).toLongLong();
        QVERIFY2(silent > RemoteTxWatchdog::kLinkCutMs
                     && silent <= RemoteTxWatchdog::kLinkCutMs + 100,
                 qPrintable(QString::number(silent)));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        QVERIFY(!core.tx.isRfHeld());
        TransmitState* const state = core.server->transmitState();
        QTRY_COMPARE(state->stopSerial(), quint32(1));
        QCOMPARE(state->stopReason(), QStringLiteral("linkLost"));
        QCOMPARE(state->stopText(),
                 QStringLiteral("The link to iPhone went quiet, so the Core stopped transmitting."));
        QTRY_VERIFY(!tuner.lan.tuneSeen());
        QCOMPARE(tuner.count(QStringLiteral("autotune")), 1);
        QCOMPARE(core.model->pgxlConnection()->recentWireForTesting(), ampWire);
        QTest::qWait(300);
        QVERIFY(tuneEndedNotices(appA).isEmpty());
    }

    // A device's cycle whose tuner never starts its sweep drops after the
    // bounded start watchdog (3 s).
    void deviceCycleDropsOnTheSafetyTimeout()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY(mox->isMox());
        QTest::qWait(1000);
        QVERIFY(mox->isMox());
        QTRY_COMPARE_WITH_TIMEOUT(mox->state(), MoxState::Rx, 5000);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
    }

    // The tuner's link dropping mid-sweep drops the carrier: no tune off or
    // tuning=0 will come from a lost tuner.
    void tunerDisconnectDropsTheCarrier()
    {
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QTRY_VERIFY(mox->isMox());
        tuner.push(QStringLiteral("S0|state tuning=1"));
        QTest::qWait(100);

        tuner.dropLink();
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
    }

    // The same for the tuner's own front-panel cycle.
    void tunerDisconnectDropsAHardwareCycle()
    {
        TuningCore core;
        allowTransmit(core);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        tuner.push(QStringLiteral("S0|state tuning=1"));
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(mox->isMox());

        tuner.dropLink();
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
    }

    // The tuner's front-panel cycle gets the 3 s start watchdog: a tuner
    // that never reports its sweep has its carrier dropped.
    void hardwareCycleDropsOnTheSafetyTimeout()
    {
        TuningCore core;
        allowTransmit(core);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(mox->isMox());
        QTest::qWait(1000);
        QVERIFY(mox->isMox());
        QTRY_COMPARE_WITH_TIMEOUT(mox->state(), MoxState::Rx, 5000);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
    }

    // ... and its sweep's end (tuning 1 then 0) drops the carrier too.
    void hardwareCycleDropsWhenTheSweepEnds()
    {
        TuningCore core;
        allowTransmit(core);
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        tuner.push(QStringLiteral("S0|state tuning=1"));
        tuner.lan.send(QStringLiteral("transmit tune on"));
        QTRY_VERIFY(mox->isMox());
        QTest::qWait(3500);
        QVERIFY(mox->isMox());   // the sweep runs past the start watchdog
        tuner.push(QStringLiteral("S0|state tuning=0"));
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QVERIFY(!core.model->isTgxlAutotuneInProgress());
    }

    // Tune-ended lane: every end of a device's tx.tunerTune (answered
    // accepted) before its carrier keyed tells that device, once, why, in
    // plain words (notice tuneEnded, about its own request: no `by` keys,
    // no Take it back). The other device is told nothing. Each cycle waits
    // for the amplifier's standby, so nothing has keyed when it ends.
    void aDevicesCycleEndedUnkeyedTellsThatDeviceOnce_data()
    {
        QTest::addColumn<UnkeyedEnd>("end");
        QTest::newRow("tuner disconnected") << UnkeyedEnd::TunerDisconnected;
        QTest::newRow("tuner let go") << UnkeyedEnd::TunerLetGo;
        QTest::newRow("receive only") << UnkeyedEnd::ReceiveOnly;
        QTest::newRow("on the air") << UnkeyedEnd::OnAir;
        QTest::newRow("carrier refused") << UnkeyedEnd::CarrierRefused;
        QTest::newRow("transmit taken") << UnkeyedEnd::TransmitTaken;
        QTest::newRow("link lost") << UnkeyedEnd::LinkLost;
        QTest::newRow("no reason given") << UnkeyedEnd::NoReasonGiven;
    }
    void aDevicesCycleEndedUnkeyedTellsThatDeviceOnce()
    {
        QFETCH(UnkeyedEnd, end);
        TuningCore core;
        allowTransmit(core);
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        LoopbackTransport* appB = core.signIn(b, kTransmitter);
        QVERIFY(admitted(appA));
        QVERIFY(admitted(appB));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        ampOperating(core);
        MoxController* mox = core.model->moxController();
        PgxlConnection* amp = core.model->pgxlConnection();

        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QVERIFY(core.model->isTgxlAutotuneInProgress());
        QVERIFY(!mox->isMox());   // waiting for the amplifier's standby
        QCOMPARE(core.model->tgxlAutotuneDeviceId(), a.key.fingerprint());

        QString expected;
        switch (end) {
        case UnkeyedEnd::TunerDisconnected:
            expected = RadioModel::tunerTuneEndedReason(RadioModel::TunerTuneEnd::TunerDisconnected);
            tuner.dropLink();
            break;
        case UnkeyedEnd::TunerLetGo:
            expected = RadioModel::tunerTuneEndedReason(RadioModel::TunerTuneEnd::TunerStopped);
            tuner.lan.send(QStringLiteral("transmit tune off"));
            break;
        case UnkeyedEnd::ReceiveOnly:
            expected = TxRefusals::stationReceiveOnly().text;
            core.model->setReceiveOnlyStationPolicy(true);
            amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
            break;
        case UnkeyedEnd::OnAir:
            expected = TxRefusals::radioOnAir().text;
            armVoxAsHolder(core, appA, a, 940);
            if (QTest::currentTestFailed()) { return; }
            mox->onVoxActive(true);
            QTRY_COMPARE(mox->state(), MoxState::Tx);
            amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
            break;
        case UnkeyedEnd::CarrierRefused:
            expected = TxRefusals::txInhibited().text;
            mox->setTxInhibited(true);
            amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
            break;
        case UnkeyedEnd::TransmitTaken:
            expected = RadioModel::tunerTuneEndedReason(RadioModel::TunerTuneEnd::TransmitTaken);
            mox->onMicPttFromRadio(true);
            QTRY_VERIFY(core.server->transmitHolder()->isHeldBy(
                QByteArray(KeyerIdentity::kStationDeviceId)));
            break;
        case UnkeyedEnd::LinkLost: {
            // A's link drops while its cycle waits; the notice is kept for
            // it, away, and comes when it signs in again.
            expected = RadioModel::tunerTuneEndedReason(RadioModel::TunerTuneEnd::LinkLost);
            LoopbackTransport* dropped = appA;
            dropped->closeLink(QStringLiteral("lost"));
            QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
            QVERIFY(tuneEndedNotices(dropped).isEmpty());
            core.now += 60000;
            appA = core.signIn(a, kTransmitter);
            QVERIFY(admitted(appA));
            break;
        }
        case UnkeyedEnd::NoReasonGiven:
            // The backstop for an end that names no reason. Every real end
            // path names its own now (the tune-ended lane's review found
            // none left), so this row is synthetic: MOX's manual flag
            // dropping with nothing keyed, emitted from outside, stands
            // for a future path that forgets its words.
            expected = RadioModel::tunerTuneEndedReason(RadioModel::TunerTuneEnd::NoReasonGiven);
            emit mox->manualMoxChanged(false);
            break;
        }
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        QVERIFY(!core.model->isTune());

        QTRY_COMPARE(tuneEndedNotices(appA).size(), 1);
        const QJsonObject told = tuneEndedNotices(appA).first();
        const QString reason = told.value(QStringLiteral("reason")).toString();
        QCOMPARE(reason, expected);
        QVERIFY2(OperatorWording::isPlain(reason), qPrintable(reason));
        QCOMPARE(told.value(QStringLiteral("takeBack")).toBool(true), false);
        QVERIFY(!told.contains(QStringLiteral("byDeviceId")));
        QTest::qWait(300);
        QCOMPARE(tuneEndedNotices(appA).size(), 1);
        QVERIFY(tuneEndedNotices(appB).isEmpty());

        if (end == UnkeyedEnd::OnAir) {
            mox->onVoxActive(false);
            QTRY_COMPARE(mox->state(), MoxState::Rx);
            core.model->transmitModel().setVoxEnabled(false);
        } else if (end == UnkeyedEnd::TransmitTaken) {
            mox->onMicPttFromRadio(false);
            QTRY_COMPARE(mox->state(), MoxState::Rx);
        } else {
            QVERIFY(!mox->isMox());
        }
        if (end == UnkeyedEnd::CarrierRefused) {
            mox->setTxInhibited(false);
        }
    }

    // Tune-ended lane: no tuneEnded where the device already knows. Its own
    // tx.tunerTune or tx.tune off answers it; a cycle whose carrier keyed
    // ends as any key does (keyedBy and txState), whatever ends it.
    void aStoppedOrKeyedCycleIsNotToldTuneEnded_data()
    {
        QTest::addColumn<int>("how");
        QTest::newRow("own tunerTune off") << 0;
        QTest::newRow("own tune off") << 1;
        QTest::newRow("keyed, sweep ends") << 2;
        QTest::newRow("keyed, tuner disconnected") << 3;
    }
    void aStoppedOrKeyedCycleIsNotToldTuneEnded()
    {
        QFETCH(int, how);
        TuningCore core;
        allowTransmit(core);
        Device a;
        core.pair(a);
        LoopbackTransport* appA = core.signIn(a, kTransmitter);
        QVERIFY(admitted(appA));
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        MoxController* mox = core.model->moxController();
        if (how <= 1) {
            ampOperating(core);
        }
        QVERIFY(core.invoke(appA, "tx.tunerTune", {kOn}).value(QStringLiteral("accepted")).toBool());
        QVERIFY(core.model->isTgxlAutotuneInProgress());
        switch (how) {
        case 0:
            QVERIFY(core.invoke(appA, "tx.tunerTune", {kOff}).value(QStringLiteral("accepted")).toBool());
            break;
        case 1:
            QVERIFY(core.invoke(appA, "tx.tune", {kOff}).value(QStringLiteral("accepted")).toBool());
            break;
        case 2:
            QTRY_VERIFY(mox->isMox());
            tuner.push(QStringLiteral("S0|state tuning=1"));
            QTest::qWait(100);
            tuner.push(QStringLiteral("S0|state tuning=0"));
            break;
        default:
            QTRY_VERIFY(mox->isMox());
            tuner.push(QStringLiteral("S0|state tuning=1"));
            QTest::qWait(100);
            tuner.dropLink();
            break;
        }
        QTRY_VERIFY(!core.model->isTgxlAutotuneInProgress());
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!core.model->isTune());
        QTest::qWait(300);
        QVERIFY(tuneEndedNotices(appA).isEmpty());
    }

    // The tuner's `M|` messages (why a tune ended) reach the log and a signal.
    void tunerMessageLineIsReported()
    {
        TuningCore core;
        FakeTuner tuner;
        QVERIFY(startTuner(core, tuner));
        QSignalSpy spy(core.model->tgxlConnection(), &TgxlConnection::messageReceived);
        tuner.push(QStringLiteral("M|Tuned SWR: 1.05:1"));
        tuner.push(QStringLiteral("M|LOW RF POWER"));
        QTRY_COMPARE(spy.count(), 2);
        QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("Tuned SWR: 1.05:1"));
        QCOMPARE(spy.at(1).at(0).toString(), QStringLiteral("LOW RF POWER"));
    }
};

// CI load round, 2026-10-26: one entry took 84 s on a quiet Mac and 95 s
// on a quiet Linux runner, and timed out on a busy one.
// 5 entries, each function in one by its place in the list, so a new
// function lands in one with no list to edit: in declaration order they go
// in turn to the rest, _part2, _part3, _part4, _part5 (tests/CMakeLists.txt).
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    TgxlCoreTuneTest test;
    QTEST_SET_MAIN_SOURCE_PATH
    constexpr int kEntries = 5;
    QList<NereusSDR::TestFunctionGroups::Group> groups{{QStringLiteral("part2"), {}}, {QStringLiteral("part3"), {}}, {QStringLiteral("part4"), {}}, {QStringLiteral("part5"), {}}};
    int index = 0;
    for (const QString& name : NereusSDR::TestFunctionGroups::testFunctions(test.metaObject())) {
        // The first of every 5 stays in the rest, so the rest is never empty.
        const int slot = index++ % kEntries;
        if (slot > 0) {
            groups[slot - 1].entries.append(name);
        }
    }
    const std::optional<QStringList> arguments = NereusSDR::TestFunctionGroups::arguments(
        test.metaObject(), app.arguments(), "NEREUS_TGXL_CORE_TUNE_GROUP", groups);
    return arguments ? QTest::qExec(&test, *arguments) : 1;
}
#include "tst_tgxl_core_tune.moc"
