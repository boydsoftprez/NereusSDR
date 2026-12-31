// SPDX-License-Identifier: GPL-3.0-or-later
// Modification history (NereusSDR):
//   2026-12-31 - The mode form offers the digital voice modes. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-18 - Exercise assigned, locked and inhibited panel controls.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/TwoToneController.h"
#include <QScopeGuard>
#include "core/ConnectionState.h"
#include "core/hotkeys/HotKeyBindings.h"
#include "gui/MainWindow.h"
#include "gui/hotkeys/devices/AndromedaPanel.h"
#include "models/RadioModel.h"
#include "models/BandPlanManager.h"
#include "models/SliceModel.h"
#include <QAbstractButton>
#include <QComboBox>
#include <QCheckBox>
#include <QLabel>
#include <QLayout>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTcpSocket>
#include <QtTest>
#include <array>
#include <tuple>

using namespace NereusSDR;

class TestAndromedaPanel : public QObject {
    Q_OBJECT
private slots:
    void rev5fSwitchesAndBothEncoderShaftsUseIndependentCatCodes()
    {
        auto& settings = AppSettings::instance();
        settings.setValue(QStringLiteral("Controller/Andromeda/Transport"), QStringLiteral("USB"));
        AndromedaPanel panel(nullptr);
        const std::unique_ptr<QWidget> page(panel.createSettings(nullptr));
        page->resize(1020, page->sizeHint().height());
        page->show();
        QCoreApplication::processEvents();

        auto* face = page->findChild<QWidget*>(QStringLiteral("andromedaRev5f"));
        QVERIFY(face && face->isVisible());
        auto* assignment = face->findChild<QStackedWidget*>(QStringLiteral("andromedaAssignment"));
        QVERIFY(assignment);
        const auto button = [face](int id) {
            return face->findChild<QAbstractButton*>(QStringLiteral("andromedaTarget:%1").arg(id));
        };
        const auto action = [face](int id, int gesture) {
            return face->findChild<QComboBox*>(QStringLiteral("andromedaAction:%1:%2").arg(id).arg(gesture));
        };
        // macOS accessibility can set a checkable control directly without
        // emitting clicked(). The assignment and highlight must still agree.
        for (const int id : {246, 230, 101, 102, 201}) {
            auto* target = button(id);
            QVERIFY(target);
            target->setChecked(true);
            QCOMPARE(assignment->currentWidget()->objectName(), QStringLiteral("andromedaAssignment:%1").arg(id));
            for (auto* other : face->findChildren<QAbstractButton*>()) {
                if (other->objectName().startsWith(QStringLiteral("andromedaTarget:"))) {
                    QCOMPARE(other->isChecked(), other == target);
                }
            }
        }
        const int switchCodes[] = {
            46, 47, 48, 49, 50, 21, 22, 23, 24, 25, 26, 27, 28, 45, 30, 33,
            36, 39, 31, 34, 37, 40, 32, 35, 38, 41, 42, 43, 44, 0, 29
        };
        for (int i = 0; i < 31; ++i) {
            const int id = switchCodes[i] == 0 ? -1 : 200 + switchCodes[i];
            auto* target = button(id);
            QVERIFY(target);
            QVERIFY(target->accessibleName().startsWith(QStringLiteral("SW %1").arg(i + 1)));
            target->click();
            QCOMPARE(assignment->currentWidget()->objectName(), QStringLiteral("andromedaAssignment:%1").arg(id));
            if (id >= 0) { QVERIFY(action(id, 1) && action(id, 2)); }
            else { QVERIFY(assignment->currentWidget()->findChildren<QComboBox*>().isEmpty()); }
        }
        QCOMPARE(action(101, 1)->itemText(0), QStringLiteral("Default · RX1 volume up"));
        QCOMPARE(action(101, -1)->itemText(0), QStringLiteral("Default · RX1 volume down"));
        QCOMPARE(action(201, 1)->itemText(0), QStringLiteral("Default · Toggle RX1 mute"));
        QCOMPARE(action(201, 2)->itemText(0), QStringLiteral("Default · No action"));
        QVERIFY(action(101, 1)->itemData(0).toString().isEmpty());
        for (int inner = 1; inner <= 11; inner += 2) {
            const int outerId = 101 + inner;
            const int innerId = 100 + inner;
            const int pushId = 200 + inner;
            auto* outer = button(outerId);
            auto* shaft = button(innerId);
            auto* push = button(pushId);
            QVERIFY(outer && shaft && push);
            const auto centre = push->geometry().center();
            const auto outerPoint = centre + QPoint(qRound(outer->width() * 0.41), 0);
            const auto innerPoint = centre + QPoint(qRound(shaft->width() * 0.38), 0);
            const std::array targets{
                std::pair{outer, outerPoint}, std::pair{shaft, innerPoint}, std::pair{push, centre}
            };
            const QColor selected(0x2e, 0x59, 0x85);
            const qreal ratio = face->devicePixelRatioF();
            for (const auto& [target, point] : targets) {
                QCOMPARE(face->childAt(point), target);
                QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFrom(face, point));
                QVERIFY(target->isChecked());
                const QImage rendered = face->grab().toImage();
                for (const auto& [segment, sample] : targets) {
                    const auto fill = rendered.pixelColor(qRound(sample.x() * ratio), qRound(sample.y() * ratio));
                    QCOMPARE(fill == selected, segment == target);
                }
            }
            QVERIFY(action(outerId, 1) && action(outerId, -1));
            QVERIFY(action(innerId, 1) && action(innerId, -1));
            QVERIFY(action(pushId, 1) && action(pushId, 2));
            QCOMPARE(assignment->currentWidget()->objectName(),
                     QStringLiteral("andromedaAssignment:%1").arg(pushId));
        }
    }

    void rev5fFacingEncodersAndLabelsShareRows()
    {
        AppSettings::instance().setValue(QStringLiteral("Controller/Andromeda/Transport"), QStringLiteral("USB"));
        AndromedaPanel panel(nullptr);
        const std::unique_ptr<QWidget> page(panel.createSettings(nullptr));
        auto* face = page->findChild<QWidget*>(QStringLiteral("andromedaRev5f"));
        QVERIFY(face);
        page->show();
        for (const int width : {800, 1020, 1440}) {
            page->resize(width, page->sizeHint().height());
            QCoreApplication::processEvents();
            const auto render = face->grab().toImage();
            const qreal dpr = render.devicePixelRatio();
            const auto checkRound = [&](QWidget* item) {
                const QRect area = item->geometry();
                const int left = qRound(area.left() * dpr);
                const int top = qRound(area.top() * dpr);
                const int right = qRound((area.right() + 1) * dpr) - 1;
                const int bottom = qRound((area.bottom() + 1) * dpr) - 1;
                const int middleX = (left + right) / 2;
                const int middleY = (top + bottom) / 2;
                const auto background = render.pixelColor(left, top);
                const auto visible = [&](int x, int y) {
                    const auto fill = render.pixelColor(x, y);
                    return fill.red() > background.red() + 10;
                };
                int horizontal = 0;
                int vertical = 0;
                for (int x = left; x <= right; ++x) { horizontal += visible(x, middleY); }
                for (int y = top; y <= bottom; ++y) { vertical += visible(middleX, y); }
                QVERIFY(horizontal > 10);
                QVERIFY(qAbs(horizontal - vertical) <= 2);
            };

            for (const auto& [left, right] : {std::pair{11, 5}, std::pair{3, 7}, std::pair{1, 9}}) {
                auto* leftArtwork = face->findChild<QWidget*>(QStringLiteral("andromedaEncoderArtwork:%1").arg(left));
                auto* rightArtwork = face->findChild<QWidget*>(QStringLiteral("andromedaEncoderArtwork:%1").arg(right));
                auto* leftLabel = face->findChild<QLabel*>(QStringLiteral("andromedaEncoderLabel:%1").arg(left));
                auto* rightLabel = face->findChild<QLabel*>(QStringLiteral("andromedaEncoderLabel:%1").arg(right));
                QVERIFY(leftArtwork && rightArtwork && leftLabel && rightLabel);
                QCOMPARE(leftArtwork->geometry().center().y(), rightArtwork->geometry().center().y());
                QCOMPARE(leftLabel->geometry().center().y(), rightLabel->geometry().center().y());
                checkRound(leftArtwork);
                checkRound(rightArtwork);
            }
            const auto* enc9 = face->findChild<QWidget*>(QStringLiteral("andromedaEncoderArtwork:9"));
            QVERIFY(enc9);
            int previousBottom = enc9->geometry().bottom();
            for (const int code : {242, 243, 244}) {
                const auto* sw = face->findChild<QAbstractButton*>(QStringLiteral("andromedaTarget:%1").arg(code));
                QVERIFY(sw);
                QVERIFY(qAbs(sw->geometry().center().x() - enc9->geometry().center().x()) <= 1);
                QVERIFY(sw->geometry().top() > previousBottom);
                previousBottom = sw->geometry().bottom();
            }
            auto* vfo = face->findChild<QAbstractButton*>(QStringLiteral("andromedaTarget:0"));
            QVERIFY(vfo);
            checkRound(vfo);
        }
    }

    void compactSettingsFitAvailableWidth()
    {
        AppSettings::instance().setValue(QStringLiteral("Controller/Andromeda/Transport"), QStringLiteral("USB"));
        AndromedaPanel panel(nullptr);
        QScrollArea pageViewport;
        pageViewport.setWidgetResizable(true);
        auto* page = panel.createSettings(nullptr);
        pageViewport.setWidget(page);
        pageViewport.resize(420, 470);
        pageViewport.show();
        QCoreApplication::processEvents();

        auto* transport = page->findChild<QComboBox*>(QStringLiteral("andromedaTransport"));
        QVERIFY(transport);
        const int fieldWidth = transport->width();
        QVERIFY(fieldWidth >= transport->fontMetrics().horizontalAdvance(transport->itemText(0)));
        QVERIFY(fieldWidth < pageViewport.viewport()->width() / 2);
        for (const auto* name : {"andromedaSerialPort", "andromedaListenAddress", "andromedaPanelAddress", "andromedaTcpPort"}) {
            auto* field = page->findChild<QWidget*>(QString::fromLatin1(name));
            QVERIFY(field);
            QCOMPARE(field->width(), fieldWidth);
        }

        for (const int mode : {0, 1}) {
            transport->setCurrentIndex(mode);
            QCoreApplication::processEvents();
            const auto faceName = mode == 0 ? QStringLiteral("andromedaRev5f") : QStringLiteral("andromedaSaturnG2V2");
            auto* face = page->findChild<QWidget*>(faceName);
            QVERIFY(face && face->isVisible());
            QCOMPARE(pageViewport.horizontalScrollBar()->maximum(), 0);
            QVERIFY(face->mapTo(page, QPoint(face->width(), 0)).x() <= page->width());
            QVERIFY(face->height() <= 220);

            auto* key = face->findChild<QAbstractButton*>(mode == 0
                ? QStringLiteral("andromedaTarget:244") : QStringLiteral("andromedaTarget:214"));
            auto* display = face->findChild<QStackedWidget*>(QStringLiteral("andromedaAssignment"));
            QVERIFY(key && display);
            QVERIFY(face->rect().contains(key->geometry()));
            key->click();
            QCoreApplication::processEvents();
            auto* selector = display->currentWidget()->findChild<QComboBox*>(mode == 0
                ? QStringLiteral("andromedaAction:244:1") : QStringLiteral("andromedaAction:214:1"));
            QVERIFY(selector);
            QVERIFY(selector->itemText(0).startsWith(QStringLiteral("Default · ")));
            const QRect field(selector->mapTo(display, QPoint()), selector->size());
            const auto context = QStringLiteral("Transport %1, display %2x%3, field %4,%5 %6x%7")
                .arg(mode).arg(display->width()).arg(display->height()).arg(field.x()).arg(field.y())
                .arg(field.width()).arg(field.height());
            QVERIFY2(display->rect().contains(field), qPrintable(context));
        }
    }

    void saturnShiftBanksAndTransportBindingsAreSeparate()
    {
        auto& settings = AppSettings::instance();
        const auto prefix = QStringLiteral("Controller/Andromeda/");
        settings.setValue(prefix + QStringLiteral("Transport"), QStringLiteral("USB"));
        settings.setValue(prefix + QStringLiteral("Binding/2/1/1"), QStringLiteral("legacy-usb"));
        AndromedaPanel panel(nullptr);
        const std::unique_ptr<QWidget> page(panel.createSettings(nullptr));
        page->resize(1020, page->sizeHint().height());
        page->show();
        auto* usb = page->findChild<QWidget*>(QStringLiteral("andromedaRev5f"));
        auto* g2 = page->findChild<QWidget*>(QStringLiteral("andromedaSaturnG2V2"));
        QVERIFY(usb && g2);
        QCOMPARE(panel.binding(2, 1, 1), QStringLiteral("legacy-usb"));
        auto* transport = page->findChild<QComboBox*>(QStringLiteral("andromedaTransport"));
        QVERIFY(transport);
        transport->setCurrentIndex(1);
        QVERIFY(g2->isVisible() && !usb->isVisible());
        QVERIFY(panel.binding(2, 1, 1).isEmpty());

        auto* pb = g2->findChild<QAbstractButton*>(QStringLiteral("andromedaTarget:214"));
        auto* selectors = g2->findChild<QStackedWidget*>(QStringLiteral("andromedaAssignment"));
        QVERIFY(pb && selectors);
        pb->click();
        const auto action = [selectors](int id, int gesture) {
            return selectors->currentWidget()->findChild<QComboBox*>(QStringLiteral("andromedaAction:%1:%2").arg(id).arg(gesture));
        };
        QVERIFY(action(214, 1) && action(227, 2));
        auto* shifted = action(227, 1);
        QVERIFY(shifted);
        QCOMPARE(action(214, 1)->itemText(0), QStringLiteral("Default · Next mode"));
        QVERIFY(shifted->itemText(0).startsWith(QStringLiteral("Default · Select ")));
        QVERIFY(shifted->itemText(0).contains(QStringLiteral("160")));
        const int zoom = shifted->findData(QStringLiteral("zoom.in"));
        QVERIFY(zoom >= 0);
        QVERIFY(QMetaObject::invokeMethod(shifted, "activated", Q_ARG(int, zoom)));
        QCOMPARE(panel.binding(2, 27, 1), QStringLiteral("zoom.in"));
        QVERIFY(panel.binding(2, 14, 1).isEmpty());

        for (const auto& [id, shiftedId, gesture] : {std::tuple{109, 111, -1}, std::tuple{110, 112, 1},
                                                      std::tuple{213, 241, 2}}) {
            auto* knob = g2->findChild<QAbstractButton*>(QStringLiteral("andromedaTarget:%1").arg(id));
            QVERIFY(knob);
            knob->click();
            QVERIFY(action(id, gesture) && action(shiftedId, gesture));
        }
        transport->setCurrentIndex(0);
        QVERIFY(usb->isVisible() && !g2->isVisible());
        QVERIFY(panel.binding(2, 27, 1).isEmpty());
        QCOMPARE(panel.binding(2, 1, 1), QStringLiteral("legacy-usb"));
    }

    void settingsExposeIndependentButtonGestures()
    {
        AndromedaPanel panel(nullptr);
        panel.setRadioAddress({});
        AppSettings::instance().setValue(QStringLiteral("Controller/Andromeda/Transport"), QStringLiteral("USB"));
        const std::unique_ptr<QWidget> page(panel.createSettings(nullptr));
        auto* action = page->findChild<QComboBox*>(QStringLiteral("andromedaAction:245:1"));
        QVERIFY(action);
        QVERIFY(page->findChild<QComboBox*>(QStringLiteral("andromedaAction:245:2")));
        QVERIFY(page->findChild<QComboBox*>(QStringLiteral("andromedaAction:0:-1")));
        const int mapping = action->findData(QStringLiteral("zoom.in"));
        QVERIFY(mapping >= 0);
        QVERIFY(QMetaObject::invokeMethod(action, "activated", Q_ARG(int, mapping)));
        QCOMPARE(panel.binding(2, 45, 1), QStringLiteral("zoom.in"));
        QVERIFY(panel.binding(2, 45, 2).isEmpty());
        QVERIFY(!page->findChild<QCheckBox*>(QStringLiteral("andromedaDiySensors")));
        auto* enable = page->findChild<QCheckBox*>(QStringLiteral("andromedaEnabled"));
        QVERIFY(enable);
        QCOMPARE(page->layout()->itemAt(0)->widget(), enable);
        QCOMPARE(enable->text(), QStringLiteral("Enable controller"));
        auto* transport = page->findChild<QComboBox*>(QStringLiteral("andromedaTransport"));
        QVERIFY(transport);
        transport->setCurrentIndex(1);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Controller/Andromeda/Transport")).toString(),
                 QStringLiteral("TCP"));
        for (auto* button : page->findChildren<QPushButton*>()) { QVERIFY(button->text() != QStringLiteral("Apply")); }
    }


    void defaultEncoderTurnsRespectSliceControlLimits()
    {
        AppSettings& settings = AppSettings::instance();
        settings.setValue(QStringLiteral("Controller/Andromeda/Enabled"), QStringLiteral("False"));
        settings.setValue(QStringLiteral("Controller/Andromeda/Transport"), QStringLiteral("USB"));
        MainWindow window{RemoteStationOptions{}, nullptr, MainWindow::ConnectionStartup::Deferred};
        AndromedaPanel* const panel = window.findChild<AndromedaPanel*>();
        QVERIFY(panel != nullptr);

        RadioModel* const radio = window.radioModel();
        radio->setBoardForTest(HPSDRHW::Saturn);
        radio->configureStreamPool(5, 5, 192000);
        radio->setConnectionStateForTest(ConnectionState::Connected);
        SliceModel* const sliceA = radio->sliceById(radio->addSlice(QStringLiteral("pan-0")));
        SliceModel* const sliceB = radio->sliceById(radio->addSlice(QStringLiteral("pan-0")));
        QVERIFY(sliceA != nullptr);
        QVERIFY(sliceB != nullptr);
        radio->setActiveSlice(1);
        QCOMPARE(radio->activeSlice(), sliceB);

        struct Encoder {
            int number;
            SliceModel* slice;
            void (SliceModel::*set)(int);
            int (SliceModel::*get)() const;
            int interior;
            int min;
            int max;
            int step;
        };
        const std::array encoders{
            Encoder{2, sliceA, &SliceModel::setAgcThreshold, &SliceModel::agcThreshold, -150, -160, 2, 1},
            Encoder{4, sliceB, &SliceModel::setAgcThreshold, &SliceModel::agcThreshold, -150, -160, 2, 1},
            Encoder{9, sliceB, &SliceModel::setRitHz, &SliceModel::ritHz, 0, -10'000, 10'000, 10},
            Encoder{10, sliceB, &SliceModel::setXitHz, &SliceModel::xitHz, 0, -10'000, 10'000, 10},
        };

        HotKeyBindings* const bindings = window.hotKeyBindings();
        bindings->setEnabled(true);
        // Inject signed encoder events where the panel hands them to MainWindow.
        for (const auto& [number, slice, set, get, interior, min, max, step] : encoders) {
            (slice->*set)(interior);
            panel->control(1, number, -1);
            QCOMPARE((slice->*get)(), interior - step);
            panel->control(1, number, 2);
            QCOMPARE((slice->*get)(), interior + step);

            (slice->*set)(min + step);
            panel->control(1, number, -3);
            QCOMPARE((slice->*get)(), min);
            panel->control(1, number, -1);
            QCOMPARE((slice->*get)(), min);
            panel->control(1, number, 2);
            QCOMPARE((slice->*get)(), min + 2 * step);

            (slice->*set)(max - step);
            panel->control(1, number, 3);
            QCOMPARE((slice->*get)(), max);
            panel->control(1, number, 1);
            QCOMPARE((slice->*get)(), max);
            panel->control(1, number, -2);
            QCOMPARE((slice->*get)(), max - 2 * step);
        }

        bindings->setEnabled(false);
        for (const auto& [number, slice, set, get, interior, min, max, step] : encoders) {
            (slice->*set)(interior);
            panel->control(1, number, 1);
            QCOMPARE((slice->*get)(), interior);
        }
    }

    void shiftedBandSelectionUsesTheBandButtonWithTuningLimits()
    {
        AppSettings::instance().setValue(QStringLiteral("Controller/Andromeda/Enabled"), QStringLiteral("False"));
        AppSettings::instance().setValue(QStringLiteral("Controller/Andromeda/Transport"), QStringLiteral("USB"));
        MainWindow window{RemoteStationOptions{}, nullptr, MainWindow::ConnectionStartup::Deferred};
        auto* panel = window.findChild<AndromedaPanel*>();
        QVERIFY(panel);
        auto* radio = window.radioModel();
        radio->setBoardForTest(HPSDRHW::Saturn);
        radio->configureStreamPool(5, 5, 192000);
        radio->setConnectionStateForTest(ConnectionState::Connected);
        auto* slice = radio->sliceById(radio->addSlice(QStringLiteral("pan-0")));
        QVERIFY(slice);
        window.hotKeyBindings()->setEnabled(true);
        slice->setFrequency(14'200'000);
        const bool previousLimit = BandPlanManager::limitTuning();
        const auto restoreLimit = qScopeGuard([previousLimit] { BandPlanManager::setLimitTuning(previousLimit); });
        BandPlanManager::setLimitTuning(true);
        panel->control(2, 29, 1); // Printed SW31: band shift.
        panel->control(2, 29, 0);
        // A saved press wins over the shifted default, even with a repeated
        // down event. Removing the override exposes the normal band button.
        auto& settings = AppSettings::instance();
        const auto binding = QStringLiteral("Controller/Andromeda/Binding/USB/2/36/1");
        const auto previous = settings.value(binding);
        const auto restoreKey = qScopeGuard([&] {
            if (previous.isValid()) { settings.setValue(binding, previous); }
            else { settings.remove(binding); }
        });
        settings.setValue(binding, QStringLiteral("slice.lock"));
        slice->setLocked(false);
        panel->control(2, 36, 1);
        panel->control(2, 36, 1);
        panel->control(2, 36, 0);
        QVERIFY(slice->locked());
        QCOMPARE(slice->frequency(), 14'200'000.0);
        settings.remove(binding);
        panel->control(2, 36, 1);
        panel->control(2, 36, 0);
        QCOMPARE(slice->frequency(), 14'200'000.0);
        slice->setLocked(false);
        panel->control(2, 36, 1); // Shifted 17 m button.
        panel->control(2, 36, 0);
        QCOMPARE(bandFromFrequency(slice->frequency()), Band::Band17m);
    }

    // The panel's Mode form is the Mode menu's own entries at the pointer.
    void theModeFormOffersTheDigitalVoiceModes()
    {
        AppSettings::instance().setValue(QStringLiteral("Controller/Andromeda/Enabled"), QStringLiteral("False"));
        AppSettings::instance().setValue(QStringLiteral("Controller/Andromeda/Transport"), QStringLiteral("USB"));
        MainWindow window{RemoteStationOptions{}, nullptr, MainWindow::ConnectionStartup::Deferred};
        auto* panel = window.findChild<AndromedaPanel*>();
        QVERIFY(panel);
        auto* radio = window.radioModel();
        radio->setBoardForTest(HPSDRHW::Saturn);
        radio->configureStreamPool(5, 5, 192000);
        radio->setConnectionStateForTest(ConnectionState::Connected);
        auto* slice = radio->sliceById(radio->addSlice(QStringLiteral("pan-0")));
        QVERIFY(slice);
        window.hotKeyBindings()->setEnabled(true);
        const std::tuple<QString, DSPMode> modes[] = {{QStringLiteral("NORA V2 (USB)"), DSPMode::NORA2},
                                                      {QStringLiteral("PACE V1 (USB)"), DSPMode::PACE},
                                                      {QStringLiteral("MONDRIAN (USB)"), DSPMode::MONDRIAN}};
        for (const auto& [label, mode] : modes) {
            panel->control(2, 31, 2);  // Held: the mode form.
            panel->control(2, 31, 0);
            auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
            QVERIFY(menu);
            QAction* entry = nullptr;
            for (QAction* action : menu->actions()) {
                if (action->text() == label) { entry = action; }
            }
            QVERIFY(entry && entry->isEnabled());
            QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier, menu->actionGeometry(entry).center());
            QCOMPARE(slice->dspMode(), mode);
            QVERIFY(!QApplication::activePopupWidget());
        }
    }

    void panelCyclesOffsetsAndHonoursTransmitInhibit()
    {
        auto& settings = AppSettings::instance();
        settings.setValue(QStringLiteral("Controller/Andromeda/Enabled"), QStringLiteral("False"));
        settings.setValue(QStringLiteral("Controller/Andromeda/Transport"), QStringLiteral("USB"));
        MainWindow window{RemoteStationOptions{}, nullptr, MainWindow::ConnectionStartup::Deferred};
        auto* panel = window.findChild<AndromedaPanel*>();
        QVERIFY(panel);
        auto* radio = window.radioModel();
        radio->setBoardForTest(HPSDRHW::Saturn);
        radio->configureStreamPool(5, 5, 192000);
        radio->setConnectionStateForTest(ConnectionState::Connected);
        auto* slice = radio->sliceById(radio->addSlice(QStringLiteral("pan-0")));
        QVERIFY(slice);
        window.hotKeyBindings()->setEnabled(true);
        const auto press = [panel](int number) {
            panel->control(2, number, 1);
            panel->control(2, number, 0);
        };
        slice->setRitEnabled(false);
        slice->setXitEnabled(false);
        press(42);
        QVERIFY(slice->ritEnabled() && !slice->xitEnabled());
        press(42);
        QVERIFY(!slice->ritEnabled() && slice->xitEnabled());
        press(42);
        QVERIFY(!slice->ritEnabled() && !slice->xitEnabled());

        // The window uses the test connection state, with no hardware.
        auto* mox = radio->moxController();
        QVERIFY(mox && radio->twoToneController());
        mox->setTxInhibited(true, QStringLiteral("Panel test inhibit"));
        press(21); // RX
        press(21); // VFO
        press(21); // TX
        for (int number : {47, 48, 50, 25, 26, 27}) {
            press(number);
            QVERIFY(!mox->isMox());
            QVERIFY(!radio->isTune());
            QVERIFY(!radio->twoToneController()->isActive());
        }
    }

    void usbDoesNotRequireAnAnanModelOrRadioAssignment()
    {
        auto& settings = AppSettings::instance();
        const auto prefix = QStringLiteral("Controller/Andromeda/");
        settings.setValue(prefix + QStringLiteral("Enabled"), QStringLiteral("True"));
        settings.setValue(prefix + QStringLiteral("Transport"), QStringLiteral("USB"));
        settings.setValue(prefix + QStringLiteral("Radio"), QStringLiteral("previous-radio"));
        settings.setValue(prefix + QStringLiteral("SerialPort"), QString());

        AndromedaPanel panel(nullptr);
        QSignalSpy status(&panel, &AndromedaPanel::statusChanged);
        panel.setRadioAddress({});
        QVERIFY(!status.isEmpty());
#if defined(HAVE_SERIALPORT)
        QCOMPARE(status.last().first().toString(), QStringLiteral("Select the panel serial port"));
#else
        QCOMPARE(status.last().first().toString(),
                 QStringLiteral("SerialPort support is unavailable in this build"));
#endif
    }

    void tcpRegistrationIdentityAndDisconnect_data()
    {
        QTest::addColumn<bool>("sharedPort");
        QTest::newRow("panel") << false;
        QTest::newRow("panel and Ganymede") << true;
    }

    void tcpRegistrationIdentityAndDisconnect()
    {
        QFETCH(bool, sharedPort);
        // Saturn sw_projects/P2_app/GanymedePAControl.c:66,83-90,168-178
        // [@4b0b76f]. The PA controller reports on the same TCP connection.
        const QByteArray otherDevice("ZZZS0301001;ZZGAc6e1f9a4-53b2-47d8-8c0e-2a7b5d14f963;");
        QTcpServer portProbe;
        QVERIFY(portProbe.listen(QHostAddress::LocalHost));
        const quint16 port = portProbe.serverPort();
        portProbe.close();
        auto& settings = AppSettings::instance();
        settings.setValue(QStringLiteral("Controller/Andromeda/Enabled"), QStringLiteral("True"));
        settings.setValue(QStringLiteral("Controller/Andromeda/Transport"), QStringLiteral("TCP"));
        settings.setValue(QStringLiteral("Controller/Andromeda/Radio"), QStringLiteral("previous-radio"));
        settings.setValue(QStringLiteral("Controller/Andromeda/Port"), QString::number(port));

        AndromedaPanel panel(nullptr);
        QSignalSpy controls(&panel, &AndromedaPanel::control);
        QSignalSpy lost(&panel, &AndromedaPanel::panelLost);
        QSignalSpy connected(&panel, &AndromedaPanel::connectedChanged);
        QSignalSpy listening(&panel, &AndromedaPanel::tcpListeningPortChanged);
        panel.setIndicator(8, true);
        panel.setRadioAddress({});
        QCOMPARE(listening.size(), 1);
        QCOMPARE(listening.last().at(0).toUInt(), uint(port));
        QTcpSocket peer;
        peer.connectToHost(QHostAddress::LocalHost, port);
        QTRY_COMPARE(peer.state(), QAbstractSocket::ConnectedState);
        if (sharedPort) {
            peer.write(otherDevice);
        }
        peer.write("ZZZU012;");
        peer.flush();
        QTest::qWait(20);
        QCOMPARE(controls.size(), 0);
        QCOMPARE(connected.size(), 0);
        QCOMPARE(peer.state(), QAbstractSocket::ConnectedState);
        peer.write("ZZZS0501001;ZZGA9f2b6c5a-4d7e-4c3b-9a21-3f8d0e6b12c4;ZZZE");
        peer.flush();
        QTRY_VERIFY(peer.bytesAvailable() > 0);
        QByteArray response = peer.readAll();
        const auto gotIndicator = [&] {
            response += peer.readAll();
            return response.contains("ZZZI071;");
        };
        QTRY_VERIFY(gotIndicator());
        QCOMPARE(connected.size(), 1);
        QVERIFY(connected.at(0).at(0).toBool());
        QVERIFY(response.contains("ZZGA9f2b6c5a-4d7e-4c3b-9a21-3f8d0e6b12c4;"));
        peer.write("513;");
        if (sharedPort) {
            peer.write(otherDevice);
        }
        peer.write("ZZZP451;ZZZP450;");
        peer.flush();
        QTRY_COMPARE(controls.size(), 3);
        QCOMPARE(controls.at(0), (QList<QVariant>{1, 1, -3}));
        QCOMPARE(controls.at(1), (QList<QVariant>{2, 45, 1}));
        QCOMPARE(controls.at(2), (QList<QVariant>{2, 45, 0}));
        peer.disconnectFromHost();
        QTRY_COMPARE(lost.size(), 1);
        QCOMPARE(connected.size(), 2);
        QVERIFY(!connected.at(1).at(0).toBool());
        const std::unique_ptr<QWidget> page(panel.createSettings(nullptr));
        auto* enable = page->findChild<QCheckBox*>(QStringLiteral("andromedaEnabled"));
        QVERIFY(enable && enable->isChecked());
        enable->setChecked(false);
        QCOMPARE(listening.size(), 2);
        QCOMPARE(listening.last().at(0).toUInt(), 0u);
        QVERIFY(portProbe.listen(QHostAddress::LocalHost, port));
        portProbe.close();
        enable->setChecked(true);
        QCOMPARE(listening.size(), 3);
        QCOMPARE(listening.last().at(0).toUInt(), uint(port));
    }
};

QTEST_MAIN(TestAndromedaPanel)
#include "tst_andromeda_panel.moc"
