// no-port-check: NereusSDR-original. Desktop host presentation over a borrowed local model.
// Modification history (NereusSDR):
//   2026-12-12 - Verify per-window RX Audio Chain and EQ control.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Exercise TX Audio Guards in a hosting window during handoff.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Verify panel loss during a second TUNE preserves the first off.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - Guard tagged TUNE cancellation during acceptance over MOX.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-02  J.J. Boyd / KG4VCF. Real window/fake Core TX-letter Take
//                regressions: cancellation, current refusal, unchanged RX
//                history, and target lifetime. AI-assisted via OpenAI Codex.
//   2026-10-08  J.J. Boyd / KG4VCF. Issue #357: the hosting window's TUNE
//                (TX applet and container TUN) clears on the release press.
//                AI-assisted via Anthropic Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF. Rotor control plan Task 8: the Rotor
//                applet is shown by default. AI-assisted via Anthropic
//                Claude Code.
//   2026-10-11  J.J. Boyd / KG4VCF. A pan shows the stream of its own
//                slice: the two-band bench case, where a layout change moved
//                a 20 m slice onto a 40 m pan and a drag sent the 40 m
//                receiver to 20 m. AI-assisted via Anthropic Claude Code.
//   2026-10-11  J.J. Boyd / KG4VCF. Run as nine ctest entries
//                (TestFunctionGroups), past the 120 s limit as one under
//                load. AI-assisted via Anthropic Claude Code.
//   2026-10-16  J.J. Boyd / KG4VCF. A reveal that grows the layout docks
//                another device's slice keyed to the pan it makes, flag and
//                stream. AI-assisted via Anthropic Claude Code.
//   2026-10-22, J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//     test ports come from unusedLoopbackPort() (UnusedLoopbackPort.h), below
//     the kernel's ephemeral range, so a parallel test cannot take one between
//     the pick and the listen.
//   2026-10-26, J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//     final review fix wave (I1): a container VFO display's TX box in a
//     hosting window asks for transmit as the flags do, refused with the
//     reason while another device holds it; nothing keys.
//   2026-11-06, J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//     issue 701: a hosted pan nothing picks a stream for keeps the rate of
//     the stream it carries when the wire rate is published, its wide view
//     raises no wideband flag for a slice this window may not use, and a wing
//     click retunes only a slice this window controls.
//     Settings are now this test's own and cleared after every row, since a
//     pan's 500 ms save carried a wide pan into the next row's window.
//   2026-11-25, J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//     the layout group's wideband flag cases run as their own entry,
//     tst_desktop_station_window_wideband: the layout entry ran past the
//     120 s limit on a loaded Linux runner.

#include "UnusedLoopbackPort.h"
#include "gui/HostingSliceActions.h"
#include "gui/MainWindow.h"
#include "gui/hotkeys/devices/AndromedaPanel.h"

#include "core/FFTRouter.h"
#include "core/ReceiverManager.h"
#include "core/TxSliceArbiter.h"
#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/SliceOwnership.h"
#include "core/TciServer.h"
#include "core/TwoToneController.h"
#include "core/TxChannel.h"
#include "core/safety/TransmitHolder.h"
#include "core/safety/TxRefusal.h"
#include "core/session/DeviceSessionRegistry.h"
#include "core/session/StationServer.h"
#include "core/spectrum/FftEnginePool.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/meters/MeterWidget.h"
#include "gui/meters/OtherButtonItem.h"
#include "gui/meters/VfoDisplayItem.h"
#include "gui/applets/RxApplet.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/AppletVisibilityController.h"
#include "gui/multidevice/NoticeCard.h"
#include "gui/multidevice/TakeTransmitDialog.h"
#include "core/session/SliceAccessController.h"
#include "gui/SpectrumWidget.h"
#include "gui/PanadapterApplet.h"
#include "gui/PanadapterStack.h"
#include "gui/widgets/VfoWidget.h"
#include "gui/widgets/RxDashboard.h"
#include "gui/widgets/StatusToast.h"
#include "gui/SliceChooser.h"
#include "gui/PanFloatingWindow.h"
#include "gui/SetupDialog.h"
#include "gui/setup/DspSetupPages.h"
#include "gui/applets/TxEqDialog.h"
#include "gui/widgets/ParametricEqWidget.h"
#include "models/AudioTools.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "models/NotchModel.h"

#include <cmath>
#include <QImage>
#include <QLabel>
#include <QButtonGroup>
#include <QCheckBox>
#include <QDialog>
#include <QMenu>
#include <QPointer>
#include <QPainter>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QToolButton>
#include <QWheelEvent>
#include <QApplication>
#include <QSslSocket>
#include <QTcpServer>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

#include "TestFunctionGroups.h"

#include <memory>
#include <optional>

using namespace NereusSDR;

namespace {

// Fix round 2 (minor 2): a TX channel that records the two-tone
// generator's run state, so a test sees the 2-tone test start.
class ToneRecordingTxChannel : public TxChannel {
public:
    ToneRecordingTxChannel() : TxChannel(1) {}
    void setTxPostGenMode(int) override {}
    void setTxPostGenTTFreq1(double) override {}
    void setTxPostGenTTFreq2(double) override {}
    void setTxPostGenTTMag1(double) override {}
    void setTxPostGenTTMag2(double) override {}
    void setTxPostGenTTPulseToneFreq1(double) override {}
    void setTxPostGenTTPulseToneFreq2(double) override {}
    void setTxPostGenTTPulseMag1(double) override {}
    void setTxPostGenTTPulseMag2(double) override {}
    void setTxPostGenTTPulseFreq(int) override {}
    void setTxPostGenTTPulseDutyCycle(double) override {}
    void setTxPostGenTTPulseTransition(double) override {}
    void setTxPostGenTTPulseIQOut(bool) override {}
    void setTxPostGenRun(bool on) override { runs.append(on); }
    QList<bool> runs;
};
StationHostOptions optionsFor(AppSettings& settings, const QString& directory)
{
    StationHostOptions options;
    options.settings = &settings;
    options.securityDirectory = directory;
    options.hostingDevice = StationHostOptions::HostingDevice{
        QStringLiteral("Shack Mac mini"), QStringLiteral("Shack")};
    options.remoteBind = QStringLiteral("127.0.0.1");
    options.statusPage = false;
    options.remotePort = unusedLoopbackPort();
    return options;
}

VfoWidget* flagFor(MainWindow& window, int id)
{
    for (VfoWidget* flag : window.findChildren<VfoWidget*>()) {
        if (flag->sliceIndex() == id) { return flag; }
    }
    return nullptr;
}

QPushButton* txLetterFor(MainWindow& window, int id)
{
    TxApplet* applet = window.findChild<TxApplet*>();
    if (!applet) { return nullptr; }
    for (QPushButton* button : applet->transmitSliceButtons()) {
        if (button->property("sliceId").toInt() == id) { return button; }
    }
    return nullptr;
}

QMenu* menuNamed(MainWindow& window, const QString& name)
{
    for (QMenu* menu : window.findChildren<QMenu*>()) {
        if (menu->title().remove(QLatin1Char('&')) == name) { return menu; }
    }
    return nullptr;
}

QAction* actionNamed(QMenu* menu, const QString& name)
{
    if (!menu) { return nullptr; }
    for (QAction* action : menu->actions()) {
        if (action->text().remove(QLatin1Char('&')) == name) { return action; }
    }
    return nullptr;
}

QToolButton* sliceTabFor(RxApplet& applet, QChar letter)
{
    for (QToolButton* tab : applet.findChildren<QToolButton*>()) {
        if (tab->isCheckable() && tab->text() == QString(letter)
            && tab->toolTip().startsWith(QStringLiteral("Slice %1").arg(letter))) {
            return tab;
        }
    }
    return nullptr;
}

DeviceSessionRegistry::Entry admitPhone(StationServer& server, QObject& session,
                                        const QByteArray& deviceId)
{
    DeviceSessionRegistry::Entry phone;
    phone.deviceId = deviceId;
    phone.kind = DeviceSessionRegistry::Kind::Paired;
    phone.name = QStringLiteral("Living room iPhone");
    phone.shortName = QStringLiteral("iPhone");
    phone.deviceKind = QStringLiteral("phone");
    const bool admitted = server.deviceSessions()->admit(phone, &session).admission
        == DeviceSessionRegistry::Admission::Admitted;
    if (!admitted) { phone.deviceId.clear(); }
    return phone;
}

int toastsSaying(MainWindow& window, const QString& words)
{
    int count = 0;
    for (StatusToast* toast : window.findChildren<StatusToast*>()) {
        if (toast->message() == words) { ++count; }
    }
    return count;
}

int flagCountFor(MainWindow& window, int id)
{
    int count = 0;
    for (VfoWidget* flag : window.findChildren<VfoWidget*>()) {
        if (flag->sliceIndex() == id) { ++count; }
    }
    return count;
}

bool applyLayout(MainWindow& window, const QString& layoutId)
{
    return QMetaObject::invokeMethod(&window, "applyPanLayout", Q_ARG(QString, layoutId));
}
}

// A layout change that retires the pan of a slice this window listens to:
// A and C (controlled here) share pan-0's stream, B (the phone's) sits
// 1 MHz above on its own stream and pan-1. Going to layout "1" places B on
// pan-0, the pan that remains.
struct PlacedListen
{
    QTemporaryDir directory;
    std::unique_ptr<AppSettings> settings;
    std::unique_ptr<MainWindow> window;
    std::unique_ptr<DesktopStationController> controller;
    QObject phoneSession;
    RadioModel* model{nullptr};
    PanadapterStack* stack{nullptr};
    SpectrumWidget* remaining{nullptr};
    QByteArray phone;
    int aId{-1};
    int bId{-1};
    int cId{-1};
    double viewCentre{0.0};
    double viewSpan{0.0};

    ~PlacedListen()
    {
        if (controller) { controller->stop(); }
    }
};

// Everything up to the layout change; placeListenedSlice() makes it.
void prepareListenedSlice(PlacedListen& f, bool ctun)
{
    QVERIFY(f.directory.isValid());
    f.settings = std::make_unique<AppSettings>(
        f.directory.filePath(QStringLiteral("station.settings")));
    f.window = std::make_unique<MainWindow>(RemoteStationOptions{}, nullptr,
                                            MainWindow::ConnectionStartup::Deferred);
    f.model = f.window->radioModel();
    f.model->setBoardForTest(HPSDRHW::Saturn);
    f.model->configureStreamPool(5, 5, 192000);
    f.model->setConnectionStateForTest(ConnectionState::Connected);
    f.aId = f.model->addSlice(QStringLiteral("pan-0"));
    f.bId = f.model->addSlice(QStringLiteral("pan-1"));
    QVERIFY(applyLayout(*f.window, QStringLiteral("2v")));
    f.stack = f.window->findChild<PanadapterStack*>();
    QVERIFY(f.stack);
    f.cId = f.model->addSlice(QStringLiteral("pan-1"));
    QVERIFY(f.cId >= 0);
    SliceModel* b = f.model->sliceById(f.bId);
    QVERIFY(b);
    b->setFrequency(f.model->sliceById(f.aId)->frequency() + 1'000'000.0);
    QVERIFY(b->streamIndex() != f.model->sliceById(f.aId)->streamIndex());
    f.controller = std::make_unique<DesktopStationController>(
        f.model, optionsFor(*f.settings, f.directory.path()));
    f.window->setDesktopStationController(f.controller.get());
    QVERIFY(f.controller->start(true));
    QVERIFY(f.controller->server());
    f.phone = admitPhone(*f.controller->server(), f.phoneSession,
                         QByteArrayLiteral("phone-device-id-for-layouts-0002")).deviceId;
    QVERIFY(!f.phone.isEmpty());
    f.model->sliceOwnership()->setOwner(f.bId, f.phone);
    QVERIFY(f.model->sliceOwnership()->isListening(SliceOwnership::stationDevice(), f.bId));
    f.remaining = f.stack->spectrum(QStringLiteral("pan-0"));
    QVERIFY(f.remaining);
    if (!ctun) {
        f.remaining->setCtunEnabled(false);
        QVERIFY(!f.remaining->ctunEnabled());
    }
    f.viewCentre = f.remaining->centerFrequency();
    f.viewSpan = f.remaining->bandwidth();
}

void placeListenedSlice(PlacedListen& f)
{
    QVERIFY(applyLayout(*f.window, QStringLiteral("1")));
    QCOMPARE(f.stack->currentLayoutId(), QStringLiteral("1"));
    QCOMPARE(f.stack->spectrum(QStringLiteral("pan-0")), f.remaining);
    QVERIFY(f.model->sliceOwnership()->isListening(SliceOwnership::stationDevice(), f.bId));
}

void takeAMarkerOnlySlice(bool nobodyControlsIt)
{
    if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
    PlacedListen f;
    prepareListenedSlice(f, false);
    if (QTest::currentTestFailed()) { return; }
    RadioInfo info;
    info.boardType = HPSDRHW::Saturn;
    info.protocol = ProtocolVersion::Protocol2;
    f.model->setLastRadioInfoForTest(info);
    placeListenedSlice(f);
    if (QTest::currentTestFailed()) { return; }
    PanadapterApplet* applet = f.stack->panadapter(QStringLiteral("pan-0"));
    QVERIFY(applet);
    applet->setActiveSliceIndex(f.bId);
    QCOMPARE(applet->activeSliceIndex(), f.bId);
    f.remaining->setFrequencyRange(f.remaining->centerFrequency(), 768000.0);
    QVERIFY(f.remaining->extendedMode());
    QVERIFY(!f.model->sliceById(f.bId)->widebandExtensionRequested());
    // With no other slice of this window's to move to, the pan stays on it.
    f.model->removeSlice(f.aId);
    applet->setActiveSliceIndex(f.bId);
    SliceOwnership* ownership = f.model->sliceOwnership();
    if (nobodyControlsIt) {
        ownership->setOwner(f.bId, QByteArray());
        QVERIFY(ownership->leave(f.phone, f.bId));
        QCOMPARE(ownership->listenersOf(f.bId),
                 QList<QByteArray>{SliceOwnership::stationDevice()});
    }
    QVERIFY(!f.model->sliceById(f.bId)->widebandExtensionRequested());

    ownership->setOwner(f.bId, SliceOwnership::stationDevice());

    QCOMPARE(applet->activeSliceIndex(), f.bId);
    QVERIFY(f.model->sliceById(f.bId)->widebandExtensionRequested());
}

// The flag the pan that remains shows for `id`.
VfoWidget* flagOn(SpectrumWidget* pan, int id)
{
    VfoWidget* found = nullptr;
    for (VfoWidget* flag : pan->findChildren<VfoWidget*>()) {
        if (flag->sliceIndex() == id) { found = flag; }
    }
    return found;
}

// Pixels of `id`'s colour in the pan's edge-marker layer, on one side.
int edgeMarkerPixels(SpectrumWidget* pan, int id, bool rightSide)
{
    QImage image(800, 400, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::black);
    {
        QPainter painter(&image);
        pan->drawOffScreenIndicatorForTest(painter, QRect(0, 0, 800, 180),
                                           QRect(0, 200, 800, 180));
    }
    const QRgb colour = VfoWidget::sliceColor(id).rgb();
    int pixels = 0;
    for (int y = 0; y < 180; ++y) {
        for (int x = rightSide ? 400 : 0; x < (rightSide ? 800 : 400); ++x) {
            if (image.pixel(x, y) == colour) { ++pixels; }
        }
    }
    return pixels;
}

// The shift a slice's demodulator needs: from its own stream's centre.
double ownStreamShift(RadioModel* model, SliceModel* slice)
{
    return slice->frequency() - model->streamCentreHz(slice->streamIndex());
}

// Bench case of 2026-10-11 (JJ, Anvelina Pro 3): a window that owns the
// radio with two pans, Slice A on 40 m on pan-0 and Slice B on 20 m on
// pan-1, each on its own receiver, A the active slice. Going to layout "1"
// moves B onto pan-0.
struct TwoBands
{
    std::unique_ptr<MainWindow> window;
    RadioModel* model{nullptr};
    PanadapterStack* stack{nullptr};
    SliceModel* a{nullptr};
    SliceModel* b{nullptr};
    SpectrumWidget* kept{nullptr};
    double viewCenter{0.0};
    double viewSpan{0.0};
};

constexpr double kFortyMetersHz = 7'254'400.0;
constexpr double kTwentyMetersHz = 14'074'000.0;

// The frequency last sent to the receiver a slice is on.
double receiverHz(RadioModel* model, SliceModel* slice)
{
    return double(model->receiverManager()->receiverConfig(slice->streamIndex()).frequencyHz);
}

// True while every slice sits inside the window of its own receiver.
bool receiverCovers(RadioModel* model, SliceModel* slice)
{
    const double halfWindow = model->streamSampleRateHz(slice->streamIndex()) / 2.0;
    return std::abs(slice->frequency() - receiverHz(model, slice)) <= halfWindow;
}

void prepareTwoBands(TwoBands& f)
{
    f.window = std::make_unique<MainWindow>(RemoteStationOptions{}, nullptr,
                                            MainWindow::ConnectionStartup::Deferred);
    f.model = f.window->radioModel();
    f.model->setBoardForTest(HPSDRHW::Saturn);
    f.model->configureStreamPool(5, 5, 192000);
    f.model->setConnectionStateForTest(ConnectionState::Connected);
    const int aId = f.model->addSlice(QStringLiteral("pan-0"));
    const int bId = f.model->addSlice(QStringLiteral("pan-1"));
    QVERIFY(applyLayout(*f.window, QStringLiteral("2v")));
    f.stack = f.window->findChild<PanadapterStack*>();
    QVERIFY(f.stack);
    f.a = f.model->sliceById(aId);
    f.b = f.model->sliceById(bId);
    QVERIFY(f.a && f.b);
    f.a->setFrequency(kFortyMetersHz);
    f.b->setFrequency(kTwentyMetersHz);
    QVERIFY(f.a->streamIndex() >= 0);
    QVERIFY(f.b->streamIndex() >= 0);
    QVERIFY(f.a->streamIndex() != f.b->streamIndex());
    f.model->setActiveSlice(f.model->slices().indexOf(f.a));
    QCOMPARE(f.model->activeSlice(), f.a);
    QVERIFY(f.model->receiverManager());
    QVERIFY(receiverCovers(f.model, f.a));
    QVERIFY(receiverCovers(f.model, f.b));
    f.kept = f.stack->spectrum(QStringLiteral("pan-0"));
    QVERIFY(f.kept);
    QVERIFY(f.kept->ctunEnabled());
    QTRY_COMPARE(f.kept->ddcCenterFrequency(), f.model->streamCentreHz(f.a->streamIndex()));
    f.viewCenter = f.kept->centerFrequency();
    f.viewSpan = f.kept->bandwidth();
    QVERIFY(std::abs(f.viewCenter - kFortyMetersHz) <= f.viewSpan / 2.0);
}

// Layout "1": B moves onto pan-0, and `own` is that pan's own slice after.
void shrinkToOnePan(TwoBands& f, SliceModel* own)
{
    const int aStream = f.a->streamIndex();
    const int bStream = f.b->streamIndex();
    QVERIFY(applyLayout(*f.window, QStringLiteral("1")));
    QCOMPARE(f.stack->currentLayoutId(), QStringLiteral("1"));
    QCOMPARE(f.stack->spectrum(QStringLiteral("pan-0")), f.kept);
    PanadapterApplet* pan = f.stack->panadapter(QStringLiteral("pan-0"));
    QVERIFY(pan);
    QVERIFY(pan->associatedSlices().contains(f.b->sliceIndex()));
    QCOMPARE(pan->activeSliceIndex(), own->sliceIndex());
    QCOMPARE(f.a->streamIndex(), aStream);
    QCOMPARE(f.b->streamIndex(), bStream);
}

// What a pan drag does: the widget moves its view, then reports the center.
void dragPan(SpectrumWidget* pan, double byHz)
{
    const double center = pan->centerFrequency() + byHz;
    pan->setFrequencyRange(center, pan->bandwidth());
    emit pan->centerChanged(center);
}

// One FFT frame from `stream`, as its engine hands it to the window.
bool feedFrame(MainWindow& window, int stream)
{
    const QVector<float> frame(4096, 1.0e-12f);
    return QMetaObject::invokeMethod(&window, "dispatchFftFrameToPans", stream, frame, 1.0, 0.0,
                                     window.fftEnginePoolForTest()->inputGeneration());
}

// Issue 701. A hosting window on Protocol 2 with two pans. Slice B is on pan-1,
// on its own stream, with pan-1 active and wide. B is still this window's until
// giveSliceToThePhone.
struct ForeignSliceOnPan
{
    static constexpr double kStreamRateHz = 96000.0;
    static constexpr double kSpanHz = 384000.0;
    QTemporaryDir directory;
    std::unique_ptr<AppSettings> settings;
    std::unique_ptr<MainWindow> window;
    std::unique_ptr<DesktopStationController> controller;
    QObject phoneSession;
    RadioModel* model{nullptr};
    SpectrumWidget* pan{nullptr};
    SliceModel* slice{nullptr};
    QByteArray phone;
    int sliceId{-1};
    int stream{-1};

    ~ForeignSliceOnPan()
    {
        if (controller) { controller->stop(); }
    }
};

void prepareForeignSliceOnPan(ForeignSliceOnPan& f)
{
    QVERIFY(f.directory.isValid());
    f.settings = std::make_unique<AppSettings>(
        f.directory.filePath(QStringLiteral("station.settings")));
    f.window = std::make_unique<MainWindow>(RemoteStationOptions{}, nullptr,
                                            MainWindow::ConnectionStartup::Deferred);
    f.window->resize(1280, 800);
    f.window->show();
    f.model = f.window->radioModel();
    f.model->setBoardForTest(HPSDRHW::Saturn);
    RadioInfo info;
    info.boardType = HPSDRHW::Saturn;
    info.protocol = ProtocolVersion::Protocol2;
    f.model->setLastRadioInfoForTest(info);
    f.model->configureStreamPool(5, 5, 192000);
    f.model->setConnectionStateForTest(ConnectionState::Connected);
    const int aId = f.model->addSlice(QStringLiteral("pan-0"));
    f.sliceId = f.model->addSlice(QStringLiteral("pan-1"));
    QVERIFY(applyLayout(*f.window, QStringLiteral("2v")));
    auto* stack = f.window->findChild<PanadapterStack*>();
    QVERIFY(stack);
    f.pan = stack->spectrum(QStringLiteral("pan-1"));
    QVERIFY(f.pan);
    f.slice = f.model->sliceById(f.sliceId);
    QVERIFY(f.slice);
    f.slice->setFrequency(f.model->sliceById(aId)->frequency() + 1'000'000.0);
    f.stream = f.slice->streamIndex();
    QVERIFY(f.stream >= 0 && f.stream != f.model->sliceById(aId)->streamIndex());
    f.controller = std::make_unique<DesktopStationController>(
        f.model, optionsFor(*f.settings, f.directory.path()));
    f.window->setDesktopStationController(f.controller.get());
    QVERIFY(f.controller->start(true));
    QVERIFY(f.controller->server());
    f.phone = admitPhone(*f.controller->server(), f.phoneSession,
                         QByteArrayLiteral("phone-device-id-for-pan-rate-01")).deviceId;
    QVERIFY(!f.phone.isEmpty());
    stack->setActivePan(QStringLiteral("pan-1"));
    QCOMPARE(stack->activePanId(), QStringLiteral("pan-1"));
    f.pan->setFrequencyRange(f.pan->centerFrequency(), ForeignSliceOnPan::kSpanHz);
}

// The phone controls the slice and this window does not listen. Its stream
// moves to its own rate, under the pan's span, and a VFO tick runs the routing
// pass, which finds that nothing picks a stream for the pan.
void giveSliceToThePhone(ForeignSliceOnPan& f)
{
    SliceOwnership* ownership = f.model->sliceOwnership();
    ownership->setOwner(f.sliceId, f.phone);
    QVERIFY(ownership->leave(SliceOwnership::stationDevice(), f.sliceId));
    QVERIFY(f.model->setStreamSampleRate(f.stream, static_cast<int>(ForeignSliceOnPan::kStreamRateHz)));
    f.slice->setFrequency(f.slice->frequency() + 100.0);
    QCOMPARE(f.slice->streamIndex(), f.stream);
    QTRY_COMPARE(f.pan->sampleRate(), ForeignSliceOnPan::kStreamRateHz);
    QCOMPARE(f.pan->bandwidth(), ForeignSliceOnPan::kSpanHz);
}

class TstDesktopStationWindow final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        const QString profile =
            QStringLiteral("desktop-station-window-%1").arg(QCoreApplication::applicationPid());
        AppSettings::setProfileOverride(profile);
        m_isolatedSettingsPath = AppSettings::resolveSettingsPath(profile);
        QCOMPARE(AppSettings::instance().filePath(), m_isolatedSettingsPath);
        AppSettings::instance().clear();
    }

    // A pan saves its display settings 500 ms after a change, so a row that
    // lasts that long, as any can under load, would hand its wide pan to the
    // next row's window. Nothing a row saves reaches the next.
    void cleanup()
    {
        if (AppSettings::instance().filePath() == m_isolatedSettingsPath) {
            AppSettings::instance().clear();
        }
    }

    // A row that quits saves the settings, which leaves this profile's folder.
    void cleanupTestCase()
    {
        const QFileInfo settingsFile(m_isolatedSettingsPath);
        QDir profile = settingsFile.dir();
        if (QStandardPaths::isTestModeEnabled()
            && profile.path().contains(QStringLiteral("/profiles/desktop-station-window-"))) {
            profile.removeRecursively();
        }
    }

    // Rotor control plan Task 8: the Rotor applet is shown by default, like
    // the amplifier and tuner; with no rotor it stays, greyed with the
    // reason.
    void theRotorAppletIsShownByDefault()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        auto* visibility = window.findChild<AppletVisibilityController*>();
        QVERIFY(visibility);
        QVERIFY(visibility->isVisible(QStringLiteral("Rotor")));
    }

    void hostedDashboardClearsWhenDesktopLosesLastReceiver()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        SliceModel* a = model->sliceById(aId);
        SliceModel* b = model->sliceById(bId);
        QVERIFY(a && b);
        a->setDspMode(DSPMode::CWU);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        SliceOwnership* ownership = model->sliceOwnership();
        ownership->setOwner(bId, QByteArrayLiteral("token:phone"));
        auto* dashboard = window.findChild<RxDashboard*>();
        QVERIFY(dashboard);
        QCOMPARE(dashboard->slice(), a);
        QCOMPARE(dashboard->modeText(), QStringLiteral("CWU"));

        ownership->setOwner(aId, QByteArrayLiteral("token:phone"));
        // Slice control plan Task 3: the former controller stays a listener,
        // so the bottom bar follows A as a listened slice (ruling U7).
        QVERIFY(ownership->isListening(SliceOwnership::stationDevice(), aId));
        QCOMPARE(dashboard->slice(), a);
        // It clears once the desktop neither controls nor listens to a slice.
        QVERIFY(ownership->leave(SliceOwnership::stationDevice(), aId));
        QVERIFY(ownership->leave(SliceOwnership::stationDevice(), bId));
        QCOMPARE(dashboard->slice(), nullptr);
        QCOMPARE(dashboard->modeText(), QStringLiteral("–"));
        QVERIFY(dashboard->sliceLetter().isNull());

        ownership->setOwner(bId, SliceOwnership::stationDevice());
        b->setDspMode(DSPMode::AM);
        QCOMPARE(dashboard->slice(), b);
        QCOMPARE(dashboard->sliceLetter(), QLatin1Char('B'));
        QCOMPARE(dashboard->modeText(), QStringLiteral("AM"));
    }

    void hostedSetupEditsOnlyDesktopReceiver()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        const int cId = model->addSlice(QStringLiteral("pan-0"));
        SliceModel* a = model->sliceById(aId);
        SliceModel* b = model->sliceById(bId);
        SliceModel* c = model->sliceById(cId);
        QVERIFY(a && b && c);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        SliceOwnership* ownership = model->sliceOwnership();
        ownership->setOwner(bId, QByteArrayLiteral("token:phone"));
        QVERIFY(model->setActiveSliceByIdFor(QByteArrayLiteral("token:phone"), bId));
        model->setTransmitHolder(QByteArrayLiteral("token:phone"));
        QCOMPARE(model->activeSlice(), b);
        QCOMPARE(ownership->activeFor(SliceOwnership::stationDevice()), aId);

        SetupDialog* dialog = nullptr;
        connect(&window, &MainWindow::setupDialogCreated, &window,
                [&dialog](SetupDialog* created) { dialog = created; });
        QVERIFY(QMetaObject::invokeMethod(&window, "createSetupDialog"));
        QVERIFY(dialog);
        dialog->selectPage(QStringLiteral("AGC/ALC"));
        auto* agc = dialog->findChild<AgcAlcSetupPage*>();
        QVERIFY(agc);
        auto attack = [agc] {
            for (QSpinBox* spin : agc->findChildren<QSpinBox*>()) {
                if (spin->property("nereusSetupId").toString() == QStringLiteral("dsp.agcAlc.agcAttack")) {
                    return spin;
                }
            }
            return static_cast<QSpinBox*>(nullptr);
        };
        QVERIFY(attack());
        attack()->setValue(37);
        QCOMPARE(a->agcAttack(), 37);
        QVERIFY(b->agcAttack() != 37);

        QVERIFY(model->setActiveSliceByIdFor(SliceOwnership::stationDevice(), cId));
        QCOMPARE(model->activeSlice(), b);
        QVERIFY(attack());
        attack()->setValue(53);
        QCOMPARE(c->agcAttack(), 53);
        QCOMPARE(a->agcAttack(), 37);
        QVERIFY(b->agcAttack() != 53);

        dialog->selectPage(QStringLiteral("TNF"));
        auto* tnf = dialog->findChild<MnfSetupPage*>();
        QVERIFY(tnf);
        auto* add = tnf->findChild<QPushButton*>(QStringLiteral("btnMNFAdd"));
        QVERIFY(add);
        c->setFrequency(14074000.0);
        b->setFrequency(7100000.0);
        add->click();
        QCOMPARE(model->notchModel()->notches().size(), 1);
        QCOMPARE(model->notchModel()->notches().first().centerHz, c->frequency());
        dialog->close();

        // A flag shortcut names C explicitly. It must first select C for
        // this desktop, even while B remains the Core's active receiver.
        QVERIFY(model->setActiveSliceByIdFor(SliceOwnership::stationDevice(), aId));
        QCOMPARE(model->activeSlice(), b);
        VfoWidget* cFlag = flagFor(window, cId);
        QVERIFY(cFlag);
        dialog = nullptr;
        QVERIFY(QMetaObject::invokeMethod(cFlag, "openSetupRequested"));
        QCOMPARE(ownership->activeFor(SliceOwnership::stationDevice()), cId);
        QVERIFY(dialog);
        auto* flagAgc = dialog->findChild<AgcAlcSetupPage*>();
        QVERIFY(flagAgc);
        QSpinBox* flagAttack = nullptr;
        for (QSpinBox* spin : flagAgc->findChildren<QSpinBox*>()) {
            if (spin->property("nereusSetupId").toString()
                == QStringLiteral("dsp.agcAlc.agcAttack")) {
                flagAttack = spin;
                break;
            }
        }
        QVERIFY(flagAttack);
        flagAttack->setValue(69);
        QCOMPARE(c->agcAttack(), 69);
        QVERIFY(b->agcAttack() != 69);

        QPointer<QSpinBox> oldFlagAttack(flagAttack);
        ownership->setOwner(cId, QByteArrayLiteral("token:phone"));
        ownership->setOwner(aId, QByteArrayLiteral("token:phone"));
        QCOMPARE(ownership->activeFor(SliceOwnership::stationDevice()), -1);
        QVERIFY(oldFlagAttack.isNull());
        dialog->selectPage(QStringLiteral("TNF"));
        auto* emptyTnf = dialog->findChild<MnfSetupPage*>();
        QVERIFY(emptyTnf);
        auto* disabledAdd = emptyTnf->findChild<QPushButton*>(QStringLiteral("btnMNFAdd"));
        QVERIFY(disabledAdd);
        QVERIFY(!disabledAdd->isEnabled());
        disabledAdd->click();
        QCOMPARE(model->notchModel()->notches().size(), 1);
        dialog->close();
    }

    void foreignGlobalActiveNeverBecomesDesktopTarget()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        const int cId = model->addSlice(QStringLiteral("pan-0"));
        SliceModel* a = model->sliceById(aId);
        SliceModel* b = model->sliceById(bId);
        SliceModel* c = model->sliceById(cId);
        QVERIFY(a && b && c);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        SliceOwnership* ownership = model->sliceOwnership();
        ownership->setOwner(bId, QByteArrayLiteral("token:phone"));
        QVERIFY(model->setActiveSliceByIdFor(QByteArrayLiteral("token:phone"), bId));
        model->setTransmitHolder(QByteArrayLiteral("token:phone"));
        QCOMPARE(model->activeSlice(), b);
        QCOMPARE(ownership->activeFor(SliceOwnership::stationDevice()), aId);

        QMenu* dsp = menuNamed(window, QStringLiteral("DSP"));
        QVERIFY(dsp);
        QAction* anf = actionNamed(dsp, QStringLiteral("ANF"));
        QVERIFY(anf);
        anf->trigger();
        QVERIFY(a->anfEnabled());
        QVERIFY(!b->anfEnabled());
        QAction* nbMenuAction = actionNamed(dsp, QStringLiteral("NB"));
        QVERIFY(nbMenuAction);
        QMenu* nb = nbMenuAction->menu();
        QVERIFY(nb);
        QAction* nbAction = actionNamed(nb, QStringLiteral("NB"));
        QVERIFY(nbAction);
        nbAction->trigger();
        QCOMPARE(a->nbMode(), NbMode::NB);
        // Co-hosted slices intentionally share the stream's single NB state.
        QCOMPARE(b->nbMode(), NbMode::NB);
        QMenu* mode = menuNamed(window, QStringLiteral("Mode"));
        QVERIFY(mode);
        QAction* am = actionNamed(mode, QStringLiteral("AM"));
        QVERIFY(am);
        const DSPMode foreignMode = b->dspMode();
        am->trigger();
        QCOMPARE(a->dspMode(), DSPMode::AM);
        QCOMPARE(b->dspMode(), foreignMode);

        auto* dashboard = window.findChild<RxDashboard*>();
        QVERIFY(dashboard);
        QCOMPARE(dashboard->sliceLetter(), a->sliceLetter());
        auto* pans = window.findChild<PanadapterStack*>();
        QVERIFY(pans);
        auto* pan = pans->panadapter(QStringLiteral("pan-0"));
        QVERIFY(pan);
        QCOMPARE(pan->activeSliceIndex(), aId);
        pan->setActiveSliceIndex(bId);  // stale foreign pan selection
        const double foreignHz = b->frequency();
        const double tunedHz = a->frequency() + 1000.0;
        QVERIFY(QMetaObject::invokeMethod(pan->spectrumWidget(), "frequencyClicked",
            Qt::DirectConnection, Q_ARG(double, tunedHz)));
        QCOMPARE(a->frequency(), tunedHz);
        QCOMPARE(b->frequency(), foreignHz);

        QVERIFY(model->setActiveSliceByIdFor(SliceOwnership::stationDevice(), cId));
        QCOMPARE(model->activeSlice(), b);
        QCOMPARE(dashboard->sliceLetter(), c->sliceLetter());
        QCOMPARE(pan->activeSliceIndex(), cId);
        anf->trigger();
        QVERIFY(c->anfEnabled());
        QVERIFY(!b->anfEnabled());

        ContainerWidget* container = window.findChild<ContainerWidget*>();
        QVERIFY(container);
        container->setRxSource(bId + 1);
        QVERIFY(QMetaObject::invokeMethod(container, "otherButtonClicked", Qt::DirectConnection,
            Q_ARG(int, int(OtherButtonItem::ButtonId::Snb))));
        QVERIFY(!b->snbEnabled());
    }

    void hostModeOwnFlagsAndDetach()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        SliceModel* a = model->sliceById(aId);
        SliceModel* b = model->sliceById(bId);
        QVERIFY(a && b);
        VfoWidget* flagA = flagFor(window, a->sliceIndex());
        VfoWidget* flagB = flagFor(window, b->sliceIndex());
        QVERIFY(flagA && flagB);

        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        auto* tci = window.findChild<TciServer*>();
        QVERIFY(tci);
        QVERIFY(tci->desktopHostMode());
        SliceOwnership* ownership = model->sliceOwnership();
        QCOMPARE(ownership->activeFor(SliceOwnership::stationDevice()), a->sliceIndex());
        QCOMPARE(controller.server()->takeTransmitForStation({}, {}),
                 TransmitHolder::TakeVerdict::AtOnce);
        window.refreshDesktopStationState();
        QVERIFY(flagA->txSliceShown());

        ownership->setOwner(b->sliceIndex(), QByteArrayLiteral("token:phone"));
        // The former controller stays a listener (Task 3); leaving makes B
        // wholly the phone's, shown as its marker.
        QVERIFY(ownership->leave(SliceOwnership::stationDevice(), b->sliceIndex()));
        QVERIFY(flagA->stationPresentationAllowed());
        QVERIFY(!flagB->stationPresentationAllowed());
        QVERIFY(!flagB->txSliceShown());
        SpectrumWidget* spectrum = qobject_cast<SpectrumWidget*>(flagB->parentWidget());
        QVERIFY(spectrum);
        QCOMPARE(spectrum->foreignSliceMarkers().size(), 1);
        spectrum->updateVfoPositions();
        QVERIFY(flagB->isHidden());
        QVERIFY(model->setActiveSliceByIdFor(SliceOwnership::stationDevice(),
                                             a->sliceIndex()));
        QCOMPARE(ownership->activeFor(SliceOwnership::stationDevice()), a->sliceIndex());
        QVERIFY(!model->setActiveSliceByIdFor(SliceOwnership::stationDevice(),
                                              b->sliceIndex()));

        window.setDesktopStationController(nullptr);
        QVERIFY(!controller.enabled());
        QVERIFY(!tci->desktopHostMode());
        QVERIFY(flagB->stationPresentationAllowed());
        QVERIFY(spectrum->foreignSliceMarkers().isEmpty());
        auto replacement = std::make_unique<DesktopStationController>(
            model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(replacement.get());
        QVERIFY(replacement->start(true));
        QVERIFY(tci->desktopHostMode());
        QCOMPARE(spectrum->foreignSliceMarkers().size(), 1);
        replacement.reset();
        QVERIFY(!tci->desktopHostMode());
        QVERIFY(flagB->stationPresentationAllowed());
        QVERIFY(spectrum->foreignSliceMarkers().isEmpty());
        SetupDialog* observed = nullptr;
        connect(&window, &MainWindow::setupDialogCreated, &window,
                [&observed](SetupDialog* dialog) { observed = dialog; });
        QVERIFY(QMetaObject::invokeMethod(&window, "createSetupDialog"));
        QVERIFY(observed);
        observed->close();
    }

    void hostShowsOtherDeviceAsForeignMarker()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        SliceModel* a = model->sliceById(aId);
        SliceModel* b = model->sliceById(bId);
        QVERIFY(a && b);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        DeviceSessionRegistry::Entry phone;
        phone.deviceId = QByteArrayLiteral("phone-device-id-for-away-state-01");
        phone.kind = DeviceSessionRegistry::Kind::Paired;
        phone.name = QStringLiteral("Living room iPhone");
        phone.shortName = QStringLiteral("iPhone");
        phone.deviceKind = QStringLiteral("phone");
        QCOMPARE(server->deviceSessions()->admit(phone, &phoneSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        auto* spectrum = window.findChild<PanadapterStack*>()->panadapter(
            QStringLiteral("pan-0"))->spectrumWidget();
        QVERIFY(spectrum);
        SliceOwnership* ownership = model->sliceOwnership();
        ownership->setOwner(bId, phone.deviceId);
        // The former controller stays a listener (Task 3); leaving makes B
        // wholly the phone's, shown as its marker.
        QVERIFY(ownership->leave(SliceOwnership::stationDevice(), bId));
        QVERIFY(flagFor(window, aId)->stationPresentationAllowed());
        QVERIFY(!flagFor(window, bId)->stationPresentationAllowed());
        QCOMPARE(spectrum->sliceMarkerGeometry().size(), 1);
        QCOMPARE(spectrum->sliceMarkerGeometry().first().flag,
                 static_cast<const VfoWidget*>(flagFor(window, aId)));
        QCOMPARE(spectrum->foreignSliceMarkers().size(), 1);
        const auto first = spectrum->foreignSliceMarkers().first();
        QCOMPARE(first.sliceId, bId);
        QCOMPARE(first.letter, QStringLiteral("B"));
        QCOMPARE(first.ownerShortName, QStringLiteral("iPhone"));
        QCOMPARE(first.color, VfoWidget::sliceColor(bId));
        QCOMPARE(SpectrumWidget::foreignMarkerLabel(first), QStringLiteral("B iPhone"));

        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(server->transmitHolder()->askKey(key).verdict, KeyingVerdict::Admit);
        b->setTxSlice(true);
        QVERIFY(b->txSliceMarked());
        QVERIFY(spectrum->foreignSliceMarkers().first().tx);
        QCOMPARE(SpectrumWidget::foreignMarkerLabel(spectrum->foreignSliceMarkers().first()),
                 QStringLiteral("B iPhone TX"));
        server->transmitHolder()->release(phone.deviceId, QStringLiteral("test release"));
        QVERIFY(!spectrum->foreignSliceMarkers().first().tx);

        auto* extra = window.findChild<PanadapterStack*>()->addPanadapter(
            QStringLiteral("pan-1"));
        QVERIFY(extra && extra->spectrumWidget());
        QCOMPARE(extra->spectrumWidget()->foreignSliceMarkers().size(), 1);

        b->setFrequency(b->frequency() + 1200.0);
        b->setFilter(150, 2700);
        QCOMPARE(spectrum->foreignSliceMarkers().first().centreHz, b->frequency());
        QCOMPARE(spectrum->foreignSliceMarkers().first().filterLowHz, 150);
        QCOMPARE(spectrum->foreignSliceMarkers().first().filterHighHz, 2700);
        server->deviceSessions()->sessionEnded(phone.deviceId, &phoneSession,
            DeviceSessionRegistry::EndKind::Dropped);
        QVERIFY(spectrum->foreignSliceMarkers().first().away);

        ownership->setOwner(bId, SliceOwnership::stationDevice());
        QVERIFY(spectrum->foreignSliceMarkers().isEmpty());
        QCOMPARE(spectrum->sliceMarkerGeometry().size(), 2);
        ownership->hold(bId, phone.deviceId);
        QCOMPARE(spectrum->foreignSliceMarkers().size(), 1);
        QVERIFY(spectrum->foreignSliceMarkers().first().away);
        QCOMPARE(spectrum->sliceMarkerGeometry().size(), 1);
        ownership->setOwner(bId, phone.deviceId);
        // Still a listener: B keeps a read-only flag, not a marker.
        QVERIFY(spectrum->foreignSliceMarkers().isEmpty());
        QCOMPARE(spectrum->sliceMarkerGeometry().size(), 2);
        QVERIFY(flagFor(window, bId)->isListening());
        QVERIFY(ownership->leave(SliceOwnership::stationDevice(), bId));
        QCOMPARE(spectrum->foreignSliceMarkers().size(), 1);

        ownership->setOwner(aId, phone.deviceId);
        QVERIFY(ownership->leave(SliceOwnership::stationDevice(), aId));
        QVERIFY(spectrum->sliceMarkerGeometry().isEmpty());
        QCOMPARE(spectrum->foreignSliceMarkers().size(), 2);
        model->removeSlice(bId);
        QCOMPARE(spectrum->foreignSliceMarkers().size(), 1);
        controller.stop();
        QVERIFY(spectrum->foreignSliceMarkers().isEmpty());
    }

    // Take-over re-review (N-3): the hosting window's controlTaken card
    // stays when Take it back is refused and may be tried again (the slice
    // transmitting), and goes when the take-back works.
    void hostTakeItBackCardStaysWhileItMayBeTriedAgain()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-take-back-01"));
        QVERIFY(!phone.deviceId.isEmpty());
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        QCOMPARE(ownership->mark(aId).owner, station);

        const auto cards = [&window]() {
            QList<NoticeCard*> shown;
            for (NoticeCard* card : window.findChildren<NoticeCard*>()) {
                if (card->isVisibleTo(&window) && card->takeBackButton() != nullptr) {
                    shown.append(card);
                }
            }
            return shown;
        };
        SliceAccessController* access = server->sliceAccessController();
        QVERIFY(access);
        const SliceOwnership::SliceRef ref{aId, ownership->incarnation(aId)};
        QVERIFY(access->listen(phone.deviceId, ref).accepted);
        const SliceAccessController::Result took =
            access->takeControl(phone.deviceId, ref, ownership->controlRevision(aId));
        QVERIFY2(took.accepted, qPrintable(took.reason));
        QCOMPARE(ownership->mark(aId).owner, phone.deviceId);
        QTRY_COMPARE(cards().size(), 1);
        NoticeCard* card = cards().first();
        QVERIFY(card->takeBackButton()->isEnabled());

        // The phone keys on the slice it took: Take it back is refused and
        // may be tried again, so the card stays.
        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(server->transmitHolder()->askKey(key).verdict, KeyingVerdict::Admit);
        server->transmitHolder()->setKeyed(true);
        TxSliceArbiter* arbiter = model->txSliceArbiter();
        if (arbiter->txBoundSliceId() != aId) {
            QVERIFY(arbiter->requestHandoff(aId, phone.deviceId));
        }
        QVERIFY(server->sliceOnAir(aId));
        card->takeBackButton()->click();
        QTest::qWait(100);
        QCOMPARE(ownership->mark(aId).owner, phone.deviceId);
        QCOMPARE(cards().size(), 1);

        // Once it stops, the same tap works (JJ's wider ruling, 2026-09-30:
        // every slice can be taken, and the one refusal is while it
        // transmits). The phone, a session with no link here, cannot stay
        // on as a listener, so it loses the slice; the card goes.
        server->transmitHolder()->release(phone.deviceId, QStringLiteral("test release"));
        QVERIFY(!server->sliceOnAir(aId));
        cards().first()->takeBackButton()->click();
        QTRY_COMPARE(ownership->mark(aId).owner, station);
        QVERIFY(!ownership->listenersOf(aId).contains(phone.deviceId));
        QTRY_COMPARE(cards().size(), 0);
        controller.stop();
    }

    // Review fix (Job B, c): once the phone lets go of the slice, control
    // moved on. The host's Take it back can never run now: it is refused,
    // the card goes, ownership does not change, and asked again the Core
    // answers "That can no longer be taken back.".
    void hostTakeItBackCardGoesAfterThePhoneReleases()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-take-back-02"));
        QVERIFY(!phone.deviceId.isEmpty());
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        QCOMPARE(ownership->mark(aId).owner, station);

        const auto cards = [&window]() {
            QList<NoticeCard*> shown;
            for (NoticeCard* card : window.findChildren<NoticeCard*>()) {
                if (card->isVisibleTo(&window) && card->takeBackButton() != nullptr) {
                    shown.append(card);
                }
            }
            return shown;
        };
        SliceAccessController* access = server->sliceAccessController();
        QVERIFY(access);
        const SliceOwnership::SliceRef ref{aId, ownership->incarnation(aId)};
        QVERIFY(access->listen(phone.deviceId, ref).accepted);
        const SliceAccessController::Result took =
            access->takeControl(phone.deviceId, ref, ownership->controlRevision(aId));
        QVERIFY2(took.accepted, qPrintable(took.reason));
        QCOMPARE(ownership->mark(aId).owner, phone.deviceId);
        QTRY_COMPARE(cards().size(), 1);
        NoticeCard* card = cards().first();
        QVERIFY(card->takeBackButton()->isEnabled());

        const SliceAccessController::Result released =
            access->release(phone.deviceId, SliceOwnership::SliceRef{aId, ownership->incarnation(aId)},
                            ownership->controlRevision(aId));
        QVERIFY2(released.accepted, qPrintable(released.reason));
        const QByteArray ownerAfterRelease = ownership->mark(aId).owner;
        QVERIFY(ownerAfterRelease != phone.deviceId);
        const quint64 revisionAfterRelease = ownership->controlRevision(aId);

        HostingSliceActions* actions = window.hostingSliceActionsForTest();
        QVERIFY(actions);
        QSignalSpy answered(actions, &HostingSliceActions::finished);
        QSignalSpy ended(actions, &HostingSliceActions::takeBackAnswered);
        card->takeBackButton()->click();
        QTRY_VERIFY(!answered.isEmpty());
        QList<QVariant> answer = answered.takeFirst();
        QCOMPARE(answer.at(0).toByteArray(), QByteArrayLiteral("notice.takeBack"));
        QVERIFY(!answer.at(2).toBool());
        // Desktop listening lane (JJ, 2026-09-30): the phone released the
        // slice, so the take-back record is void and the first tap says so
        // (it used to answer with slice.takeControl's stale-revision
        // words). The Core forgets the take-back.
        QCOMPARE(answer.at(3).toString(), QStringLiteral("That can no longer be taken back."));
        QTRY_COMPARE(ended.size(), 1);
        QVERIFY(ended.first().at(1).toBool());
        QTRY_COMPARE(cards().size(), 0);
        // Asked again, the Core has nothing left to take back.
        actions->takeBack(ended.first().at(0).toLongLong());
        QTRY_VERIFY(!answered.isEmpty());
        answer = answered.takeFirst();
        QVERIFY(!answer.at(2).toBool());
        QCOMPARE(answer.at(3).toString(), QStringLiteral("That can no longer be taken back."));
        QCOMPARE(ownership->mark(aId).owner, ownerAfterRelease);
        QCOMPARE(ownership->controlRevision(aId), revisionAfterRelease);
        controller.stop();
    }

    // TX rulings review (N-3 through the card): closing a controlTaken
    // card with its close button forgets its Take it back record.
    void closingTheHostCardForgetsItsTakeBack()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-card-close-1"));
        QVERIFY(!phone.deviceId.isEmpty());
        SliceOwnership* ownership = model->sliceOwnership();

        const auto cards = [&window]() {
            QList<NoticeCard*> found;
            for (NoticeCard* card : window.findChildren<NoticeCard*>()) {
                if (card->isVisibleTo(&window) && card->takeBackButton() != nullptr) {
                    found.append(card);
                }
            }
            return found;
        };
        HostingSliceActions* actions = window.hostingSliceActionsForTest();
        QVERIFY(actions);
        qint64 noticeId = 0;
        connect(actions, &HostingSliceActions::notice, &window,
                [&noticeId](const SessionMessage& notice) { noticeId = notice.prompt.id; });
        SliceAccessController* access = server->sliceAccessController();
        const SliceOwnership::SliceRef ref{aId, ownership->incarnation(aId)};
        QVERIFY(access->listen(phone.deviceId, ref).accepted);
        QVERIFY(access->takeControl(phone.deviceId, ref, ownership->controlRevision(aId)).accepted);
        QTRY_COMPARE(cards().size(), 1);
        QVERIFY(noticeId != 0);
        QVERIFY(actions->hasTakeBackForTest(noticeId));

        NoticeCard* card = cards().first();
        QVERIFY(card->closeButton());
        card->closeButton()->click();
        QTRY_COMPARE(cards().size(), 0);
        QVERIFY(!actions->hasTakeBackForTest(noticeId));
        controller.stop();
    }

    void hostAudioToolsFollowReceiverControl()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        const QByteArray phone = QByteArrayLiteral("token:phone");
        ownership->setOwner(bId, phone);
        QVERIFY(model->setActiveSliceByIdFor(phone, bId));
        model->setTransmitHolder(phone);
        QCOMPARE(model->activeSlice(), model->sliceById(bId));
        QCOMPARE(ownership->activeRxFor(station), aId);

        QMenu* menu = menuNamed(window, QStringLiteral("Tools"));
        QAction* equalizer = actionNamed(menu, QStringLiteral("RX Equalizer…"));
        QAction* inspector = actionNamed(menu, QStringLiteral("Audio Chain…"));
        auto* tools = model->findChild<AudioTools*>();
        QVERIFY(equalizer && inspector && tools);
        equalizer->trigger();
        inspector->trigger();
        const auto editor = [&window](int id) {
            return window.findChild<TxEqDialog*>(QStringLiteral("RxEqDialog%1").arg(id));
        };
        TxEqDialog* eq = editor(aId);
        QVERIFY(eq && !editor(bId));
        auto* enable = eq->findChild<QCheckBox*>("TxEqEnableChk");
        auto* bypass = eq->findChild<QCheckBox*>("RxEqBypass");
        auto* spectrum = eq->findChild<QCheckBox*>("EqShowSpectrum");
        QVERIFY(enable && bypass && spectrum);
        QVERIFY(enable->isEnabled());
        auto& store = AppSettings::instance();
        const QString shared = AudioTools::profileKey(-1);
        const QString bypassKey = AudioTools::profileKey(aId) + QStringLiteral("/Bypass");
        const QVariant before = store.value(shared);
        enable->click();
        QVERIFY(store.value(shared) != before);
        eq->modeSelector()->button(1)->click();
        spectrum->click();
        const auto frame = [tools](int id, float level) {
            emit tools->audioFrame(id, QVector<float>(512, level), 48000,
                                   {level, -20.0, -21.0, -22.0, -23.0});
        };
        frame(bId, -37.0f);
        QCOMPARE(eq->parametricWidget()->spectrumPeakDb(), -400.0);
        frame(aId, -15.0f);
        QCOMPARE(eq->parametricWidget()->spectrumPeakDb(), -15.0);
        QLabel* peak = nullptr;
        for (auto* label : window.findChildren<QLabel*>()) {
            if (label->text() == QStringLiteral("-15.0 dBFS")) { peak = label; break; }
        }
        QVERIFY(peak);

        // The RX tab can select a listened slice. It gets a read-only
        // editor while the already open editor for A remains usable.
        QVERIFY(model->setActiveRxFor(station, bId));
        equalizer->trigger();
        QVERIFY(editor(bId));
        auto* other = editor(bId)->findChild<QCheckBox*>("RxEqOverride");
        QVERIFY(other && !other->isEnabled());
        QVERIFY(enable->isEnabled());

        // The host's local SliceModel has no remote listener flag. Even a
        // late frame or a pending edit must check the window's control.
        const QVariant saved = store.value(shared);
        const QVariant bypassed = store.value(bypassKey);
        ownership->setOwner(aId, phone);
        QVERIFY(!model->sliceById(aId)->isReadOnlyListener());
        QVERIFY(!enable->isEnabled() && !bypass->isEnabled() && !spectrum->isEnabled());
        QVERIFY(!eq->settingsReasonLabel()->text().isEmpty());
        QCOMPARE(peak->text(), QStringLiteral("Slice control required"));
        QCOMPARE(eq->parametricWidget()->spectrumPeakDb(), -400.0);
        enable->setChecked(!enable->isChecked());
        bypass->setChecked(!bypass->isChecked());
        spectrum->setChecked(true);
        frame(aId, -3.0f);
        QCOMPARE(store.value(shared), saved);
        QCOMPARE(store.value(bypassKey), bypassed);
        QCOMPARE(peak->text(), QStringLiteral("Slice control required"));
        QCOMPARE(eq->parametricWidget()->spectrumPeakDb(), -400.0);

        ownership->setOwner(aId, station);
        QVERIFY(enable->isEnabled() && bypass->isEnabled());
        bypass->click();
        QCOMPARE(store.value(bypassKey).toString(), QStringLiteral("True"));
        frame(aId, -9.0f);
        QCOMPARE(peak->text(), QStringLiteral("-9.0 dBFS"));

        // Removal is deferred, but the same numeric ID is already free.
        // Use the old editor before the deferred deletes are delivered.
        const QPointer<TxEqDialog> oldEditor(eq);
        model->removeSlice(aId);
        QCOMPARE(model->addSlice(QStringLiteral("pan-0")), aId);
        ownership->setOwner(aId, station);
        QVERIFY(model->setActiveRxFor(station, aId));
        const QVariant replacement = store.value(bypassKey);
        if (oldEditor) { bypass->setChecked(!bypass->isChecked()); }
        QCOMPARE(store.value(bypassKey), replacement);
        equalizer->trigger();
        QVERIFY(editor(aId) && editor(aId) != oldEditor.data());
    }

    // Slice control plan Task 14a: a slice the hosting window listens to
    // keeps its flag, says who controls it, never writes the slice, and its
    // Stop listening leaves the slice.
    void hostListensToAnotherDevicesSlice()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        SliceModel* b = model->sliceById(bId);
        QVERIFY(b);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        DeviceSessionRegistry::Entry phone;
        phone.deviceId = QByteArrayLiteral("phone-device-id-for-listening-01");
        phone.kind = DeviceSessionRegistry::Kind::Paired;
        phone.name = QStringLiteral("Living room iPhone");
        phone.shortName = QStringLiteral("iPhone");
        phone.deviceKind = QStringLiteral("phone");
        QCOMPARE(server->deviceSessions()->admit(phone, &phoneSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        auto* spectrum = window.findChild<PanadapterStack*>()->panadapter(
            QStringLiteral("pan-0"))->spectrumWidget();
        QVERIFY(spectrum);
        SliceOwnership* ownership = model->sliceOwnership();
        ownership->setOwner(bId, phone.deviceId);
        VfoWidget* flagA = flagFor(window, aId);
        VfoWidget* flagB = flagFor(window, bId);
        QVERIFY(flagA && flagB);
        // The phone took the slice; this window, its former controller,
        // stays a listener.
        QVERIFY(ownership->isListening(SliceOwnership::stationDevice(), bId));
        QVERIFY(flagB->stationPresentationAllowed());
        QVERIFY(flagB->isListening());
        QVERIFY(flagB->accessLineText().startsWith(QStringLiteral("Listening")));
        QVERIFY(flagB->accessLineText().contains(QStringLiteral("iPhone")));
        QCOMPARE(flagA->sliceAccess().state, VfoWidget::SliceAccess::State::Controlled);
        QCOMPARE(flagA->accessLineText(), QStringLiteral("You control"));
        QVERIFY(spectrum->foreignSliceMarkers().isEmpty());
        QCOMPARE(spectrum->sliceMarkerGeometry().size(), 2);

        // The listener never writes the slice.
        const double before = b->frequency();
        QSignalSpy freq(b, &SliceModel::frequencyChanged);
        QSignalSpy af(b, &SliceModel::afGainChanged);
        QSignalSpy mute(b, &SliceModel::mutedChanged);
        const QPointF at(flagB->width() / 2.0, flagB->height() / 2.0);
        QWheelEvent wheel(at, flagB->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(flagB, &wheel);
        QCOMPARE(freq.count(), 0);
        QCOMPARE(af.count(), 0);
        QCOMPARE(mute.count(), 0);
        QCOMPARE(b->frequency(), before);

        // The phone keys on B, then moves transmit to its other slice C.
        // Only the TX slice changed, and C is on the air, so C's listened
        // flag turns red and B's clears; this window's own A stays clear.
        const int cId = model->addSlice(QStringLiteral("pan-0"));
        ownership->setOwner(cId, phone.deviceId);
        VfoWidget* flagC = flagFor(window, cId);
        QVERIFY(flagC);
        QVERIFY(flagC->isListening());
        TxSliceArbiter* arbiter = model->txSliceArbiter();
        QVERIFY(arbiter);
        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(server->transmitHolder()->askKey(key).verdict, KeyingVerdict::Admit);
        server->transmitHolder()->setKeyed(true);
        if (arbiter->txBoundSliceId() != bId) {
            QVERIFY(arbiter->requestHandoff(bId, phone.deviceId));
        }
        QCOMPARE(arbiter->txBoundSliceId(), bId);
        QVERIFY(server->sliceOnAir(bId));
        QVERIFY(flagB->txSliceShown());
        QVERIFY(!flagC->txSliceShown());
        QVERIFY(arbiter->requestHandoff(cId, phone.deviceId));
        QCOMPARE(arbiter->txBoundSliceId(), cId);
        QVERIFY(server->sliceOnAir(cId));
        QVERIFY(flagC->txSliceShown());
        QVERIFY(!flagB->txSliceShown());
        QVERIFY(!flagA->txSliceShown());
        server->transmitHolder()->release(phone.deviceId, QStringLiteral("test release"));
        QVERIFY(!server->sliceOnAir(cId));
        QVERIFY(!flagC->txSliceShown());
        model->removeSlice(cId);

        // Stop listening from the flag: the Core answers, nothing is left
        // waiting, and the slice is the phone's marker again.
        emit flagB->stopListeningRequested(bId);
        QVERIFY(!ownership->isListening(SliceOwnership::stationDevice(), bId));
        QVERIFY(!flagB->sliceAccessPending());
        QVERIFY(!flagB->stationPresentationAllowed());
        QCOMPARE(spectrum->foreignSliceMarkers().size(), 1);

        // Listening again brings the read-only flag back.
        QVERIFY(ownership->join(SliceOwnership::stationDevice(), bId));
        QVERIFY(flagB->stationPresentationAllowed());
        QVERIFY(flagB->isListening());
        QVERIFY(spectrum->foreignSliceMarkers().isEmpty());
        controller.stop();
    }

    // Slice control plan Task 15 (rulings U5, U6, U7): the RX applet has a
    // tab for the slice this window listens to, saying who controls it;
    // selecting it moves this window's RX (the applet, the bottom bar and
    // the flag focus) and never the active slice, the TX slice or the
    // holder; the applet holds its shared controls with the controller
    // named; Stop listening from the applet leaves the slice.
    void hostRxAppletFollowsAListenedTab()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        SliceModel* a = model->sliceById(aId);
        SliceModel* b = model->sliceById(bId);
        QVERIFY(a && b);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        DeviceSessionRegistry::Entry phone;
        phone.deviceId = QByteArrayLiteral("phone-device-id-for-rx-applet-01");
        phone.kind = DeviceSessionRegistry::Kind::Paired;
        phone.name = QStringLiteral("Living room iPhone");
        phone.shortName = QStringLiteral("iPhone");
        phone.deviceKind = QStringLiteral("phone");
        QCOMPARE(server->deviceSessions()->admit(phone, &phoneSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        ownership->setOwner(bId, phone.deviceId);
        QVERIFY(ownership->isListening(station, bId));

        RxApplet* applet = window.findChild<RxApplet*>();
        QVERIFY(applet);
        QToolButton* tabA = sliceTabFor(*applet, QLatin1Char('A'));
        QToolButton* tabB = sliceTabFor(*applet, QLatin1Char('B'));
        QVERIFY(tabA && tabB);
        QVERIFY(tabB->isEnabled());
        QVERIFY(tabB->toolTip().contains(QStringLiteral("Listening")));
        QVERIFY(tabB->toolTip().contains(QStringLiteral("iPhone")));
        QCOMPARE(applet->slice(), a);
        QVERIFY(!applet->isListening());

        const int activeBefore = ownership->activeFor(station);
        QCOMPARE(activeBefore, aId);
        TxSliceArbiter* arbiter = model->txSliceArbiter();
        QVERIFY(arbiter);
        const int txBefore = arbiter->txBoundSliceId();
        const TransmitHolder::State holderBefore = server->transmitHolder()->state();
        QSignalSpy freq(b, &SliceModel::frequencyChanged);
        QSignalSpy mode(b, &SliceModel::dspModeChanged);
        QSignalSpy af(b, &SliceModel::afGainChanged);
        QSignalSpy mute(b, &SliceModel::mutedChanged);

        tabB->click();
        QCOMPARE(ownership->activeRxFor(station), bId);
        QCOMPARE(ownership->activeFor(station), activeBefore);
        QCOMPARE(arbiter->txBoundSliceId(), txBefore);
        QCOMPARE(server->transmitHolder()->state(), holderBefore);
        QCOMPARE(applet->slice(), b);
        QVERIFY(applet->isListening());
        QVERIFY(applet->sliceAccess().heldReason.contains(QStringLiteral("iPhone")));
        RxDashboard* dashboard = window.findChild<RxDashboard*>();
        QVERIFY(dashboard);
        QCOMPARE(dashboard->slice(), b);
        PanadapterApplet* pan = window.findChild<PanadapterStack*>()->panadapter(
            QStringLiteral("pan-0"));
        QVERIFY(pan);
        QCOMPARE(pan->activeSliceIndex(), bId);
        QCOMPARE(freq.count(), 0);
        QCOMPARE(mode.count(), 0);
        QCOMPARE(af.count(), 0);
        QCOMPARE(mute.count(), 0);

        // Back to the slice this window controls.
        tabA->click();
        QCOMPARE(ownership->activeRxFor(station), aId);
        QCOMPARE(applet->slice(), a);
        QVERIFY(!applet->isListening());
        QCOMPARE(dashboard->slice(), a);

        // Stop listening from the applet: the Core answers, nothing is left
        // waiting, and the applet keeps the slice this window controls.
        tabB->click();
        QCOMPARE(applet->slice(), b);
        emit applet->stopListeningRequested(bId);
        QVERIFY(!ownership->isListening(station, bId));
        QCOMPARE(applet->slice(), a);
        QVERIFY(!applet->isListening());
        QCOMPARE(dashboard->slice(), a);
        controller.stop();
    }

    // Slice control plan Task 15 fix round 1: a container set to a slice
    // this window listens to refuses Mute (and the other slice buttons)
    // with the RX applet's reason, naming the device that controls it.
    // Fix wave I1: a container VFO display's TX box asks as the flags' TX
    // buttons do (requestTransmitSlice). While another device holds
    // transmit it is refused with the reason and transmit stays where it
    // is; once this computer holds it, transmit moves. Nothing keys, and
    // TransmitModel's MOX and TUNE never change.
    void hostVfoDisplayTxAsksTheTransmitHolder()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        QVERIFY(model->sliceById(aId) && model->sliceById(bId));
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        TransmitHolder* holder = server->transmitHolder();
        QObject phoneSession;
        DeviceSessionRegistry::Entry phone;
        phone.deviceId = QByteArrayLiteral("phone-device-id-for-vfo-display-tx");
        phone.kind = DeviceSessionRegistry::Kind::Paired;
        phone.name = QStringLiteral("Living room iPhone");
        phone.shortName = QStringLiteral("iPhone");
        phone.deviceKind = QStringLiteral("phone");
        QCOMPARE(server->deviceSessions()->admit(phone, &phoneSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        auto* manager = window.findChild<ContainerManager*>();
        QVERIFY(manager);
        ContainerWidget* container = manager->createContainer(aId + 1, DockMode::Floating);
        auto* meter = new MeterWidget();
        container->setContent(meter);
        auto* vfo = new VfoDisplayItem();
        vfo->setRect(0, 0, 1, 1);
        meter->addItem(vfo);
        const auto destroy = qScopeGuard([manager, container] {
            manager->destroyContainer(container->id());
        });
        QVERIFY(vfo->property("vfoRequestsWired").toBool());

        const int boundBefore = model->txSliceArbiter()->txBoundSliceId();
        const int target = boundBefore == aId ? bId : aId;
        TransmitModel& tx = model->transmitModel();
        QSignalSpy selected(model, &RadioModel::txSliceSelected);
        QSignalSpy mox(&tx, &TransmitModel::moxChanged);
        QSignalSpy tune(&tx, &TransmitModel::tuneChanged);

        // The phone holds transmit: refused, with the reason, nothing moves.
        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        const QString refusal = TxRefusals::notHolder().text;
        QVERIFY(!refusal.isEmpty());
        const int before = toastsSaying(window, refusal);
        emit vfo->txRequested(target);
        QCOMPARE(toastsSaying(window, refusal), before + 1);
        QCOMPARE(selected.count(), 0);
        QCOMPARE(model->txSliceArbiter()->txBoundSliceId(), boundBefore);
        QVERIFY(holder->isHeldBy(phone.deviceId));
        holder->release(phone.deviceId, QStringLiteral("test release"));

        // This computer holds transmit: the request moves it, keying nothing.
        TransmitHolder::KeyRequest own;
        own.deviceId = SliceOwnership::stationDevice();
        QCOMPARE(holder->askKey(own).verdict, KeyingVerdict::Admit);
        emit vfo->txRequested(target);
        QTRY_COMPARE(model->txSliceArbiter()->txBoundSliceId(), target);
        QCOMPARE(mox.count(), 0);
        QCOMPARE(tune.count(), 0);
        QVERIFY(!model->mox());
        QVERIFY(!model->isTune());
        controller.stop();
    }

    void hostContainerOnAListenedSliceRefusesMute()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        SliceModel* a = model->sliceById(aId);
        SliceModel* b = model->sliceById(bId);
        QVERIFY(a && b);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        DeviceSessionRegistry::Entry phone;
        phone.deviceId = QByteArrayLiteral("phone-device-id-for-rx-applet-01");
        phone.kind = DeviceSessionRegistry::Kind::Paired;
        phone.name = QStringLiteral("Living room iPhone");
        phone.shortName = QStringLiteral("iPhone");
        phone.deviceKind = QStringLiteral("phone");
        QCOMPARE(server->deviceSessions()->admit(phone, &phoneSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        auto* manager = window.findChild<ContainerManager*>();
        QVERIFY(manager);
        ContainerWidget* container =
            manager->createContainer(bId + 1, DockMode::Floating);  // slice B
        auto* meter = new MeterWidget();
        container->setContent(meter);
        auto* buttons = new OtherButtonItem();
        meter->addItem(buttons);
        container->wireInteractiveItem(buttons);
        const auto destroy = qScopeGuard([manager, container] {
            manager->destroyContainer(container->id());
        });

        // The button follows the change of control with no other refresh.
        using Id = OtherButtonItem::ButtonId;
        QVERIFY(buttons->isButtonAvailable(Id::Mute));
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        ownership->setOwner(bId, phone.deviceId);
        QVERIFY(ownership->isListening(station, bId));
        const bool mutedBefore = b->muted();
        QSignalSpy muted(b, &SliceModel::mutedChanged);
        QVERIFY(!buttons->isButtonAvailable(Id::Mute));
        const QString reason = buttons->buttonUnavailableReason(buttons->indexOf(Id::Mute));
        QCOMPARE(reason, QStringLiteral("Living room iPhone controls this slice"));
        emit container->otherButtonClicked(int(Id::Mute));
        QCOMPARE(b->muted(), mutedBefore);
        QCOMPARE(muted.count(), 0);

        ownership->setOwner(bId, station);
        QVERIFY(buttons->isButtonAvailable(Id::Mute));
        controller.stop();
    }

    // Slice control plan Task 15 fix round 1: without the hosting slice
    // requests (the fallback path), a tab click still reaches a listened
    // slice as this window's RX without moving its active slice, and
    // reaches the slice it controls.
    void hostTabFallbackReachesAListenedSlice()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        SliceModel* a = model->sliceById(aId);
        SliceModel* b = model->sliceById(bId);
        QVERIFY(a && b);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        DeviceSessionRegistry::Entry phone;
        phone.deviceId = QByteArrayLiteral("phone-device-id-for-rx-applet-01");
        phone.kind = DeviceSessionRegistry::Kind::Paired;
        phone.name = QStringLiteral("Living room iPhone");
        phone.shortName = QStringLiteral("iPhone");
        phone.deviceKind = QStringLiteral("phone");
        QCOMPARE(server->deviceSessions()->admit(phone, &phoneSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        ownership->setOwner(bId, phone.deviceId);
        QVERIFY(ownership->isListening(station, bId));

        window.dropHostingSliceActionsForTest();
        RxApplet* applet = window.findChild<RxApplet*>();
        QVERIFY(applet);
        QToolButton* tabA = sliceTabFor(*applet, QLatin1Char('A'));
        QToolButton* tabB = sliceTabFor(*applet, QLatin1Char('B'));
        QVERIFY(tabA && tabB);
        const int activeBefore = ownership->activeFor(station);
        QCOMPARE(activeBefore, aId);

        tabB->click();
        QCOMPARE(ownership->activeRxFor(station), bId);
        QCOMPARE(ownership->activeFor(station), activeBefore);
        QCOMPARE(applet->slice(), b);
        QVERIFY(applet->isListening());

        tabA->click();
        QCOMPARE(ownership->activeRxFor(station), aId);
        QCOMPARE(ownership->activeFor(station), aId);
        QCOMPARE(applet->slice(), a);
        QVERIFY(!applet->isListening());
        controller.stop();
    }

    void appletAndContainerAskWithoutOptimisticKey()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        QVERIFY(model->addSlice(QStringLiteral("pan-0")) >= 0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        TxApplet* tx = window.findChild<TxApplet*>();
        QVERIFY(tx && tx->moxButton() && tx->tuneButton());
        TransmitHolder* holder = controller.server()->transmitHolder();
        tx->tuneButton()->click();
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        QVERIFY(!tx->tuneButton()->isChecked() || model->isTune());
        controller.requestTune(false);
        QTRY_VERIFY(!model->isTune());
        holder->release(SliceOwnership::stationDevice(), QStringLiteral("test hand-back"));
        QTRY_VERIFY(holder->state() == TransmitHolder::State::Unheld);
        QObject peerSession;
        DeviceSessionRegistry::Entry peer;
        peer.deviceId = QByteArrayLiteral("token:phone");
        peer.kind = DeviceSessionRegistry::Kind::Token;
        peer.name = QStringLiteral("Phone");
        peer.shortName = QStringLiteral("Phone");
        peer.deviceKind = QStringLiteral("phone");
        StationServer* server = controller.server();
        QCOMPARE(server->deviceSessions()->admit(peer, &peerSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        TransmitHolder::KeyRequest key;
        key.deviceId = peer.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        tx->moxButton()->click();
        TakeTransmitDialog* question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QCOMPARE(question->questionLabel()->text(), QStringLiteral("Take transmit from Phone?"));
        QVERIFY(!tx->moxButton()->isChecked());
        QVERIFY(holder->isHeldBy(peer.deviceId));
        QPointer<TakeTransmitDialog> cancelled(question);
        question->cancelButton()->click();
        QTRY_VERIFY(cancelled.isNull());
        QVERIFY(!model->mox());

        holder->setKeyed(true);
        tx->moxButton()->click();
        question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QVERIFY(question->redButton());
        QCOMPARE(question->takeButton()->text(), QStringLiteral("Unkey and take over"));
        QVERIFY(!tx->moxButton()->isChecked());
        QPointer<TakeTransmitDialog> keyedQuestion(question);
        question->cancelButton()->click();
        QTRY_VERIFY(keyedQuestion.isNull());
        holder->setKeyed(false);

        ContainerWidget* container = window.findChild<ContainerWidget*>();
        QVERIFY(container);
        QVERIFY(QMetaObject::invokeMethod(container, "otherButtonClicked", Qt::DirectConnection,
            Q_ARG(int, int(OtherButtonItem::ButtonId::Tun))));
        question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QVERIFY(!tx->tuneButton()->isChecked());
        QVERIFY(holder->isHeldBy(peer.deviceId));
        QPointer<TakeTransmitDialog> confirmed(question);
        question->takeButton()->click();
        QTRY_VERIFY(confirmed.isNull());
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        QVERIFY(!tx->tuneButton()->isChecked() || model->isTune());
        controller.requestTune(false);
        QTRY_VERIFY(!model->isTune());
        holder->release(SliceOwnership::stationDevice(), QStringLiteral("test hand-back"));
        QTRY_VERIFY(holder->state() == TransmitHolder::State::Unheld);
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        tx->moxButton()->click();
        question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QPointer<TakeTransmitDialog> pending(question);
        controller.stop();
        QVERIFY(!pending || !pending->isVisible());
        QVERIFY(!controller.enabled());
        QCOMPARE(tx->tuneButton()->isChecked(), model->isTune());
    }

    // Issue #357: the hosting window's TUNE goes back to "TUNE" on the
    // press that stops it. TUNE's end runs after the radio is back on
    // receive, and the TX applet and a container's TUN read that late
    // flag, so the button stayed red until a third press.
    void hostTuneReleasePressClearsTheButton()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int sliceId = model->addSlice(QStringLiteral("pan-0"));
        QVERIFY(sliceId >= 0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        TxApplet* tx = window.findChild<TxApplet*>();
        QVERIFY(tx && tx->tuneButton());
        auto* manager = window.findChild<ContainerManager*>();
        QVERIFY(manager);
        ContainerWidget* container = manager->createContainer(sliceId + 1, DockMode::Floating);
        auto* meter = new MeterWidget();
        container->setContent(meter);
        auto* buttons = new OtherButtonItem();
        meter->addItem(buttons);
        container->wireInteractiveItem(buttons);
        const auto destroy = qScopeGuard([manager, container] {
            manager->destroyContainer(container->id());
        });
        using Id = OtherButtonItem::ButtonId;

        tx->tuneButton()->click();
        QTRY_VERIFY(model->isTune());
        QTRY_VERIFY(tx->tuneButton()->isChecked());
        QCOMPARE(tx->tuneButton()->text(), QStringLiteral("TUNING..."));
        QTRY_VERIFY(buttons->buttonState(Id::Tun));

        // The press that stops it. TUNE's end is still to come.
        tx->tuneButton()->click();
        QVERIFY(model->isTune());
        QVERIFY(!tx->tuneButton()->isChecked());
        QCOMPARE(tx->tuneButton()->text(), QStringLiteral("TUNE"));
        QVERIFY(!buttons->buttonState(Id::Tun));

        // It stays there once TUNE's end has run.
        QTRY_VERIFY(!model->isTune());
        QVERIFY(!model->mox());
        QVERIFY(!tx->tuneButton()->isChecked());
        QCOMPARE(tx->tuneButton()->text(), QStringLiteral("TUNE"));
        QVERIFY(!buttons->buttonState(Id::Tun));
        controller.stop();
    }

    void hostPanelLostAtTuneAcceptance_data()
    {
        QTest::addColumn<bool>("manualMox");
        QTest::addColumn<bool>("waitForRx");
        QTest::addColumn<bool>("losePanel");
        QTest::newRow("existing manual MOX") << true << false << true;
        QTest::newRow("during return to RX") << false << false << true;
        QTest::newRow("during RX settle") << false << true << true;
        QTest::newRow("successful restart during RX settle") << false << true << false;
    }

    // Issue #859. Loss during the first synchronous acceptance cancels
    // only this press. Manual MOX stays up and a previous off must finish.
    void hostPanelLostAtTuneAcceptance()
    {
        QFETCH(bool, manualMox);
        QFETCH(bool, losePanel);
        QFETCH(bool, waitForRx);
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        // As in tst_hot_key_transmit's hosting fixture, the simulated board
        // supplies the microphone. This test has no PC capture device.
        model->transmitModel().setMicSourceLocked(false);
        model->transmitModel().setMicSource(MicSource::Radio);
        SliceModel* const slice = model->sliceById(model->addSlice(QStringLiteral("pan-0")));
        QVERIFY(slice);
        slice->setDspMode(DSPMode::USB);
        slice->setFrequency(14'200'000.0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        auto* panel = window.findChild<AndromedaPanel*>();
        MoxController* const mox = model->moxController();
        QVERIFY(panel && mox);
        TransmitModel& tx = model->transmitModel();
        model->setTuneOffSettleMsForTest(250);
        QSignalSpy ready(mox, &MoxController::rxReady);
        if (manualMox) {
            controller.requestMox(true);
            QTRY_VERIFY(mox->isMox() && mox->isManualKey());
        } else {
            tx.setTuneDrivePowerSource(DrivePowerSource::Fixed);
            tx.setTunePower(10);
            tx.setPower(40);
            controller.requestPanelTune();
            QTRY_VERIFY(tx.isTune() && mox->isMox());
            QVERIFY(!tx.powerSliderLimitEnabled());
            controller.releasePanelTune();
            if (waitForRx) {
                QTRY_VERIFY(!ready.isEmpty());
            } else {
                QVERIFY(ready.isEmpty());
            }
            QVERIFY(model->isTune() && !tx.isTune());
        }
        const KeyerIdentity owner = mox->currentKeyer();
        if (manualMox) { QVERIFY(owner.isStation()); }
        QSignalSpy transitions(mox, &MoxController::moxChanging);
        QSignalSpy tunes(&model->transmitModel(), &TransmitModel::tuneChanged);
        bool lost = false;
        const auto acceptance = connect(mox, &MoxController::requestAccepted, panel,
            [&](const KeyerIdentity& requester, quint64, bool on) {
                if (losePanel && on && requester.requestTag && !lost) {
                    lost = true;
                    panel->panelLost();
                }
            });
        if (manualMox) {
            panel->control(2, 48, 1);
            panel->control(2, 48, 0);
        } else {
            controller.requestPanelTune();
        }
        disconnect(acceptance);
        if (!losePanel) {
            QTRY_VERIFY(tx.isTune() && mox->isMox());
            // Allow the original off timer to expire while the new cycle
            // owns the simulated station. It must leave that cycle alone.
            QTest::qWait(350);
            QVERIFY(tx.isTune() && model->isTune() && mox->isMox());
            controller.releasePanelTune();
            QTRY_VERIFY(!model->isTune());
            QVERIFY(!mox->isMox() && !mox->isManualKey());
            QVERIFY(tx.powerSliderLimitEnabled());
            QCOMPARE(tx.power(), 40);
            return;
        }
        QVERIFY(lost);
        QCOMPARE(tunes.count(), 0);
        if (!manualMox) {
            QTRY_VERIFY_WITH_TIMEOUT(!model->isTune(), 1500);
            QVERIFY(!mox->isMox() && !mox->isManualKey());
            QVERIFY(!tx.isTune());
            QVERIFY(tx.powerSliderLimitEnabled());
            QCOMPARE(tx.power(), 40);
            return;
        }
        QVERIFY(!model->isTune());
        QCOMPARE(transitions.count(), 0);
        QVERIFY(mox->isMox() && mox->isManualKey());
        QVERIFY(mox->currentKeyer() == owner);
        QCOMPARE(mox->currentKeyer().requestTag, owner.requestTag);
        controller.requestMox(false);
        QTRY_VERIFY(!mox->isMox());
    }

    void hostPanelTuneConsent_data()
    {
        QTest::addColumn<QString>("action");
        for (const char* action : {"secondPress", "lostAfter", "lostBefore", "disconnected",
                                   "lostDuringTake", "lostDuringStart", "rejected", "superseded",
                                   "otherTune"}) {
            QTest::newRow(action) << QString::fromLatin1(action);
        }
    }

    // Issue #859. The simulated panel's TUNE returns before consent. Only
    // that intent may be cancelled, including from a synchronous callback.
    void hostPanelTuneConsent()
    {
        QFETCH(QString, action);
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        bool lost = false;
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        QVERIFY(model->addSlice(QStringLiteral("pan-0")) >= 0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        auto* panel = window.findChild<AndromedaPanel*>();
        auto* tx = window.findChild<TxApplet*>();
        QVERIFY(panel && tx && tx->tuneButton());
        const auto pressTune = [panel] {
            panel->control(2, 48, 1);
            panel->control(2, 48, 0);
        };
        QObject session;
        const auto phone = admitPhone(*controller.server(), session,
                                      QByteArrayLiteral("phone-device-id-for-panel-tune-1"));
        QVERIFY(!phone.deviceId.isEmpty());
        TransmitHolder* holder = controller.server()->transmitHolder();
        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        auto& transmit = model->transmitModel();
        QSignalSpy changes(&transmit, &TransmitModel::tuneChanged);
        QSignalSpy keys(model->moxController(), &MoxController::txAboutToBegin);
        pressTune();
        QPointer<TakeTransmitDialog> question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question && question->isVisible());
        QVERIFY(holder->isHeldBy(phone.deviceId));
        QCOMPARE(changes.count(), 0);

        if (action == "lostBefore" || action == "disconnected") {
            if (action == "lostBefore") {
                panel->panelLost();
            } else {
                model->setConnectionStateForTest(ConnectionState::Disconnected);
            }
            QVERIFY(!question || !question->isVisible());
            if (question) { question->accept(); } // a stale answer cannot take
            QTRY_VERIFY(!question);
            QCOMPARE(changes.count(), 0);
            QVERIFY(holder->isHeldBy(phone.deviceId));
            return;
        }

        if (action == "rejected" || action == "superseded") {
            if (action == "rejected") { question->cancelButton()->click(); }
            tx->tuneButton()->click();
            QTRY_VERIFY(!question);
            question = window.findChild<TakeTransmitDialog*>();
            QVERIFY(question && question->isVisible());
            panel->panelLost();
            QVERIFY(question && question->isVisible());
        }
        if (action == "lostDuringTake") {
            connect(holder, &TransmitHolder::changed, panel, [&] {
                if (!lost && holder->isHeldBy(SliceOwnership::stationDevice())) {
                    lost = true;
                    panel->panelLost();
                }
            });
        } else if (action == "lostDuringStart") {
            connect(&transmit, &TransmitModel::tuneChanged, panel, [&](bool on) {
                if (on && !lost) {
                    lost = true;
                    panel->panelLost();
                }
            });
        }
        question->takeButton()->click();
        QTRY_VERIFY(!question);
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        if (action == "lostDuringTake" || action == "lostDuringStart") {
            QVERIFY(lost);
            QCOMPARE(keys.count(), 0);
            if (action == "lostDuringTake") { QCOMPARE(changes.count(), 0); }
        } else {
            QTRY_VERIFY(transmit.isTune());
            if (action == "otherTune") {
                // A later start can replace the cycle without an intervening off.
                controller.requestTune(true);
            }
            if (action == "secondPress") {
                pressTune();
            } else {
                panel->panelLost();
            }
            if (action == "rejected" || action == "superseded" || action == "otherTune") {
                QVERIFY(transmit.isTune());
                pressTune();
                QVERIFY(transmit.isTune());
                tx->tuneButton()->click();
            }
        }
        QTRY_VERIFY(!model->isTune());
        QVERIFY(!model->mox());
    }

    // Fix wave (hosting 2-TONE parity): while another device holds
    // transmit, the hosting window's 2-TONE asks to take it, as its MOX and
    // TUNE do, from the TX applet and from a container. Nothing keys until
    // the question is answered.
    void hostTwoToneAsksTheTakeQuestion()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        QVERIFY(model->addSlice(QStringLiteral("pan-0")) >= 0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        TxApplet* tx = window.findChild<TxApplet*>();
        QVERIFY(tx && tx->twoToneButton());
        TwoToneController* twoTone = model->twoToneController();
        QVERIFY(twoTone);
        // Fix round 2 (minor 2): a recording TX channel, so the start is
        // seen (twoToneActiveChanged and the generator's run), not read
        // from a log line. No radio is connected; nothing leaves the test.
        ToneRecordingTxChannel tone;
        twoTone->setTxChannel(&tone);
        twoTone->setSliceModel(model->activeSlice());
        twoTone->setSettleDelaysMs(0, 0);
        twoTone->setPowerOn(true);
        QSignalSpy activeChanged(twoTone, &TwoToneController::twoToneActiveChanged);
        TransmitHolder* holder = controller.server()->transmitHolder();
        QObject peerSession;
        DeviceSessionRegistry::Entry peer;
        peer.deviceId = QByteArrayLiteral("token:phone");
        peer.kind = DeviceSessionRegistry::Kind::Token;
        peer.name = QStringLiteral("Phone");
        peer.shortName = QStringLiteral("Phone");
        peer.deviceKind = QStringLiteral("phone");
        QCOMPARE(controller.server()->deviceSessions()->admit(peer, &peerSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        TransmitHolder::KeyRequest key;
        key.deviceId = peer.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);

        // The TX applet's 2-TONE asks.
        tx->twoToneButton()->click();
        TakeTransmitDialog* question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QCOMPARE(question->questionLabel()->text(), QStringLiteral("Take transmit from Phone?"));
        QCOMPARE(question->detailLabel()->text(),
                 QStringLiteral("The other device holds transmit. Take it to start the "
                                "2-tone test."));
        QVERIFY(!tx->twoToneButton()->isChecked());
        QVERIFY(!twoTone->isActive());
        QVERIFY(holder->isHeldBy(peer.deviceId));
        QPointer<TakeTransmitDialog> cancelled(question);
        question->cancelButton()->click();
        QTRY_VERIFY(cancelled.isNull());
        QVERIFY(!twoTone->isActive());
        QVERIFY(holder->isHeldBy(peer.deviceId));
        QVERIFY(!tx->twoToneButton()->isChecked());

        // The container's 2TONE asks the same question; taking it moves
        // transmit to this computer.
        ContainerWidget* container = window.findChild<ContainerWidget*>();
        QVERIFY(container);
        QVERIFY(QMetaObject::invokeMethod(container, "otherButtonClicked", Qt::DirectConnection,
            Q_ARG(int, int(OtherButtonItem::ButtonId::TwoTon))));
        question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QVERIFY(!twoTone->isActive());
        QVERIFY(holder->isHeldBy(peer.deviceId));
        QPointer<TakeTransmitDialog> taken(question);
        // Nothing started while the question was open or cancelled.
        QVERIFY(activeChanged.isEmpty());
        QVERIFY(!tone.runs.contains(true));
        // With transmit taken, the test is started for this computer.
        question->takeButton()->click();
        QTRY_VERIFY(taken.isNull());
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        QTRY_VERIFY(twoTone->isActive());
        QCOMPARE(activeChanged.size(), 1);
        QCOMPARE(activeChanged.first().first().toBool(), true);
        QVERIFY(tone.runs.contains(true));
        model->setTwoTone(false);
        QTRY_VERIFY(!twoTone->isActive());
        QCOMPARE(tone.runs.last(), false);
        twoTone->setTxChannel(nullptr);
        controller.stop();
    }

    // Station VOX (whole-branch review, TX path): while another device holds
    // transmit, the hosting window's VOX is disabled naming the holder, as a
    // remote window's is; VOX armed here is dropped when that device takes
    // transmit; with transmit unheld or held here, VOX is live again.
    void hostVoxFollowsTheTransmitHolder()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        QVERIFY(model->addSlice(QStringLiteral("pan-0")) >= 0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        TxApplet* tx = window.findChild<TxApplet*>();
        QVERIFY(tx && tx->voxButton());
        QPushButton* vox = tx->voxButton();
        TransmitModel& transmit = model->transmitModel();
        TransmitHolder* holder = controller.server()->transmitHolder();
        QCOMPARE(holder->state(), TransmitHolder::State::Unheld);
        QVERIFY(vox->isEnabled());

        auto* tools = model->findChild<AudioTools*>();
        QVERIFY(tools);
        QAction* guards = actionNamed(menuNamed(window, QStringLiteral("Tools")),
                                      QStringLiteral("TX Audio Guards…"));
        QVERIFY(guards);
        guards->trigger();
        QDialog* panel = nullptr;
        for (auto* dialog : window.findChildren<QDialog*>()) {
            if (dialog->windowTitle() == QStringLiteral("TX Audio Guards")) { panel = dialog; }
        }
        QVERIFY(panel);
        const auto switches = panel->findChildren<QCheckBox*>();
        QCOMPARE(switches.size(), 4);
        auto* reset = panel->findChild<QPushButton*>();
        QVERIFY(reset && reset->isEnabled());
        for (auto* box : switches) { QVERIFY(box->isEnabled()); }

        // VOX armed here, then a phone takes transmit: VOX is dropped.
        vox->click();
        QVERIFY(transmit.voxEnabled());
        QObject peerSession;
        DeviceSessionRegistry::Entry peer;
        peer.deviceId = QByteArrayLiteral("token:phone");
        peer.kind = DeviceSessionRegistry::Kind::Token;
        peer.name = QStringLiteral("Phone");
        peer.shortName = QStringLiteral("Phone");
        peer.deviceKind = QStringLiteral("phone");
        StationServer* server = controller.server();
        QCOMPARE(server->deviceSessions()->admit(peer, &peerSession).admission,
                 DeviceSessionRegistry::Admission::Admitted);
        TransmitHolder::KeyRequest key;
        key.deviceId = peer.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        QVERIFY(holder->isHeldBy(peer.deviceId));
        QVERIFY(!transmit.voxEnabled());
        QVERIFY(!vox->isChecked());

        // While the phone holds transmit: disabled, the holder named.
        const QString reason = TxRefusals::otherDeviceHolds(QStringLiteral("Phone")).text;
        QTRY_VERIFY(!vox->isEnabled());
        QCOMPARE(vox->toolTip(), reason);
        QCOMPARE(vox->accessibleDescription(), reason);
        vox->click();
        QVERIFY(!transmit.voxEnabled());
        QVERIFY(!tools->canRequestGuardReset());
        QVERIFY(!reset->isEnabled());
        for (auto* box : switches) { QVERIFY(!box->isEnabled()); }
        QSignalSpy changes(tools, &AudioTools::guardChanged);
        tools->requestGuardReset();
        QCOMPARE(changes.count(), 0);

        // The phone lets go: VOX is live here again.
        holder->release(peer.deviceId, QStringLiteral("test hand-back"));
        QTRY_VERIFY(holder->state() == TransmitHolder::State::Unheld);
        QTRY_VERIFY(vox->isEnabled());
        QVERIFY(vox->toolTip() != reason);
        QVERIFY(tools->canRequestGuardReset());
        QVERIFY(reset->isEnabled());
        for (auto* box : switches) { QVERIFY(box->isEnabled()); }
        panel->close();
        vox->click();
        QVERIFY(transmit.voxEnabled());
        vox->click();
        QVERIFY(!transmit.voxEnabled());
        controller.stop();
    }

    // JJ, 2026-12-06: a program (the WS app over TCI) asked to transmit while
    // nobody held transmit, and nothing told him why it did not go out. The
    // refusal is one notice that stays while the program keeps asking, with
    // a Take transmit button that takes transmit here at once. Nothing keys.
    void hostProgramKeyRefusedOffersTakeTransmit()
    {
#ifndef HAVE_WEBSOCKETS
        QSKIP("TCI is not built.");
#else
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        QVERIFY(model->addSlice(QStringLiteral("pan-0")) >= 0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        TransmitHolder* holder = controller.server()->transmitHolder();
        QCOMPARE(holder->state(), TransmitHolder::State::Unheld);
        auto* tci = window.findChild<TciServer*>();
        QVERIFY(tci != nullptr);

        const QString refused = QStringLiteral(
            "A program asked to transmit, but nothing is going out because this window "
            "does not have transmit.");
        emit tci->operatorNotice(QStringLiteral("127.0.0.1:50000"),
                                 TxRefusals::programNeedsTransmit().text, true);
        QTRY_COMPARE(toastsSaying(window, refused), 1);
        // A repeat the TCI server does not toast keeps the one notice up.
        emit tci->operatorNotice(QStringLiteral("127.0.0.1:50000"),
                                 TxRefusals::programNeedsTransmit().text, false);
        QCOMPARE(toastsSaying(window, refused), 1);

        QPushButton* take = nullptr;
        for (StatusToast* toast : window.findChildren<StatusToast*>()) {
            if (toast->message() == refused) {
                take = toast->findChild<QPushButton*>(QStringLiteral("statusToastAction"));
            }
        }
        QVERIFY(take != nullptr);
        QCOMPARE(take->text(), QStringLiteral("Take transmit"));
        take->click();
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        QTRY_COMPARE(toastsSaying(window, refused), 0);
        QVERIFY(!model->mox());

        // Held here: a later refusal for another reason is not this notice.
        emit tci->operatorNotice(QStringLiteral("127.0.0.1:50000"),
                                 TxRefusals::notReady().text, true);
        QCOMPARE(toastsSaying(window, refused), 0);
        controller.stop();
#endif
    }

    // Desktop listening lane (JJ, 2026-09-30; it replaces Task 16's
    // auto-stop): listening ends only when the operator ends it. A layout
    // change that takes away the pan showing a slice this window listens to
    // (another device controls it) places the slice on a pan that remains
    // and keeps listening, with no stopListening and no notice. Nothing
    // about the slice changes: no slice is added or removed, and its
    // stream, its receiver, its tuning and its pan for the controller all
    // stay. A slice this window controls on the retired pan rehomes as
    // before.
    void layoutChangeKeepsListeningToASliceOnARemainingPan()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-1"));
        QVERIFY(applyLayout(window, QStringLiteral("2v")));
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack);
        QCOMPARE(stack->currentLayoutId(), QStringLiteral("2v"));
        QCOMPARE(model->slices().size(), 2);
        // A slice this window controls, on the pan the layout retires.
        const int cId = model->addSlice(QStringLiteral("pan-1"));
        QVERIFY(cId >= 0);
        QCOMPARE(model->slices().size(), 3);
        SliceModel* b = model->sliceById(bId);
        QVERIFY(b);
        // B sits well away from A, so the pan that remains cannot show it.
        b->setFrequency(model->sliceById(aId)->frequency() + 1'000'000.0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-layouts-0001"));
        QVERIFY(!phone.deviceId.isEmpty());
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        ownership->setOwner(bId, phone.deviceId);
        QVERIFY(ownership->isListening(station, bId));
        QVERIFY(flagFor(window, bId) && flagFor(window, bId)->isListening());
        QCOMPARE(ownership->mark(cId).owner, station);

        QHash<int, int> ddcs;
        QHash<int, int> streams;
        for (SliceModel* slice : model->slices()) {
            if (slice->sliceIndex() == cId) { continue; }
            streams.insert(slice->sliceIndex(), slice->streamIndex());
            ddcs.insert(slice->sliceIndex(), model->ddcForStream(slice->streamIndex()));
        }
        const QList<QByteArray> listenersOfB = ownership->listenersOf(bId);
        QSignalSpy bListeners(ownership, &SliceOwnership::listenersChanged);
        const int bDdc = b->ddcIndex();
        const double frequency = b->frequency();
        QSignalSpy added(model, &RadioModel::sliceAdded);
        QSignalSpy removed(model, &RadioModel::sliceRemoved);
        QSignalSpy tuned(b, &SliceModel::frequencyChanged);
        QSignalSpy moved(b, &SliceModel::panKeyChanged);

        SpectrumWidget* remaining = stack->spectrum(QStringLiteral("pan-0"));
        QVERIFY(remaining);
        const double viewCentre = remaining->centerFrequency();
        const double viewSpan = remaining->bandwidth();
        QVERIFY(applyLayout(window, QStringLiteral("1")));
        QCOMPARE(stack->currentLayoutId(), QStringLiteral("1"));
        // Still listening: no stopListening went out, and no notice.
        QVERIFY(ownership->isListening(station, bId));
        QCOMPARE(ownership->listenersOf(bId), listenersOfB);
        for (const QList<QVariant>& change : std::as_const(bListeners)) {
            QVERIFY(change.first().toInt() != bId);
        }
        QCOMPARE(ownership->mark(bId).subject(), phone.deviceId);
        QCOMPARE(toastsSaying(window, QStringLiteral(
                     "Stopped listening to Slice B: it is no longer shown in this window.")), 0);
        for (StatusToast* toast : window.findChildren<StatusToast*>()) {
            QVERIFY2(!toast->message().startsWith(QStringLiteral("Stopped listening")),
                     qPrintable(toast->message()));
        }
        QCOMPARE(added.count(), 0);
        QCOMPARE(removed.count(), 0);
        QCOMPARE(model->slices().size(), 3);
        for (SliceModel* slice : model->slices()) {
            if (slice->sliceIndex() == cId) { continue; }
            QCOMPARE(slice->streamIndex(), streams.value(slice->sliceIndex()));
            QCOMPARE(model->ddcForStream(slice->streamIndex()), ddcs.value(slice->sliceIndex()));
        }
        QCOMPARE(b->ddcIndex(), bDdc);
        QCOMPARE(b->frequency(), frequency);
        QCOMPARE(tuned.count(), 0);
        // Its pan for its controller stays; this window places it.
        QCOMPARE(moved.count(), 0);
        QCOMPARE(b->panKey(), QStringLiteral("pan-1"));
        QCOMPARE(model->sliceById(aId)->panKey(), QStringLiteral("pan-0"));
        // The controlled slice on the retired pan rehomes as before.
        QCOMPARE(model->sliceById(cId)->panKey(), QStringLiteral("pan-0"));
        // B is shown on the pan that remains, listening, as its flag.
        VfoWidget* flagB = flagFor(window, bId);
        QVERIFY(flagB);
        QVERIFY(flagB->stationPresentationAllowed());
        QVERIFY(flagB->isListening());
        QCOMPARE(flagB->parentWidget(), stack->spectrum(QStringLiteral("pan-0")));
        QCOMPARE(flagCountFor(window, bId), 1);
        QVERIFY(stack->panadapter(QStringLiteral("pan-0"))->associatedSlices().contains(bId));
        // The operator's view of the pan that remains stays where it was.
        QCOMPARE(stack->spectrum(QStringLiteral("pan-0")), remaining);
        QCOMPARE(remaining->centerFrequency(), viewCentre);
        QCOMPARE(remaining->bandwidth(), viewSpan);
        // The operator's own slices stay in view.
        for (const int own : {aId, cId}) {
            const double hz = model->sliceById(own)->frequency();
            QVERIFY(hz >= viewCentre - viewSpan / 2.0 && hz <= viewCentre + viewSpan / 2.0);
            VfoWidget* ownFlag = nullptr;
            for (VfoWidget* flag : remaining->findChildren<VfoWidget*>()) {
                if (flag->sliceIndex() == own) { ownFlag = flag; }
            }
            QVERIFY2(ownFlag, qPrintable(QString::number(own)));
            QVERIFY2(!ownFlag->isHidden(), qPrintable(QString::number(own)));
        }
        // B is off that pan's span: its flag hides and the pan's edge
        // marker points at it, in B's colour, on the right.
        QVERIFY(b->frequency() > remaining->centerFrequency() + remaining->bandwidth() / 2.0);
        QVERIFY(flagB->isHidden());
        const auto edgeMarkerPixels = [remaining, bId](bool rightSide) {
            QImage image(800, 400, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::black);
            {
                QPainter painter(&image);
                remaining->drawOffScreenIndicatorForTest(painter, QRect(0, 0, 800, 180),
                                                         QRect(0, 200, 800, 180));
            }
            const QRgb bColour = VfoWidget::sliceColor(bId).rgb();
            int pixels = 0;
            for (int y = 0; y < 180; ++y) {
                for (int x = rightSide ? 400 : 0; x < (rightSide ? 800 : 400); ++x) {
                    if (image.pixel(x, y) == bColour) { ++pixels; }
                }
            }
            return pixels;
        };
        QVERIFY2(edgeMarkerPixels(true) > 0, "no edge marker in slice B's colour on the right edge");
        QCOMPARE(edgeMarkerPixels(false), 0);
        // Still listening while it is off the span.
        QVERIFY(ownership->isListening(station, bId));
        // Panned to B, it is in span and shows as its flag, with no marker.
        remaining->setFrequencyRange(b->frequency(), viewSpan);
        QVERIFY(!flagB->isHidden());
        QCOMPARE(edgeMarkerPixels(true), 0);
        QCOMPARE(edgeMarkerPixels(false), 0);
        remaining->setFrequencyRange(viewCentre, viewSpan);
        // Its row still offers Stop listening.
        const QList<SliceChooser::Row> rows =
            SliceChooser::rowsForHostingDesktop(*model, *server);
        const auto rowB = std::find_if(rows.cbegin(), rows.cend(),
                                       [bId](const SliceChooser::Row& r) { return r.sliceId == bId; });
        QVERIFY(rowB != rows.cend());
        QVERIFY(rowB->listeningHere);
        QCOMPARE(rowB->controller, SliceChooser::Controller::OtherDevice);
        SliceChooser chooser;
        chooser.setInventory(rows);
        chooser.selectSlice(bId);
        bool stopOffered = false;
        for (QPushButton* action :
             chooser.findChildren<QPushButton*>(QStringLiteral("sliceChooserAction"))) {
            if (action->text() == QStringLiteral("Stop listening") && action->isEnabled()) {
                stopOffered = true;
            }
        }
        QVERIFY(stopOffered);
        controller.stop();
    }

    void aPlacedListenedSliceTunedByItsControllerKeepsItsShiftAndThePansView()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        PlacedListen f;
        prepareListenedSlice(f, true);
        if (QTest::currentTestFailed()) { return; }
        placeListenedSlice(f);
        if (QTest::currentTestFailed()) { return; }
        SliceModel* b = f.model->sliceById(f.bId);
        FFTRouter* router = f.model->fftRouter();
        QVERIFY(router);
        // Its controller tunes it inside its DDC, then well away.
        for (const double step : {5'000.0, 30'000.0, 400'000.0}) {
            b->setFrequency(b->frequency() + step);
            QCOMPARE(b->shiftOffsetHz(), ownStreamShift(f.model, b));
            QCOMPARE(f.remaining->centerFrequency(), f.viewCentre);
            QCOMPARE(f.remaining->bandwidth(), f.viewSpan);
            QVERIFY(!router->pansForReceiver(b->streamIndex()).contains(QStringLiteral("pan-0")));
            QVERIFY(flagOn(f.remaining, f.bId));
            QVERIFY(flagOn(f.remaining, f.bId)->isHidden());
            QVERIFY(edgeMarkerPixels(f.remaining, f.bId, true) > 0);
        }
        // A and C keep their own shifts from their stream.
        for (const int own : {f.aId, f.cId}) {
            SliceModel* slice = f.model->sliceById(own);
            QCOMPARE(slice->shiftOffsetHz(), ownStreamShift(f.model, slice));
        }
    }

    void aPlacedListenedSlicesEdgeMarkerStaysWhileTheOperatorTunes()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        PlacedListen f;
        prepareListenedSlice(f, true);
        if (QTest::currentTestFailed()) { return; }
        placeListenedSlice(f);
        if (QTest::currentTestFailed()) { return; }
        SliceModel* b = f.model->sliceById(f.bId);
        const double bShift = b->shiftOffsetHz();
        for (const int own : {f.aId, f.cId, f.aId}) {
            SliceModel* slice = f.model->sliceById(own);
            slice->setFrequency(slice->frequency() + 2'000.0);
            QVERIFY(flagOn(f.remaining, f.bId)->isHidden());
            QVERIFY2(edgeMarkerPixels(f.remaining, f.bId, true) > 0,
                     qPrintable(QStringLiteral("B's edge marker went after slice %1 tuned")
                                    .arg(own)));
            QCOMPARE(edgeMarkerPixels(f.remaining, f.bId, false), 0);
            QCOMPARE(b->shiftOffsetHz(), bShift);
        }
    }

    void aPlacedListenedSliceNeverScrollsAPanWithCtunOff()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        PlacedListen f;
        prepareListenedSlice(f, false);
        if (QTest::currentTestFailed()) { return; }
        placeListenedSlice(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(!f.remaining->ctunEnabled());
        QCOMPARE(f.remaining->centerFrequency(), f.viewCentre);
        QCOMPARE(f.remaining->bandwidth(), f.viewSpan);
        SliceModel* b = f.model->sliceById(f.bId);
        for (const double step : {5'000.0, 400'000.0}) {
            b->setFrequency(b->frequency() + step);
            QCOMPARE(f.remaining->centerFrequency(), f.viewCentre);
            QCOMPARE(f.remaining->bandwidth(), f.viewSpan);
            QCOMPARE(b->shiftOffsetHz(), ownStreamShift(f.model, b));
            QVERIFY(edgeMarkerPixels(f.remaining, f.bId, true) > 0);
        }
    }

    void aPlacedListenedSliceChangingStreamLeavesNoStaleWindow()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        PlacedListen f;
        prepareListenedSlice(f, true);
        if (QTest::currentTestFailed()) { return; }
        // D shares B's stream and is the phone's too, so B is not alone on
        // its stream and a far tune moves it to another stream index.
        SliceModel* b = f.model->sliceById(f.bId);
        const int dId = f.model->addSlice(QStringLiteral("pan-1"));
        QVERIFY(dId >= 0);
        SliceModel* d = f.model->sliceById(dId);
        d->setFrequency(b->frequency() + 10'000.0);
        QCOMPARE(d->streamIndex(), b->streamIndex());
        f.model->sliceOwnership()->setOwner(dId, f.phone);
        placeListenedSlice(f);
        if (QTest::currentTestFailed()) { return; }
        FFTRouter* router = f.model->fftRouter();
        QVERIFY(router);
        const int before = b->streamIndex();
        b->setFrequency(b->frequency() + 3'000'000.0);
        QVERIFY(b->streamIndex() >= 0);
        QVERIFY(b->streamIndex() != before);
        QCOMPARE(b->shiftOffsetHz(), ownStreamShift(f.model, b));
        QCOMPARE(f.remaining->centerFrequency(), f.viewCentre);
        QCOMPARE(f.remaining->bandwidth(), f.viewSpan);
        for (const int stream : {before, b->streamIndex()}) {
            QVERIFY2(router->pansForReceiver(stream).isEmpty(),
                     qPrintable(QStringLiteral("stream %1 still feeds a pan").arg(stream)));
        }
        QVERIFY(edgeMarkerPixels(f.remaining, f.bId, true) > 0);
    }

    // Issue 701. Another device's slice on this window's pan, not listened to:
    // nothing picks a stream for the pan (streamShownOnPan), and it still
    // carries that slice's stream and draws its frames. A reconnect brings the
    // stream back at its saved rate, and the wire rate must not stretch it.
    void aPanNothingPicksAStreamForKeepsTheRateOfTheStreamItCarries()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        giveSliceToThePhone(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(f.model->fftRouter()->receiversForPan(QStringLiteral("pan-1")).contains(f.stream));
        QVERIFY(f.pan->extendedMode());

        emit f.model->wireSampleRateChanged(1536000.0);

        QCOMPARE(f.pan->sampleRate(), ForeignSliceOnPan::kStreamRateHz);
        QCOMPARE(f.pan->bandwidth(), ForeignSliceOnPan::kSpanHz);
        QVERIFY(f.pan->extendedMode());
    }

    // That same pan's wide view belongs to no one here, so it must not take
    // the filter from the phone's receiver and the rest of its chain.
    void aPanNothingPicksAStreamForDoesNotRaiseWidebandForThatSlice()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        giveSliceToThePhone(f);
        if (QTest::currentTestFailed()) { return; }

        emit f.model->wireSampleRateChanged(1536000.0);

        QVERIFY(f.pan->extendedMode());
        QVERIFY(!f.slice->widebandExtensionRequested());
        QVERIFY(!f.model->widebandActiveForChain(f.model->sliceChainIndex(f.sliceId)));
    }

    // A wide view on this window's own slice raises the flag. The slice going
    // to the phone drops it at once, though this window still listens: only the
    // window controlling a receiver may bypass its filter (JJ: "No, controlling
    // only"). Listening ending changes nothing.
    void aSliceLeavingThisWindowDropsItsPansWidebandFlag()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(f.model->setStreamSampleRate(f.stream, 96000));
        QTRY_COMPARE(f.pan->sampleRate(), ForeignSliceOnPan::kStreamRateHz);
        QVERIFY(f.pan->extendedMode());
        QVERIFY(f.slice->widebandExtensionRequested());

        SliceOwnership* ownership = f.model->sliceOwnership();
        ownership->setOwner(f.sliceId, f.phone);
        QVERIFY(ownership->isListening(SliceOwnership::stationDevice(), f.sliceId));
        QVERIFY(!f.slice->widebandExtensionRequested());
        QVERIFY(!f.model->widebandActiveForChain(f.model->sliceChainIndex(f.sliceId)));

        QVERIFY(ownership->leave(SliceOwnership::stationDevice(), f.sliceId));

        QVERIFY(!f.slice->widebandExtensionRequested());
        QVERIFY(!f.model->widebandActiveForChain(f.model->sliceChainIndex(f.sliceId)));
    }

    // Control going and coming back while this window listens throughout: the
    // flag follows control with nothing else happening to the pan.
    void aWindowLosingControlButStillListeningDropsTheFlagAndRaisesItOnReturn()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(f.model->setStreamSampleRate(f.stream, 96000));
        QTRY_COMPARE(f.pan->sampleRate(), ForeignSliceOnPan::kStreamRateHz);
        QVERIFY(f.slice->widebandExtensionRequested());
        const int chain = f.model->sliceChainIndex(f.sliceId);
        QVERIFY(f.model->widebandActiveForChain(chain));

        SliceOwnership* ownership = f.model->sliceOwnership();
        ownership->setOwner(f.sliceId, f.phone);
        QVERIFY(ownership->isListening(SliceOwnership::stationDevice(), f.sliceId));
        QVERIFY(!f.slice->widebandExtensionRequested());
        QVERIFY(!f.model->widebandActiveForChain(chain));

        ownership->setOwner(f.sliceId, SliceOwnership::stationDevice());
        QVERIFY(f.slice->widebandExtensionRequested());
        QVERIFY(f.model->widebandActiveForChain(chain));
    }

    // A window only listening keeps its span and its extended view, with dark
    // wings past the receiver's rate, even when it zooms out further.
    void aListeningWindowKeepsItsWideSpanWithNoFlag()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(f.model->setStreamSampleRate(f.stream, 96000));
        QTRY_COMPARE(f.pan->sampleRate(), ForeignSliceOnPan::kStreamRateHz);
        SliceOwnership* ownership = f.model->sliceOwnership();
        ownership->setOwner(f.sliceId, f.phone);
        QVERIFY(ownership->isListening(SliceOwnership::stationDevice(), f.sliceId));

        QCOMPARE(f.pan->bandwidth(), ForeignSliceOnPan::kSpanHz);
        QVERIFY(f.pan->extendedMode());
        QVERIFY(!f.slice->widebandExtensionRequested());

        f.pan->setFrequencyRange(f.pan->centerFrequency(), ForeignSliceOnPan::kSpanHz * 2.0);

        QCOMPARE(f.pan->bandwidth(), ForeignSliceOnPan::kSpanHz * 2.0);
        QVERIFY(f.pan->extendedMode());
        QVERIFY(!f.slice->widebandExtensionRequested());
        QVERIFY(!f.model->widebandActiveForChain(f.model->sliceChainIndex(f.sliceId)));
    }

    // The flag comes back up when the slice returns to this window.
    void aSliceReturningToThisWindowRaisesItsPansWidebandFlagAgain()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        giveSliceToThePhone(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(f.pan->extendedMode());
        QVERIFY(!f.slice->widebandExtensionRequested());

        f.model->sliceOwnership()->setOwner(f.sliceId, SliceOwnership::stationDevice());

        QVERIFY(f.slice->widebandExtensionRequested());
        QVERIFY(f.model->widebandActiveForChain(f.model->sliceChainIndex(f.sliceId)));
    }

    // Hosting ending makes the slice this window's again, with no stream
    // binding to tell the pan.
    void hostingEndingRaisesAHeldDownWidebandFlag()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        giveSliceToThePhone(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(!f.slice->widebandExtensionRequested());

        f.controller->stop();

        QTRY_VERIFY(f.slice->widebandExtensionRequested());
    }

    // A slice placed on a pan only as a marker never raises the flag, even in
    // the state the window keeps from happening, with it as the pan's active
    // slice. Forced here because that is the only way to reach this term.
    void aMarkerOnlySliceNeverRaisesWideband()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        PlacedListen f;
        prepareListenedSlice(f, false);
        if (QTest::currentTestFailed()) { return; }
        RadioInfo info;
        info.boardType = HPSDRHW::Saturn;
        info.protocol = ProtocolVersion::Protocol2;
        f.model->setLastRadioInfoForTest(info);
        placeListenedSlice(f);
        if (QTest::currentTestFailed()) { return; }
        PanadapterApplet* applet = f.stack->panadapter(QStringLiteral("pan-0"));
        QVERIFY(applet);
        applet->setActiveSliceIndex(f.bId);
        QCOMPARE(applet->activeSliceIndex(), f.bId);

        f.remaining->setFrequencyRange(f.remaining->centerFrequency(), 768000.0);

        QVERIFY(f.remaining->extendedMode());
        QVERIFY(!f.model->sliceById(f.bId)->widebandExtensionRequested());
    }

    // A short click in a wing retunes a slice. It must not reach another
    // device's: on its transmit slice that would move its transmit frequency.
    void aWingClickNeverRetunesAnotherDevicesSlice()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        giveSliceToThePhone(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(f.pan->extendedMode());
        const double before = f.slice->frequency();
        QSignalSpy retunes(f.pan, &SpectrumWidget::ddcRetuneRequested);

        f.pan->setConnectionState(ConnectionState::Connected);
        QTest::mouseClick(f.pan, Qt::LeftButton, {},
                          QPoint(f.pan->width() / 20, 20));

        QCOMPARE(retunes.count(), 1);
        QCOMPARE(f.slice->frequency(), before);
    }

    // Nor a slice this window only listens to: a pan's controls never act on
    // one (streamShownOnPan).
    void aWingClickNeverRetunesAListenedSlice()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(f.model->setStreamSampleRate(f.stream, 96000));
        QTRY_COMPARE(f.pan->sampleRate(), ForeignSliceOnPan::kStreamRateHz);
        f.model->sliceOwnership()->setOwner(f.sliceId, f.phone);
        QVERIFY(f.model->sliceOwnership()->isListening(SliceOwnership::stationDevice(), f.sliceId));
        QVERIFY(f.pan->extendedMode());
        const double before = f.slice->frequency();
        QSignalSpy retunes(f.pan, &SpectrumWidget::ddcRetuneRequested);

        f.pan->setConnectionState(ConnectionState::Connected);
        QTest::mouseClick(f.pan, Qt::LeftButton, {},
                          QPoint(f.pan->width() / 20, 20));

        QCOMPARE(retunes.count(), 1);
        QCOMPARE(f.slice->frequency(), before);
    }

    // The hosted window's own slice still retunes.
    void aWingClickRetunesThisWindowsOwnSliceWhileHosting()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(f.model->setStreamSampleRate(f.stream, 96000));
        QTRY_COMPARE(f.pan->sampleRate(), ForeignSliceOnPan::kStreamRateHz);
        QVERIFY(f.pan->extendedMode());
        const double before = f.slice->frequency();
        QSignalSpy retunes(f.pan, &SpectrumWidget::ddcRetuneRequested);

        f.pan->setConnectionState(ConnectionState::Connected);
        QTest::mouseClick(f.pan, Qt::LeftButton, {},
                          QPoint(f.pan->width() / 20, 20));

        QCOMPARE(retunes.count(), 1);
        QVERIFY(f.slice->frequency() != before);
    }

    // Quitting while hosting with a held-down flag: hosting ends, but the flag
    // must not rise, which would bypass the filter and start wideband just
    // before the radio is told to stop. The same signal the app's quit sends.
    void quittingWhileHostingDoesNotRaiseAHeldDownWidebandFlag()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        ForeignSliceOnPan f;
        prepareForeignSliceOnPan(f);
        if (QTest::currentTestFailed()) { return; }
        giveSliceToThePhone(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(!f.slice->widebandExtensionRequested());
        QSignalSpy changes(f.slice, &SliceModel::widebandExtensionRequestedChanged);

        QVERIFY(QMetaObject::invokeMethod(QCoreApplication::instance(), "aboutToQuit",
                                          Qt::DirectConnection));

        QCOMPARE(changes.count(), 0);
        QVERIFY(!f.slice->widebandExtensionRequested());
    }

    // Taking a slice that was only a marker on this pan: the flag rises. The
    // placement clears after the pan's own markChanged recheck, so it is the
    // set of devices on the slice changing that gets the pan to look again.
    void takingAMarkerOnlySliceRaisesItsPansWidebandFlag()
    {
        takeAMarkerOnlySlice(false);
    }

    // No controller and this desktop the only one on the slice: that set stays
    // the same on the take, and the change of active slice is what is left.
    void takingAMarkerOnlySliceNobodyControlsRaisesItsPansWidebandFlag()
    {
        takeAMarkerOnlySlice(true);
    }

    void aRevealStillCentresThePanItOpensOnTheSlice()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        PlacedListen f;
        prepareListenedSlice(f, true);
        if (QTest::currentTestFailed()) { return; }
        placeListenedSlice(f);
        if (QTest::currentTestFailed()) { return; }
        // E: the phone's, on its own stream 2 MHz up, on no pan of this
        // window's.
        const int eId = f.model->addSlice(QStringLiteral("pan-7"));
        QVERIFY(eId >= 0);
        SliceModel* e = f.model->sliceById(eId);
        e->setFrequency(f.model->sliceById(f.aId)->frequency() + 2'000'000.0);
        f.model->sliceOwnership()->setOwner(eId, f.phone);
        QVERIFY(f.model->sliceOwnership()->isListening(SliceOwnership::stationDevice(), eId));
        f.window->revealSliceInWindowForTest(eId);
        // The window grows, and the pan the reveal opens centres on E's
        // stream as it did before this lane.
        QCOMPARE(f.stack->currentLayoutId(), QStringLiteral("2v"));
        SpectrumWidget* opened = f.stack->spectrum(QStringLiteral("pan-1"));
        QVERIFY(opened);
        QVERIFY(f.stack->panadapter(QStringLiteral("pan-1"))->associatedSlices().contains(eId));
        QCOMPARE(opened->centerFrequency(), f.model->streamCentreHz(e->streamIndex()));
        QVERIFY(f.model->fftRouter()->pansForReceiver(e->streamIndex())
                    .contains(QStringLiteral("pan-1")));
        QVERIFY(!opened->isEdgeMarkedSlice(eId));
        // The pan B was placed on is left alone.
        QCOMPARE(f.remaining->centerFrequency(), f.viewCentre);
    }

    // D is the phone's, keyed by the phone to pan-1, which layout 1 does not
    // show, so D sits on no pan here and keeps its key. A reveal that grows
    // the window makes pan-1, and D goes onto it with its flag and its
    // stream, as the hidden pan that held D used to when a layout took it up.
    void aRevealGrowDocksASliceKeyedToThePanItMakes()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        PlacedListen f;
        prepareListenedSlice(f, true);
        if (QTest::currentTestFailed()) { return; }
        placeListenedSlice(f);
        if (QTest::currentTestFailed()) { return; }
        PanadapterApplet* kept = f.stack->panadapter(QStringLiteral("pan-0"));
        QVERIFY(kept);
        const int dId = f.model->addSlice(QStringLiteral("pan-1"));
        QVERIFY(dId >= 0);
        SliceModel* d = f.model->sliceById(dId);
        d->setFrequency(f.model->sliceById(f.aId)->frequency() + 3'000'000.0);
        f.model->sliceOwnership()->setOwner(dId, f.phone);
        QVERIFY(!kept->associatedSlices().contains(dId));
        // E: the phone's, on no pan of this window's; revealing it grows the
        // window to two pans.
        const int eId = f.model->addSlice(QStringLiteral("pan-7"));
        QVERIFY(eId >= 0);
        f.model->sliceById(eId)->setFrequency(
            f.model->sliceById(f.aId)->frequency() + 2'000'000.0);
        f.model->sliceOwnership()->setOwner(eId, f.phone);
        f.window->revealSliceInWindowForTest(eId);
        QCOMPARE(f.stack->currentLayoutId(), QStringLiteral("2v"));
        PanadapterApplet* made = f.stack->panadapter(QStringLiteral("pan-1"));
        QVERIFY(made);
        QVERIFY(made->associatedSlices().contains(dId));
        QVERIFY(!kept->associatedSlices().contains(dId));
        QCOMPARE(d->panKey(), QStringLiteral("pan-1"));
        QVERIFY(flagOn(f.stack->spectrum(QStringLiteral("pan-1")), dId));
        QVERIFY(!flagOn(f.remaining, dId));
        QVERIFY(d->streamIndex() >= 0);
        const QList<QString> fed = f.model->fftRouter()->pansForReceiver(d->streamIndex());
        QVERIFY2(fed.contains(QStringLiteral("pan-1")),
                 qPrintable(QStringLiteral("stream %1 feeds %2")
                                .arg(d->streamIndex()).arg(fed.join(QLatin1Char(',')))));
        QVERIFY(!fed.contains(QStringLiteral("pan-0")));
    }

    void aPlacedListenedSliceIsNeverTheRemainingPansActiveSlice()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        PlacedListen f;
        prepareListenedSlice(f, true);
        if (QTest::currentTestFailed()) { return; }
        // pan-0 is left with no slice listed, so the first slice added to it
        // would be its active slice.
        PanadapterApplet* kept = f.stack->panadapter(QStringLiteral("pan-0"));
        QVERIFY(kept);
        for (int id : kept->associatedSlices()) { kept->removeSlice(id); }
        QVERIFY(kept->associatedSlices().isEmpty());
        QCOMPARE(kept->activeSliceIndex(), -1);
        placeListenedSlice(f);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(kept->associatedSlices().contains(f.bId));
        QVERIFY(kept->associatedSlices().contains(f.cId));
        QVERIFY(kept->activeSliceIndex() != f.bId);
        QCOMPARE(kept->activeSliceIndex(), f.cId);
    }

    void aListenedSliceWhosePanIsGoneKeepsItsOwnShift()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        PlacedListen f;
        prepareListenedSlice(f, true);
        if (QTest::currentTestFailed()) { return; }
        // B's pan goes without a layout change, so nothing places it and
        // its flag falls back to the active pan.
        f.stack->removePanadapter(QStringLiteral("pan-1"));
        QVERIFY(!f.stack->panadapter(QStringLiteral("pan-1")));
        SliceModel* b = f.model->sliceById(f.bId);
        QCOMPARE(b->panKey(), QStringLiteral("pan-1"));
        // Its DDC holds still (CTUN), so a tune inside it is a shift.
        f.model->setStreamCtunPinned(b->streamIndex(), true);
        QVERIFY(f.model->streamCtunPinned(b->streamIndex()));
        for (const double step : {5'000.0, 30'000.0, 400'000.0}) {
            b->setFrequency(b->frequency() + step);
            QCOMPARE(b->shiftOffsetHz(), ownStreamShift(f.model, b));
        }
    }

    // Slice control plan Task 16 (ruling U1): listening to a slice this
    // window does not show places it in the main window. With one pan and
    // no empty one, the window grows to the next layout and the slice
    // appears on the new pan. No slice is added, and the slice's pan for
    // its controller does not move.
    void listeningToAnUnseenSliceGrowsTheMainWindow()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        model->addSlice(QStringLiteral("pan-0"));
        QVERIFY(applyLayout(window, QStringLiteral("1")));
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-layouts-0002"));
        QVERIFY(!phone.deviceId.isEmpty());
        // The phone's slice, on a pan this window does not have.
        const int bId = model->addSlice(QStringLiteral("pan-3"));
        SliceModel* b = model->sliceById(bId);
        QVERIFY(b);
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        ownership->setOwner(bId, phone.deviceId);
        ownership->leave(station, bId);
        QVERIFY(!ownership->isListening(station, bId));
        QCOMPARE(stack->currentLayoutId(), QStringLiteral("1"));
        const int count = model->slices().size();
        QSignalSpy added(model, &RadioModel::sliceAdded);
        QSignalSpy moved(b, &SliceModel::panKeyChanged);

        RxDashboard* dashboard = window.findChild<RxDashboard*>();
        QVERIFY(dashboard);
        dashboard->chooserButton()->click();
        SliceChooser* chooser = window.findChild<SliceChooser*>();
        QVERIFY(chooser);
        emit chooser->listenRequested(bId);
        QVERIFY(ownership->isListening(station, bId));
        QCOMPARE(stack->currentLayoutId(), QStringLiteral("2v"));
        PanadapterApplet* grown = stack->panadapter(QStringLiteral("pan-1"));
        QVERIFY(grown);
        QVERIFY(grown->associatedSlices().contains(bId));
        QVERIFY(!stack->panadapter(QStringLiteral("pan-0"))->associatedSlices().contains(bId));
        VfoWidget* flagB = flagFor(window, bId);
        QVERIFY(flagB);
        QCOMPARE(flagB->parentWidget(), grown->spectrumWidget());
        QVERIFY(flagB->stationPresentationAllowed());
        QCOMPARE(flagCountFor(window, bId), 1);
        QCOMPARE(model->slices().size(), count);
        QCOMPARE(added.count(), 0);
        QCOMPARE(moved.count(), 0);
        QCOMPARE(b->panKey(), QStringLiteral("pan-3"));
        QCOMPARE(ownership->mark(bId).subject(), phone.deviceId);
        controller.stop();
    }

    // Slice control plan Task 16 (ruling U2): selecting a slice shown in a
    // floating pan brings that pan forward and makes the slice this
    // window's RX. Nothing moves and no second flag appears.
    void selectingASliceInAFloatingPanBringsItForward()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-1"));
        QVERIFY(applyLayout(window, QStringLiteral("2v")));
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        stack->setActivePan(QStringLiteral("pan-0"));
        stack->floatPanadapter(QStringLiteral("pan-1"));
        QVERIFY(stack->floatingWindowForTest(QStringLiteral("pan-1")));
        // The floating pan put away. (The offscreen platform keeps no
        // stacking order and will not move activation off the floating pan,
        // so a minimized floating pan stands in for one hidden behind other
        // windows.)
        PanFloatingWindow* floater = stack->floatingWindowForTest(QStringLiteral("pan-1"));
        floater->showMinimized();
        QTRY_VERIFY(floater->isMinimized());
        QCOMPARE(ownership->activeRxFor(station), aId);
        SliceModel* b = model->sliceById(bId);
        QSignalSpy moved(b, &SliceModel::panKeyChanged);
        const int count = model->slices().size();

        RxApplet* applet = window.findChild<RxApplet*>();
        QVERIFY(applet);
        QToolButton* tabB = sliceTabFor(*applet, QLatin1Char('B'));
        QVERIFY(tabB);
        tabB->click();
        QCOMPARE(ownership->activeRxFor(station), bId);
        QCOMPARE(stack->activePanId(), QStringLiteral("pan-1"));
        QCOMPARE(stack->floatingWindowForTest(QStringLiteral("pan-1")), floater);
        QVERIFY(floater->isVisible());
        QTRY_VERIFY(!floater->isMinimized());
        QCOMPARE(b->panKey(), QStringLiteral("pan-1"));
        QCOMPARE(moved.count(), 0);
        QCOMPARE(flagCountFor(window, bId), 1);
        QCOMPARE(flagFor(window, bId)->parentWidget(),
                 stack->panadapter(QStringLiteral("pan-1"))->spectrumWidget());
        QCOMPARE(model->slices().size(), count);
        controller.stop();
    }

    // A window that owns the radio: selecting a slice whose pan was moved
    // off it takes that pan back to the slice, keeping its span. A view
    // that already holds the slice stays where the operator put it.
    void selectingASliceLetterTakesItsPanToTheSlice()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-1"));
        QVERIFY(applyLayout(window, QStringLiteral("2v")));
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack);
        SliceModel* b = model->sliceById(bId);
        constexpr double kOtherBandHz = 7'150'000.0;
        b->setFrequency(kOtherBandHz);
        SpectrumWidget* sw = stack->spectrum(QStringLiteral("pan-1"));
        QVERIFY(sw);
        const auto holdsTheSlice = [sw] {
            return std::abs(sw->centerFrequency() - kOtherBandHz) <= sw->bandwidth() / 2.0;
        };
        QTRY_VERIFY(holdsTheSlice());
        RxApplet* applet = window.findChild<RxApplet*>();
        QVERIFY(applet);
        emit applet->sliceActivationRequested(aId);
        QCOMPARE(model->activeSlice(), model->sliceById(aId));

        // The operator's view of pan-1, zoomed in beside the slice.
        constexpr double kSpanHz = 20'000.0;
        constexpr double kAsideHz = kOtherBandHz + 60'000.0;
        sw->setDisplayWindowPreservingHistory(kAsideHz, kSpanHz);
        QVERIFY(!holdsTheSlice());
        emit applet->sliceActivationRequested(bId);
        QCOMPARE(model->activeSlice(), b);
        QVERIFY2(holdsTheSlice(),
                 qPrintable(QStringLiteral("pan at %1 Hz, span %2 Hz, slice at %3 Hz")
                                .arg(sw->centerFrequency(), 0, 'f', 0)
                                .arg(sw->bandwidth(), 0, 'f', 0)
                                .arg(kOtherBandHz, 0, 'f', 0)));
        QCOMPARE(sw->bandwidth(), kSpanHz);

        // On screen already, off centre: nothing moves.
        const double offCentre = kOtherBandHz + kSpanHz / 4.0;
        sw->setDisplayWindowPreservingHistory(offCentre, kSpanHz);
        emit applet->sliceActivationRequested(aId);
        emit applet->sliceActivationRequested(bId);
        QCOMPARE(sw->centerFrequency(), offCentre);
    }

    // A pan shows the receiver of its own slice. A slice a layout change
    // moves onto the pan, on another band and another receiver, leaves the
    // pan's view where the operator had it.
    void aSliceMovedOntoAPanLeavesItsViewAlone()
    {
        TwoBands f;
        prepareTwoBands(f);
        if (QTest::currentTestFailed()) { return; }
        shrinkToOnePan(f, f.a);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(f.kept->centerFrequency(), f.viewCenter);
        QCOMPARE(f.kept->bandwidth(), f.viewSpan);
        QCOMPARE(f.kept->ddcCenterFrequency(), f.model->streamCentreHz(f.a->streamIndex()));
        // B is on the pan as its flag, and off this view as its own edge
        // marker, on the right, in its own color. A is the pan's VFO.
        VfoWidget* flagB = flagOn(f.kept, f.b->sliceIndex());
        QVERIFY(flagB);
        QVERIFY(flagB->isHidden());
        QVERIFY(f.kept->isEdgeMarkedSlice(f.b->sliceIndex()));
        QVERIFY(!f.kept->isEdgeMarkedSlice(f.a->sliceIndex()));
        QVERIFY(edgeMarkerPixels(f.kept, f.b->sliceIndex(), true) > 0);
        QCOMPARE(edgeMarkerPixels(f.kept, f.b->sliceIndex(), false), 0);
        QVERIFY(flagOn(f.kept, f.a->sliceIndex()));
        QVERIFY(!flagOn(f.kept, f.a->sliceIndex())->isHidden());
        // B tuned, inside its receiver and to another one, moves only B.
        for (const double step : {5'000.0, 150'000.0, 3'000'000.0}) {
            f.b->setFrequency(f.b->frequency() + step);
            QCOMPARE(f.kept->centerFrequency(), f.viewCenter);
            QCOMPARE(f.kept->bandwidth(), f.viewSpan);
            QCOMPARE(f.kept->ddcCenterFrequency(), f.model->streamCentreHz(f.a->streamIndex()));
            QCOMPARE(f.b->shiftOffsetHz(), ownStreamShift(f.model, f.b));
            QVERIFY(edgeMarkerPixels(f.kept, f.b->sliceIndex(), true) > 0);
        }
        QCOMPARE(f.a->frequency(), kFortyMetersHz);
        QCOMPARE(f.a->shiftOffsetHz(), ownStreamShift(f.model, f.a));
    }

    // The slice the operator is tuning (the active slice) is the one the
    // layout change moves: it becomes the own slice of the pan it lands
    // on, so that pan shows it, and a drag moves its receiver.
    void theActiveSliceMovedOntoAPanBecomesItsOwn()
    {
        TwoBands f;
        prepareTwoBands(f);
        if (QTest::currentTestFailed()) { return; }
        f.model->setActiveSlice(f.model->slices().indexOf(f.b));
        QCOMPARE(f.model->activeSlice(), f.b);
        shrinkToOnePan(f, f.b);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(f.kept->ddcCenterFrequency(), f.model->streamCentreHz(f.b->streamIndex()));
        QVERIFY(std::abs(f.kept->centerFrequency() - kTwentyMetersHz)
                <= f.kept->bandwidth() / 2.0);
        QVERIFY(!f.kept->isEdgeMarkedSlice(f.b->sliceIndex()));
        QVERIFY(f.kept->isEdgeMarkedSlice(f.a->sliceIndex()));
        QVERIFY(edgeMarkerPixels(f.kept, f.a->sliceIndex(), false) > 0);
        QVERIFY(feedFrame(*f.window, f.b->streamIndex()));
        QVERIFY(feedFrame(*f.window, f.a->streamIndex()));
        QCOMPARE(f.kept->localSpectrumSourceForTest(), f.b->streamIndex());
        const double aReceiver = receiverHz(f.model, f.a);
        const double draggedTo = f.kept->centerFrequency() + 5'000.0;
        dragPan(f.kept, 5'000.0);
        QCOMPARE(receiverHz(f.model, f.b), draggedTo);
        QCOMPARE(receiverHz(f.model, f.a), aReceiver);
        QVERIFY(receiverCovers(f.model, f.a));
        QVERIFY(receiverCovers(f.model, f.b));
    }

    // The bench fault itself: the pan had gone to B's band while it still
    // tuned A, so a drag sent A's receiver to 20 m with A on 40 m. After
    // any drag, each slice is still inside its own receiver's window.
    void aPanDragNeverTakesAReceiverOffItsSlice()
    {
        TwoBands f;
        prepareTwoBands(f);
        if (QTest::currentTestFailed()) { return; }
        shrinkToOnePan(f, f.a);
        if (QTest::currentTestFailed()) { return; }
        const double bReceiver = receiverHz(f.model, f.b);
        dragPan(f.kept, 5'000.0);
        for (SliceModel* slice : {f.a, f.b}) {
            QVERIFY2(receiverCovers(f.model, slice),
                     qPrintable(QStringLiteral("Slice %1 at %2 Hz, its receiver at %3 Hz")
                                    .arg(QChar(u'A' + slice->sliceIndex()))
                                    .arg(slice->frequency(), 0, 'f', 0)
                                    .arg(receiverHz(f.model, slice), 0, 'f', 0)));
        }
        // The drag moved the receiver the pan shows, A's, and only that one.
        QCOMPARE(receiverHz(f.model, f.a), f.viewCenter + 5'000.0);
        QCOMPARE(receiverHz(f.model, f.b), bReceiver);
        QCOMPARE(f.a->frequency(), kFortyMetersHz);
        QCOMPARE(f.a->shiftOffsetHz(), kFortyMetersHz - (f.viewCenter + 5'000.0));
    }

    // Two receivers feed the pan's slices; it draws only its own slice's,
    // never the other band's frames on its own slice's scale.
    void aPanDrawsOnlyItsOwnSlicesReceiver()
    {
        TwoBands f;
        prepareTwoBands(f);
        if (QTest::currentTestFailed()) { return; }
        shrinkToOnePan(f, f.a);
        if (QTest::currentTestFailed()) { return; }
        QVERIFY(feedFrame(*f.window, f.a->streamIndex()));
        QCOMPARE(f.kept->localSpectrumSourceForTest(), f.a->streamIndex());
        QVERIFY(feedFrame(*f.window, f.b->streamIndex()));
        QCOMPARE(f.kept->localSpectrumSourceForTest(), f.a->streamIndex());
    }

    // The operator makes the other slice the pan's own: the pan goes to
    // that slice's receiver, draws it, and a drag moves it and no other.
    void aPanFollowsItsOwnSliceToThatSlicesReceiver()
    {
        TwoBands f;
        prepareTwoBands(f);
        if (QTest::currentTestFailed()) { return; }
        shrinkToOnePan(f, f.a);
        if (QTest::currentTestFailed()) { return; }
        PanadapterApplet* pan = f.stack->panadapter(QStringLiteral("pan-0"));
        const auto holds = [&f](double hz) {
            return std::abs(f.kept->centerFrequency() - hz) <= f.kept->bandwidth() / 2.0;
        };
        // B becomes the active slice, from the model alone (a CAT command,
        // a keyboard shortcut): nothing reveals it.
        f.model->setActiveSlice(f.model->slices().indexOf(f.b));
        QCOMPARE(f.model->activeSlice(), f.b);
        QCOMPARE(pan->activeSliceIndex(), f.b->sliceIndex());
        QCOMPARE(f.kept->ddcCenterFrequency(), f.model->streamCentreHz(f.b->streamIndex()));
        QVERIFY(holds(kTwentyMetersHz));
        QVERIFY(feedFrame(*f.window, f.b->streamIndex()));
        QVERIFY(feedFrame(*f.window, f.a->streamIndex()));
        QCOMPARE(f.kept->localSpectrumSourceForTest(), f.b->streamIndex());
        const double aReceiver = receiverHz(f.model, f.a);
        const double draggedTo = f.kept->centerFrequency() + 5'000.0;
        dragPan(f.kept, 5'000.0);
        QCOMPARE(receiverHz(f.model, f.b), draggedTo);
        QCOMPARE(receiverHz(f.model, f.a), aReceiver);
        QVERIFY(receiverCovers(f.model, f.a));
        QVERIFY(receiverCovers(f.model, f.b));
        // And back to A, then to B again: the pan maps B's receiver from
        // where the drag left it.
        f.model->setActiveSlice(f.model->slices().indexOf(f.a));
        QCOMPARE(pan->activeSliceIndex(), f.a->sliceIndex());
        QCOMPARE(f.kept->ddcCenterFrequency(), f.model->streamCentreHz(f.a->streamIndex()));
        QVERIFY(holds(kFortyMetersHz));
        QVERIFY(f.kept->isEdgeMarkedSlice(f.b->sliceIndex()));
        QVERIFY(!f.kept->isEdgeMarkedSlice(f.a->sliceIndex()));
        f.model->setActiveSlice(f.model->slices().indexOf(f.b));
        QCOMPARE(f.kept->ddcCenterFrequency(), draggedTo);
        QVERIFY(holds(kTwentyMetersHz));
    }

    // The bottom RX area's chooser in a window that runs its own radio.
    // Choosing a slice's row shows that slice: its floating pan comes
    // forward and a view moved off the slice goes back to it, span kept.
    // It selects nothing; Select RX then makes it the RX slice. A view that
    // already holds the slice stays where the operator put it.
    void choosingASlicesRowInTheBottomChooserShowsTheSlice()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-1"));
        QVERIFY(applyLayout(window, QStringLiteral("2v")));
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack);
        SliceModel* a = model->sliceById(aId);
        SliceModel* b = model->sliceById(bId);
        constexpr double kOtherBandHz = 7'150'000.0;
        b->setFrequency(kOtherBandHz);
        SpectrumWidget* sw = stack->spectrum(QStringLiteral("pan-1"));
        QVERIFY(sw);
        const auto holdsTheSlice = [sw] {
            return std::abs(sw->centerFrequency() - kOtherBandHz) <= sw->bandwidth() / 2.0;
        };
        QTRY_VERIFY(holdsTheSlice());
        RxApplet* applet = window.findChild<RxApplet*>();
        QVERIFY(applet);
        emit applet->sliceActivationRequested(aId);
        QCOMPARE(model->activeSlice(), a);
        stack->setActivePan(QStringLiteral("pan-0"));
        stack->floatPanadapter(QStringLiteral("pan-1"));
        PanFloatingWindow* floater = stack->floatingWindowForTest(QStringLiteral("pan-1"));
        QVERIFY(floater);
        floater->showMinimized();
        QTRY_VERIFY(floater->isMinimized());
        constexpr double kSpanHz = 20'000.0;
        sw->setDisplayWindowPreservingHistory(kOtherBandHz + 60'000.0, kSpanHz);
        QVERIFY(!holdsTheSlice());

        RxDashboard* dashboard = window.findChild<RxDashboard*>();
        QVERIFY(dashboard);
        dashboard->chooserButton()->click();
        SliceChooser* chooser = window.findChild<SliceChooser*>();
        QVERIFY(chooser);
        const auto rowFor = [chooser](int sliceId) -> QPushButton* {
            for (QPushButton* row :
                 chooser->findChildren<QPushButton*>(QStringLiteral("sliceChooserRow"))) {
                if (row->property("sliceId").toInt() == sliceId && row->parentWidget()) {
                    return row;
                }
            }
            return nullptr;
        };
        const auto actionFor = [chooser](const QString& words) -> QPushButton* {
            for (QPushButton* button : chooser->findChildren<QPushButton*>()) {
                if (button->text() == words && button->parentWidget()) { return button; }
            }
            return nullptr;
        };
        QVERIFY(rowFor(bId));
        rowFor(bId)->click();
        QCOMPARE(stack->activePanId(), QStringLiteral("pan-1"));
        QTRY_VERIFY(!floater->isMinimized());
        QVERIFY2(holdsTheSlice(),
                 qPrintable(QStringLiteral("pan at %1 Hz, slice at %2 Hz")
                                .arg(sw->centerFrequency(), 0, 'f', 0)
                                .arg(kOtherBandHz, 0, 'f', 0)));
        QCOMPARE(sw->bandwidth(), kSpanHz);
        QCOMPARE(model->activeSlice(), a);

        // On screen already, off center: the row moves nothing.
        const double offCenter = kOtherBandHz + kSpanHz / 4.0;
        sw->setDisplayWindowPreservingHistory(offCenter, kSpanHz);
        QVERIFY(rowFor(bId));
        rowFor(bId)->click();
        QCOMPARE(sw->centerFrequency(), offCenter);

        // Select RX: the RX slice, and its pan back on it.
        sw->setDisplayWindowPreservingHistory(kOtherBandHz + 60'000.0, kSpanHz);
        QPushButton* select = actionFor(QStringLiteral("Select RX"));
        QVERIFY(select);
        select->click();
        QCOMPARE(model->activeSlice(), b);
        QVERIFY(holdsTheSlice());
        QCOMPARE(sw->bandwidth(), kSpanHz);
    }

    // Slice control plan Task 16 (ruling U3): a click on a pan's background
    // gives that pan keyboard and scroll focus only. The slice this window
    // hears and the slice it tunes stay where they were.
    void panBackgroundClickNeverChangesTheSlice()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        model->addSlice(QStringLiteral("pan-1"));
        QVERIFY(applyLayout(window, QStringLiteral("2v")));
        auto* stack = window.findChild<PanadapterStack*>();
        QVERIFY(stack);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        QCOMPARE(ownership->activeRxFor(station), aId);
        const int activeBefore = ownership->activeFor(station);
        const int modelActiveBefore = model->activeSlice() ? model->activeSlice()->sliceIndex() : -1;
        PanadapterApplet* pan1 = stack->panadapter(QStringLiteral("pan-1"));
        QVERIFY(pan1);
        emit pan1->activated(QStringLiteral("pan-1"));
        QCOMPARE(ownership->activeRxFor(station), aId);
        QCOMPARE(ownership->activeFor(station), activeBefore);
        QCOMPARE(model->activeSlice() ? model->activeSlice()->sliceIndex() : -1, modelActiveBefore);
        controller.stop();
    }

    // JJ's approved TX-letter take: every controlled letter takes through
    // the flag's confirmation, then selects authoritatively. No key or RX
    // selection occurs, including cancellation and a current refusal.
    void hostTxLettersTakeTransmitThenSelectWithoutKeying()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        QList<int> controlled;
        for (int i = 0; i < 4; ++i) {
            const int id = model->addSlice(QStringLiteral("pan-0"));
            QVERIFY(id >= 0);
            controlled.append(id);
        }
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        TransmitHolder* holder = server->transmitHolder();
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-tx-letters-01"));
        QVERIFY(!phone.deviceId.isEmpty());
        TransmitHolder::KeyRequest phoneKey;
        phoneKey.deviceId = phone.deviceId;
        QCOMPARE(holder->askKey(phoneKey).verdict, KeyingVerdict::Admit);
        const QByteArray station = SliceOwnership::stationDevice();
        SliceOwnership* ownership = model->sliceOwnership();
        TxSliceArbiter* arbiter = model->txSliceArbiter();
        QVERIFY(arbiter);
        const int boundBefore = arbiter->txBoundSliceId();
        const int target = controlled.last();
        const int activeBefore = model->activeSlice()->sliceIndex();
        const int rxBefore = ownership->activeRxFor(station);
        const auto markBefore = ownership->mark(target);
        bool everKeyed = false;
        QObject keyObserver;
        connect(holder, &TransmitHolder::changed, &keyObserver, [holder, &everKeyed]() {
            everKeyed = everKeyed || (holder->holder() && holder->holder()->keyed);
        });
        QSignalSpy mox(model->moxController(), &MoxController::moxChanged);
        VfoWidget* flag = flagFor(window, target);
        QVERIFY(flag && flag->txBadgeOffer().offered);
        QTRY_VERIFY(txLetterFor(window, target) && txLetterFor(window, target)->isEnabled());
        QCOMPARE(txLetterFor(window, target)->toolTip(), flag->txBadgeOffer().toolTip);

        // Recheck the offer on click, even if the displayed button is old.
        holder->runWithKeyingBlocked([&window, target] { txLetterFor(window, target)->click(); });
        QVERIFY(window.findChild<TakeTransmitDialog*>() == nullptr);
        QCOMPARE(toastsSaying(window, TxRefusals::changingHands().text), 1);
        QVERIFY(holder->isHeldBy(phone.deviceId));
        QCOMPARE(arbiter->txBoundSliceId(), boundBefore);

        txLetterFor(window, target)->click();
        QPointer<TakeTransmitDialog> question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QCOMPARE(question->questionLabel()->text(), QStringLiteral("Take transmit from iPhone?"));
        QCOMPARE(txLetterFor(window, target)->isChecked(), boundBefore == target);
        question->cancelButton()->click();
        QTRY_VERIFY(question.isNull());
        QVERIFY(holder->isHeldBy(phone.deviceId));
        QCOMPARE(arbiter->txBoundSliceId(), boundBefore);

        txLetterFor(window, target)->click();
        question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        question->takeButton()->click();
        QTRY_VERIFY(question.isNull());
        QTRY_VERIFY(holder->isHeldBy(station));
        QTRY_COMPARE(arbiter->txBoundSliceId(), target);
        QTRY_VERIFY(txLetterFor(window, target)->isChecked());
        QCOMPARE(ownership->mark(target).owner, markBefore.owner);

        // All A/B/C/D use the same immediate take when nobody holds TX.
        for (int id : controlled) {
            holder->release(station, QStringLiteral("test hand-back"));
            QTRY_VERIFY(holder->state() == TransmitHolder::State::Unheld);
            QTRY_VERIFY(txLetterFor(window, id) && txLetterFor(window, id)->isEnabled());
            txLetterFor(window, id)->click();
            QVERIFY(window.findChild<TakeTransmitDialog*>() == nullptr);
            QTRY_VERIFY(holder->isHeldBy(station));
            QTRY_COMPARE(arbiter->txBoundSliceId(), id);
            QTRY_VERIFY(txLetterFor(window, id)->isChecked());
        }
        QCOMPARE(model->activeSlice()->sliceIndex(), activeBefore);
        QCOMPARE(ownership->activeRxFor(station), rxBefore);
        QVERIFY(!everKeyed);
        QVERIFY(mox.isEmpty());
        QVERIFY(!model->mox());
        QVERIFY(!model->isTune());
        controller.stop();
    }

    void hostTxLetterPendingTargetMustStillBeTheSameControlledSlice_data()
    {
        QTest::addColumn<QString>("change");
        QTest::addColumn<bool>("viaFlag");
        for (const QString& change : {QStringLiteral("deleted"), QStringLiteral("reused-id"),
                                     QStringLiteral("lost-control"),
                                     QStringLiteral("new-letter-replaces-old")}) {
            QTest::newRow(qPrintable(change)) << change << false;
            QTest::newRow(qPrintable(change + QStringLiteral("-flag"))) << change << true;
        }
    }

    void hostTxLetterPendingTargetMustStillBeTheSameControlledSlice()
    {
        QFETCH(QString, change);
        QFETCH(bool, viaFlag);
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        QVERIFY(aId >= 0 && bId >= 0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-tx-letters-02"));
        QVERIFY(!phone.deviceId.isEmpty());
        TransmitHolder* holder = server->transmitHolder();
        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        QTRY_VERIFY(txLetterFor(window, bId) && txLetterFor(window, bId)->isEnabled());
        if (viaFlag) { flagFor(window, bId)->simulateTxBadgeClick(); }
        else { txLetterFor(window, bId)->click(); }
        QPointer<TakeTransmitDialog> oldQuestion = window.findChild<TakeTransmitDialog*>();
        QVERIFY(oldQuestion);
        const quint64 incarnation = model->sliceOwnership()->incarnation(bId);
        if (change == QLatin1String("new-letter-replaces-old")) {
            txLetterFor(window, aId)->click();
            QTRY_VERIFY(oldQuestion.isNull() || !oldQuestion->isVisible());
        } else if (change == QLatin1String("lost-control")) {
            model->sliceOwnership()->setOwner(bId, phone.deviceId);
            QTRY_VERIFY(txLetterFor(window, bId) == nullptr);
        } else {
            model->removeSlice(bId);
            QVERIFY(model->sliceById(bId) == nullptr);
            if (change == QLatin1String("reused-id")) {
                QCOMPARE(model->addSlice(QStringLiteral("pan-0")), bId);
                QVERIFY(model->sliceOwnership()->incarnation(bId) != incarnation);
            }
        }
        QSignalSpy selected(model, &RadioModel::txSliceSelected);
        QSignalSpy mox(model->moxController(), &MoxController::moxChanged);
        TakeTransmitDialog* question = nullptr;
        for (TakeTransmitDialog* candidate : window.findChildren<TakeTransmitDialog*>()) {
            if (candidate->isVisible()) { question = candidate; }
        }
        if (question) { question->takeButton()->click(); }
        // Whether invalidation cancelled the question or only its queued
        // selection, an unrelated later grant must not revive the old target.
        if (!holder->isHeldBy(SliceOwnership::stationDevice())) {
            holder->release(phone.deviceId, QStringLiteral("test hand-back"));
            QTRY_VERIFY(holder->state() == TransmitHolder::State::Unheld);
            QCOMPARE(controller.requestTakeTransmit().state,
                     DesktopStationController::RequestState::Pending);
        }
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        bool queueDrained = false;
        QMetaObject::invokeMethod(&window, [&queueDrained]() { queueDrained = true; },
                                  Qt::QueuedConnection);
        QTRY_VERIFY(queueDrained);
        if (change == QLatin1String("new-letter-replaces-old")) {
            QCOMPARE(selected.count(), 1);
            QCOMPARE(selected.first().first().toInt(), aId);
            QCOMPARE(model->txSliceArbiter()->txBoundSliceId(), aId);
        } else {
            QVERIFY(selected.isEmpty());
        }
        QVERIFY(mox.isEmpty());
        QVERIFY(!model->mox());
        QVERIFY(!model->isTune());
        controller.stop();
    }

    // TX badge take (JJ's ruling, 2026-09-30), case 2 on the hosting
    // desktop: the badge of a slice this window controls, while the phone
    // holds transmit, asks "Take transmit from iPhone?" as MOX would, and
    // the accepted take makes the slice the TX slice. A refused take and a
    // cancelled one change nothing. With nobody holding transmit the take
    // is at once. Nothing keys.
    void hostTxBadgeTakesTransmitThenMakesTheSliceTx()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        TransmitHolder* holder = server->transmitHolder();
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-tx-badge-01"));
        QVERIFY(!phone.deviceId.isEmpty());
        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        QVERIFY(holder->isHeldBy(phone.deviceId));
        TxSliceArbiter* arbiter = model->txSliceArbiter();
        QVERIFY(arbiter);
        const int boundBefore = arbiter->txBoundSliceId();
        const int target = boundBefore == bId ? aId : bId;
        const int other = target == aId ? bId : aId;
        VfoWidget* flag = flagFor(window, target);
        QVERIFY(flag);
        auto* badge = flag->findChild<QPushButton*>(QStringLiteral("VfoTxBadge"));
        QVERIFY(badge);
        QTRY_VERIFY(badge->isEnabled());
        QCOMPARE(badge->toolTip(),
                 QStringLiteral("Take transmit from iPhone and make this the TX slice"));
        QVERIFY(!flag->txSliceShown());

        // Refused (transmit is changing hands): nothing changes, and the
        // refusal is shown.
        holder->runWithKeyingBlocked([badge] { badge->click(); });
        QVERIFY(window.findChild<TakeTransmitDialog*>() == nullptr);
        QCOMPARE(toastsSaying(window, TxRefusals::changingHands().text), 1);
        QVERIFY(holder->isHeldBy(phone.deviceId));
        QCOMPARE(arbiter->txBoundSliceId(), boundBefore);

        // Cancelled: nothing changes.
        badge->click();
        TakeTransmitDialog* question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QCOMPARE(question->questionLabel()->text(), QStringLiteral("Take transmit from iPhone?"));
        QPointer<TakeTransmitDialog> cancelled(question);
        question->cancelButton()->click();
        QTRY_VERIFY(cancelled.isNull());
        QVERIFY(holder->isHeldBy(phone.deviceId));
        QCOMPARE(arbiter->txBoundSliceId(), boundBefore);
        QVERIFY(badge->isEnabled());

        // Taken: transmit is here and this slice is the TX slice.
        badge->click();
        question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QPointer<TakeTransmitDialog> taken(question);
        question->takeButton()->click();
        QTRY_VERIFY(taken.isNull());
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        QTRY_COMPARE(arbiter->txBoundSliceId(), target);
        QTRY_VERIFY(flag->txSliceShown());
        QVERIFY(!model->mox());
        QVERIFY(!model->isTune());
        QVERIFY(badge->isEnabled());
        QCOMPARE(badge->toolTip(), QStringLiteral("Indicates this slice is the TX slice"));

        // Nobody holds transmit: the other slice's badge takes it at once.
        holder->release(SliceOwnership::stationDevice(), QStringLiteral("test hand-back"));
        QTRY_VERIFY(holder->state() == TransmitHolder::State::Unheld);
        VfoWidget* otherFlag = flagFor(window, other);
        QVERIFY(otherFlag);
        auto* otherBadge = otherFlag->findChild<QPushButton*>(QStringLiteral("VfoTxBadge"));
        QVERIFY(otherBadge);
        QTRY_VERIFY(otherBadge->isEnabled());
        QCOMPARE(otherBadge->toolTip(), QStringLiteral("Take transmit and make this the TX slice"));
        otherBadge->click();
        QVERIFY(window.findChild<TakeTransmitDialog*>() == nullptr);
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        QTRY_COMPARE(arbiter->txBoundSliceId(), other);
        QTRY_VERIFY(otherFlag->txSliceShown());
        QVERIFY(!flag->txSliceShown());
        QVERIFY(!model->mox());
        QVERIFY(!model->isTune());

        // Case 1 as before: holding transmit, a click moves it.
        badge->click();
        QTRY_COMPARE(arbiter->txBoundSliceId(), target);
        QVERIFY(!model->mox());
        controller.stop();
    }

    // TX badge take, case 3 on the hosting desktop: the badge of a slice
    // the phone controls (this window listens) takes the slice, then asks
    // for transmit, and ends with this flag the TX flag. While the slice is
    // on the air it is held with the Core's words, and a take the Core
    // refuses there changes nothing. The phone has another slice, so it
    // keeps transmit when it loses this one (ruling Q8) and the transmit
    // question is asked; cancelled, the slice stays taken and transmit
    // stays with the phone.
    void hostTxBadgeOnAListenedSliceTakesTheSliceThenTransmit()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        const int cId = model->addSlice(QStringLiteral("pan-0"));
        QVERIFY(aId >= 0 && cId >= 0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        TransmitHolder* holder = server->transmitHolder();
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-tx-badge-02"));
        QVERIFY(!phone.deviceId.isEmpty());
        SliceOwnership* ownership = model->sliceOwnership();
        const QByteArray station = SliceOwnership::stationDevice();
        ownership->setOwner(bId, phone.deviceId);
        ownership->setOwner(cId, phone.deviceId);
        VfoWidget* flag = flagFor(window, bId);
        QVERIFY(flag);
        QVERIFY(flag->isListening());
        auto* badge = flag->findChild<QPushButton*>(QStringLiteral("VfoTxBadge"));
        QVERIFY(badge);
        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        QTRY_VERIFY(badge->isEnabled());
        QCOMPARE(badge->toolTip(),
                 QStringLiteral("Take control of this slice, then take transmit from iPhone"));

        // The phone on the air on B: held with the Core's on-air words.
        TxSliceArbiter* arbiter = model->txSliceArbiter();
        QVERIFY(arbiter);
        holder->setKeyed(true);
        if (arbiter->txBoundSliceId() != bId) {
            QVERIFY(arbiter->requestHandoff(bId, phone.deviceId));
        }
        QVERIFY(server->sliceOnAir(bId));
        const QString onAirWords =
            QStringLiteral("Slice %1 is transmitting. Take control once it stops.")
                .arg(QChar(QLatin1Char('A').unicode() + bId));
        QTRY_VERIFY(!badge->isEnabled());
        QCOMPARE(badge->toolTip(), onAirWords);
        QVERIFY(flag->txSliceShown());

        // A click the Core refuses on the air (an offer a moment old):
        // nothing changes, and the refusal is shown in its words.
        VfoWidget::TxBadgeOffer stale;
        stale.offered = true;
        stale.toolTip = QStringLiteral("Take control of this slice, then take transmit from iPhone");
        flag->setTxBadgeOffer(stale);
        flag->simulateTxBadgeClick();
        QCOMPARE(ownership->mark(bId).owner, phone.deviceId);
        QVERIFY(holder->isHeldBy(phone.deviceId));
        QVERIFY(window.findChild<TakeTransmitDialog*>() == nullptr);
        QTRY_COMPARE(toastsSaying(window, onAirWords), 1);
        holder->setKeyed(false);
        QVERIFY(!server->sliceOnAir(bId));
        QTRY_VERIFY(badge->isEnabled());
        QCOMPARE(badge->toolTip(),
                 QStringLiteral("Take control of this slice, then take transmit from iPhone"));

        // The slice is taken at once; the transmit question follows.
        // Cancelled: this window controls B, the phone keeps transmit.
        badge->click();
        QTRY_COMPARE(ownership->mark(bId).owner, station);
        // The phone's transmit moved to its other slice (ruling Q8).
        QVERIFY(holder->isHeldBy(phone.deviceId));
        QCOMPARE(arbiter->txBoundSliceId(), cId);
        TakeTransmitDialog* question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QCOMPARE(question->questionLabel()->text(), QStringLiteral("Take transmit from iPhone?"));
        QPointer<TakeTransmitDialog> cancelled(question);
        question->cancelButton()->click();
        QTRY_VERIFY(cancelled.isNull());
        QVERIFY(holder->isHeldBy(phone.deviceId));
        QTRY_VERIFY(!flag->isListening());
        QVERIFY(!flag->txSliceShown());
        // Now case 2 for this flag.
        QTRY_COMPARE(badge->toolTip(),
                     QStringLiteral("Take transmit from iPhone and make this the TX slice"));
        QVERIFY(badge->isEnabled());

        // Give the slice back to the phone and take both in one tap.
        ownership->setOwner(bId, phone.deviceId);
        QTRY_VERIFY(flag->isListening());
        QTRY_VERIFY(badge->isEnabled());
        badge->click();
        QTRY_COMPARE(ownership->mark(bId).owner, station);
        question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QPointer<TakeTransmitDialog> taken(question);
        question->takeButton()->click();
        QTRY_VERIFY(taken.isNull());
        QTRY_VERIFY(holder->isHeldBy(station));
        QTRY_COMPARE(arbiter->txBoundSliceId(), bId);
        QTRY_VERIFY(flag->txSliceShown());
        QVERIFY(!model->mox());
        QVERIFY(!model->isTune());
        controller.stop();
    }

    // TX badge take fix round 1: only the badge's own take makes its slice
    // the TX slice. A keyed holder is unkeyed and taken over through the
    // badge. A take the Core does not assign (MOX read on past the wait,
    // stopNotConfirmed) and a take cut off by hosting stopping leave
    // nothing pending, so a later grant of transmit selects no slice.
    // Nothing keys: MOX is read as on through the holder's hook only.
    void hostTxBadgeTakeEndsWithNothingPending()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        const int aId = model->addSlice(QStringLiteral("pan-0"));
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        QVERIFY(aId >= 0 && bId >= 0);
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        TransmitHolder* holder = server->transmitHolder();
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-tx-badge-04"));
        QVERIFY(!phone.deviceId.isEmpty());
        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        TxSliceArbiter* arbiter = model->txSliceArbiter();
        QVERIFY(arbiter);
        VfoWidget* flagA = flagFor(window, aId);
        VfoWidget* flagB = flagFor(window, bId);
        QVERIFY(flagA && flagB);
        auto* badgeA = flagA->findChild<QPushButton*>(QStringLiteral("VfoTxBadge"));
        auto* badgeB = flagB->findChild<QPushButton*>(QStringLiteral("VfoTxBadge"));
        QVERIFY(badgeA && badgeB);
        const QByteArray station = SliceOwnership::stationDevice();

        // The phone on the air: the badge's question unkeys it and takes
        // over, and B is the TX slice.
        holder->setKeyed(true);
        QTRY_VERIFY(badgeB->isEnabled());
        badgeB->click();
        TakeTransmitDialog* question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QCOMPARE(question->takeButton()->text(), QStringLiteral("Unkey and take over"));
        QPointer<TakeTransmitDialog> unkeyed(question);
        question->takeButton()->click();
        QTRY_VERIFY(unkeyed.isNull());
        QTRY_VERIFY(holder->isHeldBy(station));
        QTRY_COMPARE(arbiter->txBoundSliceId(), bId);
        QTRY_VERIFY(flagB->txSliceShown());
        QCOMPARE(controller.takeInFlight(), quint64(0));
        QVERIFY(!model->mox());
        QVERIFY(!model->isTune());

        // Back to the phone.
        const auto phoneHolds = [&]() {
            holder->release(station, QStringLiteral("test hand-back"));
            return QTest::qWaitFor([holder] {
                       return holder->state() == TransmitHolder::State::Unheld;
                   })
                && holder->askKey(key).verdict == KeyingVerdict::Admit
                && holder->isHeldBy(phone.deviceId);
        };
        QVERIFY(phoneHolds());

        // Not assigned: MOX reads on past the wait, so the Core does not
        // confirm the stop and the take ends with transmit unheld.
        const TransmitHolder::Hooks saved = holder->hooks();
        bool moxReadsOn = true;
        TransmitHolder::Hooks forced = saved;
        forced.moxOn = [&moxReadsOn]() { return moxReadsOn; };
        holder->setHooks(forced);
        QTRY_VERIFY(badgeA->isEnabled());
        badgeA->click();
        question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QPointer<TakeTransmitDialog> notConfirmed(question);
        question->takeButton()->click();
        QTRY_VERIFY(notConfirmed.isNull());
        QTRY_VERIFY_WITH_TIMEOUT(controller.takeInFlight() == 0,
                                 TransmitHolder::kMoxOffWaitMs + 3000);
        QVERIFY(!holder->isHeldBy(station));
        // While the Core refuses a take for now, the badge is held with
        // its words.
        QTRY_VERIFY(!badgeA->isEnabled());
        QCOMPARE(badgeA->toolTip(), TxRefusals::stopNotConfirmed().text);
        moxReadsOn = false;
        holder->setHooks(saved);
        holder->onMoxReading(false);
        QTRY_VERIFY(badgeA->isEnabled());
        QCOMPARE(badgeA->toolTip(), QStringLiteral("Take transmit and make this the TX slice"));
        // A later grant of transmit to this window selects no slice.
        QSignalSpy selected(model, &RadioModel::txSliceSelected);
        QCOMPARE(controller.requestTakeTransmit().state,
                 DesktopStationController::RequestState::Pending);
        QTRY_VERIFY(holder->isHeldBy(station));
        QTest::qWait(300);
        QVERIFY(selected.isEmpty());
        QVERIFY(!model->mox());

        // Hosting stops with the question open: nothing is left for a
        // later host's grant.
        QVERIFY(phoneHolds());
        QTRY_VERIFY(badgeA->isEnabled());
        badgeA->click();
        question = window.findChild<TakeTransmitDialog*>();
        QVERIFY(question);
        QPointer<TakeTransmitDialog> open(question);
        controller.stop();
        QTRY_VERIFY(open.isNull() || !open->isVisible());
        QTemporaryDir directory2;
        QVERIFY(directory2.isValid());
        AppSettings settings2(directory2.filePath(QStringLiteral("station.settings")));
        DesktopStationController controller2(model, optionsFor(settings2, directory2.path()));
        window.setDesktopStationController(&controller2);
        QVERIFY(controller2.start(true));
        selected.clear();
        QCOMPARE(controller2.requestTakeTransmit().state,
                 DesktopStationController::RequestState::Pending);
        QTRY_VERIFY(controller2.server()->transmitHolder()->isHeldBy(station));
        QTest::qWait(300);
        QVERIFY(selected.isEmpty());
        QVERIFY(!model->mox());
        controller2.stop();
    }

    // TX badge take, case 3 with nothing more to ask: with transmit
    // already here, the slice take alone; and when the phone holds transmit
    // on the one slice it has, the take of that slice frees transmit
    // (ruling Q8), so it is taken at once. Either way one tap ends with
    // this flag the TX flag and no transmit question.
    void hostTxBadgeOnAListenedSliceAsksOnlyWhatItMust()
    {
        if (!QSslSocket::supportsSsl()) { QSKIP("Qt reports no working TLS backend."); }
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        AppSettings settings(directory.filePath(QStringLiteral("station.settings")));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        RadioModel* model = window.radioModel();
        model->setBoardForTest(HPSDRHW::Saturn);
        model->configureStreamPool(5, 5, 192000);
        model->setConnectionStateForTest(ConnectionState::Connected);
        QVERIFY(model->addSlice(QStringLiteral("pan-0")) >= 0);
        const int bId = model->addSlice(QStringLiteral("pan-0"));
        DesktopStationController controller(model, optionsFor(settings, directory.path()));
        window.setDesktopStationController(&controller);
        QVERIFY(controller.start(true));
        StationServer* server = controller.server();
        QVERIFY(server);
        TransmitHolder* holder = server->transmitHolder();
        QCOMPARE(controller.requestTakeTransmit().state,
                 DesktopStationController::RequestState::Pending);
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        QVERIFY(!model->mox());
        QObject phoneSession;
        const DeviceSessionRegistry::Entry phone =
            admitPhone(*server, phoneSession, QByteArrayLiteral("phone-device-id-for-tx-badge-03"));
        QVERIFY(!phone.deviceId.isEmpty());
        SliceOwnership* ownership = model->sliceOwnership();
        ownership->setOwner(bId, phone.deviceId);
        VfoWidget* flag = flagFor(window, bId);
        QVERIFY(flag && flag->isListening());
        auto* badge = flag->findChild<QPushButton*>(QStringLiteral("VfoTxBadge"));
        QVERIFY(badge);
        QTRY_VERIFY(badge->isEnabled());
        QCOMPARE(badge->toolTip(),
                 QStringLiteral("Take control of this slice and make it the TX slice"));
        badge->click();
        QTRY_COMPARE(ownership->mark(bId).owner, SliceOwnership::stationDevice());
        QVERIFY(window.findChild<TakeTransmitDialog*>() == nullptr);
        QTRY_COMPARE(model->txSliceArbiter()->txBoundSliceId(), bId);
        QTRY_VERIFY(flag->txSliceShown());
        QVERIFY(!model->mox());
        QVERIFY(!model->isTune());

        // The phone holds transmit on B, its only slice.
        holder->release(SliceOwnership::stationDevice(), QStringLiteral("test hand-back"));
        QTRY_VERIFY(holder->state() == TransmitHolder::State::Unheld);
        ownership->setOwner(bId, phone.deviceId);
        QTRY_VERIFY(flag->isListening());
        TransmitHolder::KeyRequest key;
        key.deviceId = phone.deviceId;
        QCOMPARE(holder->askKey(key).verdict, KeyingVerdict::Admit);
        TxSliceArbiter* arbiter = model->txSliceArbiter();
        if (arbiter->txBoundSliceId() != bId) {
            QVERIFY(arbiter->requestHandoff(bId, phone.deviceId));
        }
        QTRY_VERIFY(badge->isEnabled());
        QCOMPARE(badge->toolTip(),
                 QStringLiteral("Take control of this slice, then take transmit from iPhone"));
        badge->click();
        QTRY_COMPARE(ownership->mark(bId).owner, SliceOwnership::stationDevice());
        QVERIFY(window.findChild<TakeTransmitDialog*>() == nullptr);
        QTRY_VERIFY(holder->isHeldBy(SliceOwnership::stationDevice()));
        QTRY_COMPARE(arbiter->txBoundSliceId(), bId);
        QTRY_VERIFY(flag->txSliceShown());
        QVERIFY(!model->mox());
        QVERIFY(!model->isTune());
        controller.stop();
    }

private:
    QString m_isolatedSettingsPath;
};

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setAttribute(Qt::AA_Use96Dpi, true);
    TstDesktopStationWindow test;
    QTEST_SET_MAIN_SOURCE_PATH
    // 95 s by itself at load 18 to 28, every case a hosting window of its
    // own at about 2 s (one with eight rows 16 s), and past ctest's 120 s
    // in a loaded run with every case still passing. Nine groups run as
    // their own ctest entries, tst_desktop_station_window_host, _listen,
    // _keying, _layout, _wideband, _placed, _select, _pending and _badges
    // (tests/CMakeLists.txt), 6 to 11 s each run two at a time at load 10
    // to 18; the rest as tst_desktop_station_window (9 s). _layout alone
    // took 53 to 115 s on GitHub's Linux runner and once ran past 120 s
    // (PR 809), so its wideband flag cases are _wideband (2026-11-25).
    // _keying took 107 and 110 s there on 2026-12-29, so half of it is
    // _keying2. The limit is not raised.
    const std::optional<QStringList> arguments = NereusSDR::TestFunctionGroups::arguments(
        test.metaObject(), app.arguments(), "NEREUS_DESKTOP_STATION_WINDOW_GROUP",
        {{QStringLiteral("host"),
          {QStringLiteral("hostModeOwnFlagsAndDetach"),
           QStringLiteral("hostShowsOtherDeviceAsForeignMarker"),
           QStringLiteral("hostTakeItBackCardStaysWhileItMayBeTriedAgain"),
           QStringLiteral("hostTakeItBackCardGoesAfterThePhoneReleases"),
           QStringLiteral("closingTheHostCardForgetsItsTakeBack")}},
         {QStringLiteral("listen"),
          {QStringLiteral("hostListensToAnotherDevicesSlice"),
           QStringLiteral("hostAudioToolsFollowReceiverControl"),
           QStringLiteral("hostRxAppletFollowsAListenedTab"),
           QStringLiteral("hostContainerOnAListenedSliceRefusesMute"),
           QStringLiteral("hostTabFallbackReachesAListenedSlice")}},
         {QStringLiteral("keying"),
          {QStringLiteral("appletAndContainerAskWithoutOptimisticKey"),
           QStringLiteral("hostTuneReleasePressClearsTheButton"),
           QStringLiteral("hostPanelTuneConsent")}},
         {QStringLiteral("keying2"),
          {QStringLiteral("hostPanelLostAtTuneAcceptance"),
           QStringLiteral("hostTwoToneAsksTheTakeQuestion"),
           QStringLiteral("hostVoxFollowsTheTransmitHolder")}},
         {QStringLiteral("layout"),
          {QStringLiteral("layoutChangeKeepsListeningToASliceOnARemainingPan"),
           QStringLiteral("aWingClickNeverRetunesAnotherDevicesSlice"),
           QStringLiteral("aWingClickNeverRetunesAListenedSlice"),
           QStringLiteral("aWingClickRetunesThisWindowsOwnSliceWhileHosting"),
           QStringLiteral("aRevealStillCentresThePanItOpensOnTheSlice"),
           QStringLiteral("aRevealGrowDocksASliceKeyedToThePanItMakes"),
           QStringLiteral("aPlacedListenedSliceIsNeverTheRemainingPansActiveSlice"),
           QStringLiteral("aListenedSliceWhosePanIsGoneKeepsItsOwnShift")}},
         {QStringLiteral("wideband"),
          {QStringLiteral("aPanNothingPicksAStreamForKeepsTheRateOfTheStreamItCarries"),
           QStringLiteral("aPanNothingPicksAStreamForDoesNotRaiseWidebandForThatSlice"),
           QStringLiteral("aSliceLeavingThisWindowDropsItsPansWidebandFlag"),
           QStringLiteral("aSliceReturningToThisWindowRaisesItsPansWidebandFlagAgain"),
           QStringLiteral("aWindowLosingControlButStillListeningDropsTheFlagAndRaisesItOnReturn"),
           QStringLiteral("aListeningWindowKeepsItsWideSpanWithNoFlag"),
           QStringLiteral("hostingEndingRaisesAHeldDownWidebandFlag"),
           QStringLiteral("aMarkerOnlySliceNeverRaisesWideband"),
           QStringLiteral("takingAMarkerOnlySliceRaisesItsPansWidebandFlag"),
           QStringLiteral("takingAMarkerOnlySliceNobodyControlsRaisesItsPansWidebandFlag"),
           QStringLiteral("quittingWhileHostingDoesNotRaiseAHeldDownWidebandFlag")}},
         {QStringLiteral("placed"),
          {QStringLiteral("aPlacedListenedSliceTunedByItsControllerKeepsItsShiftAndThePansView"),
           QStringLiteral("aPlacedListenedSlicesEdgeMarkerStaysWhileTheOperatorTunes"),
           QStringLiteral("aPlacedListenedSliceNeverScrollsAPanWithCtunOff"),
           QStringLiteral("aPlacedListenedSliceChangingStreamLeavesNoStaleWindow")}},
         {QStringLiteral("select"),
          {QStringLiteral("listeningToAnUnseenSliceGrowsTheMainWindow"),
           QStringLiteral("selectingASliceInAFloatingPanBringsItForward"),
           QStringLiteral("selectingASliceLetterTakesItsPanToTheSlice"),
           QStringLiteral("choosingASlicesRowInTheBottomChooserShowsTheSlice"),
           QStringLiteral("panBackgroundClickNeverChangesTheSlice")}},
         {QStringLiteral("pending"),
          {QStringLiteral("hostTxLetterPendingTargetMustStillBeTheSameControlledSlice")}},
         {QStringLiteral("badges"),
          {QStringLiteral("hostTxLettersTakeTransmitThenSelectWithoutKeying"),
           QStringLiteral("hostTxBadgeTakesTransmitThenMakesTheSliceTx"),
           QStringLiteral("hostTxBadgeOnAListenedSliceTakesTheSliceThenTransmit"),
           QStringLiteral("hostTxBadgeTakeEndsWithNothingPending"),
           QStringLiteral("hostTxBadgeOnAListenedSliceAsksOnlyWhatItMust")}}});
    return arguments ? QTest::qExec(&test, *arguments) : 1;
}

#include "tst_desktop_station_window.moc"
