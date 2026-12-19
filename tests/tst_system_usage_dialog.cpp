// no-port-check: NereusSDR-original. The System usage window lists processes.
// Modification history (NereusSDR):
//   2026-11-29 - Written: the process table fills and includes this test
//                 process. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
#include <QtTest>
#include <QApplication>
#include <QTableWidget>

#include "gui/SystemUsageDialog.h"

using namespace NereusSDR;

class TstSystemUsageDialog : public QObject {
    Q_OBJECT

private slots:
    void listsThisProcessWithCpuAndGpuColumns()
    {
#ifdef Q_OS_WIN
        SystemUsageDialog dialog;
        dialog.resize(560, 440);
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        QCOMPARE(table->columnCount(), 4);
        QCOMPARE(table->horizontalHeaderItem(2)->text(), QStringLiteral("CPU %"));
        QCOMPARE(table->horizontalHeaderItem(3)->text(), QStringLiteral("GPU %"));

        const QString selfPid = QString::number(QCoreApplication::applicationPid());
        auto selfListed = [&]() {
            for (int row = 0; row < table->rowCount(); ++row) {
                if (table->item(row, 1) && table->item(row, 1)->text() == selfPid) {
                    return true;
                }
            }
            return false;
        };
        QTRY_VERIFY_WITH_TIMEOUT(selfListed(), 6000);
#else
        QSKIP("Windows GPU Engine counters");
#endif
    }
};

QTEST_MAIN(TstSystemUsageDialog)
#include "tst_system_usage_dialog.moc"
