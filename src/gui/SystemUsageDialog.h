// no-port-check: NereusSDR-original. Per-process CPU and GPU usage window.
// Modification history (NereusSDR):
//   2026-11-29 - Written: a reference window listing the processes using this
//                 computer's CPU and GPU, opened from General Options.
//                 Windows GPU Engine counters (Task Manager's source) and
//                 GetProcessTimes/GetProcessTimes deltas. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
#pragma once

#include "gui/NereusGuiExport.h"

#include <QDialog>
#include <QHash>

class QLabel;
class QTableWidget;
class QTimer;

namespace NereusSDR {

/// Lists the processes using the CPU and the GPU, refreshed once a second.
///
/// CPU is the process's share of all cores (Task Manager's scale). GPU is the
/// busiest engine that process uses, from the Windows GPU Engine counters;
/// engines run in parallel, so the busiest one is the process's GPU figure.
class NEREUS_GUI_EXPORT SystemUsageDialog : public QDialog {
    Q_OBJECT

public:
    explicit SystemUsageDialog(QWidget* parent = nullptr);

private:
    void refresh();

    QLabel*       m_note{nullptr};
    QTableWidget* m_table{nullptr};
    QTimer*       m_timer{nullptr};
    qint64        m_prevWallMs{0};
    QHash<quint32, quint64> m_prevCpuTicks;   // PID -> kernel + user, 100 ns
};

} // namespace NereusSDR
