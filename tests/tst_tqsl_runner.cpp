// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of running TQSL. Only a stand-in runs.
#include "core/logbook/TqslRunner.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using Kind = TqslOutcome::Kind;

namespace {

const QByteArray kAdif = "NereusSDR <EOH>\r\n<CALL:6>JA9QXD <EOR>\r\n";
const QString kFake = QStringLiteral(NEREUS_FAKE_TQSL);

struct Bench {
    QTemporaryDir dir;
    TqslRunner runner;
    Bench()
    {
        runner.setPlacesForTest({kFake}, {});
        qputenv("FAKE_TQSL_DIR", dir.path().toUtf8());
        qputenv("FAKE_TQSL_SAYS", "Final Status: Success (0)\n");
        qputenv("FAKE_TQSL_EXIT", "0");
    }
    std::optional<Kind> sign(const QString& location = "Home")
    {
        std::optional<Kind> out;
        runner.sign(kAdif, location, [&out](TqslOutcome outcome) { out = outcome.kind; });
        if (out) { return std::nullopt; } // Never before sign() returns.
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, 60000)) { return std::nullopt; }
        return out;
    }
    QJsonObject seen(int run = 0) const
    {
        QFile file(dir.filePath(QStringLiteral("run-%1.json").arg(run)));
        return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    }
    // The file and the folder it was in.
    bool isGone(int run = 0) const
    {
        const QString file = seen(run).value("file").toString();
        return !file.isEmpty() && !QFileInfo::exists(file) && !QFileInfo::exists(QFileInfo(file).path());
    }
};

QString makeProgram(const QString& path)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) { return {}; }
    file.write("not a program");
    file.close();
    file.setPermissions(file.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
    return path;
}

} // namespace

class TestTqslRunner : public QObject {
    Q_OBJECT
private slots:
    void itIsFoundInTheUsualPlaces()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        QVERIFY(!TqslRunner::usualPrograms().isEmpty());
        QVERIFY(!TqslRunner::usualLocationFiles().isEmpty());
        QTemporaryDir dir;
        TqslRunner runner;
        QCOMPARE(runner.find(), ""); // A test never sees the real one.
        const QString second = makeProgram(dir.filePath("second/tqsl.exe"));
        const QString chosen = makeProgram(dir.filePath("chosen/tqsl.exe"));
        runner.setPlacesForTest({dir.filePath("first/tqsl.exe"), second}, {});
        QCOMPARE(runner.find(), second);
        runner.setChosen(chosen);
        QCOMPARE(runner.find(), chosen);
        // One that went away does not hide the one that is there.
        QVERIFY(QFile::remove(chosen));
        QCOMPARE(runner.find(), second);
        runner.setChosen(dir.path());
        QCOMPARE(runner.find(), second);
#ifndef Q_OS_WIN
        // On a Mac the operator chooses the app.
        const QString inside = makeProgram(dir.filePath("tqsl.app/Contents/MacOS/tqsl"));
        runner.setChosen(dir.filePath("tqsl.app"));
        QCOMPARE(runner.find(), inside);
#endif
    }

    void itsStationLocations()
    {
        QTemporaryDir dir;
        QFile file(dir.filePath("station_data"));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("<StationDataFile>\n"
                   "<StationData name=\"Home &amp; away\"><CALL>K9QXA</CALL><DXCC>291</DXCC><GRIDSQUARE>EM75</GRIDSQUARE></StationData>\n"
                   "<StationData name=\"Cabin\"><CALL>K9QXA/P</CALL></StationData>\n"
                   "</StationDataFile>\n");
        file.close();
        TqslRunner runner;
        QVERIFY(runner.locations().isEmpty());
        runner.setPlacesForTest({}, {dir.filePath("none"), file.fileName()});
        const auto found = runner.locations();
        QCOMPARE(found.size(), 2);
        QCOMPARE(found.at(0).name, "Home & away");
        QCOMPARE(found.at(0).callsign, "K9QXA");
        QCOMPARE(found.at(0).grid, "EM75");
        QCOMPARE(found.at(1).name, "Cabin");
        QCOMPARE(found.at(1).grid, "");
    }

    void whatItIsGiven()
    {
        Bench bench;
        const QString name = QString::fromUtf8("Home \"QTH\" & $(calc) %PATH% \xc3\xa9");
        QCOMPARE(bench.sign(name), Kind::Sent);
        const QJsonObject seen = bench.seen();
        const QString path = seen.value("file").toString();
        // Qt gives a program on a Mac its arguments with the accents taken
        // apart, so the letters are compared, not how they are written.
        QStringList given = seen.value("arguments").toVariant().toStringList();
        for (QString& one : given) { one = one.normalized(QString::NormalizationForm_C); }
        QCOMPARE(given, QStringList({"-a", "compliant", "-d", "-u", "-x", "-l", name, path}));
        QCOMPARE(seen.value("adif").toString().toUtf8(), kAdif);
        QVERIFY(bench.isGone());
        // It can run again.
        QCOMPARE(bench.sign(), Kind::Sent);
        QVERIFY(bench.isGone(1));
    }

    void nobodyElseCanReadTheContacts()
    {
        Bench bench;
        QCOMPARE(bench.sign(), Kind::Sent);
        const QString others = bench.seen().value("others").toString("not told");
        if (others == "drive without permissions") { QSKIP("The temporary folder is on a drive that keeps no permissions."); }
        QCOMPARE(others, "");
    }

    void howItEnds_data()
    {
        QTest::addColumn<QByteArray>("says");
        QTest::addColumn<QByteArray>("exit");
        QTest::addColumn<TqslOutcome::Kind>("kind");
        QTest::addColumn<bool>("sent");
        const auto code = [](int number, Kind kind, bool sent) {
            const QByteArray digits = QByteArray::number(number);
            QTest::addRow("code %d", number) << "Signing\nFinal Status: Some words (here) (" + digits + ")\r\n" << digits << kind << sent;
        };
        code(0, Kind::Sent, true);
        code(1, Kind::Cancelled, false);
        code(2, Kind::Rejected, false);
        code(3, Kind::UnexpectedAnswer, false);
        code(4, Kind::ProgramError, false);
        code(5, Kind::LibraryError, false);
        code(6, Kind::InputFile, false);
        code(7, Kind::OutputFile, false);
        code(8, Kind::AllDuplicates, true);
        code(9, Kind::SomeDuplicates, true);
        code(10, Kind::Syntax, false);
        code(11, Kind::NoConnection, false);
        code(12, Kind::UnknownCode, false);
        QTest::newRow("another exit") << QByteArray("Final Status: Success (0)\n") << QByteArray("5") << Kind::Disagrees << false;
        QTest::newRow("exit 0 only") << QByteArray("Final Status: No upload (2)\n") << QByteArray("0") << Kind::Disagrees << false;
        QTest::newRow("says nothing") << QByteArray() << QByteArray("0") << Kind::NoFinalLine << false;
        QTest::newRow("not the last line") << QByteArray("Final Status: Success (0)\nOne more thing\n") << QByteArray("0")
                                           << Kind::NoFinalLine << false;
        QTest::newRow("crash") << QByteArray("Final Status: Success (0)\n") << QByteArray("crash") << Kind::Crashed << false;
        QTest::newRow("expired") << QByteArray("The certificate for K9QXA has expired\nFinal Status: TQSL error (4)\n")
                                 << QByteArray("4") << Kind::CertificateExpired << false;
        QTest::newRow("expired and nothing sent")
            << QByteArray("Certificate expired\nFinal Status: All QSOs were out of range (8)\n") << QByteArray("8")
            << Kind::CertificateExpired << false;
        QTest::newRow("another one expired") << QByteArray("An old certificate expired\nFinal Status: Success (0)\n")
                                             << QByteArray("0") << Kind::Sent << true;
    }
    void howItEnds()
    {
        QFETCH(QByteArray, says);
        QFETCH(QByteArray, exit);
        QFETCH(TqslOutcome::Kind, kind);
        QFETCH(bool, sent);
        Bench bench;
        if (says.isEmpty()) { qunsetenv("FAKE_TQSL_SAYS"); } else { qputenv("FAKE_TQSL_SAYS", says); }
        qputenv("FAKE_TQSL_EXIT", exit);
        QCOMPARE(bench.sign(), kind);
        QCOMPARE(TqslOutcome::isSent(kind), sent);
        QVERIFY(!TqslOutcome::words(kind).isEmpty());
        QVERIFY(!TqslOutcome::words(kind).contains(QLatin1String("cancelled")));
        QCOMPARE(TqslOutcome::named(TqslOutcome::nameOf(kind)), kind);
        QVERIFY(bench.isGone());
    }

    void itIsStoppedWhenItTakesTooLong()
    {
        Bench bench;
        QCOMPARE(TqslRunner::kLongestMs, 5 * 60 * 1000);
        qputenv("FAKE_TQSL_EXIT", "sleep");
        // From when it is seen to run, however long it takes to start.
        std::optional<Kind> out;
        bench.runner.setLongestForTest(8000);
        bench.runner.sign(kAdif, "Home", [&out](TqslOutcome outcome) { out = outcome.kind; });
        std::optional<Kind> second;
        bench.runner.sign(kAdif, "Home", [&second](TqslOutcome outcome) { second = outcome.kind; });
        QTRY_COMPARE_WITH_TIMEOUT(second, std::optional(Kind::NotStarted), 30000); // One at a time.
        QTRY_COMPARE_WITH_TIMEOUT(out, std::optional(Kind::TooLong), 60000);
        QVERIFY(bench.isGone());
    }

    void closingTheProgramStopsIt()
    {
        Bench bench;
        qputenv("FAKE_TQSL_EXIT", "sleep");
        bool told = false;
        {
            TqslRunner runner;
            runner.setPlacesForTest({kFake}, {});
            runner.sign(kAdif, "Home", [&told](TqslOutcome) { told = true; });
            QTRY_VERIFY_WITH_TIMEOUT(!bench.seen().isEmpty(), 60000);
        }
        QVERIFY(bench.isGone());
        QVERIFY(!told);
    }

    void withoutTheProgram()
    {
        Bench bench;
        bench.runner.setPlacesForTest({}, {});
        QCOMPARE(bench.sign(), Kind::ProgramMissing);
        // A file that is there and cannot run.
        bench.runner.setPlacesForTest({makeProgram(bench.dir.filePath("tqsl.exe"))}, {});
        const std::optional<Kind> kind = bench.sign();
        QVERIFY(kind && !TqslOutcome::isSent(*kind));
    }
};

QTEST_GUILESS_MAIN(TestTqslRunner)
#include "tst_tqsl_runner.moc"
