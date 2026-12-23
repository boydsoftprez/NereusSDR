// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the logbook's statistics.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogStatistics.h"
#include "core/wavelog/WavelogSync.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/PanelArea.h"
#include "gui/logbook/panels/LogTablePanel.h"
#include "gui/logbook/panels/StatisticsPanel.h"

#include <QAbstractButton>
#include <QComboBox>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLocale>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

#include <memory>
#include <numeric>

using namespace NereusSDR;
using Test::FakeLogbookAccess;

namespace {

const StatisticsHome kHome{QStringLiteral("EM85AA"), true};

bool fill(LogbookStore& store)
{
    LogbookStore::ImportResult result;
    return store.importAdif(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/invented.adi"), result);
}

ChangeSet contacts(const QVector<QMap<QString, QString>>& records)
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    for (const auto& fields : records) { set.changes.append({QUuid::createUuid(), LogAction::Add, 0, fields}); }
    return set;
}

// Contacts that lack something, or have what the log does not know.
ChangeSet incomplete()
{
    return contacts({
        {{"CALL", "W1QRA"}, {"QSO_DATE", "20260101"}, {"TIME_ON", "000000"}, {"MODE", "CW"}, {"GRIDSQUARE", "FN42"}},
        {{"CALL", "W1QRB"}, {"QSO_DATE", "20260101"}, {"TIME_ON", "235959"}, {"BAND", "77m"}, {"MODE", "SSB"}, {"GRIDSQUARE", "FN4"}},
        {{"CALL", "G4QRC"}, {"QSO_DATE", "20260102"}, {"TIME_ON", "120000"}, {"BAND", "20m"}},
        {{"CALL", "G4QRD"}, {"QSO_DATE", "20260102"}, {"TIME_ON", "120100"}, {"BAND", "20m"}, {"MODE", "NEWMODE"}, {"GRIDSQUARE", "ZZ99ZZ"}},
        {{"CALL", "G4QRE/MM"}, {"QSO_DATE", "20251231"}, {"TIME_ON", "235959"}, {"BAND", "40m"}, {"MODE", "CW"}, {"GRIDSQUARE", "IO91"}},
        {{"CALL", "VK6QRF"}, {"QSO_DATE", "19690704"}, {"TIME_ON", "230000"}, {"BAND", "20m"}, {"MODE", "CW"}, {"GRIDSQUARE", "OF78AA"},
         {"LOTW_QSL_RCVD", "Y"}},
    });
}

QMap<QString, qint64> counts(const QVector<StatisticsEntry>& entries)
{
    QMap<QString, qint64> out;
    for (const StatisticsEntry& entry : entries) {
        if (entry.contacts > 0) { out.insert(entry.name, entry.contacts); }
    }
    return out;
}
QMap<QString, qint64> counts(const QJsonObject& json)
{
    QMap<QString, qint64> out;
    for (auto it = json.begin(); it != json.end(); ++it) { out.insert(it.key(), it.value().toInteger()); }
    return out;
}
template <typename T>
qint64 sum(const QVector<T>& entries)
{
    return std::accumulate(entries.cbegin(), entries.cend(), qint64(0),
                           [](qint64 so, const StatisticsEntry& entry) { return so + entry.contacts; });
}

// The logbook window with the statistics and the Log panel in it.
struct Desk {
    QTemporaryDir dir;
    FakeLogbookAccess log;
    std::unique_ptr<LogbookWindow> window;
    explicit Desk(bool full)
    {
        log.openLog(dir.filePath("log.sqlite"));
        if (full) { log.worker->ask<bool>(&log, [](LogbookStore& store) { return fill(store); }, {}); }
        window = std::make_unique<LogbookWindow>(&log, WavelogSync::Reader{});
        window->panels()->addKind("stats", LogbookLayouts::panelTitle("stats"),
                                  [this](QWidget* parent) { return new StatisticsPanel(&log, parent); });
        window->panels()->addKind("log", LogbookLayouts::panelTitle("log"),
                                  [this](QWidget* parent) { return new LogTablePanel(&log, parent); });
        window->resize(1512, 869);
        window->showLayout("Stats");
        window->show();
    }
    StatisticsPanel* stats() const { return dynamic_cast<StatisticsPanel*>(window->panels()->panel("stats")); }
    LogTablePanel* table() const { return dynamic_cast<LogTablePanel*>(window->panels()->panel("log")); }
};

} // namespace

class TestLogStatistics : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
        AppSettings::instance().setValue("User/GridSquare", "EM85AA");
    }

    void theInventedLogIsAsWorkedOutByHand()
    {
        QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/statistics-expected.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonObject expected = QJsonDocument::fromJson(file.readAll()).object();
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")) && fill(store));
        const StatisticsResult got = statistics(store, {}, {expected["home"].toString(), true});
        QCOMPARE(got.problem, QString());
        QCOMPARE(got.all.contacts, expected["contacts"].toInteger());
        QCOMPARE(got.confirmed.contacts, expected["confirmed"].toInteger());
        QCOMPARE(got.stations, expected["stations"].toInteger());
        QCOMPARE(got.gridSquares, expected["gridSquares"].toInt());
        QCOMPARE(got.countriesWorked, expected["countries"].toObject().size());
        QVERIFY(got.bestDay());
        QCOMPARE(got.bestDay()->name, expected["bestDay"]["day"].toString());
        QCOMPARE(got.bestDay()->contacts, expected["bestDay"]["contacts"].toInteger());
        QCOMPARE(counts(got.hours), counts(expected["hours"].toObject()));
        QCOMPARE(counts(got.days), counts(expected["days"].toObject()));
        QCOMPARE(counts(got.modes), counts(expected["modes"].toObject()));
        QCOMPARE(counts(got.countries), counts(expected["countries"].toObject()));

        const QJsonObject bands = expected["bands"].toObject();
        QCOMPARE(got.bands.size(), bands.size());
        for (const StatisticsEntry& band : got.bands) {
            QCOMPARE(band.contacts, bands[band.name]["contacts"].toInteger());
            QCOMPARE(band.confirmed, bands[band.name]["confirmed"].toInteger());
        }
        QCOMPARE(got.bands.first().name, "80m"); // The longest wave first.
        QCOMPARE(got.bandHours.size(), bands.size());
        for (const StatisticsBandHours& band : got.bandHours) {
            QCOMPARE(counts(band.hours), counts(expected["hoursOnBands"][band.band].toObject()));
        }
        const QJsonObject years = expected["years"].toObject();
        QCOMPARE(got.years.size(), years.size());
        for (const StatisticsYear& year : got.years) {
            QMap<QString, qint64> parts;
            for (const auto& [band, many] : year.bands) { parts.insert(band, many); }
            QCOMPARE(parts, counts(years[year.name].toObject()));
        }
        const QJsonArray miles = expected["miles"].toArray();
        QCOMPARE(got.distances.size(), miles.size() + 1);
        for (qsizetype i = 0; i < miles.size(); ++i) {
            const StatisticsDistance& group = got.distances.at(i);
            QCOMPARE(group.range.atLeast, miles.at(i)["atLeast"].toInt());
            QCOMPARE(group.range.below, miles.at(i)["below"].toInt());
            QCOMPARE(group.contacts, miles.at(i)["contacts"].toInteger());
        }
        QVERIFY(got.distances.last().range.unknown);
        QCOMPARE(got.distances.last().contacts, expected["noDistance"].toInteger());
        const auto sameContact = [](const FarthestContact& contact, const QJsonValue& wanted) {
            QCOMPARE(contact.callsign, wanted["callsign"].toString());
            QCOMPARE(contact.at.toUTC().date().toString(Qt::ISODate), wanted["day"].toString());
            QVERIFY(std::abs(contact.distance - wanted["miles"].toDouble()) < 0.2);
        };
        QVERIFY(got.farthest);
        sameContact(*got.farthest, expected["farthest"]);
        QCOMPARE(got.farthestOnBand.size(), bands.size());
        for (const FarthestContact& contact : got.farthestOnBand) { sameContact(contact, expected["farthestOnBands"][contact.band]); }
    }

    void everyFigureOpensThatManyContacts_data()
    {
        QTest::addColumn<QJsonObject>("filter");
        QTest::addColumn<QString>("home");
        QTest::addColumn<bool>("miles");
        QTest::newRow("whole log") << QJsonObject() << "EM85AA" << true;
        QTest::newRow("kilometers") << QJsonObject() << "EM85AA" << false;
        QTest::newRow("no grid square") << QJsonObject() << "" << true;
        QTest::newRow("filtered") << QJsonObject{{"bands", QJsonArray{"20m", "40m", "77m"}}, {"confirmed", false}} << "EM85AA" << true;
        QTest::newRow("dates within a day") << QJsonObject{{"from", "2023-12-28T01:00:00Z"}, {"to", "2026-01-02T12:00:30Z"}} << "EM85AA" << true;
        QTest::newRow("opened from a figure")
            << QJsonObject{{"hour", 12}, {"distances", QJsonArray{QJsonObject{{"from", "FN42"}, {"units", "km"}, {"below", 6000}}}}}
            << "EM85AA" << true;
        // The awards that eQSL and QRZ confirm too, and one that leaves out a band.
        QTest::newRow("prefixes") << QJsonObject{{"award", "wpx"}} << "EM85AA" << true;
        QTest::newRow("confirmed grids") << QJsonObject{{"award", "grids"}, {"confirmed", true}} << "EM85AA" << true;
        QTest::newRow("states") << QJsonObject{{"award", "states"}} << "EM85AA" << true;
        QTest::newRow("deleted") << QJsonObject{{"deleted", true}} << "EM85AA" << true;
    }
    void everyFigureOpensThatManyContacts()
    {
        QFETCH(QJsonObject, filter);
        QFETCH(QString, home);
        QFETCH(bool, miles);
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")) && fill(store));
        QCOMPARE(store.apply(incomplete()).status, ApplyResult::Status::Applied);
        ChangeSet gone;
        gone.opId = QUuid::createUuid();
        for (const LogContact& contact : store.page({}, {}, 4, 5).rows) { gone.changes.append({contact.uid, LogAction::Delete, 1, {}}); }
        QCOMPARE(store.apply(gone).status, ApplyResult::Status::Applied);

        const LogFilter asked = LogFilter::fromJson(filter);
        const qint64 all = store.page(asked, {}, 0, 0).total;
        QVERIFY(all > 0);
        const StatisticsResult got = statistics(store, asked, {home, miles});
        QCOMPARE(got.problem, QString());
        QCOMPARE(got.all.contacts, all);
        QCOMPARE(sum(got.hours), all);
        QCOMPARE(sum(got.bands), all);
        QCOMPARE(sum(got.days), all);
        QCOMPARE(sum(got.years), all);
        QCOMPARE(sum(got.modes), all);
        QCOMPARE(sum(got.countries), all);
        QCOMPARE(sum(got.distances), all);

        const auto opens = [&store](const StatisticsEntry& entry) {
            const qint64 found = store.page(LogFilter::fromJson(entry.filter.toJson()), {}, 0, 0).total;
            QVERIFY2(found == entry.contacts && store.error().isEmpty(),
                     qPrintable(QStringLiteral("%1: %2 and not %3").arg(entry.name).arg(found).arg(entry.contacts)));
        };
        opens(got.all);
        opens(got.confirmed);
        for (const auto* list : {&got.hours, &got.bands, &got.modes, &got.countries}) {
            for (const StatisticsEntry& entry : *list) { opens(entry); }
        }
        for (const StatisticsEntry& year : got.years) { opens(year); }
        for (const StatisticsEntry& group : got.distances) { opens(group); }
        // Enough of the days: the first and last and every seventh.
        for (qsizetype i = 0; i < got.days.size(); i += 7) { opens(got.days.at(i)); }
        opens(got.days.last());
        // The light strip of a band is what "confirmed" finds there.
        qint64 strips = 0;
        for (const StatisticsEntry& band : got.bands) {
            strips += band.confirmed;
            if (asked.confirmed == 0) { continue; }
            LogFilter confirmed = band.filter;
            confirmed.confirmed = 1;
            QCOMPARE(band.confirmed, store.page(confirmed, {}, 0, 0).total);
        }
        QCOMPARE(strips, got.confirmed.contacts);
        qint64 onBands = 0;
        for (const StatisticsBandHours& band : got.bandHours) {
            QCOMPARE(band.hours.size(), 24);
            onBands += sum(band.hours);
            for (const StatisticsEntry& hour : band.hours) { opens(hour); }
        }
        QCOMPARE(onBands, all);
        QVERIFY(got.farthest); // The invented contacts say where they were made.
        QVector<FarthestContact> far = got.farthestOnBand;
        if (got.farthest) { far.append(*got.farthest); }
        for (const FarthestContact& contact : std::as_const(far)) {
            const LogPage page = store.page(LogFilter::fromJson(contact.filter.toJson()), {}, 0, 9);
            QCOMPARE(page.total, 1);
            QCOMPARE(page.rows.first().uid, contact.uid);
        }
    }

    void whatIsNotKnownIsSaid()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        QCOMPARE(store.apply(incomplete()).status, ApplyResult::Status::Applied);
        const StatisticsResult got = statistics(store, {}, kHome);
        QCOMPARE(counts(got.bands), (QMap<QString, qint64>{{"40m", 1}, {"20m", 3}, {"", 2}}));
        QCOMPARE(counts(got.modes), (QMap<QString, qint64>{{"CW", 3}, {"PHONE", 1}, {"DATA", 1}, {"", 1}}));
        QCOMPARE(got.countries.last().name, QString()); // At sea.
        QCOMPARE(got.countries.last().contacts, 1);
        QCOMPARE(got.distances.last().contacts, 3); // None, half of one, and one there is not.
        QCOMPARE(counts(got.hours), (QMap<QString, qint64>{{"0", 1}, {"12", 2}, {"23", 3}}));
        QCOMPARE(got.years.first().name, "1969");
        QCOMPARE(got.farthest->callsign, "VK6QRF");

        const StatisticsResult none = statistics(store, LogFilter::fromJson({{"text", "nobody"}}), kHome);
        QCOMPARE(none.problem, QString());
        QCOMPARE(none.all.contacts, 0);
        QVERIFY(!none.bestDay() && !none.farthest);
    }

    // From the contact's own grid square when it has one that is one, and from
    // the station's when not.
    void distancesRunFromWhereTheContactWasMade()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        const auto made = [](const char* call, const char* time, const char* band, const char* mine) {
            return QMap<QString, QString>{{"CALL", call}, {"QSO_DATE", "20260101"}, {"TIME_ON", time}, {"BAND", band}, {"MODE", "CW"},
                                          {"GRIDSQUARE", "EM85AA"}, {"MY_GRIDSQUARE", mine}};
        };
        // From New Zealand, from beside the other station, and three from the
        // station itself: with nothing, and with what is no grid square.
        QCOMPARE(store.apply(contacts({made("W1QRA", "120000", "20m", "RE78"), made("W1QRB", "120100", "40m", "em85aa07"),
                                       made("W1QRC", "120200", "80m", ""), made("W1QRD", "120300", "80m", "ZZ99"),
                                       made("W1QRE", "120400", "80m", "home")})).status, ApplyResult::Status::Applied);
        const auto far = [&store](const char* home) { return statistics(store, {}, {home, true}); };
        const auto groups = [&store](const StatisticsResult& of) {
            QStringList out;
            for (const StatisticsDistance& group : of.distances) {
                if (group.contacts == 0) { continue; }
                const qint64 opened = store.page(LogFilter::fromJson(group.filter.toJson()), {}, 0, 0).total;
                out << QStringLiteral("%1: %2, %3").arg(group.range.unknown ? -1 : group.range.atLeast).arg(group.contacts).arg(opened);
            }
            return out;
        };
        StatisticsResult got = far("EM85AA"); // Beside the other station too.
        QCOMPARE(groups(got), (QStringList{"0: 4, 4", "7500: 1, 1"}));
        QCOMPARE(got.farthest->callsign, "W1QRA");
        QCOMPARE(got.farthestOnBand.size(), 3);
        QCOMPARE(got.farthestOnBand.first().callsign, "W1QRE"); // The newest of three as far.
        got = far("CM87"); // The station has moved to California. Only the three follow.
        QCOMPARE(groups(got), (QStringList{"0: 1, 1", "1000: 3, 3", "7500: 1, 1"}));
        got = far("");
        QCOMPARE(groups(got), (QStringList{"0: 1, 1", "7500: 1, 1", "-1: 3, 3"}));
        QCOMPARE(got.farthestOnBand.size(), 2);

        FakeLogbookAccess log;
        log.openLog(dir.filePath("panel.sqlite"));
        AppSettings::instance().setValue("User/GridSquare", "");
        StatisticsPanel panel(&log);
        panel.resize(870, 1300);
        panel.show();
        log.apply(contacts({made("W1QRC", "120200", "80m", "")}), {});
        QTRY_COMPARE(panel.result().all.contacts, 1);
        QVERIFY(!panel.findChild<QWidget*>("statsDistances")->isVisible()); // Neither says where from.
        log.apply(contacts({made("W1QRA", "120000", "20m", "RE78")}), {});
        QTRY_COMPARE(panel.result().all.contacts, 2);
        QVERIFY(panel.findChild<QWidget*>("statsDistances")->isVisible());
        QVERIFY(panel.findChild<QWidget*>("statsFarthest")->isVisible());
    }

    void theNewFiltersSurviveJson()
    {
        LogFilter filter;
        filter.hour = 0;
        filter.distances = {{"EM85AA", true, 500, 1000, false}, {"EM85AA", false, 0, 0, true}};
        filter.missing = {"band", "country"};
        filter.contacts = {QUuid::createUuid()};
        const QJsonObject json = filter.toJson();
        QCOMPARE(json.size(), 4);
        const LogFilter back = LogFilter::fromJson(json);
        QCOMPARE(back.toJson(), json);
        QCOMPARE(back.hour, 0);
        QCOMPARE(back.distances, filter.distances);
        QCOMPARE(back.contacts, filter.contacts);
        QCOMPARE(LogFilter::fromJson({}).hour, -1);
    }

    void figuresOpenTheirContactsInTheLog()
    {
        Desk desk(true);
        StatisticsPanel* const stats = desk.stats();
        QTRY_COMPARE(stats->result().all.contacts, 200);
        stats->findChild<QAbstractButton*>("statsFarthestOne")->click();
        QVERIFY(desk.table() && desk.table()->isVisible());
        QTRY_COMPARE(desk.table()->shownCount(), 1);
        QTRY_COMPARE(stats->result().all.contacts, 1); // It counts what the Log panel shows.
        stats->findChild<QAbstractButton*>("statsWholeLog")->click();
        QTRY_COMPARE(desk.table()->shownCount(), 200);
        QTRY_COMPARE(stats->result().all.contacts, 200);

        // With the mouse, on the first band.
        const StatisticsEntry band = stats->result().bands.first();
        QWidget* const bands = stats->findChild<QWidget*>("statsBands");
        QTest::mouseClick(bands, Qt::LeftButton, {}, QPoint(bands->width() / 2, 8));
        QCOMPARE(desk.table()->filter().bands, QStringList(band.name));
        QTRY_COMPARE(desk.table()->shownCount(), band.contacts);
        stats->findChild<QAbstractButton*>("statsWholeLog")->click();
        QTRY_COMPARE(stats->result().all.contacts, 200);

        // With the keys: hour 0 of all bands, one to the right, and one down.
        QWidget* const hours = stats->findChild<QWidget*>("statsHours");
        hours->setFocus(Qt::TabFocusReason);
        if (hours->accessibleDescription().isEmpty()) { QTest::keyClick(hours, Qt::Key_Right); } // No window in front.
        QTest::keyClick(hours, Qt::Key_Right);
        QTest::keyClick(hours, Qt::Key_Return);
        QCOMPARE(desk.table()->filter().hour, 1);
        QTRY_COMPARE(desk.table()->shownCount(), 8);
        QTRY_VERIFY(desk.table()->findChild<QAbstractButton*>("logCrumb"));
        QVERIFY(desk.table()->findChild<QAbstractButton*>("logCrumb")->text().startsWith("01:00 to 01:59 UTC"));
    }

    void anAnswerToAnOlderQuestionIsDropped()
    {
        Desk desk(true);
        StatisticsPanel* const stats = desk.stats();
        QTRY_COMPARE(stats->result().all.contacts, 200);
        QVector<qint64> seen;
        LogFilter first;
        first.bands = {"80m"};
        LogFilter second;
        second.bands = {"20m"};
        stats->showContacts(first);
        stats->showContacts(second);
        for (int i = 0; i < 200 && stats->result().all.contacts != 35; ++i) {
            seen.append(stats->result().all.contacts);
            QTest::qWait(10);
        }
        QCOMPARE(stats->result().all.contacts, 35);
        QVERIFY(!seen.contains(33));
        QTest::qWait(100);
        QCOMPARE(stats->result().all.contacts, 35);
    }

    void anEmptyLogSaysSo()
    {
        Desk desk(false);
        QLabel* const words = desk.stats()->findChild<QLabel*>("statsEmpty");
        QTRY_VERIFY(words->isVisible());
        QCOMPARE(words->text(), "No contacts yet");
        QVERIFY(!desk.stats()->findChild<QWidget*>("statsHours")->isVisible());
        // The first one is counted by itself.
        desk.log.apply(contacts({{{"CALL", "W1QRA"}, {"QSO_DATE", "20260101"}, {"TIME_ON", "120000"}, {"BAND", "20m"}, {"MODE", "CW"}}}), {});
        QTRY_VERIFY(desk.stats()->findChild<QWidget*>("statsHours")->isVisible());
        QVERIFY(!words->isVisible());
        LogFilter filter;
        filter.bands = {"40m"};
        desk.stats()->showContacts(filter);
        QTRY_COMPARE(words->text(), "No contacts match the filters of the Log panel.");
    }

    void fitsAtEverySize()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        log.worker->ask<bool>(&log, [](LogbookStore& store) { return fill(store); }, {});
        StatisticsPanel panel(&log);
        panel.resize(panel.usableMinimum());
        panel.show();
        QTRY_COMPARE(panel.result().all.contacts, 200);
        auto* const scroll = panel.findChild<QScrollArea*>("statsScroll");
        QWidget* const board = scroll->widget();
        for (const QSize size : {QSize(300, 200), QSize(430, 700), QSize(599, 400), QSize(600, 900), QSize(870, 440), QSize(1000, 700),
                                 QSize(1484, 700), QSize(2540, 1300), QSize(300, 3000)}) {
            panel.resize(size);
            QCoreApplication::processEvents();
            QCOMPARE(panel.size(), size);
            const bool bar = scroll->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOn;
            // The bar is there only when the rest does not fit, and the tiles go from edge to edge.
            QCOMPARE(bar, board->height() > scroll->height());
            QCOMPARE(board->width(), scroll->viewport()->width());
            int right = 0;
            int bottom = 0;
            for (const QWidget* const tile : board->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
                if (tile->isHidden()) { continue; }
                QVERIFY(tile->x() >= 0);
                right = std::max(right, tile->geometry().right() + 1);
                bottom = std::max(bottom, tile->geometry().bottom() + 1);
                for (const QWidget* const part : tile->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
                    QVERIFY2(part->isHidden() || tile->rect().contains(part->geometry()), qPrintable(part->objectName()));
                }
            }
            QCOMPARE(right, board->width() - 8);
            QCOMPARE(bottom, board->height() - 8);
        }
    }
};

QTEST_MAIN(TestLogStatistics)
#include "tst_log_statistics.moc"
