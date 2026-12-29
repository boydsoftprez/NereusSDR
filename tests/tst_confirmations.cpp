// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the logbook's confirmations.
#include "core/AdifLog.h"
#include "core/LogbookStore.h"
#include "core/logbook/Confirmations.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/ServiceQueue.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/CardPicture.h"
#include "gui/logbook/LogbookLook.h"
#include "gui/logbook/panels/ConfirmationsPanel.h"

#include <QApplication>
#include <QClipboard>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QSignalSpy>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

#include <numeric>

#include <memory>

using namespace NereusSDR;

namespace {

using Fields = QMap<QString, QString>;
const QString kHere = QStringLiteral("somewhere");

ContactChange contact(const char* call, const char* time, const Fields& more = {})
{
    Fields fields{{"CALL", call}, {"QSO_DATE", "20260105"}, {"TIME_ON", time}, {"BAND", "20m"}, {"MODE", "FT8"}};
    for (auto it = more.cbegin(); it != more.cend(); ++it) { fields.insert(it.key(), it.value()); }
    return {QUuid::createUuid(), LogAction::Add, 0, fields};
}

QVector<LogEntry> records(const QByteArray& adif) { return AdifLog::parse(adif); }

// The log of a Core, with no window.
struct Core {
    QTemporaryDir dir;
    std::unique_ptr<LogbookService> service;
    QObject here;

    explicit Core(const QVector<ContactChange>& contacts)
    {
        service = std::make_unique<LogbookService>(LogbookPlaces{dir.filePath("log.sqlite"), dir.filePath("backups"), dir.path()},
                                                   [] { return QDateTime(QDate(2026, 12, 22), QTime(12, 0)); });
        for (qsizetype at = 0; at < contacts.size(); at += LogbookStore::kBatch) {
            ChangeSet set;
            set.opId = QUuid::createUuid();
            set.source = LogSource::Import; // So that none waits for a service.
            set.changes = contacts.mid(at, LogbookStore::kBatch);
            ask<ApplyResult>([set](LogbookStore& store) { return store.apply(set, kHere); });
        }
    }
    template <typename T>
    T ask(std::function<T(LogbookStore&)> work)
    {
        std::optional<T> out;
        service->worker()->ask<T>(&here, std::move(work), [&out](T answer) { out = std::move(answer); });
        return QTest::qWaitFor([&out] { return out.has_value(); }, 10000) ? *out : T();
    }
    ConfirmationReport confirm(LogSource source, const QVector<LogEntry>& from)
    {
        std::optional<ConfirmationReport> out;
        applyConfirmations(service.get(), source, from, &here, [&out](const ConfirmationReport& report) { out = report; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 10000)) { return {0, 0, 0, {}, {}, {}, "no answer"}; }
        return *out;
    }
    QString field(const QUuid& uid, const QString& name)
    {
        return ask<QString>([uid, name](LogbookStore& store) { return store.contact(uid).value_or(LogContact()).field(name); });
    }
    qint64 head()
    {
        return ask<qint64>([](LogbookStore& store) { return store.headSeq(); });
    }
};

} // namespace

class TestConfirmations : public QObject {
    Q_OBJECT
private slots:
    void eachServiceSetsItsOwnFields_data()
    {
        QTest::addColumn<int>("source");
        QTest::addColumn<QByteArray>("says");
        QTest::addColumn<QStringList>("fields");
        QTest::addColumn<int>("forAwards");
        QTest::newRow("LoTW") << int(LogSource::Lotw) << QByteArray("<QSL_RCVD:1>Y <QSLRDATE:8>20260110 <GRIDSQUARE:4>PM95 <NAME:4>Alma ")
                              << QStringList{"LOTW_QSLRDATE", "LOTW_QSL_RCVD"} << 1;
        QTest::newRow("eQSL") << int(LogSource::Eqsl) << QByteArray("<QSL_SENT:1>Y <RST_SENT:3>-05 ")
                              << QStringList{"EQSL_QSL_RCVD"} << 0;
        QTest::newRow("QRZ") << int(LogSource::QrzLogbook) << QByteArray("<APP_QRZLOG_STATUS:1>C <APP_QRZLOG_QSLDATE:8>20260110 ")
                             << QStringList{"APP_QRZLOG_QSLDATE", "APP_QRZLOG_STATUS"} << 0;
    }

    void eachServiceSetsItsOwnFields()
    {
        QFETCH(int, source);
        QFETCH(QByteArray, says);
        QFETCH(QStringList, fields);
        QFETCH(int, forAwards);
        const ContactChange logged = contact("JA9QXD", "120000", {{"NAME", "Bruno"}});
        Core core({logged});
        // Another mode of the same group, and 30 minutes off.
        const QVector<LogEntry> file = records("<CALL:6>ja9qxd <QSO_DATE:8>20260105 <TIME_ON:6>123000 <BAND:3>20M <MODE:4>DATA "
                                               + says + "<EOR>");
        QCOMPARE(file.size(), 1);
        const ConfirmationReport report = core.confirm(LogSource(source), file);
        QVERIFY2(report.problem.isEmpty(), qPrintable(report.problem));
        QCOMPARE(report.confirmed, 1);
        QVERIFY(!report.group.isNull());
        const auto history = core.ask<QVector<LogChange>>([uid = logged.uid](LogbookStore& store) { return store.historyOf(uid); });
        QCOMPARE(history.size(), 2);
        QCOMPARE(QStringList(history.last().fields.keys()), fields);
        QCOMPARE(history.last().source, LogSource(source));
        QCOMPARE(history.last().groupId, report.group);
        QCOMPARE(core.field(logged.uid, "NAME"), "Bruno");
        LogFilter confirmed;
        confirmed.confirmed = 1;
        QCOMPARE(core.ask<qint64>([confirmed](LogbookStore& store) { return store.page(confirmed, {}, 0, 0).total; }), forAwards);
        // Nothing goes to a service because of it.
        QCOMPARE(core.ask<int>([](LogbookStore& store) { return store.counts(kHere).waiting; }), 0);

        // The same file again.
        const qint64 before = core.head();
        const ConfirmationReport again = core.confirm(LogSource(source), file);
        QCOMPARE(again.confirmed, 0);
        QCOMPARE(again.already, 1);
        QVERIFY(again.group.isNull() && again.problem.isEmpty());
        QCOMPARE(core.head(), before);
    }

    void noMatchAndTwoMatchesChangeNothing()
    {
        Core core({contact("JA9QXD", "120000"), contact("JA9QXD", "121500"), contact("DL9QXC", "120000")});
        const qint64 before = core.head();
        const ConfirmationReport report = core.confirm(LogSource::Lotw, records(
            "<CALL:6>JA9QXD <QSO_DATE:8>20260105 <TIME_ON:6>120730 <BAND:3>20M <MODE:3>FT8 <QSL_RCVD:1>Y <EOR>"    // Two.
            "<CALL:6>DL9QXC <QSO_DATE:8>20260105 <TIME_ON:6>123001 <BAND:3>20M <MODE:3>FT8 <QSL_RCVD:1>Y <EOR>"    // Too late.
            "<CALL:6>DL9QXC <QSO_DATE:8>20260105 <TIME_ON:6>120000 <BAND:3>40M <MODE:3>FT8 <QSL_RCVD:1>Y <EOR>"    // The band.
            "<CALL:6>DL9QXC <QSO_DATE:8>20260105 <TIME_ON:6>120000 <BAND:3>20M <MODE:2>CW <QSL_RCVD:1>Y <EOR>"     // The mode.
            "<CALL:8>DL9QXC/P <QSO_DATE:8>20260105 <TIME_ON:6>120000 <BAND:3>20M <MODE:3>FT8 <QSL_RCVD:1>Y <EOR>"  // The callsign.
            "<CALL:6>DL9QXC <QSO_DATE:8>20260105 <TIME_ON:6>120000 <BAND:3>20M <MODE:3>FT8 <QSL_RCVD:1>N <EOR>")); // Not confirmed.
        QVERIFY2(report.problem.isEmpty(), qPrintable(report.problem));
        QCOMPARE(report.confirmed, 0);
        QCOMPARE(report.twoMatches.size(), 1);
        QCOMPARE(report.twoMatches.first().call, "JA9QXD");
        QCOMPARE(report.noMatch.size(), 4);
        QCOMPARE(report.others, 1);
        QCOMPARE(core.head(), before);
    }

    void theModeAndTheNearestTimeDecide()
    {
        const ContactChange ft8 = contact("JA9QXD", "120100"), rtty = contact("JA9QXD", "122000", {{"MODE", "RTTY"}}),
                            later = contact("JA9QXD", "122500");
        Core core({ft8, rtty, later});
        const ConfirmationReport report = core.confirm(LogSource::Lotw, records(
            "<CALL:6>JA9QXD <QSO_DATE:8>20260105 <TIME_ON:6>121200 <BAND:3>20M <MODE:3>FT8 <QSL_RCVD:1>Y <EOR>"
            "<CALL:6>JA9QXD <QSO_DATE:8>20260105 <TIME_ON:6>120900 <BAND:3>20M <MODE:4>RTTY <QSL_RCVD:1>Y <EOR>"));
        QVERIFY2(report.problem.isEmpty(), qPrintable(report.problem));
        QCOMPARE(report.confirmed, 2);
        QVERIFY(report.twoMatches.isEmpty());
        QCOMPARE(core.field(ft8.uid, "LOTW_QSL_RCVD"), "Y");
        QCOMPARE(core.field(rtty.uid, "LOTW_QSL_RCVD"), "Y");
        QCOMPARE(core.field(later.uid, "LOTW_QSL_RCVD"), "");
        // As much before it as after it, so it could be either.
        const ConfirmationReport equal = core.confirm(LogSource::Lotw, records(
            "<CALL:6>JA9QXD <QSO_DATE:8>20260105 <TIME_ON:6>121300 <BAND:3>20M <MODE:3>FT8 <QSL_RCVD:1>Y <EOR>"));
        QCOMPARE(equal.confirmed, 0);
        QCOMPARE(equal.twoMatches.size(), 1);
    }

    void manyAreOneStepToUndo()
    {
        QVector<ContactChange> contacts;
        QByteArray file;
        for (int i = 0; i < 150; ++i) {
            const QByteArray call = QStringLiteral("DL%1Q%2").arg(i % 10).arg(QChar('A' + i / 10)).toLatin1() + "X";
            contacts.append(contact(call.constData(), "120000"));
            file += "<CALL:" + QByteArray::number(call.size()) + ">" + call
                + " <QSO_DATE:8>20260105 <TIME_ON:4>1201 <BAND:3>20M <MODE:3>FT8 <QSL_RCVD:1>Y <EOR>\n";
        }
        Core core(contacts);
        const ConfirmationReport report = core.confirm(LogSource::Lotw, records(file + file)); // Each twice.
        QVERIFY2(report.problem.isEmpty(), qPrintable(report.problem));
        QCOMPARE(report.confirmed, 150);
        QCOMPARE(report.already, 150);
        const auto confirmed = [&core] {
            return core.ask<int>([](LogbookStore& store) {
                LogFilter filter;
                filter.confirmed = 1;
                return int(store.page(filter, {}, 0, 0).total);
            });
        };
        QCOMPARE(confirmed(), 150);
        QTRY_VERIFY(!core.service->backups()->entries().isEmpty()); // It changed more than 20.
        std::optional<ApplyResult> undone;
        core.service->undo(report.group, QUuid::createUuid(), {}, &core.here, [&undone](const ApplyResult& result) { undone = result; });
        QTRY_VERIFY(undone);
        QCOMPARE(undone->status, ApplyResult::Status::Applied);
        QCOMPARE(confirmed(), 0);
    }

    void whatFitsNoContactIsKeptOnce()
    {
        Core core({contact("JA9QXD", "120000"), contact("JA9QXD", "121500"), contact("DL9QXC", "120000")});
        const QByteArray two = "<CALL:6>JA9QXD <QSO_DATE:8>20260105 <TIME_ON:6>120730 <BAND:3>20M <MODE:3>FT8 <EOR>";
        const QByteArray none = "<CALL:6>DL9QXC <QSO_DATE:8>20260107 <TIME_ON:6>120000 <BAND:3>40M <MODE:3>FT8 <EOR>";
        const QByteArray fits = "<CALL:6>DL9QXC <QSO_DATE:8>20260105 <TIME_ON:6>120000 <BAND:3>20M <MODE:3>FT8 <EOR>";
        const QByteArray stranger = "<CALL:5>G9QXA <QSO_DATE:8>20260106 <TIME_ON:6>120000 <BAND:3>20M <MODE:2>CW <EOR>";
        const qint64 before = core.head();
        const auto ask = [&core](QJsonObject request) {
            request.insert("v", 2);
            request.insert("type", "confirmations");
            std::optional<QString> out;
            core.service->exchange(QString::fromUtf8(QJsonDocument(request).toJson()), LogDevice("Phone", "phone"), {}, &core.here,
                                   [&out](const QString& reply, bool) { out = reply; });
            return QTest::qWaitFor([&out] { return out.has_value(); }, 10000) ? QJsonDocument::fromJson(out->toUtf8()).object()
                                                                             : QJsonObject();
        };
        const auto rows = [&ask] { return ask({{"action", "list"}}).value("confirmations").toArray(); };
        for (int time = 0; time < 2; ++time) {
            const ConfirmationReport report = core.confirm(LogSource::Eqsl, records(two + none + stranger + fits));
            QVERIFY2(report.problem.isEmpty(), qPrintable(report.problem));
            QCOMPARE(rows().size(), 3);
        }
        QCOMPARE(core.head(), before + 1); // Only the one that fits.
        QCOMPARE(core.confirm(LogSource::Lotw, records(none)).noMatch.size(), 1); // Another service says it too.
        const QJsonArray list = rows();
        QCOMPARE(list.size(), 4);
        const QJsonObject lotw = list.at(0).toObject();
        QCOMPARE(lotw.value("service").toString(), "lotw");
        QCOMPARE(lotw.value("call").toString(), "DL9QXC");
        QCOMPARE(lotw.value("at").toString(), "2026-01-07T12:00:00Z");
        QCOMPARE(lotw.value("band").toString(), "40m");
        QCOMPARE(lotw.value("mode").toString(), "FT8");
        QCOMPARE(lotw.value("withStation").toInt(), 1);
        QVERIFY(!lotw.value("several").toBool(true));
        QCOMPARE(list.at(2).toObject().value("withStation").toInt(-1), 0); // The stranger.
        QVERIFY(list.at(3).toObject().value("several").toBool());

        // Hidden stays hidden when it comes again, and can be brought back.
        const QJsonValue id = list.at(2).toObject().value("id");
        QVERIFY(ask({{"action", "hide"}, {"id", id}}).value("ok").toBool());
        core.confirm(LogSource::Eqsl, records(stranger));
        QCOMPARE(rows().size(), 3);
        QVERIFY(ask({{"action", "hide"}, {"id", id}, {"hidden", false}}).value("ok").toBool());
        QCOMPARE(rows().size(), 4);

        // Once the contact is in the log it is no longer listed.
        ChangeSet set;
        set.opId = QUuid::createUuid();
        set.changes = {contact("G9QXA", "120000", {{"QSO_DATE", "20260106"}, {"MODE", "CW"}})};
        core.ask<ApplyResult>([set](LogbookStore& store) { return store.apply(set, kHere); });
        QCOMPARE(core.confirm(LogSource::Eqsl, records(stranger)).confirmed, 1);
        QCOMPARE(rows().size(), 3);
    }

    void thePanelListsWhatIsNotInTheLog()
    {
        Test::FakeLogbookAccess log;
        const auto one = [](int id, const char* call, bool several, int with) {
            return QJsonObject{{"id", id}, {"service", "eqsl"}, {"call", call}, {"at", "2026-01-05T12:00:00Z"}, {"band", "20m"},
                               {"mode", "FT8"}, {"several", several}, {"withStation", with}};
        };
        log.answer = {{"ok", true}, {"total", 2}, {"confirmations", QJsonArray{one(7, "DL9QXC", false, 1), one(8, "G9QXA", false, 0)}}};
        ConfirmationsPanel panel(&log);
        panel.resize(330, 400);
        panel.show();
        QVERIFY(log.asked.isEmpty());
        panel.findChild<QPushButton*>("confirmationsUnmatched")->click();
        QCOMPARE(log.asked.size(), 1);
        QCOMPARE(panel.unmatched().size(), 2);
        QCOMPARE(panel.unmatched().first().from, "eQSL");
        QCOMPARE(panel.unmatched().first().details, "2026-01-05 12:00 20m FT8");
        QTRY_COMPARE(panel.findChildren<QPushButton*>("unmatchedShow").size(), 2);
        QPushButton* near = nullptr;
        for (QPushButton* const show : panel.findChildren<QPushButton*>("unmatchedShow")) {
            if (show->accessibleName().endsWith("DL9QXC")) { near = show; }
            QCOMPARE(show->isEnabled(), show->accessibleName().endsWith("DL9QXC"));
            QVERIFY(!show->toolTip().isEmpty());
        }
        QVERIFY(near);
        QSignalSpy wanted(&panel, &ConfirmationsPanel::contactsWanted);
        near->click();
        QTRY_COMPARE(wanted.size(), 1);
        QCOMPARE(wanted.first().first().value<LogFilter>().text, "DL9QXC");
        for (QPushButton* const hide : panel.findChildren<QPushButton*>("unmatchedHide")) {
            if (hide->accessibleName().endsWith("G9QXA")) { hide->click(); }
        }
        QTRY_COMPARE(log.asked.size(), 3); // To hide it, and the list again.
        QCOMPARE(log.asked.at(1), (QJsonObject{{"type", "confirmations"}, {"action", "hide"}, {"id", 8}, {"hidden", true}}));
        QVERIFY(log.applied.isEmpty()); // The log does not change.
        // A Core that cannot say.
        log.answer = {{"ok", false}, {"reason", "This logbook does not know that request."}};
        panel.findChild<QPushButton*>("confirmationsAsk")->click();
        panel.findChild<QPushButton*>("confirmationsUnmatched")->click();
        QCOMPARE(log.asked.size(), 4);
    }

    void onlyTheThreeServicesConfirm()
    {
        Core core({contact("JA9QXD", "120000")});
        const ConfirmationReport report = core.confirm(LogSource::Wavelog, records(
            "<CALL:6>JA9QXD <QSO_DATE:8>20260105 <TIME_ON:6>120000 <BAND:3>20M <MODE:3>FT8 <EOR>"));
        QVERIFY(!report.problem.isEmpty());
        QCOMPARE(report.confirmed, 0);
    }

    void whoToAskIsWhatWouldCount()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("log.sqlite")));
        ChangeSet set;
        set.opId = QUuid::createUuid();
        set.changes = {
            contact("JA9QXD", "120000", {{"LOTW_QSL_RCVD", "Y"}}), contact("JA8QXE", "130000"), // Japan and zone 25 are done.
            contact("DL9QXC", "120000", {{"EQSL_QSL_RCVD", "Y"}, {"APP_QRZLOG_STATUS", "C"}}),  // These two do not count.
            contact("DL8QXC", "130000", {{"ADDRESS", "Alma\nBeispielweg 1\n12345 Musterstadt"}, {"NAME", "Alma"}, {"QSL_VIA", "bureau"}}),
            contact("K4QSH", "120000", {{"STATE", "GA"}, {"QSL_RCVD", "Y"}, {"CQZ", "5"}}),
            contact("K8QSH", "120000", {{"STATE", "OH"}, {"CQZ", "4"}}),
            contact("W3QSD", "120000", {{"STATE", "DC"}, {"CQZ", "5"}}),
            contact("W6QSH", "120000", {{"STATE", "ZZ"}, {"CQZ", "3"}}),
            // On 60m, which counts for neither a country nor a state.
            contact("OY1QXC", "120000", {{"BAND", "60m"}}), contact("K7QSH", "110000", {{"BAND", "60m"}, {"STATE", "UT"}, {"CQZ", "3"}})};
        QCOMPARE(store.apply(set).status, ApplyResult::Status::Applied);

        const auto words = [&store] {
            QStringList out;
            for (const CardToAsk& card : Confirmations::whoToAsk(store)) {
                out << QStringLiteral("%1 %2 %3%4").arg(card.name, card.contact.entry.call).arg(card.contacts).arg(card.asked ? " asked" : "");
            }
            return out;
        };
        // Germany brings zone 14 and Ohio brings zone 4. DC counts as Maryland.
        QCOMPARE(words(), (QStringList{"Fed. Rep. of Germany DL8QXC 2", "Maryland W3QSD 1", "Ohio K8QSH 1", "3 W6QSH 2"}));

        const LogContact alma = Confirmations::whoToAsk(store).first().contact;
        QVERIFY(Confirmations::hasAddress(alma));
        QCOMPARE(Confirmations::address(alma), "Alma\nDL8QXC\nBeispielweg 1\n12345 Musterstadt\nQSL by way of bureau");
        const LogContact ohio = Confirmations::whoToAsk(store).at(2).contact;
        QVERIFY(!Confirmations::hasAddress(ohio));
        QCOMPARE(Confirmations::address(ohio), "K8QSH\nUnited States\n(No street address in the log)");

        // Asked, and still not confirmed. A later contact does not take its place.
        ChangeSet asking;
        asking.opId = QUuid::createUuid();
        asking.changes = {Confirmations::asking(alma), contact("DL7QXC", "150000")};
        QCOMPARE(store.apply(asking).status, ApplyResult::Status::Applied);
        QCOMPARE(words().first(), "Fed. Rep. of Germany DL8QXC 3 asked");
        ChangeSet came;
        came.opId = QUuid::createUuid();
        came.changes = {{alma.uid, LogAction::Edit, 2, {{"QSL_RCVD", "Y"}}}};
        QCOMPARE(store.apply(came).status, ApplyResult::Status::Applied);
        QCOMPARE(words().first(), "Maryland W3QSD 1");
    }

    // Who to ask is no use without the callsign: the country gives way.
    void whoToAskShowsTheWholeCallsign_data()
    {
        QTest::addColumn<int>("hinting");
        QTest::newRow("as the computer draws") << int(QFont::PreferDefaultHinting);
        // Letters as wide as they were designed, not in whole pixels.
        QTest::newRow("parts of a pixel") << int(QFont::PreferNoHinting);
    }
    void whoToAskShowsTheWholeCallsign()
    {
        QFETCH(int, hinting);
        const QColor tone = QColor(QLatin1String(LogbookLook::kCallColour));
        // The callsign's ink, column by column, from its first to its last. A
        // name cut short ends in dots, which stand low and have little of it.
        const auto inked = [](const QImage& picture) {
            QVector<int> columns;
            for (int x = 0; x < picture.width(); ++x) {
                int ink = 0;
                for (int y = 0; y < picture.height(); ++y) {
                    const QColor at = picture.pixelColor(x, y);
                    // Its hue, however faint at an edge.
                    if (at.blue() > 90 && at.green() > 90 && at.red() < at.green() / 2) { ++ink; }
                }
                columns << ink;
            }
            while (!columns.isEmpty() && columns.first() == 0) { columns.removeFirst(); }
            while (!columns.isEmpty() && columns.last() == 0) { columns.removeLast(); }
            return columns;
        };
        const auto lastLetter = [](const QVector<int>& columns) {
            const QVector<int> last = columns.mid(columns.size() - std::min(7, int(columns.size())));
            return std::accumulate(last.cbegin(), last.cend(), 0);
        };
        for (const char* const call : {"DL1QSC", "DL1QRB", "DL1QTJ", "DL1QJJ", "SP5QRA/DL/QRP"}) {
            QTemporaryDir dir;
            Test::FakeLogbookAccess log;
            log.openLog(dir.filePath("log.sqlite"));
            ChangeSet set;
            set.changes = {contact(call, "120000", {{"DXCC", "230"}, {"COUNTRY", "Fed. Rep. of Germany"}})};
            log.apply(set, {});
            ConfirmationsPanel panel(&log);
            panel.resize(420, 500);
            panel.show();
            QTRY_COMPARE(panel.cards().size(), 1);
            QTableView* list = nullptr;
            for (QTableView* each : panel.findChildren<QTableView*>()) {
                if (each->isVisible() && each->model()->rowCount() == 1) { list = each; }
            }
            QVERIFY(list);
            // Without colored edges: where the computer draws those, the edges
            // of the country's white letters have the callsign's hue.
            QFont font = list->font();
            font.setStyleStrategy(QFont::NoSubpixelAntialias);
            font.setHintingPreference(QFont::HintingPreference(hinting));
            list->setFont(font);
            for (const int wide : {420, 330, 260, 240, 200}) {
                panel.resize(wide, 500);
                QCoreApplication::processEvents();
                const QRect row = list->visualRect(list->model()->index(0, 0));
                const QImage picture = list->viewport()->grab(QRect(row.left(), row.top(), row.width(), row.height() / 2)).toImage();
                QFont plain = list->font();
                plain.setPixelSize(13);
                QImage alone(QSize(200, 40) * picture.devicePixelRatio(), QImage::Format_ARGB32_Premultiplied);
                alone.setDevicePixelRatio(picture.devicePixelRatio());
                alone.fill(Qt::black);
                {
                    QPainter p(&alone);
                    p.setFont(plain);
                    p.setPen(tone);
                    p.drawText(QRect(10, 5, 180, 30), Qt::AlignLeft | Qt::AlignVCenter, QLatin1String(call));
                }
                const QVector<int> shown = inked(picture), whole = inked(alone);
                QVERIFY2(std::abs(shown.size() - whole.size()) <= 2 && std::abs(lastLetter(shown) - lastLetter(whole)) <= 8,
                         qPrintable(QStringLiteral("%1 at %2: %3 px, its end %4, not %5 and %6").arg(QLatin1String(call)).arg(wide)
                                        .arg(shown.size()).arg(lastLetter(shown)).arg(whole.size()).arg(lastLetter(whole))));
            }
        }
    }

    void askAllMarksTheCardsAndOffersTheAddresses()
    {
        QTemporaryDir dir;
        Test::FakeLogbookAccess log;
        log.openLog(dir.filePath("log.sqlite"));
        ChangeSet set;
        set.changes = {contact("DL9QXC", "120000", {{"ADDRESS", "Beispielweg 1"}, {"NAME", "<b>Alma</b>"}}), contact("JA9QXD", "130000")};
        log.apply(set, {});
        ConfirmationsPanel panel(&log);
        panel.resize(420, 500);
        panel.show();
        QTRY_COMPARE(panel.cards().size(), 2);
        auto* const all = panel.findChild<QPushButton*>("confirmationsAskAll");
        auto* const copy = panel.findChild<QPushButton*>("confirmationsCopy");
        QCOMPARE(all->text(), "Ask all 2");
        QVERIFY(!copy->isEnabled());
        all->click();
        QTRY_VERIFY(copy->isEnabled());
        QVERIFY(!all->isEnabled());
        QVERIFY(log.asked.isEmpty()); // Nothing was sent.
        QCOMPARE(log.applied.size(), 2);
        for (const ContactChange& change : log.applied.last().changes) {
            QCOMPARE(change.fields, (Fields{{"QSL_RCVD", "R"}}));
        }
        copy->click();
        const QString copied = QApplication::clipboard()->text();
        QVERIFY2(copied.contains("<b>Alma</b>\nDL9QXC\nBeispielweg 1\n"), qPrintable(copied));
        QVERIFY(copied.contains("JA9QXD\nJapan"));
        for (const QLabel* label : panel.findChildren<QLabel*>()) { QCOMPARE(label->textFormat(), Qt::PlainText); }
    }

    // The grid in the settings is that of home.
    void aCardFromAParkNeverSaysTheGridOfHome()
    {
        const auto facts = [](const char* more) {
            LogContact logged;
            const QByteArray adif = QByteArray("<CALL:6>K1ABCD<BAND:3>20m<MODE:3>SSB<QSO_DATE:8>20261220<TIME_ON:6>120000") + more + "<EOR>";
            logged.entry = AdifLog::parse(adif).value(0);
            return CardPicture::factsOf(logged, "W1QRA", "fn31pr");
        };
        const CardPicture::Facts home = facts("");
        QCOMPARE(home.call, "K1ABCD");
        QCOMPARE(home.myGrid, "FN31PR");
        for (const char* place : {"<MY_POTA_REF:7>US-9004", "<MY_SOTA_REF:10>W4C/QR-901", "<MY_SIG:4>POTA<MY_SIG_INFO:7>US-9004"}) {
            const CardPicture::Facts there = facts(place);
            QCOMPARE(there.myGrid, "");
            QCOMPARE(there.myCall, "W1QRA");
            QCOMPARE(there.myPlace, "United States");
            QVERIFY(there.home && home.home);
            QVERIFY(there.home->longitudeDeg != home.home->longitudeDeg); // The map has the middle of the country.
            QCOMPARE(facts((QByteArray(place) + "<MY_GRIDSQUARE:6>EM85aa").constData()).myGrid, "EM85AA");
        }
    }

    void theCardComesInThreeDesigns()
    {
        LogContact logged;
        logged.entry.call = "ja9qxd";
        logged.entry.name = "<h1>Alma</h1>\n" + QString(400, 'M');
        logged.entry.band = "20m";
        logged.entry.mode = "FT8";
        logged.entry.rstSent = "-05";
        logged.entry.timeOn = QDateTime(QDate(2026, 1, 5), QTime(12, 0), QTimeZone::utc());
        const CardPicture::Facts facts = CardPicture::factsOf(logged, "w1abc", "fn31pr");
        QCOMPARE(facts.myCall, "W1ABC");
        QCOMPARE(facts.myPlace, "United States");
        QCOMPARE(facts.myGrid, "FN31PR");
        QCOMPARE(facts.call, "JA9QXD");
        QVERIFY(facts.name.startsWith("<h1>Alma</h1> M")); // As it is written.
        QVERIFY(facts.home && facts.station);
        QTemporaryDir dir;
        QVector<QImage> pictures;
        for (const CardPicture::Design design : {CardPicture::Design::NightSky, CardPicture::Design::BeamMap, CardPicture::Design::Plain}) {
            const QString path = dir.filePath(QStringLiteral("card-%1.png").arg(int(design)));
            QString problem;
            QVERIFY2(CardPicture::save(CardPicture::draw(design, facts), path, &problem), qPrintable(problem));
            const QImage read(path, "PNG");
            QCOMPARE(read.size(), QSize(1650, 1050));
            QVERIFY(!pictures.contains(read));
            pictures.append(read);
        }
        QVERIFY(!CardPicture::save(pictures.first(), dir.filePath("nowhere/card.png"), nullptr));
        // Nothing is known, and a card can still be drawn.
        QCOMPARE(CardPicture::draw(CardPicture::Design::BeamMap, CardPicture::factsOf({}, {}, {})).size(), QSize(1650, 1050));
    }
};

QTEST_MAIN(TestConfirmations)
#include "tst_confirmations.moc"
