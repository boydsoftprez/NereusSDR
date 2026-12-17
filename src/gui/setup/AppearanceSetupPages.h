#pragma once

// Independently implemented from Thetis interface: this header declares
// the NereusSDR Setup pages; the Thetis references and their licence are
// in AppearanceSetupPages.cpp.
//
// Modification history (NereusSDR):
//   2026-12-15 - Colors & Theme: Roundtable's new-message color
//                 (m_roundtableAlertColorBtn). Brian Sutton (W4KZO),
//                 AI-assisted via Claude Code / Opus 5.5.
//   2026-11-05 - NEREUS_GUI_EXPORT: this class's signals are used from outside
//                 its DLL. Without the export their addresses were MinGW's
//                 auto-import thunks, which moc's code does not recognize,
//                 so a QSignalSpy or connect on them failed on Windows.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - PR 677 review fix wave (I3): the marker above. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.

#include "gui/SetupPage.h"
#include "gui/NereusGuiExport.h"

class QSlider;
class QComboBox;
class QSpinBox;
class QCheckBox;
class QLabel;
class QPushButton;

namespace NereusSDR {

class ColorSwatchButton;

// ---------------------------------------------------------------------------
// Appearance > Colors & Theme
// ---------------------------------------------------------------------------
class ColorsThemePage : public SetupPage {
    Q_OBJECT
public:
    explicit ColorsThemePage(RadioModel* model, QWidget* parent = nullptr);

    // Test seam: what "Reset all colors to defaults" does once confirmed,
    // without the confirmation box.
    void resetColorsToDefaultsForTest();
    // Transfer the two existing bound picture rows into Display > Spectrum.
    // This page remains their callback owner for the dialog's lifetime.
    QWidget* takePictureColourRows(QWidget* parent);

private:
    void buildUI();

    // Section: Spectrum — functional colour pickers (live, wired to SpectrumWidget).
    ColorSwatchButton* m_traceColorBtn{nullptr};       // → setTraceColor
    ColorSwatchButton* m_traceFillColorBtn{nullptr};   // → setFillColor (the Fill button)
    ColorSwatchButton* m_gridColorBtn{nullptr};        // → setGridColor       (G9)
    ColorSwatchButton* m_gridFineColorBtn{nullptr};    // → setGridFineColor   (G10)
    ColorSwatchButton* m_hGridColorBtn{nullptr};       // → setHGridColor      (G11)
    ColorSwatchButton* m_gridTextColorBtn{nullptr};    // → setGridTextColor   (G12)
    ColorSwatchButton* m_bandEdgeColorBtn{nullptr};    // → setBandEdgeColor   (G6)
    ColorSwatchButton* m_rxZeroLineColorBtn{nullptr};  // → setRxZeroLineColor (G13)
    ColorSwatchButton* m_txZeroLineColorBtn{nullptr};  // → setTxZeroLineColor (G13 TX)
    // Plan 4 D9b — RX + TX passband overlay colour pickers (live).
    ColorSwatchButton* m_rxFilterColorBtn{nullptr};    // → setRxFilterColor
    ColorSwatchButton* m_txFilterColorBtn{nullptr};    // → setTxFilterColor

    // Section: Waterfall
    ColorSwatchButton* m_wfLowColorBtn{nullptr};       // → waterfall low colour (W10)

    // Section: Roundtable
    ColorSwatchButton* m_roundtableAlertColorBtn{nullptr};  // → Roundtable/MessagesAlertColor
};

// ---------------------------------------------------------------------------
// Appearance > Meter Styles
// ---------------------------------------------------------------------------
class NEREUS_GUI_EXPORT MeterStylesPage : public SetupPage {
    Q_OBJECT
public:
    explicit MeterStylesPage(RadioModel* model, QWidget* parent = nullptr);

    // R-R3-21: shows the S-meter's saved face, peak hold and decay again
    // (a right-click change on the S-meter while this page is open).
    void reloadSMeterSettings();

signals:
    // R-R3-21: the S-meter settings its right-click menu holds. The page
    // saves them under the S-meter's own keys; MainWindow applies them to
    // the S-meter on screen (SetupDialog forwards these).
    void sMeterFaceChanged(int faceStyle);           // SMeterWidget::FaceStyle
    void sMeterPeakHoldChanged(bool enabled);
    void sMeterPeakDecayChanged(const QString& rate); // "Fast" / "Medium" / "Slow"

private:
    void buildUI();

    // Section: S-Meter
    QComboBox* m_faceCombo{nullptr};       // SMeterWidget faces
    QCheckBox* m_peakHoldToggle{nullptr};
    QComboBox* m_decayRateCombo{nullptr};  // Fast / Medium / Slow

    // Section: VFO Flag
    QCheckBox* m_smallModeFilterToggle{nullptr};
};

// ---------------------------------------------------------------------------
// Appearance > Skins
// ---------------------------------------------------------------------------
class SkinsPage : public SetupPage {
    Q_OBJECT
public:
    explicit SkinsPage(RadioModel* model, QWidget* parent = nullptr);

private:
    void buildUI();

    // Section: Skins
    QLabel*      m_skinListLabel{nullptr};  // placeholder for future list widget
    QPushButton* m_loadBtn{nullptr};
    QPushButton* m_saveBtn{nullptr};
    QPushButton* m_importBtn{nullptr};
};

// ---------------------------------------------------------------------------
// Appearance > Collapsible Display
// ---------------------------------------------------------------------------
class CollapsibleDisplayPage : public SetupPage {
    Q_OBJECT
public:
    explicit CollapsibleDisplayPage(RadioModel* model, QWidget* parent = nullptr);

private:
    void buildUI();

    // Section: Collapsible
    QSpinBox*  m_widthSpin{nullptr};
    QSpinBox*  m_heightSpin{nullptr};
    QCheckBox* m_enableToggle{nullptr};
};

} // namespace NereusSDR
