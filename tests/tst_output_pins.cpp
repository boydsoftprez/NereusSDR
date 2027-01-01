// no-port-check: test-only. NereusSDR-original.
//
// =================================================================
// tests/tst_output_pins.cpp  (NereusSDR)
// =================================================================
//
// Setup > Hardware > OC Outputs: the Anvelina PRO III's DX OUT 7 to 10
// switched by hand or following the band, and the amp pins with the AMP
// button beside TUNE, in this window, in a remote one and against an older
// Core. The bytes themselves are tst_output_pin_wire's.
// A mock radio and loopback only, no RF.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QCheckBox>
#include <QDir>
#include <QGroupBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolTip>

#include <memory>

#include "OperatorWording.h"
#include "core/AnvelinaDxOutputs.h"
#include "core/AppSettings.h"
#include "core/HardwareProfile.h"
#include "core/MoxController.h"
#include "core/OcMatrix.h"
#include "core/PaProfileManager.h"
#include "core/StepAttenuatorController.h"
#include "core/TxChannel.h"
#include "core/accessories/AlexAntennaFacade.h"
#include "core/accessories/PennyLaneController.h"
#include "core/security/ClientDeviceIdentity.h"
#include "core/security/DeviceStore.h"
#include "core/session/IStationLink.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"
#include "gui/SetupDialog.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/TxKeyingSection.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/setup/HardwarePage.h"
#include "gui/setup/hardware/Hl2IoBoardTab.h"
#include "gui/setup/hardware/OcAmpPins.h"
#include "gui/setup/hardware/OcOutputsHfTab.h"
#include "gui/setup/hardware/OcOutputsSwlTab.h"
#include "gui/setup/hardware/OcOutputsTab.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;
using NereusSDR::Test::LoopbackTransport;

namespace {

const QString kMac = QStringLiteral("AA:BB:CC:DD:EE:21");
const QString kCalibrating = QStringLiteral(
    "PA gain calibration keeps the amplifier pins off. AMP comes back when it ends.");
const QString kTicksHeld = QStringLiteral(
    "PA gain calibration keeps the amplifier pins off. You can change this when it ends.");
constexpr int kOut7 = OcMatrix::kPinCount;
constexpr int kOut10 = kOut7 + 3;

QString hw(const QString& rest)
{
    return QStringLiteral("hardware/%1/%2").arg(kMac, rest);
}

RadioInfo anvelina()
{
    RadioInfo info;
    info.macAddress = kMac;
    info.name = QStringLiteral("Bench Anvelina");
    info.boardType = HPSDRHW::OrionMKII;
    return info;
}

// A running Anvelina PRO III (or another radio) with its own OC table.
struct Bench {
    TxChannel txChannel{1};
    RadioModel model;

    explicit Bench(HPSDRModel radio = HPSDRModel::ANVELINAPRO3)
    {
        model.setBoardForTest(HPSDRHW::OrionMKII);
        model.setHpsdrModelForTest(radio);
        model.setLastRadioInfoForTest(anvelina());
        model.setConnectionStateForTest(ConnectionState::Connected);
        model.addSlice(QStringLiteral("pan-0"));
        model.wireTransmitChainForTest(&txChannel);
        model.moxController()->setMoxCheck({});
        model.ocMatrixMutable().setMacAddress(kMac);
        model.ocMatrixMutable().load();
        model.anvelinaDxOutputsMutable().setMacAddress(kMac);
        model.anvelinaDxOutputsMutable().load();
    }
    ~Bench() { model.injectTxChannelForTest(nullptr); }
    void key(bool on) { model.moxController()->setMox(on); }
    void loadPaProfiles()
    {
        model.paProfileManager()->setMacAddress(kMac);
        model.paProfileManager()->load(model.hardwareProfile().model);
        model.activeSlice()->setFrequency(14'200'000.0);
        model.activeSlice()->setDspMode(DSPMode::USB);
        model.setLastBandForTest(Band::Band20m);
    }
};

// What a client from before the feature declares, and so what an older Core
// answers.
QByteArray withoutOutputPins(const QByteArray& wire)
{
    QJsonObject message = QJsonDocument::fromJson(wire).object();
    QJsonObject features = message.value(QStringLiteral("features")).toObject();
    if (!features.contains(QStringLiteral("outputPins"))) { return wire; }
    features.remove(QStringLiteral("outputPins"));
    message.insert(QStringLiteral("features"), features);
    return QJsonDocument(message).toJson(QJsonDocument::Compact);
}

// `coreUsesProcessSettings`: the Core reads what its server stored; the
// window then has no page of its own. Otherwise the window's pages read the
// Core's settings through the proxy.
struct Session {
    Session(const QString& securityDir, QObject* parent, bool coreUsesProcessSettings)
        : ownSettings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")))
        , settings(coreUsesProcessSettings ? AppSettings::instance() : ownSettings)
    {
        settings.setValue(QStringLiteral("SettingsSchemaVersion"), QStringLiteral("7"));
        settings.setValue(QLatin1String(AppSettings::kDaemonProfileSeededKey), QStringLiteral("True"));
        server = std::make_unique<StationServer>(
            &core.model, settings, NereusSDR::Test::seedUpgradedCoreToken(securityDir));
        client = std::make_unique<StationClient>(&window, &proxy);
        coreEnd = new LoopbackTransport(QStringLiteral("station-end"), parent);
        windowEnd = new LoopbackTransport(QStringLiteral("client-end"), parent);
        coreEnd->linkTo(windowEnd);
    }
    ~Session()
    {
        AppSettings::instance().setRemoteBackend(nullptr);
        client.reset();
        server.reset();
    }
    bool connect()
    {
        QSignalSpy completed(client.get(), &StationClient::handshakeComplete);
        client->startSession(windowEnd, server->token());
        server->acceptTransport(coreEnd);
        return completed.wait(30000) || completed.count() == 1;
    }
    // A Core that allows remote transmit, and a window it has paired, which
    // so has transmit permission.
    bool connectWithTransmit()
    {
        server->setRemoteTransmitAllowed(true);
        core.model.moxController()->setMoxCheck({});
        const auto key = ClientDeviceIdentity::forThisProfile();
        PairedDevice device;
        device.id = key->fingerprint();
        device.publicKeySpki = key->publicKeySpki();
        device.name = QStringLiteral("Shack PC");
        device.kind = QStringLiteral("computer");
        // An earlier test in this run may have paired it already.
        if (!server->deviceStore()->find(device.id) && !server->deviceStore()->add(device)) {
            return false;
        }
        client->setDeviceIdentity(key, device.name, QStringLiteral("Window"));
        QString pin = server->certificateFingerprint();
        pin.remove(QLatin1Char(':'));
        windowEnd->setPeerCertificateSha256(QByteArray::fromHex(pin.toLatin1()));
        client->startSession(windowEnd, QString(), QString(),
                             server->stationIdentity().fingerprint());
        server->acceptTransport(coreEnd);
        return QTest::qWaitFor([this] {
            return client->isHandshakeComplete() && client->capabilities().txPermitted;
        }, 30000);
    }
    // The window's Hardware page, reading the Core's settings.
    bool connectWithPages()
    {
        AppSettings::instance().setRemoteBackend(&proxy);
        const bool connected = connect() && proxy.ready();
        window.alexAntennaFacade()->setWindowAvailability(true, {});
        return connected;
    }

    Bench core;
    QTemporaryDir settingsDir;
    AppSettings ownSettings;
    AppSettings& settings;
    std::unique_ptr<StationServer> server;
    RadioModel window{RadioModel::Role::Remote};
    SettingsProxy proxy;
    std::unique_ptr<StationClient> client;
    LoopbackTransport* coreEnd = nullptr;
    LoopbackTransport* windowEnd = nullptr;
};

QCheckBox* tick(QWidget* root, const QString& tip)
{
    for (QCheckBox* box : root->findChildren<QCheckBox*>()) {
        if (box->toolTip() == tip) { return box; }
    }
    return nullptr;
}

QCheckBox* pennyBox(const QWidget& root)
{
    for (QCheckBox* box : root.findChildren<QCheckBox*>()) {
        if (box->text() == QStringLiteral("Penny Ext Control enabled")) { return box; }
    }
    return nullptr;
}

const QString kBoardUsesThePins = QStringLiteral(
    "The N2ADR filter board uses these pins to choose the transmit filters, so they stay on. "
    "To use this, turn off Enable N2ADR Filter board on the HL2 I/O tab.");

QPushButton* resetButton(const QWidget& root, const QString& text)
{
    for (QPushButton* button : root.findChildren<QPushButton*>()) {
        if (button->text() == text) { return button; }
    }
    return nullptr;
}

// Keeps every window of a capture off the screen, popups included.
class KeepOffScreen final : public QObject {
public:
    KeepOffScreen() { qApp->installEventFilter(this); }
    ~KeepOffScreen() override { qApp->removeEventFilter(this); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Polish) {
            if (auto* widget = qobject_cast<QWidget*>(watched); widget && widget->isWindow()) {
                widget->setAttribute(Qt::WA_DontShowOnScreen, true);
            }
        }
        return false;
    }
};

} // namespace

class TstOutputPins : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(m_securityDir.isValid());
        AppSettings::setProfileOverride(QStringLiteral("output-pins-%1")
                                            .arg(QCoreApplication::applicationPid()));
    }
    void init()
    {
        AppSettings::instance().setRemoteBackend(nullptr);
        AppSettings::instance().clear();
        AppSettings::instance().setValue(QStringLiteral("SettingsSchemaVersion"), QStringLiteral("7"));
    }
    void cleanupTestCase()
    {
        const QString path = AppSettings::instance().filePath();
        QFile::remove(path);
        QFile::remove(path + QStringLiteral(".bak"));
    }

    // Switch by hand is how it starts; the choice changes nothing saved.
    void theChoiceKeepsEveryTickAndSwitch()
    {
        Bench b;
        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        auto* tab = page.findChild<OcOutputsTab*>();
        QVERIFY(tab->dxByHandForTest()->isChecked());
        QVERIFY(tab->dxCheckboxForTest(8)->isEnabled());
        QVERIFY(!tab->dxReasonVisibleForTest());
        QCheckBox* rx = tick(&page, QStringLiteral("RX DX OUT 7, band 20m"));
        QVERIFY(rx && rx->isHidden());
        tab->dxCheckboxForTest(8)->click();

        b.model.anvelinaDxOutputsMutable().setLabel(7, QStringLiteral("Linear"));
        tab->dxFollowBandForTest()->click();
        QVERIFY(b.model.ocMatrix().dxFollowsBand());
        QVERIFY(!rx->isHidden());
        QCOMPARE(rx->toolTip(), QStringLiteral("RX DX OUT 7 (Linear), band 20m"));
        QVERIFY(!rx->isChecked());
        for (int out = 7; out <= 10; ++out) {
            QVERIFY(!tab->dxCheckboxForTest(out)->isEnabled());
            QVERIFY(OperatorWording::isPlain(tab->dxCheckboxForTest(out)->toolTip()));
            QVERIFY(tab->dxNameFieldForTest(out)->isEnabled());
        }
        QVERIFY(tab->dxReasonVisibleForTest());
        rx->click();
        QVERIFY(b.model.ocMatrix().pinEnabled(Band::Band20m, kOut7, false));

        tab->dxByHandForTest()->click();
        QVERIFY(rx->isHidden());
        QVERIFY(b.model.anvelinaDxOutputs().outputOn(8));
        QVERIFY(b.model.ocMatrix().pinEnabled(Band::Band20m, kOut7, false));

        // And both are there after a restart.
        OcMatrix again;
        again.setMacAddress(kMac);
        tab->dxFollowBandForTest()->click();
        again.load();
        QVERIFY(again.dxFollowsBand());
        QVERIFY(again.pinEnabled(Band::Band20m, kOut7, false));
    }

    // A name longer than its box shows its start, and the tooltip has it all.
    void aLongOutputNameShowsItsStart()
    {
        Bench b;
        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        auto* tab = page.findChild<OcOutputsTab*>();
        QLineEdit* name = tab->dxNameFieldForTest(8);
        const QString whole = QStringLiteral("Six metre preamplifier relay");
        for (QRadioButton* choice : {tab->dxByHandForTest(), tab->dxFollowBandForTest()}) {
            b.model.anvelinaDxOutputsMutable().setLabel(8, QString());
            choice->click();
            b.model.anvelinaDxOutputsMutable().setLabel(8, whole);
            QCOMPARE(name->text(), whole);
            QCOMPARE(name->cursorPosition(), 0);
            QCOMPARE(name->toolTip().section(QLatin1Char('\n'), 0, 0), whole);
        }
        // Editing keeps its place at the end, and leaving shows the start.
        page.show();
        page.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&page));
        for (QWidget* w = name; w != &page; w = w->parentWidget()) {
            if (auto* stack = qobject_cast<QStackedWidget*>(w->parentWidget())) {
                stack->setCurrentWidget(w);
            }
        }
        name->setFocus();
        QTRY_VERIFY(name->hasFocus());
        QTest::keyClick(name, Qt::Key_End);
        QTest::keyClicks(name, QStringLiteral(" 2"));
        QCOMPARE(name->cursorPosition(), whole.size() + 2);
        tab->dxNameFieldForTest(9)->setFocus();
        QCOMPARE(name->cursorPosition(), 0);
        QCOMPARE(b.model.anvelinaDxOutputs().label(8), whole + QStringLiteral(" 2"));
        QVERIFY(name->toolTip().startsWith(whole + QStringLiteral(" 2\n")));
    }

    void anotherRadioHasNoneOfIt()
    {
        Bench b(HPSDRModel::ANAN_G2);
        b.model.ocMatrixMutable().setDxFollowsBand(true);
        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        auto* tab = page.findChild<OcOutputsTab*>();
        QVERIFY(!tab->dxGroupVisibleForTest());
        QVERIFY(tick(&page, QStringLiteral("RX DX OUT 7, band 20m"))->isHidden());
        QVERIFY(tick(&page, QStringLiteral("RX DX OUT 7, SWL band 49m"))->isHidden());
    }

    void theLampsShowWhatIsSent()
    {
        Bench b;
        b.model.ocMatrixMutable().setDxFollowsBand(true);
        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        OcOutputsHfTab* hf = page.findChild<OcOutputsTab*>()->hfTabForTest();
        QVERIFY(!hf->livePinLitForTest(kOut7));
        b.model.reportBandOutputsForTest(0x01, int(Band::Band20m), false);
        b.model.reportDxOutputsForTest(0x12);
        QVERIFY(hf->livePinLitForTest(kOut7));
        QVERIFY(!hf->livePinLitForTest(kOut7 + 1));
        QVERIFY(hf->livePinLitForTest(kOut10));
        b.model.setConnectionStateForTest(ConnectionState::Disconnected);
        QVERIFY(!hf->livePinLitForTest(kOut7));
    }

    // It can switch an amplifier, so it waits as the TX pins do.
    void theChoiceWaitsWhileOnTheAir()
    {
        Bench b;
        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        auto* tab = page.findChild<OcOutputsTab*>();
        QTRY_VERIFY(tab->dxFollowBandForTest()->isEnabled());
        b.key(true);
        QTRY_VERIFY(!tab->dxFollowBandForTest()->isEnabled());
        QCOMPARE(tab->dxFollowBandForTest()->toolTip(), RadioModel::onAirReason());
        b.key(false);
        QTRY_VERIFY(tab->dxFollowBandForTest()->isEnabled());
    }

    // Everything on the pin tabs that reaches a transmit pin waits, with the
    // reason, until the relays have settled after the key.
    void theTransmitPinsAndResetsWaitWhileOnTheAir()
    {
        Bench b;
        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        auto* tab = page.findChild<OcOutputsTab*>();
        const auto closing = [&] {
            QList<QWidget*> all;
            for (OcAmpPins* pins : {tab->hfTabForTest()->ampPins(), tab->swlTabForTest()->ampPins()}) {
                all << pins->boxForTest(1, false) << pins->boxForTest(1, true);
            }
            all << resetButton(page, QStringLiteral("Reset OC defaults"))
                << resetButton(page, QStringLiteral("Reset SWL OC pins"))
                << tab->dxFollowBandForTest() << tab->dxByHandForTest();
            // The box that says which key-down switches a pin, and the
            // outputs' master switch.
            for (QGroupBox* box : tab->hfTabForTest()->findChildren<QGroupBox*>()) {
                if (box->title() == QStringLiteral("TX Pin Action mapping")) { all << box; }
            }
            for (QCheckBox* box : tab->hfTabForTest()->findChildren<QCheckBox*>()) {
                if (box->text() == QStringLiteral("Penny Ext Control enabled")) { all << box; }
            }
            return all;
        }();
        QCOMPARE(closing.size(), 10);
        for (QWidget* w : closing) { QVERIFY(w && w->isEnabled()); }
        QCheckBox* const tx = tick(&page, QStringLiteral("TX OC pin 1, band 20m"));
        QCheckBox* const rx = tick(&page, QStringLiteral("RX OC pin 1, band 20m"));
        QCheckBox* const action = tick(tab->hfTabForTest(), QStringLiteral("Pin 1: Tune"));
        QVERIFY(tx && rx && action && tx->isEnabled() && action->isEnabled());
        const auto actionBefore = b.model.ocMatrix().pinAction(OcGroup::Hf, 0);
        QVERIFY(actionBefore != OcMatrix::TXPinAction::Tune);
        b.key(true);
        for (QWidget* w : closing) {
            QTRY_VERIFY(!w->isEnabled());
            QCOMPARE(w->toolTip(), RadioModel::onAirReason());
        }
        QVERIFY(!tx->isEnabled());
        QVERIFY(rx->isEnabled());   // a receive pin does not move on transmit
        action->click();
        QCOMPARE(b.model.ocMatrix().pinAction(OcGroup::Hf, 0), actionBefore);
        b.key(false);
        // Never open while the station itself would still refuse.
        if (b.model.stationOnAirRefusal(nullptr)) { QVERIFY(!tx->isEnabled()); }
        QTRY_VERIFY(!b.model.stationOnAirRefusal(nullptr));
        for (QWidget* w : closing) { QTRY_VERIFY(w->isEnabled()); }
        QVERIFY(tx->isEnabled());
        action->click();
        QCOMPARE(b.model.ocMatrix().pinAction(OcGroup::Hf, 0), OcMatrix::TXPinAction::Tune);
    }

    void theResetsClearTheAmpPinsAndSaySo()
    {
        Bench b;
        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        OcMatrix& oc = b.model.ocMatrixMutable();
        oc.setAmpPin(OcMatrix::PinGroup::Hf, 1, true, true);
        oc.setAmpPin(OcMatrix::PinGroup::Swl, 2, true, true);
        oc.setAmpPin(OcMatrix::PinGroup::Swl, 2, false, true);
        QPushButton* const hf = resetButton(page, QStringLiteral("Reset OC defaults"));
        QPushButton* const swl = resetButton(page, QStringLiteral("Reset SWL OC pins"));
        for (QPushButton* button : {hf, swl}) {
            QVERIFY2(button->toolTip().contains(QStringLiteral("amp pins")),
                     qPrintable(button->toolTip()));
        }
        swl->click();
        QVERIFY(!oc.ampPin(OcMatrix::PinGroup::Swl, 2, true));
        QVERIFY(!oc.ampPin(OcMatrix::PinGroup::Swl, 2, false));
        QVERIFY(oc.ampPin(OcMatrix::PinGroup::Hf, 1, true));

        // The question answered after the radio went on the air: nothing.
        QStringList asked;
        bool keyIt = true;
        QTimer answer;
        connect(&answer, &QTimer::timeout, &page, [&] {
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if (box == nullptr) { return; }
            asked << box->text();
            if (QAbstractButton* yes = box->button(QMessageBox::Yes)) {
                if (keyIt) { b.key(true); }
                yes->click();
            } else {
                box->accept();
            }
        });
        answer.start(5);
        hf->click();
        QCOMPARE(asked.size(), 2);
        QVERIFY(asked.first().contains(QStringLiteral("amp pins")));
        QVERIFY(asked.last().contains(RadioModel::onAirReason()));
        QVERIFY(oc.ampPin(OcMatrix::PinGroup::Hf, 1, true));
        b.key(false);
        QTRY_VERIFY(hf->isEnabled());
        keyIt = false;
        hf->click();
        QVERIFY(!oc.ampPin(OcMatrix::PinGroup::Hf, 1, true));
    }

    void aRemoteWindowsTicksReachTheCore()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
        QVERIFY(s.connectWithTransmit());
        QCOMPARE(s.client->capabilities().outputPinsVersion, 1);
        const OcMatrix& oc = s.core.model.ocMatrix();
        s.proxy.setValue(hw(QStringLiteral("oc/dx/followBand")), QStringLiteral("True"));
        s.proxy.setValue(hw(QStringLiteral("oc/dx/tx/20m/out10")), QStringLiteral("True"));
        s.proxy.setValue(hw(QStringLiteral("oc/dx/actions/out10/action")), QStringLiteral("tune"));
        s.proxy.setValue(hw(QStringLiteral("oc/rx/31m/pin7")), QStringLiteral("True"));
        QTRY_VERIFY(oc.dxFollowsBand() && oc.pinEnabled(Band::Band20m, kOut10, true));
        QTRY_COMPARE(int(oc.maskFor(Band::Band31m, /*tx=*/false)), 0x40);
        QTRY_COMPARE(oc.pinAction(OcGroup::Hf, kOut10), OcMatrix::TXPinAction::Tune);
        // The lamps come back.
        s.core.model.reportDxOutputsForTest(0x10);
        QTRY_COMPARE(s.window.dxOutputsByte(), 0x10);

        // On the air a transmit tick and the choice wait; a hand switch and
        // an action are taken, as before.
        s.core.key(true);
        QTRY_VERIFY(s.window.isCoreOnAir());
        QSignalSpy refused(&s.proxy, &SettingsProxy::valueRejected);
        s.proxy.setValue(hw(QStringLiteral("oc/dx/tx/20m/out10")), QStringLiteral("False"));
        QTRY_COMPARE(refused.count(), 1);
        s.proxy.setValue(hw(QStringLiteral("oc/dx/followBand")), QStringLiteral("False"));
        QTRY_COMPARE(refused.count(), 2);
        QVERIFY(oc.dxFollowsBand());
        QVERIFY(StationServer::isTransmitSettingKeyTakenOnAir(
            hw(QStringLiteral("oc/dx/actions/out7/action"))));
        QVERIFY(!StationServer::isTransmitSettingKeyAcceptedOffAir(
            hw(QStringLiteral("oc/dx/out7/enabled"))));
        s.core.key(false);
        QTRY_VERIFY(!s.window.isCoreOnAir());
    }

    void aRemoteWindowShowsTheCores()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/false);
        s.settings.setValue(hw(QStringLiteral("oc/dx/followBand")), QStringLiteral("True"));
        s.settings.setValue(hw(QStringLiteral("oc/dx/rx/20m/out7")), QStringLiteral("True"));
        QVERIFY(s.connectWithPages());
        HardwarePage page(&s.window);
        page.setTransmitSettingsPermittedAt(8, true, QString());
        auto* tab = page.findChild<OcOutputsTab*>();
        QTRY_VERIFY(tab->dxFollowBandForTest()->isChecked());
        QVERIFY(tab->dxFollowBandForTest()->isEnabled());
        QCheckBox* rx = tick(&page, QStringLiteral("RX DX OUT 7, band 20m"));
        QTRY_VERIFY(!rx->isHidden() && rx->isChecked());
        rx->click();
        QTRY_COMPARE(s.settings.value(hw(QStringLiteral("oc/dx/rx/20m/out7"))).toString(),
                     QStringLiteral("False"));
        tab->dxByHandForTest()->click();
        QTRY_COMPARE(s.settings.value(hw(QStringLiteral("oc/dx/followBand"))).toString(),
                     QStringLiteral("False"));
    }

    void anOlderCoreLeavesTheChoiceDisabledWithTheReason()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/false);
        s.coreEnd->setRewritesIncoming(withoutOutputPins);
        QVERIFY(s.connectWithPages());
        QCOMPARE(s.client->capabilities().outputPinsVersion, 0);
        HardwarePage page(&s.window);
        page.setTransmitSettingsPermittedAt(8, true, QString());
        auto* tab = page.findChild<OcOutputsTab*>();
        QCheckBox* const penny = pennyBox(page);   // saved there, and not used
        QVERIFY(!penny->isEnabled());
        QVERIFY(OperatorWording::isPlain(penny->toolTip()));
        QVERIFY(penny->toolTip().contains(QStringLiteral("Update the Core")));
        const QString reason = IStationLink::outputPinsUnavailableReason();
        QVERIFY(OperatorWording::isPlain(reason));
        for (QRadioButton* choice : {tab->dxByHandForTest(), tab->dxFollowBandForTest()}) {
            QVERIFY(!choice->isEnabled());
            QCOMPARE(choice->toolTip(), reason);
        }
        QVERIFY(tab->dxByHandForTest()->isChecked());
    }

    void ampStartsClosedAndOpensWithATick()
    {
        Bench b;
        TxApplet applet(&b.model);
        QPushButton* const amp = applet.ampButton();
        QVERIFY(amp && !amp->isHidden());
        QVERIFY(!amp->isEnabled() && !amp->isChecked());
        QCOMPARE(amp->toolTip(), b.model.outputAmpUnavailableReason());
        QVERIFY(OperatorWording::isPlain(amp->toolTip()));

        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        OcAmpPins* const pins = page.findChild<OcOutputsTab*>()->hfTabForTest()->ampPins();
        QVERIFY(pins->boxForTest(kOut7, true)->isHidden());
        pins->boxForTest(1, true)->click();
        QVERIFY(b.model.ocMatrix().ampPin(OcMatrix::PinGroup::Hf, 1, true));
        QVERIFY(amp->isEnabled() && !amp->isChecked());
        QVERIFY(OperatorWording::isPlain(amp->toolTip()));
        amp->click();
        QVERIFY(amp->isChecked() && b.model.ocMatrix().ampOn());

        // A second row in a container shows and works the same button.
        QWidget host;
        TxKeyingSection* const copy = applet.createKeyingSection(&host);
        QVERIFY(copy->ampButton()->isChecked() && copy->ampButton()->isEnabled());
        copy->ampButton()->click();
        QVERIFY(!amp->isChecked());
        amp->click();

        // A toggle by software, as a screen reader's, is a press too.
        amp->toggle();
        QVERIFY(!amp->isChecked() && !b.model.ocMatrix().ampOn());
        copy->ampButton()->setChecked(true);
        QVERIFY(amp->isChecked() && copy->ampButton()->isChecked() && b.model.ocMatrix().ampOn());
        // The model's own change only shows.
        QSignalSpy asked(amp, &QPushButton::toggled);
        QCOMPARE(b.model.requestOutputAmp(false), QString());
        QVERIFY(!amp->isChecked() && !copy->ampButton()->isChecked());
        QCOMPARE(asked.count(), 0);
        QCOMPARE(b.model.requestOutputAmp(true), QString());

        // Unticking the last pin turns it off and closes it.
        pins->boxForTest(1, true)->click();
        QVERIFY(!amp->isEnabled() && !amp->isChecked());
        QVERIFY(!b.model.ocMatrix().ampOn());

        // A tick on DX OUT 7 counts only while it follows the band.
        b.model.ocMatrixMutable().setAmpPin(OcMatrix::PinGroup::Hf, kOut7, true, true);
        QVERIFY(!amp->isEnabled());
        b.model.ocMatrixMutable().setDxFollowsBand(true);
        QVERIFY(amp->isEnabled());
        QVERIFY(!pins->boxForTest(kOut7, true)->isHidden());
    }

    // Shown, grayed with the reason, before a radio connects and on a radio
    // with no output pins.
    void ampIsShownWithTheReasonWhereItCannotWork()
    {
        RadioModel stopped;
        TxApplet before(&stopped);
        QVERIFY(!before.ampButton()->isHidden() && !before.ampButton()->isEnabled());
        QCOMPARE(before.ampButton()->toolTip(),
                 QStringLiteral("Connect to a radio to switch the amplifier pins."));

        RadioModel window(RadioModel::Role::Remote);
        TxApplet remote(&window);
        remote.setTransmitPermitted(true, QString());
        QVERIFY(!remote.ampButton()->isHidden() && !remote.ampButton()->isEnabled());
        QCOMPARE(remote.ampButton()->toolTip(),
                 QStringLiteral("Connect to a Core to switch the amplifier pins."));

        Bench b;
        b.model.setBoardForTest(HPSDRHW::Atlas);
        QCOMPARE(b.model.boardCapabilities().ocOutputCount, 0);
        TxApplet applet(&b.model);
        QVERIFY(!applet.ampButton()->isHidden() && !applet.ampButton()->isEnabled());
        QCOMPARE(applet.ampButton()->toolTip(),
                 QStringLiteral("This radio has no output pins for an amplifier."));
        QVERIFY(OperatorWording::isPlain(applet.ampButton()->toolTip()));
    }

    // AMP's reason names the tab this radio's Setup page has, in the window
    // at the radio and in a remote one.
    void ampNamesTheTabThisRadioHas_data()
    {
        QTest::addColumn<int>("board");
        QTest::addColumn<QString>("tab");
        QTest::newRow("Anvelina") << int(HPSDRHW::OrionMKII) << QStringLiteral("OC Outputs");
        QTest::newRow("Hermes Lite 2") << int(HPSDRHW::HermesLite) << QStringLiteral("Hermes Lite Control");
        QTest::newRow("Hermes Lite 2 RX only")
            << int(HPSDRHW::HermesLiteRxOnly) << QStringLiteral("Hermes Lite Control");
    }

    void ampNamesTheTabThisRadioHas()
    {
        QFETCH(int, board);
        QFETCH(QString, tab);
        const auto kind = static_cast<HPSDRHW>(board);
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/false);
        s.core.model.setBoardForTest(kind);
        QVERIFY(s.connect());
        s.window.setBoardForTest(kind);
        const QString want = QStringLiteral("No output pin is ticked for an amplifier. "
                                            "Tick one in Setup, Hardware Config, %1.").arg(tab);
        for (RadioModel* model : {&s.core.model, &s.window}) {
            QTRY_COMPARE(model->outputAmpUnavailableReason(), want);
            HardwarePage page(model);
            RadioInfo info = anvelina();
            info.boardType = kind;
            page.onCurrentRadioChanged(info);
            QCOMPARE(page.tabTextForTest(HardwarePage::Tab::OcOutputs), tab);
        }
    }

    // Every word on the row, "PULSING..." the longest, at the narrowest docked
    // width. 8 is the border, the padding and a pixel each side.
    void theRowsWordsFitBesideAmp()
    {
        Bench b;
        TxApplet applet(&b.model);
        applet.resize(ContainerWidget::kMinContainerWidth, applet.sizeHint().height());
        applet.show();
        b.model.setTune(true);
        b.model.transmitModel().setTunePulsing(true);
        auto* const row = applet.findChild<TxKeyingSection*>();
        QTRY_COMPARE(row->tuneButton()->text(), QStringLiteral("PULSING..."));
        row->tuneButton()->ensurePolished();
        const QFontMetrics font = row->tuneButton()->fontMetrics();
        if (font.horizontalAdvance(QLatin1Char('i')) == font.horizontalAdvance(QLatin1Char('W'))) {
            b.model.setTune(false);
            QSKIP("No real font here: every letter is a placeholder box of one width.");
        }
        for (QPushButton* button : {row->tuneButton(), row->ampButton(), row->moxButton()}) {
            button->ensurePolished();
            const int words = button->fontMetrics().horizontalAdvance(button->text());
            QVERIFY2(words + 8 <= button->width(),
                     qPrintable(QStringLiteral("%1: %2 of %3").arg(button->text()).arg(words)
                                    .arg(button->width())));
        }
        b.model.setTune(false);
    }

    // Nothing on the air moves it: not the press, not TUNE, not two-tone.
    void ampIsLockedWhileOnTheAir()
    {
        Bench b;
        b.model.ocMatrixMutable().setAmpPin(OcMatrix::PinGroup::Hf, 1, true, true);
        TxApplet applet(&b.model);
        QPushButton* const amp = applet.ampButton();
        for (const bool on : {false, true}) {
            // Once the relays have settled after the last TUNE.
            if (on) { QTRY_COMPARE(b.model.requestOutputAmp(true), QString()); }
            b.key(true);
            QTRY_VERIFY(!amp->isEnabled());
            QCOMPARE(amp->toolTip(), RadioModel::onAirReason());
            QCOMPARE(b.model.requestOutputAmp(!on), RadioModel::onAirReason());
            QCOMPARE(b.model.outputAmpOn(), on);
            b.key(false);
            QTRY_VERIFY(amp->isEnabled());
            QCOMPARE(amp->isChecked(), on);

            b.model.setTune(true);
            QTRY_VERIFY(!amp->isEnabled());
            QCOMPARE(b.model.outputAmpOn(), on);
            // What a crash during TUNE leaves on the disk.
            OcMatrix after;
            after.setMacAddress(kMac);
            after.load();
            QCOMPARE(after.ampOn(), on);
            b.model.setTune(false);
            QTRY_VERIFY(amp->isEnabled());
            QCOMPARE(b.model.outputAmpOn(), on);
        }
    }

    void ampSurvivesARestartAndAReconnect()
    {
        AppSettings& settings = AppSettings::instance();
        {
            Bench b;
            b.model.ocMatrixMutable().setAmpPin(OcMatrix::PinGroup::Swl, 6, false, true);
            QCOMPARE(b.model.requestOutputAmp(true), QString());
            // Another radio's AMP is its own.
            b.model.ocMatrixMutable().setMacAddress(QStringLiteral("AA:BB:CC:DD:EE:22"));
            b.model.ocMatrixMutable().load();
            QVERIFY(!b.model.outputAmpOn() && !b.model.outputAmpInUse());
        }
        QCOMPARE(settings.value(hw(QStringLiteral("oc/amp/on"))).toString(), QStringLiteral("True"));
        Bench again;
        QVERIFY(again.model.outputAmpOn());
        QVERIFY(again.model.ocMatrix().ampPin(OcMatrix::PinGroup::Swl, 6, false));
        // An Anvelina whose only amp pin is a DX output keeps it while its
        // model is not known.
        OcMatrix& oc = again.model.ocMatrixMutable();
        oc.setDxFollowsBand(true);
        oc.setAmpPin(OcMatrix::PinGroup::Hf, kOut7, true, true);
        oc.setAmpPin(OcMatrix::PinGroup::Swl, 6, false, false);
        again.model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
        oc.load();
        QVERIFY(oc.ampOn());
        QVERIFY(!again.model.outputAmpInUse());
    }

    void aRemoteWindowWorksTheCoresAmp()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
        QVERIFY(s.connectWithTransmit());
        TxApplet applet(&s.window);
        applet.setTransmitPermitted(true, QString());
        QPushButton* const amp = applet.ampButton();
        QVERIFY(!amp->isEnabled());
        s.proxy.setValue(hw(QStringLiteral("oc/amp/tx/hf/pin2")), QStringLiteral("True"));
        QTRY_VERIFY(s.window.outputAmpInUse());
        QVERIFY(amp->isEnabled());
        amp->click();
        QTRY_VERIFY(s.core.model.outputAmpOn());
        QTRY_VERIFY(amp->isChecked());

        // Its setting is not a window's to write.
        QSignalSpy refused(&s.proxy, &SettingsProxy::valueRejected);
        s.proxy.setValue(hw(QStringLiteral("oc/amp/on")), QStringLiteral("False"));
        QTRY_COMPARE(refused.count(), 1);
        QVERIFY(s.core.model.outputAmpOn());

        // On the air the Core refuses the press and a transmit tick.
        s.core.key(true);
        QTRY_VERIFY(!amp->isEnabled());
        QSignalSpy told(&s.window, &RadioModel::outputAmpRefused);
        QVERIFY(s.window.stationLink()->requestOutputAmp(false).sent);
        s.proxy.setValue(hw(QStringLiteral("oc/amp/tx/hf/pin3")), QStringLiteral("True"));
        QTRY_COMPARE(refused.count(), 2);
        QVERIFY(s.core.model.outputAmpOn());
        s.core.key(false);
        // The Core refuses a press until the relays have settled.
        QTRY_VERIFY(s.core.model.moxController()->state() == MoxState::Rx);
        QTRY_VERIFY(amp->isEnabled());
        // The radio keeps transmit after its own key until a device takes it
        // (ruling 8.1), so the press is refused with that, as tune power's
        // is, and the button keeps showing the Core's state.
        told.clear();
        amp->click();
        QTRY_COMPARE(told.count(), 1);
        QVERIFY(OperatorWording::isPlain(told.first().at(0).toString()));
        QVERIFY(s.core.model.outputAmpOn() && amp->isChecked());
        // As the panel does once the operator has seen who holds it.
        const qint64 shown = qint64(s.server->transmitHolder()->epoch());
        QVERIFY(s.client->requestTakeTransmit(true, shown, false) != 0);
        QTRY_VERIFY(s.server->transmitHolder()->isHeldBy(
            ClientDeviceIdentity::forThisProfile()->fingerprint()));
        amp->click();
        QTRY_VERIFY(!s.core.model.outputAmpOn());
        QTRY_VERIFY(!amp->isChecked());
    }

    // A device that may not transmit may not switch an amplifier's pins.
    void aWindowWithoutTransmitIsRefused()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
        s.core.model.ocMatrixMutable().setAmpPin(OcMatrix::PinGroup::Hf, 1, true, true);
        s.core.model.setReceiveOnlyStationPolicy(true);
        QVERIFY(s.connect());
        QTRY_VERIFY(s.window.outputAmpInUse());
        QSignalSpy told(&s.window, &RadioModel::outputAmpRefused);
        QCOMPARE(s.window.requestOutputAmp(true), QString());
        QTRY_COMPARE(told.count(), 1);
        QVERIFY(OperatorWording::isPlain(told.first().at(0).toString()));
        QVERIFY(!s.core.model.outputAmpOn());

        TxApplet applet(&s.window);
        applet.setTransmitPermitted(false, QStringLiteral("Another device has transmit."));
        QVERIFY(!applet.ampButton()->isEnabled());
        QCOMPARE(applet.ampButton()->toolTip(), QStringLiteral("Another device has transmit."));
    }

    void anOlderCoreLeavesAmpDisabledWithTheReason()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/false);
        s.coreEnd->setRewritesIncoming(withoutOutputPins);
        QVERIFY(s.connectWithPages());
        const QString reason = IStationLink::outputAmpUnavailableReason();
        QVERIFY(OperatorWording::isPlain(reason));
        TxApplet applet(&s.window);
        applet.setTransmitPermitted(true, QString());
        QVERIFY(!applet.ampButton()->isEnabled());
        QCOMPARE(applet.ampButton()->toolTip(), reason);
        HardwarePage page(&s.window);
        page.setTransmitSettingsPermittedAt(8, true, QString());
        OcAmpPins* const pins = page.findChild<OcOutputsTab*>()->hfTabForTest()->ampPins();
        QVERIFY(!pins->boxForTest(0, false)->isEnabled());
        QCOMPARE(pins->boxForTest(0, false)->toolTip(), reason);
    }

    // A PA gain calibration holds the pins off: AMP goes gray and unlit with
    // the reason from the first prompt, and comes back as it was.
    void ampIsHeldOffDuringACalibration()
    {
        for (const bool on : {false, true}) {
            Bench b;
            b.loadPaProfiles();
            b.model.ocMatrixMutable().setAmpPin(OcMatrix::PinGroup::Hf, 1, true, true);
            TxApplet applet(&b.model);
            QPushButton* const amp = applet.ampButton();
            if (on) { amp->click(); }
            QCOMPARE(amp->isChecked(), on);
            QCOMPARE(b.model.requestStartPaGainCalibration({Band::Band40m}), QString());
            QVERIFY(!amp->isEnabled() && !amp->isChecked());
            QCOMPARE(amp->toolTip(), kCalibrating);
            QVERIFY(OperatorWording::isPlain(amp->toolTip()));
            b.model.requestPaGainCalibrationGo();
            QTRY_VERIFY(b.model.isTune());
            QCOMPARE(amp->toolTip(), kCalibrating);
            QVERIFY(!amp->isEnabled() && !amp->isChecked());
            QCOMPARE(b.model.ocMatrix().ampOn(), on);
            b.model.requestPaGainCalibrationStop();
            QTRY_VERIFY(amp->isEnabled());
            QCOMPARE(amp->isChecked(), on);
        }
        // With no amp pin ticked nothing about the button changes.
        AppSettings::instance().clear();
        Bench plain;
        plain.loadPaProfiles();
        TxApplet applet(&plain.model);
        const QString before = applet.ampButton()->toolTip();
        QCOMPARE(plain.model.requestStartPaGainCalibration({Band::Band40m}), QString());
        QCOMPARE(applet.ampButton()->toolTip(), before);
        QVERIFY(!applet.ampButton()->isEnabled() && !applet.ampButton()->isChecked());
        plain.model.requestPaGainCalibrationStop();
    }

    void aRemoteWindowsAmpIsHeldOffDuringACalibration()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
        s.core.loadPaProfiles();
        s.core.model.ocMatrixMutable().setAmpPin(OcMatrix::PinGroup::Hf, 1, true, true);
        QCOMPARE(s.core.model.requestOutputAmp(true), QString());
        QVERIFY(s.connectWithTransmit());
        TxApplet applet(&s.window);
        applet.setTransmitPermitted(true, QString());
        QPushButton* const amp = applet.ampButton();
        QTRY_VERIFY(amp->isEnabled() && amp->isChecked());
        QTRY_COMPARE(s.window.paGainCalibrationUnavailableReason(), QString());
        QCOMPARE(s.window.requestStartPaGainCalibration({Band::Band40m}), QString());
        QTRY_VERIFY(!amp->isEnabled() && !amp->isChecked());
        QCOMPARE(amp->toolTip(), kCalibrating);
        // A press that reaches the Core all the same: refused, with why.
        QSignalSpy told(s.client.get(), &StationClient::commandResult);
        const auto asked = s.window.stationLink()->requestOutputAmp(false);
        QVERIFY(asked.sent);
        const auto answer = [&]() -> QVariantList {
            for (const QVariantList& one : told) {
                if (one.at(0).toUInt() == asked.commandId) { return one; }
            }
            return {};
        };
        QTRY_VERIFY(!answer().isEmpty());
        QVERIFY(!answer().at(1).toBool());
        QCOMPARE(answer().at(2).toString(), kCalibrating);
        QVERIFY(s.core.model.ocMatrix().ampOn());
        s.window.requestPaGainCalibrationStop();
        QTRY_VERIFY(amp->isEnabled() && amp->isChecked());
    }

    // The Amp pins boxes and the resets close with the reason from the first
    // prompt, and open again when the pins are let go.
    void theAmpPinBoxesWaitForACalibration()
    {
        Bench b;
        b.loadPaProfiles();
        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        auto* tab = page.findChild<OcOutputsTab*>();
        tab->dxFollowBandForTest()->click();
        QList<QWidget*> closing;
        for (OcAmpPins* pins : {tab->hfTabForTest()->ampPins(), tab->swlTabForTest()->ampPins()}) {
            for (const bool tx : {false, true}) {
                for (int pin = 0; pin < OcMatrix::kAllPinCount; ++pin) {
                    closing << pins->boxForTest(pin, tx);
                }
            }
        }
        closing << resetButton(page, QStringLiteral("Reset OC defaults"))
                << resetButton(page, QStringLiteral("Reset SWL OC pins"));
        QCheckBox* const box = tab->hfTabForTest()->ampPins()->boxForTest(1, true);
        box->click();
        for (QWidget* w : closing) { QVERIFY(w->isEnabled()); }
        QCOMPARE(b.model.requestStartPaGainCalibration({Band::Band40m}), QString());
        QVERIFY(!b.model.isTune());
        for (QWidget* w : closing) {
            QVERIFY(!w->isEnabled());
            QCOMPARE(w->toolTip(), kTicksHeld);
        }
        QVERIFY(OperatorWording::isPlain(kTicksHeld));
        QCheckBox* const tx = tick(&page, QStringLiteral("TX OC pin 1, band 20m"));
        QVERIFY(tx->isEnabled());   // no amp pin of its own
        b.model.requestPaGainCalibrationStop();
        for (QWidget* w : closing) { QTRY_VERIFY(w->isEnabled()); }
        box->click();
        QVERIFY(!b.model.ocMatrix().ampPin(OcMatrix::PinGroup::Hf, 1, true));
    }

    // So do the DX output choice and the hand switches, in either choice.
    // The names stay open.
    void theDxOutputsWaitForACalibration()
    {
        for (const bool followsBand : {false, true}) {
            Bench b;
            b.loadPaProfiles();
            HardwarePage page(&b.model);
            page.onCurrentRadioChanged(anvelina());
            auto* tab = page.findChild<OcOutputsTab*>();
            (followsBand ? tab->dxFollowBandForTest() : tab->dxByHandForTest())->click();
            QList<QWidget*> closing{tab->dxByHandForTest(), tab->dxFollowBandForTest()};
            QList<QWidget*> switches{resetButton(page, QStringLiteral("All on")),
                                     resetButton(page, QStringLiteral("All off"))};
            for (int out = 7; out <= 10; ++out) { switches << tab->dxCheckboxForTest(out); }
            for (QWidget* w : closing) { QVERIFY(w->isEnabled()); }
            for (QWidget* w : switches) { QCOMPARE(w->isEnabled(), !followsBand); }
            QCOMPARE(b.model.requestStartPaGainCalibration({Band::Band40m}), QString());
            for (QWidget* w : closing + switches) {
                QVERIFY(!w->isEnabled());
                QCOMPARE(w->toolTip(), kTicksHeld);
            }
            QVERIFY(tab->dxNameFieldForTest(7)->isEnabled());
            b.model.requestPaGainCalibrationStop();
            for (QWidget* w : closing) { QTRY_VERIFY(w->isEnabled()); }
            for (QWidget* w : switches) {
                QTRY_COMPARE(w->isEnabled(), !followsBand);
                QVERIFY(w->toolTip() != kTicksHeld);
            }
        }
    }

    // An output on by hand with an amp tick is off at the radio meanwhile.
    // Its box keeps the choice, and the page says why, here and in a remote
    // window. Without such an output the page says nothing more.
    void thePageSaysWhenACalibrationHoldsAHandSwitchedOutputOff()
    {
        const auto noteOf = [](OcOutputsTab* tab) {
            for (QLabel* label : tab->findChildren<QLabel*>()) {
                if (label->text() == kTicksHeld) { return !label->isHidden(); }
            }
            return false;
        };
        for (const bool ticked : {true, false}) {
            StepAttenuatorController att;   // a Core with it takes the DX outputs
            Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
            s.core.model.setStepAttController(&att);
            s.core.loadPaProfiles();
            OcMatrix& oc = s.core.model.ocMatrixMutable();
            oc.setDxFollowsBand(false);
            for (const int out : {0, 1, 2, 3}) {
                for (const bool tx : {false, true}) {
                    oc.setAmpPin(OcMatrix::PinGroup::Hf, OcMatrix::kPinCount + out, tx,
                                 ticked && out == 0);
                }
            }
            AnvelinaDxOutputs& dx = s.core.model.anvelinaDxOutputsMutable();
            dx.setAll(false);
            dx.setOutputOn(7, true);
            dx.setOutputOn(8, true);
            QVERIFY(s.connectWithTransmit());
            s.window.alexAntennaFacade()->setWindowAvailability(true, {});
            HardwarePage here(&s.core.model);
            here.onCurrentRadioChanged(anvelina());
            HardwarePage there(&s.window);
            auto* hereTab = here.findChild<OcOutputsTab*>();
            auto* thereTab = there.findChild<OcOutputsTab*>();
            // The window's own copies, as its reload timer reads them.
            s.window.ocMatrixMutable().setMacAddress(kMac);
            s.window.ocMatrixMutable().load();
            s.window.anvelinaDxOutputsMutable().setMacAddress(kMac);
            s.window.anvelinaDxOutputsMutable().load();
            s.window.setConnectionStateForTest(ConnectionState::Connected);
            QTRY_VERIFY2(thereTab->dxCheckboxForTest(7)->isEnabled(),
                         qPrintable(thereTab->dxCheckboxForTest(7)->toolTip()));
            QTRY_VERIFY(thereTab->dxCheckboxForTest(7)->isChecked());
            QVERIFY(!noteOf(hereTab) && !noteOf(thereTab));
            QCOMPARE(int(dx.wireByte()), 0x06);
            QCOMPARE(s.core.model.requestStartPaGainCalibration({Band::Band40m}), QString());
            QCOMPARE(int(dx.wireByte()), ticked ? 0x04 : 0x06);
            QTRY_VERIFY(!thereTab->dxCheckboxForTest(7)->isEnabled());
            for (OcOutputsTab* tab : {hereTab, thereTab}) {
                QVERIFY(tab->dxCheckboxForTest(7)->isChecked());
                QTRY_COMPARE(noteOf(tab), ticked);
            }
            s.core.model.requestPaGainCalibrationStop();
            QTRY_COMPARE(int(dx.wireByte()), 0x06);
            for (OcOutputsTab* tab : {hereTab, thereTab}) { QTRY_VERIFY(!noteOf(tab)); }
        }
    }

    void aRemoteWindowsDxChangesWaitForACalibration()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
        s.core.loadPaProfiles();
        s.core.model.ocMatrixMutable().setDxFollowsBand(true);
        QVERIFY(s.connectWithTransmit());
        s.window.alexAntennaFacade()->setWindowAvailability(true, {});
        HardwarePage page(&s.window);
        auto* tab = page.findChild<OcOutputsTab*>();
        QTRY_VERIFY(tab->dxByHandForTest()->isEnabled());
        QCOMPARE(s.core.model.requestStartPaGainCalibration({Band::Band40m}), QString());
        QTRY_VERIFY(!tab->dxByHandForTest()->isEnabled());
        QCOMPARE(tab->dxByHandForTest()->toolTip(), kTicksHeld);
        QVERIFY(!tab->dxCheckboxForTest(7)->isEnabled());

        const QString choice = hw(QStringLiteral("oc/dx/followBand"));
        const QString out7 = hw(QStringLiteral("oc/dx/out7/enabled"));
        QSignalSpy refused(&s.window, &RadioModel::sliceAddRejected);
        s.proxy.setValue(choice, QStringLiteral("False"));
        QTRY_COMPARE(refused.count(), 1);
        s.proxy.remove(choice);
        QTRY_COMPARE(refused.count(), 2);
        s.proxy.setValue(out7, QStringLiteral("True"));
        QTRY_COMPARE(refused.count(), 3);
        for (const QVariantList& one : refused) {
            QCOMPARE(one.value(0).toString(), kTicksHeld);
        }
        s.proxy.setValue(hw(QStringLiteral("oc/dx/out7/label")), QStringLiteral("Linear"));
        QTRY_COMPARE(s.core.model.anvelinaDxOutputs().label(7), QStringLiteral("Linear"));
        QCOMPARE(refused.count(), 3);
        QVERIFY(s.core.model.ocMatrix().dxFollowsBand());
        QVERIFY(!s.core.model.anvelinaDxOutputs().outputOn(7));

        s.core.model.requestPaGainCalibrationStop();
        QTRY_VERIFY(tab->dxByHandForTest()->isEnabled());
        QTRY_VERIFY(!s.core.model.ocMatrix().ampHeldOff());
        s.proxy.setValue(choice, QStringLiteral("False"));
        QTRY_VERIFY(!s.core.model.ocMatrix().dxFollowsBand());
        s.proxy.setValue(out7, QStringLiteral("True"));
        QTRY_VERIFY(s.core.model.anvelinaDxOutputs().outputOn(7));
    }

    // The machine with the radio refuses it, also from a window that does
    // not gray the boxes.
    void aRemoteWindowsTicksWaitForACalibration()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
        s.core.loadPaProfiles();
        s.core.model.ocMatrixMutable().setAmpPin(OcMatrix::PinGroup::Hf, 1, true, true);
        s.core.model.ocMatrixMutable().setAmpPin(OcMatrix::PinGroup::Swl, 1, false, true);
        QVERIFY(s.connectWithTransmit());
        s.window.alexAntennaFacade()->setWindowAvailability(true, {});
        HardwarePage page(&s.window);
        auto* tab = page.findChild<OcOutputsTab*>();
        QCheckBox* const box = tab->hfTabForTest()->ampPins()->boxForTest(1, false);
        QTRY_VERIFY(box->isEnabled());
        QCOMPARE(s.core.model.requestStartPaGainCalibration({Band::Band40m}), QString());
        QTRY_VERIFY(!box->isEnabled());
        QCOMPARE(box->toolTip(), kTicksHeld);
        QPushButton* const reset = resetButton(page, QStringLiteral("Reset OC defaults"));
        QVERIFY(!reset->isEnabled());

        QSignalSpy refused(&s.window, &RadioModel::sliceAddRejected);
        s.proxy.setValue(hw(QStringLiteral("oc/amp/tx/hf/pin2")), QStringLiteral("False"));
        QTRY_COMPARE(refused.count(), 1);
        s.proxy.setValue(hw(QStringLiteral("oc/amp/rx/swl/pin2")), QStringLiteral("False"));
        QTRY_COMPARE(refused.count(), 2);
        s.proxy.remove(hw(QStringLiteral("oc/amp/tx/hf/pin2")));
        QTRY_COMPARE(refused.count(), 3);
        for (const QVariantList& one : refused) {
            QCOMPARE(one.value(0).toString(), kTicksHeld);
        }
        const OcMatrix& oc = s.core.model.ocMatrix();
        QVERIFY(oc.ampPin(OcMatrix::PinGroup::Hf, 1, true));
        QVERIFY(oc.ampPin(OcMatrix::PinGroup::Swl, 1, false));

        s.core.model.requestPaGainCalibrationStop();
        QTRY_VERIFY(box->isEnabled());
        QTRY_VERIFY(!oc.ampHeldOff());
        s.proxy.setValue(hw(QStringLiteral("oc/amp/tx/hf/pin2")), QStringLiteral("False"));
        QTRY_VERIFY(!oc.ampPin(OcMatrix::PinGroup::Hf, 1, true));
    }

    // "Penny Ext Control enabled" on a Hermes Lite 2 with the N2ADR filter
    // board: grayed out, and an old unticked value switches nothing off.
    void theN2adrBoardKeepsItsPins()
    {
        AppSettings::instance().setValue(hw(QStringLiteral("penny/extCtrlEnabled")),
                                         QStringLiteral("False"));
        AppSettings::instance().setValue(hw(QStringLiteral("hl2IoBoard/n2adrFilter")),
                                         QStringLiteral("True"));
        Bench b(HPSDRModel::HERMESLITE);
        b.model.setBoardForTest(HPSDRHW::HermesLite);
        b.model.ocMatrixMutable().setPin(Band::Band20m, 3, true, true);
        HardwarePage page(&b.model);
        page.onCurrentRadioChanged(anvelina());
        QCheckBox* const penny = pennyBox(page);
        auto* board = page.findChild<Hl2IoBoardTab*>();
        QCheckBox* n2adr = nullptr;
        for (QCheckBox* box : board->findChildren<QCheckBox*>()) {
            if (box->text() == QStringLiteral("Enable N2ADR Filter board")) { n2adr = box; }
        }
        QVERIFY(n2adr && n2adr->isChecked());
        QVERIFY(!penny->isEnabled());
        QCOMPARE(penny->toolTip(), kBoardUsesThePins);
        QVERIFY(OperatorWording::isPlain(kBoardUsesThePins));
        const OcMatrix& oc = b.model.ocMatrix();
        QCOMPARE(int(oc.maskFor(Band::Band20m, true)), 0x08);
        n2adr->click();
        QVERIFY(penny->isEnabled());
        b.model.ocMatrixMutable().setPin(Band::Band20m, 3, true, true);
        QCOMPARE(int(oc.maskFor(Band::Band20m, true)), 0);
        penny->click();
        QCOMPARE(int(oc.maskFor(Band::Band20m, true)), 0x08);
        penny->click();
        n2adr->click();
        QVERIFY(!penny->isEnabled());
        QCOMPARE(int(oc.maskFor(Band::Band20m, true)), 0x08);
    }

    // The Core reads a window's change at once, and on the air once it is
    // back on receive.
    void aRemoteWindowSwitchesTheCoresPinsOff()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
        OcMatrix& oc = s.core.model.ocMatrixMutable();
        oc.setPin(Band::Band20m, 3, false, true);
        QVERIFY(s.connectWithTransmit());
        const auto set = [&s](bool on) {
            s.proxy.setValue(hw(QStringLiteral("penny/extCtrlEnabled")),
                             on ? QStringLiteral("True") : QStringLiteral("False"));
        };
        set(false);
        QTRY_COMPARE(int(oc.maskFor(Band::Band20m, false)), 0);
        set(true);
        QTRY_COMPARE(int(oc.maskFor(Band::Band20m, false)), 0x08);
        s.core.key(true);
        QTRY_VERIFY(s.core.model.isCoreOnAir());
        set(false);
        QTest::qWait(200);
        QCOMPARE(int(oc.maskFor(Band::Band20m, false)), 0x08);
        s.core.key(false);
        QTRY_COMPARE(int(oc.maskFor(Band::Band20m, false)), 0);
    }

    // The window's box follows the Core's, and waits for one that reads it.
    void theWindowsBoxFollowsTheCore()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/false);
        QVERIFY(s.connectWithPages());
        HardwarePage page(&s.window);
        page.onCurrentRadioChanged(anvelina());
        QCheckBox* const penny = pennyBox(page);
        QTRY_VERIFY(penny->isEnabled() && penny->isChecked());
        penny->click();
        QTRY_COMPARE(s.settings.value(hw(QStringLiteral("penny/extCtrlEnabled"))).toString(),
                     QStringLiteral("False"));
        s.settings.setValue(hw(QStringLiteral("penny/extCtrlEnabled")), QStringLiteral("True"));
        QTRY_VERIFY(penny->isChecked());
    }

    // Pictures for a design review, in the black workspace look.
    void captures()
    {
        const QString dir = qEnvironmentVariable("NEREUS_GEAR_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("set NEREUS_GEAR_CAPTURE_DIR to save pictures"); }
        QVERIFY(QDir().mkpath(dir));
        const KeepOffScreen offScreen;
        WorkspacePreview::setEnabledForTest(true);
        applyWorkspacePalette(*qApp);
        const auto save = [&dir](QWidget& w, const QString& name) {
            QTest::qWait(150);
            return w.grab().save(QDir(dir).filePath(name + QStringLiteral(".png")));
        };
        const auto shoot = [&](RadioModel& model, const QString& name, bool whole) {
            SetupDialog dialog(&model);
            dialog.setStationSettingsAvailable(true, QString());
            dialog.selectPage(QStringLiteral("Hardware Config"));
            auto* tab = dialog.findChild<OcOutputsTab*>();
            QVERIFY(tab);
            dialog.findChild<HardwarePage*>()->onCurrentRadioChanged(anvelina());
            for (QWidget* w = tab; w; w = w->parentWidget()) {
                if (auto* tabs = qobject_cast<QTabWidget*>(w->parentWidget()
                                                              ? w->parentWidget()->parentWidget()
                                                              : nullptr)) {
                    tabs->setCurrentWidget(w);
                }
            }
            dialog.show();
            QVERIFY(save(dialog, name));
            if (!whole) { return; }
            tab->resize(dialog.width(), tab->sizeHint().height());
            auto* sub = tab->findChild<QTabWidget*>();
            // The whole of each page, taller than the dialog.
            for (QWidget* inner : {static_cast<QWidget*>(tab->hfTabForTest()),
                                   static_cast<QWidget*>(tab->swlTabForTest())}) {
                const bool swl = inner == tab->swlTabForTest();
                if (sub) { sub->setCurrentIndex(swl ? 1 : 0); }
                QTest::qWait(50);
                inner->setMinimumHeight(inner->sizeHint().height());
                QVERIFY(save(*inner, name + (swl ? QStringLiteral("--swl") : QStringLiteral("--hf"))));
            }
        };
        Bench b;
        AnvelinaDxOutputs& dx = b.model.anvelinaDxOutputsMutable();
        dx.setLabel(7, QStringLiteral("Linear"));
        dx.setLabel(8, QStringLiteral("Six metre preamplifier relay"));
        dx.setOutputOn(8, true);
        shoot(b.model, QStringLiteral("anvelina-by-hand"), true);
        OcMatrix& oc = b.model.ocMatrixMutable();
        oc.setDxFollowsBand(true);
        oc.setPin(Band::Band20m, kOut7, false, true);
        oc.setPin(Band::Band20m, kOut7, true, true);
        oc.setPin(Band::Band40m, kOut10, true, true);
        oc.setPinAction(OcGroup::Hf, kOut10, OcMatrix::TXPinAction::Tune);
        b.model.reportBandOutputsForTest(0x05, int(Band::Band20m), false);
        b.model.reportDxOutputsForTest(0x12);
        shoot(b.model, QStringLiteral("anvelina-follow-band"), true);
        b.model.setConnectionStateForTest(ConnectionState::Disconnected);
        shoot(b.model, QStringLiteral("anvelina-follow-band-stopped"), false);
        b.model.setConnectionStateForTest(ConnectionState::Connected);
        b.key(true);
        QTest::qWait(100);
        shoot(b.model, QStringLiteral("anvelina-follow-band-on-air"), false);
        b.key(false);
        // AMP on the transmit panel: closed, off, on, on the air.
        // At the usual and the narrowest docked width, with the reason the
        // button is closed as the tooltip shows it, and the row alone as
        // narrow as a free-form container goes.
        const auto panel = [&](RadioModel& model, const QString& name) {
            TxApplet applet(&model);
            applet.setTransmitPermitted(true, QString());
            applet.show();
            for (const int width : {340, ContainerWidget::kMinContainerWidth}) {
                applet.resize(width, applet.sizeHint().height());
                QVERIFY(save(applet, QStringLiteral("%1-%2px").arg(name).arg(width)));
            }
            QWidget host;
            TxKeyingSection* const row = applet.createKeyingSection(&host);
            row->resize(ContainerWidget::kFreeMinContainerWidth, row->sizeHint().height());
            host.resize(row->size());
            host.show();
            QVERIFY(save(host, name + QStringLiteral("-row-free-form-120px")));
            if (applet.ampButton()->isEnabled()) { return; }
            applet.resize(340, applet.sizeHint().height());
            QPushButton* const amp = applet.ampButton();
            QToolTip::showText(amp->mapToGlobal(QPoint(0, amp->height())), amp->toolTip(), amp);
            QTest::qWait(400);
            QWidget* tip = nullptr;
            for (QWidget* w : QApplication::topLevelWidgets()) {
                if (w->inherits("QTipLabel")) { tip = w; }
            }
            QVERIFY(tip);
            const QPoint at = amp->mapTo(&applet, QPoint(0, amp->height() + 4));
            QPixmap shot(qMax(applet.width(), at.x() + tip->width() + 4), applet.height());
            shot.fill(Qt::black);
            QPainter painter(&shot);
            painter.drawPixmap(0, 0, applet.grab());
            painter.drawPixmap(at, tip->grab());
            painter.end();
            QVERIFY(shot.save(QDir(dir).filePath(name + QStringLiteral("-reason.png"))));
            QToolTip::hideText();
        };
        {
            RadioModel stopped;
            panel(stopped, QStringLiteral("amp-no-radio"));
            Bench bare;
            bare.model.setBoardForTest(HPSDRHW::Atlas);
            panel(bare.model, QStringLiteral("amp-radio-without-pins"));
        }
        {
            // The resets' words, as their tooltips show them.
            HardwarePage hardware(&b.model);
            hardware.onCurrentRadioChanged(anvelina());
            for (const auto& [button, name] :
                 {std::pair{QStringLiteral("Reset OC defaults"), QStringLiteral("reset-hf-tip")},
                  std::pair{QStringLiteral("Reset SWL OC pins"), QStringLiteral("reset-swl-tip")}}) {
                QToolTip::showText(QPoint(10, 10), resetButton(hardware, button)->toolTip());
                QTest::qWait(400);
                for (QWidget* w : QApplication::topLevelWidgets()) {
                    if (w->inherits("QTipLabel") && w->isVisible()) { QVERIFY(save(*w, name)); }
                }
                QToolTip::hideText();
                QTest::qWait(400);
            }
        }
        panel(b.model, QStringLiteral("amp-no-pin"));
        oc.setAmpPin(OcMatrix::PinGroup::Hf, 1, true, true);
        oc.setAmpPin(OcMatrix::PinGroup::Hf, kOut7, true, true);
        panel(b.model, QStringLiteral("amp-off"));
        QCOMPARE(b.model.requestOutputAmp(true), QString());
        panel(b.model, QStringLiteral("amp-on"));
        shoot(b.model, QStringLiteral("amp-pins-ticked"), true);
        // A calibration with AMP on before it: at its prompt, keyed, after.
        b.loadPaProfiles();
        QCOMPARE(b.model.requestStartPaGainCalibration({Band::Band40m}), QString());
        panel(b.model, QStringLiteral("amp-calibration-prompt"));
        b.model.requestPaGainCalibrationGo();
        QTest::qWait(100);
        panel(b.model, QStringLiteral("amp-calibration-keyed"));
        b.model.requestPaGainCalibrationStop();
        QTRY_VERIFY(b.model.outputAmpOn());
        panel(b.model, QStringLiteral("amp-calibration-over"));
        b.key(true);
        QTest::qWait(100);
        panel(b.model, QStringLiteral("amp-on-air"));
        shoot(b.model, QStringLiteral("amp-pins-on-air"), true);
        b.key(false);
        // Pulsed TUNE, the longest word on the row, beside AMP on.
        QTRY_VERIFY(b.model.moxController()->state() == MoxState::Rx);
        b.model.setTune(true);
        b.model.transmitModel().setTunePulsing(true);
        QTest::qWait(100);
        panel(b.model, QStringLiteral("amp-tune-pulsing"));
        b.model.transmitModel().setTunePulsing(false);
        b.model.setTune(false);
        Bench other(HPSDRModel::ANAN_G2);
        shoot(other.model, QStringLiteral("other-radio"), true);
        Session older(m_securityDir.path(), this, false);
        older.coreEnd->setRewritesIncoming(withoutOutputPins);
        QVERIFY(older.connectWithPages());
        shoot(older.window, QStringLiteral("anvelina-older-core"), true);
        panel(older.window, QStringLiteral("amp-older-core"));
        WorkspacePreview::setEnabledForTest(false);
    }

private:
    QTemporaryDir m_securityDir;
};

QTEST_MAIN(TstOutputPins)
#include "tst_output_pins.moc"
