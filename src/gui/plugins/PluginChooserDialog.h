// =================================================================
// src/gui/plugins/PluginChooserDialog.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. Chooses a receive plugin: the plugins
// this computer has, by name and maker, with a search box. The scan runs
// the first time the chooser opens in a run of the app (design V9);
// what the last scan found shows at once meanwhile. Plain words only:
// "plugin", never the format's trademark (design 4.9).
//
// Plan Task 8.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 8). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-21 - Receive plugins phase 2: reads a PluginListSource.
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#pragma once

#include "core/plugins/PluginListSource.h"

#include <QDialog>
#include <QPointer>
#include <QVector>

#include <optional>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace NereusSDR {

class PluginChooserDialog : public QDialog {
    Q_OBJECT

public:
    // list: RxPluginController::pluginList(), this computer's or the Core's.
    explicit PluginChooserDialog(const QString& sliceName, PluginListSource* list,
                                 QWidget* parent = nullptr);

    // The plugin chosen when the dialog was accepted.
    std::optional<PluginDescriptor> chosen() const { return m_chosen; }

    // Tests.
    QListWidget* listForTest() const { return m_list; }
    QLineEdit* searchForTest() const { return m_search; }

private:
    void refill();
    void updateStatus();

    QPointer<PluginListSource> m_catalog;
    QLineEdit* m_search{nullptr};
    QListWidget* m_list{nullptr};
    QLabel* m_status{nullptr};
    QLabel* m_detail{nullptr};
    QPushButton* m_choose{nullptr};
    QVector<PluginDescriptor> m_plugins;
    std::optional<PluginDescriptor> m_chosen;
};

} // namespace NereusSDR
