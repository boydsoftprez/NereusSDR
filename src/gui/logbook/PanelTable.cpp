// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#include "PanelTable.h"

#include <QHeaderView>
#include <QPainter>
#include <QScrollBar>

#include <algorithm>
#include <utility>

namespace NereusSDR {

using namespace LogbookLook;

PanelTable::PanelTable(const QString& name, int rowHeight, QWidget* parent) : QTableView(parent)
{
    setObjectName(name);
    setSelectionBehavior(QAbstractItemView::SelectRows);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setShowGrid(false);
    setWordWrap(false);
    setTabKeyNavigation(false);
    setFrameShape(QFrame::NoFrame);
    setMinimumSize(0, 0);
    QFont cells = font();
    cells.setPixelSize(12);
    setFont(cells);
    setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QTableView { background: %1; color: %2; selection-background-color: %3; selection-color: %4; }"
                       "QHeaderView::section { background: %5; color: %2; border: none; padding: 3px 4px; }")
            .arg(Style::kPanelBg, Style::kTextPrimary, Style::kButtonAltHover, Style::kBlueText, Style::kButtonBg), this));
    verticalHeader()->hide();
    verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    verticalHeader()->setMinimumSectionSize(rowHeight);
    verticalHeader()->setDefaultSectionSize(rowHeight);
    horizontalHeader()->setFont(cells);
    horizontalHeader()->setHighlightSections(false);
    horizontalHeader()->setSectionsClickable(false);
    horizontalHeader()->setMinimumSectionSize(20);
    horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
}

void PanelTable::setWords(const QString& words)
{
    m_words = words;
    viewport()->update();
}

void PanelTable::setRowWidgets(std::function<QWidget*(int, QWidget*)> make)
{
    m_make = std::move(make);
    connect(model(), &QAbstractItemModel::modelReset, this, [this] {
        m_placed.clear(); // The view has removed them.
        placeRowWidgets();
    });
    placeRowWidgets();
}

void PanelTable::renewRowWidgets()
{
    for (const QPersistentModelIndex& index : std::exchange(m_placed, {})) {
        if (index.isValid()) { setIndexWidget(index, nullptr); }
    }
    placeRowWidgets();
}

void PanelTable::placeRowWidgets()
{
    if (!m_make || !model()) { return; }
    const int rows = model()->rowCount();
    const int first = rowAt(0);
    const int below = rowAt(viewport()->height() - 1);
    const int last = first < 0 ? -1 : below < 0 ? rows - 1 : below;
    m_placed.removeIf([&](const QPersistentModelIndex& index) {
        if (index.isValid() && index.row() >= first && index.row() <= last) { return false; }
        if (index.isValid()) { setIndexWidget(index, nullptr); }
        return true;
    });
    const int column = model()->columnCount() - 1;
    for (int row = std::max(first, 0); row <= last; ++row) {
        const QModelIndex index = model()->index(row, column);
        if (indexWidget(index)) { continue; }
        QWidget* const widget = m_make(row, viewport());
        if (!widget) { continue; } // This row has none.
        setIndexWidget(index, widget);
        m_placed.append(index);
    }
}

void PanelTable::paintEvent(QPaintEvent* event)
{
    QTableView::paintEvent(event);
    if (!model() || model()->rowCount() > 0 || m_words.isEmpty()) { return; }
    QPainter p(viewport());
    p.setPen(colour(Style::kTextSecondary, "text-secondary"));
    p.drawText(viewport()->rect().adjusted(12, 8, -12, -8), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_words);
}

void PanelTable::resizeEvent(QResizeEvent* event)
{
    QTableView::resizeEvent(event);
    placeRowWidgets();
}

void PanelTable::scrollContentsBy(int dx, int dy)
{
    QTableView::scrollContentsBy(dx, dy);
    placeRowWidgets();
}

UndoBar::UndoBar(const QString& name, QWidget* parent) : QWidget(parent)
{
    setObjectName(name);
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(WorkspacePreview::lookQss(
        QStringLiteral("QWidget#%3 { background: %1; border-top: 1px solid %2; }").arg(Style::kButtonBg, Style::kBorder, name), this));
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(8, 3, 6, 3);
    m_words = makeLabel(name + QStringLiteral("Words"), 12, Style::kTextPrimary, this);
    m_words->setWordWrap(true);
    row->addWidget(m_words, 1);
    m_undo = makeButton(name + QStringLiteral("Undo"), tr("Undo"), this);
    connect(m_undo, &QPushButton::clicked, this, [this] {
        m_undo->setEnabled(false);
        if (const auto undo = std::exchange(m_undoes, {})) { undo(); }
    });
    row->addWidget(m_undo);
    QPushButton* const close = makeButton(name + QStringLiteral("Close"), tr("Close"), this);
    connect(close, &QPushButton::clicked, this, &QWidget::hide);
    row->addWidget(close);
    hide();
}

void UndoBar::say(const QString& words, std::function<void()> undo)
{
    setWords(m_words, words);
    m_undoes = std::move(undo);
    m_undo->setVisible(static_cast<bool>(m_undoes));
    m_undo->setEnabled(true);
    setVisible(!words.isEmpty());
}

} // namespace NereusSDR
