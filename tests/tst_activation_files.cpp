// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the files for POTA and SOTA.
#include "core/logbook/ActivationFiles.h"

#include <QBuffer>
#include <QFile>
#include <QtTest>

using namespace NereusSDR;

namespace {

LogContact contact(const QString& call, const QString& at, const QString& band, const QString& mode, const QString& submode = {},
                   const QVector<QPair<QString, QString>>& more = {})
{
    LogContact out;
    out.entry.call = call;
    out.entry.timeOn = QDateTime::fromString(at, Qt::ISODate);
    out.entry.band = band;
    out.entry.mode = mode;
    out.entry.submode = submode;
    for (const auto& [name, value] : more) { // As the log reads them.
        if (name == u"MY_SOTA_REF") {
            out.entry.mySotaRef = value;
        } else if (name == u"SOTA_REF") {
            out.entry.sotaRef = value;
        } else {
            out.entry.extras.append({name, value});
        }
    }
    return out;
}

QByteArray sample(const char* name)
{
    QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/") + QLatin1String(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

const QPair<QString, QString> kParks{"MY_POTA_REF", "US-9004,US-9005"};
const QPair<QString, QString> kSummit{"MY_SOTA_REF", "W4C/TT-903"};

} // namespace

class TestActivationFiles : public QObject {
    Q_OBJECT
private slots:
    void aFileForEachPark()
    {
        LogContact other = contact("K7QRC", "2026-12-20T13:30:00Z", "20m", "SSB");
        other.entry.myPotaRef = "US-9999";
        LogContact old = contact("K4QSH/P", "2026-12-20T13:10:00Z", {}, "cw");
        old.entry.freqMHz = 7.03;
        old.entry.myPotaRef = "US-9004,US-9005"; // As MY_SIG_INFO.
        old.entry.potaRef = "US-9010";
        const QVector<LogContact> contacts{
            contact("K4QSH", "2026-12-20T13:07:00Z", "20m", "SSB", "USB", {kParks, {"STATION_CALLSIGN", "W1QRA"}}),
            old,
            contact("N5QTO", "2026-12-20T13:20:00Z", "15m", "MFSK", "FT4", {kParks, {"POTA_REF", "NZ-9001,NZ-9002@NZ-WGN"}, {"OPERATOR", "K1QRB"}}),
            contact("W9QSJ", "2026-12-20T13:21:00Z", {}, "SSB", {}, {kParks}), // No band.
            other,
            contact("W6QUV", "2026-12-21T00:01:00Z", "20m", "FT8", {}, {kParks})};
        const Activation activation{"a", Activation::Program::Pota, "US-9004,US-9005",
                                    QDateTime::fromString("2026-12-20T13:05:00Z", Qt::ISODate), {}, {}};
        const ActivationFiles made = LogFiles::activationFiles(activation, contacts, "w1qra");
        QCOMPARE(made.problem, QString());
        QCOMPARE(made.leftOut, 1);
        QCOMPARE(made.files.size(), 2);
        const QByteArray expected = sample("pota.adi");
        QVERIFY(!expected.isEmpty());
        QCOMPARE(made.files.at(0).name, "W1QRA@US-9004-20261220.adi");
        QCOMPARE(made.files.at(0).bytes, expected);
        QCOMPARE(made.files.at(0).contacts, 4);
        QCOMPARE(made.files.at(1).name, "W1QRA@US-9005-20261220.adi");
        QCOMPARE(made.files.at(1).bytes, QByteArray(expected).replace("US-9004", "US-9005"));
    }

    void aFileForEachCallsign()
    {
        const Activation activation{"a", Activation::Program::Pota, "US-9004",
                                    QDateTime::fromString("2026-12-20T13:05:00Z", Qt::ISODate), {}, {}};
        const ActivationFiles made = LogFiles::activationFiles(activation,
            {contact("K4QSH", "2026-12-20T13:07:00Z", "20m", "CW", {}, {kParks, {"STATION_CALLSIGN", "W1QRA/4"}}),
             contact("K4QSH", "2026-12-20T13:09:00Z", "20m", "CW", {}, {kParks, {"STATION_CALLSIGN", "W4QCL"}})}, {});
        QCOMPARE(made.files.size(), 2);
        QCOMPARE(made.files.at(0).name, "W1QRA-4@US-9004-20261220.adi");
        QVERIFY(made.files.at(0).bytes.contains("<STATION_CALLSIGN:7>W1QRA/4 "));
        QCOMPARE(made.files.at(1).name, "W4QCL@US-9004-20261220.adi");
        QCOMPARE(made.files.at(1).contacts, 1);

        const ActivationFiles nobody = LogFiles::activationFiles(activation,
            {contact("K4QSH", "2026-12-20T13:07:00Z", "20m", "CW", {}, {kParks})}, {});
        QVERIFY(nobody.files.isEmpty());
        QVERIFY(nobody.problem.contains("callsign"));
    }

    void theSummitFile()
    {
        LogContact summit = contact("DL3QRF/P", "2026-12-20T13:10:00Z", "2m", "FM", {}, {kSummit, {"SOTA_REF", "DM/QR-001"}});
        summit.entry.comment = "Said \"hello\", then rain";
        LogContact lines = contact("N5QTO", "2026-12-20T13:12:59Z", "160m", "CW", {}, {kSummit});
        lines.entry.comment = "Two\nlines";
        const QVector<LogContact> contacts{
            contact("K4QSH", "2026-12-20T13:07:00Z", "20m", "SSB", "USB", {kSummit}), summit, lines,
            contact("W9QSJ", "2026-12-20T13:21:00Z", "0.0001mm", "SSB", {}, {kSummit})}; // Not a band of theirs.
        const Activation activation{"a", Activation::Program::Sota, "W4C/TT-903",
                                    QDateTime::fromString("2026-12-20T13:05:00Z", Qt::ISODate), {}, {}};
        const ActivationFiles made = LogFiles::activationFiles(activation, contacts, "W1QRA/P");
        QCOMPARE(made.files.size(), 1);
        QCOMPARE(made.files.first().bytes, sample("sota.csv"));
        QCOMPARE(made.files.first().contacts, 3);
        QCOMPARE(made.files.first().name, "W1QRA-P-SOTA-W4C-TT-903-20261220.csv");
        QCOMPARE(made.leftOut, 1);
    }

    void theChaserFile()
    {
        const ActivationFiles made = LogFiles::chaserFile(
            {contact("DL3QRF/P", "2026-12-20T13:10:00Z", "20m", "CW", {}, {{"SOTA_REF", "DM/QR-001"}}),
             contact("K4QSH", "2026-12-20T13:11:00Z", "20m", "CW")}, "W1QRA", QDate(2026, 12, 21));
        QCOMPARE(made.files.size(), 1);
        QCOMPARE(made.files.first().bytes, "V2,W1QRA,,20/12/26,1310,14MHz,CW,DL3QRF/P,DM/QR-001,\"\"\n");
        QCOMPARE(made.files.first().name, "W1QRA-SOTA-chaser-20261221.csv");
        QVERIFY(LogFiles::chaserFile({}, "W1QRA", QDate(2026, 12, 21)).files.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestActivationFiles)
#include "tst_activation_files.moc"
