// no-port-check: NereusSDR-original CAT model integration regressions.
// 2026-10-04 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-06 Band up and down follow each receiver's Thetis band list.
//            J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-22 signedReadbackRepresentability reads filter edges in FM with
//            nonzero width, as the slice now constrains filters (Thetis
//            ConstrainFilter). J.J. Boyd (KG4VCF), with AI-assisted
//            transformation via Claude Code.
// 2026-10-22 filterRepliesFollowTheConstraint: ZZSF/ZZFL replies after a
//            clamp, the 10 Hz minimum width and a readback at the cap; two
//            SH cases expect the 10 Hz minimum width (110, was 0).
//            J.J. Boyd (KG4VCF), with AI-assisted transformation via
//            Claude Code.
// 2026-10-26 CI load round: the fixture rows in two ctest entries (it
//            timed out at six times its quiet 20 s on a busy runner).
//            J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
#include <QtTest>
#define private public
#include "core/MoxController.h"
#undef private
#include "core/cat/CatService.h"
#include "core/SliceOwnership.h"
#include "core/AppSettings.h"
#include "core/RadioConnection.h"
#include "core/TxSliceArbiter.h"
#define private public
#include "core/MoxController.h"
#undef private
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <algorithm>
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "TestFunctionGroups.h"
using namespace NereusSDR;
class RxCatMockConnection : public RadioConnection {
    Q_OBJECT
public:
    // Ordered log of setTxDrive() argument values.
    QList<int> txDriveLog;
    // Ordered log of setTxFrequency() argument values (TUNE VFO offset).
    QList<quint64> txFreqLog;

    explicit RxCatMockConnection(QObject* parent = nullptr)
        : RadioConnection(parent)
    {
        setState(ConnectionState::Connected);
    }

    // ── Pure-virtual overrides ────────────────────────────────────────────────
    void init() override {}
    void connectToRadio(const NereusSDR::RadioInfo&) override {}
    void disconnect() override {}
    void setReceiverFrequency(int, quint64) override {}
    void setTxFrequency(quint64 hz) override { txFreqLog.append(hz); }
    void setActiveReceiverCount(int) override {}
    void setSampleRate(int) override {}
    void setAttenuator(int) override {}
    void setPreamp(bool) override {}
    void setTxDrive(int level) override { txDriveLog.append(level); }
    void sendTxIq(const float*, int) override {}
    void setWatchdogEnabled(bool) override {}
    void setAntennaRouting(AntennaRouting) override {}
    void setMox(bool) override {}
    void setTrxRelay(bool) override {}
    void setMicBoost(bool) override {}
    void setLineIn(bool) override {}
    void setMicTipRing(bool) override {}
    void setMicBias(bool) override {}
    void setLineInGain(int) override {}
    void setUserDigOut(quint8) override {}
    void setPuresignalRun(bool) override {}
    void setMicPTTDisabled(bool) override {}
    void setMicXlr(bool) override {}
};



// The fixtures this file executes: fixtureExecution's rows and the
// entries main() deals them to read this one list.
static bool executedHere(const QJsonObject& fixture)
{
    return fixture.value(QStringLiteral("executionStatus")).toString()
        == QStringLiteral("executed-task-5");
}

class TstCatRxCommands : public QObject {
 Q_OBJECT
    quint64 start(RadioModel& model, bool secondary=true) {
        CatEndpointConfig config; config.binding.primarySliceId=0; if (secondary) { config.binding.secondarySliceId=2; }
        if (!model.catService()->applyChannelConfig(1,config)) { return 0; }
        model.catService()->startConfigured(); const quint64 id=model.catService()->openSession(1,CatTransportKind::Tester);
        // Exercise transport-authorized selection with the in-process tester seam.
        if (id) { model.catService()->session(id)->context().transmitAllowed=true; }
        return id;
    }
    void slices(RadioModel& model) {
        model.addSlice(); model.addSlice(); model.addSlice(); model.removeSlice(1);
        model.sliceOwnership()->setOwner(0,SliceOwnership::stationDevice()); model.sliceOwnership()->setOwner(2,SliceOwnership::stationDevice());
        model.sliceById(0)->setFrequency(14074000); model.sliceById(2)->setFrequency(7074000);
        for (SliceModel* slice : model.slices()) { slice->setDspMode(DSPMode::USB); slice->setStepHz(100); slice->setFilter(100,3000); slice->setRitHz(-123); slice->setXitHz(456); }
        model.txSliceArbiter()->requestHandoff(0,SliceOwnership::stationDevice());
    }
private slots:
 void init() { AppSettings::instance().clear(); }
 void cleanup() { AppSettings::instance().clear(); }
 void fixtureExecution_data() {
    QTest::addColumn<QJsonObject>("fixture");
    QFile file(QFINDTESTDATA("data/cat/requests.json")); QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonArray fixtures=QJsonDocument::fromJson(file.readAll()).array(); int count=0;
    for (const QJsonValue& value : fixtures) {
        const QJsonObject fixture=value.toObject(); if (!executedHere(fixture)) { continue; }
        QTest::newRow(qPrintable(fixture.value("id").toString())) << fixture; ++count;
    }
    QCOMPARE(count,158);
 }
 void fixtureExecution() {
    QFETCH(QJsonObject,fixture);
    RxCatMockConnection connection; RadioModel model; model.injectConnectionForTest(&connection);
    model.configureStreamPool(2,3,192000); slices(model);
    const quint64 id=start(model); QVERIFY(id);
    CatService& service=*model.catService();
    const QByteArray frame=fixture.value("request").toString().toLatin1();
    QCOMPARE(service.processFrame(id,frame),fixture.value("expectedReply").toString().toLatin1());
    const QJsonObject state=fixture.value("expectedState").toObject();
    for (auto it=state.begin(); it!=state.end(); ++it) {
        const QString key=it.key(); const QJsonValue value=it.value(); SliceModel* slice=key.startsWith("secondary") ? model.sliceById(2) : model.sliceById(0);
        if (key.endsWith("Hz") && (key.startsWith("primary") || key.startsWith("secondary"))) { QCOMPARE(slice->frequency(),value.toDouble()); }
        else if (key.endsWith("Mode")) { QCOMPARE(int(slice->dspMode()),value.toInt()); }
        else if (key.endsWith("Low")) { QCOMPARE(slice->filterLow(),value.toInt()); }
        else if (key.endsWith("High")) { QCOMPARE(slice->filterHigh(),value.toInt()); }
        else if (key.endsWith("Ctun")) { QCOMPARE(slice->streamCtunPinned(),value.toBool()); }
        else if (key=="ritHz") { QCOMPARE(slice->ritHz(),value.toInt()); }
        else if (key=="xitHz") { QCOMPARE(slice->xitHz(),value.toInt()); }
        else if (key=="ritEnabled") { QCOMPARE(slice->ritEnabled(),value.toBool()); }
        else if (key=="xitEnabled") { QCOMPARE(slice->xitEnabled(),value.toBool()); }
        else if (key=="txSliceId") { QCOMPARE(model.txBoundSlice()->sliceIndex(),value.toInt()); }
        else if (key=="stepHz") { QCOMPARE(slice->stepHz(),value.toInt()); }
        else if (key=="ZZRA") { QCOMPARE(service.globalConfig().rttyOffsetAEnabled,value.toBool()); }
        else if (key=="ZZRB") { QCOMPARE(service.globalConfig().rttyOffsetBEnabled,value.toBool()); }
        else if (key=="ZZRH") { QCOMPARE(service.globalConfig().rttyDiguHz,value.toInt()); }
        else if (key=="ZZRL") { QCOMPARE(service.globalConfig().rttyDiglHz,value.toInt()); }
        else { QFAIL(qPrintable(key)); }
    }
    if (fixture.value("expectedMutation").toString()=="none") {
        QCOMPARE(model.sliceById(0)->frequency(),14074000.0); QCOMPARE(model.sliceById(2)->frequency(),7074000.0);
        QCOMPARE(model.sliceById(0)->dspMode(),DSPMode::USB); QCOMPARE(model.sliceById(2)->dspMode(),DSPMode::USB);
        QCOMPARE(model.sliceById(0)->filterLow(),100); QCOMPARE(model.sliceById(0)->filterHigh(),3000);
        QCOMPARE(model.sliceById(0)->ritHz(),-123); QCOMPARE(model.sliceById(0)->xitHz(),456);
        QCOMPARE(model.txBoundSlice(),model.sliceById(0));
    }
    model.injectConnectionForTest(nullptr);
 }
 void rttyInverseAndNativeReadback() {
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    for (int offset : {2125,-2125}) {
        CatGlobalConfig global=service.globalConfig(); global.rttyOffsetAEnabled=true; global.rttyOffsetBEnabled=true; global.rttyDiguHz=offset; global.rttyDiglHz=offset; QVERIFY(service.applyGlobalConfig(global));
        model.sliceById(0)->setDspMode(DSPMode::DIGU); model.sliceById(2)->setDspMode(DSPMode::DIGL);
        QCOMPARE(service.processFrame(id,"FA00014075000;"),QByteArray()); QCOMPARE(model.sliceById(0)->frequency(),double(14075000-offset)); QCOMPARE(service.processFrame(id,"FA;"),QByteArray("FA00014075000;"));
        QCOMPARE(service.processFrame(id,"FB00007075000;"),QByteArray()); QCOMPARE(model.sliceById(2)->frequency(),double(7075000+offset)); QCOMPARE(service.processFrame(id,"FB;"),QByteArray("FB00007075000;"));
    }
    QCOMPARE(service.processFrame(id,"ZZRA0;"),QByteArray()); model.sliceById(0)->setFrequency(14076000); QCOMPARE(service.processFrame(id,"FA;"),QByteArray("FA00014076000;"));
 }
 void permissionsIncarnationAndCallbackReentry() {
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    model.sliceById(0)->setLocked(true); QCOMPARE(service.processFrame(id,"FA00014075000;"),QByteArray("?;")); QCOMPARE(model.sliceById(0)->frequency(),14074000.0); model.sliceById(0)->setLocked(false);
    QCOMPARE(service.processFrame(id,"FA99999999999;"),QByteArray("?;")); QCOMPARE(model.sliceById(0)->frequency(),14074000.0);
    model.sliceOwnership()->setOwner(0,"foreign"); QCOMPARE(service.processFrame(id,"ZZMD07;"),QByteArray("?;")); QCOMPARE(model.sliceById(0)->dspMode(),DSPMode::USB); model.sliceOwnership()->setOwner(0,SliceOwnership::stationDevice());
    model.moxController()->m_mox=true; model.moxController()->m_currentKeyer=KeyerIdentity::station(PttMode::Cat);
    QCOMPARE(service.processFrame(id,"ZZFH+3200;"),QByteArray("?;")); QCOMPARE(model.sliceById(0)->filterHigh(),3000); QCOMPARE(service.processFrame(id,"ZZFR+3200;"),QByteArray()); model.moxController()->m_mox=false;
    connect(model.sliceById(0),&SliceModel::filterChanged,&service,[&] { service.closeSession(id); });
    QCOMPARE(service.processFrame(id,"ZZSF15002000;"),QByteArray("?;")); QVERIFY(!service.session(id)); QCOMPARE(model.sliceById(0)->filterLow(),500); QCOMPARE(model.sliceById(0)->filterHigh(),2500);
    const quint64 next=service.openSession(1,CatTransportKind::Tester); model.removeSlice(2); QCOMPARE(model.addSlice(),1); QCOMPARE(model.addSlice(),2);
    QCOMPARE(service.processFrame(next,"FB;"),QByteArray("?;")); QCOMPARE(service.processFrame(next,"ZZME01;"),QByteArray("?;")); QCOMPARE(model.slices().size(),3);
 }
 void actualTxSelectionAndStatus() {
    RxCatMockConnection connection; RadioModel model; model.injectConnectionForTest(&connection); slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    QCOMPARE(service.processFrame(id,"FT1;"),QByteArray()); QCOMPARE(model.txBoundSlice(),model.sliceById(2)); QVERIFY(!model.moxController()->isMox());
    QCOMPARE(service.processFrame(id,"ZZSP;"),QByteArray("ZZSP1;"));
    // Thetis ZZSW sets SwapVFOA_BTX absolutely: 1 keeps TX on B, 0 moves it to A.
    QCOMPARE(service.processFrame(id,"ZZSW1;"),QByteArray()); QCOMPARE(model.txBoundSlice(),model.sliceById(2)); QCOMPARE(service.processFrame(id,"ZZSW;"),QByteArray("ZZSW1;"));
    QCOMPARE(service.processFrame(id,"ZZSW0;"),QByteArray()); QCOMPARE(model.txBoundSlice(),model.sliceById(0)); QCOMPARE(service.processFrame(id,"ZZSW0;"),QByteArray()); QCOMPARE(model.txBoundSlice(),model.sliceById(0));
    model.sliceById(0)->setRitEnabled(true); model.sliceById(0)->setXitEnabled(true);
    QCOMPARE(service.processFrame(id,"IF;"),QByteArray("IF000140740000010-0012310000020000000;"));
    model.sliceById(0)->setRitEnabled(false); QCOMPARE(service.processFrame(id,"ZZIF;"),QByteArray("ZZIF000140740000010+00456010000010000000;"));
    service.session(id)->context().transmitAllowed=false; QCOMPARE(service.processFrame(id,"FT1;"),QByteArray("?;")); QCOMPARE(model.txBoundSlice(),model.sliceById(0));
    model.injectConnectionForTest(nullptr);
 }
 void txOnAnotherSliceStillAnswers() {
    // Thetis IF/ZZIF and ZZSP always answer. TX on a slice this channel does not bind reads
    // as split off with the primary's XIT; XIT writes still need TX on a bound slice.
    RxCatMockConnection connection; RadioModel model; model.injectConnectionForTest(&connection); slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    QCOMPARE(model.addSlice(),1); model.sliceOwnership()->setOwner(1,SliceOwnership::stationDevice()); model.sliceById(1)->setXitHz(-789); model.sliceById(1)->setXitEnabled(true);
    model.sliceById(0)->setXitEnabled(true);
    QVERIFY(model.txSliceArbiter()->requestHandoff(1,SliceOwnership::stationDevice())); QTRY_COMPARE(model.txBoundSlice(),model.sliceById(1));
    QCOMPARE(service.processFrame(id,"IF;"),QByteArray("IF000140740000010+0045601000020000000;"));
    QCOMPARE(service.processFrame(id,"ZZIF;"),QByteArray("ZZIF000140740000010+00456010000010000000;"));
    QCOMPARE(service.processFrame(id,"FT;"),QByteArray("FT0;")); QCOMPARE(service.processFrame(id,"ZZSP;"),QByteArray("ZZSP0;"));
    QCOMPARE(service.processFrame(id,"ZZXS;"),QByteArray("ZZXS1;")); QCOMPARE(service.processFrame(id,"ZZXF;"),QByteArray("ZZXF+0456;"));
    QCOMPARE(service.processFrame(id,"ZZXS0;"),QByteArray("?;")); QVERIFY(model.sliceById(0)->xitEnabled()); QVERIFY(model.sliceById(1)->xitEnabled());
    // Thetis ZZRT/ZZXS: a set other than 0 or 1 changes nothing and answers "".
    model.sliceById(0)->setRitEnabled(true);
    QCOMPARE(service.processFrame(id,"RT2;"),QByteArray()); QCOMPARE(service.processFrame(id,"ZZRT7;"),QByteArray()); QVERIFY(model.sliceById(0)->ritEnabled());
    QVERIFY(model.txSliceArbiter()->requestHandoff(0,SliceOwnership::stationDevice())); QTRY_COMPARE(model.txBoundSlice(),model.sliceById(0));
    QCOMPARE(service.processFrame(id,"XT9;"),QByteArray()); QCOMPARE(service.processFrame(id,"ZZXS2;"),QByteArray()); QVERIFY(model.sliceById(0)->xitEnabled());
    model.sliceById(0)->setRitEnabled(false);
    QVERIFY(model.txSliceArbiter()->requestHandoff(1,SliceOwnership::stationDevice())); QTRY_COMPARE(model.txBoundSlice(),model.sliceById(1));
    // From Thetis CATCommands.cs:380-383: a mode IF cannot name reports USB.
    model.sliceById(0)->setXitEnabled(false); model.sliceById(0)->setDspMode(DSPMode::SAM);
    QCOMPARE(service.processFrame(id,"IF;"),QByteArray("IF000140740000010+0000000000020000000;"));
    QCOMPARE(service.processFrame(id,"ZZIF;"),QByteArray("ZZIF000140740000010+00000000000100000000;"));
    model.sliceById(0)->setDspMode(DSPMode::RADE_U);
    QCOMPARE(service.processFrame(id,"IF;"),QByteArray("IF000140740000010+0000000000020000000;"));
    QCOMPARE(service.processFrame(id,"ZZIF;"),QByteArray("ZZIF000140740000010+00000000000010000000;"));
    model.injectConnectionForTest(nullptr);
 }
 void boundBandAndSharedCtun() {
    RadioModel model; slices(model);
    model.sliceById(2)->setFrequency(14075000); model.configureStreamPool(2,3,192000);
    model.sliceById(0)->setFrequency(14074001); model.sliceById(2)->setFrequency(14075001); model.setActiveSlice(0); const quint64 id=start(model); CatService& service=*model.catService();
    QCOMPARE(model.sliceById(0)->streamIndex(),model.sliceById(2)->streamIndex()); QVERIFY(model.sliceById(2)->streamIndex()!=2);
    QCOMPARE(service.processFrame(id,"ZZCO1;"),QByteArray()); QVERIFY(model.sliceById(0)->streamCtunPinned()); QVERIFY(model.sliceById(2)->streamCtunPinned());
    QCOMPARE(service.processFrame(id,"ZZCN;"),QByteArray("ZZCN1;"));
    QVERIFY(model.requestStreamCtunPinned(0,false)); QCOMPARE(service.processFrame(id,"ZZCO;"),QByteArray("ZZCO0;"));
    const double original=model.sliceById(0)->frequency(); QCOMPARE(service.processFrame(id,"ZZBT017;"),QByteArray()); QCOMPARE(bandFromFrequency(model.sliceById(2)->frequency()),Band::Band17m); QCOMPARE(model.sliceById(0)->frequency(),original); QCOMPARE(model.activeSlice(),model.sliceById(0));
 }
 void bandStepsFollowEachReceiversList() {
    RadioModel model; slices(model); model.configureStreamPool(2,3,192000);
    const quint64 id=start(model); QVERIFY(id); CatService& service=*model.catService();
    const auto primary=[&] { return bandFromFrequency(model.sliceById(0)->frequency()); };
    const auto secondary=[&] { return bandFromFrequency(model.sliceById(2)->frequency()); };
    // Main receiver: 6 m, 2 m, then GEN; WWV is not on the way.
    QCOMPARE(service.processFrame(id,"ZZBS006;"),QByteArray()); QCOMPARE(primary(),Band::Band6m);
    QCOMPARE(service.processFrame(id,"BU;"),QByteArray()); QCOMPARE(primary(),Band::Band2m);
    QCOMPARE(service.processFrame(id,"ZZBU;"),QByteArray()); QCOMPARE(primary(),Band::GEN);
    QCOMPARE(service.processFrame(id,"BD;"),QByteArray()); QCOMPARE(primary(),Band::Band2m);
    QCOMPARE(service.processFrame(id,"ZZBD;"),QByteArray()); QCOMPARE(primary(),Band::Band6m);
    QCOMPARE(service.processFrame(id,"ZZBS160;"),QByteArray()); QCOMPARE(service.processFrame(id,"BD;"),QByteArray()); QCOMPARE(primary(),Band::GEN);
    // From WWV, up is a transverter slot (none here) and down is 2 m.
    QCOMPARE(service.processFrame(id,"ZZBS999;"),QByteArray()); QCOMPARE(primary(),Band::WWV);
    QCOMPARE(service.processFrame(id,"BU;"),QByteArray("?;")); QCOMPARE(primary(),Band::WWV);
    QCOMPARE(service.processFrame(id,"BD;"),QByteArray()); QCOMPARE(primary(),Band::Band2m);
    // Sub receiver: 6 m, WWV, then GEN; 2 m is not on its list.
    QCOMPARE(service.processFrame(id,"ZZBT006;"),QByteArray()); QCOMPARE(secondary(),Band::Band6m);
    QCOMPARE(service.processFrame(id,"ZZBB;"),QByteArray()); QCOMPARE(secondary(),Band::WWV);
    QCOMPARE(service.processFrame(id,"ZZBB;"),QByteArray()); QCOMPARE(secondary(),Band::GEN);
    QCOMPARE(service.processFrame(id,"ZZBA;"),QByteArray()); QCOMPARE(secondary(),Band::WWV);
    QCOMPARE(service.processFrame(id,"ZZBA;"),QByteArray()); QCOMPARE(secondary(),Band::Band6m);
    QCOMPARE(service.processFrame(id,"ZZBT015;"),QByteArray()); QCOMPARE(service.processFrame(id,"ZZBA;"),QByteArray()); QCOMPARE(secondary(),Band::Band17m);
    QCOMPARE(service.processFrame(id,"ZZBT002;"),QByteArray()); QCOMPARE(secondary(),Band::Band2m);
    QCOMPARE(service.processFrame(id,"ZZBB;"),QByteArray("?;")); QCOMPARE(secondary(),Band::Band2m);
    QCOMPARE(primary(),Band::Band2m);
 }
 void clampsLookupExtremesAndSteps() {
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    QCOMPARE(service.processFrame(id,"ZZRH+9999;"),QByteArray()); QCOMPARE(service.globalConfig().rttyDiguHz,3000);
    QCOMPARE(service.processFrame(id,"ZZFH99999;"),QByteArray()); QCOMPARE(model.sliceById(0)->filterHigh(),10000);
    QCOMPARE(service.processFrame(id,"SH;"),QByteArray("SH11;")); QCOMPARE(service.processFrame(id,"SH00;"),QByteArray()); QCOMPARE(model.sliceById(0)->filterHigh(),1400); QCOMPARE(service.processFrame(id,"SH;"),QByteArray("SH00;"));
    QCOMPARE(service.processFrame(id,"ZZAC25;"),QByteArray()); QCOMPARE(model.sliceById(0)->stepHz(),10000000); QCOMPARE(service.processFrame(id,"ZZAC26;"),QByteArray("?;"));
    model.sliceById(0)->setStepHz(100); QCOMPARE(service.processFrame(id,"UP;"),QByteArray()); QCOMPARE(model.sliceById(0)->frequency(),14074100.0); QCOMPARE(service.processFrame(id,"DN;"),QByteArray()); QCOMPARE(model.sliceById(0)->frequency(),14074000.0);
    QCOMPARE(service.processFrame(id,"ZZSZ0;"),QByteArray()); QCOMPARE(model.sliceById(0)->frequency(),14074100.0);
    QCOMPARE(service.processFrame(id,"ZZAD99;"),QByteArray()); QCOMPARE(model.sliceById(0)->frequency(),14074100.0);
    model.sliceById(0)->setDspMode(DSPMode::RADE_U); QCOMPARE(service.processFrame(id,"MD;"),QByteArray("?;")); QCOMPARE(service.processFrame(id,"ZZMD;"),QByteArray("?;"));
 }

 // NORA2, PACE and MONDRIAN are not CAT modes, so they answer as RADE does.
 void digitalVoiceModesAnswerAsRadeDoes() {
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    const QList<QByteArray> commands{QByteArray("MD;"),QByteArray("ZZMD;"),QByteArray("IF;"),QByteArray("ZZIF;")};
    const auto answers=[&](DSPMode mode) {
        model.sliceById(0)->setDspMode(mode);
        QList<QByteArray> out;
        for (const QByteArray& command : commands) { out.append(service.processFrame(id,command)); }
        return out;
    };
    const QList<QByteArray> rade=answers(DSPMode::RADE_U);
    QCOMPARE(rade.first(),QByteArray("?;"));
    for (const DSPMode mode : {DSPMode::NORA2,DSPMode::PACE,DSPMode::MONDRIAN}) { QCOMPARE(answers(mode),rade); }
 }
 void sourceLiteralNoopsAndNegativeCountRefusal() {
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    for (const QByteArray& frame : {QByteArray("ZZAE-1;"),QByteArray("ZZAF-1;"),QByteArray("ZZBE-1;"),QByteArray("ZZBF-1;")}) { QCOMPARE(service.processFrame(id,frame),QByteArray("?;")); }
    QCOMPARE(model.sliceById(0)->frequency(),14074000.0); QCOMPARE(model.sliceById(2)->frequency(),7074000.0);
    QCOMPARE(service.processFrame(id,"ZZMEV0;"),QByteArray()); QCOMPARE(model.sliceById(2)->dspMode(),DSPMode::USB);
    CatGlobalConfig global=service.globalConfig(); global.rttyOffsetAEnabled=true; QVERIFY(service.applyGlobalConfig(global));
    QSignalSpy notification(&service,&CatService::globalConfigurationChanged);
    QCOMPARE(service.processFrame(id,"ZZRAV;"),QByteArray()); QVERIFY(service.globalConfig().rttyOffsetAEnabled); QCOMPARE(notification.count(),0);
    // A USB high edge of 0 under the 100 Hz low edge is widened to 10 Hz
    // (Thetis console.cs:7554 [v2.10.3.15]).
    QCOMPARE(service.processFrame(id,"SHV0;"),QByteArray()); QCOMPARE(model.sliceById(0)->filterHigh(),110);
 }
 void modeCallbackDeletion_data() {
    QTest::addColumn<QByteArray>("command"); QTest::addColumn<bool>("wholeModel"); QTest::addColumn<int>("origin");
    for (const QByteArray& command:{QByteArray("MD1;"),QByteArray("ZZMD00;")}) {
        for (bool whole:{false,true}) {
            for (int origin=0;origin<5;++origin) {
                QTest::newRow((command+(whole ? "model":"slice")+QByteArray::number(origin)).constData()) << command << whole << origin;
            }
        }
    }
 }
 void modeCallbackDeletion() {
    QFETCH(QByteArray,command); QFETCH(bool,wholeModel); QFETCH(int,origin);
    auto model=std::make_unique<RadioModel>(); slices(*model);
    const quint64 id=start(*model); QVERIFY(id); CatService* service=model->catService();
    QPointer<SliceModel> target=model->sliceById(0);
    if (origin==1 || origin==2) {
        target->setDspMode(DSPMode::RADE_U); target->setLastRadeRxCallsign("KG4VCF"); target->setRadeSynced(true);
    }
    QObject observer; int modes=0; int filters=0; bool entered=false;
    const auto remove=[&] {
        if (entered) { return; } entered=true;
        if (wholeModel) { model.reset(); }
        else { model->removeSlice(0); QCoreApplication::sendPostedEvents(target,QEvent::DeferredDelete); }
    };
    connect(target,&SliceModel::filterChanged,&observer,[&](int,int) { ++filters; });
    connect(target,&SliceModel::dspModeChanged,&observer,[&](DSPMode) { ++modes; if (origin==0) { remove(); } });
    if (origin==1) { connect(target,&SliceModel::lastRadeRxCallsignChanged,&observer,[&](const QString&) { remove(); }); }
    else if (origin==2) { connect(target,&SliceModel::radeSyncedChanged,&observer,[&](bool) { remove(); }); }
    else if (origin>=3) {
        AppSettings::instance().setChangeHook([&](const QString& key) {
            if (key.endsWith(origin==3 ? "/FilterLow":"/FilterHigh")) { remove(); }
        });
    }
    const QByteArray reply=service->processFrame(id,command); AppSettings::instance().setChangeHook({});
    QCOMPARE(reply,QByteArray("?;")); QVERIFY(entered); QVERIFY(!target);
    QCOMPARE(modes,origin==0 ? 1:0); QCOMPARE(filters,0); QCOMPARE(bool(model),!wholeModel);
 }
 void modelDeletionDuringCallbackAndMissingSecondary() {
    auto model=std::make_unique<RadioModel>(); slices(*model); const quint64 id=start(*model,false); CatService* service=model->catService();
    QCOMPARE(service->processFrame(id,"FB;"),QByteArray("?;")); QCOMPARE(model->slices().size(),2);
    connect(model->sliceById(0),&SliceModel::frequencyChanged,service,[&] { model.reset(); });
    QCOMPARE(service->processFrame(id,"FA00014075000;"),QByteArray("?;")); QVERIFY(!model);
 }
 void diversityDeletionAndSupersedingFrequencyCallbacks() {
    {
        auto model=std::make_unique<RadioModel>(); slices(*model); const quint64 id=start(*model); CatService* service=model->catService();
        model->sliceById(0)->diversityPattern();
        connect(model->sliceById(0),&SliceModel::diversityPatternChanged,service,[&] { model.reset(); });
        QCOMPARE(service->processFrame(id,"FA00014075000;"),QByteArray("?;")); QVERIFY(!model);
    }
    {
        RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
        SliceModel* slice=model.sliceById(0); bool superseded=false;
        connect(slice,&SliceModel::frequencyChanged,&service,[&](double) { if (!superseded) { superseded=true; slice->setFrequency(7100000); } });
        QCOMPARE(service.processFrame(id,"FA00014075000;"),QByteArray("?;"));
        QCOMPARE(slice->frequency(),7100000.0); QCOMPARE(slice->band(),Band::Band40m);
    }
    {
        RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
        SliceModel* slice=model.sliceById(0); slice->diversityPattern(); bool superseded=false;
        connect(slice,&SliceModel::diversityPatternChanged,&service,[&](const QString&) { if (!superseded) { superseded=true; slice->setFrequency(7100000); } });
        QCOMPARE(service.processFrame(id,"FA00014075000;"),QByteArray("?;"));
        QCOMPARE(slice->frequency(),7100000.0); QCOMPARE(slice->band(),Band::Band40m);
    }
 }
 void unavailableVerboseClassification() {
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    QCOMPARE(service.processFrame(id,"ZZEM1;"),QByteArray());
    QCOMPARE(service.processFrame(id,"ZZFI;"),QByteArray("ZZEM:ZZFI:Feature Not Available;"));
    QCOMPARE(service.processFrame(id,"ZZDP;"),QByteArray("ZZEM:ZZDP:Feature Not Available;"));
 }
 void signedReadbackRepresentability() {
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    // FM: the one mode Thetis's ConstrainFilter leaves alone, so an edge
    // past 9999 Hz still exists to read back. A zero-width filter is
    // refused (console.cs:7582 [v2.10.3.15]), so each edge is set 1 Hz from
    // the other and the low and high codes are read in two passes.
    model.sliceById(0)->setDspMode(DSPMode::FM); model.sliceById(2)->setDspMode(DSPMode::FM);
    const auto expectedFor=[](const QByteArray& code,int value) {
        return std::abs(value)>9999 ? QByteArray("O;") : code+(value<0 ? "-" : "+")+QByteArray::number(std::abs(value))+";";
    };
    for (int value : {-99999,-10000,-9999,9999,10000,99999}) {
        // RIT and XIT stop at the slice's limit whoever sets them (2026-12-25).
        const int offset=std::clamp(value,-SliceModel::kRitXitLimitHz,SliceModel::kRitXitLimitHz);
        model.sliceById(0)->setRitHz(value); model.sliceById(0)->setXitHz(value); model.sliceById(0)->setFilter(value,value+1); model.sliceById(2)->setFilter(value,value+1);
        for (const QByteArray& code : {QByteArray("ZZRF"),QByteArray("ZZXF")}) {
            QCOMPARE(service.processFrame(id,code+';'),expectedFor(code,offset));
        }
        for (const QByteArray& code : {QByteArray("ZZFL"),QByteArray("ZZFS")}) {
            QCOMPARE(service.processFrame(id,code+';'),expectedFor(code,value));
        }
        QCOMPARE(model.sliceById(0)->ritHz(),offset); QCOMPARE(model.sliceById(0)->xitHz(),offset); QCOMPARE(model.sliceById(0)->filterLow(),value); QCOMPARE(model.sliceById(2)->filterLow(),value);
        model.sliceById(0)->setFilter(value-1,value); model.sliceById(2)->setFilter(value-1,value);
        for (const QByteArray& code : {QByteArray("ZZFH"),QByteArray("ZZFR")}) {
            QCOMPARE(service.processFrame(id,code+';'),expectedFor(code,value));
        }
        QCOMPARE(model.sliceById(0)->filterHigh(),value); QCOMPARE(model.sliceById(2)->filterHigh(),value);
    }
 }
 void offsetsPastTheLimitStopThereWithoutAnError() {
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    SliceModel* slice=model.sliceById(0); const int limit=SliceModel::kRitXitLimitHz;
    slice->setRitHz(limit-5);
    for (int step=0; step<2; ++step) { QCOMPARE(service.processFrame(id,"RU;"),QByteArray()); QCOMPARE(slice->ritHz(),limit); }
    slice->setRitHz(5-limit);
    for (int step=0; step<2; ++step) { QCOMPARE(service.processFrame(id,"RD;"),QByteArray()); QCOMPARE(slice->ritHz(),-limit); }
    slice->setXitHz(limit);
    QCOMPARE(service.processFrame(id,"ZZXU;"),QByteArray()); QCOMPARE(slice->xitHz(),limit);
    QCOMPARE(service.processFrame(id,"RU99999;"),QByteArray()); QCOMPARE(slice->ritHz(),limit);
 }
 void filterRepliesFollowTheConstraint() {
    // A filter write the slice constrains still answers "": Thetis's ZZSF
    // always does (CAT/CATCommands.cs:6247-6253 [v2.10.3.15]), and its
    // UpdateRX1Filters widens and constrains the pair (console.cs:7544-7582 [v2.10.3.15]).
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    SliceModel* slice=model.sliceById(0);
    // Center 9000, width 4000 asks for 7000..11000; the slice keeps 7000..10000.
    QCOMPARE(service.processFrame(id,"ZZSF90004000;"),QByteArray()); QCOMPARE(slice->filterLow(),7000); QCOMPARE(slice->filterHigh(),10000);
    // A USB high edge at the cap does not fit four digits.
    QCOMPARE(service.processFrame(id,"ZZFH;"),QByteArray("O;"));
    // The low edge set to the high edge: widened to 10 Hz.
    slice->setFilter(100,3000);
    QCOMPARE(service.processFrame(id,"ZZFL+3000;"),QByteArray()); QCOMPARE(slice->filterLow(),3000); QCOMPARE(slice->filterHigh(),3010);
    // Low edge past the cap with the high edge at it: refused, filter kept.
    slice->setFilter(9000,10000);
    QCOMPARE(service.processFrame(id,"ZZFL99999;"),QByteArray()); QCOMPARE(slice->filterLow(),9000); QCOMPARE(slice->filterHigh(),10000);
 }
 void literalSourceModeAndNumericConversion() {
    RadioModel model; slices(model); const quint64 id=start(model); CatService& service=*model.catService();
    QCOMPARE(service.processFrame(id,"ZZME08;"),QByteArray("?;")); QCOMPARE(model.sliceById(2)->dspMode(),DSPMode::USB);
    for (const QByteArray& command : {QByteArray("ZZME+1;"),QByteArray("ZZME-0;"),QByteArray("ZZME99;"),QByteArray("ZZMD+1;")}) { QCOMPARE(service.processFrame(id,command),QByteArray()); }
    QCOMPARE(model.sliceById(0)->dspMode(),DSPMode::USB); QCOMPARE(model.sliceById(2)->dspMode(),DSPMode::USB);
    // A USB high edge of 0 under the 100 Hz low edge is widened to 10 Hz
    // (Thetis console.cs:7554 [v2.10.3.15]).
    QCOMPARE(service.processFrame(id,"SH+1;"),QByteArray()); QCOMPARE(model.sliceById(0)->filterHigh(),110);
    for (const QByteArray& command : {QByteArray("ZZACV0;"),QByteArray("ZZADV0;"),QByteArray("ZZAU0v;"),QByteArray("ZZAEV0;")}) { QCOMPARE(service.processFrame(id,command),QByteArray("?;")); }
    QCOMPARE(model.sliceById(0)->frequency(),14074000.0); QCOMPARE(model.sliceById(0)->stepHz(),100);
 }
 void frequencyAndRuntimePreferences() {
  RadioModel model;
  QCOMPARE(model.addSlice(), 0); QCOMPARE(model.addSlice(), 1); QCOMPARE(model.addSlice(), 2); model.removeSlice(1);
  model.sliceOwnership()->setOwner(0, SliceOwnership::stationDevice()); model.sliceOwnership()->setOwner(2, SliceOwnership::stationDevice());
  model.sliceById(0)->setFrequency(14074000); model.sliceById(2)->setFrequency(7074000);
  CatService& service = *model.catService(); CatEndpointConfig config; config.binding.primarySliceId=0; config.binding.secondarySliceId=2;
  QVERIFY(service.applyChannelConfig(1,config)); service.startConfigured(); const quint64 id=service.openSession(1,CatTransportKind::Tester); QVERIFY(id);
  QCOMPARE(service.processFrame(id,"FA;"),QByteArray("FA00014074000;")); QCOMPARE(service.processFrame(id,"FB;"),QByteArray("FB00007074000;"));
  QSignalSpy frequency(model.sliceById(0),&SliceModel::frequencyChanged);
  QCOMPARE(service.processFrame(id,"FA00014075000;"),QByteArray()); QCOMPARE(model.sliceById(0)->frequency(),14075000.0); QCOMPARE(frequency.count(),1);
  QSignalSpy global(&service,&CatService::globalConfigurationChanged);
  QCOMPARE(service.processFrame(id,"ZZRA1;"),QByteArray()); QCOMPARE(global.count(),1); QVERIFY(service.globalConfig().rttyOffsetAEnabled);
  CatGlobalConfig changed=service.globalConfig(); changed.pttUseCts=!changed.pttUseCts; QVERIFY(!service.applyGlobalConfig(changed)); QCOMPARE(global.count(),1);
 }
 void modesOffsetsAndEdges() {
  RadioModel model; model.addSlice(); model.sliceOwnership()->setOwner(0,SliceOwnership::stationDevice());
  CatService& service=*model.catService(); CatEndpointConfig config; config.binding.primarySliceId=0; QVERIFY(service.applyChannelConfig(1,config)); service.startConfigured(); const quint64 id=service.openSession(1,CatTransportKind::Tester);
  QCOMPARE(service.processFrame(id,"ZZMD07;"),QByteArray()); QCOMPARE(model.sliceById(0)->dspMode(),DSPMode::DIGU);
  QCOMPARE(service.processFrame(id,"ZZMD12;"),QByteArray("?;")); QCOMPARE(model.sliceById(0)->dspMode(),DSPMode::DIGU);
  QCOMPARE(service.processFrame(id,"ZZRF-0123;"),QByteArray()); QCOMPARE(model.sliceById(0)->ritHz(),-123);
  QCOMPARE(service.processFrame(id,"ZZFH+3000;"),QByteArray()); QCOMPARE(model.sliceById(0)->filterHigh(),3000);
  QCOMPARE(service.processFrame(id,"ZZML;"),QByteArray("ZZML LSB00: USB01: DSB02: CWL03: CWU04:  FM05:  AM06:DIGU07:SPEC08:DIGL09: SAM10: DRM11;"));
 }
};
// CI load round, 2026-10-26: 20 s on a quiet Linux runner, most of it the
// fixture rows, each on a model of its own; it timed out on a busy one.
// fixtureExecution's rows go in turn to 2 entries, _fixtures1 to
// _fixtures2, built from the same list its _data function reads, so
// a new fixture lands in one with no list to edit; the rest runs the other
// functions (tests/CMakeLists.txt).
int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    TstCatRxCommands test;
    QTEST_SET_MAIN_SOURCE_PATH
    QFile file(QFINDTESTDATA("data/cat/requests.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        qCritical("tests/data/cat/requests.json not found");
        return 1;
    }
    constexpr int kFixtureEntries = 2;
    QList<NereusSDR::TestFunctionGroups::Group> groups{{QStringLiteral("fixtures1"), {}}, {QStringLiteral("fixtures2"), {}}};
    int index = 0;
    for (const QJsonValue& record : QJsonDocument::fromJson(file.readAll()).array()) {
        if (!executedHere(record.toObject())) {
            continue;
        }
        groups[index++ % kFixtureEntries].entries.append(
            QStringLiteral("fixtureExecution:") + record.toObject().value(QStringLiteral("id")).toString());
    }
    const std::optional<QStringList> arguments = NereusSDR::TestFunctionGroups::arguments(
        test.metaObject(), app.arguments(), "NEREUS_CAT_RX_COMMANDS_GROUP", groups);
    return arguments ? QTest::qExec(&test, *arguments) : 1;
}
#include "tst_cat_rx_commands.moc"
