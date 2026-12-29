// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the logbook's map panel.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookSchema.h"
#include "fakes/FakeLogbookAccess.h"
#include "fakes/PlainLogbookPanels.h"
#include "gui/logbook/BandColours.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/PanelArea.h"
#include "gui/logbook/panels/BeamMap.h"
#include "gui/logbook/panels/MapCanvas.h"
#include "gui/logbook/panels/MapPanel.h"
#include "models/SpotModel.h"
#include "models/logbook/LiveSpots.h"

#include <QElapsedTimer>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSignalSpy>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

#include <algorithm>
#include <memory>

using namespace NereusSDR;
using Test::FakeLogbookAccess;

namespace {

struct Worked {
    const char* call;
    const char* day;
    const char* band;
    const char* grid;
    bool confirmed{false};
};

QVector<QUuid> fill(FakeLogbookAccess& log, const QVector<Worked>& contacts)
{
    ChangeSet set;
    QVector<QUuid> uids;
    for (const Worked& worked : contacts) {
        ContactChange change;
        change.uid = QUuid::createUuid();
        change.action = LogAction::Add;
        change.fields = {{"CALL", worked.call}, {"QSO_DATE", worked.day}, {"TIME_ON", "120000"}, {"BAND", worked.band},
                         {"MODE", "SSB"}};
        if (*worked.grid) { change.fields.insert("GRIDSQUARE", worked.grid); }
        if (worked.confirmed) { change.fields.insert("LOTW_QSL_RCVD", "Y"); }
        uids.append(change.uid);
        set.changes.append(change);
    }
    set.opId = QUuid::createUuid();
    bool done = false;
    log.worker->ask<bool>(&log, [set](LogbookStore& store) {
        return store.apply(set).status == ApplyResult::Status::Applied;
    }, [&done](bool ok) { done = ok; });
    return QTest::qWaitFor([&done] { return done; }) ? uids : QVector<QUuid>();
}

const QVector<Worked> kFew{
    {"DL1QRE", "20240105", "20m", "JN58td", true}, {"DL2QRE", "20240310", "40m", "JN58td"},
    {"JA1QTW", "20240602", "15m", "PM95"},         {"F5QUZ", "20250101", "20m", ""},
    {"F6QUZ", "20250102", "20m", ""},              {"W1QRA/MM", "20250103", "20m", ""},
};

bool shows(const MapPanel& panel, int dots)
{
    return QTest::qWaitFor([&] { return panel.canvas()->dots() == dots; });
}

void click(MapCanvas* canvas, const QPointF& at) { QTest::mouseClick(canvas, Qt::LeftButton, {}, at.toPoint()); }

QString note(const MapPanel& panel)
{
    const auto* const label = panel.findChild<QLabel*>("mapNote");
    return label->isVisible() ? label->text() : QString();
}

QPushButton* button(const MapPanel& panel, const char* name) { return panel.findChild<QPushButton*>(QLatin1String(name)); }

} // namespace

class TestMapPanel : public QObject {
    Q_OBJECT

    QTemporaryDir m_folder;
    int m_logs{0};

    std::unique_ptr<FakeLogbookAccess> newLog()
    {
        auto log = std::make_unique<FakeLogbookAccess>();
        log->openLog(m_folder.filePath(QStringLiteral("log%1.sqlite").arg(++m_logs)));
        return log;
    }
    std::unique_ptr<MapPanel> open(LogbookAccess& log, LiveSpots* spots = nullptr, QSize size = {900, 500}, GoToSpot go = {})
    {
        auto panel = std::make_unique<MapPanel>(&log, nullptr, [] {
            return QDateTime(QDate(2026, 3, 20), QTime(12, 0), QTimeZone::utc());
        });
        panel->setSpots(spots, std::move(go));
        panel->resize(size);
        panel->show();
        return panel;
    }

private slots:
    void init()
    {
        AppSettings::instance().clear();
        AppSettings::instance().setValue("User/GridSquare", "FN31");
    }

    void placesAreAddedUp()
    {
        const auto log = newLog();
        QVERIFY(!fill(*log, kFew).isEmpty());
        LogPlaces all, twenty, coarse;
        QVector<LogContact> german, french;
        bool done = false;
        log->worker->ask<bool>(log.get(), [&](LogbookStore& store) {
            all = store.places({});
            LogFilter filter;
            filter.bands = QStringList{"20m"};
            twenty = store.places(filter);
            coarse = store.places({}, 2);
            german = store.contactsAt({}, {"JN58"}, 4, 10);
            french = store.contactsAt({}, {"=F"}, 6, 1);
            return true;
        }, [&done](bool ok) { done = ok; });
        QTRY_VERIFY(done);
        QCOMPARE(all.total, 6);
        QCOMPARE(all.atCountry, 2);
        QCOMPARE(all.nowhere, 1); // At sea.
        QCOMPARE(all.rows.size(), 4);
        QCOMPARE(all.gridLength, 6);
        const LogPlace& newest = all.rows.last();
        QCOMPARE(newest.at, QString("=F"));
        QCOMPARE(newest.contacts, 2);
        QCOMPARE(newest.country, QString("France"));
        QVERIFY(std::abs(newest.position.latitudeDeg - 46) < 1 && std::abs(newest.position.longitudeDeg - 2) < 1);
        QCOMPARE(all.rows.first().at, QString("JN58td"));
        QCOMPARE(all.rows.first().callsign, QString("DL1QRE"));
        QVERIFY(all.rows.first().confirmed && !all.rows.at(1).confirmed);
        QCOMPARE(all.months.size(), 4);
        QCOMPARE(all.months.last(), qMakePair(QDate(2025, 1, 1), 3));
        QCOMPARE(all.newCountries.size(), 3);
        QCOMPARE(twenty.total, 4);
        QCOMPARE(coarse.gridLength, 4);
        QCOMPARE(coarse.rows.first().at, QString("JN58"));
        QCOMPARE(german.size(), 2);
        QCOMPARE(german.first().entry.call, QString("DL2QRE"));
        QCOMPARE(french.size(), 1);
        QCOMPARE(french.first().entry.call, QString("F6QUZ"));
    }

    void aDotChoosesItsContact()
    {
        const auto log = newLog();
        const QVector<QUuid> uids = fill(*log, kFew);
        const auto panel = open(*log);
        QVERIFY(shows(*panel, 4));
        const QSignalSpy chosen(panel.get(), &MapPanel::contactSelected);
        for (const char* const view : {"mapWorld", "mapBeam"}) {
            button(*panel, view)->click();
            click(panel->canvas(), panel->canvas()->screen(*GreatCircle::fromMaidenhead("PM95")));
            QTRY_VERIFY(!chosen.isEmpty() && chosen.last().first().toUuid() == uids.at(2));
            click(panel->canvas(), {4, panel->canvas()->height() / 2.0});
            QTRY_VERIFY(chosen.last().first().toUuid().isNull());
        }
        QCOMPARE(chosen.size(), 4);
    }

    void twoContactsOnOneSpotAreListed()
    {
        const auto log = newLog();
        const QVector<QUuid> uids = fill(*log, kFew);
        const auto panel = open(*log);
        QVERIFY(shows(*panel, 4));
        const QSignalSpy chosen(panel.get(), &MapPanel::contactSelected);
        const auto list = [&] { return panel->findChild<QListWidget*>("mapChoiceList"); };
        const auto openList = [&] {
            click(panel->canvas(), panel->canvas()->screen(*GreatCircle::fromMaidenhead("JN58td")));
            return QTest::qWaitFor([&] { return list() && list()->isVisible(); });
        };
        QVERIFY(openList());
        QCOMPARE(list()->count(), 2);
        QVERIFY(list()->item(0)->text().startsWith("DL2QRE  40m"));
        QVERIFY(chosen.isEmpty());
        QTest::mouseClick(list()->viewport(), Qt::LeftButton, {}, list()->visualItemRect(list()->item(1)).center());
        QTRY_COMPARE(chosen.size(), 1);
        QCOMPARE(chosen.first().first().toUuid(), uids.at(0));
        QTRY_VERIFY(!list());
        // And by keyboard.
        QVERIFY(openList());
        QTest::keyClick(list(), Qt::Key_Return);
        QTRY_COMPARE(chosen.size(), 2);
        QCOMPARE(chosen.last().first().toUuid(), uids.at(1));
    }

    void contactsWithoutAGridAreCounted()
    {
        const auto log = newLog();
        QVERIFY(!fill(*log, kFew).isEmpty());
        const auto panel = open(*log);
        QVERIFY(shows(*panel, 4));
        QCOMPARE(note(*panel), QString("2 contacts have no grid square. They are drawn hollow, at their country. "
                                       "1 contact has no place to show."));
        // Hollow: the sea or land shows in the middle, and the band's color around it.
        for (const char* const name : {"mapPaths", "mapNight"}) { button(*panel, name)->click(); }
        MapCanvas* const canvas = panel->canvas();
        const QImage picture = canvas->grab().toImage();
        const double k = picture.devicePixelRatio();
        const auto at = [&](const QPointF& point) { return picture.pixelColor((point * k).toPoint()); };
        const auto away = [](const QColor& a, const QColor& b) {
            return std::abs(a.red() - b.red()) + std::abs(a.green() - b.green()) + std::abs(a.blue() - b.blue());
        };
        const QColor band = bandColour("15m");
        QVERIFY(away(at(canvas->screen(*GreatCircle::fromMaidenhead("PM95"))), band) < 20);
        const QPointF france = canvas->screen(*ContactFields::countryPosition("F"));
        QVERIFY(away(at(france), bandColour("20m")) > 200);
        LogFilter grids;
        grids.grids = QStringList{"JN58"};
        panel->showContacts(grids);
        QVERIFY(shows(*panel, 2));
        QCOMPARE(note(*panel), QString("Only the 2 contacts found by the filters of the Log panel."));
    }

    void everythingSwitchesOnAndOff()
    {
        const auto log = newLog();
        QVERIFY(!fill(*log, kFew).isEmpty());
        SpotModel spots;
        spots.applySpotStatus(1, {{"callsign", "ZL2QRK"}, {"rx_freq", "14.205"}, {"mode", "USB"}});
        LiveSpots live(&spots, log.get());
        auto panel = open(*log, &live);
        QVERIFY(shows(*panel, 4));
        QTRY_VERIFY(panel->canvas()->spotAt(panel->canvas()->screen(*ContactFields::countryPosition("ZL"))));
        for (const char* const name : {"mapBeam", "mapWorld", "mapPaths", "mapGrids", "mapNight", "mapSpots", "mapColors",
                                       "mapPaths", "mapGrids", "mapNight", "mapSpots", "mapColors"}) {
            const QImage before = panel->canvas()->grab().toImage();
            button(*panel, name)->click();
            QVERIFY2(panel->canvas()->grab().toImage() != before, name);
        }
        const MapCanvas::Options usual;
        QVERIFY(panel->canvas()->options() == usual);
        // What the operator chose is there the next time.
        button(*panel, "mapBeam")->click();
        button(*panel, "mapNight")->click();
        panel = open(*log, &live);
        QVERIFY(panel->canvas()->options().beam && !panel->canvas()->options().night && panel->canvas()->options().paths);
    }

    void spotsSayWhatTheyWouldBe()
    {
        const auto log = newLog();
        QVERIFY(!fill(*log, kFew).isEmpty());
        SpotModel spots;
        LiveSpots live(&spots, log.get());
        QVector<int> asked;
        QString refusal;
        const auto panel = open(*log, &live, {900, 500}, [&](int index) {
            asked.append(index);
            return refusal;
        });
        QVERIFY(shows(*panel, 4));
        spots.applySpotStatus(7, {{"callsign", "ZL2QRK"}, {"rx_freq", "14.205"}, {"mode", "USB"}});
        const QPointF at = panel->canvas()->screen(*ContactFields::countryPosition("ZL"));
        QTRY_VERIFY(panel->canvas()->spotAt(at));
        // The same word and color as in every other panel.
        const RankedSpot& ranked = live.spots().first();
        QCOMPARE(ranked.need, SpotNeed::NewCountry);
        QCOMPARE(panel->canvas()->spots().first().need, ranked.need);
        QVERIFY(panel->canvas()->spots().first().words.contains(SpotRanking::words(ranked)));
        const QString before = note(*panel);
        click(panel->canvas(), at);
        QCOMPARE(asked, QVector<int>{7});
        QCOMPARE(note(*panel), before);
        // Why nothing was tuned stands on the map until the next one is.
        refusal = "Receiver A is locked.";
        click(panel->canvas(), at);
        QVERIFY(note(*panel).startsWith(refusal));
        refusal.clear();
        click(panel->canvas(), at);
        QCOMPARE(note(*panel), before);
        QCOMPARE(asked.size(), 3);
        spots.removeSpot(7);
        QTRY_VERIFY(!panel->canvas()->spotAt(at));
    }

    // Chosen on the map: no dot, no edge and no key over a callsign, on either map.
    void aChosenCallsignIsNeverCovered()
    {
        for (const QSize size : {QSize(900, 500), QSize(420, 420), QSize(420, 190)}) {
            for (const bool beam : {true, false}) {
                MapCanvas canvas;
                canvas.resize(size);
                canvas.setHome(GreatCircle::fromMaidenhead("FN31"));
                MapCanvas::Options options;
                options.beam = beam;
                options.night = false;
                canvas.setOptions(options);
                LogPlaces places;
                LogPlace one;
                one.at = "JN58";
                one.band = "20m";
                one.contacts = 1;
                one.position = {48.5, 11};
                places.rows = {one};
                places.total = 1;
                canvas.setPlaces(places);
                for (int lon = -180; lon < 180; lon += 15) {
                    for (const int lat : {-80, -45, -10, 20, 41, 60, 85}) {
                        // The second is close by, on the side the first one's name takes.
                        canvas.setChosen({{"W1QRA/MM", {double(lat), double(lon)}, true, {}}, {"I2QUJ", {double(lat), lon + 6.0}, true, {}}});
                        canvas.grab();
                        const QString where = QStringLiteral("%1x%2 beam %3 at %4 %5").arg(size.width()).arg(size.height()).arg(beam).arg(lat).arg(lon);
                        const QVector<QRectF> names = canvas.nameRooms();
                        QVector<QPointF> dots{canvas.screen({41.5, -73})};
                        int seen = 0;
                        for (const MapCanvas::Chosen& contact : canvas.chosen()) {
                            dots.append(canvas.screen(contact.position));
                            seen += canvas.rect().toRectF().contains(dots.last());
                        }
                        QVERIFY2(names.size() >= seen, qPrintable(where));
                        for (const QRectF& name : names) {
                            if (!canvas.rect().toRectF().intersects(name)) { continue; } // Of a dot out of view.
                            QVERIFY2(canvas.rect().toRectF().contains(name), qPrintable(where));
                            QVERIFY2(!name.intersects(canvas.keyRoom()), qPrintable(where));
                            for (const QPointF& dot : dots) {
                                QVERIFY2(!name.intersects(QRectF(dot.x() - 6, dot.y() - 6, 12, 12)), qPrintable(where));
                            }
                        }
                    }
                }
            }
        }
    }

    // The key reads the same whatever is on the map under it.
    void nothingCrossesTheKey()
    {
        MapCanvas canvas;
        canvas.resize(620, 190);
        canvas.setHome(GreatCircle::fromMaidenhead("FN31"));
        MapCanvas::Options options;
        options.night = false;
        canvas.setOptions(options);
        LogPlaces places;
        for (const char* const band : {"80m", "40m", "20m", "15m", "10m"}) {
            LogPlace one;
            one.at = "JN58";
            one.band = band;
            one.contacts = 1;
            one.position = {48.5, 11};
            places.rows.append(one);
        }
        canvas.setPlaces(places);
        const auto key = [&canvas] {
            const QImage all = canvas.grab().toImage();
            const double k = all.devicePixelRatio();
            const QRectF room = canvas.keyRoom();
            return all.copy(QRectF(room.topLeft() * k, room.size() * k).toRect());
        };
        const QImage before = key();
        QVERIFY(!before.isNull());
        // A ring and a path to every place along the bottom, on both sides.
        QVector<MapCanvas::Spot> spots;
        QVector<MapCanvas::Chosen> chosen;
        for (int lon = -175; lon < 180; lon += 10) {
            for (int lat = -70; lat <= -30; lat += 10) {
                if (canvas.screen({double(lat), double(lon)}).y() < canvas.keyRoom().top()) { continue; }
                spots.append({int(spots.size()), {double(lat), double(lon)}, "ZL2QRK", SpotNeed::Worked});
                chosen.append({"ZL2QRK", {double(lat), double(lon)}, true, {}});
            }
        }
        QVERIFY(chosen.size() > 9);
        canvas.setSpots(spots);
        canvas.setChosen(chosen);
        QCOMPARE(key(), before);
    }

    // A wide panel shows part of the world twice. Both can be pointed at.
    void theWorldFillsAWidePanel()
    {
        const auto log = newLog();
        const QVector<QUuid> uids = fill(*log, kFew);
        SpotModel spots;
        spots.applySpotStatus(7, {{"callsign", "ZL2QRK"}, {"rx_freq", "14.205"}, {"mode", "USB"}});
        LiveSpots live(&spots, log.get());
        QVector<int> asked;
        const auto panel = open(*log, &live, {1500, 420}, [&](int index) {
            asked.append(index);
            return QString();
        });
        QVERIFY(shows(*panel, 4));
        button(*panel, "mapNight")->click();
        MapCanvas* const canvas = panel->canvas();
        const double middle = canvas->width() / 2.0;
        const double world = std::abs(canvas->screen({0, 10}).x() - canvas->screen({0, -10}).x()) * 18;
        QVERIFY(world < canvas->width());
        QVERIFY(std::abs(canvas->screen({0, 10}).x() - middle) <= world / 2);
        const QImage picture = canvas->grab().toImage();
        const double k = picture.devicePixelRatio();
        for (const int x : {2, canvas->width() - 3}) {
            QVERIFY(picture.pixelColor(QPoint(int(x * k), int(canvas->height() * k / 2))) != QColor(Qt::black));
        }
        // Each place that is in the panel twice.
        const auto everywhere = [&](const GeoPosition& at) {
            QVector<QPointF> out;
            for (const int by : {-1, 0, 1}) {
                const QPointF point = canvas->screen(at) + QPointF(by * world, 0);
                if (point.x() > 4 && point.x() < canvas->width() - 4) { out.append(point); }
            }
            return out;
        };
        QTRY_VERIFY(canvas->spotAt(canvas->screen(*ContactFields::countryPosition("ZL"))));
        const QVector<QPointF> rings = everywhere(*ContactFields::countryPosition("ZL"));
        const QVector<QPointF> dots = everywhere(*GreatCircle::fromMaidenhead("PM95"));
        QVERIFY(rings.size() + dots.size() > 2);
        for (const QPointF& at : rings) {
            asked.clear();
            click(canvas, at);
            QCOMPARE(asked, QVector<int>{7});
        }
        const QSignalSpy chosen(panel.get(), &MapPanel::contactSelected);
        for (const QPointF& at : dots) {
            const qsizetype before = chosen.size();
            click(canvas, at);
            QTRY_VERIFY(chosen.size() > before);
            QCOMPARE(chosen.last().first().toUuid(), uids.at(2));
        }
    }

    void aChosenContactIsBroughtIntoView()
    {
        const auto log = newLog();
        const QVector<QUuid> uids = fill(*log, kFew);
        const auto panel = open(*log);
        QVERIFY(shows(*panel, 4));
        MapCanvas* const canvas = panel->canvas();
        canvas->zoomBy(8);
        const GeoPosition japan = *GreatCircle::fromMaidenhead("PM95");
        for (int i = 0; i < 60 && canvas->rect().contains(canvas->screen(japan).toPoint()); ++i) { QTest::keyClick(canvas, Qt::Key_Right); }
        QVERIFY(!canvas->rect().contains(canvas->screen(japan).toPoint()));
        const double zoom = canvas->zoom();
        panel->showChosen({uids.at(2)});
        panel->revealChosen();
        QTRY_VERIFY(canvas->rect().contains(canvas->screen(japan).toPoint()));
        QCOMPARE(canvas->zoom(), zoom);
    }

    void replayGrowsTheLog()
    {
        const auto log = newLog();
        QVERIFY(!fill(*log, kFew).isEmpty());
        const auto panel = open(*log);
        QVERIFY(shows(*panel, 4));
        QPushButton* const play = button(*panel, "mapPlay");
        play->click();
        QCOMPARE(play->text(), QString("Stop"));
        QCOMPARE(panel->canvas()->dots(), 1); // January 2024.
        QTRY_COMPARE(panel->canvas()->dots(), 3);
        QTRY_COMPARE(play->text(), QString("▶ Play my log")); // It ends by itself.
        QCOMPARE(panel->canvas()->dots(), 4);
        play->click();
        QCOMPARE(panel->canvas()->dots(), 1);
        panel->hide(); // Nothing runs while it is hidden.
        QCOMPARE(panel->canvas()->dots(), 4);
        for (const QTimer* const timer : panel->findChildren<QTimer*>()) { QVERIFY(!timer->isActive()); }
    }

    // While the map is dragged and while the log is replayed only a part of it
    // is drawn again. It must be the picture that drawing all of it gives.
    void aPartDrawnAgainIsTheSamePicture()
    {
        const auto log = newLog();
        QVERIFY(!fill(*log, kFew).isEmpty());
        const auto panel = open(*log);
        QVERIFY(shows(*panel, 4));
        MapCanvas* const canvas = panel->canvas();
        const auto picture = [canvas] { return canvas->grab().toImage().convertToFormat(QImage::Format_RGB32); };
        const auto differs = [](const QImage& a, const QImage& b) {
            int out = 0;
            for (int y = 0; y < a.height(); ++y) {
                for (int x = 0; x < a.width(); ++x) {
                    const QRgb p = a.pixel(x, y), q = b.pixel(x, y);
                    // Rounding can move the edge of a line by a shade.
                    out += std::max({std::abs(qRed(p) - qRed(q)), std::abs(qGreen(p) - qGreen(q)), std::abs(qBlue(p) - qBlue(q))}) > 6 ? 1 : 0;
                }
            }
            return out;
        };
        button(*panel, "mapGrids")->click();
        for (const char* const view : {"mapWorld", "mapBeam"}) {
            button(*panel, view)->click();
            for (const double larger : {1.0, 4.0}) {
                canvas->zoomBy(larger);
                const QImage still = picture();
                QPoint at = canvas->rect().center();
                QTest::mousePress(canvas, Qt::LeftButton, {}, at);
                for (const QPoint by : {QPoint(40, 0), QPoint(33, 21), QPoint(-150, 35), QPoint(7, -90)}) {
                    at += by;
                    QTest::mouseMove(canvas, at);
                    canvas->repaint();
                }
                const QImage dragged = picture();
                QTest::mouseRelease(canvas, Qt::LeftButton, {}, at); // Draws all of it.
                QVERIFY(differs(dragged, still) > 0);
                QCOMPARE(differs(dragged, picture()), 0);
            }
            canvas->resetView();
            const auto until = [](int year, int month) { return QDateTime(QDate(year, month, 1), QTime(0, 0), QTimeZone::utc()).toSecsSinceEpoch(); };
            for (const qint64 to : {until(2024, 2), until(2024, 7), until(2024, 9), until(2025, 2)}) {
                canvas->setReplay(to, QStringLiteral("Then"));
                const QImage step = picture();
                canvas->setNow(QDateTime(QDate(2026, 3, 20), QTime(12, 0), QTimeZone::utc())); // Draws all of it.
                QCOMPARE(picture(), step);
            }
            canvas->setReplay({});
        }
    }

    // JJ, of an earlier picture: the map was too narrow and could not be made wider.
    void keepsItsPlaceAtEverySize()
    {
        const auto log = newLog();
        QVERIFY(!fill(*log, kFew).isEmpty());
        for (const bool beam : {false, true}) {
            const auto panel = open(*log);
            QVERIFY(shows(*panel, 4));
            button(*panel, beam ? "mapBeam" : "mapWorld")->click();
            MapCanvas* const canvas = panel->canvas();
            const auto middle = [canvas] { return canvas->rect().toRectF().center(); }; // The colors key moves it 20 at most.
            const GeoPosition europe = *GreatCircle::fromMaidenhead("JN58");
            // Larger, and moved until Europe is in the middle.
            canvas->zoomBy(6);
            for (int i = 0; i < 40; ++i) {
                const QPointF off = canvas->screen(europe) - middle();
                if (std::abs(off.x()) > 30) { QTest::keyClick(canvas, off.x() > 0 ? Qt::Key_Right : Qt::Key_Left); }
                if (std::abs(off.y()) > 30) { QTest::keyClick(canvas, off.y() > 0 ? Qt::Key_Down : Qt::Key_Up); }
            }
            const double zoom = canvas->zoom();
            for (const QSize size : {panel->usableMinimum(), QSize(750, 760), QSize(1512, 700), QSize(1512, 260), QSize(900, 500)}) {
                panel->resize(size);
                QCoreApplication::processEvents();
                QCOMPARE(panel->size(), size);
                QCOMPARE(canvas->zoom(), zoom);
                const QPointF off = canvas->screen(europe) - middle();
                QVERIFY2(QLineF({}, off).length() < 60 * 3, qPrintable(QStringLiteral("%1 by %2 off").arg(off.x()).arg(off.y())));
                QVERIFY(canvas->height() > 100);
                // Every button is in the row or in the menu at its end.
                int seen = 0;
                for (const char* const name : {"mapWorld", "mapBeam", "mapPaths", "mapGrids", "mapNight", "mapSpots",
                                               "mapColors", "mapPlay", "mapReset"}) {
                    const QPushButton* const one = button(*panel, name);
                    if (!one->isVisible()) { continue; }
                    ++seen;
                    QVERIFY(one->geometry().right() < panel->width());
                }
                QPushButton* const more = button(*panel, "mapMore");
                QCOMPARE(more->isVisible(), seen < 9);
                if (more->isVisible()) {
                    QVERIFY(more->geometry().right() < panel->width());
                    auto* const menu = panel->findChild<QMenu*>("mapMoreMenu");
                    more->click();
                    QCOMPARE(menu->actions().size(), 9 - seen);
                    menu->close();
                }
            }
            button(*panel, "mapReset")->click();
            QCOMPARE(canvas->zoom(), 1.0);
            // At once, the whole width of the world, or all of the beam map.
            QVERIFY(canvas->screen({0, -180}).x() > -1 || beam);
        }
    }

    void saysWhatIsMissing()
    {
        AppSettings::instance().clear();
        const auto log = newLog();
        const auto panel = open(*log);
        QTRY_VERIFY(note(*panel).startsWith("No contacts to show."));
        QVERIFY(note(*panel).contains("Beam headings and paths need your grid square."));
        QVERIFY(!button(*panel, "mapBeam")->isEnabled() && !button(*panel, "mapPaths")->isEnabled());
        QVERIFY(!button(*panel, "mapPlay")->isEnabled());
        FakeLogbookAccess none;
        const auto empty = open(none);
        QVERIFY(note(*empty).startsWith("There is no logbook to show."));
    }

    void followsTheLogAndTheChoice()
    {
        const auto log = newLog();
        const QVector<QUuid> uids = fill(*log, kFew);
        const auto panel = open(*log);
        QVERIFY(shows(*panel, 4));
        const QImage before = panel->canvas()->grab().toImage();
        panel->select({uids.at(2)}); // As another panel does. It is not told back.
        QTRY_VERIFY(panel->canvas()->grab().toImage() != before);
        QVERIFY(!fill(*log, {{"PY2QSR", "20250201", "10m", "GG66"}}).isEmpty());
        QVERIFY(shows(*panel, 5));
    }

    void aLargeLog()
    {
        constexpr int kContacts = 100000;
        const auto log = newLog();
        QVERIFY(!fill(*log, kFew).isEmpty());
        const QString path = m_folder.filePath(QStringLiteral("log%1.sqlite").arg(m_logs));
        {
            QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", "large");
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery query(db);
            QVERIFY2(query.exec(QStringLiteral(
                "WITH RECURSIVE n(i) AS (SELECT 0 UNION ALL SELECT i+1 FROM n WHERE i<%1) "
                "INSERT INTO contacts(uid,rev,callsign,utc,band,mode,mode_group,country,entity_prefix,grid,confirmed,adif) "
                "SELECT 'made-'||i,1,'N'||(i%10)||'QQ',1262304000+i*5000,CASE i%3 WHEN 0 THEN '20m' WHEN 1 THEN '40m' ELSE '15m' END,"
                "'SSB','PHONE','United States','K',"
                "char(65+i%18,65+(i/18)%18,48+(i/7)%10,48+(i/11)%10,97+(i/13)%24,97+(i/17)%24),i%2,'' FROM n").arg(kContacts - 1)),
                qPrintable(query.lastError().text()));
        }
        QSqlDatabase::removeDatabase("large");
        QElapsedTimer timer;
        timer.start();
        const auto panel = open(*log);
        // Opening does not wait for the log.
        const qint64 opened = timer.elapsed();
        QTRY_VERIFY_WITH_TIMEOUT(panel->canvas()->dots() > 100, 20000);
        const qint64 read = timer.elapsed();
        panel->canvas()->setNow(QDateTime(QDate(2026, 3, 20), QTime(12, 1), QTimeZone::utc())); // Draws it again.
        timer.restart();
        panel->canvas()->grab();
        qInfo().noquote() << QStringLiteral("%1 contacts: opened in %2 ms, read in %3 ms, %4 dots drawn in %5 ms")
                                 .arg(kContacts).arg(opened).arg(read).arg(panel->canvas()->dots()).arg(timer.elapsed());
        // By squares, since there are more places than are drawn one by one.
        QVERIFY(panel->canvas()->dots() < kContacts);
        QVERIFY(panel->canvas()->placesAt(panel->canvas()->screen(*GreatCircle::fromMaidenhead("JN58"))).first().size() == 4);
    }

    void theSmallMap()
    {
        BeamMap map;
        map.resize(172, 172);
        const QImage none = map.grab().toImage();
        map.setHome(GreatCircle::fromMaidenhead("FN31"));
        const QImage home = map.grab().toImage();
        QVERIFY(home != none);
        map.setStation(GreatCircle::fromMaidenhead("JN58"), std::nullopt);
        const QImage station = map.grab().toImage();
        QVERIFY(station != home);
        // The beam points east: the right of the map changes and the left does not.
        map.setStation(GreatCircle::fromMaidenhead("JN58"), 90.0);
        const QImage beam = map.grab().toImage();
        const int half = beam.width() / 2 - 8;
        QCOMPARE(beam.copy(0, 0, half, beam.height()), station.copy(0, 0, half, beam.height()));
        QVERIFY(beam != station);
    }

    void inTheWindow()
    {
        const auto log = newLog();
        QVERIFY(!fill(*log, kFew).isEmpty());
        LogbookWindow window(log.get(), {});
        window.panels()->addKind("map", "Map", [&log](QWidget* parent) { return new MapPanel(log.get(), parent); });
        Test::addPlainPanels(window.panels());
        window.resize(900, 600);
        window.showLayout("Operate");
        window.show();
        auto* const map = dynamic_cast<MapPanel*>(window.panels()->panel("map"));
        QVERIFY(map && shows(*map, 4));
        QVERIFY(map->width() >= map->usableMinimum().width() && map->height() >= map->usableMinimum().height());
        const int narrow = map->width();
        QVERIFY(window.panels()->resizePanel("map", Qt::Horizontal, 60));
        QVERIFY(map->width() > narrow);
        window.panels()->fill("map");
        QVERIFY(map->width() > 850);
    }
};

QTEST_MAIN(TestMapPanel)
#include "tst_map_panel.moc"
