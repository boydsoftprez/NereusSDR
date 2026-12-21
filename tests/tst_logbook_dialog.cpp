// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original exercise of the desktop logbook.
#include "core/AdifLog.h"
#include "gui/LogbookDialog.h"

#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;

class TestLogbookDialog : public QObject {
    Q_OBJECT
private slots:
    void importSearchAndExport()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString db = dir.filePath("log.sqlite");
        const QString file = dir.filePath("import.adi");
        const QString copy = dir.filePath("export.adi");
        QVector<LogEntry> contacts;
        for (int i = 0; i < 103; ++i) {
            LogEntry e;
            e.call = QStringLiteral("W%1ABC").arg(i);
            e.timeOn = QDateTime::fromSecsSinceEpoch(1797703200 + i * 600, QTimeZone::utc());
            e.freqMHz = 14.205;
            e.band = "20m";
            e.mode = "SSB";
            e.submode = "USB";
            e.rstSent = "59";
            e.rstRcvd = "57";
            e.name = QStringLiteral("Jürgen");
            e.gridSquare = "FN31";
            contacts.append(e);
        }
        QVERIFY(AdifLog::write(file, contacts));
        LogbookDialog dialog(nullptr, db);
        dialog.show();
        auto* table = dialog.findChild<QTableWidget*>();
        auto* search = dialog.findChild<QLineEdit*>();
        QVERIFY(table && search);
        QPushButton* next = nullptr;
        QPushButton* load = nullptr;
        for (QPushButton* button : dialog.findChildren<QPushButton*>()) {
            if (button->text() == "Next") { next = button; }
            if (button->text().startsWith("Import")) { load = button; }
        }
        QVERIFY(next && load);
        QCOMPARE(table->rowCount(), 0);
        dialog.importFile(file);
        QTRY_COMPARE(table->rowCount(), 100);
        QCOMPARE(table->item(0, 1)->text(), "W102ABC");
        QCOMPARE(table->item(0, 4)->text(), "USB");
        QVERIFY(next->isEnabled());
        next->click();
        QCOMPARE(table->rowCount(), 3);
        QVERIFY(!next->isEnabled());
        dialog.importFile(file);
        QTRY_VERIFY(load->isEnabled());
        QCOMPARE(table->rowCount(), 100);
        search->setText("w10");
        QCOMPARE(table->rowCount(), 4);
        const QString capture = qEnvironmentVariable("NEREUS_LOGBOOK_CAPTURE_DIR");
        if (!capture.isEmpty()) {
            QApplication::processEvents();
            QVERIFY(dialog.grab().save(capture + "/logbook.png"));
        }
        dialog.exportFile(copy);
        QTRY_VERIFY(load->isEnabled());
        QCOMPARE(AdifLog::read(copy).size(), 103);
        search->clear();
        QCOMPARE(table->rowCount(), 100);
    }
};

QTEST_MAIN(TestLogbookDialog)
#include "tst_logbook_dialog.moc"
