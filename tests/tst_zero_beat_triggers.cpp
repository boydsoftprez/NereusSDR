// no-port-check: test-only. Thetis file names appear only in source-cite
// comments that document which upstream line each assertion verifies.
// No Thetis logic is ported here; this file is NereusSDR-original.
//
// =================================================================
// tests/tst_zero_beat_triggers.cpp  (NereusSDR)
// =================================================================
//
// Zero beat step 4, the triggers that are not a container button (those
// are in tst_other_button_actions): CAT ZZZB on the Core
// (CATCommands.cs:8545-8550 [v2.10.3.15]), the ZeroBeatRIT setting's
// scope, and Setup > General > Options' "Zero Beat -  RIT" box
// (setup.designer.cs:9774-9777 [v2.10.3.15]). The Core's capture is a
// FakeZeroBeatHost that hands over its frame during beginCapture.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-07 - Written for NereusSDR by Simo (IU3QEZ), with AI-assisted
//                implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>
#include <QApplication>
#include <QCheckBox>

#include "CatFixtureHarness.h"
#include "FakeZeroBeatHost.h"
#include "core/AppSettings.h"
#include "core/ZeroBeatService.h"
#include "core/settings/SettingsScope.h"
#include "gui/setup/GeneralOptionsPage.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;
using namespace NereusSDR::ZeroBeatTest;

namespace {

constexpr double kDialHz = 7100000.0;
constexpr double kCarrierOffsetHz = 300.0;
constexpr int kPrimarySlice = 0;    // CatDspFixtureHarness's primary binding
constexpr int kSecondarySlice = 2;  // and its secondary

// Slice `id` in AM at kDialHz with a +-5 kHz filter on stream 0, and the
// fake's frame carrying a carrier kCarrierOffsetHz above the dial. In AM
// the move is the peak's offset (ZeroBeat::deltaHz).
void prepare(RadioModel& model, FakeHost& fake, int id)
{
    model.zeroBeatServiceForTest()->setHostForTest(&fake);
    SliceModel* slice = model.sliceById(id);
    QVERIFY(slice != nullptr);
    slice->setStreamIndex(0);
    slice->setDspMode(DSPMode::AM);
    slice->setFilter(-5000, 5000);
    slice->setFrequency(kDialHz);
    fake.frameOnBegin = frameWithCarrier(kDialHz - kCentreBelowDialHz, kDialHz + kCarrierOffsetHz);
}

bool near(double hz, double expected)
{
    return std::abs(hz - expected) <= kToleranceHz;
}

} // namespace

class TstZeroBeatTriggers : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    // ZZZB; moves the session's primary slice (Thetis's VFO A) and answers
    // nothing, as Thetis returns "". There is no display AVG condition
    // (IU3QEZ, 2026-12-07; for maintainer review): the Core has no display AVG.
    void catZzzb_movesThePrimarySlice()
    {
        RadioModel model;
        CatDspFixtureHarness harness;
        const quint64 session = harness.start(model);
        QVERIFY(session != 0);
        FakeHost fake;
        prepare(model, fake, kPrimarySlice);
        model.sliceById(kSecondarySlice)->setFrequency(kDialHz);

        QCOMPARE(model.catService()->processFrame(session, "ZZZB;"), QByteArray());
        QCOMPARE(fake.begins, 1);
        QVERIFY2(near(model.sliceById(kPrimarySlice)->frequency(), kDialHz + kCarrierOffsetHz),
                 qPrintable(QString::number(model.sliceById(kPrimarySlice)->frequency(), 'f', 1)));
        QCOMPARE(model.sliceById(kSecondarySlice)->frequency(), kDialHz);
    }

    // With ZeroBeatRIT on, ZZZB moves RIT and leaves the dial, as the
    // button does (console.cs:36095-36182 [v2.10.3.15]).
    void catZzzb_usesRitWhenSet()
    {
        RadioModel model;
        CatDspFixtureHarness harness;
        const quint64 session = harness.start(model);
        QVERIFY(session != 0);
        FakeHost fake;
        prepare(model, fake, kPrimarySlice);
        AppSettings::instance().setValue(QLatin1String(ZeroBeatService::kZeroBeatRitKey),
                                         QStringLiteral("True"));

        QCOMPARE(model.catService()->processFrame(session, "ZZZB;"), QByteArray());
        SliceModel* slice = model.sliceById(kPrimarySlice);
        QCOMPARE(slice->frequency(), kDialHz);
        QVERIFY(slice->ritEnabled());
        QVERIFY2(near(slice->ritHz(), kCarrierOffsetHz), qPrintable(QString::number(slice->ritHz())));
    }

    // A request the Core refuses (radio off) answers ?; and changes
    // nothing. Thetis's button returns at !PowerOn and its ZZZB answers "".
    void catZzzb_refusedAnswersError()
    {
        RadioModel model;
        CatDspFixtureHarness harness;
        const quint64 session = harness.start(model);
        QVERIFY(session != 0);
        FakeHost fake;
        prepare(model, fake, kPrimarySlice);
        fake.live = false;

        QCOMPARE(model.catService()->processFrame(session, "ZZZB;"), QByteArrayLiteral("?;"));
        QCOMPARE(fake.begins, 0);
        QCOMPARE(model.sliceById(kPrimarySlice)->frequency(), kDialHz);
    }

    // ZZZB has no read form.
    void catZzzb_readIsRefused()
    {
        RadioModel model;
        CatDspFixtureHarness harness;
        const quint64 session = harness.start(model);
        QVERIFY(session != 0);
        FakeHost fake;
        prepare(model, fake, kPrimarySlice);

        QCOMPARE(model.catService()->processFrame(session, "ZZZB0;"), QByteArrayLiteral("?;"));
        QCOMPARE(fake.begins, 0);
    }

    // The Core reads ZeroBeatRIT, so it is one Station value for the Core
    // and every window on it.
    void zeroBeatRit_isStationScope()
    {
        QCOMPARE(classifySettingsKey(QString::fromLatin1(ZeroBeatService::kZeroBeatRitKey)),
                 SettingsScope::Station);
    }

    // Setup > General > Options: Thetis's text and tooltip, unchecked by
    // default (console.cs:12165 [v2.10.3.15]), and the box writes the key.
    void setupCheckbox_readsAndWritesTheKey()
    {
        RadioModel model;
        {
            GeneralOptionsPage page(&model);
            auto* box = page.findChild<QCheckBox*>(QStringLiteral("chkZeroBeatRIT"));
            QVERIFY(box != nullptr);
            QCOMPARE(box->text(), QStringLiteral("Zero Beat -  RIT"));
            QCOMPARE(box->toolTip(),
                     QStringLiteral("When checked, the zero beat function uses RIT instead of "
                                    "adjusting the VFO directly.  This leaves the transmit "
                                    "frequency alone."));
            QVERIFY(!box->isChecked());
            box->setChecked(true);
            QCOMPARE(AppSettings::instance()
                         .value(QLatin1String(ZeroBeatService::kZeroBeatRitKey))
                         .toString(),
                     QStringLiteral("True"));
            box->setChecked(false);
            QCOMPARE(AppSettings::instance()
                         .value(QLatin1String(ZeroBeatService::kZeroBeatRitKey))
                         .toString(),
                     QStringLiteral("False"));
        }
        AppSettings::instance().setValue(QLatin1String(ZeroBeatService::kZeroBeatRitKey),
                                         QStringLiteral("True"));
        GeneralOptionsPage page(&model);
        auto* box = page.findChild<QCheckBox*>(QStringLiteral("chkZeroBeatRIT"));
        QVERIFY(box != nullptr);
        QVERIFY(box->isChecked());
    }
};

QTEST_MAIN(TstZeroBeatTriggers)
#include "tst_zero_beat_triggers.moc"
