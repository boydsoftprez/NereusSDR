// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original paired station test, no hardware.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "MultiDeviceHarness.h"
#include "core/accessories/HfAutoMonitor.h"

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
    }
};
} // namespace NereusSDR

QTEST_MAIN(NereusSDR::HfAutoStationTest)
#include "tst_hf_auto_station.moc"
