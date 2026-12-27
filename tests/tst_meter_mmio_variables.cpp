// no-port-check: NereusSDR-original test; it checks values cited from Thetis.
// =================================================================
// tests/tst_meter_mmio_variables.cpp  (NereusSDR)
// =================================================================
//
// Several data source (MMIO) variables per container item, after Thetis
// MeterVariables: the per-type count, the second variable driving the AGC
// bar's average marker through the widget and the poller, the
// mmioVariables context key (absent when unused, round-tripped through
// capture, restore and the portable codec) and the editor's row pairs.
//
// Modification history (NereusSDR):
//   2026-10-26 - Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#include <QtTest>
#include <QCheckBox>
#include <QDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QSpinBox>
#include <QTimer>
#include "gui/applets/AudioToolsDialog.h"
#include "models/SliceModel.h"
#include "gui/containers/MmioEndpointsDialog.h"
#include <QSignalSpy>

#include "core/mmio/MmioEndpoint.h"
#include "models/AudioTools.h"
#include "models/MainPowerMeter.h"
#include "models/RadioModel.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerDocumentCodec.h"
#include "gui/containers/ContentPropertyEditor.h"
#include "gui/meters/MeterItem.h"
#include "gui/meters/MeterPoller.h"
#include "gui/meters/MeterWidget.h"
#include "gui/meters/presets/BarPresetItem.h"

#include <cmath>
#include <limits>
#include <memory>

using namespace NereusSDR;

namespace {

int dataSourceRows(const ContentPropertyEditor& editor)
{
    int rows = 0;
    for (const QLineEdit* edit : editor.findChildren<QLineEdit*>()) {
        if (edit->objectName().startsWith(QLatin1String("mmioGuid"))) { ++rows; }
    }
    return rows;
}

// Advance the item's meter until its smoothing settles.
void settle(BarPresetItem& bar, qint64& now)
{
    for (int i = 0; i < 200; ++i) { now += 100; bar.advanceMeter(now); }
}

} // namespace

class TstMeterMmioVariables : public QObject {
    Q_OBJECT
private slots:
    void dataSourcesOpenOnceForTheLocalCoreOnly()
    {
        for (const auto role : {RadioModel::Role::Remote, RadioModel::Role::Local}) {
            RadioModel model(role);
            QWidget owner;
            QMenu menu;
            registerAudioTools(&menu, &model, &owner);
            QAction* sources = nullptr;
            for (auto* action : menu.actions()) {
                if (action->text().contains(QStringLiteral("Meter Data Sources"))) {
                    sources = action;
                }
            }
            if (role == RadioModel::Role::Remote) {
                QVERIFY(!sources);
                continue;
            }
            QVERIFY(sources && sources->isEnabled());
            sources->trigger();
            sources->trigger();
            const auto dialogs = owner.findChildren<MmioEndpointsDialog*>();
            QCOMPARE(dialogs.size(), 1);
            QVERIFY(dialogs.first()->isVisible());
            dialogs.first()->close();
            QTRY_VERIFY(owner.findChildren<MmioEndpointsDialog*>().isEmpty());
        }
    }

    // The Audio Chain window names the slice by its letter.
    void audioChainNamesTheSliceByItsLetter()
    {
        RadioModel model;
        SliceModel slice(3);
        QWidget owner;
        QMenu menu;
        AudioToolReceivers receivers;
        receivers.selected = [&slice] { return &slice; };
        registerAudioTools(&menu, &model, &owner, receivers);
        for (QAction* action : menu.actions()) {
            if (action->text().contains(QStringLiteral("Audio Chain"))) { action->trigger(); }
        }
        QStringList titles;
        for (QLabel* label : owner.findChildren<QLabel*>()) { titles.append(label->text()); }
        QVERIFY2(titles.contains(QStringLiteral("RX · Slice D")), qPrintable(titles.join(QLatin1Char('|'))));
    }

    void variableCountFollowsThetisMeterVariables()
    {
        // From Thetis MeterManager.cs:22684-22738 [v2.10.3.15].
        for (const char* type : {"meter.adc", "meter.agc", "meter.mic", "meter.alc", "meter.eq",
                                 "meter.leveler", "meter.comp", "meter.cfc", "meter.crossNeedle",
                                 "meter.historyGraph", "meter.customBar"}) {
            QCOMPARE(MeterItem::mmioVariableCount(QLatin1String(type)), 2);
        }
        QCOMPARE(MeterItem::mmioVariableCount(QStringLiteral("meter.ananMulti")), 7);
        QCOMPARE(MeterItem::mmioVariableCount(QStringLiteral("meter.signal")), 1);
        QCOMPARE(MeterItem::mmioVariableCount(QStringLiteral("meter.agcGain")), 1);
        QCOMPARE(MeterItem::mmioVariableCount(QStringLiteral("BAR")), 1);
        QCOMPARE(MeterItem::mmioVariableCount(QStringLiteral("meter.clock")), 0);
    }

    void perIndexBindingsKeepIndexZeroAsTheExistingPair()
    {
        BarPresetItem bar;
        const QUuid first = QUuid::createUuid();
        const QUuid second = QUuid::createUuid();
        bar.setMmioBinding(first, QStringLiteral("alpha"));
        QCOMPARE(bar.mmioGuid(0), first);
        QCOMPARE(bar.mmioVariable(0), QStringLiteral("alpha"));
        bar.setMmioBinding(0, second, QStringLiteral("beta"));
        QCOMPARE(bar.mmioGuid(), second);
        QCOMPARE(bar.mmioVariable(), QStringLiteral("beta"));
        bar.clearMmioBinding();
        QVERIFY(!bar.hasAnyMmioBinding());
        bar.setMmioBinding(1, first, QStringLiteral("gamma"));
        QVERIFY(!bar.hasMmioBinding());
        QVERIFY(bar.hasMmioBinding(1));
        QVERIFY(bar.hasAnyMmioBinding());
        QCOMPARE(bar.mmioSourceKey(1), first.toString(QUuid::WithoutBraces) + QChar(0) + QStringLiteral("gamma"));
        bar.setMmioBinding(1, first, QStringLiteral("--DEFAULT--"));
        QVERIFY(!bar.hasMmioBinding(1));
        // Out of range indexes are ignored.
        bar.setMmioBinding(MeterItem::kMaxMmioVariables, first, QStringLiteral("x"));
        QVERIFY(bar.mmioGuid(MeterItem::kMaxMmioVariables).isNull());
        QVERIFY(bar.mmioVariable(-1).isEmpty());
    }

    void agcSecondVariableDrivesTheAverageMarker()
    {
        ContainerContentRegistry registry;
        const QUuid guid = QUuid::createUuid();
        ContentEntry entry = registry.makeEntry(QStringLiteral("meter.agc"));
        entry.context.insert(QStringLiteral("mmioVariables"),
                             QJsonArray{QJsonObject{{"guid", guid.toString(QUuid::WithoutBraces)}, {"variable", "avg"}}});
        MeterWidget widget;
        auto* bar = qobject_cast<BarPresetItem*>(registry.createMeterItem(entry, &widget, ContentRenderMode::Preview));
        QVERIFY(bar);
        QVERIFY(!bar->hasMmioBinding());
        QVERIFY(bar->hasMmioBinding(1));
        widget.addItem(bar);
        qint64 now = 0;
        bar->advanceMeter(now);

        widget.updateMmioValue(bar, 1, -40.0);
        // The radio's own average reading no longer moves the marker.
        widget.updateMeterValue(MeterBinding::AgcAvg, -100.0);
        settle(*bar, now);
        QVERIFY(bar->hasAverageReading());
        QVERIFY2(std::abs(bar->averageValue() - -40.0) < 0.5, qPrintable(QString::number(bar->averageValue())));

        // The main reading still comes from the radio.
        widget.updateMeterValue(MeterBinding::AgcPeak, 10.0);
        settle(*bar, now);
        QVERIFY(bar->hasPrimaryReading());
        QVERIFY2(std::abs(bar->primaryValue() - 10.0) < 0.5, qPrintable(QString::number(bar->primaryValue())));

        // A source without a reading hides the marker.
        widget.updateMmioValue(bar, 1, -400.0, QStringLiteral("External meter source is unavailable."));
        QVERIFY(!bar->hasAverageReading());
    }

    void pollerDeliversEveryVariable()
    {
        MeterPoller poller;
        MmioEndpoint endpoint;
        endpoint.setGuid(QUuid::createUuid());
        const QUuid guid = endpoint.guid();
        const QString prefix = guid.toString(QUuid::WithoutBraces) + QLatin1Char('.');
        endpoint.mergeBatch({{prefix + "avg", -55.0}});
        poller.setMmioEndpointSourceForTest([&](const QUuid& requested) -> MmioEndpoint* {
            return requested == guid ? &endpoint : nullptr;
        });
        MeterWidget widget;
        auto* bar = new BarPresetItem(&widget);
        bar->configureVariant(QStringLiteral("Agc"));
        bar->setMmioBinding(1, guid, QStringLiteral("avg"));
        widget.addItem(bar);
        QSignalSpy feed(&poller, &MeterPoller::mmioReadingUpdated);
        poller.addTarget(&widget);
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QCOMPARE(feed.count(), 1);
        QCOMPARE(feed.first().at(1).toString(), QStringLiteral("avg"));
        qint64 now = 0;
        settle(*bar, now);
        QVERIFY(bar->hasAverageReading());
        QVERIFY2(std::abs(bar->averageValue() - -55.0) < 0.5, qPrintable(QString::number(bar->averageValue())));

        // A copy of the item in another widget replays the cached reading.
        MeterWidget preview;
        auto* copy = new BarPresetItem(&preview);
        copy->configureVariant(QStringLiteral("Agc"));
        copy->setMmioBinding(1, guid, QStringLiteral("avg"));
        preview.addItem(copy);
        poller.replayReadings(&preview, {});
        settle(*copy, now);
        QVERIFY(copy->hasAverageReading());
        QVERIFY2(std::abs(copy->averageValue() - -55.0) < 0.5, qPrintable(QString::number(copy->averageValue())));
    }

    void localWaveNodeRequiresValidNamedSource()
    {
        MeterPoller poller;
        MmioEndpoint source;
        source.setGuid(QUuid::createUuid());
        source.setName(QStringLiteral("Local bridge"));
        const auto guid = source.guid();
        const auto variable = QStringLiteral("refpwr4");
        const auto key = guid.toString(QUuid::WithoutBraces) + QLatin1Char('.') + variable;
        poller.setMmioEndpointSourceForTest([&](const QUuid& id) {
            return id == guid ? &source : nullptr;
        });
        MeterWidget widget;
        auto* power = new TextItem(&widget);
        widget.addItem(power);
        poller.addTarget(&widget);
        const auto tick = [&] {
            QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection);
        };
        QVERIFY(poller.measurementDescription(power).isEmpty());
        power->setMmioBinding(guid, variable);
        tick();
        QVERIFY(power->value() < 0);
        source.mergeBatch({{key, 0.0}});
        tick();
        QCOMPARE(power->value(), 0.0);
        QVERIFY(poller.measurementDescription(power).contains(QStringLiteral("Local bridge")));
        source.mergeBatch({{key, std::numeric_limits<double>::quiet_NaN()}});
        tick();
        QVERIFY(power->value() < 0);
        source.mergeBatch({{key, 1.5}});
        tick();
        QCOMPARE(power->value(), 1.5);
        power->setMmioBinding(QUuid::createUuid(), variable);
        tick();
        QVERIFY(power->value() < 0);
    }

    void remoteWaveNodeUsesBoundStationSensorAndExpires()
    {
        RadioModel model(RadioModel::Role::Remote);
        model.setStationConnectionState(ConnectionState::Connected);
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);
        const QUuid guid = QUuid::createUuid();
        const QString name = QStringLiteral("fwdpwr2");
        const QString prefix = guid.toString(QUuid::WithoutBraces) + QLatin1Char('.');
        MmioEndpoint local;
        local.setGuid(guid);
        local.mergeBatch({{prefix + name, 77.0}, {prefix + "generic", 99.0}});
        MeterPoller poller;
        poller.setRemoteRadioModel(&model, [] { return true; });
        poller.setMmioEndpointSourceForTest([&](const QUuid&) { return &local; });
        MeterWidget widget;
        auto* power = new TextItem(&widget);
        power->setMmioBinding(guid, name);
        widget.addItem(power);
        auto* generic = new TextItem(&widget);
        generic->setMmioBinding(guid, QStringLiteral("generic"));
        widget.addItem(generic);
        QSignalSpy requests(tools, &AudioTools::remoteRead);
        poller.addTarget(&widget);
        const auto tick = [&] {
            QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection);
        };
        tick();
        QCOMPARE(requests.size(), 0); // hidden target
        QCOMPARE(generic->value(), 99.0);
        QVERIFY(power->value() < 0); // never substitute the local adapter
        const auto feed = [&](int request, int sensor, double watts, int age) {
            QVERIFY(tools->beginRead(request, -2, sensor));
            const QJsonObject entry{{"name", "Test bridge"}, {"fwdpwr", watts},
                                    {"ageMs", QJsonObject{{"fwdpwr", age}}}};
            const QJsonObject provider{{guid.toString(), entry}};
            tools->acceptRead(request, QString::fromUtf8(QJsonDocument(provider).toJson()));
            tick();
        };
        feed(1, 1, 14.0, 0);
        QVERIFY(power->value() < 0);
        feed(2, 2, 25.0, 500);
        QCOMPARE(power->value(), 25.0);
        QVERIFY(poller.measurementDescription(power).contains(QStringLiteral("Test bridge")));
        QVERIFY(poller.measurementDescription(power).contains(QStringLiteral("live")));
        feed(3, 2, 24.0, 2001);
        QVERIFY(power->value() < 0);
        QVERIFY(power->bindingUnavailableReason(power->bindingId()).contains("stale"));
        QVERIFY(poller.measurementDescription(power).contains(QStringLiteral("stale")));
        feed(4, 2, 23.0, 0);
        QCOMPARE(power->value(), 23.0);
        poller.setTargetContext(&widget, {{"sessionId", "another-station"}});
        QVERIFY(power->value() < 0);
        tick();
        QVERIFY(power->value() < 0);
        QCOMPARE(generic->value(), 99.0);
        poller.setTargetContext(&widget, {});
        QCOMPARE(power->value(), 23.0);
        widget.show();
        tick();
        QCOMPARE(requests.size(), 1);
        QCOMPARE(requests.first().at(1).toInt(), 2);
        model.setStationConnectionState(ConnectionState::Disconnected);
        tick();
        QVERIFY(power->value() < 0);
        QCOMPARE(generic->value(), 99.0);
    }

    void nativeWaveNodeFace_data()
    {
        QTest::addColumn<bool>("dialog");
        QTest::newRow("container") << false;
        QTest::newRow("audio tools") << true;
    }

    void nativeWaveNodeFace()
    {
        QFETCH(bool, dialog);
        RadioModel model(RadioModel::Role::Remote);
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools && model.mainPowerMeter());
        QSignalSpy requests(tools, &AudioTools::remoteRead);
        ContainerContentRegistry registry;
        registerWaveNode(registry, &model);
        const auto entry = registry.makeEntry(QStringLiteral("meter.waveNodePanel"));
        QWidget owner;
        QMenu menu;
        if (dialog) {
            registerAudioTools(&menu, &model, &owner);
            for (auto* action : menu.actions()) {
                if (action->text().contains(QStringLiteral("WaveNode"))) { action->trigger(); }
            }
            QVERIFY(owner.findChild<QDialog*>());
        } else {
            std::unique_ptr<QWidget> preview(registry.createPreview(entry, nullptr));
            QVERIFY(preview);
            QVERIFY(!preview->findChild<QTimer*>(QString(), Qt::FindDirectChildrenOnly));
            QVERIFY(registry.createWidget(entry, &owner));
            owner.show();
        }
        auto* face = owner.findChild<QWidget*>(QStringLiteral("waveNodeFace"));
        QVERIFY(face && face->isVisible());
        auto* panel = face->parentWidget();
        auto* timer = panel->findChild<QTimer*>(QString(), Qt::FindDirectChildrenOnly);
        auto* reading = panel->findChild<QLabel*>();
        auto* round = panel->findChild<QCheckBox*>();
        auto* sensor = panel->findChild<QSpinBox*>();
        QVERIFY(timer && reading && round && sensor);
        timer->stop();
        QCOMPARE(requests.count(), 0);
        const auto guid = QUuid::createUuid().toString();
        quint32 request = 0;
        const auto feed = [&](double forward, double reflected, int age = 0) {
            QVERIFY(tools->beginRead(++request, -2, sensor->value()));
            const QJsonObject source{{"name", "Bridge"}, {"fwdpwr", forward}, {"refpwr", reflected},
                {"ageMs", QJsonObject{{"fwdpwr", 0}, {"refpwr", age}}}};
            const QJsonObject providers{{guid, source}};
            tools->acceptRead(request, QString::fromUtf8(QJsonDocument(providers).toJson()));
            QVERIFY(QMetaObject::invokeMethod(timer, "timeout", Qt::DirectConnection));
        };
        // Only the printed scale and needles, excluding the multiplier
        // band. Equal fractions on different decades must coincide.
        face->setFixedSize(360, 260);
        const auto glass = [&] { return face->grab(QRect(0, 0, 360, 195)).toImage(); };
        feed(0, 0);
        const QImage zero = glass();
        // Outside its rounded corners the face shows the panel behind it.
        const QPalette before = face->palette();
        QPalette black = before;
        black.setColor(QPalette::Window, Qt::black);
        face->setPalette(black);
        const QImage onBlack = glass();
        const int artLeft = qRound((360 - 260 * 1104.0 / 928.0) / 2);
        QCOMPARE(onBlack.pixelColor(QPoint(artLeft + 2, 2) * onBlack.devicePixelRatio()), QColor(Qt::black));
        QVERIFY(onBlack.pixelColor(QPoint(180, 3) * onBlack.devicePixelRatio()) != QColor(Qt::black));
        face->setPalette(before);
        feed(15, 0);
        const QImage forwardOnly = glass();
        QVERIFY(forwardOnly != zero);
        feed(15, 3);
        const QImage both = glass();
        QVERIFY(both != forwardOnly);
        QCOMPARE(face->accessibleName(), QStringLiteral("Watts ×1"));
        feed(1500, 300);
        QCOMPARE(face->accessibleName(), QStringLiteral("Watts ×100"));
        QVERIFY(glass() == both);
        // Only the wide gaps may break over two lines, never a reading.
        QVERIFY(reading->text().contains(QStringLiteral(
            "FWD\u00A01500.0\u00A0W   REF\u00A0300.0\u00A0W   SWR\u00A0unavailable")));
        QVERIFY(model.mainPowerMeter()->waveNodeReport().contains("FWD 1500.0 W   REF 300.0 W"));
        feed(30, 6);
        QCOMPARE(face->accessibleName(), QStringLiteral("Watts ×1"));
        feed(30.1, 6);
        QCOMPARE(face->accessibleName(), QStringLiteral("Watts ×10"));
        feed(30, 6.1);
        QCOMPARE(face->accessibleName(), QStringLiteral("Watts ×10"));
        round->setChecked(true);
        QCOMPARE(face->accessibleName(), QStringLiteral("0 – 100 W"));
        // Both readings share the single round scale. A small increase
        // in reflected watts must move the left-hand end of the dial.
        feed(70, 0);
        const QImage noReflection = glass();
        feed(70, 7);
        const QImage reflection = glass();
        const int left = reflection.width() / 3;
        QVERIFY(reflection.copy(0, 0, left, reflection.height())
                != noReflection.copy(0, 0, left, noReflection.height()));
        round->setChecked(false);
        QCOMPARE(face->accessibleName(), QStringLiteral("Watts ×10"));
        feed(30, 6, 3000);
        QCOMPARE(face->accessibleName(), QStringLiteral("No fresh measurements"));
        QVERIFY(reading->text().contains("stale"));
        feed(15, 3);
        QVERIFY(model.mainPowerMeter()->waveNodeReport().contains("Bridge"));
        sensor->setValue(2);
        QCOMPARE(face->accessibleName(), QStringLiteral("No fresh measurements"));
        QVERIFY(model.mainPowerMeter()->waveNodeReport().isEmpty());
        feed(15, 3);
        QVERIFY(glass() == both);
        panel->hide();
        QVERIFY(model.mainPowerMeter()->waveNodeReport().isEmpty());
        panel->show();
        QCOMPARE(face->accessibleName(), QStringLiteral("No fresh measurements"));
    }

    void compactWaveNodeKeepsReadoutClear()
    {
        ContainerContentRegistry registry;
        registerWaveNode(registry, nullptr);
        const auto entry = registry.makeEntry(QStringLiteral("meter.waveNodePanel"));
        QWidget owner;
        QWidget* panel = registry.createWidget(entry, &owner);
        QVERIFY(panel);
        auto* face = panel->findChild<QWidget*>(QStringLiteral("waveNodeFace"));
        auto* reading = panel->findChild<QLabel*>();
        QVERIFY(face && reading);
        reading->setText(QStringLiteral("MMIO · live   FWD 25.0 W   REF 1.0 W   SWR unavailable"));
        panel->resize(256, 171);
        owner.show();
        panel->layout()->activate();
        QVERIFY(!face->geometry().intersects(reading->geometry()));
        QVERIFY(panel->rect().contains(reading->geometry()));
    }

    void entryWithoutTheKeyBehavesAsToday()
    {
        ContainerContentRegistry registry;
        ContentEntry entry = registry.makeEntry(QStringLiteral("meter.agc"));
        QVERIFY(!entry.context.contains(QStringLiteral("mmioVariables")));
        std::unique_ptr<MeterItem> item(registry.createMeterItem(entry, nullptr, ContentRenderMode::Preview));
        QVERIFY(item);
        QVERIFY(!item->hasAnyMmioBinding());
        for (int index = 1; index < MeterItem::kMaxMmioVariables; ++index) {
            QVERIFY(item->mmioGuid(index).isNull());
            QVERIFY(item->mmioVariable(index).isEmpty());
        }
        const ContentEntry captured = registry.captureMeterItem(*item, entry);
        QVERIFY(!captured.context.contains(QStringLiteral("mmioVariables")));

        // Clearing the only extra variable removes the key again.
        item->setMmioBinding(1, QUuid::createUuid(), QStringLiteral("avg"));
        ContentEntry withKey = registry.captureMeterItem(*item, entry);
        QVERIFY(withKey.context.contains(QStringLiteral("mmioVariables")));
        item->setMmioBinding(1, QUuid(), QString());
        QVERIFY(!registry.captureMeterItem(*item, withKey).context.contains(QStringLiteral("mmioVariables")));
    }

    void indexOneRoundTripsThroughCaptureAndRestore()
    {
        ContainerContentRegistry registry;
        const QUuid second = QUuid::createUuid();
        const QUuid fourth = QUuid::createUuid();
        ContentEntry entry = registry.makeEntry(QStringLiteral("meter.ananMulti"));
        std::unique_ptr<MeterItem> item(registry.createMeterItem(entry, nullptr, ContentRenderMode::Preview));
        QVERIFY(item);
        item->setMmioBinding(1, second, QStringLiteral("beta"));
        item->setMmioBinding(3, fourth, QStringLiteral("delta"));
        const ContentEntry captured = registry.captureMeterItem(*item, entry);
        const QJsonArray variables = captured.context.value(QStringLiteral("mmioVariables")).toArray();
        QCOMPARE(variables.size(), 3);
        QCOMPARE(variables.at(0).toObject().value("guid").toString(), second.toString(QUuid::WithoutBraces));
        QCOMPARE(variables.at(0).toObject().value("variable").toString(), QStringLiteral("beta"));
        QCOMPARE(variables.at(1).toObject().value("guid").toString(), QString());
        QCOMPARE(variables.at(1).toObject().value("variable").toString(), QString());
        QCOMPARE(variables.at(2).toObject().value("variable").toString(), QStringLiteral("delta"));

        // Through the portable codec and back into an item.
        ContainerDocument document;
        document.id = QStringLiteral("mmio-variables");
        document.layout = ContentLayout::VerticalStack;
        document.contents = {captured};
        const DocumentResult decoded =
            ContainerDocumentCodec::importContainer(ContainerDocumentCodec::exportContainer(document));
        QVERIFY2(decoded.ok, qPrintable(decoded.error));
        const ContentEntry imported = decoded.document.containers.first().contents.first();
        QCOMPARE(imported.context.value(QStringLiteral("mmioVariables")), captured.context.value(QStringLiteral("mmioVariables")));
        std::unique_ptr<MeterItem> restored(registry.createMeterItem(imported, nullptr, ContentRenderMode::Preview));
        QVERIFY(restored);
        QCOMPARE(restored->mmioGuid(1), second);
        QCOMPARE(restored->mmioVariable(1), QStringLiteral("beta"));
        QVERIFY(!restored->hasMmioBinding(2));
        QCOMPARE(restored->mmioGuid(3), fourth);
        QCOMPARE(restored->mmioVariable(3), QStringLiteral("delta"));
        QVERIFY(!restored->hasMmioBinding());
        QCOMPARE(registry.captureMeterItem(*restored, imported).context.value(QStringLiteral("mmioVariables")),
                 captured.context.value(QStringLiteral("mmioVariables")));
    }

    void editorShowsOneRowPairPerVariable()
    {
        ContainerContentRegistry registry;
        ContentPropertyEditor editor(registry);
        editor.setEntry(registry.makeEntry(QStringLiteral("meter.ananMulti")));
        QCOMPARE(dataSourceRows(editor), 7);
        editor.setEntry(registry.makeEntry(QStringLiteral("meter.agc")));
        QCOMPARE(dataSourceRows(editor), 2);
        editor.setEntry(registry.makeEntry(QStringLiteral("meter.signal")));
        QCOMPARE(dataSourceRows(editor), 1);
        QVERIFY(!editor.findChild<QLineEdit*>(QStringLiteral("mmioVariable1")));
    }

    void editorWritesTheSecondVariable()
    {
        ContainerContentRegistry registry;
        ContentPropertyEditor editor(registry);
        ContentEntry edited;
        connect(&editor, &ContentPropertyEditor::entryEdited, this, [&](const ContentEntry& e) { edited = e; });
        editor.setEntry(registry.makeEntry(QStringLiteral("meter.agc")));
        auto* guid = editor.findChild<QLineEdit*>(QStringLiteral("mmioGuid1"));
        auto* variable = editor.findChild<QLineEdit*>(QStringLiteral("mmioVariable1"));
        QVERIFY(guid);
        QVERIFY(variable);
        const QString id = QStringLiteral("00112233-4455-6677-8899-aabbccddeeff");
        guid->setText(id);
        emit guid->editingFinished();
        variable->setText(QStringLiteral("avg"));
        emit variable->editingFinished();
        const QJsonArray variables = edited.context.value(QStringLiteral("mmioVariables")).toArray();
        QCOMPARE(variables.size(), 1);
        QCOMPARE(variables.at(0).toObject().value("guid").toString(), id);
        QCOMPARE(variables.at(0).toObject().value("variable").toString(), QStringLiteral("avg"));
        // The first variable's keys are untouched.
        QVERIFY(edited.context.value(QStringLiteral("mmioVariable")).toString().isEmpty());

        // The saved entry shows its values when opened again; clearing
        // both removes the key.
        editor.setEntry(edited);
        guid = editor.findChild<QLineEdit*>(QStringLiteral("mmioGuid1"));
        variable = editor.findChild<QLineEdit*>(QStringLiteral("mmioVariable1"));
        QCOMPARE(guid->text(), id);
        QCOMPARE(variable->text(), QStringLiteral("avg"));
        guid->clear();
        emit guid->editingFinished();
        variable->clear();
        emit variable->editingFinished();
        QVERIFY(!edited.context.contains(QStringLiteral("mmioVariables")));
    }
};

QTEST_MAIN(TstMeterMmioVariables)
#include "tst_meter_mmio_variables.moc"
