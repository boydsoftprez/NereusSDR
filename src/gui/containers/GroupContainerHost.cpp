// =================================================================
// src/gui/containers/GroupContainerHost.cpp  (NereusSDR)
// =================================================================
// NereusSDR-original. See GroupContainerHost.h.
// =================================================================

#include "GroupContainerHost.h"
#include "ContainerWidget.h"

#include <QLabel>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QSplitterHandle>
#include <QStyle>
#include <QVBoxLayout>

#include <cmath>

namespace NereusSDR {

namespace {
// WD5Y overlay: an anchored pallet in a horizontal group keeps its fixed
// width (ContainerWidget sets min = max); the other pallets take up the rest.
bool isAnchoredChild(QWidget* w)
{
    const auto* c = qobject_cast<const ContainerWidget*>(w);
    return c != nullptr && c->isWidthAnchorInEffect();
}

int anchoredWidth(QWidget* w)
{
    const auto* c = qobject_cast<const ContainerWidget*>(w);
    return c != nullptr ? qMax(120, c->anchorWidthPx()) : 0;
}
} // namespace

GroupContainerHost::GroupContainerHost(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("groupContainerHost"));
    setAutoFillBackground(false);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    // The host scrolls its body; it must never force its tier larger than the
    // space the console gives it, or the bottom scrollbar is clipped away.
    setMinimumSize(0, 0);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    m_scroll = new QScrollArea(this);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(false);
    m_scroll->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_scroll->setMinimumSize(0, 0);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_body = new QWidget(m_scroll);
    m_body->setObjectName(QStringLiteral("groupContainerBody"));
    m_body->setMinimumSize(0, 0);
    auto* bodyLayout = new QVBoxLayout(m_body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);
    m_splitter = new QSplitter(Qt::Vertical, m_body);
    m_splitter->setObjectName(QStringLiteral("groupContainerSplitter"));
    m_splitter->setHandleWidth(6);
    m_splitter->setChildrenCollapsible(false);
    bodyLayout->addWidget(m_splitter);
    m_scroll->setWidget(m_body);
    outer->addWidget(m_scroll);

    m_overflowFlag = new QLabel(tr("Pallet too small - scroll or enlarge"), this);
    m_overflowFlag->setObjectName(QStringLiteral("groupOverflowFlag"));
    m_overflowFlag->setStyleSheet(QStringLiteral(
        "QLabel { background: #5a3a00; color: #ffcc66; border: 1px solid #a07000;"
        " border-radius: 3px; padding: 2px 6px; }"));
    m_overflowFlag->setCursor(Qt::PointingHandCursor);
    m_overflowFlag->setToolTip(tr("Click to hide this warning for a better view"));
    m_overflowFlag->installEventFilter(this);
    m_overflowFlag->hide();
    // Scrolling the pallet is the acknowledgement: hide the prompt once the
    // operator uses either bar. It returns only after the pallet fits again.
    const auto dismissOverflowFlag = [this] {
        if (m_overflowFlag != nullptr && m_overflowFlag->isVisible()) {
            m_flagDismissed = true;
            m_overflowFlag->hide();
        }
    };
    connect(m_scroll->verticalScrollBar(), &QScrollBar::sliderMoved, this, dismissOverflowFlag);
    connect(m_scroll->verticalScrollBar(), &QScrollBar::actionTriggered, this, dismissOverflowFlag);
    connect(m_scroll->horizontalScrollBar(), &QScrollBar::sliderMoved, this, dismissOverflowFlag);
    connect(m_scroll->horizontalScrollBar(), &QScrollBar::actionTriggered, this, dismissOverflowFlag);

    connect(m_splitter, &QSplitter::splitterMoved, this, [this] { m_settle.start(); });
    m_settle.setSingleShot(true);
    m_settle.setInterval(120);
    connect(&m_settle, &QTimer::timeout, this, &GroupContainerHost::redistribute);
}

void GroupContainerHost::setOrientation(Qt::Orientation orientation)
{
    if (m_splitter->orientation() == orientation) {
        return;
    }
    m_splitter->setOrientation(orientation);
    // Either axis may need a bar: the along axis when the children do not
    // fit, and the cross axis when the tier is shorter/narrower than a
    // child's natural face.
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    refit();
}

Qt::Orientation GroupContainerHost::orientation() const
{
    return m_splitter->orientation();
}

void GroupContainerHost::setFill(bool fill)
{
    if (m_fill == fill) {
        return;
    }
    m_fill = fill;
    refit();
}

void GroupContainerHost::setContainers(const QList<QWidget*>& widgets)
{
    const int previousCount = m_splitter->count();
    // Remove the ones that left the group. removeWidget does not delete; the
    // manager reparents them to a strip, the pane or a floating shell.
    for (int i = m_splitter->count() - 1; i >= 0; --i) {
        QWidget* w = m_splitter->widget(i);
        if (!widgets.contains(w)) {
            if (w->property("groupBaseMinW").isValid()) {
                w->setMinimumWidth(w->property("groupBaseMinW").toInt());
                w->setMinimumHeight(w->property("groupBaseMinH").toInt());
            }
            w->hide();
            w->setParent(nullptr);
        }
    }
    for (int i = 0; i < widgets.size(); ++i) {
        QWidget* w = widgets.at(i);
        if (w == nullptr) {
            continue;
        }
        if (m_splitter->indexOf(w) != i) {
            m_splitter->insertWidget(i, w);
        }
    }
    const bool membershipChanged = (m_splitter->count() != previousCount) || (m_lastOrder != widgets);
    m_lastOrder = widgets;
    for (QWidget* w : widgets) {
        if (w == nullptr) {
            continue;
        }
        if (!w->property("groupBaseMinW").isValid()) {
            w->setProperty("groupBaseMinW", w->minimumWidth());
            w->setProperty("groupBaseMinH", w->minimumHeight());
        }
        const int baseW = w->property("groupBaseMinW").toInt();
        const int baseH = w->property("groupBaseMinH").toInt();
        if (widgets.size() > 1) {
            // Keep each panel's natural face as the preferred size, but allow
            // the whole pallet to scale down to 85% before it scrolls.
            const int naturalW = w->property("groupNaturalWidth").toInt();
            const int naturalH = w->property("groupNaturalHeight").toInt();
            if (m_splitter->orientation() == Qt::Vertical) {
                w->setMinimumWidth(baseW);
                w->setMinimumHeight(qMax(baseH, qMax(qRound(naturalH * 0.30),
                                                         qMax(w->minimumSizeHint().height(),
                                                              w->property("groupMinHeight").toInt()))));
            } else if (isAnchoredChild(w)) {
                // WD5Y overlay: an anchored pallet keeps its fixed width
                // (min = max); the other pallets share what is left.
                const int fixed = anchoredWidth(w);
                w->setMinimumWidth(fixed);
                w->setMaximumWidth(fixed);
                w->setMinimumHeight(w->property("groupMinHeight").toInt());
            } else {
                // Horizontal fill: each child shrinks toward the 120 px floor
                // and its content fills the child (sets Fill Height below), so
                // the whole row scales with the pallet height instead of
                // showing per-child scrollbars.
                w->setMinimumWidth(120);
                w->setMinimumHeight(w->property("groupMinHeight").toInt());
            }
        } else {
            w->setMinimumWidth(baseW);
            w->setMinimumHeight(baseH);
        }
        if (widgets.size() == 1) {
            // A lone panel is the pallet: it fills along the group axis and
            // scrolls its own contents, so the host itself must be free to
            // shrink to the tier (otherwise its scrollbar is clipped).
            if (m_splitter->orientation() == Qt::Vertical) {
                w->setMinimumHeight(0);
            } else if (isAnchoredChild(w)) {
                const int fixed = anchoredWidth(w);
                w->setMinimumWidth(fixed);
                w->setMaximumWidth(fixed);
            } else {
                w->setMinimumWidth(0);
            }
        }
    }
    QList<int> naturalW;
    QList<int> naturalH;
    for (QWidget* w : widgets) {
        naturalW.append(w != nullptr ? w->property("groupNaturalWidth").toInt() : 0);
        naturalH.append(w != nullptr ? w->property("groupNaturalHeight").toInt() : 0);
    }
    const bool naturalChanged = naturalW != m_lastNaturalW || naturalH != m_lastNaturalH;
    m_lastNaturalW = naturalW;
    m_lastNaturalH = naturalH;
    if (membershipChanged) {
        // Membership changed: go back to the natural sizes.
        m_manual = false;
        m_userExtents.clear();
        m_lastSizes.clear();
        m_lastBodyW = -1;
        m_lastBodyH = -1;
        m_lastTargets.clear();
    }
    // A content-only commit (a legacy item moved inside a child) must not
    // re-fit the pallet and re-scale every child. Only membership or a saved
    // natural size change does.
    if (membershipChanged || naturalChanged) {
        refit();
    }
}

QList<QWidget*> GroupContainerHost::containers() const
{
    QList<QWidget*> result;
    for (int i = 0; i < m_splitter->count(); ++i) {
        if (QWidget* w = m_splitter->widget(i)) {
            result.append(w);
        }
    }
    return result;
}

QList<int> GroupContainerHost::extents() const
{
    return m_splitter->sizes();
}

void GroupContainerHost::refreshPaint()
{
    if (m_scroll != nullptr) {
        if (QWidget* viewport = m_scroll->viewport()) { viewport->update(); }
        m_scroll->update();
    }
    if (m_body != nullptr) { m_body->update(); }
    if (m_splitter != nullptr) { m_splitter->update(); }
    update();
}

void GroupContainerHost::setExtents(const QList<int>& extents)
{
    if (extents.size() == m_splitter->count()) {
        m_splitter->setSizes(extents);
        // A restored split is the operator's choice too: keep it as the
        // manual base so a later resize scales these proportions instead of
        // falling back to the children's natural sizes.
        m_userExtents = extents;
        m_manual = true;
    }
}

int GroupContainerHost::contentMinimumHeight() const
{
    // A horizontal pallet must not be dragged below the tallest child's
    // visible minimum, or AmpView and dense faces blank out. Width is free
    // (the horizontal fit fills it); height has this safety floor.
    if (m_splitter->orientation() != Qt::Horizontal) {
        return 0;
    }
    int minimum = 0;
    for (int i = 0; i < m_splitter->count(); ++i) {
        QWidget* w = m_splitter->widget(i);
        if (w == nullptr || w->isHidden()) {
            continue;
        }
        minimum = qMax(minimum, w->property("groupMinHeight").toInt());
    }
    return minimum;
}

int GroupContainerHost::contentMinimumWidth() const
{
    // Vertical pallets have a hard minimum WIDTH: the widest child's content
    // must stay visible. Horizontal pallets are free in width (they fit).
    if (m_splitter->orientation() != Qt::Vertical) {
        return 0;
    }
    int minimum = 0;
    for (int i = 0; i < m_splitter->count(); ++i) {
        QWidget* w = m_splitter->widget(i);
        if (w == nullptr || w->isHidden()) {
            continue;
        }
        int need = w->minimumSizeHint().width();
        if (auto* child = qobject_cast<ContainerWidget*>(w)) {
            need = qMax(need, child->contentMinimumWidth());
        }
        minimum = qMax(minimum, need);
    }
    return minimum > 0 ? minimum : 160;
}

QSize GroupContainerHost::minimumSizeHint() const
{
    // Free resize: the pallet can be dragged down and the group scrolls.
    // Optional user minimums are applied by the manager.
    return QSize(0, 0);
}

int GroupContainerHost::preferredContentHeight() const
{
    const bool vertical = m_splitter->orientation() == Qt::Vertical;
    int height = 0;
    for (int i = 0; i < m_splitter->count(); ++i) {
        QWidget* w = m_splitter->widget(i);
        if (w == nullptr || w->isHidden()) {
            continue;
        }
        const int child = qMax(w->minimumHeight(), [&] {
            const int natural = w->property("groupNaturalHeight").toInt();
            return natural > 0 ? natural : w->sizeHint().height();
        }());
        height = vertical ? height + child : qMax(height, child);
    }
    if (vertical) {
        height += m_splitter->handleWidth() * qMax(0, m_splitter->count() - 1);
    }
    return height;
}

int GroupContainerHost::insertionIndexAt(const QPoint& globalPos) const
{
    const QPoint pos = m_splitter->mapFromGlobal(globalPos);
    const bool vertical = m_splitter->orientation() == Qt::Vertical;
    const int along = vertical ? pos.y() : pos.x();
    for (int i = 0; i < m_splitter->count(); ++i) {
        QWidget* w = m_splitter->widget(i);
        if (w == nullptr || w->isHidden()) {
            continue;
        }
        const QRect r(w->mapTo(m_splitter, QPoint(0, 0)), w->size());
        const int centre = vertical ? r.center().y() : r.center().x();
        if (along < centre) {
            return i;
        }
    }
    return m_splitter->count();
}

void GroupContainerHost::setArrangeActive(bool active)
{
    // The manager drives each child container's own arrange state; the host
    // only keeps the splitter usable while arranging.
    Q_UNUSED(active);
}

void GroupContainerHost::setLocked(bool locked)
{
    for (int i = 0; i < m_splitter->count(); ++i) {
        if (QSplitterHandle* handle = m_splitter->handle(i)) {
            handle->setEnabled(!locked);
        }
    }
}

void GroupContainerHost::reflow()
{
    refit();
}

void GroupContainerHost::updateOverflowFlag(bool overflow)
{
    m_overflow = overflow;
    if (m_overflowFlag == nullptr) {
        return;
    }
    if (!overflow) {
        // Room again: a later overflow is worth showing again.
        m_flagDismissed = false;
        m_overflowFlag->hide();
        return;
    }
    if (m_flagDismissed) {
        m_overflowFlag->hide();
        return;
    }
    m_overflowFlag->setVisible(true);
    m_overflowFlag->adjustSize();
    m_overflowFlag->move(qMax(4, width() - m_overflowFlag->width() - 6), 4);
    m_overflowFlag->raise();
}

bool GroupContainerHost::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_overflowFlag && event->type() == QEvent::MouseButtonPress) {
        // Acknowledged: hide the warning until the pallet fits again and
        // later becomes too small once more.
        m_flagDismissed = true;
        m_overflowFlag->hide();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void GroupContainerHost::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    refit();
    updateOverflowFlag(m_overflow);
}

void GroupContainerHost::refit()
{
    if (!m_fill || m_fitting) {
        return;
    }
    if (m_splitter->count() == 0) {
        m_body->setMinimumWidth(0);
        m_body->setMinimumHeight(0);
        return;
    }
    const bool vertical = m_splitter->orientation() == Qt::Vertical;
    const int viewport = vertical ? m_scroll->viewport()->height() : m_scroll->viewport()->width();
    if (viewport <= 0) {
        return;
    }
    QList<int> natural;
    for (int i = 0; i < m_splitter->count(); ++i) {
        QWidget* w = m_splitter->widget(i);
        int size = 1;
        if (w != nullptr && !w->isHidden()) {
            const int saved = vertical ? w->property("groupNaturalHeight").toInt()
                                       : w->property("groupNaturalWidth").toInt();
            size = saved > 0 ? saved
                             : (vertical ? qMax(1, w->sizeHint().height())
                                         : qMax(1, w->sizeHint().width()));
        }
        natural.append(size);
    }
    const QList<int> base = (m_manual && m_userExtents.size() == natural.size()) ? m_userExtents : natural;
    int total = 0;
    for (int value : base) {
        total += value;
    }
    if (total <= 0) {
        return;
    }
    m_fitting = true;
    const int handles = m_splitter->handleWidth() * qMax(0, m_splitter->count() - 1);
    int crossMin = 0;
    for (int i = 0; i < m_splitter->count(); ++i) {
        QWidget* w = m_splitter->widget(i);
        if (w == nullptr || w->isHidden()) {
            continue;
        }
        const int saved = vertical ? w->property("groupNaturalWidth").toInt()
                                   : w->property("groupNaturalHeight").toInt();
        const int hint = vertical ? w->sizeHint().width() : w->sizeHint().height();
        const int childMin = vertical ? 0 : w->property("groupMinHeight").toInt();
        crossMin = qMax(crossMin, vertical ? (saved > 0 ? saved : hint) : childMin);
    }
    // Size the scrolled body ourselves. With widgetResizable off, the body
    // keeps the natural cross size even when the tier is shorter, so the
    // children keep their face and the pallet scrolls.
    const int viewportW = m_scroll->viewport()->width();
    const int viewportH = m_scroll->viewport()->height();
    const int crossViewport = vertical ? viewportW : viewportH;
    const bool single = m_splitter->count() == 1;
    QList<bool> stretch;
    int stretchTotal = 0;
    for (int i = 0; i < m_splitter->count(); ++i) {
        QWidget* w = m_splitter->widget(i);
        const bool canStretch = w != nullptr && w->property("groupStretch").toBool();
        stretch.append(canStretch);
        if (canStretch) {
            stretchTotal += base.at(i);
        }
    }
    // WD5Y overlay: anchored children of a horizontal group keep their fixed
    // width; the strip/group overflow test counts them at that width.
    QList<bool> anchored;
    int anchoredSum = 0;
    int flexCount = 0;
    for (int i = 0; i < m_splitter->count(); ++i) {
        QWidget* w = m_splitter->widget(i);
        const bool fixed = w != nullptr && isAnchoredChild(w);
        anchored.append(fixed);
        if (fixed) { anchoredSum += anchoredWidth(w); }
        else { ++flexCount; }
    }
    const int extra = viewport - (total + handles);
    const bool horizontalChildren = !vertical && !single;
    const bool alongOverflow = !single
        && (horizontalChildren ? (anchoredSum + 120 * flexCount + handles > viewport)
                               : (total + handles > viewport));
    updateOverflowFlag(alongOverflow || (crossMin > crossViewport));
    int bodyW = vertical ? qMax(viewportW, crossMin) : (total + handles);
    int bodyH = vertical ? (total + handles) : qMax(viewportH, crossMin);
    QList<int> targets;
    if (single) {
        // One panel is the pallet: it fills, and its own Fill handles its
        // content (as Main Panel 1 did before it became a group). An anchored
        // single pallet of a horizontal group keeps its fixed width instead.
        if (!vertical && isAnchoredChild(m_splitter->widget(0))) {
            const int fixed = anchoredWidth(m_splitter->widget(0));
            bodyW = qMax(viewportW, fixed);
            bodyH = qMax(viewportH, crossMin);
            targets.append(fixed);
        } else {
            bodyW = vertical ? qMax(viewportW, crossMin) : viewportW;
            bodyH = vertical ? viewportH : qMax(viewportH, crossMin);
            targets.append(vertical ? bodyH : bodyW);
        }
    } else if (!vertical) {
        // Horizontal pallet: flexible children fill the width, scaling toward
        // the 120 px floor; anchored children keep their fixed width and the
        // rest share what is left. The body height follows the pallet so their
        // heights scale with it. crossMin is only the small grip floor, so
        // this scales instead of scrolling unless even the floors do not fit.
        bodyH = qMax(viewportH, crossMin);
        const int available = qMax(1, viewportW - handles);
        int flexBase = 0;
        for (int i = 0; i < base.size(); ++i) {
            if (!anchored.at(i)) { flexBase += base.at(i); }
        }
        const int flexAvailable = qMax(120 * flexCount, available - anchoredSum);
        const double ratio = flexBase > 0 ? double(flexAvailable) / flexBase : 1.0;
        int sum = 0;
        int lastFlexible = -1;
        for (int i = 0; i < base.size(); ++i) {
            if (anchored.at(i)) {
                targets.append(anchoredWidth(m_splitter->widget(i)));
                continue;
            }
            const int target = qMax(120, qRound(base.at(i) * ratio));
            targets.append(target);
            sum += target;
            lastFlexible = i;
        }
        if (lastFlexible >= 0) {
            targets[lastFlexible] = qMax(120, targets.at(lastFlexible) + flexAvailable - sum);
        }
        int targetTotal = 0;
        for (int value : targets) { targetTotal += value; }
        bodyW = qMax(viewportW, targetTotal + handles);
    } else if (extra > 0 && stretchTotal > 0) {
        // Fill the pallet by growing only the panels that can stretch
        // without distorting (single-face meters, applet stacks). A
        // multi-item legacy face such as WaveNode keeps its natural width.
        bodyW = vertical ? qMax(viewportW, crossMin) : viewportW;
        bodyH = vertical ? viewportH : qMax(viewportH, crossMin);
        const double ratio = double(stretchTotal + extra) / stretchTotal;
        for (int i = 0; i < base.size(); ++i) {
            targets.append(stretch.at(i) ? qRound(base.at(i) * ratio) : base.at(i));
        }
    } else {
        // No stretchable panel, or the panels do not fit: keep their sizes
        // and let the pallet show the remaining space or scroll.
        targets = base;
    }
    m_body->setMinimumSize(0, 0);
    m_body->resize(bodyW, bodyH);
    m_splitter->setMinimumSize(0, 0);
    m_splitter->setSizes(targets);
    if (single) {
        // A lone panel keeps its natural cross size (so its face is not
        // distorted) and the host scrolls. Start that scroll centred, so the
        // panel reads as centred in the pallet rather than pushed to one side.
        const int crossBody = vertical ? bodyW : bodyH;
        const int crossView = vertical ? viewportW : viewportH;
        if (crossBody > crossView) {
            const int centre = (crossBody - crossView) / 2;
            QTimer::singleShot(0, this, [this, vertical, centre] {
                QScrollBar* bar = vertical ? m_scroll->horizontalScrollBar()
                                           : m_scroll->verticalScrollBar();
                if (bar->maximum() >= centre) {
                    bar->setValue(centre);
                }
            });
        }
    }
    // The overflow notice is about an actual scrollbar, not a minimum-size
    // heuristic: a filled/scaled pallet can be below the old cross floor and
    // still show everything. Re-check once the bars have updated.
    QTimer::singleShot(0, this, [this] {
        if (m_scroll->verticalScrollBar()->isVisible()
            || m_scroll->horizontalScrollBar()->isVisible()) {
            return;
        }
        if (m_overflowFlag != nullptr) {
            m_overflowFlag->hide();
        }
    });
    m_fitting = false;
}

void GroupContainerHost::redistribute()
{
    if (m_fitting || m_splitter->count() < 2) {
        return;
    }
    const QList<int> sizes = m_splitter->sizes();
    if (sizes.size() != m_splitter->count()) {
        return;
    }
    if (m_lastSizes.size() != sizes.size()) {
        m_lastSizes = sizes;
        m_userExtents = sizes;
        m_manual = true;
        return;
    }
    // Pin the child that grew; share what is left across all the others in
    // proportion to their previous sizes, so the whole group re-flows.
    int pinned = -1;
    int best = 0;
    for (int i = 0; i < sizes.size(); ++i) {
        const int delta = sizes.at(i) - m_lastSizes.at(i);
        if (delta > best) {
            best = delta;
            pinned = i;
        }
    }
    if (pinned < 0) {
        m_lastSizes = sizes;
        m_userExtents = sizes;
        m_manual = true;
        return;
    }
    // WD5Y overlay: anchored children hold their fixed width and are left out
    // of the share-out; the flexible children take up the rest.
    QList<bool> anchored;
    int anchoredTotal = 0;
    for (int i = 0; i < sizes.size(); ++i) {
        QWidget* w = m_splitter->widget(i);
        const bool fixed = w != nullptr && isAnchoredChild(w);
        anchored.append(fixed);
        if (fixed) { anchoredTotal += sizes.at(i); }
    }
    if (anchored.value(pinned, false)) {
        m_lastSizes = sizes;
        m_userExtents = sizes;
        m_manual = true;
        return;
    }
    int total = 0;
    for (int value : sizes) {
        total += value;
    }
    int otherSum = 0;
    for (int i = 0; i < m_lastSizes.size(); ++i) {
        if (i != pinned && !anchored.value(i, false)) {
            otherSum += m_lastSizes.at(i);
        }
    }
    const int remaining = total - sizes.at(pinned) - anchoredTotal;
    if (otherSum <= 0 || remaining <= 0) {
        m_lastSizes = sizes;
        m_userExtents = sizes;
        m_manual = true;
        return;
    }
    QList<int> targets(sizes.size(), 0);
    targets[pinned] = sizes.at(pinned);
    double running = 0;
    int assigned = 0;
    for (int i = 0; i < sizes.size(); ++i) {
        if (i == pinned) {
            continue;
        }
        if (anchored.value(i, false)) {
            targets[i] = sizes.at(i);
            continue;
        }
        running += double(m_lastSizes.at(i)) * remaining / otherSum;
        int target = qRound(running) - assigned;
        target = qMax(1, target);
        targets[i] = target;
        assigned += target;
    }
    int sum = 0;
    for (int value : targets) {
        sum += value;
    }
    if (sum != total) {
        for (int i = sizes.size() - 1; i >= 0; --i) {
            if (i != pinned && !anchored.value(i, false)) {
                targets[i] = qMax(1, targets.at(i) + total - sum);
                break;
            }
        }
    }
    m_fitting = true;
    m_splitter->setSizes(targets);
    m_fitting = false;
    m_lastSizes = targets;
    m_userExtents = targets;
    m_manual = true;
    emit extentsChanged();
}

} // namespace NereusSDR
