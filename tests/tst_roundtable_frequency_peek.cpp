// no-port-check: NereusSDR-original.
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// tests/tst_roundtable_frequency_peek.cpp  (NereusSDR)
// =================================================================
//
// The one inspector (overlay design D21 to D24, D34, D35, D37): its words, your own
// frequency, the Tune gates, Back and ⋯, Your pan, the foot line, the Also here fold,
// the scrolling body, how it closes, and that nothing inside it reaches the band
// underneath. The flow through MainWindow is in tst_roundtable_desktop_flow.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31: The button that switches to the talker's digital voice mode.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-16 - Integrate Roundtable chat, zoom and unread alerts with Live Desk.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-22: The top and bottom edges change its height. Brian Sutton
//               (W4KZO), AI-assisted via Claude Code / Opus 5.6.
//   2026-12-13: The corner grip zooms it as a whole, on a pan and on a canvas:
//               words, buttons and hit areas grow with its width, the size is
//               saved for each workspace, and a double-click on the grip puts
//               it back to 1x.
//               Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-15: Messages lights up in the chosen color while a message waits,
//               follows a change of color, and goes out on a press, another
//               frequency or a close. Brian Sutton (W4KZO), AI-assisted via
//               Claude Code / Opus 5.5.
//   2026-12-09: On macOS, with only the widgets that ask made native (as
//               main.cpp sets it), the view on a canvas is a native window of
//               its own and the view on a pan is left as it was. Brian Sutton
//               (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-08: On a Blank Canvas it lives on the canvas, anchored to its pan:
//               it opens under the strip, drags off the pan, follows and hides
//               with the pan's container, and keeps its own saved spot. Brian
//               Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-02: Review fixes: a drag cut short by a close leaves no drag behind,
//               the head's buttons show the arrow, and a shrunk pan keeps a
//               dragged inspector on it. J.J. Boyd (KG4VCF), AI-assisted via
//               Claude Code / Opus 5.5.
//   2026-12-01: The head drags it, a reopen keeps the spot, and a double-click
//               puts it back. Brian Sutton (W4KZO), AI-assisted via Anthropic
//               Claude Code.
//   2026-11-18: The details hold still while reports come and go: one Heard by
//               row per station, Your pan always there off your own frequency.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: The details hang under the strip over the waterfall, lined up
//               with the line, and open upward over a short waterfall. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: The pan shows the Roundtable strip, where the tags now sit.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-04: The one inspector. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-11-03: original implementation for NereusSDR by J.J. Boyd (KG4VCF),
//               with AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>
#include <QtTest/qtestspontaneevent.h>

#include <cmath>

#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QPainter>
#include <QPushButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStyle>
#include <QStyleOptionButton>
#include <QToolButton>
#include <QWheelEvent>

#include "core/AppSettings.h"
#include "core/settings/SettingsProxy.h"
#include "core/ConnectionState.h"
#include "core/session/media/SpectrumEndpoint.h"
#include "gui/SpectrumWidget.h"
#include "gui/roundtable/RoundtableFrequencyPeek.h"
#include "gui/roundtable/RoundtableTagLayout.h"
#include "gui/widgets/VfoWidget.h"

using namespace NereusSDR;

namespace {

using Kind = RoundtableCardModel::Kind;
constexpr quint64 kViewedHz = 7188600;
constexpr quint64 kSliceHz = 7200000;
constexpr double kPanCenterHz = 7'200'000.0;
constexpr double kPanSpanHz = 192'000.0;
constexpr int kPixels = 193;  // 1 kHz a pixel

RoundtableCardRow rowOf(const QString& call, double dbm, qint64 ageMs = 1000)
{
    RoundtableCardRow row;
    row.call = call;
    row.dbm = dbm;
    row.ageMs = ageMs;
    row.peakDbm = dbm + 2.0;
    row.hasPeak = true;
    row.km = 2000;
    row.bearingDeg = 87;
    return row;
}

RoundtableCardModel talker()
{
    RoundtableCardModel card;
    card.kind = Kind::Talking;
    card.hz = kViewedHz;
    card.keyed = {QStringLiteral("VE3XYZ")};
    card.clockMs = 83000;
    card.onFrequency = {RoundtableCardPerson{QStringLiteral("VE3XYZ"), true, false, 0},
                        RoundtableCardPerson{QStringLiteral("W2ABC"), false, false, 20},
                        RoundtableCardPerson{QStringLiteral("N7ABC"), false, false, -40}};
    card.rows = {rowOf(QStringLiteral("W2ABC"), -68.0), rowOf(QStringLiteral("N7ABC"), -82.0, 25000)};
    card.rows[1].old = true;
    card.rows[1].hasPeak = false;
    return card;
}

RoundtableCardModel doubled()
{
    RoundtableCardModel card = talker();
    card.kind = Kind::Double;
    card.keyed = {QStringLiteral("VE3XYZ"), QStringLiteral("KD8LMN")};
    card.onFrequency = {RoundtableCardPerson{QStringLiteral("VE3XYZ"), true, false, 0},
                        RoundtableCardPerson{QStringLiteral("KD8LMN"), true, false, 60},
                        RoundtableCardPerson{QStringLiteral("W2ABC"), false, false, 0}};
    for (RoundtableCardRow& row : card.rows) {
        row.km.reset();
        row.bearingDeg.reset();
    }
    return card;
}

struct Pan {
    SpectrumWidget widget;
    RoundtableFrequencyPeek* peek;

    Pan(int height = 640)
    {
        widget.setUpdatesEnabled(false);
        widget.resize(1200, height);
        widget.setSampleRate(kPanSpanHz);
        widget.setDdcCenterFrequency(kPanCenterHz);
        widget.setFrequencyRange(kPanCenterHz, kPanSpanHz);
        widget.setConnectionState(ConnectionState::Connected);
        // Roundtable is on: the tags sit in the strip under the frequency scale.
        widget.setRoundtableStripShown(true);
        peek = new RoundtableFrequencyPeek(&widget);
        peek->setSlice(kSliceHz, QStringLiteral("lsb"), QStringLiteral("A"));
        widget.show();
    }
    QPushButton* tune() const { return peek->findChild<QPushButton*>(QStringLiteral("roundtablePeekTune")); }
    QPushButton* messages() const { return peek->findChild<QPushButton*>(QStringLiteral("roundtablePeekMessages")); }
    QToolButton* close() const { return peek->findChild<QToolButton*>(QStringLiteral("roundtablePeekClose")); }
    QToolButton* more() const { return peek->findChild<QToolButton*>(QStringLiteral("roundtablePeekMore")); }
    QPushButton* back() const { return peek->findChild<QPushButton*>(QStringLiteral("roundtablePeekBack")); }
};

// A Blank Canvas: a pan in a container placed on the canvas, and the
// inspector living on the canvas, anchored to the pan.
struct Canvas {
    QWidget canvas;
    QWidget* container;
    SpectrumWidget* pan;
    RoundtableFrequencyPeek* peek;
    static constexpr QPoint kContainerAt{300, 200};

    Canvas()
    {
        canvas.resize(1800, 1100);
        container = new QWidget(&canvas);
        container->setGeometry(QRect(kContainerAt, QSize(1200, 640)));
        pan = new SpectrumWidget(container);
        pan->setUpdatesEnabled(false);
        pan->setGeometry(0, 0, 1200, 640);
        pan->setSampleRate(kPanSpanHz);
        pan->setDdcCenterFrequency(kPanCenterHz);
        pan->setFrequencyRange(kPanCenterHz, kPanSpanHz);
        pan->setConnectionState(ConnectionState::Connected);
        pan->setRoundtableStripShown(true);
        peek = new RoundtableFrequencyPeek(pan, &canvas);
        peek->setSlice(kSliceHz, QStringLiteral("lsb"), QStringLiteral("A"));
        canvas.show();
    }
};

void sendMouse(QWidget* to, QEvent::Type type, const QPoint& at, Qt::MouseButtons buttons)
{
    QMouseEvent event(type, QPointF(at), QPointF(to->mapToGlobal(at)),
                      type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, buttons, Qt::NoModifier);
    QApplication::sendEvent(to, &event);
}

void dragHead(QWidget* peek, const QPoint& by)
{
    const QPoint grab(20, 10);
    sendMouse(peek, QEvent::MouseButtonPress, grab, Qt::LeftButton);
    sendMouse(peek, QEvent::MouseMove, grab + by, Qt::LeftButton);
    sendMouse(peek, QEvent::MouseButtonRelease, grab + by, Qt::NoButton);
}

// Pulls the top or bottom edge up or down by `by` pixels on screen.
void pull(QWidget* edge, int by)
{
    const QPoint at = edge->rect().center();
    const QPoint target = edge->mapToGlobal(at) + QPoint(0, by);
    sendMouse(edge, QEvent::MouseButtonPress, at, Qt::LeftButton);
    // Two moves to the same point: the edge has moved under it by the second.
    sendMouse(edge, QEvent::MouseMove, edge->mapFromGlobal(target), Qt::LeftButton);
    sendMouse(edge, QEvent::MouseMove, edge->mapFromGlobal(target), Qt::LeftButton);
    sendMouse(edge, QEvent::MouseButtonRelease, edge->mapFromGlobal(target), Qt::NoButton);
}

// Whether any pixel of `rect` is `color`.
bool hasColor(const QImage& image, const QRect& rect, const QColor& color)
{
    const QRgb wanted = color.rgb();
    for (int y = rect.top(); y <= rect.bottom(); ++y) {
        for (int x = rect.left(); x <= rect.right(); ++x) {
            if ((image.pixel(x, y) & 0xffffff) == (wanted & 0xffffff)) { return true; }
        }
    }
    return false;
}

QImage render(const RoundtableFrequencyPeek& peek)
{
    QImage image(peek.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::black);
    QPainter painter(&image);
    paintRoundtableView(painter, peek.viewForTest(), QRect(QPoint(0, 0), peek.size()));
    return image;
}

// A card too long for most pans: three on frequency and 14 readings.
// JJ's frequency: W4ECN and you on it. `reports` says which place has a
// reading: bit 0 W4ECN, bit 1 you.
RoundtableCardModel placesCard(Kind kind, int reports, quint64 hz = kViewedHz)
{
    RoundtableCardModel card;
    card.kind = kind;
    card.hz = hz;
    card.clockMs = kind == Kind::LastTalker ? 0 : 3000;
    card.endedAgoMs = kind == Kind::LastTalker ? 16000 : 0;
    if (kind == Kind::Talking || kind == Kind::LastTalker) { card.keyed = {QStringLiteral("W4ECN")}; }
    card.onFrequency = {RoundtableCardPerson{QStringLiteral("W4ECN"), kind == Kind::Talking, false, 0, QStringLiteral("r/a")},
                        RoundtableCardPerson{QStringLiteral("KG4VCF"), false, true, 0, QStringLiteral("r/me")}};
    for (int i = 0; i < 2; ++i) {
        RoundtableCardRow row = rowOf(card.onFrequency.at(i).name, -62.0 - 4.0 * i, 3000);
        row.you = card.onFrequency.at(i).you;
        row.id = card.onFrequency.at(i).id;
        row.reported = ((reports >> i) & 1) != 0;
        row.hasPeak = row.reported;
        card.rows.append(row);
    }
    return card;
}

RoundtableCardModel longTalker()
{
    RoundtableCardModel card = talker();
    for (int i = 0; i < 12; ++i) { card.rows.append(rowOf(QStringLiteral("K%1").arg(i), -70.0)); }
    return card;
}

// Counts the wheel events that reach a widget.
class WheelCounter : public QObject {
public:
    int count = 0;

protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        if (event->type() == QEvent::Wheel) { ++count; }
        return false;
    }
};

// Sends one wheel notch to `target` as the window system would, so an unhandled one
// climbs to the parent; true if something took it.
bool wheelNotch(QWidget* target, int angle)
{
    const QPoint position = target->rect().center();
    QWheelEvent event(QPointF(position), QPointF(target->mapToGlobal(position)), QPoint(), QPoint(0, angle), Qt::NoButton,
                      Qt::NoModifier, Qt::NoScrollPhase, false);
    QSpontaneKeyEvent::setSpontaneous(&event);
    QCoreApplication::instance()->notify(target, &event);
    return event.isAccepted();
}

int brightness(const QImage& image, const QRect& area)
{
    int total = 0;
    for (int y = area.top(); y <= area.bottom(); ++y) {
        for (int x = area.left(); x <= area.right(); ++x) { total += qGray(image.pixel(x, y)); }
    }
    return total;
}

} // namespace

class TestRoundtableFrequencyPeek : public QObject {
    Q_OBJECT

private slots:
    // A dragged spot is saved; no test leaves one for the next.
    // A move queued before the view last moved carries a position relative to
    // where it was (a native window on Windows). The drag follows the mouse on
    // screen, so such a move puts it where the mouse is, not back and forth.
    void aDragFollowsTheMouseOnScreenNotTheMovingView()
    {
        Canvas canvas;
        canvas.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 608);
        canvas.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        canvas.peek->refresh(talker(), std::nullopt, false);
        RoundtableFrequencyPeek* peek = canvas.peek;
        const QPoint home = peek->geometry().topLeft();
        const QPoint grab(20, 10);
        const QPoint pressGlobal = peek->mapToGlobal(grab);
        const auto moveTo = [peek](const QPoint& local, const QPoint& global) {
            QMouseEvent event(QEvent::MouseMove, QPointF(local), QPointF(global), Qt::NoButton, Qt::LeftButton,
                              Qt::NoModifier);
            QApplication::sendEvent(peek, &event);
        };
        sendMouse(peek, QEvent::MouseButtonPress, grab, Qt::LeftButton);
        moveTo(grab + QPoint(-100, -40), pressGlobal + QPoint(-100, -40));
        QCOMPARE(peek->geometry().topLeft(), home + QPoint(-100, -40));
        // Queued before that move: relative to the view at home, so 100 px to
        // the right of where the view is now.
        moveTo(grab + QPoint(-110, -45), pressGlobal + QPoint(-110, -45));
        QCOMPARE(peek->geometry().topLeft(), home + QPoint(-110, -45));
        sendMouse(peek, QEvent::MouseButtonRelease, grab, Qt::NoButton);
    }

    // On Windows, on a canvas, a picture of the view in a window of its own
    // moves while the head is dragged; the view hides under it and shows again
    // at the spot on the release. A close mid-drag takes the picture away too.
    // Elsewhere the view itself moves.
    void onACanvasAPictureMovesWhileTheHeadIsDragged()
    {
        Canvas canvas;
        canvas.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 608);
        canvas.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        canvas.peek->refresh(talker(), std::nullopt, false);
        RoundtableFrequencyPeek* peek = canvas.peek;
        const QPoint home = peek->geometry().topLeft();
        const QPoint grab(20, 10);
        const QPoint pressGlobal = peek->mapToGlobal(grab);
        const auto ghost = [&canvas]() {
            return canvas.canvas.findChild<QWidget*>(QStringLiteral("roundtablePeekDragGhost"));
        };
        const auto moveTo = [](QWidget* to, const QPoint& global) {
            QMouseEvent event(QEvent::MouseMove, QPointF(to->mapFromGlobal(global)), QPointF(global), Qt::NoButton,
                              Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(to, &event);
        };
#if defined(Q_OS_WIN)
        const bool pictured = peek->internalWinId() != 0;
#else
        const bool pictured = false;
#endif
        sendMouse(peek, QEvent::MouseButtonPress, grab, Qt::LeftButton);
        moveTo(peek, pressGlobal + QPoint(-200, -100));
        QCOMPARE(peek->geometry().topLeft(), home + QPoint(-200, -100));
        QCOMPARE(ghost() != nullptr, pictured);
        if (pictured) {
            QWidget* picture = ghost();
            QVERIFY(picture->isVisible());
            QVERIFY(!peek->isVisible());
            QCOMPARE(picture->geometry().topLeft(), canvas.canvas.mapToGlobal(peek->geometry().topLeft()));
            // The picture has the mouse now: its moves drive the drag.
            moveTo(picture, pressGlobal + QPoint(-300, -150));
            QCOMPARE(peek->geometry().topLeft(), home + QPoint(-300, -150));
            QCOMPARE(picture->geometry().topLeft(), canvas.canvas.mapToGlobal(peek->geometry().topLeft()));
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(grab), QPointF(pressGlobal + QPoint(-300, -150)),
                                Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            QApplication::sendEvent(picture, &release);
        } else {
            sendMouse(peek, QEvent::MouseButtonRelease, grab, Qt::NoButton);
        }
        QVERIFY(peek->isVisible());
        QCOMPARE(peek->geometry().topLeft(), home + (pictured ? QPoint(-300, -150) : QPoint(-200, -100)));
        QTRY_VERIFY(ghost() == nullptr);

        // Closed mid-drag: no picture left behind, and it stays closed.
        sendMouse(peek, QEvent::MouseButtonPress, grab, Qt::LeftButton);
        moveTo(peek, peek->mapToGlobal(grab) + QPoint(40, 40));
        peek->closePeek();
        QVERIFY(!peek->isVisible());
        QTRY_VERIFY(ghost() == nullptr);
    }

    void cleanup()
    {
        AppSettings::instance().remove(QStringLiteral("Roundtable/InspectorPos"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/InspectorCanvasPos"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/MessagesAlertColor"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/InspectorScale"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/InspectorScale/ws-pan"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/InspectorScale/ws-canvas"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/InspectorHeight"));
        AppSettings::instance().remove(QStringLiteral("Roundtable/InspectorHeight/ws-pan"));
    }

    void zoomStaysOnThisDesktopWithARemoteCore()
    {
        Pan pan;
        SettingsProxy proxy;
        proxy.applySnapshot({});
        proxy.setReady(true);
        AppSettings::instance().setRemoteBackend(&proxy);
        const auto restore = qScopeGuard([] { AppSettings::instance().setRemoteBackend(nullptr); });
        QSignalSpy writes(&proxy, &SettingsProxy::outboundWriteRequested);
        pan.peek->setScaleWorkspace(QStringLiteral("ws-pan"));
        pan.peek->setScale(1.5);
        pan.peek->setScaleWorkspace({});
        pan.peek->setScale(1.1);
        QCOMPARE(writes.count(), 0);
        AppSettings::instance().setRemoteBackend(nullptr);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorScale/ws-pan")).toString(),
                 QStringLiteral("1.500"));
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorScale")).toString(),
                 QStringLiteral("1.100"));
    }

    void stationaryPointerKeepsTheSameZoom()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), -71.0, false);
        QWidget* grip = pan.peek->gripForTest();
        const QPoint at = grip->rect().center();
        const QPoint target = grip->mapToGlobal(at) + QPoint(0, 95);
        sendMouse(grip, QEvent::MouseButtonPress, at, Qt::LeftButton);
        sendMouse(grip, QEvent::MouseMove, grip->mapFromGlobal(target), Qt::LeftButton);
        const QSize first = pan.peek->size();
        QVERIFY(first.width() > 300);
        for (int i = 0; i < 3; ++i) {
            sendMouse(grip, QEvent::MouseMove, grip->mapFromGlobal(target), Qt::LeftButton);
            QCOMPARE(pan.peek->size(), first);
        }
        sendMouse(grip, QEvent::MouseButtonRelease, grip->mapFromGlobal(target), Qt::NoButton);
    }

    void gripFollowsTheFreeEdgeAndLeavesBothActionsClickable()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), -71.0, false);
        QWidget* grip = pan.peek->gripForTest();
        for (bool pinRight : {false, true}) {
            pan.peek->setScale(1.0);
            pan.peek->setInspectorSpot(QRect(0, 0, 1100, 600), {}, 500, {}, pinRight);
            for (double zoom : {0.75, 1.0, 1.5, 2.0}) {
                pan.peek->setScale(zoom);
                QCOMPARE(grip->x(), pinRight ? 0 : pan.peek->width() - grip->width());
                QVERIFY(!grip->geometry().intersects(pan.tune()->geometry()));
                QVERIFY(!grip->geometry().intersects(pan.messages()->geometry()));
                QCOMPARE(pan.peek->childAt(pan.messages()->geometry().bottomRight()), pan.messages());
                if (pinRight) {
                    QCOMPARE(pan.peek->geometry().right(), 799);
                }
            }
        }
        pan.peek->setScale(1.0);
        const QPoint at = grip->rect().center();
        sendMouse(grip, QEvent::MouseButtonPress, at, Qt::LeftButton);
        sendMouse(grip, QEvent::MouseMove, at - QPoint(150, 0), Qt::LeftButton);
        sendMouse(grip, QEvent::MouseButtonRelease, at, Qt::NoButton);
        QCOMPARE(pan.peek->width(), 450);
        QCOMPARE(pan.peek->geometry().right(), 799);
    }

    void switchingSidesWhileResizingRefitsBothActionsOnRelease()
    {
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 400, 1100, 180), QRect(0, 0, 1100, 380), 200, 500, false, true);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), -71.0, false);
        QWidget* grip = pan.peek->gripForTest();
        QVERIFY(!pan.peek->upwardForTest());
        const QPoint at = grip->rect().center();
        sendMouse(grip, QEvent::MouseButtonPress, at, Qt::LeftButton);
        sendMouse(grip, QEvent::MouseMove, at + QPoint(150, 0), Qt::LeftButton);
        sendMouse(grip, QEvent::MouseButtonRelease, at, Qt::NoButton);
        QVERIFY(pan.peek->upwardForTest());
        QCOMPARE(grip->x(), 0);
        QVERIFY(!grip->geometry().intersects(pan.tune()->geometry()));
        dragHead(pan.peek, QPoint(20, 30));
        QCOMPARE(grip->geometry().right(), pan.peek->rect().right());
        QVERIFY(!grip->geometry().intersects(pan.messages()->geometry()));
    }

    void aNarrowPanFitsThenRestoresTheChosenZoom()
    {
        Pan pan;
        pan.peek->setScale(2.0);
        pan.peek->setInspectorSpot(QRect(0, 0, 320, 440), {}, 0);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), -71.0, false);
        QCOMPARE(pan.peek->width(), 320);
        QVERIFY(pan.tune()->fontMetrics().horizontalAdvance(pan.tune()->text()) < pan.tune()->width());
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorScale")).toString(),
                 QStringLiteral("2.000"));
        pan.peek->setInspectorSpot(QRect(0, 440, 1100, 200), QRect(0, 0, 1100, 410), 50);
        QVERIFY(pan.peek->upwardForTest());
        QCOMPARE(pan.peek->width(), 600);
        pan.peek->setInspectorSpot(QRect(0, 0, 1100, 600), {}, 50);
        QVERIFY(!pan.peek->upwardForTest());
        QCOMPARE(pan.peek->width(), 600);
    }

    void foldedListFitsItsPanEvenOnALargeCanvas()
    {
        Canvas canvas;
        canvas.peek->setScale(2.0);
        canvas.peek->setInspectorSpot(QRect(0, 20, 320, 440), {}, 0);
        canvas.peek->showFold(QVector<RoundtableFoldRow>(24));
        QCOMPARE(canvas.peek->width(), 320);
        QVERIFY(canvas.peek->maxScrollForTest() > 0);
        canvas.peek->setInspectorSpot(QRect(0, 20, 1100, 600), {}, 0);
        QCOMPARE(canvas.peek->width(), 600);
    }

    // Each workspace keeps its own size: zoomed in one, the other is untouched,
    // and switching back shows each its own, open or not.
    void eachWorkspaceKeepsItsOwnSize()
    {
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 100);
        pan.peek->setScaleWorkspace(QStringLiteral("ws-pan"));
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QSignalSpy resized(pan.peek, &RoundtableFrequencyPeek::resized);
        pan.peek->setScale(1.5);
        QCOMPARE(pan.peek->width(), 450);

        // The canvas workspace never was resized: 1x, and resizing it leaves the pan's.
        pan.peek->setScaleWorkspace(QStringLiteral("ws-canvas"));
        QVERIFY(std::abs(pan.peek->scale() - 1.0) < 1e-6);
        QCOMPARE(pan.peek->width(), 300);
        pan.peek->setScale(0.8);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorScale/ws-pan")).toString(),
                 QStringLiteral("1.500"));
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorScale/ws-canvas")).toString(),
                 QStringLiteral("0.800"));
        QVERIFY(!AppSettings::instance().value(QStringLiteral("Roundtable/InspectorScale")).isValid());

        // Back to the pan's workspace, and a new view there, show 1.5x again.
        pan.peek->setScaleWorkspace(QStringLiteral("ws-pan"));
        QVERIFY(std::abs(pan.peek->scale() - 1.5) < 1e-6);
        QCOMPARE(pan.peek->width(), 450);
        QCOMPARE(resized.size(), 4);
        Canvas canvas;
        canvas.peek->setScaleWorkspace(QStringLiteral("ws-canvas"));
        QVERIFY(std::abs(canvas.peek->scale() - 0.8) < 1e-6);
    }

    // The grip in the corner zooms the whole view: it is the same view at 1.5x,
    // its buttons and head in proportion, hanging from the same spot.
    void theGripZoomsTheWholeViewInProportion()
    {
        Pan pan;
        const QRect below(0, 330, 1100, 300);
        const QRect above(0, 0, 1200, 300);
        pan.peek->setInspectorSpot(below, above, 100);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        const QRect home = pan.peek->geometry();
        const QRect tuneAt1 = pan.tune()->geometry();
        QCOMPARE(home.width(), 300);
        QWidget* grip = pan.peek->gripForTest();
        QVERIFY(grip != nullptr);
        QVERIFY(grip->isVisibleTo(pan.peek));
        QCOMPARE(grip->geometry().bottomRight(), pan.peek->rect().bottomRight());

        QSignalSpy resized(pan.peek, &RoundtableFrequencyPeek::resized);
        QSignalSpy moved(pan.peek, &RoundtableFrequencyPeek::moved);
        // Dragged 150 px out from a 300 px view: 1.5x.
        const QPoint at = grip->rect().center();
        sendMouse(grip, QEvent::MouseButtonPress, at, Qt::LeftButton);
        sendMouse(grip, QEvent::MouseMove, at + QPoint(150, 0), Qt::LeftButton);
        QVERIFY(resized.size() >= 1);
        QCOMPARE(moved.size(), 0);
        sendMouse(grip, QEvent::MouseButtonRelease, at + QPoint(150, 0), Qt::NoButton);
        QCOMPARE(moved.size(), 1);
        QVERIFY(std::abs(pan.peek->scale() - 1.5) < 1e-6);
        QCOMPARE(pan.peek->inspectorWidth(), 450);
        QCOMPARE(pan.peek->width(), 450);
        // Same spot; the room under the strip still holds it.
        QCOMPARE(pan.peek->geometry().topLeft(), home.topLeft());
        QVERIFY(below.contains(pan.peek->geometry()));
        // Tune is the same button, zoomed.
        const QRect tune = pan.tune()->geometry();
        QVERIFY(std::abs(tune.left() - tuneAt1.left() * 1.5) <= 1);
        QVERIFY(std::abs(tune.width() - tuneAt1.width() * 1.5) <= 1);
        QVERIFY(std::abs(tune.height() - tuneAt1.height() * 1.5) <= 1);
        QCOMPARE(grip->geometry().bottomRight(), pan.peek->rect().bottomRight());
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorScale")).toString(),
                 QStringLiteral("1.500"));

        // A new view opens at the saved size.
        Pan other;
        QVERIFY(std::abs(other.peek->scale() - 1.5) < 1e-6);

        // A double-click on the grip puts it back to 1x.
        QTest::mouseDClick(grip, Qt::LeftButton, Qt::NoModifier, grip->rect().center());
        QVERIFY(std::abs(pan.peek->scale() - 1.0) < 1e-6);
        QCOMPARE(pan.peek->geometry(), home);
        QCOMPARE(pan.tune()->geometry(), tuneAt1);
    }

    // It zooms between 0.75x and 2x, never wider than the pan.
    void theZoomIsBounded()
    {
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 0);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        pan.peek->setScale(0.1);
        QVERIFY(std::abs(pan.peek->scale() - RoundtableFrequencyPeek::kMinScale) < 1e-6);
        pan.peek->setScale(9.0);
        QVERIFY(std::abs(pan.peek->scale() - RoundtableFrequencyPeek::kMaxScale) < 1e-6);
        pan.peek->setScale(1.0);

        QWidget* grip = pan.peek->gripForTest();
        const QPoint at = grip->rect().center();
        sendMouse(grip, QEvent::MouseButtonPress, at, Qt::LeftButton);
        sendMouse(grip, QEvent::MouseMove, at + QPoint(-5000, 0), Qt::LeftButton);
        sendMouse(grip, QEvent::MouseButtonRelease, at + QPoint(-5000, 0), Qt::NoButton);
        QVERIFY(std::abs(pan.peek->scale() - RoundtableFrequencyPeek::kMinScale) < 1e-6);

        // A narrow pan holds it to its own width.
        pan.widget.resize(450, 640);
        pan.peek->setScale(1.0);
        sendMouse(grip, QEvent::MouseButtonPress, at, Qt::LeftButton);
        sendMouse(grip, QEvent::MouseMove, at + QPoint(5000, 0), Qt::LeftButton);
        sendMouse(grip, QEvent::MouseButtonRelease, at + QPoint(5000, 0), Qt::NoButton);
        QVERIFY(std::abs(pan.peek->scale() - 1.5) < 1e-6);
    }

    // Zoomed, the head still drags and a row still answers where it is drawn.
    void zoomedTheHeadAndTheRowsAnswerWhereTheyAreDrawn()
    {
        Pan pan;
        pan.peek->setScale(2.0);
        QVector<RoundtableFoldRow> rows;
        for (int i = 0; i < 3; ++i) {
            RoundtableFoldRow row;
            row.roomId = QStringLiteral("frequency:lsb-%1").arg(7185000 + i * 50);
            row.hz = 7185000 + i * 50;
            row.state = static_cast<int>(RoundtableGlyph::Quiet);
            row.who = QStringLiteral("W%1ABC").arg(i);
            rows.append(row);
        }
        QSignalSpy asked(pan.peek, &RoundtableFrequencyPeek::foldRowClicked);
        pan.peek->showFold(rows);
        QCOMPARE(pan.peek->height(), 2 * roundtableFoldListHeight(3));
        const int rowStep = 30;
        QTest::mouseClick(pan.peek, Qt::LeftButton, Qt::NoModifier,
                          QPoint(80, 2 * (roundtableFoldListBodyTop() + rowStep + 14)));
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked.first().first().toString(), rows.at(1).roomId);

        // Below the 1x head but inside the 2x one: still the head.
        const QRect home = pan.peek->geometry();
        const QPoint grab(20, 2 * roundtableFoldListBodyTop() - 4);
        sendMouse(pan.peek, QEvent::MouseButtonPress, grab, Qt::LeftButton);
        sendMouse(pan.peek, QEvent::MouseMove, grab + QPoint(40, 30), Qt::LeftButton);
        sendMouse(pan.peek, QEvent::MouseButtonRelease, grab + QPoint(40, 30), Qt::NoButton);
        QCOMPARE(pan.peek->geometry().topLeft(), home.topLeft() + QPoint(40, 30));
    }

    // The bottom edge changes only the height: the top, the width and the zoom
    // stay, and the corner still zooms.
    void theBottomEdgeChangesOnlyTheHeight()
    {
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 100, 1100, 540), QRect(0, 0, 1200, 90), 100);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        const QRect home = pan.peek->geometry();
        QSignalSpy moved(pan.peek, &RoundtableFrequencyPeek::moved);
        pull(pan.peek->bottomEdgeForTest(), 90);
        QCOMPARE(pan.peek->geometry(), home.adjusted(0, 0, 0, 90));
        QVERIFY(std::abs(pan.peek->scale() - 1.0) < 1e-6);
        QVERIFY(!pan.peek->dragTopLeftForTest().has_value());
        QCOMPARE(moved.size(), 1);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorHeight")).toString(),
                 QString::number(home.height() + 90));
        // The buttons stay at the bottom, clear of both handles.
        QVERIFY(!pan.peek->bottomEdgeForTest()->geometry().intersects(pan.messages()->geometry()));
        QVERIFY(!pan.peek->bottomEdgeForTest()->geometry().intersects(pan.peek->gripForTest()->geometry()));
        QVERIFY(pan.peek->height() - pan.tune()->geometry().bottom() < 12);
        QVERIFY(!pan.peek->topEdgeForTest()->geometry().intersects(pan.close()->geometry()));

        // Stations coming and going leave the height alone.
        pan.peek->refresh(doubled(), std::nullopt, false);
        QCOMPARE(pan.peek->height(), home.height() + 90);

        // Never past the pan, never too short for a station and the buttons.
        pull(pan.peek->bottomEdgeForTest(), 5000);
        QCOMPARE(pan.peek->geometry().bottom(), 100 + 540 - 1 - kRoundtableDetailsGap);
        pull(pan.peek->bottomEdgeForTest(), -5000);
        QVERIFY(pan.peek->bodyHeightForTest() >= 36);
        QCOMPARE(pan.peek->geometry().topLeft(), home.topLeft());

        // The corner zooms the height with everything else.
        pan.peek->setChosenHeight(home.height() + 40);
        pan.peek->setScale(1.25);
        QVERIFY(std::abs(pan.peek->height() - (home.height() + 40) * 1.25) <= 1);
        pan.peek->setScale(1.0);

        // A new view opens as tall; a double-click fits the stations again.
        Pan other;
        QCOMPARE(other.peek->chosenHeight(), std::optional<int>(home.height() + 40));
        pan.peek->refresh(talker(), std::nullopt, false);
        QTest::mouseDClick(pan.peek->bottomEdgeForTest(), Qt::LeftButton);
        QCOMPARE(pan.peek->geometry(), home);
        QVERIFY(!AppSettings::instance().contains(QStringLiteral("Roundtable/InspectorHeight")));
    }

    // A long list in a full waterfall: the top edge pulls it up over the
    // spectrum until every station shows, the bottom staying put.
    void theTopEdgeMakesRoomForMoreStations()
    {
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 390, 1100, 250), QRect(0, 0, 1200, 380), 100);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(longTalker(), -71.0, false);
        QVERIFY(!pan.peek->upwardForTest());
        QVERIFY(pan.peek->foldedForTest());
        QVERIFY(pan.peek->maxScrollForTest() > 0);
        const QRect home = pan.peek->geometry();
        pull(pan.peek->topEdgeForTest(), -5000);
        QCOMPARE(pan.peek->geometry().bottom(), home.bottom());
        QCOMPARE(pan.peek->geometry().top(), 0);
        QCOMPARE(pan.peek->maxScrollForTest(), 0);
        QVERIFY(!pan.peek->foldedForTest());
        QVERIFY(pan.peek->dragTopLeftForTest().has_value());
        // It opens there again.
        const QRect tall = pan.peek->geometry();
        pan.peek->closePeek();
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(longTalker(), -71.0, false);
        QCOMPARE(pan.peek->geometry(), tall);
        // A double-click on the head puts it back in its spot's room.
        pan.peek->resetDragPosition();
        QCOMPARE(pan.peek->geometry(), home);
    }

    // Standing on the divider its bottom is held: the top edge grows it with
    // no change of spot.
    void openedUpwardTheTopEdgeIsTheFreeOne()
    {
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 560, 1100, 80), QRect(0, 0, 1200, 550), 100);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QVERIFY(pan.peek->upwardForTest());
        const QRect home = pan.peek->geometry();
        pull(pan.peek->topEdgeForTest(), -60);
        QCOMPARE(pan.peek->geometry(), home.adjusted(0, -60, 0, 0));
        QVERIFY(!pan.peek->dragTopLeftForTest().has_value());
        pull(pan.peek->bottomEdgeForTest(), 40);
        QCOMPARE(pan.peek->geometry(), home.adjusted(0, -60, 0, 40));
        QVERIFY(pan.peek->dragTopLeftForTest().has_value());
    }

    // Zoomed, dragged off its spot or on a canvas, an edge follows the mouse
    // and the other one holds; a still pointer changes nothing.
    void anEdgeFollowsTheMouseOnACanvasAndZoomed()
    {
        Canvas canvas;
        canvas.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 100);
        canvas.peek->setScale(1.3);
        canvas.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        canvas.peek->refresh(longTalker(), std::nullopt, false);
        const QRect home = canvas.peek->geometry();
        // Past the pan's own bottom (840), over the open canvas.
        pull(canvas.peek->bottomEdgeForTest(), 200);
        QCOMPARE(canvas.peek->geometry().topLeft(), home.topLeft());
        QVERIFY(std::abs(canvas.peek->height() - home.height() - 200) <= 1);
        const QRect grown = canvas.peek->geometry();
        QVERIFY(grown.bottom() > 840);
        pull(canvas.peek->topEdgeForTest(), -51);
        QCOMPARE(canvas.peek->geometry().bottom(), grown.bottom());
        QVERIFY(std::abs(canvas.peek->height() - grown.height() - 51) <= 1);

        const QRect before = canvas.peek->geometry();
        pull(canvas.peek->topEdgeForTest(), 0);
        QCOMPARE(canvas.peek->geometry(), before);
    }

    // Each workspace keeps its own height, on this desktop alone; a fold's
    // list is always as tall as its rows.
    void theHeightIsTheWorkspacesAndNotTheFoldLists()
    {
        Pan pan;
        pan.peek->setScaleWorkspace(QStringLiteral("ws-pan"));
        pan.peek->setChosenHeight(400);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorHeight/ws-pan")).toString(),
                 QStringLiteral("400"));
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QCOMPARE(pan.peek->height(), 400);
        pan.peek->setScaleWorkspace(QStringLiteral("ws-canvas"));
        QVERIFY(!pan.peek->chosenHeight().has_value());
        QVERIFY(pan.peek->height() != 400);
        pan.peek->setScaleWorkspace(QStringLiteral("ws-pan"));
        QCOMPARE(pan.peek->height(), 400);
        pan.peek->showFold(QVector<RoundtableFoldRow>(3));
        QCOMPARE(pan.peek->height(), roundtableFoldListHeight(3));
        QVERIFY(!pan.peek->bottomEdgeForTest()->isVisibleTo(pan.peek));
    }

    // On a canvas the grip zooms it just the same.
    void onACanvasTheGripZoomsItToo()
    {
        Canvas canvas;
        canvas.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 100);
        canvas.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        canvas.peek->refresh(talker(), std::nullopt, false);
        const QPoint home = canvas.peek->geometry().topLeft();
        QWidget* grip = canvas.peek->gripForTest();
        const QPoint at = grip->rect().center();
        sendMouse(grip, QEvent::MouseButtonPress, at, Qt::LeftButton);
        sendMouse(grip, QEvent::MouseMove, at + QPoint(0, 400), Qt::LeftButton);
        sendMouse(grip, QEvent::MouseButtonRelease, at + QPoint(0, 400), Qt::NoButton);
        QVERIFY(canvas.peek->scale() > 1.0);
        QCOMPARE(canvas.peek->width(), canvas.peek->inspectorWidth());
        QCOMPARE(canvas.peek->geometry().topLeft(), home);
    }

    // A message waiting lights Messages up in the chosen color, chat open or
    // not; a change of color shows on the next refresh; a press, another
    // frequency and a close each put it out.
    void messagesLightsUpWhileAMessageWaits()
    {
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 100);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QVERIFY(!pan.peek->messagesUnread());
        QVERIFY(!pan.messages()->styleSheet().contains(QStringLiteral("#e8a33d")));

        // The default color, and the chat window being open does not matter.
        pan.peek->setMessagesOpen(true);
        pan.peek->setMessagesUnread(true);
        QVERIFY(pan.peek->messagesUnread());
        QVERIFY(pan.messages()->styleSheet().contains(QStringLiteral("background: #e8a33d")));
        QCOMPARE(pan.messages()->toolTip(), QStringLiteral("New messages"));

        pan.peek->setScale(1.5);
        QVERIFY(pan.messages()->styleSheet().contains(QStringLiteral("font-size: 17px")));
        QVERIFY(pan.messages()->styleSheet().contains(QStringLiteral("background: #e8a33d")));

        // A color chosen in Setup while lit shows on the next refresh.
        AppSettings::instance().setValue(QStringLiteral("Roundtable/MessagesAlertColor"), QStringLiteral("#20c060"));
        QCOMPARE(RoundtableFrequencyPeek::messagesAlertColor(), QColor(0x20, 0xc0, 0x60));
        pan.peek->refresh(talker(), std::nullopt, false);
        QVERIFY(pan.messages()->styleSheet().contains(QStringLiteral("background: #20c060")));

        // Pressed: seen.
        pan.messages()->click();
        QVERIFY(!pan.peek->messagesUnread());
        QVERIFY(!pan.messages()->styleSheet().contains(QStringLiteral("#20c060")));
        QCOMPARE(pan.messages()->toolTip(), QStringLiteral("Close messages"));
        QVERIFY(pan.messages()->styleSheet().contains(QStringLiteral("font-size: 17px")));

        // The same frequency shown again keeps it; another frequency puts it out.
        pan.peek->setMessagesUnread(true);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QVERIFY(pan.peek->messagesUnread());
        pan.peek->showFor(kViewedHz + 3000, QStringLiteral("lsb"));
        QVERIFY(!pan.peek->messagesUnread());

        // A close puts it out.
        pan.peek->setMessagesUnread(true);
        pan.peek->closePeek();
        QVERIFY(!pan.peek->messagesUnread());

        // An unreadable color falls back to the default.
        AppSettings::instance().setValue(QStringLiteral("Roundtable/MessagesAlertColor"), QStringLiteral("not a color"));
        QCOMPARE(RoundtableFrequencyPeek::messagesAlertColor(), QColor(0xe8, 0xa3, 0x3d));
    }

    // Given a canvas that does not hold the pan, or the pan itself, it is the
    // pan's child as ever.
    void onlyACanvasHoldingThePanTakesIt()
    {
        Pan pan;
        QVERIFY(!pan.peek->isFree());
        QCOMPARE(pan.peek->anchor(), &pan.widget);
        QWidget elsewhere;
        auto* stray = new RoundtableFrequencyPeek(&pan.widget, &elsewhere);
        QCOMPARE(stray->parentWidget(), &pan.widget);
        QVERIFY(!stray->isFree());
        auto* self = new RoundtableFrequencyPeek(&pan.widget, &pan.widget);
        QCOMPARE(self->parentWidget(), &pan.widget);
        QVERIFY(!self->isFree());
    }

    // On a canvas it opens where it would on the pan, moved by where the pan
    // stands, and tells the pan where it is in the pan's own coordinates.
    void onACanvasItOpensUnderItsPansStrip()
    {
        const QRect below(0, 330, 1100, 300);
        const QRect above(0, 0, 1200, 300);
        Pan alone;
        alone.peek->setInspectorSpot(below, above, 608);
        alone.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        alone.peek->refresh(talker(), std::nullopt, false);

        Canvas canvas;
        QVERIFY(canvas.peek->isFree());
        QCOMPARE(canvas.peek->parentWidget(), &canvas.canvas);
        QCOMPARE(canvas.peek->anchor(), canvas.pan);
        canvas.peek->setInspectorSpot(below, above, 608);
        canvas.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        canvas.peek->refresh(talker(), std::nullopt, false);
        QVERIFY(canvas.peek->isVisible());
        QCOMPARE(canvas.peek->geometry(), alone.peek->geometry().translated(Canvas::kContainerAt));
        QCOMPARE(canvas.peek->inspectorRect(), alone.peek->geometry());
    }

    // On macOS main.cpp makes native only the widgets that ask. On a canvas the
    // view is the pans' sibling, so it asks: otherwise it is drawn under the
    // spectrum's native view, which takes its clicks, and it cannot be dragged.
    // On a pan it is inside that view already and asks for nothing.
    void onMacOSOnACanvasItIsANativeWindowOverThePan()
    {
#if !defined(Q_OS_MAC)
        QSKIP("Only macOS turns off Qt's native siblings.");
#else
        const bool wasOn = QCoreApplication::testAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
        QCoreApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings, true);
        const auto restore = qScopeGuard([wasOn]() {
            QCoreApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings, wasOn);
        });

        Canvas canvas;
        QVERIFY(canvas.peek->isFree());
        QVERIFY(canvas.pan->testAttribute(Qt::WA_NativeWindow));
        QVERIFY(canvas.peek->testAttribute(Qt::WA_NativeWindow));
        // Its own window only: the canvas is not made native for it.
        QVERIFY(!canvas.canvas.testAttribute(Qt::WA_NativeWindow));

        Pan pan;
        QVERIFY(!pan.peek->isFree());
        QVERIFY(!pan.peek->testAttribute(Qt::WA_NativeWindow));
#endif
    }

    // The head drags it off the pan, anywhere on the canvas and no further; the
    // spot is kept relative to the pan, under its own key.
    void onACanvasTheHeadDragsItOffThePan()
    {
        Canvas canvas;
        QSignalSpy moved(canvas.peek, &RoundtableFrequencyPeek::moved);
        canvas.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 608);
        canvas.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        canvas.peek->refresh(talker(), std::nullopt, false);
        const QRect home = canvas.peek->geometry();

        dragHead(canvas.peek, QPoint(-800, -450));
        QCOMPARE(moved.size(), 1);
        const QPoint left = home.topLeft() + QPoint(-800, -450);
        QCOMPARE(canvas.peek->geometry().topLeft(), left);
        // Past the pan's left and top edges, where the pan would have clamped it.
        QVERIFY(canvas.peek->geometry().left() < Canvas::kContainerAt.x());
        QVERIFY(canvas.peek->geometry().top() < Canvas::kContainerAt.y());
        const QPoint relative = left - Canvas::kContainerAt;
        QCOMPARE(*canvas.peek->dragTopLeftForTest(), relative);
        QCOMPARE(canvas.peek->inspectorRect().topLeft(), relative);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorCanvasPos")).toString(),
                 QStringLiteral("%1,%2").arg(relative.x()).arg(relative.y()));
        QVERIFY(!AppSettings::instance().value(QStringLiteral("Roundtable/InspectorPos")).isValid());

        // The canvas's edge holds it.
        dragHead(canvas.peek, QPoint(-5000, -5000));
        QCOMPARE(canvas.peek->geometry().topLeft(), QPoint(0, 0));
        dragHead(canvas.peek, QPoint(5000, 5000));
        QCOMPARE(canvas.peek->geometry().bottomRight(),
                 QPoint(canvas.canvas.width() - 1, canvas.canvas.height() - 1));

        // A double-click on the head puts it back under the strip.
        QTest::mouseDClick(canvas.peek, Qt::LeftButton, Qt::NoModifier, QPoint(20, 10));
        QCOMPARE(canvas.peek->geometry(), home);
        QVERIFY(!AppSettings::instance().value(QStringLiteral("Roundtable/InspectorCanvasPos")).isValid());
    }

    // The pan's container moved on the canvas takes the view with it, dragged
    // or not; closed, the container takes the view out of sight with it.
    void onACanvasItFollowsAndHidesWithThePansContainer()
    {
        Canvas canvas;
        canvas.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 608);
        canvas.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        canvas.peek->refresh(talker(), std::nullopt, false);
        const QRect home = canvas.peek->geometry();
        canvas.container->move(Canvas::kContainerAt + QPoint(100, 50));
        QCOMPARE(canvas.peek->geometry(), home.translated(100, 50));

        dragHead(canvas.peek, QPoint(-300, -200));
        const QRect dragged = canvas.peek->geometry();
        canvas.container->move(Canvas::kContainerAt);
        QCOMPARE(canvas.peek->geometry(), dragged.translated(-100, -50));

        canvas.container->hide();
        QVERIFY(!canvas.peek->isVisible());
        QVERIFY(canvas.peek->isOpen());
        canvas.container->show();
        QVERIFY(canvas.peek->isVisible());
        QCOMPARE(canvas.peek->geometry(), dragged.translated(-100, -50));
        // Opened while the pan is out of sight, it waits for the pan.
        canvas.peek->closePeek();
        canvas.container->hide();
        canvas.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QVERIFY(canvas.peek->isOpen());
        QVERIFY(!canvas.peek->isVisible());
    }

    // A spot saved on a canvas is the canvas's: a pan's own inspector ignores it,
    // and a canvas one opens there, even left of and above its pan.
    void aCanvasSpotIsTheCanvassAlone()
    {
        AppSettings::instance().setValue(QStringLiteral("Roundtable/InspectorCanvasPos"), QStringLiteral("-120,-60"));
        Pan pan;
        QVERIFY(!pan.peek->dragTopLeftForTest());
        Canvas canvas;
        QCOMPARE(*canvas.peek->dragTopLeftForTest(), QPoint(-120, -60));
        canvas.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        canvas.peek->refresh(talker(), std::nullopt, false);
        QCOMPARE(canvas.peek->geometry().topLeft(), Canvas::kContainerAt + QPoint(-120, -60));
    }

    // Moved to another parent, the pan's container asks whoever placed the view;
    // the pan deleted, the view goes with it.
    void onACanvasAReparentAsksAndADeletedPanTakesTheView()
    {
        Canvas canvas;
        QSignalSpy host(canvas.peek, &RoundtableFrequencyPeek::hostChanged);
        QWidget other;
        canvas.container->setParent(&other);
        QVERIFY(host.size() >= 1);

        Canvas second;
        QPointer<RoundtableFrequencyPeek> peek = second.peek;
        second.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QSignalSpy closed(second.peek, &RoundtableFrequencyPeek::closed);
        delete second.pan;
        QCOMPARE(closed.size(), 1);
        QTRY_VERIFY(peek.isNull());
    }

    void theHeadDragsItAndAReopenKeepsTheSpot()
    {
        const auto send = [](QWidget* to, QEvent::Type type, const QPoint& at, Qt::MouseButtons buttons) {
            QMouseEvent event(type, QPointF(at), QPointF(to->mapToGlobal(at)),
                              type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, buttons, Qt::NoModifier);
            QApplication::sendEvent(to, &event);
        };
        const QRect below(0, 330, 1100, 300);
        const QRect above(0, 0, 1200, 300);
        Pan pan;
        QSignalSpy moved(pan.peek, &RoundtableFrequencyPeek::moved);
        pan.peek->setInspectorSpot(below, above, 608);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        const QRect home = pan.peek->geometry();
        QVERIFY(!pan.peek->dragTopLeftForTest());

        // Pressed on the head, left of its buttons, and dragged up and left.
        const QPoint grab(20, 10);
        send(pan.peek, QEvent::MouseButtonPress, grab, Qt::LeftButton);
        send(pan.peek, QEvent::MouseMove, grab + QPoint(-300, -200), Qt::LeftButton);
        send(pan.peek, QEvent::MouseButtonRelease, grab + QPoint(-300, -200), Qt::NoButton);
        QCOMPARE(moved.size(), 1);
        QCOMPARE(pan.peek->geometry().topLeft(), home.topLeft() + QPoint(-300, -200));
        QCOMPARE(pan.peek->geometry().size(), home.size());
        const QPoint saved = home.topLeft() + QPoint(-300, -200);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorPos")).toString(),
                 QStringLiteral("%1,%2").arg(saved.x()).arg(saved.y()));
        QVERIFY(pan.peek->isOpen());

        // Closed and opened again, as from the strip: it comes back where it was left.
        const QRect left = pan.peek->geometry();
        pan.peek->closePeek();
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QCOMPARE(pan.peek->geometry().topLeft(), left.topLeft());
        // A new spot from the strip does not pull it back.
        pan.peek->setInspectorSpot(below, above, 292);
        QCOMPARE(pan.peek->geometry().topLeft(), left.topLeft());

        // Dragged past the pan's edge, the edge holds it.
        send(pan.peek, QEvent::MouseButtonPress, grab, Qt::LeftButton);
        send(pan.peek, QEvent::MouseMove, grab + QPoint(-5000, -5000), Qt::LeftButton);
        send(pan.peek, QEvent::MouseButtonRelease, grab + QPoint(-5000, -5000), Qt::NoButton);
        QCOMPARE(pan.peek->geometry().topLeft(), QPoint(0, 0));

        // A new view on another pan opens at the saved spot too.
        Pan other;
        other.peek->setInspectorSpot(below, above, 608);
        other.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        other.peek->refresh(talker(), std::nullopt, false);
        QCOMPARE(other.peek->geometry().topLeft(), QPoint(0, 0));

        // A double-click on the head puts it back under the strip and forgets the spot.
        QTest::mouseDClick(pan.peek, Qt::LeftButton, Qt::NoModifier, grab);
        QVERIFY(!pan.peek->dragTopLeftForTest());
        QCOMPARE(pan.peek->geometry().left(), 292);
        QCOMPARE(pan.peek->geometry().top(), below.top() + 4);
        QVERIFY(!AppSettings::instance().value(QStringLiteral("Roundtable/InspectorPos")).isValid());
    }

    // A press below the head moves nothing.
    void theBodyDoesNotDrag()
    {
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 608);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        const QRect home = pan.peek->geometry();
        const QPoint body(20, home.height() / 2);
        QMouseEvent press(QEvent::MouseButtonPress, QPointF(body), QPointF(pan.peek->mapToGlobal(body)),
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(pan.peek, &press);
        const QPoint to = body + QPoint(-200, -100);
        QMouseEvent move(QEvent::MouseMove, QPointF(to), QPointF(pan.peek->mapToGlobal(to)),
                         Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(pan.peek, &move);
        QCOMPARE(pan.peek->geometry(), home);
        QVERIFY(!pan.peek->dragTopLeftForTest());
    }

    // Closed in the middle of a drag (Escape, ×), the next open starts clean:
    // a press and move in the body neither moves it nor saves a spot.
    void aDragCutShortByACloseLeavesNothingBehind()
    {
        const auto send = [](QWidget* to, QEvent::Type type, const QPoint& at, Qt::MouseButtons buttons) {
            QMouseEvent event(type, QPointF(at), QPointF(to->mapToGlobal(at)),
                              type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, buttons, Qt::NoModifier);
            QApplication::sendEvent(to, &event);
        };
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 608);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        const QPoint grab(20, 10);
        send(pan.peek, QEvent::MouseButtonPress, grab, Qt::LeftButton);
        send(pan.peek, QEvent::MouseMove, grab + QPoint(-300, -200), Qt::LeftButton);
        pan.peek->closePeek();

        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        const QRect at = pan.peek->geometry();
        const QVariant savedBefore = AppSettings::instance().value(QStringLiteral("Roundtable/InspectorPos"));
        const QPoint body(20, at.height() / 2);
        send(pan.peek, QEvent::MouseButtonPress, body, Qt::LeftButton);
        send(pan.peek, QEvent::MouseMove, body + QPoint(-200, -100), Qt::LeftButton);
        send(pan.peek, QEvent::MouseButtonRelease, body + QPoint(-200, -100), Qt::NoButton);
        QCOMPARE(pan.peek->geometry(), at);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorPos")), savedBefore);
    }

    // The head's ⋯ and × are buttons, not the handle: they show the arrow.
    void theHeadButtonsShowTheArrow()
    {
        Pan pan;
        QCOMPARE(pan.close()->cursor().shape(), Qt::ArrowCursor);
        QCOMPARE(pan.more()->cursor().shape(), Qt::ArrowCursor);
    }

    // A pan shrunk under a dragged inspector keeps it wholly on the pan, and the
    // spot it was left at comes back when the pan grows again.
    void aShrunkPanKeepsADraggedInspectorOnIt()
    {
        const auto send = [](QWidget* to, QEvent::Type type, const QPoint& at, Qt::MouseButtons buttons) {
            QMouseEvent event(type, QPointF(at), QPointF(to->mapToGlobal(at)),
                              type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, buttons, Qt::NoModifier);
            QApplication::sendEvent(to, &event);
        };
        Pan pan;
        pan.peek->setInspectorSpot(QRect(0, 330, 1100, 300), QRect(0, 0, 1200, 300), 608);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        const QRect home = pan.peek->geometry();
        const QPoint grab(20, 10);
        send(pan.peek, QEvent::MouseButtonPress, grab, Qt::LeftButton);
        send(pan.peek, QEvent::MouseMove, grab + QPoint(-300, -200), Qt::LeftButton);
        send(pan.peek, QEvent::MouseButtonRelease, grab + QPoint(-300, -200), Qt::NoButton);
        const QPoint spot = home.topLeft() + QPoint(-300, -200);
        QCOMPARE(pan.peek->geometry().topLeft(), spot);
        const QString saved = QStringLiteral("%1,%2").arg(spot.x()).arg(spot.y());

        // Too small to hold it at its spot, still big enough to hold it.
        // (The pan has a smallest size of its own.)
        const QSize small = QSize(home.width() + 50, home.height() + 50).expandedTo(pan.widget.minimumSize());
        QVERIFY(!QRect(QPoint(0, 0), small).contains(QRect(spot, home.size())));
        pan.widget.resize(small);
        QTRY_COMPARE(pan.widget.size(), small);
        QTRY_VERIFY(pan.widget.rect().contains(pan.peek->geometry()));
        QCOMPARE(pan.peek->geometry().size(), home.size());
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorPos")).toString(), saved);

        pan.widget.resize(1200, 640);
        QTRY_COMPARE(pan.widget.size(), QSize(1200, 640));
        QTRY_COMPARE(pan.peek->geometry().topLeft(), spot);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Roundtable/InspectorPos")).toString(), saved);
    }

    // D35: the distance and nothing else, and no line at all on your own frequency.
    void theLineSaysHowFar()
    {
        RoundtableViewModel view;
        view.card.hz = kViewedHz;
        view.family = QStringLiteral("lsb");
        view.sliceHz = kSliceHz;
        const QChar minus(0x2212);
        QCOMPARE(roundtableViewSubText(view), QStringLiteral("Viewing · %1").arg(minus) + QStringLiteral("11.4 kHz"));
        view.card.hz = kSliceHz + 1400;
        view.family = QStringLiteral("fdvu");
        view.sliceName = QStringLiteral("B");
        QCOMPARE(roundtableViewSubText(view), QStringLiteral("Viewing · +1.4 kHz"));
        // Another family on the slice's own frequency has no distance to give.
        view.card.hz = kSliceHz;
        view.family = QStringLiteral("cw");
        QCOMPARE(roundtableViewSubText(view), QStringLiteral("Viewing"));
        // Nor does a window with no slice.
        view.card.hz = kViewedHz;
        view.sliceName.clear();
        QCOMPARE(roundtableViewSubText(view), QStringLiteral("Viewing"));
        view.mine = true;
        QVERIFY(roundtableViewSubText(view).isEmpty());
    }

    void offsetsAndPathsAreWrittenAsTheBoardDoes()
    {
        QCOMPARE(roundtableViewOffsetText(0), QStringLiteral("on freq"));
        QCOMPARE(roundtableViewOffsetText(20), QStringLiteral("+20 Hz"));
        QCOMPARE(roundtableViewOffsetText(-40), QString(QChar(0x2212)) + QStringLiteral("40 Hz"));
        RoundtableCardRow row = rowOf(QStringLiteral("W2ABC"), -70.0);
        QCOMPARE(roundtableViewPathText(row, true, true), QStringLiteral("%1 mi 087°").arg(QLocale().toString(1243)));
        QCOMPARE(roundtableViewPathText(row, false, false), QStringLiteral("%1 km").arg(QLocale().toString(2000)));
        row.km.reset();
        row.bearingDeg.reset();
        QVERIFY(roundtableViewPathText(row, true, true).isEmpty());
    }

    void theHeadSaysNobodyTalkingOnceNoTurnIsOpen()
    {
        RoundtableCardModel card;
        QCOMPARE(roundtableViewHeadText(card), QStringLiteral("Nobody talking"));
        card.kind = Kind::LastTalker;
        card.keyed = {QStringLiteral("W1AW")};
        QCOMPARE(roundtableViewHeadText(card), QStringLiteral("Nobody talking"));
        card.kind = Kind::LastDouble;
        QCOMPARE(roundtableViewHeadText(card), QStringLiteral("Last double"));
        card.kind = Kind::Talking;
        QCOMPARE(roundtableViewHeadText(card), QStringLiteral("W1AW"));
        card.kind = Kind::Unknown;
        QCOMPARE(roundtableViewHeadText(card), QStringLiteral("Unknown signal"));
    }

    void aDroppedLinkSaysLastKnown()
    {
        RoundtableCardModel card = talker();
        card.frozen = true;
        card.note = QStringLiteral("Reconnecting");
        QCOMPARE(roundtableViewLinkText(card), QStringLiteral("Reconnecting · last known"));
        card.note = QStringLiteral("Offline since 14:32 UTC");
        QCOMPARE(roundtableViewLinkText(card), QStringLiteral("Offline since 14:32 UTC · last known"));
        card.frozen = false;
        card.note = QStringLiteral("You are hidden");
        QCOMPARE(roundtableViewLinkText(card), QStringLiteral("You are hidden"));
    }

    void itOpensInsideThePanWithoutTakingAnything()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QVERIFY(pan.peek->isOpen());
        QVERIFY(pan.peek->isVisible());
        QCOMPARE(pan.peek->parentWidget(), &pan.widget);
        QCOMPARE(pan.peek->width(), 300);
        QVERIFY(pan.widget.rect().contains(pan.peek->geometry()));
        // Not an overlay panel, so it is never a tag keep-out; no keyboard.
        QVERIFY(!pan.peek->inherits("NereusSDR::SpectrumOverlayPanel"));
        QCOMPARE(pan.peek->focusPolicy(), Qt::NoFocus);
        QCOMPARE(pan.tune()->focusPolicy(), Qt::NoFocus);
        QCOMPARE(pan.messages()->focusPolicy(), Qt::NoFocus);
        QCOMPARE(pan.close()->focusPolicy(), Qt::NoFocus);
    }

    // No radio is not transmitting: Tune greys for its own reason.
    void noRadioGreysTuneAndSaysSo()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false, false);
        QVERIFY(!pan.tune()->isEnabled());
        QCOMPARE(pan.tune()->toolTip(), QStringLiteral("No radio connected"));
        QVERIFY(pan.peek->isOpen());
        pan.peek->refresh(talker(), std::nullopt, true, true);
        QCOMPARE(pan.tune()->toolTip(), QStringLiteral("Not while you transmit"));
        pan.peek->refresh(talker(), std::nullopt, false, true);
        QVERIFY(pan.tune()->isEnabled());
        QVERIFY(pan.tune()->toolTip().isEmpty());
    }

    // A short body keeps its rows readable: the fade takes at most half of it.
    void theFadeNeverCoversAShortBody()
    {
        QCOMPARE(roundtableViewFadeHeight(11), 5);
        QCOMPARE(roundtableViewFadeHeight(44), 22);
        QCOMPARE(roundtableViewFadeHeight(400), 22);
        QCOMPARE(roundtableViewFadeHeight(0), 0);
    }

    void aViewNeverBecomesATagKeepOutOrDirtiesTheStaticOverlay()
    {
        Pan pan;
        RoundtableTag tag;
        tag.roomId = QStringLiteral("frequency:lsb-7188600");
        tag.hz = kViewedHz;
        tag.state = static_cast<int>(RoundtableGlyph::Talking);
        tag.label = QStringLiteral("VE3XYZ");
        pan.widget.setRoundtableTags({tag}, RoundtableTagDisplay::Live);
        const QRect spec = pan.widget.roundtableTagSpectrumRectForTest();
        const auto hits = [&]() {
            QImage image(pan.widget.size(), QImage::Format_ARGB32_Premultiplied);
            QPainter painter(&image);
            pan.widget.drawRoundtableTagsForTest(painter, spec);
            return pan.widget.roundtableTagHitsForTest();
        };
        const QRect before = hits().value(0).rect;
        QVERIFY(before.isValid());
        QCoreApplication::processEvents();
        pan.widget.clearOverlayStaticDirtyForTest();
        // Open right over the tag: the tag does not move for it.
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(doubled(), -71.0, false);
        pan.widget.setRoundtableViewedRoom(tag.roomId);
        QCoreApplication::processEvents();
        QCOMPARE(hits().value(0).rect, before);
        QVERIFY(!pan.widget.overlayStaticDirtyForTest());
        pan.peek->closePeek();
        pan.widget.setRoundtableViewedRoom(QString());
        QCoreApplication::processEvents();
        QVERIFY(!pan.widget.overlayStaticDirtyForTest());
    }

    void theViewedTagIsOutlined()
    {
        Pan pan;
        RoundtableTag tag;
        tag.roomId = QStringLiteral("frequency:lsb-7188600");
        tag.hz = kViewedHz;
        tag.label = QStringLiteral("VE3XYZ");
        pan.widget.setRoundtableTags({tag}, RoundtableTagDisplay::Live);
        const auto draw = [&]() {
            QImage image(pan.widget.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::black);
            QPainter painter(&image);
            pan.widget.drawRoundtableTagsForTest(painter, pan.widget.roundtableTagSpectrumRectForTest());
            return image;
        };
        const QColor outline(0x5e, 0x8d, 0xb8);
        QImage image = draw();
        const QRect around = pan.widget.roundtableTagHitsForTest().value(0).rect.adjusted(-3, -3, 3, 3);
        QVERIFY(!hasColor(image, around, outline));
        pan.widget.setRoundtableViewedRoom(tag.roomId);
        image = draw();
        QVERIFY(hasColor(image, around, outline));
    }

    void tuneIsDisabledWhileKeyedAndWhenAlreadyThereAndNeverHidden()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QCOMPARE(pan.tune()->text(), QStringLiteral("Tune slice A here"));
        QVERIFY(pan.tune()->isEnabled());
        QSignalSpy tune(pan.peek, &RoundtableFrequencyPeek::tuneRequested);
        pan.tune()->click();
        QCOMPARE(tune.size(), 1);
        QCOMPARE(tune.first().first().toULongLong(), kViewedHz);

        // Keying disables it at once and the view stays open.
        pan.peek->refresh(talker(), std::nullopt, true);
        QVERIFY(pan.peek->isOpen());
        QVERIFY(!pan.tune()->isEnabled());
        QVERIFY(!pan.tune()->isHidden());
        pan.tune()->click();
        QCOMPARE(tune.size(), 1);
        pan.peek->refresh(talker(), std::nullopt, false);
        QVERIFY(pan.tune()->isEnabled());

        // Already there, in the same family. The other family is somewhere else.
        pan.peek->setSlice(kViewedHz, QStringLiteral("lsb"), QStringLiteral("A"));
        QVERIFY(!pan.tune()->isEnabled());
        pan.peek->setSlice(kViewedHz, QStringLiteral("usb"), QStringLiteral("A"));
        QVERIFY(pan.tune()->isEnabled());
        pan.peek->setSlice(kSliceHz, QStringLiteral("lsb"), QStringLiteral("C"));
        QCOMPARE(pan.tune()->text(), QStringLiteral("Tune slice C here"));
    }

    // Digital voice design 8.3: the offer takes Tune's place on the same button,
    // gray with its reason, and its press asks for the switch, not a tune.
    void theOfferTakesTunesPlace()
    {
        Pan pan;
        constexpr quint64 kHz = 14225000;
        RoundtableCardModel card = talker();
        card.hz = kHz;
        card.digital = true;
        card.voice = QStringLiteral("NORAV2");
        pan.peek->setSlice(kHz, QStringLiteral("usb"), QStringLiteral("A"));
        pan.peek->showFor(kHz, QStringLiteral("fdvu"));
        pan.peek->refresh(card, std::nullopt, false);
        QCOMPARE(pan.tune()->text(), QStringLiteral("Tune slice A here"));
        const QRect tuneAt = pan.tune()->geometry();
        const QRect peekAt = pan.peek->geometry();
        QSignalSpy tune(pan.peek, &RoundtableFrequencyPeek::tuneRequested);
        QSignalSpy change(pan.peek, &RoundtableFrequencyPeek::switchRequested);

        VoiceSwitch offer;
        offer.shown = true;
        offer.enabled = true;
        offer.text = QStringLiteral("Switch slice A to MONDRIAN");
        offer.tip = QStringLiteral("What it does");
        offer.target = DSPMode::MONDRIAN;
        offer.hz = 14225040;
        pan.peek->setVoiceSwitch(offer);
        QCOMPARE(pan.tune()->text(), offer.text);
        QCOMPARE(pan.tune()->toolTip(), offer.tip);
        QVERIFY(pan.tune()->isEnabled());
        // The longest words fit, and nothing moved for them.
        QCOMPARE(pan.tune()->geometry(), tuneAt);
        QCOMPARE(pan.peek->geometry(), peekAt);
        QStyleOptionButton option;
        option.initFrom(pan.tune());
        const QRect words = pan.tune()->style()->subElementRect(QStyle::SE_PushButtonContents, &option, pan.tune());
        QVERIFY(words.width() < pan.tune()->width());
        QVERIFY2(pan.tune()->fontMetrics().horizontalAdvance(offer.text) <= words.width(),
                 qPrintable(QStringLiteral("%1 in %2").arg(pan.tune()->fontMetrics().horizontalAdvance(offer.text))
                                .arg(words.width())));
        pan.tune()->click();
        QCOMPARE(tune.size(), 0);
        QCOMPARE(change.size(), 1);
        QCOMPARE(change.first().at(0).value<DSPMode>(), DSPMode::MONDRIAN);
        QCOMPARE(change.first().at(1).toLongLong(), 14225040LL);

        offer.enabled = false;
        offer.tip = QStringLiteral("Not while you transmit");
        pan.peek->setVoiceSwitch(offer);
        QVERIFY(!pan.tune()->isEnabled());
        QVERIFY(!pan.tune()->isHidden());
        QCOMPARE(pan.tune()->toolTip(), offer.tip);
        pan.tune()->click();
        QCOMPARE(change.size(), 1);
        // Gone with the talker, or with another frequency.
        pan.peek->setVoiceSwitch({});
        QCOMPARE(pan.tune()->text(), QStringLiteral("Tune slice A here"));
        pan.peek->setVoiceSwitch(offer);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QCOMPARE(pan.tune()->text(), QStringLiteral("Tune slice A here"));
    }

    void messagesAsksForThisFrequency()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QSignalSpy messages(pan.peek, &RoundtableFrequencyPeek::messagesRequested);
        pan.messages()->click();
        QCOMPARE(messages.size(), 1);
        QCOMPARE(messages.first().first().toULongLong(), kViewedHz);
        QVERIFY(pan.peek->isOpen());
    }

    void yourPanLeadsTheReadingsOnlyWhileSomeoneIsOnTheAir()
    {
        RoundtableViewModel view;
        view.card = talker();
        view.panDbm = -74.0;
        view.panPeakDbm = -72.0;
        QVector<RoundtableCardRow> rows = roundtableViewRows(view);
        QCOMPARE(rows.size(), 3);
        QCOMPARE(rows.first().label, QStringLiteral("Your pan"));
        QCOMPARE(rows.first().dbm, -74.0);
        QCOMPARE(rows.first().peakDbm, -72.0);
        QVERIFY(rows.first().hasPeak);
        QVERIFY(!rows.first().km.has_value());
        QCOMPARE(rows.at(1).call, QStringLiteral("W2ABC"));

        view.card = doubled();
        QCOMPARE(roundtableViewRows(view).first().label, QStringLiteral("Your pan"));

        // A dash off the pan and with nobody talking, so the view keeps its
        // height; none on a frozen card.
        view.panDbm.reset();
        rows = roundtableViewRows(view);
        QCOMPARE(rows.size(), 3);
        QVERIFY(!rows.first().reported);
        view.panDbm = -74.0;
        view.card = RoundtableCardModel{};
        rows = roundtableViewRows(view);
        QCOMPARE(rows.size(), 1);
        QVERIFY(!rows.first().reported);
        view.card = talker();
        view.card.kind = Kind::LastTalker;
        rows = roundtableViewRows(view);
        QCOMPARE(rows.size(), 3);
        QVERIFY(!rows.first().reported);
        view.card = talker();
        view.card.frozen = true;
        QCOMPARE(roundtableViewRows(view).size(), 2);
    }

    void aDoubleHasCombinedStripesAndNoPath()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(doubled(), -71.0, false);
        const QImage image = render(*pan.peek);
        const QRect rail(6, 1, pan.peek->width() - 12, 3);
        QVERIFY(hasColor(image, rail, QColor(0xe0, 0x6c, 0x6e)));
        QVERIFY(hasColor(image, rail, QColor(0x3a, 0x1a, 0x1b)));
        for (const RoundtableCardRow& row : pan.peek->viewForTest().card.rows) {
            QVERIFY(roundtableViewPathText(row, true, true).isEmpty());
        }
    }

    void aFrozenViewDrawsNoLiveColor()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        RoundtableCardModel card = doubled();
        card.frozen = true;
        card.note = QStringLiteral("Reconnecting");
        for (RoundtableCardRow& row : card.rows) { row.hasPeak = false; }
        pan.peek->refresh(card, -71.0, false);
        const QImage image = render(*pan.peek);
        const QRect all(QPoint(0, 0), image.size());
        QVERIFY(!hasColor(image, all, QColor(0xe0, 0x6c, 0x6e)));
        QVERIFY(!hasColor(image, all, QColor(0x3a, 0x1a, 0x1b)));
        QVERIFY(hasColor(image, all, QColor(0x60, 0x60, 0x66)));
    }

    void valuesUpdateInPlaceAndOnlyStructureResizes()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), -71.0, false);
        const QRect geometry = pan.peek->geometry();
        const QRect tune = pan.tune()->geometry();
        for (int i = 0; i < 200; ++i) {
            RoundtableCardModel card = talker();
            card.rows[0].dbm = -60.0 - i % 30;
            card.clockMs += i * 1000;
            pan.peek->refresh(card, -70.0 - i % 20, false);
            QCOMPARE(pan.peek->geometry(), geometry);
        }
        QCOMPARE(pan.tune()->geometry(), tune);
        RoundtableCardModel more = talker();
        more.onFrequency.append(RoundtableCardPerson{QStringLiteral("K4ABC"), false, false, 0});
        pan.peek->refresh(more, -71.0, false);
        QVERIFY(pan.peek->height() > geometry.height());
    }

    // JJ's capture: the details grew and shrank by a row as reports came and went,
    // and moved with the line. Now one row per station: nothing moves until a
    // station joins or leaves.
    void theDetailsHoldStillAsReportsComeAndGo()
    {
        for (const bool own : {true, false}) {
            Pan pan;
            pan.peek->setInspectorSpot(QRect(0, 330, 1100, 400), QRect(0, 0, 1200, 300), 608);
            const quint64 hz = own ? kSliceHz : kViewedHz;
            if (own) {
                pan.peek->showOwn(hz, QStringLiteral("lsb"));
            } else {
                pan.peek->showFor(hz, QStringLiteral("lsb"));
            }
            pan.peek->refresh(placesCard(Kind::Unknown, 0, hz), std::nullopt, false);
            const QRect geometry = pan.peek->geometry();
            const QList<QRect> buttons{pan.tune()->geometry(), pan.messages()->geometry(), pan.more()->geometry(),
                                       pan.close()->geometry()};
            for (const Kind kind : {Kind::Unknown, Kind::Talking, Kind::LastTalker, Kind::Unknown}) {
                for (const int reports : {1, 3, 2, 0}) {
                    RoundtableCardModel card = placesCard(kind, reports, hz);
                    card.clockMs += reports * 1000;
                    pan.peek->refresh(card, reports % 2 == 0 ? std::optional<double>() : std::optional<double>(-70.0), false);
                    const QString what = QStringLiteral("own %1 kind %2 reports %3").arg(own).arg(static_cast<int>(kind)).arg(reports);
                    QVERIFY2(pan.peek->geometry() == geometry, qPrintable(what));
                    const QList<QRect> now{pan.tune()->geometry(), pan.messages()->geometry(), pan.more()->geometry(),
                                           pan.close()->geometry()};
                    QVERIFY2(now == buttons, qPrintable(what));
                }
            }
            // A station joining is a real change: a row more.
            RoundtableCardModel joined = placesCard(Kind::Unknown, 0, hz);
            joined.onFrequency.append(RoundtableCardPerson{QStringLiteral("AA4QQ"), false, false, 0, QStringLiteral("r/b")});
            RoundtableCardRow row = rowOf(QStringLiteral("AA4QQ"), -80.0);
            row.reported = false;
            joined.rows.append(row);
            pan.peek->refresh(joined, std::nullopt, false);
            QCOMPARE(pan.peek->geometry().topLeft(), geometry.topLeft());
            QVERIFY(pan.peek->height() > geometry.height());
        }
    }

    // D22: your own frequency drops the Viewing line and Your pan; Tune stays, greyed, with why.
    void yourOwnFrequencyHasNoViewingLineOrYourPan()
    {
        Pan pan;
        pan.peek->setSlice(kSliceHz, QStringLiteral("lsb"), QStringLiteral("A"));
        QSignalSpy closed(pan.peek, &RoundtableFrequencyPeek::closed);
        pan.peek->showOwn(kSliceHz, QStringLiteral("lsb"));
        RoundtableCardModel card = talker();
        card.hz = kSliceHz;
        pan.peek->refresh(card, -71.0, false);
        QVERIFY(pan.peek->showsOwn());
        QVERIFY(pan.peek->viewForTest().mine);
        QVERIFY(roundtableViewSubText(pan.peek->viewForTest()).isEmpty());
        QCOMPARE(roundtableViewLayout(pan.peek->viewForTest(), 300, false, pan.peek).viewingTop, -1);
        QVERIFY(pan.back()->isHidden());
        for (const RoundtableCardRow& row : roundtableViewRows(pan.peek->viewForTest())) {
            QVERIFY(row.label != QStringLiteral("Your pan"));
        }
        QVERIFY(pan.tune()->isVisible());
        QVERIFY(!pan.tune()->isEnabled());
        QCOMPARE(pan.tune()->text(), QStringLiteral("Tune slice A here"));
        QCOMPARE(pan.tune()->toolTip(), QStringLiteral("Slice A is already here"));
        // The slice's own name, and the reason holds while keyed.
        pan.peek->setSlice(kSliceHz, QStringLiteral("lsb"), QStringLiteral("C"));
        pan.peek->refresh(card, std::nullopt, true);
        QCOMPARE(pan.tune()->toolTip(), QStringLiteral("Slice C is already here"));
        // No slice: greyed, the plain words, no slice to name.
        pan.peek->setSlice(0, QString(), QString());
        pan.peek->refresh(card, std::nullopt, false);
        QVERIFY(!pan.tune()->isEnabled());
        QCOMPARE(pan.tune()->text(), QStringLiteral("Tune slice here"));
        QVERIFY(pan.tune()->toolTip().isEmpty());

        // Your own frequency keeps its last talker's name; another says nobody is talking.
        RoundtableViewModel view;
        view.card.kind = Kind::LastTalker;
        view.card.keyed = {QStringLiteral("W1AW")};
        QCOMPARE(roundtableViewHeadText(view), QStringLiteral("Nobody talking"));
        view.mine = true;
        QCOMPARE(roundtableViewHeadText(view), QStringLiteral("W1AW"));

        // Another frequency swaps in place: no close, and the Viewing line is back.
        pan.peek->setSlice(kSliceHz, QStringLiteral("lsb"), QStringLiteral("A"));
        pan.peek->showFor(kSliceHz + 1400, QStringLiteral("lsb"));
        QVERIFY(pan.peek->isOpen());
        QVERIFY(!pan.peek->showsOwn());
        QVERIFY(!pan.back()->isHidden());
        QCOMPARE(closed.size(), 0);
    }

    void yourPansComingAndGoingDoesNotResizeYourOwnFrequency()
    {
        Pan pan;
        pan.peek->showOwn(kSliceHz, QStringLiteral("lsb"));
        RoundtableCardModel card = talker();
        card.hz = kSliceHz;
        pan.peek->refresh(card, std::nullopt, false);
        const int fits = pan.peek->fitsForTest();
        pan.peek->refresh(card, -71.0, false);
        pan.peek->refresh(card, std::nullopt, false);
        QCOMPARE(pan.peek->fitsForTest(), fits);
    }

    void tuneSaysWhyItIsGreyedWhileKeyed()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, true);
        QVERIFY(!pan.tune()->isEnabled());
        QCOMPARE(pan.tune()->toolTip(), QStringLiteral("Not while you transmit"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QVERIFY(pan.tune()->isEnabled());
        QVERIFY(pan.tune()->toolTip().isEmpty());
        // On your slice's own frequency by another route, the same reason as your own.
        pan.peek->setSlice(kViewedHz, QStringLiteral("lsb"), QStringLiteral("A"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QCOMPARE(pan.tune()->toolTip(), QStringLiteral("Slice A is already here"));
    }

    void backAsksAndTunesNothing()
    {
        Pan pan;
        pan.widget.setUpdatesEnabled(true);
        pan.peek->showFor(kSliceHz + 1400, QStringLiteral("lsb"));
        RoundtableCardModel card = talker();
        card.hz = kSliceHz + 1400;
        pan.peek->refresh(card, -71.0, false);
        QCOMPARE(roundtableViewSubText(pan.peek->viewForTest()), QStringLiteral("Viewing · +1.4 kHz"));
        QVERIFY(pan.back()->isVisible());
        QVERIFY(pan.back()->isEnabled());
        QCOMPARE(pan.back()->focusPolicy(), Qt::NoFocus);
        // Beside the words, under the head, all of it inside the view.
        QVERIFY(pan.peek->rect().contains(pan.back()->geometry()));
        QVERIFY(pan.back()->geometry().top() >= pan.more()->geometry().bottom());
        QVERIFY(pan.back()->width() >= pan.back()->fontMetrics().horizontalAdvance(pan.back()->text()));

        QSignalSpy back(pan.peek, &RoundtableFrequencyPeek::backRequested);
        QSignalSpy tune(pan.peek, &RoundtableFrequencyPeek::tuneRequested);
        QSignalSpy clicked(&pan.widget, &SpectrumWidget::frequencyClicked);
        QTest::mouseClick(pan.back(), Qt::LeftButton);
        QCOMPARE(back.size(), 1);
        QCOMPARE(tune.size(), 0);
        QCOMPARE(clicked.size(), 0);
        QVERIFY(pan.peek->isOpen());

        // Nowhere to go without a slice: greyed, not hidden.
        pan.peek->setSlice(0, QString(), QString());
        QVERIFY(pan.back()->isVisible());
        QVERIFY(!pan.back()->isEnabled());
    }

    void moreAsksForItsMenuUnderTheButton()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QCOMPARE(pan.more()->focusPolicy(), Qt::NoFocus);
        QCOMPARE(pan.more()->geometry().size(), QSize(24, 24));
        QCOMPARE(pan.close()->geometry().size(), QSize(24, 24));
        QVERIFY(pan.more()->geometry().right() < pan.close()->geometry().left());
        QSignalSpy more(pan.peek, &RoundtableFrequencyPeek::moreRequested);
        pan.more()->click();
        QCOMPARE(more.size(), 1);
        QCOMPARE(more.first().first().toPoint(), pan.more()->mapToGlobal(QPoint(0, 24)));
        QVERIFY(pan.peek->isOpen());
    }

    // Strip design 5 (V4): under the strip, 4 px down, lined up with the line.
    void itHangsUnderTheStripLinedUpWithTheLine()
    {
        Pan pan;
        const QRect below(0, 330, 1100, 400);
        const QRect above(0, 0, 1200, 300);
        QSignalSpy closed(pan.peek, &RoundtableFrequencyPeek::closed);
        pan.peek->setInspectorSpot(below, above, 608);
        QVERIFY(pan.peek->inspectorRect().isNull());
        pan.peek->showOwn(kSliceHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QRect rect = pan.peek->inspectorRect();
        QCOMPARE(rect, pan.peek->geometry());
        QCOMPARE(rect.width(), 300);
        QCOMPARE(rect.left(), 608);
        QCOMPARE(rect.top(), below.top() + 4);
        QVERIFY(below.contains(rect));
        QVERIFY(!pan.peek->upwardForTest());

        // The same spot again does nothing; the line on the other side moves it there.
        const int fits = pan.peek->fitsForTest();
        pan.peek->setInspectorSpot(below, above, 608);
        QCOMPARE(pan.peek->fitsForTest(), fits);
        pan.peek->setInspectorSpot(below, above, 292);
        rect = pan.peek->inspectorRect();
        QCOMPARE(rect.left(), 292);
        QCOMPARE(rect.top(), below.top() + 4);
        QCOMPARE(closed.size(), 0);

        // A taller card grows downward from the strip.
        const int height = rect.height();
        RoundtableCardModel card = talker();
        card.rows.append(rowOf(QStringLiteral("K4NEW"), -60.0));
        pan.peek->refresh(card, std::nullopt, false);
        QCOMPARE(pan.peek->geometry().top(), below.top() + 4);
        QVERIFY(pan.peek->height() > height);

        // Past the waterfall's right edge, the edge holds it.
        pan.peek->setInspectorSpot(below, above, 1000);
        QCOMPARE(pan.peek->geometry().right(), below.right());

        pan.peek->closePeek();
        QVERIFY(pan.peek->inspectorRect().isNull());
    }

    // Strip design 5 (V5): a waterfall with under 140 px of room and a taller
    // spectrum opens it upward, standing on the frequency scale.
    void aShortWaterfallOpensItUpward()
    {
        Pan pan;
        const QRect above(0, 0, 1200, 300);
        pan.peek->setInspectorSpot(QRect(0, 330, 1100, 100), above, 608);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(longTalker(), -71.0, false);
        QVERIFY(pan.peek->upwardForTest());
        const QRect rect = pan.peek->inspectorRect();
        QCOMPARE(rect.bottom(), above.bottom());
        QVERIFY(above.contains(rect));
        QCOMPARE(rect.left(), 608);
        // Less above than below: it stays below, cut.
        pan.peek->setInspectorSpot(QRect(0, 330, 1100, 130), QRect(0, 0, 1200, 100), 608);
        QVERIFY(!pan.peek->upwardForTest());
        QCOMPARE(pan.peek->geometry().topLeft(), QPoint(608, 334));
        QCOMPARE(pan.peek->height(), 122);
        QVERIFY(pan.peek->width() < 300);
        QVERIFY(pan.peek->bodyHeightForTest() > 0);
    }

    // D19: a short pan folds everyone not keyed before anything else gives way.
    void aShortPanFoldsTheUnkeyedToOneLineFirst()
    {
        Pan pan;
        RoundtableViewModel view;
        view.card = talker();
        const RoundtableViewLayout whole = roundtableViewLayout(view, 300, false, pan.peek);
        const RoundtableViewLayout folded = roundtableViewLayout(view, 300, true, pan.peek);
        // Two quiet stations become one line. The head does not move.
        QVERIFY(folded.total < whole.total);
        QCOMPARE(folded.head, whole.head);
        // Keyed names never fold.
        view.card = doubled();
        view.card.onFrequency.removeLast();
        QCOMPARE(roundtableViewLayout(view, 300, true, pan.peek).total, roundtableViewLayout(view, 300, false, pan.peek).total);

        // The waterfall under the strip, 500 px of room once 4 px are kept each end.
        const QRect below(4, 26, 1192, 508);
        pan.peek->setInspectorSpot(below, QRect(), 600);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QVERIFY(!pan.peek->foldedForTest());
        const int wants = pan.peek->height();
        QCOMPARE(pan.peek->maxScrollForTest(), 0);

        // One pixel short of the whole list folds, and the fold is enough: nothing scrolls.
        pan.peek->setInspectorSpot(QRect(4, 26, 1192, wants - 1 + 8), QRect(), 600);
        QVERIFY(pan.peek->foldedForTest());
        QCOMPARE(pan.peek->maxScrollForTest(), 0);
        QVERIFY(pan.peek->height() < wants);
        pan.peek->setInspectorSpot(below, QRect(), 600);
        QVERIFY(!pan.peek->foldedForTest());
    }

    // The fold draws its line where the measure said. Height and paint are one walk.
    void heightAndPaintAreOneWalk_data()
    {
        QTest::addColumn<bool>("fold");
        QTest::addColumn<bool>("mine");
        QTest::addColumn<bool>("frozen");
        QTest::newRow("whole") << false << false << false;
        QTest::newRow("fold") << true << false << false;
        QTest::newRow("mine fold") << true << true << false;
        QTest::newRow("frozen fold") << true << false << true;
    }

    void heightAndPaintAreOneWalk()
    {
        QFETCH(bool, fold);
        QFETCH(bool, mine);
        QFETCH(bool, frozen);
        RoundtableViewModel view;
        view.card = longTalker();
        view.mine = mine;
        view.panDbm = -70.0;
        if (frozen) {
            view.card.frozen = true;
            view.card.note = QStringLiteral("Reconnecting");
        }
        QImage image(300, 700, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::black);
        const RoundtableViewLayout measured = roundtableViewLayout(view, 300, fold, &image);
        QPainter painter(&image);
        const RoundtableViewLayout painted = paintRoundtableView(painter, view, image.rect(), fold, 7, 60);
        QCOMPARE(painted.head, measured.head);
        QCOMPARE(painted.total, measured.total);
        QCOMPARE(painted.viewingTop, measured.viewingTop);
    }

    // D19, D35: what still does not fit scrolls by the wheel, and only the body moves.
    void whatStillDoesNotFitScrolls()
    {
        Pan pan;
        pan.widget.setUpdatesEnabled(true);
        // 200 px of room under the strip.
        const QRect spot(4, 30, 1192, 200);
        pan.peek->setInspectorSpot(spot.adjusted(0, -4, 0, 4), QRect(), 600);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(longTalker(), -71.0, false);
        QVERIFY(pan.peek->foldedForTest());
        QCOMPARE(pan.peek->geometry().height(), spot.height());
        QCOMPARE(pan.peek->geometry().top(), spot.top());
        QVERIFY(pan.peek->maxScrollForTest() > 0);
        QVERIFY(pan.peek->bodyHeightForTest() > 0);
        QCOMPARE(pan.peek->scrollForTest(), 0);

        const QRect tune = pan.tune()->geometry();
        const QRect messages = pan.messages()->geometry();
        const QRect close = pan.close()->geometry();
        const QRect back = pan.back()->geometry();
        const QRect geometry = pan.peek->geometry();
        QCOMPARE(tune.bottom() + 1 + 8, geometry.height());
        const int fits = pan.peek->fitsForTest();

        WheelCounter onBand;
        pan.widget.installEventFilter(&onBand);
        QSignalSpy clicked(&pan.widget, &SpectrumWidget::frequencyClicked);

        QVERIFY(wheelNotch(pan.peek, -120));
        QCOMPARE(pan.peek->scrollForTest(), 40);
        // Over a button, and at both ends, it still stops here.
        QVERIFY(wheelNotch(pan.tune(), -120));
        QCOMPARE(pan.peek->scrollForTest(), 80);
        for (int i = 0; i < 40; ++i) { QVERIFY(wheelNotch(pan.peek, -120)); }
        QCOMPARE(pan.peek->scrollForTest(), pan.peek->maxScrollForTest());
        for (int i = 0; i < 40; ++i) { QVERIFY(wheelNotch(pan.peek, 120)); }
        QCOMPARE(pan.peek->scrollForTest(), 0);
        // A wheel with no vertical part, too.
        QVERIFY(wheelNotch(pan.peek, 0));

        QCOMPARE(onBand.count, 0);
        QCOMPARE(clicked.size(), 0);
        QCOMPARE(pan.tune()->geometry(), tune);
        QCOMPARE(pan.messages()->geometry(), messages);
        QCOMPARE(pan.close()->geometry(), close);
        QCOMPARE(pan.back()->geometry(), back);
        QCOMPARE(pan.peek->geometry(), geometry);
        QCOMPARE(pan.peek->fitsForTest(), fits);
        QVERIFY(pan.peek->isOpen());

        // The place holds through a refresh, and a shorter list pulls it back.
        wheelNotch(pan.peek, -120);
        pan.peek->refresh(longTalker(), -72.0, false);
        QCOMPARE(pan.peek->scrollForTest(), 40);
        for (int i = 0; i < 40; ++i) { wheelNotch(pan.peek, -120); }
        RoundtableCardModel shorter = longTalker();
        shorter.rows.removeLast();
        pan.peek->refresh(shorter, -72.0, false);
        QCOMPARE(pan.peek->scrollForTest(), pan.peek->maxScrollForTest());
        // Another frequency starts at the top.
        pan.peek->showFor(kViewedHz + 1000, QStringLiteral("lsb"));
        QCOMPARE(pan.peek->scrollForTest(), 0);
    }

    // The two ends of short room: 120 px under the strip, with nothing taller above,
    // still holds the head and the buttons.
    void aVeryShortPanKeepsTheButtons()
    {
        Pan pan;
        const QRect spot(4, 30, 1192, 120);
        pan.peek->setScale(2.0);
        pan.peek->setInspectorSpot(spot.adjusted(0, -4, 0, 4), QRect(4, 0, 1192, 20), 600);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(longTalker(), -71.0, false);
        QCOMPARE(pan.peek->height(), 120);
        QVERIFY(pan.peek->bodyHeightForTest() >= 35);
        QVERIFY(pan.back()->geometry().bottom() < pan.messages()->geometry().top());
        QVERIFY(pan.peek->maxScrollForTest() > 0);
        QVERIFY(pan.peek->rect().contains(pan.tune()->geometry()));
        QVERIFY(pan.peek->rect().contains(pan.messages()->geometry()));
        QVERIFY(pan.back()->geometry().bottom() < pan.tune()->geometry().top());
    }

    // D19 with no spot given yet: on a short pan the view folds and scrolls, inside the pan.
    void withNoSpotAShortPanFoldsAndScrollsInsideIt()
    {
        Pan pan(240);
        RoundtableCardModel card = longTalker();
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(card, std::nullopt, false);
        QVERIFY(pan.peek->height() <= 240 - 8);
        QVERIFY(pan.peek->foldedForTest());
        QVERIFY(pan.peek->maxScrollForTest() > 0);
        QVERIFY(pan.widget.rect().contains(pan.peek->geometry()));
        QVERIFY(pan.widget.rect().contains(pan.peek->mapToParent(pan.tune()->geometry().bottomRight())));
    }

    void aCutFadesWhileMoreLiesBelowAndNotAtTheEnd()
    {
        RoundtableViewModel view;
        view.card = longTalker();
        QImage image(300, 700, QImage::Format_ARGB32_Premultiplied);
        const RoundtableViewLayout layout = roundtableViewLayout(view, 300, false, &image);
        int body = 120;
        const auto draw = [&](int scrollY, int bodyHeight) {
            QImage out(300, 700, QImage::Format_ARGB32_Premultiplied);
            out.fill(Qt::black);
            QPainter painter(&out);
            paintRoundtableView(painter, view, out.rect(), false, scrollY, bodyHeight);
            return out;
        };
        // The same words at the same place, with and without the fade over them.
        // Font metrics differ across platforms. Put the cut through text,
        // not the blank leading between lines. Pick it on the unfaded image.
        const QImage reference = draw(0, -1);
        int whole = 0;
        for (int h = 100; h <= 140 && h < layout.body(); ++h) {
            const int total = brightness(reference, QRect(1, layout.head + h - 8, 298, 8));
            if (total > whole) { whole = total; body = h; }
        }
        const QRect band(1, layout.head + body - 8, 298, 8);
        const int faded = brightness(draw(0, body), band);
        QVERIFY2(faded < whole, qPrintable(QStringLiteral("%1 against %2").arg(faded).arg(whole)));
        // At the end nothing lies below: the last pixels are the words, undimmed.
        const int end = layout.body() - body;
        const QRect endBand(1, layout.head + body - 8, 298, 8);
        const QImage atEnd = draw(end, body);
        QVERIFY(brightness(atEnd, endBand) > 0);
        QImage shifted = draw(0, -1);
        const QRect sameWords(1, layout.head + layout.body() - 8, 298, 8);
        QCOMPARE(brightness(atEnd, endBand), brightness(shifted, sameWords));
    }

    // Escape is the view's only while its own window has the keyboard. A dialog
    // of that window keeps it, however QWindow::isActive answers for the window.
    void escapeWaitsForItsOwnWindowToBeActive()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QDialog dialog(&pan.widget);
        dialog.show();
        QTRY_VERIFY(QApplication::activeWindow() == &dialog);
        QVERIFY(pan.widget.windowHandle()->isActive());

        QTest::keyClick(&pan.widget, Qt::Key_Escape);
        QVERIFY(pan.peek->isOpen());

        pan.widget.activateWindow();
        QTRY_VERIFY(QApplication::activeWindow() == &pan.widget);
        QTest::keyClick(&pan.widget, Qt::Key_Escape);
        QVERIFY(!pan.peek->isOpen());
    }

    void escapeAndTheCloseBoxCloseOnce()
    {
        Pan pan;
        pan.widget.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&pan.widget));
        QSignalSpy closed(pan.peek, &RoundtableFrequencyPeek::closed);

        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QTest::keyClick(&pan.widget, Qt::Key_Escape);
        QVERIFY(!pan.peek->isOpen());
        QVERIFY(!pan.peek->isVisible());
        QCOMPARE(closed.size(), 1);
        // Closed, Escape is the window's again and nothing more is said.
        QTest::keyClick(&pan.widget, Qt::Key_Escape);
        pan.peek->closePeek();
        QCOMPARE(closed.size(), 1);

        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.close()->click();
        QVERIFY(!pan.peek->isOpen());
        QCOMPARE(closed.size(), 2);

        // A refresh that arrives after a close does not reopen it.
        pan.peek->refresh(talker(), std::nullopt, false);
        QVERIFY(!pan.peek->isOpen());
        QVERIFY(!pan.peek->isVisible());
    }

    void aClickInsideNeverReachesTheBand()
    {
        Pan pan;
        pan.widget.setUpdatesEnabled(true);
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        pan.peek->refresh(talker(), std::nullopt, false);
        QSignalSpy tuned(&pan.widget, &SpectrumWidget::frequencyClicked);
        QTest::mouseClick(pan.peek, Qt::LeftButton, Qt::NoModifier, QPoint(20, 50));
        QCOMPARE(tuned.size(), 0);
        QVERIFY(pan.peek->isOpen());
    }

    // D37: a fold's list, its rows only ask, and the close box is all it keeps.
    void aFoldListsItsFrequenciesAndARowOnlyAsks()
    {
        Pan pan;
        pan.widget.setUpdatesEnabled(true);
        QVector<RoundtableFoldRow> rows;
        for (int i = 0; i < 3; ++i) {
            RoundtableFoldRow row;
            row.roomId = QStringLiteral("frequency:lsb-%1").arg(7185000 + i * 50);
            row.hz = 7185000 + i * 50;
            row.state = static_cast<int>(RoundtableGlyph::Quiet);
            row.who = QStringLiteral("W%1ABC").arg(i);
            rows.append(row);
        }
        QSignalSpy asked(pan.peek, &RoundtableFrequencyPeek::foldRowClicked);
        QSignalSpy closed(pan.peek, &RoundtableFrequencyPeek::closed);
        QSignalSpy tuned(&pan.widget, &SpectrumWidget::frequencyClicked);
        pan.peek->showFold(rows);
        QVERIFY(pan.peek->showsFold());
        QVERIFY(!pan.peek->showsOwn());
        QVERIFY(!pan.tune()->isVisibleTo(pan.peek));
        QVERIFY(!pan.messages()->isVisibleTo(pan.peek));
        QVERIFY(!pan.more()->isVisibleTo(pan.peek));
        QVERIFY(!pan.back()->isVisibleTo(pan.peek));
        QVERIFY(pan.close()->isVisibleTo(pan.peek));
        QCOMPARE(pan.peek->height(), roundtableFoldListHeight(3));

        const int rowStep = 30;  // .ins-fr and the list's gap
        QTest::mouseClick(pan.peek, Qt::LeftButton, Qt::NoModifier, QPoint(40, roundtableFoldListBodyTop() + rowStep + 14));
        QCOMPARE(asked.size(), 1);
        QCOMPARE(asked.first().first().toString(), rows.at(1).roomId);
        // The gap between rows and the head ask nothing.
        QTest::mouseClick(pan.peek, Qt::LeftButton, Qt::NoModifier, QPoint(40, roundtableFoldListBodyTop() + 29));
        QTest::mouseClick(pan.peek, Qt::LeftButton, Qt::NoModifier, QPoint(40, 5));
        QCOMPARE(asked.size(), 1);
        QCOMPARE(tuned.size(), 0);
        QCOMPARE(closed.size(), 0);

        // Fewer rows in place; then back to a frequency, and every button returns.
        rows.removeLast();
        pan.peek->setFoldRows(rows);
        QCOMPARE(pan.peek->foldRowsForTest().size(), qsizetype(2));
        QCOMPARE(pan.peek->height(), roundtableFoldListHeight(2));
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        QVERIFY(!pan.peek->showsFold());
        QCOMPARE(closed.size(), 0);
        QVERIFY(pan.tune()->isVisibleTo(pan.peek));
        QVERIFY(pan.more()->isVisibleTo(pan.peek));
        QVERIFY(pan.back()->isVisibleTo(pan.peek));
        pan.close()->click();
        QCOMPARE(closed.size(), 1);
    }

    void aLongFoldScrollsAndKeepsItsHead()
    {
        Pan pan;
        QVector<RoundtableFoldRow> rows;
        for (int i = 0; i < 30; ++i) {
            RoundtableFoldRow row;
            row.roomId = QStringLiteral("frequency:lsb-%1").arg(7185000 + i * 50);
            row.hz = 7185000 + i * 50;
            rows.append(row);
        }
        pan.peek->setInspectorSpot(QRect(4, -2, 1000, 248), QRect(), 300);
        pan.peek->showFold(rows);
        QCOMPARE(pan.peek->height(), 240);
        QVERIFY(pan.peek->maxScrollForTest() > 0);
        QWheelEvent wheel(QPointF(40, 100), pan.peek->mapToGlobal(QPointF(40, 100)), QPoint(), QPoint(0, -120),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(pan.peek, &wheel);
        QCOMPARE(pan.peek->scrollForTest(), 40);
        QCOMPARE(roundtableFoldListRowAt(QPoint(40, 5), pan.peek->rect(), 30, pan.peek->scrollForTest()), -1);
    }

    void thePanLevelIsThePeakInTheSidebandWindow()
    {
        Pan pan;
        QVector<float> pixels(kPixels, -120.0f);
        // Hz = 7104000 + i * 1000. A signal below the viewed frequency and one above.
        const auto pixelOf = [](quint64 hz) { return static_cast<int>((hz - 7104000) / 1000); };
        const quint64 viewed = 7188000;
        pixels[pixelOf(viewed - 2000)] = -70.0f;
        pixels[pixelOf(viewed + 2000)] = -60.0f;

        // Before the first frame.
        QVERIFY(!pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).has_value());
        pan.widget.setRenderedPixelsForTest(pixels);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).value_or(0.0), -70.0);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("digl")).value_or(0.0), -70.0);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("fdvl")).value_or(0.0), -70.0);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("usb")).value_or(0.0), -60.0);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("digu")).value_or(0.0), -60.0);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("fdvu")).value_or(0.0), -60.0);
        // Past the 2.7 kHz edge the signal is out of the window.
        QCOMPARE(pan.widget.roundtablePanLevel(viewed + 2000 + 4000, QStringLiteral("lsb")).value_or(0.0), -120.0);
        // No sideband: 2.7 kHz centered, so neither signal 2 kHz off is in it.
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("am")).value_or(0.0), -120.0);

        // Off the pan.
        QVERIFY(!pan.widget.roundtablePanLevel(7000000, QStringLiteral("lsb")).has_value());
        QVERIFY(!pan.widget.roundtablePanLevel(7400000, QStringLiteral("usb")).has_value());

        // Calibrated as the trace draws it.
        pan.widget.setDbmCalOffset(3.0f);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).value_or(0.0), -67.0);
        pan.widget.setDbmCalOffset(0.0f);

        // The trace's whole calibration: the station's term as well, as attenuation sets it.
        pan.widget.setStationCalOffsetDb(20.0f);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).value_or(0.0), -50.0);
        pan.widget.setDbmCalOffset(3.0f);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).value_or(0.0), -47.0);
        pan.widget.setDbmCalOffset(0.0f);
        pan.widget.setStationCalOffsetDb(0.0f);

        // Blank while transmitting.
        pan.widget.setMoxOverlay(true);
        QVERIFY(!pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).has_value());
        pan.widget.setMoxOverlay(false);
        pan.widget.setTxActiveForTest(true);
        QVERIFY(!pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).has_value());
        pan.widget.setTxActiveForTest(false);
        // Transmit drops the receive trace; the next frame brings a level back.
        pan.widget.setRenderedPixelsForTest(pixels);
        QVERIFY(pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).has_value());
    }

    void thePanLevelMatchesTheTraceWithNormalizeOn()
    {
        Pan pan;
        QVector<float> pixels(kPixels, -120.0f);
        const quint64 viewed = 7188000;
        pixels[static_cast<int>((viewed - 2000 - 7104000) / 1000)] = -70.0f;
        pan.widget.setRenderedPixelsForTest(pixels);
        pan.widget.setSpectrumDetector(SpectrumDetector::Average);
        pan.widget.setDispNormalize(true);
        const double shift = static_cast<double>(pan.widget.fftTraceShiftDbForTest());
        QVERIFY(std::abs(shift) > 1.0);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).value_or(0.0), -70.0 + shift);
    }

    // A remote pan's frames carry the Core's calibration already, so the trace
    // adds no operator offset and neither does the level beside it (I1).
    void aRemotePansLevelAddsNoOperatorOffset()
    {
        Pan pan;
        pan.widget.setSpectrumDetector(SpectrumDetector::Average);
        const quint64 viewed = 7188000;
        QVector<float> pixels(kPixels, -120.0f);
        pixels[static_cast<int>((viewed - 2000 - 7104000) / 1000)] = -70.0f;
        pan.widget.setDbmCalOffset(3.0f);
        pan.widget.setStationCalOffsetDb(20.0f);
        pan.widget.setRenderedPixelsForTest(pixels);
        // Local, every term counts: this is what the remote branch must not do.
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).value_or(0.0), -47.0);
        pan.widget.setRemoteSpectrumContext(SpectrumEndpointContext{}, kPanCenterHz, kPanSpanHz, 4096);
        pan.widget.setRenderedPixelsForTest(pixels);
        QCOMPARE(static_cast<double>(pan.widget.fftTraceShiftDbForTest()), 0.0);
        QCOMPARE(pan.widget.roundtablePanLevel(viewed, QStringLiteral("lsb")).value_or(0.0), -70.0);
    }

    // D22: Tune greys when it would do nothing, and with no slice to move.
    void tuneGreysWhenItWouldWriteNothing()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("usb"));
        const auto tuneEnabled = [&pan](quint64 viewedHz, const char* viewedFamily, quint64 sliceHz, const char* sliceFamily) {
            pan.peek->showFor(viewedHz, QString::fromLatin1(viewedFamily));
            pan.peek->setSlice(sliceHz, QString::fromLatin1(sliceFamily), QStringLiteral("A"));
            RoundtableCardModel card = talker();
            card.hz = viewedHz;
            pan.peek->refresh(card, std::nullopt, false);
            return pan.tune()->isEnabled();
        };
        QVERIFY(!tuneEnabled(7188000, "usb", 7188000, "usb"));
        QVERIFY(tuneEnabled(7188000, "usb", 7188000, "lsb"));   // writes the mode
        QVERIFY(tuneEnabled(7188000, "usb", 7190000, "usb"));   // moves
        // A FreeDV view writes no mode: from another family on this frequency, nothing to do.
        QVERIFY(!tuneEnabled(7188000, "fdvu", 7188000, "usb"));
        QVERIFY(!tuneEnabled(7188000, "fdvl", 7188000, "lsb"));
        QVERIFY(!tuneEnabled(7188000, "fdvl", 7188000, "fdvl"));
        QVERIFY(tuneEnabled(7188000, "fdvu", 7190000, "usb"));

        // No slice this window controls: Tune is in view, greyed, and says no letter.
        pan.peek->showFor(7188000, QStringLiteral("usb"));
        pan.peek->setSlice(0, QString(), QString());
        pan.peek->refresh(talker(), std::nullopt, false);
        QVERIFY(pan.tune()->isVisible());
        QVERIFY(!pan.tune()->isEnabled());
        QCOMPARE(pan.tune()->text(), QStringLiteral("Tune slice here"));
        QCOMPARE(roundtableViewSubText(pan.peek->viewForTest()), QStringLiteral("Viewing"));
    }

    // D7: a dropped link has no live clock, even a stopped one.
    void aFrozenViewHasNoClock()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        const auto drawn = [&pan](qint64 clockMs, bool frozen) {
            RoundtableCardModel card = talker();
            card.clockMs = clockMs;
            card.frozen = frozen;
            if (frozen) { card.note = QStringLiteral("Reconnecting"); }
            pan.peek->refresh(card, std::nullopt, false);
            return pan.peek->grab().toImage();
        };
        QVERIFY(drawn(83000, false) != drawn(3599000, false));
        QCOMPARE(drawn(83000, true), drawn(3599000, true));
    }

    // D14: a value-only refresh redraws and does not work out the size again.
    void aValueOnlyRefreshDoesNotResizeTheView()
    {
        Pan pan;
        pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
        RoundtableCardModel card = talker();
        pan.peek->refresh(card, -70.0, false);
        const int fits = pan.peek->fitsForTest();
        const QRect geometry = pan.peek->geometry();
        card.clockMs += 1000;
        card.rows[0].dbm -= 5.0;
        card.rows[0].ageMs += 1000;
        pan.peek->refresh(card, -71.0, false);
        QCOMPARE(pan.peek->fitsForTest(), fits);
        QCOMPARE(pan.peek->viewForTest().card.rows.first().dbm, card.rows[0].dbm);
        QCOMPARE(pan.peek->viewForTest().panDbm.value_or(0.0), -71.0);
        QCOMPARE(pan.peek->geometry(), geometry);
        // Your pan's row going away is structure, and so is a new reading.
        pan.peek->refresh(card, std::nullopt, false);
        QCOMPARE(pan.peek->fitsForTest(), fits + 1);
        card.rows.append(rowOf(QStringLiteral("K4NEW"), -60.0));
        pan.peek->refresh(card, std::nullopt, false);
        QCOMPARE(pan.peek->fitsForTest(), fits + 2);
    }

    void capturesForTheBoard_data()
    {
        QTest::addColumn<QString>("scene");
        QTest::newRow("double") << QStringLiteral("double");
        QTest::newRow("talker") << QStringLiteral("talker");
        QTest::newRow("your-pan-blank") << QStringLiteral("your-pan-blank");
        QTest::newRow("reconnecting") << QStringLiteral("reconnecting");
        QTest::newRow("quiet") << QStringLiteral("quiet");
        QTest::newRow("freedv-same-frequency") << QStringLiteral("freedv-same-frequency");
        QTest::newRow("own") << QStringLiteral("own");
        QTest::newRow("viewing") << QStringLiteral("viewing");
        QTest::newRow("viewing-double") << QStringLiteral("viewing-double");
        QTest::newRow("short-fold") << QStringLiteral("short-fold");
        QTest::newRow("short-scroll") << QStringLiteral("short-scroll");
        QTest::newRow("short-120") << QStringLiteral("short-120");
        QTest::newRow("no-slice") << QStringLiteral("no-slice");
        QTest::newRow("flag-flipped") << QStringLiteral("flag-flipped");
        QTest::newRow("taller-before") << QStringLiteral("taller-before");
        QTest::newRow("taller-after") << QStringLiteral("taller-after");
    }

    void capturesForTheBoard()
    {
        const QString directory = qEnvironmentVariable("NEREUS_ROUNDTABLE_PEEK_CAPTURES");
        if (directory.isEmpty()) { return; }
        QFETCH(QString, scene);
        AppSettings::instance().setValue(QStringLiteral("Roundtable/SignalFormat"), QStringLiteral("Both"));
        Pan pan;
        pan.widget.setUpdatesEnabled(true);
        RoundtableCardModel card = talker();
        std::optional<double> level = -73.0;
        if (scene == QLatin1String("double")) { card = doubled(); }
        if (scene == QLatin1String("your-pan-blank")) { level.reset(); }
        if (scene == QLatin1String("reconnecting")) {
            card.frozen = true;
            card.note = QStringLiteral("Reconnecting");
            for (RoundtableCardRow& row : card.rows) { row.hasPeak = false; }
        }
        if (scene == QLatin1String("quiet")) {
            card.kind = Kind::LastTalker;
            card.endedAgoMs = 180000;
            card.clockMs = 0;
            for (RoundtableCardRow& row : card.rows) { row.hasPeak = false; }
            for (RoundtableCardPerson& person : card.onFrequency) { person.keyed = false; }
        }
        pan.peek->setPathPreferences(true, true);
        const bool freedv = scene == QLatin1String("freedv-same-frequency");
        if (freedv) { pan.peek->setSlice(kViewedHz, QStringLiteral("usb"), QStringLiteral("A")); }

        // The new scenes stand on the board's foot line beside a flag, on the pan.
        const bool flipped = scene == QLatin1String("flag-flipped");
        const bool own = scene == QLatin1String("own") || flipped;
        const bool fold = scene == QLatin1String("short-fold");
        const bool scroll = scene == QLatin1String("short-scroll");
        const bool tiny = scene == QLatin1String("short-120");
        const bool onFoot = own || fold || scroll || tiny || scene == QLatin1String("viewing")
            || scene == QLatin1String("viewing-double") || scene == QLatin1String("no-slice");
        if (scene == QLatin1String("viewing-double")) { card = doubled(); }
        if (scroll || tiny) { card = longTalker(); }
        if (scene == QLatin1String("no-slice")) { pan.peek->setSlice(0, QString(), QString()); }
        const int dialX = flipped ? 800 : 570;
        const QRect flag = flipped ? QRect(dialX - 252, 30, 276, 162) : QRect(dialX - 24, 30, 276, 162);
        const int footTop = fold ? 133 : scroll ? 93 : tiny ? 183 : 32;
        const QRect spot(80, footTop, 1109 - 80, 303 - footTop);
        if (onFoot) {
            pan.peek->setInspectorSpot(spot, QRect(), flipped ? dialX - 8 - 300 : dialX + 8);
            if (own) {
                pan.peek->setSlice(kViewedHz, QStringLiteral("lsb"), QStringLiteral("A"));
                pan.peek->showOwn(kViewedHz, QStringLiteral("lsb"));
            } else {
                pan.peek->showFor(kViewedHz, QStringLiteral("lsb"));
            }
        } else {
            pan.peek->showFor(kViewedHz, freedv ? QStringLiteral("fdvu") : QStringLiteral("lsb"));
        }
        if (scene.startsWith(QLatin1String("taller"))) {
            pan.peek->setInspectorSpot(QRect(0, 390, 1100, 250), QRect(0, 0, 1200, 380), 100);
            card = longTalker();
        }
        pan.peek->refresh(card, level, false);
        if (scene == QLatin1String("taller-after")) { pull(pan.peek->topEdgeForTest(), -5000); }
        if (fold) {
            // Exactly the room the folded list needs, and one row less than the whole.
            const RoundtableViewLayout folded = roundtableViewLayout(pan.peek->viewForTest(), 300, true, pan.peek);
            pan.peek->setInspectorSpot(QRect(80, 303 - (folded.total + 45) - 4, 1109 - 80, folded.total + 45 + 8), QRect(),
                                       dialX + 8);
        }
        QImage image;
        if (onFoot) {
            image = QImage(1143, 340, QImage::Format_ARGB32_Premultiplied);
            image.fill(QColor(0x06, 0x07, 0x0a));
            QPainter painter(&image);
            painter.fillRect(flag, QColor(0x22, 0x26, 0x2e));
            painter.setPen(QColor(0x5e, 0x8d, 0xb8));
            painter.drawLine(dialX, 0, dialX, 339);
            painter.setPen(QColor(0x3d, 0x3d, 0x41));
            painter.drawLine(0, 303, 1142, 303);
            pan.peek->render(&painter, pan.peek->pos(), QRegion(), QWidget::DrawChildren);
        } else {
            image = QImage(pan.peek->size() + QSize(80, 80), QImage::Format_ARGB32_Premultiplied);
            image.fill(QColor(0x06, 0x07, 0x0a));
            QPainter painter(&image);
            pan.peek->render(&painter, QPoint(40, 40), QRegion(), QWidget::DrawChildren);
        }
        AppSettings::instance().remove(QStringLiteral("Roundtable/SignalFormat"));
        QDir().mkpath(directory);
        QVERIFY(image.save(QStringLiteral("%1/%2.png").arg(directory, scene)));
    }
};

QTEST_MAIN(TestRoundtableFrequencyPeek)
#include "tst_roundtable_frequency_peek.moc"
