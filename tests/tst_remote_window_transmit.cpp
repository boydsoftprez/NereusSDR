// =================================================================
// tests/tst_remote_window_transmit.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original test.
//
// iPhone app plan, the desktop remote window transmits end to end through a
// Core (R-IOS-13, R-R3-42). A real Core (StationServer on a Saturn model)
// and a real remote window (RadioModel Role::Remote, StationClient, the TX
// applet, the container buttons, RemoteMediaController, the window's TCI
// server) over the in-process loopback, the window signed in with its own
// paired key. Media runs over real DTLS/SRTP; the window's microphone is a
// paced test bus (never a real device) and the Core's radio is a static
// test model: nothing keys a real radio.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25: The TUNE button's TUNE pulses with the Core's pulsed TUNE on.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-22: the window that held a key ended on the air is told why. J.J.
//               Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-26: CW transmit, remote CW (R-CW-48, R-CW-49): the window's
//               CWX applet sends, stops and keys through the Core's CWX
//               sender, a Core without remoteCwVersion sends nothing, and
//               every CW setting round-trips through the mirror. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-10-27: CW transmit final fix wave F2: the round trip's Core offers
//               QSK, which it now refuses where it is not offered. J.J.
//               Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-27: CW transmit final fix wave F5: the round trip's serial port
//               names are the Core's ports. J.J. Boyd (KG4VCF), AI-assisted
//               via Claude Code.
//   2026-10-04: Regression coverage for unkeyed PC preview demand, the actual
//               Phone/CW gauge, source lifecycle and pre-key PCM discard.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-09-25 - Created for the desktop remote window's transmit
//                (R-IOS-13, R-R3-42). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-09-26 - Merge of Tasks 37 to 39: a keyed window reads the Core's
//                forward power, SWR, ALC and MIC through txState, and is
//                told the Core's time-out stopped its key. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-26: merge of the trunk into the transmit lane: RF Power and
//               Tune Power from the window reach the Core. J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-26: Transmit group fix wave C1: a key without the microphone
//               line is refused and nothing keys. J.J. Boyd (KG4VCF),
//               with AI-assisted implementation via Anthropic Claude
//               Code.
//   2026-09-26: Transmit group fix wave 2 (M8): VOX shows disabled with the
//               plain reason while this computer has no microphone line to
//               the Core; the Core's refusal stays the backstop. J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-26: Transmit group fix wave 2, the re-review's minors:
//               holderTransferring true while keys are refused for a
//               transfer's reasons (a dropped holder's fence, a transfer
//               ended with MOX on); stopEpoch names the key a stop ended so
//               a newer key is never ended by it; VOX at the Core listens
//               only to the device that armed it; the window says why MOX
//               and TUNE wait while another device holds. J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-26: Task 77 fix wave, M2: the holder line for the radio. J.J.
//               Boyd (KG4VCF), with AI-assisted implementation via
//               Anthropic Claude Code.
//   2026-09-26  J.J. Boyd / KG4VCF  iPhone app plan Task 78 (R-IOS-02): a
//                                    paired window can take transmit, and
//                                    the holder line says how. AI-assisted
//                                    via Anthropic Claude Code.
//   2026-09-27: R-IOS-13: the program is looked for over the 800 ms it
//               lasts, as the smaller buffer plays everything in order.
//               J.J. Boyd (KG4VCF), with AI-assisted implementation via
//               Anthropic Claude Code.
//   2026-09-27: R-R3-49 load round: the presses that set up transmit go
//               through pressMoxUntilKeyed(). J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Anthropic Claude Code.
//   2026-09-29: addendum G-42: General Options' Extended follows this
//               window's transmit permission, disabled with the Core's
//               reason rather than refused after a tick. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-29: scoped review: a hosting desktop's own Extended waits
//               while another device holds transmit. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-09-29: different-band transmit matches Thetis (JJ's ruling): the
//               window's key on its active slice is not blocked by a slice
//               parked on another band, and its key or TUNE on a slice that
//               is not its active one, on another band, is refused with the
//               Core's band plan reason. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-09-30: load finding: the different-band case waits for the
//               window's MOX to show the release before pressing again.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-30: TX rulings (item 1): a press after a release is a key,
//               even while the Core's confirmation is on its way, for MOX
//               and TUNE; a normal toggle still works and nothing keys
//               without a press. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-09-30: TX rulings review (I-1): with this window's VOX armed the
//               lit MOX's press after a release unkeys. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-30: fix wave GUI-I6: the Tune Power slider holds while dragged
//               and while its change is on its way. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-09-30: TX-parity-linkdown (fix wave): a window whose Core has no
//               connection to the radio shows MOX, TUNE and 2-TONE
//               disabled with the reason; VOX is left alone. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-01: tune-ended lane: the Core's tuneEnded notice ends the
//               Tuner Genius tune the window asked for (TUNE asks on
//               again, keepalives stop) on each end before its carrier
//               keyed. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-10-02: provide a real test-only TX channel for the pre-carrier
//               tune-ended cases and verify gate cleanup. J.J. Boyd
//               (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-11: a newly started scripted helper gets 30 s for its hello
//               and for the first wait after its start
//               (kFakeCaptureChildStartMs, fakes/FakeCaptureChild.h),
//               so a busy computer cannot fail a case that is not about
//               the helper's start.  J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
// =================================================================

#include <QtTest>
#include <QApplication>
#include <cstring>
#include "fakes/FakeCaptureChild.h"
#include "fakes/FakeAudioBus.h"
#include "gui/HGauge.h"
#include <QCheckBox>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPushButton>
#include <QScopeGuard>
#include <QSlider>
#include <QSignalSpy>
#include <QWebSocket>

#include <cmath>
#include <memory>
#include <vector>

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/CwSerialKeyInput.h"
#include "core/CwTypes.h"
#include "core/CwxSender.h"
#include "core/IAudioBus.h"
#include "core/MoxController.h"
#include "core/PgxlConnection.h"
#include "core/SliceOwnership.h"
#include "core/SmartSdrApiListener.h"
#include "core/TgxlConnection.h"
#include "core/TciBinaryFrame.h"
#include "core/TciServer.h"
#include "core/TxChannel.h"
#include "core/TxSliceArbiter.h"
#include "core/UnbuiltFeatureList.h"
#include "core/WdspEngine.h"
#include "core/safety/TransmitHolder.h"
#include "core/safety/TxRefusal.h"
#include "core/meters/TxMeterPump.h"
#include "core/safety/TxTimeOutTimer.h"
#include "core/session/RemoteDevicesState.h"
#include "core/session/RemoteTransmitClient.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/session/TransmitStateFacade.h"
#include "core/session/media/DaemonMediaController.h"
#include "core/session/media/RemoteMicReceiver.h"
#include "gui/RemoteMediaController.h"
#include "gui/RemoteTransmitForwarder.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/CwxApplet.h"
#include "gui/applets/PhoneCwApplet.h"
#include <QMetaProperty>
#include <QTextEdit>
#include "gui/setup/AudioTxInputPage.h"
#include "gui/styles/AppTheme.h"
#include <QRadioButton>
#include <QComboBox>
#include "gui/meters/MeterItem.h"
#include "gui/meters/MeterPoller.h"
#include "gui/meters/MeterWidget.h"
#include "gui/containers/ContainerButtonDispatcher.h"
#include "gui/setup/GeneralOptionsPage.h"
#include "models/CwKeyerController.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "OperatorWording.h"
#include "fakes/RemoteAudioSessionHarness.h"
#include "fakes/QuietRadioConnection.h"

using namespace NereusSDR;

namespace {

// The window's microphone: a tone paced at 48 kHz (never a real device).
class PacedMicrophone final : public IAudioBus {
public:
    PacedMicrophone(float amplitude, double hz) : m_amplitude(amplitude), m_hz(hz) {}
    bool open(const AudioFormat& format) override
    {
        m_format = format;
        m_open = true;
        return true;
    }
    void close() override { m_open = false; }
    bool isOpen() const override { return m_open; }
    qint64 push(const char*, qint64) override { return 0; }
    void flush() override {}
    qint64 pull(char* data, qint64 maxBytes) override
    {
        // A negative amplitude: a microphone that gives nothing at all.
        if (!m_open || data == nullptr || maxBytes < 4 || m_amplitude < 0.0f) {
            return 0;
        }
        if (!m_clock.isValid() || m_clock.elapsed() - m_lastPullMs > 100) {
            m_clock.start();
            m_delivered = 0;
        }
        m_lastPullMs = m_clock.elapsed();
        const qint64 due = m_clock.elapsed() * 48;
        const qint64 frames = std::min(due - m_delivered, maxBytes / 4);
        if (frames <= 0) {
            return 0;
        }
        auto* out = reinterpret_cast<float*>(data);
        for (qint64 i = 0; i < frames; ++i) {
            out[i] = m_amplitude * static_cast<float>(std::sin(
                2.0 * 3.14159265358979323846 * m_hz * static_cast<double>(m_delivered + i)
                / 48000.0));
        }
        m_delivered += frames;
        return frames * 4;
    }
    float rxLevel() const override { return 0.0f; }
    float txLevel() const override { return 0.0f; }
    QString backendName() const override { return QStringLiteral("PacedMicrophone"); }
    AudioFormat negotiatedFormat() const override { return m_format; }

private:
    float m_amplitude;
    double m_hz;
    AudioFormat m_format{};
    bool m_open{false};
    QElapsedTimer m_clock;
    qint64 m_lastPullMs{0};
    qint64 m_delivered{0};
};

void attachMicrophone(Test::RemoteAudioSessionHarness& h, float amplitude)
{
    AudioFormat fmt{};
    fmt.sample = AudioFormat::Sample::Float32;
    fmt.channels = 1;
    fmt.sampleRate = 48000;
    auto bus = std::make_unique<PacedMicrophone>(amplitude, 1000.0);
    bus->open(fmt);
    h.remote.audioEngine()->setTxInputBusForTest(std::move(bus));
}

// A press of this window's MOX that keys the Core, for a case whose
// subject comes after it. The Core answers a voice key once the device's
// microphone line has filled its buffer and refuses it when that takes
// more than 250 ms (station link document, section 18.3), and the window
// starts its microphone only with the key: the whole start had to fit in
// 250 ms. R-R3-49 load round: on a loaded computer it did not, and the
// Core refused aProgramThroughTheWindowsTciKeysTheCore's setup press (1 of
// 24 runs at load 91; at load 82 to 130 the key was answered 52 to 133 ms
// after it was sent). The refusal tells the operator to wait a moment and
// try again, so after exactly that refusal the press is made again, up to
// kMaxPresses; any other refusal, or no answer, fails. Load findings 2
// (2026-09-28): the Core's 250 ms now runs from the line's first packet,
// with 1 s for that packet to come, so the line's cold start no longer
// counts against the fill; the retry stays for a refusal that still comes.
constexpr int kMaxPresses = 5;
bool pressMoxUntilKeyed(Test::RemoteAudioSessionHarness& h)
{
    QSignalSpy refused(h.client.remoteTransmit(), &RemoteTransmitClient::refused);
    for (int press = 0; press < kMaxPresses; ++press) {
        h.remote.setMoxFromButton(true);
        if (!QTest::qWaitFor([&] { return h.station.moxController()->isMox() || !refused.isEmpty(); },
                             5000)) {
            return false;
        }
        if (h.station.moxController()->isMox()) {
            return true;
        }
        const QList<QVariant> refusal = refused.takeFirst();
        if (refusal.at(0).toString() != TxRefusals::remoteMicNotReady().text) {
            qWarning("the press was refused: %s", qPrintable(refusal.at(0).toString()));
            return false;
        }
        if (!QTest::qWaitFor([&] { return !h.remote.moxController()->isMox(); }, 5000)) {
            return false;
        }
    }
    return false;
}

// The command.invoke messages of `verb` the Core received, in order.
QList<QJsonObject> commandsOf(const Test::LoopbackTransport* core, const QString& verb)
{
    QList<QJsonObject> out;
    for (const QByteArray& wire : core->received()) {
        const QJsonObject o = QJsonDocument::fromJson(wire).object();
        if (o.value(QStringLiteral("type")).toString() == QLatin1String("command.invoke")
            && o.value(QStringLiteral("verb")).toString() == verb) {
            out.append(o);
        }
    }
    return out;
}

QJsonValue argument(const QJsonObject& command, const QString& name)
{
    for (const QJsonValue& a : command.value(QStringLiteral("args")).toArray()) {
        if (a.toObject().value(QStringLiteral("name")).toString() == name) {
            return a.toObject().value(QStringLiteral("value"));
        }
    }
    return {};
}

// Each command went out three times as the same command (one id).
bool sentAsCopies(const QList<QJsonObject>& commands)
{
    if (commands.isEmpty() || commands.size() % RemoteTransmitClient::kCopies != 0) {
        return false;
    }
    for (int i = 0; i < commands.size(); i += RemoteTransmitClient::kCopies) {
        for (int c = 1; c < RemoteTransmitClient::kCopies; ++c) {
            if (commands.at(i + c) != commands.at(i)) {
                return false;
            }
        }
    }
    return commands.size() < RemoteTransmitClient::kCopies * 2
        || commands.at(0).value(QStringLiteral("id")) != commands.at(3).value(QStringLiteral("id"));
}

QPushButton* buttonNamed(TxApplet& applet, const QString& accessibleName)
{
    for (QPushButton* b : applet.findChildren<QPushButton*>()) {
        if (b->accessibleName() == accessibleName) {
            return b;
        }
    }
    return nullptr;
}

// The remote window's transmit controls, as MainWindow builds them.
struct WindowControls {
    TxApplet applet;
    ContainerButtonDispatcher container;
    QPushButton* mox{nullptr};
    QPushButton* tune{nullptr};
    QPushButton* vox{nullptr};

    explicit WindowControls(Test::RemoteAudioSessionHarness& h)
        : applet(&h.remote)
        , container(&h.remote, hooksFor(h))
    {
        mox = buttonNamed(applet, QStringLiteral("MOX transmit"));
        tune = buttonNamed(applet, QStringLiteral("Tune carrier"));
        vox = buttonNamed(applet, QStringLiteral("VOX voice-operated transmit"));
    }

    static ContainerButtonDispatcher::Hooks hooksFor(Test::RemoteAudioSessionHarness& h)
    {
        ContainerButtonDispatcher::Hooks hooks;
        StationClient* client = &h.client;
        hooks.transmitPermitted = [client] {
            return client->isHandshakeComplete() && client->remoteTransmitAvailable()
                && client->capabilities().txPermitted;
        };
        hooks.remoteTransmitReasonNow = [client] { return client->capabilities().txRefusalReason; };
        return hooks;
    }

    // As MainWindow's applyRemoteRoleGating does (fix wave 2, M8: VOX
    // also follows this computer's microphone line, `media`).
    void follow(StationClient& client, const RemoteMediaController* media = nullptr)
    {
        const bool permitted = client.isHandshakeComplete() && client.remoteTransmitAvailable()
            && client.capabilities().txPermitted;
        applet.setTransmitPermitted(permitted, client.capabilities().txRefusalReason);
        const bool line = media == nullptr || media->micLineOpen();
        applet.setVoxPermitted(line, line ? QString() : TxRefusals::micNotConnected().text);
    }
};

// Tune-ended lane: the Core's Tuner Genius and Power Genius have no socket
// in aTuneEndedNoticeEndsTheWindowsTunerTune (their lines are injected), so
// their unopened-socket write warnings are not findings there. Same filter
// as tst_tgxl_core_tune.
QtMessageHandler g_unopenedSocketsPrevious = nullptr;
void quietUnopenedSockets(QtMsgType type, const QMessageLogContext& context, const QString& msg)
{
    if (msg.startsWith(QLatin1String("QIODevice::write"))
        && msg.contains(QLatin1String("device not open"))) {
        return;
    }
    if (g_unopenedSocketsPrevious != nullptr) {
        g_unopenedSocketsPrevious(type, context, msg);
    }
}

} // namespace

class TestRemoteWindowTransmit : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        const QString profile = QStringLiteral("remote-window-transmit-%1")
                                    .arg(QCoreApplication::applicationPid());
        AppSettings::setProfileOverride(profile);
        QCOMPARE(AppSettings::instance().filePath(), AppSettings::resolveSettingsPath(profile));
        AppSettings::instance().clear();
        qRegisterMetaType<NereusSDR::TxRefusal>();
    }

    void cleanupTestCase()
    {
        const QString path = AppSettings::instance().filePath();
        QFile::remove(path);
        QFile::remove(path + QStringLiteral(".bak"));
    }

    void radioSourceControlsWaitForCoreAckAndLeaveCorePcPreferenceAlone_data()
    {
        QTest::addColumn<bool>("balanced");
        QTest::newRow("mic-jack") << false;
        QTest::newRow("balanced") << true;
    }

    void radioSourceControlsWaitForCoreAckAndLeaveCorePcPreferenceAlone()
    {
        QFETCH(bool, balanced);
        const QPalette previousPalette = qApp->palette();
        const QString previousQss = qApp->styleSheet();
        const auto restoreTheme = qScopeGuard([previousPalette, previousQss]() {
            qApp->setPalette(previousPalette);
            qApp->setStyleSheet(previousQss);
        });
        if (!qEnvironmentVariable("NEREUS_RADIO_CAPTURE_DIR").isEmpty()) {
            applyDarkPalette(*qApp);
            applyAppBaselineQss(*qApp);
        }
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.station.transmitModel().setMicSourceLocked(false);
        h.station.transmitModel().setMicSource(MicSource::Pc);
        h.station.transmitModel().setMicXlr(balanced);
        h.connectSession();
        QTRY_VERIFY(h.client.isHandshakeComplete());
        QVERIFY(h.client.remoteMicSourceAvailable());
        QTRY_COMPARE(h.remote.transmitModel().micXlr(), balanced);
        h.remote.transmitModel().setMicSourceLocked(false);
        h.remote.transmitModel().setMicSource(MicSource::Pc);
        AudioTxInputPage page(&h.remote);
        TxApplet badgeApplet(&h.remote);
        PhoneCwApplet phone(&h.remote);
        // This standalone applet needs the authenticated permission binding
        // supplied by MainWindow::applyRemoteRoleGating in the actual window.
        const bool permitted = h.client.isHandshakeComplete()
            && h.client.remoteTransmitAvailable() && h.client.capabilities().txPermitted;
        QVERIFY(permitted);
        phone.setTransmitPermitted(permitted, h.client.transmitPermissionReason());
        auto* combo = phone.findChild<QComboBox*>();
        for (auto* candidate : phone.findChildren<QComboBox*>()) {
            if (candidate->accessibleName() == QStringLiteral("Microphone source")) { combo = candidate; }
        }
        QVERIFY(combo);
        QVERIFY(combo->isEnabled());
        QLabel* badge = nullptr;
        for (auto* label : badgeApplet.findChildren<QLabel*>()) {
            if (label->accessibleName() == QStringLiteral("Mic source indicator")) { badge = label; }
        }
        QVERIFY(badge);
        auto* clientEnd = h.stationLink->peerForTest();
        clientEnd->setHoldsOutgoing(true);
        page.radioMicButton()->click();
        QVERIFY(h.client.remoteTransmit()->micSourcePending());
        QCOMPARE(h.remote.transmitModel().micSource(), MicSource::Pc);
        QCOMPARE(badge->text(), QStringLiteral("PC mic"));
        QCOMPARE(combo->currentIndex(), 4);
        QVERIFY(!page.radioMicButton()->isEnabled());
        QVERIFY(!combo->isEnabled());
        clientEnd->setHoldsOutgoing(false);
        QTRY_VERIFY(h.client.remoteTransmit()->micSourceSettled());
        QCOMPARE(h.remote.transmitModel().micSource(), MicSource::Radio);
        QCOMPARE(h.station.transmitModel().micSource(), MicSource::Pc);
        QCOMPARE(badge->text(), QStringLiteral("Radio mic"));
        QVERIFY(badge->toolTip().contains(QStringLiteral("Core")));
        QCOMPARE(combo->currentIndex(), balanced ? 1 : 0);
        QCOMPARE(h.station.transmitModel().micXlr(), balanced);
        QVERIFY(page.radioMicButton()->isChecked());
        QVERIFY(combo->isEnabled());
        if (const QString captures = qEnvironmentVariable("NEREUS_RADIO_CAPTURE_DIR"); !captures.isEmpty()) {
            page.resize(640, 760);
            page.show();
            QCoreApplication::processEvents();
            QVERIFY(page.grab().save(captures + QStringLiteral("/radio-microphone-accepted.png")));
        }
        combo->activated(4);
        QTRY_COMPARE(h.remote.transmitModel().micSource(), MicSource::Pc);
        QCOMPARE(badge->text(), QStringLiteral("PC mic"));
        QVERIFY(!page.radioMicButton()->isChecked());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // ---- The hello --------------------------------------------------------

    // The window's own hello declares remoteTx 1, so the Core tells it
    // txPermitted, remoteTxVersion and, while not permitted, why.
    void theHelloDeclaresRemoteTransmit()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        h.connectSession();
        QTRY_VERIFY(h.client.isHandshakeComplete());
        bool declared = false;
        for (const QByteArray& wire : h.stationLink->received()) {
            const QJsonObject o = QJsonDocument::fromJson(wire).object();
            if (o.value(QStringLiteral("type")).toString() == QLatin1String("hello")) {
                declared = o.value(QStringLiteral("features")).toObject()
                               .value(QStringLiteral("remoteTx")).toInt() == 1;
            }
        }
        QVERIFY(declared);
        QCOMPARE(h.client.capabilities().remoteTxVersion, 2);  // Task 77: 2
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QVERIFY(h.client.remoteTransmitAvailable());
        QVERIFY(h.remote.remoteTransmitRouted());
        QVERIFY(h.client.capabilities().txRefusalReason.isEmpty());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // A real Core accepts the typed tuner release on the primary. Its
    // result must reach RemoteTransmitClient before an independent TX
    // heartbeat can resume after the delivery fence.
    void acceptedTunerTuneOffReopensTheIndependentHeartbeat()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        RemoteTransmitClient* tx = h.client.remoteTransmit();
        QVERIFY(tx != nullptr);
        int primaryHeartbeats = 0;
        int independentHeartbeats = 0;
        tx->setSessionKeepalive([&](quint64, quint32) {
            ++primaryHeartbeats;
            return true;
        });
        tx->setChannelKeepalive([&](quint64, quint32) {
            ++independentHeartbeats;
            return true;
        });
        tx->setVoxArmed(true);
        QSignalSpy answered(&h.client, &StationClient::commandResponse);
        const int primaryBefore = primaryHeartbeats;
        tx->setTunerTune(false);
        const int independentBefore = independentHeartbeats;
        tx->keepaliveTick();
        QCOMPARE(independentHeartbeats, independentBefore);
        QCOMPARE(primaryHeartbeats, primaryBefore);
        QTRY_VERIFY(!commandsOf(h.stationLink, QStringLiteral("tx.tunerTune")).isEmpty());
        QTRY_VERIFY(!answered.isEmpty());
        bool acceptedOff = false;
        for (const QList<QVariant>& response : answered) {
            const SessionMessage message = response.at(0).value<SessionMessage>();
            if (message.commandVerb == QByteArrayLiteral("tx.tunerTune") && message.accepted) {
                acceptedOff = true;
            }
        }
        QVERIFY(acceptedOff);
        tx->keepaliveTick();
        QCOMPARE(independentHeartbeats, independentBefore + 1);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Tune-ended lane: the window's Tuner Genius tune (tx.tunerTune) that
    // the Core ends before its carrier keyed sends no `transmitting` and no
    // stop, only its notice tuneEnded. The window leaves its tune on it:
    // the next TUNE press asks on again and the keepalives stop. Each end
    // waits for the amplifier's standby first, so nothing keys.
    void aTuneEndedNoticeEndsTheWindowsTunerTune_data()
    {
        QTest::addColumn<int>("how");
        QTest::newRow("tuner disconnected") << 0;
        QTest::newRow("tuner let go") << 1;
        QTest::newRow("receive only") << 2;
        QTest::newRow("amplifier operating") << 3;
        QTest::newRow("transmit taken") << 4;
        QTest::newRow("carrier refused") << 5;
    }
    void aTuneEndedNoticeEndsTheWindowsTunerTune()
    {
        QFETCH(int, how);
        g_unopenedSocketsPrevious = qInstallMessageHandler(quietUnopenedSockets);
        const auto restoreHandler =
            qScopeGuard([]() { qInstallMessageHandler(g_unopenedSocketsPrevious); });
        Test::RemoteAudioSessionHarness h;
        // A connected Core has a TX channel. These ends all begin while
        // PGXL standby is pending, so its real gate stays closed: no WDSP
        // channel or radio is initialized, and readiness is not forged.
        TxChannel carrier{WdspEngine::kTxChannelId};
        h.station.injectTxChannelForTest(&carrier);
        h.station.wireTxChannelKeyingForTest();
        const auto detachCarrier = qScopeGuard([&]() {
            carrier.closeRfGate();
            h.station.injectTxChannelForTest(nullptr);
        });
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        RemoteTransmitClient* tx = h.client.remoteTransmit();
        QVERIFY(tx != nullptr);
        h.station.tgxlConnection()->injectLineForTesting(QStringLiteral("V1.2.17"));
        PgxlConnection* amp = h.station.pgxlConnection();
        amp->injectLineForTesting(QStringLiteral("V3.8.9"));
        amp->injectLineForTesting(QStringLiteral("R1|0|state=OPERATE"));
        MoxController* coreMox = h.station.moxController();

        tx->setTunerTune(true);
        QTRY_VERIFY(h.station.isTgxlAutotuneInProgress());
        QVERIFY(tx->tuneAsked());
        QVERIFY(tx->keepaliveRunning());
        QVERIFY(!coreMox->isMox());
        QVERIFY(!carrier.isRfGateOpen());
        QVERIFY(!h.remote.tunePressAsksOn(true));   // a press now asks off

        switch (how) {
        case 0:
            emit h.station.tgxlConnection()->disconnected();
            break;
        case 1:
            emit h.station.smartSdrListener()->tuneRequested(false, QHostAddress());
            break;
        case 2:
            h.station.setReceiveOnlyStationPolicy(true);
            amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
            break;
        case 3:
            amp->sendCommand(QStringLiteral("operate=1"));
            amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
            break;
        case 4:
            coreMox->onMicPttFromRadio(true);
            break;
        default:
            coreMox->setTxInhibited(true);
            amp->injectLineForTesting(QStringLiteral("S0|status state=STANDBY"));
            break;
        }
        QTRY_VERIFY(!h.station.isTgxlAutotuneInProgress());
        QTRY_VERIFY(!tx->tuneAsked());
        QVERIFY(!tx->keepaliveRunning() || how == 4);
        QVERIFY(h.remote.tunePressAsksOn(true));
        int told = 0;
        for (const RemotePrompt& notice : h.client.remoteDevices()->notices()) {
            if (notice.prompt.kind == QLatin1String("tuneEnded")) {
                ++told;
                QVERIFY2(OperatorWording::isPlain(notice.reason), qPrintable(notice.reason));
            }
        }
        QCOMPARE(told, 1);
        if (how == 4) {
            coreMox->onMicPttFromRadio(false);
            QTRY_COMPARE(coreMox->state(), MoxState::Rx);
        } else {
            QVERIFY(!coreMox->isMox());
        }
        QTRY_VERIFY(!carrier.isRfGateOpen());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Addendum G-42: the Core takes an Extended transmit change only from a
    // window it permits to transmit. The window's box follows that: live
    // while permitted, and disabled with the Core's own reason while not,
    // so a tick is never sent to be refused and snap back.
    void extendedFollowsThisWindowsTransmitPermission()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        GeneralOptionsPage page(&h.remote);
        page.setStationSettingsAvailable(true, QString());
        auto* extended = page.findChild<QCheckBox*>(QStringLiteral("chkExtended"));
        QVERIFY(extended != nullptr);
        QTRY_VERIFY(extended->isEnabled());
        QCOMPARE(extended->toolTip(), QStringLiteral("Enable extended TX (out of band)"));

        h.server.setRemoteTransmitAllowed(false);
        QTRY_VERIFY(!h.client.capabilities().txPermitted);
        QTRY_VERIFY(!extended->isEnabled());
        QVERIFY(!extended->isHidden());
        QCOMPARE(extended->toolTip(), QStringLiteral("This Core is set to receive only."));
        QCOMPARE(extended->accessibleDescription(),
                 QStringLiteral("This Core is set to receive only."));
        // A programmatic tick while disabled goes nowhere.
        extended->setChecked(true);
        QVERIFY(!extended->isChecked());
        QVERIFY(!AppSettings::instance().contains(QStringLiteral("ExtendedTransmit")));

        h.server.setRemoteTransmitAllowed(true);
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QTRY_VERIFY(extended->isEnabled());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Scoped review (addendum G-42): on a desktop that hosts the Core, the
    // Core's own window may not change Extended while another device holds
    // transmit, as the Core refuses that device's peers (the station
    // transmit gate). The box is disabled with the holder's sentence, and a
    // programmatic tick changes nothing. It comes back when transmit is
    // released. No RF: the holder is taken without a key.
    void hostsOwnExtendedWaitsWhileAnotherDeviceHolds()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QVERIFY(h.station.ownsLocalDsp());
        AppSettings::instance().remove(QStringLiteral("ExtendedTransmit"));
        GeneralOptionsPage page(&h.station);
        auto* extended = page.findChild<QCheckBox*>(QStringLiteral("chkExtended"));
        QVERIFY(extended != nullptr);
        QVERIFY(extended->isEnabled());

        TransmitHolder* holder = h.server.transmitHolder();
        TransmitHolder::KeyRequest take;
        take.deviceId = QByteArrayLiteral("another-device");
        QCOMPARE(holder->askKey(take).verdict, KeyingVerdict::Admit);
        QVERIFY(holder->holder().has_value());
        const QString held = TxRefusals::otherDeviceHolds(holder->holder()->name).text;
        QTRY_VERIFY(!extended->isEnabled());
        QCOMPARE(extended->toolTip(), held);
        extended->setChecked(true);
        QVERIFY(!extended->isChecked());
        QVERIFY(!AppSettings::instance().contains(QStringLiteral("ExtendedTransmit")));

        holder->release(QByteArrayLiteral("another-device"), QStringLiteral("test"));
        QTRY_VERIFY(extended->isEnabled());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // A receive-only Core: not permitted, and the controls say why in the
    // Core's words, disabled and never hidden.
    void aReceiveOnlyCoreSaysWhyInItsWords()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        h.server.setRemoteTransmitAllowed(false);
        h.connectSession();
        QTRY_VERIFY(h.client.isHandshakeComplete());
        QCOMPARE(h.client.capabilities().remoteTxVersion, 2);  // Task 77: 2
        QVERIFY(!h.client.capabilities().txPermitted);
        QCOMPARE(h.client.capabilities().txRefusalCode, QStringLiteral("stationReceiveOnly"));
        QCOMPARE(h.client.capabilities().txRefusalReason,
                 QStringLiteral("This Core is set to receive only."));
        WindowControls window(h);
        window.follow(h.client);
        QVERIFY(!window.mox->isEnabled());
        QVERIFY(!window.mox->isHidden());
        QCOMPARE(window.mox->toolTip(), QStringLiteral("This Core is set to receive only."));
        QVERIFY(!window.container.stateOf(ContainerButtonDispatcher::Id::Mox, 0).available);
        QCOMPARE(window.container.stateOf(ContainerButtonDispatcher::Id::Mox, 0).reason,
                 QStringLiteral("This Core is set to receive only."));
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // TX-parity-linkdown (fix wave): the Core loses its radio while the
    // window stays signed in. MOX, TUNE and 2-TONE show disabled with the
    // reason, never hidden, until the radio is back; VOX is left as it was,
    // as Thetis's power-off leaves chkVOX (console.cs:27488-27493).
    void aCoreWithoutItsRadioLocksTheWindowsKeys()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.isHandshakeComplete());
        QVERIFY(h.remote.isConnected());
        WindowControls window(h);
        window.follow(h.client);
        QPushButton* twoTone = buttonNamed(window.applet, QStringLiteral("2-tone test"));
        QVERIFY(twoTone);
        QVERIFY(window.mox->isEnabled());
        QVERIFY(window.tune->isEnabled());
        QVERIFY(twoTone->isEnabled());
        const bool voxBefore = window.vox->isEnabled();

        h.station.setConnectionStateForTest(ConnectionState::Disconnected);
        QTRY_VERIFY(!h.remote.isConnected());
        const QString reason = RadioModel::radioLinkDownReason();
        for (QPushButton* b : {window.mox, window.tune, twoTone}) {
            QVERIFY2(!b->isEnabled(), qPrintable(b->accessibleName()));
            QVERIFY(!b->isHidden());
            QCOMPARE(b->toolTip(), reason);
        }
        QCOMPARE(window.vox->isEnabled(), voxBefore);

        h.station.setConnectionStateForTest(ConnectionState::Connected);
        QTRY_VERIFY(h.remote.isConnected());
        QVERIFY(window.mox->isEnabled());
        QVERIFY(window.tune->isEnabled());
        QVERIFY(twoTone->isEnabled());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Fix round 1 (minor 4): the link-down words follow the state. The
    // Core's link to its radio down or being rebuilt: the radio's link.
    // The Core waiting for a radio: it has none ready. The window's own
    // link to the Core down: not connected to the Core. The TX applet and
    // the container say the same.
    void linkDownWordsFollowTheState()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.isHandshakeComplete());
        QVERIFY(h.remote.isConnected());
        WindowControls window(h);
        window.follow(h.client);
        QPushButton* twoTone = buttonNamed(window.applet, QStringLiteral("2-tone test"));
        QVERIFY(twoTone);
        const auto expectEverywhere = [&](const QString& reason) {
            for (QPushButton* b : {window.mox, window.tune, twoTone}) {
                QVERIFY2(!b->isEnabled(), qPrintable(b->accessibleName()));
                QVERIFY(!b->isHidden());
                QCOMPARE(b->toolTip(), reason);
            }
            for (const auto id : {ContainerButtonDispatcher::Id::Mox,
                                  ContainerButtonDispatcher::Id::Tun,
                                  ContainerButtonDispatcher::Id::TwoTon}) {
                const auto st = window.container.stateOf(id, 0);
                QVERIFY(!st.available);
                QCOMPARE(st.reason, reason);
            }
        };

        // The Core's link to its radio is down or being rebuilt.
        h.station.setConnectionStateForTest(ConnectionState::Disconnected);
        QTRY_VERIFY(!h.remote.isConnected());
        expectEverywhere(QStringLiteral("The link to the radio is down."));
        if (QTest::currentTestFailed()) {
            return;
        }

        // The Core waits for a radio.
        h.station.setStationRadioWaiting(QStringLiteral("Waiting for a radio to be chosen."));
        QTRY_VERIFY(!h.remote.stationRadioWaiting().isEmpty());
        expectEverywhere(QStringLiteral("The Core has no radio ready."));
        if (QTest::currentTestFailed()) {
            return;
        }

        // The radio is back.
        h.station.setStationRadioWaiting(QString());
        h.station.setConnectionStateForTest(ConnectionState::Connected);
        QTRY_VERIFY(h.remote.isConnected());
        QTRY_VERIFY(window.mox->isEnabled());

        // The window's own link to the Core closes.
        h.client.disconnectFromStation(QStringLiteral("test complete"));
        QTRY_VERIFY(!h.remote.isConnected());
        window.follow(h.client);
        expectEverywhere(QStringLiteral("Not connected to the Core."));
    }

    // ---- Keys -------------------------------------------------------------

    // MOX (the TX applet's and the container's) and TUNE key the Core's
    // MoxController through the holder, as this device, three copies per
    // command, the release naming the key's epoch; the window's own
    // controller never keys. Two-tone reaches the Core the same way.
    void moxTuneAndTwoToneKeyTheCoreThroughTheHolder()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        QVERIFY(window.mox && window.tune && window.vox);
        QVERIFY(window.mox->isEnabled());
        MoxController* coreMox = h.station.moxController();
        MoxController* windowMox = h.remote.moxController();
        QSignalSpy windowMoxChanged(windowMox, &MoxController::moxStateChanged);
        const QByteArray device = h.windowKey->fingerprint();

        // The TX applet's MOX.
        window.mox->click();
        QTRY_VERIFY(coreMox->isMox());
        QCOMPARE(h.station.keyedBy().deviceId, device);
        QCOMPARE(h.station.keyedBy().trigger, QByteArrayLiteral("screen"));
        QVERIFY(h.server.transmitHolder()->isHeldBy(device));
        QTRY_VERIFY(h.remote.isTransmitting());
        QVERIFY(window.mox->isChecked());
        const quint32 epoch = h.station.keyedBy().epoch;
        QTRY_COMPARE(h.client.remoteTransmit()->screenEpoch(), epoch);
        window.mox->click();
        QTRY_VERIFY(!coreMox->isMox());
        QTRY_VERIFY(!h.remote.isTransmitting());
        QVERIFY(!window.mox->isChecked());
        const QList<QJsonObject> keys = commandsOf(h.stationLink, QStringLiteral("tx.key"));
        const QList<QJsonObject> unkeys = commandsOf(h.stationLink, QStringLiteral("tx.unkey"));
        QCOMPARE(keys.size(), RemoteTransmitClient::kCopies);
        QVERIFY(sentAsCopies(keys));
        QCOMPARE(argument(keys.first(), QStringLiteral("trigger")).toString(),
                 QStringLiteral("screen"));
        QCOMPARE(unkeys.size(), RemoteTransmitClient::kCopies);
        QVERIFY(sentAsCopies(unkeys));
        QCOMPARE(argument(unkeys.first(), QStringLiteral("epoch")).toInteger(), qint64(epoch));

        // The container's MOX: a new press is a new command.
        QVERIFY(window.container.stateOf(ContainerButtonDispatcher::Id::Mox, 0).available);
        QVERIFY(window.container.click(ContainerButtonDispatcher::Id::Mox, 0).isEmpty());
        QTRY_VERIFY(coreMox->isMox());
        QVERIFY(h.station.keyedBy().epoch > epoch);
        QTRY_VERIFY(window.container.stateOf(ContainerButtonDispatcher::Id::Mox, 0).on);
        QVERIFY(window.container.click(ContainerButtonDispatcher::Id::Mox, 0).isEmpty());
        QTRY_VERIFY(!coreMox->isMox());
        const QList<QJsonObject> keys2 = commandsOf(h.stationLink, QStringLiteral("tx.key"));
        QCOMPARE(keys2.size(), 2 * RemoteTransmitClient::kCopies);
        QVERIFY(sentAsCopies(keys2));

        // TUNE: the Core's TUNE, on and off, pulsed as the Core is set.
        h.station.transmitModel().setPulsedTune(true);
        window.tune->click();
        QTRY_VERIFY(h.station.isTune());
        QTRY_VERIFY(coreMox->isMox());
        QCOMPARE(h.station.keyedBy().deviceId, device);
        QTRY_VERIFY(window.tune->isChecked());
        QTRY_VERIFY(h.remote.transmitModel().isTune());
        QVERIFY(h.station.transmitModel().tunePulsing());
        QTRY_COMPARE(window.tune->text(), QStringLiteral("PULSING..."));
        window.tune->click();
        QTRY_VERIFY(!h.station.isTune());
        QTRY_VERIFY(!coreMox->isMox());
        QTRY_COMPARE(window.tune->text(), QStringLiteral("TUNE"));
        const QList<QJsonObject> tunes = commandsOf(h.stationLink, QStringLiteral("tx.tune"));
        QCOMPARE(tunes.size(), 2 * RemoteTransmitClient::kCopies);
        QVERIFY(sentAsCopies(tunes));
        QVERIFY(argument(tunes.first(), QStringLiteral("on")).toBool());
        QVERIFY(!argument(tunes.last(), QStringLiteral("on")).toBool());

        // TUNE off pressed before the Core's TUNE reached the window: the
        // off still goes, and the Core ends up off.
        window.tune->click();
        window.tune->click();
        QTRY_COMPARE(commandsOf(h.stationLink, QStringLiteral("tx.tune")).size(),
                     4 * RemoteTransmitClient::kCopies);
        QVERIFY(!argument(commandsOf(h.stationLink, QStringLiteral("tx.tune")).last(),
                          QStringLiteral("on")).toBool());
        QTRY_VERIFY(!h.station.isTune());
        QTRY_VERIFY(!coreMox->isMox());
        QTest::qWait(200);
        QVERIFY(!h.station.isTune());
        QVERIFY(!coreMox->isMox());

        // Two-tone: the Core's test (this static test radio has no transmit
        // channel, so the Core refuses it and the window says so).
        QSignalSpy refused(&h.remote, &RadioModel::remoteTransmitRefused);
        window.applet.twoToneButton()->click();
        QTRY_COMPARE(commandsOf(h.stationLink, QStringLiteral("tx.twoTone")).size(),
                     RemoteTransmitClient::kCopies);
        QVERIFY(sentAsCopies(commandsOf(h.stationLink, QStringLiteral("tx.twoTone"))));
        QVERIFY(argument(commandsOf(h.stationLink, QStringLiteral("tx.twoTone")).first(),
                         QStringLiteral("on")).toBool());
        QTRY_COMPARE(refused.count(), 1);
        QVERIFY(!window.applet.twoToneButton()->isChecked());

        // The window's own MoxController keyed nothing, ever.
        QVERIFY(!windowMox->isMox());
        QCOMPARE(windowMoxChanged.count(), 0);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // ── What the Core changes along with a window's own change ───────────

    // A tune to another band brings that band's RF and tune power. The
    // window that tuned shows them, both ways, and also another's change.
    void aTunedWindowShowsTheOtherBandsPower()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        TransmitModel& core = h.station.transmitModel();
        const TransmitModel& shown = h.remote.transmitModel();
        SliceModel* const slice = h.remote.sliceById(h.sliceA);
        QVERIFY(slice);
        slice->setFrequency(14225000.0);
        QTRY_COMPARE(h.station.sliceById(h.sliceA)->frequency(), 14225000.0);
        core.setPower(11);
        core.setTunePowerForBand(Band::Band20m, 7);
        core.setPowerForBand(Band::Band40m, 50);
        core.setTunePowerForBand(Band::Band40m, 21);
        QTRY_COMPARE(shown.power(), 11);
        QTRY_COMPARE(shown.tunePowerForTxBand(), 7);
        for (int i = 0; i < 2; ++i) {
            slice->setFrequency(7180000.0);
            QTRY_COMPARE(core.power(), 50);
            QCOMPARE(core.tunePowerForTxBand(), 21);
            QTRY_COMPARE(shown.power(), 50);
            QTRY_COMPARE(shown.tunePowerForTxBand(), 21);
            slice->setFrequency(14225000.0);
            QTRY_COMPARE(core.power(), 11);
            QTRY_COMPARE(shown.power(), 11);
            QTRY_COMPARE(shown.tunePowerForTxBand(), 7);
        }
        // A drag that goes on after the tune is not put back by it.
        slice->setFrequency(7180000.0);
        for (int power = 60; power <= 70; ++power) {
            h.remote.transmitModel().setPower(power);
            QTest::qWait(5);
            QCOMPARE(shown.power(), power);
        }
        QTRY_COMPARE(core.power(), 70);
        QTest::qWait(100);
        QCOMPARE(shown.power(), 70);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Setup edits reach both slices. A pick on A leaves B's own TX choice
    // intact for handoff. The transmit filter still follows RADE.
    void aWindowKeepsTheOtherSlicesAntennaAndShowsTheRadeFilter()
    {
        Test::QuietRadioConnection radio;
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.station.injectConnectionForTest(&radio);
        const auto unplug = qScopeGuard([&h] { h.station.injectConnectionForTest(nullptr); });
        SliceModel* const coreA = h.station.sliceById(h.sliceA);
        SliceModel* const coreB = h.station.sliceById(h.sliceB);
        coreB->setFrequency(14210000.0);
        h.station.setActiveSlice(1);
        h.station.wireSliceSignalsForTest();
        h.station.setActiveSlice(0);
        h.station.wireSliceSignalsForTest();
        QCOMPARE(h.station.txBoundSlice(), coreA);
        h.station.alexControllerMutable().setTxAnt(Band::Band20m, 3);
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        h.station.setActiveSlice(1);
        SliceModel* const a = h.remote.sliceById(h.sliceA);
        SliceModel* const b = h.remote.sliceById(h.sliceB);
        QVERIFY(a && b);
        QTRY_COMPARE(a->txAntenna(), QStringLiteral("ANT3"));
        QTRY_COMPARE(b->txAntenna(), QStringLiteral("ANT3"));
        a->setTxAntenna(QStringLiteral("ANT1"));
        QTRY_COMPARE(coreA->txAntenna(), QStringLiteral("ANT1"));
        QCOMPARE(coreB->txAntenna(), QStringLiteral("ANT3"));
        QCOMPARE(b->txAntenna(), QStringLiteral("ANT3"));
        QCOMPARE(a->txAntenna(), QStringLiteral("ANT1"));
        h.station.alexControllerMutable().setTxAnt(Band::Band20m, 2);
        QTRY_COMPARE(a->txAntenna(), QStringLiteral("ANT2"));
        QTRY_COMPARE(b->txAntenna(), QStringLiteral("ANT2"));

        const TransmitModel& core = h.station.transmitModel();
        const TransmitModel& shown = h.remote.transmitModel();
        const int low = core.filterLow();
        const int high = core.filterHigh();
        QTRY_COMPARE(shown.filterHigh(), high);
        a->setDspMode(DSPMode::RADE_U);
        QTRY_VERIFY(core.filterLow() != low);
        QTRY_COMPARE(shown.filterLow(), core.filterLow());
        QTRY_COMPARE(shown.filterHigh(), core.filterHigh());
        a->setDspMode(DSPMode::USB);
        QTRY_COMPARE(core.filterLow(), low);
        QTRY_COMPARE(shown.filterLow(), low);
        QTRY_COMPARE(shown.filterHigh(), high);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // The window tunes its own keyed slice past the band edge: the Core ends
    // the key, the button goes dark, and the window shows the words a window
    // at the radio shows.
    void aBandEdgeDropDarkensTheButtonAndSaysWhy_data()
    {
        QTest::addColumn<bool>("tune");
        QTest::newRow("TUNE") << true;
        QTest::newRow("MOX") << false;
    }
    void aBandEdgeDropDarkensTheButtonAndSaysWhy()
    {
        QFETCH(bool, tune);
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        h.station.installBandPlanMoxCheckForTest();
        SliceModel* const core = h.station.sliceById(h.sliceA);
        core->setDspMode(DSPMode::USB);
        core->setFrequency(14340000.0);
        SliceModel* const slice = h.remote.sliceById(h.sliceA);
        QVERIFY(slice);
        QTRY_COMPARE(slice->frequency(), 14340000.0);
        QTRY_COMPARE(slice->dspMode(), DSPMode::USB);
        QSignalSpy local(h.station.moxController(), &MoxController::moxRejected);
        QSignalSpy shown(&h.remote, &RadioModel::remoteTransmitRefused);
        QPushButton* const button = tune ? window.tune : window.mox;

        for (int i = 1; i <= 2; ++i) {
            button->click();
            QTRY_VERIFY(h.station.moxController()->isMox());
            QTRY_VERIFY(h.remote.isTransmitting());
            QTRY_VERIFY(button->isChecked());
            slice->setFrequency(14351000.0);
            QTRY_VERIFY(!h.station.moxController()->isMox());
            QTRY_VERIFY(!button->isChecked());
            QVERIFY(!h.remote.transmitModel().isTune());
            QCOMPARE(window.tune->text(), QStringLiteral("TUNE"));
            QCOMPARE(local.count(), i);
            QTRY_COMPARE(shown.count(), i);
            QCOMPARE(shown.last().first().toString(), local.last().first().toString());
            slice->setFrequency(14340000.0);
            QTRY_COMPARE(core->frequency(), 14340000.0);
            QTRY_COMPARE(h.station.moxController()->state(), MoxState::Rx);
            QTRY_VERIFY(!h.remote.isTransmitting());
        }

        // The window's own release, and a stop from an earlier session,
        // say nothing.
        button->click();
        QTRY_VERIFY(button->isChecked());
        button->click();
        QTRY_VERIFY(!h.station.moxController()->isMox());
        QTRY_VERIFY(!button->isChecked());
        QCOMPARE(shown.count(), 2);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
        QCOMPARE(shown.count(), 2);
    }

    // A key the Core refuses shows the Core's reason where a local refusal
    // shows, and the button follows the Core. Another device holding
    // transmit (here the radio's own position): the Core's sentence and fix.
    void aRefusedKeyShowsTheCoresReason()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        QSignalSpy refused(&h.remote, &RadioModel::remoteTransmitRefused);
        QSignalSpy refusedCodes(h.client.remoteTransmit(), &RemoteTransmitClient::refused);

        // The band plan: slice A off the band.
        h.station.installBandPlanMoxCheckForTest();
        h.station.sliceById(h.sliceA)->setFrequency(14400000.0);
        window.mox->click();
        QTRY_COMPARE(refused.count(), 1);
        QCOMPARE(refusedCodes.last().at(1).toString(), QStringLiteral("bandPlan"));
        const QString reason = refused.last().first().toString();
        QVERIFY2(OperatorWording::isPlain(reason), qPrintable(reason));
        QVERIFY(!h.station.moxController()->isMox());
        QVERIFY(!window.mox->isChecked());
        QVERIFY(!h.client.remoteTransmit()->micKeyDown());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // JJ's ruling (2026-09-29), as Thetis: with the Core's Prevent
    // transmitting on a different band on, the window's slice B parked on
    // 40 m does not block a key on its active slice A on 20 m; a key or
    // TUNE on B while A stays the active slice is refused with the Core's
    // band plan reason.
    void aDifferentBandKeyFromTheWindowIsRefusedByTheCore()
    {
        auto& settings = AppSettings::instance();
        const QString key = QStringLiteral("PreventTxOnDifferentBandToRx");
        const auto restore = qScopeGuard([&settings, &key] { settings.remove(key); });
        settings.setValue(key, QStringLiteral("True"));
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        h.station.installBandPlanMoxCheckForTest();
        const QByteArray device = h.windowKey->fingerprint();
        SliceOwnership* const owners = h.station.sliceOwnership();
        TxSliceArbiter* const arbiter = h.station.txSliceArbiter();
        QTRY_COMPARE(owners->mark(h.sliceA).subject(), device);
        QTRY_COMPARE(owners->mark(h.sliceB).subject(), device);
        SliceModel* const b = h.station.sliceById(h.sliceB);
        QVERIFY(b);
        b->setDspMode(DSPMode::LSB);
        b->setFrequency(7150000.0);
        owners->setActive(device, h.sliceA);
        MoxController* const coreMox = h.station.moxController();
        QSignalSpy refused(&h.remote, &RadioModel::remoteTransmitRefused);
        QSignalSpy refusedCodes(h.client.remoteTransmit(), &RemoteTransmitClient::refused);

        // Slice A 20 m active, slice B parked on 40 m: A transmits.
        window.mox->click();
        QTRY_VERIFY(coreMox->isMox());
        QCOMPARE(arbiter->txBoundSliceId(), h.sliceA);
        window.mox->click();
        QTRY_VERIFY(!coreMox->isMox());
        QTRY_VERIFY(!h.remote.isTransmitting());
        QCOMPARE(refused.count(), 0);

        // The window's transmit moves to its own B; A stays active.
        QTRY_COMPARE(coreMox->state(), MoxState::Rx);
        // The window's MOX follows the Core's `transmitting`, which reaches
        // it on the Core's delta flush, after the Core's own state. A late
        // `true` from this key can light it after the checks above; the
        // Core's `false` follows. A press then is a new key (TX rulings,
        // item 1; pressAfterAReleaseKeysWhileTheCoreStillShowsTheKey); this
        // case waits for the release so its key is the refused one.
        QTRY_VERIFY(!window.mox->isChecked());
        QVERIFY(arbiter->requestHandoff(h.sliceB, device));
        QCOMPARE(arbiter->txBoundSliceId(), h.sliceB);
        const QString reason = QStringLiteral(
            "Transmit would be on 40 m while another slice you have open is on 20 m, "
            "and Setup is set to prevent transmitting on a different band.");

        // The key is refused with the Core's reason.
        window.mox->click();
        QTRY_COMPARE(refused.count(), 1);
        QCOMPARE(refused.last().first().toString(), reason);
        QCOMPARE(refusedCodes.last().at(1).toString(), QStringLiteral("bandPlan"));
        QVERIFY(!coreMox->isMox());
        QTRY_VERIFY(!window.mox->isChecked());
        QCOMPARE(arbiter->txBoundSliceId(), h.sliceB);

        // TUNE is refused the same way.
        window.tune->click();
        QTRY_COMPARE(refused.count(), 2);
        QCOMPARE(refused.last().first().toString(), reason);
        QCOMPARE(refusedCodes.last().at(1).toString(), QStringLiteral("bandPlan"));
        QVERIFY(!coreMox->isMox());
        QVERIFY(!h.station.isTune());
        QTRY_VERIFY(!window.tune->isChecked());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // TX rulings (JJ, 2026-09-30, item 1): a quick key and release, then a
    // press while the window still shows the Core transmitting for the key
    // it let go (the Core's `false` not yet here). The press is a new key,
    // as the desktop's button toggles against its own intent, and the window
    // ends keyed.
    void pressAfterAReleaseKeysWhileTheCoreStillShowsTheKey()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        MoxController* coreMox = h.station.moxController();
        RemoteTransmitClient* tx = h.client.remoteTransmit();
        const QByteArray device = h.windowKey->fingerprint();

        window.mox->click();
        QTRY_VERIFY(coreMox->isMox());
        QTRY_VERIFY(h.remote.isTransmitting());
        QVERIFY(window.mox->isChecked());
        const quint32 first = h.station.keyedBy().epoch;
        QTRY_COMPARE(tx->screenEpoch(), first);

        // Released; the Core's confirmation is on its way.
        window.mox->click();
        QVERIFY(!tx->screenKeyDown());
        QVERIFY(tx->screenReleasePending());
        QVERIFY(h.remote.isTransmitting());
        // The Core's late `true` lights the button as TxApplet's
        // syncFromCore does from the window's `transmitting`.
        {
            QSignalBlocker blocker(window.mox);
            window.mox->setChecked(h.remote.isTransmitting());
        }
        QVERIFY(window.mox->isChecked());
        const int keysBefore = commandsOf(h.stationLink, QStringLiteral("tx.key")).size();

        // The press is a key, not a second release.
        window.mox->click();
        QVERIFY(tx->screenKeyDown());
        QVERIFY(!tx->screenReleasePending());
        QTRY_COMPARE(commandsOf(h.stationLink, QStringLiteral("tx.key")).size(),
                     keysBefore + RemoteTransmitClient::kCopies);
        QTRY_VERIFY(coreMox->isMox() && h.station.keyedBy().epoch > first);
        QCOMPARE(h.station.keyedBy().deviceId, device);
        QTest::qWait(200);
        QVERIFY(coreMox->isMox());
        QVERIFY(tx->screenKeyDown());
        QTRY_VERIFY(window.mox->isChecked());

        // A press while truly keyed still unkeys.
        window.mox->click();
        QTRY_VERIFY(!coreMox->isMox());
        QTRY_VERIFY(!h.remote.isTransmitting());
        QTRY_VERIFY(!window.mox->isChecked());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // TX rulings (item 1): the normal toggle is unchanged, and a release
    // waiting for the Core's confirmation keys nothing without a press.
    void aNormalToggleWorksAndNothingKeysWithoutAPress()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        MoxController* coreMox = h.station.moxController();
        RemoteTransmitClient* tx = h.client.remoteTransmit();

        for (int round = 0; round < 2; ++round) {
            window.mox->click();
            QTRY_VERIFY(coreMox->isMox());
            QTRY_VERIFY(h.remote.isTransmitting());
            QVERIFY(window.mox->isChecked());
            window.mox->click();
            QVERIFY(tx->screenReleasePending());
            QTRY_VERIFY(!coreMox->isMox());
            QTRY_VERIFY(!h.remote.isTransmitting());
            QTRY_VERIFY(!tx->screenReleasePending());
            QVERIFY(!window.mox->isChecked());
        }
        const int keys = commandsOf(h.stationLink, QStringLiteral("tx.key")).size();
        QCOMPARE(keys, 2 * RemoteTransmitClient::kCopies);
        QTest::qWait(200);
        QVERIFY(!coreMox->isMox());
        QVERIFY(!tx->screenKeyDown());
        QCOMPARE(commandsOf(h.stationLink, QStringLiteral("tx.key")).size(), keys);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // TX rulings (item 1): TUNE shares the rule. A press after TUNE was let
    // go, while the window still shows the Core's TUNE on, turns it on.
    void tunePressAfterAReleaseTunesWhileTheCoreStillShowsIt()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        RemoteTransmitClient* tx = h.client.remoteTransmit();

        window.tune->click();
        QTRY_VERIFY(h.station.isTune());
        QTRY_VERIFY(h.remote.transmitModel().isTune());
        QTRY_VERIFY(window.tune->isChecked());

        window.tune->click();
        QVERIFY(!tx->tuneAsked());
        QVERIFY(tx->tuneReleasePending());
        QVERIFY(h.remote.transmitModel().isTune());
        {
            QSignalBlocker blocker(window.tune);
            window.tune->setChecked(h.remote.transmitModel().isTune());
        }

        // On, off, and this press's on: three commands, each sent as copies.
        window.tune->click();
        QVERIFY(tx->tuneAsked());
        QVERIFY(window.tune->isChecked());
        QTRY_COMPARE(commandsOf(h.stationLink, QStringLiteral("tx.tune")).size(),
                     3 * RemoteTransmitClient::kCopies);
        QVERIFY(argument(commandsOf(h.stationLink, QStringLiteral("tx.tune")).last(),
                         QStringLiteral("on")).toBool());
        QTest::qWait(200);
        QVERIFY(h.station.isTune());

        window.tune->click();
        QTRY_VERIFY(!h.station.isTune());
        QTRY_VERIFY(!h.station.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // TX rulings review (I-1a): the window's VOX may keep the Core
    // transmitting after MOX is let go. The lit button's press then stops
    // the radio (the MOX off's "unkey whatever keys"), never a new key.
    void withVoxArmedAPressAfterAReleaseUnkeys()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        MoxController* coreMox = h.station.moxController();
        RemoteTransmitClient* tx = h.client.remoteTransmit();

        window.mox->click();
        QTRY_VERIFY(coreMox->isMox());
        QTRY_VERIFY(h.remote.isTransmitting());
        // As StationClient reports the Core's VOX armed by this window.
        tx->setVoxArmed(true);
        window.mox->click();
        QVERIFY(!tx->screenKeyDown());
        QVERIFY(!tx->screenReleasePending());
        QVERIFY(h.remote.isTransmitting());
        {
            QSignalBlocker blocker(window.mox);
            window.mox->setChecked(true);
        }
        QVERIFY(!h.remote.moxPressAsksOn(false));

        // The press: the release's unkey and this one go (the link sends
        // each as copies, after this returns); the only key is the first.
        window.mox->click();
        QVERIFY(!tx->screenKeyDown());
        QVERIFY(!window.mox->isChecked());
        QTRY_COMPARE(commandsOf(h.stationLink, QStringLiteral("tx.unkey")).size(),
                     2 * RemoteTransmitClient::kCopies);
        QTest::qWait(200);
        QCOMPARE(commandsOf(h.stationLink, QStringLiteral("tx.key")).size(),
                 RemoteTransmitClient::kCopies);
        QVERIFY(!coreMox->isMox());
        tx->setVoxArmed(false);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // The radio's own key holds transmit ("Radio"): the window is told why
    // it may not transmit, and a press that races it gets the Core's
    // sentence and its fix (taking transmit is Task 77's).
    void anotherHolderRefusesWithItsSentence()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        QSignalSpy refused(&h.remote, &RadioModel::remoteTransmitRefused);
        QSignalSpy refusedCodes(h.client.remoteTransmit(), &RemoteTransmitClient::refused);
        h.station.setMoxFromButton(true);
        QTRY_VERIFY(h.station.moxController()->isMox());
        QTRY_VERIFY(!h.client.capabilities().txPermitted);
        QCOMPARE(h.client.capabilities().txRefusalCode, QStringLiteral("otherDeviceHolds"));
        QCOMPARE(h.client.capabilities().txRefusalReason,
                 QStringLiteral("Radio has the transmitter."));
        QCOMPARE(h.client.capabilities().txRefusalFix, QStringLiteral("takeTransmit"));
        window.follow(h.client);
        QVERIFY(!window.mox->isEnabled());
        QCOMPARE(window.mox->toolTip(), QStringLiteral("Radio has the transmitter."));
        h.remote.setMoxFromButton(true);   // a press racing the refusal
        QTRY_COMPARE(refused.count(), 1);
        QCOMPARE(refused.last().first().toString(), QStringLiteral("Radio has the transmitter."));
        QCOMPARE(refusedCodes.last().at(1).toString(), QStringLiteral("otherDeviceHolds"));
        QCOMPARE(refusedCodes.last().at(2).toString(), QStringLiteral("takeTransmit"));
        QCOMPARE(h.station.keyedBy().trigger, QByteArrayLiteral("station"));
        h.station.setMoxFromButton(false);
        QTRY_VERIFY(!h.station.moxController()->isMox());
        QVERIFY(!h.remote.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // A window whose Core does not offer remoteTxVersion keeps today's
    // behaviour: nothing goes to the Core, the local refusal says why.
    void aCoreWithoutRemoteTransmitKeepsTodaysBehaviour()
    {
        Test::RemoteAudioSessionHarness h;
        h.declareRemoteTx = false;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        h.connectSession();
        QTRY_VERIFY(h.client.isHandshakeComplete());
        QCOMPARE(h.client.capabilities().remoteTxVersion, 0);
        QVERIFY(!h.client.capabilities().txPermitted);
        QVERIFY(!h.client.remoteTransmitAvailable());
        QVERIFY(!h.remote.remoteTransmitRouted());
        // Merge of Tasks 38 and 39: no txState, so the Options page's
        // time-out settings wait for a newer Core.
        QCOMPARE(h.client.capabilities().txStateVersion, 0);
        QVERIFY(!h.client.transmitTimeOutAvailable());
        WindowControls window(h);
        window.follow(h.client);
        QVERIFY(!window.mox->isEnabled());
        QVERIFY(!window.container.stateOf(ContainerButtonDispatcher::Id::Mox, 0).available);
        QCOMPARE(window.container.stateOf(ContainerButtonDispatcher::Id::Mox, 0).reason,
                 QStringLiteral("Remote transmit controls are not available from this Core."));
        // Even reached around the disabled button, the press stays here.
        QSignalSpy rejected(h.remote.moxController(), &MoxController::moxRejected);
        h.remote.setMoxFromButton(true);
        QCOMPARE(rejected.count(), 1);
        QTest::qWait(200);
        QVERIFY(commandsOf(h.stationLink, QStringLiteral("tx.key")).isEmpty());
        QVERIFY(!h.station.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // ---- The microphone ---------------------------------------------------

    // An unkeyed PC microphone still drives the real Phone/CW gauge. An
    // already-open injected bus would hide a missing capture demand here.
    void unkeyedPcMicrophoneKeepsLocalPreviewWithoutSending()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        AudioEngine* engine = h.remote.audioEngine();
        CaptureSupervisor::Options options;
        options.program = QCoreApplication::applicationFilePath();
        options.arguments = {QStringLiteral("--fake-capture-child"), QStringLiteral("ready")};
        options.helloTimeoutMs = Test::kFakeCaptureChildStartMs;   // 3000 in production
        engine->setCaptureSupervisorOptionsForTest(options);
        RemoteMediaController remoteMedia(&h.client, &h.remote, nullptr);
        DaemonMediaController daemonMedia(&h.server, &h.station);
        PhoneCwApplet phone(&h.remote);
        HGauge* gauge = nullptr;
        for (HGauge* candidate : phone.findChildren<HGauge*>()) {
            if (candidate->accessibleName() == QStringLiteral("Microphone level gauge")) {
                gauge = candidate;
            }
        }
        QVERIFY(gauge);
        h.connectSession();
        QTRY_VERIFY(remoteMedia.micLineOpen());
        QTRY_VERIFY_WITH_TIMEOUT(engine->pcMicInputLevel() > 0.1f,
                                 Test::kFakeCaptureChildStartMs);
        QTRY_VERIFY(gauge->value() > -30.0);
        QVERIFY(!remoteMedia.micUplinkRunning());
        QCOMPARE(remoteMedia.micPacketsSent(), quint64(0));
        QVERIFY(!h.station.moxController()->isMox());

        // A keyed capture shares the preview demand, and releasing PTT
        // leaves local metering alive without continuing the uplink.
        QVERIFY(pressMoxUntilKeyed(h));
        QTRY_VERIFY(remoteMedia.micPacketsSent() > 0);
        h.remote.setMoxFromButton(false);
        QTRY_VERIFY(!remoteMedia.micUplinkRunning());
        QTRY_VERIFY(!h.station.moxController()->isMox());
        const quint64 stopped = remoteMedia.micPacketsSent();
        QTRY_VERIFY(engine->pcMicInputLevel() > 0.1f);
        QTRY_VERIFY(gauge->value() > -30.0);
        QCOMPARE(remoteMedia.micPacketsSent(), stopped);

        // ClientAudio is also the remote acceptance for VAX; model source
        // changes must release this computer's PC preview demand.
        h.remote.transmitModel().setMicSourceLocked(false);
        // Tests the VAX path itself, which Windows does not offer.
        h.remote.transmitModel().setVaxSourceAvailable(true);
        h.remote.transmitModel().setMicSource(MicSource::Vax);
        QTRY_COMPARE(engine->captureStatus().state, CaptureSupervisor::Status::State::Closed);
        h.remote.transmitModel().setMicSource(MicSource::Pc);
        QTRY_VERIFY_WITH_TIMEOUT(engine->pcMicInputLevel() > 0.1f,   // a new helper
                                 Test::kFakeCaptureChildStartMs);

        // Follow the accepted radio-source control path in both directions.
        h.client.requestMicSource(MicSource::Radio);
        QTRY_COMPARE(h.client.remoteTransmit()->acceptedMicSource(), RemoteMicSource::RadioMic);
        QTRY_COMPARE(h.remote.transmitModel().micSource(), MicSource::Radio);
        QTRY_COMPARE(engine->captureStatus().state, CaptureSupervisor::Status::State::Closed);
        h.client.requestMicSource(MicSource::Pc);
        QTRY_COMPARE(h.client.remoteTransmit()->acceptedMicSource(), RemoteMicSource::ClientAudio);
        QTRY_COMPARE(h.remote.transmitModel().micSource(), MicSource::Pc);
        QTRY_VERIFY_WITH_TIMEOUT(engine->pcMicInputLevel() > 0.1f,   // a new helper
                                 Test::kFakeCaptureChildStartMs);
        QTRY_VERIFY(gauge->value() > -30.0);
        QVERIFY(!remoteMedia.micUplinkRunning());
        QCOMPARE(remoteMedia.micPacketsSent(), stopped);

        // Another consumer's Test Mic demand survives the source switch.
        auto testMic = engine->acquireCaptureDemand(CaptureSupervisor::Demand::TestMic);
        h.remote.transmitModel().setMicSource(MicSource::Radio);
        QTRY_VERIFY(engine->pcMicInputLevel() > 0.1f);
        testMic.release();
        QTRY_COMPARE(engine->captureStatus().state, CaptureSupervisor::Status::State::Closed);
        h.remote.transmitModel().setMicSource(MicSource::Pc);
        QTRY_VERIFY_WITH_TIMEOUT(engine->pcMicInputLevel() > 0.1f,   // a new helper
                                 Test::kFakeCaptureChildStartMs);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
        QTRY_COMPARE(engine->captureStatus().state, CaptureSupervisor::Status::State::Closed);
        QCOMPARE(engine->pcMicInputLevel(), 0.0f);
    }

    // Old preview samples must neither queue for a later key nor be
    // encoded at the key edge before the next idle timer tick can drain.
    void previewDiscardsIdleAndPreKeyAudio()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        auto microphone = std::make_unique<FakeAudioBus>();
        FakeAudioBus* input = microphone.get();
        AudioFormat format;
        format.sampleRate = 48000;
        format.channels = 1;
        format.sample = AudioFormat::Sample::Float32;
        QVERIFY(input->open(format));
        h.remote.audioEngine()->setTxInputBusForTest(std::move(microphone));
        RemoteMediaController remoteMedia(&h.client, &h.remote, nullptr);
        DaemonMediaController daemonMedia(&h.server, &h.station);
        h.connectSession();
        QTRY_VERIFY(remoteMedia.micLineOpen());
        const std::vector<float> idle(1920, -0.5f);
        input->setPullData(QByteArray(reinterpret_cast<const char*>(idle.data()),
                                     static_cast<int>(idle.size() * sizeof(float))));
        QTRY_VERIFY(input->pullCount() >= 2);
        QCOMPARE(remoteMedia.micPacketsSent(), quint64(0));
        // Arrives just before key-down, with no event-loop turn to drain.
        input->setPullData(QByteArray(reinterpret_cast<const char*>(idle.data()),
                                     static_cast<int>(idle.size() * sizeof(float))));
        remoteMedia.setMicKeyDown(true);
        QCOMPARE(remoteMedia.micPacketsSent(), quint64(0));
        QVERIFY(remoteMedia.micUplinkRunning());
        const std::vector<float> fresh(1920, 0.25f);
        input->setPullData(QByteArray(reinterpret_cast<const char*>(fresh.data()),
                                     static_cast<int>(fresh.size() * sizeof(float))));
        QTRY_VERIFY(remoteMedia.micPacketsSent() >= 2);
        QVERIFY(!h.station.moxController()->isMox());
        remoteMedia.setMicKeyDown(false);
        const quint64 stopped = remoteMedia.micPacketsSent();
        const int consumed = input->pullCount();
        input->setPullData(QByteArray(reinterpret_cast<const char*>(idle.data()),
                                     static_cast<int>(idle.size() * sizeof(float))));
        QTRY_VERIFY(input->pullCount() > consumed);
        QCOMPARE(remoteMedia.micPacketsSent(), stopped);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // The media start offers the microphone line. The window sends its
    // microphone only while its key is down (and the Core keys from it,
    // once its buffer fills) and never otherwise, counted in packets.
    void theMicrophoneRunsOnlyWhileKeyed()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        attachMicrophone(h, 0.3f);
        RemoteMediaController remoteMedia(&h.client, &h.remote, nullptr);
        DaemonMediaController daemonMedia(&h.server, &h.station);
        QSignalSpy coreControls(&h.server, &StationServer::mediaControlReceived);
        h.connectSession();
        QTRY_VERIFY_WITH_TIMEOUT(daemonMedia.micReceiver() != nullptr, 5000);
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QVERIFY(remoteMedia.micLineNegotiated());
        bool offered = false;
        for (const auto& call : coreControls) {
            const QJsonObject c = call.at(0).toJsonObject();
            if (c.value(QStringLiteral("op")) == QLatin1String("start")) {
                offered = c.value(QStringLiteral("remoteTxVersion")).toInt() == 1;
            }
        }
        QVERIFY(offered);
        WindowControls window(h);
        window.follow(h.client);
        QTest::qWait(1500);
        QCOMPARE(remoteMedia.micPacketsSent(), quint64(0));
        QVERIFY(!remoteMedia.micUplinkRunning());

        // MOX down: the microphone goes, the Core keys on a filled buffer,
        // from this window's line.
        window.mox->click();
        QVERIFY(remoteMedia.micUplinkRunning());
        QTRY_VERIFY_WITH_TIMEOUT(h.station.moxController()->isMox(), 5000);
        QCOMPARE(h.station.keyedBy().deviceId, h.windowKey->fingerprint());
        QVERIFY(h.station.remoteMicInUse());
        QTRY_VERIFY_WITH_TIMEOUT(remoteMedia.micPacketsSent() >= 20, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(daemonMedia.micReceiver()->stats().accepted >= 20, 5000);

        // Released: nothing more goes, and the Core is unkeyed.
        window.mox->click();
        QVERIFY(!remoteMedia.micUplinkRunning());
        QTRY_VERIFY(!h.station.moxController()->isMox());
        const quint64 stopped = remoteMedia.micPacketsSent();
        QTest::qWait(400);
        QCOMPARE(remoteMedia.micPacketsSent(), stopped);
        QVERIFY(!h.remote.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // With no microphone audio the Core refuses the key micNotReady, and
    // the window says so.
    void aKeyWithoutMicrophoneAudioIsRefused()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        // A microphone that gives nothing.
        attachMicrophone(h, -1.0f);
        RemoteMediaController remoteMedia(&h.client, &h.remote, nullptr);
        DaemonMediaController daemonMedia(&h.server, &h.station);
        h.connectSession();
        QTRY_VERIFY_WITH_TIMEOUT(daemonMedia.micReceiver() != nullptr, 5000);
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QSignalSpy refusedCodes(h.client.remoteTransmit(), &RemoteTransmitClient::refused);
        h.remote.setMoxFromButton(true);
        QTRY_COMPARE_WITH_TIMEOUT(refusedCodes.count(), 1, 5000);
        QCOMPARE(refusedCodes.first().at(1).toString(), QStringLiteral("micNotReady"));
        QCOMPARE(refusedCodes.first().at(0).toString(),   // fix wave M4
                 QStringLiteral("No sound has reached the Core from this device's microphone. "
                                "Wait a moment and try again."));
        QVERIFY(!h.station.moxController()->isMox());
        QVERIFY(!remoteMedia.micUplinkRunning());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Fix wave C1: a window with no microphone line (no media yet, as right
    // after a reconnect) is refused its voice key in plain words, and the
    // Core never keys on its own microphone; TUNE still keys.
    void aKeyWithoutTheMicrophoneLineIsRefusedAndNothingKeys()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QSignalSpy refusedCodes(h.client.remoteTransmit(), &RemoteTransmitClient::refused);
        h.remote.setMoxFromButton(true);
        QTRY_COMPARE_WITH_TIMEOUT(refusedCodes.count(), 1, 5000);
        QCOMPARE(refusedCodes.first().at(1).toString(), QStringLiteral("micNotReady"));
        QCOMPARE(refusedCodes.first().at(0).toString(), TxRefusals::micNotConnected().text);
        QVERIFY(!h.station.moxController()->isMox());
        QVERIFY(!h.station.remoteMicInUse());
        QTRY_VERIFY(!h.remote.moxController()->isMox());
        h.remote.setTune(true);
        QTRY_VERIFY(h.station.moxController()->isMox());
        h.remote.setTune(false);
        QTRY_VERIFY(!h.station.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // ---- VOX --------------------------------------------------------------

    // The window's VOX button arms the Core's VOX (transmit.voxEnabled); the
    // window then streams its microphone unkeyed, the Core's VOX keys from
    // it as this device, and disarming stops both.
    // Fix wave M6: VOX the window did not arm (turned on at the Core
    // itself, or by another device) never starts its microphone or its
    // keepalives.
    void voxArmedElsewhereDoesNotStreamTheWindowsMicrophone()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        attachMicrophone(h, 0.3f);
        RemoteMediaController remoteMedia(&h.client, &h.remote, nullptr);
        DaemonMediaController daemonMedia(&h.server, &h.station);
        h.connectSession();
        QTRY_VERIFY_WITH_TIMEOUT(daemonMedia.micReceiver() != nullptr, 5000);
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        h.station.transmitModel().setVoxEnabled(true);
        QTRY_VERIFY(h.remote.transmitModel().voxEnabled());
        QVERIFY(!h.client.voxArmedHere());
        QTest::qWait(400);
        QVERIFY(!remoteMedia.micUplinkRunning());
        QCOMPARE(remoteMedia.micPacketsSent(), quint64(0));
        QVERIFY(!h.client.remoteTransmit()->keepaliveRunning());
        h.station.transmitModel().setVoxEnabled(false);
        QTRY_VERIFY(!h.remote.transmitModel().voxEnabled());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Fix wave 2 (M8): until this computer's microphone line to the Core
    // opens, the VOX button shows disabled with the plain reason (not
    // refused on write); it comes alive when the media connection carries
    // the line, and goes back when the line closes. The Core's refusal
    // stays the backstop.
    void voxShowsDisabledWithItsReasonUntilTheMicrophoneLineOpens()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        attachMicrophone(h, 0.3f);
        RemoteMediaController remoteMedia(&h.client, &h.remote, nullptr);
        QSignalSpy line(&remoteMedia, &RemoteMediaController::micLineChanged);
        WindowControls window(h);
        QObject::connect(&remoteMedia, &RemoteMediaController::micLineChanged, &window.applet,
                         [&]() { window.follow(h.client, &remoteMedia); });
        auto daemonMedia = std::make_unique<DaemonMediaController>(&h.server, &h.station);
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        window.follow(h.client, &remoteMedia);
        if (!remoteMedia.micLineOpen()) {
            // Transmit is permitted, the line is not there yet.
            QVERIFY(!window.vox->isEnabled());
            QCOMPARE(window.vox->toolTip(), TxRefusals::micNotConnected().text);
            QVERIFY(window.mox->isEnabled());
        }
        QTRY_VERIFY_WITH_TIMEOUT(remoteMedia.micLineOpen(), 5000);
        QVERIFY(line.count() >= 1);
        QCOMPARE(line.last().first().toBool(), true);
        QTRY_VERIFY(window.vox->isEnabled());
        QVERIFY(window.vox->toolTip() != TxRefusals::micNotConnected().text);

        // The media connection goes (the line with it): disabled again,
        // with the reason, while MOX stays as it was.
        daemonMedia.reset();
        QTRY_VERIFY_WITH_TIMEOUT(!remoteMedia.micLineOpen(), 5000);
        QTRY_VERIFY(!window.vox->isEnabled());
        QCOMPARE(window.vox->toolTip(), TxRefusals::micNotConnected().text);
        QVERIFY(window.mox->isEnabled());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // With no media at all (a window whose media never starts), VOX stays
    // disabled with the reason while transmit is permitted.
    void voxWithNoMediaStaysDisabledWithTheReason()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        RemoteMediaController remoteMedia(&h.client, &h.remote, nullptr);
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client, &remoteMedia);
        QVERIFY(!remoteMedia.micLineOpen());
        QVERIFY(!window.vox->isEnabled());
        QCOMPARE(window.vox->toolTip(), TxRefusals::micNotConnected().text);
        QCOMPARE(window.vox->accessibleDescription(), TxRefusals::micNotConnected().text);
        // Transmit refused as a whole: that reason shows instead.
        window.applet.setTransmitPermitted(false, QStringLiteral("This Core is set to receive only."));
        QCOMPARE(window.vox->toolTip(), QStringLiteral("This Core is set to receive only."));
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    void voxArmedFromTheWindowKeysTheCoreFromItsMicrophone()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        attachMicrophone(h, 0.3f);
        RemoteMediaController remoteMedia(&h.client, &h.remote, nullptr);
        DaemonMediaController daemonMedia(&h.server, &h.station);
        h.connectSession();
        QTRY_VERIFY_WITH_TIMEOUT(daemonMedia.micReceiver() != nullptr, 5000);
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        QVERIFY(window.vox->isEnabled());
        QTest::qWait(500);
        QCOMPARE(remoteMedia.micPacketsSent(), quint64(0));

        // iPhone app plan Task 77 (ruling 8.4): arming VOX needs holding
        // transmit. This window takes it with a press of its MOX (a
        // person's key on unheld transmit takes it), then arms VOX.
        QVERIFY(pressMoxUntilKeyed(h));
        h.remote.setMoxFromButton(false);
        QTRY_VERIFY(!h.station.moxController()->isMox());
        QTRY_COMPARE(h.client.transmitHolderText(), QStringLiteral("This computer holds transmit."));
        window.vox->click();
        QTRY_VERIFY(h.station.transmitModel().voxEnabled());
        QTRY_VERIFY(remoteMedia.micUplinkRunning());
        QTRY_VERIFY(h.station.remoteMicInUse());
        QCOMPARE(h.station.remoteVoxDevice(), h.windowKey->fingerprint());
        QTRY_VERIFY_WITH_TIMEOUT(daemonMedia.micReceiver()->stats().accepted >= 20, 5000);
        QVERIFY(!h.station.moxController()->isMox());

        // The Core's VOX detector hears the window's microphone.
        h.station.moxController()->onVoxActive(true);
        QTRY_VERIFY(h.station.moxController()->isMox());
        QCOMPARE(h.station.keyedBy().deviceId, h.windowKey->fingerprint());
        QCOMPARE(h.station.keyedBy().trigger, QByteArrayLiteral("vox"));
        QTRY_VERIFY(h.remote.isTransmitting());
        h.station.moxController()->onVoxActive(false);
        QTRY_VERIFY(!h.station.moxController()->isMox());

        // Disarmed from the window: the Core's VOX is off, nothing more goes.
        window.vox->click();
        QTRY_VERIFY(!h.station.transmitModel().voxEnabled());
        QTRY_VERIFY(!remoteMedia.micUplinkRunning());
        const quint64 stopped = remoteMedia.micPacketsSent();
        QTest::qWait(400);
        QCOMPARE(remoteMedia.micPacketsSent(), stopped);
        QVERIFY(!h.station.remoteMicInUse());
        QVERIFY(!h.remote.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // ---- TCI --------------------------------------------------------------

    // A program's trx through the window's TCI server keys the Core with
    // trigger tci (this window holding transmit), and its transmit audio
    // reaches the Core's transmit ring in place of the microphone.
    void aProgramThroughTheWindowsTciKeysTheCore()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        attachMicrophone(h, 0.0f);   // a silent microphone: only the program is heard
        RemoteMediaController remoteMedia(&h.client, &h.remote, nullptr);
        DaemonMediaController daemonMedia(&h.server, &h.station);
        TciServer tci(&h.remote);
        tci.setRemoteTransmit(remoteTransmitForwarder(h.client.remoteTransmit(), &remoteMedia));
        h.connectSession();
        QTRY_VERIFY_WITH_TIMEOUT(daemonMedia.micReceiver() != nullptr, 5000);
        QTRY_VERIFY(h.client.capabilities().txPermitted);

        // This window takes transmit with a press, and lets go.
        QVERIFY(pressMoxUntilKeyed(h));
        h.remote.setMoxFromButton(false);
        QTRY_VERIFY(!h.station.moxController()->isMox());
        QVERIFY(h.server.transmitHolder()->isHeldBy(h.windowKey->fingerprint()));

        QVERIFY(tci.start(0));
        QWebSocket app;
        QSignalSpy text(&app, &QWebSocket::textMessageReceived);
        app.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(tci.port())));
        QTRY_VERIFY_WITH_TIMEOUT(app.state() == QAbstractSocket::ConnectedState, 3000);
        const auto texts = [&text] {
            QStringList out;
            for (const auto& call : text) { out << call.at(0).toString(); }
            return out;
        };
        QTRY_VERIFY_WITH_TIMEOUT(texts().contains(QStringLiteral("ready;")), 3000);
        QVERIFY(texts().contains(QStringLiteral("receive_only:false;")));

        app.sendTextMessage(QStringLiteral("trx:0,true,tci;"));
        QTRY_VERIFY_WITH_TIMEOUT(h.station.moxController()->isMox(), 5000);
        QCOMPARE(h.station.keyedBy().trigger, QByteArrayLiteral("tci"));
        QCOMPARE(h.station.keyedBy().deviceId, h.windowKey->fingerprint());
        const QList<QJsonObject> keys = commandsOf(h.stationLink, QStringLiteral("tx.key"));
        QCOMPARE(argument(keys.last(), QStringLiteral("trigger")).toString(), QStringLiteral("tci"));
        QVERIFY(sentAsCopies(keys));
        QTRY_COMPARE_WITH_TIMEOUT(tci.activeTxClientCount(), 1, 3000);

        // The program's audio: a 0.4 tone at 48 kHz, stereo, 20 ms frames.
        RemoteMicFeed* feed = h.station.remoteMicFeed();
        QVERIFY(feed != nullptr && feed->inUse());
        for (int chunk = 0; chunk < 40; ++chunk) {
            std::vector<float> samples(960 * 2);
            for (int i = 0; i < 960; ++i) {
                const float v = 0.4f * static_cast<float>(std::sin(
                    2.0 * 3.14159265358979323846 * 1000.0 * (chunk * 960 + i) / 48000.0));
                samples[static_cast<size_t>(2 * i)] = v;
                samples[static_cast<size_t>(2 * i + 1)] = v;
            }
            app.sendBinaryMessage(TciBinaryFrame::buildStreamPayload(
                0, 48000, static_cast<int>(TciSampleType::Float32),
                static_cast<int>(samples.size()),
                static_cast<int>(TciStreamType::TxAudioStream), 2, samples.data()));
            QTest::qWait(20);
        }
        QTRY_VERIFY_WITH_TIMEOUT(feed->framesSinceInUse() >= 4 * RemoteMicConfig::kTargetDepthFrames,
                                 5000);
        // R-IOS-13 (2026-09-27): the buffer keeps everything that arrived
        // and plays it in order (it no longer drops the oldest past 120
        // ms), so the line's silence from before the program plays first;
        // the program follows within the 800 ms it lasts.
        std::vector<float> block(RemoteMicConfig::kPumpBlockFrames);
        double loudest = 0.0;
        double sum = 0.0;
        for (int b = 0; b < 600; ++b) {
            feed->pull(block.data(), RemoteMicConfig::kPumpBlockFrames);
            for (float v : block) { sum += double(v) * v; }
            if (b % 20 == 19) {
                loudest = std::max(loudest, std::sqrt(sum / (20.0 * block.size())));
                sum = 0.0;
            }
        }
        QVERIFY2(loudest > 0.1, qPrintable(QString::number(loudest)));   // the program, not silence

        app.sendTextMessage(QStringLiteral("trx:0,false;"));
        QTRY_VERIFY_WITH_TIMEOUT(!h.station.moxController()->isMox(), 5000);
        QVERIFY(!h.remote.moxController()->isMox());
        app.close();
        tci.stop();
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }
    // ---- The Core's transmit state (merge of Tasks 37 to 39) --------------

    // Now that the window declares remoteTx, the Core sends it txState: a
    // keyed window's transmit meters read the Core's forward power, SWR,
    // ALC and MIC through the same meter items a local window uses.
    void aKeyedWindowReadsTheCoresTransmitMeters()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        // The Core's meters, as its transmit lane would read them keyed.
        h.server.transmitState()->meterPump()->setSource([]() {
            TxMeterReadings r;
            r.forwardPowerWatts = 50.0;
            r.reflectedPowerWatts = 2.0;
            r.swr = 1.5;
            r.alcDb = -3.0;
            r.micLevelDb = -12.0;
            return r;
        });
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QCOMPARE(h.client.capabilities().txStateVersion, 2);   // fix wave I4
        QVERIFY(h.client.transmitTimeOutAvailable());
        TransmitState* state = h.client.transmitState();
        QVERIFY(state != nullptr);

        MeterWidget bars;
        bars.resize(200, 200);
        QHash<int, TextItem*> items;
        const QList<int> bindings{MeterBinding::TxPower, MeterBinding::TxReversePower,
                                  MeterBinding::TxSwr, MeterBinding::TxAlc, MeterBinding::TxMic};
        for (int i = 0; i < bindings.size(); ++i) {
            auto* item = new TextItem(&bars);
            item->setBindingId(bindings.at(i));
            item->setRect(0.0f, 0.2f * i, 1.0f, 0.2f);
            bars.addItem(item);
            items.insert(bindings.at(i), item);
        }
        MeterPoller poller;
        poller.addTarget(&bars);
        poller.setRadioStatus(&h.remote.radioStatus());
        poller.setRemoteRadioModel(&h.remote, []() { return true; });
        // As MainWindow::wireRemoteTransmitMeters words it.
        StationClient* client = &h.client;
        poller.setRemoteTransmitState(state, [client]() -> QString {
            if (!client->isHandshakeComplete()) {
                return QStringLiteral("Connect to the Core to see transmit meters here.");
            }
            if (client->capabilities().txStateVersion < 1) {
                return QStringLiteral("This Core does not send transmit meters. Update the "
                                      "Core to see them here.");
            }
            return {};
        });
        const auto tick = [&poller]() {
            QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        };
        tick();
        for (int binding : bindings) {
            QVERIFY2(bars.bindingUnavailableReason(binding).isEmpty(),
                     qPrintable(QString::number(binding)));
        }

        QVERIFY(pressMoxUntilKeyed(h));
        QTRY_VERIFY(state->keyed());
        QTRY_COMPARE(state->forwardPowerWatts(), 50.0);
        QTRY_COMPARE(state->alcDb(), -3.0);
        tick();
        QCOMPARE(items.value(MeterBinding::TxPower)->value(), 50.0);
        QCOMPARE(items.value(MeterBinding::TxReversePower)->value(), 2.0);
        // SWR from 50 W forward and 2 W reflected: rho 0.2, (1.2 / 0.8).
        QVERIFY2(qAbs(items.value(MeterBinding::TxSwr)->value() - 1.5) < 1e-9,
                 qPrintable(QString::number(items.value(MeterBinding::TxSwr)->value())));
        QCOMPARE(items.value(MeterBinding::TxAlc)->value(), -3.0);
        QCOMPARE(items.value(MeterBinding::TxMic)->value(), -12.0);
        QCOMPARE(h.remote.radioStatus().forwardPowerWatts(), 50.0);
        // The window's own MoxController never keyed: the readings are the
        // Core's.
        QVERIFY(!h.remote.moxController()->isMox());

        h.remote.setMoxFromButton(false);
        QTRY_VERIFY(!h.station.moxController()->isMox());
        QTRY_VERIFY(!state->keyed());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // The Core's transmit time-out stops the window's key (a computer: the
    // Core's own MOX time-out, switched on here at 30 s) and the window is
    // told why in the Core's words.
    void theCoresTimeOutStopsTheWindowsKeyAndSaysWhy()
    {
        AppSettings::instance().setValue(QStringLiteral("MoxTimeOutEnabled"), QStringLiteral("True"));
        AppSettings::instance().setValue(QStringLiteral("MoxTimeOutSeconds"), 30);
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        qint64 timeOutNow = 0;
        h.station.txTimeOutTimer()->setClock([&timeOutNow]() { return timeOutNow; });
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        TransmitState* state = h.client.transmitState();

        QVERIFY(pressMoxUntilKeyed(h));
        QTRY_COMPARE(state->timeOutRemainingSeconds(), 30);
        timeOutNow = 30'000;
        h.station.txTimeOutTimer()->tick();
        QTRY_VERIFY(!h.station.moxController()->isMox());
        const QString text =
            QStringLiteral("Transmit stopped after 0:30, the Core's transmit time-out.");
        QTRY_COMPARE(state->stopSerial(), quint32(1));
        QCOMPARE(state->stopReason(), QStringLiteral("timeOut"));
        QCOMPARE(state->stopText(), text);
        // The stop and the unkey are separate notify groups; they may come
        // in different flushes.
        QTRY_VERIFY(!state->keyed());
        // The window forgot its key: the next press is a new command.
        QTRY_VERIFY(!h.remote.isTransmitting());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
        AppSettings::instance().remove(QStringLiteral("MoxTimeOutEnabled"));
        AppSettings::instance().remove(QStringLiteral("MoxTimeOutSeconds"));
    }

    // The Core ends a key tuned out of the band, and the window that held it
    // says why, once.
    void aKeyTunedOutOfTheBandSaysWhy()
    {
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        const auto asBefore = qScopeGuard([] { UnbuiltFeatures::resetForTest(); });
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.station.installBandPlanMoxCheckForTest();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QSignalSpy refused(&h.remote, &RadioModel::remoteTransmitRefused);
        QVERIFY(pressMoxUntilKeyed(h));
        QTRY_VERIFY(h.remote.isTransmitting());
        refused.clear();
        h.station.txBoundSlice()->setFrequency(13500000.0);
        QTRY_VERIFY(!h.station.moxController()->isMox());
        QTRY_COMPARE(refused.count(), 1);
        const QString why = refused.first().first().toString();
        QVERIFY(!why.isEmpty());
        QCOMPARE(why, h.client.transmitState()->stopText());
        QTRY_VERIFY(!h.remote.isTransmitting());
        QCOMPARE(refused.count(), 1);
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Merge of the trunk into the transmit lane: the window-only transmit
    // controls reach the Core through the parity lane's settings path. On a
    // Core with remote transmit, from a permitted window, the TX applet's
    // RF Power (the drive) and Tune Power sliders change the Core's.
    void tunePowerAndDriveFromTheWindowReachTheCore()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QVERIFY(h.client.transmitSettingsAvailable(2));
        WindowControls window(h);
        window.follow(h.client);
        // As MainWindow's applyRemoteRoleGating does for these settings.
        window.applet.setTransmitSettingsPermitted(true, {});
        window.applet.setTransmitChainSettingsPermitted(true, {});
        // TUNE uses the Tune slider, chosen in Setup > Transmit > Power;
        // with the default Drive Slider source the Tune slider is grayed.
        h.station.transmitModel().setTuneDrivePowerSource(DrivePowerSource::TuneSlider);
        QTRY_COMPARE(h.remote.transmitModel().tuneDrivePowerSource(),
                     DrivePowerSource::TuneSlider);
        QSlider* drive = nullptr;
        QSlider* tune = nullptr;
        for (QSlider* slider : window.applet.findChildren<QSlider*>()) {
            if (slider->accessibleName() == QStringLiteral("RF power")) { drive = slider; }
            if (slider->accessibleName() == QStringLiteral("Tune power")) { tune = slider; }
        }
        QVERIFY(drive && tune);
        QVERIFY(drive->isEnabled());
        QTRY_VERIFY(tune->isEnabled());

        TransmitModel& core = h.station.transmitModel();
        const int driveWanted = core.power() == 37 ? 38 : 37;
        drive->setValue(driveWanted);
        QTRY_COMPARE(core.power(), driveWanted);

        const int tuneWanted = core.tunePowerForTxBand() == 23 ? 24 : 23;
        tune->setValue(tuneWanted);
        QTRY_COMPARE(core.tunePowerForTxBand(), tuneWanted);
        QTRY_COMPARE(h.remote.transmitModel().tunePowerForTxBand(), tuneWanted);
        // Nothing keyed.
        QVERIFY(!h.station.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Fix wave GUI-I6: the window's Tune Power slider does not snap back to
    // the Core's value while the operator holds it or while its own change
    // is on its way to the Core. Nothing keys.
    void tunePowerSliderHoldsWhileDraggedAndWhileItsChangeIsOnItsWay()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QVERIFY(h.client.transmitSettingsAvailable(2));
        WindowControls window(h);
        window.follow(h.client);
        window.applet.setTransmitSettingsPermitted(true, {});
        window.applet.setTransmitChainSettingsPermitted(true, {});
        // TUNE uses the Tune slider, chosen in Setup > Transmit > Power;
        // with the default Drive Slider source the Tune slider is grayed.
        h.station.transmitModel().setTuneDrivePowerSource(DrivePowerSource::TuneSlider);
        QTRY_COMPARE(h.remote.transmitModel().tuneDrivePowerSource(),
                     DrivePowerSource::TuneSlider);
        QSlider* tune = nullptr;
        for (QSlider* slider : window.applet.findChildren<QSlider*>()) {
            if (slider->accessibleName() == QStringLiteral("Tune power")) { tune = slider; }
        }
        QVERIFY(tune);
        QTRY_VERIFY(tune->isEnabled());
        TransmitModel& core = h.station.transmitModel();
        TransmitModel& mirror = h.remote.transmitModel();
        QVERIFY(core.setTunePowerForTxBand(20));
        QTRY_COMPARE(mirror.tunePowerForTxBand(), 20);
        QTRY_COMPARE(tune->value(), 20);

        // The operator drags to 40; meanwhile the Core's value moves to 30.
        tune->setSliderDown(true);
        tune->setValue(40);
        QVERIFY(core.setTunePowerForTxBand(30));
        QTRY_COMPARE(mirror.tunePowerForTxBand(), 30);
        QCOMPARE(tune->value(), 40);

        // Released: the change goes, and is on its way until answered.
        QList<int> shown;
        connect(tune, &QSlider::valueChanged, this, [&shown](int v) { shown.append(v); });
        tune->setSliderDown(false);
        QVERIFY(mirror.tunePowerForTxBandWriteInFlight());
        QTRY_COMPARE(core.tunePowerForTxBand(), 40);
        QTRY_COMPARE(mirror.tunePowerForTxBand(), 40);
        QTRY_VERIFY(!mirror.tunePowerForTxBandWriteInFlight());
        QCOMPARE(tune->value(), 40);
        QVERIFY2(!shown.contains(30), qPrintable(QStringLiteral("shown %1").arg(shown.size())));
        QVERIFY(!h.station.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Fix round 1 (minor 2): the slider does not depend on the Core's
    // answer arriving before its next value. A value that arrives while the
    // change is on its way (the Core's own later change, or its clamp) shows
    // once the change is answered. Nothing keys.
    void tunePowerSliderShowsTheCoresValueWhenItsChangeIsAnswered()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        WindowControls window(h);
        window.follow(h.client);
        window.applet.setTransmitSettingsPermitted(true, {});
        window.applet.setTransmitChainSettingsPermitted(true, {});
        // TUNE uses the Tune slider, chosen in Setup > Transmit > Power;
        // with the default Drive Slider source the Tune slider is grayed.
        h.station.transmitModel().setTuneDrivePowerSource(DrivePowerSource::TuneSlider);
        QTRY_COMPARE(h.remote.transmitModel().tuneDrivePowerSource(),
                     DrivePowerSource::TuneSlider);
        QSlider* tune = nullptr;
        for (QSlider* slider : window.applet.findChildren<QSlider*>()) {
            if (slider->accessibleName() == QStringLiteral("Tune power")) { tune = slider; }
        }
        QVERIFY(tune);
        QTRY_VERIFY(tune->isEnabled());
        TransmitModel& core = h.station.transmitModel();
        TransmitModel& mirror = h.remote.transmitModel();
        QVERIFY(core.setTunePowerForTxBand(20));
        QTRY_COMPARE(tune->value(), 20);

        // The window's change is on its way, and the Core's value (45)
        // arrives before its answer.
        mirror.setTunePowerForTxBandWriteInFlight(true);
        QVERIFY(core.setTunePowerForTxBand(45));
        QTRY_COMPARE(mirror.tunePowerForTxBand(), 45);
        QCOMPARE(tune->value(), 20);
        // The answer: the slider shows the Core's value.
        mirror.setTunePowerForTxBandWriteInFlight(false);
        QCOMPARE(tune->value(), 45);
        QVERIFY(!h.station.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Fix wave I4: the window says who holds transmit on the Core, from
    // txState's holder: this window, the radio, another device, away, and
    // changing hands.
    void theWindowSaysWhoHoldsTransmit()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();   // fix wave C1: no media here
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QCOMPARE(h.client.capabilities().txStateVersion, 2);
        WindowControls window(h);
        const auto show = [&h, &window] {
            window.applet.setTransmitHolderText(h.client.transmitHolderText());
            return window.applet.transmitHolderText();
        };
        // 2026-10-12: nobody holds transmit yet, and the window says how
        // it is taken (a program's key is refused until it is).
        QTRY_VERIFY(h.client.transmitTakeAvailable());
        QCOMPARE(show(), QStringLiteral("No device has transmit. MOX and TUNE take it here. A "
                                        "program needs Take transmit first."));
        // This window keys: it holds transmit.
        QVERIFY(pressMoxUntilKeyed(h));
        QTRY_COMPARE(show(), QStringLiteral("This computer holds transmit."));
        h.remote.setMoxFromButton(false);
        QTRY_VERIFY(!h.station.moxController()->isMox());
        QCOMPARE(show(), QStringLiteral("This computer holds transmit."));
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    void theWindowSaysTheRadioHoldsTransmit()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        h.station.moxController()->onMicPttFromRadio(true);
        QTRY_VERIFY(h.station.moxController()->isMox());
        QTRY_COMPARE(h.client.transmitHolderText(),
                     QStringLiteral("The radio has the transmitter. Take it from this window to "
                                    "transmit."));
        h.station.moxController()->onMicPttFromRadio(false);
        QTRY_VERIFY(!h.station.moxController()->isMox());
        // Task 77 (ruling 8.1): the radio keeps transmit after its press.
        QTest::qWait(100);
        QCOMPARE(h.client.transmitHolderText(),
                 QStringLiteral("The radio has the transmitter. Take it from this window to "
                                    "transmit."));
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // The words for another device, away, and a transfer, from the values a
    // Core sends.
    void theHolderWordsForAnotherDeviceAwayAndChangingHands()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.connectSession();
        QTRY_VERIFY(h.client.isHandshakeComplete());
        TransmitState* tx = h.client.transmitState();
        QVERIFY(tx != nullptr);
        // As the Core would send them (no later delta arrives in between).
        tx->applyStationValue("holderDeviceId", QStringLiteral("another"));
        tx->applyStationValue("holderName", QStringLiteral("Grant's iPhone"));
        // Task 78: a window that shares the Core as a device (signed in
        // with its own key) can take transmit, and says how.
        QTRY_VERIFY(h.client.transmitTakeAvailable());
        QCOMPARE(h.client.transmitHolderText(),
                 QStringLiteral("Grant's iPhone holds transmit. Take transmit to use MOX and "
                                "TUNE here."));
        tx->applyStationValue("holderAway", true);
        QCOMPARE(h.client.transmitHolderText(),
                 QStringLiteral("Grant's iPhone holds transmit and is away. Take transmit to use "
                                "MOX and TUNE here."));
        tx->applyStationValue("holderTransferring", true);
        QCOMPARE(h.client.transmitHolderText(), QStringLiteral("Transmit is changing hands."));
        // Fix wave 2: a transfer that ended with MOX still on leaves nobody
        // holding and every key refused with the Core's words.
        tx->applyStationValue("holderDeviceId", QString());
        QCOMPARE(h.client.transmitHolderText(),
                 QStringLiteral("The radio did not confirm it stopped transmitting."));
        // The device's name is the operator's own word, set aside here.
        for (const QString& text : {QStringLiteral("Another device holds transmit and is away. MOX "
                                                   "and TUNE here wait until it lets go."),
                                    QStringLiteral("Another device holds transmit and is away. Take "
                                                   "transmit to use MOX and TUNE here."),
                                    QStringLiteral("Transmit is changing hands."),
                                    QStringLiteral("The radio did not confirm it stopped transmitting."),
                                    QStringLiteral("This computer holds transmit.")}) {
            QVERIFY2(OperatorWording::isPlain(text), qPrintable(text));
        }
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // ---- CW transmit (R-CW-48, R-CW-49) -----------------------------------

    // The window's CWX applet sends, stops and keys through the Core's CWX
    // sender (cw.send, cw.stop, cw.key, three copies each), for the window
    // that holds transmit; a window that does not is told, in the Core's
    // words, to take it. The window's own sender never runs.
    void theWindowsCwxSendsThroughTheCoresSender()
    {
        Test::QuietRadioConnection conn;
        Test::RemoteAudioSessionHarness h;
        const auto detach = qScopeGuard([&h] {
            if (CwxSender* cwx = h.station.cwxSender()) {
                cwx->stop();
            }
            h.station.injectConnectionForTest(nullptr);
        });
        h.pairWindow = true;
        h.makeTransmitReady();
        h.station.injectConnectionForTest(&conn);
        h.station.wireCwKeyerConnectionForTest();
        h.station.transmitModel().setCwBreakInMode(static_cast<int>(CwBreakInMode::Semi));
        h.station.transmitModel().setCwxSpeed(CwxSender::kMinWpm);
        h.station.sliceById(h.sliceA)->setDspMode(DSPMode::CWU);
        h.station.sliceById(h.sliceA)->setFrequency(14050000.0);
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QTRY_VERIFY(h.client.remoteCwAvailable());
        QCOMPARE(h.client.capabilities().remoteCwVersion, 3);
        const QByteArray device = h.windowKey->fingerprint();
        CwxSender* const coreCwx = h.station.cwxSender();
        QVERIFY(coreCwx != nullptr);

        CwxApplet applet(&h.remote);
        applet.setRemoteSender(CwxApplet::remoteSenderFor(
            [&h]() { return h.client.remoteTransmit(); },
            QStringLiteral("Sending CW from a remote window needs a newer Core.")));
        connect(h.client.remoteTransmit(), &RemoteTransmitClient::cwRefused, &applet,
                &CwxApplet::showRefusal);
        applet.resize(320, 480);
        applet.show();
        QVERIFY(QTest::qWaitForWindowExposed(&applet));
        auto* const text = applet.findChild<QTextEdit*>(QStringLiteral("cwxText"));
        auto* const send = applet.findChild<QPushButton*>(QStringLiteral("cwxSend"));
        auto* const stop = applet.findChild<QPushButton*>(QStringLiteral("cwxStop"));
        auto* const key = applet.findChild<QPushButton*>(QStringLiteral("cwxKey"));
        QVERIFY(text && send && stop && key);

        // Not holding transmit: the Core asks for a take.
        text->setPlainText(QStringLiteral("CQ"));
        send->click();
        QTRY_COMPARE(applet.lastRefusalForTest(), TxRefusals::notHolder().text);
        QVERIFY(!coreCwx->isSending());

        QVERIFY(h.client.requestTakeTransmit(false, 0, false) != 0);
        QTRY_VERIFY(h.server.transmitHolder()->isHeldBy(device));
        send->click();
        QTRY_VERIFY(coreCwx->isSending() || coreCwx->queuedCharacters() > 0);
        QCOMPARE(h.station.cwxSendingFor(), device);
        const QList<QJsonObject> sends = commandsOf(h.stationLink, QStringLiteral("cw.send"));
        QCOMPARE(sends.size(), 2 * RemoteTransmitClient::kCopies);
        QVERIFY(sentAsCopies(sends));
        QCOMPARE(argument(sends.last(), QStringLiteral("text")).toString(), QStringLiteral("CQ"));

        stop->click();
        QTRY_VERIFY(!coreCwx->isSending());
        QCOMPARE(coreCwx->queuedCharacters(), 0);
        QVERIFY(sentAsCopies(commandsOf(h.stationLink, QStringLiteral("cw.stop"))));

        // The Key: down while it is held, up at its release.
        QTest::mousePress(key, Qt::LeftButton, {}, key->rect().center());
        QTRY_VERIFY(coreCwx->isKeyHeld());
        QVERIFY(key->isChecked());
        QTest::mouseRelease(key, Qt::LeftButton, {}, key->rect().center());
        QTRY_VERIFY(!coreCwx->isKeyHeld());
        QVERIFY(!key->isChecked());
        const QList<QJsonObject> keys = commandsOf(h.stationLink, QStringLiteral("cw.key"));
        QCOMPARE(keys.size(), 2 * RemoteTransmitClient::kCopies);
        QVERIFY(sentAsCopies(keys));
        QVERIFY(argument(keys.first(), QStringLiteral("down")).toBool());
        QVERIFY(!argument(keys.last(), QStringLiteral("down")).toBool());

        // The window's own CWX sender never ran.
        if (CwxSender* const local = h.remote.cwxSender()) {
            QVERIFY(!local->isSending());
            QVERIFY(!local->isKeyHeld());
        }
        QVERIFY(!h.remote.moxController()->isMox());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // A Core without remoteCwVersion takes no CW from the window: nothing
    // goes, and the applet says the Core needs updating.
    void aCoreWithoutRemoteCwSendsNothing()
    {
        Test::RemoteAudioSessionHarness h;
        h.hideRemoteCw = true;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QVERIFY(h.client.remoteTransmitAvailable());
        QVERIFY(!h.client.remoteCwAvailable());
        const QString newer = QStringLiteral("Sending CW from a remote window needs a newer Core.");
        CwxApplet applet(&h.remote);
        applet.setRemoteSender(
            CwxApplet::remoteSenderFor([&h]() { return h.client.remoteTransmit(); }, newer));
        auto* const text = applet.findChild<QTextEdit*>(QStringLiteral("cwxText"));
        auto* const send = applet.findChild<QPushButton*>(QStringLiteral("cwxSend"));
        QVERIFY(text && send);
        text->setPlainText(QStringLiteral("CQ"));
        send->click();
        QCOMPARE(applet.lastRefusalForTest(), newer);
        QVERIFY(OperatorWording::isPlain(newer));
        QTest::qWait(100);
        QVERIFY(commandsOf(h.stationLink, QStringLiteral("cw.send")).isEmpty());
        QVERIFY(commandsOf(h.stationLink, QStringLiteral("cw.stop")).isEmpty());
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Every CW setting (transmitSettingsVersion 16) round-trips through the
    // mirror: the window's change reaches the Core, and the Core's reaches
    // the window. The Core here has no radio connection, so a serial port
    // name opens nothing.
    void everyCwSettingRoundTripsThroughTheMirror()
    {
        Test::RemoteAudioSessionHarness h;
        h.connectSession();
        QTRY_VERIFY(h.client.isHandshakeComplete());
        QVERIFY(h.client.transmitSettingsAvailable(kTransmitSettingsCwVersion));
        // F2: break-in's next value is QSK, which the Core takes only from
        // a radio that offers it (a Saturn on the newer protocol).
        {
            RadioInfo info;
            info.protocol = ProtocolVersion::Protocol2;
            info.boardType = HPSDRHW::Saturn;
            info.firmwareVersion = 10;
            h.station.setLastRadioInfoForTest(info);
            h.station.cwKeyerController()->reevaluate();
            QVERIFY2(h.station.transmitModel().cwQskUnavailableReason().isEmpty(),
                     qPrintable(h.station.transmitModel().cwQskUnavailableReason()));
        }
        // F5: the Core takes only its own serial ports from a window; the
        // names written below are the test Core's.
        setCwSerialPortNamesForTest(QStringList{QStringLiteral("CQ"), QStringLiteral("CQCQ")});
        const auto restorePorts = qScopeGuard([] { setCwSerialPortNamesForTest(std::nullopt); });
        const QStringList names{
            QStringLiteral("cwKeyerSpeed"), QStringLiteral("cwKeyerMode"),
            QStringLiteral("cwKeyerWeight"), QStringLiteral("cwReversePaddles"),
            QStringLiteral("cwStrictSpacing"), QStringLiteral("cwBreakInMode"),
            QStringLiteral("cwBreakInDelayMs"), QStringLiteral("cwKeyDownDelayMs"),
            QStringLiteral("cwKeyUpDelayMs"), QStringLiteral("cwSidetone"),
            QStringLiteral("cwRadioSidetone"), QStringLiteral("cwComputerSidetone"),
            QStringLiteral("cwAutoModeSwitch"), QStringLiteral("cwAutoModeReturn"),
            QStringLiteral("cwAutoModeReturnMs"), QStringLiteral("cwSerialPort"),
            QStringLiteral("cwSerialPaddles"), QStringLiteral("cwSerialKeyLine"),
            QStringLiteral("cwSerialPttLine"), QStringLiteral("cwxSpeed"),
            QStringLiteral("cwxRepeat"), QStringLiteral("cwxRepeatDelayS"),
            QStringLiteral("cwxMemory1"), QStringLiteral("cwxMemory2"),
            QStringLiteral("cwxMemory3"), QStringLiteral("cwxMemory4"),
            QStringLiteral("cwxMemory5"), QStringLiteral("cwxMemory6"),
            QStringLiteral("cwxMemory7"), QStringLiteral("cwxMemory8")};
        QCOMPARE(names.size(), 30);
        TransmitModel& window = h.remote.transmitModel();
        TransmitModel& core = h.station.transmitModel();
        const QMetaObject* meta = window.metaObject();
        // A different value the setter keeps: the next integer (or the one
        // before, or 10 away), the other boolean, other text.
        const auto changed = [](TransmitModel& model, const QMetaProperty& property) {
            const QVariant before = property.read(&model);
            if (before.typeId() == QMetaType::Bool) {
                property.write(&model, !before.toBool());
            } else if (before.typeId() == QMetaType::QString) {
                property.write(&model, before.toString() + QStringLiteral("CQ"));
            } else {
                // cwAutoModeReturnMs rounds to 10 ms, so a step of 10 too.
                for (const int step : {1, -1, 10, -10}) {
                    property.write(&model, before.toInt() + step);
                    if (property.read(&model) != before) {
                        break;
                    }
                }
            }
            return property.read(&model);
        };
        for (const QString& name : names) {
            const int index = meta->indexOfProperty(name.toLatin1().constData());
            QVERIFY2(index >= 0, qPrintable(name));
            const QMetaProperty property = meta->property(index);
            const QVariant before = property.read(&window);
            const QVariant wanted = changed(window, property);
            QVERIFY2(wanted != before, qPrintable(name));
            QTRY_VERIFY2(property.read(&core) == wanted, qPrintable(name));
            const QVariant back = changed(core, property);
            QTRY_VERIFY2(property.read(&window) == back, qPrintable(name));
        }
        h.client.disconnectFromStation(QStringLiteral("test complete"));
    }
};

int main(int argc, char* argv[])
{
    if (argc > 2 && std::strcmp(argv[1], "--fake-capture-child") == 0) {
        return NereusSDR::Test::runFakeCaptureChild(QString::fromLocal8Bit(argv[2]));
    }
    QApplication app(argc, argv);
    TestRemoteWindowTransmit test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_remote_window_transmit.moc"
