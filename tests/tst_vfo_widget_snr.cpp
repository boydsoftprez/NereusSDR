// SPDX-License-Identifier: GPL-2.0-or-later
//
// NereusSDR - tst_vfo_widget_snr: VfoWidget SNR row contract (Phase 3R L1).
//
// NEW NereusSDR-native UI extension to VfoWidget. No upstream
// equivalent. Pins the contract that VfoWidget surfaces the active
// slice's snrDb Q_PROPERTY (set by RadeChannel via I5 routing) as a
// single combined-status RichText label.  Row visibility tracks the
// slice's current DSPMode: only shown when mode is either RADE
// sideband (DSPMode::RADE_U or DSPMode::RADE_L).
//
// 2026-05-12 (PR #238 review follow-up): rewritten against the
// 2026-05-11 bench-design RADE status-row refactor that merged the
// separate name + value labels into a single m_snrLabel rendering
// "<prefix> ● <snr>dB" RichText.  The old separate m_snrValue label
// is retained only as a hidden no-op placeholder for API stability;
// the live status text now lives on m_snrLabel.  Color thresholds
// also moved to match AetherSDR VfoWidget.cpp:3424-3432 [@0cd4559]:
//   < 5 dB  -> #e0e040 (yellow)
//   >= 5 dB -> #00ff88 (green)
//   hollow  -> #505050 (grey)
//
// Cases:
//   nanShowsHollowInitialState  - NaN snrDb paints "<prefix> ○ ---" in grey
//   lowSnrShowsYellow           - snrDb=3.0 paints "RADE ● 3dB" in yellow
//   goodSnrShowsGreen           - snrDb=12.0 paints "RADE ● 12dB" in green
//   negativeSnrFormats          - snrDb=-1.0 paints "RADE ● -1dB" in yellow
//   snrHiddenInNonRadeMode      - mode=USB hides row; mode=RADE_U shows it
//   snrVisibleInRadeLower       - mode=RADE_L also shows the row

#include <QtTest>
#include <QSignalSpy>
#include <QLabel>

#include <cmath>
#include <limits>

#include "gui/widgets/VfoWidget.h"
#include "models/SliceModel.h"
#include "core/WdspTypes.h"

using namespace NereusSDR;

class TestVfoWidgetSnr : public QObject {
    Q_OBJECT
private slots:
    void nanShowsHollowInitialState();
    void lowSnrShowsYellow();
    void goodSnrShowsGreen();
    void negativeSnrFormats();
    void snrHiddenInNonRadeMode();
    void snrVisibleInRadeLower();
    void radeReasonReadsOffWithTheReasonAsItsTooltip();
    void theNewModesNameThemselvesUntilACallsign();
    void theNoticeIsTheRowsToolTip();
};

namespace {

// Helper: build a VfoWidget bound to a SliceModel and put it in RADE_U
// mode.  The widget is constructed parentless so QTest can show() it
// without dragging in MainWindow/SpectrumWidget.  setMode(RADE_U)
// drives updateSnrVisibility() -> setRadeActive(true) so the SNR
// label becomes paintable.
void seedRadeMode(VfoWidget* vfo, SliceModel* slice) {
    slice->setDspMode(DSPMode::RADE_U);
    vfo->setSlice(slice);
    vfo->setMode(DSPMode::RADE_U);
}

} // namespace

void TestVfoWidgetSnr::nanShowsHollowInitialState() {
    SliceModel slice;
    VfoWidget vfo;
    seedRadeMode(&vfo, &slice);

    // Initial slice snrDb is NaN.  setRadeSnrLabel(NaN) early-returns
    // (VfoWidget.cpp:794-796) so the label stays at the
    // setRadeActive(true) initial paint: "RADE ○ ---" in grey.
    slice.setSnrDb(std::numeric_limits<double>::quiet_NaN());

    QLabel* label = vfo.snrLabelForTest();
    QVERIFY(label != nullptr);
    QVERIFY2(label->text().contains(QStringLiteral("---")),
             qPrintable(QStringLiteral("expected '---' placeholder, got: %1")
                            .arg(label->text())));
    // Hollow-circle ○ paints with the grey #505050 color marker.
    QVERIFY2(label->text().contains(QStringLiteral("#505050")),
             qPrintable(QStringLiteral("expected grey #505050 marker, got: %1")
                            .arg(label->text())));
}

void TestVfoWidgetSnr::lowSnrShowsYellow() {
    SliceModel slice;
    VfoWidget vfo;
    seedRadeMode(&vfo, &slice);

    slice.setSnrDb(3.0);

    QLabel* label = vfo.snrLabelForTest();
    QVERIFY(label != nullptr);
    QVERIFY2(label->text().contains(QStringLiteral("3dB")),
             qPrintable(QStringLiteral("expected '3dB' in label, got: %1")
                            .arg(label->text())));
    // Below the 5 dB threshold -> yellow #e0e040 (AetherSDR
    // VfoWidget.cpp:3424-3432 [@0cd4559]).
    QVERIFY2(label->text().contains(QStringLiteral("#e0e040")),
             qPrintable(QStringLiteral("expected yellow #e0e040 marker, got: %1")
                            .arg(label->text())));
}

void TestVfoWidgetSnr::goodSnrShowsGreen() {
    SliceModel slice;
    VfoWidget vfo;
    seedRadeMode(&vfo, &slice);

    slice.setSnrDb(12.0);

    QLabel* label = vfo.snrLabelForTest();
    QVERIFY(label != nullptr);
    QVERIFY2(label->text().contains(QStringLiteral("12dB")),
             qPrintable(QStringLiteral("expected '12dB' in label, got: %1")
                            .arg(label->text())));
    // >= 5 dB -> green #00ff88.
    QVERIFY2(label->text().contains(QStringLiteral("#00ff88")),
             qPrintable(QStringLiteral("expected green #00ff88 marker, got: %1")
                            .arg(label->text())));
}

void TestVfoWidgetSnr::negativeSnrFormats() {
    SliceModel slice;
    VfoWidget vfo;
    seedRadeMode(&vfo, &slice);

    slice.setSnrDb(-1.0);

    QLabel* label = vfo.snrLabelForTest();
    QVERIFY(label != nullptr);
    // Negative SNR formats with a single leading "-"; integer-truncate
    // (static_cast<int>) per VfoWidget::setRadeSnrLabel:814.
    QVERIFY2(label->text().contains(QStringLiteral("-1dB")),
             qPrintable(QStringLiteral("expected '-1dB' in label, got: %1")
                            .arg(label->text())));
    // Negative SNR is below the 5 dB threshold -> yellow.
    QVERIFY2(label->text().contains(QStringLiteral("#e0e040")),
             qPrintable(QStringLiteral("expected yellow #e0e040 marker, got: %1")
                            .arg(label->text())));
}

void TestVfoWidgetSnr::snrHiddenInNonRadeMode() {
    SliceModel slice;
    VfoWidget vfo;

    // Start in USB.  Row label must be hidden because SNR is only
    // meaningful for the RADE neural codec.  updateSnrVisibility ->
    // setRadeActive(false) -> m_snrLabel->hide().
    slice.setDspMode(DSPMode::USB);
    vfo.setSlice(&slice);
    vfo.setMode(DSPMode::USB);

    QLabel* label = vfo.snrLabelForTest();
    QVERIFY(label != nullptr);
    QVERIFY(!label->isVisibleTo(&vfo));

    // Switch the slice to RADE_U: row becomes visible.
    slice.setDspMode(DSPMode::RADE_U);
    vfo.setMode(DSPMode::RADE_U);
    QVERIFY(label->isVisibleTo(&vfo));
}

void TestVfoWidgetSnr::snrVisibleInRadeLower() {
    SliceModel slice;
    VfoWidget vfo;

    // RADE_L (lower sideband) also reveals the SNR row.  Both RADE
    // sidebands share the same SNR semantics; the neural codec
    // produces the same SNR estimate regardless of which sideband
    // it serves.
    slice.setDspMode(DSPMode::RADE_L);
    vfo.setSlice(&slice);
    vfo.setMode(DSPMode::RADE_L);

    QLabel* label = vfo.snrLabelForTest();
    QVERIFY(label != nullptr);
    QVERIFY(label->isVisibleTo(&vfo));
}

// RADE reason (2026-09-30): a RADE slice with no working decoder reads
// "off", with the slice's reason as the row's tooltip (the same reason a
// remote window's mirrored slice carries). The reason clearing puts the
// row back to its sync and SNR text.
void TestVfoWidgetSnr::radeReasonReadsOffWithTheReasonAsItsTooltip() {
    SliceModel slice;
    VfoWidget vfo;
    seedRadeMode(&vfo, &slice);
    QVERIFY(vfo.radeRowToolTipForTest().isEmpty());
    QVERIFY(!vfo.radeRowTextForTest().contains(QStringLiteral("off")));

    const QString reason = QStringLiteral(
        "RADE could not start on slice A: its RADE decoder could not be created.");
    slice.setRadeReason(reason);
    QVERIFY2(vfo.radeRowTextForTest().endsWith(QStringLiteral("</font> off")),
             qPrintable(vfo.radeRowTextForTest()));
    QCOMPARE(vfo.radeRowToolTipForTest(), reason);
    // The row is shown, never hidden, while the reason is set.
    QVERIFY(vfo.snrLabelForTest() && vfo.snrLabelForTest()->isVisibleTo(&vfo));

    slice.setRadeReason(QString());
    QVERIFY2(!vfo.radeRowTextForTest().contains(QStringLiteral("off")),
             qPrintable(vfo.radeRowTextForTest()));
    QVERIFY(vfo.radeRowToolTipForTest().isEmpty());

    // A slice bound with its reason already set shows it at once.
    SliceModel failed;
    failed.setDspMode(DSPMode::RADE_U);
    failed.setRadeReason(reason);
    VfoWidget second;
    seedRadeMode(&second, &failed);
    QVERIFY2(second.radeRowTextForTest().endsWith(QStringLiteral("</font> off")),
             qPrintable(second.radeRowTextForTest()));
    QCOMPARE(second.radeRowToolTipForTest(), reason);
}

// NORA V2, PACE V1 and MONDRIAN: the row starts with the mode's name, then
// the callsign, and another mode's readings are not carried over.
void TestVfoWidgetSnr::theNewModesNameThemselvesUntilACallsign() {
    SliceModel slice;
    VfoWidget vfo;
    seedRadeMode(&vfo, &slice);
    slice.setSnrDb(12.0);
    for (const DSPMode mode : {DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN}) {
        slice.setDspMode(mode);
        vfo.setMode(mode);
        QVERIFY(vfo.snrLabelForTest()->isVisibleTo(&vfo));
        QVERIFY2(vfo.radeRowTextForTest().contains(digitalVoiceDisplayName(mode)),
                 qPrintable(vfo.radeRowTextForTest()));
        QVERIFY(!vfo.radeRowTextForTest().contains(QStringLiteral("dB")));
    }
    vfo.setRadeCallsign(QStringLiteral("A1TEST"));
    slice.setSnrDb(9.0);
    QVERIFY(vfo.radeRowTextForTest().contains(QStringLiteral("A1TEST")));
    QVERIFY(vfo.radeRowTextForTest().contains(QStringLiteral("9dB")));
    QVERIFY(!vfo.radeRowTextForTest().contains(QStringLiteral("MONDRIAN")));
}

void TestVfoWidgetSnr::theNoticeIsTheRowsToolTip() {
    SliceModel slice;
    VfoWidget vfo;
    slice.setDspMode(DSPMode::NORA2);
    vfo.setSlice(&slice);
    vfo.setMode(DSPMode::NORA2);
    const QString notice = QStringLiteral("NORA V2 cannot send your callsign.");
    slice.setDigitalVoiceNotice(notice);
    QCOMPARE(vfo.radeRowToolTipForTest(), notice);
    QVERIFY(!vfo.radeRowTextForTest().contains(QStringLiteral("off")));
    slice.setDigitalVoiceNotice({});
    QVERIFY(vfo.radeRowToolTipForTest().isEmpty());
}

QTEST_MAIN(TestVfoWidgetSnr)
#include "tst_vfo_widget_snr.moc"
