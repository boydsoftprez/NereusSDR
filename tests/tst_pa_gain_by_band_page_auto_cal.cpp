// tests/tst_pa_gain_by_band_page_auto_cal.cpp  (NereusSDR)
//
// no-port-check: test fixture — no Thetis attribution required.
//
// The PA Gain page's calibration panel, driving the Core's
// PaGainCalibrationService. The service runs on a FakePaHost in place of the
// radio (setHostForTest), with millisecond timings, so every run state can be
// reached without hardware. Covers: band ticks, the dummy-load confirmation,
// a refusal, the prompt and the enabled controls per state, Go / Skip / Stop,
// the editor lock, the progress line, keep or revert, the results table,
// Stop when the page is hidden, and where the panel is shown.

#include <QtTest/QtTest>
#include <QCheckBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>

#include "FakePaGainCalibrationHost.h"
#include "core/HpsdrModel.h"
#include "core/PaGainCalibrationRun.h"
#include "core/PaGainCalibrationService.h"
#include "core/PaProfileManager.h"
#include "core/RadioStatus.h"
#include "gui/SetupDialog.h"
#include "gui/setup/PaSetupPages.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/Band.h"
#include "models/RadioModel.h"

using namespace NereusSDR;
using PaGainCalTest::FakePaHost;
using State = PaGainCalibrationRun::State;

namespace {

constexpr int kWait = 5000;

inline QString testMac() { return QStringLiteral("AA:BB:CC:DD:EE:6B"); }

void primeModelWithProfiles(RadioModel& model)
{
    auto* mgr = model.paProfileManager();
    Q_ASSERT(mgr != nullptr);
    mgr->setMacAddress(testMac());
    mgr->load(HPSDRModel::ANVELINAPRO3);
}

PaGainCalibrationRun::Timings fastTimings()
{
    PaGainCalibrationRun::Timings t;
    t.pollMs = 1;
    t.capMs = 40;
    t.pauseMs = 0;
    t.agreement = 0.02;
    return t;
}

// The host is declared first so it outlives the model's run, whose
// destructor unkeys and ends the copy through it.
struct Bench {
    FakePaHost host;
    RadioModel model;
    std::unique_ptr<PaGainByBandPage> page;

    explicit Bench(const PaGainCalibrationRun::Timings& timings = fastTimings())
    {
        primeModelWithProfiles(model);
        model.paGainCalibrationService()->setHostForTest(&host);
        model.paGainCalibrationService()->setTimingsForTest(timings);
        page = std::make_unique<PaGainByBandPage>(&model);
    }
    ~Bench()
    {
        page.reset();
        model.requestPaGainCalibrationStop();
        model.answerPaGainCalibrationKeep(false);
    }

    const PaGainCalibrationRun& run() const { return *model.paGainCalibrationRun(); }

    // Tick only `bands`, confirm the dummy load and press Start.
    void startOn(const QVector<Band>& bands)
    {
        for (int i = 0; i <= int(Band::Band6m); ++i) {
            const Band b = Band(i);
            page->calibrationBandCheckForTest(b)->setChecked(bands.contains(b));
        }
        page->setLoadConfirmedForTest(true);
        page->calStartButtonForTest()->click();
    }
};

bool waitState(const PaGainCalibrationRun& run, State s)
{
    QElapsedTimer t;
    t.start();
    while (run.state() != s && t.elapsed() < kWait) {
        QTest::qWait(1);
    }
    return run.state() == s;
}

}  // namespace

class TstPaGainByBandPageAutoCal : public QObject {
    Q_OBJECT

private slots:
    void band_ticks_default_to_all_but_6m();
    void declined_load_confirmation_does_not_start();
    void no_ticked_band_is_refused_on_the_page();
    void core_refusal_is_shown_and_the_panel_stays_idle();
    void steps_prompt_enables_go_skip_stop_and_locks_the_editor();
    void full_power_prompt_names_the_power();
    void keying_shows_the_progress_line_and_only_stop();
    void stop_before_a_finished_band_ends_without_asking();
    void stop_after_a_finished_band_asks_keep_or_revert();
    void revert_answer_reaches_the_core();
    void results_table_lists_each_band();
    void escape_is_the_stop_shortcut();
    void hiding_the_page_stops_a_run();
    void hiding_the_page_leaves_the_keep_question_open();
    void panel_shown_on_anvelina_hidden_on_hl2();
};

void TstPaGainByBandPageAutoCal::band_ticks_default_to_all_but_6m()
{
    Bench b;
    for (int i = 0; i <= int(Band::Band10m); ++i) {
        QCheckBox* check = b.page->calibrationBandCheckForTest(Band(i));
        QVERIFY(check != nullptr);
        QVERIFY2(check->isChecked(), qPrintable(bandLabel(Band(i))));
    }
    QCheckBox* six = b.page->calibrationBandCheckForTest(Band::Band6m);
    QVERIFY(six != nullptr);
    QVERIFY(!six->isChecked());
}

void TstPaGainByBandPageAutoCal::declined_load_confirmation_does_not_start()
{
    Bench b;
    b.page->setLoadConfirmedForTest(false);
    b.page->calStartButtonForTest()->click();
    QCOMPARE(b.run().state(), State::Idle);
    QVERIFY(b.host.calls.isEmpty());
}

void TstPaGainByBandPageAutoCal::no_ticked_band_is_refused_on_the_page()
{
    Bench b;
    b.startOn({});
    QCOMPARE(b.run().state(), State::Idle);
    QVERIFY(b.page->calPromptLabelForTest()->text().contains(QStringLiteral("Tick at least one band")));
}

void TstPaGainByBandPageAutoCal::core_refusal_is_shown_and_the_panel_stays_idle()
{
    // No test host: the service checks the real radio, which is not connected.
    RadioModel model;
    primeModelWithProfiles(model);
    PaGainByBandPage page(&model);
    page.setLoadConfirmedForTest(true);
    page.calStartButtonForTest()->click();
    QCOMPARE(model.paGainCalibrationRun()->state(), State::Idle);
    QCOMPARE(page.calPromptLabelForTest()->text(),
             QStringLiteral("Connect to the radio before calibrating PA gain."));
    QVERIFY(page.calStartButtonForTest()->isEnabled());
    QVERIFY(!page.calGoButtonForTest()->isEnabled());
}

void TstPaGainByBandPageAutoCal::steps_prompt_enables_go_skip_stop_and_locks_the_editor()
{
    Bench b;
    QDoubleSpinBox* gain20 = b.page->gainSpinForTest(Band::Band20m);
    QVERIFY(gain20->isEnabled());

    b.startOn({Band::Band20m});
    QCOMPARE(b.run().state(), State::AwaitSteps);
    QVERIFY(b.page->calPromptLabelForTest()->text().startsWith(QStringLiteral("20m: drive steps.")));
    QVERIFY(!b.page->calStartButtonForTest()->isEnabled());
    QVERIFY(b.page->calGoButtonForTest()->isEnabled());
    QVERIFY(b.page->calSkipButtonForTest()->isEnabled());
    QCOMPARE(b.page->calSkipButtonForTest()->text(), QStringLiteral("Skip band"));
    QVERIFY(b.page->calStopButtonForTest()->isEnabled());
    QVERIFY(!b.page->calibrationBandCheckForTest(Band::Band40m)->isEnabled());
    QVERIFY(!b.page->calKeepButtonForTest()->isVisibleTo(b.page.get()));

    // The run writes its own copy: the editor is locked, with the reason.
    QVERIFY(!gain20->isEnabled());
    QCOMPARE(gain20->toolTip(), QStringLiteral("Locked while the PA gain calibration runs."));

    // Skip band ends a one-band run with nothing written.
    b.page->calSkipButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::Done));
    QVERIFY(gain20->isEnabled());
    QVERIFY(b.page->calStartButtonForTest()->isEnabled());
}

void TstPaGainByBandPageAutoCal::full_power_prompt_names_the_power()
{
    Bench b;
    b.host.trueGain[int(Band::Band20m)] = 48.0;
    b.startOn({Band::Band20m});
    b.page->calGoButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::AwaitFull));
    QCOMPARE(b.page->calSkipButtonForTest()->text(), QStringLiteral("Skip band"));
    QVERIFY(b.page->calPromptLabelForTest()->text().startsWith(
        QStringLiteral("20m: full power. Press Go to key TUNE at 100 W")));
    QVERIFY(b.page->calGoButtonForTest()->isEnabled());
}

void TstPaGainByBandPageAutoCal::keying_shows_the_progress_line_and_only_stop()
{
    // A frozen telemetry sample never settles, and a long cap keeps it keyed.
    PaGainCalibrationRun::Timings slow = fastTimings();
    slow.capMs = 60000;
    Bench b(slow);
    b.host.frozenSample = true;
    b.startOn({Band::Band20m});
    b.page->calGoButtonForTest()->click();
    QCOMPARE(b.run().state(), State::StepsKeying);
    QVERIFY(b.host.keyed);

    const QString progress = b.page->calProgressLabelForTest()->text();
    QVERIFY2(progress.startsWith(QStringLiteral("20m | drive steps | target 10 W | forward ")),
             qPrintable(progress));
    QVERIFY2(progress.contains(QStringLiteral("| SWR ")), qPrintable(progress));
    QVERIFY2(progress.endsWith(QStringLiteral("| reading 1")), qPrintable(progress));
    QVERIFY(!b.page->calGoButtonForTest()->isEnabled());
    QVERIFY(!b.page->calSkipButtonForTest()->isEnabled());
    QVERIFY(b.page->calStopButtonForTest()->isEnabled());

    b.page->calStopButtonForTest()->click();
    QVERIFY(!b.host.keyed);
    QVERIFY(b.page->calProgressLabelForTest()->text().isEmpty());
}

void TstPaGainByBandPageAutoCal::stop_before_a_finished_band_ends_without_asking()
{
    Bench b;
    b.startOn({Band::Band20m, Band::Band17m});
    b.page->calStopButtonForTest()->click();
    QCOMPARE(b.run().state(), State::Done);
    QCOMPARE(b.page->calPromptLabelForTest()->text(), QStringLiteral("Stopped by the operator."));
    QVERIFY(!b.page->calKeepButtonForTest()->isVisibleTo(b.page.get()));
    QVERIFY(b.host.outcome.has_value());
    QCOMPARE(*b.host.outcome, PaGainCalibrationHost::CopyOutcome::Delete);
}

void TstPaGainByBandPageAutoCal::stop_after_a_finished_band_asks_keep_or_revert()
{
    Bench b;
    b.host.trueGain[int(Band::Band20m)] = 48.0;
    b.startOn({Band::Band20m, Band::Band17m});
    b.page->calGoButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::AwaitFull));
    b.page->calGoButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::AwaitSteps));
    b.page->calStopButtonForTest()->click();
    QCOMPARE(b.run().state(), State::AskKeep);

    QVERIFY(b.page->calKeepButtonForTest()->isVisibleTo(b.page.get()));
    QVERIFY(b.page->calRevertButtonForTest()->isVisibleTo(b.page.get()));
    QVERIFY(!b.page->calStopButtonForTest()->isEnabled());
    const QString prompt = b.page->calPromptLabelForTest()->text();
    QVERIFY2(prompt.startsWith(QStringLiteral("Stopped by the operator.\n")), qPrintable(prompt));

    b.page->calKeepButtonForTest()->click();
    QCOMPARE(b.run().state(), State::Done);
    QVERIFY(b.host.outcome.has_value());
    QCOMPARE(*b.host.outcome, PaGainCalibrationHost::CopyOutcome::Keep);
    QVERIFY(!b.page->calKeepButtonForTest()->isVisibleTo(b.page.get()));
}

void TstPaGainByBandPageAutoCal::revert_answer_reaches_the_core()
{
    Bench b;
    b.host.trueGain[int(Band::Band20m)] = 48.0;
    b.startOn({Band::Band20m, Band::Band17m});
    b.page->calGoButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::AwaitFull));
    b.page->calGoButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::AwaitSteps));
    b.page->calStopButtonForTest()->click();
    QCOMPARE(b.run().state(), State::AskKeep);
    b.page->calRevertButtonForTest()->click();
    QCOMPARE(b.run().state(), State::Done);
    QCOMPARE(*b.host.outcome, PaGainCalibrationHost::CopyOutcome::Revert);
}

void TstPaGainByBandPageAutoCal::results_table_lists_each_band()
{
    Bench b;
    b.host.trueGain[int(Band::Band20m)] = 48.0;
    b.startOn({Band::Band20m, Band::Band17m});
    b.page->calGoButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::AwaitFull));
    b.page->calGoButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::AwaitSteps));
    b.page->calSkipButtonForTest()->click();   // 17 m: skipped
    QVERIFY(waitState(b.run(), State::Done));

    QTableWidget* table = b.page->calResultTableForTest();
    QVERIFY(table->isVisibleTo(b.page.get()));
    QCOMPARE(table->rowCount(), 2);
    QCOMPARE(table->item(0, 0)->text(), QStringLiteral("20m"));
    QCOMPARE(table->item(0, 1)->text(), QStringLiteral("Complete"));
    QCOMPARE(table->item(0, 2)->text(), QStringLiteral("49.00"));
    QCOMPARE(table->item(0, 3)->text(), QString::number(double(b.host.gain[int(Band::Band20m)]), 'f', 2));
    QVERIFY(table->item(0, 3)->text() != table->item(0, 2)->text());
    QCOMPARE(table->item(1, 0)->text(), QStringLiteral("17m"));
    QCOMPARE(table->item(1, 1)->text(), QStringLiteral("Skipped"));
}

void TstPaGainByBandPageAutoCal::escape_is_the_stop_shortcut()
{
    Bench b;
    QCOMPARE(b.page->calStopButtonForTest()->shortcut(), QKeySequence(Qt::Key_Escape));
}

void TstPaGainByBandPageAutoCal::hiding_the_page_stops_a_run()
{
    Bench b;
    b.page->show();
    QVERIFY(QTest::qWaitForWindowExposed(b.page.get()));
    b.startOn({Band::Band20m});
    QCOMPARE(b.run().state(), State::AwaitSteps);
    b.page->hide();
    QCOMPARE(b.run().state(), State::Done);
    QCOMPARE(b.run().message(), QStringLiteral("Stopped by the operator."));
}

void TstPaGainByBandPageAutoCal::hiding_the_page_leaves_the_keep_question_open()
{
    Bench b;
    b.host.trueGain[int(Band::Band20m)] = 48.0;
    b.page->show();
    QVERIFY(QTest::qWaitForWindowExposed(b.page.get()));
    b.startOn({Band::Band20m, Band::Band17m});
    b.page->calGoButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::AwaitFull));
    b.page->calGoButtonForTest()->click();
    QVERIFY(waitState(b.run(), State::AwaitSteps));
    b.page->calStopButtonForTest()->click();
    QCOMPARE(b.run().state(), State::AskKeep);

    b.page->hide();
    QCOMPARE(b.run().state(), State::AskKeep);
    QVERIFY(!b.host.outcome.has_value());

    // Reopening the page shows the question again.
    b.page->show();
    QVERIFY(b.page->calKeepButtonForTest()->isVisible());
    QVERIFY(b.page->calRevertButtonForTest()->isVisible());
}

void TstPaGainByBandPageAutoCal::panel_shown_on_anvelina_hidden_on_hl2()
{
    {
        RadioModel model;
        model.setHpsdrModelForTest(HPSDRModel::ANVELINAPRO3);
        primeModelWithProfiles(model);
        PaGainByBandPage page(&model);
        page.applyCapabilityVisibility(model.boardCapabilities());
        QVERIFY(page.calibrationPanelForTest()->isVisibleTo(&page));
    }
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::HermesLite);
        primeModelWithProfiles(model);
        PaGainByBandPage page(&model);
        page.applyCapabilityVisibility(model.boardCapabilities());
        QVERIFY(!page.calibrationPanelForTest()->isVisibleTo(&page));
    }
}

QTEST_MAIN(TstPaGainByBandPageAutoCal)
#include "tst_pa_gain_by_band_page_auto_cal.moc"
