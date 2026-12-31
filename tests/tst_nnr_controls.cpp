// SPDX-License-Identifier: GPL-2.0-or-later
// NereusSDR-original production-widget tests for WDSP 2.10 NNR controls.

#include <QtTest/QtTest>

#include "core/dsp/NnrSettings.h"
#include "core/AppSettings.h"
#include "gui/widgets/DspParamPopup.h"
#include "gui/widgets/NnrControls.h"
#include "gui/widgets/RxDashboard.h"
#include "gui/widgets/StatusBadge.h"
#include "gui/widgets/VfoWidget.h"
#include "gui/MainWindow.h"
#include "OperatorWording.h"
#include "core/session/IStationLink.h"
#include "gui/styles/AppTheme.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QComboBox>
#include <QActionGroup>
#include <QApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMenu>
#include <QPixmap>
#include <QPushButton>
#include <QSignalSpy>
#include <QToolButton>

using namespace NereusSDR;

namespace {

template<typename T>
T* control(NnrControls& controls, const char* name)
{
    auto* result = controls.findChild<T*>(QString::fromLatin1(name));
    Q_ASSERT(result);
    return result;
}

QPushButton* buttonWithText(QWidget& parent, const QString& text)
{
    for (auto* button : parent.findChildren<QPushButton*>()) {
        if (button->text() == text) return button;
    }
    return nullptr;
}

bool captureIfRequested(QWidget& widget, const QString& fileName,
                        const QSize& minimumSize)
{
    const QString directory = qEnvironmentVariable("NEREUS_DSP_UI_CAPTURE_DIR");
    if (directory.isEmpty()) {
        return true;
    }
    if (!QDir().mkpath(directory)) {
        return false;
    }
    widget.ensurePolished();
    widget.adjustSize();
    widget.resize(qMax(widget.width(), minimumSize.width()),
                  qMax(widget.height(), minimumSize.height()));
    widget.show();
    QApplication::processEvents();
    // Native font/style metrics can settle only after the first show.
    widget.adjustSize();
    widget.resize(qMax(widget.width(), minimumSize.width()),
                  qMax(widget.height(), minimumSize.height()));
    QApplication::processEvents();
    return widget.grab().save(QDir(directory).filePath(fileName), "PNG");
}

} // namespace

class TestNnrControls final : public QObject
{
    Q_OBJECT

private slots:
    void editsAllNineAcceptedPropertiesWithFractionalPrecision();
    void refusedEditSnapsBackToAcceptedReadback();
    void allFourModelsRoundTrip();
    void resetPreservesModelAndNrSelection();
    void contextOpeningDoesNotEnableNnr();
    void refusedNrChoiceSnapsBackAndSaysWhy();
    void refusedNrChoiceIsShownOnceWhereItWasAsked();
    void radeBypassFollowsTheSelectedReceiverInTheDspMenu();
    void theDspMenuChoosesAmongAllFourModels();
    void theDspMenuSaysWhyNnrCannotRun();
    void bindingStaysWithOpenerAndInvalidatesOnDestruction();
    void stationSessionChangeInvalidatesBinding();
    void diagnosticActionIsTemporaryAndRequiresReadyRuntime();
    void diagnosticModesAndTuningHelpDescribeWdspBehavior();
    void compactAdvancedExpansionPersistsAsGuiPreference();
    void stepBackNoticeExplainsAndTryAgainAsksForTheSavedChoice();
    void stepBackIndicatorsOnTheVfoFlagAndDashboard();
    void choosingAnotherModelAsksToTryAgainOnce();
    void remoteWindowsNameTheCoreComputer();
    void measuredWarningRetainsSelectionAndOffersExplicitActions();
    void useStandardKeepsACwChoiceOnACwModel();
    void theModelsLineWraps();
    void wrappedDiagnosticsRemainReadable();
};

namespace {
const QString kStandardOnlyText = QStringLiteral(
    "Noise reduction is using the Standard model. This computer could not keep up with Premium.");
const QString kOffText = QStringLiteral(
    "Noise reduction was turned off. This computer could not keep up.");
}

void TestNnrControls::wrappedDiagnosticsRemainReadable()
{
    SliceModel slice(0);
    NnrDiagnostics runtime;
    runtime.explanation = QStringLiteral(
        "The selected noise reduction model is unavailable. Receiver processing cannot use this model. "
        "Select an available model or inspect the station model assets before trying again.");
    slice.updateNnrDiagnostics(runtime);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Full);
    controls.ensurePolished();
    controls.adjustSize();
    controls.show();
    QApplication::processEvents();
    controls.adjustSize();
    QApplication::processEvents();
    auto* status = control<QLabel>(controls, "nnrStatusReadback");
    QVERIFY(status->sizePolicy().hasHeightForWidth());
    const int required = qMax(status->fontMetrics().height(), status->heightForWidth(status->width()));
    QVERIFY2(status->height() >= required, qPrintable(QStringLiteral("Wrapped status has %1 px for %2 px of text")
        .arg(status->height()).arg(required)));
}

void TestNnrControls::allFourModelsRoundTrip()
{
    SliceModel slice(0);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Full);
    auto* combo = control<QComboBox>(controls, "nnrModelCombo");
    QCOMPARE(combo->count(), 4);
    QCOMPARE(combo->itemText(0), QStringLiteral("Voice Standard"));
    QCOMPARE(combo->itemText(1), QStringLiteral("Voice Premium"));
    QCOMPARE(combo->itemText(2), QStringLiteral("CW Standard"));
    QCOMPARE(combo->itemText(3), QStringLiteral("CW Premium"));
    QCOMPARE(combo->currentData().toInt(), 0);
    for (int slot : {2, 3, 1, 0}) {
        const int index = combo->findData(slot);
        QVERIFY(index >= 0);
        combo->setCurrentIndex(index);
        emit combo->activated(index);
        QCOMPARE(slice.nnrModelSlot(), slot);
        slice.setNnrModelSlot((slot + 1) % 4);
        QCOMPARE(combo->currentData().toInt(), slice.nnrModelSlot());
    }
    QCOMPARE(slice.activeNr(), NrSlot::Off);
}

void TestNnrControls::measuredWarningRetainsSelectionAndOffersExplicitActions()
{
    SliceModel slice(0);
    slice.setNnrModelSlot(1);
    slice.setActiveNr(NrSlot::NNR);
    NnrDiagnostics runtime;
    runtime.available = true;
    runtime.ready = true;
    runtime.running = true;
    runtime.modelAvailable = {true, true};
    runtime.actualModelSlot = 1;
    runtime.rateSupported = true;
    runtime.dspRateHz = 48000;
    runtime.networkRateHz = 48000;
    runtime.modelSources = {NnrModelSource::Bundled, NnrModelSource::Bundled};
    slice.updateNnrDiagnostics(runtime);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Compact);
    VfoWidget vfo;
    vfo.setSlice(&slice);
    RxDashboard dashboard;
    dashboard.bindSlice(&slice);
    const QString warning = QStringLiteral("Receiver A: receive processing is falling behind. The selected noise reduction remains running.");
    QVERIFY(slice.applyStationNnrDiagnostic("nnrLoadWarning", warning));
    auto* row = controls.findChild<QWidget*>(QStringLiteral("nnrLoadWarningRow"));
    QVERIFY(row);
    QVERIFY(row->isVisibleTo(&controls));
    auto* notice = control<QLabel>(controls, "nnrLoadWarningNotice");
    QCOMPARE(notice->text(), warning);
    QCOMPARE(slice.nnrLimit(), 0);
    QCOMPARE(slice.nnrModelSlot(), 1);
    QCOMPARE(slice.activeNr(), NrSlot::NNR);
    auto* standard = control<QPushButton>(controls, "nnrUseStandardButton");
    auto* off = control<QPushButton>(controls, "nnrTurnOffButton");
    QVERIFY(standard->isEnabled());
    QVERIFY(off->isEnabled());
    QVERIFY(captureIfRequested(controls, QStringLiteral("nnr-load-warning-compact.png"), QSize(420, 360)));
    NnrControls full(nullptr, &slice, NnrControls::Presentation::Full);
    QVERIFY(captureIfRequested(full, QStringLiteral("nnr-load-warning-full.png"), QSize(480, 720)));
    QCOMPARE(vfo.findChild<QLabel*>(QStringLiteral("vfoNnrLimitIndicator"))->toolTip(), warning);
    QCOMPARE(dashboard.badgeForRung(8)->toolTip(), warning);
    QSignalSpy retry(&slice, &SliceModel::nnrRetryRequested);
    QSignalSpy modelPicks(&slice, &SliceModel::nnrModelSlotChanged);
    slice.setReadOnlyListener(true, QStringLiteral("Another device controls receiver A."));
    QVERIFY(!standard->isEnabled());
    QVERIFY(!off->isEnabled());
    standard->click();
    off->click();
    QCOMPARE(slice.nnrModelSlot(), 1);
    QCOMPARE(slice.activeNr(), NrSlot::NNR);
    slice.setReadOnlyListener(false, {});
    standard->click();
    standard->click();
    QCOMPARE(modelPicks.count(), 1);
    QCOMPARE(slice.nnrModelSlot(), 0);
    QCOMPARE(slice.activeNr(), NrSlot::NNR);
    QCOMPARE(retry.count(), 0);
    QVERIFY(slice.applyStationNnrDiagnostic("nnrLoadWarning", warning));
    off->click();
    off->click();
    QCOMPARE(slice.activeNr(), NrSlot::Off);
    QCOMPARE(slice.nnrModelSlot(), 0);
    QVERIFY(!row->isVisibleTo(&controls));
    slice.setActiveNr(NrSlot::NNR);
    QVERIFY(slice.applyStationNnrDiagnostic("nnrLoadWarning", QString()));
    QVERIFY(!row->isVisibleTo(&controls));
    QVERIFY(vfo.findChild<QLabel*>(QStringLiteral("vfoNnrLimitIndicator"))->isHidden());
    // A pressure warning cannot replace a real old-Core limit or runtime error.
    QVERIFY(slice.applyStationNnrDiagnostic("nnrLoadWarning", warning));
    slice.setNnrLimit(1);
    QVERIFY(control<QWidget>(controls, "nnrLimitRow")->isVisibleTo(&controls));
    QCOMPARE(control<QLabel>(controls, "nnrLimitNotice")->text(), slice.nnrLimitText());
    slice.reportNnrEditResult(QStringLiteral("The selected NNR model is unavailable."));
    QVERIFY(control<QLabel>(controls, "nnrStatusReadback")->text().contains(QStringLiteral("unavailable")));
    QVERIFY(captureIfRequested(controls, QStringLiteral("nnr-warning-legacy-error-coexistence.png"), QSize(420, 360)));
    SliceModel other(1);
    controls.bindSlice(&other);
    QVERIFY(!row->isVisibleTo(&controls));
}

void TestNnrControls::useStandardKeepsACwChoiceOnACwModel()
{
    SliceModel slice(0);
    slice.setNnrModelSlot(3);
    slice.setActiveNr(NrSlot::NNR);
    NnrDiagnostics runtime;
    runtime.available = true;
    runtime.ready = true;
    runtime.running = true;
    runtime.modelAvailable = {true, true, true, true};
    slice.updateNnrDiagnostics(runtime);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Compact);
    const QString warning = QStringLiteral("Receiver A: receive processing is falling behind.");
    QVERIFY(slice.applyStationNnrDiagnostic("nnrLoadWarning", warning));
    auto* standard = control<QPushButton>(controls, "nnrUseStandardButton");
    QVERIFY(standard->isEnabled());
    standard->click();
    QCOMPARE(slice.nnrModelSlot(), 2);
    // CW Standard is already the standard model: nothing more to offer.
    QVERIFY(!standard->isVisibleTo(&controls));

    // With no CW Standard loaded, a CW choice has no standard to go to.
    slice.setNnrModelSlot(3);
    runtime.modelAvailable = {true, true, false, true};
    slice.updateNnrDiagnostics(runtime);
    QVERIFY(!standard->isVisibleTo(&controls));
}

// Four models and the one in use are one long line; it wraps instead of
// widening the popup.
void TestNnrControls::theModelsLineWraps()
{
    SliceModel slice(0);
    NnrDiagnostics runtime;
    runtime.modelAvailable = {true, true, true, true};
    slice.updateNnrDiagnostics(runtime);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Compact);
    controls.ensurePolished();
    auto* models = control<QLabel>(controls, "nnrModelsReadback");
    QVERIFY(models->text().contains(QStringLiteral("CW Premium")));
    QVERIFY(models->wordWrap());
    const int line = models->fontMetrics().horizontalAdvance(models->text());
    QVERIFY2(models->minimumSizeHint().width() < line,
             qPrintable(QStringLiteral("%1 of %2").arg(models->minimumSizeHint().width()).arg(line)));
    QVERIFY(models->heightForWidth(line / 2) > models->fontMetrics().height());
}

// R-R3-40: while the Core holds the receiver below the saved choice, the
// controls say why in plain words and offer "Try again"; choosing the model
// already shown counts as asking again.
void TestNnrControls::stepBackNoticeExplainsAndTryAgainAsksForTheSavedChoice()
{
    SliceModel slice(9);
    slice.setNnrModelSlot(1);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Compact);
    auto* row = control<QWidget>(controls, "nnrLimitRow");
    auto* notice = control<QLabel>(controls, "nnrLimitNotice");
    auto* tryAgain = control<QPushButton>(controls, "nnrTryAgainButton");
    auto* model = control<QComboBox>(controls, "nnrModelCombo");
    QVERIFY(!row->isVisibleTo(&controls));
    QCOMPARE(tryAgain->text(), QStringLiteral("Try again"));
    QSignalSpy retry(&slice, &SliceModel::nnrRetryRequested);

    emit model->activated(model->findData(1));   // no limit: nothing to ask
    QCOMPARE(retry.count(), 0);

    slice.setNnrLimit(static_cast<int>(NnrLimit::StandardOnly));
    QVERIFY(row->isVisibleTo(&controls));
    QCOMPARE(notice->text(), kStandardOnlyText);
    QCOMPARE(model->currentData().toInt(), 1);   // still the saved choice
    tryAgain->click();
    QCOMPARE(retry.count(), 1);
    emit model->activated(model->findData(1));   // Premium again, same index
    QCOMPARE(retry.count(), 2);
    QCOMPARE(slice.nnrModelSlot(), 1);

    slice.setNnrLimit(static_cast<int>(NnrLimit::Off));
    QCOMPARE(notice->text(), kOffText);
    QVERIFY(captureIfRequested(controls, QStringLiteral("nnr-step-back-compact.png"),
                               QSize(420, 360)));
    slice.setNnrLimit(static_cast<int>(NnrLimit::None));
    QVERIFY(!row->isVisibleTo(&controls));
}

void TestNnrControls::stepBackIndicatorsOnTheVfoFlagAndDashboard()
{
    SliceModel slice(10);
    slice.setActiveNr(NrSlot::NNR);
    VfoWidget vfo;
    vfo.setSlice(&slice);
    auto* indicator = vfo.findChild<QLabel*>(QStringLiteral("vfoNnrLimitIndicator"));
    auto* nnr = buttonWithText(vfo, QStringLiteral("NNR"));
    QVERIFY(indicator);
    QVERIFY(nnr);
    // The flag's DSP tab may not be the page shown, so this checks the
    // indicator's own shown/hidden state.
    const QString normalTip = nnr->toolTip();
    QVERIFY(indicator->isHidden());

    RxDashboard dashboard;
    dashboard.bindSlice(&slice);
    StatusBadge* nrBadge = dashboard.badgeForRung(8);
    QVERIFY(nrBadge);
    QCOMPARE(nrBadge->variant(), StatusBadge::Variant::On);

    slice.setNnrLimit(static_cast<int>(NnrLimit::StandardOnly));
    QVERIFY(!indicator->isHidden());
    QCOMPARE(indicator->toolTip(), kStandardOnlyText);
    QCOMPARE(nnr->toolTip(), kStandardOnlyText);
    QCOMPARE(nrBadge->variant(), StatusBadge::Variant::Warn);
    QCOMPARE(nrBadge->toolTip(), kStandardOnlyText);

    slice.setNnrLimit(static_cast<int>(NnrLimit::Off));
    QCOMPARE(nnr->toolTip(), kOffText);
    QCOMPARE(nrBadge->toolTip(), kOffText);

    slice.setNnrLimit(static_cast<int>(NnrLimit::None));
    QVERIFY(indicator->isHidden());
    QCOMPARE(nnr->toolTip(), normalTip);
    QCOMPARE(nrBadge->variant(), StatusBadge::Variant::On);

    // A new slice on the flag brings its own state; the old one is let go.
    SliceModel other(11);
    other.setNnrLimit(static_cast<int>(NnrLimit::Off));
    vfo.setSlice(&other);
    QVERIFY(!indicator->isHidden());
    slice.setNnrLimit(static_cast<int>(NnrLimit::None));
    QVERIFY(!indicator->isHidden());
}

// R-R3-40: picking a different model while limited is one request to try
// again, though the combo signals both a changed index and an activation.
// With no Core to clear the limit at once (a remote GUI waits for the Core)
// the second signal must not send a second request.
void TestNnrControls::choosingAnotherModelAsksToTryAgainOnce()
{
    SliceModel slice(12);
    slice.setNnrModelSlot(1);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Compact);
    auto* model = control<QComboBox>(controls, "nnrModelCombo");
    slice.setNnrLimit(static_cast<int>(NnrLimit::StandardOnly));
    QSignalSpy retry(&slice, &SliceModel::nnrRetryRequested);

    const int standard = model->findData(0);
    model->setCurrentIndex(standard);   // what the popup does for a pick
    emit model->activated(standard);
    QCOMPARE(retry.count(), 1);
    QCOMPARE(slice.nnrModelSlot(), 0);

    QCoreApplication::processEvents();
    emit model->activated(standard);    // the same model, a later pick
    QCOMPARE(retry.count(), 2);
}

// R-R3-40: in a remote window (the limit arrived from the Core through the
// station mirror) every step-back text names the Core computer.
void TestNnrControls::remoteWindowsNameTheCoreComputer()
{
    const QString coreStandard = QStringLiteral(
        "Noise reduction is using the Standard model. The Core computer could not keep up with Premium.");
    const QString coreOff = QStringLiteral(
        "Noise reduction was turned off. The Core computer could not keep up.");
    SliceModel slice(13);
    slice.setActiveNr(NrSlot::NNR);
    slice.setNnrModelSlot(1);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Compact);
    auto* notice = control<QLabel>(controls, "nnrLimitNotice");
    VfoWidget vfo;
    vfo.setSlice(&slice);
    auto* indicator = vfo.findChild<QLabel*>(QStringLiteral("vfoNnrLimitIndicator"));
    auto* nnr = buttonWithText(vfo, QStringLiteral("NNR"));
    QVERIFY(indicator);
    QVERIFY(nnr);
    RxDashboard dashboard;
    dashboard.bindSlice(&slice);
    StatusBadge* nrBadge = dashboard.badgeForRung(8);
    QVERIFY(nrBadge);

    QVERIFY(slice.applyStationNnrDiagnostic("nnrLimit", 1));
    QCOMPARE(notice->text(), coreStandard);
    QCOMPARE(indicator->toolTip(), coreStandard);
    QCOMPARE(nnr->toolTip(), coreStandard);
    QCOMPARE(nrBadge->toolTip(), coreStandard);
    QCOMPARE(slice.nnrStatus(), coreStandard);

    QVERIFY(slice.applyStationNnrDiagnostic("nnrLimit", 2));
    QCOMPARE(notice->text(), coreOff);
    QCOMPARE(indicator->toolTip(), coreOff);
    QCOMPARE(nnr->toolTip(), coreOff);
    QCOMPARE(nrBadge->toolTip(), coreOff);
}

void TestNnrControls::editsAllNineAcceptedPropertiesWithFractionalPrecision()
{
    SliceModel slice(3);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Full);

    auto* model = control<QComboBox>(controls, "nnrModelCombo");
    auto* floor = control<QDoubleSpinBox>(controls, "nnrMaskFloorSpin");
    auto* position = control<QComboBox>(controls, "nnrPositionCombo");
    auto* alpha = control<QDoubleSpinBox>(controls, "nnrAlphaSpin");
    auto* knee = control<QDoubleSpinBox>(controls, "nnrAlphaKneeSpin");
    auto* tau = control<QDoubleSpinBox>(controls, "nnrTauSpin");
    auto* gain = control<QDoubleSpinBox>(controls, "nnrMaxGainSpin");
    auto* attack = control<QDoubleSpinBox>(controls, "nnrAttackSpin");
    auto* release = control<QDoubleSpinBox>(controls, "nnrReleaseSpin");

    model->setCurrentIndex(model->findData(1));
    floor->setValue(-31.25);
    position->setCurrentIndex(position->findData(static_cast<int>(NrPosition::PreAgc)));
    alpha->setValue(1.23);
    knee->setValue(12.3);
    tau->setValue(3.25);
    gain->setValue(14.5);
    attack->setValue(23.4);
    release->setValue(87.6);

    QCOMPARE(slice.nnrModelSlot(), 1);
    QCOMPARE(slice.nnrMaskFloorDb(), -31.25);
    QCOMPARE(slice.nnrPosition(), NrPosition::PreAgc);
    QCOMPARE(slice.nnrAlpha(), 1.23);
    QCOMPARE(slice.nnrAlphaKneeDb(), 12.3);
    QCOMPARE(slice.nnrTauSeconds(), 3.25);
    QCOMPARE(slice.nnrMaxGainDb(), 14.5);
    QCOMPARE(slice.nnrAttackMs(), 23.4);
    QCOMPARE(slice.nnrReleaseMs(), 87.6);
    QCOMPARE(floor->value(), -31.25);
}

void TestNnrControls::refusedEditSnapsBackToAcceptedReadback()
{
    SliceModel slice(4);
    slice.setNnrSettingsApplier([](const NnrSettings& requested, QString* reason)
        -> std::optional<NnrSettings> {
        if (qFuzzyCompare(requested.alpha, 2.5)) {
            if (reason) *reason = QStringLiteral("That live model is unavailable.");
            return std::nullopt;
        }
        return requested;
    });
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Full);
    auto* alpha = control<QDoubleSpinBox>(controls, "nnrAlphaSpin");

    alpha->setValue(2.5);

    QCOMPARE(slice.nnrAlpha(), 1.0);
    QCOMPARE(alpha->value(), 1.0);
    QVERIFY(control<QLabel>(controls, "nnrStatusReadback")->text().contains(
        QStringLiteral("unavailable"), Qt::CaseInsensitive));
}

void TestNnrControls::resetPreservesModelAndNrSelection()
{
    SliceModel slice(5);
    slice.setNnrModelSlot(1);
    slice.setNnrAlpha(3.2);
    slice.setNnrMaskFloorDb(-42.25);
    slice.setActiveNr(NrSlot::NNR);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Full);

    control<QPushButton>(controls, "nnrResetButton")->click();

    const NnrSettings defaults;
    QCOMPARE(slice.nnrModelSlot(), 1);
    QCOMPARE(slice.activeNr(), NrSlot::NNR);
    QCOMPARE(slice.nnrMaskFloorDb(), defaults.maskFloorDb);
    QCOMPARE(slice.nnrPosition(), defaults.position);
    QCOMPARE(slice.nnrAlpha(), defaults.alpha);
    QCOMPARE(slice.nnrAlphaKneeDb(), defaults.alphaKneeDb);
    QCOMPARE(slice.nnrTauSeconds(), defaults.tauSeconds);
    QCOMPARE(slice.nnrMaxGainDb(), defaults.maxGainDb);
    QCOMPARE(slice.nnrAttackMs(), defaults.attackMs);
    QCOMPARE(slice.nnrReleaseMs(), defaults.releaseMs);
}

void TestNnrControls::contextOpeningDoesNotEnableNnr()
{
    SliceModel slice(6);
    VfoWidget vfo;
    vfo.setSlice(&slice);
    auto* nnr = buttonWithText(vfo, QStringLiteral("NNR"));
    QVERIFY(nnr);
    QCOMPARE(slice.activeNr(), NrSlot::Off);
    QSignalSpy selectionSpy(&slice, &SliceModel::activeNrChanged);

    QVERIFY(QMetaObject::invokeMethod(nnr, "customContextMenuRequested",
                                      Qt::DirectConnection, Q_ARG(QPoint, QPoint(1, 1))));

    QCOMPARE(slice.activeNr(), NrSlot::Off);
    QCOMPARE(selectionSpy.count(), 0);
    QVERIFY(vfo.findChild<DspParamPopup*>());
}

// Fix wave I3: a noise reducer the receiver refuses (NR3 on a Core with no
// NR3 model) leaves the VFO's buttons as the receiver has them and shows the
// plain reason, whatever was on before.
void TestNnrControls::refusedNrChoiceSnapsBackAndSaysWhy()
{
    SliceModel slice(7);
    const QString why =
        QStringLiteral("No NR3 model file was found on this Core, so NR3 cannot run.");
    slice.setNrSelectionApplier([why](NrSlot requested, QString* reason) {
        if (requested != NrSlot::NR3) { return true; }
        if (reason) { *reason = why; }
        return false;
    });
    VfoWidget vfo;
    vfo.setSlice(&slice);
    auto* nr2 = buttonWithText(vfo, QStringLiteral("NR2"));
    auto* nr3 = buttonWithText(vfo, QStringLiteral("NR3"));
    QVERIFY(nr2 && nr3);
    QSignalSpy refused(&slice, &SliceModel::nrSelectionRefused);

    nr3->click();
    QCOMPARE(slice.activeNr(), NrSlot::Off);
    QVERIFY(!nr3->isChecked());
    QCOMPARE(refused.count(), 1);
    QCOMPARE(refused.constFirst().at(0).toString(), why);
    QCOMPARE(slice.nnrLastError(), why);
    QCOMPARE(vfo.nrRefusalForTest(), why);

    nr2->click();
    QCOMPARE(slice.activeNr(), NrSlot::NR2);
    nr3->click();
    QCOMPARE(slice.activeNr(), NrSlot::NR2);
    QVERIFY(nr2->isChecked());
    QVERIFY(!nr3->isChecked());
    QCOMPARE(refused.count(), 2);
}

// Follow-up item 3 (R-R3-21): one refused click, one message, at the control
// that was clicked. A choice from the DSP > NR menu is answered by the menu
// (the text it returns for its notice) and not by the VFO flag as well; a
// flag click is answered at the flag. Both in plain words.
void TestNnrControls::radeBypassFollowsTheSelectedReceiverInTheDspMenu()
{
    RadioModel radio;
    SliceModel modem(0);
    SliceModel voice(1);
    modem.setDspMode(DSPMode::RADE_U);
    voice.setDspMode(DSPMode::LSB);
    for (SliceModel* slice : {&modem, &voice}) {
        slice->setActiveNr(NrSlot::NR2);
        slice->setAnfEnabled(true);
        slice->setSnbEnabled(true);
    }

    QActionGroup nr(nullptr);
    QAction off(QStringLiteral("Off"));
    QAction nr2(QStringLiteral("NR2"));
    QAction anf(QStringLiteral("ANF"));
    QAction snb(QStringLiteral("SNB"));
    for (QAction* action : {&off, &nr2, &anf, &snb}) {
        action->setCheckable(true);
    }
    off.setData(static_cast<int>(NrSlot::Off));
    nr2.setData(static_cast<int>(NrSlot::NR2));
    nr.addAction(&off);
    nr.addAction(&nr2);
    QSignalSpy anfChanges(&anf, &QAction::toggled);
    QSignalSpy snbChanges(&snb, &QAction::toggled);

    MainWindow::refreshNoiseMenu(radio, &modem, nr, anf, snb);
    QVERIFY(off.isChecked());
    for (QAction* action : {&nr2, &anf, &snb}) {
        QVERIFY(!action->isEnabled());
        QVERIFY(!action->isChecked());
        QVERIFY(action->toolTip().contains(QStringLiteral("RADE")));
    }
    modem.setDspMode(DSPMode::NORA2);
    MainWindow::refreshNoiseMenu(radio, &modem, nr, anf, snb);
    for (QAction* action : {&nr2, &anf, &snb}) {
        QVERIFY(!action->isEnabled());
        QVERIFY(action->toolTip().contains(QStringLiteral("NORA V2")));
    }
    modem.setDspMode(DSPMode::RADE_U);
    MainWindow::refreshNoiseMenu(radio, &voice, nr, anf, snb);
    QVERIFY(!off.isChecked());
    for (QAction* action : {&nr2, &anf, &snb}) {
        QVERIFY(action->isEnabled());
        QVERIFY(action->isChecked());
        QVERIFY(!action->toolTip().contains(QStringLiteral("RADE")));
    }
    QCOMPARE(anfChanges.size(), 0);
    QCOMPARE(snbChanges.size(), 0);
    QCOMPARE(modem.activeNr(), NrSlot::NR2);
    MainWindow::refreshNoiseMenu(radio, &modem, nr, anf, snb);
    QVERIFY(off.isEnabled());
    QVERIFY(off.toolTip().contains(QStringLiteral("Clear saved")));
    QVERIFY(MainWindow::applyNrMenuChoice(&modem, NrSlot::Off).isEmpty());
    QCOMPARE(modem.activeNr(), NrSlot::Off);
    QCOMPARE(modem.dspMode(), DSPMode::RADE_U);
    QCOMPARE(voice.activeNr(), NrSlot::NR2);
    QVERIFY(modem.anfEnabled());
    QVERIFY(modem.snbEnabled());
}

void TestNnrControls::refusedNrChoiceIsShownOnceWhereItWasAsked()
{
    SliceModel slice(7);
    const QString why =
        QStringLiteral("No NR3 model file was found on this Core, so NR3 cannot run.");
    slice.setNrSelectionApplier([why](NrSlot requested, QString* reason) {
        if (requested == NrSlot::NNR) {
            if (reason) { *reason = QStringLiteral("This station session does not support NNR."); }
            return false;
        }
        if (requested != NrSlot::NR3) { return true; }
        if (reason) { *reason = why; }
        return false;
    });
    VfoWidget vfo;
    vfo.setSlice(&slice);
    auto* nr3 = buttonWithText(vfo, QStringLiteral("NR3"));
    QVERIFY(nr3);

    // From the menu: the menu has the reason; the flag only follows.
    const QString fromMenu = MainWindow::applyNrMenuChoice(&slice, NrSlot::NR3);
    QCOMPARE(fromMenu, why);
    QVERIFY(OperatorWording::isPlain(fromMenu));
    QCOMPARE(slice.activeNr(), NrSlot::Off);
    QVERIFY(!nr3->isChecked());
    QVERIFY(vfo.nrRefusalForTest().isEmpty());

    // A reason naming internal terms is shown in user words.
    const QString nnr = MainWindow::applyNrMenuChoice(&slice, NrSlot::NNR);
    QVERIFY(!nnr.isEmpty());
    QVERIFY2(OperatorWording::isPlain(nnr), qPrintable(nnr));
    QVERIFY(vfo.nrRefusalForTest().isEmpty());

    // An accepted menu choice has nothing to say.
    QVERIFY(MainWindow::applyNrMenuChoice(&slice, NrSlot::NR2).isEmpty());
    QCOMPARE(slice.activeNr(), NrSlot::NR2);

    // From the flag: the flag says why.
    nr3->click();
    QCOMPARE(slice.activeNr(), NrSlot::NR2);
    QVERIFY(!nr3->isChecked());
    QCOMPARE(vfo.nrRefusalForTest(), why);

    // A later menu refusal does not leave the flag's old reason standing
    // as if the flag had been refused again; the next flag click clears it.
    auto* nr2 = buttonWithText(vfo, QStringLiteral("NR2"));
    QVERIFY(nr2);
    nr2->click();
    QCOMPARE(slice.activeNr(), NrSlot::Off);
    QVERIFY(vfo.nrRefusalForTest().isEmpty());
}

void TestNnrControls::bindingStaysWithOpenerAndInvalidatesOnDestruction()
{
    RadioModel radio;
    const int firstId = radio.addSlice();
    const int secondId = radio.addSlice();
    QVERIFY(firstId >= 0);
    QVERIFY(secondId >= 0);
    SliceModel* opener = radio.sliceById(firstId);
    QVERIFY(opener);
    NnrControls controls(&radio, opener, NnrControls::Presentation::Compact);
    QSignalSpy invalidated(&controls, &NnrControls::bindingInvalidated);

    radio.setActiveSlice(1);
    QCOMPARE(controls.boundSlice(), opener);
    QCOMPARE(controls.boundSliceId(), firstId);

    radio.removeSlice(firstId);
    QTRY_COMPARE(invalidated.count(), 1);
    QVERIFY(!controls.bindingValid());
}

void TestNnrControls::stationSessionChangeInvalidatesBinding()
{
    RadioModel radio;
    SliceModel slice(7);
    NnrControls controls(&radio, &slice, NnrControls::Presentation::Compact);
    QSignalSpy invalidated(&controls, &NnrControls::bindingInvalidated);

    radio.reportStationLinkStateChanged();

    QCOMPARE(invalidated.count(), 1);
    QVERIFY(!controls.bindingValid());
    QVERIFY(!control<QDoubleSpinBox>(controls, "nnrAlphaSpin")->isEnabled());
}

void TestNnrControls::diagnosticActionIsTemporaryAndRequiresReadyRuntime()
{
    SliceModel slice(8);
    slice.setActiveNr(NrSlot::NR2);
    slice.setNnrAlpha(1.75);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Full);
    auto* apply = control<QPushButton>(controls, "nnrApplyDiagnosticButton");
    QVERIFY(!apply->isEnabled());

    NnrDiagnostics diagnostics;
    diagnostics.available = true;
    diagnostics.ready = true;
    diagnostics.rateSupported = true;
    diagnostics.modelAvailable = {true, true};
    slice.updateNnrDiagnostics(diagnostics);
    QVERIFY(apply->isEnabled());

    auto* testMode = control<QComboBox>(controls, "nnrTestModeCombo");
    auto* outputMode = control<QComboBox>(controls, "nnrOutputModeCombo");
    testMode->setCurrentIndex(testMode->findData(2));
    outputMode->setCurrentIndex(outputMode->findData(0));
    QSignalSpy request(&slice, &SliceModel::nnrDiagnosticsRequested);
    apply->click();

    QCOMPARE(request.count(), 1);
    QCOMPARE(request.first().at(0).toInt(), 2);
    QCOMPARE(request.first().at(1).toInt(), 0);
    QCOMPARE(slice.activeNr(), NrSlot::NR2);
    QCOMPARE(slice.nnrAlpha(), 1.75);
}

void TestNnrControls::diagnosticModesAndTuningHelpDescribeWdspBehavior()
{
    SliceModel slice(9);
    NnrControls controls(nullptr, &slice, NnrControls::Presentation::Full);
    auto* testMode = control<QComboBox>(controls, "nnrTestModeCombo");
    auto* outputMode = control<QComboBox>(controls, "nnrOutputModeCombo");

    QCOMPARE(testMode->itemText(testMode->findData(0)), QStringLiteral("Network"));
    QCOMPARE(testMode->itemText(testMode->findData(1)), QStringLiteral("Identity"));
    QCOMPARE(testMode->itemText(testMode->findData(2)), QStringLiteral("Low-pass"));
    QCOMPARE(outputMode->itemText(outputMode->findData(0)), QStringLiteral("Duplicate I/Q"));
    QCOMPARE(outputMode->itemText(outputMode->findData(1)), QStringLiteral("Q zero"));
    QVERIFY(testMode->itemData(testMode->findData(1), Qt::ToolTipRole)
                .toString().contains(QStringLiteral("unchanged")));
    QVERIFY(outputMode->itemData(outputMode->findData(1), Qt::ToolTipRole)
                .toString().contains(QStringLiteral("zero")));

    QVERIFY(control<QDoubleSpinBox>(controls, "nnrAlphaSpin")
                ->toolTip().contains(QStringLiteral("deep-filter")));
    QVERIFY(control<QDoubleSpinBox>(controls, "nnrTauSpin")
                ->toolTip().contains(QStringLiteral("input-power")));
    QVERIFY(control<QLabel>(controls, "nnrStatusReadback")
                ->text().contains(QStringLiteral("Profiling unavailable")));

    NnrDiagnostics diagnostics;
    diagnostics.available = true;
    diagnostics.ready = true;
    diagnostics.running = true;
    diagnostics.rateSupported = true;
    diagnostics.actualModelSlot = 0;
    diagnostics.modelAvailable = {true, true};
    diagnostics.modelSources = {NnrModelSource::Bundled, NnrModelSource::File};
    diagnostics.dspRateHz = 48000;
    diagnostics.networkRateHz = 16000;
    diagnostics.delaySamples = 384;
    diagnostics.latencyMs = 8.0;
    diagnostics.explanation = QStringLiteral("Network processing is ready.");
    slice.updateNnrDiagnostics(diagnostics);
    QVERIFY2(captureIfRequested(controls, QStringLiteral("nnr-full-normal.png"),
                                QSize(640, 620)),
             "Could not save opt-in full NNR UI capture");
}

void TestNnrControls::compactAdvancedExpansionPersistsAsGuiPreference()
{
    constexpr auto key = "NnrControls/AdvancedExpanded";
    AppSettings& settings = AppSettings::instance();
    const bool existed = settings.contains(QString::fromLatin1(key));
    const QVariant original = settings.value(QString::fromLatin1(key));
    settings.setValue(QString::fromLatin1(key), QStringLiteral("False"));

    SliceModel firstSlice(10);
    firstSlice.setNnrAlpha(1.75);
    firstSlice.setNnrAlphaKneeDb(14.0);
    firstSlice.setNnrTauSeconds(2.5);
    NnrDiagnostics advancedDiagnostics;
    advancedDiagnostics.available = true;
    advancedDiagnostics.ready = true;
    advancedDiagnostics.running = true;
    advancedDiagnostics.rateSupported = true;
    advancedDiagnostics.actualModelSlot = 0;
    advancedDiagnostics.modelAvailable = {true, true};
    advancedDiagnostics.modelSources = {NnrModelSource::Bundled, NnrModelSource::File};
    advancedDiagnostics.dspRateHz = 48000;
    advancedDiagnostics.networkRateHz = 16000;
    advancedDiagnostics.delaySamples = 384;
    advancedDiagnostics.latencyMs = 8.0;
    advancedDiagnostics.explanation = QStringLiteral("Network processing is ready.");
    firstSlice.updateNnrDiagnostics(advancedDiagnostics);
    {
        NnrControls controls(nullptr, &firstSlice, NnrControls::Presentation::Compact);
        auto* toggle = control<QToolButton>(controls, "nnrAdvancedToggle");
        auto* advanced = controls.findChild<QWidget*>(QStringLiteral("nnrAdvancedGroup"));
        QVERIFY(advanced);
        QVERIFY(!toggle->isChecked());
        QVERIFY(advanced->isHidden());
        toggle->setChecked(true);
        QVERIFY(!advanced->isHidden());
        QVERIFY2(captureIfRequested(controls,
                                    QStringLiteral("nnr-compact-advanced.png"),
                                    QSize(600, 640)),
                 "Could not save opt-in compact NNR UI capture");
    }

    SliceModel secondSlice(11);
    {
        NnrControls controls(nullptr, &secondSlice, NnrControls::Presentation::Compact);
        auto* toggle = control<QToolButton>(controls, "nnrAdvancedToggle");
        auto* advanced = controls.findChild<QWidget*>(QStringLiteral("nnrAdvancedGroup"));
        QVERIFY(advanced);
        QVERIFY(toggle->isChecked());
        QVERIFY(!advanced->isHidden());
    }

    if (existed) {
        settings.setValue(QString::fromLatin1(key), original);
    } else {
        settings.remove(QString::fromLatin1(key));
    }
}

namespace {

NnrDiagnostics readyNnr()
{
    NnrDiagnostics ready;
    ready.available = true;
    ready.modelAvailable = {true, true, true, true};
    return ready;
}

// The DSP > NR menu as MainWindow builds it.
void fillNrMenu(QMenu& menu, QActionGroup& group)
{
    menu.setToolTipsVisible(true);
    for (const auto& entry : MainWindow::nrMenuEntries()) {
        QAction* action = menu.addAction(entry.label);
        action->setData(static_cast<int>(entry.slot));
        if (entry.nnrModel >= 0) { action->setProperty(MainWindow::kNnrModelProperty, entry.nnrModel); }
        action->setCheckable(true);
        group.addAction(action);
    }
}

QStringList checkedLabels(const QActionGroup& group)
{
    QStringList labels;
    for (const QAction* action : group.actions()) {
        if (action->isChecked()) { labels << action->text(); }
    }
    return labels;
}

QList<QAction*> nnrActions(const QActionGroup& group)
{
    QList<QAction*> found;
    for (QAction* action : group.actions()) {
        if (action->text().startsWith(QStringLiteral("NNR "))) { found << action; }
    }
    return found;
}

// A Core from before NNR.
class CoreWithoutNnr final : public IStationLink {
public:
    bool stationLinkReady() const override { return true; }
    CommandOutcome requestAddSlice(const QString&) override { return {}; }
    CommandOutcome requestAddSliceOnPan(const QString&) override { return {}; }
    CommandOutcome requestRemoveSlice(int) override { return {}; }
    CommandOutcome requestActiveSlice(int) override { return {}; }
    CommandOutcome requestSliceSampleRate(int, int) override { return {}; }
};

} // namespace

void TestNnrControls::theDspMenuChoosesAmongAllFourModels()
{
    RadioModel radio;
    radio.setConnectionStateForTest(ConnectionState::Connected);
    SliceModel first(0);
    SliceModel second(1);
    first.updateNnrDiagnostics(readyNnr());
    second.updateNnrDiagnostics(readyNnr());
    QMenu menu;
    QActionGroup group(nullptr);
    group.setExclusive(true);
    fillNrMenu(menu, group);
    QAction anf(QStringLiteral("ANF"));
    QAction snb(QStringLiteral("SNB"));

    const QList<QAction*> nnr = nnrActions(group);
    QCOMPARE(nnr.size(), 4);
    // The names the flag and Setup use, in their order.
    NnrControls controls(nullptr, &first, NnrControls::Presentation::Full);
    const auto* model = control<QComboBox>(controls, "nnrModelCombo");
    QCOMPARE(model->count(), 4);
    for (int i = 0; i < 4; ++i) {
        QCOMPARE(nnr.at(i)->text(), QStringLiteral("NNR ") + model->itemText(i));
        QCOMPARE(nnr.at(i)->property(MainWindow::kNnrModelProperty).toInt(), model->itemData(i).toInt());
        const int id = nnr.at(i)->property(MainWindow::kNnrModelProperty).toInt();
        QVERIFY(MainWindow::applyNnrMenuChoice(&first, id).isEmpty());
        QCOMPARE(first.activeNr(), NrSlot::NNR);
        QCOMPARE(first.nnrModelSlot(), id);
        MainWindow::refreshNoiseMenu(radio, &first, group, anf, snb);
        QVERIFY(nnr.at(i)->isEnabled());
        QCOMPARE(checkedLabels(group), QStringList{nnr.at(i)->text()});
    }
    // The menu follows the active slice.
    MainWindow::refreshNoiseMenu(radio, &second, group, anf, snb);
    QCOMPARE(checkedLabels(group), QStringList{QStringLiteral("&Off")});
    MainWindow::refreshNoiseMenu(radio, &first, group, anf, snb);
    if (!qEnvironmentVariableIsEmpty("NEREUS_DSP_UI_CAPTURE_DIR")) {
        applyDarkPalette(*qApp);
        applyAppBaselineQss(*qApp);
        applyWorkspacePalette(*qApp);
    }
    QVERIFY2(captureIfRequested(menu, QStringLiteral("dsp-nr-menu.png"), QSize(1, 1)),
             "Could not save the DSP menu capture");
}

void TestNnrControls::theDspMenuSaysWhyNnrCannotRun()
{
    QMenu menu;
    QActionGroup group(nullptr);
    fillNrMenu(menu, group);
    QAction anf(QStringLiteral("ANF"));
    QAction snb(QStringLiteral("SNB"));
    const auto reasons = [&](const RadioModel& radio, const SliceModel& slice) {
        MainWindow::refreshNoiseMenu(radio, &slice, group, anf, snb);
        QStringList texts;
        for (const QAction* action : nnrActions(group)) {
            texts << (action->isEnabled() ? QString() : action->toolTip());
        }
        return texts;
    };

    SliceModel slice(0);
    RadioModel radio;
    const QString connectFirst = QStringLiteral("Connect to a radio to use NNR.");
    QCOMPARE(reasons(radio, slice), (QStringList{connectFirst, connectFirst, connectFirst, connectFirst}));

    // One model missing: only that one is off.
    radio.setConnectionStateForTest(ConnectionState::Connected);
    NnrDiagnostics some = readyNnr();
    some.modelAvailable[3] = false;
    slice.updateNnrDiagnostics(some);
    const QStringList oneMissing = reasons(radio, slice);
    QCOMPARE(oneMissing.count(QString()), 3);
    QCOMPARE(oneMissing.filter(QStringLiteral("could not be loaded")).size(), 1);

    // A remote window on an older Core.
    CoreWithoutNnr link;
    RadioModel remote(RadioModel::Role::Remote);
    remote.attachStation(&link);
    remote.setConnectionStateForTest(ConnectionState::Connected);
    const QString update = QStringLiteral("This Core does not have NNR. Update the Core to use it.");
    QCOMPARE(reasons(remote, slice), (QStringList{update, update, update, update}));
}

QTEST_MAIN(TestNnrControls)
#include "tst_nnr_controls.moc"
