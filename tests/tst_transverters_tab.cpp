// =================================================================
// tests/tst_transverters_tab.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. Setup > Hardware Config > Transverters:
// what each control writes, and what the page says about the IF, overlaps,
// the receiver a jack lands on and the settings it locks.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): the On box without transmit
//                settings. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-23 - The warning about a Hermes Lite 2's key jack. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - The pins tab's name on a Hermes Lite 2, and transmit settings
//                a Core does not take. J.J. Boyd (KG4VCF), AI-assisted via
//                Claude Code.
//   2026-12-22 - The Hermes Lite 2's receive inputs. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): the row's XVTR box wins on a
//                transverter. J.J. Boyd (KG4VCF), AI-assisted via Claude
//                Code.
//   2026-12-22 - Transverters (VHF0-VHF13): original test. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-24 - Accessibility over the list and the wheel over the page.
//                J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QAccessible>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTableWidget>
#include <QWindow>

#include "ExpiredAccessibleCells.h"
#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/IoBoardHl2.h"
#include "core/MoxController.h"
#include "core/OcMatrix.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/RadioDiscovery.h"
#include "core/UnbuiltFeatureList.h"
#include "core/accessories/AlexController.h"
#include "gui/setup/hardware/TransvertersTab.h"
#include "models/RadioModel.h"
#include "models/TransverterTable.h"

using namespace NereusSDR;

namespace {

const QString kMac = QStringLiteral("00:1c:c0:a2:22:5e");

Transverter transverter(const QString& name, double begin, double end, double lo)
{
    Transverter t;
    t.used = true;
    t.enabled = true;
    t.name = name;
    t.beginMhz = begin;
    t.endMhz = end;
    t.loMhz = lo;
    return t;
}

// A radio of the given model whose table is loaded, and its tab.
struct Bench {
    RadioModel model;
    std::unique_ptr<TransvertersTab> tab;

    explicit Bench(HPSDRModel radio = HPSDRModel::ANAN7000D, bool receives2m = false)
    {
        model.setHpsdrModelForTest(radio);
        BoardCapabilities caps = BoardCapsTable::forModel(radio);
        caps.receives2m = receives2m;
        model.setBoardRowForTest(caps);
        RadioInfo info;
        info.macAddress = kMac;
        info.boardType = caps.board;
        model.setLastRadioInfoForTest(info);
        model.paProfileManager()->setMacAddress(kMac);
        model.paProfileManager()->load(radio);
        model.loadTransverterTable(kMac);
        tab = std::make_unique<TransvertersTab>(&model);
    }

    TransverterTable& table() { return model.transverterTable(); }

    template <typename T>
    T* find(const char* name) const
    {
        T* const widget = tab->findChild<T*>(QString::fromLatin1(name));
        Q_ASSERT_X(widget != nullptr, "find", name);
        return widget;
    }
    QString text(const char* name) const { return find<QLabel>(name)->text(); }
    void set(const char* name, double value) const { find<QDoubleSpinBox>(name)->setValue(value); }
};

// What an assistive client reads in the list, row by row.
QStringList readRows(QTableWidget* list)
{
    QStringList rows;
    QAccessibleInterface* const table = QAccessible::queryAccessibleInterface(list);
    for (int row = 0; row < list->rowCount(); ++row) {
        QStringList cells;
        for (int column = 1; column < list->columnCount(); ++column) {
            QAccessibleInterface* const cell = table->tableInterface()->cellAt(row, column);
            cells << (cell != nullptr && cell->isValid() ? cell->text(QAccessible::Name)
                                                         : QStringLiteral("<gone>"));
        }
        rows << cells.join(QLatin1Char('|'));
    }
    return rows;
}

QStringList shownRows(const QTableWidget* list)
{
    QStringList rows;
    for (int row = 0; row < list->rowCount(); ++row) {
        QStringList cells;
        for (int column = 1; column < list->columnCount(); ++column) {
            cells << list->item(row, column)->text();
        }
        rows << cells.join(QLatin1Char('|'));
    }
    return rows;
}

// One notch of the wheel over the widget, as the window system sends it.
void wheelOver(QWidget* widget, int notch)
{
    QTest::wheelEvent(widget->window()->windowHandle(),
                      widget->mapTo(widget->window(), QPointF(widget->rect().center())),
                      QPoint(0, notch));
}

} // namespace

class TestTransvertersTab : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    }
    void cleanup()
    {
        UnbuiltFeatures::resetForTest();
        AppSettings::instance().clear();
    }

    void add_type_enable_and_remove()
    {
        Bench b;
        QCOMPARE(b.text("transverterCount"), QStringLiteral("0 of 14"));
        QCOMPARE(b.tab->selectedSlot(), -1);
        QVERIFY(!b.find<QPushButton>("transverterRemove")->isEnabled());
        QVERIFY(!b.find<QDoubleSpinBox>("transverterBegin")->isEnabled());

        b.find<QPushButton>("transverterAdd")->click();
        QCOMPARE(b.text("transverterCount"), QStringLiteral("1 of 14"));
        QCOMPARE(b.tab->selectedSlot(), 0);
        QCOMPARE(b.find<QLineEdit>("transverterName")->text(), QStringLiteral("VHF0"));
        QVERIFY(b.text("transverterIf").startsWith(QStringLiteral("Set the range and LO.")));
        QVERIFY(!b.find<QCheckBox>("transverterEnabled0")->isEnabled());
        QCOMPARE(b.find<QCheckBox>("transverterEnabled0")->toolTip(), b.text("transverterIf"));

        // The table refuses a range that is not one yet; the page keeps it.
        b.set("transverterBegin", 144.0);
        QCOMPARE(b.table().slot(0).beginMhz, 0.0);
        QCOMPARE(b.find<QDoubleSpinBox>("transverterBegin")->value(), 144.0);
        b.set("transverterLo", 116.0);
        b.set("transverterEnd", 146.0);
        QCOMPARE(b.table().slot(0).beginMhz, 144.0);
        QCOMPARE(b.table().slot(0).endMhz, 146.0);
        QCOMPARE(b.table().slot(0).loMhz, 116.0);
        QCOMPARE(b.text("transverterIf"),
                 QStringLiteral("IF 28.000 to 30.000 MHz, on the 10m row. The radio can tune it."));

        auto* const name = b.find<QLineEdit>("transverterName");
        name->selectAll();
        QTest::keyClicks(name, QStringLiteral("144h"));
        QTest::keyClick(name, Qt::Key_Return);
        QCOMPARE(b.table().slot(0).name, QStringLiteral("144H"));
        QCOMPARE(name->text(), QStringLiteral("144H"));

        QVERIFY(!b.table().slot(0).enabled);
        b.find<QCheckBox>("transverterEnabled0")->click();
        QVERIFY(b.table().slot(0).enabled);
        b.set("transverterLoError", 0.125);
        QCOMPARE(b.table().slot(0).loErrorKhz, 0.125);

        // A range left backwards is kept on the page, and the table keeps the
        // last good one.
        b.set("transverterEnd", 100.0);
        QCOMPARE(b.table().slot(0).endMhz, 146.0);
        QVERIFY(b.text("transverterIf").startsWith(QStringLiteral("The range has to end above")));
        b.set("transverterEnd", 148.0);
        QCOMPARE(b.table().slot(0).endMhz, 148.0);
        QVERIFY(b.table().slot(0).enabled);

        b.find<QPushButton>("transverterRemove")->click();
        QVERIFY(!b.table().slot(0).used);
        QCOMPARE(b.tab->selectedSlot(), -1);
        QCOMPARE(b.text("transverterCount"), QStringLiteral("0 of 14"));
    }

    void an_if_the_radio_cannot_tune_stays_off()
    {
        Bench b;
        Transverter t = transverter(QStringLiteral("1296"), 1296, 1298, 1152);
        t.enabled = false;
        QVERIFY(b.table().setSlot(0, t));
        QCOMPARE(b.text("transverterIf"),
                 QStringLiteral("IF 144.000 to 146.000 MHz, on the 2m row. The radio cannot tune "
                                "this IF, so it stays off."));
        QVERIFY(!b.find<QCheckBox>("transverterEnabled0")->isEnabled());

        // An enabled one edited out of reach goes off, and the edit is kept.
        QVERIFY(b.table().setSlot(1, transverter(QStringLiteral("144H"), 144, 146, 116)));
        b.tab->selectSlot(1);
        b.set("transverterLo", 0.0);
        QCOMPARE(b.table().slot(1).loMhz, 0.0);
        QVERIFY(!b.table().slot(1).enabled);

        Bench two(HPSDRModel::ANAN7000D, true);
        QVERIFY(two.table().setSlot(2, transverter(QStringLiteral("1296"), 1296, 1298, 1152)));
        QCOMPARE(two.text("transverterIf"),
                 QStringLiteral("IF 144.000 to 146.000 MHz, on the 2m row. The radio can tune it."));
    }

    void overlaps_say_which_a_typed_frequency_picks()
    {
        Bench b;
        QVERIFY(b.table().setSlot(0, transverter(QStringLiteral("144H"), 144, 146, 116)));
        QCOMPARE(b.text("transverterOverlap"), QString());
        QVERIFY(b.table().setSlot(1, transverter(QStringLiteral("144V"), 144, 146, 116)));
        QCOMPARE(b.text("transverterOverlap"),
                 QStringLiteral("Overlaps 144V; typed frequencies pick 144H unless a slice is "
                                "already on 144V."));
        b.tab->selectSlot(1);
        QCOMPARE(b.text("transverterOverlap"),
                 QStringLiteral("Overlaps 144H; typed frequencies pick 144H unless a slice is "
                                "already on 144V."));
        b.find<QCheckBox>("transverterEnabled1")->click();
        QCOMPARE(b.text("transverterOverlap"), QString());
    }

    void input_offers_the_radios_jacks_and_names_the_receiver()
    {
        Bench b;
        QVERIFY(b.table().setSlot(0, transverter(QStringLiteral("144H"), 144, 146, 116)));
        const SkuUiProfile sku = skuUiProfileFor(HPSDRModel::ANAN7000D);
        QList<RxJack> expected{RxJack::SameAsIfBand};
        expected.append(offeredJacks(b.model.boardCapabilities(), sku));
        auto* const input = b.find<QComboBox>("transverterInput");
        QCOMPARE(input->count(), expected.size());
        for (int i = 0; i < expected.size(); ++i) {
            QCOMPARE(input->itemText(i), jackLabel(sku, expected.at(i)));
        }
        QCOMPARE(b.text("transverterLanding"),
                 QStringLiteral("Uses the 10m row in Antenna Control. Lands on the first receiver."));
        // EXT1 alone in the row is not a transverter's input: it is on ANT.
        b.model.alexControllerMutable().setRxOnlyAnt(Band::Band10m, 2);
        b.tab->selectSlot(0);
        QCOMPARE(b.text("transverterLanding"),
                 QStringLiteral("Uses the 10m row in Antenna Control. Lands on the first receiver."));

        const auto pick = [&](RxJack jack) {
            input->setCurrentIndex(input->findData(int(jack)));
            emit input->activated(input->currentIndex());
        };
        pick(RxJack::Rx2);
        QCOMPARE(b.table().slot(0).input, RxJack::Rx2);
        QCOMPARE(b.text("transverterLanding"),
                 QStringLiteral("Lands on the second receiver (RX2 jack)."));
        pick(RxJack::XvtrIn);
        QCOMPARE(b.table().slot(0).input, RxJack::XvtrIn);
        QCOMPARE(b.text("transverterLanding"), QStringLiteral("Lands on the first receiver."));

        b.set("transverterRxGain", 40.0);
        QCOMPARE(b.table().slot(0).rxGainDb, 40.0);
        QVERIFY(b.text("transverterRxGainHelp").contains(QStringLiteral("read 40.0 dB lower")));
    }

    void receive_only_locks_the_transmit_settings()
    {
        Bench b;
        QVERIFY(b.table().setSlot(0, transverter(QStringLiteral("144V"), 144, 146, 116)));
        b.tab->show();
        const QList<QWidget*> transmit{
            b.find<QDoubleSpinBox>("transverterDriveGain"), b.find<QSpinBox>("transverterPower"),
            b.find<QDoubleSpinBox>("transverterAdjust10"), b.find<QDoubleSpinBox>("transverterAdjust90"),
            b.find<QCheckBox>("transverterTxPin1"), b.find<QCheckBox>("transverterTxPin7")};
        for (const QWidget* widget : transmit) {
            QVERIFY2(widget->isEnabled(), qPrintable(widget->objectName()));
        }
        b.find<QRadioButton>("transverterThrough2")->click();
        QCOMPARE(b.table().slot(0).txThrough, TransmitThrough::ReceiveOnly);
        for (const QWidget* widget : transmit) {
            QVERIFY2(!widget->isEnabled() && widget->isVisible(), qPrintable(widget->objectName()));
            QCOMPARE(widget->toolTip(), QStringLiteral("144V is receive only."));
        }
        QVERIFY(b.find<QCheckBox>("transverterRxPin1")->isEnabled());
        b.find<QRadioButton>("transverterThrough1")->click();
        QCOMPARE(b.table().slot(0).txThrough, TransmitThrough::AntennaOutput);
        QVERIFY(transmit.first()->isEnabled());
        QVERIFY(transmit.first()->toolTip() != QStringLiteral("144V is receive only."));
    }

    void drive_power_and_pins_are_the_bands_own()
    {
        Bench b;
        QVERIFY(b.table().setSlot(2, transverter(QStringLiteral("144H"), 144, 146, 116)));
        QCOMPARE(b.tab->selectedSlot(), 2);
        b.set("transverterDriveGain", 59.0);
        b.set("transverterAdjust30", 1.5);
        const PaProfile* const profile = b.model.paProfileManager()->activeProfile();
        QCOMPARE(profile->getGainForBand(Band::VHF2), 59.0f);
        QCOMPARE(profile->getAdjust(Band::VHF2, 2), 1.5f);
        QVERIFY(profile->getGainForBand(Band::VHF1) != 59.0f);

        b.find<QSpinBox>("transverterPower")->setValue(33);
        QCOMPARE(b.model.transmitModel().powerForBand(Band::VHF2), 33);
        b.model.transmitModel().setPowerForBand(Band::VHF2, 44);
        QCOMPARE(b.find<QSpinBox>("transverterPower")->value(), 44);

        b.find<QCheckBox>("transverterRxPin3")->click();
        b.find<QCheckBox>("transverterTxPin5")->click();
        QVERIFY(b.model.ocMatrix().pinEnabled(Band::VHF2, 2, false));
        QVERIFY(!b.model.ocMatrix().pinEnabled(Band::VHF2, 2, true));
        QVERIFY(b.model.ocMatrix().pinEnabled(Band::VHF2, 4, true));
        b.model.ocMatrixMutable().setPin(Band::VHF2, 0, false, true);
        QVERIFY(b.find<QCheckBox>("transverterRxPin1")->isChecked());

        QSignalSpy open(b.tab.get(), &TransvertersTab::ocOutputsRequested);
        b.find<QPushButton>("transverterOpenOcOutputs")->click();
        QCOMPARE(open.count(), 1);
    }

    // The words and the button name the tab as this radio's page does.
    void theHermesLiteNamesItsOwnPinsTab()
    {
        Bench b;
        QCOMPARE(b.find<QPushButton>("transverterOpenOcOutputs")->text(),
                 QStringLiteral("Open OC Outputs"));
        Bench hl2(HPSDRModel::HERMESLITE);
        QCOMPARE(hl2.find<QPushButton>("transverterOpenOcOutputs")->text(),
                 QStringLiteral("Open Hermes Lite Control"));
        QVERIFY(hl2.text("transverterPinsHelp")
                    .contains(QStringLiteral("Hermes Lite Control > Transverters")));
    }

    // The one shown, and only on a Hermes Lite 2.
    void theHermesLitesKeyJackIsWarnedAbout()
    {
        for (const HPSDRModel radio : {HPSDRModel::HERMESLITE, HPSDRModel::ANAN_G2}) {
            Bench b(radio);
            QVERIFY(b.table().setSlot(0, transverter(QStringLiteral("144H"), 144, 146, 116)));
            QVERIFY(b.table().setSlot(1, transverter(QStringLiteral("144V"), 144, 146, 116)));
            b.tab->selectSlot(0);
            QLabel* const warning = b.find<QLabel>("transverterKeyWarning");
            QVERIFY(warning->isHidden());
            b.find<QCheckBox>("transverterTxPin2")->click();
            QCOMPARE(warning->isHidden(), radio != HPSDRModel::HERMESLITE);
            QCOMPARE(warning->text().contains(QStringLiteral("key jack can transmit before the pins "
                                                             "switch for 144H.")),
                     radio == HPSDRModel::HERMESLITE);
            b.tab->selectSlot(1);
            QVERIFY(warning->isHidden());
            Transverter listens = b.table().slot(1);
            listens.txThrough = TransmitThrough::ReceiveOnly;
            QVERIFY(b.table().setSlot(1, listens));
            QCOMPARE(warning->isHidden(), radio != HPSDRModel::HERMESLITE);
            QCOMPARE(warning->text(), radio == HPSDRModel::HERMESLITE
                ? QStringLiteral("The Hermes Lite 2's key jack can transmit on 144V even though it is receive only. Unplug the key.")
                : QString());
            // Which it is says nothing of the pins of the other.
            b.tab->selectSlot(0);
            QVERIFY(!warning->text().contains(QStringLiteral("receive only")));
        }
    }

    // A Core that takes no transmit settings from this window: what transmits
    // is closed with why, and receive is not.
    void transmitSettingsNotOffered()
    {
        Bench b;
        b.find<QPushButton>("transverterAdd")->click();
        b.set("transverterBegin", 144.0);
        b.set("transverterEnd", 146.0);
        b.set("transverterLo", 116.0);
        const QString why = QStringLiteral("Not from this window.");
        b.tab->setTransmitNotOffered(why);
        for (const char* const name : {"transverterRemove", "transverterBegin", "transverterEnd",
                                       "transverterLo", "transverterLoError", "transverterPower",
                                       "transverterTxPin1", "transverterDriveGain"}) {
            auto* const widget = b.find<QWidget>(name);
            QVERIFY2(!widget->isEnabled(), name);
            QCOMPARE(widget->toolTip(), why);
        }
        // Its On box too, which says whether it transmits at all, and still
        // after the list has been shown again.
        QCheckBox* const on = b.find<QTableWidget>("transverterList")->findChild<QCheckBox*>();
        QVERIFY(on != nullptr && !on->isEnabled());
        QCOMPARE(on->toolTip(), why);
        Transverter renamed = b.table().slot(0);
        renamed.name = QStringLiteral("2M");
        QVERIFY(b.table().setSlot(0, renamed));
        QVERIFY(!b.find<QTableWidget>("transverterList")->findChild<QCheckBox*>()->isEnabled());
        QVERIFY(b.find<QDoubleSpinBox>("transverterRxGain")->isEnabled());
        QVERIFY(b.find<QCheckBox>("transverterRxPin1")->isEnabled());
        b.tab->setTransmitNotOffered({});
        QVERIFY(b.find<QTableWidget>("transverterList")->findChild<QCheckBox*>()->isEnabled());
        QVERIFY(b.find<QPushButton>("transverterRemove")->isEnabled());
    }

    void fourteen_is_the_limit()
    {
        Bench b;
        auto* const add = b.find<QPushButton>("transverterAdd");
        for (int i = 0; i < 14; ++i) {
            QVERIFY(add->isEnabled());
            add->click();
        }
        QCOMPARE(b.text("transverterCount"), QStringLiteral("14 of 14"));
        QCOMPARE(b.tab->selectedSlot(), 13);
        QVERIFY(!add->isEnabled());
        QCOMPARE(add->toolTip(), QStringLiteral("All 14 transverters are used. Remove one first."));
        b.find<QTableWidget>("transverterList")->setCurrentCell(4, 1);
        QCOMPARE(b.tab->selectedSlot(), 4);
        b.find<QPushButton>("transverterRemove")->click();
        QVERIFY(add->isEnabled());
    }

    void hermes_lite_names_its_rf_output()
    {
        Bench b(HPSDRModel::HERMESLITE);
        QVERIFY(b.table().setSlot(0, transverter(QStringLiteral("144H"), 144, 146, 116)));
        QCOMPARE(b.find<QRadioButton>("transverterThrough0")->text(),
                 QStringLiteral("RF output, radio PA off"));
        Bench g2(HPSDRModel::ANAN_G2);
        QCOMPARE(g2.find<QRadioButton>("transverterThrough0")->text(),
                 QStringLiteral("XVTR output, radio PA off"));
    }

    void hermes_lite_offers_alt_rx_with_its_io_board()
    {
        Bench b(HPSDRModel::HERMESLITE);
        QVERIFY(b.table().setSlot(0, transverter(QStringLiteral("144H"), 144, 146, 116)));
        auto* const input = b.find<QComboBox>("transverterInput");
        // No Antenna Control on this radio, so the page does not name it.
        QCOMPARE(b.text("transverterLanding"), QStringLiteral("Lands on the first receiver."));
        QCOMPARE(input->findText(QStringLiteral("Alt RX")), -1);
        QCOMPARE(input->count(), 2);

        b.model.ioBoardMutable().setDetected(true);
        const int altRx = input->findText(QStringLiteral("Alt RX"));
        QCOMPARE(altRx, 2);
        input->setCurrentIndex(altRx);
        emit input->activated(altRx);
        QCOMPARE(b.table().slot(0).input, RxJack::Hl2AltRx);
        QCOMPARE(b.text("transverterLanding"), QStringLiteral("Lands on the first receiver."));

        b.model.ioBoardMutable().setDetected(false);
        QCOMPARE(b.text("transverterLanding"),
                 QStringLiteral("Alt RX needs the I/O board, which was not found."));
    }

    void tune_setting_follows_the_table()
    {
        Bench b;
        auto* const tune = b.find<QCheckBox>("transverterTunePower");
        const bool before = tune->isChecked();
        tune->click();
        QCOMPARE(b.table().tunePowerFromTransverter(), !before);
        b.table().setTunePowerFromTransverter(before);
        QCOMPARE(tune->isChecked(), before);
    }

    // Adding one with the list read by VoiceOver crashed: macOS had deleted
    // the cells it read, and Qt looked one up when the rows went.
    void the_list_survives_changes_with_accessibility_on()
    {
        ExpiredAccessibleCells::ActiveScope accessibility;
        QVERIFY(QAccessible::isActive());
        Bench b;
        auto* const list = b.find<QTableWidget>("transverterList");
        auto* const input = b.find<QComboBox>("transverterInput");
        auto* const add = b.find<QPushButton>("transverterAdd");
        auto* const remove = b.find<QPushButton>("transverterRemove");
        // The boxes of rows built again go with the event loop.
        const auto settle = []() {
            QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        };

        for (int count = 1; count <= 3; ++count) {
            QVERIFY(ExpiredAccessibleCells::expire(list) > 0);
            add->click();
            settle();
            QCOMPARE(list->rowCount(), count);
            QCOMPARE(readRows(list), shownRows(list));
        }

        // On and off, and new text, change no row: the cells already read
        // stay, with the new words in them.
        QVERIFY(b.table().setSlot(1, transverter(QStringLiteral("432"), 432, 434, 404)));
        const QList<QAccessible::Id> read = ExpiredAccessibleCells::walk(list);
        QSignalSpy announced(list->model(), &QAbstractItemModel::dataChanged);
        auto* const box = b.find<QCheckBox>("transverterEnabled1");
        for (const bool on : {false, true}) {
            box->click();
            QCOMPARE(b.table().slot(1).enabled, on);
            QCOMPARE(b.find<QCheckBox>("transverterEnabled1"), box);
            QAccessibleInterface* const boxRead = QAccessible::queryAccessibleInterface(box);
            QCOMPARE(boxRead->text(QAccessible::Name), QStringLiteral("432 on"));
            QCOMPARE(bool(boxRead->state().checked), on);
        }
        QVERIFY(b.table().setSlot(1, transverter(QStringLiteral("70CM"), 432, 434, 404)));
        QCOMPARE(announced.count(), 0);
        QCOMPARE(ExpiredAccessibleCells::walk(list), read);
        QVERIFY(readRows(list).at(1).startsWith(QStringLiteral("70CM|432.000 to 434.000")));

        // The middle one, then the rest.
        b.tab->selectSlot(1);
        for (int left = 2; left >= 0; --left) {
            QVERIFY(ExpiredAccessibleCells::expire(list) > 0);
            remove->click();
            settle();
            QCOMPARE(b.text("transverterCount"), QStringLiteral("%1 of 14").arg(left));
            if (left > 0) {
                QCOMPARE(readRows(list), shownRows(list));
            }
        }
        QCOMPARE(QAccessible::queryAccessibleInterface(list)->tableInterface()->cellAt(0, 0)
                     ->text(QAccessible::Name),
                 QStringLiteral("No transverters."));

        // Another radio's jacks fill the Input list again.
        QVERIFY(b.table().setSlot(0, transverter(QStringLiteral("144H"), 144, 146, 116)));
        QVERIFY(ExpiredAccessibleCells::expire(input->view()) > 0);
        const int before = input->count();
        b.model.setHpsdrModelForTest(HPSDRModel::HERMESLITE);
        b.model.setBoardRowForTest(BoardCapsTable::forModel(HPSDRModel::HERMESLITE));
        b.table().setTunePowerFromTransverter(!b.table().tunePowerFromTransverter());
        QVERIFY(input->count() != before);
    }

    void the_wheel_scrolls_the_page()
    {
        Bench b;
        QVERIFY(b.table().setSlot(0, transverter(QStringLiteral("144H"), 144, 146, 116)));
        const Transverter before = b.table().slot(0);
        QScrollArea page;
        page.setWidgetResizable(true);
        page.setWidget(b.tab.get());
        const auto release = qScopeGuard([&]() { page.takeWidget(); });
        page.resize(900, 200);
        page.show();
        QVERIFY(QTest::qWaitForWindowActive(&page));
        QScrollBar* const bar = page.verticalScrollBar();
        QVERIFY(bar->maximum() > 0);

        QList<QWidget*> controls{b.find<QComboBox>("transverterInput")};
        for (QAbstractSpinBox* const spin : b.tab->findChildren<QAbstractSpinBox*>()) {
            controls << spin;
        }
        QCOMPARE(controls.size(), 1 + 7 + 9);
        b.find<QLineEdit>("transverterName")->setFocus();
        for (QWidget* const control : std::as_const(controls)) {
            QVERIFY2(!(control->focusPolicy() & Qt::WheelFocus & ~Qt::StrongFocus),
                     qPrintable(control->objectName()));
            page.ensureWidgetVisible(control);
            const int at = bar->value();
            const int notch = at > 0 ? 120 : -120;
            wheelOver(control, notch);
            QVERIFY2(bar->value() != at, qPrintable(control->objectName()));
            QVERIFY(!control->hasFocus());
        }
        QVERIFY(b.table().slot(0) == before);

        // With the focus the box takes it.
        auto* const lo = b.find<QDoubleSpinBox>("transverterLo");
        lo->setFocus();
        QVERIFY(lo->hasFocus());
        page.ensureWidgetVisible(lo);
        const int at = bar->value();
        wheelOver(lo, 120);
        QCOMPARE(b.table().slot(0).loMhz, before.loMhz + 1.0);
        QCOMPARE(bar->value(), at);
    }

    void on_the_air_drive_pins_and_remove_are_locked()
    {
        Bench b;
        QVERIFY(b.table().setSlot(0, transverter(QStringLiteral("144H"), 144, 146, 116)));
        MoxController* const mox = b.model.moxController();
        mox->setMoxCheck({});
        mox->setMox(true);  // logical test state, no radio transport
        QTRY_VERIFY(b.model.isCoreOnAir());
        // The Core transmits on its last band, not this transverter's.
        QVERIFY(!b.find<QDoubleSpinBox>("transverterDriveGain")->isEnabled());
        QCOMPARE(b.find<QDoubleSpinBox>("transverterDriveGain")->toolTip(),
                 RadioModel::paOnAirLockedReason());
        QVERIFY(!b.find<QCheckBox>("transverterTxPin1")->isEnabled());
        QVERIFY(!b.find<QPushButton>("transverterRemove")->isEnabled());
        QVERIFY(b.find<QCheckBox>("transverterRxPin1")->isEnabled());
        mox->setMox(false);
        QTRY_VERIFY(!b.model.isCoreOnAir());
        QVERIFY(b.find<QDoubleSpinBox>("transverterDriveGain")->isEnabled());
        QVERIFY(b.find<QPushButton>("transverterRemove")->isEnabled());
    }
};

QTEST_MAIN(TestTransvertersTab)
#include "tst_transverters_tab.moc"
