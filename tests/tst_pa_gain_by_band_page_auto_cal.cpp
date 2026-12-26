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
#include <QFontDatabase>
#include <QGroupBox>
#include <QLabel>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QPushButton>
#include <QTableWidget>

#include "FakePaGainCalibrationHost.h"
#include "fakes/FakeStationLink.h"
#include "core/AppSettings.h"
#include "core/HpsdrModel.h"
#include "core/PaGainCalibrationRun.h"
#include "core/PaGainCalibrationService.h"
#include "core/PaGainCalibrationStatus.h"
#include "core/MoxController.h"
#include "core/accessories/AlexController.h"
#include "core/PaProfileManager.h"
#include "core/RadioStatus.h"
#include "gui/SetupDialog.h"
#include "gui/containers/WorkspaceProfiles.h"
#include "gui/setup/PaSetupPages.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/widgets/ProfileRailDock.h"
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

// The Setup dialog at its smallest size, on PA Gain, over the same bench.
struct DialogBench {
    FakePaHost host;
    RadioModel model;
    std::unique_ptr<SetupDialog> dialog;

    explicit DialogBench(const PaGainCalibrationRun::Timings& timings = fastTimings())
    {
        model.setHpsdrModelForTest(HPSDRModel::ANVELINAPRO3);
        model.setConnectionStateForTest(ConnectionState::Connected);
        primeModelWithProfiles(model);
        model.paGainCalibrationService()->setHostForTest(&host);
        model.paGainCalibrationService()->setTimingsForTest(timings);
        dialog = std::make_unique<SetupDialog>(&model);
        dialog->resize(820, 600);
        dialog->selectPage(QStringLiteral("PA Gain"));
        dialog->show();
        QTest::qWait(50);
    }
    ~DialogBench()
    {
        dialog.reset();
        model.requestPaGainCalibrationStop();
        model.answerPaGainCalibrationKeep(false);
    }
    PaGainByBandPage* page() const { return dialog->findChild<PaGainByBandPage*>(); }
    void showPanel() const
    {
        QTest::qWait(50);
        for (QScrollArea* area : page()->findChildren<QScrollArea*>()) {
            if (area->objectName() != QStringLiteral("paGainTableFrame")) {
                area->verticalScrollBar()->setValue(area->verticalScrollBar()->maximum());
            }
        }
    }
    void start(const QVector<Band>& bands) const
    {
        for (int i = 0; i <= int(Band::Band6m); ++i) {
            page()->calibrationBandCheckForTest(Band(i))->setChecked(bands.contains(Band(i)));
        }
        page()->setLoadConfirmedForTest(true);
        page()->calStartButtonForTest()->click();
    }
    // 20 m calibrated, then 17 m stopped (the keep question) or skipped (done).
    void runOneBand(bool skipLast = false)
    {
        host.trueGain[int(Band::Band20m)] = 48.0;
        start({Band::Band20m, Band::Band17m});
        page()->calGoButtonForTest()->click();
        QTRY_COMPARE_WITH_TIMEOUT(model.paGainCalibrationStatus().state, State::AwaitFull, 30000);
        page()->calGoButtonForTest()->click();
        QTRY_COMPARE_WITH_TIMEOUT(model.paGainCalibrationStatus().state, State::AwaitSteps, 30000);
        (skipLast ? page()->calSkipButtonForTest() : page()->calStopButtonForTest())->click();
        QTRY_COMPARE_WITH_TIMEOUT(model.paGainCalibrationStatus().state,
                     skipLast ? State::Done : State::AskKeep, 30000);
    }
};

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
    void escape_stops_the_run_from_any_window();
    void one_escape_stops_the_run_with_the_profile_rail_open_data();
    void one_escape_stops_the_run_with_the_profile_rail_open();
    void hiding_the_page_stops_a_run();
    void hiding_the_page_leaves_the_keep_question_open();
    void panel_open_on_anvelina_disabled_on_hl2();
    void the_question_names_the_antenna_ports();
    void another_devices_run_is_shown_but_not_answered();
    void another_devices_question_is_answered_here();
    void opening_the_page_shows_the_question();
    void the_words_name_the_watts_of_every_radio();
    void use_max_boxes_sit_under_their_heading();
    void pa_pages_fit_the_smallest_window();
    void captures();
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
    QVERIFY(!model.paGainCalibrationStatus().isActive());
    QCOMPARE(page.calPromptLabelForTest()->text(),
             QStringLiteral("Connect to the radio before calibrating PA gain."));
    QVERIFY(!page.calStartButtonForTest()->isEnabled());
    QCOMPARE(page.calStartButtonForTest()->toolTip(), page.calPromptLabelForTest()->text());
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
        QStringLiteral("20m: last step. Press Go to key TUNE at 100 W")));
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

void TstPaGainByBandPageAutoCal::escape_stops_the_run_from_any_window()
{
    // Another window of the program, which counts the Esc presses it gets.
    class Other : public QWidget {
    public:
        int escapes = 0;
    protected:
        void keyPressEvent(QKeyEvent* event) override
        {
            escapes += event->key() == Qt::Key_Escape ? 1 : 0;
        }
    };
    PaGainCalibrationRun::Timings slow = fastTimings();
    slow.capMs = 600000;
    slow.agreement = -1.0;       // no reading ever settles
    slow.agreementWatts = -1.0;
    Bench b(slow);
    b.page->show();
    Other other;
    other.show();
    other.activateWindow();
    QVERIFY(QTest::qWaitForWindowExposed(&other));

    QTest::keyClick(&other, Qt::Key_Escape);
    QCOMPARE(other.escapes, 1);   // no run: Esc is the other window's

    b.startOn({Band::Band20m});
    b.page->calGoButtonForTest()->click();
    QCOMPARE(b.run().state(), State::StepsKeying);
    QTest::keyClick(&other, Qt::Key_A);
    QCOMPARE(b.run().state(), State::StepsKeying);
    QTest::keyClick(&other, Qt::Key_Escape);
    QCOMPARE(b.run().state(), State::Done);
    QVERIFY(!b.host.keyed);
    QCOMPARE(b.run().message(), QStringLiteral("Stopped by the operator."));
    QCOMPARE(other.escapes, 1);

    QTest::keyClick(&other, Qt::Key_Escape);
    QCOMPARE(other.escapes, 2);   // the run is over

    // At a prompt too.
    b.startOn({Band::Band20m});
    QCOMPARE(b.run().state(), State::AwaitSteps);
    QTest::keyClick(&other, Qt::Key_Escape);
    QCOMPARE(b.run().state(), State::Done);
    QCOMPARE(other.escapes, 2);
}

// The open rail closes on Esc through an application filter of its own.
void TstPaGainByBandPageAutoCal::one_escape_stops_the_run_with_the_profile_rail_open_data()
{
    QTest::addColumn<bool>("openWhileKeyed");
    QTest::newRow("opened at the prompt") << false;
    QTest::newRow("opened while keyed") << true;
}

void TstPaGainByBandPageAutoCal::one_escape_stops_the_run_with_the_profile_rail_open()
{
    QFETCH(bool, openWhileKeyed);
    PaGainCalibrationRun::Timings slow = fastTimings();
    slow.capMs = 600000;
    slow.agreement = -1.0;       // no reading ever settles
    slow.agreementWatts = -1.0;
    Bench b(slow);
    b.page->show();
    WorkspaceProfiles profiles(AppSettings::instance(), nullptr);
    QWidget main;
    main.resize(1000, 300);
    auto* bar = new QWidget(&main);
    bar->setGeometry(0, 0, 1000, 32);
    auto* title = new QLabel(QStringLiteral("NereusSDR"), bar);
    title->setGeometry(400, 0, 200, 32);
    ProfileRailDock rail(&profiles, title, &main, bar);
    main.show();
    main.activateWindow();
    QVERIFY(QTest::qWaitForWindowExposed(&main));

    b.startOn({Band::Band20m});
    QCOMPARE(b.run().state(), State::AwaitSteps);
    if (!openWhileKeyed) { rail.open(); }
    b.page->calGoButtonForTest()->click();
    QCOMPARE(b.run().state(), State::StepsKeying);
    if (openWhileKeyed) { rail.open(); }
    QVERIFY(rail.isOpen());
    QTest::keyClick(&main, Qt::Key_Escape);
    QCOMPARE(b.run().state(), State::Done);
    QVERIFY(!b.host.keyed);

    // With the run over, Esc is the rail's again.
    QVERIFY(rail.isOpen());
    QTest::keyClick(&main, Qt::Key_Escape);
    QVERIFY(!rail.isOpen());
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

void TstPaGainByBandPageAutoCal::the_question_names_the_antenna_ports()
{
    RadioModel model;
    model.setHpsdrModelForTest(HPSDRModel::ANVELINAPRO3);
    primeModelWithProfiles(model);
    PaGainByBandPage page(&model);
    QString asked = page.calibrationLoadQuestionForTest({Band::Band20m, Band::Band40m});
    QVERIFY2(asked.startsWith(QStringLiteral(
                 "Is a 50 ohm dummy load connected to the correct antenna port (ANT1)?")),
             qPrintable(asked));
    model.alexControllerMutable().setTxAnt(Band::Band40m, 2);
    asked = page.calibrationLoadQuestionForTest({Band::Band20m, Band::Band40m});
    QVERIFY2(asked.contains(QStringLiteral("(ANT1 for 20m; ANT2 for 40m)")), qPrintable(asked));
    QVERIFY(page.calibrationLoadQuestionForTest({Band::Band40m}).contains(QStringLiteral("(ANT2)")));
}

// A run a paired device started: this window says so, cannot answer it, and
// can still stop it.
void TstPaGainByBandPageAutoCal::another_devices_run_is_shown_but_not_answered()
{
    Bench b;
    KeyerIdentity phone;
    phone.deviceId = QByteArrayLiteral("some-device");
    phone.source = PttMode::Manual;
    b.page->show();
    QCOMPARE(b.model.paGainCalibrationService()->startFor(phone, {Band::Band20m}), QString());
    QVERIFY(!b.model.paGainCalibrationMine());
    QVERIFY(b.page->calPromptLabelForTest()->text().contains(QStringLiteral("Another device")));
    QVERIFY(!b.page->calStartButtonForTest()->isEnabled());
    QVERIFY(!b.page->calGoButtonForTest()->isEnabled());
    QVERIFY(!b.page->calSkipButtonForTest()->isEnabled());
    QVERIFY(b.page->calGoButtonForTest()->toolTip().contains(QStringLiteral("Another device")));
    // Closing Setup here does not end it.
    b.page->hide();
    QVERIFY(b.run().isActive());
    b.page->show();
    QVERIFY(b.page->calStopButtonForTest()->isEnabled());
    b.page->calStopButtonForTest()->click();
    QVERIFY(!b.run().isActive());
}

// Its operator may be gone, so the question is answered at the radio too.
void TstPaGainByBandPageAutoCal::another_devices_question_is_answered_here()
{
    Bench b;
    b.host.trueGain[int(Band::Band20m)] = 48.0;
    KeyerIdentity phone;
    phone.deviceId = QByteArrayLiteral("some-device");
    phone.source = PttMode::Manual;
    PaGainCalibrationService* service = b.model.paGainCalibrationService();
    QCOMPARE(service->startFor(phone, {Band::Band20m, Band::Band17m}), QString());
    service->go();
    QVERIFY(waitState(b.run(), State::AwaitFull));
    service->go();
    QVERIFY(waitState(b.run(), State::AwaitSteps));
    service->stop();
    QCOMPARE(b.run().state(), State::AskKeep);
    QVERIFY(!b.model.paGainCalibrationMine());
    QVERIFY2(b.page->calPromptLabelForTest()->text().contains(
                 QStringLiteral("Keep the calibration profile active")),
             qPrintable(b.page->calPromptLabelForTest()->text()));
    QVERIFY(b.page->calKeepButtonForTest()->isEnabled());
    QVERIFY(b.page->calRevertButtonForTest()->isEnabled());
    b.page->calKeepButtonForTest()->click();
    QCOMPARE(b.run().state(), State::Done);
    QCOMPARE(*b.host.outcome, PaGainCalibrationHost::CopyOutcome::Keep);
}

// The question sits below the table; opening PA Gain scrolls to it.
void TstPaGainByBandPageAutoCal::opening_the_page_shows_the_question()
{
    DialogBench b;
    b.runOneBand();
    b.dialog->selectPage(QStringLiteral("Hardware Config"));
    for (QScrollArea* area : b.page()->findChildren<QScrollArea*>()) {
        area->verticalScrollBar()->setValue(0);
    }
    b.dialog->hide();
    b.dialog->selectPage(QStringLiteral("PA Gain"));
    b.dialog->show();
    QPushButton* const keep = b.page()->calKeepButtonForTest();
    QTRY_VERIFY(keep->isVisible());
    QTRY_VERIFY(!keep->visibleRegion().isEmpty());
}

// The run stops at 100 W on a 200 W radio, and at a 10 W radio's rating.
void TstPaGainByBandPageAutoCal::the_words_name_the_watts_of_every_radio()
{
    const auto asked = [](HPSDRModel radio, Band band) {
        RadioModel model;
        model.setHpsdrModelForTest(radio);
        primeModelWithProfiles(model);
        PaGainByBandPage page(&model);
        return page.calibrationLoadQuestionForTest({band});
    };
    QVERIFY(asked(HPSDRModel::ANAN8000D, Band::Band20m).contains(QStringLiteral("up to 100 W")));
    QVERIFY(asked(HPSDRModel::ANVELINAPRO3, Band::Band6m).contains(QStringLiteral("up to 75 W")));
    QVERIFY(asked(HPSDRModel::ANAN10, Band::Band20m).contains(QStringLiteral("up to 10 W")));

    Bench b;
    b.model.setHpsdrModelForTest(HPSDRModel::ANAN8000D);
    b.startOn({Band::Band20m});
    const QString prompt = b.page->calPromptLabelForTest()->text();
    QVERIFY2(prompt.contains(QStringLiteral("the last step below 100 W")), qPrintable(prompt));
}

void TstPaGainByBandPageAutoCal::use_max_boxes_sit_under_their_heading()
{
    Bench b;
    b.page->resize(1800, 900);
    b.page->show();
    QVERIFY(QTest::qWaitForWindowExposed(b.page.get()));
    QLabel* heading = nullptr;
    for (QLabel* label : b.page->findChildren<QLabel*>()) {
        if (label->text() == QStringLiteral("Use Max")) {
            heading = label;
        }
    }
    QVERIFY(heading != nullptr);
    const QCheckBox* const box = b.page->useMaxPowerCheckForTest(Band::Band20m);
    const auto center = [&b](const QWidget* w) {
        return w->mapTo(b.page.get(), w->rect().center()).x();
    };
    QVERIFY2(std::abs(center(heading) - center(box)) <= 4,
             qPrintable(QStringLiteral("heading %1, box %2").arg(center(heading)).arg(center(box))));
    QVERIFY(heading->width() < 120);
}

void TstPaGainByBandPageAutoCal::panel_open_on_anvelina_disabled_on_hl2()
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
        model.setConnectionStateForTest(ConnectionState::Connected);
        primeModelWithProfiles(model);
        PaGainByBandPage page(&model);
        page.applyCapabilityVisibility(model.boardCapabilities());
        QVERIFY(page.calibrationPanelForTest()->isVisibleTo(&page));
        QVERIFY(!page.calStartButtonForTest()->isEnabled());
        QCOMPARE(page.calPromptLabelForTest()->text(),
                 QStringLiteral("PA gain calibration is not available on the Hermes Lite 2."));
        QCOMPARE(page.calStartButtonForTest()->toolTip(), page.calPromptLabelForTest()->text());
    }
}

// PA Gain and Watt Meter at the smallest Setup window, idle and with a run's
// prompt and results: the page never scrolls sideways.
void TstPaGainByBandPageAutoCal::pa_pages_fit_the_smallest_window()
{
    if (QFontDatabase::families().isEmpty()) {
        QSKIP("no fonts on this platform plugin, so no text widths to measure");
    }
    for (const bool workspace : {false, true}) {
        WorkspacePreview::setEnabledForTest(workspace);
        const auto undo = qScopeGuard([]() { WorkspacePreview::setEnabledForTest(false); });
        DialogBench b;
        const auto check = [&b](const char* when) {
            QTest::qWait(50);
            for (QScrollArea* area : b.dialog->findChildren<QScrollArea*>()) {
                if (area->isVisible() && area->objectName() != QStringLiteral("paGainTableFrame")) {
                    QVERIFY2(area->horizontalScrollBar()->maximum() == 0,
                             qPrintable(QStringLiteral("%1: %2 scrolls %3").arg(
                                 QLatin1String(when), QString::fromLatin1(area->metaObject()->className()))
                                 .arg(area->horizontalScrollBar()->maximum())));
                }
            }
        };
        b.dialog->selectPage(QStringLiteral("Watt Meter"));
        check("Watt Meter");
        b.dialog->selectPage(QStringLiteral("PA Gain"));
        check("PA Gain");
        b.runOneBand();
        check("PA Gain, asking to keep");
    }
}

void TstPaGainByBandPageAutoCal::captures()
{
    const QString dir = qEnvironmentVariable("NEREUS_PA_CAL_CAPTURE_DIR");
    if (dir.isEmpty()) {
        QSKIP("set NEREUS_PA_CAL_CAPTURE_DIR to save pictures");
    }
    QVERIFY(QDir().mkpath(dir));
    WorkspacePreview::setEnabledForTest(true);
    applyWorkspacePalette(*qApp);
    const auto undo = qScopeGuard([]() { WorkspacePreview::setEnabledForTest(false); });
    const auto save = [&dir](QWidget* w, const char* name) {
        QTest::qWait(100);
        QVERIFY(w->grab().save(QDir(dir).filePath(QLatin1String(name) + QStringLiteral(".png"))));
    };
    {
        DialogBench b;
        b.dialog->selectPage(QStringLiteral("Watt Meter"));
        save(b.dialog.get(), "watt-meter-820x600");
        b.dialog->selectPage(QStringLiteral("PA Gain"));
        save(b.dialog.get(), "pa-gain-top-820x600");
        b.dialog->resize(1700, 1000);
        save(b.dialog.get(), "pa-gain-wide");
        b.dialog->resize(1000, 760);
        b.showPanel();
        save(b.dialog.get(), "pa-gain-idle");
        // The question, from the real Start button, then Cancel.
        QTimer::singleShot(200, b.dialog.get(), [&save]() {
            QWidget* box = QApplication::activeModalWidget();
            if (box) {
                save(box, "pa-gain-question");
                box->close();
            }
        });
        b.page()->calStartButtonForTest()->click();
        QVERIFY(!b.model.paGainCalibrationStatus().isActive());
        // Copy Bands, with a second profile to copy from.
        PaProfileManager* const profiles = b.model.paProfileManager();
        const PaProfile second = *profiles->activeProfile();
        QVERIFY(profiles->saveProfile(QStringLiteral("Bench 100 W"), second));
        QTimer::singleShot(200, b.dialog.get(), [&save]() {
            QWidget* box = QApplication::activeModalWidget();
            if (box) {
                save(box, "copy-bands");
                box->close();
            }
        });
        b.page()->copyBandsButtonForTest()->click();
        b.start({Band::Band20m});
        b.showPanel();
        save(b.dialog.get(), "pa-gain-prompt");
        b.page()->calStopButtonForTest()->click();
    }
    {
        // Mid-run: the meter holds one reading, so the step stays keyed.
        PaGainCalibrationRun::Timings slow = fastTimings();
        slow.capMs = 60000;
        DialogBench b(slow);
        b.start({Band::Band20m});
        b.host.frozenSample = true;
        b.host.lastForward = 9.2;
        b.page()->calGoButtonForTest()->click();
        b.showPanel();
        save(b.dialog.get(), "pa-gain-keyed");
        b.page()->calStopButtonForTest()->click();
    }
    {
        DialogBench b;
        b.host.reflectedRatio = 0.6;
        b.start({Band::Band20m});
        b.page()->calGoButtonForTest()->click();
        QTRY_VERIFY(!b.model.paGainCalibrationStatus().isActive());
        b.showPanel();
        save(b.dialog.get(), "pa-gain-stopped");
    }
    {
        DialogBench b;
        b.runOneBand();
        b.showPanel();
        save(b.dialog.get(), "pa-gain-keep");
    }
    {
        DialogBench b;
        b.runOneBand(/*skipLast=*/true);
        b.showPanel();
        save(b.dialog.get(), "pa-gain-finished");
    }
    {
        // A remote window on a Core from before this.
        RadioModel remote(RadioModel::Role::Remote);
        remote.setHpsdrModelForTest(HPSDRModel::ANVELINAPRO3);
        remote.setConnectionStateForTest(ConnectionState::Connected);
        Test::FakeStationLink link;
        remote.attachStation(&link);
        remote.setStationPaGainCalibrationVersion(0);
        SetupDialog dialog(&remote);
        dialog.setTransmitPermitted(true, QString());
        dialog.setStationSettingsAvailable(true, QString());
        dialog.resize(1000, 760);
        dialog.selectPage(QStringLiteral("PA Gain"));
        dialog.show();
        auto* page = dialog.findChild<PaGainByBandPage*>();
        QVERIFY(page);
        QTest::qWait(100);
        if (auto* area = page->findChild<QScrollArea*>()) {
            area->ensureWidgetVisible(page->calPromptLabelForTest(), 0, 120);
        }
        save(&dialog, "pa-gain-older-core");
    }
}

QTEST_MAIN(TstPaGainByBandPageAutoCal)
#include "tst_pa_gain_by_band_page_auto_cal.moc"
