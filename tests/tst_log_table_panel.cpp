// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Log panel tests.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookService.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/ContactActions.h"
#include "gui/logbook/LogDateBar.h"
#include "gui/logbook/LogMenus.h"
#include "gui/logbook/LogTableModel.h"
#include "gui/logbook/LogbookLayouts.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/PanelArea.h"
#include "gui/logbook/panels/ContactEditor.h"
#include "gui/logbook/panels/ImportPreview.h"
#include "gui/logbook/panels/LogTablePanel.h"
#include "models/logbook/LocalLogbookAccess.h"

#include <QAbstractButton>
#include <QComboBox>
#include <QFile>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QSemaphore>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

#include <memory>

using namespace NereusSDR;
using Test::FakeLogbookAccess;

namespace {

const QDateTime kNow(QDate(2026, 12, 20), QTime(12, 0), QTimeZone::utc());

// Contact i was made i minutes before noon on 1 December 2026, on 20 m or, every
// fourth one, 40 m, with a name and a comment of its own.
QMap<QString, QString> contact(int i)
{
    const QDateTime at = QDateTime(QDate(2026, 12, 1), QTime(12, 0), QTimeZone::utc()).addSecs(-60LL * i);
    const bool forty = i % 4 == 0;
    return {{"CALL", QStringLiteral("W%1QR%2").arg(i % 10).arg(QChar(u'A' + i / 10 % 26))},
            {"QSO_DATE", at.toString("yyyyMMdd")}, {"TIME_ON", at.toString("HHmmss")},
            {"FREQ", forty ? "7.030000" : "14.030000"}, {"BAND", forty ? "40m" : "20m"}, {"MODE", "CW"},
            {"NAME", QStringLiteral("Name %1").arg(i)}, {"COMMENT", QStringLiteral("Comment %1").arg(i)}};
}

template <typename R>
R inLog(LogbookWorker* log, std::function<R(LogbookStore&)> work)
{
    std::optional<R> out;
    QObject context;
    log->ask<R>(&context, std::move(work), [&out](const R& answer) { out = answer; });
    return QTest::qWaitFor([&out] { return out.has_value(); }, 10000) ? *out : R{};
}

bool fill(LogbookWorker* log, int count)
{
    return inLog<bool>(log, [count](LogbookStore& store) {
        for (int at = 0; at < count; at += LogbookStore::kBatch) {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            for (int i = at; i < std::min(count, at + LogbookStore::kBatch); ++i) {
                set.changes.append({QUuid::createUuid(), LogAction::Add, 0, contact(i)});
            }
            if (store.apply(set).status != ApplyResult::Status::Applied) { return false; }
        }
        return true;
    });
}

QVector<LogContact> rows(LogbookWorker* log, const LogFilter& filter = {})
{
    return inLog<QVector<LogContact>>(log, [filter](LogbookStore& store) { return store.page(filter, {}, 0, -1).rows; });
}

// The question that comes before many contacts are deleted.
QMessageBox* deleteQuestion(const QWidget& panel) { return panel.findChild<QMessageBox*>("deleteQuestion"); }

template <typename T>
T* child(const QObject& in, const QString& name) { return in.findChild<T*>(name); }

QString message(const LogTablePanel& panel)
{
    const QLabel* const words = child<QLabel>(panel, "logMessageWords");
    return words->isVisibleTo(&panel) ? words->text() : QString();
}

void type(ContactEditor& editor, const QString& field, const QString& text)
{
    auto* edit = qobject_cast<QLineEdit*>(editor.field(field));
    edit->setFocus();
    edit->selectAll();
    if (text.isEmpty()) {
        QTest::keyClick(edit, Qt::Key_Delete);
    } else {
        QTest::keyClicks(edit, text);
    }
}

void choose(ContactEditor& editor, const QString& field, const QString& value)
{
    auto* list = qobject_cast<QComboBox*>(editor.field(field));
    list->setCurrentIndex(list->findData(value));
    emit list->activated(list->currentIndex());
}

} // namespace

class TestLogTablePanel : public QObject {
    Q_OBJECT

    std::unique_ptr<LogTablePanel> open(LogbookAccess& log, QSize size = {900, 420})
    {
        auto panel = std::make_unique<LogTablePanel>(&log, nullptr, [] { return kNow; });
        panel->resize(size);
        panel->show();
        settled(*panel);
        return panel;
    }
    static bool settled(LogTablePanel& panel)
    {
        return QTest::qWaitFor([&panel] {
            const QAbstractButton* const chip = panel.findChild<QAbstractButton*>("logChip_confirmed");
            return panel.model()->isCurrent() && (panel.shownCount() == 0 || panel.model()->contactAt(0)) && chip->isEnabled();
        }, 10000);
    }

private slots:
    void init() { AppSettings::instance().clear(); }

    void onlyPagesOnScreenAreRead()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 1500));
        const auto panel = open(log);
        auto* const table = child<QTableView>(*panel, "logTable");
        QCOMPARE(panel->shownCount(), 1500);
        QCOMPARE(panel->model()->pagesForTest(), 1);
        QVERIFY(!panel->model()->contactAt(1400));
        // The table lays its rows out a moment after it has them. Before that
        // it cannot scroll there, and would stay at the top.
        QTRY_VERIFY(table->verticalScrollBar()->maximum() >= 1400);
        table->verticalScrollBar()->setValue(1400);
        QTRY_VERIFY(panel->model()->contactAt(1400));
        QCOMPARE(panel->model()->contactAt(1400)->entry.name, "Name 1400");
        for (int at = 0; at < 1500; at += 100) {
            table->verticalScrollBar()->setValue(at);
            QTRY_VERIFY(panel->model()->contactAt(at));
        }
        QVERIFY(panel->model()->pagesForTest() <= LogTableModel::kMostPages);

        // All of them can be chosen without being read.
        table->setFocus();
        table->selectAll();
        QTRY_COMPARE(panel->selected().size(), 1500);
        QVERIFY(panel->model()->pagesForTest() <= LogTableModel::kMostPages);
    }

    void sortingAndColumns()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 30));
        const QStringList chosen{"utc", "call", "comment"};
        {
            const auto panel = open(log);
            QHeaderView* const header = child<QTableView>(*panel, "logTable")->horizontalHeader();
            const auto click = [header](const QString& column) {
                const int section = LogTableModel::columnOf(column);
                QTest::mouseClick(header->viewport(), Qt::LeftButton, {},
                                  QPoint(header->sectionViewportPosition(section) + 8, header->height() / 2));
            };
            QCOMPARE(panel->model()->contactAt(0)->entry.name, "Name 0");
            click("utc");
            QTRY_VERIFY(panel->model()->contactAt(0) && panel->model()->contactAt(0)->entry.name == "Name 29");
            click("call");
            QTRY_VERIFY(panel->model()->contactAt(0) && panel->model()->contactAt(0)->entry.call == "W0QRA");
            QCOMPARE(panel->sort().column, "callsign");
            click("name"); // There is no order by name, and it says so.
            QCOMPARE(panel->sort().column, "callsign");
            QVERIFY(message(*panel).contains("cannot be sorted by Name"));

            const std::unique_ptr<QMenu> menu(panel->menuForSelected(panel.get()));
            QMenu* const columns = menu->findChild<QMenu*>("logColumnsMenu");
            QVERIFY(columns->findChild<QAction*>("utc")->isChecked());
            panel->chooseColumns(chosen);
            QCOMPARE(panel->shownColumns(), chosen);
        }
        QCOMPARE(open(log)->shownColumns(), chosen); // Kept on this computer.
        const auto panel = open(log);
        panel->chooseColumns({});
        QVERIFY(panel->shownColumns().contains("band"));
        const qsizetype wide = panel->shownColumns().size();
        panel->resize(300, 300);
        QVERIFY(panel->shownColumns().size() < wide);
        QVERIFY(panel->shownColumns().contains("call"));
    }

    void filters()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 40));
        const auto panel = open(log);
        const auto click = [&panel](const QString& name) {
            settled(*panel);
            child<QAbstractButton>(*panel, name)->click();
        };
        click("logChip_40m");
        QTRY_COMPARE(panel->shownCount(), 10);
        click("logChip_20m"); // Either of them.
        QTRY_COMPARE(panel->shownCount(), 40);
        click("logChip_20m");
        QTRY_COMPARE(panel->shownCount(), 10);
        QTest::keyClicks(child<QLineEdit>(*panel, "logSearch"), "comment 36");
        QTRY_COMPARE(panel->shownCount(), 1);
        QCOMPARE(panel->filter().text, "comment 36");
        QCOMPARE(panel->filter().bands, QStringList{"40m"});
        click("logClearFilters");
        QTRY_COMPARE(panel->shownCount(), 40);
        QVERIFY(panel->isWholeLog());
        QCOMPARE(child<QLineEdit>(*panel, "logSearch")->text(), "");
        QVERIFY(!child<QAbstractButton>(*panel, "logChip_deleted")->isEnabled());
        QVERIFY(child<QLabel>(*panel, "logNoneDeleted")->isVisible());

        click("logChip_7days");
        QTRY_COMPARE(panel->shownCount(), 0);
        click("logChip_30days");
        QTRY_COMPARE(panel->shownCount(), 40);

        // The whole bar is one year here, so the last month is December.
        QWidget* const bar = child<LogDateBar>(*panel, "logDates");
        QVERIFY(bar->isVisible());
        settled(*panel);
        const QPoint december(bar->width() - 6, 10);
        QTest::mousePress(bar, Qt::LeftButton, {}, QPoint(bar->width() * 10 / 12 + 6, 10));
        QTest::mouseMove(bar, december);
        QTest::mouseRelease(bar, Qt::LeftButton, {}, december);
        QCOMPARE(panel->filter().from, QDateTime(QDate(2026, 11, 1), QTime(0, 0), QTimeZone::utc()));
        QCOMPARE(panel->filter().to, QDateTime(QDate(2026, 12, 31), QTime(23, 59, 59), QTimeZone::utc()));
        auto* const from = child<QLineEdit>(*panel, "logFrom");
        QCOMPARE(from->text(), "2026-11-01");
        from->setText("2026-1x");
        emit from->editingFinished();
        QVERIFY(child<QLabel>(*panel, "logDateProblem")->isVisible());
        from->setText("2026-12-05");
        emit from->editingFinished();
        QTRY_COMPARE(panel->shownCount(), 0);

        LogFilter filter;
        filter.bands = {"40m"};
        panel->showFilter(filter); // As another panel does it.
        QTRY_COMPARE(panel->shownCount(), 10);

        // Contact 39 is the oldest, on 20 m, and so the first with the country.
        // The first on 40 m is 36, where the country is not new any more.
        panel->showFilter({});
        click("logChip_first_country");
        QTRY_COMPARE(panel->shownCount(), 1);
        QTRY_VERIFY(panel->model()->contactAt(0));
        QCOMPARE(panel->model()->contactAt(0)->entry.name, "Name 39");
        click("logChip_first_band"); // Instead of the other.
        QCOMPARE(panel->filter().first, "band");
        QVERIFY(!child<QAbstractButton>(*panel, "logChip_first_country")->isChecked());
        QTRY_VERIFY(panel->shownCount() == 1 && panel->model()->isCurrent() && panel->model()->contactAt(0));
        QCOMPARE(panel->model()->contactAt(0)->entry.name, "Name 36");
        click("logChip_first_state");
        QTRY_COMPARE(panel->shownCount(), 0); // None of them has a state.
        click("logChip_first_state");
        QTRY_COMPARE(panel->shownCount(), 40);
        QVERIFY(panel->isWholeLog());
    }

    void deletedAndRestore()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 150));
        const auto panel = open(log);
        auto* const table = child<QTableView>(*panel, "logTable");
        table->setFocus();
        table->selectAll();
        QTest::keyClick(table, Qt::Key_Delete); // Before the ones that were not read are known.
        QTRY_VERIFY(deleteQuestion(*panel));
        child<QAbstractButton>(*deleteQuestion(*panel), "deleteThem")->click();
        QTRY_COMPARE_WITH_TIMEOUT(panel->shownCount(), 0, 10000);
        QCOMPARE(message(*panel), "Moved 150 contacts to Deleted.");
        QCOMPARE(log.applied.size(), 3); // 64 at a time, in one group.
        QCOMPARE(log.applied.first().groupId, log.applied.last().groupId);
        settled(*panel);
        // It is off until the counts have been read again, and a click is lost.
        auto* const deleted = child<QAbstractButton>(*panel, "logChip_deleted");
        QTRY_VERIFY(deleted->isEnabled());
        deleted->click();
        QTRY_COMPARE(panel->shownCount(), 150);
        settled(*panel);
        table->selectRow(2);
        QCOMPARE(panel->selected().size(), 1);
        const QUuid who = panel->selected().first();
        panel->restoreSelected();
        QTRY_COMPARE(panel->shownCount(), 149);
        QCOMPARE(message(*panel), "Restored 1 contact.");
        panel->showFilter({});
        QTRY_VERIFY(panel->shownCount() == 1 && panel->model()->contactAt(0));
        QCOMPARE(panel->model()->contactAt(0)->uid, who);
        child<QAbstractButton>(*panel, "logUndo")->click();
        QTRY_COMPARE(panel->shownCount(), 0);
    }

    // One wrong key does not empty a log, nor the one at Wavelog.
    void askedBeforeTwentyAreDeleted()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 45));
        QJsonObject wavelog{{"ok", true}, {"state", "off"}, {"enabled", false}};
        log.answers = [&wavelog](const QJsonObject& asked) {
            return asked.value("service") == "wavelog" && asked.value("do") == "state" ? wavelog : QJsonObject{{"ok", true}};
        };
        const auto panel = open(log);
        auto* const table = child<QTableView>(*panel, "logTable");
        const auto choose = [&](int count) {
            table->setFocus();
            table->clearSelection();
            for (int row = 0; row < count; ++row) {
                table->selectionModel()->select(table->model()->index(row, 0), QItemSelectionModel::Select | QItemSelectionModel::Rows);
            }
            return panel->selected().size() == count;
        };
        log.applied.clear();
        // The key, the menu and the button's menu all come here.
        QVERIFY(choose(20));
        QTest::keyClick(table, Qt::Key_Delete);
        QMessageBox* box = deleteQuestion(*panel);
        QVERIFY(box && box->isVisible());
        QVERIFY2(box->text().contains("20 contacts"), qPrintable(box->text()));
        QVERIFY(!box->informativeText().contains("Wavelog"));
        QCOMPARE(box->defaultButton(), box->button(QMessageBox::Cancel));
        QCOMPARE(box->escapeButton(), box->button(QMessageBox::Cancel));
        QTest::keyClick(box, Qt::Key_Return); // Whoever does not read it.
        QTRY_VERIFY(!deleteQuestion(*panel));
        QVERIFY(log.applied.isEmpty());
        QCOMPARE(panel->shownCount(), 45);

        // With Wavelog on, that is said, and not when its key can only add.
        wavelog = {{"ok", true}, {"state", "ok"}, {"enabled", true}, {"check", QJsonObject{{"compared", true}}}};
        panel->deleteSelected();
        box = deleteQuestion(*panel);
        QVERIFY(box);
        QTRY_VERIFY(box->informativeText().contains("Wavelog"));
        box->reject();
        QTRY_VERIFY(!deleteQuestion(*panel));
        wavelog.remove("check");
        panel->deleteSelected();
        box = deleteQuestion(*panel);
        QVERIFY(box);
        QTRY_VERIFY(!box->informativeText().contains("Wavelog"));
        QVERIFY(log.applied.isEmpty());
        child<QAbstractButton>(*box, "deleteThem")->click();
        QTRY_COMPARE(panel->shownCount(), 25);

        // Fewer go at once, as before.
        settled(*panel);
        QVERIFY(choose(19));
        QTest::keyClick(table, Qt::Key_Delete);
        QVERIFY(!deleteQuestion(*panel));
        QTRY_COMPARE(panel->shownCount(), 6);
    }

    // Rows move when a contact comes in. Whoever was chosen stays chosen.
    void whatIsSelectedStaysSelected()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 20));
        const auto panel = open(log);
        auto* const table = child<QTableView>(*panel, "logTable");
        table->selectRow(3);
        const QVector<QUuid> who = panel->selected();
        ChangeSet set;
        set.changes = {{QUuid::createUuid(), LogAction::Add, 0, contact(-5)}};
        log.apply(set, {});
        QTRY_COMPARE(panel->shownCount(), 21);
        QTRY_COMPARE(table->selectionModel()->selectedRows().value(0).row(), 4);
        QCOMPARE(panel->selected(), who);
    }

    void onlyWhatChangedIsSaved()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 5));
        const QVector<LogContact> before = rows(log.worker.get());
        const auto panel = open(log);
        child<QTableView>(*panel, "logTable")->selectAll();
        panel->editSelected();
        ContactEditor& editor = *panel->editor();
        QTRY_VERIFY(!editor.isLoading());
        const auto* const name = qobject_cast<QLineEdit*>(editor.field("NAME"));
        QCOMPARE(name->text(), "");
        QCOMPARE(name->placeholderText(), "(different)");
        QCOMPARE(qobject_cast<QComboBox*>(editor.field("BAND"))->currentText(), "(different)");
        QCOMPARE(qobject_cast<QComboBox*>(editor.field("MODE"))->currentText(), "CW");
        log.applied.clear();
        type(editor, "COMMENT", "Field day");
        child<QAbstractButton>(editor, "editorSave")->click();
        QTRY_VERIFY(!editor.isVisible());
        QCOMPARE(log.applied.size(), 1);
        QCOMPARE(log.applied.first().changes.size(), 5);
        for (const ContactChange& change : log.applied.first().changes) {
            QCOMPARE(change.fields, (QMap<QString, QString>{{"COMMENT", "Field day"}}));
        }
        QCOMPARE(message(*panel), "Changed 5 contacts.");
        const QVector<LogContact> after = rows(log.worker.get());
        for (qsizetype i = 0; i < 5; ++i) {
            QCOMPARE(after.at(i).entry.comment, "Field day");
            QCOMPARE(after.at(i).entry.name, before.at(i).entry.name);
        }
        child<QAbstractButton>(*panel, "logUndo")->click(); // One, for all of them.
        QTRY_COMPARE(message(*panel), "Undone.");
        QCOMPARE(log.undone.size(), 1);
        const QVector<LogContact> undone = rows(log.worker.get());
        for (qsizetype i = 0; i < 5; ++i) { QCOMPARE(undone.at(i).entry.comment, before.at(i).entry.comment); }
    }

    void cancelStopsAChangeThatIsRunning()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        constexpr int kMany = 1500;
        QVERIFY(fill(log.worker.get(), kMany));
        const auto panel = open(log);
        child<QTableView>(*panel, "logTable")->selectAll();
        panel->editSelected();
        ContactEditor& editor = *panel->editor();
        QTRY_VERIFY(editor.isVisible() && !editor.isLoading());
        type(editor, "COMMENT", "Field day");
        bool cancelled = false; // As soon as the first of them are saved.
        connect(&log, &LogbookAccess::changed, &editor, [&] {
            if (!std::exchange(cancelled, true)) { child<QAbstractButton>(editor, "editorCancel")->click(); }
        });
        editor.save();
        QTRY_VERIFY_WITH_TIMEOUT(!editor.isVisible() && !message(*panel).isEmpty(), 20000);
        const auto changed = [&log] {
            const QVector<LogContact> all = rows(log.worker.get());
            return std::count_if(all.cbegin(), all.cend(), [](const LogContact& one) { return one.entry.comment == "Field day"; });
        };
        const qsizetype some = changed();
        QVERIFY2(some > 0 && some < kMany, qPrintable(QString::number(some)));
        QCOMPARE(message(*panel), QStringLiteral("Changed %1 of 1,500 contacts. It was stopped.").arg(some));
        child<QAbstractButton>(*panel, "logUndo")->click();
        QTRY_COMPARE(message(*panel), "Undone.");
        QCOMPARE(changed(), 0);
    }

    // In several contacts an empty field says that they differ.
    void aFieldThatDiffersCanBeClearedInAllOfThem()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 2));
        const auto panel = open(log);
        ContactEditor* editor = nullptr;
        const auto edit = [&](const QVector<QUuid>& who) {
            if (editor) {
                editor->open(who);
            } else {
                child<QTableView>(*panel, "logTable")->selectAll();
                panel->editSelected();
                editor = panel->editor();
            }
            QTRY_VERIFY(editor->isVisible() && !editor->isLoading());
        };
        edit({});
        const QVector<LogContact> all = rows(log.worker.get());
        edit({all.first().uid});
        QVERIFY(!child<QAbstractButton>(*editor, "editorClear_NAME")->isVisible());
        type(*editor, "NAME", "Only this one");
        editor->save();
        QTRY_VERIFY(!editor->isVisible());
        edit({all.at(0).uid, all.at(1).uid});
        auto* const clear = child<QAbstractButton>(*editor, "editorClear_NAME");
        QVERIFY(clear->isVisible());
        clear->click();
        editor->save();
        QTRY_VERIFY(!editor->isVisible());
        for (const LogContact& one : rows(log.worker.get())) { QCOMPARE(one.entry.name, ""); }
    }

    void theEndOfOneChangeLeavesTheNextEditingAlone()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 500));
        const auto panel = open(log);
        child<QTableView>(*panel, "logTable")->selectAll();
        const QVector<QUuid> who{rows(log.worker.get()).first().uid};
        panel->editSelected();
        ContactEditor& editor = *panel->editor();
        QTRY_VERIFY(editor.isVisible() && !editor.isLoading());
        type(editor, "COMMENT", "Field day");
        bool again = false; // While the first ones are being saved.
        connect(&log, &LogbookAccess::changed, &editor, [&] {
            if (!std::exchange(again, true)) { editor.open(who); }
        });
        editor.save();
        QTRY_VERIFY(again && !editor.isLoading());
        type(editor, "NAME", "Typed meanwhile");
        QTRY_COMPARE_WITH_TIMEOUT(message(*panel), "Changed 500 contacts.", 20000);
        QVERIFY(editor.isVisible());
        QCOMPARE(qobject_cast<QLineEdit*>(editor.field("NAME"))->text(), "Typed meanwhile");
        editor.save();
        QTRY_VERIFY(!editor.isVisible());
        QTRY_COMPARE(message(*panel), "Changed 1 contact.");
    }

    // What is typed is checked against every contact, which takes long for a
    // whole log. The window does not wait for it.
    void contactsAreCheckedOnTheLogsThread()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 200));
        const auto panel = open(log);
        child<QTableView>(*panel, "logTable")->selectAll();
        panel->editSelected();
        ContactEditor& editor = *panel->editor();
        QTRY_VERIFY(editor.isVisible() && !editor.isLoading());
        log.applied.clear();
        type(editor, "GRIDSQUARE", "ZZ99");
        QSemaphore go;
        log.worker->ask<bool>(&log, [&go](LogbookStore&) {
            go.acquire();
            return true;
        }, {});
        editor.save();
        const QString atOnce = editor.problemAt("GRIDSQUARE");
        go.release();
        QCOMPARE(atOnce, "");
        QTRY_VERIFY(editor.problemAt("GRIDSQUARE").endsWith("ZZ99 is not a grid square."));
        QVERIFY(editor.isVisible() && log.applied.isEmpty());
    }

    void aChangeGoesOnWithoutTheWindowThatAskedForIt()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 1000));
        QVector<QUuid> who;
        for (const LogContact& one : rows(log.worker.get())) { who.append(one.uid); }
        auto window = std::make_unique<QWidget>();
        window->show();
        auto* const actions = new ContactActions(&log, window.get(), [] { return kNow; });
        connect(&log, &LogbookAccess::changed, &log, [&window] { window.reset(); });
        log.applied.clear();
        actions->remove(who);
        QVERIFY(deleteQuestion(*window));
        child<QAbstractButton>(*deleteQuestion(*window), "deleteThem")->click();
        LogFilter deleted;
        deleted.deleted = true;
        QTRY_COMPARE_WITH_TIMEOUT(rows(log.worker.get(), deleted).size(), 1000, 20000);
        QVERIFY(!window);
        for (const ChangeSet& set : std::as_const(log.applied)) { QCOMPARE(set.groupId, log.applied.first().groupId); }
    }

    void whatIsWrongIsRefusedBesideTheField()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 1));
        const auto panel = open(log);
        child<QTableView>(*panel, "logTable")->selectRow(0);
        const QVector<QUuid> who = panel->selected();
        panel->editSelected();
        ContactEditor& editor = *panel->editor();
        QTRY_VERIFY(!editor.isLoading());
        log.applied.clear();

        type(editor, "FREQ", "14.250");
        QCOMPARE(qobject_cast<QComboBox*>(editor.field("BAND"))->currentText(), "20m"); // It follows the frequency.
        choose(editor, "BAND", "40m");
        type(editor, "GRIDSQUARE", "ZZ99");
        type(editor, "TIME", "2026-12-21 12:00");
        type(editor, "CALL", "");
        editor.save();
        QTRY_VERIFY(!editor.problemAt("FREQ").isEmpty());
        QCOMPARE(editor.problemAt("FREQ"), "14.25 MHz is in the 20m band, not 40m.");
        QCOMPARE(editor.problemAt("GRIDSQUARE"), "ZZ99 is not a grid square.");
        QCOMPARE(editor.problemAt("TIME"), "This time is still to come.");
        QCOMPARE(editor.problemAt("CALL"), "Enter a callsign.");
        QVERIFY(log.applied.isEmpty());
        type(editor, "TIME", "yesterday");
        editor.save();
        QCOMPARE(editor.problemAt("TIME"), "Write the time as 2026-03-14 18:05.");

        for (const auto& [mhz, band] : {std::pair<QString, QString>{"5.3515", "60m"}, {"5.3665", "60m"}, {"50", "6m"}, {"54", "6m"}}) {
            editor.open(who);
            QTRY_VERIFY(!editor.isLoading());
            QCOMPARE(editor.problemAt("CALL"), "");
            type(editor, "FREQ", mhz);
            editor.save();
            QCOMPARE(editor.problemAt("FREQ"), "");
            QTRY_VERIFY(!editor.isVisible());
            QCOMPARE(rows(log.worker.get()).first().entry.band, band);
        }
    }

    void theHistoryIsAskedOfTheCore()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 1));
        const auto panel = open(log);
        child<QTableView>(*panel, "logTable")->selectRow(0);
        const QString uid = panel->selected().first().toString(QUuid::WithoutBraces);
        log.answer = {{"ok", true}, {"more", false}, {"changes", QJsonArray{QJsonObject{
            {"seq", 7}, {"uid", uid}, {"rev", 2}, {"action", "edit"}, {"fields", QJsonObject{{"NAME", QJsonArray{"Al", "Alma"}}}},
            {"at", "2026-12-02T10:00:00Z"}, {"received", "2026-12-02T10:00:00Z"}, {"device", "Bench phone"}, {"source", "operator"}}}}};
        const auto shown = [&panel] { return child<QPlainTextEdit>(*panel->editor(), "editorHistory")->toPlainText(); };
        panel->editSelected();
        QTRY_COMPARE(shown(), "2026-12-02 10:00 UTC  Edited on Bench phone: Name from Al to Alma");
        QCOMPARE(log.asked.last().value("type").toString(), "history");
        panel->editor()->reject();
        log.setState(LogbookAccess::State::NotConnected, "Connect to the Core to do this.");
        panel->editSelected();
        QTRY_COMPARE(shown(), "The Core keeps the history. Connect to the Core to do this.");
    }

    void twentyContactsAreBackedUpFirst()
    {
        QTemporaryDir dir;
        LogbookService service(LogbookPlaces::beside(dir.filePath("test.settings")), [] { return QDateTime::currentDateTime(); });
        LocalLogbookAccess log;
        log.setService(&service);
        QVERIFY(fill(service.worker(), 20));
        const auto panel = open(log);
        const auto large = [&service] {
            const QVector<BackupEntry> entries = service.backups()->entries();
            return std::count_if(entries.cbegin(), entries.cend(), [](const BackupEntry& entry) { return entry.contacts == 20 && entry.why == "Before a large change"; });
        };
        auto* const table = child<QTableView>(*panel, "logTable");
        const auto edit = [&](const QString& comment) {
            panel->editSelected();
            ContactEditor& editor = *panel->editor();
            if (!QTest::qWaitFor([&editor] { return !editor.isLoading(); })) { return false; }
            type(editor, "COMMENT", comment);
            editor.save();
            return QTest::qWaitFor([&editor] { return !editor.isVisible(); }, 10000);
        };
        table->selectAll();
        table->selectionModel()->select(panel->model()->index(0, 0), QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
        QCOMPARE(panel->selected().size(), 19);
        QVERIFY(edit("Nineteen"));
        QCOMPARE(large(), 0);
        QTRY_VERIFY(panel->model()->contactAt(5) && panel->model()->contactAt(5)->entry.comment == "Nineteen");
        table->selectAll();
        QVERIFY(edit("Twenty"));
        QTRY_COMPARE(large(), 1);
    }

    void nothingIsImportedUntilItIsAskedFor()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        const QString file = QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/invented.adi");
        using Step = ImportPreview::Step;
        {
            ImportPreview preview(&log, nullptr);
            preview.start(file);
            QTRY_COMPARE_WITH_TIMEOUT(preview.step(), Step::Plan, 10000);
            QCOMPARE(preview.plan().fresh, 200);
            preview.reject();
            QVERIFY(log.applied.isEmpty());
        }
        QCOMPARE(rows(log.worker.get()).size(), 0);

        ImportPreview preview(&log, nullptr);
        preview.start(file);
        QTRY_COMPARE_WITH_TIMEOUT(preview.step(), Step::Plan, 10000);
        QVERIFY(!child<QAbstractButton>(preview, "importSend")->isVisible());
        child<QAbstractButton>(preview, "importAdd")->click();
        QTRY_COMPARE_WITH_TIMEOUT(preview.step(), Step::Done, 20000);
        QCOMPARE(rows(log.worker.get()).size(), 200);
        for (const ChangeSet& set : log.applied) {
            QCOMPARE(set.source, LogSource::Import);
            QCOMPARE(set.groupId, log.applied.first().groupId);
        }
        // Nothing goes to a service by itself. It is only asked which are on.
        QCOMPARE(log.asked.size(), 1);
        QCOMPARE(log.asked.takeFirst(), (QJsonObject{{"type", "send"}, {"names", true}}));
        // The Core goes and comes back with another service on.
        log.answer = {{"ok", true}, {"services", QJsonArray{}}};
        emit log.stateChanged();
        QVERIFY(!child<QAbstractButton>(preview, "importSend")->isEnabled());
        log.answer = {{"ok", true}, {"services", QJsonArray{"wavelog", "eqsl"}}};
        emit log.stateChanged();
        QVERIFY(child<QAbstractButton>(preview, "importSend")->isEnabled());
        QVERIFY(child<QLabel>(preview, "importServices")->text().contains("The button sends them to Wavelog and eQSL."));
        log.asked.clear();
        log.answer = {{"ok", true}, {"services", QJsonArray{"wavelog", "eqsl"}}, {"to", QJsonArray{"wavelog", "eqsl"}},
                      {"waiting", 50}, {"there", 0}, {"missing", 0}};
        child<QAbstractButton>(preview, "importSend")->click();
        QCOMPARE(log.asked.size(), 4);
        QCOMPARE(log.asked.first().value("type").toString(), "send");
        QCOMPARE(log.asked.first().value("uids").toArray().size(), 64);
        QCOMPARE(child<QLabel>(preview, "importServices")->text(), "200 contacts will go to Wavelog and eQSL.");
        QVERIFY(!child<QAbstractButton>(preview, "importSend")->isEnabled());

        ImportPreview again(&log, nullptr);
        again.start(file);
        QTRY_COMPARE_WITH_TIMEOUT(again.step(), Step::Plan, 10000);
        QCOMPARE(again.plan().duplicate, 200);
        QVERIFY(!child<QAbstractButton>(again, "importAdd")->isEnabled());

        // The log refuses to go on with a group that was undone.
        child<QAbstractButton>(preview, "importUndo")->click();
        QTRY_COMPARE(rows(log.worker.get()).size(), 0);
    }

    void viewsAndExportFromTheWindow()
    {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        QVERIFY(fill(log.worker.get(), 40));
        LogbookWindow window(&log, {});
        window.panels()->addKind("log", LogbookLayouts::panelTitle("log"), [&log](QWidget* parent) {
            return new LogTablePanel(&log, parent, [] { return kNow; });
        });
        window.resize(1512, 869);
        window.show();
        window.showLayout("Review");
        auto* panel = dynamic_cast<LogTablePanel*>(window.panels()->panel("log"));
        QVERIFY(panel);
        QVERIFY(settled(*panel));
        const auto action = [&window](const QString& menu, const QString& name) {
            QMenu* const list = window.findChild<QMenu*>(menu);
            emit list->aboutToShow();
            return list->findChild<QAction*>(name);
        };
        QVERIFY(!action("logbookViewsMenu", "viewSave")->isEnabled());
        QVERIFY(!action("logbookExportMenu", "exportShown")->isEnabled());
        LogFilter filter;
        filter.bands = {"40m"};
        window.showInLog(filter);
        panel->sortBy("callsign", false);
        QTRY_COMPARE(panel->shownCount(), 10);
        QVERIFY(action("logbookViewsMenu", "viewSave")->isEnabled());
        window.logMenus()->saveView("Forty");
        QTRY_COMPARE(message(*panel), "Saved the view Forty.");
        action("logbookViewsMenu", "viewFirst_country")->trigger();
        QTRY_COMPARE(panel->shownCount(), 1);
        action("logbookViewsMenu", "viewWholeLog")->trigger();
        panel->sortBy("utc", true);
        QTRY_COMPARE(panel->shownCount(), 40);
        QTRY_VERIFY(action("logbookViewsMenu", "view_Forty"));
        action("logbookViewsMenu", "view_Forty")->trigger();
        QTRY_COMPARE(panel->shownCount(), 10);
        QCOMPARE(panel->sort().column, "callsign");

        const auto exported = [&](LogMenus::What what, const QString& name) {
            panel->say({});
            window.logMenus()->exportTo(dir.filePath(name), what);
            if (!QTest::qWaitFor([&] { return !message(*panel).isEmpty(); }, 10000)) { return QByteArray(); }
            QFile file(dir.filePath(name));
            return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        };
        QCOMPARE(exported(LogMenus::What::All, "all.adi").count("<EOR>"), 40);
        QVERIFY(message(*panel).startsWith("Exported 40 contacts to "));
        QCOMPARE(exported(LogMenus::What::Shown, "shown.adi").count("<EOR>"), 10);
        QCOMPARE(exported(LogMenus::What::Table, "shown.csv").count("\r\n"), 11);
        settled(*panel);
        child<QTableView>(*panel, "logTable")->selectRow(1);
        QCOMPARE(exported(LogMenus::What::Selected, "one.adi").count("<EOR>"), 1);
        // Never over the log itself.
        QCOMPARE(exported(LogMenus::What::All, "log.sqlite").first(6), "SQLite");
        QVERIFY(message(*panel).contains("the logbook itself"));
    }
};

QTEST_MAIN(TestLogTablePanel)
#include "tst_log_table_panel.moc"
