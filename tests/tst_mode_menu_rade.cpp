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

#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerManager.h"
#include "gui/setup/NewSliceDefaultsPage.h"
#include "gui/widgets/VfoWidget.h"
#include "core/WdspTypes.h"
#include "core/session/RemoteStationOptions.h"
#include "gui/applets/RadeApplet.h"
#include "models/NewSliceDefaults.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

// The modes a Core says it offers: the first `count` numbers.
static QSet<int> coreModes(int count)
{
    QSet<int> modes;
    for (int mode = 0; mode < count; ++mode) { modes.insert(mode); }
    return modes;
}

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

    // NORA V2, PACE V1 and MONDRIAN: USB on the same dial on every band.
    void analogKeepsTheDialInTheUsbModes()
    {
        RadioModel radio(RadioModel::Role::Remote);
        radio.setStationModes(coreModes(kDspModeCount));
        SliceModel slice(0, &radio);
        RadeAnalogMonitor monitor;
        for (const DSPMode mode : {DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN}) {
            for (const double dial : {3630000.0, 7177000.0, 14236000.0, 5354000.0}) {
                slice.setFrequency(dial);
                slice.setDspMode(mode);
                QCOMPARE(slice.dspMode(), mode);
                QCOMPARE(monitor.label(&slice),
                         QStringLiteral("Monitor %1 in analog").arg(digitalVoiceDisplayName(mode)));
                QCOMPARE(monitor.toggle(&slice), QString());
                QCOMPARE(slice.dspMode(), DSPMode::USB);
                QCOMPARE(slice.frequency(), dial);
                QCOMPARE(monitor.toggle(&slice), QString());
                QCOMPARE(slice.dspMode(), mode);
                QCOMPARE(slice.frequency(), dial);
            }
        }
    }

    void everyPickerListsTheNewModesAfterRadeV2();
    void anOlderCoreGraysTheNewModes();
    void mainWindowOffersTheNewModes();
    void anOlderCoreGraysTheVoiceHeardEntry();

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

namespace {

struct NewMode {
    DSPMode mode;
    const char* name;
    const char* key;
    const char* label;
    const char* tip;
};
const NewMode kNewModes[] = {
    {DSPMode::NORA2, "NORA V2", "NORA2", "NORA V2 (USB)",
     "Experimental narrow digital voice by N4IP. Made for weak signals. USB on all bands."},
    {DSPMode::PACE, "PACE V1", "PACE", "PACE V1 (USB)",
     "Experimental digital voice by N4IP for the weakest signals. Your voice arrives a little later. "
     "USB on all bands."},
    {DSPMode::MONDRIAN, "MONDRIAN", "MONDRIAN", "MONDRIAN (USB)",
     "Experimental wide digital voice by N4IP. Sounds best on good signals. USB on all bands."},
};

QComboBox* comboListing(QWidget& panel, const QString& label)
{
    for (QComboBox* combo : panel.findChildren<QComboBox*>()) {
        if (combo->findText(label) >= 0) { return combo; }
    }
    return nullptr;
}

// The filter buttons of the flag's mode page or of the RX panel.
QList<QPushButton*> filterButtons(const QWidget& panel)
{
    QList<QPushButton*> found;
    for (QPushButton* button : panel.findChildren<QPushButton*>()) {
        if (button->isCheckable() && button->toolTip().contains(QStringLiteral(" Hz to "))) { found.append(button); }
    }
    return found;
}

bool rowEnabled(const QComboBox* combo, int row)
{
    return combo->model()->flags(combo->model()->index(row, 0)).testFlag(Qt::ItemIsEnabled);
}

}  // namespace

void TestModeMenuRade::everyPickerListsTheNewModesAfterRadeV2()
{
    RadioModel radio(RadioModel::Role::Remote);
    radio.setStationConnectionState(ConnectionState::Connected);
    radio.setStationRadeV2Enabled(true);
    radio.setStationModes(coreModes(kDspModeCount));
    QVERIFY(radio.addSliceWithStationId(0) >= 0);
    SliceModel* slice = radio.activeSlice();
    QVERIFY(slice);
    slice->setDspMode(DSPMode::USB);
    VfoWidget vfo;
    vfo.setRadioModel(&radio);
    vfo.setSlice(slice);
    vfo.setMode(slice->dspMode());
    connect(slice, &SliceModel::dspModeChanged, &vfo, &VfoWidget::setMode);
    connect(&vfo, &VfoWidget::modeChanged, slice, &SliceModel::setDspMode);
    connect(&vfo, &VfoWidget::filterChanged, slice, &SliceModel::setFilter);
    connect(slice, &SliceModel::filterChanged, &vfo, &VfoWidget::setFilter);
    RxApplet rx(slice, &radio);
    QWidget container;
    // The mode list as a container's own copy.
    QWidget* copy = rx.createModeSection(&container);
    NewSliceDefaultsPage defaults(&radio);
    const auto putBack = qScopeGuard([] { NewSliceDefaults::reset(); });
    for (QWidget* panel : QList<QWidget*>{&vfo, &rx, copy, &defaults}) {
        QComboBox* combo = comboListing(*panel, QStringLiteral("NORA V2 (USB)"));
        QVERIFY(combo);
        int row = combo->findText(QStringLiteral("RADE V2 (USB)"));
        QVERIFY(row >= 0);
        for (const NewMode& entry : kNewModes) {
            ++row;
            QCOMPARE(combo->itemText(row), QString::fromLatin1(entry.label));
            QCOMPARE(combo->itemData(row, Qt::ToolTipRole).toString().simplified(), QString::fromLatin1(entry.tip));
            QVERIFY(rowEnabled(combo, row));
            if (panel == &defaults) {
                QCOMPARE(combo->itemData(row).toInt(), static_cast<int>(entry.mode));
                combo->setCurrentIndex(row);
                QCOMPARE(NewSliceDefaults::modeChoice(), static_cast<int>(entry.mode));
                continue;
            }
            combo->setCurrentIndex(row);
            QVERIFY(slice->dspMode() == entry.mode);
            if (panel != copy) {
                // The mode's one filter, pressed after the filter was changed.
                QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                const QList<QPushButton*> filters = filterButtons(*panel);
                QCOMPARE(filters.size(), 1);
                const auto [low, high] = digitalVoiceAudioPassband(entry.mode);
                slice->setFilter(300, 2700);
                QVERIFY(!filters.first()->isChecked());
                filters.first()->click();
                QCOMPARE(slice->filterLow(), low);
                QCOMPARE(slice->filterHigh(), high);
                QVERIFY(filters.first()->isChecked());
            }
            QPushButton* tab = nullptr;
            for (QPushButton* button : vfo.findChildren<QPushButton*>()) {
                if (button->text() == QLatin1String(entry.key)) { tab = button; }
            }
            QVERIFY(tab);
            QVERIFY(tab->styleSheet().contains(QStringLiteral("#a78bfa")));
        }
        QCOMPARE(combo->itemText(row + 1), QStringLiteral("RADE V1 (LSB)"));
    }
}

void TestModeMenuRade::anOlderCoreGraysTheNewModes()
{
    RadioModel radio(RadioModel::Role::Remote);
    radio.setStationConnectionState(ConnectionState::Connected);
    radio.setStationRadeV2Enabled(true);
    radio.setStationModes(coreModes(16));
    QVERIFY(radio.addSliceWithStationId(0) >= 0);
    SliceModel* slice = radio.activeSlice();
    QVERIFY(slice);
    slice->setDspMode(DSPMode::USB);
    VfoWidget vfo;
    vfo.setRadioModel(&radio);
    vfo.setSlice(slice);
    RxApplet rx(slice, &radio);
    NewSliceDefaultsPage defaults(&radio);
    for (QWidget* panel : QList<QWidget*>{&vfo, &rx, &defaults}) {
        QComboBox* combo = comboListing(*panel, QStringLiteral("NORA V2 (USB)"));
        QVERIFY(combo);
        for (const NewMode& entry : kNewModes) {
            const int row = combo->findText(QString::fromLatin1(entry.label));
            QVERIFY(row >= 0);
            QVERIFY(!rowEnabled(combo, row));
            QCOMPARE(combo->itemData(row, Qt::ToolTipRole).toString(),
                     QStringLiteral("Update the Core to use %1.").arg(QString::fromLatin1(entry.name)));
        }
    }
    // The Core is updated: the rows come back with their own tips.
    radio.setStationModes(coreModes(kDspModeCount));
    for (QWidget* panel : QList<QWidget*>{&vfo, &rx, &defaults}) {
        QComboBox* combo = comboListing(*panel, QStringLiteral("NORA V2 (USB)"));
        QVERIFY(combo);
        for (const NewMode& entry : kNewModes) {
            const int row = combo->findText(QString::fromLatin1(entry.label));
            QVERIFY(rowEnabled(combo, row));
            QCOMPARE(combo->itemData(row, Qt::ToolTipRole).toString().simplified(), QString::fromLatin1(entry.tip));
        }
    }
}

void TestModeMenuRade::mainWindowOffersTheNewModes()
{
    Test::markAudioFirstRunDone();
    MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
    auto* automatic = window.findChild<QAction*>("radeAutoMode");
    auto* analog = window.findChild<QAction*>("radeAnalogAction");
    QVERIFY(automatic && analog);
    QMenu* modeMenu = nullptr;
    for (QMenu* menu : window.findChildren<QMenu*>()) {
        if (menu->actions().contains(automatic)) { modeMenu = menu; }
    }
    QVERIFY(modeMenu);
    RadioModel* radio = window.radioModel();
    if (!radio->activeSlice()) { radio->addSlice(); }
    SliceModel* slice = radio->activeSlice();
    QVERIFY(slice);
    QStringList labels;
    for (QAction* action : modeMenu->actions()) { labels.append(action->text()); }
    // The Core's setting is the last entry. A local window is its own Core.
    auto* heard = window.findChild<QAction*>("showDigitalVoiceHeardAction");
    QVERIFY(heard);
    QCOMPARE(modeMenu->actions().constLast(), heard);
    QCOMPARE(heard->text(), QStringLiteral("Show Digital Voice Modes Heard"));
    QVERIFY(heard->isEnabled() && heard->isCheckable() && heard->isChecked());
    heard->trigger();
    QVERIFY(!radio->showDigitalVoiceHeard() && !heard->isChecked());
    radio->setShowDigitalVoiceHeard(true);
    QVERIFY(heard->isChecked());
    const int first = labels.indexOf(QStringLiteral("RADE V2 (USB)")) + 1;
    QVERIFY(first > 0);
    const auto item = [modeMenu](const QString& text) {
        for (QAction* action : modeMenu->actions()) {
            if (action->text() == text) { return action; }
        }
        return static_cast<QAction*>(nullptr);
    };
    int at = first;
    for (const NewMode& entry : kNewModes) {
        QCOMPARE(labels.value(at++), QString::fromLatin1(entry.label));
        QAction* action = item(QString::fromLatin1(entry.label));
        QVERIFY(action);
        QCOMPARE(action->toolTip().simplified(), QString::fromLatin1(entry.tip));
        QVERIFY(action->isEnabled());
        action->trigger();
        QCOMPARE(slice->dspMode(), entry.mode);
        QVERIFY(action->isChecked());
        emit modeMenu->aboutToShow();
        QVERIFY(action->isChecked());
        QVERIFY(!item(QStringLiteral("RADE sideband"))->isEnabled());
        QVERIFY(analog->isEnabled());
        QCOMPARE(analog->text(),
                 QStringLiteral("Monitor %1 in analog").arg(QString::fromLatin1(entry.name)));
        // To USB on the same frequency and back, from the menu and from the panel.
        const double dial = slice->frequency();
        auto* panelButton = window.findChild<RadeApplet*>()->findChild<QPushButton*>(
            QStringLiteral("radeAnalogMonitor"));
        QVERIFY(panelButton);
        analog->trigger();
        QCOMPARE(slice->dspMode(), DSPMode::USB);
        QCOMPARE(slice->frequency(), dial);
        analog->trigger();
        QCOMPARE(slice->dspMode(), entry.mode);
        QTRY_VERIFY(panelButton->isEnabled());
        panelButton->click();
        QCOMPARE(slice->dspMode(), DSPMode::USB);
        QCOMPARE(slice->frequency(), dial);
        // The panel is gray in USB, so the way back is the Mode menu.
        analog->trigger();
        QCOMPARE(slice->dspMode(), entry.mode);
    }
    // Outside the digital voice modes the panel says what it needs, from the start.
    MainWindow fresh({}, nullptr, MainWindow::ConnectionStartup::Deferred);
    QCOMPARE(fresh.findChild<ContainerManager*>()->contentRegistry()->unavailableReason(
                 QStringLiteral("applet:RADE")),
             QStringLiteral("Choose a RADE, NORA V2, PACE V1 or MONDRIAN mode to use this panel."));
    slice->setDspMode(DSPMode::LSB);
    QVERIFY(item(QStringLiteral("LSB"))->isChecked());
    QVERIFY(!item(QStringLiteral("MONDRIAN (USB)"))->isChecked());
}

// A window of a Core that does not listen for the digital voice modes.
void TestModeMenuRade::anOlderCoreGraysTheVoiceHeardEntry()
{
    RemoteStationOptions station;
    station.url = QStringLiteral("wss://127.0.0.1:1");  // deferred: never opened
    MainWindow window(station, nullptr, MainWindow::ConnectionStartup::Deferred);
    RadioModel* const radio = window.radioModel();
    QCOMPARE(radio->role(), RadioModel::Role::Remote);
    auto* const heard = window.findChild<QAction*>("showDigitalVoiceHeardAction");
    QVERIFY(heard);
    QVERIFY(heard->isVisible() && !heard->isEnabled() && !heard->isChecked());
    QCOMPARE(heard->toolTip(), QStringLiteral("Connect to the Core to use this."));
    radio->setStationConnectionState(ConnectionState::Connected);
    QMenu* modeMenu = nullptr;
    for (QMenu* menu : window.findChildren<QMenu*>()) {
        if (menu->actions().contains(heard)) { modeMenu = menu; }
    }
    QVERIFY(modeMenu);
    emit modeMenu->aboutToShow();
    QVERIFY(heard->isVisible() && !heard->isEnabled() && !heard->isChecked());
    QCOMPARE(heard->toolTip(), QStringLiteral("Update the Core to use this."));
    // The Core is updated.
    radio->setStationHearsDigitalVoice(true);
    QVERIFY(heard->isEnabled() && heard->isChecked());
    QCOMPARE(heard->toolTip(), heard->text());  // no reason any more
}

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
