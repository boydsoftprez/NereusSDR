// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original table of logged contacts.
#include "LogTableModel.h"

#include "core/LogbookStore.h"
#include "core/logbook/LogFiles.h"
#include "core/logbook/LogbookWorker.h"
#include "models/logbook/LogbookAccess.h"

#include <QLocale>

#include <algorithm>
#include <utility>

namespace NereusSDR {
namespace {

// As the table has room for it.
QString shortened(const LogContact& contact, const QString& column)
{
    const QString whole = LogFiles::cell(contact, column);
    if (column == u"utc") { return whole.left(16); }
    if (column == u"freq") {
        return contact.entry.freqMHz > 0 ? QString::number(contact.entry.freqMHz, 'f', 4) : QString();
    }
    if (column == u"miles") { return whole.isEmpty() ? QString() : QLocale().toString(whole.toInt()); }
    if (column == u"confirmed") {
        QString letters;
        if (whole.contains(u"LoTW")) { letters += u'L'; }
        if (whole.contains(u"card")) { letters += u'C'; }
        if (whole.contains(u"eQSL")) { letters += u'E'; }
        if (whole.contains(u"QRZ")) { letters += u'Q'; }
        return letters;
    }
    return whole.simplified();
}

} // namespace

LogTableModel::LogTableModel(LogbookAccess* logbook, QObject* parent) : QAbstractTableModel(parent), m_logbook(logbook) {}

QString LogTableModel::sortName(const QString& column)
{
    static const QHash<QString, QString> names{
        {QStringLiteral("utc"), QStringLiteral("utc")}, {QStringLiteral("call"), QStringLiteral("callsign")},
        {QStringLiteral("freq"), QStringLiteral("freq_hz")}, {QStringLiteral("band"), QStringLiteral("band")},
        {QStringLiteral("mode"), QStringLiteral("mode")}, {QStringLiteral("country"), QStringLiteral("country")},
        {QStringLiteral("state"), QStringLiteral("state")}, {QStringLiteral("grid"), QStringLiteral("grid")},
        {QStringLiteral("confirmed"), QStringLiteral("confirmed")}, {QStringLiteral("park"), QStringLiteral("park")},
        {QStringLiteral("summit"), QStringLiteral("summit")}, {QStringLiteral("contest"), QStringLiteral("contest_id")}};
    return names.value(column);
}

void LogTableModel::setQuery(const LogFilter& filter, const LogSort& sort)
{
    m_filter = filter;
    m_sort = sort;
    m_queryChanged = true;
    m_first = 0;
    m_last = kPage - 1;
    load(true);
}

void LogTableModel::refresh() { load(true); }

void LogTableModel::look(int first, int last)
{
    m_first = std::max(0, first);
    m_last = std::max(m_first, last);
    if (isCurrent()) { load(false); } // Otherwise they come with the answer.
}

void LogTableModel::load(bool again)
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        if (again) {
            emit replacing();
            beginResetModel();
            m_pages.clear();
            m_total = 0;
            m_answered = m_asked;
            endResetModel();
            emit failed(tr("There is no logbook here. Connect to the Core to see it."));
        }
        return;
    }
    QVector<int> pages;
    for (int page = m_first / kPage; page <= m_last / kPage && pages.size() < kMostPages; ++page) {
        if (again || (!m_pages.contains(page) && page * kPage < m_total)) { pages.append(page); }
    }
    if (pages.isEmpty()) { return; }
    if (again) {
        ++m_asked;
        m_readMore = false;
    } else if (m_reading) {
        m_readMore = true; // One at a time, so that scrolling does not pile them up.
        return;
    }
    m_reading = true;
    log->ask<Read>(this, [filter = m_filter, sort = m_sort, pages](LogbookStore& store) {
        Read out;
        out.pages = pages;
        out.headSeq = store.headSeq();
        for (const int page : pages) {
            const LogPage read = store.page(filter, sort, qint64(page) * kPage, kPage);
            if (!store.error().isEmpty()) {
                out.problem = store.error();
                return out;
            }
            out.total = read.total;
            QVector<Row> rows;
            for (const LogContact& contact : read.rows) {
                Row row{contact, {}};
                for (const LogFiles::Column& column : LogFiles::columns()) { row.cells << shortened(contact, column.id); }
                rows.append(row);
            }
            out.rows.insert(page, rows);
        }
        return out;
    }, [this, asked = m_asked](const Read& read) {
        if (asked != m_asked) { return; } // Another answer is on its way.
        m_reading = false;
        const bool answers = m_answered != asked;
        m_answered = asked;
        if (!read.problem.isEmpty()) {
            if (answers) {
                emit replacing();
                beginResetModel();
                m_pages.clear();
                m_total = 0;
                endResetModel();
                m_queryChanged = true; // Whatever comes next is new.
            }
            emit failed(read.problem);
            return;
        }
        // The log changed since the rows were counted. Its next answer has all.
        if (!answers && read.total != m_total) {
            refresh();
            return;
        }
        const int total = static_cast<int>(read.total);
        const bool sameQuery = !m_queryChanged;
        if (answers) {
            emit replacing();
            m_headSeq = read.headSeq;
            if (m_queryChanged) {
                beginResetModel();
                m_pages = read.rows;
                m_total = total;
                m_queryChanged = false;
                endResetModel();
            } else {
                // The view stays where it is.
                if (total > m_total) {
                    beginInsertRows({}, m_total, total - 1);
                    m_total = total;
                    endInsertRows();
                } else if (total < m_total) {
                    beginRemoveRows({}, total, m_total - 1);
                    m_total = total;
                    endRemoveRows();
                }
                m_pages = read.rows;
                if (m_total > 0) { emit dataChanged(index(0, 0), index(m_total - 1, columnCount() - 1)); }
            }
        } else {
            for (auto it = read.rows.cbegin(); it != read.rows.cend(); ++it) { m_pages.insert(it.key(), it.value()); }
            const int middle = (m_first + m_last) / 2 / kPage;
            while (m_pages.size() > kMostPages) {
                const QList<int> held = m_pages.keys();
                m_pages.remove(*std::max_element(held.cbegin(), held.cend(), [middle](int a, int b) {
                    return std::abs(a - middle) < std::abs(b - middle);
                }));
            }
            for (const int page : read.pages) {
                const int last = std::min((page + 1) * kPage, m_total) - 1;
                if (last >= page * kPage) { emit dataChanged(index(page * kPage, 0), index(last, columnCount() - 1)); }
            }
        }
        if (answers) { emit replaced(sameQuery); }
        if (std::exchange(m_readMore, false) || answers) { load(false); }
    });
}

int LogTableModel::columnOf(const QString& id)
{
    const QVector<LogFiles::Column>& all = LogFiles::columns();
    const auto found = std::find_if(all.cbegin(), all.cend(), [&id](const LogFiles::Column& column) { return column.id == id; });
    return found == all.cend() ? -1 : static_cast<int>(found - all.cbegin());
}

const LogTableModel::Row* LogTableModel::rowAt(int row) const
{
    const auto page = m_pages.constFind(row / kPage);
    return row < 0 || page == m_pages.cend() || row % kPage >= page->size() ? nullptr : &page->at(row % kPage);
}

const LogContact* LogTableModel::contactAt(int row) const
{
    const Row* const found = rowAt(row);
    return found ? &found->contact : nullptr;
}

int LogTableModel::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : m_total; }
int LogTableModel::columnCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : static_cast<int>(LogFiles::columns().size()); }

QVariant LogTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.column() >= columnCount()) { return {}; }
    const QString& column = LogFiles::columns().at(index.column()).id;
    if (role == Qt::TextAlignmentRole) {
        const bool number = column == u"miles" || column == u"watts";
        return QVariant::fromValue(Qt::Alignment(Qt::AlignVCenter | (number ? Qt::AlignRight : Qt::AlignLeft)));
    }
    if (role != Qt::DisplayRole && role != Qt::ToolTipRole && role != BandRole) { return {}; }
    const Row* const row = rowAt(index.row());
    if (!row) { return {}; }
    if (role == BandRole) { return column == u"band" ? LogFiles::cell(row->contact, column) : QVariant(); }
    if (role == Qt::ToolTipRole) {
        if (column == u"confirmed") {
            const QString by = LogFiles::cell(row->contact, column);
            return by.isEmpty() ? tr("Not confirmed yet") : tr("Confirmed by %1").arg(by);
        }
        // A tip would read what another station sent as formatted text.
        return LogFiles::cell(row->contact, column).toHtmlEscaped();
    }
    return row->cells.value(index.column());
}

QVariant LogTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || section < 0 || section >= columnCount()) { return {}; }
    const QString& column = LogFiles::columns().at(section).id;
    const QString& title = LogFiles::columns().at(section).title;
    if (role == Qt::DisplayRole) { return column == u"confirmed" ? QStringLiteral("✓") : title; }
    if (role == Qt::AccessibleTextRole) { return title; }
    if (role == Qt::TextAlignmentRole) {
        return QVariant::fromValue(Qt::Alignment(Qt::AlignVCenter
                                                 | (column == u"miles" || column == u"watts" ? Qt::AlignRight : Qt::AlignLeft)));
    }
    if (role == Qt::ToolTipRole) {
        const QString meaning = column == u"confirmed" ? tr("Confirmed: L is LoTW, C is a card, E is eQSL and Q is QRZ. ") : QString();
        return meaning + (sortName(column).isEmpty() ? tr("The log cannot be sorted by this column.") : tr("Click to sort."));
    }
    return {};
}

} // namespace NereusSDR
