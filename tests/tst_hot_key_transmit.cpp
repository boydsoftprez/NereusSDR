// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-11-05 - J.J. Boyd (KG4VCF), hot keys plan Task 4.
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-07 - J.J. Boyd (KG4VCF), hot keys: VOX on or off (vox.toggle).
//                AI-assisted implementation via Anthropic Claude Code.
//   2026-11-15 - J.J. Boyd (KG4VCF), hosted Linux CI: the test runs as four
//                ctest entries (main() deals the functions), each case still
//                on its own window. AI-assisted via Anthropic Claude Code.
//   2026-12-28 - J.J. Boyd (KG4VCF): three more entries, for the rows of the
//                calibration cases. AI-assisted via Anthropic Claude Code.
// no-port-check: NereusSDR-original test.
// What keys the radio from a hot key: hold to talk, MOX, TUNE and two-tone on
// real local, hosting and remote windows. Nothing here keys a real radio.
#include <QtTest/QtTest>

#include <QApplication>
#include <QDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSslSocket>
#include <QTemporaryDir>
#include <QThread>

#include <memory>
#include <optional>

#include "TestFunctionGroups.h"
#include "FakePaGainCalibrationHost.h"
#include "UnusedLoopbackPort.h"
#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/PaGainCalibrationService.h"
#include "core/PaGainCalibrationStatus.h"
#include "core/PaProfileManager.h"
#include "core/RadioConnection.h"
#include "core/SliceOwnership.h"
#include "core/TwoToneController.h"
#include "core/TxChannel.h"
#include "core/safety/TransmitHolder.h"
#include "core/safety/TxRefusal.h"
#include "core/session/DeviceSessionRegistry.h"
#include "core/session/RemoteTransmitClient.h"
#include "core/session/SliceAccessController.h"
#include "core/session/SliceAccessMirror.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "fakes/RemoteAudioSessionHarness.h"
#include "fakes/RemoteWindowHarness.h"
#include "gui/DesktopStationController.h"
#include "gui/MainWindow.h"
#include "gui/applets/TxApplet.h"
#include "gui/containers/ContainerWidget.h"
#include "core/HeldLoopWatch.h"
#include "gui/hotkeys/HotKeyStateFeed.h"
#include "gui/hotkeys/HotKeyDispatcher.h"
#include "gui/hotkeys/MainWindowHotKeyTargets.h"
#include "gui/hotkeys/TransmitButtonGuard.h"
#include "gui/hotkeys/devices/AndromedaPanel.h"
#include "gui/multidevice/TakeTransmitDialog.h"
#include "gui/widgets/StatusToast.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

using namespace NereusSDR;
using NereusSDR::Test::RemoteWindowHarness;

namespace {

const HotKeySource kKeyboard{HotKeySourceKind::Keyboard, QString()};
const QString kHold = QStringLiteral("tx.hold");
const QString kMox = QStringLiteral("tx.mox");
const QString kTune = QStringLiteral("tx.tune");
const QString kTwoTone = QStringLiteral("tx.twotone");
const QString kVox = QStringLiteral("vox.toggle");
const QByteArray kPhoneDevice = QByteArrayLiteral("token:phone");

class ToneRecordingTxChannel : public TxChannel {
public:
    ToneRecordingTxChannel() : TxChannel(1) {}
    void setTxPostGenMode(int) override {}
    void setTxPostGenTTFreq1(double) override {}
    void setTxPostGenTTFreq2(double) override {}
    void setTxPostGenTTMag1(double) override {}
    void setTxPostGenTTMag2(double) override {}
    void setTxPostGenTTPulseToneFreq1(double) override {}
    void setTxPostGenTTPulseToneFreq2(double) override {}
    void setTxPostGenTTPulseMag1(double) override {}
    void setTxPostGenTTPulseMag2(double) override {}
    void setTxPostGenTTPulseFreq(int) override {}
    void setTxPostGenTTPulseDutyCycle(double) override {}
    void setTxPostGenTTPulseTransition(double) override {}
    void setTxPostGenTTPulseIQOut(bool) override {}
    void setTxPostGenRun(bool) override {}
};

// A connection that counts what would key the radio.
class CountingConnection : public RadioConnection {
    Q_OBJECT
public:
    explicit CountingConnection(QObject* parent = nullptr)
        : RadioConnection(parent)
    {
        setState(ConnectionState::Connected);
    }

    void init() override {}
    void connectToRadio(const NereusSDR::RadioInfo&) override {}
    void disconnect() override {}
    void setReceiverFrequency(int, quint64) override {}
    void setTxFrequency(quint64) override {}
    void setActiveReceiverCount(int) override {}
    void setSampleRate(int) override {}
    void setAttenuator(int) override {}
    void setPreamp(bool) override {}
    void setTxDrive(int) override {}
    void sendTxIq(const float*, int) override {}
    void setWatchdogEnabled(bool) override {}
    void setAntennaRouting(AntennaRouting) override {}
    void setMox(bool on) override { moxCalls.append(on); }
    void setTrxRelay(bool) override {}
    void setMicBoost(bool) override {}
    void setLineIn(bool) override {}
    void setMicTipRing(bool) override {}
    void setMicBias(bool) override {}
    void setLineInGain(int) override {}
    void setUserDigOut(quint8) override {}
    void setPuresignalRun(bool) override {}
    void setMicPTTDisabled(bool) override {}
    void setMicXlr(bool) override {}

    QList<bool> moxCalls;
};

void pump(int passes = 6)
{
    for (int i = 0; i < passes; ++i) {
        QCoreApplication::processEvents();
    }
}

bool toastShown(MainWindow& window, const QString& message)
{
    for (StatusToast* toast : window.findChildren<StatusToast*>()) {
        if (toast->message() == message) {
            return true;
        }
    }
    return false;
}

// One real local window on a Saturn, connected, no MOX delays.
struct LocalWindow {
    MainWindow window{RemoteStationOptions{}, nullptr, MainWindow::ConnectionStartup::Deferred};
    RadioModel* model{window.radioModel()};
    MoxController* mox{model->moxController()};
    HotKeyDispatcher* keys{window.hotKeyDispatcher()};
    MainWindowHotKeyTargets targets{&window};
    ToneRecordingTxChannel tone;
    SliceModel* slice{nullptr};

    LocalWindow()
    {
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model->transmitModel().setMicSourceLocked(false);
        model->transmitModel().setMicSource(MicSource::Radio);
        slice = model->sliceById(model->addSlice(QStringLiteral("pan-0")));
        slice->setDspMode(DSPMode::USB);
        slice->setFrequency(14'200'000.0);
        TwoToneController* const twoTone = model->twoToneController();
        twoTone->setTxChannel(&tone);
        twoTone->setSliceModel(slice);
        twoTone->setSettleDelaysMs(0, 0);
        twoTone->setPowerOn(true);
    }

    ~LocalWindow()
    {
        model->twoToneController()->setTxChannel(nullptr);
    }

    void press(const QString& id) { keys->press(id, kKeyboard); }
    void release(const QString& id) { keys->release(id, kKeyboard); }
};

// One real hosting window with a hosted Core.
struct HostingWindow {
    QTemporaryDir directory;
    AppSettings settings{directory.filePath(QStringLiteral("station.settings"))};
    MainWindow window{RemoteStationOptions{}, nullptr, MainWindow::ConnectionStartup::Deferred};
    RadioModel* model{window.radioModel()};
    MoxController* mox{model->moxController()};
    HotKeyDispatcher* keys{window.hotKeyDispatcher()};
    MainWindowHotKeyTargets targets{&window};
    std::unique_ptr<DesktopStationController> controller;
    QObject phoneSession;

    bool start()
    {
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model->transmitModel().setMicSourceLocked(false);
        model->transmitModel().setMicSource(MicSource::Radio);
        SliceModel* const slice = model->sliceById(model->addSlice(QStringLiteral("pan-0")));
        slice->setDspMode(DSPMode::USB);
        slice->setFrequency(14'200'000.0);
        StationHostOptions options;
        options.settings = &settings;
        options.securityDirectory = directory.path();
        options.hostingDevice = StationHostOptions::HostingDevice{
            QStringLiteral("Shack Mac mini"), QStringLiteral("Shack")};
        options.remoteBind = QStringLiteral("127.0.0.1");
        options.statusPage = false;
        options.remotePort = unusedLoopbackPort();
        controller = std::make_unique<DesktopStationController>(model, options);
        window.setDesktopStationController(controller.get());
        return controller->start(true);
    }

    // The phone holds transmit, unkeyed.
    bool phoneHolds()
    {
        DeviceSessionRegistry::Entry peer;
        peer.deviceId = kPhoneDevice;
        peer.kind = DeviceSessionRegistry::Kind::Token;
        peer.name = QStringLiteral("Phone");
        peer.shortName = QStringLiteral("Phone");
        peer.deviceKind = QStringLiteral("phone");
        if (controller->server()->deviceSessions()->admit(peer, &phoneSession).admission
            != DeviceSessionRegistry::Admission::Admitted) {
            return false;
        }
        TransmitHolder::KeyRequest key;
        key.deviceId = peer.deviceId;
        return controller->server()->transmitHolder()->askKey(key).verdict == KeyingVerdict::Admit;
    }

    ~HostingWindow()
    {
        if (controller) {
            controller->stop();
        }
    }
};

// As tst_remote_window_slice_a_close: the window shares slices and controls
// each slice the Core has.
bool connectSharing(RemoteWindowHarness& h)
{
    h.startStartupConnection();
    StationClient* const client = h.client();
    if (client == nullptr
        || !QTest::qWaitFor([client] { return client->stationLinkReady(); }, 10000)
        || !client->remoteSliceAccessAvailable()) {
        return false;
    }
    return QTest::qWaitFor([&h, client] {
        const QList<int> live = h.station().sliceOwnership()->liveSlices();
        for (const int id : live) {
            const auto entry = client->sliceAccess()->entry(id);
            if (!entry || entry->controllerDeviceId != QStringLiteral("token:1")) {
                return false;
            }
        }
        return !live.isEmpty();
    }, 10000);
}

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

struct WaitingTake {
    explicit WaitingTake(TransmitHolder* transmitHolder)
        : holder(transmitHolder)
        , saved(transmitHolder->hooks())
    {
        TransmitHolder::Hooks forced = saved;
        forced.moxOn = [this]() { return moxReadsOn; };
        forced.schedule = [this](int, std::function<void()> fire) { endOfWait = std::move(fire); };
        holder->setHooks(forced);
    }
    ~WaitingTake() { holder->setHooks(saved); }
    // The wait ends with MOX reading off, so a take still current is granted.
    void finish()
    {
        moxReadsOn = false;
        holder->setHooks(saved);
        if (endOfWait) {
            endOfWait();
        }
        holder->onMoxReading(false);
    }
    TransmitHolder* holder;
    TransmitHolder::Hooks saved;
    bool moxReadsOn{true};
    std::function<void()> endOfWait;
};

// A press made in a hold-up of 300 ms never keys, but it ends a PA gain
// calibration as a press made now does, keyed or at a question.
struct CalibrationPress {
    QString id;
    bool keyed;
    bool late;
    QString tag() const
    {
        return QStringLiteral("%1, %2, %3").arg(id, keyed ? QStringLiteral("keyed")
                                                         : QStringLiteral("at a question"),
                                                late ? QStringLiteral("late")
                                                     : QStringLiteral("at once"));
    }
};

// The rows, for the _data functions and for main(), which deals them out.
QList<CalibrationPress> calibrationPresses()
{
    QList<CalibrationPress> rows;
    for (const QString& id : {kMox, kTune, kTwoTone, kHold, QStringLiteral("panel MOX"),
                              QStringLiteral("panel TUNE")}) {
        for (const bool keyed : {true, false}) {
            for (const bool late : {true, false}) {
                rows.append({id, keyed, late});
            }
        }
    }
    return rows;
}

// An old click on a transmit button. The rows, for the _data function and for
// main(), which deals them out.
struct OldClick {
    QString id;
    QString how;
    QString tag() const { return id + QStringLiteral(", ") + how; }
};

QList<OldClick> oldClicks()
{
    QList<OldClick> rows;
    for (const QString& id : {kMox, kTune, kTwoTone}) {
        for (const char* const how : {"click", "double click", "Space", "let go late", "Space let go late"}) {
            rows.append({id, QString::fromLatin1(how)});
        }
    }
    return rows;
}

// A remote window's: no panel, and every press late.
QList<CalibrationPress> calibrationPressesOnTheCore()
{
    QList<CalibrationPress> rows;
    for (const QString& id : {kMox, kTune, kTwoTone, kHold}) {
        for (const bool keyed : {true, false}) {
            rows.append({id, keyed, true});
        }
    }
    return rows;
}

void addRows(const QList<CalibrationPress>& rows)
{
    QTest::addColumn<QString>("id");
    QTest::addColumn<bool>("keyed");
    QTest::addColumn<bool>("late");
    for (const CalibrationPress& row : rows) {
        QTest::newRow(qPrintable(row.tag())) << row.id << row.keyed << row.late;
    }
}

} // namespace

class TestHotKeyTransmit final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
        QVERIFY(RemoteWindowHarness::useIsolatedProfile(QStringLiteral("hot-key-transmit")));
        qRegisterMetaType<NereusSDR::TxRefusal>();
    }

    void init()
    {
        QVERIFY(RemoteWindowHarness::clearIsolatedProfile());
    }

    void cleanupTestCase()
    {
        QVERIFY(RemoteWindowHarness::removeIsolatedProfile());
    }

    // ---- Local: the buttons' own toggles ----

    void localMoxIsAManualKeyAndASecondPressUnkeys()
    {
        LocalWindow w;
        QVERIFY(!w.targets.transmitting());
        w.press(kMox);
        QVERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());
        QVERIFY(w.targets.transmitting());

        // It stays on with no release call and through the failsafe.
        w.release(kMox);
        w.keys->releaseAll(kKeyboard);
        QVERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());

        w.press(kMox);
        QVERIFY(!w.mox->isMox());
        QVERIFY(!w.mox->isManualKey());
        QVERIFY(!w.targets.transmitting());
    }

    void localTuneIsTheButtonsToggle()
    {
        LocalWindow w;
        w.press(kTune);
        QTRY_VERIFY(w.model->isTune());
        QVERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());
        QVERIFY(w.targets.transmitting());
        QVERIFY(w.targets.tuneOrTwoToneOn());

        w.release(kTune);
        w.keys->releaseAll(kKeyboard);
        QVERIFY(w.model->isTune());
        QVERIFY(w.mox->isMox());

        w.press(kTune);
        QTRY_VERIFY(!w.model->isTune());
        QTRY_VERIFY(!w.mox->isMox());
        QVERIFY(!w.targets.tuneOrTwoToneOn());
    }

    // Presses made while the window was held up. A toggle turns off, never
    // on; the front panel's MOX, which has no release, is one too.
    void localOldPressesOnlyTurnOff_data()
    {
        QTest::addColumn<QString>("id");
        QTest::newRow("MOX") << kMox;
        QTest::newRow("TUNE") << kTune;
        QTest::newRow("two-tone") << kTwoTone;
        QTest::newRow("VOX") << kVox;
        QTest::newRow("front panel MOX") << QString();
    }
    void localOldPressesOnlyTurnOff()
    {
        QFETCH(QString, id);
        LocalWindow w;
        bool old = false;
        w.keys->setOldPressCheck([&old] { return old; });
        auto* const panel = w.window.findChild<AndromedaPanel*>();
        QVERIFY(panel);
        const auto press = [&] {
            if (id.isEmpty()) {
                panel->control(2, 47, 1);
                panel->control(2, 47, 0);
            } else {
                w.press(id);
            }
        };
        const auto on = [&] {
            return id == kVox ? w.model->transmitModel().voxEnabled()
                 : id == kTune ? w.model->isTune()
                 : id == kTwoTone ? w.model->twoToneController()->isActive() : w.mox->isMox();
        };
        old = true;
        press();
        old = false;
        w.keys->onOldHoldTimer();
        pump();
        QVERIFY(!on());
        QVERIFY(!w.mox->isMox());

        press();
        QTRY_VERIFY(on());
        old = true;
        press();
        QTRY_VERIFY(!on());
        press();
        old = false;
        w.keys->onOldHoldTimer();
        pump();
        QVERIFY(!on());
        QTRY_VERIFY(!w.mox->isMox());
    }

    // A click, Space or Enter on the window's own buttons waits in the loop as
    // a hot key does, and follows the same rule.
    void localOldClicksOnlyTurnOff_data()
    {
        QTest::addColumn<QString>("id");
        QTest::addColumn<QString>("how");
        for (const OldClick& click : oldClicks()) {
            QTest::newRow(qPrintable(click.tag())) << click.id << click.how;
        }
    }
    void localOldClicksOnlyTurnOff()
    {
        QFETCH(QString, id);
        QFETCH(QString, how);
        LocalWindow w;
        bool old = false;
        w.keys->setOldPressCheck([&old] { return old; });
        auto* const applet = w.window.findChild<TxApplet*>();
        QVERIFY(applet);
        QPushButton* const button = id == kMox ? applet->moxButton()
            : id == kTune ? applet->tuneButton() : applet->twoToneButton();
        QVERIFY(button);
        button->setEnabled(true);
        const auto on = [&] {
            return id == kTune ? w.model->isTune()
                 : id == kTwoTone ? w.model->twoToneController()->isActive() : w.mox->isMox();
        };
        const auto lateClick = [&] {
            const bool byKey = how.startsWith(QLatin1String("Space"));
            old = !how.endsWith(QLatin1String("let go late"));
            if (byKey) { QTest::keyPress(button, Qt::Key_Space); }
            else if (how == QLatin1String("double click")) { QTest::mouseDClick(button, Qt::LeftButton); }
            else { QTest::mousePress(button, Qt::LeftButton); }
            old = true;
            if (byKey) { QTest::keyRelease(button, Qt::Key_Space); }
            else { QTest::mouseRelease(button, Qt::LeftButton); }
            old = false;
            pump();
        };
        lateClick();
        QVERIFY(!on());
        QVERIFY(!w.mox->isMox());
        QVERIFY(!button->isChecked());
        QVERIFY(!button->isDown());

        QTest::mouseClick(button, Qt::LeftButton);
        QTRY_VERIFY(on());
        if (how != QLatin1String("double click")) {
            lateClick();
        } else {
            old = true;
            QTest::mouseClick(button, Qt::LeftButton);
            old = false;
        }
        QTRY_VERIFY(!on());
        QTRY_VERIFY(!w.mox->isMox());
    }

    // The buttons drawn inside a meter are no widgets of their own.
    void localOldMeterButtonsOnlyTurnOff_data()
    {
        QTest::addColumn<int>("button");
        QTest::newRow("MOX") << static_cast<int>(OtherButtonItem::ButtonId::Mox);
        QTest::newRow("TUNE") << static_cast<int>(OtherButtonItem::ButtonId::Tun);
        QTest::newRow("2TONE") << static_cast<int>(OtherButtonItem::ButtonId::TwoTon);
    }
    void localOldMeterButtonsOnlyTurnOff()
    {
        QFETCH(int, button);
        LocalWindow w;
        bool old = true;
        w.keys->setOldPressCheck([&old] { return old; });
        auto* const container = w.window.findChild<ContainerWidget*>();
        QVERIFY(container);
        const auto on = [&] {
            return w.mox->isMox() || w.model->isTune() || w.model->twoToneController()->isActive();
        };
        emit container->otherButtonClicked(button);
        pump();
        QVERIFY(!on());
        old = false;
        emit container->otherButtonClicked(button);
        QTRY_VERIFY(on());
        QTRY_VERIFY(w.mox->isMox());
        old = true;
        emit container->otherButtonClicked(button);
        QTRY_VERIFY(!on());
    }

    void aLateClickEndsACalibration()
    {
        CountingConnection connection;
        LocalWindow w;
        w.model->setHpsdrModelForTest(HPSDRModel::ANVELINAPRO3);
        w.model->injectConnectionForTest(&connection);
        bool old = false;
        w.keys->setOldPressCheck([&old] { return old; });
        const auto letGo = qScopeGuard([&w]() {
            w.model->requestPaGainCalibrationStop();
            QTest::qWait(50);
            w.model->injectConnectionForTest(nullptr);
        });
        w.mox->setMoxCheck({});
        w.model->setTuneOffSettleMsForTest(0);
        w.model->setLastBandForTest(Band::Band20m);
        w.model->paProfileManager()->setMacAddress(QStringLiteral("AABBCCDDEEFF"));
        w.model->paProfileManager()->load(HPSDRModel::ANVELINAPRO3);
        PaGainCalibrationService* const run = w.model->paGainCalibrationService();
        QCOMPARE(run->start({Band::Band40m}), QString());
        QPushButton* const mox = w.window.findChild<TxApplet*>()->moxButton();
        mox->setEnabled(true);
        // The run's own Go, pressed late, neither keys nor ends it.
        QPushButton go;
        go.show();
        int went = 0;
        connect(&go, &QPushButton::clicked, &go, [&went] { ++went; });
        TransmitButtonGuard::mark(&go, QString::fromLatin1(HotKeyDispatcher::kGoesOn));
        old = true;
        QTest::mouseClick(&go, Qt::LeftButton);
        QCOMPARE(went, 0);
        QVERIFY(run->run().isActive());
        QTest::mouseClick(mox, Qt::LeftButton);
        old = false;
        QTRY_VERIFY(!run->run().isActive());
        pump();
        QVERIFY(!w.mox->isMox());
        QVERIFY(!connection.moxCalls.contains(true));
        QTest::mouseClick(&go, Qt::LeftButton);
        QCOMPARE(went, 1);
    }

    // A button that keys while it is down always hears its release, and Enter
    // in a dialog presses its default button without a click.
    void otherButtonsThatKey()
    {
        LocalWindow w;
        bool old = false;
        w.keys->setOldPressCheck([&old] { return old; });
        QDialog dialog;
        QPushButton key(&dialog);
        QPushButton take(&dialog);
        take.move(0, 60);
        take.setDefault(true);
        QStringList heard;
        connect(&key, &QPushButton::pressed, &key, [&] { heard << QStringLiteral("down"); });
        connect(&key, &QPushButton::released, &key, [&] { heard << QStringLiteral("up"); });
        connect(&take, &QPushButton::clicked, &take, [&] { heard << QStringLiteral("take"); });
        TransmitButtonGuard::mark(&key, QStringLiteral("cwx.key"), TransmitButtonGuard::Keys::Press);
        TransmitButtonGuard::mark(&take, QString::fromLatin1(HotKeyDispatcher::kGoesOn));
        dialog.show();
        QTest::mousePress(&key, Qt::LeftButton);
        old = true;
        QTest::mouseRelease(&key, Qt::LeftButton);
        QCOMPARE(heard, QStringList({QStringLiteral("down"), QStringLiteral("up")}));
        heard.clear();
        QTest::mouseClick(&key, Qt::LeftButton);
        QTest::keyClick(&dialog, Qt::Key_Return);
        QTest::keyClick(&take, Qt::Key_Return);
        QCOMPARE(heard, QStringList());
        old = false;
        QTest::keyClick(&dialog, Qt::Key_Return);
        QCOMPARE(heard, QStringList({QStringLiteral("take")}));
    }

    static void pressAndLetGo(MainWindow& window, const QString& id)
    {
        if (id.startsWith(QLatin1String("panel"))) {
            auto* const panel = window.findChild<AndromedaPanel*>();
            const int button = id.endsWith(QLatin1String("MOX")) ? 47 : 48;
            panel->control(2, button, 1);
            panel->control(2, button, 0);
            return;
        }
        window.hotKeyDispatcher()->press(id, kKeyboard);
        window.hotKeyDispatcher()->release(id, kKeyboard);
    }

    void aLatePressEndsACalibration_data() { addRows(calibrationPresses()); }
    void aLatePressEndsACalibration()
    {
        QFETCH(QString, id);
        QFETCH(bool, keyed);
        QFETCH(bool, late);
        CountingConnection connection;
        LocalWindow w;
        w.model->setHpsdrModelForTest(HPSDRModel::ANVELINAPRO3);
        w.model->injectConnectionForTest(&connection);
        HeldLoopWatch watch;
        watch.start();
        w.keys->setOldPressCheck([&watch]() { return watch.pressMayBeOld(); });
        const auto letGo = qScopeGuard([&w]() {
            w.keys->setOldPressCheck({});
            w.model->requestPaGainCalibrationStop();
            QTest::qWait(50);       // the radio is put back
            w.model->injectConnectionForTest(nullptr);
        });
        w.mox->setMoxCheck({});
        w.model->setTuneOffSettleMsForTest(0);
        w.model->setLastBandForTest(Band::Band20m);
        w.model->paProfileManager()->setMacAddress(QStringLiteral("AABBCCDDEEFF"));
        w.model->paProfileManager()->load(HPSDRModel::ANVELINAPRO3);
        PaGainCalibrationService* const run = w.model->paGainCalibrationService();
        PaGainCalibrationRun::Timings slow;
        slow.capMs = 600000;
        run->setTimingsForTest(slow);
        QCOMPARE(run->start({Band::Band40m}), QString());
        if (keyed) {
            run->go();
            pump();
            QVERIFY(w.model->isTune());
        }
        QTest::qWait(150);
        QTRY_VERIFY(!w.keys->pressMayBeOld());
        connection.moxCalls.clear();
        if (late) {
            QThread::msleep(300);
            QVERIFY(w.keys->pressMayBeOld());
        }
        pressAndLetGo(w.window, id);
        QTRY_VERIFY(!run->run().isActive());
        QTRY_VERIFY(!w.keys->pressMayBeOld());
        QTest::qWait(HotKeyDispatcher::kOldHoldMs * 2);
        QTRY_VERIFY(!w.model->isTune());
        QTRY_VERIFY(!w.mox->isMox());
        QVERIFY(!connection.moxCalls.contains(true));
    }

    void aLatePressEndsACalibrationOnTheCore_data() { addRows(calibrationPressesOnTheCore()); }
    void aLatePressEndsACalibrationOnTheCore()
    {
        QFETCH(QString, id);
        QFETCH(bool, keyed);
        RemoteWindowHarness::Options options;
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        QVERIFY(h.start());
        h.server().setRemoteTransmitAllowed(true);
        h.server().setTokenSessionsMayTransmitForTest(true);
        QVERIFY(connectSharing(h));
        PaGainCalTest::FakePaHost radio;
        radio.frozenSample = true;      // stays keyed
        PaGainCalibrationService* const run = h.station().paGainCalibrationService();
        run->setHostForTest(&radio);
        RadioModel* const model = h.window()->radioModel();
        HotKeyDispatcher* const keys = h.window()->hotKeyDispatcher();
        HeldLoopWatch watch;
        watch.start();
        keys->setOldPressCheck([&watch]() { return watch.pressMayBeOld(); });
        const auto letGo = qScopeGuard([run, keys]() {
            keys->setOldPressCheck({});
            run->stop();
            run->setHostForTest(nullptr);
        });
        QCOMPARE(model->requestStartPaGainCalibration({Band::Band20m}), QString());
        QTRY_VERIFY(model->paGainCalibrationMine());
        if (keyed) {
            model->requestPaGainCalibrationGo();
            QTRY_VERIFY(radio.keyed);
            QTRY_COMPARE(model->paGainCalibrationStatus().state,
                         PaGainCalibrationStatus::State::StepsKeying);
        }
        QTest::qWait(150);
        QTRY_VERIFY(!keys->pressMayBeOld());
        const int keyDowns = radio.keyCount;
        QSignalSpy walks(h.station().moxController(), &MoxController::moxStateChanged);
        QThread::msleep(300);
        QVERIFY(keys->pressMayBeOld());
        pressAndLetGo(*h.window(), id);
        QTRY_VERIFY(!run->run().isActive());
        QVERIFY(!radio.keyed);
        QTRY_VERIFY(!keys->pressMayBeOld());
        QTest::qWait(HotKeyDispatcher::kOldHoldMs * 2);
        QCOMPARE(radio.keyCount, keyDowns);
        QCOMPARE(walks.size(), 0);
    }

    void localTwoToneIsTheButtonsToggle()
    {
        LocalWindow w;
        TwoToneController* const twoTone = w.model->twoToneController();
        w.press(kTwoTone);
        QTRY_VERIFY(twoTone->isActive());
        QVERIFY(w.targets.transmitting());
        QVERIFY(w.targets.tuneOrTwoToneOn());

        w.press(kTwoTone);
        QTRY_VERIFY(!twoTone->isActive());
        QVERIFY(!w.targets.tuneOrTwoToneOn());
    }

    void aRefusedButtonSaysWhy()
    {
        LocalWindow w;
        w.model->setConnectionStateForTest(ConnectionState::Disconnected);
        const int before = w.window.findChildren<StatusToast*>().size();
        w.press(kMox);
        QVERIFY(!w.mox->isMox());
        QVERIFY(w.window.findChildren<StatusToast*>().size() > before);
    }

    // ---- VOX: the TX applet's button ----

    void localVoxIsTheTxAppletsButton()
    {
        LocalWindow w;
        TxApplet* const applet = w.window.findChild<TxApplet*>();
        QVERIFY(applet != nullptr && applet->voxButton() != nullptr);
        QPushButton* const button = applet->voxButton();
        TransmitModel& tx = w.model->transmitModel();
        HotKeyStateFeed* const feed = w.window.hotKeyStateFeed();
        QVERIFY(!tx.voxEnabled());
        QVERIFY(!button->isChecked());

        w.press(kVox);
        QVERIFY(tx.voxEnabled());
        QVERIFY(button->isChecked());
        QVERIFY(feed->isOn(kVox));
        // Arming VOX keys nothing, and a key's release leaves it armed.
        QVERIFY(!w.mox->isMox());
        w.release(kVox);
        w.keys->releaseAll(kKeyboard);
        QVERIFY(tx.voxEnabled());

        w.press(kVox);
        QVERIFY(!tx.voxEnabled());
        QVERIFY(!button->isChecked());
        QVERIFY(!feed->isOn(kVox));
    }

    void aHostedVoxWhileAnotherDeviceHoldsSaysWhoAndStaysOff()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        HostingWindow w;
        QVERIFY(w.directory.isValid());
        QVERIFY(w.start());
        QVERIFY(w.phoneHolds());

        // The holder rule the VOX button follows (desktopVoxHolderReason).
        const QString reason = TxRefusals::otherDeviceHolds(QStringLiteral("Phone")).text;
        w.keys->press(kVox, kKeyboard);
        QVERIFY(toastShown(w.window, reason));
        QVERIFY(!w.model->transmitModel().voxEnabled());
        QVERIFY(w.window.findChild<TakeTransmitDialog*>() == nullptr);
        QVERIFY(w.controller->server()->transmitHolder()->isHeldBy(kPhoneDevice));
    }

    // ---- Local: hold ----

    void localHoldKeysWithSpaceAndSurvivesAPollPass()
    {
        LocalWindow w;
        w.press(kHold);
        QVERIFY(w.mox->isMox());
        QCOMPARE(w.mox->pttMode(), PttMode::Space);
        QVERIFY(!w.mox->isManualKey());

        // Real PollPTT passes, with a source going up and down. Both of these
        // run MoxController::pollPtt; the key is Space's, not a polled source's.
        w.mox->onCwPtt(false);
        QVERIFY(w.mox->isMox());
        w.mox->onMicPttFromRadio(true);
        QVERIFY(w.mox->isMox());
        w.mox->onMicPttFromRadio(false);
        QVERIFY(w.mox->isMox());
        QCOMPARE(w.mox->pttMode(), PttMode::Space);

        w.release(kHold);
        QVERIFY(!w.mox->isMox());
    }

    void localHoldDropsOnFailsafe()
    {
        LocalWindow w;
        w.press(kHold);
        QVERIFY(w.mox->isMox());
        w.keys->releaseAll(kKeyboard);
        QVERIFY(!w.mox->isMox());
    }

    void aHoldLeavesALatchedMoxAlone()
    {
        LocalWindow w;
        w.press(kMox);
        QVERIFY(w.mox->isManualKey());
        w.press(kHold);
        w.release(kHold);
        QVERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());
    }

    void aHoldLeavesTuneAlone()
    {
        LocalWindow w;
        w.press(kTune);
        QTRY_VERIFY(w.model->isTune());
        w.press(kHold);
        QVERIFY(w.model->isTune());
        QVERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());
        w.release(kHold);
        QVERIFY(w.model->isTune());
        QVERIFY(w.mox->isMox());
    }

    void theMoxButtonEndsAHoldAndTheReleaseDoesNothing()
    {
        LocalWindow w;
        w.press(kHold);
        QVERIFY(w.mox->isMox());

        w.press(kMox);   // its off
        QVERIFY(!w.mox->isMox());

        // Latched while the key is still down: the release must not drop it.
        w.press(kMox);
        QVERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());
        w.release(kHold);
        QVERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());
    }

    void aTimeOutClearsTheClaimSoALaterMoxSurvivesTheRelease()
    {
        LocalWindow w;
        w.press(kHold);
        QVERIFY(w.mox->isMox());

        w.model->onTxTimeOut(QStringLiteral("MOX"), 180);
        QTRY_VERIFY(!w.mox->isMox());

        w.press(kMox);
        QTRY_VERIFY(w.mox->isMox());
        w.release(kHold);
        QVERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());
    }

    void txInhibitRefusesThroughTheMoxToast()
    {
        LocalWindow w;
        QSignalSpy rejected(w.mox, &MoxController::moxRejected);
        const QString why = QStringLiteral("Test inhibit input is on.");
        w.mox->setTxInhibited(true, why);

        QVERIFY(!w.targets.keyHold(true));
        QVERIFY(!w.mox->isMox());
        QCOMPARE(rejected.size(), 1);
        QVERIFY(toastShown(w.window, rejected.first().first().toString()));

        // Through the dispatcher: nothing keys, and no claim outlives it.
        w.press(kHold);
        QVERIFY(!w.mox->isMox());
        w.release(kHold);
        w.mox->setTxInhibited(false);
        w.press(kHold);
        QVERIFY(w.mox->isMox());
        w.release(kHold);
        QVERIFY(!w.mox->isMox());
    }

    void aRefusedGateRefusesThroughTheMoxToast()
    {
        LocalWindow w;
        const TxRefusal refusal = TxRefusals::otherDeviceHolds(QStringLiteral("Test device"));
        w.mox->setKeyingGate([refusal](PttMode, const KeyerIdentity&) {
            KeyingAnswer answer;
            answer.verdict = KeyingVerdict::Refuse;
            answer.refusal = refusal;
            return answer;
        });
        QSignalSpy rejected(w.mox, &MoxController::moxRejected);

        QVERIFY(!w.targets.keyHold(true));
        QVERIFY(!w.mox->isMox());
        QCOMPARE(rejected.size(), 1);
        QVERIFY(toastShown(w.window, refusal.text));
        w.mox->setKeyingGate(nullptr);
    }

    void aHoldNeedsARadio()
    {
        LocalWindow w;
        w.model->setConnectionStateForTest(ConnectionState::Disconnected);
        QVERIFY(!w.targets.keyHold(true));
        QVERIFY(!w.mox->isMox());
    }

    void aHoldCompletesAPendingTuneOffFirst()
    {
        LocalWindow w;
        w.press(kTune);
        QTRY_VERIFY(w.model->isTune());
        w.mox->stallTxToRxWalkForTest();
        w.press(kTune);
        QVERIFY(w.model->tuneOffPendingForTest());
        QVERIFY(!w.targets.transmitting());

        w.press(kHold);
        QVERIFY(!w.model->tuneOffPendingForTest());
        QVERIFY(w.mox->isMox());
        QCOMPARE(w.mox->pttMode(), PttMode::Space);
        w.release(kHold);
        QVERIFY(!w.mox->isMox());
    }

    // ---- R-HK-10: connecting never keys ----

    void connectingNeverKeys()
    {
        AppSettings::instance().setValue(QStringLiteral("HotKeys/Enabled"), QStringLiteral("True"));
        MainWindow window(RemoteStationOptions{}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* const model = window.radioModel();
        CountingConnection connection;
        QSignalSpy keyed(model->moxController(), &MoxController::moxChanging);
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->injectConnectionForTest(&connection);
        model->addSlice(QStringLiteral("pan-0"));
        pump();
        QVERIFY(connection.moxCalls.isEmpty());
        QVERIFY(keyed.isEmpty());
        QVERIFY(!model->moxController()->isMox());
        QVERIFY(!model->moxController()->isManualKey());
        model->injectConnectionForTest(nullptr);
    }

    // ---- Hosting ----

    void sleepUnkeysAHoldAndLeavesALatchedMox()
    {
        LocalWindow w;
        qint64 wall = 1000000;
        w.keys->setSleepClocksForTest([&wall] { return wall; }, [] { return qint64(5000); });

        w.press(kHold);
        QVERIFY(w.mox->isMox());
        wall += 3600000;
        w.keys->checkForSleep();
        QVERIFY(!w.mox->isMox());
        w.release(kHold);
        QVERIFY(!w.mox->isMox());

        // A MOX latched with a press stays on, as through every failsafe.
        w.press(kMox);
        QVERIFY(w.mox->isMox());
        w.press(kHold);
        wall += 3600000;
        w.keys->checkForSleep();
        QVERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());
        w.press(kMox);
        QVERIFY(!w.mox->isMox());
    }

    void aHostedHoldKeysThroughTheController()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        HostingWindow w;
        QVERIFY(w.directory.isValid());
        QVERIFY(w.start());

        w.keys->press(kHold, kKeyboard);
        QTRY_VERIFY(w.mox->isMox());
        QVERIFY(w.mox->isManualKey());
        QVERIFY(w.mox->currentKeyer().isStation());
        QVERIFY(w.targets.transmitting());

        w.keys->release(kHold, kKeyboard);
        QTRY_VERIFY(!w.mox->isMox());
        QVERIFY(!w.targets.transmitting());
    }

    void aHostedHoldWhileAnotherDeviceHoldsToastsAndOpensNoDialog()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        HostingWindow w;
        QVERIFY(w.directory.isValid());
        QVERIFY(w.start());
        QVERIFY(w.phoneHolds());

        QVERIFY(!w.targets.keyHold(true));
        QVERIFY(toastShown(w.window, TxRefusals::otherDeviceHolds(QStringLiteral("Phone")).text));
        QVERIFY(w.window.findChild<TakeTransmitDialog*>() == nullptr);
        QVERIFY(!w.mox->isMox());
        QVERIFY(w.controller->server()->transmitHolder()->isHeldBy(kPhoneDevice));

        // Through the dispatcher the same; the release has nothing to do.
        w.keys->press(kHold, kKeyboard);
        QVERIFY(w.window.findChild<TakeTransmitDialog*>() == nullptr);
        QVERIFY(!w.mox->isMox());
        w.keys->release(kHold, kKeyboard);
        pump();
        QVERIFY(!w.mox->isMox());
        QVERIFY(w.controller->server()->transmitHolder()->isHeldBy(kPhoneDevice));
    }

    void anotherDevicesKeyIsNotThisWindowsTransmit()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        HostingWindow w;
        QVERIFY(w.directory.isValid());
        QVERIFY(w.start());
        QVERIFY(w.phoneHolds());
        KeyerIdentity phone;
        phone.deviceId = kPhoneDevice;
        phone.source = PttMode::Manual;
        QSignalSpy wentOff(w.model, &RadioModel::transmitKeyWentOff);
        // This case is about the hold, not the Core's admission of the phone
        // (which wants a live session): the phone's key is simply on.
        w.mox->setKeyingGate([](PttMode, const KeyerIdentity&) { return KeyingAnswer{}; });
        w.mox->setMox(true, phone);
        QVERIFY(w.mox->isMox());

        // A hold is asked and refused rather than silently doing nothing.
        QVERIFY(!w.targets.transmitting());
        w.keys->press(kHold, kKeyboard);
        QVERIFY(toastShown(w.window, TxRefusals::otherDeviceHolds(QStringLiteral("Phone")).text));
        QVERIFY(w.window.findChild<TakeTransmitDialog*>() == nullptr);
        QVERIFY(w.mox->isMox());
        QCOMPARE(w.mox->currentKeyer().deviceId, kPhoneDevice);
        w.keys->release(kHold, kKeyboard);
        QVERIFY(w.mox->isMox());

        // That key ending is not this station's key going off.
        w.mox->setMox(false, phone);
        QVERIFY(!w.mox->isMox());
        QVERIFY(wentOff.isEmpty());
    }

    // ---- Remote: the wire ----

    void aRemoteHoldSendsOneKeyAndOneReleaseWithItsEpoch()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        h.openFakeMicrophoneLine();
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        MoxController* const coreMox = h.station.moxController();

        // Nothing pressed: a release sends nothing. Counted below, after the
        // key and release that follow it on the same ordered link.
        h.remote.setHoldToTalk(false);

        h.remote.setHoldToTalk(true);
        QVERIFY(h.client.remoteTransmit()->screenKeyDown());
        QTRY_VERIFY(coreMox->isMox());
        const quint32 epoch = h.station.keyedBy().epoch;
        QCOMPARE(h.station.keyedBy().trigger, QByteArrayLiteral("screen"));
        QTRY_COMPARE(h.client.remoteTransmit()->screenEpoch(), epoch);

        QSignalSpy wentOff(&h.remote, &RadioModel::transmitKeyWentOff);
        h.remote.setHoldToTalk(false);
        QCOMPARE(wentOff.size(), 1);
        QVERIFY(!h.client.remoteTransmit()->screenKeyDown());
        QTRY_VERIFY(!coreMox->isMox());

        // A second release with the key already up sends nothing either.
        h.remote.setHoldToTalk(false);

        const QList<QJsonObject> keys = commandsOf(h.stationLink, QStringLiteral("tx.key"));
        const QList<QJsonObject> unkeys = commandsOf(h.stationLink, QStringLiteral("tx.unkey"));
        QCOMPARE(keys.size(), RemoteTransmitClient::kCopies);
        QCOMPARE(argument(keys.first(), QStringLiteral("trigger")).toString(),
                 QStringLiteral("screen"));
        QCOMPARE(unkeys.size(), RemoteTransmitClient::kCopies);
        QCOMPARE(argument(unkeys.first(), QStringLiteral("epoch")).toInteger(), qint64(epoch));
        for (const QJsonObject& unkey : unkeys) {
            QCOMPARE(unkey.value(QStringLiteral("id")), unkeys.first().value(QStringLiteral("id")));
        }
        pump();
        QCOMPARE(commandsOf(h.stationLink, QStringLiteral("tx.unkey")).size(),
                 RemoteTransmitClient::kCopies);
    }

    void aRefusedRemoteHoldSaysItWentOff()
    {
        Test::RemoteAudioSessionHarness h;
        h.pairWindow = true;
        h.makeTransmitReady();
        // No microphone line: the Core refuses the voice key.
        h.connectSession();
        QTRY_VERIFY(h.client.capabilities().txPermitted);
        QSignalSpy refused(&h.remote, &RadioModel::remoteTransmitRefused);
        QSignalSpy wentOff(&h.remote, &RadioModel::transmitKeyWentOff);

        h.remote.setHoldToTalk(true);
        QTRY_VERIFY(!refused.isEmpty());
        QVERIFY(!h.client.remoteTransmit()->screenKeyDown());
        QCOMPARE(wentOff.size(), 1);
        QVERIFY(!h.station.moxController()->isMox());
    }

    // ---- Remote: the window ----

    void aRemoteWindowWithoutPermissionRefusesInTheCoresWords()
    {
        RemoteWindowHarness::Options options;
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        QVERIFY(h.start());
        h.server().setRemoteTransmitAllowed(true);
        h.server().setTokenSessionsMayTransmitForTest(true);
        QVERIFY(connectSharing(h));
        StationClient* const client = h.client();
        StationCapabilities refused = h.server().buildCapabilities();
        refused.txPermitted = false;
        const QString words = QStringLiteral("This Core is not taking keys from you today.");
        refused.txRefusalReason = words;
        h.pushCapabilities(refused);
        QTRY_VERIFY(!client->capabilities().txPermitted);
        QTRY_COMPARE(client->capabilities().txRefusalReason, words);

        HotKeyDispatcher* const keys = h.window()->hotKeyDispatcher();
        keys->press(kHold, kKeyboard);
        QVERIFY(toastShown(*h.window(), words));
        QVERIFY(!client->remoteTransmit()->screenKeyDown());
        QVERIFY(h.window()->findChild<TakeTransmitDialog*>() == nullptr);
        keys->release(kHold, kKeyboard);
        QVERIFY(!client->remoteTransmit()->screenKeyDown());
    }

    void aRemoteWindowWithoutPermissionRefusesVoxInTheCoresWords()
    {
        RemoteWindowHarness::Options options;
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        QVERIFY(h.start());
        h.server().setRemoteTransmitAllowed(true);
        h.server().setTokenSessionsMayTransmitForTest(true);
        QVERIFY(connectSharing(h));
        StationClient* const client = h.client();
        StationCapabilities refused = h.server().buildCapabilities();
        refused.txPermitted = false;
        const QString words = QStringLiteral("This Core is not taking keys from you today.");
        refused.txRefusalReason = words;
        h.pushCapabilities(refused);
        QTRY_VERIFY(!client->capabilities().txPermitted);
        QTRY_COMPARE(client->capabilities().txRefusalReason, words);

        // As the TX applet's VOX button: refused first by remote transmit.
        h.window()->hotKeyDispatcher()->press(kVox, kKeyboard);
        QVERIFY(toastShown(*h.window(), words));
        QVERIFY(!h.window()->radioModel()->transmitModel().voxEnabled());
        QVERIFY(!client->voxArmedHere());
        pump();
        QVERIFY(!h.station().transmitModel().voxEnabled());
    }

    void aRemoteHoldFollowsTheLedger()
    {
        RemoteWindowHarness::Options options;
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        QVERIFY(h.start());
        h.server().setRemoteTransmitAllowed(true);
        h.server().setTokenSessionsMayTransmitForTest(true);
        QVERIFY(connectSharing(h));
        StationClient* const client = h.client();
        StationCapabilities granted = h.server().buildCapabilities();
        granted.txPermitted = true;
        h.pushCapabilities(granted);
        QTRY_VERIFY(client->capabilities().txPermitted);

        RemoteTransmitClient* const remote = client->remoteTransmit();
        HotKeyDispatcher* const keys = h.window()->hotKeyDispatcher();
        MainWindowHotKeyTargets targets(h.window());
        QVERIFY(!targets.transmitting());

        // No event loop runs from here to the release: each step is this
        // window's own, whatever the bench Core answers later.
        keys->press(kHold, kKeyboard);
        QVERIFY(remote->screenKeyDown());
        QVERIFY(targets.transmitting());

        keys->press(kMox, kKeyboard);   // its off
        QVERIFY(!remote->screenKeyDown());

        keys->press(kMox, kKeyboard);   // latched while the hold key is down
        QVERIFY(remote->screenKeyDown());
        keys->release(kHold, kKeyboard);
        QVERIFY(remote->screenKeyDown());

        keys->press(kMox, kKeyboard);
        QVERIFY(!remote->screenKeyDown());

        // A plain hold and release.
        keys->press(kHold, kKeyboard);
        QVERIFY(remote->screenKeyDown());
        keys->release(kHold, kKeyboard);
        QVERIFY(!remote->screenKeyDown());
    }

    // ---- First-look fixes: items 2, 9 and 11 ----

    // A TUNE still waiting for its answer must not take away the hold's unkey:
    // refused, it would leave the radio keyed with nothing holding it.
    void aTuneStillAskedDoesNotKeepTheKeyAfterTheRelease()
    {
        RemoteWindowHarness::Options options;
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        QVERIFY(h.start());
        h.server().setRemoteTransmitAllowed(true);
        h.server().setTokenSessionsMayTransmitForTest(true);
        QVERIFY(connectSharing(h));
        StationClient* const client = h.client();
        StationCapabilities granted = h.server().buildCapabilities();
        granted.txPermitted = true;
        h.pushCapabilities(granted);
        QTRY_VERIFY(client->capabilities().txPermitted);
        RemoteTransmitClient* const remote = client->remoteTransmit();
        HotKeyDispatcher* const keys = h.window()->hotKeyDispatcher();

        // No event loop from here on: the Core has answered nothing.
        keys->press(kHold, kKeyboard);
        QVERIFY(remote->screenKeyDown());
        keys->press(kTune, kKeyboard);
        QVERIFY(remote->tuneAsked());
        keys->release(kHold, kKeyboard);
        QVERIFY(!remote->screenKeyDown());
    }

    void aTuneConfirmedOnSurvivesTheRelease()
    {
        RemoteWindowHarness::Options options;
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        QVERIFY(h.start());
        h.server().setRemoteTransmitAllowed(true);
        h.server().setTokenSessionsMayTransmitForTest(true);
        QVERIFY(connectSharing(h));
        StationClient* const client = h.client();
        StationCapabilities granted = h.server().buildCapabilities();
        granted.txPermitted = true;
        h.pushCapabilities(granted);
        QTRY_VERIFY(client->capabilities().txPermitted);
        RemoteTransmitClient* const remote = client->remoteTransmit();
        HotKeyDispatcher* const keys = h.window()->hotKeyDispatcher();

        // No event loop here either: this bench Core would refuse the key.
        keys->press(kHold, kKeyboard);
        QVERIFY(remote->screenKeyDown());
        // The Core's TUNE reads on in the window's copy, as the button lights it.
        h.window()->radioModel()->transmitModel().setTune(true);
        keys->release(kHold, kKeyboard);
        QVERIFY(remote->screenKeyDown());
    }

    // A hosted take the Core doesn't grant leaves no claim: MOX latched after
    // it survives letting go.
    void aHostedTakeNotGrantedLeavesNoClaimOnALaterMox()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        HostingWindow w;
        QVERIFY(w.directory.isValid());
        QVERIFY(w.start());
        TransmitHolder* const holder = w.controller->server()->transmitHolder();

        // MOX reads on past the wait, by the holder's hook only, so the take
        // waits and ends not assigned. The wait fires when this test says.
        const TransmitHolder::Hooks saved = holder->hooks();
        bool moxReadsOn = true;
        std::function<void()> endOfWait;
        TransmitHolder::Hooks forced = saved;
        forced.moxOn = [&moxReadsOn]() { return moxReadsOn; };
        forced.schedule = [&endOfWait](int, std::function<void()> fire) { endOfWait = std::move(fire); };
        holder->setHooks(forced);

        w.keys->press(kHold, kKeyboard);
        QVERIFY(!w.mox->isMox());
        QVERIFY(endOfWait);
        endOfWait();
        QVERIFY(!holder->isHeldBy(SliceOwnership::stationDevice()));

        moxReadsOn = false;
        holder->setHooks(saved);
        holder->onMoxReading(false);
        QTRY_VERIFY(holder->state() == TransmitHolder::State::Unheld);

        // Still holding the key, MOX with the button.
        w.keys->press(kMox, kKeyboard);
        QTRY_VERIFY(w.mox->isMox());
        w.keys->release(kHold, kKeyboard);
        pump();
        QVERIFY(w.mox->isMox());
        w.keys->press(kMox, kKeyboard);
        QTRY_VERIFY(!w.mox->isMox());
    }

    // A later request replaces a take a hold is waiting on, and no went-off comes
    // for a key that never came on. The hold's claim goes with it.
    void aSupersededTakeLeavesNoClaimOnALaterMox_data()
    {
        QTest::addColumn<int>("request");
        QTest::newRow("2-TONE off") << 0;
        QTest::newRow("the TX badge") << 1;
        QTest::newRow("MOX, refused while the take waits") << 2;
    }

    void aSupersededTakeLeavesNoClaimOnALaterMox()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QFETCH(int, request);
        HostingWindow w;
        QVERIFY(w.directory.isValid());
        QVERIFY(w.start());
        TransmitHolder* const holder = w.controller->server()->transmitHolder();
        WaitingTake wait(holder);

        w.keys->press(kHold, kKeyboard);
        QVERIFY(wait.endOfWait);
        QVERIFY(!w.mox->isMox());
        if (request == 0) {
            w.controller->requestTwoTone(false);
        } else if (request == 1) {
            w.controller->requestTakeTransmit();
        } else {
            QCOMPARE(w.controller->requestMox(true).state, DesktopStationController::RequestState::Refused);
        }

        // The wait ends with MOX still reading on, so the take is not assigned.
        wait.endOfWait();
        QVERIFY(!holder->isHeldBy(SliceOwnership::stationDevice()));
        wait.moxReadsOn = false;
        holder->setHooks(wait.saved);
        holder->onMoxReading(false);
        QTRY_VERIFY(holder->state() == TransmitHolder::State::Unheld);

        // Still holding the key, MOX with the button.
        w.keys->press(kMox, kKeyboard);
        QTRY_VERIFY(w.mox->isMox());
        w.keys->release(kHold, kKeyboard);
        pump();
        QVERIFY(w.mox->isMox());
        w.keys->press(kMox, kKeyboard);
        QTRY_VERIFY(!w.mox->isMox());
    }

    // The take replaced is granted after all, and keys nothing. The MOX asked for
    // since is the operator's.
    void aMoxAfterAReplacedTakeThatWasGrantedSurvivesTheRelease()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        HostingWindow w;
        QVERIFY(w.directory.isValid());
        QVERIFY(w.start());
        WaitingTake wait(w.controller->server()->transmitHolder());

        w.keys->press(kHold, kKeyboard);
        QVERIFY(wait.endOfWait);
        QCOMPARE(w.controller->requestMox(true).state, DesktopStationController::RequestState::Refused);
        wait.finish();
        QTRY_VERIFY(wait.holder->isHeldBy(SliceOwnership::stationDevice()));
        QVERIFY(!w.mox->isMox());

        QCOMPARE(w.controller->requestMox(true).state, DesktopStationController::RequestState::Pending);
        QTRY_VERIFY(w.mox->isMox());
        w.keys->release(kHold, kKeyboard);
        pump();
        QVERIFY(w.mox->isMox());
        w.controller->requestMox(false);
        QTRY_VERIFY(!w.mox->isMox());
    }

    // The other order: a hold pressed while the button's take waits is refused
    // like any request then, and neither of them keys later.
    void aHoldDuringAWaitingTakeKeysNothing()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        HostingWindow w;
        QVERIFY(w.directory.isValid());
        QVERIFY(w.start());
        WaitingTake wait(w.controller->server()->transmitHolder());

        QCOMPARE(w.controller->requestMox(true).state, DesktopStationController::RequestState::Pending);
        QVERIFY(wait.endOfWait);
        w.keys->press(kHold, kKeyboard);
        wait.finish();
        pump();
        QVERIFY(!w.mox->isMox());
        w.keys->release(kHold, kKeyboard);
        pump();
        QVERIFY(!w.mox->isMox());
    }

    // A hosting window says why a hold does nothing while another device is on
    // the air. A remote one says the same, and sends the Core nothing.
    void aRemoteHoldWhileAnotherDeviceIsOnTheAirSaysWhy()
    {
        RemoteWindowHarness::Options options;
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        QVERIFY(h.start());
        h.server().setRemoteTransmitAllowed(true);
        h.server().setTokenSessionsMayTransmitForTest(true);
        QVERIFY(connectSharing(h));
        StationClient* const client = h.client();

        DeviceSessionRegistry::Entry peer;
        peer.deviceId = kPhoneDevice;
        peer.kind = DeviceSessionRegistry::Kind::Token;
        peer.name = QStringLiteral("Phone");
        peer.shortName = QStringLiteral("Phone");
        peer.deviceKind = QStringLiteral("phone");
        QObject phoneSession;
        QCOMPARE(h.server().deviceSessions()->admit(peer, &phoneSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        TransmitHolder::KeyRequest key;
        key.deviceId = peer.deviceId;
        QCOMPARE(h.server().transmitHolder()->askKey(key).verdict, KeyingVerdict::Admit);
        MoxController* const coreMox = h.station().moxController();
        coreMox->setTimerIntervals(0, 0, 0, 0, 0, 0);
        coreMox->setMoxCheck(nullptr);
        coreMox->setKeyingGate([](PttMode, const KeyerIdentity&) { return KeyingAnswer{}; });
        KeyerIdentity phone;
        phone.deviceId = kPhoneDevice;
        phone.source = PttMode::Manual;
        coreMox->setMox(true, phone);
        QVERIFY(coreMox->isMox());
        RadioModel* const model = h.window()->radioModel();
        QTRY_VERIFY(model->isTransmitting());
        const QString words = TxRefusals::otherDeviceHolds(QStringLiteral("Phone")).text;
        QTRY_COMPARE(client->otherHolderReason(), words);

        // Even with a permission the window has yet to hear go away.
        StationCapabilities granted = h.server().buildCapabilities();
        granted.txPermitted = true;
        h.pushCapabilities(granted);
        QTRY_VERIFY(client->capabilities().txPermitted);

        RemoteTransmitClient* const remote = client->remoteTransmit();
        HotKeyDispatcher* const keys = h.window()->hotKeyDispatcher();
        const auto shown = [&h, &words]() {
            int count = 0;
            for (StatusToast* const toast : h.window()->findChildren<StatusToast*>()) {
                count += toast->message() == words ? 1 : 0;
            }
            return count;
        };
        QCOMPARE(shown(), 0);
        keys->press(kHold, kKeyboard);
        QCOMPARE(shown(), 1);
        QVERIFY(!remote->screenKeyDown());
        keys->release(kHold, kKeyboard);
        QVERIFY(!remote->screenKeyDown());
        coreMox->setMox(false, phone);
    }

    void aCoreKeyIsTransmitting()
    {
        RemoteWindowHarness::Options options;
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        QVERIFY(h.start());
        QVERIFY(connectSharing(h));
        MainWindowHotKeyTargets targets(h.window());
        QVERIFY(!targets.transmitting());
        MoxController* const coreMox = h.station().moxController();
        coreMox->setTimerIntervals(0, 0, 0, 0, 0, 0);
        coreMox->setMoxCheck(nullptr);
        coreMox->setMox(true);
        QVERIFY(coreMox->isMox());
        QTRY_VERIFY(h.window()->radioModel()->isTransmitting());
        QVERIFY(targets.transmitting());
        coreMox->setMox(false);
        QTRY_VERIFY(!h.window()->radioModel()->isTransmitting());
        QVERIFY(!targets.transmitting());
    }
};

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    TestHotKeyTransmit test;
    QTEST_SET_MAIN_SOURCE_PATH
    // Hosted Linux CI, 2026-11-15: every case builds its own window, and the
    // whole run took 84 to 96 s of ctest's 120 s on a 4-core runner. The
    // functions go in turn, in declaration order, to tst_hot_key_transmit (the rest),
    // _part2 to _part5 (tests/CMakeLists.txt), so a new function
    // lands in one with no list to edit. Each case still builds its own
    // window.
    // Hosted Linux CI, 2026-12-28: the two calibration functions are 32
    // windows, 24 of them in one entry, which got through 29 windows in its
    // 120 s. Their rows go in turn to _calibration1 to _calibration3.
    // Hosted Linux CI, 2026-12-29: a run at about 5.5 s a window ended _part4
    // at 120 s with 21 windows done, 15 of them the old clicks. Their rows go
    // in turn to _clicks1 and _clicks2, and the rest has a fifth entry.
    constexpr int kEntries = 5;
    constexpr int kCalibrationEntries = 3;
    constexpr int kClickEntries = 2;
    QList<NereusSDR::TestFunctionGroups::Group> groups{
        {QStringLiteral("part2"), {}}, {QStringLiteral("part3"), {}}, {QStringLiteral("part4"), {}},
        {QStringLiteral("part5"), {}},
        {QStringLiteral("calibration1"), {}}, {QStringLiteral("calibration2"), {}},
        {QStringLiteral("calibration3"), {}},
        {QStringLiteral("clicks1"), {}}, {QStringLiteral("clicks2"), {}}};
    int row = 0;
    const auto deal = [&](const QString& function,
                          const QList<CalibrationPress>& presses) {
        for (const CalibrationPress& press : presses) {
            groups[kEntries - 1 + row++ % kCalibrationEntries].entries.append(
                function + QLatin1Char(':') + press.tag());
        }
    };
    const QString local = QStringLiteral("aLatePressEndsACalibration");
    const QString onTheCore = QStringLiteral("aLatePressEndsACalibrationOnTheCore");
    deal(local, calibrationPresses());
    deal(onTheCore, calibrationPressesOnTheCore());
    const QString clicks = QStringLiteral("localOldClicksOnlyTurnOff");
    int clickRow = 0;
    for (const OldClick& click : oldClicks()) {
        groups[kEntries - 1 + kCalibrationEntries + clickRow++ % kClickEntries].entries.append(
            clicks + QLatin1Char(':') + click.tag());
    }
    int index = 0;
    for (const QString& name : NereusSDR::TestFunctionGroups::testFunctions(test.metaObject())) {
        if (name == local || name == onTheCore || name == clicks) { continue; }
        // Every fifth stays in the rest, so the rest is never empty.
        const int slot = index++ % kEntries;
        if (slot > 0) {
            groups[slot - 1].entries.append(name);
        }
    }
    const std::optional<QStringList> arguments = NereusSDR::TestFunctionGroups::arguments(
        test.metaObject(), app.arguments(), "NEREUS_HOT_KEY_TRANSMIT_GROUP", groups);
    return arguments ? QTest::qExec(&test, *arguments) : 1;
}
#include "tst_hot_key_transmit.moc"
