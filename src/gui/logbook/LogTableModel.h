// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original table of logged contacts.
#pragma once

#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QAbstractTableModel>
#include <QHash>
#include <QPointer>
#include <QStringList>
#include <QVector>

namespace NereusSDR {

class LogbookAccess;

// The contacts a filter finds, read in pages of 100 as they come on screen. Of
// the others only the number is known, and their rows are blank until then. The
// columns are those of LogFiles::columns().
class NEREUS_GUI_EXPORT LogTableModel final : public QAbstractTableModel {
    Q_OBJECT
public:
    static constexpr int kPage = 100;
    static constexpr int kMostPages = 8; // Kept at once.
    enum Role { BandRole = Qt::UserRole }; // The band, in the band's column.

    explicit LogTableModel(LogbookAccess* logbook, QObject* parent = nullptr);

    void setQuery(const LogFilter& filter, const LogSort& sort);
    const LogFilter& filter() const { return m_filter; }
    const LogSort& order() const { return m_sort; }
    // Reads what is shown again. The rows stay as they are until then.
    void refresh();
    // The rows on screen.
    void look(int first, int last);

    const LogContact* contactAt(int row) const; // Null when it is not read.
    // What the log's column is called that this one is sorted by. Empty when
    // the log cannot be sorted by it.
    static QString sortName(const QString& column);
    // The log as it was when these rows were counted.
    qint64 headSeq() const { return m_headSeq; }
    bool isCurrent() const { return m_answered == m_asked; }
    static int columnOf(const QString& id); // -1 when there is none.
    int pagesForTest() const { return static_cast<int>(m_pages.size()); }

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

signals:
    void replacing();              // The rows are about to be others.
    void replaced(bool sameQuery); // The rows are now those that were asked for.
    void failed(const QString& reason);

private:
    struct Row {
        LogContact contact;
        QStringList cells; // Of every column, worked out where it was read.
    };
    struct Read {
        QVector<int> pages;
        QHash<int, QVector<Row>> rows;
        qint64 total{0};
        qint64 headSeq{0};
        QString problem;
    };
    void load(bool again);
    const Row* rowAt(int row) const;

    const QPointer<LogbookAccess> m_logbook;
    LogFilter m_filter;
    LogSort m_sort;
    QHash<int, QVector<Row>> m_pages;
    int m_total{0};
    qint64 m_headSeq{0};
    int m_first{0};
    int m_last{0};
    // Which question the rows answer. Pages of an older one are not used.
    int m_asked{0};
    int m_answered{0};
    bool m_queryChanged{true};
    bool m_reading{false}; // More rows of the same answer.
    bool m_readMore{false};
};

} // namespace NereusSDR
