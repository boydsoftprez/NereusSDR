// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original desktop browser for the local SQLite logbook.
#pragma once

#include "core/LogbookStore.h"
#include <QDialog>
#include <QPointer>

class QLineEdit;
class QTableWidget;
class QLabel;
class QPushButton;

namespace NereusSDR {

class QsoLogApplet;
class RemoteLogbookAccess;

class LogbookDialog final : public QDialog {
    Q_OBJECT
public:
    explicit LogbookDialog(QWidget* parent = nullptr, QString path = LogbookStore::defaultPath());
    void importFile(const QString& file);
    void exportFile(const QString& file);

    void reload();
    void setReplication(RemoteLogbookAccess* replica);
    void setHistoryTarget(QsoLogApplet* applet);

private:
    void transfer(const QString& file, bool importing);

    QPointer<QsoLogApplet> m_historyTarget;
    const QString m_path;
    LogbookStore m_store;
    QLineEdit* m_search;
    QTableWidget* m_table;
    QLabel* m_location;
    QLabel* m_count;
    QLabel* m_status;
    QLabel* m_page;
    QPushButton* m_import;
    QPushButton* m_export;
    QPushButton* m_previous;
    QPushButton* m_next;
    int m_offset = 0;
    bool m_busy = false;
};

} // namespace NereusSDR
