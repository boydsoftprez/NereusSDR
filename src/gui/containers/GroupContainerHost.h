#pragma once
// =================================================================
// src/gui/containers/GroupContainerHost.h  (NereusSDR)
// =================================================================
// NereusSDR-original. The content host of a Group container: a splitter
// that stacks child containers vertically or horizontally. When the
// children do not fit, the host scrolls along its orientation instead of
// squeezing them, so each child keeps its aspect and its items do not
// overlap.
// =================================================================

#include <QList>
#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

class QLabel;
class QResizeEvent;
class QScrollArea;
class QSplitter;

namespace NereusSDR {

class GroupContainerHost : public QWidget {
    Q_OBJECT
public:
    explicit GroupContainerHost(QWidget* parent = nullptr);

    void setOrientation(Qt::Orientation orientation);
    Qt::Orientation orientation() const;

    // Share the host's size across the children (proportional to their
    // natural sizes) when they fit. When they do not, keep their natural
    // sizes and scroll.
    void setFill(bool fill);
    bool fill() const { return m_fill; }

    // Places exactly these widgets, in order. Widgets no longer in the list
    // are removed (not deleted) so the manager can reparent them.
    void setContainers(const QList<QWidget*>& widgets);
    QList<QWidget*> containers() const;

    QList<int> extents() const;
    void setExtents(const QList<int>& extents);
    void refreshPaint();

    int contentMinimumWidth() const;
    int contentMinimumHeight() const;
    int preferredContentHeight() const;
    // Re-run the fit after the container has been laid out.
    void reflow();
    // The insertion index for a point in global coordinates.
    int insertionIndexAt(const QPoint& globalPos) const;

    void setArrangeActive(bool active);
    // A locked group cannot be re-split by dragging its handles.
    void setLocked(bool locked);

signals:
    void extentsChanged();

protected:
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    QSize minimumSizeHint() const override;

private:
    void refit();
    void redistribute();
    void updateOverflowFlag(bool overflow);

    QScrollArea* m_scroll{nullptr};
    QWidget* m_body{nullptr};
    QSplitter* m_splitter{nullptr};
    QLabel* m_overflowFlag{nullptr};
    QTimer m_settle;
    QList<int> m_lastSizes;
    QList<int> m_userExtents;
    QList<int> m_lastNaturalW;
    QList<int> m_lastNaturalH;
    QList<QWidget*> m_lastOrder;
    bool m_fill{true};
    bool m_fitting{false};
    bool m_manual{false};
    bool m_overflow{false};
    bool m_flagDismissed{false};
    int m_lastBodyW{-1};
    int m_lastBodyH{-1};
    QList<int> m_lastTargets;
    QElapsedTimer m_refitClock;
    int m_refitChanges{0};
    bool m_refitFrozen{false};
    int m_lastAppliedAlong{-1};
};

} // namespace NereusSDR
