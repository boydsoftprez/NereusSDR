// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sidebar and SQLite integration tests.
#include "gui/applets/QsoLogApplet.h"
#include "gui/applets/AppletPanelWidget.h"
#include "gui/StyleConstants.h"
#include "gui/SpotHubDialog.h"
#include "gui/styles/AppTheme.h"
#include <QStyleFactory>
#include "core/DxccColorProvider.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"
#include "fakes/FakeLogbookAccess.h"
#include "models/RadioModel.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LocalLogbookAccess.h"
#include "models/SpotTableModel.h"
#include <QTabWidget>
#include "gui/setup/WavelogPage.h"
#include "core/AppSettings.h"
#include <QCheckBox>
#include <QComboBox>
#include <QTcpServer>
#include <QTcpSocket>

#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;

class TestQsoLogApplet : public QObject {
    Q_OBJECT
private:
    struct Desk {
        QTemporaryDir dir;
        Test::FakeLogbookAccess log;
        ContactInProgress contact;
        Desk()
        {
            log.openLog(dir.filePath("log.sqlite"));
            log.answer = {{"ok", false}, {"reason", "QRZ is not set up."}};
            contact.setLogbook(&log);
        }
        void add(const QString& call, const QString& date, const QString& band, const QString& mode)
        {
            ChangeSet set;
            set.changes = {{QUuid::createUuid(), LogAction::Add, 0,
                            {{"CALL", call}, {"QSO_DATE", date}, {"TIME_ON", "211400"}, {"BAND", band}, {"MODE", mode}}}};
            log.apply(set, {});
        }
        QVector<LogContact> rows()
        {
            QVector<LogContact> out;
            bool done = false;
            log.worker->ask<QVector<LogContact>>(&log, [](LogbookStore& store) { return store.page({}, {}, 0, -1).rows; },
                                                 [&](const QVector<LogContact>& rows) {
                out = rows;
                done = true;
            });
            [&done] { QTRY_VERIFY(done); }();
            return out;
        }
    };

private slots:
    void initTestCase()
    {
        qApp->setStyle(QStyleFactory::create("Fusion"));
        applyDarkPalette(*qApp);
        applyAppBaselineQss(*qApp);
        if (WorkspacePreview::enabled()) { applyWorkspacePalette(*qApp); }
    }

    void entersAContact()
    {
        Desk desk;
        std::optional<WavelogRadio> radio;
        desk.contact.setRadioReader([&] { return RadioNow::from(radio); });
        AppletPanelWidget panel;
        auto* applet = new QsoLogApplet(nullptr, &desk.contact, &panel);
        panel.addApplet(applet);
        panel.clearHeaderWidget();
        panel.resize(Style::kAppletPanelW, 520);
        applet->startHistory(nullptr);
        panel.show();
        const auto field = [applet](const QString& id) { return applet->findChild<QLineEdit*>(id); };
        const auto words = [applet](const QString& id) { return applet->findChild<QLabel*>(id)->text(); };
        auto* save = applet->findChild<QPushButton*>("save");
        QCOMPARE(words("tx"), "TX unavailable");
        QTest::keyClicks(field("call"), "k1abc");
        QCOMPARE(desk.contact.call(), "K1ABC");
        QVERIFY(!save->isEnabled());
        QCOMPARE(words("status"), "Choose a band and mode.");
        QVERIFY(applet->findChild<QComboBox*>("bandPicker")->isVisible());
        radio = WavelogRadio{{14205000, "USB", 'B'}, WavelogSlice{14200000, "CWU", 'A'}};
        applet->syncFromModel();
        QCOMPARE(words("tx"), "TX B 14.205.000 20m USB");
        QVERIFY(!applet->findChild<QComboBox*>("bandPicker")->isVisible());
        QCOMPARE(field("sent")->text(), "59");
        QTRY_COMPARE(words("status"), "Your first contact with United States.");
        QTest::keyClicks(field("grid"), "FN42");
        field("received")->selectAll();
        QTest::keyClicks(field("received"), "57");
        QTest::keyClicks(field("name"), "Sam");
        QTest::keyClicks(field("comment"), "Up 5 kHz");
        QVERIFY(save->isEnabled());
        radio->tx.hz = 14206000;
        QTest::keyClick(field("comment"), Qt::Key_Return);
        radio->tx.hz = 7100000;
        QTRY_VERIFY(field("call")->text().isEmpty());
        for (const char* id : {"grid", "name", "comment"}) { QVERIFY(field(id)->text().isEmpty()); }
        QCOMPARE(field("received")->text(), "59");
        QCOMPARE(words("status"), "Saved K1ABC on 20m");
        QVERIFY(!save->isEnabled());
        QCOMPARE(desk.log.wakes, 0);
        QTRY_COMPARE(words("last_0_0"), "K1ABC");
        const QVector<LogContact> rows = desk.rows();
        QCOMPARE(rows.size(), 1);
        const LogEntry e = rows.first().entry;
        QCOMPARE(e.freqMHz, 14.206);
        QCOMPARE(e.band, "20m");
        QCOMPARE(e.mode, "SSB");
        QCOMPARE(e.submode, "USB");
        QCOMPARE(e.gridSquare, "FN42");
        QCOMPARE(e.rstRcvd, "57");
        QCOMPARE(e.comment, "Up 5 kHz");
        // Again: a dupe on that band, which is shown and does not stop it.
        radio->tx = {14206000, "USB", 'B'};
        applet->syncFromModel();
        QTest::keyClicks(field("call"), "K1ABC");
        QTRY_VERIFY(applet->findChild<QWidget*>("lampDupe")->property("lit").toBool());
        QTRY_COMPARE(field("name")->text(), "Sam");
        QCOMPARE(words("nameOrigin"), "LOG");
        QVERIFY(save->isEnabled());
        QTest::keyClick(field("call"), Qt::Key_Escape);
        QVERIFY(desk.contact.call().isEmpty() && field("name")->text().isEmpty());
        QCOMPARE(desk.rows().size(), 1);
    }

    void colorsSpotsFromTheLog()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        auto& settings = AppSettings::instance();
        settings.remove(DxccColorProvider::kLocalColorsKey);
        const auto cleanup = qScopeGuard([&] { settings.remove(DxccColorProvider::kLocalColorsKey); });
        Desk desk;
        desk.add("K1ABC", "20261212", "40m", "CW");
        // More than one batch.
        for (int i = 0; i < 70; ++i) { desk.add(QStringLiteral("K1A%1").arg(i), "20261209", "40m", "CW"); }
        RadioModel model;
        auto* dxcc = model.dxccColorProvider();
        auto* spots = model.spotTableModel();
        QVERIFY(dxcc && spots);
        QsoLogApplet applet(nullptr, &desk.contact);
        applet.startHistory(dxcc);
        QTRY_COMPARE(dxcc->qsoCount(), 71);
        QVERIFY(dxcc->isEnabled()); // Once there are contacts, until it is turned off.
        settings.setValue(DxccColorProvider::kLocalColorsKey, "False");
        dxcc->setEnabled(false);
        QCOMPARE(dxcc->statusForSpot("K1XYZ", 7.025, "CW"), DxccStatus::Worked);
        QCOMPARE(dxcc->statusForSpot("K1XYZ", 7.195, "USB"), DxccStatus::NewMode);
        QCOMPARE(dxcc->statusForSpot("K1XYZ", 14.205, "USB"), DxccStatus::NewBand);
        QCOMPARE(dxcc->statusForSpot("JA1ABC", 14.205, "USB"), DxccStatus::NewDxcc);
        SpotHubDialog hub(model.dxCluster(), model.rbn(), model.wsjtx(), model.spotCollector(),
            model.pota(), model.freeDvReporter(), model.pskReporter(), model.spotModel(), spots, dxcc);
        auto* toggle = hub.findChild<QCheckBox*>("localDxccColors");
        QVERIFY(toggle && !toggle->isChecked());
        DxSpot spot;
        spot.dxCall = "K1XYZ";
        spot.freqMhz = 14.205;
        spot.comment = "SSB";
        spots->addSpot(spot);
        const auto color = [spots] {
            return spots->index(0, SpotTableModel::ColDxCall).data(Qt::ForegroundRole).value<QColor>();
        };
        const QColor original = color();
        toggle->click();
        QCOMPARE(color(), dxcc->colorNewBand);
        desk.add("K1ABC", "20261214", "20m", "SSB");
        QTRY_COMPARE(dxcc->qsoCount(), 72);
        QCOMPARE(color(), original);
        toggle->click();
        QVERIFY(!dxcc->isEnabled());
    }

    void disconnectedCoreControls()
    {
        WavelogSync sync([] { return std::optional<WavelogRadio>(); });
        sync.setRemoteClient(true);
        WavelogPage page(&sync);
        auto* save = page.findChild<QPushButton*>("wavelogSaveToCore");
        auto* toggle = page.findChild<QCheckBox*>("wavelogAutoUpload");
        QVERIFY(save && !save->isEnabled());
        QVERIFY(toggle && !toggle->isEnabled() && !toggle->isHidden());
        QVERIFY(!sync.uploads()->enabled());
    }

    void uploadControls()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        int uploads = 0;
        connect(&server, &QTcpServer::newConnection, &server, [&] {
            QTcpSocket* socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, socket, [&, socket, data = QByteArray()]() mutable {
                data += socket->readAll();
                if (!data.contains("\r\n\r\n")) { return; }
                if (data.startsWith("GET /index.php/api/station_info/test-key ")) {
                    socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n"
                                  R"([{"station_id":1,"station_profile_name":"Home","station_callsign":"KG4VCF"}])");
                } else {
                    QVERIFY(data.startsWith("POST /index.php/api/qso "));
                    if (!data.contains("<EOR>")) { return; }
                    QVERIFY(data.contains("W1AW"));
                    ++uploads;
                    socket->write("HTTP/1.1 201 Created\r\nConnection: close\r\n\r\n{\"status\":\"created\",\"adif_count\":1,\"adif_errors\":0}");
                }
                socket->disconnectFromHost();
            });
        });
        auto& settings = AppSettings::instance();
        const auto cleanup = qScopeGuard([&] {
            for (const char* key : {"Server", "RadioName", "StationId", "StationLabel", "UploadServer", "Uploads"}) {
                settings.remove(QStringLiteral("Wavelog/") + key);
            }
        });
        const auto reader = [] { return WavelogRadio{{14205000, "USB", 'B'}, std::nullopt}; };
        WavelogSync sync(reader);
        WavelogPage page(&sync);
        page.resize(570, 740);
        page.show();
        auto* automatic = page.findChild<QCheckBox*>("wavelogAutoUpload");
        auto* station = page.findChild<QComboBox*>("wavelogStation");
        QVERIFY(automatic && station);
        QVERIFY(!automatic->isEnabled() && !automatic->isChecked());
        page.findChild<QLineEdit*>("wavelogServer")->setText(
            QString("http://127.0.0.1:%1").arg(server.serverPort()));
        page.findChild<QLineEdit*>("wavelogKey")->setText("test-key");
        for (auto* button : page.findChildren<QPushButton*>()) {
            if (button->text() == "Load stations") { button->click(); }
        }
        QTRY_COMPARE(station->count(), 2);
        QVERIFY(!automatic->isEnabled());
        station->setCurrentIndex(1);
        QVERIFY(automatic->isEnabled());
        automatic->click();
        QVERIFY(sync.uploads()->enabled());
        QVERIFY(!sync.enabled());
        QTRY_VERIFY(sync.uploads()->status().contains("Up to date"));
        const QString capture = qEnvironmentVariable("NEREUS_LOGBOOK_CAPTURE_DIR");
        if (!capture.isEmpty()) { QVERIFY(page.grab().save(capture + "/uploads.png")); }
        QTemporaryDir folder;
        LogbookService service({folder.filePath("log.sqlite"), folder.filePath("backups"), folder.path()},
                               [] { return QDateTime::currentDateTime(); });
        LocalLogbookAccess log([&sync] { return sync.uploads(); });
        log.setService(&service);
        sync.uploads()->setLogbook(&service);
        ContactInProgress contact;
        contact.setLogbook(&log);
        contact.setRadioReader([&] { return RadioNow::from(reader()); });
        QsoLogApplet applet(nullptr, &contact);
        applet.setUploads(sync.uploads());
        contact.setCall("W1AW");
        applet.findChild<QPushButton*>("save")->click();
        QTRY_COMPARE(applet.findChild<QLabel*>("status")->text(), "Saved W1AW on 20m, and in Wavelog.");
        QCOMPARE(uploads, 1);
        WavelogSync restored(reader);
        restored.configure(sync.server(), "Nereus", "test-key", false);
        restored.uploads()->restore();
        QVERIFY(restored.uploads()->enabled());
        QCOMPARE(restored.uploads()->station(), 1);
        restored.configure("https://other.example.org", "Other", "test-key", false);
        QVERIFY(!restored.uploads()->enabled());
        automatic->click();
        QVERIFY(!sync.uploads()->enabled());
    }

    void damagedLogKeepsTheForm()
    {
        Desk desk;
        desk.log.setDocument({{"problem", "The logbook is damaged."}});
        desk.log.worker.reset();
        desk.log.openLog(desk.dir.path()); // SQLite cannot open a folder as a log.
        desk.contact.setRadio(RadioNow::from(WavelogRadio{{14205000, "USB", 'B'}, {}}));
        QsoLogApplet applet(nullptr, &desk.contact);
        applet.show();
        // Before the operator types anything.
        QCOMPARE(applet.findChild<QLabel*>("logNotice")->text(), "The logbook is damaged.");
        QVERIFY(applet.findChild<QLabel*>("logNotice")->isVisible());
        QSignalSpy failed(&desk.contact, &ContactInProgress::notLogged);
        desk.contact.setCall("K1QRA");
        desk.contact.type("COMMENT", "Keep me");
        applet.findChild<QPushButton*>("save")->click();
        QTRY_COMPARE(failed.size(), 1);
        QCOMPARE(applet.findChild<QLineEdit*>("call")->text(), "K1QRA");
        QCOMPARE(applet.findChild<QLineEdit*>("comment")->text(), "Keep me");
        QCOMPARE(applet.findChild<QLabel*>("status")->text(), failed.first().first().toString());
    }
};

QTEST_MAIN(TestQsoLogApplet)
#include "tst_qso_log_applet.moc"
