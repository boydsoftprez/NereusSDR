// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. The accessory bars remain in their own files.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include "HfAutoPanel.h"
#include "core/accessories/HfAutoControl.h"
#include "core/accessories/HfAutoMonitor.h"
#include "gui/applets/AccessoryReadouts.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/hotkeys/devices/DeviceInput.h"
#include "gui/instruments/BarInstrument.h"

#include <QComboBox>
#include <QCheckBox>
#include <QDialog>
#include <QFileDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

namespace NereusSDR {
namespace {
using Source = HfAutoMonitor::Source;
using Mode = HfAutoReport::Mode;
using Q = QObject;

QString description(const HfAutoReport& report)
{
    switch (report.mode) {
    case Mode::Startup: return Q::tr("Starting up");
    case Mode::Setup: return Q::tr("Setup");
    case Mode::Unknown: return Q::tr("Unsupported tuner mode");
    case Mode::Auto:
    case Mode::Manual:
    case Mode::Bypass: break;
    }
    const QString mode = report.mode == Mode::Auto ? Q::tr("Auto")
        : report.mode == Mode::Manual ? Q::tr("Manual") : Q::tr("Bypass");
    const QString frequency = report.frequencyKhz > 0
        ? Q::tr("%1 MHz").arg(report.frequencyKhz / 1000.0, 0, 'f', 3) : QStringLiteral("–");
    const QString antenna = report.antenna > 0 ? Q::tr("ANT %1").arg(report.antenna) : QStringLiteral("–");
    return Q::tr("%1 · %2 · %3").arg(mode, frequency, antenna);
}

QString statusText(const HfAutoMonitor& monitor)
{
    QString text;
    switch (monitor.source()) {
    case Source::Idle: return Q::tr("HF-Auto · stopped");
    case Source::Core: text = Q::tr("Core"); break;
    case Source::Desktop: text = Q::tr("This computer · %1").arg(monitor.port()); break;
    case Source::Replay: text = Q::tr("Replay · recorded data"); break;
    case Source::Demo: text = Q::tr("Demo · synthetic data"); break;
    }
    const qint64 age = monitor.age();
    if (age < 0) {
        text += Q::tr(" · waiting for a valid report");
    } else if (age >= HfAutoStream::kFreshMs) {
        text += Q::tr(" · stale");
    } else {
        text += Q::tr(" · report age %1 ms").arg(age);
    }
    if (monitor.rejected()) {
        text += Q::tr(" · bad checksums %1").arg(monitor.rejected());
    }
    return text;
}

void addControls(QVBoxLayout* layout, QPointer<HfAutoMonitor> input, QTimer* timer)
{
    auto* panel = layout->parentWidget();
    auto* row = new QHBoxLayout;
    auto* choices = new QComboBox(panel);
    choices->setAccessibleName(Q::tr("HF-Auto source"));
    choices->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto* refresh = new QPushButton(Q::tr("Refresh"), panel);
    auto* start = new QPushButton(Q::tr("Start"), panel);
    auto* stop = new QPushButton(Q::tr("Stop"), panel);
    row->addWidget(choices, 1);
    row->addWidget(refresh);
    row->addWidget(start);
    row->addWidget(stop);
    layout->addLayout(row);

    auto* files = new QHBoxLayout;
    auto* capture = new QPushButton(Q::tr("Capture…"), panel);
    auto* replay = new QPushButton(Q::tr("Replay…"), panel);
    auto* demo = new QPushButton(Q::tr("Demo"), panel);
    capture->setToolTip(Q::tr("Record the incoming serial bytes from this computer for up to 10 minutes or 1 MiB."));
    demo->setToolTip(Q::tr("Show simulated readings, a damaged report, a gap and recovery. No port is opened."));
    files->addWidget(capture);
    files->addWidget(replay);
    files->addWidget(demo);
    layout->addLayout(files);

    const auto populate = [choices, input] {
        if (!input) { return; }
        const QString previous = choices->currentData().toString();
        choices->clear();
        choices->addItem(Q::tr("Choose an input"));
        choices->addItem(input->coreOffered() ? Q::tr("Core · HF-Auto") : Q::tr("Core · unavailable"));
#ifdef HAVE_SERIALPORT
        if (DeviceInput::realDevicesAllowed()) {
            for (const auto& port : HfAutoMonitor::ports()) {
                choices->addItem(Q::tr("This computer · %1").arg(port), port);
            }
        }
#else
        choices->setItemText(0, Q::tr("No desktop serial support"));
#endif
        if (!previous.isEmpty()) {
            choices->setCurrentIndex(qMax(0, choices->findData(previous)));
        }
    };
    const auto update = [=] {
        if (!input || !panel->isVisible()) { return; }
        const bool idle = input->source() == Source::Idle;
        const QString core = input->coreOffered() ? Q::tr("Core · HF-Auto") : Q::tr("Core · unavailable");
        if (choices->itemText(1) != core) { choices->setItemText(1, core); }
        choices->setEnabled(idle);
        refresh->setEnabled(idle);
        start->setEnabled(idle && ((choices->currentIndex() == 1 && input->coreOffered())
                                   || choices->currentIndex() > 1));
        stop->setEnabled(!idle);
        capture->setEnabled(input->source() == Source::Desktop);
        capture->setText(input->capturing() ? Q::tr("Finish capture") : Q::tr("Capture…"));
        replay->setEnabled(idle);
        demo->setEnabled(idle);
    };
    populate();
    start->setEnabled(false);
    stop->setEnabled(false);
    capture->setEnabled(false);
    Q::connect(timer, &QTimer::timeout, panel, update);
    Q::connect(choices, &QComboBox::currentIndexChanged, panel, update);
    Q::connect(refresh, &QPushButton::clicked, panel, populate);
    Q::connect(start, &QPushButton::clicked, panel, [=] {
        if (!input) { return; }
        if (choices->currentIndex() == 1) {
            input->chooseCore();
        } else if (DeviceInput::realDevicesAllowed() && choices->currentIndex() > 1) {
            input->openSerial(choices->currentData().toString());
        }
        update();
    });
    Q::connect(stop, &QPushButton::clicked, input, &HfAutoMonitor::stop);
    Q::connect(demo, &QPushButton::clicked, input, &HfAutoMonitor::demo);
    Q::connect(capture, &QPushButton::clicked, panel, [=] {
        if (!input) { return; }
        if (input->capturing()) {
            input->finishCapture();
            return;
        }
        const QPointer<HfAutoMonitor> guard = input;
        const QString path = QFileDialog::getSaveFileName(
            panel, Q::tr("Record HF-Auto serial bytes"), QStringLiteral("HF-Auto.hfa"),
            Q::tr("HF-Auto captures (*.hfa)"));
        if (guard && !path.isEmpty()) { guard->startCapture(path); }
    });
    Q::connect(replay, &QPushButton::clicked, panel, [=] {
        const QPointer<HfAutoMonitor> guard = input;
        const QString path = QFileDialog::getOpenFileName(
            panel, Q::tr("Replay HF-Auto capture"), {}, Q::tr("HF-Auto captures (*.hfa)"));
        if (guard && !path.isEmpty()) { guard->replayFile(path); }
    });
}

// The tuner's buttons. What the tuner did shows above, from its own reports.
QWidget* controlBox(QPointer<HfAutoMonitor> input, QTimer* timer, QWidget* parent)
{
    using Command = HfAutoControl::Command;
    auto* box = new QGroupBox(Q::tr("Tuner control"), parent);
    auto* layout = new QVBoxLayout(box);
    auto* allow = new QCheckBox(Q::tr("Allow control"), box);
    allow->setObjectName(QStringLiteral("hfAutoAllow"));
    layout->addWidget(allow);

    auto* row = new QHBoxLayout;
    QList<QPushButton*> buttons;
    const auto add = [&](QBoxLayout* into, const QString& text, const QString& name, Command command) {
        auto* button = new QPushButton(text, box);
        button->setObjectName(name);
        into->addWidget(button);
        Q::connect(button, &QPushButton::clicked, box, [input, command] {
            if (input) { input->control()->send(command); }
        });
        return button;
    };
    buttons << add(row, Q::tr("Auto"), QStringLiteral("hfAutoAuto"), Command::Auto)
            << add(row, Q::tr("Bypass"), QStringLiteral("hfAutoBypass"), Command::Bypass)
            << add(row, Q::tr("ANT 1"), QStringLiteral("hfAutoAnt1"), Command::Antenna1)
            << add(row, Q::tr("ANT 2"), QStringLiteral("hfAutoAnt2"), Command::Antenna2)
            << add(row, Q::tr("ANT 3"), QStringLiteral("hfAutoAnt3"), Command::Antenna3);
    layout->addLayout(row);
    auto* frequency = add(layout, Q::tr("Set to my transmit frequency"), QStringLiteral("hfAutoSetFrequency"),
                          Command::SetFrequency);
    auto* follow = new QCheckBox(Q::tr("Follow my transmit frequency"), box);
    follow->setObjectName(QStringLiteral("hfAutoFollow"));
    layout->addWidget(follow);
    auto* status = new QLabel(box);
    status->setObjectName(QStringLiteral("hfAutoControlStatus"));
    status->setTextFormat(Qt::PlainText);
    status->setWordWrap(true);
    layout->addWidget(status);
    auto* untried = new QLabel(Q::tr("These buttons have not been tried on a real tuner. Check the tuner's own "
                                     "display. Only one program can use the tuner's cable at a time."), box);
    untried->setObjectName(QStringLiteral("hfAutoUntried"));
    untried->setWordWrap(true);
    layout->addWidget(untried);

    const auto draw = [=] {
        if (!input) { return; }
        const auto view = input->control()->view();
        const auto usable = [](QWidget* control, const QString& refusal, const QString& tip) {
            control->setEnabled(refusal.isEmpty());
            control->setToolTip(refusal.isEmpty() ? tip : refusal);
        };
        const QSignalBlocker allowBlocker(allow);
        const QSignalBlocker followBlocker(follow);
        allow->setChecked(view.allowed);
        usable(allow, view.allowRefusal,
               Q::tr("Let NereusSDR send commands to this tuner. While off, it only reads."));
        for (auto* button : buttons) { usable(button, view.refusal, {}); }
        usable(frequency, view.frequencyRefusal, Q::tr("Send the frequency you transmit on, once."));
        follow->setChecked(view.following);
        usable(follow, !view.allowRefusal.isEmpty() ? view.allowRefusal
                   : view.allowed ? QString() : Q::tr("Turn on Allow control first."),
               Q::tr("Send your transmit frequency each time you stop tuning. Never sent while transmitting."));
        // Say why the buttons are gray without a hover.
        status->setText(!view.status.isEmpty() ? view.status : view.refusal);
    };
    Q::connect(allow, &QCheckBox::toggled, box, [=](bool on) {
        if (input) { input->control()->setAllowed(on); }
        draw();
    });
    Q::connect(follow, &QCheckBox::toggled, box, [=](bool on) {
        if (input) { input->control()->setFollowing(on); }
        draw();
    });
    Q::connect(timer, &QTimer::timeout, box, [=] {
        if (box->isVisible()) { draw(); }
    });
    draw();
    return box;
}
} // namespace

QWidget* hfAutoPanel(HfAutoMonitor* monitor, bool controls, QWidget* parent)
{
    auto* panel = new QWidget(parent);
    auto* layout = new QVBoxLayout(panel);
    auto* heading = new QLabel(Q::tr("HF-Auto"), panel);
    heading->setWordWrap(true);
    layout->addWidget(heading);
    auto* state = new QLabel(panel);
    state->setObjectName(QStringLiteral("hfAutoStatus"));
    state->setWordWrap(true);
    state->setTextFormat(Qt::PlainText);
    layout->addWidget(state);
    auto* data = new QLabel(panel);
    data->setObjectName(QStringLiteral("hfAutoMode"));
    data->setWordWrap(true);
    layout->addWidget(data);

    // The meter shows only the unambiguous low byte. This 0–256 scale is a
    // display choice and has no safety limit or radio drive binding.
    auto powerScale = AccessoryReadouts::forwardPower(256, 256);
    powerScale.threshold.reset();
    auto* power = AccessoryReadouts::makeLargeBar(powerScale, Q::tr("Power"), panel);
    power->setObjectName(QStringLiteral("hfAutoPower"));
    // The large watts stand clear of the scale's numbers above them.
    constexpr int kPowerReadoutGapPx = 6;
    power->setFixedHeight(power->sizeHint().height() + kPowerReadoutGapPx);
    auto* swr = AccessoryReadouts::makeSlimBar(AccessoryReadouts::swr(), AccessoryReadouts::swrName(), panel);
    swr->setObjectName(QStringLiteral("hfAutoSwr"));
    layout->addWidget(power);
    layout->addWidget(swr);
    auto* note = new QLabel(panel);
    note->setObjectName(QStringLiteral("hfAutoNote"));
    note->setWordWrap(true);
    note->setTextFormat(Qt::PlainText);
    if (controls) {
        // Room for a two line message, so it never squeezes the text below.
        note->setMinimumHeight(2 * note->fontMetrics().lineSpacing() + 4);
    }
    layout->addWidget(note);
    if (!monitor) {
        state->setText(Q::tr("Preview · no input"));
        return panel;
    }
    const QPointer<HfAutoMonitor> input(monitor);
    auto* timer = new QTimer(panel);
    if (controls) {
        addControls(layout, input, timer);
        auto* help = new QLabel(Q::tr("The tuner can hold its last peak power and SWR. Check the tuner display. "
                                     "Power above 255 W and uncertain readings stay blank. Stop releases the input."), panel);
        help->setWordWrap(true);
        layout->addWidget(help);
        layout->addWidget(controlBox(input, timer, panel));
    }
    const auto draw = [=] {
        if (!input || !panel->isVisible()) { return; }
        input->poll();
        heading->setText(input->control()->view().allowed ? Q::tr("HF-Auto") : Q::tr("HF-Auto · read only"));
        const auto report = input->report();
        state->setText(statusText(*input));
        data->setText(report ? description(*report) : QStringLiteral("–"));
        if (report && report->watts) {
            power->setValue(*report->watts);
        } else {
            power->clearValue();
        }
        if (report && report->swr) {
            swr->setValue(*report->swr);
        } else {
            swr->clearValue();
        }
        QString detail = input->error();
        if (detail.isEmpty() && input->capturing()) {
            detail = Q::tr("Recording serial bytes on this computer");
        } else if (detail.isEmpty() && input->source() == Source::Idle && !controls) {
            detail = Q::tr("Choose an input in Tools → HF-Auto");
        } else if (detail.isEmpty() && report
                   && (report->mode == Mode::Auto || report->mode == Mode::Manual)) {
            if (!report->watts) {
                detail = Q::tr("Power field unverified");
            } else if (*report->watts == 0) {
                detail = Q::tr("No power reported · SWR hidden");
            } else if (!report->swr) {
                detail = Q::tr("SWR field unavailable");
            }
        } else if (detail.isEmpty() && report && report->mode == Mode::Bypass) {
            detail = Q::tr("Power and SWR are not shown in bypass");
        }
        note->setText(detail);
    };
    Q::connect(input, &QObject::destroyed, panel, [=] {
        timer->stop();
        panel->setEnabled(false);
        data->clear();
        power->clearValue();
        swr->clearValue();
        state->setText(Q::tr("Input disconnected"));
        note->clear();
    });
    Q::connect(timer, &QTimer::timeout, panel, draw);
    timer->start(100);
    return panel;
}

void registerHfAutoTools(QMenu* menu, HfAutoMonitor* monitor, QWidget* parent)
{
    if (!monitor) { return; }
    menu->addAction(Q::tr("HF-Auto…"), monitor, [=] {
        const QString name = QStringLiteral("hfAutoDialog");
        auto* dialog = parent->findChild<QDialog*>(name);
        if (!dialog) {
            dialog = new QDialog(parent);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            dialog->setObjectName(name);
            dialog->setWindowTitle(Q::tr("HF-Auto"));
            auto* layout = new QVBoxLayout(dialog);
            layout->addWidget(hfAutoPanel(monitor, true, dialog));
            dialog->resize(480, dialog->sizeHint().height());
            Q::connect(dialog, &QDialog::finished, monitor, &HfAutoMonitor::finishCapture);
        }
        dialog->show();
        dialog->raise();
    });
}

void registerHfAutoMeter(ContainerContentRegistry& registry, HfAutoMonitor* monitor)
{
    const QPointer<HfAutoMonitor> input(monitor);
    const QString type = QStringLiteral("meter.hfAuto");
    registry.registerWidgetFactory(type, {type, QStringLiteral("HF-Auto"), false, true, {}},
        [input](const ContentEntry&, QWidget* parent, ContentRenderMode mode) {
            return hfAutoPanel(mode == ContentRenderMode::Live ? input.data() : nullptr, false, parent);
        });
    registry.setNewEntryCanvasSize(type, [](const ContentEntry&) { return QSize(360, 260); });
}
} // namespace NereusSDR
