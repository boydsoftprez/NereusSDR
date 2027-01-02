// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the logbook's entry panels.
#include "core/AppSettings.h"
#include "core/QrzBeam.h"
#include "core/RadioDiscovery.h"
#include "core/wavelog/WavelogSync.h"
#include "fakes/FakeLogbookAccess.h"
#include "fakes/PlainLogbookPanels.h"
#include "fakes/RemoteWindowHarness.h"
#include "gui/MainWindow.h"
#include "gui/SetupDialog.h"
#include "gui/applets/AppletVisibilityController.h"
#include "gui/applets/QrzApplet.h"
#include "gui/applets/QsoLogApplet.h"
#include "gui/containers/ContainerArrangeController.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/containers/ContainerWorkspaceStore.h"
#include "gui/containers/WorkspaceProfiles.h"
#include "gui/logbook/LogbookLinks.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/SentPanels.h"
#include "gui/logbook/panels/LogTablePanel.h"
#include "gui/logbook/panels/NewContactPanel.h"
#include "gui/logbook/panels/StationPanel.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/RadioModel.h"
#include "models/RotorCommandSink.h"
#include "models/SpotModel.h"
#include "models/logbook/ActivationInProgress.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LiveSpots.h"
#include "models/logbook/StationPlaces.h"

#include <QAction>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeLogbookAccess;
using NereusSDR::Test::RemoteWindowHarness;

namespace {

constexpr auto kGridKey = "User/GridSquare";

const QJsonObject kRecord{{"call", "K1ABCD"}, {"name", "Invented Person"}, {"city", "Sampleton"}, {"state", "CT"},
                          {"county", "Sample"}, {"country", "United States"}, {"grid", "FN31"}, {"lat", "41.5"},
                          {"lon", "-72.5"}, {"class", "E"}, {"previousCall", "N1ABC"}, {"qslVia", "Bureau"},
                          {"email", "someone@example.org"}, {"web", "https://example.org"}, {"lotw", "yes"}, {"eqsl", "yes"},
                          {"mailQsl", "yes"}, {"attn", "Someone"}, {"street", "1 Sample St"}, {"zip", "00001"}, {"photoUrl", ""}};

class FakeRotor final : public RotorCommandSink {
public:
    bool rotorControlAvailable(QString* reason) const override
    {
        if (!available && reason) { *reason = QStringLiteral("The rotor is not connected."); }
        return available;
    }
    bool requestRotorTarget(double azimuth, double, QString*) override
    {
        targets.append(azimuth);
        return true;
    }
    bool requestTurnRotorToCall(const QString&, bool, QString*) override { return false; }
    bool requestStopRotor(QString*) override { return false; }
    bool requestNudgeRotor(Nudge, bool, QString*) override { return false; }
    bool requestConfigureRotor(const Setup&, QString*) override { return false; }
    bool requestRotorPresets(const QString&, QString*) override { return false; }
    quint32 lastRotorCommandId() const override { return 0; }
    bool available{true};
    QVector<double> targets;
};

// Of every label, field and button, with its tool tip and accessible name.
QString badWords(const QWidget& all)
{
    for (const QWidget* const widget : all.findChildren<QWidget*>()) {
        QStringList words{widget->toolTip(), widget->accessibleName()};
        if (const auto* label = qobject_cast<const QLabel*>(widget)) { words << label->text(); }
        if (const auto* edit = qobject_cast<const QLineEdit*>(widget)) { words << edit->text() << edit->placeholderText(); }
        if (const auto* button = qobject_cast<const QAbstractButton*>(widget)) { words << button->text(); }
        for (const QString& word : std::as_const(words)) {
            for (const QString& bad : {QStringLiteral("null"), QStringLiteral("undefined"), QStringLiteral("%1"), QStringLiteral("—")}) {
                if (word.contains(bad, Qt::CaseInsensitive)) { return widget->objectName() + ": " + word; }
            }
            static const QRegularExpression nan(QStringLiteral("\\bnan\\b"), QRegularExpression::CaseInsensitiveOption);
            if (word.contains(nan)) { return widget->objectName() + ": " + word; }
        }
    }
    return {};
}

QString text(const QWidget& in, const char* name)
{
    const auto* label = in.findChild<QLabel*>(QLatin1String(name));
    return label ? label->text() : QStringLiteral("no such label");
}

} // namespace

class TestLogbookEntryPanels : public QObject {
    Q_OBJECT
private:
    struct Desk {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        ContactInProgress contact{nullptr, [] { return QDateTime::fromString("2026-12-20T18:30:00Z", Qt::ISODate); }};
        FakeRotor rotor;
        Desk()
        {
            log.openLog(dir.filePath("log.sqlite"));
            log.answer = {{"ok", false}, {"reason", "QRZ is not set up."}};
            contact.setLogbook(&log);
            contact.setRadio(RadioNow::from(WavelogRadio{{14250300, "USB", 'A'}, std::nullopt}));
        }
        void add(const QMap<QString, QString>& fields)
        {
            QMap<QString, QString> all{{"QSO_DATE", "20260101"}, {"TIME_ON", "120000"}, {"BAND", "40m"}, {"MODE", "CW"}};
            all.insert(fields);
            ChangeSet set;
            set.changes = {{QUuid::createUuid(), LogAction::Add, 0, all}};
            log.apply(set, {});
        }
    };

    std::unique_ptr<MainWindow> makeWindow()
    {
        auto window = std::make_unique<MainWindow>(RemoteStationOptions{}, nullptr, MainWindow::ConnectionStartup::Deferred);
        window->radioModel()->setBoardForTest(HPSDRHW::Saturn);
        window->resize(1500, 950);
        window->show();
        for (int i = 0; i < 8; ++i) { QCoreApplication::processEvents(); }
        return window;
    }
    LogbookWindow* openLogbook(MainWindow& window)
    {
        window.findChild<QAction*>("actLogbook")->trigger();
        QCoreApplication::processEvents();
        return window.findChild<LogbookWindow*>("logbookWindow");
    }

private slots:
    void initTestCase()
    {
        QVERIFY(RemoteWindowHarness::useIsolatedProfile(QStringLiteral("logbook-entry-panels")));
        RadioDiscovery discovery;
        discovery.holdOffScans(std::chrono::hours(24)); // For every one in this process.
    }
    void init()
    {
        QVERIFY(RemoteWindowHarness::clearIsolatedProfile());
        AppSettings::instance().setValue(QLatin1String(kGridKey), QStringLiteral("FN42"));
    }

    void showsTheSameStationEverywhere()
    {
        Desk desk;
        desk.add({{"CALL", "K1ABCD"}, {"NAME", "Logged Name"}});
        NewContactPanel entry(&desk.contact, &desk.rotor, nullptr);
        StationPanel station(&desk.contact, &desk.rotor, nullptr);
        QsoLogApplet qso(nullptr, &desk.contact);
        QrzApplet qrz(nullptr);
        qrz.setLogbook(&desk.log);
        qrz.setContact(&desk.contact);
        for (QWidget* const panel : std::initializer_list<QWidget*>{&entry, &station, &qso, &qrz}) { panel->show(); }
        const auto field = [](QWidget& in, const char* name) { return in.findChild<QLineEdit*>(QLatin1String(name)); };
        struct From { QWidget* panel; const char* name; };
        // The QRZ panel is signed out here, so its field is the one by the form.
        for (const From& from : {From{&qso, "call"}, From{&qrz, "qrzBrowserCall"}, From{&entry, "call"}}) {
            desk.contact.clear();
            QTest::keyClicks(field(*from.panel, from.name), "k1abcd");
            QCOMPARE(field(entry, "call")->text().toUpper(), "K1ABCD");
            QCOMPARE(field(qso, "call")->text().toUpper(), "K1ABCD");
            QCOMPARE(field(qrz, "qrzBrowserCall")->text().toUpper(), "K1ABCD");
            QCOMPARE(text(station, "stationCall"), "K1ABCD");
            QTRY_COMPARE(field(qso, "name")->text(), "Logged Name");
            QCOMPARE(field(entry, "name")->text(), "Logged Name");
            QCOMPARE(text(station, "stationName"), "Logged Name");
            QVERIFY(text(qrz, "qrzInLog").startsWith("Logged Name"));
            QCOMPARE(text(entry, "nameOrigin"), "LOG");
        }
        desk.contact.answerLookup("K1ABCD", true, kRecord, {});
        QCOMPARE(text(entry, "gridOrigin"), "QRZ");
        QCOMPARE(field(qso, "grid")->text(), "FN31");
        QCOMPARE(text(station, "stationPlace"), "Sampleton, CT");
        QCOMPARE(text(station, "detail_confirms"), "LoTW, eQSL, card");
        QCOMPARE(text(station, "stationSentence"), "Your first 20m contact with them. Worked once, on 1 Jan 2026.");
        QCOMPARE(text(station, "worked_40mCW"), "W");
        QCOMPARE(text(station, "worked_40mPHONE"), "–");
        field(qso, "name")->end(false);
        QTest::keyClicks(field(qso, "name"), "!");
        QCOMPARE(field(entry, "name")->text(), "Logged Name!");
        QVERIFY(!entry.findChild<QLabel*>("nameOrigin")->isVisible());
    }

    // The Comment field starts with the digital voice mode's name, and what is
    // typed over it is what Enter saves.
    void theCommentNamesTheDigitalVoiceMode()
    {
        Desk desk;
        NewContactPanel entry(&desk.contact, &desk.rotor, nullptr);
        entry.show();
        auto* const comment = entry.findChild<QLineEdit*>("comment");
        auto* const call = entry.findChild<QLineEdit*>("call");
        QVERIFY(comment && call);
        const std::pair<const char*, const char*> modes[] = {
            {"NORA2", "NORA V2"}, {"PACE", "PACE V1"}, {"MONDRIAN", "MONDRIAN 1"}};
        for (const auto& [mode, name] : modes) {
            desk.contact.setRadio(RadioNow::from(WavelogRadio{{14236000, mode, 'A'}, std::nullopt}));
            QCOMPARE(comment->text(), QString::fromLatin1(name));
        }
        comment->selectAll();
        QTest::keyClicks(comment, "Good copy");
        QTest::keyClicks(call, "k1abcd");
        QTest::keyClick(call, Qt::Key_Return);
        QTRY_VERIFY(call->text().isEmpty() && !desk.contact.isSaving());
        QVector<LogContact> rows;
        bool done = false;
        desk.log.worker->ask<QVector<LogContact>>(this, [](LogbookStore& store) { return store.page({}, {}, 0, -1).rows; },
                                                  [&](const QVector<LogContact>& all) { rows = all; done = true; });
        QTRY_VERIFY(done);
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows.first().field("MODE"), "DIGITALVOICE");
        QCOMPARE(rows.first().field("COMMENT"), "Good copy");
        QCOMPARE(comment->text(), "MONDRIAN 1");
    }

    // Nothing is cut off at the smallest size a panel gets.
    void fitsItsSmallestSize()
    {
        Desk desk;
        NewContactPanel entry(&desk.contact, &desk.rotor, nullptr);
        StationPanel station(&desk.contact, &desk.rotor, nullptr);
        desk.contact.setCall("K1ABCD");
        desk.contact.answerLookup("K1ABCD", true, kRecord, {});
        for (LogbookPanel* const panel : std::initializer_list<LogbookPanel*>{&entry, &station}) {
            for (const int wider : {200, 0}) {
                panel->resize(panel->usableMinimum() + QSize(wider, 0));
                panel->show();
                QCoreApplication::processEvents();
                QScrollArea* const area = panel->findChild<QScrollArea*>();
                QTRY_VERIFY(area->widget()->width() <= area->viewport()->width());
            }
        }
        // In Operate, below an alert, everything fits and nothing scrolls: with
        // a location, and with a spot that is needed, as the window has them.
        StationPlaces places(&desk.log);
        desk.contact.setStationPlaces(&places);
        SpotModel heard;
        LiveSpots live(&heard, &desk.log, nullptr, [] { return QDateTime::fromString("2026-12-20T18:30:00Z", Qt::ISODate); });
        entry.setSpots(&live, [](int) { return QString(); });
        entry.setSpotting([] {});
        heard.applySpotStatus(1, {{"callsign", "ZL2QRI"}, {"rx_freq", "14.255000"}, {"mode", "USB"}, {"source", "Cluster"},
                                  {"timestamp", QString::number(QDateTime::fromString("2026-12-20T18:30:00Z", Qt::ISODate).toSecsSinceEpoch())}});
        QTRY_VERIFY(entry.findChild<QPushButton*>("nextNeeded")->isEnabled());
        entry.resize(370, 305);
        QCoreApplication::processEvents();
        const QScrollArea* const all = entry.findChild<QScrollArea*>();
        QTRY_VERIFY2(all->verticalScrollBar()->maximum() == 0,
                     qPrintable(QStringLiteral("%1 px too high").arg(all->verticalScrollBar()->maximum())));
        entry.setSpots(nullptr, {});
        // Disabled looks disabled.
        QVERIFY(entry.findChild<QPushButton*>("spot")->styleSheet().contains(":disabled"));
    }

    void lightsItsLamps()
    {
        Desk desk;
        NewContactPanel entry(&desk.contact, nullptr, nullptr);
        const auto lit = [&entry](const char* name) { return entry.findChild<QWidget*>(QLatin1String(name))->property("lit").toBool(); };
        for (const char* name : {"lampNewCountry", "lampNewBand", "lampNewMode", "lampDupe", "lampNeedQsl", "lampAlert", "lampLotw", "lampQrz"}) {
            QVERIFY2(!lit(name), name);
        }
        desk.contact.setCall("K1ABCD");
        QTRY_VERIFY(lit("lampNewCountry"));
        desk.contact.answerLookup("K1ABCD", true, kRecord, {});
        QVERIFY(lit("lampLotw") && lit("lampQrz"));
        desk.add({{"CALL", "W1QRA"}, {"LOTW_QSL_RCVD", "Y"}, {"STATE", "NH"}});
        QTRY_VERIFY(lit("lampNewBand"));
        QVERIFY(!lit("lampNewCountry"));
        desk.add({{"CALL", "K1ABCD"}, {"BAND", "20m"}, {"MODE", "SSB"}, {"QSO_DATE", "20261220"}});
        QTRY_VERIFY(lit("lampDupe"));
        // The country is confirmed, and the state is not.
        QVERIFY(lit("lampNeedQsl"));
        QVERIFY(entry.findChild<QWidget*>("lampNeedQsl")->toolTip().contains("CT"));
        QVERIFY(entry.findChild<QPushButton*>("save")->isEnabled());
    }

    // One that was never finished puts its park on every contact.
    void showsTheParkAndTheContestThatRun()
    {
        Desk desk;
        NewContactPanel panel(&desk.contact, nullptr, nullptr);
        panel.resize(320, 480);
        panel.show();
        auto* const runs = panel.findChild<QWidget*>("running");
        QVERIFY(runs && !runs->isVisible());
        QString problem = QStringLiteral("not answered");
        desk.contact.activation()->start(Activation::Program::Pota, "US-9004", {}, [&problem](const QString& why) { problem = why; });
        QTRY_COMPARE(problem, QString());
        QTRY_VERIFY(runs->isVisible());
        QCOMPARE(text(panel, "runningWords"), "Activating US-9004");
        const int height = runs->height();
        QVERIFY2(height <= 30, qPrintable(QString::number(height)));
        panel.findChild<QPushButton*>("runningFinish")->click();
        QTRY_VERIFY(!runs->isVisible());
        QVERIFY(!desk.contact.activation()->isRunning(Activation::Program::Pota));
    }

    void turnsTheBeamOrSaysWhyNot()
    {
        Desk desk;
        StationPanel station(&desk.contact, &desk.rotor, nullptr);
        auto* turn = station.findChild<QPushButton*>("turnBeam");
        QVERIFY(!turn->isEnabled());
        desk.contact.setCall("K1ABCD");
        desk.contact.answerLookup("K1ABCD", true, kRecord, {});
        const auto aim = QrzBeam::aim("FN42", GeoPosition{41.5, -72.5});
        QVERIFY(aim && turn->isEnabled());
        QCOMPARE(turn->text(), QString("Turn beam %1°").arg(qRound(aim->shortPathDeg)));
        turn->click();
        QCOMPARE(desk.rotor.targets, QVector<double>{aim->shortPathDeg});
        desk.rotor.available = false;
        emit desk.contact.changed();
        QVERIFY(!turn->isEnabled());
        QVERIFY(text(station, "turnBeamWords").endsWith("The rotor is not connected."));
        desk.rotor.available = true;
        AppSettings::instance().remove(QLatin1String(kGridKey));
        emit desk.contact.changed();
        QVERIFY(!turn->isEnabled());
        QCOMPARE(text(station, "turnBeamWords"), QrzApplet::noStationGridReason());
        NewContactPanel without(&desk.contact, nullptr, nullptr);
        QVERIFY(!without.findChild<QPushButton*>("turnBeam")->isEnabled());
        QVERIFY(!text(without, "turnBeamWords").isEmpty());
    }

    void fillsAnEarlierContact()
    {
        Desk desk;
        desk.add({{"CALL", "K1ABCD"}, {"NAME", "Logged Name"}});
        StationPanel station(&desk.contact, nullptr, nullptr);
        station.show();
        desk.contact.setCall("K1ABCD");
        // Out of the way first, as the layout rebuilds its rows.
        const auto fill = [&station]() -> QPushButton* {
            for (auto* button : station.findChildren<QPushButton*>("earlierFill")) {
                if (button->isVisible()) { return button; }
            }
            return nullptr;
        };
        QTRY_VERIFY(fill());
        QVERIFY(!fill()->isEnabled());
        desk.contact.answerLookup("K1ABCD", true, kRecord, {});
        QVERIFY(fill()->isEnabled());
        fill()->click();
        QTRY_COMPARE(text(station, "earlierStatus"), "Added the grid, place, state, county.");
        QTRY_VERIFY(!desk.contact.earlier().isEmpty() && desk.contact.earlier().first().field("QTH") == "Sampleton");
        auto* undo = station.findChild<QPushButton*>("earlierUndo");
        QVERIFY(undo->isVisible());
        undo->click();
        QTRY_COMPARE(text(station, "earlierStatus"), "The details are blank again.");
        QTRY_VERIFY(!desk.contact.earlier().isEmpty() && desk.contact.earlier().first().field("QTH").isEmpty());
    }

    // JJ saw "null" on an earlier screen.
    void neverShowsNull()
    {
        Desk desk;
        NewContactPanel entry(&desk.contact, &desk.rotor, nullptr);
        StationPanel station(&desk.contact, &desk.rotor, nullptr);
        QsoLogApplet qso(nullptr, &desk.contact);
        QrzApplet qrz(nullptr);
        qrz.setLogbook(&desk.log);
        qrz.setContact(&desk.contact);
        const std::initializer_list<QWidget*> panels{&entry, &station, &qso, &qrz};
        const auto look = [&panels](const QString& without) {
            for (const QWidget* const panel : panels) {
                const QString bad = badWords(*panel);
                QVERIFY2(bad.isEmpty(), qPrintable("without " + without + ": " + bad));
            }
        };
        look("anything");
        QStringList missing{QString()};
        missing << kRecord.keys();
        for (const QString& key : std::as_const(missing)) {
            for (const bool isNull : {false, true}) {
                QJsonObject record = kRecord;
                if (isNull && !key.isEmpty()) {
                    record.insert(key, QJsonValue::Null);
                } else {
                    record.remove(key);
                }
                desk.contact.clear();
                desk.contact.setCall("K1ABCD");
                desk.contact.answerLookup("K1ABCD", true, record, {});
                look(key);
                if (key == "name") {
                    QCOMPARE(text(station, "stationName"), "");
                    QVERIFY(entry.findChild<QLineEdit*>("name")->text().isEmpty());
                }
            }
        }
        desk.contact.clear();
        desk.contact.setCall("K1ABCD");
        desk.contact.answerLookup("K1ABCD", true, {}, {});
        look("a record");
        // Contacts with as little as there can be in them.
        const QMap<QString, QString> whole{{"NAME", "Sam"}, {"GRIDSQUARE", "FN42"}, {"QTH", "Sampleton"}, {"STATE", "CT"},
                                           {"CNTY", "CT,Sample"}, {"MODE", "SSB"}, {"BAND", "20m"}};
        int day = 10;
        for (const QString& key : whole.keys()) {
            QMap<QString, QString> fields = whole;
            if (key == "BAND") { fields.insert("FREQ", "14.2"); }
            fields.insert(key, "");
            fields.insert("CALL", "K1ABCD");
            fields.insert("QSO_DATE", QString("202601%1").arg(day++));
            if (key == "MODE") { continue; } // The log takes no contact without one.
            desk.add(fields);
            const int want = day - 10;
            Q_UNUSED(want);
            QTRY_VERIFY(!desk.contact.earlier().isEmpty());
            look(key);
        }
        desk.contact.setRadio({});
        look("a radio");
    }

    // The real main window: Tools > Logbook, Fix, and the panels between the two.
    void joinsTheMainWindow()
    {
        const auto window = makeWindow();
        ContactInProgress* const contact = window->radioModel()->contactInProgress();
        QVERIFY(contact);
        LogbookWindow* const book = openLogbook(*window);
        QVERIFY(book && book->isVisible());
        QCOMPARE(openLogbook(*window), book); // The one there is.
        QVERIFY(book->panels()->hasKind("new") && book->panels()->hasKind("station"));
        contact->setCall("K1ABCD");
        auto* const qso = window->findChild<QsoLogApplet*>();
        auto* const qrz = window->findChild<QrzApplet*>();
        QVERIFY(qso && qrz);
        QCOMPARE(qso->findChild<QLineEdit*>("call")->text(), "K1ABCD");
        QCOMPARE(text(*book, "stationCall"), "K1ABCD");
        QCOMPARE(badWords(*book), QString());
        QCOMPARE(badWords(*qso), QString());
        QCOMPARE(badWords(*qrz), QString());

        emit book->fixRequested("wavelog");
        auto* const setup = window->findChild<SetupDialog*>();
        QTRY_VERIFY(setup && setup->isVisible());
        // Each one opens its own page.
        const auto page = [&window] {
            auto* const open = window->findChild<SetupDialog*>();
            return open && open->isVisible() ? open->findChild<QTreeWidget*>()->currentItem()->text(0) : QString();
        };
        QCOMPARE(page(), "Wavelog");
        setup->close();
        emit book->fixRequested("qrz");
        QTRY_COMPARE(page(), "QRZ");
        window->findChild<SetupDialog*>()->close();
        auto* const visible = window->findChild<AppletVisibilityController*>();
        QVERIFY(visible && !visible->isVisible("Qrz"));

        // To the main window, from a layout that is not the first.
        book->showLayout("Contest");
        const QJsonObject before = book->panels()->arrangement();
        QVERIFY(book->panels()->isInUse("new"));
        QVERIFY(!visible->isVisible("QsoLog"));
        emit book->panels()->sendToMainWindow("new");
        QVERIFY(visible->isVisible("QsoLog"));
        QTRY_VERIFY(qso->isVisible());
        QVERIFY(!book->panels()->isInUse("new"));
        QCOMPARE(book->panels()->arrangement(), before);
        QVERIFY(!qso->findChild<QWidget*>("putBack_new")->isHidden());
        // It works there.
        contact->clear();
        QTest::keyClicks(qso->findChild<QLineEdit*>("call"), "w1qra");
        QCOMPARE(contact->call(), "W1QRA");

        // Back by the button in it, while the logbook shows another layout.
        book->showLayout("Review");
        qso->findChild<QPushButton*>("putBack")->click();
        QCOMPARE(book->layoutName(), "Contest");
        QCOMPARE(book->panels()->arrangement(), before);
        QVERIFY(book->panels()->isInUse("new"));
        QVERIFY(!visible->isVisible("QsoLog"));

        // Back from the Panels menu.
        emit book->panels()->sendToMainWindow("new");
        auto* const menu = book->findChild<QMenu*>("logbookPanelsMenu");
        emit menu->aboutToShow();
        auto* const row = menu->findChild<QAction*>("new");
        QCOMPARE(row->text(), "New contact (in the main window)");
        row->trigger();
        QVERIFY(book->panels()->isInUse("new"));
        QVERIFY(!visible->isVisible("QsoLog"));

        // One that was in the main window before is still there after.
        visible->setVisible("QsoLog", true);
        emit book->panels()->sendToMainWindow("new");
        QVERIFY(!book->panels()->isInUse("new"));
        qso->findChild<QPushButton*>("putBack")->click();
        QVERIFY(book->panels()->isInUse("new"));
        QVERIFY(visible->isVisible("QsoLog"));
        QVERIFY(qso->findChild<QWidget*>("putBack_new")->isHidden());

        // Hidden in the main window, it is in the logbook again.
        emit book->panels()->sendToMainWindow("station");
        QVERIFY(visible->isVisible("Qrz"));
        visible->setVisible("Qrz", false);
        QVERIFY(!window->findChild<SentPanels*>()->isAway("station"));
    }

    // The QRZ panel has a callsign box only while the QSO Log is not showing.
    void qrzPanelIsTheCardBesideTheQsoLog()
    {
        WorkspacePreview::setEnabledForTest(true);
        const auto putBack = qScopeGuard([] { WorkspacePreview::setEnabledForTest(false); });
        auto window = makeWindow();
        auto* visible = window->findChild<AppletVisibilityController*>();
        auto* qso = window->findChild<QsoLogApplet*>();
        auto* qrz = window->findChild<QrzApplet*>();
        auto* contact = window->radioModel()->contactInProgress();
        const auto boxed = [&qrz] { return !qrz->findChild<QLineEdit*>("qrzCall")->isHidden(); };
        const auto kept = [&] {
            return QStringList{contact->call(), qrz->findChild<QLineEdit*>("qrzCall")->text(), text(*qrz, "qrzStatus"),
                               text(*qrz, "qrzName")}.join(u'|');
        };
        const QString all = QStringLiteral("K1ABCD|K1ABCD|K1ABCD|Invented Person");
        contact->setCall("K1ABCD");
        contact->answerLookup("K1ABCD", true, kRecord, {});
        contact->lookUpNow(); // It is known, so this only stops the question that would follow.
        visible->setVisible("Qrz", true);
        QTRY_VERIFY(qrz->isVisible());
        QVERIFY(boxed());
        QCOMPARE(kept(), all);

        // Shown and hidden by its tick.
        visible->setVisible("QsoLog", true);
        QTRY_VERIFY(!boxed());
        QVERIFY(qso->isVisible());
        QCOMPARE(kept(), all);
        // Its text and buttons are as large as those of the QSO Log, and the
        // name is bold and a step larger, as on the logbook window's card.
        const auto px = [](QWidget& in, const char* name) {
            const QFont font = in.findChild<QWidget*>(QLatin1StringView(name))->font();
            return font.pixelSize() + (font.bold() ? 1000 : 0);
        };
        StationPanel station(contact, nullptr, nullptr);
        QCOMPARE(px(*qrz, "qrzName") - px(*qso, "who"), px(station, "stationName") - px(station, "stationCountry"));
        for (const char* name : {"qrzDetail", "qrzStatus", "qrzBeam", "qrzInLog", "qrzLoginStatus", "qrzSignedIn"}) {
            QCOMPARE(px(*qrz, name), px(*qso, "who"));
        }
        const auto* const clear = qso->findChild<QPushButton*>("clear");
        for (const char* name : {"qrzTurnBeam", "qrzOpenPage"}) {
            const auto* const button = qrz->findChild<QPushButton*>(name);
            QCOMPARE(px(*qrz, name), px(*qso, "clear"));
            QCOMPARE(button->sizeHint().height(), clear->sizeHint().height());
        }
        visible->setVisible("QsoLog", false);
        QTRY_VERIFY(boxed());
        QCOMPARE(kept(), all);
        visible->setVisible("QsoLog", true);
        QTRY_VERIFY(!boxed());

        // In a window of its own, which is closed, shown and docked again.
        auto* const manager = window->findChild<ContainerManager*>();
        const QString type = ContainerContentRegistry::appletTypeForVisibilityId("QsoLog");
        const auto holder = [&manager, &type](QString* entry = nullptr) {
            for (const ContainerDocument& container : manager->workspaceStore()->snapshot().containers) {
                for (const ContentEntry& content : container.contents) {
                    if (content.typeId != type) { continue; }
                    if (entry) { *entry = content.id; }
                    return container.id;
                }
            }
            return QString();
        };
        QString entry;
        const QString panel = holder(&entry);
        QVERIFY(manager->arrangeController()->popOut(entry).ok);
        QVERIFY(holder() != panel);
        QTRY_VERIFY(qso->isVisible() && !boxed());
        manager->setContainerVisible(holder(), false);
        QTRY_VERIFY(boxed());
        manager->setContainerVisible(holder(), true);
        QTRY_VERIFY(!boxed());
        QVERIFY(manager->arrangeController()->returnEntry(entry).ok);
        QCOMPARE(holder(), panel);
        QTRY_VERIFY(qso->isVisible() && !boxed());
        QCOMPARE(kept(), all);

        // Folded to its header, it is not showing.
        QVERIFY(manager->arrangeController()->popOut(entry).ok);
        QTRY_VERIFY(!boxed());
        manager->container(holder())->setMinimised(true);
        QTRY_VERIFY(boxed());
        manager->container(holder())->setMinimised(false);
        QTRY_VERIFY(!boxed());
        // Nor when the panel it is in is closed, though its tick stays.
        QVERIFY(manager->arrangeController()->returnEntry(entry).ok);
        QTRY_VERIFY(qso->isVisible());
        QLabel* menuIcon = nullptr;
        for (QLabel* const label : window->findChildren<QLabel*>()) {
            if (label->property("isPanelToggle").toBool()) { menuIcon = label; }
        }
        QVERIFY(menuIcon);
        QTest::mouseClick(menuIcon, Qt::LeftButton);
        QTRY_VERIFY(!qso->isVisible());
        QTRY_VERIFY(boxed());
        QTest::mouseClick(menuIcon, Qt::LeftButton);
        QTRY_VERIFY(!boxed());

        // Another workspace profile.
        WorkspaceProfiles* const profiles = window->workspaceProfiles();
        QVERIFY(profiles);
        const QString with = profiles->activeId();
        QVERIFY(profiles->save().ok());
        QVERIFY(profiles->createFromCurrent("Without").ok());
        const QString without = profiles->activeId();
        visible->setVisible("QsoLog", false);
        QTRY_VERIFY(boxed());
        QVERIFY(profiles->switchTo(with).ok());
        QTRY_VERIFY(!boxed());
        QVERIFY(profiles->switchTo(without).ok());
        QTRY_VERIFY(boxed());
        QVERIFY(profiles->switchTo(with).ok());
        QTRY_VERIFY(!boxed());
        QCOMPARE(kept(), all);

        // At the start of the program.
        window.reset();
        window = makeWindow();
        qrz = window->findChild<QrzApplet*>();
        QTRY_VERIFY(qrz->isVisible() && !boxed());
    }

    void takesAnyPanel()
    {
        const auto window = makeWindow();
        window->addLogbookPanel("onAir", [](QWidget* parent) { return new Test::PlainLogbookPanel("onAir", parent); });
        LogbookWindow* const book = openLogbook(*window);
        const QJsonObject before = book->panels()->arrangement();
        QVERIFY(book->panels()->isInUse("onAir"));
        const auto here = [&window, book]() -> QWidget* {
            for (auto* bar : window->findChildren<QWidget*>("putBack_onAir")) {
                if (bar->isVisible() && !book->isAncestorOf(bar)) { return bar; }
            }
            return nullptr;
        };
        QVERIFY(!here());
        emit book->panels()->sendToMainWindow("onAir");
        QTRY_VERIFY(here());
        QVERIFY(here()->parentWidget()->findChild<QLabel*>()->isVisible());
        QVERIFY(!book->panels()->isInUse("onAir"));
        here()->findChild<QPushButton*>("putBack")->click();
        QTRY_VERIFY(!here());
        QVERIFY(book->panels()->isInUse("onAir"));
        QCOMPARE(book->panels()->arrangement(), before);
    }

    void theMapAndTheLogWorkInTheMainWindow()
    {
        const auto window = makeWindow();
        LogbookWindow* const book = openLogbook(*window);
        const QJsonObject before = book->panels()->arrangement();
        const auto outside = [&window, book](const char* id) -> LogbookPanel* {
            for (auto* panel : window->findChildren<LogbookPanel*>()) {
                if (panel->id() == QLatin1String(id) && panel->isVisible() && !book->isAncestorOf(panel)) { return panel; }
            }
            return nullptr;
        };
        for (const char* id : {"map", "log"}) {
            QVERIFY(book->panels()->isInUse(id));
            emit book->panels()->sendToMainWindow(id);
            QTRY_VERIFY(outside(id));
            QVERIFY(!book->panels()->isInUse(id));
            QVERIFY(outside(id)->width() >= outside(id)->usableMinimum().width());
        }
        // What opens contacts opens them there, also from the logbook window.
        LogFilter filter;
        filter.bands = {"20m"};
        book->showInLog(filter);
        QCOMPARE(dynamic_cast<LogTablePanel*>(outside("log"))->filter().bands, QStringList("20m"));
        QVERIFY(!book->panels()->isInUse("log"));
        QCOMPARE(book->links()->logPanel(book), outside("log"));
        for (const char* id : {"map", "log"}) {
            window->findChild<QWidget*>(QStringLiteral("putBack_") + id)->findChild<QPushButton*>("putBack")->click();
            QTRY_VERIFY(!outside(id));
            QVERIFY(book->panels()->isInUse(id));
        }
        QCOMPARE(book->panels()->arrangement(), before);
        // With the logbook closed, a count opens it.
        delete book;
        window->findChild<LogbookLinks*>()->showInLog(filter);
        auto* const again = window->findChild<LogbookWindow*>("logbookWindow");
        QVERIFY(again && again->panels()->isInUse("log"));
        QCOMPARE(dynamic_cast<LogTablePanel*>(again->panels()->panel("log"))->filter().bands, QStringList("20m"));
    }

    void theStationFitsItsNarrowestPanel()
    {
        Desk desk;
        desk.add({{"CALL", "K1ABCD"}, {"MODE", "OLIVIA"}, {"NAME", "Somebody With A Long Name"}});
        StationPanel station(&desk.contact, nullptr, nullptr);
        station.resize(station.usableMinimum());
        station.show();
        desk.contact.setCall("K1ABCD");
        desk.contact.answerLookup("K1ABCD", true, kRecord, {});
        QTRY_VERIFY(station.findChild<QPushButton*>("earlierFill"));
        const auto* const area = station.findChild<QScrollArea*>();
        QTRY_COMPARE(area->widget()->width(), area->viewport()->width()); // Nothing is cut at the right.
    }

    void everyLampIsReadWhole()
    {
        Desk desk;
        NewContactPanel panel(&desk.contact, nullptr, nullptr);
        for (const int width : {240, 262, 299, 400, 700}) {
            panel.resize(width, 500);
            panel.show();
            QCoreApplication::processEvents();
            auto* const lamps = panel.findChild<QWidget*>("stationLamps");
            const auto all = lamps->findChildren<QWidget*>(Qt::FindDirectChildrenOnly);
            QCOMPARE(all.size(), 8);
            for (const QWidget* const lamp : all) {
                QVERIFY2(lamp->width() >= lamp->property("needs").toInt(), qPrintable(lamp->objectName()));
                QVERIFY(lamps->rect().contains(lamp->geometry()));
            }
        }
    }

    void aFieldHasItsLineAllAround()
    {
        Desk desk;
        NewContactPanel panel(&desk.contact, nullptr, nullptr);
        panel.resize(400, 500);
        panel.show();
        QCoreApplication::processEvents();
        for (const char* name : {"call", "sent", "grid", "comment"}) {
            const QImage seen = panel.findChild<QLineEdit*>(QLatin1String(name))->grab().toImage();
            const QPoint middle = seen.rect().center();
            const QColor left = seen.pixelColor(0, middle.y());
            QVERIFY(left != seen.pixelColor(middle.x() * 3 / 2, 3)); // Not the field itself.
            QCOMPARE(seen.pixelColor(middle.x(), 0), left);
            QCOMPARE(seen.pixelColor(middle.x(), seen.height() - 1), left);
            QCOMPARE(seen.pixelColor(seen.width() - 1, middle.y()), left);
        }
    }

    void remembersWhatWasSent()
    {
        {
            SentPanels sent;
            sent.send("map", "Digital");
        }
        SentPanels again;
        QVERIFY(again.isAway("map"));
        QCOMPARE(again.layoutOf("map"), "Digital");
        FakeLogbookAccess log;
        LogbookWindow window(&log, {});
        Test::addPlainPanels(window.panels());
        window.setSentPanels(&again);
        window.show();
        QVERIFY(!window.panels()->isInUse("map"));
        window.bringBack("map");
        QCOMPARE(window.layoutName(), "Digital");
        QVERIFY(window.panels()->isInUse("map"));
    }

    void saysWhatIsWrongWithTheLogFirst()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        log.setDocument({{"problem", "This logbook could not be upgraded. You can read it and add contacts."}});
        LogbookWindow window(&log, {});
        Test::addPlainPanels(window.panels());
        window.show();
        QVERIFY(window.findChild<QWidget*>("logbookTrouble")->isVisible());
        QVERIFY(text(window, "logbookTroubleTitle").contains("could not be upgraded"));
        auto* fix = window.findChild<QPushButton*>("logbookFix");
        fix->click(); // To the backups, in this window.
        QVERIFY(window.panels()->isInUse("backups"));
        window.findChild<QPushButton*>("logbookLater")->click();
        QVERIFY(!window.findChild<QWidget*>("logbookTrouble")->isVisible());
        // QRZ is asked about by the name the Core knows.
        QCOMPARE(log.asked.first(), (QJsonObject{{"type", "service"}, {"service", "qrz"}, {"do", "state"}}));
    }
};

QTEST_MAIN(TestLogbookEntryPanels)
#include "tst_logbook_entry_panels.moc"
