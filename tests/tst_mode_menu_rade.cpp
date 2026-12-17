// SPDX-License-Identifier: GPL-2.0-or-later
//
// NereusSDR - tst_mode_menu_rade: RADE mode entry in user-facing
// mode selectors (Phase 3R L3).
//
// NEW NereusSDR-native UI extension; no upstream Thetis equivalent
// (Thetis has no RADE mode — it's a NereusSDR-native addition wired
// to the FreeDV RADE neural codec port at Phase 3R).
//
// Two surfaces are pinned here:
//
// 1. VfoWidget mode combo (the in-flag mode selector at the head of
//    the Mode tab) must include both "RADE-U" and "RADE-L" so the
//    user can click into either sideband from the floating VFO flag.
//    Like USB/LSB, RADE has upper/lower sideband variants.
//
// 2. VfoWidget mode tab button (tab #2 — the floating-flag tab that
//    displays the active mode name) must paint with the RADE purple
//    accent (#a78bfa) when m_currentMode is either RADE sideband
//    (DSPMode::RADE_U or DSPMode::RADE_L).
//
#include <QtTest>
#include <QApplication>
#include <QComboBox>
#include <QPushButton>
#include <QMenu>
#include <QLabel>
#include "gui/applets/RxApplet.h"
#include "gui/MainWindow.h"
#include "gui/RadeAnalogMonitor.h"
#include "fakes/MainWindowTestSettings.h"

#include "gui/widgets/VfoWidget.h"
#include "core/WdspTypes.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

class TestModeMenuRade : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void analogRoundTrip()
    {
        RadioModel radio(RadioModel::Role::Remote);
        radio.setStationRadeV2Enabled(true);
        SliceModel slice(0, &radio);
        RadeAnalogMonitor monitor;
        for (const DSPMode mode : {DSPMode::RADE_U, DSPMode::RADE2_U, DSPMode::RADE_L, DSPMode::RADE2_L}) {
            for (const double dial : {7177000.0, 14236000.0, 5354000.0}) {
                slice.setFrequency(dial);
                slice.setDspMode(mode);
                const bool lower = isRadeLowerDspMode(mode);
                slice.setFilter(lower ? -2450 : 550, lower ? -550 : 2450);
                const int low = slice.filterLow();
                const int high = slice.filterHigh();
                const bool shift = !lower && dial == 7177000.0;
                QVERIFY(monitor.toggle(&slice).isEmpty());
                QCOMPARE(slice.frequency(), dial + (shift ? 3000.0 : 0.0));
                QCOMPARE(slice.dspMode(), lower || shift ? DSPMode::LSB : DSPMode::USB);
                QVERIFY(monitor.monitoring(&slice));
                QVERIFY(monitor.toggle(&slice).isEmpty());
                QCOMPARE(slice.dspMode(), mode);
                QCOMPARE(slice.frequency(), dial);
                QCOMPARE(slice.filterLow(), low);
                QCOMPARE(slice.filterHigh(), high);
                QVERIFY(!monitor.monitoring(&slice));
            }
        }
    }

    void analogGuards()
    {
        RadioModel radio(RadioModel::Role::Remote);
        SliceModel slice(0, &radio);
        RadeAnalogMonitor monitor;
        slice.setFrequency(7177000);
        slice.setDspMode(DSPMode::RADE_U);
        slice.setLocked(true);
        QVERIFY(!monitor.toggle(&slice).isEmpty());
        slice.setLocked(false);
        QVERIFY(radio.applyMirroredValue("transmitting", true).isEmpty());
        QVERIFY(!monitor.toggle(&slice).isEmpty());
        QVERIFY(radio.applyMirroredValue("transmitting", false).isEmpty());
        QCOMPARE(slice.frequency(), 7177000.0);
        QVERIFY(monitor.toggle(&slice).isEmpty());
        slice.setFrequency(7181000);
        QVERIFY(!monitor.monitoring(&slice));
        QVERIFY(!monitor.toggle(&slice).isEmpty());
        QCOMPARE(slice.frequency(), 7181000.0);
        slice.setDspMode(DSPMode::RADE_U);
        QVERIFY(monitor.toggle(&slice).isEmpty());
        slice.setReadOnlyListener(true, QStringLiteral("Listen only"));
        QVERIFY(!monitor.monitoring(&slice));
        QVERIFY(!monitor.toggle(&slice).isEmpty());
    }

    // VFO flag mode combo includes both RADE sidebands.
    void vfoModeComboHasRadeUpperEntry();
    void sidebandHintsMatchModes();
    void experimentalModesAreSelectable();
    void autoReceivePickers();
    void mainWindowExperimentalTooltipsAreVisible();
    void vfoModeComboHasRadeLowerEntry();
    // Selecting either RADE sideband in the combo emits modeChanged.
    void vfoModeComboChangesToRadeUpper();
    void vfoModeComboChangesToRadeLower();
    // Mode tab button label tracks the active mode name.
    void vfoModeTabLabelShowsRadeUpperWhenActive();
    void vfoModeTabLabelShowsRadeLowerWhenActive();
    // Mode tab button stylesheet contains the RADE purple accent when
    // the active mode is either RADE sideband.
    void vfoModeTabChipPurpleInRadeUpper();
    void vfoModeTabChipPurpleInRadeLower();
};

void TestModeMenuRade::initTestCase()
{
    // Exercise both versions even when the launching shell disables V2.
    qputenv("NEREUS_ENABLE_RADE_V2", "1");
    if (!qApp) {
        static int   argc = 0;
        static char* argv = nullptr;
        new QApplication(argc, &argv);
    }
}

namespace {

// Helper: walk VfoWidget's children for the mode combo. The widget
// exposes setMode/setSlice but does not expose the combo directly.
// QComboBox is the only QComboBox child inside the Mode tab page.
QComboBox* findModeCombo(VfoWidget* vfo)
{
    const QList<QComboBox*> combos = vfo->findChildren<QComboBox*>();
    // Mode combo is identifiable by its USB default-text.  Other combos
    // (VAX channel selector) are children of separate pages.
    for (QComboBox* c : combos) {
        for (int i = 0; i < c->count(); ++i) {
            if (c->itemText(i) == QStringLiteral("USB") &&
                c->itemText((i+1) % c->count()) != QStringLiteral("USB"))
            {
                return c;
            }
        }
    }
    // Fallback: return the first combo found.
    return combos.isEmpty() ? nullptr : combos.first();
}

// Helper: locate the mode tab button (index 2 in the tab bar — the one
// that displays the active mode name like "USB" / "RADE-U" / "RADE-L").
QPushButton* findModeTabButton(VfoWidget* vfo)
{
    const QList<QPushButton*> btns = vfo->findChildren<QPushButton*>();
    // Mode tab button text matches the current mode name.  By default the
    // widget seeds with USB, so look for a button whose text matches a
    // valid mode name.  After setMode(RADE_U) the text becomes "RADE-U".
    for (QPushButton* b : btns) {
        const QString t = b->text();
        if (t == QStringLiteral("USB")
            || t == QStringLiteral("RADE-U")
            || t == QStringLiteral("RADE-L")) {
            return b;
        }
    }
    return nullptr;
}

}  // namespace

void TestModeMenuRade::vfoModeComboHasRadeUpperEntry()
{
    VfoWidget vfo;
    QComboBox* combo = findModeCombo(&vfo);
    QVERIFY(combo != nullptr);

    QStringList items;
    for (int i = 0; i < combo->count(); ++i) {
        items << combo->itemText(i);
    }
    QVERIFY2(items.contains(QStringLiteral("RADE V1 (USB)")),
             "Mode combo must include the RADE-U entry (Phase 3R L3)");
}

void TestModeMenuRade::vfoModeComboHasRadeLowerEntry()
{
    VfoWidget vfo;
    QComboBox* combo = findModeCombo(&vfo);
    QVERIFY(combo != nullptr);

    QStringList items;
    for (int i = 0; i < combo->count(); ++i) {
        items << combo->itemText(i);
    }
    QVERIFY2(items.contains(QStringLiteral("RADE V1 (LSB)")),
             "Mode combo must include the RADE-L entry (Phase 3R L3)");
}

void TestModeMenuRade::vfoModeComboChangesToRadeUpper()
{
    VfoWidget vfo;
    QComboBox* combo = findModeCombo(&vfo);
    QVERIFY(combo != nullptr);

    QSignalSpy spy(&vfo, &VfoWidget::modeChanged);
    combo->setCurrentText(QStringLiteral("RADE V1 (USB)"));
    QVERIFY2(spy.count() >= 1,
             "Selecting RADE-U in the combo must emit modeChanged");
    const DSPMode mode = qvariant_cast<DSPMode>(spy.last().at(0));
    QVERIFY(mode == DSPMode::RADE_U);
}

void TestModeMenuRade::vfoModeComboChangesToRadeLower()
{
    VfoWidget vfo;
    QComboBox* combo = findModeCombo(&vfo);
    QVERIFY(combo != nullptr);

    QSignalSpy spy(&vfo, &VfoWidget::modeChanged);
    combo->setCurrentText(QStringLiteral("RADE V1 (LSB)"));
    QVERIFY2(spy.count() >= 1,
             "Selecting RADE-L in the combo must emit modeChanged");
    const DSPMode mode = qvariant_cast<DSPMode>(spy.last().at(0));
    QVERIFY(mode == DSPMode::RADE_L);
}

void TestModeMenuRade::vfoModeTabLabelShowsRadeUpperWhenActive()
{
    VfoWidget vfo;
    vfo.setMode(DSPMode::RADE_U);
    QPushButton* tabBtn = findModeTabButton(&vfo);
    QVERIFY(tabBtn != nullptr);
    QCOMPARE(tabBtn->text(), QStringLiteral("RADE-U"));
}

void TestModeMenuRade::vfoModeTabLabelShowsRadeLowerWhenActive()
{
    VfoWidget vfo;
    vfo.setMode(DSPMode::RADE_L);
    QPushButton* tabBtn = findModeTabButton(&vfo);
    QVERIFY(tabBtn != nullptr);
    QCOMPARE(tabBtn->text(), QStringLiteral("RADE-L"));
}

void TestModeMenuRade::vfoModeTabChipPurpleInRadeUpper()
{
    VfoWidget vfo;
    vfo.setMode(DSPMode::RADE_U);
    QPushButton* tabBtn = findModeTabButton(&vfo);
    QVERIFY(tabBtn != nullptr);
    QVERIFY2(tabBtn->styleSheet().contains(QStringLiteral("#a78bfa"),
                                            Qt::CaseInsensitive),
             "Mode tab button must paint with the RADE purple accent "
             "(#a78bfa) when the active mode is RADE-U");
}

void TestModeMenuRade::vfoModeTabChipPurpleInRadeLower()
{
    VfoWidget vfo;
    vfo.setMode(DSPMode::RADE_L);
    QPushButton* tabBtn = findModeTabButton(&vfo);
    QVERIFY(tabBtn != nullptr);
    QVERIFY2(tabBtn->styleSheet().contains(QStringLiteral("#a78bfa"),
                                            Qt::CaseInsensitive),
             "Mode tab button must paint with the RADE purple accent "
             "(#a78bfa) when the active mode is RADE-L");
}

void TestModeMenuRade::sidebandHintsMatchModes()
{
    VfoWidget vfo;
    QComboBox* combo = findModeCombo(&vfo);
    QVERIFY(combo != nullptr);
    for (const QString& name : {QStringLiteral("RADE-U"), QStringLiteral("RADE-L"),
                                QStringLiteral("RADE2-U"), QStringLiteral("RADE2-L")}) {
        const int index = combo->findData(name);
        QVERIFY(index >= 0);
        const QString hint = combo->itemData(index, Qt::ToolTipRole).toString();
        if (name.endsWith(QLatin1Char('U'))) {
            QVERIFY(hint.contains(QStringLiteral("USB is recommended on all bands")));
        } else {
            QVERIFY(hint.contains(QStringLiteral("Use LSB")));
        }
    }
}

void TestModeMenuRade::experimentalModesAreSelectable()
{
    VfoWidget vfo;
    QComboBox* combo = findModeCombo(&vfo);
    QVERIFY(combo != nullptr);
    for (const QString& name : {QStringLiteral("RADE2-U"), QStringLiteral("RADE2-L")}) {
        const int index = combo->findData(name);
        QVERIFY(index >= 0);
        QVERIFY(combo->itemData(index, Qt::ToolTipRole).toString().contains(QStringLiteral("Experimental")));
        QSignalSpy spy(&vfo, &VfoWidget::modeChanged);
        combo->setCurrentIndex(index);
        QVERIFY(!spy.isEmpty());
        QCOMPARE(qvariant_cast<DSPMode>(spy.last().at(0)),
                 static_cast<DSPMode>(name.endsWith(QLatin1Char('U')) ? 14 : 15));
    }
}

void TestModeMenuRade::autoReceivePickers()
{
    RadioModel radio(RadioModel::Role::Remote);
    radio.setStationConnectionState(ConnectionState::Connected);
    radio.setStationRadeV2Enabled(true);
    QVERIFY(radio.addSliceWithStationId(0) >= 0);
    SliceModel* slice = radio.activeSlice();
    QVERIFY(slice);
    slice->setFrequency(7'177'000);
    slice->setDspMode(DSPMode::RADE_L);
    VfoWidget vfo;
    vfo.setRadioModel(&radio);
    vfo.setSlice(slice);
    vfo.setMode(slice->dspMode());
    connect(slice, &SliceModel::dspModeChanged, &vfo, &VfoWidget::setMode);
    RxApplet rx(slice, &radio);
    QComboBox* picker = findModeCombo(&vfo);
    QVERIFY(picker);
    const QString automatic = QStringLiteral("RADE Auto");
    QVERIFY(picker->findText(automatic) < 0);
    radio.setStationRadeAutoEnabled(true);
    QVERIFY(picker->findText(automatic) >= 0);
    QComboBox* rxPicker = nullptr;
    for (auto* combo : rx.findChildren<QComboBox*>()) {
        if (combo->findText(automatic) >= 0) {
            rxPicker = combo;
            break;
        }
    }
    QVERIFY(rxPicker);
    QSignalSpy dial(slice, &SliceModel::frequencyChanged);
    QSignalSpy tx(&radio, &RadioModel::transmittingChanged);
    slice->setReadOnlyListener(true, QStringLiteral("Listening"));
    picker->setCurrentText(automatic);
    QCOMPARE(slice->radeReceivePolicy(), 0);
    slice->setReadOnlyListener(false, {});
    picker->setCurrentText(automatic);
    QCOMPARE(slice->radeReceivePolicy(), 1);
    QCOMPARE(slice->dspMode(), DSPMode::RADE_L);
    QCOMPARE(rxPicker->currentText(), automatic);
    QVERIFY(vfo.snrLabelForTest()->text().contains("Searching"));
    slice->setRadeDetectedMode(QStringLiteral("RADE2-U"));
    QVERIFY(vfo.snrLabelForTest()->text().contains("RX V2 USB"));
    picker->setCurrentText(QStringLiteral("RADE V1 (LSB)"));
    QCOMPARE(slice->radeReceivePolicy(), 0);
    slice->setDspMode(DSPMode::USB);
    rxPicker->setCurrentText(automatic);
    QCOMPARE(slice->dspMode(), DSPMode::RADE2_U);
    QCOMPARE(slice->radeReceivePolicy(), 1);
    QCOMPARE(picker->currentText(), automatic);
    rxPicker->setCurrentText(QStringLiteral("RADE V2 (USB)"));
    QCOMPARE(slice->radeReceivePolicy(), 0);
    QVERIFY(dial.isEmpty());
    QVERIFY(tx.isEmpty());
}

void TestModeMenuRade::mainWindowExperimentalTooltipsAreVisible()
{
    Test::markAudioFirstRunDone();
    MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
    auto* automatic = window.findChild<QAction*>("radeAutoMode");
    QVERIFY(automatic);
    QCOMPARE(automatic->text(), QStringLiteral("RADE Auto"));
    QStringList sidebands;
    int found = 0;
    for (QMenu* menu : window.findChildren<QMenu*>()) {
        if (menu->title() == QStringLiteral("RADE sideband")) {
            for (QAction* action : menu->actions()) {
                sidebands.append(action->text());
            }
        }
        for (QAction* action : menu->actions()) {
            if (action->text() == QStringLiteral("RADE V2 (USB)")
                || action->text() == QStringLiteral("RADE V2 (LSB)")) {
                QCOMPARE(menu->title() == QStringLiteral("RADE on LSB"),
                         action->text().endsWith(QStringLiteral("(LSB)")));
                QVERIFY(menu->toolTipsVisible());
                QVERIFY(action->toolTip().contains(QStringLiteral("Experimental")));
                QVERIFY(action->toolTip().contains(action->text().endsWith(QStringLiteral("(USB)"))
                    ? QStringLiteral("USB is recommended on all bands") : QStringLiteral("Use LSB")));
                ++found;
            }
        }
    }
    QCOMPARE(sidebands, QStringList({"Auto", "USB", "LSB"}));
    QCOMPARE(found, 2);
}

QTEST_MAIN(TestModeMenuRade)
#include "tst_mode_menu_rade.moc"
