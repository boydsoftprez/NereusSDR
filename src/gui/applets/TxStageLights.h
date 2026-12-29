// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/applets/TxStageLights.h  (NereusSDR)
// =================================================================
// The audio stage lights on the transmit panel: LEV, EQ, CFC, COMP and ALC,
// each a name over a small level bar, read from AudioTools' transmit
// readings as the Audio Chain window reads them. Display only.
//
// Modification history (NereusSDR):
//   2026-12-25 - Written. The idea is Joe Torrey's (WD5Y); the look is the
//                 maintainer's approved mockup. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
// =================================================================
#pragma once

#include "gui/NereusGuiExport.h"

#include <QElapsedTimer>
#include <QString>
#include <QTimer>
#include <QWidget>

#include <array>

namespace NereusSDR {

class AudioTools;
class RadioModel;
class TxStageLight;

class NEREUS_GUI_EXPORT TxStageLights : public QWidget {
    Q_OBJECT
public:
    // Off: the stage is bypassed. Idle: no fresh reading. Level: working.
    // Over: at or above 0 dBFS, what the Audio Chain window calls OVER.
    enum class State { Off, Idle, Level, Over };
    static constexpr int kStages = 5;   // LEV, EQ, CFC, COMP, ALC

    explicit TxStageLights(RadioModel* model, QWidget* parent = nullptr);

    // An older Core sends no readings: the lights stay, all idle, and their
    // tooltips say why. Empty when they work.
    void setUnavailableReason(const QString& reason);

    State stateForTest(int stage) const;
    QString textForTest(int stage) const;
    bool pollingForTest() const { return m_timer.isActive(); }

signals:
    // A light was clicked: open the Audio Chain window.
    void clicked();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void poll();
    void clearLevels();
    void refresh();

    RadioModel* m_model;
    AudioTools* m_tools;
    std::array<TxStageLight*, kStages> m_lights{};
    // The last reading of each stage in dBFS, not a number for none.
    std::array<double, kStages> m_db{};
    QString m_unavailable;
    QElapsedTimer m_fresh;
    QTimer m_timer;
};

} // namespace NereusSDR
