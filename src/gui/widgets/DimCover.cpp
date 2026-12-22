// src/gui/widgets/DimCover.cpp
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-11-26 - Written: a see-through cover that dims a panel without a
//                 QGraphicsOpacityEffect. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
#include "DimCover.h"

#include <QChildEvent>
#include <QEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>

#include <algorithm>

namespace NereusSDR {

namespace {
const QString kCoverName = QStringLiteral("dimCover");
} // namespace

DimCover::DimCover(QWidget* target)
    : QWidget(target)
    , m_target(target)
{
    setObjectName(kCoverName);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_NoSystemBackground, true);
    setFocusPolicy(Qt::NoFocus);
    setGeometry(target->rect());
    target->installEventFilter(this);
    raise();
    show();
}

DimCover* DimCover::coverFor(const QWidget* target)
{
    if (target == nullptr) {
        return nullptr;
    }
    return target->findChild<DimCover*>(QString(), Qt::FindDirectChildrenOnly);
}

void DimCover::apply(QWidget* target, qreal opacity)
{
    if (target == nullptr) {
        return;
    }
    const qreal clamped = std::clamp(opacity, qreal(0.0), qreal(1.0));
    DimCover* cover = coverFor(target);
    if (clamped >= 1.0) {
        if (cover != nullptr) {
            // Gone at once, so coverFor() and the target's children no
            // longer see it; the object itself goes on the next loop pass.
            target->removeEventFilter(cover);
            cover->hide();
            cover->setParent(nullptr);
            cover->deleteLater();
        }
        return;
    }
    if (cover == nullptr) {
        cover = new DimCover(target);   // owned by target (Qt parent)
    }
    cover->setOpacity(clamped);
}

void DimCover::setOpacity(qreal opacity)
{
    if (qFuzzyCompare(m_opacity, opacity)) {
        return;
    }
    m_opacity = opacity;
    update();
}

bool DimCover::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_target) {
        switch (event->type()) {
        case QEvent::Resize:
            // Same event pass as the target's own resize: never a frame
            // with the cover a different size from its panel.
            setGeometry(m_target->rect());
            break;
        case QEvent::ChildAdded: {
            // A child added after the cover would sit over it, undimmed.
            auto* added = static_cast<QChildEvent*>(event);
            if (added->child() != this && added->child()->isWidgetType()) {
                raise();
            }
            break;
        }
        default:
            break;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void DimCover::paintEvent(QPaintEvent* event)
{
    if (m_target == nullptr) {
        return;
    }
    // What shows through an opacity effect is what is behind the target:
    // its parent's background. A target that colors its own Window role
    // (a badge's fill) would otherwise cover itself in its own color.
    const QWidget* under = m_target->parentWidget() != nullptr ? m_target->parentWidget() : m_target;
    QColor behind = under->palette().color(QPalette::Window);
    behind.setAlphaF(static_cast<float>(1.0 - m_opacity));
    QPainter painter(this);
    painter.fillRect(event->rect(), behind);
}

} // namespace NereusSDR
