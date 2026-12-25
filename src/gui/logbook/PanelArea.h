// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#pragma once

#include "gui/NereusGuiExport.h"

#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include <functional>
#include <optional>

class QLabel;
class QMenu;
class QScrollArea;

namespace NereusSDR {

class LogbookPanel;
using PanelFactory = std::function<LogbookPanel*(QWidget* parent)>;

// Panels side by side in columns, with a divider between any two neighbors.
// Each can be dragged to another place, resized, made to fill the area, closed
// and shown again, with the mouse or from its menu.
//
// No panel is ever smaller than its usableMinimum(). Where all of them together
// do not fit, the area scrolls, and a divider that has no room to give makes
// the area longer instead of being stuck.
class NEREUS_GUI_EXPORT PanelArea : public QWidget {
    Q_OBJECT
public:
    enum class Side { Left, Right, Above, Below };

    explicit PanelArea(QWidget* parent = nullptr);
    ~PanelArea() override;

    // The panel itself is made when it is first shown, and kept from then on.
    void addKind(const QString& id, const QString& title, PanelFactory make);
    bool hasKind(const QString& id) const { return m_kinds.contains(id); }

    // Panels that are in another window for now. They keep their place in every
    // layout and are not seen, and nothing here changes them.
    void setAway(const QSet<QString>& ids);

    // Of a panel, not of this widget.
    using QWidget::close;
    using QWidget::show;
    void show(const QString& id);
    void close(const QString& id);
    void fill(const QString& id); // Again for the size it had.
    bool isInUse(const QString& id) const;
    QString filling() const { return m_filling; }
    // Beside, or above or below, a panel that is in use.
    void movePanel(const QString& id, const QString& target, Side side);
    // By this many pixels, with a minus sign for smaller. False when there is no room.
    bool resizePanel(const QString& id, Qt::Orientation direction, int by);
    // The panel, once it has been shown. Null until then.
    LogbookPanel* panel(const QString& id) const;
    // Everything above, by keyboard. The caller owns it.
    QMenu* menuFor(const QString& id, QWidget* parent);

    // {"columns":[{"width","tall","panels":[{"id","height"}]}],"wide"}. Widths
    // are shares of all columns, and heights of the column. "wide" and "tall"
    // say how many times longer than the area it is, and are left out for 1.
    // Panels that this version does not have keep their place and are not seen.
    QJsonObject arrangement() const;
    // False, and nothing changes, when it is not one.
    bool setArrangement(const QJsonObject& json);

    // Off until something takes the panels that are sent there. It has to
    // connect to sendToMainWindow(), and calls show() to put one back.
    void setMainWindowTakesPanels(bool takes);

signals:
    void panelMade(NereusSDR::LogbookPanel* panel);
    void sendToMainWindow(const QString& id);
    void arrangementChanged(); // By the operator, once each time.

protected:
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private:
    class Frame;
    class Header;
    class Divider;

    struct Place {
        QString id;
        double height{1};
        bool operator==(const Place&) const = default;
    };
    struct Column {
        double width{1};
        double tall{1};
        QVector<Place> panels;
        bool operator==(const Column&) const = default;
    };
    struct Kind {
        QString title;
        PanelFactory make;
        Frame* frame{nullptr}; // Made when first shown.
    };
    // Where a line of columns or panels has its parts, as they are on screen.
    struct Line {
        QVector<int> parts; // Which column, or which panel of it.
        QVector<int> sizes;
        QVector<int> least;
        int view{0}; // What is on screen at once.
        int room{0}; // What they have to cover: more, where another column is longer.
    };
    struct Drop {
        QString target;
        Side side;
        QRect mark;
    };

    static QVector<int> share(int total, const QVector<double>& shares, const QVector<int>& least);
    // The sizes after a divider is moved, or a part made larger. Empty for no change.
    static QVector<int> moved(const Line& line, int before, int by);
    static QVector<int> resized(const Line& line, int part, int by);

    std::optional<QPoint> find(const QString& id) const; // x the column, y the place in it.
    bool take(QVector<Column>& columns, const QString& id) const;
    bool isHere(const QString& id) const { return hasKind(id) && !m_away.contains(id); }
    bool isSeen(const QString& id) const;
    // Of the columns, or of the panels in one. Null for a panel that is not seen.
    const Line* lineOf(const QString& id, Qt::Orientation direction, int& part) const;
    void measure(const QSize& room, QSize& needed);
    // `column` is -1 for the columns themselves.
    void keepSizes(int column, const QVector<int>& sizes);
    Frame* frameOf(const QString& id);
    void changedByOperator();
    void place();
    QString words() const;
    std::optional<Drop> dropAt(const QString& id, const QPoint& globalAt) const;
    void dragPanel(const QString& id, const QPoint& globalAt);
    void dropPanel(const QString& id, const QPoint& globalAt);
    // Why a panel cannot be made larger or smaller. Empty when it can.
    QString resizeReason(const QString& id, Qt::Orientation direction, int by) const;
    bool eventFilter(QObject* watched, QEvent* event) override;

    QHash<QString, Kind> m_kinds;
    QVector<Column> m_columns;
    double m_wide{1};
    QString m_filling;
    QSet<QString> m_away;
    bool m_mainWindowTakes{false};
    bool m_placing{false};
    // As placed last, for the dividers and for resizing.
    Line m_columnLine;
    QHash<int, Line> m_panelLines; // By column.

    QScrollArea* m_scroll;
    QWidget* m_board;    // Holds the frames and the dividers.
    QWidget* m_dropMark; // Where a dragged panel would go.
    QLabel* m_words;     // Instead of panels, when there are none.
    QVector<Divider*> m_dividers;
};

} // namespace NereusSDR
