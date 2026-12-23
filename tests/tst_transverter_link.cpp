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
//   2026-12-22 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                via Claude Code.
// =================================================================

#include "MultiDeviceHarness.h"

#include "core/PaProfile.h"
#include "core/UnbuiltFeatureList.h"
#include "core/accessories/AlexAntennaFacade.h"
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
        Core core;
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
        Core core;
        core.settings->setValue(key, profile.dataToString());
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* current = core.signIn(a, features(true));
        LoopbackTransport* older = core.signIn(b, features(false));
        QCOMPARE(settingSent(current, key), profile.dataToString());
        const QString sent = settingSent(older, key);
        QCOMPARE(sent.split(QLatin1Char('|')).size(),
                 int(PaProfile::kSerializedFieldCountNoTransverters));

        QStringList edited = sent.split(QLatin1Char('|'));
        edited[3 + int(Band::Band20m)] = QStringLiteral("44.4");
        older->sendText(SessionMessages::encode(SessionMessages::settingsWrite(
            key, edited.join(QLatin1Char('|')), QStringLiteral("older"))));
        QTRY_VERIFY(core.settings->value(key).toString() != profile.dataToString());
        PaProfile stored;
        QVERIFY(stored.dataFromString(core.settings->value(key).toString()));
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
