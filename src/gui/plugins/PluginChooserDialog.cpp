// =================================================================
// src/gui/plugins/PluginChooserDialog.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PluginChooserDialog.h.
//
// Modification history (NereusSDR):
//   2026-12-27 - A long name ends in dots, whole in its tooltip; one plugin
//                 or several that could not be read. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-27 - Names a plugin folder that does not exist. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-23 - Says when an older app may lose its connection. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 8). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-21 - Receive plugins phase 2: reads a PluginListSource, here or the Core's.
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#include "gui/plugins/PluginChooserDialog.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

namespace NereusSDR {

namespace {

// A row asks for no width, so the list makes it as wide as itself and the
// name ends in dots there.
class ListWideRows final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        return {1, QStyledItemDelegate::sizeHint(option, index).height()};
    }
};

} // namespace

PluginChooserDialog::PluginChooserDialog(const QString& sliceName, PluginListSource* list,
                                         QWidget* parent)
    : QDialog(parent), m_catalog(list)
{
    setWindowTitle(tr("Choose a plugin for %1").arg(sliceName));
    setMinimumSize(420, 360);

    auto* layout = new QVBoxLayout(this);
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search by name or maker"));
    m_search->setClearButtonEnabled(true);
    layout->addWidget(m_search);

    m_list = new QListWidget(this);
    m_list->setItemDelegate(new ListWideRows(m_list));
    m_list->setTextElideMode(Qt::ElideRight);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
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
        m_detail->setText(d.path.isEmpty() ? tr("On the computer running the Core")
                                           : tr("From %1").arg(d.path));
    });
    connect(m_search, &QLineEdit::textChanged, this, [this]() { refill(); });

    if (m_catalog) {
        connect(m_catalog, &PluginListSource::scanStarted, this, [this]() { updateStatus(); });
        connect(m_catalog, &PluginListSource::scanFinished, this, [this]() {
            refill();
            updateStatus();
        });
        refill();
        // One scan happens on the first opening in a run; later openings use
        // what it found (Rescan is on Setup's NR/ANF page).
        if (!m_catalog->scannedForChooser() && !m_catalog->isScanning()) {
            m_catalog->setScannedForChooser(true);
            m_catalog->startScan();
        }
    }
    updateStatus();
}

void PluginChooserDialog::refill()
{
    m_plugins = m_catalog ? m_catalog->plugins() : QVector<PluginDescriptor>();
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
        // The maker's own words, never read as formatted text.
        item->setToolTip(QStringLiteral("<qt>%1</qt>").arg(item->text().toHtmlEscaped()));
    }
    m_choose->setEnabled(false);
}

void PluginChooserDialog::updateStatus()
{
    if (!m_catalog) {
        m_status->setText(tr("Plugins are not part of this build."));
        return;
    }
    if (m_catalog->isScanning()) {
        m_status->setText(tr("Looking for plugins..."));
        return;
    }
    QStringList lines;
    if (m_catalog->olderAppConnected()) {
        lines << tr("A phone or computer with an older version of NereusSDR is connected. "
                    "It may lose its connection while a plugin starts.");
    }
    if (const QString missing = m_catalog->missingFolder(); !missing.isEmpty()) {
        lines << tr("The plugin folder %1 does not exist.").arg(QDir::toNativeSeparators(missing));
    }
    if (m_plugins.isEmpty()) {
        lines << tr("No plugins found. Install one in the standard plugin folders, or set "
                    "a plugin folder in Setup, NR/ANF, Plugins.");
    }
    const auto failures = m_catalog->failures();
    if (!failures.isEmpty()) {
        lines << (failures.size() == 1
                      ? tr("1 plugin could not be read; Setup, NR/ANF, Plugins lists it.")
                      : tr("%1 plugins could not be read; Setup, NR/ANF, Plugins lists them.").arg(failures.size()));
    }
    m_status->setText(lines.join(QLatin1Char('\n')));
}

} // namespace NereusSDR
