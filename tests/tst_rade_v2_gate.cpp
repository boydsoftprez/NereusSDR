// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-12-28 — the same check for RADE2-L and LSB. J.J. Boyd (KG4VCF); AI-assisted via Claude Code.
//   2026-12-24 — the flag fits its filter buttons after a mode change. J.J. Boyd (KG4VCF); AI-assisted via Claude Code.
//   2026-10-12 — J.J. Boyd (KG4VCF); AI-assisted via OpenAI Codex.
// no-port-check: NereusSDR-original.
// V2 is available by default. Only the Core startup override can disable it.
#include <QtTest>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QJsonArray>
#include <QSignalSpy>
#include <QScopeGuard>
#include "core/AppSettings.h"
#include "core/RadeChannel.h"
#include "core/WdspEngine.h"
#include "core/session/StationCatalog.h"
#include "gui/widgets/VfoWidget.h"
#include "gui/applets/RxApplet.h"
#include "models/RadioModel.h"
#include "models/FilterPresetStore.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

class TestRadeV2Gate : public QObject {
    Q_OBJECT
    bool expectV2() const
    {
        const QByteArray setting = qgetenv("NEREUS_ENABLE_RADE_V2");
        return setting.isNull() || setting == "1";
    }
private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }
    void processSettingIsImmutable()
    {
        const bool enabled = expectV2();
        const QByteArray original = qgetenv("NEREUS_ENABLE_RADE_V2");
        const bool existed = qEnvironmentVariableIsSet("NEREUS_ENABLE_RADE_V2");
        const auto restore = qScopeGuard([&] {
            if (existed) { qputenv("NEREUS_ENABLE_RADE_V2", original); }
            else { qunsetenv("NEREUS_ENABLE_RADE_V2"); }
        });
        RadeChannel channel;
        channel.setVersion(RadeChannel::Version::V2);
        QCOMPARE(channel.start(QStringLiteral("dummy")), enabled);
        channel.stop();
        qputenv("NEREUS_ENABLE_RADE_V2", enabled ? "0" : "1");
        QCOMPARE(channel.start(QStringLiteral("dummy")), enabled);
        RadioModel radio;
        QCOMPARE(radio.radeV2Enabled(), enabled);
        VfoWidget vfo;
        for (QComboBox* combo : vfo.findChildren<QComboBox*>()) {
            if (combo->findData(QStringLiteral("RADE-U")) >= 0) {
                QCOMPARE(combo->findData(QStringLiteral("RADE2-U")) >= 0, enabled);
            }
        }
    }
    void directCodecStartRetainsVersionAndFailsClosed()
    {
        RadeChannel channel;
        channel.setVersion(RadeChannel::Version::V2);
        QCOMPARE(channel.version(), RadeChannel::Version::V2);
        QCOMPARE(channel.start(QStringLiteral("dummy")), expectV2());
        QCOMPARE(channel.isActive(), expectV2());
        channel.startRxWorker();
        QCOMPARE(channel.rxWorkerRunning(), expectV2());
        channel.stopRxWorker();
        if (!expectV2()) {
            channel.setTxSelected(true);
            QSignalSpy output(&channel, &RadeChannel::txModemReady);
            channel.txEncode(QByteArray(1600, '\0'));
            QCOMPARE(output.count(), 0);
            QCOMPARE(channel.radeTxCallCountForTest(), 0);
        }
        channel.stop();
        QCOMPARE(channel.version(), RadeChannel::Version::V2);
        QCOMPARE(channel.start(QStringLiteral("dummy")), expectV2());
        channel.stop();
        channel.setVersion(RadeChannel::Version::V1);
        QVERIFY(channel.start(QStringLiteral("dummy")));
    }
    void localSetterRejectsDisabledV2WithoutFallback()
    {
        RadioModel radio;
        const int id = radio.addSlice();
        SliceModel* slice = radio.sliceById(id);
        QVERIFY(slice);
        const DSPMode original = slice->dspMode();
        slice->setDspMode(DSPMode::RADE2_L);
        QCOMPARE(slice->dspMode(), expectV2() ? DSPMode::RADE2_L : original);
        if (!expectV2()) { QVERIFY(radio.wdspEngine()->radeChannel(id) == nullptr); }
        slice->setDspMode(DSPMode::RADE_L);
        QCOMPARE(slice->dspMode(), DSPMode::RADE_L);
    }
    void restoredV2KeepsStoredIdentityWithoutStartingWhenDisabled()
    {
        RadioModel radio;
        const int id = radio.addSlice();
        SliceModel* slice = radio.sliceById(id);
        QVERIFY(slice);
        const QString key = QStringLiteral("Slice%1/Band20m/DspMode").arg(id);
        AppSettings::instance().setValue(key, 15);
        slice->restoreFromSettings(Band::Band20m);
        QCOMPARE(slice->dspMode(), DSPMode::RADE2_L);
        QCOMPARE(AppSettings::instance().value(key).toInt(), 15);
        if (!expectV2()) {
            QVERIFY(radio.wdspEngine()->radeChannel(id) == nullptr);
            QVERIFY(slice->radeReason().contains(QStringLiteral("NEREUS_ENABLE_RADE_V2=1")));
        }
        if (!expectV2()) {
            QVERIFY(slice->restoreReceiveState(14.2e6, DSPMode::RADE2_L));
            QCOMPARE(slice->dspMode(), DSPMode::RADE2_L);
            QVERIFY(radio.wdspEngine()->radeChannel(id) == nullptr);
        }
        VfoWidget vfo;
        vfo.setRadioModel(&radio);
        vfo.setMode(slice->dspMode());
        RxApplet rx(slice, &radio);
        if (!expectV2()) {
            for (QWidget* widget : {static_cast<QWidget*>(&vfo), static_cast<QWidget*>(&rx)}) {
                for (QComboBox* combo : widget->findChildren<QComboBox*>()) {
                    if (combo->findData(QStringLiteral("RADE-U")) < 0) { continue; }
                    QCOMPARE(combo->findData(QStringLiteral("RADE2-L")), -1);
                    QCOMPARE(combo->currentIndex(), -1);
                    QCOMPARE(combo->placeholderText(), QStringLiteral("RADE2-L"));
                }
            }
        }
        if (!expectV2()) {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            for (QWidget* widget : {static_cast<QWidget*>(&vfo), static_cast<QWidget*>(&rx)}) {
                for (QPushButton* button : widget->findChildren<QPushButton*>()) {
                    QVERIFY(!button->property("filterLow").isValid());
                    QVERIFY(!button->toolTip().contains(QStringLiteral("-2000 Hz to -1000 Hz")));
                }
            }
        }
        slice->saveToSettings(Band::Band20m);
        QCOMPARE(AppSettings::instance().value(key).toInt(), 15);
    }
    void remoteSetterRequiresCoreAuthorityButAcceptsInboundState()
    {
        RadioModel remote(RadioModel::Role::Remote);
        const int id = remote.addSliceWithStationId(0);
        Q_UNUSED(id);
        SliceModel* slice = remote.sliceById(0);
        QVERIFY(slice);
        const DSPMode original = slice->dspMode();
        slice->setDspMode(DSPMode::RADE2_U);
        QCOMPARE(slice->dspMode(), original);
        slice->setStationApplyProbe([] { return true; });
        slice->setDspMode(DSPMode::RADE2_U);
        QCOMPARE(slice->dspMode(), DSPMode::RADE2_U);
        QVERIFY(!remote.wdspEngine() || remote.wdspEngine()->radeChannel(0) == nullptr);
    }
    void storedV2PresetSurvivesWhileItsChoiceIsHidden()
    {
        RadioModel radio;
        const FilterPreset saved{QStringLiteral("Saved V2"), 710, 2290};
        radio.filterPresetStore()->setPreset(DSPMode::RADE2_U, 0, saved);
        FilterPresetStore reloaded;
        const FilterPreset actual = reloaded.presetsForMode(DSPMode::RADE2_U).first();
        QCOMPARE(actual.name, saved.name);
        QCOMPARE(actual.low, saved.low);
        QCOMPARE(actual.high, saved.high);
        const QJsonObject catalog = StationCatalog::build(StationCatalog::inputsFrom(radio));
        const QJsonObject presets = catalog.value(QStringLiteral("filterPresets")).toObject();
        QCOMPARE(presets.contains(QStringLiteral("RADE2-U")), expectV2());
    }
    void catalogOffersBothVersionsByDefault()
    {
        RadioModel radio;
        const QJsonObject catalog = StationCatalog::build(StationCatalog::inputsFrom(radio));
        QCOMPARE(catalog.value(QStringLiteral("radeV2Enabled")).toBool(), expectV2());
        const QJsonArray modes = catalog.value(QStringLiteral("modes")).toArray();
        QCOMPARE(modes.size(), expectV2() ? 19 : 17);
        for (const QJsonValue& entry : modes) {
            const auto mode = static_cast<DSPMode>(
                entry.toObject().value(QStringLiteral("id")).toInt());
            QVERIFY(expectV2() || !isRade2DspMode(mode));
        }
    }
    void vfoDisablesNoiseControlsUntilVoiceResumes()
    {
        VfoWidget vfo;
        const QStringList labels = {QStringLiteral("NR1"), QStringLiteral("NNR"),
                                    QStringLiteral("ANF"), QStringLiteral("SNB")};
        for (const QString& name : labels) {
            QPushButton* control = nullptr;
            for (auto* button : vfo.findChildren<QPushButton*>()) {
                if (button->text() == name) {
                    control = button;
                    break;
                }
            }
            QVERIFY2(control, qPrintable(name));
            QVERIFY(control->isEnabled());
            vfo.setMode(DSPMode::RADE_L);
            QVERIFY(!control->isEnabled());
            QVERIFY(control->toolTip().contains(QStringLiteral("RADE")));
            vfo.setMode(DSPMode::RADE2_U);
            QVERIFY(!control->isEnabled());
            vfo.setMode(DSPMode::USB);
            QVERIFY(control->isEnabled());
            QVERIFY(!control->toolTip().contains(QStringLiteral("Bypassed during RADE")));
        }
    }
    void vfoCanClearSavedNoiseReductionWithoutLeavingRade()
    {
        SliceModel slice(0);
        slice.setActiveNr(NrSlot::NNR);
        slice.setAnfEnabled(true);
        slice.setSnbEnabled(true);
        VfoWidget vfo;
        vfo.setSlice(&slice);
        const auto find = [&vfo](const QString& label) -> QPushButton* {
            for (auto* button : vfo.findChildren<QPushButton*>()) {
                if (button->text() == label) {
                    return button;
                }
            }
            return nullptr;
        };
        auto* nnr = find("NNR");
        auto* nr2 = find("NR2");
        auto* anf = find("ANF");
        auto* snb = find("SNB");
        auto* bypass = vfo.findChild<QLabel*>("radeNoiseBypass");
        QVERIFY(nnr && nr2 && anf && snb && bypass);
        QVERIFY(nnr->isChecked());
        QSignalSpy changes(&slice, &SliceModel::activeNrChanged);
        const DSPMode modem = expectV2() ? DSPMode::RADE2_U : DSPMode::RADE_L;
        slice.setDspMode(modem);
        vfo.setMode(modem);
        QVERIFY(!bypass->isHidden());
        QVERIFY(nnr->isEnabled() && !nnr->isChecked());
        QVERIFY(nnr->toolTip().contains("clear"));
        QVERIFY(!anf->isChecked() && !snb->isChecked());
        QVERIFY(!nr2->isEnabled());
        nr2->click();
        slice.setReadOnlyListener(true, QStringLiteral("Listen only"));
        QVERIFY(!nnr->isEnabled());
        nnr->click();
        slice.setReadOnlyListener(false, {});
        QVERIFY(changes.isEmpty());
        QCOMPARE(slice.activeNr(), NrSlot::NNR);
        nnr->click();
        QCOMPARE(changes.count(), 1);
        QCOMPARE(slice.activeNr(), NrSlot::Off);
        QCOMPARE(slice.dspMode(), modem);
        QVERIFY(!nnr->isEnabled() && !nnr->isChecked());
        slice.setDspMode(DSPMode::USB);
        vfo.setMode(DSPMode::USB);
        QVERIFY(bypass->isHidden());
        QVERIFY(nnr->isEnabled() && !nnr->isChecked());
        QCOMPARE(nnr->text(), QStringLiteral("NNR"));
        QVERIFY(anf->isChecked() && snb->isChecked());
        nr2->click();
        slice.setDspMode(DSPMode::RADE_U);
        vfo.setMode(DSPMode::RADE_U);
        QVERIFY(nr2->isEnabled() && !nr2->isChecked());
        slice.setDspMode(DSPMode::USB);
        vfo.setMode(DSPMode::USB);
        QVERIFY(nr2->isChecked());
        QCOMPARE(slice.activeNr(), NrSlot::NR2);
    }
    void desktopChoicesFollowOwnerGate()
    {
        RadioModel radio;
        const int id = radio.addSlice();
        VfoWidget vfo;
        vfo.setRadioModel(&radio);
        RxApplet rx(radio.sliceById(id), &radio);
        for (QWidget* widget : {static_cast<QWidget*>(&vfo), static_cast<QWidget*>(&rx)}) {
            bool foundModes = false;
            for (QComboBox* combo : widget->findChildren<QComboBox*>()) {
                if (combo->findData(QStringLiteral("RADE-U")) < 0) { continue; }
                foundModes = true;
                QCOMPARE(combo->findData(QStringLiteral("RADE2-U")) >= 0, expectV2());
                QCOMPARE(combo->findData(QStringLiteral("RADE2-L")) >= 0, expectV2());
            }
            QVERIFY(foundModes);
        }
    }
    void theFlagFitsItsFilterButtonsAfterAModeChange()
    {
        if (!expectV2()) { QSKIP("RADE V2 is off in this process"); }
        QWidget pan;
        pan.resize(900, 700);
        VfoWidget vfo(&pan);
        vfo.setMode(DSPMode::USB);
        pan.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pan));
        vfo.show();
        vfo.showTab(VfoWidget::Tab::Mode);
        QTest::qWait(50);
        const int usbHeight = vfo.height();
        for (const DSPMode mode : {DSPMode::RADE2_U, DSPMode::USB, DSPMode::RADE_U, DSPMode::USB,
                                   DSPMode::RADE2_L, DSPMode::LSB}) {
            vfo.setMode(mode);
            QTest::qWait(50);
            QCOMPARE(vfo.height(), vfo.sizeHint().height());
            int buttons = 0;
            for (const QPushButton* button : vfo.findChildren<QPushButton*>()) {
                if (!button->property("filterLow").isValid()) { continue; }
                ++buttons;
                QVERIFY(vfo.rect().contains(QRect(button->mapTo(&vfo, QPoint(0, 0)), button->size())));
            }
            QCOMPARE(buttons, isRadeDspMode(mode) ? 1 : 10);
            if (!isRadeDspMode(mode)) { QCOMPARE(vfo.height(), usbHeight); }
            else { QVERIFY(vfo.height() < usbHeight); }
        }
    }
};
QTEST_MAIN(TestRadeV2Gate)
#include "tst_rade_v2_gate.moc"
