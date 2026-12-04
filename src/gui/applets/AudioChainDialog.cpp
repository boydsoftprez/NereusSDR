// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
#include "gui/applets/AudioChainDialog.h"

#include "core/AudioEngine.h"
#include "core/RxChannel.h"
#include "core/TxChannel.h"
#include "core/WdspTypes.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

QLabel* detailLabel(QWidget* parent)
{
    auto* label = new QLabel(parent);
    label->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    return label;
}

QLabel* readingLabel(QWidget* parent)
{
    auto* label = new QLabel(QStringLiteral("ΓÇö"), parent);
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    label->setMinimumWidth(74);
    label->setStyleSheet(QStringLiteral("color: #c8d8e8; font-family: Consolas;"));
    return label;
}

} // namespace

AudioChainDialog* AudioChainDialog::instance(RadioModel* model, Path path,
                                             QWidget* parent)
{
    static QPointer<AudioChainDialog> rxDialog;
    static QPointer<AudioChainDialog> txDialog;
    QPointer<AudioChainDialog>& slot = path == Path::Tx ? txDialog : rxDialog;
    if (!slot) {
        slot = new AudioChainDialog(model, path, parent);
        slot->setAttribute(Qt::WA_DeleteOnClose, false);
    }
    slot->m_model = model;
    slot->show();
    slot->raise();
    slot->activateWindow();
    return slot;
}

AudioChainDialog::AudioChainDialog(RadioModel* model, Path path, QWidget* parent)
    : QDialog(parent), m_model(model), m_path(path)
{
    setWindowTitle(path == Path::Tx ? tr("TX Audio Chain") : tr("RX Audio Chain"));
    setModal(false);
    resize(580, 440);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(10, 10, 10, 10);
    outer->setSpacing(6);

    auto* title = new QLabel(path == Path::Tx
                                 ? tr("Transmit audio ΓÇö signal order")
                                 : tr("Receive audio ΓÇö signal order"),
                             this);
    QFont titleFont = title->font();
    titleFont.setBold(true);
    title->setFont(titleFont);
    outer->addWidget(title);

    m_note = new QLabel(this);
    m_note->setWordWrap(true);
    m_note->setStyleSheet(QStringLiteral("color: #8fa8c0; font-size: 10px;"));
    m_note->setText(path == Path::Tx
        ? tr("Meters read the WDSP TX chain. A flat meter on an enabled stage means "
             "that stage is not contributing; mic gain, EQ, CFC and leveler adjust on "
             "their existing controls. ALC and the bandpass are always in line.")
        : tr("Meters read the selected receiver. RX EQ sits after AGC/NR in Nereus "
             "(Thetis places it before); NR and RX EQ adjust on their existing "
             "controls. AF and master volume are the last two stages."));
    outer->addWidget(m_note);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* body = new QWidget(scroll);
    m_rowsLayout = new QVBoxLayout(body);
    m_rowsLayout->setContentsMargins(0, 0, 0, 0);
    m_rowsLayout->setSpacing(4);

    const QStringList txStages = {
        tr("Mic / panel gain"), tr("TX EQ"), tr("Leveler"), tr("CFC"),
        tr("TX bandpass"), tr("ALC"), tr("TX output"), tr("MON / monitor") };
    const QStringList rxStages = {
        tr("NB"), tr("NB2"), tr("SNB"), tr("ANF"), tr("Noise reduction"),
        tr("Bandpass"), tr("AGC"), tr("RX EQ"), tr("APF"), tr("Dolly"),
        tr("AF (slice)"), tr("Master volume") };

    for (const QString& name : (path == Path::Tx ? txStages : rxStages)) {
        addRow(name, QString());
    }
    m_rowsLayout->addStretch(1);
    scroll->setWidget(body);
    outer->addWidget(scroll, 1);

    auto* closeRow = new QHBoxLayout;
    closeRow->addStretch(1);
    auto* close = new QPushButton(tr("Close"), this);
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    closeRow->addWidget(close);
    outer->addLayout(closeRow);

    m_timer = new QTimer(this);
    m_timer->setInterval(100);
    connect(m_timer, &QTimer::timeout, this, &AudioChainDialog::refresh);
    m_timer->start();
    refresh();
}

AudioChainDialog::~AudioChainDialog() = default;

void AudioChainDialog::addRow(const QString& name, const QString& detail)
{
    if (!m_rowsLayout) { return; }
    auto* host = m_rowsLayout->parentWidget();
    if (!host) { return; }

    auto* row = new QHBoxLayout;
    auto* nameLabel = new QLabel(name, host);
    nameLabel->setMinimumWidth(120);
    row->addWidget(nameLabel);
    auto* detailLabelWidget = detailLabel(host);
    detailLabelWidget->setText(detail);
    detailLabelWidget->setMinimumWidth(130);
    row->addWidget(detailLabelWidget, 1);
    auto* meter = new QProgressBar(host);
    meter->setRange(0, 100);
    meter->setValue(0);
    meter->setTextVisible(false);
    meter->setFixedHeight(10);
    meter->setMinimumWidth(110);
    row->addWidget(meter);
    auto* reading = readingLabel(host);
    row->addWidget(reading);
    m_rowsLayout->addLayout(row);

    Row r;
    r.detail = detailLabelWidget;
    r.meter = meter;
    r.reading = reading;
    m_rows.append(r);
}

int AudioChainDialog::meterPercent(double db)
{
    if (!std::isfinite(db)) { return 0; }
    return int(std::clamp((db + 80.0) / 80.0, 0.0, 1.0) * 100.0);
}

void AudioChainDialog::setRow(int index, bool present, double db,
                              const QString& detail)
{
    if (index < 0 || index >= m_rows.size()) { return; }
    Row& row = m_rows[index];
    if (row.detail) { row.detail->setText(detail); }
    if (!row.meter || !row.reading) { return; }
    if (!present || !std::isfinite(db) || db < -200.0) {
        row.meter->setValue(0);
        row.reading->setText(QStringLiteral("ΓÇö"));
        return;
    }
    row.meter->setValue(meterPercent(db));
    row.reading->setText(QStringLiteral("%1 dB").arg(db, 0, 'f', 1));
}

void AudioChainDialog::refresh()
{
    if (!m_model) { return; }
    if (m_path == Path::Tx) {
        TxChannel* tx = m_model->txChannel();
        TransmitModel& tm = m_model->transmitModel();
        const double none = -400.0;
        const double mic = tx ? tx->txMeter(TxMeterType::MicPeak) : none;
        const double eq = tx ? tx->getEqMeter() : none;
        const double lvlr = tx ? tx->getLvlrMeter() : none;
        const double cfc = tx ? tx->getCfcMeter() : none;
        const double alc = tx ? tx->getAlcMeter() : none;
        const double out = tx ? tx->txMeter(TxMeterType::OutPeak) : none;

        setRow(0, tx != nullptr, mic,
               tr("Mic gain %1 dB").arg(tm.micGainDb()));
        setRow(1, tx != nullptr, eq, tm.txEqEnabled() ? tr("on") : tr("off"));
        setRow(2, tx != nullptr, lvlr, tm.txLevelerOn()
               ? tr("on, %1 dB").arg(tm.txLevelerMaxGain())
               : tr("off"));
        setRow(3, tx != nullptr, cfc, tm.cfcEnabled() ? tr("on") : tr("off"));
        setRow(4, false, none, tr("always in line"));
        setRow(5, tx != nullptr, alc, tr("always on"));
        setRow(6, tx != nullptr, out, tr("post-ALC"));
        setRow(7, false, none, tr("MON is a TX tap"));
        return;
    }

    SliceModel* slice = m_model->activeSlice();
    RxChannel* rx = slice ? m_model->rxChannelForSlice(slice->sliceIndex()) : nullptr;
    const double agc = rx ? rx->getMeter(RxMeterType::AgcGain) : -400.0;
    // The RX EQ placement/meter is offered by the WD5Y RX EQ model, which
    // upstream main does not carry; the row stays visible without a reading.
    const double postEq = -400.0;

    const auto nrName = [](NrSlot slot) {
        switch (slot) {
        case NrSlot::NR1:  return QStringLiteral("NR1");
        case NrSlot::NR2:  return QStringLiteral("NR2");
        case NrSlot::NR3:  return QStringLiteral("NR3");
        case NrSlot::NR4:  return QStringLiteral("NR4");
        case NrSlot::DFNR: return QStringLiteral("DFNR");
        case NrSlot::BNR:  return QStringLiteral("BNR");
        case NrSlot::MNR:  return QStringLiteral("MNR");
        case NrSlot::NNR:  return QStringLiteral("NNR");
        case NrSlot::Off:
        default:           return QStringLiteral("off");
        }
    };

    setRow(0, false, -400.0, tr("see DSP controls"));
    setRow(1, false, -400.0, tr("see DSP controls"));
    setRow(2, slice != nullptr, -400.0,
           slice && slice->snbEnabled() ? tr("on") : tr("off"));
    setRow(3, slice != nullptr, -400.0,
           slice && slice->anfEnabled() ? tr("on") : tr("off"));
    setRow(4, slice != nullptr, -400.0,
           slice ? nrName(slice->activeNr()) : tr("off"));
    setRow(5, false, -400.0, tr("RX filter edges"));
    setRow(6, rx != nullptr, agc, tr("AGC gain"));
    setRow(7, false, postEq, tr("RX EQ is not exposed here"));
    setRow(8, rx != nullptr, -400.0,
           rx && rx->apfEnabled() ? tr("on") : tr("off"));
    setRow(9, false, -400.0, tr("not exposed yet"));
    setRow(10, false, -400.0, tr("slice AF"));
    setRow(11, false, -400.0, tr("master"));
}

} // namespace NereusSDR
