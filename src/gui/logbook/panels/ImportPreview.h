// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original import of contacts from a file.
#pragma once

#include "core/logbook/LogFiles.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogChanger.h"

#include <QDialog>
#include <QPointer>
#include <QUuid>
#include <QVector>

#include <atomic>
#include <memory>

class QCheckBox;
class QLabel;
class QPushButton;
class QTreeWidget;

namespace NereusSDR {

class LogbookAccess;

// Shows what a file would add before anything is added. Nothing goes to a
// logging service until the operator chooses that.
class NEREUS_GUI_EXPORT ImportPreview final : public QDialog {
    Q_OBJECT
public:
    enum class Step { Reading, Plan, Adding, Done, Problem };

    ImportPreview(LogbookAccess* logbook, QWidget* parent);
    ~ImportPreview() override;

    void start(const QString& path);
    Step step() const { return m_step; }
    const ImportPlan& plan() const { return m_plan; }
    void add();            // What the plan says.
    void sendToServices(); // What was added.

    void done(int result) override;

signals:
    // Once, as the window closes: what was added, in words, and the group for Undo.
    void added(const QString& words, const QUuid& group);

private:
    void show(Step step, const QString& words);
    void showPlan();
    void showSend();
    void nameServices();
    qsizetype wanted() const;

    const QPointer<LogbookAccess> m_logbook;
    LogChanger* m_changer;
    std::shared_ptr<std::atomic<bool>> m_dropped; // Set when nobody waits for the plan any more.
    Step m_step{Step::Reading};
    QString m_file;
    ImportPlan m_plan;
    QVector<QUuid> m_added;
    QUuid m_group;
    QString m_told;
    bool m_sent{false};
    bool m_sending{false};
    bool m_naming{false};
    std::optional<QStringList> m_on; // The services that are turned on, once the Core has said.

    QLabel* m_title;
    QLabel* m_words;
    QLabel* m_counts;
    QTreeWidget* m_items;
    QCheckBox* m_similar;
    QWidget* m_room;
    QLabel* m_services;
    QPushButton* m_add;
    QPushButton* m_send;
    QPushButton* m_undo;
    QPushButton* m_close;
};

} // namespace NereusSDR
