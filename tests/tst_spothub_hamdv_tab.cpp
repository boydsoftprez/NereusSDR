// tests/tst_spothub_hamdv_tab.cpp  (NereusSDR)
// no-port-check: NereusSDR-original. Synthetic callsigns and a stand-in server.
//
// R-DV-14: the Spot Hub's HamDV tab, on a Core in this window and on one
// elsewhere. The map is a stand-in on 127.0.0.1, and the address "Open the
// map" opens is caught here, never given to a browser.
//
// Modification history (NereusSDR):
//   2027-01-01: "Show me as receive only" (R-DV-20). J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-12-31: Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.

#include "HamDvStandIn.h"
#include "MultiDeviceHarness.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTabBar>
#include <QTabWidget>

#include "core/HamDvReporterClient.h"
#include "core/SpotSourceHost.h"
#include "core/session/IStationLink.h"
#include "core/session/StationClient.h"
#include "core/settings/SettingsProxy.h"
#include "gui/SpotHubDialog.h"
#include "models/SpotTableModel.h"

namespace {

const QString kWaitingWords =
    QStringLiteral("Waiting for a slice in NORA V2, PACE V1 or MONDRIAN");
const QString kNoIdentityWords =
    QStringLiteral("Enter your callsign and grid square in Spot Hub first.");

const QString kReceiveOnlyTip =
    QStringLiteral("The map lists this station as receive only and never shows it transmitting. "
                   "You can still transmit.");

// The dialog on the HamDV tab, as a window opens it.
struct Hub {
    SpotTableModel table;
    SpotHubDialog dialog{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                         nullptr, nullptr, &table,  nullptr};

    explicit Hub(SpotSourceHost* host)
    {
        dialog.setSourceHost(host);
        dialog.show();
        dialog.findChild<QTabWidget*>()->setCurrentWidget(
            dialog.findChild<QWidget*>(QStringLiteral("hamdvTab")));
    }
    QPushButton* button(const char* name) const
    { return dialog.findChild<QPushButton*>(QLatin1String(name)); }
    QString label(const char* name) const
    { return dialog.findChild<QLabel*>(QLatin1String(name))->text(); }
    QString status() const { return label("hamdvStatusLabel"); }
    QLineEdit* message() const
    { return dialog.findChild<QLineEdit*>(QStringLiteral("hamdvMessageEdit")); }
    QCheckBox* receiveOnly() const
    { return dialog.findChild<QCheckBox*>(QStringLiteral("hamdvReceiveOnlyChk")); }
    QPlainTextEdit* sent() const
    { return dialog.findChild<QPlainTextEdit*>(QStringLiteral("hamdvSentLog")); }
    void type(const QString& text) const
    {
        message()->selectAll();
        QTest::keyClicks(message(), text);
    }
};

void saveIdentity()
{
    auto& s = AppSettings::instance();
    s.setValue(QStringLiteral("User/Callsign"), QStringLiteral("KG4VCF"));
    s.setValue(QStringLiteral("User/GridSquare"), QStringLiteral("EM73"));
}

// A host that shows posed values as a Core's, and refuses with `refusal`.
struct PosedCore {
    SpotSourceHost host{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    QStringList asked;
    QString refusal;

    PosedCore()
    {
        host.setStationForwarder(
            [](const QByteArray&, const QString&, const QString&, QString*) { return true; });
        host.setHamdvForwarder([this](const QByteArray& verb, const QVariantMap& args, QString* why) {
            asked.append(QString::fromLatin1(verb) + QLatin1Char(' ')
                         + args.value(QStringLiteral("text")).toString());
            *why = refusal;
            return refusal.isEmpty();
        });
    }
    void says(const char* state, const QString& text)
    {
        host.applyStationValue("hamdvState", QString::fromLatin1(state));
        host.applyStationValue("hamdvText", text);
    }
};

} // namespace

// Catches the address a button opens.
class UrlCatcher : public QObject {
    Q_OBJECT
public:
    UrlCatcher() { QDesktopServices::setUrlHandler(QStringLiteral("https"), this, "take"); }
    ~UrlCatcher() override { QDesktopServices::unsetUrlHandler(QStringLiteral("https")); }
    QList<QUrl> urls;
public slots:
    void take(const QUrl& url) { urls.append(url); }
};

class TstSpotHubHamdvTab : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
    }
    void init() { AppSettings::instance().clear(); }

    void itHasTheSpecsWords()
    {
        saveIdentity();
        PosedCore core;
        Hub hub(&core.host);
        QStringList boxes;
        const auto* page = hub.dialog.findChild<QWidget*>(QStringLiteral("hamdvTab"));
        for (const QGroupBox* box : page->findChildren<QGroupBox*>()) {
            boxes.append(box->title());
        }
        QCOMPARE(boxes, QStringList({QStringLiteral("HamDV live map"),
                                     QStringLiteral("Your station on the map")}));
        QCOMPARE(hub.label("hamdvIdentityLabel"),
                 QStringLiteral("Identity: <b>KG4VCF</b> / <b>EM73</b> (set in Settings tab)"));
        QCOMPARE(hub.button("hamdvAutoStartBtn")->text(), QStringLiteral("Auto-Start: OFF"));
        QCOMPARE(hub.status(), QStringLiteral("Stopped"));
        QCOMPARE(hub.button("hamdvStartBtn")->text(), QStringLiteral("Start"));
        QCOMPARE(hub.message()->maxLength(), 100);
        QCOMPARE(hub.button("hamdvSaveBtn")->text(), QStringLiteral("Save"));
        QCOMPARE(hub.receiveOnly()->text(), QStringLiteral("Show me as receive only"));
        QCOMPARE(hub.receiveOnly()->toolTip(), kReceiveOnlyTip);
        QVERIFY(!hub.receiveOnly()->isChecked());
        QCOMPARE(hub.label("hamdvNotice"),
                 QStringLiteral("The map is public. It shows your callsign, grid, frequency, message "
                                "and who you hear, while a slice is in NORA V2, PACE V1 or MONDRIAN."));
        QCOMPARE(hub.button("hamdvOpenMapBtn")->text(), QStringLiteral("Open the map"));

        // The map opens in the browser, whatever the Core can do.
        UrlCatcher browser;
        hub.button("hamdvOpenMapBtn")->click();
        QCOMPARE(browser.urls, QList<QUrl>{QUrl(QStringLiteral("https://hamdv.rfcake.com/"))});

        // The row of tabs stays inside the window at its smallest.
        hub.dialog.resize(hub.dialog.minimumSizeHint().expandedTo(hub.dialog.minimumSize()));
        QCOMPARE(hub.dialog.width(), hub.dialog.minimumWidth());
        const auto* bar = hub.dialog.findChild<QTabWidget*>()->tabBar();
        QVERIFY(bar->mapTo(&hub.dialog, bar->rect().topRight()).x() < hub.dialog.width());
    }

    // A window running its own radio.
    void aWindowWithItsOwnRadio()
    {
        StandIn map;
        QVERIFY(map.ready());
        RadioModel core;
        core.setBoardForTest(HPSDRHW::HermesLite);
        RadioInfo info;
        info.macAddress = QStringLiteral("AA:BB:CC:DD:EE:34");
        info.boardType = HPSDRHW::HermesLite;
        core.setLastRadioInfoForTest(info);
        core.setConnectionStateForTest(ConnectionState::Connected);
        core.addSlice(QStringLiteral("pan-0"));
        core.hamDvReporter()->setServerUrl(map.url());
        Hub hub(core.spotSourceHost());

        // Opening the tab connects nothing, and Start needs an identity.
        QVERIFY(hub.label("hamdvIdentityLabel").contains(QStringLiteral("No identity set.")));
        hub.button("hamdvStartBtn")->click();
        QCOMPARE(hub.status(), kNoIdentityWords);
        QCOMPARE(hub.button("hamdvStartBtn")->text(), QStringLiteral("Start"));
        QCOMPARE(map.connections, 0);

        // Set on the Settings tab, it shows here and the refusal goes.
        hub.dialog.findChild<QLineEdit*>(QStringLiteral("settingsCallEdit"))
            ->setText(QStringLiteral("KG4VCF"));
        hub.dialog.findChild<QLineEdit*>(QStringLiteral("settingsGridEdit"))
            ->setText(QStringLiteral("EM73"));
        hub.button("settingsSaveBtn")->click();
        QVERIFY(hub.label("hamdvIdentityLabel").contains(QStringLiteral("KG4VCF")));
        QCOMPARE(hub.status(), QStringLiteral("Stopped"));

        // Auto-Start is only for the next start.
        hub.button("hamdvAutoStartBtn")->click();
        QCOMPARE(hub.button("hamdvAutoStartBtn")->text(), QStringLiteral("Auto-Start: ON"));
        QCOMPARE(AppSettings::instance().value(QStringLiteral("HamDvAutoStart")).toString(),
                 QStringLiteral("True"));
        QCOMPARE(hub.status(), QStringLiteral("Stopped"));

        hub.button("hamdvStartBtn")->click();
        QCOMPARE(hub.status(), kWaitingWords);
        QCOMPARE(hub.button("hamdvStartBtn")->text(), QStringLiteral("Stop"));
        QCOMPARE(map.connections, 0);
        core.sliceById(0)->setDspMode(DSPMode::PACE);
        QTRY_COMPARE(hub.status(), QStringLiteral("Connected"));

        // Return saves the message, and presses nothing else.
        hub.type(QStringLiteral("QRV"));
        QTest::keyClick(hub.message(), Qt::Key_Return);
        QCOMPARE(core.spotSourceHost()->hamdvMessage(), QStringLiteral("QRV"));
        QVERIFY(hub.dialog.findChild<QLabel*>(QStringLiteral("hamdvSavedLabel"))->isVisible());
        QCOMPARE(hub.status(), QStringLiteral("Connected"));
        QTRY_VERIFY(hub.sent()->toPlainText().contains(QStringLiteral(" UTC  Message: QRV")));

        hub.receiveOnly()->click();
        QVERIFY(hub.receiveOnly()->isChecked());
        QCOMPARE(AppSettings::instance().value(QStringLiteral("HamDvReceiveOnly")).toString(),
                 QStringLiteral("True"));
        QTRY_VERIFY(map.mentions(QStringLiteral("\"rx_only\":true")));
        QTRY_COMPARE(hub.status(), QStringLiteral("Connected"));

        hub.button("hamdvStartBtn")->click();
        QCOMPARE(hub.status(), QStringLiteral("Stopped"));
        QTRY_VERIFY(!map.isOpen());
    }

    // A window on a Core elsewhere shows and changes that Core's state.
    void aWindowOnACoreElsewhere()
    {
        StandIn map;
        Core core(true);
        core.model->hamDvReporter()->setServerUrl(map.url());
        core.model->sliceById(0)->setDspMode(DSPMode::NORA2);
        RadioModel window(RadioModel::Role::Remote);
        SettingsProxy proxy;
        StationClient client(&window, &proxy);
        QPointer<LoopbackTransport> stationEnd =
            std::make_unique<LoopbackTransport>(QStringLiteral("core"), this).release();
        QPointer<LoopbackTransport> windowEnd =
            std::make_unique<LoopbackTransport>(QStringLiteral("window"), this).release();
        QSignalSpy completed(&client, &StationClient::handshakeComplete);
        stationEnd->linkTo(windowEnd);
        client.startSession(windowEnd, core.server->token());
        core.server->acceptTransport(stationEnd);
        QTRY_COMPARE_WITH_TIMEOUT(completed.count(), 1, kHarnessWaitMs);
        QVERIFY(client.stationHamdvAvailable());
        Hub hub(window.spotSourceHost());

        hub.button("hamdvStartBtn")->click();
        QTRY_COMPARE(hub.status(), kNoIdentityWords);  // the Core's refusal
        saveIdentity();
        hub.button("hamdvStartBtn")->click();
        QTRY_COMPARE(hub.status(), QStringLiteral("Connected"));
        QCOMPARE(map.connections, 1);
        QCOMPARE(hub.button("hamdvStartBtn")->text(), QStringLiteral("Stop"));
        hub.type(QStringLiteral("QRV"));
        hub.button("hamdvSaveBtn")->click();
        QTRY_COMPARE(core.model->spotSourceHost()->hamdvMessage(), QStringLiteral("QRV"));
        QTRY_VERIFY(hub.sent()->toPlainText().contains(QStringLiteral("Message: QRV")));
        QCOMPARE(hub.message()->text(), QStringLiteral("QRV"));
        QVERIFY(client.stationHamdvReceiveOnlyAvailable());
        hub.receiveOnly()->click();
        QTRY_VERIFY(core.model->spotSourceHost()->hamdvReceiveOnly());
        QTRY_VERIFY(hub.receiveOnly()->isChecked());
        QVERIFY(core.model->spotSourceHost()->setHamdvReceiveOnly(false, nullptr));
        QTRY_VERIFY(!hub.receiveOnly()->isChecked());

        // Changed at the Core, it shows here.
        QVERIFY(core.model->spotSourceHost()->setHamdvAutoStart(true, nullptr));
        QVERIFY(core.model->spotSourceHost()->setHamdvMessage(QStringLiteral("QRX"), nullptr));
        QTRY_VERIFY(hub.button("hamdvAutoStartBtn")->isChecked());
        QTRY_COMPARE(hub.message()->text(), QStringLiteral("QRX"));
        QVERIFY(core.model->spotSourceHost()->stopHamdv(nullptr));
        QTRY_COMPARE(hub.status(), QStringLiteral("Stopped"));
    }

    void anUpdateLeavesTheOperatorsTyping()
    {
        saveIdentity();
        PosedCore core;
        core.host.applyStationValue("hamdvMessage", QStringLiteral("old"));
        Hub hub(&core.host);
        QCOMPARE(hub.message()->text(), QStringLiteral("old"));
        hub.type(QStringLiteral("half a "));
        core.host.applyStationValue("hamdvMessage", QStringLiteral("from another window"));
        core.says("connected", QStringLiteral("Connected"));
        QCOMPARE(hub.message()->text(), QStringLiteral("half a "));

        // Refused, the words stay to try again, and the reason shows until
        // the Core's own words change.
        core.refusal = QStringLiteral("Not connected to the Core, so the HamDV request was not sent.");
        hub.button("hamdvSaveBtn")->click();
        QCOMPARE(hub.status(), core.refusal);
        QCOMPARE(hub.message()->text(), QStringLiteral("half a "));
        core.host.applyStationValue("hamdvSentLog", QStringLiteral("[]  "));
        QCOMPARE(hub.status(), core.refusal);
        core.says("connecting", QStringLiteral("Connecting"));
        QCOMPARE(hub.status(), QStringLiteral("Connecting"));

        // Saved, the field shows what the Core holds, and follows it again.
        core.refusal.clear();
        hub.button("hamdvSaveBtn")->click();
        QCOMPARE(core.asked.last(), QStringLiteral("hamdv.setMessage half a"));
        core.says("connected", QStringLiteral("Connected"));
        QCOMPARE(hub.message()->text(), QStringLiteral("half a "));
        core.host.applyStationValue("hamdvMessage", QStringLiteral("half a"));
        QCOMPARE(hub.message()->text(), QStringLiteral("half a"));
        core.host.applyStationValue("hamdvMessage", QStringLiteral("later"));
        QCOMPARE(hub.message()->text(), QStringLiteral("later"));

        // Typed and left, it is gone the next time the window opens.
        hub.type(QStringLiteral("never saved"));
        hub.dialog.close();
        hub.dialog.show();
        QCOMPARE(hub.message()->text(), QStringLiteral("later"));

        // Auto-Start shows what the Core holds, not what was asked.
        core.refusal = QStringLiteral("The Core could not read this request.");
        hub.button("hamdvAutoStartBtn")->click();
        QVERIFY(!hub.button("hamdvAutoStartBtn")->isChecked());
        QCOMPARE(hub.button("hamdvAutoStartBtn")->text(), QStringLiteral("Auto-Start: OFF"));
        // So does receive only.
        hub.receiveOnly()->click();
        QCOMPARE(core.asked.last(), QStringLiteral("hamdv.setReceiveOnly "));
        QVERIFY(!hub.receiveOnly()->isChecked());
        QCOMPARE(hub.status(), core.refusal);
    }

    void whatTheServerSaysIsPlainText()
    {
        PosedCore core;
        Hub hub(&core.host);
        const QString markup = QStringLiteral("<b>closed</b><img src=x>");
        core.says("error", markup);
        QCOMPARE(hub.status(), markup);
        QCOMPARE(hub.dialog.findChild<QLabel*>(QStringLiteral("hamdvStatusLabel"))->textFormat(),
                 Qt::PlainText);
        core.host.applyStationValue(
            "hamdvSentLog",
            QStringLiteral("[{\"utc\":\"2026-12-31T22:39:32Z\",\"text\":\"Message: <b>hi</b>\"},"
                           "{\"utc\":\"2026-12-31T21:05:00Z\",\"text\":\"PACE V1, receiving\"}]"));
        QCOMPARE(hub.sent()->toPlainText(),
                 QStringLiteral("22:39:32 UTC  Message: <b>hi</b>\n21:05:00 UTC  PACE V1, receiving"));

        // A hundred characters with no space cannot widen the window.
        core.says("error", QString(100, QLatin1Char('W')));
        hub.dialog.resize(hub.dialog.minimumSize());
        QTRY_COMPARE(hub.dialog.width(), hub.dialog.minimumWidth());
    }

    void anOlderCoreSaysWhy()
    {
        saveIdentity();
        PosedCore core;
        Hub hub(&core.host);
        const QString why = QStringLiteral("Update the Core to use HamDV.");
        hub.dialog.setStationHamdvAvailable(false, IStationLink::stationHamdvUnavailableReason());
        QCOMPARE(hub.status(), why);
        const QList<QWidget*> held{hub.button("hamdvAutoStartBtn"), hub.button("hamdvStartBtn"),
                                   hub.message(), hub.button("hamdvSaveBtn"), hub.receiveOnly()};
        for (const QWidget* w : held) {
            QVERIFY(w->isVisible() && !w->isEnabled());
            QCOMPARE(w->toolTip(), why);
        }
        QVERIFY(hub.button("hamdvOpenMapBtn")->isEnabled());

        hub.dialog.setStationHamdvAvailable(true, QString());
        QCOMPARE(hub.status(), QStringLiteral("Stopped"));
        for (const QWidget* w : held) {
            QVERIFY(w->isEnabled());
            QVERIFY(w->toolTip() != why);
        }
        // A Core that has HamDV but not receive only: that box alone.
        hub.dialog.setStationHamdvAvailable(true, why, false);
        QCOMPARE(hub.status(), QStringLiteral("Stopped"));
        QVERIFY(hub.receiveOnly()->isVisible() && !hub.receiveOnly()->isEnabled());
        QCOMPARE(hub.receiveOnly()->toolTip(), why);
        QVERIFY(hub.button("hamdvStartBtn")->isEnabled() && hub.message()->isEnabled());
        hub.dialog.setStationHamdvAvailable(true, QString());
        QVERIFY(hub.receiveOnly()->isEnabled());
        QCOMPARE(hub.receiveOnly()->toolTip(), kReceiveOnlyTip);
        // With no Core at all, that is the reason.
        const QString none = QStringLiteral("No Core session.");
        hub.dialog.setStationSettingsAvailable(false, none);
        QCOMPARE(hub.status(), none);
        QVERIFY(!hub.button("hamdvStartBtn")->isEnabled());
    }
};

QTEST_MAIN(TstSpotHubHamdvTab)
#include "tst_spothub_hamdv_tab.moc"
