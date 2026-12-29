// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of live spots in the logbook.
#include "core/AppSettings.h"
#include "core/DxccColorProvider.h"
#include "core/LogbookStore.h"
#include "core/RadioDiscovery.h"
#include "fakes/FakeLogbookAccess.h"
#include "fakes/RemoteWindowHarness.h"
#include "gui/MainWindow.h"
#include "gui/SpectrumWidget.h"
#include "gui/applets/QsoLogApplet.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/panels/AlertsPanel.h"
#include "gui/logbook/panels/BandMapPanel.h"
#include "gui/logbook/panels/NewContactPanel.h"
#include "gui/logbook/panels/OnAirPanel.h"
#include "gui/widgets/StatusToast.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/SpotModel.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LiveSpots.h"

#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QSemaphore>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeLogbookAccess;
using NereusSDR::Test::RemoteWindowHarness;

namespace {

const QDateTime kStart = QDateTime::fromString("2026-12-20T18:30:00Z", Qt::ISODate);

QString text(const QWidget& in, const char* name)
{
    const auto* label = in.findChild<QLabel*>(QLatin1String(name));
    return label ? label->text() : QStringLiteral("no such label");
}

void addTo(LogbookAccess& log, const QString& call, const QString& band, const QString& mode)
{
    ChangeSet set;
    set.changes = {{QUuid::createUuid(), LogAction::Add, 0,
                    {{"CALL", call}, {"BAND", band}, {"MODE", mode}, {"QSO_DATE", "20260101"}, {"TIME_ON", "120000"}}}};
    log.apply(set, {});
}

} // namespace

class TestLogbookOnAir : public QObject {
    Q_OBJECT
private:
    struct Desk {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        SpotModel spots;
        QDateTime now{kStart};
        ContactInProgress contact{nullptr, [this] { return now; }};
        std::unique_ptr<LiveSpots> live;
        QVector<int> gone;
        QString refusal;
        Desk()
        {
            log.openLog(dir.filePath("log.sqlite"));
            contact.setLogbook(&log);
            contact.setRadio(RadioNow::from(WavelogRadio{{14250300, "USB", 'A'}, std::nullopt}));
            live = std::make_unique<LiveSpots>(&spots, &log, nullptr, [this] { return now; });
            live->lightLampOf(&contact);
        }
        void hear(int index, const QString& call, double mhz, const QString& mode)
        {
            spots.applySpotStatus(index, {{"callsign", call}, {"rx_freq", QString::number(mhz, 'f', 6)}, {"mode", mode},
                                          {"source", "Cluster"}, {"timestamp", QString::number(now.toSecsSinceEpoch())}});
        }
        GoToSpot go()
        {
            return [this](int index) {
                gone << index;
                return refusal;
            };
        }
        const RankedSpot* row(const QString& call) const
        {
            const auto& all = live->spots();
            const auto at = std::find_if(all.cbegin(), all.cend(), [&call](const RankedSpot& spot) { return spot.call == call; });
            return at == all.cend() ? nullptr : &*at;
        }
    };

    std::unique_ptr<MainWindow> makeWindow()
    {
        auto window = std::make_unique<MainWindow>(RemoteStationOptions{}, nullptr, MainWindow::ConnectionStartup::Deferred);
        window->radioModel()->setBoardForTest(HPSDRHW::Saturn);
        window->radioModel()->configureStreamPool(/*userDdcCount=*/5, /*maxSlices=*/5, /*defaultRateHz=*/192000);
        window->resize(1500, 950);
        window->show();
        window->radioModel()->setConnectionStateForTest(ConnectionState::Connected);
        for (int i = 0; i < 8; ++i) { QCoreApplication::processEvents(); }
        return window;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(RemoteWindowHarness::useIsolatedProfile(QStringLiteral("logbook-on-air")));
        RadioDiscovery discovery;
        discovery.holdOffScans(std::chrono::hours(24)); // For every one in this process.
    }
    void init() { QVERIFY(RemoteWindowHarness::clearIsolatedProfile()); }

    void changesWhenAContactIsLogged()
    {
        Desk desk;
        DxccColorProvider colors;
        colors.setEnabled(true);
        connect(desk.live.get(), &LiveSpots::changed, &colors, [&] { colors.setNeeds(desk.live->needs()); });
        desk.hear(1, "ZL1QRA", 14.250, "USB");
        QTRY_VERIFY(desk.row("ZL1QRA"));
        QCOMPARE(desk.row("ZL1QRA")->need, SpotNeed::NewCountry);
        QCOMPARE(colors.colorForSpot("ZL1QRA", 14.250, "USB"), colors.colorNewDxcc);
        // As it arrives from the phone: only the log says that it changed.
        addTo(desk.log, "ZL4QRB", "40m", "SSB");
        QTRY_COMPARE(desk.row("ZL1QRA")->need, SpotNeed::NewOnBand);
        QCOMPARE(colors.colorForSpot("ZL1QRA", 14.250, "USB"), colors.colorNewBand);
        addTo(desk.log, "ZL1QRA", "20m", "SSB");
        QTRY_COMPARE(desk.row("ZL1QRA")->need, SpotNeed::NotConfirmed);
        QCOMPARE(colors.colorForSpot("ZL1QRA", 14.250, "USB"), colors.colorNotConfirmed);
    }

    void onTheAirPanel()
    {
        Desk desk;
        addTo(desk.log, "DL1QRA", "20m", "SSB");
        OnAirPanel panel(desk.live.get(), &desk.contact, desk.go(), nullptr);
        panel.resize(300, 400);
        panel.show();
        QTRY_VERIFY(text(panel, "onAirWords").startsWith("No spots so far."));
        desk.hear(1, "DL2QRB", 14.210, "USB");
        desk.hear(2, "ZL1QRA", 14.250, "USB");
        desk.hear(3, "DL3QRC", 7.150, "LSB");
        auto* const list = panel.findChild<QListView*>("onAirList");
        QTRY_COMPARE(list->model()->rowCount(), 2); // Everything new.
        QCOMPARE(text(panel, "onAirWords"), "2 callsigns");
        QVERIFY(list->model()->index(0, 0).data().toString().startsWith("ZL1QRA on 20m, 14.2500 USB, New Zealand. New country."));

        QTest::mouseClick(list->viewport(), Qt::LeftButton, {}, list->visualRect(list->model()->index(0, 0)).center());
        QCOMPARE(desk.gone, QVector<int>{2});
        desk.refusal = "Unlock the slice to tune.";
        list->setCurrentIndex(list->model()->index(1, 0));
        QTest::keyClick(list, Qt::Key_Return);
        QCOMPARE(desk.gone, QVector<int>({2, 3}));
        QCOMPARE(text(panel, "onAirWords"), "Unlock the slice to tune.");

        auto* const show = panel.findChild<QComboBox*>("onAirShow");
        show->setCurrentIndex(show->findText("All spots"));
        emit show->activated(show->currentIndex());
        QCOMPARE(list->model()->rowCount(), 3);
        auto* const band = panel.findChild<QComboBox*>("onAirBand");
        band->setCurrentIndex(band->findText("15m"));
        emit band->activated(band->currentIndex());
        QCOMPARE(text(panel, "onAirWords"), "Nobody is spotted on 15m right now.");
        // The choice stays.
        OnAirPanel again(desk.live.get(), &desk.contact, desk.go(), nullptr);
        QCOMPARE(again.findChild<QComboBox*>("onAirBand")->currentText(), "15m");
        QCOMPARE(again.findChild<QComboBox*>("onAirShow")->currentText(), "All spots");
    }

    void bandMapPanel()
    {
        Desk desk;
        QVector<double> tuned;
        BandMapPanel panel(desk.live.get(), &desk.contact, desk.go(), [&](double hz) {
            tuned << hz;
            return desk.refusal;
        }, nullptr);
        panel.resize(300, 400);
        panel.show();
        desk.hear(1, "ZL1QRA", 14.260, "USB");
        desk.hear(2, "JA1QRB", 14.260, "USB"); // On the same frequency.
        desk.hear(3, "DL1QRC", 14.340, "USB"); // Beyond 60 kHz.
        QTRY_COMPARE(text(panel, "bandMapWords"), "2 callsigns");
        const auto one = panel.placeOf("ZL1QRA");
        const auto two = panel.placeOf("JA1QRB");
        QVERIFY(one && two && std::abs(one->y() - two->y()) >= 16);
        auto* const scale = panel.findChild<QWidget*>("bandMapScale");
        QTest::mouseClick(scale, Qt::LeftButton, {}, scale->mapFrom(&panel, *one));
        QCOMPARE(desk.gone, QVector<int>{1});
        // The middle of the scale is where the radio is.
        QTest::mouseClick(scale, Qt::LeftButton, {}, QPoint(20, scale->height() / 2));
        QCOMPARE(tuned.size(), 1);
        QVERIFY(std::abs(tuned.first() - 14250300) < 600);
        desk.refusal = "Wait until the radio is receiving to tune.";
        QTest::keyClick(scale, Qt::Key_Down);
        QTest::keyClick(scale, Qt::Key_Return);
        QCOMPARE(text(panel, "bandMapWords"), desk.refusal);
        panel.findChild<QPushButton*>("bandMapWider")->click();
        QCOMPARE(text(panel, "bandMapWords"), "3 callsigns");
        // One station in two modes is two lines, and the keys tell them apart.
        desk.refusal.clear();
        desk.gone.clear();
        desk.hear(4, "ZL1QRA", 14.255, "CW");
        QTRY_VERIFY(desk.live->spots().size() >= 4);
        QTest::keyClick(scale, Qt::Key_Up);
        for (int i = 0; i < 5; ++i) { QTest::keyClick(scale, Qt::Key_Up); }
        QSet<int> tunedTo;
        for (int i = 0; i < 5; ++i) {
            QTest::keyClick(scale, Qt::Key_Return);
            QTest::keyClick(scale, Qt::Key_Down);
        }
        for (const int index : std::as_const(desk.gone)) { tunedTo.insert(index); }
        QVERIFY2(tunedTo.contains(1) && tunedTo.contains(4), qPrintable(QString::number(tunedTo.size())));
        desk.contact.setRadio({});
        QCOMPARE(text(panel, "bandMapWords"), "Connect a radio to see the band around it.");
    }

    // The shaded part is the slice's filter: below the frequency in LSB, on both
    // sides in AM, and as wide as it is now.
    void theBandMapShadesTheFilter_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::addColumn<double>("low");
        QTest::addColumn<double>("high");
        QTest::newRow("LSB") << "LSB" << -2900.0 << -100.0;
        QTest::newRow("USB") << "USB" << 100.0 << 2900.0;
        QTest::newRow("AM") << "AM" << -4000.0 << 4000.0;
        QTest::newRow("a narrow LSB") << "LSB" << -1500.0 << -300.0;
    }
    void theBandMapShadesTheFilter()
    {
        QFETCH(QString, mode);
        QFETCH(double, low);
        QFETCH(double, high);
        Desk desk;
        BandMapPanel panel(desk.live.get(), &desk.contact, desk.go(), {}, nullptr);
        panel.resize(300, 500);
        panel.show();
        auto* const closer = panel.findChild<QPushButton*>("bandMapCloser");
        while (closer->isEnabled()) { closer->click(); } // 12 kHz to each side.
        // Another filter first, so that the panel has to follow.
        RadioNow radio = RadioNow::from(WavelogRadio{{7152000, mode, 'A'}, std::nullopt});
        radio.lowHz = 7152000 + 200;
        radio.highHz = 7152000 + 600;
        desk.contact.setRadio(radio);
        radio.lowHz = 7152000 + low;
        radio.highHz = 7152000 + high;
        desk.contact.setRadio(radio);
        auto* const scale = panel.findChild<QWidget*>("bandMapScale");
        const QImage picture = scale->grab().toImage();
        const double k = picture.devicePixelRatio();
        const double perHz = scale->height() / 24000.0;
        const int middle = scale->height() / 2;
        const int x = int(80 * k); // Between the numbers and the callsigns: both are kept clear.
        const QColor plain = picture.pixelColor(x, int(2 * k));
        const auto shaded = [&](double hz) { return picture.pixelColor(x, int((middle + hz * perHz) * k)) != plain; };
        QVERIFY(shaded(low + 150));
        QVERIFY(shaded((low + high) / 2 + 60));
        QVERIFY(shaded(high - 150));
        QVERIFY(!shaded(low - 250));
        QVERIFY(!shaded(high + 250));
    }

    // What the window tells the band map: the edges the main window draws.
    void theRadioIsReadWithItsFilter()
    {
        const auto window = makeWindow();
        RadioModel* const model = window->radioModel();
        QTRY_VERIFY(model->activeSlice());
        SliceModel* const slice = model->activeSlice();
        ContactInProgress* const contact = model->contactInProgress();
        slice->setFrequency(7.152e6);
        for (const DSPMode mode : {DSPMode::LSB, DSPMode::AM, DSPMode::CWU, DSPMode::USB}) {
            slice->setDspMode(mode);
            contact->readRadio();
            QCOMPARE(contact->radio().lowHz, slice->passbandOriginHz() + slice->filterLow());
            QCOMPARE(contact->radio().highHz, slice->passbandOriginHz() + slice->filterHigh());
        }
        slice->setFilter(200, 1800);
        QTRY_COMPARE(contact->radio().highHz, 7153800.0);
        QCOMPARE(contact->radio().lowHz, 7152200.0);
    }

    // The tuned frequency is marked, and its line goes through nobody's callsign.
    void theBandMapsLineLeavesTheCallsigns()
    {
        Desk desk;
        BandMapPanel panel(desk.live.get(), &desk.contact, desk.go(), {}, nullptr);
        panel.resize(420, 400);
        panel.show();
        const QStringList calls{"ZL1QRA", "JA1QRB", "DL1QRC", "VE3QRD/P", "F5QRE"};
        for (int many = 1; many <= calls.size(); ++many) {
            desk.hear(many, calls.at(many - 1), 14.2503, "USB");
            QTRY_VERIFY(panel.placeOf(calls.at(many - 1)));
            for (const QSize size : {QSize(420, 400), QSize(420, 401), QSize(230, 333), QSize(150, 200), QSize(110, 120)}) {
                panel.resize(size);
                auto* const scale = panel.findChild<QWidget*>("bandMapScale");
                const QImage picture = scale->grab().toImage();
                const double k = picture.devicePixelRatio();
                const QColor line = QColor::fromString(QLatin1String(LogbookLook::kCallColour));
                // How much of the line's color there is across, at the tuned frequency.
                const auto across = [&](int from, int to) {
                    int most = 0;
                    for (int y = scale->height() / 2 - 1; y <= scale->height() / 2 + 1; ++y) {
                        int found = 0;
                        for (int x = from; x < to; ++x) { found += picture.pixelColor(int(x * k), int(y * k)) == line; }
                        most = std::max(most, found);
                    }
                    return most;
                };
                const QString where = QStringLiteral("%1 at %2x%3").arg(many).arg(size.width()).arg(size.height());
                QVERIFY2(across(0, 10) >= 9, qPrintable(where));
                QFont bold = scale->font();
                bold.setPixelSize(13);
                bold.setWeight(QFont::DemiBold);
                const QFontMetrics metrics(bold);
                for (int i = 0; i < many; ++i) {
                    const std::optional<QPoint> at = panel.placeOf(calls.at(i));
                    if (at && std::abs(scale->mapFrom(&panel, *at).y() - scale->height() / 2) <= 9) {
                        const QString shown = metrics.elidedText(calls.at(i), Qt::ElideRight, scale->width() - 4 - 88);
                        QVERIFY2(across(88, 88 + metrics.horizontalAdvance(shown)) == 0, qPrintable(where));
                    }
                }
            }
        }
    }

    void nextNeeded()
    {
        Desk desk;
        NewContactPanel panel(&desk.contact, nullptr, nullptr);
        auto* const next = panel.findChild<QPushButton*>("nextNeeded");
        panel.setSpots(desk.live.get(), desk.go());
        QVERIFY(!next->isEnabled());
        QCOMPARE(text(panel, "buttonNotes"), "Next needed: nothing else on 20m right now that you need. Spot… needs the main window.");
        int opened = 0;
        panel.setSpotting([&opened] { ++opened; });
        addTo(desk.log, "DL1QRA", "40m", "SSB");
        desk.hear(1, "DL2QRB", 14.210, "USB"); // New on 20m.
        desk.hear(2, "ZL1QRA", 14.250, "USB"); // A new country.
        desk.hear(3, "JA1QRC", 7.150, "LSB");  // Another one, on another band.
        QTRY_VERIFY(next->isEnabled());
        next->click();
        QCOMPARE(desk.gone, QVector<int>{2});
        desk.contact.setCall("ZL1QRA"); // Then the next one.
        QTRY_COMPARE(desk.live->nextNeeded("20m", "ZL1QRA")->call, "DL2QRB");
        next->click();
        QCOMPARE(desk.gone, QVector<int>({2, 1}));
        panel.findChild<QPushButton*>("spot")->click();
        QCOMPARE(opened, 1);
    }

    void alertsOnceInThirtyMinutes()
    {
        Desk desk;
        QSignalSpy alerted(desk.live.get(), &LiveSpots::alerted);
        AlertRule rule;
        rule.name = "New Zealand";
        rule.countries = {"New Zealand"};
        desk.live->saveRule(rule);
        QTRY_COMPARE(desk.live->rules().size(), 1);
        NewContactPanel entry(&desk.contact, nullptr, nullptr);
        const auto lit = [&entry] { return entry.findChild<QWidget*>("lampAlert")->property("lit").toBool(); };
        QVERIFY(!lit());
        AlertStrip strip(desk.live.get(), desk.go(), nullptr);
        QVERIFY(strip.isHidden());

        desk.hear(1, "ZL1QRA", 14.250, "USB");
        desk.hear(2, "DL1QRB", 14.260, "USB");
        QTRY_COMPARE(alerted.size(), 1);
        QCOMPARE(alerted.last().at(0).value<QVector<RankedSpot>>().size(), 1);
        QCOMPARE(alerted.last().at(1).toBool(), false); // No sound, for it was not chosen.
        QVERIFY(lit());
        QVERIFY(!strip.isHidden());
        QCOMPARE(text(strip, "alertStripWords"), "ZL1QRA (New Zealand) is on the air on 20m: 14.2500 USB. New country.");
        desk.contact.setCall("DL1QRB"); // This one is not it.
        QVERIFY(!lit());
        desk.contact.setCall("ZL1QRA");
        QTRY_VERIFY(lit());
        desk.contact.clear();

        // Heard again in the same half hour, by another source too.
        desk.now = kStart.addSecs(29 * 60);
        desk.hear(3, "ZL1QRA", 14.251, "USB");
        QTRY_COMPARE(desk.row("ZL1QRA")->index, 3);
        QCOMPARE(alerted.size(), 1);
        strip.findChild<QPushButton*>("alertStripDismiss")->click();
        QVERIFY(strip.isHidden());
        QVERIFY(!lit());
        // On another band it is told of at once.
        desk.hear(4, "ZL1QRA", 21.250, "USB");
        QTRY_COMPARE(alerted.size(), 2);
        // After the half hour only if it is heard again.
        desk.now = kStart.addSecs(31 * 60);
        desk.hear(5, "DL9QRD", 14.270, "USB");
        QTRY_VERIFY(desk.row("DL9QRD"));
        QCOMPARE(alerted.size(), 2);
        desk.hear(1, "ZL1QRA", 14.250, "USB");
        QTRY_COMPARE(alerted.size(), 3);
        // The button in the strip goes there.
        desk.refusal = "Unlock the slice to tune.";
        strip.findChild<QPushButton*>("alertStripTune")->click();
        QCOMPARE(desk.gone, QVector<int>{1});
        QVERIFY(text(strip, "alertStripWords").endsWith("Unlock the slice to tune."));
        desk.refusal.clear();
        strip.findChild<QPushButton*>("alertStripTune")->click();
        QVERIFY(strip.isHidden());
    }

    void alertsPanel()
    {
        Desk desk;
        QSignalSpy alerted(desk.live.get(), &LiveSpots::alerted);
        AlertsPanel panel(desk.live.get(), nullptr);
        panel.resize(280, 400);
        panel.show();
        const auto button = [&panel](const char* name) { return panel.findChild<QPushButton*>(QLatin1String(name)); };
        QVERIFY(!button("alertAdd")->isEnabled());
        auto* const who = panel.findChild<QLineEdit*>("alertWho");
        who->setText("Atlantis Island");
        button("alertAdd")->click();
        QCOMPARE(text(panel, "alertStatus"), "Atlantis Island is not a callsign, a prefix or a country in the list.");
        QVERIFY(desk.live->rules().isEmpty());
        who->setText("zl");
        panel.findChild<QComboBox*>("alertBand")->setCurrentText("20m");
        QTest::keyClick(who, Qt::Key_Return);
        QTRY_COMPARE(desk.live->rules().size(), 1);
        QCOMPARE(desk.live->rules().first().name, "Callsigns that begin with ZL on 20m");
        QVERIFY(desk.live->rules().first().on && !desk.live->rules().first().sound);
        QTRY_VERIFY(who->text().isEmpty());
        QTRY_COMPARE(text(panel, "alertCount"), "None on the air now");

        // Everything can be reached at the smallest size.
        panel.resize(panel.usableMinimum());
        QCoreApplication::processEvents();
        for (const char* name : {"alertSound", "alertOn", "alertRemove", "alertAdd"}) {
            const QWidget* const each = button(name);
            QVERIFY2(each->mapTo(&panel, each->rect().bottomRight()).x() < panel.width() - 12, name);
        }

        button("alertSound")->click();
        QTRY_VERIFY(desk.live->rules().first().sound);
        desk.hear(1, "ZL1QRA", 14.250, "USB");
        QTRY_COMPARE(alerted.size(), 1);
        QCOMPARE(alerted.last().at(1).toBool(), true);
        QTRY_COMPARE(text(panel, "alertCount"), "1 on the air now");

        const auto shown = [&](const char* name) {
            for (auto* each : panel.findChildren<QPushButton*>(QLatin1String(name))) {
                if (each->isVisible()) { return each; }
            }
            return static_cast<QPushButton*>(nullptr);
        };
        shown("alertOn")->click();
        QTRY_VERIFY(!desk.live->rules().first().on);
        QVERIFY(desk.live->told().isEmpty());
        desk.hear(2, "ZL2QRB", 14.255, "USB");
        QTRY_VERIFY(desk.row("ZL2QRB"));
        QCOMPARE(alerted.size(), 1);
        shown("alertRemove")->click();
        QTRY_VERIFY(desk.live->rules().isEmpty());
        QVERIFY(panel.findChild<QLabel*>("alertsEmpty")->isVisible());
    }

    void aBurstDoesNotHoldTheWindow()
    {
        Desk desk;
        OnAirPanel air(desk.live.get(), &desk.contact, desk.go(), nullptr);
        BandMapPanel map(desk.live.get(), &desk.contact, desk.go(), {}, nullptr);
        air.resize(300, 500);
        map.resize(300, 500);
        air.show();
        map.show();
        QTRY_VERIFY(text(air, "onAirWords").startsWith("No spots so far."));
        QSignalSpy changed(desk.live.get(), &LiveSpots::changed);
        const Qt::HANDLE window = QThread::currentThreadId();
        // Behind long work on the log's thread, the window still answers.
        QSemaphore hold;
        Qt::HANDLE log = nullptr;
        desk.log.worker->ask<int>(this, [&](LogbookStore&) {
            log = QThread::currentThreadId();
            hold.acquire();
            return 0;
        }, [](int) {});
        const char* const starts[] = {"DL", "JA", "ZL", "F", "G", "SM", "VK", "LU", "ZS", "PY"};
        for (int i = 0; i < 500; ++i) {
            desk.hear(i, QStringLiteral("%1%2QR%3").arg(QLatin1String(starts[i % 10])).arg(i / 260)
                             .arg(QChar(u'A' + i / 10 % 26)), 14.0 + (i % 340) / 1000.0, i % 2 ? "CW" : "USB");
        }
        int turns = 0;
        QTimer beat;
        connect(&beat, &QTimer::timeout, this, [&turns] { ++turns; });
        beat.start(20);
        QTRY_VERIFY(turns >= 20); // Past the settling time.
        QCOMPARE(changed.size(), 0);
        hold.release();
        QTRY_VERIFY(changed.size() > 0);
        QVERIFY(log && log != window);
        QVERIFY(changed.size() <= 2); // Not one for each spot.
        QVERIFY(desk.live->spots().size() > 200);
    }

    void aClickInTheMainWindow()
    {
        const auto window = makeWindow();
        RadioModel* const model = window->radioModel();
        QTRY_VERIFY(model->activeSlice());
        SliceModel* const slice = model->activeSlice();
        ContactInProgress* const contact = model->contactInProgress();
        slice->setFrequency(14.200e6);
        const auto hear = [model](int index, const QString& call, const QString& mhz, const QString& mode) {
            model->spotModel()->applySpotStatus(index, {{"callsign", call}, {"rx_freq", mhz}, {"tx_freq", mhz}, {"mode", mode},
                {"source", "Cluster"}, {"timestamp", QString::number(QDateTime::currentSecsSinceEpoch())}});
        };
        hear(1, "ZL1QRA", "14.250", "USB");
        hear(2, "JA1QRB", "14.260", "USB");
        // It says where it is, as an activator's spot does.
        model->spotModel()->applySpotStatus(2, {{"comment", "POTA US-9010"}});
        window->findChild<QAction*>("actLogbook")->trigger();
        auto* const book = window->findChild<LogbookWindow*>("logbookWindow");
        QVERIFY(book);
        book->showLayout("DX chase");
        auto* const air = book->findChild<QListView*>("onAirList");
        QTRY_VERIFY(air && air->model()->rowCount() == 2);
        const auto press = [air](const QString& call) {
            for (int row = 0; row < air->model()->rowCount(); ++row) {
                if (!air->model()->index(row, 0).data().toString().startsWith(call)) { continue; }
                air->setCurrentIndex(air->model()->index(row, 0));
                QTest::keyClick(air, Qt::Key_Return);
                return true;
            }
            return false;
        };
        contact->setCall("DL9QRZ");
        contact->type("RST_SENT", "33");
        slice->setLocked(true);
        QVERIFY(press("ZL1QRA"));
        QCOMPARE(slice->frequency(), 14.200e6);
        QCOMPARE(contact->call(), "DL9QRZ");
        QCOMPARE(contact->value("RST_SENT"), "33");
        QCOMPARE(text(*book, "onAirWords"), "Unlock the slice to tune.");
        slice->setLocked(false);
        QVERIFY(press("ZL1QRA"));
        QCOMPARE(slice->frequency(), 14.250e6);
        QCOMPARE(contact->call(), "ZL1QRA");
        QCOMPARE(contact->value("RST_SENT"), "59"); // Not what was typed for the other one.

        // A label on the panadapter does the same.
        SpectrumWidget* const pan = window->activeSpectrumWidget();
        QVERIFY(pan);
        SpectrumWidget::SpotMarker marker;
        marker.index = 2;
        marker.callsign = "JA1QRB";
        marker.freqMhz = 14.260;
        const auto toasts = [&window] {
            QStringList out;
            for (const auto* toast : window->findChildren<StatusToast*>()) { out << toast->message(); }
            return out;
        };
        slice->setLocked(true);
        pan->setSpotMarkers({marker});
        pan->clickSpotForTest(0);
        QCOMPARE(contact->call(), "ZL1QRA");
        QVERIFY(toasts().contains("Unlock the slice to tune."));
        slice->setLocked(false);
        pan->setMoxOverlay(true); // How it is drawn while keyed. Nothing is keyed here.
        pan->setSpotMarkers({marker});
        pan->clickSpotForTest(0);
        pan->setMoxOverlay(false);
        QCOMPARE(contact->call(), "ZL1QRA");
        QVERIFY(toasts().contains("Wait until the radio is receiving to tune."));
        pan->setSpotMarkers({marker});
        pan->clickSpotForTest(0);
        QCOMPARE(slice->frequency(), 14.260e6);
        QCOMPARE(contact->call(), "JA1QRB");
        QCOMPARE(contact->value("POTA_REF"), "US-9010");
    }

    // The station is heard on the receive slice, and that is where others find
    // it. In a split the transmitter is somewhere else.
    void aSpotIsWhereTheStationIsHeard()
    {
        const auto window = makeWindow();
        RadioModel* const model = window->radioModel();
        QTRY_VERIFY(model->activeSlice());
        SliceModel* const rx = model->activeSlice();
        rx->setFrequency(14.200e6);
        rx->setXitHz(500);
        rx->setXitEnabled(true);
        ContactInProgress* const contact = model->contactInProgress();
        contact->setCall("ZL1QRA");
        contact->readRadio();
        QCOMPARE(contact->radio().hz, 14200500); // What it is logged on.
        QVERIFY(QMetaObject::invokeMethod(window->findChild<QsoLogApplet*>(), "openSpot"));
        auto* const dialog = window->findChild<QDialog*>("sendSpot");
        QVERIFY(dialog);
        QCOMPARE(dialog->findChild<QLineEdit*>("spotMhz")->text(), "14.2000");
    }
};

QTEST_MAIN(TestLogbookOnAir)
#include "tst_logbook_on_air.moc"
