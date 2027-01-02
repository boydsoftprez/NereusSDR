// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_spot_source_host.cpp  (NereusSDR)
// =================================================================
//
// Parity Task 19 (R-IOS-25, R-R3-49; the iPhone app plan's Task 21 station
// half): SpotSourceHost, the one place the spot sources start and stop.
//
//   - Each placement starts only its own sources from Auto-Connect /
//     Auto-Start: a window running its own radio every one, the Core the
//     station's (DX cluster, RBN, POTA, PSK Reporter), a remote window its
//     own WSJT-X and SpotCollector.
//   - The Core's verbs refuse in plain words (an unknown source, a
//     computer's own listener, no callsign, a cluster that is not
//     connected) and stopping a stopped source changes nothing.
//   - A remote window's station-source buttons are sent to the Core, its
//     own listeners run here, and the Core's state shows through
//     applyStationValue.
//   - A spot's record carries the fields the link names, with the mode the
//     desktop's own resolver gives it (resolvedMode, recordStreamVersion 2).
//   - The WSJT-X and SpotCollector settings are this computer's; the
//     station sources' are the Core's.
//
// No packet leaves the machine: the cluster points at 127.0.0.1 on a port
// nothing listens on, WSJT-X and SpotCollector bind loopback UDP ports,
// POTA and PSK Reporter are never started against their servers.
//
//   cmake --build build --target tst_spot_source_host
//   QT_QPA_PLATFORM=offscreen ctest --test-dir build -R '^tst_spot_source_host$' \
//       --output-on-failure
//
// =================================================================
// Modification history (NereusSDR):
//   2026-09-26: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-28: the spot record's resolvedMode (R-IOS-25). J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-06: the reporter software tag is "NereusSDR <version>".
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08: the spot record's bearingDeg (rotor control plan Task
//               4a). J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//               Code.
//   2026-10-24: Roundtable plan Task 10: Roundtable as the last station
//               source, its properties last, Roundtable/AutoStart, the
//               callsign it signs in with and the ones it refuses. J.J.
//               Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest>

#include <QMetaProperty>
#include <QSignalSpy>
#include <QTimeZone>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/DxClusterClient.h"
#include "core/PotaClient.h"
#include "core/PskReporterClient.h"
#include "core/SpotCollectorClient.h"
#include "core/SpotSourceHost.h"
#include "core/WsjtxClient.h"
#include "core/roundtable/RoundtableClient.h"
#include "core/settings/SettingsScope.h"
#include "models/Band.h"
#include "models/SpotModeResolver.h"
#include "models/SpotModel.h"

using namespace NereusSDR;

namespace {

struct Sources {
    DxClusterClient dx;
    DxClusterClient rbn;
    WsjtxClient wsjtx;
    SpotCollectorClient spotCollector;
    PotaClient pota;
    PskReporterClient psk;
    SpotModel spots;
    SpotSourceHost host{&dx, &rbn, &wsjtx, &spotCollector, &pota, &psk, &spots};
};

void setAutoStartsOnLoopback()
{
    auto& s = AppSettings::instance();
    s.setValue(QStringLiteral("DxClusterAutoConnect"), QStringLiteral("True"));
    s.setValue(QStringLiteral("DxClusterHost"), QStringLiteral("127.0.0.1"));
    s.setValue(QStringLiteral("DxClusterPort"), 18391);
    s.setValue(QStringLiteral("DxClusterCallsign"), QStringLiteral("KG4VCF"));
    s.setValue(QStringLiteral("RbnAutoConnect"), QStringLiteral("True"));
    s.setValue(QStringLiteral("RbnHost"), QStringLiteral("127.0.0.1"));
    s.setValue(QStringLiteral("RbnPort"), 18392);
    s.setValue(QStringLiteral("RbnCallsign"), QStringLiteral("KG4VCF"));
    s.setValue(QStringLiteral("WsjtxAutoStart"), QStringLiteral("True"));
    s.setValue(QStringLiteral("WsjtxAddress"), QStringLiteral("127.0.0.1"));
    s.setValue(QStringLiteral("WsjtxPort"), 28391);
    s.setValue(QStringLiteral("SpotCollectorAutoStart"), QStringLiteral("True"));
    s.setValue(QStringLiteral("SpotCollectorPort"), 28392);
}

} // namespace

class TstSpotSourceHost : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void theReporterTagIsTheProductNameAndBuildVersion()
    {
        // freedv-gui's form, "FreeDV <version>" (main.cpp:2804, 3848
        // [@a4ae053]); a remote or Spot Hub identity edit once sent
        // "NereusSDR/<version>" instead.
        QCOMPARE(SpotSourceHost::reporterVersion(),
                 QStringLiteral("NereusSDR ") + QStringLiteral(NEREUSSDR_VERSION));
    }

    void theCoreStartsOnlyTheStationSources()
    {
        setAutoStartsOnLoopback();
        Sources s;
        QSignalSpy dxError(&s.dx, &DxClusterClient::connectionError);
        QSignalSpy rbnError(&s.rbn, &DxClusterClient::connectionError);
        s.host.restoreAutoStart(SpotSourceHost::Placement::StationSources);
        QCOMPARE(s.host.state(SpotSourceHost::kDxCluster), SpotSourceHost::kConnecting);
        QTRY_VERIFY_WITH_TIMEOUT(dxError.count() > 0, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(rbnError.count() > 0, 5000);
        QCOMPARE(s.host.state(SpotSourceHost::kDxCluster), SpotSourceHost::kError);
        QVERIFY(!s.wsjtx.isListening());
        QVERIFY(!s.spotCollector.isListening());
    }

    void aRemoteWindowStartsOnlyItsOwnListeners()
    {
        setAutoStartsOnLoopback();
        Sources s;
        QSignalSpy dxError(&s.dx, &DxClusterClient::connectionError);
        s.host.restoreAutoStart(SpotSourceHost::Placement::WindowSources);
        QVERIFY(s.wsjtx.isListening());
        QVERIFY(s.spotCollector.isListening());
        QTest::qWait(300);
        QCOMPARE(dxError.count(), 0);
        QVERIFY(!s.dx.isConnected());
        QCOMPARE(s.host.state(SpotSourceHost::kDxCluster), SpotSourceHost::kOff);
    }

    void aLocalWindowStartsEverySourceAsBefore()
    {
        setAutoStartsOnLoopback();
        Sources s;
        QSignalSpy dxError(&s.dx, &DxClusterClient::connectionError);
        s.host.restoreAutoStart(SpotSourceHost::Placement::Everything);
        QVERIFY(s.wsjtx.isListening());
        QVERIFY(s.spotCollector.isListening());
        QTRY_VERIFY_WITH_TIMEOUT(dxError.count() > 0, 5000);
    }

    void theCoresVerbsRefuseInPlainWords()
    {
        Sources s;
        QString reason;
        QVERIFY(!s.host.connectSource(QStringLiteral("nowhere"), &reason));
        QCOMPARE(reason, QStringLiteral("The Core does not run that spot source."));
        QVERIFY(!s.host.connectSource(SpotSourceHost::kWsjtx, &reason));
        QCOMPARE(reason, QStringLiteral("WSJT-X and SpotCollector listen on each computer, not "
                                        "on the Core."));
        QVERIFY(!s.host.connectSource(SpotSourceHost::kDxCluster, &reason));
        QCOMPARE(reason, QStringLiteral("Enter your callsign in Spot Hub first."));
        AppSettings::instance().setValue(QStringLiteral("User/Callsign"), QStringLiteral("KG4VCF"));
        QVERIFY(!s.host.connectSource(SpotSourceHost::kPskReporter, &reason));
        QCOMPARE(reason, QStringLiteral("Enter your callsign and grid square in Spot Hub first."));
        QVERIFY(!s.host.sendCommand(SpotSourceHost::kDxCluster, QStringLiteral("sh/dx"), &reason));
        QCOMPARE(reason, QStringLiteral("The DX cluster is not connected."));
        QVERIFY(!s.host.sendCommand(SpotSourceHost::kRbn, QStringLiteral("  "), &reason));
        QCOMPARE(reason, QStringLiteral("Type a command first."));
        QVERIFY(!s.host.sendCommand(SpotSourceHost::kPota, QStringLiteral("x"), &reason));
        QCOMPARE(reason, QStringLiteral("Only the DX cluster and the Reverse Beacon Network take "
                                        "typed commands."));
        for (const QString& text :
             {QStringLiteral("The Core does not run that spot source."),
              QStringLiteral("Enter your callsign in Spot Hub first."),
              QStringLiteral("The DX cluster is not connected."),
              SpotSourceHost::readOnlyReason()}) {
            QVERIFY2(OperatorWording::isPlain(text), qPrintable(text));
        }
        // Stopping what is not running changes nothing and is taken.
        QSignalSpy changed(&s.host, &SpotSourceHost::sourcesChanged);
        QVERIFY(s.host.disconnectSource(SpotSourceHost::kPota, &reason));
        QCOMPARE(changed.count(), 0);
        QVERIFY(!s.host.disconnectSource(SpotSourceHost::kWsjtx, &reason));
    }

    void theCoreConnectsFromItsSavedSettings()
    {
        auto& settings = AppSettings::instance();
        settings.setValue(QStringLiteral("DxClusterHost"), QStringLiteral("127.0.0.1"));
        settings.setValue(QStringLiteral("DxClusterPort"), 18393);
        settings.setValue(QStringLiteral("User/Callsign"), QStringLiteral("KG4VCF"));
        Sources s;
        QSignalSpy dxError(&s.dx, &DxClusterClient::connectionError);
        QString reason;
        QVERIFY(s.host.connectSource(SpotSourceHost::kDxCluster, &reason));
        QCOMPARE(s.host.dxClusterState(), SpotSourceHost::kConnecting);
        QTRY_VERIFY_WITH_TIMEOUT(dxError.count() > 0, 5000);
        QCOMPARE(s.host.dxClusterState(), SpotSourceHost::kError);
        QVERIFY(!s.host.dxClusterText().isEmpty());
    }

    void aRemoteWindowSendsTheStationSourcesToTheCore()
    {
        Sources s;
        QStringList sent;
        s.host.setStationForwarder([&sent](const QByteArray& verb, const QString& source,
                                           const QString& text, QString* reason) {
            sent.append(QString::fromUtf8(verb) + QLatin1Char(':') + source
                        + (text.isEmpty() ? QString() : QLatin1Char(':') + text));
            if (source == SpotSourceHost::kPota) {
                *reason = QStringLiteral("Not connected to the Core.");
                return false;
            }
            return true;
        });
        QSignalSpy refused(&s.host, &SpotSourceHost::sourceRefused);
        QSignalSpy dxError(&s.dx, &DxClusterClient::connectionError);
        s.host.connectCluster(QStringLiteral("127.0.0.1"), 18394, QStringLiteral("KG4VCF"));
        s.host.connectRbn(QStringLiteral("127.0.0.1"), 18395, QStringLiteral("KG4VCF"));
        s.host.startPota(30);
        s.host.startPskReporter(QStringLiteral("KG4VCF"), QStringLiteral("EM73"));
        s.host.typeCommand(SpotSourceHost::kDxCluster, QStringLiteral("sh/dx 20"));
        s.host.disconnectCluster();
        s.host.clearAllSpots();
        QCOMPARE(sent, (QStringList{QStringLiteral("spots.connect:dxCluster"),
                                    QStringLiteral("spots.connect:rbn"),
                                    QStringLiteral("spots.connect:pota"),
                                    QStringLiteral("spots.connect:pskReporter"),
                                    QStringLiteral("spots.sendCommand:dxCluster:sh/dx 20"),
                                    QStringLiteral("spots.disconnect:dxCluster"),
                                    QStringLiteral("spots.clearAll:")}));
        QCOMPARE(refused.count(), 1);
        QCOMPARE(refused.first().at(0).toString(), SpotSourceHost::kPota);
        // Nothing dialled here.
        QTest::qWait(200);
        QCOMPARE(dxError.count(), 0);
        QVERIFY(!s.psk.isAutoSendActive());
        // This computer's own listener runs here.
        s.host.startWsjtx(QStringLiteral("127.0.0.1"), 28393);
        QVERIFY(s.wsjtx.isListening());
        QCOMPARE(s.host.state(SpotSourceHost::kWsjtx), SpotSourceHost::kConnected);

        // The Core's state, as its `spotSources` object sends it.
        QSignalSpy changed(&s.host, &SpotSourceHost::sourceChanged);
        QVERIFY(s.host.applyStationValue("dxClusterState", QStringLiteral("connected")));
        QVERIFY(s.host.applyStationValue("dxClusterText", QStringLiteral("")));
        QVERIFY(!s.host.applyStationValue("wsjtxState", QStringLiteral("connected")));
        QVERIFY(!s.host.applyStationValue("dxClusterState", 3));
        QCOMPARE(s.host.dxClusterState(), SpotSourceHost::kConnected);
        QVERIFY(s.host.isRunning(SpotSourceHost::kDxCluster));
        QCOMPARE(changed.count(), 1);
        s.host.clearStationValues();
        QCOMPARE(s.host.dxClusterState(), SpotSourceHost::kOff);
    }

    void aSpotRecordCarriesTheLinksFields()
    {
        SpotData spot;
        spot.index = 7;
        spot.callsign = QStringLiteral("JA1ABC");
        spot.rxFreqMhz = 14.025;
        spot.mode = QStringLiteral("CW");
        spot.source = QStringLiteral("Cluster");
        spot.spotterCallsign = QStringLiteral("W3LPL");
        spot.comment = QStringLiteral("big signal");
        spot.timestamp = QDateTime(QDate(2026, 9, 26), QTime(18, 24), QTimeZone::utc());
        const QJsonObject f = SpotSourceHost::spotRecordFields(spot, nullptr);
        QCOMPARE(f.keys(), (QStringList{"band", "bearingDeg", "call", "comment", "dxccColour",
                                        "dxccPriority", "frequencyHz", "mode", "resolvedMode",
                                        "source", "spotter", "timeUtc"}));
        QCOMPARE(f.value("frequencyHz").toDouble(), 14025000.0);
        QCOMPARE(f.value("call").toString(), QStringLiteral("JA1ABC"));
        QCOMPARE(f.value("timeUtc").toString(), QStringLiteral("2026-09-26T18:24:00Z"));
        QCOMPARE(f.value("band").toInt(), static_cast<int>(Band::Band20m));
        QCOMPARE(f.value("dxccColour").toString(), QString());
        QCOMPARE(f.value("dxccPriority").toInt(), 0);
        // Rotor control plan Task 4a: no cty.dat, no bearing (-1, never 0).
        QCOMPARE(f.value("bearingDeg").toDouble(), -1.0);
        QCOMPARE(f.value("resolvedMode").toInt(), static_cast<int>(DSPMode::CWU));
    }

    // Spot resolved mode (R-IOS-25, recordStreamVersion 2): the record's
    // resolvedMode is the desktop's own resolver's answer for the same spot,
    // as the slice's dspMode number, and absent when it has none.
    void aSpotRecordCarriesTheDesktopsResolvedMode_data()
    {
        QTest::addColumn<QString>("mode");
        QTest::addColumn<QString>("comment");
        QTest::addColumn<QString>("source");
        QTest::addColumn<double>("mhz");
        QTest::addColumn<int>("expected");  // -1: no resolvedMode

        const auto row = [](const char* name, const char* mode, const char* comment,
                            const char* source, double mhz, int expected) {
            QTest::newRow(name) << QString::fromLatin1(mode) << QString::fromLatin1(comment)
                                << QString::fromLatin1(source) << mhz << expected;
        };
        const auto m = [](DSPMode mode) { return static_cast<int>(mode); };
        row("explicit CW, upper", "CW", "", "Cluster", 14.025, m(DSPMode::CWU));
        row("explicit CW, lower", "CW", "", "Cluster", 7.010, m(DSPMode::CWL));
        row("comment FT8", "", "FT8 -12 dB", "PSK", 14.074, m(DSPMode::DIGU));
        row("comment RTTY last word", "", "TNX QSO RTTY", "Cluster", 14.085, m(DSPMode::DIGL));
        row("band CW segment", "", "big signal", "Cluster", 14.0699, m(DSPMode::CWU));
        // AetherSDR's band inference names DIGU for a digital segment, which
        // its radio mode table does not map: no mode, as on the desktop.
        row("band digital segment", "", "", "RBN", 14.0700, -1);
        row("band phone, upper", "", "", "POTA", 14.250, m(DSPMode::USB));
        row("band phone, lower", "", "", "POTA", 7.200, m(DSPMode::LSB));
        row("SSB below 10 MHz", "SSB", "", "POTA", 3.800, m(DSPMode::LSB));
        row("NFM is FM", "NFM", "", "Cluster", 29.600, m(DSPMode::FM));
        row("FreeDV on 160 m", "", "RADEV1", "FreeDV", 1.900, m(DSPMode::RADE_U));
        row("FreeDV on 80 m", "", "RADEV2 FN31", "FreeDV", 3.800, m(DSPMode::RADE2_U));
        row("FreeDV on 40 m", "", "", "FreeDV", 7.177, m(DSPMode::RADE_U));
        row("FreeDV explicit LSB", "LSB", "RADEV2 FN31", "FreeDV", 14.236, m(DSPMode::RADE2_L));
        row("FreeDV legacy DIGL", "DIGL", "RADEV1 FN31", "FreeDV", 7.177, m(DSPMode::RADE_L));
        row("FreeDV explicit USB", "USB", "RADE2-L FN31", "FreeDV", 7.177, m(DSPMode::RADE2_U));
        row("FreeDV explicit mode wins", "RADE-L", "RADEV2 FN31", "FreeDV", 7.177, m(DSPMode::RADE_L));
        row("FreeDV lower in report", "", "RADE2-L FN31", "FreeDV", 14.236, m(DSPMode::RADE2_L));
        row("generic RADE", "RADE", "", "Cluster", 3.800, m(DSPMode::RADE_U));
        row("generic RADE2", "rade2", "", "Cluster", 7.177, m(DSPMode::RADE2_U));
        row("explicit RADE2 lower", "RADE2-L", "", "Cluster", 14.236, m(DSPMode::RADE2_L));
        row("unrecognized mode", "RADE3", "", "Cluster", 14.236, -1);
        row("FreeDV on 20 m", "", "", "FreeDV", 14.236, m(DSPMode::RADE_U));
        row("unknown mode", "OTHR", "", "Cluster", 14.250, -1);
        row("below the bands", "", "", "Cluster", 0.500, -1);
    }

    void aSpotRecordCarriesTheDesktopsResolvedMode()
    {
        QFETCH(QString, mode);
        QFETCH(QString, comment);
        QFETCH(QString, source);
        QFETCH(double, mhz);
        QFETCH(int, expected);
        SpotData spot;
        spot.index = 3;
        spot.callsign = QStringLiteral("K1ABC");
        spot.rxFreqMhz = mhz;
        spot.txFreqMhz = mhz;
        spot.mode = mode;
        spot.comment = comment;
        spot.source = source;
        const std::optional<DSPMode> desktop = SpotModeResolver::dspModeForSpot(spot);
        QCOMPARE(desktop ? static_cast<int>(*desktop) : -1, expected);
        const QJsonObject f = SpotSourceHost::spotRecordFields(spot, nullptr);
        QCOMPARE(f.value(QStringLiteral("frequencyHz")).toInteger(), qRound64(mhz * 1.0e6));
        if (expected < 0) {
            QVERIFY(!f.contains(QStringLiteral("resolvedMode")));
        } else {
            QVERIFY(f.value(QStringLiteral("resolvedMode")).isDouble());
            QCOMPARE(f.value(QStringLiteral("resolvedMode")).toInt(), expected);
        }
    }

    // Station logbook Task 20.
    void aCommentThatNamesAParkOrASummitPutsItOnTheSpot_data()
    {
        QTest::addColumn<QString>("comment");
        QTest::addColumn<QString>("park");
        QTest::addColumn<QString>("summit");
        QTest::newRow("park") << "K1ABCD on US-0001" << "US-0001" << "";
        QTest::newRow("small letters") << "pota us-0001 cq" << "US-0001" << "";
        QTest::newRow("two parks") << "US-1234,US-5678 cq" << "US-1234,US-5678" << "";
        QTest::newRow("summit") << "SOTA W1/AM-001 5w" << "" << "W1/AM-001";
        QTest::newRow("both") << "W1/AM-001 US-0001" << "US-0001" << "W1/AM-001";
        QTest::newRow("neither") << "TNX FT8 -10 1234 EU-005 KFF-1234 B/G-0001 555-1234" << "" << "";
    }
    void aCommentThatNamesAParkOrASummitPutsItOnTheSpot()
    {
        QFETCH(QString, comment);
        QFETCH(QString, park);
        QFETCH(QString, summit);
        SpotModel spots;
        spots.applySpotStatus(1, {{"callsign", "K1ABCD"}, {"rx_freq", "14.250"}, {"comment", comment}});
        QCOMPARE(spots.spots().value(1).park, park);
        QCOMPARE(spots.spots().value(1).summit, summit);
        const QJsonObject fields = SpotSourceHost::spotRecordFields(spots.spots().value(1), nullptr);
        QCOMPARE(fields.value("park").toString(), park);
        QCOMPARE(fields.contains("park"), !park.isEmpty());
        QCOMPARE(fields.contains("summit"), !summit.isEmpty());
        // Heard again by someone who only gives a report.
        spots.applySpotStatus(1, {{"callsign", "K1ABCD"}, {"comment", "CW 20 dB"}});
        QCOMPARE(spots.spots().value(1).park, park);
        QCOMPARE(spots.spots().value(1).summit, summit);
    }

    void aTwoMetreSpotCarriesBandTwentySeven()
    {
        // 2 m is its own band (JJ's ruling 2026-09-28): its number is 27,
        // appended after every band that existed before, so no existing
        // spot's band number moves. Either side of 2 m stays GEN (11).
        SpotData spot;
        spot.callsign = QStringLiteral("W1AW");
        spot.mode = QStringLiteral("FT8");
        spot.source = QStringLiteral("PSK");
        spot.timestamp = QDateTime(QDate(2026, 9, 28), QTime(12, 0), QTimeZone::utc());
        spot.rxFreqMhz = 144.174;
        QCOMPARE(SpotSourceHost::spotRecordFields(spot, nullptr).value("band").toInt(), 27);
        spot.rxFreqMhz = 144.0;
        QCOMPARE(SpotSourceHost::spotRecordFields(spot, nullptr).value("band").toInt(), 27);
        spot.rxFreqMhz = 148.0;
        QCOMPARE(SpotSourceHost::spotRecordFields(spot, nullptr).value("band").toInt(), 27);
        spot.rxFreqMhz = 143.999;
        QCOMPARE(SpotSourceHost::spotRecordFields(spot, nullptr).value("band").toInt(), 11);
        spot.rxFreqMhz = 148.001;
        QCOMPARE(SpotSourceHost::spotRecordFields(spot, nullptr).value("band").toInt(), 11);
        spot.rxFreqMhz = 50.313;
        QCOMPARE(SpotSourceHost::spotRecordFields(spot, nullptr).value("band").toInt(), 10);
    }

    // ── Roundtable (Roundtable plan Task 10) ────────────────────────────

    void newerPropertiesComeLast()
    {
        // No older peer's property ordinals move: the HamDV map's after
        // Roundtable's.
        const QMetaObject& meta = SpotSourceHost::staticMetaObject;
        const int count = meta.propertyCount() - 6;
        QVERIFY(count >= 3);
        QCOMPARE(QByteArray(meta.property(count).name()), QByteArray("hamdvState"));
        QCOMPARE(QByteArray(meta.property(count + 1).name()), QByteArray("hamdvText"));
        QCOMPARE(QByteArray(meta.property(count + 2).name()), QByteArray("hamdvAutoStart"));
        QCOMPARE(QByteArray(meta.property(count + 3).name()), QByteArray("hamdvMessage"));
        QCOMPARE(QByteArray(meta.property(count + 4).name()), QByteArray("hamdvSentLog"));
        QCOMPARE(QByteArray(meta.property(count + 5).name()), QByteArray("hamdvReceiveOnly"));
        QCOMPARE(QByteArray(meta.property(count - 1).name()), QByteArray("roundtableText"));
        QCOMPARE(QByteArray(meta.property(count - 2).name()), QByteArray("roundtableState"));
        QCOMPARE(QByteArray(meta.property(count - 3).name()), QByteArray("freedvReporterHidden"));
    }

    void roundtableIsTheLastStationSource()
    {
        QCOMPARE(SpotSourceHost::stationSources(),
                 (QStringList{SpotSourceHost::kDxCluster, SpotSourceHost::kRbn,
                              SpotSourceHost::kPota, SpotSourceHost::kFreedvReporter,
                              SpotSourceHost::kPskReporter, QStringLiteral("roundtable")}));
        QCOMPARE(SpotSourceHost::kRoundtable, QStringLiteral("roundtable"));
        // A Core's record streams for an older peer are unchanged.
        QVERIFY(!SpotSourceHost::recordStreamSources().contains(SpotSourceHost::kRoundtable));
    }

    void roundtableAutoStartFalseKeepsItOff()
    {
        auto& settings = AppSettings::instance();
        settings.setValue(QStringLiteral("User/Callsign"), QStringLiteral("KG4VCF"));
        settings.setValue(QStringLiteral("Roundtable/AutoStart"), QStringLiteral("False"));
        Sources s;
        RoundtableClient roundtable;
        roundtable.setServerUrl(QUrl(QStringLiteral("ws://127.0.0.1:18393/v1/station")));
        s.host.setRoundtableClient(&roundtable);
        s.host.restoreAutoStart(SpotSourceHost::Placement::Everything);
        s.host.restoreAutoStart(SpotSourceHost::Placement::StationSources);
        QTest::qWait(200);
        QCOMPARE(roundtable.linkState(), RoundtableClient::LinkState::Off);
        QCOMPARE(s.host.roundtableState(), SpotSourceHost::kOff);
    }

    void roundtableStartsByDefaultOnTheStationPlacements()
    {
        AppSettings::instance().setValue(QStringLiteral("User/Callsign"), QStringLiteral("KG4VCF"));
        for (const auto placement : {SpotSourceHost::Placement::Everything,
                                     SpotSourceHost::Placement::StationSources}) {
            Sources s;
            RoundtableClient roundtable;
            // A port nothing listens on: the client tries and waits to retry.
            roundtable.setServerUrl(QUrl(QStringLiteral("ws://127.0.0.1:18393/v1/station")));
            s.host.setRoundtableClient(&roundtable);
            s.host.restoreAutoStart(placement);
            QTRY_VERIFY_WITH_TIMEOUT(roundtable.linkState() != RoundtableClient::LinkState::Off, 5000);
            QCOMPARE(s.host.roundtableState(), SpotSourceHost::kConnecting);
            QVERIFY(!s.host.roundtableText().isEmpty());
            QString reason;
            QVERIFY(s.host.disconnectSource(SpotSourceHost::kRoundtable, &reason));
            QCOMPARE(roundtable.linkState(), RoundtableClient::LinkState::Off);
            QCOMPARE(s.host.roundtableState(), SpotSourceHost::kOff);
        }
        // A remote window runs no Roundtable of its own.
        Sources s;
        RoundtableClient roundtable;
        roundtable.setServerUrl(QUrl(QStringLiteral("ws://127.0.0.1:18393/v1/station")));
        s.host.setRoundtableClient(&roundtable);
        s.host.restoreAutoStart(SpotSourceHost::Placement::WindowSources);
        QTest::qWait(200);
        QCOMPARE(roundtable.linkState(), RoundtableClient::LinkState::Off);
    }

    void roundtableSignsInWithItsOwnCallsignFirst()
    {
        auto& settings = AppSettings::instance();
        settings.setValue(QStringLiteral("StationCallsign"), QStringLiteral("W4XYZ"));
        QCOMPARE(SpotSourceHost::roundtableCallsign(), QStringLiteral("W4XYZ"));
        settings.setValue(QStringLiteral("User/Callsign"), QStringLiteral("K4ABC"));
        QCOMPARE(SpotSourceHost::roundtableCallsign(), QStringLiteral("K4ABC"));
        settings.setValue(QStringLiteral("Roundtable/Callsign"), QStringLiteral(" KG4VCF "));
        QCOMPARE(SpotSourceHost::roundtableCallsign(), QStringLiteral("KG4VCF"));
        settings.setValue(QStringLiteral("User/GridSquare"), QStringLiteral("EM73"));
        QCOMPARE(SpotSourceHost::roundtableGridSquare(), QStringLiteral("EM73"));
        settings.setValue(QStringLiteral("Roundtable/GridSquare"), QStringLiteral("FN31pr"));
        QCOMPARE(SpotSourceHost::roundtableGridSquare(), QStringLiteral("FN31pr"));
    }

    void roundtableRefusesACallsignTheServerWould()
    {
        Sources s;
        RoundtableClient roundtable;
        roundtable.setServerUrl(QUrl(QStringLiteral("ws://127.0.0.1:18393/v1/station")));
        s.host.setRoundtableClient(&roundtable);
        QString reason;
        QVERIFY(!s.host.connectSource(SpotSourceHost::kRoundtable, &reason));
        QCOMPARE(reason, QStringLiteral("Enter your callsign in Spot Hub first."));
        QCOMPARE(s.host.roundtableText(), reason);

        AppSettings::instance().setValue(QStringLiteral("Roundtable/Callsign"), QStringLiteral("KG4//VCF"));
        QVERIFY(!s.host.connectSource(SpotSourceHost::kRoundtable, &reason));
        QVERIFY2(reason.contains(QStringLiteral("KG4//VCF")), qPrintable(reason));
        QCOMPARE(s.host.roundtableState(), SpotSourceHost::kOff);
        QCOMPARE(s.host.roundtableText(), reason);
        QTest::qWait(200);
        QCOMPARE(roundtable.linkState(), RoundtableClient::LinkState::Off);
    }

    void theListenersAreThisComputersAndTheRestTheCores()
    {
        for (const char* key : {"WsjtxPort", "WsjtxAddress", "WsjtxAutoStart",
                                "SpotCollectorPort", "SpotCollectorAutoStart"}) {
            QCOMPARE(classifySettingsKey(QString::fromLatin1(key)), SettingsScope::OperatorLocal);
        }
        for (const char* key : {"DxClusterHost", "RbnCallsign", "PotaPollInterval",
                                "PskReporterAutoStart", "User/Callsign"}) {
            QCOMPARE(classifySettingsKey(QString::fromLatin1(key)), SettingsScope::Station);
        }
    }
};

QTEST_GUILESS_MAIN(TstSpotSourceHost)
#include "tst_spot_source_host.moc"
