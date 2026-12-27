// =================================================================
// tests/tst_vfo_fx_button.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test.
//
// Receive plugins plan, Tasks 8 and 9 (design 4.8 and 4.9):
//   The FX button sits in the VFO flag's DSP grid and follows the slice:
//   no plugin, off, on, bypassed (warning colour, the reason in its
//   tooltip), not installed (warning colour), and disabled with the
//   reason in a remote window. A left-click with a plugin chosen turns FX
//   on and off. A right-click opens the quick controls with Choose.
//   The chooser lists what the catalog found and filters by name.
//   Setup's NR/ANF page has a Plugins tab.
//   No string the operator sees says "VST" (A10 for these surfaces).
//
// Modification history (NereusSDR):
//   2026-12-27 - FX does not cover the "NR off" note in RADE. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Tasks 8, 9). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-20 - FX while a plugin is loading. Brian Sutton (W4KZO),
//                 AI-assisted via Anthropic Claude Code.
// =================================================================
#include <QtTest/QtTest>

#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSignalSpy>
#include <QTabWidget>

#include "core/AppSettings.h"
#include "gui/plugins/PluginChooserDialog.h"
#include "gui/setup/DspSetupPages.h"
#include "gui/widgets/DspParamPopup.h"
#include "gui/widgets/VfoWidget.h"
#include "models/RadioModel.h"
#include "models/RxPluginController.h"
#include "models/SliceModel.h"

#ifdef HAVE_PLUGIN_HOST
#include "core/plugins/PluginHost.h"
#endif

using namespace NereusSDR;

namespace {

bool saysVst(const QString& text)
{
    return text.contains(QStringLiteral("VST"), Qt::CaseInsensitive);
}

int popupsOf(const QWidget& widget)
{
    return int(widget.findChildren<DspParamPopup*>().size());
}

} // namespace

class TestVfoFxButton : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        AppSettings::instance().clear();
    }

    void theNoiseNoteInRadeHasItsOwnPlace()
    {
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.activeSlice();
        QVERIFY(slice);
        VfoWidget vfo;
        vfo.setRadioModel(&model);
        vfo.setSlice(slice);
        vfo.setMode(DSPMode::USB);
        vfo.showTab(VfoWidget::Tab::Dsp);
        vfo.show();
        QCoreApplication::processEvents();
        QPushButton* fx = vfo.fxButtonForTest();
        auto* note = vfo.findChild<QLabel*>(QStringLiteral("radeNoiseBypass"));
        QVERIFY(fx && note);
        QVERIFY(fx->isVisible());
        QVERIFY(!note->isVisible());
        const int without = vfo.height();
        const QRect fxWithout(fx->mapTo(&vfo, QPoint()), fx->size());

        vfo.setMode(DSPMode::RADE_U);
        QCoreApplication::processEvents();
        QVERIFY(note->isVisible());
        const QWidget* const page = fx->parentWidget();
        const auto overlaps = [note](const QWidget* w) {
            return w->geometry().intersects(note->geometry());
        };
        QCOMPARE(note->parentWidget(), page);
        QVERIFY(note->height() >= note->fontMetrics().height());
        QVERIFY(page->rect().contains(note->geometry()));
        QVERIFY(!overlaps(fx));
        for (const QPushButton* b : page->findChildren<QPushButton*>()) {
            if (b->isVisible()) {
                QVERIFY2(!overlaps(b), qPrintable(b->text()));
            }
        }
        const QString folder = qEnvironmentVariable("NEREUS_FX_CAPTURE_DIR");
        if (!folder.isEmpty()) {
            QVERIFY(vfo.grab().save(folder + QStringLiteral("/fx-rade.png")));
        }

        vfo.setMode(DSPMode::USB);
        QCoreApplication::processEvents();
        QVERIFY(!note->isVisible());
        QCOMPARE(vfo.height(), without);
        QCOMPARE(QRect(fx->mapTo(&vfo, QPoint()), fx->size()), fxWithout);
        if (!folder.isEmpty()) {
            QVERIFY(vfo.grab().save(folder + QStringLiteral("/fx-usb.png")));
        }
    }

    void followsTheSlice()
    {
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.activeSlice();
        QVERIFY(slice);
        VfoWidget vfo;
        vfo.setRadioModel(&model);
        vfo.setSlice(slice);
        QPushButton* fx = vfo.fxButtonForTest();
        QVERIFY(fx);
        QCOMPARE(fx->text(), QStringLiteral("FX"));
#ifdef HAVE_PLUGIN_HOST
        QVERIFY(fx->isEnabled());
#endif
        QVERIFY(!fx->isChecked());
        QVERIFY(fx->toolTip().contains(QStringLiteral("chooses")));
        QVERIFY(!saysVst(fx->toolTip()));

        using Status = SliceModel::RxPluginStatus;
        slice->setRxPluginStatus(Status::On, {}, QStringLiteral("Clear"), QStringLiteral("Maker"));
        QVERIFY(fx->isChecked());
        QVERIFY(fx->toolTip().contains(QStringLiteral("Clear is on")));
        QVERIFY(!fx->property("fxWarning").toBool());

        slice->setRxPluginStatus(Status::Bypassed, QStringLiteral("Bypassed: too slow."),
                                 QStringLiteral("Clear"), QStringLiteral("Maker"));
        QVERIFY(fx->isChecked());
        QVERIFY(fx->property("fxWarning").toBool());
        QVERIFY(fx->toolTip().contains(QStringLiteral("Bypassed: too slow.")));

        // Loading: FX says so on its face, not only in the tooltip.
        slice->setRxPluginOn(true);
        slice->setRxPluginStatus(Status::Loading, {}, QStringLiteral("Clear"),
                                 QStringLiteral("Maker"));
        QCOMPARE(fx->text(), QStringLiteral("FX\u2026"));
        QVERIFY(fx->isChecked());
        QVERIFY(!fx->property("fxWarning").toBool());
        QVERIFY(fx->toolTip().contains(QStringLiteral("Loading Clear")));
        QVERIFY(!saysVst(fx->toolTip()));
        slice->setRxPluginOn(false);

        slice->setRxPluginStatus(Status::NotInstalled, QStringLiteral("x"), QStringLiteral("Clear"),
                                 QStringLiteral("Maker"));
        QCOMPARE(fx->text(), QStringLiteral("FX"));
        QVERIFY(!fx->isChecked());
        QVERIFY(fx->property("fxWarning").toBool());
        QVERIFY(fx->toolTip().contains(QStringLiteral("not installed")));
        QVERIFY(!saysVst(fx->toolTip()));
    }

#ifdef HAVE_PLUGIN_HOST
    void leftClickTurnsAChosenPluginOnAndOff()
    {
        RadioModel model;
        model.addSlice();
        SliceModel* slice = model.activeSlice();
        VfoWidget vfo;
        vfo.setRadioModel(&model);
        vfo.setSlice(slice);
        // Chosen, not connected: the controller reports only on or off.
        slice->setRxPluginId(QStringLiteral("vst3:0123456789ABCDEF0123456789ABCDEF"));
        QPushButton* fx = vfo.fxButtonForTest();
        QVERIFY(!fx->isChecked());
        fx->click();
        QVERIFY(slice->rxPluginOn());
        QVERIFY(fx->isChecked());
        fx->click();
        QVERIFY(!slice->rxPluginOn());
        QVERIFY(!fx->isChecked());
    }

    void rightClickOpensTheQuickControls()
    {
        RadioModel model;
        model.addSlice();
        VfoWidget vfo;
        vfo.setRadioModel(&model);
        vfo.setSlice(model.activeSlice());
        QCOMPARE(popupsOf(vfo), 0);
        emit vfo.fxButtonForTest()->customContextMenuRequested(QPoint(1, 1));
        QCOMPARE(popupsOf(vfo), 1);
        DspParamPopup* popup = vfo.findChildren<DspParamPopup*>().first();
        auto* choose = popup->findChild<QPushButton*>(QStringLiteral("fxChange"));
        QVERIFY(choose);
        QVERIFY(!saysVst(choose->text()));
        QVERIFY(popup->findChild<QPushButton*>(QStringLiteral("fxRemove")) == nullptr);
    }
#endif

    void remoteWindowDisablesFxWithTheReason()
    {
        RadioModel remote(RadioModel::Role::Remote);
        remote.addSlice();
        VfoWidget vfo;
        vfo.setRadioModel(&remote);
        vfo.setSlice(remote.activeSlice());
        QPushButton* fx = vfo.fxButtonForTest();
        QVERIFY(!fx->isEnabled());
        QVERIFY(!fx->toolTip().isEmpty());
        QVERIFY(!saysVst(fx->toolTip()));
        emit fx->customContextMenuRequested(QPoint(1, 1));
        QCOMPARE(popupsOf(vfo), 0);
    }

#ifdef HAVE_PLUGIN_HOST
    void chooserListsAndFilters()
    {
        PluginCatalog catalog;
        catalog.setHelperPathForTest(QStringLiteral(NEREUS_PLUGIN_SCAN_HELPER));
        catalog.setIncludeStandardFolders(false);
        catalog.setExtraFolder(QStringLiteral(NEREUS_TEST_VST3_DIR));
        QVERIFY(catalog.scanBlocking(true));

        PluginChooserDialog dialog(QStringLiteral("Slice A"), &catalog);
        QVERIFY(!saysVst(dialog.windowTitle()));
        // The first opening in a run starts a scan; let it finish.
        if (catalog.isScanning()) {
            QSignalSpy done(&catalog, &PluginCatalog::scanFinished);
            QVERIFY(done.wait(60000));
        }
        QListWidget* list = dialog.listForTest();
        bool sawAdelay = false;
        for (int i = 0; i < list->count(); ++i) {
            sawAdelay = sawAdelay || list->item(i)->text().startsWith(QStringLiteral("ADelay"));
        }
        QVERIFY(sawAdelay);
        dialog.searchForTest()->setText(QStringLiteral("no such plugin"));
        QCOMPARE(list->count(), 0);
        dialog.searchForTest()->setText(QStringLiteral("adel"));
        QCOMPARE(list->count(), 1);
    }

    void aPluginFolderThatIsNotThereIsNamed()
    {
        const auto restore = qScopeGuard([] { PluginCatalog::instance().setExtraFolder(QString()); });
        const QString gone = QDir::tempPath() + QStringLiteral("/no-such-plugin-folder");
        const QString says = QStringLiteral("The plugin folder %1 does not exist.")
                                 .arg(QDir::toNativeSeparators(gone));
        PluginCatalog catalog;
        catalog.setHelperPathForTest(QStringLiteral(NEREUS_PLUGIN_SCAN_HELPER));
        catalog.setIncludeStandardFolders(false);
        catalog.setExtraFolder(gone);
        catalog.setScannedForChooser(true);
        PluginChooserDialog dialog(QStringLiteral("Slice A"), &catalog);
        const auto readable = [](QWidget& in) {
            QString out;
            for (QLabel* label : in.findChildren<QLabel*>()) { out += label->text() + QLatin1Char('\n'); }
            return out;
        };
        QVERIFY2(readable(dialog).contains(says), qPrintable(readable(dialog)));

        RadioModel model;
        model.addSlice();
        NrAnfSetupPage page(&model);
        auto* found = page.findChild<QLabel*>(QStringLiteral("pluginFoundList"));
        QVERIFY(found);
        QVERIFY2(found->text().contains(says), qPrintable(readable(page)));
        PluginCatalog::instance().setExtraFolder(QDir::tempPath());
        NrAnfSetupPage there(&model);
        QVERIFY(!readable(there).contains(QStringLiteral("does not exist")));
    }
#endif

    void setupHasAPluginsTab()
    {
        RadioModel model;
        model.addSlice();
        NrAnfSetupPage page(&model);
        auto* tabs = page.findChild<QTabWidget*>();
        QVERIFY(tabs);
        int pluginsTab = -1;
        for (int i = 0; i < tabs->count(); ++i) {
            QVERIFY(!saysVst(tabs->tabText(i)));
            if (tabs->tabText(i) == QStringLiteral("Plugins")) {
                pluginsTab = i;
            }
        }
        QVERIFY(pluginsTab >= 0);
        page.selectPluginsTab();
        QCOMPARE(tabs->currentIndex(), pluginsTab);
        for (QLabel* label : tabs->widget(pluginsTab)->findChildren<QLabel*>()) {
            QVERIFY2(!saysVst(label->text()), qPrintable(label->text()));
        }
    }
};

QTEST_MAIN(TestVfoFxButton)
#include "tst_vfo_fx_button.moc"
