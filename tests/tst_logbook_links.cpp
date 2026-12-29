// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test of the logbook's panels together.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/wavelog/WavelogSync.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/LogTableModel.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookLinks.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/PanelArea.h"
#include "gui/logbook/panels/ContactEditor.h"
#include "gui/logbook/panels/LogTablePanel.h"
#include "gui/logbook/panels/MapPanel.h"
#include "gui/logbook/panels/NewContactPanel.h"
#include "gui/logbook/panels/StationPanel.h"
#include "models/logbook/ContactInProgress.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

using namespace NereusSDR;
using Test::FakeLogbookAccess;

namespace {

struct Desk {
    QTemporaryDir dir;
    FakeLogbookAccess log;
    ContactInProgress contact{nullptr, [] { return QDateTime(QDate(2026, 12, 20), QTime(18, 30), QTimeZone::utc()); }};
    std::unique_ptr<LogbookWindow> window;

    Desk()
    {
        log.openLog(dir.filePath("log.sqlite"));
        contact.setLogbook(&log);
        contact.setRadio(RadioNow::from(WavelogRadio{{14250300, "USB", 'A'}, std::nullopt}));
        ChangeSet set;
        // The older one on 40 m in Germany, the newer on 20 m in Japan.
        for (const auto& [call, grid, band, day] : {std::tuple("DL9QXC", "JN58", "40m", "20260101"),
                                                    std::tuple("JA9QXD", "PM95", "20m", "20260102")}) {
            set.changes.append({QUuid::createUuid(), LogAction::Add, 0,
                                {{"CALL", call}, {"GRIDSQUARE", grid}, {"BAND", band}, {"MODE", "CW"},
                                 {"QSO_DATE", day}, {"TIME_ON", "120000"}}});
        }
        log.apply(set, {});
        window = std::make_unique<LogbookWindow>(&log, WavelogSync::Reader{});
        const auto add = [this](const char* id, PanelFactory make) {
            window->panels()->addKind(id, LogbookLayouts::panelTitle(id), std::move(make));
        };
        add("new", [this](QWidget* parent) { return new NewContactPanel(&contact, nullptr, parent); });
        add("station", [this](QWidget* parent) { return new StationPanel(&contact, nullptr, parent); });
        add("map", [this](QWidget* parent) { return new MapPanel(&log, parent); });
        add("log", [this](QWidget* parent) { return new LogTablePanel(&log, parent); });
        window->resize(1512, 869);
        window->showLayout("Operate");
        window->show();
    }
    template <typename T>
    T* panel(const char* id) const { return dynamic_cast<T*>(window->panels()->panel(id)); }
    LogTablePanel* table() const { return panel<LogTablePanel>("log"); }
    MapPanel* map() const { return panel<MapPanel>("map"); }
    // The callsigns that the map marks.
    QStringList marked() const
    {
        QStringList out;
        for (const MapCanvas::Chosen& one : map()->canvas()->chosen()) { out << one.callsign; }
        return out;
    }
    QTableView* rows() const { return table()->findChild<QTableView*>("logTable"); }
};

} // namespace

class TestLogbookLinks : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().setValue("User/GridSquare", "EM85AA"); }

    void aContactChosenInTheLogIsChosenOnTheMap()
    {
        Desk desk;
        QTRY_COMPARE(desk.table()->shownCount(), 2);
        QTRY_VERIFY(desk.table()->model()->contactAt(1));
        desk.rows()->selectRow(1);
        QTRY_COMPARE(desk.marked(), QStringList("DL9QXC"));
        desk.rows()->clearSelection();
        QTRY_VERIFY(desk.marked().isEmpty());
    }

    void aContactChosenOnTheMapIsChosenInTheLog()
    {
        Desk desk;
        QTRY_COMPARE(desk.table()->shownCount(), 2);
        QTRY_COMPARE(desk.map()->canvas()->dots(), 2);
        MapCanvas* const canvas = desk.map()->canvas();
        const QPoint at = canvas->screen(*GreatCircle::fromMaidenhead("PM95")).toPoint();
        QTest::mouseClick(canvas, Qt::LeftButton, {}, at);
        QTRY_COMPARE(desk.table()->selected().size(), 1);
        QCOMPARE(desk.table()->model()->contactAt(desk.rows()->selectionModel()->selectedRows().first().row())->entry.call, "JA9QXD");
        QCOMPARE(desk.marked(), QStringList("JA9QXD"));
        QCOMPARE(desk.window->links()->chosen(), desk.table()->selected());
        QTest::mouseClick(canvas, Qt::LeftButton, {}, QPoint(4, canvas->height() / 2));
        QTRY_VERIFY(desk.table()->selected().isEmpty());
    }

    void theMapShowsWhatTheFiltersFind()
    {
        Desk desk;
        QTRY_COMPARE(desk.map()->canvas()->dots(), 2);
        QTRY_VERIFY(desk.table()->model()->contactAt(1));
        desk.rows()->selectRow(1);
        QTRY_COMPARE(desk.marked(), QStringList("DL9QXC"));
        LogFilter filter;
        filter.bands = {"20m"};
        desk.window->showInLog(filter);
        QTRY_COMPARE(desk.table()->shownCount(), 1);
        QTRY_COMPARE(desk.map()->canvas()->dots(), 1);
        QVERIFY(desk.map()->findChild<QLabel*>("mapNote")->text().contains("filters of the Log panel"));
        QTRY_VERIFY(desk.marked().isEmpty()); // The filters leave it out.
        desk.window->showInLog({});
        QTRY_COMPARE(desk.map()->canvas()->dots(), 2);
    }

    void aSavedContactIsInBoth()
    {
        Desk desk;
        QTRY_COMPARE(desk.map()->canvas()->dots(), 2);
        desk.contact.setCall("LU4QSB");
        QTRY_VERIFY(desk.contact.isLogKnown());
        desk.contact.type("GRIDSQUARE", "GF05");
        QVERIFY2(desk.contact.problem().isEmpty(), qPrintable(desk.contact.problem()));
        desk.contact.log();
        QTRY_COMPARE(desk.table()->shownCount(), 3);
        QTRY_COMPARE(desk.map()->canvas()->dots(), 3);
    }

    // The Map layout has no Log panel until a count asks for it.
    void earlierContactsOpenInTheLog()
    {
        Desk desk;
        desk.window->showLayout("Map");
        QVERIFY(!desk.table()->isVisible());
        desk.contact.setCall("DL9QXC");
        QPushButton* const all = desk.panel<StationPanel>("station")->findChild<QPushButton*>("earlierShowAll");
        QTRY_VERIFY(all->isVisibleTo(desk.window.get()));
        all->click();
        QVERIFY(desk.table()->isVisible());
        QCOMPARE(desk.table()->filter().text, "DL9QXC");
        QTRY_COMPARE(desk.table()->shownCount(), 1);
    }

    void theStationPanelShowsWhatIsChosenUntilTheOperatorGoesOn()
    {
        Desk desk;
        QTRY_VERIFY(desk.table()->model()->contactAt(1));
        auto* const station = desk.panel<StationPanel>("station");
        const auto words = [station](const char* name) {
            const auto* const label = station->findChild<QLabel*>(QLatin1String(name));
            return label && label->isVisibleTo(station) ? label->text() : QString();
        };
        const auto button = [station](const char* name) { return station->findChild<QPushButton*>(QLatin1String(name)); };
        QVERIFY(!station->isShowingChosen() && !button("stationShowChosen")->isEnabled());
        desk.contact.setCall("LU4QSB");
        QCOMPARE(words("stationCall"), "LU4QSB");

        desk.rows()->selectRow(1);
        QTRY_COMPARE(words("chosenCall"), "DL9QXC");
        QVERIFY(station->isShowingChosen() && button("stationShowChosen")->isChecked());
        QCOMPARE(words("stationCall"), "");
        QCOMPARE(words("chosen_time"), "2026-01-01 12:00:00");
        QCOMPARE(words("chosen_mode"), "40m CW");
        QCOMPARE(words("chosen_confirmed"), "No");
        QVERIFY(words("chosenVerdict").startsWith("Your first contact with"));
        QCOMPARE(desk.contact.call(), "LU4QSB"); // The entry is as it was.
        // Back and forth by hand.
        button("stationShowEntry")->click();
        QCOMPARE(words("stationCall"), "LU4QSB");
        button("stationShowChosen")->click();
        QCOMPARE(words("chosenCall"), "DL9QXC");
        desk.contact.type("NAME", "Someone"); // Not another station.
        QVERIFY(station->isShowingChosen());
        desk.contact.setCall("LU4QSBX");
        QVERIFY(!station->isShowingChosen());
        QCOMPARE(words("stationCall"), "LU4QSBX");
        button("stationShowChosen")->click();
        desk.contact.clear();
        QVERIFY(!station->isShowingChosen());
        button("stationShowChosen")->click();
        desk.contact.clear(); // Clear, with nothing typed.
        QVERIFY(!station->isShowingChosen());

        // Counted as Statistics and the filters count: eQSL alone is not enough.
        ChangeSet confirmed;
        for (int row = 0; row < 2; ++row) {
            const auto one = desk.table()->model()->contactAt(row);
            const bool japan = one->entry.call == "JA9QXD";
            confirmed.changes.append({one->uid, LogAction::Edit, one->rev, {{japan ? "LOTW_QSL_RCVD" : "EQSL_QSL_RCVD", "Y"}}});
        }
        desk.log.apply(confirmed, {});
        desk.rows()->selectAll();
        QTRY_COMPARE(words("chosenCall"), "2 contacts");
        QTRY_COMPARE(words("chosen_confirmed"), "1 of 2");
        QCOMPARE(button("chosenEdit")->text(), "Edit all…");
        desk.rows()->clearSelection();
        QTRY_VERIFY(!station->isShowingChosen());
    }

    void theStationPanelDeletesAndTakesItBack()
    {
        Desk desk;
        desk.window->showLayout("Map"); // Without a Log panel.
        QTRY_COMPARE(desk.map()->canvas()->dots(), 2);
        MapCanvas* const canvas = desk.map()->canvas();
        QTest::mouseClick(canvas, Qt::LeftButton, {}, canvas->screen(*GreatCircle::fromMaidenhead("PM95")).toPoint());
        auto* const station = desk.panel<StationPanel>("station");
        QTRY_VERIFY(station->isShowingChosen());
        auto* const remove = station->findChild<QPushButton*>("chosenDelete");
        QTRY_VERIFY(remove->isEnabled());
        remove->click();
        QTRY_COMPARE(desk.map()->canvas()->dots(), 1);
        auto* const said = station->findChild<QLabel*>("stationSaid");
        auto* const undo = station->findChild<QPushButton*>("stationUndo");
        QTRY_COMPARE(said->text(), "Moved 1 contact to Deleted.");
        QVERIFY(said->isVisible() && undo->isVisible());
        undo->click();
        QTRY_COMPARE(desk.map()->canvas()->dots(), 2);
        QTRY_COMPARE(said->text(), "Undone.");
        QVERIFY(!undo->isVisible());
    }

    void aContactIsEditedFromTheStationPanel()
    {
        Desk desk;
        QTRY_VERIFY(desk.table()->model()->contactAt(1));
        desk.rows()->selectRow(1);
        auto* const station = desk.panel<StationPanel>("station");
        QTRY_VERIFY(station->isShowingChosen());
        auto* const edit = station->findChild<QPushButton*>("chosenEdit");
        QTRY_VERIFY(edit->isEnabled());
        edit->click();
        auto* const editor = station->findChild<ContactEditor*>();
        QVERIFY(editor);
        QTRY_VERIFY(!editor->isLoading());
        auto* const grid = qobject_cast<QLineEdit*>(editor->field("GRIDSQUARE"));
        QVERIFY(grid);
        grid->clear();
        QTest::keyClicks(grid, "JN59");
        editor->save();
        QTRY_VERIFY(!editor->isVisible());
        QTRY_COMPARE(desk.marked(), QStringList{"DL9QXC"});
        QTRY_VERIFY(desk.table()->model()->contactAt(1) && desk.table()->model()->contactAt(1)->adif.contains("JN59"));
    }

    void showOnMapOpensTheMap()
    {
        Desk desk;
        desk.window->showLayout("Review");
        QTRY_VERIFY(desk.table()->model()->contactAt(1));
        QVERIFY(!desk.map() || !desk.map()->isVisible());
        desk.rows()->selectRow(1);
        QCOMPARE(desk.table()->selected().size(), 1);
        desk.table()->showSelectedOnMap();
        QVERIFY(desk.map() && desk.map()->isVisible());
        QTRY_COMPARE(desk.marked(), QStringList("DL9QXC"));
    }

    void aPanelMadeLaterIsGivenWhatTheOthersShow()
    {
        Desk desk;
        QTRY_VERIFY(desk.table()->model()->contactAt(1));
        LogFilter filter;
        filter.bands = {"40m"};
        desk.window->showInLog(filter);
        QTRY_COMPARE(desk.table()->shownCount(), 1);
        QTRY_VERIFY(desk.table()->model()->contactAt(0));
        desk.rows()->selectRow(0);
        const QVector<QUuid> chosen = desk.table()->selected();
        QCOMPARE(chosen.size(), 1);
        LogTablePanel other(&desk.log);
        other.resize(700, 400);
        other.show();
        desk.window->links()->join(&other);
        QCOMPARE(other.filter().bands, QStringList("40m"));
        QTRY_COMPARE(other.selected(), chosen);
        // What the filters leave out is said, and nothing else is chosen.
        const QVector<QUuid> stranger{QUuid::createUuid()};
        other.showChosen(stranger);
        QTRY_VERIFY(other.findChild<QLabel*>("logMessageWords")->text().startsWith("What you chose is not"));
        QCOMPARE(desk.table()->selected(), chosen);
    }
};

QTEST_MAIN(TestLogbookLinks)
#include "tst_logbook_links.moc"
