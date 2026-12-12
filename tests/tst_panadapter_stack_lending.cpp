// =================================================================
// tests/tst_panadapter_stack_lending.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test infrastructure.
//
// Pan container plan phase 1: PanadapterStack lends a pan to a host widget
// and takes it back; PanadapterSlot, the container item, borrows on show,
// gives back on destruction and before any ancestor is reparented.
// docs/architecture/2026-12-04-pan-container-workspace-plan.md.
//
// Modification history (NereusSDR):
//   2026-12-04 - Written for NereusSDR by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-12-06 - Container zoom leaves a lent pan's overlay buttons at
//                 their built size. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================
#include <QtTest/QtTest>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QSplitter>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include "core/AppSettings.h"
#include "gui/containers/ContainerContentHost.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerWorkspaceStore.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/PanadapterApplet.h"
#include "gui/PanadapterStack.h"
#include "gui/SpectrumOverlayPanel.h"
#include "gui/SpectrumWidget.h"
#include "gui/containers/PanadapterContent.h"
#include "gui/containers/WidgetZoom.h"

using namespace NereusSDR;

namespace {

const QString kPan0 = QStringLiteral("pan-0");
const QString kPan1 = QStringLiteral("pan-1");
const QString kPan2 = QStringLiteral("pan-2");
const QString kPan3 = QStringLiteral("pan-3");

// A stand-in container: a widget with a layout, as a slot is.
struct Host {
    QWidget widget;
    Host() { new QVBoxLayout(&widget); }
};

void settle()
{
    for (int pass = 0; pass < 6; ++pass) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
        QCoreApplication::processEvents(QEventLoop::AllEvents);
    }
}

// How many pans the splitter tree shows, rows included.
int dockedCount(const PanadapterStack& stack)
{
    int n = 0;
    for (PanadapterApplet* applet : stack.allApplets()) {
        if (qobject_cast<QSplitter*>(applet->parentWidget())) { ++n; }
    }
    return n;
}

} // namespace

class TestPanadapterStackLending : public QObject {
    Q_OBJECT
    QString m_isolatedSettingsPath;

private slots:
    void initTestCase()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        const QString profile = QStringLiteral("pan-lending-%1").arg(QCoreApplication::applicationPid());
        AppSettings::setProfileOverride(profile);
        m_isolatedSettingsPath = AppSettings::resolveSettingsPath(profile);
        QCOMPARE(AppSettings::instance().filePath(), m_isolatedSettingsPath);
        AppSettings::instance().clear();
        WorkspacePreview::setEnabledForTest(true);
    }

    void cleanupTestCase() { WorkspacePreview::setEnabledForTest(false); }

    void cleanup()
    {
        if (AppSettings::instance().filePath() == m_isolatedSettingsPath) {
            AppSettings::instance().clear();
        }
    }

    // ── Stack ────────────────────────────────────────────────────────────

    void lend_moves_the_applet_into_the_host_and_out_of_the_splitters()
    {
        PanadapterStack stack;
        stack.applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        Host host;
        PanadapterApplet* applet = stack.panadapter(kPan1);
        QSignalSpy changed(&stack, &PanadapterStack::lendingChanged);

        QVERIFY(stack.lendPanadapter(kPan1, &host.widget));

        QCOMPARE(applet->parentWidget(), &host.widget);
        QVERIFY(stack.isLent(kPan1));
        QCOMPARE(stack.borrowerOf(kPan1), &host.widget);
        // Still the stack's: every lookup the console makes still finds it.
        QCOMPARE(stack.panadapter(kPan1), applet);
        QCOMPARE(stack.count(), 2);
        QCOMPARE(dockedCount(stack), 1);
        QCOMPARE(stack.rootSplitterSizes().size(), 1);
        QVERIFY(changed.size() >= 1);
    }

    void reclaim_puts_the_pan_back_in_the_splitters()
    {
        PanadapterStack stack;
        stack.applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        Host host;
        QVERIFY(stack.lendPanadapter(kPan1, &host.widget));

        stack.reclaimPanadapter(kPan1, &host.widget);

        QVERIFY(!stack.isLent(kPan1));
        QVERIFY(stack.panadapter(kPan1)->parentWidget() != &host.widget);
        QCOMPARE(dockedCount(stack), 2);
        QCOMPARE(stack.rootSplitterSizes().size(), 2);
    }

    void reclaim_by_a_host_that_is_not_the_borrower_does_nothing()
    {
        PanadapterStack stack;
        Host host;
        Host stranger;
        QVERIFY(stack.lendPanadapter(kPan0, &host.widget));

        stack.reclaimPanadapter(kPan0, &stranger.widget);

        QCOMPARE(stack.borrowerOf(kPan0), &host.widget);
        QCOMPARE(stack.panadapter(kPan0)->parentWidget(), &host.widget);
    }

    void lend_refuses_a_missing_pan_a_lent_pan_and_a_host_without_layout()
    {
        PanadapterStack stack;
        Host host;
        Host other;
        QWidget noLayout;

        QVERIFY(!stack.lendPanadapter(kPan3, &host.widget));
        QVERIFY(!stack.lendPanadapter(kPan0, &noLayout));
        QVERIFY(!stack.isLent(kPan0));

        QVERIFY(stack.lendPanadapter(kPan0, &host.widget));
        QVERIFY(!stack.lendPanadapter(kPan0, &other.widget));
        QCOMPARE(stack.borrowerOf(kPan0), &host.widget);
    }

    void a_lent_pan_cannot_float()
    {
        PanadapterStack stack;
        Host host;
        QVERIFY(stack.lendPanadapter(kPan0, &host.widget));

        stack.floatPanadapter(kPan0);

        QVERIFY(!stack.isFloating(kPan0));
        QCOMPARE(stack.panadapter(kPan0)->parentWidget(), &host.widget);
    }

    void lending_a_floating_pan_docks_it_first()
    {
        PanadapterStack stack;
        stack.applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        stack.floatPanadapter(kPan1);
        QVERIFY(stack.isFloating(kPan1));
        Host host;

        QVERIFY(stack.lendPanadapter(kPan1, &host.widget));

        QVERIFY(!stack.isFloating(kPan1));
        QVERIFY(!stack.floatingWindowForTest(kPan1));
        QCOMPARE(stack.panadapter(kPan1)->parentWidget(), &host.widget);
        QCoreApplication::processEvents();   // the dock's deferred refresh
        QCOMPARE(stack.panadapter(kPan1)->parentWidget(), &host.widget);
    }

    // applyLayout brings every floating pan home; a loan must not.
    void lending_leaves_other_floating_pans_floating()
    {
        PanadapterStack stack;
        stack.applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        stack.floatPanadapter(kPan0);
        Host host;

        QVERIFY(stack.lendPanadapter(kPan1, &host.widget));
        QVERIFY(stack.isFloating(kPan0));

        stack.reclaimPanadapter(kPan1, &host.widget);
        QVERIFY(stack.isFloating(kPan0));
    }

    void a_row_left_without_pans_is_dropped()
    {
        PanadapterStack stack;
        stack.applyLayout(QStringLiteral("2x2"), {kPan0, kPan1, kPan2, kPan3});
        QCOMPARE(stack.nestedSplitterSizes().size(), 2);
        Host a;
        Host b;

        QVERIFY(stack.lendPanadapter(kPan2, &a.widget));
        QVERIFY(stack.lendPanadapter(kPan3, &b.widget));

        QCOMPARE(stack.nestedSplitterSizes().size(), 1);
        QCOMPARE(dockedCount(stack), 2);
    }

    void a_layout_change_keeps_a_lent_pan_where_it_is()
    {
        PanadapterStack stack;
        stack.applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        Host host;
        QVERIFY(stack.lendPanadapter(kPan1, &host.widget));

        stack.applyLayout(QStringLiteral("2h"), {kPan0, kPan1});

        QVERIFY(stack.isLent(kPan1));
        QCOMPARE(stack.panadapter(kPan1)->parentWidget(), &host.widget);
        QCOMPARE(dockedCount(stack), 1);
    }

    void removing_a_lent_pan_ends_the_loan()
    {
        PanadapterStack stack;
        stack.applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        Host host;
        QVERIFY(stack.lendPanadapter(kPan1, &host.widget));
        QPointer<PanadapterApplet> applet(stack.panadapter(kPan1));

        stack.applyLayout(QStringLiteral("1"), {kPan0});
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

        QVERIFY(applet.isNull());
        QVERIFY(!stack.isLent(kPan1));
        QVERIFY(!stack.borrowerOf(kPan1));
    }

    // Bench report 2026-12-04 (log 23:17:20): a container popped out and
    // returned. Its pan came back from another window -- render context
    // released, spectrum hidden, rebuild queued -- and in the same tick was
    // lent again inside the console. The queued rebuild skipped it (lent),
    // the lend (same window) queued none: hidden for good, a black pan.
    // Whatever runs first now rebuilds it once, wherever it landed.
    void a_pan_returned_and_lent_again_in_one_tick_is_rebuilt()
    {
        // Nothing is shown: isHidden() is the spectrum's own hide, which the
        // release sets and only the rebuild clears.
        QWidget console;
        auto* consoleLayout = new QVBoxLayout(&console);
        auto* stack = new PanadapterStack(&console);
        consoleLayout->addWidget(stack);
        auto* consoleHost = new QWidget(&console);
        new QVBoxLayout(consoleHost);
        consoleLayout->addWidget(consoleHost);
        Host popped;   // a container popped out: another window
        SpectrumWidget* sw = stack->spectrum(kPan0);
        QVERIFY(sw);

        QVERIFY(stack->lendPanadapter(kPan0, &popped.widget));
        QCoreApplication::processEvents();
        QVERIFY(!sw->isHidden());

        // Back from the other window, and straight into the console's
        // container before the event loop runs.
        stack->reclaimPanadapter(kPan0, &popped.widget);
        QVERIFY(sw->isHidden());
        QVERIFY(stack->lendPanadapter(kPan0, consoleHost));
        QCoreApplication::processEvents();

        QVERIFY(consoleHost->isAncestorOf(sw));
        QVERIFY2(!sw->isHidden(), "the released spectrum was never rebuilt");
    }

    // The same through a float: lending a floating pan docks it first, and
    // the dock's rebuild must not be lost to the lend.
    void a_floating_pan_lent_in_the_console_is_rebuilt()
    {
        QWidget console;
        auto* consoleLayout = new QVBoxLayout(&console);
        auto* stack = new PanadapterStack(&console);
        consoleLayout->addWidget(stack);
        auto* consoleHost = new QWidget(&console);
        new QVBoxLayout(consoleHost);
        consoleLayout->addWidget(consoleHost);
        stack->floatPanadapter(kPan0);
        QCoreApplication::processEvents();
        SpectrumWidget* sw = stack->spectrum(kPan0);

        QVERIFY(stack->lendPanadapter(kPan0, consoleHost));
        QCoreApplication::processEvents();

        QVERIFY(consoleHost->isAncestorOf(sw));
        QVERIFY(!sw->isHidden());
    }

    // ── Slot ─────────────────────────────────────────────────────────────

    void slot_borrows_when_shown_and_gives_back_when_destroyed()
    {
        PanadapterStack stack;
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* slot = new PanadapterSlot(&stack, kPan0, &window);
        layout->addWidget(slot);
        QVERIFY(!slot->holdsPan());

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(slot->holdsPan());
        QCOMPARE(stack.panadapter(kPan0)->window(), &window);
        QVERIFY(slot->placeholderText().isEmpty());

        QPointer<PanadapterApplet> applet(stack.panadapter(kPan0));
        delete slot;

        QVERIFY(applet);   // the slot must not take the pan with it
        QVERIFY(!stack.isLent(kPan0));
        QCOMPARE(applet->window(), &stack);
    }

    // Container zoom never reaches into a pan: its overlay panel places
    // fixed-size buttons by hand, and zoomed they overlapped (bench report
    // 2026-12-06, zoom 1.306).
    void container_zoom_leaves_a_lent_pan_as_built()
    {
        PanadapterStack stack;
        QWidget window;
        auto* body = new QWidget(&window);
        new QVBoxLayout(&window);
        window.layout()->addWidget(body);
        auto* layout = new QVBoxLayout(body);
        auto* slot = new PanadapterSlot(&stack, kPan0, body);
        layout->addWidget(slot);
        window.resize(800, 500);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(slot->holdsPan());
        // The console puts the overlay panel on each pan's spectrum
        // (MainWindow); this test builds it the same way.
        new SpectrumOverlayPanel(stack.panadapter(kPan0)->spectrumWidget());

        QList<QPushButton*> buttons;
        for (QPushButton* button : stack.panadapter(kPan0)->findChildren<QPushButton*>()) {
            if (button->text() == QStringLiteral("+RX") || button->text() == QStringLiteral("ATT")) {
                buttons.append(button);
            }
        }
        QCOMPARE(buttons.size(), 2);
        QList<QSize> before;
        for (const QPushButton* button : buttons) {
            before.append(button->minimumSize());
        }

        WidgetZoom::apply(body, 1.306);
        QCoreApplication::processEvents();

        for (int i = 0; i < buttons.size(); ++i) {
            QCOMPARE(buttons.at(i)->minimumSize(), before.at(i));
            QCOMPARE(WidgetZoom::zoomOf(buttons.at(i)), 1.0);
        }
    }

    // A container popping out: the pan goes home through the stack before
    // the move and comes back in the new window.
    void slot_gives_back_before_an_ancestor_moves_and_borrows_again_after()
    {
        PanadapterStack stack;
        QWidget windowA;
        QWidget windowB;
        new QVBoxLayout(&windowA);
        new QVBoxLayout(&windowB);
        auto* container = new QWidget(&windowA);
        windowA.layout()->addWidget(container);
        auto* containerLayout = new QVBoxLayout(container);
        auto* slot = new PanadapterSlot(&stack, kPan0, container);
        containerLayout->addWidget(slot);
        windowA.show();
        windowB.show();
        QVERIFY(QTest::qWaitForWindowExposed(&windowA));
        QTRY_VERIFY(slot->holdsPan());

        bool heldDuringMove = true;
        // ParentAboutToChange reaches the slot's filter before this one sees
        // the reparent finish; a loan still open here would be the bug.
        container->setParent(&windowB);
        heldDuringMove = stack.panadapter(kPan0)->window() == &windowA;
        QVERIFY(!heldDuringMove);

        windowB.layout()->addWidget(container);
        container->show();
        QTRY_VERIFY(slot->holdsPan());
        QCOMPARE(stack.panadapter(kPan0)->window(), &windowB);
    }

    void slot_waits_for_a_pan_that_does_not_exist_yet()
    {
        PanadapterStack stack;
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* slot = new PanadapterSlot(&stack, kPan3, &window);
        layout->addWidget(slot);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCoreApplication::processEvents();
        QVERIFY(!slot->holdsPan());
        QVERIFY(slot->placeholderText().contains(QStringLiteral("not open")));

        stack.addPanadapter(kPan3);

        QTRY_VERIFY(slot->holdsPan());
    }

    void a_second_slot_for_the_same_pan_shows_where_it_is()
    {
        PanadapterStack stack;
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* first = new PanadapterSlot(&stack, kPan0, &window);
        layout->addWidget(first);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(first->holdsPan());

        auto* second = new PanadapterSlot(&stack, kPan0, &window);
        layout->addWidget(second);
        second->show();
        QCoreApplication::processEvents();

        QVERIFY(first->holdsPan());
        QVERIFY(!second->holdsPan());
        QVERIFY(second->placeholderText().contains(QStringLiteral("another container")));
    }

    void a_preview_slot_never_borrows()
    {
        PanadapterStack stack;
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* preview = new PanadapterSlot(nullptr, kPan0, &window);
        layout->addWidget(preview);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCoreApplication::processEvents();

        QVERIFY(!preview->holdsPan());
        QVERIFY(!stack.isLent(kPan0));
        QCOMPARE(preview->placeholderText(), QStringLiteral("Panadapter 1"));
    }

    // Shutdown with a pan on loan: the stack deletes it while its graphics
    // owner lives; the slot destroyed afterwards must find nothing to return.
    void shutdown_with_a_pan_on_loan_is_orderly()
    {
        auto* stack = new PanadapterStack;
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* slot = new PanadapterSlot(stack, kPan0, &window);
        layout->addWidget(slot);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(slot->holdsPan());

        stack->prepareShutdown();
        QVERIFY(!slot->holdsPan());
        delete slot;
        delete stack;
    }

    // MainWindow deletes its containers before the stack's prepareShutdown.
    // After beginShutdown a pan handed back is retired where it is drawn,
    // never moved back into the closing console.
    void closing_the_console_retires_a_lent_pan_in_place()
    {
        PanadapterStack stack;
        stack.applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        // The stack stays off screen. Qt's offscreen platform cannot move a
        // native child between two shown windows ("does not support
        // setParent"), and its backing store then crashes in clearHash when
        // the first window goes after the second. Cocoa, Windows and xcb
        // keep no such table; this is a limit of the test platform.
        auto* container = new QWidget;
        auto* layout = new QVBoxLayout(container);
        auto* slot = new PanadapterSlot(&stack, kPan1, container);
        layout->addWidget(slot);
        container->show();
        QVERIFY(QTest::qWaitForWindowExposed(container));
        QTRY_VERIFY(slot->holdsPan());
        QPointer<PanadapterApplet> lent(stack.panadapter(kPan1));

        stack.beginShutdown();
        QVERIFY(!stack.lendPanadapter(kPan0, container));
        QCOMPARE(lent->window(), container);
        delete container;

        QVERIFY(lent.isNull());
        QVERIFY(!stack.panadapter(kPan1));
        QVERIFY(!stack.isLent(kPan1));
        QVERIFY(stack.panadapter(kPan0));
    }

    // ── Shown state (phase 3, decision D4) ───────────────────────────────

    void nothing_is_judged_hidden_before_the_console_has_shown()
    {
        PanadapterStack stack;
        QSignalSpy shown(&stack, &PanadapterStack::panShownChanged);

        stack.flushShownStateForTest();

        QVERIFY(stack.isPanShown(kPan0));
        QCOMPARE(shown.size(), 0);
    }

    // Bench report 2026-12-04: closing a container (a hide, never a delete)
    // made its pan vanish with it. The pan goes home and stays shown there;
    // reopening the container takes it back.
    void a_closed_container_sends_its_pan_home_and_takes_it_back()
    {
        // Stack and container in one window, as a docked container sits in
        // the console. (Two shown windows would trip the offscreen
        // platform's native-child limit; see the shutdown test.)
        QWidget console;
        auto* consoleLayout = new QHBoxLayout(&console);
        auto* stack = new PanadapterStack(&console);
        consoleLayout->addWidget(stack);
        auto* container = new QWidget(&console);
        consoleLayout->addWidget(container);
        auto* layout = new QVBoxLayout(container);
        auto* slot = new PanadapterSlot(stack, kPan1, container);
        layout->addWidget(slot);
        stack->applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        console.show();
        QVERIFY(QTest::qWaitForWindowExposed(&console));
        QTRY_VERIFY(slot->holdsPan());
        QSignalSpy shown(stack, &PanadapterStack::panShownChanged);

        container->hide();   // the header's close: a hide, never a delete

        QTRY_VERIFY_WITH_TIMEOUT(!slot->holdsPan(), PanadapterSlot::kReturnDelayMs * 5);
        QVERIFY(stack->isAncestorOf(stack->panadapter(kPan1)));
        QCOMPARE(dockedCount(*stack), 2);
        stack->flushShownStateForTest();
        QVERIFY(stack->isPanShown(kPan1));
        for (const QList<QVariant>& change : std::as_const(shown)) {
            QVERIFY(change.at(1).toBool());
        }

        container->show();
        QTRY_VERIFY(slot->holdsPan());
        QVERIFY(container->isAncestorOf(stack->panadapter(kPan1)));
        QCOMPARE(dockedCount(*stack), 1);
    }

    // A container hidden only for a moment (a move, a rebuild) keeps its pan.
    void a_brief_hide_keeps_the_pan()
    {
        QWidget container;
        PanadapterStack stack;
        auto* layout = new QVBoxLayout(&container);
        auto* slot = new PanadapterSlot(&stack, kPan0, &container);
        layout->addWidget(slot);
        container.show();
        QVERIFY(QTest::qWaitForWindowExposed(&container));
        QTRY_VERIFY(slot->holdsPan());

        // Hidden and shown again with only pending events between, never a
        // wall-clock wait: a loaded machine can overrun any short wait past
        // kReturnDelayMs (seen in an 8-way parallel run).
        container.hide();
        QCoreApplication::processEvents();
        container.show();
        QTest::qWait(PanadapterSlot::kReturnDelayMs * 2);

        QVERIFY(slot->holdsPan());
    }

    // Phase 2: with the main pan area off, a pan left in the stack is shown
    // nowhere and is published hidden; switched back on, shown at once.
    void a_pan_in_a_hidden_pan_area_is_published_hidden_and_back()
    {
        QWidget console;
        auto* consoleLayout = new QVBoxLayout(&console);
        auto* stack = new PanadapterStack(&console);
        consoleLayout->addWidget(stack);
        stack->applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        console.show();
        QVERIFY(QTest::qWaitForWindowExposed(&console));
        stack->flushShownStateForTest();
        QVERIFY(stack->isPanShown(kPan0));
        QSignalSpy shown(stack, &PanadapterStack::panShownChanged);

        stack->hide();
        stack->flushShownStateForTest();

        QVERIFY(!stack->isPanShown(kPan0));
        QVERIFY(!stack->isPanShown(kPan1));
        QCOMPARE(shown.size(), 2);

        stack->show();
        QTRY_VERIFY(stack->isPanShown(kPan0) && stack->isPanShown(kPan1));
        QCOMPARE(shown.size(), 4);
    }

    // A move hides the spectrum for a moment; inside the grace that is not
    // "hidden", so the feed is never stopped and restarted for it.
    void a_move_inside_the_grace_is_not_published()
    {
        PanadapterStack stack;
        stack.show();
        QVERIFY(QTest::qWaitForWindowExposed(&stack));
        QWidget container;
        new QVBoxLayout(&container);
        container.show();
        QVERIFY(QTest::qWaitForWindowExposed(&container));
        QCoreApplication::processEvents();
        QSignalSpy shown(&stack, &PanadapterStack::panShownChanged);

        QVERIFY(stack.lendPanadapter(kPan0, &container));
        QCoreApplication::processEvents();
        stack.reclaimPanadapter(kPan0, &container);
        QTest::qWait(PanadapterStack::kHiddenGraceMs / 3);

        QVERIFY(stack.isPanShown(kPan0));
        for (const QList<QVariant>& change : std::as_const(shown)) {
            QVERIFY(change.at(1).toBool());
        }
    }

    void the_grace_publishes_hidden_on_its_own()
    {
        PanadapterStack stack;
        stack.applyLayout(QStringLiteral("2v"), {kPan0, kPan1});
        stack.show();
        QVERIFY(QTest::qWaitForWindowExposed(&stack));
        QCoreApplication::processEvents();
        QSignalSpy shown(&stack, &PanadapterStack::panShownChanged);

        stack.panadapter(kPan1)->hide();

        QTRY_VERIFY_WITH_TIMEOUT(!stack.isPanShown(kPan1), PanadapterStack::kHiddenGraceMs * 3);
        QCOMPARE(shown.size(), 1);
    }

    // Phase 2: Show Main Pan Area, saved per workspace, announced on every
    // reconcile that changes it (a profile switch commits a whole document).
    void the_pan_area_switch_is_saved_and_announced()
    {
        ContainerContentRegistry registry;
        QTemporaryDir directory;
        AppSettings settings(directory.filePath(QStringLiteral("pan-area.xml")));
        ContainerWorkspaceStore store(settings);
        QWidget dock;
        QSplitter splitter;
        ContainerManager manager(&dock, &splitter);
        manager.setWorkspaceAdapter(&store, &registry);
        ContainerDocument c;
        c.id = QStringLiteral("main");
        c.name = QStringLiteral("Main");
        c.layout = ContentLayout::VerticalStack;
        WorkspaceDocument document;
        document.containers.append(c);
        document.mainContainerId = c.id;
        QCOMPARE(manager.commitWorkspace(document, store.snapshot().revision).status, CommitStatus::Saved);
        QVERIFY(manager.panAreaShown());
        QSignalSpy announced(&manager, &ContainerManager::panAreaShownChanged);

        manager.setPanAreaShown(false);

        QVERIFY(!manager.panAreaShown());
        QVERIFY(store.snapshot().arrangement.panAreaHidden);
        QCOMPARE(announced.size(), 1);
        QCOMPARE(announced.at(0).at(0).toBool(), false);

        manager.setPanAreaShown(false);   // no change, no announcement
        QCOMPARE(announced.size(), 1);

        // A whole document committed with the area shown, as a profile
        // switch does, is announced the same way.
        WorkspaceDocument other = store.snapshot();
        other.arrangement.panAreaHidden = false;
        QCOMPARE(manager.commitWorkspace(other, other.revision).status, CommitStatus::Saved);
        QVERIFY(manager.panAreaShown());
        QCOMPARE(announced.size(), 2);
        QCOMPARE(announced.at(1).at(0).toBool(), true);
    }

    // Bench report 2026-12-04: the pan kept a fixed height however tall the
    // container was made. In a vertical stack it takes the leftover height.
    void the_pan_fills_a_tall_stack_container()
    {
        PanadapterStack stack;
        ContainerContentRegistry registry;
        PanadapterContent::registerContent(registry, &stack);

        QTemporaryDir directory;
        AppSettings settings(directory.filePath(QStringLiteral("pan-station.xml")));
        ContainerWorkspaceStore store(settings);
        QWidget dock;
        QSplitter splitter;
        ContainerManager manager(&dock, &splitter);
        dock.resize(900, 900);
        manager.setWorkspaceAdapter(&store, &registry);

        ContentEntry pan = registry.makeEntry(QString::fromLatin1(PanadapterContent::kTypeId));
        pan.id = QStringLiteral("pan");
        ContainerDocument c;
        c.id = QStringLiteral("station");
        c.name = QStringLiteral("Station");
        c.layout = ContentLayout::VerticalStack;
        c.dockMode = DockMode::OverlayDocked;
        c.geometry = QRect(10, 10, 500, 800);
        c.contents = {pan};
        WorkspaceDocument document;
        document.containers.append(c);
        document.mainContainerId = c.id;
        QCOMPARE(manager.commitWorkspace(document, 0).status, CommitStatus::Saved);
        dock.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dock));
        settle();

        ContainerContentHost* host = manager.contentHost(c.id);
        QVERIFY(host);
        auto* slot = host->findChild<PanadapterSlot*>();
        QVERIFY(slot);
        QVERIFY(slot->property("containerStackFill").toBool());
        QTRY_VERIFY(slot->holdsPan());
        settle();
        // Most of an 800 px container, not the applet's size hint.
        QVERIFY2(slot->height() > 600, qPrintable(QString::number(slot->height())));
        QCOMPARE(stack.panadapter(kPan0)->height(), slot->height());
    }
};

QTEST_MAIN(TestPanadapterStackLending)
#include "tst_panadapter_stack_lending.moc"
