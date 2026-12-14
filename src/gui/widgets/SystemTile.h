// no-port-check: NereusSDR-original. No upstream port. Merges the PA
// telemetry stack with the CPU metric into one two-row tile; see
// docs/architecture/2026-08-02-bottom-banner-and-pan-menu-design.md §4.3.
// Modification history (NereusSDR):
//   2026-12-06: setPaCurrent / clearPaCurrent (home-built sensors, PR 840 by
//               DH1KLM, reworked). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.

// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QWidget>

#include "gui/widgets/CpuRowCycler.h"

namespace NereusSDR {

class MetricLabel;

/// Two-row banner tile: PA telemetry over CPU.
///
/// The PA stack it replaces was already two rows, but the rows were
/// mutually exclusive in practice: volts fills only on MKII-class boards,
/// temperature only on HL2. CPU moves into the row that was always empty,
/// which reclaims roughly 100 px including a separator.
class SystemTile : public QWidget {
    Q_OBJECT

public:
    explicit SystemTile(QWidget* parent = nullptr);

    void setPaVolts(double volts);
    void clearPaVolts();
    void setPaCurrent(double amps);
    void clearPaCurrent();
    void setPaTempCelsius(double celsius);
    void clearPaTemp();
    void setCpuPercent(double percent);
    /// GPU utilization for this process, or a negative value to hide the
    /// reading (non-Windows, or counters unavailable).
    void setGpuPercent(double percent);

    /// "PA" on most boards, "PSU" on the ANAN-G2E supply_volts path.
    void setPaLabel(const QString& label);
    // R-R3-32 (remote-window parity Task 6): where the PA readings come
    // from, shown in the PA row's tooltip ("From the Core" in a remote
    // window; empty for this computer's own radio).
    void setPaSourceNote(const QString& note);
    QString paLabel() const;

    /// Row-one value text, empty when the row is hidden.
    QString paRowText() const;
    /// Row-two value text.
    QString cpuRowText() const;
    QString gpuRowText() const;
    /// Parity ruling C9: row two as a remote window's cycler says it:
    /// its label ("CPU" or "Core"), value, warning colour and tooltip.
    void setCpuRow(const CpuRowCycler::Row& row);
    QString cpuRowLabel() const;
    bool cpuRowWarning() const noexcept { return m_cpuWarning; }
    QString cpuRowToolTip() const;
    QString cpuRowStyleSheet() const;
    /// False when the board publishes neither volts nor temperature.
    bool hasPaRow() const noexcept { return m_hasVolts || m_hasCurrent || m_hasTemp; }

    /// Re-render row one from cached values. Call on a unit toggle.
    void refreshPaRow();

signals:
    /// Emitted on a click while row one is carrying temperature.
    void paTempClicked();

protected:
    void mousePressEvent(QMouseEvent* event) override;

private:
    MetricLabel* m_paRow{nullptr};
    MetricLabel* m_cpuRow{nullptr};
    MetricLabel* m_gpuRow{nullptr};

    bool   m_hasVolts{false};
    bool   m_hasCurrent{false};
    bool   m_hasTemp{false};
    double m_volts{0.0};
    double m_amps{0.0};
    double m_celsius{0.0};
    QString m_paSourceNote;
    bool m_cpuWarning{false};
};

} // namespace NereusSDR
