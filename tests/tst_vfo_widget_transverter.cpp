// =================================================================
// tests/tst_vfo_widget_transverter.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. A slice on a transverter: the flag's
// name tag, IF line and held receive antenna button, and the buttons that
// take a slice there (the pan's BAND flyout, the Band menu).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: a remote window without its Core says so. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-22: the status bar names the transverter. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): first version. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>
#include <QAction>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QTabWidget>

#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/HpsdrModel.h"
#include "core/RadioDiscovery.h"
#include "core/RxJack.h"
#include "gui/UnbuiltFeatures.h"
#include "gui/GuiSessionCoordinator.h"
#include "gui/MainWindow.h"
#include "gui/SliceFlagPresentationBinding.h"
#include "gui/SpectrumOverlayPanel.h"
#include "gui/setup/HardwarePage.h"
#include "gui/widgets/VfoWidget.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransverterTable.h"

using namespace NereusSDR;

namespace {

const QString kMac = QStringLiteral("00:1c:c0:a2:22:5e");

Transverter transverter(const QString& name, double beginMhz, double loMhz, RxJack input)
{
    Transverter t;
    t.used = true;
    t.enabled = true;
    t.name = name;
    t.beginMhz = beginMhz;
    t.endMhz = beginMhz + 2.0;
    t.loMhz = loMhz;
    t.input = input;
    return t;
}

// 144H on XVTR IN, 144V receive only on RX2, and 1296 with a 2 m IF.
bool setUpTransverters(RadioModel& model)
{
    model.loadTransverterTable(kMac);
    BoardCapabilities caps = model.boardCapabilities();
    caps.receives2m = true;
    TransverterTable& table = model.transverterTable();
    table.setBoardCapabilities(caps);
    Transverter vertical = transverter(QStringLiteral("144V"), 144, 116, RxJack::Rx2);
    vertical.txThrough = TransmitThrough::ReceiveOnly;
    return table.setSlot(0, transverter(QStringLiteral("144H"), 144, 116, RxJack::XvtrIn))
        && table.setSlot(1, vertical)
        && table.setSlot(2, transverter(QStringLiteral("1296"), 1296, 1152, RxJack::SameAsIfBand));
}

// A G2 with one slice, its flag wired as MainWindow wires it.
struct Bench {
    RadioModel model;
    SliceModel* slice{nullptr};
    VfoWidget flag;

    Bench()
    {
        model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
        slice = model.sliceById(model.addSlice(QStringLiteral("pan-0")));
        slice->setFrequency(14200000.0);
        model.enableBandTrackingForTest();
        flag.setHpsdrSku(HPSDRModel::ANAN_G2);
        flag.setRxAntenna(slice->rxAntenna());
        wireSliceFlagStatePresentation(slice, &flag, {});
        wireSliceFlagTransverter(&model, slice, &flag);
    }
    QLabel* tag() { return flag.findChild<QLabel*>(QStringLiteral("VfoTransverterTag")); }
    QLabel* line() { return flag.findChild<QLabel*>(QStringLiteral("VfoTransverterLine")); }
    QPushButton* antenna() { return flag.findChild<QPushButton*>(QStringLiteral("m_rxAntBtn")); }
};

QPushButton* buttonNamed(QWidget* root, const QString& text)
{
    for (QPushButton* button : root->findChildren<QPushButton*>()) {
        if (button->text() == text) { return button; }
    }
    return nullptr;
}

QAction* actionNamed(const QObject* root, const QString& text)
{
    for (QAction* action : root->findChildren<QAction*>()) {
        if (action->text() == text) { return action; }
    }
    return nullptr;
}

} // namespace

class TestVfoWidgetTransverter : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        AppSettings::setProfileOverride(QStringLiteral("vfo-widget-transverter-%1")
                                            .arg(QCoreApplication::applicationPid()));
    }
    void init()
    {
        AppSettings::instance().clear();
        AppSettings::instance().setValue(QStringLiteral("audio/FirstRunComplete"),
                                         QStringLiteral("True"));
        RadioDiscovery::clearHoldOffForTest();
        RadioDiscovery discovery;
        discovery.holdOffScans(std::chrono::minutes{5});
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    }
    void cleanup()
    {
        UnbuiltFeatures::resetForTest();
        RadioDiscovery::clearHoldOffForTest();
    }
    void cleanupTestCase()
    {
        const QString path = AppSettings::instance().filePath();
        QFile::remove(path);
        QFile::remove(path + QStringLiteral(".bak"));
    }

    void theFlagNamesTheTransverterItsIfAndItsJack()
    {
        Bench bench;
        QVERIFY(setUpTransverters(bench.model));
        const QString before = bench.antenna()->text();
        const QString tooltip = bench.antenna()->toolTip();
        QVERIFY(bench.tag()->isHidden());
        QVERIFY(bench.line()->isHidden());
        const int height = bench.flag.height();

        bench.model.onBandButtonClicked(bench.slice, Band::VHF0);
        bench.slice->setFrequency(144120000.0);
        QCOMPARE(bench.tag()->text(), QStringLiteral("144H"));
        QCOMPARE(bench.tag()->height(), 18);
        QCOMPARE(bench.tag()->width(), std::max(36, bench.tag()->fontMetrics()
                                                       .horizontalAdvance(bench.tag()->text()) + 6));
        QVERIFY(bench.tag()->styleSheet().contains(QStringLiteral("solid")));
        QVERIFY(!bench.tag()->isHidden());
        QCOMPARE(bench.line()->text(), QStringLiteral("IF 28.120000 MHz \u00b7 Jack XVTR IN"));
        QVERIFY(!bench.line()->isHidden());
        QVERIFY(bench.flag.height() > height);
        // Wider fonts use the short jack label, with the full name on the IF line.
        QVERIFY(bench.antenna()->text() == QStringLiteral("XVTR IN")
                || bench.antenna()->text() == QStringLiteral("XVTR"));
        QVERIFY(!bench.antenna()->isEnabled());
        QCOMPARE(bench.antenna()->toolTip(), QStringLiteral("Set by 144H in Setup"));

        // Back on 20 m nothing of it is left.
        bench.model.onBandButtonClicked(bench.slice, Band::Band20m);
        QVERIFY(bench.tag()->isHidden());
        QVERIFY(bench.line()->isHidden());
        QCOMPARE(bench.flag.height(), height);
        QCOMPARE(bench.antenna()->text(), before);
        QCOMPARE(bench.antenna()->toolTip(), tooltip);
        QVERIFY(bench.antenna()->isEnabled());
    }

    void aReceiveOnlyTransverterIsOutlined()
    {
        Bench bench;
        QVERIFY(setUpTransverters(bench.model));
        bench.model.onBandButtonClicked(bench.slice, Band::VHF1);
        QCOMPARE(bench.tag()->text(), QStringLiteral("144V"));
        QVERIFY(bench.tag()->styleSheet().contains(QStringLiteral("dashed")));
        QVERIFY(bench.line()->text().endsWith(QStringLiteral("Jack RX2")));
        QCOMPARE(bench.antenna()->text(), QStringLiteral("RX2"));
    }

    void aboveOneGigahertzTheFrequencyReadsInFull()
    {
        Bench bench;
        QVERIFY(setUpTransverters(bench.model));
        bench.model.onBandButtonClicked(bench.slice, Band::VHF2);
        bench.slice->setFrequency(1297000000.0);
        bool shown = false;
        for (const QLabel* label : bench.flag.findChildren<QLabel*>()) {
            shown = shown || label->text() == QStringLiteral("1297.000.000");
        }
        QVERIFY(shown);
        QVERIFY(bench.line()->text().startsWith(QStringLiteral("IF 145.000000 MHz")));
    }

    void anEditInSetupReachesTheFlag()
    {
        Bench bench;
        QVERIFY(setUpTransverters(bench.model));
        bench.model.onBandButtonClicked(bench.slice, Band::VHF0);
        bench.slice->setFrequency(144120000.0);
        Transverter edited = bench.model.transverterTable().slot(0);
        edited.name = QStringLiteral("2MTR");
        edited.input = RxJack::Rx2;
        edited.loMhz = 94.0;
        QVERIFY(bench.model.transverterTable().setSlot(0, edited));
        QCOMPARE(bench.tag()->text(), QStringLiteral("2MTR"));
        QCOMPARE(bench.line()->text(), QStringLiteral("IF 50.120000 MHz \u00b7 Jack RX2"));
        QCOMPARE(bench.antenna()->toolTip(), QStringLiteral("Set by 2MTR in Setup"));
    }

    void whereBypsShowsTheButtonKeepsTheShortName()
    {
        // ANAN-100D: BYPS stands beside the antenna buttons.
        VfoWidget flag;
        BoardCapabilities caps;
        caps.hasAlex = true;
        caps.antennaInputCount = 3;
        caps.hasRxBypassRelay = true;
        flag.setBoardCapabilities(caps);
        flag.setHpsdrSku(HPSDRModel::ANAN100D);
        flag.setRxAntenna(QStringLiteral("XVTR"));
        flag.setTransverter(QStringLiteral("144H"), false, 28120000.0, QStringLiteral("XVTR IN"));
        const auto* antenna = flag.findChild<QPushButton*>(QStringLiteral("m_rxAntBtn"));
        QCOMPARE(antenna->text(), QStringLiteral("XVTR"));
        flag.setHpsdrSku(HPSDRModel::ANAN_G2);
        QVERIFY(antenna->text() == QStringLiteral("XVTR IN")
                || antenna->text() == QStringLiteral("XVTR"));
        const auto* line = flag.findChild<QLabel*>(QStringLiteral("VfoTransverterLine"));
        QVERIFY(line && line->text().contains(QStringLiteral("Jack XVTR IN")));
    }

    void aFoldedFlagKeepsThemForTheUnfold()
    {
        VfoWidget flag;
        const auto* tag = flag.findChild<QLabel*>(QStringLiteral("VfoTransverterTag"));
        const auto* line = flag.findChild<QLabel*>(QStringLiteral("VfoTransverterLine"));
        flag.setCollapsed(true);
        const int folded = flag.height();
        flag.setTransverter(QStringLiteral("144H"), false, 28120000.0, QStringLiteral("XVTR IN"));
        QVERIFY(tag->isHidden() && line->isHidden());
        QCOMPARE(flag.height(), folded);
        flag.setCollapsed(false);
        QVERIFY(!tag->isHidden() && !line->isHidden());
        flag.setCollapsed(true);
        flag.setTransverter({}, false, 0.0, {});
        flag.setCollapsed(false);
        QVERIFY(tag->isHidden() && line->isHidden());
    }

    void theAntennaButtonComesBackHeldAfterListening()
    {
        VfoWidget flag;
        auto* antenna = flag.findChild<QPushButton*>(QStringLiteral("m_rxAntBtn"));
        VfoWidget::SliceAccess listened;
        listened.state = VfoWidget::SliceAccess::State::Listening;
        listened.heldReason = QStringLiteral("The iPad controls this slice.");
        flag.setSliceAccess(listened);
        flag.setTransverter(QStringLiteral("144H"), false, 28120000.0, QStringLiteral("XVTR IN"));
        QCOMPARE(antenna->toolTip(), listened.heldReason);
        flag.setSliceAccess({});
        QVERIFY(!antenna->isEnabled());
        QCOMPARE(antenna->toolTip(), QStringLiteral("Set by 144H in Setup"));
        // And the other way round: off the transverter while listening.
        flag.setSliceAccess(listened);
        flag.setTransverter({}, false, 0.0, {});
        QVERIFY(!antenna->isEnabled());
        flag.setSliceAccess({});
        QVERIFY(antenna->isEnabled());
    }

    // The pan's BAND flyout, the Band menu and the name the Display pill
    // shows, in the window itself.
    void theWindowsBandButtonsFollowSetup()
    {
        GuiSessionCoordinator sessions;
        QVERIFY(sessions.replace({}, false));
        MainWindow* window = sessions.window();
        RadioModel* model = window->radioModel();
        QAction* submenu = actionNamed(window, QStringLiteral("&Transverters"));
        QVERIFY(submenu != nullptr);
        QVERIFY(submenu->isVisible());
        QVERIFY(!submenu->isEnabled());
        QVERIFY(!submenu->toolTip().isEmpty());

        QVERIFY(setUpTransverters(*model));
        Transverter off = model->transverterTable().slot(2);
        off.enabled = false;
        QVERIFY(model->transverterTable().setSlot(2, off));
        QVERIFY(submenu->isEnabled());

        auto* panel = window->findChild<SpectrumOverlayPanel*>();
        QVERIFY(panel != nullptr);
        QWidget* pan = panel->parentWidget();
        const QPushButton* wwv = buttonNamed(pan, QStringLiteral("WWV"));
        for (const QString& name : {QStringLiteral("144H"), QStringLiteral("144V"),
                                    QStringLiteral("1296")}) {
            const bool enabled = name != QStringLiteral("1296");
            const QString reason = enabled ? QString() : QStringLiteral("Turned off in Setup");
            const QPushButton* button = buttonNamed(pan, name);
            QVERIFY2(button != nullptr, qPrintable(name));
            QCOMPARE(button->size(), wwv->size());
            QVERIFY(button->y() > wwv->y());
            QCOMPARE(button->isEnabled(), enabled);
            QCOMPARE(button->toolTip(), reason);
            const QAction* action = actionNamed(submenu->menu(), name);
            QVERIFY2(action != nullptr, qPrintable(name));
            QCOMPARE(action->isEnabled(), enabled);
            if (!enabled) { QCOMPARE(action->toolTip(), reason); }
        }

        SliceModel* slice = model->activeSlice();
        if (slice == nullptr) {
            slice = model->sliceById(model->addSlice(QStringLiteral("pan-0")));
            model->setActiveSlice(0);
        }
        QVERIFY(slice != nullptr);
        buttonNamed(pan, QStringLiteral("144H"))->click();
        QCOMPARE(slice->transverterSlot(), 0);
        QCOMPARE(slice->frequency(), 145000000.0);   // the middle of the range
        // The status bar names the transverter, not the band it converts.
        const auto* bar = window->findChild<QLabel*>(QStringLiteral("statusBandStackNumber"));
        QVERIFY(bar != nullptr);
        QVERIFY2(bar->accessibleName().startsWith(QStringLiteral("144H")),
                 qPrintable(bar->accessibleName()));
        slice->setFrequency(144300000.0);
        actionNamed(submenu->menu(), QStringLiteral("144V"))->trigger();
        QCOMPARE(slice->transverterSlot(), 1);
        QVERIFY2(bar->accessibleName().startsWith(QStringLiteral("144V")),
                 qPrintable(bar->accessibleName()));
        actionNamed(submenu->menu(), QStringLiteral("144H"))->trigger();
        QCOMPARE(slice->frequency(), 144300000.0);   // as it was left

        // A new name reaches the buttons and the Display pill's band.
        Transverter renamed = model->transverterTable().slot(0);
        renamed.name = QStringLiteral("2MTR");
        QVERIFY(model->transverterTable().setSlot(0, renamed));
        QVERIFY(buttonNamed(pan, QStringLiteral("2MTR")) != nullptr);
        QVERIFY(actionNamed(submenu->menu(), QStringLiteral("2MTR")) != nullptr);
        bool named = false;
        for (const QLabel* label : pan->findChildren<QLabel*>()) {
            named = named || label->text().contains(QStringLiteral("2MTR"));
        }
        QVERIFY(named);
        QVERIFY2(bar->accessibleName().startsWith(QStringLiteral("2MTR")),
                 qPrintable(bar->accessibleName()));
        // Off the transverter it names the band again.
        window->radioModel()->onBandButtonClicked(slice, Band::Band20m);
        QCOMPARE(slice->transverterSlot(), -1);
        QVERIFY2(bar->accessibleName().startsWith(QStringLiteral("20m")),
                 qPrintable(bar->accessibleName()));
    }

    void aRemoteWindowWithoutItsCoreSaysSo()
    {
        GuiSessionCoordinator sessions;
        QVERIFY(sessions.replace(
            {{QStringLiteral("ws://127.0.0.1:4433"), {}, {}, true}, QStringLiteral("core")}, false));
        MainWindow* window = sessions.window();
        const QString reason =
            QStringLiteral("Connect to the Core to change its transverters.");
        const QAction* submenu = actionNamed(window, QStringLiteral("&Transverters"));
        QVERIFY(submenu != nullptr);
        QVERIFY(!submenu->isEnabled());
        QCOMPARE(submenu->toolTip(), reason);
        if (auto* panel = window->findChild<SpectrumOverlayPanel*>()) {
            const QPushButton* button = buttonNamed(panel->parentWidget(), QStringLiteral("XVTR"));
            QVERIFY(button != nullptr);
            QVERIFY(!button->isEnabled());
            QCOMPARE(button->toolTip(), reason);
        }
        QVERIFY(sessions.replace({}, false));
    }

    void hardwareConfigShowsItsTransvertersTab()
    {
        RadioModel model;
        HardwarePage page(&model);
        QVERIFY(page.showTransvertersTab());
        QCOMPARE(page.currentTabText(), QStringLiteral("Transverters"));
    }
};

QTEST_MAIN(TestVfoWidgetTransverter)
#include "tst_vfo_widget_transverter.moc"
