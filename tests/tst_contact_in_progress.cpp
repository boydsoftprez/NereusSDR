// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the contact being entered.
#include "core/AppSettings.h"
#include "core/wavelog/WavelogSync.h"
#include "fakes/FakeLogbookAccess.h"
#include "models/logbook/ActivationInProgress.h"
#include "models/logbook/ContactInProgress.h"
#include "models/SliceModel.h"

#include <QSemaphore>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::FakeLogbookAccess;
using Origin = ContactInProgress::Origin;

namespace {

const QDateTime kNow = QDateTime::fromString("2026-12-20T18:30:15Z", Qt::ISODate);

RadioNow on(qint64 hz, const QString& mode, QChar slice = 'A')
{
    return RadioNow::from(WavelogRadio{{hz, mode, slice}, std::nullopt});
}

QMap<QString, QString> contact(const QString& call, const QString& date, const QString& band, const QString& mode,
                               const QMap<QString, QString>& more = {})
{
    QMap<QString, QString> out{{"CALL", call}, {"QSO_DATE", date}, {"TIME_ON", "120000"}, {"BAND", band}, {"MODE", mode}};
    out.insert(more);
    return out;
}

} // namespace

class TestContactInProgress : public QObject {
    Q_OBJECT
private:
    struct Desk {
        QTemporaryDir dir;
        FakeLogbookAccess log;
        ContactInProgress entry{nullptr, [] { return kNow; }};
        Desk(const QVector<QMap<QString, QString>>& before = {})
        {
            log.openLog(dir.filePath("log.sqlite"));
            log.answer = {{"ok", false}, {"reason", "QRZ is not set up on this Core."}};
            for (const auto& fields : before) { add(fields); }
            entry.setLogbook(&log);
        }
        void add(const QMap<QString, QString>& fields)
        {
            ChangeSet set;
            set.changes = {{QUuid::createUuid(), LogAction::Add, 0, fields}};
            log.apply(set, [](const ApplyResult& result) { QCOMPARE(result.status, ApplyResult::Status::Applied); });
        }
        QVector<LogContact> rows()
        {
            QVector<LogContact> out;
            bool done = false;
            log.worker->ask<QVector<LogContact>>(&log, [](LogbookStore& store) { return store.page({}, {}, 0, -1).rows; },
                                                 [&](const QVector<LogContact>& rows) {
                out = rows;
                done = true;
            });
            [&done] { QTRY_VERIFY(done); }();
            return out;
        }
    };

private slots:
    void namesTheRadiosModeAsAdif()
    {
        QCOMPARE(RadioNow::from(std::nullopt), RadioNow());
        QCOMPARE(on(0, "USB"), RadioNow());
        const RadioNow usb = on(14250300, "USB", 'B');
        QCOMPARE(usb, (RadioNow{14250300, "20m", "SSB", "USB", "B", 0, true}));
        QCOMPARE(on(7030000, "CWL").mode, "CW");
        QCOMPARE(on(7030000, "SAM").mode, "AM");
        QCOMPARE(on(7180000, "RADE2-L").mode, "DIGITALVOICE");
        QCOMPARE(on(7180000, "RADE2-L").submode, "FREEDV");
        QCOMPARE(on(7180000, "RADE2-L").comment, "");
        QCOMPARE(on(7180000, "SPEC").mode, "");
        QCOMPARE(on(7180000, "DSB").mode, "SSB");
    }

    // The radio only says that it is data. No log takes "DIGU" as a mode.
    void asksWhichDataModeItIs()
    {
        for (const char* mode : {"DIGU", "DIGL"}) {
            Desk desk;
            ContactInProgress& entry = desk.entry;
            entry.setRadio(on(14074000, mode));
            entry.setCall("K1ABCD");
            QVERIFY(entry.picksMode());
            QCOMPARE(entry.value("MODE"), "");
            QCOMPARE(entry.problem(), "Choose the mode of this contact.");
            entry.log();
            QVERIFY(desk.log.applied.isEmpty());
            entry.type("MODE", "FT4");
            QCOMPARE(entry.problem(), "");
            entry.log();
            QTRY_VERIFY(!entry.isSaving());
            const LogContact row = desk.rows().first();
            QCOMPARE(row.field("MODE"), "MFSK");
            QCOMPARE(row.field("SUBMODE"), "FT4");
            QCOMPARE(row.field("RST_SENT"), "-10");
        }
    }

    void savesTheModeThatWasPicked_data()
    {
        QTest::addColumn<QString>("radio");
        QTest::addColumn<QString>("picked");
        QTest::addColumn<QString>("mode");
        QTest::addColumn<QString>("submode");
        QTest::addColumn<QString>("report");
        QTest::newRow("RADE as it is") << "RADE2-U" << "" << "DIGITALVOICE" << "FREEDV" << "59";
        QTest::newRow("NORA V2 as it is") << "NORA2" << "" << "DIGITALVOICE" << "" << "59";
        QTest::newRow("PACE V1 to USB") << "PACE" << "USB" << "SSB" << "USB" << "59";
        QTest::newRow("RADE to USB") << "RADE2-U" << "USB" << "SSB" << "USB" << "59";
        QTest::newRow("USB to FreeDV") << "USB" << "FREEDV" << "DIGITALVOICE" << "FREEDV" << "59";
        QTest::newRow("USB to SSB") << "USB" << "SSB" << "SSB" << "" << "59";
        QTest::newRow("USB to FT4") << "USB" << "FT4" << "MFSK" << "FT4" << "-10";
        QTest::newRow("USB to CW") << "USB" << "CW" << "CW" << "" << "599";
        QTest::newRow("the same") << "USB" << "USB" << "SSB" << "USB" << "59";
    }
    void savesTheModeThatWasPicked()
    {
        QFETCH(QString, radio);
        QFETCH(QString, picked);
        QFETCH(QString, mode);
        QFETCH(QString, submode);
        QFETCH(QString, report);
        Desk desk;
        ContactInProgress& entry = desk.entry;
        entry.setRadio(on(14236000, radio));
        entry.setCall("K1ABCD");
        if (!picked.isEmpty()) { entry.type("MODE", picked); }
        QVERIFY(!entry.picksMode());
        QCOMPARE(entry.value("MODE"), mode);
        QCOMPARE(entry.value("SUBMODE"), submode);
        QCOMPARE(entry.value("RST_SENT"), report);
        const bool other = !picked.isEmpty() && picked != radio;
        QCOMPARE(entry.origin("MODE"), other ? Origin::Typed : Origin::Radio);
        entry.log();
        QTRY_VERIFY(!entry.isSaving());
        const LogContact row = desk.rows().first();
        QCOMPARE(row.field("MODE"), mode);
        QCOMPARE(row.field("SUBMODE"), submode);
        QCOMPARE(row.field("RST_SENT"), report);
        // For that contact only.
        entry.setCall("K2ABCD");
        QCOMPARE(entry.origin("MODE"), Origin::Radio);
        QCOMPARE(entry.value("MODE"), on(14236000, radio).mode);
        QCOMPARE(entry.value("SUBMODE"), on(14236000, radio).submode);
    }

    void followsTheRadioAgain()
    {
        ContactInProgress entry;
        entry.setRadio(on(14250000, "USB"));
        const auto picked = [&entry] { return entry.origin("MODE") == Origin::Typed && entry.value("SUBMODE") == "FREEDV"; };
        entry.type("MODE", "FREEDV");
        // Kept while tuning, and on another band.
        entry.setRadio(on(14236000, "USB"));
        entry.setRadio(on(28330000, "USB", 'B'));
        QVERIFY(picked());
        entry.setRadio(on(28330000, "CWU"));
        QCOMPARE(entry.value("MODE"), "CW");
        entry.setRadio(on(28330000, "USB"));
        QCOMPARE(entry.value("SUBMODE"), "USB");
        entry.type("MODE", "FREEDV");
        entry.clear();
        QCOMPARE(entry.value("SUBMODE"), "USB");
        // It comes back with the rest of what a spot replaced.
        entry.setCall("K1ABCD");
        entry.type("NAME", "Alma");
        entry.type("MODE", "FREEDV");
        entry.replaceWith("K2ABCD");
        QCOMPARE(entry.value("SUBMODE"), "USB");
        entry.goBack();
        QVERIFY(picked());
    }

    // ADIF has no name for these modes, so an empty comment gets it.
    void namesTheDigitalVoiceModeInTheComment_data()
    {
        QTest::addColumn<QString>("radio");
        QTest::addColumn<QString>("submode");
        QTest::addColumn<QString>("comment");
        QTest::newRow("NORA V2") << SliceModel::modeName(DSPMode::NORA2) << "" << "NORA V2";
        QTest::newRow("PACE V1") << SliceModel::modeName(DSPMode::PACE) << "" << "PACE V1";
        QTest::newRow("MONDRIAN") << SliceModel::modeName(DSPMode::MONDRIAN) << "" << "MONDRIAN 1";
        QTest::newRow("RADE") << SliceModel::modeName(DSPMode::RADE_U) << "FREEDV" << "";
    }
    void namesTheDigitalVoiceModeInTheComment()
    {
        QFETCH(QString, radio);
        QFETCH(QString, submode);
        QFETCH(QString, comment);
        Desk desk;
        ContactInProgress& entry = desk.entry;
        entry.setRadio(on(14236000, radio));
        QString saved;
        const auto save = [&](const QString& call) {
            entry.setCall(call);
            entry.log();
            QTRY_VERIFY(!entry.isSaving());
            for (const LogContact& row : desk.rows()) {
                if (row.field("CALL") != call) { continue; }
                QCOMPARE(row.field("MODE"), "DIGITALVOICE");
                QCOMPARE(row.field("SUBMODE"), submode);
                saved = row.field("COMMENT");
            }
        };
        QCOMPARE(entry.value("COMMENT"), comment);
        QCOMPARE(entry.origin("COMMENT"), comment.isEmpty() ? Origin::Empty : Origin::Radio);
        save("K1ABCD");
        QCOMPARE(saved, comment);
        // The next contact starts with it again, and what is typed wins.
        QCOMPARE(entry.value("COMMENT"), comment);
        entry.type("COMMENT", "Good copy");
        save("K2ABCD");
        QCOMPARE(saved, "Good copy");
        // Taken out, it stays out for that contact.
        entry.type("COMMENT", "");
        save("K3ABCD");
        QCOMPARE(saved, "");
        QCOMPARE(entry.value("COMMENT"), comment);
    }

    void theFilledCommentFollowsTheMode()
    {
        ContactInProgress entry;
        entry.setRadio(on(14236000, "NORA2"));
        QCOMPARE(entry.value("COMMENT"), "NORA V2");
        entry.setRadio(on(14236000, "PACE"));
        QCOMPARE(entry.value("COMMENT"), "PACE V1");
        // The contact is in a mode of the operator's choice, until the radio's changes.
        entry.type("MODE", "USB");
        QCOMPARE(entry.value("COMMENT"), "");
        entry.setRadio(on(14236000, "MONDRIAN"));
        QCOMPARE(entry.value("SUBMODE"), "");
        QCOMPARE(entry.value("COMMENT"), "MONDRIAN 1");
        entry.setRadio(on(14236000, "RADE-U"));
        QCOMPARE(entry.value("COMMENT"), "");
        entry.setRadio(on(14236000, "NORA2"));
        QCOMPARE(entry.value("COMMENT"), "NORA V2");
        entry.setRadio(on(14236000, "USB"));
        QCOMPARE(entry.value("COMMENT"), "");
        // Typed before or after, it is the operator's.
        entry.type("COMMENT", "Mobile");
        entry.setRadio(on(14236000, "NORA2"));
        QCOMPARE(entry.value("COMMENT"), "Mobile");
        entry.type("COMMENT", "NORA V2, mobile");
        entry.setRadio(on(14236000, "PACE"));
        entry.setRadio(on(14236000, "USB"));
        QCOMPARE(entry.value("COMMENT"), "NORA V2, mobile");
        QCOMPARE(entry.origin("COMMENT"), Origin::Typed);
    }

    // Neither pick turns into the other.
    void aPickInDataIsNotForUsb()
    {
        ContactInProgress entry;
        entry.setRadio(on(14074000, "DIGU"));
        entry.type("MODE", "FT8");
        entry.setRadio(on(14250000, "USB"));
        QCOMPARE(entry.value("MODE"), "SSB");
        QCOMPARE(entry.value("SUBMODE"), "USB");
        QCOMPARE(entry.origin("MODE"), Origin::Radio);
        entry.type("MODE", "FREEDV");
        entry.setRadio(on(14074000, "DIGU"));
        QCOMPARE(entry.value("MODE"), "FT8");
        entry.clear();
        QCOMPARE(entry.value("MODE"), "FT8");
    }

    void aPickedModeCountsForWorkedBefore()
    {
        Desk desk({contact("K1ABCD", "20261220", "20m", "CW")});
        ContactInProgress& entry = desk.entry;
        entry.setRadio(on(14030000, "USB"));
        entry.setCall("K1ABCD");
        QTRY_VERIFY(entry.isLogKnown());
        QVERIFY(!entry.worked().dupe);
        entry.type("MODE", "CW");
        QTRY_VERIFY(entry.worked().dupe);
        entry.type("MODE", "USB");
        QTRY_VERIFY(!entry.worked().dupe);
    }

    // The next callsign was typed while this one was being saved.
    void aPickDoesNotStayForTheNextCallsign()
    {
        Desk desk;
        ContactInProgress& entry = desk.entry;
        entry.setRadio(on(14250000, "USB"));
        entry.setCall("K1ABCD");
        entry.type("MODE", "FREEDV");
        entry.log();
        entry.setCall("K2ABCD");
        QTRY_VERIFY(!entry.isSaving());
        QCOMPARE(entry.call(), "K2ABCD");
        QCOMPARE(entry.value("SUBMODE"), "USB");
        QCOMPARE(desk.rows().first().field("SUBMODE"), "FREEDV");
    }

    // In a split, or with XIT, the station listens somewhere else.
    void savesWhereItTransmitsAndWhereItListens()
    {
        Desk desk;
        ContactInProgress& entry = desk.entry;
        entry.setRadio(RadioNow::from(WavelogRadio{{14205000, "USB", 'B'}, WavelogSlice{14195000, "USB", 'A'}}));
        entry.setCall("K1ABCD");
        entry.log();
        QTRY_VERIFY(!entry.isSaving());
        LogContact row = desk.rows().first();
        QCOMPARE(row.entry.freqMHz, 14.205);
        QCOMPARE(row.field("FREQ_RX").toDouble(), 14.195);
        QCOMPARE(row.field("BAND_RX"), "");
        entry.setRadio(RadioNow::from(WavelogRadio{{14195000, "USB", 'A'}, WavelogSlice{14195000, "USB", 'A'}}));
        entry.setCall("K2ABCD");
        entry.log();
        QTRY_VERIFY(!entry.isSaving());
        const QVector<LogContact> rows = desk.rows();
        QCOMPARE(rows.size(), 2);
        for (const LogContact& one : rows) { QCOMPARE(one.field("FREQ_RX").isEmpty(), one.entry.call == "K2ABCD"); }
    }

    // A second slice on another band is no crossband contact.
    void aSliceOnAnotherBandIsNotWhereItListens()
    {
        const WavelogRadio radio{{14205000, "USB", 'A'}, WavelogSlice{7185000, "LSB", 'B'}};
        Desk desk;
        ContactInProgress& entry = desk.entry;
        const auto logged = [&](const QString& call) {
            entry.setCall(call);
            entry.log();
            [&] { QTRY_VERIFY(!entry.isSaving()); }();
            for (const LogContact& one : desk.rows()) {
                if (one.entry.call == call) { return one; }
            }
            return LogContact();
        };
        entry.setRadio(RadioNow::from(radio));
        LogContact row = logged("K1ABCD");
        QCOMPARE(row.entry.freqMHz, 14.205);
        QCOMPARE(row.entry.band, "20m");
        QCOMPARE(row.field("FREQ_RX"), "");
        QCOMPARE(row.field("BAND_RX"), "");
        // One who does work crossband says so.
        entry.setCall("K2ABCD");
        entry.type("FREQ_RX", "7.185");
        entry.type("BAND_RX", "40m");
        row = logged("K2ABCD");
        QCOMPARE(row.field("FREQ_RX").toDouble(), 7.185);
        QCOMPARE(row.field("BAND_RX"), "40m");
        // XIT moves only what is transmitted.
        entry.setRadio(RadioNow::from(WavelogRadio{{14206200, "USB", 'A'}, WavelogSlice{14205000, "USB", 'A'}}));
        row = logged("K3ABCD");
        QCOMPARE(row.entry.freqMHz, 14.2062);
        QCOMPARE(row.field("FREQ_RX").toDouble(), 14.205);
        // Where a station is heard, for a spot of it.
        QCOMPARE(RadioNow::from(radio).rxHz, 7185000);
    }

    // Without a saved location, the settings know who and where the station is.
    void saysWhoLoggedItWithoutALocation()
    {
        AppSettings::instance().setValue("User/Callsign", "w1xyz");
        AppSettings::instance().setValue("User/GridSquare", "FN31PR");
        const auto tidy = qScopeGuard([] {
            AppSettings::instance().remove("User/Callsign");
            AppSettings::instance().remove("User/GridSquare");
        });
        Desk desk;
        ContactInProgress& entry = desk.entry;
        entry.setRadio(on(14250300, "USB"));
        entry.setCall("K1ABCD");
        // The grid of a park is often only the square.
        QString problem = "not answered";
        entry.activation()->start(Activation::Program::Pota, "US-9004", "FN31", [&problem](const QString& why) { problem = why; });
        QTRY_COMPARE(problem, "");
        entry.log();
        QTRY_VERIFY(!entry.isSaving());
        const LogContact row = desk.rows().first();
        QCOMPARE(row.field("STATION_CALLSIGN"), "W1XYZ");
        QCOMPARE(row.field("MY_GRIDSQUARE"), "FN31pr");
        QCOMPARE(row.field("MY_POTA_REF"), "US-9004");
    }

    void aSpotLeavesAWayBackToWhatWasTyped()
    {
        Desk desk;
        ContactInProgress& entry = desk.entry;
        entry.setCall("K1ABCD");
        entry.replaceWith("K2ABCD"); // Nothing was typed about it.
        QVERIFY(!entry.replaced());
        entry.type("NAME", "Alma");
        entry.replaceWith("ZL1QRA");
        QCOMPARE(entry.call(), "ZL1QRA");
        QCOMPARE(entry.value("NAME"), "");
        entry.replaceWith("ZL2QRB");
        QCOMPARE(entry.replaced().value_or("none"), "K2ABCD");
        entry.goBack();
        QCOMPARE(entry.call(), "K2ABCD");
        QCOMPARE(entry.value("NAME"), "Alma");
        QVERIFY(!entry.replaced());
    }

    void asksQrzOnlyWhenItIsShown()
    {
        Desk desk;
        bool shown = false;
        desk.entry.setLookupShown([&shown] { return shown; });
        desk.entry.setCall("K1ABCD");
        QTest::qWait(3 * ContactInProgress::kLookupMs / 2);
        QCOMPARE(desk.entry.lookup(), ContactInProgress::Lookup::None);
        shown = true;
        QTRY_VERIFY(desk.entry.lookup() != ContactInProgress::Lookup::None);
    }

    void takesDetailsFromTheLogThenQrz()
    {
        Desk desk({contact("K1ABCD", "20250101", "40m", "CW", {{"NAME", "Older"}, {"GRIDSQUARE", "FN42"}}),
                   contact("K1ABCD", "20260101", "20m", "SSB", {{"NAME", "Newer"}})});
        ContactInProgress& entry = desk.entry;
        entry.setCall(" k1abcd ");
        QCOMPARE(entry.value("CALL"), "K1ABCD");
        QTRY_VERIFY(entry.isLogKnown());
        QCOMPARE(entry.value("NAME"), "Newer");
        QCOMPARE(entry.value("GRIDSQUARE"), "FN42");
        QCOMPARE(entry.origin("NAME"), Origin::Log);
        QCOMPARE(entry.origin("QTH"), Origin::Empty);
        entry.answerLookup("K1ABCD", true, {{"call", "K1ABCD"}, {"name", "From QRZ"}, {"city", "Sampleton"}, {"state", "ct"},
                                            {"county", "Sample"}, {"grid", "FN31"}}, {});
        QCOMPARE(entry.value("NAME"), "Newer");
        QCOMPARE(entry.value("QTH"), "Sampleton");
        QCOMPARE(entry.origin("QTH"), Origin::Qrz);
        QCOMPARE(entry.value("CNTY"), "CT,Sample");
        QCOMPARE(entry.value("GRIDSQUARE"), "FN42");
        // A portable station is not at its home address.
        entry.setCall("K1ABCD/P");
        entry.answerLookup("K1ABCD/P", true, {{"call", "K1ABCD"}, {"name", "Sam"}, {"grid", "FN31"}}, {});
        QCOMPARE(entry.value("NAME"), "Sam");
        QCOMPARE(entry.value("GRIDSQUARE"), "");
    }

    void neverReplacesWhatWasTyped()
    {
        Desk desk({contact("K1ABCD", "20260101", "20m", "SSB", {{"NAME", "Logged"}, {"QTH", "Old town"}})});
        ContactInProgress& entry = desk.entry;
        entry.setCall("W1QRA");
        entry.setCall("K1ABCD");
        entry.type("NAME", "Typed");
        entry.answerLookup("W1QRA", true, {{"call", "W1QRA"}, {"name", "Someone else"}, {"city", "Elsewhere"}}, {});
        entry.setPhoto("W1QRA", "picture");
        QVERIFY(entry.record().isEmpty() && entry.photo().isEmpty());
        QTRY_VERIFY(entry.isLogKnown());
        entry.answerLookup("K1ABCD", true, {{"call", "K1ABCD"}, {"name", "From QRZ"}}, {});
        QCOMPARE(entry.value("NAME"), "Typed");
        QCOMPARE(entry.origin("NAME"), Origin::Typed);
        QCOMPARE(entry.value("QTH"), "Old town");
        // Taken out on purpose.
        entry.type("QTH", "");
        QCOMPARE(entry.value("QTH"), "");
        QCOMPARE(entry.origin("QTH"), Origin::Typed);
        // Typed and taken back before anything was known: untouched.
        entry.clear();
        entry.type("NAME", "S");
        entry.type("NAME", "");
        QCOMPARE(entry.origin("NAME"), Origin::Empty);
    }

    void reportsFollowTheModeUntilTouched()
    {
        ContactInProgress entry;
        QCOMPARE(entry.value("RST_SENT"), "59");
        entry.setRadio(on(14030000, "CWU"));
        QCOMPARE(entry.value("RST_SENT"), "599");
        entry.setRadio(on(14074000, "DIGU"));
        entry.type("MODE", "FT8");
        QCOMPARE(entry.value("RST_SENT"), "-10");
        entry.type("MODE", "FT4");
        QCOMPARE(entry.value("RST_RCVD"), "-10");
        entry.type("RST_RCVD", "-17");
        entry.setRadio(on(14250000, "USB"));
        // The pick is for data only.
        QCOMPARE(entry.value("MODE"), "SSB");
        QCOMPARE(entry.value("RST_SENT"), "59");
        QCOMPARE(entry.value("RST_RCVD"), "-17");
        entry.type("RST_SENT", "");
        QCOMPARE(entry.value("RST_SENT"), "");
        entry.clear();
        QCOMPARE(entry.value("RST_SENT"), "59");
        QCOMPARE(entry.value("RST_RCVD"), "59");
    }

    void logsTheSliceAsItWasAtEnter()
    {
        Desk desk;
        ContactInProgress& entry = desk.entry;
        RadioNow radio = on(14205000, "USB");
        entry.setRadioReader([&radio] { return radio; });
        entry.setCall("k1abcd");
        entry.type("NAME", " Sam ");
        entry.type("GRIDSQUARE", "fn42AB");
        radio = on(7030000, "CWL"); // Retuned since it was read last.
        QSignalSpy logged(&entry, &ContactInProgress::logged);
        entry.log();
        radio = on(21300000, "USB");
        entry.setRadio(radio);
        entry.log(); // Pressed twice.
        QTRY_COMPARE(logged.size(), 1);
        QCOMPARE(desk.log.applied.size(), 1);
        const QVector<LogContact> rows = desk.rows();
        QCOMPARE(rows.size(), 1);
        const LogContact& row = rows.first();
        QCOMPARE(row.uid, logged.first().first().toUuid());
        const QMap<QString, QString> want{{"CALL", "K1ABCD"}, {"BAND", "40m"}, {"MODE", "CW"}, {"SUBMODE", ""}, {"RST_SENT", "599"},
                                          {"RST_RCVD", "599"}, {"NAME", "Sam"}, {"GRIDSQUARE", "FN42ab"}, {"QSO_DATE", "20261220"},
                                          {"TIME_ON", "183015"}};
        for (auto it = want.cbegin(); it != want.cend(); ++it) { QCOMPARE(row.field(it.key()), it.value()); }
        QCOMPARE(row.entry.freqMHz, 7.03);
        QCOMPARE(entry.call(), "");
        QCOMPARE(entry.value("NAME"), "");
    }

    void needsABandAndModeWithoutARadio()
    {
        Desk desk;
        ContactInProgress& entry = desk.entry;
        entry.setCall("K1ABCD");
        QVERIFY(entry.picksBand() && entry.picksMode());
        QCOMPARE(entry.problem(), "Choose a band and mode.");
        QSignalSpy refused(&entry, &ContactInProgress::notLogged);
        entry.log();
        QCOMPARE(refused.takeFirst().first().toString(), "Choose a band and mode.");
        entry.type("BAND", "20m");
        QCOMPARE(entry.problem(), "Choose a band and mode.");
        entry.type("MODE", "FT8");
        QCOMPARE(entry.problem(), "");
        QSignalSpy logged(&entry, &ContactInProgress::logged);
        entry.log();
        QTRY_COMPARE(logged.size(), 1);
        const LogEntry row = desk.rows().first().entry;
        QCOMPARE(row.band, "20m");
        QCOMPARE(row.mode, "FT8");
        QCOMPARE(row.rstSent, "-10");
        QCOMPARE(row.freqMHz, 0.0);
        // The next one is on the same band.
        QCOMPARE(entry.value("BAND"), "20m");
        QCOMPARE(entry.problem(), "Enter a callsign.");
        entry.setCall("K1");
        QCOMPARE(entry.problem(), "K1 is not a callsign.");
        entry.setLogbook(nullptr);
        QCOMPARE(entry.problem(), "Pair with the Core to use its logbook.");
    }

    void keepsTheFormWhenTheLogCannotSave()
    {
        FakeLogbookAccess log;
        QTemporaryDir dir;
        log.openLog(dir.path()); // A folder is no log.
        ContactInProgress entry;
        entry.setLogbook(&log);
        entry.setRadio(on(14250000, "USB"));
        entry.setCall("K1ABCD");
        entry.type("COMMENT", "Keep me");
        QSignalSpy refused(&entry, &ContactInProgress::notLogged);
        QSignalSpy logged(&entry, &ContactInProgress::logged);
        entry.log();
        QTRY_COMPARE(refused.size(), 1);
        QVERIFY(!refused.first().first().toString().isEmpty());
        QCOMPARE(entry.call(), "K1ABCD");
        QCOMPARE(entry.value("COMMENT"), "Keep me");
        QVERIFY(logged.isEmpty() && !entry.isSaving());
        log.setDocument({{"problem", "The logbook is damaged."}});
        QCOMPARE(entry.notice(), "The logbook is damaged.");
    }

    void doesNotWaitForQrzOrTheLog()
    {
        Desk desk;
        QSemaphore busy;
        desk.log.worker->ask<bool>(&desk.log, [&busy](LogbookStore&) { busy.acquire(); return true; }, {});
        ContactInProgress& entry = desk.entry;
        entry.setFallback([](const QString&, bool) { return true; }); // Asked, and never answers.
        entry.setRadio(on(14250000, "USB"));
        entry.setCall("K1ABCD");
        entry.lookUpNow();
        QCOMPARE(entry.lookup(), ContactInProgress::Lookup::Waiting);
        entry.type("NAME", "Sam");
        entry.log();
        QCOMPARE(desk.log.applied.size(), 1);
        // On to the next one while that is saved.
        entry.setCall("W1QRA");
        entry.type("COMMENT", "Next");
        busy.release();
        QTRY_VERIFY(!entry.isSaving());
        QCOMPARE(entry.call(), "W1QRA");
        QCOMPARE(entry.value("NAME"), "");
        QCOMPARE(entry.value("COMMENT"), "Next");
        QTRY_VERIFY(entry.isLogKnown());
        QCOMPARE(desk.rows().size(), 1);
    }

    void saysWhatTheContactWouldBe()
    {
        Desk desk({contact("K1ABCD", "20261220", "20m", "SSB", {{"STATE", "CT"}, {"LOTW_QSL_RCVD", "Y"}}),
                   contact("K1ABCD", "20250704", "40m", "CW")});
        ContactInProgress& entry = desk.entry;
        const auto ask = [&](const QString& call, const RadioNow& radio) {
            entry.clear();
            entry.setRadio(radio);
            entry.setCall(call);
            QTRY_VERIFY(entry.isLogKnown());
        };
        ask("K1ABCD", on(14250000, "USB"));
        QVERIFY(entry.worked().dupe);
        QCOMPARE(entry.problem(), ""); // Shown, and does not stop it.
        QCOMPARE(entry.sentence(), "Worked 2 times, last on 20 Dec 2026.");
        QCOMPARE(entry.workedOn(), (QVector<WorkedOn>{{"20m", "PHONE", true}, {"40m", "CW", false}}));
        entry.setRadio(on(14030000, "CWU"));
        QTRY_COMPARE(entry.worked().newMode, true);
        QCOMPARE(entry.sentence(), "Your first 20m CW contact with them. Worked 2 times, last on 20 Dec 2026.");
        entry.setRadio(on(21250000, "USB"));
        QTRY_COMPARE(entry.worked().newBand, true);
        QCOMPARE(entry.sentence(), "Your first 15m contact with them. Worked 2 times, last on 20 Dec 2026.");
        ask("W1QRA", on(14250000, "USB"));
        QCOMPARE(entry.sentence(), "Your first contact with them.");
        QVERIFY(!entry.worked().needQsl);
        // The state is news from QRZ, and nobody there has confirmed.
        entry.answerLookup("W1QRA", true, {{"call", "W1QRA"}, {"state", "VT"}}, {});
        QTRY_VERIFY(entry.worked().needQsl);
        QCOMPARE(entry.worked().needState, "VT");
        ask("W1QRB", on(14250000, "USB"));
        entry.answerLookup("W1QRB", true, {{"call", "W1QRB"}, {"state", "CT"}}, {});
        QTest::qWait(50);
        QVERIFY(!entry.worked().needQsl);
        ask("JA1QRA", on(14250000, "USB"));
        QVERIFY(entry.worked().newCountry);
        QCOMPARE(entry.sentence(), "Your first contact with Japan.");
        entry.setContest("cq-ww-ssb");
        entry.setCall("JA1QRB");
        entry.log();
        QTRY_VERIFY(!entry.isSaving());
        QCOMPARE(desk.rows().size(), 3);
        QCOMPARE(desk.log.applied.last().changes.first().fields.value("CONTEST_ID"), "CQ-WW-SSB");
    }

    void writesTheLocation()
    {
        Desk desk;
        desk.log.worker->ask<bool>(&desk.log, [](LogbookStore& store) {
            return store.saveLocation({{"id", "cabin"}, {"name", "Cabin"}, {"callsign", "w1qra"}, {"grid", "FN54"}, {"watts", 50}});
        }, [](bool ok) { QVERIFY(ok); });
        ContactInProgress& entry = desk.entry;
        entry.setRadio(on(14250000, "USB"));
        entry.setLocation("cabin");
        desk.rows(); // By then it was read.
        for (const char* call : {"K1ABCD", "K1ABCE"}) {
            entry.setCall(call);
            entry.log();
            QTRY_VERIFY(!entry.isSaving());
        }
        LogFilter filter;
        filter.locations = {"cabin"};
        qint64 found = -1;
        desk.log.worker->ask<qint64>(&desk.log, [filter](LogbookStore& store) { return store.page(filter, {}, 0, -1).total; },
                                     [&found](qint64 total) { found = total; });
        QTRY_COMPARE(found, 2);
        const LogContact row = desk.rows().first();
        QCOMPARE(row.field("STATION_CALLSIGN"), "W1QRA");
        QCOMPARE(row.field("MY_GRIDSQUARE"), "FN54");
        QCOMPARE(row.entry.txPowerW, 50.0);
    }

    // At a park the grid is the one entered for it, and never that of home.
    void neverSavesTheGridOfHomeAtAPark()
    {
        struct Case { const char* reference; const char* grid; const char* saved; };
        for (const Case& one : {Case{"US-9004", "", ""}, {"W4C/QR-901", "", ""}, {"US-9004", "EM85aa", "EM85aa"},
                                {"US-9004", "FN54", "FN54ab"}, {nullptr, "", "FN54ab"}}) {
            for (const bool saved : {true, false}) { // Home as a location, or only in the settings.
                AppSettings::instance().setValue("User/Callsign", "W1QRA");
                AppSettings::instance().setValue("User/GridSquare", "FN54ab");
                const auto tidy = qScopeGuard([] {
                    AppSettings::instance().remove("User/Callsign");
                    AppSettings::instance().remove("User/GridSquare");
                });
                Desk desk;
                ContactInProgress& entry = desk.entry;
                entry.setRadio(on(14250000, "USB"));
                if (saved) {
                    desk.log.worker->ask<bool>(&desk.log, [](LogbookStore& store) {
                        return store.saveLocation({{"id", "home"}, {"name", "Home"}, {"callsign", "W1QRB"}, {"grid", "FN54ab"},
                                                   {"watts", 50}});
                    }, [](bool ok) { QVERIFY(ok); });
                    entry.setLocation("home");
                    desk.rows(); // By then it was read.
                }
                if (one.reference) {
                    const auto program = one.reference[0] == 'U' ? Activation::Program::Pota : Activation::Program::Sota;
                    QString problem = "not answered";
                    entry.activation()->start(program, one.reference, one.grid, [&problem](const QString& why) { problem = why; });
                    QTRY_COMPARE(problem, "");
                }
                entry.setCall("K1ABCD");
                entry.log();
                QTRY_VERIFY(!entry.isSaving());
                const QMap<QString, QString> fields = desk.log.applied.last().changes.first().fields;
                QCOMPARE(fields.value("MY_GRIDSQUARE"), one.saved);
                QCOMPARE(fields.contains("MY_GRIDSQUARE"), one.saved[0] != 0);
                QCOMPARE(fields.value("STATION_CALLSIGN"), saved ? "W1QRB" : "W1QRA");
                QCOMPARE(fields.value("TX_PWR"), saved ? "50" : "");
                QCOMPARE(fields.value("APP_NEREUS_LOCATION"), saved ? "home" : "");
                QCOMPARE(fields.contains("MY_POTA_REF") || fields.contains("MY_SOTA_REF"), one.reference != nullptr);
            }
        }
    }

    void fillsBlanksAsOneChange()
    {
        Desk desk({contact("K1ABCD", "20260101", "20m", "SSB", {{"NAME", "Sam"}})});
        ContactInProgress& entry = desk.entry;
        entry.setCall("K1ABCD");
        QTRY_VERIFY(entry.isLogKnown());
        QVERIFY(entry.blanksOf(entry.earlier().first()).isEmpty());
        entry.answerLookup("K1ABCD", true, {{"call", "K1ABCD"}, {"name", "Other"}, {"city", "Sampleton"}, {"grid", "FN31"}}, {});
        QCOMPARE(entry.blanksOf(entry.earlier().first()), QStringList({"GRIDSQUARE", "QTH"}));
        entry.fill(entry.earlier().first());
        QTRY_VERIFY(entry.canUndoFill());
        LogContact row = desk.rows().first();
        QCOMPARE(row.field("NAME"), "Sam");
        QCOMPARE(row.field("QTH"), "Sampleton");
        QCOMPARE(row.rev, 2);
        entry.undoFill();
        QTRY_COMPARE(desk.log.undone.size(), 1);
        row = desk.rows().first();
        QCOMPARE(row.field("QTH"), "");
        QCOMPARE(row.field("GRIDSQUARE"), "");
        QCOMPARE(row.field("NAME"), "Sam");
    }

    void asksTheCoreThenThisComputer()
    {
        FakeLogbookAccess log;
        ContactInProgress entry;
        entry.setLogbook(&log);
        QStringList here;
        entry.setFallback([&](const QString& call, bool asked) {
            here.append(call + (asked ? " asked" : ""));
            return true;
        });
        log.answer = {{"ok", true}, {"found", true}, {"problem", ""}, {"photo", QString::fromLatin1(QByteArray("jpeg").toBase64())},
                      {"record", QJsonObject{{"call", "K1ABCD"}, {"name", "Sam"}, {"photoUrl", "https://example.org/a.jpg"}}}};
        entry.setCall("K1");
        entry.setCall("K1ABCD");
        QVERIFY(log.asked.isEmpty()); // Not at every key.
        QTRY_COMPARE(entry.lookup(), ContactInProgress::Lookup::Found);
        QVERIFY(entry.isFromCore());
        QCOMPARE(entry.photo(), "jpeg");
        QCOMPARE(log.asked.size(), 2);
        QCOMPARE(log.asked.first().value("type").toString(), "lookup");
        log.answer = {{"ok", false}, {"reason", "QRZ is not set up on this Core."}};
        entry.setCall("W1QRA");
        entry.lookUpNow();
        QCOMPARE(here, QStringList("W1QRA asked"));
        QVERIFY(!entry.isFromCore());
        entry.setFallback({});
        entry.lookUpNow();
        QCOMPARE(entry.lookup(), ContactInProgress::Lookup::Failed);
        QCOMPARE(entry.lookupProblem(), "QRZ is not set up on this Core.");
    }

    void knowsWhereTheyAre()
    {
        ContactInProgress entry;
        QVERIFY(!entry.position());
        entry.setCall("JA1QRA");
        QVERIFY(entry.position() && entry.position()->longitudeDeg > 120 && entry.position()->latitudeDeg > 30);
        entry.answerLookup("JA1QRA", true, {{"call", "JA1QRA"}, {"lat", "35.5"}, {"lon", "139.5"}}, {});
        QCOMPARE(entry.position()->latitudeDeg, 35.5);
        entry.type("GRIDSQUARE", "FN42");
        QVERIFY(entry.position()->longitudeDeg < -70);
        // At sea it is not where QRZ has its home.
        entry.clear();
        entry.setCall("JA1QRA/MM");
        QVERIFY(!entry.position());
        entry.answerLookup("JA1QRA/MM", true, {{"call", "JA1QRA/MM"}, {"name", "Taro"}, {"grid", "PM95"}, {"lat", "35.5"}, {"lon", "139.5"}}, {});
        QVERIFY(!entry.position());
        QCOMPARE(entry.value("NAME"), "Taro");
        QCOMPARE(entry.value("GRIDSQUARE"), "");
        entry.type("GRIDSQUARE", "PM51");
        QVERIFY(entry.position());
    }
};

QTEST_MAIN(TestContactInProgress)
#include "tst_contact_in_progress.moc"
