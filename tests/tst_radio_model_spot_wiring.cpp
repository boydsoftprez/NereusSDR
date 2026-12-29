// =================================================================
// tests/tst_radio_model_spot_wiring.cpp  (NereusSDR)
// =================================================================
//
// Phase 3J-2 Task H2: verifies that RadioModel owns the seven spot
// ingest clients (DxCluster + RBN + WSJT-X + SpotCollector + POTA +
// FreeDV Reporter + PSK Reporter), the three view models (SpotModel +
// FreeDVStationModel + RxDecodeModel), and the DxccColorProvider, and
// that each client's spotReceived(DxSpot) signal lands in
// SpotModel::applySpotStatus via the per-source adapter slot.
//
// The full RadioModel::wireConnectionSignals() flow normally happens
// inside connectToRadio() with a real network thread. For this unit
// test we exercise only the spot-wiring path which is built in the
// RadioModel constructor (no live radio required).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-05-11 - Original implementation for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted authoring via Anthropic
//                 Claude Code.
// =================================================================

// no-port-check: NereusSDR-original test file.

#include <QtTest/QtTest>
#include <QSignalSpy>

#include "models/RadioModel.h"
#include "fakes/WsjtxPackets.h"
#include "models/SpotModel.h"
#include "models/SpotModeResolver.h"
#include "models/FreeDVStationModel.h"
#include "models/RxDecodeModel.h"
#include "core/DxClusterClient.h"
#include "core/WsjtxClient.h"
#include "core/SpotCollectorClient.h"
#include "core/PotaClient.h"
#include "core/FreeDVReporterClient.h"
#include "core/PskReporterClient.h"
#include "core/DxccColorProvider.h"
#include "core/DxSpot.h"
#include "core/FreeDVStation.h"
#include "core/AppSettings.h"

using namespace NereusSDR;

namespace {

// Helper: build a synthetic DxSpot for a given source label. The fields
// match the shape each real client emits on a parsed packet.
DxSpot makeSpot(const QString& source, const QString& callsign)
{
    DxSpot spot;
    spot.dxCall      = callsign;
    spot.freqMhz     = 14.250;
    spot.spotterCall = QStringLiteral("W3LPL");
    spot.comment     = QStringLiteral("FT8 strong");
    spot.utcTime     = QTime(18, 24);
    spot.source      = source;
    spot.snr         = 12;
    return spot;
}

}  // namespace

class TestRadioModelSpotWiring : public QObject {
    Q_OBJECT
private slots:

    void init()
    {
        AppSettings::instance().clear();
    }

    // ── Accessor surface ──────────────────────────────────────────────────

    void radioModelExposesSpotModelAccessor()
    {
        RadioModel model;
        QVERIFY(model.spotModel() != nullptr);
    }

    void radioModelExposesFreeDvStationModelAccessor()
    {
        RadioModel model;
        QVERIFY(model.freeDvStationModel() != nullptr);
    }

    void radioModelExposesRxDecodeModelAccessor()
    {
        RadioModel model;
        QVERIFY(model.rxDecodeModel() != nullptr);
    }

    void radioModelExposesDxccColorProviderAccessor()
    {
        RadioModel model;
        QVERIFY(model.dxccColorProvider() != nullptr);
    }

    void radioModelExposesAllSixSpotClientAccessors()
    {
        RadioModel model;
        QVERIFY(model.dxCluster()     != nullptr);
        QVERIFY(model.rbn()           != nullptr);
        QVERIFY(model.wsjtx()         != nullptr);
        QVERIFY(model.spotCollector() != nullptr);
        QVERIFY(model.pota()          != nullptr);
        QVERIFY(model.freeDvReporter()!= nullptr);
        QVERIFY(model.pskReporter()   != nullptr);

        // RBN must be a distinct DxClusterClient instance from the
        // primary DX cluster client. Same class, two configurations.
        QVERIFY(model.dxCluster() != model.rbn());
    }

    // ── Per-source adapter wiring ─────────────────────────────────────────
    //
    // Each test emits the client's spotReceived(DxSpot) signal and
    // verifies the corresponding adapter slot pushed a SpotData row
    // into the SpotModel.

    void dxClusterSpotEmitsAppliesToSpotModel()
    {
        RadioModel model;
        QSignalSpy spy(model.spotModel(), &SpotModel::spotAdded);

        emit model.dxCluster()->spotReceived(
            makeSpot(QStringLiteral("Cluster"), QStringLiteral("W1AW")));

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.spotModel()->spots().size(), 1);
        const SpotData spot = model.spotModel()->spots().first();
        QCOMPARE(spot.callsign,        QStringLiteral("W1AW"));
        QCOMPARE(spot.rxFreqMhz,       14.250);
        QCOMPARE(spot.source,          QStringLiteral("Cluster"));
        QCOMPARE(spot.spotterCallsign, QStringLiteral("W3LPL"));
    }

    void rbnSpotEmitsAppliesToSpotModel()
    {
        RadioModel model;
        QSignalSpy spy(model.spotModel(), &SpotModel::spotAdded);

        emit model.rbn()->spotReceived(
            makeSpot(QStringLiteral("RBN"), QStringLiteral("K3LR")));

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.spotModel()->spots().size(), 1);
        QCOMPARE(model.spotModel()->spots().first().source,
                 QStringLiteral("RBN"));
    }

    void wsjtxSpotEmitsAppliesToSpotModel()
    {
        RadioModel model;
        QSignalSpy spy(model.spotModel(), &SpotModel::spotAdded);

        emit model.wsjtx()->spotReceived(
            makeSpot(QStringLiteral("WSJT-X"), QStringLiteral("VK6APH")));

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.spotModel()->spots().first().source,
                 QStringLiteral("WSJT-X"));
    }

    // A decode's text does not name its mode; the spot has it from WSJT-X's
    // status. In a remote window too, which listens to its own WSJT-X.
    void wsjtxDecodeKeepsItsMode_data()
    {
        QTest::addColumn<bool>("remote");
        QTest::addColumn<double>("dialHz");
        QTest::addColumn<QString>("mode");
        QTest::addColumn<int>("clicked");
        for (const bool remote : {false, true}) {
            const char* const where = remote ? "remote" : "local";
            QTest::addRow("%s FT8 40 m", where) << remote << 7074000.0 << "FT8" << int(DSPMode::DIGU);
            QTest::addRow("%s FT4 20 m", where) << remote << 14080000.0 << "FT4" << int(DSPMode::DIGU);
            // Not in the click's table: by the band plan, as before.
            QTest::addRow("%s Q65 6 m", where) << remote << 50275000.0 << "Q65" << int(DSPMode::USB);
        }
    }
    void wsjtxDecodeKeepsItsMode()
    {
        QFETCH(bool, remote);
        QFETCH(double, dialHz);
        QFETCH(QString, mode);
        QFETCH(int, clicked);
        RadioModel model(remote ? RadioModel::Role::Remote : RadioModel::Role::Local);
        model.wsjtx()->processPacketForTest(Test::wsjtxPacket(1, [&](QDataStream& out) {
            out << quint64(dialHz);
            Test::putText(out, mode);
        }));
        model.wsjtx()->processPacketForTest(Test::wsjtxPacket(2, [](QDataStream& out) {
            out << quint8(1) << quint32(61680000) << qint32(5) << double(0.4) << quint32(1320);
            Test::putText(out, QStringLiteral("~"));
            Test::putText(out, QStringLiteral("CQ JA1MZK PM95"));
            out << quint8(0) << quint8(0);
        }));
        QCOMPARE(model.spotModel()->spots().size(), 1);
        const SpotData spot = model.spotModel()->spots().first();
        QCOMPARE(spot.mode, mode);
        const auto dsp = SpotModeResolver::dspModeForSpot(spot);
        QVERIFY(dsp.has_value());
        QCOMPARE(int(*dsp), clicked);
        QCOMPARE(model.rxDecodeModel()->decodes().first().mode, mode);
    }

    // PSK Reporter gets the mode WSJT-X named, and nothing until it has named
    // one. The client has no server here, so nothing can leave this computer.
    void wsjtxDecodeIsReportedInItsMode_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::newRow("FT8") << QStringLiteral("FT8");
        QTest::newRow("FT4") << QStringLiteral("FT4");
        QTest::newRow("no status yet") << QString();
    }
    void wsjtxDecodeIsReportedInItsMode()
    {
        QFETCH(QString, mode);
        RadioModel model;
        PskReporterClient* const psk = model.pskReporter();
        psk->setServerHost(QString());
        QVERIFY(!psk->hasServerHost());
        psk->setIdentity(QStringLiteral("Q0RX"), QStringLiteral("AA00aa"), QStringLiteral("test"));
        psk->setAutoSendIntervalSec(PskReporterClient::kReportingIntervalSec);
        QVERIFY(psk->isAutoSendActive());

        if (!mode.isEmpty()) {
            model.wsjtx()->processPacketForTest(Test::wsjtxPacket(1, [&](QDataStream& out) {
                out << quint64(14080000);
                Test::putText(out, mode);
            }));
        }
        model.wsjtx()->processPacketForTest(Test::wsjtxPacket(2, [](QDataStream& out) {
            out << quint8(1) << quint32(61680000) << qint32(5) << double(0.4) << quint32(1320);
            Test::putText(out, QStringLiteral("~"));
            Test::putText(out, QStringLiteral("CQ JA1MZK PM95"));
            out << quint8(0) << quint8(0);
        }));
        QCOMPARE(model.rxDecodeModel()->decodes().size(), 1);

        const QVector<DxSpot> queued = psk->parseDatagramForTest(psk->buildDatagramForTest());
        QCOMPARE(queued.size(), mode.isEmpty() ? 0 : 1);
        if (!mode.isEmpty()) {
            QCOMPARE(queued.first().dxCall, QStringLiteral("JA1MZK"));
            QCOMPARE(queued.first().comment, mode);  // the parser puts the mode there
        }
    }

    void wsjtxDecodeAppliesToRxDecodeModel()
    {
        RadioModel model;
        QSignalSpy spy(model.rxDecodeModel(), &RxDecodeModel::decodeAdded);

        // WsjtxClient never emits a separate decodeReceived; the
        // single spotReceived signal also feeds the RxDecodeModel
        // (NereusSDR design: WSJT-X data is "what my radio just
        // heard"). The adapter slot pushes to both sinks.
        emit model.wsjtx()->spotReceived(
            makeSpot(QStringLiteral("WSJT-X"), QStringLiteral("VK6APH")));

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.rxDecodeModel()->decodes().size(), 1);
        const RxDecode dec = model.rxDecodeModel()->decodes().first();
        QCOMPARE(dec.callsign, QStringLiteral("VK6APH"));
        QCOMPARE(dec.source,   QStringLiteral("WSJT-X"));
        QCOMPARE(dec.snr,      12);
    }

    void potaSpotAppliesToSpotModel()
    {
        RadioModel model;
        QSignalSpy spy(model.spotModel(), &SpotModel::spotAdded);

        emit model.pota()->spotReceived(
            makeSpot(QStringLiteral("POTA"), QStringLiteral("KE0PAR")));

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.spotModel()->spots().first().source,
                 QStringLiteral("POTA"));
    }

    void spotCollectorSpotAppliesToSpotModel()
    {
        RadioModel model;
        QSignalSpy spy(model.spotModel(), &SpotModel::spotAdded);

        emit model.spotCollector()->spotReceived(
            makeSpot(QStringLiteral("SpotCollector"), QStringLiteral("W2RE")));

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.spotModel()->spots().first().source,
                 QStringLiteral("SpotCollector"));
    }

    void freeDvReporterSpotAppliesToSpotModel()
    {
        RadioModel model;
        QSignalSpy spy(model.spotModel(), &SpotModel::spotAdded);

        emit model.freeDvReporter()->spotReceived(
            makeSpot(QStringLiteral("FreeDV"), QStringLiteral("AC6V")));

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.spotModel()->spots().first().source,
                 QStringLiteral("FreeDV"));
    }

    void pskReporterSpotAppliesToSpotModel()
    {
        RadioModel model;
        QSignalSpy spy(model.spotModel(), &SpotModel::spotAdded);

        emit model.pskReporter()->spotReceived(
            makeSpot(QStringLiteral("PSK"), QStringLiteral("N1MM")));

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.spotModel()->spots().first().source,
                 QStringLiteral("PSK"));
    }

    // ── FreeDV Reporter station signals ───────────────────────────────────

    void freeDvReporterStationAddedAppliesToStationModel()
    {
        RadioModel model;
        QSignalSpy spy(model.freeDvStationModel(),
                       &FreeDVStationModel::stationAdded);

        FreeDVStation info;
        info.callsign   = QStringLiteral("KK7GWY");
        info.gridSquare = QStringLiteral("CN87");
        info.txMode     = QStringLiteral("FreeDV 2020");

        emit model.freeDvReporter()->stationAdded(
            QStringLiteral("sid-001"), info);

        QCOMPARE(spy.count(), 1);
        QCOMPARE(model.freeDvStationModel()->stationCount(), 1);
        QCOMPARE(model.freeDvStationModel()
                     ->stationBySid(QStringLiteral("sid-001")).callsign,
                 QStringLiteral("KK7GWY"));
    }
};

QTEST_GUILESS_MAIN(TestRadioModelSpotWiring)
#include "tst_radio_model_spot_wiring.moc"
