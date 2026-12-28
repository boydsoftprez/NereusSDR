// no-port-check: NereusSDR-original test.
//
// =================================================================
// tests/tst_transverter_link.cpp  (NereusSDR)
// =================================================================
//
// Transverters between a Core and its devices (the hello feature
// `transverters`, transvertersVersion 1). An app from before them reads the
// lists, strings and bands it was built for and its own shorter ones leave
// the Core's transverter values alone; a window that knows them shows and
// changes them as the Core's own window does.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-28 - Transverters (VHF0-VHF13): a refused band press names the
//                transverter. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-23 - Transverters (VHF0-VHF13): on or off needs transmit
//                permission; the PA rows' key. J.J. Boyd (KG4VCF), AI-assisted
//                via Claude Code.
//   2026-12-22 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                via Claude Code.
// =================================================================

#include "MultiDeviceHarness.h"

#include <QSignalSpy>
#include <QTemporaryDir>

#include "core/PaProfile.h"
#include "core/StepAttenuatorController.h"
#include "core/UnbuiltFeatureList.h"
#include "core/accessories/AlexAntennaFacade.h"
#include "core/accessories/TransverterFacade.h"
#include "core/OcMatrix.h"
#include "core/security/ClientDeviceIdentity.h"
#include "core/session/StationClient.h"
#include "core/settings/SettingsProxy.h"
#include "models/TransmitModel.h"
#include "models/Band.h"
#include "models/TransverterTable.h"
#include "models/bandstack/BandStackController.h"

namespace {

const QString kMac = QStringLiteral("AA:BB:CC:DD:EE:01");
const QString kUpdate = QStringLiteral("Update NereusSDR to control transverter slices");
constexpr int k144H = 0;
constexpr double k144HHz = 144120000.0;

QHash<QByteArray, int> features(bool transverters)
{
    QHash<QByteArray, int> out = kHolder;
    out.insert(QByteArrayLiteral("remoteTx"), 1);
    out.insert(QByteArrayLiteral("band2m"), 1);
    out.insert(QByteArrayLiteral("bandStack"), 1);
    out.insert(QByteArrayLiteral("radioAntennaRows"), 2);
    if (transverters) {
        out.insert(QByteArrayLiteral("transverters"), 1);
    }
    return out;
}

Transverter transverter(const QString& name, double beginMhz, double loMhz)
{
    Transverter t;
    t.used = true;
    t.enabled = true;
    t.name = name;
    t.beginMhz = beginMhz;
    t.endMhz = beginMhz + 2.0;
    t.loMhz = loMhz;
    return t;
}

QString reason(const QJsonObject& result)
{
    return result.value(QStringLiteral("reason")).toString();
}

QString settingSent(const LoopbackTransport* app, const QString& key)
{
    QString value;
    for (const QJsonObject& o : ofType(app->received(), QStringLiteral("settings.snapshot"))) {
        for (const QJsonValue& p : o.value(QStringLiteral("properties")).toArray()) {
            if (p.toObject().value(QStringLiteral("name")).toString() == key) {
                value = p.toObject().value(QStringLiteral("value")).toString();
            }
        }
    }
    return value;
}

bool anyWireContains(const LoopbackTransport* app, const QByteArray& text)
{
    for (const QByteArray& wire : app->received()) {
        if (wire.contains(text)) {
            return true;
        }
    }
    return false;
}

// Slice `sliceId` on the first transverter, 144H at 144.120 MHz.
bool putOnTransverter(Core& core, int sliceId = 0)
{
    core.model->loadTransverterTable(kMac);
    if (!core.model->transverterTable().setSlot(
            k144H, transverter(QStringLiteral("144H"), 144.0, 116.0))) {
        return false;
    }
    SliceModel* slice = core.model->sliceById(sliceId);
    slice->setFrequency(k144HHz);
    return slice->band() == Band::VHF0;
}

// A Core with an Alex and a step attenuator, which publishes its per-band
// antennas.
struct AlexCore : Core {
    StepAttenuatorController step;
    AlexCore()
    {
        step.setTickTimerEnabled(false);
        model->setStepAttController(&step);
        model->setBoardForTest(HPSDRHW::OrionMKII);
    }
    ~AlexCore() { model->setStepAttController(nullptr); }
};

// The refusal of a transverter.set that changes one field, empty when taken.
QString setField(Core& core, LoopbackTransport* app, int slot, const QString& name,
                 const QJsonValue& value)
{
    return reason(core.invoke(app, "transverter.set",
        {int64("slot", slot),
         utf8("fields", QString::fromUtf8(QJsonDocument(QJsonObject{{name, value}})
                                              .toJson(QJsonDocument::Compact)))}));
}

// A remote window on `core`, signed in as a paired computer.
struct Window {
    QTemporaryDir keyDir;
    RadioModel model{RadioModel::Role::Remote};
    SettingsProxy proxy;
    StationClient client{&model, &proxy};
    QByteArray id;

    bool connectTo(Core& core)
    {
        const auto key = std::make_shared<const ClientDeviceIdentity>(
            ClientDeviceIdentity::loadOrCreate(keyDir.path()));
        id = key->fingerprint();
        PairedDevice record;
        record.id = id;
        record.publicKeySpki = key->publicKeySpki();
        record.name = QStringLiteral("Shack MacBook");
        record.kind = QStringLiteral("computer");
        if (!core.server->deviceStore()->add(record)) {
            return false;
        }
        client.setDeviceIdentity(key, record.name, QStringLiteral("MacBook"));
        auto* const stationEnd = new LoopbackTransport(QStringLiteral("station"), &client);
        auto* const windowEnd = new LoopbackTransport(QStringLiteral("window"), &client);
        stationEnd->setPeerAddress(QStringLiteral("192.0.2.30"));
        windowEnd->setPeerCertificateSha256(core.certSha256());
        stationEnd->linkTo(windowEnd);
        client.startSession(windowEnd, QString(), QString(),
                            core.server->stationIdentity().fingerprint());
        core.server->acceptTransport(stationEnd);
        return QTest::qWaitFor([this]() {
            return client.stationLinkReady() && model.activeSlice() != nullptr;
        }, 5000);
    }
    SliceModel* onCore(Core& core) const
    {
        return core.model->sliceById(model.activeSlice()->sliceIndex());
    }
};

QList<QJsonObject> writeProperty(LoopbackTransport* app, const QByteArray& key,
                                 const QList<MirrorUpdate>& updates)
{
    static quint32 writeId = 100;
    app->sendText(SessionMessages::encode(SessionMessages::propertyWrite(key, updates, ++writeId)));
    const auto find = [app]() {
        QList<QJsonObject> found;
        for (const QJsonObject& o : ofType(app->received(), QStringLiteral("property.result"))) {
            if (o.value(QStringLiteral("writeId")).toInteger() == writeId) {
                for (const QJsonValue& r : o.value(QStringLiteral("results")).toArray()) {
                    found.append(r.toObject());
                }
            }
        }
        return found;
    };
    [[maybe_unused]] const bool answered =
        QTest::qWaitFor([&find]() { return !find().isEmpty(); }, kHarnessStepWaitMs);
    return find();
}

} // namespace

class TstTransverterLink : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    }
    void cleanup()
    {
        UnbuiltFeatures::resetForTest();
        AppSettings::instance().clear();
    }

    // The entry goes only to a peer that asked, and only while the Core has
    // transverters.
    void version_onlyToADeclaringPeer()
    {
        for (const bool built : {true, false}) {
            UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, built);
            Core core;
            Device a;
            Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
            core.pair(a);
            core.pair(b);
            LoopbackTransport* current = core.signIn(a, features(true));
            LoopbackTransport* older = core.signIn(b, features(false));
            QVERIFY(admitted(current) && admitted(older));
            QCOMPARE(capability(current->received(), QStringLiteral("transvertersVersion")),
                     built ? std::optional<qint64>(1) : std::nullopt);
            QVERIFY(!capability(older->received(), QStringLiteral("transvertersVersion")));
        }
    }

    // The per-band lists an older app reads have the entries it knows, and
    // the ones it writes keep the Core's transverter antennas.
    void olderPeer_antennaLists()
    {
        AlexCore core;
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        core.model->alexControllerMutable().setRxAnt(Band::VHF0, 2);
        LoopbackTransport* current = core.signIn(a, features(true));
        LoopbackTransport* older = core.signIn(b, features(false));
        QVERIFY(admitted(current) && admitted(older));
        const QString list = QStringLiteral("rxAntennas");
        const QString key = QStringLiteral("alexAntennas");
        QCOMPARE(latest(current->received(), key, list).toString().count(QLatin1Char(',')), 28);
        const QString sent = latest(older->received(), key, list).toString();
        QCOMPARE(sent.count(QLatin1Char(',')), 14);

        QStringList written = sent.split(QLatin1Char(','));
        written[1] = QStringLiteral("3");
        const QList<QJsonObject> results = writeProperty(
            older, "alexAntennas", {utf8("rxAntennas", written.join(QLatin1Char(',')))});
        QCOMPARE(results.size(), 1);
        QVERIFY2(results.first().value(QStringLiteral("accepted")).toBool(),
                 qPrintable(reason(results.first())));
        QCOMPARE(core.model->alexController().rxAnt(Band::Band80m), 3);
        QCOMPARE(core.model->alexController().rxAnt(Band::VHF0), 2);
    }

    // An older app's PA profile has the rows it knows; saving it leaves the
    // Core's transverter gains.
    void olderPeer_paProfile()
    {
        PaProfile profile(QStringLiteral("Bench"), HPSDRModel::HERMESLITE, false);
        profile.setGainForBand(Band::VHF0, 41.5f);
        profile.setAdjust(Band::VHF0, 3, 1.5f);
        profile.setMaxPower(Band::VHF13, 7.0f);
        const QString key = QStringLiteral("hardware/%1/pa/profile/Bench").arg(kMac);
        const QString rowsKey = QStringLiteral("hardware/%1/pa/transverterProfile/Bench").arg(kMac);
        Core core;
        core.settings->setValue(key, profile.dataToString());
        core.settings->setValue(rowsKey, profile.transverterRowsToString());
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* current = core.signIn(a, features(true));
        LoopbackTransport* older = core.signIn(b, features(false));
        QCOMPARE(settingSent(current, key), profile.dataToString());
        QCOMPARE(settingSent(current, rowsKey), profile.transverterRowsToString());
        const QString sent = settingSent(older, key);
        QCOMPARE(sent, profile.dataToString());
        QCOMPARE(sent.split(QLatin1Char('|')).size(), 171);
        QVERIFY(settingSent(older, rowsKey).isEmpty());

        QStringList edited = sent.split(QLatin1Char('|'));
        edited[3 + int(Band::Band20m)] = QStringLiteral("44.4");
        older->sendText(SessionMessages::encode(SessionMessages::settingsWrite(
            key, edited.join(QLatin1Char('|')), QStringLiteral("older"))));
        QTRY_VERIFY(core.settings->value(key).toString() != profile.dataToString());
        PaProfile stored;
        QVERIFY(stored.dataFromString(core.settings->value(key).toString()));
        QVERIFY(stored.transverterRowsFromString(core.settings->value(rowsKey).toString()));
        QCOMPARE(stored.getGainForBand(Band::Band20m), 44.4f);
        QCOMPARE(stored.getGainForBand(Band::VHF0), 41.5f);
        QCOMPARE(stored.getAdjust(Band::VHF0, 3), 1.5f);
        QCOMPARE(stored.getMaxPower(Band::VHF13), 7.0f);
        // Its own echo is the string it wrote.
        QTRY_VERIFY(!ofType(older->received(), QStringLiteral("settings.value")).isEmpty());
        const QJsonObject echo = ofType(older->received(), QStringLiteral("settings.value")).last();
        QVERIFY(!QJsonDocument(echo).toJson().contains("41.5"));
    }

    // A slice on a transverter reads as the frequency it is on; changing it,
    // tuning into one or naming one is refused, and closing it is not.
    void olderPeer_sliceOnATransverter()
    {
        Core core;
        Device a;
        core.pair(a);
        LoopbackTransport* older = core.signIn(a, features(false));
        QVERIFY(admitted(older));
        QVERIFY(putOnTransverter(core));
        QTRY_COMPARE(latest(older->received(), QStringLiteral("slice:0"),
                            QStringLiteral("frequency")).toDouble(), k144HHz);
        QCOMPARE(latest(older->received(), QStringLiteral("slice:0"),
                        QStringLiteral("band")).toInt(), int(Band::Band2m));

        const QList<QJsonObject> refused = writeProperty(
            older, "slice:0", {{0, "frequency", MirrorWireKind::Float64, QVariant(144200000.0)}});
        QCOMPARE(refused.size(), 1);
        QVERIFY(!refused.first().value(QStringLiteral("accepted")).toBool(true));
        QCOMPARE(reason(refused.first()), kUpdate);
        QCOMPARE(core.model->sliceById(0)->frequency(), k144HHz);
        QCOMPARE(reason(core.invoke(older, "slice.selectBand",
                                    {int64("sliceId", 0), int64("band", int(Band::Band20m))})),
                 kUpdate);

        core.model->sliceById(0)->setFrequency(14100000.0);
        QCOMPARE(core.model->sliceById(0)->band(), Band::Band20m);
        QCOMPARE(reason(writeProperty(older, "slice:0",
                     {{0, "frequency", MirrorWireKind::Float64, QVariant(k144HHz)}}).first()),
                 kUpdate);
        QCOMPARE(reason(core.invoke(older, "slice.selectBand",
                                    {int64("sliceId", 0), int64("band", int(Band::VHF0))})),
                 kUpdate);
        QCOMPARE(reason(core.invoke(older, "bandStack.clear", {utf8("band", "VHF0")})), kUpdate);
        QVERIFY(!anyWireContains(older, "VHF"));
    }

    // The table and each slice's transverter, to a peer that has them only.
    void currentPeer_tableAndSlices()
    {
        for (const bool built : {true, false}) {
            Core core;
            QVERIFY(putOnTransverter(core));
            UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, built);
            Device a;
            Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
            core.pair(a);
            core.pair(b);
            LoopbackTransport* current = core.signIn(a, features(true));
            LoopbackTransport* older = core.signIn(b, features(false));
            QVERIFY(admitted(current) && admitted(older));
            for (const LoopbackTransport* const app : {current, older}) {
                const bool has = built && app == current;
                QCOMPARE(anyWireContains(app, "TransverterFacade"), has);
                QCOMPARE(anyWireContains(app, "transverterSlot"), has);
                QCOMPARE(anyWireContains(app, "receiveConflictJson"), has);
            }
            if (built) {
                const QJsonObject table = QJsonDocument::fromJson(
                    latest(current->received(), QStringLiteral("transverters"),
                           QStringLiteral("json")).toString().toUtf8()).object();
                QVERIFY(table.value(QStringLiteral("ready")).toBool());
                const QJsonArray list = table.value(QStringLiteral("transverters")).toArray();
                QCOMPARE(list.size(), 1);
                QCOMPARE(list.first().toObject().value(QStringLiteral("name")).toString(),
                         QStringLiteral("144H"));
            }
        }
    }

    // The Core takes what its own page would, and nothing else.
    void commands_followTheLocalPagesRules()
    {
        Core core;
        core.model->loadTransverterTable(kMac);
        TransverterTable& table = core.model->transverterTable();
        QVERIFY(table.setSlot(k144H, transverter(QStringLiteral("144H"), 144.0, 116.0)));
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        allowTransmit(core);
        LoopbackTransport* app = core.signIn(a, features(true));
        LoopbackTransport* older = core.signIn(b, features(false));
        QTRY_VERIFY(txPermitted(app));

        const QJsonObject added = core.invoke(app, "transverter.add", {});
        QVERIFY(added.value(QStringLiteral("accepted")).toBool());
        QVERIFY(table.slot(1).used);
        QCOMPARE(setField(core, app, k144H, QStringLiteral("rxGainDb"), 25.0), QString());
        QCOMPARE(table.slot(k144H).rxGainDb, 25.0);
        QCOMPARE(setField(core, app, k144H, QStringLiteral("loErrorKhz"), 1.5), QString());
        QCOMPARE(table.slot(k144H).loErrorKhz, 1.5);

        const Transverter before = table.slot(k144H);
        QVERIFY(!setField(core, app, k144H, QStringLiteral("rxGainDb"), 101.0).isEmpty());
        QVERIFY(!setField(core, app, k144H, QStringLiteral("rxGainDb"), QStringLiteral("9")).isEmpty());
        QVERIFY(!setField(core, app, k144H, QStringLiteral("endMhz"), 99001.0).isEmpty());
        QVERIFY(!setField(core, app, k144H, QStringLiteral("loMhz"), -145.0).isEmpty());
        QVERIFY(!setField(core, app, k144H, QStringLiteral("loMhz"), 10.0).isEmpty());
        QVERIFY(!setField(core, app, k144H, QStringLiteral("name"), QStringLiteral("TOOLONG")).isEmpty());
        QVERIFY(!setField(core, app, k144H, QStringLiteral("input"), QStringLiteral("nowhere")).isEmpty());
        QVERIFY(!setField(core, app, k144H, QStringLiteral("used"), false).isEmpty());
        QVERIFY(!setField(core, app, 9, QStringLiteral("rxGainDb"), 1.0).isEmpty());
        QCOMPARE(table.slot(k144H), before);

        QCOMPARE(setField(core, older, k144H, QStringLiteral("rxGainDb"), 1.0), kUpdate);
        QCOMPARE(reason(core.invoke(older, "transverter.remove", {int64("slot", 0)})), kUpdate);
        QCOMPARE(table.slot(k144H), before);
    }

    // Where and how one transmits is for a device that may transmit; its name,
    // RX gain and input are for any.
    void commands_whatTransmitsNeedsPermission()
    {
        Core core;
        core.model->loadTransverterTable(kMac);
        TransverterTable& table = core.model->transverterTable();
        QVERIFY(table.setSlot(k144H, transverter(QStringLiteral("144H"), 144.0, 116.0)));
        // Remote transmit is allowed, but not from an app that cannot.
        allowTransmit(core);
        core.model->setReceiveOnlyStationPolicy(false);
        Device a;
        core.pair(a);
        QHash<QByteArray, int> receiveOnly = features(true);
        receiveOnly.remove("remoteTx");
        LoopbackTransport* app = core.signIn(a, receiveOnly);
        QVERIFY(admitted(app) && !txPermitted(app));
        const Transverter before = table.slot(k144H);
        const QString refusal = reason(core.invoke(app, "transverter.remove", {int64("slot", 0)}));
        QVERIFY(!refusal.isEmpty());
        const QList<std::pair<QString, QJsonValue>> transmit{
            {QStringLiteral("enabled"), false},
            {QStringLiteral("beginMhz"), 144.5},
            {QStringLiteral("endMhz"), 145.0},
            {QStringLiteral("loMhz"), 115.0},
            {QStringLiteral("loErrorKhz"), 2.0},
            {QStringLiteral("transmitThrough"),
             transmitThroughKey(TransmitThrough::ReceiveOnly)}};
        for (const auto& [name, value] : transmit) {
            QCOMPARE(setField(core, app, k144H, name, value), refusal);
        }
        QCOMPARE(reason(core.invoke(app, "transverter.setPower",
                                    {int64("slot", 0), int64("percent", 5)})), refusal);
        QCOMPARE(table.slot(k144H), before);
        QCOMPARE(setField(core, app, k144H, QStringLiteral("name"), QStringLiteral("2M")), QString());
        QCOMPARE(table.slot(k144H).name, QStringLiteral("2M"));
    }

    // Removing one waits for the over to end, as on the local page.
    void remove_waitsForTheOver()
    {
        Core core;
        core.model->loadTransverterTable(kMac);
        TransverterTable& table = core.model->transverterTable();
        QVERIFY(table.setSlot(k144H, transverter(QStringLiteral("144H"), 144.0, 116.0)));
        TransverterFacade* const facade = core.model->transverterFacade();
        core.model->transmitModel().setTune(true);
        QCOMPARE(facade->applyRemoteRemove(k144H), RadioModel::onAirReason());
        QVERIFY(table.slot(k144H).used);
        core.model->transmitModel().setTune(false);
        QCOMPARE(facade->applyRemoteRemove(k144H), QString());
        QVERIFY(!table.slot(k144H).used);
    }

    // A receive only transverter's power cannot be set from anywhere.
    void power_isTheCoresAndNotForReceiveOnly()
    {
        Core core;
        core.model->loadTransverterTable(kMac);
        TransverterTable& table = core.model->transverterTable();
        Transverter t = transverter(QStringLiteral("144H"), 144.0, 116.0);
        QVERIFY(table.setSlot(k144H, t));
        TransverterFacade* const facade = core.model->transverterFacade();
        QCOMPARE(facade->applyRemotePower(k144H, 12), QString());
        QCOMPARE(core.model->transmitModel().powerForBand(Band::VHF0), 12);
        QVERIFY(!facade->applyRemotePower(k144H, 101).isEmpty());
        t.txThrough = TransmitThrough::ReceiveOnly;
        QVERIFY(table.setSlot(k144H, t));
        QCOMPARE(facade->applyRemotePower(k144H, 20), QStringLiteral("144H is receive only."));
        QCOMPARE(core.model->transmitModel().powerForBand(Band::VHF0), 12);
    }

    // A remote window has the Core's transverters: it tunes onto one, names
    // it, locks transmit for a receive only one and changes the table.
    void remoteWindow_roundTrip()
    {
        Core core;
        core.model->loadTransverterTable(kMac);
        TransverterTable& table = core.model->transverterTable();
        QVERIFY(table.setSlot(k144H, transverter(QStringLiteral("144H"), 144.0, 116.0)));
        Transverter receiveOnly = transverter(QStringLiteral("432"), 432.0, 404.0);
        receiveOnly.rxGainDb = 40.0;
        receiveOnly.txThrough = TransmitThrough::ReceiveOnly;
        QVERIFY(table.setSlot(1, receiveOnly));

        allowTransmit(core);
        Window window;
        QVERIFY(window.connectTo(core));
        TransverterFacade* const facade = window.model.transverterFacade();
        TransverterTable& shown = window.model.transverterTable();
        QTRY_COMPARE(shown.slot(k144H), table.slot(k144H));
        QCOMPARE(shown.slot(1), table.slot(1));
        QVERIFY(facade->hasRadio());
        QCOMPARE(facade->unavailableReason(), QString());

        // Typed in the window: held to 61.44 MHz before.
        SliceModel* const slice = window.model.activeSlice();
        SliceModel* const onCore = window.onCore(core);
        slice->setFrequency(k144HHz);
        QCOMPARE(slice->frequency(), k144HHz);
        QCOMPARE(slice->transverterSlot(), k144H);
        QTRY_COMPARE(onCore->frequency(), k144HHz);
        QCOMPARE(onCore->transverterSlot(), k144H);
        // The Core moves it off, and the window follows.
        onCore->setFrequency(14100000.0);
        QTRY_COMPARE(slice->frequency(), 14100000.0);
        QTRY_COMPARE(slice->transverterSlot(), -1);

        // A band button, and transmit locked with the local words.
        window.model.onBandButtonClicked(slice, bandForTransverterSlot(1));
        QTRY_COMPARE(slice->transverterSlot(), 1);
        QTRY_COMPARE(window.model.transmitRefusalReason(),
                     std::optional<QString>(QStringLiteral("432 is receive only")));
        // The Core counted the gain; the window adds none.
        QCOMPARE(window.model.transverterGainOffsetDb(slice->sliceIndex()), 0.0);

        // Edits.
        Transverter edited = shown.slot(k144H);
        edited.rxGainDb = 22.0;
        QVERIFY(facade->setSlot(k144H, edited));
        QTRY_COMPARE(table.slot(k144H).rxGainDb, 22.0);
        QCOMPARE(facade->addSlot(), -1);
        QTRY_VERIFY(table.slot(2).used);
        QTRY_VERIFY(shown.slot(2).used);
        facade->removeSlot(2);
        QTRY_VERIFY(!shown.slot(2).used);
        QVERIFY(!table.slot(2).used);

        // Refused by the Core: its own values are shown again.
        edited.rxGainDb = 101.0;
        QVERIFY(facade->setSlot(k144H, edited));
        QTRY_COMPARE(shown.slot(k144H).rxGainDb, 22.0);
        QCOMPARE(table.slot(k144H).rxGainDb, 22.0);
    }

    void lockedSlice_refusesByTheTransvertersName()
    {
        Core core;
        core.model->loadTransverterTable(kMac);
        QVERIFY(core.model->transverterTable().setSlot(
            k144H, transverter(QStringLiteral("144L"), 144.0, 116.0)));
        SliceModel* const slice = core.model->sliceById(core.model->addSlice());
        QVERIFY(slice);
        slice->setLocked(true);
        QSignalSpy ignored(core.model.get(), &RadioModel::bandClickIgnored);
        core.model->onBandButtonClicked(slice, bandForTransverterSlot(k144H));
        QCOMPARE(ignored.count(), 1);
        QCOMPARE(ignored.at(0).at(1).toString(),
                 QStringLiteral("Band 144L ignored: the slice is locked. Unlock it to change bands."));
    }

    // Why a slice does not hear its own jack, with the names.
    void receiveConflict_isTheSameInAWindow()
    {
        SliceModel onCore;
        SliceModel inWindow;
        ReceiveConflict conflict{true, RxJack::Ant1, RxJack::XvtrIn, 2, false, true,
                                 {QStringLiteral("JJ's iPhone"), QStringLiteral("Shack iPad")}};
        QSignalSpy changed(&inWindow, &SliceModel::receiveConflictChanged);
        onCore.applyStationReceiveConflict(QStringLiteral("{}"));
        QVERIFY(onCore.receiveConflictJson().isEmpty());
        onCore.applyStationReceiveConflict(QStringLiteral(
            "{\"wanted\":\"%1\",\"held\":\"%2\",\"holderSlice\":2,\"keptForListeners\":true,"
            "\"listenerNames\":[\"JJ's iPhone\",\"Shack iPad\"]}")
            .arg(jackKey(RxJack::Ant1), jackKey(RxJack::XvtrIn)));
        QCOMPARE(onCore.receiveConflict(), conflict);
        inWindow.applyStationReceiveConflict(onCore.receiveConflictJson());
        QCOMPARE(inWindow.receiveConflict(), conflict);
        QCOMPARE(changed.count(), 1);
        inWindow.applyStationReceiveConflict(QString());
        QVERIFY(!inWindow.receiveConflict().blocked);
    }

    // The other tabs' transverter parts: output pins, drive and antennas.
    void currentPeer_otherTabsReachTheCore()
    {
        AlexCore core;
        Device a;
        core.pair(a);
        LoopbackTransport* app = core.signIn(a, features(true));
        QVERIFY(admitted(app));
        const QString pin = QStringLiteral("hardware/%1/oc/rx/VHF0/pin2").arg(kMac);
        app->sendText(SessionMessages::encode(SessionMessages::settingsWrite(
            pin, QStringLiteral("True"), QStringLiteral("app"))));
        QTRY_COMPARE(core.settings->value(pin).toString(), QStringLiteral("True"));

        PaProfile profile(QStringLiteral("Bench"), HPSDRModel::HERMESLITE, false);
        profile.setGainForBand(Band::VHF0, 41.5f);
        const QString key = QStringLiteral("hardware/%1/pa/profile/Bench").arg(kMac);
        app->sendText(SessionMessages::encode(SessionMessages::settingsWrite(
            key, profile.dataToString(), QStringLiteral("app"))));
        QTRY_COMPARE(core.settings->value(key).toString(), profile.dataToString());
        const QString rowsKey = QStringLiteral("hardware/%1/pa/transverterProfile/Bench").arg(kMac);
        app->sendText(SessionMessages::encode(SessionMessages::settingsWrite(
            rowsKey, profile.transverterRowsToString(), QStringLiteral("app"))));
        QTRY_COMPARE(core.settings->value(rowsKey).toString(), profile.transverterRowsToString());

        QStringList list = latest(app->received(), QStringLiteral("alexAntennas"),
                                  QStringLiteral("rxAntennas")).toString().split(QLatin1Char(','));
        QCOMPARE(list.size(), 29);
        list[15] = QStringLiteral("2");
        const QList<QJsonObject> results = writeProperty(
            app, "alexAntennas", {utf8("rxAntennas", list.join(QLatin1Char(',')))});
        QVERIFY(results.first().value(QStringLiteral("accepted")).toBool());
        QCOMPARE(core.model->alexController().rxAnt(Band::VHF0), 2);
        QVERIFY(core.invoke(app, "setAlexRxAntennaForRadio",
                            {utf8("mac", kMac), int64("band", int(Band::VHF13)),
                             int64("antenna", 3),
                             MirrorUpdate{0, "rxOnly", MirrorWireKind::Bool, QVariant(false)}})
                    .value(QStringLiteral("accepted")).toBool());
        QCOMPARE(core.model->alexController().rxAnt(Band::VHF13), 3);
    }

    // The table is changed by its own commands, never as a setting.
    void tableKeys_areRefusedAsSettings()
    {
        Core core;
        Device a;
        core.pair(a);
        LoopbackTransport* app = core.signIn(a, features(true));
        const QString key = QStringLiteral("hardware/%1/Transverters/Slot0/Used").arg(kMac);
        app->sendText(SessionMessages::encode(SessionMessages::settingsWrite(
            key, QStringLiteral("True"), QStringLiteral("app"))));
        QTRY_COMPARE(countOfType(app->received(), 0, QStringLiteral("settings.reject")), 1);
        QVERIFY(!core.settings->contains(key));
    }
};

QTEST_GUILESS_MAIN(TstTransverterLink)
#include "tst_transverter_link.moc"
