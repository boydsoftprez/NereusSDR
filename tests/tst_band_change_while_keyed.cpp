// =================================================================
// tests/tst_band_change_while_keyed.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test infrastructure.
//
// A pan that transmits while its slice is tuned to another band. Keyed, the
// pan shows the transmitter around the carrier; after the unkey it shows the
// slice's new band at the zoom it had, with the flag in view. Real windows:
// one running its own DSP (Protocol 1 and 2 rows) and one on a Core.
//
// Limits: nothing keys a radio (MoxController with its check lifted, no
// hardware). A MainWindow has no media transport seam, so the remote rows
// hand over the Core's transmit context themselves.
//
// Modification history (NereusSDR):
//   2026-12-27: Created. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================
#include <QtTest/QtTest>

#include <QStandardPaths>

#include <cmath>
#include <memory>

#include "TestFunctionGroups.h"
#include "core/AppSettings.h"
#include "core/HpsdrModel.h"
#include "core/MoxController.h"
#include "core/P1RadioConnection.h"
#include "core/P2RadioConnection.h"
#include "core/TxAnalyzer.h"
#include "core/session/StationClient.h"
#include "core/session/media/RemoteSpectrumContext.h"
#include "fakes/MainWindowTestSettings.h"
#include "fakes/RemoteWindowHarness.h"
#include "gui/MainWindow.h"
#include "gui/MoxDisplayController.h"
#include "gui/PanadapterApplet.h"
#include "gui/PanadapterStack.h"
#include "gui/RemoteMediaController.h"
#include "gui/SpectrumWidget.h"
#include "gui/widgets/VfoWidget.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;
using NereusSDR::Test::RemoteWindowHarness;

namespace {

constexpr int kStreamRateHz = 192000;
constexpr double kStart = 14'225'000.0;
constexpr double kOtherBand = 7'200'000.0;
constexpr double kSpan = 96'000.0;
const QString kPan = QStringLiteral("pan-0");

// A window running its own DSP on one pan and one slice.
struct LocalRig {
    std::unique_ptr<RadioConnection> connection;
    MainWindow window{{}, nullptr, MainWindow::ConnectionStartup::Deferred};
    RadioModel* model{window.radioModel()};
    PanadapterStack* stack{nullptr};
    MoxDisplayController* display{nullptr};
    SpectrumWidget* pan{nullptr};
    SliceModel* slice{nullptr};

    ~LocalRig()
    {
        if (model->moxController()) { model->moxController()->setMox(false); }
        QCoreApplication::processEvents();
        model->injectConnectionForTest(nullptr);
    }

    void start(bool protocol1, bool clickTune)
    {
        window.resize(1280, 800);
        window.show();
        model->setBoardForTest(protocol1 ? HPSDRHW::HermesLite : HPSDRHW::Saturn);
        if (protocol1) { connection = std::make_unique<P1RadioConnection>(); }
        else { connection = std::make_unique<P2RadioConnection>(); }
        model->injectConnectionForTest(connection.get());
        QCOMPARE(model->sampleRateIsRadioWide(), protocol1);
        model->configureStreamPool(3, 3, kStreamRateHz);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int id = model->addSlice(kPan);
        QVERIFY(id >= 0);
        stack = window.findChild<PanadapterStack*>();
        display = window.findChild<MoxDisplayController*>();
        QVERIFY(stack && display);
        pan = stack->spectrum(kPan);
        slice = model->sliceById(id);
        QVERIFY(pan && slice);
        QTRY_VERIFY(pan->vfoWidget(id));
        QTRY_COMPARE(pan->sampleRate(), double(kStreamRateHz));
        slice->setFrequency(kStart);
        pan->setCtunEnabled(clickTune);
        QCoreApplication::processEvents();
        pan->setFrequencyRange(kStart, kSpan);
        QCOMPARE(model->txBoundSlice(), slice);
    }

    void key(bool on)
    {
        MoxController* mox = model->moxController();
        QVERIFY(mox);
        mox->setMoxCheck({});
        mox->setMox(on);
        QTRY_COMPARE(display->isKeyed(), on);
        QTRY_COMPARE(pan->showsTransmitView(), on);
    }

    // The pan's flag, on the slice, inside the pan.
    bool flagInView() const { return shows(slice->frequency()); }
    bool shows(double hz) const
    {
        return std::abs(hz - pan->centerFrequency()) < pan->bandwidth() / 2.0;
    }
};

// A window on a Core, holding the Core's one slice.
struct RemoteRig {
    std::unique_ptr<TxAnalyzer> analyzer{std::make_unique<TxAnalyzer>(TxAnalyzer::kTxDispId)};
    RemoteWindowHarness h;
    bool sendsContext{false};
    MoxDisplayController* display{nullptr};
    RemoteMediaController* media{nullptr};
    SpectrumWidget* pan{nullptr};
    SliceModel* slice{nullptr};

    ~RemoteRig()
    {
        if (h.station().moxController()) { h.station().moxController()->setMox(false); }
        h.station().setTxAnalyzer(nullptr);
    }

    void start(bool clickTune, bool transmitDisplay)
    {
        h.station().setTxAnalyzer(analyzer.get());
        slice = h.station().activeSlice();
        QVERIFY(slice);
        slice->setFrequency(kStart);
        slice->setTxSlice(true);
        QVERIFY(h.start());
        h.startStartupConnection();
        QTRY_VERIFY_WITH_TIMEOUT(h.client() && h.client()->isHandshakeComplete(), 10000);
        pan = h.panSpectrum(kPan);
        display = h.window()->findChild<MoxDisplayController*>();
        media = h.window()->findChild<RemoteMediaController*>();
        QVERIFY(pan && display && media);
        QTRY_VERIFY(mirrored() && mirrored()->frequency() == kStart);
        QTRY_VERIFY(!mirrored()->panKey().isEmpty());
        // The bench Core has no media, so it does not name its transmit
        // display; the rows stand in for both a Core that has one and one
        // that does not.
        StationCapabilities caps = h.server().buildCapabilities();
        caps.txDisplayVersion = transmitDisplay ? 1 : 0;
        h.pushCapabilities(caps);
        QTRY_COMPARE(h.client()->capabilities().txDisplayVersion, caps.txDisplayVersion);
        sendsContext = transmitDisplay;
        pan->setSampleRate(kStreamRateHz);
        pan->applyRemoteCtunState(true, clickTune, {});
        pan->setDisplayWindowPreservingHistory(kStart, kSpan);
    }

    SliceModel* mirrored() const { return h.remoteModel()->sliceById(slice->sliceIndex()); }

    // The Core's transmit context for its slice, as the media channel
    // delivers it: after the slice's new frequency.
    void sendContext()
    {
        if (!sendsContext) { return; }
        SpectrumContextMessage context;
        context.sourceCentreHz = double(h.station().txFrequencyForSlice(slice));
        context.centreHz = context.sourceCentreHz;
        context.spanHz = 8000.0;
        emit media->transmitContextReceived(kPan, context);
    }

    void key(bool on)
    {
        MoxController* mox = h.station().moxController();
        QVERIFY(mox);
        mox->setMoxCheck({});
        mox->setMox(on);
        QTRY_COMPARE_WITH_TIMEOUT(display->isKeyed(), on, 5000);
        QCOMPARE(pan->showsTransmitView(), on);
        if (on) { sendContext(); }
    }

    void tune(double hz)
    {
        slice->setFrequency(hz);
        QTRY_COMPARE(mirrored()->frequency(), hz);
        sendContext();
    }

    bool shows(double hz) const
    {
        return std::abs(hz - pan->centerFrequency()) < pan->bandwidth() / 2.0;
    }
};

} // namespace

class TstBandChangeWhileKeyed : public QObject {
    Q_OBJECT

    static void localRows()
    {
        QTest::addColumn<bool>("protocol1");
        QTest::addColumn<bool>("clickTune");
        QTest::newRow("Protocol 1") << true << false;
        QTest::newRow("Protocol 1, CTUN") << true << true;
        QTest::newRow("Protocol 2") << false << false;
        QTest::newRow("Protocol 2, CTUN") << false << true;
    }

    static void remoteRows()
    {
        QTest::addColumn<bool>("clickTune");
        QTest::addColumn<bool>("transmitDisplay");
        QTest::newRow("no CTUN") << false << true;
        QTest::newRow("CTUN") << true << true;
        QTest::newRow("older Core, no CTUN") << false << false;
        QTest::newRow("older Core, CTUN") << true << false;
    }

private slots:
    void initTestCase()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        QVERIFY(RemoteWindowHarness::useIsolatedProfile(QStringLiteral("band-change-while-keyed")));
    }
    void init()
    {
        QVERIFY(RemoteWindowHarness::clearIsolatedProfile());
        Test::markAudioFirstRunDone();
        AppSettings::instance().setValue(QStringLiteral("PanLayoutId"), QStringLiteral("1"));
    }
    void cleanupTestCase() { QVERIFY(RemoteWindowHarness::removeIsolatedProfile()); }

    // ── A window running its own DSP ───────────────────────────────────────

    void localPanFollowsABandChange_data() { localRows(); }
    void localPanFollowsABandChange()
    {
        QFETCH(bool, protocol1);
        QFETCH(bool, clickTune);
        LocalRig rig;
        rig.start(protocol1, clickTune);
        if (QTest::currentTestFailed()) { return; }
        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        const double txSpan = rig.pan->bandwidth();

        rig.slice->setFrequency(kOtherBand);

        // Keyed: the transmitter, around its new carrier.
        QCOMPARE(rig.display->carrierHz(), kOtherBand);
        QCOMPARE(rig.pan->centerFrequency(), kOtherBand);
        QCOMPARE(rig.pan->bandwidth(), txSpan);

        rig.key(false);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY2(rig.flagInView(), qPrintable(QString::number(rig.pan->centerFrequency(), 'f', 0)));
        QCOMPARE(rig.pan->bandwidth(), kSpan);
        // The bins are drawn where the receiver is.
        QCOMPARE(rig.pan->ddcCenterFrequency(),
                 rig.model->streamCentreHz(rig.slice->streamIndex()));
        QCOMPARE(rig.slice->frequency(), kOtherBand);
    }

    void localSmallMoveKeepsTheFlagInView_data() { localRows(); }
    void localSmallMoveKeepsTheFlagInView()
    {
        QFETCH(bool, protocol1);
        QFETCH(bool, clickTune);
        LocalRig rig;
        rig.start(protocol1, clickTune);
        if (QTest::currentTestFailed()) { return; }
        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        rig.slice->setFrequency(kStart + 6000.0);
        QCOMPARE(rig.pan->centerFrequency(), kStart + 6000.0);
        rig.key(false);
        if (QTest::currentTestFailed()) { return; }
        // With CTUN the view stays where the operator left it.
        QCOMPARE(rig.pan->centerFrequency(), clickTune ? kStart : kStart + 6000.0);
        QCOMPARE(rig.pan->bandwidth(), kSpan);
        QCOMPARE(rig.pan->ddcCenterFrequency(),
                 rig.model->streamCentreHz(rig.slice->streamIndex()));
    }

    // Band zoom kept for the new band only: the transmit view is left alone
    // and the new band is fitted after the unkey.
    void localBandZoomFitsTheNewBandAfterTheKey()
    {
        AppSettings::instance().setValue(QStringLiteral("Pan/pan-0/BandZoom/40m"), true);
        LocalRig rig;
        rig.start(false, true);
        if (QTest::currentTestFailed()) { return; }
        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        const double txSpan = rig.pan->bandwidth();
        rig.slice->setFrequency(kOtherBand);
        QTest::qWait(50);
        QCOMPARE(rig.pan->centerFrequency(), kOtherBand);
        QCOMPARE(rig.pan->bandwidth(), txSpan);
        rig.key(false);
        if (QTest::currentTestFailed()) { return; }
        QTRY_COMPARE(rig.pan->zoomPreset(), SpectrumWidget::ZoomPreset::Band);
        const auto view = rig.model->bandPlanManager().bandView(
            kOtherBand, rig.model->streamSampleRateHz(rig.slice->streamIndex()));
        QVERIFY(view.has_value());
        QTRY_COMPARE(rig.pan->bandwidth(), view->spanHz);
        QVERIFY(rig.flagInView());
        QCOMPARE(rig.pan->ddcCenterFrequency(),
                 rig.model->streamCentreHz(rig.slice->streamIndex()));
        QCOMPARE(rig.slice->frequency(), kOtherBand);
    }

    // Band zoom on, and a move inside the band: the pan comes back as the
    // band zoom has it, not around the slice.
    void localBandZoomSurvivesAMoveInTheBand_data()
    {
        QTest::addColumn<bool>("clickTune");
        QTest::newRow("no CTUN") << false;
        QTest::newRow("CTUN") << true;
    }
    void localBandZoomSurvivesAMoveInTheBand()
    {
        QFETCH(bool, clickTune);
        LocalRig rig;
        rig.start(false, clickTune);
        if (QTest::currentTestFailed()) { return; }
        rig.pan->zoomToBand();
        QCOMPARE(rig.pan->zoomPreset(), SpectrumWidget::ZoomPreset::Band);
        QTest::qWait(50);
        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        rig.slice->setFrequency(kStart + 6000.0);
        QCOMPARE(rig.pan->centerFrequency(), kStart + 6000.0);
        rig.key(false);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(rig.pan->zoomPreset(), SpectrumWidget::ZoomPreset::Band);
        const auto view = rig.model->bandPlanManager().bandView(
            kStart, rig.model->streamSampleRateHz(rig.slice->streamIndex()));
        QVERIFY(view.has_value());
        QCOMPARE(rig.pan->bandwidth(), view->spanHz);
        if (view->wholeBand) { QCOMPARE(rig.pan->centerFrequency(), view->centerHz); }
        QVERIFY(rig.flagInView());
        QCOMPARE(rig.pan->ddcCenterFrequency(),
                 rig.model->streamCentreHz(rig.slice->streamIndex()));
    }

    // XIT moves the transmitter and not the receiver; RIT neither view.
    void localXitAndRitLeaveTheReceiveView()
    {
        LocalRig rig;
        rig.start(false, false);
        if (QTest::currentTestFailed()) { return; }
        rig.slice->setXitHz(700);
        rig.slice->setXitEnabled(true);
        rig.slice->setRitHz(-400);
        rig.slice->setRitEnabled(true);
        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(rig.pan->centerFrequency(), kStart + 700.0);
        rig.slice->setFrequency(kOtherBand);
        QCOMPARE(rig.pan->centerFrequency(), kOtherBand + 700.0);
        rig.key(false);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(rig.pan->centerFrequency(), kOtherBand);
        QCOMPARE(rig.pan->bandwidth(), kSpan);
    }

    // Two slices on one pan: the other one moving leaves the transmitter's
    // view alone. A second pan is not touched.
    void localOtherSliceAndOtherPanStayPut()
    {
        LocalRig rig;
        rig.start(false, true);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(QMetaObject::invokeMethod(&rig.window, "applyPanLayout",
                                          Q_ARG(QString, QStringLiteral("2v"))));
        SpectrumWidget* second = rig.stack->spectrum(QStringLiteral("pan-1"));
        QVERIFY(second);
        QTRY_VERIFY(second->vfoWidget(1));
        rig.model->sliceById(1)->setFrequency(21'200'000.0);
        const int beside = rig.model->addSlice(kPan);
        QVERIFY(beside >= 0);
        QTRY_VERIFY(rig.pan->vfoWidget(beside));
        rig.model->sliceById(beside)->setFrequency(kStart + 20'000.0);
        rig.stack->panadapter(kPan)->setActiveSliceIndex(rig.slice->sliceIndex());
        rig.pan->setFrequencyRange(kStart, kSpan);
        QCOMPARE(rig.model->txBoundSlice(), rig.slice);
        const double secondCentre = second->centerFrequency();
        const double secondSpan = second->bandwidth();

        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        rig.model->sliceById(beside)->setFrequency(kStart + 25'000.0);
        QCOMPARE(rig.pan->centerFrequency(), kStart);
        rig.slice->setFrequency(kOtherBand);
        QCOMPARE(rig.pan->centerFrequency(), kOtherBand);
        rig.key(false);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(rig.flagInView());
        QCOMPARE(rig.pan->bandwidth(), kSpan);
        QCOMPARE(second->centerFrequency(), secondCentre);
        QCOMPARE(second->bandwidth(), secondSpan);
    }

    // A locked slice refuses the change on the air: nothing moves.
    void localRefusedChangeLeavesTheView()
    {
        LocalRig rig;
        rig.start(false, true);
        if (QTest::currentTestFailed()) { return; }
        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        rig.slice->setLocked(true);
        rig.slice->setFrequency(kOtherBand);
        QCOMPARE(rig.slice->frequency(), kStart);
        QCOMPARE(rig.pan->centerFrequency(), kStart);
        rig.key(false);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(rig.pan->centerFrequency(), kStart);
        QCOMPARE(rig.pan->bandwidth(), kSpan);
    }

    // The band the new pan view is on, kept by the pan, is the slice's when
    // the key ends, so the band's own dB range and waterfall level apply.
    void localPanBandFollowsWhileKeyed()
    {
        LocalRig rig;
        rig.start(false, false);
        if (QTest::currentTestFailed()) { return; }
        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        QSignalSpy centre(rig.pan, &SpectrumWidget::centerFrequencyChanged);
        rig.slice->setFrequency(kOtherBand);
        QVERIFY(!centre.isEmpty());
        QCOMPARE(centre.last().at(0).toDouble(), kOtherBand);
    }

    // ── A window on a Core ─────────────────────────────────────────────────

    void remotePanFollowsABandChange_data() { remoteRows(); }
    void remotePanFollowsABandChange()
    {
        QFETCH(bool, clickTune);
        QFETCH(bool, transmitDisplay);
        RemoteRig rig;
        rig.start(clickTune, transmitDisplay);
        if (QTest::currentTestFailed()) { return; }
        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(rig.pan->centerFrequency(), kStart);
        rig.tune(kOtherBand);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(rig.pan->centerFrequency(), kOtherBand);
        // The display moving never tunes the slice, and so the transmitter.
        QTest::qWait(200);
        QCOMPARE(rig.slice->frequency(), kOtherBand);
        rig.key(false);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY2(rig.shows(kOtherBand),
                 qPrintable(QString::number(rig.pan->centerFrequency(), 'f', 0)));
        QCOMPARE(rig.pan->bandwidth(), kSpan);
    }

    void remoteSmallMoveKeepsTheFlagInView_data() { remoteRows(); }
    void remoteSmallMoveKeepsTheFlagInView()
    {
        QFETCH(bool, clickTune);
        QFETCH(bool, transmitDisplay);
        RemoteRig rig;
        rig.start(clickTune, transmitDisplay);
        if (QTest::currentTestFailed()) { return; }
        rig.key(true);
        if (QTest::currentTestFailed()) { return; }
        rig.tune(kStart + 6000.0);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(rig.pan->centerFrequency(), kStart + 6000.0);
        rig.key(false);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(rig.pan->centerFrequency(), clickTune ? kStart : kStart + 6000.0);
        QCOMPARE(rig.pan->bandwidth(), kSpan);
    }
};

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    TstBandChangeWhileKeyed test;
    QTEST_SET_MAIN_SOURCE_PATH
    // Hosted Linux CI, 2026-12-29: every case builds its own window; 71 s of
    // ctest's 120 s on one run, and past it on the next two with every case
    // still passing. The two functions run per protocol and the two on a Core
    // have an entry each (tests/CMakeLists.txt); any other function runs in
    // the test's own.
    const std::optional<QStringList> arguments = NereusSDR::TestFunctionGroups::arguments(
        test.metaObject(), app.arguments(), "NEREUS_BAND_CHANGE_KEYED_GROUP",
        {{QStringLiteral("local"), {QStringLiteral("localPanFollowsABandChange"),
                                   QStringLiteral("localSmallMoveKeepsTheFlagInView")}},
         {QStringLiteral("remote"), {QStringLiteral("remotePanFollowsABandChange"),
                                   QStringLiteral("remoteSmallMoveKeepsTheFlagInView")}}});
    return arguments ? QTest::qExec(&test, *arguments) : 1;
}
#include "tst_band_change_while_keyed.moc"
