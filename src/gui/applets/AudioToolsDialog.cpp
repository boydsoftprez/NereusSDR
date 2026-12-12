// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. J.J. Boyd (KG4VCF) with Codex, 2026-12-11.
// Read-only inspection and separate opt-in trims based on WD5Y 5b8117fb2.
#include "AudioToolsDialog.h"
#include "TxEqDialog.h"
#include "models/AudioTools.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "core/AppSettings.h"
#include "core/mmio/ExternalVariableEngine.h"
#include "core/mmio/MmioEndpoint.h"
#include "gui/containers/ContainerContentRegistry.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <cmath>

namespace NereusSDR {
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
void inspector(QWidget* parent, RadioModel* model, AudioTools* tools)
{
    auto* rx = model->activeSlice();
    const int id = rx ? rx->sliceIndex() : -2;
    auto* dlg = window(parent, Q::tr("Audio Chain · Peak levels"));
    if (rx) { Q::connect(rx, &QObject::destroyed, dlg, &QWidget::close); }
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
        const auto stamp = std::make_shared<QElapsedTimer>();
        Q::connect(tools, &AudioTools::audioFrame, dlg,
            [=](int bound, const QVector<float>&, int, const QVector<double>& data) {
                if (bound != channel || data.size() != rows.size() || !dlg->isVisible()) { return; }
                stamp->start();
                const auto& state = model->transmitModel();
                for (int i = 0; i < rows.size(); ++i) {
                    const bool off = tx && ((i == 1 && !state.txEqEnabled()) || (i == 2 && !state.cfcEnabled())
                        || (i == 3 && !state.cpdrOn()));
                    const double db = data.at(i);
                    rows[i]->setText(off ? Q::tr("Bypassed") : !std::isfinite(db) ? Q::tr("Unavailable") :
                        Q::tr("%1 dBFS%2").arg(db, 0, 'f', 1).arg(db >= 0 ? Q::tr("  OVER") : QString()));
                }
            });
        Q::connect(timer, &QTimer::timeout, tools, [=] {
            if (!dlg->isVisible()) { return; }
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
    for (int i = 0; i < names.size(); ++i) {
        auto* box = new QCheckBox(names[i], dlg);
        const QString key = AudioTools::guardKey(i);
        box->setChecked(AppSettings::instance().value(key).toString() == QStringLiteral("True"));
        auto* value = new QLabel(dlg);
        const auto update = [=] {
            const bool allowed = model->ownsLocalDsp() || TxEqDialog::settingsPermitted();
            box->setEnabled(allowed);
            value->setText(Q::tr("%1 dB").arg(tools->trim(i), 0, 'f', 1));
        };
        update();
        Q::connect(tools, &AudioTools::guardChanged, dlg, update);
        Q::connect(box, &QCheckBox::toggled, dlg, [=](bool checked) {
            if (model->ownsLocalDsp() || TxEqDialog::settingsPermitted()) {
                AppSettings::instance().setValue(key, checked ? QStringLiteral("True") : QStringLiteral("False"));
            }
        });
        layout->addRow(box, value);
    }
    auto* reset = new QPushButton(Q::tr("Reset temporary trims"), dlg);
    reset->setEnabled(model->ownsLocalDsp());
    Q::connect(reset, &QPushButton::clicked, tools, &AudioTools::resetGuards);
    layout->addRow(reset);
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
    auto* timer = new QTimer(panel);
    Q::connect(timer, &QTimer::timeout, panel, [=] {
        if (!panel->isVisible()) { return; }
        if (!model->ownsLocalDsp()) { reading->setText(Q::tr("No Core provider available")); return; }
        auto& engine = ExternalVariableEngine::instance();
        const auto endpoints = engine.endpoints();
        for (auto* endpoint : endpoints) {
            if (devices->findData(endpoint->guid()) < 0) { devices->addItem(endpoint->name(), endpoint->guid()); }
        }
        auto* source = engine.endpoint(devices->currentData().toUuid());
        const auto measurement = [=](const QString& key) {
            if (!source) { return -1.0; }
            const QString variable = key + QString::number(sensor->value());
            const auto updated = source->lastUpdate(variable);
            bool ok = false;
            const double v = source->valueForName(variable).toDouble(&ok);
            const auto age = updated.msecsTo(QDateTime::currentDateTimeUtc());
            return updated.isValid() && age >= 0 && age <= 2000 && ok && std::isfinite(v) && v >= 0 ? v : -1.0;
        };
        // Provider identifiers from WD5Y WaveNodeApplet.cpp @5b8117fb2.
        const double f = measurement(QStringLiteral("fwdpwr"));
        const double r = measurement(QStringLiteral("refpwr"));
        const double s = measurement(QStringLiteral("swr"));
        face->round = round->isChecked();
        face->forward = r < 0 ? -1 : f;
        face->reflected = f < 0 ? -1 : r;
        face->update();
        reading->setText(!source ? Q::tr("Configure an external MMIO provider") :
            f < 0 || r < 0 ? Q::tr("MMIO · missing or stale forward / reflected power") :
            Q::tr("MMIO · live   FWD %1 W   REF %2 W   SWR %3").arg(f, 0, 'f', 1).arg(r, 0, 'f', 1)
                .arg(s >= 1 ? QString::number(s, 'f', 2) : QStringLiteral("—")));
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
void registerAudioTools(QMenu* menu, RadioModel* radio, QWidget* parent)
{
    if (!radio) { return; }
    auto* tools = radio->findChild<AudioTools*>();
    if (!tools) { return; }
    menu->addAction(Q::tr("RX Equalizer…"), parent, [=] {
        auto* slice = radio->activeSlice();
        if (!slice) { return; }
        const QString name = QStringLiteral("RxEqDialog%1").arg(slice->sliceIndex());
        auto* dlg = parent->findChild<TxEqDialog*>(name);
        if (!dlg) { dlg = new TxEqDialog(radio, parent, slice); dlg->setObjectName(name); }
        dlg->show();
        dlg->raise();
    });
    menu->addAction(Q::tr("Audio Chain…"), parent, [=] { inspector(parent, radio, tools); });
    menu->addAction(Q::tr("TX Audio Guards…"), parent, [=] { guards(parent, radio, tools); });
    menu->addAction(Q::tr("WaveNode…"), parent, [=] {
        auto* dlg = window(parent, Q::tr("WaveNode"));
        auto* layout = new QVBoxLayout(dlg);
        layout->addWidget(bridge(dlg, radio, true));
        dlg->resize(470, 300);
        dlg->show();
    });
}
}
