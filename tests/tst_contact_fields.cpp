// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of facts worked out from a contact.
#include "core/CtyDatParser.h"
#include "core/logbook/ContactFields.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace NereusSDR;

class TestContactFields : public QObject {
    Q_OBJECT
private slots:
    void country_data()
    {
        QTest::addColumn<QJsonObject>("expected");
        QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/country-cases.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonArray cases = QJsonDocument::fromJson(file.readAll()).object().value("cases").toArray();
        QCOMPARE(cases.size(), 40);
        for (const auto& item : cases) {
            const QJsonObject row = item.toObject();
            QTest::newRow(qPrintable(row.value("call").toString())) << row;
        }
    }

    void country()
    {
        QFETCH(QJsonObject, expected);
        LogEntry entry;
        entry.call = expected.value("call").toString();
        entry.country = expected.value("adifCountry").toString();
        if (expected.value("corrected").toBool()) {
            entry.extras.append({QString::fromLatin1(ContactFields::kCountryCorrected), "Y"});
        }
        const auto got = ContactFields::derive(entry);
        QCOMPARE(got.country, expected.value("country").toString());
        QCOMPARE(got.entityPrefix, expected.value("prefix").toString());
        QCOMPARE(got.continent, expected.value("continent").toString());
        QCOMPARE(got.cqZone, expected.value("cq").toInt());
        QCOMPARE(got.ituZone, expected.value("itu").toInt());
    }

    // A new "*" entry in a later cty.dat needs its DXCC parent added.
    void everyWaeOnlyEntityHasItsDxccParent()
    {
        QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/../../cty.dat"));
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        CtyDatParser cty;
        QVERIFY(cty.loadFromFile(file.fileName()));
        int found = 0;
        while (!file.atEnd()) {
            const QStringList columns = QString::fromLatin1(file.readLine()).split(':');
            if (columns.size() < 9 || !columns.at(7).trimmed().startsWith('*')) { continue; }
            ++found;
            LogEntry entry;
            entry.call = "DL1QSA";
            entry.country = columns.at(0).trimmed();
            entry.extras.append({QString::fromLatin1(ContactFields::kCountryCorrected), "Y"});
            const auto got = ContactFields::derive(entry);
            QVERIFY2(!got.entityPrefix.startsWith('*'), qPrintable(entry.country));
            QCOMPARE(got.country, cty.entityByPrefix(got.entityPrefix)->name);
        }
        QCOMPARE(found, 6);
    }

    void recordedDetailsWin()
    {
        LogEntry entry;
        entry.call = "W6QSA";
        entry.gridSquare = "dm04AB";
        entry.extras = {{"STATE", "ca"}, {"CQZ", "3"}, {"ITUZ", "6"}};
        auto got = ContactFields::derive(entry);
        QCOMPARE(got.state, "CA");
        QCOMPARE(got.grid, "DM04ab");
        QCOMPARE(got.cqZone, 3);
        QCOMPARE(got.ituZone, 6);
        entry.extras = {{"CQZ", "99"}};
        got = ContactFields::derive(entry);
        QCOMPARE(got.cqZone, 5);
    }

    void modeGroups()
    {
        using ContactFields::modeGroup;
        for (const char* mode : {"SSB", "usb", "FM", "AM", "DIGITALVOICE"}) { QCOMPARE(modeGroup(mode, {}), "PHONE"); }
        QCOMPARE(modeGroup("CW", "PCW"), "CW");
        for (const char* mode : {"FT8", "RTTY", "PSK", "DIGU"}) { QCOMPARE(modeGroup(mode, {}), "DATA"); }
        QCOMPARE(modeGroup("MFSK", "FT4"), "DATA");
        QCOMPARE(modeGroup({}, "USB"), "PHONE");
        QCOMPARE(modeGroup({}, {}), QString());
    }

    void sameMeaningSameSpelling()
    {
        using namespace ContactFields;
        QCOMPARE(normalized("FREQ", "14.074"), "14074000");
        QVERIFY(sameValue("FREQ", "14.074", "14.074000"));
        QVERIFY(!sameValue("FREQ", "14.074", "14.074001"));
        QVERIFY(sameValue("TIME_ON", "1520", "152033"));
        QVERIFY(!sameValue("TIME_ON", "152000", "152033"));
        QCOMPARE(normalized("CALL", " k1qra "), "K1QRA");
        QCOMPARE(normalized("GRIDSQUARE", "fn31PR"), "FN31pr");
        QCOMPARE(normalized("BAND", "20M"), "20m");
        QCOMPARE(normalized("NAME", " Alma d'Ex "), "Alma d'Ex");
        QCOMPARE(normalized("lotw_qsl_rcvd", "y"), "Y");
    }

    void plainProblems()
    {
        LogEntry entry;
        entry.call = "K1QRA";
        entry.timeOn = QDateTime(QDate(2026, 1, 2), QTime(3, 4), QTimeZone::utc());
        entry.freqMHz = 14.074;
        entry.band = "20M";
        entry.gridSquare = "fn31pr";
        QCOMPARE(ContactFields::problems(entry), QStringList());
        entry.band = "40m";
        QCOMPARE(ContactFields::problems(entry), QStringList("14.074 MHz is in the 20m band, not 40m."));
        entry.freqMHz = 14.5;
        QCOMPARE(ContactFields::problems(entry), QStringList("14.5 MHz is not in an amateur band."));
        entry.freqMHz = 0;
        QCOMPARE(ContactFields::problems(entry), QStringList());
        entry.band = "11m";
        QCOMPARE(ContactFields::problems(entry), QStringList("11m is not an amateur band."));
        QCOMPARE(ContactFields::problems(LogEntry{}),
                 QStringList({"Enter a callsign.", "Enter the date and time.", "Enter a band or a frequency."}));
        entry.band = "20m";
        entry.call = "HELLO";
        entry.gridSquare = "ZZ99";
        QCOMPARE(ContactFields::problems(entry),
                 QStringList({"HELLO is not a callsign.", "ZZ99 is not a grid square."}));
    }

    void fieldByAdifName()
    {
        LogContact contact;
        contact.entry.call = "K1QRA";
        contact.entry.timeOn = QDateTime(QDate(2026, 1, 2), QTime(3, 4, 5), QTimeZone::utc());
        contact.entry.freqMHz = 14.074;
        contact.entry.potaRef = "US-99901";
        contact.entry.extras = {{"STATE", "MA"}, {"MY_SIG", "WWFF"}};
        QCOMPARE(contact.field("QSO_DATE"), "20260102");
        QCOMPARE(contact.field("TIME_ON"), "030405");
        QCOMPARE(contact.field("FREQ"), "14.074000");
        QCOMPARE(contact.field("SIG"), "POTA");
        QCOMPARE(contact.field("SIG_INFO"), "US-99901");
        QCOMPARE(contact.field("MY_SIG"), "WWFF");
        QCOMPARE(contact.field("STATE"), "MA");
        QCOMPARE(contact.field("NAME"), QString());
    }
};

QTEST_GUILESS_MAIN(TestContactFields)
#include "tst_contact_fields.moc"
