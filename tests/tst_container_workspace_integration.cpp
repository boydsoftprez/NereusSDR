// no-port-check: NereusSDR-original complete workspace recovery integration.
// Modification history (NereusSDR):
//   2026-12-02 - appletToggleTimingBreakdown: what hiding and showing the
//                 S-Meter in the Main Panel costs the screen thread, with
//                 the workspace look on, in a station-sized workspace; the
//                 toggle re-polishes only the panel that holds it. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-26 - containerChangeTimingBreakdown: where a container create
//                 and destroy spend the screen thread's time, in a
//                 15-container workspace with 6 windows; creating one builds
//                 only that one. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-02 — J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include <QtTest>
#include <QTemporaryDir>
#include <QSplitter>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QScopeGuard>
#include <functional>
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "core/RadioStatus.h"
#include "core/session/TransmitStateFacade.h"
#include "gui/containers/ContainerSourceAdapter.h"
#include "gui/meters/MeterPoller.h"
#include "gui/meters/MeterWidget.h"
#include "gui/meters/MeterItem.h"
#include "gui/meters/VoiceRecordPlayItem.h"
#include "gui/meters/presets/BarPresetItem.h"
#include "gui/meters/presets/CompositePresetItem.h"
#include "core/AppSettings.h"
#include "core/settings/ISettingsBackend.h"
#include "core/settings/SettingsScope.h"
#include "gui/containers/ContainerWorkspaceStore.h"
#include "gui/containers/ContainerEditSession.h"
#include "gui/containers/ContainerArrangeController.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerContentHost.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerDocumentCodec.h"
#include "gui/applets/AppletVisibilityController.h"
#include "gui/applets/RxApplet.h"
#include "gui/applets/TxApplet.h"
#include "gui/SMeterWidget.h"
#include "gui/styles/WorkspacePreview.h"
#include <QApplication>
using namespace NereusSDR;
namespace {
class StationRequests : public ISettingsBackend {
public:
    int requests = 0;
    bool handlesKey(const QString& key) const override { return classifySettingsKey(key)==SettingsScope::Station; }
    QVariant value(const QString&, const QVariant& fallback) const override { return fallback; }
    void setValue(const QString&, const QVariant&) override { ++requests; }
    bool contains(const QString&) const override { return false; }
    void remove(const QString&) override { ++requests; }
    QStringList handledKeys() const override { return {}; }
};
QStringList* g_timingLines = nullptr;
QtMessageHandler g_previousHandler = nullptr;
void captureTiming(QtMsgType type, const QMessageLogContext& context, const QString& message) {
    if (g_timingLines && context.category && QByteArray(context.category) == "nereus.container.timing") {
        g_timingLines->append(message);
        return;
    }
    if (g_previousHandler) { g_previousHandler(type, context, message); }
}
const ContentEntry* findEntry(const WorkspaceDocument& d, const QString& id) {
    for(const auto& c:d.containers) { for(const auto& e:c.contents) { if(e.id==id) { return &e; } } }
    return nullptr;
}
}
class TstContainerWorkspaceIntegration : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {AppSettings::setProfileOverride(QStringLiteral("task10-integration-%1").arg(QCoreApplication::applicationPid()));AppSettings::instance().clear();}
    void cleanupTestCase() {QFile::remove(AppSettings::instance().filePath());}
    // Task 10 (screen thread, 2026-11-27): where creating and destroying a
    // container spends the screen thread's time. A workspace like a
    // station's: 15 containers, 6 of them windows, 5 free, 4 in the side
    // panel, three meters each, and a settings file padded to a few
    // hundred kB of other preferences. The numbers are printed, not judged.
    void containerChangeTimingBreakdown() {
        constexpr int kContainers = 15;
        constexpr int kWindows = 6;
        constexpr int kFree = 5;
        constexpr int kOtherPreferences = 3000;
        QTemporaryDir dir; AppSettings settings(dir.filePath("timing.settings"));
        for (int i = 0; i < kOtherPreferences; ++i) {
            settings.setValue(QStringLiteral("TimingPadding/Preference%1").arg(i), QStringLiteral("value %1 of a station preference").arg(i));
        }
        QVERIFY(settings.save());
        ContainerWorkspaceStore store(settings); ContainerContentRegistry registry;
        QWidget root; root.resize(1500, 950); auto* splitter = new QSplitter(&root); splitter->setGeometry(1200, 0, 300, 950);
        ContainerManager manager(&root, splitter); manager.setWorkspaceAdapter(&store, &registry);
        root.show(); QVERIFY(QTest::qWaitForWindowExposed(&root));
        WorkspaceDocument d;
        for (int i = 0; i < kContainers; ++i) {
            ContainerDocument c; c.id = QStringLiteral("c%1").arg(i); c.name = QStringLiteral("Container %1").arg(i);
            c.layout = ContentLayout::VerticalStack; c.config["rxSource"] = 1;
            c.dockMode = i < kWindows ? DockMode::Floating : (i < kWindows + kFree ? DockMode::OverlayDocked : DockMode::PanelDocked);
            c.geometry = QRect(40 + 30 * i, 40 + 20 * i, 300, 220);
            c.contents = {registry.makeEntry("meter.sMeter"), registry.makeEntry("meter.powerSwr"), registry.makeEntry("meter.mic")};
            d.containers.append(c);
        }
        d.mainContainerId = d.containers.last().id;
        QCOMPARE(manager.commitWorkspace(d, 0).status, CommitStatus::Saved);
        QCoreApplication::processEvents();
        QStringList lines; g_timingLines = &lines; g_previousHandler = qInstallMessageHandler(captureTiming);
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.container.timing.debug=true"));
        const auto stop = qScopeGuard([] {
            QLoggingCategory::setFilterRules(QStringLiteral("nereus.container.timing.debug=false"));
            qInstallMessageHandler(g_previousHandler); g_timingLines = nullptr;
        });
        QElapsedTimer settle;
        const auto step = [&](const QString& name, const std::function<void()>& action) {
            lines.append(QStringLiteral("--- %1").arg(name));
            action();
            settle.start();
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QCoreApplication::processEvents();
            lines.append(QStringLiteral("events after (deletes, layout, first paint): %1 ms").arg(settle.nsecsElapsed() / 1.0e6, 0, 'f', 2));
        };
        QString floatingId, freeId;
        step(QStringLiteral("create a window"), [&] {
            auto* made = manager.createContainer(1, DockMode::Floating); QVERIFY(made); floatingId = made->id();
        });
        step(QStringLiteral("create a free container"), [&] {
            auto* made = manager.createContainer(1, DockMode::OverlayDocked); QVERIFY(made); freeId = made->id();
        });
        step(QStringLiteral("destroy the window"), [&] { manager.destroyContainer(floatingId); });
        step(QStringLiteral("destroy the free container"), [&] { manager.destroyContainer(freeId); });
        for (const QString& line : std::as_const(lines)) { qInfo().noquote() << line; }
        // Creating one container builds that one alone; the other 15 are
        // walked unchanged.
        const qsizetype destroyAt = lines.indexOf(QStringLiteral("--- destroy the window"));
        QVERIFY(destroyAt > 0);
        const QStringList reconciles = lines.mid(0, destroyAt).filter(QStringLiteral("reconcile:"));
        QVERIFY(!reconciles.isEmpty());
        QVERIFY2(reconciles[0].contains(QStringLiteral("for 1 new")), qPrintable(reconciles[0]));
        QVERIFY2(reconciles[0].contains(QStringLiteral("15 unchanged")), qPrintable(reconciles[0]));
        const QStringList destroys = lines.mid(destroyAt).filter(QStringLiteral("reconcile:"));
        QVERIFY(!destroys.isEmpty());
        QVERIFY2(destroys[0].contains(QStringLiteral("for 0 new")), qPrintable(destroys[0]));
        QVERIFY(lines.filter(QStringLiteral("settings save:")).size() >= 4);
        QCOMPARE(lines.filter(QStringLiteral("create container:")).size(), 2);
        QCOMPARE(lines.filter(QStringLiteral("destroy container:")).size(), 2);
    }
    void remoteRecoveryRebuildRejectsStaleAndForeignTelemetry() {
        QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;
        RadioModel model(RadioModel::Role::Remote);model.setStationConnectionState(ConnectionState::Connected);QVERIFY(model.addSliceWithStationId(7)>=0);auto* slice=model.sliceById(7);QVERIFY(slice);slice->setStreamIndex(0);slice->setSignalPeakDbm(-61);slice->setSignalAverageDbm(-67);
        bool ready=true;QString session="current";MeterPoller poller;poller.setRemoteRadioModel(&model,[&]{return ready;});poller.setSessionIdSource([&]{return session;});poller.setRadioStatus(&model.radioStatus());
        TransmitState txState;poller.setRemoteTransmitState(&txState,[&]{return ready?QString():QStringLiteral("Snapshot unavailable");});
        poller.setRxReadingSource([&](const QJsonObject& context,int binding){return ContainerSourceAdapter::reading(&model,context,slice,binding,ready,true,{},session);});
        QWidget root;QSplitter splitter;ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);
        connect(&manager,&ContainerManager::meterContextReady,&poller,[&](MeterWidget* meter,const QJsonObject& context){poller.setTargetContext(meter,context);poller.addTarget(meter);});
        WorkspaceDocument d;ContainerDocument c;c.id="remote";c.layout=ContentLayout::VerticalStack;d.mainContainerId=c.id;
        auto rx=registry.makeEntry("meter.signal");auto properties=rx.config["properties"].toObject();properties["attack"]=1;properties["decay"]=1;properties["ignoreHistoryMs"]=0;rx.config["properties"]=properties;rx.context={{"sliceId",7},{"sessionId",session}};
        auto power=registry.makeEntry("meter.powerSwr");power.context=rx.context;c.contents={rx,power};d.containers={c};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);
        auto readRx=[&](){return qobject_cast<BarPresetItem*>(manager.contentHost("remote")->entryRows()[0].item.data());};
        auto readPower=[&](){return qobject_cast<CompositePresetItem*>(manager.contentHost("remote")->entryRows()[1].item.data());};
        QVERIFY(QMetaObject::invokeMethod(&poller,"poll",Qt::DirectConnection));
        QVERIFY(readRx());QVERIFY(readRx()->hasPrimaryReading());QCOMPARE(readRx()->primaryValue(),-61.0);QCOMPARE(poller.targetCountForTest(),1);
        ready=false;model.setStationConnectionState(ConnectionState::Disconnected);QVERIFY(QMetaObject::invokeMethod(&poller,"poll",Qt::DirectConnection));QVERIFY(!readRx()->hasPrimaryReading());
        manager.floatContainer("remote");QCOMPARE(poller.targetCountForTest(),1);QVERIFY(!readRx()->hasPrimaryReading());
        ready=true;model.setStationConnectionState(ConnectionState::Connected);slice->setSignalPeakDbm(-42);QVERIFY(QMetaObject::invokeMethod(&poller,"poll",Qt::DirectConnection));QCOMPARE(readRx()->primaryValue(),-42.0);
        QVERIFY(txState.applyStationValue("keyed",true));QVERIFY(txState.applyStationValue("forwardPowerWatts",50.0));QVERIFY(QMetaObject::invokeMethod(&poller,"poll",Qt::DirectConnection));QVERIFY(readPower()->channelHasReading(0));
        session="replacement";manager.panelDockContainer("remote");QVERIFY(!readRx()->hasPrimaryReading());QVERIFY(!readPower()->channelHasReading(0));
        QVERIFY(txState.applyStationValue("forwardPowerWatts",80.0));QVERIFY(QMetaObject::invokeMethod(&poller,"poll",Qt::DirectConnection));QVERIFY(!readPower()->channelHasReading(0));
        d=store.snapshot();for(auto& e:d.containers[0].contents){e.context["sessionId"]=session;}QCOMPARE(manager.commitWorkspace(d,d.revision).status,CommitStatus::Saved);QVERIFY(readPower()->channelHasReading(0));
        QVERIFY(txState.applyStationValue("keyed",false));QVERIFY(!readPower()->channelHasReading(0));manager.overlayDockContainer("remote");QCOMPARE(poller.targetCountForTest(),1);QVERIFY(!readPower()->channelHasReading(0));
        manager.contentHost("remote")->releaseViews();QCOMPARE(poller.targetCountForTest(),0);
    }
    void unavailableLegacyControlsRemainCommittedAcrossApplyAndRestart() {
        QTemporaryDir dir; const QString path=dir.filePath("retained.settings");
        AppSettings settings(path); TextItem text; VoiceRecordPlayItem voice;
        const QString voiceRaw=voice.serialize(); const QString discordRaw="DISCORDBTNS|0|0.5|1|0.2|0|10|3";
        const QString payload=QStringList{text.serialize(),voiceRaw,discordRaw,text.serialize()}.join(QLatin1Char('\n'));
        settings.setValue("ContainerIdList","retained");
        settings.setValue("ContainerData_retained","retained|1|17|29|341|227|true|0|0|TOPLEFT|false|true|#ff123456");
        settings.setValue("ContainerItems_retained",payload); QVERIFY(settings.save());
        ContainerContentRegistry registry; WorkspaceDocument saved;
        {
            ContainerWorkspaceStore store(settings); QWidget root; QSplitter splitter;
            ContainerManager manager(&root,&splitter); manager.setWorkspaceAdapter(&store,&registry); manager.reconcileWorkspace(store.snapshot());
            const auto original=store.snapshot(); QCOMPARE(original.containers.first().contents.size(),4);
            QCOMPARE(original.containers.first().contents[1].config.value("legacyRecord").toString(),voiceRaw);
            QCOMPARE(original.containers.first().contents[2].config.value("legacyRecord").toString(),discordRaw);
            const auto* host=manager.contentHost("retained"); QVERIFY(host); QCOMPARE(host->entryRows().size(),4);
            QVERIFY(!host->entryRows()[1].item); QVERIFY(!host->entryRows()[2].item);
            QVERIFY(!registry.isAvailable("VOICERECPLAY")); QVERIFY(!registry.isAvailable("DISCORDBTNS"));
            ContainerEditSession edit(store); auto draft=edit.draft(); draft.containers.first().name="Retained controls"; edit.setDraft(draft);
            QCOMPARE(edit.apply().status,CommitStatus::Saved); manager.floatContainer("retained"); manager.overlayDockContainer("retained");
            saved=store.snapshot(); QCOMPARE(saved.containers.first().contents,original.containers.first().contents);
        }
        AppSettings restarted(path); restarted.load(); ContainerWorkspaceStore store(restarted); QCOMPARE(store.snapshot(),saved);
        const auto backup=QJsonDocument::fromJson(restarted.value("ContainerWorkspaceBackup").toString().toUtf8()).object();
        QCOMPARE(backup["ContainerItems_retained"].toString(),payload);
    }
    void migrationDraftApplyPopRestartReturnAndLateSingleton() {
        QTemporaryDir dir;
        const QString path=dir.filePath("workspace.settings");
        const QString raw="FUTUREPLUGIN|exact customized bytes | nested\n";
        AppSettings settings(path); StationRequests station; settings.setRemoteBackend(&station);
        settings.setValue("ContainerIdList","custom");
        settings.setValue("ContainerData_custom","custom|1|17|29|341|227|true|0|0|TOPLEFT|false|true|#ff123456");
        settings.setValue("ContainerItems_custom",raw); QVERIFY(settings.save());
        ContainerContentRegistry registry;
        WorkspaceDocument saved;
        QString opaqueId, meterId, singletonId, shellId;
        QWidget originalParent, singleton(&originalParent);
        QPointer<QWidget> identity=&singleton;
        {
            ContainerWorkspaceStore store(settings); auto d=store.snapshot();
            QVERIFY(d.extensions.contains("legacySettings"));
            auto home=std::find_if(d.containers.begin(),d.containers.end(),[](const auto& c){return c.id=="custom";});
            QVERIFY(home!=d.containers.end()); QVERIFY(!home->contents.isEmpty());
            opaqueId=home->contents[0].id; const auto originalOpaque=home->contents[0];
            home->layout=ContentLayout::VerticalStack;
            auto meter=registry.makeEntry("BAR"); meterId=meter.id; meter.name="MMIO monitor";
            meter.context={{"mmioGuid","00112233-4455-6677-8899-aabbccddeeff"},{"mmioVariable","Reading"},{"future",17}};
            meter.extensions={{"plugin",QJsonObject{{"exact","retain"}}}};
            auto applet=registry.makeEntry("applet:s_meter"); singletonId=applet.id;
            home->contents.append(meter); home->contents.append(applet);
            ContainerDocument second;second.id="second";second.name="Other source";second.layout=ContentLayout::VerticalStack;second.config={{"sliceId",1}};d.containers.append(second);
            QWidget dock;QSplitter splitter;ContainerManager manager(&dock,&splitter);manager.setWorkspaceAdapter(&store,&registry);
            QCOMPARE(manager.commitWorkspace(d,d.revision).status,CommitStatus::Saved);
            const auto before=store.snapshot();
            ContainerEditSession edit(store); d=edit.draft();
            for(auto& c:d.containers) { if(c.id=="custom") {c.name="Recovered station";} if(c.id=="second") {c.name="Separate readings";} }
            edit.setDraft(d);QCOMPARE(store.snapshot(),before);QCOMPARE(edit.apply().status,CommitStatus::Saved);
            registry.attachSingleton("applet:s_meter",&singleton);QCOMPARE(registry.singletonView("applet:s_meter"),identity.data());
            ContainerArrangeController arrange(store,&manager);
            QVERIFY(arrange.move(meterId,"second",0).ok);QVERIFY(arrange.popOut(singletonId).ok);
            shellId=store.snapshot().containers.last().id;QVERIFY(store.snapshot().containers.last().popOutShell);
            QCOMPARE(*findEntry(store.snapshot(),opaqueId),originalOpaque);
            QCOMPARE(findEntry(store.snapshot(),meterId)->context,meter.context);
            QCOMPARE(registry.singletonView("applet:s_meter"),identity.data());
            saved=store.snapshot();QCOMPARE(station.requests,0);
        }
        QVERIFY(identity);QCOMPARE(registry.singletonView("applet:s_meter"),identity.data());
        {
            AppSettings restarted(path);restarted.load();restarted.setRemoteBackend(&station);
            ContainerWorkspaceStore store(restarted);QVERIFY(store.load().ok);
            QCOMPARE(store.snapshot(),saved);
            QWidget dock;QSplitter splitter;ContainerManager manager(&dock,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.reconcileWorkspace(store.snapshot());
            QCOMPARE(registry.singletonView("applet:s_meter"),identity.data());
            ContainerArrangeController arrange(store,&manager);QVERIFY(arrange.closeContainer(shellId).ok);
            const auto returned=store.snapshot();QVERIFY(findEntry(returned,singletonId));
            const auto home=std::find_if(returned.containers.cbegin(),returned.containers.cend(),[](const auto& c){return c.id=="custom";});
            QVERIFY(home!=returned.containers.cend());QCOMPARE(home->name,QString("Recovered station"));
            QCOMPARE(home->contents[0].id,opaqueId);QCOMPARE(home->contents[1].id,singletonId);
            QCOMPARE(findEntry(returned,meterId)->name,QString("MMIO monitor"));QCOMPARE(findEntry(returned,meterId)->extensions,findEntry(saved,meterId)->extensions);
            QCOMPARE(findEntry(returned,opaqueId)->config,findEntry(saved,opaqueId)->config);
            const auto backup=QJsonDocument::fromJson(restarted.value("ContainerWorkspaceBackup").toString().toUtf8()).object();QCOMPARE(backup["ContainerItems_custom"].toString(),raw);
            QCOMPARE(station.requests,0);
        }
        QVERIFY(identity);QCOMPARE(registry.singletonView("applet:s_meter"),identity.data());
        registry.returnBorrowedView(&singleton);QCOMPARE(singleton.parentWidget(),&originalParent);
    }

    // QA 2026-12-01 (STRIX): Containers > S-Meter off and on stalled the
    // screen thread long enough to leave a band in the waterfall. A
    // station-like workspace with the workspace look on (the default): the
    // Main Panel docked at the side with the S-Meter, RX and TX applets,
    // and 12 more containers, 6 of them windows. Each toggle is timed from
    // the menu's call to the end of the events it posts (layout and the
    // first paint), and the widgets given a style change are counted.
    // Last of the cases: the workspace look's live pass stays installed.
    void appletToggleTimingBreakdown() {
        const bool wasOn = WorkspacePreview::enabled();
        WorkspacePreview::setEnabledForTest(true);
        const auto restoreLook = qScopeGuard([wasOn] { WorkspacePreview::setEnabledForTest(wasOn); });
        WorkspacePreview::installLiveTheming(*qobject_cast<QApplication*>(QCoreApplication::instance()));
        constexpr int kOthers = 12;
        constexpr int kWindows = 6;
        constexpr int kOtherPreferences = 3000;
        QTemporaryDir dir; AppSettings settings(dir.filePath("toggle.settings"));
        for (int i = 0; i < kOtherPreferences; ++i) {
            settings.setValue(QStringLiteral("TimingPadding/Preference%1").arg(i), QStringLiteral("value %1 of a station preference").arg(i));
        }
        QVERIFY(settings.save());
        ContainerWorkspaceStore store(settings); ContainerContentRegistry registry;
        RadioModel model(RadioModel::Role::Remote); SliceModel slice(0);
        QWidget liveParent;
        auto* rx = new RxApplet(&slice, &model, &liveParent);
        auto* tx = new TxApplet(&model, &liveParent);
        auto* sMeter = new SMeterWidget(&liveParent);
        registry.attachSingleton("applet:rx", rx);
        registry.attachSingleton("applet:TX", tx);
        registry.attachSingleton("applet:s_meter", sMeter);
        QWidget root; root.resize(1600, 1000); auto* splitter = new QSplitter(&root); splitter->setGeometry(1250, 0, 350, 1000);
        ContainerManager manager(&root, splitter); manager.setWorkspaceAdapter(&store, &registry);
        AppletVisibilityController visibility; visibility.setWorkspaceAdapter(&store, &registry);
        root.show(); QVERIFY(QTest::qWaitForWindowExposed(&root));
        WorkspaceDocument d;
        ContainerDocument main; main.id = QStringLiteral("main"); main.name = QStringLiteral("Main Panel");
        main.layout = ContentLayout::VerticalStack; main.config["rxSource"] = 1; main.dockMode = DockMode::PanelDocked;
        main.contents = {registry.makeEntry("applet:s_meter"), registry.makeEntry("applet:rx"), registry.makeEntry("applet:TX")};
        d.containers.append(main);
        for (int i = 0; i < kOthers; ++i) {
            ContainerDocument c; c.id = QStringLiteral("c%1").arg(i); c.name = QStringLiteral("Container %1").arg(i);
            c.layout = ContentLayout::VerticalStack; c.config["rxSource"] = 1;
            c.dockMode = i < kWindows ? DockMode::Floating : DockMode::OverlayDocked;
            c.geometry = QRect(40 + 30 * i, 40 + 20 * i, 300, 220);
            c.contents = {registry.makeEntry("meter.sMeter"), registry.makeEntry("meter.powerSwr"), registry.makeEntry("meter.mic")};
            d.containers.append(c);
        }
        d.mainContainerId = main.id;
        QCOMPARE(manager.commitWorkspace(d, 0).status, CommitStatus::Saved);
        visibility.registerApplet(QStringLiteral("SMeter"), QStringLiteral("S-Meter"), true);
        QCoreApplication::processEvents();
        QCOMPARE(sMeter->parentWidget() != &liveParent, true);
        QVERIFY(sMeter->isVisible());
        // Settled: the applets' own deferred styling after the first show
        // (the live theming pass, queued restyles) is done before timing.
        QTest::qWait(200);

        // The S-Meter's own widgets are counted apart: showing it may
        // polish what it holds; nothing else may change style.
        struct StyleChanges : QObject {
            QWidget* toggled{nullptr};
            int count{0};
            int toggledCount{0};
            QStringList who;
            bool eventFilter(QObject* o, QEvent* e) override {
                if (e->type() == QEvent::StyleChange) {
                    auto* w = qobject_cast<QWidget*>(o);
                    if (w && (w == toggled || toggled->isAncestorOf(w))) { ++toggledCount; }
                    else { ++count; who << QString::fromLatin1(o->metaObject()->className()); }
                }
                return false;
            }
        } changes;
        changes.toggled = sMeter;
        const auto watch = [&changes](QWidget* top) {
            top->installEventFilter(&changes);
            for (QWidget* w : top->findChildren<QWidget*>()) { w->installEventFilter(&changes); }
        };
        watch(&root);
        for (ContainerWidget* c : manager.allContainers()) {
            if (c->window() != &root) { watch(c->window()); }
        }
        QStringList lines; g_timingLines = &lines; g_previousHandler = qInstallMessageHandler(captureTiming);
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.container.timing.debug=true"));
        const auto stop = qScopeGuard([] {
            QLoggingCategory::setFilterRules(QStringLiteral("nereus.container.timing.debug=false"));
            qInstallMessageHandler(g_previousHandler); g_timingLines = nullptr;
        });
        QVector<double> totals;
        QVector<int> restyled;
        for (int toggle = 0; toggle < 4; ++toggle) {
            const bool on = toggle % 2 == 1;
            changes.count = 0; changes.toggledCount = 0; changes.who.clear();
            lines.append(QStringLiteral("--- S-Meter %1").arg(on ? QStringLiteral("on") : QStringLiteral("off")));
            QElapsedTimer total; total.start();
            visibility.setVisible(QStringLiteral("SMeter"), on);
            const double callMs = total.nsecsElapsed() / 1.0e6;
            QCoreApplication::processEvents();
            const double allMs = total.nsecsElapsed() / 1.0e6;
            totals.append(allMs);
            restyled.append(changes.count);
            lines.append(QStringLiteral("toggle: call %1 ms, with its events %2 ms, %3 widgets restyled, %4 of them the S-Meter's %5")
                             .arg(callMs, 0, 'f', 2).arg(allMs, 0, 'f', 2).arg(changes.count + changes.toggledCount)
                             .arg(changes.toggledCount).arg(changes.who.mid(0, 8).join(QLatin1Char(' '))));
            QCOMPARE(sMeter->isVisible(), on);
        }
        for (const QString& line : std::as_const(lines)) { qInfo().noquote() << line; }
        // Both directions: what the S-Meter's own row shows changed, and
        // nothing else in the workspace is restyled for it.
        for (int count : std::as_const(restyled)) {
            QVERIFY2(count == 0, qPrintable(QStringLiteral("a toggle restyled %1 widgets").arg(count)));
        }
        // A save with nothing changed still takes the full pass and its
        // re-polish, which brings a docked panel on screen on Windows
        // (7cd61fbb9).
        changes.count = 0;
        const WorkspaceDocument again = store.snapshot();
        QCOMPARE(manager.commitWorkspace(again, again.revision).status, CommitStatus::Saved);
        QCoreApplication::processEvents();
        QVERIFY2(changes.count > 0, "a save with nothing changed re-polished nothing");
    }
};
QTEST_MAIN(TstContainerWorkspaceIntegration)
#include "tst_container_workspace_integration.moc"
