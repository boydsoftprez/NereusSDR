// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. J.J. Boyd (KG4VCF) with Codex, 2026-12-11.
// Read-only inspection and separate opt-in trims based on WD5Y 5b8117fb2.
#include "AudioToolsDialog.h"
#include "TxEqDialog.h"
#include "models/AudioTools.h"
#include "models/MainPowerMeter.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "core/AppSettings.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/MmioEndpointsDialog.h"
#include <QApplication>
#include <QClipboard>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <cmath>

namespace NereusSDR {
bool AudioToolReceivers::permits(const SliceModel* slice) const
{
    return slice && !slice->isReadOnlyListener() && (!controls || controls(slice));
}

namespace {
using Q = QObject;
QDialog* window(QWidget* owner, const QString& title)
{
    auto* dialog = new QDialog(owner);
    dialog->setWindowTitle(title);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setMinimumWidth(370);
    return dialog;
}
void inspector(QWidget* parent, RadioModel* model, AudioTools* tools, const AudioToolReceivers& receivers)
{
    const QPointer<SliceModel> rx = receivers.selected();
    const int id = rx ? rx->sliceIndex() : -2;
    auto* dlg = window(parent, Q::tr("Audio Chain · Peak levels"));
    if (rx) {
        Q::connect(rx.data(), &QObject::destroyed, dlg, &QWidget::close);
        Q::connect(model, &RadioModel::sliceRemoved, dlg, [dlg, id](int removed) {
            if (removed == id) { dlg->close(); }
        });
    }
    auto* layout = new QVBoxLayout(dlg);
    auto* timer = new QTimer(dlg);
    for (int channel : {id, -1}) {
        if (channel < -1) { continue; }
        const bool tx = channel == -1;
        auto* group = new QLabel(tx ? Q::tr("TX · after each stage") : Q::tr("RX · Slice %1").arg(channel + 1), dlg);
        layout->addWidget(group);
        auto* form = new QFormLayout();
        layout->addLayout(form);
        const QStringList names = tx
            ? QStringList{Q::tr("Microphone"), Q::tr("EQ"), Q::tr("CFC"), Q::tr("Compressor"), Q::tr("Leveler"), Q::tr("ALC")}
            : QStringList{Q::tr("Demodulated"), Q::tr("EQ"), Q::tr("AGC"), Q::tr("After NR"), Q::tr("Output")};
        QList<QLabel*> rows;
        for (const auto& name : names) {
            auto* value = new QLabel(Q::tr("Waiting"), dlg);
            form->addRow(name, value);
            rows.append(value);
        }
        auto* eqLabel = qobject_cast<QLabel*>(form->labelForField(rows.at(1)));
        const auto stamp = std::make_shared<QElapsedTimer>();
        if (tx && model->ownsLocalDsp()) {
            Q::connect(model, &RadioModel::transmitHolderChanged, dlg, [=] {
                if (model->otherDeviceHoldsRefusal().isEmpty()) { return; }
                stamp->invalidate();
                for (auto* row : rows) { row->setText(Q::tr("Idle")); }
            });
        }
        if (!tx) {
            const auto refresh = [=] {
                if (receivers.permits(rx)) { return; }
                stamp->invalidate();
                if (eqLabel) { eqLabel->setText(Q::tr("EQ")); }
                for (auto* row : rows) { row->setText(Q::tr("Slice control required")); }
            };
            Q::connect(rx.data(), &SliceModel::readOnlyListenerChanged, dlg, refresh);
            if (receivers.watchAccess) { receivers.watchAccess(dlg, refresh); }
            refresh();
        }
        Q::connect(tools, &AudioTools::audioFrame, dlg,
            [=](int bound, const QVector<float>&, int, const QVector<double>& data) {
                if (bound != channel || data.size() != rows.size() || !dlg->isVisible()
                    || (!tx && !receivers.permits(rx))) { return; }
                stamp->start();
                const auto& state = model->transmitModel();
                if (!tx && eqLabel) {
                    const auto key = AudioTools::selectedProfile(channel) + QStringLiteral("/Late");
                    const bool late = AppSettings::instance().value(key).toString() == QStringLiteral("True");
                    eqLabel->setText(late ? Q::tr("EQ · after NR") : Q::tr("EQ"));
                }
                for (int i = 0; i < rows.size(); ++i) {
                    const bool off = tx
                        ? ((i == 1 && !state.txEqEnabled()) || (i == 2 && !state.cfcEnabled())
                            || (i == 3 && !state.cpdrOn()) || (i == 4 && !state.txLevelerOn()))
                        : ((i == 1 && !AudioTools::receiveEqActive(*rx))
                            || (i == 2 && rx->agcMode() == AGCMode::Off)
                            || (i == 3 && rx->activeNr() == NrSlot::Off));
                    const double db = data.at(i);
                    rows[i]->setText(off ? Q::tr("Bypassed") : !std::isfinite(db) ? Q::tr("Unavailable") :
                        Q::tr("%1 dBFS%2").arg(db, 0, 'f', 1).arg(db >= 0 ? Q::tr("  OVER") : QString()));
                }
            });
        Q::connect(timer, &QTimer::timeout, tools, [=] {
            if (!dlg->isVisible() || (!tx && !receivers.permits(rx))) { return; }
            if (!stamp->isValid() || stamp->elapsed() > 400) {
                for (auto* row : rows) { row->setText(tx && !model->isTransmitting() ? Q::tr("Idle") : Q::tr("No fresh data")); }
            }
            tools->requestFrame(channel, false, true);
        });
    }
    timer->start(100);
    dlg->show();
}
void guards(QWidget* parent, RadioModel* model, AudioTools* tools)
{
    auto* dlg = window(parent, Q::tr("TX Audio Guards"));
    auto* layout = new QFormLayout(dlg);
    layout->addRow(new QLabel(Q::tr("Temporary audio trims · saved gains stay unchanged"), dlg));
    const QStringList names{Q::tr("Microphone drive"), Q::tr("TX EQ"), Q::tr("CFC"), Q::tr("Compressor")};
    auto* status = new QTimer(dlg);
    status->start(200);
    const auto canEdit = [model, tools] {
        if (model->ownsLocalDsp()) { return model->otherDeviceHoldsRefusal().isEmpty(); }
        return model->isConnected() && !model->isTransmitting()
            && tools->guardReportFresh() && TxEqDialog::settingsPermitted();
    };
    for (int i = 0; i < names.size(); ++i) {
        auto* box = new QCheckBox(names[i], dlg);
        const QString key = AudioTools::guardKey(i);
        box->setChecked(AppSettings::instance().value(key).toString() == QStringLiteral("True"));
        auto* value = new QLabel(dlg);
        const auto update = [=] {
            const QSignalBlocker blocker(box);
            box->setChecked(AppSettings::instance().value(key).toString() == QStringLiteral("True"));
            box->setEnabled(canEdit());
            if (model->ownsLocalDsp()) { box->setToolTip(model->otherDeviceHoldsRefusal()); }
            value->setText(tools->guardReportFresh() ? Q::tr("%1 dB").arg(tools->trim(i), 0, 'f', 1)
                                                      : Q::tr("No fresh data"));
        };
        update();
        Q::connect(model, &RadioModel::transmitHolderChanged, dlg, update);
        Q::connect(tools, &AudioTools::guardChanged, dlg, update);
        Q::connect(status, &QTimer::timeout, dlg, [dlg, update] { if (dlg->isVisible()) { update(); } });
        Q::connect(box, &QCheckBox::toggled, dlg, [=](bool checked) {
            if (canEdit()) {
                AppSettings::instance().setValue(key, checked ? QStringLiteral("True") : QStringLiteral("False"));
            }
        });
        layout->addRow(box, value);
    }
    auto* reset = new QPushButton(Q::tr("Reset temporary trims"), dlg);
    layout->addRow(reset);
    if (model->ownsLocalDsp()) {
        const auto refresh = [=] {
            reset->setEnabled(tools->canRequestGuardReset());
            reset->setToolTip(model->otherDeviceHoldsRefusal());
        };
        refresh();
        Q::connect(model, &RadioModel::transmitHolderChanged, dlg, refresh);
    } else {
        auto* feedback = new QLabel(dlg);
        feedback->setWordWrap(true);
        layout->addRow(feedback);
        reset->setToolTip(Q::tr("Requires current transmit control and fresh readings from a compatible Core."));
        const auto refresh = [=] { reset->setEnabled(tools->canRequestGuardReset()); };
        refresh();
        Q::connect(status, &QTimer::timeout, dlg, [=] {
            if (!dlg->isVisible()) { return; }
            if (!tools->guardReportFresh()) { feedback->clear(); }
            refresh();
            tools->requestFrame(-1, false, true);
        });
        Q::connect(tools, &AudioTools::guardChanged, dlg, refresh);
        auto* clear = new QTimer(feedback);
        clear->setSingleShot(true);
        Q::connect(clear, &QTimer::timeout, feedback, &QLabel::clear);
        Q::connect(tools, &AudioTools::guardResetFinished, dlg, [feedback, clear](bool ok) {
            clear->start(2000);
            feedback->setText(ok ? Q::tr("Temporary trims reset.")
                                 : Q::tr("Reset unconfirmed. Check transmit control and the Core connection."));
        });
    }
    Q::connect(reset, &QPushButton::clicked, tools, &AudioTools::requestGuardReset);
    dlg->show();
}

// Crossed pointers show relative fractions of the labelled scale. Numeric
// watts and SWR always come from the named external source, never RF drive.
class BridgeFace final : public QWidget {
public:
    explicit BridgeFace(QWidget* parent) : QWidget(parent) { setMinimumSize(200, 100); }
    double forward = -1;
    double reflected = -1;
    bool round = false;
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double w = width();
        const double h = height();
        const double peak = std::max(forward, reflected);
        if (peak < 0) { p.drawText(rect(), Qt::AlignCenter, tr("No fresh measurements")); return; }
        const double limit = std::max(1.0, std::pow(10.0, std::ceil(std::log10(std::max(1.0, peak)))));
        const double r = std::min(h * 0.68, w * 0.40);
        const auto draw = [&](bool reverse, double watts, QColor colour) {
            p.save();
            p.translate(w * (round ? 0.50 : reverse ? 0.78 : 0.22), h * 0.83);
            if (reverse) { p.scale(-1, 1); }
            p.rotate(round ? -65 : -8);
            const double span = round ? 130 : 82;
            p.setPen(QPen(palette().text().color(), 1));
            for (int t = 0; t <= 10; ++t) {
                p.save();
                p.rotate(t * span / 10);
                p.drawLine(QPointF(0, -r), QPointF(0, -r + (t % 5 == 0 ? 10 : 5)));
                p.restore();
            }
            p.rotate(span * watts / limit);
            p.setPen(QPen(colour, 2.4));
            p.drawLine(QPointF(), QPointF(0, -r));
            p.restore();
        };
        draw(false, forward, QColor("#27c7b7"));
        draw(true, reflected, QColor("#eb954a"));
        p.drawText(rect(), Qt::AlignHCenter | Qt::AlignBottom, tr("0 – %1 W").arg(limit));
    }
};
QWidget* bridge(QWidget* owner, RadioModel* model, bool live)
{
    auto* panel = new QWidget(owner);
    auto* layout = new QVBoxLayout(panel);
    auto* header = new QHBoxLayout();
    auto* devices = new QComboBox(panel);
    auto* sensor = new QSpinBox(panel);
    sensor->setRange(1, 4);
    sensor->setPrefix(Q::tr("Sensor "));
    auto* round = new QCheckBox(Q::tr("Round"), panel);
    header->addWidget(devices, 1);
    header->addWidget(sensor);
    header->addWidget(round);
    layout->addLayout(header);
    auto* face = new BridgeFace(panel);
    layout->addWidget(face, 1);
    auto* reading = new QLabel(Q::tr("Select a WaveNode MMIO source"), panel);
    reading->setWordWrap(true);
    layout->addWidget(reading);
    if (!live) { return panel; }
    // The meter editor accepts the station UUID even when the provider
    // is attached to another computer and has no local four-character ID.
    devices->setContextMenuPolicy(Qt::ActionsContextMenu);
    auto* copy = devices->addAction(Q::tr("Copy MMIO source UUID"));
    copy->setEnabled(false);
    Q::connect(copy, &QAction::triggered, devices, [devices] {
        const QUuid id(devices->currentData().toString());
        if (!id.isNull()) { QApplication::clipboard()->setText(id.toString(QUuid::WithoutBraces)); }
    });
    const auto describe = [devices, copy, sensor] {
        const QUuid id(devices->currentData().toString());
        copy->setEnabled(!id.isNull());
        devices->setToolTip(id.isNull() ? Q::tr("Waiting for a WaveNode provider")
            : Q::tr("Right-click to copy the MMIO source UUID. Use fwdpwr%1, refpwr%1 or swr%1 in a container meter.")
                .arg(sensor->value()));
    };
    Q::connect(devices, &QComboBox::currentIndexChanged, devices, describe);
    Q::connect(sensor, &QSpinBox::valueChanged, devices, describe);
    describe();
    auto* timer = new QTimer(panel);
    Q::connect(timer, &QTimer::timeout, panel, [=] {
        if (!panel->isVisible()) { return; }
        auto* tools = model->findChild<AudioTools*>();
        if (!tools) { return; }
        const auto sources = tools->waveNode(sensor->value());
        for (const auto& guid : sources.keys()) {
            if (QUuid(guid).isNull()) { continue; }
            const int index = devices->findData(guid);
            const auto name = sources.value(guid).toObject().value("name").toString();
            const QString label = name.isEmpty() ? guid : name;
            if (index < 0) { devices->addItem(label, guid); }
            else if (devices->itemText(index) != label) { devices->setItemText(index, label); }
        }
        const auto source = sources.value(devices->currentData().toString()).toObject();
        const double f = source.value("fwdpwr").toDouble(-1);
        const double r = source.value("refpwr").toDouble(-1);
        const double s = source.value("swr").toDouble(-1);
        face->round = round->isChecked();
        face->forward = r < 0 ? -1 : f;
        face->reflected = f < 0 ? -1 : r;
        face->update();
        reading->setText(source.isEmpty() ? Q::tr("Waiting for a compatible MMIO source on the Core") :
            f < 0 || r < 0 ? Q::tr("MMIO · missing or stale forward / reflected power") :
            Q::tr("MMIO · live   FWD %1 W   REF %2 W   SWR %3").arg(f, 0, 'f', 1).arg(r, 0, 'f', 1)
                .arg(s >= 1 ? QString::number(s, 'f', 2) : Q::tr("unavailable")));
        if (auto* meter = model->mainPowerMeter()) {
            const auto report = devices->currentIndex() < 0 ? QString()
                : Q::tr("WaveNode · %1 · %2 · %3")
                    .arg(devices->currentText(), sensor->text(), reading->text());
            meter->setWaveNodeReport(panel, report);
        }
    });
    timer->start(200);
    return panel;
}
}
void registerWaveNode(ContainerContentRegistry& registry, RadioModel* radio)
{
    const QString type = QStringLiteral("meter.waveNodePanel");
    registry.registerWidgetFactory(type, {type, QStringLiteral("WaveNode"), false, true, {}},
        [radio](const ContentEntry&, QWidget* parent, ContentRenderMode mode) {
            return bridge(parent, radio, mode == ContentRenderMode::Live);
        });
}
void registerAudioTools(QMenu* menu, RadioModel* radio, QWidget* parent, AudioToolReceivers receivers)
{
    if (!radio) { return; }
    auto* tools = radio->findChild<AudioTools*>();
    if (!tools) { return; }
    if (!receivers.selected) { receivers.selected = [radio] { return radio->activeSlice(); }; }
    menu->addAction(Q::tr("RX Equalizer…"), parent, [=] {
        auto* slice = receivers.selected();
        if (!slice) { return; }
        const QString name = QStringLiteral("RxEqDialog%1").arg(slice->sliceIndex());
        auto* dlg = parent->findChild<TxEqDialog*>(name);
        if (!dlg) { dlg = new TxEqDialog(radio, parent, slice, receivers); dlg->setObjectName(name); }
        dlg->show();
        dlg->raise();
    });
    menu->addAction(Q::tr("Audio Chain…"), parent, [=] { inspector(parent, radio, tools, receivers); });
    menu->addAction(Q::tr("TX Audio Guards…"), parent, [=] { guards(parent, radio, tools); });
    // Draft previews never edit a live source. This dialog changes only
    // the desktop's own providers and cannot configure a remote Core.
    if (radio->ownsLocalDsp()) {
        menu->addAction(Q::tr("Meter Data Sources (MMIO)…"), parent, [parent] {
            auto* dialog = parent->findChild<MmioEndpointsDialog*>(QString(), Qt::FindDirectChildrenOnly);
            if (!dialog) {
                dialog = new MmioEndpointsDialog(parent);
                dialog->setAttribute(Qt::WA_DeleteOnClose);
            }
            dialog->show();
            dialog->raise();
            dialog->activateWindow();
        });
    }
    menu->addAction(Q::tr("WaveNode…"), parent, [=] {
        auto* dlg = window(parent, Q::tr("WaveNode"));
        auto* layout = new QVBoxLayout(dlg);
        layout->addWidget(bridge(dlg, radio, true));
        dlg->resize(470, 300);
        dlg->show();
    });
}
}
