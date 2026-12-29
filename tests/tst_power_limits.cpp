// no-port-check: test-only. NereusSDR-original.
//
// =================================================================
// tests/tst_power_limits.cpp  (NereusSDR)
// =================================================================
//
// The RF Power and Tune limits for each band: the drive they hold down, a
// band change, the sliders' marks and right-click menu, Setup > Transmit >
// Power's rows, a remote window that sets the Core's, an older Core, and a
// PA gain calibration that puts the operator's limit back. A mock radio and
// loopback only, no RF.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMenu>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QTemporaryDir>

#include "NumberBoxTesting.h"

#include <memory>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/PaGainCalibrationRun.h"
#include "core/PaGainCalibrationService.h"
#include "core/PaProfileManager.h"
#include "core/RadioConnection.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"
#include "gui/SetupDialog.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/TxPowerSection.h"
#include "gui/setup/TransmitSetupPages.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

using namespace NereusSDR;
using NereusSDR::Test::LoopbackTransport;

namespace {

constexpr double k20mHz = 14200000.0;
constexpr double k40mHz = 7150000.0;

class MockConnection : public RadioConnection {
public:
    MockConnection() { setState(ConnectionState::Connected); }
    QList<int> drive;
    void init() override {}
    void connectToRadio(const NereusSDR::RadioInfo&) override {}
    void disconnect() override {}
    void setReceiverFrequency(int, quint64) override {}
    void setTxFrequency(quint64) override {}
    void setActiveReceiverCount(int) override {}
    void setSampleRate(int) override {}
    void setAttenuator(int) override {}
    void setPreamp(bool) override {}
    void setTxDrive(int level) override { drive.append(level); }
    void sendTxIq(const float*, int) override {}
    void setWatchdogEnabled(bool) override {}
    void setAntennaRouting(AntennaRouting) override {}
    void setMox(bool) override {}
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
};

void pump()
{
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
}

// A radio on 20 m with one slice and its PA profiles.
struct Bench {
    RadioModel model;
    MockConnection conn;

    explicit Bench(HPSDRModel radio = HPSDRModel::ANAN_G2)
    {
        model.setHpsdrModelForTest(radio);
        model.injectConnectionForTest(&conn);
        model.setConnectionStateForTest(ConnectionState::Connected);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.moxController()->setMoxCheck({});
        model.setTuneOffSettleMsForTest(0);
        model.addSlice(QStringLiteral("pan-0"));
        slice()->setFrequency(k20mHz);
        slice()->setDspMode(DSPMode::USB);
        if (PaProfileManager* bank = model.paProfileManager()) {
            bank->setMacAddress(QStringLiteral("AA:BB:CC:DD:EE:01"));
            bank->load(radio);
        }
        model.setLastBandForTest(Band::Band20m);
        pump();
    }
    ~Bench() { model.injectConnectionForTest(nullptr); }
    SliceModel* slice() { return model.activeSlice(); }
    TransmitModel& tx() { return model.transmitModel(); }
    // The drive sent for the RF Power slider at `power`.
    int driveAt(int power)
    {
        tx().setPower(power == 0 ? 1 : power - 1);
        tx().setPower(power);
        pump();
        return conn.drive.isEmpty() ? -1 : conn.drive.last();
    }
};

QAction* limitEntry(TxApplet& applet, QMenu& menu, bool tune)
{
    applet.fillPowerLimitMenu(menu, tune);
    return menu.actions().value(0);
}

QAction* choice(QAction* entry, const QString& text)
{
    for (QAction* action : entry->menu()->actions()) {
        if (action->text() == text) { return action; }
    }
    return nullptr;
}

// What a client from before power limits declares, and so what an older
// Core answers.
QByteArray withoutLimits(const QByteArray& wire)
{
    QJsonObject message = QJsonDocument::fromJson(wire).object();
    QJsonObject features = message.value(QStringLiteral("features")).toObject();
    if (!features.contains(QStringLiteral("powerLimits"))) { return wire; }
    features.remove(QStringLiteral("powerLimits"));
    message.insert(QStringLiteral("features"), features);
    return QJsonDocument(message).toJson(QJsonDocument::Compact);
}

struct Session {
    Session(const QString& securityDir, QObject* parent)
        : settings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")))
    {
        settings.setValue(QStringLiteral("SettingsSchemaVersion"), QStringLiteral("7"));
        server = std::make_unique<StationServer>(
            &core.model, settings, NereusSDR::Test::seedUpgradedCoreToken(securityDir));
        client = std::make_unique<StationClient>(&window, &proxy);
        coreEnd = new LoopbackTransport(QStringLiteral("station-end"), parent);
        windowEnd = new LoopbackTransport(QStringLiteral("client-end"), parent);
        coreEnd->linkTo(windowEnd);
    }
    ~Session()
    {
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
    Bench core;
    QTemporaryDir settingsDir;
    AppSettings settings;
    std::unique_ptr<StationServer> server;
    RadioModel window{RadioModel::Role::Remote};
    SettingsProxy proxy;
    std::unique_ptr<StationClient> client;
    LoopbackTransport* coreEnd = nullptr;
    LoopbackTransport* windowEnd = nullptr;
};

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

class TstPowerLimits : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(m_securityDir.isValid()); }
    void init()
    {
        AppSettings::instance().clear();
        AppSettings::instance().setValue(QStringLiteral("SettingsSchemaVersion"), QStringLiteral("7"));
    }

    void offByDefaultAndOnlyEverLowersPower()
    {
        Bench b;
        for (const Band band : kPerBandStateBands) {
            QCOMPARE(b.tx().limitPowerForBand(band), 100);
            QCOMPARE(b.tx().limitTunePowerForBand(band), 100);
        }
        const int at30 = b.driveAt(30);
        const int at40 = b.driveAt(40);
        const int at80 = b.driveAt(80);
        QVERIFY(at30 < at40 && at40 < at80);

        // The drive falls at once, with the slider left where it is.
        QCOMPARE(b.model.requestPowerLimit(false, Band::Band20m, 40), QString());
        pump();
        QCOMPARE(b.conn.drive.last(), at40);
        QCOMPARE(b.tx().power(), 80);
        QCOMPARE(b.driveAt(30), at30);
        QCOMPARE(b.driveAt(80), at40);
        QCOMPARE(b.model.requestPowerLimit(false, Band::Band20m, 100), QString());
        pump();
        QCOMPARE(b.conn.drive.last(), at80);

        QVERIFY(!b.model.requestPowerLimit(false, Band::Band20m, 101).isEmpty());
        QVERIFY(!b.model.requestPowerLimit(true, Band::Band20m, -1).isEmpty());
    }

    void eachBandKeepsItsOwn()
    {
        Bench b;
        QCOMPARE(b.model.requestPowerLimit(false, Band::Band40m, 25), QString());
        QCOMPARE(b.model.requestPowerLimit(true, Band::Band40m, 15), QString());
        QCOMPARE(b.tx().powerLimit(), 100);
        QCOMPARE(b.tx().tunePowerLimit(), 100);
        b.slice()->setFrequency(k40mHz);
        QTRY_COMPARE(b.tx().powerLimit(), 25);
        QCOMPARE(b.tx().tunePowerLimit(), 15);
        b.slice()->setFrequency(k20mHz);
        QTRY_COMPARE(b.tx().powerLimit(), 100);
        QCOMPARE(b.tx().tunePowerLimit(), 100);
    }

    void theSlidersShowTheMarkAndTheMenuSetsIt()
    {
        Bench b;
        TxApplet applet(&b.model);
        applet.resize(280, 500);
        auto* section = applet.findChild<TxPowerSection*>();
        QVERIFY(section);
        PowerLimitSlider* rf = section->rfPowerSlider();
        PowerLimitSlider* tune = section->tunePowerSlider();
        applet.grab();
        QVERIFY(rf->limitMarkRect().isEmpty());
        QVERIFY(tune->limitMarkRect().isEmpty());
        rf->setValue(80);

        {
            QMenu menu;
            QAction* entry = limitEntry(applet, menu, false);
            QCOMPARE(entry->text(), QStringLiteral("Limit on 20m"));
            QVERIFY(entry->isEnabled());
            QVERIFY(choice(entry, QStringLiteral("Off"))->isChecked());
            QVERIFY(choice(entry, QStringLiteral("At the slider's place (80)")));
            choice(entry, QStringLiteral("40"))->trigger();
        }
        QCOMPARE(b.tx().limitPowerForBand(Band::Band20m), 40);
        QCOMPARE(b.tx().limitTunePowerForBand(Band::Band20m), 100);
        QVERIFY(!rf->limitMarkRect().isEmpty());
        QVERIFY(tune->limitMarkRect().isEmpty());
        // The slider stays; the number is what is sent.
        QCOMPARE(rf->value(), 80);
        QCOMPARE(section->rfPowerLabel()->text(), QStringLiteral("40"));
        QVERIFY(rf->toolTip().contains(QStringLiteral("Limited to 40 on 20m.")));
        // The mark moves right with the limit.
        const int markAt40 = rf->limitMarkRect().left();
        QCOMPARE(b.model.requestPowerLimit(false, Band::Band20m, 70), QString());
        QVERIFY(rf->limitMarkRect().left() > markAt40);
        QCOMPARE(section->rfPowerLabel()->text(), QStringLiteral("70"));

        // Another band has no mark, and its own menu.
        b.slice()->setFrequency(k40mHz);
        QTRY_VERIFY(rf->limitMarkRect().isEmpty());
        QMenu menu;
        QAction* entry = limitEntry(applet, menu, true);
        QCOMPARE(entry->text(), QStringLiteral("Limit on 40m"));
        choice(entry, QStringLiteral("10"))->trigger();
        QCOMPARE(b.tx().limitTunePowerForBand(Band::Band40m), 10);
        QVERIFY(!tune->limitMarkRect().isEmpty());
        b.slice()->setFrequency(k20mHz);
        QTRY_VERIFY(!rf->limitMarkRect().isEmpty());
        QVERIFY(tune->limitMarkRect().isEmpty());
    }

    void setupShowsEveryBandAndSetsIt()
    {
        Bench b;
        PowerPage page(&b.model);
        for (const Band band : kPerBandStateBands) {
            for (const char* name : {"rfPowerLimit_%1", "tuneLimit_%1"}) {
                auto* spin = page.findChild<QSpinBox*>(QString::fromLatin1(name).arg(bandKeyName(band)));
                QVERIFY(spin && spin->isEnabled());
                QCOMPARE(spin->text(), QStringLiteral("Off"));
                QVERIFY(OperatorWording::isPlain(spin->toolTip()));
            }
        }
        auto* rf40 = page.findChild<QSpinBox*>(QStringLiteral("rfPowerLimit_40m"));
        auto* tune20 = page.findChild<QSpinBox*>(QStringLiteral("tuneLimit_20m"));
        rf40->setValue(35);
        QCOMPARE(b.tx().limitPowerForBand(Band::Band40m), 35);
        QCOMPARE(rf40->text(), QStringLiteral("35"));
        tune20->setValue(12);
        QCOMPARE(b.tx().tunePowerLimit(), 12);
        // Set from a slider's menu, the row follows.
        QCOMPARE(b.model.requestPowerLimit(false, Band::Band40m, 100), QString());
        QCOMPARE(rf40->text(), QStringLiteral("Off"));
    }

    // Scrolling the page with the pointer over a box moves no limit.
    void theWheelLeavesALimitAloneUntilItsBoxIsPicked()
    {
        Bench b;
        PowerPage page(&b.model);
        auto* rf = page.findChild<QSpinBox*>(QStringLiteral("rfPowerLimit_40m"));
        rf->setValue(35);
        QVERIFY(NumberBoxTesting::activate(page));
        page.setFocus();
        QVERIFY(!rf->hasFocus());
        QCOMPARE(rf->focusPolicy(), Qt::StrongFocus);   // the wheel does not pick it
        NumberBoxTesting::wheelOver(rf);
        QCOMPARE(rf->value(), 35);
        QCOMPARE(b.tx().limitPowerForBand(Band::Band40m), 35);
        rf->setFocus();
        QVERIFY(rf->hasFocus());
        NumberBoxTesting::wheelOver(rf);
        QCOMPARE(rf->value(), 36);
    }

    // The page refreshes when another band's limit moves; a number half
    // typed stays, and the refreshed one shows if it is not entered.
    void aLimitBeingTypedSurvivesARefresh()
    {
        Bench b;
        PowerPage page(&b.model);
        auto* rf = page.findChild<QSpinBox*>(QStringLiteral("rfPowerLimit_40m"));
        auto* other = page.findChild<QSpinBox*>(QStringLiteral("rfPowerLimit_20m"));
        rf->setValue(80);
        QVERIFY(NumberBoxTesting::activate(page));
        NumberBoxTesting::enter(rf);
        QVERIFY(rf->hasFocus());
        QTest::keyClicks(rf, QStringLiteral("3"));
        QCOMPARE(b.model.requestPowerLimit(false, Band::Band20m, 60), QString());
        QCOMPARE(other->value(), 60);
        QCOMPARE(rf->cleanText(), QStringLiteral("3"));
        QTest::keyClicks(rf, QStringLiteral("5"));
        QTest::keyClick(rf, Qt::Key_Return);
        QCOMPARE(b.tx().limitPowerForBand(Band::Band40m), 35);
        // Entered, so the box follows the station again.
        QCOMPARE(b.model.requestPowerLimit(false, Band::Band40m, 70), QString());
        QCOMPARE(rf->value(), 70);
    }

    void theHermesLiteShowsItsDecibels()
    {
        Bench b(HPSDRModel::HERMESLITE);
        PowerPage page(&b.model);
        auto* rf = page.findChild<QSpinBox*>(QStringLiteral("rfPowerLimit_20m"));
        QCOMPARE(rf->maximum(), 90);
        QCOMPARE(rf->text(), QStringLiteral("Off"));
        rf->setValue(60);
        QCOMPARE(rf->text(), QStringLiteral("-2.5 dB"));
        QCOMPARE(b.tx().limitPowerForBand(Band::Band20m), 60);
        rf->setValue(90);
        QCOMPARE(b.tx().limitPowerForBand(Band::Band20m), 100);
    }

    void aRemoteWindowSetsTheCores()
    {
        Session s(m_securityDir.path(), this);
        QVERIFY(!s.window.powerLimitUnavailableReason(false).isEmpty());
        QVERIFY(s.connect());
        QTRY_COMPARE(s.window.powerLimitUnavailableReason(false), QString());
        PowerPage page(&s.window);
        page.setTransmitSettingsPermittedAt(5, true, QString());
        auto* rf20 = page.findChild<QSpinBox*>(QStringLiteral("rfPowerLimit_20m"));
        QVERIFY(rf20->isEnabled());
        rf20->setValue(45);
        QTRY_COMPARE(s.core.tx().limitPowerForBand(Band::Band20m), 45);
        QCOMPARE(s.core.tx().powerLimit(), 45);
        QTRY_COMPARE(s.window.transmitModel().limitPowerForBand(Band::Band20m), 45);
        QTRY_VERIFY(!s.window.powerLimitRequestPending());
        QCOMPARE(rf20->value(), 45);
        // And one set at the Core reaches the window.
        QCOMPARE(s.core.model.requestPowerLimit(true, Band::Band40m, 20), QString());
        auto* tune40 = page.findChild<QSpinBox*>(QStringLiteral("tuneLimit_40m"));
        QTRY_COMPARE(tune40->value(), 20);
        // A receive-only Core, which cannot transmit, takes both from a peer
        // it offers its transmit settings.
        QVERIFY(s.core.model.receiveOnlyStationPolicy());
        QVERIFY(s.client->requestTunePowerForTxBand(33).sent);
        QTRY_COMPARE(s.core.tx().tunePowerForBand(Band::Band20m), 33);
        // A value the Core does not take is told, and changes nothing.
        QSignalSpy refused(&s.window, &RadioModel::powerLimitRefused);
        QCOMPARE(s.window.requestPowerLimit(true, Band::Band40m, 150), QString());
        QTRY_COMPARE(refused.count(), 1);
        QVERIFY(OperatorWording::isPlain(refused.first().first().toString()));
        QCOMPARE(s.core.tx().limitTunePowerForBand(Band::Band40m), 20);
    }

    // Raising a limit, taking it away, or raising the tune power lets the
    // radio send more, so a session without transmit permission is refused.
    void aSessionWithoutTransmitMayNotChangeThePower()
    {
        Session s(m_securityDir.path(), this);
        s.core.model.setReceiveOnlyStationPolicy(false);
        QCOMPARE(s.core.model.requestPowerLimit(false, Band::Band20m, 30), QString());
        s.core.tx().setTunePowerForBand(Band::Band20m, 10);
        QVERIFY(s.connect());
        QVERIFY(!s.client->capabilities().txPermitted);
        QTRY_COMPARE(s.window.powerLimitUnavailableReason(false), QString());
        QSignalSpy refused(&s.window, &RadioModel::powerLimitRefused);
        QCOMPARE(s.window.requestPowerLimit(false, Band::Band20m, 100), QString());
        QTRY_COMPARE(refused.count(), 1);
        QVERIFY(OperatorWording::isPlain(refused.first().first().toString()));
        QCOMPARE(s.core.tx().limitPowerForBand(Band::Band20m), 30);

        // Answered in order, so once the second limit is refused the tune
        // power before it has been too.
        QVERIFY(s.client->requestTunePowerForTxBand(90).sent);
        QCOMPARE(s.window.requestPowerLimit(true, Band::Band20m, 50), QString());
        QTRY_COMPARE(refused.count(), 2);
        QCOMPARE(s.core.tx().tunePowerForBand(Band::Band20m), 10);
    }

    void anOlderCoreLeavesThemDisabledWithTheReason()
    {
        Session s(m_securityDir.path(), this);
        s.coreEnd->setRewritesIncoming(withoutLimits);
        QVERIFY(s.connect());
        QCOMPARE(s.client->capabilities().powerLimitsVersion, 0);
        const QString reason = s.window.powerLimitUnavailableReason(false);
        QVERIFY(OperatorWording::isPlain(reason));
        QVERIFY(reason.contains(QStringLiteral("Update the Core")));
        PowerPage page(&s.window);
        page.setTransmitSettingsPermittedAt(5, true, QString());
        auto* rf20 = page.findChild<QSpinBox*>(QStringLiteral("rfPowerLimit_20m"));
        QVERIFY(!rf20->isEnabled());
        QCOMPARE(rf20->toolTip(), reason);
        // And in the page, not only on hover.
        auto* note = page.findChild<QLabel*>(QStringLiteral("powerLimitsUnavailableNote"));
        QVERIFY(note && !note->isHidden());
        QCOMPARE(note->text(), reason);
        Bench b(HPSDRModel::ANVELINAPRO3);
        PowerPage current(&b.model);
        QVERIFY(current.findChild<QLabel*>(QStringLiteral("powerLimitsUnavailableNote"))->isHidden());
        TxApplet applet(&s.window);
        applet.setTransmitChainSettingsPermitted(true, QString());
        QMenu menu;
        QAction* entry = limitEntry(applet, menu, false);
        QVERIFY(!entry->isEnabled());
        QCOMPARE(entry->toolTip(), reason);
    }

    // The run lifts a Tune limit that is under the power it needs, and puts
    // it back; meanwhile the Tune limits cannot be set, and say why.
    void aCalibrationPutsTheOperatorsLimitBack()
    {
        Bench b(HPSDRModel::ANVELINAPRO3);
        QCOMPARE(b.model.requestPowerLimit(true, Band::Band40m, 5), QString());
        QCOMPARE(b.model.requestPowerLimit(true, Band::Band20m, 60), QString());
        PowerPage page(&b.model);
        auto* tune40 = page.findChild<QSpinBox*>(QStringLiteral("tuneLimit_40m"));
        auto* rf40 = page.findChild<QSpinBox*>(QStringLiteral("rfPowerLimit_40m"));

        PaGainCalibrationService* run = b.model.paGainCalibrationService();
        PaGainCalibrationRun::Timings timings;
        timings.pollMs = 5;
        timings.capMs = 600000;
        timings.pauseMs = 0;
        run->setTimingsForTest(timings);
        QCOMPARE(run->start({Band::Band40m}), QString());
        run->go();
        pump();
        QVERIFY(b.model.isTune());
        QCOMPARE(b.tx().tunePowerLimit(), 100);
        QCOMPARE(b.tx().limitTunePowerForBand(Band::Band40m), 5);
        const QString reason = b.model.requestPowerLimit(true, Band::Band40m, 50);
        QVERIFY(reason.contains(QStringLiteral("calibration")));
        QVERIFY(OperatorWording::isPlain(reason));
        QVERIFY(!tune40->isEnabled());
        QCOMPARE(tune40->toolTip(), reason);
        QVERIFY(rf40->isEnabled());
        run->stop();
        QTRY_VERIFY(!b.model.isTune());
        QTRY_COMPARE(b.tx().limitTunePowerForBand(Band::Band40m), 5);
        QCOMPARE(b.tx().limitTunePowerForBand(Band::Band20m), 60);
        run->answerKeep(false);
        QTRY_VERIFY(tune40->isEnabled());
        QCOMPARE(tune40->value(), 5);
        QCOMPARE(b.tx().tunePowerLimit(), 60);  // back on 20 m
    }

    // The Tune slider's number is the power the run keys at, past the limit.
    void theTuneNumberShowsTheCalibrationsPower()
    {
        Session s(m_securityDir.path(), this);
        QVERIFY(s.connect());
        Bench& b = s.core;
        b.model.setReceiveOnlyStationPolicy(false);
        b.tx().setTunePowerForBand(Band::Band20m, 30);
        QCOMPARE(b.model.requestPowerLimit(true, Band::Band20m, 5), QString());
        TxApplet local(&b.model);
        TxApplet remote(&s.window);
        const auto number = [](TxApplet& applet) {
            return applet.findChild<TxPowerSection*>()->tunePowerLabel()->text();
        };
        QTRY_COMPARE(number(local), QStringLiteral("5"));
        QTRY_COMPARE(number(remote), QStringLiteral("5"));

        PaGainCalibrationService* run = b.model.paGainCalibrationService();
        PaGainCalibrationRun::Timings timings;
        timings.pollMs = 5;
        timings.capMs = 600000;
        timings.pauseMs = 0;
        run->setTimingsForTest(timings);
        QCOMPARE(run->start({Band::Band20m}), QString());
        run->go();
        pump();
        QVERIFY(b.model.isTune());
        const int used = b.tx().tunePowerForBand(Band::Band20m);
        QVERIFY(used > 5);
        QTRY_COMPARE(number(local), QString::number(used));
        QTRY_COMPARE(number(remote), QString::number(used));
        auto* slider = local.findChild<TxPowerSection*>()->tunePowerSlider();
        QVERIFY(slider->toolTip().contains(QStringLiteral("calibration is running")));

        run->stop();
        QTRY_VERIFY(!b.model.isTune());
        run->answerKeep(false);
        QTRY_COMPARE(number(local), QStringLiteral("5"));
        QTRY_COMPARE(number(remote), QStringLiteral("5"));
    }

    // Pictures for a design review, in the black workspace look.
    void captures()
    {
        const QString dir = qEnvironmentVariable("NEREUS_POWER_LIMIT_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("set NEREUS_POWER_LIMIT_CAPTURE_DIR to save pictures"); }
        QVERIFY(QDir().mkpath(dir));
        const KeepOffScreen offScreen;
        WorkspacePreview::setEnabledForTest(true);
        applyWorkspacePalette(*qApp);
        const auto save = [&dir](QWidget& w, const QString& name) {
            QTest::qWait(100);
            return w.grab().save(QDir(dir).filePath(name + QStringLiteral(".png")));
        };
        const auto shootMenu = [&](TxApplet& applet, bool tune, const QString& name) {
            QMenu menu;
            QAction* entry = limitEntry(applet, menu, tune);
            menu.popup(QPoint(0, 0));
            QVERIFY(save(menu, name + QStringLiteral("--menu")));
            if (entry->isEnabled()) {
                entry->menu()->popup(QPoint(0, 0));
                QVERIFY(save(*entry->menu(), name + QStringLiteral("--choices")));
            }
        };
        const auto shootPage = [&](RadioModel& model, const QString& name) {
            SetupDialog dialog(&model);
            dialog.selectPage(QStringLiteral("Power"));
            dialog.show();
            auto* page = dialog.findChild<PowerPage*>();
            QVERIFY(page);
            for (const bool narrow : {false, true}) {
                if (narrow) { dialog.resize(dialog.minimumSize()); }
                QTest::qWait(200);
                if (auto* area = page->findChild<QScrollArea*>()) {
                    area->ensureWidgetVisible(
                        page->findChild<QSpinBox*>(QStringLiteral("tuneLimit_GEN")), 0, 60);
                }
                QVERIFY(save(dialog, name + (narrow ? QStringLiteral("--narrow") : QString())));
            }
        };
        Bench b;
        b.tx().setPower(80);
        b.tx().setTunePowerForBand(Band::Band20m, 30);
        Bench hl2(HPSDRModel::HERMESLITE);
        hl2.model.requestPowerLimit(false, Band::Band20m, 60);
        hl2.model.requestPowerLimit(true, Band::Band40m, 48);
        shootPage(hl2.model, QStringLiteral("setup-power-hermes-lite"));
        Session older(m_securityDir.path(), this);
        older.coreEnd->setRewritesIncoming(withoutLimits);
        QVERIFY(older.connect());
        for (const int width : {260, 340}) {
            TxApplet applet(&b.model);
            applet.resize(width, 640);
            applet.show();
            const QString name = QStringLiteral("transmit-%1").arg(width);
            QVERIFY(save(applet, name + QStringLiteral("-off")));
            shootMenu(applet, false, name + QStringLiteral("-off"));
            b.model.requestPowerLimit(false, Band::Band20m, 40);
            b.model.requestPowerLimit(true, Band::Band20m, 55);
            QVERIFY(save(applet, name + QStringLiteral("-set")));
            shootMenu(applet, false, name + QStringLiteral("-set"));
            shootPage(b.model, QStringLiteral("setup-power-set"));
            b.model.requestPowerLimit(false, Band::Band20m, 100);
            b.model.requestPowerLimit(true, Band::Band20m, 100);
            shootPage(b.model, QStringLiteral("setup-power-off"));
            TxApplet remote(&older.window);
            remote.setTransmitChainSettingsPermitted(true, QString());
            remote.resize(width, 640);
            remote.show();
            QVERIFY(save(remote, name + QStringLiteral("-older-core")));
            shootMenu(remote, false, name + QStringLiteral("-older-core"));
        }
        shootPage(older.window, QStringLiteral("setup-power-older-core"));
        WorkspacePreview::setEnabledForTest(false);
    }

private:
    QTemporaryDir m_securityDir;
};

QTEST_MAIN(TstPowerLimits)
#include "tst_power_limits.moc"
