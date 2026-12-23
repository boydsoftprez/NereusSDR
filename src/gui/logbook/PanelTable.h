// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once
#include "LogbookLook.h"
#include "gui/NereusGuiExport.h"

#include <QHBoxLayout>
#include <QPersistentModelIndex>
#include <QTableView>
#include <QUuid>
#include <QVector>

#include <functional>

namespace NereusSDR {

// Rows with buttons at their end, for a list of any length: only the rows on
// screen have them. It says why when there is nothing in it.
class NEREUS_GUI_EXPORT PanelTable final : public QTableView {
    Q_OBJECT
public:
    PanelTable(const QString& name, int rowHeight, QWidget* parent);
    void setWords(const QString& words);
    QString words() const { return m_words; }
    // What stands in the last column of a row. Set it after the model.
    void setRowWidgets(std::function<QWidget*(int row, QWidget* parent)> make);
    // After what the buttons say or do has changed.
    void renewRowWidgets();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void scrollContentsBy(int dx, int dy) override;

private:
    void placeRowWidgets();
    QString m_words;
    std::function<QWidget*(int, QWidget*)> m_make;
    QVector<QPersistentModelIndex> m_placed;
};

// What was just done, with Undo where it can be undone.
class NEREUS_GUI_EXPORT UndoBar final : public QWidget {
    Q_OBJECT
public:
    explicit UndoBar(const QString& name, QWidget* parent);
    void say(const QString& words, std::function<void()> undo = {});
    QString words() const { return m_words->text(); }

private:
    QLabel* m_words;
    QPushButton* m_undo;
    std::function<void()> m_undoes;
};

} // namespace NereusSDR
