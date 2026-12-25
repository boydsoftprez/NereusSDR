// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window tests.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "fakes/FakeLogbookAccess.h"
#include "fakes/PlainLogbookPanels.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/PanelArea.h"
#include "gui/logbook/ProblemStrip.h"
#include "gui/logbook/SentPanels.h"

#include <QAbstractButton>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QSemaphore>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace NereusSDR;
using Test::FakeLogbookAccess;
using Test::addPlainPanels;

namespace {

void send(QWidget* to, QEvent::Type type, const QPoint& global)
{
    const Qt::MouseButton button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    const Qt::MouseButtons held = type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent event(type, to->mapFromGlobal(global), global, button, held, Qt::NoModifier);
    QCoreApplication::sendEvent(to, &event);
}

// In steps and to a place on the screen, because what is dragged moves.
void drag(QWidget* what, const QPoint& from, const QPoint& to)
{
    send(what, QEvent::MouseButtonPress, from);
    for (int step = 1; step <= 4; ++step) { send(what, QEvent::MouseMove, from + (to - from) * step / 4); }
    send(what, QEvent::MouseButtonRelease, to);
}

QPoint middle(const QWidget* of) { return of->mapToGlobal(of->rect().center()); }

QList<QWidget*> dividers(const LogbookWindow& window)
{
    QList<QWidget*> out = window.findChildren<QWidget*>("panelDivider");
    out.removeIf([](const QWidget* divider) { return !divider->isVisible(); });
    return out;
}

QStringList order(const PanelArea* area)
{
    QStringList out;
    for (const QJsonValue& column : area->arrangement().value("columns").toArray()) {
        QStringList ids;
        for (const QJsonValue& panel : column.toObject().value("panels").toArray()) {
            ids.append(panel.toObject().value("id").toString());
        }
        out.append(ids.join('+'));
    }
    return out;
}

QWidget* frame(const LogbookWindow& window, const QString& id) { return window.findChild<QWidget*>("panelFrame_" + id); }
QWidget* header(const LogbookWindow& window, const QString& id)
{
    return frame(window, id)->findChild<QWidget*>("panelFill")->parentWidget();
}
QString text(const LogbookWindow& window, const QString& name) { return window.findChild<QLabel*>(name)->text(); }

// A panel that is smaller than it may be, in words.
QString tooSmall(const LogbookWindow& window)
{
    for (const QString& id : LogbookLayouts::panelIds()) {
        const LogbookPanel* const panel = window.panels()->panel(id);
        if (!panel || !panel->isVisible()) { continue; }
        const QSize least = panel->usableMinimum();
        if (panel->width() < least.width() || panel->height() < least.height()) {
            return QStringLiteral("%1 is %2 by %3").arg(id).arg(panel->width()).arg(panel->height());
        }
    }
    return {};
}

} // namespace

class TestLogbookWindow : public QObject {
    Q_OBJECT

    std::unique_ptr<LogbookWindow> open(FakeLogbookAccess& log, QSize size = {1512, 869}, bool panels = true,
                                        const WavelogSync::Reader& radio = {})
    {
        auto window = std::make_unique<LogbookWindow>(&log, radio);
        if (panels) { addPlainPanels(window->panels()); }
        window->resize(size);
        window->show();
        return window;
    }

private slots:
    void init() { AppSettings::instance().clear(); }

    // JJ, of an earlier picture: the map was too narrow and could not be made
    // wider. So every divider there is, both ways and back.
    void everyDivider_data()
    {
        QTest::addColumn<QString>("layout");
        QTest::addColumn<QSize>("size");
        for (const QString& name : LogbookLayouts::names()) {
            for (const QSize size : {QSize(900, 600), QSize(1512, 869)}) {
                QTest::addRow("%s at %d", qPrintable(name), size.width()) << name << size;
            }
        }
    }
    void everyDivider()
    {
        QFETCH(QString, layout);
        QFETCH(QSize, size);
        FakeLogbookAccess log;
        const auto window = open(log, size);
        QCOMPARE(window->size(), size);
        window->showLayout(layout);
        QCOMPARE(tooSmall(*window), QString());
        const qsizetype many = dividers(*window).size();
        int expected = -1;
        for (const QJsonValue& column : LogbookLayouts::arrangement(layout).value("columns").toArray()) {
            expected += static_cast<int>(column.toObject().value("panels").toArray().size());
        }
        QCOMPARE(many, expected);
        for (qsizetype i = 0; i < many; ++i) {
            window->resetLayout();
            QWidget* const divider = dividers(*window).at(i);
            const bool across = divider->cursor().shape() == Qt::SplitHCursor;
            const QPoint far = across ? QPoint(3000, 0) : QPoint(0, 3000);
            bool moved = false;
            // Also from the far ends, where a neighbor has nothing to give.
            for (const QPoint by : {far, -far, far, QPoint(far / 40), QPoint(-far / 40), -far}) {
                const QPoint before = divider->pos();
                const QPoint start = middle(divider);
                drag(divider, start, start + by);
                QCOMPARE(tooSmall(*window), QString());
                const QPoint went = divider->pos() - before;
                if (went.isNull()) { continue; }
                moved = true;
                const QPoint reached = divider->pos();
                drag(divider, middle(divider), middle(divider) - went);
                QCOMPARE(divider->pos(), before);
                QCOMPARE(tooSmall(*window), QString());
                drag(divider, middle(divider), middle(divider) + went);
                QCOMPARE(divider->pos(), reached);
            }
            QVERIFY2(moved, qPrintable(QStringLiteral("divider %1 is stuck").arg(i)));
        }
    }

    void dragsAPanelToAnotherPlace()
    {
        FakeLogbookAccess log;
        const auto window = open(log);
        PanelArea* const area = window->panels();
        const QStringList before{"new+station", "map+log", "onAir+bandMap"};
        QCOMPARE(order(area), before);
        const auto drop = [&](const QString& id, const QString& target, double across, double down) {
            const QRect box = frame(*window, target)->rect();
            const QPoint to = frame(*window, target)->mapToGlobal(QPoint(int(box.width() * across), int(box.height() * down)));
            drag(header(*window, id), header(*window, id)->mapToGlobal(QPoint(40, 10)), to);
            QCOMPARE(tooSmall(*window), QString());
        };
        drop("log", "new", 0.05, 0.5);
        QCOMPARE(order(area), QStringList({"log", "new+station", "map", "onAir+bandMap"}));
        drop("log", "bandMap", 0.95, 0.5);
        QCOMPARE(order(area), QStringList({"new+station", "map", "onAir+bandMap", "log"}));
        drop("station", "map", 0.5, 0.2);
        QCOMPARE(order(area), QStringList({"new", "station+map", "onAir+bandMap", "log"}));
        drop("log", "map", 0.5, 0.8);
        QCOMPARE(order(area), QStringList({"new", "station+map+log", "onAir+bandMap"}));
        // Onto itself, and out of the window.
        const QJsonObject same = area->arrangement();
        drop("log", "log", 0.5, 0.2);
        drop("log", "map", 0.5, 40);
        QCOMPARE(area->arrangement(), same);
        QVERIFY(!window->findChild<QWidget*>("panelDropMark")->isVisible());
    }

    void doesItAllFromTheMenu()
    {
        FakeLogbookAccess log;
        const auto window = open(log);
        PanelArea* const area = window->panels();
        const auto choose = [&](const QString& id, const QString& what, const QString& target = {}) {
            const std::unique_ptr<QMenu> menu(area->menuFor(id, nullptr));
            QAction* action = menu->findChild<QAction*>(what);
            if (action && !target.isEmpty()) { action = action->menu()->findChild<QAction*>(target); }
            if (!action || !action->isEnabled()) { return false; }
            action->trigger();
            return true;
        };
        QVERIFY(choose("log", "moveLeft", "new"));
        QCOMPARE(order(area).first(), "log");
        QVERIFY(choose("log", "moveRight", "bandMap"));
        QCOMPARE(order(area).last(), "log");
        QVERIFY(choose("log", "moveAbove", "map"));
        QCOMPARE(order(area).at(1), "log+map");
        QVERIFY(choose("log", "moveBelow", "map"));
        QCOMPARE(order(area).at(1), "map+log");

        window->resetLayout();
        const QSize before = frame(*window, "map")->size();
        QVERIFY(choose("map", "wider"));
        QCOMPARE(frame(*window, "map")->width(), before.width() + 40);
        QVERIFY(choose("map", "narrower"));
        QCOMPARE(frame(*window, "map")->size(), before);
        QVERIFY(choose("map", "taller"));
        QCOMPARE(frame(*window, "map")->height(), before.height() + 40);
        QVERIFY(choose("map", "shorter"));
        QCOMPARE(frame(*window, "map")->size(), before);
        for (int i = 0; i < 60 && choose("map", "narrower"); ++i) { QCOMPARE(tooSmall(*window), QString()); }
        QCOMPARE(area->panel("map")->width(), area->panel("map")->usableMinimum().width());
        const std::unique_ptr<QMenu> menu(area->menuFor("map", nullptr));
        QCOMPARE(menu->findChild<QAction*>("narrower")->text(), "Make narrower (as small as it goes)");
        QCOMPARE(menu->findChild<QAction*>("mainWindow")->text(), "Show in the main window (not in this version)");
        QVERIFY(!menu->findChild<QAction*>("mainWindow")->isEnabled());

        QVERIFY(choose("map", "fill"));
        QCOMPARE(area->filling(), "map");
        QVERIFY(!choose("map", "wider"));
        QVERIFY(choose("map", "fill"));
        QVERIFY(choose("map", "close"));
        QVERIFY(!area->isInUse("map"));

        // The menu itself opens with the keyboard.
        auto* const button = frame(*window, "log")->findChild<QAbstractButton*>("panelMenu");
        QVERIFY(button->focusPolicy() & Qt::TabFocus);
        QTest::keyClick(button, Qt::Key_Space);
        QMenu* const opened = header(*window, "log")->findChild<QMenu*>("panelMenuList");
        QVERIFY(opened && opened->isVisible());
        opened->close();

        area->setMainWindowTakesPanels(true);
        QSignalSpy sent(area, &PanelArea::sendToMainWindow);
        QVERIFY(choose("log", "mainWindow"));
        frame(*window, "log")->findChild<QAbstractButton*>("panelToMainWindow")->click();
        QCOMPARE(sent.size(), 2);
        QCOMPARE(sent.first().first().toString(), "log");
    }

    void bringsUpAPanelThatIsInTheMainWindow()
    {
        FakeLogbookAccess log;
        SentPanels sent;
        const auto window = open(log);
        window->setSentPanels(&sent);
        sent.send("backups", window->layoutName());
        sent.send("locations", window->layoutName());
        QSignalSpy wanted(window.get(), SIGNAL(sentPanelWanted(QString)));
        QVERIFY(wanted.isValid());
        // Its Fix… button.
        emit window->findChild<ProblemStrip*>()->fixRequested(QStringLiteral("backup"));
        QCOMPARE(wanted.size(), 1);
        QCOMPARE(wanted.takeFirst().first().toString(), "backups");
        auto* const menu = window->findChild<QMenu*>("logbookLocationMenu");
        emit menu->aboutToShow();
        menu->findChild<QAction*>("openLocations")->trigger();
        QCOMPARE(wanted.size(), 1);
        QCOMPARE(wanted.takeFirst().first().toString(), "locations");
        QVERIFY(sent.isAway("backups") && sent.isAway("locations"));
    }

    void fillsClosesAndReopens()
    {
        FakeLogbookAccess log;
        const auto window = open(log);
        PanelArea* const area = window->panels();
        const QRect before = frame(*window, "map")->geometry();
        const QJsonObject arrangement = area->arrangement();
        frame(*window, "map")->findChild<QAbstractButton*>("panelFill")->click();
        QCOMPARE(frame(*window, "map")->size(), area->size());
        QVERIFY(!frame(*window, "log")->isVisible());
        QVERIFY(dividers(*window).isEmpty());
        QTest::mouseDClick(header(*window, "map"), Qt::LeftButton, {}, QPoint(40, 10));
        QCOMPARE(frame(*window, "map")->geometry(), before);
        QCOMPARE(area->arrangement(), arrangement);

        LogbookPanel* const kept = area->panel("map");
        frame(*window, "map")->findChild<QAbstractButton*>("panelClose")->click();
        QVERIFY(!kept->isVisible());
        auto* const menu = window->findChild<QMenu*>("logbookPanelsMenu");
        const auto toggle = [menu](const char* id) {
            emit menu->aboutToShow();
            menu->findChild<QAction*>(QLatin1String(id))->trigger();
        };
        emit menu->aboutToShow();
        QVERIFY(!menu->findChild<QAction*>("map")->isChecked());
        QVERIFY(menu->findChild<QAction*>("log")->isChecked());
        toggle("map");
        QVERIFY(kept->isVisible());
        QCOMPARE(area->panel("map"), kept);
        QCOMPARE(tooSmall(*window), QString());
        toggle("log");
        QVERIFY(!area->isInUse("log"));
        // Another panel is asked for while one fills the window.
        area->fill("map");
        toggle("awards");
        QCOMPARE(area->filling(), QString());
        QVERIFY(area->panel("awards")->isVisible());
        for (const QString& id : LogbookLayouts::panelIds()) { area->close(id); }
        QCOMPARE(text(*window, "panelWords"), "Add a panel from the Panels menu.");
        QVERIFY(window->findChild<QLabel*>("panelWords")->isVisible());
        toggle("log");
        QCOMPARE(frame(*window, "log")->size(), area->size());
    }

    void keepsEachLayoutAndResetsOne()
    {
        FakeLogbookAccess log;
        AppSettings& settings = AppSettings::instance();
        QJsonObject operate;
        {
            const auto window = open(log);
            window->panels()->close("bandMap");
            window->panels()->resizePanel("map", Qt::Horizontal, 80);
            operate = window->panels()->arrangement();
            window->showLayout("DX chase");
            window->panels()->close("alerts");
        }
        {
            const auto window = open(log);
            QCOMPARE(window->layoutName(), "DX chase");
            QVERIFY(!window->panels()->isInUse("alerts"));
            window->resetLayout();
            QVERIFY(window->panels()->isInUse("alerts"));
            QVERIFY(!settings.contains("Logbook/Layouts/DX chase"));
            window->showLayout("Operate");
            QCOMPARE(window->panels()->arrangement(), operate);
        }
        const QJsonObject own = LogbookLayouts::arrangement("Operate");
        for (const char* damaged : {
                 "", "{", "[]", "{}", "null", R"({"columns":3})", R"({"columns":[null]})", R"({"columns":[{"width":1,"panels":[]}]})",
                 R"({"columns":[{"width":0,"panels":[{"id":"log","height":1}]}]})",
                 R"({"columns":[{"width":-5,"panels":[{"id":"log","height":1}]}]})",
                 R"({"columns":[{"width":1e300,"panels":[{"id":"log","height":1}]}]})",
                 R"({"columns":[{"width":1,"panels":[{"id":"log"}]}]})", R"({"columns":[{"width":1,"panels":[{"id":7,"height":1}]}]})",
                 R"({"columns":[{"width":1,"panels":[{"id":"log","height":1},{"id":"log","height":1}]}]})",
                 R"({"columns":[{"width":1,"panels":[{"id":"log","height":1}]}],"wide":0})",
                 R"({"columns":[{"width":1,"tall":"x","panels":[{"id":"log","height":1}]}]})"}) {
            settings.setValue("Logbook/Layouts/Operate", QString::fromLatin1(damaged));
            settings.setValue("Logbook/Layout", "Operate");
            // Silently, but for what the test platform says of every window.
            QTest::failOnWarning(QRegularExpression("^(?!This plugin does not support)"));
            const auto window = open(log);
            QCOMPARE(window->panels()->arrangement().value("columns").toArray(), own.value("columns").toArray());
        }
        // A layout with a name there is not.
        settings.setValue("Logbook/Layout", "Nowhere");
        QCOMPARE(open(log)->layoutName(), "Operate");
    }

    void leavesOutPanelsStillToCome()
    {
        FakeLogbookAccess log;
        const auto window = open(log, {900, 600}, false);
        QCOMPARE(text(*window, "panelWords"),
                 "This layout will hold New contact, Callsign and QRZ, Map, Log, On the air and Band map. "
                 "They are not in this version.");
        window->showLayout("Stats");
        QCOMPARE(text(*window, "panelWords"), "This layout will hold Statistics. It is not in this version.");
        window->showLayout("Operate");
        addPlainPanels(window->panels(), {"map", "log"});
        QVERIFY(!window->findChild<QLabel*>("panelWords")->isVisible());
        QCOMPARE(dividers(*window).size(), 1);
        // The others keep their place, and take it once they are there.
        window->panels()->resizePanel("map", Qt::Vertical, 40);
        addPlainPanels(window->panels());
        QCOMPARE(order(window->panels()), QStringList({"new+station", "map+log", "onAir+bandMap"}));
        QCOMPARE(tooSmall(*window), QString());
    }

    void followsTheRadio()
    {
        FakeLogbookAccess log;
        std::optional<WavelogRadio> radio;
        int reads = 0;
        const auto window = open(log, {1512, 869}, true, [&] {
            ++reads;
            if (radio) { ++radio->tx.hz; }
            return radio;
        });
        for (const char* name : {"logbookFrequency", "logbookBand", "logbookMode", "logbookSlice"}) {
            QCOMPARE(text(*window, name), "–");
        }
        QVERIFY(text(*window, "logbookClock").endsWith(" UTC"));
        radio = WavelogRadio{{14250299, "USB", 'A'}, std::nullopt};
        QTRY_VERIFY(text(*window, "logbookFrequency").startsWith("14.250.3"));
        QCOMPARE(text(*window, "logbookBand"), "20m");
        QCOMPARE(text(*window, "logbookMode"), "USB");
        QCOMPARE(text(*window, "logbookSlice"), "TX Slice A");
        reads = 0;
        QElapsedTimer clock;
        clock.start();
        QTest::qWait(1000);
        const qint64 most = clock.elapsed() / LogbookWindow::kRadioMs + 1;
        QVERIFY2(reads > 0 && reads <= most, qPrintable(QString::number(reads)));
        radio.reset();
        QTRY_COMPARE(text(*window, "logbookFrequency"), "–");
        window->hide();
        reads = 0;
        QTest::qWait(3 * LogbookWindow::kRadioMs);
        QCOMPARE(reads, 0);
    }

    // In the log's words, whole, and with everything beside it in its place.
    void saysTheModeInTheLogsWords()
    {
        FakeLogbookAccess log;
        std::optional<WavelogRadio> radio = WavelogRadio{{14236000, "USB", 'A'}, std::nullopt};
        const auto window = open(log, {900, 600}, true, [&radio] { return radio; });
        window->setLocation("Invented cabin by the lake · EM85AA");
        auto* const mode = window->findChild<QLabel*>("logbookMode");
        auto* const slice = window->findChild<QLabel*>("logbookSlice");
        auto* const clock = window->findChild<QLabel*>("logbookClock");
        auto* const top = window->findChild<QWidget*>("logbookHeader");
        const int clockAt = clock->x();
        struct Named { const char* radio; const char* words; };
        for (const int wide : {900, 1100, 1300, 1512, 900}) { // The last at once from the widest.
            window->resize(wide, 600);
            for (const Named& one : {Named{"RADE2-U", "Digital voice (FreeDV)"}, Named{"USB", "USB"}, Named{"CWU", "CW"}, Named{"DIGU", "DIGU"}}) {
                radio->tx.mode = one.radio;
                QTRY_COMPARE(mode->text(), one.words);
                QCoreApplication::processEvents();
                QCOMPARE(window->width(), wide);
                QVERIFY2(top->minimumSizeHint().width() <= wide, qPrintable(QStringLiteral("%1 at %2").arg(top->minimumSizeHint().width()).arg(wide)));
                for (const QLabel* const label : {mode, slice}) {
                    QVERIFY2(label->width() >= label->sizeHint().width(), qPrintable(QStringLiteral("%1 at %2").arg(label->text()).arg(wide)));
                    QVERIFY(label->geometry().right() < clock->x());
                }
                if (wide == 900) { QCOMPARE(clock->x(), clockAt); }
            }
        }
    }

    void opensWithoutWaitingForTheLog()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        const QString file = QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/invented.adi");
        QSemaphore busy;
        LogTotals expected;
        log.worker->ask<LogTotals>(this, [&busy, file](LogbookStore& store) {
            LogbookStore::ImportResult result;
            store.importAdif(file, result);
            const LogTotals totals = store.totals();
            busy.acquire();
            return totals;
        }, [&expected](const LogTotals& totals) { expected = totals; });
        const auto window = open(log);
        QVERIFY(window->isVisible());
        QCOMPARE(text(*window, "logbookContacts"), "–");
        QCOMPARE(text(*window, "logbookDxcc"), "–");
        busy.release();
        QTRY_COMPARE(text(*window, "logbookContacts"), "200");
        QVERIFY(expected.countriesConfirmed > 0 && expected.statesConfirmed > 0 && expected.zonesConfirmed > 0);
        QCOMPARE(text(*window, "logbookDxcc"), QString::number(expected.countriesConfirmed));
        QCOMPARE(text(*window, "logbookStates"), QString::number(expected.statesConfirmed));
        QCOMPARE(text(*window, "logbookZones"), QString::number(expected.zonesConfirmed));

        ChangeSet set;
        set.changes = {{QUuid::createUuid(), LogAction::Add, 0,
                        {{"CALL", "W1QRA"}, {"QSO_DATE", "20260101"}, {"TIME_ON", "120000"}, {"BAND", "20m"}, {"MODE", "SSB"}}}};
        log.apply(set, {});
        QTRY_COMPARE(text(*window, "logbookContacts"), "201");
    }

    void showsTheTrailAndWhatIsBroken()
    {
        FakeLogbookAccess log;
        log.answer = {{"ok", true}, {"state", "ok"}, {"problem", ""}};
        const auto services = [](const char* state, const char* problem) {
            return QJsonObject{{"waiting", 0}, {"problem", ""},
                               {"services", QJsonArray{QJsonObject{{"id", "wavelog"}, {"state", QLatin1String(state)},
                                                                   {"problem", QLatin1String(problem)}, {"waiting", 3}}}}};
        };
        const auto window = open(log);
        const auto says = [&window](const char* name) { return window->findChild<QWidget*>(QLatin1String(name))->toolTip(); };
        auto* const strip = window->findChild<QWidget*>("logbookTrouble");
        log.setDocument(services("waiting", ""));
        QCOMPARE(says("logbookWavelog"), "Wavelog: waiting to send (3 waiting)");
        QCOMPARE(text(*window, "logbookWavelogWords"), "Wavelog 3 waiting");
        QCOMPARE(says("logbookQrz"), "QRZ: working");
        QCOMPARE(says("logbookCore"), "Core: up to date");
        QVERIFY(!strip->isVisible());

        QSignalSpy fix(window.get(), &LogbookWindow::fixRequested);
        const auto press = [&window](const char* name) { window->findChild<QAbstractButton*>(QLatin1String(name))->click(); };
        log.setDocument(services("broken", "Wavelog does not take this key."));
        QVERIFY(strip->isVisible());
        QCOMPARE(text(*window, "logbookTroubleTitle"), "Wavelog does not take this key.");
        press("logbookFix");
        QCOMPARE(fix.takeFirst().first().toString(), "wavelog");
        press("logbookLater");
        QVERIFY(!strip->isVisible());
        log.setDocument(services("broken", "Wavelog does not take this key."));
        QVERIFY(!strip->isVisible());
        // Later is for the day, also when it worked in between.
        log.setDocument(services("ok", ""));
        log.setDocument(services("broken", "Wavelog does not take this key."));
        QVERIFY(!strip->isVisible());
        log.answers = [](const QJsonObject& asked) {
            const bool qrz = asked.value("service") == "qrz";
            return QJsonObject{{"ok", true}, {"state", qrz ? "broken" : "off"}, {"problem", qrz ? "QRZ does not take this password." : ""}};
        };
        log.setState(LogbookAccess::State::Ready, {});
        QCOMPARE(text(*window, "logbookTroubleTitle"), "QRZ does not take this password.");
        press("logbookFix");
        QCOMPARE(fix.takeFirst().first().toString(), "qrz");
        log.setState(LogbookAccess::State::NotConnected, "Connect to the Core to do this.");
        QCOMPARE(says("logbookCore"), "Core: Connect to the Core to do this.");
        QCOMPARE(says("logbookQrz"), "QRZ: not known");
        QVERIFY(!strip->isVisible());
    }

    // Counts beside the names do not make the window wider.
    void fitsWithContactsWaiting()
    {
        FakeLogbookAccess log;
        log.setDocument({{"waiting", 1234}, {"problem", ""},
                         {"services", QJsonArray{QJsonObject{{"id", "wavelog"}, {"state", "broken"}, {"waiting", 1234},
                                                             {"problem", "Wavelog does not take this key."}}}}});
        const auto window = open(log, {900, 600});
        QCOMPARE(window->size(), QSize(900, 600));
        QVERIFY(window->findChild<QWidget*>("logbookWavelog")->toolTip().contains("1,234 waiting"));
    }

    // JJ saw "null" on an earlier screen.
    void neverShowsNull()
    {
        FakeLogbookAccess log;
        log.setDocument(QJsonDocument::fromJson(R"({"services":[{"id":"wavelog","state":null,"problem":null}],"problem":null})").object());
        log.answer = QJsonDocument::fromJson(R"({"ok":true,"state":null,"problem":null})").object();
        const auto window = open(log, {900, 600}, true, [] { return WavelogRadio{{0, {}, {}}, std::nullopt}; });
        window->setLocation({});
        QCOMPARE(window->findChild<QAbstractButton*>("logbookLocation")->text(), "–");
        for (const QWidget* const widget : window->findChildren<QWidget*>()) {
            QStringList words{widget->toolTip(), widget->accessibleName()};
            if (const auto* label = qobject_cast<const QLabel*>(widget)) { words.append(label->text()); }
            for (const QString& word : std::as_const(words)) {
                for (const char* bad : {"null", "undefined", "nan", "%1", "—"}) {
                    QVERIFY2(!word.contains(QString::fromUtf8(bad), Qt::CaseInsensitive), qPrintable(word));
                }
            }
        }
    }

    void remembersWhereItWas()
    {
        FakeLogbookAccess log;
        // Only the height: the test platform's screen is 800 wide, less than
        // the window needs. At its first opening it is 760 high there.
        const auto first = open(log, {900, 560});
        QTRY_VERIFY(AppSettings::instance().contains("Logbook/WindowGeometry"));
        LogbookWindow second(&log, {});
        QCOMPARE(second.height(), 560);
    }
};

QTEST_MAIN(TestLogbookWindow)
#include "tst_logbook_window.moc"
