// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the logbook map's geometry.
#include "core/logbook/MapGeometry.h"

#include <QTimeZone>
#include <QtTest>

#include <cmath>
#include <numbers>

using namespace NereusSDR;

namespace {

GeoPosition at(const char* grid) { return *GreatCircle::fromMaidenhead(QString::fromLatin1(grid)); }

double headingOf(const QPointF& point)
{
    const double degrees = std::atan2(point.x(), -point.y()) * 180 / std::numbers::pi;
    return degrees < 0 ? degrees + 360 : degrees;
}

double apart(double a, double b) { return std::abs(std::remainder(a - b, 360.0)); }

} // namespace

class TestMapGeometry : public QObject {
    Q_OBJECT
private slots:
    void beamShowsTheHeading_data()
    {
        QTest::addColumn<QString>("from");
        QTest::addColumn<QString>("to");
        for (const auto& [from, to] : {std::pair("FN31", "JN58"), std::pair("FN31", "PM95"), std::pair("EM85", "RE78"),
                                       std::pair("RE78", "CN87"), std::pair("KG33", "FN31"), std::pair("IO91", "GG66")}) {
            QTest::addRow("%s to %s", from, to) << from << to;
        }
    }
    void beamShowsTheHeading()
    {
        QFETCH(QString, from);
        QFETCH(QString, to);
        const GeoPosition home = *GreatCircle::fromMaidenhead(from);
        const GeoPosition there = *GreatCircle::fromMaidenhead(to);
        const QPointF point = MapGeometry::beam(home, there);
        QVERIFY(apart(headingOf(point), GreatCircle::initialBearingDeg(home, there)) < 0.5);
        // And how far out it is, how far away: the edge is half way around.
        const double halfWay = GreatCircle::distanceKm({0, 0}, {0, 180});
        QVERIFY(std::abs(std::hypot(point.x(), point.y()) - GreatCircle::distanceKm(home, there) / halfWay) < 1e-6);
        const auto back = MapGeometry::beamPosition(home, point);
        QVERIFY(back);
        QVERIFY(std::abs(back->latitudeDeg - there.latitudeDeg) < 1e-6);
        QVERIFY(apart(back->longitudeDeg, there.longitudeDeg) < 1e-6);
    }

    void beamHasAnEdge()
    {
        const GeoPosition home = at("FN31");
        QCOMPARE(MapGeometry::beam(home, home), QPointF(0, 0));
        const QPointF farSide = MapGeometry::beam(home, {-home.latitudeDeg, home.longitudeDeg + 180});
        QVERIFY(std::abs(std::hypot(farSide.x(), farSide.y()) - 1) < 1e-6);
        QVERIFY(!MapGeometry::beamPosition(home, {0.8, 0.8}));
    }

    void aPathOverTheDateLineIsInTwoPieces()
    {
        // Seattle to Tokyo.
        const auto pieces = MapGeometry::path(at("CN87"), at("PM95"), 40);
        QCOMPARE(pieces.size(), 2);
        QCOMPARE(std::abs(pieces[0].last().longitudeDeg), 180.0);
        QCOMPARE(pieces[1].first().longitudeDeg, -pieces[0].last().longitudeDeg);
        QCOMPARE(pieces[1].first().latitudeDeg, pieces[0].last().latitudeDeg);
        for (const auto& piece : pieces) {
            for (qsizetype i = 1; i < piece.size(); ++i) {
                QVERIFY(std::abs(MapGeometry::flat(piece[i]).x() - MapGeometry::flat(piece[i - 1]).x()) < 30);
            }
        }
        // The other way it crosses at the same place.
        const auto back = MapGeometry::path(at("PM95"), at("CN87"), 40);
        QCOMPARE(back.size(), 2);
        QVERIFY(std::abs(back[0].last().latitudeDeg - pieces[0].last().latitudeDeg) < 0.1);
    }

    void aPathIsTheShortestWay()
    {
        const GeoPosition home = at("FN31");
        const GeoPosition there = at("JN58");
        const auto pieces = MapGeometry::path(home, there, 20);
        QCOMPARE(pieces.size(), 1);
        QCOMPARE(pieces[0].size(), 21);
        QCOMPARE(pieces[0].first().latitudeDeg, home.latitudeDeg);
        QCOMPARE(pieces[0].last().longitudeDeg, there.longitudeDeg);
        for (const GeoPosition& point : pieces[0]) {
            const double around = GreatCircle::distanceKm(home, point) + GreatCircle::distanceKm(point, there);
            QVERIFY(std::abs(around - GreatCircle::distanceKm(home, there)) < 0.01);
        }
        // Nowhere to go, and exactly to the far side.
        for (const GeoPosition& end : {home, GeoPosition{-home.latitudeDeg, home.longitudeDeg + 180}}) {
            for (const auto& piece : MapGeometry::path(home, end, 8)) {
                for (const GeoPosition& point : piece) { QVERIFY(std::isfinite(point.latitudeDeg + point.longitudeDeg)); }
            }
        }
    }

    void gridSquares()
    {
        const auto square = MapGeometry::gridSquare("fn31");
        QVERIFY(square);
        QCOMPARE(square->west, -74.0);
        QCOMPARE(square->south, 41.0);
        QCOMPARE(square->width, 2.0);
        QCOMPARE(square->height, 1.0);
        for (const char* const name : {"FN31", "JN58td", "AA00", "RR99xx"}) {
            const auto found = MapGeometry::gridSquare(QString::fromLatin1(name));
            QVERIFY(found);
            QVERIFY(std::abs(found->middle().latitudeDeg - at(name).latitudeDeg) < 1e-9);
            QVERIFY(std::abs(found->middle().longitudeDeg - at(name).longitudeDeg) < 1e-9);
        }
        QCOMPARE(MapGeometry::gridSquare("FN")->width, 20.0);
        for (const char* const wrong : {"", "F", "FN3", "SN31", "FNA1", "FN31yy", "=K"}) {
            QVERIFY2(!MapGeometry::gridSquare(QString::fromLatin1(wrong)), wrong);
        }
    }

    void theSun()
    {
        const auto sun = [](int month, int day, int hour) {
            return MapGeometry::dayNight(QDateTime(QDate(2026, month, day), QTime(hour, 0), QTimeZone::utc()));
        };
        // 7 minutes behind the clock in March and 16 before it in November.
        const GeoPosition equinox = sun(3, 20, 12);
        QVERIFY(std::abs(equinox.latitudeDeg) < 2);
        QVERIFY(std::abs(equinox.longitudeDeg) < 2);
        QVERIFY(std::abs(equinox.longitudeDeg - 1.87) < 0.15);
        QVERIFY(std::abs(sun(11, 3, 12).longitudeDeg + 4.11) < 0.15);
        QVERIFY(std::abs(sun(6, 21, 12).latitudeDeg - 23.44) < 0.05);
        QVERIFY(std::abs(sun(12, 21, 12).latitudeDeg + 23.44) < 0.05);
        QVERIFY(apart(sun(3, 20, 18).longitudeDeg, equinox.longitudeDeg - 90) < 0.2);
        QVERIFY(MapGeometry::sunHeight(equinox, {0, 0}) > 0.99);
        QVERIFY(MapGeometry::sunHeight(equinox, {0, 180}) < -0.99);
    }
};

QTEST_GUILESS_MAIN(TestMapGeometry)
#include "tst_map_geometry.moc"
