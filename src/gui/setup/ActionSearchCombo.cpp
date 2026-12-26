// =================================================================
// src/gui/setup/ActionSearchCombo.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See the header.
//
// Modification history (NereusSDR):
//   2026-12-23 - Created. Simo (IU3QEZ), AI-assisted via Anthropic Claude
//                Code.
// =================================================================
#include "gui/setup/ActionSearchCombo.h"

#include "gui/StyleConstants.h"
#include "gui/setup/HotKeySetupCommon.h"

#include <QApplication>
#include <QFrame>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QScreen>
#include <QStandardItemModel>
#include <QVBoxLayout>

#include <algorithm>

namespace NereusSDR {

namespace {

constexpr int kIndexRole = Qt::UserRole + 1;   // the combo's own index of a row
constexpr int kGroupRole = Qt::UserRole + 2;   // the group a row is under
constexpr int kLeastPopupWidth = 300;
constexpr int kPopupRows = 16;

} // namespace

ActionSearchCombo::ActionSearchCombo(QWidget* parent)
    : QComboBox(parent)
{
}

bool ActionSearchCombo::matches(const QString& query, const QString& group, const QString& name)
{
    const QString text = group + QLatin1Char(' ') + name;
    QString squeezed = text;
    squeezed.remove(QLatin1Char(' '));
    const QStringList words = query.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    return std::all_of(words.cbegin(), words.cend(), [&text, &squeezed](const QString& word) {
        return text.contains(word, Qt::CaseInsensitive) || squeezed.contains(word, Qt::CaseInsensitive);
    });
}

void ActionSearchCombo::buildPopup()
{
    m_popup = new QFrame(this, Qt::Popup);
    m_popup->setObjectName(QStringLiteral("actionSearchPopup"));
    // Its own colours: the style's frame draws a light edge on a dark window.
    m_popup->setStyleSheet(QStringLiteral("QFrame#actionSearchPopup { background: %1; border: 1px solid %2; }")
                               .arg(QLatin1String(Style::kPanelBg), QLatin1String(Style::kOverlayBorder)));
    auto* const layout = new QVBoxLayout(m_popup);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);
    m_search = new QLineEdit(m_popup);
    m_search->setObjectName(QStringLiteral("actionSearchField"));
    m_search->setPlaceholderText(QStringLiteral("Search actions"));
    m_search->setAccessibleName(QStringLiteral("Search actions"));
    m_search->setClearButtonEnabled(true);
    m_search->setStyleSheet(HotKeySetup::lineEditStyle());
    m_search->installEventFilter(this);
    layout->addWidget(m_search);
    m_list = new QListWidget(m_popup);
    m_list->setObjectName(QStringLiteral("actionSearchList"));
    m_list->setAccessibleName(QStringLiteral("Actions"));
    m_list->setUniformItemSizes(true);
    m_list->setStyleSheet(HotKeySetup::actionListStyle());
    layout->addWidget(m_list);
    connect(m_search, &QLineEdit::textChanged, this, &ActionSearchCombo::filter);
    const auto pick = [this](const QListWidgetItem* item) {
        if (item != nullptr && item->flags().testFlag(Qt::ItemIsEnabled)) {
            choose(item->data(kIndexRole).toInt());
        }
    };
    connect(m_list, &QListWidget::itemClicked, this, pick);
    connect(m_list, &QListWidget::itemActivated, this, pick);
}

void ActionSearchCombo::showPopup()
{
    if (count() == 0) {
        return;
    }
    if (m_popup.isNull()) {
        buildPopup();
    }
    // Read afresh: the page may have disabled items since the last time.
    m_list->clear();
    const auto* const items = qobject_cast<const QStandardItemModel*>(model());
    QString group;
    for (int i = 0; i < count(); ++i) {
        const bool enabled = items == nullptr || items->item(i) == nullptr || items->item(i)->isEnabled();
        const bool heading = !enabled && !itemData(i).isValid();
        if (heading) {
            group = itemText(i);
        }
        auto* const row = new QListWidgetItem(heading ? itemText(i) : QStringLiteral("  ") + itemText(i), m_list);
        row->setData(kIndexRole, i);
        row->setData(kGroupRole, group);
        row->setToolTip(itemData(i, Qt::ToolTipRole).toString());
        if (!enabled) {
            row->setFlags(row->flags() & ~(Qt::ItemIsEnabled | Qt::ItemIsSelectable));
        }
        if (heading) {
            QFont bold = row->font();
            bold.setBold(true);
            row->setFont(bold);
        }
    }
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    filter({});
    if (QListWidgetItem* const now = m_list->item(currentIndex())) {
        m_list->setCurrentItem(now);
    }

    const int width = std::max({this->width(), kLeastPopupWidth, m_list->sizeHintForColumn(0) + 40});
    const int height = m_search->sizeHint().height() + kPopupRows * std::max(1, m_list->sizeHintForRow(0)) + 20;
    QRect place(mapToGlobal(QPoint(0, this->height())), QSize(width, height));
    if (const QScreen* const here = screen()) {
        const QRect room = here->availableGeometry();
        if (place.bottom() > room.bottom()) {
            place.moveBottom(mapToGlobal(QPoint(0, 0)).y() - 1);
        }
        place.moveTop(std::max(place.top(), room.top()));
        place.moveRight(std::min(place.right(), room.right()));
        place.moveLeft(std::max(place.left(), room.left()));
    }
    m_popup->setGeometry(place);
    m_popup->show();
    m_search->setFocus(Qt::PopupFocusReason);
    if (QListWidgetItem* const now = m_list->currentItem()) {
        m_list->scrollToItem(now, QAbstractItemView::PositionAtCenter);
    }
}

void ActionSearchCombo::hidePopup()
{
    if (!m_popup.isNull()) {
        m_popup->hide();
    }
    QComboBox::hidePopup();
}

void ActionSearchCombo::filter(const QString& query)
{
    const bool all = query.trimmed().isEmpty();
    QListWidgetItem* heading = nullptr;
    QListWidgetItem* first = nullptr;
    for (int i = 0; i < m_list->count(); ++i) {
        QListWidgetItem* const row = m_list->item(i);
        const int index = row->data(kIndexRole).toInt();
        const QString group = row->data(kGroupRole).toString();
        if (!itemData(index).isValid()) {
            heading = row;      // shown again below, with its first match
            row->setHidden(!all);
            continue;
        }
        const bool shown = all || matches(query, group, itemText(index));
        row->setHidden(!shown);
        if (!shown) {
            continue;
        }
        if (heading != nullptr) {
            heading->setHidden(false);
        }
        if (first == nullptr && row->flags().testFlag(Qt::ItemIsEnabled)) {
            first = row;
        }
    }
    if (!all) {
        m_list->setCurrentItem(first);
    }
}

void ActionSearchCombo::choose(int index)
{
    const QPointer<ActionSearchCombo> self(this);
    hidePopup();
    setCurrentIndex(index);
    // The page may rebuild its rows from here, this combo with them.
    if (!self.isNull()) {
        emit activated(index);
    }
}

bool ActionSearchCombo::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_search && event->type() == QEvent::KeyPress) {
        const auto* const key = static_cast<QKeyEvent*>(event);
        switch (key->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (const QListWidgetItem* const row = m_list->currentItem();
                row != nullptr && !row->isHidden() && row->flags().testFlag(Qt::ItemIsEnabled)) {
                choose(row->data(kIndexRole).toInt());
            }
            return true;
        case Qt::Key_Down:
        case Qt::Key_Up:
        case Qt::Key_PageDown:
        case Qt::Key_PageUp:
            // The list moves while the search keeps the cursor.
            QApplication::sendEvent(m_list, event);
            return true;
        case Qt::Key_Escape:
            hidePopup();
            return true;
        default:
            break;
        }
    }
    return QComboBox::eventFilter(watched, event);
}

} // namespace NereusSDR
