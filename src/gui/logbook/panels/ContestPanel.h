// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook panels.
#pragma once
#include "core/logbook/Contests.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QDialog>
#include <QHash>

class QBoxLayout;
class QComboBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QPushButton;

namespace NereusSDR {

class ContestInProgress;

// Starts and ends a contest, and keeps the score of the one that runs.
class NEREUS_GUI_EXPORT ContestPanel final : public LogbookPanel {
    Q_OBJECT
public:
    ContestPanel(ContestInProgress* contest, QWidget* parent);
    QString id() const override { return QStringLiteral("contest"); }
    QString title() const override;
    QSize usableMinimum() const override { return {290, 200}; }

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    QWidget* makeIdle();
    QWidget* makeRunning();
    void refresh();
    void arrange();
    void showScore();
    void setUp(const QString& contest, bool change); // The form for what is sent.
    void say(const QString& problem);
    void exportFile();

    ContestInProgress* const m_contest;
    QWidget* m_idle;
    QWidget* m_running;
    QWidget* m_last;
    QLabel* m_lastWords;
    QLabel* m_reason;
    QLabel* m_done; // What was exported.
    QBoxLayout* m_head;
    QLabel* m_name;
    QLabel* m_sends;
    QLabel* m_total;
    QHash<QString, QLabel*> m_figures; // By object name.
    QWidget* m_table;
    QGridLayout* m_rows;
    QLabel* m_notes;
    QLabel* m_latest;
    QLabel* m_first;
    QList<QPushButton*> m_needCore;
    QList<QPushButton*> m_exports;
    QString m_said;
};

// What is sent in a contest, before it starts or while it runs.
class NEREUS_GUI_EXPORT ContestSetup final : public QDialog {
    Q_OBJECT
public:
    // `session` has what is known. With `change` it runs already.
    ContestSetup(ContestInProgress* contest, const ContestSession& session, bool change, QWidget* parent);

private:
    ContestSession entered() const;
    void check();
    void save();

    ContestInProgress* const m_contest;
    const ContestSession m_before;
    const bool m_change;
    const bool m_fieldDay;
    QComboBox* m_mode{nullptr};
    QLineEdit* m_call{nullptr};
    QLineEdit* m_sent{nullptr};
    QComboBox* m_power{nullptr};
    QLineEdit* m_bonus{nullptr};
    QLabel* m_problem{nullptr};
    QPushButton* m_save{nullptr};
    bool m_sentTyped{false};
    bool m_busy{false};
};

} // namespace NereusSDR
