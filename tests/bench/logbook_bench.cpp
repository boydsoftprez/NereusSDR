// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original measurement of the station logbook with a large log.
//
// Not a test: nothing builds or runs it unasked, and it fails for no figure.
// docs/development/logbook-speed.md says how to run it and has the targets.
// The contacts are invented, and every service is a stand-in on this computer.
//
//   logbook_bench --log large.adi [--only upgrade,window,...]
//   logbook_bench --log large.adi --only wavelog --keep log.sqlite
//   logbook_bench --log large.adi --only wavelog --have log.sqlite
//   logbook_bench --log large.adi --only map
//   logbook_bench --log large.adi --audio
#include "LogbookDevices.h"
#include "MainThreadHold.h"
#include "core/AppSettings.h"
#include "core/P1RadioConnection.h"
#include "core/WsjtxClient.h"
#include "core/logbook/Awards.h"
#include "core/logbook/WsjtxLogging.h"
#include "core/wdsp_api.h"
#include "fakes/FakeWavelogServer.h"
#include "fakes/P1FakeRadio.h"
#include "fakes/WavelogTestLog.h"
#include "gui/logbook/LogTableModel.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/PanelArea.h"
#include "gui/logbook/panels/AlertsPanel.h"
#include "gui/logbook/panels/AwardsPanel.h"
#include "gui/logbook/panels/BandMapPanel.h"
#include "gui/logbook/panels/CheckLogPanel.h"
#include "gui/logbook/panels/ConfirmationsPanel.h"
#include "gui/logbook/panels/ContestPanel.h"
#include "gui/logbook/panels/ImportPreview.h"
#include "gui/logbook/panels/LogTablePanel.h"
#include "gui/logbook/panels/MapPanel.h"
#include "gui/logbook/panels/NewContactPanel.h"
#include "gui/logbook/panels/OnAirPanel.h"
#include "gui/logbook/panels/ParksPanel.h"
#include "gui/logbook/panels/QrzLogbookPanel.h"
#include "gui/logbook/panels/StationPanel.h"
#include "gui/logbook/panels/StatisticsPanel.h"
#include "gui/logbook/panels/WsjtxPanel.h"
#include "models/SpotModel.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LiveSpots.h"
#include "models/logbook/LocalLogbookAccess.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QPushButton>
#include <QTimeZone>
#include <QtTest>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <thread>
#include <vector>

#ifdef Q_OS_MAC
#include <pthread/qos.h>
#endif

using namespace NereusSDR;
using namespace NereusSDR::Test;

namespace {

constexpr int kPatienceMs = 15 * 60 * 1000;
const QDateTime kNow(QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc());

[[noreturn]] void stop(const QString& why)
{
    std::fprintf(stderr, "logbook_bench: %s\n", qPrintable(why));
    std::exit(1);
}

QString machineLoad()
{
#ifdef Q_OS_WIN
    return QStringLiteral("not known");
#else
    double load[3]{};
    return getloadavg(load, 3) == 3 ? QString::number(load[0], 'f', 1) : QStringLiteral("not known");
#endif
}

// Lets the program work until this holds, and looks after everything it does.
// QTest::qWaitFor sleeps 10 ms at a time, too long for these figures.
void until(const std::function<bool()>& holds, const char* what, int lookMs = 1)
{
    QTimer look; // So that what no event tells of is seen too.
    look.setTimerType(Qt::PreciseTimer);
    look.start(lookMs);
    QElapsedTimer waited;
    waited.start();
    while (!holds()) {
        if (waited.hasExpired(kPatienceMs)) { stop(QStringLiteral("gave up waiting for %1").arg(QLatin1String(what))); }
        QCoreApplication::processEvents(QEventLoop::AllEvents | QEventLoop::WaitForMoreEvents);
    }
}

// Until the log has answered everything and what it said is on screen. An
// answer that comes at once, several times in a row, is one of an idle log.
void settle(LogbookWorker& log)
{
    int atOnce = 0;
    QObject context;
    while (atOnce < 6) {
        QElapsedTimer asked;
        asked.start();
        bool answered = false;
        log.ask<bool>(&context, [](LogbookStore&) { return true; }, [&answered](bool) { answered = true; });
        until([&answered] { return answered; }, "the log");
        atOnce = asked.nsecsElapsed() < 1'500'000 ? atOnce + 1 : 0;
        QCoreApplication::processEvents();
    }
}

double msOf(const QElapsedTimer& timer) { return double(timer.nsecsElapsed()) / 1e6; }

// Prints each figure as a line of a table: the middle one of several and the worst.
void tell(const QString& what, std::vector<double> ms, const QString& target)
{
    std::sort(ms.begin(), ms.end());
    const auto words = [](double value) {
        return value >= 10000 ? QString::number(value / 1000, 'f', 1) + " s" : QString::number(value, 'f', value < 10 ? 1 : 0) + " ms";
    };
    std::printf("| %s | %s | %s | %s | %d | %s |\n", qPrintable(what), qPrintable(target), qPrintable(words(ms[ms.size() / 2])),
                qPrintable(words(ms.back())), int(ms.size()), qPrintable(machineLoad()));
    std::fflush(stdout);
}
void say(const QString& words)
{
    std::printf("\n%s\n\n", qPrintable(words));
    std::fflush(stdout);
}

// ---- the upgrade -----------------------------------------------------------

void measureUpgrade(const QByteArray& adif)
{
    QTemporaryDir dir;
    const QString path = dir.filePath("station-logbook.sqlite");
    int count = 0;
    {
        RawLog raw(path);
        // As version 1 made it.
        bool ok = raw.run("CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                          "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)")
            && raw.run("CREATE INDEX contacts_time ON contacts(utc DESC,id DESC)")
            && raw.run("CREATE INDEX contacts_call ON contacts(callsign,utc)")
            && raw.run("CREATE TABLE wavelog_pending (destination TEXT NOT NULL, contact_id INTEGER NOT NULL REFERENCES contacts(id),"
                       "PRIMARY KEY(destination,contact_id))")
            && raw.run("CREATE TABLE book_identity (singleton INTEGER PRIMARY KEY,book TEXT)")
            && raw.run("PRAGMA user_version=1") && raw.db.transaction();
        qsizetype from = adif.indexOf("<EOH>") + 5;
        while (ok) {
            const qsizetype end = adif.indexOf("<EOR>", from);
            if (end < 0) { break; }
            const QByteArray record = adif.mid(from, end + 5 - from).trimmed();
            from = end + 5;
            const auto fields = LogbookStore::fieldsIn(record);
            const QDateTime at = QDateTime(QDate::fromString(fields["QSO_DATE"], "yyyyMMdd"),
                                           QTime::fromString(fields["TIME_ON"], "HHmmss"), QTimeZone::utc());
            ok = raw.run("INSERT INTO contacts(callsign,utc,band,mode,adif) VALUES(?,?,?,?,?)",
                         {fields["CALL"], at.toSecsSinceEpoch(), fields["BAND"], fields["MODE"], record});
            ++count;
        }
        if (!ok || !raw.db.commit()) { stop("the version 1 log could not be made"); }
    }
    QElapsedTimer timer;
    timer.start();
    LogbookStore store;
    if (!store.open(path) || !store.upgradeNotice().isEmpty()) { stop("the upgrade failed: " + store.error() + store.upgradeNotice()); }
    tell(QStringLiteral("Upgrade of a version 1 log with %1 contacts").arg(count), {msOf(timer)}, "none set");
}

// ---- import ----------------------------------------------------------------

// Through the dialog, as an operator does.
void import(LogbookAccess& log, const QString& file, int expected, bool print)
{
    ImportPreview dialog(&log, nullptr);
    auto* const add = dialog.findChild<QPushButton*>(QStringLiteral("importAdd"));
    auto* const send = dialog.findChild<QPushButton*>(QStringLiteral("importSend"));
    QElapsedTimer timer;
    timer.start();
    dialog.start(file);
    until([add] { return add->isVisible(); }, "the import's preview");
    const double read = msOf(timer);
    if (dialog.plan().fresh != expected) { stop(QStringLiteral("the import found %1 new contacts").arg(dialog.plan().fresh)); }
    timer.restart();
    add->click();
    until([send] { return send->isVisible(); }, "the import");
    const double added = msOf(timer);
    if (print) {
        tell(QStringLiteral("Import of %1 contacts: reading and comparing").arg(expected), {read}, "none set");
        tell(QStringLiteral("Import of %1 contacts: adding").arg(expected), {added}, "none set");
    }
    dialog.reject();
}

// ---- the window ------------------------------------------------------------

// The logbook window with its real panels, as MainWindow::setupLogbookPanels
// makes them, and the radio on 20m.
struct Station {
    explicit Station(LogbookAccess& access)
        : log(access), live(&spots, &access, nullptr, [] { return kNow; }),
          wsjtx(&client, [&access] { return &access; }, dir.filePath("waiting.json"), nullptr, {60000, 0})
    {
        contact.setLogbook(&access);
        contact.setRadio(radio());
        live.lightLampOf(&contact);
        const char* const calls[] = {"SM0QRA", "OH0QRB", "JA0QRC", "3B8QXA", "VP8QXB", "K0QRR"};
        int index = 0;
        for (const char* const call : calls) {
            ++index;
            spots.applySpotStatus(index, {{"callsign", call}, {"rx_freq", QString::number(14.2 + index * 0.01, 'f', 6)},
                                            {"mode", "USB"}, {"source", "Cluster"},
                                            {"timestamp", QString::number(kNow.addSecs(-60 * index).toSecsSinceEpoch())}});
        }
    }
    static RadioNow radio() { return {14225000, "20m", "SSB", "USB", "A", 100, true}; }
    std::unique_ptr<LogbookWindow> open(const QString& layout)
    {
        auto window = std::make_unique<LogbookWindow>(&log, [] {
            return std::optional<WavelogRadio>(WavelogRadio{{14225000, QStringLiteral("USB"), 'A'}, std::nullopt});
        }, nullptr, [] { return kNow; });
        const auto put = [&window](const char* id, const std::function<LogbookPanel*(QWidget*)>& make) {
            window->panels()->addKind(QLatin1String(id), LogbookLayouts::panelTitle(QLatin1String(id)), make);
        };
        const GoToSpot stay = [](int) { return QString(); };
        put("new", [this, stay](QWidget* parent) {
            auto* const panel = new NewContactPanel(&contact, nullptr, parent);
            panel->setSpots(&live, stay);
            return panel;
        });
        put("station", [this](QWidget* parent) { return new StationPanel(&contact, nullptr, parent); });
        put("log", [this](QWidget* parent) { return new LogTablePanel(&log, parent, [] { return kNow; }); });
        put("map", [this, stay](QWidget* parent) {
            auto* const panel = new MapPanel(&log, parent, [] { return kNow; });
            panel->setSpots(&live, stay);
            return panel;
        });
        put("stats", [this](QWidget* parent) { return new StatisticsPanel(&log, parent); });
        put("awards", [this](QWidget* parent) { return new AwardsPanel(&log, parent); });
        put("checkLog", [this](QWidget* parent) { return new CheckLogPanel(&log, parent); });
        put("confirmations", [this](QWidget* parent) { return new ConfirmationsPanel(&log, parent); });
        put("qrzLogbook", [this](QWidget* parent) { return new QrzLogbookPanel(&log, parent); });
        put("contest", [this](QWidget* parent) { return new ContestPanel(contact.contest(), parent); });
        put("onAir", [this, stay](QWidget* parent) { return new OnAirPanel(&live, &contact, stay, parent); });
        put("bandMap", [this, stay](QWidget* parent) {
            return new BandMapPanel(&live, &contact, stay, [](double) { return QString(); }, parent);
        });
        put("parks", [this, stay](QWidget* parent) { return new ParksPanel(&live, &contact, stay, parent); });
        put("alerts", [this](QWidget* parent) { return new AlertsPanel(&live, parent); });
        put("wsjtx", [this, stay](QWidget* parent) {
            auto* const panel = new WsjtxPanel(&wsjtx, parent);
            panel->setSpots(&live, stay);
            return panel;
        });
        window->showLayout(layout);
        window->resize(1512, 869);
        window->show();
        return window;
    }

    QTemporaryDir dir;
    LogbookAccess& log;
    ContactInProgress contact{nullptr, [] { return kNow; }};
    SpotModel spots;
    LiveSpots live;
    WsjtxClient client;
    WsjtxLogging wsjtx;
};

void measureWindow(LogbookAccess& log, const QString& only)
{
    Station station(log);
    settle(*log.log());
    for (const QString& layout : LogbookLayouts::names()) {
        if (layout == "Sync" || (!only.isEmpty() && layout != only)) { continue; } // Shows the services, and nothing of the log's size.
        std::vector<double> times, held;
        for (int i = 0; i < 5; ++i) {
            QElapsedTimer timer;
            timer.start();
            MainThreadHold hold; // The radio of a Core in this window waits as long.
            const auto window = station.open(layout);
            if (layout == "Review") {
                // Its check goes through every contact, a few at a time, long after the window can be used.
                auto* const table = dynamic_cast<LogTablePanel*>(window->panels()->panel(QStringLiteral("log")));
                until([table] { return table->model()->isCurrent() && table->shownCount() > 0; }, "the log table");
                QCoreApplication::processEvents();
            } else {
                settle(*log.log());
            }
            times.push_back(msOf(timer));
            held.push_back(hold.worstMs());
            if (layout == "Review" && i == 4) {
                settle(*log.log());
                tell("Review: the check of the whole log, in the background", {msOf(timer)}, "none set");
            }
        }
        tell(QStringLiteral("Window open, %1").arg(layout), times, "under 1 s");
        tell(QStringLiteral("Window open, %1: the longest its thread was held").arg(layout), held, "none set");
    }
}

void measureForm(LogbookAccess& log)
{
    Station station(log);
    const auto window = station.open(LogbookLayouts::names().first());
    settle(*log.log());
    auto* const call = window->panels()->panel(QStringLiteral("new"))->findChild<QLineEdit*>(QStringLiteral("call"));
    std::vector<double> shown, answered, saved;
    const QStringList calls{"W0QRA", "K1QSB", "JA3QTC", "G2QUD", "VE4QRE", "OH5QSF", "DL6QTG", "ZL7QUH", "I8QRI", "PY9QSJ"};
    for (const QString& typed : calls) {
        call->setFocus();
        for (const QChar key : typed) {
            QElapsedTimer timer;
            timer.start();
            QTest::keyClick(call, key.toLatin1());
            QCoreApplication::processEvents(); // Which paints it.
            shown.push_back(msOf(timer));
            until([&station] { return station.contact.isLogKnown(); }, "what the log has of a station");
            QCoreApplication::processEvents();
            answered.push_back(msOf(timer));
        }
        settle(*log.log());
        bool done = false;
        QObject context;
        QObject::connect(&station.contact, &ContactInProgress::logged, &context, [&done] { done = true; });
        QObject::connect(&station.contact, &ContactInProgress::notLogged, &context, [](const QString& why) { stop("not logged: " + why); });
        QElapsedTimer timer;
        timer.start();
        QTest::keyClick(call, Qt::Key_Return);
        until([&done] { return done; }, "a contact to be saved");
        QCoreApplication::processEvents();
        saved.push_back(msOf(timer));
        QTest::qWait(400); // The panels read the log again after a quarter of a second.
        settle(*log.log());
    }
    tell("Key press: the letter is on screen", shown, "under 50 ms");
    tell("Key press: worked before is on screen", answered, "under 50 ms");
    tell("Save: Enter until the contact is in the log", saved, "under 100 ms");
}

void measureSearch(LogbookAccess& log)
{
    Station station(log);
    const auto window = station.open(QStringLiteral("Review"));
    settle(*log.log());
    auto* const panel = dynamic_cast<LogTablePanel*>(window->panels()->panel(QStringLiteral("log")));
    auto* const search = panel->findChild<QLineEdit*>(QStringLiteral("logSearch"));
    const auto shown = [panel] { return panel->model()->isCurrent(); };
    struct Case { const char* name; std::function<void(LogFilter&)> set; };
    const std::vector<Case> cases{
        {"20m", [](LogFilter& f) { f.bands = {"20m"}; }},
        {"phone on 20m and 40m", [](LogFilter& f) { f.bands = {"20m", "40m"}; f.modeGroups = {"PHONE"}; }},
        {"Japan", [](LogFilter& f) { f.countries = {"Japan"}; }},
        {"confirmed", [](LogFilter& f) { f.confirmed = 1; }},
        {"one year", [](LogFilter& f) { f.from = kNow.addYears(-1); f.to = kNow; }},
        {"first of each country", [](LogFilter& f) { f.first = "country"; }},
        {"first on each band", [](LogFilter& f) { f.first = "band"; }},
        {"20m, one country, confirmed", [](LogFilter& f) { f.bands = {"20m"}; f.countries = {"Japan"}; f.confirmed = 1; }}};
    std::vector<double> all;
    for (const Case& one : cases) {
        std::vector<double> times;
        for (int i = 0; i < 5; ++i) {
            panel->showFilter({});
            until(shown, "the log");
            settle(*log.log());
            LogFilter filter;
            one.set(filter);
            QElapsedTimer timer;
            timer.start();
            panel->showFilter(filter);
            until(shown, "a filter");
            QCoreApplication::processEvents();
            times.push_back(msOf(timer));
        }
        all.insert(all.end(), times.begin(), times.end());
        tell(QStringLiteral("Filter: %1").arg(QLatin1String(one.name)), times, "under 200 ms");
    }
    std::vector<double> found, typed;
    for (const char* const words : {"JA1QR", "K4", "Mockford", "japan example", "no such words"}) {
        for (int i = 0; i < 3; ++i) {
            panel->showFilter({});
            until(shown, "the log");
            settle(*log.log());
            LogFilter filter;
            filter.text = QLatin1String(words);
            QElapsedTimer timer;
            timer.start();
            panel->showFilter(filter);
            until(shown, "a search");
            QCoreApplication::processEvents();
            found.push_back(msOf(timer));

            panel->showFilter({});
            until(shown, "the log");
            settle(*log.log());
            search->setFocus();
            QTest::keyClicks(search, QString::fromLatin1(words).chopped(1));
            timer.restart();
            QTest::keyClick(search, words[qstrlen(words) - 1]);
            until([panel, words, shown] { return panel->filter().text == QLatin1String(words) && shown(); }, "a typed search");
            QCoreApplication::processEvents();
            typed.push_back(msOf(timer));
        }
    }
    tell("Search: the log's part", found, "under 200 ms");
    tell("Search: from the last letter, with the wait for more", typed, "under 200 ms");
}

void measureAwards(LogbookAccess& log)
{
    Station station(log);
    const auto window = station.open(QStringLiteral("Awards"));
    settle(*log.log());
    auto* const panel = dynamic_cast<AwardsPanel*>(window->panels()->panel(QStringLiteral("awards")));
    std::vector<double> times;
    for (int i = 0; i < 3; ++i) {
        for (const Award award : {Award::States, Award::CqZones, Award::Grids, Award::Wpx, Award::Parks, Award::Dxcc}) {
            QElapsedTimer timer;
            timer.start();
            panel->showAward(award);
            until([panel, award] { return panel->result().award == award; }, "an award");
            settle(*log.log());
            times.push_back(msOf(timer));
        }
    }
    tell("Awards: another award", times, "under 1 s");
}

void measureStatistics(LogbookAccess& log)
{
    Station station(log);
    const auto window = station.open(QStringLiteral("Stats"));
    settle(*log.log());
    auto* const panel = dynamic_cast<StatisticsPanel*>(window->panels()->panel(QStringLiteral("stats")));
    if (panel->result().all.contacts == 0) { stop("the statistics are empty"); }
    std::vector<double> times;
    for (const char* const band : {"20m", "40m", "15m", "", "80m"}) {
        LogFilter filter;
        if (*band) { filter.bands = {QLatin1String(band)}; }
        QElapsedTimer timer;
        timer.start();
        panel->showContacts(filter);
        settle(*log.log());
        times.push_back(msOf(timer));
    }
    tell("Statistics: of other contacts", times, "under 1 s");
}

// One picture of the map, with a path to every callsign as an operator with a
// grid square has it, and with two pixels a point as on a Retina screen.
void measureMap(LogbookAccess& log, int contacts)
{
    AppSettings::instance().setValue(QStringLiteral("User/GridSquare"), QStringLiteral("FN31"));
    Station station(log);
    const auto window = station.open(QStringLiteral("Map"));
    settle(*log.log());
    MapCanvas* const canvas = dynamic_cast<MapPanel*>(window->panels()->panel(QStringLiteral("map")))->canvas();
    const LogPlaces places = inLog<LogPlaces>(*log.log(), [](LogbookStore& store) { return store.places({}); });
    if (places.total != contacts || canvas->dots() != places.rows.size() || canvas->devicePixelRatioF() != 2) {
        stop("the map does not show the whole log at two pixels a point");
    }
    say(QStringLiteral("The map is %1 x %2 points, with %3 dots").arg(canvas->width()).arg(canvas->height()).arg(canvas->dots()));

    // From the pointer's move until the picture is drawn, a few points at a time as a hand does it.
    std::vector<double> dragged, replayed;
    for (const bool larger : {false, true}) {
        if (larger) { canvas->zoomBy(3); }
        canvas->repaint();
        QPoint at = canvas->rect().center();
        QTest::mousePress(canvas, Qt::LeftButton, {}, at);
        at += QPoint(20, 0); // It begins to move only after a few points.
        QTest::mouseMove(canvas, at);
        canvas->repaint();
        for (int i = 0; i < 40; ++i) {
            at += QPoint(i < 20 ? 7 : -7, i % 20 < 10 ? 3 : -3);
            QElapsedTimer timer;
            timer.start();
            QTest::mouseMove(canvas, at);
            canvas->repaint();
            dragged.push_back(msOf(timer));
        }
        QTest::mouseRelease(canvas, Qt::LeftButton, {}, at);
        tell(larger ? "Map: one picture while it is dragged, made three times larger" : "Map: one picture while it is dragged",
             std::exchange(dragged, {}), "33 ms");
    }
    canvas->resetView();
    // Month by month as "Play my log" goes. Most of the last steps add no dot, so those that do are told apart.
    std::vector<double> adding;
    const QDate first = places.months.first().first;
    const int months = 12 * (places.months.last().first.year() - first.year()) + places.months.last().first.month() - first.month();
    for (int month = 0; month <= months; month += 2) {
        const QDate next = first.addMonths(month + 1);
        const int before = canvas->dots();
        QElapsedTimer timer;
        timer.start();
        canvas->setReplay(QDateTime(next, QTime(0, 0), QTimeZone::utc()).toSecsSinceEpoch() - 1, next.toString(QStringLiteral("yyyy-MM")));
        canvas->repaint();
        const double took = msOf(timer);
        if (month > months - 24) { replayed.push_back(took); }
        if (month > 0 && canvas->dots() != before && canvas->dots() > places.rows.size() * 9 / 10) { adding.push_back(took); }
    }
    tell("Map: one step of the replay, near its end", replayed, "33 ms");
    if (!adding.empty()) { tell("Map: a step of the replay that adds dots, with 9 of 10 shown", adding, "33 ms"); }
}

// ---- devices ---------------------------------------------------------------

qint64 contactsHeld(LogbookWorker& log)
{
    return inLog<qint64>(log, [](LogbookStore& store) { return store.counts({}).contacts; });
}

bool hasAll(LogbookDevice& device, LogbookCore& core)
{
    return device.log->state() == LogbookAccess::State::Ready && device.log->waiting() == 0
        && RawLog(device.path).one("SELECT value FROM meta WHERE key='core_seq'")
            == RawLog(core.logPath).one("SELECT value FROM meta WHERE key='head_seq'");
}

void measureDevices(LogbookCore& core)
{
    constexpr int kLookMs = 20; // Opens both logs, so not every millisecond.
    const qint64 whole = contactsHeld(*core.logbook.worker());
    LogbookDevice first(core, "Kitchen table");
    first.open();
    QElapsedTimer timer;
    timer.start();
    if (!first.connect()) { stop("the first device did not connect"); }
    until([&] { return hasAll(first, core); }, "the first copy", kLookMs);
    const double unbroken = msOf(timer);
    if (contactsHeld(*first.log->log()) != whole) { stop("the first copy is not whole"); }
    const qsizetype pages = first.sent.size();
    tell("Snapshot to a new device", {unbroken}, "finishes");

    LogbookDevice second(core, "Travel laptop");
    second.open();
    if (!second.connect()) { stop("the second device did not connect"); }
    until([&] { return second.sent.size() >= pages / 2; }, "half of the second copy", kLookMs);
    second.disconnect();
    const qint64 half = contactsHeld(*second.log->log());
    if (half != 0) { stop(QStringLiteral("%1 contacts of a copy that was cut off are shown").arg(half)); }
    timer.restart();
    if (!second.connect()) { stop("the second device did not connect again"); }
    until([&] { return hasAll(second, core); }, "the second copy", kLookMs);
    tell("Snapshot cut off half way, from the new connection until it is whole", {msOf(timer)}, "finishes");
    if (contactsHeld(*second.log->log()) != whole) { stop("the second copy is not whole"); }

    std::vector<double> times;
    for (int i = 0; i < 10; ++i) {
        const QUuid uid = QUuid::createUuid();
        timer.restart();
        bool saved = false;
        first.log->apply(logbookSet({{uid, LogAction::Add, 0, logbookFields(QStringLiteral("K9Q%1").arg(QChar(u'A' + i)), i * 200)}}),
                         [&saved](const ApplyResult& result) { saved = result.status == ApplyResult::Status::Applied; });
        until([&] {
            return inLog<bool>(*second.log->log(), [uid](LogbookStore& store) { return store.contact(uid).has_value(); });
        }, "a contact on the other device", 5);
        times.push_back(msOf(timer));
        if (!saved) { stop("the contact was not saved"); }
        settle(*first.log->log());
    }
    tell("A contact from one device on another", times, "under 5 s");
}

// ---- Wavelog ---------------------------------------------------------------

// The same log, but for some that only one side has or that differ.
void fill(FakeWavelogServer& wavelog, const QString& path)
{
    RawLog raw(path);
    QSqlQuery query(raw.db);
    if (!query.exec("SELECT adif FROM contacts WHERE deleted_at IS NULL ORDER BY id")) { stop("the log could not be read"); }
    int n = 0;
    const auto put = [&wavelog](const QMap<QString, QString>& fields, const QString& name) {
        const QString day = fields["QSO_DATE"], time = fields["TIME_ON"].leftJustified(6, u'0');
        const QString at = QString("%1-%2-%3 %4:%5:%6").arg(day.left(4), day.mid(4, 2), day.mid(6), time.left(2), time.mid(2, 2), time.mid(4));
        QJsonObject contact{{"call", fields["CALL"]}, {"band", fields["BAND"]}, {"mode", fields["MODE"]}, {"qso_date", at},
                            {"qso_date_off", at}, {"name", name}};
        if (!fields["SUBMODE"].isEmpty()) { contact["submode"] = fields["SUBMODE"]; }
        if (!fields["FREQ"].isEmpty()) { contact["freq"] = QString::number(qRound64(fields["FREQ"].toDouble() * 1e6)); }
        for (const auto& [ours, theirs] : {std::pair{"RST_SENT", "rst_sent"}, {"RST_RCVD", "rst_rcvd"}, {"GRIDSQUARE", "gridsquare"},
                                           {"QTH", "qth"}, {"COMMENT", "comment"}, {"STATE", "state"}}) {
            contact[QLatin1StringView(theirs)] = fields[QLatin1StringView(ours)];
        }
        wavelog.put(contact);
    };
    while (query.next()) {
        QMap<QString, QString> fields = LogbookStore::fieldsIn(query.value(0).toByteArray());
        ++n;
        if (n % 200 != 0) { put(fields, n % 333 == 0 ? QStringLiteral("Otherwise") : fields["NAME"]); }
        if (n % 500 == 0) { // Only there.
            fields["CALL"] = QStringLiteral("K9QX%1").arg(QChar(u'A' + (n / 500) % 26));
            put(fields, fields["NAME"]);
        }
    }
}

void measureWavelog(const QString& path, bool print)
{
    FakeWavelogServer wavelog;
    wavelog.keys.insert(kKey, {});
    fill(wavelog, path);
    Run run(path, kNow);
    run.use(wavelog);
    const auto ask = [&run](QJsonObject request) {
        request.insert("request", "service");
        request.insert("service", "wavelog");
        std::optional<QJsonObject> out;
        run.logbook.request(request, {}, &run.logbook, [&out](const QJsonObject& answer) { out = answer; });
        until([&out] { return out.has_value(); }, "Wavelog", 20);
        if (!out->value("ok").toBool()) { stop("Wavelog: " + out->value("reason").toString()); }
        return *out;
    };
    QElapsedTimer timer;
    timer.start();
    ask({{"do", "firstLook"}});
    if (!print) { return; }
    tell(QStringLiteral("Comparison with a Wavelog of %1 contacts").arg(wavelog.contacts.size()), {msOf(timer)}, "none set");
    timer.restart();
    // Without the contacts that only one side has, which go one at a time.
    ask({{"do", "match"}, {"bringIn", false}, {"send", false}});
    tell("Matching them as shown", {msOf(timer)}, "none set");
}

// ---- beside the receive audio ----------------------------------------------

constexpr int kChannel = 21; // No part of the program uses it here.

// What tst_receiver_dsp_load_frames feeds a receiver with: packets of 238
// samples at 192 kHz, on time, into WDSP at the Core's receive settings and at
// the priority of the program's own feeder. WDSP counts the blocks that were
// late. Beside it a Protocol 1 connection on a thread of its own hears a
// stand-in radio, and what is measured is the longest it went without I/Q.
class PacedReceiver {
public:
    PacedReceiver()
    {
        OpenChannel(kChannel, kBlock, 4096, kRate, 48000, 48000, 0, 0, 0.010, 0.025, 0.000, 0.010, 1);
        SetRXAMode(kChannel, 1);
        SetRXABandpassFreqs(kChannel, 150.0, 2850.0);
        RXANBPSetFreqs(kChannel, 150.0, 2850.0);
        SetRXAAGCMode(kChannel, 3);
        SetDSPBuffsize(kChannel, 64);
        SetChannelState(kChannel, 1, 0);
        m_feeder = std::thread([this] { feed(); });

        m_radio.start();
        m_connection = new P1RadioConnection;
        m_connection->moveToThread(&m_thread);
        QObject::connect(&m_thread, &QThread::finished, m_connection, &QObject::deleteLater);
        QObject::connect(m_connection, &RadioConnection::iqDataReceived, m_connection, [this] {
            const qint64 now = m_clock.nsecsElapsed();
            const qint64 before = m_heardAt.exchange(now);
            if (before > 0 && now - before > m_longest.load()) { m_longest.store(now - before); }
        }, Qt::DirectConnection);
        m_clock.start();
        m_thread.setObjectName(QStringLiteral("ConnectionThread"));
        m_thread.start(QThread::HighPriority);
        RadioInfo info;
        info.address = m_radio.localAddress();
        info.port = m_radio.localPort();
        info.boardType = HPSDRHW::HermesLite;
        info.protocol = ProtocolVersion::Protocol1;
        info.macAddress = QStringLiteral("aa:bb:cc:11:22:33");
        info.firmwareVersion = 72;
        QMetaObject::invokeMethod(m_connection, [this, info] {
            m_connection->init();
            m_connection->connectToRadio(info);
        });
        until([this] { return m_heardAt.load() > 0; }, "the stand-in radio");
        QTest::qWait(1000);
    }
    ~PacedReceiver()
    {
        QMetaObject::invokeMethod(m_connection, [this] { m_connection->disconnect(); }, Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait();
        m_stop = true;
        m_feeder.join();
        CloseChannel(kChannel);
    }
    struct Reading {
        double seconds{0};
        qint64 blocks{0}, late{0};
        double longestMs{0};
    };
    Reading during(const std::function<void()>& work)
    {
        const auto load = [] {
            WdspChannelLoad out{};
            while (GetChannelDspLoad(kChannel, &out) != 0) {}
            return out;
        };
        const WdspChannelLoad before = load();
        m_longest = 0;
        QElapsedTimer timer;
        timer.start();
        work();
        const WdspChannelLoad after = load();
        return {msOf(timer) / 1000, after.blocks - before.blocks, after.lateBlocks - before.lateBlocks, double(m_longest.load()) / 1e6};
    }

private:
    static constexpr int kRate = 192000;
    static constexpr int kBlock = 256;
    static constexpr int kPacket = 238;
    void feed()
    {
#ifdef Q_OS_MAC
        pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
        using Clock = std::chrono::steady_clock;
        std::vector<float> i, q;
        std::array<float, kBlock> outI{}, outQ{};
        double phase = 0;
        const auto period = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(double(kPacket) / kRate));
        auto next = Clock::now();
        while (!m_stop) {
            if (Clock::now() - next > std::chrono::milliseconds(100)) { next = Clock::now(); }
            std::this_thread::sleep_until(next);
            next += period;
            for (int n = 0; n < kPacket; ++n) {
                i.push_back(float(1e-3 * std::cos(phase)));
                q.push_back(float(1e-3 * std::sin(phase)));
                phase = std::fmod(phase + 2 * std::numbers::pi * 1200 / kRate, 2 * std::numbers::pi);
            }
            while (i.size() >= kBlock) {
                int error = 0;
                fexchange2(kChannel, i.data(), q.data(), outI.data(), outQ.data(), &error);
                i.erase(i.begin(), i.begin() + kBlock);
                q.erase(q.begin(), q.begin() + kBlock);
            }
        }
    }

    std::atomic<bool> m_stop{false};
    std::thread m_feeder;
    P1FakeRadio m_radio;
    QThread m_thread;
    P1RadioConnection* m_connection{nullptr};
    QElapsedTimer m_clock;
    std::atomic<qint64> m_heardAt{0}, m_longest{0};
};

// The import and the comparison beside the receiver, and then as long without
// them, so that both had as much time for a rare long wait.
void measureBesideAudio(const QString& file, int count)
{
    LogbookCore core;
    LocalLogbookAccess log;
    log.setService(&core.logbook);
    QTemporaryDir dir;
    PacedReceiver receiver;
    const auto tellOf = [](const char* what, const PacedReceiver::Reading& r) {
        std::printf("| %s | %.0f s | %lld | %lld | %.1f ms | %s |\n", what, r.seconds, r.blocks, r.late, r.longestMs, qPrintable(machineLoad()));
        std::fflush(stdout);
    };
    std::printf("| | Time | Blocks | Late blocks | Longest without I/Q | Load |\n|---|---|---|---|---|---|\n");
    const auto alone = [](double seconds) { return [seconds] { QTest::qWait(int(seconds * 1000)); }; };
    const auto importing = receiver.during([&] { import(log, file, count, false); });
    tellOf("Import", importing);
    tellOf("As long without it", receiver.during(alone(importing.seconds)));
    const QString copy = dir.filePath("wavelog.sqlite");
    if (!RawLog(core.logPath).run("VACUUM INTO '" + copy + "'")) { stop("the log could not be copied"); }
    const auto comparing = receiver.during([&] { measureWavelog(copy, false); });
    tellOf("Comparison with Wavelog", comparing);
    tellOf("As long without it", receiver.during(alone(comparing.seconds)));
}

} // namespace

int main(int argc, char** argv)
{
    // Only this part draws at two pixels a point, and Qt asks for it before anything else.
    const bool map = std::any_of(argv + 1, argv + argc, [](const char* word) { return qstrcmp(word, "map") == 0 || qstrcmp(word, "--only=map") == 0; });
    if (map) { qputenv("QT_SCALE_FACTOR", "2"); }
    QApplication app(argc, argv);
    QCommandLineParser arguments;
    arguments.addHelpOption();
    arguments.addOptions({{"log", "The invented log, from make_invented_log.py --contacts.", "file"},
                          {"only", "Of upgrade, window, form, search, awards, statistics, devices, wavelog. Or map, by itself.", "parts"},
                          {"layout", "Of the windows only this one.", "name"},
                          {"keep", "Leaves the imported log in this file.", "file"},
                          {"have", "Such a file, for the wavelog part alone, without the import.", "file"},
                          {"audio", "The import and the comparison beside a paced receiver, and nothing else."}});
    arguments.process(app);
    QFile file(arguments.value("log"));
    if (!file.open(QIODevice::ReadOnly)) { stop("--log needs a file: " + file.errorString()); }
    const QByteArray adif = file.readAll();
    const int count = int(adif.count("<EOR>"));
    const QStringList only = arguments.value("only").split(u',', Qt::SkipEmptyParts);
    const auto wanted = [&only](const char* part) { return only.isEmpty() || only.contains(QLatin1String(part)); };

    say(QStringLiteral("%1 contacts, %2, %3 processors, Qt %4, load %5 at the start").arg(count).arg(QSysInfo::prettyProductName())
            .arg(QThread::idealThreadCount()).arg(QLatin1String(qVersion()), machineLoad()));
    if (arguments.isSet("audio")) {
        measureBesideAudio(file.fileName(), count);
        return 0;
    }
    std::printf("| What | Target | Middle | Worst | Times | Load |\n|---|---|---|---|---|---|\n");
    if (arguments.isSet("have")) {
        QTemporaryDir own;
        const QString path = own.filePath("log.sqlite");
        if (!QFile::copy(arguments.value("have"), path)) { stop("the log could not be copied"); }
        measureWavelog(path, true);
        return 0;
    }
    if (wanted("upgrade")) { measureUpgrade(adif); }
    if (only == QStringList{"upgrade"}) { return 0; }
    LogbookCore core;
    LocalLogbookAccess log;
    log.setService(&core.logbook);
    import(log, file.fileName(), count, true);
    settle(*log.log());
    QTemporaryDir dir;
    const QString copy = dir.filePath("wavelog.sqlite");
    if (wanted("wavelog") && !RawLog(core.logPath).run("VACUUM INTO '" + copy + "'")) { stop("the log could not be copied"); }
    if (arguments.isSet("keep") && !RawLog(core.logPath).run("VACUUM INTO '" + arguments.value("keep") + "'")) { stop("not kept"); }
    if (map) {
        measureMap(log, count);
        return 0;
    }
    if (wanted("window")) { measureWindow(log, arguments.value("layout")); }
    if (wanted("form")) { measureForm(log); }
    if (wanted("search")) { measureSearch(log); }
    if (wanted("awards")) { measureAwards(log); }
    if (wanted("statistics")) { measureStatistics(log); }
    if (wanted("devices")) { measureDevices(core); }
    if (wanted("wavelog")) { measureWavelog(copy, true); }
    return 0;
}
