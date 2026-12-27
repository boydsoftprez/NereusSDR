// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original map of the station logbook.
#include "MapCanvas.h"

#include "MapOutlines.h"
#include "SpotLook.h"
#include "core/QrzBeam.h"
#include "core/logbook/MapGeometry.h"
#include "gui/StyleConstants.h"
#include "gui/logbook/BandColours.h"
#include "gui/styles/WorkspacePreview.h"

#include <QApplication>
#include <QKeyEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QPainter>
#include <QPushButton>
#include <QSet>
#include <QTextDocument>
#include <QTimeZone>
#include <QToolTip>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace NereusSDR {
namespace {

constexpr double kMostZoom = 20;
constexpr double kZoomStep = 1.5;
constexpr double kEdgeForDegrees = 26; // Around the beam map, for the headings.
constexpr double kEdgeWhenSmall = 19;
constexpr int kKeyHeight = 40;
constexpr int kSmall = 240; // Lower than this there is no room for the whole key.
// The world fills the width, unless that left less than this from north to south.
constexpr double kLeastLatitudes = 130;
constexpr double kUsualMiddle = 15; // North, where most stations are.
constexpr int kMostPaths = 900;
constexpr double kDot = 2.6;
constexpr int kMostNames = 9; // As many chosen dots, or more, have no names.
constexpr double kReach = 9;    // Of the pointer, in pixels.
constexpr double kSameSpot = 3; // Dots this close cannot be told apart.
constexpr double kSpotRing = 7;
constexpr double kDarkest = 0.5;
constexpr double kTwilight = 0.208; // The sine of 12 degrees.
// Past this part of the way around the Earth a field is too stretched to read.
constexpr double kFarFields = 0.88;

constexpr QColor kConfirmed{111, 207, 124};
constexpr QColor kNotConfirmed{109, 159, 196};
constexpr QColor kAround{7, 9, 13};

// As the key and the pointer name them.
struct NeedWords {
    SpotNeed need;
    const char* words;
};
constexpr NeedWords kNeeds[] = {
    {SpotNeed::NewCountry, QT_TRANSLATE_NOOP("NereusSDR::MapCanvas", "New country")},
    {SpotNeed::NewOnBand, QT_TRANSLATE_NOOP("NereusSDR::MapCanvas", "New on band")},
    {SpotNeed::NewForMode, QT_TRANSLATE_NOOP("NereusSDR::MapCanvas", "New for mode")},
    {SpotNeed::NotConfirmed, QT_TRANSLATE_NOOP("NereusSDR::MapCanvas", "Country not confirmed")},
    {SpotNeed::Worked, QT_TRANSLATE_NOOP("NereusSDR::MapCanvas", "Worked before")},
};

QFont sized(QFont font, int px, bool bold = false)
{
    font.setPixelSize(px);
    font.setWeight(bold ? QFont::DemiBold : QFont::Normal);
    return font;
}

QColor faint(QColor colour, double part)
{
    colour.setAlphaF(part);
    return colour;
}

} // namespace

MapCanvas::MapCanvas(QWidget* parent) : QWidget(parent), m_now(QDateTime::currentDateTimeUtc())
{
    setObjectName(QStringLiteral("logbookMapCanvas"));
    setAccessibleName(tr("Map of contacts"));
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    const auto button = [this](const QString& name, const QString& sign, const QString& words, double factor) {
        auto* out = new QPushButton(sign, this);
        out->setObjectName(name);
        out->setToolTip(words);
        out->setAccessibleName(words);
        out->setStyleSheet(WorkspacePreview::lookQss(QString::fromLatin1(Style::kButtonStyle), out)
                           + QStringLiteral("QPushButton { padding: 0px; }"));
        out->resize(24, 24);
        out->setFocusPolicy(Qt::TabFocus);
        connect(out, &QPushButton::clicked, this, [this, factor] { zoomBy(factor); });
        return out;
    };
    m_larger = button(QStringLiteral("mapZoomIn"), QStringLiteral("+"), tr("Zoom in"), kZoomStep);
    m_smaller = button(QStringLiteral("mapZoomOut"), QStringLiteral("−"), tr("Zoom out"), 1 / kZoomStep);
    resetView();
}

// ---- what it shows ---------------------------------------------------------

void MapCanvas::setOptions(const Options& options)
{
    if (options == m_options) { return; }
    const bool wasBeam = isBeam();
    m_options = options;
    if (isBeam() != wasBeam) { resetView(); }
    redraw();
}

void MapCanvas::setHome(const std::optional<GeoPosition>& home)
{
    const bool same = home.has_value() == m_home.has_value()
        && (!home || (home->latitudeDeg == m_home->latitudeDeg && home->longitudeDeg == m_home->longitudeDeg));
    if (same) { return; }
    const bool wasBeam = isBeam();
    m_home = home;
    m_beamLand = home ? MapOutlines::shared().beamLand(*home) : QPainterPath();
    m_beamStates = home ? MapOutlines::shared().beamStates(*home) : QPainterPath();
    if (wasBeam || isBeam()) { resetView(); }
    redraw();
}

void MapCanvas::setPlaces(const LogPlaces& places)
{
    m_places = places;
    setAccessibleDescription(tr("%n contact(s)", nullptr, static_cast<int>(places.total)));
    redraw();
}

void MapCanvas::setSpots(const QVector<Spot>& spots)
{
    m_spots = spots;
    // The most wanted are drawn last, on top.
    std::stable_sort(m_spots.begin(), m_spots.end(), [](const Spot& a, const Spot& b) { return a.need > b.need; });
    update();
}

void MapCanvas::setChosen(const QVector<Chosen>& contacts)
{
    const QDateTime before = sunTime();
    m_chosen = contacts;
    if (m_options.night && sunTime() != before) { redraw(); }
    update();
}

void MapCanvas::setNow(const QDateTime& utc)
{
    m_now = utc;
    if (m_options.night) { redraw(); }
}

void MapCanvas::setReplay(const std::optional<qint64>& untilUtc, const QString& words)
{
    if (untilUtc == m_until && words == m_untilWords) { return; }
    const int before = dots();
    m_until = untilUtc;
    m_untilWords = words;
    // Later never shows fewer, so as many are the same ones.
    if (dots() != before) { m_drawn = {}; }
    if (!m_until) { m_ground = {}; }
    update();
}

int MapCanvas::dots() const
{
    return static_cast<int>(std::count_if(m_places.rows.cbegin(), m_places.rows.cend(),
                                          [this](const LogPlace& place) { return isShown(place); }));
}

QDateTime MapCanvas::sunTime() const { return m_chosen.size() == 1 ? m_chosen.first().utc : m_now; }

void MapCanvas::redraw()
{
    m_drawn = {};
    m_ground = {};
    update();
}

QColor MapCanvas::colourOf(const LogPlace& place) const
{
    if (m_options.byConfirmed) { return place.confirmed ? kConfirmed : kNotConfirmed; }
    return bandColour(place.band);
}

// ---- where things are ------------------------------------------------------

bool MapCanvas::isSmall() const { return height() < kSmall; }

QRectF MapCanvas::area() const
{
    // Below it is the key to the colors, which must not cover contacts.
    return QRectF(0, 0, width(), isSmall() ? height() : height() - kKeyHeight);
}

double MapCanvas::scale() const
{
    const QRectF room = area();
    if (isBeam()) {
        const double edge = isSmall() ? kEdgeWhenSmall : kEdgeForDegrees;
        return std::max(8.0, std::min(room.width(), room.height()) / 2 - edge) * m_zoom;
    }
    return std::max(0.1, std::min(room.width() / 360, room.height() / kLeastLatitudes)) * m_zoom;
}

QPointF MapCanvas::project(const GeoPosition& at) const
{
    return isBeam() ? MapGeometry::beam(*m_home, at) : MapGeometry::flat(at);
}

QPointF MapCanvas::place(const GeoPosition& at) const
{
    return (project(at) - m_middle) * scale() + area().center();
}

QPointF MapCanvas::screen(const GeoPosition& at) const
{
    const QPointF here = place(at);
    if (isBeam()) { return here; }
    const double middle = area().center().x();
    return {middle + std::remainder(here.x() - middle, worldWidth()), here.y()};
}

QVector<double> MapCanvas::copies(double around) const
{
    if (isBeam()) { return {0}; }
    const double wide = worldWidth();
    const double left = area().center().x() - (180 + m_middle.x()) * scale(); // Of the copy the middle is in.
    QVector<double> out;
    for (int i = static_cast<int>(std::ceil((-around - wide - left) / wide)); left + i * wide < width() + around; ++i) {
        // One that only touches the edge is not to be seen.
        if (left + (i + 1) * wide > 0.5 - around && left + i * wide < width() + around - 0.5) { out.append(i * wide); }
    }
    return out;
}

double MapCanvas::distance(const GeoPosition& from, const QPointF& to) const
{
    QPointF off = place(from) - to;
    if (!isBeam()) { off.setX(std::remainder(off.x(), worldWidth())); }
    return std::hypot(off.x(), off.y());
}

std::optional<GeoPosition> MapCanvas::unproject(const QPointF& screen) const
{
    const QPointF at = (screen - area().center()) / scale() + m_middle;
    if (isBeam()) { return MapGeometry::beamPosition(*m_home, at); }
    // The sea beyond a pole is as dark as the pole.
    return GeoPosition{std::clamp(-at.y(), -90.0, 90.0), std::remainder(at.x(), 360.0)};
}

void MapCanvas::keepInView()
{
    if (isBeam()) {
        if (!m_moved) { m_middle = {}; }
        const double out = std::hypot(m_middle.x(), m_middle.y());
        if (out > 1) { m_middle /= out; }
        return;
    }
    const double halfHigh = area().height() / scale() / 2;
    if (!m_moved) { m_middle = {0, -kUsualMiddle}; }
    const auto within = [](double at, double room) { return room <= 0 ? 0.0 : std::clamp(at, -room, room); };
    // There is always more of the world to the east and the west.
    m_middle = {std::remainder(m_middle.x(), 360.0), within(m_middle.y(), 90 - halfHigh)};
}

void MapCanvas::bringIntoView(const QVector<GeoPosition>& points)
{
    constexpr double kFromEdge = 12;
    const QRectF room = area().adjusted(kFromEdge, kFromEdge, -kFromEdge, -kFromEdge);
    const auto seen = [&] {
        return points.isEmpty() || std::any_of(points.cbegin(), points.cend(), [&](const GeoPosition& at) { return room.contains(screen(at)); });
    };
    if (seen()) { return; }
    m_middle = project(points.first());
    m_moved = true;
    keepInView();
    redraw();
}

void MapCanvas::resetView()
{
    m_zoom = 1;
    m_moved = false;
    keepInView();
    m_smaller->setEnabled(false);
    m_larger->setEnabled(true);
    redraw();
}

void MapCanvas::zoomAt(const QPointF& at, double factor)
{
    const double zoom = std::clamp(m_zoom * factor, 1.0, kMostZoom);
    if (zoom == m_zoom) { return; }
    if (zoom == 1.0) {
        resetView();
        return;
    }
    // What is under the pointer stays under it.
    const QPointF away = at - area().center();
    const QPointF under = away / scale() + m_middle;
    m_zoom = zoom;
    m_middle = under - away / scale();
    m_moved = true;
    keepInView();
    m_smaller->setEnabled(true);
    m_larger->setEnabled(m_zoom < kMostZoom);
    redraw();
}

void MapCanvas::moveBy(const QPointF& pixels)
{
    const QPointF before = m_middle;
    m_middle -= pixels / scale();
    m_moved = true;
    keepInView();
    if (!m_dragging || m_drawn.isNull()) {
        redraw();
        return;
    }
    // The picture goes along with the pointer, and only what comes in at its edges is drawn.
    QPointF by = before - m_middle;
    if (!isBeam()) { by.setX(std::remainder(by.x(), 360.0)); }
    by *= scale() * m_drawn.devicePixelRatio();
    const QPoint whole = by.toPoint();
    if (QPointF off = by - whole; std::hypot(off.x(), off.y()) > 0.01) { // It would lie between two pixels.
        redraw();
        return;
    }
    m_ground = {};
    QRegion bare;
    m_drawn.scroll(whole.x(), whole.y(), m_drawn.rect(), &bare);
    const double k = m_drawn.devicePixelRatio();
    for (const QRect& part : bare) {
        QPainter p(&m_drawn);
        p.setRenderHint(QPainter::Antialiasing);
        p.setClipRect(QRectF(part.x() / k, part.y() / k, part.width() / k, part.height() / k));
        p.fillRect(rect(), kAround);
        drawGround(p);
        drawContacts(p);
    }
    update();
}

void MapCanvas::resizeEvent(QResizeEvent*)
{
    keepInView();
    m_drawn = {};
    m_ground = {};
    m_larger->move(width() - m_larger->width() - 8, 8);
    // Side by side over the Arctic when the map is low.
    m_smaller->move(m_larger->geometry().bottomLeft() + QPoint(0, 3));
    if (isSmall()) {
        m_smaller->move(m_larger->pos());
        m_larger->move(m_smaller->x() - m_larger->width() - 3, m_larger->y());
    }
}

// ---- drawing ---------------------------------------------------------------

void MapCanvas::paintEvent(QPaintEvent*)
{
    if (m_drawn.isNull()) {
        if (m_ground.isNull()) {
            m_ground = QPixmap(size() * devicePixelRatioF());
            m_ground.setDevicePixelRatio(devicePixelRatioF());
            m_ground.fill(kAround);
            QPainter ground(&m_ground);
            ground.setRenderHint(QPainter::Antialiasing);
            drawGround(ground);
        }
        m_drawn = m_ground;
        if (!m_until) { m_ground = {}; } // Only the replay draws on the same one again.
        QPainter map(&m_drawn);
        map.setRenderHint(QPainter::Antialiasing);
        drawContacts(map);
    }
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.drawPixmap(0, 0, m_drawn);
    drawOver(p);
    m_keyRoom = drawKey(p); // Over the rings and paths, so that it can be read.
    drawNames(p);
    if (hasFocus()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(faint(MapColours::kHome, 0.6));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
    }
}

QPointF MapCanvas::zero() const { return area().center() - m_middle * scale(); }

void MapCanvas::clipToBeam(QPainter& p) const
{
    QPainterPath edge;
    edge.addEllipse(zero(), scale(), scale());
    p.setClipPath(edge, p.hasClipping() ? Qt::IntersectClip : Qt::ReplaceClip);
}

void MapCanvas::drawGround(QPainter& p) const
{
    const double k = scale();
    const QPointF zero = this->zero();
    const MapOutlines& outlines = MapOutlines::shared();
    const QVector<double> worlds = copies(0);
    p.save();
    if (isBeam()) {
        QPainterPath edge;
        edge.addEllipse(zero, k, k);
        p.fillPath(edge, MapColours::kSea);
        clipToBeam(p);
    } else {
        p.fillRect(rect(), MapColours::kSea);
    }
    for (const double right : worlds) {
        const QTransform there(k, 0, 0, k, zero.x() + right, zero.y());
        p.fillPath(there.map(isBeam() ? m_beamLand : outlines.flatLand()), MapColours::kLand);
        p.setPen(QPen(MapColours::kStates, 0.7));
        p.drawPath(there.map(isBeam() ? m_beamStates : outlines.flatStates()));
    }
    if (m_options.night) { drawNight(p); }
    p.restore();
}

void MapCanvas::drawContacts(QPainter& p) const
{
    if (m_options.grids) {
        p.save();
        if (isBeam()) { clipToBeam(p); }
        drawGrids(p);
        p.restore();
    }
    p.setBrush(Qt::NoBrush);
    if (isBeam()) {
        p.setPen(QPen(MapColours::kLine, 1));
        for (const double part : {0.25, 0.5, 0.75, 1.0}) { p.drawEllipse(zero(), scale() * part, scale() * part); }
    }

    QVector<const LogPlace*> shown;
    for (const LogPlace& row : m_places.rows) {
        if (isShown(row)) { shown.append(&row); }
    }
    if (m_options.paths && m_home) {
        // One to each place, in the color of the newest contact there.
        QVector<const LogPlace*> ends;
        QSet<QString> seen;
        for (auto it = shown.crbegin(); it != shown.crend() && ends.size() < kMostPaths; ++it) {
            if (seen.contains((*it)->at)) { continue; }
            seen.insert((*it)->at);
            ends.append(*it);
        }
        const double strength = ends.size() > 250 ? 0.16 : 0.5;
        for (auto it = ends.crbegin(); it != ends.crend(); ++it) {
            p.setPen(QPen(faint(colourOf(**it), strength), 0.9));
            drawPath(p, (*it)->position, 24);
        }
    }
    const QRectF seen = drawnPart(p).adjusted(-8, -8, 8, 8);
    const QVector<double> around = copies(8);
    for (const LogPlace* const row : std::as_const(shown)) {
        const QPointF first = place(row->position);
        const QColor colour = colourOf(*row);
        // A place with more contacts is a little larger.
        const double radius = kDot + std::min(3.0, std::log10(row->contacts) * 1.3);
        p.setPen(row->isCountry() ? QPen(colour, 1.5) : QPen(Qt::NoPen));
        p.setBrush(row->isCountry() ? QBrush(Qt::NoBrush) : QBrush(colour));
        const double size = radius + (row->isCountry() ? 1 : 0);
        for (const double right : around) {
            const QPointF at = first + QPointF(right, 0);
            if (seen.contains(at)) { p.drawEllipse(at, size, size); }
        }
    }
}

void MapCanvas::drawNight(QPainter& p) const
{
    // Drawn small and stretched, as it has no sharp edges.
    constexpr int kPart = 4;
    QImage shade(width() / kPart + 1, height() / kPart + 1, QImage::Format_ARGB32_Premultiplied);
    const GeoPosition sun = MapGeometry::dayNight(sunTime());
    for (int y = 0; y < shade.height(); ++y) {
        auto* const line = reinterpret_cast<QRgb*>(shade.scanLine(y));
        for (int x = 0; x < shade.width(); ++x) {
            const std::optional<GeoPosition> at = unproject({(x + 0.5) * kPart, (y + 0.5) * kPart});
            // Outside the map it is cut off, and must not brighten its edge.
            const double height = at ? MapGeometry::sunHeight(sun, *at) : -1.0;
            line[x] = qRgba(0, 0, 0, qRound(255 * kDarkest * std::clamp(-height / kTwilight, 0.0, 1.0)));
        }
    }
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRectF(0, 0, shade.width() * kPart, shade.height() * kPart), shade);
    p.restore();
}

void MapCanvas::drawGrids(QPainter& p) const
{
    const auto outline = [this](const MapGeometry::GridSquare& square, int parts) {
        QPolygonF out;
        const auto side = [&](double lon, double lat, double dLon, double dLat) {
            for (int i = 0; i < parts; ++i) {
                out << place({lat + dLat * i / parts, lon + dLon * i / parts});
            }
        };
        side(square.west, square.south, 0, square.height);
        side(square.west, square.south + square.height, square.width, 0);
        side(square.west + square.width, square.south + square.height, 0, -square.height);
        side(square.west + square.width, square.south, -square.width, 0);
        return out;
    };
    const QVector<double> worlds = copies(0);
    const auto draw = [&p, &worlds](const QPolygonF& shape) {
        for (const double right : worlds) { p.drawPolygon(shape.translated(right, 0)); }
    };
    const auto readable = [this](const MapGeometry::GridSquare& square) {
        const QPointF at = project(square.middle());
        return !isBeam() || std::hypot(at.x(), at.y()) < kFarFields;
    };
    QHash<QString, bool> worked; // Squares, and whether they are confirmed.
    QHash<QString, bool> fields;
    for (const LogPlace& row : m_places.rows) {
        if (row.isCountry() || !isShown(row)) { continue; }
        bool& square = worked[row.at.left(4)];
        square = square || row.confirmed;
        fields.insert(row.at.left(2), true);
    }
    const auto label = [&p, &worlds, this](const MapGeometry::GridSquare& square, const QString& name, int px, double strength) {
        p.setFont(sized(font(), px));
        p.setPen(faint(Qt::white, strength));
        const QPointF at = place(square.middle());
        for (const double right : worlds) { p.drawText(QRectF(at.x() + right - 40, at.y() - 10, 80, 20), Qt::AlignCenter, name); }
    };
    p.setPen(Qt::NoPen);
    for (auto it = worked.cbegin(); it != worked.cend(); ++it) {
        const auto square = MapGeometry::gridSquare(it.key());
        if (square) {
            p.setBrush(faint(it.value() ? kConfirmed : kNotConfirmed, 0.45));
            draw(outline(*square, 1));
        }
    }
    p.setBrush(Qt::NoBrush);
    for (char16_t across = u'A'; across <= u'R'; ++across) {
        for (char16_t up = u'A'; up <= u'R'; ++up) {
            const auto field = MapGeometry::gridSquare(QString(QChar(across)) + QChar(up));
            if (!field || !readable(*field)) { continue; }
            p.setPen(QPen(faint(Qt::white, 0.12), 0.8));
            draw(outline(*field, isBeam() ? 6 : 1));
        }
    }
    // Names only where there is room for them.
    const double degree = isBeam() ? scale() / 180 : scale();
    if (degree * 2 > 34) {
        for (auto it = worked.cbegin(); it != worked.cend(); ++it) {
            const auto square = MapGeometry::gridSquare(it.key());
            if (square) { label(*square, it.key(), 11, 0.85); }
        }
    } else if (degree * 10 > 14) {
        for (auto it = fields.cbegin(); it != fields.cend(); ++it) {
            const auto field = MapGeometry::gridSquare(it.key());
            if (field && readable(*field)) { label(*field, it.key(), 11, 0.7); }
        }
    }
}

QRectF MapCanvas::drawnPart(const QPainter& p) const
{
    return p.hasClipping() ? p.clipBoundingRect() : rect().toRectF();
}

void MapCanvas::drawPath(QPainter& p, const GeoPosition& to, int steps) const
{
    if (isBeam()) {
        p.drawLine(place(*m_home), place(to));
        return;
    }
    const QVector<double> worlds = copies(0);
    const QRectF part = drawnPart(p);
    for (const QVector<GeoPosition>& piece : MapGeometry::path(*m_home, to, steps)) {
        QPolygonF line;
        for (const GeoPosition& at : piece) { line << place(at); }
        const QRectF around = line.boundingRect().adjusted(-3, -3, 3, 3); // With the line's own width.
        for (const double right : worlds) {
            if (around.translated(right, 0).intersects(part)) { p.drawPolyline(line.translated(right, 0)); }
        }
    }
}

void MapCanvas::drawOver(QPainter& p)
{
    m_wordRooms.clear();
    const QVector<double> around = copies(kSpotRing + 2);
    if (m_options.spots && !m_until) {
        p.setBrush(Qt::NoBrush);
        for (const Spot& spot : m_spots) {
            p.setPen(QPen(needColour(spot.need), 2));
            for (const double right : around) { p.drawEllipse(place(spot.position) + QPointF(right, 0), kSpotRing, kSpotRing); }
        }
    }
    for (const Chosen& contact : m_chosen) {
        p.setPen(QPen(faint(MapColours::kChosen, 0.95), 2.2));
        p.setBrush(Qt::NoBrush);
        if (m_home) { drawPath(p, contact.position, 64); }
        p.setBrush(contact.fromGrid ? QBrush(MapColours::kChosen) : QBrush(kAround));
        const QPointF first = place(contact.position);
        for (const double right : around) { p.drawEllipse(first + QPointF(right, 0), 5, 5); }
    }
    if (m_home) {
        p.setPen(QPen(MapColours::kHome, 2));
        p.setBrush(MapColours::kChosen);
        for (const double right : around) { p.drawEllipse(place(*m_home) + QPointF(right, 0), 4, 4); }
    }
    if (isBeam()) {
        p.setPen(MapColours::kWords);
        p.setFont(sized(font(), 12));
        const double k = scale() + (isSmall() ? 10 : 13);
        const QPointF zero = this->zero();
        for (int heading = 0; heading < 360; heading += isSmall() ? 90 : 30) {
            const double angle = qDegreesToRadians(static_cast<double>(heading));
            const QPointF at = zero + QPointF(std::sin(angle), -std::cos(angle)) * k;
            const QRectF room(at.x() - 20, at.y() - 9, 40, 18);
            p.drawText(room, Qt::AlignCenter, tr("%1°").arg(heading));
            m_wordRooms.append(room.adjusted(6, 1, -6, -1));
        }
    }
    QString corner = m_untilWords;
    if (corner.isEmpty() && m_options.night && m_chosen.size() == 1) {
        corner = tr("Day and night at %1 UTC").arg(sunTime().toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
    }
    if (!corner.isEmpty()) {
        p.setFont(m_until ? sized(font(), width() < 420 ? 14 : 20, true) : sized(font(), 12));
        const QRectF room(8, 6, width() - 48, 28);
        p.setPen(kAround);
        p.drawText(room.translated(1, 1), Qt::AlignLeft | Qt::AlignVCenter, corner);
        p.setPen(m_until ? MapColours::kChosen : MapColours::kWords);
        p.drawText(room, Qt::AlignLeft | Qt::AlignVCenter, corner);
        m_wordRooms.append(p.boundingRect(room, Qt::AlignLeft | Qt::AlignVCenter, corner));
    }
}

void MapCanvas::drawNames(QPainter& p)
{
    m_nameRooms.clear();
    if (m_chosen.size() >= kMostNames) { return; }
    constexpr double kDotRoom = 7;
    constexpr double kPadding = 3;
    constexpr double kFarthest = 120;
    const QRectF all = rect().toRectF();
    const QVector<double> around = copies(kDotRoom);
    QVector<QRectF> taken{m_keyRoom, m_larger->geometry().toRectF(), m_smaller->geometry().toRectF()};
    const auto takeDot = [&](const GeoPosition& at) {
        for (const double right : around) {
            const QPointF here = place(at) + QPointF(right, 0);
            taken.append({here.x() - kDotRoom, here.y() - kDotRoom, 2 * kDotRoom, 2 * kDotRoom});
        }
    };
    if (m_home) { takeDot(*m_home); }
    for (const Chosen& contact : m_chosen) { takeDot(contact.position); }
    p.setFont(sized(font(), 13, true));
    for (const Chosen& contact : m_chosen) {
        const QSizeF size(p.fontMetrics().horizontalAdvance(contact.callsign) + 2 * kPadding, p.fontMetrics().height());
        for (const double right : around) {
            const QPointF at = place(contact.position) + QPointF(right, 0);
            if (!all.contains(at)) { continue; }
            // Right of its dot where there is room, else the nearest free place.
            const auto beside = [&](double away, int x, int y) {
                const QPointF middle = at + QPointF(x * (away + size.width() / 2), y * (away + size.height() / 2));
                return QRectF(std::clamp(middle.x() - size.width() / 2, 0.0, std::max(0.0, all.width() - size.width())),
                              std::clamp(middle.y() - size.height() / 2, 0.0, std::max(0.0, all.height() - size.height())),
                              size.width(), size.height());
            };
            const auto free = [&](const QRectF& room, bool offWords) {
                const auto hit = [&room](const QRectF& other) { return room.intersects(other); };
                return std::none_of(taken.cbegin(), taken.cend(), hit)
                    && (!offWords || std::none_of(m_wordRooms.cbegin(), m_wordRooms.cend(), hit));
            };
            constexpr int kSides[][2] = {{1, 0}, {-1, 0}, {0, -1}, {0, 1}, {1, -1}, {1, 1}, {-1, -1}, {-1, 1}};
            QRectF room;
            for (const bool offWords : {true, false}) {
                for (double away = kDotRoom + 1; room.isNull() && away < kFarthest; away += 6) {
                    for (const auto& side : kSides) {
                        const QRectF one = beside(away, side[0], side[1]);
                        if (free(one, offWords)) {
                            room = one;
                            break;
                        }
                    }
                }
            }
            if (room.isNull()) { room = beside(kDotRoom + 1, 1, 0); }
            taken.append(room);
            m_nameRooms.append(room);
            p.fillRect(room, faint(kAround, 0.72)); // As the key has.
            p.setPen(MapColours::kChosen);
            p.drawText(room, Qt::AlignCenter | Qt::TextSingleLine, contact.callsign);
        }
    }
}

QRectF MapCanvas::drawKey(QPainter& p) const
{
    struct Part {
        QString words;
        QColor colour;
        bool ring;
    };
    QVector<Part> parts;
    if (isSmall() && isBeam()) { return {}; } // It would cover the map. Pointing at a dot says the same.
    if (m_options.spots && !m_until && !isSmall()) {
        for (const NeedWords& row : kNeeds) {
            if (std::any_of(m_spots.cbegin(), m_spots.cend(), [&](const Spot& spot) { return spot.need == row.need; })) {
                parts.append({tr(row.words), needColour(row.need), true});
            }
        }
    }
    const qsizetype rings = parts.size();
    const auto drawn = [this](const auto& what) {
        return std::any_of(m_places.rows.cbegin(), m_places.rows.cend(),
                           [&](const LogPlace& row) { return isShown(row) && what(row); });
    };
    if (m_options.byConfirmed) {
        if (drawn([](const LogPlace&) { return true; })) {
            parts.append({tr("Confirmed"), kConfirmed, false});
            parts.append({tr("Not confirmed"), kNotConfirmed, false});
        }
    } else {
        for (const BandColour& band : kBandColours) {
            const QString name = QString::fromLatin1(band.band);
            if (drawn([&name](const LogPlace& row) { return row.band == name; })) { parts.append({name, band.colour, false}); }
        }
        if (drawn([](const LogPlace& row) { return bandColour(row.band) == kOtherBandColour; })) {
            parts.append({tr("Other"), kOtherBandColour, false});
        }
    }
    p.setFont(sized(font(), 12));
    constexpr int kGap = 9;
    constexpr int kRing = 12;
    const int high = p.fontMetrics().height() + 1;
    const auto wide = [&](const Part& part) { return p.fontMetrics().horizontalAdvance(part.words) + (part.ring ? kRing : 0); };
    // The rings have lines of their own, above the bands.
    QVector<QVector<Part>> lines;
    int used = 0;
    for (qsizetype i = 0; i < parts.size(); ++i) {
        const int needs = wide(parts.at(i)) + kGap;
        if (lines.isEmpty() || i == rings || used + needs > width() - 12) {
            lines.append(QVector<Part>());
            used = 0;
        }
        lines.last().append(parts.at(i));
        used += needs;
    }
    const double top = height() - 5 - static_cast<double>(high * lines.size());
    const auto lengthOf = [&wide](const QVector<Part>& line) {
        int total = -kGap;
        for (const Part& part : line) { total += wide(part) + kGap; }
        return total;
    };
    // On the right, or on the left where that covers less.
    int widest = 0;
    for (const QVector<Part>& line : std::as_const(lines)) { widest = std::max(widest, lengthOf(line)); }
    const auto covered = [&](double left) {
        const QRectF box = QRectF(left, top, widest + 16, height() - top).adjusted(-kSpotRing, -kSpotRing, kSpotRing, kSpotRing);
        const QVector<double> around = copies(kSpotRing);
        const auto under = [&](const GeoPosition& at) {
            return std::any_of(around.cbegin(), around.cend(),
                               [&](double right) { return box.contains(place(at) + QPointF(right, 0)); });
        };
        qsizetype out = m_home && under(*m_home) ? 1 : 0;
        out += std::count_if(m_chosen.cbegin(), m_chosen.cend(), [&](const Chosen& contact) { return under(contact.position); });
        if (m_options.spots && !m_until) {
            out += std::count_if(m_spots.cbegin(), m_spots.cend(), [&](const Spot& spot) { return under(spot.position); });
        }
        return out;
    };
    const bool onLeft = covered(width() - 16 - widest) > covered(0);
    double y = top;
    QRectF room;
    for (const QVector<Part>& line : std::as_const(lines)) {
        const int total = lengthOf(line);
        double x = onLeft ? 8 : width() - 8 - total;
        const QRectF plate(x - 4, y, total + 8, high);
        room |= plate;
        p.fillRect(plate, kAround);
        for (const Part& part : line) {
            if (part.ring) {
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(part.colour, 1.6));
                p.drawEllipse(QPointF(x + 4, y + high / 2.0), 3.6, 3.6);
            }
            p.setPen(part.colour);
            p.drawText(QRectF(x + (part.ring ? kRing : 0), y, wide(part), high), Qt::AlignVCenter | Qt::TextDontClip, part.words);
            x += wide(part) + kGap;
        }
        y += high;
    }
    return room;
}

// ---- the pointer and the keys ----------------------------------------------

std::optional<int> MapCanvas::spotAt(const QPointF& at) const
{
    if (!m_options.spots || m_until) { return std::nullopt; }
    // The last drawn is on top.
    for (auto it = m_spots.crbegin(); it != m_spots.crend(); ++it) {
        if (distance(it->position, at) <= kSpotRing + 1) { return it->index; }
    }
    return std::nullopt;
}

QStringList MapCanvas::placesAt(const QPointF& at) const
{
    const LogPlace* nearest = nullptr;
    double best = kReach;
    for (const LogPlace& row : m_places.rows) {
        if (!isShown(row)) { continue; }
        const double away = distance(row.position, at);
        if (away <= best) {
            best = away;
            nearest = &row;
        }
    }
    QStringList out;
    if (!nearest) { return out; }
    const QPointF middle = screen(nearest->position);
    for (const LogPlace& row : m_places.rows) {
        if (isShown(row) && !out.contains(row.at) && distance(row.position, middle) <= kSameSpot) {
            out.append(row.at);
        }
    }
    return out;
}

QString MapCanvas::wordsAt(const QPointF& at) const
{
    if (const std::optional<int> index = spotAt(at)) {
        const auto spot = std::find_if(m_spots.cbegin(), m_spots.cend(), [&](const Spot& s) { return s.index == *index; });
        return tr("%1. On the air now. Click to tune.").arg(spot->words);
    }
    const QStringList places = placesAt(at);
    QStringList out;
    constexpr int kMostLines = 5;
    std::optional<GeoPosition> first;
    for (const QString& place : places) {
        int contacts = 0;
        QStringList bands;
        const LogPlace* any = nullptr;
        for (const LogPlace& row : m_places.rows) {
            if (row.at != place || !isShown(row)) { continue; }
            any = &row;
            contacts += row.contacts;
            if (!row.band.isEmpty()) { bands.append(row.band); }
        }
        if (!any) { continue; }
        if (!first) { first = any->position; }
        const QString name = any->isCountry() ? tr("%1, no grid square").arg(any->country) : place;
        const QString day = QDateTime::fromSecsSinceEpoch(any->lastUtc, QTimeZone::utc()).toString(QStringLiteral("yyyy-MM-dd"));
        out.append(contacts == 1 ? QStringLiteral("%1  %2  %3  %4").arg(any->callsign, any->band, day, name)
                                 : tr("%1: %2 contacts, %3").arg(name, QLocale().toString(contacts), bands.join(QStringLiteral(", "))));
    }
    if (out.size() > kMostLines) {
        const qsizetype more = out.size() - kMostLines;
        out = out.first(kMostLines);
        out.append(tr("and %1 more places").arg(more));
    }
    if (first && m_home) {
        const double heading = GreatCircle::initialBearingDeg(*m_home, *first);
        out.append(QrzBeam::aimText({heading, GreatCircle::longPathBearingDeg(heading), GreatCircle::distanceKm(*m_home, *first)}));
    }
    return out.join(u'\n');
}

bool MapCanvas::event(QEvent* event)
{
    if (event->type() == QEvent::NativeGesture) {
        const auto* const gesture = static_cast<QNativeGestureEvent*>(event);
        if (gesture->gestureType() == Qt::ZoomNativeGesture) {
            zoomAt(gesture->position(), 1 + gesture->value());
            return true;
        }
    }
    return QWidget::event(event);
}

void MapCanvas::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) { return; }
    m_pressed = true;
    m_dragging = false;
    m_pressedAt = m_draggedAt = event->position();
    QToolTip::hideText();
}

void MapCanvas::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_pressed) {
        const QString words = wordsAt(event->position());
        setCursor(words.isEmpty() ? Qt::ArrowCursor : Qt::PointingHandCursor);
        if (words.isEmpty()) {
            QToolTip::hideText();
        } else {
            QToolTip::showText(event->globalPosition().toPoint(), Qt::convertFromPlainText(words, Qt::WhiteSpaceNormal), this);
        }
        return;
    }
    if (!m_dragging && (event->position() - m_pressedAt).manhattanLength() < QApplication::startDragDistance()) { return; }
    m_dragging = true;
    setCursor(Qt::ClosedHandCursor);
    moveBy(event->position() - m_draggedAt);
    m_draggedAt = event->position();
}

void MapCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || !m_pressed) { return; }
    m_pressed = false;
    if (m_dragging) {
        m_dragging = false;
        setCursor(Qt::ArrowCursor);
        redraw(); // The shade of the night is drawn coarsely, and moved with the rest.
        return;
    }
    if (const std::optional<int> spot = spotAt(event->position())) {
        emit spotClicked(*spot);
        return;
    }
    const QStringList places = placesAt(event->position());
    if (places.isEmpty()) {
        emit emptyClicked();
    } else {
        emit placesClicked(places, event->globalPosition().toPoint());
    }
}

void MapCanvas::wheelEvent(QWheelEvent* event)
{
    zoomAt(event->position(), std::exp(event->angleDelta().y() * 0.0022));
    event->accept();
}

void MapCanvas::keyPressEvent(QKeyEvent* event)
{
    constexpr double kStep = 60;
    switch (event->key()) {
    case Qt::Key_Left: moveBy({kStep, 0}); break;
    case Qt::Key_Right: moveBy({-kStep, 0}); break;
    case Qt::Key_Up: moveBy({0, kStep}); break;
    case Qt::Key_Down: moveBy({0, -kStep}); break;
    case Qt::Key_Plus:
    case Qt::Key_Equal: zoomBy(kZoomStep); break;
    case Qt::Key_Minus: zoomBy(1 / kZoomStep); break;
    case Qt::Key_Home:
    case Qt::Key_0: resetView(); break;
    default: QWidget::keyPressEvent(event); break;
    }
}

} // namespace NereusSDR
