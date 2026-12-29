// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original paired station test, no hardware.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "MultiDeviceHarness.h"
#include "core/accessories/HfAutoControl.h"
#include "core/accessories/HfAutoMonitor.h"

#include <QBuffer>

namespace NereusSDR {
class HfAutoStationTest : public QObject {
    Q_OBJECT
private slots:
    void optInReadOnly()
    {
        Core core;
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        auto* input = core.model->findChild<HfAutoMonitor*>();
        QVERIFY(input);
        QVERIFY(!input->serving());
        // Simulate only the owner-selected station port, never a test device.
        input->m_source = HfAutoMonitor::Source::Desktop;
        input->m_serveStation = true;
        auto requested = kHolder;
        requested.insert(QByteArrayLiteral("hfAuto"), 1);
        auto* declared = core.signIn(a, requested);
        auto* legacy = core.signIn(b);
        QVERIFY(admitted(declared) && admitted(legacy));
        const QString version = QStringLiteral("hfAutoVersion");
        QCOMPARE(capability(declared->received(), version), 1);
        QVERIFY(!capability(legacy->received(), version).has_value());
        QVERIFY(!core.invoke(legacy, "hfAuto.read").value("accepted").toBool());
        QVERIFY(!core.invoke(declared, "hfAuto.read", {int64("port", 1)}).value("accepted").toBool());
        const QByteArray frame = QByteArray::fromHex("77013764000400802a007ec1");
        input->receive(frame);
        const auto response = core.invoke(declared, "hfAuto.read");
        QVERIFY(response.value("accepted").toBool());
        SessionMessage result;
        QVERIFY(SessionMessages::decode(QJsonDocument(response).toJson(QJsonDocument::Compact), &result));
        QCOMPARE(result.updates.size(), 1);
        QCOMPARE(result.updates.first().name, QByteArrayLiteral("frame"));
        HfAutoMonitor client;
        client.offerCore(true);
        client.chooseCore();
        QVERIFY(client.beginRequest(result.commandId));
        client.acceptReply(result.commandId, result.updates.first().value.toString());
        QVERIFY(client.report());
        QCOMPARE(client.m_stream.frame(), frame);
        input->demo();
        QVERIFY(!core.invoke(declared, "hfAuto.read").value("accepted").toBool());
    }

    void tokenSessionHasNoAccess()
    {
        Core core(true);
        auto* input = core.model->findChild<HfAutoMonitor*>();
        QVERIFY(input);
        input->m_source = HfAutoMonitor::Source::Desktop;
        input->m_serveStation = true;
        auto requested = kHolder;
        requested.insert(QByteArrayLiteral("hfAuto"), 1);
        auto* token = core.tokenSignIn(requested);
        QVERIFY(admitted(token));
        QVERIFY(!capability(token->received(), QStringLiteral("hfAutoVersion")).has_value());
        const auto result = core.invoke(token, "hfAuto.read");
        QVERIFY(!result.isEmpty());
        QVERIFY(!result.value("accepted").toBool());
    }

    void pairedDeviceWorksTheTuner()
    {
        Core core;
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        auto* input = core.model->findChild<HfAutoMonitor*>();
        QVERIFY(input);
        QBuffer port;
        QVERIFY(port.open(QIODevice::ReadWrite));
        input->m_source = HfAutoMonitor::Source::Desktop;
        input->m_serveStation = true;
        input->receive(QByteArray::fromHex("77013764000400802a007ec1"));
        auto requested = kHolder;
        requested.insert(QByteArrayLiteral("hfAuto"), 1);
        auto* older = core.signIn(b, requested);
        requested.insert(QByteArrayLiteral("hfAutoControl"), 1);
        auto* window = core.signIn(a, requested);
        QVERIFY(admitted(window) && admitted(older));
        const QString version = QStringLiteral("hfAutoControlVersion");
        QCOMPARE(capability(window->received(), version), 1);
        QVERIFY(!capability(older->received(), version).has_value());
        const auto ask = [&](auto* who, const char* request) {
            return core.invoke(who, "hfAuto.control", {utf8("request", QString::fromLatin1(request))});
        };
        const auto state = [](const QJsonObject& response) {
            SessionMessage result;
            SessionMessages::decode(QJsonDocument(response).toJson(QJsonDocument::Compact), &result);
            return result.updates.size() == 1
                ? QJsonDocument::fromJson(result.updates.first().value.toString().toUtf8()).object() : QJsonObject{};
        };
        const char* antenna = R"({"action":"send","command":"antenna3"})";
        QVERIFY(!ask(older, antenna).value("accepted").toBool());
        QVERIFY(!ask(window, R"({"action":"send","command":"manual"})").value("accepted").toBool());
        // Not allowed on the Core: taken, refused in words, nothing sent.
        auto reply = state(ask(window, antenna));
        QVERIFY(!reply.value("allowed").toBool(true));
        QVERIFY(reply.value("refusal").toString().contains(QStringLiteral("Allow control")));
        QVERIFY(port.data().isEmpty());
        input->control()->attach(&port);
        QVERIFY(port.data().isEmpty());
        reply = state(ask(window, antenna));
        QVERIFY(reply.value("allowed").toBool());
        QVERIFY(reply.value("status").toString().startsWith(QStringLiteral("Waiting")));
        QCOMPARE(port.data().toHex(), QByteArray("7a330053"));

        // What a window makes of it.
        HfAutoMonitor client;
        client.offerCore(true);
        client.chooseCore();
        auto* buttons = client.control();
        QCOMPARE(buttons->view().refusal, QStringLiteral("Update the Core to control its tuner."));
        buttons->offerCore(true);
        QVERIFY(!buttons->view().refusal.isEmpty());
        QVERIFY(buttons->beginRequest(5));
        buttons->acceptReply(4, QString::fromUtf8(QJsonDocument(reply).toJson()));
        QVERIFY(!buttons->view().allowed);
        buttons->acceptReply(5, QString::fromUtf8(QJsonDocument(reply).toJson()));
        QVERIFY(buttons->view().allowed && buttons->view().refusal.isEmpty());
        QSignalSpy requests(buttons, &HfAutoControl::requestCore);
        QVERIFY(buttons->send(HfAutoControl::Command::Antenna3));
        QCOMPARE(requests.size(), 1);
        QCOMPARE(QJsonDocument::fromJson(requests.at(0).at(0).toString().toUtf8()),
                 QJsonDocument::fromJson(antenna));
        input->stop();
    }

    void capabilityStrictness()
    {
        StationCapabilities caps;
        caps.hfAutoVersion = 1;
        const auto updates = caps.toUpdates();
        QCOMPARE(StationCapabilities::fromUpdates(updates).hfAutoVersion, 1);
        auto duplicate = updates;
        duplicate.append({0, "hfAutoVersion", MirrorWireKind::Int64, qlonglong(1)});
        QCOMPARE(StationCapabilities::fromUpdates(duplicate).hfAutoVersion, 0);
        caps.hfAutoVersion = 2;
        QCOMPARE(StationCapabilities::fromUpdates(caps.toUpdates()).hfAutoVersion, 0);
        caps.hfAutoControlVersion = 1;
        QCOMPARE(StationCapabilities::fromUpdates(caps.toUpdates()).hfAutoControlVersion, 1);
        caps.hfAutoControlVersion = 2;
        QCOMPARE(StationCapabilities::fromUpdates(caps.toUpdates()).hfAutoControlVersion, 0);
    }
};
} // namespace NereusSDR

QTEST_MAIN(NereusSDR::HfAutoStationTest)
#include "tst_hf_auto_station.moc"
