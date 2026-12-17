// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-10-12 — J.J. Boyd (KG4VCF); AI-assisted via OpenAI Codex.
// no-port-check: NereusSDR-original.
#include "MultiDeviceHarness.h"
#include "core/session/StationClient.h"
#include "core/settings/SettingsProxy.h"
#include "gui/widgets/VfoWidget.h"
#include <QComboBox>
#include <QSignalSpy>

class TestRadeV2LinkGate : public QObject {
    Q_OBJECT
    struct Link {
        Core core{true};
        RadioModel remote{RadioModel::Role::Remote};
        SettingsProxy settings;
        StationClient client{&remote, &settings};
        QPointer<LoopbackTransport> stationEnd;
        QPointer<LoopbackTransport> clientEnd;
        static LoopbackTransport* ownedTransport(const QString& description, QObject* owner)
        {
            // Session replacement schedules the retired transport for deletion.
            // Qt parent ownership, as in the existing station-link fixtures.
            return std::make_unique<LoopbackTransport>(description, owner).release();
        }
        explicit Link(QObject* owner)
            : stationEnd(ownedTransport(QStringLiteral("V2-Core"), owner))
            , clientEnd(ownedTransport(QStringLiteral("V2-client"), owner)) {}

        bool connect()
        {
            QSignalSpy completed(&client, &StationClient::handshakeComplete);
            stationEnd->linkTo(clientEnd);
            client.startSession(clientEnd, core.server->token());
            core.server->acceptTransport(stationEnd);
            return QTest::qWaitFor([&] { return completed.count() == 1; });
        }
        void catalog(const QJsonValue& enabled)
        {
            QJsonObject json{{QStringLiteral("modes"), QJsonArray{
                QJsonObject{{QStringLiteral("id"), 14}}, QJsonObject{{QStringLiteral("id"), 15}}}}};
            if (!enabled.isUndefined()) { json.insert(QStringLiteral("radeV2Enabled"), enabled); }
            stationEnd->sendText(SessionMessages::encode(SessionMessages::delta("catalog", {
                MirrorUpdate{0, "json", MirrorWireKind::Utf8,
                    QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact))}})));
        }
    };
private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }
    void coreCatalogControlsRemoteChoicesAndResetsOnDisconnect()
    {
        Link link(this);
        QVERIFY(link.connect());
        QCOMPARE(link.remote.radeV2Enabled(), link.core.model->radeV2Enabled());
        VfoWidget vfo;
        vfo.setRadioModel(&link.remote);
        QComboBox* combo = nullptr;
        for (QComboBox* candidate : vfo.findChildren<QComboBox*>()) {
            if (candidate->findData(QStringLiteral("RADE-U")) >= 0) { combo = candidate; break; }
        }
        QVERIFY(combo);
        QSignalSpy requests(&vfo, &VfoWidget::modeChanged);
        StationCapabilities caps = link.client.capabilities();
        caps.audioQualityVersion = 0;
        link.stationEnd->sendText(SessionMessages::encode(SessionMessages::capabilities(caps.toUpdates())));
        link.catalog(true);
        QTRY_VERIFY(link.remote.radeV2Enabled());
        QTRY_VERIFY(combo->findData(QStringLiteral("RADE2-U")) >= 0);
        for (const QJsonValue& flag : {QJsonValue(false), QJsonValue("true"), QJsonValue(1),
                                       QJsonValue(QJsonValue::Undefined)}) {
            link.catalog(flag);
            QTRY_VERIFY(!link.remote.radeV2Enabled());
            QTRY_COMPARE(combo->findData(QStringLiteral("RADE2-U")), -1);
            link.catalog(true);
            QTRY_VERIFY(link.remote.radeV2Enabled());
        }
        QCOMPARE(requests.count(), 0);
        LoopbackTransport* replacementCore = Link::ownedTransport(QStringLiteral("replacement-Core"), this);
        LoopbackTransport* replacementClient = Link::ownedTransport(QStringLiteral("replacement-client"), this);
        replacementCore->linkTo(replacementClient);
        QSignalSpy completed(&link.client, &StationClient::handshakeComplete);
        const QPointer<LoopbackTransport> retiredClient = link.clientEnd;
        link.client.startSession(replacementClient, link.core.server->token());
        QVERIFY(!link.remote.radeV2Enabled());
        // Qt has scheduled deletion, but has not drained it yet. A stale
        // catalogue from the retired sender cannot authorize this session.
        QVERIFY(retiredClient);
        emit retiredClient->textReceived(SessionMessages::encode(SessionMessages::delta("catalog", {
            MirrorUpdate{0, "json", MirrorWireKind::Utf8, QStringLiteral("{\"radeV2Enabled\":true}")}})));
        QVERIFY(!link.remote.radeV2Enabled());
        link.core.server->acceptTransport(replacementCore);
        QTRY_COMPARE(completed.count(), 1);
        QTRY_COMPARE(link.remote.radeV2Enabled(), link.core.model->radeV2Enabled());
        replacementCore->sendText(SessionMessages::encode(SessionMessages::delta("catalog", {
            MirrorUpdate{0, "json", MirrorWireKind::Utf8, QStringLiteral("{\"radeV2Enabled\":true}")}})));
        QTRY_VERIFY(link.remote.radeV2Enabled());
        link.client.disconnectFromStation(QStringLiteral("gate test"));
        QVERIFY(!link.remote.radeV2Enabled());
        QCOMPARE(combo->findData(QStringLiteral("RADE2-U")), -1);
        QCOMPARE(requests.count(), 0);
    }
    void inboundCurrentV2SurvivesWithoutOfferingNewV2Writes()
    {
        Link link(this);
        const QString key = QStringLiteral("Slice0/Band20m/DspMode");
        AppSettings::instance().setValue(key, 15);
        link.core.model->sliceById(0)->restoreFromSettings(Band::Band20m);
        QVERIFY(link.connect());
        QTRY_COMPARE(link.remote.sliceById(0)->dspMode(), DSPMode::RADE2_L);
        link.catalog(QJsonValue(QJsonValue::Undefined));
        QTRY_VERIFY(!link.remote.radeV2Enabled());
        SliceModel* slice = link.remote.sliceById(0);
        slice->setDspMode(DSPMode::RADE2_U);
        QCOMPARE(slice->dspMode(), DSPMode::RADE2_L);
        QCOMPARE(AppSettings::instance().value(key).toInt(), 15);
    }
    void receivePolicyAndDetectedModeRoundTrip()
    {
        Link link(this);
        SliceModel* core = link.core.model->sliceById(0);
        core->setDspMode(DSPMode::RADE_U);
        core->setRadeReceivePolicy(1);
        QVERIFY(link.connect());
        QCOMPARE(link.client.capabilities().radeStatusVersion, 3);
        SliceModel* remote = link.remote.sliceById(0);
        QVERIFY(remote);
        QTRY_COMPARE(link.remote.radeAutoAvailable(), link.core.model->radeV2Enabled());
        if (!link.core.model->radeV2Enabled()) {
            QCOMPARE(remote->radeReceivePolicy(), 0);
            return;
        }
        QTRY_COMPARE(remote->radeReceivePolicy(), 1);
        core->setRadeDetectedMode(QStringLiteral("RADE-L"));
        QTRY_COMPARE(remote->radeDetectedMode(), QStringLiteral("RADE-L"));
        QCOMPARE(remote->dspMode(), DSPMode::RADE_U);
        remote->setRadeReceivePolicy(5);
        QTRY_COMPARE(core->radeReceivePolicy(), 5);
        QTRY_VERIFY(remote->radeDetectedMode().isEmpty());
        // This change first emits a policy reset, then a mode change,
        // then the same policy as before in a single coalesced batch.
        remote->setDspMode(DSPMode::RADE2_U);
        remote->setRadeReceivePolicy(5);
        QTRY_COMPARE(core->dspMode(), DSPMode::RADE2_U);
        QCOMPARE(core->radeReceivePolicy(), 5);
        remote->setDspMode(DSPMode::RADE_L);
        QTRY_COMPARE(core->dspMode(), DSPMode::RADE_L);
        QCOMPARE(core->radeReceivePolicy(), 0);
        link.client.disconnectFromStation(QStringLiteral("gate test"));
        QVERIFY(!link.remote.radeAutoAvailable());
    }
    void coreRefusesInvalidOrUnavailableSelection()
    {
        Link link(this);
        SliceModel* core = link.core.model->sliceById(0);
        core->setDspMode(DSPMode::RADE_U);
        QVERIFY(link.connect());
        quint32 id = 80;
        const auto refused = [&](const MirrorUpdate& update) {
            ++id;
            link.clientEnd->sendText(SessionMessages::encode(
                SessionMessages::propertyWrite("slice:0", {update}, id)));
            QTRY_VERIFY(([&] {
                for (const QByteArray& wire : link.clientEnd->received()) {
                    SessionMessage reply;
                    if (SessionMessages::decode(wire, &reply)
                        && reply.kind == SessionMessageKind::PropertyResult && reply.writeId == id) {
                        return reply.propertyResults.size() == 1 && !reply.propertyResults.first().accepted
                            && !reply.propertyResults.first().reason.isEmpty();
                    }
                }
                return false;
            })());
            QCOMPARE(core->radeReceivePolicy(), 0);
        };
        refused({0, "radeReceivePolicy", MirrorWireKind::Int64, 4294967297LL});
        refused({0, "radeDetectedMode", MirrorWireKind::Utf8, QStringLiteral("RADE2-L")});
        QVERIFY(core->radeDetectedMode().isEmpty());
        const MirrorUpdate select{0, "radeReceivePolicy", MirrorWireKind::Int64, 1LL};
        if (!link.core.model->radeV2Enabled()) {
            refused(select);
        }
        core->setLocked(true);
        refused(select);
        core->setLocked(false);
        MoxController* const mox = link.core.model->moxController();
        mox->setMoxCheck({});
        mox->setMox(true); // logical test state only, no radio transport
        QVERIFY(link.core.model->stationOnAirRefusal(nullptr));
        refused(select);
        mox->setMox(false);
    }
    void coreRejectsDisabledRawV2RequestsWithReason()
    {
        Link link(this);
        QVERIFY(link.connect());
        if (!qEnvironmentVariableIsSet("NEREUS_ENABLE_RADE_V2")) {
            QVERIFY(link.core.model->radeV2Enabled());
            QTRY_VERIFY(link.remote.radeV2Enabled());
        }
        const DSPMode original = link.core.model->sliceById(0)->dspMode();
        link.clientEnd->sendText(SessionMessages::encode(SessionMessages::propertyWrite("slice:0", {
            MirrorUpdate{0, "dspMode", MirrorWireKind::Enum, qlonglong(14)}}, 71)));
        SessionMessage result;
        QTRY_VERIFY(([&] {
            for (const QByteArray& wire : link.clientEnd->received()) {
                SessionMessage candidate;
                if (SessionMessages::decode(wire, &candidate)
                    && candidate.kind == SessionMessageKind::PropertyResult && candidate.writeId == 71) {
                    result = candidate;
                    return true;
                }
            }
            return false;
        })());
        QCOMPARE(result.propertyResults.size(), 1);
        if (link.core.model->radeV2Enabled()) {
            QVERIFY2(result.propertyResults.first().accepted, qPrintable(result.propertyResults.first().reason));
            QCOMPARE(link.core.model->sliceById(0)->dspMode(), DSPMode::RADE2_U);
        } else {
            QVERIFY(!result.propertyResults.first().accepted);
            QVERIFY(result.propertyResults.first().reason.contains(QStringLiteral("NEREUS_ENABLE_RADE_V2=1")));
            QCOMPARE(link.core.model->sliceById(0)->dspMode(), original);
        }
    }
};
QTEST_MAIN(TestRadeV2LinkGate)
#include "tst_rade_v2_link_gate.moc"
