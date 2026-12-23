// no-port-check: NereusSDR-original test.
// =================================================================
// tests/tst_accessory_transverter_band.cpp  (NereusSDR)
// =================================================================
// The 4O3A amplifier and tuner keep the last ordinary band while the transmit
// slice is on a transverter, and follow again when it leaves.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): created. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>

#include "core/AppSettings.h"
#include "core/PgxlConnection.h"
#include "core/SmartSdrApiListener.h"
#include "core/UnbuiltFeatureList.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransverterTable.h"

using namespace NereusSDR;

namespace {

constexpr int kWireMs = 3000;
// Long enough for the band timer and a frame on the loopback wire.
constexpr int kQuietMs = 600;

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

// What one end of a socket has read so far.
struct Lines {
    QByteArray bytes;
    void take(QTcpSocket* socket) { bytes += socket->readAll(); }
    bool have(const QByteArray& text) const { return bytes.contains(text); }
};

} // namespace

class TestAccessoryTransverterBand : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        AppSettings::instance().setValue(QStringLiteral("PeripheralsMigrationDone"),
                                         QStringLiteral("True"));
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    }
    void cleanup()
    {
        UnbuiltFeatures::resetForTest();
        AppSettings::instance().clear();
    }

    void theAmplifierAndTunerKeepTheLastOrdinaryBand()
    {
        QTcpServer amp;
        QVERIFY(amp.listen(QHostAddress::LocalHost, 0));
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Saturn);
        RadioInfo radio;
        radio.macAddress = QStringLiteral("aa:bb:cc:dd:ee:71");
        model.setLastRadioInfoForTest(radio);
        model.setConnectionStateForTest(ConnectionState::Connected);
        model.configureStreamPool(5, 5, 192000);
        model.smartSdrListener()->setListenEndpointForTesting(QHostAddress::LocalHost, 0);
        model.setPeripheralValue(QStringLiteral("FourO3A_Enabled"), QStringLiteral("True"));
        SliceModel* const slice = model.sliceById(model.addSlice());
        QVERIFY(slice != nullptr);
        QCOMPARE(model.txBoundSlice(), slice);
        slice->setFrequency(14200000.0);
        QVERIFY(model.transverterTable().setSlot(
            0, transverter(QStringLiteral("144H"), 144.0, 116.0)));

        // The tuner's side: a client of the listener.
        SmartSdrApiListener* const listener = model.smartSdrListener();
        if (!listener->isListening()) { QVERIFY(listener->start(QHostAddress::LocalHost, 0)); }
        QTcpSocket tuner;
        tuner.connectToHost(QHostAddress::LocalHost, listener->serverPort());
        QVERIFY(tuner.waitForConnected(kWireMs));
        Lines heard;
        const auto tunerHas = [&](const QByteArray& text) {
            return QTest::qWaitFor([&] { heard.take(&tuner); return heard.have(text); }, kWireMs);
        };

        // The amplifier's side: connected and paired.
        PgxlConnection* const pgxl = model.pgxlConnection();
        pgxl->connectToPgxl(QStringLiteral("127.0.0.1"), amp.serverPort());
        QVERIFY(QTest::qWaitFor([&] { return amp.hasPendingConnections(); }, kWireMs));
        QTcpSocket* const peer = amp.nextPendingConnection();
        peer->write("V3.8.9\n");
        Lines sent;
        QRegularExpressionMatch pairing;
        QVERIFY(QTest::qWaitFor([&] {
            sent.take(peer);
            pairing = QRegularExpression(QStringLiteral("C(\\d+)\\|flexradio ampslice=\\S+ serial=\\S+ txant"))
                          .match(QString::fromUtf8(sent.bytes));
            return pairing.hasMatch();
        }, kWireMs));
        peer->write(QStringLiteral("R%1|0|\n").arg(pairing.captured(1)).toUtf8());
        const auto ampHas = [&](const QByteArray& text) {
            return QTest::qWaitFor([&] { sent.take(peer); return sent.have(text); }, kWireMs);
        };
        QVERIFY(ampHas("band=14200000"));

        slice->setFrequency(14210000.0);
        QVERIFY(tunerHas("RF_frequency=14.21"));
        QVERIFY(ampHas("band=14210000"));

        // On 144H, whose IF is 10 m: neither is told anything.
        sent.bytes.clear();
        heard.bytes.clear();
        model.onBandButtonClicked(slice, Band::VHF0);
        QCOMPARE(slice->band(), Band::VHF0);
        slice->setFrequency(144250000.0);
        slice->setFrequency(144260000.0);
        QTest::qWait(kQuietMs);
        sent.take(peer);
        heard.take(&tuner);
        QVERIFY2(!sent.have(" band="), sent.bytes.constData());
        QVERIFY2(!heard.have("RF_frequency=144") && !heard.have("RF_frequency=28"),
                 heard.bytes.constData());

        // Back on 20 m.
        sent.bytes.clear();
        heard.bytes.clear();
        model.onBandButtonClicked(slice, Band::Band20m);
        QCOMPARE(slice->band(), Band::Band20m);
        slice->setFrequency(14220000.0);
        QVERIFY(ampHas("band=14220000"));
        QVERIFY(tunerHas("RF_frequency=14.22"));
    }
};

QTEST_MAIN(TestAccessoryTransverterBand)
#include "tst_accessory_transverter_band.moc"
