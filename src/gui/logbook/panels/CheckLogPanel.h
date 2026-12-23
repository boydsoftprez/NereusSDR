// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Check log panel of the station logbook.
#pragma once

#include "core/logbook/LogChecks.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QHash>
#include <QPointer>
#include <QTimer>

class QComboBox;
class QLabel;
class QPushButton;
class QScrollArea;

namespace NereusSDR {

class LogbookAccess;
class LogChanger;
class PanelTable;
class UndoBar;

// What looks wrong in the log, one rule at a time, with what can be done about
// it. It looks again when the log has changed, while it is on screen.
class NEREUS_GUI_EXPORT CheckLogPanel final : public LogbookPanel {
    Q_OBJECT
public:
    explicit CheckLogPanel(LogbookAccess* logbook, QWidget* parent = nullptr);
    ~CheckLogPanel() override;

    QString id() const override { return QStringLiteral("checkLog"); }
    QString title() const override;
    QSize usableMinimum() const override { return {380, 200}; }

    void showRule(const QString& rule);
    const QString& rule() const { return m_rule; }
    const QVector<LogProblem>& found(const QString& rule) const;
    bool isChecking() const { return m_checking; }

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    class RuleButton;
    class Rows;
    void check();
    void showFound();
    void arrange();
    QWidget* rowButtons(int row, QWidget* parent);
    void fix(const QVector<LogProblem>& problems);
    void open(const LogProblem& problem);
    void setFine(const LogProblem& problem, bool fine);

    const QPointer<LogbookAccess> m_logbook;
    LogChanger* m_changer;
    QHash<QString, QVector<LogProblem>> m_found; // By rule, newest contact first.
    QString m_rule;
    QString m_problem; // Why the log cannot be checked.
    bool m_checked{false};
    bool m_checking{false};
    bool m_stale{true};
    QTimer m_timer;

    QScrollArea* m_rules;
    QHash<QString, RuleButton*> m_ruleButtons;
    QComboBox* m_ruleList;
    QLabel* m_title;
    QLabel* m_hint;
    QPushButton* m_showInLog;
    QPushButton* m_fixAll;
    PanelTable* m_table;
    Rows* m_rows;
    UndoBar* m_message;
};

} // namespace NereusSDR
