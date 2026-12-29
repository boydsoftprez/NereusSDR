// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original accessory view.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include "WaveNodeUsbPanel.h"

#include "core/accessories/WaveNodeUsb.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

namespace NereusSDR {
namespace {
using Q = QObject;
constexpr int kDrawMs = 200;

void fill(QComboBox* list, const WaveNodeUsb::View& view)
{
    if (list->view()->isVisible()) { return; }
    QStringList devices{QString()};
    devices += view.devices;
    if (!devices.contains(view.device)) { devices.append(view.device); }
    QStringList shown;
    for (int index = 0; index < list->count(); ++index) { shown.append(list->itemData(index).toString()); }
    const QSignalBlocker blocker(list);
    if (shown != devices) {
        list->clear();
        for (const auto& device : devices) {
            list->addItem(device.isEmpty() ? Q::tr("Off") : WaveNodeUsb::deviceLabel(device), device);
        }
    }
    list->setCurrentIndex(list->findData(view.device));
}

void setUsable(QWidget* control, bool usable, const QString& usableTip, const QString& reason)
{
    control->setEnabled(usable);
    control->setToolTip(usable ? usableTip : reason);
}
} // namespace

QWidget* waveNodeUsbPanel(WaveNodeUsb* monitor, bool remoteWindow, QWidget* parent)
{
    auto* panel = new QGroupBox(Q::tr("USB meter · read only"), parent);
    auto* layout = new QVBoxLayout(panel);
    auto* row = new QHBoxLayout;
    auto* place = new QComboBox(panel);
    place->setObjectName(QStringLiteral("waveNodePlace"));
    place->setAccessibleName(Q::tr("Where the WaveNode is plugged in"));
    if (remoteWindow) { place->addItem(Q::tr("Core"), true); }
    place->addItem(Q::tr("This computer"), false);
    setUsable(place, remoteWindow, Q::tr("Where the WaveNode is plugged in"),
              Q::tr("The radio runs in this window, so the meter is on this computer."));
    auto* list = new QComboBox(panel);
    list->setObjectName(QStringLiteral("waveNodeDevice"));
    list->setAccessibleName(Q::tr("USB meter"));
    list->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto* refresh = new QPushButton(Q::tr("Refresh"), panel);
    refresh->setObjectName(QStringLiteral("waveNodeRefresh"));
    row->addWidget(place);
    row->addWidget(list, 1);
    row->addWidget(refresh);
    layout->addLayout(row);

    auto* status = new QLabel(panel);
    status->setObjectName(QStringLiteral("waveNodeUsbStatus"));
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    layout->addWidget(status);

    auto* files = new QHBoxLayout;
    auto* capture = new QPushButton(Q::tr("Capture…"), panel);
    capture->setObjectName(QStringLiteral("waveNodeCapture"));
    auto* replay = new QPushButton(Q::tr("Replay…"), panel);
    replay->setObjectName(QStringLiteral("waveNodeReplay"));
    files->addWidget(capture);
    files->addWidget(replay);
    files->addStretch(1);
    layout->addLayout(files);

    const QPointer<WaveNodeUsb> input(monitor);
    const auto draw = [=] {
        const bool onCore = place->currentData().toBool();
        if (!input) {
            for (QWidget* control : {static_cast<QWidget*>(list), static_cast<QWidget*>(refresh),
                                     static_cast<QWidget*>(capture), static_cast<QWidget*>(replay)}) {
                control->setEnabled(false);
            }
            return;
        }
        const auto view = input->view(onCore);
        const bool usable = input->available(onCore);
        fill(list, view);
        setUsable(list, usable, Q::tr("The meter to read. NereusSDR never sends anything to it."), view.status);
        setUsable(refresh, usable, Q::tr("Look for meters again"), view.status);
        const bool capturing = input->capturing();
        capture->setText(capturing ? Q::tr("Finish capture") : Q::tr("Capture…"));
        setUsable(capture, capturing || (!onCore && input->reading()),
                  Q::tr("Record what the meter sends, for up to 10 minutes or 1 MiB."),
                  onCore ? Q::tr("Record on the computer the meter is plugged into.")
                         : Q::tr("Choose a meter first."));
        replay->setText(input->replaying() ? Q::tr("Stop replay") : Q::tr("Replay…"));
        replay->setToolTip(Q::tr("Show the readings from a saved capture. Pick Replay in the list above."));
        QString text = view.status;
        if (capturing) { text += QLatin1Char('\n') + Q::tr("Recording what the meter sends."); }
        if (!input->error().isEmpty()) { text += QLatin1Char('\n') + input->error(); }
        status->setText(text);
    };
    Q::connect(place, &QComboBox::currentIndexChanged, panel, [=] {
        if (input) { input->scan(place->currentData().toBool()); }
        draw();
    });
    Q::connect(list, &QComboBox::activated, panel, [=] {
        if (input) { input->select(place->currentData().toBool(), list->currentData().toString()); }
        draw();
    });
    Q::connect(refresh, &QPushButton::clicked, panel, [=] {
        if (input) { input->scan(place->currentData().toBool()); }
    });
    Q::connect(capture, &QPushButton::clicked, panel, [=] {
        if (!input) { return; }
        if (input->capturing()) {
            input->finishCapture();
            draw();
            return;
        }
        const QString path = QFileDialog::getSaveFileName(
            panel, Q::tr("Record WaveNode readings"), QStringLiteral("WaveNode.wvn"),
            Q::tr("WaveNode captures (*.wvn)"));
        if (input && !path.isEmpty()) { input->startCapture(path); }
    });
    Q::connect(replay, &QPushButton::clicked, panel, [=] {
        if (!input) { return; }
        if (input->replaying()) {
            input->stopReplay();
            draw();
            return;
        }
        const QString path = QFileDialog::getOpenFileName(
            panel, Q::tr("Replay WaveNode capture"), {}, Q::tr("WaveNode captures (*.wvn)"));
        if (input && !path.isEmpty()) { input->replayFile(path); }
    });
    auto* timer = new QTimer(panel);
    Q::connect(timer, &QTimer::timeout, panel, [=] {
        if (!panel->isVisible()) { return; }
        if (input && place->currentData().toBool()) { input->pollCore(); }
        draw();
    });
    timer->start(kDrawMs);
    if (input) { input->scan(place->currentData().toBool()); }
    draw();
    return panel;
}
} // namespace NereusSDR
