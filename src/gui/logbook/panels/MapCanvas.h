// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original map of the station logbook.
#pragma once

#include "core/logbook/LogTypes.h"
#include "core/logbook/SpotRanking.h"
#include "gui/NereusGuiExport.h"

#include <QPainterPath>
#include <QPixmap>
#include <QWidget>

#include <optional>

class QPushButton;

namespace NereusSDR {

// The map itself: draws what MapPanel gives it, and says what was clicked. It
// is moved by dragging or the arrow keys, and made larger with the wheel, its
// two buttons or + and -. What is in the middle stays there when it is resized.
//
// The world goes on at the sides: a map wider than the world has it more than
// once, and every copy can be clicked. Beyond the poles there is only sea.
class NEREUS_GUI_EXPORT MapCanvas final : public QWidget {
    Q_OBJECT
public:
    struct Options {
        bool beam{false}; // Beam headings, when home is known. Otherwise the world.
        bool paths{true};
        bool grids{false};
        bool night{true};
        bool spots{true};
        bool byConfirmed{false}; // Otherwise by band.
        bool operator==(const Options&) const = default;
    };
    struct Spot {
        int index{-1};
        GeoPosition position;
        QString words; // Callsign, frequency and mode, and what it would be.
        SpotNeed need{SpotNeed::Worked};
        bool operator==(const Spot& other) const
        {
            return index == other.index && need == other.need && words == other.words
                && position.latitudeDeg == other.position.latitudeDeg && position.longitudeDeg == other.position.longitudeDeg;
        }
    };
    struct Chosen {
        QString callsign;
        GeoPosition position;
        bool fromGrid{true};
        QDateTime utc;
    };

    explicit MapCanvas(QWidget* parent = nullptr);

    const Options& options() const { return m_options; }
    void setOptions(const Options& options);
    void setHome(const std::optional<GeoPosition>& home);
    void setPlaces(const LogPlaces& places);
    void setSpots(const QVector<Spot>& spots);
    const QVector<Spot>& spots() const { return m_spots; }
    void setChosen(const QVector<Chosen>& contacts);
    const QVector<Chosen>& chosen() const { return m_chosen; }
    // For day and night. One chosen contact shows its own time instead.
    void setNow(const QDateTime& utc);
    // Only what was worked until then, with words in the corner. Nothing for all.
    void setReplay(const std::optional<qint64>& untilUtc, const QString& words = {});

    void resetView();
    void zoomBy(double factor) { zoomAt(area().center(), factor); }
    double zoom() const { return m_zoom; }
    // Moves the map when none of these can be seen.
    void bringIntoView(const QVector<GeoPosition>& points);
    // Where a point is in this widget now, in the copy of the world nearest to
    // the middle, and what there is at one.
    QPointF screen(const GeoPosition& at) const;
    QStringList placesAt(const QPointF& at) const; // Named as in LogPlace::at.
    std::optional<int> spotAt(const QPointF& at) const;
    // How many dots are drawn now.
    int dots() const;
    // As last painted: where the chosen callsigns and the key to the colors are.
    const QVector<QRectF>& nameRooms() const { return m_nameRooms; }
    const QRectF& keyRoom() const { return m_keyRoom; }

signals:
    void placesClicked(const QStringList& places, const QPoint& globalAt);
    void spotClicked(int index);
    void emptyClicked();

protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    bool isBeam() const { return m_options.beam && m_home; }
    bool isSmall() const;
    QRectF area() const; // Of the map when it is not made larger.
    // Pixels for one unit of MapGeometry's beam or flat map.
    double scale() const;
    QPointF project(const GeoPosition& at) const;
    // In the copy of the world that the middle is in.
    QPointF place(const GeoPosition& at) const;
    double worldWidth() const { return 360 * scale(); } // Not of the beam map.
    // How far to the right each copy that can be seen is, with `around` pixels
    // to spare. The beam map is there once.
    QVector<double> copies(double around) const;
    // From a point in this widget to the nearest copy of a place.
    double distance(const GeoPosition& from, const QPointF& to) const;
    std::optional<GeoPosition> unproject(const QPointF& screen) const;
    void keepInView();
    void zoomAt(const QPointF& at, double factor);
    void moveBy(const QPointF& pixels);
    void redraw();
    bool isShown(const LogPlace& place) const { return !m_until || place.firstUtc <= *m_until; }
    QColor colourOf(const LogPlace& place) const;
    QDateTime sunTime() const;

    QPointF zero() const; // Where the map's own 0, 0 is.
    void clipToBeam(QPainter& p) const;
    QRectF drawnPart(const QPainter& p) const; // All of it, or what the painter is clipped to.
    void drawGround(QPainter& p) const;   // Sea, land and night.
    void drawContacts(QPainter& p) const; // And the grid squares.
    void drawNight(QPainter& p) const;
    void drawGrids(QPainter& p) const;
    void drawPath(QPainter& p, const GeoPosition& to, int steps) const;
    void drawOver(QPainter& p);
    void drawNames(QPainter& p); // Of the chosen contacts, last.
    QRectF drawKey(QPainter& p) const; // Returns where it is.
    QString wordsAt(const QPointF& at) const;

    Options m_options;
    std::optional<GeoPosition> m_home;
    QPainterPath m_beamLand, m_beamStates; // For m_home.
    LogPlaces m_places;
    QVector<Spot> m_spots;
    QVector<Chosen> m_chosen;
    QDateTime m_now;
    std::optional<qint64> m_until;
    QString m_untilWords;

    // In the units of the map that is shown. Until the operator moves it, the
    // middle is chosen for the size.
    QPointF m_middle;
    double m_zoom{1};
    bool m_moved{false};

    QPixmap m_drawn; // Everything but what drawOver() adds. Null when it has to be drawn again.
    QVector<QRectF> m_nameRooms;
    QVector<QRectF> m_wordRooms; // Headings and the words in the corner.
    QRectF m_keyRoom;
    QPixmap m_ground; // The same without contacts, kept while the log is replayed.
    QPointF m_pressedAt, m_draggedAt;
    bool m_pressed{false}, m_dragging{false};
    QPushButton* m_larger;
    QPushButton* m_smaller;
};

} // namespace NereusSDR
