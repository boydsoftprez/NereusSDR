// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the logbook's problem strip.
#include "core/AppSettings.h"
#include "core/logbook/ServiceQueue.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/LogbookWindow.h"
#include "gui/logbook/ProblemStrip.h"

#include <QAbstractButton>
#include <QJsonArray>
#include <QLabel>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using Test::FakeLogbookAccess;
using Problem = ServiceProblem;

namespace {

QString text(const QWidget& in, const char* name) { return in.findChild<QLabel*>(QLatin1String(name))->text(); }
void press(const QWidget& in, const char* name) { in.findChild<QAbstractButton*>(QLatin1String(name))->click(); }
QString words(const QWidget& strip) { return (text(strip, "logbookTroubleTitle") + ' ' + text(strip, "logbookTroubleWords")).trimmed(); }

QJsonObject service(const char* id, const char* state, const QString& problem, int waiting = 0)
{
    return {{"id", QLatin1String(id)}, {"state", QLatin1String(state)}, {"problem", problem}, {"waiting", waiting}};
}

} // namespace

class TestLogbookProblemStrip : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }

    // Each problem of the design, in the window: its words, how many wait, and
    // where Fix leads.
    void saysEachProblem_data()
    {
        QTest::addColumn<QString>("service");
        QTest::addColumn<int>("problem");
        QTest::addColumn<int>("waiting");
        QTest::addColumn<QString>("missing");
        QTest::addColumn<QString>("title");
        const auto row = [](const char* name, const char* service, Problem problem, int waiting, const char* title, const char* missing = "") {
            QTest::newRow(name) << QString(service) << int(problem) << waiting << QString(missing) << QString(title);
        };
        row("wavelog key", "wavelog", Problem::KeyRefused, 12, "Wavelog refused the key.");
        row("wavelog silent", "wavelog", Problem::NoAnswer, 1, "Wavelog does not answer.");
        row("wavelog permission", "wavelog", Problem::KeyLacksPermission, 3, "The Wavelog key lacks a permission: Delete QSOs.", "Delete QSOs");
        row("wavelog old", "wavelog", Problem::TooOld, 1204, "This Wavelog is older than 3.1.0.");
        row("qrz password", "qrz", Problem::PasswordRefused, 0, "QRZ refused the password.");
        row("qrz subscription", "qrz", Problem::SubscriptionEnded, 0,
            "The QRZ subscription has ended, so the address, grid, photo and QSL details stop.");
        row("lotw certificate", "lotw", Problem::CertificateExpired, 40, "The LoTW certificate has expired.");
        row("tqsl", "lotw", Problem::ProgramMissing, 2, "TQSL was not found.");
        row("eqsl password", "eqsl", Problem::PasswordRefused, 5, "eQSL refused the password.");
        row("cluster", "cluster", Problem::NoAnswer, 0, "The DX cluster does not answer.");
        row("wsjtx", "wsjtx", Problem::NotHeard, 0, "Nothing has been heard from WSJT-X.");
    }
    void saysEachProblem()
    {
        QFETCH(QString, service);
        QFETCH(int, problem);
        QFETCH(int, waiting);
        QFETCH(QString, missing);
        QFETCH(QString, title);
        const QString said = problemText(service, Problem(problem), waiting, missing);
        FakeLogbookAccess log;
        log.answers = [&](const QJsonObject& asked) {
            QJsonObject out{{"ok", true}, {"state", "off"}, {"problem", ""}};
            if (asked.value("service").toString() == service) {
                out.insert("state", "broken");
                out.insert("problem", said);
            }
            return out;
        };
        if (service == "wavelog") { log.setDocument({{"services", QJsonArray{::service("wavelog", "broken", said, waiting)}}}); }
        LogbookWindow window(&log, {});
        window.show();
        if (service == "wsjtx") { window.setLocalProblem({service, said, false}); }
        auto* const strip = window.findChild<ProblemStrip*>();
        QVERIFY(strip->isVisible());
        QCOMPARE(text(*strip, "logbookTroubleTitle"), title);
        QCOMPARE(words(*strip), said);
        if (waiting > 0) { QVERIFY(said.contains(QLocale::c().toString(waiting)) || said.contains(QStringLiteral("1,204"))); }
        QCOMPARE(problemIn(service, said), Problem(problem));
        QSignalSpy fix(&window, &LogbookWindow::fixRequested);
        press(*strip, "logbookFix");
        QCOMPARE(fix.takeFirst().first().toString(), service);
    }

    // The Core that is away, with what waits on this device, and a log that
    // cannot be used, here or there.
    void saysWhenTheCoreOrTheLogIsAway()
    {
        QTemporaryDir folder;
        FakeLogbookAccess log;
        log.openLog(folder.filePath("log.sqlite"));
        log.setDocument({{"waiting", 4}});
        LogbookWindow window(&log, {});
        window.show();
        auto* const strip = window.findChild<ProblemStrip*>();
        QVERIFY(!strip->isVisible());
        log.setState(LogbookAccess::State::NotConnected, "Connect to the Core to do this.");
        QCOMPARE(words(*strip), "Core offline. 4 contacts are waiting on this device. Nothing is lost.");
        QSignalSpy fix(&window, &LogbookWindow::fixRequested);
        press(*strip, "logbookFix");
        QCOMPARE(fix.takeFirst().first().toString(), "core");

        log.setState(LogbookAccess::State::Ready, {});
        log.setDocument({{"problem", ""}, {"logProblem", "The log file is missing or empty."}});
        QCOMPARE(words(*strip), "The Core has no log it can use. The log file is missing or empty.");
        // Its damage is said once in the window that has the log.
        log.setDocument({{"problem", "The log is damaged. Nothing is saved."}, {"logProblem", "The log is damaged. Nothing is saved."}});
        QCOMPARE(words(*strip), "The log is damaged. Nothing is saved.");
        QVERIFY(!text(*strip, "logbookTroubleMore").contains("more"));

        // Backups asks what is to be done with them.
        log.setDocument({{"onlyHere", 3}});
        QCOMPARE(words(*strip), "3 contacts are only on this computer. The log on the Core does not have them.");
        press(*strip, "logbookFix");
        QCOMPARE(fix.last().first().toString(), "backup");
        log.setDocument({});
        QVERIFY(!strip->isVisible());
    }

    void theMoreSeriousComesFirst()
    {
        FakeLogbookAccess log;
        const QString qrz = problemText("qrz", Problem::PasswordRefused, 0);
        log.answers = [&](const QJsonObject& asked) {
            const bool is = asked.value("service") == "qrz";
            return QJsonObject{{"ok", true}, {"state", is ? "broken" : "off"}, {"problem", is ? qrz : QString()}};
        };
        const QString silent = problemText("wavelog", Problem::NoAnswer, 2);
        log.setDocument({{"services", QJsonArray{service("wavelog", "waiting", silent, 2)}}});
        LogbookWindow window(&log, {});
        window.show();
        auto* const strip = window.findChild<ProblemStrip*>();
        // Wavelog is tried again by itself, a password is not.
        QCOMPARE(words(*strip), qrz);
        QCOMPARE(text(*strip, "logbookTroubleMore"), "1 more");
        QCOMPARE(window.findChildren<ProblemStrip*>().size(), 1);
        log.setDocument({{"services", QJsonArray{service("wavelog", "broken", problemText("wavelog", Problem::KeyRefused, 2), 2)}}});
        QVERIFY(words(*strip).startsWith("Wavelog refused the key."));
        QCOMPARE(text(*strip, "logbookTroubleMore"), "1 more");
    }

    void laterIsUntilMidnight()
    {
        QDateTime now(QDate(2026, 12, 23), QTime(23, 58));
        const auto clock = [&now] { return now; };
        const QString first = problemText("wavelog", Problem::KeyRefused, 2);
        const LogbookProblem wavelog{"wavelog", first};
        ProblemStrip strip(nullptr, clock);
        strip.setProblems({wavelog});
        QVERIFY(!strip.isHidden());
        press(strip, "logbookLater");
        QVERIFY(strip.isHidden());
        // The same with more waiting, or after it worked in between, is no news.
        strip.setProblems({{"wavelog", problemText("wavelog", Problem::KeyRefused, 30)}});
        QVERIFY(strip.isHidden());
        strip.setProblems({});
        strip.setProblems({wavelog});
        QVERIFY(strip.isHidden());
        // Something else is.
        const LogbookProblem qrz{"qrz", problemText("qrz", Problem::PasswordRefused, 0)};
        strip.setProblems({wavelog, qrz});
        QCOMPARE(strip.service(), "qrz");
        QCOMPARE(text(strip, "logbookTroubleMore"), "");
        strip.setProblems({wavelog});
        // The window was closed and opened again.
        ProblemStrip second(nullptr, clock);
        second.setProblems({wavelog});
        QVERIFY(second.isHidden());
        now = QDateTime(QDate(2026, 12, 24), QTime(0, 0));
        ProblemStrip third(nullptr, clock);
        third.setProblems({wavelog});
        QVERIFY(!third.isHidden());
    }

    // By itself, without anything new.
    void comesBackAtMidnight()
    {
        QDateTime now = QDateTime(QDate(2026, 12, 24), QTime(0, 0)).addMSecs(-40);
        ProblemStrip strip(nullptr, [&now] { return now; });
        strip.setProblems({{"wavelog", problemText("wavelog", Problem::KeyRefused, 2)}});
        press(strip, "logbookLater");
        QVERIFY(strip.isHidden());
        now = now.addSecs(1);
        QTRY_VERIFY(!strip.isHidden());
    }

    // Later quiets the strip and nothing else.
    void theDotStays()
    {
        FakeLogbookAccess log;
        log.setDocument({{"services", QJsonArray{service("wavelog", "broken", problemText("wavelog", Problem::KeyRefused, 2), 2)}}});
        LogbookWindow window(&log, {});
        window.show();
        const auto dot = [&window] { return window.findChild<QWidget*>("logbookWavelog")->grab().toImage(); };
        const QImage before = dot();
        press(window, "logbookLater");
        QVERIFY(!window.findChild<ProblemStrip*>()->isVisible());
        QCOMPARE(dot(), before);
        QVERIFY(window.findChild<QWidget*>("logbookWavelog")->toolTip().contains("refused the key"));
    }
};

QTEST_MAIN(TestLogbookProblemStrip)
#include "tst_logbook_problem_strip.moc"
