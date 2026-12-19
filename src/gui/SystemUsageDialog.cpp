// no-port-check: NereusSDR-original. Per-process CPU and GPU usage window.
// See SystemUsageDialog.h.
#include "gui/SystemUsageDialog.h"

#include <QDateTime>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <tlhelp32.h>
#endif

namespace NereusSDR {

#ifdef Q_OS_WIN
namespace {

quint64 fileTimeTicks(const FILETIME& ft)
{
    ULARGE_INTEGER value{};
    value.LowPart  = ft.dwLowDateTime;
    value.HighPart = ft.dwHighDateTime;
    return static_cast<quint64>(value.QuadPart);
}

} // namespace
#endif

SystemUsageDialog::SystemUsageDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("System usage"));
    resize(560, 440);

    auto* layout = new QVBoxLayout(this);

    m_note = new QLabel(this);
    m_note->setWordWrap(true);
    layout->addWidget(m_note);

    m_table = new QTableWidget(0, 4, this);
    m_table->setHorizontalHeaderLabels({tr("Process"), tr("PID"),
                                        tr("CPU %"), tr("GPU %")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int column = 1; column < 4; ++column) {
        m_table->horizontalHeader()->setSectionResizeMode(
            column, QHeaderView::ResizeToContents);
    }
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    layout->addWidget(m_table, 1);

    auto* buttons = new QHBoxLayout;
    auto* refreshButton = new QPushButton(tr("Refresh"), this);
    auto* closeButton = new QPushButton(tr("Close"), this);
    connect(refreshButton, &QPushButton::clicked, this, &SystemUsageDialog::refresh);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::close);
    buttons->addStretch();
    buttons->addWidget(refreshButton);
    buttons->addWidget(closeButton);
    layout->addLayout(buttons);

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &SystemUsageDialog::refresh);
    m_timer->start(1000);

    refresh();
}

void SystemUsageDialog::refresh()
{
#ifndef Q_OS_WIN
    m_note->setText(tr("Per-process CPU and GPU usage is available on Windows."));
    m_table->setRowCount(0);
    return;
#else
    struct Row {
        QString name;
        quint32 pid{0};
        double  cpu{0.0};
        double  gpu{0.0};
    };
    std::vector<Row> rows;

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const double wallSec = m_prevWallMs > 0
        ? static_cast<double>(nowMs - m_prevWallMs) / 1000.0 : 0.0;
    m_prevWallMs = nowMs;
    const int cores = std::max(1, QThread::idealThreadCount());

    // GPU: the busiest engine this process uses, from the GPU Engine counters.
    QHash<quint32, double> gpuByPid;
    static PDH_HQUERY query = nullptr;
    static PDH_HCOUNTER counter = nullptr;
    static bool gpuUnavailable = false;
    static bool gpuPrimed = false;
    if (!gpuUnavailable) {
        if (query == nullptr) {
            if (PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS) {
                gpuUnavailable = true;
            } else if (PdhAddEnglishCounterW(
                           query, L"\\GPU Engine(*)\\Utilization Percentage",
                           0, &counter) != ERROR_SUCCESS) {
                PdhCloseQuery(query);
                query = nullptr;
                gpuUnavailable = true;
            }
        }
        if (!gpuUnavailable && PdhCollectQueryData(query) == ERROR_SUCCESS) {
            if (!gpuPrimed) {
                gpuPrimed = true;   // the first collection only sets the baseline
            } else {
                DWORD bytes = 0;
                DWORD count = 0;
                PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE,
                                             &bytes, &count, nullptr);
                if (bytes > 0 && count > 0) {
                    std::vector<BYTE> buffer(bytes);
                    auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(
                        buffer.data());
                    if (PdhGetFormattedCounterArrayW(
                            counter, PDH_FMT_DOUBLE, &bytes, &count, items)
                        == ERROR_SUCCESS) {
                        for (DWORD i = 0; i < count; ++i) {
                            const QString instance = items[i].szName
                                ? QString::fromWCharArray(items[i].szName) : QString();
                            const int pidAt = instance.indexOf(QStringLiteral("pid_"));
                            if (pidAt < 0) { continue; }
                            const int pidEnd = instance.indexOf(QLatin1Char('_'), pidAt + 4);
                            bool ok = false;
                            const uint pid = instance
                                .mid(pidAt + 4, (pidEnd < 0 ? instance.size() : pidEnd)
                                                    - (pidAt + 4))
                                .toUInt(&ok);
                            if (!ok || pid == 0) { continue; }
                            const PDH_FMT_COUNTERVALUE& value = items[i].FmtValue;
                            if (value.CStatus != PDH_CSTATUS_VALID_DATA
                                && value.CStatus != PDH_CSTATUS_NEW_DATA) {
                                continue;
                            }
                            gpuByPid[pid] = std::max(gpuByPid.value(pid, 0.0),
                                                     value.doubleValue);
                        }
                    }
                }
            }
        }
    }

    // CPU: each process's share of all cores over the sample interval, plus
    // the process names. Protected processes are listed without a CPU figure.
    QHash<quint32, quint64> nextCpuTicks;
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);
        if (Process32FirstW(snapshot, &entry)) {
            do {
                const quint32 pid = entry.th32ProcessID;
                if (pid == 0 || pid == 4) { continue; }

                quint64 ticks = 0;
                if (HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                                 FALSE, pid)) {
                    FILETIME created{}, exited{}, kernel{}, user{};
                    if (GetProcessTimes(process, &created, &exited, &kernel, &user)) {
                        ticks = fileTimeTicks(kernel) + fileTimeTicks(user);
                    }
                    CloseHandle(process);
                }

                double cpu = 0.0;
                if (wallSec > 0.0 && ticks > 0) {
                    const auto previous = m_prevCpuTicks.constFind(pid);
                    if (previous != m_prevCpuTicks.constEnd() && ticks >= *previous) {
                        const double deltaSec =
                            static_cast<double>(ticks - *previous) / 1.0e7;
                        cpu = 100.0 * deltaSec / (wallSec * cores);
                    }
                }
                if (ticks > 0) {
                    nextCpuTicks.insert(pid, ticks);
                }

                const double gpu = gpuByPid.value(pid, 0.0);
                // This application is listed even at rest, so the window
                // always has a reference row for NereusSDR itself.
                if (cpu > 0.05 || gpu > 0.05 || pid == GetCurrentProcessId()) {
                    rows.push_back({QString::fromWCharArray(entry.szExeFile),
                                    pid, cpu, gpu});
                }
            } while (Process32NextW(snapshot, &entry));
        }
        CloseHandle(snapshot);
    }
    m_prevCpuTicks = nextCpuTicks;

    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        return (a.cpu + a.gpu) > (b.cpu + b.gpu);
    });
    constexpr std::size_t kMaxRows = 80;
    if (rows.size() > kMaxRows) {
        rows.resize(kMaxRows);
    }

    m_table->setUpdatesEnabled(false);
    m_table->setRowCount(static_cast<int>(rows.size()));
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const Row& row = rows[static_cast<std::size_t>(i)];
        const auto setCell = [this, i](int column, const QString& text) {
            auto* item = m_table->item(i, column);
            if (item == nullptr) {
                item = new QTableWidgetItem;
                m_table->setItem(i, column, item);
            }
            item->setText(text);
        };
        setCell(0, row.name);
        setCell(1, QString::number(row.pid));
        setCell(2, QString::asprintf("%.1f", row.cpu));
        setCell(3, QString::asprintf("%.1f", row.gpu));
    }
    m_table->setUpdatesEnabled(true);

    m_note->setText(gpuUnavailable
        ? tr("GPU counters are not available; CPU is each process's share "
             "of all cores.")
        : tr("CPU is each process's share of all cores; GPU is its busiest "
             "engine."));
#endif
}

} // namespace NereusSDR
