// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sidebar and SQLite integration tests.
#include "gui/applets/QsoLogApplet.h"
#include "gui/applets/AppletPanelWidget.h"
#include "gui/LogbookDialog.h"
#include "gui/StyleConstants.h"
#include "gui/SpotHubDialog.h"
#include "gui/styles/AppTheme.h"
#include <QStyleFactory>
#include "core/DxccColorProvider.h"
#include "core/AdifLog.h"
#include "models/RadioModel.h"
#include "models/SpotTableModel.h"
#include <QTabWidget>
#include "gui/setup/WavelogPage.h"
#include "core/wavelog/WavelogUploads.h"
#include "core/AppSettings.h"
#include <QCheckBox>
#include <QComboBox>
#include <QTcpServer>
#include <QTcpSocket>

#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;

class TestQsoLogApplet : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        qApp->setStyle(QStyleFactory::create("Fusion"));
        applyDarkPalette(*qApp);
        applyAppBaselineQss(*qApp);
        if (WorkspacePreview::enabled()) { applyWorkspacePalette(*qApp); }
    }

    void splitContact()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("test.sqlite");
        std::optional<WavelogRadio> radio;
        AppletPanelWidget panel;
        auto* applet = new QsoLogApplet(nullptr, [&] { return radio; }, path, &panel);
        panel.addApplet(applet);
        panel.clearHeaderWidget();
        panel.resize(Style::kAppletPanelW, 360);
        applet->startHistory(nullptr);
        panel.show();
        LogbookDialog log(nullptr, path);
        connect(applet, &QsoLogApplet::contactSaved, &log, &LogbookDialog::reload);
        auto field = [applet](const QString& id) { return applet->findChild<QLineEdit*>(id); };
        auto* save = applet->findChild<QPushButton*>("save");
        QVERIFY(save);
        field("call")->setText("K1ABC");
        auto* history = applet->findChild<QLabel*>("workedHistory");
        QTRY_VERIFY(history->text().contains("No prior QSO"));
        QVERIFY(!save->isEnabled());
        radio = WavelogRadio{{14205000, "USB", 'B'}, WavelogSlice{14200000, "CWU", 'A'}};
        applet->syncFromModel();
        field("grid")->setText("FN42");
        field("received")->setText("57");
        field("name")->setText("Sam");
        field("comment")->setText("Up 5 kHz");
        QVERIFY(save->isEnabled());
        QCoreApplication::processEvents();
        const QString capture = qEnvironmentVariable("NEREUS_LOGBOOK_CAPTURE_DIR");
        if (!capture.isEmpty()) { QVERIFY(panel.grab().save(capture + "/qso.png")); }
        field("call")->setText(" k1abc ");
        radio->tx.hz = 14206000;
        save->click();
        QCOMPARE(log.findChild<QTableWidget*>()->rowCount(), 1);
        QVERIFY(field("grid")->text().isEmpty());
        QVERIFY(field("name")->text().isEmpty());
        QVERIFY(field("comment")->text().isEmpty());
        QVERIFY(field("call")->text().isEmpty());
        QCOMPARE(field("received")->text(), "57");
        QVERIFY(!save->isEnabled());
        LogbookStore db;
        QVERIFY(db.open(path));
        QVector<LogbookStore::Contact> rows;
        int total = 0;
        QVERIFY(db.page({}, 0, 5, rows, total));
        QCOMPARE(total, 1);
        const LogEntry e = rows.first().entry;
        QCOMPARE(e.call, "K1ABC");
        QCOMPARE(e.freqMHz, 14.206);
        QCOMPARE(e.band, "20m");
        QCOMPARE(e.mode, "SSB");
        QCOMPARE(e.submode, "USB");
        QCOMPARE(e.gridSquare, "FN42");
        QCOMPARE(e.rstRcvd, "57");
        QVERIFY(qAbs(e.timeOn.secsTo(QDateTime::currentDateTimeUtc())) < 10);
        QCOMPARE(db.saveContact(e), LogbookStore::SaveResult::Identical);
        field("call")->setText("K1ABC");
        QTRY_VERIFY(history->text().contains("Worked once"));
        QVERIFY(history->text().contains("20m SSB"));
        field("comment")->setText("Second exchange");
        QTimer::singleShot(0, applet, [applet] {
            auto* prompt = applet->findChild<QMessageBox*>();
            QVERIFY(prompt);
            prompt->done(QMessageBox::No);
        });
        save->click();
        QCOMPARE(field("comment")->text(), "Second exchange");
        QCOMPARE(log.findChild<QTableWidget*>()->rowCount(), 1);
        LogEntry similar = e;
        similar.timeOn = e.timeOn.addSecs(120);
        QCOMPARE(db.saveContact(similar), LogbookStore::SaveResult::Similar);
        QVERIFY(db.page({}, 0, 5, rows, total));
        QCOMPARE(total, 1);
        QCOMPARE(db.saveContact(similar, true), LogbookStore::SaveResult::Saved);
        radio->tx.mode = "CWL";
        field("call")->setText("W1AW");
        save->click();
        QVERIFY(db.page("W1AW", 0, 5, rows, total));
        QCOMPARE(total, 1);
        QCOMPARE(rows.first().entry.mode, "CW");
    }

    void workedHistoryAndColors()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        auto& settings = AppSettings::instance();
        settings.remove(DxccColorProvider::kLocalColorsKey);
        const auto cleanup = qScopeGuard([&] { settings.remove(DxccColorProvider::kLocalColorsKey); });
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("contacts.sqlite");
        LogEntry e;
        e.call = "K1ABC";
        e.band = "40M";
        e.mode = "CW";
        e.freqMHz = 7.025;
        e.timeOn = QDateTime::fromString("2026-12-12T21:14:00Z", Qt::ISODate);
        LogEntry earlier = e;
        earlier.timeOn = e.timeOn.addDays(-3);
        LogEntry portable = earlier;
        portable.call = "K1ABC/P";
        LogbookStore store;
        QVERIFY(store.open(path));
        LogbookStore::ImportResult result;
        QVERIFY(store.importContacts({e, earlier, portable}, result));
        RadioModel model;
        auto* dxcc = model.dxccColorProvider();
        auto* spots = model.spotTableModel();
        QVERIFY(dxcc && spots);
        AppletPanelWidget panel;
        auto* applet = new QsoLogApplet(nullptr, [] {
            return WavelogRadio{{14205000, "USB", 'B'}, WavelogSlice{14200000, "USB", 'A'}};
        }, path, &panel);
        panel.addApplet(applet);
        panel.clearHeaderWidget();
        panel.resize(Style::kAppletPanelW, 355);
        panel.show();
        applet->startHistory(dxcc);
        auto* call = applet->findChild<QLineEdit*>("call");
        auto* history = applet->findChild<QLabel*>("workedHistory");
        call->setText(" k1abc ");
        QTRY_VERIFY(history->text().contains("Worked 2 times"));
        QVERIFY(history->text().contains("21:14 UTC"));
        QVERIFY(history->text().contains("40m CW"));
        call->setText("K1ABC/P");
        QVERIFY(history->text().contains("Worked once"));
        call->setText("K1XYZ");
        QVERIFY(history->text().contains("No prior QSO"));
        call->setText("K1ABC");
        QVERIFY(!dxcc->isEnabled());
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
        const QString capture = qEnvironmentVariable("NEREUS_LOGBOOK_CAPTURE_DIR");
        if (!capture.isEmpty()) {
            auto* tabs = hub.findChild<QTabWidget*>();
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->tabText(i) == "Display") { tabs->setCurrentIndex(i); }
            }
            hub.show();
            QCoreApplication::processEvents();
            QVERIFY(panel.grab().save(capture + "/worked-qso.png"));
            QVERIFY(hub.grab().save(capture + "/worked-hub.png"));
        }
        e.timeOn = e.timeOn.addDays(2);
        e.freqMHz = 14.205;
        e.band = "20m";
        e.mode = "SSB";
        const QString file = dir.filePath("extra.adi");
        QVERIFY(AdifLog::write(file, {e}));
        {
            LogbookDialog dialog(nullptr, path);
            dialog.setHistoryTarget(applet);
            dialog.importFile(file);
        }
        QTRY_VERIFY(history->text().contains("Worked 3 times"));
        QCOMPARE(color(), original);
        QVERIFY(!dxcc->colorForSpot("K1XYZ", 14.205, "USB").isValid());
        QCOMPARE(dxcc->qsoCount(), 4);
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
                    socket->write("HTTP/1.1 201 Created\r\nConnection: close\r\n\r\n"
                                  R"({"status":"created","adif_count":1,"adif_errors":0})");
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
        QsoLogApplet applet(nullptr, reader);
        applet.setUploads(sync.uploads());
        applet.findChild<QLineEdit*>("call")->setText("W1AW/" + QUuid::createUuid().toString(QUuid::Id128).left(8));
        applet.findChild<QLineEdit*>("comment")->setText(QUuid::createUuid().toString());
        applet.findChild<QPushButton*>("save")->click();
        QTRY_VERIFY(applet.findChild<QLabel*>("status")->text().contains("in Wavelog"));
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
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        const QString name = QUuid::createUuid().toString();
        {
            QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", name);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery query(db);
            QVERIFY(query.exec("CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                               "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)"));
            QVERIFY(query.exec("PRAGMA user_version=1"));
        }
        QSqlDatabase::removeDatabase(name);
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.seek(36)); // The header's count of free pages, of which there are none.
        QCOMPARE(file.write(QByteArray::fromHex("00000009")), 4);
        file.close();
        const std::optional<WavelogRadio> radio = WavelogRadio{{14205000, "USB", 'B'}, {}};
        QsoLogApplet applet(nullptr, [&] { return radio; }, path);
        applet.syncFromModel();
        auto* call = applet.findChild<QLineEdit*>("call");
        auto* comment = applet.findChild<QLineEdit*>("comment");
        call->setText("K1QRA");
        comment->setText("Keep me");
        applet.findChild<QPushButton*>("save")->click();
        QCOMPARE(call->text(), "K1QRA");
        QCOMPARE(comment->text(), "Keep me");
        QVERIFY(applet.findChild<QLabel*>("status")->text().contains("damaged"));
    }

    void failedSaveKeepsDraft()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QsoLogApplet applet(nullptr, [] {
            return WavelogRadio{{7100000, "LSB", 'A'}, std::nullopt};
        }, directory.path()); // SQLite cannot open a directory as a database.
        auto* call = applet.findChild<QLineEdit*>("call");
        call->setText("W1AW");
        applet.findChild<QPushButton*>("save")->click();
        QCOMPARE(call->text(), "W1AW");
    }
};

QTEST_MAIN(TestQsoLogApplet)
#include "tst_qso_log_applet.moc"
