// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Log panel of the station logbook.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"
#include "gui/logbook/LogbookPanel.h"

#include <QDate>
#include <QHash>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QUuid>
#include <QVector>

#include <atomic>
#include <functional>
#include <memory>

class QBoxLayout;
class QComboBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QScrollArea;
class QTableView;

namespace NereusSDR {

class ContactActions;
class ContactEditor;
class LogbookAccess;
class LogDateBar;
class LogTableModel;

// The contacts of the station as a table, with filters beside it and the years
// below. Contacts are edited, deleted, restored and exported from here.
//
// Settings: Logbook/LogColumns, the columns the operator has chosen on this
// computer. Without it the table picks what there is room for.
class NEREUS_GUI_EXPORT LogTablePanel final : public LogbookPanel {
    Q_OBJECT
public:
    // `now` gives the time for "Last 7 days" and for what is still to come.
    explicit LogTablePanel(LogbookAccess* logbook, QWidget* parent = nullptr, std::function<QDateTime()> now = {});
    ~LogTablePanel() override;

    QString id() const override { return QStringLiteral("log"); }
    QString title() const override;
    QSize usableMinimum() const override { return {300, 170}; }

    // Shows what this finds, in place of the filters that were set. For every
    // panel that opens contacts.
    void showFilter(const LogFilter& filter);
    void showContacts(const LogFilter& filter) override { showFilter(filter); }
    // Selects them and brings the first into view, or says that the filters
    // leave them out.
    void showChosen(const QVector<QUuid>& contacts) override;
    const LogFilter& filter() const { return m_filter; }
    bool isWholeLog() const; // No filter is set.
    LogSort sort() const;
    void sortBy(const QString& column, bool descending);

    // The contacts that are selected, in the order of the table.
    const QVector<QUuid>& selected() const { return m_selected; }
    int shownCount() const;
    LogTableModel* model() const { return m_model; }
    ContactEditor* editor(); // Made when it is first asked for.

    // Column ids as LogFiles has them. None for what there is room for.
    void chooseColumns(const QStringList& ids);
    QStringList shownColumns() const;
    // What can be done with the selected contacts. The caller owns it.
    QMenu* menuForSelected(QWidget* parent);

    void editSelected();
    void deleteSelected(); // To Deleted, with an Undo beside the message.
    void restoreSelected();
    void exportSelected();
    void showSelectedOnMap();
    // One line at the foot, with an Undo when a group is named.
    void say(const QString& words, const QUuid& undoGroup = {});

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    class Chip;
    class Table;
    class Cells;

    QWidget* makeFilters();
    QWidget* makeMessage();
    void arrange();
    void setFilter(const LogFilter& filter);
    void showCrumbs();
    void showWholeLog();
    void showChoices();
    void showSelection();
    void readAgain();
    void readChoices();
    void pickDates(const QDate& from, const QDate& to);
    void fitColumns();
    void takeSelection();
    void restoreSelection();
    void selectRows(const QHash<QUuid, int>& rows);
    void whenSelected(std::function<void()> act);

    const QPointer<LogbookAccess> m_logbook;
    const std::function<QDateTime()> m_now;
    LogFilter m_filter;
    LogTableModel* m_model;
    ContactActions* m_actions;

    QTimer m_changedTimer;
    QTimer m_searchTimer;
    bool m_stale{true}; // Read again when it is next on screen.

    // The rows move when the log changes, so what is selected is kept by who it is.
    QVector<QUuid> m_selected;
    QUuid m_current;
    bool m_restoring{false};
    bool m_reveal{false};   // Chosen in another panel, and to be brought into view.
    bool m_leftOut{false};  // The message says that they are not here.
    bool m_resolving{false}; // Rows that were never read are being looked up.
    int m_selecting{0};      // Which selection that is for.
    std::function<void()> m_whenSelected;

    LogChoices m_choices;
    int m_choicesAsked{0};
    std::shared_ptr<std::atomic<bool>> m_choicesDropped; // Set when nobody waits for it any more.
    bool m_choicesKnown{false};

    bool m_filtersWide{true};
    bool m_filtersNarrow{false};
    bool m_narrow{true};

    QBoxLayout* m_across;
    QBoxLayout* m_down;
    QGridLayout* m_top;
    QBoxLayout* m_sidebarColumn;
    QScrollArea* m_filters;
    QLabel* m_filtersProblem;
    QWidget* m_bandChips;
    QWidget* m_modeChips;
    QWidget* m_continentChips;
    QLineEdit* m_search;
    QComboBox* m_country;
    QHash<QString, Chip*> m_dateChips;
    QLineEdit* m_from;
    QLineEdit* m_to;
    QLabel* m_dateProblem;
    Chip* m_confirmed;
    Chip* m_notConfirmed;
    QHash<QString, Chip*> m_firsts; // As LogFilter::first names them.
    Chip* m_deleted;
    QLabel* m_noneDeleted;
    QWidget* m_crumbs;
    QPointer<QLabel> m_wholeLog; // While no filter is set.
    QPushButton* m_edit;
    QPushButton* m_more;
    QPushButton* m_filtersButton;
    Table* m_table;
    LogDateBar* m_dates;
    QWidget* m_message;
    QLabel* m_messageWords;
    QPushButton* m_undo;
    QUuid m_undoGroup;
};

} // namespace NereusSDR
