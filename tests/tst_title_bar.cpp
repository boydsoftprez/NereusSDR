// =================================================================
// tests/tst_title_bar.cpp  (NereusSDR)
// =================================================================
//
// Smoke tests for TitleBar — the 32 px host strip that holds the
// QMenuBar and MasterOutputWidget. Phase 3O Sub-Phase 10 Task 10c.
//
// Coverage:
//   1. constructsWithoutCrash — TitleBar builds against a real
//      AudioEngine without crashing.
//   2. setMenuBarInserts — setMenuBar() actually re-parents the
//      supplied QMenuBar into the strip at position 0.
//   3. masterOutputAccessible — masterOutput() returns the embedded
//      MasterOutputWidget.
//   4. fixedHeight32 — strip height is pinned to 32 px.
//   5. featureButtonEmitsSignal — clicking the 💡 feature button emits
//      featureRequestClicked() exactly once (Task 10d).
//   6. featureButtonShowsBulbIcon: the feature button shows the app's
//      own bulb icon (AppIcon "bulb", R-SPK-19 / D7), not text.
//   7. stripOrderUtcPcRadioFeature: the strip runs UTC, 18 px gap, PC
//      group, 16 px, RADIO group, spacing, feature button (R-SPK-17), and
//      the RADIO group reads as no radio until setRadioModel().
//   8. volumeStacksWhenTheSegmentNeedsTheRoom: with the four remote
//      readouts the header stacks PC above RADIO (layout C) in a window
//      narrower than it needs side by side, so the segment keeps its
//      width, goes side by side in a wider one, and comes back each way
//      without flipping in between (R-SPK-17, D1).
//
// Live UI smoke (hosted-inside-QMainWindow + menu bar re-parenting
// visuals) is the canonical verify; these tests only guard the
// construction contract, not appearance.
//
// Design spec: docs/architecture/2026-04-19-vax-design.md §6.3 + §7.3.
// =================================================================

#include <QtTest/QtTest>
#include <QMenu>
#include <QMenuBar>
#include <QLabel>
#include <QLayout>
#include <QHBoxLayout>
#include <QFontMetrics>
#include "gui/styles/WorkspacePreview.h"
#include <QPushButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSlider>

#include <algorithm>

#include "core/AudioEngine.h"
#include "gui/TitleBar.h"
#include "gui/widgets/AppIcon.h"
#include "gui/widgets/MasterOutputWidget.h"
#include "gui/widgets/ProfileRailDock.h"
#include "gui/widgets/RadioSpeakerWidget.h"
#include "models/RadioModel.h"

using namespace NereusSDR;

class TstTitleBar : public QObject {
    Q_OBJECT

private slots:

    void disconnectedPromptFitsBesideTheWorkspaceBadge()
    {
        const bool workspaceLook = WorkspacePreview::enabled();
        const auto restoreLook = qScopeGuard([workspaceLook] {
            WorkspacePreview::setEnabledForTest(workspaceLook);
        });
        WorkspacePreview::setEnabledForTest(true);

        AudioEngine engine;
        QWidget host;
        TitleBar bar(&engine, &host);
        auto* menus = new QMenuBar(&bar);
        menus->setNativeMenuBar(false);
        for (const char* text : {"File", "Radio", "View", "DSP", "Band", "Mode", "Containers",
                                 "Tools", "Help"}) {
            menus->addMenu(QLatin1String(text));
        }
        bar.setMenuBar(menus);
        QLabel* title = nullptr;
        for (QLabel* label : bar.findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (label->text() == QStringLiteral("NereusSDR")) {
                title = label;
                break;
            }
        }
        QVERIFY(title);

        host.resize(2 * bar.sizeHint().width(), bar.height());
        bar.resize(host.size());
        host.show();
        QCoreApplication::processEvents();
        QVERIFY(!bar.volumeStacked());

        // At the bar's own packed width there is no room in the title
        // stretches for an overlay that takes no layout space.
        const int windowWidth = bar.sizeHint().width();
        ProfileRailDock dock(nullptr, title, &host, &bar);
        dock.show();
        bar.resize(windowWidth, bar.height());
        ConnectionSegment* segment = bar.connectionSegment();
        const auto titleTextLeft = [title] {
            const int textWidth = title->fontMetrics().horizontalAdvance(title->text());
            return title->x() + qMax(0, (title->width() - textWidth) / 2);
        };
        // The dock follows title moves on a queued event. Wait for the new
        // anchor before checking clearance at the resized width.
        QTRY_COMPARE(dock.geometry().right() + 1 + ProfileRailDock::kTitleGap, titleTextLeft());
        const QFont font = WorkspacePreview::readableFont(
            QFont(QStringLiteral("SF Mono"), 10, QFont::DemiBold), segment);
        const QFontMetrics metrics(font, segment);
        constexpr int kPromptLeft = 25; // Position after the state dot.
        const int promptRight = kPromptLeft
            + metrics.boundingRect(ConnectionSegment::tr("Disconnected. Click to connect.")).right();
        QTRY_VERIFY2(segment->width() > promptRight, qPrintable(
            QStringLiteral("Segment width %1, hint %2, last text pixel %3, stacked %4, bar hint %5")
                .arg(segment->width()).arg(segment->sizeHint().width()).arg(promptRight)
                .arg(bar.volumeStacked()).arg(bar.sizeHint().width())));
        QTRY_VERIFY(dock.isVisible() && dock.x() > segment->geometry().right());
        QCOMPARE(bar.width(), windowWidth);
    }

    // In a narrow window the profile badge floats over the left end of the
    // bar. The startup wait gets its room, as the prompt above does; the
    // rates, which would push the volume sliders about, end before it.
    void narrowBarKeepsTheConnectionTextClearOfTheProfileBadge() {
        WorkspacePreview::setEnabledForTest(true);
        const auto restore = qScopeGuard([] { WorkspacePreview::setEnabledForTest(false); });
        AudioEngine engine;
        QWidget host;
        TitleBar bar(&engine, &host);
        ConnectionSegment* segment = bar.connectionSegment();
        QLabel* title = nullptr;
        for (QLabel* label : bar.findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (label->text() == QStringLiteral("NereusSDR")) { title = label; }
        }
        QVERIFY(title);
        segment->setState(ConnectionState::Connected);
        const int windowWidth = bar.sizeHint().width();
        host.resize(2 * windowWidth, bar.height());
        bar.resize(host.size());
        host.show();
        ProfileRailDock dock(nullptr, title, &host, &bar);
        dock.show();
        bar.resize(windowWidth, bar.height());
        const auto badgeOver = [&] { return dock.isVisible() && dock.x() < segment->geometry().right(); };
        // While there is room the badge has a place of its own; narrow the
        // bar until it floats over the segment.
        for (int width = windowWidth; width > 0 && !badgeOver(); width -= 10) {
            bar.resize(width, bar.height());
            QCoreApplication::processEvents();
        }
        QTRY_VERIFY(badgeOver());
        const bool stackedBefore = bar.volumeStacked();
        segment->setRates(125.9, 0.4);
        segment->setRttMs(12);
        QTRY_VERIFY(segment->coveredFrom() >= 0);
        QVERIFY(segment->x() + segment->coveredFrom() < dock.x());
        segment->grab();
        QVERIFY2(segment->textRightForTest() <= segment->coveredFrom(), qPrintable(
            QStringLiteral("text ends at %1, badge at %2").arg(segment->textRightForTest())
                .arg(segment->coveredFrom())));
        QCOMPARE(bar.volumeStacked(), stackedBefore);

        segment->setState(ConnectionState::Disconnected);
        segment->setStartupWaitText(QStringLiteral("Waiting for radio"));
        QTRY_VERIFY(!badgeOver());
        QTRY_COMPARE(segment->coveredFrom(), -1);
        segment->grab();
        const QFontMetrics metrics(WorkspacePreview::readableFont(
            QFont(QStringLiteral("SF Mono"), 10, QFont::DemiBold), segment), segment);
        QVERIFY(segment->textRightForTest() >= 25 + metrics.horizontalAdvance(QStringLiteral("Waiting for radio")));
    }

    // The link readings are drawn whole or not at all, and which ones show
    // depends on the room, not on the numbers of the moment.
    void linkReadingsAreWholeAtEveryWidth() {
        ConnectionSegment small;
        ConnectionSegment large;
        for (ConnectionSegment* segment : {&small, &large}) { segment->setState(ConnectionState::Connected); }
        small.setRates(9.3, 0.1);
        small.setRttMs(2);
        large.setRates(88.8, 48.8);
        large.setRttMs(88);
        const QString up = QChar(0x25B2) + QStringLiteral(" 48.8 Mbps");
        const QString trip = QStringLiteral("88 ms");
        const QString down = QChar(0x25BC) + QStringLiteral(" 88.8 Mbps");
        const QString pip(QChar(0x25CF));
        const QStringList allowed{QString(), down, trip + QLatin1Char(' ') + down,
                                  trip + QLatin1Char(' ') + down + QLatin1Char(' ') + pip,
                                  QStringList{up, trip, down, pip}.join(QLatin1Char(' '))};
        for (int width = 0; width <= 400; ++width) {
            const QString text = large.localTextForWidth(width);
            QVERIFY2(allowed.contains(text) || text == pip || text == trip
                         || text == trip + QLatin1Char(' ') + pip
                         || text == down + QLatin1Char(' ') + pip,
                     qPrintable(QStringLiteral("%1 px: %2").arg(width).arg(text)));
            QCOMPARE(small.localTextForWidth(width).count(QLatin1Char(' ')), text.count(QLatin1Char(' ')));
        }
        // At its own size the segment draws every reading, and no reading
        // changes that size.
        QCOMPARE(small.sizeHint(), large.sizeHint());
        large.resize(large.sizeHint());
        large.grab();
        QVERIFY(large.localTextForWidth(large.width() - 31) == allowed.last());
        QVERIFY(large.textRightForTest() <= large.width());
    }

    // With the window wide enough the whole line stands clear of the badge.
    void linkReadingsAreWholeBesideTheProfileBadge() {
        WorkspacePreview::setEnabledForTest(true);
        const auto restore = qScopeGuard([] { WorkspacePreview::setEnabledForTest(false); });
        AudioEngine engine;
        QWidget host;
        TitleBar bar(&engine, &host);
        ConnectionSegment* segment = bar.connectionSegment();
        QLabel* title = nullptr;
        for (QLabel* label : bar.findChildren<QLabel*>(QString(), Qt::FindDirectChildrenOnly)) {
            if (label->text() == QStringLiteral("NereusSDR")) { title = label; }
        }
        QVERIFY(title);
        segment->setState(ConnectionState::Connected);
        segment->setRates(18.7, 0.4);
        segment->setRttMs(17);
        host.resize(1366, bar.height());
        bar.resize(host.size());
        host.show();
        ProfileRailDock dock(nullptr, title, &host, &bar);
        dock.show();
        QTRY_VERIFY(dock.isVisible());
        QTRY_COMPARE(segment->coveredFrom(), -1);
        QTRY_VERIFY(segment->width() >= segment->sizeHint().width());
        QVERIFY(segment->localTextForWidth(segment->width() - 31).contains(QStringLiteral("18.7 Mbps")));
        QVERIFY(segment->localTextForWidth(segment->width() - 31).contains(QStringLiteral("0.4 Mbps")));
    }

    // The stacked PC and RADIO number boxes are inside the bar, edges too.
    void stackedVolumeBoxesAreWhole() {
        for (const bool look : {true, false}) {
            WorkspacePreview::setEnabledForTest(look);
            const auto restore = qScopeGuard([] { WorkspacePreview::setEnabledForTest(false); });
            AudioEngine engine;
            QWidget host;
            TitleBar bar(&engine, &host);
            const int full = 2 * bar.sizeHint().width();
            bar.resize(full, bar.height());
            host.resize(bar.size());
            if (look) { WorkspacePreview::themeSubtree(&host); }
            host.show();
            for (int width = full; width > 100 && !bar.volumeStacked(); width -= 20) {
                bar.resize(width, bar.height());
                QCoreApplication::processEvents();
            }
            QVERIFY(bar.volumeStacked());
            QCoreApplication::processEvents();
            auto* group = bar.findChild<QWidget*>(QStringLiteral("headerVolumeGroup"));
            QVERIFY(group);
            int boxes = 0;
            QRect above;
            for (QLabel* label : group->findChildren<QLabel*>()) {
                if (!label->property("nereusHeaderReadoutStacked").toBool()) { continue; }
                ++boxes;
                QVERIFY2(label->visibleRegion().boundingRect() == label->rect(),
                         qPrintable(QStringLiteral("box %1 of %2 px high shows %3").arg(boxes)
                             .arg(label->height()).arg(label->visibleRegion().boundingRect().height())));
                const QRect box(label->mapTo(&bar, QPoint(0, 0)), label->size());
                QVERIFY(bar.rect().contains(box));
                QVERIFY(!box.intersects(above));
                above = box;
            }
            QCOMPARE(boxes, 2);
        }
    }

    void fullVolumeFitsBothReadoutFormsAfterReapplication() {
        WorkspacePreview::setEnabledForTest(true);
        QWidget host;
        auto* layout = new QHBoxLayout(&host);
        auto* button = new QPushButton(&host);
        auto* word = new QLabel(QStringLiteral("RADIO"), &host);
        auto* slider = new QSlider(Qt::Horizontal, &host);
        auto* readout = new QLabel(QStringLiteral("100"), &host);
        layout->addWidget(button);
        layout->addWidget(word);
        layout->addWidget(slider);
        layout->addWidget(readout);
        for (bool stacked : {false, true, false, true}) {
            HeaderVolumeStyle::applyForm(button, word, slider, readout, stacked, 0,
                                         HeaderVolumeStyle::kReadout);
            WorkspacePreview::themeSubtree(&host);
            host.show();
            QCoreApplication::processEvents();
            const QFontMetrics metrics(readout->font(), readout);
            QVERIFY(readout->width() >= metrics.horizontalAdvance(readout->text()) + 6);
            // Stacked, two boxes share the bar: room for whole digits and both
            // edges (stackedVolumeBoxesAreWhole has the bar itself).
            QVERIFY(readout->height() >= (stacked
                ? metrics.tightBoundingRect(QStringLiteral("0123456789")).height() + 4
                : metrics.height() + 4));
        }
        WorkspacePreview::setEnabledForTest(false);
        HeaderVolumeStyle::applyForm(button, word, slider, readout, true, 0,
                                     HeaderVolumeStyle::kReadout);
        QCOMPARE(readout->size(), QSize(20, 13));
        HeaderVolumeStyle::applyForm(button, word, slider, readout, false, 0,
                                     HeaderVolumeStyle::kReadout);
        QCOMPARE(readout->width(), 22);
    }

    // ── 1. Constructs without crashing ─────────────────────────────────────

    void constructsWithoutCrash() {
        AudioEngine engine;
        TitleBar bar(&engine);
        QVERIFY(bar.masterOutput() != nullptr);
    }

    // ── 2. setMenuBar re-parents the menu bar into the strip ──────────────

    void setMenuBarInserts() {
        AudioEngine engine;
        TitleBar bar(&engine);

        auto* mb = new QMenuBar;
        QMenu* dummy = mb->addMenu(QStringLiteral("Dummy"));
        dummy->addAction(QStringLiteral("Nothing"));

        bar.setMenuBar(mb);

        // After setMenuBar() the menu bar must be reachable as a child
        // of the title bar AND parented to it.
        QMenuBar* found = bar.findChild<QMenuBar*>();
        QVERIFY(found != nullptr);
        QCOMPARE(found, mb);
        QCOMPARE(mb->parentWidget(), &bar);
    }

    // ── 3. masterOutput accessor ───────────────────────────────────────────

    void masterOutputAccessible() {
        AudioEngine engine;
        TitleBar bar(&engine);

        MasterOutputWidget* m = bar.masterOutput();
        QVERIFY(m != nullptr);
        // Round-trip check: the widget sits inside the title bar tree.
        QVERIFY(bar.findChild<MasterOutputWidget*>() == m);
    }

    // ── 4. Fixed strip height of 32 px ─────────────────────────────────────

    void fixedHeight32() {
        AudioEngine engine;
        TitleBar bar(&engine);

        // setFixedHeight() pins minimumHeight == maximumHeight == 32. The
        // widget's visible height only resolves after show() / polish, but
        // the height contract is already locked in by setFixedHeight() at
        // construction time and is the canonical check.
        QCOMPARE(bar.minimumHeight(), 32);
        QCOMPARE(bar.maximumHeight(), 32);

        // adjustSize() is enough to resolve the size hint without needing a
        // windowing system (QTEST_MAIN uses a QApplication so this is safe).
        bar.adjustSize();
        QCOMPARE(bar.height(), 32);
    }

    // ── 5. Feature button emits featureRequestClicked ──────────────────────

    void featureButtonEmitsSignal() {
        AudioEngine engine;
        TitleBar bar(&engine);

        // The 💡 button is a QPushButton with objectName "featureButton",
        // set in TitleBar's constructor (Task 10d).
        auto* btn = bar.findChild<QPushButton*>(QStringLiteral("featureButton"));
        QVERIFY(btn != nullptr);

        QSignalSpy spy(&bar, &TitleBar::featureRequestClicked);
        QVERIFY(spy.isValid());

        btn->click();
        QCOMPARE(spy.count(), 1);
    }

    // ── 6. Feature button shows the bulb icon ──────────────────────────────

    void featureButtonShowsBulbIcon() {
        AudioEngine engine;
        TitleBar bar(&engine);

        auto* btn = bar.findChild<QPushButton*>(QStringLiteral("featureButton"));
        QVERIFY(btn != nullptr);
        QCOMPARE(btn->property(AppIcon::kIconProperty).toString(), QStringLiteral("bulb"));
        QVERIFY(!btn->icon().isNull());
        QCOMPARE(btn->iconSize(), QSize(22, 22));
        QVERIFY(btn->text().isEmpty());
    }

    // ── 7. UTC, PC, RADIO, feature button, in that order ───────────────────

    void stripOrderUtcPcRadioFeature() {
        AudioEngine engine;
        TitleBar bar(&engine);
        auto* mb = new QMenuBar;
        mb->addMenu(QStringLiteral("Radio"));
        bar.setMenuBar(mb);

        auto* utc = bar.findChild<QLabel*>(QStringLiteral("utcLabel"));
        MasterOutputWidget* pc = bar.masterOutput();
        RadioSpeakerWidget* radio = bar.radioSpeaker();
        auto* feature = bar.findChild<QPushButton*>(QStringLiteral("featureButton"));
        auto* group = bar.findChild<QWidget*>(QStringLiteral("headerVolumeGroup"));
        QVERIFY(utc && pc && radio && feature && group);
        // PC and RADIO live in one group the strip lays out as a unit, so
        // the header can stack them (R-SPK-17, layout C).
        QCOMPARE(group->parentWidget(), &bar);
        QCOMPARE(pc->parentWidget(), group);
        QCOMPARE(radio->parentWidget(), group);
        QVERIFY(group->layout()->indexOf(pc) < group->layout()->indexOf(radio));

        QLayout* layout = bar.layout();
        const int iUtc = layout->indexOf(utc);
        const int iGroup = layout->indexOf(group);
        const int iFeature = layout->indexOf(feature);
        QVERIFY(iUtc >= 0);
        // One spacer between UTC and the group, and only spacers between
        // the group and the feature button.
        QCOMPARE(iGroup, iUtc + 2);
        QVERIFY(layout->itemAt(iUtc + 1)->spacerItem() != nullptr);
        QVERIFY(iFeature > iGroup + 1);
        for (int i = iGroup + 1; i < iFeature; ++i) {
            QVERIFY(layout->itemAt(i)->spacerItem() != nullptr);
        }
        QCOMPARE(iFeature, layout->count() - 1);

        bar.resize(1440, 32);
        bar.show();
        QApplication::processEvents();
        // No remote readouts: side by side, and the visible gap from PC's
        // readout to RADIO's icon is 16 px.
        QVERIFY(!bar.volumeStacked());
        QCOMPARE(radio->x() - (pc->x() + pc->width()), 16);
        QCOMPARE(radio->y(), pc->y());
        QCOMPARE(bar.height(), 32);
        QVERIFY(group->y() >= 0 && group->y() + group->height() <= 32);

        // Built with no model: disabled, never hidden.
        auto* radioSlider = radio->findChild<QSlider*>(QStringLiteral("radioSlider"));
        QVERIFY(radioSlider);
        QVERIFY(radioSlider->isVisible());
        QVERIFY(!radioSlider->isEnabled());
        QCOMPARE(radioSlider->toolTip(), QStringLiteral("No radio connected"));

        RadioModel model;
        bar.setRadioModel(&model);
        QCOMPARE(radio->radioModel(), &model);
        QVERIFY(!radioSlider->isEnabled());
    }

    // ── 8. Stacked when the connection segment needs the room ─────────────

    void volumeStacksWhenTheSegmentNeedsTheRoom() {
        AudioEngine engine;
        TitleBar bar(&engine);
        auto* menu = new QMenuBar(&bar);
        menu->addMenu(QStringLiteral("Radio"));
        menu->addMenu(QStringLiteral("Setup"));
        menu->addMenu(QStringLiteral("Help"));
        bar.setMenuBar(menu);
        auto* seg = bar.connectionSegment();
        seg->setState(ConnectionState::Connected);
        seg->setRemoteStatusText(QStringLiteral("Core connected"));
        seg->setRemoteMetrics({QStringLiteral("Traffic \u219312.4 \u21910.8 Mbps"),
                               QStringLiteral("Audio 96.0 kbps (playing)"),
                               QStringLiteral("Radio \u219312.4 \u21910.8 Mbps"),
                               QStringLiteral("Core RTT 18 ms")});
        MasterOutputWidget* pc = bar.masterOutput();
        RadioSpeakerWidget* radio = bar.radioSpeaker();

        // The window widths come from the widgets' own sizes, so the test
        // holds with whatever font the platform has. Side by side, the
        // header needs its whole size hint (1458 px here on macOS, and it
        // stacks below exactly that). Stacking frees at least the narrower
        // volume widget, so half that below the hint stacks with room to
        // spare for the segment, and half that past the hint plus the
        // 16 px return spare goes back side by side.
        bar.resize(4000, 32);
        bar.show();
        QApplication::processEvents();
        QVERIFY(!bar.volumeStacked());
        const int sideBySideWidth = bar.sizeHint().width();
        const int margin = std::min(pc->width(), radio->width()) / 2;
        const int narrowWidth = sideBySideWidth - margin;
        const int wideWidth = sideBySideWidth + 16 + margin;
        bar.resize(narrowWidth, 32);
        QApplication::processEvents();
        const QFontMetrics metrics(QFont(QStringLiteral("SF Mono"), 10, QFont::DemiBold));
        const int text = metrics.horizontalAdvance(seg->remotePresentationText());
        auto expectStacked = [&]() {
            QVERIFY(bar.volumeStacked());
            QVERIFY(pc->isStacked());
            QVERIFY(radio->isStacked());
            QVERIFY(pc->y() + pc->height() <= radio->y());
            QVERIFY(seg->width() >= text + 34);
        };
        expectStacked();
        // Same children in both forms, all still shown.
        for (const char* name : {"speakerBtn", "pcLabel", "masterSlider", "dbLabel",
                                 "radioSpeakerBtn", "radioLabel", "radioSlider",
                                 "radioValueLabel"}) {
            auto* child = bar.findChild<QWidget*>(QLatin1String(name));
            QVERIFY2(child, name);
            QVERIFY2(child->isVisible(), name);
            const QPoint top = child->mapTo(&bar, QPoint(0, 0));
            QVERIFY2(top.y() >= 0 && top.y() + child->height() <= 32, name);
        }
        QCOMPARE(bar.height(), 32);

        // Readings come every second; the form holds.
        for (int i = 0; i < 5; ++i) {
            seg->setRemoteMetrics({QStringLiteral("Traffic \u2193%1.4 \u21910.8 Mbps").arg(10 + i),
                                   QStringLiteral("Audio 96.0 kbps (playing)"),
                                   QStringLiteral("Radio \u219312.4 \u21910.8 Mbps"),
                                   QStringLiteral("Core RTT 18 ms")});
            QApplication::processEvents();
            QVERIFY(bar.volumeStacked());
        }

        bar.resize(wideWidth, 32);
        QApplication::processEvents();
        QVERIFY(!bar.volumeStacked());
        QVERIFY(!pc->isStacked());
        QVERIFY(!radio->isStacked());
        QCOMPARE(radio->y(), pc->y());
        QCOMPARE(radio->x() - (pc->x() + pc->width()), 16);
        QVERIFY(seg->width() >= metrics.horizontalAdvance(seg->remotePresentationText()) + 34);
        QCOMPARE(bar.height(), 32);

        bar.resize(narrowWidth, 32);
        QApplication::processEvents();
        expectStacked();
    }
};

QTEST_MAIN(TstTitleBar)
#include "tst_title_bar.moc"
