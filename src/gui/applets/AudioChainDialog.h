// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
//
// Audio Chain inspector: the receive or transmit audio stages in signal
// order, with a live meter at each observable stage and the stage's current
// setting. Meters are read-only; the RX Placement group is the one place the
// chain order is chosen (RX EQ pre/post-AGC and the active NR position), and
// those changes are applied on unkey so they cannot click mid-signal.
#pragma once

#include <QDialog>
#include <QString>
#include <QVector>

class QLabel;
class QProgressBar;
class QTimer;
class QVBoxLayout;
class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QGroupBox;
class QPushButton;
class QSpinBox;

namespace NereusSDR {

class RadioModel;

class AudioChainDialog : public QDialog {
    Q_OBJECT
public:
    enum class Path { Rx, Tx };

    static AudioChainDialog* instance(RadioModel* model, Path path,
                                      QWidget* parent = nullptr);
    ~AudioChainDialog() override;

public slots:
    void refresh();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    struct Row {
        QLabel* detail = nullptr;
        QProgressBar* meter = nullptr;
        QLabel* reading = nullptr;
    };

    // 2026.11.29: one row of the per-stage guard grid. `key` names the
    // AppSettings stage ("eq", "cfc", "comp", "alc", "leveler").
    struct StageGuardRow {
        QString key;
        QCheckBox* enabled = nullptr;
        QDoubleSpinBox* ceiling = nullptr;
        QLabel* meter = nullptr;
        QLabel* trim = nullptr;
        QLabel* state = nullptr;
        QPushButton* test = nullptr;
    };

    AudioChainDialog(RadioModel* model, Path path, QWidget* parent);
    void addRow(const QString& name, const QString& detail);
    void setRow(int index, bool present, double db, const QString& detail);
    static int meterPercent(double db);
    void buildPowerHoldGroup(QVBoxLayout* outer);
    void refreshPowerHoldGroup();
    void buildStageGuardGroup(QVBoxLayout* outer);
    void refreshStageGuardGroup();

    RadioModel* m_model = nullptr;
    Path m_path = Path::Rx;
    QTimer* m_timer = nullptr;
    QVBoxLayout* m_rowsLayout = nullptr;
    QVector<Row> m_rows;
    QLabel* m_note = nullptr;
    QComboBox* m_rxEqPlacement = nullptr;
    QComboBox* m_nrPlacement = nullptr;
    QLabel* m_rxEqPlacementNote = nullptr;
    QCheckBox* m_driveGuard = nullptr;
    QCheckBox* m_rxGuard = nullptr;
    QComboBox* m_txGuardAttack = nullptr;
    QComboBox* m_txGuardRelease = nullptr;
    QComboBox* m_rxGuardAttack = nullptr;
    QComboBox* m_rxGuardRelease = nullptr;
    QGroupBox* m_stageGuardGroup = nullptr;
    QVector<StageGuardRow> m_stageGuardRows;
    QCheckBox* m_powerHold = nullptr;
    QComboBox* m_powerHoldSensor = nullptr;
    QDoubleSpinBox* m_powerHoldMax = nullptr;
    QSpinBox* m_powerHoldStepMs = nullptr;
    QDoubleSpinBox* m_powerHoldStepDb = nullptr;
    QCheckBox* m_powerHoldTrace = nullptr;
    QLabel* m_powerHoldTarget = nullptr;
    QLabel* m_powerHoldMeasured = nullptr;
    QLabel* m_powerHoldTrim = nullptr;
    QLabel* m_powerHoldState = nullptr;
};

} // namespace NereusSDR
