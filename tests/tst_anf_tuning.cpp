// tests/tst_anf_tuning.cpp  (NereusSDR)
//
// no-port-check: NereusSDR-original test. Issue 785: the automatic notch's
// (ANF) Taps, Delay, Gain, Leak and Position, from Setup > DSP > NR/ANF to
// WDSP, on this computer and from a remote window.
//
// The values are read out of WDSP itself (WdspAnfProbe.c), not from
// RxChannel's own copy.
//
// Setting NEREUS_ANF_CAPTURE_DIR saves pictures of the ANF tab there.
//
// Modification history (NereusSDR):
//   2026-12-25 - New test file. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-25 - The ANF group's title, the numbers beside every noise
//                reduction slider, and pictures of NR1 to NR4 locked.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

#include <QtTest/QtTest>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDir>
#include <QGroupBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QLoggingCategory>
#include <QRadioButton>
#include <QSlider>
#include <QTabWidget>
#include <QTemporaryDir>

#include <memory>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/ControlRanges.h"
#include "core/RxChannel.h"
#include "core/WdspEngine.h"
#include "core/dsp/ChannelConfig.h"
#include "core/session/SessionMessages.h"
#include "core/session/StationCapabilities.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/ConnectableRadioModel.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"
#include "gui/SetupDialog.h"
#include "gui/setup/DspSetupPages.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

extern "C" {
int nereus_anf_layout_ok(int channel);
void nereus_anf_read(int channel, int* taps, int* delay, double* gain, double* leakage,
                     int* position);
}

using namespace NereusSDR;
using NereusSDR::Test::ConnectableRadioModel;
using NereusSDR::Test::LoopbackTransport;

namespace {

struct Anf {
    int taps = 0;
    int delay = 0;
    double gain = 0.0;
    double leakage = 0.0;
    int position = -1;
};

const Anf kCreated{64, 16, 0.0001, 0.1, 0};   // RXA.c create_anf

bool same(const Anf& a, const Anf& b)
{
    return a.taps == b.taps && a.delay == b.delay && qFuzzyCompare(a.gain, b.gain)
        && qFuzzyCompare(a.leakage, b.leakage) && a.position == b.position;
}

Anf inWdsp(int channel)
{
    Anf v;
    nereus_anf_read(channel, &v.taps, &v.delay, &v.gain, &v.leakage, &v.position);
    return v;
}

Anf of(const SliceModel& s)
{
    return {s.anfTaps(), s.anfDelay(), s.anfGain(), s.anfLeakage(),
            static_cast<int>(s.anfPosition())};
}

void set(SliceModel& s, const Anf& v)
{
    s.setAnfTaps(v.taps);
    s.setAnfDelay(v.delay);
    s.setAnfGain(v.gain);
    s.setAnfLeakage(v.leakage);
    s.setAnfPosition(static_cast<NrPosition>(v.position));
}

const Anf kMoved{200, 40, 2.5e-4, 0.05, 1};

template <typename T>
T* bySetupId(const QWidget& page, const char* id)
{
    for (T* w : page.findChildren<T*>()) {
        if (w->property("nereusSetupId").toString() == QLatin1String(id)) { return w; }
    }
    return nullptr;
}

struct Rows {
    explicit Rows(QWidget& page)
        : taps(bySetupId<QSlider>(page, "dsp.nrAnf.anfTaps"))
        , delay(bySetupId<QSlider>(page, "dsp.nrAnf.anfDelay"))
        , gain(bySetupId<QSlider>(page, "dsp.nrAnf.anfGain"))
        , leak(bySetupId<QSlider>(page, "dsp.nrAnf.anfLeakage"))
        , position(bySetupId<QButtonGroup>(page, "dsp.nrAnf.anfPosition"))
    {
    }
    bool found() const { return taps && delay && gain && leak && position; }
    QList<QWidget*> all() const
    {
        return {taps, delay, gain, leak, position->button(0), position->button(1)};
    }
    QSlider* taps;
    QSlider* delay;
    QSlider* gain;
    QSlider* leak;
    QButtonGroup* position;
};

// What an app or Core without the feature puts on the wire: a hello that
// does not name it.
QByteArray withoutAnfTuning(const QByteArray& wire)
{
    QJsonObject message = QJsonDocument::fromJson(wire).object();
    QJsonObject features = message.value(QStringLiteral("features")).toObject();
    if (!features.contains(QStringLiteral("anfTuning"))) { return wire; }
    features.remove(QStringLiteral("anfTuning"));
    message.insert(QStringLiteral("features"), features);
    return QJsonDocument(message).toJson(QJsonDocument::Compact);
}

struct Session {
    Session(RadioModel* core, const QString& securityDir, QObject* parent)
        : settings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")))
    {
        server = std::make_unique<StationServer>(
            core, settings, NereusSDR::Test::seedUpgradedCoreToken(securityDir));
        client = std::make_unique<StationClient>(&window, &proxy);
        coreEnd = new LoopbackTransport(QStringLiteral("station-end"), parent);
        windowEnd = new LoopbackTransport(QStringLiteral("client-end"), parent);
        coreEnd->linkTo(windowEnd);
    }
    bool connect()
    {
        QSignalSpy completed(client.get(), &StationClient::handshakeComplete);
        client->startSession(windowEnd, server->token());
        server->acceptTransport(coreEnd);
        return completed.wait(5000) || completed.count() == 1;
    }
    QTemporaryDir settingsDir;
    AppSettings settings;
    std::unique_ptr<StationServer> server;
    RadioModel window{RadioModel::Role::Remote};
    SettingsProxy proxy;
    std::unique_ptr<StationClient> client;
    LoopbackTransport* coreEnd = nullptr;
    LoopbackTransport* windowEnd = nullptr;
};

// The number beside a slider: the last label of the slider's row.
QString numberBeside(const QSlider* slider)
{
    for (QLayout* row : slider->parentWidget()->findChildren<QLayout*>()) {
        if (row->indexOf(slider) < 0) { continue; }
        auto* label = qobject_cast<QLabel*>(row->itemAt(row->count() - 1)->widget());
        return label ? label->text() : QString();
    }
    return {};
}

} // namespace

class TstAnfTuning : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
        QVERIFY(m_securityDir.isValid());
    }

    void init() { AppSettings::instance().clear(); }

    // Nobody's audio changes until a control moves: what the program pushes
    // for an untouched slice is what WDSP created the notch with.
    void thePushedDefaultsAreWhatWdspCreates()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& model = harness->model();
        WdspEngine* engine = model.wdspEngine();
        constexpr int kSpare = 20;
        QVERIFY(engine->rxChannel(kSpare) == nullptr);
        RxChannel* spare = engine->createRxChannel(kSpare);
        QVERIFY(spare);
        QVERIFY(model.waitForReceiveLaneForTest());
        QVERIFY(nereus_anf_layout_ok(kSpare));
        QVERIFY(same(inWdsp(kSpare), kCreated));

        spare->setAnfTuning(RxChannel::AnfTuning{});
        QVERIFY(model.waitForReceiveLaneForTest());
        const Anf pushed = inWdsp(kSpare);
        QCOMPARE(pushed.taps, 64);
        QCOMPARE(pushed.delay, 16);
        QCOMPARE(pushed.gain, 0.0001);
        QCOMPARE(pushed.leakage, 0.1);
        QCOMPARE(pushed.position, 0);
        QVERIFY(same(of(SliceModel{}), kCreated));

        SliceModel* slice = model.sliceById(0);
        QVERIFY(slice);
        QVERIFY(same(inWdsp(slice->sliceIndex()), kCreated));
        engine->destroyRxChannel(kSpare);
        QVERIFY(model.waitForReceiveLaneForTest());
    }

    // The page's numbers reach WDSP scaled, each slice keeps its own, and a
    // rebuilt channel gets them again.
    void thePageReachesWdspPerSliceAndAcrossARebuild()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& model = harness->model();
        SliceModel* a = model.sliceById(0);
        QVERIFY(a);
        SliceModel* b = model.sliceById(model.addSlice());
        QVERIFY(b);
        model.setActiveSlice(a->sliceIndex());
        QVERIFY(model.waitForReceiveLaneForTest());
        QVERIFY(model.wdspEngine()->rxChannel(b->sliceIndex()));

        NrAnfSetupPage page(&model);
        const Rows rows(page);
        QVERIFY(rows.found());
        for (QWidget* w : rows.all()) { QVERIFY(w->isEnabled()); }
        QCOMPARE(rows.taps->minimum(), 1);
        QCOMPARE(rows.taps->maximum(), 1024);
        QCOMPARE(rows.delay->minimum(), 1);
        QCOMPARE(rows.delay->maximum(), 1023);
        QCOMPARE(rows.gain->minimum(), 1);
        QCOMPARE(rows.gain->maximum(), 1000);
        QCOMPARE(rows.leak->minimum(), 1);
        QCOMPARE(rows.leak->maximum(), 1000);
        QCOMPARE(rows.taps->value(), 64);
        QCOMPARE(rows.delay->value(), 16);
        QCOMPARE(rows.gain->value(), 100);
        QCOMPARE(rows.leak->value(), 100);
        QVERIFY(rows.position->button(0)->isChecked());

        rows.taps->setValue(200);
        rows.delay->setValue(40);
        rows.gain->setValue(250);
        rows.leak->setValue(50);
        rows.position->button(1)->click();
        QVERIFY(model.waitForReceiveLaneForTest());
        QCOMPARE(inWdsp(a->sliceIndex()).gain, 2.5e-4);
        QCOMPARE(inWdsp(a->sliceIndex()).leakage, 0.05);
        QVERIFY(same(inWdsp(a->sliceIndex()), kMoved));
        QVERIFY(same(inWdsp(b->sliceIndex()), kCreated));
        // ANF's position is its own.
        QCOMPARE(a->nr1Position(), NrPosition::PostAgc);
        QCOMPARE(a->nr3Position(), NrPosition::PostAgc);

        ChannelConfig config;
        config.sampleRate = 48000;
        config.bufferSize = 64;
        config.filterSize = 4096;
        QVERIFY(model.wdspEngine()->rebuildRxChannel(a->sliceIndex(), config) >= 0);
        QVERIFY(model.waitForReceiveLaneForTest());
        QVERIFY(same(inWdsp(a->sliceIndex()), kMoved));
    }

    // The slice keeps them over a restart, and a copy of the slice has them.
    void theyAreSavedAndCopiedWithTheSlice()
    {
        SliceModel saved;
        saved.setSliceIndex(1);
        set(saved, kMoved);
        saved.saveToSettings(Band::Band20m);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Slice1/AnfTaps")).toInt(), 200);

        SliceModel restored;
        restored.setSliceIndex(1);
        restored.restoreFromSettings(Band::Band20m);
        QVERIFY(same(of(restored), kMoved));
        // A slice from before these settings opens with the defaults.
        SliceModel other;
        other.setSliceIndex(2);
        other.restoreFromSettings(Band::Band20m);
        QVERIFY(same(of(other), kCreated));

        other.copyReceiverSettingsFrom(restored);
        QVERIFY(same(of(other), kMoved));
    }

    // A remote window's page changes the Core's channel, and the Core's own
    // change comes back to the page.
    void aRemoteWindowSetsTheCoresNotch()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& core = harness->model();
        SliceModel* coreSlice = core.sliceById(0);
        QVERIFY(coreSlice);
        coreSlice->setAnfTaps(128);
        Session s(&core, m_securityDir.path(), this);
        QVERIFY(s.connect());
        QCOMPARE(s.client->capabilities().anfTuningVersion, 1);
        QTRY_VERIFY(s.window.activeSlice() != nullptr);
        QTRY_COMPARE(s.window.activeSlice()->anfTaps(), 128);

        NrAnfSetupPage page(&s.window);
        const Rows rows(page);
        QVERIFY(rows.found());
        for (QWidget* w : rows.all()) { QVERIFY(w->isEnabled()); }
        QCOMPARE(rows.taps->value(), 128);
        rows.taps->setValue(200);
        rows.delay->setValue(40);
        rows.gain->setValue(250);
        rows.leak->setValue(50);
        rows.position->button(1)->click();
        QTRY_VERIFY(same(of(*coreSlice), kMoved));
        QVERIFY(core.waitForReceiveLaneForTest());
        QVERIFY(same(inWdsp(coreSlice->sliceIndex()), kMoved));

        coreSlice->setAnfLeakage(0.3);
        coreSlice->setAnfPosition(NrPosition::PreAgc);
        QTRY_COMPARE(rows.leak->value(), 300);
        QTRY_VERIFY(rows.position->button(0)->isChecked());
        bool numberFollows = false;
        for (QLabel* label : page.findChildren<QLabel*>()) {
            numberFollows |= label->text() == QStringLiteral("300");
        }
        QVERIFY(numberFollows);
    }

    // Neither side can use them when one is older: the window's rows are
    // disabled with the reason and it writes nothing; the Core refuses a
    // write from an app that did not ask for them.
    void anOlderCoreLeavesTheRowsDisabledWithTheReason()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& core = harness->model();
        SliceModel* coreSlice = core.sliceById(0);
        QVERIFY(coreSlice);
        coreSlice->setAnfTaps(128);
        Session s(&core, m_securityDir.path(), this);
        s.coreEnd->setRewritesIncoming(withoutAnfTuning);
        QVERIFY(s.connect());
        QCOMPARE(s.client->capabilities().anfTuningVersion, 0);
        QTRY_VERIFY(s.window.activeSlice() != nullptr);
        QCOMPARE(s.window.activeSlice()->anfTaps(), 64);

        NrAnfSetupPage page(&s.window);
        const Rows rows(page);
        QVERIFY(rows.found());
        const QString reason = s.window.anfTuningUnavailableReason();
        QVERIFY(OperatorWording::isPlain(reason));
        for (QWidget* w : rows.all()) {
            QVERIFY(!w->isEnabled());
            QCOMPARE(w->toolTip(), reason);
        }
        // And in the page, not only on hover.
        auto* note = page.findChild<QLabel*>(QStringLiteral("anfUnavailableNote"));
        QVERIFY(note && !note->isHidden());
        QCOMPARE(note->text(), reason);
        NrAnfSetupPage current(&core);
        QVERIFY(current.findChild<QLabel*>(QStringLiteral("anfUnavailableNote"))->isHidden());
        // ANF itself still works there.
        auto* enable = page.findChild<QCheckBox*>(QStringLiteral("anfEnableCheck"));
        QVERIFY(enable && enable->isEnabled());

        s.window.activeSlice()->setAnfTaps(300);
        enable->setChecked(true);
        QTRY_VERIFY(coreSlice->anfEnabled());
        QCOMPARE(coreSlice->anfTaps(), 128);

        const MirrorUpdate write{0, "anfTaps", MirrorWireKind::Int64, QVariant(qlonglong(500))};
        s.windowEnd->sendText(SessionMessages::encode(
            SessionMessages::propertyWrite("slice:0", {write}, 9001)));
        const auto answer = [&s]() -> QString {
            for (const QByteArray& wire : s.windowEnd->received()) {
                SessionMessage message;
                if (SessionMessages::decode(wire, &message)
                    && message.kind == SessionMessageKind::PropertyResult
                    && message.writeId == 9001 && !message.propertyResults.isEmpty()
                    && !message.propertyResults.first().accepted) {
                    return message.propertyResults.first().reason;
                }
            }
            return {};
        };
        QTRY_COMPARE(answer(), QStringLiteral("Update this app to change the ANF settings on this Core."));
        QCOMPARE(coreSlice->anfTaps(), 128);

        // The same window on an updated Core opens them, without a rebuild.
        StationCapabilities caps = s.client->capabilities();
        caps.anfTuningVersion = 1;
        s.window.applyStationCapabilities(caps);
        for (QWidget* w : rows.all()) { QVERIFY(w->isEnabled()); }
        QCOMPARE(rows.taps->toolTip(),
                 QStringLiteral("Determines the length of the computed notch filter."));
    }

    void theGroupIsCalledAutomaticNotchFilter()
    {
        RadioModel model;
        model.addSlice();
        NrAnfSetupPage page(&model);
        QStringList titles;
        for (const QGroupBox* group : page.findChildren<QGroupBox*>()) { titles << group->title(); }
        QVERIFY(titles.contains(QStringLiteral("Automatic Notch Filter")));
        QVERIFY(!titles.contains(QStringLiteral("Adaptive Noise Filter")));
    }

    // A change made elsewhere (the flag, another window, the phone) moves
    // the slider and the number beside it, and writes nothing back.
    void theNumbersFollowAChangeMadeElsewhere_data()
    {
        QTest::addColumn<QByteArray>("property");
        QTest::addColumn<QVariant>("value");
        QTest::addColumn<int>("position");
        QTest::addColumn<QString>("number");
        const auto row = [](const char* property, const QVariant& value, int position,
                            const char* number) {
            QTest::newRow(property) << QByteArray(property) << value << position
                                    << QString::fromLatin1(number);
        };
        row("nr1Taps", 200, 200, "200");
        row("nr1Delay", 40, 40, "40");
        row("nr1Gain", 2.5e-4, 250, "250");
        row("nr1Leakage", 0.05, 50, "50");
        row("nr2TrainT1", 1.3, 13, "1.3");
        row("nr2TrainT2", 1.15, 23, "1.15");
        row("nr2Post2Level", 33.0, 33, "33");
        row("nr2Post2Factor", 20.1, 201, "20.1");
        row("nr2Post2Rate", 7.3, 73, "7.3");
        row("nr2Post2Taper", 44, 44, "44");
        row("nr4Reduction", 7.0, 7, "7");
        row("nr4Smoothing", 61.0, 61, "61");
        row("nr4Whitening", 62.0, 62, "62");
        row("nr4Rescale", 9.0, 9, "9");
        row("nr4PostThresh", -4.0, -4, "-4");
        row("dfnrAttenLimit", 35.0, 35, "35");
        row("dfnrPostFilterBeta", 0.29, 29, "0.29");
        row("mnrStrength", 0.4, 40, "40");
        row("mnrOversub", 9.0, 9, "9");
        row("mnrFloor", 0.3, 300, "300");
        row("mnrAlpha", 0.5, 50, "50");
        row("mnrBias", 2.0, 20, "20");
        row("mnrGsmooth", 0.35, 35, "35");
    }

    void theNumbersFollowAChangeMadeElsewhere()
    {
        QFETCH(QByteArray, property);
        QFETCH(QVariant, value);
        QFETCH(int, position);
        QFETCH(QString, number);
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.activeSlice();
        QVERIFY(slice);
        NrAnfSetupPage page(&model);
        auto* slider = bySetupId<QSlider>(page, ("dsp.nrAnf." + property).constData());
        QVERIFY(slider);
        QSignalSpy moves(slider, &QSlider::valueChanged);
        QVERIFY(slice->setProperty(property.constData(), value));
        QCOMPARE(slider->value(), position);
        QVERIFY2(numberBeside(slider).startsWith(number), qPrintable(numberBeside(slider)));
        QCOMPARE(moves.count(), 0);
        QCOMPARE(slice->property(property.constData()), value);
    }

    void captures()
    {
        const QString dir = qEnvironmentVariable("NEREUS_ANF_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("set NEREUS_ANF_CAPTURE_DIR to save pictures"); }
        QVERIFY(QDir().mkpath(dir));
        WorkspacePreview::setEnabledForTest(true);
        RadioModel local;
        local.addSlice();
        RadioModel remote(RadioModel::Role::Remote);
        remote.addSliceWithStationId(0);
        StationCapabilities caps;
        remote.applyStationCapabilities(caps);
        RadioModel none(RadioModel::Role::Remote);  // no receiver: every tab is locked
        const struct { RadioModel* model; const char* name; int tab; } shots[] = {
            {&local, "anf-local", -1}, {&local, "nr1-local", 0}, {&remote, "anf-older-core", -1},
            {&none, "nr1-locked", 0}, {&none, "nr2-locked", 1}, {&none, "nr3-locked", 2},
            {&none, "nr4-locked", 3}};
        for (const auto& shot : shots) {
            SetupDialog dialog(shot.model);
            dialog.selectPage(QStringLiteral("NR/ANF"));
            dialog.show();
            QVERIFY(QTest::qWaitForWindowExposed(&dialog));
            auto* page = dialog.findChild<NrAnfSetupPage*>();
            QVERIFY(page);
            auto* tabs = page->findChild<QTabWidget*>();
            QVERIFY(tabs);
            tabs->setCurrentIndex(shot.tab < 0 ? tabs->count() - 1 : shot.tab);
            QTest::qWait(200);
            QVERIFY(dialog.grab().save(
                QDir(dir).filePath(QLatin1String(shot.name) + QStringLiteral(".png"))));
        }
    }

private:
    QTemporaryDir m_securityDir;
};

QTEST_MAIN(TstAnfTuning)
#include "tst_anf_tuning.moc"
