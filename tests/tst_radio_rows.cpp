// no-port-check: NereusSDR-original test.
// =================================================================
// tests/tst_radio_rows.cpp  (NereusSDR)
// =================================================================
// What the radio lists show (RadioRows): the model's real name, and a radio
// typed in by address as one row with the same radio found on the network.
// Only the MAC a radio reported ties the two, and settings never move from
// one saved radio to another.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code. Idea by Joe Torrey (WD5Y).
// =================================================================

#include <QtTest>

#include "core/BoardCapabilities.h"
#include "core/RadioRows.h"

using namespace NereusSDR;

namespace {

const QString kTyped = QStringLiteral("MANUAL:192.0.2.10:1024");
const QString kMac = QStringLiteral("00:1C:C0:A2:14:8B");
const QString kOtherMac = QStringLiteral("00:1C:C0:A2:14:99");

RadioInfo typed()
{
    RadioInfo info;
    info.name = QStringLiteral("Shack radio");
    info.address = QHostAddress(QStringLiteral("192.0.2.10"));
    info.port = 1024;
    info.macAddress = kTyped;
    info.protocol = ProtocolVersion::Protocol2;
    return info;
}

RadioInfo reply(const QString& mac = kMac)
{
    RadioInfo info;
    info.boardType = HPSDRHW::Saturn;
    info.name = QString::fromLatin1(BoardCapsTable::forBoard(info.boardType).displayName);
    info.address = QHostAddress(QStringLiteral("192.0.2.10"));
    info.port = 1024;
    info.macAddress = mac;
    info.protocol = ProtocolVersion::Protocol2;
    info.firmwareVersion = 27;
    return info;
}

} // namespace

class TstRadioRows : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }

    void aRadioIsShownByItsModel()
    {
        QCOMPARE(RadioRows::shownName(reply(), HPSDRModel::FIRST), QStringLiteral("ANAN-G2"));
        QCOMPARE(RadioRows::shownName(reply(), HPSDRModel::ANAN_G2_1K),
                 QString::fromLatin1(displayName(HPSDRModel::ANAN_G2_1K)));
        QCOMPARE(RadioRows::shownName(typed(), HPSDRModel::ANAN_G2), QStringLiteral("Shack radio"));
    }

    void theSameRadioIsOneRow()
    {
        AppSettings& settings = AppSettings::instance();
        settings.saveRadio(typed(), true, false);
        // Not until the radio itself has answered there.
        QCOMPARE(RadioRows::rowFor(settings.savedRadios(), reply()).macAddress, kMac);
        QVERIFY(RadioRows::rememberReportedMac(reply()));
        QVERIFY(!RadioRows::rememberReportedMac(reply()));

        RadioInfo moved = reply();
        moved.address = QHostAddress(QStringLiteral("192.0.2.44"));   // a new lease
        const RadioInfo row = RadioRows::rowFor(settings.savedRadios(), moved);
        QCOMPARE(row.macAddress, kTyped);
        QCOMPARE(row.name, QStringLiteral("Shack radio"));
        QCOMPARE(row.address, moved.address);
        QCOMPARE(row.boardType, HPSDRHW::Saturn);

        // Connecting there keeps the entry, its choices and its address.
        settings.saveRadioOnConnect(row);
        const auto saved = settings.savedRadio(kTyped);
        QVERIFY(saved.has_value());
        QCOMPARE(saved->info.address, typed().address);
        QCOMPARE(saved->reportedMac, kMac);
        QVERIFY(saved->pinToMac);
        QVERIFY(!saved->autoConnect);
        QCOMPARE(settings.savedRadios().size(), 1);
    }

    void anotherRadioAtTheAddressIsAnotherRow()
    {
        AppSettings& settings = AppSettings::instance();
        settings.saveRadio(typed(), false, false);
        QVERIFY(RadioRows::rememberReportedMac(reply()));
        QVERIFY(!RadioRows::rememberReportedMac(reply(kOtherMac)));
        const auto saved = settings.savedRadio(kTyped);
        QCOMPARE(saved->reportedMac, kMac);
        QCOMPARE(RadioRows::rowFor(settings.savedRadios(), reply(kOtherMac)).macAddress, kOtherMac);
        QVERIFY(RadioRows::isAnotherRadioAt(*saved, reply(kOtherMac)));
        QVERIFY(!RadioRows::isAnotherRadioAt(*saved, reply()));
    }

    void notCertainMeansBothRows()
    {
        AppSettings& settings = AppSettings::instance();
        // Another port, and a model the answering board cannot be.
        RadioInfo otherPort = typed();
        otherPort.port = 1025;
        otherPort.macAddress = QStringLiteral("MANUAL:192.0.2.10:1025");
        settings.saveRadio(otherPort, false, false);
        RadioInfo otherModel = typed();
        otherModel.modelOverride = HPSDRModel::HERMESLITE;
        settings.saveRadio(otherModel, false, false);
        QVERIFY(!RadioRows::rememberReportedMac(reply()));
        QCOMPARE(RadioRows::rowFor(settings.savedRadios(), reply()).macAddress, kMac);

        // Both saved with settings of their own.
        settings.clear();
        settings.saveRadio(typed(), false, false);
        settings.saveRadio(reply(), false, false);
        QVERIFY(RadioRows::rememberReportedMac(reply()));
        QCOMPARE(RadioRows::rowFor(settings.savedRadios(), reply()).macAddress, kMac);
        QCOMPARE(settings.savedRadios().size(), 2);
    }

    // Two typed-in entries behind one address differ only by port, which a
    // reply does not carry. Asking one entry's own port settles it.
    void aPortOfItsOwnNeedsItsOwnAnswer()
    {
        AppSettings& settings = AppSettings::instance();
        const QString key = QStringLiteral("MANUAL:192.0.2.10:1025");
        RadioInfo forwarded = typed();
        forwarded.port = 1025;
        forwarded.macAddress = key;
        settings.saveRadio(typed(), false, false);
        settings.saveRadio(forwarded, false, false);
        QVERIFY(!RadioRows::rememberReportedMac(reply()));
        RadioRows::rememberAnswer(key, reply());
        QCOMPARE(settings.savedRadio(key)->reportedMac, kMac);
        QVERIFY(settings.savedRadio(kTyped)->reportedMac.isEmpty());
        const RadioInfo row = RadioRows::rowFor(settings.savedRadios(), reply());
        QCOMPARE(row.macAddress, key);
        QCOMPARE(row.port, quint16(1025));
    }

    // A Core's radio is named as one in the list here: a typed name first,
    // then the model. An older Core that sends no model keeps its own words.
    void aCoresRadioIsNamedAsTheListHereNamesIt()
    {
        const QString board =
            QString::fromLatin1(BoardCapsTable::forBoard(HPSDRHW::OrionMKII).displayName);
        const QString model = QString::fromLatin1(displayName(HPSDRModel::ANVELINAPRO3));
        QCOMPARE(RadioRows::shownStationName(board, HPSDRHW::OrionMKII, HPSDRModel::ANVELINAPRO3), model);
        QCOMPARE(RadioRows::shownStationName(QStringLiteral("Shack"), HPSDRHW::OrionMKII,
                                             HPSDRModel::ANVELINAPRO3), QStringLiteral("Shack"));
        QCOMPARE(RadioRows::shownStationName(board, HPSDRHW::OrionMKII, HPSDRModel::FIRST), board);
    }

    void anEditedAddressStartsOver()
    {
        AppSettings& settings = AppSettings::instance();
        settings.saveRadio(typed(), false, false);
        QVERIFY(RadioRows::rememberReportedMac(reply()));
        settings.saveRadio(typed(), false, true);
        QCOMPARE(settings.savedRadio(kTyped)->reportedMac, kMac);
        RadioInfo edited = typed();
        edited.address = QHostAddress(QStringLiteral("192.0.2.11"));
        settings.saveRadio(edited, false, false);
        QVERIFY(settings.savedRadio(kTyped)->reportedMac.isEmpty());
    }
};

QTEST_MAIN(TstRadioRows)
#include "tst_radio_rows.moc"
