// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include <QLayout>
#include <QList>
#include <QStyle>
#include <QWidget>

#include <algorithm>
#include <memory>

namespace NereusSDR {

// Widgets in lines, as words in a paragraph.
class FlowLayout final : public QLayout {
public:
    FlowLayout(QWidget* parent, int gap) : QLayout(parent), m_gap(gap) { setContentsMargins(0, 0, 0, 0); }
    ~FlowLayout() override
    {
        while (QLayoutItem* const item = takeAt(0)) { std::unique_ptr<QLayoutItem> gone(item); }
    }

    // From this one on they stand at the right, as long as all are in one line.
    void setRightFrom(int index) { m_rightFrom = index; }

    void insertWidget(int index, QWidget* widget)
    {
        addWidget(widget);
        m_items.move(m_items.size() - 1, index);
        if (index <= m_rightFrom) { ++m_rightFrom; }
    }

    void addItem(QLayoutItem* item) override { m_items.append(item); }
    int count() const override { return static_cast<int>(m_items.size()); }
    QLayoutItem* itemAt(int index) const override { return m_items.value(index); }
    QLayoutItem* takeAt(int index) override { return index >= 0 && index < m_items.size() ? m_items.takeAt(index) : nullptr; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override
    {
        const QMargins around = contentsMargins();
        return arrange(QRect(0, 0, width - around.left() - around.right(), 0), false) + around.top() + around.bottom();
    }
    Qt::Orientations expandingDirections() const override { return {}; }
    void setGeometry(const QRect& rect) override
    {
        QLayout::setGeometry(rect);
        arrange(contentsRect(), true);
    }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override
    {
        QSize out;
        for (const QLayoutItem* const item : m_items) { out = out.expandedTo(item->minimumSize()); }
        const QMargins around = contentsMargins();
        return out + QSize(around.left() + around.right(), around.top() + around.bottom());
    }

private:
    int arrange(const QRect& rect, bool place) const
    {
        int x = rect.left();
        int y = rect.top();
        int line = 0;
        int all = -m_gap;
        for (const QLayoutItem* const item : m_items) { all += item->isEmpty() ? 0 : item->sizeHint().width() + m_gap; }
        for (qsizetype i = 0; i < m_items.size(); ++i) {
            QLayoutItem* const item = m_items.at(i);
            if (i == m_rightFrom && all <= rect.width()) { x += rect.width() - all; }
            if (item->isEmpty()) { continue; }
            const QSize size(std::min(item->sizeHint().width(), rect.width()), item->sizeHint().height());
            if (x > rect.left() && x + size.width() > rect.left() + rect.width()) {
                x = rect.left();
                y += line + m_gap;
                line = 0;
            }
            if (place) { item->setGeometry(QRect(QPoint(x, y), size)); }
            x += size.width() + m_gap;
            line = std::max(line, size.height());
        }
        return y + line - rect.top();
    }

    const int m_gap;
    int m_rightFrom{-1};
    QList<QLayoutItem*> m_items;
};

} // namespace NereusSDR
