// no-port-check: NereusSDR-original.
// tests/tst_digital_voice_link.cpp  (NereusSDR)
//
// R-DV-10, R-DV-17: NORA V2, PACE V1 and MONDRIAN between a Core and its
// apps. radeStatus 4 carries the grid square, the callsign notice and which
// MONDRIAN model runs; a peer that declared 3 gets the session it always got.
// A window offers the three only when the Core's catalogue lists them, and a
// mode number a window does not know leaves its session as it was.
// R-DV-18, R-DV-19: radeStatus 5 carries the mode heard on a slice and the
// Core's choice to listen for them, and a peer that declared 4 gets neither.
// No radio, no audio device, no network.

#include "MultiDeviceHarness.h"

#include <QSignalSpy>

#include <numeric>

#include "core/ModelPaths.h"
#include "core/session/MirrorPolicy.h"
#include "core/session/MirrorSchema.h"
#include "core/session/StationClient.h"
#include "core/settings/SettingsProxy.h"
#include "core/voice/NeuralVoiceChannel.h"
#include "voice/VoiceOvers.h"

namespace {

const QStringList kVersion4{QStringLiteral("lastDigitalVoiceGrid"),
                            QStringLiteral("digitalVoiceNotice"), QStringLiteral("mondrianLite")};
const QString kHeard = QStringLiteral("digitalVoiceHeard");
const QString kShowHeard = QStringLiteral("showDigitalVoiceHeard");
const QStringList kVersion5{kHeard, kShowHeard};
const QString kSlice = QStringLiteral("slice:0");

void addModes()
{
    QTest::addColumn<DSPMode>("mode");
    QTest::newRow("NORA V2") << DSPMode::NORA2;
    QTest::newRow("PACE V1") << DSPMode::PACE;
    QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN;
}

QString nameOf(const QJsonValue& entry)
{
    return entry.toObject().value(QStringLiteral("name")).toString();
}

QJsonArray without(const QStringList& names, const QJsonArray& entries)
{
    QJsonArray kept;
    for (const QJsonValue& entry : entries) {
        if (!names.contains(nameOf(entry))) {
            kept.append(entry);
        }
    }
    return kept;
}

// The S-meter and the ADC and AGC readings: a timer of the Core's writes them,
// before or after the sign-in as it happens.
bool isMeter(const QString& name)
{
    return name.startsWith(QStringLiteral("signal")) || name.startsWith(QStringLiteral("adc"))
        || name == QStringLiteral("agcGainDb") || name.startsWith(QStringLiteral("agcPeak"))
        || name.startsWith(QStringLiteral("agcAverage"));
}

// What a peer was sent, a line for each message in order, the names in
// `newer` left out. Slices whole; of other objects, what is not a random id or a
// timer's: which came, with which entries. Each slice value has its own line, so
// that how the Core batched its deltas does not count, nor do meter readings.
QStringList linesOf(const QList<QByteArray>& received, const QStringList& newer)
{
    QStringList lines;
    for (const QByteArray& wire : received) {
        QJsonObject message = QJsonDocument::fromJson(wire).object();
        const QString type = message.value(QStringLiteral("type")).toString();
        const QString key = message.value(QStringLiteral("key")).toString();
        const bool slice = key == kSlice
            || message.value(QStringLiteral("class")).toString() == QStringLiteral("SliceModel");
        const QString list =
            type == QStringLiteral("schema") ? QStringLiteral("fields") : QStringLiteral("properties");
        const QJsonArray entries = without(newer, message.value(list).toArray());
        if (slice) {
            if (type != QStringLiteral("delta")) {
                message.remove(list);
                lines.append(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
            }
            for (const QJsonValue& entry : entries) {
                QJsonObject value = entry.toObject();
                if (isMeter(nameOf(entry))) {
                    if (type == QStringLiteral("delta")) {
                        continue;
                    }
                    value.remove(QStringLiteral("value"));
                }
                lines.append(QString::fromUtf8(QJsonDocument(value).toJson(QJsonDocument::Compact)));
            }
        } else if (type == QStringLiteral("schema") || type == QStringLiteral("object.create")
                   || type == QStringLiteral("capabilities")) {
            QStringList names;
            for (const QJsonValue& entry : entries) {
                names.append(nameOf(entry));
            }
            lines.append(type + QLatin1Char(' ') + key + QLatin1Char(' ')
                         + message.value(QStringLiteral("class")).toString() + QLatin1Char(' ')
                         + names.join(QLatin1Char(',')));
        }
    }
    return lines;
}

bool saw(const QStringList& names, const QList<QByteArray>& received)
{
    return std::any_of(received.cbegin(), received.cend(), [&names](const QByteArray& wire) {
        return std::any_of(names.cbegin(), names.cend(),
                           [&wire](const QString& name) { return wire.contains(name.toUtf8()); });
    });
}

// One Core and one remote window.
struct Link {
    Core core{true};
    RadioModel remote{RadioModel::Role::Remote};
    SettingsProxy settings;
    StationClient client{&remote, &settings};
    QPointer<LoopbackTransport> stationEnd;
    QPointer<LoopbackTransport> clientEnd;

    // Again for the next session; a retired transport deletes itself.
    bool connect(QObject* owner)
    {
        stationEnd = std::make_unique<LoopbackTransport>(QStringLiteral("voice-Core"), owner).release();
        clientEnd = std::make_unique<LoopbackTransport>(QStringLiteral("voice-window"), owner).release();
        QSignalSpy completed(&client, &StationClient::handshakeComplete);
        stationEnd->linkTo(clientEnd);
        client.startSession(clientEnd, core.server->token());
        core.server->acceptTransport(stationEnd);
        return QTest::qWaitFor([&] { return completed.count() == 1; }, kHarnessWaitMs)
            && QTest::qWaitFor([&] { return remote.sliceById(0) != nullptr; }, kHarnessWaitMs);
    }
    SliceModel* slice() const { return core.model->sliceById(0); }
    SliceModel* mirrored() const { return remote.sliceById(0); }

    // As a Core with these modes would send its catalogue.
    void catalogue(const QList<int>& ids)
    {
        QJsonArray modes;
        for (const int id : ids) {
            modes.append(QJsonObject{{QStringLiteral("id"), id}});
        }
        const QJsonObject json{{QStringLiteral("modes"), modes},
                               {QStringLiteral("radeV2Enabled"), true}};
        stationEnd->sendText(SessionMessages::encode(SessionMessages::delta(
            "catalog", {MirrorUpdate{0, "json", MirrorWireKind::Utf8,
                                     QString::fromUtf8(QJsonDocument(json).toJson(
                                         QJsonDocument::Compact))}})));
    }

    // The Core's answer to one write of slice A: empty when it took it.
    QString answerTo(const MirrorUpdate& update, const QByteArray& key = "slice:0")
    {
        const quint32 id = ++m_writeId;
        clientEnd->sendText(
            SessionMessages::encode(SessionMessages::propertyWrite(key, {update}, id)));
        QString reason = QStringLiteral("no answer");
        (void)QTest::qWaitFor([&] {
            for (const QByteArray& wire : clientEnd->received()) {
                SessionMessage reply;
                if (SessionMessages::decode(wire, &reply)
                    && reply.kind == SessionMessageKind::PropertyResult && reply.writeId == id
                    && reply.propertyResults.size() == 1) {
                    reason = reply.propertyResults.first().accepted
                        ? QString() : reply.propertyResults.first().reason;
                    return true;
                }
            }
            return false;
        }, kHarnessWaitMs);
        return reason;
    }
    QString answerToMode(DSPMode mode)
    {
        return answerTo({0, "dspMode", MirrorWireKind::Enum, qlonglong(mode)});
    }

private:
    quint32 m_writeId{9000};
};

} // namespace

class TstDigitalVoiceLink : public QObject {
    Q_OBJECT

    static void settle()
    {
        AppSettings::instance().clear();
        AppSettings::instance().setValue(QStringLiteral("MondrianModel"), QStringLiteral("Lite"));
        AppSettings::instance().setValue(QStringLiteral("MondrianModelVersion"),
                                         QStringLiteral(NEREUSSDR_VERSION));
    }

    // The session of a peer that declared `version`, with slice A in `mode`.
    // The last step of it is the lost signal.
    static QList<QByteArray> sessionOf(int version, DSPMode mode)
    {
        settle();  // each session starts from the same settings
        Core core;
        Device device;
        core.pair(device);
        SliceModel* const slice = core.model->sliceById(0);
        QHash<QByteArray, int> asks = kHolder;
        asks.insert(QByteArrayLiteral("radeStatus"), version);
        asks.insert(QByteArrayLiteral("radeReason"), 1);
        LoopbackTransport* const app = core.signIn(device, asks);
        if (!admitted(app)) {
            return {};
        }
        const auto arrived = [app](const char* name, const QJsonValue& value) {
            return QTest::qWaitFor([&] {
                return latest(app->received(), kSlice, QString::fromLatin1(name)) == value;
            }, kHarnessWaitMs);
        };
        slice->setDspMode(mode);
        if (!arrived("dspMode", int(mode))
            || (isNeuralVoiceDspMode(mode)
                && !QTest::qWaitFor([&] { return core.model->voiceModeReady(0); }, kHarnessWaitMs))) {
            return {};
        }
        slice->setLastRadeRxCallsign(QStringLiteral("W1AW"));
        slice->setSnrDb(7.0);
        slice->setRadeFreqOffsetHz(12.0);
        slice->setRadeSynced(true);
        if (!arrived("radeSynced", true)) {
            return {};
        }
        // Alone, so that a peer below 4 must be sent nothing at all.
        slice->setLastDigitalVoiceGrid(QStringLiteral("FN31"));
        slice->setDigitalVoiceNotice(QStringLiteral("NORA V2 cannot send your callsign."));
        slice->setMondrianLite(true);
        QTest::qWait(200);
        slice->setDigitalVoiceHeard(QStringLiteral("PACE V1|on"));
        core.model->setShowDigitalVoiceHeard(false);
        QTest::qWait(200);
        slice->setRadeSynced(false);
        if (!arrived("radeSynced", false)) {
            return {};
        }
        return app->received();
    }

private slots:
    void init()
    {
        settle();
        voicetest::openScripts(std::make_shared<voicetest::Script>());
    }
    void cleanup() { NeuralVoiceChannel::setOpenerForTest({}); }

    void policy_outboundGatedAndLast()
    {
        const QMetaObject& meta = SliceModel::staticMetaObject;
        int place = meta.propertyCount() - int(kVersion4.size()) - 1;
        for (const QString& name : kVersion4) {
            const QByteArray property = name.toLatin1();
            // Last, so every earlier property keeps its place on the wire.
            QCOMPARE(meta.indexOfProperty(property.constData()), place++);
            QVERIFY(!MirrorPolicy::inboundAllowed("SliceModel", property));
            const MirrorPolicy::FeatureGate* const gate =
                MirrorPolicy::featureGateFor("SliceModel", property);
            QVERIFY(gate != nullptr);
            QCOMPARE(QByteArray(gate->feature), QByteArrayLiteral("radeStatus"));
            QCOMPARE(gate->minVersion, 4);
        }
        QCOMPARE(meta.indexOfProperty(kHeard.toLatin1().constData()), place);
        QVERIFY(!MirrorPolicy::inboundAllowed("SliceModel", kHeard.toLatin1()));
        const QMetaObject& radio = RadioModel::staticMetaObject;
        QCOMPARE(radio.indexOfProperty(kShowHeard.toLatin1().constData()),
                 radio.propertyCount() - 1);
        QVERIFY(MirrorPolicy::inboundAllowed("RadioModel", kShowHeard.toLatin1()));
        for (const auto& [owner, name] : {std::pair{"SliceModel", kHeard},
                                         std::pair{"RadioModel", kShowHeard}}) {
            const MirrorPolicy::FeatureGate* const gate =
                MirrorPolicy::featureGateFor(owner, name.toLatin1());
            QVERIFY(gate != nullptr);
            QCOMPARE(QByteArray(gate->feature), QByteArrayLiteral("radeStatus"));
            QCOMPARE(gate->minVersion, 5);
        }
    }

    // A version 3 peer is sent what a version 4 peer is, message for message,
    // less the three; also with the slice in one of the new modes.
    void aVersion3SessionIsAsItWas_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::newRow("USB") << DSPMode::USB;
        QTest::newRow("RADE") << DSPMode::RADE_U;
        QTest::newRow("NORA V2") << DSPMode::NORA2;
        QTest::newRow("PACE V1") << DSPMode::PACE;
        QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN;
    }
    void aVersion3SessionIsAsItWas()
    {
        QFETCH(DSPMode, mode);
        const QList<QByteArray> three = sessionOf(3, mode);
        const QList<QByteArray> four = sessionOf(4, mode);
        QVERIFY(!three.isEmpty() && !four.isEmpty());
        QCOMPARE(capability(three, QStringLiteral("radeStatusVersion")), 3);
        QCOMPARE(capability(four, QStringLiteral("radeStatusVersion")), 4);
        QVERIFY(!saw(kVersion4, three));
        QVERIFY(!saw(kVersion5, three) && !saw(kVersion5, four));
        QCOMPARE(latest(four, kSlice, kVersion4.at(0)).toString(), QStringLiteral("FN31"));
        QCOMPARE(latest(four, kSlice, kVersion4.at(1)).toString(),
                 QStringLiteral("NORA V2 cannot send your callsign."));
        QCOMPARE(latest(four, kSlice, kVersion4.at(2)).toBool(), true);

        const QStringList before = linesOf(three, kVersion4);
        const QStringList now = linesOf(four, kVersion4);
        QVERIFY(before.size() > 10);
        for (qsizetype n = 0; n < std::min(before.size(), now.size()); ++n) {
            QCOMPARE(before.at(n), now.at(n));
        }
        QCOMPARE(before.size(), now.size());

        QCOMPARE(latest(three, kSlice, QStringLiteral("dspMode")).toInt(), int(mode));
        QCOMPARE(latest(three, kSlice, QStringLiteral("radeReceivePolicy")).toInt(), 0);
        QCOMPARE(latest(three, kSlice, QStringLiteral("radeDetectedMode")).toString(), QString());
        if (isNeuralVoiceDspMode(mode)) {
            const std::pair<int, int> passband = digitalVoiceAudioPassband(mode);
            QCOMPARE(latest(three, kSlice, QStringLiteral("filterLow")).toInt(), passband.first);
            QCOMPARE(latest(three, kSlice, QStringLiteral("filterHigh")).toInt(), passband.second);
        }
    }

    // A version 4 peer is sent what a version 5 peer is, less the two, and may
    // not change the setting.
    void aVersion4SessionIsAsItWas()
    {
        const QList<QByteArray> four = sessionOf(4, DSPMode::USB);
        const QList<QByteArray> five = sessionOf(5, DSPMode::USB);
        QVERIFY(!four.isEmpty() && !five.isEmpty());
        QCOMPARE(capability(four, QStringLiteral("radeStatusVersion")), 4);
        QCOMPARE(capability(five, QStringLiteral("radeStatusVersion")), 5);
        // In no message of any kind, the Core's settings included.
        for (const QByteArray& wire : four) {
            QVERIFY(!wire.toLower().contains("digitalvoiceheard"));
        }
        QCOMPARE(latest(five, kSlice, kHeard).toString(), QStringLiteral("PACE V1|on"));
        QCOMPARE(latest(five, QStringLiteral("radio"), kShowHeard), QJsonValue(false));
        const QStringList before = linesOf(four, kVersion5);
        QVERIFY(before.size() > 10);
        QCOMPARE(before, linesOf(five, kVersion5));
    }

    void theModeHeardAndTheSettingReachAWindow()
    {
        const QString key = QStringLiteral("ShowDigitalVoiceHeard");
        Link link;
        QVERIFY(!link.remote.digitalVoiceHeardAvailable());
        QSignalSpy available(&link.remote, &RadioModel::digitalVoiceHeardAvailabilityChanged);
        QVERIFY(link.connect(this));
        QVERIFY(link.remote.digitalVoiceHeardAvailable());
        QCOMPARE(available.count(), 1);
        QVERIFY(link.remote.showDigitalVoiceHeard());
        QCOMPARE(link.mirrored()->digitalVoiceHeard(), QString());
        link.slice()->setDigitalVoiceHeard(QStringLiteral("NORA V2|on"));
        QTRY_COMPARE(link.mirrored()->digitalVoiceHeard(), QStringLiteral("NORA V2|on"));
        link.slice()->setDigitalVoiceHeard(QStringLiteral("NORA V2|ended"));
        QTRY_COMPARE(link.mirrored()->digitalVoiceHeard(), QStringLiteral("NORA V2|ended"));
        QVERIFY(!link.answerTo({0, kHeard.toLatin1(), MirrorWireKind::Utf8, QString()}).isEmpty());

        // From the window to the Core, which saves it, and back.
        link.remote.setShowDigitalVoiceHeard(false);
        QTRY_VERIFY(!link.core.model->showDigitalVoiceHeard());
        QCOMPARE(AppSettings::instance().value(key).toString(), QStringLiteral("False"));
        link.core.model->setShowDigitalVoiceHeard(true);
        QTRY_VERIFY(link.remote.showDigitalVoiceHeard());
        QCOMPARE(AppSettings::instance().value(key).toString(), QStringLiteral("True"));

        // An older Core: nothing new, the old suggestion still, and the switch
        // does nothing.
        link.slice()->setDspMode(DSPMode::RADE_U);
        link.client.declareFeatureForTest(QByteArrayLiteral("radeStatus"), 4);
        QVERIFY(link.connect(this));
        QCOMPARE(link.client.capabilities().radeStatusVersion, 4);
        QVERIFY(!link.remote.digitalVoiceHeardAvailable());
        QTRY_COMPARE(link.mirrored()->digitalVoiceHeard(), QString());
        link.slice()->setRadeVersionHint(QStringLiteral("RADE2-U|14236000|0"));
        QTRY_COMPARE(link.mirrored()->radeVersionHint(), QStringLiteral("RADE2-U|14236000|0"));
        link.remote.setShowDigitalVoiceHeard(false);
        QVERIFY(link.remote.showDigitalVoiceHeard());
        QCOMPARE(link.answerTo({0, kShowHeard.toLatin1(), MirrorWireKind::Bool, false}, "radio"),
                 QStringLiteral("Update this app to change Show Digital Voice Modes Heard on this "
                                "Core."));
        QVERIFY(link.core.model->showDigitalVoiceHeard());
        link.client.disconnectFromStation(QStringLiteral("test complete"));
        QVERIFY(!link.remote.digitalVoiceHeardAvailable());
    }

    void aRemoteWindowChoosesAndShowsThem_data() { addModes(); }
    void aRemoteWindowChoosesAndShowsThem()
    {
        QFETCH(DSPMode, mode);
        Link link;
        QVERIFY(link.connect(this));
        QCOMPARE(link.client.capabilities().radeStatusVersion, 5);
        QTRY_VERIFY(link.client.coreOffersMode(mode));
        link.mirrored()->setDspMode(mode);
        QTRY_COMPARE(link.slice()->dspMode(), mode);
        QTRY_VERIFY(link.core.model->voiceModeReady(0));
        QTRY_COMPARE(link.mirrored()->mondrianLite(), mode == DSPMode::MONDRIAN);

        const QString notice =
            digitalVoiceDisplayName(mode) + QStringLiteral(" cannot send your callsign.");
        link.slice()->setLastDigitalVoiceGrid(QStringLiteral("FN31"));
        link.slice()->setLastRadeRxCallsign(QStringLiteral("W1AW"));
        link.slice()->setDigitalVoiceNotice(notice);
        QTRY_COMPARE(link.mirrored()->lastDigitalVoiceGrid(), QStringLiteral("FN31"));
        QTRY_COMPARE(link.mirrored()->lastRadeRxCallsign(), QStringLiteral("W1AW"));
        QTRY_COMPARE(link.mirrored()->digitalVoiceNotice(), notice);
        // The next signal starts.
        link.slice()->setLastRadeRxCallsign({});
        link.slice()->setLastDigitalVoiceGrid({});
        QTRY_COMPARE(link.mirrored()->lastDigitalVoiceGrid(), QString());
        QTRY_COMPARE(link.mirrored()->lastRadeRxCallsign(), QString());

        // The same window on a Core that has only version 3 keeps nothing.
        link.slice()->setLastDigitalVoiceGrid(QStringLiteral("FN31"));
        QTRY_COMPARE(link.mirrored()->lastDigitalVoiceGrid(), QStringLiteral("FN31"));
        link.client.declareFeatureForTest(QByteArrayLiteral("radeStatus"), 3);
        QVERIFY(link.connect(this));
        QCOMPARE(link.client.capabilities().radeStatusVersion, 3);
        QTRY_COMPARE(link.mirrored()->lastDigitalVoiceGrid(), QString());
        QCOMPARE(link.mirrored()->digitalVoiceNotice(), QString());
        QVERIFY(!link.mirrored()->mondrianLite());
        QCOMPARE(link.mirrored()->dspMode(), mode);
        QVERIFY(link.client.schemaNamesOnlyLocal().isEmpty());
        link.client.disconnectFromStation(QStringLiteral("test complete"));
        QVERIFY(!link.client.coreOffersMode(mode));
    }

    void anOlderCoreIsAskedForNothing_data() { addModes(); }
    void anOlderCoreIsAskedForNothing()
    {
        QFETCH(DSPMode, mode);
        Link link;
        QVERIFY(link.connect(this));
        QTRY_VERIFY(link.client.coreOffersMode(mode));
        QSignalSpy changed(&link.remote, &RadioModel::coreModesChanged);
        QList<int> ids(16);
        std::iota(ids.begin(), ids.end(), 0);
        link.catalogue(ids);
        QTRY_VERIFY(!link.client.coreOffersMode(mode));
        QCOMPARE(changed.count(), 1);
        QVERIFY(link.client.coreOffersMode(DSPMode::USB));
        QVERIFY(link.client.coreOffersMode(DSPMode::RADE_U));
        QVERIFY(link.client.coreOffersMode(DSPMode::RADE2_L));
        QCOMPARE(digitalVoiceNeedsCoreUpdate(mode),
                 QStringLiteral("Update the Core to use %1.").arg(digitalVoiceDisplayName(mode)));

        const DSPMode was = link.mirrored()->dspMode();
        link.stationEnd->clearReceived();
        link.mirrored()->setDspMode(mode);
        QCOMPARE(link.mirrored()->dspMode(), was);
        QTest::qWait(300);
        QVERIFY(!link.stationEnd->receivedKinds().contains(QByteArrayLiteral("property.write")));
        QCOMPARE(link.slice()->dspMode(), was);

        // By number, not by place: RADE V2 left out moves the three up.
        link.catalogue({0, 1, 12, 13, int(mode)});
        QTRY_VERIFY(link.client.coreOffersMode(mode));
        QVERIFY(!link.client.coreOffersMode(DSPMode::DIGU));
        link.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Spec 7.3: what an older desktop does with a number it does not know.
    void aModeNumberFromTheFutureKeepsTheSession()
    {
        Link link;
        QVERIFY(link.connect(this));
        const DSPMode was = link.mirrored()->dspMode();
        link.catalogue({0, 1, 99});
        const MirrorSchema& schema = MirrorSchema::forObject(link.slice());
        const MirrorProperty* const property = schema.byName("dspMode");
        QVERIFY(property != nullptr);
        link.stationEnd->sendText(SessionMessages::encode(SessionMessages::delta(
            "slice:0", {MirrorUpdate{property->ordinal, "dspMode", MirrorWireKind::Enum, 99LL}})));
        link.slice()->setFrequency(14236000.0);
        QTRY_COMPARE(link.mirrored()->frequency(), 14236000.0);
        QCOMPARE(link.mirrored()->dspMode(), was);
        QVERIFY(link.client.stationLinkReady());
        link.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    void aReceiveChoiceIsRefused_data() { addModes(); }
    void aReceiveChoiceIsRefused()
    {
        QFETCH(DSPMode, mode);
        Link link;
        QVERIFY(link.connect(this));
        link.slice()->setDspMode(DSPMode::RADE_U);
        link.slice()->setRadeReceivePolicy(5);
        QCOMPARE(link.slice()->radeReceivePolicy(), 5);
        QCOMPARE(link.answerToMode(mode), QString());
        QCOMPARE(link.slice()->dspMode(), mode);
        QCOMPARE(link.slice()->radeReceivePolicy(), 0);
        for (const qlonglong policy : {1LL, 4LL, 9LL}) {
            QCOMPARE(link.answerTo({0, "radeReceivePolicy", MirrorWireKind::Int64, policy}),
                     digitalVoiceDisplayName(mode)
                         + QStringLiteral(" has one version and always uses USB."));
        }
        QCOMPARE(link.answerTo({0, "radeReceivePolicy", MirrorWireKind::Int64, 0LL}), QString());
        QCOMPARE(link.slice()->radeReceivePolicy(), 0);
        link.client.disconnectFromStation(QStringLiteral("test complete"));
    }

    // Locked or transmitting: the answer RADE gets, in the same words.
    void choosingOneIsRefusedAsForRade_data() { addModes(); }
    void choosingOneIsRefusedAsForRade()
    {
        QFETCH(DSPMode, mode);
        Link link;
        QVERIFY(link.connect(this));
        SliceModel* const slice = link.slice();
        slice->setTxSlice(true);
        slice->setDspMode(DSPMode::RADE_U);
        slice->setRadeReceivePolicy(5);
        slice->setLocked(true);
        const QString locked = link.answerToMode(DSPMode::RADE_L);
        QVERIFY(!locked.isEmpty());
        QCOMPARE(link.answerToMode(mode), locked);
        slice->setLocked(false);

        MoxController* const mox = link.core.model->moxController();
        mox->setMoxCheck({});
        mox->setMox(true); // logical test state only, no radio transport
        QVERIFY(link.core.model->isTransmitting());
        const QString onAir = link.answerToMode(DSPMode::RADE_L);
        QVERIFY(!onAir.isEmpty());
        QCOMPARE(link.answerToMode(mode), onAir);
        QCOMPARE(slice->dspMode(), DSPMode::RADE_U);
        mox->setMox(false);
        link.client.disconnectFromStation(QStringLiteral("test complete"));
    }
};

QTEST_MAIN(TstDigitalVoiceLink)
#include "tst_digital_voice_link.moc"
