// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original desktop logbook window.
#include "LogbookDialog.h"
#include "models/logbook/RemoteLogbookAccess.h"
#include "gui/applets/QsoLogApplet.h"
#include "StyleConstants.h"

#include <QFileDialog>
#include <QFutureWatcher>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPromise>
#include <QPushButton>
#include <QTableWidget>
#include <QThreadPool>
#include <QVBoxLayout>
#include <memory>
#include <utility>

namespace NereusSDR {
namespace {
constexpr int kPageSize = 100;
}

LogbookDialog::LogbookDialog(QWidget* parent, QString path)
    : QDialog(parent), m_path(std::move(path))
{
    setWindowTitle(tr("Logbook"));
    resize(900, 530);
    Style::applyDarkPageStyle(this);
    auto* layout = new QVBoxLayout(this);
    const auto row = [layout] {
        auto* line = new QHBoxLayout;
        layout->addLayout(line);
        return line;
    };
    const auto button = [this](const QString& text) {
        auto* control = new QPushButton(text, this);
        control->setAutoDefault(false);
        return control;
    };

    auto* header = row();
    auto* title = new QLabel(tr("Logbook"), this);
    title->setStyleSheet("font-size: 16px; font-weight: bold;");
    header->addWidget(title);
    m_location = new QLabel(tr("Core logbook"), this);
    m_location->setToolTip(m_path);
    header->addWidget(m_location);
    header->addStretch();
    m_import = button(tr("Import ADIF…"));
    m_export = button(tr("Export ADIF…"));
    m_export->setToolTip(tr("Export all local contacts, including those outside the search results."));
    header->addWidget(m_import);
    header->addWidget(m_export);

    auto* filter = row();
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search callsign"));
    m_search->setClearButtonEnabled(true);
    m_search->setMaximumWidth(280);
    m_count = new QLabel(this);
    filter->addWidget(m_search);
    filter->addStretch();
    filter->addWidget(m_count);

    m_table = new QTableWidget(0, 9, this);
    m_table->setHorizontalHeaderLabels({tr("Date and time (UTC)"), tr("Callsign"), tr("MHz"),
        tr("Band"), tr("Mode"), tr("Sent"), tr("Rcvd"), tr("Name"), tr("Grid")});
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(7, QHeaderView::Stretch);
    m_table->horizontalHeader()->setMinimumSectionSize(54);
    m_table->setStyleSheet(QStringLiteral(
        "QTableWidget { background: %1; alternate-background-color: %2; border: 1px solid %3; }"
        "QHeaderView::section { background: %4; color: %5; padding: 6px; border: none; }"
        "QTableWidget::item { padding: 4px; }"
        "QTableWidget::item:selected { background: %6; color: %5; }")
        .arg(Style::kPanelBg, Style::kAppBg, Style::kBorder, Style::kButtonBg,
             Style::kTextPrimary, Style::kButtonAltHover));
    layout->addWidget(m_table, 1);

    auto* footer = row();
    m_status = new QLabel(this);
    m_status->setTextFormat(Qt::PlainText);
    m_status->setWordWrap(true);
    footer->addWidget(m_status, 1);
    m_previous = button(tr("Previous"));
    m_next = button(tr("Next"));
    m_page = new QLabel(this);
    footer->addWidget(m_previous);
    footer->addWidget(m_page);
    footer->addWidget(m_next);
    if (!m_store.open(m_path)) {
        m_status->setText(tr("Unable to open the logbook. %1").arg(m_store.error()));
        for (QPushButton* control : {m_import, m_export, m_previous, m_next}) { control->setEnabled(false); }
        m_search->setEnabled(false);
        return;
    }
    connect(m_previous, &QPushButton::clicked, this, [this] {
        m_offset -= kPageSize;
        reload();
    });
    connect(m_next, &QPushButton::clicked, this, [this] {
        m_offset += kPageSize;
        reload();
    });
    connect(m_search, &QLineEdit::textChanged, this, [this] {
        m_offset = 0;
        reload();
    });
    connect(m_import, &QPushButton::clicked, this, [this] {
        importFile(QFileDialog::getOpenFileName(this, tr("Import contacts"), {},
                                                tr("ADIF files (*.adi *.adif *.ADI *.ADIF)")));
    });
    connect(m_export, &QPushButton::clicked, this, [this] {
        exportFile(QFileDialog::getSaveFileName(this, tr("Export all contacts"), "logbook.adi",
                                                tr("ADIF files (*.adi *.adif)")));
    });
    reload();
}

void LogbookDialog::setReplication(RemoteLogbookAccess* replica)
{
    if (!replica) {
        m_location->setText(tr("Pair with the Core to sync"));
        return;
    }
    m_location->setText(replica->status().isEmpty() ? tr("Local copy") : replica->status());
    connect(replica, &RemoteLogbookAccess::statusChanged, m_location, &QLabel::setText);
}

void LogbookDialog::reload()
{
    QVector<LogbookStore::Contact> rows;
    int total = 0;
    if (!m_store.page(m_search->text(), m_offset, kPageSize, rows, total)) {
        m_status->setText(m_store.error());
        return;
    }
    m_previous->setEnabled(m_offset > 0);
    m_next->setEnabled(m_offset + kPageSize < total);
    m_page->setText(tr("Page %1 of %2").arg(1 + m_offset / kPageSize).arg(qMax(1, (total + kPageSize - 1) / kPageSize)));
    m_count->setText(total == 1 ? tr("1 contact") : tr("%1 contacts").arg(total));
    m_table->setRowCount(0);
    m_table->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const LogEntry& e = rows[i].entry;
        const QStringList cells{e.timeOn.toUTC().toString("yyyy-MM-dd HH:mm:ss"), e.call,
            e.freqMHz > 0 ? QString::number(e.freqMHz, 'f', 6) : QString(), e.band,
            e.submode.isEmpty() ? e.mode : e.submode, e.rstSent, e.rstRcvd, e.name, e.gridSquare};
        for (int j = 0; j < cells.size(); ++j) {
            auto* cell = new QTableWidgetItem(cells[j]);
            if (j == 1) { cell->setForeground(QColor(Style::kAccent)); }
            m_table->setItem(i, j, cell);
        }
    }
    m_table->scrollToTop();
}

void LogbookDialog::importFile(const QString& file)
{
    transfer(file, true);
}

void LogbookDialog::exportFile(const QString& file)
{
    transfer(file, false);
}

void LogbookDialog::setHistoryTarget(QsoLogApplet* applet)
{
    m_historyTarget = applet;
}

void LogbookDialog::transfer(const QString& file, bool importing)
{
    if (file.isEmpty() || m_busy) { return; }
    m_busy = true;
    m_import->setEnabled(false);
    m_export->setEnabled(false);
    m_status->setText(importing ? tr("Importing contacts…") : tr("Exporting all contacts…"));
    auto* watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, importing] {
        m_busy = false;
        m_import->setEnabled(true);
        m_export->setEnabled(true);
        m_status->setText(watcher->result());
        watcher->deleteLater();
        if (importing) {
            m_offset = 0;
            if (m_search->text().isEmpty()) { reload(); }
            else { m_search->clear(); }
        }
    });
    // The worker owns its SQLite connection and no widgets. Closing the
    // dialog drops only the notification, never a transaction in progress.
    auto promise = std::make_shared<QPromise<QString>>();
    promise->start();
    watcher->setFuture(promise->future());
    // Keep the refresh alive even when the operator closes the browser during import.
    if (importing && m_historyTarget) {
        auto* refresh = new QFutureWatcher<QString>(m_historyTarget);
        connect(refresh, &QFutureWatcher<QString>::finished, m_historyTarget, &QsoLogApplet::contactSaved);
        connect(refresh, &QFutureWatcher<QString>::finished, refresh, &QObject::deleteLater);
        refresh->setFuture(promise->future());
    }
    QThreadPool::globalInstance()->start([promise, path = m_path, file, importing] {
        LogbookStore store;
        QString result;
        if (!store.open(path)) {
            result = store.error();
        } else if (importing) {
            LogbookStore::ImportResult count;
            if (store.importAdif(file, count)) {
                result = tr("Imported %1. Skipped %2 identical records.").arg(count.inserted).arg(count.duplicates);
                if (count.similar) { result += tr(" Kept %1 possible duplicates.").arg(count.similar); }
            } else {
                result = tr("Import failed. %1").arg(store.error());
            }
        } else {
            if (!store.exportAdif(file)) {
                result = tr("Export failed. %1").arg(store.error());
            } else if (store.damaged()) {
                result = tr("Exported the contacts that could be read to %1. The logbook file is damaged.").arg(file);
            } else {
                result = tr("Exported all contacts to %1").arg(file);
            }
        }
        promise->addResult(result);
        promise->finish();
    });
}

} // namespace NereusSDR
