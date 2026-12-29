// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the names of parks and summits.
// The files are invented and the parks service is a stand-in on this computer.
#include "MainThreadHold.h"
#include "core/CtyDatParser.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/ParkNames.h"
#include "core/logbook/SpotSender.h"
#include "core/logbook/SummitList.h"
#include "fakes/FakeHttpService.h"
#include "fakes/FakeLogbookAccess.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LocalLogbookAccess.h"
#include "models/logbook/PlaceNames.h"

#include <QDirIterator>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QtTest>

#include <optional>

using namespace NereusSDR;
using NereusSDR::Test::FakeHttpService;
using NereusSDR::Test::FakeLogbookAccess;

namespace {

constexpr int kWaitMs = 20000;
const QByteArray kParkHeader = "\"reference\",\"name\",\"active\",\"entityId\",\"locationDesc\",\"latitude\",\"longitude\",\"grid\"\n";
const QByteArray kParks = kParkHeader
    + "\"US-0002\",\"Invented Lake, North \"\"Shore\"\"\",\"1\",\"291\",\"US-ME\",\"44.5\",\"-68.5\",\"FN54RM\"\n"
      "\"US-0001\",\"Invented Bay\",\"1\",\"291\",\"US-ME\",\"44.31\",\"-68.2034\",\"FN54VH\"\n"
      "\"US-0003\",\"Closed Hill\",\"0\",\"291\",\"US-ME\",\"44\",\"-68\",\"FN54AA\"\n"
      "\"DE-0001\",\"Erfundener Wald\",\"1\",\"230\",\"DE-BY\",\"48.5\",\"11.5\",\"JN58SM\"\n";
const QByteArray kSummits =
    "SOTA Summits List (Date=20/12/2026)\n"
    "SummitCode,AssociationName,RegionName,SummitName,AltM,AltFt,GridRef1,GridRef2,Longitude,Latitude,Points\n"
    "W1/AM-001,USA (W1),Invented,\"Mount Nowhere, East\",1000,3281,-70.1,44.1,-70.1,44.1,8\n"
    "W4C/CM-002,USA (W4C),Invented,Made Up Knob,900,2953,-82.1,35.1,-82.1,35.1,6\n"
    "G/LD-003,England,Invented,Low Fell,500,1640,-3.1,54.1,-3.1,54.1,2\n";

struct Core {
    QTemporaryDir folder;
    QDateTime now{QDate(2026, 12, 22), QTime(12, 0), QTimeZone::utc()};
    std::unique_ptr<LogbookService> service;
    std::unique_ptr<ParkNames> parks;
    std::unique_ptr<SummitList> summits;
    QUrl address;

    explicit Core(const QUrl& from = {}) : address(from) { start(); }
    void start()
    {
        summits.reset();
        parks.reset();
        service.reset();
        service = std::make_unique<LogbookService>(LogbookPlaces::beside(folder.filePath("station.settings")), [this] { return now; });
        parks = std::make_unique<ParkNames>(service.get(), [this] { return now; });
        if (!address.isEmpty()) { parks->setAddressForTest(address); }
        summits = std::make_unique<SummitList>(service.get());
    }
    QJsonObject ask(QJsonObject request)
    {
        request.insert("request", "service");
        std::optional<QJsonObject> out;
        service->request(request, "Phone", service.get(), [&](const QJsonObject& answer) { out = answer; });
        return QTest::qWaitFor([&] { return out.has_value(); }, kWaitMs) ? *out : QJsonObject{};
    }
    QJsonObject places(const char* what, const QString& country, const QString& after = {})
    {
        return ask({{"service", what}, {"do", "places"}, {"country", country}, {"after", after}});
    }
    QString parkName(const QString& reference)
    {
        const QJsonObject reply = ask({{"service", "pota"}, {"do", "places"}, {"references", QJsonArray{reference}}});
        return reply.value("places").toArray().at(0).toArray().at(1).toString();
    }
};

QStringList references(const QJsonObject& reply)
{
    QStringList out;
    for (const QJsonValue& row : reply.value("places").toArray()) { out << row.toArray().at(0).toString(); }
    return out;
}

} // namespace

class TestParkSummitNames : public QObject {
    Q_OBJECT
    static QString write(const QTemporaryDir& in, const QByteArray& bytes)
    {
        QFile file(in.filePath("picked.csv"));
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) { return {}; }
        return file.fileName();
    }
    static QString useSummits(Core& core, const QString& path, int* count = nullptr)
    {
        LocalLogbookAccess access;
        access.setService(core.service.get());
        PlaceNames names;
        names.setLogbook(&access);
        std::optional<QString> out;
        names.useSummitsFile(path, [&](const QString& problem, int many) {
            out = problem;
            if (count) { *count = many; }
        });
        return QTest::qWaitFor([&] { return out.has_value(); }, kWaitMs) ? *out : QStringLiteral("no answer");
    }

private slots:
    void theCoreFetchesTheParksOnce()
    {
        FakeHttpService pota;
        pota.answerAlways(200, kParks);
        Core core(QUrl(pota.address("/all_parks_ext.csv")));
        QVERIFY(pota.requests.isEmpty()); // Not before a park has to be named.
        const QJsonObject first = core.places("pota", "K");
        QVERIFY(!first.value("ok").toBool(true));
        QVERIFY(first.value("soon").toBool());
        QTRY_COMPARE_WITH_TIMEOUT(core.parkName("US-0001"), "Invented Bay", kWaitMs);
        QCOMPARE(core.parkName("us-0002"), "Invented Lake, North \"Shore\"");
        QCOMPARE(core.parkName("US-0003"), "Closed Hill"); // For an old contact.
        QCOMPARE(core.parkName("US-9999"), "");
        // A whole country, without saying where in it.
        const QJsonObject all = core.places("pota", "K");
        QCOMPARE(references(all), QStringList({"US-0001", "US-0002"}));
        QCOMPARE(all.value("places").toArray().at(0).toArray(), QJsonArray({"US-0001", "Invented Bay", 44.31, -68.2034}));
        QCOMPARE(all.value("next").toString(), "");
        QCOMPARE(references(core.places("pota", "K", "US-0001")), QStringList("US-0002"));
        QCOMPARE(references(core.places("pota", "DL")), QStringList("DE-0001"));
        QVERIFY(!core.places("pota", "").value("ok").toBool(true));
        // It is on disk, and asked for again after 30 days.
        core.now = core.now.addDays(29);
        core.start();
        QCOMPARE(core.parkName("US-0001"), "Invented Bay");
        QTest::qWait(100);
        QCOMPARE(pota.requests.size(), 1);
        QVERIFY(!pota.requests.first().path.contains('?'));
        core.now = core.now.addDays(2);
        QCOMPARE(core.parkName("US-0001"), "Invented Bay");
        QTRY_COMPARE_WITH_TIMEOUT(pota.requests.size(), 2, kWaitMs);
    }

    void aBadFileLeavesTheOldOne_data()
    {
        QTest::addColumn<QByteArray>("raw");
        const auto whole = [](const QByteArray& body) {
            return "HTTP/1.1 200 OK\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body;
        };
        QTest::newRow("a page of words") << whole("<html>down for the day</html>");
        QTest::newRow("cut in a field") << whole(kParks.first(kParks.size() - 9));
        QTest::newRow("cut in a row") << whole(kParks.first(kParks.size() - 25));
        QTest::newRow("only some rows") << whole(kParks.first(kParks.indexOf("\"US-0001\"")));
        QTest::newRow("cut on the way") << "HTTP/1.1 200 OK\r\nContent-Length: 90000\r\n\r\n" + kParks;
        QTest::newRow("an error") << QByteArray("HTTP/1.1 503 Busy\r\nContent-Length: 0\r\n\r\n");
    }
    void aBadFileLeavesTheOldOne()
    {
        QFETCH(QByteArray, raw);
        FakeHttpService pota;
        pota.answer(200, kParks);
        pota.answerRaw(raw);
        Core core(QUrl(pota.address("/all_parks_ext.csv")));
        QTRY_COMPARE_WITH_TIMEOUT(core.parkName("US-0001"), "Invented Bay", kWaitMs);
        core.now = core.now.addDays(31);
        QCOMPARE(core.parkName("DE-0001"), "Erfundener Wald");
        QTRY_COMPARE_WITH_TIMEOUT(pota.requests.size(), 2, kWaitMs);
        QTest::qWait(200);
        QCOMPARE(core.parkName("DE-0001"), "Erfundener Wald");
        core.start(); // And on disk.
        QCOMPARE(core.parkName("DE-0001"), "Erfundener Wald");
        QCOMPARE(pota.requests.size(), 2); // Not again at once.
    }

    void aTestNeverAsksTheRealService()
    {
        Core core; // With the address that the program has.
        const QJsonObject reply = core.places("pota", "K");
        QVERIFY(!reply.value("ok").toBool(true));
        QVERIFY(!reply.value("soon").toBool());
        QVERIFY(!QFile::exists(core.folder.filePath("parks.json")));
    }

    void aLargeCountryComesInPages()
    {
        QByteArray csv = kParkHeader;
        for (int i = 1; i <= 6000; ++i) {
            const QByteArray number = QByteArray::number(i).rightJustified(4, '0');
            csv += "\"US-" + number + "\",\"Invented Park Number " + number + "\",\"1\",\"291\",\"US-ME\",\"44.5\",\"-68.5\",\"FN54\"\n";
        }
        FakeHttpService pota;
        pota.answerAlways(200, csv);
        Core core(QUrl(pota.address()));
        QTRY_COMPARE_WITH_TIMEOUT(core.parkName("US-0001"), "Invented Park Number 0001", kWaitMs);
        QStringList all;
        QString after;
        int pages = 0;
        do {
            const QJsonObject reply = core.places("pota", "K", after);
            QVERIFY(QJsonDocument(reply).toJson(QJsonDocument::Compact).size() <= 192 * 1024);
            all += references(reply);
            after = reply.value("next").toString();
            ++pages;
        } while (!after.isEmpty() && pages < 100);
        QVERIFY(pages > 1);
        QCOMPARE(all.size(), 6000);
        QCOMPARE(all.last(), "US-6000");
    }

    void theOperatorPicksTheSummits()
    {
        Core core;
        QVERIFY(core.places("sota", "K").value("reason").toString().contains("Setup"));
        int count = 0;
        QCOMPARE(useSummits(core, write(core.folder, kSummits), &count), "");
        QCOMPARE(count, 3);
        const QJsonObject all = core.places("sota", "K");
        QCOMPARE(references(all), QStringList({"W1/AM-001", "W4C/CM-002"}));
        QCOMPARE(all.value("places").toArray().at(0).toArray(), QJsonArray({"W1/AM-001", "Mount Nowhere, East", 44.1, -70.1}));
        QCOMPARE(references(core.places("sota", "G")), QStringList("G/LD-003"));

        // A damaged one, something else, and one of 200 MB.
        QVERIFY(!useSummits(core, write(core.folder, kSummits.first(kSummits.size() - 30))).isEmpty());
        QVERIFY(!useSummits(core, write(core.folder, "a,b,c\n1,2,3\n")).isEmpty());
        QVERIFY(!useSummits(core, core.folder.filePath("no such file")).isEmpty());
        QFile large(write(core.folder, kSummits));
        QVERIFY(large.resize(200LL * 1024 * 1024));
        QVERIFY(useSummits(core, large.fileName()).contains("too large"));
        // Parts that do not follow one another.
        QVERIFY(!core.ask({{"service", "sota"}, {"do", "put"}, {"id", "a"}, {"part", 1}, {"parts", 2}, {"data", "eHg="}})
                     .value("ok").toBool(true));
        QVERIFY(!core.ask({{"service", "sota"}, {"do", "put"}, {"id", "a"}, {"part", 0}, {"parts", 1}, {"data", "////////"}})
                     .value("ok").toBool(true));
        core.start();
        QCOMPARE(references(core.places("sota", "K")), QStringList({"W1/AM-001", "W4C/CM-002"}));
    }

    // It can unpack to 64 MB, which the Core does beside its main thread.
    void aLargeListDoesNotHoldTheCore()
    {
        Core core;
        const QByteArray large = kSummits + QByteArray(60 * 1024 * 1024, '\n');
        const QByteArray packed = qCompress(large);
        const double unpacking = NereusSDR::Test::MainThreadHold::msOf([&packed] { QCOMPARE(qUncompress(packed).isEmpty(), false); });
        const QJsonObject put{{"service", "sota"}, {"do", "put"}, {"id", "a"}, {"part", 0}, {"parts", 1}, {"data", QString::fromLatin1(packed.toBase64())}};
        double worst = unpacking;
        for (int i = 0; i < 5 && worst >= unpacking / 2; ++i) { // Another program can hold this thread too.
            NereusSDR::Test::MainThreadHold hold;
            const QJsonObject answer = core.ask(put);
            worst = std::min(worst, hold.worstMs());
            QCOMPARE(answer.value("reason").toString(), "");
            QCOMPARE(answer.value("count").toInt(), 3);
        }
        QVERIFY2(worst < unpacking / 2, qPrintable(QStringLiteral("%1 ms, and unpacking takes %2 ms").arg(worst).arg(unpacking)));
        // One that is damaged on the way leaves the list that is there.
        QJsonObject damaged = put;
        damaged.insert("data", QString::fromLatin1(packed.first(packed.size() / 2).toBase64()));
        QCOMPARE(core.ask(damaged).value("reason").toString(), "The file is damaged or not complete.");
        QCOMPARE(references(core.places("sota", "G")), QStringList("G/LD-003"));
    }

    // Each prefix has its number, and cty.dat has each of them.
    void theCountries()
    {
        QCOMPARE(PlaceTable::entityOf("K"), 291);
        QCOMPARE(PlaceTable::entityOf("W4C"), 291);
        QCOMPARE(PlaceTable::entityOf("DM"), 230);
        QCOMPARE(PlaceTable::entityOf("GM"), 279);
        QCOMPARE(PlaceTable::entityOf(""), 0);
        CtyDatParser cty;
        QVERIFY(cty.loadFromResource(":/cty.dat"));
        QFile file(":/cty.dat");
        QVERIFY(file.open(QIODevice::ReadOnly));
        int found = 0;
        for (const QByteArray& line : file.readAll().split('\n')) {
            const QList<QByteArray> parts = line.split(':');
            if (line.startsWith(' ') || parts.size() < 8) { continue; }
            const QString prefix = QString::fromLatin1(parts.at(7).trimmed());
            if (prefix.startsWith('*')) { continue; } // Not of DXCC.
            QVERIFY2(PlaceTable::entityNumber(prefix) > 0, qPrintable(prefix));
            ++found;
        }
        QCOMPARE(found, 340);
    }

    void aWindowNamesEachOfThem()
    {
        FakeLogbookAccess log;
        log.answers = [](const QJsonObject& request) {
            QJsonArray rows;
            for (const QJsonValue& one : request.value("references").toArray()) {
                rows.append(QJsonArray{one, "Name of " + one.toString(), 1.0, 2.0});
            }
            return QJsonObject{{"ok", true}, {"places", rows}, {"next", ""}};
        };
        ContactInProgress contact;
        contact.setLogbook(&log);
        contact.setCall("K1ABCD");
        contact.setSpotted("US-1234,US-5678", {});
        PlaceNames* const names = contact.places();
        const auto words = [&] { return names->words(contact.value("POTA_REF"), contact.value("SOTA_REF")); };
        QCOMPARE(words(), "Parks US-1234, US-5678"); // Before the answer.
        QTRY_COMPARE(words(), "Parks US-1234 Name of US-1234, US-5678 Name of US-5678");
        qsizetype asked = 0;
        for (const QJsonObject& request : std::as_const(log.asked)) { asked += request.value("do").toString() == "places"; }
        QCOMPARE(asked, 1);
        QTRY_COMPARE(names->words({}, "W1/AM-001"), "Summit W1/AM-001 Name of W1/AM-001");
        // It belongs to this station.
        contact.setCall("K2ABCD");
        QCOMPARE(contact.value("POTA_REF"), "");
    }

    // SOTA has not given permission: the program may open its page for the
    // operator, and nothing may connect to it.
    void nothingConnectsToSota()
    {
        const QByteArray page = SpotSender::pageAddress("sota").toLatin1();
        int files = 0;
        QStringList wrong;
        for (const char* const folder : {"src", "ios"}) {
            QDirIterator all(QStringLiteral(NEREUS_SOURCE_DIR "/") + folder,
                             {"*.cpp", "*.h", "*.mm", "*.m", "*.c", "*.swift", "*.qml", "*.js", "*.json", "*.plist"}, QDir::Files,
                             QDirIterator::Subdirectories);
            while (all.hasNext()) {
                QFile file(all.next());
                if (!file.open(QIODevice::ReadOnly)) { continue; }
                ++files;
                QByteArray text = file.readAll();
                // One place each on the desktop and the iPhone has the page's
                // address, only to open it in the browser when pressed.
                if (file.fileName().endsWith("/src/core/logbook/SpotSender.cpp")) {
                    QCOMPARE(text.count(page), 1);
                    QCOMPARE(text.count("QStringLiteral(\"" + page + "\")"), 1);
                    text.replace(page, "");
                } else if (file.fileName().endsWith("/ios/NereusApp/Logbook/SpotSheet.swift")) {
                    QCOMPARE(text.count(page), 1);
                    QCOMPARE(text.count("(\"SOTAwatch\", URL(string: \"" + page + "\"))"), 1);
                    text.replace(page, "");
                }
                if (text.toLower().contains("sota.org.uk")) { wrong << file.fileName(); }
            }
        }
        QVERIFY2(files > 1000, "the source folder was not found");
        QCOMPARE(wrong, QStringList());
    }

    void sotaSpotsAreOffWithTheReason()
    {
        QCOMPARE(SummitList::spotsReason(), "SOTAwatch has not given NereusSDR permission.");
    }
};

QTEST_MAIN(TestParkSummitNames)
#include "tst_park_summit_names.moc"
