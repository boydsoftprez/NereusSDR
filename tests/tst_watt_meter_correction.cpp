// tests/tst_watt_meter_correction.cpp  (NereusSDR)
//
// no-port-check: NereusSDR-original test. The watt meter correction for each
// band (PaBandCorrection.h, CalibrationController, RadioModel) and its boxes
// on Setup > PA > Watt Meter, here and in a remote window.
//
// Setting NEREUS_WATT_METER_CAPTURE_DIR saves pictures of the page. No
// window is put on the screen.
//
// Modification history (NereusSDR):
//   2026-12-25 - New test file. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.

#include <QtTest/QtTest>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLoggingCategory>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "NumberBoxTesting.h"

#include <memory>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/CalibrationController.h"
#include "core/ConnectionState.h"
#include "core/PaTelemetryScaling.h"
#include "core/RadioStatus.h"
#include "core/safety/SwrProtectionController.h"
#include "core/session/SessionMessages.h"
#include "core/session/StationCapabilities.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/session/TransmitStateFacade.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/ConnectableRadioModel.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"
#include "gui/SetupDialog.h"
#include "gui/setup/PaSetupPages.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;
using NereusSDR::Test::ConnectableRadioModel;
using NereusSDR::Test::LoopbackTransport;

namespace {

const QString kMac = QStringLiteral("AA:BB:CC:DD:EE:21");
constexpr quint16 kForwardRaw = 1500;
constexpr quint16 kReflectedRaw = 500;
constexpr double k160mHz = 1900000.0;
constexpr double k80mHz = 3700000.0;
constexpr double k20mHz = 14200000.0;

QString paKey(const QString& rest)
{
    return QStringLiteral("hardware/%1/paCalibration/%2").arg(kMac, rest);
}

QString bandKey(const QString& rest)
{
    return paKey(QStringLiteral("bandCorrection/") + rest);
}

std::unique_ptr<RadioModel> makeRadio(HPSDRModel model)
{
    auto radio = std::make_unique<RadioModel>();
    radio->setHpsdrModelForTest(model);
    RadioInfo info;
    info.macAddress = kMac;
    info.boardType = radio->hardwareProfile().effectiveBoard;
    radio->setLastRadioInfoForTest(info);
    radio->setConnectionStateForTest(ConnectionState::Connected);
    radio->addSlice(QStringLiteral("pan-0"));
    CalibrationController& cal = radio->calibrationControllerMutable();
    cal.setMacAddress(kMac);
    cal.load();
    if (cal.paCalProfile().boardClass == PaCalBoardClass::None) {
        cal.setPaCalProfile(PaCalProfile::defaults(paCalBoardClassFor(model)));
    }
    return radio;
}

struct Reading {
    double forward;
    double reflected;
    double swr;
    float protectionSwr;
    float protectionFactor;
};

Reading readingOn(RadioModel& radio, double hz, quint16 reflected = kReflectedRaw)
{
    radio.sliceById(0)->setFrequency(hz);
    radio.handlePaTelemetryForTest(kForwardRaw, reflected, 0, 0, 0, 0);
    const RadioStatus& status = radio.radioStatus();
    return {status.forwardPowerWatts(), status.reflectedPowerWatts(), status.swrRatio(),
            radio.swrProt().measuredSwr(), radio.swrProt().protectFactor()};
}

QDoubleSpinBox* box(const QWidget& page, const char* band)
{
    return page.findChild<QDoubleSpinBox*>(QStringLiteral("wattMeterCorrection%1")
                                               .arg(QLatin1String(band)));
}

QList<QWidget*> controls(const QWidget& page)
{
    QList<QWidget*> all;
    for (int i = 0; i < PaBandCorrection::kBandCount; ++i) {
        if (auto* spin = box(page, bandKeyName(static_cast<Band>(i)).toLatin1().constData())) {
            all.append(spin);
        }
    }
    if (auto* reset = page.findChild<QPushButton*>(QStringLiteral("wattMeterCorrectionReset"))) {
        all.append(reset);
    }
    return all;
}

// What an app or Core without the feature puts on the wire.
QByteArray withoutCorrection(const QByteArray& wire)
{
    QJsonObject message = QJsonDocument::fromJson(wire).object();
    QJsonObject features = message.value(QStringLiteral("features")).toObject();
    if (!features.contains(QStringLiteral("wattMeterCorrection"))) { return wire; }
    features.remove(QStringLiteral("wattMeterCorrection"));
    message.insert(QStringLiteral("features"), features);
    return QJsonDocument(message).toJson(QJsonDocument::Compact);
}

struct Session {
    Session(const QString& securityDir, QObject* parent, bool coreUsesProcessSettings)
        : ownSettings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")))
        , settings(coreUsesProcessSettings ? AppSettings::instance() : ownSettings)
        , core(makeRadio(HPSDRModel::ANVELINAPRO3))
    {
        settings.setValue(QStringLiteral("SettingsSchemaVersion"), QStringLiteral("7"));
        server = std::make_unique<StationServer>(
            core.get(), settings, NereusSDR::Test::seedUpgradedCoreToken(securityDir));
        client = std::make_unique<StationClient>(&window, &proxy);
        coreEnd = new LoopbackTransport(QStringLiteral("station-end"), parent);
        windowEnd = new LoopbackTransport(QStringLiteral("client-end"), parent);
        coreEnd->linkTo(windowEnd);
    }
    ~Session() { AppSettings::instance().setRemoteBackend(nullptr); }
    bool connect()
    {
        QSignalSpy completed(client.get(), &StationClient::handshakeComplete);
        client->startSession(windowEnd, server->token());
        server->acceptTransport(coreEnd);
        if (!completed.wait(30000) && completed.count() != 1) { return false; }
        return QTest::qWaitFor([this] { return client->settingsHygieneAvailable(); }, 30000);
    }
    QString refusal(const QString& key) const
    {
        for (const QByteArray& wire : windowEnd->received()) {
            SessionMessage message;
            if (SessionMessages::decode(wire, &message)
                && message.kind == SessionMessageKind::SettingsReject
                && QString::fromUtf8(message.objectKey) == key) {
                return message.reason;
            }
        }
        return {};
    }
    QTemporaryDir settingsDir;
    AppSettings ownSettings;
    AppSettings& settings;
    std::unique_ptr<RadioModel> core;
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

class TstWattMeterCorrection : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
        QVERIFY(m_securityDir.isValid());
    }

    void init()
    {
        AppSettings::instance().setRemoteBackend(nullptr);
        AppSettings::instance().clear();
        AppSettings::instance().setValue(QStringLiteral("SettingsSchemaVersion"), QStringLiteral("7"));
    }

    void onlyTheAnvelinaStartsCorrected()
    {
        for (int m = static_cast<int>(HPSDRModel::FIRST); m < static_cast<int>(HPSDRModel::LAST); ++m) {
            const auto model = static_cast<HPSDRModel>(m);
            const bool anvelina = model == HPSDRModel::ANVELINAPRO3;
            for (int i = 0; i < PaBandCorrection::kBandCount; ++i) {
                const Band band = static_cast<Band>(i);
                double expected = 1.00;
                if (anvelina && band == Band::Band160m) { expected = 0.91; }
                if (anvelina && band == Band::Band80m) { expected = 0.92; }
                if (anvelina && band == Band::Band40m) { expected = 0.96; }
                QCOMPARE(PaBandCorrection::startingValue(model, band), expected);
            }
        }
        QCOMPARE(CalibrationController().wattMeterCorrection(Band::GEN), 1.00);
    }

    // The same raw reading on 160, 80 and 20 m, against what the radio read
    // before: every number at 1.00.
    void theAnvelinaReadsLowerOn160AndTheSameOn20()
    {
        auto before = makeRadio(HPSDRModel::ANVELINAPRO3);
        for (int i = 0; i < PaBandCorrection::kBandCount; ++i) {
            before->calibrationControllerMutable().setWattMeterCorrection(static_cast<Band>(i), 1.0);
        }
        auto now = makeRadio(HPSDRModel::ANVELINAPRO3);
        const struct { double hz; double k; } bands[] = {
            {k160mHz, 0.91}, {k20mHz, 1.00}, {k80mHz, 0.92}};
        for (const auto& band : bands) {
            const Reading was = readingOn(*before, band.hz);
            const Reading is = readingOn(*now, band.hz);
            QVERIFY(was.forward > 5.0 && was.reflected > 0.5 && was.swr > 1.1);
            QVERIFY(qAbs(is.forward / was.forward - band.k) < 1e-4);
            QVERIFY(qAbs(is.reflected / was.reflected - band.k) < 1e-9);
            QVERIFY(qAbs(is.swr - was.swr) < 1e-4);
            // The raw forward watts, which the phone and PA Values show.
            QVERIFY(qAbs(now->rawForwardPowerWatts(kForwardRaw)
                         - band.k * scaleFwdPowerWatts(HPSDRModel::ANVELINAPRO3, kForwardRaw)) < 1e-9);
        }
    }

    // SWR protection acts on the uncorrected watts, as it did.
    void theSwrProtectionIsUnchanged()
    {
        auto before = makeRadio(HPSDRModel::ANVELINAPRO3);
        before->calibrationControllerMutable().setWattMeterCorrection(Band::Band160m, 1.0);
        auto now = makeRadio(HPSDRModel::ANVELINAPRO3);
        for (RadioModel* radio : {before.get(), now.get()}) {
            radio->swrProt().setEnabled(true);
            radio->swrProt().setLimit(2.0f);
        }
        // The last one repeats: a high SWR has to last before power drops.
        QList<quint16> samples{100, 500, 900};
        samples.append(QList<quint16>(10, 1300));
        for (quint16 reflected : samples) {
            const Reading was = readingOn(*before, k160mHz, reflected);
            const Reading is = readingOn(*now, k160mHz, reflected);
            QCOMPARE(is.protectionSwr, was.protectionSwr);
            QCOMPARE(is.protectionFactor, was.protectionFactor);
        }
        QVERIFY(now->swrProt().protectFactor() < 1.0f);
    }

    // A held reading is announced again on another band, so PA Values and
    // the phone's raw watts follow the band.
    void aBandChangeAnnouncesTheRawReadingAgain()
    {
        auto radio = makeRadio(HPSDRModel::ANVELINAPRO3);
        TransmitState state;
        state.bind(radio.get());
        readingOn(*radio, k160mHz);
        const double on160 = state.forwardRawPowerWatts();
        readingOn(*radio, k20mHz);
        const double on20 = state.forwardRawPowerWatts();
        QVERIFY(on20 > 0.0);
        QVERIFY(qAbs(on160 / on20 - 0.91) < 1e-9);
    }

    void otherRadiosAreUnchanged()
    {
        for (HPSDRModel model : {HPSDRModel::ANAN7000D, HPSDRModel::ANAN_G2, HPSDRModel::HERMESLITE}) {
            auto radio = makeRadio(model);
            const Reading r = readingOn(*radio, k160mHz);
            const double raw = scaleFwdPowerWatts(model, kForwardRaw);
            QCOMPARE(r.forward, double(radio->calibrationController().calibratedFwdPowerWatts(float(raw))));
        }
    }

    // Calibration points changed before the correction existed already
    // correct the meter; changing them afterwards does not alter it.
    void changedCalibrationPointsKeepItAtOne()
    {
        AppSettings& s = AppSettings::instance();
        const auto boardClass = paCalBoardClassFor(HPSDRModel::ANVELINAPRO3);
        s.setValue(paKey(QStringLiteral("boardClass")), QString::number(static_cast<int>(boardClass)));
        QCOMPARE(makeRadio(HPSDRModel::ANVELINAPRO3)->calibrationController()
                     .wattMeterCorrection(Band::Band160m), 0.91);
        s.setValue(paKey(QStringLiteral("calPoint3")), QStringLiteral("27.5"));
        auto edited = makeRadio(HPSDRModel::ANVELINAPRO3);
        CalibrationController& cal = edited->calibrationControllerMutable();
        for (int i = 0; i < PaBandCorrection::kBandCount; ++i) {
            QCOMPARE(cal.wattMeterCorrection(static_cast<Band>(i)), 1.00);
        }
        // Until he chooses.
        cal.resetWattMeterCorrections();
        cal.save();
        QCOMPARE(makeRadio(HPSDRModel::ANVELINAPRO3)->calibrationController()
                     .wattMeterCorrection(Band::Band160m), 0.91);

        s.clear();
        auto fresh = makeRadio(HPSDRModel::ANVELINAPRO3);
        fresh->calibrationControllerMutable().keepWattMeterStartingChoice();
        fresh->calibrationControllerMutable().setPaCalPoint(3, 27.5f);
        fresh->calibrationControllerMutable().save();
        QCOMPARE(makeRadio(HPSDRModel::ANVELINAPRO3)->calibrationController()
                     .wattMeterCorrection(Band::Band160m), 0.91);
    }

    // Connecting saves which of the two applies, and nothing else of it.
    void connectingKeepsTheChoice()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        const QString mac = harness->model().calibrationController().hasRadio()
            ? harness->model().currentRadioInfo().macAddress : QString();
        QVERIFY(!mac.isEmpty());
        const QString base = QStringLiteral("hardware/%1/paCalibration/bandCorrection/").arg(mac);
        const AppSettings& s = AppSettings::instance();
        QCOMPARE(s.value(base + QStringLiteral("StartingValues")).toString(), QStringLiteral("True"));
        QVERIFY(!s.contains(base + QStringLiteral("160m")));
    }

    void thePageSetsKeepsAndResets()
    {
        auto radio = makeRadio(HPSDRModel::ANVELINAPRO3);
        {
            PaWattMeterPage page(radio.get());
            QCOMPARE(controls(page).size(), 12);
            for (QWidget* w : controls(page)) {
                QVERIFY(w->isEnabled());
                QVERIFY(!w->toolTip().isEmpty());
            }
            QDoubleSpinBox* spin = box(page, "160m");
            QCOMPARE(spin->value(), 0.91);
            QCOMPARE(spin->minimum(), 0.50);
            QCOMPARE(spin->maximum(), 2.00);
            QCOMPARE(spin->singleStep(), 0.01);
            QCOMPARE(spin->decimals(), 2);
            spin->setValue(0.88);
            box(page, "20m")->setValue(1.05);
            QCOMPARE(AppSettings::instance().value(bandKey(QStringLiteral("160m"))).toString(),
                     QStringLiteral("0.88"));
            QVERIFY(!AppSettings::instance().contains(bandKey(QStringLiteral("80m"))));
        }
        // After a restart.
        auto again = makeRadio(HPSDRModel::ANVELINAPRO3);
        PaWattMeterPage page(again.get());
        QCOMPARE(box(page, "160m")->value(), 0.88);
        QCOMPARE(box(page, "20m")->value(), 1.05);
        QCOMPARE(box(page, "80m")->value(), 0.92);
        page.findChild<QPushButton*>(QStringLiteral("wattMeterCorrectionReset"))->click();
        QCOMPARE(box(page, "160m")->value(), 0.91);
        QCOMPARE(box(page, "20m")->value(), 1.00);
        QCOMPARE(makeRadio(HPSDRModel::ANVELINAPRO3)->calibrationController()
                     .wattMeterCorrection(Band::Band20m), 1.00);
    }

    void theWheelAndARefreshLeaveTheNumbersAlone()
    {
        auto radio = makeRadio(HPSDRModel::ANVELINAPRO3);
        PaWattMeterPage page(radio.get());
        QDoubleSpinBox* spin = box(page, "160m");
        QVERIFY(NumberBoxTesting::activate(page));
        page.setFocus();
        QCOMPARE(spin->focusPolicy(), Qt::StrongFocus);
        NumberBoxTesting::wheelOver(spin);
        QCOMPARE(spin->value(), 0.91);

        NumberBoxTesting::enter(spin);
        QTest::keyClicks(spin, QStringLiteral("0.8"));
        radio->calibrationControllerMutable().setWattMeterCorrection(Band::Band20m, 1.05);
        QCOMPARE(box(page, "20m")->value(), 1.05);
        QCOMPARE(spin->text(), QStringLiteral("0.8"));
        QTest::keyClicks(spin, QStringLiteral("7"));
        QTest::keyClick(spin, Qt::Key_Return);
        QCOMPARE(radio->calibrationController().wattMeterCorrection(Band::Band160m), 0.87);
    }

    void withNoRadioThePageSaysSo()
    {
        RadioModel radio;
        PaWattMeterPage page(&radio);
        QCOMPARE(controls(page).size(), 12);
        for (QWidget* w : controls(page)) {
            QVERIFY(!w->isEnabled());
            QVERIFY(OperatorWording::isPlain(w->toolTip()));
        }
    }

    void aRemoteWindowsPageSetsTheCores()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/false);
        AppSettings::instance().setRemoteBackend(&s.proxy);
        QVERIFY(s.connect());
        QCOMPARE(s.client->capabilities().wattMeterCorrectionVersion, 1);
        PaWattMeterPage page(&s.window);
        page.setTransmitSettingsPermittedAt(6, false, QString());
        for (QWidget* w : controls(page)) { QVERIFY(!w->isEnabled()); }
        page.setTransmitSettingsPermittedAt(6, true, QString());
        QTRY_VERIFY(box(page, "160m")->isEnabled());
        QCOMPARE(box(page, "160m")->value(), 0.91);
        box(page, "160m")->setValue(0.87);
        QTRY_COMPARE(s.settings.value(bandKey(QStringLiteral("160m"))).toString(), QStringLiteral("0.87"));
        s.settings.setValue(bandKey(QStringLiteral("160m")), QStringLiteral("0.94"));
        QTRY_COMPARE(box(page, "160m")->value(), 0.94);
        QCOMPARE(box(page, "80m")->value(), 0.92);
    }

    void theCoreAppliesAWindowsChangeAtOnceAndChecksIt()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/true);
        QVERIFY(s.connect());
        const CalibrationController& cal = s.core->calibrationController();
        s.proxy.setValue(bandKey(QStringLiteral("160m")), QStringLiteral("0.85"));
        QTRY_COMPARE(cal.wattMeterCorrection(Band::Band160m), 0.85);
        readingOn(*s.core, k160mHz);
        QVERIFY(qAbs(s.core->rawForwardPowerWatts(kForwardRaw)
                     - 0.85 * scaleFwdPowerWatts(HPSDRModel::ANVELINAPRO3, kForwardRaw)) < 1e-9);

        s.proxy.setValue(bandKey(QStringLiteral("80m")), QStringLiteral("2.5"));
        QTRY_COMPARE(s.refusal(bandKey(QStringLiteral("80m"))),
                     QStringLiteral("Choose a watt meter correction from 0.50 to 2.00."));
        s.proxy.setValue(bandKey(QStringLiteral("2m")), QStringLiteral("1.00"));
        QTRY_COMPARE(s.refusal(bandKey(QStringLiteral("2m"))),
                     QStringLiteral("The watt meter has no correction for this band."));
        QCOMPARE(cal.wattMeterCorrection(Band::Band80m), 0.92);
    }

    void anOlderCoreLeavesThemDisabledWithTheReason()
    {
        Session s(m_securityDir.path(), this, /*coreUsesProcessSettings=*/false);
        AppSettings::instance().setRemoteBackend(&s.proxy);
        s.coreEnd->setRewritesIncoming(withoutCorrection);
        QVERIFY(s.connect());
        QCOMPARE(s.client->capabilities().wattMeterCorrectionVersion, 0);
        PaWattMeterPage page(&s.window);
        page.setTransmitSettingsPermittedAt(6, true, QString());
        const QString reason = s.window.wattMeterCorrectionUnavailableReason();
        QVERIFY(OperatorWording::isPlain(reason));
        for (QWidget* w : controls(page)) {
            QVERIFY(!w->isEnabled());
            QCOMPARE(w->toolTip(), reason);
        }
        // And in the page, not only on hover.
        auto* note = page.findChild<QLabel*>(QStringLiteral("wattMeterCorrectionUnavailableNote"));
        QVERIFY(note && !note->isHidden());
        QCOMPARE(note->text(), reason);
        int bandLabels = 0;
        for (QLabel* label : page.findChildren<QLabel*>()) {
            if (label->buddy() && controls(page).contains(label->buddy())) {
                ++bandLabels;
                QVERIFY(!label->isEnabled());
            }
        }
        QCOMPARE(bandLabels, PaBandCorrection::kBandCount);
        QCOMPARE(box(page, "160m")->value(), 1.00);

        StationCapabilities caps = s.client->capabilities();
        caps.wattMeterCorrectionVersion = 1;
        s.window.applyStationCapabilities(caps);
        for (QWidget* w : controls(page)) { QVERIFY(w->isEnabled()); }
        QVERIFY(note->isHidden());
        QCOMPARE(box(page, "160m")->value(), 0.91);
    }

    void captures()
    {
        const QString dir = qEnvironmentVariable("NEREUS_WATT_METER_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("set NEREUS_WATT_METER_CAPTURE_DIR to save pictures"); }
        QVERIFY(QDir().mkpath(dir));
        const KeepOffScreen offScreen;
        WorkspacePreview::setEnabledForTest(true);
        applyWorkspacePalette(*qApp);
        auto anvelina = makeRadio(HPSDRModel::ANVELINAPRO3);
        Session older(m_securityDir.path(), this, /*coreUsesProcessSettings=*/false);
        older.coreEnd->setRewritesIncoming(withoutCorrection);
        QVERIFY(older.connect());
        const struct { RadioModel* model; const char* name; } shots[] = {
            {anvelina.get(), "anvelina"}, {&older.window, "older-core"}};
        for (const auto& shot : shots) {
            SetupDialog dialog(shot.model);
            dialog.selectPage(QStringLiteral("Watt Meter"));
            dialog.show();
            auto* page = dialog.findChild<PaWattMeterPage*>();
            QVERIFY(page);
            QTest::qWait(200);
            if (auto* area = page->findChild<QScrollArea*>()) {
                area->ensureWidgetVisible(controls(*page).last());
            }
            QTest::qWait(100);
            QVERIFY(dialog.grab().save(QDir(dir).filePath(
                QStringLiteral("watt-meter-%1.png").arg(QLatin1String(shot.name)))));
        }
        WorkspacePreview::setEnabledForTest(false);
    }

private:
    QTemporaryDir m_securityDir;
};

QTEST_MAIN(TstWattMeterCorrection)
#include "tst_watt_meter_correction.moc"
