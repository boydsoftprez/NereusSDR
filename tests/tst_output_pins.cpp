// no-port-check: test-only. NereusSDR-original.
//
// =================================================================
// tests/tst_output_pins.cpp  (NereusSDR)
// =================================================================
//
// Setup > Hardware > OC Outputs: the Anvelina PRO III's DX OUT 7 to 10
// switched by hand or following the band, in this window, in a remote one
// and against an older Core. The bytes themselves are tst_output_pin_wire's.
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
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QTabWidget>
#include <QTemporaryDir>

#include <memory>

#include "OperatorWording.h"
#include "core/AnvelinaDxOutputs.h"
#include "core/AppSettings.h"
#include "core/HardwareProfile.h"
#include "core/MoxController.h"
#include "core/OcMatrix.h"
#include "core/TxChannel.h"
#include "core/accessories/AlexAntennaFacade.h"
#include "core/security/ClientDeviceIdentity.h"
#include "core/security/DeviceStore.h"
#include "core/session/IStationLink.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"
#include "gui/SetupDialog.h"
#include "gui/setup/HardwarePage.h"
#include "gui/setup/hardware/OcOutputsHfTab.h"
#include "gui/setup/hardware/OcOutputsSwlTab.h"
#include "gui/setup/hardware/OcOutputsTab.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/Band.h"
#include "models/RadioModel.h"

using namespace NereusSDR;
using NereusSDR::Test::LoopbackTransport;

namespace {

const QString kMac = QStringLiteral("AA:BB:CC:DD:EE:21");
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

    void aRemoteWindowsTicksReachTheCore()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
        QVERIFY(s.connectWithTransmit());
        QCOMPARE(s.client->capabilities().outputPinsVersion, 1);
        const OcMatrix& oc = s.core.model.ocMatrix();
        s.proxy.setValue(hw(QStringLiteral("oc/dx/followBand")), QStringLiteral("True"));
        s.proxy.setValue(hw(QStringLiteral("oc/dx/tx/20m/out10")), QStringLiteral("True"));
        s.proxy.setValue(hw(QStringLiteral("oc/dx/actions/out10/action")), QStringLiteral("tune"));
        QTRY_VERIFY(oc.dxFollowsBand() && oc.pinEnabled(Band::Band20m, kOut10, true));
        QTRY_COMPARE(oc.pinAction(kOut10), OcMatrix::TXPinAction::Tune);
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
        const QString reason = IStationLink::outputPinsUnavailableReason();
        QVERIFY(OperatorWording::isPlain(reason));
        for (QRadioButton* choice : {tab->dxByHandForTest(), tab->dxFollowBandForTest()}) {
            QVERIFY(!choice->isEnabled());
            QCOMPARE(choice->toolTip(), reason);
        }
        QVERIFY(tab->dxByHandForTest()->isChecked());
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
        oc.setPinAction(kOut10, OcMatrix::TXPinAction::Tune);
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
        Bench other(HPSDRModel::ANAN_G2);
        shoot(other.model, QStringLiteral("other-radio"), true);
        Session older(m_securityDir.path(), this, false);
        older.coreEnd->setRewritesIncoming(withoutOutputPins);
        QVERIFY(older.connectWithPages());
        shoot(older.window, QStringLiteral("anvelina-older-core"), false);
        WorkspacePreview::setEnabledForTest(false);
    }

private:
    QTemporaryDir m_securityDir;
};

QTEST_MAIN(TstOutputPins)
#include "tst_output_pins.moc"
