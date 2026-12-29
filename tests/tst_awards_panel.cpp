// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test of the logbook's Awards panel.
#include "core/LogbookStore.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/PanelArea.h"
#include "gui/logbook/panels/AwardsPanel.h"
#include "gui/logbook/panels/LogTablePanel.h"

#include <QAbstractButton>
#include <QComboBox>
#include <QLabel>
#include <QListView>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

using namespace NereusSDR;
using Test::FakeLogbookAccess;

namespace {

struct Desk {
    QTemporaryDir dir;
    FakeLogbookAccess log;

    Desk()
    {
        log.openLog(dir.filePath("log.sqlite"));
        log.worker->ask<bool>(&log, [](LogbookStore& store) {
            LogbookStore::ImportResult result;
            return store.importAdif(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/awards.adi"), result);
        }, {});
    }
};

LogFilter filterOf(QSignalSpy& spy) { return spy.takeLast().first().value<LogFilter>(); }

} // namespace

class TestAwardsPanel : public QObject {
    Q_OBJECT
private slots:
    void showsAnAwardAndWhatIsNeeded()
    {
        Desk desk;
        AwardsPanel panel(&desk.log);
        panel.resize(985, 700);
        panel.show();
        QTRY_VERIFY(panel.result().worked > 0);
        QCOMPARE(panel.result().award, Award::Dxcc);
        QCOMPARE(panel.shownEntries().size(), 340);
        QPushButton* const worked = panel.findChild<QPushButton*>("awardWorked");
        QCOMPARE(worked->text(), QString("%1 worked").arg(panel.result().worked));

        panel.findChild<QAbstractButton*>("award_states")->click();
        QTRY_COMPARE(panel.result().award, Award::States);
        QTRY_COMPARE(panel.shownEntries().size(), 50);
        panel.showFilter({"20m", {}});
        panel.findChild<QPushButton*>("awardNeeded")->click();
        QTRY_COMPARE(panel.result().rows.size(), 8);
        const QStringList missing = panel.shownEntries();
        QCOMPARE(missing.size(), 45); // Five are confirmed on 20 m.
        QVERIFY(!missing.contains("MA"));
        QVERIFY(missing.contains("MD")); // Confirmed on 40 m only.
        QVERIFY(missing.contains("ME")); // Never worked.
    }

    void saysWhatConfirms()
    {
        Desk desk;
        AwardsPanel panel(&desk.log);
        panel.resize(985, 700);
        panel.show();
        for (const Award award : kAwards) {
            panel.showAward(award);
            QTRY_COMPARE(panel.result().award, award);
            QTRY_VERIFY(panel.result().worked > 0);
            const QString note = panel.findChild<QLabel*>("awardNote")->text();
            QCOMPARE(note.contains("eQSL and QRZ do not"), award == Award::Dxcc || award == Award::States || award == Award::CqZones);
            QCOMPARE(note, award == Award::Continents ? "LoTW, paper cards and eQSL count here. QRZ does not."
                         : isConfirmedByQrz(award) ? "LoTW, paper cards, eQSL and QRZ count here." : note);
            QCOMPARE(panel.findChild<QLabel*>("awardNote")->text().contains("60m"), award == Award::Dxcc || award == Award::States);
        }
        // 60m by itself, for an award that does not take it.
        panel.showAward(Award::States);
        panel.showFilter({"60m", {}});
        panel.showOnlyNeeded(true);
        QTRY_VERIFY(!panel.result().bandCounts);
        QCOMPARE(panel.findChild<QLabel*>("awardMessage")->text(), QString("60m does not count for this award."));
        QVERIFY(panel.shownEntries().isEmpty());
    }

    void everyFigureOpensItsContacts()
    {
        Desk desk;
        AwardsPanel panel(&desk.log);
        panel.resize(985, 700);
        panel.show();
        QSignalSpy wanted(&panel, &LogbookPanel::contactsWanted);
        auto* const card = panel.findChild<QAbstractButton*>("award_parks");
        auto* const cardConfirmed = card->findChild<QPushButton*>("awardCardConfirmed");
        QTRY_VERIFY(cardConfirmed->isEnabled());
        cardConfirmed->click();
        LogFilter filter = filterOf(wanted);
        QCOMPARE(filter.award, QString("parks"));
        QCOMPARE(filter.confirmed, 1);
        QVERIFY(filter.awardEntries.isEmpty());

        QTRY_COMPARE(panel.result().award, Award::Parks);
        panel.openEntry("US-9902");
        filter = filterOf(wanted);
        QCOMPARE(filter.awardEntries, QStringList("US-9902"));

        auto* const line = panel.findChild<QWidget*>("awardBand_40m");
        line->findChild<QPushButton*>("awardBandWorked")->click();
        filter = filterOf(wanted);
        QCOMPARE(filter.bands, QStringList("40m"));
        QCOMPARE(filter.confirmed, -1);

        line->findChild<QPushButton*>("awardBandName")->click();
        QCOMPARE(panel.filter().band, QString("40m"));
        QTRY_COMPARE(panel.result().worked, 3);
        panel.findChild<QPushButton*>("awardConfirmed")->click();
        filter = filterOf(wanted);
        QCOMPARE(filter.bands, QStringList("40m"));
        QCOMPARE(filter.confirmed, 1);

        // A country with the keyboard, and one that was never worked.
        panel.showAward(Award::Dxcc);
        QTRY_COMPARE(panel.result().award, Award::Dxcc);
        auto* const wall = panel.findChild<QListView*>("awardWall");
        wall->setCurrentIndex(wall->model()->index(static_cast<int>(panel.shownEntries().indexOf("K")) + 1, 0)); // After the heading.
        QTest::keyClick(wall, Qt::Key_Return);
        QCOMPARE(filterOf(wanted).awardEntries, QStringList("K"));
        panel.openEntry("P5");
        QVERIFY(wanted.isEmpty());
        QVERIFY(panel.findChild<QLabel*>("awardMessage")->text().contains("not worked on 40m"));
        panel.openEntry("=OC"); // The heading of a continent.
        QCOMPARE(filterOf(wanted).awardEntries, QStringList("ZL"));
    }

    void aLateAnswerIsDropped()
    {
        Desk desk;
        AwardsPanel panel(&desk.log);
        panel.resize(985, 700);
        panel.show();
        QTRY_VERIFY(panel.result().worked > 0);
        panel.showAward(Award::Wpx);
        panel.showAward(Award::States);
        panel.showFilter({"40m", {}});
        panel.showFilter({"20m", {}});
        // Everything asked above is answered before this.
        bool answered = false;
        desk.log.worker->ask<bool>(&panel, [](LogbookStore&) { return true; }, [&](bool) {
            answered = true;
        });
        while (!answered) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            QVERIFY(panel.result().award != Award::Wpx);
            QVERIFY(panel.result().award != Award::States || panel.result().worked == 8);
        }
        QCOMPARE(panel.result().award, Award::States);
        QCOMPARE(panel.result().worked, 8);
    }

    void followsTheLog()
    {
        Desk desk;
        AwardsPanel panel(&desk.log);
        panel.resize(985, 700);
        panel.showAward(Award::States);
        panel.show();
        QTRY_COMPARE(panel.result().worked, 18); // Maine is not deleted here.
        ChangeSet set;
        set.changes.append({QUuid::createUuid(), LogAction::Add, 0,
                            {{"CALL", "W7QUA"}, {"QSO_DATE", "20260501"}, {"TIME_ON", "120000"}, {"BAND", "20m"}, {"MODE", "CW"}, {"STATE", "UT"}}});
        desk.log.apply(set, {});
        QTRY_COMPARE(panel.result().worked, 19);
        QTRY_COMPARE(panel.findChild<QAbstractButton*>("award_states")->findChild<QPushButton*>("awardCardWorked")->text(), QString("19"));
    }

    void saysWhenThereIsNoLogAndNothingWorked()
    {
        FakeLogbookAccess none;
        AwardsPanel panel(&none);
        panel.show();
        QLabel* const words = panel.findChild<QLabel*>("awardMessage");
        QVERIFY(words->isVisibleTo(&panel));
        QVERIFY(words->text().contains("no logbook"));

        QTemporaryDir dir;
        FakeLogbookAccess empty;
        empty.openLog(dir.filePath("log.sqlite"));
        AwardsPanel other(&empty);
        other.show();
        other.showAward(Award::Parks);
        QTRY_COMPARE(other.findChild<QLabel*>("awardMessage")->text(), QString("Nothing worked so far."));
    }

    // No bar that has nothing to scroll, and no strip that is left over.
    void fillsItsWidth()
    {
        Desk desk;
        AwardsPanel panel(&desk.log);
        panel.show();
        QTRY_VERIFY(panel.result().worked > 0);
        panel.resize(985, 700);
        QTest::qWait(20);
        for (const Award award : kAwards) {
            auto* const card = panel.findChild<QAbstractButton*>(QStringLiteral("award_") + awardId(award));
            QVERIFY2(card->height() > 60 && card->height() < 140, qPrintable(awardId(award)));
        }
        auto* const wall = panel.findChild<QListView*>("awardWall");
        for (const Award award : kAwards) {
            panel.showAward(award);
            QTRY_COMPARE(panel.result().award, award);
            for (const QSize size : {panel.usableMinimum(), QSize(665, 390), QSize(985, 700), QSize(1496, 740)}) {
                panel.resize(size);
                QTest::qWait(20);
                QCOMPARE(panel.size(), size);
                QVERIFY(panel.minimumSizeHint().width() <= size.width());
                const QScrollBar* const bar = wall->verticalScrollBar();
                QCOMPARE(bar->isVisible(), bar->maximum() > 0);
                // Boxes in the first full row end where the wall does.
                int right = 0;
                bool whole = false;
                const QModelIndex first = wall->model()->index(award == Award::Dxcc ? 1 : 0, 0);
                for (int i = first.row(); i < wall->model()->rowCount(); ++i) {
                    const QRect box = wall->visualRect(wall->model()->index(i, 0));
                    whole = box.top() > wall->visualRect(first).top();
                    if (whole) { break; }
                    right = std::max(right, box.right());
                }
                if (whole) { QVERIFY2(wall->viewport()->width() - right <= 24, qPrintable(QString("%1 %2").arg(awardId(award)).arg(right))); }
            }
        }
    }

    void opensTheLogPanel()
    {
        Desk desk;
        LogbookWindow window(&desk.log, {});
        window.panels()->addKind("awards", LogbookLayouts::panelTitle("awards"), [&desk](QWidget* parent) { return new AwardsPanel(&desk.log, parent); });
        window.panels()->addKind("log", LogbookLayouts::panelTitle("log"), [&desk](QWidget* parent) { return new LogTablePanel(&desk.log, parent); });
        window.resize(1512, 869);
        window.showLayout("Awards");
        window.show();
        auto* const panel = dynamic_cast<AwardsPanel*>(window.panels()->panel("awards"));
        QVERIFY(panel);
        // The counters at the top and the cards say the same.
        const auto same = [&window, panel](const char* counter, const char* card) {
            const QString words = panel->findChild<QAbstractButton*>(card)->findChild<QPushButton*>("awardCardConfirmed")->text();
            return words == window.findChild<QLabel*>(counter)->text() + " confirmed";
        };
        QTRY_VERIFY(same("logbookDxcc", "award_dxcc"));
        QTRY_VERIFY(same("logbookStates", "award_states"));
        QTRY_VERIFY(same("logbookZones", "award_cqZones"));
        panel->showAward(Award::Wpx);
        QTRY_COMPARE(panel->result().award, Award::Wpx);
        panel->openEntry("W1");
        auto* const table = dynamic_cast<LogTablePanel*>(window.panels()->panel("log"));
        QVERIFY(table);
        QTRY_COMPARE(table->shownCount(), 3);
        QVERIFY(table->isVisible());
        const QList<QPushButton*> crumbs = table->findChildren<QPushButton*>("logCrumb");
        QVERIFY(std::any_of(crumbs.cbegin(), crumbs.cend(), [](const QPushButton* one) { return one->text().startsWith("Prefixes (WPX): W1"); }));
    }
};

QTEST_MAIN(TestAwardsPanel)
#include "tst_awards_panel.moc"
