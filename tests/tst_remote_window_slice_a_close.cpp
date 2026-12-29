// =================================================================
// tests/tst_remote_window_slice_a_close.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. Drives one real remote MainWindow
// against an in-process Core; no upstream logic is ported.
//
// VFO flag crash lane (2026-09-30). JJ's remote window crashed in
// SliceModel::lockedChanged after Slice A was closed from the X on its
// flag: Slice A's flag outlived its slice, its buttons still wrote the
// freed SliceModel, and a Slice A the Core made again was never bound to
// a flag, so it did not paint. Every step starts from the window's own
// controls or from the Core's side of the wire.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-09-30  J.J. Boyd / KG4VCF  VFO flag crash lane: close Slice A
//                                    from its flag, click what remains,
//                                    make Slice A again.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-01  J.J. Boyd / KG4VCF  VFO flag crash lane fix round: Slice A
//                                    made again from its own empty pan
//                                    while the other pan is active; its
//                                    flag sits on the pan its pan key
//                                    names. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-12-28  J.J. Boyd / KG4VCF  A pan whose slice on another band
//                                    closes goes to the slice that is
//                                    left. AI-assisted via Anthropic
//                                    Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QLoggingCategory>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTimer>

#include <cmath>
#include <memory>

#include "core/MoxController.h"
#include "core/SliceOwnership.h"
#include "core/TxAnalyzer.h"
#include "core/session/DeviceSessionRegistry.h"
#include "core/session/SliceAccessMirror.h"
#include "core/session/StationClient.h"
#include "fakes/RemoteWindowHarness.h"
#include "gui/MainWindow.h"
#include "gui/MoxDisplayController.h"
#include "gui/PanadapterApplet.h"
#include "gui/PanadapterStack.h"
#include "gui/SpectrumWidget.h"
#include "gui/applets/RxApplet.h"
#include "gui/containers/ContainerManager.h"
#include "gui/containers/ContainerWidget.h"
#include "gui/widgets/VfoWidget.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;
using NereusSDR::Test::RemoteWindowHarness;

namespace {

const QByteArray kSelf = QByteArrayLiteral("token:1");

void clickLeft(QWidget* widget)
{
    QTest::mouseClick(widget, Qt::LeftButton, Qt::NoModifier, widget->rect().center());
}

VfoWidget* flagFor(RemoteWindowHarness& h, int sliceId)
{
    for (VfoWidget* flag : h.window()->findChildren<VfoWidget*>()) {
        if (flag->sliceIndex() == sliceId) { return flag; }
    }
    return nullptr;
}

int flagsFor(RemoteWindowHarness& h, int sliceId)
{
    int count = 0;
    for (VfoWidget* flag : h.window()->findChildren<VfoWidget*>()) {
        if (flag->sliceIndex() == sliceId) { ++count; }
    }
    return count;
}

// Starts the window's own connection and waits until it shares slices and
// controls each slice the Core has.
bool connectSharing(RemoteWindowHarness& h)
{
    h.startStartupConnection();
    StationClient* client = h.client();
    if (!client || !QTest::qWaitFor([client] { return client->stationLinkReady(); }, 10000)) {
        return false;
    }
    if (!client->remoteSliceAccessAvailable()) { return false; }
    return QTest::qWaitFor([&h, client] {
        const QList<int> live = h.station().sliceOwnership()->liveSlices();
        for (int id : live) {
            const auto entry = client->sliceAccess()->entry(id);
            if (!entry || entry->controllerDeviceId != QString::fromLatin1(kSelf)) { return false; }
        }
        return !live.isEmpty();
    }, 10000);
}

QByteArray admitPhone(RemoteWindowHarness& h, QObject& session)
{
    DeviceSessionRegistry::Entry phone;
    phone.deviceId = QByteArrayLiteral("phone-device-id-for-slice-a-close1");
    phone.kind = DeviceSessionRegistry::Kind::Paired;
    phone.name = QStringLiteral("Living room iPhone");
    phone.shortName = QStringLiteral("iPhone");
    phone.deviceKind = QStringLiteral("phone");
    const bool admitted = h.server().deviceSessions()->admit(phone, &session).admission
        == DeviceSessionRegistry::Admission::Admitted;
    return admitted ? phone.deviceId : QByteArray();
}

// Clicks the flag's floating lock button twice (on, then off again), then
// every checkable button on the flag itself twice, so each flag control
// that writes its slice runs and the flag is left as it was. The TX badge
// is left alone: it asks the Core for transmit.
void clickFlagButtons(VfoWidget* flag)
{
    QPushButton* lock = flag->lockButtonForTest();
    QVERIFY(lock);
    clickLeft(lock);
    clickLeft(lock);
    for (QAbstractButton* button : flag->findChildren<QAbstractButton*>()) {
        if (!button->isCheckable() || !button->isEnabled()
            || button->objectName() == QStringLiteral("VfoTxBadge")) {
            continue;
        }
        button->click();
        button->click();
    }
}

PanadapterApplet* panApplet(RemoteWindowHarness& h, const QString& panId)
{
    for (PanadapterApplet* applet : h.window()->findChildren<PanadapterApplet*>()) {
        if (applet->panId() == panId) { return applet; }
    }
    return nullptr;
}

// Connects with two slices on a two-pan layout, has this window be the only
// one on Slice A (a phone took it and let go), and closes Slice A from the X
// on its flag. Returns with the Core and the window both without Slice A,
// and every flag left in the window clicked. `sliceAPan` is the pan Slice A
// was on.
void closeSliceAFromItsFlag(RemoteWindowHarness& h, QString& sliceAPan)
{
    QVERIFY(h.start());
    QVERIFY(connectSharing(h));
    RadioModel* remote = h.remoteModel();
    QVERIFY(remote);
    QTRY_VERIFY(remote->sliceById(0) && remote->sliceById(1));
    QTRY_VERIFY(flagFor(h, 0) && flagFor(h, 1));
    QTRY_VERIFY(!remote->sliceById(0)->panKey().isEmpty());
    sliceAPan = remote->sliceById(0)->panKey();

    // A phone takes Slice A, so this window listens to it; then the
    // phone lets go and only this window is left on it.
    QObject phoneSession;
    const QByteArray phone = admitPhone(h, phoneSession);
    QVERIFY(!phone.isEmpty());
    SliceOwnership* ownership = h.station().sliceOwnership();
    ownership->setOwner(0, phone);
    QTRY_VERIFY(flagFor(h, 0)->isListening());
    ownership->setOwner(0, QByteArray());
    ownership->leave(phone, 0);
    QVERIFY(ownership->listenersOf(0) == QList<QByteArray>({kSelf}));
    QVERIFY(ownership->isListening(kSelf, 0));
    QTRY_VERIFY(flagFor(h, 0)->isListening());

    const QPointer<SliceModel> oldSliceA(remote->sliceById(0));
    VfoWidget* oldFlagA = flagFor(h, 0);
    QPushButton* close = oldFlagA->closeButtonForTest();
    QVERIFY(close);
    QTRY_VERIFY(close->isVisible());
    clickLeft(close);
    QTRY_VERIFY2(h.sliceAccessCommands().contains(QStringLiteral("slice.stopListening:0")),
                 qPrintable(h.sliceAccessCommands().join(QLatin1Char(','))));
    QTRY_VERIFY(!ownership->isListening(kSelf, 0));
    QVERIFY2(ownership->mark(0).owner.isEmpty(), ownership->mark(0).owner.constData());

    // The Core closes it, and the window's slice is freed.
    QTRY_VERIFY(h.station().sliceById(0) == nullptr);
    QTRY_VERIFY(remote->sliceById(0) == nullptr);
    QTRY_VERIFY(oldSliceA.isNull());

    // Every flag still in the window: its lock and its other buttons
    // write only a live slice (the crash was a click here).
    for (VfoWidget* flag : h.window()->findChildren<VfoWidget*>()) {
        clickFlagButtons(flag);
    }
    QCoreApplication::processEvents();

    // No flag is left for the closed slice.
    QCOMPARE(flagsFor(h, 0), 0);
    QVERIFY(flagFor(h, 1));
    QCOMPARE(flagFor(h, 1)->sliceForTest(), remote->sliceById(1));
}

// The Core tunes the new Slice A: its flag and the pan its pan key names
// follow, and the flag's lock writes the new slice.
void newSliceAPaintsOnItsPan(RemoteWindowHarness& h)
{
    RadioModel* remote = h.remoteModel();
    QTRY_VERIFY(h.station().sliceById(0) != nullptr);
    QTRY_VERIFY(remote->sliceById(0) != nullptr);
    SliceModel* newSliceA = remote->sliceById(0);
    QTRY_VERIFY(flagFor(h, 0) != nullptr);
    QCOMPARE(flagsFor(h, 0), 1);
    VfoWidget* newFlagA = flagFor(h, 0);
    QCOMPARE(newFlagA->sliceForTest(), newSliceA);

    // The flag sits on the pan its slice's pan key names.
    QTRY_VERIFY(!newSliceA->panKey().isEmpty());
    SpectrumWidget* host = h.panSpectrum(newSliceA->panKey());
    QVERIFY(host);
    QTRY_VERIFY(flagFor(h, 0) && flagFor(h, 0)->parentWidget() == host);
    QCOMPARE(flagsFor(h, 0), 1);
    newFlagA = flagFor(h, 0);
    QCOMPARE(newFlagA->sliceForTest(), newSliceA);

    SliceModel* coreSliceA = h.station().sliceById(0);
    QVERIFY(coreSliceA);
    const double tuned = coreSliceA->frequency() + 1500.0;
    coreSliceA->setFrequency(tuned);
    QTRY_COMPARE(newSliceA->frequency(), tuned);
    QTRY_COMPARE(newFlagA->frequency(), tuned);
    QTRY_COMPARE(host->vfoFrequencyForTest(), tuned);
    coreSliceA->setFilter(-2900, -150);
    QTRY_COMPARE(newSliceA->filterLow(), -2900);
    QTRY_COMPARE(host->filterLowForTest(), -2900);
    QCOMPARE(host->filterHighForTest(), -150);

    QVERIFY(!newSliceA->locked());
    clickLeft(newFlagA->lockButtonForTest());
    QVERIFY(newSliceA->locked());
    clickLeft(newFlagA->lockButtonForTest());
    QVERIFY(!newSliceA->locked());
}

bool shows(const SpectrumWidget* pan, double hz)
{
    return std::abs(hz - pan->receiveCenterFrequency()) < pan->receiveBandwidth() / 2.0;
}

// Slice A on 14.240 MHz alone on one display, then Slice B beside it from
// the display's menu, tuned to bHz. Slice A stays the display's own.
void addSliceBAt(RemoteWindowHarness& h, bool clickTune, double bHz)
{
    h.station().sliceById(0)->setFrequency(14'240'000.0);
    QVERIFY(h.start());
    QVERIFY(connectSharing(h));
    RadioModel* remote = h.remoteModel();
    QTRY_VERIFY(remote->sliceById(0) && remote->sliceById(0)->frequency() == 14'240'000.0);
    SpectrumWidget* pan = h.panSpectrum(QStringLiteral("pan-0"));
    QVERIFY(pan);
    QTRY_VERIFY(shows(pan, 14'240'000.0));
    pan->applyRemoteCtunState(true, clickTune);
    h.menuAction(QStringLiteral("&View"), QStringLiteral("&Add slice on active pan"))->trigger();
    QTRY_VERIFY(flagFor(h, 1));
    QTRY_COMPARE(remote->sliceById(1)->panKey(), QStringLiteral("pan-0"));
    remote->sliceById(1)->setFrequency(bHz);
    QTRY_COMPARE(h.station().sliceById(1)->frequency(), bHz);
    QTRY_VERIFY(shows(pan, bHz));
}

// A click on the slice's letter in the RX panel.
void clickSliceLetter(RemoteWindowHarness& h, int sliceId)
{
    auto* applet = h.window()->findChild<RxApplet*>();
    QVERIFY(applet);
    emit applet->sliceActivationRequested(sliceId);
    QTRY_COMPARE(panApplet(h, QStringLiteral("pan-0"))->activeSliceIndex(), sliceId);
    QTRY_VERIFY(shows(h.panSpectrum(QStringLiteral("pan-0")),
                      h.remoteModel()->sliceById(sliceId)->frequency()));
    QTest::qWait(100);
}

RemoteWindowHarness::Options oneSliceOnePan()
{
    RemoteWindowHarness::Options options;
    options.sliceAccess = true;
    return options;
}

RemoteWindowHarness::Options twoSlicesTwoPans()
{
    RemoteWindowHarness::Options options;
    options.stationSlices = 2;
    options.panLayout = QStringLiteral("2v");
    options.sliceAccess = true;
    return options;
}

} // namespace

class TestRemoteWindowSliceAClose final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
        QVERIFY(RemoteWindowHarness::useIsolatedProfile(QStringLiteral("remote-window-slice-a-close")));
    }

    void init()
    {
        QVERIFY(RemoteWindowHarness::clearIsolatedProfile());
    }

    void cleanupTestCase()
    {
        QVERIFY(RemoteWindowHarness::removeIsolatedProfile());
    }

    // JJ's crash: Slice A closed from the X on its flag. The window listens
    // to Slice A after the phone that controlled it let go, so the X is the
    // flag's Stop listening; with nobody left on it the Core closes the
    // slice. Every control on every flag that remains is then clicked, and
    // Slice A is made again from the window's menu: its flag and its pan's
    // marker and passband follow the new slice.
    void closingSliceAFromItsFlagLeavesNoFlagAndANewSliceAPaints()
    {
        RemoteWindowHarness h(twoSlicesTwoPans());
        QString sliceAPan;
        closeSliceAFromItsFlag(h, sliceAPan);
        if (QTest::currentTestFailed()) { return; }

        // Slice A made again, from the window's own menu.
        QAction* add = h.menuAction(QStringLiteral("&View"), QStringLiteral("&Add slice on active pan"));
        QVERIFY(add);
        QTRY_VERIFY(add->isEnabled());
        add->trigger();
        newSliceAPaintsOnItsPan(h);
    }

    // A new container starts on a slice the window has: with Slice A gone,
    // on Slice B, the active one.
    void aNewContainerStartsOnTheActiveSliceOfTheWindow()
    {
        RemoteWindowHarness h(twoSlicesTwoPans());
        QString sliceAPan;
        closeSliceAFromItsFlag(h, sliceAPan);
        if (QTest::currentTestFailed()) { return; }
        QTRY_VERIFY(h.remoteModel()->activeSlice());
        QCOMPARE(h.remoteModel()->activeSlice()->sliceIndex(), 1);

        auto* manager = h.window()->findChild<ContainerManager*>();
        QVERIFY(manager);
        const QList<ContainerWidget*> before = manager->allContainers();
        QAction* add = h.menuAction(QStringLiteral("Contai&ners"), QStringLiteral("&New Container..."));
        QVERIFY(add);
        int source = 0;
        // Container Settings opens on the new container; Cancel takes it away.
        QTimer poll;
        poll.setInterval(20);
        connect(&poll, &QTimer::timeout, this, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!dialog) { return; }
            for (ContainerWidget* container : manager->allContainers()) {
                if (!before.contains(container)) { source = container->rxSource(); }
            }
            dialog->reject();
        });
        poll.start();
        add->trigger();
        poll.stop();
        QCOMPARE(source, 2);
    }

    // The fix round's case: Slice A closed, the other pan made active, and
    // Slice A made again from its own empty pan. The window is sent the
    // slice before its pan key, so it is docked on the active pan first;
    // its flag has to move to the pan the key names.
    void sliceAMadeAgainOnItsOwnPanWhileTheOtherIsActiveGetsItsFlagThere()
    {
        RemoteWindowHarness h(twoSlicesTwoPans());
        QString sliceAPan;
        closeSliceAFromItsFlag(h, sliceAPan);
        if (QTest::currentTestFailed()) { return; }

        RadioModel* remote = h.remoteModel();
        const QString otherPan = remote->sliceById(1)->panKey();
        QVERIFY2(!sliceAPan.isEmpty() && otherPan != sliceAPan,
                 qPrintable(sliceAPan + QLatin1Char('/') + otherPan));

        // The other pan becomes active the way the operator makes it so: a
        // click on it.
        auto* stack = h.window()->findChild<PanadapterStack*>();
        QVERIFY(stack);
        PanadapterApplet* other = panApplet(h, otherPan);
        QVERIFY(other);
        QTest::mouseClick(other, Qt::LeftButton);
        QTRY_COMPARE(stack->activePanId(), otherPan);

        // Slice A's old pan, now empty, asks for a slice on itself.
        PanadapterApplet* own = panApplet(h, sliceAPan);
        QVERIFY(own);
        QMenu* menu = own->buildContextMenuForTesting();
        QVERIFY(menu);
        QAction* addHere = nullptr;
        for (QAction* action : menu->actions()) {
            if (action->text() == QStringLiteral("Add slice on this pan")) { addHere = action; }
        }
        QVERIFY(addHere);
        addHere->trigger();
        QTRY_VERIFY2(h.addSliceCommands().join(QLatin1Char(',')).contains(sliceAPan),
                     qPrintable(h.addSliceCommands().join(QLatin1Char(','))));
        QTRY_VERIFY(remote->sliceById(0) != nullptr);
        QTRY_COMPARE(remote->sliceById(0)->panKey(), sliceAPan);
        newSliceAPaintsOnItsPan(h);
    }

    // A second slice on the same display, on another band, is closed. The
    // display goes back to the slice that is left, as in a local window; it
    // stayed on the closed slice's band, where that slice's receiver has no
    // signals. Closed from this window, or on the Core as a phone or another
    // window does it.
    void closingASliceOnAnotherBandShowsTheOneThatIsLeft_data()
    {
        QTest::addColumn<bool>("fromFlag");
        QTest::addColumn<bool>("pinned");
        QTest::addColumn<bool>("twoPans");
        QTest::addColumn<bool>("selected");
        QTest::addColumn<double>("closedHz");
        QTest::newRow("from its flag") << true << false << false << true << 7'200'000.0;
        QTest::newRow("by another device") << false << false << false << true << 7'200'000.0;
        QTest::newRow("CTUN, off the receiver's center") << true << true << false << true << 7'200'000.0;
        QTest::newRow("two displays") << true << false << true << true << 7'200'000.0;
        QTest::newRow("never the selected slice") << true << false << false << false << 7'200'000.0;
        QTest::newRow("the same band") << true << false << false << true << 14'250'000.0;
    }
    void closingASliceOnAnotherBandShowsTheOneThatIsLeft()
    {
        QFETCH(bool, fromFlag);
        QFETCH(bool, pinned);
        QFETCH(bool, twoPans);
        QFETCH(bool, selected);
        QFETCH(double, closedHz);
        constexpr double kLeftHz = 14'240'000.0;
        constexpr double kOtherHz = 21'250'000.0;
        RemoteWindowHarness::Options options;
        options.stationSlices = twoPans ? 2 : 1;
        options.panLayout = twoPans ? QStringLiteral("2v") : QStringLiteral("1");
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        SliceModel* coreLeft = h.station().sliceById(0);
        coreLeft->setFrequency(kLeftHz);
        if (twoPans) { h.station().sliceById(1)->setFrequency(kOtherHz); }
        QVERIFY(h.start());
        QVERIFY(connectSharing(h));
        RadioModel* remote = h.remoteModel();
        QTRY_VERIFY(remote->sliceById(0) && remote->sliceById(0)->frequency() == kLeftHz);
        const QString panId = QStringLiteral("pan-0");
        SpectrumWidget* pan = h.panSpectrum(panId);
        QVERIFY(pan);
        QTRY_VERIFY(shows(pan, kLeftHz));
        SpectrumWidget* other = twoPans ? h.panSpectrum(QStringLiteral("pan-1")) : nullptr;
        if (other) { QTRY_VERIFY(shows(other, kOtherHz)); }
        if (pinned) {
            // The receiver stays put and the slice is tuned off its center.
            QVERIFY(h.station().requestStreamCtunPinned(0, true));
            coreLeft->setFrequency(kLeftHz + 20'000.0);
            QTRY_COMPARE(remote->sliceById(0)->frequency(), kLeftHz + 20'000.0);
            QTRY_COMPARE(remote->sliceById(0)->shiftOffsetHz(), 20'000.0);
        }
        const double leftHz = coreLeft->frequency();
        // Without CTUN the view is on the tuned slice, the other one in it.
        const bool sameBand = std::abs(closedHz - kLeftHz) < 50'000.0;
        if (sameBand) { pan->applyRemoteCtunState(true, false); }

        // +RX on this display, then its slice goes to 40 m.
        QMenu* menu = panApplet(h, panId)->buildContextMenuForTesting();
        QAction* add = nullptr;
        for (QAction* action : menu->actions()) {
            if (action->text() == QStringLiteral("Add slice on this pan")) { add = action; }
        }
        QVERIFY(add);
        add->trigger();
        const int closing = twoPans ? 2 : 1;
        QTRY_VERIFY(flagFor(h, closing));
        QTRY_COMPARE(remote->sliceById(closing)->panKey(), panId);
        if (selected) {
            QVERIFY(remote->setActiveSliceById(closing));
            QTRY_COMPARE(panApplet(h, panId)->activeSliceIndex(), closing);
        }
        remote->sliceById(closing)->setFrequency(closedHz);
        QTRY_COMPARE(h.station().sliceById(closing)->frequency(), closedHz);
        QTRY_VERIFY(shows(pan, closedHz));
        if (sameBand) { QCOMPARE(pan->receiveCenterFrequency(), closedHz); }
        QCOMPARE(shows(pan, leftHz), sameBand);

        QSignalSpy leftTuned(coreLeft, &SliceModel::frequencyChanged);
        const double otherCenter = other ? other->receiveCenterFrequency() : 0.0;
        if (fromFlag) {
            QPushButton* close = flagFor(h, closing)->closeButtonForTest();
            QVERIFY(close);
            close->click();
        } else {
            h.station().removeSlice(closing);
        }
        QTRY_VERIFY(!remote->sliceById(closing));

        QTRY_VERIFY2(shows(pan, leftHz), qPrintable(QString::number(pan->receiveCenterFrequency(), 'f', 0)));
        // On the receiver of the slice that is left, which has the signals.
        QTRY_COMPARE(pan->receiveCenterFrequency(),
                     remote->sliceById(0)->frequency() - remote->sliceById(0)->shiftOffsetHz());
        QCOMPARE(pan->vfoFrequencyForTest(), leftHz);
        QCOMPARE(pan->filterLowForTest(), remote->sliceById(0)->filterLow());
        QCOMPARE(panApplet(h, panId)->activeSliceIndex(), 0);
        QVERIFY(flagFor(h, 0) && flagFor(h, 0)->parentWidget() == pan);
        QTRY_VERIFY(flagFor(h, 0)->isVisible());
        QTest::qWait(100); // Anything the move would have asked of the Core.
        QCOMPARE(leftTuned.count(), 0);
        QCOMPARE(coreLeft->frequency(), leftHz);
        if (other) {
            QCOMPARE(other->receiveCenterFrequency(), otherCenter);
            QCOMPARE(h.station().sliceById(1)->frequency(), kOtherHz);
        }
    }

    // The closed slice was not the one the display showed: nothing moves.
    void closingASliceTheDisplayDoesNotShowLeavesItsView()
    {
        RemoteWindowHarness::Options options;
        options.sliceAccess = true;
        RemoteWindowHarness h(options);
        h.station().sliceById(0)->setFrequency(14'240'000.0);
        QVERIFY(h.start());
        QVERIFY(connectSharing(h));
        RadioModel* remote = h.remoteModel();
        SpectrumWidget* pan = h.panSpectrum(QStringLiteral("pan-0"));
        QVERIFY(pan);
        h.menuAction(QStringLiteral("&View"), QStringLiteral("&Add slice on active pan"))->trigger();
        QTRY_VERIFY(flagFor(h, 1));
        QVERIFY(remote->setActiveSliceById(1));
        QTRY_COMPARE(panApplet(h, QStringLiteral("pan-0"))->activeSliceIndex(), 1);
        remote->sliceById(1)->setFrequency(7'200'000.0);
        QTRY_COMPARE(h.station().sliceById(1)->frequency(), 7'200'000.0);
        QTRY_VERIFY(shows(pan, 7'200'000.0));
        // Back to slice A; its display follows.
        QVERIFY(remote->setActiveSliceById(0));
        QTRY_COMPARE(panApplet(h, QStringLiteral("pan-0"))->activeSliceIndex(), 0);
        QTRY_VERIFY(shows(pan, 14'240'000.0));
        const double center = pan->receiveCenterFrequency();
        h.station().removeSlice(1);
        QTRY_VERIFY(!remote->sliceById(1));
        QTest::qWait(100);
        QCOMPARE(pan->receiveCenterFrequency(), center);
        QCOMPARE(h.station().sliceById(0)->frequency(), 14'240'000.0);
    }

    // The view was last put on Slice B by tuning it, then on Slice A by a
    // click, then dragged off Slice A. Dragged, it stays; Slice A closed, the
    // display goes to Slice B's band.
    void closingTheOwnSliceAfterADragShowsTheOneThatIsLeft()
    {
        constexpr double kLeftHz = 7'200'000.0;
        RemoteWindowHarness h(oneSliceOnePan());
        addSliceBAt(h, true, kLeftHz);
        if (QTest::currentTestFailed()) { return; }
        clickSliceLetter(h, 0);
        if (QTest::currentTestFailed()) { return; }
        SpectrumWidget* pan = h.panSpectrum(QStringLiteral("pan-0"));
        const double dragged = 14'240'000.0 + pan->bandwidth();
        pan->setDisplayWindowPreservingHistory(dragged, pan->bandwidth());
        QTest::qWait(100);
        QCOMPARE(pan->receiveCenterFrequency(), dragged);
        h.station().removeSlice(0);
        QTRY_VERIFY(!h.remoteModel()->sliceById(0));
        QTRY_VERIFY2(shows(pan, kLeftHz), qPrintable(QString::number(pan->receiveCenterFrequency(), 'f', 0)));
        QCOMPARE(pan->vfoFrequencyForTest(), kLeftHz);
        QCOMPARE(h.station().sliceById(1)->frequency(), kLeftHz);
    }

    // The display's own slice is Slice A, and the operator dragged the view
    // off it, onto Slice B. Slice B closes: the view stays where it is.
    void closingAnotherSliceLeavesADraggedView()
    {
        RemoteWindowHarness h(oneSliceOnePan());
        // In the view Slice A has, so tuning Slice B does not move it.
        constexpr double kClosedHz = 14'250'000.0;
        addSliceBAt(h, true, kClosedHz);
        if (QTest::currentTestFailed()) { return; }
        clickSliceLetter(h, 0);
        if (QTest::currentTestFailed()) { return; }
        SpectrumWidget* pan = h.panSpectrum(QStringLiteral("pan-0"));
        const double dragged = kClosedHz + pan->bandwidth() / 2.0 - 5'000.0;
        pan->setDisplayWindowPreservingHistory(dragged, pan->bandwidth());
        QTest::qWait(100);
        QVERIFY(!shows(pan, 14'240'000.0) && shows(pan, kClosedHz));
        h.station().removeSlice(1);
        QTRY_VERIFY(!h.remoteModel()->sliceById(1));
        QTest::qWait(100);
        QCOMPARE(pan->receiveCenterFrequency(), dragged);
    }

    // Slice B closes while the Core transmits on Slice A, on the same
    // display. Nothing the window sends touches Slice A's frequency or
    // antennas or the key, and the display is on Slice A after the unkey.
    void closingASliceWhileKeyedAsksNothingOfTheTransmitter()
    {
        const auto analyzer = std::make_unique<TxAnalyzer>(TxAnalyzer::kTxDispId);
        RemoteWindowHarness h(oneSliceOnePan());
        h.station().setTxAnalyzer(analyzer.get());
        MoxController* mox = h.station().moxController();
        QVERIFY(mox);
        const auto unkey = qScopeGuard([&h, mox] {
            mox->setMox(false);
            h.station().setTxAnalyzer(nullptr);
        });
        SliceModel* coreA = h.station().sliceById(0);
        coreA->setTxSlice(true);
        addSliceBAt(h, false, 7'200'000.0);
        if (QTest::currentTestFailed()) { return; }
        clickSliceLetter(h, 1);
        if (QTest::currentTestFailed()) { return; }
        SpectrumWidget* pan = h.panSpectrum(QStringLiteral("pan-0"));
        auto* display = h.window()->findChild<MoxDisplayController*>();
        QVERIFY(display);
        QSignalSpy keyed(mox, &MoxController::moxStateChanged);
        mox->setMoxCheck({});
        mox->setMox(true);
        QTRY_VERIFY(display->isKeyed());
        // Sent once, at the end of the key's timed steps.
        QTRY_COMPARE(keyed.count(), 1);
        QVERIFY(keyed.first().first().toBool());

        QSignalSpy tuned(coreA, &SliceModel::frequencyChanged);
        QSignalSpy rxAntenna(coreA, &SliceModel::rxAntennaChanged);
        QSignalSpy txAntenna(coreA, &SliceModel::txAntennaChanged);
        const QList<int> txCommands = h.txSliceCommands();
        QStringList sent;
        QObject recorder; // Stops recording before sent goes.
        connect(h.coreLink(), &SessionTransport::textReceived, &recorder,
                [&sent](const QByteArray& wire) { sent << QString::fromUtf8(wire); });
        QPushButton* close = flagFor(h, 1)->closeButtonForTest();
        QVERIFY(close);
        close->click();
        QTRY_VERIFY(!h.remoteModel()->sliceById(1));
        QTRY_VERIFY(shows(pan, 14'240'000.0));
        QTest::qWait(200);
        QVERIFY(h.station().mox());
        QCOMPARE(tuned.count(), 0);
        QCOMPARE(rxAntenna.count(), 0);
        QCOMPARE(txAntenna.count(), 0);
        QCOMPARE(keyed.count(), 1);
        QCOMPARE(h.txSliceCommands(), txCommands);
        QVERIFY(!sent.isEmpty());
        for (const QString& wire : std::as_const(sent)) {
            // The Core saves the closed slice's own settings. It shares this
            // process's settings, so the window's proxy passes them on.
            if (wire.contains(QStringLiteral("\"type\":\"settings.write\""))
                && wire.contains(QStringLiteral("\"key\":\"Slice1/"))) {
                continue;
            }
            QVERIFY2(!wire.contains(QStringLiteral("frequency"), Qt::CaseInsensitive)
                         && !wire.contains(QStringLiteral("antenna"), Qt::CaseInsensitive)
                         && !wire.contains(QStringLiteral("mox"), Qt::CaseInsensitive)
                         && !wire.contains(QStringLiteral("tx."), Qt::CaseInsensitive),
                     qPrintable(wire));
        }

        mox->setMox(false);
        QTRY_VERIFY(!display->isKeyed());
        QTRY_VERIFY(shows(pan, 14'240'000.0));
        QCOMPARE(coreA->frequency(), 14'240'000.0);
    }
};

QTEST_MAIN(TestRemoteWindowSliceAClose)
#include "tst_remote_window_slice_a_close.moc"
