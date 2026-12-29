// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original paired Core test, no hardware.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include "MultiDeviceHarness.h"
#include "core/AppSettings.h"
#include "core/accessories/WaveNodeUsb.h"

namespace NereusSDR {
namespace {
const QString kSerial = QStringLiteral("WN200123");
const QString kVersion = QStringLiteral("waveNodeUsbVersion");

class OneMeter final : public WaveNodeInput {
public:
    Fault scan(QList<Device>* found) override
    {
        *found = {{kUsbId, kSerial, 1}};
        return Fault::None;
    }
    Fault open(const Device&) override { return Fault::None; }
    bool read(QByteArray*) override { return true; }
    void close() override {}
    int pollMs() const override { return 50; }
};
} // namespace

class WaveNodeUsbStationTest : public QObject {
    Q_OBJECT

    static QJsonObject meter(const QJsonObject& response)
    {
        SessionMessage result;
        if (!SessionMessages::decode(QJsonDocument(response).toJson(QJsonDocument::Compact), &result)
            || result.updates.size() != 1) {
            return {};
        }
        return QJsonDocument::fromJson(result.updates.first().value.toString().toUtf8()).object();
    }

private slots:
    void init() { AppSettings::instance().remove(QStringLiteral("WaveNodeUsb/Device")); }

    void pairedDevicePicksTheMeter()
    {
        Core core;
        new WaveNodeUsb(core.model.get(), std::make_unique<OneMeter>());
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        auto requested = kHolder;
        requested.insert(QByteArrayLiteral("waveNodeUsb"), 1);
        auto* declared = core.signIn(a, requested);
        auto* older = core.signIn(b);
        QVERIFY(admitted(declared) && admitted(older));
        QCOMPARE(capability(declared->received(), kVersion), 1);
        QVERIFY(!capability(older->received(), kVersion).has_value());
        const auto ask = [&](auto* who, const QString& request) {
            return core.invoke(who, "waveNode.meter", {utf8("request", request)});
        };
        const QString read = QStringLiteral(R"({"action":"read"})");
        QVERIFY(!ask(older, read).value("accepted").toBool());
        QVERIFY(!ask(declared, QStringLiteral(R"({"action":"write"})")).value("accepted").toBool());
        QVERIFY(!core.invoke(declared, "waveNode.meter").value("accepted").toBool());
        QCOMPARE(meter(ask(declared, read)).value("device").toString(), QString());
        const auto chosen = ask(declared, QStringLiteral(R"({"action":"select","device":"%1"})").arg(kSerial));
        QVERIFY(chosen.value("accepted").toBool());
        QCOMPARE(meter(chosen).value("device").toString(), kSerial);
        // The Core keeps the choice.
        QCOMPARE(AppSettings::instance().value(QStringLiteral("WaveNodeUsb/Device")).toString(), kSerial);
        QTRY_VERIFY(core.model->findChild<WaveNodeUsb*>()->reading());
    }

    void coreWithoutUsbOffersNothing()
    {
        Core core;
        new WaveNodeUsb(core.model.get(), nullptr);
        Device a;
        core.pair(a);
        auto requested = kHolder;
        requested.insert(QByteArrayLiteral("waveNodeUsb"), 1);
        auto* window = core.signIn(a, requested);
        QVERIFY(admitted(window));
        QVERIFY(!capability(window->received(), kVersion).has_value());
    }

    void capabilityStrictness()
    {
        StationCapabilities caps;
        caps.waveNodeUsbVersion = 1;
        const auto updates = caps.toUpdates();
        QCOMPARE(StationCapabilities::fromUpdates(updates).waveNodeUsbVersion, 1);
        auto duplicate = updates;
        duplicate.append({0, "waveNodeUsbVersion", MirrorWireKind::Int64, qlonglong(1)});
        QCOMPARE(StationCapabilities::fromUpdates(duplicate).waveNodeUsbVersion, 0);
        caps.waveNodeUsbVersion = 2;
        QCOMPARE(StationCapabilities::fromUpdates(caps.toUpdates()).waveNodeUsbVersion, 0);
    }
};
} // namespace NereusSDR

QTEST_MAIN(NereusSDR::WaveNodeUsbStationTest)
#include "tst_wavenode_usb_station.moc"
