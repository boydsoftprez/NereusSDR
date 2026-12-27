// no-port-check: NereusSDR-original regression for the transmit audio meters across a reconnect.
// Modification history (NereusSDR):
//   2026-12-24 - Created: the meters were bound to the session's first TX
//                channel only, so the LEVELER, ALC and MIC meters stayed
//                blank after the radio dropped and came back. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//
// The real MainWindow against the loopback P1 fake. No radio, sound device
// or transmit keying: the poller is put in its transmit state directly.
#include <QtTest/QtTest>
#include <QLoggingCategory>
#include <QSignalSpy>
#include <chrono>
#include <memory>

#include "core/AudioEngine.h"
#include "core/ConnectionState.h"
#include "core/RadioDiscovery.h"
#include "core/TxChannel.h"
#include "core/WdspEngine.h"
#include "fakes/FakeAudioBus.h"
#include "fakes/NoCaptureHelper.h"
#include "fakes/P1FakeRadio.h"
#include "fakes/RemoteWindowHarness.h"
#include "gui/MainWindow.h"
#include "gui/meters/MeterPoller.h"
#include "models/RadioModel.h"

using namespace NereusSDR;
using NereusSDR::Test::P1FakeRadio;
using NereusSDR::Test::RemoteWindowHarness;

namespace {

void installFakeAudio(AudioEngine& engine)
{
    AudioFormat format;
    format.sampleRate = 48000;
    format.channels = 2;
    format.sample = AudioFormat::Sample::Float32;
    auto speakers = std::make_unique<FakeAudioBus>(QStringLiteral("Fake speakers"));
    auto txInput = std::make_unique<FakeAudioBus>(QStringLiteral("Fake TX input"));
    speakers->open(format);
    txInput->open(format);
    engine.setSpeakersBusForTest(std::move(speakers));
    engine.setTxInputBusForTest(std::move(txInput));
}

// The poller hands a MIC reading out only while it holds a TX channel.
bool micReadingArrives(MeterPoller& poller)
{
    QSignalSpy readings(&poller, &MeterPoller::txMeterReading);
    return QTest::qWaitFor([&readings]() {
        for (const QList<QVariant>& reading : std::as_const(readings)) {
            if (reading.at(0).toInt() == MeterBinding::TxMic) { return true; }
        }
        return false;
    }, 3000);
}

} // namespace

class TstTxMetersReconnect : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
        QVERIFY(RemoteWindowHarness::useIsolatedProfile(QStringLiteral("tx-meters-reconnect")));
        qApp->setStyle(QStringLiteral("Fusion"));
        RadioDiscovery::clearHoldOffForTest();
        RadioDiscovery discovery;
        discovery.holdOffScans(std::chrono::minutes{30});
    }

    void transmitMetersReadAfterEveryConnect()
    {
#ifndef HAVE_WDSP
        QSKIP("Requires a real WDSP TX channel");
#else
        P1FakeRadio fake;
        fake.start();
        RadioInfo info;
        info.address = fake.localAddress();
        info.port = fake.localPort();
        info.boardType = HPSDRHW::HermesLite;
        info.protocol = ProtocolVersion::Protocol1;
        info.macAddress = QStringLiteral("aa:bb:cc:11:22:33");
        info.firmwareVersion = 72;
        info.name = QStringLiteral("Meter reconnect fake");

        auto window = std::make_unique<MainWindow>(RemoteStationOptions{}, nullptr,
                                                   MainWindow::ConnectionStartup::Deferred);
        RadioModel* const model = window->radioModel();
        auto* const poller = window->findChild<MeterPoller*>();
        QVERIFY(model);
        QVERIFY(poller);
        model->audioEngine()->setStartInitializerForTest(installFakeAudio);
        // As in the app: WDSP starts from the event loop, and the connect
        // waits for it. (setSynchronousInitForTest is named here so CMake gives
        // this test the shared FFTW plans; without them it takes a minute.)
        model->wdspEngine()->setSynchronousInitForTest(false);
        model->wdspEngine()->setDeferredInitForTest(true);
        Test::useNoCaptureHelper(*model);
        // The window's own pass after WDSP starts may run before or after the
        // connect builds its TX channel, by platform and by what turns the
        // event loop meanwhile. Turn it here, so that pass always comes first.
        connect(model->wdspEngine(), &WdspEngine::initializedChanged, window.get(),
                [] { QCoreApplication::processEvents(); });

        for (int connect = 1; connect <= 3; ++connect) {
            RadioDiscovery::clearHoldOffForTest();
            model->connectToRadio(info);
            QTRY_COMPARE_WITH_TIMEOUT(model->connectionState(), ConnectionState::Connected, 10000);
            QTRY_VERIFY_WITH_TIMEOUT(model->txChannel() != nullptr, 10000);
            QVERIFY(model->waitForTransmitLaneForTest(60000));

            poller->setInTx(true);
            QVERIFY2(micReadingArrives(*poller),
                     qPrintable(QStringLiteral("no transmit reading after connect %1").arg(connect)));
            poller->setInTx(false);

            QSignalSpy channelChanged(model, &RadioModel::txChannelChanged);
            model->disconnectFromRadio();
            QTRY_VERIFY_WITH_TIMEOUT(model->txChannel() == nullptr, 10000);
            QCOMPARE(channelChanged.count(), 1);
            QCOMPARE(channelChanged.at(0).at(0).value<TxChannel*>(), nullptr);
        }
#endif
    }
};

QTEST_MAIN(TstTxMetersReconnect)
#include "tst_tx_meters_reconnect.moc"
