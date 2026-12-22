// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of two devices and a Core at odds.
//
// Runs tests/data/logbook/merge-cases.json, which describes itself. The Swift
// client runs the same file.
#include "LogbookDevices.h"

#include <QJsonArray>

using namespace NereusSDR;
using namespace NereusSDR::Test;
using Status = ApplyResult::Status;

namespace {

QMap<QString, QString> fieldsOf(const QJsonObject& json)
{
    QMap<QString, QString> out;
    for (auto it = json.constBegin(); it != json.constEnd(); ++it) { out.insert(it.key(), it.value().toString()); }
    return out;
}

} // namespace

class TestLogbookMerge : public QObject {
    Q_OBJECT
private slots:
    void cases_data()
    {
        QTest::addColumn<QJsonObject>("item");
        QTest::addColumn<QJsonObject>("result");
        QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/merge-cases.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonArray all = QJsonDocument::fromJson(file.readAll()).object().value("cases").toArray();
        QVERIFY(all.size() >= 9);
        for (const QJsonValue& item : all) {
            int number = 0;
            for (const QJsonValue& result : item["results"].toArray()) {
                QTest::addRow("%s, %d", qPrintable(item["name"].toString()), ++number) << item.toObject() << result.toObject();
            }
        }
    }

    void cases()
    {
        QFETCH(QJsonObject, item);
        QFETCH(QJsonObject, result);
        LogbookCore core;
        std::map<QString, std::unique_ptr<LogbookDevice>> devices;
        QMap<QString, QUuid> contacts;
        QMap<QString, QUuid> groups;
        QVector<ContactChange> start;
        const QJsonObject first = item.value("start").toObject();
        for (auto it = first.constBegin(); it != first.constEnd(); ++it) {
            contacts.insert(it.key(), QUuid::createUuid());
            start.append({contacts.value(it.key()), LogAction::Add, 0, fieldsOf(it.value().toObject())});
        }
        if (!start.isEmpty()) { QCOMPARE(core.apply(logbookSet(start)).status, Status::Applied); }
        for (const char* name : {"a", "b"}) {
            auto& device = devices[name] = std::make_unique<LogbookDevice>(core, "Device " + QString(name));
            device->open();
            QVERIFY(device->connect());
            QVERIFY(device->inStep());
        }
        for (const QJsonValue& name : item.value("offline").toArray()) { devices.at(name.toString())->disconnect(); }
        const auto connected = [&] {
            // Twice: the first may have been in step before the second sent its own.
            for (int round = 0; round < 2; ++round) {
                for (const auto& [name, device] : devices) {
                    if (device->log->state() == LogbookAccess::State::Ready && !device->inStep()) { return false; }
                }
            }
            return true;
        };

        const auto run = [&](const QJsonArray& steps) {
            for (const QJsonValue& step : steps) {
                LogbookDevice& device = *devices.at(step["device"].toString());
                const QString what = step["do"].toString();
                if (what == "answer") {
                    const auto open = inLog<QVector<LogQuestion>>(*device.log->log(), [](LogbookStore& store) { return store.openQuestions(); });
                    QCOMPARE(open.size(), 1);
                    const QJsonObject request{{"type", "answer"}, {"question", open.first().id.toString(QUuid::WithoutBraces)},
                                              {"choice", step["choice"]}};
                    const QJsonObject answer = device.ask(request);
                    QVERIFY2(answer.value("ok").toBool(), qPrintable(answer.value("reason").toString()));
                    QVERIFY(device.ask(request).value("ok").toBool()); // The answer was lost, and it is sent again.
                    QVERIFY(connected());
                    groups.insert("answer", inLog<QVector<LogGroup>>(*device.log->log(), [](LogbookStore& store) {
                        return store.groups(0, 1);
                    }).value(0).groupId);
                } else if (what == "undo") {
                    const QUuid group = groups.value(step["undo"].toString());
                    const auto rows = inLog<QVector<LogGroup>>(*device.log->log(), [](LogbookStore& store) { return store.groups(0, 50); });
                    for (const LogGroup& row : rows) {
                        if (row.groupId == group) { QCOMPARE(row.cannotUndo, QString()); }
                    }
                    const ApplyResult undone = device.undo(group);
                    QVERIFY2(undone.status == Status::Applied, qPrintable(undone.reason));
                } else {
                    const QString name = step["contact"].toString();
                    if (what == "add") { contacts.insert(name, QUuid::createUuid()); }
                    const QUuid uid = contacts.value(name);
                    const auto held = inLog<std::optional<LogContact>>(*device.log->log(), [uid](LogbookStore& store) { return store.contact(uid); });
                    const ChangeSet set = logbookSet({{uid, *LogbookStore::actionNamed(what), held ? held->rev : 0, fieldsOf(step["fields"].toObject())}}, what);
                    const ApplyResult applied = device.apply(set);
                    QVERIFY2(applied.status == Status::Applied, qPrintable(applied.reason));
                    groups.insert(step["name"].toString(), set.opId);
                }
                QVERIFY(connected());
            }
        };
        run(item.value("steps").toArray());
        if (QTest::currentTestFailed()) { return; }
        for (const QJsonValue& name : result.value("connect").toArray()) {
            QVERIFY(devices.at(name.toString())->connect());
            QVERIFY(QTest::qWaitFor([&] { return devices.at(name.toString())->log->state() == LogbookAccess::State::Ready; }, kLogbookWaitMs));
            QVERIFY(connected());
        }
        run(result.value("after").toArray());
        if (QTest::currentTestFailed()) { return; }

        const QJsonObject expect = result.value("expect").toObject();
        std::map<QString, LogbookWorker*> logs{{"the Core", core.logbook.worker()}};
        for (const auto& [name, device] : devices) { logs[name] = device->log->log(); }
        for (const auto& [where, log] : logs) {
            const int questions = expect.value("questions").toInt();
            const auto open = [log = log] { return inLog<int>(*log, [](LogbookStore& store) { return store.openQuestionCount(); }); };
            QTRY_COMPARE_WITH_TIMEOUT(open(), questions, kLogbookWaitMs);
            const QJsonObject wanted = expect.value("contacts").toObject();
            for (auto it = wanted.constBegin(); it != wanted.constEnd(); ++it) {
                const QUuid uid = contacts.value(it.key());
                const auto held = inLog<std::optional<LogContact>>(*log, [uid](LogbookStore& store) { return store.contact(uid); });
                QVERIFY2(held, qPrintable(where + ' ' + it.key()));
                QCOMPARE(held->deletedAt.isValid(), it.value().toObject().value("deleted").toBool());
                const auto fields = fieldsOf(it.value().toObject().value("fields").toObject());
                for (auto field = fields.cbegin(); field != fields.cend(); ++field) { QCOMPARE(held->field(field.key()), field.value()); }
                for (const QJsonValue& name : it.value().toObject().value("without").toArray()) { QCOMPARE(held->field(name.toString()), QString()); }
            }
            const auto historyOf = [&, log = log](const QString& name) {
                return inLog<QVector<LogChange>>(*log, [uid = contacts.value(name)](LogbookStore& store) { return store.historyOf(uid); });
            };
            const QJsonObject history = expect.value("history").toObject();
            for (auto it = history.constBegin(); it != history.constEnd(); ++it) {
                // A device that joined later has no history from before that.
                const QJsonObject details = it.value().toObject();
                for (auto detail = details.constBegin(); detail != details.constEnd(); ++detail) {
                    QStringList values;
                    for (const LogChange& change : historyOf(it.key())) {
                        const auto value = change.fields.constFind(detail.key());
                        if (value == change.fields.constEnd()) { continue; }
                        if (values.isEmpty() && !value->first.isEmpty()) { values << value->first; }
                        values << value->second;
                    }
                    QCOMPARE(values, detail.value().toVariant().toStringList());
                }
            }
            const QJsonObject says = expect.value("says").toObject();
            for (auto it = says.constBegin(); it != says.constEnd(); ++it) {
                bool found = false;
                for (const LogChange& change : historyOf(it.key())) { found = found || change.title == it.value().toString(); }
                QVERIFY2(found, qPrintable(where));
            }
        }
        // It is not asked again when the log is opened again.
        LogbookStore again;
        QVERIFY(again.open(core.logPath));
        QCOMPARE(again.openQuestionCount(), expect.value("questions").toInt());
    }
};

QTEST_MAIN(TestLogbookMerge)
#include "tst_logbook_merge.moc"
