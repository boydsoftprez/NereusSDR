#pragma once

// =================================================================
// src/gui/setup/hardware/TransvertersTab.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. Setup > Hardware Config > Transverters:
// the list of the radio's transverters and the editor for the selected one.
//
// The table (TransverterTable) refuses a transverter with an empty range, so
// the tab keeps what was typed until it is complete and says what is
// missing. Drive, power and output pins belong to the transverter's band and
// are the same values PA Gain, the RF Power slider and OC Outputs show.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-24 - NEREUS_GUI_EXPORT: its test connects ocOutputsRequested from
//                outside the GUI DLL. J.J. Boyd (KG4VCF), AI-assisted via
//                Claude Code.
//   2026-12-23 - The warning about a Hermes Lite 2's key jack. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Works in a remote window (TransverterFacade). J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): original implementation, in
//                place of the XVTR tab. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
// =================================================================

#include "gui/NereusGuiExport.h"
#include "models/TransverterTable.h"

#include <QList>
#include <QString>
#include <QWidget>

#include <array>
#include <functional>
#include <optional>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QTableWidget;

namespace NereusSDR {

class PaProfile;
class RadioModel;
class TransverterFacade;

class NEREUS_GUI_EXPORT TransvertersTab : public QWidget {
    Q_OBJECT

public:
    explicit TransvertersTab(RadioModel* model, QWidget* parent = nullptr);

    /// The slot the editor shows, -1 with no transverter.
    int selectedSlot() const { return m_slot; }
    void selectSlot(int slot);

    /// A remote window whose Core does not take transmit settings from it:
    /// what transmits is closed with `reason`. Empty opens it.
    void setTransmitNotOffered(const QString& reason);

signals:
    /// "Open OC Outputs" was clicked.
    void ocOutputsRequested();

protected:
    /// The wheel over a number box scrolls the page unless the box has the
    /// keyboard focus.
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    static constexpr int kPinCount = 7;
    static constexpr int kDriveSteps = 9;

    void buildList();
    QGroupBox* buildFrequencies();
    QGroupBox* buildReceive();
    QGroupBox* buildTransmit();
    QGroupBox* buildPins();
    void followModel();

    /// The transverter the editor shows: what was typed while the table does
    /// not have it yet, else the table's.
    Transverter shown(int slot) const;
    /// Changes the selected transverter, and gives it to the table once it
    /// is complete.
    void edit(const std::function<void(Transverter&)>& change);
    void setEnabledInTable(int slot, bool on);
    void editDrive(const std::function<void(PaProfile&)>& change, int adjustStep);

    void refresh();
    void refreshList();
    void refreshFrequencies(const Transverter& transverter);
    void refreshReceive(const Transverter& transverter);
    void refreshTransmit(const Transverter& transverter);
    void refreshPins();
    void refreshAvailability(const Transverter& transverter);

    bool ifTunable(const Transverter& transverter) const;
    /// "IF 28.000 to 30.000 MHz, on the 10m row. The radio can tune it.", or
    /// what is missing.
    QString ifText(const Transverter& transverter) const;
    /// Which transverter a typed frequency picks, empty with no overlap.
    QString overlapText(const Transverter& transverter) const;
    QString landingText(const Transverter& transverter) const;
    QString transmitText(TransmitThrough through) const;
    /// What this radio calls its OC Outputs tab.
    QString pinsTabName() const;
    QString noRadioReason() const;
    QString driveLockReason() const;

    RadioModel* m_model{nullptr};
    TransverterTable* m_table{nullptr};
    TransverterFacade* m_facade{nullptr};
    bool m_addAsked{false};  ///< The Core is adding one for this window.
    QString m_transmitNotOffered;
    int m_slot{-1};
    bool m_refreshing{false};
    /// What was typed for a transverter the table refuses so far.
    std::array<std::optional<Transverter>, kTransverterCount> m_typed{};

    QTableWidget* m_list{nullptr};
    QList<int> m_listSlots;  ///< The slot of each row.
    QList<QCheckBox*> m_enabledBoxes;
    QPushButton* m_add{nullptr};
    QPushButton* m_remove{nullptr};
    QLabel* m_count{nullptr};
    QCheckBox* m_tunePower{nullptr};

    QWidget* m_editor{nullptr};
    QLineEdit* m_name{nullptr};
    QDoubleSpinBox* m_begin{nullptr};
    QDoubleSpinBox* m_end{nullptr};
    QDoubleSpinBox* m_lo{nullptr};
    QDoubleSpinBox* m_loError{nullptr};
    QLabel* m_ifLine{nullptr};
    QLabel* m_overlapLine{nullptr};

    QComboBox* m_input{nullptr};
    QLabel* m_landing{nullptr};
    QDoubleSpinBox* m_rxGain{nullptr};
    QLabel* m_rxGainHelp{nullptr};

    QButtonGroup* m_throughGroup{nullptr};
    std::array<QRadioButton*, 3> m_through{};
    QDoubleSpinBox* m_driveGain{nullptr};
    QSpinBox* m_power{nullptr};
    std::array<QDoubleSpinBox*, kDriveSteps> m_driveAdjust{};
    QList<QWidget*> m_driveWidgets;  ///< Drive gain and adjust, with labels.
    QList<QWidget*> m_powerWidgets;

    QGroupBox* m_pinsGroup{nullptr};
    std::array<QCheckBox*, kPinCount> m_rxPins{};
    std::array<QCheckBox*, kPinCount> m_txPins{};
    QLabel* m_txPinsLabel{nullptr};
    QLabel* m_pinsHelp{nullptr};
    QLabel* m_keyWarning{nullptr};
    QPushButton* m_openOcOutputs{nullptr};
};

} // namespace NereusSDR
