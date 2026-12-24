// SPDX-License-Identifier: GPL-3.0-or-later
// =================================================================
// tests/tst_usb_bcd_output.cpp  (NereusSDR)
// Ported from Thetis source:
//   Project Files/Source/Console/CAT/UsbBCDCable.cs, original licence below
// =================================================================
// Modification history (NereusSDR):
//   2026-12-08 — Sigi (DH1KLM), band table regression cases (#860).
//   2026-12-12 — J.J. Boyd (KG4VCF), assisted by OpenAI Codex. Adapted
//                 for local and paired Core use on Windows, macOS and
//                 Linux. Restored the source notice and provenance.
//   2026-12-22 — Transverters (VHF0-VHF13): they have no code. J.J. Boyd
//                 (KG4VCF), AI-assisted via Claude Code.
// =================================================================
//=================================================================
// UsbBCDCable.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2010-2023  Doug Wigley
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//

#include "ExpiredAccessibleCells.h"
#include "MultiDeviceHarness.h"
#include "core/OcMatrix.h"
#include "core/accessories/UsbBcdOutput.h"
#include "core/security/ClientDeviceIdentity.h"
#include "core/session/StationClient.h"
#include "core/settings/SettingsProxy.h"
#include "core/settings/SettingsScope.h"
#include "gui/setup/hardware/OcOutputsHfTab.h"
#include <QCheckBox>
#include <QComboBox>
#include "models/Band.h"
#include <QtTest>

using namespace NereusSDR;

namespace {

struct Probe {
    bool driver{true};
    bool permitted{true};
    bool live{true};
    int scans{0};
    int attempts{0};
    int closes{0};
    QString openSerial;
    QStringList devices{"A1", "B2"};
    QList<int> writes;
};

struct FakeFtdi final : UsbBcdOutput::Driver {
    explicit FakeFtdi(Probe& state) : p(state) {}
    bool available() override { return p.driver; }
    QStringList devices() override
    {
        ++p.scans;
        return p.driver ? p.devices : QStringList{};
    }
    bool open(const QString& serial) override
    {
        ++p.attempts;
        if (!p.permitted || p.devices.count(serial) != 1) { return false; }
        p.openSerial = serial;
        return true;
    }
    void close() override
    {
        ++p.closes;
        p.openSerial.clear();
    }
    bool connected() override { return p.live && !p.openSerial.isEmpty(); }
    bool write(quint8 value) override
    {
        if (!connected()) { return false; }
        p.writes.append(value);
        return true;
    }
    Probe& p;
};

const QByteArray kFirstStation(32, 'a');

} // namespace

class TestUsbBcdOutput : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    // From Thetis UsbBCDCable.cs:381-462 [v2.10.3.15]
    void thetisBandTable()
    {
        const QList<Band> bands{Band::Band160m, Band::Band80m, Band::Band40m, Band::Band30m,
            Band::Band20m, Band::Band17m, Band::Band15m, Band::Band12m, Band::Band10m, Band::Band6m};
        for (qsizetype i = 0; i < bands.size(); ++i) {
            QCOMPARE(UsbBcdOutput::bandCode(bands.at(i)), quint8(i + 1));
        }
        for (const Band band : {Band::Band60m, Band::Band2m, Band::GEN, Band::WWV, Band::XVTR, Band::Band49m}) {
            QCOMPARE(UsbBcdOutput::bandCode(band), quint8(0));
        }
        // The table has no code for a transverter.
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            QCOMPARE(UsbBcdOutput::bandCode(bandForTransverterSlot(slot)), quint8(0));
        }
    }

    void controlsRequireExactlyOneProvider()
    {
        RadioModel radio;
        OcMatrix matrix;
        {
            OcOutputsHfTab tab(&radio, &matrix);
            auto* group = tab.findChild<QWidget*>("ocUsbBcdGroup");
            QVERIFY(group && group->isHidden());
            QVERIFY(radio.findChildren<UsbBcdOutput*>().isEmpty());
        }
        Probe probe;
        UsbBcdOutput output(&radio, std::make_unique<FakeFtdi>(probe));
        OcOutputsHfTab tab(&radio, &matrix);
        auto* group = tab.findChild<QWidget*>("ocUsbBcdGroup");
        auto* location = tab.findChild<QComboBox*>("usbBcdLocation");
        QVERIFY(group && !group->isHidden());
        QVERIFY(location && location->isHidden());
        QCOMPARE(radio.findChildren<UsbBcdOutput*>().size(), 1);
        QCOMPARE(probe.scans, 0);
        QCOMPARE(probe.attempts, 0);
    }

    // 2026-12-24: keying with Setup open crashed. The lists were filled again
    // on every key and unkey, and with accessibility on their old cells were
    // already gone.
    void listsSurviveKeyingWithAccessibilityOn()
    {
        ExpiredAccessibleCells::ActiveScope accessibility;
        RadioModel radio(RadioModel::Role::Remote);
        QVERIFY(radio.addSliceWithStationId(0) >= 0);
        radio.setStationConnectionState(ConnectionState::Connected);
        Probe p;
        UsbBcdOutput output(&radio, std::make_unique<FakeFtdi>(p));
        output.setSession(kFirstStation, false);
        QVERIFY(output.configure(false, {true, {}, 0}));
        OcMatrix matrix;
        OcOutputsHfTab tab(&radio, &matrix);
        auto* const source = tab.findChild<QComboBox*>("usbBcdSource");
        auto* const adapter = tab.findChild<QComboBox*>("usbBcdSerial");
        QVERIFY(source && adapter);
        QCOMPARE(source->count(), 2);
        QCOMPARE(adapter->count(), 3);

        QVERIFY(ExpiredAccessibleCells::expire(source->view()) > 0);
        QVERIFY(ExpiredAccessibleCells::expire(adapter->view()) > 0);
        QSignalSpy changed(&output, &UsbBcdOutput::changed);
        QSignalSpy sourceRows(source->model(), &QAbstractItemModel::rowsRemoved);
        QSignalSpy adapterRows(adapter->model(), &QAbstractItemModel::rowsRemoved);
        for (const bool keyed : {true, false}) {
            QVERIFY(radio.applyMirroredValue("transmitting", keyed).isEmpty());
            QCOMPARE(source->isEnabled(), !keyed);
        }
        QVERIFY(changed.count() >= 2);
        // Same lists, so nothing was filled again.
        QCOMPARE(sourceRows.count(), 0);
        QCOMPARE(adapterRows.count(), 0);

        // New rows are.
        QVERIFY(radio.addSliceWithStationId(2) >= 0);
        QCOMPARE(source->count(), 3);
        QCOMPARE(source->currentData().toInt(), 0);
        // An assistive client reads them.
        QAccessibleInterface* const list = QAccessible::queryAccessibleInterface(source->view());
        QVERIFY(list && list->childCount() == 3 && list->child(2));
        QCOMPARE(list->child(2)->text(QAccessible::Name), source->itemText(2));

        QVERIFY(ExpiredAccessibleCells::expire(source->view()) > 0);
        radio.removeSliceWithStationId(2);
        QCOMPARE(source->count(), 2);
    }

    void receiverSelectionAndOnAirHold()
    {
        RadioModel radio(RadioModel::Role::Remote);
        QVERIFY(radio.addSliceWithStationId(0) >= 0);
        QVERIFY(radio.addSliceWithStationId(2) >= 0);
        radio.setStationConnectionState(ConnectionState::Connected);
        auto* a = radio.sliceById(0);
        auto* c = radio.sliceById(2);
        QVERIFY(a && c);
        QVERIFY(a->applyStationFrequency(7'100'000));
        QVERIFY(c->applyStationFrequency(14'100'000));
        Probe p;
        UsbBcdOutput output(&radio, std::make_unique<FakeFtdi>(p));
        output.setSession(kFirstStation, false);
        QVERIFY(!output.available(true));
        QVERIFY(!output.configure(true, {true, {}, 0}));
        output.query(false, true);
        QCOMPARE(p.scans, 0);
        QVERIFY(!output.configure(false, {true, "A1", 0}));
        QVERIFY(output.configure(false, {true, {}, 0}));
        QCOMPARE(p.scans, 1);
        QCOMPARE(p.attempts, 0);
        QVERIFY(output.configure(false, {true, "A1", 0}));
        QCOMPARE(p.writes, QList<int>{3});
        QVERIFY(!output.configure(false, {true, "A1", 1}));
        QVERIFY(output.configure(false, {true, "A1", 2}));
        QCOMPARE(p.writes, (QList<int>{3, 5}));
        a->setTxSlice(false);
        c->setTxSlice(true);
        QVERIFY(output.configure(false, {true, "A1", -1}));
        QCOMPARE(p.writes.size(), 2);

        QVERIFY(radio.applyMirroredValue("transmitting", true).isEmpty());
        QVERIFY(output.held());
        QVERIFY(!output.configure(false, {true, "B2", 2}));
        QVERIFY(!output.configure(false, {false, {}, 0}));
        c->setTxSlice(false);
        a->setTxSlice(true);
        QVERIFY(a->applyStationFrequency(3'865'000));
        QCOMPARE(p.closes, 0);
        QCOMPARE(p.writes.size(), 2);
        QVERIFY(radio.applyMirroredValue("transmitting", false).isEmpty());
        QCOMPARE(p.writes, (QList<int>{3, 5, 2}));
        QVERIFY(output.configure(false, {true, "B2", 2}));
        QCOMPARE(p.openSerial, QStringLiteral("B2"));
        QCOMPARE(p.closes, 1);
        radio.removeSliceWithStationId(2);
        QVERIFY(p.openSerial.isEmpty());
        QCOMPARE(p.closes, 2);
        QCOMPARE(output.view(false).selection.source, 2);
    }

    void localSelectionIsPairedStationScopedAndClearsOnDisconnect()
    {
        auto& settings = AppSettings::instance();
        settings.setValue("hardware/oc/usbBcd/Enabled", "True");
        settings.setValue("hardware/oc/usbBcd/Serial", "A1");
        RadioModel radio(RadioModel::Role::Remote);
        QVERIFY(radio.addSliceWithStationId(0) >= 0);
        radio.setStationConnectionState(ConnectionState::Connected);
        Probe p;
        {
            UsbBcdOutput output(&radio, std::make_unique<FakeFtdi>(p));
            output.setSession({}, true);
            QVERIFY(!output.available(false));
            QVERIFY(!output.available(true));
            output.setSession(kFirstStation, true);
            QVERIFY(!output.view(false).selection.enabled);
            QCOMPARE(p.attempts, 0);
            QVERIFY(output.configure(false, {true, {}, 0}));
            QVERIFY(output.configure(false, {true, "A1", 0}));
            const QString key = QStringLiteral("UsbBcd/Desktop/%1/Serial")
                .arg(QString::fromLatin1(kFirstStation.toHex()));
            QCOMPARE(classifySettingsKey(key), SettingsScope::OperatorLocal);
            QCOMPARE(settings.value(key).toString(), QStringLiteral("A1"));
            QVERIFY(settings.value("UsbBcd/Core/Serial").toString().isEmpty());
            output.setSession(kFirstStation, false);
            QCOMPARE(p.closes, 0);
            QVERIFY(!output.available(true));
            radio.setStationConnectionState(ConnectionState::Disconnected);
            QCOMPARE(p.closes, 1);
            radio.setStationConnectionState(ConnectionState::Connected);
            QCOMPARE(p.attempts, 2);
            output.setSession({}, false);
            QCOMPARE(p.closes, 2);
            output.setSession(QByteArray(32, 'b'), true);
            QVERIFY(!output.view(false).selection.enabled);
            QCOMPARE(p.attempts, 2);
            output.setSession(kFirstStation, true);
            QCOMPARE(p.openSerial, QStringLiteral("A1"));
            QCOMPARE(p.attempts, 3);
        }
        QCOMPARE(p.closes, 3);
    }

    void malformedSavedSelectionNeverOpensAdapter()
    {
        RadioModel radio(RadioModel::Role::Remote);
        QVERIFY(radio.addSliceWithStationId(0) >= 0);
        radio.setStationConnectionState(ConnectionState::Connected);
        auto& settings = AppSettings::instance();
        const QString key = QStringLiteral("UsbBcd/Desktop/%1/").arg(QString::fromLatin1(kFirstStation.toHex()));
        const auto check = [&](const QString& enabled, const QString& serial, const QString& source) {
            settings.setValue(key + "Enabled", enabled);
            settings.setValue(key + "Serial", serial);
            settings.setValue(key + "Source", source);
            Probe p;
            UsbBcdOutput output(&radio, std::make_unique<FakeFtdi>(p));
            output.setSession(kFirstStation, true);
            QVERIFY(!output.view(false).selection.enabled);
            QVERIFY(output.view(false).selection.serial.isEmpty());
            QCOMPARE(p.scans, 0);
            QCOMPARE(p.attempts, 0);
        };
        check("invalid", "A1", "0");
        check("True", "A1", "not a slice");
        check("True", "A1", "-2");
        check("True", "  ", "0");
    }

    void accessFailuresDoNotSelectAnotherAdapter()
    {
        RadioModel radio(RadioModel::Role::Remote);
        QVERIFY(radio.addSliceWithStationId(0) >= 0);
        radio.setStationConnectionState(ConnectionState::Connected);
        Probe p;
        p.driver = false;
        UsbBcdOutput output(&radio, std::make_unique<FakeFtdi>(p));
        output.setSession(kFirstStation, true);
        QVERIFY(output.configure(false, {true, {}, 0}));
        QVERIFY(output.view(false).status.contains("unavailable"));
        QVERIFY(output.configure(false, {false, {}, 0}));
        p.driver = true;
        p.devices.append("A1");
        QVERIFY(output.configure(false, {true, {}, 0}));
        QVERIFY(!output.configure(false, {true, "A1", 0}));
        QCOMPARE(p.attempts, 0);
        p.permitted = false;
        QVERIFY(output.configure(false, {true, "B2", 0}));
        QCOMPARE(p.attempts, 1);
        QVERIFY(output.view(false).status.contains("access"));
        QCOMPARE(p.writes.size(), 0);
        p.permitted = true;
        QTRY_COMPARE_WITH_TIMEOUT(p.openSerial, QStringLiteral("B2"), 5000);
        p.live = false;
        QTRY_VERIFY_WITH_TIMEOUT(p.openSerial.isEmpty(), 5000);
        QVERIFY(output.view(false).status.contains("stopped responding"));
        p.devices.removeAll("B2");
        p.live = true;
        QTRY_VERIFY_WITH_TIMEOUT(p.attempts >= 3, 5000);
        QVERIFY(p.openSerial.isEmpty());
        QCOMPARE(p.writes.size(), 1);
        p.devices.append("B2");
        QTRY_COMPARE_WITH_TIMEOUT(p.openSerial, QStringLiteral("B2"), 5000);
        QCOMPARE(p.writes.size(), 2);
        QVERIFY(output.configure(false, {false, {}, 0}));
        QVERIFY(p.openSerial.isEmpty());
        QVERIFY(output.view(false).selection.serial.isEmpty());
    }

    void malformedCapabilitiesAndTokenAccess()
    {
        StationCapabilities caps;
        QCOMPARE(StationCapabilities::fromUpdates(caps.toUpdates()).usbBcdVersion, 0);
        caps.usbBcdVersion = 1;
        auto updates = caps.toUpdates();
        QCOMPARE(StationCapabilities::fromUpdates(updates).usbBcdVersion, 1);
        updates.append({0, "usbBcdVersion", MirrorWireKind::Int64, qlonglong(1)});
        QCOMPARE(StationCapabilities::fromUpdates(updates).usbBcdVersion, 0);
        caps.usbBcdVersion = 2;
        QCOMPARE(StationCapabilities::fromUpdates(caps.toUpdates()).usbBcdVersion, 0);

        Core core(true);
        Probe p;
        UsbBcdOutput output(core.model.get(), std::make_unique<FakeFtdi>(p));
        auto* token = core.tokenSignIn({{"usbBcd", 1}});
        QVERIFY(admitted(token));
        QVERIFY(!capability(token->received(), QStringLiteral("usbBcdVersion")).has_value());
        const QList<MirrorUpdate> read{{0, "request", MirrorWireKind::Utf8,
                                        QStringLiteral(R"({"action":"read"})")}};
        QCOMPARE(core.invoke(token, "usbBcd.adapter", read).value("accepted"), QJsonValue(false));
        Device legacy;
        core.pair(legacy);
        auto* peer = core.signIn(legacy);
        QVERIFY(admitted(peer));
        QVERIFY(!capability(peer->received(), QStringLiteral("usbBcdVersion")).has_value());
        QCOMPARE(core.invoke(peer, "usbBcd.adapter", read).value("accepted"), QJsonValue(false));
        QCOMPARE(p.scans, 0);
    }

    void staleEditsAndOutOfOrderRepliesAreIgnored()
    {
        Core core;
        Probe station;
        UsbBcdOutput host(core.model.get(), std::make_unique<FakeFtdi>(station));
        RadioModel remote(RadioModel::Role::Remote);
        Probe desktop;
        UsbBcdOutput output(&remote, std::make_unique<FakeFtdi>(desktop));
        output.setSession(kFirstStation, true);
        quint32 nextId = 0;
        QString request;
        connect(&output, &UsbBcdOutput::requestCore, this,
            [&](const QString& payload, bool editing) {
                QVERIFY(output.beginRequest(++nextId, editing));
                request = payload;
            });
        output.query(true, false);
        const auto initial = host.answer(request);
        QVERIFY(!initial.isEmpty());
        output.acceptReply(1, initial);
        output.query(true, false);
        QVERIFY(output.configure(true, {true, {}, 0}));
        QCOMPARE(nextId, 3u);
        QVERIFY(!output.configure(true, {true, {}, 0}));
        output.acceptReply(2, initial);
        QVERIFY(output.awaitingEdit());
        const auto applied = host.answer(request);
        QVERIFY(!applied.isEmpty());
        QVERIFY(host.answer(request).isEmpty());
        QCOMPARE(station.scans, 1);
        output.acceptReply(3, applied);
        QVERIFY(!output.awaitingEdit());
        QVERIFY(output.view(true).selection.enabled);
        QVERIFY(output.configure(true, {true, "A1", 0}));
        QVERIFY(host.configure(false, {true, "B2", 0}));
        QVERIFY(host.answer(request).isEmpty());
        QCOMPARE(station.openSerial, QStringLiteral("B2"));
        output.setSession({}, false);
        output.acceptReply(4, applied);
        QVERIFY(output.view(true).devices.isEmpty());
        QVERIFY(!output.awaitingEdit());
        QCOMPARE(desktop.attempts, 0);
    }

    void pairedDesktopAndCoreAreIndependent()
    {
        Core core;
        Probe station;
        station.devices = {"CORE1"};
        UsbBcdOutput host(core.model.get(), std::make_unique<FakeFtdi>(station));
        QTemporaryDir keyDir;
        auto key = std::make_shared<const ClientDeviceIdentity>(
            ClientDeviceIdentity::loadOrCreate(keyDir.path()));
        PairedDevice device;
        device.id = key->fingerprint();
        device.publicKeySpki = key->publicKeySpki();
        device.name = "Bench";
        device.kind = "computer";
        QVERIFY(core.server->deviceStore()->add(device));

        RadioModel remote(RadioModel::Role::Remote);
        Probe desktop;
        UsbBcdOutput output(&remote, std::make_unique<FakeFtdi>(desktop));
        SettingsProxy proxy;
        StationClient window(&remote, &proxy);
        window.setDeviceIdentity(key, device.name);
        auto* app = new LoopbackTransport("app", this);
        auto* stationEnd = new LoopbackTransport("station", this);
        app->setPeerCertificateSha256(core.certSha256());
        stationEnd->linkTo(app);
        window.startSession(app, {}, {}, core.server->stationIdentity().fingerprint());
        core.server->acceptTransport(stationEnd);
        QTRY_VERIFY_WITH_TIMEOUT(window.isHandshakeComplete(), kHarnessStepWaitMs);
        QVERIFY(output.available(false));
        QVERIFY(output.available(true));
        QCOMPARE(station.scans, 0);
        QCOMPARE(desktop.scans, 0);

        OcMatrix matrix;
        OcOutputsHfTab tab(&remote, &matrix);
        auto* location = tab.findChild<QComboBox*>("usbBcdLocation");
        auto* enabled = tab.findChild<QCheckBox*>("usbBcdEnabled");
        auto* serial = tab.findChild<QComboBox*>("usbBcdSerial");
        QVERIFY(location && enabled && serial);
        QVERIFY(!location->isHidden());
        QVERIFY(enabled->isEnabled() && !enabled->isChecked());
        enabled->click();
        QCOMPARE(desktop.scans, 1);
        serial->setCurrentIndex(serial->findData("A1"));
        emit serial->activated(serial->currentIndex());
        QCOMPARE(desktop.openSerial, QStringLiteral("A1"));
        location->setCurrentIndex(1);
        QTRY_VERIFY(enabled->isEnabled());
        QVERIFY(!enabled->isChecked());
        QCOMPARE(station.scans, 0);
        enabled->click();
        QTRY_VERIFY(serial->findData("CORE1") >= 0);
        QVERIFY(serial->findData("A1") < 0);
        serial->setCurrentIndex(serial->findData("CORE1"));
        emit serial->activated(serial->currentIndex());
        QTRY_COMPARE(station.openSerial, QStringLiteral("CORE1"));
        QTRY_VERIFY(!output.awaitingEdit());
        QCOMPARE(output.view(true).selection.serial, QStringLiteral("CORE1"));
        QCOMPARE(output.view(false).selection.serial, QStringLiteral("A1"));
        QCOMPARE(classifySettingsKey(QStringLiteral("UsbBcd/Core/Serial")), SettingsScope::OperatorLocal);
        QCOMPARE(AppSettings::instance().value("UsbBcd/Core/Serial").toString(), QStringLiteral("CORE1"));
        window.disconnectFromStation(QStringLiteral("test done"));
        QTRY_VERIFY(desktop.openSerial.isEmpty());
        QCOMPARE(station.openSerial, QStringLiteral("CORE1"));
        QVERIFY(!output.available(true));
        QVERIFY(output.view(true).devices.isEmpty());
        core.model->setConnectionStateForTest(ConnectionState::Disconnected);
        QCOMPARE(station.closes, 1);
    }
};

QTEST_MAIN(TestUsbBcdOutput)
#include "tst_usb_bcd_output.moc"
