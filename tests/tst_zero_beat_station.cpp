// no-port-check: test-only. Thetis file names appear only in source-cite
// comments that document which upstream line each assertion verifies.
// No Thetis logic is ported here; this file is NereusSDR-original.
//
// =================================================================
// tests/tst_zero_beat_station.cpp  (NereusSDR)
// =================================================================
//
// Zero beat over the session: the Core runs Thetis's btnZeroBeat_Click
// (console.cs:36095-36182 [v2.10.3.15]) through ZeroBeatService when a
// device sends the zeroBeat verb (zeroBeatVersion 1), and a remote window
// makes the same call as a local one. The Core's capture is a
// FakeZeroBeatHost that hands over its frame during beginCapture.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-07 - Written for NereusSDR by Simo (IU3QEZ), with AI-assisted
//                implementation via Anthropic Claude Code.
// =================================================================

#include "MultiDeviceHarness.h"
#include "CapabilityOrder.h"

#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "FakeZeroBeatHost.h"
#include "core/ZeroBeatService.h"
#include "core/security/ClientDeviceIdentity.h"
#include "core/session/StationClient.h"
#include "core/settings/SettingsProxy.h"

using namespace NereusSDR::ZeroBeatTest;

namespace {

const QString kUnread = QStringLiteral("The Core could not read this request.");
const QString kNoSlice = QStringLiteral("The slice to zero beat is not open.");
const QString kRadioOff = QStringLiteral("The radio is not on, so zero beat did nothing.");
const QString kUpdateApp = QStringLiteral("Update this app to zero beat on this Core.");

constexpr double kDialHz = 7100000.0;

QHash<QByteArray, int> withZeroBeat()
{
    QHash<QByteArray, int> features = kHolder;
    features.insert(QByteArrayLiteral("zeroBeat"), 1);
    return features;
}

bool accepted(const QJsonObject& result)
{
    return result.value(QStringLiteral("accepted")).toBool(false);
}

QString reason(const QJsonObject& result)
{
    return result.value(QStringLiteral("reason")).toString();
}

// The Core's zero beat on `fake`, and `sliceId` set up in AM at kDialHz
// with a +-5 kHz filter on stream 0. The fake's frame carries a carrier
// `offsetHz` from the dial.
bool prepare(Core& core, FakeHost& fake, int sliceId, double offsetHz)
{
    ZeroBeatService* service = core.model->zeroBeatServiceForTest();
    SliceModel* slice = core.model->sliceById(sliceId);
    if (service == nullptr || slice == nullptr) {
        return false;
    }
    service->setHostForTest(&fake);
    if (slice->streamIndex() < 0) {
        slice->setStreamIndex(0);
    }
    slice->setDspMode(DSPMode::AM);
    slice->setFilter(-5000, 5000);
    slice->setFrequency(kDialHz);
    fake.frameOnBegin = frameWithCarrier(kDialHz - kCentreBelowDialHz, kDialHz + offsetHz);
    return true;
}

bool near(double hz, double expected)
{
    return std::abs(hz - expected) <= kToleranceHz;
}

} // namespace

class TstZeroBeatStation : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    // zeroBeatVersion 1 reaches a peer that declared zeroBeat, right after
    // txSsbModMonitorVersion and before coreBuildInfo, which stays last; a
    // peer that did not is sent none and its list is otherwise the same.
    // The entry reads back.
    void zeroBeatVersion_onlyToADeclaringPeer()
    {
        const QString savedVersion = QCoreApplication::applicationVersion();
        const auto restore = qScopeGuard([&savedVersion]() {
            QCoreApplication::setApplicationVersion(savedVersion);
        });
        QCoreApplication::setApplicationVersion(QStringLiteral("0.5.2"));
        Core core;
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        QHash<QByteArray, int> asks = withZeroBeat();
        asks.insert(QByteArrayLiteral("coreBuildInfo"), 1);
        LoopbackTransport* appA = core.signIn(a, asks);
        LoopbackTransport* appB = core.signIn(b);
        QVERIFY(admitted(appA) && admitted(appB));
        QCOMPARE(capability(appA->received(), QStringLiteral("zeroBeatVersion")), 1);
        QVERIFY(!capability(appB->received(), QStringLiteral("zeroBeatVersion")).has_value());
        const QJsonArray caps = firstOfType(appA->received(), QStringLiteral("capabilities"))
                                    .value(QStringLiteral("properties")).toArray();
        const QStringList names = capabilityEntryNames(caps);
        QCOMPARE(capabilityEntriesAfter(names, QStringLiteral("zeroBeatVersion")),
                 QStringList{QStringLiteral("coreBuildInfo")});
        QCOMPARE(names.indexOf(QStringLiteral("txSsbModMonitorVersion")) + 1,
                 names.indexOf(QStringLiteral("zeroBeatVersion")));
        const QJsonArray plainCaps = firstOfType(appB->received(), QStringLiteral("capabilities"))
                                         .value(QStringLiteral("properties")).toArray();
        QVERIFY(!plainCaps.isEmpty());
        QCOMPARE(capabilityBytesWithout(caps, {QStringLiteral("zeroBeatVersion"),
                                               QStringLiteral("coreBuildInfo")}),
                 capabilityBytesWithout(plainCaps));

        StationCapabilities sent;
        sent.zeroBeatVersion = 1;
        QCOMPARE(StationCapabilities::fromUpdates(sent.toUpdates()).zeroBeatVersion, 1);
        QCOMPARE(StationCapabilities::fromUpdates(StationCapabilities{}.toUpdates())
                     .zeroBeatVersion, 0);
    }

    // A device zero beats its own slice: the Core moves the dial.
    void pairedDevice_movesItsSlice()
    {
        FakeHost fake;
        Core core;
        Device a;
        core.pair(a);
        LoopbackTransport* app = core.signIn(a, withZeroBeat());
        QVERIFY(admitted(app));
        QCOMPARE(core.model->sliceOwnership()->mark(0).owner, a.key.fingerprint());
        QVERIFY(prepare(core, fake, 0, 150.0));

        const QJsonObject result = core.invoke(app, "zeroBeat", {int64("sliceId", 0)});
        QVERIFY2(accepted(result), qPrintable(reason(result)));
        QCOMPARE(fake.begins, 1);
        const double moved = core.model->sliceById(0)->frequency();
        QVERIFY2(near(moved, kDialHz + 150.0), qPrintable(QString::number(moved, 'f', 1)));
    }

    // The service's own refusal comes back as the result; nothing moves.
    void radioOff_refused()
    {
        FakeHost fake;
        Core core;
        Device a;
        core.pair(a);
        LoopbackTransport* app = core.signIn(a, withZeroBeat());
        QVERIFY(admitted(app));
        QVERIFY(prepare(core, fake, 0, 150.0));
        fake.live = false;
        QVERIFY2(OperatorWording::isPlain(kRadioOff), qPrintable(kRadioOff));
        const QJsonObject result = core.invoke(app, "zeroBeat", {int64("sliceId", 0)});
        QVERIFY(!accepted(result));
        QCOMPARE(reason(result), kRadioOff);
        QCOMPARE(fake.begins, 0);
        QCOMPARE(core.model->sliceById(0)->frequency(), kDialHz);
    }

    // A peer that did not declare zeroBeat is told to update; arguments the
    // verb does not take and a slice that is not open are refused.
    void undeclaredOrUnreadable_refused()
    {
        FakeHost fake;
        Core core;
        Device a;
        core.pair(a);
        LoopbackTransport* plain = core.signIn(a);
        QVERIFY(admitted(plain));
        QVERIFY(prepare(core, fake, 0, 150.0));
        QVERIFY2(OperatorWording::isPlain(kUpdateApp), qPrintable(kUpdateApp));
        const QJsonObject old = core.invoke(plain, "zeroBeat", {int64("sliceId", 0)});
        QVERIFY(!accepted(old));
        QCOMPARE(reason(old), kUpdateApp);

        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(b);
        LoopbackTransport* app = core.signIn(b, withZeroBeat());
        QVERIFY(admitted(app));
        // B's own slice: slice 0 is A's, and ownership is checked first.
        const QStringList bKeys = heldKeys(app, QStringLiteral("slice:"));
        QCOMPARE(bKeys.size(), 1);
        const int bSlice = bKeys.first().mid(6).toInt();
        QCOMPARE(reason(core.invoke(app, "zeroBeat")), kUnread);
        QCOMPARE(reason(core.invoke(app, "zeroBeat", {f64("sliceId", double(bSlice))})), kUnread);
        QCOMPARE(reason(core.invoke(app, "zeroBeat",
                                    {int64("sliceId", bSlice), int64("extra", 1)})), kUnread);
        QVERIFY2(OperatorWording::isPlain(kNoSlice), qPrintable(kNoSlice));
        const QJsonObject noSlice = core.invoke(app, "zeroBeat", {int64("sliceId", 7)});
        QVERIFY(!accepted(noSlice));
        QCOMPARE(reason(noSlice), kNoSlice);
        QCOMPARE(fake.begins, 0);
    }

    // Zero beat moves the slice, so a device names only a slice it may
    // change: another device's, named or reached as the Core's active slice
    // (-1), is refused with the ownership words; its own slice moves.
    void anotherDevicesSlice_refused_ownSliceMoves()
    {
        FakeHost fake;
        Core core;
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a, withZeroBeat());
        LoopbackTransport* appB = core.signIn(b, withZeroBeat());
        QVERIFY(admitted(appA) && admitted(appB));
        QCOMPARE(core.model->sliceOwnership()->mark(0).owner, a.key.fingerprint());
        const QStringList bKeys = heldKeys(appB, QStringLiteral("slice:"));
        QCOMPARE(bKeys.size(), 1);
        const int bSlice = bKeys.first().mid(6).toInt();
        QVERIFY(bSlice != 0);
        const QString belongsToA = ownedElsewhere(QStringLiteral("iPhone"));
        QVERIFY(prepare(core, fake, 0, 150.0));

        const QJsonObject named = core.invoke(appB, "zeroBeat", {int64("sliceId", 0)});
        QVERIFY(!accepted(named));
        QCOMPARE(reason(named), belongsToA);
        core.model->setActiveSliceById(0);
        const QJsonObject active = core.invoke(appB, "zeroBeat", {int64("sliceId", -1)});
        QVERIFY(!accepted(active));
        QCOMPARE(reason(active), belongsToA);
        QCOMPARE(fake.begins, 0);
        QCOMPARE(core.model->sliceById(0)->frequency(), kDialHz);

        QVERIFY(prepare(core, fake, bSlice, -120.0));
        const QJsonObject own = core.invoke(appB, "zeroBeat", {int64("sliceId", bSlice)});
        QVERIFY2(accepted(own), qPrintable(reason(own)));
        QVERIFY(near(core.model->sliceById(bSlice)->frequency(), kDialHz - 120.0));
        QCOMPARE(core.model->sliceById(0)->frequency(), kDialHz);
    }

    // A local window runs the service itself.
    void localModel_runsItsOwnService()
    {
        RadioModel model;
        QVERIFY(model.zeroBeatAvailable());
        QCOMPARE(model.requestZeroBeat(-1), QStringLiteral("Open a slice before zero beat."));
    }

    // A remote window: the call goes to its Core, which moves the window's
    // own slice, and the move comes back as the slice's frequency. A
    // refusal the Core sends later arrives as zeroBeatRefused.
    void remoteWindow_roundTrip()
    {
        FakeHost fake;
        Core core;
        RadioModel remote(RadioModel::Role::Remote);
        QVERIFY(!remote.zeroBeatAvailable());
        QCOMPARE(remote.requestZeroBeat(-1),
                 QStringLiteral("Not connected to a Core, so the zero beat was not sent."));

        QTemporaryDir keyDir;
        const auto key = std::make_shared<const ClientDeviceIdentity>(
            ClientDeviceIdentity::loadOrCreate(keyDir.path()));
        PairedDevice record;
        record.id = key->fingerprint();
        record.publicKeySpki = key->publicKeySpki();
        record.name = QStringLiteral("Shack MacBook");
        record.kind = QStringLiteral("computer");
        QVERIFY(core.server->deviceStore()->add(record));
        SettingsProxy proxy;
        StationClient client(&remote, &proxy);
        client.setDeviceIdentity(key, QStringLiteral("Shack MacBook"), QStringLiteral("MacBook"));
        auto* stationEnd = new LoopbackTransport(QStringLiteral("station"), this);
        auto* windowEnd = new LoopbackTransport(QStringLiteral("window"), this);
        stationEnd->setPeerAddress(QStringLiteral("192.0.2.30"));
        windowEnd->setPeerCertificateSha256(core.certSha256());
        stationEnd->linkTo(windowEnd);
        client.startSession(windowEnd, QString(), QString(),
                            core.server->stationIdentity().fingerprint());
        core.server->acceptTransport(stationEnd);
        QVERIFY(QTest::qWaitFor([&client]() { return client.stationLinkReady(); }, 5000));
        QTRY_VERIFY(remote.zeroBeatAvailable());

        const QList<int> own = core.model->sliceOwnership()->ownedBy(key->fingerprint());
        QCOMPARE(own.size(), 1);
        const int sliceId = own.first();
        QTRY_VERIFY(remote.activeSlice() != nullptr
                    && remote.activeSlice()->sliceIndex() == sliceId);
        QVERIFY(prepare(core, fake, sliceId, 200.0));
        QTRY_COMPARE(remote.activeSlice()->frequency(), kDialHz);

        // -1 names the window's own active slice, not the Core's.
        QCOMPARE(remote.requestZeroBeat(-1), QString());
        QTRY_COMPARE(fake.begins, 1);
        QVERIFY(near(core.model->sliceById(sliceId)->frequency(), kDialHz + 200.0));
        QTRY_VERIFY(near(remote.activeSlice()->frequency(), kDialHz + 200.0));

        fake.live = false;
        QSignalSpy refused(&remote, &RadioModel::zeroBeatRefused);
        QCOMPARE(remote.requestZeroBeat(-1), QString());
        QTRY_COMPARE(refused.count(), 1);
        QCOMPARE(refused.first().at(0).toString(), kRadioOff);
    }
};

QTEST_GUILESS_MAIN(TstZeroBeatStation)
#include "tst_zero_beat_station.moc"
