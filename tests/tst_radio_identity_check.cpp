// tests/tst_radio_identity_check.cpp  (NereusSDR)
//
// no-port-check: NereusSDR-original test. A radio saved without ever
// answering is asked what it is: which saved radios need it, whose answer
// counts, and what is kept (core/RadioIdentityCheck).
//
// Modification history (NereusSDR):
//   2026-12-25 - New test file. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.

#include <QtTest/QtTest>
#include <QSignalSpy>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/RadioDiscovery.h"
#include "core/RadioIdentityCheck.h"
#include "fakes/P1FakeRadio.h"

using namespace NereusSDR;

namespace {

RadioInfo typed()
{
    RadioInfo info;
    info.name = QStringLiteral("Shack radio");
    info.address = QHostAddress(QStringLiteral("192.0.2.10"));
    info.port = 1025;
    info.macAddress = QStringLiteral("MANUAL:192.0.2.10:1025");
    info.protocol = ProtocolVersion::Protocol1;
    return info;
}

RadioInfo reply()
{
    RadioInfo info;
    info.name = QStringLiteral("ANAN-G2 (Saturn)");
    info.address = QHostAddress(QStringLiteral("192.0.2.10"));
    info.macAddress = QStringLiteral("00:1C:C0:A2:14:8B");
    info.boardType = HPSDRHW::Saturn;
    info.protocol = ProtocolVersion::Protocol2;
    info.firmwareVersion = 27;
    info.reportedReceivers = 10;
    info.maxReceivers = 10;
    info.adcCount = 2;
    return info;
}

} // namespace

class TstRadioIdentityCheck : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        RadioDiscovery::clearHoldOffForTest();
    }

    void onlyAGuessNeedsAnAnswer()
    {
        RadioInfo info = typed();
        QVERIFY(RadioIdentityCheck::needsAnswer(info));
        info.boardType = HPSDRHW::HermesLite;   // saved before 2026.12.3
        QVERIFY(RadioIdentityCheck::needsAnswer(info));
        info.modelOverride = HPSDRModel::HERMESLITE;   // the operator's choice
        QVERIFY(!RadioIdentityCheck::needsAnswer(info));
        info.modelOverride = HPSDRModel::FIRST;
        info.firmwareVersion = 74;   // a Hermes Lite that answered
        QVERIFY(!RadioIdentityCheck::needsAnswer(info));
        QVERIFY(!RadioIdentityCheck::needsAnswer(reply()));
    }

    // A scan completes the saved entry from the radio's reply, keeps the
    // operator's part of it, and touches no other entry.
    void aReplyCompletesOnlyItsOwnEntry()
    {
        AppSettings& settings = AppSettings::instance();
        settings.saveRadio(typed(), true, true);
        RadioInfo other = typed();
        other.macAddress = QStringLiteral("AA:AA:AA:AA:AA:AA");   // another radio, same address
        settings.saveRadio(other, false, false);
        RadioInfo chosen = typed();
        chosen.macAddress = reply().macAddress;
        chosen.modelOverride = HPSDRModel::HERMES;
        chosen.boardType = HPSDRHW::Hermes;
        settings.saveRadio(chosen, false, false);

        QVERIFY(RadioIdentityCheck::completeSavedRadios(reply()));
        const auto saved = settings.savedRadio(typed().macAddress);
        QVERIFY(saved.has_value());
        QCOMPARE(saved->info.boardType, HPSDRHW::Saturn);
        QCOMPARE(saved->info.protocol, ProtocolVersion::Protocol2);
        QCOMPARE(saved->info.firmwareVersion, 27);
        QCOMPARE(saved->info.reportedReceivers, 10);
        QCOMPARE(saved->info.name, typed().name);
        QCOMPARE(saved->info.port, typed().port);
        QCOMPARE(saved->info.modelOverride, HPSDRModel::FIRST);
        QVERIFY(saved->pinToMac);
        QVERIFY(saved->autoConnect);
        QCOMPARE(settings.savedRadio(other.macAddress)->info.boardType, HPSDRHW::Unknown);
        QCOMPARE(settings.savedRadio(chosen.macAddress)->info.boardType, HPSDRHW::Hermes);
        QVERIFY(!RadioIdentityCheck::completeSavedRadios(reply()));
    }

    // An entry with a MAC takes no other radio's answer.
    void anotherRadioAtTheAddressIsRefused()
    {
        Test::P1FakeRadio fake;   // answers as AA:BB:CC:11:22:33
        fake.start();
        RadioDiscovery discovery;
        RadioInfo saved = typed();
        saved.address = fake.localAddress();
        saved.port = fake.localPort();
        saved.macAddress = QStringLiteral("00:00:00:00:00:01");
        RadioIdentityCheck check(&discovery, saved);
        QSignalSpy answered(&check, &RadioIdentityCheck::answered);
        QSignalSpy failed(&check, &RadioIdentityCheck::failed);
        check.start();
        QTRY_COMPARE(failed.count(), 1);
        QCOMPARE(answered.count(), 0);
        const QString reason = failed.first().first().toString();
        QVERIFY(reason.contains(QStringLiteral("AA:BB:CC:11:22:33")));
        QVERIFY(OperatorWording::isPlain(reason));
    }
};

QTEST_MAIN(TstRadioIdentityCheck)
#include "tst_radio_identity_check.moc"
