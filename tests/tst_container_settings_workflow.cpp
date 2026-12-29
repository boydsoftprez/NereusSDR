// no-port-check: NereusSDR-original complete-entry draft workflow regressions.
// Modification history (NereusSDR):
//   2026-12-16 - ANAN insets, RX and TX modes, peak hold and face choices.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-13 - Per-meter ANAN menu and focused settings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Use a full caption for the selected text contrast check.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-26 — Skip the GPU frame cases where QRhi is unavailable by
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Fix wave I3: Show next in the live editor finds the named
//                 web image in any draft container. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-25 - A control shortcut is checked by Thetis button number.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include <QtTest>
#include <QPainter>
#include "gui/meters/OtherButtonCatalog.h"
#include "gui/meters/OtherButtonItem.h"
#include "gui/meters/ButtonBoxItem.h"
#include "gui/meters/AntennaButtonItem.h"
#include "gui/meters/ModeButtonItem.h"
#include "gui/meters/TuneStepButtonItem.h"
#include "gui/containers/meter_property_editors/OtherButtonItemEditor.h"
#include "gui/containers/ContainerContentHost.h"
#include "gui/containers/ContainerControlCatalog.h"
#include <QTemporaryDir>
#include <QSplitter>
#include <QScrollArea>
#include <QFontComboBox>
#include <QScrollArea>
#include <QScrollBar>
#include <QSizeGrip>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include "gui/containers/ContainerWorkspaceStore.h"
#include <QListWidget>
#include <QMenu>
#include <QContextMenuEvent>
#include <QTimer>
#include "gui/containers/ContainerContentHost.h"
#include <QComboBox>
#include <QPushButton>
#include <QCheckBox>
#include <QScopeGuard>
#include <QTabBar>
#include <QMenu>
#include "gui/styles/WorkspacePreview.h"
#include "gui/containers/meter_property_editors/TextOverlayItemEditor.h"
#include "gui/containers/ContainerContentHost.h"
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QSignalSpy>
#include <QStyleFactory>
#include <QMouseEvent>
#include "gui/styles/AppTheme.h"
#include "gui/applets/RxApplet.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "gui/containers/ContainerArrangeController.h"
#include "gui/containers/ContainerPreviewWidget.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/meters/MeterWidget.h"
#include "gui/containers/meter_property_editors/BaseItemEditor.h"
#include "core/AppSettings.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerSettingsDialog.h"
#include "gui/containers/ContentPropertyEditor.h"
#include "gui/containers/ContainerEditSession.h"
#include "gui/containers/ContainerDocumentCodec.h"
#include "gui/meters/MeterPoller.h"
#include "gui/meters/presets/BarPresetItem.h"
#include "gui/meters/presets/CompositePresetItem.h"
#include "gui/meters/WebImageItem.h"
#include "gui/containers/meter_property_editors/WebImageItemEditor.h"
#include "NativeWindowFrames.h"
using namespace NereusSDR;
class TstContainerSettingsWorkflow:public QObject {
 Q_OBJECT
private slots:
 void ananMenuTargetsClickedMeter()
 {
    QTemporaryDir dir;
    AppSettings settings(dir.filePath("settings"));
    ContainerWorkspaceStore store(settings);
    ContainerContentRegistry registry;
    QWidget root;
    QSplitter splitter(&root);
    ContainerManager manager(&root, &splitter);
    manager.setWorkspaceAdapter(&store, &registry);
    WorkspaceDocument document;
    document.mainContainerId = "A";
    ContainerDocument container;
    container.id = "A";
    container.layout = ContentLayout::VerticalStack;
    auto first = registry.makeEntry("meter.ananMulti");
    first.context["sliceId"] = 1;
    auto second = registry.makeEntry("meter.ananMulti");
    second.context["bindingId"] = MeterBinding::SignalMaxBin;
    second.context["sliceId"] = 1;
    second.extensions["opaque"] = 37;
    container.contents = {first, second};
    document.containers = {container};
    QCOMPARE(manager.commitWorkspace(document, 0).status, CommitStatus::Saved);
    auto* host = manager.contentHost("A");
    QVERIFY(host);
    QCOMPARE(host->meterSurfaces().size(), 1);
    host->window()->resize(440, 760);
    host->window()->show();
    QVERIFY(QTest::qWaitForWindowExposed(host->window()));
    const auto initial = store.snapshot().containers.first().contents;
    const auto choose = [&](const QString& submenu, const QString& label) {
        const auto row = host->entryRows().at(1);
        auto* meter = qobject_cast<MeterWidget*>(row.widget.data());
        if (!meter || !row.item) { return false; }
        const QPoint point(meter->width() / 2, row.offset + row.height / 2);
        QContextMenuEvent event(QContextMenuEvent::Mouse, point, meter->mapToGlobal(point));
        bool found = false;
        QTimer timer;
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, &timer, [&] {
            auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (!menu) { return; }
            const auto capture = qEnvironmentVariable("TASK_EDITOR_CAPTURE_DIR");
            if (!capture.isEmpty()) { menu->grab().save(capture + "/anan-menu.png"); }
            QMenu* target = submenu.isEmpty() ? menu : nullptr;
            for (auto* action : menu->actions()) {
                if (action->menu() && action->text().startsWith(submenu) && !submenu.isEmpty()) {
                    target = action->menu();
                }
            }
            if (target) {
                for (auto* action : target->actions()) {
                    if (action->text() == label) {
                        found = true;
                        if (action->isEnabled()) { action->trigger(); }
                        break;
                    }
                }
            }
            menu->close();
        });
        timer.start(60);
        QApplication::sendEvent(meter, &event);
        return found;
    };
    const auto current = [&] { return store.snapshot().containers.first().contents.at(1); };
    QVERIFY(choose("Mapped readings", "Compression  ·  ALC Gain"));
    QVERIFY(choose("RX Mode  ·  Max Bin", "Signal Peak"));
    const auto property = [&](const QString& key) { return current().config["properties"].toObject().value(key); };
    QTRY_VERIFY(property("signalPeak").toBool());
    QVERIFY(choose("RX Mode", "Signal"));
    QTRY_COMPARE(property("signalPeak"), QJsonValue(false));
    QVERIFY(choose("RX Mode", "Sig Avg"));
    QTRY_COMPARE(current().context["bindingId"].toInt(-1), MeterBinding::SignalAvg);
    QVERIFY(choose("RX Mode", "Signal Peak"));
    QTRY_VERIFY(property("signalPeak").toBool());
    QVERIFY(choose("TX Mode", "Level"));
    QTRY_COMPARE(property("txInset").toInt(), MeterBinding::TxMic);
    QVERIFY(choose("Peak Hold", "Enabled"));
    QTRY_VERIFY(property("rxPeakHold").toBool());
    QVERIFY(choose("Peak Hold", "Reset"));
    QVERIFY(choose("Meter Face", "VU Amber"));
    QTRY_COMPARE(property("dialTheme").toInt(), 1);
    QVERIFY(choose("Meter Face", "Classic (flat)"));
    QTRY_COMPARE(property("dialTheme").toInt(), -2);
    QVERIFY(choose("Meter Face", "ANAN original"));
    QTRY_COMPARE(property("dialTheme").toInt(), -1);
    QVERIFY(choose({}, "Show insets"));
    QTRY_COMPARE(property("showInsets"), QJsonValue(false));
    QTRY_COMPARE(current().context["bindingId"].toInt(-1), MeterBinding::SignalPeak);
    QCOMPARE(current().config["properties"].toObject()["channels"].toArray().first().toObject()["bindingId"].toInt(-1),
             MeterBinding::SignalPeak);
    QVERIFY(choose("Needle motion  ·  Smooth", "Direct"));
    QTRY_COMPARE(current().config["properties"].toObject()["smoothNeedles"], QJsonValue(false));
    QVERIFY(choose("TX group", "Amps"));
    QTRY_COMPARE(current().config["properties"].toObject()["displayGroup"].toInt(), 4);
    const bool before = current().config["properties"].toObject()["showReadout"].toBool();
    QVERIFY(choose({}, "Show readouts"));
    QTRY_COMPARE(current().config["properties"].toObject()["showReadout"].toBool(), !before);
    QCOMPARE(store.snapshot().containers.first().contents.first(), initial.first());
    QCOMPARE(current().extensions, initial.last().extensions);
    QCOMPARE(current().canvasRect, initial.last().canvasRect);
    QCOMPARE(current().context["sliceId"].toInt(), 1);
    std::unique_ptr<MeterItem> restored(registry.createMeterItem(current(), nullptr, ContentRenderMode::Validation));
    auto* face = qobject_cast<CompositePresetItem*>(restored.get());
    QVERIFY(face);
    QCOMPARE(face->bindingId(), MeterBinding::SignalPeak);
    QCOMPARE(face->configuration()["smoothNeedles"], QJsonValue(false));

    int selected = -1;
    QTimer closer;
    connect(&closer, &QTimer::timeout, &closer, [&] {
        auto* dialog = qobject_cast<ContainerSettingsDialog*>(QApplication::activeModalWidget());
        if (!dialog) { return; }
        auto* contents = dialog->findChild<QListWidget*>("containerDraftContents");
        if (contents) { selected = contents->currentRow(); }
        dialog->reject();
    });
    QVERIFY(choose({}, "Meter settings…"));
    closer.start(250);
    QTRY_COMPARE(selected, 1);
 }

 void objectActionsHaveRoomInNativeEditor_data() {
    QTest::addColumn<QSize>("dialogSize");
    QTest::newRow("regular")<<QSize(1200,900);
    QTest::newRow("small")<<QSize(960,700);
 }
 void objectActionsHaveRoomInNativeEditor() {
    QFETCH(QSize,dialogSize);
    qApp->setStyle(QStyleFactory::create("Fusion"));applyDarkPalette(*qApp);applyAppBaselineQss(*qApp);
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);
    ContainerContentRegistry registry;MeterPoller poller;QWidget root;QSplitter splitter(&root);
    ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument document;document.mainContainerId="A";ContainerDocument container;container.id="A";
    container.layout=ContentLayout::VerticalStack;auto group=registry.makeEntry("OTHERBTNS");
    std::unique_ptr<MeterItem> groupItem(registry.createMeterItem(group,nullptr,ContentRenderMode::Validation));
    auto* otherButtons=qobject_cast<OtherButtonItem*>(groupItem.get());QVERIFY(otherButtons);otherButtons->setColumns(2);
    group=registry.captureMeterItem(*otherButtons,group);container.contents={group};document.containers={container};
    QCOMPARE(manager.commitWorkspace(document,0).status,CommitStatus::Saved);const auto original=store.snapshot();
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);
    dialog.findChild<QListWidget*>("containerDraftContents")->setCurrentRow(0);dialog.resize(dialogSize);dialog.show();QCoreApplication::processEvents();
    auto* duplicate=dialog.findChild<QPushButton*>("duplicateContent");auto* move=dialog.findChild<QPushButton*>("moveContent");QVERIFY(duplicate && move);
    QList<QPushButton*> actions{duplicate,move};QPushButton* add=nullptr;
    for(auto* button:dialog.findChildren<QPushButton*>()) {
        if(button->text()==QStringLiteral("Add →")) {add=button;actions.append(button);}
        if(button->parentWidget()==duplicate->parentWidget() && button->isVisible() && !actions.contains(button)) {actions.append(button);}
    }
    QVERIFY(add);
    const QString capture=qEnvironmentVariable("TASK_EDITOR_CAPTURE_DIR");
    if(!capture.isEmpty()) {QVERIFY(QDir().mkpath(capture));QVERIFY(dialog.grab().save(capture+"/actions-"+QString::fromLatin1(QTest::currentDataTag())+".png"));}
    for(auto* button:actions) {
        const QRect bounds(button->mapTo(&dialog,QPoint()),button->size());
        QVERIFY2(dialog.rect().contains(bounds),qPrintable(button->text()+" escapes the editor"));
        QVERIFY2(button->width()>=button->minimumSizeHint().width(),qPrintable(button->text()+" is narrower than its readable label"));
        for(auto* other:actions) {
            if(button==other) {continue;}
            const QRect otherBounds(other->mapTo(&dialog,QPoint()),other->size());
            QVERIFY2(!bounds.adjusted(-2,-2,3,3).intersects(otherBounds),qPrintable(button->text()+" crowds "+other->text()));
        }
    }
    dialog.reject();QCOMPARE(store.snapshot(),original);QCOMPARE(poller.targetCountForTest(),0);
 }
 // The resize grip is in the corner from the first show.
 void theResizeGripOpensInTheCorner() {
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);
    ContainerContentRegistry registry;QWidget root;QSplitter splitter(&root);
    ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);
    WorkspaceDocument document;document.mainContainerId="A";ContainerDocument container;container.id="A";
    container.layout=ContentLayout::VerticalStack;document.containers={container};
    QCOMPARE(manager.commitWorkspace(document,0).status,CommitStatus::Saved);
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);
    // Not made before the window is on its monitor: a monitor of another
    // scale would leave it where the main monitor's scale put it.
    QVERIFY(!dialog.findChild<QSizeGrip*>());
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QTRY_VERIFY(dialog.findChild<QSizeGrip*>());
    auto* grip=dialog.findChild<QSizeGrip*>();QTRY_VERIFY(grip->isVisible());
    QTRY_COMPARE(grip->geometry().bottomRight(),dialog.rect().bottomRight());
    dialog.reject();
 }
 // The wheel over a drop-down or a number box in Properties scrolls the
 // page and leaves the control alone. A number box clicked into still steps.
 void theWheelOverPropertiesScrollsThePage_data() {
    QTest::addColumn<QString>("type");
    QTest::newRow("a composite meter")<<"meter.historyGraph";
    QTest::newRow("a text overlay, with font pickers")<<"TEXTOVERLAY";
 }
 void theWheelOverPropertiesScrollsThePage() {
    QFETCH(QString,type);
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);
    ContainerContentRegistry registry;MeterPoller poller;QWidget root;QSplitter splitter(&root);
    ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument document;document.mainContainerId="A";ContainerDocument container;container.id="A";
    container.layout=ContentLayout::VerticalStack;container.contents={registry.makeEntry(type)};document.containers={container};
    QCOMPARE(manager.commitWorkspace(document,0).status,CommitStatus::Saved);
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);
    dialog.findChild<QListWidget*>("containerDraftContents")->setCurrentRow(0);
    dialog.show();QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* editor=dialog.findChild<ContentPropertyEditor*>();QVERIFY(editor);
    auto* scroll=qobject_cast<QScrollArea*>(editor->parentWidget()->parentWidget());QVERIFY(scroll);
    QScrollBar* bar=scroll->verticalScrollBar();QTRY_VERIFY(bar->maximum()>0);
    int combos=0,boxes=0,fonts=0;
    const auto wheel=[&](QWidget* over,int turn) {
        QTest::wheelEvent(dialog.windowHandle(),over->mapTo(&dialog,over->rect().center()),QPoint(0,turn));
        QCoreApplication::processEvents();
    };
    for(QWidget* control:editor->findChildren<QWidget*>()) {
        auto* combo=qobject_cast<QComboBox*>(control);auto* box=qobject_cast<QAbstractSpinBox*>(control);
        if((!combo && !box) || !control->isVisible() || !control->isEnabled() || (combo && combo->count()<2)) {continue;}
        scroll->ensureWidgetVisible(control,0,20);QCoreApplication::processEvents();
        dialog.setFocus();
        const bool down=bar->value()<bar->maximum();const int place=bar->value();
        const QVariant before=combo?QVariant(combo->currentIndex()):QVariant(box->text());
        wheel(control,down?-120:120);
        QVERIFY2((combo?QVariant(combo->currentIndex()):QVariant(box->text()))==before,qPrintable(control->objectName()));
        QVERIFY2(down?bar->value()>place:bar->value()<place,qPrintable(control->objectName()));
        combo?++combos:++boxes;if(qobject_cast<QFontComboBox*>(control)) {++fonts;}
    }
    QVERIFY(combos>0);QVERIFY(boxes>0);QCOMPARE(fonts>0,type=="TEXTOVERLAY");
 }
 // "Text" and "Text box" in the add list: the item lands on the canvas
 // with its text editor open.
 void addingATextBoxOpensItsEditor() {
    const bool before=WorkspacePreview::enabled();
    WorkspacePreview::setEnabledForTest(true);
    const auto restore=qScopeGuard([before] {WorkspacePreview::setEnabledForTest(before);});
    const QString capture=qEnvironmentVariable("TASK_EDITOR_CAPTURE_DIR");
    if(!capture.isEmpty()) {applyDarkPalette(*qApp);applyAppBaselineQss(*qApp);applyWorkspacePalette(*qApp);}
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);
    ContainerContentRegistry registry;MeterPoller poller;QWidget root;QSplitter splitter(&root);
    ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument document;document.mainContainerId="A";ContainerDocument container;container.id="A";
    container.layout=ContentLayout::FreeCanvas;document.containers={container};
    QCOMPARE(manager.commitWorkspace(document,0).status,CommitStatus::Saved);
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);dialog.resize(1300,900);dialog.show();
    auto* list=dialog.findChild<QListWidget*>("containerAvailableContents");QVERIFY(list);
    QPushButton* add=nullptr;
    for(auto* button:dialog.findChildren<QPushButton*>()) {if(button->text()==QStringLiteral("Add →")) {add=button;}}
    QVERIFY(add);
    for(const QString& title:{QStringLiteral("Text"),QStringLiteral("Text box")}) {
        const auto found=list->findItems(title,Qt::MatchExactly|Qt::MatchCaseSensitive);QCOMPARE(found.size(),1);
        list->setCurrentItem(found.first());add->click();
        const auto entry=dialog.editSession()->draft().containers.first().contents.last();
        QCOMPARE(entry.typeId,QStringLiteral("TEXTOVERLAY"));QCOMPARE(entry.name,title);
        QVERIFY(entry.freeCanvasRect().has_value());QCOMPARE(entry.freeCanvasRect()->size(),QSizeF(260,120));
        QVERIFY(dialog.findChild<TextOverlayItemEditor*>());
    }
    list->scrollToItem(list->currentItem(),QAbstractItemView::PositionAtCenter);
    QCoreApplication::processEvents();
    if(!capture.isEmpty()) {QVERIFY(QDir().mkpath(capture));QTest::qWait(300);QVERIFY(dialog.grab().save(capture+"/add-text-items.png"));
        // The offscreen platform draws no meter surface: paint the two items.
        QImage sheet(560,140,QImage::Format_ARGB32_Premultiplied);sheet.fill(WorkspacePreview::roleColour(Qt::black,"panel"));
        QPainter painter(&sheet);painter.translate(10,10);
        for(const auto& entry:dialog.editSession()->draft().containers.first().contents) {
            const std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr,ContentRenderMode::Preview));QVERIFY(item);
            item->setRect(0,0,1,1);item->paint(painter,260,120);painter.translate(280,0);
        }
        painter.end();QVERIFY(sheet.save(capture+"/text-items-drawn.png"));
    }
    dialog.reject();
 }
 void individualControlCatalogCreatesOrdinaryIndependentEntries() {
    ContainerContentRegistry registry;
    const QList<QPair<QString, OtherButtonItem::ButtonId>> actions = {
        {"mox",OtherButtonItem::ButtonId::Mox},{"tune",OtherButtonItem::ButtonId::Tun},
        {"monitor",OtherButtonItem::ButtonId::Mon},{"twoTone",OtherButtonItem::ButtonId::TwoTon},
        {"pureSignal",OtherButtonItem::ButtonId::PsA},{"anf",OtherButtonItem::ButtonId::Anf},
        {"snb",OtherButtonItem::ButtonId::Snb},{"mnf",OtherButtonItem::ButtonId::Mnf},
        {"peak",OtherButtonItem::ButtonId::PeakHold},{"ctun",OtherButtonItem::ButtonId::Ctun},
        {"vax1",OtherButtonItem::ButtonId::Vac1},{"vax2",OtherButtonItem::ButtonId::Vac2},
        {"mute",OtherButtonItem::ButtonId::Mute},{"binaural",OtherButtonItem::ButtonId::Bin},
        {"duplex",OtherButtonItem::ButtonId::Dup},{"lock",OtherButtonItem::ButtonId::LockA}};
    int shortcuts=0;for(const auto& descriptor:registry.descriptors()) {if(descriptor.typeId.startsWith("control.")) {++shortcuts;}}
    QCOMPARE(shortcuts,16);
    for(const auto& action:actions) {
        const auto entry=registry.makeEntry("control."+action.first);
        QCOMPARE(entry.typeId,QString("OTHERBTNS"));
        const auto copy=registry.makeEntry("control."+action.first);QVERIFY(copy.id!=entry.id);
        std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr));
        auto* other=qobject_cast<OtherButtonItem*>(item.get());QVERIFY(other);
        QVERIFY(other->isButtonShown(action.second));QCOMPARE(other->shownButtonCount(),1);
        const int legacy=OtherButtonCatalog::buttonIdToLegacy(action.second);QCOMPARE(other->visibleBits(),legacy>=0?uint32_t(1u<<legacy):0u);QCOMPARE(other->columns(),1);
        QSignalSpy command(other,&OtherButtonItem::otherButtonClicked);
        const auto captured=registry.captureMeterItem(*other);QCOMPARE(captured.id,entry.id);QCOMPARE(captured.typeId,QString("OTHERBTNS"));
        QCOMPARE(command.count(),0);QVERIFY(registry.validateEntry(captured).isEmpty());
    }
 }
 void otherEditorExplicitChoiceAndVisibilityKeepLegacyData() {
    ContainerContentRegistry registry;auto entry=registry.makeEntry("OTHERBTNS");
    const uint32_t originalBits=(1u<<int(OtherButtonItem::ButtonId::Mox))|(1u<<int(OtherButtonItem::ButtonId::Tun))|(1u<<int(OtherButtonItem::ButtonId::Rx2));
    const QString raw=QString("OTHERBTNS|0.17|0.21|0.57|0.23|2|7|6|%1|future-tail").arg(originalBits);
    entry.config["legacyRecord"]=raw;entry.config["future"]=QJsonObject{{"opaque",true}};entry.config["overrides"]=QJsonObject{{"7","3"}};
    std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr));auto* other=qobject_cast<OtherButtonItem*>(item.get());QVERIFY(other);
    OtherButtonItemEditor editor;QSignalSpy changed(&editor,&BaseItemEditor::propertyChanged);QSignalSpy command(other,&OtherButtonItem::otherButtonClicked);editor.setItem(other);
    QCOMPARE(changed.count(),0);QCOMPARE(other->visibleBits(),originalBits);QCOMPARE(other->columns(),3);
    auto* choice=editor.findChild<QComboBox*>("otherSingleControl");QVERIFY(choice);QCOMPARE(choice->currentData().toInt(),-1);
    auto* tune=editor.findChild<QCheckBox*>("otherVisible_3");QVERIFY(tune);tune->setChecked(false);
    QCOMPARE(other->visibleBits(),originalBits & ~(1u<<int(OtherButtonItem::ButtonId::Tun)));
    QVERIFY(other->visibleBits() & (1u<<int(OtherButtonItem::ButtonId::Rx2)));
    choice->setCurrentIndex(choice->findData(int(OtherButtonItem::ButtonId::Mox)));
    QCOMPARE(other->visibleBits(),1u<<int(OtherButtonItem::ButtonId::Mox));QCOMPARE(other->columns(),1);QCOMPARE(command.count(),0);
    const auto captured=registry.captureMeterItem(*other,entry);QCOMPARE(captured.config["legacyRecord"].toString(),raw);QCOMPARE(captured.config["future"],entry.config["future"]);
    std::unique_ptr<MeterItem> restored(registry.createMeterItem(captured,nullptr));auto* single=qobject_cast<OtherButtonItem*>(restored.get());QVERIFY(single);QCOMPARE(single->visibleBits(),other->visibleBits());QCOMPARE(single->columns(),1);
 }
 void individualPreviewAndLiveHitTestingUseExistingAction() {
    ContainerContentRegistry registry;const auto entry=registry.makeEntry("control.mox");
    for(const auto mode:{ContentRenderMode::Preview,ContentRenderMode::Live}) {
        std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr,mode));auto* other=qobject_cast<OtherButtonItem*>(item.get());QVERIFY(other);other->setRect(0,0,1,1);
        QSignalSpy command(other,&OtherButtonItem::otherButtonClicked);QSignalSpy refused(other,&ButtonBoxItem::unavailableButtonClicked);
        QMouseEvent press(QEvent::MouseButtonPress,QPointF(55,20),QPointF(55,20),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease,QPointF(55,20),QPointF(55,20),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        other->handleMousePress(&press,112,44);other->handleMouseRelease(&release,112,44);
        QCOMPARE(command.count(),mode==ContentRenderMode::Live?1:0);
        if(mode==ContentRenderMode::Live) {QCOMPARE(command.at(0).at(0).toInt(),int(OtherButtonItem::ButtonId::Mox));other->setButtonAvailable(OtherButtonItem::ButtonId::Mox,false,"Transmit is unavailable");other->handleMousePress(&press,112,44);other->handleMouseRelease(&release,112,44);QCOMPARE(command.count(),1);QCOMPARE(refused.count(),1);}
    }
 }
 void replacementWarningFitsNativePicker_data() {
    QTest::addColumn<bool>("narrowProperties");QTest::newRow("current-picker")<<false;QTest::newRow("narrow-properties")<<true;
 }
 void replacementWarningFitsNativePicker() {
    QFETCH(bool,narrowProperties);
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);
    WorkspaceDocument document;document.mainContainerId="A";ContainerDocument container;container.id="A";container.contents={registry.makeEntry("OTHERBTNS")};document.containers={container};QCOMPARE(manager.commitWorkspace(document,0).status,CommitStatus::Saved);
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);dialog.findChild<QListWidget*>("containerDraftContents")->setCurrentRow(0);dialog.resize(1400,1000);dialog.show();dialog.activateWindow();QCoreApplication::processEvents();
    auto* choice=dialog.findChild<QComboBox*>("otherSingleControl");QVERIFY(choice);QLabel* warning=nullptr;
    for(auto* label:dialog.findChildren<QLabel*>()) {if(label->text().startsWith("Choosing a single control replaces")) {warning=label;break;}}QVERIFY(warning);
    QScrollArea* properties=nullptr;for(QWidget* parent=choice->parentWidget();parent;parent=parent->parentWidget()) {if((properties=qobject_cast<QScrollArea*>(parent))) {break;}}QVERIFY(properties);
    if(narrowProperties) {properties->setFixedWidth(380);}QCoreApplication::processEvents();properties->ensureWidgetVisible(warning,20,20);QCoreApplication::processEvents();
    const QString captures=qEnvironmentVariable("TASK_CONTROL_CAPTURE_DIR");if(!captures.isEmpty()) {QVERIFY(QDir().mkpath(captures));QVERIFY(dialog.grab().save(captures+(narrowProperties?"/replacement-warning-narrow.png":"/replacement-warning-current.png")));}
    const int requiredHeight=warning->heightForWidth(warning->width());qInfo()<<"warning geometry"<<warning->geometry()<<"required wrapped height"<<requiredHeight<<"Properties viewport"<<properties->viewport()->size();
    QVERIFY2(requiredHeight>0,"The complete replacement warning must report its wrapped text height");QVERIFY2(warning->height()>=requiredHeight,"Allocated paragraph height clips the replacement warning");
    const QRect warningInViewport(warning->mapTo(properties->viewport(),QPoint()),warning->size());QVERIFY(properties->viewport()->rect().contains(warningInViewport));
    const QRect choiceInViewport(choice->mapTo(properties->viewport(),QPoint()),choice->size());QVERIFY(properties->viewport()->rect().contains(choiceInViewport));
    if(narrowProperties) {QVERIFY(properties->viewport()->width()<400);}
    const auto original=store.snapshot();dialog.reject();QCOMPARE(store.snapshot(),original);
 }
 void individualCatalogDraftAddApplyCancelAndFreeGeometry() {
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);
    WorkspaceDocument document;document.mainContainerId="A";ContainerDocument container;container.id="A";container.layout=ContentLayout::FreeCanvas;
    auto existing=registry.makeEntry("TEXT");existing.setFreeCanvasRect(QRectF(-5,10,250,30));container.contents={existing};document.containers={container};QCOMPARE(manager.commitWorkspace(document,0).status,CommitStatus::Saved);const auto original=store.snapshot();
    auto addMox=[](ContainerSettingsDialog& dialog) {
        auto* list=dialog.findChild<QListWidget*>("containerAvailableContents");if(!list) {return false;}
        for(int i=0;i<list->count();++i) {if(list->item(i)->data(Qt::UserRole).toString()=="control.mox") {list->setCurrentRow(i);for(auto* button:dialog.findChildren<QPushButton*>()) {if(button->text()==QStringLiteral("Add →")) {button->click();return true;}}return false;}}
        return false;
    };
    {ContainerSettingsDialog cancel(manager.container("A"),nullptr,&manager);QVERIFY(addMox(cancel));QCOMPARE(cancel.editSession()->draft().containers[0].contents.size(),2);cancel.reject();QCOMPARE(store.snapshot(),original);}
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);QVERIFY(addMox(dialog));
    auto draft=dialog.editSession()->draft();const auto created=draft.containers[0].contents.last();QCOMPARE(created.typeId,QString("OTHERBTNS"));QCOMPARE(created.name,QString("MOX"));QCOMPARE(created.freeCanvasRect(),std::optional<QRectF>(QRectF(0,60,112,44)));QCOMPARE(draft.containers[0].contents.first(),existing);
    const QString captures=qEnvironmentVariable("TASK_CONTROL_CAPTURE_DIR");
    if(!captures.isEmpty()) {
        QVERIFY(QDir().mkpath(captures));dialog.resize(1400,1000);dialog.show();dialog.activateWindow();QCoreApplication::processEvents();
        auto* picker=dialog.findChild<QComboBox*>("otherSingleControl");QVERIFY(picker);QCOMPARE(picker->currentData().toInt(),int(OtherButtonItem::ButtonId::Mox));
        for(QWidget* ancestor=picker->parentWidget();ancestor;ancestor=ancestor->parentWidget()) {if(auto* scroll=qobject_cast<QScrollArea*>(ancestor)) {scroll->verticalScrollBar()->setValue(picker->mapTo(scroll->widget(),QPoint()).y()-20);break;}}
        auto* available=dialog.findChild<QListWidget*>("containerAvailableContents");for(int row=0;row<available->count();++row) {if(available->item(row)->data(Qt::UserRole).toString()=="control.mox") {available->setCurrentRow(row);available->scrollToItem(available->item(row));break;}}
        QCoreApplication::processEvents();QVERIFY(dialog.grab().save(captures+"/individual-control-picker.png"));
    }
    QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);ContainerWorkspaceStore reloaded(settings);QVERIFY(reloaded.load().ok);QCOMPARE(reloaded.snapshot().containers[0].contents.last().config,created.config);
    const auto saved=store.snapshot();QVERIFY(addMox(dialog));QCOMPARE(dialog.editSession()->draft().containers[0].contents.size(),3);dialog.reject();QCOMPARE(store.snapshot(),saved);
    draft=store.snapshot();draft.containers[0].locked=true;QCOMPARE(manager.commitWorkspace(draft,draft.revision).status,CommitStatus::Saved);ContainerSettingsDialog locked(manager.container("A"),nullptr,&manager);QVERIFY(addMox(locked));QCOMPARE(locked.editSession()->draft().containers[0].contents.size(),2);
 }
 void singleControlPaintAndHitBoundsFollowViewport() {
    ContainerContentRegistry registry;auto entry=registry.makeEntry("OTHERBTNS");entry.config["legacyRecord"]=QString("OTHERBTNS|0|0|1|1|0|0|1|%1").arg(1u<<int(OtherButtonItem::ButtonId::Mox));
    std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr));auto* other=qobject_cast<OtherButtonItem*>(item.get());QVERIFY(other);QSignalSpy clicked(other,&OtherButtonItem::otherButtonClicked);
    for(const QSize& size:{QSize(64,32),QSize(112,44),QSize(220,70)}) {
        QImage image(size,QImage::Format_ARGB32_Premultiplied);image.fill(Qt::transparent);QPainter painter(&image);other->paint(painter,size.width(),size.height());painter.end();
        QVERIFY(image.pixelColor(size.width()/2,size.height()/2).alpha()>0);
        // The native cell ends before the viewport's bottom padding; paint and hit testing use that same edge.
        QVERIFY(image.pixelColor(size.width()/2,size.height()-1).alpha()<200);
        QMouseEvent press(QEvent::MouseButtonPress,QPointF(size.width()/2,size.height()-0.1),QPointF(size.width()/2,size.height()-0.1),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease,QPointF(size.width()/2,size.height()-0.1),QPointF(size.width()/2,size.height()-0.1),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
        other->handleMousePress(&press,size.width(),size.height());other->handleMouseRelease(&release,size.width(),size.height());QCOMPARE(clicked.count(),0);
    }
 }
 void individualControlStackUsesUsableCompactViewport() {
    ContainerContentRegistry registry;ContainerContentHost host(registry);ContainerDocument document;document.id="A";document.layout=ContentLayout::VerticalStack;document.contents={registry.makeEntry("control.mox"),registry.makeEntry("control.tune")};host.reconcile(document);host.resize(420,200);host.show();QCoreApplication::processEvents();
    QCOMPARE(host.entryRows().size(),2);QCOMPARE(host.entryRows()[0].height,44);QCOMPARE(host.entryRows()[1].height,44);QCOMPARE(host.meterSurfaces().first()->height(),88);
 }
 void canvasNumericResizeUsesLiveControlMinimum_data() {
    QTest::addColumn<QString>("creationId");
    QTest::addColumn<QString>("legacyRecord");
    QTest::addColumn<QSize>("expectedMinimum");
    for(const auto& control:supportedContainerControls()) {
        // The frequency lock narrows to about its padlock.
        const QSize minimum=control.creationId==QLatin1String("control.lock") ? QSize(32,32) : QSize(64,32);
        QTest::newRow(qPrintable(control.creationId))<<control.creationId<<QString()<<minimum;
    }
    const uint32_t mox=1u<<int(OtherButtonItem::ButtonId::Mox);
    const uint32_t tune=1u<<int(OtherButtonItem::ButtonId::Tun);
    const uint32_t rx2=1u<<int(OtherButtonItem::ButtonId::Rx2);
    QTest::newRow("legacy-single")<<QString("OTHERBTNS")<<QString("OTHERBTNS|0|0|1|1|0|0|1|%1").arg(mox)<<QSize(64,32);
    QTest::newRow("legacy-group-one-column")<<QString("OTHERBTNS")<<QString("OTHERBTNS|0|0|1|1|0|0|1|%1").arg(mox|tune)<<QSize(24,24);
    QTest::newRow("legacy-single-two-columns")<<QString("OTHERBTNS")<<QString("OTHERBTNS|0|0|1|1|0|0|2|%1").arg(mox)<<QSize(24,24);
    QTest::newRow("unsupported-single-action")<<QString("OTHERBTNS")<<QString("OTHERBTNS|0|0|1|1|0|0|1|%1").arg(rx2)<<QSize(24,24);
    QTest::newRow("ordinary-text")<<QString("TEXT")<<QString()<<QSize(24,24);
 }
 void canvasNumericResizeUsesLiveControlMinimum() {
    QFETCH(QString,creationId);QFETCH(QString,legacyRecord);QFETCH(QSize,expectedMinimum);
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument document;document.mainContainerId="A";ContainerDocument container;container.id="A";container.layout=ContentLayout::FreeCanvas;
    auto entry=registry.makeEntry(creationId);if(!legacyRecord.isEmpty()) {entry.config["legacyRecord"]=legacyRecord;}
    const QRectF importedRect(10.5,20.25,24,24);entry.setFreeCanvasRect(importedRect);container.contents={entry};document.containers={container};
    QCOMPARE(manager.commitWorkspace(document,0).status,CommitStatus::Saved);const auto saved=store.snapshot();
    ContainerContentHost live(registry);live.reconcile(container);QCOMPARE(live.entryRows().size(),1);
    QCOMPARE(live.entryRows().first().widget->property("freeCanvasMinimum").toSizeF(),QSizeF(expectedMinimum));
    QCOMPARE(live.captureDocument().contents.first().freeCanvasRect(),std::optional<QRectF>(importedRect));
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);
    auto* list=dialog.findChild<QListWidget*>("containerDraftContents");QVERIFY(list);list->setCurrentRow(0);
    auto* preview=dialog.findChild<ContainerPreviewWidget*>();QVERIFY(preview);
    QCOMPARE(preview->resolvedFreeCanvasRect(entry.id),importedRect);
    auto* width=dialog.findChild<QDoubleSpinBox*>("canvasWidth");auto* height=dialog.findChild<QDoubleSpinBox*>("canvasHeight");QVERIFY(width);QVERIFY(height);
    QCOMPARE(width->value(),24.);QCOMPARE(height->value(),24.);
    // Exact imported sizes survive projection; only explicit resize edits use the live minimum.
    width->setValue(12);height->setValue(12);
    const QRectF resized(10.5,20.25,expectedMinimum.width(),expectedMinimum.height());
    QCOMPARE(dialog.editSession()->draft().containers.first().contents.first().freeCanvasRect(),std::optional<QRectF>(resized));
    QCOMPARE(width->value(),double(expectedMinimum.width()));QCOMPARE(height->value(),double(expectedMinimum.height()));
    QCOMPARE(preview->freeCanvasMinimum(entry.id),QSizeF(expectedMinimum));QCOMPARE(preview->resolvedFreeCanvasRect(entry.id),resized);
    QCOMPARE(store.snapshot(),saved);
    QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);
    QCOMPARE(store.snapshot().containers.first().contents.first().freeCanvasRect(),std::optional<QRectF>(resized));
 }
 void singleControlPreviewStackSharesCompactGroupRows() {
    ContainerContentRegistry registry;MeterPoller poller;ContainerPreviewWidget preview(registry,poller);
    ContainerDocument document;document.id="A";document.layout=ContentLayout::VerticalStack;
    document.contents={registry.makeEntry("control.mox"),registry.makeEntry("control.tune"),registry.makeEntry("OTHERBTNS")};
    preview.setDocument(document);preview.resize(420,240);preview.show();QCoreApplication::processEvents();
    QCOMPARE(preview.entryBoundary(document.contents[0].id).height(),44);
    QCOMPARE(preview.entryBoundary(document.contents[1].id).height(),44);
    // A new other-buttons grid has Thetis's 3 columns: its shown buttons take 5 rows of 44.
    QCOMPARE(preview.entryBoundary(document.contents[2].id).height(),220);
 }
 void initTestCase() {AppSettings::setProfileOverride(QStringLiteral("task10-settings-%1").arg(QCoreApplication::applicationPid()));AppSettings::instance().clear();}
 void cleanupTestCase() {QFile::remove(AppSettings::instance().filePath());}
 void selectionRemainsReadableWithAndWithoutFocus_data() {
    QTest::addColumn<bool>("applicationTheme");
    QTest::newRow("application-theme")<<true;
    QTest::newRow("host-palette")<<false;
 }
 void selectionRemainsReadableWithAndWithoutFocus() {
    QFETCH(bool,applicationTheme);
    qApp->setStyle(QStyleFactory::create("Fusion"));
    if(applicationTheme) {applyDarkPalette(*qApp);applyAppBaselineQss(*qApp);}
    else {qApp->setPalette(qApp->style()->standardPalette());qApp->setStyleSheet({});}
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument document;document.mainContainerId="A";ContainerDocument container;container.id="A";
    // Use a caption for the text contrast sample. At 9 pt and 1x on
    // Windows the fallback ID "A" has only four solid dark glyph pixels.
    container.name = QStringLiteral("Main container");
    container.contents={registry.makeEntry("TEXT"),registry.makeEntry("BAR")};ContainerDocument second;second.id="B";second.name="Other container";document.containers={container,second};
    QCOMPARE(manager.commitWorkspace(document,0).status,CommitStatus::Saved);
    const auto saved=store.snapshot();
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);dialog.show();dialog.activateWindow();
    const QString baseCaptures=qEnvironmentVariable("CORE_REFRESH_CAPTURE_DIR");
    const QString captures=baseCaptures.isEmpty()?QString():baseCaptures+"/"+QString::fromLatin1(QTest::currentDataTag());
    if(!captures.isEmpty()) {QVERIFY(QDir().mkpath(captures));}
    auto checkSelection=[&](QAbstractItemView* view,const QModelIndex& index,const QString& name) {
        QCoreApplication::processEvents();
        const QPixmap pixmap=view->viewport()->grab();
        const QImage image=pixmap.toImage();const qreal scale=pixmap.devicePixelRatio();
        const QRect row=view->visualRect(index);const QRect pixels(QPoint(qRound(row.left()*scale),qRound(row.top()*scale)),QSize(qRound(row.width()*scale),qRound(row.height()*scale)));
        int cyan=0,dark=0;
        for(int y=pixels.top();y<=pixels.bottom() && y<image.height();++y) {
            for(int x=pixels.left();x<=pixels.right() && x<image.width();++x) {
                const QColor color=image.pixelColor(x,y);
                cyan+=color.green()>130 && color.blue()>160 && color.red()<60;
                dark+=color.red()<70 && color.green()<70 && color.blue()<80;
            }
        }
        qInfo()<<name<<"row"<<row<<"cyan"<<cyan<<"dark"<<dark<<"area"<<pixels.width()*pixels.height()<<"palette"<<view->palette().color(QPalette::Highlight)<<view->palette().color(QPalette::HighlightedText);
        if(!captures.isEmpty()) {QVERIFY(pixmap.save(captures+"/"+name+".png"));QVERIFY(dialog.grab().save(captures+"/"+name+"-dialog.png"));}
        QVERIFY2(cyan>pixels.width()*pixels.height()/3,qPrintable(name+" must retain a distinct cyan selection"));
        QVERIFY2(dark>5,qPrintable(name+" must render contrasting dark selection text"));
    };
    for(const QString& name:{QString("containerAvailableContents"),QString("containerDraftContents")}) {
        auto* list=dialog.findChild<QListWidget*>(name);QVERIFY(list);
        int row=0;while(row<list->count() && !(list->item(row)->flags() & Qt::ItemIsSelectable)) {++row;}
        QVERIFY(row<list->count());list->setCurrentRow(row);list->setFocus();QCoreApplication::processEvents();
        checkSelection(list,list->currentIndex(),name+"-focused");
        dialog.findChild<QLineEdit*>("containerDraftTitle")->setFocus();checkSelection(list,list->currentIndex(),name+"-unfocused");
    }
    for(const QString& name:{QString("containerHeader"),QString("containerLayout"),QString("containerPlacement"),QString("containerAnchor"),QString("containerRxSource"),QString("contentSlice"),QString("containerDraftSelection")}) {
        auto* combo=dialog.findChild<QComboBox*>(name);QVERIFY(combo);
        if(!captures.isEmpty()) {QVERIFY(combo->grab().save(captures+"/"+name+"-closed.png"));}
        combo->showPopup();QCoreApplication::processEvents();
        auto* view=combo->view();view->setCurrentIndex(combo->model()->index(0,0));view->setFocus();
        checkSelection(view,view->currentIndex(),name+"-popup-focused");
        view->clearFocus();checkSelection(view,view->currentIndex(),name+"-popup-unfocused");
        const QModelIndex hover=combo->model()->index(1,0);view->scrollTo(hover);
        const QPoint position=view->visualRect(hover).center();
        QMouseEvent move(QEvent::MouseMove,position,view->viewport()->mapToGlobal(position),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
        QApplication::sendEvent(view->viewport(),&move);
        QTRY_COMPARE(view->currentIndex(),hover);
        checkSelection(view,hover,name+"-popup-hover");
        QTest::mouseClick(view->viewport(),Qt::LeftButton,Qt::NoModifier,position);
        QTRY_COMPARE(combo->currentIndex(),1);combo->hidePopup();
    }
    QCOMPARE(store.snapshot(),saved);QCOMPARE(poller.targetCountForTest(),0);dialog.reject();
 }
    void dockAndTabChoicesApplyAndReload()
    {
        const bool before = WorkspacePreview::enabled();
        WorkspacePreview::setEnabledForTest(true);
        const auto restore = qScopeGuard([before] { WorkspacePreview::setEnabledForTest(before); });
        QTemporaryDir dir;
        AppSettings settings(dir.filePath("settings"));
        ContainerWorkspaceStore store(settings);
        ContainerContentRegistry registry;
        QWidget root;
        QSplitter splitter(&root);
        ContainerManager manager(&root, &splitter);
        manager.setWorkspaceAdapter(&store, &registry);
        WorkspaceDocument workspace;
        workspace.mainContainerId = "panels";
        ContainerDocument panel;
        panel.id = workspace.mainContainerId;
        panel.layout = ContentLayout::VerticalStack;
        panel.contents = {registry.makeEntry("applet:TX"), registry.makeEntry("applet:qrz")};
        workspace.containers = {panel};
        QCOMPARE(manager.commitWorkspace(workspace, 0).status, CommitStatus::Saved);
        {
            ContainerSettingsDialog dialog(manager.container(panel.id), nullptr, &manager);
            auto* fit = dialog.findChild<QCheckBox*>("fitToDock");
            auto* tabs = dialog.findChild<QCheckBox*>("tabbedApplets");
            QVERIFY(fit && fit->isChecked());
            QVERIFY(tabs && !tabs->isChecked());
            tabs->click();
            fit->click();
            dialog.findChild<QListWidget*>("containerDraftContents")->setCurrentRow(1);
            auto* group = dialog.findChild<QComboBox*>("appletTabGroup");
            QVERIFY(group);
            group->setEditText("Lookup");
            QVERIFY(store.snapshot().containers.first().extensions.isEmpty());
            QCOMPARE(dialog.applyDraft().status, CommitStatus::Saved);
        }
        ContainerWorkspaceStore reloaded(settings);
        const auto result = reloaded.load();
        QVERIFY(result.ok);
        const auto saved = result.document.containers.first();
        QVERIFY(!saved.extensions.value("autoFit").toBool(true));
        QVERIFY(saved.extensions.value("tabbedApplets").toBool());
        QCOMPARE(saved.contents.last().extensions.value("tabGroup").toString(), "Lookup");
        auto* host = manager.container(panel.id)->findChild<ContainerContentHost*>();
        QVERIFY(host);
        auto* strip = host->findChild<QTabBar*>("containerAppletTabs");
        QVERIFY(strip && !strip->isHidden());
        QCOMPARE(strip->tabText(1), "Lookup");
        QMenu menu;
        host->addContentsMenu(menu);
        for (auto* action : menu.actions()) {
            if (action->text() == "Group applets into tabs") { action->trigger(); }
        }
        QTRY_VERIFY(strip->isHidden());
        const auto updated = store.snapshot().containers.first();
        QVERIFY(!updated.extensions.contains("tabbedApplets"));
        QCOMPARE(updated.contents, saved.contents);
    }
 void completeRowsPropertiesApplyReloadCancelAndInvalidImport() {
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument d;d.mainContainerId="A";ContainerDocument a,b;a.id="A";a.name="Mixed readings";a.layout=ContentLayout::VerticalStack;a.config["sliceId"]=1;b.id="B";b.name="Other";
    auto bar=registry.makeEntry("meter.mic");bar.context={{"sliceId",0},{"rxSource",1},{"sessionId","foreign"},{"extension",17}};auto properties=bar.config["properties"].toObject();properties["unknown"]=QJsonObject{{"nested",true}};bar.config["properties"]=properties;
    auto opaque=registry.makeEntry("DISCORDBTNS");opaque.name="Retired legacy control";opaque.config["legacyRecord"]="DISCORDBTNS|exact customized legacy";
    auto clock=registry.makeEntry("meter.clock");clock.name="Station clocks";a.contents={bar,opaque,clock};d.containers={a,b};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);const auto original=store.snapshot();
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);auto* list=dialog.findChild<QListWidget*>("containerDraftContents");QCOMPARE(list->count(),3);QVERIFY(list->item(1)->text().contains("Retired"));QVERIFY(!list->item(0)->text().startsWith('{'));
    list->setCurrentRow(0);auto* editor=dialog.findChild<ContentPropertyEditor*>();QVERIFY(editor);auto* slice=editor->findChild<QComboBox*>("contentSlice");slice->setCurrentIndex(0);
    auto entry=dialog.editSession()->draft().containers[0].contents[0];QVERIFY(!entry.context.contains("sliceId"));QVERIFY(!entry.context.contains("rxSource"));QCOMPARE(entry.context["sessionId"].toString(),QString("foreign"));QCOMPARE(entry.context["extension"].toInt(),17);
    auto* height=editor->findChild<QSpinBox*>("rowHeight");QVERIFY(height);height->setValue(96);QVERIFY(!editor->findChild<QDoubleSpinBox*>("minValue"));
    auto* title=editor->findChild<QLineEdit*>("contentName");title->setText("Custom microphone");title->textEdited(title->text());
    entry=dialog.editSession()->draft().containers[0].contents[0];QCOMPARE(entry.name,QString("Custom microphone"));std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr,ContentRenderMode::Preview));QCOMPARE(qobject_cast<BarPresetItem*>(item.get())->preferredRowHeight(),96);QVERIFY(entry.config["properties"].toObject()["unknown"].toObject()["nested"].toBool());
    dialog.findChild<QPushButton*>("containerBackground")->setProperty("draftColor",QString("#ff182b38"));
    auto* header=dialog.findChild<QComboBox*>("containerHeader");QCOMPARE(header->count(),3);header->setCurrentIndex(1);
    const auto before=dialog.editSession()->draft();QVERIFY(!dialog.importPortableEntries("{\"format\":\"nereus.entries\",\"schemaVersion\":99}"));QCOMPARE(dialog.editSession()->draft(),before);QCOMPARE(store.snapshot(),original);
    list->setCurrentRow(1);QVERIFY(dialog.findChild<ContentPropertyEditor*>());QVERIFY(QMetaObject::invokeMethod(&dialog,"onMoveItemUp"));QCOMPARE(dialog.editSession()->draft().containers[0].contents[0].id,opaque.id);
    list->setCurrentRow(0);QVERIFY(QMetaObject::invokeMethod(&dialog,"onRemoveItem"));QCOMPARE(dialog.editSession()->draft().containers[0].contents.size(),2);
    QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);ContainerWorkspaceStore reloaded(settings);auto saved=reloaded.load();QVERIFY(saved.ok);QCOMPARE(saved.document.containers[0].header,HeaderMode::Reveal);QCOMPARE(manager.container("A")->backgroundColor(),QColor("#ff182b38"));QCOMPARE(saved.document.containers[0].contents[0].name,QString("Custom microphone"));
    QVERIFY(!dialog.editSession()->hasPendingChanges());auto* draftTitle=dialog.findChild<QLineEdit*>("containerDraftTitle");const auto savedName=draftTitle->text();draftTitle->setText("Pending after Apply");QVERIFY(dialog.editSession()->hasPendingChanges());QVERIFY(dialog.findChild<QLabel*>("containerDraftStatus")->text().contains("Pending Apply"));draftTitle->setText(savedName);QVERIFY(!dialog.editSession()->hasPendingChanges());
    const QString imported="TEXT|0|0|1|1|0|0|custom legacy";QVERIFY(dialog.importPortableEntries(imported));QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);saved=reloaded.load();const auto importedEntry=saved.document.containers[0].contents.last();QCOMPARE(importedEntry.config["legacyRecord"].toString(),imported);QVERIFY(importedEntry.extensions.contains("nereusPortableRecovery"));
    list->setCurrentRow(0);dialog.resize(1300,950);dialog.show();QCoreApplication::processEvents();const QString captures=qEnvironmentVariable("TASK9_CAPTURE_DIR");if(!captures.isEmpty()){QVERIFY(QDir().mkpath(captures));QVERIFY(dialog.grab().save(captures+"/settings-properties.png"));}
    auto draft=dialog.editSession()->draft();draft.containers[0].name="cancelled";dialog.editSession()->setDraft(draft);dialog.reject();QCOMPARE(store.snapshot(),saved.document);
 }
 void legacyChannelHydrationValidationAndHeightReselection() {
    ContainerContentRegistry registry;auto entry=registry.makeEntry("meter.powerSwr");auto props=entry.config["properties"].toObject();auto channels=props["channels"].toArray();auto first=channels[0].toObject();first["futureNested"]=QJsonObject{{"retain",19}};channels[0]=first;props["channels"]=channels;
    entry.config["legacyRecord"]=QString::fromUtf8(QJsonDocument(props).toJson(QJsonDocument::Compact));entry.config.remove("properties");entry.typeId="PowerSwrPreset";
    const QString raw=entry.config["legacyRecord"].toString();ContentPropertyEditor editor(registry);ContentEntry edited=entry;connect(&editor,&ContentPropertyEditor::entryEdited,this,[&](const ContentEntry& e){edited=e;});editor.setEntry(entry);
    auto* attack=editor.findChild<QDoubleSpinBox*>("channel0_attack");QVERIFY(attack);attack->setValue(.35);QCOMPARE(edited.config["legacyRecord"].toString(),raw);QCOMPARE(edited.config["properties"].toObject()["channels"].toArray()[0].toObject()["futureNested"].toObject()["retain"].toInt(),19);
    auto* height=editor.findChild<QSpinBox*>("faceHeight");height->setValue(240);editor.setEntry(edited);height=editor.findChild<QSpinBox*>("faceHeight");height->setValue(144);QCOMPARE(edited.config["properties"].toObject()["faceHeight"].toInt(),144);
    auto* history=editor.findChild<QSpinBox*>("channel0_historyMs");const int previous=history->value();history->setValue(100);auto* interval=editor.findChild<QSpinBox*>("channel0_updateIntervalMs");interval->setValue(300);QVERIFY(interval->value()<=history->value());
    std::unique_ptr<MeterItem> item(registry.createMeterItem(edited,nullptr,ContentRenderMode::Preview));QVERIFY(item);QCOMPARE(qobject_cast<CompositePresetItem*>(item.get())->configuration()["channels"].toArray()[0].toObject()["attack"].toDouble(),.35);QVERIFY(previous>0);
 }
 void rendererUndoKeepsIndependentNameSourceAndMmioAxes() {
    ContainerContentRegistry registry;auto entry=registry.makeEntry("meter.mic");entry.config.remove("properties");const auto original=entry;
    ContentPropertyEditor editor(registry);ContentEntry edited=entry;connect(&editor,&ContentPropertyEditor::entryEdited,this,[&](const ContentEntry& e){edited=e;});editor.setEntry(entry);
    auto* name=editor.findChild<QLineEdit*>("contentName");name->setText("Renamed legacy face");name->textEdited(name->text());auto* slice=editor.findChild<QComboBox*>("contentSlice");slice->setCurrentIndex(slice->findData(2));
    auto* height=editor.findChild<QSpinBox*>("rowHeight");const int old=height->value();height->setValue(old+24);height->setValue(old);QCOMPARE(edited.config,original.config);QCOMPARE(edited.name,QString("Renamed legacy face"));QCOMPARE(edited.context["sliceId"].toInt(),2);
    auto primitive=registry.makeEntry("BAR");editor.setEntry(primitive);auto* guid=editor.findChild<QLineEdit*>("mmioGuid");auto* variable=editor.findChild<QLineEdit*>("mmioVariable");const QString id="00112233-4455-6677-8899-aabbccddeeff";guid->setText(id);guid->editingFinished();variable->setText("alpha");variable->editingFinished();
    auto* adapter=editor.findChild<BaseItemEditor*>();QVERIFY(adapter);auto* bar=qobject_cast<BarItem*>(adapter->item());bar->setBarColor(Qt::green);adapter->propertyChanged();QCOMPARE(edited.context["mmioGuid"].toString(),id);QCOMPARE(edited.context["mmioVariable"].toString(),QString("alpha"));
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);WorkspaceDocument d;ContainerDocument c;c.id="A";d.mainContainerId=c.id;c.contents={edited};d.containers={c};QCOMPARE(store.commit(d,0).status,CommitStatus::Saved);ContainerWorkspaceStore reload(settings);const auto restored=reload.load().document.containers[0].contents[0];std::unique_ptr<MeterItem> item(registry.createMeterItem(restored,nullptr,ContentRenderMode::Preview));QVERIFY(item);QCOMPARE(item->mmioGuid(),QUuid(id));QCOMPARE(item->mmioVariable(),QString("alpha"));QCOMPARE(qobject_cast<BarItem*>(item.get())->barColor(),QColor(Qt::green));
 }
 void buttonGridColumnRangesAndNewGridColumns() {
    ContainerContentRegistry registry;
    const auto grid=[&](const ContentEntry& entry) {return std::unique_ptr<MeterItem>(registry.createMeterItem(entry,nullptr,ContentRenderMode::Preview));};
    // Fixed ranges (Thetis setup.cs); a Nereus band grid takes the band range.
    const QVector<QPair<QString,int>> fixed={{"BANDBTNS",15},{"NEREUSBAND",15},{"MODEBTNS",12},{"FILTERBTNS",12}};
    for(const auto& type:fixed) {
        const auto item=grid(registry.makeEntry(type.first));auto* box=qobject_cast<ButtonBoxItem*>(item.get());QVERIFY2(box,qPrintable(type.first));
        QCOMPARE(box->columns(),3);QCOMPARE(box->columnRange(),std::make_pair(1,type.second));
    }
    // Ranges that follow the checked buttons, at least one column.
    for(const QString type:{QStringLiteral("ANTENNABTNS"),QStringLiteral("TUNESTEPBTNS"),QStringLiteral("OTHERBTNS")}) {
        const auto item=grid(registry.makeEntry(type));auto* box=qobject_cast<ButtonBoxItem*>(item.get());QVERIFY2(box,qPrintable(type));
        QCOMPARE(box->columns(),3);QCOMPARE(box->columnRange().first,1);QVERIFY(box->columnRange().second>=1);
    }
    AntennaButtonItem antenna;QCOMPARE(antenna.columnRange(),std::make_pair(1,10));antenna.setVisibleBits(0b111);QCOMPARE(antenna.columnRange(),std::make_pair(1,3));antenna.setVisibleBits(0);QCOMPARE(antenna.columnRange(),std::make_pair(1,1));
    TuneStepButtonItem steps;steps.setVisibleBits(0b11);QCOMPARE(steps.columnRange(),std::make_pair(1,2));
    OtherButtonItem other;other.setOnlyVisible(OtherButtonItem::ButtonId::Mox);QCOMPARE(other.columnRange(),std::make_pair(1,1));
    // A saved grid keeps its count, even one outside the range.
    for(const int saved:{5,20}) {
        auto entry=registry.makeEntry("MODEBTNS");entry.config["legacyRecord"]=QString("MODEBTNS|0|0|1|1|0|0|%1|0|1023").arg(saved);
        const auto item=grid(entry);QCOMPARE(qobject_cast<ButtonBoxItem*>(item.get())->columns(),saved);
    }
 }
 void buttonGridEditorClampsColumns() {
    ModeButtonItem mode;mode.setColumns(5);
    std::unique_ptr<QWidget> editor(ContainerSettingsDialog::buildTypeSpecificEditor(&mode,nullptr));QVERIFY(editor);
    auto* spin=editor->findChild<QSpinBox*>("buttonBoxColumns");QVERIFY(spin);
    QCOMPARE(spin->minimum(),1);QCOMPARE(spin->maximum(),12);QCOMPARE(spin->value(),5);
    spin->setValue(20);QCOMPARE(spin->value(),12);QCOMPARE(mode.columns(),12);
    // Hiding antenna buttons lowers the range and a count above it.
    AntennaButtonItem antenna;antenna.setColumns(5);
    std::unique_ptr<QWidget> antennaEditor(ContainerSettingsDialog::buildTypeSpecificEditor(&antenna,nullptr));QVERIFY(antennaEditor);
    auto* antennaSpin=antennaEditor->findChild<QSpinBox*>("buttonBoxColumns");QVERIFY(antennaSpin);QCOMPARE(antennaSpin->maximum(),10);
    auto* base=qobject_cast<BaseItemEditor*>(antennaEditor.get());QVERIFY(base);QSignalSpy changed(base,&BaseItemEditor::propertyChanged);
    antenna.setVisibleBits(0b111);emit base->propertyChanged();
    QCOMPARE(antennaSpin->maximum(),3);QCOMPARE(antennaSpin->value(),3);QCOMPARE(antenna.columns(),3);QCOMPARE(changed.count(),2);
 }
 void draftCopyPasteItemSettings() {
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);
    WorkspaceDocument d;d.mainContainerId="A";ContainerDocument c;c.id="A";c.layout=ContentLayout::VerticalStack;
    auto source=registry.makeEntry("MODEBTNS");source.config["legacyRecord"]=QString("MODEBTNS|0.1|0.2|0.5|0.3|0|0|5|0|1023|0.01|0.02|4|0.75|0|0");
    auto target=registry.makeEntry("MODEBTNS");target.name="Second modes";
    c.contents={source,target,registry.makeEntry("BANDBTNS"),registry.makeEntry("DISCORDBTNS")};d.containers={c};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);const auto saved=store.snapshot();
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);auto* list=dialog.findChild<QListWidget*>("containerDraftContents");QVERIFY(list);
    QPushButton* copy=nullptr;QPushButton* paste=nullptr;
    for(auto* button:dialog.findChildren<QPushButton*>()) {if(button->text()=="Copy settings") {copy=button;} if(button->text()=="Paste settings") {paste=button;}}
    // Disabled, never hidden: each says why it cannot act.
    QVERIFY(copy);QVERIFY(paste);QVERIFY(!copy->isHidden());QVERIFY(!paste->isHidden());
    list->setCurrentRow(3);QVERIFY(!copy->isEnabled());QVERIFY(!copy->toolTip().isEmpty());QVERIFY(!paste->isEnabled());QVERIFY(!paste->toolTip().isEmpty());
    list->setCurrentRow(0);QVERIFY(copy->isEnabled());QVERIFY(!paste->isEnabled());QVERIFY(!paste->toolTip().isEmpty());
    copy->click();QVERIFY(paste->isEnabled());
    list->setCurrentRow(2);QVERIFY(!paste->isEnabled());QVERIFY(!paste->toolTip().isEmpty());
    list->setCurrentRow(1);QVERIFY(paste->isEnabled());QVERIFY(paste->toolTip().isEmpty());
    const auto before=dialog.editSession()->draft().containers[0].contents[1];
    std::unique_ptr<MeterItem> beforeItem(registry.createMeterItem(before,nullptr,ContentRenderMode::Preview));QVERIFY(beforeItem);
    paste->click();QCOMPARE(list->currentRow(),1);
    const auto after=dialog.editSession()->draft().containers[0].contents[1];
    QCOMPARE(after.id,before.id);QCOMPARE(after.name,before.name);QCOMPARE(after.canvasRect,before.canvasRect);
    std::unique_ptr<MeterItem> pasted(registry.createMeterItem(after,nullptr,ContentRenderMode::Preview));auto* box=qobject_cast<ButtonBoxItem*>(pasted.get());QVERIFY(box);
    QCOMPARE(box->columns(),5);QCOMPARE(box->cornerRadius(),4.0f);QCOMPARE(box->heightRatio(),0.75f);
    // The object keeps its place.
    QCOMPARE(box->x(),beforeItem->x());QCOMPARE(box->y(),beforeItem->y());QCOMPARE(box->itemWidth(),beforeItem->itemWidth());QCOMPARE(box->itemHeight(),beforeItem->itemHeight());
    // Draft only until Apply.
    QCOMPARE(store.snapshot(),saved);QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);
    ContainerWorkspaceStore reloaded(settings);QVERIFY(reloaded.load().ok);
    std::unique_ptr<MeterItem> applied(registry.createMeterItem(reloaded.snapshot().containers[0].contents[1],nullptr,ContentRenderMode::Preview));QCOMPARE(qobject_cast<ButtonBoxItem*>(applied.get())->columns(),5);
 }
 void duplicateInvalidLegacyEntryLeavesDraftUnchanged() {
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument d;ContainerDocument c;c.id="A";d.mainContainerId=c.id;auto e=registry.makeEntry("meter.mic");auto props=e.config["properties"].toObject();props["style"]="invalid style";e.config["properties"]=props;c.contents={e};d.containers={c};QCOMPARE(store.commit(d,0).status,CommitStatus::Saved);
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);dialog.findChild<QListWidget*>("containerDraftContents")->setCurrentRow(0);const auto original=dialog.editSession()->draft();
    dialog.findChild<QPushButton*>("duplicateContent")->click();QCOMPARE(dialog.editSession()->draft(),original);
    bool explained=false;for(auto* label:dialog.findChildren<QLabel*>()) {explained|=label->text().contains("Invalid");}QVERIFY(explained);dialog.reject();
 }
 void duplicatedShellPresentationsHaveNewHomes_data() {
    QTest::addColumn<bool>("wholeContainer");QTest::newRow("object")<<false;QTest::newRow("container")<<true;
 }
 void duplicatedShellPresentationsHaveNewHomes() {
    QFETCH(bool,wholeContainer);
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    RadioModel model(RadioModel::Role::Remote);SliceModel slice(0);QSignalSpy frequencies(&slice,&SliceModel::frequencyChanged);
    QWidget root,liveParent;RxApplet singleton(&slice,&model,&liveParent);registry.attachSingleton("applet:rx",&singleton);QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument d;d.mainContainerId="main";ContainerDocument main,home;main.id="main";home.id="B";home.layout=ContentLayout::VerticalStack;
    auto before=registry.makeEntry("TEXT"),original=registry.makeEntry("meter.mic"),after=registry.makeEntry("TEXT");original.name="Customized microphone";
    original.context={{"mmioGuid","00112233-4455-6677-8899-aabbccddeeff"},{"mmioVariable","alpha"},{"future",17}};original.extensions["unknown"]=QJsonObject{{"exact","keep"}};
    auto singletonEntry=registry.makeEntry("applet:rx");main.contents={singletonEntry};home.contents={before,original,after};d.containers={main,home};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);
    ContainerArrangeController arrange(store,&manager);QVERIFY(arrange.popOut(original.id).ok);const QString shell=store.snapshot().containers.last().id;
    const auto popped=store.snapshot().containers.last().contents.first();QVERIFY(popped.returnLocation);QCOMPARE(popped.returnLocation->containerId,QString("B"));
    QWidget* singletonParent=singleton.parentWidget();
    const QByteArray recoverySource=wholeContainer?ContainerDocumentCodec::exportContainer(store.snapshot().containers.last()):ContainerDocumentCodec::exportEntries({popped}).toUtf8();
    ContainerSettingsDialog dialog(manager.container(shell),nullptr,&manager);dialog.findChild<QListWidget*>("containerDraftContents")->setCurrentRow(0);
    QPushButton* duplicate=dialog.findChild<QPushButton*>("duplicateContent");
    if(wholeContainer) {for(auto* button:dialog.findChildren<QPushButton*>()) {if(button->text()=="Duplicate") {duplicate=button;break;}}}
    QVERIFY(duplicate);duplicate->click();const auto draft=dialog.editSession()->draft();
    const auto copy=wholeContainer?draft.containers.last().contents.first():draft.containers.last().contents.last();
    QVERIFY(copy.id!=original.id);QVERIFY2(!copy.returnLocation,"New Settings copies must not inherit a popped object's remembered home");
    QCOMPARE(copy.config,original.config);QCOMPARE(copy.context,original.context);QCOMPARE(copy.extensions["unknown"],original.extensions["unknown"]);QVERIFY(copy.extensions.contains("nereusPortableRecovery"));
    const auto recovery=copy.extensions["nereusPortableRecovery"].toObject()["records"].toArray();QVERIFY(!recovery.isEmpty());
    const QByteArray recoveredBytes=QByteArray::fromBase64(recovery.first().toObject()["sourceBase64"].toString().toLatin1());
    if(wholeContainer) {QCOMPARE(recoveredBytes,recoverySource);}
    // exportEntries gives its envelope a fresh UUID; its original entry, including
    // the active home and anchors, must still be retained exactly in recovery.
    const auto recovered=ContainerDocumentCodec::decode(QJsonDocument(QJsonDocument::fromJson(recoveredBytes).object()["workspace"].toObject()).toJson());
    QVERIFY(recovered.ok);QCOMPARE(recovered.document.containers.first().contents.first(),popped);
    QCOMPARE(copy.name,original.name+(wholeContainer?QString():QString(" copy")));
    QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);
    const QString copiedShell=wholeContainer?store.snapshot().containers.last().id:shell;
    QVERIFY(arrange.closeContainer(shell).ok);if(wholeContainer) {QVERIFY(arrange.closeContainer(copiedShell).ok);}
    const auto saved=store.snapshot();QCOMPARE(saved.containers[0].contents.size(),2);QCOMPARE(saved.containers[0].contents.first().id,singletonEntry.id);QCOMPARE(saved.containers[0].contents.last().id,copy.id);
    QCOMPARE(saved.containers[1].contents.size(),3);QCOMPARE(saved.containers[1].contents[0].id,before.id);QCOMPARE(saved.containers[1].contents[1].id,original.id);QCOMPARE(saved.containers[1].contents[2].id,after.id);
    auto returned=saved.containers[1].contents[1];returned.returnLocation=original.returnLocation;QCOMPARE(returned,original);
    ContainerWorkspaceStore reload(settings);QCOMPARE(reload.load().document,saved);QCOMPARE(frequencies.count(),0);QCOMPARE(poller.targetCountForTest(),0);QCOMPARE(registry.singletonView("applet:rx"),static_cast<QWidget*>(&singleton));QCOMPARE(singleton.parentWidget(),singletonParent);
    ContainerSettingsDialog singletonDialog(manager.container("main"),nullptr,&manager);const auto unchanged=singletonDialog.editSession()->draft();
    for(auto* button:singletonDialog.findChildren<QPushButton*>()) {if(button->text()=="Duplicate") {button->click();break;}}
    QCOMPARE(singletonDialog.editSession()->draft(),unchanged);QCOMPARE(registry.singletonView("applet:rx"),static_cast<QWidget*>(&singleton));
 }
 void containerOptionsKeepRawValuesUntilChanged_data() {
    QTest::addColumn<QJsonValue>("minimises");QTest::addColumn<QJsonValue>("unused");
    QTest::newRow("booleans")<<QJsonValue(true)<<QJsonValue(false);
    QTest::newRow("raw")<<QJsonValue("legacy preference")<<QJsonValue(QJsonObject{{"unknown",19}});
 }
 // Minimizes and Hide when slice not open are available; a saved value is
 // kept as it is until its checkbox changes.
 void containerOptionsKeepRawValuesUntilChanged() {
    QFETCH(QJsonValue,minimises);QFETCH(QJsonValue,unused);
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument d;d.mainContainerId="A";ContainerDocument a,b;a.id="A";b.id="B";a.config={{"containerMinimises",minimises},{"hidesWhenRxNotUsed",unused}};d.containers={a,b};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);const auto original=dialog.editSession()->draft();
    QList<QCheckBox*> checks;for(auto* check:dialog.findChildren<QCheckBox*>()) {if(check->text()=="Minimizes" || check->text()=="Hide when slice not open") {QVERIFY(check->isEnabled());QVERIFY(!check->toolTip().isEmpty());checks.append(check);}}
    QCOMPARE(checks.size(),2);dialog.selectDraftContainer("B");dialog.selectDraftContainer("A");QCOMPARE(dialog.editSession()->draft(),original);
    QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);ContainerWorkspaceStore reload(settings);QCOMPARE(reload.load().document.containers[0].config,a.config);
    const auto portable=ContainerDocumentCodec::importContainer(ContainerDocumentCodec::exportContainer(store.snapshot().containers[0]));QVERIFY(portable.ok);QCOMPARE(portable.document.containers[0].config,a.config);
    for(auto* check:checks) {check->click();}
    QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);const auto changed=store.snapshot().containers[0].config;
    QCOMPARE(changed.value("containerMinimises"),QJsonValue(!minimises.toBool()));QCOMPARE(changed.value("hidesWhenRxNotUsed"),QJsonValue(!unused.toBool()));
    QCOMPARE(manager.container("A")->containerMinimises(),!minimises.toBool());QCOMPARE(manager.container("A")->containerHidesWhenRxNotUsed(),!unused.toBool());
    ContainerWidget legacy;legacy.setContainerMinimises(true);legacy.setContainerHidesWhenRxNotUsed(true);ContainerSettingsDialog legacyDialog(&legacy);
    for(auto* check:legacyDialog.findChildren<QCheckBox*>()) {if(check->text()=="Minimizes" || check->text()=="Hide when slice not open") {QVERIFY(check->isEnabled());check->click();}}
    QPushButton* apply=nullptr;for(auto* button:legacyDialog.findChildren<QPushButton*>()) {if(button->text()=="Apply") {apply=button;break;}}QVERIFY(apply);apply->click();QVERIFY(!legacy.containerMinimises());QVERIFY(!legacy.containerHidesWhenRxNotUsed());
 }
 // The Slice combo offers Active slice, saved as rxSourceMode
 // followSelectedRx as the header source menu saves it; a slice choice
 // clears it again.
 void activeSliceChoiceSavesFollowSelectedRx() {
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument d;d.mainContainerId="A";ContainerDocument a;a.id="A";a.config={{"sliceId",2}};d.containers={a};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);
    {
        ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);
        auto* source=dialog.findChild<QComboBox*>("containerRxSource");QVERIFY(source);
        QCOMPARE(source->currentData().toInt(),3);
        const int active=source->findText("Active slice");QVERIFY(active>=0);QCOMPARE(source->itemData(active).toInt(),ContainerWidget::kActiveSliceSource);
        source->setCurrentIndex(active);QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);
        QCOMPARE(store.snapshot().containers[0].config.value("rxSourceMode").toString(),QStringLiteral("followSelectedRx"));
        QCOMPARE(store.snapshot().containers[0].config.value("sliceId").toInt(),2);
    }
    {
        ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);
        auto* source=dialog.findChild<QComboBox*>("containerRxSource");QVERIFY(source);
        QCOMPARE(source->currentData().toInt(),ContainerWidget::kActiveSliceSource);
        // Untouched, Apply keeps it.
        QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);
        QCOMPARE(store.snapshot().containers[0].config.value("rxSourceMode").toString(),QStringLiteral("followSelectedRx"));
        source->setCurrentIndex(source->findData(2));QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);
        const auto config=store.snapshot().containers[0].config;
        QVERIFY(!config.contains("rxSourceMode"));QCOMPARE(config.value("sliceId").toInt(),1);
    }
    {
        // Picking the same slice it had before following clears the mode.
        auto followed=store.snapshot();followed.containers[0].config["rxSourceMode"]="followSelectedRx";
        QCOMPARE(manager.commitWorkspace(followed,followed.revision).status,CommitStatus::Saved);
        ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);
        auto* source=dialog.findChild<QComboBox*>("containerRxSource");
        source->setCurrentIndex(source->findData(2));QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);
        QVERIFY(!store.snapshot().containers[0].config.contains("rxSourceMode"));
    }
    ContainerWidget legacy;ContainerSettingsDialog legacyDialog(&legacy);
    auto* legacySource=legacyDialog.findChild<QComboBox*>("containerRxSource");QVERIFY(legacySource);QCOMPARE(legacySource->findText("Active slice"),-1);
 }
 // No controls round-trips through the draft, the store and the widget.
 void noControlsRoundTrips() {
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument d;d.mainContainerId="A";ContainerDocument a;a.id="A";d.containers={a};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);
    {
        ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);
        auto* check=dialog.findChild<QCheckBox*>("containerNoControls");QVERIFY(check);QCOMPARE(check->text(),QStringLiteral("No controls"));QVERIFY(!check->isChecked());
        check->click();QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);
        QCOMPARE(store.snapshot().containers[0].config.value("noControls"),QJsonValue(true));QVERIFY(manager.container("A")->noControls());
    }
    ContainerWorkspaceStore reload(settings);QCOMPARE(reload.load().document.containers[0].config.value("noControls"),QJsonValue(true));
    {
        ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);
        auto* check=dialog.findChild<QCheckBox*>("containerNoControls");QVERIFY(check->isChecked());
        check->click();QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);
        QCOMPARE(store.snapshot().containers[0].config.value("noControls"),QJsonValue(false));QVERIFY(!manager.container("A")->noControls());
    }
    ContainerWidget legacy;ContainerSettingsDialog legacyDialog(&legacy);
    auto* check=legacyDialog.findChild<QCheckBox*>("containerNoControls");QVERIFY(check);check->click();
    QPushButton* apply=nullptr;for(auto* button:legacyDialog.findChildren<QPushButton*>()) {if(button->text()=="Apply") {apply=button;break;}}QVERIFY(apply);apply->click();QVERIFY(legacy.noControls());
 }
 // Fix wave R2: the Units row offers Follow global (a new item's choice)
 // and each unit.
 void legacySignalUnitsUseGlobalPreferences() {
    ContainerContentRegistry registry;ContentPropertyEditor editor(registry);editor.setEntry(registry.makeEntry("SIGNALTEXT"));
    auto* units=editor.findChild<QComboBox*>("signalUnits");QVERIFY(units);QVERIFY(units->isEnabled());QVERIFY(units->toolTip().contains("global multimeter"));
    QCOMPARE(units->itemText(0),QString("Follow global"));QCOMPARE(units->currentIndex(),0);
 }
 void retainedReturnOrderAndLockedAtomicFailure() {
    WorkspaceDocument d;d.mainContainerId="main";ContainerDocument main,home,shell;main.id="main";home.id="home";shell.id="shell";ContentEntry before,after,returned,unknown;before.id="before";after.id="after";returned.id="returned";unknown.id="unknown";before.typeId=after.typeId=returned.typeId="TEXT";unknown.typeId="future";unknown.config["raw"]="opaque";returned.returnLocation=ReturnLocation{"home","before","after",{}};unknown.returnLocation=ReturnLocation{"missing",{},{},{}};home.contents={before,after};shell.contents={returned,unknown};d.containers={main,home,shell};
    auto locked=d;locked.containers[1].locked=true;const auto original=locked;QVERIFY(!ContainerArrangeController::returnBatch(locked,2,locked.containers[2].contents).ok);QCOMPARE(locked,original);
    QVERIFY(ContainerArrangeController::returnBatch(d,2,d.containers[2].contents).ok);d.containers.removeLast();QCOMPARE(d.containers[1].contents[1].id,returned.id);QCOMPARE(d.containers[0].contents[0].config,unknown.config);
 }
 void nativeMixedPreviewHasCachedReadingActualAppletAndLegacyContent() {
    NEREUS_SKIP_WITHOUT_QRHI();
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    RadioModel model(RadioModel::Role::Remote);SliceModel slice(0);QWidget root,liveParent;RxApplet applet(&slice,&model,&liveParent);applet.resize(520,300);liveParent.show();applet.show();registry.attachSingleton("applet:rx",&applet);
    QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument d;d.mainContainerId="A";ContainerDocument a;a.id="A";a.name="Station monitor";a.layout=ContentLayout::VerticalStack;a.header=HeaderMode::Reveal;
    auto face=registry.makeEntry("meter.mic");face.name="Microphone peak / average";auto props=face.config["properties"].toObject();props["titleColor"]="#ffff6e40";props["rowHeight"]=96;face.config["properties"]=props;
    auto legacy=registry.makeEntry("BAR");legacy.name="Customized legacy bar";std::unique_ptr<MeterItem> legacyItem(registry.createMeterItem(legacy,nullptr,ContentRenderMode::Preview));auto* bar=qobject_cast<BarItem*>(legacyItem.get());bar->setBindingId(MeterBinding::TxMic);bar->setBarColor(QColor("#33aadd"));legacy=registry.captureMeterItem(*bar,legacy);legacy.config["retainedPluginConfig"]=QJsonObject{{"future",true}};
    auto unavailable=registry.makeEntry("DISCORDBTNS");unavailable.name="Retained retired control";unavailable.extensions["unavailableReason"]="Retired — original customized record retained";
    a.contents={face,registry.makeEntry("applet:rx"),legacy,unavailable};d.containers={a};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);const auto parent=applet.parentWidget();root.resize(700,500);root.show();
    poller.setInTx(true);poller.handOutTxReadingForTest(MeterBinding::TxMicPeak,-4);poller.handOutTxReadingForTest(MeterBinding::TxMic,-8);
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);dialog.findChild<QListWidget*>("containerDraftContents")->setCurrentRow(0);dialog.resize(1300,1050);dialog.show();
    auto* preview=dialog.findChild<ContainerPreviewWidget*>();QVERIFY(preview);auto* meter=preview->findChild<MeterWidget*>();QVERIFY(meter);auto* mic=qobject_cast<BarPresetItem*>(meter->items()[0]);QVERIFY(mic && mic->hasPrimaryReading());
    for(int timestamp=0;timestamp<=500;timestamp+=100) {poller.frameAdvanced(timestamp);}
    QVERIFY(mic->primaryValue()>-10);
#ifdef NEREUS_METER_GPU
    QSignalSpy frames(meter,&QRhiWidget::frameSubmitted);NEREUS_VERIFY_FRAME(NativeWindowFrames::requestFrame(*meter,frames,3000));QVERIFY(!meter->grabFramebuffer().isNull());
#else
    QCoreApplication::processEvents();
#endif
    const QString captures=qEnvironmentVariable("TASK9_CAPTURE_DIR");if(!captures.isEmpty()) {QVERIFY(QDir().mkpath(captures));QVERIFY(dialog.grab().save(captures+"/settings-mixed-native.png"));
        auto* scroll=qobject_cast<QScrollArea*>(preview->parentWidget()->parentWidget());QVERIFY(scroll);
        scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
        dialog.findChild<QListWidget*>("containerDraftContents")->setCurrentRow(2);QCoreApplication::processEvents();
        QVERIFY(dialog.grab().save(captures+"/settings-legacy-properties.png"));
        dialog.findChild<QListWidget*>("containerDraftContents")->setCurrentRow(3);QCoreApplication::processEvents();
        QVERIFY(dialog.grab().save(captures+"/settings-unavailable.png"));
    }
    QCOMPARE(applet.parentWidget(),parent);QCOMPARE(poller.targetCountForTest(),0);dialog.reject();
 }
 void singletonImportsMoveOnlyAndRecoveryCommits() {
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    QWidget root,liveParent,singleton(&liveParent);registry.attachSingleton("applet:rx",&singleton);QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    WorkspaceDocument d;d.mainContainerId="A";ContainerDocument a,b,c;a.id="A";b.id="B";c.id="C";a.layout=b.layout=c.layout=ContentLayout::VerticalStack;auto applet=registry.makeEntry("applet:rx");applet.extensions["portableImportedEntry"]="user metadata";auto before=registry.makeEntry("BAR"),after=registry.makeEntry("TEXT");b.contents={before,applet,after};d.containers={a,b,c};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);auto* parent=singleton.parentWidget();
    ContainerSettingsDialog dialog(manager.container("C"),nullptr,&manager);
    ContainerDocument imported;imported.id="portable";imported.layout=ContentLayout::VerticalStack;auto meter=registry.makeEntry("meter.mic");meter.returnLocation=ReturnLocation{imported.id,applet.id,"external",{}};imported.contents={applet,meter};
    QVERIFY(dialog.importPortableContainer(ContainerDocumentCodec::exportContainer(imported)));auto draft=dialog.editSession()->draft();QCOMPARE(draft.containers[1].contents.size(),2);QCOMPARE(draft.containers[2].contents[0].id,applet.id);QCOMPARE(singleton.parentWidget(),parent);QCOMPARE(store.snapshot().containers[1].contents[1].id,applet.id);
    const auto moved=draft.containers[2].contents[0];QVERIFY(moved.returnLocation);QCOMPARE(moved.returnLocation->containerId,QString("B"));QCOMPARE(moved.returnLocation->beforeId,before.id);QCOMPARE(moved.returnLocation->afterId,after.id);QCOMPARE(moved.extensions["portableImportedEntry"].toString(),QString("user metadata"));
    QCOMPARE(draft.containers[2].contents[1].returnLocation->beforeId,applet.id);QCOMPARE(draft.containers[2].contents[1].returnLocation->containerId,QString("C"));
    QCOMPARE(dialog.applyDraft().status,CommitStatus::Saved);QVERIFY(singleton.parentWidget()!=parent);ContainerWorkspaceStore reload(settings);QVERIFY(reload.load().document.containers[2].contents[0].extensions.contains("nereusPortableRecovery"));QCOMPARE(poller.targetCountForTest(),0);
    auto locked=dialog.editSession()->draft();locked.containers[1].locked=true;dialog.editSession()->setDraft(locked);dialog.selectDraftContainer("C");const auto beforeFailed=dialog.editSession()->draft();
    QPushButton* remove=nullptr;for(auto* button:dialog.findChildren<QPushButton*>()) {if(button->text()=="Remove / return contents") {remove=button;break;}}QVERIFY(remove);remove->click();QCOMPARE(dialog.editSession()->draft(),beforeFailed);
 }

 // Fix wave I3: Show next in the live editor (ContentPropertyEditor's web
 // image editor) selects the named web image, in this container first, then
 // in another draft container (Thetis btnWebImage_goto_next_Click).
 void showNextInTheLiveEditorFindsTheNamedWebImage() {
    QTemporaryDir dir;AppSettings settings(dir.filePath("settings"));ContainerWorkspaceStore store(settings);ContainerContentRegistry registry;MeterPoller poller;
    QWidget root;QSplitter splitter(&root);ContainerManager manager(&root,&splitter);manager.setWorkspaceAdapter(&store,&registry);manager.setPreviewPoller(&poller);
    const auto webImage=[&registry](const QString& name) {
        auto entry=registry.makeEntry("WEBIMAGE");entry.name=name;
        std::unique_ptr<MeterItem> item(registry.createMeterItem(entry,nullptr,ContentRenderMode::Preview));
        auto* web=qobject_cast<WebImageItem*>(item.get());web->setGuid(QUuid::createUuid());
        const QString id=web->fourChar();return std::make_pair(registry.captureMeterItem(*web,entry),id);
    };
    const auto [first,firstId]=webImage("First");const auto [second,secondId]=webImage("Second");const auto [other,otherId]=webImage("Other");
    QVERIFY(firstId!=secondId && secondId!=otherId && firstId!=otherId);
    WorkspaceDocument d;d.mainContainerId="A";ContainerDocument a,b;a.id="A";a.name="Images";a.layout=ContentLayout::VerticalStack;b.id="B";b.name="More images";b.layout=ContentLayout::VerticalStack;
    a.contents={first,second};b.contents={other};d.containers={a,b};QCOMPARE(manager.commitWorkspace(d,0).status,CommitStatus::Saved);
    ContainerSettingsDialog dialog(manager.container("A"),nullptr,&manager);auto* list=dialog.findChild<QListWidget*>("containerDraftContents");QCOMPARE(list->count(),2);
    const auto showNext=[&dialog](const QString& id) {
        auto* editor=dialog.findChild<ContentPropertyEditor*>();QVERIFY(editor);
        auto* web=editor->findChild<WebImageItemEditor*>();QVERIFY(web);emit web->showNextRequested(id);
    };
    // In this container.
    list->setCurrentRow(0);showNext(secondId);QTRY_COMPARE(list->currentRow(),1);
    // In another container: the dialog switches to it.
    showNext(otherId);
    auto* selection=dialog.findChild<QComboBox*>("containerDraftSelection");
    QTRY_COMPARE(selection->currentData().toString(),QString("B"));QTRY_COMPARE(list->currentRow(),0);QCOMPARE(list->item(0)->text(),QString("Other"));
    // And back again.
    showNext(firstId);QTRY_COMPARE(selection->currentData().toString(),QString("A"));QTRY_COMPARE(list->currentRow(),0);
    // An ID no draft holds changes nothing.
    QVERIFY(!dialog.selectDraftWebImage(QStringLiteral("ZZZZ")));QCOMPARE(list->currentRow(),0);
    dialog.reject();
 }
};
QTEST_MAIN(TstContainerSettingsWorkflow)
#include "tst_container_settings_workflow.moc"
