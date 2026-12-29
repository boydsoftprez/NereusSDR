// =================================================================
// tests/tst_pan_flag_positions.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test infrastructure.
//
// Phase 3F: a pan hosting several slices must place each flag at ITS OWN
// slice frequency.
//
// Bench-reported 2026-07-28: "If I add B flag to panadapter 1, A and B are
// still overlaid and stuck on top of each other." The models were already
// correct -- tst_radio_model_slice_lifecycle pins that two slices sharing one
// DDC window hold independent frequencies and independent shift offsets. The
// defect was purely in placement: updateVfoPositions() derived ONE x from the
// pan's single m_vfoHz and moved every flag to it, so the flags tracked
// whichever slice most recently called setVfoFrequency rather than their own.
//
// Second bench report, same shape one step further in: "The pass band of the
// second flag disappears when not active. Let's keep it." drawVfoMarker()
// painted ONE marker per pan from that same m_vfoHz plus the pan's single
// m_filterLowHz/m_filterHighHz pair, so only the most recently tuned slice
// got a shaded passband. The geometry half of that decision now lives in
// SpectrumWidget::sliceMarkerGeometry(), which is what the marker cases below
// pin. The palette regression below also paints those markers into a QImage.
//
// Third bench report, Sub-Epic J, same two flags: "with Slice A selected,
// Slice B's flag covered A's, clipping A's frequency readout to ".955.300"
// instead of "3.955.300"." Both flags were correctly PLACED by the fixes
// above; which one painted on TOP was still wrong. addVfoWidget's raise() at
// creation is a one-shot: updateVfoPositions() -- which runs every render
// frame, see its own comment -- separately raises every visible flag each
// pass in m_vfoWidgets' ascending slice-index order, which puts whichever
// slice has the HIGHER index on top after every frame regardless of which
// one is active. setFrontSliceIndex() is the pin that survives that loop.
// See SpectrumWidget.h/.cpp for the full rationale. Qt's sibling stacking
// order is the parent's QObject::children() list order (raise()/lower() are
// implemented by reordering it), so it is assertable here without a shown,
// rendering QRhiWidget.
//
// Fourth, the markers' colours. Every slice's centre line, edge lines and
// triangle were drawn in slice A's cyan, so with two slices on one pan the
// lines could not be told apart; only the flags carried the slice colour.
// Each marker now takes its own slice's colour, and the slices the operator
// has not selected draw darker with neutral grey edges (AetherSDR's current
// rule, picked by JJ 2026-09-23). The colours are part of
// sliceMarkerGeometry(), so they are pinned here with the rest of the
// marker decision.
//
// Modification history (NereusSDR):
//   2026-11-15: Recording plan Task 6: the more button sits under Record
//               and Play. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-26: CW transmit, a CW flag's passband is drawn from its dial
//               plus the CW receive shift; its centre stays on the dial
//               (R-CW-24, R-CW-45). J.J. Boyd (KG4VCF), AI-assisted via
//               Claude Code.
// =================================================================
#include <QtTest/QtTest>
#include <QApplication>
#include <QDir>
#include <QPointer>
#include <QStandardPaths>
#include <QUuid>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QToolButton>
#include <cmath>

#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/session/media/SpectrumEndpoint.h"
#include "gui/SpectrumWidget.h"
#include "gui/applets/RxApplet.h"
#include <QSet>

#include "gui/StyleConstants.h"
#include "gui/widgets/VfoLevelBar.h"
#include "gui/widgets/VfoWidget.h"
#include "models/SliceModel.h"

#include <algorithm>

using namespace NereusSDR;

namespace {

// 20 m window wide enough that two flags 100 kHz apart land far apart on
// screen and neither hits updatePosition()'s edge-clamp, which would mask a
// placement bug by pinning both to the same clamped x.
constexpr double kCentreHz    = 14'200'000.0;
constexpr double kSpanHz      =    192'000.0;
constexpr double kSliceAHz    = 14'150'000.0;
constexpr double kSliceBHz    = 14'250'000.0;
// Far outside the window above, so it exercises the off-window branch.
constexpr double kOffWindowHz = 14'900'000.0;

// Two deliberately DIFFERENT filters. A wide USB passband next to a narrow CW
// one is the case a single pan-level filter pair cannot represent: reuse the
// pan's edges for both and the CW slice draws a 2.7 kHz band.
constexpr int kUsbLowHz  =  150;
constexpr int kUsbHighHz = 2850;
constexpr int kCwLowHz   = -250;
constexpr int kCwHighHz  =  250;

struct SliceColorCase { int id; QRgb expected; };

bool hasCueAtOpacity(QRgb actual, QRgb cue, int alpha)
{
    const auto near = [alpha](int seen, int channel) {
        return std::abs(seen - qRound(channel * alpha / 255.0)) <= 2;
    };
    return near(qRed(actual), qRed(cue)) && near(qGreen(actual), qGreen(cue))
        && near(qBlue(actual), qBlue(cue));
}

void placePan(SpectrumWidget& w)
{
    w.resize(1200, 500);
    w.setSampleRate(kSpanHz);
    w.setDdcCenterFrequency(kCentreHz);
    w.setFrequencyRange(kCentreHz, kSpanHz);
}

// The most slices any supported radio allows (BoardCapabilities::maxSlices),
// so the colour tests cover every slice letter a real radio can reach.
int largestSliceCount()
{
    int most = 0;
    for (const BoardCapabilities& caps : BoardCapsTable::all()) {
        most = std::max(most, caps.maxSlices);
    }
    return most;
}

// A sibling widget's position in its parent's QObject::children() list IS
// its paint z-order for plain QWidget siblings: raise()/lower() are
// implemented by moving the widget's entry within that same list. Higher
// index = painted later = on top. -1 (no parent) can never collide with a
// real index, so callers can tell "not found" from "at the back". Takes a
// non-const QWidget*: QList<QObject*>::indexOf() cannot match a
// const QWidget* argument (it would drop const on the pointee), and every
// caller here already holds a non-const pointer anyway.
int indexInParent(QWidget* w)
{
    QWidget* parent = w->parentWidget();
    return parent ? parent->children().indexOf(w) : -1;
}

} // namespace

class TestPanFlagPositions : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        const QString profile = QStringLiteral("pan-flag-")
            + QUuid::createUuid().toString(QUuid::WithoutBraces);
        AppSettings::setProfileOverride(profile);
        m_privateConfigDir = AppSettings::resolveConfigDir(profile);
        QVERIFY(!QDir(m_privateConfigDir).exists());
        QCOMPARE(AppSettings::instance().filePath(),
                 m_privateConfigDir + QStringLiteral("/NereusSDR.settings"));
    }

    void cleanupTestCase()
    {
        if (QDir(m_privateConfigDir).exists()) {
            QVERIFY(QDir(m_privateConfigDir).removeRecursively());
        }
    }

    // Context installation must update child widgets synchronously. Painting
    // is disabled throughout so the CPU painter cannot repair a missed trigger.
    void accepted_context_hides_and_restores_flags_and_controls()
    {
        SpectrumWidget w;
        w.setUpdatesEnabled(false);
        w.setWaterfallTickerPausedForTest(true);
        placePan(w);
        w.applyRemoteCtunState(true, true);
        VfoWidget* flag = w.addVfoWidget(1);
        flag->setMode(DSPMode::CWL); // flag extends right from its frequency
        flag->setFrequency(kSliceAHz);
        w.setVfoFrequency(kSliceAHz);
        w.show();
        w.updateVfoPositions(); // seed the pre-context presentation only
        QVERIFY(flag->isVisible());
        QPushButton* close = flag->closeButtonForTest();
        QPushButton* lock = flag->lockButtonForTest();
        QVERIFY(close && lock);
        QVERIFY(close->isVisible());
        QVERIFY(lock->isVisible());
        w.pushWaterfallRowForTest(QVector<float>(w.width(), -100.0f));
        const int historyRows = w.waterfallHistoryRowsForTest();
        QVERIFY(historyRows > 0);
        QSignalSpy tunes(&w, &SpectrumWidget::frequencyClicked);
        QSignalSpy txWindows(&w, &SpectrumWidget::txViewWindowChanged);
        QSignalSpy closes(flag, &VfoWidget::closeRequested);

        SpectrumEndpointContext context;
        context.exactCentreHz = 3'870'000.0;
        context.exactSpanHz = 80'000.0;
        w.setRemoteSpectrumContext(context, context.exactCentreHz, kSpanHz);
        QVERIFY2(flag->isHidden(), "accepted off-window context retained the old flag");
        QVERIFY(close->isHidden());
        QVERIFY(lock->isHidden());
        QCOMPARE(w.waterfallHistoryRowsForTest(), historyRows);
        QVERIFY(w.ctunEnabled());

        context.exactCentreHz = kSliceAHz;
        context.exactSpanHz = kSpanHz;
        w.setRemoteSpectrumContext(context, context.exactCentreHz, kSpanHz);
        QVERIFY(flag->isVisible());
        QVERIFY(close->isVisible());
        QVERIFY(lock->isVisible());
        // The frequency is exactly the centre of the spectrum plot, away
        // from the flag's edge clamps and independent of its earlier x.
        QCOMPARE(flag->x(), (w.width() - w.reservedRightEdgeWidth()) / 2);
        QCOMPARE(w.waterfallHistoryRowsForTest(), historyRows);
        QCOMPARE(flag->frequency(), kSliceAHz);
        QCOMPARE(tunes.count(), 0);
        QCOMPARE(txWindows.count(), 0);
        QCOMPARE(closes.count(), 0);

        // A denied station flag stays denied even when its RF is in view.
        flag->setStationPresentationAllowed(false);
        context.exactCentreHz += 10'000.0;
        w.setRemoteSpectrumContext(context, context.exactCentreHz, kSpanHz);
        QVERIFY(flag->isHidden());
        QVERIFY(close->isHidden());
        QVERIFY(lock->isHidden());
    }

    void accepted_crop_repositions_both_on_window_flags()
    {
        SpectrumWidget w;
        w.setUpdatesEnabled(false);
        placePan(w);
        w.applyRemoteCtunState(true, true);
        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setMode(DSPMode::CWL);
        flagB->setMode(DSPMode::CWL);
        flagA->setFrequency(kCentreHz - 20'000.0);
        flagB->setFrequency(kCentreHz + 20'000.0);
        w.show();
        w.updateVfoPositions(); // seed; never called after the tested crop
        const int oldA = flagA->x();
        const int oldB = flagB->x();

        SpectrumEndpointContext context;
        context.exactCentreHz = kCentreHz + 10'000.0;
        context.exactSpanHz = 100'000.0;
        w.setRemoteSpectrumContext(context, kCentreHz, kSpanHz);
        QVERIFY(flagA->isVisible());
        QVERIFY(flagB->isVisible());
        QCOMPARE(flagA->x(), static_cast<int>(0.2 * (w.width() - w.reservedRightEdgeWidth())));
        QCOMPARE(flagB->x(), static_cast<int>(0.6 * (w.width() - w.reservedRightEdgeWidth())));
        QVERIFY(flagA->x() != oldA);
        QVERIFY(flagB->x() != oldB);
        QVERIFY(flagA->x() < flagB->x());
        QVERIFY(flagA->closeButtonForTest()->isHidden());
        QVERIFY(flagB->closeButtonForTest()->isVisible());

        // Reinstalling identical geometry is a no-op for child placement.
        const QPoint position = flagB->pos();
        w.setRemoteSpectrumContext(context, kCentreHz, kSpanHz);
        QCOMPARE(flagB->pos(), position);
        QVERIFY(flagB->closeButtonForTest()->isVisible());
    }

    // A flag leaving the visible frequency range must retire its sibling
    // controls too: otherwise its old X can close an invisible slice.
    void off_window_flag_hides_its_already_visible_floating_buttons()
    {
        SpectrumWidget w;
        placePan(w);
        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        VfoWidget::SliceAccess controlled;
        controlled.state = VfoWidget::SliceAccess::State::Controlled;
        controlled.line = QStringLiteral("You control");
        flagA->setSliceAccess(controlled);
        flagB->setSliceAccess(controlled);
        flagA->setMode(DSPMode::LSB);
        flagB->setMode(DSPMode::LSB);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);
        w.show();
        QCoreApplication::processEvents();
        w.updateVfoPositions();
        QVERIFY(flagA->isVisible());
        QVERIFY(flagB->isVisible());
        QPushButton* close = flagB->closeButtonForTest();
        QPushButton* lock = flagB->lockButtonForTest();
        QVERIFY(close && lock);
        QVERIFY(flagA->closeButtonForTest()->isHidden());
        QVERIFY(close->isVisible());
        QVERIFY(lock->isVisible());
        QCOMPARE(close->parentWidget(), &w);
        const QPoint oldClosePoint = close->geometry().center();
        QCOMPARE(w.childAt(oldClosePoint), close);
        QSignalSpy closes(flagB, &VfoWidget::closeRequested);

        flagB->setFrequency(kOffWindowHz);
        w.updateVfoPositions();
        QVERIFY(flagB->isHidden());
        QVERIFY(flagA->isVisible());

        // Diagnostic before the invariant: exercise the real hit target if
        // an X remains at the old coordinate. This proves the RED failure
        // can act on B, rather than merely finding an inert painted glyph.
        QWidget* hit = w.childAt(oldClosePoint);
        if (hit == close) {
            QTest::mouseClick(hit, Qt::LeftButton, Qt::NoModifier,
                              hit->mapFrom(&w, oldClosePoint));
            QCOMPARE(closes.count(), 1);
            QCOMPARE(closes.at(0).at(0).toInt(), 1);
            qInfo("Hidden B retained a hit-testable X emitting stable slice ID 1");
        } else {
            QCOMPARE(closes.count(), 0);
        }
        QVERIFY2(close->isHidden(), "off-window B retained its visible sibling X");
        QVERIFY(lock->isHidden());
        QCOMPARE(closes.count(), 0);

        // Returning to the window restores controls, with A's X policy intact.
        flagB->setFrequency(kSliceBHz);
        w.updateVfoPositions();
        QVERIFY(flagB->isVisible());
        QVERIFY(close->isVisible());
        QVERIFY(lock->isVisible());
        QVERIFY(flagA->closeButtonForTest()->isHidden());

        flagB->setStationPresentationAllowed(false);
        QVERIFY(flagB->isHidden());
        QVERIFY(close->isHidden());
        QVERIFY(lock->isHidden());
        flagB->setStationPresentationAllowed(true);
        w.updateVfoPositions();
        QVERIFY(close->isVisible());

        flagB->setFrequency(kOffWindowHz);
        w.updateVfoPositions();
        VfoWidget::SliceAccess listening;
        listening.state = VfoWidget::SliceAccess::State::Listening;
        listening.line = QStringLiteral("Listening");
        flagB->setSliceAccess(listening);
        QVERIFY(close->isHidden());
        QVERIFY(lock->isHidden());
        flagB->setFrequency(kSliceBHz);
        w.updateVfoPositions();
        QVERIFY(close->isVisible());
        // A top-level hide also delivers hide events to visible flags.
        // Same-size parent re-show must restore eligible sibling controls
        // without an unrelated tuning, layout, or access update.
        w.hide();
        QVERIFY(close->isHidden());
        QVERIFY(lock->isHidden());
        w.show();
        QCoreApplication::processEvents();
        QVERIFY(flagA->isVisible());
        QVERIFY(flagB->isVisible());
        QVERIFY2(close->isVisible(), "parent re-show stranded eligible B X without repositioning");
        QVERIFY(lock->isVisible());
        QVERIFY(flagA->closeButtonForTest()->isHidden());
        QSignalSpy stops(flagB, &VfoWidget::stopListeningRequested);
        QTest::mouseClick(close, Qt::LeftButton);
        QCOMPARE(stops.count(), 1);
        QCOMPARE(stops.at(0).at(0).toInt(), 1);
        QCOMPARE(closes.count(), 0);

        QPointer<VfoWidget> retiredFlag(flagB);
        QPointer<QPushButton> retiredClose(close);
        QPointer<QPushButton> retiredLock(lock);
        w.removeVfoWidget(1);
        QVERIFY(retiredFlag.isNull());
        QVERIFY(retiredClose.isNull());
        QVERIFY(retiredLock.isNull());
        VfoWidget* replacement = w.addVfoWidget(1);
        replacement->setFrequency(kSliceBHz);
        w.updateVfoPositions();
        QVERIFY(replacement->isVisible());
        QVERIFY(replacement->closeButtonForTest()->isVisible());
    }

    // Explicit flag hiding survives parent re-show. Off-window and denied
    // presentation flags must not gain controls from the restoration hook.
    void parent_reshow_keeps_explicitly_hidden_flags_and_controls_hidden()
    {
        SpectrumWidget w;
        placePan(w);
        VfoWidget* offWindow = w.addVfoWidget(1);
        VfoWidget* notPresented = w.addVfoWidget(2);
        offWindow->setFrequency(kSliceAHz);
        notPresented->setFrequency(kSliceBHz);
        w.show();
        QCoreApplication::processEvents();
        w.updateVfoPositions();
        QVERIFY(offWindow->closeButtonForTest()->isVisible());
        QVERIFY(notPresented->closeButtonForTest()->isVisible());
        offWindow->setFrequency(kOffWindowHz);
        w.updateVfoPositions();
        notPresented->setStationPresentationAllowed(false);
        QVERIFY(offWindow->isHidden());
        QVERIFY(notPresented->isHidden());
        w.hide();
        w.show();
        QCoreApplication::processEvents();
        QVERIFY(offWindow->isHidden());
        QVERIFY(notPresented->isHidden());
        QVERIFY(offWindow->closeButtonForTest()->isHidden());
        QVERIFY(offWindow->lockButtonForTest()->isHidden());
        QVERIFY(notPresented->closeButtonForTest()->isHidden());
        QVERIFY(notPresented->lockButtonForTest()->isHidden());
    }

    void never_shown_off_window_flag_has_no_floating_hit_targets()
    {
        SpectrumWidget w;
        placePan(w);
        VfoWidget* flag = w.addVfoWidget(1);
        flag->setFrequency(kOffWindowHz);
        w.show();
        QCoreApplication::processEvents();
        w.updateVfoPositions();
        QVERIFY(flag->isHidden());
        QVERIFY(!flag->closeButtonForTest());
        QVERIFY(!flag->lockButtonForTest());
    }
    void slice_letter_and_color_follow_stable_id_through_d_e_b()
    {
        SliceModel d(3), e(4), b(1);
        const QVector<SliceModel*> slices{&d, &e, &b};
        VfoWidget flag;
        RxApplet applet(nullptr, nullptr);
        const SliceModel* order[] = {&d, &e, &b};
        for (const SliceModel* selected : order) {
            const int id = selected->sliceIndex();
            const QString letter(selected->sliceLetter());
            const QColor expected = VfoWidget::sliceColor(id);
            flag.setSliceIndex(id);
            applet.setSliceIndex(id);
            applet.updateSliceButtons(slices, id);

            QLabel* flagBadge = nullptr;
            for (QLabel* label : flag.findChildren<QLabel*>()) {
                if (label->size() == QSize(18, 18)) { flagBadge = label; break; }
            }
            QVERIFY(flagBadge);
            QCOMPARE(flagBadge->text(), letter);
            QCOMPARE(flagBadge->grab().toImage().pixelColor(9, 2), expected);

            QLabel* rxBadge = nullptr;
            for (QLabel* label : applet.findChildren<QLabel*>()) {
                if (label->size() == QSize(20, 20)) { rxBadge = label; break; }
            }
            QVERIFY(rxBadge);
            QCOMPARE(rxBadge->text(), letter);
            QCOMPARE(rxBadge->grab().toImage().pixelColor(10, 2), expected);

            QToolButton* selectedTab = nullptr;
            for (QToolButton* tab : applet.findChildren<QToolButton*>()) {
                if (tab->isChecked() && tab->text() == letter) {
                    selectedTab = tab;
                    break;
                }
            }
            QVERIFY(selectedTab);
            QVERIFY(selectedTab->styleSheet().contains(expected.name()));
        }
    }

    void own_marker_uses_the_flag_slice_color()
    {
        const SliceColorCase cases[] = {{1, 0xffff40ffu}, {2, 0xff40ff40u},
                                       {3, 0xffffff00u}, {4, 0xffffa000u}};
        for (const SliceColorCase item : cases) {
            SpectrumWidget w;
            w.resize(800, 400);
            w.setFrequencyRange(14'200'000.0, 96'000.0);
            VfoWidget* flag = w.addVfoWidget(item.id);
            QVERIFY(flag);
            flag->setFrequency(14'200'000.0);
            flag->setFilter(-2'000, 2'000);
            w.setRxFilterColor(Qt::transparent); // isolate the edge pixel from RX fill
            QImage image(800, 400, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::black);
            {
                QPainter painter(&image);
                w.drawOwnMarkersForTest(painter, QRect(0, 0, 800, 180),
                                        QRect(0, 200, 800, 180));
            }
            QCOMPARE(image.pixel(400, 5), item.expected); // solid triangle
            QVERIFY(hasCueAtOpacity(image.pixel(400, 190), item.expected, 220));
            QVERIFY(hasCueAtOpacity(image.pixel(383, 100), item.expected, 130));
        }
    }

    void shadow_cue_follows_each_slice_color()
    {
        SpectrumWidget w;
        w.resize(800, 400);
        w.setFrequencyRange(14'200'000.0, 96'000.0);
        for (int id = 1; id <= 3; ++id) {
            VfoWidget* flag = w.addVfoWidget(id);
            QVERIFY(flag);
            flag->setFrequency(14'180'000.0 + id * 10'000.0);
            flag->setFilter(-2'000, 2'000);
        }
        w.setThreeDSliceDepth(true);
        const auto bands = w.buildDssShadowBands();
        QCOMPARE(bands.size(), 3);
        QCOMPARE(bands[0].cue, QColor(0xff, 0x40, 0xff));
        QCOMPARE(bands[1].cue, QColor(0x40, 0xff, 0x40));
        QCOMPARE(bands[2].cue, QColor(0xff, 0xff, 0x00));
    }

    void offscreen_arrow_and_rx_badge_follow_active_slice()
    {
        SpectrumWidget w;
        w.resize(800, 400);
        w.setFrequencyRange(14'200'000.0, 96'000.0);
        w.applyRemoteCtunState(true, true);
        for (int id : {1, 2}) {
            VfoWidget* flag = w.addVfoWidget(id);
            QVERIFY(flag);
            flag->setFrequency(14'000'000.0);
        }
        w.setVfoFrequency(14'000'000.0); // left of pinned view
        RxApplet applet(nullptr, nullptr);
        for (const SliceColorCase item : {SliceColorCase{1, 0xffff40ffu},
                                          SliceColorCase{2, 0xff40ff40u}}) {
            w.setFrontSliceIndex(item.id);
            applet.setSliceIndex(item.id);
            QImage image(800, 400, QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::black);
            {
                QPainter painter(&image);
                w.drawOffScreenIndicatorForTest(painter, QRect(0, 0, 800, 180),
                                                QRect(0, 200, 800, 180));
            }
            QCOMPARE(image.pixel(8, 90), item.expected);
            QLabel* badge = nullptr;
            for (QLabel* label : applet.findChildren<QLabel*>()) {
                if (label->text() == QString(QChar('A' + item.id))) { badge = label; break; }
            }
            QVERIFY(badge);
            QCOMPARE(badge->grab().toImage().pixel(10, 2), item.expected);
        }
    }

    // Two slices co-hosted on one pan, tuned 100 kHz apart. Their flags must
    // sit at two different x positions, in frequency order.
    void two_flags_sit_at_their_own_frequencies()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        QVERIFY(flagA);
        QVERIFY(flagB);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);

        // The pan's own VFO marker sits on A -- the state that used to drag
        // B's flag on top of A's.
        w.setVfoFrequency(kSliceAHz);
        w.updateVfoPositions();

        QVERIFY2(flagA->x() != flagB->x(),
                 "co-hosted flags are stacked at one x");
        QVERIFY2(flagB->x() > flagA->x(),
                 "the higher-frequency flag must sit to the right");
    }

    // Same pan, but this time the PAN's VFO is parked on B. A's flag must not
    // follow it: the two are independent.
    void moving_the_pan_vfo_does_not_drag_the_other_flag()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);

        w.setVfoFrequency(kSliceAHz);
        w.updateVfoPositions();
        const int xABefore = flagA->x();

        w.setVfoFrequency(kSliceBHz);
        w.updateVfoPositions();

        QCOMPARE(flagA->x(), xABefore);
    }

    // Transmit takes the view to the carrier and gives it back: the flag is
    // where it was, not where the transmit view had it. DUP changed while
    // keyed swaps the view the same way.
    void the_flag_is_beside_its_line_after_transmit()
    {
        SpectrumWidget w;
        placePan(w);
        VfoWidget* flag = w.addVfoWidget(0);
        flag->setFrequency(kSliceBHz);
        w.setVfoFrequency(kSliceBHz);
        w.updateVfoPositions();
        const int receiveX = flag->x();

        w.setMoxOverlay(true);
        w.setDisplayWindowPreservingHistory(kSliceBHz, w.bandwidth());
        const int transmitX = flag->x();
        QVERIFY(transmitX != receiveX);
        w.setDisplayDuplex(true);
        QCOMPARE(flag->x(), receiveX);
        w.setDisplayDuplex(false);
        w.setDisplayWindowPreservingHistory(kSliceBHz, w.bandwidth());
        QCOMPARE(flag->x(), transmitX);
        w.setMoxOverlay(false);
        QCOMPARE(flag->x(), receiveX);
    }

    // A slice tuned outside this pan's visible window has no x to sit at, so
    // its flag hides -- but only that flag. Before the fix the whole pan's
    // flags hid or showed together off the pan-level off-screen state.
    void an_off_window_flag_hides_without_hiding_its_neighbour()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kOffWindowHz);

        w.setVfoFrequency(kSliceAHz);
        w.updateVfoPositions();

        // isHidden(), not isVisible(): the pan itself is never shown in the
        // harness, so isVisible() is false for every child regardless.
        QVERIFY2(!flagA->isHidden(), "the in-window flag must stay up");
        QVERIFY2(flagB->isHidden(), "the off-window flag must hide");
    }

    // Single-slice pans are the overwhelmingly common case and must be
    // byte-identical to the pre-fix behaviour: one flag, at the pan VFO.
    void a_lone_flag_still_lands_on_the_pan_vfo()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        flagA->setFrequency(kSliceAHz);
        w.setVfoFrequency(kSliceAHz);
        w.updateVfoPositions();
        const int xOnA = flagA->x();

        flagA->setFrequency(kSliceBHz);
        w.setVfoFrequency(kSliceBHz);
        w.updateVfoPositions();

        QVERIFY(flagA->x() > xOnA);
    }

    // ---- Passband markers (second bench report) ----

    // Two co-hosted slices produce TWO markers, each carrying its own centre
    // and its own filter edges. One marker per pan is what made B's passband
    // vanish whenever A was the last slice tuned.
    void two_slices_each_shade_their_own_passband()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        QVERIFY(flagA);
        QVERIFY(flagB);
        flagA->setFrequency(kSliceAHz);
        flagA->setFilter(kUsbLowHz, kUsbHighHz);
        flagB->setMode(DSPMode::CWU);
        flagB->setFrequency(kSliceBHz);
        flagB->setFilter(kCwLowHz, kCwHighHz);
        w.setCwPitchHz(600);

        // Pan-level state parked on A, the state that used to be the only
        // passband drawn.
        w.setVfoFrequency(kSliceAHz);
        w.setFilterOffset(kUsbLowHz, kUsbHighHz);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 2);

        QCOMPARE(geo[0].centreHz, kSliceAHz);
        QCOMPARE(geo[0].originHz, kSliceAHz);
        QCOMPARE(geo[0].filterLowHz, kUsbLowHz);
        QCOMPARE(geo[0].filterHighHz, kUsbHighHz);

        // R-CW-24: the CWU slice's line stays on its dial, its passband is
        // drawn one pitch below it.
        QCOMPARE(geo[1].centreHz, kSliceBHz);
        QCOMPARE(geo[1].originHz, kSliceBHz - 600.0);
        QCOMPARE(geo[1].filterLowHz, kCwLowHz);
        QCOMPARE(geo[1].filterHighHz, kCwHighHz);
    }

    // The operator's words: "The pass band of the second flag disappears when
    // not active." Activating B moves the pan's VFO and filter onto B; A's
    // marker must survive that untouched.
    void the_inactive_slice_keeps_its_passband()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagA->setFilter(kUsbLowHz, kUsbHighHz);
        flagB->setFrequency(kSliceBHz);
        flagB->setFilter(kCwLowHz, kCwHighHz);

        // B becomes the active slice: MainWindow pushes ITS frequency and ITS
        // filter to the hosting pan, overwriting A's.
        w.setVfoFrequency(kSliceBHz);
        w.setFilterOffset(kCwLowHz, kCwHighHz);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 2);
        QCOMPARE(geo[0].centreHz, kSliceAHz);
        QCOMPARE(geo[0].filterLowHz, kUsbLowHz);
        QCOMPARE(geo[0].filterHighHz, kUsbHighHz);
    }

    // Each marker's triangle hangs off ITS OWN flag. drawVfoMarker looked the
    // owner up as m_vfoWidgets[0] unconditionally, so every triangle would
    // have taken slice A's flag height.
    void each_marker_owns_the_flag_its_triangle_hangs_from()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);
        w.setVfoFrequency(kSliceAHz);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 2);
        QCOMPARE(geo[0].flag, static_cast<const VfoWidget*>(flagA));
        QCOMPARE(geo[1].flag, static_cast<const VfoWidget*>(flagB));
    }

    void hidden_foreign_flag_has_no_own_marker_even_offscreen()
    {
        SpectrumWidget w;
        placePan(w);
        VfoWidget* own = w.addVfoWidget(0);
        VfoWidget* foreign = w.addVfoWidget(1);
        own->setFrequency(kSliceAHz);
        foreign->setFrequency(kSliceBHz);
        foreign->setStationPresentationAllowed(false);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 1);
        QCOMPARE(geo.first().flag, static_cast<const VfoWidget*>(own));
        own->setStationPresentationAllowed(false);
        QVERIFY(w.sliceMarkerGeometry().isEmpty());

        SpectrumWidget emptyPan;
        placePan(emptyPan);
        emptyPan.setVfoFrequency(kSliceAHz);
        emptyPan.setOwnSliceMarkerPresentationAllowed(false);
        QVERIFY(emptyPan.sliceMarkerGeometry().isEmpty());
    }

    void hosted_offscreen_arrow_and_shadow_exclude_foreign_slice()
    {
        SpectrumWidget w;
        w.resize(800, 400);
        w.setFrequencyRange(kCentreHz, kSpanHz);
        w.applyRemoteCtunState(true, true);
        VfoWidget* own = w.addVfoWidget(0);
        VfoWidget* foreign = w.addVfoWidget(1);
        own->setFrequency(kSliceAHz);
        own->setFilter(kUsbLowHz, kUsbHighHz);
        foreign->setFrequency(kSliceBHz);
        foreign->setFilter(kCwLowHz, kCwHighHz);
        foreign->setStationPresentationAllowed(false);
        w.setThreeDSliceDepth(true);
        const auto bands = w.buildDssShadowBands();
        QCOMPARE(bands.size(), 1);
        QCOMPARE(bands.first().cue, VfoWidget::sliceColor(0));

        constexpr double kOffscreenLeftHz = 14'000'000.0;
        foreign->setFrequency(kOffscreenLeftHz);
        w.setVfoFrequency(kOffscreenLeftHz);
        w.setFrontSliceIndex(1);
        w.setOwnSliceMarkerPresentationAllowed(false);
        QImage noOwn(800, 400, QImage::Format_ARGB32_Premultiplied);
        noOwn.fill(Qt::black);
        {
            QPainter painter(&noOwn);
            w.drawOffScreenIndicatorForTest(painter, QRect(0, 0, 800, 180),
                                            QRect(0, 200, 800, 180));
        }
        QCOMPARE(noOwn.pixel(8, 90), qRgb(0, 0, 0));

        // A remains owned, but the stale front/pan VFO belongs to foreign B.
        w.setOwnSliceMarkerPresentationAllowed(true);
        QImage foreignSelected(800, 400, QImage::Format_ARGB32_Premultiplied);
        foreignSelected.fill(Qt::black);
        {
            QPainter painter(&foreignSelected);
            w.drawOffScreenIndicatorForTest(painter, QRect(0, 0, 800, 180),
                                            QRect(0, 200, 800, 180));
        }
        QCOMPARE(foreignSelected.pixel(8, 90), qRgb(0, 0, 0));

        own->setFrequency(kOffscreenLeftHz);
        w.setFrontSliceIndex(0);
        QImage ownSelected(800, 400, QImage::Format_ARGB32_Premultiplied);
        ownSelected.fill(Qt::black);
        {
            QPainter painter(&ownSelected);
            w.drawOffScreenIndicatorForTest(painter, QRect(0, 0, 800, 180),
                                            QRect(0, 200, 800, 180));
        }
        QCOMPARE(ownSelected.pixel(8, 90), VfoWidget::sliceColor(0).rgb());
    }

    // Single-slice pans are the common case and must be byte-identical to the
    // pre-fix behaviour: exactly one marker, at the pan VFO, with the pan's
    // filter.
    void a_lone_slice_marker_is_unchanged()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        flagA->setFrequency(kSliceAHz);
        flagA->setFilter(kUsbLowHz, kUsbHighHz);
        w.setVfoFrequency(kSliceAHz);
        w.setFilterOffset(kUsbLowHz, kUsbHighHz);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 1);
        QCOMPARE(geo[0].centreHz, kSliceAHz);
        QCOMPARE(geo[0].filterLowHz, kUsbLowHz);
        QCOMPARE(geo[0].filterHighHz, kUsbHighHz);
        QCOMPARE(geo[0].flag, static_cast<const VfoWidget*>(flagA));
    }

    // wireSliceToSpectrum() seeds the pan's VFO before it builds the flag, and
    // a pan can paint in that window. With no flag to read, the pan falls back
    // to marking its own VFO exactly as it always did.
    void a_pan_with_no_flag_yet_still_marks_its_own_vfo()
    {
        SpectrumWidget w;
        placePan(w);

        w.setVfoFrequency(kSliceAHz);
        w.setFilterOffset(kUsbLowHz, kUsbHighHz);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 1);
        QCOMPARE(geo[0].centreHz, kSliceAHz);
        QCOMPARE(geo[0].filterLowHz, kUsbLowHz);
        QCOMPARE(geo[0].filterHighHz, kUsbHighHz);
        QVERIFY(geo[0].flag == nullptr);
    }

    // A pan with no slice on it at all draws nothing. Guards the m_vfoHz <= 0
    // early-out that the pre-split drawVfoMarker opened with.
    void an_unseeded_pan_draws_no_marker()
    {
        SpectrumWidget w;
        placePan(w);

        QVERIFY(w.sliceMarkerGeometry().isEmpty());
    }

    // ---- Flag z-order (third bench report, Sub-Epic J) ----

    // A is created first, B second. Before the fix, this is exactly the
    // reported bug shape: the higher-index flag (B) always ends up on top
    // after a position pass, whether or not it is the one the operator
    // selected. This case pins that baseline, then pins the fix on top of
    // it in one place, so a reader sees both halves together.
    void the_active_flag_stays_on_top_of_a_higher_index_neighbour()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);
        w.updateVfoPositions();

        QVERIFY2(indexInParent(flagB) > indexInParent(flagA),
                 "baseline: the higher slice index (B) sits on top before "
                 "any selection is made -- this is the reported bug shape");

        // Operator selects A -- the lower slice index, the one the bug
        // buries.
        w.setFrontSliceIndex(0);

        QVERIFY2(indexInParent(flagA) > indexInParent(flagB),
                 "the active flag (A) must come to the front even though "
                 "its neighbour has the higher slice index");
    }

    // updateVfoPositions() runs every render frame (see its own comment)
    // and unconditionally raises every visible flag once per pass, in
    // ascending slice-index order. A raise() that only fires once, at
    // selection time, would be undone by the very next frame. The pin has
    // to be reasserted every pass to hold, which is exactly what a naive
    // "just call raise() when the operator clicks" fix would miss on the
    // bench even with this same test passing once.
    void the_pin_survives_the_next_position_pass()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);
        w.updateVfoPositions();

        w.setFrontSliceIndex(0);
        QVERIFY(indexInParent(flagA) > indexInParent(flagB));

        // Several more render frames, exactly as the live paint/render cycle
        // would drive them, with no further selection in between.
        w.updateVfoPositions();
        w.updateVfoPositions();
        w.updateVfoPositions();

        QVERIFY2(indexInParent(flagA) > indexInParent(flagB),
                 "the pin must survive updateVfoPositions(), which runs "
                 "every frame and otherwise re-applies ascending-index order");
    }

    // The close/lock/record/play buttons are parented to the SpectrumWidget,
    // not to the flag (see VfoWidget::destroyFloatingButtons), so raising
    // the flag body alone can leave its own buttons stranded behind a flag
    // that used to sit above it -- a flag on top with a dead button column
    // showing through underneath. The active flag's buttons must front with
    // it.
    void the_active_flags_own_buttons_come_to_the_front_with_it()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);
        // First position pass lazily builds each flag's floating buttons.
        w.updateVfoPositions();

        QPushButton* aClose = flagA->closeButtonForTest();
        QVERIFY2(aClose, "buttons must exist after the first position pass");

        w.setFrontSliceIndex(0);

        QVERIFY2(indexInParent(aClose) > indexInParent(flagB),
                 "flag A's own close button must front with flag A, not "
                 "sit behind flag B");
    }

    // Overlay design D39: the ⋯ button stands in the lock's column, the same
    // size, on whichever side the flag's buttons are, and it is part of the
    // flag's region, so tags keep clear of it. Recording plan Task 6: it sits
    // at the bottom, under Record and Play (lock, Record, Play, ⋯).
    void the_more_button_stands_under_the_lock_and_follows_the_flag()
    {
        SpectrumWidget w;
        placePan(w);
        VfoWidget* flag = w.addVfoWidget(1);
        flag->setFrequency(kSliceAHz);
        w.show();
        w.updateVfoPositions();
        QPushButton* lock = flag->lockButtonForTest();
        QPushButton* more = flag->moreButtonForTest();
        QVERIFY(lock && more);
        QCOMPARE(more->parentWidget(), &w);
        QVERIFY(more->isVisible());
        QVERIFY(more->isEnabled());
        QCOMPARE(more->size(), QSize(20, 20));
        QCOMPARE(more->size(), lock->size());

        const auto underTheLock = [&]() {
            QCOMPARE(more->x(), lock->x());
            QCOMPARE(more->y(), lock->y() + 3 * 22);
            QVERIFY(flag->occupiedRegion().contains(more->geometry()));
        };
        const int vfoX = w.width() / 2;
        flag->updatePosition(vfoX, 20, VfoWidget::FlagDir::ForceLeft);
        underTheLock();
        QCOMPARE(more->x(), flag->x() + flag->width() + 2);
        flag->updatePosition(vfoX, 20, VfoWidget::FlagDir::ForceRight);
        underTheLock();
        QCOMPARE(more->x(), flag->x() - 22);

        // The button goes with its flag, and comes to the front with it.
        w.addVfoWidget(0);
        w.updateVfoPositions();
        flag->raiseAboveSiblings();
        QVERIFY(indexInParent(more) > indexInParent(lock));
        flag->hide();
        QVERIFY(more->isHidden());
        QVERIFY(!flag->occupiedRegion().contains(more->geometry()));
    }

    // Overlay design D41: a switch of the source tag alone repaints the bar: no
    // other part of the flag paints, and the flag keeps its size and its readout.
    void a_source_tag_switch_repaints_only_the_bar()
    {
        SpectrumWidget w;
        placePan(w);
        VfoWidget* flag = w.addVfoWidget(1);
        flag->setFrequency(kSliceAHz);
        flag->setSmeter(-65.0);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        w.updateVfoPositions();
        QApplication::processEvents();
        auto* bar = flag->findChild<VfoLevelBar*>();
        QVERIFY(bar != nullptr);

        class PaintCount : public QObject {
        public:
            int paints = 0;
        protected:
            bool eventFilter(QObject*, QEvent* event) override
            {
                if (event->type() == QEvent::Paint) { ++paints; }
                return false;
            }
        };
        PaintCount onBar;
        PaintCount onOthers;
        bar->installEventFilter(&onBar);
        for (QWidget* child : flag->findChildren<QWidget*>()) {
            if (child != bar) { child->installEventFilter(&onOthers); }
        }
        const QSize flagSize = flag->size();
        const QPoint flagPos = flag->pos();
        const QRect barGeometry = bar->geometry();
        const QRect readout = bar->readoutRect();
        const QString capturesTo = qEnvironmentVariable("NEREUS_FLAG_CAPTURE_DIR");
        const auto capture = [&](const QString& stem) {
            if (capturesTo.isEmpty()) { return; }
            QDir().mkpath(capturesTo);
            const QRect around = flag->geometry().adjusted(-26, -4, 26, 4).intersected(w.rect());
            // On black: a pan with no frames yet paints no ground of its own.
            QImage image(around.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::black);
            static_cast<QWidget&>(w).render(&image, QPoint(), QRegion(around));
            image.save(QStringLiteral("%1/flag-%2.png").arg(capturesTo, stem));
        };
        capture(QStringLiteral("signal"));

        const struct { const char* source; const char* stem; } rows[] = {
            {"Max Bin", "max-bin"}, {"Sig Avg", "sig-avg"}, {"Signal Peak", "signal-peak"}, {"Signal", "signal-back"}};
        for (const auto& row : rows) {
            onBar.paints = 0;
            onOthers.paints = 0;
            flag->setSMeterSource(QString::fromLatin1(row.source), true);
            QApplication::processEvents();
            QCOMPARE(onOthers.paints, 0);
            QCOMPARE(flag->size(), flagSize);
            QCOMPARE(flag->pos(), flagPos);
            QCOMPARE(bar->geometry(), barGeometry);
            QCOMPARE(bar->readoutRect(), readout);
            QCOMPARE(bar->readoutText(), QStringLiteral("-65 dBm"));
            capture(QString::fromLatin1(row.stem));
        }
        // Max Bin and Sig Avg change what the bar draws; the bar was asked to paint.
        onBar.paints = 0;
        flag->setSMeterSource(QStringLiteral("Max Bin"), true);
        QTRY_VERIFY(onBar.paints > 0);
    }

    // Slice A has no close button: the lock takes the top, then Record and
    // Play, and ⋯ at the bottom (recording plan Task 6).
    void the_more_button_stays_under_the_lock_on_slice_a()
    {
        SpectrumWidget w;
        placePan(w);
        VfoWidget* flag = w.addVfoWidget(0);
        flag->setFrequency(kSliceAHz);
        w.updateVfoPositions();
        QCOMPARE(flag->lockButtonForTest()->y(), flag->y());
        QCOMPARE(flag->recordButton()->y(), flag->y() + 22);
        QCOMPARE(flag->playButton()->y(), flag->y() + 2 * 22);
        QCOMPARE(flag->moreButtonForTest()->y(), flag->y() + 3 * 22);
    }

    // A single-slice pan has no neighbour to be buried under or to bury.
    // Pinning the pan's only flag must not hide it, move it, or otherwise
    // change its behaviour.
    void a_lone_flag_is_unaffected_by_the_pin()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        flagA->setFrequency(kSliceAHz);
        w.updateVfoPositions();
        const int xBefore = flagA->x();

        w.setFrontSliceIndex(0);
        w.updateVfoPositions();

        QCOMPARE(flagA->x(), xBefore);
        QVERIFY(!flagA->isHidden());
    }

    // A pin for a slice this pan does not host (a different pan's slice ID,
    // or one whose flag has not been created here yet) must not touch this
    // pan's own flags -- the standing "a pan acts on its own state" rule.
    void a_pin_for_an_unhosted_slice_leaves_this_pans_order_alone()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);
        w.updateVfoPositions();

        // Baseline established the normal way: nobody has pinned a front
        // slice yet, so B (the higher slice index) sits on top.
        QVERIFY(indexInParent(flagB) > indexInParent(flagA));

        w.setFrontSliceIndex(97);  // hosted by no pan in this test
        w.updateVfoPositions();

        QVERIFY2(indexInParent(flagB) > indexInParent(flagA),
                 "a pin for a slice this pan does not host must not perturb "
                 "this pan's own flag order");
    }

    // ---- Marker colours (fourth report) ----

    // The reported shape: B selected on a pan it shares with A. B's centre
    // line, triangle and edges must be B's own colour, not A's cyan.
    void the_selected_slice_draws_in_its_own_colour()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);
        flagA->setActiveSlice(false);
        flagB->setActiveSlice(true);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 2);
        const auto& b = geo[1];  // the selected slice paints last
        QCOMPARE(b.flag, static_cast<const VfoWidget*>(flagB));
        QCOMPARE(b.sliceIndex, 1);
        QVERIFY(b.active);
        QCOMPARE(b.lineColor, VfoWidget::sliceColor(1));
        QCOMPARE(b.edgeColor, VfoWidget::sliceColor(1));
        QVERIFY2(b.lineColor != VfoWidget::sliceColor(0),
                 "slice B's marker is still drawn in slice A's cyan");
    }

    // A slice the operator has not selected draws its centre line and
    // triangle in the darker partner of its own colour, and its edges in the
    // neutral grey so its passband stays easy to see.
    void a_slice_not_selected_draws_darker_with_grey_edges()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);
        flagA->setActiveSlice(true);
        flagB->setActiveSlice(false);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 2);

        const auto& b = geo[0];
        QCOMPARE(b.sliceIndex, 1);
        QVERIFY(!b.active);
        QCOMPARE(b.lineColor, VfoWidget::sliceDimColor(1));
        QCOMPARE(b.edgeColor, QColor(Style::kTextSecondary));

        const auto& a = geo[1];
        QCOMPARE(a.sliceIndex, 0);
        QVERIFY(a.active);
        QCOMPARE(a.lineColor, VfoWidget::sliceColor(0));
        QCOMPARE(a.edgeColor, VfoWidget::sliceColor(0));
    }

    // As many slices on one pan as the largest radio allows (five today:
    // slices A to E), each selected in turn. Every marker carries its own
    // slice's colour, bright or dim, and no two markers share one.
    void every_slice_has_a_colour_of_its_own()
    {
        SpectrumWidget w;
        placePan(w);

        const int kSlices = largestSliceCount();
        QVERIFY2(kSlices <= VfoWidget::kSliceColorCount,
                 "a radio allows more slices than the palette has colours");
        QVector<VfoWidget*> flags;
        for (int i = 0; i < kSlices; ++i) {
            VfoWidget* flag = w.addVfoWidget(i);
            flag->setFrequency(kSliceAHz + i * 20'000.0);
            flags.append(flag);
        }

        for (int selected = 0; selected < kSlices; ++selected) {
            for (int i = 0; i < kSlices; ++i) {
                flags[i]->setActiveSlice(i == selected);
            }

            const auto geo = w.sliceMarkerGeometry();
            QCOMPARE(geo.size(), kSlices);
            QSet<QRgb> seen;
            for (const auto& g : geo) {
                QCOMPARE(g.active, g.sliceIndex == selected);
                QCOMPARE(g.lineColor, g.active
                                          ? VfoWidget::sliceColor(g.sliceIndex)
                                          : VfoWidget::sliceDimColor(g.sliceIndex));
                seen.insert(g.lineColor.rgb());
            }
            QCOMPARE(seen.size(), kSlices);
            QCOMPARE(geo.last().sliceIndex, selected);
        }
    }

    // The palette itself: every slice any supported radio allows has its own
    // bright and dim colour, and slice E (the five-slice radios) takes
    // AetherSDR's orange rather than falling back to slice A's cyan.
    // Values from AetherSDR src/gui/SliceColors.h:20 [@0cd4559].
    void every_slice_a_radio_allows_has_its_own_palette_entry()
    {
        const int slices = largestSliceCount();
        QVERIFY(slices >= 1);
        QSet<QRgb> bright;
        QSet<QRgb> dim;
        for (int i = 0; i < slices; ++i) {
            bright.insert(VfoWidget::sliceColor(i).rgb());
            dim.insert(VfoWidget::sliceDimColor(i).rgb());
        }
        QCOMPARE(bright.size(), slices);
        QCOMPARE(dim.size(), slices);

        QCOMPARE(VfoWidget::sliceColor(4), QColor(0xff, 0xa0, 0x00));
        QCOMPARE(VfoWidget::sliceDimColor(4), QColor(0x80, 0x50, 0x00));
        QVERIFY(VfoWidget::sliceColor(4) != VfoWidget::sliceColor(0));
    }

    // The selected slice's marker paints last whatever its slice index, so
    // it sits on top wherever two markers overlap.
    void the_selected_marker_paints_on_top()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);

        flagA->setActiveSlice(true);
        flagB->setActiveSlice(false);
        auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 2);
        QCOMPARE(geo[0].flag, static_cast<const VfoWidget*>(flagB));
        QCOMPARE(geo[1].flag, static_cast<const VfoWidget*>(flagA));

        flagA->setActiveSlice(false);
        flagB->setActiveSlice(true);
        geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 2);
        QCOMPARE(geo[0].flag, static_cast<const VfoWidget*>(flagA));
        QCOMPARE(geo[1].flag, static_cast<const VfoWidget*>(flagB));
    }

    // One selection for the whole window: with it on another pan, this pan
    // hosts no selected slice and every marker on it draws darker, in slice
    // order.
    void a_pan_without_the_selected_slice_draws_every_marker_darker()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);
        flagA->setActiveSlice(false);
        flagB->setActiveSlice(false);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 2);
        for (int i = 0; i < 2; ++i) {
            QCOMPARE(geo[i].sliceIndex, i);
            QVERIFY(!geo[i].active);
            QCOMPARE(geo[i].lineColor, VfoWidget::sliceDimColor(i));
            QCOMPARE(geo[i].edgeColor, QColor(Style::kTextSecondary));
        }
    }

    // A single-slice pan must look exactly as it did before slices had
    // colours: slice A's cyan on the edges, the centre line and the
    // triangle. A new flag defaults to selected, so it holds before anyone
    // tells the flag, and after.
    void a_lone_slice_marker_stays_cyan()
    {
        SpectrumWidget w;
        placePan(w);

        VfoWidget* flagA = w.addVfoWidget(0);
        flagA->setFrequency(kSliceAHz);
        const QColor cyan(0x00, 0xd4, 0xff);

        auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 1);
        QVERIFY(geo[0].active);
        QCOMPARE(geo[0].lineColor, cyan);
        QCOMPARE(geo[0].edgeColor, cyan);

        flagA->setActiveSlice(true);
        geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 1);
        QCOMPARE(geo[0].lineColor, cyan);
        QCOMPARE(geo[0].edgeColor, cyan);
    }

    // The no-flag-yet fallback has no flag to name its slice. It is slice A,
    // selected: the cyan this marker has always been drawn in.
    void the_no_flag_fallback_stays_cyan()
    {
        SpectrumWidget w;
        placePan(w);
        w.setVfoFrequency(kSliceAHz);

        const auto geo = w.sliceMarkerGeometry();
        QCOMPARE(geo.size(), 1);
        QCOMPARE(geo[0].sliceIndex, 0);
        QVERIFY(geo[0].active);
        QCOMPARE(geo[0].lineColor, QColor(0x00, 0xd4, 0xff));
        QCOMPARE(geo[0].edgeColor, QColor(0x00, 0xd4, 0xff));
    }

    // A flag reports a change of selection once, and only when it changes.
    void a_flag_reports_only_real_selection_changes()
    {
        SpectrumWidget w;
        VfoWidget* flag = w.addVfoWidget(0);
        QSignalSpy spy(flag, &VfoWidget::activeSliceChanged);

        flag->setActiveSlice(true);   // already the default
        QCOMPARE(spy.count(), 0);

        flag->setActiveSlice(false);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toBool(), false);
        QVERIFY(!flag->isActiveSlice());

        flag->setActiveSlice(false);
        QCOMPARE(spy.count(), 1);
    }

    // The GPU path caches the markers in the static overlay, so a change of
    // selection must throw that cache away; a bare update() would keep
    // showing the old colours on the shipping path.
    void a_selection_change_redraws_the_cached_markers()
    {
#ifdef NEREUS_GPU_SPECTRUM
        SpectrumWidget w;
        placePan(w);
        VfoWidget* flagA = w.addVfoWidget(0);
        VfoWidget* flagB = w.addVfoWidget(1);
        flagA->setFrequency(kSliceAHz);
        flagB->setFrequency(kSliceBHz);

        w.clearOverlayStaticDirtyForTest();
        flagB->setActiveSlice(false);
        QVERIFY2(w.overlayStaticDirtyForTest(),
                 "a selection change did not invalidate the static overlay");

        w.clearOverlayStaticDirtyForTest();
        flagB->setActiveSlice(false);  // no change
        QVERIFY2(!w.overlayStaticDirtyForTest(),
                 "re-sending the same selection invalidated the overlay");
#else
        QSKIP("no cached overlay texture on the CPU-only spectrum path");
#endif
    }
private:
    QString m_privateConfigDir;
};

QTEST_MAIN(TestPanFlagPositions)
#include "tst_pan_flag_positions.moc"
