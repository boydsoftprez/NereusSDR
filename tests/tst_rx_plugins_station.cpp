// no-port-check: test-only, NereusSDR-original.
//
// =================================================================
// tests/tst_rx_plugins_station.cpp  (NereusSDR)
// =================================================================
//
// Receive plugins phase 2 (rxPluginsVersion 1): a remote window's FX works
// through its Core. The Core is a RadioModel connected to a fake radio, with
// real receive channels and Steinberg's adelay sample as the plugin; the
// window is a remote RadioModel with a VFO flag, over the session.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27 - The FX window's Reset, here and in a remote window.
//                 J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-12-21 - Written for NereusSDR by Brian Sutton (W4KZO),
//                 AI-assisted via Anthropic Claude Code.
// =================================================================

#include "MultiDeviceHarness.h"
#include "CapabilityOrder.h"

#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QSignalSpy>
#include <QSlider>
#include <QTemporaryDir>

#include "core/RxChannel.h"
#include "core/plugins/PluginHost.h"
#include "core/plugins/RxPluginSlot.h"
#include "core/security/ClientDeviceIdentity.h"
#include "core/session/RemoteTransmitClient.h"
#include "core/session/RxPluginsFacade.h"
#include "core/safety/TxRefusal.h"
#include "core/session/StationClient.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/ConnectableRadioModel.h"
#include "gui/plugins/PluginChooserDialog.h"
#include "gui/setup/DspSetupPages.h"
#include "gui/plugins/FxPanel.h"
#include "gui/widgets/DspParamPopup.h"
#include "gui/widgets/VfoWidget.h"
#include "models/RxPluginController.h"

using NereusSDR::Test::ConnectableRadioModel;
using Status = SliceModel::RxPluginStatus;

namespace {

const QString kUnread = QStringLiteral("The Core could not read this request.");
// adelay's Delay parameter (adelayids.h:24).
constexpr quint32 kDelayId = 100;

QHash<QByteArray, int> withPlugins()
{
    QHash<QByteArray, int> features = kHolder;
    features.insert(QByteArrayLiteral("rxPlugins"), 1);
    return features;
}

bool accepted(const QJsonObject& result) { return result.value(QStringLiteral("accepted")).toBool(false); }
QString reason(const QJsonObject& result) { return result.value(QStringLiteral("reason")).toString(); }

MirrorUpdate text(const QByteArray& name, const QString& value)
{
    return MirrorUpdate{0, name, MirrorWireKind::Utf8, value};
}
MirrorUpdate flag(const QByteArray& name, bool value)
{
    return MirrorUpdate{0, name, MirrorWireKind::Bool, value};
}

bool usesReservedWord(const QString& words)
{
    return words.contains(QStringLiteral("VST"), Qt::CaseInsensitive);
}

QString slicesDocument(const QString& status)
{
    return QStringLiteral("{\"slices\":[{\"slice\":0,\"id\":\"x\",\"name\":\"Clear\",\"vendor\":\"\","
                          "\"on\":true,\"status\":\"%1\",\"delayMs\":0,\"controlCount\":0,"
                          "\"controls\":[]}]}").arg(status);
}

// A switch that is on by default, then sliders: more than a window shows.
class ManyControls final : public AudioPlugin {
public:
    static constexpr int kCount = kMaxPluginControls + 3;
    PluginDescriptor descriptor() const override
    {
        PluginDescriptor d;
        d.identifier = QStringLiteral("test:many");
        d.name = QStringLiteral("Many");
        return d;
    }
    bool prepare(double, int) override { return true; }
    void processMono(float*, int) noexcept override {}
    void reset() noexcept override {}
    QVector<PluginParameter> parameters() const override
    {
        QVector<PluginParameter> out;
        for (int i = 0; i < kCount; ++i) {
            PluginParameter p;
            p.id = quint32(i + 1);
            p.name = QStringLiteral("Control %1").arg(i + 1);
            p.isSwitch = i == 0;
            p.stepCount = i == 0 ? 1 : 0;
            p.defaultValue = byDefault(i);
            out.append(p);
        }
        return out;
    }
    float parameterValue(quint32 id) const override { return m_values.at(int(id) - 1); }
    void setParameterValue(quint32 id, float value) override { m_values[int(id) - 1] = value; }
    void moveAll() { m_values.fill(0.1F); }
    int away() const
    {
        int out = 0;
        for (int i = 0; i < kCount; ++i) { out += qAbs(m_values.at(i) - byDefault(i)) > 1e-4F ? 1 : 0; }
        return out;
    }

private:
    static float byDefault(int i) { return i == 0 ? 1.0F : 0.75F; }
    QVector<float> m_values = QVector<float>(kCount, 0.1F);
};

// A remote window signed in to a Core over the loopback.
struct Window {
    QTemporaryDir keyDir;
    std::shared_ptr<const ClientDeviceIdentity> key;
    RadioModel model{RadioModel::Role::Remote};
    SettingsProxy proxy;
    std::unique_ptr<StationClient> client;
    LoopbackTransport* stationEnd = nullptr;
    LoopbackTransport* windowEnd = nullptr;

    bool connectTo(StationServer& server, QObject* parent)
    {
        if (!key) {   // else the same computer again, paired already
            key = std::make_shared<const ClientDeviceIdentity>(
                ClientDeviceIdentity::loadOrCreate(keyDir.path()));
            PairedDevice record;
            record.id = key->fingerprint();
            record.publicKeySpki = key->publicKeySpki();
            record.name = QStringLiteral("Shack MacBook");
            record.kind = QStringLiteral("computer");
            if (!server.deviceStore()->add(record)) { return false; }
        }
        client = std::make_unique<StationClient>(&model, &proxy);
        client->setDeviceIdentity(key, QStringLiteral("Shack MacBook"), QStringLiteral("MacBook"));
        stationEnd = new LoopbackTransport(QStringLiteral("station"), parent);
        windowEnd = new LoopbackTransport(QStringLiteral("window"), parent);
        stationEnd->setPeerAddress(QStringLiteral("192.0.2.30"));
        QString pin = server.certificateFingerprint();
        pin.remove(QLatin1Char(':'));
        windowEnd->setPeerCertificateSha256(QByteArray::fromHex(pin.toLatin1()));
        stationEnd->linkTo(windowEnd);
        client->startSession(windowEnd, QString(), QString(), server.stationIdentity().fingerprint());
        server.acceptTransport(stationEnd);
        return QTest::qWaitFor([this]() { return client->stationLinkReady(); }, 15000);
    }
};

} // namespace

class TstRxPluginsStation : public QObject {
    Q_OBJECT

    QString m_adelayId;

private slots:
    void initTestCase()
    {
        AppSettings::instance().clear();
        PluginCatalog& catalog = PluginCatalog::instance();
        catalog.setHelperPathForTest(QStringLiteral(NEREUS_PLUGIN_SCAN_HELPER));
        catalog.setIncludeStandardFolders(false);
        catalog.setExtraFolder(QStringLiteral(NEREUS_TEST_VST3_DIR));
        QVERIFY(catalog.scanBlocking(true));
        for (const PluginDescriptor& d : catalog.plugins()) {
            if (d.name == QStringLiteral("ADelay")) { m_adelayId = d.identifier; }
        }
        QVERIFY(!m_adelayId.isEmpty());
    }

    // Offered only to a peer that declared it, last before the build info.
    void capabilityAndObject_onlyToADeclaringPeer()
    {
        const QString savedVersion = QCoreApplication::applicationVersion();
        const auto restore = qScopeGuard([&savedVersion]() {
            QCoreApplication::setApplicationVersion(savedVersion);
        });
        QCoreApplication::setApplicationVersion(QStringLiteral("2026.12.0"));
        Core core;
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        QHash<QByteArray, int> asks = withPlugins();
        asks.insert(QByteArrayLiteral("coreBuildInfo"), 1);
        LoopbackTransport* appA = core.signIn(a, asks);
        LoopbackTransport* appB = core.signIn(b);
        QVERIFY(admitted(appA) && admitted(appB));
        QCOMPARE(capability(appA->received(), QStringLiteral("rxPluginsVersion")), 1);
        QVERIFY(!capability(appB->received(), QStringLiteral("rxPluginsVersion")).has_value());
        const QJsonArray caps = firstOfType(appA->received(), QStringLiteral("capabilities"))
                                    .value(QStringLiteral("properties")).toArray();
        QCOMPARE(capabilityEntriesAfter(capabilityEntryNames(caps), QStringLiteral("rxPluginsVersion")),
                 QStringList{QStringLiteral("coreBuildInfo")});
        const QString catalog = latest(appA->received(), QStringLiteral("rxPlugins"),
                                       QStringLiteral("catalog")).toString();
        QVERIFY(catalog.contains(m_adelayId));
        // Where the Core keeps its plugins is not sent.
        QVERIFY(!catalog.contains(QStringLiteral(NEREUS_TEST_VST3_DIR)));
        QVERIFY(latest(appB->received(), QStringLiteral("rxPlugins"), QStringLiteral("catalog"))
                    .isUndefined()
                || latest(appB->received(), QStringLiteral("rxPlugins"),
                          QStringLiteral("catalog")).isNull());
        QCOMPARE(reason(core.invoke(appB, "rxPlugins.scan", {flag("force", false)})),
                 QStringLiteral("Update this app to use plugins on this Core."));
    }

    void refusals()
    {
        Core core;
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a, withPlugins());
        LoopbackTransport* appB = core.signIn(b, withPlugins());
        QVERIFY(admitted(appA) && admitted(appB));
        QCOMPARE(core.model->sliceOwnership()->mark(0).owner, a.key.fingerprint());

        // Another device's slice.
        const QString belongsToA = ownedElsewhere(QStringLiteral("iPhone"));
        QCOMPARE(reason(core.invoke(appB, "rxPlugins.choose",
                                    {int64("sliceId", 0), text("identifier", m_adelayId)})), belongsToA);
        QCOMPARE(reason(core.invoke(appB, "rxPlugins.clear", {int64("sliceId", 0)})), belongsToA);
        QCOMPARE(reason(core.invoke(appB, "rxPlugins.setOn",
                                    {int64("sliceId", 0), flag("on", true)})), belongsToA);
        QCOMPARE(reason(core.invoke(appB, "rxPlugins.setParameter",
                                    {int64("sliceId", 0), int64("parameterId", kDelayId),
                                     f64("value", 0.5)})), belongsToA);
        QVERIFY(core.model->sliceById(0)->rxPluginId().isEmpty());

        // Only what the Core found; never a file.
        QCOMPARE(reason(core.invoke(appA, "rxPlugins.choose",
                                    {int64("sliceId", 0), text("identifier", QStringLiteral("/tmp/x.vst3"))})),
                 QStringLiteral("This plugin is not installed on the computer running the Core."));
        QCOMPARE(reason(core.invoke(appA, "rxPlugins.setOn",
                                    {int64("sliceId", 0), flag("on", true)})),
                 QStringLiteral("Choose a plugin for this slice first."));
        QCOMPARE(reason(core.invoke(appA, "rxPlugins.setParameter",
                                    {int64("sliceId", 0), int64("parameterId", kDelayId),
                                     f64("value", 0.5)})),
                 QStringLiteral("The plugin does not have this control now."));

        // Arguments the verbs do not take.
        QCOMPARE(reason(core.invoke(appA, "rxPlugins.choose", {int64("sliceId", 0)})), kUnread);
        QCOMPARE(reason(core.invoke(appA, "rxPlugins.clear")), kUnread);
        QCOMPARE(reason(core.invoke(appA, "rxPlugins.scan", {int64("force", 1)})), kUnread);
        for (const double bad : {-0.1, 1.1}) {
            QCOMPARE(reason(core.invoke(appA, "rxPlugins.setParameter",
                                        {int64("sliceId", 0), int64("parameterId", kDelayId),
                                         f64("value", bad)})), kUnread);
        }
        QCOMPARE(reason(core.invoke(appA, "rxPlugins.setParameter",
                                    {int64("sliceId", 0), int64("parameterId", -1),
                                     f64("value", 0.5)})), kUnread);
    }

    // The whole way round with the FX button, the chooser, the quick
    // controls and Setup's tab.
    void remoteWindow_roundTrip()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& core = harness->model();
        QTRY_VERIFY_WITH_TIMEOUT(core.isConnected(), 10000);
        QTemporaryDir settingsDir;
        QTemporaryDir securityDir;
        AppSettings settings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")));
        StationServer server(&core, settings,
                             NereusSDR::Test::withSharedTlsIdentity(
                                 NereusSDR::Test::seedCoreIdentity(securityDir.path())));
        server.setHeartbeatIntervalMs(0);

        Window window;
        RxPluginController* plugins = window.model.rxPlugins();
        QVERIFY(!plugins->cannotRunReason().isEmpty());   // not connected
        QVERIFY(window.connectTo(server, this));
        QTRY_VERIFY(plugins->cannotRunReason().isEmpty());
        QTRY_VERIFY(window.model.activeSlice() != nullptr);
        SliceModel* slice = window.model.activeSlice();
        SliceModel* coreSlice = core.sliceById(slice->sliceIndex());
        QVERIFY(coreSlice != nullptr);
        QTRY_VERIFY(core.wdspEngine()->rxChannel(coreSlice->sliceIndex()) != nullptr);

        VfoWidget vfo;
        vfo.setRadioModel(&window.model);
        vfo.setSlice(slice);
        QPushButton* fx = vfo.fxButtonForTest();
        QVERIFY2(fx->isEnabled(), qPrintable(fx->toolTip()));

        // The chooser shows the Core's plugins, and scans there once.
        PluginChooserDialog dialog(QStringLiteral("Slice A"), plugins->pluginList());
        QTRY_VERIFY(!PluginCatalog::instance().isScanning());
        QTRY_VERIFY(!plugins->pluginList()->isScanning());
        std::optional<PluginDescriptor> adelay;
        for (const PluginDescriptor& d : plugins->pluginList()->plugins()) {
            QVERIFY(d.path.isEmpty());
            if (d.identifier == m_adelayId) { adelay = d; }
        }
        QVERIFY(adelay.has_value());

        // Choose: Loading is seen here before the Core starts it, then On.
        QStringList statuses;
        connect(slice, &SliceModel::rxPluginStatusChanged, this, [&]() {
            statuses << RxPluginController::statusKey(slice->rxPluginStatus());
        });
        plugins->choose(slice, *adelay);
        QTRY_COMPARE(slice->rxPluginStatus(), Status::On);
        QVERIFY2(statuses.contains(QStringLiteral("loading")), qPrintable(statuses.join(u',')));
        QCOMPARE(slice->rxPluginName(), QStringLiteral("ADelay"));
        QVERIFY(fx->isChecked());
        QVERIFY(plugins->plugin(slice) == nullptr);   // none runs here
        AudioPlugin* running = core.rxPlugins()->plugin(coreSlice);
        QVERIFY(running != nullptr);

        // The quick controls: the plugin's Delay slider, with its words.
        emit fx->customContextMenuRequested(QPoint(1, 1));
        auto* popup = vfo.findChild<DspParamPopup*>();
        QVERIFY(popup != nullptr);
        QVERIFY(popup->findChild<QPushButton*>(QStringLiteral("fxOpenWindow")) == nullptr);
        const QString name = QStringLiteral("fxControl%1").arg(kDelayId);
        auto* slider = popup->findChild<QSlider*>(name);
        auto* words = popup->findChild<QLabel*>(QStringLiteral("fxControlText%1").arg(kDelayId));
        QVERIFY(slider != nullptr && words != nullptr);

        // Moved here: every step does not go out, the last one does.
        QSignalSpy finished(window.client.get(), &StationClient::deviceCommandFinished);
        const qsizetype receivedBefore = window.windowEnd->received().size();
        for (int v = 1; v <= 250; ++v) { slider->setValue(v); }
        QTRY_VERIFY(qAbs(running->parameterValue(kDelayId) - 0.25f) < 1e-6f);
        // The plugin list does not travel with a control.
        for (const QJsonObject& o : ofType(window.windowEnd->received().mid(receivedBefore),
                                           QStringLiteral("delta"))) {
            for (const QJsonValue& p : o.value(QStringLiteral("properties")).toArray()) {
                const QString property = p.toObject().value(QStringLiteral("name")).toString();
                QVERIFY(property != QStringLiteral("catalog"));
            }
        }
        QTRY_COMPARE(words->text(), running->parameterText(kDelayId, 0.25f));
        QCOMPARE(slider->value(), 250);

        // Moved on the Core (its own window): this window follows.
        QTest::qWait(1100);   // FxPanel::kEchoHoldMs after the move here
        running->setParameterValue(kDelayId, 0.75f);
        QTRY_COMPARE_WITH_TIMEOUT(slider->value(), 750, 5000);
        QCOMPARE(words->text(), running->parameterText(kDelayId, 0.75f));
        popup->close();

        // Off and on with the button; the button waits for the Core.
        fx->click();
        QTRY_VERIFY(!coreSlice->rxPluginOn());
        QTRY_COMPARE(slice->rxPluginStatus(), Status::Off);
        QVERIFY(!fx->isChecked());
        fx->click();
        QTRY_COMPARE(slice->rxPluginStatus(), Status::On);
        QVERIFY(core.wdspEngine()->rxChannel(coreSlice->sliceIndex())->pluginSlot().isOn());

        // Setup lists the Core's plugins, and offers no folder of its own.
        NrAnfSetupPage page(&window.model);
        auto* found = page.findChild<QLabel*>(QStringLiteral("pluginFoundList"));
        QVERIFY(found != nullptr);
        QVERIFY(found->text().contains(QStringLiteral("ADelay")));
        QVERIFY(page.findChild<QWidget*>(QStringLiteral("pluginFolderEdit")) == nullptr);
        QVERIFY(!usesReservedWord(fx->toolTip()));

        // A refusal the Core sends is reported, and nothing moved.
        QSignalSpy refused(plugins, &RxPluginController::requestRefused);
        PluginDescriptor unknown;
        unknown.identifier = QStringLiteral("vst3:none");
        plugins->choose(slice, unknown);
        QTRY_COMPARE(refused.count(), 1);
        QCOMPARE(slice->rxPluginId(), m_adelayId);

        plugins->clear(slice);
        QTRY_COMPARE(slice->rxPluginStatus(), Status::None);
        QVERIFY(coreSlice->rxPluginId().isEmpty());

        // The link goes: FX is disabled with the reason.
        window.client->disconnectFromStation(QStringLiteral("test"), false);
        QTRY_VERIFY(!fx->isEnabled());
        QVERIFY(!fx->toolTip().isEmpty());
    }

    // Reset puts a switch at the plugin's default too, not at what it was when
    // the window opened; on the Core also the controls the window does not show.
    void resetGoesToThePluginsOwnDefaults()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& core = harness->model();
        QTRY_VERIFY_WITH_TIMEOUT(core.isConnected(), 10000);
        QTemporaryDir settingsDir;
        QTemporaryDir securityDir;
        AppSettings settings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")));
        StationServer server(&core, settings,
                             NereusSDR::Test::withSharedTlsIdentity(
                                 NereusSDR::Test::seedCoreIdentity(securityDir.path())));
        server.setHeartbeatIntervalMs(0);
        Window window;
        QVERIFY(window.connectTo(server, this));
        QTRY_VERIFY(window.model.activeSlice() != nullptr);
        SliceModel* slice = window.model.activeSlice();
        SliceModel* coreSlice = core.sliceById(slice->sliceIndex());
        QVERIFY(coreSlice != nullptr);
        QTRY_VERIFY(core.wdspEngine()->rxChannel(coreSlice->sliceIndex()) != nullptr);

        const auto resetIn = [](DspParamPopup& popup) { return popup.findChild<QPushButton*>(QStringLiteral("popupReset")); };
        {
            DspParamPopup none;
            FxPanel::populate(&none, &core, coreSlice, {}, {});
            QVERIFY(resetIn(none));
            QVERIFY(!resetIn(none)->isEnabled());
            QCOMPARE(resetIn(none)->toolTip(), QStringLiteral("No plugin is chosen."));
        }

        PluginDescriptor adelay;
        adelay.identifier = m_adelayId;
        core.rxPlugins()->choose(coreSlice, adelay);
        {
            DspParamPopup loading;
            FxPanel::populate(&loading, &core, coreSlice, {}, {});
            QVERIFY(!resetIn(loading)->isEnabled());
            QCOMPARE(resetIn(loading)->toolTip(), QStringLiteral("The plugin is not loaded."));
        }
        QTRY_VERIFY(core.rxPlugins()->plugin(coreSlice) != nullptr);
        auto owned = std::make_unique<ManyControls>();
        ManyControls* const plugin = owned.get();
        core.wdspEngine()->rxChannel(coreSlice->sliceIndex())->pluginSlot().publish(std::move(owned));
        QCOMPARE(core.rxPlugins()->plugin(coreSlice), plugin);

        // Here: open with everything away from its default.
        plugin->moveAll();
        DspParamPopup here;
        FxPanel::populate(&here, &core, coreSlice, {}, {});
        QVERIFY(resetIn(here)->isEnabled());
        resetIn(here)->click();
        QCOMPARE(plugin->away(), 0);

        // In a remote window: every control it shows.
        plugin->moveAll();
        const auto shown = [&] { return window.model.rxPlugins()->controls(slice); };
        QTRY_VERIFY_WITH_TIMEOUT(shown().size() == kMaxPluginControls && shown().first().value < 0.5F, 10000);
        DspParamPopup there;
        FxPanel::populate(&there, &window.model, slice, {}, {});
        QVERIFY(resetIn(there)->isEnabled());
        resetIn(there)->click();
        QTRY_COMPARE(plugin->away(), ManyControls::kCount - kMaxPluginControls);
        QCOMPARE(plugin->parameterValue(1), 1.0F);
    }

    // The mode a window sets switches FX off and on during RADE; the window
    // that set it hears so too, for that slice only.
    void aWindowsOwnModeChangeShowsFxAroundRade()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& core = harness->model();
        QTRY_VERIFY_WITH_TIMEOUT(core.isConnected(), 10000);
        QTemporaryDir settingsDir;
        QTemporaryDir securityDir;
        AppSettings settings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")));
        StationServer server(&core, settings,
                             NereusSDR::Test::withSharedTlsIdentity(
                                 NereusSDR::Test::seedCoreIdentity(securityDir.path())));
        server.setHeartbeatIntervalMs(0);
        SliceModel* const coreA = core.sliceById(0);
        QVERIFY(coreA != nullptr);
        coreA->setDspMode(DSPMode::USB);
        const int second = core.addSlice();
        SliceModel* const coreB = core.sliceById(second);
        QVERIFY(coreB != nullptr);
        coreB->setDspMode(DSPMode::USB);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        QTRY_VERIFY(core.wdspEngine()->rxChannel(second) != nullptr);
        core.rxPlugins()->choose(coreA, d);
        core.rxPlugins()->choose(coreB, d);
        QTRY_COMPARE(coreA->rxPluginStatus(), Status::On);
        QTRY_COMPARE(coreB->rxPluginStatus(), Status::On);

        Window window;
        QVERIFY(window.connectTo(server, this));
        QTRY_VERIFY(window.model.sliceById(0) && window.model.sliceById(second));
        SliceModel* const a = window.model.sliceById(0);
        SliceModel* const b = window.model.sliceById(second);
        QTRY_COMPARE(a->rxPluginStatus(), Status::On);
        QTRY_COMPARE(b->rxPluginStatus(), Status::On);

        for (SliceModel* const slice : {a, b}) {
            SliceModel* const other = slice == a ? b : a;
            slice->setDspMode(DSPMode::RADE_U);
            QTRY_COMPARE(slice->rxPluginStatus(), Status::Bypassed);
            QCOMPARE(slice->rxPluginStatusText(),
                     core.sliceById(slice->sliceIndex())->rxPluginStatusText());
            QCOMPARE(other->rxPluginStatus(), Status::On);

            // FX switched meanwhile.
            window.model.rxPlugins()->setOn(slice, false);
            QTRY_COMPARE(slice->rxPluginStatus(), Status::Off);
            window.model.rxPlugins()->setOn(slice, true);
            QTRY_COMPARE(slice->rxPluginStatus(), Status::Bypassed);

            slice->setDspMode(DSPMode::USB);
            QTRY_COMPARE(slice->rxPluginStatus(), Status::On);
            QCOMPARE(other->rxPluginStatus(), Status::On);
        }

        // A window that connects while a slice is on RADE.
        a->setDspMode(DSPMode::RADE_U);
        QTRY_COMPARE(coreA->rxPluginStatus(), Status::Bypassed);
        window.client->disconnectFromStation(QStringLiteral("test"), false);
        Window late;
        late.key = window.key;
        QVERIFY(late.connectTo(server, this));
        QTRY_VERIFY(late.model.sliceById(0) && late.model.sliceById(second));
        QTRY_COMPARE(late.model.sliceById(0)->rxPluginStatus(), Status::Bypassed);
        QTRY_COMPARE(late.model.sliceById(second)->rxPluginStatus(), Status::On);
        late.client->disconnectFromStation(QStringLiteral("test"), false);
        core.rxPlugins()->clear(coreA);
        core.rxPlugins()->clear(coreB);
    }

    // A Core loading a plugin cannot answer for a while. The window waits
    // for it, though not for ever, and gives up a Core that is only silent.
    void aLoadingCoreIsNotGivenUp()
    {
        Core core;
        Window window;
        QVERIFY(window.connectTo(*core.server, this));
        QTRY_VERIFY(window.model.rxPlugins()->cannotRunReason().isEmpty());
        QSignalSpy lost(window.client.get(), &StationClient::stationHeartbeatTimeout);
        window.stationEnd->setAnswersPings(false);
        RxPluginsFacade* state = window.model.rxPluginsFacade();
        QVERIFY(state->applyStationValue("slices", slicesDocument(QStringLiteral("loading"))));
        QVERIFY(state->coreIsLoading());
        window.client->setHeartbeatIntervalMs(20);
        QTest::qWait(400);   // 20 intervals; two missed answers end a session
        QCOMPARE(lost.count(), 0);
        QVERIFY(state->applyStationValue("slices", slicesDocument(QStringLiteral("on"))));
        QVERIFY(!state->coreIsLoading());
        QTRY_COMPARE(lost.count(), 1);
    }

    // No key reaches the radio while a plugin starts, nor one that waited
    // behind the load; afterwards keys are taken again.
    void theCoreRefusesKeysWhileAPluginStarts()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& core = harness->model();
        QTRY_VERIFY_WITH_TIMEOUT(core.isConnected(), 10000);
        SliceModel* slice = core.sliceById(0);
        QVERIFY(slice != nullptr);
        MoxController* mox = core.moxController();
        QVERIFY(mox != nullptr);
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        const QString words = TxRefusals::pluginStarting().text;
        QVERIFY(OperatorWording::isPlain(words));
        PluginDescriptor d;
        d.identifier = m_adelayId;
        core.rxPlugins()->choose(slice, d);
        mox->setMox(true);
        QVERIFY(!mox->isMox());
        QCOMPARE(rejected.count(), 1);
        QCOMPARE(rejected.last().at(0).toString(), words);
        // A press that waited behind the load arrives as it ends.
        connect(core.rxPlugins(), &RxPluginController::pluginLoadFinished, mox,
                [mox]() { mox->setMox(true); }, Qt::QueuedConnection);
        QTRY_COMPARE(rejected.count(), 2);
        QCOMPARE(rejected.last().at(0).toString(), words);
        QVERIFY(!mox->isMox());
        QTRY_VERIFY(!core.rxPlugins()->holdsTransmit());
        mox->setMox(true);   // whatever else may refuse it, not this
        QVERIFY(rejected.count() == 2 || rejected.last().at(0).toString() != words);
        mox->setMox(false);
    }

    // A plugin chosen on the air loads after the release, also of a key a
    // band edge ended, and a press held since then does not key after it.
    void aBandEdgeDropEndsBeforeThePluginLoads()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& core = harness->model();
        QTRY_VERIFY_WITH_TIMEOUT(core.isConnected(), 10000);
        SliceModel* slice = core.sliceById(0);
        QVERIFY(slice != nullptr);
        slice->setDspMode(DSPMode::USB);
        slice->setFrequency(14'200'000.0);
        MoxController* mox = core.moxController();
        core.rxPlugins()->clear(slice);   // a plugin an earlier test left
        QTRY_VERIFY(!core.rxPlugins()->holdsTransmit());
        core.setTune(true);
        QVERIFY2(mox->isMox(), qPrintable(mox->lastRefusal().text));
        QTRY_VERIFY(core.isTransmitting());
        PluginDescriptor d;
        d.identifier = m_adelayId;
        core.rxPlugins()->choose(slice, d);
        QVERIFY(!core.rxPlugins()->holdsTransmit());
        bool settled = false;
        connect(core.rxPlugins(), &RxPluginController::pluginLoadStarted, &core,
                [&]() { settled = !core.isTransmitting() && !core.transmitHeldForUnkey(); });
        slice->setFrequency(14'400'000.0);
        QVERIFY(!mox->isMox());
        QVERIFY(core.transmitHeldForUnkey());
        QVERIFY(!core.rxPlugins()->holdsTransmit());
        // Held from the release on, off the band.
        QTRY_VERIFY(core.rxPlugins()->holdsTransmit());
        mox->onMicPttFromRadio(true);
        QCOMPARE(mox->lastRefusal().text, TxRefusals::pluginStarting().text);
        QTRY_VERIFY(core.rxPlugins()->plugin(slice) != nullptr);
        QVERIFY(settled);
        slice->setFrequency(14'200'000.0);
        QTRY_VERIFY(!core.rxPlugins()->holdsTransmit());
        mox->onMicPttFromRadio(true);
        QVERIFY(!mox->isMox());
        mox->onMicPttFromRadio(false);
    }

    // The window refuses a press at once, and always sends a stop.
    void theWindowHoldsPressesButNeverAStop()
    {
        QStringList sent;
        quint32 id = 0;
        RemoteTransmitClient client([&](const QByteArray& verb, const QList<MirrorUpdate>&) {
            sent << QString::fromLatin1(verb);
            return ++id;
        });
        client.setAvailable(true);
        client.setCwAvailable(true);
        QString hold = TxRefusals::pluginStarting().text;
        client.setStartHold([&hold]() { return hold; });
        QSignalSpy refused(&client, &RemoteTransmitClient::refused);
        QSignalSpy cwRefused(&client, &RemoteTransmitClient::cwRefused);
        client.setScreenKey(true);
        QCOMPARE(refused.count(), 1);
        QCOMPARE(refused.last().at(0).toString(), hold);
        QVERIFY(!client.screenKeyDown());
        client.setTune(true);
        client.setTwoTone(true);
        QCOMPARE(refused.count(), 3);
        QCOMPARE(client.setCwKey(true), 0u);
        QCOMPARE(client.sendCwText(QStringLiteral("CQ")), 0u);
        QCOMPARE(cwRefused.count(), 2);
        QVERIFY2(sent.isEmpty(), qPrintable(sent.join(u',')));
        client.setTune(false);
        client.setTwoTone(false);
        QVERIFY(client.setCwKey(false) != 0);
        QVERIFY(client.stopCw() != 0);
        QCOMPARE(sent, (QStringList{QStringLiteral("tx.tune"), QStringLiteral("tx.twoTone"),
                                    QStringLiteral("cw.key"), QStringLiteral("cw.stop")}));
        hold.clear();
        client.setScreenKey(true);
        QCOMPARE(sent.last(), QStringLiteral("tx.key"));
    }

    // What a window makes of a document it cannot trust to be well formed.
    void oddDocumentsAreBounded()
    {
        RxPluginsFacade state;
        QVERIFY(state.applyStationValue("slices", QStringLiteral("not a document")));
        QCOMPARE(state.sliceState(0).status, QString());
        QJsonArray controls;
        for (int i = 0; i < 100; ++i) {
            controls.append(QJsonObject{{QStringLiteral("id"), i}, {QStringLiteral("value"), 9.0},
                                        {QStringLiteral("steps"), 2000000000}});
        }
        const QJsonObject slice{{QStringLiteral("slice"), 0},
                                {QStringLiteral("status"), QStringLiteral("somethingNew")},
                                {QStringLiteral("controls"), controls}};
        QVERIFY(state.applyStationValue("slices", QString::fromUtf8(QJsonDocument(
            QJsonObject{{QStringLiteral("slices"), QJsonArray{slice}}}).toJson())));
        const RxPluginsFacade::SliceState s = state.sliceState(0);
        QCOMPARE(s.controls.size(), kMaxPluginControls);
        QCOMPARE(s.controls.first().value, 1.0f);
        QVERIFY(s.controls.first().parameter.stepCount <= 10000);
        QCOMPARE(RxPluginController::statusFromKey(s.status), Status::Unavailable);
        QVERIFY(!state.applyStationValue("other", 1));
    }
};

QTEST_MAIN(TstRxPluginsStation)
#include "tst_rx_plugins_station.moc"
