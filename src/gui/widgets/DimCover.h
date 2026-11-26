// src/gui/widgets/DimCover.h
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-11-26 - Written: a see-through cover that dims a panel without a
//                 QGraphicsOpacityEffect, so a repaint inside the panel no
//                 longer re-renders the whole panel offscreen. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
#pragma once

#include <QWidget>

namespace NereusSDR {

// DimCover - dims a widget the way QGraphicsOpacityEffect did, without one.
//
// An opacity effect draws its widget into an offscreen pixmap on every
// repaint of anything inside it (QWidget::render), then blends that pixmap
// at the opacity. Over a uniform background the same picture comes from
// painting the background color over the widget at alpha (1 - opacity):
//   shown = opacity * widget + (1 - opacity) * background
// which is what DimCover does, with one fillRect and no offscreen pass.
//
// The cover is a child of its target, always the target's full rect,
// raised above the target's other children, and transparent for the mouse,
// so clicks and tooltips reach the widgets under it. The color is the
// palette Window color of the target's parent (what an opacity effect let
// show through), or the target's own when it has none, read at paint time
// so a theme change follows.
class DimCover : public QWidget {
    Q_OBJECT

public:
    // Dims target to opacity (clamped to [0, 1]). An opacity of 1 removes
    // any cover. Applying again updates the one cover the target has.
    static void apply(QWidget* target, qreal opacity);

    // The cover target carries, or nullptr when it is not dimmed.
    static DimCover* coverFor(const QWidget* target);

    qreal opacity() const { return m_opacity; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    explicit DimCover(QWidget* target);

    void setOpacity(qreal opacity);

    QWidget* m_target{nullptr};
    qreal m_opacity{1.0};
};

} // namespace NereusSDR
