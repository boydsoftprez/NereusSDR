// =================================================================
// src/gui/plugins/PluginChooserDialog.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PluginChooserDialog.h.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 8). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "gui/plugins/PluginChooserDialog.h"

#ifdef HAVE_PLUGIN_HOST
#include "core/plugins/PluginHost.h"
#endif

#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace NereusSDR {

namespace {
// One scan per run of the app happens on the first opening; later
// openings use what it found (Rescan is on Setup's NR/ANF page).
bool g_scannedThisRun = false;
}

PluginChooserDialog::PluginChooserDialog(const QString& sliceName, PluginCatalog* catalog,
                                         QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Choose a plugin for %1").arg(sliceName));
    setMinimumSize(420, 360);
#ifdef HAVE_PLUGIN_HOST
    m_catalog = catalog != nullptr ? catalog : &PluginCatalog::instance();
#else
    Q_UNUSED(catalog);
#endif

    auto* layout = new QVBoxLayout(this);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search by name or maker"));
    m_search->setClearButtonEnabled(true);
    layout->addWidget(m_search);

    m_list = new QListWidget(this);
    layout->addWidget(m_list, 1);

    m_detail = new QLabel(this);
    m_detail->setWordWrap(true);
    layout->addWidget(m_detail);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
    m_choose = buttons->addButton(tr("Choose"), QDialogButtonBox::AcceptRole);
    m_choose->setEnabled(false);
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        const int row = m_list->currentRow();
        QListWidgetItem* item = m_list->currentItem();
        if (row < 0 || item == nullptr) {
            return;
        }
        const int index = item->data(Qt::UserRole).toInt();
        if (index >= 0 && index < m_plugins.size()) {
            m_chosen = m_plugins.at(index);
            accept();
        }
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this, buttons]() {
        emit buttons->accepted();
    });
    connect(m_list, &QListWidget::currentRowChanged, this, [this](int row) {
        m_choose->setEnabled(row >= 0);
        QListWidgetItem* item = m_list->currentItem();
        if (item == nullptr) {
            m_detail->clear();
            return;
        }
        const PluginDescriptor& d = m_plugins.at(item->data(Qt::UserRole).toInt());
        m_detail->setText(tr("From %1").arg(d.path));
    });
    connect(m_search, &QLineEdit::textChanged, this, [this]() { refill(); });

#ifdef HAVE_PLUGIN_HOST
    connect(m_catalog, &PluginCatalog::scanFinished, this, [this]() {
        refill();
        updateStatus();
    });
    refill();
    if (!g_scannedThisRun && !m_catalog->isScanning()) {
        g_scannedThisRun = true;
        m_catalog->startScan();
    }
#endif
    updateStatus();
}

void PluginChooserDialog::refill()
{
#ifdef HAVE_PLUGIN_HOST
    m_plugins = m_catalog->plugins();
#endif
    const QString filter = m_search->text().trimmed();
    m_list->clear();
    for (int i = 0; i < m_plugins.size(); ++i) {
        const PluginDescriptor& d = m_plugins.at(i);
        if (!filter.isEmpty() && !d.name.contains(filter, Qt::CaseInsensitive)
            && !d.vendor.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        auto* item = new QListWidgetItem(
            d.vendor.isEmpty() ? d.name : tr("%1 (%2)").arg(d.name, d.vendor), m_list);
        item->setData(Qt::UserRole, i);
    }
    m_choose->setEnabled(false);
}

void PluginChooserDialog::updateStatus()
{
#ifdef HAVE_PLUGIN_HOST
    if (m_catalog->isScanning()) {
        m_status->setText(tr("Looking for plugins..."));
        return;
    }
    QStringList lines;
    if (m_plugins.isEmpty()) {
        lines << tr("No plugins found. Install one in the standard plugin folders, or set "
                    "a plugin folder in Setup, NR/ANF, Plugins.");
    }
    const auto failures = m_catalog->failures();
    if (!failures.isEmpty()) {
        lines << tr("%n plugin(s) could not be read; Setup, NR/ANF, Plugins lists them.", "",
                    static_cast<int>(failures.size()));
    }
    m_status->setText(lines.join(QLatin1Char('\n')));
#else
    m_status->setText(tr("Plugins are not part of this build."));
#endif
}

} // namespace NereusSDR
